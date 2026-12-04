// EN: Post-turn and post-KO PvE aftermath for recruited allies and players: vitals persistence, infirmary transfers, injuries, and group economy settlement.
// FR: Après-tour et post-KO PvE des alliés recrutés et du joueur : persistance des PV, transferts d'infirmerie, blessures et règlement économique de groupe.

#pragma once

#include "combat/EnemyCombatQueue.hpp"
#include "combat/ally/RecruitedAllyAftermathSystem.hpp"
#include "combat/ally/RecruitedAllyCombatRoster.hpp"
#include "combat/modes/pve/PveRecruitedAllyTacticsSupport.hpp"
#include "combat/reward/CombatReward.hpp"
#include "core/Random.hpp"
#include "entity/Player.hpp"
#include "progression/DifficultyMode.hpp"

#include <string>
#include <vector>

namespace PveModeSupport
{
    struct RecruitedAllyPostKoOutcome
    {
        bool teamFinishedFight = false;
        bool teamRecoveredPlayer = false;
        int simulatedRounds = 0;
        int defeatedWhileUnconscious = 0;
        int enemiesRemaining = 0;
        std::vector<RecruitedAllyCombatSupport> participants;
    };

    void persistRecruitedAllyVitals(Player& player, const RecruitedAllyCombatSupport& ally, const std::string& status);
    void persistRecruitedAllyVitals(Player& player, const std::vector<RecruitedAllyCombatSupport>& allies, const std::string& status);
    void sendRecruitedAllyNameToInfirmary(
        Player& player,
        const std::string& recruitName,
        int recoveryDays,
        const std::string& severity,
        int exitHealthPercent,
        const std::string& origin,
        std::vector<std::string>& lines
    );
    void markRecruitedAllyAwaitingInfirmaryTransfer(
        Player& player,
        const RecruitedAllyCombatSupport& ally,
        int recoveryDaysHint,
        const std::string& severity,
        DifficultyMode difficulty,
        std::vector<std::string>& lines
    );
    void transferPendingFallenRecruitsToInfirmary(
        Player& player,
        DifficultyMode difficulty,
        Random& random,
        const std::string& contextId,
        std::vector<std::string>& lines
    );
    void resolveRecruitedAllyInjuriesAfterEnemyTurn(
        Player& player,
        EnemyCombatQueue& wave,
        std::vector<RecruitedAllyCombatSupport>& allies,
        RecruitedAllyOrderState& orders,
        Random& random,
        DifficultyMode difficulty,
        int playerHpBeforeEnemyTurn
    );
    int estimatePlayerInfirmaryCostCopper(const Player& player, DifficultyMode difficulty, bool rescuedByTeam);
    long long recruitedAllyWeeklyGoldPartsTotal(const Player& player);
    void mergePostKoParticipant(
        std::vector<RecruitedAllyCombatSupport>& participants,
        const RecruitedAllyCombatSupport& ally
    );
    int settlePostKoGroupEconomy(
        Player& player,
        const CombatReward& reward,
        std::vector<RecruitedAllyCombatSupport>& survivingAllies,
        const std::string& contextId
    );
    void resolvePlayerInfirmaryTransferAfterNonLethalDeath(
        Player& player,
        DifficultyMode difficulty,
        Random& random,
        bool rescuedByTeam,
        const RecruitedAllyPostKoOutcome& outcome,
        int owedEconomyUnits,
        const std::vector<RecruitedAllyCombatSupport>& remainingAllies,
        const std::string& contextId
    );
}
