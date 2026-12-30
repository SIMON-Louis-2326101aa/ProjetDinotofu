// EN: Dynamic level-scaled shop gear (10 D&D-aligned tiers), regional city specialties with elemental traits, stock cycles (Constant/7d/3d/Daily), and crafting blueprints.
// FR: Équipements dynamiques adaptés au niveau (10 paliers façon D&D), spécialités régionales des 10 villes avec effets/résistances/faiblesses, rotations (Constant/7j/3j/Jour J) et plans d'artisanat.

#ifndef INCLUDE_ECONOMY_SHOP_DYNAMICGEARANDBLUEPRINTSYSTEM_HPP
#define INCLUDE_ECONOMY_SHOP_DYNAMICGEARANDBLUEPRINTSYSTEM_HPP

#include "core/Random.hpp"
#include "economy/shop/ShopInventory.hpp"
#include "entity/Player.hpp"
#include "item/armor/Armor.hpp"
#include "item/consumable/Consumable.hpp"
#include "item/weapon/Weapon.hpp"

#include <string>
#include <vector>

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
    int recommendedTier = 1; // 1..10
    int shopBuyPrice = 120;
    bool starterKnown = false;
    std::string description;
    std::vector<BlueprintIngredientSpec> ingredients;
};

struct RegionalGearSignature
{
    std::string cityId;
    std::string cityLabel;
    std::string weaponPrefix;
    WeaponType weaponType = WeaponType::Sword;
    std::string armorPrefix;
    ArmorType armorType = ArmorType::Chainmail;
    std::string weaponTrait;
    std::string armorTrait;
    std::string resistanceTag;
    std::string weaknessTag;
    std::string loreNote;
};

class DynamicGearAndBlueprintSystem
{
public:
    static constexpr int MAX_GEAR_TIER = 10;

    // Maps player level (1..255) to D&D-aligned gear tier (1..10).
    static int tierForPlayerLevel(int level);
    static std::string tierRomanLabel(int tier);
    static RegionalGearSignature regionalSignatureForCity(const std::string& cityId);

    // Dynamic item factories (used by shop previews, shop purchases, and blueprint crafting).
    static bool isDynamicItemId(const std::string& itemId);
    static bool isBlueprintShopItemId(const std::string& itemId);
    static std::string blueprintIdFromShopItemId(const std::string& shopItemId);

    static bool tryCreateDynamicWeapon(const std::string& itemId, Weapon& outWeapon);
    static bool tryCreateDynamicArmor(const std::string& itemId, Armor& outArmor);
    static bool tryCreateDynamicConsumable(const std::string& itemId, Consumable& outConsumable);

    // Adds constant, weekly (7d max), 3-day rotating, daily (Jour J), and regional specialty offers + price dynamics (Promo / Convoité).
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

    // Crafting execution & interactive workshop menu.
    static bool canCraftBlueprint(const Player& player, const std::string& blueprintId);
    static bool craftBlueprint(
        Player& player,
        const std::string& blueprintId,
        std::vector<std::string>& outLines
    );
    static void openBlueprintWorkshopMenu(Player& player);
};

#endif
