// EN: DynamicGearAndBlueprintSystem provides level-scaled shop gear, 1-day/3-day/constant stock cycles,
//     dynamic promo/high-demand pricing, and learnable/discoverable crafting blueprints (potions, weapons, armors).
// FR: DynamicGearAndBlueprintSystem fournit l'équipement évolutif par niveau, les cycles boutique (Constant / 3j / Jour J),
//     les prix dynamiques (Promo / Convoité) et les plans d'artisanat achetables/découvrables (potions, armes, armures).

#ifndef INCLUDE_ECONOMY_SHOP_DYNAMICGEARANDBLUEPRINTSYSTEM_HPP
#define INCLUDE_ECONOMY_SHOP_DYNAMICGEARANDBLUEPRINTSYSTEM_HPP

#include "economy/shop/ShopInventory.hpp"
#include "item/armor/Armor.hpp"
#include "item/consumable/Consumable.hpp"
#include "item/weapon/Weapon.hpp"

#include <string>
#include <vector>

class Player;
class Random;

struct BlueprintIngredientSpec
{
    std::string materialId;
    std::string displayName;
    int quantity = 1;
};

struct CraftingBlueprintSpec
{
    std::string id;
    std::string name;
    std::string category; // "Potion", "Arme", "Armure"
    std::string outputDynamicItemId;
    int recommendedTier = 1;
    int shopBuyPrice = 150;
    bool starterKnown = false;
    std::string description;
    std::vector<BlueprintIngredientSpec> ingredients;
};

class DynamicGearAndBlueprintSystem
{
public:
    // Maps player level (1..255) to gear tier (1..6).
    static int tierForPlayerLevel(int level);

    // Dynamic item factories (used by shop previews, shop purchases, and blueprint crafting).
    static bool isDynamicItemId(const std::string& itemId);
    static bool isBlueprintShopItemId(const std::string& itemId);
    static std::string blueprintIdFromShopItemId(const std::string& shopItemId);

    static bool tryCreateDynamicWeapon(const std::string& itemId, Weapon& outWeapon);
    static bool tryCreateDynamicArmor(const std::string& itemId, Armor& outArmor);
    static bool tryCreateDynamicConsumable(const std::string& itemId, Consumable& outConsumable);

    // Adds constant, 3-day rotating, and daily (Jour J) level-adapted items + price dynamics (Promo / Convoité) to a shop.
    static void augmentShopForPlayer(const Player& player, ShopInventory& shop);

    // Blueprint catalog & persistence (canonical journal, zero SaveSchemaVersion bump).
    static const std::vector<CraftingBlueprintSpec>& allBlueprints();
    static const CraftingBlueprintSpec* findBlueprint(const std::string& blueprintId);
    static bool isBlueprintKnown(const Player& player, const std::string& blueprintId);
    static int knownBlueprintCount(const Player& player);
    static int totalBlueprintCount();
    static bool learnBlueprint(
        Player& player,
        const std::string& blueprintId,
        const std::string& sourceLabel,
        std::vector<std::string>& outLines
    );

    // Natural blueprint discovery hooks (exploration & boss victories).
    static bool tryDiscoverBlueprintInExploration(
        Player& player,
        Random& random,
        std::vector<std::string>& outLines
    );
    static bool tryDiscoverBlueprintFromBoss(
        Player& player,
        int bossId,
        Random& random,
        std::vector<std::string>& outLines
    );

    // Crafting from a learned blueprint (potions, weapons, armors with masterwork chance).
    static bool canCraftBlueprint(const Player& player, const std::string& blueprintId);
    static bool craftBlueprint(
        Player& player,
        const std::string& blueprintId,
        std::vector<std::string>& outLines
    );

    // Interactive submenu launched from the crafting workshop.
    static void openBlueprintWorkshopMenu(Player& player);
};

#endif
