// EN: Black-market barter catalog and Bob & Maurice crate-trial event helpers for ShopMenu.
// FR: Catalogue de troc du marché noir et épreuve des caisses de Bob et Maurice pour ShopMenu.

#pragma once

#include "economy/shop/ShopInventory.hpp"
#include "economy/shop/ShopItem.hpp"
#include "entity/Player.hpp"

#include <string>
#include <vector>

namespace ShopMenuSupport
{
    struct BarterRequirement
    {
        std::string materialId;
        std::string label;
        int quantity;
    };

    std::vector<BarterRequirement> getBlackMarketBarterRequirements(const ShopItem& item);
    bool hasBlackMarketBarterOffer(const ShopInventory& shop, const ShopItem& item);
    int getMaxBarterQuantity(const ShopItem& item, const Player& player);
    std::string formatBarterRequirements(const ShopItem& item, int multiplier = 1);
    void refundBarterRequirements(Player& player, const ShopItem& item, int quantity);

    bool isBobMauriceTemporaryShop(const ShopInventory& shop);
    void runBobMauriceCrateTrial(Player& player);
}
