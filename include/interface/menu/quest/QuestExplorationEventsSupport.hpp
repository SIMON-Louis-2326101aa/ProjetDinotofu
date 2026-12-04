// EN: Exploration chests, rare discoveries, city defense events, field NPC quest offers, mini-bosses, dangerous sites, and Hestia rescue operation.
// FR: Coffres d'exploration, découvertes rares, défense de ville, offres de quêtes PNJ, mini-boss, sites dangereux et opération de sauvetage d'Hestia.

#pragma once

#include "core/Random.hpp"
#include "entity/Monster.hpp"
#include "entity/Player.hpp"
#include "progression/DeathRuleMode.hpp"
#include "progression/DifficultyMode.hpp"
#include "quest/Quest.hpp"

#include <string>
#include <vector>

namespace QuestExplorationTypes
{
    struct ExplorationBiome
    {
        std::string name;
        std::string style;
        std::string commonMaterialId;
        std::string rareMaterialId;
        int minLevel;
        int maxLevel;
        std::string commonMonsters;
        std::string rareMonsters;
    };

    struct ExplorationIntensity
    {
        std::string name;
        std::string description;
        int eventShift;
        int quantityBonus;
        int goldPercent;
        int carefulBonus;
        int durationUnits;
        int guaranteedEvents;
        int extraEventChance;
    };

    struct ExplorationBossUnlockResult
    {
        bool unlocked = false;
        std::string line;
    };
}

namespace QuestExplorationEvents
{
    using QuestExplorationTypes::ExplorationBiome;
    using QuestExplorationTypes::ExplorationIntensity;
    using QuestExplorationTypes::ExplorationBossUnlockResult;

    // EN: Core exploration helpers defined in QuestExplorationMenu.cpp and consumed by event modules.
    // FR: Helpers centraux d'exploration définis dans QuestExplorationMenu.cpp et utilisés par les modules d'événements.
    bool isBiomeEvolvedForPlayer(const Player& player, const ExplorationBiome& biome);
    int evolvedBiomeMinLevel(const Player& player, const ExplorationBiome& biome);
    int evolvedBiomeMaxLevel(const Player& player, const ExplorationBiome& biome);
    ExplorationBossUnlockResult tryUnlockExplorationBossVariation(
        Player& player,
        Random& random,
        bool dangerousSite,
        const std::string& discoveryLocation
    );
    Monster createExplorationMonsterForBiome(
        const Player& player,
        Random& random,
        const ExplorationBiome& biome,
        const ExplorationIntensity& intensity
    );
    Monster createExplorationEliteForBiome(
        const Player& player,
        Random& random,
        const ExplorationBiome& biome,
        const ExplorationIntensity& intensity
    );
    std::string chooseExplorationQuality(Random& random, bool carefulRecovery);
    int applyExplorationGoldReward(
        int baseGold,
        const Player& player,
        const ExplorationIntensity& intensity,
        DifficultyMode difficulty,
        int rewardTier
    );
    int applyExplorationQuantityBonus(int baseQuantity, const ExplorationIntensity& intensity);
    std::string addExplorationMaterial(Player& player, const std::string& id, int quantity, const std::string& quality);
    void recordBiomeFieldObservation(const ExplorationBiome& biome, const std::string& clue);
    int progressExplorationQuests(Player& player, const std::string& biomeName, int amount);
    void appendExplorationQuestProgressLine(
        Player& player,
        const ExplorationBiome& biome,
        int amount,
        std::vector<std::string>& lines,
        const std::string& successText,
        const std::string& noQuestText = ""
    );
    void appendCombatQuestProgressLine(
        Player& player,
        int amount,
        const std::string& family,
        std::vector<std::string>& lines,
        const std::string& successText
    );
    void applyExplorationCurse(
        Player& player,
        const std::string& id,
        const std::string& name,
        const std::string& origin,
        const std::string& description,
        const std::string& removalHint,
        const std::string& categories,
        int level,
        int maxLevel,
        bool evolves,
        int escalationIntervalDays,
        int durationDays,
        int exorcismVisits,
        bool canBecomeTooHighForChurch,
        std::vector<std::string>& lines,
        bool removableByChurch = true,
        int bossIdRequiredToBreak = 0,
        bool forceLifeLong = false
    );
    void simulateUnexpectedExplorationFight(
        Player& player,
        Random& random,
        const ExplorationBiome& biome,
        const ExplorationIntensity& intensity,
        DifficultyMode difficulty,
        DeathRuleMode deathRule
    );

    // EN: Extracted exploration event flows defined in QuestExplorationEventsSupport.cpp.
    // FR: Flux d'événements d'exploration extraits définis dans QuestExplorationEventsSupport.cpp.
    void openExplorationChest(Player& player, Random& random, const ExplorationBiome& biome, const ExplorationIntensity& intensity, DifficultyMode difficulty, DeathRuleMode deathRule);
    void startCityRepairCrisis(Player& player, Random& random, const std::string& cause, std::vector<std::string>& lines);
    void triggerRareCityDefenseEvent(Player& player, Random& random, const ExplorationBiome& biome, const ExplorationIntensity& intensity, DifficultyMode difficulty, DeathRuleMode deathRule);
    void triggerRareExplorationDiscovery(Player& player, Random& random, const ExplorationBiome& biome, const ExplorationIntensity& intensity, DifficultyMode difficulty, DeathRuleMode deathRule);
    Quest buildNpcQuestByRoll(Player& player, int roll, std::string& intro, const std::string& biomeName = "");
    void displayQuestOffer(Player& player, const Quest& offeredQuest, const std::string& intro);
    void offerExplorationNpcQuest(Player& player, Random& random, const ExplorationBiome& biome);
    void simulateExplorationMiniBoss(Player& player, Random& random, const ExplorationBiome& biome, const ExplorationIntensity& intensity, DifficultyMode difficulty, DeathRuleMode deathRule);
    void simulateAfterCombatMiniBoss(Player& player, Random& random, DifficultyMode difficulty, DeathRuleMode deathRule);
    void openDangerousExplorationSite(Player& player, Random& random, const ExplorationBiome& biome, const ExplorationIntensity& intensity, DifficultyMode difficulty, DeathRuleMode deathRule);
    void runHestiaMissingPersonOperation(Player& player, DifficultyMode difficulty, DeathRuleMode deathRule);
}
