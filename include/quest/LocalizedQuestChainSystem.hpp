// EN: LocalizedQuestChainSystem.hpp defines 12 short multi-step localized quest chains across all 10 cities with branching endings and persistent canonical-journal state.
// FR: LocalizedQuestChainSystem.hpp définit 12 chaînes de quêtes locales en 3-4 étapes réparties sur les 10 villes, avec issues multiples et traces persistantes dans le journal canonique.

#ifndef INCLUDE_QUEST_LOCALIZEDQUESTCHAINSYSTEM_HPP
#define INCLUDE_QUEST_LOCALIZEDQUESTCHAINSYSTEM_HPP

#include <string>
#include <vector>

class Player;

struct LocalizedQuestChainStep
{
    std::string title;
    std::string narrative;
    std::string actionALabel;
    std::string actionAHint;
    std::string statCheckA; // "", "FOR", "DEX", "CON", "INT", "SAG", "CHA"
    int dcA = 12;
    std::string outcomeASuccess;
    std::string outcomeAFallback;

    std::string actionBLabel;
    std::string actionBHint;
    std::string outcomeB;
};

struct LocalizedQuestChainDef
{
    std::string id;
    std::string title;
    std::string cityId;
    std::string hookSummary;
    std::string npcContact;
    int minLevel = 1;
    std::vector<LocalizedQuestChainStep> steps;

    // Final branching choice (Ending A = altruistic/honorable, Ending B = pragmatic/lucrative)
    std::string endingALabel;
    std::string endingAHint;
    std::string endingANarrative;
    int endingACopper = 120;
    int endingAXp = 80;
    int endingARepDelta = 3;

    std::string endingBLabel;
    std::string endingBHint;
    std::string endingBNarrative;
    int endingBCopper = 240;
    int endingBXp = 65;
    int endingBRepDelta = -1;
};

struct LocalizedQuestChainProgress
{
    std::string chainId;
    int completedSteps = 0;
    bool finished = false;
    std::string chosenEnding; // "A" or "B"
};

struct LocalizedQuestChainStepResult
{
    bool succeeded = false;
    bool finishedChain = false;
    int copperReward = 0;
    int xpReward = 0;
    std::vector<std::string> lines;
};

class LocalizedQuestChainSystem
{
public:
    static const std::vector<LocalizedQuestChainDef>& catalog();
    static const LocalizedQuestChainDef* findById(const std::string& chainId);
    static std::vector<const LocalizedQuestChainDef*> chainsForCity(const std::string& cityId);

    static LocalizedQuestChainProgress progressFor(const Player& player, const std::string& chainId);
    static int completedChainCount(const Player& player);
    static int availableChainCountInCity(const Player& player, const std::string& cityId);

    static LocalizedQuestChainStepResult advanceStep(
        Player& player,
        const std::string& chainId,
        int choiceIndex // 1 = Approach A / Ending A, 2 = Approach B / Ending B
    );

    static void openCityQuestChainsMenu(Player& player, const std::string& cityId);
};

#endif
