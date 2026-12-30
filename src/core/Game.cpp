// EN: Core Game orchestration loop: mode selection, combat/activity dispatch, quick character/world menus, post-combat loop, and exchanges.
// FR: Boucle principale de Game : sélection des modes, lancement d'activités, menus rapides personnage/monde, post-combat et échanges.
// EN: Exchange valuation/pickers live in GameExchangeUiSupport.cpp; settings, Dinotofu guide, and Guardian menu live in GameSettingsAndGuideMenu.cpp.
// FR: Les sélecteurs/estimations d'échange vivent dans GameExchangeUiSupport.cpp ; réglages, guide Dinotofu et Gardien vivent dans GameSettingsAndGuideMenu.cpp.

#include "core/Game.hpp"
#include "reward/GiftCodeSystem.hpp"
#include "core/GameExchangeUiSupport.hpp"
#include "diagnostic/RuntimeLog.hpp"
#include "core/Console.hpp"
#include "interface/UiBridge.hpp"
#include "core/Random.hpp"
#include "core/VersionInfo.hpp"
#include "core/ExchangeTransferSystem.hpp"
#include "class_system/ClassCatalog.hpp"
#include "combat/Combat.hpp"
#include "combat/CombatResumeSystem.hpp"
#include "combat/ally/RecruitedAllyCombatRoster.hpp"
#include "combat/system/CombatClassSystem.hpp"
#include "combat/modes/boss/BossPveMode.hpp"
#include "combat/modes/pve/MonsterPveMode.hpp"
#include "combat/modes/pvp/AIPvpMode.hpp"
#include "boss/BossCatalog.hpp"
#include "entity/Monster.hpp"
#include "character/RaceCatalog.hpp"
#include "character/SpecialCharacterNativeBonus.hpp"
#include "save/SaveManager.hpp"
#include "save/menu/AccountMenu.hpp"
#include "save/menu/CharacterMenu.hpp"
#include "economy/Money.hpp"
#include "economy/shop/ShopRotationSystem.hpp"
#include "economy/shop/ShopTransactionSystem.hpp"
#include "interface/menu/shop/ShopMenu.hpp"
#include "interface/menu/progression/AttributeMenu.hpp"
#include "interface/menu/progression/DeathStatisticsMenu.hpp"
#include "interface/menu/progression/StatisticsMenu.hpp"
#include "progression/death/LegacyAndScarSystem.hpp"
#include "progression/DndSystem.hpp"
#include "progression/TournamentSystem.hpp"
#include "progression/statistics/DeathRecord.hpp"
#include "world/City.hpp"
#include "world/LivingWorldPulseSystem.hpp"
#include "world/home/HomeLifeAndRomanceSystem.hpp"
#include "interface/menu/quest/QuestMenu.hpp"
#include "interface/menu/quest/QuestDeadlineSupport.hpp"
#include "interface/menu/InventoryMenu.hpp"
#include "interface/menu/inventory/InventorySelection.hpp"
#include "interface/menu/inventory/InventoryProtection.hpp"
#include "interface/menu/PostCombatMenu.hpp"
#include "interface/menu/training/TrainingGroundMenu.hpp"
#include "interface/TerminalColorizer.hpp"
#include "interface/TerminalInterface.hpp"
#include "interface/model/MenuScreen.hpp"
#include "interface/menu/common/MessageScreen.hpp"
#include "interface/menu/common/PagedMenu.hpp"
#include "cheat/CheatManager.hpp"
#include "progression/DifficultyRules.hpp"
#include "progression/DeathRuleRules.hpp"
#include "progression/magic/MagicStudyRules.hpp"
#include "progression/death/DeathPenaltySystem.hpp"
#include "item/weapon/Weapon.hpp"
#include "item/armor/Armor.hpp"
#include "item/consumable/Consumable.hpp"
#include "item/material/Material.hpp"
#include "story/StoryCampaign.hpp"

#include <algorithm>
#include <cctype>
#include <iostream>
#include <string>
#include <vector>
#include <sstream>
#include <cstdlib>
#include <exception>
#include <set>
#include <array>


namespace
{
    using namespace GameUiSupport;

    constexpr int UtilityChoiceOutOfCombatMenu = 90;
    constexpr int UtilityChoiceGuardian = 90;
    constexpr int UtilityChoiceInventory = 91;
    constexpr int UtilityChoiceQuickSave = 92;
    constexpr int UtilityChoiceSaveQuit = 93;
    constexpr int UtilityChoiceAlteredData = 94;
    constexpr int UtilityChoiceSettings = 95;
    constexpr int UtilityChoiceSaveReturnMenu = 96;
    constexpr int UtilityChoiceTeam = 97;

    std::vector<std::string> buildCurrentLoadoutSynergyLines(const Player& player)
    {
        std::vector<std::string> lines;
        int score = 0;
        int warning = 0;

        if (player.hasEquippedWeapon())
        {
            const Weapon weapon = player.getEquippedWeapon();
            const bool weaponBonus = CombatClassSystem::hasWeaponAffinity(player, weapon.getType(), weapon.getName());
            const bool weaponMalus = CombatClassSystem::getWeaponHandlingAccuracyAdjustment(player, weapon.getType(), weapon.getName()) < 0
                || CombatClassSystem::getWeaponHandlingDamagePercent(player, weapon.getType(), weapon.getName()) < 100;
            if (weaponBonus)
            {
                score += 2;
                lines.push_back("Synergie arme : " + weapon.getName() + " [bonus de classe] — " + CombatClassSystem::getWeaponAffinityLabel(player, weapon.getType(), weapon.getName()) + ".");
            }
            else if (weaponMalus)
            {
                warning += 2;
                lines.push_back("Synergie arme : " + weapon.getName() + " [malus de classe] — " + CombatClassSystem::getWeaponHandlingLabel(player, weapon.getType(), weapon.getName()) + ".");
            }
            else
            {
                lines.push_back("Synergie arme : " + weapon.getName() + " — neutre, utilisable sans vraie affinité ni gros contresens.");
            }
        }
        else
        {
            warning += 1;
            lines.push_back("Synergie arme : aucune arme équipée, donc les bonus/malus de classe ne peuvent pas vraiment s'exprimer.");
        }

        if (player.hasEquippedArmor())
        {
            const Armor armor = player.getEquippedArmor();
            const bool armorBonus = CombatClassSystem::hasArmorAffinity(player, armor.getType(), armor.getName());
            const bool armorMalus = CombatClassSystem::getArmorHandlingDamageReductionAdjustment(player, armor.getType(), armor.getName(), 24) < 0
                || CombatClassSystem::getArmorHandlingEscapeAdjustment(player, armor.getType(), armor.getName()) < 0;
            if (armorBonus)
            {
                score += 2;
                lines.push_back("Synergie armure : " + armor.getName() + " [bonus de classe] — " + CombatClassSystem::getArmorHandlingLabel(player, armor.getType(), armor.getName()) + ".");
            }
            else if (armorMalus)
            {
                warning += 2;
                lines.push_back("Synergie armure : " + armor.getName() + " [malus de classe] — " + CombatClassSystem::getArmorHandlingLabel(player, armor.getType(), armor.getName()) + ".");
            }
            else
            {
                lines.push_back("Synergie armure : " + armor.getName() + " — neutre, correcte sans raconter parfaitement le rôle.");
            }
        }
        else
        {
            warning += 1;
            lines.push_back("Synergie armure : aucune protection équipée, donc le rôle défensif repose surtout sur la classe et les actifs.");
        }

        if (score >= 4 && warning == 0)
        {
            lines.push_back("Lecture globale : build très cohérent, les effets de classe devraient se sentir sans avoir besoin de gonfler les nombres gratuitement.");
        }
        else if (score >= 2 && warning <= 1)
        {
            lines.push_back("Lecture globale : build plutôt cohérent, quelques choix restent perfectibles mais le rôle est lisible.");
        }
        else if (warning >= 3)
        {
            lines.push_back("Lecture globale : build contradictoire, les malus risquent de rendre certaines compétences moins propres malgré de bonnes statistiques brutes.");
        }
        else
        {
            lines.push_back("Lecture globale : build neutre, jouable, mais sans vraie identité mécanique forte pour l'instant.");
        }
        return lines;
    }

    std::vector<std::string> buildWorldVisitAmbienceLines(const Player& player, bool questHubLikely, bool locationNpcQuestLikely)
    {
        std::vector<std::string> lines;
        const std::string dayPart = player.formatWorldDayPartLine();
        const int hpPercent = player.getMaxHp() > 0 ? player.getHp() * 100 / player.getMaxHp() : 100;
        const std::string cityId = player.getCurrentCityId().empty() ? "valebrume" : player.getCurrentCityId();
        const City* currentCity = City::findById(cityId);
        const std::string cityDisplayName = (currentCity != nullptr) ? currentCity->getName() : cityId;

        lines.push_back("Repère local : ville actuelle " + cityDisplayName + " | guilde locale " + (player.isRegisteredAtCurrentCityGuild() ? "connue" : "non enregistrée") + ".");
        for (const std::string& pulseLine : LivingWorldPulseSystem::buildCompactWorldLines(player))
        {
            lines.push_back(pulseLine);
        }
        if (player.getWorldDaysElapsed() > 0)
        {
            lines.push_back("Temps de voyage : " + std::to_string(player.getWorldDaysElapsed()) + " jour(s) se sont déjà inscrits dans ton carnet.");
        }

        if (dayPart.find("Nuit") != std::string::npos || dayPart.find("nuit") != std::string::npos)
        {
            lines.push_back("Ambiance : les lanternes prennent plus de place que les voix, et les comptoirs parlent plus bas.");
        }
        else if (dayPart.find("Matin") != std::string::npos || dayPart.find("matin") != std::string::npos)
        {
            lines.push_back("Ambiance : les volets s'ouvrent, les commandes repartent, et la guilde trie déjà les demandes urgentes.");
        }
        else if (dayPart.find("Soir") != std::string::npos || dayPart.find("soir") != std::string::npos)
        {
            lines.push_back("Ambiance : la ville ralentit, mais les auberges, forges et rumeurs deviennent plus faciles à trouver.");
        }
        else
        {
            lines.push_back("Ambiance : la ville garde son bruit de fond, entre pas pressés, outils, marchands et affiches de guilde.");
        }

        if (hpPercent <= 35)
        {
            lines.push_back("Regard local : ton état attire plus vite l'infirmerie, les aubergistes et ceux qui savent lire une mauvaise sortie.");
        }
        if (!player.isRegisteredAtCurrentCityGuild())
        {
            lines.push_back("Comptoir local : sans inscription de guilde ici, certains panneaux restent plus froids et moins précis.");
        }
        if (questHubLikely)
        {
            lines.push_back("Rumeur utile : la guilde semble avoir quelque chose qui correspond à une quête ou une validation en cours.");
        }
        if (locationNpcQuestLikely)
        {
            lines.push_back("Rumeur utile : un lieu ou un PNJ connu semble lié à un objectif actuel.");
        }

        return lines;
    }


    std::vector<std::string> buildWorldPreparationLines(const Player& player, bool questHubLikely, bool locationNpcQuestLikely)
    {
        std::vector<std::string> lines;
        const int hpPercent = player.getMaxHp() > 0 ? player.getHp() * 100 / player.getMaxHp() : 100;
        lines.push_back("Tu prends quelques minutes pour préparer la prochaine sortie sans encore quitter la ville.");
        if (hpPercent <= 35)
        {
            lines.push_back("Priorité corps : ton état rend l'auberge, l'infirmerie ou un soin plus pertinent qu'un départ immédiat.");
        }
        else if (hpPercent <= 65)
        {
            lines.push_back("Priorité prudente : ton corps peut repartir, mais une potion ou une réparation éviterait une mauvaise surprise.");
        }
        else
        {
            lines.push_back("Priorité terrain : ton état permet de penser aux outils, aux contrats et aux informations plutôt qu'à survivre à court terme.");
        }
        lines.push_back("Compétences : une maîtrise correcte doit changer le résultat, pas seulement ajouter une poussière de pourcentage. Les gros effets restent plutôt liés à l'expérience, au rang ou aux techniques obtenues tard.");
        lines.push_back("Classe : les PV, dégâts, critique, fuite et résistance ne doivent pas raconter la même histoire pour tout le monde. Un assassin doit chercher l'ouverture, un colosse doit tenir, un support doit sécuriser et un mage doit gérer sa fenêtre.");
        lines.push_back("Équipement : une arme cohérente affiche [bonus de classe] et transmet mieux dégâts/précision ; une arme vraiment contraire affiche [malus de classe] pour prévenir qu'elle peut gâcher une bonne action même avec de beaux chiffres bruts.");
        lines.push_back("Armure : une tenue cohérente avec la classe protège mieux ou gêne moins la fuite ; une armure contraire peut réduire l'absorption réelle ou casser la mobilité, même si les chiffres bruts semblent beaux.");
        for (const std::string& line : buildCurrentLoadoutSynergyLines(player))
        {
            lines.push_back(line);
        }
        lines.push_back("Ennemis : les créatures entraînées, chefs, mages, assassins, brutes ou toxiques peuvent avoir leurs propres compétences. Observer évite de les prendre comme de simples sacs à PV.");
        lines.push_back("Artisanat combat : préparer une arme, un piège de terrain ou une bombe d'atelier demande surtout les bons matériaux, pas seulement de l'or.");
        lines.push_back("Forge / services : réparer avant une sortie difficile peut compter autant qu'acheter une potion, surtout si ta classe dépend fortement de son arme ou de son armure.");
        lines.push_back("Synergie de rôle : un colosse en plaque, un rôdeur en cuir, un mage en robe ou un paladin en maille ne racontent pas le même combat ; l'équipement doit soutenir le rôle, pas juste additionner des nombres.");
        lines.push_back("Maîtrises actives : une technique bien maîtrisée profite davantage si l'arme ou l'armure soutient vraiment la classe ; à l'inverse, un [malus de classe] peut rendre le geste moins propre même avec un bon niveau de maîtrise.");
        lines.push_back("Passifs : un passif de maîtrise aide le geste choisi, mais ne remplace pas le choix du joueur. Les effets hors combat doivent rester logiques : lecture, préparation, résistance, récupération, repérage.");
        lines.push_back("Observation : une rumeur, un bestiaire ou une lecture de corps peut éviter de gaspiller une action contre une mauvaise matière ou une compétence ennemie mal lue.");
        lines.push_back("Coffres / voleur : si la zone sent le piège, un profil discret, une lecture de serrure ou une vraie prudence vaut mieux qu'un clic héroïque.");
        lines.push_back("Guilde mercenaire : les groupes utiles ne remplacent pas le joueur, mais peuvent traiter escorte, service local, route ou pression de crise.");
        lines.push_back("Quêtes / lore : quand un client décrit un danger, la phrase peut être plus utile qu'elle en a l'air : elle annonce parfois type d'ennemi, piège, terrain ou service à préparer.");
        lines.push_back("Vol / entraves / illusions : certaines créatures changent les règles du tour. Une cible en Vol refuse les armes courtes ; une entrave peut voler un tour ; une illusion peut transformer un duel en choix risqué.");
        lines.push_back("Contre-jeu : Sens du retrait peut casser une entrave si le personnage sait vraiment reculer ; les passifs de lecture réduisent le risque de frapper un faux reflet sans donner une vérité gratuite.");
        lines.push_back("Grosses compétences : certains monstres lourds peuvent annoncer une action. Le texte annonce alors un vrai boost temporaire à casser par défense, choc/givre, entrave, brise-garde, ordre allié ou pression immédiate.");
        lines.push_back("Moral ennemi : certains humains, gobelins, bêtes ou voleurs blessés peuvent paniquer, fuir ou se désorganiser. Morts-vivants, anomalies, serments et golems ne réagissent pas pareil.");
        lines.push_back("Information : observer ne donne pas une vérité divine. Une info claire doit venir d'une trace, d'un bestiaire, d'un témoin, d'une rumeur ou d'une vraie logique de terrain.");
        lines.push_back("Quêtes : l'affichage reste efficace, mais Inspecter / demander plus d'informations peut donner le contexte RP, la peur du client et les indices utiles.");
        lines.push_back("Église : les serments sont des contrats passifs soumis à conditions. Ils peuvent apporter un avantage, mais gardent un prix et une rupture à l'église.");
        lines.push_back("Serments de contre-jeu : Ciel ouvert aide contre Vol, Racines aide contre entraves, Miroir brisé aide contre illusions. Ce sont des contrats, pas des immunités gratuites.");
        if (player.hasPassiveSkill("church_oath_shield") || player.hasPassiveSkill("church_oath_blood") || player.hasPassiveSkill("church_oath_hunter") || player.hasPassiveSkill("church_oath_king")
            || player.hasPassiveSkill("church_oath_guarded_flame") || player.hasPassiveSkill("church_oath_shadow") || player.hasPassiveSkill("church_oath_pilgrim") || player.hasPassiveSkill("church_oath_memory") || player.hasPassiveSkill("church_oath_silence")
            || player.hasPassiveSkill("church_oath_open_sky") || player.hasPassiveSkill("church_oath_roots") || player.hasPassiveSkill("church_oath_broken_mirror")
            || player.hasPassiveSkill("church_oath_witness") || player.hasPassiveSkill("church_oath_scars") || player.hasPassiveSkill("church_oath_legacy")
            || player.hasPassiveSkill("church_oath_bound_forge") || player.hasPassiveSkill("church_oath_bonds")
            || player.hasPassiveSkill("church_oath_rivals") || player.hasPassiveSkill("church_oath_unstable_fate"))
        {
            lines.push_back("Serment porté : l'église a déjà une promesse inscrite à ton nom. La rupture reste un acte volontaire et laisse une trace.");
        }
        else
        {
            lines.push_back("Serment possible : l'église propose plusieurs promesses selon ton niveau, tes traces, ton rôle ou tes voyages.");
        }
        lines.push_back("Serments disponibles : Flamme gardée, Ombres franches, Pèlerin, Mémoire, Silence, Ciel ouvert, Racines, Miroir brisé, Témoin, Cicatrices, Héritage, Forge liée, Liens, Rivaux et Destin instable couvrent des voies très différentes.");
        lines.push_back("Rupture : rompre un serment à l'église coûte un rite ou de l'or, désactive le contrat et laisse une trace dans le registre.");
        lines.push_back("Conséquences longues : promesses, ruptures, témoins, rivaux et objets marqués laissent des traces lorsqu'un témoin, un survivant, un objet ou un registre peut réellement les porter.");
        lines.push_back("Forge liée / Liens : une arme ou un groupe ne gagne pas une légende parce qu'un menu l'affirme ; il faut des coups vécus, des réparations, des témoins, des recrues, des ordres ou des combats communs.");
        lines.push_back("Mémoire du monde : témoins, cicatrices, rivaux, réputation locale et objets marqués peuvent conserver les conséquences de tes actes.");
        lines.push_back("Rivaux / destin : un ennemi qui fuit, une compétence signature ou une trace d'objet ne devient importante que s'il existe une raison de la porter : témoin, mémoire, survivant, registre ou cicatrice.");
        lines.push_back("Classes évolutives : les actes réels, les maîtrises et les habitudes de combat comptent davantage qu'un simple choix de menu.");
        lines.push_back("Réputation locale : les villages réagissent à ce qui a réellement été vu, rapporté ou inscrit dans leurs registres.");
        if (questHubLikely)
        {
            lines.push_back("Signal de quête : le comptoir de guilde semble avoir une validation, une offre ou un retour à traiter.");
        }
        if (locationNpcQuestLikely)
        {
            lines.push_back("Signal de PNJ : un lieu ou une personne connue semble plus important qu'une sortie aléatoire.");
        }
        if (!player.isRegisteredAtCurrentCityGuild())
        {
            lines.push_back("Inscription locale : tant que la guilde de cette ville ne te connaît pas, certaines infos et validations restent moins nettes.");
        }
        return lines;
    }








    std::string lowerActivityText(std::string value)
    {
        std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        return value;
    }

    bool activityQuestIsActive(const Quest& quest)
    {
        return quest.accepted && !quest.completed && !quest.turnedIn && !quest.failed;
    }

    bool activityQuestIsReady(const Quest& quest)
    {
        return quest.accepted && quest.completed && !quest.turnedIn && !quest.failed;
    }

    bool hasLikelyCombatQuest(const Player& player)
    {
        for (const Quest& quest : player.getQuestLog().getQuests())
        {
            if (activityQuestIsActive(quest) && quest.objectiveType == "combat")
            {
                return true;
            }
        }
        return false;
    }

    bool hasLikelyBossQuest(const Player& player)
    {
        for (const Quest& quest : player.getQuestLog().getQuests())
        {
            if (!activityQuestIsActive(quest))
            {
                continue;
            }

            const std::string text = lowerActivityText(quest.title + " " + quest.objective + " " + quest.targetFamily);
            if (quest.objectiveType == "combat" && (text.find("boss") != std::string::npos || text.find("élite") != std::string::npos || text.find("elite") != std::string::npos || text.find("menace") != std::string::npos))
            {
                return true;
            }
        }
        return false;
    }

    bool hasLikelyExplorationQuest(const Player& player)
    {
        for (const Quest& quest : player.getQuestLog().getQuests())
        {
            if (!activityQuestIsActive(quest))
            {
                continue;
            }

            if (quest.objectiveType == "exploration" || quest.objectiveType == "bestiaire")
            {
                return true;
            }

            if (quest.objectiveType == "livraison")
            {
                return true;
            }
        }
        return false;
    }

    bool hasLikelyQuestHubObjective(const Player& player)
    {
        for (const Quest& quest : player.getQuestLog().getQuests())
        {
            if (activityQuestIsReady(quest))
            {
                return true;
            }

            if (activityQuestIsActive(quest) && quest.guildQuest && quest.objectiveType == "service")
            {
                return true;
            }
        }
        return false;
    }

    bool hasLikelyLocationOrNpcQuest(const Player& player)
    {
        for (const Quest& quest : player.getQuestLog().getQuests())
        {
            if (!quest.guildQuest && !quest.turnedIn && !quest.failed && quest.accepted)
            {
                return true;
            }
        }
        return false;
    }










    std::string questActivityTag(bool likely)
    {
        return likely ? " [Objectif de quête probable]" : "";
    }

    MenuOptionItemData makeActivityItemData(
        const std::string& section,
        const std::string& actionType,
        const std::string& name,
        const std::string& detail,
        const std::string& status = "",
        const std::string& progress = "",
        bool important = false
    )
    {
        MenuOptionItemData itemData;
        itemData.structured = true;
        itemData.kind = "activity";
        itemData.section = section;
        itemData.actionType = actionType;
        itemData.name = name;
        itemData.detail = detail;
        itemData.status = status;
        itemData.progress = progress;
        itemData.owner = "Ville / hors combat";
        itemData.important = important;
        return itemData;
    }







}

Game::Game()
{
    accountName = "local";
    playerName = "";
    selectedMode = GameMode::AIPvp;
    selectedDifficulty = DifficultyMode::Normal;
    selectedDeathRule = DeathRuleRules::defaultForDifficulty(selectedDifficulty);
    selectedRace = CharacterRace::Human;
    selectedAge = 18;
    selectedVisualPresentation = "Non précisé";
    selectedVisualVariant = "Morphologie standard";
    characterLoaded = false;
    specialIdentityValidated = false;
    ephemeralSandboxSession = false;
}

void Game::run()
{
    (void)runFromGuiSession("", "", false);
}

bool Game::runFromGuiSession(
    const std::string& preselectedAccount,
    const std::string& preselectedCharacterName,
    bool forceCharacterMenu
)
{
    bool quitApplicationRequested = false;
    Console::clear();

    if (preselectedAccount.empty())
    {
        displayIntroduction();
        askAccountName();
    }
    else
    {
        accountName = preselectedAccount;
    }

    const int deletedEphemeralClones = SaveManager::deleteEphemeralStoryCloneSaves();
    if (deletedEphemeralClones > 0)
    {
        MessageScreen::show(
            "CLONES ÉPHÉMÈRES",
            "story.ephemeral.cleanup",
            {
                "Le registre a trouvé " + std::to_string(deletedEphemeralClones) + " clone(s) éphémère(s) de bac à sable.",
                "Ils ont été supprimés avant le chargement normal pour ne pas perturber la route histoire."
            },
            false
        );
    }

    bool firstCharacterPass = true;
    bool characterSelectionLoop = true;
    while (characterSelectionLoop)
    {
        characterSelectionLoop = false;
        partyPlayers.clear();
        partyAccountNames.clear();
        partyDifficulties.clear();
        partyDeathRules.clear();
        characterLoaded = false;
        specialIdentityValidated = false;
        TerminalColorizer::clearAllEntities();

        bool loadedDirectlyFromGui = false;
        if (firstCharacterPass && !preselectedCharacterName.empty() && !forceCharacterMenu)
        {
            const std::vector<CharacterSaveSummary> playable = SaveManager::listPlayableCharacters(accountName);
            for (const CharacterSaveSummary& summary : playable)
            {
                if (summary.characterName == preselectedCharacterName
                    && !VersionInfo::requiresImportantSaveUpdate(summary.lastAdaptedVersion))
                {
                    if (SaveManager::loadPlayerSnapshot(summary, mainPlayer, selectedDifficulty, selectedDeathRule))
                    {
                        playerName = mainPlayer.getName();
                        selectedRace = mainPlayer.getRace();
                        mainPlayer.forceTerminalImagePolicy();
                        characterLoaded = true;
                        loadedDirectlyFromGui = true;
                    }
                    break;
                }
            }
        }
        firstCharacterPass = false;

        if (!loadedDirectlyFromGui)
        {
            askPlayerName();
        }

        if (!characterLoaded)
        {
            bool enrolledInTournament = false;
            TournamentPeriod activeTournament;
            if (TournamentSystem::findActiveTournament(activeTournament))
            {
                MenuScreen tournamentScreen("ÉVÉNEMENT TOURNOI ACTIF", "tournament.creation.prompt");
                tournamentScreen.addSubtitle(activeTournament.name + " — " + TournamentSystem::formatPeriodRange(activeTournament.startDate, activeTournament.endDate));
                tournamentScreen.addLine("Une période de tournoi officielle est actuellement ouverte !");
                tournamentScreen.addLine("Tu peux inscrire ce NOUVEAU personnage au tournoi (un personnage déjà créé ne peut jamais y être inscrit plus tard).");
                tournamentScreen.addLine("");
                tournamentScreen.addLine("Règles strictes d'un personnage Tournoi :");
                tournamentScreen.addLine("- Codes de triche, altérations et identités spéciales désactivés.");
                tournamentScreen.addLine("- Bypass du test d'entrée Aventurier de la guilde désactivé.");
                tournamentScreen.addLine("- Conseils facilitants (Dinotofu & indications automatiques) désactivés.");
                tournamentScreen.addLine("- Titres et trophées enregistrés séparément du compte de base, avec les dates du tournoi.");
                tournamentScreen.addOption(
                    1,
                    "Personnage normal (hors tournoi)",
                    "Création classique rattachée à la progression normale du compte.",
                    true,
                    "tournament.creation.normal"
                );
                tournamentScreen.addOption(
                    2,
                    "Inscrire ce personnage au tournoi : " + activeTournament.name,
                    "Période certifiée " + TournamentSystem::formatPeriodRange(activeTournament.startDate, activeTournament.endDate) + " — règles strictes actives.",
                    true,
                    "tournament.creation.enroll"
                );

                const int tournamentChoice = TerminalInterface::askMenuChoiceFromOptions(
                    tournamentScreen,
                    "Choisis le statut de ce nouveau personnage."
                );
                Console::clear();
                if (tournamentChoice == 2)
                {
                    enrolledInTournament = true;
                    if (specialIdentityValidated)
                    {
                        specialIdentityValidated = false;
                        MessageScreen::show(
                            "IDENTITÉ SPÉCIALE ÉCARTÉE",
                            "tournament.creation.special_identity_disabled",
                            {
                                "En mode Tournoi, les identités spéciales prédéfinies sont désactivées pour garder des départs équitables.",
                                "Tu vas créer ton personnage normalement (race, apparence, classe)."
                            }
                        );
                    }
                }
            }

            chooseDifficulty();
            chooseDeathRule();

            if (!specialIdentityValidated)
            {
                choosePlayerRace();
                choosePlayerAppearance();
            }

            choosePlayerClass();
            mainPlayer.setOwnershipMetadata(accountName, accountName);

            if (enrolledInTournament)
            {
                mainPlayer.setTournamentMetadata(
                    true,
                    activeTournament.id,
                    activeTournament.name,
                    activeTournament.startDate,
                    activeTournament.endDate
                );
                mainPlayer.grantTitle("Inscrit au registre des rivalités");
                mainPlayer.setInterfaceHintFrequency("null");
                TerminalInterface::syncDisplayPreferences("null", mainPlayer.usesConciseCombatDisplay());
                saveCurrentProgress("Inscription tournoi : " + activeTournament.name);
            }
        }

        if (mainPlayer.isTournamentCharacter())
        {
            mainPlayer.setInterfaceHintFrequency("null");
            TerminalInterface::syncDisplayPreferences("null", mainPlayer.usesConciseCombatDisplay());

            if (characterLoaded && TournamentSystem::isTournamentEnded(mainPlayer.getTournamentEndDate()))
            {
                MessageScreen::show(
                    "TOURNOI CLÔTURÉ — ARCHIVE",
                    "tournament.ended.notice",
                    {
                        "La période officielle du tournoi « " + mainPlayer.getTournamentName() + " » ("
                            + TournamentSystem::formatPeriodRange(mainPlayer.getTournamentStartDate(), mainPlayer.getTournamentEndDate())
                            + ") est maintenant terminée.",
                        "Ton personnage reste jouable et consultable, mais les nouveaux titres gagnés après la date de fin ne s'ajouteront plus au palmarès officiel de ce tournoi.",
                        "Tu peux exporter ta fiche de score horodatée depuis le Compagnon Dinotofu (ou la Guilde)."
                    }
                );
            }
        }

        const std::vector<std::string> titlesBeforeLaunch = mainPlayer.getTitles();
        if (characterLoaded)
        {
            mainPlayer.recordCanonicalEvent("sessions_jeu", "session", "Session chargée", 1);
        }
        mainPlayer.grantTitle("Bienvenue dans Dinotofu");
        mainPlayer.grantTitle("Voix du terminal");

        std::vector<std::string> newLaunchTitles;
        for (const std::string& title : mainPlayer.getTitles())
        {
            if (std::find(titlesBeforeLaunch.begin(), titlesBeforeLaunch.end(), title) == titlesBeforeLaunch.end())
            {
                newLaunchTitles.push_back(title);
            }
        }

        if (!newLaunchTitles.empty())
        {
            std::vector<std::string> lines;
            lines.push_back("Le registre a reconnu ce lancement de session.");
            for (const std::string& title : newLaunchTitles)
            {
                lines.push_back("Titre obtenu : " + title + ".");
            }
            lines.push_back("Rappel : les titres équipés restent surtout lore/dialogues/réputation, avec bonus très faibles.");
            MessageScreen::show("TITRES DE SESSION", "titles.session.launch", lines, false);
            saveCurrentProgress("Titres de lancement");
        }

        const bool hasInterruptedCombat =
            !ephemeralSandboxSession && CombatResumeSystem::hasPendingCombat(accountName, mainPlayer.getName());

        if (!hasInterruptedCombat)
        {
            configurePartyMode();

            // Demande de répartition / synchronisation des attributs D&D juste après toutes les sélections,
            // et avant d'entrer dans le menu principal (valable création ET chargement).
            AttributeMenu::runInitialRollIfNeeded(mainPlayer);
            if (!characterLoaded)
            {
                // Synchronise le mana initial avec les attributs D&D fraîchement répartis (évite 21/22 au spawn).
                mainPlayer.restoreManaToFull();
                saveCurrentProgress("Attributs D&D initiaux");
            }

            if (!ephemeralSandboxSession)
            {
                const std::vector<std::string> autoGifts = GiftCodeSystem::applyTargetedAutoGifts(
                    mainPlayer,
                    accountName,
                    true
                );
                if (!autoGifts.empty())
                {
                    saveCurrentProgress("Cadeau officiel MJ reçu");
                }
            }
        }

        auto refreshActiveAllyColors = [&]() {
            TerminalColorizer::setPlayerName(mainPlayer.getName());
            std::vector<std::string> activeAllies;
            for (const Player& member : partyPlayers)
            {
                activeAllies.push_back(member.getName());
            }
            for (const RecruitedAllyCombatSupport& recruit : RecruitedAllyCombatRoster::collectActive(mainPlayer))
            {
                activeAllies.push_back(recruit.name);
            }
            if (mainPlayer.getHestiaStoryState().rescued && mainPlayer.getHestiaStoryState().residence == "active_party")
            {
                activeAllies.push_back("Hestia");
            }
            TerminalColorizer::setAllyNames(activeAllies);
        };

        auto syncActiveCombatPartyContext = [&]() {
            std::vector<ActivePartyAllyContext> allyContexts;
            allyContexts.reserve(partyPlayers.size());
            for (std::size_t i = 0; i < partyPlayers.size(); ++i)
            {
                ActivePartyAllyContext ctx;
                ctx.accountName = i < partyAccountNames.size() ? partyAccountNames[i] : "";
                ctx.characterName = partyPlayers[i].getName();
                ctx.difficulty = i < partyDifficulties.size() ? partyDifficulties[i] : selectedDifficulty;
                ctx.deathRule = i < partyDeathRules.size()
                    ? partyDeathRules[i]
                    : DeathRuleRules::defaultForDifficulty(ctx.difficulty);
                allyContexts.push_back(ctx);
            }
            CombatResumeSystem::setActivePartyAllies(allyContexts);
        };

        refreshActiveAllyColors();
        LegacyAndScarSystem::syncLocalTombRumorsForCity(mainPlayer, accountName);

        CombatResumeSystem::setActiveSession(
            accountName,
            mainPlayer.getName(),
            selectedDifficulty,
            selectedDeathRule,
            !ephemeralSandboxSession
        );
        syncActiveCombatPartyContext();
        publishGuiHud(false);

        bool sessionOpen = true;

        if (!ephemeralSandboxSession && CombatResumeSystem::hasPendingCombat(accountName, mainPlayer.getName()))
        {
            PendingCombatSnapshot pending;
            if (CombatResumeSystem::loadPendingCombat(accountName, mainPlayer.getName(), pending))
            {
                const bool isCoopPendingCombat =
                    (pending.kind == PendingCombatKind::PveCoopWave || pending.kind == PendingCombatKind::BossCoop)
                    && !pending.partyAllies.empty();

                const std::string kindLabel = CombatResumeSystem::describeKind(pending.kind);
                const std::string pendingTitleSuffix =
                    (!pending.title.empty() && pending.title != kindLabel)
                        ? (" — " + pending.title)
                        : "";
                std::vector<std::string> resumeLines = {
                    "La session précédente a été fermée en plein combat.",
                    "Règle anti-fermeture forcée : impossible d'échapper à un affrontement en quittant le terminal.",
                    "Affrontement : " + kindLabel + pendingTitleSuffix,
                    "Tour atteint : " + std::to_string(pending.turnCount + 1)
                        + " | Tes PV restaurés : " + std::to_string(mainPlayer.getHp())
                        + "/" + std::to_string(mainPlayer.getMaxHp())
                };
                if (pending.kind == PendingCombatKind::BossSolo || pending.kind == PendingCombatKind::BossCoop)
                {
                    resumeLines.push_back(
                        "Boss restant : " + std::to_string(pending.bossHp)
                        + "/" + std::to_string(pending.bossMaxHp) + " PV."
                    );
                }
                else if (pending.kind == PendingCombatKind::PvpAi)
                {
                    resumeLines.push_back(
                        "Adversaire : " + pending.aiName + " (" + pending.aiClassName + ") — "
                        + std::to_string(pending.aiHp) + "/" + std::to_string(pending.aiMaxHp) + " PV."
                    );
                }
                else
                {
                    resumeLines.push_back(
                        "Ennemis encore debout : " + std::to_string(pending.enemies.size()) + "."
                    );
                }
                if (isCoopPendingCombat)
                {
                    resumeLines.push_back(
                        "Alliés joueurs engagés dans ce combat : " + std::to_string(pending.partyAllies.size()) + "."
                    );
                    resumeLines.push_back(
                        "Avant de reprendre, il faudra replacer chaque joueur précis sur son personnage précis, ou le laisser quitter le combat (contrôle Dinotofu si niveau proche, ou fuite si +5 niveaux ou plus)."
                    );
                }
                else
                {
                    resumeLines.push_back("Le combat reprend exactement où il s'est figé.");
                }

                try
                {
                    MessageScreen::show("COMBAT INTERROMPU — REPRISE FORCÉE", "combat.resume.forced", resumeLines);

                    std::vector<CoopAllyTakeoverMode> allyTakeoverModes(1, CoopAllyTakeoverMode::Human);
                    std::vector<bool> leavePartyAfterCombat;
                    std::vector<CoopAllyTakeoverMode> secondaryTakeoverModes;

                    if (isCoopPendingCombat)
                    {
                        partyPlayers.clear();
                        partyAccountNames.clear();
                        partyDifficulties.clear();
                        partyDeathRules.clear();

                        for (std::size_t allyIndex = 0; allyIndex < pending.partyAllies.size(); ++allyIndex)
                        {
                            const SavedPartyAllySnapshot& allySnap = pending.partyAllies[allyIndex];
                            const std::string expectedAccount = allySnap.accountName;
                            const std::string expectedCharacter = allySnap.characterName;

                            // Cherche la fiche exacte (compte exact + personnage exact) dans les sauvegardes locales.
                            bool exactSaveAvailable = false;
                            CharacterSaveSummary exactSummary;
                            if (!expectedAccount.empty())
                            {
                                const std::vector<CharacterSaveSummary> accountChars =
                                    SaveManager::listPlayableCharacters(expectedAccount);
                                for (const CharacterSaveSummary& candidate : accountChars)
                                {
                                    if (candidate.characterName == expectedCharacter
                                        && candidate.accountName == expectedAccount
                                        && candidate.currentOwnerAccountName == expectedAccount)
                                    {
                                        exactSummary = candidate;
                                        exactSaveAvailable = true;
                                        break;
                                    }
                                }
                            }

                            const int effectiveAllyLevel = exactSaveAvailable ? exactSummary.level : allySnap.level;
                            const bool allyTooStrongForDinotofu =
                                (effectiveAllyLevel >= mainPlayer.getLevel() + CombatResumeSystem::HIGH_LEVEL_CARRY_THRESHOLD);

                            bool allyResolved = false;
                            while (!allyResolved)
                            {
                                MenuScreen allyScreen(
                                    "ALLIÉ REQUIS — REPRISE COOP (J" + std::to_string(allyIndex + 2) + ")",
                                    "combat.resume.coop.ally_" + std::to_string(allyIndex + 2)
                                );
                                allyScreen.addSubtitle("Reprise du combat : " + CombatResumeSystem::describeKind(pending.kind));
                                allyScreen.addLine("Ce combat a été interrompu avec un allié joueur précis dans ton groupe.");
                                allyScreen.addLine("Compte requis : " + (expectedAccount.empty() ? "Inconnu" : expectedAccount));
                                allyScreen.addLine("Personnage précis requis : " + expectedCharacter
                                    + (allySnap.className.empty() ? "" : (" (" + allySnap.className + ", Niv. " + std::to_string(effectiveAllyLevel) + ")")));
                                allyScreen.addLine("PV figés lors de l'interruption : "
                                    + std::to_string(allySnap.hp) + "/" + std::to_string(allySnap.maxHp) + " PV.");
                                if (allyTooStrongForDinotofu)
                                {
                                    allyScreen.addLine(
                                        "Écart de niveau détecté : " + expectedCharacter + " (Niv. " + std::to_string(effectiveAllyLevel)
                                        + ") a au moins " + std::to_string(CombatResumeSystem::HIGH_LEVEL_CARRY_THRESHOLD)
                                        + " niveaux de plus que toi (Niv. " + std::to_string(mainPlayer.getLevel()) + ")."
                                    );
                                    allyScreen.addLine("Pour éviter de profiter gratuitement d'un compte plus fort, Dinotofu ne le jouera pas à sa place : s'il n'est pas repris par son joueur, il tentera de fuir pour te laisser gérer la situation.");
                                }
                                else
                                {
                                    allyScreen.addLine("Choisis si quelqu'un reprend ce personnage précis, ou si Dinotofu le pilote jusqu'à la fin du combat.");
                                }

                                allyScreen.addOption(
                                    1,
                                    "Remettre le joueur précis sur " + expectedCharacter + " (" + (expectedAccount.empty() ? "compte inconnu" : expectedAccount) + ")",
                                    exactSaveAvailable
                                        ? ("Un joueur présent reprend les commandes de " + expectedCharacter + " (compte " + expectedAccount + ") au moins pour ce combat.")
                                        : ("Sauvegarde jouable introuvable pour " + expectedCharacter + " sur le compte " + expectedAccount + " : utilise l'autre option pour débloquer le combat."),
                                    exactSaveAvailable,
                                    "combat.resume.coop.assign_human"
                                );
                                if (allyTooStrongForDinotofu)
                                {
                                    allyScreen.addOption(
                                        2,
                                        "Laisser " + expectedCharacter + " te laisser gérer la situation (fuite)",
                                        expectedCharacter + " n'attaquera pas et tentera de fuir le combat sur plusieurs essais avant de quitter définitivement ton groupe.",
                                        true,
                                        "combat.resume.coop.flee_and_leave"
                                    );
                                }
                                else
                                {
                                    allyScreen.addOption(
                                        2,
                                        "Laisser Dinotofu contrôler " + expectedCharacter,
                                        "Dinotofu joue " + expectedCharacter + " pendant ce combat, puis ce personnage quitte ton groupe dès la fin du combat.",
                                        true,
                                        "combat.resume.coop.dinotofu_takeover"
                                    );
                                }

                                const int allyChoice = TerminalInterface::askMenuChoiceFromOptions(
                                    allyScreen,
                                    "Choisis comment reprendre cet allié pour le combat."
                                );
                                Console::clear();

                                if (allyChoice == 1 && exactSaveAvailable)
                                {
                                    MenuScreen confirmScreen(
                                        "CONFIRMATION JOUEUR " + std::to_string(allyIndex + 2),
                                        "combat.resume.coop.confirm_human_" + std::to_string(allyIndex + 2)
                                    );
                                    confirmScreen.addSubtitle("Personnage exact à reprendre : " + expectedCharacter);
                                    confirmScreen.addLine("Compte vérifié : " + expectedAccount);
                                    confirmScreen.addLine("Personnage vérifié : " + expectedCharacter + " (" + exactSummary.raceName + " / " + exactSummary.className + ", Niv. " + std::to_string(exactSummary.level) + ")");
                                    confirmScreen.addLine("Passe les commandes au joueur qui incarne " + expectedCharacter + " pour terminer ce combat.");
                                    confirmScreen.addOption(
                                        1,
                                        "Oui, je reprends les commandes de " + expectedCharacter,
                                        "Contrôle humain rétabli pour ce combat (et suite de la session).",
                                        true,
                                        "combat.resume.coop.confirm_human.yes"
                                    );
                                    confirmScreen.addOption(
                                        0,
                                        "Retour",
                                        "Revenir au choix entre joueur humain et contrôle par Dinotofu.",
                                        true,
                                        "combat.resume.coop.confirm_human.back"
                                    );

                                    const int confirmChoice = TerminalInterface::askMenuChoiceFromOptions(
                                        confirmScreen,
                                        "Confirme la reprise du personnage."
                                    );
                                    Console::clear();

                                    if (confirmChoice == 1)
                                    {
                                        Player loadedAlly;
                                        DifficultyMode allyDiff = static_cast<DifficultyMode>(allySnap.difficultyId);
                                        DeathRuleMode allyDeath = static_cast<DeathRuleMode>(allySnap.deathRuleId);
                                        if (SaveManager::loadPlayerSnapshot(exactSummary, loadedAlly, allyDiff, allyDeath))
                                        {
                                            if (pending.kind == PendingCombatKind::PveCoopWave && allySnap.hp >= 0)
                                            {
                                                const int targetHp = std::clamp(allySnap.hp, 0, loadedAlly.getMaxHp());
                                                const int missing = loadedAlly.getHp() - targetHp;
                                                if (missing > 0) loadedAlly.takeDamage(missing);
                                            }
                                            partyPlayers.push_back(loadedAlly);
                                            partyAccountNames.push_back(expectedAccount);
                                            partyDifficulties.push_back(allyDiff);
                                            partyDeathRules.push_back(allyDeath);
                                            allyTakeoverModes.push_back(CoopAllyTakeoverMode::Human);
                                            secondaryTakeoverModes.push_back(CoopAllyTakeoverMode::Human);
                                            leavePartyAfterCombat.push_back(false);
                                            allyResolved = true;
                                        }
                                        else
                                        {
                                            MessageScreen::show(
                                                "CHARGEMENT IMPOSSIBLE",
                                                "combat.resume.coop.load_failed",
                                                {
                                                    "Impossible de charger la fiche de " + expectedCharacter + ".",
                                                    "Tu peux laisser Dinotofu prendre le relais pour finir ce combat."
                                                }
                                            );
                                            exactSaveAvailable = false;
                                        }
                                    }
                                }
                                else if (allyChoice == 2)
                                {
                                    Player loadedAlly;
                                    DifficultyMode allyDiff = static_cast<DifficultyMode>(allySnap.difficultyId);
                                    DeathRuleMode allyDeath = static_cast<DeathRuleMode>(allySnap.deathRuleId);
                                    bool loadedFromSave = false;
                                    if (exactSaveAvailable)
                                    {
                                        loadedFromSave = SaveManager::loadPlayerSnapshot(exactSummary, loadedAlly, allyDiff, allyDeath);
                                    }
                                    if (!loadedFromSave)
                                    {
                                        loadedAlly = CombatResumeSystem::rebuildFallbackAllyFromSnapshot(allySnap);
                                    }
                                    else if (pending.kind == PendingCombatKind::PveCoopWave && allySnap.hp >= 0)
                                    {
                                        const int targetHp = std::clamp(allySnap.hp, 0, loadedAlly.getMaxHp());
                                        const int missing = loadedAlly.getHp() - targetHp;
                                        if (missing > 0) loadedAlly.takeDamage(missing);
                                    }

                                    const CoopAllyTakeoverMode chosenAutoMode = allyTooStrongForDinotofu
                                        ? CoopAllyTakeoverMode::FleeAndLeave
                                        : CoopAllyTakeoverMode::DinotofuControl;

                                    partyPlayers.push_back(loadedAlly);
                                    partyAccountNames.push_back(loadedFromSave ? expectedAccount : "");
                                    partyDifficulties.push_back(allyDiff);
                                    partyDeathRules.push_back(allyDeath);
                                    allyTakeoverModes.push_back(chosenAutoMode);
                                    secondaryTakeoverModes.push_back(chosenAutoMode);
                                    leavePartyAfterCombat.push_back(true);

                                    if (chosenAutoMode == CoopAllyTakeoverMode::FleeAndLeave)
                                    {
                                        MessageScreen::show(
                                            "ALLIÉ EN RETRAIT — FUITE PRÉVUE",
                                            "combat.resume.coop.flee_ready_" + std::to_string(allyIndex + 2),
                                            {
                                                loadedAlly.getName() + " (Niv. " + std::to_string(loadedAlly.getLevel())
                                                    + ") a trop d'avance sur toi (Niv. " + std::to_string(mainPlayer.getLevel())
                                                    + ") pour que Dinotofu le fasse combattre à sa place.",
                                                "À chacun de ses tours, " + loadedAlly.getName() + " tentera de fuir le combat (sur plusieurs essais si nécessaire) sans attaquer ni aider.",
                                                "Il quittera ensuite ton groupe pour te laisser gérer la suite."
                                            }
                                        );
                                    }
                                    else
                                    {
                                        MessageScreen::show(
                                            "DINOTOFU PREND LE RELAIS",
                                            "combat.resume.coop.dinotofu_ready_" + std::to_string(allyIndex + 2),
                                            {
                                                "Dinotofu saute sur l'épaule de " + loadedAlly.getName() + " et prend les commandes !",
                                                "Il jouera " + loadedAlly.getName() + " automatiquement jusqu'à la fin de ce combat.",
                                                "Une fois le combat terminé, " + loadedAlly.getName() + " quittera ton groupe et repartira de son côté."
                                            }
                                        );
                                    }
                                    allyResolved = true;
                                }
                            }
                        }

                        refreshActiveAllyColors();
                        syncActiveCombatPartyContext();
                    }

                    std::vector<Player*> soloReinforcementParty;
                    std::vector<CoopAllyTakeoverMode> soloReinforcementModes;
                    std::vector<std::string> waitingOutsideAllyNames;

                    if (!isCoopPendingCombat)
                    {
                        MenuScreen soloResumeSessionScreen(
                            "SESSION DE REPRISE — COMBAT SOLO",
                            "combat.resume.solo.session_mode"
                        );
                        soloResumeSessionScreen.addSubtitle("Un combat solo est en attente pour " + mainPlayer.getName() + ".");
                        soloResumeSessionScreen.addLine("Tu peux reprendre seul tout de suite, ou lancer la session en multi local (un allié pourra soit tenter de rejoindre après 3 tours, soit attendre la fin du combat).");
                        soloResumeSessionScreen.addOption(
                            1,
                            "Reprendre en solo",
                            "Relance directement ton combat solo sans ajouter de joueur.",
                            true,
                            "combat.resume.solo.keep_solo"
                        );
                        soloResumeSessionScreen.addOption(
                            2,
                            "Lancer en multi local (2 joueurs)",
                            "Ajoute un joueur 2 : il choisira s'il tente de rejoindre après 3 tours ou attend la fin du combat.",
                            true,
                            "combat.resume.solo.join_coop_2"
                        );
                        soloResumeSessionScreen.addOption(
                            3,
                            "Lancer en multi local (3 joueurs)",
                            "Ajoute jusqu'à deux alliés joueurs qui choisiront entre renfort (après 3 tours) ou attente.",
                            true,
                            "combat.resume.solo.join_coop_3"
                        );

                        const int resumeSessionChoice = TerminalInterface::askMenuChoiceFromOptions(
                            soloResumeSessionScreen,
                            "Choisis comment reprendre cette session."
                        );
                        Console::clear();

                        if (resumeSessionChoice == 2 || resumeSessionChoice == 3)
                        {
                            for (int playerNumber = 2; playerNumber <= resumeSessionChoice; ++playerNumber)
                            {
                                if (!addSecondaryPlayerToParty(playerNumber))
                                {
                                    break;
                                }
                            }

                            if (!partyPlayers.empty())
                            {
                                soloReinforcementParty.push_back(&mainPlayer);
                                soloReinforcementModes.push_back(CoopAllyTakeoverMode::Human);

                                for (std::size_t idx = 0; idx < partyPlayers.size(); ++idx)
                                {
                                    Player& newAlly = partyPlayers[idx];
                                    const bool isPvpDuel = (pending.kind == PendingCombatKind::PvpAi);
                                    const bool isFriendlySoloTrial =
                                        (pending.kind == PendingCombatKind::PveExploration && pending.friendlyTrial);
                                    const bool bossLockedForAlly =
                                        (pending.kind == PendingCombatKind::BossSolo
                                            && pending.bossId > 0
                                            && !newAlly.isBossUnlocked(pending.bossId));

                                    if (isPvpDuel || isFriendlySoloTrial || bossLockedForAlly)
                                    {
                                        std::string reason = "Ce combat solo n'autorise pas l'entrée d'un renfort en cours d'affrontement.";
                                        if (isPvpDuel)
                                        {
                                            reason = "Un duel d'arène contre l'IA reste strictement en 1 contre 1.";
                                        }
                                        else if (isFriendlySoloTrial)
                                        {
                                            reason = "Cette épreuve amicale solo ne permet pas d'intervention extérieure.";
                                        }
                                        else if (bossLockedForAlly)
                                        {
                                            reason = newAlly.getName() + " n'a pas encore débloqué ce boss dans son propre registre.";
                                        }
                                        MessageScreen::show(
                                            "ATTENTE DE " + newAlly.getName(),
                                            "combat.resume.solo.ally_wait_forced_" + std::to_string(idx + 2),
                                            {
                                                reason,
                                                newAlly.getName() + " attendra donc la fin de ce combat et rejoindra ton groupe immédiatement après."
                                            }
                                        );
                                        waitingOutsideAllyNames.push_back(newAlly.getName());
                                        continue;
                                    }

                                    const bool isBossCombat = (pending.kind == PendingCombatKind::BossSolo);
                                    const int firstJoinChance = CombatResumeSystem::computeFleeOrJoinChancePercent(1, isBossCombat);
                                    MenuScreen allyJoinChoiceScreen(
                                        "CHOIX DE " + newAlly.getName() + " [J" + std::to_string(idx + 2) + "]",
                                        "combat.resume.solo.ally_choice_" + std::to_string(idx + 2)
                                    );
                                    allyJoinChoiceScreen.addSubtitle(mainPlayer.getName() + " reprend un combat solo en cours.");
                                    allyJoinChoiceScreen.addLine("Combat : " + CombatResumeSystem::describeKind(pending.kind)
                                        + (pending.title.empty() ? "" : (" — " + pending.title)));
                                    allyJoinChoiceScreen.addLine("Que veut faire " + newAlly.getName() + " ?");
                                    allyJoinChoiceScreen.addOption(
                                        1,
                                        "Tenter de rejoindre le combat après 3 tours",
                                        "Après 3 tours écoulés, " + newAlly.getName() + " pourra tenter de percer vers le combat ("
                                            + std::to_string(firstJoinChance) + " % au 1er essai, puis +20 % par essai, comme la fuite) ou décider d'attendre.",
                                        true,
                                        "combat.resume.solo.ally.try_join"
                                    );
                                    allyJoinChoiceScreen.addOption(
                                        2,
                                        "Attendre la fin du combat et rejoindre le groupe après",
                                        mainPlayer.getName() + " finit son combat solo et " + newAlly.getName() + " le rejoint directement dans le groupe juste après.",
                                        true,
                                        "combat.resume.solo.ally.wait_after"
                                    );

                                    const int allyJoinChoice = TerminalInterface::askMenuChoiceFromOptions(
                                        allyJoinChoiceScreen,
                                        "Choisis l'option pour " + newAlly.getName() + "."
                                    );
                                    Console::clear();

                                    if (allyJoinChoice == 1)
                                    {
                                        soloReinforcementParty.push_back(&newAlly);
                                        soloReinforcementModes.push_back(CoopAllyTakeoverMode::ReinforcementPending);
                                        MessageScreen::show(
                                            "RENFORT EN ROUTE",
                                            "combat.resume.solo.ally_en_route_" + std::to_string(idx + 2),
                                            {
                                                newAlly.getName() + " fonce vers la zone du combat !",
                                                "Il devra laisser passer " + std::to_string(CombatResumeSystem::SOLO_RESUME_REINFORCEMENT_DELAY_TURNS)
                                                    + " tours avant de pouvoir tenter de rejoindre."
                                            }
                                        );
                                    }
                                    else
                                    {
                                        waitingOutsideAllyNames.push_back(newAlly.getName());
                                        MessageScreen::show(
                                            "ATTENTE HORS COMBAT",
                                            "combat.resume.solo.ally_waiting_" + std::to_string(idx + 2),
                                            {
                                                newAlly.getName() + " reste en retrait et rejoindra le groupe dès la fin du combat."
                                            }
                                        );
                                    }
                                }

                                refreshActiveAllyColors();
                                syncActiveCombatPartyContext();
                            }
                        }
                    }

                    Console::useCombatTheme();
                    Console::clear();

                    const bool hasSoloReinforcements = (soloReinforcementParty.size() > 1);
                    Random resumeRandom;
                    if (pending.kind == PendingCombatKind::BossCoop && !partyPlayers.empty())
                    {
                        std::vector<Player*> party = getActivePartyPointers();
                        BossPveMode::resumePendingTeamBoss(
                            party,
                            resumeRandom,
                            selectedDifficulty,
                            selectedDeathRule,
                            pending,
                            allyTakeoverModes
                        );
                    }
                    else if (pending.kind == PendingCombatKind::PveCoopWave && !partyPlayers.empty())
                    {
                        std::vector<Player*> party = getActivePartyPointers();
                        MonsterPveMode::resumePendingTeamWave(
                            party,
                            resumeRandom,
                            selectedDifficulty,
                            selectedDeathRule,
                            pending,
                            allyTakeoverModes
                        );
                    }
                    else if (hasSoloReinforcements && pending.kind == PendingCombatKind::BossSolo)
                    {
                        BossPveMode::resumePendingTeamBoss(
                            soloReinforcementParty,
                            resumeRandom,
                            selectedDifficulty,
                            selectedDeathRule,
                            pending,
                            soloReinforcementModes
                        );
                    }
                    else if (hasSoloReinforcements
                        && (pending.kind == PendingCombatKind::PveWave || pending.kind == PendingCombatKind::PveExploration))
                    {
                        MonsterPveMode::resumePendingTeamWave(
                            soloReinforcementParty,
                            resumeRandom,
                            selectedDifficulty,
                            selectedDeathRule,
                            pending,
                            soloReinforcementModes
                        );
                    }
                    else if (pending.kind == PendingCombatKind::BossSolo || pending.kind == PendingCombatKind::BossCoop)
                    {
                        BossPveMode::resumePendingBoss(
                            mainPlayer,
                            resumeRandom,
                            selectedDifficulty,
                            selectedDeathRule,
                            pending
                        );
                    }
                    else if (pending.kind == PendingCombatKind::PvpAi)
                    {
                        AIPvpMode::resumePendingDuel(mainPlayer, resumeRandom, pending);
                    }
                    else
                    {
                        MonsterPveMode::resumePendingWave(
                            mainPlayer,
                            resumeRandom,
                            selectedDifficulty,
                            selectedDeathRule,
                            pending
                        );
                    }
                    Console::useNormalTheme();

                    if (isCoopPendingCombat)
                    {
                        savePartyProgress("Résolution d'un combat coop repris");

                        std::vector<std::pair<std::string, CoopAllyTakeoverMode>> departedAllies;
                        std::vector<Player> remainingPlayers;
                        std::vector<std::string> remainingAccounts;
                        std::vector<DifficultyMode> remainingDiffs;
                        std::vector<DeathRuleMode> remainingDeathRules;

                        for (std::size_t i = 0; i < partyPlayers.size(); ++i)
                        {
                            const bool shouldLeave = (i < leavePartyAfterCombat.size() && leavePartyAfterCombat[i]);
                            if (shouldLeave)
                            {
                                const CoopAllyTakeoverMode mode = i < secondaryTakeoverModes.size()
                                    ? secondaryTakeoverModes[i]
                                    : CoopAllyTakeoverMode::DinotofuControl;
                                departedAllies.emplace_back(partyPlayers[i].getName(), mode);
                            }
                            else
                            {
                                remainingPlayers.push_back(partyPlayers[i]);
                                if (i < partyAccountNames.size()) remainingAccounts.push_back(partyAccountNames[i]);
                                if (i < partyDifficulties.size()) remainingDiffs.push_back(partyDifficulties[i]);
                                if (i < partyDeathRules.size()) remainingDeathRules.push_back(partyDeathRules[i]);
                            }
                        }

                        if (!departedAllies.empty())
                        {
                            partyPlayers = std::move(remainingPlayers);
                            partyAccountNames = std::move(remainingAccounts);
                            partyDifficulties = std::move(remainingDiffs);
                            partyDeathRules = std::move(remainingDeathRules);
                            refreshActiveAllyColors();
                            syncActiveCombatPartyContext();

                            std::vector<std::string> departureLines;
                            for (const auto& [departedName, departedMode] : departedAllies)
                            {
                                if (departedMode == CoopAllyTakeoverMode::FleeAndLeave)
                                {
                                    departureLines.push_back(
                                        departedName + " a définitivement quitté ton groupe après avoir décroché du combat."
                                    );
                                }
                                else
                                {
                                    departureLines.push_back(
                                        "Dinotofu saute de l'épaule de " + departedName + " et lui rend son autonomie."
                                    );
                                    departureLines.push_back(
                                        departedName + " range son équipement, te lance un signe rapide et se barre du groupe pour reprendre sa route !"
                                    );
                                }
                            }
                            if (partyPlayers.empty())
                            {
                                departureLines.push_back("Ta session repasse maintenant en solo.");
                            }
                            else
                            {
                                departureLines.push_back(
                                    "Alliés joueurs encore dans ton groupe : " + std::to_string(partyPlayers.size()) + "."
                                );
                            }
                            MessageScreen::show("DÉPART DU GROUPE", "combat.resume.coop.ally_departed", departureLines);
                        }
                    }
                    else
                    {
                        if (!partyPlayers.empty())
                        {
                            savePartyProgress("Résolution d'un combat repris avec groupe en attente");
                            if (!waitingOutsideAllyNames.empty() && !mainPlayer.isDead())
                            {
                                std::vector<std::string> joinAfterLines;
                                for (const std::string& waitingName : waitingOutsideAllyNames)
                                {
                                    joinAfterLines.push_back(
                                        waitingName + " rejoint " + mainPlayer.getName() + " maintenant que le combat est terminé !"
                                    );
                                }
                                joinAfterLines.push_back(
                                    "Groupe actif pour la suite de la session : " + std::to_string(partyPlayers.size() + 1) + " joueurs."
                                );
                                MessageScreen::show(
                                    "GROUPE REFORMÉ",
                                    "combat.resume.solo.party_reunited",
                                    joinAfterLines
                                );
                            }
                        }
                        else
                        {
                            saveCurrentProgress("Résolution d'un combat repris");
                        }
                    }
                }
                catch (const Console::ExitRequested&)
                {
                    Console::useNormalTheme();
                    if (!accountName.empty() && !mainPlayer.getName().empty())
                    {
                        savePartyProgress("Sortie demandée pendant combat repris");
                    }
                    sessionOpen = false;
                }
            }
            else
            {
                CombatResumeSystem::clearPendingCombat(accountName, mainPlayer.getName());
            }
        }

        struct QuickMenuOverlayRegistrationGuard
        {
            explicit QuickMenuOverlayRegistrationGuard(std::function<void()> fn)
            {
                TerminalInterface::setOutOfCombatQuickMenuHandler(std::move(fn));
            }
            ~QuickMenuOverlayRegistrationGuard()
            {
                TerminalInterface::clearOutOfCombatQuickMenuHandler();
            }
        } quickMenuOverlayGuard([this]() {
            openOutOfCombatUtilityMenu(true);
            publishGuiHud(false);
        });

        while (sessionOpen)
        {
            try
            {
                publishGuiHud(false);
                chooseGameMode();
                if (Console::consumeCancelledCtrlCFlag())
                {
                    mainPlayer.grantTitle("J'ai failli quitter... non finalement");
                }
                if (Console::consumeCtrlDProtectedFlag())
                {
                    mainPlayer.grantTitle("Pas de spam ici");
                }
                if (Console::consumeArrowNavigationUsedFlag())
                {
                    mainPlayer.grantTitle("Maître des flèches (du clavier)");
                }
                displaySelectedMode();
                publishGuiHud(Console::isActiveCombatLocked());
                launchSelectedMode();
                publishGuiHud(false);
                if (Console::consumeCancelledCtrlCFlag())
                {
                    mainPlayer.grantTitle("J'ai failli quitter... non finalement");
                }
                if (Console::consumeCtrlDProtectedFlag())
                {
                    mainPlayer.grantTitle("Pas de spam ici");
                }
                if (Console::consumeArrowNavigationUsedFlag())
                {
                    mainPlayer.grantTitle("Maître des flèches (du clavier)");
                }
                sessionOpen = false;
            }
            catch (const ReturnToActivityMenuRequest&)
            {
                Console::clear();
                MessageScreen::show(
                    "BIENVENUE DANS DINOTOFU",
                    "game.return.activity_menu",
                    {
                        "Progression sauvegardée.",
                        "Retour au Menu de voyage.",
                        "Le personnage reste chargé : cet écran ne recrée pas le personnage."
                    },
                    false
                );
            }
            catch (const ReturnToCharacterSelectionRequest&)
            {
                Console::clear();
                MessageScreen::show(
                    "CHANGEMENT DE PERSONNAGE",
                    "game.return.character_selection",
                    {
                        "Progression sauvegardée.",
                        "Tu te désincarnes proprement et retournes à la sélection des personnages."
                    },
                    false
                );
                sessionOpen = false;
                characterSelectionLoop = true;
            }
            catch (const QuitGameRequest&)
            {
                quitApplicationRequested = true;
                sessionOpen = false;
            }
            catch (const Console::ExitRequested&)
            {
                if (!accountName.empty() && !mainPlayer.getName().empty())
                {
                    saveCurrentProgress("Sortie demandée");
                }
                sessionOpen = false;
            }
        }

        CombatResumeSystem::clearActiveSession();
    }

    return quitApplicationRequested;
}













std::vector<Player*> Game::getActivePartyPointers()
{
    std::vector<Player*> party;
    party.push_back(&mainPlayer);
    for (Player& player : partyPlayers)
    {
        party.push_back(&player);
    }
    return party;
}




void Game::chooseGameMode()
{
    while (true)
    {
        const bool combatQuestLikely = hasLikelyCombatQuest(mainPlayer);
        const bool explorationQuestLikely = hasLikelyExplorationQuest(mainPlayer);
        const bool questHubLikely = hasLikelyQuestHubObjective(mainPlayer);
        const bool locationNpcQuestLikely = hasLikelyLocationOrNpcQuest(mainPlayer);

        MenuScreen screen("MENU DE VOYAGE", "activity.main");
        screen.addSubtitle("Activités principales : histoire, combats, exploration, personnage et lieux visitables.");
        screen.addLine("Date : " + mainPlayer.formatWorldDateLine() + " | Moment : " + mainPlayer.formatWorldDayPartLine());
        screen.addLine("Exploration = sorties par biome. Monde / ville = lieux visitables, boutiques, forge, guilde, PNJ et services.");
        screen.addLine("Menu rapide = personnage, saisie libre, options de partie et sauvegarde. L’artisanat est aussi visible dans Personnage.");
        screen.addOption(
            1,
            "Histoire",
            "Route principale : prologue, progression du village, quêtes principales et chapitres.",
            true,
            "activity.story",
            makeActivityItemData("Menu de voyage", "story", "Histoire", "Bac à sable guidé par chapitres, avec contenus visibles selon l'état réel du monde.", mainPlayer.getStoryProgressLabel(), "Progression narrative", true)
        );
        screen.addOption(
            2,
            "Combats" + questActivityTag(combatQuestLikely),
            "PvP IA, JcJ local, monstres et boss." + questActivityTag(combatQuestLikely),
            true,
            "activity.combat",
            makeActivityItemData("Menu de voyage", "combat", "Combats", "Affrontements volontaires contre IA, joueurs, monstres ou boss.", combatQuestLikely ? "Quête probable" : "Disponible", "Combat volontaire", combatQuestLikely)
        );
        screen.addOption(
            3,
            "Exploration" + questActivityTag(explorationQuestLikely),
            "Biomes, plantes, matériaux, coffres, pièges, mimics et rencontres imprévues." + questActivityTag(explorationQuestLikely),
            true,
            "activity.exploration",
            makeActivityItemData("Menu de voyage", "travel", "Exploration", "Sorties par biome avec risques, ressources, traces et événements.", explorationQuestLikely ? "Quête probable" : "Disponible", "Sortie d'exploration", explorationQuestLikely)
        );
        screen.addOption(
            4,
            "Personnage",
            "Inventaire, craft, compétences, actifs/passifs, titres, quêtes acceptées, stats, équipe et échange.",
            true,
            "activity.character",
            makeActivityItemData("Menu de voyage", "inspect", "Personnage", "Inventaire, artisanat et progression personnelle.", "Disponible", "Personnage")
        );
        screen.addOption(
            5,
            "Monde / ville" + questActivityTag(questHubLikely || locationNpcQuestLikely),
            "Quêtes, guilde, PNJ, lieux, boutiques, forge, services et entraînement." + questActivityTag(questHubLikely || locationNpcQuestLikely),
            true,
            "activity.world",
            makeActivityItemData("Menu de voyage", "travel", "Monde / ville", "Services, contacts, comptoirs et lieux précis.", (questHubLikely || locationNpcQuestLikely) ? "Quête probable" : "Disponible", "Monde / services", questHubLikely || locationNpcQuestLikely)
        );
        screen.addOption(
            6,
            "Infos utiles / aide",
            "Journées, argent, quêtes, exploration, PNJ et lieux notables.",
            true,
            "activity.info",
            makeActivityItemData("Menu de voyage", "inspect", "Infos utiles", "Guide court des routes jouables, du temps, de l'économie et des quêtes.", "Aide", "Lecture")
        );
        screen.addOption(
            7,
            "Compagnon Dinotofu",
            "Petit guide du logo : conseils courts selon ton état, tes quêtes et ta session.",
            true,
            "activity.dinotofu_companion",
            makeActivityItemData("Menu de voyage", "inspect", "Compagnon Dinotofu", "Assistant non obligatoire, pensé comme un petit repère façon Clipper, mais moins envahissant.", "Conseil", "Guide")
        );
        addOutOfCombatUtilityOptions(screen, true, true);

        const int choice = TerminalInterface::askMenuChoiceFromOptions(
            screen,
            "Veuillez choisir une activité affichée."
        );
        Console::clear();

        if (handleOutOfCombatUtilityChoice(choice, true))
        {
            continue;
        }

        if (choice == 1)
        {
            selectedMode = GameMode::Story;
            return;
        }

        if (choice == 2)
        {
            bool combatOpen = true;
            while (combatOpen)
            {
                const bool currentMonsterQuestLikely = hasLikelyCombatQuest(mainPlayer);
                const bool currentBossQuestLikely = hasLikelyBossQuest(mainPlayer);
                MenuScreen combatScreen("COMBATS", "activity.combat.menu");
                combatScreen.addSubtitle("Choisis le type de combat");
                combatScreen.addBackOption();
                combatScreen.addOption(
                    1,
                    "PvP IA",
                    "Duel contre une IA, avec personnages spéciaux possibles selon le mode.",
                    true,
                    "combat.ai_pvp",
                    makeActivityItemData("Combats", "combat", "PvP IA", "Duel contre une IA, avec personnages spéciaux possibles selon le mode.", "Disponible", "Combat volontaire")
                );
                combatScreen.addOption(
                    2,
                    "PvP 2 joueurs / JcJ",
                    "Duel local amical ou mortel selon les comptes, clones, altérations et difficultés.",
                    true,
                    "combat.local_pvp",
                    makeActivityItemData("Combats", "combat", "PvP 2 joueurs / JcJ", "Duel local entre personnages compatibles.", "Disponible", "Combat volontaire")
                );
                combatScreen.addOption(
                    3,
                    "PvE monstres" + questActivityTag(currentMonsterQuestLikely),
                    "Affrontement contre monstres, groupes, vagues et rencontres spéciales." + questActivityTag(currentMonsterQuestLikely),
                    true,
                    "combat.monster_pve",
                    makeActivityItemData("Combats", "combat", "PvE monstres", "Monstres, groupes, vagues et rencontres spéciales.", currentMonsterQuestLikely ? "Quête probable" : "Disponible", "Combat volontaire", currentMonsterQuestLikely)
                );
                combatScreen.addOption(
                    4,
                    "PvE boss" + questActivityTag(currentBossQuestLikely),
                    "Boss, sous-boss et combats particuliers. La fuite y est impossible." + questActivityTag(currentBossQuestLikely),
                    true,
                    "combat.boss_pve",
                    makeActivityItemData("Combats", "combat", "PvE boss", "Boss, sous-boss et combats particuliers sans fuite.", currentBossQuestLikely ? "Quête probable" : "Disponible", "Expédition de boss", currentBossQuestLikely)
                );

                const int combatChoice = TerminalInterface::askMenuChoiceFromOptions(
                    combatScreen,
                    "Veuillez choisir un type de combat affiché."
                );
                Console::clear();

                if (combatChoice == 0)
                {
                    combatOpen = false;
                    continue;
                }

                switch (combatChoice)
                {
                    case 1:
                        selectedMode = GameMode::AIPvp;
                        return;
                    case 2:
                        selectedMode = GameMode::TwoPlayerPvp;
                        return;
                    case 3:
                        selectedMode = GameMode::MonsterPve;
                        return;
                    case 4:
                        selectedMode = GameMode::BossPve;
                        return;
                    default:
                        break;
                }
            }
            continue;
        }

        if (choice == 3)
        {
            selectedMode = GameMode::Exploration;
            return;
        }
        if (choice == 4)
        {
            openQuickCharacterMenu(true);
            continue;
        }
        if (choice == 5)
        {
            openQuickWorldMenu();
            continue;
        }
        if (choice == 6)
        {
            displayActivityInformation();
            continue;
        }

        if (choice == 7)
        {
            displayDinotofuCompanion();
            saveCurrentProgress("Consultation du compagnon Dinotofu");
            continue;
        }
    }
}

void Game::displaySelectedMode()
{
    Console::clear();

    MenuScreen screen("ACTIVITÉ SÉLECTIONNÉE", "activity.selected");
    screen.setContinueInput("Valide pour lancer cette activité.");
    screen.addLine("Activité : " + getSelectedModeName());
    screen.addLine("Date actuelle : " + mainPlayer.formatWorldDateLine());
    screen.addLine("Moment actuel : " + mainPlayer.formatWorldDayPartLine());
    screen.addLine("Difficulté : " + getDifficultyName());
    screen.addLine("Règle de mort : " + getDeathRuleName());

    if (isMultiplayerSession())
    {
        screen.addLine("Groupe actif : " + std::to_string(partyPlayers.size() + 1) + " joueurs.");
    }

    TerminalInterface::renderMenuScreen(screen, false);
    Console::waitForEnter();
    Console::clear();
}


std::string Game::getSelectedModeName() const
{
    switch (selectedMode)
    {
        case GameMode::Story:
            return "Histoire";
        case GameMode::AIPvp:
            return "Combat - PvP IA";
        case GameMode::TwoPlayerPvp:
            return "Combat - PvP 2 joueurs / JcJ";
        case GameMode::MonsterPve:
            return "Combat - PvE monstres";
        case GameMode::BossPve:
            return "Combat - PvE Boss";
        case GameMode::Challenges:
            return "Quêtes";
        case GameMode::Exploration:
            return "Exploration";
        case GameMode::Locations:
            return "Lieux notables";
        case GameMode::NotableNpcs:
            return "PNJ notables";
        case GameMode::Exchange:
            return "Échange / don";
    }

    return "Activité inconnue";
}

Game::CombatRecapSnapshot Game::captureCombatRecapSnapshot() const
{
    CombatRecapSnapshot snapshot;
    snapshot.level = mainPlayer.getLevel();
    snapshot.experience = mainPlayer.getExperience();
    snapshot.hp = mainPlayer.getHp();
    snapshot.maxHp = mainPlayer.getMaxHp();
    snapshot.totalCopper = mainPlayer.getInventory().getTotalCopper();
    snapshot.coinStacks = mainPlayer.getInventory().getCoinStacks();
    snapshot.victories = mainPlayer.getVictories();
    snapshot.defeats = mainPlayer.getDefeats();
    snapshot.escapes = mainPlayer.getEscapes();
    snapshot.enemiesKilled = mainPlayer.getEnemiesKilled();
    snapshot.bossesKilled = mainPlayer.getBossesKilled();
    return snapshot;
}

void Game::updateLastCombatRecap(const CombatRecapSnapshot& beforeSnapshot)
{
    lastCombatRecap.available = true;
    lastCombatRecap.modeName = getSelectedModeName();
    lastCombatRecap.difficultyName = getDifficultyName();
    lastCombatRecap.before = beforeSnapshot;
    lastCombatRecap.after = captureCombatRecapSnapshot();
}

void Game::displayLastCombatRecap() const
{
    if (!lastCombatRecap.available)
    {
        MessageScreen::show(
            "DERNIER RÉCAP",
            "post_combat.last_recap.empty",
            {
                "Aucun combat récent enregistré dans cette session.",
                "Lance un combat pour que le registre compare l'avant et l'après."
            }
        );
        return;
    }

    const CombatRecapSnapshot& before = lastCombatRecap.before;
    const CombatRecapSnapshot& after = lastCombatRecap.after;

    const int levelGain = after.level - before.level;
    const std::string xpDeltaText = (levelGain > 0)
        ? ("+" + std::to_string(levelGain) + " niveau(x) atteint(s) (barre actuelle : " + std::to_string(after.experience) + " XP)")
        : ((after.experience - before.experience >= 0 ? "+" : "") + std::to_string(after.experience - before.experience));

    MessageScreen::show(
        "DERNIER RÉCAP DE COMBAT",
        "post_combat.last_recap.detail",
        {
            "Activité : " + lastCombatRecap.modeName,
            "Difficulté : " + lastCombatRecap.difficultyName,
            "",
            "Avant : niveau " + std::to_string(before.level)
                + " | XP " + std::to_string(before.experience)
                + " | PV " + std::to_string(before.hp) + "/" + std::to_string(before.maxHp)
                + " | Pièces " + Money::formatCoinStacks(before.coinStacks, false)
                + " | Total " + Money::formatWalletTotalFromCopper(before.totalCopper),
            "Après : niveau " + std::to_string(after.level)
                + " | XP " + std::to_string(after.experience)
                + " | PV " + std::to_string(after.hp) + "/" + std::to_string(after.maxHp)
                + " | Pièces " + Money::formatCoinStacks(after.coinStacks, false)
                + " | Total " + Money::formatWalletTotalFromCopper(after.totalCopper),
            "",
            "Variations :",
            "- Niveau : " + std::to_string(levelGain),
            "- Expérience : " + xpDeltaText,
            "- PV actuels : " + std::to_string(after.hp - before.hp),
            "- PV max : " + std::to_string(after.maxHp - before.maxHp),
            "- Pièces physiques : " + Money::formatCoinStackDelta(before.coinStacks, after.coinStacks),
            "- Valeur totale : " + Money::formatWalletTotalFromCopper(before.totalCopper) + " -> " + Money::formatWalletTotalFromCopper(after.totalCopper),
            "- Victoires : " + std::to_string(after.victories - before.victories),
            "- Défaites : " + std::to_string(after.defeats - before.defeats),
            "- Fuites : " + std::to_string(after.escapes - before.escapes),
            "- Ennemis vaincus : " + std::to_string(after.enemiesKilled - before.enemiesKilled),
            "- Boss vaincus : " + std::to_string(after.bossesKilled - before.bossesKilled)
        }
    );
}


void Game::launchSelectedMode()
{
    Combat combat;

    bool shouldShowPostCombatIntermission = false;

    if (selectedMode == GameMode::Story)
    {
        lastCombatRecap.available = false;
        launchStoryModePlaceholder();
        saveCurrentProgress("Passage dans le mode histoire");
    }
    else if (selectedMode == GameMode::Challenges)
    {
        lastCombatRecap.available = false;
        launchChallengeBoard();
        saveCurrentProgress("Quêtes");
    }
    else if (selectedMode == GameMode::Exploration)
    {
        lastCombatRecap.available = false;
        QuestMenu::openExploration(mainPlayer, selectedDifficulty, selectedDeathRule);
        saveCurrentProgress("Exploration");
    }
    else if (selectedMode == GameMode::Locations)
    {
        lastCombatRecap.available = false;
        QuestMenu::openLocations(mainPlayer, selectedDifficulty, selectedDeathRule);
        saveCurrentProgress("Lieux notables");
    }
    else if (selectedMode == GameMode::NotableNpcs)
    {
        lastCombatRecap.available = false;
        QuestMenu::openNotableNpcMenu(mainPlayer);
        saveCurrentProgress("PNJ notables");
    }
    else if (selectedMode == GameMode::Exchange)
    {
        lastCombatRecap.available = false;
        openExchangeMenu();
        saveCurrentProgress("Échange entre personnages");
    }
    else
    {
        const CombatRecapSnapshot beforeCombatSnapshot = captureCombatRecapSnapshot();
        const int daysBeforeCombat = mainPlayer.getWorldDaysElapsed();

        if (selectedMode != GameMode::BossPve && selectedMode != GameMode::MonsterPve && selectedMode != GameMode::AIPvp)
        {
            mainPlayer.recordCombatStarted();
            mainPlayer.getQuestLog().expireOverdueQuests(mainPlayer.getWorldDaysElapsed());
            QuestDeadlineSupport::synchronizeQuestConsequences(mainPlayer);
            ShopTransactionSystem::clearBuybackAfterCombat();
        }
        Console::useCombatTheme();

        switch (selectedMode)
        {
            case GameMode::AIPvp:
            {
                combat.launchAIPvp(mainPlayer);
                break;
            }

            case GameMode::TwoPlayerPvp:
            {
                combat.launchTwoPlayerPvp(mainPlayer, accountName, selectedDifficulty, selectedDeathRule);
                break;
            }

            case GameMode::MonsterPve:
            {
                if (isMultiplayerSession())
                {
                    mainPlayer.recordCombatStarted();
                    mainPlayer.getQuestLog().expireOverdueQuests(mainPlayer.getWorldDaysElapsed());
                    QuestDeadlineSupport::synchronizeQuestConsequences(mainPlayer);
                    ShopTransactionSystem::clearBuybackAfterCombat();
                    std::vector<Player*> party = getActivePartyPointers();
                    combat.launchMonsterPveTeam(party, selectedDifficulty, selectedDeathRule);
                }
                else
                {
                    combat.launchMonsterPve(mainPlayer, selectedDifficulty, selectedDeathRule);
                }
                break;
            }

            case GameMode::BossPve:
            {
                if (isMultiplayerSession())
                {
                    std::vector<Player*> party = getActivePartyPointers();
                    combat.launchBossPveTeam(party, selectedDifficulty, selectedDeathRule);
                }
                else
                {
                    combat.launchBossPve(mainPlayer, selectedDifficulty, selectedDeathRule);
                }
                break;
            }

            case GameMode::Story:
            case GameMode::Challenges:
            case GameMode::Exploration:
            case GameMode::Locations:
            case GameMode::NotableNpcs:
            case GameMode::Exchange:
                break;
        }

        Console::useNormalTheme();

        const bool combatActuallyOccurred =
            (selectedMode != GameMode::BossPve && selectedMode != GameMode::MonsterPve && selectedMode != GameMode::AIPvp)
            || (mainPlayer.getWorldDaysElapsed() != daysBeforeCombat)
            || (mainPlayer.getVictories() != beforeCombatSnapshot.victories)
            || (mainPlayer.getEnemiesKilled() != beforeCombatSnapshot.enemiesKilled)
            || (mainPlayer.getBossesKilled() != beforeCombatSnapshot.bossesKilled)
            || (mainPlayer.getDefeats() != beforeCombatSnapshot.defeats)
            || (mainPlayer.getEscapes() != beforeCombatSnapshot.escapes)
            || (mainPlayer.getHp() != beforeCombatSnapshot.hp)
            || (mainPlayer.getExperience() != beforeCombatSnapshot.experience)
            || (mainPlayer.getLevel() != beforeCombatSnapshot.level);

        if (combatActuallyOccurred)
        {
            if (selectedMode == GameMode::BossPve || selectedMode == GameMode::MonsterPve || selectedMode == GameMode::AIPvp)
            {
                ShopTransactionSystem::clearBuybackAfterCombat();
            }
            updateLastCombatRecap(beforeCombatSnapshot);
            ShopRotationSystem::markShopsDirtyAfterCombat();
            shouldShowPostCombatIntermission = true;
        }

        std::vector<std::string> timeReportLines = mainPlayer.consumeWorldTimeReportLines();
        if (!timeReportLines.empty())
        {
            MessageScreen::show("FIN DE JOURNÉE", "combat.time_report", timeReportLines);
        }

        if (mainPlayer.isDead() && DifficultyRules::isPermanentDeath(selectedDifficulty, selectedDeathRule))
        {
            if (mainPlayer.getLevel() <= 1)
            {
                mainPlayer.grantTitle("Premier pas, dernier souffle");
            }
            std::string fatalCause;
            std::string fatalKiller;
            std::string fatalLocation;
            LegacyAndScarSystem::extractLastFatalContext(mainPlayer, fatalCause, fatalKiller, fatalLocation);
            const DeathRecordData deathRecord = DeathRecord::buildFromPlayer(
                mainPlayer,
                accountName,
                selectedDifficulty,
                selectedDeathRule,
                fatalCause,
                fatalKiller,
                fatalLocation
            );
            DeathRecord::saveForAccount(deathRecord);

            saveCurrentProgress("Mort définitive");

            std::vector<std::string> deathLines = DeathRecord::buildNarratedDeathLines(deathRecord);
            const std::string spouseEpilogue = HomeLifeAndRomanceSystem::buildSpouseMourningEpilogue(mainPlayer);
            if (!spouseEpilogue.empty())
            {
                deathLines.push_back("");
                deathLines.push_back(spouseEpilogue);
            }
            MessageScreen::show(
                "MORT RACONTÉE",
                "death.narrated.final",
                deathLines,
                false
            );

            if (SaveManager::movePlayableCharacterToDead(accountName, mainPlayer.getName()))
            {
                MessageScreen::show(
                    "REGISTRE DES MORTS",
                    "combat.lethal.main_moved",
                    {
                        "Le personnage a été déplacé dans le registre des morts.",
                        "Il ne sera plus disponible dans les personnages jouables."
                    },
                    false
                );
            }
            else
            {
                MessageScreen::show(
                    "REGISTRE DES MORTS",
                    "combat.lethal.main_move_failed",
                    {
                        "Le registre des morts refuse de se fermer correctement autour de ce personnage.",
                        "La sauvegarde de mort a tout de même été tentée."
                    },
                    false
                );
            }

            DeathPenaltySystem::displayLethalDeathCorruption();
            Console::waitForEnter();
            return;
        }

        if (combatActuallyOccurred)
        {
            savePartyProgress("Fin de combat");
            QuestMenu::maybeOfferRandomInterception(mainPlayer, selectedDifficulty, selectedDeathRule);
            savePartyProgress("Événement de quête éventuel");
        }
    }

    bool continuePlaying = shouldShowPostCombatIntermission ? openPostCombatMenu() : true;

    if (continuePlaying)
    {
        chooseGameMode();
        displaySelectedMode();
        launchSelectedMode();
        return;
    }

    savePartyProgress("Fin de session");
}

void Game::launchChallengeBoard()
{
    QuestMenu::openQuestHub(mainPlayer);
}

void Game::addOutOfCombatUtilityOptions(MenuScreen& screen, bool inventoryAvailable, bool saveAvailable) const
{
    (void)saveAvailable;
    std::string description = "Personnage, saisie libre, options de partie et sauvegarde.";
    if (!inventoryAvailable)
    {
        description = "Personnage, saisie libre, options de partie et sauvegarde. Inventaire indisponible ici.";
    }

    screen.addOption(
        UtilityChoiceOutOfCombatMenu,
        "Menu rapide",
        description,
        true,
        "utility.quick_menu",
        makeUtilityItemData(mainPlayer, "menu", "Menu rapide", description)
    );
}

void Game::openQuickCharacterMenu(bool inventoryAvailable)
{
    while (true)
    {
        MenuScreen screen("PERSONNAGE", "utility.quick.character");
        screen.addSubtitle("Tout ce qui appartient directement au personnage");
        screen.addLine(mainPlayer.getName() + " | Niveau " + std::to_string(mainPlayer.getLevel()) + " | " + mainPlayer.getRaceText() + " / " + mainPlayer.getType());
        screen.addLine("PV : " + std::to_string(mainPlayer.getHp()) + "/" + std::to_string(mainPlayer.getMaxHp()));
        screen.addLine("Actifs équipés : " + std::to_string(mainPlayer.getEquippedActiveSkills().size()) + "/" + std::to_string(Player::MAX_EQUIPPED_ACTIVE_SKILLS)
            + " | Passifs activés : " + std::to_string(mainPlayer.getEnabledPassiveSkills().size()) + "/" + std::to_string(Player::MAX_ENABLED_PASSIVE_SKILLS));
        for (const std::string& line : buildCurrentLoadoutSynergyLines(mainPlayer))
        {
            screen.addLine(line);
        }
        screen.addBackOption();
        screen.addOption(
            1,
            "Inventaire",
            "Gérer objets, équipement et potions hors combat. Le craft reste aussi accessible directement ci-dessous.",
            inventoryAvailable,
            "utility.character.inventory",
            makeUtilityItemData(mainPlayer, "open", "Inventaire", "Gestion hors combat.", inventoryAvailable ? "Disponible" : "Indisponible")
        );
        screen.addOption(
            2,
            "Compétences - actifs / passifs",
            "Équiper ou déséquiper les actifs, activer ou désactiver les passifs.",
            true,
            "utility.character.skills",
            makeUtilityItemData(mainPlayer, "equip", "Compétences - actifs / passifs", "Limites actuelles : 10 actifs équipés et 10 passifs activés.")
        );
        screen.addOption(
            3,
            "Titres",
            "Voir, comprendre et équiper les titres du personnage.",
            true,
            "utility.character.titles",
            makeUtilityItemData(mainPlayer, "inspect", "Titres", "Identité, réputation et titres équipés.")
        );
        screen.addOption(
            4,
            "Quêtes acceptées / journal",
            "Afficher les quêtes actives, prêtes, principales, de guilde et terminées.",
            true,
            "utility.character.quests",
            makeUtilityItemData(mainPlayer, "quest", "Quêtes acceptées", "Journal du personnage.")
        );
        screen.addOption(
            5,
            "Statistiques / progression",
            "Résumé, Top 3, compétences connues, équipement et états spéciaux.",
            true,
            "utility.character.statistics",
            makeUtilityItemData(mainPlayer, "inspect", "Statistiques / progression", "Résumé complet du personnage.")
        );
        screen.addOption(
            6,
            "Équipement rapide",
            "Afficher l'équipement actuel sans ouvrir tout l'inventaire.",
            true,
            "utility.character.quick_equipment",
            makeUtilityItemData(mainPlayer, "inspect", "Équipement rapide", "Vue courte des armes et protections.")
        );
        screen.addOption(
            7,
            "Attributs",
            "Consulter tes 6 caractéristiques D&D, dépenser tes points ou replacer tes tirages avant le niveau 3.",
            true,
            "utility.character.attributes",
            makeUtilityItemData(mainPlayer, "open", "Attributs", "Cette voie reste scellée pour l'instant.", "Scellé")
        );
        screen.addOption(
            8,
            "Équipe",
            "Inspecter les recrues, parts, ordre de groupe, bilan hebdomadaire et note multi en ligne.",
            true,
            "utility.character.team",
            makeUtilityItemData(mainPlayer, "team", "Équipe", "Gestion de groupe / clan.")
        );
        screen.addOption(
            9,
            "Échange / don",
            "Transférer des ressources entre personnages compatibles.",
            true,
            "utility.character.exchange",
            makeUtilityItemData(mainPlayer, "barter", "Échange / don", "Transfert protégé entre personnages.")
        );
        screen.addOption(
            10,
            "Artisanat / craft",
            "Ouvrir directement les schémas de fabrication connus sans devoir chercher l'option au fond de l'inventaire.",
            inventoryAvailable,
            "utility.character.craft",
            makeUtilityItemData(mainPlayer, "create", "Artisanat / craft", "Fabrication à partir des recettes dont les composants sont connus.", inventoryAvailable ? "Disponible" : "Indisponible")
        );
        screen.addOption(
            11,
            "Stats",
            "Fiche courte : identité, temps de jeu, argent, PV/mana, dégâts et protection.",
            true,
            "utility.character.stats_compact",
            makeUtilityItemData(mainPlayer, "inspect", "Stats", "Fiche compacte immédiatement lisible.")
        );
        screen.addOption(
            12,
            "Archives des morts, Cicatrices & Héritage",
            "Consulter tes cicatrices actives, les morts racontées du compte et honorer une tombe en Mortel/Léthal.",
            true,
            "utility.character.death_legacy",
            makeUtilityItemData(mainPlayer, "inspect", "Cicatrices & Héritage", "Archives des morts et stèles d'héritage.")
        );

        const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis une option personnage.");
        Console::clear();

        if (choice == 0)
        {
            return;
        }
        if (choice == 1)
        {
            if (!inventoryAvailable)
            {
                MessageScreen::show("INVENTAIRE", "utility.character.inventory.unavailable", {"L'inventaire n'est pas disponible sur cet écran."});
                continue;
            }
            InventoryMenu::open(mainPlayer);
            saveCurrentProgress("Inventaire depuis Personnage");
            Console::clear();
            continue;
        }
        if (choice == 2)
        {
            StatisticsMenu::openSkillLoadoutMenu(mainPlayer);
            saveCurrentProgress("Gestion actifs et passifs");
            Console::clear();
            continue;
        }
        if (choice == 3)
        {
            StatisticsMenu::displayTitleCatalog(mainPlayer);
            saveCurrentProgress("Consultation des titres");
            continue;
        }
        if (choice == 4)
        {
            QuestMenu::consultOnly(mainPlayer);
            continue;
        }
        if (choice == 5)
        {
            StatisticsMenu::open(mainPlayer, selectedDifficulty, true);
            saveCurrentProgress("Consultation des statistiques et compétences");
            continue;
        }
        if (choice == 6)
        {
            mainPlayer.displaySimpleEquipment();
            Console::waitForEnter();
            Console::clear();
            continue;
        }
        if (choice == 7)
        {
            AttributeMenu::open(mainPlayer);
            saveCurrentProgress("Gestion des attributs D&D");
            Console::clear();
            continue;
        }
        if (choice == 8)
        {
            QuestMenu::openTeamMenu(mainPlayer);
            saveCurrentProgress("Menu Équipe depuis Personnage");
            Console::clear();
            continue;
        }
        if (choice == 9)
        {
            openExchangeMenu();
            saveCurrentProgress("Échange entre personnages");
            continue;
        }
        if (choice == 10)
        {
            if (!inventoryAvailable)
            {
                MessageScreen::show("ARTISANAT", "utility.character.craft.unavailable", {"L'inventaire n'est pas disponible sur cet écran, donc les composants ne peuvent pas être utilisés."});
                continue;
            }
            InventorySelection::openCraft(mainPlayer);
            saveCurrentProgress("Artisanat depuis Personnage");
            Console::clear();
            continue;
        }
        if (choice == 11)
        {
            const long long seconds = std::max(0LL, mainPlayer.getRealPlayTimeSeconds());
            const long long hours = seconds / 3600;
            const long long minutes = (seconds % 3600) / 60;
            const long long remainingSeconds = seconds % 60;
            std::ostringstream playTime;
            playTime << hours << " h " << minutes << " min " << remainingSeconds << " s";

            const int protection = mainPlayer.hasEquippedArmor()
                ? mainPlayer.getEquippedArmor().getDamageReduction()
                : 0;

            const DndAttributes& attrs = mainPlayer.getAttributes();
            std::string bonusClassesLine = "Classes bonus : aucune";
            if (DndSystem::hasLevel50BonusClass(mainPlayer) || DndSystem::hasLevel100BonusClass(mainPlayer))
            {
                bonusClassesLine = "Classes bonus : ";
                if (DndSystem::hasLevel50BonusClass(mainPlayer))
                {
                    bonusClassesLine += "Niv.50 " + DndSystem::level50BonusClassName(mainPlayer);
                }
                if (DndSystem::hasLevel100BonusClass(mainPlayer))
                {
                    if (DndSystem::hasLevel50BonusClass(mainPlayer)) bonusClassesLine += " | ";
                    bonusClassesLine += "Niv.100 " + DndSystem::level100BonusClassName(mainPlayer);
                }
            }

            MessageScreen::show(
                "STATS",
                "utility.character.stats_compact.detail",
                {
                    "Nom : " + mainPlayer.getName(),
                    "Race : " + mainPlayer.getRaceText() + " | Classe : " + mainPlayer.getType() + " | Niveau : " + std::to_string(mainPlayer.getLevel()),
                    bonusClassesLine,
                    "Attributs D&D : FOR " + std::to_string(attrs.getStrength())
                        + " | DEX " + std::to_string(DndSystem::effectiveDexterity(mainPlayer))
                        + " | CON " + std::to_string(DndSystem::effectiveConstitution(mainPlayer))
                        + " | INT " + std::to_string(attrs.getIntelligence())
                        + " | SAG " + std::to_string(attrs.getWisdom())
                        + " | CHA " + std::to_string(attrs.getCharisma()),
                    "Classe d'Armure (CA D&D 2014) : " + std::to_string(DndSystem::playerArmorClass(mainPlayer))
                        + " | Toucher mêlée : " + (DndSystem::playerAttackBonus(mainPlayer, true) >= 0 ? "+" : "") + std::to_string(DndSystem::playerAttackBonus(mainPlayer, true))
                        + " | Points à répartir : " + std::to_string(mainPlayer.getUnspentAttributePoints()),
                    "Date actuelle : " + mainPlayer.formatWorldDateLine(),
                    "Moment actuel : " + mainPlayer.formatWorldDayPartLine(),
                    "Argent réel : " + mainPlayer.getInventory().getWalletLine(),
                    "Valeur totale exacte : " + std::to_string(mainPlayer.getInventory().getTotalCopper()) + " PC",
                    "Temps réel joué : " + playTime.str(),
                    "PV : " + std::to_string(mainPlayer.getHp()) + "/" + std::to_string(mainPlayer.getMaxHp()),
                    "Mana : " + std::to_string(mainPlayer.getMana()) + "/" + std::to_string(mainPlayer.getMaxMana())
                        + " | Voie magique : " + mainPlayer.getMagicChannelingStyleLabel()
                        + " | Rythme : " + mainPlayer.getMagicRecoveryLabel(),
                    "Connaissances magiques : " + std::to_string(MagicStudyRules::magicKnowledgeScore(mainPlayer))
                        + " (" + MagicStudyRules::magicKnowledgeLabel(MagicStudyRules::magicKnowledgeScore(mainPlayer)) + ")",
                    mainPlayer.getMagicSupportStatusLine(),
                    "Dégâts de base : " + std::to_string(mainPlayer.getMinDamage()) + " à " + std::to_string(mainPlayer.getMaxDamage()) + " | Critique : " + std::to_string(mainPlayer.getCriticalDamage()),
                    "Protection équipée : " + std::to_string(protection)
                },
                false
            );
            continue;
        }
        if (choice == 12)
        {
            DeathStatisticsMenu::open(mainPlayer, accountName, selectedDifficulty, selectedDeathRule);
            saveCurrentProgress("Consultation cicatrices et héritage");
            Console::clear();
            continue;
        }
    }
}

void Game::openQuickWorldMenu()
{
    while (true)
    {
        const bool questHubLikely = hasLikelyQuestHubObjective(mainPlayer);
        const bool locationNpcQuestLikely = hasLikelyLocationOrNpcQuest(mainPlayer);
        MenuScreen screen("MONDE / VILLE", "activity.world.menu");
        screen.addSubtitle("Activité de visite : guilde, lieux, PNJ, boutiques et services regroupés");
        screen.addLine("Date : " + mainPlayer.formatWorldDateLine() + " | Moment : " + mainPlayer.formatWorldDayPartLine());
        screen.addLine("Cette section représente des lieux visitables, pas un raccourci de poche du menu rapide.");
        screen.addLine("Les boutiques gardent leurs achats, ventes, discussions et quêtes du vendeur dans le même comptoir.");
        for (const std::string& line : buildWorldVisitAmbienceLines(mainPlayer, questHubLikely, locationNpcQuestLikely))
        {
            screen.addLine(line);
        }
        const std::string cityLabel = QuestMenu::currentCityDisplayName(mainPlayer);
        screen.addBackOption();
        screen.addOption(
            1,
            "Visiter la ville actuelle (" + cityLabel + ")",
            "Accès direct aux bâtiments, chaînes locales, rencontres sociales et services de " + cityLabel + ".",
            true,
            "utility.world.current_city",
            makeActivityItemData("Monde / ville", "travel", "Ville actuelle (" + cityLabel + ")", "Bâtiments, chaînes de quêtes locales, rencontres et services directs.", "Accès direct", cityLabel, true)
        );
        screen.addOption(
            2,
            "Quêtes / guilde" + questActivityTag(questHubLikely),
            "Quête principale, journal, panneau de guilde, demandes et objectifs à rendre." + questActivityTag(questHubLikely),
            true,
            "utility.world.quests",
            makeActivityItemData("Monde / ville", "quest", "Quêtes / guilde", "Journal, panneau, demandes et validations.", questHubLikely ? "Quête probable" : "Disponible", "Progression", questHubLikely)
        );
        screen.addOption(
            3,
            "Lieux, PNJ et services" + questActivityTag(locationNpcQuestLikely),
            "Ville, extérieur, contacts, forge, guilde, auberge, infirmerie et services précis." + questActivityTag(locationNpcQuestLikely),
            true,
            "utility.world.locations",
            makeActivityItemData("Monde / ville", "travel", "Lieux, PNJ et services", "Endroits précis et contacts associés.", locationNpcQuestLikely ? "Quête probable" : "Disponible", "Ville / services", locationNpcQuestLikely)
        );
        screen.addOption(
            4,
            "Boutiques et comptoirs",
            "Acheter, vendre, discuter, voir les quêtes du vendeur ou utiliser un service spécial.",
            true,
            "utility.world.shops",
            makeActivityItemData("Monde / ville", "shop", "Boutiques et comptoirs", "Achat, vente, discussion, quêtes et services spéciaux du même vendeur.", "Disponible", "Économie")
        );
        screen.addOption(
            5,
            "PNJ notables / personnages spéciaux" + questActivityTag(locationNpcQuestLikely),
            "Parler aux personnages importants, contacts connus, habitants et figures spéciales." + questActivityTag(locationNpcQuestLikely),
            true,
            "utility.world.notable_npcs",
            makeActivityItemData("Monde / ville", "talk", "PNJ notables / personnages spéciaux", "Contacts du monde classés par rôle.", locationNpcQuestLikely ? "Quête probable" : "Disponible", "Dialogues", locationNpcQuestLikely)
        );
        screen.addOption(
            6,
            "Stand d'entraînement",
            "Apprendre une technique, observer, travailler appuis ou résistance environnementale.",
            true,
            "utility.world.training",
            makeActivityItemData("Monde / ville", "train", "Stand d'entraînement", "Entraînement court hors combat.", "Disponible", "Progression")
        );
        screen.addOption(
            7,
            "Rumeurs et priorités locales",
            "Relire les signaux de ville : moment, état du corps, quêtes probables et lieu à visiter ensuite.",
            true,
            "utility.world.local_priorities",
            makeActivityItemData("Monde / ville", "inspect", "Rumeurs et priorités locales", "Lecture courte des signaux locaux sans quitter la ville.", "Lecture", "Ville / aide", questHubLikely || locationNpcQuestLikely)
        );
        screen.addOption(
            8,
            "Préparer la prochaine sortie",
            "Relire les priorités avant départ : soin, outils, observation, coffres, artisanat et renforts mercenaires.",
            true,
            "utility.world.prepare_next_run",
            makeActivityItemData("Monde / ville", "inspect", "Préparer la prochaine sortie", "Rappel court des préparatifs utiles avant de repartir.", "Préparation", "Ville / aide", true)
        );

        const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis une option monde / ville.");
        Console::clear();

        if (choice == 0)
        {
            return;
        }
        if (choice == 1)
        {
            QuestMenu::openCurrentCityHub(mainPlayer, selectedDifficulty, selectedDeathRule);
            saveCurrentProgress("Visite directe de la ville");
            continue;
        }
        if (choice == 2)
        {
            QuestMenu::openQuestHub(mainPlayer);
            saveCurrentProgress("Quêtes depuis Monde / ville");
            continue;
        }
        if (choice == 3)
        {
            QuestMenu::openLocations(mainPlayer, selectedDifficulty, selectedDeathRule);
            saveCurrentProgress("Lieux et services depuis Monde / ville");
            continue;
        }
        if (choice == 4)
        {
            ShopMenu::open(mainPlayer);
            saveCurrentProgress("Boutiques depuis Monde / ville");
            continue;
        }
        if (choice == 5)
        {
            QuestMenu::openNotableNpcMenu(mainPlayer);
            saveCurrentProgress("PNJ notables depuis Monde / ville");
            continue;
        }
        if (choice == 6)
        {
            if (TrainingGroundMenu::open(mainPlayer))
            {
                saveCurrentProgress("Stand d'entraînement depuis Monde / ville");
            }
            continue;
        }
        if (choice == 7)
        {
            std::vector<std::string> lines;
            lines.push_back("Tu prends quelques secondes pour relire la ville au lieu de courir vers le prochain comptoir.");
            const std::vector<std::string> ambience = buildWorldVisitAmbienceLines(mainPlayer, questHubLikely, locationNpcQuestLikely);
            lines.insert(lines.end(), ambience.begin(), ambience.end());
            if (questHubLikely)
            {
                lines.push_back("Priorité probable : la guilde ou le journal ont quelque chose à régler avant de repartir.");
            }
            if (locationNpcQuestLikely)
            {
                lines.push_back("Priorité probable : un lieu précis ou un PNJ semble lié à une quête active.");
            }
            if (!questHubLikely && !locationNpcQuestLikely)
            {
                lines.push_back("Aucune priorité urgente ne ressort. Boutique, forge, entraînement ou préparation restent de bons choix.");
                lines.push_back("Lecture de ville : sans urgence, c'est le bon moment pour vérifier équipement, réparation, coffres suspects, mercenaires ou informations de bestiaire.");
                lines.push_back("Lecture de build : si plusieurs actions importantes affichent un malus de classe, mieux vaut passer par boutique/forge avant une sortie difficile.");
            }
            if (mainPlayer.getMaxHp() > 0 && mainPlayer.getHp() * 100 <= mainPlayer.getMaxHp() * 35)
            {
                lines.push_back("Ton état attire les regards : l'auberge, l'infirmerie ou une vraie pause seraient plus sages qu'une nouvelle sortie.");
            }
            MessageScreen::show("RUMEURS ET PRIORITÉS", "activity.world.local_priorities", lines, false);
            continue;
        }
        if (choice == 8)
        {
            std::vector<std::string> lines = buildWorldPreparationLines(mainPlayer, questHubLikely, locationNpcQuestLikely);
            lines.push_back("Rappel : cette préparation ne consomme pas de sortie. Elle sert à mieux choisir entre guilde, boutique, forge, entraînement ou exploration.");
            MessageScreen::show("PRÉPARER LA SORTIE", "activity.world.prepare_next_run", lines, false);
            continue;
        }
    }
}


void Game::openOutOfCombatUtilityMenu(bool inventoryAvailable)
{
    while (true)
    {
        MenuScreen screen("MENU RAPIDE", "utility.quick.menu");
        screen.addSubtitle("Hub constant, rangé par rôle");
        screen.addLine("Date : " + mainPlayer.formatWorldDateLine() + " | Moment : " + mainPlayer.formatWorldDayPartLine());
        screen.addLine("Fréquence des indications : " + mainPlayer.getInterfaceHintFrequencyLabel());
        screen.addBackOption();
        screen.addOption(1, "Personnage", "Inventaire, compétences, actifs/passifs, titres, quêtes, stats, équipe et échange.", true, "utility.quick.character", makeUtilityItemData(mainPlayer, "menu", "Personnage", "Ce qui appartient directement au personnage."));
        screen.addOption(2, "Parler au gardien / saisie libre", "Écrire une phrase, un choix ou une commande.", true, "utility.quick.guardian", makeUtilityItemData(mainPlayer, "guardian", "Gardien du monde", "Saisie libre hors combat."));
        screen.addOption(3, "Compagnon Dinotofu", "Conseils courts selon la situation actuelle.", true, "utility.quick.companion", makeUtilityItemData(mainPlayer, "inspect", "Compagnon Dinotofu", "Assistant du logo.", "Guide"));
        screen.addOption(4, "Options de partie", "Paramètres, journal bêta, données altérées et options de confort.", true, "utility.quick.session_options", makeUtilityItemData(mainPlayer, "settings", "Options de partie", "Réglages et informations de session."));
        screen.addOption(5, "Options de sauvegarde", "Sauvegarder, retourner au menu ou quitter proprement.", true, "utility.quick.save_options", makeUtilityItemData(mainPlayer, "save", "Options de sauvegarde", "Sauvegarde et sortie.", "Fin de menu"));

        const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis une option du menu hors combat.");
        Console::clear();

        if (choice == 0)
        {
            return;
        }
        if (choice == 1)
        {
            openQuickCharacterMenu(inventoryAvailable);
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
            openQuickSessionOptionsMenu();
            continue;
        }
        if (choice == 5)
        {
            openQuickSaveOptionsMenu();
            continue;
        }
    }
}


bool Game::handleOutOfCombatUtilityChoice(int choice, bool inventoryAvailable)
{
    if (choice == UtilityChoiceOutOfCombatMenu)
    {
        openOutOfCombatUtilityMenu(inventoryAvailable);
        return true;
    }

    if (choice == UtilityChoiceSettings)
    {
        openInterfaceSettingsMenu();
        return true;
    }

    if (choice == UtilityChoiceTeam)
    {
        QuestMenu::openTeamMenu(mainPlayer);
        saveCurrentProgress("Menu Équipe hors combat");
        Console::clear();
        return true;
    }

    if (choice == UtilityChoiceGuardian)
    {
        openGuardianInputMenu();
        return true;
    }

    if (choice == UtilityChoiceInventory)
    {
        if (!inventoryAvailable)
        {
            MessageScreen::show(
                "INVENTAIRE",
                "utility.inventory.unavailable",
                {"L'inventaire n'est pas disponible sur cet écran."}
            );
            return true;
        }

        InventoryMenu::open(mainPlayer);
        saveCurrentProgress("Inventaire hors combat");
        Console::clear();
        return true;
    }

    if (choice == UtilityChoiceQuickSave)
    {
        saveCurrentProgress("Sauvegarde rapide hors combat");
        Console::waitForEnter();
        Console::clear();
        return true;
    }

    if (choice == UtilityChoiceSaveQuit)
    {
        savePartyProgress("Sauvegarder et quitter");
        MessageScreen::show(
            "SAUVEGARDE",
            "utility.save_quit.done",
            {"Progression sauvegardée. Fermeture de Dinotofu."},
            false
        );
        throw QuitGameRequest();
    }

    if (choice == UtilityChoiceSaveReturnMenu)
    {
        savePartyProgress("Sauvegarder et retourner au Menu de voyage");
        throw ReturnToActivityMenuRequest();
    }

    if (choice == UtilityChoiceAlteredData && mainPlayer.isAlteredByCheats())
    {
        CheatManager::openAlteredDataMenu(mainPlayer, selectedDifficulty, selectedDeathRule);
        saveCurrentProgress("Données altérées");
        return true;
    }

    return false;
}


bool Game::openPostCombatMenu()
{
    while (true)
    {
        const bool hasLastCombatRecap = lastCombatRecap.available;
        MenuScreen screen("INTERMÈDE APRÈS SORTIE", "post_combat.intermission");
        screen.addSubtitle(mainPlayer.getName() + " | Niveau " + std::to_string(mainPlayer.getLevel()));
        screen.addLine("La poussière retombe quelques secondes avant de reprendre la route.");
        screen.addLine("PV : " + std::to_string(mainPlayer.getHp()) + "/" + std::to_string(mainPlayer.getMaxHp()));
        screen.addLine("Argent séparé : " + mainPlayer.getInventory().getWalletLine());
        screen.addLine("Argent total : " + mainPlayer.getInventory().getWalletTotalLine());

        if (hasLastCombatRecap)
        {
            const CombatRecapSnapshot& before = lastCombatRecap.before;
            const CombatRecapSnapshot& after = lastCombatRecap.after;
            const int xpDelta = after.experience - before.experience;
            const int hpDelta = after.hp - before.hp;
            const int victoryDelta = after.victories - before.victories;
            const int defeatDelta = after.defeats - before.defeats;
            const int escapeDelta = after.escapes - before.escapes;
            const int enemyDelta = after.enemiesKilled - before.enemiesKilled;
            const int bossDelta = after.bossesKilled - before.bossesKilled;
            const int hpPercent = after.maxHp > 0 ? (after.hp * 100 / after.maxHp) : 0;

            const int levelGain = after.level - before.level;
            const std::string xpSummary = (levelGain > 0)
                ? ("+" + std::to_string(levelGain) + " niv. (barre " + std::to_string(after.experience) + " XP)")
                : ((xpDelta >= 0 ? "+" : "") + std::to_string(xpDelta));

            screen.addLine("Résumé de la sortie : " + lastCombatRecap.modeName + " | " + lastCombatRecap.difficultyName + ".");
            screen.addLine(
                "Bilan : XP " + xpSummary
                + " | Pièces " + Money::formatCoinStackDelta(before.coinStacks, after.coinStacks)
                + " | Total PC " + std::to_string(before.totalCopper) + " -> " + std::to_string(after.totalCopper)
                + " | PV " + std::to_string(hpDelta)
                + " | Ennemis " + std::to_string(enemyDelta)
                + " | Boss " + std::to_string(bossDelta)
                + "."
            );

            if (defeatDelta > 0)
            {
                screen.addLine("Phrase de retour : le registre garde une trace froide de cette chute, mais la route n'est pas encore terminée.");
            }
            else if (bossDelta > 0)
            {
                screen.addLine("Phrase de retour : quelque chose de plus ancien que les monstres ordinaires vient de perdre son souffle.");
            }
            else if (victoryDelta > 0 && hpPercent <= 30)
            {
                screen.addLine("Phrase de retour : tu reviens debout, mais ton souffle dit clairement que ce n'était pas une balade.");
            }
            else if (victoryDelta > 0)
            {
                screen.addLine("Phrase de retour : les traces derrière toi racontent assez bien qui a dominé l'affrontement.");
            }
            else if (escapeDelta > 0)
            {
                screen.addLine("Phrase de retour : parfois, survivre vaut mieux qu'une tombe héroïque au mauvais endroit.");
            }
            else
            {
                screen.addLine("Phrase de retour : le calme revient, assez longtemps pour vérifier ton sac et reprendre tes repères.");
            }
        }
        else
        {
            screen.addLine("Résumé de la sortie : aucun bilan récent enregistré dans cette session.");
            screen.addLine("Phrase de retour : le monde attend encore de savoir ce que tu vas lui arracher.");
        }

        screen.addLine("Continuer ramène au Menu de voyage. Monde / ville y reste l'activité des lieux visitables.");
        screen.addOption(0, "Continuer", "Retourner au Menu de voyage.", true, "post_combat.continue", makeUtilityItemData(mainPlayer, "continue", "Continuer", "Retourner au Menu de voyage."));
        screen.addOption(1, "Personnage", "Inventaire, compétences, titres, quêtes acceptées, statistiques, équipe et échange.", true, "post_combat.character", makeUtilityItemData(mainPlayer, "menu", "Personnage", "Accès direct au sous-menu personnage."));
        screen.addOption(2, "Dernier récap détaillé", hasLastCombatRecap ? "Relire le bilan complet avant/après combat." : "Aucun combat récent enregistré dans cette session.", hasLastCombatRecap, "post_combat.last_recap", makeUtilityItemData(mainPlayer, "inspect", "Dernier récap", "Relire le bilan complet avant/après combat.", hasLastCombatRecap ? "Disponible" : "Indisponible"));
        screen.addOption(3, "Journal technique / diagnostic", "Voir où trouver le journal technique local.", true, "post_combat.beta_log", makeUtilityItemData(mainPlayer, "inspect", "Journal technique", "Chemin du fichier de logs local.", "Logs"));
        screen.addOption(UtilityChoiceOutOfCombatMenu, "Menu rapide", "Personnage, saisie libre, options de partie et sauvegarde.", true, "utility.quick_menu", makeUtilityItemData(mainPlayer, "menu", "Menu rapide", "Hub constant hors combat."));

        int choice = TerminalInterface::askMenuChoiceFromOptions(
            screen,
            "Veuillez choisir une option affichée."
        );

        Console::clear();

        if (choice == 0)
        {
            return true;
        }
        if (choice == UtilityChoiceOutOfCombatMenu)
        {
            openOutOfCombatUtilityMenu(true);
            continue;
        }
        if (choice == 1)
        {
            openQuickCharacterMenu(true);
            continue;
        }
        if (choice == 2)
        {
            displayLastCombatRecap();
            continue;
        }
        if (choice == 3)
        {
            MessageScreen::show(
                "JOURNAL TECHNIQUE",
                "post_combat.beta_log.detail",
                {
                    "Fichier local à envoyer au dev si un combat, une exploration ou un menu bug :",
                    RuntimeLog::currentLogPath(),
                    "Le fichier est recréé pendant la session et peut être supprimé sans danger.",
                    "Le dernier récap de combat reste disponible dans ce même menu pour compléter ce journal."
                },
                false
            );
            continue;
        }
    }
}



void Game::openExchangeMenu()
{
    std::vector<AccountSaveSummary> accounts = SaveManager::listAccounts();

    if (accounts.empty())
    {
        MenuScreen emptyScreen("ÉCHANGE / DON", "exchange.no_account");
        emptyScreen.addLine("Aucun autre compte disponible pour un échange.");
        TerminalInterface::renderMenuScreen(emptyScreen, false);
        Console::waitForEnter();
        Console::clear();
        return;
    }

    int accountChoice = askExchangeAccountIndex(accounts, accountName);

    if (accountChoice < 0)
    {
        return;
    }

    std::string targetAccount = accounts[static_cast<std::size_t>(accountChoice)].accountName;
    std::vector<CharacterSaveSummary> characters = SaveManager::listPlayableCharacters(targetAccount);

    if (characters.empty())
    {
        MenuScreen emptyCharacterScreen("PERSONNAGE CIBLE", "exchange.character.empty");
        emptyCharacterScreen.addLine("Ce compte n'a aucun personnage jouable.");
        emptyCharacterScreen.addLine("Compte : " + targetAccount);
        TerminalInterface::renderMenuScreen(emptyCharacterScreen, false);
        Console::waitForEnter();
        Console::clear();
        return;
    }

    int characterChoice = askExchangeCharacterIndex(
        characters,
        targetAccount,
        accountName,
        mainPlayer.getName()
    );

    if (characterChoice < 0)
    {
        return;
    }

    CharacterSaveSummary targetSummary = characters[static_cast<std::size_t>(characterChoice)];

    if (targetAccount == accountName && targetSummary.characterName == mainPlayer.getName())
    {
        Console::clear();
        MessageScreen::show(
            "ÉCHANGE IMPOSSIBLE",
            "exchange.forbidden.same_character",
            {"Tu ne peux pas échanger avec le même personnage."}
        );
        return;
    }

    Player targetPlayer;
    DifficultyMode targetDifficulty = DifficultyMode::Normal;
    DeathRuleMode targetDeathRule = DeathRuleRules::defaultForDifficulty(targetDifficulty);

    if (!SaveManager::loadPlayerSnapshot(targetSummary, targetPlayer, targetDifficulty, targetDeathRule))
    {
        Console::clear();
        MessageScreen::show(
            "ÉCHANGE IMPOSSIBLE",
            "exchange.load_target_failed",
            {"Impossible de charger le personnage cible."}
        );
        return;
    }

    if (mainPlayer.isAlteredByCheats() || targetPlayer.isAlteredByCheats())
    {
        Console::clear();
        MessageScreen::show(
            "ÉCHANGE IMPOSSIBLE",
            "exchange.forbidden.altered",
            {
                "Échange impossible.",
                "Un personnage altéré ne peut pas transférer de ressources réelles."
            }
        );
        return;
    }

    if (mainPlayer.isClone() || targetPlayer.isClone())
    {
        Console::clear();
        MessageScreen::show(
            "ÉCHANGE IMPOSSIBLE",
            "exchange.forbidden.clone",
            {
                "Un clone ne peut pas donner ou recevoir d'objets réels.",
                "Le registre refuse les silhouettes copiées dans les échanges réels."
            }
        );
        return;
    }

    bool currentIsDefinitive = DifficultyRules::isPermanentDeath(selectedDifficulty, selectedDeathRule);
    bool targetIsDefinitive = DifficultyRules::isPermanentDeath(targetDifficulty, targetDeathRule);

    if (currentIsDefinitive != targetIsDefinitive)
    {
        Console::clear();
        MessageScreen::show(
            "ÉCHANGE IMPOSSIBLE",
            "exchange.forbidden.lethal_mismatch",
            {
                "Un personnage avec mort définitive est considéré comme une vraie existence.",
                "Un personnage sans mort définitive reste une simulation plus sûre.",
                "Pour éviter les abus, il faut deux personnages avec la même règle de mort."
            }
        );
        return;
    }

    if (!ExchangeTransferSystem::areTournamentTransferCompatible(mainPlayer, targetPlayer))
    {
        Console::clear();
        MessageScreen::show(
            "ÉCHANGE INTERDIT — RÈGLEMENT DE TOURNOI",
            "exchange.forbidden.tournament_mismatch",
            {
                "Le partage de ressources est strictement interdit entre un personnage hors-tournoi et un personnage inscrit au tournoi.",
                "Seuls deux personnages inscrits dans le même tournoi officiel (équipe coop inscrite) peuvent échanger entre eux."
            }
        );
        return;
    }

    bool open = true;

    while (open)
    {
        Console::clear();

        MenuScreen exchangeScreen("ÉCHANGE / DON", "exchange.action");
        exchangeScreen.addLine("Source principale : " + mainPlayer.getName());
        exchangeScreen.addLine("Cible : " + targetPlayer.getName() + " (" + targetAccount + ")");
        exchangeScreen.addBackOption();
        exchangeScreen.addOption(1, "Donner de l'argent", "Transfert direct depuis " + mainPlayer.getName() + ".", true, "exchange.give.gold");
        exchangeScreen.addOption(2, "Donner une arme", "Impossible avec l'arme équipée.", true, "exchange.give.weapon");
        exchangeScreen.addOption(3, "Donner une armure", "Impossible avec l'armure portée.", true, "exchange.give.armor");
        exchangeScreen.addOption(4, "Donner un consommable", "Transfert d'un objet consommable.", true, "exchange.give.consumable");
        exchangeScreen.addOption(5, "Donner un matériau", "Transfert avec quantité choisie.", true, "exchange.give.material");
        exchangeScreen.addOption(6, "Recevoir depuis le personnage cible", "Inverse la source et la cible pour cette action.", true, "exchange.receive");
        exchangeScreen.addFooterLine("L'estimation de valeur s'affiche après le choix pour garder l'écran lisible.");

        int choice = TerminalInterface::askMenuChoiceFromOptions(
            exchangeScreen,
            "Veuillez choisir une option affichée."
        );

        Player* giver = &mainPlayer;
        Player* receiver = &targetPlayer;

        if (choice == 0)
        {
            break;
        }

        if (choice == 6)
        {
            giver = &targetPlayer;
            receiver = &mainPlayer;

            Console::clear();
            MenuScreen receiveScreen("RECEVOIR", "exchange.receive.type");
            receiveScreen.addLine("Depuis : " + giver->getName());
            receiveScreen.addLine("Vers : " + receiver->getName());
            receiveScreen.addBackOption("Annuler");
            receiveScreen.addOption(1, "Argent", "Transférer une quantité d'or.", true, "exchange.receive.gold");
            receiveScreen.addOption(2, "Arme", "Choisir une arme non équipée.", true, "exchange.receive.weapon");
            receiveScreen.addOption(3, "Armure", "Choisir une armure non portée.", true, "exchange.receive.armor");
            receiveScreen.addOption(4, "Consommable", "Choisir un consommable.", true, "exchange.receive.consumable");
            receiveScreen.addOption(5, "Matériau", "Choisir un matériau et une quantité.", true, "exchange.receive.material");

            choice = TerminalInterface::askMenuChoiceFromOptions(
                receiveScreen,
                "Veuillez choisir une ressource affichée."
            );

            if (choice == 0)
            {
                continue;
            }
        }

        Console::clear();
        displayExchangeValueEstimation(*giver, *receiver);
        const Player giverBeforeTransfer = *giver;
        const Player receiverBeforeTransfer = *receiver;
        bool transferPerformed = false;

        if (choice == 1)
        {
            int amount = MessageScreen::askQuantity(
                "ARGENT À TRANSFÉRER",
                "exchange.gold.quantity",
                {
                    giver->getName() + " possède " + giver->getInventory().getWalletLine() + ".",
                    "Montant à transférer ?"
                },
                0,
                static_cast<int>(std::min<long long>(2147483647LL, giver->getInventory().getEconomyUnits())),
                "Montant invalide."
            );

            if (ExchangeTransferSystem::transferEconomyUnits(*giver, *receiver, amount))
            {
                transferPerformed = true;
                MessageScreen::show("ÉCHANGE EFFECTUÉ", "exchange.gold.success", {Money::formatEconomyUnits(amount) + " transféré."}, false);
            }
            else
            {
                MessageScreen::show("ÉCHANGE ANNULÉ", "exchange.gold.none", {"Aucun argent transféré."}, false);
            }
        }
        else if (choice == 2)
        {
            int index = askExchangeWeaponIndex(*giver);

            if (index >= 0)
            {
                Weapon weapon = giver->getInventory().getWeapon(index);
                const std::string key = Inventory::weaponItemKey(weapon);
                if (!InventoryProtection::confirmLockedItemUse(*giver, key, weapon.getName(), "transférer à " + receiver->getName(), "exchange.weapon.locked_confirm"))
                {
                    MessageScreen::show("ÉCHANGE ANNULÉ", "exchange.weapon.locked_cancel", {"L'arme verrouillée reste dans l'inventaire."}, false);
                    continue;
                }
                if (ExchangeTransferSystem::transferWeapon(*giver, *receiver, index))
                {
                    transferPerformed = true;
                    MessageScreen::show("ÉCHANGE EFFECTUÉ", "exchange.weapon.success", {"Arme transférée : " + weapon.getName() + "."}, false);
                }
                else
                {
                    MessageScreen::show("ÉCHANGE ANNULÉ", "exchange.weapon.transfer_failed", {"Le transfert réel de l'arme a échoué ; aucun duplicata n'a été créé."}, false);
                }
            }
            else
            {
                MessageScreen::show("ÉCHANGE ANNULÉ", "exchange.weapon.none", {"Aucune arme transférée."}, false);
            }
        }
        else if (choice == 3)
        {
            int index = askExchangeArmorIndex(*giver);

            if (index >= 0)
            {
                Armor armor = giver->getInventory().getArmor(index);
                const std::string key = Inventory::armorItemKey(armor);
                if (!InventoryProtection::confirmLockedItemUse(*giver, key, armor.getName(), "transférer à " + receiver->getName(), "exchange.armor.locked_confirm"))
                {
                    MessageScreen::show("ÉCHANGE ANNULÉ", "exchange.armor.locked_cancel", {"L'armure verrouillée reste dans l'inventaire."}, false);
                    continue;
                }
                if (ExchangeTransferSystem::transferArmor(*giver, *receiver, index))
                {
                    transferPerformed = true;
                    MessageScreen::show("ÉCHANGE EFFECTUÉ", "exchange.armor.success", {"Armure transférée : " + armor.getName() + "."}, false);
                }
                else
                {
                    MessageScreen::show("ÉCHANGE ANNULÉ", "exchange.armor.transfer_failed", {"Le transfert réel de l'armure a échoué ; aucun duplicata n'a été créé."}, false);
                }
            }
            else
            {
                MessageScreen::show("ÉCHANGE ANNULÉ", "exchange.armor.none", {"Aucune armure transférée."}, false);
            }
        }
        else if (choice == 4)
        {
            int index = askExchangeConsumableIndex(*giver);

            if (index >= 0)
            {
                Consumable consumable = giver->getInventory().getConsumable(index);
                const std::string key = Inventory::consumableItemKey(consumable);
                if (!InventoryProtection::confirmLockedItemUse(*giver, key, consumable.getName(), "transférer à " + receiver->getName(), "exchange.consumable.locked_confirm"))
                {
                    MessageScreen::show("ÉCHANGE ANNULÉ", "exchange.consumable.locked_cancel", {"Le consommable verrouillé reste dans l'inventaire."}, false);
                    continue;
                }
                if (ExchangeTransferSystem::transferConsumable(*giver, *receiver, index))
                {
                    transferPerformed = true;
                    MessageScreen::show("ÉCHANGE EFFECTUÉ", "exchange.consumable.success", {"Consommable transféré : " + consumable.getName() + "."}, false);
                }
                else
                {
                    MessageScreen::show("ÉCHANGE ANNULÉ", "exchange.consumable.transfer_failed", {"Le transfert réel du consommable a échoué ; aucun duplicata n'a été créé."}, false);
                }
            }
            else
            {
                MessageScreen::show("ÉCHANGE ANNULÉ", "exchange.consumable.none", {"Aucun consommable transféré."}, false);
            }
        }
        else if (choice == 5)
        {
            int index = askExchangeMaterialIndex(*giver);

            if (index >= 0)
            {
                Material material = giver->getInventory().getMaterial(index);
                if (!InventoryProtection::confirmLockedMaterialUse(*giver, material.getId(), material.getName(), "transférer à " + receiver->getName(), "exchange.material.locked_confirm"))
                {
                    MessageScreen::show("ÉCHANGE ANNULÉ", "exchange.material.locked_cancel", {"Le matériau verrouillé reste dans l'inventaire."}, false);
                    continue;
                }
                int amount = MessageScreen::askQuantity(
                    "QUANTITÉ À TRANSFÉRER",
                    "exchange.material.quantity",
                    {
                        "Matériau : " + material.getName(),
                        "Maximum transférable : x" + std::to_string(material.getQuantity())
                    },
                    1,
                    material.getQuantity(),
                    "Quantité invalide."
                );
                if (ExchangeTransferSystem::transferMaterial(*giver, *receiver, index, amount))
                {
                    transferPerformed = true;
                    MessageScreen::show("ÉCHANGE EFFECTUÉ", "exchange.material.success", {"Matériau transféré : " + material.getName() + " x" + std::to_string(amount) + "."}, false);
                }
                else
                {
                    MessageScreen::show("ÉCHANGE ANNULÉ", "exchange.material.transfer_failed", {"Le transfert réel du matériau a échoué ; aucun duplicata n'a été créé."}, false);
                }
            }
            else
            {
                MessageScreen::show("ÉCHANGE ANNULÉ", "exchange.material.none", {"Aucun matériau transféré."}, false);
            }
        }

        if (!transferPerformed)
        {
            continue;
        }

        if (!SaveManager::savePlayerExchangePair(
            mainPlayer,
            accountName,
            selectedDifficulty,
            selectedDeathRule,
            targetPlayer,
            targetAccount,
            targetDifficulty,
            targetDeathRule
        ))
        {
            *giver = giverBeforeTransfer;
            *receiver = receiverBeforeTransfer;
            MessageScreen::show(
                "ÉCHANGE ANNULÉ",
                "exchange.save_pair_failed",
                {
                    "La sauvegarde complète des deux personnages a échoué.",
                    "Les fichiers précédents ont été restaurés et le transfert a été annulé en mémoire."
                }
            );
            continue;
        }

        MessageScreen::show(
            "ÉCHANGE SAUVEGARDÉ",
            "exchange.saved",
            {"Le transfert est enregistré dans les deux registres."}
        );
    }

    Console::clear();
}

void Game::saveCurrentProgress(const std::string& reason) const
{
    if (ephemeralSandboxSession)
    {
        MessageScreen::show(
            "SAUVEGARDE IGNORÉE",
            "save.current_progress.ephemeral_skipped",
            {
                "Clone éphémère actif : " + reason + ".",
                "Rien n’est écrit dans les sauvegardes réelles."
            },
            false
        );
        return;
    }

    if (mainPlayer.getName().empty() || mainPlayer.getName() == "Inconnu")
    {
        return;
    }

    publishGuiHud(Console::isActiveCombatLocked());

    if (SaveManager::savePlayerSnapshot(mainPlayer, accountName, selectedDifficulty, selectedDeathRule))
    {
        MessageScreen::show(
            "SAUVEGARDE",
            "save.current_progress.ok",
            {
                "Sauvegarde préparée : " + reason + ".",
                "Chemin : " + SaveManager::getCharacterSavePath(accountName, mainPlayer.getName())
            },
            false
        );
    }
    else
    {
        MessageScreen::show(
            "SAUVEGARDE",
            "save.current_progress.failed",
            {"Sauvegarde impossible pour le moment."},
            false
        );
    }
}

void Game::publishGuiHud(bool inCombat) const
{
    UiBridge::publishHudFromPlayer(
        mainPlayer,
        accountName,
        getDifficultyName(),
        getDeathRuleName(),
        inCombat
    );
}

std::string Game::getDifficultyName() const
{
    switch (selectedDifficulty)
    {
        case DifficultyMode::Easy:
            return "Facile";

        case DifficultyMode::Hard:
            return "Difficile";

        case DifficultyMode::Nightmare:
            return "Cauchemar";

        case DifficultyMode::Lethal:
            return "Léthal";

        case DifficultyMode::Normal:
        default:
            return "Normal";
    }
}

std::string Game::getDeathRuleName() const
{
    return DeathRuleRules::displayName(
        DeathRuleRules::normalizeForDifficulty(selectedDifficulty, selectedDeathRule)
    );
}
