#include "quest/QuestObjectiveSystem.hpp"
#include "item/Inventory.hpp"
#include "item/material/MaterialCatalog.hpp"

#include <cassert>
#include <string>
#include <vector>

int main()
{
    Quest quest;
    quest.extraObjectiveLabels = "Éliminer les loups|Sécuriser les embuscades";
    quest.extraObjectiveTypes = "combat|combat";
    quest.extraObjectiveKeys = "loups|humanoides";
    quest.extraObjectiveTargets = "2|3";
    quest.extraObjectiveProgress = "0|0";

    assert(QuestObjectiveSystem::hasExtraObjectives(quest));
    assert(!QuestObjectiveSystem::allExtraObjectivesCompleted(quest));

    assert(QuestObjectiveSystem::progressByKeys(quest, "combat", {"loups"}, 1) == 1);
    auto objectives = QuestObjectiveSystem::extraObjectives(quest);
    assert(objectives.size() == 2);
    assert(objectives[0].progress == 1);
    assert(objectives[1].progress == 0);

    assert(QuestObjectiveSystem::progressByKeys(quest, "combat", {"loups"}, 5) == 1);
    assert(QuestObjectiveSystem::progressByKeys(quest, "combat", {"humanoides"}, 3) == 1);
    assert(QuestObjectiveSystem::allExtraObjectivesCompleted(quest));

    Quest materialQuest;
    materialQuest.extraObjectiveLabels = "Réunir des crocs de loup";
    materialQuest.extraObjectiveTypes = "material";
    materialQuest.extraObjectiveKeys = "wolf_fang";
    materialQuest.extraObjectiveTargets = "2";
    materialQuest.extraObjectiveProgress = "0";

    Inventory inventory;
    inventory.addMaterial(MaterialCatalog::createById("wolf_fang", 2));
    assert(QuestObjectiveSystem::refreshMaterialObjectives(materialQuest, inventory) >= 0);
    const auto materialObjectives = QuestObjectiveSystem::extraObjectives(materialQuest);
    assert(materialObjectives.size() == 1);
    assert(materialObjectives[0].progress >= 1);
    assert(materialObjectives[0].progress <= materialObjectives[0].target);

    QuestObjectiveSystem::completeAllExtraObjectives(materialQuest);
    assert(QuestObjectiveSystem::allExtraObjectivesCompleted(materialQuest));

    const auto lines = QuestObjectiveSystem::journalLines(quest);
    assert(lines.size() == 3);
    assert(lines[0] == "Objectifs supplémentaires :");
    return 0;
}
