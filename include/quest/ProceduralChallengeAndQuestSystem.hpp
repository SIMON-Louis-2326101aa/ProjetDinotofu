// EN: ProceduralChallengeAndQuestSystem.hpp provides procedural reflection/exploration trials (with anti-repeat history) and procedural city contracts.
// FR: ProceduralChallengeAndQuestSystem.hpp fournit des épreuves procédurales de réflexion/exploration (avec anti-répétition) et des contrats procéduraux par ville.

#ifndef INCLUDE_QUEST_PROCEDURALCHALLENGEANDQUESTSYSTEM_HPP
#define INCLUDE_QUEST_PROCEDURALCHALLENGEANDQUESTSYSTEM_HPP

#include <string>
#include <vector>

class Player;
class Random;

struct ProceduralReflectionChallenge
{
    std::string signature;
    std::string category;
    std::string title;
    std::string question;
    std::vector<std::string> options; // Always shuffled!
    int correctChoice = 1;            // 1-based index into options
    std::string successLine;
    std::string failureLine;
};

struct ProceduralCityContract
{
    std::string id;
    std::string cityId;
    std::string clientName;
    std::string archetype; // "Inspection", "Escorte", "Enquête", "Collecte", "Patrouille", "Livraison"
    std::string title;
    std::string briefing;
    int recommendedLevel = 1;
    int rewardCopper = 75;
    int rewardXp = 45;
};

struct ProceduralContractResolution
{
    bool completed = false;
    bool bonusEarned = false;
    int copperReward = 0;
    int xpReward = 0;
    std::vector<std::string> lines;
};

class ProceduralChallengeAndQuestSystem
{
public:
    static constexpr std::size_t AntiRepeatWindowSize = 18;
    static constexpr int MaxProceduralContractsPerDay = 3;

    // Generates a fresh procedural reflection/exploration challenge, avoiding the last 18 answered signatures.
    static ProceduralReflectionChallenge generateReflectionChallenge(
        const Player& player,
        const std::string& contextTag,
        Random& random
    );

    static void recordAnsweredChallengeSignature(const std::string& signature);
    static bool wasRecentlyAnswered(const std::string& signature);
    static void clearSessionHistoryForTests();

    // Generates 4 daily procedural contracts tailored to the player's current city and level.
    static std::vector<ProceduralCityContract> dailyContractsForCity(
        const Player& player,
        const std::string& cityId
    );

    static int contractsDoneToday(const Player& player);
    static bool isContractAlreadyDoneToday(const Player& player, const std::string& contractId);

    static ProceduralContractResolution resolveContract(
        Player& player,
        const ProceduralCityContract& contract,
        bool trialSucceeded
    );

    static void openProceduralContractsMenu(Player& player, const std::string& cityId, Random& random);
};

#endif
