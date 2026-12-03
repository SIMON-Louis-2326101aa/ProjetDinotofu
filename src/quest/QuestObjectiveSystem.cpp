// EN: Implements backward-compatible pipe-separated parallel quest objectives.
// FR: Implémente les objectifs parallèles rétrocompatibles sérialisés avec des séparateurs |.
#include "quest/QuestObjectiveSystem.hpp"

#include "item/Inventory.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace
{
    std::vector<std::string> splitPipe(const std::string& value)
    {
        std::vector<std::string> result;
        std::stringstream stream(value);
        std::string part;
        while (std::getline(stream, part, '|')) result.push_back(part);
        return result;
    }

    std::vector<int> splitInts(const std::string& value)
    {
        std::vector<int> result;
        for (const std::string& part : splitPipe(value))
        {
            try { result.push_back(std::max(0, std::stoi(part))); }
            catch (...) { result.push_back(0); }
        }
        return result;
    }

    std::string joinInts(const std::vector<int>& values)
    {
        std::string result;
        for (std::size_t i = 0; i < values.size(); ++i)
        {
            if (i > 0) result += '|';
            result += std::to_string(values[i]);
        }
        return result;
    }

    std::string normalize(std::string value)
    {
        std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        return value;
    }

    bool keyMatches(const std::string& expected, const std::string& actual)
    {
        if (expected.empty()) return true;
        const std::string e = normalize(expected);
        const std::string a = normalize(actual);
        return e == a || a.find(e) != std::string::npos || e.find(a) != std::string::npos;
    }
}

std::vector<QuestExtraObjectiveView> QuestObjectiveSystem::extraObjectives(const Quest& quest)
{
    const auto labels = splitPipe(quest.extraObjectiveLabels);
    const auto types = splitPipe(quest.extraObjectiveTypes);
    const auto keys = splitPipe(quest.extraObjectiveKeys);
    const auto targets = splitInts(quest.extraObjectiveTargets);
    const auto progress = splitInts(quest.extraObjectiveProgress);

    std::vector<QuestExtraObjectiveView> result;
    for (std::size_t i = 0; i < labels.size(); ++i)
    {
        if (labels[i].empty()) continue;
        QuestExtraObjectiveView view;
        view.label = labels[i];
        view.type = i < types.size() ? types[i] : "generic";
        view.key = i < keys.size() ? keys[i] : "";
        view.target = std::max(1, i < targets.size() ? targets[i] : 1);
        view.progress = std::clamp(i < progress.size() ? progress[i] : 0, 0, view.target);
        result.push_back(view);
    }
    return result;
}

bool QuestObjectiveSystem::hasExtraObjectives(const Quest& quest)
{
    return !extraObjectives(quest).empty();
}

bool QuestObjectiveSystem::allExtraObjectivesCompleted(const Quest& quest)
{
    for (const QuestExtraObjectiveView& objective : extraObjectives(quest))
    {
        if (objective.progress < objective.target) return false;
    }
    return true;
}

int QuestObjectiveSystem::progressByKeys(Quest& quest, const std::string& objectiveType, const std::vector<std::string>& keys, int amount)
{
    if (amount <= 0) return 0;
    const auto labels = splitPipe(quest.extraObjectiveLabels);
    auto types = splitPipe(quest.extraObjectiveTypes);
    auto objectiveKeys = splitPipe(quest.extraObjectiveKeys);
    auto targets = splitInts(quest.extraObjectiveTargets);
    auto progress = splitInts(quest.extraObjectiveProgress);
    progress.resize(labels.size(), 0);
    targets.resize(labels.size(), 1);
    types.resize(labels.size(), "generic");
    objectiveKeys.resize(labels.size(), "");

    int updated = 0;
    for (std::size_t i = 0; i < labels.size(); ++i)
    {
        if (labels[i].empty() || normalize(types[i]) != normalize(objectiveType)) continue;
        bool matches = objectiveKeys[i].empty();
        for (const std::string& key : keys)
        {
            if (keyMatches(objectiveKeys[i], key)) { matches = true; break; }
        }
        if (!matches) continue;
        const int target = std::max(1, targets[i]);
        const int before = std::clamp(progress[i], 0, target);
        progress[i] = std::min(target, before + amount);
        if (progress[i] != before) ++updated;
    }
    quest.extraObjectiveProgress = joinInts(progress);
    return updated;
}

int QuestObjectiveSystem::refreshMaterialObjectives(Quest& quest, const Inventory& inventory)
{
    const auto labels = splitPipe(quest.extraObjectiveLabels);
    auto types = splitPipe(quest.extraObjectiveTypes);
    auto keys = splitPipe(quest.extraObjectiveKeys);
    auto targets = splitInts(quest.extraObjectiveTargets);
    auto progress = splitInts(quest.extraObjectiveProgress);
    progress.resize(labels.size(), 0);
    targets.resize(labels.size(), 1);
    types.resize(labels.size(), "generic");
    keys.resize(labels.size(), "");

    int updated = 0;
    for (std::size_t i = 0; i < labels.size(); ++i)
    {
        if (normalize(types[i]) != "material" || keys[i].empty()) continue;
        const int target = std::max(1, targets[i]);
        const int available = inventory.countMaterialQualityPointsById(keys[i]) / 2;
        const int next = std::clamp(available, 0, target);
        if (next != std::clamp(progress[i], 0, target)) ++updated;
        progress[i] = next;
    }
    quest.extraObjectiveProgress = joinInts(progress);
    return updated;
}

void QuestObjectiveSystem::completeAllExtraObjectives(Quest& quest)
{
    const auto objectives = extraObjectives(quest);
    std::vector<int> targets;
    for (const auto& objective : objectives) targets.push_back(objective.target);
    quest.extraObjectiveProgress = joinInts(targets);
}

std::vector<std::string> QuestObjectiveSystem::journalLines(const Quest& quest)
{
    std::vector<std::string> lines;
    const auto objectives = extraObjectives(quest);
    if (objectives.empty()) return lines;
    lines.push_back("Objectifs supplémentaires :");
    for (const auto& objective : objectives)
    {
        lines.push_back("- " + objective.label + " : " + std::to_string(objective.progress) + "/" + std::to_string(objective.target));
    }
    return lines;
}
