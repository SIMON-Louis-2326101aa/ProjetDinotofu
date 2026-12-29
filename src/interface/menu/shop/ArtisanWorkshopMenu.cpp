// EN: Interactive city blacksmith and alchemist workshops driven by CityArtisanServiceSystem local quality scores.
// FR: Ateliers interactifs de forgeron et d'alchimiste pilotés par les scores de qualité locale de CityArtisanServiceSystem.

#include "interface/menu/shop/ArtisanWorkshopMenu.hpp"
#include "interface/menu/shop/ShopServiceSupport.hpp"

#include "character/RaceCatalog.hpp"
#include "core/Console.hpp"
#include "economy/Money.hpp"
#include "entity/Player.hpp"
#include "interface/TerminalInterface.hpp"
#include "interface/menu/inventory/InventoryProtection.hpp"
#include "interface/model/MenuScreen.hpp"
#include "item/armor/Armor.hpp"
#include "item/consumable/Consumable.hpp"
#include "item/consumable/ConsumableType.hpp"
#include "item/weapon/Weapon.hpp"
#include "progression/OathSystem.hpp"
#include "world/City.hpp"
#include "world/CityArtisanServiceSystem.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
    using ShopServiceSupport::askShopConfirmation;
    using ShopServiceSupport::showLocalServiceResult;
    using ShopServiceSupport::showShopResult;

    std::string currentCityDisplayName(const Player& player)
    {
        const City* city = City::findById(player.getCurrentCityId());
        return city == nullptr ? "Ville locale" : city->getName();
    }

    int targetDurabilityForCap(int maxDurability, int capPercent)
    {
        if (maxDurability <= 0) return 0;
        const int scaled = std::max(1, maxDurability * std::clamp(capPercent, 50, 100) / 100);
        return std::min(maxDurability, scaled);
    }

    void repairWeaponAtBlacksmith(Player& player, const BlacksmithServiceProfile& profile)
    {
        const std::vector<Weapon>& weapons = player.getInventory().getWeapons();
        const bool isAutomaton = player.getRace() == CharacterRace::ForgeAutomaton;
        MenuScreen screen("RÉPARER UNE ARME À LA FORGE", "shop.blacksmith.repair_weapon");
        screen.addLine(profile.summaryLine);
        screen.addLine("Argent : " + player.getInventory().getWalletLine());
        screen.addOption(0, "Retour", "Revenir à l'atelier du forgeron.", true, "shop.blacksmith.repair_weapon.back");

        int repairableCount = 0;
        for (std::size_t i = 0; i < weapons.size(); ++i)
        {
            const Weapon& weapon = weapons[i];
            const int targetDur = targetDurabilityForCap(weapon.getMaxDurability(), profile.repairCapPercent);
            const bool repairable = !weapon.isIndestructible() && weapon.getMaxDurability() > 0 && weapon.getDurability() < targetDur;
            const int missing = repairable ? (targetDur - weapon.getDurability()) : 0;
            const int basePrice = repairable
                ? CityArtisanServiceSystem::computeBlacksmithRepairPrice(
                    profile, missing, weapon.getMaxDurability(), weapon.getValue(), false, isAutomaton)
                : 0;
            const int forgeOathDiscount = repairable
                ? OathSystem::boundForgeRepairDiscountPercent(player, weapon.getType(), weapon.getName())
                : 0;
            const int price = repairable
                ? std::max(1, basePrice * (100 - forgeOathDiscount) / 100)
                : 0;
            if (repairable) ++repairableCount;

            std::string label = weapon.getName() + " ("
                + (weapon.isIndestructible()
                    ? "indestructible"
                    : std::to_string(weapon.getDurability()) + "/" + std::to_string(weapon.getMaxDurability()))
                + ")";
            if (repairable)
            {
                label += " — " + Money::formatEconomyUnits(price);
            }
            std::string hint = repairable
                ? ("Restauration jusqu'à " + std::to_string(targetDur) + "/" + std::to_string(weapon.getMaxDurability()) + ".")
                : (weapon.isIndestructible()
                    ? "Aucune réparation nécessaire."
                    : "Déjà au plafond permis par cette forge (" + std::to_string(profile.repairCapPercent) + "%).");
            screen.addOption(
                static_cast<int>(i + 1),
                label,
                hint,
                repairable,
                "shop.blacksmith.repair_weapon." + std::to_string(i)
            );
        }

        if (repairableCount == 0)
        {
            showShopResult("AUCUNE ARME À RÉPARER", "shop.blacksmith.repair_weapon.none", {
                "Aucune de tes armes n'a besoin d'une réparation dans le plafond actuel de cette forge (" + std::to_string(profile.repairCapPercent) + "%).",
                profile.summaryLine
            });
            return;
        }

        Console::clear();
        const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis une arme à réparer.");
        if (choice <= 0 || choice > static_cast<int>(weapons.size())) return;

        Weapon* weapon = player.getInventory().getMutableWeapon(choice - 1);
        if (weapon == nullptr || weapon->isIndestructible()) return;
        const int targetDur = targetDurabilityForCap(weapon->getMaxDurability(), profile.repairCapPercent);
        const int missing = targetDur - weapon->getDurability();
        if (missing <= 0) return;

        const int basePrice = CityArtisanServiceSystem::computeBlacksmithRepairPrice(
            profile, missing, weapon->getMaxDurability(), weapon->getValue(), false, isAutomaton);
        const int forgeOathDiscount = OathSystem::boundForgeRepairDiscountPercent(player, weapon->getType(), weapon->getName());
        const int price = std::max(1, basePrice * (100 - forgeOathDiscount) / 100);

        std::vector<std::string> confirmLines = {
            "Arme : " + weapon->getName(),
            "Durabilité : " + std::to_string(weapon->getDurability()) + "/" + std::to_string(weapon->getMaxDurability())
                + " -> " + std::to_string(targetDur) + "/" + std::to_string(weapon->getMaxDurability()),
            "Coût de forge : " + Money::formatEconomyUnits(price),
            profile.summaryLine
        };
        if (forgeOathDiscount > 0)
        {
            confirmLines.push_back("Serment de la Forge liée : remise d'entretien cohérent (-" + std::to_string(forgeOathDiscount) + "%) appliquée.");
        }

        if (!askShopConfirmation(
                "CONFIRMER LA RÉPARATION",
                "shop.blacksmith.repair_weapon.confirm",
                confirmLines,
                "Faire réparer",
                "Annuler",
                "shop.blacksmith.repair_weapon"))
        {
            return;
        }

        if (!player.getInventory().spendEconomyUnits(price))
        {
            showShopResult("PAIEMENT REFUSÉ", "shop.blacksmith.repair_weapon.poor", {
                "Il faut " + Money::formatEconomyUnits(price) + " pour cette réparation.",
                "Argent disponible : " + player.getInventory().getWalletLine()
            });
            return;
        }

        const bool bareThreadRepair = weapon->getDurability() > 0
            && weapon->getMaxDurability() > 0
            && weapon->getDurability() * 10 <= weapon->getMaxDurability();
        weapon->repair(missing);
        if (bareThreadRepair)
        {
            player.grantTitle("Ça tenait avec du fil");
        }
        if (profile.repairCapPercent >= 95)
        {
            player.grantTitle("Mieux vaut payer le vrai pro");
        }
        player.recordCanonicalEvent("reparations_forge_locale", player.getCurrentCityId(), "Réparation d'arme à " + currentCityDisplayName(player), 1);
        std::vector<std::string> doneLines = {
            "Le forgeron de " + currentCityDisplayName(player) + " remet " + weapon->getName() + " en état.",
            "Nouvelle durabilité : " + std::to_string(weapon->getDurability()) + "/" + std::to_string(weapon->getMaxDurability()) + ".",
            "Coût payé : " + Money::formatEconomyUnits(price) + "."
        };
        if (forgeOathDiscount > 0)
        {
            const std::string subjectId = weapon->getPersistentId().empty()
                ? "arme_entretenue:" + weapon->getName()
                : weapon->getPersistentId();
            player.recordCanonicalEvent("objets_avec_memoire", subjectId, weapon->getName() + " entretenue sous le Serment de la Forge liée", 1);
            doneLines.push_back("Serment de la Forge liée : cet entretien soigné est inscrit dans la mémoire de l'arme.");
        }
        showLocalServiceResult(
            "ARME RÉPARÉE",
            "shop.blacksmith.repair_weapon.done",
            player,
            doneLines,
            1
        );
    }

    void repairArmorAtBlacksmith(Player& player, const BlacksmithServiceProfile& profile)
    {
        const std::vector<Armor>& armors = player.getInventory().getArmors();
        const bool isAutomaton = player.getRace() == CharacterRace::ForgeAutomaton;
        MenuScreen screen("RÉPARER UNE ARMURE À LA FORGE", "shop.blacksmith.repair_armor");
        screen.addLine(profile.summaryLine);
        screen.addLine("Argent : " + player.getInventory().getWalletLine());
        screen.addOption(0, "Retour", "Revenir à l'atelier du forgeron.", true, "shop.blacksmith.repair_armor.back");

        int repairableCount = 0;
        for (std::size_t i = 0; i < armors.size(); ++i)
        {
            const Armor& armor = armors[i];
            const int targetDur = targetDurabilityForCap(armor.getMaxDurability(), profile.repairCapPercent);
            const bool repairable = !armor.isIndestructible() && armor.getMaxDurability() > 0 && armor.getDurability() < targetDur;
            const int missing = repairable ? (targetDur - armor.getDurability()) : 0;
            const int price = repairable
                ? CityArtisanServiceSystem::computeBlacksmithRepairPrice(
                    profile, missing, armor.getMaxDurability(), armor.getValue(), true, isAutomaton)
                : 0;
            if (repairable) ++repairableCount;

            std::string label = armor.getName() + " ("
                + (armor.isIndestructible()
                    ? "indestructible"
                    : std::to_string(armor.getDurability()) + "/" + std::to_string(armor.getMaxDurability()))
                + ")";
            if (repairable)
            {
                label += " — " + Money::formatEconomyUnits(price);
            }
            std::string hint = repairable
                ? ("Restauration jusqu'à " + std::to_string(targetDur) + "/" + std::to_string(armor.getMaxDurability()) + ".")
                : (armor.isIndestructible()
                    ? "Aucune réparation nécessaire."
                    : "Déjà au plafond permis par cette forge (" + std::to_string(profile.repairCapPercent) + "%).");
            screen.addOption(
                static_cast<int>(i + 1),
                label,
                hint,
                repairable,
                "shop.blacksmith.repair_armor." + std::to_string(i)
            );
        }

        if (repairableCount == 0)
        {
            showShopResult("AUCUNE ARMURE À RÉPARER", "shop.blacksmith.repair_armor.none", {
                "Aucune de tes armures n'a besoin d'une réparation dans le plafond actuel de cette forge (" + std::to_string(profile.repairCapPercent) + "%).",
                profile.summaryLine
            });
            return;
        }

        Console::clear();
        const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis une armure à réparer.");
        if (choice <= 0 || choice > static_cast<int>(armors.size())) return;

        Armor* armor = player.getInventory().getMutableArmor(choice - 1);
        if (armor == nullptr || armor->isIndestructible()) return;
        const int targetDur = targetDurabilityForCap(armor->getMaxDurability(), profile.repairCapPercent);
        const int missing = targetDur - armor->getDurability();
        if (missing <= 0) return;

        const int price = CityArtisanServiceSystem::computeBlacksmithRepairPrice(
            profile, missing, armor->getMaxDurability(), armor->getValue(), true, isAutomaton);

        if (!askShopConfirmation(
                "CONFIRMER LA RÉPARATION",
                "shop.blacksmith.repair_armor.confirm",
                {
                    "Armure : " + armor->getName(),
                    "Durabilité : " + std::to_string(armor->getDurability()) + "/" + std::to_string(armor->getMaxDurability())
                        + " -> " + std::to_string(targetDur) + "/" + std::to_string(armor->getMaxDurability()),
                    "Coût de forge : " + Money::formatEconomyUnits(price),
                    profile.summaryLine
                },
                "Faire réparer",
                "Annuler",
                "shop.blacksmith.repair_armor"))
        {
            return;
        }

        if (!player.getInventory().spendEconomyUnits(price))
        {
            showShopResult("PAIEMENT REFUSÉ", "shop.blacksmith.repair_armor.poor", {
                "Il faut " + Money::formatEconomyUnits(price) + " pour cette réparation.",
                "Argent disponible : " + player.getInventory().getWalletLine()
            });
            return;
        }

        const bool bareThreadRepair = armor->getDurability() > 0
            && armor->getMaxDurability() > 0
            && armor->getDurability() * 10 <= armor->getMaxDurability();
        armor->repair(missing);
        if (bareThreadRepair)
        {
            player.grantTitle("Ça tenait avec du fil");
        }
        if (profile.repairCapPercent >= 95)
        {
            player.grantTitle("Mieux vaut payer le vrai pro");
        }
        player.recordCanonicalEvent("reparations_forge_locale", player.getCurrentCityId(), "Réparation d'armure à " + currentCityDisplayName(player), 1);
        showLocalServiceResult(
            "ARMURE RÉPARÉE",
            "shop.blacksmith.repair_armor.done",
            player,
            {
                "Le forgeron de " + currentCityDisplayName(player) + " consolide " + armor->getName() + ".",
                "Nouvelle durabilité : " + std::to_string(armor->getDurability()) + "/" + std::to_string(armor->getMaxDurability()) + ".",
                "Coût payé : " + Money::formatEconomyUnits(price) + "."
            },
            1
        );
    }

    void repairAllDamagedGearAtBlacksmith(Player& player, const BlacksmithServiceProfile& profile)
    {
        const bool isAutomaton = player.getRace() == CharacterRace::ForgeAutomaton;
        int totalCost = 0;
        int itemsToRepair = 0;

        for (const Weapon& weapon : player.getInventory().getWeapons())
        {
            if (weapon.isIndestructible() || weapon.getMaxDurability() <= 0) continue;
            const int targetDur = targetDurabilityForCap(weapon.getMaxDurability(), profile.repairCapPercent);
            if (weapon.getDurability() < targetDur)
            {
                totalCost += CityArtisanServiceSystem::computeBlacksmithRepairPrice(
                    profile, targetDur - weapon.getDurability(), weapon.getMaxDurability(), weapon.getValue(), false, isAutomaton);
                ++itemsToRepair;
            }
        }
        for (const Armor& armor : player.getInventory().getArmors())
        {
            if (armor.isIndestructible() || armor.getMaxDurability() <= 0) continue;
            const int targetDur = targetDurabilityForCap(armor.getMaxDurability(), profile.repairCapPercent);
            if (armor.getDurability() < targetDur)
            {
                totalCost += CityArtisanServiceSystem::computeBlacksmithRepairPrice(
                    profile, targetDur - armor.getDurability(), armor.getMaxDurability(), armor.getValue(), true, isAutomaton);
                ++itemsToRepair;
            }
        }

        if (itemsToRepair == 0)
        {
            showShopResult("ÉQUIPEMENT EN ÉTAT", "shop.blacksmith.repair_all.none", {
                "Aucune pièce d'équipement n'a besoin d'une réparation dans le plafond actuel de cette forge (" + std::to_string(profile.repairCapPercent) + "%)."
            });
            return;
        }

        if (!askShopConfirmation(
                "RÉPARER TOUT L'ÉQUIPEMENT",
                "shop.blacksmith.repair_all.confirm",
                {
                    "Pièces concernées : " + std::to_string(itemsToRepair),
                    "Plafond de restauration local : " + std::to_string(profile.repairCapPercent) + "%",
                    "Coût total : " + Money::formatEconomyUnits(totalCost),
                    profile.summaryLine
                },
                "Tout réparer",
                "Annuler",
                "shop.blacksmith.repair_all"))
        {
            return;
        }

        if (!player.getInventory().spendEconomyUnits(totalCost))
        {
            showShopResult("PAIEMENT REFUSÉ", "shop.blacksmith.repair_all.poor", {
                "Il faut " + Money::formatEconomyUnits(totalCost) + " pour tout réparer.",
                "Argent disponible : " + player.getInventory().getWalletLine()
            });
            return;
        }

        for (int i = 0; i < player.getInventory().getWeaponCount(); ++i)
        {
            Weapon* weapon = player.getInventory().getMutableWeapon(i);
            if (weapon == nullptr || weapon->isIndestructible() || weapon->getMaxDurability() <= 0) continue;
            const int targetDur = targetDurabilityForCap(weapon->getMaxDurability(), profile.repairCapPercent);
            if (weapon->getDurability() < targetDur) weapon->repair(targetDur - weapon->getDurability());
        }
        for (int i = 0; i < player.getInventory().getArmorCount(); ++i)
        {
            Armor* armor = player.getInventory().getMutableArmor(i);
            if (armor == nullptr || armor->isIndestructible() || armor->getMaxDurability() <= 0) continue;
            const int targetDur = targetDurabilityForCap(armor->getMaxDurability(), profile.repairCapPercent);
            if (armor->getDurability() < targetDur) armor->repair(targetDur - armor->getDurability());
        }

        player.recordCanonicalEvent("reparations_forge_locale", player.getCurrentCityId(), "Réparation complète à " + currentCityDisplayName(player), itemsToRepair);
        showLocalServiceResult(
            "FORGE TERMINÉE",
            "shop.blacksmith.repair_all.done",
            player,
            {
                std::to_string(itemsToRepair) + " pièce(s) remise(s) en état à " + currentCityDisplayName(player) + ".",
                "Coût payé : " + Money::formatEconomyUnits(totalCost) + "."
            },
            1
        );
    }

    void performAutomatonChassisMaintenance(Player& player, const BlacksmithServiceProfile& profile)
    {
        const int basePrice = 48;
        int price = std::max(15, basePrice * (100 + profile.repairCostModifierPercent) / 100);
        if (profile.automatonDiscountPercent > 0)
        {
            price = std::max(12, price * (100 - profile.automatonDiscountPercent) / 100);
        }

        if (!askShopConfirmation(
                "ENTRETIEN DE CHÂSSIS AUTOMATE",
                "shop.blacksmith.automaton.confirm",
                {
                    "Le forgeron vérifie tes joints, rivets et plaques sans utiliser de potions biologiques.",
                    "Effet : restaure jusqu'à " + std::to_string(std::clamp(35 + profile.qualityScore / 3, 45, 70)) + "% de tes PV maximum.",
                    "Coût : " + Money::formatEconomyUnits(price)
                        + (profile.automatonDiscountPercent > 0 ? " (remise automate locale -" + std::to_string(profile.automatonDiscountPercent) + "%)" : "")
                },
                "Lancer l'entretien",
                "Annuler",
                "shop.blacksmith.automaton"))
        {
            return;
        }

        if (!player.getInventory().spendEconomyUnits(price))
        {
            showShopResult("ENTRETIEN REFUSÉ", "shop.blacksmith.automaton.poor", {
                "Il faut " + Money::formatEconomyUnits(price) + " pour la révision du châssis.",
                "Argent disponible : " + player.getInventory().getWalletLine()
            });
            return;
        }

        const int hpBefore = player.getHp();
        const int healPercent = std::clamp(35 + profile.qualityScore / 3, 45, 70);
        const int healAmount = std::max(6, player.getMaxHp() * healPercent / 100);
        player.heal(healAmount);
        player.recordCanonicalEvent("entretiens_automate_forge", player.getCurrentCityId(), "Entretien châssis automate à " + currentCityDisplayName(player), 1);

        showLocalServiceResult(
            "CHÂSSIS RÉVISÉ",
            "shop.blacksmith.automaton.done",
            player,
            {
                "Les articulations sont huilées, les plaques redressées et les soudures vérifiées.",
                "Intégrité : " + std::to_string(hpBefore) + "/" + std::to_string(player.getMaxHp())
                    + " -> " + std::to_string(player.getHp()) + "/" + std::to_string(player.getMaxHp()) + " PV.",
                "Coût payé : " + Money::formatEconomyUnits(price) + "."
            },
            1
        );
    }
}

void ArtisanWorkshopMenu::openBlacksmith(Player& player)
{
    bool stay = true;
    while (stay)
    {
        const BlacksmithServiceProfile profile = CityArtisanServiceSystem::blacksmithProfileForPlayer(player);
        const CityRegionalSpecialty specialty = CityArtisanServiceSystem::regionalSpecialtyFor(player.getCurrentCityId());
        const bool isAutomaton = player.getRace() == CharacterRace::ForgeAutomaton;

        MenuScreen screen("ATELIER DU FORGERON — " + currentCityDisplayName(player), "shop.blacksmith.workshop");
        screen.addLine(profile.summaryLine);
        screen.addLine("Spécialité régionale : " + specialty.goodsName + " — " + specialty.description);
        if (isAutomaton && profile.automatonDiscountPercent > 0)
        {
            screen.addLine("Savoir-faire automate : cette forge réduit tes coûts d'entretien de " + std::to_string(profile.automatonDiscountPercent) + "%.");
        }
        screen.addLine("Argent : " + player.getInventory().getWalletLine());
        screen.addOption(0, "Retour", "Revenir au comptoir du forgeron.", true, "shop.blacksmith.workshop.back");
        screen.addOption(1, "Réparer une arme", "Restaure jusqu'à " + std::to_string(profile.repairCapPercent) + "% selon la qualité locale.", player.getInventory().getWeaponCount() > 0, "shop.blacksmith.workshop.weapon");
        screen.addOption(2, "Réparer une armure", "Restaure jusqu'à " + std::to_string(profile.repairCapPercent) + "% selon la qualité locale.", player.getInventory().getArmorCount() > 0, "shop.blacksmith.workshop.armor");
        screen.addOption(3, "Tout réparer d'un coup", "Répare toutes les armes et armures sous le plafond local.", player.getInventory().getWeaponCount() > 0 || player.getInventory().getArmorCount() > 0, "shop.blacksmith.workshop.all");
        if (isAutomaton)
        {
            screen.addOption(4, "Entretien de châssis (Automate)", "Révision mécanique adaptée aux Automates de forge pour restaurer les PV.", player.getHp() < player.getMaxHp(), "shop.blacksmith.workshop.automaton");
        }

        Console::clear();
        const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis une action de forge.");
        if (choice == 0)
        {
            stay = false;
        }
        else if (choice == 1)
        {
            repairWeaponAtBlacksmith(player, profile);
        }
        else if (choice == 2)
        {
            repairArmorAtBlacksmith(player, profile);
        }
        else if (choice == 3)
        {
            repairAllDamagedGearAtBlacksmith(player, profile);
        }
        else if (choice == 4 && isAutomaton)
        {
            performAutomatonChassisMaintenance(player, profile);
        }
    }
}

void ArtisanWorkshopMenu::openAlchemist(Player& player)
{
    bool stay = true;
    while (stay)
    {
        const AlchemistServiceProfile profile = CityArtisanServiceSystem::alchemistProfileForPlayer(player);
        const bool hasLocalIngredient = player.getInventory().countMaterialById(profile.signatureIngredientId) > 0;
        const int signaturePower = CityArtisanServiceSystem::adjustedAlchemistPower(profile.signatureBasePower, profile);
        const int signaturePriceWithIng = CityArtisanServiceSystem::adjustedAlchemistPrice(profile.signatureBasePrice, profile, true);
        const int signaturePriceFull = CityArtisanServiceSystem::adjustedAlchemistPrice(profile.signatureBasePrice, profile, false);

        const int tonicPower = CityArtisanServiceSystem::adjustedAlchemistPower(26, profile);
        const int tonicPrice = CityArtisanServiceSystem::adjustedAlchemistPrice(48, profile, false);

        const int offensivePower = CityArtisanServiceSystem::adjustedAlchemistPower(18, profile);
        const int offensivePrice = CityArtisanServiceSystem::adjustedAlchemistPrice(56, profile, false);

        MenuScreen screen("COMPTOIR D'ALCHIMIE — " + currentCityDisplayName(player), "shop.alchemist.workshop");
        screen.addLine(profile.summaryLine);
        if (player.hasActiveCurse("oath_break_thermal_penance"))
        {
            screen.addLine("Remarque de l'alchimiste : « Tu portes la cendre froide d'une flamme rompue. Mes fioles apaisent le corps, mais seul un rite d'église ou le temps lèvera cette pénitence. »");
        }
        screen.addLine("Formule signature : " + profile.signatureName + " (soin " + std::to_string(signaturePower) + "% PV).");
        screen.addLine("Ingrédient local accepté : " + profile.signatureIngredientLabel + " (possédé : x"
            + std::to_string(player.getInventory().countMaterialById(profile.signatureIngredientId)) + ").");
        screen.addLine("Argent : " + player.getInventory().getWalletLine());
        screen.addOption(0, "Retour", "Revenir au comptoir de l'alchimiste.", true, "shop.alchemist.workshop.back");
        screen.addOption(
            1,
            "Préparer : " + profile.signatureName + " ("
                + Money::formatEconomyUnits(hasLocalIngredient ? signaturePriceWithIng : signaturePriceFull)
                + (hasLocalIngredient ? " + 1 " + profile.signatureIngredientLabel : " sans ingrédient") + ")",
            profile.signatureDescription,
            true,
            "shop.alchemist.workshop.signature"
        );
        screen.addOption(
            2,
            "Fiole de soin dosée (" + std::to_string(tonicPower) + "% PV) — " + Money::formatEconomyUnits(tonicPrice),
            "Préparation fraîche dont l'efficacité dépend de la qualité locale d'alchimie.",
            true,
            "shop.alchemist.workshop.heal"
        );
        screen.addOption(
            3,
            "Fiole corrosive dosée (" + std::to_string(offensivePower) + " dégâts) — " + Money::formatEconomyUnits(offensivePrice),
            "Mélange offensif calibré par l'atelier local.",
            true,
            "shop.alchemist.workshop.damage"
        );

        Console::clear();
        const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis une préparation alchimique.");
        if (choice == 0)
        {
            stay = false;
            continue;
        }

        if (choice == 1)
        {
            const bool useIngredient = hasLocalIngredient;
            const int price = useIngredient ? signaturePriceWithIng : signaturePriceFull;
            if (useIngredient && !InventoryProtection::confirmLockedMaterialUse(
                    player,
                    profile.signatureIngredientId,
                    profile.signatureIngredientLabel,
                    "confier cet ingrédient à l'alchimiste local",
                    "shop.alchemist.workshop.locked_ingredient"))
            {
                showShopResult("PRÉPARATION ANNULÉE", "shop.alchemist.workshop.locked_cancel", {"L'ingrédient verrouillé reste dans ton sac."});
                continue;
            }
            if (!player.getInventory().spendEconomyUnits(price))
            {
                showShopResult("PAIEMENT REFUSÉ", "shop.alchemist.workshop.poor", {
                    "Il faut " + Money::formatEconomyUnits(price) + " pour cette préparation.",
                    "Argent disponible : " + player.getInventory().getWalletLine()
                });
                continue;
            }
            if (useIngredient)
            {
                player.getInventory().removeMaterialQuantityById(profile.signatureIngredientId, 1);
            }
            player.getInventory().addConsumable(Consumable(
                profile.signatureName,
                profile.signatureDescription,
                std::max(25, price * 70 / 100),
                ConsumableType::Healing,
                signaturePower,
                true
            ));
            player.recordCanonicalEvent("preparations_alchimie_locale", player.getCurrentCityId(), profile.signatureName, 1);
            player.recordCanonicalEvent("specialites_locales_achetees", player.getCurrentCityId(), profile.signatureName, 1);
            showLocalServiceResult(
                "FORMULE PRÉPARÉE",
                "shop.alchemist.workshop.signature.done",
                player,
                {
                    "Tu reçois : " + profile.signatureName + " (soin " + std::to_string(signaturePower) + "% PV).",
                    "Coût payé : " + Money::formatEconomyUnits(price) + (useIngredient ? " + " + profile.signatureIngredientLabel + " x1." : ".")
                },
                1
            );
        }
        else if (choice == 2)
        {
            if (!player.getInventory().spendEconomyUnits(tonicPrice))
            {
                showShopResult("PAIEMENT REFUSÉ", "shop.alchemist.workshop.poor", {
                    "Il faut " + Money::formatEconomyUnits(tonicPrice) + ".",
                    "Argent disponible : " + player.getInventory().getWalletLine()
                });
                continue;
            }
            const std::string itemName = "Fiole de soin de " + currentCityDisplayName(player);
            player.getInventory().addConsumable(Consumable(
                itemName,
                "Fiole dosée sur place (qualité locale " + std::to_string(profile.qualityScore) + "/100).",
                std::max(18, tonicPrice * 65 / 100),
                ConsumableType::Healing,
                tonicPower,
                true
            ));
            player.recordCanonicalEvent("preparations_alchimie_locale", player.getCurrentCityId(), itemName, 1);
            showLocalServiceResult(
                "FIOLE PRÉPARÉE",
                "shop.alchemist.workshop.heal.done",
                player,
                {
                    "Tu reçois : " + itemName + " (soin " + std::to_string(tonicPower) + "% PV).",
                    "Coût payé : " + Money::formatEconomyUnits(tonicPrice) + "."
                },
                1
            );
        }
        else if (choice == 3)
        {
            if (!player.getInventory().spendEconomyUnits(offensivePrice))
            {
                showShopResult("PAIEMENT REFUSÉ", "shop.alchemist.workshop.poor", {
                    "Il faut " + Money::formatEconomyUnits(offensivePrice) + ".",
                    "Argent disponible : " + player.getInventory().getWalletLine()
                });
                continue;
            }
            const std::string itemName = "Fiole alchimique de " + currentCityDisplayName(player);
            player.getInventory().addConsumable(Consumable(
                itemName,
                "Mélange offensif calibré sur place (qualité locale " + std::to_string(profile.qualityScore) + "/100).",
                std::max(20, offensivePrice * 65 / 100),
                ConsumableType::Damage,
                offensivePower,
                false
            ));
            player.recordCanonicalEvent("preparations_alchimie_locale", player.getCurrentCityId(), itemName, 1);
            showLocalServiceResult(
                "FIOLE OFFENSIVE PRÉPARÉE",
                "shop.alchemist.workshop.damage.done",
                player,
                {
                    "Tu reçois : " + itemName + " (" + std::to_string(offensivePower) + " dégâts).",
                    "Coût payé : " + Money::formatEconomyUnits(offensivePrice) + "."
                },
                1
            );
        }
    }
}
