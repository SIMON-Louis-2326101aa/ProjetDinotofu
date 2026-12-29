// EN: Core PvE wave combat loops (MonsterPveMode::run and runExplorationWave), recruited-ally turns, team orders, and lethal rescue flows.
// FR: Boucles principales de combat PvE (MonsterPveMode::run et runExplorationWave), tours des recrues, ordres d'équipe et sauvetages létaux.
// EN: Encounter helpers, ally tactics/techniques, and aftermath/infirmary routines live in PveEncounterHelpers, PveRecruitedAllyTacticsSupport, and PveRecruitedAllyAftermathSupport.
// FR: Les helpers de rencontre, la tactique/techniques des recrues et les routines d'après-combat/infirmerie sont séparés dans leurs modules dédiés.

#include "combat/modes/pve/MonsterPveMode.hpp"
#include "combat/CombatResumeSystem.hpp"
#include "combat/modes/pve/PveEncounterHelpers.hpp"
#include "combat/modes/pve/PveRecruitedAllyTacticsSupport.hpp"
#include "combat/modes/pve/PveRecruitedAllyAftermathSupport.hpp"
#include "combat/death/PlayerDeathResolver.hpp"
#include "combat/ally/RecruitedAllyCombatRoster.hpp"
#include "combat/ally/RecruitedAllyAftermathSystem.hpp"
#include "combat/ally/RecruitedAllyInitiativeSystem.hpp"
#include "combat/ally/RecruitedAllyConditionSystem.hpp"
#include "story/HestiaCompanionSystem.hpp"
#include "progression/DndSystem.hpp"
#include "combat/ally/RecruitedAllyOrderSafetySystem.hpp"
#include "combat/ally/RecruitedAllyActionPlanner.hpp"
#include "combat/death/LethalTeamRescueSystem.hpp"
#include "combat/death/LethalSpiritResistanceSystem.hpp"
#include "progression/death/LegacyAndScarSystem.hpp"
#include "combat/modes/pve/PveWaveNarrativeSupport.hpp"
#include "world/LunarCycleSystem.hpp"

#include "combat/EnemyCombatQueue.hpp"
#include "combat/dialogue/EncounterDialogueSystem.hpp"
#include "combat/encounter/AdventurerGroupEncounter.hpp"
#include "combat/summon/SummonCombatSystem.hpp"
#include "combat/system/WaveCombatSystem.hpp"
#include "combat/system/CombatClassSystem.hpp"
#include "combat/system/ElementalAffinitySystem.hpp"
#include "combat/profile/MonsterBehaviorProfile.hpp"
#include "combat/flavor/MonsterFlavorCatalog.hpp"
#include "combat/rival/RivalEmergenceSystem.hpp"
#include "combat/reward/CombatReward.hpp"
#include "combat/reward/CombatRewardSystem.hpp"
#include "combat/loot/LootGenerator.hpp"
#include "combat/ally/DuoMasterySystem.hpp"
#include "combat/group/CombatGroupBuilder.hpp"
#include "combat/group/TeamLeadershipSystem.hpp"
#include "combat/group/TeamEmploymentSystem.hpp"
#include "combat/group/TeamEmploymentMissionSystem.hpp"
#include "combat/group/EmployerTeamRosterSystem.hpp"
#include "combat/group/EmployerTeamDisciplineSystem.hpp"
#include "combat/group/CombatLeaderRotationSystem.hpp"
#include "combat/group/CombatIndividualSwitchSystem.hpp"
#include "combat/group/CombatReserveSpilloverSystem.hpp"
#include "combat/group/EmployerTacticalOrderSystem.hpp"
#include "combat/group/CombatUnitKind.hpp"
#include "combat/group/InitiativeSystem.hpp"
#include "combat/group/TurnOrder.hpp"
#include "combat/role/CombatRoleActionSystem.hpp"
#include "combat/TurnManager.hpp"
#include "interface/menu/potions/CombatPotionUtils.hpp"
#include "interface/TerminalInterface.hpp"
#include "interface/CombatDisplay.hpp"
#include "interface/menu/common/MessageScreen.hpp"
#include "interface/menu/common/PagedMenu.hpp"
#include "interface/model/MenuScreen.hpp"
#include "economy/Money.hpp"

#include "combat/turn/wave/PlayerWaveCombatTurn.hpp"
#include "combat/turn/wave/MonsterWaveCombatTurn.hpp"

#include "progression/DifficultyRules.hpp"
#include "progression/death/DeathPenaltyResult.hpp"
#include "progression/death/DeathPenaltySystem.hpp"
#include "progression/blessing/BlessingSystem.hpp"
#include "progression/bestiary/BestiaryRuntimeProgress.hpp"
#include "core/Console.hpp"
#include "character/SpecialCharacterDialogueCatalog.hpp"
#include "character/relationship/SpecialCharacterGroupDialogueCatalog.hpp"

#include <iostream>
#include <string>
#include <vector>
#include <algorithm>
#include <cstddef>
#include <numeric>
#include <cctype>
#include <map>
#include <set>
#include <sstream>

namespace PveModeSupport
{
    bool employerTeamMissionIsActive(const Player& player)
    {
        return TeamEmploymentSystem::hasActiveContract(player)
            && TeamEmploymentMissionSystem::hasOpenEmployerMission(player);
    }
}

namespace
{
    using namespace PveModeSupport;


    void clearOneTurnTeamOrders(RecruitedAllyOrderState& orders)
    {
        orders.groupHealOneTurn = false;
        orders.groupGuardOneTurn = false;
        orders.groupTechniqueOneTurn = false;
        orders.groupCombinedTechniqueOneTurn = false;
        orders.groupSpreadTargetsOneTurn = false;
        for (auto& entry : orders.uniqueOrders)
        {
            entry.second.healOneTurn = false;
            entry.second.guardOneTurn = false;
            entry.second.forceTechniqueOneTurn = false;
        }
    }

    void advanceRecruitedAllyRecoveryAfterEnemyResponse(RecruitedAllyOrderState& orders)
    {
        if (!DuoMasterySystem::combinedTechniqueReady(orders.combinedTechniqueRecoveryEnemyPhases))
        {
            orders.combinedTechniqueRecoveryEnemyPhases = DuoMasterySystem::advanceCombinedTechniqueRecovery(
                orders.combinedTechniqueRecoveryEnemyPhases);
        }
    }

    void openUniqueAllyOrderMenu(
        Player& player,
        EnemyCombatQueue& wave,
        std::vector<RecruitedAllyCombatSupport>& activeAllies,
        std::vector<RecruitedAllyCombatSupport>& reserveAllies,
        RecruitedAllyOrderState& orders
    )
    {
        if (activeAllies.empty())
        {
            MessageScreen::show("CONSIGNE CIBLÉE", "combat.team_orders.unique.empty", {"Aucune recrue active à commander."}, false);
            return;
        }

        MenuScreen allyScreen("CONSIGNE CIBLÉE", "combat.team_orders.unique.select");
        allyScreen.addLine("Choisis une recrue précise. Donner une consigne ne consomme pas le tour du joueur.");
        allyScreen.addLine("Une recrue faible rang lit mal le combat seule, mais un ordre clair augmente ses chances d'agir correctement.");
        allyScreen.addLine("Switch existe seulement ici, jamais dans les consignes de groupe, et se déclenche au tour de la recrue concernée.");
        allyScreen.addBackOption("Retour", "combat.team_orders.unique.back");
        for (std::size_t i = 0; i < activeAllies.size(); ++i)
        {
            const RecruitedAllyCombatSupport& ally = activeAllies[i];
            allyScreen.addOption(
                static_cast<int>(i + 1),
                ally.name,
                ally.job + " | rang " + recruitedAllyRankName(ally.currentRankIndex) + " | niv. " + std::to_string(ally.estimatedLevel),
                true,
                "combat.team_orders.unique.ally"
            );
        }
        const int allyChoice = TerminalInterface::askMenuChoiceFromOptions(allyScreen, "Choisis une recrue.");
        Console::clear();
        if (allyChoice <= 0 || allyChoice > static_cast<int>(activeAllies.size()))
        {
            return;
        }

        RecruitedAllyCombatSupport& ally = activeAllies[static_cast<std::size_t>(allyChoice - 1)];
        RecruitedAllyUniqueOrder& unique = orders.uniqueOrders[ally.name];
        MenuScreen orderScreen("CONSIGNE CIBLÉE — " + ally.name, "combat.team_orders.unique.action");
        orderScreen.addLine("Consignes de soin/protection : actives 1 tour, à redire chaque fois.");
        orderScreen.addLine("Maturité : " + recruitedAllyMaturityName(ally) + " | les ordres aident surtout les recrues peu expérimentées.");
        orderScreen.addLine("Priorité de cible : reste active jusqu'à la mort/disparition de la cible.");
        orderScreen.addBackOption("Retour", "combat.team_orders.unique.action.back");
        orderScreen.addOption(1, "Demander du soin", "La recrue tente de soigner/couvrir le chef à son prochain tour. Consigne 1 tour.", true, "combat.team_orders.unique.heal");
        orderScreen.addOption(2, "Prioriser une cible", "La recrue visera cette cible jusqu'à sa mort/disparition.", wave.hasActiveEnemies(), "combat.team_orders.unique.focus");
        orderScreen.addOption(3, "Switch", "Échange cette recrue avec une recrue en réserve. Déclenché au tour de la recrue.", !reserveAllies.empty(), "combat.team_orders.unique.switch");
        orderScreen.addOption(4, "Protéger le chef", "Posture prudente pendant 1 tour : un peu moins de dégâts, un peu plus de couverture.", true, "combat.team_orders.unique.guard");
        orderScreen.addOption(5, "Forcer une technique", "Si sa technique est prête, la recrue l'utilisera à son prochain tour. Consigne 1 tour.", ally.activeSkillCooldown <= 0, "combat.team_orders.unique.technique");
        orderScreen.addOption(6, "Annuler la consigne ciblée", "Retire soin/protection/switch/priorité/technique pour cette recrue.", true, "combat.team_orders.unique.clear");
        const int orderChoice = TerminalInterface::askMenuChoiceFromOptions(orderScreen, "Choisis la consigne ciblée.");
        Console::clear();

        if (orderChoice == 1)
        {
            unique.healOneTurn = true;
            recordPlayerOrderUse(player, "soin_cible", "Ordre ciblé de soin/couverture");
            MessageScreen::show("CONSIGNE DONNÉE", "combat.team_orders.unique.heal.done", {ally.name + " tentera de soigner/couvrir au prochain tour.", "Cette consigne expire après le tour allié."}, false);
        }
        else if (orderChoice == 2)
        {
            const std::string targetName = selectActiveEnemyNameForOrder(wave, "PRIORITÉ UNIQUE", "combat.team_orders.unique.focus.target");
            if (!targetName.empty())
            {
                unique.hasPriorityTarget = true;
                unique.priorityTargetName = targetName;
                recordPlayerOrderUse(player, "priorite_cible", "Ordre ciblé de priorité ennemie");
                MessageScreen::show("PRIORITÉ ENREGISTRÉE", "combat.team_orders.unique.focus.done", {ally.name + " priorisera " + targetName + " jusqu'à sa mort/disparition."}, false);
            }
        }
        else if (orderChoice == 3)
        {
            MenuScreen reserveScreen("SWITCH — RÉSERVE", "combat.team_orders.unique.switch.reserve");
            reserveScreen.addLine("Le switch consommera le tour de " + ally.name + ", pas le tour du joueur.");
            reserveScreen.addBackOption("Retour", "combat.team_orders.unique.switch.back");
            for (std::size_t i = 0; i < reserveAllies.size(); ++i)
            {
                const RecruitedAllyCombatSupport& reserve = reserveAllies[i];
                reserveScreen.addOption(
                    static_cast<int>(i + 1),
                    reserve.name,
                    reserve.job + " | rang " + recruitedAllyRankName(reserve.currentRankIndex) + " | niv. " + std::to_string(reserve.estimatedLevel),
                    true,
                    "combat.team_orders.unique.switch.target"
                );
            }
            const int reserveChoice = TerminalInterface::askMenuChoiceFromOptions(reserveScreen, "Choisis la recrue en réserve.");
            Console::clear();
            if (reserveChoice > 0 && reserveChoice <= static_cast<int>(reserveAllies.size()))
            {
                unique.switchRequested = true;
                unique.switchInName = reserveAllies[static_cast<std::size_t>(reserveChoice - 1)].name;
                recordPlayerOrderUse(player, "switch", "Ordre ciblé de rotation d'une recrue");
                MessageScreen::show("SWITCH PLANIFIÉ", "combat.team_orders.unique.switch.done", {ally.name + " switchera avec " + unique.switchInName + " pendant son propre tour."}, false);
            }
        }
        else if (orderChoice == 4)
        {
            unique.guardOneTurn = true;
            recordPlayerOrderUse(player, "protection_cible", "Ordre ciblé de protection du chef");
            MessageScreen::show("CONSIGNE DONNÉE", "combat.team_orders.unique.guard.done", {ally.name + " jouera plus prudemment pendant 1 tour."}, false);
        }
        else if (orderChoice == 5)
        {
            unique.forceTechniqueOneTurn = true;
            recordPlayerOrderUse(player, "technique_cible", "Ordre ciblé de technique");
            MessageScreen::show("TECHNIQUE DEMANDÉE", "combat.team_orders.unique.technique.done", {ally.name + " utilisera sa technique active au prochain tour si la situation le permet.", "Maturité " + recruitedAllyMaturityName(ally) + " : l'ordre aide, mais ne transforme pas une recrue en vétéran.", "Cette consigne expire après le tour allié."}, false);
        }
        else if (orderChoice == 6)
        {
            orders.uniqueOrders.erase(ally.name);
            MessageScreen::show("CONSIGNE ANNULÉE", "combat.team_orders.unique.clear.done", {"Les consignes ciblées de " + ally.name + " sont retirées."}, false);
        }
    }

    void openGroupAllyOrderMenu(Player& player, EnemyCombatQueue& wave, RecruitedAllyOrderState& orders)
    {
        MenuScreen screen("CONSIGNE DE GROUPE", "combat.team_orders.group");
        screen.addLine("Consignes de soin/protection : actives 1 tour, à redire chaque fois.");
        screen.addLine("Les recrues faibles réagissent mieux avec une consigne directe qu'avec une consigne de groupe trop vague.");
        screen.addLine("Priorité de cible : reste active jusqu'à la mort/disparition de la cible.");
        screen.addLine("Switch indisponible ici : le switch est uniquement une consigne ciblée.");
        screen.addBackOption("Retour", "combat.team_orders.group.back");
        screen.addOption(1, "Demander un soin de groupe", "Un soutien capable déploiera un vrai soin de zone. La réserve n'en reçoit qu'un écho de 5 à 15 % selon la portée.", true, "combat.team_orders.group.heal");
        screen.addOption(2, "Prioriser une cible", "Toute l'équipe active visera cette cible jusqu'à sa mort/disparition.", wave.hasActiveEnemies(), "combat.team_orders.group.focus");
        screen.addOption(3, "Tenir la ligne", "Consigne prudente 1 tour : moins d'agression, plus de couverture.", true, "combat.team_orders.group.guard");
        screen.addOption(4, "Percée coordonnée", "Les recrues dont la technique est prête tenteront chacune leur technique ce tour. Consigne 1 tour.", true, "combat.team_orders.group.technique");
        const bool combinedTechniqueRecovered = DuoMasterySystem::combinedTechniqueReady(orders.combinedTechniqueRecoveryEnemyPhases);
        screen.addOption(5, "Technique combinée",
            combinedTechniqueRecovered
                ? "Les deux recrues actives dépensent leurs deux tours dans une seule technique de duo si leurs techniques sont prêtes."
                : "Le duo doit encore laisser passer " + std::to_string(orders.combinedTechniqueRecoveryEnemyPhases) + " riposte(s) ennemie(s) avant une nouvelle technique combinée.",
            combinedTechniqueRecovered, "combat.team_orders.group.combo");
        screen.addOption(6, "Répartir les cibles", "L'équipe évite de tous taper la même cible ce tour, utile contre plusieurs ennemis.", wave.getActiveEnemyCount() >= 2, "combat.team_orders.group.spread");
        screen.addOption(7, "Annuler la priorité de groupe", "Retire la cible prioritaire globale.", orders.groupPriorityTarget, "combat.team_orders.group.clear_focus");
        const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis la consigne de groupe.");
        Console::clear();
        if (choice == 1)
        {
            orders.groupHealOneTurn = true;
            recordPlayerOrderUse(player, "soin_groupe", "Ordre de groupe : soin");
            MessageScreen::show("CONSIGNE DE GROUPE", "combat.team_orders.group.heal.done", {"Un soutien disponible tentera un vrai soin de groupe ce tour.", "La ligne reçoit l'effet principal ; la réserve ne peut recevoir que 5 à 15 % selon la portée.", "Cette consigne expire après le tour allié."}, false);
        }
        else if (choice == 2)
        {
            const std::string targetName = selectActiveEnemyNameForOrder(wave, "PRIORITÉ DE GROUPE", "combat.team_orders.group.focus.target");
            if (!targetName.empty())
            {
                orders.groupPriorityTarget = true;
                orders.groupPriorityTargetName = targetName;
                recordPlayerOrderUse(player, "priorite_groupe", "Ordre de groupe : priorité ennemie");
                MessageScreen::show("PRIORITÉ DE GROUPE", "combat.team_orders.group.focus.done", {"Toute l'équipe priorisera " + targetName + " jusqu'à sa mort/disparition."}, false);
            }
        }
        else if (choice == 3)
        {
            orders.groupGuardOneTurn = true;
            MessageScreen::show("CONSIGNE DE GROUPE", "combat.team_orders.group.guard.done", {"L'équipe tiendra la ligne pendant 1 tour."}, false);
        }
        else if (choice == 4)
        {
            orders.groupTechniqueOneTurn = true;
            MessageScreen::show("PERCÉE COORDONNÉE", "combat.team_orders.group.technique.done", {"Les recrues dont la technique est prête tenteront une action active ce tour.", "Cette consigne expire après le tour allié."}, false);
        }
        else if (choice == 5)
        {
            if (DuoMasterySystem::combinedTechniqueReady(orders.combinedTechniqueRecoveryEnemyPhases))
            {
                orders.groupCombinedTechniqueOneTurn = true;
                recordPlayerOrderUse(player, "technique_duo", "Ordre de groupe : technique combinée");
                MessageScreen::show("TECHNIQUE COMBINÉE", "combat.team_orders.group.combo.done", {"Les deux recrues actives tenteront une vraie technique de duo.", "Le duo consomme leurs deux tours alliés et demande leurs deux techniques prêtes.", "Après une tentative réelle, une fenêtre de récupération empêche de chaîner A -> B -> A -> B avant de laisser le combat respirer."}, false);
            }
        }
        else if (choice == 6)
        {
            orders.groupSpreadTargetsOneTurn = true;
            recordPlayerOrderUse(player, "repartition_cibles", "Ordre de groupe : répartir les cibles");
            MessageScreen::show("CIBLES RÉPARTIES", "combat.team_orders.group.spread.done", {"L'équipe répartira ses cibles pendant 1 tour au lieu de tunnel automatiquement.", "Cette consigne est utile contre plusieurs ennemis, moins contre un boss seul."}, false);
        }
        else if (choice == 7)
        {
            orders.groupPriorityTarget = false;
            orders.groupPriorityTargetName.clear();
            MessageScreen::show("PRIORITÉ ANNULÉE", "combat.team_orders.group.clear_focus.done", {"La priorité de groupe est retirée."}, false);
        }
    }



    bool openTeamOrdersMenu(
        Player& player,
        EnemyCombatQueue& wave,
        std::vector<RecruitedAllyCombatSupport>& activeAllies,
        std::vector<RecruitedAllyCombatSupport>& reserveAllies,
        RecruitedAllyOrderState& orders,
        Random& random,
        bool& leaderRotationLockedForTurn
    )
    {
        const TeamLeadershipContext leadership = TeamLeadershipSystem::contextFor(player);
        if (!leadership.canIssueTacticalOrders)
        {
            std::vector<std::string> blockedLines;
            blockedLines.push_back("Tu es membre de cette équipe, pas son chef actuel.");
            blockedLines.push_back("Chef reconnu : " + TeamLeadershipSystem::leaderDisplayName(player) + ".");
            if (!leadership.organizationName.empty())
            {
                blockedLines.push_back("Organisation : " + leadership.organizationName + ".");
            }
            blockedLines.push_back("Les consignes tactiques globales dépendent du chef. Ton propre tour reste sous ton contrôle.");
            MessageScreen::show("CONSIGNES DU CHEF", "combat.team_orders.external_leader", blockedLines, false);
            return false;
        }

        if (activeAllies.empty())
        {
            MessageScreen::show("CONSIGNES D'ÉQUIPE", "combat.team_orders.empty", {"Aucune recrue équipée ne peut recevoir de consigne."}, false);
            return false;
        }

        MenuScreen screen("CONSIGNES D'ÉQUIPE", "combat.team_orders");
        screen.addLine("Donner ou modifier une consigne ne consomme pas le tour du joueur.");
        screen.addLine("Rotation du chef : échange 1 ou 2 membres avec la réserve sans consommer ton action de combat.");
        screen.addLine("Autorité tactique actuelle : " + std::to_string(playerOrderAuthorityPercent(player)) + "% — elle progresse avec l'usage réel des ordres, sans donner de bonus de statistiques.");
        screen.addLine("Une recrue faible rang lit moins bien le combat, utilise moins de techniques et suit mieux une consigne claire qu'un instinct flou.");
        screen.addLine("Consigne ciblée : vise une recrue précise. Switch disponible uniquement ici.");
        screen.addLine("Consigne de groupe : consigne globale. Soin/protection/technique/répartition = 1 tour ; priorité cible = jusqu'à mort/disparition.");
        if (orders.groupPriorityTarget)
        {
            screen.addLine("Priorité de groupe actuelle : " + orders.groupPriorityTargetName + ".");
        }
        screen.addBackOption("Retour", "combat.team_orders.back");
        screen.addOption(1, "Consigne ciblée", "Demander du soin, prioriser une cible, protéger le chef ou switch une recrue précise.", true, "combat.team_orders.unique");
        screen.addOption(2, "Consigne de groupe", "Soin global, cible prioritaire, tenir la ligne, percée coordonnée ou cibles réparties. Pas de switch ici.", true, "combat.team_orders.group");
        screen.addOption(3, "Voir l'état des consignes", "Récapitulatif des priorités et consignes 1 tour.", true, "combat.team_orders.status");
        screen.addOption(4, "Rotation du chef", "Échanger 1 ou 2 membres actifs avec la réserve sans consommer ton tour de combat.", !reserveAllies.empty() && !activeAllies.empty() && !leaderRotationLockedForTurn, "combat.team_orders.leader_rotation");
        const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis un type de consigne.");
        Console::clear();
        if (choice == 1)
        {
            openUniqueAllyOrderMenu(player, wave, activeAllies, reserveAllies, orders);
        }
        else if (choice == 2)
        {
            openGroupAllyOrderMenu(player, wave, orders);
        }
        else if (choice == 3)
        {
            std::vector<std::string> lines;
            lines.push_back("Actifs : " + std::to_string(activeAllies.size()) + " | réserve : " + std::to_string(reserveAllies.size()) + ".");
            lines.push_back("Soin groupe 1 tour : " + std::string(orders.groupHealOneTurn ? "oui" : "non") + ".");
            lines.push_back("Tenir ligne 1 tour : " + std::string(orders.groupGuardOneTurn ? "oui" : "non") + ".");
            lines.push_back("Percée coordonnée 1 tour : " + std::string(orders.groupTechniqueOneTurn ? "oui" : "non") + ".");
            lines.push_back("Technique combinée 1 tour : " + std::string(orders.groupCombinedTechniqueOneTurn ? "oui" : "non") + ".");
            lines.push_back("Récupération technique combinée : "
                + (!DuoMasterySystem::combinedTechniqueReady(orders.combinedTechniqueRecoveryEnemyPhases)
                    ? std::to_string(orders.combinedTechniqueRecoveryEnemyPhases) + " riposte(s) ennemie(s) restante(s)"
                    : std::string("prête")) + ".");
            lines.push_back("Répartition cibles 1 tour : " + std::string(orders.groupSpreadTargetsOneTurn ? "oui" : "non") + ".");
            lines.push_back("Priorité groupe : " + std::string(orders.groupPriorityTarget ? orders.groupPriorityTargetName : "aucune") + ".");
            for (const auto& entry : orders.uniqueOrders)
            {
                const RecruitedAllyUniqueOrder& order = entry.second;
                lines.push_back("- " + entry.first + " : soin=" + std::string(order.healOneTurn ? "oui" : "non")
                    + " | protection=" + std::string(order.guardOneTurn ? "oui" : "non")
                    + " | technique=" + std::string(order.forceTechniqueOneTurn ? "oui" : "non")
                    + " | priorité=" + std::string(order.hasPriorityTarget ? order.priorityTargetName : "aucune")
                    + " | switch=" + std::string(order.switchRequested ? order.switchInName : "non") + ".");
            }
            MessageScreen::show("ÉTAT DES CONSIGNES", "combat.team_orders.status", lines, false);
        }
        else if (choice == 4)
        {
            return openLeaderRotationMenu(player, activeAllies, reserveAllies, random, leaderRotationLockedForTurn);
        }
        return false;
    }

    void displayRecruitedAllyCombatStart(const Player& player, const std::vector<RecruitedAllyCombatSupport>& allies)
    {
        if (allies.empty())
        {
            return;
        }
        const bool employerTeam = usesEmployerTeam(allies);
        std::vector<std::string> lines;
        lines.push_back(employerTeam
            ? "L'escouade employeuse entre dans le combat : 3 places principales partagées, dont une occupée par le joueur."
            : "Les recrues équipées entrent maintenant dans le vrai combat PvE, en soutien simple joueur + 2 alliés max.");
        lines.push_back(employerTeam
            ? "Le chef opérationnel agit toujours en premier. Les autres collègues suivent ensuite la formation de l'équipe."
            : "Une recrue bas rang observe moins de choses, utilise moins de techniques et progresse surtout avec des ordres clairs.");
        const TeamLeadershipContext leadership = TeamLeadershipSystem::contextFor(player);
        lines.push_back("Chef actuel : " + TeamLeadershipSystem::leaderDisplayName(player) + ".");
        lines.push_back(leadership.playerIsLeader
            ? "Placement : le joueur dirige, puis chaîne manuelle si elle existe, sinon fallback rang/niveau."
            : "Placement : tu es membre du groupe ; l'ordre général dépend du chef externe et non de tes menus personnels.");
        for (const RecruitedAllyCombatSupport& ally : allies)
        {
            lines.push_back("- " + std::string(ally.teamLeader ? "[CHEF] " : "") + ally.name + " | " + ally.job + " | rang " + recruitedAllyRankName(ally.currentRankIndex) + " | niv. " + std::to_string(ally.estimatedLevel) + " | " + recruitedAllyHealthLine(ally)
                + (employerTeam ? " | salarié par l'organisation." : " | part combat " + std::to_string(ally.normalizedShare) + "%."));
            lines.push_back("  Présence : " + recruitedAllyReadinessLine(ally, player) + ".");
        }
        MessageScreen::show(
            employerTeam ? "ESCOUADE EMPLOYEUSE" : "RECRUES ÉQUIPÉES",
            employerTeam ? "combat.pve.employer_team.start" : "combat.pve.recruited_allies.start",
            lines,
            false
        );
    }

    bool executeRecruitedAllyCombinedTechnique(
        Player& player,
        EnemyCombatQueue& wave,
        Random& random,
        std::vector<RecruitedAllyCombatSupport>& allies,
        RecruitedAllyOrderState& orders,
        std::vector<std::string>& lines
    )
    {
        if (!orders.groupCombinedTechniqueOneTurn || allies.size() < 2 || !wave.hasActiveEnemies())
        {
            return false;
        }
        if (!DuoMasterySystem::combinedTechniqueReady(orders.combinedTechniqueRecoveryEnemyPhases))
        {
            lines.push_back("Technique combinée différée : le duo doit encore laisser passer "
                + std::to_string(orders.combinedTechniqueRecoveryEnemyPhases) + " riposte(s) ennemie(s).");
            return false;
        }

        RecruitedAllyCombatSupport& first = allies[0];
        RecruitedAllyCombatSupport& second = allies[1];
        if (first.enteredFromReserveThisPhase || second.enteredFromReserveThisPhase)
        {
            lines.push_back("Technique combinée différée : une recrue vient d'entrer depuis la réserve et doit d'abord attendre sa vraie fenêtre d'initiative.");
            return false;
        }
        if (first.currentHp <= 0 || second.currentHp <= 0)
        {
            lines.push_back("Technique combinée annulée : les deux recrues doivent être encore debout.");
            return false;
        }
        if (first.activeSkillCooldown > 0 || second.activeSkillCooldown > 0)
        {
            lines.push_back("Technique combinée impossible : les deux techniques personnelles doivent être prêtes.");
            return false;
        }

        ++first.turnsTaken;
        ++second.turnsTaken;

        const std::string pairKey = DuoMasterySystem::pairKey(first.name, second.name);
        const int duoExperience = DuoMasterySystem::experience(player, pairKey);
        const int duoMastery = DuoMasterySystem::masteryTier(duoExperience);
        const DuoBondProfile bondBefore = DuoMasterySystem::bondProfile(player, first.name, second.name);
        const int maturity = recruitedAllyMaturityTier(first) + recruitedAllyMaturityTier(second);
        const int coordinationChance = DuoMasterySystem::coordinationChance(
            maturity,
            first.currentRankIndex + second.currentRankIndex,
            duoExperience,
            bondBefore.relationshipScore,
            player.hasPassiveSkill("church_oath_bonds")
        );
        const int coordinationRoll = random.between(1, 100);
        const bool fullCoordination = coordinationRoll <= coordinationChance;
        const bool partialCoordination = !fullCoordination
            && coordinationRoll <= std::min(100, coordinationChance + 14 + duoMastery * 3 + bondBefore.bondTier * 2);

        if (!fullCoordination && !partialCoordination)
        {
            first.activeSkillCooldown = 1;
            second.activeSkillCooldown = 1;
            orders.combinedTechniqueRecoveryEnemyPhases = std::max(
                orders.combinedTechniqueRecoveryEnemyPhases,
                DuoMasterySystem::combinedTechniqueRecoveryAfterAttempt());
            player.recordCanonicalEvent(
                "techniques_combinees_ratees",
                pairKey,
                first.name + " + " + second.name + " : coordination rompue",
                1
            );
            lines.push_back("TECHNIQUE COMBINÉE ROMPUE : " + first.name + " et " + second.name + " engagent bien leurs deux tours, mais leurs rythmes se croisent trop tôt.");
            lines.push_back("- Maîtrise : " + DuoMasterySystem::masteryLabel(duoMastery)
                + " | lien : " + DuoMasterySystem::bondLabel(bondBefore.bondTier)
                + " | coordination " + std::to_string(coordinationChance) + "%.");
            lines.push_back("- Une paire novice peut réellement hésiter ou rater son timing. Les échecs vécus apprennent un peu, mais ne se farment pas comme une victoire.");
            return true;
        }

        DuoTechniquePlan duoPlan = DuoMasterySystem::techniqueForJobs(first.job, second.job);
        std::string techniqueName = duoPlan.name;
        if (duoMastery >= 3)
        {
            techniqueName = "Signature commune — " + techniqueName;
        }
        int powerPercent = duoPlan.powerPercent + duoMastery * 4;
        int vulnerability = duoPlan.vulnerabilityPercent;
        int weakening = duoPlan.weakening;
        int healPercent = duoPlan.playerHealPercent;
        int guardPercent = duoPlan.playerGuardPercent;

        if (partialCoordination)
        {
            powerPercent = std::max(45, powerPercent * 55 / 100);
            vulnerability = 0;
            weakening = 0;
            healPercent /= 2;
            guardPercent /= 2;
        }

        Monster& target = wave.getActiveEnemy(0);
        const std::string targetName = target.getName();
        int baseDamage = std::max(6,
            first.estimatedLevel / 2 + second.estimatedLevel / 2
            + first.weaponQuality + second.weaponQuality
            + first.currentRankIndex * 3 + second.currentRankIndex * 3
            + maturity * 2 + random.between(4, 11));
        if (player.hasPassiveSkill("church_oath_bonds"))
        {
            baseDamage += 2;
        }
        const int damage = std::max(3, baseDamage * powerPercent / 100);
        target.takeDamage(damage);
        if (!target.isDead() && vulnerability > 0) target.applyVulnerability(2, vulnerability);
        if (!target.isDead() && weakening > 0) target.applyWeakening(2, weakening);
        const int duoHeal = healPercent > 0
            ? std::max(1, player.getMaxHp() * healPercent / 100)
            : 0;
        if (duoHeal > 0) player.heal(duoHeal);
        if (guardPercent > 0) player.applyGuardBoost(2, guardPercent);
        const bool killed = target.isDead();
        wave.removeDeadAndReplace();

        first.damageDealt += damage / 2;
        second.damageDealt += damage - damage / 2;
        if (killed)
        {
            ++first.finishBlows;
            ++second.finishBlows;
        }
        const int masteryCooldownReduction = duoMastery >= 2 ? 1 : 0;
        const int partialPenalty = partialCoordination ? 1 : 0;
        first.activeSkillCooldown = std::max(2, 4 + partialPenalty - recruitedAllyMaturityTier(first) / 2 - masteryCooldownReduction);
        second.activeSkillCooldown = std::max(2, 4 + partialPenalty - recruitedAllyMaturityTier(second) / 2 - masteryCooldownReduction);
        orders.combinedTechniqueRecoveryEnemyPhases = std::max(
                orders.combinedTechniqueRecoveryEnemyPhases,
                DuoMasterySystem::combinedTechniqueRecoveryAfterAttempt());

        const std::string category = partialCoordination ? "techniques_combinees_partielles" : "techniques_combinees_alliees";
        player.recordCanonicalEvent(
            category,
            pairKey + ":" + duoPlan.name,
            first.name + " + " + second.name + " : " + duoPlan.name + (partialCoordination ? " (exécution partielle)" : ""),
            1
        );
        DuoMasterySystem::recordCoordinatedOrderDay(player, first.name, second.name, "combat_pve");
        player.recordHistoricalEvent(
            partialCoordination ? "ally_combo_partial" : "ally_combo",
            "duo:" + pairKey,
            first.name + " et " + second.name + (partialCoordination ? " rattrapent partiellement " : " exécutent ") + duoPlan.name + " sur " + targetName + "."
        );

        const int newExperience = DuoMasterySystem::experience(player, pairKey);
        const int newMastery = DuoMasterySystem::masteryTier(newExperience);
        if (newMastery > duoMastery)
        {
            player.recordHistoricalEvent(
                "ally_combo_mastery",
                "duo:" + pairKey,
                first.name + " et " + second.name + " atteignent le palier "
                    + DuoMasterySystem::masteryLabel(newMastery) + "."
            );
        }
        const DuoBondProfile bondAfter = DuoMasterySystem::bondProfile(player, first.name, second.name);

        lines.push_back(std::string(partialCoordination ? "TECHNIQUE COMBINÉE RATTRAPÉE — " : "TECHNIQUE COMBINÉE — ")
            + techniqueName + " : " + first.name + " et " + second.name + " consomment leurs deux tours alliés.");
        lines.push_back("- Maîtrise : " + DuoMasterySystem::masteryLabel(newMastery)
            + " | expérience commune " + std::to_string(newExperience)
            + " | lien " + DuoMasterySystem::bondLabel(bondAfter.bondTier)
            + " (" + std::to_string(bondAfter.bondScore) + "/100)." );
        if (partialCoordination)
        {
            lines.push_back("- Exécution partielle : la paire sauve son mouvement, mais perd les effets tactiques principaux et une partie de la puissance.");
        }
        lines.push_back("- Cible : " + targetName + " | dégâts : " + std::to_string(damage) + (killed ? " | cible vaincue." : "."));
        if (vulnerability > 0 && !killed) lines.push_back("- Effet duo : vulnérabilité " + std::to_string(vulnerability) + "% pendant 2 tours.");
        if (weakening > 0 && !killed) lines.push_back("- Effet duo : affaiblissement " + std::to_string(weakening) + " pendant 2 tours.");
        if (duoHeal > 0) lines.push_back("- Effet duo : soin du chef +" + std::to_string(duoHeal) + " PV.");
        if (guardPercent > 0) lines.push_back("- Effet duo : garde du chef +" + std::to_string(guardPercent) + "% pendant 2 tours.");
        lines.push_back("- Récupération : " + first.name + " CD " + std::to_string(first.activeSkillCooldown) + " | " + second.name + " CD " + std::to_string(second.activeSkillCooldown) + ".");
        return true;
    }

    enum class AllyTurnPhase
    {
        All,
        LeaderOnly,
        NonLeaderOnly
    };

    int healthiestReserveIndex(const std::vector<RecruitedAllyCombatSupport>& reserveAllies)
    {
        if (reserveAllies.empty()) return -1;
        int best = 0;
        for (int i = 1; i < static_cast<int>(reserveAllies.size()); ++i)
        {
            if (recruitedAllyHpPercent(reserveAllies[static_cast<std::size_t>(i)])
                > recruitedAllyHpPercent(reserveAllies[static_cast<std::size_t>(best)]))
            {
                best = i;
            }
        }
        return best;
    }

    int allyFearPercentForSwitch(const RecruitedAllyCombatSupport& ally, int enemyCount)
    {
        const std::string profile = lowerCopy(ally.trait + " " + ally.job + " " + ally.motivation);
        int fear = std::max(0, 55 - recruitedAllyHpPercent(ally));
        fear += std::max(0, enemyCount - 1) * 7;
        if (profile.find("peure") != std::string::npos || profile.find("prudent") != std::string::npos) fear += 14;
        if (profile.find("berser") != std::string::npos || profile.find("fanati") != std::string::npos) fear -= 14;
        return std::clamp(fear, 0, 100);
    }

    bool tryIndividualAllySwitch(
        Player& player,
        EnemyCombatQueue& wave,
        RecruitedAllyCombatSupport& ally,
        std::vector<RecruitedAllyCombatSupport>& allActiveAllies,
        std::vector<RecruitedAllyCombatSupport>& reserveAllies,
        Random& random,
        std::vector<std::string>& lines)
    {
        if (reserveAllies.empty() || ally.currentHp <= 0 || ally.teamLeader) return false;

        const bool employerTeam = ally.teamOrigin == AllyTeamOrigin::EmployerTeam;
        const bool personalLeaderPresent = !employerTeam && !player.isDead();
        auto employerLeaderIt = std::find_if(allActiveAllies.begin(), allActiveAllies.end(), [](const auto& candidate) {
            return candidate.teamLeader && candidate.currentHp > 0;
        });
        const bool employerLeaderPresent = employerTeam && employerLeaderIt != allActiveAllies.end();
        const bool leaderPresent = personalLeaderPresent || employerLeaderPresent;

        const int hp = recruitedAllyHpPercent(ally);
        CombatIndividualSwitchContext context;
        context.reserveAvailable = true;
        context.leaderPresent = leaderPresent;
        context.memberIsLeader = false;
        context.hpPercent = hp;
        context.fearPercent = allyFearPercentForSwitch(ally, wave.getActiveEnemyCount());
        context.dangerPercent = std::clamp(35 + wave.getActiveEnemyCount() * 12 + std::max(0, 45 - hp), 0, 100);
        context.intelligence = std::clamp(35 + ally.estimatedLevel / 2 + ally.currentRankIndex * 7, 10, 95);
        context.discipline = std::clamp(35 + RecruitedAllyCombatRoster::maturityTier(ally) * 11, 20, 95);
        context.loyaltyOrCohesion = employerTeam
            ? employerMemberLoyalty(player, ally)
            : std::clamp(45 + RecruitedAllyCombatRoster::relationshipScore(player, ally.name) / 2, 35, 95);
        context.stubborn = allyLooksStubbornForRotation(ally);
        context.survivalUrgent = hp <= 16;
        context.tacticalOpportunity = hp <= 38 && healthiestReserveIndex(reserveAllies) >= 0
            && recruitedAllyHpPercent(reserveAllies[static_cast<std::size_t>(healthiestReserveIndex(reserveAllies))]) >= hp + 20;

        const CombatIndividualSwitchDecision decision = CombatIndividualSwitchSystem::decide(context, random);
        if (!decision.wantsSwitch) return false;

        const int reserveIndex = healthiestReserveIndex(reserveAllies);
        if (reserveIndex < 0) return false;
        RecruitedAllyCombatSupport& incoming = reserveAllies[static_cast<std::size_t>(reserveIndex)];

        bool authorized = decision.actsWithoutPermission || !leaderPresent;
        bool bypassed = decision.actsWithoutPermission && leaderPresent;

        if (decision.asksPermission && personalLeaderPresent)
        {
            MenuScreen permission("DEMANDE DE SWITCH", "combat.ally.individual_switch.permission");
            permission.addLine(ally.name + " demande l'autorisation de quitter la ligne.");
            permission.addLine("Remplaçant proposé : " + incoming.name + " | " + std::to_string(recruitedAllyHpPercent(incoming)) + "% PV.");
            permission.addLine("État de " + ally.name + " : " + std::to_string(hp) + "% PV. Accepter consommera SON tour, pas le tien.");
            permission.addBackOption("Refuser", "combat.ally.individual_switch.deny");
            permission.addOption(1, "Autoriser", "Valider le changement demandé.", true, "combat.ally.individual_switch.allow");
            const int choice = TerminalInterface::askMenuChoiceFromOptions(permission, "Autoriser ce switch ?");
            Console::clear();
            authorized = choice == 1;
            if (!authorized)
            {
                lines.push_back("- " + ally.name + " demande à sortir, mais le chef refuse. La recrue reste en ligne et peut encore agir.");
                player.recordCanonicalEvent("switchs_individuels_refuses", ally.name, "Demande de switch refusée par le chef", 1);
                return false;
            }
        }
        else if (decision.asksPermission && employerLeaderPresent)
        {
            CombatSwitchAuthorizationContext auth;
            auth.leaderIntelligence = std::clamp(48 + employerLeaderIt->estimatedLevel / 2 + employerLeaderIt->currentRankIndex * 5, 35, 95);
            auth.leaderSolidarity = employerMemberLoyalty(player, *employerLeaderIt);
            auth.outgoingHpPercent = hp;
            auth.incomingHpPercent = recruitedAllyHpPercent(incoming);
            auth.tacticalNeedPercent = context.dangerPercent;
            auth.outgoingCritical = hp <= 20;
            auth.incomingFresher = auth.incomingHpPercent >= hp + 15;
            authorized = CombatIndividualSwitchSystem::leaderAuthorizes(auth, random);
            if (!authorized)
            {
                lines.push_back("- " + ally.name + " demande à sortir ; " + employerLeaderIt->name + " refuse et maintient la formation.");
                return false;
            }
        }

        if (!authorized) return false;

        const std::string outgoingName = ally.name;
        const std::string incomingName = incoming.name;
        std::swap(ally, incoming);
        player.recordCanonicalEvent(
            bypassed ? "switchs_individuels_sans_ordre" : "switchs_individuels_autorises",
            outgoingName + "->" + incomingName,
            bypassed ? "Switch individuel sans attendre l'autorisation du chef" : "Switch individuel autorisé",
            1);
        if (bypassed && employerTeam)
        {
            EmployerUnauthorizedSwitchContext switchReview;
            switchReview.actorName = outgoingName;
            switchReview.leaderPresent = employerLeaderPresent;
            switchReview.witnessCount = std::max(0, static_cast<int>(allActiveAllies.size()) - 2)
                + static_cast<int>(reserveAllies.size());
            switchReview.outgoingHpPercent = hp;
            switchReview.incomingHpPercent = recruitedAllyHpPercent(ally);
            switchReview.fearPercent = context.fearPercent;
            switchReview.survivalUrgent = context.survivalUrgent;
            switchReview.tacticalOpportunity = context.tacticalOpportunity;
            switchReview.switchSucceeded = true;
            const EmployerObservedOrderActionAssessment review =
                EmployerTeamDisciplineSystem::assessUnauthorizedIndividualSwitch(switchReview);
            player.recordCanonicalEvent(
                "team_employer_unauthorized_switch_reviews",
                outgoingName + "->" + incomingName + ":jour_" + std::to_string(player.getWorldDaysElapsed()),
                "verdict=" + EmployerTeamDisciplineSystem::orderObservationVerdictLabel(review.verdict)
                    + " | raison=" + review.reason,
                1);
            lines.push_back("- Relecture du chef : "
                + EmployerTeamDisciplineSystem::orderObservationVerdictLabel(review.verdict)
                + " — " + review.reason + ".");
        }
        if (bypassed)
        {
            lines.push_back("- " + outgoingName + " quitte la ligne SANS attendre l'autorisation (" + decision.reason + ") ; " + incomingName + " entre. Son tour est consommé.");
        }
        else
        {
            lines.push_back("- " + outgoingName + " obtient l'autorisation de switcher avec " + incomingName + ". Son tour est consommé.");
        }
        return true;
    }

    int applyReserveGroupHealSpillover(
        std::vector<RecruitedAllyCombatSupport>& reserveAllies,
        int sourceHeal,
        CombatReserveEffectReach reach,
        Random& random,
        std::vector<std::string>& lines)
    {
        if (reserveAllies.empty() || sourceHeal <= 0 || reach == CombatReserveEffectReach::None) return 0;
        const CombatReserveSpillover spill = CombatReserveSpilloverSystem::roll(sourceHeal, reach, random);
        int total = 0;
        int touched = 0;
        for (auto& reserve : reserveAllies)
        {
            if (reserve.currentHp <= 0 || reserve.currentHp >= reserve.maxHp) continue;
            const int before = reserve.currentHp;
            reserve.currentHp = std::min(reserve.maxHp, reserve.currentHp + spill.amount);
            const int effective = std::max(0, reserve.currentHp - before);
            if (effective <= 0) continue;
            total += effective;
            ++touched;
        }
        if (touched > 0)
        {
            lines.push_back("  Débordement vers la réserve : " + std::to_string(spill.percent)
                + "% du soin de zone atteint " + std::to_string(touched) + " membre(s) en attente ("
                + CombatReserveSpilloverSystem::reachLabel(reach) + ").");
        }
        return total;
    }

    void playRecruitedAllyCombatTurns(
        Player& player,
        EnemyCombatQueue& wave,
        Random& random,
        std::vector<RecruitedAllyCombatSupport>& allies,
        std::vector<RecruitedAllyCombatSupport>& reserveAllies,
        RecruitedAllyOrderState& orders,
        AllyTurnPhase phase = AllyTurnPhase::All
    )
    {
        if (allies.empty() || !wave.hasActiveEnemies())
        {
            clearOneTurnTeamOrders(orders);
            return;
        }

        const bool employerTeam = usesEmployerTeam(allies);
        std::vector<std::string> lines;
        if (employerTeam)
        {
            if (phase == AllyTurnPhase::LeaderOnly)
                lines.push_back("Le chef de l'escouade employeuse ouvre le round avant le joueur.");
            else
                lines.push_back("Les autres collègues actifs de l'escouade agissent selon la formation du chef.");
        }
        else
        {
            lines.push_back("Les recrues équipées agissent après le joueur et les invocations, avant la riposte ennemie.");
            lines.push_back("Les consignes de soin/protection/technique/répartition expirent après ce tour allié. Les priorités de cible restent jusqu'à mort/disparition.");
        }

        if (employerTeam && phase == AllyTurnPhase::LeaderOnly)
        {
            const EmployerLeaderRotationOutcome rotation = maybeEmployerLeaderUsesRotation(
                player, allies, reserveAllies, random, 1, false);
            if (rotation == EmployerLeaderRotationOutcome::TurnConsumed)
            {
                return;
            }
        }

        if (phase == AllyTurnPhase::All && executeRecruitedAllyCombinedTechnique(player, wave, random, allies, orders, lines))
        {
            clearOneTurnTeamOrders(orders);
            MessageScreen::show("TOUR DES RECRUES ÉQUIPÉES", "combat.pve.recruited_allies.combo", lines, false);
            return;
        }

        bool acted = false;
        const std::vector<int> allyInitiativeOrder = RecruitedAllyInitiativeSystem::orderedActiveIndices(allies);
        for (int allyIndex : allyInitiativeOrder)
        {
            RecruitedAllyCombatSupport& ally = allies[static_cast<std::size_t>(allyIndex)];
            if (phase == AllyTurnPhase::LeaderOnly && !ally.teamLeader) continue;
            if (phase == AllyTurnPhase::NonLeaderOnly && ally.teamLeader) continue;
            if (!wave.hasActiveEnemies())
            {
                break;
            }
            if (RecruitedAllyCombatRoster::consumeReserveEntryDelay(ally))
            {
                acted = true;
                lines.push_back("- " + ally.name + " vient d'entrer depuis la réserve : aucune action gratuite pendant cette phase ; sa prochaine fenêtre normale reste intacte.");
                continue;
            }
            acted = true;
            ++ally.turnsTaken;
            if (ally.activeSkillCooldown > 0)
            {
                --ally.activeSkillCooldown;
            }
            ally.protectedThisRound = false;

            if (ally.persistentMemberId == "special:hestia")
            {
                if (ally.turnsTaken == 1) HestiaCompanionSystem::recordCombatParticipation(player);
                const HestiaCompanionProfile hestiaProfile = HestiaCompanionSystem::profile(player);
                const bool magicalAction = HestiaCompanionSystem::looksMagicOriented(hestiaProfile);

                HestiaAwakeningCombatResult awakening = HestiaCompanionSystem::tryAwakening(player, random, magicalAction);
                if (awakening.triggered && wave.hasActiveEnemies())
                {
                    Monster& target = wave.getActiveEnemy(0);
                    const std::string targetName = target.getName();
                    const int beforeHp = target.getHp();
                    target.takeDamage(std::max(1, awakening.bonusDamage));
                    const int effective = std::max(0, beforeHp - target.getHp());
                    const bool killed = target.isDead();
                    recordRecruitedAllyHitContribution(ally, effective, killed);
                    wave.removeDeadAndReplace();
                    lines.push_back("- Hestia déclenche une magie lumineuse qu'elle ne savait pas posséder : " + targetName + " subit " + std::to_string(effective) + " dégâts.");
                    lines.insert(lines.end(), awakening.lines.begin(), awakening.lines.end());
                    if (awakening.returnsToHeavens)
                    {
                        ally.currentHp = 0;
                        lines.push_back("- La présence d'Hestia se dissout après le retour complet de ses souvenirs. Ce n'est pas un KO : elle quitte réellement le monde matériel.");
                    }
                    continue;
                }

                const HestiaCombatMishap mishap = HestiaCompanionSystem::rollMishap(player, random, magicalAction);
                if (mishap.occurred)
                {
                    lines.push_back("- " + mishap.line);
                    if (mishap.mayHitLeader && player.getHp() > 1 && mishap.maxFriendlyDamagePercent > 0)
                    {
                        const int requested = std::max(1, player.getMaxHp() * mishap.maxFriendlyDamagePercent / 100);
                        const int damage = std::min(requested, std::max(0, player.getHp() - 1));
                        if (damage > 0)
                        {
                            player.takeDamage(damage);
                            lines.push_back("  Dégâts alliés accidentels : -" + std::to_string(damage) + " PV au joueur. Les maladresses d'Hestia ne peuvent pas achever directement le joueur.");
                        }
                    }
                    else if (mishap.mayHitAlly && mishap.maxFriendlyDamagePercent > 0)
                    {
                        auto friendly = std::find_if(allies.begin(), allies.end(), [&](const RecruitedAllyCombatSupport& candidate) {
                            return candidate.name != ally.name && candidate.currentHp > 1;
                        });
                        if (friendly != allies.end())
                        {
                            const int requested = std::max(1, friendly->maxHp * mishap.maxFriendlyDamagePercent / 100);
                            const int damage = std::min(requested, std::max(0, friendly->currentHp - 1));
                            friendly->currentHp -= damage;
                            lines.push_back("  " + friendly->name + " encaisse accidentellement " + std::to_string(damage) + " dégâts. Hestia ne peut pas mettre un allié KO par maladresse pure.");
                        }
                    }
                    continue;
                }
            }
            RecruitedAllyUniqueOrder& unique = orders.uniqueOrders[ally.name];
            const bool hasActiveOrder = unique.healOneTurn
                || unique.guardOneTurn
                || unique.forceTechniqueOneTurn
                || unique.hasPriorityTarget
                || unique.switchRequested
                || orders.groupHealOneTurn
                || orders.groupGuardOneTurn
                || orders.groupTechniqueOneTurn
                || orders.groupCombinedTechniqueOneTurn
                || orders.groupSpreadTargetsOneTurn
                || orders.groupPriorityTarget;
            lines.push_back("- Présence alliée : " + recruitedAllyPresenceLine(ally, player, wave) + ".");
            const std::string tacticalComment = recruitedAllyTacticalCommentLine(ally, player, wave, hasActiveOrder);
            if (!tacticalComment.empty())
            {
                lines.push_back("  Lecture alliée : " + tacticalComment + ".");
            }

            if (executeRequestedAllySwitch(player, ally, reserveAllies, unique, lines))
            {
                continue;
            }

            // Un membre peut aussi demander de lui-même à quitter la ligne. Normalement le chef
            // autorise/refuse ; peur, instinct ou jugement immédiat peuvent exceptionnellement court-circuiter la demande.
            if (tryIndividualAllySwitch(player, wave, ally, allies, reserveAllies, random, lines))
            {
                continue;
            }

            // La consigne "soin de groupe" devient un vrai soin de zone : un seul soutien la résout,
            // puis 5-15 % du soin déborde vers la réserve selon la portée réelle de son effet.
            if (orders.groupHealOneTurn && RecruitedAllyActionPlanner::isSupportProfile(ally))
            {
                const int pulse = std::max(4, 4 + ally.estimatedLevel / 15 + ally.currentRankIndex * 2 + ally.supportKitQuality);
                int effectiveTotal = 0;
                if (!player.isDead() && player.getHp() < player.getMaxHp())
                {
                    const int before = player.getHp();
                    player.heal(pulse);
                    effectiveTotal += std::max(0, player.getHp() - before);
                }
                for (auto& targetAlly : allies)
                {
                    if (targetAlly.currentHp <= 0 || targetAlly.currentHp >= targetAlly.maxHp) continue;
                    const int before = targetAlly.currentHp;
                    targetAlly.currentHp = std::min(targetAlly.maxHp, targetAlly.currentHp + pulse);
                    effectiveTotal += std::max(0, targetAlly.currentHp - before);
                }

                CombatReserveEffectReach reach = CombatReserveEffectReach::Edge;
                const std::string healerProfile = lowerCopy(ally.job + " " + ally.trait);
                if (ally.currentRankIndex >= 5 && (healerProfile.find("prêtre") != std::string::npos
                    || healerProfile.find("pretre") != std::string::npos
                    || healerProfile.find("lumomancien") != std::string::npos))
                    reach = CombatReserveEffectReach::Massive;
                else if (ally.currentRankIndex >= 3 || ally.supportKitQuality >= 5)
                    reach = CombatReserveEffectReach::Wide;

                effectiveTotal += applyReserveGroupHealSpillover(reserveAllies, pulse, reach, random, lines);
                ally.healingDone += effectiveTotal;
                recordRecruitedAllySupportContribution(ally, 3);
                orders.groupHealOneTurn = false;
                lines.push_back("- " + ally.name + " déploie un soin de groupe : puissance de base +" + std::to_string(pulse)
                    + " PV sur la ligne, avec un débordement borné vers la réserve.");
                continue;
            }

            RecruitedAllyOrderState effectiveOrders = orders;
            RecruitedAllyUniqueOrder& effectiveUnique = effectiveOrders.uniqueOrders[ally.name];
            bool orderedHeal = effectiveUnique.healOneTurn || effectiveOrders.groupHealOneTurn;
            bool orderedGuard = effectiveUnique.guardOneTurn || effectiveOrders.groupGuardOneTurn;
            bool orderedTechnique = effectiveUnique.forceTechniqueOneTurn || effectiveOrders.groupTechniqueOneTurn;
            bool directTechniqueContext = effectiveUnique.hasPriorityTarget || effectiveOrders.groupPriorityTarget || orderedTechnique;

            const int allyHpPercent = ally.maxHp > 0 ? std::clamp(ally.currentHp * 100 / ally.maxHp, 0, 100) : 0;
            RecruitedAllyOrderSafetyContext safetyContext;
            safetyContext.hpPercent = allyHpPercent;
            safetyContext.readinessPercent = ally.readinessPercent;
            safetyContext.moralePercent = ally.moralePercent;
            safetyContext.enemyCount = wave.getActiveEnemyCount();
            safetyContext.relationshipScore = employerTeam ? 0 : RecruitedAllyCombatRoster::relationshipScore(player, ally.name);
            safetyContext.bossContext = false;
            safetyContext.aggressiveForcedOrder = orderedTechnique || effectiveUnique.hasPriorityTarget || effectiveOrders.groupPriorityTarget;
            const RecruitedAllyOrderSafetyDecision safety = RecruitedAllyOrderSafetySystem::evaluate(safetyContext, random);
            if (safety.refused)
            {
                effectiveUnique.forceTechniqueOneTurn = false;
                effectiveUnique.hasPriorityTarget = false;
                effectiveOrders.groupTechniqueOneTurn = false;
                effectiveOrders.groupPriorityTarget = false;
                orderedTechnique = false;
                directTechniqueContext = false;
                lines.push_back("- " + ally.name + " refuse l'ordre offensif immédiat : " + safety.reason + ". Elle reste dans le combat et choisit une action de survie crédible au lieu de perdre son tour.");
                if (!player.isDead())
                {
                    player.recordCanonicalEvent(
                        "recrues_refus_ordres_dangereux",
                        ally.name,
                        "danger=" + std::to_string(safety.dangerScore) + " | hp=" + std::to_string(allyHpPercent) + " | ennemis=" + std::to_string(wave.getActiveEnemyCount()),
                        1);
                }
            }

            RecruitedAllyCombatSupport* woundedAlly = nullptr;
            for (auto& candidate : allies)
            {
                if (candidate.name == ally.name || candidate.currentHp <= 0) continue;
                if (woundedAlly == nullptr
                    || static_cast<long long>(candidate.currentHp) * std::max(1, woundedAlly->maxHp)
                        < static_cast<long long>(woundedAlly->currentHp) * std::max(1, candidate.maxHp))
                {
                    woundedAlly = &candidate;
                }
            }

            RecruitedAllyActionContext actionContext;
            actionContext.hasEnemy = wave.hasActiveEnemies();
            actionContext.enemyCount = wave.getActiveEnemyCount();
            actionContext.bossContext = false;
            actionContext.leaderPresent = !employerTeam && !player.isDead();
            actionContext.leaderHpPercent = (!employerTeam && player.getMaxHp() > 0) ? std::clamp(player.getHp() * 100 / player.getMaxHp(), 0, 100) : 0;
            actionContext.leaderCanBeHealed = !employerTeam && !player.isDead();
            actionContext.woundedAllyAvailable = woundedAlly != nullptr;
            actionContext.woundedAllyHpPercent = woundedAlly != nullptr && woundedAlly->maxHp > 0
                ? std::clamp(woundedAlly->currentHp * 100 / woundedAlly->maxHp, 0, 100)
                : 100;
            actionContext.orderedHeal = orderedHeal;
            actionContext.orderedGuard = orderedGuard;
            actionContext.orderedTechnique = orderedTechnique;
            actionContext.hasDirectOrder = directTechniqueContext;
            actionContext.techniqueAvailable = ally.activeSkillCooldown <= 0;
            actionContext.techniqueAllowed = true;
            actionContext.relationshipScore = employerTeam ? 0 : RecruitedAllyCombatRoster::relationshipScore(player, ally.name);
            actionContext.authorityPercent = employerTeam ? 70 : playerOrderAuthorityPercent(player);

            const RecruitedAllyActionDecision action = RecruitedAllyActionPlanner::decide(ally, actionContext, random);

            if (action.type == RecruitedAllyActionType::SelfHeal)
            {
                const int selfHeal = std::max(5, ally.maxHp / 3);
                const int before = ally.currentHp;
                ally.currentHp = std::min(ally.maxHp, ally.currentHp + selfHeal);
                --ally.healingPotionCharges;
                const int effective = std::max(0, ally.currentHp - before);
                ally.healingDone += effective;
                recordRecruitedAllySupportContribution(ally, 1);
                lines.push_back("- " + ally.name + " boit une potion personnelle : +" + std::to_string(effective) + " PV (" + recruitedAllyHealthLine(ally) + ").");
                continue;
            }

            if (action.type == RecruitedAllyActionType::HealLeader && player.getHp() < player.getMaxHp())
            {
                const int healAmount = std::max(3, player.getMaxHp() / 18 + ally.currentRankIndex * 2 + ally.supportKitQuality + random.between(0, 4) + (orderedHeal ? 2 : 0));
                const int before = player.getHp();
                player.heal(healAmount);
                const int effective = std::max(0, player.getHp() - before);
                ally.healingDone += effective;
                recordRecruitedAllySupportContribution(ally, 2);
                lines.push_back("- " + ally.name + (orderedHeal ? " suit la consigne de soin : +" : " couvre le chef : +") + std::to_string(effective) + " PV.");
                continue;
            }

            if (action.type == RecruitedAllyActionType::HealAlly && woundedAlly != nullptr)
            {
                const int healAmount = std::max(3, woundedAlly->maxHp / 10 + ally.currentRankIndex * 2 + ally.supportKitQuality + random.between(0, 3));
                const int before = woundedAlly->currentHp;
                woundedAlly->currentHp = std::min(woundedAlly->maxHp, woundedAlly->currentHp + healAmount);
                const int effective = std::max(0, woundedAlly->currentHp - before);
                ally.healingDone += effective;
                recordRecruitedAllySupportContribution(ally, 2);
                lines.push_back("- " + ally.name + " soigne " + woundedAlly->name + " : +" + std::to_string(effective) + " PV.");
                continue;
            }

            if (action.type == RecruitedAllyActionType::Technique
                && executeRecruitedAllyActiveTechnique(ally, wave, random, effectiveOrders, lines, true))
            {
                continue;
            }

            if (action.type == RecruitedAllyActionType::Hold)
            {
                lines.push_back("- " + ally.name + " conserve sa position : " + action.reason + ".");
                continue;
            }

            const bool plannedGuard = action.type == RecruitedAllyActionType::Guard;
            const int targetIndex = chooseRecruitedAllyTargetIndexWithOrders(ally, wave, random, effectiveOrders);
            Monster& target = wave.getActiveEnemy(targetIndex);
            const int playerLevelContribution = employerTeam ? 0 : player.getLevel() / 5;
            int damage = std::max(3, ally.estimatedLevel / 2 + ally.currentRankIndex * 5 + ally.weaponQuality * 2 + playerLevelContribution + random.between(2, 10));
            if (recruitedAllyJobContains(ally, "gardien"))
            {
                damage = std::max(2, damage - 2);
            }
            if (recruitedAllyIsStillLearning(ally))
            {
                damage = std::max(2, damage * 78 / 100);
            }
            else if (recruitedAllyMaturityTier(ally) == 2)
            {
                damage = std::max(2, damage * 92 / 100);
            }
            if (plannedGuard)
            {
                ally.protectedThisRound = true;
                damage = std::max(2, damage - 3);
                const int guardHeal = std::max(1, ally.currentRankIndex + 1 + ally.supportKitQuality / 3);
                if (player.getHp() < player.getMaxHp())
                {
                    player.heal(guardHeal);
                    ally.healingDone += guardHeal;
                }
                recordRecruitedAllySupportContribution(ally, 1);
                lines.push_back("- " + ally.name + " tient la ligne : couverture légère du chef" + (player.getHp() < player.getMaxHp() ? "" : "") + ".");
            }
            if (recruitedAllyJobContains(ally, "roublard") && target.getHp() * 2 < target.getMaxHp())
            {
                damage += std::max(2, ally.currentRankIndex + 3);
            }
            const std::string targetName = target.getName();
            target.takeDamage(damage);
            const bool killed = target.isDead();
            const std::string targetResultLine = recruitedAllyTargetResultLine(ally, target, killed);
            wave.removeDeadAndReplace();
            recordRecruitedAllyHitContribution(ally, damage, killed);

            const bool hasUniqueFocus = effectiveOrders.uniqueOrders[ally.name].hasPriorityTarget;
            const bool hasGroupFocus = effectiveOrders.groupPriorityTarget;
            std::string orderHint;
            if (hasUniqueFocus || hasGroupFocus)
            {
                orderHint = " (priorité suivie).";
            }
            else if (effectiveOrders.groupSpreadTargetsOneTurn)
            {
                orderHint = " (cibles réparties).";
            }
            else if (recruitedAllyJobContains(ally, "archer") || recruitedAllyJobContains(ally, "roublard"))
            {
                orderHint = " (instinct/cible parfois aléatoire).";
            }
            else
            {
                orderHint = ".";
            }
            lines.push_back("- " + ally.name + " attaque " + targetName + " : " + std::to_string(damage) + " dégâts" + orderHint + " " + targetResultLine);
        }
        if (phase != AllyTurnPhase::LeaderOnly)
        {
            clearOneTurnTeamOrders(orders);
        }
        if (acted)
        {
            MessageScreen::show(
                employerTeam ? "TOUR DE L'ESCOUADE EMPLOYEUSE" : "TOUR DES RECRUES ÉQUIPÉES",
                employerTeam ? "combat.pve.employer_team.turn" : "combat.pve.recruited_allies.turn",
                lines,
                false
            );
        }
    }


    bool tryLethalTeamRescueAndDisplay(
        Player& player,
        const std::vector<RecruitedAllyCombatSupport>& activeAllies,
        const std::vector<RecruitedAllyCombatSupport>& reserveAllies,
        Random& random,
        const std::string& contextId)
    {
        const LethalTeamRescueResult rescue = LethalTeamRescueSystem::tryRecruitedTeamRescue(
            player, activeAllies, reserveAllies, random, contextId);
        if (!rescue.teamPresent) return false;

        std::vector<std::string> lines;
        lines.push_back("La chute est normalement définitive. Le combat/extraction est résolu : seuls les alliés encore debout peuvent maintenant intervenir.");
        if (rescue.hasCapableRescuer)
        {
            lines.push_back(rescue.rescuerName + " possède réellement les compétences nécessaires pour tenter un soin/réveil d'urgence.");
        }
        else
        {
            lines.push_back(rescue.rescuerName + " n'est pas un spécialiste du soin : il ne peut qu'essayer de te stabiliser, te transporter ou trouver du secours.");
        }
        lines.push_back("Chance de survie de cette tentative : " + std::to_string(rescue.survivalChancePercent) + "%.");
        lines.push_back("Jet : " + std::to_string(rescue.roll) + "/100.");
        if (rescue.survived)
        {
            lines.push_back("La mort définitive est évitée de justesse. Tu reviens avec "
                + std::to_string(player.getHp()) + "/" + std::to_string(player.getMaxHp()) + " PV.");
            lines.push_back("Cette survie vient de l'équipe présente, pas d'une résurrection gratuite du mode de difficulté.");
        }
        else
        {
            lines.push_back("La tentative échoue. Les règles de mort définitive reprennent immédiatement leur cours.");
        }
        MessageScreen::show("SAUVETAGE LÉTAL D'ÉQUIPE", "combat.pve.lethal.team_rescue." + contextId, lines, false);
        return rescue.survived;
    }

    bool tryFirstLethalSpiritResistanceAndDisplay(
        Player& player,
        Random& random,
        const std::string& contextId)
    {
        const LethalSpiritResistanceResult spirit = LethalSpiritResistanceSystem::tryFirstLethalResistance(
            player, random, contextId.c_str());
        if (!spirit.consumed) return false;
        DeathPenaltySystem::displayLethalSpiritResistance(spirit);
        return spirit.survived;
    }


    RecruitedAllyPostKoOutcome simulateRecruitedAlliesAfterPlayerDown(
        Player& player,
        EnemyCombatQueue& wave,
        Random& random,
        DifficultyMode difficulty,
        std::vector<RecruitedAllyCombatSupport>& allies,
        std::vector<RecruitedAllyCombatSupport>& reserveAllies,
        RecruitedAllyOrderState& orders,
        const std::string& contextId
    )
    {
        RecruitedAllyPostKoOutcome outcome;
        if (!wave.hasEnemiesLeft())
        {
            outcome.teamFinishedFight = true;
            outcome.teamRecoveredPlayer = !allies.empty() || !reserveAllies.empty();
            return outcome;
        }

        while (allies.size() < static_cast<std::size_t>(RecruitedAllyCombatRoster::MaxActiveRecruitsWithoutPlayer)
            && !reserveAllies.empty())
        {
            allies.push_back(reserveAllies.front());
            reserveAllies.erase(reserveAllies.begin());
        }
        if (allies.empty())
        {
            outcome.enemiesRemaining = wave.getTotalRemainingEnemyCount();
            return outcome;
        }

        MessageScreen::show(
            "CHEF À TERRE",
            "combat.pve.player.down.team_continues." + contextId,
            {
                "Ta vision décroche avant la suite du combat.",
                "Ton équipe peut continuer à agir et faire entrer des membres de réserve, mais tu n'en observes plus le déroulé tour par tour.",
                "Si quelqu'un te ramène vivant, un survivant pourra éventuellement te résumer ce qui s'est passé à ton réveil."
            },
            false
        );

        const int defeatedBeforeSimulation = wave.getDefeatedEnemyCount();

        int rounds = 0;
        const int maxRounds = std::clamp(3 + static_cast<int>(allies.size()) + static_cast<int>(reserveAllies.size()) / 2, 3, 7);
        while (wave.hasEnemiesLeft() && !allies.empty() && rounds < maxRounds)
        {
            ++rounds;
            const int defeatedAtRoundStart = wave.getDefeatedEnemyCount();
            for (RecruitedAllyCombatSupport& ally : allies)
            {
                RecruitedAllyCombatRoster::recordPostKoObservation(ally, rounds, false);
            }
            // In standard PvE the waiting line is physically near the fight: a reserve member can
            // witness the scene without taking a turn, like someone watching from the edge/stands.
            for (RecruitedAllyCombatSupport& ally : reserveAllies)
            {
                RecruitedAllyCombatRoster::recordPostKoObservation(ally, rounds, true);
            }
            std::vector<std::string> lines;
            lines.push_back("Round automatique des recrues " + std::to_string(rounds) + "/" + std::to_string(maxRounds) + ".");

            for (auto it = allies.begin(); it != allies.end() && wave.hasEnemiesLeft(); )
            {
                RecruitedAllyCombatSupport& ally = *it;
                ++ally.turnsTaken;
                if (ally.activeSkillCooldown > 0)
                {
                    --ally.activeSkillCooldown;
                }
                RecruitedAllyUniqueOrder& unique = orders.uniqueOrders[ally.name];
                if (executeRequestedAllySwitch(player, ally, reserveAllies, unique, lines))
                {
                    ++it;
                    continue;
                }

                RecruitedAllyCombatSupport* woundedAlly = nullptr;
                for (auto& candidate : allies)
                {
                    if (candidate.name == ally.name || candidate.currentHp <= 0) continue;
                    if (woundedAlly == nullptr
                        || static_cast<long long>(candidate.currentHp) * std::max(1, woundedAlly->maxHp)
                            < static_cast<long long>(woundedAlly->currentHp) * std::max(1, candidate.maxHp))
                    {
                        woundedAlly = &candidate;
                    }
                }

                const bool orderedHeal = unique.healOneTurn || orders.groupHealOneTurn;
                const bool orderedGuard = unique.guardOneTurn || orders.groupGuardOneTurn;
                const bool orderedTechnique = unique.forceTechniqueOneTurn || orders.groupTechniqueOneTurn;
                RecruitedAllyActionContext actionContext;
                actionContext.hasEnemy = wave.hasActiveEnemies();
                actionContext.enemyCount = wave.getActiveEnemyCount();
                actionContext.bossContext = false;
                actionContext.leaderPresent = false;
                actionContext.leaderHpPercent = 0;
                actionContext.leaderCanBeHealed = false;
                actionContext.woundedAllyAvailable = woundedAlly != nullptr;
                actionContext.woundedAllyHpPercent = woundedAlly != nullptr && woundedAlly->maxHp > 0
                    ? std::clamp(woundedAlly->currentHp * 100 / woundedAlly->maxHp, 0, 100)
                    : 100;
                actionContext.orderedHeal = orderedHeal;
                actionContext.orderedGuard = orderedGuard;
                actionContext.orderedTechnique = orderedTechnique;
                actionContext.hasDirectOrder = unique.hasPriorityTarget || orders.groupPriorityTarget || orderedTechnique;
                actionContext.techniqueAvailable = ally.activeSkillCooldown <= 0;
                actionContext.techniqueAllowed = true;
                actionContext.relationshipScore = RecruitedAllyCombatRoster::relationshipScore(player, ally.name);
                actionContext.authorityPercent = playerOrderAuthorityPercent(player);

                const RecruitedAllyActionDecision action = RecruitedAllyActionPlanner::decide(ally, actionContext, random);

                if (action.type == RecruitedAllyActionType::SelfHeal)
                {
                    const int selfHeal = std::max(5, ally.maxHp / 3);
                    const int before = ally.currentHp;
                    ally.currentHp = std::min(ally.maxHp, ally.currentHp + selfHeal);
                    --ally.healingPotionCharges;
                    const int effective = std::max(0, ally.currentHp - before);
                    ally.healingDone += effective;
                    ++ally.supportActions;
                    lines.push_back("- " + ally.name + " se stabilise avant de continuer : +" + std::to_string(effective) + " PV.");
                    ++it;
                    continue;
                }

                if (action.type == RecruitedAllyActionType::HealAlly && woundedAlly != nullptr)
                {
                    const int heal = std::max(3, woundedAlly->maxHp / 10 + ally.currentRankIndex * 2 + ally.supportKitQuality + random.between(0, 3));
                    const int before = woundedAlly->currentHp;
                    woundedAlly->currentHp = std::min(woundedAlly->maxHp, woundedAlly->currentHp + heal);
                    const int effective = std::max(0, woundedAlly->currentHp - before);
                    ally.healingDone += effective;
                    ++ally.supportActions;
                    lines.push_back("- " + ally.name + " maintient " + woundedAlly->name + " dans le combat : +" + std::to_string(effective) + " PV.");
                    ++it;
                    continue;
                }

                if (action.type == RecruitedAllyActionType::Technique
                    && executeRecruitedAllyActiveTechnique(ally, wave, random, orders, lines, true))
                {
                    ++it;
                    continue;
                }

                if (action.type == RecruitedAllyActionType::Hold)
                {
                    ++it;
                    continue;
                }

                const bool plannedGuard = action.type == RecruitedAllyActionType::Guard;
                ally.protectedThisRound = plannedGuard;
                const int targetIndex = chooseRecruitedAllyTargetIndexWithOrders(ally, wave, random, orders);
                Monster& target = wave.getActiveEnemy(targetIndex);
                int damage = std::max(4, ally.estimatedLevel / 2 + ally.currentRankIndex * 6 + random.between(3, 13));
                if (plannedGuard)
                {
                    damage = std::max(2, damage * 75 / 100);
                    ++ally.supportActions;
                }
                if (recruitedAllyJobContains(ally, "roublard") || recruitedAllyJobContains(ally, "assassin"))
                {
                    damage += random.between(2, 7);
                }
                if (recruitedAllyJobContains(ally, "soigneur") || recruitedAllyJobContains(ally, "mage d'appui"))
                {
                    damage = std::max(2, damage - 3);
                    ally.healingDone += std::max(2, ally.currentRankIndex + 2);
                }
                const std::string targetName = target.getName();
                target.takeDamage(damage);
                wave.removeDeadAndReplace();
                ally.damageDealt += damage;
                lines.push_back("- " + ally.name + " garde la ligne et frappe " + targetName + " : " + std::to_string(damage) + " dégâts.");
                ++it;
            }

            const int defeatedThisRound = std::max(0, wave.getDefeatedEnemyCount() - defeatedAtRoundStart);
            for (RecruitedAllyCombatSupport& ally : allies)
            {
                RecruitedAllyCombatRoster::recordPostKoObservedDefeats(ally, defeatedThisRound);
            }
            for (RecruitedAllyCombatSupport& ally : reserveAllies)
            {
                RecruitedAllyCombatRoster::recordPostKoObservedDefeats(ally, defeatedThisRound);
            }

            if (wave.hasEnemiesLeft() && !allies.empty())
            {
                int injuryRisk = 14 + wave.getActiveEnemyCount() * 6 + std::max(0, rounds - 1) * 4;
                if (random.between(1, 100) <= injuryRisk)
                {
                    const int victimIndex = random.between(0, static_cast<int>(allies.size()) - 1);
                    RecruitedAllyCombatSupport victim = allies[static_cast<std::size_t>(victimIndex)];
                    victim.postKoAvailableForDebrief = false;
                    const bool severe = random.between(1, 100) <= 35 || rounds >= maxRounds - 1;
                    markRecruitedAllyAwaitingInfirmaryTransfer(player, victim, severe ? random.between(2, 5) : 1, severe ? "grave" : "surveillance", difficulty, lines);
                    mergePostKoParticipant(outcome.participants, victim);
                    orders.uniqueOrders.erase(victim.name);
                    allies.erase(allies.begin() + victimIndex);
                }
            }

            while (allies.size() < static_cast<std::size_t>(RecruitedAllyCombatRoster::MaxActiveRecruitsWithoutPlayer)
                && !reserveAllies.empty())
            {
                RecruitedAllyCombatSupport incoming = reserveAllies.front();
                reserveAllies.erase(reserveAllies.begin());
                allies.push_back(incoming);
                lines.push_back("- " + incoming.name + " quitte la réserve et occupe une place libérée après la chute du chef.");
            }

            // Le chef est inconscient : le moteur simule réellement ce round, mais n'affiche pas
            // les actions détaillées au joueur. `lines` reste utile aux sous-systèmes internes.
        }

        outcome.teamFinishedFight = !wave.hasEnemiesLeft();
        outcome.teamRecoveredPlayer = !allies.empty() || std::any_of(reserveAllies.begin(), reserveAllies.end(), [](const auto& ally) { return ally.currentHp > 0; });
        outcome.simulatedRounds = rounds;
        const int defeatedAfterSimulation = wave.getDefeatedEnemyCount();
        outcome.defeatedWhileUnconscious = std::max(0, defeatedAfterSimulation - defeatedBeforeSimulation);
        outcome.enemiesRemaining = wave.getTotalRemainingEnemyCount();

        // Active fighters and nearby reserve witnesses can both know the ending if they were still
        // present and conscious. Observation never implies that the reserve member participated.
        for (RecruitedAllyCombatSupport& ally : allies)
        {
            RecruitedAllyCombatRoster::recordPostKoFinalOutcome(ally);
        }
        for (RecruitedAllyCombatSupport& ally : reserveAllies)
        {
            RecruitedAllyCombatRoster::recordPostKoFinalOutcome(ally);
        }
        for (const auto& ally : allies) mergePostKoParticipant(outcome.participants, ally);
        for (const auto& ally : reserveAllies) mergePostKoParticipant(outcome.participants, ally);
        const std::string reportKey = contextId + ":jour_" + std::to_string(player.getWorldDaysElapsed());
        const bool employerTeam = usesEmployerTeam(outcome.participants) || usesEmployerTeam(allies);
        player.recordCanonicalEvent(
            employerTeam
                ? (outcome.teamFinishedFight ? "team_employer_post_ko_victories" : "team_employer_post_ko_extractions")
                : (outcome.teamFinishedFight ? "combats_finies_par_recrues" : "extractions_par_recrues"),
            reportKey,
            employerTeam
                ? (outcome.teamFinishedFight ? "L'escouade employeuse finit le combat après la chute du joueur." : "L'escouade employeuse extrait le joueur sans finir le combat.")
                : (outcome.teamFinishedFight ? "Les recrues finissent le combat après la chute du chef." : "Les recrues extraient le chef sans finir proprement le combat."),
            1
        );
        player.recordCanonicalEvent(
            employerTeam ? "team_employer_after_action_reports" : "rapports_combat_recrues",
            reportKey,
            "rounds=" + std::to_string(rounds)
                + " | resultat=" + std::string(outcome.teamFinishedFight ? "victoire_equipe" : "extraction")
                + " | vaincus_apres_chute=" + std::to_string(outcome.defeatedWhileUnconscious)
                + " | ennemis_restants=" + std::to_string(outcome.enemiesRemaining),
            1
        );
        if (outcome.teamFinishedFight)
        {
            player.recordCanonicalEvent(
                "team_victories_without_personal_clear",
                reportKey,
                "Victoire obtenue par l'équipe pendant l'inconscience du joueur ; aucun clear personnel gratuit.",
                1
            );
        }
        return outcome;
    }

    enum class EmployerReserveObservationOutcome
    {
        PlayerCalledIn,
        TeamWonBeforePlayerEntry
    };

    void persistEmployerReserveParticipants(
        Player& player,
        std::vector<RecruitedAllyCombatSupport>& allies,
        const std::string& status)
    {
        for (RecruitedAllyCombatSupport& ally : allies)
        {
            if (ally.turnsTaken > 0)
            {
                const int activityScore = ally.damageDealt + ally.healingDone
                    + ally.supportActions * 8 + ally.finishBlows * 15 + ally.turnsTaken * 3;
                EmployerTeamRosterSystem::recordMemberCombatProgress(
                    player,
                    ally.persistentMemberId,
                    std::max(1, activityScore / 12)
                );
            }
            persistRecruitedAllyVitals(player, ally, status);
        }
    }

    EmployerReserveObservationOutcome resolveEmployerReserveObservation(
        Player& player,
        EnemyCombatQueue& wave,
        Random& random,
        DifficultyMode difficulty,
        std::vector<RecruitedAllyCombatSupport>& allies,
        std::vector<RecruitedAllyCombatSupport>& reserveAllies,
        RecruitedAllyOrderState& orders,
        const EmployerTacticalOrder& employerOrder,
        const std::string& contextId)
    {
        MessageScreen::show(
            "LISTE D'ATTENTE DU CHEF",
            "combat.pve.employer_team.player_reserve." + contextId,
            {
                "Le chef ne t'accorde pas une place principale pour l'ouverture de ce combat.",
                "Tu restes avec la réserve : tu vois le combat normalement, mais tu n'agis pas tant qu'il ne te fait pas entrer.",
                "Si une place se libère ou si la situation s'enlise, le chef peut te rappeler sur la ligne."
            },
            false
        );

        const int maxObservedRounds = 3;
        for (int round = 1; round <= maxObservedRounds && wave.hasEnemiesLeft() && !allies.empty(); ++round)
        {
            MessageScreen::show(
                "COMBAT OBSERVÉ — RÉSERVE",
                "combat.pve.employer_team.player_reserve.round." + contextId,
                {
                    "Round observé : " + std::to_string(round) + "/" + std::to_string(maxObservedRounds) + ".",
                    "Tu es encore hors des trois places principales. Le chef ouvre toujours l'action de son équipe."
                },
                false
            );

            applyEmployerTacticalOrderToAllies(employerOrder, wave, orders);
            const EmployerLeaderRotationOutcome rotation = maybeEmployerLeaderUsesRotation(
                player, allies, reserveAllies, random, round, true);
            if (rotation == EmployerLeaderRotationOutcome::PlayerCalledIn)
            {
                EmployerTeamDisciplineSystem::consumeReserveBattle(player);
                player.recordCanonicalEvent(
                    "team_employer_reserve_entries",
                    contextId + ":rotation_round_" + std::to_string(round),
                    "Le joueur entre depuis la liste d'attente après une rotation volontaire du chef.",
                    1
                );
                return EmployerReserveObservationOutcome::PlayerCalledIn;
            }
            if (rotation != EmployerLeaderRotationOutcome::TurnConsumed)
            {
                playRecruitedAllyCombatTurns(
                    player, wave, random, allies, reserveAllies, orders, AllyTurnPhase::LeaderOnly);
            }
            if (wave.hasEnemiesLeft())
            {
                playRecruitedAllyCombatTurns(
                    player, wave, random, allies, reserveAllies, orders, AllyTurnPhase::NonLeaderOnly);
            }

            if (!wave.hasEnemiesLeft())
            {
                EmployerTeamDisciplineSystem::consumeReserveBattle(player);
                TeamEmploymentMissionSystem::progressServiceCombat(player, 1);
                persistEmployerReserveParticipants(player, allies, "combat_observe_reserve");
                persistEmployerReserveParticipants(player, reserveAllies, "reserve_employeur");
                player.recordCanonicalEvent(
                    "team_employer_reserve_observations",
                    contextId + ":jour_" + std::to_string(player.getWorldDaysElapsed()),
                    "Le joueur est resté en liste d'attente pendant toute la victoire de l'escouade.",
                    1
                );
                MessageScreen::show(
                    "VICTOIRE DE L'ESCOUADE",
                    "combat.pve.employer_team.player_reserve.team_win." + contextId,
                    {
                        "L'équipe termine le combat avant que le chef ait besoin de te faire entrer.",
                        "Tu as accompli ton affectation de réserve, mais ce n'est pas une victoire personnelle : aucune XP ni butin de combat ne t'est attribué artificiellement.",
                        "Ton salaire contractuel reste séparé de cette récompense de terrain."
                    },
                    false
                );
                return EmployerReserveObservationOutcome::TeamWonBeforePlayerEntry;
            }

            const int injuryRisk = std::clamp(16 + wave.getActiveEnemyCount() * 7 + round * 5, 20, 58);
            if (random.between(1, 100) <= injuryRisk)
            {
                const int victimIndex = random.between(0, static_cast<int>(allies.size()) - 1);
                RecruitedAllyCombatSupport victim = allies[static_cast<std::size_t>(victimIndex)];
                std::vector<std::string> injuryLines;
                markRecruitedAllyAwaitingInfirmaryTransfer(
                    player,
                    victim,
                    random.between(1, 3),
                    "blessure_de_service",
                    difficulty,
                    injuryLines
                );
                allies.erase(allies.begin() + victimIndex);
                if (!injuryLines.empty())
                {
                    injuryLines.push_back("Une place principale vient de se libérer : le chef te rappelle sur la ligne.");
                    MessageScreen::show(
                        "PLACE LIBÉRÉE",
                        "combat.pve.employer_team.player_reserve.slot_open." + contextId,
                        injuryLines,
                        false
                    );
                }
                EmployerTeamDisciplineSystem::consumeReserveBattle(player);
                player.recordCanonicalEvent(
                    "team_employer_reserve_entries",
                    contextId + ":jour_" + std::to_string(player.getWorldDaysElapsed()),
                    "Le joueur entre depuis la liste d'attente après la chute d'un collègue.",
                    1
                );
                return EmployerReserveObservationOutcome::PlayerCalledIn;
            }
        }

        // Anti-frustration : si personne n'est tombé mais que le combat dure, le chef finit par faire entrer le joueur.
        if (allies.size() > static_cast<std::size_t>(RecruitedAllyCombatRoster::MaxActiveRecruitsWithPlayer))
        {
            auto moveIt = std::find_if(allies.rbegin(), allies.rend(), [](const RecruitedAllyCombatSupport& ally) {
                return !ally.teamLeader;
            });
            if (moveIt != allies.rend())
            {
                reserveAllies.insert(reserveAllies.begin(), *moveIt);
                allies.erase(std::next(moveIt).base());
            }
        }
        EmployerTeamDisciplineSystem::consumeReserveBattle(player);
        player.recordCanonicalEvent(
            "team_employer_reserve_entries",
            contextId + ":jour_" + std::to_string(player.getWorldDaysElapsed()),
            "Après plusieurs rounds observés, le chef rappelle le joueur depuis la liste d'attente.",
            1
        );
        MessageScreen::show(
            "RAPPEL SUR LA LIGNE",
            "combat.pve.employer_team.player_reserve.called_in." + contextId,
            {
                "Le combat s'éternise.",
                TeamLeadershipSystem::leaderDisplayName(player) + " te fait signe d'entrer : une place principale t'est rendue.",
                "La sanction de réserve est considérée comme purgée pour ce combat."
            },
            false
        );
        return EmployerReserveObservationOutcome::PlayerCalledIn;
    }

    CombatReward splitCombatRewardWithRecruitedAllies(Player& player, const CombatReward& reward, std::vector<RecruitedAllyCombatSupport>& allies, const std::string& contextId)
    {
        if (allies.empty())
        {
            return reward;
        }
        if (usesEmployerTeam(allies))
        {
            std::vector<std::string> lines;
            lines.push_back("Les collègues de l'équipe employeuse sont payés par leur organisation : aucune part n'est prélevée sur ta récompense personnelle.");
            for (RecruitedAllyCombatSupport& ally : allies)
            {
                if (ally.turnsTaken <= 0) continue;
                const int activityScore = ally.damageDealt + ally.healingDone + ally.supportActions * 8 + ally.finishBlows * 15 + ally.turnsTaken * 3;
                EmployerTeamRosterSystem::recordMemberCombatProgress(
                    player,
                    ally.persistentMemberId,
                    std::max(1, activityScore / 12)
                );
                persistRecruitedAllyVitals(player, ally, "combat_employeur");
                lines.push_back("- " + ally.name + " : dégâts " + std::to_string(ally.damageDealt)
                    + ", soutien " + std::to_string(ally.healingDone)
                    + ", actions utiles " + std::to_string(ally.supportActions) + ".");
            }
            MessageScreen::show("PARTICIPATION DE L'ESCOUADE", "combat.pve.employer_team.reward." + contextId, lines, false);
            return reward;
        }
        std::vector<std::string> duoExperienceLines;
        for (std::size_t i = 0; i < allies.size(); ++i)
        {
            if (allies[i].turnsTaken <= 0) continue;
            for (std::size_t j = i + 1; j < allies.size(); ++j)
            {
                if (allies[j].turnsTaken <= 0) continue;
                if (DuoMasterySystem::recordSharedCombatDay(player, allies[i].name, allies[j].name, contextId))
                {
                    duoExperienceLines.push_back("- Expérience de duo : " + allies[i].name + " et " + allies[j].name + " enregistrent une vraie journée de combat partagée.");
                }
            }
        }

        if (reward.getEconomyUnits() <= 0)
        {
            for (const RecruitedAllyCombatSupport& ally : allies)
                RecruitedAllyConditionSystem::recordCombatStrain(player, ally, false);
            persistRecruitedAllyVitals(player, allies, "combat_sans_or");
            return reward;
        }

        const int playerShare = RecruitedAllyCombatRoster::normalizeShares(allies);
        const int weekIndex = std::max(0, player.getWorldDaysElapsed() / 7);
        std::vector<std::string> lines;
        lines.push_back("Récompense de groupe : " + Money::formatEconomyUnits(reward.getEconomyUnits()) + " et " + std::to_string(reward.getExperience()) + " XP.");
        lines.push_back("Part du chef : " + std::to_string(playerShare) + "%. Le joueur garde la plus grosse part, même avec plusieurs alliés.");
        lines.insert(lines.end(), duoExperienceLines.begin(), duoExperienceLines.end());
        for (const RecruitedAllyCombatSupport& ally : allies)
        {
            if (ally.temporaryNoReward)
            {
                lines.push_back("- " + ally.name + " : soutien municipal temporaire, aucune part de récompense prélevée.");
                continue;
            }
            const int economyUnits = std::max(0, (reward.getEconomyUnits() * ally.normalizedShare) / 100);
            const int activityScore = ally.damageDealt + ally.healingDone + ally.supportActions * 8 + ally.finishBlows * 15 + ally.turnsTaken * 3;
            const int xp = std::max(0, (reward.getExperience() * std::max(5, activityScore)) / std::max(100, activityScore + player.getLevel() * 8));
            if (economyUnits > 0)
            {
                player.recordCanonicalEvent("recrues_equipees_semaines", ally.name + ":semaine_" + std::to_string(weekIndex), ally.name + " a été équipé cette semaine", 1);
                player.recordCanonicalEvent("parts_or_recrues", ally.name + ":semaine_" + std::to_string(weekIndex), ally.name + " reçoit une part de combat réel", economyUnits);
            }
            if (xp > 0)
            {
                player.recordCanonicalEvent("xp_recrues", ally.name, ally.name + " gagne de l'expérience de combat réel", xp);
            }
            player.recordCanonicalEvent("participation_recrues", ally.name, ally.name + " participe au combat réel", std::max(1, ally.turnsTaken));
            RecruitedAllyConditionSystem::recordCombatStrain(player, ally, false);
            persistRecruitedAllyVitals(player, ally, "combat_recompense");
            lines.push_back("- " + ally.name + " : " + Money::formatEconomyUnits(economyUnits) + " (" + std::to_string(ally.normalizedShare) + "%), " + std::to_string(xp) + " XP, dégâts " + std::to_string(ally.damageDealt) + ", soutien " + std::to_string(ally.healingDone) + ", actions utiles " + std::to_string(ally.supportActions) + ", finitions " + std::to_string(ally.finishBlows) + ".");
        }
        lines.push_back("Le salaire hebdo pourra baisser seulement si la recrue était équipée ET si ces parts couvrent son salaire.");
        MessageScreen::show("PARTAGE AVEC RECRUES", "combat.pve.recruited_allies.reward." + contextId, lines, false);
        return reward.getModified(100, playerShare);
    }

}

void MonsterPveMode::run(
    Player& player,
    Random& random,
    DifficultyMode difficulty,
    DeathRuleMode deathRule
)
{
    player.resetEscapeOpeningProgress();
    Console::clear();

    MenuScreen encounterScreen("RENCONTRE PVE", "combat.pve.encounter_type");
    encounterScreen.addLine("Choisis le type de rencontre PvE.");
    encounterScreen.addOption(
        1,
        "Vague de monstres",
        "Une file d'ennemis classiques, avec maximum trois ennemis actifs.",
        true,
        "pve.encounter.wave"
    );
    encounterScreen.addOption(
        2,
        "Groupe d'aventuriers aléatoire",
        "Humains, semi-humains ou groupe spécial. Normalement pas un combat à mort, sauf cas dangereux.",
        true,
        "pve.encounter.adventurers"
    );
    encounterScreen.addBackOption("Retour", "pve.encounter.back");

    int encounterChoice = TerminalInterface::askMenuChoiceFromOptions(
        encounterScreen,
        "Veuillez entrer 0, 1 ou 2."
    );
    Console::clear();

    if (encounterChoice == 0)
    {
        return;
    }

    player.clearAllCombatStatuses();
    player.recordCombatStarted();
    player.getQuestLog().expireOverdueQuests(player.getWorldDaysElapsed());

    const LunarMoonType activeMoon = LunarCycleSystem::activeMoonFor(player);
    if (activeMoon != LunarMoonType::None)
    {
        LunarCycleSystem::recordLunarNightParticipation(player);
        MessageScreen::show(
            "CYCLE LUNAIRE NOCTURNE",
            "combat.pve.lunar_moon",
            LunarCycleSystem::detailedEffectLines(activeMoon),
            false
        );
    }

    // Garde RAII pour la Lune Verte (+12% PV max & actuels proportionnels pendant le combat, dissipé proprement après).
    struct GreenMoonHpGuard
    {
        Player& target;
        int addedMaxHp = 0;
        explicit GreenMoonHpGuard(Player& p, bool active) : target(p)
        {
            if (active)
            {
                addedMaxHp = std::max(10, (std::max(1, target.getMaxHp()) * 12 + 50) / 100);
                target.adjustMaxHpProportional(addedMaxHp);
            }
        }
        ~GreenMoonHpGuard()
        {
            if (addedMaxHp > 0)
            {
                target.adjustMaxHpProportional(-addedMaxHp);
            }
        }
    };
    GreenMoonHpGuard greenMoonHpGuard(player, activeMoon == LunarMoonType::SapGreen);

    EnemyCombatQueue wave;

    if (encounterChoice == 2)
    {
        AdventurerGroupEncounter::displayGroupEncounterIntroduction();
        wave = AdventurerGroupEncounter::createRandomGroupForPlayer(player, random);
    }
    else
    {
        WaveCombatSystem::displayWaveIntroduction();
        wave = WaveCombatSystem::createWaveForPlayer(player, random, difficulty);
        maybeAppendReturningRival(player, wave, random);
    }

    WaveCombatSystem::displayFrontLineArrival(wave);
    PveWaveNarrativeSupport::recordWaveEncountersInBestiary(wave);
    PveWaveNarrativeSupport::recordWaveEncountersInJournal(player, wave);
    EncounterDialogueSystem::display(player, wave, random, "pve.encounter");
    TemporaryAdventurerSupport temporaryAdventurerSupport = maybeTriggerRareAdventurerCombatAid(player, wave, random);

    CombatGroup enemyFrontPreview = CombatGroupBuilder::buildSideFromWave(
        wave,
        CombatSide::EnemySide
    );

    CombatGroupBuilder::displayGroup(
        enemyFrontPreview,
        "LIGNE ENNEMIE ACTIVE"
    );

    std::vector<Summon> playerSummons = SummonCombatSystem::createInitialSummonsFor(player);
    SummonCombatSystem::displaySummonArrival(player, playerSummons);

    CombatGroup playerGroupPreview = CombatGroupBuilder::buildSideFromEntityAndSummons(
        player,
        playerSummons,
        CombatSide::PlayerSide,
        CombatUnitKind::MainFighter
    );

    CombatGroupBuilder::displayGroup(
        playerGroupPreview,
        "GROUPE DU JOUEUR"
    );

    std::vector<RecruitedAllyCombatSupport> recruitedAllies = collectActiveRecruitedAllies(player);
    std::vector<RecruitedAllyCombatSupport> reserveRecruitedAllies = collectReserveRecruitedAllies(player);
    RecruitedAllyOrderState recruitedAllyOrders;
    const bool employerMissionTeam = usesEmployerTeam(recruitedAllies);
    EmployerTacticalOrder employerTacticalOrder;
    EmployerOrderCombatReview employerOrderReview;
    if (employerMissionTeam)
    {
        employerTacticalOrder = issueEmployerTacticalOrder(
            player, wave, recruitedAllies, reserveRecruitedAllies, random, "pve_standard");
        applyEmployerTacticalOrderToAllies(employerTacticalOrder, wave, recruitedAllyOrders);
    }
    displayRecruitedAllyCombatStart(player, recruitedAllies);

    CombatRoleActionSystem::displayRoleIdentity(player);

    SummonControlMode playerSummonControlMode =
        SummonCombatSystem::askPlayerSummonControlMode(player, playerSummons);

    bool escapeSucceeded = false;
    int initialPlayerHp = player.getHp();
    int combatTurnCount = 0;
    player.beginChallengeCombatTracking();

    const bool playerStartsEmployerCombatInReserve = employerMissionTeam
        && EmployerTeamDisciplineSystem::playerStartsInReserve(player);
    if (playerStartsEmployerCombatInReserve)
    {
        const EmployerReserveObservationOutcome reserveOutcome = resolveEmployerReserveObservation(
            player, wave, random, difficulty, recruitedAllies, reserveRecruitedAllies, recruitedAllyOrders, employerTacticalOrder, "pve_standard");
        if (reserveOutcome == EmployerReserveObservationOutcome::TeamWonBeforePlayerEntry)
        {
            player.finishChallengeCombatTracking(false, false, defeatedWaveContainedElite(wave), wave.getDefeatedEnemyCount());
            PveWaveNarrativeSupport::displaySpecialDefeatDialogues(wave);
            return;
        }
    }

    CombatResumeSystem::CombatLockGuard combatResumeLock;

    while (!player.isDead() && wave.hasEnemiesLeft() && !escapeSucceeded)
    {
        CombatResumeSystem::saveWaveCheckpoint(
            player,
            wave,
            combatTurnCount,
            initialPlayerHp,
            PendingCombatKind::PveWave,
            "Combat PvE (vague)"
        );
        int aliveAlliesForTurn = 0;
        for (const auto& ally : recruitedAllies)
        {
            if (ally.currentHp > 0) ++aliveAlliesForTurn;
        }
        DndSystem::CombatPartyContextGuard partyContextGuard(aliveAlliesForTurn);
        if (employerMissionTeam && wave.hasActiveEnemies())
        {
            applyEmployerTacticalOrderToAllies(employerTacticalOrder, wave, recruitedAllyOrders);
            playRecruitedAllyCombatTurns(
                player, wave, random, recruitedAllies, reserveRecruitedAllies, recruitedAllyOrders, AllyTurnPhase::LeaderOnly);
        }

        bool playerTurnFinished = false;
        bool leaderRotationLockedForTurn = false;

        while (!playerTurnFinished
            && !player.isDead()
            && wave.hasEnemiesLeft()
            && !escapeSucceeded)
        {
            displayWaveCombatSnapshot(
                player,
                wave,
                playerSummons,
                "ÉTAT DU COMBAT",
                "Tour du joueur",
                combatTurnCount + 1
            );

            auto openOrders = [&]() -> bool {
                return openTeamOrdersMenu(player, wave, recruitedAllies, reserveRecruitedAllies, recruitedAllyOrders, random, leaderRotationLockedForTurn);
            };

            auto observeAction = [&](const PlayerWaveObservedAction& observedAction) {
                if (!employerMissionTeam) return;
                observeEmployerPlayerAction(
                    player, employerTacticalOrder, employerOrderReview,
                    recruitedAllies, reserveRecruitedAllies, wave, observedAction, escapeSucceeded,
                    "pve_standard", combatTurnCount + 1);
            };

            playerTurnFinished = PlayerWaveCombatTurn::play(
                player,
                wave,
                random,
                escapeSucceeded,
                difficulty,
                !recruitedAllies.empty(),
                openOrders,
                observeAction
            );

            if (playerTurnFinished)
            {
                ++combatTurnCount;
                player.reduceClassSkillCooldown();
            }

            if (!playerTurnFinished && !escapeSucceeded)
            {
                MessageScreen::show(
                    "ACTION NON CONSOMMÉE",
                    "combat.pve.turn.not_consumed",
                    {"Ton tour n'est pas encore consommé."},
                    true
                );
            }
        }

        if (playerTurnFinished && !escapeSucceeded && !player.isDead())
        {
            showCombatPhaseGate(
                "FIN DU TOUR JOUEUR",
                "combat.pve.phase.player_resolved",
                {"Action du joueur résolue.", "Le combat continue."}
            );
        }

        if (!player.isDead()
            && wave.hasEnemiesLeft()
            && !escapeSucceeded
            && SummonCombatSystem::hasActiveSummons(playerSummons))
        {
            showCombatPhaseGate(
                "TOUR DES INVOCATIONS ALLIÉES",
                "combat.pve.phase.player_summons",
                {"Les invocations alliées encore liées agissent séparément du joueur."}
            );
            SummonCombatSystem::playPlayerSummonTurnsAgainstWave(
                playerSummons,
                wave,
                random,
                playerSummonControlMode
            );
        }

        if (!player.isDead() && wave.hasEnemiesLeft() && !escapeSucceeded)
        {
            playBobMauriceAlliedTurn(player, wave, random);
        }

        if (!player.isDead() && wave.hasEnemiesLeft() && !escapeSucceeded)
        {
            playTemporaryAdventurerSupportTurn(player, wave, random, temporaryAdventurerSupport);
        }

        if (!player.isDead() && wave.hasEnemiesLeft() && !escapeSucceeded)
        {
            playRecruitedAllyCombatTurns(
                player,
                wave,
                random,
                recruitedAllies,
                reserveRecruitedAllies,
                recruitedAllyOrders,
                employerMissionTeam ? AllyTurnPhase::NonLeaderOnly : AllyTurnPhase::All
            );
        }

        if (!player.isDead() && wave.hasEnemiesLeft() && !escapeSucceeded)
        {
            showCombatPhaseGate(
                "TOUR DES ENNEMIS VIVANTS",
                "combat.pve.phase.enemies",
                {"Les ennemis actifs agissent maintenant, un groupe après l'autre."}
            );
            const int playerHpBeforeEnemyTurn = player.getHp();
            MonsterWaveCombatTurn::playMonsterTurns(
                player,
                wave,
                playerSummons,
                random,
                countLivingEscapeBlockers(player, recruitedAllies, reserveRecruitedAllies, playerSummons)
            );
            resolveRecruitedAllyInjuriesAfterEnemyTurn(player, wave, recruitedAllies, recruitedAllyOrders, random, difficulty, playerHpBeforeEnemyTurn);
            advanceRecruitedAllyRecoveryAfterEnemyResponse(recruitedAllyOrders);

            displayWaveCombatSnapshot(
                player,
                wave,
                playerSummons,
                "ÉTAT DU COMBAT",
                "Après la riposte ennemie",
                combatTurnCount,
                true
            );
        }
    }

    if (escapeSucceeded)
    {
        player.finishChallengeCombatTracking(false, false, false, wave.getDefeatedEnemyCount());
        showPostCombatRouteScreen(
            "FUITE RÉUSSIE",
            "combat.pve.escape.success",
            {
                "Résultat : fuite validée",
                "Route : combat PvE",
                "Tours joués : " + std::to_string(combatTurnCount),
                "Ennemis vaincus : " + std::to_string(wave.getDefeatedEnemyCount()),
                "Récompense : partielle, basée seulement sur ce qui s'est réellement passé",
                "Conséquence : aucune mort enregistrée"
            }
        );

        CombatReward reward = CombatRewardSystem::calculatePlayerEscapeReward(
            wave,
            difficulty
        );

        reward = splitCombatRewardWithRecruitedAllies(player, reward, recruitedAllies, "escape");

        CombatRewardSystem::displayPartialReward(
            reward,
            "Fuite réussie : les récompenses sont calculées selon la difficulté, les ennemis vaincus, et les ennemis encore en vie déjà blessés."
        );

        CombatRewardSystem::giveRewardToPlayer(player, reward);
        player.recordEscape();
        player.recordEnemyKills(wave.getDefeatedEnemyCount());
        PveWaveNarrativeSupport::recordWaveKillsInBestiary(wave);
        PveWaveNarrativeSupport::recordWaveKillsInJournal(player, wave);
        if (employerMissionTeam)
        {
            finalizeEmployerOrderReview(player, employerTacticalOrder, employerOrderReview, "pve_standard_escape", true);
        }

        return;
    }

    if (player.isDead())
    {
        player.finishChallengeCombatTracking(false, false, false, wave.getDefeatedEnemyCount());
        if (employerMissionTeam)
        {
            finalizeEmployerOrderReview(player, employerTacticalOrder, employerOrderReview, "pve_standard_defeat", false);
        }
        showPostCombatRouteScreen(
            "DÉFAITE",
            "combat.pve.defeat",
            {
                "Résultat : défaite",
                "Route : combat PvE",
                "Personnage : " + player.getName(),
                "Tours joués : " + std::to_string(combatTurnCount),
                "Ennemis vaincus avant chute : " + std::to_string(wave.getDefeatedEnemyCount()),
                "Mort : enregistrée selon la difficulté",
                "Action suivante : application de la règle de mort"
            }
        );

        player.recordDefeat();

        const PlayerDeathImmediateResolution immediateDeath = PlayerDeathResolver::resolveImmediate(player, "pve_standard");
        if (immediateDeath.handled)
        {
            showPostCombatRouteScreen("SACRIFICE D'HESTIA", "combat.pve.hestia_sacrifice", immediateDeath.lines);
            return;
        }

        std::string highestEnemyName = "Vague ennemie";
        int highestEnemyLevel = 0;
        for (int ei = 0; ei < wave.getActiveEnemyCount(); ++ei)
        {
            const Monster& activeEnemy = wave.getActiveEnemy(ei);
            if (!activeEnemy.isDead() && activeEnemy.getLevel() >= highestEnemyLevel)
            {
                highestEnemyLevel = activeEnemy.getLevel();
                highestEnemyName = activeEnemy.getName();
            }
        }

        if (DifficultyRules::isPermanentDeath(difficulty, deathRule))
        {
            if (!recruitedAllies.empty() || !reserveRecruitedAllies.empty())
            {
                // En mort définitive, on ne fige pas les sauveteurs au moment exact de la chute :
                // l'équipe doit d'abord survivre à la fin du combat ou réussir l'extraction.
                // Un soigneur tombé pendant cette simulation ne peut donc plus fournir son bonus.
                simulateRecruitedAlliesAfterPlayerDown(
                    player, wave, random, difficulty, recruitedAllies, reserveRecruitedAllies, recruitedAllyOrders,
                    "pve_standard_lethal");
            }
            if (tryLethalTeamRescueAndDisplay(player, recruitedAllies, reserveRecruitedAllies, random, "pve_standard"))
            {
                return;
            }
            if (tryFirstLethalSpiritResistanceAndDisplay(player, random, "pve_standard"))
            {
                std::vector<std::string> scarLines;
                if (LegacyAndScarSystem::maybeRecordScar(player, ScarTrigger::LethalSpiritSurvival, highestEnemyLevel, highestEnemyName, scarLines))
                {
                    MessageScreen::show("CICATRICE DU SEUIL", "combat.pve.scar.lethal_threshold", scarLines, false);
                }
                return;
            }
            if (BlessingSystem::tryTriggerLethalSurvival(player))
            {
                DeathPenaltySystem::displayLethalSurvivalAnomaly();
                return;
            }
            LegacyAndScarSystem::recordLastFatalContext(player, "Chute en combat PvE", highestEnemyName, "Combat sur le terrain");
            player.recordDeath(true);
            DeathPenaltySystem::displayLethalDeathCorruption();
            return;
        }

        const CombatReward rewardAtPlayerDown = CombatRewardSystem::calculatePlayerEscapeReward(wave, difficulty);
        const bool hadTeamAtPlayerDown = !recruitedAllies.empty() || !reserveRecruitedAllies.empty();
        RecruitedAllyPostKoOutcome postKoOutcome;
        if (hadTeamAtPlayerDown)
        {
            postKoOutcome = simulateRecruitedAlliesAfterPlayerDown(
                player, wave, random, difficulty, recruitedAllies, reserveRecruitedAllies, recruitedAllyOrders, "pve_standard");
        }
        const bool rescuedByTeam = postKoOutcome.teamRecoveredPlayer;
        const CombatReward postKoGroupReward = postKoOutcome.teamFinishedFight
            ? CombatRewardSystem::calculateWaveReward(wave, difficulty)
            : rewardAtPlayerDown;
        const int owedEconomyUnits = rescuedByTeam
            ? settlePostKoGroupEconomy(player, postKoGroupReward, postKoOutcome.participants, "pve_standard")
            : 0;
        const RecruitedAllyLootTransportPlan postKoLootPlan = (rescuedByTeam && postKoOutcome.teamFinishedFight)
            ? RecruitedAllyAftermathSystem::buildLootTransportPlan(
                postKoOutcome.participants, wave.getDefeatedEnemyCount(), true)
            : RecruitedAllyLootTransportPlan{};

        player.recordDeath();
        DeathPenaltyResult deathPenalty = DeathPenaltySystem::applyNonLethalDeathPenalty(
            player,
            difficulty,
            random
        );

        DeathPenaltySystem::displayNonLethalDeathPenalty(deathPenalty);
        {
            std::vector<std::string> scarLines;
            if (LegacyAndScarSystem::maybeRecordScar(player, ScarTrigger::NonLethalDefeat, highestEnemyLevel, highestEnemyName, scarLines))
            {
                MessageScreen::show("CICATRICE DE COMBAT", "combat.pve.scar.non_lethal", scarLines, false);
            }
        }
        resolvePlayerInfirmaryTransferAfterNonLethalDeath(
            player,
            difficulty,
            random,
            rescuedByTeam,
            postKoOutcome,
            owedEconomyUnits,
            postKoOutcome.participants,
            "pve_standard"
        );
        if (postKoOutcome.teamFinishedFight)
        {
            LootGenerator::givePostKoRecoveredWaveLoot(
                player, wave, random, difficulty,
                postKoLootPlan.availableLootCarryUnits,
                "pve_standard",
                "secteur de combat autour de " + player.getCurrentCityId());
        }

        PveWaveNarrativeSupport::displaySpecialVictoryDialogues(wave);

        player.reviveWithHealthPercentage(
            DifficultyRules::getNonLethalRespawnHealthPercentage(difficulty)
        );

        showPostCombatRouteScreen(
            "RETOUR À LA VIE",
            "combat.pve.revive",
            {
                "Résultat : personnage restauré",
                "Personnage : " + player.getName(),
                "PV après retour : " + std::to_string(player.getHp()) + "/" + std::to_string(player.getMaxHp()),
                "Difficulté : mort non définitive",
                "Conséquence : pénalité de mort déjà appliquée",
                "Note : tu as survécu, mais la mort a laissé sa trace"
            }
        );

        return;
    }

    player.finishChallengeCombatTracking(
        true,
        false,
        defeatedWaveContainedElite(wave),
        wave.getDefeatedEnemyCount()
    );

    PveWaveNarrativeSupport::displaySpecialDefeatDialogues(wave);

    showPostCombatRouteScreen(
        "VICTOIRE PVE",
        "combat.pve.victory",
        {
            "Résultat : victoire",
            "Route : combat PvE",
            "Personnage : " + player.getName(),
            "Tours joués : " + std::to_string(combatTurnCount),
            "Ennemis vaincus : " + std::to_string(wave.getDefeatedEnemyCount()),
            "Action suivante : récompenses complètes puis butin"
        }
    );

    CombatReward reward = CombatRewardSystem::calculateWaveReward(
        wave,
        difficulty,
        player,
        initialPlayerHp,
        combatTurnCount,
        random
    );

    if (activeMoon != LunarMoonType::None)
    {
        bool jackpotDouble = false;
        const int lunarRewardPct = LunarCycleSystem::rewardMultiplierPercent(player, random, jackpotDouble);
        if (lunarRewardPct > 100)
        {
            reward = reward.getPercentage(lunarRewardPct);
            if (activeMoon == LunarMoonType::BloodRed && jackpotDouble)
            {
                player.grantTitle("Bain de sang rentable");
            }
            MessageScreen::show(
                "BONUS DE RÉCOMPENSE LUNAIRE",
                "combat.pve.lunar_reward",
                {
                    LunarCycleSystem::moonName(activeMoon) + " (" + LunarCycleSystem::moonColorLabel(activeMoon) + ") : récompenses de victoire multipliées ("
                        + std::to_string(lunarRewardPct) + "%" + (jackpotDouble ? " — JACKPOT x2 !" : "") + ")."
                },
                false
            );
        }
    }

    reward = splitCombatRewardWithRecruitedAllies(player, reward, recruitedAllies, "victory");
    if (player.getLevel() >= Player::MAX_LEVEL)
    {
        reward = CombatReward(0, reward.getEconomyUnits());
    }
    CombatRewardSystem::displayReward(reward);
    CombatRewardSystem::giveRewardToPlayer(player, reward);
    player.grantTitle("C'était un raccourci, promis");
    player.recordVictory();
    player.recordEnemyKills(wave.getDefeatedEnemyCount());
    if (wave.getReinforcementCallCount() >= 2)
    {
        player.grantTitle("Amenez toute la famille tant que vous y êtes !");
    }
    if (wave.getReinforcementCallCount() >= 3)
    {
        player.grantTitle("Ils étaient combien déjà ?");
    }
    if (wave.getDefeatedEnemyCount() >= 8)
    {
        player.grantTitle("Vague interminable ? Même pas peur");
    }
    if (combatTurnCount <= 1)
    {
        for (int i = 0; i < wave.getDefeatedEnemyCount(); ++i)
        {
            if (wave.getDefeatedEnemy(i).getLevel() >= player.getLevel())
            {
                player.grantTitle("Bonjour, au revoir");
                break;
            }
        }
    }
    if (wave.didBreakEliteLeaderAura())
    {
        player.grantTitle("Couper la tête de la meute");
    }
    for (int i = 0; i < wave.getDefeatedEnemyCount(); ++i)
    {
        if (wave.getDefeatedEnemy(i).getName().rfind("Esprit de ", 0) == 0)
        {
            player.grantTitle("Visiteur d'outre-biome");
            break;
        }
    }
    if (player.getMana() == 0 && player.getMaxMana() > 0)
    {
        player.grantTitle("Mage en panne sèche");
    }
    if (!player.hasEquippedArmor() && wave.getDefeatedEnemyCount() > 0 && player.getLevel() >= 10)
    {
        player.grantTitle("Pas besoin d'armure, j'esquive");
    }
    if (player.getHp() == 1)
    {
        player.grantTitle("Il m'en restait largement assez (1 PV)");
    }
    if (combatTurnCount >= 15)
    {
        player.grantTitle("Combat d'usure assumé (bon c'est long là quand même...)");
    }
    if (!player.hasEquippedWeapon()
        || player.getEquippedWeapon().getType() == WeaponType::BareHands
        || player.getEquippedWeapon().isBroken())
    {
        player.grantTitle("Mon arme ? Mes phalanges.");
    }
    {
        int activeStatusCount = 0;
        if (player.hasBurning()) ++activeStatusCount;
        if (player.hasPoison()) ++activeStatusCount;
        if (player.hasBleeding()) ++activeStatusCount;
        if (player.hasFrost()) ++activeStatusCount;
        if (player.hasShock()) ++activeStatusCount;
        if (activeStatusCount >= 2)
        {
            player.grantTitle("Je saignerai après le combat");
        }
    }
    PveWaveNarrativeSupport::recordWaveKillsInBestiary(wave);
    PveWaveNarrativeSupport::recordWaveKillsInJournal(player, wave);
    LootGenerator::giveDefeatedWaveLoot(player, wave, random, difficulty);
    maybeTriggerRareScavengerAfterCombat(player, random, "pve_standard");
    if (employerMissionTeam)
    {
        finalizeEmployerOrderReview(player, employerTacticalOrder, employerOrderReview, "pve_standard_victory", true);
    }

    int evolvedKilled = countDefeatedEvolvedMonsters(wave);
    if (evolvedKilled > 0)
    {
        int updated = player.getQuestLog().progressCombatQuestsByFamily(evolvedKilled, "Créature évoluée");
        if (updated > 0)
        {
            MessageScreen::show(
                "PROGRESSION BESTIAIRE",
                "combat.pve.evolved_quest.progress",
                {"Le bestiaire et les quêtes liées aux créatures évoluées progressent."},
                false
            );
        }
    }
}


bool MonsterPveMode::runExplorationWave(
    Player& player,
    Random& random,
    DifficultyMode difficulty,
    DeathRuleMode deathRule,
    const std::vector<Monster>& monsters,
    const std::string& title,
    bool friendlyTrial,
    bool municipalGuardSupport,
    int authorityRewardPercent,
    int authorizedLootPercent,
    int startingTurnCount,
    PendingCombatKind checkpointKind
)
{
    player.resetEscapeOpeningProgress();
    Console::clear();

    EnemyCombatQueue wave;
    for (const Monster& monster : monsters)
    {
        wave.addWaitingEnemy(monster);
    }
    wave.initializeFrontLine();

    MessageScreen::show(
        "ÉVÉNEMENT D'EXPLORATION",
        "exploration.wave.intro",
        {
            title,
            "La rencontre se referme autour de toi : il faut tenir la ligne."
        },
        false
    );

    WaveCombatSystem::displayFrontLineArrival(wave);
    PveWaveNarrativeSupport::recordWaveEncountersInBestiary(wave);
    PveWaveNarrativeSupport::recordWaveEncountersInJournal(player, wave);
    EncounterDialogueSystem::display(player, wave, random, "exploration.wave");

    CombatGroup enemyFrontPreview = CombatGroupBuilder::buildSideFromWave(
        wave,
        CombatSide::EnemySide
    );

    CombatGroupBuilder::displayGroup(
        enemyFrontPreview,
        "LIGNE ENNEMIE ACTIVE"
    );

    std::vector<Summon> playerSummons = SummonCombatSystem::createInitialSummonsFor(player);
    SummonCombatSystem::displaySummonArrival(player, playerSummons);

    CombatGroup playerGroupPreview = CombatGroupBuilder::buildSideFromEntityAndSummons(
        player,
        playerSummons,
        CombatSide::PlayerSide,
        CombatUnitKind::MainFighter
    );

    CombatGroupBuilder::displayGroup(
        playerGroupPreview,
        "GROUPE DU JOUEUR"
    );

    std::vector<RecruitedAllyCombatSupport> recruitedAllies = collectActiveRecruitedAllies(player);
    std::vector<RecruitedAllyCombatSupport> reserveRecruitedAllies = collectReserveRecruitedAllies(player);
    bool municipalGuardJoined = false;
    if (municipalGuardSupport
        && recruitedAllies.size() + reserveRecruitedAllies.size() < static_cast<std::size_t>(RecruitedAllyCombatRoster::MaxRecruitedTeamMembers))
    {
        RecruitedAllyCombatSupport guard;
        guard.name = "Garde municipal";
        guard.race = "Humain";
        guard.job = "gardien municipal";
        guard.trait = "discipliné, protège le coffre sans demander de part";
        guard.motivation = "défense de la ville";
        guard.recruitedLevel = std::max(1, player.getLevel());
        guard.estimatedLevel = std::max(1, player.getLevel());
        guard.currentRankIndex = std::clamp(player.getLevel() / 18, 0, 5);
        guard.requestedShare = 0;
        guard.maxHp = std::max(80, 70 + player.getLevel() * 5);
        guard.currentHp = guard.maxHp;
        guard.healingPotionCharges = 1;
        guard.weaponQuality = std::clamp(2 + player.getLevel() / 20, 2, 8);
        guard.armorQuality = std::clamp(2 + player.getLevel() / 18, 2, 8);
        guard.temporaryNoReward = true;
        if (recruitedAllies.size() < static_cast<std::size_t>(RecruitedAllyCombatRoster::MaxActiveRecruitsWithPlayer)) recruitedAllies.push_back(guard);
        else reserveRecruitedAllies.push_back(guard);
        municipalGuardJoined = true;
    }
    RecruitedAllyOrderState recruitedAllyOrders;
    const bool employerMissionTeam = usesEmployerTeam(recruitedAllies);
    EmployerTacticalOrder employerTacticalOrder;
    EmployerOrderCombatReview employerOrderReview;
    if (employerMissionTeam)
    {
        employerTacticalOrder = issueEmployerTacticalOrder(
            player, wave, recruitedAllies, reserveRecruitedAllies, random, "exploration_wave");
        applyEmployerTacticalOrderToAllies(employerTacticalOrder, wave, recruitedAllyOrders);
    }
    displayRecruitedAllyCombatStart(player, recruitedAllies);

    CombatRoleActionSystem::displayRoleIdentity(player);

    SummonControlMode playerSummonControlMode =
        SummonCombatSystem::askPlayerSummonControlMode(player, playerSummons);

    bool escapeSucceeded = false;
    int initialPlayerHp = player.getHp();
    int combatTurnCount = std::max(0, startingTurnCount);
    player.beginChallengeCombatTracking();

    const bool playerStartsEmployerExplorationInReserve = employerMissionTeam
        && EmployerTeamDisciplineSystem::playerStartsInReserve(player);
    if (playerStartsEmployerExplorationInReserve)
    {
        const EmployerReserveObservationOutcome reserveOutcome = resolveEmployerReserveObservation(
            player, wave, random, difficulty, recruitedAllies, reserveRecruitedAllies, recruitedAllyOrders, employerTacticalOrder, "exploration_wave");
        if (reserveOutcome == EmployerReserveObservationOutcome::TeamWonBeforePlayerEntry)
        {
            player.finishChallengeCombatTracking(false, false, defeatedWaveContainedElite(wave), wave.getDefeatedEnemyCount());
            PveWaveNarrativeSupport::displaySpecialDefeatDialogues(wave);
            return true;
        }
    }

    CombatResumeSystem::CombatLockGuard combatResumeLock;

    while (!player.isDead() && wave.hasEnemiesLeft() && !escapeSucceeded)
    {
        CombatResumeSystem::saveWaveCheckpoint(
            player,
            wave,
            combatTurnCount,
            initialPlayerHp,
            checkpointKind,
            title,
            friendlyTrial,
            municipalGuardSupport,
            authorityRewardPercent,
            authorizedLootPercent
        );
        int aliveAlliesForTurn = 0;
        for (const auto& ally : recruitedAllies)
        {
            if (ally.currentHp > 0) ++aliveAlliesForTurn;
        }
        DndSystem::CombatPartyContextGuard partyContextGuard(aliveAlliesForTurn);
        if (employerMissionTeam && wave.hasActiveEnemies())
        {
            applyEmployerTacticalOrderToAllies(employerTacticalOrder, wave, recruitedAllyOrders);
            playRecruitedAllyCombatTurns(
                player, wave, random, recruitedAllies, reserveRecruitedAllies, recruitedAllyOrders, AllyTurnPhase::LeaderOnly);
        }

        bool playerTurnFinished = false;
        bool leaderRotationLockedForTurn = false;

        while (!playerTurnFinished
            && !player.isDead()
            && wave.hasEnemiesLeft()
            && !escapeSucceeded)
        {
            displayWaveCombatSnapshot(
                player,
                wave,
                playerSummons,
                "ÉTAT DE L'ÉVÉNEMENT",
                "Tour du joueur",
                combatTurnCount + 1
            );

            auto openOrders = [&]() -> bool {
                return openTeamOrdersMenu(player, wave, recruitedAllies, reserveRecruitedAllies, recruitedAllyOrders, random, leaderRotationLockedForTurn);
            };

            auto observeAction = [&](const PlayerWaveObservedAction& observedAction) {
                if (!employerMissionTeam) return;
                observeEmployerPlayerAction(
                    player, employerTacticalOrder, employerOrderReview,
                    recruitedAllies, reserveRecruitedAllies, wave, observedAction, escapeSucceeded,
                    "exploration_wave", combatTurnCount + 1);
            };

            playerTurnFinished = PlayerWaveCombatTurn::play(
                player,
                wave,
                random,
                escapeSucceeded,
                difficulty,
                !recruitedAllies.empty(),
                openOrders,
                observeAction
            );

            if (playerTurnFinished)
            {
                ++combatTurnCount;
                player.reduceClassSkillCooldown();
            }

            if (!playerTurnFinished && !escapeSucceeded)
            {
                MessageScreen::show(
                    "ACTION NON CONSOMMÉE",
                    "exploration.wave.turn.not_consumed",
                    {"Ton tour n'est pas encore consommé."},
                    true
                );
            }
        }

        if (playerTurnFinished && !escapeSucceeded && !player.isDead())
        {
            showCombatPhaseGate(
                "FIN DU TOUR JOUEUR",
                "exploration.wave.phase.player_resolved",
                {"Action du joueur résolue.", "Le combat continue."}
            );
        }

        if (!player.isDead()
            && wave.hasEnemiesLeft()
            && !escapeSucceeded
            && SummonCombatSystem::hasActiveSummons(playerSummons))
        {
            showCombatPhaseGate(
                "TOUR DES INVOCATIONS ALLIÉES",
                "exploration.wave.phase.player_summons",
                {"Les invocations alliées encore liées agissent avant les ennemis de l'événement."}
            );
            SummonCombatSystem::playPlayerSummonTurnsAgainstWave(
                playerSummons,
                wave,
                random,
                playerSummonControlMode
            );
        }

        if (!player.isDead() && wave.hasEnemiesLeft() && !escapeSucceeded)
        {
            playBobMauriceAlliedTurn(player, wave, random);
        }

        if (!player.isDead() && wave.hasEnemiesLeft() && !escapeSucceeded)
        {
            playRecruitedAllyCombatTurns(
                player,
                wave,
                random,
                recruitedAllies,
                reserveRecruitedAllies,
                recruitedAllyOrders,
                employerMissionTeam ? AllyTurnPhase::NonLeaderOnly : AllyTurnPhase::All
            );
        }

        if (!player.isDead() && wave.hasEnemiesLeft() && !escapeSucceeded)
        {
            showCombatPhaseGate(
                "TOUR DES ENNEMIS VIVANTS",
                "exploration.wave.phase.enemies",
                {"Les ennemis actifs de l'événement agissent maintenant."}
            );
            const int playerHpBeforeEnemyTurn = player.getHp();
            MonsterWaveCombatTurn::playMonsterTurns(
                player,
                wave,
                playerSummons,
                random,
                countLivingEscapeBlockers(player, recruitedAllies, reserveRecruitedAllies, playerSummons)
            );
            resolveRecruitedAllyInjuriesAfterEnemyTurn(player, wave, recruitedAllies, recruitedAllyOrders, random, difficulty, playerHpBeforeEnemyTurn);
            advanceRecruitedAllyRecoveryAfterEnemyResponse(recruitedAllyOrders);

            displayWaveCombatSnapshot(
                player,
                wave,
                playerSummons,
                "ÉTAT DE L'ÉVÉNEMENT",
                "Après la riposte ennemie",
                combatTurnCount,
                true
            );
        }
    }

    if (escapeSucceeded)
    {
        player.finishChallengeCombatTracking(false, false, false, wave.getDefeatedEnemyCount());
        if (employerMissionTeam)
        {
            finalizeEmployerOrderReview(player, employerTacticalOrder, employerOrderReview, "exploration_wave_escape", !friendlyTrial);
        }
        if (friendlyTrial)
        {
            showPostCombatRouteScreen(
                "ÉPREUVE ABANDONNÉE",
                "exploration.wave.friendly_trial.escape",
                {
                    "Résultat : défi amical abandonné",
                    "Aucune mort, pénalité ou statistique réelle n'est enregistrée.",
                    "Les objets des caisses restent dans le sous-inventaire temporaire et disparaissent avec l'épreuve."
                }
            );
            return false;
        }
        showPostCombatRouteScreen(
            "FUITE D'EXPLORATION",
            "exploration.wave.escape.success",
            {
                "Résultat : fuite d'événement",
                "Route : exploration",
                "Tours joués : " + std::to_string(combatTurnCount),
                "Ennemis vaincus : " + std::to_string(wave.getDefeatedEnemyCount()),
                "Récompense : partielle, actions réelles uniquement",
                "Conséquence : exploration interrompue proprement"
            }
        );

        CombatReward reward = CombatRewardSystem::calculatePlayerEscapeReward(
            wave,
            difficulty
        );

        reward = splitCombatRewardWithRecruitedAllies(player, reward, recruitedAllies, "exploration_escape");

        CombatRewardSystem::displayPartialReward(
            reward,
            "Fuite d'exploration : seules les actions réelles comptent."
        );

        CombatRewardSystem::giveRewardToPlayer(player, reward);
        player.recordEscape();
        player.recordEnemyKills(wave.getDefeatedEnemyCount());
        PveWaveNarrativeSupport::recordWaveKillsInBestiary(wave);
        PveWaveNarrativeSupport::recordWaveKillsInJournal(player, wave);
        return false;
    }

    if (player.isDead())
    {
        player.finishChallengeCombatTracking(false, false, false, wave.getDefeatedEnemyCount());
        if (employerMissionTeam)
        {
            finalizeEmployerOrderReview(player, employerTacticalOrder, employerOrderReview, "exploration_wave_defeat", false);
        }
        if (friendlyTrial)
        {
            showPostCombatRouteScreen(
                "DÉFAITE AMICALE",
                "exploration.wave.friendly_trial.defeat",
                {
                    "Résultat : personnage mis hors combat pendant l'épreuve",
                    "Cette chute n'est pas une mort et ne modifie ni les statistiques, ni l'équipement réel, ni les règles létales.",
                    "Le combat s'arrête avant toute pénalité."
                }
            );
            return false;
        }
        showPostCombatRouteScreen(
            "DÉFAITE D'EXPLORATION",
            "exploration.wave.defeat",
            {
                "Résultat : défaite d'événement",
                "Route : exploration",
                "Personnage : " + player.getName(),
                "Tours joués : " + std::to_string(combatTurnCount),
                "Ennemis vaincus avant chute : " + std::to_string(wave.getDefeatedEnemyCount()),
                "Mort : enregistrée selon la difficulté",
                "Action suivante : application de la règle de mort"
            }
        );

        player.recordDefeat();

        const PlayerDeathImmediateResolution immediateDeath = PlayerDeathResolver::resolveImmediate(player, "exploration_wave");
        if (immediateDeath.handled)
        {
            showPostCombatRouteScreen("SACRIFICE D'HESTIA", "exploration.wave.hestia_sacrifice", immediateDeath.lines);
            return false;
        }

        std::string highestEnemyName = "Embuscade d'exploration";
        int highestEnemyLevel = 0;
        for (int ei = 0; ei < wave.getActiveEnemyCount(); ++ei)
        {
            const Monster& activeEnemy = wave.getActiveEnemy(ei);
            if (!activeEnemy.isDead() && activeEnemy.getLevel() >= highestEnemyLevel)
            {
                highestEnemyLevel = activeEnemy.getLevel();
                highestEnemyName = activeEnemy.getName();
            }
        }

        if (DifficultyRules::isPermanentDeath(difficulty, deathRule))
        {
            if (!recruitedAllies.empty() || !reserveRecruitedAllies.empty())
            {
                simulateRecruitedAlliesAfterPlayerDown(
                    player, wave, random, difficulty, recruitedAllies, reserveRecruitedAllies, recruitedAllyOrders,
                    "exploration_wave_lethal");
            }
            if (tryLethalTeamRescueAndDisplay(player, recruitedAllies, reserveRecruitedAllies, random, "exploration_wave"))
            {
                return false;
            }
            if (tryFirstLethalSpiritResistanceAndDisplay(player, random, "exploration_wave"))
            {
                std::vector<std::string> scarLines;
                if (LegacyAndScarSystem::maybeRecordScar(player, ScarTrigger::LethalSpiritSurvival, highestEnemyLevel, highestEnemyName, scarLines))
                {
                    MessageScreen::show("CICATRICE DU SEUIL", "exploration.wave.scar.lethal_threshold", scarLines, false);
                }
                return false;
            }
            if (BlessingSystem::tryTriggerLethalSurvival(player))
            {
                DeathPenaltySystem::displayLethalSurvivalAnomaly();
                return false;
            }
            LegacyAndScarSystem::recordLastFatalContext(player, "Chute en exploration", highestEnemyName, "Vague d'exploration");
            player.recordDeath(true);
            DeathPenaltySystem::displayLethalDeathCorruption();
            return false;
        }

        const CombatReward rewardAtPlayerDown = CombatRewardSystem::calculatePlayerEscapeReward(wave, difficulty);
        const bool hadTeamAtPlayerDown = !recruitedAllies.empty() || !reserveRecruitedAllies.empty();
        RecruitedAllyPostKoOutcome postKoOutcome;
        if (hadTeamAtPlayerDown)
        {
            postKoOutcome = simulateRecruitedAlliesAfterPlayerDown(
                player, wave, random, difficulty, recruitedAllies, reserveRecruitedAllies, recruitedAllyOrders, "exploration_wave");
        }
        const bool rescuedByTeam = postKoOutcome.teamRecoveredPlayer;
        const CombatReward postKoGroupReward = postKoOutcome.teamFinishedFight
            ? CombatRewardSystem::calculateWaveReward(wave, difficulty)
            : rewardAtPlayerDown;
        const int owedEconomyUnits = rescuedByTeam
            ? settlePostKoGroupEconomy(player, postKoGroupReward, postKoOutcome.participants, "exploration_wave")
            : 0;
        const RecruitedAllyLootTransportPlan postKoLootPlan = (rescuedByTeam && postKoOutcome.teamFinishedFight)
            ? RecruitedAllyAftermathSystem::buildLootTransportPlan(
                postKoOutcome.participants, wave.getDefeatedEnemyCount(), true)
            : RecruitedAllyLootTransportPlan{};

        player.recordDeath();
        DeathPenaltyResult deathPenalty = DeathPenaltySystem::applyNonLethalDeathPenalty(
            player,
            difficulty,
            random
        );

        DeathPenaltySystem::displayNonLethalDeathPenalty(deathPenalty);
        {
            std::vector<std::string> scarLines;
            if (LegacyAndScarSystem::maybeRecordScar(player, ScarTrigger::NonLethalDefeat, highestEnemyLevel, highestEnemyName, scarLines))
            {
                MessageScreen::show("CICATRICE DE COMBAT", "combat.pve.scar.non_lethal", scarLines, false);
            }
        }
        resolvePlayerInfirmaryTransferAfterNonLethalDeath(
            player,
            difficulty,
            random,
            rescuedByTeam,
            postKoOutcome,
            owedEconomyUnits,
            postKoOutcome.participants,
            "exploration_wave"
        );
        if (postKoOutcome.teamFinishedFight)
        {
            LootGenerator::givePostKoRecoveredWaveLoot(
                player, wave, random, difficulty,
                postKoLootPlan.availableLootCarryUnits,
                "exploration_wave",
                title);
        }
        PveWaveNarrativeSupport::displaySpecialVictoryDialogues(wave);

        player.reviveWithHealthPercentage(
            DifficultyRules::getNonLethalRespawnHealthPercentage(difficulty)
        );

        showPostCombatRouteScreen(
            "RETOUR À LA VIE",
            "exploration.wave.revive",
            {
                "Résultat : personnage restauré",
                "Route : exploration",
                "Personnage : " + player.getName(),
                "PV après retour : " + std::to_string(player.getHp()) + "/" + std::to_string(player.getMaxHp()),
                "Difficulté : mort non définitive",
                "Conséquence : pénalité de mort déjà appliquée"
            }
        );
        return false;
    }

    if (friendlyTrial)
    {
        player.finishChallengeCombatTracking(false, false, false, wave.getDefeatedEnemyCount());
        PveWaveNarrativeSupport::displaySpecialDefeatDialogues(wave);
        showPostCombatRouteScreen(
            "ÉPREUVE AMICALE RÉUSSIE",
            "exploration.wave.friendly_trial.victory",
            {
                "Résultat : mini-boss vaincu avec le contenu des caisses",
                "Aucun butin standard n'est généré dans le sous-inventaire temporaire.",
                "Bob et Maurice calculent maintenant leur récompense à leur manière."
            }
        );
        if (employerMissionTeam)
        {
            finalizeEmployerOrderReview(player, employerTacticalOrder, employerOrderReview, "exploration_wave_friendly_victory", false);
        }
        return true;
    }

    player.finishChallengeCombatTracking(
        true,
        false,
        defeatedWaveContainedElite(wave),
        wave.getDefeatedEnemyCount()
    );

    PveWaveNarrativeSupport::displaySpecialDefeatDialogues(wave);

    showPostCombatRouteScreen(
        "ÉVÉNEMENT TERMINÉ",
        "exploration.wave.victory",
        {
            "Résultat : événement terminé",
            "Route : exploration",
            "Personnage : " + player.getName(),
            "Tours joués : " + std::to_string(combatTurnCount),
            "Ennemis vaincus : " + std::to_string(wave.getDefeatedEnemyCount()),
            "Action suivante : récompenses d'exploration"
        }
    );

    CombatReward reward = CombatRewardSystem::calculateWaveReward(
        wave,
        difficulty,
        player,
        initialPlayerHp,
        combatTurnCount,
        random
    );

    reward = splitCombatRewardWithRecruitedAllies(player, reward, recruitedAllies, "exploration_victory");
    authorityRewardPercent = std::clamp(authorityRewardPercent, 0, 100);
    reward = reward.getPercentage(authorityRewardPercent);
    if (municipalGuardJoined)
    {
        // A municipal guard never takes loot or money, but real assistance slightly reduces personal combat XP.
        reward = reward.getModified(90, 100);
    }
    if (player.getLevel() >= Player::MAX_LEVEL)
    {
        reward = CombatReward(0, reward.getEconomyUnits());
    }
    CombatRewardSystem::displayReward(reward);
    CombatRewardSystem::giveRewardToPlayer(player, reward);
    player.grantTitle("C'était un raccourci, promis");
    player.recordVictory();
    player.recordEnemyKills(wave.getDefeatedEnemyCount());
    if (wave.getReinforcementCallCount() >= 2)
    {
        player.grantTitle("Amenez toute la famille tant que vous y êtes !");
    }
    if (wave.getReinforcementCallCount() >= 3)
    {
        player.grantTitle("Ils étaient combien déjà ?");
    }
    if (wave.getDefeatedEnemyCount() >= 8)
    {
        player.grantTitle("Vague interminable ? Même pas peur");
    }
    if (combatTurnCount <= 1)
    {
        for (int i = 0; i < wave.getDefeatedEnemyCount(); ++i)
        {
            if (wave.getDefeatedEnemy(i).getLevel() >= player.getLevel())
            {
                player.grantTitle("Bonjour, au revoir");
                break;
            }
        }
    }
    if (wave.didBreakEliteLeaderAura())
    {
        player.grantTitle("Couper la tête de la meute");
    }
    for (int i = 0; i < wave.getDefeatedEnemyCount(); ++i)
    {
        if (wave.getDefeatedEnemy(i).getName().rfind("Esprit de ", 0) == 0)
        {
            player.grantTitle("Visiteur d'outre-biome");
            break;
        }
    }
    if (player.getMana() == 0 && player.getMaxMana() > 0)
    {
        player.grantTitle("Mage en panne sèche");
    }
    if (!player.hasEquippedArmor() && wave.getDefeatedEnemyCount() > 0 && player.getLevel() >= 10)
    {
        player.grantTitle("Pas besoin d'armure, j'esquive");
    }
    if (player.getHp() == 1)
    {
        player.grantTitle("Il m'en restait largement assez (1 PV)");
    }
    if (combatTurnCount >= 15)
    {
        player.grantTitle("Combat d'usure assumé (bon c'est long là quand même...)");
    }
    if (!player.hasEquippedWeapon()
        || player.getEquippedWeapon().getType() == WeaponType::BareHands
        || player.getEquippedWeapon().isBroken())
    {
        player.grantTitle("Mon arme ? Mes phalanges.");
    }
    {
        int activeStatusCount = 0;
        if (player.hasBurning()) ++activeStatusCount;
        if (player.hasPoison()) ++activeStatusCount;
        if (player.hasBleeding()) ++activeStatusCount;
        if (player.hasFrost()) ++activeStatusCount;
        if (player.hasShock()) ++activeStatusCount;
        if (activeStatusCount >= 2)
        {
            player.grantTitle("Je saignerai après le combat");
        }
    }
    PveWaveNarrativeSupport::recordWaveKillsInBestiary(wave);
    PveWaveNarrativeSupport::recordWaveKillsInJournal(player, wave);
    LootGenerator::giveDefeatedWaveLoot(player, wave, random, difficulty, authorizedLootPercent);
    maybeTriggerRareScavengerAfterCombat(player, random, "exploration_wave");
    if (employerMissionTeam)
    {
        finalizeEmployerOrderReview(player, employerTacticalOrder, employerOrderReview, "exploration_wave_victory", true);
    }

    int evolvedKilled = countDefeatedEvolvedMonsters(wave);
    if (evolvedKilled > 0)
    {
        int updated = player.getQuestLog().progressCombatQuestsByFamily(evolvedKilled, "Créature évoluée");
        if (updated > 0)
        {
            MessageScreen::show(
                "PROGRESSION BESTIAIRE",
                "exploration.wave.evolved_quest.progress",
                {"Le bestiaire et les quêtes liées aux créatures évoluées progressent."},
                false
            );
        }
    }

    return true;
}

bool MonsterPveMode::resumePendingWave(
    Player& player,
    Random& random,
    DifficultyMode difficulty,
    DeathRuleMode deathRule,
    const PendingCombatSnapshot& snapshot
)
{
    EnemyCombatQueue rebuilt = CombatResumeSystem::rebuildQueueFromSnapshot(snapshot);
    std::vector<Monster> monsters;
    for (int i = 0; i < rebuilt.getActiveEnemyCount(); ++i)
    {
        monsters.push_back(rebuilt.getActiveEnemy(i));
    }
    for (int i = 0; i < rebuilt.getWaitingEnemyCount(); ++i)
    {
        monsters.push_back(rebuilt.getWaitingEnemy(i));
    }
    if (monsters.empty())
    {
        CombatResumeSystem::clearPendingCombatForActiveSession();
        return true;
    }

    const std::string resumeTitle = snapshot.title.empty()
        ? "Reprise forcée — Combat PvE interrompu"
        : ("Reprise forcée : " + snapshot.title);

    return runExplorationWave(
        player,
        random,
        difficulty,
        deathRule,
        monsters,
        resumeTitle,
        snapshot.friendlyTrial,
        snapshot.municipalGuardSupport,
        snapshot.authorityRewardPercent,
        snapshot.authorizedLootPercent,
        snapshot.turnCount,
        snapshot.kind
    );
}
