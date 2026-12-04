// EN: Internal support bridge shared between InventorySelection.cpp and InventoryCraftMenu.cpp.
// FR: Pont de support interne partagé entre InventorySelection.cpp et InventoryCraftMenu.cpp.

#pragma once

#include "entity/Player.hpp"
#include "item/material/Material.hpp"

#include <string>
#include <vector>

namespace InventoryCraftSupport
{
    void showInventoryNotice(const std::string& title, const std::string& screenId, const std::vector<std::string>& lines);
    bool confirmLockedInventoryAction(Player& player, const std::string& key, const std::string& itemName, const std::string& actionLabel);
    bool isBlacksmith(const Player& player);
    bool rollPercent(int percent);
    bool hasRecipeIngredients(Player& player, const std::string& id, int quantity);
    bool consumeRecipeIngredient(Player& player, const std::string& id, int quantity);
    bool readMaterialIfPossible(Player& player, const Material& material);
    bool isRepairKitId(const std::string& kitId);
    int repairKitCurrentDurability(const std::string& kitId);
    int repairKitMaxDurability(const std::string& kitId);
    bool useMaterialIfPossible(Player& player, const Material& material);
}
