// EN: Cooperative boss battle helpers: party vitals, threat targeting, support potions, summon interception, and individual rewards.
// FR: Helpers de combat de boss coopératif : état du groupe, ciblage par menace, potions de soutien, interception par invocations et récompenses individuelles.

#pragma once

#include "combat/reward/CombatReward.hpp"
#include "combat/summon/Summon.hpp"
#include "entity/Boss.hpp"
#include "entity/Player.hpp"
#include "core/Random.hpp"

#include <vector>

namespace BossPveSupport
{
    struct BossCoopContribution
    {
        int turnsTaken = 0;
        int damageDealt = 0;
        int healingDone = 0;
        int damageTaken = 0;
        int supportActions = 0;
        bool wasDowned = false;
    };

    int countAliveBossParty(const std::vector<Player*>& party);
    std::vector<bool> extractBossDownedFlags(const std::vector<BossCoopContribution>& contributions);
    Player* chooseAliveBossTarget(
        std::vector<Player*>& party,
        Random& random,
        const std::vector<BossCoopContribution>* contributions = nullptr
    );
    void scaleBossForCoop(Boss& boss, int partySize);
    void displayBossCoopPartyStatus(const std::vector<Player*>& party, const std::vector<bool>& wasDowned);
    bool tryUseBossHealingPotionOnAlly(Player& healer, std::vector<Player*>& party, int& healingDone);
    bool isBossUnlockedForWholeParty(const std::vector<Player*>& party, int bossId);
    void displayBossLockForParty(const std::vector<Player*>& party, int bossId);
    CombatReward buildIndividualBossCoopReward(
        const CombatReward& baseReward,
        const Player& player,
        const Player& leader,
        const BossCoopContribution& contribution
    );
    bool tryBossAttackPartySummon(
        Boss& boss,
        std::vector<std::vector<Summon>>& partySummons,
        std::vector<BossCoopContribution>& contributions,
        Random& random
    );
}
