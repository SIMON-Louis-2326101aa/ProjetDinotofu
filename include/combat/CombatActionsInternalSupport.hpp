// EN: Internal shared helpers used across CombatActions.cpp and CombatWeaponAndAIActions.cpp.
// FR: Helpers internes partagés entre CombatActions.cpp et CombatWeaponAndAIActions.cpp.

#pragma once

#include "entity/Entity.hpp"

#include <string>
#include <vector>

namespace CombatActionsInternal
{
    void showCombatActionMessage(
        const std::string& title,
        const std::string& screenId,
        const std::vector<std::string>& lines,
        bool waitAndClear = false
    );
    std::string normalizeCombatActionText(std::string value);
    int applyStatusComboReactions(Entity& attacker, Entity& defender, std::vector<std::string>& notes);
}
