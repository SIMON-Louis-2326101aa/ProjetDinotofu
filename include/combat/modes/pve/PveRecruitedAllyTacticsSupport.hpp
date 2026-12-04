// EN: Recruited-ally and employer-squad PvE tactics: orders, maturity scoring, active techniques, targeting, and leader rotation menus.
// FR: Tactique PvE des recrues et escouades employeuses : ordres, maturité, techniques actives, ciblage et menus de rotation du chef.

#pragma once

#include "combat/EnemyCombatQueue.hpp"
#include "combat/ally/RecruitedAllyCombatRoster.hpp"
#include "combat/group/EmployerTacticalOrderSystem.hpp"
#include "combat/group/EmployerTeamDisciplineSystem.hpp"
#include "combat/turn/wave/PlayerWaveCombatTurn.hpp"
#include "core/Random.hpp"
#include "entity/Player.hpp"

#include <map>
#include <string>
#include <vector>

namespace PveModeSupport
{
    struct RecruitedAllyUniqueOrder
    {
        bool healOneTurn = false;
        bool guardOneTurn = false;
        bool forceTechniqueOneTurn = false;
        bool hasPriorityTarget = false;
        std::string priorityTargetName;
        bool switchRequested = false;
        std::string switchInName;
    };

    struct RecruitedAllyOrderState
    {
        bool groupHealOneTurn = false;
        bool groupGuardOneTurn = false;
        bool groupTechniqueOneTurn = false;
        bool groupCombinedTechniqueOneTurn = false;
        // EN: Transient combat-only recovery; decreases only after a real enemy response.
        // FR: Récupération transitoire en combat ; diminue uniquement après une vraie riposte ennemie.
        int combinedTechniqueRecoveryEnemyPhases = 0;
        bool groupSpreadTargetsOneTurn = false;
        bool groupPriorityTarget = false;
        std::string groupPriorityTargetName;
        std::map<std::string, RecruitedAllyUniqueOrder> uniqueOrders;
    };

    int playerOrderAuthorityPercent(const Player& player);
    void recordPlayerOrderUse(Player& player, const std::string& key, const std::string& label);

    EmployerTacticalOrder issueEmployerTacticalOrder(
        Player& player,
        EnemyCombatQueue& wave,
        const std::vector<RecruitedAllyCombatSupport>& activeAllies,
        const std::vector<RecruitedAllyCombatSupport>& reserveAllies,
        Random& random,
        const std::string& contextId
    );
    void applyEmployerTacticalOrderToAllies(
        const EmployerTacticalOrder& order,
        EnemyCombatQueue& wave,
        RecruitedAllyOrderState& orders
    );
    void observeEmployerPlayerAction(
        Player& player,
        const EmployerTacticalOrder& order,
        EmployerOrderCombatReview& review,
        const std::vector<RecruitedAllyCombatSupport>& activeAllies,
        const std::vector<RecruitedAllyCombatSupport>& reserveAllies,
        const EnemyCombatQueue& wave,
        const PlayerWaveObservedAction& observedAction,
        bool escapeSucceeded,
        const std::string& combatContextId,
        int turnNumber
    );
    void finalizeEmployerOrderReview(
        Player& player,
        const EmployerTacticalOrder& order,
        const EmployerOrderCombatReview& review,
        const std::string& combatContextId,
        bool displayReaction
    );

    bool employerTeamMissionIsActive(const Player& player);
    bool usesEmployerTeam(const std::vector<RecruitedAllyCombatSupport>& allies);
    std::vector<RecruitedAllyCombatSupport> collectActiveRecruitedAllies(const Player& player);
    std::vector<RecruitedAllyCombatSupport> collectReserveRecruitedAllies(const Player& player);

    bool recruitedAllyJobContains(const RecruitedAllyCombatSupport& ally, const std::string& token);
    int recruitedAllyMaturityScore(const RecruitedAllyCombatSupport& ally);
    int recruitedAllyMaturityTier(const RecruitedAllyCombatSupport& ally);
    std::string recruitedAllyMaturityName(const RecruitedAllyCombatSupport& ally);
    bool recruitedAllyIsStillLearning(const RecruitedAllyCombatSupport& ally);
    bool recruitedAllyHasAdvancedReading(const RecruitedAllyCombatSupport& ally);
    int recruitedAllyOrderTechniqueChance(const RecruitedAllyCombatSupport& ally, bool forced);
    int recruitedAllyNaturalTechniqueChance(const RecruitedAllyCombatSupport& ally, EnemyCombatQueue& wave);
    std::string recruitedAllyHealthLine(const RecruitedAllyCombatSupport& ally);
    bool recruitedAllyShouldUseTechnique(const RecruitedAllyCombatSupport& ally, EnemyCombatQueue& wave, Random& random, bool hasDirectOrder, bool forceTechnique);
    void recordRecruitedAllyHitContribution(RecruitedAllyCombatSupport& ally, int damage, bool killedTarget);
    void recordRecruitedAllySupportContribution(RecruitedAllyCombatSupport& ally, int amount = 1);
    std::string recruitedAllyTechniqueGesture(const RecruitedAllyCombatSupport& ally, const std::string& defaultGesture);
    std::string recruitedAllyReadinessLine(const RecruitedAllyCombatSupport& ally, const Player& player);
    std::string recruitedAllyPresenceLine(const RecruitedAllyCombatSupport& ally, const Player& player, EnemyCombatQueue& wave);
    std::string recruitedAllyTacticalCommentLine(const RecruitedAllyCombatSupport& ally, const Player& player, EnemyCombatQueue& wave, bool hasActiveOrder);
    std::string recruitedAllyTargetResultLine(const RecruitedAllyCombatSupport& ally, const Monster& target, bool killed);
    int recruitedAllyTechniqueImpactBonus(const RecruitedAllyCombatSupport& ally, bool hasDirectOrder, bool forceTechnique);
    int recruitedAllyTechniqueCooldown(const RecruitedAllyCombatSupport& ally, int baseCooldown, bool hasDirectOrder, bool forceTechnique);
    std::string recruitedAllyTechniqueMaturityLine(const RecruitedAllyCombatSupport& ally, bool hasDirectOrder);

    bool executeRecruitedAllyActiveTechnique(
        RecruitedAllyCombatSupport& ally,
        EnemyCombatQueue& wave,
        Random& random,
        RecruitedAllyOrderState& orders,
        std::vector<std::string>& lines,
        bool plannerSelectedTechnique = false
    );
    int chooseRecruitedAllyTargetIndex(const RecruitedAllyCombatSupport& ally, EnemyCombatQueue& wave, Random& random);
    int findActiveEnemyIndexByName(EnemyCombatQueue& wave, const std::string& targetName);
    std::string selectActiveEnemyNameForOrder(EnemyCombatQueue& wave, const std::string& title, const std::string& id);
    int chooseRecruitedAllyTargetIndexWithOrders(
        RecruitedAllyCombatSupport& ally,
        EnemyCombatQueue& wave,
        Random& random,
        RecruitedAllyOrderState& orders
    );
    bool executeRequestedAllySwitch(
        Player& player,
        RecruitedAllyCombatSupport& ally,
        std::vector<RecruitedAllyCombatSupport>& reserveAllies,
        RecruitedAllyUniqueOrder& unique,
        std::vector<std::string>& lines
    );

    int recruitedAllyHpPercent(const RecruitedAllyCombatSupport& ally);
    int employerMemberLoyalty(const Player& player, const RecruitedAllyCombatSupport& ally);
    bool allyLooksStubbornForRotation(const RecruitedAllyCombatSupport& ally);
    enum class EmployerLeaderRotationOutcome
    {
        NoAction,
        TurnConsumed,
        PlayerCalledIn
    };

    EmployerLeaderRotationOutcome maybeEmployerLeaderUsesRotation(
        Player& player,
        std::vector<RecruitedAllyCombatSupport>& activeAllies,
        std::vector<RecruitedAllyCombatSupport>& reserveAllies,
        Random& random,
        int roundNumber,
        bool playerWaiting
    );

    bool openLeaderRotationMenu(
        Player& player,
        std::vector<RecruitedAllyCombatSupport>& activeAllies,
        std::vector<RecruitedAllyCombatSupport>& reserveAllies,
        Random& random,
        bool& rotationLockedForTurn
    );
}
