// EN: External employer-team contract menu and field observation desk extracted from QuestTeamMenu.
// FR: Menu de contrat d'équipe employeuse externe et bureau d'observation de terrain extraits de QuestTeamMenu.

#include "interface/menu/quest/QuestTeamExternalEmploymentMenu.hpp"
#include "interface/menu/quest/QuestTeamMenu.hpp"

#include "combat/group/EmployerTeamDisciplineSystem.hpp"
#include "combat/group/EmployerTeamRosterSystem.hpp"
#include "combat/group/TeamEmploymentMissionSystem.hpp"
#include "combat/group/TeamEmploymentOfferSystem.hpp"
#include "combat/group/TeamEmploymentSystem.hpp"
#include "combat/group/TeamLeadershipSystem.hpp"
#include "core/Console.hpp"
#include "economy/Money.hpp"
#include "entity/Player.hpp"
#include "interface/TerminalInterface.hpp"
#include "interface/menu/common/MessageScreen.hpp"
#include "interface/model/MenuScreen.hpp"
#include "quest/Quest.hpp"
#include "quest/QuestLog.hpp"
#include "world/City.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <map>
#include <string>
#include <vector>

namespace
{
    std::string currentCityName(const Player& player)
    {
        const City* city = City::findById(player.getCurrentCityId());
        return city == nullptr ? "Ville inconnue" : city->getName();
    }

    void recordRecentAction(Player& player, const std::string& baseKey, const std::string& label)
    {
        const std::string key = baseKey + ":day" + std::to_string(player.getWorldDaysElapsed())
            + ":unit" + std::to_string(player.getWorldDayProgressUnits())
            + ":" + std::to_string(player.getCanonicalJournalRecords().size());
        player.recordCanonicalEvent("dernieres_actions", key, label);
    }

    std::string questProgressMethodText(const Quest& quest)
    {
        if (quest.objectiveType == "service") return quest.guildQuest ? "Traite ce service depuis la guilde." : "Retourne parler au PNJ concerné.";
        if (quest.objectiveType == "combat") return "Affronte la cible ou la famille indiquée jusqu'à remplir l'objectif.";
        if (quest.objectiveType == "exploration" || quest.objectiveType == "bestiaire") return "Passe par Exploration et suis la zone conseillée.";
        if (quest.objectiveType == "livraison") return quest.requiredMaterialId.empty() ? "Explore la zone conseillée puis reviens au contact." : "Récupère le matériau demandé puis rends la quête.";
        return "Suis la cible et le lieu conseillés, puis reviens voir le contact.";
    }

    std::string normalizedClassForObservation(const Player& player)
    {
        std::string text = player.getType();
        std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return text;
    }

    bool hasFieldObservationSense(const Player& player)
    {
        const std::string className = normalizedClassForObservation(player);
        return player.hasActiveSkill("combat_observation")
            || player.hasPassiveSkill("field_observer")
            || player.hasPassiveSkill("bestiary_family_reader")
            || player.hasPassiveSkill("guild_route_memory")
            || player.hasPassiveSkill("semi_wolf_tracking")
            || player.hasPassiveSkill("semi_fox_cunning")
            || player.hasPassiveSkill("semi_dog_loyal_scent")
            || player.hasPassiveSkill("semi_cat_reflexes")
            || player.hasPassiveSkill("elven_fine_perception")
            || player.hasPassiveSkill("night_vision")
            || className.find("voleur") != std::string::npos
            || className.find("roublard") != std::string::npos
            || className.find("brigand") != std::string::npos
            || className.find("assassin") != std::string::npos
            || className.find("rôdeur") != std::string::npos
            || className.find("rodeur") != std::string::npos;
    }

    std::vector<Quest> collectActiveReadableQuests(const Player& player)
    {
        std::vector<Quest> active;
        for (const Quest& quest : player.getQuestLog().getQuests())
        {
            if (quest.accepted && !quest.turnedIn && !quest.failed)
            {
                active.push_back(quest);
            }
        }
        return active;
    }

    std::string questLocationForObservation(const Quest& quest)
    {
        if (!quest.location.empty()) return quest.location;
        if (!quest.client.empty()) return "Contact : " + quest.client;
        return "Lieu non précisé";
    }

    std::map<std::string, int> countActiveQuestLocations(const std::vector<Quest>& quests)
    {
        std::map<std::string, int> counts;
        for (const Quest& quest : quests)
        {
            ++counts[questLocationForObservation(quest)];
        }
        return counts;
    }

    void maybeUnlockFieldObservation(Player& player, std::vector<std::string>& lines)
    {
        const int observations = player.getCanonicalJournalCategoryTotal("observations_terrain");
        if (observations >= 3 && !player.hasPassiveSkill("field_observer"))
        {
            player.unlockPassiveSkill("field_observer", "Lecture de terrain");
            lines.push_back("Passif débloqué : Lecture de terrain. Tes observations hors combat renforcent aussi Observation tactique en combat.");
        }
        else
        {
            lines.push_back("Progression Lecture de terrain : " + std::to_string(observations) + "/3 observations utiles.");
        }
    }
}

namespace QuestTeamExternalMenu
{
    std::vector<Quest> collectActiveReadableQuests(const Player& player)
    {
        return ::collectActiveReadableQuests(player);
    }
}

    void openFieldObservationDesk(Player& player)
    {
        while (true)
        {
            const std::vector<Quest> activeQuests = collectActiveReadableQuests(player);
            const std::map<std::string, int> locationCounts = countActiveQuestLocations(activeQuests);
            int groupedLocationCount = 0;
            for (const auto& pair : locationCounts)
            {
                if (pair.second >= 2) ++groupedLocationCount;
            }

            const bool trained = hasFieldObservationSense(player);
            MenuScreen screen("POSTE D'OBSERVATION", "quest.field_observation");
            screen.addLine("Ici, tu lis les contrats, les lieux et les sorties possibles avant de partir. Ce n'est pas une téléportation ni un objectif automatique.");
            screen.addLine("Ville actuelle : " + currentCityName(player) + ".");
            screen.addLine("Lecture actuelle : " + std::string(trained ? "entraînée / intuitive" : "basique") + ".");
            screen.addLine("Quêtes actives lisibles : " + std::to_string(activeQuests.size()) + ". Lieux avec plusieurs objectifs : " + std::to_string(groupedLocationCount) + ".");
            screen.addBackOption("Retour", "quest.field_observation.back");
            screen.addOption(1, "Lire les quêtes actives", "Résumé clair des objectifs, lieux et méthodes probables.", !activeQuests.empty(), "quest.field_observation.active");
            screen.addOption(2, "Repérer les sorties groupées", "Trouver les lieux où plusieurs quêtes peuvent être avancées ensemble.", !activeQuests.empty(), "quest.field_observation.grouped");
            screen.addOption(3, "Faire une ronde d'observation", "Prend 1 moment de la journée. Sert à développer Lecture de terrain et à noter les indices de la ville.", true, "quest.field_observation.round");
            screen.addOption(4, "Conseil d'observation", "Explique comment utiliser Voleur/Rôdeur/Observation sans transformer le jeu en GPS gratuit.", true, "quest.field_observation.help");

            const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis une action d'observation.");
            Console::clear();
            if (choice == 0) return;

            if (choice == 1)
            {
                std::vector<std::string> lines;
                lines.push_back("Lecture : " + std::string(trained ? "assez fine pour donner des méthodes probables" : "simple, sans bonus caché"));
                for (const Quest& quest : activeQuests)
                {
                    lines.push_back("- [" + (quest.rank.empty() ? std::string("?") : quest.rank) + "] " + quest.title + " | " + questLocationForObservation(quest) + ".");
                    if (trained)
                    {
                        lines.push_back("  Objectif : " + quest.objective);
                        lines.push_back("  Comment faire : " + questProgressMethodText(quest));
                    }
                    else
                    {
                        lines.push_back("  Indice : entraîne Observation tactique, Voleur/Rôdeur, ou quelques passifs de perception pour lire plus de détails.");
                    }
                }
                MessageScreen::show("LECTURE DES QUÊTES", "quest.field_observation.active.view", lines, false);
                continue;
            }

            if (choice == 2)
            {
                std::vector<std::string> lines;
                lines.push_back("But : montrer quand spammer le même lieu est bénéfique, sans forcer le joueur.");
                bool anyGrouped = false;
                for (const auto& pair : locationCounts)
                {
                    if (pair.second >= 2)
                    {
                        anyGrouped = true;
                        lines.push_back("- " + pair.first + " : " + std::to_string(pair.second) + " objectif(s) actifs. Même sortie possible.");
                    }
                }
                if (!anyGrouped)
                {
                    lines.push_back("Aucun gros regroupement actuel. Prendre une future quête du même lieu peut devenir intéressant si la récompense ou le risque convient.");
                }
                if (trained)
                {
                    lines.push_back("Lecture entraînée : priorise les lieux où tu peux rendre, récolter ou combattre dans la même sortie.");
                }
                MessageScreen::show("SORTIES GROUPÉES", "quest.field_observation.grouped.view", lines, false);
                continue;
            }

            if (choice == 3)
            {
                player.advanceWorldDayUnits(1);
                player.recordCanonicalEvent("observations_terrain", player.getCurrentCityId(), "Observation de terrain à " + currentCityName(player));
                recordRecentAction(player, "field_observation", "Observation de terrain à " + currentCityName(player));
                std::vector<std::string> lines;
                lines.push_back("Tu prends le temps de lire les traces, les affiches, les routes et les allées entre les comptoirs.");
                lines.push_back("Temps passé : 1 moment de la journée.");
                lines.push_back(player.formatWorldDateTimeLine());
                if (!activeQuests.empty())
                {
                    lines.push_back("Tu notes " + std::to_string(activeQuests.size()) + " quête(s) active(s) sur lesquelles cette lecture peut aider.");
                }
                maybeUnlockFieldObservation(player, lines);
                MessageScreen::show("RONDE D'OBSERVATION", "quest.field_observation.round.done", lines, false);
                continue;
            }

            if (choice == 4)
            {
                MessageScreen::show(
                    "CONSEIL D'OBSERVATION",
                    "quest.field_observation.help.view",
                    {
                        "Observation ne doit pas remplacer le JDR : elle donne des indices de lieu, de risque et de méthode, pas la solution complète.",
                        "Voleur/Roublard/Brigand : utile pour lire les contrats suspects, les coffres, les sorties discrètes et les mauvais coups.",
                        "Rôdeur/Assassin/perception raciale : utile pour routes, traces, doublons de lieu et ennemis avant combat.",
                        "En combat, Observation tactique consomme un vrai tour et une récupération : elle prépare une faille au lieu de juste augmenter les dégâts.",
                        "Après 3 rondes utiles, Lecture de terrain améliore légèrement l'observation en combat et les lectures hors combat. GG, c'est du vrai apprentissage, pas un cheat code."
                    },
                    false
                );
                continue;
            }
        }
    }


namespace QuestTeamExternalMenu
{
    void showExternalTeamEmploymentMenu(Player& player)
    {
        const bool expired = TeamEmploymentSystem::finalizeIfExpired(player);
        if (expired)
        {
            MessageScreen::show(
                "CONTRAT ARRIVÉ À ÉCHÉANCE",
                "team.employment.expired",
                {
                    "Le contrat externe est arrivé à son terme.",
                    "Les périodes de salaire entièrement acquises ont été réglées.",
                    "Tu reprends maintenant la direction de ton groupe personnel."
                },
                false
            );
        }

        TeamEmploymentContract contract = TeamEmploymentSystem::contractFor(player);
        if (!contract.active)
        {
            const TeamEmploymentOffer offer = TeamEmploymentOfferSystem::localOfferFor(player);
            if (!offer.available)
            {
                MessageScreen::show(
                    "ÉQUIPE EMPLOYEUSE",
                    "team.employment.none",
                    {
                        "Tu ne travailles actuellement pour aucune équipe externe.",
                        "Aucune offre locale cohérente n'est disponible ici pour le moment.",
                        "Ton groupe personnel reste sous ta direction."
                    },
                    false
                );
                return;
            }

            MenuScreen offerScreen("OFFRE D'EMPLOI D'ÉQUIPE", "team.employment.offer");
            offerScreen.addLine("Organisation : " + offer.organizationName + ".");
            offerScreen.addLine("Chef : " + offer.leaderName + ".");
            offerScreen.addLine("Rôle proposé : " + offer.roleName + ".");
            offerScreen.addLine("Salaire : " + Money::formatEconomyUnits(offer.salaryEconomyUnits) + " toutes les " + std::to_string(offer.payIntervalDays) + " journée(s).");
            offerScreen.addLine("Durée : " + std::to_string(offer.durationDays) + " journée(s).");
            offerScreen.addLine(offer.description);
            offerScreen.addLine("Ton groupe personnel reste enregistré : ce contrat change l'équipe active et le chef reconnu, pas ton historique de recrues.");
            offerScreen.addBackOption("Refuser pour l'instant", "team.employment.offer.back");
            offerScreen.addOption(1, "Accepter le contrat", "Rejoindre temporairement cette escouade sous l'autorité de son chef.", true, "team.employment.offer.accept");

            const int offerChoice = TerminalInterface::askMenuChoiceFromOptions(offerScreen, "Accepter cette offre d'équipe ?");
            Console::clear();
            if (offerChoice != 1) return;

            const bool confirmed = MessageScreen::askKeywordConfirmation(
                "CONFIRMER LE CONTRAT",
                "team.employment.offer.confirm",
                {
                    "Tu rejoindras " + offer.organizationName + " pour " + std::to_string(offer.durationDays) + " journée(s).",
                    "Le chef reconnu sera " + offer.leaderName + ".",
                    "Tu recevras les ordres et le salaire de cette équipe ; tu ne paieras pas sa masse salariale.",
                    "Tape SIGNER pour accepter le contrat."
                },
                "SIGNER"
            );
            if (!confirmed) return;

            if (!TeamEmploymentOfferSystem::acceptLocalOffer(player))
            {
                MessageScreen::show("CONTRAT IMPOSSIBLE", "team.employment.offer.failed", {"L'offre n'est plus disponible ou ne peut plus être acceptée."}, false);
                return;
            }

            contract = TeamEmploymentSystem::contractFor(player);
            MessageScreen::show(
                "CONTRAT SIGNÉ",
                "team.employment.offer.accepted",
                {
                    "Tu rejoins " + contract.organizationName + ".",
                    "Chef : " + contract.leaderName + ".",
                    "Ton groupe personnel reste conservé en dehors de ce contrat.",
                    "Les missions de l'employeur et le salaire sont désormais accessibles depuis ce menu."
                },
                false
            );
        }

        while (true)
        {
            contract = TeamEmploymentSystem::contractFor(player);
            EmployerTeamRosterSystem::ensureRoster(player);
            TeamEmploymentMissionSystem::synchronizeMissionHistory(player);
            if (!TeamEmploymentSystem::hasActiveContract(player))
            {
                MessageScreen::show(
                    "FIN DU CONTRAT",
                    "team.employment.discipline.dismissed",
                    {
                        "L'équipe a mis fin à ton contrat après plusieurs manquements professionnels.",
                        "Une retenue peut avoir été appliquée uniquement au salaire encore dû ; aucun salaire déjà versé n'est repris.",
                        "Ton groupe personnel redevient ton équipe active."
                    },
                    false
                );
                return;
            }
            contract = TeamEmploymentSystem::contractFor(player);
            const EmployerTeamDisciplineState discipline = EmployerTeamDisciplineSystem::stateFor(player);
            const TeamLeadershipContext leadership = TeamLeadershipSystem::contextFor(player);
            const int duePeriods = TeamEmploymentSystem::dueSalaryPeriods(player);
            const long long dueSalary = TeamEmploymentSystem::dueSalaryEconomyUnits(player);
            const int completedMissions = player.getCanonicalJournalCategoryTotal("team_employment_missions_completed");
            const int failedMissions = player.getCanonicalJournalCategoryTotal("team_employment_missions_failed");
            const bool hasEmployerMission = TeamEmploymentMissionSystem::hasOpenEmployerMission(player);

            MenuScreen screen("ÉQUIPE EMPLOYEUSE", "team.employment.menu");
            screen.addLine("Organisation : " + (contract.organizationName.empty() ? std::string("équipe externe") : contract.organizationName) + ".");
            screen.addLine("Chef : " + TeamLeadershipSystem::leaderDisplayName(player) + " | rôle : " + (contract.roleName.empty() ? std::string("membre") : contract.roleName) + ".");
            screen.addLine("Statut : membre salarié | tu contrôles ton personnage, mais pas l'ordre général de cette équipe.");
            screen.addLine("Salaire : " + Money::formatEconomyUnits(contract.salaryEconomyUnits) + " toutes les " + std::to_string(contract.payIntervalDays) + " journée(s).");
            screen.addLine("Périodes acquises non réglées : " + std::to_string(duePeriods) + " | dû : " + Money::formatEconomyUnits(dueSalary) + ".");
            if (contract.plannedEndDay >= 0)
            {
                screen.addLine("Échéance prévue : jour " + std::to_string(contract.plannedEndDay + 1) + ".");
            }
            else
            {
                screen.addLine("Durée : indéterminée jusqu'à fin de contrat, licenciement ou départ volontaire.");
            }
            screen.addLine("Missions employeur enregistrées : " + std::to_string(completedMissions) + " réussie(s), " + std::to_string(failedMissions) + " échouée(s).");
            screen.addLine("Confiance professionnelle : " + std::to_string(discipline.professionalTrust) + "/100 | avertissements : " + std::to_string(discipline.warnings) + " | statut : " + EmployerTeamDisciplineSystem::standingLabel(player) + ".");
            if (discipline.reserveBattlesRemaining > 0)
            {
                screen.addLine("Décision du chef : liste d'attente pour encore " + std::to_string(discipline.reserveBattlesRemaining) + " combat(s) de service.");
            }
            if (hasEmployerMission)
            {
                screen.addLine("Ordre employeur actif : consulte le journal de quêtes pour les détails et la progression.");
            }
            const EmployerTeamFormation formation = EmployerTeamRosterSystem::formationFor(player, true);
            screen.addLine(formation.playerInReserve
                ? "Formation disponible : le chef t'a placé en liste d'attente ; 3 collègues occupent les places principales et tu observes tant qu'aucune entrée n'est ordonnée."
                : "Formation disponible : toi + " + std::to_string(formation.activeMembers.size()) + " collègue(s) sur les 3 places principales ; réserve " + std::to_string(formation.reserveMembers.size()) + ".");
            if (!formation.activeMembers.empty() && formation.activeMembers.front().leader)
            {
                screen.addLine("Ordre de départ : le chef " + formation.activeMembers.front().name + " joue toujours en premier.");
            }
            screen.addBackOption("Retour", "team.employment.back");
            screen.addOption(1, "Recevoir le salaire dû", duePeriods > 0 ? "L'employeur règle les périodes entièrement acquises." : "Aucune période complète n'est due pour l'instant.", duePeriods > 0, "team.employment.collect_salary");
            screen.addOption(2, "Rappeler mes droits dans cette équipe", "Voir qui commande et ce que le statut salarié change.", true, "team.employment.rights");
            screen.addOption(3, "Recevoir un ordre de mission", hasEmployerMission ? "Un ordre de cette équipe est déjà actif dans ton journal." : "Le chef te confie une mission liée à cette équipe. Le salaire reste séparé de la prime de mission.", !hasEmployerMission, "team.employment.mission");
            screen.addOption(4, "Voir l'escouade employeuse", "Afficher collègues, chef, ligne active, réserve et état individuel.", true, "team.employment.roster");
            screen.addOption(5, "Démissionner", "Quitter l'équipe externe et reprendre la direction du groupe personnel. Les périodes complètes dues sont réglées avant le départ.", true, "team.employment.resign");

            const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis une action liée au contrat.");
            Console::clear();
            if (choice == 0) return;
            if (choice == 1)
            {
                const TeamSalarySettlement settlement = TeamEmploymentSystem::collectDueSalary(player);
                if (settlement.paid)
                {
                    MessageScreen::show(
                        "SALAIRE REÇU",
                        "team.employment.salary.paid",
                        {
                            "Périodes réglées : " + std::to_string(settlement.periodsPaid) + ".",
                            "Montant reçu : " + Money::formatEconomyUnits(settlement.economyUnitsPaid) + ".",
                            "Portefeuille : " + player.getInventory().getWalletLine() + "."
                        },
                        false
                    );
                }
                continue;
            }
            if (choice == 2)
            {
                MessageScreen::show(
                    "STATUT DANS L'ÉQUIPE",
                    "team.employment.rights",
                    {
                        "Chef reconnu : " + TeamLeadershipSystem::leaderDisplayName(player) + ".",
                        "Tu contrôles toujours tes propres décisions et ton propre personnage.",
                        std::string("Ordres tactiques globaux : ") + (leadership.canIssueTacticalOrders ? "autorisés" : "réservés au chef") + ".",
                        std::string("Ordre de passage de l'équipe : ") + (leadership.canArrangePassageOrder ? "modifiable" : "dépend du chef") + ".",
                        std::string("Coûts généraux de l'équipe : ") + (leadership.playerPaysTeamCosts ? "à ta charge" : "pas à ta charge") + ".",
                        "Les missions employeur viennent de cette équipe/organisation, pas d'un panneau générique sans lien.",
                        "Ignorer trop d'ordres ou laisser expirer trop de missions dégrade la confiance : avertissements, liste d'attente puis licenciement sont possibles.",
                        "Un licenciement disciplinaire peut retenir jusqu'à 75 % du salaire encore dû, jamais l'argent déjà versé."
                    },
                    false
                );
                continue;
            }
            if (choice == 3)
            {
                if (TeamEmploymentMissionSystem::assignCurrentMission(player))
                {
                    const std::string missionId = TeamEmploymentMissionSystem::openEmployerMissionId(player);
                    std::string missionTitle = "Ordre de mission";
                    for (const Quest& quest : player.getQuestLog().getQuests())
                    {
                        if (quest.id == missionId)
                        {
                            missionTitle = quest.title;
                            break;
                        }
                    }
                    MessageScreen::show(
                        "ORDRE DE MISSION REÇU",
                        "team.employment.mission.assigned",
                        {
                            missionTitle + ".",
                            "Cette mission vient réellement de " + TeamLeadershipSystem::leaderDisplayName(player) + ".",
                            "Elle apparaît dans le journal de quêtes et suit la progression normale du jeu.",
                            "La prime de mission ne remplace pas ton salaire contractuel."
                        },
                        false
                    );
                }
                continue;
            }
            if (choice == 4)
            {
                const EmployerTeamFormation currentFormation = EmployerTeamRosterSystem::formationFor(player, true);
                const std::vector<EmployerTeamMember> roster = EmployerTeamRosterSystem::rosterFor(player);
                const std::vector<std::string> order = EmployerTeamRosterSystem::openingTurnOrder(player, true);
                std::vector<std::string> lines;
                lines.push_back("Organisation : " + (contract.organizationName.empty() ? std::string("équipe externe") : contract.organizationName) + ".");
                lines.push_back(currentFormation.playerInReserve
                    ? "Règle de combat : le chef t'a placé en liste d'attente ; les 3 places principales sont temporairement occupées par les PNJ de l'équipe."
                    : "Règle de combat : 3 places principales partagées ; le joueur en occupe une et le chef opérationnel joue toujours en premier.");
                std::string orderLine = "Ordre de départ actuel : ";
                for (std::size_t i = 0; i < order.size(); ++i)
                {
                    if (i > 0) orderLine += " -> ";
                    orderLine += order[i];
                }
                if (order.empty()) orderLine += "aucun combattant disponible";
                lines.push_back(orderLine + ".");
                for (const EmployerTeamMember& member : roster)
                {
                    std::string place = "réserve";
                    if (std::any_of(currentFormation.activeMembers.begin(), currentFormation.activeMembers.end(), [&](const EmployerTeamMember& active) { return active.memberId == member.memberId; })) place = "actif";
                    if (!member.available || member.currentHp <= 0) place = "indisponible";
                    lines.push_back(std::string("- ") + (member.leader ? "[CHEF] " : "") + member.name
                        + " | " + member.job
                        + " | niv. " + std::to_string(member.level)
                        + " | PV " + std::to_string(member.currentHp) + "/" + std::to_string(member.maxHp)
                        + " | " + place
                        + " | humeur " + std::to_string(member.mood) + "/100"
                        + " | loyauté " + std::to_string(member.loyalty) + "/100");
                }
                MessageScreen::show("ESCOUADE EMPLOYEUSE", "team.employment.roster", lines, false);
                continue;
            }
            if (choice == 5)
            {
                const bool confirmed = MessageScreen::askKeywordConfirmation(
                    "CONFIRMER LA DÉMISSION",
                    "team.employment.resign.confirm",
                    {
                        "Tu vas quitter " + (contract.organizationName.empty() ? std::string("l'équipe externe") : contract.organizationName) + ".",
                        "Les périodes de salaire entièrement acquises seront réglées avant le départ.",
                        "Tape DEMISSIONNER pour confirmer."
                    },
                    "DEMISSIONNER"
                );
                if (!confirmed) continue;
                TeamEmploymentSystem::resign(player, "demission_du_joueur");
                MessageScreen::show(
                    "DÉMISSION ENREGISTRÉE",
                    "team.employment.resign.done",
                    {
                        "Tu quittes l'équipe employeuse.",
                        "Ton groupe personnel redevient l'équipe active sous ta direction.",
                        "Le contrat et les paiements restent dans l'historique."
                    },
                    false
                );
                return;
            }
        }
    }
}
