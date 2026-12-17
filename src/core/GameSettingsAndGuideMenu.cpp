// EN: Game companion guide (Dinotofu), activity info screen, interface/session/save quick settings, and Guardian input menu.
// FR: Guide compagnon Dinotofu, écran d'informations d'activité, réglages rapides d'interface/session/sauvegarde et menu du Gardien.

#include "core/Game.hpp"
#include "core/GameExchangeUiSupport.hpp"

#include "character/RaceCatalog.hpp"
#include "cheat/CheatManager.hpp"
#include "combat/group/AdventurerRecruitPoolSystem.hpp"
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
    const QuestLog& questLog = mainPlayer.getQuestLog();
    int activeQuestCount = 0;
    int readyQuestCount = 0;
    int guildQuestCount = 0;

    for (const Quest& quest : questLog.getQuests())
    {
        if (quest.turnedIn || quest.failed)
        {
            continue;
        }

        ++activeQuestCount;
        if (quest.guildQuest)
        {
            ++guildQuestCount;
        }
        if (quest.completed || (quest.target > 0 && quest.progress >= quest.target))
        {
            ++readyQuestCount;
        }
    }

    const int lanternCount = mainPlayer.getInventory().countMaterialById("fire_lantern")
        + mainPlayer.getInventory().countMaterialById("mycelium_lantern");

    std::vector<std::string> lines;
    lines.push_back("Le petit Dinotofu du logo trottine près de ton sac et pointe une direction avec sa patte.");
    lines.push_back("Rôle actuel : guide léger. Il conseille, mais il ne joue jamais à ta place.");
    lines.push_back("Personnage : " + mainPlayer.getName() + " | Niveau " + std::to_string(mainPlayer.getLevel()) + " | PV " + std::to_string(mainPlayer.getHp()) + "/" + std::to_string(mainPlayer.getMaxHp()) + ".");
    lines.push_back("Quêtes actives : " + std::to_string(activeQuestCount) + " dont " + std::to_string(guildQuestCount) + " de guilde. Prêtes à rendre : " + std::to_string(readyQuestCount) + ".");
    lines.push_back("Journal beta : " + RuntimeLog::currentLogPath() + ".");

    if (mainPlayer.getHp() * 3 <= std::max(1, mainPlayer.getMaxHp()))
    {
        lines.push_back("Conseil soin : tes PV sont bas. Passe par l'infirmerie, une auberge, une potion ou une activité moins risquée avant de forcer un boss.");
    }
    else if (mainPlayer.getHp() * 2 <= std::max(1, mainPlayer.getMaxHp()))
    {
        lines.push_back("Conseil prudence : tu peux encore agir, mais évite d'empiler exploration dangereuse + boss sans pause.");
    }
    else
    {
        lines.push_back("Conseil rythme : ton état est correct. Tu peux choisir entre combat, exploration ou validation de quêtes selon ton objectif.");
    }

    if (readyQuestCount > 0)
    {
        lines.push_back("Conseil quête : tu as au moins un objectif prêt. Va dans Quêtes pour rendre avant d'oublier la récompense.");
    }
    else if (activeQuestCount == 0)
    {
        lines.push_back("Conseil départ : aucune quête active. Va voir la guilde, les PNJ notables ou le comptoir mercenaire pour cadrer une sortie.");
    }
    else
    {
        lines.push_back("Conseil objectif : regarde le journal complet si tu ne sais plus si la suite demande combat, exploration, livraison ou dialogue.");
    }

    if (lanternCount <= 0)
    {
        lines.push_back("Conseil combat : aucune lanterne dans le sac. Les Actions tactiques restent utiles, mais les options lanterne seront verrouillées.");
    }
    else
    {
        lines.push_back("Conseil combat : tu as " + std::to_string(lanternCount) + " lanterne(s). En PvE, Actions tactiques peut les lancer sur une cible ou au sol.");
    }

    if (mainPlayer.isClassSkillReady())
    {
        lines.push_back("Conseil compétence : ta compétence active est disponible. Pense à l'utiliser pour éviter le spam attaque normale.");
    }
    else
    {
        lines.push_back("Conseil compétence : récupération active encore " + std::to_string(mainPlayer.getClassSkillCooldownTurns()) + " tour(s). Les actions tactiques peuvent combler ce temps.");
    }

    if (!mainPlayer.getUnlockedActiveSkills().empty() || !mainPlayer.getUnlockedPassiveSkills().empty())
    {
        lines.push_back("Conseil progression : ouvre Menu rapide > Personnage > Compétences - actifs / passifs pour gérer ton loadout.");
    }
    else
    {
        lines.push_back("Conseil progression : tes compétences vont surtout venir du niveau, des armes jouées, du stand et de certaines expériences de terrain.");
    }

    lines.push_back("Conseil retour beta : si un testeur veut expliquer un bug, demande-lui aussi le fichier de journal local indiqué plus haut.");

    RuntimeLog::recordScreen("COMPAGNON DINOTOFU", "utility.dinotofu_companion", lines);
    mainPlayer.recordCanonicalEvent("compagnon_dinotofu", "consultation", "Consultation du compagnon Dinotofu", 1);
    mainPlayer.grantTitle("Ami du petit Dinotofu");

    MessageScreen::show(
        "COMPAGNON DINOTOFU",
        "utility.dinotofu_companion",
        lines,
        false
    );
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
        screen.addOption(4, "Journal bêta", "Voir où trouver le journal de session à envoyer au dev.", true, "utility.session.beta_log", makeUtilityItemData(mainPlayer, "inspect", "Journal bêta", "Chemin du fichier de logs local à envoyer en cas de bug.", "Logs"));

        if (mainPlayer.isAlteredByCheats())
        {
            screen.addOption(5, "Données altérées", "Voir les altérations connues de ce personnage.", true, "utility.session.altered_data", makeUtilityItemData(mainPlayer, "inspect", "Données altérées", "Informations déjà révélées pour ce personnage.", "Altéré"));
        }

        const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis une option de partie.");
        Console::clear();

        if (choice == 0)
        {
            return;
        }
        if (choice == 1)
        {
            openInterfaceSettingsMenu();
            continue;
        }
        if (choice == 2)
        {
            openGuardianInputMenu();
            continue;
        }
        if (choice == 3)
        {
            displayDinotofuCompanion();
            saveCurrentProgress("Consultation du compagnon Dinotofu");
            continue;
        }
        if (choice == 4)
        {
            MessageScreen::show(
                "JOURNAL BÊTA",
                "utility.session.beta_log.detail",
                {
                    "Fichier local à envoyer au dev si un combat, une exploration ou un menu bug :",
                    RuntimeLog::currentLogPath(),
                    "Le fichier est recréé pendant la session et peut être supprimé sans danger."
                },
                false
            );
            continue;
        }
        if (choice == 5 && mainPlayer.isAlteredByCheats())
        {
            CheatManager::openAlteredDataMenu(mainPlayer, selectedDifficulty, selectedDeathRule);
            saveCurrentProgress("Données altérées");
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
        screen.addOption(3, "Sauvegarder et quitter", "Sauvegarder puis fermer Dinotofu.", true, "utility.save.quit", makeUtilityItemData(mainPlayer, "save", "Sauvegarder et quitter", "Fermeture propre après sauvegarde.", "Disponible"));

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
        screen.addSubtitle("Réglages modifiables à tout moment");
        mainPlayer.forceTerminalImagePolicy();
        screen.addLine("Fréquence actuelle des indications : " + mainPlayer.getInterfaceHintFrequencyLabel());
        screen.addLine(std::string("Affichage combat : ") + (mainPlayer.usesConciseCombatDisplay() ? "concis" : "détaillé"));
        screen.addLine("Vitesse des pauses : " + Console::getPauseModeLabel() + " | Couleurs terminal (ANSI) : " + std::string(Console::isAnsiColorUserEnabled() ? "activées (auto TTY)" : "désactivées"));
        screen.addLine("Couleur du nom joueur : " + TerminalColorizer::currentPlayerColorLabel() + " | Aperçu : " + mainPlayer.getName() + " (+25 PV soin, 18 dégâts, CA 16, Hestia).");
        screen.addLine("Recherche couple : " + AdventurerRecruitPoolSystem::romanceSearchModeLabel(AdventurerRecruitPoolSystem::romanceSearchMode(mainPlayer))
            + " | Statut équipe : " + AdventurerRecruitPoolSystem::teamRecruitmentModeLabel(AdventurerRecruitPoolSystem::teamRecruitmentMode(mainPlayer)));
        screen.addLine("Images : désactivées en terminal, non activables depuis le terminal.");
        screen.addLine("Règle images : elles seront toujours un supplément visuel. Aucune info ne doit disparaître si elles sont activées en IG.");
        screen.addLine("null : aucune indication volontaire hors inspection ou avertissement vital.");
        screen.addLine("faible : valeur par défaut, seulement les alertes importantes ou contextes très liés.");
        screen.addLine("normal : un peu plus d'indices sur quêtes, routes et équipement.");
        screen.addLine("forte : plus bavard, utile si tu veux beaucoup de guidage.");
        screen.addBackOption();
        screen.addOption(1, "Fréquence : null", "Désactive les indications volontaires autant que possible.", true, "settings.hints.null");
        screen.addOption(2, "Fréquence : faible", "Réglage par défaut : rare, surtout utile et non intrusif.", true, "settings.hints.low");
        screen.addOption(3, "Fréquence : normal", "Affiche davantage d'indices contextuels.", true, "settings.hints.normal");
        screen.addOption(4, "Fréquence : forte", "Affiche beaucoup plus d'indications et rappels.", true, "settings.hints.high");
        screen.addOption(5, "Images IG : désactivées", "Verrouillé en terminal : les images ne servent qu'à l'IG et ne remplacent jamais les informations textuelles.", false, "settings.images.terminal_locked");
        screen.addOption(6,
            std::string("Titres cachés : ") + (mainPlayer.areHiddenTitlesRevealed() ? "affichés" : "masqués"),
            mainPlayer.areHiddenTitlesRevealed()
                ? "Affiche volontairement le nom et la condition des titres normalement cachés. Peut révéler histoire, boss, factions et systèmes rares."
                : "Par défaut les titres secrets restent en ????. L'activation peut spoiler l'histoire et le contenu général du jeu.",
            true,
            "settings.titles.spoilers");
        screen.addOption(7,
            std::string("Affichage combat : ") + (mainPlayer.usesConciseCombatDisplay() ? "concis" : "détaillé"),
            mainPlayer.usesConciseCombatDisplay()
                ? "Affiche surtout le nom des actions et leurs effets utiles. Réactive le mode détaillé si tu veux davantage d'explications."
                : "Réduit les descriptions de combat aux effets importants pour éviter le spam d'informations.",
            true,
            "settings.combat_display");
        screen.addOption(8,
            "Vitesse des pauses : " + Console::getPauseModeLabel(),
            "Cycle entre normal (1s), rapide (0.35s) et instantané (0s) pour les temps d'attente en combat.",
            true,
            "settings.pause_speed");
        screen.addOption(9,
            std::string("Couleurs terminal (ANSI) : ") + (Console::isAnsiColorUserEnabled() ? "activées" : "désactivées"),
            "Active ou désactive les couleurs ANSI en terminal (reste automatiquement désactivé hors TTY et en IG).",
            true,
            "settings.ansi_colors");
        screen.addOption(10,
            "Language: " + UiLocalizationSystem::currentLanguageDisplayName(),
            "Global local display language (FR, EN, or external assets/lang/<code>.lang packs).",
            true,
            "settings.language");
        screen.addOption(11,
            "Couleur du nom joueur : " + TerminalColorizer::currentPlayerColorLabel(),
            "Personnalise la couleur de ton nom en terminal (soins=vert, dégâts=rouge, défense=bleu, alliés=bleu ciel, ennemis=rouge).",
            true,
            "settings.player_color");
        const bool romanceUnlocked = AdventurerRecruitPoolSystem::canEnableRomanceSearch(mainPlayer);
        const bool teamUnlocked = AdventurerRecruitPoolSystem::canEnableTeamSearch(mainPlayer);
        screen.addOption(12,
            "Recherche de couple : " + AdventurerRecruitPoolSystem::romanceSearchModeLabel(AdventurerRecruitPoolSystem::romanceSearchMode(mainPlayer))
                + (romanceUnlocked ? "" : " [flirts niv. 25 / mariage niv. 30]"),
            "OFF par défaut, flirts activables au niveau 25 et mariage au niveau 30 (~10 % de PNJ têtus si OFF après niv. 25).",
            true,
            "settings.romance_mode");
        screen.addOption(13,
            "Statut d'équipe : " + AdventurerRecruitPoolSystem::teamRecruitmentModeLabel(AdventurerRecruitPoolSystem::teamRecruitmentMode(mainPlayer))
                + (teamUnlocked ? "" : " [débloqué niv. 15]"),
            "OFF/Solo par défaut, activable à partir du niveau 15 (Ouvert, Recrutement, Cherche équipe ou Solo).",
            true,
            "settings.team_mode");

        const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis un réglage.");
        Console::clear();

        if (choice == 0)
        {
            return;
        }

        std::string value;
        if (choice == 1) value = "null";
        else if (choice == 2) value = "faible";
        else if (choice == 3) value = "normal";
        else if (choice == 4) value = "forte";

        if (choice == 5)
        {
            mainPlayer.forceTerminalImagePolicy();
            MessageScreen::show(
                "IMAGES VERROUILLÉES",
                "utility.settings.images.terminal_locked",
                {
                    "Le terminal n'affiche pas d'images et ne peut pas les activer.",
                    "L'IG pourra utiliser des images plus tard, mais seulement comme couche décorative/supplémentaire.",
                    "Toutes les informations importantes restent toujours écrites dans les textes, menus, cartes et descriptions."
                }
            );
            continue;
        }

        if (choice == 6)
        {
            if (mainPlayer.areHiddenTitlesRevealed())
            {
                mainPlayer.setRevealHiddenTitles(false);
                saveCurrentProgress("Masquage des titres secrets");
                MessageScreen::show(
                    "TITRES SECRETS",
                    "utility.settings.titles.hidden",
                    {"Les titres cachés sont de nouveau masqués par défaut.", "Les noms, conditions et récompenses secrètes reviennent en ????."}
                );
            }
            else
            {
                const bool confirmed = MessageScreen::askKeywordConfirmation(
                    "ATTENTION — SPOILERS",
                    "utility.settings.titles.spoiler_warning",
                    {
                        "Cette action comporte des risques de spoil sur l'histoire et le contenu général du jeu.",
                        "Les noms et conditions de titres normalement cachés pourront révéler des boss, factions, systèmes, issues de combat et secrets.",
                        "Ce réglage est destiné surtout aux joueurs curieux et aux chasseurs de complétion qui acceptent volontairement ces révélations.",
                        "Il est désactivé par défaut et peut être remis sur masqué à tout moment.",
                        "Tape SPOILER pour confirmer que tu acceptes de voir ces informations."
                    },
                    "SPOILER"
                );
                if (confirmed)
                {
                    mainPlayer.setRevealHiddenTitles(true);
                    saveCurrentProgress("Affichage volontaire des titres secrets");
                    MessageScreen::show(
                        "TITRES SECRETS",
                        "utility.settings.titles.revealed",
                        {"Affichage volontaire activé.", "Les titres cachés apparaîtront maintenant normalement dans le catalogue des titres."}
                    );
                }
            }
            continue;
        }


        if (choice == 7)
        {
            mainPlayer.setConciseCombatDisplay(!mainPlayer.usesConciseCombatDisplay());
            TerminalInterface::syncDisplayPreferences(mainPlayer.getInterfaceHintFrequency(), mainPlayer.usesConciseCombatDisplay());
            if (mainPlayer.usesConciseCombatDisplay() && Console::getPauseMode() == ConsolePauseMode::Instant)
            {
                mainPlayer.grantTitle("Mode turbo enclenché");
            }
            saveCurrentProgress("Affichage combat");
            MessageScreen::show(
                "AFFICHAGE COMBAT",
                "utility.settings.combat_display.changed",
                {std::string("Mode activé : ") + (mainPlayer.usesConciseCombatDisplay() ? "concis." : "détaillé."),
                 mainPlayer.usesConciseCombatDisplay()
                    ? "Les menus de combat privilégient désormais le nom de l'action et ses effets utiles."
                    : "Les menus de combat affichent de nouveau les explications complètes."}
            );
            continue;
        }

        if (choice == 8)
        {
            const ConsolePauseMode current = Console::getPauseMode();
            const ConsolePauseMode next = (current == ConsolePauseMode::Normal)
                ? ConsolePauseMode::Fast
                : (current == ConsolePauseMode::Fast ? ConsolePauseMode::Instant : ConsolePauseMode::Normal);
            Console::setPauseMode(next);
            if (next == ConsolePauseMode::Instant && mainPlayer.usesConciseCombatDisplay())
            {
                mainPlayer.grantTitle("Mode turbo enclenché");
            }
            MessageScreen::show(
                "VITESSE DES PAUSES",
                "utility.settings.pause_speed.updated",
                {
                    "Vitesse des pauses réglée sur : " + Console::getPauseModeLabel() + ".",
                    "S'applique immédiatement aux pauses de combat et d'événements."
                }
            );
            continue;
        }

        if (choice == 9)
        {
            Console::setAnsiColorUserEnabled(!Console::isAnsiColorUserEnabled());
            MessageScreen::show(
                "COULEURS TERMINAL",
                "utility.settings.ansi_colors.updated",
                {
                    std::string("Couleurs ANSI en terminal : ") + (Console::isAnsiColorUserEnabled() ? "activées (si le terminal les supporte)." : "désactivées."),
                    "L'effacement d'écran reste inchangé."
                }
            );
            continue;
        }

        if (choice == 10)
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

        if (choice == 11)
        {
            const std::vector<PlayerColorOption>& colors = TerminalColorizer::availablePlayerColors();
            MenuScreen colorScreen("COULEUR DU NOM JOUEUR", "utility.settings.player_color");
            colorScreen.addSubtitle("Couleur par défaut : Cyan vif (modifiable à tout moment)");
            colorScreen.addLine("Aperçu actuel : " + mainPlayer.getName() + " inflige 24 dégâts, soigne +18 PV et monte à CA 17 aux côtés de Hestia.");
            colorScreen.addLine("Mots-clés colorés automatiquement : Soin/+PV (vert), Dégâts/-PV (rouge), Critique (orange), Défense/CA (bleu), Mana (violet), Or/XP (jaune).");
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
                MessageScreen::show(
                    "COULEUR DU NOM JOUEUR",
                    "utility.settings.player_color.saved",
                    {
                        "Nouvelle couleur enregistrée : " + TerminalColorizer::currentPlayerColorLabel() + ".",
                        "Aperçu : " + mainPlayer.getName() + " est prêt pour le prochain combat (+20 PV, 15 dégâts, CA 16)."
                    },
                    false
                );
            }
            continue;
        }

        if (choice == 12)
        {
            const RomanceSearchMode current = AdventurerRecruitPoolSystem::romanceSearchMode(mainPlayer);
            const RomanceSearchMode next = (current == RomanceSearchMode::Open) ? RomanceSearchMode::Closed : RomanceSearchMode::Open;
            std::string reason;
            if (!AdventurerRecruitPoolSystem::trySetRomanceSearchMode(mainPlayer, next, reason))
            {
                MessageScreen::show("RECHERCHE DE COUPLE", "utility.settings.romance_mode.locked", {reason}, false);
                continue;
            }
            saveCurrentProgress("Préférence romance");
            MessageScreen::show(
                "RECHERCHE DE COUPLE",
                "utility.settings.romance_mode.updated",
                {
                    "Statut romance réglé sur : " + AdventurerRecruitPoolSystem::romanceSearchModeLabel(next) + ".",
                    next == RomanceSearchMode::Closed
                        ? "Les PNJ éviteront les avances inutiles, sauf ~10 % de personnalités têtues qui tenteront quand même leur chance."
                        : "Les rencontres romantiques restent librement ouvertes dans toutes les villes."
                },
                false
            );
            continue;
        }

        if (choice == 13)
        {
            const TeamRecruitmentMode current = AdventurerRecruitPoolSystem::teamRecruitmentMode(mainPlayer);
            TeamRecruitmentMode next = TeamRecruitmentMode::OpenBoth;
            if (current == TeamRecruitmentMode::SoloOnly) next = TeamRecruitmentMode::OpenBoth;
            else if (current == TeamRecruitmentMode::OpenBoth) next = TeamRecruitmentMode::RecruitingOnly;
            else if (current == TeamRecruitmentMode::RecruitingOnly) next = TeamRecruitmentMode::SeekingTeamOnly;
            else next = TeamRecruitmentMode::SoloOnly;
            std::string reason;
            if (!AdventurerRecruitPoolSystem::trySetTeamRecruitmentMode(mainPlayer, next, reason))
            {
                MessageScreen::show("STATUT D'ÉQUIPE", "utility.settings.team_mode.locked", {reason}, false);
                continue;
            }
            saveCurrentProgress("Statut équipe");
            MessageScreen::show(
                "STATUT D'ÉQUIPE",
                "utility.settings.team_mode.updated",
                {
                    "Statut d'équipe réglé sur : " + AdventurerRecruitPoolSystem::teamRecruitmentModeLabel(next) + ".",
                    "Seuls ~10 % des aventuriers les plus têtus oseront t'aborder hors de ton réglage."
                },
                false
            );
            continue;
        }

        if (!value.empty())
        {
            mainPlayer.setInterfaceHintFrequency(value);
            mainPlayer.forceTerminalImagePolicy();
            TerminalInterface::syncDisplayPreferences(mainPlayer.getInterfaceHintFrequency(), mainPlayer.usesConciseCombatDisplay());
            saveCurrentProgress("Paramètres d'indications");
            MessageScreen::show(
                "PARAMÈTRES",
                "utility.settings.hints.changed",
                {"Fréquence des indications réglée sur : " + mainPlayer.getInterfaceHintFrequencyLabel() + ". Images terminal : désactivées."}
            );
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

