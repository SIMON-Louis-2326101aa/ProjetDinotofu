// EN: InitiativeSystem.hpp exposes initiative helpers for group fights.
// FR: InitiativeSystem.hpp expose les aides d'initiative pour les combats de groupe.

#ifndef INCLUDE_COMBAT_GROUP_INITIATIVESYSTEM_HPP
#define INCLUDE_COMBAT_GROUP_INITIATIVESYSTEM_HPP

#include <string>
#include <vector>

class Boss;
class EnemyCombatQueue;
class Monster;
class Player;
class Random;
class Summon;

enum class InitiativeSide
{
    Players,
    Enemies
};

struct InitiativeRoll
{
    std::string id;
    std::string label;
    InitiativeSide side = InitiativeSide::Players;
    int slotIndex = -1;
    int baseScore = 0;
    int dieRoll = 0;
    int totalScore = 0;
};

class InitiativeQueue
{
private:
    std::vector<InitiativeRoll> entries;

public:
    void clear();
    void add(const InitiativeRoll& entry);
    void rollAndSort(Random& random);
    const std::vector<InitiativeRoll>& getEntries() const;
};

class InitiativeRules
{
public:
    static int playerBaseScore(const Player& player);
    static int monsterBaseScore(const Monster& monster);
    static int bossBaseScore(const Boss& boss);
    static int summonBaseScore(const Player& owner, const Summon& summon);
};

class InitiativeSystem
{
public:
    static InitiativeQueue buildWaveQueue(
        const std::vector<Player*>& party,
        const EnemyCombatQueue& wave,
        const std::vector<std::vector<Summon>>& partySummons,
        Random& random
    );

    static InitiativeQueue buildBossQueue(
        const std::vector<Player*>& party,
        const Boss& boss,
        const std::vector<std::vector<Summon>>& partySummons,
        Random& random
    );

    static std::vector<std::string> buildDisplayLines(const InitiativeQueue& queue);
};

#endif
