#pragma once

#include <string>
#include <vector>

class Player;
class Random;

struct ReaperWorldEncounterResult
{
    bool occurred = false;
    bool respondedToProtocol13 = false;
    bool firstCredibleKnowledge = false;
    bool recruitmentOffered = false;
    std::string encounterId;
    std::vector<std::string> lines;
};

struct ReaperOperationResult
{
    bool executed = false;
    bool cleanExecution = false;
    int newRankLevel = 0;
    int rewardCopper = 0;
    int rewardXp = 0;
    std::vector<std::string> lines;
};

namespace ReaperWorldSystem
{
    // REAPERS-13 is a major, optional faction that exists independently from the secret protocol.
    // Natural encounters stay rare and must never become a main-story dependency or free recruitment.
    // A valid Protocol 13 signal may later receive one contextual field response, also without automatic membership.
    bool hasCredibleKnowledge(const Player& player);
    bool hasPendingProtocol13Signal(const Player& player);
    bool hasReceivedProtocol13Response(const Player& player);
    int observationScore(const Player& player);

    // Optional field progression (ranks 0..4, persisted via canonical journal, zero SaveSchemaVersion bump).
    int currentRankLevel(const Player& player);
    std::string currentRankLabel(const Player& player);
    int completedOperationsCount(const Player& player);

    ReaperWorldEncounterResult tryExplorationEncounter(
        Player& player,
        Random& random,
        const std::string& biomeName
    );

    // Executes one of 4 progressive covert operations (1: Recon, 2: Cutoff, 3: Clean Intercept, 4: Black Flag Priority).
    // tacticalChoice: 1 = disciplined/prepared approach, 2 = fast direct approach.
    ReaperOperationResult executeOperation(
        Player& player,
        int operationIndex,
        int tacticalChoice,
        Random& random
    );

    // Opens the discreet Echo Unit relay menu (only visible in the clandestine quarter once credible knowledge exists).
    void openEchoRelayMenu(Player& player, Random& random);
}
