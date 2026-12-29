// EN: Shop catalog dynamics, temporary merchants, promotions, vendor dialogues, opening schedules, and local pricing modifiers.
// FR: Dynamique des stocks boutique, marchands temporaires, promotions, dialogues vendeurs, horaires d'ouverture et modificateurs locaux de prix.

#include "interface/menu/shop/ShopCatalogAndVendorSupport.hpp"
#include "interface/menu/shop/ShopCityServiceMenu.hpp"

#include "combat/system/CombatClassSystem.hpp"
#include "economy/Money.hpp"
#include "economy/shop/DynamicGearAndBlueprintSystem.hpp"
#include "economy/shop/ShopCatalog.hpp"
#include "economy/shop/ShopItemCategory.hpp"
#include "economy/shop/ShopPriceRules.hpp"
#include "economy/shop/ShopTransactionSystem.hpp"
#include "item/weapon/WeaponCatalog.hpp"
#include "story/StoryCampaign.hpp"
#include "world/CityEconomyDynamicsSystem.hpp"
#include "world/CityProfileSystem.hpp"
#include "world/CityStockDynamicsSystem.hpp"
#include "world/LocalReputationSystem.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

using ShopCityServiceMenu::CityEventOfDay;
using ShopCityServiceMenu::cityEventForAbsoluteDay;
using ShopCityServiceMenu::cityRepairDaysRemaining;
using ShopCityServiceMenu::hasRoyalBonusCityEventToday;
using ShopCityServiceMenu::kCityEconomyDiscountCapPercent;

namespace ShopMenuSupport
{
    std::string getVendorNameForShop(ShopType type);

    void applyLocalStockDynamics(const Player& player, std::vector<ShopInventory>& shops)
    {
        const int repairDays = player.getInventory().countMaterialById("city_repair_days_marker");
        const int recentEventDays = player.getInventory().countMaterialById("city_event_recent_days_marker");
        for (ShopInventory& shop : shops)
        {
            CityStockDynamicsSystem::applyToShop(
                player.getCurrentCityId(),
                player.getWorldDaysElapsed(),
                repairDays,
                recentEventDays,
                shop);
            DynamicGearAndBlueprintSystem::augmentShopForPlayer(player, shop);
        }
    }

    std::uint32_t stableShopHash(const std::string& value)
    {
        std::uint32_t hash = 2166136261u;
        for (unsigned char c : value)
        {
            hash ^= c;
            hash *= 16777619u;
        }
        return hash;
    }


    bool tryCreateWeaponPreviewForShopItem(const ShopItem& item, Weapon& outWeapon)
    {
        const std::string& id = item.getId();
        if (DynamicGearAndBlueprintSystem::tryCreateDynamicWeapon(id, outWeapon))
        {
            return true;
        }
        if (id == "rusty_sword") outWeapon = WeaponCatalog::createRustySword();
        else if (id == "training_dagger") outWeapon = WeaponCatalog::createTrainingDagger();
        else if (id == "training_spear") outWeapon = WeaponCatalog::createTrainingSpear();
        else if (id == "training_bow") outWeapon = WeaponCatalog::createTrainingBow();
        else if (id == "training_crossbow") outWeapon = WeaponCatalog::createTrainingCrossbow();
        else if (id == "training_throwing_bandolier") outWeapon = WeaponCatalog::createTrainingThrowingBandolier();
        else if (id == "training_staff") outWeapon = WeaponCatalog::createTrainingStaff();
        else if (id == "heavy_training_axe") outWeapon = WeaponCatalog::createHeavyTrainingAxe();
        else if (id == "iron_sword") outWeapon = WeaponCatalog::createIronSword();
        else if (id == "reinforced_dagger") outWeapon = WeaponCatalog::createReinforcedDagger();
        else if (id == "guard_spear") outWeapon = WeaponCatalog::createGuardSpear();
        else if (id == "hunting_bow") outWeapon = WeaponCatalog::createHuntingBow();
        else if (id == "apprentice_staff") outWeapon = WeaponCatalog::createApprenticeStaff();
        else if (id == "heavy_iron_axe") outWeapon = WeaponCatalog::createHeavyIronAxe();
        else if (id == "workshop_hammer") outWeapon = WeaponCatalog::createWorkshopHammer();
        else if (id == "patrol_crossbow") outWeapon = WeaponCatalog::createPatrolCrossbow();
        else if (id == "balanced_rapier") outWeapon = WeaponCatalog::createBalancedRapier();
        else if (id == "mercenary_sabre") outWeapon = WeaponCatalog::createMercenarySabre();
        else if (id == "curved_ambush_dagger") outWeapon = WeaponCatalog::createCurvedAmbushDagger();
        else if (id == "militia_longbow") outWeapon = WeaponCatalog::createMilitiaLongbow();
        else if (id == "bound_oak_staff") outWeapon = WeaponCatalog::createBoundOakStaff();
        else if (id == "runic_iron_blade") outWeapon = WeaponCatalog::createRunicIronBlade();
        else if (id == "amber_edge_dagger") outWeapon = WeaponCatalog::createAmberEdgeDagger();
        else if (id == "ashen_longbow") outWeapon = WeaponCatalog::createAshenLongbow();
        else if (id == "channeling_scepter") outWeapon = WeaponCatalog::createChannelingScepter();
        else if (id == "relay_falchion") outWeapon = WeaponCatalog::createRelayFalchion();
        else if (id == "whistling_mine_hammer") outWeapon = WeaponCatalog::createWhistlingMineHammer();
        else if (id == "singing_resin_staff") outWeapon = WeaponCatalog::createSingingResinStaff();
        else if (id == "cold_lantern_bow") outWeapon = WeaponCatalog::createColdLanternBow();
        else if (id == "red_clay_sabre") outWeapon = WeaponCatalog::createRedClaySabre();
        else if (id == "broken_map_dagger") outWeapon = WeaponCatalog::createBrokenMapDagger();
        else if (id == "firefly_iron_rapier") outWeapon = WeaponCatalog::createFireflyIronRapier();
        else if (id == "drowned_ledger_mace") outWeapon = WeaponCatalog::createDrownedLedgerMace();
        else if (id == "grey_cliff_spear") outWeapon = WeaponCatalog::createGreyCliffSpear();
        else if (id == "broken_carnival_whip") outWeapon = WeaponCatalog::createBrokenCarnivalWhip();
        else return false;
        return true;
    }

    std::string shopWeaponClassCompatibilityTag(const Player& player, const ShopItem& item)
    {
        if (item.getCategory() != ShopItemCategory::Weapon)
        {
            return "";
        }
        Weapon preview;
        if (!tryCreateWeaponPreviewForShopItem(item, preview))
        {
            return "";
        }
        if (CombatClassSystem::hasWeaponAffinity(player, preview.getType(), preview.getName()))
        {
            return " [bonus de classe]";
        }
        if (CombatClassSystem::getWeaponHandlingAccuracyAdjustment(player, preview.getType(), preview.getName()) < 0
            || CombatClassSystem::getWeaponHandlingDamagePercent(player, preview.getType(), preview.getName()) < 100)
        {
            return " [malus de classe]";
        }
        return "";
    }

    std::string shopWeaponClassCompatibilityLine(const Player& player, const ShopItem& item)
    {
        Weapon preview;
        if (item.getCategory() != ShopItemCategory::Weapon || !tryCreateWeaponPreviewForShopItem(item, preview))
        {
            return "";
        }
        if (CombatClassSystem::hasWeaponAffinity(player, preview.getType(), preview.getName()))
        {
            return "Bonus de classe : " + CombatClassSystem::getWeaponAffinityLabel(player, preview.getType(), preview.getName()) + ".";
        }
        if (CombatClassSystem::getWeaponHandlingAccuracyAdjustment(player, preview.getType(), preview.getName()) < 0
            || CombatClassSystem::getWeaponHandlingDamagePercent(player, preview.getType(), preview.getName()) < 100)
        {
            return "Malus de classe : " + CombatClassSystem::getWeaponHandlingLabel(player, preview.getType(), preview.getName()) + ".";
        }
        return "";
    }

    std::string ownedWeaponClassCompatibilityTag(const Player& player, const Weapon& weapon)
    {
        if (CombatClassSystem::hasWeaponAffinity(player, weapon.getType(), weapon.getName()))
        {
            return " [bonus de classe]";
        }
        if (CombatClassSystem::getWeaponHandlingAccuracyAdjustment(player, weapon.getType(), weapon.getName()) < 0
            || CombatClassSystem::getWeaponHandlingDamagePercent(player, weapon.getType(), weapon.getName()) < 100)
        {
            return " [malus de classe]";
        }
        return "";
    }

    int prunigilMerchantTrustScore(const Player& player)
    {
        int completed = 0;
        int failed = 0;
        for (const Quest& quest : player.getQuestLog().getQuests())
        {
            if (quest.client != "Prunigil le marchand") continue;
            if (quest.turnedIn) ++completed;
            if (quest.failed) ++failed;
        }
        return std::max(0, completed * 2 - failed * 2);
    }

    struct TemporaryMerchantDefinition
    {
        std::string name;
        std::string sellingStyle;
        ShopType sourceType = ShopType::Unknown;
        int requiredTrust = 0;
        int cycleLengthDays = 7;
        int activeDays = 2;
        int offset = 0;
        int itemCount = 4;
    };

    bool temporaryMerchantIsPresent(const TemporaryMerchantDefinition& definition, int day)
    {
        const int cycle = std::max(1, definition.cycleLengthDays);
        const int normalized = ((day + definition.offset) % cycle + cycle) % cycle;
        return normalized < std::max(1, definition.activeDays);
    }

    ShopInventory buildTemporaryMerchantShop(const TemporaryMerchantDefinition& definition, int day)
    {
        ShopInventory source = ShopCatalog::createPreviewShop(definition.sourceType);
        ShopInventory temporary(
            definition.sourceType,
            definition.name + " — " + definition.sellingStyle
        );

        const std::vector<ShopItem>& sourceItems = source.getItems();
        if (sourceItems.empty()) return temporary;

        const int wanted = std::min(definition.itemCount, static_cast<int>(sourceItems.size()));
        const int cycleIndex = (day + definition.offset) / std::max(1, definition.cycleLengthDays);
        const std::size_t start = static_cast<std::size_t>((stableShopHash(definition.name) + static_cast<std::uint32_t>(cycleIndex)) % sourceItems.size());
        for (int i = 0; i < wanted; ++i)
        {
            temporary.addItem(sourceItems[(start + static_cast<std::size_t>(i)) % sourceItems.size()]);
        }
        return temporary;
    }

    void appendTemporaryRecommendedShops(const Player& player, std::vector<ShopInventory>& shops)
    {
        const int trust = prunigilMerchantTrustScore(player);

        const std::vector<TemporaryMerchantDefinition> definitions = {
            {"Mirette la couturière", "vente posée, tissus et protections adaptées", ShopType::Armor, 6, 8, 2, 1, 4},
            {"Caldor le porteur de caisses", "vente rapide de lots utiles avant le départ", ShopType::Material, 12, 9, 3, 4, 5},
            {"Éliane du vieux pont", "vente prudente de plantes et provisions de route", ShopType::Plant, 12, 10, 2, 2, 4},
            {"Bruma la réparatrice de selles", "vente technique de réparation et d'équipement de trajet", ShopType::Material, 20, 12, 3, 7, 5}
        };

        const int day = std::max(0, player.getWorldDaysElapsed());
        for (const TemporaryMerchantDefinition& definition : definitions)
        {
            if (trust < definition.requiredTrust || !temporaryMerchantIsPresent(definition, day)) continue;
            shops.push_back(buildTemporaryMerchantShop(definition, day));
        }

        // Ces deux présences ne dépendent pas de Prunigil : elles sont ouvertes par une vraie rencontre de terrain.
        if (player.hasTitle("Témoin du marchand bleu")
            && player.getExplorationSceneCooldownRemainingDays("legendary_merchant_hero_villager") >= 34)
        {
            TemporaryMerchantDefinition hero;
            hero.name = "Hero Villager";
            hero.sellingStyle = "équipement héroïque, reliques d'expédition et défis déraisonnables";
            hero.sourceType = ShopType::Weapon;
            hero.itemCount = 6;
            ShopInventory heroShop = buildTemporaryMerchantShop(hero, day);
            const std::uint32_t potionRoll = stableShopHash("hero_villager_lucky_stock")
                + static_cast<std::uint32_t>(day / 7);
            if (potionRoll % 100 < 55)
            {
                heroShop.addItem(ShopItem(
                    "lucky_potion",
                    "Lucky Potion",
                    "Potion rare qui accorde plusieurs bonus aléatoires pendant trois tours.",
                    ShopItemCategory::Consumable,
                    285,
                    85,
                    1
                ));
            }
            if ((potionRoll / 3) % 100 < 45)
            {
                heroShop.addItem(ShopItem(
                    "unlucky_potion",
                    "Unlucky Potion",
                    "Fiole lancée sur une cible : malus aléatoires pendant trois tours, ou trois ennemis faibles dans de rares cas.",
                    ShopItemCategory::Consumable,
                    305,
                    90,
                    1
                ));
            }
            shops.push_back(heroShop);
        }

        if (player.hasTitle("Les deux du même comptoir")
            && player.getExplorationSceneCooldownRemainingDays("legendary_merchant_bob_maurice") >= 12)
        {
            TemporaryMerchantDefinition duo;
            duo.name = "Bob et Maurice";
            duo.sellingStyle = "caisses risquées, lots imprévisibles et provisions censées limiter les dégâts";
            duo.sourceType = ShopType::Consumable;
            duo.itemCount = 6;
            shops.push_back(buildTemporaryMerchantShop(duo, day));
        }
    }

    bool isTemporaryRecommendedShop(const ShopInventory& shop)
    {
        return shop.getName().find(" — ") != std::string::npos;
    }

    bool isSpecialLegendaryMerchantShop(const ShopInventory& shop)
    {
        return shop.getName().rfind("Hero Villager — ", 0) == 0
            || shop.getName().rfind("Bob et Maurice — ", 0) == 0;
    }

    std::string temporaryMerchantDisplayName(const ShopInventory& shop)
    {
        const std::size_t separator = shop.getName().find(" — ");
        if (separator == std::string::npos) return getVendorNameForShop(shop.getType());
        return shop.getName().substr(0, separator);
    }

    std::string temporaryMerchantSellingStyle(const ShopInventory& shop)
    {
        const std::size_t separator = shop.getName().find(" — ");
        if (separator == std::string::npos) return "vente itinérante";
        return shop.getName().substr(separator + std::string(" — ").size());
    }


    std::vector<std::string> promotionPreferredItemIds(ShopType type)
    {
        switch (type)
        {
            case ShopType::MonsterMaterial: return {"goblin_ear", "wolf_fang"};
            case ShopType::Material: return {"rusted_metal_fragment", "worn_leather_piece"};
            case ShopType::Plant: return {"bitter_healing_leaf"};
            case ShopType::Armor: return {"worn_leather_armor"};
            case ShopType::Weapon: return {"rusty_sword", "training_bow"};
            case ShopType::Consumable: return {"survival_ration", "minor_healing_potion"};
            case ShopType::Library: return {"common_goblin_notes", "basic_magic_manual"};
            case ShopType::Blacksmith: return {"rusted_metal_fragment", "weak_repair_kit"};
            case ShopType::Alchemist: return {"minor_healing_potion", "antidote_potion"};
            case ShopType::Enchanter: return {"arcane_dust", "runic_stabilizer"};
            case ShopType::CityService: return {"city_service_stamp", "local_service_letter", "municipal_proof_letter"};
            case ShopType::Lodging: return {"survival_ration", "fire_lantern"};
            case ShopType::Transport: return {"survival_ration", "travel_distance_mark"};
            case ShopType::Church: return {"holy_water_vial", "sanctuary_candle"};
            case ShopType::BlackMarket: return {"black_market_barter_seal"};
            default: return {};
        }
    }

    ShopPromotionOffer promotionForShop(const ShopInventory& shop, const Player& player)
    {
        ShopPromotionOffer offer;
        if (shop.getType() == ShopType::Unknown || shop.getItems().empty()) return offer;

        const int day = std::max(0, player.getWorldDaysElapsed());
        const std::uint32_t shopHash = stableShopHash(shop.getName());
        const int startWeekday = static_cast<int>(shopHash % 7u);
        const int weekday = day % 7;
        const int delta = (weekday - startWeekday + 7) % 7;
        if (delta >= 3) return offer;

        const int cycleAnchorDay = day - delta;
        const int cycleIndex = cycleAnchorDay >= 0 ? cycleAnchorDay / 7 : -1;
        std::vector<std::string> availableIds;
        const std::vector<std::string> preferredIds = promotionPreferredItemIds(shop.getType());
        for (const std::string& preferredId : preferredIds)
        {
            for (const ShopItem& item : shop.getItems())
            {
                if (item.getId() == preferredId
                    && item.getBuyPrice() > 0
                    && ShopTransactionSystem::canBeBoughtNow(item)
                    && !item.isSoldOut())
                {
                    availableIds.push_back(preferredId);
                    break;
                }
            }
        }
        if (availableIds.empty())
        {
            for (const ShopItem& item : shop.getItems())
            {
                if (item.getBuyPrice() > 0
                    && ShopTransactionSystem::canBeBoughtNow(item)
                    && !item.isSoldOut())
                {
                    availableIds.push_back(item.getId());
                }
            }
        }
        if (availableIds.empty()) return offer;

        const std::size_t itemIndex = static_cast<std::size_t>((shopHash + static_cast<std::uint32_t>(cycleIndex + 31)) % availableIds.size());
        offer.itemId = availableIds[itemIndex];
        for (const ShopItem& item : shop.getItems())
        {
            if (item.getId() == offer.itemId)
            {
                offer.itemName = item.getName();
                break;
            }
        }

        const std::uint32_t cycleHash = stableShopHash(shop.getName() + "#" + std::to_string(cycleAnchorDay));
        offer.active = true;
        offer.clearance = cycleHash % 3u == 0u;
        offer.discountPercent = offer.clearance
            ? 18 + static_cast<int>(cycleHash % 8u)
            : 10 + static_cast<int>(cycleHash % 6u);
        offer.dayInOffer = delta + 1;
        offer.daysRemaining = 3 - delta;
        offer.quantityLimit = offer.clearance ? 2 + static_cast<int>((cycleHash / 7u) % 4u) : -1;
        offer.purchaseKey = "promo:" + shop.getName() + ":" + std::to_string(cycleAnchorDay) + ":" + offer.itemId;
        offer.purchasedQuantity = player.getShopPromotionPurchaseCount(offer.purchaseKey);
        return offer;
    }

    bool shopMatchesChapterThreeRoute(ShopType type, const std::string& route)
    {
        if (route == "commerce")
        {
            return type == ShopType::Material || type == ShopType::MonsterMaterial
                || type == ShopType::Weapon || type == ShopType::Armor
                || type == ShopType::Blacksmith || type == ShopType::Transport;
        }
        if (route == "secours")
        {
            return type == ShopType::Plant || type == ShopType::Consumable
                || type == ShopType::Alchemist || type == ShopType::Church
                || type == ShopType::Lodging || type == ShopType::CityService;
        }
        if (route == "recherche")
        {
            return type == ShopType::Library || type == ShopType::Alchemist
                || type == ShopType::Enchanter || type == ShopType::MonsterMaterial
                || type == ShopType::Material;
        }
        return false;
    }

    void applyChapterThreeShopConsequences(const Player& player, std::vector<ShopInventory>& shops)
    {
        if (!player.hasStoryModeStarted() || player.getStoryChapter() < 3)
        {
            return;
        }

        const std::string route = StoryCampaign::getChapterThreeRouteChoice(player);
        const std::string convoy = StoryCampaign::getChapterThreeConvoyDecision(player);

        for (ShopInventory& shop : shops)
        {
            int stockBonus = shopMatchesChapterThreeRoute(shop.getType(), route) ? 1 : 0;
            if (convoy == "marchandises") ++stockBonus;
            else if (convoy == "preuves" && (shop.getType() == ShopType::Library || shop.getType() == ShopType::Alchemist || shop.getType() == ShopType::Enchanter)) ++stockBonus;

            if (stockBonus <= 0) continue;
            for (ShopItem& item : shop.getMutableItems())
            {
                item.addStock(stockBonus);
            }
        }
    }


    std::string formatEquipmentDurabilityText(int durability, int maxDurability)
    {
        if (maxDurability < 0)
        {
            return "Durabilité : indestructible";
        }

        std::string result = "Durabilité : " + std::to_string(std::max(0, durability)) + "/" + std::to_string(std::max(0, maxDurability));
        if (durability <= 0)
        {
            result += " (cassé)";
        }
        else if (durability * 100 <= maxDurability * 25)
        {
            result += " (très abîmé)";
        }
        else if (durability * 100 <= maxDurability * 50)
        {
            result += " (abîmé)";
        }
        return result;
    }


    std::string getVendorNameForShop(ShopType type)
    {
        switch (type)
        {
            case ShopType::MonsterMaterial:
                return "Vendeur de composants";
            case ShopType::Material:
                return "Vendeur de matériaux";
            case ShopType::Plant:
                return "Herboriste";
            case ShopType::Armor:
                return "Armurier";
            case ShopType::Weapon:
                return "Vendeur d'armes";
            case ShopType::Consumable:
                return "Vendeur de consommables";
            case ShopType::Library:
                return "Bibliothécaire";
            case ShopType::Blacksmith:
                return "Forgeron";
            case ShopType::Alchemist:
                return "Alchimiste";
            case ShopType::Enchanter:
                return "Enchanteur";
            case ShopType::CityService:
                return "Scribe Ysolde";
            case ShopType::Lodging:
                return "Tavia l'aubergiste";
            case ShopType::Transport:
                return "Noro le palefrenier";
            case ShopType::Church:
                return "Sœur Maëlys l’exorciste";
            case ShopType::BlackMarket:
                return "Contact du marché noir";
            default:
                return "Marchand inquiet";
        }
    }


    std::string chooseRandomLine(const std::vector<std::string>& lines)
    {
        if (lines.empty())
        {
            return "";
        }

        static std::mt19937 generator(std::random_device{}());
        std::uniform_int_distribution<int> distribution(0, static_cast<int>(lines.size()) - 1);
        return lines[distribution(generator)];
    }

    std::string chooseShopIntroLine(ShopType type)
    {
        if (type == ShopType::CityService)
        {
            return chooseRandomLine({
                "Le scribe tamponne trois papiers avant même de lever les yeux. Ici, l'aventure commence par une file d'attente.",
                "Un guichet grince, une plume gratte, et quelqu'un murmure qu'un formulaire mal rempli peut tuer une quête plus vite qu'un gobelin.",
                "Le bureau sent l'encre, la cire et la peur administrative. Étrangement, c'est presque rassurant."
            });
        }

        if (type == ShopType::Lodging)
        {
            return chooseRandomLine({
                "Tavia essuie le comptoir : repas, lits, plaintes et rumeurs passent tous par la même table collante.",
                "L'auberge bruisse de voyageurs. Certains viennent dormir, d'autres viennent juste prouver qu'ils savent lire l'addition.",
                "Une marmite chante au fond. Personne ne sait si c'est bon signe, mais au moins ça sent meilleur que la route."
            });
        }

        if (type == ShopType::Transport)
        {
            return chooseRandomLine({
                "Noro parle de roues, de ponts, de pass et de gardes comme si chaque trajet était une négociation avec le hasard.",
                "Une carte de routes est couverte de traits rouges. Noro dit que ce sont les détours sûrs, puis ajoute qu'il n'y a pas vraiment de routes sûres.",
                "Le relais sent la paille et la boue. Très peu héroïque, mais très utile pour éviter de mourir entre deux villages."
            });
        }

        if (type == ShopType::Church)
        {
            return chooseRandomLine({
                "L'église est calme, mais pas vide : Sœur Maëlys surveille les cierges comme s'ils pouvaient mentir.",
                "Père Orwan parle bas près de l'autel, tandis que Frère Calixte range des notes de bénédiction.",
                "L'odeur de cire, d'encens et de pierre froide couvre presque celle des problèmes maudits."
            });
        }

        if (type == ShopType::BlackMarket)
        {
            return chooseRandomLine({
                "Un rideau se ferme derrière toi. Le contact ne demande pas ton nom, ce qui est rarement bon signe.",
                "Le contact tapote le comptoir : ici, les garanties durent moins longtemps que les mensonges.",
                "Une odeur de métal froid flotte dans l'air. Même les prix ont l'air de cacher quelque chose."
            });
        }

        if (type == ShopType::Library)
        {
            return chooseRandomLine({
                "La bibliothécaire relève les yeux : les livres dangereux sont rangés assez haut pour décourager les idiots motivés.",
                "Des pages bougent toutes seules dans un coin. Personne ne commente, donc tu fais pareil.",
                "Le silence ici pèse plus lourd qu'une armure, mais au moins il ne coûte pas encore de taxe."
            });
        }

        if (type == ShopType::Weapon || type == ShopType::Blacksmith)
        {
            return chooseRandomLine({
                "Le métal chante derrière le comptoir. Le vendeur sourit comme si une bonne lame réglait tous les débats.",
                "On te jauge les bras avant de te montrer les articles. Apparemment, le style ne suffit pas à porter une hache.",
                "Un client teste une lame dans le vide. Tout le monde fait semblant que c'était maîtrisé."
            });
        }

        if (type == ShopType::Armor)
        {
            return chooseRandomLine({
                "L'armurier tape sur une cuirasse : si ça sonne creux, c'est soit fragile, soit toi dedans.",
                "Des protections cabossées attendent réparation. Certaines ont clairement vécu une meilleure histoire que leur propriétaire.",
                "Le vendeur inspecte tes épaules comme s'il savait déjà où le prochain monstre va mordre."
            });
        }

        if (type == ShopType::Enchanter)
        {
            return chooseRandomLine({
                "Des runes faibles brillent sur le comptoir. L'enchanteur précise que 'faible' veut dire 'mieux que brûler'.",
                "L'enchanteur vérifie tes équipements comme s'il écoutait leur température intérieure.",
                "Ici, on ne promet pas l'immunité. On vend surtout quelques secondes de survie en plus."
            });
        }

        if (type == ShopType::Plant || type == ShopType::Alchemist || type == ShopType::Consumable)
        {
            return chooseRandomLine({
                "Des flacons frémissent doucement. L'étiquette 'ne pas boire' semble surtout être une suggestion juridique.",
                "L'odeur des plantes couvre presque celle des expériences ratées. Presque.",
                "Le vendeur range une fiole trop vite. Tu décides de ne pas demander ce qu'elle faisait avant ton arrivée."
            });
        }

        return chooseRandomLine({
            "Le marchand t'accueille avec le sourire prudent de quelqu'un qui a déjà vu des aventuriers compter jusqu'à trois avec difficulté.",
            "Le comptoir craque sous les marchandises. Lui, au moins, a une barre de durabilité réaliste.",
            "Quelques clients chuchotent. Visiblement, ici aussi, ton inventaire intéresse plus de monde que ta santé mentale."
        });
    }


    std::vector<std::string> chooseVendorTalkLines(ShopType type)
    {
        std::vector<std::string> lines;

        if (type == ShopType::MonsterMaterial)
        {
            lines.push_back(chooseRandomLine({
                "Le vendeur aligne trois griffes sur le comptoir : deux sont utiles, la troisième est probablement juste là pour impressionner les débutants.",
                "Il explique que les bons composants ne sentent pas toujours bon, mais que les composants trop propres mentent souvent.",
                "Il conseille de noter quelle créature a donné quoi : dans ce métier, confondre une dent et une écaille finit rarement bien."
            }));
            lines.push_back("Rumeur : certaines carcasses réagissent mieux si le coup final n'a pas broyé la matière intéressante.");
            return lines;
        }

        if (type == ShopType::Material || type == ShopType::Blacksmith)
        {
            lines.push_back(chooseRandomLine({
                "Le vendeur parle densité, veines de métal et réparations comme si tout le monde rêvait de dormir dans une forge.",
                "Il te montre une fissure presque invisible : selon lui, c'est là que la moitié des aventuriers perdent leur argent avant de perdre leur bras.",
                "Le comptoir porte des marques de test. Visiblement, taper sur les choses reste une méthode scientifique locale."
            }));
            lines.push_back("Conseil : une arme qui frappe une matière trop dure s'use plus vite, même si elle gagne le duel sur le moment.");
            return lines;
        }

        if (type == ShopType::Weapon)
        {
            lines.push_back(chooseRandomLine({
                "Le vendeur affirme qu'une arme choisie au hasard est une arme qui cherche déjà son prochain propriétaire.",
                "Il parle équilibre, portée et rythme. Puis il regarde ton inventaire avec la tête de quelqu'un qui a envie de tout ranger lui-même.",
                "Il rappelle qu'une lame héroïque mérite un minimum de respect, et idéalement quelqu'un qui sait de quel côté elle coupe."
            }));
            lines.push_back("Rumeur : quelques combattants apprennent de nouvelles techniques seulement après avoir vraiment insisté avec le même type d'arme.");
            return lines;
        }

        if (type == ShopType::Armor)
        {
            lines.push_back(chooseRandomLine({
                "L'armurier assure que la meilleure armure est celle qu'on remarque avant que le monstre ne remarque tes côtes.",
                "Il décrit des protections légères, lourdes, souples, puis soupire en disant que personne ne lit les faiblesses avant le premier impact.",
                "Il tape sur une épaulière : le bruit est rassurant, ou inquiétant, selon ton optimisme."
            }));
            lines.push_back("Conseil : encaisser un choc trop violent peut abîmer l'équipement, même si les PV tiennent encore debout.");
            return lines;
        }

        if (type == ShopType::Plant || type == ShopType::Alchemist || type == ShopType::Consumable)
        {
            lines.push_back(chooseRandomLine({
                "L'herboriste parle de dosage avec le calme d'une personne qui a déjà vu quelqu'un boire une potion offensive par curiosité.",
                "L'alchimiste explique que la couleur d'une fiole ne garantit rien, sauf peut-être la couleur de la panique après usage.",
                "Le vendeur conseille de garder une potion de soin rapide séparée du reste. Il dit ça comme si la survie aimait les raccourcis propres."
            }));
            lines.push_back("Rumeur : certains mélanges rares demanderont des plantes et matériaux que les boutiques ne vendent presque jamais ensemble.");
            return lines;
        }

        if (type == ShopType::Library)
        {
            lines.push_back(chooseRandomLine({
                "La bibliothécaire baisse la voix : certains grimoires ne lancent pas un sort, ils apprennent au lecteur à le mériter.",
                "Elle range un livre qui semble respirer. Elle prétend que c'est normal. Le livre n'a pas l'air d'accord.",
                "Elle rappelle que connaître une faiblesse avant de frapper coûte moins cher qu'apprendre la même chose avec son visage."
            }));
            lines.push_back("Conseil : le bestiaire et les renseignements doivent rester la base des recommandations tactiques, sinon c'est juste de la triche mal habillée.");
            return lines;
        }

        if (type == ShopType::CityService)
        {
            lines.push_back(chooseRandomLine({
                "Le scribe explique qu'un bon tampon ne rend pas brave, mais qu'il évite souvent de refaire trois fois la même demande.",
                "Il parle dossiers, plaintes et attestations. Chaque phrase donne envie de mieux ranger l'inventaire.",
                "Il montre un casier de notes locales : apparemment, même les petits services finissent par peser dans une réputation."
            }));
            lines.push_back("Conseil : les notes locales et lettres de service comptent surtout quand elles s'accumulent avec des demandes PNJ réussies.");
            return lines;
        }

        if (type == ShopType::Lodging)
        {
            lines.push_back(chooseRandomLine({
                "Tavia jure qu'une bonne auberge sauve plus d'aventuriers qu'un long discours héroïque.",
                "Elle explique que les repas, lits et tickets d'écurie servent parfois de petites faveurs au lieu de sortir des pièces pour tout.",
                "Elle prévient qu'une plainte bien formulée va plus loin qu'un cri dans la salle commune."
            }));
            lines.push_back("Rumeur : certaines demandes de ville préféreront une preuve propre, un bon d'auberge ou une note locale plutôt qu'une prime brute.");
            return lines;
        }

        if (type == ShopType::Transport)
        {
            lines.push_back(chooseRandomLine({
                "Noro compte les roues, les jours et les gardes. Il dit que le vrai monstre, c'est la route mal préparée.",
                "Il explique qu'un pass n'empêche pas une attaque, mais qu'il évite de perdre une matinée contre un garde borné.",
                "Il te montre des reçus de péage : petits papiers, gros soupirs, routes un peu moins pénibles."
            }));
            lines.push_back("Conseil : les tickets de transport coûtent plus cher qu'une rumeur, mais restent moins absurdes qu'un convoi payé en or massif.");
            return lines;
        }

        if (type == ShopType::Church)
        {
            lines.push_back(chooseRandomLine({
                "Sœur Maëlys explique que les petites malédictions se lavent vite, mais que les longues demandent de revenir plusieurs jours sans oublier.",
                "Père Orwan précise qu'une malédiction liée à un boss ne se négocie pas toujours avec un cierge : parfois, il faut retourner battre la source.",
                "Frère Calixte parle de billets laissés aux cierges : joueurs, gardes, marchands ou habitants peuvent tous porter une trace sans savoir la nommer."
            }));
            lines.push_back("Rumeur : la Marque de proie de Lyknir peut être reconnue par l'église, mais elle ne cède vraiment que si Lyknir est vaincu.");
            return lines;
        }

        if (type == ShopType::BlackMarket)
        {
            lines.push_back(chooseRandomLine({
                "Le contact parle de stocks oubliés, d'objets sans facture et de garanties qui s'évaporent dès qu'on les relit.",
                "Il te conseille de ne pas poser de questions, ce qui est exactement le genre de phrase qui donne envie d'en poser douze.",
                "Il glisse que les meilleurs prix ne sont pas toujours en or. Parfois, ils coûtent surtout en problèmes futurs."
            }));
            lines.push_back("Rumeur : quelques marchandises spéciales n'apparaissent qu'après des combats ou événements assez rares.");
            return lines;
        }

        lines.push_back(chooseRandomLine({
            "Le marchand parle de clients, de routes et de taxes avec l'énergie de quelqu'un qui a survécu à pire qu'un monstre : la comptabilité.",
            "Il dit que le monde change vite après chaque combat, surtout les prix, les stocks et les excuses des vendeurs.",
            "Il te conseille de ne pas tout acheter juste parce que ça brille. Puis il ajoute que si tu le fais quand même, il ne jugera pas trop fort."
        }));
        lines.push_back("Conseil : reviens après quelques combats, les étals peuvent changer et certaines occasions ne restent pas longtemps.");
        return lines;
    }


    int countMaterial(const Player& player, const std::string& id)
    {
        return player.getInventory().countMaterialById(id);
    }

    using LocalReputationSummary = LocalReputationResult;

    LocalReputationSummary localReputationForPlayer(const Player& player)
    {
        return LocalReputationSystem::evaluate(player, player.getCurrentCityId());
    }

    bool isLocalServiceShop(ShopType type)
    {
        return type == ShopType::CityService
            || type == ShopType::Lodging
            || type == ShopType::Transport
            || type == ShopType::Church;
    }

    bool isStorySupplyShop(ShopType type)
    {
        return type == ShopType::Plant
            || type == ShopType::Consumable
            || type == ShopType::Alchemist
            || type == ShopType::Material
            || type == ShopType::Blacksmith
            || type == ShopType::Weapon
            || type == ShopType::Armor
            || type == ShopType::Transport
            || type == ShopType::CityService;
    }

    bool isShopUnlockedForStory(const Player& player, ShopType type)
    {
        if (!player.hasStoryModeStarted() || player.hasStorySkip())
        {
            return true;
        }

        if (type == ShopType::BlackMarket || type == ShopType::Unknown)
        {
            return false;
        }

        const int chapter = player.getStoryChapter();
        const int step = player.getStoryStep();

        // Avant la tournée des premiers référents, aucun comptoir commercial n'est encore proposé.
        if (chapter <= 1)
        {
            return step >= 4 && (type == ShopType::Plant || type == ShopType::Blacksmith);
        }

        // Les premiers services reviennent avec les personnes réellement rencontrées.
        if (type == ShopType::Plant || type == ShopType::Blacksmith)
        {
            return true;
        }
        if (type == ShopType::Transport)
        {
            return step >= 7;
        }

        // La majorité des comptoirs ne réapparaît qu'après la relance concrète de la ville.
        if (step >= 9
            && (type == ShopType::MonsterMaterial || type == ShopType::Material || type == ShopType::Armor
                || type == ShopType::Weapon || type == ShopType::Consumable || type == ShopType::Alchemist
                || type == ShopType::CityService || type == ShopType::Lodging))
        {
            return true;
        }
        if (step >= 10 && type == ShopType::Library)
        {
            return true;
        }
        if (step >= 12 && type == ShopType::Church)
        {
            return true;
        }
        if (step >= 16 && type == ShopType::Enchanter)
        {
            return true;
        }

        return false;
    }

    int storyCitySupplyModifierPercent(const Player& player, ShopType type)
    {
        if (!player.hasStoryModeStarted() || player.getStoryChapter() < 2 || !isStorySupplyShop(type) || type == ShopType::BlackMarket)
        {
            return 0;
        }

        int discount = 0;
        if (player.getStoryStep() >= 8 && (type == ShopType::Transport || type == ShopType::CityService))
        {
            discount += 1;
        }
        if (player.getStoryStep() >= 9)
        {
            if (type == ShopType::Plant || type == ShopType::Consumable || type == ShopType::Alchemist)
            {
                discount += 2;
            }
            if (type == ShopType::Material || type == ShopType::Blacksmith || type == ShopType::Weapon || type == ShopType::Armor)
            {
                discount += 1;
            }
            if (type == ShopType::Transport || type == ShopType::CityService)
            {
                discount += 1;
            }
        }
        if (player.getStoryStep() >= 10 && (type == ShopType::Transport || type == ShopType::Material || type == ShopType::Plant))
        {
            discount += 1;
        }
        if (player.getStoryStep() >= 12 && (type == ShopType::Consumable || type == ShopType::CityService || type == ShopType::Transport))
        {
            discount += 1;
        }
        if (player.getStoryStep() >= 16 && (type == ShopType::Blacksmith || type == ShopType::Armor || type == ShopType::Weapon || type == ShopType::Material))
        {
            discount += 1;
        }
        if (player.getStoryStep() >= 18 && (type == ShopType::Transport || type == ShopType::CityService || type == ShopType::Consumable || type == ShopType::Plant))
        {
            discount += 1;
        }
        return std::min(5, discount);
    }

    std::string storyCityDevelopmentShopLine(const Player& player, ShopType type)
    {
        if (!player.hasStoryModeStarted())
        {
            return "";
        }

        std::string line = "Ville : palier " + std::to_string(player.getStoryCityDevelopmentLevel())
            + " | chapitre " + std::to_string(player.getStoryChapter())
            + ", étape " + std::to_string(player.getStoryStep()) + ". ";

        if (player.getStoryChapter() < 2)
        {
            line += "Stocks encore pauvres : la ville connaît les référents, mais les routes restent fermées.";
        }
        else if (player.getStoryStep() < 7)
        {
            line += "Relais en cours : les comptoirs restent prudents tant que la route ne ramène personne.";
        }
        else if (player.getStoryStep() < 8)
        {
            line += "Nell est sauvée : les rumeurs de route deviennent crédibles, mais la sacoche n'est pas encore exploitée.";
        }
        else if (player.getStoryStep() < 9)
        {
            line += "Sacoche exploitée : les comptoirs attendent que Mira répartisse les informations.";
        }
        else if (player.getStoryStep() < 10)
        {
            line += "Comptoirs relancés : routes courtes, plantes simples, plaques de forge et contrats terrain deviennent plus crédibles.";
        }
        else if (player.getStoryStep() < 11)
        {
            line += "Encre froide classée : les stocks respirent, mais les marchands parlent déjà d'une route réécrite.";
        }
        else if (player.getStoryStep() < 12)
        {
            line += "Route réécrite prouvée : les marchands vérifient les cartes avec Nell et Soryn avant de promettre un trajet.";
        }
        else if (player.getStoryStep() < 13)
        {
            line += "Contre-registre actif : les stocks suivent les retours réels, les marques de relais et les témoins, pas seulement les cartes.";
        }
        else if (player.getStoryStep() < 15)
        {
            line += "Nœud noir repéré : la ville prépare portes, soins et retours avant de viser ce qui garde la borne.";
        }
        else if (player.getStoryStep() < 16)
        {
            line += "Menace de borne confirmée : les comptoirs vendent avec prudence, comme avant une sortie dont personne ne connaît le vrai nom.";
        }
        else if (player.getStoryStep() < 17)
        {
            line += "Verrou de borne brisé : Bram et les marchands osent renforcer un peu plus les sorties de route, sans croire la crise terminée.";
        }
        else if (player.getStoryStep() < 18)
        {
            line += "Cicatrices du verrou classées : Soryn et Nell savent quelles marques surveiller avant chaque départ court.";
        }
        else
        {
            line += "Route gardée : les premiers retours confirmés améliorent un peu les comptoirs, mais personne ne parle encore de route sûre.";
        }

        const int storyDiscount = storyCitySupplyModifierPercent(player, type);
        if (storyDiscount > 0)
        {
            line += " Effet léger : -" + std::to_string(storyDiscount) + "% sur ce comptoir grâce aux routes courtes.";
        }

        return line;
    }

    std::string shopOpeningMomentsText(ShopType type)
    {
        switch (type)
        {
            case ShopType::Lodging:
                return "matin, midi, après-midi, soir, nuit";
            case ShopType::BlackMarket:
                return "soir, nuit";
            case ShopType::Transport:
                return "matin, midi, après-midi, soir";
            case ShopType::CityService:
                return "matin, midi, après-midi";
            case ShopType::Church:
                return "matin, midi, après-midi, soir";
            case ShopType::Enchanter:
                return "midi, après-midi, soir";
            case ShopType::Library:
                return "matin, midi, après-midi";
            case ShopType::Blacksmith:
                return "matin, midi";
            case ShopType::Weapon:
            case ShopType::Armor:
            case ShopType::Material:
                return "matin, midi, après-midi";
            case ShopType::MonsterMaterial:
                return "midi, après-midi, soir";
            case ShopType::Plant:
            case ShopType::Alchemist:
            case ShopType::Consumable:
                return "matin, midi, après-midi, soir";
            default:
                return "matin, midi, après-midi";
        }
    }

    bool shopIsOpenAtMoment(ShopType type, int momentIndex)
    {
        momentIndex = std::max(0, std::min(momentIndex, 4));

        if (type == ShopType::Lodging)
        {
            return true;
        }

        if (type == ShopType::Church)
        {
            return momentIndex <= 3;
        }

        if (type == ShopType::BlackMarket)
        {
            return momentIndex >= 3;
        }

        if (type == ShopType::Transport
            || type == ShopType::Church
            || type == ShopType::Plant
            || type == ShopType::Alchemist
            || type == ShopType::Consumable)
        {
            return momentIndex <= 3;
        }

        if (type == ShopType::Enchanter)
        {
            return momentIndex >= 1 && momentIndex <= 3;
        }

        if (type == ShopType::Blacksmith)
        {
            return momentIndex <= 1;
        }

        if (type == ShopType::MonsterMaterial)
        {
            return momentIndex >= 1 && momentIndex <= 3;
        }

        return momentIndex <= 2;
    }

    bool isCityRepairEmergencyDesk(ShopType type)
    {
        return type == ShopType::Lodging || type == ShopType::Church || type == ShopType::CityService;
    }

    bool isCityRepairRotatingOpenShop(ShopType type, const Player& player)
    {
        if (isCityRepairEmergencyDesk(type))
        {
            return true;
        }

        static const std::vector<ShopType> repairRotation = {
            ShopType::Material,
            ShopType::Blacksmith,
            ShopType::Consumable,
            ShopType::Plant,
            ShopType::Transport,
            ShopType::Armor,
            ShopType::Weapon,
            ShopType::Alchemist,
            ShopType::MonsterMaterial,
            ShopType::Library,
            ShopType::Enchanter
        };

        const int day = std::max(0, player.getWorldDaysElapsed());
        const std::size_t first = static_cast<std::size_t>(day % static_cast<int>(repairRotation.size()));
        const std::size_t second = static_cast<std::size_t>((day * 3 + 2) % static_cast<int>(repairRotation.size()));
        return type == repairRotation[first] || type == repairRotation[second];
    }

    bool shopIsOpenForPlayer(const ShopInventory& shop, const Player& player)
    {
        if (cityRepairDaysRemaining(player) > 0 && !isCityRepairRotatingOpenShop(shop.getType(), player))
        {
            return false;
        }

        return shopIsOpenAtMoment(shop.getType(), player.getWorldDayProgressUnits());
    }

    std::string shopOpenStatusLine(const ShopInventory& shop, const Player& player)
    {
        std::string line = std::string("Horaires : ") + shopOpeningMomentsText(shop.getType()) + ". ";
        const int repairDays = cityRepairDaysRemaining(player);
        if (repairDays > 0 && !isCityRepairRotatingOpenShop(shop.getType(), player))
        {
            line += "Statut actuel : fermé pour réparations de ville (" + std::to_string(repairDays) + " jour(s) restant(s)).";
            return line;
        }

        line += shopIsOpenForPlayer(shop, player)
            ? "Statut actuel : ouvert."
            : "Statut actuel : fermé, repasse à un moment compatible.";
        if (repairDays > 0)
        {
            line += isCityRepairEmergencyDesk(shop.getType())
                ? " Service maintenu en priorité pendant les réparations."
                : " Comptoir ouvert exceptionnellement malgré les réparations.";
        }
        return line;
    }

    int localReputationDiscountForShop(const Player& player, ShopType type)
    {
        if (!isLocalServiceShop(type))
        {
            return 0;
        }

        return localReputationForPlayer(player).discountPercent;
    }

    int localReputationSurchargeForShop(const Player& player, ShopType type)
    {
        if (type == ShopType::BlackMarket || type == ShopType::Unknown)
        {
            return 0;
        }

        const int surcharge = localReputationForPlayer(player).surchargePercent;
        return isLocalServiceShop(type) ? surcharge : (surcharge + 1) / 2;
    }

    bool canShopReceiveCityDefenseGratitudeDiscount(ShopType type)
    {
        return type != ShopType::BlackMarket && type != ShopType::Unknown;
    }

    int cityDefenseGratitudeDiscountPercent(const Player& player, ShopType type)
    {
        if (!canShopReceiveCityDefenseGratitudeDiscount(type))
        {
            return 0;
        }
        return player.getInventory().countMaterialById("city_defense_gratitude_days_marker") > 0 ? 4 : 0;
    }

    int scheduledCityActivityBuyModifierPercent(const Player& player, ShopType type)
    {
        if (cityRepairDaysRemaining(player) > 0 || type == ShopType::BlackMarket || type == ShopType::Unknown)
        {
            return 0;
        }

        // Économie contrôlée : les affiches de ville influencent un peu les prix,
        // mais jamais assez pour devenir une stratégie de farm. Les affiches royales
        // exceptionnelles peuvent aussi peser légèrement, mais seulement le jour même.
        const int day = std::max(0, player.getWorldDaysElapsed());
        if (hasRoyalBonusCityEventToday(player))
        {
            const CityEventOfDay royalEvent = cityEventForAbsoluteDay(day, &player);
            if (royalEvent.id == "royal_supply_day"
                && (type == ShopType::Consumable || type == ShopType::Plant || type == ShopType::Alchemist))
            {
                return -2;
            }
            if (royalEvent.id == "royal_patrol_gratitude"
                && (type == ShopType::Weapon || type == ShopType::Armor || type == ShopType::Blacksmith))
            {
                return 1;
            }
            if (royalEvent.id == "royal_merit_reward" && type == ShopType::CityService)
            {
                return -1;
            }
            return 0;
        }
        if (day % 7 != 0)
        {
            return 0;
        }

        const int eventIndex = (day / 7) % 8;
        if (eventIndex == 2 && (type == ShopType::Material || type == ShopType::Consumable || type == ShopType::Plant))
        {
            return -3; // Foire marchande : petits achats un peu plus faciles.
        }
        if (eventIndex == 0 && (type == ShopType::Weapon || type == ShopType::Armor || type == ShopType::Blacksmith))
        {
            return 2; // Tournoi : la demande en équipement monte légèrement.
        }
        if (eventIndex == 3 && type == ShopType::Library)
        {
            return -3; // Journée du savoir : quelques copies sont moins chères.
        }
        if (eventIndex == 7 && (type == ShopType::Plant || type == ShopType::Consumable || type == ShopType::Alchemist))
        {
            return -2; // Moissons / solstice : ressources communes mieux distribuées.
        }
        return 0;
    }

    std::string scheduledCityActivityPriceLine(const Player& player, ShopType type)
    {
        const int modifier = scheduledCityActivityBuyModifierPercent(player, type);
        if (modifier < 0)
        {
            return "Animation de ville active : " + std::to_string(-modifier) + "% de tension en moins sur certains prix.";
        }
        if (modifier > 0)
        {
            return "Animation de ville active : +" + std::to_string(modifier) + "% de demande sur certains prix.";
        }
        return "";
    }

    int cityPositiveDiscountBeforeCapPercent(const Player& player, ShopType type)
    {
        const int activityModifier = scheduledCityActivityBuyModifierPercent(player, type);
        return localReputationDiscountForShop(player, type)
            + cityDefenseGratitudeDiscountPercent(player, type)
            + storyCitySupplyModifierPercent(player, type)
            + std::max(0, -activityModifier);
    }

    int cityEconomyBuyModifierPercent(const Player& player, ShopType type)
    {
        const int activityModifier = scheduledCityActivityBuyModifierPercent(player, type);
        const int cappedDiscount = std::min(kCityEconomyDiscountCapPercent, cityPositiveDiscountBeforeCapPercent(player, type));
        const int demandPressure = std::max(0, activityModifier) + localReputationSurchargeForShop(player, type);
        return demandPressure - cappedDiscount;
    }

    bool cityEconomyDiscountCapReached(const Player& player, ShopType type)
    {
        return cityPositiveDiscountBeforeCapPercent(player, type) > kCityEconomyDiscountCapPercent;
    }

    std::string cityEconomyCapLine(const Player& player, ShopType type)
    {
        if (!cityEconomyDiscountCapReached(player, type))
        {
            return "";
        }
        return "Plafond économique de ville : les remises locales cumulées sont limitées à "
            + std::to_string(kCityEconomyDiscountCapPercent) + "% pour éviter les abus.";
    }

    int cityRepairCrisisPremiumPercent(const Player& player, ShopType type)
    {
        if (cityRepairDaysRemaining(player) <= 0
            || isCityRepairEmergencyDesk(type)
            || type == ShopType::BlackMarket
            || type == ShopType::Unknown)
        {
            return 0;
        }

        int premium = 8;
        const LocalReputationSummary summary = localReputationForPlayer(player);
        if (summary.score >= 28)
        {
            premium -= 2;
        }
        else if (summary.score >= 14)
        {
            premium -= 1;
        }
        if (countMaterial(player, "city_repair_receipt") >= 2)
        {
            premium -= 1;
        }
        if (countMaterial(player, "municipal_proof_letter") >= 1)
        {
            premium -= 1;
        }
        return std::max(4, premium);
    }

    std::string cityRepairCrisisPremiumLine(const Player& player, ShopType type)
    {
        const int premium = cityRepairCrisisPremiumPercent(player, type);
        if (premium <= 0)
        {
            return "";
        }
        std::string line = "Crise de réparation : +" + std::to_string(premium) + "% sur ce comptoir ouvert exceptionnellement";
        if (premium < 8)
        {
            line += " après aide/réputation locale";
        }
        line += ".";
        return line;
    }

    int promotionDiscountPercentForItem(const ShopInventory& shop, const ShopItem& item, const Player& player)
    {
        const ShopPromotionOffer offer = promotionForShop(shop, player);
        if (!offer.discountAvailable() || offer.itemId != item.getId()) return 0;

        const int existingCityDiscount = std::max(0, -cityEconomyBuyModifierPercent(player, shop.getType()));
        return std::max(0, std::min(offer.discountPercent, 25 - existingCityDiscount));
    }


    std::string localReputationLineForPlayer(const Player& player)
    {
        const LocalReputationSummary summary = localReputationForPlayer(player);
        std::string line = "Réputation locale : " + summary.label
            + " (score " + std::to_string(summary.score)
            + ", services réussis " + std::to_string(summary.successfulPersonalServices)
            + ", incidents " + std::to_string(summary.failedPersonalServices + summary.warningNotes) + ")";

        if (summary.discountPercent > 0)
        {
            line += " | avantage services/auberge/transport : -" + std::to_string(summary.discountPercent) + "%";
        }
        else if (summary.surchargePercent > 0)
        {
            line += " | méfiance locale : +" + std::to_string(summary.surchargePercent) + "% sur les services, impact réduit ailleurs";
        }

        line += ". " + summary.reactionLine;
        return line;
    }


    std::string lowerShopContextText(std::string value)
    {
        std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        return value;
    }

    bool equippedShopTitleContains(const Player& player, const std::vector<std::string>& needles)
    {
        for (const std::string& title : player.getActiveTitles())
        {
            const std::string loweredTitle = lowerShopContextText(title);
            for (const std::string& needle : needles)
            {
                if (loweredTitle.find(lowerShopContextText(needle)) != std::string::npos)
                {
                    return true;
                }
            }
        }
        return false;
    }

    std::vector<std::string> equippedTitleShopLines(const Player& player, ShopType type)
    {
        std::vector<std::string> lines;
        if (player.getActiveTitles().empty())
        {
            return lines;
        }

        if (equippedShopTitleContains(player, {"prix", "marchand", "millionnaire", "banquier", "coffre"}))
        {
            lines.push_back("Titres équipés : le vendeur prend tes questions de prix un peu plus au sérieux. Effet faible : meilleure lecture du contexte, pas de grosse remise gratuite.");
        }
        if ((type == ShopType::Blacksmith || type == ShopType::Weapon || type == ShopType::Armor || type == ShopType::Material)
            && equippedShopTitleContains(player, {"matériaux", "materiaux", "automates", "reliques", "vend pas tout", "briseur"}))
        {
            lines.push_back("Titres équipés : l'atelier accepte de commenter davantage l'usure ou la qualité, sans révéler de recette rare gratuitement.");
        }
        if ((type == ShopType::Church || type == ShopType::Library || type == ShopType::Enchanter)
            && equippedShopTitleContains(player, {"anomal", "maléd", "maled", "menu", "fissuré", "fissure", "exorcisé", "exorcise"}))
        {
            lines.push_back("Titres équipés : le comptoir reconnaît une expérience étrange. Effet faible : dialogues plus méfiants ou plus précis selon le lieu.");
        }
        if (type == ShopType::Transport && equippedShopTitleContains(player, {"route", "livreur", "éclaireur", "eclaireur", "cartographe", "corniche"}))
        {
            lines.push_back("Titres équipés : les contacts de route donnent des indications plus nettes, mais les tarifs restent contrôlés par l'économie locale.");
        }
        if (type == ShopType::CityService && equippedShopTitleContains(player, {"aide", "médiateur", "mediateur", "main fiable", "négociateur", "negociateur", "crise"}))
        {
            lines.push_back("Titres équipés : le service de ville commence avec un peu plus de confiance. Bonus volontairement social et très léger.");
        }

        if (lines.empty())
        {
            lines.push_back("Titres équipés : " + player.getActiveTitleSummary() + ". Ici, ils servent surtout au style et au lore du personnage.");
        }
        return lines;
    }


}
