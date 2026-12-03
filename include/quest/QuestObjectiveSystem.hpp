// EN: Shared support for parallel quest objectives that are independent from ordered stages.
// FR: Support partagé des objectifs parallèles de quête, distincts des étapes ordonnées.
#ifndef INCLUDE_QUEST_QUESTOBJECTIVESYSTEM_HPP
#define INCLUDE_QUEST_QUESTOBJECTIVESYSTEM_HPP

#include "quest/Quest.hpp"

#include <string>
#include <vector>

class Inventory;

struct QuestExtraObjectiveView
{
    std::string label;
    std::string type;
    std::string key;
    int progress = 0;
    int target = 1;
};

class QuestObjectiveSystem
{
public:
    static std::vector<QuestExtraObjectiveView> extraObjectives(const Quest& quest);
    static bool hasExtraObjectives(const Quest& quest);
    static bool allExtraObjectivesCompleted(const Quest& quest);
    static int progressByKeys(Quest& quest, const std::string& objectiveType, const std::vector<std::string>& keys, int amount);
    static int refreshMaterialObjectives(Quest& quest, const Inventory& inventory);
    static void completeAllExtraObjectives(Quest& quest);
    static std::vector<std::string> journalLines(const Quest& quest);
};

#endif
