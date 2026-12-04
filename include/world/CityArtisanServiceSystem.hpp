// EN: Local artisan and city-service quality profiles (blacksmith, enchanter, alchemist, transport) and regional specialties across all 10 cities.
// FR: Profils de qualité locale des artisans et services (forgeron, enchanteur, alchimiste, transport) et spécialités régionales des 10 villes.

#pragma once

#include "economy/shop/ShopType.hpp"
#include "entity/Player.hpp"

#include <string>
#include <vector>

struct BlacksmithServiceProfile
{
    int qualityScore = 50;
    std::string tierLabel;
    int repairCostModifierPercent = 0; // -14% .. +10%
    int repairCapPercent = 100;        // 85% / 92% / 100%
    bool canPerformPrecisionCare = false;
    int automatonDiscountPercent = 0;
    std::string summaryLine;
};

struct EnchanterServiceProfile
{
    int qualityScore = 50;
    std::string tierLabel;
    int breakRiskDeltaPercent = 0;     // -8 .. +6
    int transferRiskDeltaPercent = 0;  // -10 .. +7
    int backlashChanceDeltaPercent = 0;// -8 .. +5
    int priceModifierPercent = 0;      // -10% .. +8%
    std::string summaryLine;
};

struct AlchemistServiceProfile
{
    int qualityScore = 50;
    std::string tierLabel;
    int potencyBonusPercent = 0;       // 0 .. +16%
    int priceModifierPercent = 0;      // -12% .. +10%
    std::string signatureName;
    std::string signatureDescription;
    std::string signatureIngredientId;
    std::string signatureIngredientLabel;
    int signatureBasePower = 30;
    bool signaturePercentageBased = true;
    int signatureBasePrice = 65;
    std::string summaryLine;
};

struct TransportServiceProfile
{
    int qualityScore = 50;
    std::string tierLabel;
    int priceModifierPercent = 0;      // -14% .. +10%
    int bonusDistanceMarks = 0;        // 0 or 1 on caravan / guarded convoy
    int travelTaxModifierPercent = 0;  // -10% .. +5%
    std::string summaryLine;
};

struct CityRegionalSpecialty
{
    std::string cityId;
    std::string goodsName;
    ShopType primaryShopType = ShopType::Material;
    std::string description;
    std::string tradeTip;
};

namespace CityArtisanServiceSystem
{
    std::string qualityTierLabel(int qualityScore);

    // EN: Computes effective local service quality combining CityEconomyDynamicsSystem and documented local crime pressure.
    // FR: Calcule la qualité locale effective en combinant CityEconomyDynamicsSystem et la pression criminelle locale documentée.
    int effectiveServiceQuality(
        const std::string& cityId,
        int worldDay,
        int repairDaysRemaining,
        int recentEventDays,
        ShopType serviceType,
        int extraQualityDelta = 0
    );
    int effectiveServiceQualityForPlayer(const Player& player, ShopType serviceType);

    BlacksmithServiceProfile blacksmithProfile(
        const std::string& cityId,
        int worldDay,
        int repairDaysRemaining = 0,
        int recentEventDays = 0,
        int extraQualityDelta = 0
    );
    BlacksmithServiceProfile blacksmithProfileForPlayer(const Player& player);

    // EN: Calculates an RP-rounded blacksmith repair price in economy units (PF).
    // FR: Calcule le prix de réparation chez le forgeron en unités économiques (arrondi RP).
    int computeBlacksmithRepairPrice(
        const BlacksmithServiceProfile& profile,
        int missingDurability,
        int maxDurability,
        int itemValue,
        bool isArmor,
        bool isAutomatonCustomer = false
    );

    EnchanterServiceProfile enchanterProfile(
        const std::string& cityId,
        int worldDay,
        int repairDaysRemaining = 0,
        int recentEventDays = 0,
        int extraQualityDelta = 0
    );
    EnchanterServiceProfile enchanterProfileForPlayer(const Player& player);

    int adjustedEnchantmentRisk(int baseRiskPercent, const EnchanterServiceProfile& profile);
    int adjustedRuneTransferRisk(int baseRiskPercent, const EnchanterServiceProfile& profile);
    int adjustedBacklashChance(int baseChancePercent, const EnchanterServiceProfile& profile);
    int adjustedEnchanterPrice(int basePriceUnits, const EnchanterServiceProfile& profile);

    AlchemistServiceProfile alchemistProfile(
        const std::string& cityId,
        int worldDay,
        int repairDaysRemaining = 0,
        int recentEventDays = 0,
        int extraQualityDelta = 0
    );
    AlchemistServiceProfile alchemistProfileForPlayer(const Player& player);
    int adjustedAlchemistPrice(int basePriceUnits, const AlchemistServiceProfile& profile, bool suppliedLocalIngredient);
    int adjustedAlchemistPower(int basePower, const AlchemistServiceProfile& profile);

    TransportServiceProfile transportProfile(
        const std::string& cityId,
        int worldDay,
        int repairDaysRemaining = 0,
        int recentEventDays = 0,
        int extraQualityDelta = 0
    );
    TransportServiceProfile transportProfileForPlayer(const Player& player);
    int adjustedTransportPrice(int basePriceUnits, const TransportServiceProfile& profile);

    CityRegionalSpecialty regionalSpecialtyFor(const std::string& cityId);
}
