// EN: Game companion guide (Dinotofu), activity info screen, interface/session/save quick settings, and Guardian input menu.
// FR: Guide compagnon Dinotofu, écran d'informations d'activité, réglages rapides d'interface/session/sauvegarde et menu du Gardien.

#include "core/Game.hpp"
#include "reward/GiftCodeSystem.hpp"
#include "progression/TournamentSystem.hpp"
#include "core/GameExchangeUiSupport.hpp"

#include "character/RaceCatalog.hpp"
#include "cheat/CheatManager.hpp"
#include "combat/group/AdventurerRecruitPoolSystem.hpp"
#include "world/AccountCharacterEchoSystem.hpp"
#include "core/Console.hpp"
#include "core/UiLocalizationSystem.hpp"
#include "core/Random.hpp"
#include "core/VersionInfo.hpp"
#include "diagnostic/RuntimeLog.hpp"
#include "interface/TerminalColorizer.hpp"
#include "interface/TerminalInterface.hpp"
#include "interface/menu/common/MessageScreen.hpp"
#include "interface/model/MenuScreen.hpp"
#include "progression/DeathRuleRules.hpp"
#include "progression/DifficultyRules.hpp"
#include "progression/DndSystem.hpp"
#include "quest/LocalizedQuestChainSystem.hpp"
#include "save/SaveManager.hpp"

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

namespace
{
    using GameUiSupport::makeUtilityItemData;
    using GameUiSupport::QuitGameRequest;
    using GameUiSupport::ReturnToActivityMenuRequest;
    using GameUiSupport::ReturnToCharacterSelectionRequest;

    std::string guardianAnswerFor(const std::string& rawText)
    {
        std::string normalized;
        normalized.reserve(rawText.size());

        for (unsigned char character : rawText)
        {
            normalized += static_cast<char>(std::tolower(character));
        }

        if (normalized.empty())
        {
            return "Le gardien attend quelques mots avant de répondre.";
        }

        if (normalized.find("bug") != std::string::npos ||
            normalized.find("bloque") != std::string::npos ||
            normalized.find("erreur") != std::string::npos)
        {
            return "Le gardien sent une fissure. Reviens à l'écran précédent, sauvegarde si possible, puis force l'arrêt seulement si le monde ne répond vraiment plus.";
        }

        if (normalized.find("aide") != std::string::npos ||
            normalized.find("perdu") != std::string::npos ||
            normalized.find("quoi faire") != std::string::npos)
        {
            return "Regarde les choix affichés à l'instant présent. Les routes disponibles sont celles que le monde accepte maintenant, pas celles qui appartiennent à un autre écran.";
        }

        if (normalized.find("mort") != std::string::npos ||
            normalized.find("boss") != std::string::npos ||
            normalized.find("combat") != std::string::npos)
        {
            return "Un combat se gagne avant le premier coup : équipement, potions, lecture des indices, puis décision nette quand le tour arrive.";
        }

        return "Le gardien t'entend. Ces mots ne modifient pas encore le monde, mais ils restent au bord de la faille.";
    }

}

void Game::displayActivityInformation() const
{
    while (true)
    {
        MenuScreen screen("INFOS UTILES", "activity.info");
        screen.addSubtitle("Choisis un sujet court au lieu de tout lire d'un coup.");
        screen.addLine("Date : " + mainPlayer.formatWorldDateLine() + " | Moment : " + mainPlayer.formatWorldDayPartLine());
        screen.addLine("Argent séparé : " + mainPlayer.getInventory().getWalletLine());
        screen.addLine("Argent total : " + mainPlayer.getInventory().getWalletTotalLine());
        screen.addBackOption("Retour", "activity.info.back");
        screen.addOption(1, "Où aller ?", "Rappel des grandes catégories du menu principal.", true, "activity.info.where");
        screen.addOption(2, "Journées / temps", "Comprendre les jours, moments et conséquences des activités.", true, "activity.info.time");
        screen.addOption(3, "Argent / économie", "Or, boutiques, stocks, prix, revente et récompenses.", true, "activity.info.money");
        screen.addOption(4, "Combat / exploration", "Différence entre combat volontaire, boss et sortie par biome.", true, "activity.info.terrain");
        screen.addOption(5, "Quêtes / rendre objectifs", "Où voir les quêtes prêtes, principales, secondaires et rendues.", true, "activity.info.quests");
        screen.addOption(6, "PNJ / lieux notables", "Contacts, endroits précis, boutiques et services du monde.", true, "activity.info.locations");

        int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choix invalide. Choisis un sujet affiché.");
        Console::clear();

        if (choice == 0)
        {
            return;
        }

        if (choice == 1)
        {
            MessageScreen::show(
                "OÙ ALLER ?",
                "activity.info.where.detail",
                {
                    "Histoire : route principale guidée et quêtes non refusables.",
                    "Combats : affrontements volontaires contre IA, joueurs, monstres ou boss.",
                    "Exploration : sorties par biome, ressources, traces, coffres et rencontres.",
                    "Personnage : inventaire, titres, compétences actifs/passifs, quêtes acceptées, statistiques et équipe.",
                    "Monde / ville : activité d'exploration sociale pour visiter la guilde, les lieux, PNJ, boutiques, forge, services et entraînement.",
                    "Menu rapide : accès constant au personnage, à la saisie libre, aux options de partie et à la sauvegarde.",
                    "Important : Monde / ville n'est pas dans le menu rapide, car ce sont des lieux à visiter dans le monde."
                }
            );
            continue;
        }

        if (choice == 2)
        {
            MessageScreen::show(
                "JOURNÉES / TEMPS",
                "activity.info.time.detail",
                {
                    "Le monde suit des jours écoulés et des moments de journée.",
                    "Les combats, boss, explorations et certaines activités peuvent faire avancer le temps.",
                    "Certaines quêtes peuvent avoir une date limite ou demander d'attendre pendant des travaux.",
                    "Les rapports de fin de journée apparaissent quand une activité fait vraiment passer le temps."
                }
            );
            continue;
        }

        if (choice == 3)
        {
            MessageScreen::show(
                "ARGENT / ÉCONOMIE",
                "activity.info.money.detail",
                {
                    "Argent séparé : " + mainPlayer.getInventory().getWalletLine(),
                    "Argent total : " + mainPlayer.getInventory().getWalletTotalLine(),
                    "L'argent vient surtout des combats, quêtes, explorations, reventes et événements.",
                    "Les boutiques peuvent changer leurs stocks après les combats ou selon l'état de la ville.",
                    "Le marché noir et certains comptoirs spéciaux pratiquent déjà le troc ou demandent des composants précis.",
                    "L'économie est volontairement surveillée pour éviter que les événements chanceux détruisent les prix."
                }
            );
            continue;
        }

        if (choice == 4)
        {
            MessageScreen::show(
                "COMBAT / EXPLORATION",
                "activity.info.terrain.detail",
                {
                    "Combat : affrontement volontaire contre monstres, IA, joueurs ou boss selon le mode choisi.",
                    "Exploration : sortie de terrain par biome avec plantes, coffres, pièges, traces, ressources et combats inattendus.",
                    "Une quête de terrain, de traces, de plantes ou de route passe généralement par Exploration.",
                    "Les boss représentent une vraie expédition : la fuite y est impossible."
                }
            );
            continue;
        }

        if (choice == 5)
        {
            MessageScreen::show(
                "QUÊTES / OBJECTIFS",
                "activity.info.quests.detail",
                {
                    "Quête principale : objectifs d'histoire non refusables.",
                    "Quêtes à rendre / terminées : section prioritaire pour valider ce qui est prêt.",
                    "Journal complet : filtres actifs, prêtes, guilde, demandes PNJ, combat, exploration, livraison et rendues.",
                    "Une quête peut demander de s'occuper pendant des réparations : combats, services, exploration ou contrats secondaires peuvent alors servir à progresser."
                }
            );
            continue;
        }

        if (choice == 6)
        {
            MessageScreen::show(
                "PNJ / LIEUX NOTABLES",
                "activity.info.locations.detail",
                {
                    "Monde / ville est une activité de visite/exploration sociale, pas une option du menu rapide.",
                    "Boutiques et comptoirs gardent achat, vente, discussion et quêtes du vendeur dans la même visite.",
                    "Lieux, PNJ et services sert pour la guilde, la forge, l'infirmerie, l'auberge, les archives et les contacts de ville.",
                    "Les sorties par biome restent dans Exploration, car ce n'est pas la même action que visiter un lieu précis."
                }
            );
            continue;
        }
    }
}

void Game::displayDinotofuCompanion()
{
    mainPlayer.recordCanonicalEvent("compagnon_dinotofu", "consultation", "Consultation du compagnon Dinotofu", 1);
    mainPlayer.grantTitle("Ami du petit Dinotofu");

    while (true)
    {
        const QuestLog& questLog = mainPlayer.getQuestLog();
        int activeQuestCount = 0;
        int readyQuestCount = 0;
        int guildQuestCount = 0;

        for (const Quest& quest : questLog.getQuests())
        {
            if (quest.turnedIn || quest.failed) continue;
            ++activeQuestCount;
            if (quest.guildQuest) ++guildQuestCount;
            if (quest.completed || (quest.target > 0 && quest.progress >= quest.target)) ++readyQuestCount;
        }

        MenuScreen hub("COMPAGNON DINOTOFU", "utility.dinotofu_companion.menu");
        hub.addSubtitle("Le petit Dinotofu du logo trottine près de ton sac et te regarde d'un air curieux.");
        hub.addLine("Personnage : " + mainPlayer.getName() + " | Niveau " + std::to_string(mainPlayer.getLevel())
            + " | PV " + std::to_string(mainPlayer.getHp()) + "/" + std::to_string(mainPlayer.getMaxHp())
            + " | Quêtes actives : " + std::to_string(activeQuestCount)
            + (readyQuestCount > 0 ? (" (dont " + std::to_string(readyQuestCount) + " prête(s) à rendre !)") : "."));
        hub.addLine("");
        const bool tournamentLockedHints = mainPlayer.isTournamentCharacter();
        if (tournamentLockedHints)
        {
            hub.addLine("Mode Tournoi actif : " + mainPlayer.getTournamentBadgeSummary() + ".");
            hub.addLine("Les conseils et pistes facilitantes de Dinotofu sont désactivés pour préserver l'équité du tournoi.");
            hub.addLine("Seul l'export de rapport technique anonymisé reste disponible.");
        }
        else
        {
            hub.addLine("Conseils rapides de Dinotofu :");
            if (mainPlayer.getHp() * 2 <= std::max(1, mainPlayer.getMaxHp()))
            {
                hub.addLine("- Tes PV sont bas : passe à l'auberge, à l'infirmerie ou prépare une potion avant un gros combat.");
            }
            else
            {
                hub.addLine("- Tu es en forme : tu peux enchaîner PvE, exploration de biome ou contrats de ville sereinement.");
            }
            if (mainPlayer.getUnspentAttributePoints() > 0)
            {
                hub.addLine("- Tu as " + std::to_string(mainPlayer.getUnspentAttributePoints()) + " point(s) d'attribut D&D à répartir (Menu rapide > Personnage > Attributs).");
            }
            else if (readyQuestCount > 0)
            {
                hub.addLine("- " + std::to_string(readyQuestCount) + " quête(s) prête(s) à être rendue(s) pour toucher tes récompenses.");
            }
            else if (!mainPlayer.hasTitle("Aventurier"))
            {
                hub.addLine("- Passe à la Guilde pour l'inscription Aventurier : ça débloque les contrats officiels et demandes de boutiques.");
            }
            else
            {
                hub.addLine("- Pense à visiter les artisans locaux et le journal de quêtes selon la ville où tu te trouves.");
            }
        }
        hub.addBackOption("Laisser Dinotofu se reposer", "utility.dinotofu_companion.back");
        hub.addOption(1, "Que puis-je faire maintenant ? (3 pistes adaptées)",
            tournamentLockedHints
                ? "Désactivé en mode Tournoi (aucun conseil facilitant autorisé)."
                : "Progression, exploration et vie sociale selon ton niveau, ta ville et ton état — sans jamais spoiler.",
            !tournamentLockedHints, "utility.dinotofu_companion.what_now");
        hub.addOption(2, "État rapide & conseils de combat",
            tournamentLockedHints
                ? "Désactivé en mode Tournoi (aucun conseil facilitant autorisé)."
                : "Vérifier PV, lanternes, compétence active, équipement et points d'attributs.",
            !tournamentLockedHints, "utility.dinotofu_companion.status");
        hub.addOption(3, "Exporter un rapport de diagnostic anonymisé",
            "Crée un fichier technique sans données privées ni spoilers (utile en cas de bug).",
            true, "utility.dinotofu_companion.diagnostic");
        if (mainPlayer.isTournamentCharacter())
        {
            hub.addOption(4, "Exporter la fiche de score officielle du tournoi",
                "Génère un fichier horodaté et signé avec ton bilan et tes titres certifiés (" + mainPlayer.getTournamentBadgeSummary() + ").",
                true, "utility.dinotofu_companion.tournament_score");
        }

        const int pick = TerminalInterface::askMenuChoiceFromOptions(hub, "Choisis de quoi discuter avec Dinotofu.");
        Console::clear();
        if (pick == 0)
        {
            return;
        }

        if (pick == 1)
        {
            std::vector<std::string> guide;
            guide.push_back("Dinotofu sort une minuscule carte griffonnée et te propose 3 pistes concrètes, sans t'imposer de route :");
            guide.push_back("");

            // Track 1: Progression & Equipment
            guide.push_back("--- 1. PROGRESSION & ÉQUIPEMENT ---");
            if (mainPlayer.getUnspentAttributePoints() > 0)
            {
                guide.push_back("  * Tu as " + std::to_string(mainPlayer.getUnspentAttributePoints())
                    + " point(s) d'attribut D&D à dépenser (Menu rapide > Personnage > Attributs).");
            }
            if (DndSystem::canReallocateInitialAttributes(mainPlayer))
            {
                guide.push_back("  * Avant le niveau 3, tu peux encore replacer gratuitement tes 6 tirages d'attributs dans Attributs.");
            }
            if (mainPlayer.getHp() * 2 <= std::max(1, mainPlayer.getMaxHp()))
            {
                guide.push_back("  * Priorité survie : tes PV sont bas (" + std::to_string(mainPlayer.getHp()) + "/" + std::to_string(mainPlayer.getMaxHp())
                    + "). Passe à l'auberge ou à l'infirmerie avant un gros combat.");
            }
            else if (mainPlayer.getLevel() < 5)
            {
                guide.push_back("  * Début de parcours : quelques combats PvE ou le Stand d'entraînement te feront vite monter en niveau et débloquer tes premières compétences.");
            }
            else if (mainPlayer.getLevel() < 15)
            {
                guide.push_back("  * Montée en puissance : alterne combats PvE, amélioration d'arme/armure à la boutique ou forge, et premiers défis de guilde.");
            }
            else
            {
                guide.push_back("  * Aventurier confirmé : vise les contrats plus corsés, les boss (vérifie l'avertissement de niveau avant), et les maîtrises organiques.");
            }

            // Track 2: Exploration & World
            guide.push_back("");
            guide.push_back("--- 2. EXPLORATION & MONDE ---");
            if (readyQuestCount > 0)
            {
                guide.push_back("  * Tu as " + std::to_string(readyQuestCount) + " quête(s) prête(s) à rendre ! Passe dans Quêtes pour toucher tes récompenses.");
            }
            else if (activeQuestCount == 0)
            {
                guide.push_back("  * Aucune quête en cours : visite la Guilde ou le tableau de la ville pour prendre un contrat ou lancer une histoire locale.");
            }
            else
            {
                guide.push_back("  * Tu as " + std::to_string(activeQuestCount) + " quête(s) active(s) (dont " + std::to_string(guildQuestCount) + " de guilde) : consulte ton Journal pour l'objectif exact.");
            }
            {
                const int localChainsAvail = LocalizedQuestChainSystem::availableChainCountInCity(mainPlayer, mainPlayer.getCurrentCityId());
                if (localChainsAvail > 0)
                {
                    guide.push_back("  * " + std::to_string(localChainsAvail)
                        + " histoire(s) locale(s) en 3-4 étapes t'attendent ici ! Ouvre Monde / Ville > [93] Histoires locales & Chaînes de quêtes.");
                }
                else
                {
                    guide.push_back("  * Histoires locales : " + std::to_string(LocalizedQuestChainSystem::completedChainCount(mainPlayer))
                        + "/" + std::to_string(LocalizedQuestChainSystem::catalog().size())
                        + " terminée(s). Explore d'autres villes pour débloquer les autres arcs.");
                }
            }
            guide.push_back("  * Chaque ville a ses propres artisans, spécialités régionales et rumeurs : voyager change réellement les services et les prix.");

            // Track 3: Social & Companions (zero marriage/lore spoilers!)
            guide.push_back("");
            guide.push_back("--- 3. VIE SOCIALE & COMPAGNONS ---");
            if (mainPlayer.getLevel() < AdventurerRecruitPoolSystem::MinLevelForTeamSearch)
            {
                guide.push_back("  * Équipe d'aventuriers : verrouillée pour l'instant (déblocable au niveau "
                    + std::to_string(AdventurerRecruitPoolSystem::MinLevelForTeamSearch) + "). Profite d'abord pour te faire un nom en ville.");
            }
            else
            {
                guide.push_back("  * Équipe d'aventuriers : accessible ! Statut actuel : "
                    + AdventurerRecruitPoolSystem::teamRecruitmentModeLabel(AdventurerRecruitPoolSystem::teamRecruitmentMode(mainPlayer))
                    + " (modifiable dans Paramètres).");
            }
            if (mainPlayer.getLevel() < AdventurerRecruitPoolSystem::MinLevelForRomanceSearch)
            {
                guide.push_back("  * Recherche de couple : verrouillée pour l'instant (déblocable au niveau "
                    + std::to_string(AdventurerRecruitPoolSystem::MinLevelForRomanceSearch) + ").");
            }
            else
            {
                guide.push_back("  * Rencontres & relations : accessibles dans les villes (statut actuel : "
                    + AdventurerRecruitPoolSystem::romanceSearchModeLabel(AdventurerRecruitPoolSystem::romanceSearchMode(mainPlayer)) + ").");
            }
            if (mainPlayer.getHestiaStoryState().rescued)
            {
                guide.push_back("  * Hestia est en sécurité (" + mainPlayer.getHestiaStoryState().residence + ") : pense à prendre de ses nouvelles à l'occasion.");
            }

            guide.push_back("");
            guide.push_back("Astuce : si une option paraît grisée dans un menu, son indice t'indique toujours la condition manquante (niveau, lieu ou ressources).");

            RuntimeLog::recordScreen("QUE PUIS-JE FAIRE MAINTENANT", "utility.dinotofu_companion.what_now", guide);
            MessageScreen::show("DINOTOFU — QUE PUIS-JE FAIRE MAINTENANT ?", "utility.dinotofu_companion.what_now", guide, true);
            continue;
        }

        if (pick == 2)
        {
            const int lanternCount = mainPlayer.getInventory().countMaterialById("fire_lantern")
                + mainPlayer.getInventory().countMaterialById("mycelium_lantern");

            std::vector<std::string> lines;
            lines.push_back("Le petit Dinotofu inspecte rapidement ton paquetage.");
            lines.push_back("Personnage : " + mainPlayer.getName() + " | Niveau " + std::to_string(mainPlayer.getLevel())
                + " | PV " + std::to_string(mainPlayer.getHp()) + "/" + std::to_string(mainPlayer.getMaxHp()) + ".");
            lines.push_back("Quêtes actives : " + std::to_string(activeQuestCount)
                + " dont " + std::to_string(guildQuestCount) + " de guilde. Prêtes à rendre : " + std::to_string(readyQuestCount) + ".");

            if (mainPlayer.getHp() * 3 <= std::max(1, mainPlayer.getMaxHp()))
            {
                lines.push_back("Conseil soin : tes PV sont bas. Passe par l'infirmerie, une auberge ou une potion avant de forcer un combat.");
            }
            else if (mainPlayer.getHp() * 2 <= std::max(1, mainPlayer.getMaxHp()))
            {
                lines.push_back("Conseil prudence : tu peux encore agir, mais évite d'empiler exploration dangereuse + boss sans pause.");
            }
            else
            {
                lines.push_back("Conseil rythme : ton état est correct. Tu peux choisir librement entre combat, exploration ou quêtes.");
            }

            if (lanternCount <= 0)
            {
                lines.push_back("Conseil combat : aucune lanterne dans le sac. Les Actions tactiques restent utiles, mais les options lanterne seront verrouillées.");
            }
            else
            {
                lines.push_back("Conseil combat : tu as " + std::to_string(lanternCount) + " lanterne(s). En PvE, Actions tactiques peut les lancer sur une cible ou au sol.");
            }

            if (mainPlayer.getUnlockedActiveSkills().empty())
            {
                if (mainPlayer.isClassSkillReady())
                {
                    lines.push_back("Conseil compétence : ta technique de classe est prête (cooldown 0), mais aucune compétence active supplémentaire n'est encore débloquée.");
                }
                else
                {
                    lines.push_back("Conseil compétence : technique de classe en récupération encore " + std::to_string(mainPlayer.getClassSkillCooldownTurns()) + " tour(s).");
                }
            }
            else if (mainPlayer.isClassSkillReady())
            {
                lines.push_back("Conseil compétence : ta compétence active est disponible (" + std::to_string(mainPlayer.getEquippedActiveSkills().size()) + " équipée(s)).");
            }
            else
            {
                lines.push_back("Conseil compétence : récupération active encore " + std::to_string(mainPlayer.getClassSkillCooldownTurns()) + " tour(s).");
            }

            if (!mainPlayer.getUnlockedActiveSkills().empty() || !mainPlayer.getUnlockedPassiveSkills().empty())
            {
                lines.push_back("Conseil progression : ouvre Menu rapide > Personnage > Compétences pour ajuster tes actifs et passifs.");
            }
            else
            {
                lines.push_back("Conseil progression : tes compétences arriveront via les niveaux, les armes jouées, le stand et l'expérience de terrain.");
            }

            RuntimeLog::recordScreen("COMPAGNON DINOTOFU", "utility.dinotofu_companion", lines);
            MessageScreen::show("DINOTOFU — ÉTAT RAPIDE", "utility.dinotofu_companion.status", lines, true);
            continue;
        }

        if (pick == 3)
        {
            std::string reportPath;
            const bool ok = RuntimeLog::exportAnonymizedDiagnosticReport(
                VersionInfo::currentVersion(),
                getSelectedModeName(),
                mainPlayer.getLevel(),
                mainPlayer.getCurrentCityId(),
                mainPlayer.getName(),
                accountName,
                reportPath
            );
            MessageScreen::show(
                "RAPPORT DE DIAGNOSTIC",
                "utility.dinotofu_companion.diagnostic.done",
                ok
                    ? std::vector<std::string>{
                        "Rapport technique anonymisé généré avec succès :",
                        reportPath,
                        "Il ne contient aucune sauvegarde privée, aucun nom de compte/personnage et aucun spoiler caché."
                    }
                    : std::vector<std::string>{
                        "Impossible d'écrire le rapport de diagnostic pour le moment."
                    },
                true
            );
            continue;
        }

        if (pick == 4 && mainPlayer.isTournamentCharacter())
        {
            std::string scorePath;
            const bool ok = TournamentSystem::exportTournamentScoreSheet(
                mainPlayer,
                accountName,
                selectedDifficulty,
                selectedDeathRule,
                scorePath
            );
            if (ok)
            {
                mainPlayer.grantTitle("Bilan scellé");
                saveCurrentProgress("Export fiche de score tournoi");
            }
            MessageScreen::show(
                "FICHE DE SCORE TOURNOI",
                "utility.dinotofu_companion.tournament_score.done",
                ok
                    ? std::vector<std::string>{
                        "Fiche de score officielle du tournoi exportée avec succès :",
                        scorePath,
                        "Tournoi : " + mainPlayer.getTournamentBadgeSummary() + ".",
                        "Ce fichier contient ton bilan, tes titres certifiés dans la période et une empreinte de vérification."
                    }
                    : std::vector<std::string>{
                        "Impossible d'exporter la fiche de score du tournoi pour le moment."
                    },
                true
            );
            continue;
        }
    }
}


void Game::openQuickSessionOptionsMenu()
{
    while (true)
    {
        MenuScreen screen("OPTIONS DE PARTIE", "utility.quick.session_options");
        screen.addSubtitle("Réglages, gardien, aide et données spéciales");
        screen.addLine("Fréquence des indications : " + mainPlayer.getInterfaceHintFrequencyLabel());
        screen.addBackOption();
        screen.addOption(1, "Paramètres", "Changer la fréquence des indications et les réglages disponibles.", true, "utility.session.settings", makeUtilityItemData(mainPlayer, "settings", "Paramètres", "Réglages modifiables à tout moment."));
        screen.addOption(2, "Parler au gardien / saisie libre", "Écrire une phrase, un choix ou une commande.", true, "utility.session.guardian", makeUtilityItemData(mainPlayer, "guardian", "Gardien du monde", "Saisie libre hors combat."));
        screen.addOption(3, "Compagnon Dinotofu", "Conseils courts selon la situation actuelle.", true, "utility.session.companion", makeUtilityItemData(mainPlayer, "inspect", "Compagnon Dinotofu", "Assistant du logo, utile pour savoir quoi faire ensuite.", "Guide"));
        screen.addOption(4, "Journal technique / diagnostic", "Voir l'emplacement du journal local (utile uniquement en cas de souci technique).", true, "utility.session.beta_log", makeUtilityItemData(mainPlayer, "inspect", "Journal technique", "Chemin du fichier de logs local.", "Logs"));
        screen.addOption(5, "Codes cadeaux & récompenses MJ", "Activer un code cadeau officiel signé (personnage ou compte entier) ou consulter ses récompenses.", true, "utility.session.gifts", makeUtilityItemData(mainPlayer, "reward", "Codes cadeaux MJ", "Codes signés Ed25519 et récompenses de compte opt-in.", "Cadeaux"));

        const bool canSealLatePermadeath =
            !DifficultyRules::isPermanentDeath(selectedDifficulty, selectedDeathRule)
            && mainPlayer.getLevel() >= 12
            && !mainPlayer.isTournamentCharacter();
        if (canSealLatePermadeath)
        {
            screen.addOption(
                7,
                "Sceller le serment de Mort définitive (irréversible)",
                "Passage définitif en Mort définitive (statut spécial distinct du niveau 1 + titre optionnel).",
                true,
                "utility.session.late_permadeath",
                makeUtilityItemData(mainPlayer, "oath", "Serment de Mort définitive tardif", "Passage irréversible en Mort définitive dès le niveau 12.", "Irréversible")
            );
        }

        if (mainPlayer.isAlteredByCheats())
        {
            screen.addOption(6, "Données altérées", "Voir les altérations connues de ce personnage.", true, "utility.session.altered_data", makeUtilityItemData(mainPlayer, "inspect", "Données altérées", "Informations déjà révélées pour ce personnage.", "Altéré"));
        }

        const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis une option de partie.");
        Console::clear();

        if (choice == 0)
        {
            return;
        }
        if (choice == 1)
        {
            mainPlayer.recordCanonicalEvent("menus_parametres_ouverts", "opt_1", "Paramètres interface consultés", 1);
            openInterfaceSettingsMenu();
            continue;
        }
        if (choice == 2)
        {
            mainPlayer.recordCanonicalEvent("menus_parametres_ouverts", "opt_2", "Gardien du monde consulté", 1);
            openGuardianInputMenu();
            continue;
        }
        if (choice == 3)
        {
            mainPlayer.recordCanonicalEvent("menus_parametres_ouverts", "opt_3", "Compagnon Dinotofu consulté", 1);
            displayDinotofuCompanion();
            saveCurrentProgress("Consultation du compagnon Dinotofu");
            continue;
        }
        if (choice == 4)
        {
            mainPlayer.recordCanonicalEvent("menus_parametres_ouverts", "opt_4", "Journal technique / diagnostic consulté", 1);
            MenuScreen diag("JOURNAL TECHNIQUE / DIAGNOSTIC", "utility.session.beta_log.menu");
            diag.addSubtitle("Emplacement : " + RuntimeLog::currentLogPath());
            diag.addLine("Ce fichier enregistre silencieusement les actions et signaux pour aider au diagnostic si besoin ; il peut être supprimé sans risque.");
            diag.addBackOption();
            diag.addOption(1, "Exporter un rapport de diagnostic anonymisé", "Génère un fichier partageable sans sauvegardes privées, sans noms et sans spoilers.", true, "utility.session.beta_log.export");
            const int dpick = TerminalInterface::askMenuChoiceFromOptions(diag, "Choisis une action.");
            Console::clear();
            if (dpick == 1)
            {
                std::string reportPath;
                const bool ok = RuntimeLog::exportAnonymizedDiagnosticReport(
                    VersionInfo::currentVersion(),
                    getSelectedModeName(),
                    mainPlayer.getLevel(),
                    mainPlayer.getCurrentCityId(),
                    mainPlayer.getName(),
                    accountName,
                    reportPath
                );
                MessageScreen::show(
                    "RAPPORT DE DIAGNOSTIC",
                    "utility.session.beta_log.export.done",
                    ok
                        ? std::vector<std::string>{"Rapport anonymisé créé :", reportPath, "Aucune sauvegarde privée ni spoiler n'y figure."}
                        : std::vector<std::string>{"Impossible d'écrire le rapport de diagnostic."},
                    false
                );
            }
            continue;
        }
        if (choice == 5)
        {
            mainPlayer.recordCanonicalEvent("menus_parametres_ouverts", "opt_5", "Codes cadeaux consultés", 1);
            GiftCodeSystem::openGiftMenu(mainPlayer, accountName);
            saveCurrentProgress("Codes cadeaux & récompenses MJ");
            continue;
        }
        if (choice == 6 && mainPlayer.isAlteredByCheats())
        {
            CheatManager::openAlteredDataMenu(mainPlayer, selectedDifficulty, selectedDeathRule);
            saveCurrentProgress("Données altérées");
            continue;
        }
        if (choice == 7 && canSealLatePermadeath)
        {
            MenuScreen confirmScreen("SERMENT DE MORT DÉFINITIVE TARDIF", "utility.session.late_permadeath.confirm");
            confirmScreen.addSubtitle("Décision irréversible — Niveau " + std::to_string(mainPlayer.getLevel()));
            confirmScreen.addLine("Tu t'apprêtes à passer " + mainPlayer.getName() + " en MORT DÉFINITIVE pour toute la suite de son aventure.");
            confirmScreen.addLine("- Si ce personnage meurt au combat, sa partie est définitivement terminée (Registre des morts).");
            confirmScreen.addLine("- Un statut spécial « Serment de Mort définitive tardif (scellé au niv. " + std::to_string(mainPlayer.getLevel()) + ") » sera gravé sur sa fiche.");
            confirmScreen.addLine("- Débloque aussi le titre optionnel « Serment du seuil tardif » (hors complétion ultime).");
            confirmScreen.addBackOption("Annuler et rester en mort non définitive", "utility.session.late_permadeath.cancel");
            confirmScreen.addOption(1, "Sceller irréversiblement la Mort définitive", "Confirmer ce passage définitif.", true, "utility.session.late_permadeath.accept");
            const int confirm = TerminalInterface::askMenuChoiceFromOptions(confirmScreen, "Choix invalide.");
            Console::clear();
            if (confirm == 1)
            {
                selectedDeathRule = DeathRuleMode::Definitive;
                const std::string statusLabel = "Serment de Mort définitive tardif (scellé au niv. " + std::to_string(mainPlayer.getLevel()) + ")";
                mainPlayer.recordCanonicalEvent("statuts_speciaux", "serment_mort_definitive_tardif", statusLabel, mainPlayer.getLevel());
                mainPlayer.recordHistoricalEvent("serment_mort_definitive", "scelle_tardif", statusLabel, true);
                mainPlayer.grantTitle("Serment du seuil tardif");
                saveCurrentProgress("Serment de Mort définitive tardif");
                MessageScreen::show(
                    "SERMENT SCELLÉ",
                    "utility.session.late_permadeath.done",
                    {
                        mainPlayer.getName() + " entre désormais en MORT DÉFINITIVE.",
                        "Statut spécial gravé : " + statusLabel + ".",
                        "Titre optionnel débloqué : Serment du seuil tardif.",
                        "La sauvegarde a été immédiatement mise à jour."
                    },
                    false
                );
            }
            continue;
        }
    }
}

void Game::openQuickSaveOptionsMenu()
{
    while (true)
    {
        MenuScreen screen("OPTIONS DE SAUVEGARDE", "utility.quick.save_options");
        screen.addSubtitle("Sauvegarde et sortie");
        screen.addLine("Personnage : " + mainPlayer.getName());
        screen.addLine("Version de création : " + mainPlayer.getCreatedForVersion());
        screen.addLine("Dernière adaptation : " + mainPlayer.getLastAdaptedVersion());
        screen.addBackOption();
        screen.addOption(1, "Sauvegarder", "Sauvegarder sans quitter la partie.", true, "utility.save.quick", makeUtilityItemData(mainPlayer, "save", "Sauvegarder", "Sauvegarde rapide.", "Disponible"));
        screen.addOption(2, "Sauvegarder et retourner au Menu de voyage", "Sauvegarder puis revenir au Menu de voyage.", true, "utility.save.return_menu", makeUtilityItemData(mainPlayer, "save", "Sauvegarder et retourner au Menu de voyage", "Retour au Menu de voyage sans recréation.", "Disponible"));
        screen.addOption(3, "Sauvegarder et se désincarner (changer de personnage)", "Sauvegarder ce personnage et revenir à la sélection des personnages.", true, "utility.save.change_character", makeUtilityItemData(mainPlayer, "save", "Changer de personnage", "Retour propre à la sélection du personnage.", "Disponible"));
        screen.addOption(4, "Sauvegarder et quitter", "Sauvegarder puis fermer Dinotofu.", true, "utility.save.quit", makeUtilityItemData(mainPlayer, "save", "Sauvegarder et quitter", "Fermeture propre après sauvegarde.", "Disponible"));

        const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis une option de sauvegarde.");
        Console::clear();

        if (choice == 0)
        {
            return;
        }
        if (choice == 1)
        {
            saveCurrentProgress("Sauvegarde rapide hors combat");
            Console::waitForEnter();
            Console::clear();
            continue;
        }
        if (choice == 2)
        {
            savePartyProgress("Sauvegarder et retourner au Menu de voyage");
            throw ReturnToActivityMenuRequest();
        }
        if (choice == 3)
        {
            savePartyProgress("Sauvegarder et changer de personnage");
            throw ReturnToCharacterSelectionRequest();
        }
        if (choice == 4)
        {
            saveCurrentProgress("Sauvegarder et quitter");
            MessageScreen::show(
                "SAUVEGARDE",
                "utility.save_quit.done",
                {"Progression sauvegardée. Fermeture de Dinotofu."},
                false
            );
            throw QuitGameRequest();
        }
    }
}


void Game::openInterfaceSettingsMenu()
{
    bool menuOpen = true;
    while (menuOpen)
    {
        MenuScreen screen("PARAMÈTRES", "utility.settings.menu");
        screen.addSubtitle("Choisis une catégorie pour ouvrir son sous-menu et sélectionner la valeur voulue");
        mainPlayer.forceTerminalImagePolicy();
        const BowDrawStance currentBowStance = DndSystem::bowDrawStanceFor(mainPlayer);
        const bool romanceUnlocked = AdventurerRecruitPoolSystem::canEnableRomanceSearch(mainPlayer);
        const bool teamUnlocked = AdventurerRecruitPoolSystem::canEnableTeamSearch(mainPlayer);

        screen.addLine("Indications : " + mainPlayer.getInterfaceHintFrequencyLabel()
            + " | Combat : " + (mainPlayer.usesConciseCombatDisplay() ? "concis" : "détaillé")
            + " | Pauses : " + Console::getPauseModeLabel());
        screen.addLine("Couleurs ANSI : " + std::string(Console::isAnsiColorUserEnabled() ? "activées" : "désactivées")
            + " | Nom joueur : " + TerminalColorizer::currentPlayerColorLabel()
            + " | Posture arc : " + DndSystem::bowDrawStanceLabel(currentBowStance));
        screen.addLine("Recherche couple : " + AdventurerRecruitPoolSystem::romanceSearchModeLabel(AdventurerRecruitPoolSystem::romanceSearchMode(mainPlayer))
            + " | Statut équipe : " + AdventurerRecruitPoolSystem::teamRecruitmentModeLabel(AdventurerRecruitPoolSystem::teamRecruitmentMode(mainPlayer)));
        screen.addBackOption();

        screen.addOption(1, "Fréquence des indications : " + mainPlayer.getInterfaceHintFrequencyLabel(), "Ouvrir le choix direct (null / faible / normal / forte).", true, "settings.submenu.hints");
        screen.addOption(2, std::string("Affichage combat : ") + (mainPlayer.usesConciseCombatDisplay() ? "concis" : "détaillé"), "Ouvrir le choix direct entre mode détaillé et mode concis.", true, "settings.submenu.combat_display");
        screen.addOption(3, "Vitesse des pauses : " + Console::getPauseModeLabel(), "Ouvrir le choix direct (normal / rapide / instantané).", true, "settings.submenu.pause_speed");
        screen.addOption(4, std::string("Couleurs terminal (ANSI) : ") + (Console::isAnsiColorUserEnabled() ? "activées" : "désactivées"), "Activer ou désactiver les couleurs dans le terminal.", true, "settings.submenu.ansi_colors");
        screen.addOption(5, "Couleur du nom joueur : " + TerminalColorizer::currentPlayerColorLabel(), "Choisir la couleur de ton nom dans le terminal.", true, "settings.player_color");
        screen.addOption(6, "Language: " + UiLocalizationSystem::currentLanguageDisplayName(), "Global local display language / Langue / Idioma (FR / EN / ES / assets/lang/*.lang).", true, "settings.language");
        screen.addOption(7, "Posture de tir à l'arc : " + DndSystem::bowDrawStanceLabel(currentBowStance), "Choisir Tir tendu, Tir précis, ou Demander à chaque tir en combat.", true, "settings.submenu.bow_stance");
        screen.addOption(8, std::string("Titres cachés : ") + (mainPlayer.areHiddenTitlesRevealed() ? "affichés" : "masqués"), "Choisir si les titres secrets restent en ???? ou sont révélés (spoilers).", true, "settings.submenu.titles");
        screen.addOption(9,
            "Recherche de couple : " + AdventurerRecruitPoolSystem::romanceSearchModeLabel(AdventurerRecruitPoolSystem::romanceSearchMode(mainPlayer))
                + (romanceUnlocked ? "" : " [déblocable niv. 25]"),
            "Choisir Ouvert (ON) ou Fermé (OFF).",
            true,
            "settings.submenu.romance_mode");
        screen.addOption(10,
            "Statut d'équipe : " + AdventurerRecruitPoolSystem::teamRecruitmentModeLabel(AdventurerRecruitPoolSystem::teamRecruitmentMode(mainPlayer))
                + (teamUnlocked ? "" : " [déblocable niv. 15]"),
            "Choisir Solo (OFF), Ouvert, Recrutement uniquement ou Recherche d'équipe.",
            true,
            "settings.submenu.team_mode");
        screen.addOption(11,
            "Échos du compte (autres persos) : " + AccountCharacterEchoSystem::echoesSettingLabel(mainPlayer),
            "Autoriser ou non les rencontres RP, duels amicaux IA, recrutement miroir et relations avec tes autres personnages vivants (lecture seule).",
            true,
            "settings.submenu.account_echoes");
        screen.addOption(12, "Images IG : désactivées en terminal", "Verrouillé en mode terminal (supplément visuel réservé à l'IG).", false, "settings.images.terminal_locked");

        const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis un réglage.");
        Console::clear();

        if (choice == 0)
        {
            return;
        }

        if (choice == 1)
        {
            if (mainPlayer.isTournamentCharacter())
            {
                MessageScreen::show(
                    "MODE TOURNOI — INDICATIONS DÉSACTIVÉES",
                    "utility.settings.hints.tournament_locked",
                    {
                        "Ce personnage participe au tournoi : " + mainPlayer.getTournamentBadgeSummary() + ".",
                        "La fréquence des indications reste verrouillée sur « null » (aucun conseil facilitant) en mode Tournoi."
                    }
                );
                continue;
            }
            const std::string cur = mainPlayer.getInterfaceHintFrequency();
            MenuScreen sub("FRÉQUENCE DES INDICATIONS", "utility.settings.hints");
            sub.addSubtitle("Réglage actuel : " + mainPlayer.getInterfaceHintFrequencyLabel());
            sub.addBackOption();
            sub.addOption(1, std::string("null (aucune indication volontaire)") + (cur == "null" ? " [actif]" : ""), "Garde uniquement les alertes vitales et inspections.", true, "settings.hints.null");
            sub.addOption(2, std::string("faible (défaut)") + (cur == "faible" ? " [actif]" : ""), "Rare, utile et non intrusif.", true, "settings.hints.low");
            sub.addOption(3, std::string("normal") + (cur == "normal" ? " [actif]" : ""), "Davantage d'indices sur quêtes, routes et équipement.", true, "settings.hints.normal");
            sub.addOption(4, std::string("forte (fréquent)") + (cur == "forte" ? " [actif]" : ""), "Beaucoup plus de rappels et de guidage.", true, "settings.hints.high");
            const int pick = TerminalInterface::askMenuChoiceFromOptions(sub, "Choisis une fréquence.");
            Console::clear();
            std::string val;
            if (pick == 1) val = "null";
            else if (pick == 2) val = "faible";
            else if (pick == 3) val = "normal";
            else if (pick == 4) val = "forte";
            if (!val.empty())
            {
                mainPlayer.setInterfaceHintFrequency(val);
                TerminalInterface::syncDisplayPreferences(mainPlayer.getInterfaceHintFrequency(), mainPlayer.usesConciseCombatDisplay());
                UiLocalizationSystem::saveGlobalPreferences();
                saveCurrentProgress("Paramètres d'indications");
            }
            continue;
        }

        if (choice == 2)
        {
            const bool concise = mainPlayer.usesConciseCombatDisplay();
            MenuScreen sub("AFFICHAGE COMBAT", "utility.settings.combat_display");
            sub.addSubtitle(std::string("Mode actuel : ") + (concise ? "concis" : "détaillé"));
            sub.addBackOption();
            sub.addOption(1, std::string("Détaillé") + (!concise ? " [actif]" : ""), "Affiche les explications complètes des actions de combat.", true, "settings.combat.detailed");
            sub.addOption(2, std::string("Concis") + (concise ? " [actif]" : ""), "Privilégie le nom des actions et leurs effets utiles.", true, "settings.combat.concise");
            const int pick = TerminalInterface::askMenuChoiceFromOptions(sub, "Choisis un mode d'affichage combat.");
            Console::clear();
            if (pick == 1 || pick == 2)
            {
                mainPlayer.setConciseCombatDisplay(pick == 2);
                TerminalInterface::syncDisplayPreferences(mainPlayer.getInterfaceHintFrequency(), mainPlayer.usesConciseCombatDisplay());
                UiLocalizationSystem::saveGlobalPreferences();
                if (mainPlayer.usesConciseCombatDisplay() && Console::getPauseMode() == ConsolePauseMode::Instant)
                {
                    mainPlayer.grantTitle("Mode turbo enclenché");
                }
                saveCurrentProgress("Affichage combat");
            }
            continue;
        }

        if (choice == 3)
        {
            const ConsolePauseMode cur = Console::getPauseMode();
            MenuScreen sub("VITESSE DES PAUSES", "utility.settings.pause_speed");
            sub.addSubtitle("Vitesse actuelle : " + Console::getPauseModeLabel());
            sub.addBackOption();
            sub.addOption(1, std::string("Normal (1s)") + (cur == ConsolePauseMode::Normal ? " [actif]" : ""), "Rythme posé classique.", true, "settings.pause.normal");
            sub.addOption(2, std::string("Rapide (0.35s)") + (cur == ConsolePauseMode::Fast ? " [actif]" : ""), "Transitions fluides sans attente longue.", true, "settings.pause.fast");
            sub.addOption(3, std::string("Instantané (0s)") + (cur == ConsolePauseMode::Instant ? " [actif]" : ""), "Aucune pause automatique en combat/événement.", true, "settings.pause.instant");
            const int pick = TerminalInterface::askMenuChoiceFromOptions(sub, "Choisis une vitesse de pause.");
            Console::clear();
            if (pick >= 1 && pick <= 3)
            {
                const ConsolePauseMode next = (pick == 1) ? ConsolePauseMode::Normal
                    : (pick == 2 ? ConsolePauseMode::Fast : ConsolePauseMode::Instant);
                Console::setPauseMode(next);
                UiLocalizationSystem::saveGlobalPreferences();
                if (next == ConsolePauseMode::Instant && mainPlayer.usesConciseCombatDisplay())
                {
                    mainPlayer.grantTitle("Mode turbo enclenché");
                }
            }
            continue;
        }

        if (choice == 4)
        {
            const bool enabled = Console::isAnsiColorUserEnabled();
            MenuScreen sub("COULEURS TERMINAL (ANSI)", "utility.settings.ansi_colors");
            sub.addSubtitle(std::string("État actuel : ") + (enabled ? "activées" : "désactivées"));
            sub.addBackOption();
            sub.addOption(1, std::string("Activées (auto TTY)") + (enabled ? " [actif]" : ""), "Couleurs contextuelles (combat, boutiques, argent, PV, nom joueur).", true, "settings.ansi.on");
            sub.addOption(2, std::string("Désactivées") + (!enabled ? " [actif]" : ""), "Affichage texte brut monochrome.", true, "settings.ansi.off");
            const int pick = TerminalInterface::askMenuChoiceFromOptions(sub, "Choisis un état.");
            Console::clear();
            if (pick == 1 || pick == 2)
            {
                Console::setAnsiColorUserEnabled(pick == 1);
                UiLocalizationSystem::saveGlobalPreferences();
            }
            continue;
        }

        if (choice == 5)
        {
            const std::vector<PlayerColorOption>& colors = TerminalColorizer::availablePlayerColors();
            MenuScreen colorScreen("COULEUR DU NOM JOUEUR", "utility.settings.player_color");
            colorScreen.addSubtitle("Couleur par défaut : Cyan vif (modifiable à tout moment)");
            colorScreen.addLine("Aperçu combat : " + mainPlayer.getName() + " inflige 24 dégâts, soigne +18 PV et monte à CA 17.");
            colorScreen.addLine("Couleurs contextuelles : ton nom, argent/XP (or), PV (dégradé vert/orange/rouge), ennemis en combat (rouge), objets en boutique/loot.");
            colorScreen.addBackOption();
            for (std::size_t idx = 0; idx < colors.size(); ++idx)
            {
                const bool active = (colors[idx].id == TerminalColorizer::currentPlayerColorId());
                colorScreen.addOption(
                    static_cast<int>(idx + 1),
                    colors[idx].label + (active ? " [actif]" : ""),
                    "Applique cette couleur au nom de " + mainPlayer.getName() + " dans tout le terminal.",
                    true,
                    "settings.player_color." + colors[idx].id
                );
            }
            const int colorChoice = TerminalInterface::askMenuChoiceFromOptions(colorScreen, "Choisis une couleur.");
            Console::clear();
            if (colorChoice >= 1 && colorChoice <= static_cast<int>(colors.size()))
            {
                const std::string chosenColorId = colors[static_cast<std::size_t>(colorChoice - 1)].id;
                TerminalColorizer::setPlayerColorId(chosenColorId, true);
                mainPlayer.recordCanonicalEvent("couleurs_nom_changees", chosenColorId, "Couleur du nom joueur changée", 1);
                mainPlayer.grantTitle("C'est moi ou ça brille ?");
                saveCurrentProgress("Couleur du nom joueur");
            }
            continue;
        }

        if (choice == 6)
        {
            const std::string beforeLang = UiLocalizationSystem::currentLanguageCode();
            UiLocalizationSystem::openLanguageSelector(false);
            if (UiLocalizationSystem::currentLanguageCode() != beforeLang)
            {
                mainPlayer.recordCanonicalEvent("langues_testees", beforeLang, "Langue d'affichage testée", 1);
                mainPlayer.recordCanonicalEvent("langues_testees", UiLocalizationSystem::currentLanguageCode(), "Langue d'affichage testée", 1);
                mainPlayer.grantTitle("Hablo Dinotofu");
                saveCurrentProgress("Langue d'affichage");
            }
            continue;
        }

        if (choice == 7)
        {
            MenuScreen sub("POSTURE DE TIR À L'ARC", "utility.settings.bow_stance");
            sub.addSubtitle("Mode actuel : " + DndSystem::bowDrawStanceLabel(currentBowStance));
            sub.addBackOption();
            sub.addOption(1, std::string("Tir tendu (-DEX/4 précision, +FOR/2 dégâts)") + (currentBowStance == BowDrawStance::PowerDraw ? " [actif]" : ""), "Privilégie la puissance de tension de corde.", true, "settings.bow.power");
            sub.addOption(2, std::string("Tir précis (visée DEX pure)") + (currentBowStance == BowDrawStance::PreciseAim ? " [actif]" : ""), "Privilégie la précision sur les points faibles.", true, "settings.bow.precise");
            sub.addOption(3, std::string("Demander à chaque tir en combat") + (currentBowStance == BowDrawStance::AskEachShot ? " [actif]" : ""), "Ouvre un choix rapide Tir précis / Tir tendu avant chaque tir d'arc.", true, "settings.bow.ask");
            const int pick = TerminalInterface::askMenuChoiceFromOptions(sub, "Choisis le mode de tir à l'arc.");
            Console::clear();
            if (pick >= 1 && pick <= 3)
            {
                const BowDrawStance next = (pick == 1) ? BowDrawStance::PowerDraw
                    : (pick == 2 ? BowDrawStance::PreciseAim : BowDrawStance::AskEachShot);
                DndSystem::setBowDrawStance(mainPlayer, next);
                saveCurrentProgress("Posture de tir à l'arc");
            }
            continue;
        }

        if (choice == 8)
        {
            const bool revealed = mainPlayer.areHiddenTitlesRevealed();
            MenuScreen sub("TITRES CACHÉS (SPOILERS)", "utility.settings.titles");
            sub.addSubtitle(std::string("État actuel : ") + (revealed ? "affichés" : "masqués"));
            sub.addBackOption();
            sub.addOption(1, std::string("Masqués (\?\?\?\?) — recommandé") + (!revealed ? " [actif]" : ""), "Préserve les découvertes et secrets du jeu.", true, "settings.titles.hide");
            sub.addOption(2, std::string("Affichés (spoilers autorisés)") + (revealed ? " [actif]" : ""), "Révèle les noms et conditions des titres secrets après confirmation.", true, "settings.titles.show");
            const int pick = TerminalInterface::askMenuChoiceFromOptions(sub, "Choisis un mode.");
            Console::clear();
            if (pick == 1 && revealed)
            {
                mainPlayer.setRevealHiddenTitles(false);
                saveCurrentProgress("Masquage des titres secrets");
            }
            else if (pick == 2 && !revealed)
            {
                const bool confirmed = MessageScreen::askKeywordConfirmation(
                    "ATTENTION — SPOILERS",
                    "utility.settings.titles.spoiler_warning",
                    {
                        "Cette action comporte des risques de spoil sur l'histoire et le contenu général du jeu.",
                        "Tape SPOILER pour confirmer que tu acceptes de voir les titres cachés."
                    },
                    "SPOILER"
                );
                if (confirmed)
                {
                    mainPlayer.setRevealHiddenTitles(true);
                    saveCurrentProgress("Affichage volontaire des titres secrets");
                }
            }
            continue;
        }

        if (choice == 9)
        {
            const RomanceSearchMode cur = AdventurerRecruitPoolSystem::romanceSearchMode(mainPlayer);
            MenuScreen sub("RECHERCHE DE COUPLE", "utility.settings.romance_mode");
            sub.addSubtitle("Statut actuel : " + AdventurerRecruitPoolSystem::romanceSearchModeLabel(cur));
            sub.addBackOption();
            sub.addOption(1, std::string("Fermé (OFF — défaut)") + (cur == RomanceSearchMode::Closed ? " [actif]" : ""), "Pas de rencontres romantiques inutiles (hors ~10 % de PNJ têtus).", true, "settings.romance.off");
            sub.addOption(2, std::string("Ouvert (ON)") + (cur == RomanceSearchMode::Open ? " [actif]" : ""), "Autorise les rencontres romantiques dans toutes les villes (déblocable au niveau 25).", true, "settings.romance.on");
            const int pick = TerminalInterface::askMenuChoiceFromOptions(sub, "Choisis un statut romance.");
            Console::clear();
            if (pick == 1 || pick == 2)
            {
                const RomanceSearchMode next = (pick == 2) ? RomanceSearchMode::Open : RomanceSearchMode::Closed;
                std::string reason;
                if (!AdventurerRecruitPoolSystem::trySetRomanceSearchMode(mainPlayer, next, reason))
                {
                    MessageScreen::show("RECHERCHE DE COUPLE", "utility.settings.romance_mode.locked", {reason}, false);
                }
                else
                {
                    saveCurrentProgress("Préférence romance");
                }
            }
            continue;
        }

        if (choice == 10)
        {
            const TeamRecruitmentMode cur = AdventurerRecruitPoolSystem::teamRecruitmentMode(mainPlayer);
            MenuScreen sub("STATUT D'ÉQUIPE", "utility.settings.team_mode");
            sub.addSubtitle("Statut actuel : " + AdventurerRecruitPoolSystem::teamRecruitmentModeLabel(cur));
            sub.addBackOption();
            sub.addOption(1, std::string("Solo (OFF — défaut)") + (cur == TeamRecruitmentMode::SoloOnly ? " [actif]" : ""), "Aucune sollicitation d'équipe (hors ~10 % têtus).", true, "settings.team.solo");
            sub.addOption(2, std::string("Ouvert (recrutement + recherche)") + (cur == TeamRecruitmentMode::OpenBoth ? " [actif]" : ""), "Activé dès le niveau 15 : tu recrutes et peux être recruté.", true, "settings.team.both");
            sub.addOption(3, std::string("Recrutement uniquement") + (cur == TeamRecruitmentMode::RecruitingOnly ? " [actif]" : ""), "Activé dès le niveau 15 : tu cherches des membres pour ton groupe.", true, "settings.team.recruiting");
            sub.addOption(4, std::string("Recherche d'équipe uniquement") + (cur == TeamRecruitmentMode::SeekingTeamOnly ? " [actif]" : ""), "Activé dès le niveau 15 : tu cherches une équipe qui recrute.", true, "settings.team.seeking");
            const int pick = TerminalInterface::askMenuChoiceFromOptions(sub, "Choisis un statut d'équipe.");
            Console::clear();
            if (pick >= 1 && pick <= 4)
            {
                TeamRecruitmentMode next = TeamRecruitmentMode::SoloOnly;
                if (pick == 2) next = TeamRecruitmentMode::OpenBoth;
                else if (pick == 3) next = TeamRecruitmentMode::RecruitingOnly;
                else if (pick == 4) next = TeamRecruitmentMode::SeekingTeamOnly;
                std::string reason;
                if (!AdventurerRecruitPoolSystem::trySetTeamRecruitmentMode(mainPlayer, next, reason))
                {
                    MessageScreen::show("STATUT D'ÉQUIPE", "utility.settings.team_mode.locked", {reason}, false);
                }
                else
                {
                    saveCurrentProgress("Statut équipe");
                }
            }
            continue;
        }

        if (choice == 11)
        {
            const bool cur = AccountCharacterEchoSystem::areEchoesEnabled(mainPlayer);
            AccountCharacterEchoSystem::setEchoesEnabled(mainPlayer, !cur);
            saveCurrentProgress("Échos du compte");
            MessageScreen::show(
                "ÉCHOS DU COMPTE",
                "utility.settings.account_echoes.updated",
                {
                    "Rencontres avec tes autres personnages du compte : " + AccountCharacterEchoSystem::echoesSettingLabel(mainPlayer) + ".",
                    "Rappel : les autres sauvegardes ne sont jamais modifiées ; tout reste isolé en miroir dans cette partie."
                },
                false
            );
            continue;
        }

        if (choice == 12)
        {
            mainPlayer.forceTerminalImagePolicy();
            MessageScreen::show(
                "IMAGES VERROUILLÉES",
                "utility.settings.images.terminal_locked",
                {
                    "Le terminal n'affiche pas d'images et ne peut pas les activer.",
                    "L'IG utilisera les images uniquement comme couche visuelle supplémentaire sans retirer d'information textuelle."
                }
            );
            continue;
        }
    }
}


void Game::openGuardianInputMenu()
{
    MenuScreen screen("GARDIEN DU MONDE", "utility.guardian.input");
    screen.addSubtitle("Saisie libre hors combat");
    screen.addLine("Écris ce que tu veux transmettre au bord du monde.");
    screen.addLine("Le gardien répondra si ce n'est pas une commande reconnue.");
    screen.setTextInput("Choix, texte ou commande", "Saisie libre", true, 0, 120);

    TerminalInterface::renderMenuScreen(screen);

    std::string input;
    Console::readLine(input, true);
    Console::clear();

    if (CheatManager::tryActivateHiddenCode(mainPlayer, selectedDifficulty, selectedDeathRule, input))
    {
        saveCurrentProgress("Saisie du gardien");
        Console::waitForEnter();
        Console::clear();
        return;
    }

    MessageScreen::show(
        "GARDIEN DU MONDE",
        "utility.guardian.reply",
        {guardianAnswerFor(input)}
    );
}

