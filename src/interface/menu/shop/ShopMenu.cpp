// EN: Shop browsing, buying/selling, buyback, black-market locked barter confirmation, and single-shop dispatch (ShopMenu).
// FR: Parcours des boutiques, achat/vente, rachat, confirmation du troc verrouillé au marché noir et flux de boutique (ShopMenu).
// EN: Catalog dynamics, promotions, schedules, vendor dialogues, barter catalog, and Bob & Maurice trials live in ShopCatalogAndVendorSupport and ShopBarterAndTrialSupport.
// FR: La dynamique de catalogue, promotions, horaires, dialogues vendeurs, troc et épreuves Bob & Maurice vivent dans leurs modules dédiés.

#include "interface/menu/shop/ShopMenu.hpp"
#include "interface/menu/shop/ArtisanWorkshopMenu.hpp"
#include "interface/menu/shop/ShopCatalogAndVendorSupport.hpp"
#include "interface/menu/shop/ShopBarterAndTrialSupport.hpp"
#include "world/CityArtisanServiceSystem.hpp"
#include "interface/menu/shop/ChurchServiceMenu.hpp"
#include "interface/menu/shop/EnchanterServiceMenu.hpp"
#include "interface/menu/shop/ShopCityServiceMenu.hpp"
#include "progression/DndSystem.hpp"

#include "core/Console.hpp"
#include "combat/modes/pve/MonsterPveMode.hpp"
#include "combat/system/CombatClassSystem.hpp"
#include "entity/Monster.hpp"
#include "interface/menu/EquipmentMenu.hpp"
#include "interface/menu/progression/LanguagePracticeMenu.hpp"
#include "item/weapon/WeaponCatalog.hpp"
#include "item/armor/ArmorCatalog.hpp"
#include "item/consumable/ConsumableCatalog.hpp"
#include "economy/shop/ShopCatalog.hpp"
#include "economy/shop/ShopItemCategory.hpp"
#include "economy/shop/ShopPriceRules.hpp"
#include "economy/shop/ShopRotationSystem.hpp"
#include "economy/shop/ShopReservationSystem.hpp"
#include "economy/shop/ShopTransactionSystem.hpp"
#include "economy/Money.hpp"
#include "interface/menu/quest/QuestMenu.hpp"
#include "interface/menu/common/MessageScreen.hpp"
#include "interface/menu/inventory/InventoryProtection.hpp"
#include "interface/menu/common/PagedMenu.hpp"
#include "interface/TerminalInterface.hpp"
#include "interface/model/MenuScreen.hpp"
#include "lore/LegendTriggerSystem.hpp"
#include "item/material/MaterialCatalog.hpp"
#include "item/material/Material.hpp"
#include "quest/Quest.hpp"
#include "progression/bestiary/BestiaryRuntimeProgress.hpp"
#include "progression/OathSystem.hpp"
#include "story/StoryCampaign.hpp"
#include "world/LocalReputationSystem.hpp"
#include "world/CityProfileSystem.hpp"
#include "world/CityEconomyDynamicsSystem.hpp"
#include "world/CityStockDynamicsSystem.hpp"
#include "world/npc/NpcKnowledgeSystem.hpp"
#include "world/npc/NpcInformationPropagationSystem.hpp"

#include <algorithm>
#include <cctype>
#include <iostream>
#include <random>
#include <string>
#include <vector>
#include <cstdint>

using ShopCityServiceMenu::openCityServiceSpecialMenu;
using ShopCityServiceMenu::openLodgingServiceMenu;
using ShopCityServiceMenu::openTransportServiceMenu;
using ShopCityServiceMenu::CityEventOfDay;
using ShopCityServiceMenu::cityEventForAbsoluteDay;
using ShopCityServiceMenu::hasRoyalBonusCityEventToday;
using ShopCityServiceMenu::cityRepairDaysRemaining;
using ShopCityServiceMenu::kCityEconomyDiscountCapPercent;

namespace
{
    using namespace ShopMenuSupport;

    struct SellableEntryUiInfo
    {
        std::string name;
        std::string quantity;
        std::string price;
        std::string maxQuantity;
        std::string status;
        std::string detail;
        std::string durability;
        std::string enchantmentSummary;
        std::string label;
        bool sellable = false;
    };


    bool consumeBarterRequirements(Player& player, const ShopItem& item, int quantity)
    {
        if (quantity <= 0)
        {
            return false;
        }

        std::vector<BarterRequirement> requirements = getBlackMarketBarterRequirements(item);
        if (requirements.empty())
        {
            return false;
        }

        for (const BarterRequirement& requirement : requirements)
        {
            if (player.getInventory().countMaterialById(requirement.materialId) < requirement.quantity * quantity)
            {
                return false;
            }
        }

        for (const BarterRequirement& requirement : requirements)
        {
            if (!InventoryProtection::confirmLockedMaterialUse(
                    player,
                    requirement.materialId,
                    requirement.label,
                    "échanger ce matériau au marché noir",
                    "shop.black_market.locked_barter"
                ))
            {
                return false;
            }
        }

        for (const BarterRequirement& requirement : requirements)
        {
            if (!player.getInventory().removeMaterialQuantityById(requirement.materialId, requirement.quantity * quantity))
            {
                return false;
            }
        }

        return true;
    }


    MenuScreen buildShopConfirmationScreen(
        const std::string& title,
        const std::string& screenId,
        const std::vector<std::string>& lines,
        const std::string& confirmLabel,
        const std::string& cancelLabel,
        const std::string& actionPrefix
    )
    {
        MenuScreen screen(title, screenId);
        screen.setChoiceInput("Choisis 1 pour confirmer, ou 0 pour annuler.");

        for (const std::string& line : lines)
        {
            screen.addLine(line);
        }

        screen.addBackOption(cancelLabel, actionPrefix + ".back");
        screen.addOption(1, confirmLabel, "Valider l'action affichée.", true, actionPrefix + ".confirm");
        return screen;
    }

}

namespace ShopMenuSupport
{
    bool askShopConfirmation(
        const std::string& title,
        const std::string& screenId,
        const std::vector<std::string>& lines,
        const std::string& confirmLabel,
        const std::string& cancelLabel,
        const std::string& actionPrefix
    )
    {
        Console::clear();
        const MenuScreen screen = buildShopConfirmationScreen(
            title,
            screenId,
            lines,
            confirmLabel,
            cancelLabel,
            actionPrefix
        );

        const int choice = TerminalInterface::askMenuChoiceFromOptions(
            screen,
            "Choix refusé : utilise 1 pour confirmer, ou 0 pour annuler."
        );
        return choice == 1;
    }
}

namespace
{
    using namespace ShopMenuSupport;

    std::vector<std::string> withTransactionNotes(std::vector<std::string> lines)
    {
        const std::vector<std::string> notes = ShopTransactionSystem::consumeLastTransactionNotes();
        if (!notes.empty())
        {
            lines.push_back("");
            lines.push_back("Détails de transaction :");
            for (const std::string& note : notes)
            {
                lines.push_back("- " + note);
            }
        }
        return lines;
    }

    void showShopResult(
        const std::string& title,
        const std::string& screenId,
        const std::vector<std::string>& lines
    )
    {
        Console::clear();
        MessageScreen::show(title, screenId, lines);
    }

    void showShopTransactionResult(
        const std::string& title,
        const std::string& screenId,
        std::vector<std::string> lines
    )
    {
        showShopResult(title, screenId, withTransactionNotes(lines));
    }



    int applyShopBuyPriceForPlayer(const ShopInventory& shop, const ShopItem& item, const Player& player)
    {
        int price = ShopPriceRules::applyBuyModifier(
            item.getBuyPrice(),
            player.getRaceText(),
            player.getType()
        );

        const CityShopContext cityProfileContext = CityProfileSystem::shopContextFor(player.getCurrentCityId(), shop.getType());
        if (cityProfileContext.buyPriceModifierPercent != 0)
        {
            price = std::max(1, price * (100 + cityProfileContext.buyPriceModifierPercent) / 100);
        }

        const CityEconomicPulse economicPulse = CityEconomyDynamicsSystem::stateFor(
            player.getCurrentCityId(),
            player.getWorldDaysElapsed(),
            player.getInventory().countMaterialById("city_repair_days_marker"),
            player.getInventory().countMaterialById("city_event_recent_days_marker")
        );
        if (economicPulse.generalBuyModifierPercent != 0)
        {
            price = std::max(1, price * (100 + economicPulse.generalBuyModifierPercent) / 100);
        }

        const int cityEconomyModifier = cityEconomyBuyModifierPercent(player, shop.getType());
        if (cityEconomyModifier != 0)
        {
            price = std::max(1, price * (100 + cityEconomyModifier) / 100);
        }

        const int crisisPremium = cityRepairCrisisPremiumPercent(player, shop.getType());
        if (crisisPremium > 0)
        {
            // La crise ne doit pas devenir un système punitif partout, mais les rares comptoirs ouverts vendent un peu plus cher.
            // Les aides municipales réduisent un peu cette tension sans l'annuler totalement.
            price = std::max(1, price * (100 + crisisPremium) / 100);
        }

        const int promotionDiscount = promotionDiscountPercentForItem(shop, item, player);
        if (promotionDiscount > 0)
        {
            price = std::max(1, price * (100 - promotionDiscount) / 100);
        }

        const int chaBuyMod = DndSystem::charismaShopBuyModifierPercent(player);
        if (chaBuyMod != 0)
        {
            price = std::max(1, (price * (100 + chaBuyMod) + 50) / 100);
        }

        return ShopPriceRules::roundBuyQuote(shop.getType(), price);
    }

    std::string localReputationAccessBlockReason(const Player& player, ShopType type, const ShopItem& item)
    {
        if (type == ShopType::BlackMarket || type == ShopType::Unknown)
        {
            return "";
        }

        const LocalReputationSummary summary = localReputationForPlayer(player);
        const std::string id = item.getId();

        if (summary.score <= -35 && item.getBuyPrice() >= 500)
        {
            return "vente importante refusée : la ville te considère actuellement comme indésirable";
        }

        if (!isLocalServiceShop(type))
        {
            return "";
        }

        if ((id == "municipal_proof_letter" || id == "client_recommendation") && summary.score < 5)
        {
            return "accès local requis : être au moins connue de quelques PNJ";
        }

        if (id == "guarded_transport_pass" && summary.score < 14)
        {
            return "accès local requis : réputation utile localement";
        }

        if ((id == "rental_mount_voucher" || id == "stable_box_reservation" || id == "relay_route_badge") && summary.score < 5)
        {
            return "accès local requis : être connue de quelques PNJ avant les préparatifs sérieux";
        }

        if (id == "loaded_pack_saddle" && summary.score < 14)
        {
            return "accès local requis : réputation utile localement pour confier une charge préparée";
        }

        if (id == "local_reputation_note" && summary.warningNotes > summary.successfulPersonalServices + 1)
        {
            return "accès local bloqué : trop d'incidents récents pour acheter une note de confiance";
        }

        return "";
    }


    MenuScreen buildShopListScreen(const std::vector<ShopInventory>& shops, const Player* player)
    {
        MenuScreen screen("BOUTIQUES", "shop.hub");

        if (player != nullptr)
        {
            screen.addLine("Argent : " + player->getInventory().getWalletLine());
            screen.addLine("Date actuelle : " + player->formatWorldDateLine());
            screen.addLine("Moment actuel : " + player->formatWorldDayPartLine());
            screen.addLine("Les stocks changent après les combats, et certaines ventes restent rares.");
            screen.addLine("La revente protège l’équipement porté et les objets de base.");
            screen.addLine("Le marché noir vend parfois des composants interdits, expérimentaux ou instables.");
            for (const std::string& consequence : StoryCampaign::buildChapterThreeConsequenceLines(*player))
            {
                screen.addLine(consequence);
            }
            if (player->hasStoryModeStarted())
            {
                screen.addLine(storyCityDevelopmentShopLine(*player, ShopType::CityService));
                if (shops.empty())
                {
                    screen.addLine("Aucun comptoir n'est encore accessible : les premières boutiques apparaîtront avec les personnes rencontrées et les réparations de la ville.");
                }
                else
                {
                    screen.addLine("Les boutiques absentes ne sont pas encore ouvertes, reconstruites ou accessibles dans l'histoire.");
                }
            }
            if (cityRepairDaysRemaining(*player) > 0)
            {
                screen.addLine("État de ville : réparations en cours (" + std::to_string(cityRepairDaysRemaining(*player)) + " jour(s)). La plupart des boutiques restent fermées sauf services d'urgence et 1-2 comptoirs du jour.");
                screen.addLine("Pendant cette période, les demandes tournent surtout autour de réparation, garde, nettoyage et récolte de ressources.");
                screen.addLine("Les rares comptoirs non prioritaires appliquent une tension de crise modulée par ton aide locale.");
            }
            screen.addLine(localReputationLineForPlayer(*player));
            const int temporaryCount = static_cast<int>(std::count_if(shops.begin(), shops.end(), [](const ShopInventory& shop)
            {
                return isTemporaryRecommendedShop(shop);
            }));
            if (prunigilMerchantTrustScore(*player) >= 6)
            {
                screen.addLine(
                    temporaryCount > 0
                        ? "Recommandations de Prunigil : " + std::to_string(temporaryCount) + " vendeur(s) temporaire(s) présent(s) aujourd'hui."
                        : "Recommandations de Prunigil : aucun vendeur temporaire n'est présent aujourd'hui."
                );
            }
        }
        else
        {
            screen.addLine("Les boutiques seront renouvelées après chaque combat.");
        }

        screen.addOption(0, "Retour", "", true, "shop.back");

        for (std::size_t i = 0; i < shops.size(); ++i)
        {
            std::string label = shops[i].getName();
            std::string detail;
            bool open = true;
            if (player != nullptr)
            {
                open = shopIsOpenForPlayer(shops[i], *player);
                label += open ? " [ouvert]" : " [fermé]";
                detail = std::string("Horaires : ") + shopOpeningMomentsText(shops[i].getType());
            }

            screen.addOption(
                static_cast<int>(i + 1),
                label,
                detail,
                true,
                "shop.open." + std::to_string(i + 1)
            );
        }

        return screen;
    }

    MenuScreen buildShopMainScreen(const ShopInventory& shop, const Player& player)
    {
        const bool temporaryRecommended = isTemporaryRecommendedShop(shop);
        const std::string vendorName = temporaryRecommended ? temporaryMerchantDisplayName(shop) : getVendorNameForShop(shop.getType());
        MenuScreen screen(shop.getName(), "shop.single");
        screen.addLine("Argent disponible : " + player.getInventory().getWalletLine());
        screen.addLine("Temps actuel : " + player.formatWorldDateTimeLine());
        const bool shopOpen = shopIsOpenForPlayer(shop, player);
        screen.addLine("Interlocuteur : " + vendorName);
        screen.addLine("Regard sur ta bourse : " + Money::socialStandingLabel(player.getInventory().getCoinStacks()) + ".");
        if (temporaryRecommended)
        {
            screen.addLine("Comptoir temporaire recommandé par Prunigil.");
            screen.addLine("Style de vente : " + temporaryMerchantSellingStyle(shop) + ".");
        }
        screen.addLine(shopOpenStatusLine(shop, player));
        const std::string storyLine = storyCityDevelopmentShopLine(player, shop.getType());
        if (!storyLine.empty())
        {
            screen.addLine(storyLine);
        }
        screen.addLine("Accueil : " + (shopOpen ? chooseShopIntroLine(shop.getType()) : "Le comptoir est rangé. Les achats, services et discussions attendront l'ouverture."));

        if (shopOpen)
        {
            for (const std::string& titleLine : equippedTitleShopLines(player, shop.getType()))
            {
                screen.addLine(titleLine);
            }
        }

        if (shopOpen && player.getActiveCurseCount() > 0)
        {
            const int socialPressure = player.getCursePressureForCategory("social");
            const int knownSocialPressure = player.getKnownCursePressureForCategory("social");
            const int equipmentPressure = player.getCursePressureForCategory("equipment");
            const int knownEquipmentPressure = player.getKnownCursePressureForCategory("equipment");
            const int corruptionPressure = player.getCursePressureForCategory("corruption");

            if (socialPressure > 0)
            {
                screen.addLine(knownSocialPressure > 0
                    ? "Réaction PNJ : le marchand remarque ton aura sociale diagnostiquée et garde une distance polie."
                    : "Réaction PNJ : l'accueil reste correct, mais un léger malaise traverse le comptoir sans raison claire.");
            }

            if (equipmentPressure > 0 && (shop.getType() == ShopType::Blacksmith || shop.getType() == ShopType::Enchanter || shop.getType() == ShopType::Armor || shop.getType() == ShopType::Weapon))
            {
                screen.addLine(knownEquipmentPressure > 0
                    ? "Réaction d'atelier : l'équipement semble répondre avec retard, piste équipement déjà crédible."
                    : "Réaction d'atelier : un outil tinte tout seul quand ton équipement approche.");
            }

            if (corruptionPressure > 0 && shop.getType() == ShopType::Church)
            {
                screen.addLine("Réaction d'église : la cire froide posée près des cierges se plie légèrement vers ton nom.");
            }
        }

        const int buybackCount = ShopTransactionSystem::getBuybackEntryCount(shop.getType());
        if (buybackCount > 0)
        {
            screen.addLine("Rachat disponible : " + std::to_string(buybackCount) + " vente(s) récupérable(s) avant le prochain combat.");
        }
        else
        {
            screen.addLine("Rachat disponible : aucune vente récente dans cette boutique.");
        }

        screen.addOption(0, "Retour", "", true, "shop.single.back");
        screen.addOption(1, "Acheter", shopOpen ? "Voir le stock et les prix de cette boutique." : "Boutique fermée à ce moment de la journée.", shopOpen, "shop.single.buy");
        screen.addOption(2, "Vendre", shopOpen ? "Proposer des objets compatibles avec ce marchand." : "Boutique fermée à ce moment de la journée.", shopOpen, "shop.single.sell");
        screen.addOption(3, "Discuter avec " + vendorName, shopOpen ? "" : "Interlocuteur indisponible pour l'instant.", shopOpen, "shop.single.talk");
        const bool specialLegendaryMerchant = isSpecialLegendaryMerchantShop(shop);
        screen.addOption(
            4,
            specialLegendaryMerchant ? "Défis et demandes de " + vendorName
                : (temporaryRecommended ? "Aucune quête permanente" : "Quêtes de " + vendorName),
            specialLegendaryMerchant
                ? "Ce vendeur temporaire peut confier une demande tant qu'il est présent."
                : (temporaryRecommended
                    ? "Ce vendeur ne reste pas assez longtemps pour tenir un tableau de quêtes permanent."
                    : (shopOpen ? "" : "Le contact n'est pas disponible maintenant.")),
            shopOpen && (!temporaryRecommended || specialLegendaryMerchant),
            "shop.single.quest"
        );
        screen.addOption(
            5,
            "Racheter une vente récente",
            buybackCount > 0
                ? "Seulement avant le prochain combat, avec un surcoût de récupération."
                : "Aucune vente récente n'est récupérable ici pour le moment.",
            shopOpen && buybackCount > 0,
            "shop.single.buyback"
        );

        if (!temporaryRecommended && shop.getType() == ShopType::Lodging)
        {
            screen.addOption(
                6,
                "Utiliser l'auberge",
                "Manger, dormir ou préparer une écurie. Ces actions font avancer la journée.",
                shopOpen,
                "shop.single.lodging_services"
            );
        }
        else if (!temporaryRecommended && shop.getType() == ShopType::Transport)
        {
            screen.addOption(
                6,
                "Organiser le relais",
                "Préparer écurie, route ou caravane. Ces actions font avancer la journée.",
                shopOpen,
                "shop.single.transport_services"
            );
        }
        else if (!temporaryRecommended && shop.getType() == ShopType::CityService)
        {
            screen.addOption(
                6,
                "Cotisations et abonnements",
                "Gérer les cotisations de 7 jours liées aux services de ville et de guilde.",
                shopOpen,
                "shop.single.city_subscriptions"
            );
        }
        else if (!temporaryRecommended && shop.getType() == ShopType::Church)
        {
            screen.addOption(
                6,
                "Église et exorcisme",
                "Diagnostiquer les malédictions, lancer un rite court, ou comprendre une condition spéciale.",
                shopOpen,
                "shop.single.church_services"
            );
        }
        else if (!temporaryRecommended && shop.getType() == ShopType::Enchanter)
        {
            screen.addOption(
                6,
                "Atelier d'enchantement",
                "Graver plusieurs runes sur armes/armures avec risque progressif de casse définitive.",
                shopOpen,
                "shop.single.enchanter_services"
            );
        }
        else if (!temporaryRecommended && shop.getType() == ShopType::Blacksmith)
        {
            const BlacksmithServiceProfile forgeProfile = CityArtisanServiceSystem::blacksmithProfileForPlayer(player);
            screen.addLine(forgeProfile.summaryLine);
            screen.addOption(
                6,
                "Atelier de forge et réparations",
                "Réparer armes/armures sur place selon la qualité locale de la forge.",
                shopOpen,
                "shop.single.blacksmith_workshop"
            );
        }
        else if (!temporaryRecommended && shop.getType() == ShopType::Alchemist)
        {
            const AlchemistServiceProfile alchProfile = CityArtisanServiceSystem::alchemistProfileForPlayer(player);
            screen.addLine(alchProfile.summaryLine);
            screen.addOption(
                6,
                "Comptoir d'alchimie locale",
                "Commander la formule signature de la ville ou des fioles dosées selon la qualité locale.",
                shopOpen,
                "shop.single.alchemist_workshop"
            );
        }
        else if (!temporaryRecommended && shop.getType() == ShopType::Library)
        {
            screen.addOption(
                6,
                "Pratiquer une langue",
                "Après le niveau conversation, travailler la fluidité avec un bibliothécaire plutôt que l'acheter instantanément.",
                shopOpen,
                "shop.single.language_practice"
            );
        }

        const std::vector<ShopReservationEntry> localRes = ShopReservationSystem::activeReservations(
            player,
            player.getCurrentCityId().empty() ? "valebrume" : player.getCurrentCityId(),
            shop.getType()
        );
        if (!localRes.empty())
        {
            screen.addOption(
                7,
                "Retirer un article réservé (" + std::to_string(localRes.size()) + ")",
                "Régler le solde restant et récupérer un article mis de côté en arrière-boutique.",
                shopOpen,
                "shop.single.claim_reservation"
            );
        }

        return screen;
    }

    int getMaxBuyQuantity(const ShopItem& item, const Player& player, int finalPrice);

    MenuScreen buildVendorTalkScreen(const ShopInventory& shop, Player& player)
    {
        const bool temporaryRecommended = isTemporaryRecommendedShop(shop);
        const std::string vendorName = temporaryRecommended ? temporaryMerchantDisplayName(shop) : getVendorNameForShop(shop.getType());
        const NpcPropagationResult localPropagation = NpcInformationPropagationSystem::propagateOneLocalFact(player, vendorName);
        MenuScreen screen("DISCUSSION", "shop.vendor_talk");
        screen.addLine(vendorName + " prend quelques secondes pour parler boutique, rumeurs et besoins du moment.");
        for (const std::string& introLine : NpcKnowledgeSystem::spontaneousIntroLines(player, vendorName))
        {
            screen.addLine(introLine);
        }
        if (localPropagation.transferred)
        {
            screen.addLine("Rumeur locale : " + localPropagation.sourceNpc + " a transmis une information qui a réellement atteint ce comptoir.");
        }
        for (const std::string& memoryLine : NpcKnowledgeSystem::conversationMemoryLines(player, vendorName, 2))
        {
            screen.addLine(memoryLine);
        }
        if (player.hasTitle("Porte-marque de la guilde"))
        {
            screen.addLine("Le vendeur reconnaît la marque de la guilde, mais précise qu'elle donne du crédit à ta parole, pas une remise automatique.");
        }
        if (player.hasTitle("Survivant des caisses"))
        {
            screen.addLine("Une caisse est discrètement éloignée de toi : ta précédente expérience avec le stock de Bob et Maurice a circulé.");
        }
        if (player.hasTitle("Triplement maudit"))
        {
            screen.addLine("Le vendeur garde une distance professionnelle et vérifie deux fois que rien dans son stock ne réagit à tes malédictions.");
        }

        if (temporaryRecommended)
        {
            if (vendorName == "Hero Villager")
            {
                screen.addLine("Hmmm... Les objets sont à vendre. Les défis, eux, doivent être mérités... Huuuh.");
                screen.addLine("Sa voix commence et se termine par un grognement bref, comme si chaque phrase devait être validée deux fois.");
            }
            else if (vendorName == "Bob et Maurice")
            {
                screen.addLine("Bob : Hannnn... hummm... hammmm.");
                screen.addLine("Maurice : « Mon collègue Bob a dit que ton sac manque clairement de caisses dangereuses. »");
                screen.addLine("Maurice : Huuuhhhhh... hannn.");
                screen.addLine("Bob : « Maurice demande si tu comptes lire les avertissements avant ou après l'explosion. »");
            }
            else
            {
                screen.addLine("« Prunigil m'a parlé de toi. Je reste peu de temps, alors regarde bien le stock avant mon départ. »");
                screen.addLine("Ce comptoir temporaire n'a pas de tableau de quêtes permanent, mais sa présence dépend de tes recommandations.");
            }
            screen.addLine("Style annoncé : " + temporaryMerchantSellingStyle(shop) + ".");
        }
        else
        {
            const std::vector<std::string> talkLines = chooseVendorTalkLines(shop.getType());
            for (const std::string& line : talkLines)
            {
                screen.addLine(line);
            }
            screen.addLine("Si ce contact a une vraie demande, utilise l'option de quêtes juste en dessous.");
        }

        screen.addOption(0, "Continuer", "", true, "shop.vendor_talk.continue");
        return screen;
    }


    MenuScreen buildShopStockScreen(const ShopInventory& shop, const Player& player, std::size_t pageIndex, std::size_t itemsPerPage)
    {
        const std::vector<ShopItem>& items = shop.getItems();
        const std::size_t totalPages = PagedMenu::pageCount(items.size(), itemsPerPage);
        const std::size_t first = PagedMenu::firstIndex(pageIndex, itemsPerPage);
        const std::size_t last = PagedMenu::lastIndexExclusive(items.size(), pageIndex, itemsPerPage);

        MenuScreen screen(shop.getName(), "shop.stock");
        screen.addLine("Argent disponible : " + player.getInventory().getWalletLine());
        screen.addLine("Race : " + player.getRaceText());
        screen.addLine(ShopPriceRules::buyQuoteStyleText(shop.getType()));
        const int localDiscount = localReputationDiscountForShop(player, shop.getType());
        if (localDiscount > 0)
        {
            screen.addLine("Avantage de réputation locale : -" + std::to_string(localDiscount) + "% sur cette boutique.");
        }
        const int defenseDiscount = cityDefenseGratitudeDiscountPercent(player, shop.getType());
        if (defenseDiscount > 0)
        {
            screen.addLine("Reconnaissance de défense : -" + std::to_string(defenseDiscount) + "% sur les achats pendant encore " + std::to_string(player.getInventory().countMaterialById("city_defense_gratitude_days_marker")) + " jour(s).");
        }
        const std::string activityPriceLine = scheduledCityActivityPriceLine(player, shop.getType());
        if (!activityPriceLine.empty())
        {
            screen.addLine(activityPriceLine);
        }
        const std::string capLine = cityEconomyCapLine(player, shop.getType());
        if (!capLine.empty())
        {
            screen.addLine(capLine);
        }
        screen.addLine(CityStockDynamicsSystem::availabilityLine(
            player.getCurrentCityId(),
            player.getWorldDaysElapsed(),
            player.getInventory().countMaterialById("city_repair_days_marker"),
            player.getInventory().countMaterialById("city_event_recent_days_marker"),
            shop.getType()));

        const ShopPromotionOffer promotion = promotionForShop(shop, player);
        if (promotion.active)
        {
            std::string promotionLine = promotion.clearance ? "Déstockage du comptoir" : "Article en réduction";
            promotionLine += " — jour " + std::to_string(promotion.dayInOffer) + "/3 : " + promotion.itemName;
            promotionLine += " (-" + std::to_string(promotion.discountPercent) + "%).";
            if (promotion.clearance)
            {
                promotionLine += " Lot d'invendus : " + std::to_string(promotion.remainingDiscountedQuantity())
                    + "/" + std::to_string(promotion.quantityLimit) + " unité(s) encore remisées.";
            }
            promotionLine += " Fin dans " + std::to_string(promotion.daysRemaining) + " jour(s).";
            screen.addLine(promotionLine);
        }

        if (items.empty())
        {
            screen.addLine("Aucun article disponible pour le moment.");
            screen.addOption(0, "Retour", "", true, "shop.stock.back");
            return screen;
        }

        screen.setPagination(pageIndex, totalPages);
        screen.addLine(PagedMenu::pageInfoText(pageIndex, totalPages, items.size()));
        screen.addLine("Affichage : " + PagedMenu::rangeText(first, last, items.size()));

        for (std::size_t i = first; i < last; ++i)
        {
            const int localIndex = static_cast<int>(i - first + 1);
            int finalPrice = applyShopBuyPriceForPlayer(shop, items[i], player);

            const bool canBuyNow = ShopTransactionSystem::canBeBoughtNow(items[i]);
            const bool soldOut = items[i].isSoldOut();
            const std::string accessBlockReason = localReputationAccessBlockReason(player, shop.getType(), items[i]);
            const bool locallyBlocked = !accessBlockReason.empty();
            const bool barterOffer = hasBlackMarketBarterOffer(shop, items[i]);
            const int barterMax = barterOffer ? getMaxBarterQuantity(items[i], player) : 0;
            const std::string categoryLabel = shopItemCategoryToText(items[i].getCategory());

            std::string label = items[i].getName() + shopWeaponClassCompatibilityTag(player, items[i])
                + " | Catégorie : " + categoryLabel
                + " | Prix : " + Money::formatEconomyUnits(finalPrice);

            const int itemPromotionDiscount = promotionDiscountPercentForItem(shop, items[i], player);
            if (promotion.active && promotion.itemId == items[i].getId())
            {
                if (itemPromotionDiscount > 0)
                {
                    label += promotion.clearance
                        ? " | Déstockage -" + std::to_string(itemPromotionDiscount) + "%"
                        : " | Offre 3 jours -" + std::to_string(itemPromotionDiscount) + "%";
                }
                else if (promotion.clearance)
                {
                    label += " | Lot remisé épuisé";
                }
            }

            if (items[i].getStock() >= 0)
            {
                label += " | Stock : " + std::to_string(items[i].getStock());
            }
            else
            {
                label += " | Stock : non limité";
            }

            if (soldOut)
            {
                label += " | Épuisé";
            }
            else if (!canBuyNow)
            {
                label += " | Indisponible : " + ShopTransactionSystem::purchaseAvailabilityReason(items[i]);
            }
            else if (locallyBlocked)
            {
                label += " | Accès réputation requis";
            }

            if (barterOffer)
            {
                label += " | Troc/unité : " + formatBarterRequirements(items[i]);
                label += barterMax > 0
                    ? " | Troc possible x" + std::to_string(barterMax)
                    : " | Troc impossible maintenant";
            }

            MenuOptionItemData itemData;
            itemData.structured = true;
            itemData.kind = "shop";
            itemData.section = categoryLabel;
            itemData.actionType = barterOffer ? "buy" : "buy";
            itemData.name = items[i].getName() + shopWeaponClassCompatibilityTag(player, items[i]);
            itemData.detail = items[i].getDescription();
            const std::string classCompatibilityLine = shopWeaponClassCompatibilityLine(player, items[i]);
            if (!classCompatibilityLine.empty())
            {
                itemData.reward = classCompatibilityLine;
            }
            itemData.price = Money::formatEconomyUnits(finalPrice);
            itemData.stock = items[i].getStock() >= 0 ? std::to_string(items[i].getStock()) : "non limité";
            if (soldOut)
            {
                itemData.status = "Épuisé";
            }
            else if (!canBuyNow)
            {
                itemData.status = "Indisponible : " + ShopTransactionSystem::purchaseAvailabilityReason(items[i]);
            }
            else if (locallyBlocked)
            {
                itemData.status = "Bloqué : " + accessBlockReason;
            }
            else if (getMaxBuyQuantity(items[i], player, finalPrice) <= 0)
            {
                itemData.status = "Argent insuffisant";
            }
            if (barterOffer)
            {
                itemData.reward = "Demande/unité : " + formatBarterRequirements(items[i]);
                itemData.maxQuantity = barterMax > 0 ? std::to_string(barterMax) : "0";
            }
            itemData.important = soldOut || !canBuyNow || locallyBlocked || barterOffer;

            screen.addOption(localIndex, label, "", true, "shop.stock.select." + std::to_string(i), itemData);
        }

        PagedMenu::addNavigationOptions(
            screen,
            pageIndex,
            totalPages,
            "shop.stock.back",
            "shop.stock.previous",
            "shop.stock.next",
            "Revenir au menu de la boutique.",
            "Voir les articles précédents.",
            "Voir les articles suivants."
        );

        return screen;
    }


    int getMaxBuyQuantity(const ShopItem& item, const Player& player, int finalPrice)
    {
        if (!ShopTransactionSystem::canBeBoughtNow(item) || item.isSoldOut())
        {
            return 0;
        }

        int affordable = finalPrice <= 0 ? 99 : static_cast<int>(player.getInventory().getTotalCopper() / Money::copperFromEconomyUnits(finalPrice));
        if (affordable <= 0)
        {
            return 0;
        }

        int stockLimit = item.getStock() > 0 ? item.getStock() : 99;
        int maxQuantity = std::min(stockLimit, affordable);

        if (item.isCommonInformation())
        {
            maxQuantity = std::min(maxQuantity, 1);
        }

        return std::max(0, maxQuantity);
    }


    std::string inventoryEntryPreferenceKey(const Player& player, ShopType shopType, int index)
    {
        if (shopType == ShopType::Weapon && player.getInventory().hasWeapon(index))
            return Inventory::weaponItemKey(player.getInventory().getWeapon(index));
        if (shopType == ShopType::Armor && player.getInventory().hasArmor(index))
            return Inventory::armorItemKey(player.getInventory().getArmor(index));
        if (shopType == ShopType::Consumable && player.getInventory().hasConsumable(index))
            return Inventory::consumableItemKey(player.getInventory().getConsumable(index));
        if (player.getInventory().hasMaterial(index))
            return Inventory::materialItemKey(player.getInventory().getMaterial(index));
        return "";
    }

    SellableEntryUiInfo getSellableEntryUiInfo(const Player& player, ShopType shopType, int index)
    {
        SellableEntryUiInfo info;

        if (shopType == ShopType::Weapon && player.getInventory().hasWeapon(index))
        {
            const Weapon weapon = player.getInventory().getWeapon(index);
            info.name = weapon.getName() + ownedWeaponClassCompatibilityTag(player, weapon);
            info.durability = formatEquipmentDurabilityText(weapon.getDurability(), weapon.getMaxDurability());
            info.enchantmentSummary = "Enchantements : " + weapon.getEnchantmentSummaryText();
            info.detail = "Arme possédée par le personnage. " + info.durability + ". " + info.enchantmentSummary + ". Prix ajusté par état, enchantements et acheteur spécialisé.";
            if (CombatClassSystem::hasWeaponAffinity(player, weapon.getType(), weapon.getName()))
            {
                info.status = "Bonus de classe";
                info.detail += " Synergie : " + CombatClassSystem::getWeaponAffinityLabel(player, weapon.getType(), weapon.getName()) + ".";
            }
            else if (CombatClassSystem::getWeaponHandlingAccuracyAdjustment(player, weapon.getType(), weapon.getName()) < 0
                || CombatClassSystem::getWeaponHandlingDamagePercent(player, weapon.getType(), weapon.getName()) < 100)
            {
                info.status = "Malus de classe";
                info.detail += " Avertissement : " + CombatClassSystem::getWeaponHandlingLabel(player, weapon.getType(), weapon.getName()) + ".";
            }
        }
        else if (shopType == ShopType::Armor && player.getInventory().hasArmor(index))
        {
            const Armor armor = player.getInventory().getArmor(index);
            info.name = armor.getName();
            info.durability = formatEquipmentDurabilityText(armor.getDurability(), armor.getMaxDurability());
            info.enchantmentSummary = "Enchantements : " + armor.getEnchantmentSummaryText();
            info.detail = "Armure ou tenue possédée par le personnage. " + info.durability + ". " + info.enchantmentSummary + ". Prix ajusté par état, enchantements et acheteur spécialisé.";
        }
        else if (shopType == ShopType::Consumable && player.getInventory().hasConsumable(index))
        {
            info.name = player.getInventory().getConsumable(index).getName();
            info.detail = "Consommable présent dans l'inventaire.";
        }
        else if (player.getInventory().hasMaterial(index))
        {
            Material material = player.getInventory().getMaterial(index);
            info.name = material.getName();
            info.quantity = "x" + std::to_string(material.getQuantity());
            info.detail = "Matériau présent dans l'inventaire.";

            if (material.hasSpecialQuality())
            {
                info.status = "Qualité : " + material.getQualityLabel();
            }
        }
        else
        {
            info.name = "Entrée inconnue";
            info.status = "Invalide";
            info.detail = "Cette entrée ne peut pas être résolue dans l'inventaire.";
        }

        const std::string preferenceKey = inventoryEntryPreferenceKey(player, shopType, index);
        const bool inventoryLocked = !preferenceKey.empty() && player.getInventory().isLockedItemKey(preferenceKey);
        const bool inventoryPinned = !preferenceKey.empty() && player.getInventory().isPinnedItemKey(preferenceKey);
        if (inventoryPinned)
        {
            info.name = "[ÉPINGLÉ] " + info.name;
        }
        if (inventoryLocked)
        {
            info.status = info.status.empty() ? "VERROUILLÉ" : (info.status + " | VERROUILLÉ");
            info.detail += " Une confirmation supplémentaire sera exigée avant la vente.";
        }

        info.sellable = ShopTransactionSystem::canShopBuyInventoryEntry(player, shopType, index);
        if (!info.sellable)
        {
            if (info.status.empty())
            {
                info.status = "Protégé";
            }
            info.label = info.name;
            if (!info.quantity.empty())
            {
                info.label += " " + info.quantity;
            }
            if (!info.durability.empty())
            {
                info.label += " | " + info.durability;
            }
            if (!info.enchantmentSummary.empty())
            {
                info.label += " | " + info.enchantmentSummary;
            }
            info.label += " | Statut : " + info.status;
            return info;
        }

        const int sellPrice = ShopTransactionSystem::getSellPriceForEntry(player, shopType, index);
        const int maxQuantity = ShopTransactionSystem::getMaxSellQuantityForEntry(player, shopType, index);
        info.price = Money::formatEconomyUnits(sellPrice);
        info.maxQuantity = "x" + std::to_string(maxQuantity);

        info.label = info.name;
        if (!info.quantity.empty())
        {
            info.label += " " + info.quantity;
        }
        if (!info.durability.empty())
        {
            info.label += " | " + info.durability;
        }
        if (!info.enchantmentSummary.empty())
        {
            info.label += " | " + info.enchantmentSummary;
        }
        if (!info.status.empty())
        {
            info.label += " | " + info.status;
        }
        info.label += " | Revente : " + info.price;
        info.label += " | Max : " + info.maxQuantity;
        return info;
    }

    std::string sellableEntryLabel(const Player& player, ShopType shopType, int index)
    {
        return getSellableEntryUiInfo(player, shopType, index).label;
    }

    MenuScreen buildShopItemScreen(const ShopInventory& shop, const ShopItem& item, const Player& player, bool withActions)
    {
        int finalBuyPrice = applyShopBuyPriceForPlayer(shop, item, player);

        int finalSellPrice = ShopPriceRules::applySellModifier(
            item.getSellPrice(),
            player.getRaceText(),
            player.getType()
        );
        const CityShopContext cityProfileContext = CityProfileSystem::shopContextFor(player.getCurrentCityId(), shop.getType());
        if (cityProfileContext.sellPriceModifierPercent != 0)
        {
            finalSellPrice = std::max(1, finalSellPrice * (100 + cityProfileContext.sellPriceModifierPercent) / 100);
        }
        const int chaSellMod = DndSystem::charismaShopSellModifierPercent(player);
        if (chaSellMod != 0)
        {
            finalSellPrice = std::max(1, (finalSellPrice * (100 + chaSellMod) + 50) / 100);
        }

        MenuScreen screen(withActions ? "ARTICLE" : "INSPECTION DÉTAILLÉE — ARTICLE", withActions ? "shop.item" : "shop.item.inspect.detail");
        screen.addLine("Nom : " + item.getName());
        screen.addLine("Catégorie : " + std::string(shopItemCategoryToText(item.getCategory())));
        screen.addLine("Prix d'achat : " + Money::formatEconomyUnits(finalBuyPrice));
        screen.addLine(item.getStock() >= 0
            ? "Stock : " + std::to_string(item.getStock())
            : "Stock : non limité");

        int maxBuyQuantity = getMaxBuyQuantity(item, player, finalBuyPrice);
        const std::string accessBlockReason = localReputationAccessBlockReason(player, shop.getType(), item);
        if (!accessBlockReason.empty())
        {
            screen.addLine("Accès local : " + accessBlockReason + ".");
        }
        if (maxBuyQuantity > 0 && accessBlockReason.empty())
        {
            screen.addLine("Quantité achetable maintenant : max x" + std::to_string(maxBuyQuantity));
        }

        if (!withActions)
        {
            screen.addLine("Description complète : " + item.getDescription());
            const std::string classCompatibilityLine = shopWeaponClassCompatibilityLine(player, item);
            if (!classCompatibilityLine.empty())
            {
                screen.addLine(classCompatibilityLine);
            }
            if (item.getCategory() == ShopItemCategory::Weapon && player.hasEquippedWeapon())
            {
                const Weapon& eq = player.getEquippedWeapon();
                screen.addLine("Arme actuellement équipée : " + eq.getName()
                    + " (+" + std::to_string(eq.getMinDamageBonus()) + " à +" + std::to_string(eq.getMaxDamageBonus())
                    + " dégâts, crit +" + std::to_string(eq.getCriticalBonus()) + ").");
            }
            else if (item.getCategory() == ShopItemCategory::Armor && player.hasEquippedArmor())
            {
                const Armor& eq = player.getEquippedArmor();
                screen.addLine("Armure actuellement équipée : " + eq.getName()
                    + " (+" + std::to_string(eq.getMaxHpBonus()) + " PV max, réduction " + std::to_string(eq.getDamageReduction()) + ").");
            }
            const int chaBuyDisplayMod = DndSystem::charismaShopBuyModifierPercent(player);
            if (chaBuyDisplayMod < 0)
            {
                screen.addLine("Charisme (négociation) : " + std::to_string(chaBuyDisplayMod) + "% sur l'achat.");
            }
            else if (chaBuyDisplayMod > 0)
            {
                screen.addLine("Charisme (négociation) : +" + std::to_string(chaBuyDisplayMod) + "% sur l'achat (présence difficile).");
            }
            const CityGameplayProfile cityGameplayProfile = CityProfileSystem::profileFor(player.getCurrentCityId());
            const CityEconomicPulse cityEconomicPulse = CityEconomyDynamicsSystem::stateFor(
                player.getCurrentCityId(),
                player.getWorldDaysElapsed(),
                player.getInventory().countMaterialById("city_repair_days_marker"),
                player.getInventory().countMaterialById("city_event_recent_days_marker")
            );
            screen.addLine("Profil de ville : richesse structurelle " + CityProfileSystem::wealthLabel(cityGameplayProfile.wealth)
                + " | richesse actuelle " + CityProfileSystem::wealthLabel(cityEconomicPulse.effectiveWealth)
                + " | sécurité " + CityProfileSystem::securityLabel(cityGameplayProfile.security) + ".");
            if (cityEconomicPulse.temporary)
            {
                screen.addLine("Conjoncture locale : " + cityEconomicPulse.headline + ".");
            }
            if (cityProfileContext.specializationStrength > 0)
            {
                const int effectiveQuality = CityArtisanServiceSystem::effectiveServiceQualityForPlayer(player, shop.getType());
                screen.addLine("Spécialité locale : " + cityProfileContext.specializationLabel
                    + " (niveau " + std::to_string(cityProfileContext.specializationStrength) + "/3)"
                    + " | qualité locale " + std::to_string(effectiveQuality) + "/100 ("
                    + CityArtisanServiceSystem::qualityTierLabel(effectiveQuality) + ").");
            }
            screen.addLine(ShopPriceRules::buyQuoteStyleText(shop.getType()));
            const ShopPromotionOffer promotion = promotionForShop(shop, player);
            if (promotion.active && promotion.itemId == item.getId())
            {
                const int itemPromotionDiscount = promotionDiscountPercentForItem(shop, item, player);
                if (itemPromotionDiscount > 0)
                {
                    screen.addLine((promotion.clearance ? "Déstockage" : "Offre du comptoir")
                        + std::string(" : -") + std::to_string(itemPromotionDiscount)
                        + "% | jour " + std::to_string(promotion.dayInOffer) + "/3.");
                    if (promotion.clearance)
                    {
                        screen.addLine("Invendus encore remisés : " + std::to_string(promotion.remainingDiscountedQuantity())
                            + "/" + std::to_string(promotion.quantityLimit) + ".");
                    }
                }
                else if (promotion.clearance)
                {
                    screen.addLine("Le lot d'invendus remisé est épuisé : l'article reste disponible au tarif normal si le stock le permet.");
                }
            }
            const int localDiscount = localReputationDiscountForShop(player, shop.getType());
            if (localDiscount > 0)
            {
                screen.addLine("Avantage de réputation locale appliqué : -" + std::to_string(localDiscount) + "%.");
            }
            const int defenseDiscount = cityDefenseGratitudeDiscountPercent(player, shop.getType());
            if (defenseDiscount > 0)
            {
                screen.addLine("Reconnaissance de défense appliquée : -" + std::to_string(defenseDiscount) + "%.");
            }
            const int activityModifier = scheduledCityActivityBuyModifierPercent(player, shop.getType());
            if (activityModifier < 0)
            {
                screen.addLine("Animation locale : -" + std::to_string(-activityModifier) + "% sur cette famille de prix.");
            }
            else if (activityModifier > 0)
            {
                screen.addLine("Demande locale : +" + std::to_string(activityModifier) + "% sur cette famille de prix.");
            }
            const std::string capLine = cityEconomyCapLine(player, shop.getType());
            if (!capLine.empty())
            {
                screen.addLine(capLine);
            }
            const std::string crisisPremiumLine = cityRepairCrisisPremiumLine(player, shop.getType());
            if (!crisisPremiumLine.empty())
            {
                screen.addLine(crisisPremiumLine);
            }
            const int netCityModifier = cityEconomyBuyModifierPercent(player, shop.getType());
            if (netCityModifier < 0)
            {
                screen.addLine("Effet économique local final : -" + std::to_string(-netCityModifier) + "% après plafond éventuel.");
            }
            else if (netCityModifier > 0)
            {
                screen.addLine("Effet économique local final : +" + std::to_string(netCityModifier) + "% après demandes locales.");
            }
            if (maxBuyQuantity > 0 && accessBlockReason.empty())
            {
                screen.addLine("Achat maximum estimé : " + Money::formatEconomyUnits(finalBuyPrice * maxBuyQuantity));
            }
            screen.addLine("Prix de revente estimé : " + Money::formatEconomyUnits(finalSellPrice));
            if (player.getRaceText().find("Démon") != std::string::npos
                || player.getRaceText().find("démon") != std::string::npos)
            {
                screen.addLine("Note : ton apparence démoniaque influence déjà certains prix.");
            }
            if (ShopPriceRules::hasCraftClassTradeBonus(player.getType()))
            {
                screen.addLine("Note : ta classe d'artisanat négocie légèrement mieux les prix.");
            }
        }

        if (hasBlackMarketBarterOffer(shop, item))
        {
            int maxBarterQuantity = getMaxBarterQuantity(item, player);
            screen.addLine("Troc du marché noir par unité : " + formatBarterRequirements(item));

            if (maxBarterQuantity > 0)
            {
                screen.addLine("Quantité échangeable maintenant : max x" + std::to_string(maxBarterQuantity));
                screen.addLine("Demande totale au maximum : " + formatBarterRequirements(item, maxBarterQuantity));
            }
            else
            {
                screen.addLine("Troc impossible maintenant : composants insuffisants.");
            }
        }

        if (!ShopTransactionSystem::canBeBoughtNow(item))
        {
            screen.addLine("Raison de l'indisponibilité : " + ShopTransactionSystem::purchaseAvailabilityReason(item) + ".");
        }
        else if (item.isSoldOut())
        {
            screen.addLine("Raison de l'indisponibilité : stock épuisé.");
        }

        if (withActions)
        {
            const bool barterAvailable = hasBlackMarketBarterOffer(shop, item);
            const bool canBuyWithGold = maxBuyQuantity > 0 && accessBlockReason.empty();
            const int maxBarterQuantity = barterAvailable ? getMaxBarterQuantity(item, player) : 0;

            MenuOptionItemData buyData;
            buyData.structured = true;
            buyData.kind = "shop";
            buyData.section = shopItemCategoryToText(item.getCategory());
            buyData.actionType = "buy";
            buyData.name = item.getName() + shopWeaponClassCompatibilityTag(player, item);
            buyData.detail = item.getDescription();
            buyData.price = Money::formatEconomyUnits(finalBuyPrice);
            buyData.stock = item.getStock() >= 0 ? std::to_string(item.getStock()) : "non limité";
            buyData.maxQuantity = std::to_string(maxBuyQuantity);
            buyData.status = canBuyWithGold ? "Disponible" : (accessBlockReason.empty() ? std::string("Bloqué") : "Bloqué : " + accessBlockReason);
            buyData.important = !canBuyWithGold;

            std::string buyBlockDetail;
            if (!accessBlockReason.empty())
            {
                buyBlockDetail = "Achat impossible : " + accessBlockReason + ".";
            }
            else if (!ShopTransactionSystem::canBeBoughtNow(item))
            {
                buyBlockDetail = "Achat impossible : " + ShopTransactionSystem::purchaseAvailabilityReason(item) + ".";
            }
            else if (item.isSoldOut())
            {
                buyBlockDetail = "Achat impossible : stock épuisé.";
            }
            else
            {
                buyBlockDetail = "Achat impossible : fonds insuffisants (" + Money::formatEconomyUnits(finalBuyPrice) + " requis).";
            }

            screen.addOption(0, "Retour", "", true, "shop.item.back");
            screen.addOption(
                1,
                "Acheter avec le portefeuille",
                canBuyWithGold
                    ? "Acheter cet article avec l'ensemble des pièces disponibles, converties automatiquement."
                    : buyBlockDetail,
                canBuyWithGold,
                "shop.item.buy",
                buyData
            );
            screen.addOption(2, "Inspecter en détail", "Voir la description complète, les modificateurs économiques locaux, la revente et la comparaison d'équipement.", true, "shop.item.inspect");

            if (barterAvailable)
            {
                MenuOptionItemData barterData;
                barterData.structured = true;
                barterData.kind = "shop";
                barterData.section = "Marché noir";
                barterData.actionType = "barter";
                barterData.name = item.getName() + shopWeaponClassCompatibilityTag(player, item);
                barterData.detail = item.getDescription();
                barterData.reward = "Demande/unité : " + formatBarterRequirements(item);
                barterData.stock = item.getStock() >= 0 ? std::to_string(item.getStock()) : "non limité";
                barterData.maxQuantity = std::to_string(maxBarterQuantity);
                barterData.status = maxBarterQuantity > 0 ? "Troc possible" : "Composants insuffisants";
                barterData.important = maxBarterQuantity <= 0;

                screen.addOption(
                    3,
                    "Troquer des objets",
                    maxBarterQuantity > 0
                        ? "Échanger les composants demandés contre cet article."
                        : "Troc impossible maintenant : composants ou stock insuffisants.",
                    maxBarterQuantity > 0,
                    "shop.item.barter",
                    barterData
                );
            }

            if (ShopTransactionSystem::canBeBoughtNow(item) && !item.isSoldOut() && !isTemporaryRecommendedShop(shop))
            {
                std::string trustReason;
                const bool trusted = ShopReservationSystem::canPlayerReserve(player, trustReason);
                const int resTotal = ShopReservationSystem::computeReservedTotalPrice(finalBuyPrice);
                const int resDeposit = ShopReservationSystem::computeDepositAmount(resTotal);
                const bool canAffordDeposit = player.getInventory().getTotalCopper() >= Money::copperFromEconomyUnits(resDeposit);
                const bool underCap = ShopReservationSystem::totalActiveReservationCount(player) < ShopReservationSystem::MaxActiveReservations;
                const bool canReserveNow = trusted && canAffordDeposit && underCap && accessBlockReason.empty();
                std::string resHint;
                if (!trusted) resHint = trustReason;
                else if (!underCap) resHint = "Limite de " + std::to_string(ShopReservationSystem::MaxActiveReservations) + " réservations actives atteinte.";
                else if (!canAffordDeposit) resHint = "Acompte insuffisant (" + Money::formatEconomyUnits(resDeposit) + " requis sur " + Money::formatEconomyUnits(resTotal) + " avec +10 % de garde).";
                else resHint = "Verser " + Money::formatEconomyUnits(resDeposit) + " d'acompte (total réservé " + Money::formatEconomyUnits(resTotal) + ", +10 % de garde, conservé 7 jours).";

                screen.addOption(
                    4,
                    "Réserver / Mettre de côté (acompte " + Money::formatEconomyUnits(resDeposit) + ")",
                    resHint,
                    canReserveNow,
                    "shop.item.reserve"
                );
            }
        }

        return screen;
    }

    void openSellMenu(Player& player, const ShopInventory& shop)
    {
        bool selling = true;
        std::size_t pageIndex = 0;
        const std::size_t itemsPerPage = 10;

        while (selling)
        {
            Console::clear();
            int maxChoice = ShopTransactionSystem::getSellableEntryCount(player, shop.getType());
            MenuScreen sellScreen("REVENTE", "shop.sell");
            sellScreen.addLine("Boutique : " + shop.getName());
            sellScreen.addLine("Argent actuel : " + player.getInventory().getWalletLine());
            sellScreen.addLine("Les entrées protégées ou incompatibles restent visibles, mais ne peuvent pas être vendues.");
            sellScreen.addLine("Prix : la durabilité baisse la valeur, les enchantements l'augmentent, et un bon acheteur paie mieux.");
            if (shop.getType() == ShopType::MonsterMaterial)
            {
                sellScreen.addLine("Ce comptoir est spécialisé dans les composants de monstres : la guilde et les collecteurs spécialisés constituent leur filière de référence.");
            }

            if (maxChoice <= 0)
            {
                sellScreen.addLine("Rien à vendre ici pour le moment.");
                sellScreen.addBackOption("Retour", "shop.sell.back");
                TerminalInterface::askMenuChoiceFromOptions(
                    sellScreen,
                    "Entre 0 pour revenir."
                );
                Console::clear();
                return;
            }

            const std::size_t totalEntries = static_cast<std::size_t>(maxChoice);
            const std::size_t totalPages = PagedMenu::pageCount(totalEntries, itemsPerPage);
            if (pageIndex >= totalPages)
            {
                pageIndex = totalPages > 0 ? totalPages - 1 : 0;
            }

            const std::size_t first = PagedMenu::firstIndex(pageIndex, itemsPerPage);
            const std::size_t last = PagedMenu::lastIndexExclusive(totalEntries, pageIndex, itemsPerPage);
            const int localCount = static_cast<int>(last - first);

            sellScreen.setPagination(pageIndex, totalPages);
            sellScreen.addLine(PagedMenu::pageInfoText(pageIndex, totalPages, totalEntries));
            sellScreen.addLine("Affichage : " + PagedMenu::rangeText(first, last, totalEntries));

            for (std::size_t i = first; i < last; ++i)
            {
                const int localIndex = static_cast<int>(i - first + 1);
                const int inventoryIndex = static_cast<int>(i);
                const SellableEntryUiInfo entryInfo = getSellableEntryUiInfo(player, shop.getType(), inventoryIndex);
                MenuOptionItemData itemData;
                itemData.structured = true;
                itemData.kind = "shop";
                itemData.section = "Revente";
                itemData.actionType = "sell";
                itemData.name = entryInfo.name;
                itemData.quantity = entryInfo.quantity;
                itemData.detail = entryInfo.detail;
                itemData.status = entryInfo.status;
                itemData.price = entryInfo.price;
                itemData.maxQuantity = entryInfo.maxQuantity;
                itemData.important = !entryInfo.sellable || !entryInfo.status.empty();

                sellScreen.addOption(
                    localIndex,
                    entryInfo.label,
                    entryInfo.sellable
                        ? "Vendre cet objet ou une quantité si plusieurs exemplaires sont disponibles."
                        : "Cette entrée reste visible, mais le marchand ne peut pas l'acheter.",
                    entryInfo.sellable,
                    "shop.sell.select." + std::to_string(inventoryIndex),
                    itemData
                );
            }

            PagedMenu::addNavigationOptions(
                sellScreen,
                pageIndex,
                totalPages,
                "shop.sell.back",
                "shop.sell.previous",
                "shop.sell.next",
                "Revenir au menu de la boutique.",
                "Voir les objets précédents.",
                "Voir les objets suivants."
            );

            int choice = TerminalInterface::askMenuChoiceFromOptions(
                sellScreen,
                "Choix refusé : sélectionne une entrée affichée, 98/99 pour tourner les pages, ou 0 pour revenir."
            );

            if (choice == 0)
            {
                selling = false;
                continue;
            }

            if (choice == 98 && pageIndex > 0)
            {
                pageIndex--;
                continue;
            }

            if (choice == 99 && pageIndex + 1 < totalPages)
            {
                pageIndex++;
                continue;
            }

            if (choice < 1 || choice > localCount)
            {
                showShopResult(
                    "CHOIX INDISPONIBLE",
                    "shop.sell.invalid_choice",
                    {
                        "Cette entrée n'existe pas sur la page de revente actuelle.",
                        "Utilise uniquement les choix affichés par la boutique."
                    }
                );
                continue;
            }

            int index = static_cast<int>(first) + choice - 1;

            if (!ShopTransactionSystem::canShopBuyInventoryEntry(player, shop.getType(), index))
            {
                showShopResult(
                    "VENTE IMPOSSIBLE",
                    "shop.sell.blocked",
                    {
                        "Entrée : " + sellableEntryLabel(player, shop.getType(), index),
                        "Statut : protégée ou refusée par cette boutique.",
                        "Raison possible : équipement porté, objet de base, entrée invalide ou mauvais type de marchand.",
                        "Aucun objet n'a été retiré de ton inventaire."
                    }
                );
                continue;
            }

            int sellPrice = ShopTransactionSystem::getSellPriceForEntry(
                player,
                shop.getType(),
                index
            );

            int maxQuantity = ShopTransactionSystem::getMaxSellQuantityForEntry(player, shop.getType(), index);
            int quantity = 1;

            if (maxQuantity > 1)
            {
                quantity = MessageScreen::askQuantity(
                    "QUANTITÉ À VENDRE",
                    "shop.sell.quantity",
                    {
                        "Boutique : " + shop.getName(),
                        "Maximum vendable : x" + std::to_string(maxQuantity),
                        "Prix unitaire estimé : " + Money::formatEconomyUnits(sellPrice)
                    },
                    1,
                    maxQuantity,
                    "Veuillez choisir une quantité valide."
                );
            }

            const long long copperBeforeSale = player.getInventory().getTotalCopper();
            const std::string selectedEntryLabel = sellableEntryLabel(player, shop.getType(), index);
            const int totalSellPrice = sellPrice * quantity;

            const bool confirmSale = askShopConfirmation(
                "CONFIRMER LA VENTE",
                "shop.sell.confirm",
                {
                    "Boutique : " + shop.getName(),
                    "Objet : " + selectedEntryLabel,
                    "Quantité : x" + std::to_string(quantity),
                    "Prix unitaire : " + Money::formatEconomyUnits(sellPrice),
                    "Total reçu : " + Money::formatEconomyUnits(totalSellPrice),
                    "Rachat : l'objet restera récupérable ici jusqu'au prochain combat avec un surcoût."
                },
                "Confirmer la vente",
                "Annuler la vente",
                "shop.sell"
            );

            if (!confirmSale)
            {
                showShopResult(
                    "VENTE ANNULÉE",
                    "shop.sell.cancelled",
                    {
                        "Objet : " + selectedEntryLabel,
                        "Aucun objet n'a quitté ton inventaire.",
                        "Le marchand range déjà sa bourse, légèrement déçu."
                    }
                );
                continue;
            }

            const std::string salePreferenceKey = inventoryEntryPreferenceKey(player, shop.getType(), index);
            if (!salePreferenceKey.empty() && player.getInventory().isLockedItemKey(salePreferenceKey))
            {
                const bool confirmLockedSale = askShopConfirmation(
                    "OBJET VERROUILLÉ",
                    "shop.sell.locked_confirm",
                    {
                        "Objet : " + selectedEntryLabel,
                        "Cet objet est verrouillé dans ton inventaire.",
                        "Le verrou restera actif si tu retrouves un objet empilable du même type."
                    },
                    "Vendre malgré le verrou",
                    "Conserver l'objet",
                    "shop.sell.locked"
                );
                if (!confirmLockedSale)
                {
                    showShopResult("VENTE ANNULÉE", "shop.sell.locked_cancelled", {"Le verrou a protégé l'objet.", "Aucun objet n'a été vendu."});
                    continue;
                }
            }

            ShopTransactionSystem::clearLastTransactionNotes();
            const bool saleSucceeded = ShopTransactionSystem::sellInventoryEntryQuantity(
                player,
                shop.getType(),
                index,
                sellPrice,
                quantity
            );

            showShopTransactionResult(
                saleSucceeded ? "VENTE TERMINÉE" : "VENTE REFUSÉE",
                saleSucceeded ? "shop.sell.result.success" : "shop.sell.result.failed",
                saleSucceeded
                    ? std::vector<std::string>{
                        "Objet vendu : " + selectedEntryLabel,
                        "Quantité : x" + std::to_string(quantity),
                        "Argent reçu : " + Money::formatEconomyUnits(totalSellPrice),
                        "Argent avant : " + Money::formatCurrencyOverviewFromCopper(copperBeforeSale),
                        "Argent actuel : " + player.getInventory().getWalletLine(),
                        "Rachat : disponible dans cette boutique jusqu'au prochain combat."
                    }
                    : std::vector<std::string>{
                        "Objet demandé : " + selectedEntryLabel,
                        "Quantité demandée : x" + std::to_string(quantity),
                        "La transaction a été refusée ou interrompue.",
                        "Aucune confirmation de rachat n'est ajoutée pour cette tentative."
                    }
            );
        }
    }


    void openBuybackMenu(Player& player, const ShopInventory& shop)
    {
        bool buyingBack = true;
        std::size_t pageIndex = 0;
        const std::size_t itemsPerPage = 10;

        while (buyingBack)
        {
            Console::clear();
            const int count = ShopTransactionSystem::getBuybackEntryCount(shop.getType());
            MenuScreen screen("RACHAT", "shop.buyback");
            screen.addLine("Boutique : " + shop.getName());
            screen.addLine("Argent actuel : " + player.getInventory().getWalletLine());
            screen.addLine("Les objets vendus ici peuvent être rachetés jusqu'au prochain combat.");
            screen.addLine("Le prix est plus haut que la revente : frais, paperasse, mauvaise foi du marchand, bref la vie.");

            if (count <= 0)
            {
                screen.addLine("Aucun objet à racheter dans cette boutique.");
                screen.addBackOption("Retour", "shop.buyback.back");
                TerminalInterface::askMenuChoiceFromOptions(
                    screen,
                    "Entre 0 pour revenir."
                );
                return;
            }

            const std::size_t totalEntries = static_cast<std::size_t>(count);
            const std::size_t totalPages = PagedMenu::pageCount(totalEntries, itemsPerPage);
            if (pageIndex >= totalPages)
            {
                pageIndex = totalPages > 0 ? totalPages - 1 : 0;
            }

            const std::size_t first = PagedMenu::firstIndex(pageIndex, itemsPerPage);
            const std::size_t last = PagedMenu::lastIndexExclusive(totalEntries, pageIndex, itemsPerPage);
            const int localCount = static_cast<int>(last - first);

            screen.setPagination(pageIndex, totalPages);
            screen.addLine(PagedMenu::pageInfoText(pageIndex, totalPages, totalEntries));
            screen.addLine("Affichage : " + PagedMenu::rangeText(first, last, totalEntries));

            for (std::size_t i = first; i < last; ++i)
            {
                const int localIndex = static_cast<int>(i - first + 1);
                const int buybackIndex = static_cast<int>(i);
                const std::string name = ShopTransactionSystem::getBuybackEntryName(shop.getType(), buybackIndex);
                const std::string kindLabel = ShopTransactionSystem::getBuybackEntryKindLabel(shop.getType(), buybackIndex);
                const int quantity = ShopTransactionSystem::getBuybackEntryQuantity(shop.getType(), buybackIndex);
                const int price = ShopTransactionSystem::getBuybackEntryPrice(shop.getType(), buybackIndex);
                const bool affordable = player.getInventory().getTotalCopper() >= Money::copperFromEconomyUnits(price);
                const std::string label = name
                    + (quantity > 1 ? " x" + std::to_string(quantity) : "")
                    + " | Type : " + kindLabel
                    + " | Rachat : " + Money::formatEconomyUnits(price)
                    + " | " + (affordable ? "Récupérable" : "Argent insuffisant");

                MenuOptionItemData itemData;
                itemData.structured = true;
                itemData.kind = "shop";
                itemData.section = "Rachat";
                itemData.actionType = "buyback";
                itemData.name = name;
                itemData.quantity = quantity > 1 ? "x" + std::to_string(quantity) : "";
                itemData.price = Money::formatEconomyUnits(price);
                itemData.status = affordable ? "Avant prochain combat" : "Argent insuffisant";
                itemData.detail = "Récupérer un objet vendu récemment dans cette boutique.";
                itemData.important = !affordable;

                screen.addOption(
                    localIndex,
                    label,
                    affordable
                        ? itemData.detail
                        : "Entrée visible, mais la valeur totale du portefeuille ne suffit pas pour la récupérer maintenant.",
                    affordable,
                    "shop.buyback.select." + std::to_string(buybackIndex),
                    itemData
                );
            }

            PagedMenu::addNavigationOptions(
                screen,
                pageIndex,
                totalPages,
                "shop.buyback.back",
                "shop.buyback.previous",
                "shop.buyback.next",
                "Revenir au menu de la boutique.",
                "Voir les rachats précédents.",
                "Voir les rachats suivants."
            );

            int choice = TerminalInterface::askMenuChoiceFromOptions(
                screen,
                "Choix refusé : sélectionne une entrée affichée, 98/99 pour tourner les pages, ou 0 pour revenir."
            );
            if (choice == 0)
            {
                buyingBack = false;
                continue;
            }

            if (choice == 98 && pageIndex > 0)
            {
                pageIndex--;
                continue;
            }

            if (choice == 99 && pageIndex + 1 < totalPages)
            {
                pageIndex++;
                continue;
            }

            if (choice < 1 || choice > localCount)
            {
                showShopResult(
                    "CHOIX INDISPONIBLE",
                    "shop.buyback.invalid_choice",
                    {
                        "Cette entrée n'existe pas sur la page de rachat actuelle.",
                        "Utilise uniquement les choix affichés par la boutique."
                    }
                );
                continue;
            }

            const int buybackIndex = static_cast<int>(first) + choice - 1;
            const std::string buybackName = ShopTransactionSystem::getBuybackEntryName(shop.getType(), buybackIndex);
            const int buybackQuantity = ShopTransactionSystem::getBuybackEntryQuantity(shop.getType(), buybackIndex);
            const int buybackPrice = ShopTransactionSystem::getBuybackEntryPrice(shop.getType(), buybackIndex);
            const long long copperBeforeBuyback = player.getInventory().getTotalCopper();

            const bool confirmBuyback = askShopConfirmation(
                "CONFIRMER LE RACHAT",
                "shop.buyback.confirm",
                {
                    "Boutique : " + shop.getName(),
                    "Objet : " + buybackName,
                    "Prix de récupération : " + Money::formatEconomyUnits(buybackPrice),
                    "Argent disponible : " + Money::formatCurrencyOverviewFromCopper(copperBeforeBuyback),
                    "Limite : cette occasion disparaît au prochain combat."
                },
                "Racheter l'objet",
                "Annuler le rachat",
                "shop.buyback"
            );

            if (!confirmBuyback)
            {
                showShopResult(
                    "RACHAT ANNULÉ",
                    "shop.buyback.cancelled",
                    {
                        "Objet : " + buybackName,
                        "L'objet reste disponible tant qu'aucun combat n'est lancé.",
                        "Aucune pièce n'a été dépensée."
                    }
                );
                continue;
            }

            ShopTransactionSystem::clearLastTransactionNotes();
            const bool buybackSucceeded = ShopTransactionSystem::buyBackEntry(player, shop.getType(), buybackIndex);
            showShopTransactionResult(
                buybackSucceeded ? "RACHAT TERMINÉ" : "RACHAT REFUSÉ",
                buybackSucceeded ? "shop.buyback.result.success" : "shop.buyback.result.failed",
                buybackSucceeded
                    ? std::vector<std::string>{
                        "Objet récupéré : " + buybackName,
                        "Quantité récupérée : x" + std::to_string(std::max(1, buybackQuantity)),
                        "Prix payé : " + Money::formatEconomyUnits(buybackPrice),
                        "Argent avant : " + Money::formatCurrencyOverviewFromCopper(copperBeforeBuyback),
                        "Argent actuel : " + player.getInventory().getWalletLine(),
                        "L'entrée de rachat a été retirée de cette boutique."
                    }
                    : std::vector<std::string>{
                        "Objet demandé : " + buybackName,
                        "Prix demandé : " + Money::formatEconomyUnits(buybackPrice),
                        "Argent actuel : " + player.getInventory().getWalletLine(),
                        "Raison possible : argent insuffisant ou entrée déjà disparue."
                    }
            );
        }
    }


    void openSingleShop(Player& player, ShopInventory& shop)
    {
        // In-person handoff of 25% deposit refund if a reservation in this shop passed its +4 grace days
        {
            std::vector<std::string> refundLines;
            const std::string cityId = player.getCurrentCityId().empty() ? "valebrume" : player.getCurrentCityId();
            if (ShopReservationSystem::deliverPendingShopRefunds(player, cityId, shop.getType(), refundLines) > 0)
            {
                showShopResult("RELIQUAT DE RÉSERVATION RENDU", "shop.reservations.refund_vendor", refundLines);
            }
        }

        bool stayInShop = true;
        bool bobMauriceTrialOfferedThisVisit = false;

        if (shop.getType() == ShopType::Library)
        {
            Random loreRandom;
            LegendTriggerSystem::maybeDisplayLibraryLoreWhisper(loreRandom);
        }

        while (stayInShop)
        {
            Console::clear();
            const int buybackCount = ShopTransactionSystem::getBuybackEntryCount(shop.getType());
            int shopChoice = TerminalInterface::askMenuChoiceFromOptions(
                buildShopMainScreen(shop, player),
                (shop.getType() == ShopType::Lodging || shop.getType() == ShopType::Transport || shop.getType() == ShopType::CityService || shop.getType() == ShopType::Church || shop.getType() == ShopType::Enchanter || shop.getType() == ShopType::Library)
                    ? "Veuillez choisir acheter, vendre, discuter, quêtes, service spécial, ou 0 pour revenir."
                    : (buybackCount > 0
                        ? "Veuillez choisir acheter, vendre, discuter, quêtes, rachat, ou 0 pour revenir."
                        : "Veuillez choisir acheter, vendre, discuter, quêtes, ou 0 pour revenir.")
            );

            if (shopChoice == 0)
            {
                if (isBobMauriceTemporaryShop(shop)
                    && !bobMauriceTrialOfferedThisVisit
                    && player.getExplorationSceneCooldownRemainingDays("bob_maurice_crate_trial") <= 0)
                {
                    bobMauriceTrialOfferedThisVisit = true;
                    runBobMauriceCrateTrial(player);
                }
                stayInShop = false;
                continue;
            }

            if (!shopIsOpenForPlayer(shop, player))
            {
                showShopResult(
                    "BOUTIQUE FERMÉE",
                    "shop.single.closed",
                    {
                        shop.getName() + " est fermée pour le moment.",
                        shopOpenStatusLine(shop, player),
                        "Temps actuel : " + player.formatWorldDateTimeLine()
                    }
                );
                continue;
            }

            if (shopChoice == 2)
            {
                openSellMenu(player, shop);
                continue;
            }

            if (shopChoice == 3)
            {
                Console::clear();
                TerminalInterface::renderMenuScreen(buildVendorTalkScreen(shop, player));
                Console::waitForEnter();
                continue;
            }

            if (shopChoice == 4)
            {
                if (isTemporaryRecommendedShop(shop) && !isSpecialLegendaryMerchantShop(shop))
                {
                    showShopResult(
                        "COMPTOIR TEMPORAIRE",
                        "shop.temporary.no_quest_board",
                        {
                            temporaryMerchantDisplayName(shop) + " ne tient pas de tableau de quêtes permanent.",
                            "Ce vendeur est ici grâce à une recommandation de Prunigil et repartira selon son propre calendrier."
                        }
                    );
                    continue;
                }
                Console::clear();
                QuestMenu::talkToClient(
                    player,
                    isTemporaryRecommendedShop(shop) ? temporaryMerchantDisplayName(shop) : getVendorNameForShop(shop.getType())
                );
                continue;
            }

            if (shopChoice == 5)
            {
                openBuybackMenu(player, shop);
                continue;
            }

            if (shopChoice == 6)
            {
                if (shop.getType() == ShopType::Lodging)
                {
                    openLodgingServiceMenu(player);
                    continue;
                }

                if (shop.getType() == ShopType::Transport)
                {
                    openTransportServiceMenu(player);
                    continue;
                }

                if (shop.getType() == ShopType::CityService)
                {
                    openCityServiceSpecialMenu(player);
                    continue;
                }

                if (shop.getType() == ShopType::Church)
                {
                    ChurchServiceMenu::open(player);
                    continue;
                }

                if (shop.getType() == ShopType::Enchanter)
                {
                    EnchanterServiceMenu::open(player);
                    continue;
                }

                if (shop.getType() == ShopType::Blacksmith)
                {
                    ArtisanWorkshopMenu::openBlacksmith(player);
                    continue;
                }

                if (shop.getType() == ShopType::Alchemist)
                {
                    ArtisanWorkshopMenu::openAlchemist(player);
                    continue;
                }

                if (shop.getType() == ShopType::Library)
                {
                    LanguagePracticeMenu::open(player);
                    continue;
                }

                showShopResult(
                    "SERVICE INDISPONIBLE",
                    "shop.single.service_unavailable",
                    {
                        "Cette boutique ne propose pas encore d'action spéciale hors achat/vente.",
                        "Utilise les choix affichés par le menu pour éviter les actions fantômes."
                    }
                );
                continue;
            }

            if (shopChoice == 7)
            {
                const std::string cityId = player.getCurrentCityId().empty() ? "valebrume" : player.getCurrentCityId();
                const std::vector<ShopReservationEntry> localRes = ShopReservationSystem::activeReservations(player, cityId, shop.getType());
                MenuScreen resScreen("ARTICLES RÉSERVÉS", "shop.reservations.list");
                resScreen.addLine("Articles mis de côté pour toi dans cette boutique (garde 7 jours).");
                resScreen.addLine("Argent actuel : " + player.getInventory().getWalletLine());
                resScreen.addBackOption("Retour", "shop.reservations.back");
                for (std::size_t i = 0; i < localRes.size(); ++i)
                {
                    const ShopReservationEntry& r = localRes[i];
                    resScreen.addOption(
                        static_cast<int>(i + 1),
                        r.itemName + (r.inGracePeriod ? " [en retard — tolérance 4j]" : "") + " — Solde : " + Money::formatEconomyUnits(r.remainingBalance),
                        "Acompte déjà versé : " + Money::formatEconomyUnits(r.depositPaid)
                            + " | Date prévue : jour " + std::to_string(r.expiresAtDay + 1)
                            + " (revendu après le jour " + std::to_string(r.forfeitAtDay + 1) + ").",
                        true,
                        "shop.reservations.claim." + std::to_string(i + 1)
                    );
                }
                const int rPick = TerminalInterface::askMenuChoiceFromOptions(resScreen, "Choix invalide.");
                Console::clear();
                if (rPick >= 1 && rPick <= static_cast<int>(localRes.size()))
                {
                    std::vector<std::string> claimLines;
                    std::string claimReason;
                    const bool ok = ShopReservationSystem::claimReservation(player, localRes[static_cast<std::size_t>(rPick - 1)].reservationKey, claimLines, claimReason);
                    if (!ok) claimLines.push_back(claimReason);
                    showShopResult(ok ? "RETRAIT EFFECTUÉ" : "RETRAIT IMPOSSIBLE", ok ? "shop.reservations.claimed" : "shop.reservations.failed", claimLines);
                }
                continue;
            }

            // Retire de la vitrine d'achat les références non activées en vente directe (plus lisible).
            {
                auto& rawItems = shop.getMutableItems();
                rawItems.erase(
                    std::remove_if(rawItems.begin(), rawItems.end(), [&](const ShopItem& candidate) {
                        return !ShopTransactionSystem::canBeBoughtNow(candidate) && !hasBlackMarketBarterOffer(shop, candidate);
                    }),
                    rawItems.end()
                );
            }

            bool buyMenuOpen = true;
            std::size_t pageIndex = 0;
            const std::size_t itemsPerPage = 10;

            while (buyMenuOpen)
            {
                Console::clear();
                const MenuScreen stockScreen = buildShopStockScreen(shop, player, pageIndex, itemsPerPage);

                const std::vector<ShopItem>& items = shop.getItems();
                const std::size_t totalPages = PagedMenu::pageCount(items.size(), itemsPerPage);
                const std::size_t first = PagedMenu::firstIndex(pageIndex, itemsPerPage);
                const std::size_t last = PagedMenu::lastIndexExclusive(items.size(), pageIndex, itemsPerPage);
                const int localCount = static_cast<int>(last - first);

                int itemChoice = TerminalInterface::askMenuChoiceFromOptions(
                    stockScreen,
                    "Veuillez choisir un article affiché, 98/99 pour tourner les pages, ou 0 pour revenir."
                );

                if (itemChoice == 0)
                {
                    buyMenuOpen = false;
                    continue;
                }

                if (itemChoice == 98 && pageIndex > 0)
                {
                    pageIndex--;
                    continue;
                }

                if (itemChoice == 99 && pageIndex + 1 < totalPages)
                {
                    pageIndex++;
                    continue;
                }

                if (itemChoice < 1 || itemChoice > localCount)
                {
                    showShopResult(
                        "CHOIX INDISPONIBLE",
                        "shop.stock.invalid_choice",
                        {
                            "Cette entrée n'existe pas sur la page actuelle.",
                            "Utilise les choix affichés par le menu pour continuer."
                        }
                    );
                    continue;
                }

                ShopItem& item = shop.getMutableItems()[first + static_cast<std::size_t>(itemChoice - 1)];
                bool itemMenuOpen = true;

                while (itemMenuOpen)
                {
                    Console::clear();
                    bool barterAvailable = hasBlackMarketBarterOffer(shop, item);
                    int actionChoice = TerminalInterface::askMenuChoiceFromOptions(
                        buildShopItemScreen(shop, item, player, true),
                        barterAvailable
                            ? "Choisis une action disponible : retour, achat, inspection ou troc."
                            : "Choisis une action disponible : retour, achat ou inspection."
                    );

                    if (actionChoice == 0)
                    {
                        itemMenuOpen = false;
                    }
                    else if (actionChoice == 1)
                    {
                        int finalPrice = applyShopBuyPriceForPlayer(shop, item, player);

                        int maxQuantity = getMaxBuyQuantity(item, player, finalPrice);
                        const ShopPromotionOffer activePromotion = promotionForShop(shop, player);
                        const bool discountedPromotionPurchase = activePromotion.discountAvailable()
                            && activePromotion.itemId == item.getId()
                            && promotionDiscountPercentForItem(shop, item, player) > 0;
                        if (discountedPromotionPurchase && activePromotion.clearance)
                        {
                            maxQuantity = std::min(maxQuantity, activePromotion.remainingDiscountedQuantity());
                        }
                        const std::string accessBlockReason = localReputationAccessBlockReason(player, shop.getType(), item);

                        if (!accessBlockReason.empty())
                        {
                            showShopResult(
                                "ACCÈS LOCAL REFUSÉ",
                                "shop.buy.local_reputation_blocked",
                                {
                                    "Article : " + item.getName(),
                                    "Raison : " + accessBlockReason + ".",
                                    localReputationLineForPlayer(player),
                                    "Améliore cette réputation avec des services PNJ propres, des preuves de ville, des bons d'auberge ou des tickets de transport."
                                }
                            );
                        }
                        else if (maxQuantity <= 0)
                        {
                            showShopResult(
                                "ACHAT IMPOSSIBLE",
                                "shop.buy.blocked",
                                {
                                    "Article : " + item.getName(),
                                    "Argent disponible : " + player.getInventory().getWalletLine(),
                                    "Statut : achat refusé pour le moment.",
                                    "Raison possible : argent insuffisant, stock épuisé ou article indisponible."
                                }
                            );
                        }
                        else
                        {
                            int quantity = 1;

                            if (maxQuantity > 1)
                            {
                                quantity = MessageScreen::askQuantity(
                                    "QUANTITÉ À ACHETER",
                                    "shop.buy.quantity",
                                    {
                                        "Article : " + item.getName(),
                                        "Maximum achetable : x" + std::to_string(maxQuantity),
                                        "Prix unitaire : " + Money::formatEconomyUnits(finalPrice)
                                    },
                                    1,
                                    maxQuantity,
                                    "Veuillez choisir une quantité valide."
                                );
                            }

                            const long long copperBeforePurchase = player.getInventory().getTotalCopper();
                            const int stockBeforePurchase = item.getStock();
                            const int expectedTotalPrice = finalPrice * quantity;

                            const bool confirmPurchase = askShopConfirmation(
                                "CONFIRMER L'ACHAT",
                                "shop.buy.confirm",
                                {
                                    "Article : " + item.getName(),
                                    "Quantité : x" + std::to_string(quantity),
                                    "Prix unitaire : " + Money::formatEconomyUnits(finalPrice),
                                    "Total prévu : " + Money::formatEconomyUnits(expectedTotalPrice),
                                    "Argent disponible : " + Money::formatCurrencyOverviewFromCopper(copperBeforePurchase),
                                    "Argent après achat prévu : " + Money::formatCurrencyOverviewFromCopper(std::max(0LL, copperBeforePurchase - Money::copperFromEconomyUnits(expectedTotalPrice))),
                                    stockBeforePurchase >= 0
                                        ? "Stock avant achat : " + std::to_string(stockBeforePurchase)
                                        : "Stock avant achat : non limité",
                                    stockBeforePurchase >= 0
                                        ? "Stock après achat prévu : " + std::to_string(std::max(0, stockBeforePurchase - quantity))
                                        : "Stock après achat prévu : non limité"
                                },
                                "Confirmer l'achat",
                                "Annuler l'achat",
                                "shop.buy"
                            );

                            if (!confirmPurchase)
                            {
                                showShopResult(
                                    "ACHAT ANNULÉ",
                                    "shop.buy.cancelled",
                                    {
                                        "Article : " + item.getName(),
                                        "Quantité demandée : x" + std::to_string(quantity),
                                        "Aucune pièce n'a été dépensée.",
                                        "Le stock du marchand n'a pas changé."
                                    }
                                );
                            }
                            else
                            {
                                ShopTransactionSystem::clearLastTransactionNotes();
                                int boughtCount = 0;
                                for (int i = 0; i < quantity; ++i)
                                {
                                    if (ShopTransactionSystem::buyItem(player, item, finalPrice))
                                    {
                                        boughtCount++;
                                        if (discountedPromotionPurchase && activePromotion.clearance)
                                        {
                                            player.recordShopPromotionPurchase(activePromotion.purchaseKey, 1);
                                        }
                                    }
                                    else
                                    {
                                        break;
                                    }
                                }

                                showShopTransactionResult(
                                    boughtCount > 0 ? "ACHAT TERMINÉ" : "ACHAT REFUSÉ",
                                    boughtCount > 0 ? "shop.buy.result.success" : "shop.buy.result.failed",
                                    boughtCount > 0
                                        ? std::vector<std::string>{
                                            "Article : " + item.getName(),
                                            "Quantité obtenue : x" + std::to_string(boughtCount) + " / x" + std::to_string(quantity),
                                            "Argent dépensé : " + Money::formatEconomyUnits(finalPrice * boughtCount),
                                            "Argent avant : " + Money::formatCurrencyOverviewFromCopper(copperBeforePurchase),
                                            "Argent actuel : " + player.getInventory().getWalletLine(),
                                            item.getStock() >= 0
                                                ? "Stock restant : " + std::to_string(item.getStock())
                                                : "Stock restant : non limité",
                                            discountedPromotionPurchase
                                                ? (activePromotion.clearance
                                                    ? "Déstockage utilisé : " + std::to_string(boughtCount) + " unité(s) remisée(s) sur ce lot."
                                                    : "Offre du comptoir appliquée pendant cette transaction.")
                                                : "Tarif normal appliqué."
                                        }
                                        : std::vector<std::string>{
                                            "Article : " + item.getName(),
                                            "Quantité demandée : x" + std::to_string(quantity),
                                            "Aucun exemplaire n'a été ajouté.",
                                            "Raison possible : stock, argent ou compatibilité d'inventaire."
                                        }
                                );
                            }
                        }

                        itemMenuOpen = false;
                    }
                    else if (actionChoice == 3)
                    {
                        int maxBarterQuantity = getMaxBarterQuantity(item, player);

                        if (maxBarterQuantity <= 0)
                        {
                            showShopResult(
                                "TROC IMPOSSIBLE",
                                "shop.barter.blocked",
                                {
                                    "Article : " + item.getName(),
                                    "Demande : " + formatBarterRequirements(item),
                                    "Statut : composants insuffisants.",
                                    "Le contact garde l'article sous le comptoir."
                                }
                            );
                        }
                        else
                        {
                            int quantity = 1;

                            if (maxBarterQuantity > 1)
                            {
                                quantity = MessageScreen::askQuantity(
                                    "QUANTITÉ À TROQUER",
                                    "shop.barter.quantity",
                                    {
                                        "Article : " + item.getName(),
                                        "Maximum échangeable : x" + std::to_string(maxBarterQuantity),
                                        "Demande par unité : " + formatBarterRequirements(item)
                                    },
                                    1,
                                    maxBarterQuantity,
                                    "Veuillez choisir une quantité valide."
                                );
                            }

                            const std::string barterRequirements = formatBarterRequirements(item);
                            const std::string totalBarterRequirements = formatBarterRequirements(item, quantity);
                            const int stockBeforeBarter = item.getStock();
                            const bool confirmBarter = askShopConfirmation(
                                "CONFIRMER LE TROC",
                                "shop.barter.confirm",
                                {
                                    "Article : " + item.getName(),
                                    "Quantité : x" + std::to_string(quantity),
                                    quantity > 1
                                        ? "Demande par unité : " + barterRequirements
                                        : "Demande : " + barterRequirements,
                                    quantity > 1
                                        ? "Demande totale : " + totalBarterRequirements
                                        : "Demande totale : " + barterRequirements,
                                    "Maximum échangeable maintenant : x" + std::to_string(maxBarterQuantity),
                                    stockBeforeBarter >= 0
                                        ? "Stock avant échange : " + std::to_string(stockBeforeBarter)
                                        : "Stock avant échange : non limité",
                                    stockBeforeBarter >= 0
                                        ? "Stock après échange prévu : " + std::to_string(std::max(0, stockBeforeBarter - quantity))
                                        : "Stock après échange prévu : non limité",
                                    "Le marché noir ne promet jamais que l'offre reviendra."
                                },
                                "Confirmer le troc",
                                "Annuler le troc",
                                "shop.barter"
                            );

                            if (!confirmBarter)
                            {
                                showShopResult(
                                    "TROC ANNULÉ",
                                    "shop.barter.cancelled",
                                    {
                                        "Article : " + item.getName(),
                                        "Aucun composant n'a été retiré.",
                                        "Le contact fait semblant de n'avoir jamais proposé l'échange."
                                    }
                                );
                            }
                            else
                            {
                                ShopTransactionSystem::clearLastTransactionNotes();
                                int tradedCount = 0;

                                for (int i = 0; i < quantity; ++i)
                                {
                                    if (getMaxBarterQuantity(item, player) <= 0)
                                    {
                                        break;
                                    }

                                    if (!consumeBarterRequirements(player, item, 1))
                                    {
                                        break;
                                    }

                                    if (!ShopTransactionSystem::buyItem(player, item, 0))
                                    {
                                        refundBarterRequirements(player, item, 1);
                                        break;
                                    }

                                    tradedCount++;
                                }

                                showShopTransactionResult(
                                    tradedCount > 0 ? "TROC TERMINÉ" : "TROC REFUSÉ",
                                    tradedCount > 0 ? "shop.barter.result.success" : "shop.barter.result.failed",
                                    tradedCount > 0
                                        ? std::vector<std::string>{
                                            "Article obtenu : " + item.getName(),
                                            "Quantité obtenue : x" + std::to_string(tradedCount) + " / x" + std::to_string(quantity),
                                            quantity > 1
                                                ? "Coût par unité : " + barterRequirements
                                                : "Coût : " + barterRequirements,
                                            "Coût total consommé : " + formatBarterRequirements(item, tradedCount),
                                            item.getStock() >= 0
                                                ? "Stock restant : " + std::to_string(item.getStock())
                                                : "Stock restant : non limité",
                                            "Le contact range les composants sans demander ton nom."
                                        }
                                        : std::vector<std::string>{
                                            "Article demandé : " + item.getName(),
                                            "Demande : " + barterRequirements,
                                            "Aucun exemplaire n'a été obtenu.",
                                            "Raison possible : composant manquant, stock ou refus d'inventaire."
                                        }
                                );
                            }
                        }

                        itemMenuOpen = false;
                    }
                    else if (actionChoice == 4)
                    {
                        const int finalPrice = applyShopBuyPriceForPlayer(shop, item, player);
                        const int resTotal = ShopReservationSystem::computeReservedTotalPrice(finalPrice);
                        const int resDeposit = ShopReservationSystem::computeDepositAmount(resTotal);
                        const int resBalance = std::max(0, resTotal - resDeposit);
                        const bool confirmRes = askShopConfirmation(
                            "CONFIRMER LA RÉSERVATION",
                            "shop.reserve.confirm",
                            {
                                "Article : " + item.getName(),
                                "Prix réservé (+10 % de garde) : " + Money::formatEconomyUnits(resTotal),
                                "Acompte immédiat (30 %) : " + Money::formatEconomyUnits(resDeposit),
                                "Solde à régler au retrait : " + Money::formatEconomyUnits(resBalance),
                                "Durée de garde : 7 jours (+4 jours de tolérance avant revente à un autre client ; seuls 25 % de l'acompte sont rendus en main propre ensuite, ou via la Guilde 7 jours plus tard)."
                            },
                            "Verser l'acompte et réserver",
                            "Annuler",
                            "shop.reserve"
                        );
                        if (confirmRes)
                        {
                            std::vector<std::string> resLines;
                            std::string resReason;
                            const bool ok = ShopReservationSystem::reserveItem(player, shop.getType(), item, finalPrice, resLines, resReason);
                            if (ok && item.getStock() > 0)
                            {
                                item.consumeOneStock();
                            }
                            if (!ok) resLines.push_back(resReason);
                            showShopResult(ok ? "ARTICLE RÉSERVÉ" : "RÉSERVATION REFUSÉE", ok ? "shop.reserve.done" : "shop.reserve.failed", resLines);
                            if (ok) itemMenuOpen = false;
                        }
                    }
                    else
                    {
                        Console::clear();
                        TerminalInterface::renderMenuScreen(buildShopItemScreen(shop, item, player, false));
                        Console::waitForEnter();
                    }
                }
            }
        }
    }
}


void ShopMenu::openShopOfType(Player& player, ShopType type)
{
    ShopInventory shop = ShopCatalog::createPreviewShop(type);
    std::vector<ShopInventory> shops;
    shops.push_back(shop);
    applyChapterThreeShopConsequences(player, shops);
    applyLocalStockDynamics(player, shops);
    if (shops.empty())
    {
        MessageScreen::show(
            "BOUTIQUE INDISPONIBLE",
            "shop.direct.unavailable",
            {
                "Ce comptoir n'a pas pu être préparé pour le moment.",
                "Retourne par la liste des boutiques si tu veux vérifier les autres services."
            }
        );
        return;
    }

    const int buysBefore = player.getCanonicalJournalCategoryTotal("achats_boutique");
    openSingleShop(player, shops.front());
    const int buysAfter = player.getCanonicalJournalCategoryTotal("achats_boutique");
    if (buysAfter == buysBefore)
    {
        player.recordCanonicalEvent("boutiques_visitees_sans_achat", "streak", "Boutique visitée sans achat", 1);
    }
    else
    {
        const int cur = player.getCanonicalJournalRecordCount("boutiques_visitees_sans_achat", "streak");
        if (cur > 0)
        {
            player.recordCanonicalEvent("boutiques_visitees_sans_achat", "streak", "Série lèche-vitrine réinitialisée", -cur);
        }
    }
}

void ShopMenu::openSellOnly(Player& player, ShopType type, const std::string& deskName)
{
    ShopInventory desk(type, deskName.empty() ? std::string(shopTypeToText(type)) : deskName);
    openSellMenu(player, desk);
}

void ShopMenu::displayPreview()
{
    std::vector<ShopInventory> shops = ShopCatalog::createAllPreviewShops();
    TerminalInterface::renderMenuScreen(buildShopListScreen(shops, nullptr));
}

void ShopMenu::open(Player& player)
{
    std::vector<ShopInventory> shops = ShopCatalog::createAllPreviewShops();
    applyChapterThreeShopConsequences(player, shops);

    if (player.hasStoryModeStarted() && !player.hasStorySkip())
    {
        shops.erase(
            std::remove_if(shops.begin(), shops.end(), [&](const ShopInventory& shop)
            {
                return !isShopUnlockedForStory(player, shop.getType());
            }),
            shops.end()
        );
    }

    appendTemporaryRecommendedShops(player, shops);
    applyLocalStockDynamics(player, shops);

    if (ShopRotationSystem::shouldRefreshShops())
    {
        MessageScreen::show(
            "ROTATION DES BOUTIQUES",
            "shop.rotation.refreshed",
            {
                "Les marchands changent leurs étals après ton dernier combat.",
                "De nouveaux articles peuvent apparaître, disparaître ou revenir plus cher.",
                "Les rachats des ventes précédentes disparaissent avec cette nouvelle rotation."
            }
        );
        ShopRotationSystem::markShopsRefreshed();
    }

    while (true)
    {
        const BlacksmithServiceProfile bsProfile = CityArtisanServiceSystem::blacksmithProfileForPlayer(player);
        const AlchemistServiceProfile alchProfile = CityArtisanServiceSystem::alchemistProfileForPlayer(player);
        const EnchanterServiceProfile enchProfile = CityArtisanServiceSystem::enchanterProfileForPlayer(player);
        const TransportServiceProfile transProfile = CityArtisanServiceSystem::transportProfileForPlayer(player);

        MenuScreen screen("BOUTIQUES ET COMPTOIRS", "shop.unified.menu");
        screen.addLine("Accès unique : plus de doublon entre comptoirs regroupés et liste complète.");
        screen.addLine(
            "Qualité locale constatée ici : Forge " + bsProfile.tierLabel + " (" + std::to_string(bsProfile.qualityScore) + "/100)"
            + " | Alchimie " + alchProfile.tierLabel + " (" + std::to_string(alchProfile.qualityScore) + "/100)"
            + " | Enchanteur " + enchProfile.tierLabel + " (" + std::to_string(enchProfile.qualityScore) + "/100)"
            + " | Relais " + transProfile.tierLabel + " (" + std::to_string(transProfile.qualityScore) + "/100)."
        );
        if (OathSystem::hasLocalPublicOathBreak(player))
        {
            screen.addLine("Ambiance au comptoir : ton aveu public de rupture au registre paroissial circule en ville ; les marchands restent plus froids.");
        }
        screen.addBackOption("Retour", "shop.unified.back");
        screen.addOption(1, "Liste complète", "Toutes les boutiques disponibles, avec horaires, stocks et services.", true, "shop.unified.full_list");
        screen.addOption(2, "Potions / consommables", "Soins fixes, soins en %, rage, garde, antidotes, fioles et rations.", true, "shop.unified.consumable");
        screen.addOption(3, "Armes", "Armes simples, armes de progression et comparaisons.", true, "shop.unified.weapon");
        screen.addOption(4, "Armures", "Protections, survie et pièces défensives.", true, "shop.unified.armor");
        screen.addOption(5, "Forge / réparations [" + bsProfile.tierLabel + "]", "Réparations (max " + std::to_string(bsProfile.repairCapPercent) + "%), kits, matériaux d'atelier et services de forgeron.", true, "shop.unified.blacksmith");
        screen.addOption(6, "Matériaux / composants", "Matériaux de base, composants rares et ressources de terrain.", true, "shop.unified.materials");
        screen.addOption(7, "Plantes / alchimie [" + alchProfile.tierLabel + "]", "Plantes, recettes, formules locales et potions avancées.", true, "shop.unified.alchemy");
        screen.addOption(8, "Bibliothèque / infos", "Livres, renseignements, dossiers et savoirs achetables.", true, "shop.unified.library");
        screen.addOption(9, "Transport / voyage [" + transProfile.tierLabel + "]", "Rations de route, trajets et services de déplacement.", true, "shop.unified.transport");
        screen.addOption(10, "Auberge", "Repos, chambres, repas et services d'auberge.", true, "shop.unified.lodging");
        screen.addOption(11, "Marché noir", "Comptoir risqué, troc et marchandises moins officielles.", true, "shop.unified.black_market");
        screen.addOption(12, "Église / soins", "Soins, bénédictions, malédictions et services religieux.", true, "shop.unified.church");
        screen.addOption(13, "Services de ville", "Papiers, services municipaux, petites démarches et demandes locales.", true, "shop.unified.city_service");
        screen.addOption(14, "Enchantements [" + enchProfile.tierLabel + "]", "Améliorations magiques, effets spéciaux et services d'enchanteur.", true, "shop.unified.enchanter");
        screen.addOption(15, "Matériaux de monstres", "Pièces de monstres, revente spécialisée et composants de chasse.", true, "shop.unified.monster_materials");

        const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis une catégorie de boutique.");
        Console::clear();

        if (choice == 0) return;

        if (choice == 1)
        {
            bool stayInList = true;
            while (stayInList)
            {
                Console::clear();
                const int listChoice = TerminalInterface::askMenuChoiceFromOptions(
                    buildShopListScreen(shops, &player),
                    "Veuillez choisir une boutique affichée, ou 0 pour revenir aux catégories."
                );

                if (listChoice == 0)
                {
                    stayInList = false;
                    continue;
                }

                openSingleShop(player, shops[listChoice - 1]);
            }
        }
        else if (choice == 2) ShopMenu::openShopOfType(player, ShopType::Consumable);
        else if (choice == 3) ShopMenu::openShopOfType(player, ShopType::Weapon);
        else if (choice == 4) ShopMenu::openShopOfType(player, ShopType::Armor);
        else if (choice == 5) ShopMenu::openShopOfType(player, ShopType::Blacksmith);
        else if (choice == 6) ShopMenu::openShopOfType(player, ShopType::Material);
        else if (choice == 7) ShopMenu::openShopOfType(player, ShopType::Alchemist);
        else if (choice == 8) ShopMenu::openShopOfType(player, ShopType::Library);
        else if (choice == 9) ShopMenu::openShopOfType(player, ShopType::Transport);
        else if (choice == 10) ShopMenu::openShopOfType(player, ShopType::Lodging);
        else if (choice == 11) ShopMenu::openShopOfType(player, ShopType::BlackMarket);
        else if (choice == 12) ShopMenu::openShopOfType(player, ShopType::Church);
        else if (choice == 13) ShopMenu::openShopOfType(player, ShopType::CityService);
        else if (choice == 14) ShopMenu::openShopOfType(player, ShopType::Enchanter);
        else if (choice == 15) ShopMenu::openShopOfType(player, ShopType::MonsterMaterial);
    }
}
