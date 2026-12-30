// EN: ItemQualityAndTraitSystem.cpp implements 9 category-aware RP quality tiers, native bonus/malus item traits, and contextual living-world rolls.
// FR: ItemQualityAndTraitSystem.cpp implémente les 9 échelons RP par catégorie, les traits natifs (bonus/malus) et les tirages contextuels selon ville, économie, artisanat, lune et cycle.

#include "item/ItemQualityAndTraitSystem.hpp"

#include "entity/Player.hpp"
#include "world/CityEconomyDynamicsSystem.hpp"
#include "world/CityProfileSystem.hpp"
#include "world/LunarCycleSystem.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace
{
    std::uint32_t stableVariantHash(const std::string& input)
    {
        std::uint32_t h = 2166136261u;
        for (unsigned char c : input)
        {
            h ^= static_cast<std::uint32_t>(c);
            h *= 16777619u;
        }
        return h;
    }

    const std::vector<NativeItemTraitSpec>& allTraits()
    {
        static const std::vector<NativeItemTraitSpec> traits = {
            // --- Weapons: defects (1..3) ---
            {1, ItemQualityCategory::Weapon, true,  "Tranchant irrégulier", "Défaut : Tranchant irrégulier (-2 crit)", "", -4, -2, -6, -14},
            {2, ItemQualityCategory::Weapon, true,  "Garde déséquilibrée",  "Défaut : Garde déséquilibrée (-12% durabilité)", "", 0, -1, -12, -12},
            {3, ItemQualityCategory::Weapon, true,  "Alliage friable",      "Défaut : Alliage friable (-8% dégâts)", "", -8, 0, -14, -16},

            // --- Weapons: native bonuses & singular double-edged traits (4..11) ---
            {4, ItemQualityCategory::Weapon, false, "Finition vive",        "Natif : Finition vive (+3 crit)", "", 3, 3, 0, 14},
            {5, ItemQualityCategory::Weapon, false, "Équilibre de duel",    "Natif : Équilibre de duel (+6% dmg, +2 crit)", "", 6, 2, 4, 18},
            {6, ItemQualityCategory::Weapon, false, "Trempe profonde",      "Natif : Trempe profonde (+22% durabilité)", "", 2, 0, 22, 13},
            {7, ItemQualityCategory::Weapon, false, "Fil de sang",          "Natif : Fil de sang (+10% dmg, -10% durabilité)", "", 10, 2, -10, 15},
            {8, ItemQualityCategory::Weapon, false, "Âme ignifuge",         "Natif : Âme ignifuge (Résistance Feu +16%)", "Résistance Feu +16%", 2, 0, 8, 16},
            {9, ItemQualityCategory::Weapon, false, "Âme boréale",          "Natif : Âme boréale (Résistance Givre +16%)", "Résistance Givre +16%", 2, 0, 8, 16},
            {10, ItemQualityCategory::Weapon, false,"Acier isolé",          "Natif : Acier isolé (Résistance Foudre +16%)", "Résistance Foudre +16%", 2, 0, 8, 16},
            {11, ItemQualityCategory::Weapon, false,"Alliage nerveux",      "Natif : Alliage nerveux (+8% dmg, Faiblesse Foudre +16%)", "Faiblesse Foudre +16%", 8, 2, 0, 14},

            // --- Armors: defects (12..13) ---
            {12, ItemQualityCategory::Armor, true,  "Coutures lâches",      "Défaut : Coutures lâches (-15% durabilité)", "", -4, 0, -15, -14},
            {13, ItemQualityCategory::Armor, true,  "Plaque mal ajustée",   "Défaut : Plaque mal ajustée (-1 réduction)", "", -3, -1, -6, -16},

            // --- Armors: native bonuses & singular traits (14..20) ---
            {14, ItemQualityCategory::Armor, false, "Matelassure renforcée","Natif : Matelassure renforcée (+10% PV)", "", 10, 0, 6, 15},
            {15, ItemQualityCategory::Armor, false, "Trempe de bastion",    "Natif : Trempe de bastion (+2 réd., +15% durabilité)", "", 4, 2, 15, 18},
            {16, ItemQualityCategory::Armor, false, "Doublure ignifuge",    "Natif : Doublure ignifuge (Résistance Feu +16%)", "Résistance Feu +16%", 3, 0, 6, 16},
            {17, ItemQualityCategory::Armor, false, "Doublure boréale",     "Natif : Doublure boréale (Résistance Givre +16%)", "Résistance Givre +16%", 3, 0, 6, 16},
            {18, ItemQualityCategory::Armor, false, "Tissage anti-toxines", "Natif : Tissage anti-toxines (Résistance Poison +16%)", "Résistance Poison +16%", 3, 0, 6, 16},
            {19, ItemQualityCategory::Armor, false, "Alliage volcanique",   "Natif : Alliage volcanique (Résistance Feu +20%, Faiblesse Givre +16%)", "Résistance Feu +20% | Faiblesse Givre +16%", 6, 1, 10, 19},
            {20, ItemQualityCategory::Armor, false, "Maille d'orage",       "Natif : Maille d'orage (Résistance Foudre +20%, Faiblesse Feu +16%)", "Résistance Foudre +20% | Faiblesse Feu +16%", 6, 1, 10, 19},

            // --- Consumables / Potions: defects (21..22) & native traits (23..26) ---
            {21, ItemQualityCategory::Consumable, true,  "Dosage instable",      "Défaut : Dosage instable (-12% effet)", "", -12, 0, 0, -18},
            {22, ItemQualityCategory::Consumable, true,  "Dépôt amer",           "Défaut : Dépôt amer (-8% effet)", "", -8, 0, 0, -12},
            {23, ItemQualityCategory::Consumable, false, "Extraction lente",     "Natif : Extraction lente (+8% puissance)", "", 8, 0, 0, 15},
            {24, ItemQualityCategory::Consumable, false, "Infusion apaisante",   "Natif : Infusion apaisante (+2 tours Régénération)", "", 4, 0, 0, 22},
            {25, ItemQualityCategory::Consumable, false, "Distillation de garde","Natif : Distillation de garde (+2 tours Voile protecteur)", "", 2, 0, 0, 20},
            {26, ItemQualityCategory::Consumable, false, "Alchimie lunaire",     "Natif : Alchimie lunaire (+14% puissance)", "", 14, 0, 0, 24}
        };
        return traits;
    }

    std::vector<int> traitIdsFor(ItemQualityCategory category, bool wantDefect)
    {
        std::vector<int> ids;
        for (const NativeItemTraitSpec& t : allTraits())
        {
            if (t.category == category && t.isDefect == wantDefect)
            {
                ids.push_back(t.id);
            }
        }
        return ids;
    }
}

std::string ItemQualityAndTraitSystem::qualityLabel(ItemQualityCategory category, ItemQualityTier tier)
{
    const int idx = std::clamp(static_cast<int>(tier), 0, 8);
    if (category == ItemQualityCategory::Consumable)
    {
        static const char* labels[9] = {
            "Diluée", "Légère", "Standard", "Concentrée", "Raffinée",
            "Pure", "Grand Élixir", "Quintessence", "Absolue"
        };
        return labels[idx];
    }
    if (category == ItemQualityCategory::Material)
    {
        static const char* labels[9] = {
            "Impur", "Faible", "Normal", "Sain", "Haute qualité",
            "Pur", "Exceptionnel", "Parfait", "Primordial"
        };
        return labels[idx];
    }
    // Weapons & Armors (forge / workmanship vocabulary)
    static const char* labels[9] = {
        "Mal forgé", "Rustique", "Ordinaire", "Soigné", "Supérieur",
        "Maître-œuvre", "Exceptionnel", "Légendaire", "Mythique"
    };
    return labels[idx];
}

int ItemQualityAndTraitSystem::powerMultiplierPercent(ItemQualityTier tier)
{
    static const int mult[9] = {75, 88, 100, 110, 120, 132, 145, 158, 172};
    return mult[std::clamp(static_cast<int>(tier), 0, 8)];
}

int ItemQualityAndTraitSystem::durabilityMultiplierPercent(ItemQualityTier tier)
{
    static const int mult[9] = {78, 90, 100, 108, 116, 126, 136, 148, 160};
    return mult[std::clamp(static_cast<int>(tier), 0, 8)];
}

int ItemQualityAndTraitSystem::priceMultiplierPercent(ItemQualityTier tier)
{
    static const int mult[9] = {60, 80, 100, 125, 155, 195, 245, 310, 400};
    return mult[std::clamp(static_cast<int>(tier), 0, 8)];
}

const NativeItemTraitSpec* ItemQualityAndTraitSystem::findTrait(int traitId)
{
    if (traitId <= 0) return nullptr;
    for (const NativeItemTraitSpec& t : allTraits())
    {
        if (t.id == traitId) return &t;
    }
    return nullptr;
}

int ItemQualityAndTraitSystem::totalPriceMultiplierPercent(const RolledItemVariant& variant)
{
    int pct = priceMultiplierPercent(variant.quality);
    int traitDelta = 0;
    if (const NativeItemTraitSpec* t1 = findTrait(variant.traitId))
    {
        traitDelta += t1->priceDeltaPercent;
    }
    if (const NativeItemTraitSpec* t2 = findTrait(variant.secondTraitId))
    {
        traitDelta += t2->priceDeltaPercent;
    }
    pct = std::max(35, (pct * std::max(50, 100 + traitDelta) + 50) / 100);
    pct = std::max(35, (pct * std::clamp(variant.worldPriceModifierPercent, 75, 140) + 50) / 100);
    return pct;
}

std::string ItemQualityAndTraitSystem::variantBadgeText(ItemQualityCategory category, const RolledItemVariant& variant)
{
    std::string parts;
    if (variant.quality != ItemQualityTier::Standard)
    {
        parts = qualityLabel(category, variant.quality);
    }
    if (const NativeItemTraitSpec* t1 = findTrait(variant.traitId))
    {
        if (!parts.empty()) parts += ", ";
        parts += t1->name;
    }
    if (const NativeItemTraitSpec* t2 = findTrait(variant.secondTraitId))
    {
        if (!parts.empty()) parts += " + ";
        parts += t2->name;
    }
    return parts;
}

std::string ItemQualityAndTraitSystem::encodeVariantIntoId(const std::string& baseItemId, const RolledItemVariant& variant)
{
    if (variant.quality == ItemQualityTier::Standard && variant.traitId == 0 && variant.secondTraitId == 0)
    {
        return baseItemId;
    }
    return baseItemId + "__v"
        + std::to_string(static_cast<int>(variant.quality))
        + "_" + std::to_string(std::max(0, variant.traitId))
        + "_" + std::to_string(std::max(0, variant.secondTraitId));
}

bool ItemQualityAndTraitSystem::decodeVariantFromId(
    const std::string& fullItemId,
    std::string& outBaseItemId,
    RolledItemVariant& outVariant
)
{
    outVariant = RolledItemVariant{};
    const std::size_t pos = fullItemId.rfind("__v");
    if (pos == std::string::npos)
    {
        outBaseItemId = fullItemId;
        return false;
    }

    outBaseItemId = fullItemId.substr(0, pos);
    const std::string payload = fullItemId.substr(pos + 3);
    const std::size_t u1 = payload.find('_');
    if (u1 == std::string::npos) return false;
    const std::size_t u2 = payload.find('_', u1 + 1);
    if (u2 == std::string::npos) return false;

    try
    {
        const int q = std::clamp(std::stoi(payload.substr(0, u1)), 0, 8);
        const int t1 = std::max(0, std::stoi(payload.substr(u1 + 1, u2 - u1 - 1)));
        const int t2 = std::max(0, std::stoi(payload.substr(u2 + 1)));
        outVariant.quality = static_cast<ItemQualityTier>(q);
        outVariant.traitId = t1;
        outVariant.secondTraitId = (t2 == t1) ? 0 : t2;
        return true;
    }
    catch (...)
    {
        outBaseItemId = fullItemId;
        outVariant = RolledItemVariant{};
        return false;
    }
}

RolledItemVariant ItemQualityAndTraitSystem::rollShopVariant(
    const Player& player,
    ShopType shopType,
    ItemQualityCategory category,
    const std::string& baseItemId,
    int cycleSeed,
    bool rareOfferSlot
)
{
    RolledItemVariant out;
    const std::string cityId = player.getCurrentCityId().empty() ? "valebrume" : player.getCurrentCityId();
    const int worldDay = std::max(0, player.getWorldDaysElapsed());
    const int level = std::max(1, player.getLevel());

    const CityEconomicPulse pulse = CityEconomyDynamicsSystem::stateFor(cityId, worldDay, 0, 0);
    const CityShopContext shopCtx = CityProfileSystem::shopContextFor(cityId, shopType);
    const int localCraftScore = CityEconomyDynamicsSystem::serviceQualityFor(cityId, worldDay, 0, 0, shopType);
    const LunarCycleForecast lunar = LunarCycleSystem::evaluate(player);
    const LunarMoonType moon = (lunar.activeMoon != LunarMoonType::None) ? lunar.activeMoon : lunar.upcomingMoon;

    // 1. Living-world price adjustment (economy pulse + city shop profile + lunar event)
    int worldPricePct = 100 + pulse.generalBuyModifierPercent + shopCtx.buyPriceModifierPercent;
    std::vector<std::string> contextReasons;
    if (pulse.generalBuyModifierPercent >= 5)
    {
        contextReasons.push_back("tension économique locale");
    }
    else if (pulse.generalBuyModifierPercent <= -5)
    {
        contextReasons.push_back("abondance locale");
    }
    if (shopCtx.specializationStrength >= 2 && !shopCtx.specializationLabel.empty())
    {
        contextReasons.push_back("savoir-faire de " + shopCtx.specializationLabel);
    }

    int qualityBias = 0; // -15 .. +28 shift on the 0..99 quality roll
    qualityBias += (localCraftScore - 50) / 3; // High craft city -> better workmanship!
    qualityBias += pulse.prosperityShift * 4;
    if (rareOfferSlot) qualityBias += 14;
    if (level >= 75) qualityBias += 4;
    if (level >= 150) qualityBias += 5;

    if (moon == LunarMoonType::BloodRed)
    {
        if (category == ItemQualityCategory::Consumable || category == ItemQualityCategory::Armor)
        {
            worldPricePct += 8;
            contextReasons.push_back("Lune de Sang (forte demande)");
        }
        else if (category == ItemQualityCategory::Weapon)
        {
            qualityBias += 6;
            contextReasons.push_back("Lune de Sang (forges en alerte)");
        }
    }
    else if (moon == LunarMoonType::ArcaneBlue && category == ItemQualityCategory::Consumable)
    {
        qualityBias += 10;
        contextReasons.push_back("Lune d'Arcane (distillations pures)");
    }
    else if (moon == LunarMoonType::SapGreen && category == ItemQualityCategory::Consumable)
    {
        qualityBias += 8;
        worldPricePct -= 5;
        contextReasons.push_back("Lune de Sève (herboristerie généreuse)");
    }
    else if (moon == LunarMoonType::PureWhite)
    {
        qualityBias += 8;
        contextReasons.push_back("Lune d'Éclat (ouvrages soignés)");
    }
    else if (moon == LunarMoonType::AmberYellow)
    {
        qualityBias += 6;
        worldPricePct -= 4;
        contextReasons.push_back("Lune d'Ambre (caravanes actives)");
    }

    out.worldPriceModifierPercent = std::clamp(worldPricePct, 80, 130);
    if (!contextReasons.empty())
    {
        out.worldContextNote = "Contexte : " + contextReasons[0];
        if (contextReasons.size() > 1) out.worldContextNote += " / " + contextReasons[1];
        out.worldContextNote += ".";
    }

    // 2. Deterministic quality roll per (city, shopType, baseItemId, cycleSeed)
    // -> When the same item returns 3 days later (cycleSeed + 1), it rolls a DIFFERENT quality & native trait!
    const std::string seedBase = cityId + "|qvar|" + std::to_string(static_cast<int>(shopType))
        + "|" + baseItemId + "|" + std::to_string(cycleSeed);
    const int roll = static_cast<int>(stableVariantHash(seedBase) % 100u) + qualityBias;

    // Under Pure White Moon, shops avoid broken/flawed stock
    const int flawedThreshold = (moon == LunarMoonType::PureWhite) ? -10 : 9;
    if (roll < flawedThreshold)
    {
        out.quality = ItemQualityTier::Flawed;
    }
    else if (roll < 27)
    {
        out.quality = ItemQualityTier::Rustic;
    }
    else if (roll < 64)
    {
        out.quality = ItemQualityTier::Standard;
    }
    else if (roll < 84)
    {
        out.quality = ItemQualityTier::Refined;
    }
    else if (roll < 95)
    {
        out.quality = ItemQualityTier::Superior;
    }
    else if (roll < 106 || level < 50)
    {
        out.quality = ItemQualityTier::Masterwork;
    }
    else if (roll < 114 || level < 125 || !rareOfferSlot)
    {
        out.quality = ItemQualityTier::Exceptional;
    }
    else
    {
        // Legendary in shops ONLY on very rare high-level special offers; Mythic remains craft/boss prestige!
        out.quality = ItemQualityTier::Legendary;
    }

    // 3. Native trait roll (defects on Flawed/Rustic, singular traits on Refined..Legendary, occasional quirks on Standard)
    const std::uint32_t traitRoll = stableVariantHash(seedBase + "|trait") % 100u;
    const std::uint32_t pickHash = stableVariantHash(seedBase + "|pick");
    const std::vector<int> defects = traitIdsFor(category, true);
    const std::vector<int> bonuses = traitIdsFor(category, false);

    if (out.quality == ItemQualityTier::Flawed && !defects.empty() && traitRoll < 65u)
    {
        out.traitId = defects[pickHash % defects.size()];
    }
    else if (out.quality == ItemQualityTier::Rustic && !defects.empty() && traitRoll < 28u)
    {
        out.traitId = defects[pickHash % defects.size()];
    }
    else if (out.quality == ItemQualityTier::Standard && !bonuses.empty() && traitRoll < 16u)
    {
        out.traitId = bonuses[pickHash % bonuses.size()];
    }
    else if (static_cast<int>(out.quality) >= static_cast<int>(ItemQualityTier::Refined) && !bonuses.empty())
    {
        const std::uint32_t chance = (static_cast<int>(out.quality) >= static_cast<int>(ItemQualityTier::Masterwork))
            ? 85u
            : ((out.quality == ItemQualityTier::Superior) ? 60u : 38u);
        if (traitRoll < chance)
        {
            out.traitId = bonuses[pickHash % bonuses.size()];
        }
        // Exceptional / Legendary pieces can rarely carry a 2nd singular native trait!
        if (static_cast<int>(out.quality) >= static_cast<int>(ItemQualityTier::Exceptional)
            && bonuses.size() > 1
            && (stableVariantHash(seedBase + "|trait2") % 100u) < 40u)
        {
            int t2 = bonuses[(pickHash / 7u + 1u) % bonuses.size()];
            if (t2 == out.traitId) t2 = bonuses[(pickHash / 7u + 2u) % bonuses.size()];
            if (t2 != out.traitId) out.secondTraitId = t2;
        }
    }

    return out;
}

RolledItemVariant ItemQualityAndTraitSystem::rollCraftVariant(
    const Player& player,
    ItemQualityCategory category,
    const std::string& blueprintId,
    int averageMaterialWeightX10,
    bool specialistArtisan,
    int craftSequenceCount
)
{
    RolledItemVariant out;
    const std::string cityId = player.getCurrentCityId().empty() ? "valebrume" : player.getCurrentCityId();
    const int worldDay = std::max(0, player.getWorldDaysElapsed());
    const ShopType workshopShop = (category == ItemQualityCategory::Consumable) ? ShopType::Alchemist : ShopType::Blacksmith;
    const int localWorkshop = CityEconomyDynamicsSystem::serviceQualityFor(cityId, worldDay, 0, 0, workshopShop);
    const LunarCycleForecast lunar = LunarCycleSystem::evaluate(player);

    // Base score driven directly by real material purity/quality (20 = normal, 30 = pure/high, 40 = exceptional, 50+ = parfait/primordial)
    int score = 45 + (averageMaterialWeightX10 - 20) * 2;
    if (specialistArtisan) score += 16;
    if (craftSequenceCount >= 5) score += 8;
    if (craftSequenceCount >= 15) score += 6;
    score += (localWorkshop - 50) / 4;
    if (lunar.activeMoon == LunarMoonType::PureWhite || lunar.activeMoon == LunarMoonType::ArcaneBlue)
    {
        score += 7;
    }

    const std::string seed = player.getName() + "|craft|" + blueprintId + "|" + std::to_string(worldDay) + "|" + std::to_string(craftSequenceCount);
    const int jitter = static_cast<int>(stableVariantHash(seed) % 25u) - 8; // -8 .. +16
    score += jitter;

    if (averageMaterialWeightX10 < 15 && score < 35)
    {
        out.quality = ItemQualityTier::Rustic;
    }
    else if (score < 52)
    {
        out.quality = ItemQualityTier::Standard;
    }
    else if (score < 66)
    {
        out.quality = ItemQualityTier::Refined;
    }
    else if (score < 80)
    {
        out.quality = ItemQualityTier::Superior;
    }
    else if (score < 94)
    {
        out.quality = ItemQualityTier::Masterwork;
    }
    else if (score < 108)
    {
        out.quality = ItemQualityTier::Exceptional;
    }
    else if (score < 122)
    {
        out.quality = ItemQualityTier::Legendary;
    }
    else
    {
        out.quality = ItemQualityTier::Mythic;
    }

    // Specialist crafting on a blueprint never falls below Masterwork (preserves existing Masterwork expectation!)
    if (specialistArtisan && static_cast<int>(out.quality) < static_cast<int>(ItemQualityTier::Masterwork))
    {
        out.quality = ItemQualityTier::Masterwork;
    }

    const std::vector<int> bonuses = traitIdsFor(category, false);
    if (!bonuses.empty() && static_cast<int>(out.quality) >= static_cast<int>(ItemQualityTier::Superior))
    {
        const std::uint32_t roll = stableVariantHash(seed + "|t1") % 100u;
        const std::uint32_t needed = (static_cast<int>(out.quality) >= static_cast<int>(ItemQualityTier::Exceptional)) ? 90u : 55u;
        if (roll < needed)
        {
            out.traitId = bonuses[stableVariantHash(seed + "|p1") % bonuses.size()];
        }
        if (static_cast<int>(out.quality) >= static_cast<int>(ItemQualityTier::Legendary) && bonuses.size() > 1)
        {
            int t2 = bonuses[(stableVariantHash(seed + "|p2") + 1u) % bonuses.size()];
            if (t2 == out.traitId) t2 = bonuses[(stableVariantHash(seed + "|p2") + 2u) % bonuses.size()];
            if (t2 != out.traitId) out.secondTraitId = t2;
        }
    }

    return out;
}

int ItemQualityAndTraitSystem::lunarResaleModifierPercent(const Player& player, ShopType shopType)
{
    const LunarCycleForecast lunar = LunarCycleSystem::evaluate(player);
    const LunarMoonType moon = (lunar.activeMoon != LunarMoonType::None) ? lunar.activeMoon : lunar.upcomingMoon;
    if (moon == LunarMoonType::AmberYellow) return 8;
    if (moon == LunarMoonType::BloodRed && (shopType == ShopType::Weapon || shopType == ShopType::Consumable || shopType == ShopType::Armor))
    {
        return 8;
    }
    if (moon == LunarMoonType::ArcaneBlue && (shopType == ShopType::Alchemist || shopType == ShopType::Consumable || shopType == ShopType::Enchanter))
    {
        return 6;
    }
    return 0;
}

Weapon ItemQualityAndTraitSystem::applyVariantToWeapon(const Weapon& baseWeapon, const RolledItemVariant& variant)
{
    if (variant.quality == ItemQualityTier::Standard && variant.traitId == 0 && variant.secondTraitId == 0)
    {
        return baseWeapon;
    }

    int dmgPct = powerMultiplierPercent(variant.quality);
    int durPct = durabilityMultiplierPercent(variant.quality);
    int critDelta = std::max(-2, (static_cast<int>(variant.quality) - 2));

    std::vector<std::string> nativeTags;
    std::vector<std::string> nativeElemTags;
    auto applyTrait = [&](int tid) {
        if (const NativeItemTraitSpec* t = findTrait(tid))
        {
            dmgPct += t->powerDeltaPercent;
            durPct += t->durabilityDeltaPercent;
            critDelta += t->secondaryDelta;
            nativeTags.push_back(t->summaryTag);
            if (!t->elementalTag.empty()) nativeElemTags.push_back(t->elementalTag);
        }
    };
    applyTrait(variant.traitId);
    applyTrait(variant.secondTraitId);

    const int pricePct = totalPriceMultiplierPercent(variant);
    const int newMin = std::max(2, (baseWeapon.getMinDamageBonus() * std::max(55, dmgPct) + 50) / 100);
    const int newMax = std::max(newMin + 2, (baseWeapon.getMaxDamageBonus() * std::max(55, dmgPct) + 50) / 100);
    const int newCrit = std::max(1, baseWeapon.getCriticalBonus() + critDelta);
    const int newDur = std::max(30, (baseWeapon.getMaxDurability() * std::max(55, durPct) + 50) / 100);
    const int newVal = std::max(5, (baseWeapon.getValue() * pricePct + 50) / 100);

    const std::string badge = variantBadgeText(ItemQualityCategory::Weapon, variant);
    std::string newDesc = baseWeapon.getDescription();
    if (!badge.empty()) newDesc += " Qualité : " + qualityLabel(ItemQualityCategory::Weapon, variant.quality) + ".";
    for (const std::string& tag : nativeTags) newDesc += " [" + tag + "]";

    const std::string savedEnch = baseWeapon.getEnchantmentsSaveText();
    Weapon result(
        badge.empty() ? baseWeapon.getName() : (baseWeapon.getName() + " — " + badge),
        newDesc,
        newVal,
        baseWeapon.getType(),
        newMin,
        newMax,
        newCrit,
        newDur
    );
    if (!savedEnch.empty()) result.loadEnchantmentsFromSaveText(savedEnch);
    for (const std::string& tag : nativeTags)
    {
        result.addEnchantment(tag);
    }
    return result;
}

Armor ItemQualityAndTraitSystem::applyVariantToArmor(const Armor& baseArmor, const RolledItemVariant& variant)
{
    if (variant.quality == ItemQualityTier::Standard && variant.traitId == 0 && variant.secondTraitId == 0)
    {
        return baseArmor;
    }

    int hpPct = powerMultiplierPercent(variant.quality);
    int durPct = durabilityMultiplierPercent(variant.quality);
    int redDelta = (static_cast<int>(variant.quality) - 2);

    std::vector<std::string> nativeTags;
    auto applyTrait = [&](int tid) {
        if (const NativeItemTraitSpec* t = findTrait(tid))
        {
            hpPct += t->powerDeltaPercent;
            durPct += t->durabilityDeltaPercent;
            redDelta += t->secondaryDelta;
            nativeTags.push_back(t->summaryTag);
        }
    };
    applyTrait(variant.traitId);
    applyTrait(variant.secondTraitId);

    const int pricePct = totalPriceMultiplierPercent(variant);
    const int newHp = std::max(10, (baseArmor.getMaxHpBonus() * std::max(55, hpPct) + 50) / 100);
    const int newRed = std::max(1, (baseArmor.getDamageReduction() * std::max(65, powerMultiplierPercent(variant.quality)) + 50) / 100 + redDelta);
    const int newDur = std::max(35, (baseArmor.getMaxDurability() * std::max(55, durPct) + 50) / 100);
    const int newVal = std::max(5, (baseArmor.getValue() * pricePct + 50) / 100);

    const std::string badge = variantBadgeText(ItemQualityCategory::Armor, variant);
    std::string newDesc = baseArmor.getDescription();
    if (!badge.empty()) newDesc += " Facture : " + qualityLabel(ItemQualityCategory::Armor, variant.quality) + ".";
    for (const std::string& tag : nativeTags) newDesc += " [" + tag + "]";

    const std::string savedEnch = baseArmor.getEnchantmentsSaveText();
    Armor result(
        badge.empty() ? baseArmor.getName() : (baseArmor.getName() + " — " + badge),
        newDesc,
        newVal,
        baseArmor.getType(),
        newHp,
        newRed,
        newDur
    );
    if (!savedEnch.empty()) result.loadEnchantmentsFromSaveText(savedEnch);
    for (const std::string& tag : nativeTags)
    {
        result.addEnchantment(tag);
    }
    return result;
}

Consumable ItemQualityAndTraitSystem::applyVariantToConsumable(const Consumable& baseConsumable, const RolledItemVariant& variant)
{
    if (variant.quality == ItemQualityTier::Standard && variant.traitId == 0 && variant.secondTraitId == 0)
    {
        return baseConsumable;
    }

    // Potions use a gentler power scale so healing % stays well balanced (78%..138%) and caps cleanly at 100% + overflow Regen!
    static const int potionScale[9] = {78, 90, 100, 108, 116, 124, 132, 140, 150};
    int effPct = potionScale[std::clamp(static_cast<int>(variant.quality), 0, 8)];

    std::vector<std::string> nativeTags;
    auto applyTrait = [&](int tid) {
        if (const NativeItemTraitSpec* t = findTrait(tid))
        {
            effPct += t->powerDeltaPercent;
            nativeTags.push_back(t->summaryTag);
        }
    };
    applyTrait(variant.traitId);
    applyTrait(variant.secondTraitId);

    int newPower = std::max(5, (baseConsumable.getPower() * std::max(55, effPct) + 50) / 100);
    bool overflowRegen = false;
    if (baseConsumable.isPercentageBasedHealing() && newPower > 100)
    {
        newPower = 100;
        overflowRegen = true;
    }

    const int pricePct = totalPriceMultiplierPercent(variant);
    const int newVal = std::max(3, (baseConsumable.getValue() * pricePct + 50) / 100);
    const std::string badge = variantBadgeText(ItemQualityCategory::Consumable, variant);

    std::string newDesc = baseConsumable.getDescription();
    if (!badge.empty()) newDesc += " Qualité : " + qualityLabel(ItemQualityCategory::Consumable, variant.quality) + ".";
    for (const std::string& tag : nativeTags) newDesc += " [" + tag + "]";
    if (overflowRegen)
    {
        newDesc += " [Excédent vital : +2 tours Régénération]";
    }

    return Consumable(
        badge.empty() ? baseConsumable.getName() : (baseConsumable.getName() + " — " + badge),
        newDesc,
        newVal,
        baseConsumable.getType(),
        newPower,
        baseConsumable.isPercentageBasedEffect()
    );
}

bool ItemQualityAndTraitSystem::isHighLegendQuality(ItemQualityTier tier)
{
    return static_cast<int>(tier) >= static_cast<int>(ItemQualityTier::Exceptional);
}

bool ItemQualityAndTraitSystem::isFlawedQuality(ItemQualityTier tier)
{
    return tier == ItemQualityTier::Flawed;
}
