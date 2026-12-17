// EN: Shop catalog dynamics, temporary merchants, promotions, vendor dialogues, opening schedules, and local pricing modifiers.
// FR: Dynamique des stocks boutique, marchands temporaires, promotions, dialogues vendeurs, horaires d'ouverture et modificateurs locaux de prix.

#pragma once

#include "economy/shop/ShopInventory.hpp"
#include "economy/shop/ShopItem.hpp"
#include "economy/shop/ShopType.hpp"
#include "entity/Player.hpp"
#include "item/weapon/Weapon.hpp"
#include "world/LocalReputationSystem.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace ShopMenuSupport
{
    struct ShopPromotionOffer
    {
        bool active = false;
        bool clearance = false;
        std::string itemId;
        std::string itemName;
        int discountPercent = 0;
        int dayInOffer = 0;
        int daysRemaining = 0;
        int quantityLimit = -1;
        int purchasedQuantity = 0;
        std::string purchaseKey;

        int remainingDiscountedQuantity() const
        {
            if (!clearance || quantityLimit < 0) return 999;
            return std::max(0, quantityLimit - purchasedQuantity);
        }

        bool discountAvailable() const
        {
            return active && (!clearance || remainingDiscountedQuantity() > 0);
        }
    };

    using LocalReputationSummary = LocalReputationResult;

    LocalReputationSummary localReputationForPlayer(const Player& player);
    int prunigilMerchantTrustScore(const Player& player);
    bool askShopConfirmation(
        const std::string& title,
        const std::string& screenId,
        const std::vector<std::string>& lines,
        const std::string& confirmLabel,
        const std::string& confirmHint,
        const std::string& cancelHint
    );

    void applyLocalStockDynamics(const Player& player, std::vector<ShopInventory>& shops);
    std::string shopWeaponClassCompatibilityTag(const Player& player, const ShopItem& item);
    std::string shopWeaponClassCompatibilityLine(const Player& player, const ShopItem& item);
    std::string ownedWeaponClassCompatibilityTag(const Player& player, const Weapon& weapon);
    void appendTemporaryRecommendedShops(const Player& player, std::vector<ShopInventory>& shops);
    bool isTemporaryRecommendedShop(const ShopInventory& shop);
    bool isSpecialLegendaryMerchantShop(const ShopInventory& shop);
    std::string temporaryMerchantDisplayName(const ShopInventory& shop);
    std::string temporaryMerchantSellingStyle(const ShopInventory& shop);
    ShopPromotionOffer promotionForShop(const ShopInventory& shop, const Player& player);
    void applyChapterThreeShopConsequences(const Player& player, std::vector<ShopInventory>& shops);
    std::string formatEquipmentDurabilityText(int durability, int maxDurability);

    std::string getVendorNameForShop(ShopType type);
    std::string chooseShopIntroLine(ShopType type);
    std::vector<std::string> chooseVendorTalkLines(ShopType type);

    bool isLocalServiceShop(ShopType type);
    bool isStorySupplyShop(ShopType type);
    bool isShopUnlockedForStory(const Player& player, ShopType type);
    int storyCitySupplyModifierPercent(const Player& player, ShopType type);
    std::string storyCityDevelopmentShopLine(const Player& player, ShopType type);
    std::string shopOpeningMomentsText(ShopType type);
    bool shopIsOpenAtMoment(ShopType type, int momentIndex);
    bool isCityRepairEmergencyDesk(ShopType type);
    bool isCityRepairRotatingOpenShop(ShopType type, const Player& player);
    bool shopIsOpenForPlayer(const ShopInventory& shop, const Player& player);
    std::string shopOpenStatusLine(const ShopInventory& shop, const Player& player);

    int localReputationDiscountForShop(const Player& player, ShopType type);
    int localReputationSurchargeForShop(const Player& player, ShopType type);
    int cityDefenseGratitudeDiscountPercent(const Player& player, ShopType type);
    int scheduledCityActivityBuyModifierPercent(const Player& player, ShopType type);
    std::string scheduledCityActivityPriceLine(const Player& player, ShopType type);
    int cityEconomyBuyModifierPercent(const Player& player, ShopType type);
    bool cityEconomyDiscountCapReached(const Player& player, ShopType type);
    std::string cityEconomyCapLine(const Player& player, ShopType type);
    int cityRepairCrisisPremiumPercent(const Player& player, ShopType type);
    std::string cityRepairCrisisPremiumLine(const Player& player, ShopType type);
    int promotionDiscountPercentForItem(const ShopInventory& shop, const ShopItem& item, const Player& player);
    std::string localReputationLineForPlayer(const Player& player);
    std::vector<std::string> equippedTitleShopLines(const Player& player, ShopType type);
}
