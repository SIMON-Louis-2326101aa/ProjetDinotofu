// EN: ItemQualityAndTraitSystem.hpp provides category-aware RP quality tiers (0..8), native bonus/malus item traits, and living-world contextual rolls (city, economy, craft quality, lunar cycle, rotation).
// FR: ItemQualityAndTraitSystem.hpp gère les 9 échelons de qualité RP par catégorie, les traits natifs (bonus/malus) et les variations vivantes selon ville, économie, artisanat, lune et cycle.

#ifndef INCLUDE_ITEM_ITEMQUALITYANDTRAITSYSTEM_HPP
#define INCLUDE_ITEM_ITEMQUALITYANDTRAITSYSTEM_HPP

#include "economy/shop/ShopType.hpp"
#include "item/armor/Armor.hpp"
#include "item/consumable/Consumable.hpp"
#include "item/weapon/Weapon.hpp"

#include <string>
#include <vector>

class Player;

enum class ItemQualityCategory
{
    Weapon,
    Armor,
    Consumable,
    Material
};

enum class ItemQualityTier
{
    Flawed = 0,      // Mal forgé / Diluée / Impur (75% stats, 60% prix)
    Rustic = 1,      // Rustique / Légère / Faible (88% stats, 80% prix)
    Standard = 2,    // Ordinaire / Standard / Normal (100% stats, 100% prix)
    Refined = 3,     // Soigné / Concentrée / Sain (110% stats, 125% prix)
    Superior = 4,    // Supérieur / Raffinée / Haute qualité (120% stats, 155% prix)
    Masterwork = 5,  // Maître-œuvre / Pure / Pur (132% stats, 195% prix)
    Exceptional = 6, // Exceptionnel / Grand Élixir / Exceptionnel (145% stats, 245% prix)
    Legendary = 7,   // Légendaire / Quintessence / Parfait (158% stats, 310% prix)
    Mythic = 8       // Mythique / Absolue / Primordial (172% stats, 400% prix)
};

struct NativeItemTraitSpec
{
    int id = 0; // 0 = none
    ItemQualityCategory category = ItemQualityCategory::Weapon;
    bool isDefect = false;
    std::string name;
    std::string summaryTag;        // Short RP summary shown in brackets / enchantments
    std::string elementalTag;      // Optional tag read by ElementalAffinitySystem (e.g. "Résistance Feu +16%")
    int powerDeltaPercent = 0;     // Applies to weapon damage / armor HP / potion power
    int secondaryDelta = 0;        // Crit delta (weapon) or reduction delta (armor)
    int durabilityDeltaPercent = 0;
    int priceDeltaPercent = 0;
};

struct RolledItemVariant
{
    ItemQualityTier quality = ItemQualityTier::Standard;
    int traitId = 0;
    int secondTraitId = 0; // Rare second native trait on unique / exceptional+ items
    int worldPriceModifierPercent = 100; // Economy + city artisan + lunar cycle multiplier
    std::string worldContextNote;
};

class ItemQualityAndTraitSystem
{
public:
    static std::string qualityLabel(ItemQualityCategory category, ItemQualityTier tier);
    static int powerMultiplierPercent(ItemQualityTier tier);
    static int durabilityMultiplierPercent(ItemQualityTier tier);
    static int priceMultiplierPercent(ItemQualityTier tier);

    static const NativeItemTraitSpec* findTrait(int traitId);
    static int totalPriceMultiplierPercent(const RolledItemVariant& variant);
    static std::string variantBadgeText(ItemQualityCategory category, const RolledItemVariant& variant);

    // Compact suffix encoding inside dynamic shop item IDs: "<baseId>__v<q>_<t1>_<t2>"
    static std::string encodeVariantIntoId(const std::string& baseItemId, const RolledItemVariant& variant);
    static bool decodeVariantFromId(
        const std::string& fullItemId,
        std::string& outBaseItemId,
        RolledItemVariant& outVariant
    );

    // Living-world contextual roll for shop offers (varies with city, economy, craft score, lunar cycle, level & cycle seed!)
    static RolledItemVariant rollShopVariant(
        const Player& player,
        ShopType shopType,
        ItemQualityCategory category,
        const std::string& baseItemId,
        int cycleSeed,
        bool rareOfferSlot = false
    );

    // Craft roll influenced by average material quality weight (1..6), artisan specialty, city workshop & lunar cycle
    static RolledItemVariant rollCraftVariant(
        const Player& player,
        ItemQualityCategory category,
        const std::string& blueprintId,
        int averageMaterialWeightX10, // e.g. 20 = normal (2.0), 30 = pure/high (3.0), 40 = exceptional (4.0), 50+ = parfait/primordial
        bool specialistArtisan,
        int craftSequenceCount
    );

    // Lunar resale modifier (mild RP flavor, always capped downstream by P0.5 anti-arbitrage guard)
    static int lunarResaleModifierPercent(const Player& player, ShopType shopType);

    // Apply rolled quality + native traits cleanly to items (preserving existing enchantments & regional tags)
    static Weapon applyVariantToWeapon(const Weapon& baseWeapon, const RolledItemVariant& variant);
    static Armor applyVariantToArmor(const Armor& baseArmor, const RolledItemVariant& variant);
    static Consumable applyVariantToConsumable(const Consumable& baseConsumable, const RolledItemVariant& variant);

    // Helpers for titles & RP inspection
    static bool isHighLegendQuality(ItemQualityTier tier);
    static bool isFlawedQuality(ItemQualityTier tier);
};

#endif
