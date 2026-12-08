// EN: InitiativeQueue.cpp implements initiative roll ordering and Dexterity-based base initiative scoring.
// FR: InitiativeQueue.cpp implémente le tri des jets d'initiative et le calcul d'initiative de base selon la Dextérité.

#include "combat/initiative/InitiativeQueue.hpp"
#include "combat/initiative/InitiativeRules.hpp"

#include "combat/summon/Summon.hpp"
#include "core/Random.hpp"
#include "entity/Boss.hpp"
#include "entity/Monster.hpp"
#include "entity/Player.hpp"
#include "progression/DndSystem.hpp"

#include <algorithm>

void InitiativeQueue::clear()
{
    entries.clear();
}

void InitiativeQueue::add(const InitiativeRoll& entry)
{
    entries.push_back(entry);
}

void InitiativeQueue::rollAndSort(Random& random)
{
    for (InitiativeRoll& entry : entries)
    {
        entry.dieRoll = random.rollD20();
        entry.totalScore = entry.baseScore + entry.dieRoll;
    }

    std::stable_sort(entries.begin(), entries.end(), [](const InitiativeRoll& left, const InitiativeRoll& right) {
        if (left.totalScore != right.totalScore) return left.totalScore > right.totalScore;
        if (left.baseScore != right.baseScore) return left.baseScore > right.baseScore;
        if (left.side != right.side) return left.side == InitiativeSide::Players;
        return left.slotIndex < right.slotIndex;
    });
}

const std::vector<InitiativeRoll>& InitiativeQueue::getEntries() const
{
    return entries;
}

int InitiativeRules::playerBaseScore(const Player& player)
{
    return std::max(1, DndSystem::effectiveDexterity(player) * 2 + player.getLevel());
}

int InitiativeRules::monsterBaseScore(const Monster& monster)
{
    int score = monster.getLevel() * 2 + std::max(1, monster.getMaxDamage() / 4);
    if (monster.isElite()) score += 3;
    if (monster.isEvolved()) score += 2;
    return std::max(1, score);
}

int InitiativeRules::bossBaseScore(const Boss& boss)
{
    return std::max(1, 12 + boss.getBossId() / 2 + boss.getMaxDamage() / 5);
}

int InitiativeRules::summonBaseScore(const Player& owner, const Summon& summon)
{
    return std::max(1, playerBaseScore(owner) - 3 + summon.getMaxDamage() / 6);
}
