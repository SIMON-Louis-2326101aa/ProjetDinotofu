// EN: Implementation of local artisan/service quality profiles and regional specialties across Dinotofu's 10 cities.
// FR: Implémentation des profils de qualité locale des artisans/services et des spécialités régionales des 10 villes de Dinotofu.

#include "world/CityArtisanServiceSystem.hpp"

#include "economy/shop/ShopPriceRules.hpp"
#include "world/CityEconomyDynamicsSystem.hpp"
#include "world/crime/CrimeLocalImpactSystem.hpp"

#include <algorithm>
#include <cmath>

namespace
{
    int crimeQualityDeltaForPlayer(const Player& player)
    {
        return CrimeLocalImpactSystem::assess(player, player.getCurrentCityId()).serviceQualityDelta;
    }

    int linearScale(int quality, int minOut, int maxOut)
    {
        const int clamped = std::clamp(quality, 20, 98);
        const double ratio = static_cast<double>(clamped - 20) / 78.0;
        return static_cast<int>(std::lround(static_cast<double>(minOut) + ratio * static_cast<double>(maxOut - minOut)));
    }
}

std::string CityArtisanServiceSystem::qualityTierLabel(int qualityScore)
{
    if (qualityScore < 40) return "fragile / limité";
    if (qualityScore < 55) return "ordinaire";
    if (qualityScore < 70) return "correct";
    if (qualityScore < 85) return "très bon";
    return "référence locale";
}

int CityArtisanServiceSystem::effectiveServiceQuality(
    const std::string& cityId,
    int worldDay,
    int repairDaysRemaining,
    int recentEventDays,
    ShopType serviceType,
    int extraQualityDelta)
{
    const int base = CityEconomyDynamicsSystem::serviceQualityFor(
        cityId, worldDay, repairDaysRemaining, recentEventDays, serviceType);
    return std::clamp(base + extraQualityDelta, 20, 98);
}

int CityArtisanServiceSystem::effectiveServiceQualityForPlayer(const Player& player, ShopType serviceType)
{
    const int repairDays = player.getInventory().countMaterialById("city_repair_days_marker");
    const int recentEventDays = player.getInventory().countMaterialById("city_event_recent_days_marker");
    const int crimeDelta = crimeQualityDeltaForPlayer(player);
    return effectiveServiceQuality(
        player.getCurrentCityId(),
        player.getWorldDaysElapsed(),
        repairDays,
        recentEventDays,
        serviceType,
        crimeDelta
    );
}

BlacksmithServiceProfile CityArtisanServiceSystem::blacksmithProfile(
    const std::string& cityId,
    int worldDay,
    int repairDaysRemaining,
    int recentEventDays,
    int extraQualityDelta)
{
    BlacksmithServiceProfile profile;
    profile.qualityScore = effectiveServiceQuality(
        cityId, worldDay, repairDaysRemaining, recentEventDays, ShopType::Blacksmith, extraQualityDelta);
    profile.tierLabel = qualityTierLabel(profile.qualityScore);
    profile.repairCostModifierPercent = std::clamp(linearScale(profile.qualityScore, 10, -14), -14, 10);

    if (profile.qualityScore < 40) profile.repairCapPercent = 85;
    else if (profile.qualityScore < 55) profile.repairCapPercent = 92;
    else profile.repairCapPercent = 100;

    profile.canPerformPrecisionCare = profile.qualityScore >= 78;

    if (cityId == "karak_nain" || cityId == "fleche_lymerie")
    {
        profile.automatonDiscountPercent = 18;
    }
    else if (profile.qualityScore >= 75)
    {
        profile.automatonDiscountPercent = 8;
    }

    profile.summaryLine = "Qualité locale de forge : " + std::to_string(profile.qualityScore) + "/100 ("
        + profile.tierLabel + ") | restauration max " + std::to_string(profile.repairCapPercent) + "% | tarif "
        + (profile.repairCostModifierPercent <= 0 ? "" : "+")
        + std::to_string(profile.repairCostModifierPercent) + "%"
        + (profile.canPerformPrecisionCare ? " | entretien de précision disponible." : ".");
    return profile;
}

BlacksmithServiceProfile CityArtisanServiceSystem::blacksmithProfileForPlayer(const Player& player)
{
    const int repairDays = player.getInventory().countMaterialById("city_repair_days_marker");
    const int recentEventDays = player.getInventory().countMaterialById("city_event_recent_days_marker");
    return blacksmithProfile(
        player.getCurrentCityId(),
        player.getWorldDaysElapsed(),
        repairDays,
        recentEventDays,
        crimeQualityDeltaForPlayer(player)
    );
}

int CityArtisanServiceSystem::computeBlacksmithRepairPrice(
    const BlacksmithServiceProfile& profile,
    int missingDurability,
    int maxDurability,
    int itemValue,
    bool isArmor,
    bool isAutomatonCustomer)
{
    if (missingDurability <= 0 || maxDurability <= 0)
    {
        return 0;
    }

    const int missingRatioPercent = std::clamp(missingDurability * 100 / std::max(1, maxDurability), 1, 100);
    const int baseFromValue = std::max(12, itemValue * missingRatioPercent / 280);
    const int baseFromWear = std::max(8, missingDurability * (isArmor ? 11 : 10) / 10);
    int price = std::max(10, (baseFromValue + baseFromWear) / 2);

    price = std::max(8, price * (100 + profile.repairCostModifierPercent) / 100);
    if (isAutomatonCustomer && profile.automatonDiscountPercent > 0)
    {
        price = std::max(6, price * (100 - profile.automatonDiscountPercent) / 100);
    }

    return ShopPriceRules::roundBuyQuote(ShopType::Blacksmith, price);
}

EnchanterServiceProfile CityArtisanServiceSystem::enchanterProfile(
    const std::string& cityId,
    int worldDay,
    int repairDaysRemaining,
    int recentEventDays,
    int extraQualityDelta)
{
    EnchanterServiceProfile profile;
    profile.qualityScore = effectiveServiceQuality(
        cityId, worldDay, repairDaysRemaining, recentEventDays, ShopType::Enchanter, extraQualityDelta);
    profile.tierLabel = qualityTierLabel(profile.qualityScore);
    profile.breakRiskDeltaPercent = std::clamp(linearScale(profile.qualityScore, 6, -8), -8, 6);
    profile.transferRiskDeltaPercent = std::clamp(linearScale(profile.qualityScore, 7, -10), -10, 7);
    profile.backlashChanceDeltaPercent = std::clamp(linearScale(profile.qualityScore, 5, -8), -8, 5);
    profile.priceModifierPercent = std::clamp(linearScale(profile.qualityScore, 8, -10), -10, 8);

    profile.summaryLine = "Qualité locale d'enchantement : " + std::to_string(profile.qualityScore) + "/100 ("
        + profile.tierLabel + ") | risque casse "
        + (profile.breakRiskDeltaPercent <= 0 ? "" : "+") + std::to_string(profile.breakRiskDeltaPercent)
        + "% | transfert "
        + (profile.transferRiskDeltaPercent <= 0 ? "" : "+") + std::to_string(profile.transferRiskDeltaPercent)
        + "% | tarif "
        + (profile.priceModifierPercent <= 0 ? "" : "+") + std::to_string(profile.priceModifierPercent) + "%.";
    return profile;
}

EnchanterServiceProfile CityArtisanServiceSystem::enchanterProfileForPlayer(const Player& player)
{
    const int repairDays = player.getInventory().countMaterialById("city_repair_days_marker");
    const int recentEventDays = player.getInventory().countMaterialById("city_event_recent_days_marker");
    return enchanterProfile(
        player.getCurrentCityId(),
        player.getWorldDaysElapsed(),
        repairDays,
        recentEventDays,
        crimeQualityDeltaForPlayer(player)
    );
}

int CityArtisanServiceSystem::adjustedEnchantmentRisk(int baseRiskPercent, const EnchanterServiceProfile& profile)
{
    return std::clamp(baseRiskPercent + profile.breakRiskDeltaPercent, 1, 95);
}

int CityArtisanServiceSystem::adjustedRuneTransferRisk(int baseRiskPercent, const EnchanterServiceProfile& profile)
{
    return std::clamp(baseRiskPercent + profile.transferRiskDeltaPercent, 5, 88);
}

int CityArtisanServiceSystem::adjustedBacklashChance(int baseChancePercent, const EnchanterServiceProfile& profile)
{
    return std::clamp(baseChancePercent + profile.backlashChanceDeltaPercent, 8, 75);
}

int CityArtisanServiceSystem::adjustedEnchanterPrice(int basePriceUnits, const EnchanterServiceProfile& profile)
{
    const int scaled = std::max(10, basePriceUnits * (100 + profile.priceModifierPercent) / 100);
    return ShopPriceRules::roundBuyQuote(ShopType::Enchanter, scaled);
}

AlchemistServiceProfile CityArtisanServiceSystem::alchemistProfile(
    const std::string& cityId,
    int worldDay,
    int repairDaysRemaining,
    int recentEventDays,
    int extraQualityDelta)
{
    AlchemistServiceProfile profile;
    profile.qualityScore = effectiveServiceQuality(
        cityId, worldDay, repairDaysRemaining, recentEventDays, ShopType::Alchemist, extraQualityDelta);
    profile.tierLabel = qualityTierLabel(profile.qualityScore);
    profile.potencyBonusPercent = std::clamp(linearScale(profile.qualityScore, 0, 16), 0, 16);
    profile.priceModifierPercent = std::clamp(linearScale(profile.qualityScore, 10, -12), -12, 10);

    if (cityId == "lys_de_givre")
    {
        profile.signatureName = "Baume boréal de Lys-de-Givre";
        profile.signatureDescription = "Préparation d'alchimie froide très propre, réputée pour les longues expéditions glacées.";
        profile.signatureIngredientId = "mountain_blue_flower";
        profile.signatureIngredientLabel = "Fleur bleue de montagne";
        profile.signatureBasePower = 42;
        profile.signatureBasePrice = 82;
    }
    else if (cityId == "oasis_protecteur")
    {
        profile.signatureName = "Élixir de sel lunaire du Protecteur";
        profile.signatureDescription = "Remède désertique concentré qui réhydrate et referme vite les coups de chaleur ou de venin.";
        profile.signatureIngredientId = "sun_dried_clay";
        profile.signatureIngredientLabel = "Argile rouge séchée";
        profile.signatureBasePower = 42;
        profile.signatureBasePrice = 78;
    }
    else if (cityId == "umbra_noctis")
    {
        profile.signatureName = "Antivenin sombre du Voile";
        profile.signatureDescription = "Contrepoison sec et amer préparé par les apothicaires du Royaume de la Nuit.";
        profile.signatureIngredientId = "shadow_thread";
        profile.signatureIngredientLabel = "Fil d'ombre";
        profile.signatureBasePower = 38;
        profile.signatureBasePrice = 80;
    }
    else if (cityId == "fleche_lymerie")
    {
        profile.signatureName = "Distillat clair de Lymerie";
        profile.signatureDescription = "Infusion alchimique raffinée par les érudits des îles flottantes pour ménager le corps et l'esprit.";
        profile.signatureIngredientId = "arcane_dust";
        profile.signatureIngredientLabel = "Poussière arcanique";
        profile.signatureBasePower = 44;
        profile.signatureBasePrice = 88;
    }
    else if (cityId == "palentopia")
    {
        profile.signatureName = "Tonique salin d'Elymarée";
        profile.signatureDescription = "Décoction d'algues lumineuses et de sels profonds du dôme sous-marin de Palentopia.";
        profile.signatureIngredientId = "bitter_healing_leaf";
        profile.signatureIngredientLabel = "Feuille amère de soin";
        profile.signatureBasePower = 40;
        profile.signatureBasePrice = 84;
    }
    else if (cityId == "karak_nain")
    {
        profile.signatureName = "Fortifiant de galerie naine";
        profile.signatureDescription = "Breuvage épais brassé pour les mineurs et sentinelles des profondeurs de Karak-Sous-Pierre.";
        profile.signatureIngredientId = "bitter_healing_leaf";
        profile.signatureIngredientLabel = "Feuille amère de soin";
        profile.signatureBasePower = 38;
        profile.signatureBasePrice = 74;
    }
    else if (cityId == "rocheveille")
    {
        profile.signatureName = "Cataplasme minier de Rocheveille";
        profile.signatureDescription = "Préparation robuste contre les coupures et la poussière des galeries.";
        profile.signatureIngredientId = "bitter_healing_leaf";
        profile.signatureIngredientLabel = "Feuille amère de soin";
        profile.signatureBasePower = 34;
        profile.signatureBasePrice = 66;
    }
    else if (cityId == "port_lanterne")
    {
        profile.signatureName = "Tonique de traversée de Port-Lanterne";
        profile.signatureDescription = "Mélange d'épices importées vendu aux équipages et caravaniers avant un départ.";
        profile.signatureIngredientId = "bitter_healing_leaf";
        profile.signatureIngredientLabel = "Feuille amère de soin";
        profile.signatureBasePower = 36;
        profile.signatureBasePrice = 72;
    }
    else if (cityId == "bastion_pyrite")
    {
        profile.signatureName = "Breuvage âcre de Pyrite";
        profile.signatureDescription = "Remède de mercenaire qui pique la gorge mais remet debout sans poser de questions.";
        profile.signatureIngredientId = "slime_residue";
        profile.signatureIngredientLabel = "Résidu de slime";
        profile.signatureBasePower = 36;
        profile.signatureBasePrice = 70;
    }
    else
    {
        profile.signatureName = "Décoction de route de Valebrume";
        profile.signatureDescription = "Soin d'herboriste simple, propre et fiable pour les premiers trajets hors de Valebrume.";
        profile.signatureIngredientId = "bitter_healing_leaf";
        profile.signatureIngredientLabel = "Feuille amère de soin";
        profile.signatureBasePower = 32;
        profile.signatureBasePrice = 60;
    }

    profile.summaryLine = "Qualité locale d'alchimie : " + std::to_string(profile.qualityScore) + "/100 ("
        + profile.tierLabel + ") | efficacité +" + std::to_string(profile.potencyBonusPercent) + "% | tarif "
        + (profile.priceModifierPercent <= 0 ? "" : "+") + std::to_string(profile.priceModifierPercent)
        + "% | formule locale : " + profile.signatureName + ".";
    return profile;
}

AlchemistServiceProfile CityArtisanServiceSystem::alchemistProfileForPlayer(const Player& player)
{
    const int repairDays = player.getInventory().countMaterialById("city_repair_days_marker");
    const int recentEventDays = player.getInventory().countMaterialById("city_event_recent_days_marker");
    return alchemistProfile(
        player.getCurrentCityId(),
        player.getWorldDaysElapsed(),
        repairDays,
        recentEventDays,
        crimeQualityDeltaForPlayer(player)
    );
}

int CityArtisanServiceSystem::adjustedAlchemistPrice(
    int basePriceUnits,
    const AlchemistServiceProfile& profile,
    bool suppliedLocalIngredient)
{
    int price = std::max(10, basePriceUnits * (100 + profile.priceModifierPercent) / 100);
    if (suppliedLocalIngredient)
    {
        price = std::max(8, price * 72 / 100);
    }
    return ShopPriceRules::roundBuyQuote(ShopType::Alchemist, price);
}

int CityArtisanServiceSystem::adjustedAlchemistPower(int basePower, const AlchemistServiceProfile& profile)
{
    const int boosted = static_cast<int>(std::lround(
        static_cast<double>(std::max(1, basePower)) * (100.0 + static_cast<double>(profile.potencyBonusPercent)) / 100.0
    ));
    return std::max(basePower, boosted);
}

TransportServiceProfile CityArtisanServiceSystem::transportProfile(
    const std::string& cityId,
    int worldDay,
    int repairDaysRemaining,
    int recentEventDays,
    int extraQualityDelta)
{
    TransportServiceProfile profile;
    profile.qualityScore = effectiveServiceQuality(
        cityId, worldDay, repairDaysRemaining, recentEventDays, ShopType::Transport, extraQualityDelta);
    profile.tierLabel = qualityTierLabel(profile.qualityScore);
    profile.priceModifierPercent = std::clamp(linearScale(profile.qualityScore, 10, -14), -14, 10);
    profile.bonusDistanceMarks = profile.qualityScore >= 78 ? 1 : 0;
    profile.travelTaxModifierPercent = std::clamp(linearScale(profile.qualityScore, 5, -10), -10, 5);

    profile.summaryLine = "Qualité locale du relais : " + std::to_string(profile.qualityScore) + "/100 ("
        + profile.tierLabel + ") | tarif "
        + (profile.priceModifierPercent <= 0 ? "" : "+") + std::to_string(profile.priceModifierPercent) + "%"
        + (profile.bonusDistanceMarks > 0 ? " | caravanes/convois : +1 marque de distance." : ".");
    return profile;
}

TransportServiceProfile CityArtisanServiceSystem::transportProfileForPlayer(const Player& player)
{
    const int repairDays = player.getInventory().countMaterialById("city_repair_days_marker");
    const int recentEventDays = player.getInventory().countMaterialById("city_event_recent_days_marker");
    return transportProfile(
        player.getCurrentCityId(),
        player.getWorldDaysElapsed(),
        repairDays,
        recentEventDays,
        crimeQualityDeltaForPlayer(player)
    );
}

int CityArtisanServiceSystem::adjustedTransportPrice(int basePriceUnits, const TransportServiceProfile& profile)
{
    const int scaled = std::max(10, basePriceUnits * (100 + profile.priceModifierPercent) / 100);
    return ShopPriceRules::roundBuyQuote(ShopType::Transport, scaled);
}

CityRegionalSpecialty CityArtisanServiceSystem::regionalSpecialtyFor(const std::string& cityId)
{
    if (cityId == "rocheveille")
    {
        return {
            "rocheveille",
            "Acier minier et outils renforcés",
            ShopType::Blacksmith,
            "Lingots de fer froid et pièces de forge lourde sortis des galeries de Rocheveille.",
            "Très demandé dans les villes marchandes ou en reconstruction."
        };
    }
    if (cityId == "port_lanterne")
    {
        return {
            "port_lanterne",
            "Épices maritimes et affrètements de route",
            ShopType::Transport,
            "Sels marins, cordages et départs de convois vers plusieurs royaumes.",
            "Meilleur point du réseau pour préparer un long trajet ou écouler des matériaux bruts."
        };
    }
    if (cityId == "lys_de_givre")
    {
        return {
            "lys_de_givre",
            "Essences boréales et gravures froides",
            ShopType::Enchanter,
            "Baumes antigel et runes stabilisées pour les expéditions extrêmes du nord.",
            "Référence pour les préparations d'alchimie froide et les enchantements délicats."
        };
    }
    if (cityId == "karak_nain")
    {
        return {
            "karak_nain",
            "Alliages profonds et pièces d'automates",
            ShopType::Blacksmith,
            "Travail monumental des forges naines : plaques épaisses, marteaux et entretien de châssis.",
            "Référence absolue pour la réparation lourde et l'entretien des Automates de forge."
        };
    }
    if (cityId == "oasis_protecteur")
    {
        return {
            "oasis_protecteur",
            "Sel lunaire et antidotes des sables",
            ShopType::Alchemist,
            "Remèdes désertiques, verre des dunes et guides caravaniers du Royaume Protecteur.",
            "Idéal pour faire le plein d'antidotes et de préparations avant les zones arides."
        };
    }
    if (cityId == "bastion_pyrite")
    {
        return {
            "bastion_pyrite",
            "Contrats de raid et troc frontalier",
            ShopType::BlackMarket,
            "Armes rugueuses, fer sombre et échanges discrets de l'Empire de Pyrite.",
            "Intéressant pour les équipements agressifs et le marché parallèle, mais peu sûr."
        };
    }
    if (cityId == "umbra_noctis")
    {
        return {
            "umbra_noctis",
            "Lames fines et venins nocturnes",
            ShopType::Weapon,
            "Dagues équilibrées, pierre lunaire et préparations discrètes du Royaume de la Nuit.",
            "Référence pour l'équipement léger, les poisons et les renseignements discrets."
        };
    }
    if (cityId == "palentopia")
    {
        return {
            "palentopia",
            "Coraux lumineux et arcanes d'Elymarée",
            ShopType::Enchanter,
            "Perles profondes, sels bleus et gravures marines très stables sous le dôme.",
            "Haut lieu d'enchantement et d'achat de composants rares venus des abysses."
        };
    }
    if (cityId == "fleche_lymerie")
    {
        return {
            "fleche_lymerie",
            "Haute runologie et ingénierie arcanique",
            ShopType::Enchanter,
            "Grimoires d'altitude, stabilisateurs de mana et ateliers de précision des îles flottantes.",
            "Meilleure stabilité d'enchantement et d'étude savante de tout le continent."
        };
    }
    return {
        "valebrume",
        "Résines de route et fournitures d'aventurier",
        ShopType::Material,
        "Plantes communes, bois travaillé et matériel simple adapté aux premiers contrats.",
        "Point d'équilibre modeste et fiable pour s'équiper sans surpayer."
    };
}
