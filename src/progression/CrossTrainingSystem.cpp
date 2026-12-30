// EN: CrossTrainingSystem.cpp implements mana awakening for non-mages and persistent melee training for pure mages.
// FR: CrossTrainingSystem.cpp implémente l'éveil du mana pour les non-mages et l'entraînement corps-à-corps persistant pour les mages purs.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#include "progression/CrossTrainingSystem.hpp"

#include "class_system/ClassCatalog.hpp"
#include "class_system/ClassPowerPackSystem.hpp"
#include "core/CanonicalJournalUtils.hpp"
#include "core/TextUtils.hpp"
#include "economy/Money.hpp"
#include "economy/shop/DynamicGearAndBlueprintSystem.hpp"
#include "entity/Player.hpp"
#include "progression/magic/MagicStudyRules.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
    int canonicalTotal(const Player& player, const std::string& category, const std::string& key)
    {
        return std::max(0, CanonicalJournalUtils::recordCount(player, category, key));
    }

    int canonicalLastDay(const Player& player, const std::string& category, const std::string& key)
    {
        return CanonicalJournalUtils::recordLastDay(player, category, key, -10000);
    }
}

bool CrossTrainingSystem::isNaturallyMagicalClass(const Player& player)
{
    const std::string cls = TextUtils::toLowerUtf8(player.getType());
    return TextUtils::containsAny(cls, {
        "mage", "magicien", "sorc", "ensor", "arcan", "occult", "chronom", "démon", "demon",
        "nécro", "necro", "mancien", "run", "géom", "geom", "crist", "alchim", "joaill",
        "invoc", "clerc", "prêtre", "pretre", "paladin", "templier", "druide", "shaman",
        "chaman", "oracle", "mirag", "pyro", "cryo", "illusion", "conjur", "pactis", "barde"
    });
}

bool CrossTrainingSystem::isPureMageClass(const Player& player)
{
    const std::string cls = TextUtils::toLowerUtf8(player.getType());
    if (TextUtils::containsAny(cls, {"paladin", "templier", "lame", "chevalier", "guerrier", "moine", "chasseur", "rôdeur", "rodeur"}))
    {
        return false;
    }
    return TextUtils::containsAny(cls, {
        "mage", "magicien", "sorc", "ensor", "arcan", "occult", "chronom", "nécro", "necro",
        "pyromancien", "cryomancien", "aéromancien", "aeromancien", "illusionniste", "conjurateur",
        "invocateur", "oracle", "archimage", "runiste", "démoniste", "demoniste"
    });
}

bool CrossTrainingSystem::hasAwakenedMana(const Player& player)
{
    return canonicalTotal(player, "entrainement_croise", "eveil_mana") > 0;
}

bool CrossTrainingSystem::canCastTrueMagic(const Player& player)
{
    return isNaturallyMagicalClass(player) || hasAwakenedMana(player);
}

ManaAwakeningStatus CrossTrainingSystem::evaluateManaAwakening(const Player& player)
{
    ManaAwakeningStatus status;
    status.naturallyMagical = isNaturallyMagicalClass(player);
    status.awakened = hasAwakenedMana(player);

    if (status.naturallyMagical)
    {
        status.checklistLines.push_back("Ta classe possède déjà une affinité magique naturelle : aucun rituel d'éveil n'est requis.");
        return status;
    }
    if (status.awakened)
    {
        status.checklistLines.push_back("Éveil du mana déjà accompli : tu peux désormais étudier et canaliser la magie (+25 mana max).");
        return status;
    }

    const bool fieldOk = player.getLevel() >= 6 || player.getCanonicalJournalCategoryTotal("observations_combat") >= 2;
    const int knowledge = MagicStudyRules::magicKnowledgeScore(player);
    const bool studyOk = knowledge >= 2 || player.getAttributes().getIntelligence() >= 13;
    const int dust = player.getInventory().countMaterialById("arcane_dust");
    const int candles = player.getInventory().countMaterialById("sanctuary_candle");
    const bool componentsOk = dust >= 2 && candles >= 1;

    status.checklistLines.push_back(std::string(fieldOk ? "[OK] " : "[MANQUE] ")
        + "Jalon 1 — Expérience de terrain : niveau 6+ ou 2+ observations réelles de combat.");
    status.checklistLines.push_back(std::string(studyOk ? "[OK] " : "[MANQUE] ")
        + "Jalon 2 — Étude arcanique : connaissances magiques >= 2 (actuel : " + std::to_string(knowledge)
        + ") ou Intelligence >= 13.");
    status.checklistLines.push_back(std::string(componentsOk ? "[OK] " : "[MANQUE] ")
        + "Jalon 3 — Composants d'éveil : Poussière arcanique (" + std::to_string(dust) + "/2) + Cierge de veille ("
        + std::to_string(candles) + "/1).");

    status.readyToAwaken = fieldOk && studyOk && componentsOk;
    return status;
}

bool CrossTrainingSystem::performManaAwakeningRitual(Player& player, std::vector<std::string>& outLines)
{
    const ManaAwakeningStatus status = evaluateManaAwakening(player);
    if (status.naturallyMagical || status.awakened)
    {
        outLines.insert(outLines.end(), status.checklistLines.begin(), status.checklistLines.end());
        return false;
    }
    if (!status.readyToAwaken)
    {
        outLines.push_back("L'éveil du mana ne se donne pas gratuitement : tous les jalons doivent être prouvés.");
        outLines.insert(outLines.end(), status.checklistLines.begin(), status.checklistLines.end());
        return false;
    }

    if (!player.getInventory().removeMaterialQuantityById("arcane_dust", 2)
        || !player.getInventory().removeMaterialQuantityById("sanctuary_candle", 1))
    {
        outLines.push_back("Impossible de prélever les composants d'éveil.");
        return false;
    }

    player.recordCanonicalEvent("entrainement_croise", "eveil_mana", "Éveil du mana accompli pour un personnage non-mage", 1);
    player.recordHistoricalEvent(
        "mana_awakening",
        "eveil_mana",
        "Après étude et épreuve, le personnage a éveillé son mana intérieur (+25 mana max).",
        false
    );
    player.restoreMana(MANA_AWAKENING_BONUS_MAX_MANA);

    outLines.push_back("La poussière arcanique se dissout en un fil net au-dessus de la flamme du cierge.");
    outLines.push_back("Éveil du mana accompli : tu gagnes +" + std::to_string(MANA_AWAKENING_BONUS_MAX_MANA) + " mana maximum et l'accès réel aux grimoires et sorts.");
    return true;
}

int CrossTrainingSystem::meleeCrossTrainingSessions(const Player& player)
{
    return std::min(MELEE_TRAINING_SESSIONS_REQUIRED, canonicalTotal(player, "entrainement_croise", "melee_mage"));
}

bool CrossTrainingSystem::hasPureMageMeleeDisadvantage(const Player& player)
{
    return isPureMageClass(player) && meleeCrossTrainingSessions(player) < 3;
}

bool CrossTrainingSystem::hasCompletedMeleeCrossTraining(const Player& player)
{
    return meleeCrossTrainingSessions(player) >= MELEE_TRAINING_SESSIONS_REQUIRED;
}

MeleeCrossTrainingStatus CrossTrainingSystem::evaluateMeleeCrossTraining(const Player& player)
{
    MeleeCrossTrainingStatus status;
    status.pureMage = isPureMageClass(player);
    status.sessionsDone = meleeCrossTrainingSessions(player);
    status.completed = status.sessionsDone >= MELEE_TRAINING_SESSIONS_REQUIRED;

    if (!status.pureMage)
    {
        status.summaryLines.push_back("Ton profil possède déjà des bases martiales : aucun programme d'adaptation mage pur n'est nécessaire.");
        return status;
    }

    const int lastDay = canonicalLastDay(player, "entrainement_croise", "melee_mage");
    status.canTrainToday = !status.completed && (lastDay < 0 || player.getWorldDaysElapsed() > lastDay);

    status.summaryLines.push_back(
        "Programme martial pour mage pur : " + std::to_string(status.sessionsDone)
        + "/" + std::to_string(MELEE_TRAINING_SESSIONS_REQUIRED) + " séance(s) accomplie(s)."
    );
    if (status.sessionsDone < 3)
    {
        status.summaryLines.push_back("État actuel : Désavantage au corps-à-corps (levé à partir de 3 séances réelles).");
    }
    else if (!status.completed)
    {
        status.summaryLines.push_back("État actuel : Désavantage levé ! Encore " + std::to_string(MELEE_TRAINING_SESSIONS_REQUIRED - status.sessionsDone) + " séance(s) pour la maîtrise croisée complète.");
    }
    else
    {
        status.summaryLines.push_back("Programme terminé : ton corps tient proprement la mêlée (sans devenir un tank gratuit).");
    }
    return status;
}

bool CrossTrainingSystem::performMeleeCrossTrainingSession(Player& player, std::vector<std::string>& outLines)
{
    const MeleeCrossTrainingStatus status = evaluateMeleeCrossTraining(player);
    if (!status.pureMage || status.completed)
    {
        outLines.insert(outLines.end(), status.summaryLines.begin(), status.summaryLines.end());
        return false;
    }
    if (!status.canTrainToday)
    {
        outLines.push_back("Le maître d'armes t'arrête : une seule vraie séance de mêlée par jour pour que le corps assimile les appuis.");
        return false;
    }
    if (!player.getInventory().spendEconomyUnits(MELEE_TRAINING_SESSION_GOLD_COST))
    {
        outLines.push_back("Il faut " + Money::formatEconomyUnits(MELEE_TRAINING_SESSION_GOLD_COST) + " pour cette séance.");
        return false;
    }

    player.recordCanonicalEvent("entrainement_croise", "melee_mage", "Séance d'entraînement corps-à-corps pour mage pur", 1);
    const int done = meleeCrossTrainingSessions(player);
    outLines.push_back("Séance martiale terminée (" + std::to_string(done) + "/" + std::to_string(MELEE_TRAINING_SESSIONS_REQUIRED) + ").");
    if (done == 3)
    {
        outLines.push_back("Cap atteint : ton Désavantage naturel au corps-à-corps est désormais levé !");
    }
    else if (done >= MELEE_TRAINING_SESSIONS_REQUIRED)
    {
        player.recordHistoricalEvent(
            "melee_cross_training",
            "melee_mage",
            "Entraînement corps-à-corps complet accompli en tant que mage pur.",
            false
        );
        outLines.push_back("Maîtrise martiale croisée acquise : tes gestes de mêlée gagnent en tenue et en régularité.");
    }
    return true;
}

ClassEvolutionAwakeningStatus CrossTrainingSystem::evaluateClassEvolution(const Player& player)
{
    ClassEvolutionAwakeningStatus status;
    status.currentClassName = player.getType();
    const ClassPowerPack pack = ClassPowerPackSystem::getPackForClass(status.currentClassName);
    status.targetClassName = pack.evolvedClassName.empty() ? "Vocation éveillée" : pack.evolvedClassName;
    status.alreadyEvolved = ClassPowerPackSystem::isEvolvedClassName(status.currentClassName)
        || status.currentClassName == status.targetClassName;

    if (status.alreadyEvolved)
    {
        status.conditionsMet = status.totalConditions;
        status.checklistLines.push_back("Éveil de classe déjà accompli : tu incarnes déjà " + status.currentClassName + ".");
        return status;
    }

    // 1. Niveau minimum
    const bool levelOk = player.getLevel() >= CLASS_EVOLUTION_MIN_LEVEL;
    status.checklistLines.push_back(
        std::string(levelOk ? "[OK] " : "[MANQUE] ")
        + "1. Maturité : Niveau " + std::to_string(CLASS_EVOLUTION_MIN_LEVEL)
        + "+ (actuel : " + std::to_string(player.getLevel()) + ")."
    );

    // 2. Épreuve du feu (boss vaincu OU 25 victoires réelles)
    const bool trialOk = (player.getBossesKilled() >= 1) || (player.getVictories() >= CLASS_EVOLUTION_MIN_VICTORIES_ALT);
    status.checklistLines.push_back(
        std::string(trialOk ? "[OK] " : "[MANQUE] ")
        + "2. Épreuve du feu : au moins 1 boss vaincu ou " + std::to_string(CLASS_EVOLUTION_MIN_VICTORIES_ALT)
        + " victoires en combat (boss : " + std::to_string(player.getBossesKilled())
        + ", victoires : " + std::to_string(player.getVictories()) + ")."
    );

    // 3. Attribut D&D dominant de la vocation >= 18
    const DndAttributes& attrs = player.getAttributes();
    bool attrOk = false;
    std::string attrReqLabel;
    switch (pack.archetype)
    {
        case ClassArchetype::MartialVanguard:
        case ClassArchetype::HeavyBastion:
        case ClassArchetype::FuryBreaker:
            attrOk = (attrs.getStrength() >= CLASS_EVOLUTION_MIN_ATTR || attrs.getConstitution() >= CLASS_EVOLUTION_MIN_ATTR);
            attrReqLabel = "FOR ou CON >= 18 (actuel FOR " + std::to_string(attrs.getStrength()) + " / CON " + std::to_string(attrs.getConstitution()) + ")";
            break;
        case ClassArchetype::AgileDuelist:
        case ClassArchetype::ShadowAssassin:
        case ClassArchetype::OpportunistRogue:
        case ClassArchetype::MarksmanTracker:
            attrOk = (attrs.getDexterity() >= CLASS_EVOLUTION_MIN_ATTR);
            attrReqLabel = "DEX >= 18 (actuel " + std::to_string(attrs.getDexterity()) + ")";
            break;
        case ClassArchetype::ArcaneElementalist:
        case ClassArchetype::SummonerCaller:
            attrOk = (attrs.getIntelligence() >= CLASS_EVOLUTION_MIN_ATTR);
            attrReqLabel = "INT >= 18 (actuel " + std::to_string(attrs.getIntelligence()) + ")";
            break;
        case ClassArchetype::SacredSupport:
        case ClassArchetype::FieldTacticianSupport:
            attrOk = (attrs.getWisdom() >= CLASS_EVOLUTION_MIN_ATTR || attrs.getCharisma() >= CLASS_EVOLUTION_MIN_ATTR);
            attrReqLabel = "SAG ou CHA >= 18 (actuel SAG " + std::to_string(attrs.getWisdom()) + " / CHA " + std::to_string(attrs.getCharisma()) + ")";
            break;
        case ClassArchetype::SpellbladeHybrid:
            attrOk = (attrs.getStrength() >= 16 && attrs.getIntelligence() >= 16)
                || attrs.getStrength() >= CLASS_EVOLUTION_MIN_ATTR
                || attrs.getIntelligence() >= CLASS_EVOLUTION_MIN_ATTR;
            attrReqLabel = "FOR+INT >= 16 ou FOR/INT >= 18 (actuel FOR " + std::to_string(attrs.getStrength()) + " / INT " + std::to_string(attrs.getIntelligence()) + ")";
            break;
        case ClassArchetype::AlchemistArtificer:
        case ClassArchetype::GuildArtisan:
        default:
            attrOk = (attrs.getIntelligence() >= CLASS_EVOLUTION_MIN_ATTR
                || attrs.getConstitution() >= CLASS_EVOLUTION_MIN_ATTR
                || attrs.getDexterity() >= CLASS_EVOLUTION_MIN_ATTR);
            attrReqLabel = "INT, CON ou DEX >= 18 (actuel INT " + std::to_string(attrs.getIntelligence())
                + " / CON " + std::to_string(attrs.getConstitution()) + " / DEX " + std::to_string(attrs.getDexterity()) + ")";
            break;
    }
    status.checklistLines.push_back(
        std::string(attrOk ? "[OK] " : "[MANQUE] ") + "3. Attribut de vocation : " + attrReqLabel + "."
    );

    // 4. Preuve de pratique réelle propre à l'archétype
    bool practiceOk = false;
    std::string practiceLabel;
    switch (pack.archetype)
    {
        case ClassArchetype::GuildArtisan:
        case ClassArchetype::AlchemistArtificer:
        {
            const int crafts = player.getCanonicalJournalCategoryTotal("plans_artisanat_fabriques")
                + player.getCanonicalJournalCategoryTotal("commandes_atelier")
                + player.getCanonicalJournalCategoryTotal("artisanat_combat");
            const int knownPlans = DynamicGearAndBlueprintSystem::knownBlueprintCount(player);
            practiceOk = (crafts >= 3 && knownPlans >= 3);
            practiceLabel = "Artisanat : 3+ fabrications/commandes (" + std::to_string(crafts) + "/3) et 3+ plans connus (" + std::to_string(knownPlans) + "/3)";
            break;
        }
        case ClassArchetype::ArcaneElementalist:
        case ClassArchetype::SummonerCaller:
        {
            const int knowledge = MagicStudyRules::magicKnowledgeScore(player);
            const int casts = player.getCanonicalJournalCategoryTotal("sorts_lances")
                + player.getCanonicalJournalCategoryTotal("invocations_combat");
            practiceOk = (knowledge >= 10 || casts >= 5);
            practiceLabel = "Maîtrise arcanique : Connaissances magiques 10+ (" + std::to_string(knowledge) + "/10) ou 5+ sorts/invocations (" + std::to_string(casts) + "/5)";
            break;
        }
        case ClassArchetype::ShadowAssassin:
        case ClassArchetype::OpportunistRogue:
        {
            const int rogueActs = player.getCanonicalJournalCategoryTotal("actions_furtives")
                + player.getCanonicalJournalCategoryTotal("pieges_dejoues_explo")
                + player.getCanonicalJournalCategoryTotal("contrats_proceduraux_total")
                + player.getCanonicalJournalCategoryTotal("d20_crit_success");
            practiceOk = (rogueActs >= 6);
            practiceLabel = "Pratique de l'ombre : 6+ actions furtives, pièges, critiques ou contrats (" + std::to_string(rogueActs) + "/6)";
            break;
        }
        case ClassArchetype::SacredSupport:
        case ClassArchetype::FieldTacticianSupport:
        {
            const int supportActs = player.getCanonicalJournalCategoryTotal("contrats_proceduraux_total")
                + player.getCanonicalJournalCategoryTotal("rites_eglise")
                + player.getCanonicalJournalCategoryTotal("soins_combat")
                + static_cast<int>(player.getTitles().size()) / 3;
            practiceOk = (supportActs >= 6);
            practiceLabel = "Vocation de soutien : 6+ contrats, rites, soins ou faits reconnus (" + std::to_string(supportActs) + "/6)";
            break;
        }
        default:
        {
            const int martialActs = player.getCanonicalJournalCategoryTotal("garde_utilisee")
                + player.getCanonicalJournalCategoryTotal("observations_combat")
                + player.getCanonicalJournalCategoryTotal("contrats_proceduraux_total")
                + player.getCanonicalJournalCategoryTotal("entrainement_arme_terrain")
                + player.getVictories();
            practiceOk = (martialActs >= 12);
            practiceLabel = "Pratique de terrain : 12+ faits d'armes, gardes, entraînements ou contrats (" + std::to_string(martialActs) + "/12)";
            break;
        }
    }
    status.checklistLines.push_back(
        std::string(practiceOk ? "[OK] " : "[MANQUE] ") + "4. " + practiceLabel + "."
    );

    // 5. Composants de rituel d'éveil de classe
    const int ironShards = player.getInventory().countMaterialById("runic_iron_shard");
    const int arcaneDust = player.getInventory().countMaterialById("arcane_dust");
    const bool reagentsOk = (ironShards >= 2 && arcaneDust >= 1);
    status.checklistLines.push_back(
        std::string(reagentsOk ? "[OK] " : "[MANQUE] ")
        + "5. Composants de rituel : Éclat de fer runique (" + std::to_string(ironShards) + "/2) et Poussière arcanique (" + std::to_string(arcaneDust) + "/1)."
    );

    status.conditionsMet = (levelOk ? 1 : 0) + (trialOk ? 1 : 0) + (attrOk ? 1 : 0) + (practiceOk ? 1 : 0) + (reagentsOk ? 1 : 0);
    status.readyToEvolve = (status.conditionsMet == status.totalConditions);
    return status;
}

bool CrossTrainingSystem::performClassEvolutionRitual(Player& player, std::vector<std::string>& outLines)
{
    const ClassEvolutionAwakeningStatus status = evaluateClassEvolution(player);
    if (status.alreadyEvolved)
    {
        outLines.insert(outLines.end(), status.checklistLines.begin(), status.checklistLines.end());
        return false;
    }
    if (!status.readyToEvolve)
    {
        outLines.push_back("L'éveil de classe (" + status.currentClassName + " -> " + status.targetClassName + ") demande toutes les preuves ci-dessous (" + std::to_string(status.conditionsMet) + "/" + std::to_string(status.totalConditions) + ") :");
        outLines.insert(outLines.end(), status.checklistLines.begin(), status.checklistLines.end());
        return false;
    }

    if (!player.getInventory().removeMaterialQuantityById("runic_iron_shard", 2)
        || !player.getInventory().removeMaterialQuantityById("arcane_dust", 1))
    {
        outLines.push_back("Impossible de prélever les composants du rituel d'éveil de classe.");
        return false;
    }

    const ClassPowerPack pack = ClassPowerPackSystem::getPackForClass(status.currentClassName);
    const PlayerClass evolved = ClassCatalog::createEvolvedClassFromClass(status.currentClassName);
    const int hpGain = std::max(0, pack.evolvedHpBonus);
    const int minGain = std::max(0, pack.evolvedMinDamageBonus);
    const int maxGain = std::max(0, pack.evolvedMaxDamageBonus);
    const int critGain = std::max(0, pack.evolvedCritBonus);

    player.applyPermanentClassEvolution(evolved.getName(), hpGain, minGain, maxGain, critGain);
    player.recordCanonicalEvent(
        "evolution_classe",
        evolved.getName(),
        status.currentClassName + " -> " + evolved.getName() + " | level=" + std::to_string(player.getLevel()),
        1
    );
    player.recordHistoricalEvent(
        "class_evolution_awakening",
        evolved.getName(),
        "Éveil volontaire de classe accompli au Terrain d'entraînement : " + status.currentClassName + " -> " + evolved.getName() + ".",
        true
    );
    player.grantTitle("Éveil de vocation");

    outLines.push_back("ÉVEIL DE CLASSE ACCOMPLI : " + status.currentClassName + " -> " + evolved.getName() + " !");
    outLines.push_back(pack.evolutionSummary);
    outLines.push_back("Bonus permanents : +" + std::to_string(hpGain) + " PV max, +" + std::to_string(minGain) + "/+" + std::to_string(maxGain) + " dégâts, +" + std::to_string(critGain) + " critique.");
    outLines.push_back("Trophée débloqué : Éveil de vocation !");
    return true;
}
