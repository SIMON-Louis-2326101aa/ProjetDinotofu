// EN: InitiativeSystem.cpp exposes initiative helpers for group fights.
// FR: InitiativeSystem.cpp expose les aides d'initiative pour les combats de groupe.

#include "combat/group/InitiativeSystem.hpp"
#include "interface/UiBridge.hpp"

#include "character/RaceCatalog.hpp"
#include "combat/EnemyCombatQueue.hpp"
#include "combat/summon/Summon.hpp"
#include "core/Random.hpp"
#include "entity/Boss.hpp"
#include "entity/Monster.hpp"
#include "entity/Player.hpp"
#include "progression/ActionMasterySystem.hpp"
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
    const RaceOriginsEnvironmentEffect originsEnv = RaceCatalog::evaluateEnvironmentalModifiers(
        player.getRace(),
        player.getCurrentDayPartName(),
        player.getCurrentCityId()
    );
    return std::max(
        1,
        DndSystem::effectiveDexterity(player) * 2
            + player.getLevel()
            + ActionMasterySystem::quickFootworkInitiativeBonus(player)
            + originsEnv.initiativeDelta
    );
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

InitiativeQueue InitiativeSystem::buildWaveQueue(
    const std::vector<Player*>& party,
    const EnemyCombatQueue& wave,
    const std::vector<std::vector<Summon>>& partySummons,
    Random& random
)
{
    InitiativeQueue queue;
    for (std::size_t index = 0; index < party.size(); ++index)
    {
        Player* player = party[index];
        if (player == nullptr || player->isDead()) continue;
        queue.add({"player:" + std::to_string(index), player->getName(), InitiativeSide::Players, static_cast<int>(index), InitiativeRules::playerBaseScore(*player)});

        if (index < partySummons.size())
        {
            bool hasActiveSummon = false;
            int summonScore = 0;
            for (const Summon& summon : partySummons[index])
            {
                if (summon.isDead() || summon.isExpired()) continue;
                hasActiveSummon = true;
                summonScore = std::max(summonScore, InitiativeRules::summonBaseScore(*player, summon));
            }
            if (hasActiveSummon)
            {
                queue.add({"summons:" + std::to_string(index), "Invocations de " + player->getName(), InitiativeSide::Players, static_cast<int>(index), summonScore});
            }
        }
    }

    for (int enemyIndex = 0; enemyIndex < wave.getActiveEnemyCount(); ++enemyIndex)
    {
        const Monster& monster = wave.getActiveEnemy(enemyIndex);
        if (monster.isDead()) continue;
        queue.add({"enemy:" + std::to_string(enemyIndex), monster.getName(), InitiativeSide::Enemies, enemyIndex, InitiativeRules::monsterBaseScore(monster)});
    }

    queue.rollAndSort(random);
    return queue;
}

InitiativeQueue InitiativeSystem::buildBossQueue(
    const std::vector<Player*>& party,
    const Boss& boss,
    const std::vector<std::vector<Summon>>& partySummons,
    Random& random
)
{
    InitiativeQueue queue;
    for (std::size_t index = 0; index < party.size(); ++index)
    {
        Player* player = party[index];
        if (player == nullptr || player->isDead()) continue;
        queue.add({"player:" + std::to_string(index), player->getName(), InitiativeSide::Players, static_cast<int>(index), InitiativeRules::playerBaseScore(*player)});

        if (index < partySummons.size())
        {
            bool hasActiveSummon = false;
            int summonScore = 0;
            for (const Summon& summon : partySummons[index])
            {
                if (summon.isDead() || summon.isExpired()) continue;
                hasActiveSummon = true;
                summonScore = std::max(summonScore, InitiativeRules::summonBaseScore(*player, summon));
            }
            if (hasActiveSummon)
            {
                queue.add({"summons:" + std::to_string(index), "Invocations de " + player->getName(), InitiativeSide::Players, static_cast<int>(index), summonScore});
            }
        }
    }

    if (!boss.isDead())
    {
        queue.add({"boss", boss.getName(), InitiativeSide::Enemies, 0, InitiativeRules::bossBaseScore(boss)});
    }

    queue.rollAndSort(random);
    return queue;
}

std::vector<std::string> InitiativeSystem::buildDisplayLines(const InitiativeQueue& queue)
{
    std::vector<std::string> lines;
    std::vector<std::string> compactOrder;
    int position = 1;
    for (const InitiativeRoll& entry : queue.getEntries())
    {
        compactOrder.push_back(entry.label);
        lines.push_back(
            std::to_string(position++) + ". " + entry.label
            + " | base " + std::to_string(entry.baseScore)
            + " + d20 " + std::to_string(entry.dieRoll)
            + " = " + std::to_string(entry.totalScore)
        );
    }
    UiBridge::publishCombatInitiative(compactOrder);
    if (lines.empty()) lines.push_back("Aucune unité capable d'agir.");
    return lines;
}
