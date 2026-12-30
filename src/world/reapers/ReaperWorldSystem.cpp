#include "world/reapers/ReaperWorldSystem.hpp"

#include "core/Console.hpp"
#include "core/Random.hpp"
#include "economy/Money.hpp"
#include "economy/shop/DynamicGearAndBlueprintSystem.hpp"
#include "entity/Player.hpp"
#include "interface/TerminalInterface.hpp"
#include "interface/menu/common/MessageScreen.hpp"
#include "interface/model/MenuScreen.hpp"
#include "progression/DndSystem.hpp"
#include "world/rumor/WorldRumorSystem.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
    int exactCount(const Player& player, const std::string& category, const std::string& key)
    {
        for (const PlayerJournalRecord& record : player.getCanonicalJournalRecords())
        {
            if (record.category == category && record.key == key) return std::max(0, record.count);
        }
        return 0;
    }

    int latestReaperObservationDay(const Player& player)
    {
        int latest = -1000000;
        for (const PlayerJournalRecord& record : player.getCanonicalJournalRecords())
        {
            if (record.category == "reapers13_observation") latest = std::max(latest, record.lastDay);
        }
        return latest;
    }

    bool dangerousForReaperObservation(const std::string& biomeName)
    {
        return biomeName.find("Ruines") != std::string::npos
            || biomeName.find("Quartier abandonné") != std::string::npos
            || biomeName.find("Route") != std::string::npos
            || biomeName.find("Forêt") != std::string::npos
            || biomeName.find("Mine") != std::string::npos
            || biomeName.find("Glacier") != std::string::npos
            || biomeName.find("Temple") != std::string::npos;
    }

    void promoteRankTo(Player& player, int targetRank, const std::string& reason)
    {
        const int cur = ReaperWorldSystem::currentRankLevel(player);
        if (targetRank <= cur) return;
        const int delta = targetRank - cur;
        player.recordCanonicalEvent("reapers13_rank", "level", reason, delta);
    }
}

bool ReaperWorldSystem::hasCredibleKnowledge(const Player& player)
{
    return player.getCanonicalJournalCategoryTotal("reapers13_knowledge") > 0
        || observationScore(player) > 0
        || hasReceivedProtocol13Response(player)
        || currentRankLevel(player) > 0;
}

bool ReaperWorldSystem::hasPendingProtocol13Signal(const Player& player)
{
    return exactCount(player, "protocoles_secrets", "reapers13_protocol_13_signal") > 0
        && !hasReceivedProtocol13Response(player);
}

bool ReaperWorldSystem::hasReceivedProtocol13Response(const Player& player)
{
    return player.getCanonicalJournalCategoryTotal("reapers13_protocol_responses") > 0;
}

int ReaperWorldSystem::observationScore(const Player& player)
{
    return std::clamp(player.getCanonicalJournalCategoryTotal("reapers13_observation"), 0, 100);
}

int ReaperWorldSystem::currentRankLevel(const Player& player)
{
    return std::clamp(exactCount(player, "reapers13_rank", "level"), 0, 4);
}

std::string ReaperWorldSystem::currentRankLabel(const Player& player)
{
    switch (currentRankLevel(player))
    {
        case 1: return "Candidat sélectionné (Echo Unit)";
        case 2: return "Echo dans l'ombre";
        case 3: return "Operational-Reaper";
        case 4: return "Reaper-Warden";
        default: return "Observé (non affilié)";
    }
}

int ReaperWorldSystem::completedOperationsCount(const Player& player)
{
    return player.getCanonicalJournalCategoryTotal("reapers13_operations");
}

ReaperWorldEncounterResult ReaperWorldSystem::tryExplorationEncounter(
    Player& player,
    Random& random,
    const std::string& biomeName)
{
    ReaperWorldEncounterResult result;
    const bool pendingSignal = hasPendingProtocol13Signal(player);
    const bool credibleBefore = hasCredibleKnowledge(player);
    const bool dangerousBiome = dangerousForReaperObservation(biomeName);

    // REAPERS-13 is deliberately a major, optional world faction. Natural sightings are
    // extremely rare, only happen in plausible dangerous areas, and are separated by a long
    // cooldown so the faction cannot crowd out ordinary exploration, companions or the main plot.
    if (!pendingSignal)
    {
        if (!dangerousBiome) return result;
        const int latestObservation = latestReaperObservationDay(player);
        if (player.getWorldDaysElapsed() - latestObservation < 12) return result;
    }
    const int chance = pendingSignal ? 30 : 2;
    if (random.between(1, 100) > chance) return result;

    result.occurred = true;
    result.respondedToProtocol13 = pendingSignal;
    result.recruitmentOffered = false;
    result.encounterId = pendingSignal
        ? "reapers13_protocol_response"
        : "reapers13_natural_field_trace";

    if (pendingSignal)
    {
        result.lines.push_back("Une silhouette équipée sobrement t'attend hors de l'axe principal. Elle ne porte aucun insigne public.");
        result.lines.push_back("« 13-02313 a été reçu. Maintenant la vraie question : comment connais-tu ce canal ? »");
        result.lines.push_back("Le contact se présente seulement comme relais d'une Echo Unit. Il observe, vérifie et repart : aucun recrutement automatique, aucun grade et aucune équipe gratuite.");
        result.lines.push_back("Le signal a donc reçu une réponse réelle dans le monde, mais REAPERS-13 reste une organisation qui sélectionne ses candidats selon leur comportement.");
        player.recordCanonicalEvent(
            "reapers13_protocol_responses",
            "field_response_day_" + std::to_string(player.getWorldDaysElapsed()),
            "Un relais Echo Unit a répondu physiquement au Protocol 13 dans " + biomeName + ".",
            1);
        player.recordCanonicalEvent(
            "reapers13_observation",
            "echo_contact",
            "Contact direct très bref avec un relais Echo Unit.",
            3);
        WorldRumorSystem::confirmRumor(
            player,
            "reapers13_field_presence",
            "REAPERS-13",
            "Un relais Echo Unit a répondu physiquement au signal 13-02313.",
            4);
        player.recordHistoricalEvent(
            "reapers13_field_response",
            biomeName,
            "Le signal 13-02313 a reçu une réponse physique d'un relais Echo Unit, sans recrutement.",
            true);
    }
    else
    {
        result.lines.push_back("Tu remarques une scène trop propre pour un groupe de bandits : traces de lutte concentrées, aucune fouille inutile, aucune marque de pillage.");
        result.lines.push_back("Les traces les plus étranges sont autour des sorties : passage secondaire coupé, angle de retraite surveillé, puis une seule voie laissée ouverte vers l'endroit où la cible pouvait être interceptée.");
        result.lines.push_back("Plus loin, une silhouette surveille brièvement la zone avant de disparaître par un itinéraire déjà préparé. Ce n'est pas une preuve de pouvoirs surnaturels : plutôt le travail de chasseurs qui préparent la fuite avant le combat.");
        result.lines.push_back("Tu n'apprends ni nom, ni grade, ni objectif secret. Seulement la preuve qu'une unité disciplinée de chasse opère réellement dans ce monde.");
        player.recordCanonicalEvent(
            "reapers13_knowledge",
            "field_trace:" + biomeName,
            "Trace crédible d'une unité classifiée observée en exploration.",
            1);
        player.recordCanonicalEvent(
            "reapers13_observation",
            "natural_trace",
            "Observation indirecte d'une opération propre et ciblée.",
            1);
        WorldRumorSystem::confirmRumor(
            player,
            "reapers13_field_presence",
            "REAPERS-13",
            "Une opération inconnue, disciplinée, ciblée et sans pillage inutile a été observée directement.",
            3);
        player.recordHistoricalEvent(
            "reapers13_natural_trace",
            biomeName,
            "Une opération inconnue, disciplinée et sans pillage inutile a été observée sur le terrain.",
            true);
    }

    result.firstCredibleKnowledge = !credibleBefore && hasCredibleKnowledge(player);
    return result;
}

ReaperOperationResult ReaperWorldSystem::executeOperation(
    Player& player,
    int operationIndex,
    int tacticalChoice,
    Random& random
)
{
    ReaperOperationResult res;
    if (!hasCredibleKnowledge(player))
    {
        res.lines.push_back("Aucun relais Echo Unit ne répond : tu n'as encore aucun contact crédible avec cette unité.");
        return res;
    }

    const int curRank = currentRankLevel(player);
    const int tier = DynamicGearAndBlueprintSystem::tierForPlayerLevel(player.getLevel());
    const auto statMod = [](int score) { return (score >= 10) ? ((score - 10) / 2) : ((score - 11) / 2); };
    const int dexMod = statMod(player.getAttributes().getDexterity());
    const int wisMod = statMod(player.getAttributes().getWisdom());
    const int intMod = statMod(player.getAttributes().getIntelligence());
    const int bestReconMod = std::max({dexMod, wisMod, intMod});
    const bool disciplined = (tacticalChoice == 1);

    const int roll = random.rollD20();
    const int bonus = bestReconMod + (disciplined ? 4 : 1) + curRank;
    const int baseDc = 10 + operationIndex * 2;
    const bool clean = (roll == 20) || (roll + bonus >= baseDc);

    res.executed = true;
    res.cleanExecution = clean;

    const int baseCopper = 90 + tier * 110 + operationIndex * 75;
    const int baseXp = 65 + tier * 55 + operationIndex * 45;
    res.rewardCopper = clean ? (baseCopper * 125 / 100) : (baseCopper * 70 / 100);
    res.rewardXp = clean ? (baseXp * 120 / 100) : (baseXp * 80 / 100);

    res.lines.push_back(
        "Jet d'opération silencieuse : d20(" + std::to_string(roll) + ") + maîtrise("
        + (bonus >= 0 ? "+" : "") + std::to_string(bonus) + ") = " + std::to_string(roll + bonus)
        + " contre DD " + std::to_string(baseDc) + "."
    );

    if (operationIndex == 1)
    {
        // Opération 1 : Reconnaissance d'axe & discipline (Candidat -> Rang 1)
        res.lines.push_back(
            clean
                ? "Tu cartographies les sorties et coupes la retraite avant même d'être vu. Aucun pillage inutile, aucune trace."
                : "L'observation aboutit, mais une patrouille a remarqué ton passage sur l'axe secondaire."
        );
        player.grantTitle("Observer avant d'agir");
        if (clean)
        {
            promoteRankTo(player, 1, "Sélectionné après reconnaissance disciplinée");
            player.grantTitle("Ils t'ont choisi");
            res.lines.push_back("Verdict du relais : « Discipline confirmée. Tu entres dans la sélection Echo Unit. »");
        }
    }
    else if (operationIndex == 2)
    {
        // Opération 2 : Coupure d'issue & filature (Echo dans l'ombre -> Rang 2)
        if (curRank < 1)
        {
            res.executed = false;
            res.lines.clear();
            res.lines.push_back("Accès refusé : valide d'abord une reconnaissance propre pour entrer en sélection Echo Unit.");
            return res;
        }
        res.lines.push_back(
            clean
                ? "Sorties verrouillées dans l'ombre : la cible est contrainte d'emprunter le seul couloir prévu, sans alerte."
                : "Le couloir a été fermé de justesse, mais deux témoins ont entendu du mouvement."
        );
        player.grantTitle("La fuite est terminée");
        if (clean)
        {
            promoteRankTo(player, 2, "Promu Echo dans l'ombre");
            player.grantTitle("Echo dans l'ombre");
            player.grantTitle("La treizième ligne");
            res.lines.push_back("Verdict du relais : « Tu maîtrises la treizième ligne. Bienvenue parmi les Echo dans l'ombre. »");
        }
    }
    else if (operationIndex == 3)
    {
        // Opération 3 : Interception sans erreur (Operational-Reaper -> Rang 3)
        if (curRank < 2)
        {
            res.executed = false;
            res.lines.clear();
            res.lines.push_back("Accès refusé : seul un Echo dans l'ombre reçoit les dossiers d'interception directe.");
            return res;
        }
        res.lines.push_back(
            clean
                ? "Interception chirurgicale : zéro erreur, zéro témoin, zéro gloire publique — le dossier est clos."
                : "La cible est neutralisée, mais le dossier comporte un écart de procédure."
        );
        player.grantTitle("Pas pour la gloire");
        if (clean)
        {
            promoteRankTo(player, 3, "Promu Operational-Reaper");
            player.grantTitle("Operational-Reaper");
            player.grantTitle("Aucune erreur");
            res.lines.push_back("Verdict du relais : « Exécution irréprochable. Grade Operational-Reaper attribué. »");
        }
    }
    else
    {
        // Opération 4 : Dossier Black Flag / Cible prioritaire (Reaper-Warden -> Rang 4)
        if (curRank < 3)
        {
            res.executed = false;
            res.lines.clear();
            res.lines.push_back("Accès refusé : le dossier Black Flag est réservé aux Operational-Reaper confirmés.");
            return res;
        }
        res.lines.push_back(
            clean
                ? "Dossier Black Flag bouclé sans la moindre fuite : la cible prioritaire est tombée avant même de comprendre le piège."
                : "La cible prioritaire a été écartée, mais l'alerte locale impose un repli immédiat."
        );
        player.grantTitle("Cible prioritaire");
        if (clean)
        {
            promoteRankTo(player, 4, "Promu Reaper-Warden");
            player.grantTitle("Reaper-Warden");
            player.grantTitle("Black Flag");
            res.lines.push_back("Verdict du relais : « Autorisation Black Flag scellée. Rang Reaper-Warden reconnu. »");
        }
    }

    player.getInventory().earnCopper(res.rewardCopper);
    player.gainExperience(res.rewardXp);
    player.recordCanonicalEvent("reapers13_operations", "op_" + std::to_string(operationIndex), "Opération REAPERS-13 #" + std::to_string(operationIndex), 1);
    player.recordCanonicalEvent("reapers13_observation", "op_eval", "Évaluation terrain Echo Unit", clean ? 2 : 1);
    if (player.getWorldDayProgressUnits() < 4)
    {
        player.advanceWorldDayUnits(1);
    }

    res.newRankLevel = currentRankLevel(player);
    res.lines.push_back("Indemnité discrète : +" + Money::formatCopper(res.rewardCopper) + " | +" + std::to_string(res.rewardXp) + " XP.");
    res.lines.push_back("Statut actuel : " + currentRankLabel(player) + ".");
    return res;
}

void ReaperWorldSystem::openEchoRelayMenu(Player& player, Random& random)
{
    if (!hasCredibleKnowledge(player))
    {
        MessageScreen::show("RELAIS MUET", "reapers13.relay.locked", {
            "Aucun signal ne répond ici. Seuls ceux qui ont déjà observé une trace crédible ou reçu une réponse du terrain trouvent ce relais."
        }, false);
        return;
    }

    while (true)
    {
        const int rank = currentRankLevel(player);
        MenuScreen screen("RELAIS SILENCIEUX — ECHO UNIT (REAPERS-13)", "reapers13.relay.menu");
        screen.addSubtitle("Voie secrète optionnelle — aucune affiliation forcée, sélection par discipline");
        screen.addLine("Statut actuel : " + currentRankLabel(player)
            + " | Score d'observation : " + std::to_string(observationScore(player))
            + " | Opérations bouclées : " + std::to_string(completedOperationsCount(player)));
        screen.addLine("Doctrine : préparer les issues avant d'agir, zéro pillage inutile, zéro recherche de gloire.");
        screen.addBackOption("Quitter le relais sans laisser de trace", "reapers13.relay.back");

        screen.addOption(1, "Opération I — Reconnaissance d'axe et coupure d'issues",
            "Épreuve d'observation disciplinée (débloque la sélection Echo Unit si réussie proprement).",
            true, "reapers13.relay.op1");
        screen.addOption(2, "Opération II — Filature sur la treizième ligne",
            rank >= 1
                ? "Verrouiller la retraite d'une cible dans l'ombre (accès au rang Echo dans l'ombre)."
                : "Verrouillé : réussis d'abord l'Opération I sans erreur.",
            rank >= 1, "reapers13.relay.op2");
        screen.addOption(3, "Opération III — Interception silencieuse (zéro erreur)",
            rank >= 2
                ? "Neutraliser une menace sans témoin ni gloire publique (accès au grade Operational-Reaper)."
                : "Verrouillé : réservé aux Echo dans l'ombre.",
            rank >= 2, "reapers13.relay.op3");
        screen.addOption(4, "Opération IV — Dossier Black Flag (Cible prioritaire)",
            rank >= 3
                ? "Contrat classifié ultime de la cellule (accès au rang Reaper-Warden)."
                : "Verrouillé : réservé aux Operational-Reaper.",
            rank >= 3, "reapers13.relay.op4");

        const int pick = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis un dossier.");
        Console::clear();
        if (pick == 0) return;
        if (pick < 1 || pick > 4) continue;

        MenuScreen approach("APPROCHE TACTIQUE — OPÉRATION " + std::to_string(pick), "reapers13.relay.approach");
        approach.addLine("Comment abordes-tu ce dossier ?");
        approach.addBackOption("Annuler", "reapers13.relay.approach.back");
        approach.addOption(1, "Observer, verrouiller les issues et frapper au bon moment (+4 maîtrise)",
            "Conforme à la doctrine REAPERS-13 : maximale chance d'exécution propre.", true, "reapers13.relay.approach.disciplined");
        approach.addOption(2, "Intervention rapide directe (+1 maîtrise)",
            "Plus brusque : risque accru de laisser des témoins ou de rater la promotion.", true, "reapers13.relay.approach.fast");

        const int tPick = TerminalInterface::askMenuChoiceFromOptions(approach, "Choisis ton approche.");
        Console::clear();
        if (tPick == 0) continue;

        const ReaperOperationResult res = executeOperation(player, pick, tPick, random);
        MessageScreen::show(
            res.cleanExecution ? "OPÉRATION CLASSIFIÉE — EXÉCUTION PROPRE" : "OPÉRATION CLASSIFIÉE — COMPTE RENDU",
            "reapers13.relay.result",
            res.lines,
            false
        );
    }
}
