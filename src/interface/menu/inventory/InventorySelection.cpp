// EN: Inventory browsing and item interaction menus (weapons, armors, consumables, materials, inspection, and field repair).
// FR: Menus de parcours et d'interaction d'inventaire (armes, armures, consommables, matériaux, inspection et réparation de terrain).
// EN: Crafting workshop and recipe catalog live in InventoryCraftMenu.cpp.
// FR: L'atelier d'artisanat et le catalogue de recettes vivent dans InventoryCraftMenu.cpp.

#include "interface/menu/inventory/InventorySelection.hpp"
#include "interface/menu/inventory/InventoryCraftSupport.hpp"
#include "combat/threat/ThreatSystem.hpp"
#include "combat/system/CombatClassSystem.hpp"

#include "core/Console.hpp"
#include "economy/Money.hpp"

#include "interface/menu/inventory/InventoryDisplay.hpp"
#include "interface/menu/inventory/InventoryUtils.hpp"
#include "interface/menu/common/MenuFrame.hpp"
#include "interface/menu/common/MessageScreen.hpp"
#include "interface/menu/common/PagedMenu.hpp"
#include "interface/TerminalInterface.hpp"
#include "interface/model/MenuScreen.hpp"
#include "interface/menu/progression/BestiaryMenu.hpp"
#include "progression/bestiary/BestiaryRuntimeProgress.hpp"
#include "progression/material/MaterialExperimentLog.hpp"
#include "progression/material/MaterialKnowledgeProgress.hpp"
#include "progression/magic/MagicStudyRules.hpp"

#include "item/Inventory.hpp"
#include "item/weapon/Weapon.hpp"
#include "item/weapon/WeaponCatalog.hpp"
#include "item/armor/Armor.hpp"
#include "item/armor/ArmorCatalog.hpp"
#include "item/consumable/Consumable.hpp"
#include "item/consumable/ConsumableType.hpp"
#include "item/consumable/ConsumableCatalog.hpp"
#include "item/material/MaterialCatalog.hpp"

#include <algorithm>
#include <functional>
#include <cstddef>
#include <sstream>
#include <ostream>
#include <random>
#include <string>
#include <vector>



namespace InventoryCraftSupport
{
    void showInventoryNotice(const std::string& title, const std::string& screenId, const std::vector<std::string>& lines)
    {
        MessageScreen::show(title, screenId, lines);
    }


    bool confirmLockedInventoryAction(Player& player, const std::string& key, const std::string& itemName, const std::string& actionLabel)
    {
        if (!player.getInventory().isLockedItemKey(key)) return true;
        MenuScreen screen("OBJET VERROUILLÉ", "inventory.lock.confirm");
        screen.addLine("Objet : " + itemName);
        screen.addLine("Action demandée : " + actionLabel + ".");
        screen.addLine("Tu as volontairement verrouillé cet objet. Une confirmation supplémentaire est obligatoire.");
        screen.addOption(1, "Confirmer exceptionnellement", "Autoriser cette action sans retirer le verrou.", true, "inventory.lock.confirm_once");
        screen.addOption(2, "Annuler", "Conserver l'objet et son verrou.", true, "inventory.lock.cancel");
        const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis 1 ou 2.");
        Console::clear();
        return choice == 1;
    }

}

namespace
{
    using InventoryCraftSupport::confirmLockedInventoryAction;
    using InventoryCraftSupport::consumeRecipeIngredient;
    using InventoryCraftSupport::hasRecipeIngredients;
    using InventoryCraftSupport::isBlacksmith;
    using InventoryCraftSupport::rollPercent;
    using InventoryCraftSupport::showInventoryNotice;
    using InventoryCraftSupport::useMaterialIfPossible;


    std::string weaponClassCompatibilityTagForInventory(const Player& player, const Weapon& weapon)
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

    bool hasWeaponClassPenaltyForInventory(const Player& player, const Weapon& weapon)
    {
        return !CombatClassSystem::hasWeaponAffinity(player, weapon.getType(), weapon.getName())
            && (CombatClassSystem::getWeaponHandlingAccuracyAdjustment(player, weapon.getType(), weapon.getName()) < 0
                || CombatClassSystem::getWeaponHandlingDamagePercent(player, weapon.getType(), weapon.getName()) < 100);
    }


    std::string yesNoText(bool value, const std::string& yesText, const std::string& noText)
    {
        return value ? yesText : noText;
    }


    std::string inventoryPreferencePrefix(const Inventory& inventory, const std::string& key, bool tracked = false)
    {
        std::string prefix;
        if (inventory.isPinnedItemKey(key)) prefix += "[ÉPINGLÉ] ";
        if (inventory.isLockedItemKey(key)) prefix += "[VERROUILLÉ] ";
        if (tracked) prefix += "[SUIVI] ";
        return prefix;
    }



    class InventoryNoticeStream
    {
    public:
        template <typename T>
        InventoryNoticeStream& operator<<(const T& value)
        {
            current << value;
            return *this;
        }

        using StreamManipulator = std::ostream& (*)(std::ostream&);

        InventoryNoticeStream& operator<<(StreamManipulator manipulator)
        {
            if (manipulator == static_cast<StreamManipulator>(std::endl<char, std::char_traits<char>>))
            {
                flushLine();
            }
            else
            {
                manipulator(current);
            }
            return *this;
        }

        void flushPending()
        {
            std::string line = current.str();
            if (!line.empty())
            {
                flushLine();
            }
            showPending();
        }

    private:
        std::ostringstream current;
        std::vector<std::string> lines;

        void flushLine()
        {
            std::string line = current.str();
            while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t'))
            {
                line.pop_back();
            }

            current.str(std::string());
            current.clear();

            if (line.empty())
            {
                showPending();
                return;
            }

            lines.push_back(line);
        }

        void showPending()
        {
            if (lines.empty())
            {
                return;
            }

            MessageScreen::show("INVENTAIRE", "inventory.notice.stream", lines, false);
            lines.clear();
        }
    };

    InventoryNoticeStream inventoryNotice;

    void showWeaponInspectionScreen(const Player& player, const Weapon& weapon)
    {
        std::vector<std::string> lines;
        lines.push_back("Nom : " + weapon.getName());
        lines.push_back("Description : " + weapon.getDescription());
        lines.push_back("Bonus dégâts : +" + std::to_string(weapon.getMinDamageBonus()) + " à +" + std::to_string(weapon.getMaxDamageBonus()));
        lines.push_back("Bonus critique : +" + std::to_string(weapon.getCriticalBonus()));
        const int durPct = weapon.getMaxDurability() > 0 ? (weapon.getDurability() * 100 / weapon.getMaxDurability()) : 100;
        lines.push_back("Durabilité : " + InventoryUtils::weaponDurabilityText(weapon) + " (" + std::to_string(durPct) + " %)");
        lines.push_back("État : " + yesNoText(weapon.isBroken(), "Cassée, ses bonus et compétences d'arme ne s'appliquent plus.", "Utilisable"));
        if (player.hasEquippedWeapon())
        {
            const Weapon& eq = player.getEquippedWeapon();
            const int deltaMax = weapon.getMaxDamageBonus() - eq.getMaxDamageBonus();
            const int deltaCrit = weapon.getCriticalBonus() - eq.getCriticalBonus();
            lines.push_back("Comparaison vs équipée (" + eq.getName() + ") : dégâts max "
                + (deltaMax >= 0 ? "+" : "") + std::to_string(deltaMax)
                + " | critique " + (deltaCrit >= 0 ? "+" : "") + std::to_string(deltaCrit) + ".");
        }
        if (!weapon.getPersistentId().empty())
        {
            lines.push_back("Identité persistante : enregistrée dans la mémoire d'équipement.");
        }
        lines.push_back("Valeur estimée : " + Money::formatEconomyUnits(weapon.getValue()));
        MessageScreen::show("INSPECTION - ARME", "inventory.weapon.inspect.details", lines);
    }

    void showArmorInspectionScreen(const Player& player, const Armor& armor)
    {
        std::vector<std::string> lines;
        lines.push_back("Nom : " + armor.getName());
        lines.push_back("Description : " + armor.getDescription());
        lines.push_back("Bonus PV max : +" + std::to_string(armor.getMaxHpBonus()));
        lines.push_back("Réduction dégâts : " + std::to_string(armor.getDamageReduction()));
        const int durPct = armor.getMaxDurability() > 0 ? (armor.getDurability() * 100 / armor.getMaxDurability()) : 100;
        lines.push_back("Durabilité : " + InventoryUtils::armorDurabilityText(armor) + " (" + std::to_string(durPct) + " %)");
        lines.push_back("État : " + yesNoText(armor.isBroken(), "Cassée, ses bonus ne s'appliquent plus.", "Utilisable"));
        if (player.hasEquippedArmor())
        {
            const Armor& eq = player.getEquippedArmor();
            const int deltaHp = armor.getMaxHpBonus() - eq.getMaxHpBonus();
            const int deltaDr = armor.getDamageReduction() - eq.getDamageReduction();
            lines.push_back("Comparaison vs équipée (" + eq.getName() + ") : PV max "
                + (deltaHp >= 0 ? "+" : "") + std::to_string(deltaHp)
                + " | réduction " + (deltaDr >= 0 ? "+" : "") + std::to_string(deltaDr) + ".");
        }
        if (!armor.getPersistentId().empty())
        {
            lines.push_back("Identité persistante : enregistrée dans la mémoire d'équipement.");
        }
        lines.push_back("Valeur estimée : " + Money::formatEconomyUnits(armor.getValue()));
        MessageScreen::show("INSPECTION - ARMURE", "inventory.armor.inspect.details", lines);
    }

    void showConsumableInspectionScreen(const Consumable& consumable, int amount = 1)
    {
        amount = std::max(1, amount);
        const long long totalValue = static_cast<long long>(consumable.getValue()) * amount;

        MessageScreen::show(
            "INSPECTION - CONSOMMABLE",
            "inventory.consumable.inspect.details",
            {
                "Nom : " + InventoryUtils::stackLabel(consumable.getName(), amount),
                "Quantité dans la pile : " + std::to_string(amount),
                "Description : " + consumable.getDescription(),
                "Type : " + InventoryUtils::consumableTypeToText(consumable.getType()),
                "Puissance : " + consumable.getPowerDisplayText(),
                "Valeur unitaire : " + Money::formatEconomyUnits(consumable.getValue())
                    + " | Valeur totale de la pile : " + Money::formatEconomyUnits(totalValue)
            }
        );
    }

    void showMaterialInspectionScreen(const Material& material)
    {
        std::vector<std::string> lines;
        lines.push_back("Nom : " + material.getName());
        lines.push_back("Description : " + material.getDescription());
        lines.push_back("Catégorie : " + material.getCategory());
        lines.push_back("Quantité : " + std::to_string(material.getQuantity()));
        lines.push_back("Qualité : " + material.getQualityLabel());
        lines.push_back("Valeur estimée par unité : " + Money::formatEconomyUnits(material.getValue()));

        if (material.hasSpecialQuality())
        {
            lines.push_back("Note : cette qualité peut influencer le craft, le prix ou certaines expérimentations.");
        }

        MessageScreen::show("INSPECTION - ENTRÉE", "inventory.material.inspect.details", lines);
    }

    void showEquipWeaponResultScreen(const Player& player, const Weapon& weapon, bool success)
    {
        if (!success)
        {
            MessageScreen::show(
                "ARME NON ÉQUIPÉE",
                "inventory.weapon.equip.failed",
                {"Impossible d'équiper cette arme.", "Elle a peut-être été déplacée, retirée ou rendue indisponible."}
            );
            return;
        }

        std::vector<std::string> lines;
        lines.push_back(player.getName() + " équipe : " + weapon.getName() + ".");
        lines.push_back("Durabilité : " + InventoryUtils::weaponDurabilityText(weapon));
        lines.push_back(weapon.isBroken()
            ? "Attention : cette arme est cassée, elle ne donnera aucun bonus."
            : "La prise en main est bonne. Cette arme est prête au combat.");
        MessageScreen::show("ARME ÉQUIPÉE", "inventory.weapon.equip.result", lines);
    }

    void showEquipArmorResultScreen(const Player& player, const Armor& armor, bool success)
    {
        if (!success)
        {
            MessageScreen::show(
                "ARMURE NON ÉQUIPÉE",
                "inventory.armor.equip.failed",
                {"Impossible d'équiper cette armure.", "Elle a peut-être été déplacée, retirée ou rendue indisponible."}
            );
            return;
        }

        std::vector<std::string> lines;
        lines.push_back(player.getName() + " équipe : " + armor.getName() + ".");
        lines.push_back("Durabilité : " + InventoryUtils::armorDurabilityText(armor));
        lines.push_back(armor.isBroken()
            ? "Attention : cette armure est cassée, elle ne donnera aucun bonus."
            : "Ses protections sont maintenant actives.");
        lines.push_back(player.getName() + " possède maintenant " + std::to_string(player.getHp()) + "/" + std::to_string(player.getMaxHp()) + " PV.");
        MessageScreen::show("ARMURE ÉQUIPÉE", "inventory.armor.equip.result", lines);
    }

    void showHealingConsumableResultScreen(const Player& player, const Consumable& consumable, int hpBefore)
    {
        MessageScreen::show(
            "CONSOMMABLE UTILISÉ",
            "inventory.consumable.use.heal.result",
            {
                player.getName() + " utilise : " + consumable.getName() + ".",
                "Soin théorique : " + consumable.getPowerDisplayText() + ".",
                "Soin réel : +" + std::to_string(player.getHp() - hpBefore) + " PV.",
                "PV avant : " + std::to_string(hpBefore) + "/" + std::to_string(player.getMaxHp()),
                "PV après : " + std::to_string(player.getHp()) + "/" + std::to_string(player.getMaxHp()),
                player.hasInfiniteConsumables() ? "Code actif : le consommable n'est pas retiré." : "Consommable retiré de l'inventaire."
            }
        );
    }

    bool startsWith(const std::string& value, const std::string& prefix)
    {
        return value.rfind(prefix, 0) == 0;
    }

    bool isRepairKitId(const std::string& kitId)
    {
        return kitId == "weak_repair_kit"
            || kitId == "medium_repair_kit"
            || kitId == "big_repair_kit"
            || kitId == "tinkerer_complete_repair_kit"
            || kitId == "small_repair_kit"
            || kitId == "reinforced_repair_kit"
            || startsWith(kitId, "weak_repair_kit_used_")
            || startsWith(kitId, "medium_repair_kit_used_")
            || startsWith(kitId, "big_repair_kit_used_")
            || startsWith(kitId, "tinkerer_complete_repair_kit_used_");
    }

    std::string repairKitBaseId(const std::string& kitId)
    {
        if (kitId == "small_repair_kit") return "weak_repair_kit";
        if (kitId == "reinforced_repair_kit") return "medium_repair_kit";
        if (startsWith(kitId, "weak_repair_kit")) return "weak_repair_kit";
        if (startsWith(kitId, "medium_repair_kit")) return "medium_repair_kit";
        if (startsWith(kitId, "big_repair_kit")) return "big_repair_kit";
        if (startsWith(kitId, "tinkerer_complete_repair_kit")) return "tinkerer_complete_repair_kit";
        return kitId;
    }

    bool isUsedRepairKitId(const std::string& kitId)
    {
        return startsWith(kitId, "weak_repair_kit_used_")
            || startsWith(kitId, "medium_repair_kit_used_")
            || startsWith(kitId, "big_repair_kit_used_")
            || startsWith(kitId, "tinkerer_complete_repair_kit_used_");
    }

    int repairKitMaxDurability(const std::string& kitId)
    {
        std::string baseId = repairKitBaseId(kitId);
        if (baseId == "medium_repair_kit") return 3;
        if (baseId == "big_repair_kit") return 4;
        if (baseId == "tinkerer_complete_repair_kit") return 5;
        return 2;
    }

    int repairKitCurrentDurability(const std::string& kitId)
    {
        if (!isUsedRepairKitId(kitId))
        {
            return repairKitMaxDurability(kitId);
        }

        std::size_t pos = kitId.find_last_of('_');

        if (pos == std::string::npos || pos + 1 >= kitId.size())
        {
            return 1;
        }

        try
        {
            return std::max(1, std::stoi(kitId.substr(pos + 1)));
        }
        catch (...)
        {
            return 1;
        }
    }

    std::string repairKitUsedId(const std::string& kitId, int remainingDurability)
    {
        return repairKitBaseId(kitId) + "_used_" + std::to_string(remainingDurability);
    }

    int repairThresholdPercentForKit(const std::string& kitId)
    {
        std::string baseId = repairKitBaseId(kitId);
        if (baseId == "medium_repair_kit") return 50;
        if (baseId == "big_repair_kit") return 75;
        if (baseId == "tinkerer_complete_repair_kit") return 95;
        return 25;
    }

    std::string repairKitLabel(const std::string& kitId)
    {
        std::string baseId = repairKitBaseId(kitId);
        if (baseId == "medium_repair_kit") return "Kit de réparation moyen";
        if (baseId == "big_repair_kit") return "Gros kit de réparation";
        if (baseId == "tinkerer_complete_repair_kit") return "Kit complet du bricoleur";
        return "Kit de réparation faible";
    }

    std::string materialStockText(Player& player, const std::string& id, int needed)
    {
        int owned = player.getInventory().countMaterialById(id);
        int qualityPoints = player.getInventory().countMaterialQualityPointsById(id);
        int requiredPoints = needed * 2;

        std::ostringstream line;
        line << MaterialCatalog::createById(id, 1).getName()
             << " x" << needed
             << " | possédé : " << owned
             << " | équiv. qualité normale : " << qualityPoints / 2
             << " | points : " << qualityPoints << "/" << requiredPoints;

        if (qualityPoints < requiredPoints)
        {
            line << " | manquant";
        }

        return line.str();
    }

    std::vector<std::string> buildRepairMaterialCostLines(Player& player, bool armorRepair, int thresholdPercent)
    {
        std::vector<std::string> lines;

        if (armorRepair)
        {
            lines.push_back(materialStockText(player, "worn_leather_piece", thresholdPercent >= 75 ? 2 : 1));

            if (thresholdPercent >= 75)
            {
                lines.push_back(materialStockText(player, "beast_hide", 1));
            }
        }
        else
        {
            lines.push_back(materialStockText(player, "rusted_metal_fragment", thresholdPercent >= 75 ? 2 : 1));
        }

        if (thresholdPercent >= 50)
        {
            lines.push_back(materialStockText(player, "slime_residue", 1));
        }

        if (thresholdPercent >= 75)
        {
            lines.push_back(materialStockText(player, "arcane_dust", 1));
        }

        if (thresholdPercent >= 95)
        {
            lines.push_back(materialStockText(player, "draconic_scale_fragment", 1));
        }

        return lines;
    }

    std::string repairKitStatusText(const std::string& kitId)
    {
        if (isUsedRepairKitId(kitId))
        {
            return "Entamé [" + std::to_string(repairKitCurrentDurability(kitId)) + "/" + std::to_string(repairKitMaxDurability(kitId)) + "]";
        }

        return "Intact [" + std::to_string(repairKitMaxDurability(kitId)) + "/" + std::to_string(repairKitMaxDurability(kitId)) + "]";
    }

    std::string repairKitWearResultText(const std::string& kitId, bool kitDurabilitySaved)
    {
        if (kitDurabilitySaved)
        {
            return "Spécial Forgeron : l'usure du kit est économisée cette fois-ci.";
        }

        int remainingDurability = repairKitCurrentDurability(kitId) - 1;

        if (remainingDurability > 0)
        {
            return "Le kit perd 1 durabilité. Il passe à " + std::to_string(remainingDurability) + "/" + std::to_string(repairKitMaxDurability(kitId)) + ".";
        }

        return "Le kit perd sa dernière durabilité et disparaît.";
    }

    int blacksmithSaveKitDurabilityChance(const Player& player)
    {
        int chance = isBlacksmith(player) ? 60 : 0;

        // FR: Entretien de terrain = bonus très faible, pas une réparation gratuite.
        // EN: Field maintenance = very small bonus, not free repairs.
        if (player.hasPassiveSkill("field_maintenance"))
        {
            chance += 8;
        }
        if (player.hasPassiveSkill("weapon_care_habit"))
        {
            chance += 4;
        }
        if (player.hasPassiveSkill("material_sorting_habit"))
        {
            chance += 2;
        }

        return std::min(chance, 78);
    }

    bool consumeRepairKitDurability(Player& player, const std::string& kitId)
    {
        if (!player.getInventory().removeMaterialQuantityById(kitId, 1))
        {
            return false;
        }

        int remainingDurability = repairKitCurrentDurability(kitId) - 1;

        if (remainingDurability > 0)
        {
            player.getInventory().addMaterial(MaterialCatalog::createById(repairKitUsedId(kitId, remainingDurability), 1));
        }

        return true;
    }

    int repairedDurabilityCap(int maxDurability, int thresholdPercent)
    {
        if (maxDurability <= 0)
        {
            return maxDurability;
        }

        int cap = (maxDurability * thresholdPercent) / 100;

        if (cap < 1)
        {
            cap = 1;
        }

        return cap;
    }

    bool hasRepairMaterials(Player& player, bool armorRepair, int thresholdPercent)
    {
        if (armorRepair)
        {
            int leatherNeeded = thresholdPercent >= 75 ? 2 : 1;

            if (!hasRecipeIngredients(player, "worn_leather_piece", leatherNeeded))
            {
                return false;
            }

            if (thresholdPercent >= 75 && !hasRecipeIngredients(player, "beast_hide", 1))
            {
                return false;
            }
        }
        else
        {
            int metalNeeded = thresholdPercent >= 75 ? 2 : 1;

            if (!hasRecipeIngredients(player, "rusted_metal_fragment", metalNeeded))
            {
                return false;
            }
        }

        if (thresholdPercent >= 50 && !hasRecipeIngredients(player, "slime_residue", 1))
        {
            return false;
        }

        if (thresholdPercent >= 75 && !hasRecipeIngredients(player, "arcane_dust", 1))
        {
            return false;
        }

        if (thresholdPercent >= 95 && !hasRecipeIngredients(player, "draconic_scale_fragment", 1))
        {
            return false;
        }

        return true;
    }

    void consumeRepairMaterials(Player& player, bool armorRepair, int thresholdPercent)
    {
        if (armorRepair)
        {
            consumeRecipeIngredient(player, "worn_leather_piece", thresholdPercent >= 75 ? 2 : 1);

            if (thresholdPercent >= 75)
            {
                consumeRecipeIngredient(player, "beast_hide", 1);
            }
        }
        else
        {
            consumeRecipeIngredient(player, "rusted_metal_fragment", thresholdPercent >= 75 ? 2 : 1);
        }

        if (thresholdPercent >= 50)
        {
            consumeRecipeIngredient(player, "slime_residue", 1);
        }

        if (thresholdPercent >= 75)
        {
            consumeRecipeIngredient(player, "arcane_dust", 1);
        }

        if (thresholdPercent >= 95)
        {
            consumeRecipeIngredient(player, "draconic_scale_fragment", 1);
        }
    }

    struct RepairKitChoice
    {
        std::string id;
        std::string label;
        int quantity;
        int currentDurability;
        int maxDurability;
        int thresholdPercent;
    };

    std::vector<RepairKitChoice> getRepairKitChoices(const Player& player)
    {
        std::vector<RepairKitChoice> choices;

        for (const Material& material : player.getInventory().getMaterials())
        {
            if (!isRepairKitId(material.getId()) || material.getQuantity() <= 0)
            {
                continue;
            }

            RepairKitChoice choice;
            choice.id = material.getId();
            choice.label = repairKitLabel(material.getId());
            choice.quantity = material.getQuantity();
            choice.currentDurability = repairKitCurrentDurability(material.getId());
            choice.maxDurability = repairKitMaxDurability(material.getId());
            choice.thresholdPercent = repairThresholdPercentForKit(material.getId());
            choices.push_back(choice);
        }

        return choices;
    }


    bool hasAnyRepairKit(const Player& player)
    {
        return !getRepairKitChoices(player).empty();
    }

    int chooseRepairKit(Player& player)
    {
        std::vector<RepairKitChoice> choices = getRepairKitChoices(player);

        if (choices.empty())
        {
            MessageScreen::show(
                "AUCUN KIT",
                "inventory.repair.kit.empty",
                {
                    "Tu n'as aucun kit de réparation disponible.",
                    "Les kits restent visibles avec les consommables, mais la réparation se lance depuis une arme ou une armure."
                }
            );
            return -1;
        }

        MenuScreen screen("CHOIX DU KIT", "inventory.repair.kit.choice");
        screen.addLine("Sélectionne le kit à utiliser pour cette réparation.");
        screen.addBackOption("Annuler", "inventory.repair.kit.cancel");

        for (int i = 0; i < static_cast<int>(choices.size()); ++i)
        {
            const RepairKitChoice& choice = choices[i];
            MenuOptionItemData itemData;
            itemData.structured = true;
            itemData.kind = "material";
            itemData.section = "Réparation";
            itemData.actionType = "repair_kit";
            itemData.name = choice.label;
            itemData.quantity = std::to_string(choice.quantity);
            itemData.detail = "Seuil de réparation : " + std::to_string(choice.thresholdPercent) + "%";
            itemData.status = repairKitStatusText(choice.id);
            itemData.progress = "Durabilité kit : " + std::to_string(choice.currentDurability) + "/" + std::to_string(choice.maxDurability);

            screen.addOption(
                i + 1,
                choice.label + " x" + std::to_string(choice.quantity),
                repairKitStatusText(choice.id) + " | seuil : " + std::to_string(choice.thresholdPercent) + "%",
                true,
                "inventory.repair.kit.select",
                itemData
            );
        }

        int selected = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis un kit affiché, ou 0 pour annuler.");
        Console::clear();

        if (selected == 0)
        {
            return -1;
        }

        if (selected < 1 || selected > static_cast<int>(choices.size()))
        {
            MessageScreen::show(
                "KIT INVALIDE",
                "inventory.repair.kit.invalid",
                {"Ce numéro ne correspond à aucun kit affiché.", "La réparation est annulée pour éviter de consommer le mauvais outil."}
            );
            return -1;
        }

        return selected - 1;
    }


    bool confirmRepairCost(Player& player, const std::string& itemName, bool armorRepair, const RepairKitChoice& kitChoice, int currentDurability, int maxDurability, int targetDurability)
    {
        MenuScreen screen("CONFIRMATION RÉPARATION", "inventory.repair.confirm");
        screen.addLine("Équipement : " + itemName);
        screen.addLine("Durabilité : " + std::to_string(currentDurability) + "/" + std::to_string(maxDurability)
            + " -> " + std::to_string(targetDurability) + "/" + std::to_string(maxDurability));
        screen.addLine("Kit : " + kitChoice.label + " | " + repairKitStatusText(kitChoice.id));
        screen.addLine("Seuil permis : " + std::to_string(kitChoice.thresholdPercent) + "% de la durabilité maximale.");
        if (player.hasPassiveSkill("field_maintenance"))
        {
            screen.addLine("Entretien de terrain : tu sais mieux où poser le kit, ce qui donne une petite chance d'économiser son usure.");
        }
        if (player.hasPassiveSkill("weapon_care_habit"))
        {
            screen.addLine("Soin d'arme : petit bonus supplémentaire si tu répares avant que l'équipement soit totalement ruiné.");
        }
        if (player.hasPassiveSkill("material_sorting_habit"))
        {
            screen.addLine("Tri des composants : les matériaux de réparation sont mieux distingués, sans rendre la réparation gratuite.");
        }
        screen.addLine("Matériaux nécessaires :");

        for (const std::string& line : buildRepairMaterialCostLines(player, armorRepair, kitChoice.thresholdPercent))
        {
            screen.addLine("- " + line);
        }

        if (!hasRepairMaterials(player, armorRepair, kitChoice.thresholdPercent))
        {
            screen.addLine("Matériaux insuffisants pour cette réparation.");
            screen.addBackOption("Retour", "inventory.repair.confirm.back");
            TerminalInterface::askMenuChoice(screen, 0, 0, "Entre 0 pour revenir.");
            Console::clear();
            return false;
        }

        screen.addBackOption("Annuler", "inventory.repair.cancel");
        screen.addOption(1, "Continuer et réparer", "Le kit et les composants indiqués seront utilisés.", true, "inventory.repair.accept");

        int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis une option affichée.");
        Console::clear();
        return choice == 1;
    }


    void applyRepairKitWear(Player& player, const std::string& kitId, bool& kitDurabilitySaved)
    {
        kitDurabilitySaved = false;
        int saveChance = blacksmithSaveKitDurabilityChance(player);

        if (saveChance > 0 && rollPercent(saveChance))
        {
            kitDurabilitySaved = true;
            return;
        }

        consumeRepairKitDurability(player, kitId);
    }

    bool repairSelectedWeapon(Player& player, int weaponIndex)
    {
        Weapon* weapon = player.getInventory().getMutableWeapon(weaponIndex);

        if (weapon == nullptr)
        {
            MessageScreen::show("ARME INTROUVABLE", "inventory.weapon.repair.missing", {"Cette arme n'existe plus.", "La réparation est annulée."});
            return false;
        }

        if (weapon->isIndestructible())
        {
            MessageScreen::show("RÉPARATION INUTILE", "inventory.weapon.repair.indestructible", {"Cette arme est indestructible.", "Elle n'a pas besoin de réparation."});
            return false;
        }

        if (weapon->getDurability() >= weapon->getMaxDurability())
        {
            MessageScreen::show("ARME INTACTE", "inventory.weapon.repair.full", {"Cette arme est déjà en parfait état.", "Aucun kit n'est consommé."});
            return false;
        }

        std::vector<RepairKitChoice> choices = getRepairKitChoices(player);
        int kitChoiceIndex = chooseRepairKit(player);

        if (kitChoiceIndex < 0)
        {
            return false;
        }

        RepairKitChoice kitChoice = choices[kitChoiceIndex];
        int durabilityBefore = weapon->getDurability();
        int cap = repairedDurabilityCap(weapon->getMaxDurability(), kitChoice.thresholdPercent);

        if (weapon->getDurability() >= cap)
        {
            MessageScreen::show(
                "KIT TROP FAIBLE",
                "inventory.weapon.repair.cap_blocked",
                {
                    "Arme : " + weapon->getName(),
                    "Durabilité actuelle : " + std::to_string(weapon->getDurability()) + "/" + std::to_string(weapon->getMaxDurability()),
                    "Seuil du kit : " + std::to_string(cap) + "/" + std::to_string(weapon->getMaxDurability()),
                    "Ce kit ne peut pas améliorer davantage cette arme."
                }
            );
            return false;
        }

        if (!confirmRepairCost(player, weapon->getName(), false, kitChoice, weapon->getDurability(), weapon->getMaxDurability(), cap))
        {
            return false;
        }

        std::string kitStatusBefore = repairKitStatusText(kitChoice.id);
        std::vector<std::string> consumedLines = buildRepairMaterialCostLines(player, false, kitChoice.thresholdPercent);
        consumeRepairMaterials(player, false, kitChoice.thresholdPercent);
        bool kitDurabilitySaved = false;
        applyRepairKitWear(player, kitChoice.id, kitDurabilitySaved);

        int amountToRepair = cap - weapon->getDurability();
        weapon->repair(amountToRepair);
        if (!weapon->getPersistentId().empty() && (durabilityBefore <= 0 || amountToRepair >= std::max(1, weapon->getMaxDurability() / 3)))
        {
            player.recordHistoricalEvent(
                "item_memory_repair",
                weapon->getPersistentId(),
                weapon->getName() + " a subi une réparation importante avec " + kitChoice.label + "."
            );
            player.recordCanonicalEvent("objets_avec_memoire", weapon->getPersistentId(), weapon->getName() + " porte une trace de réparation", 1);
        }

        std::vector<std::string> lines;
        lines.push_back("Arme : " + weapon->getName());
        lines.push_back("Kit utilisé : " + kitChoice.label + " | état avant usage : " + kitStatusBefore);
        lines.push_back("Durabilité avant : " + std::to_string(durabilityBefore) + "/" + std::to_string(weapon->getMaxDurability()));
        lines.push_back("Durabilité après : " + std::to_string(weapon->getDurability()) + "/" + std::to_string(weapon->getMaxDurability()));
        lines.push_back("Matériaux consommés :");
        for (const std::string& line : consumedLines)
        {
            lines.push_back("- " + line);
        }
        lines.push_back(repairKitWearResultText(kitChoice.id, kitDurabilitySaved));

        MessageScreen::show("ARME RÉPARÉE", "inventory.weapon.repair.result", lines);
        return false;
    }


    bool repairSelectedArmor(Player& player, int armorIndex)
    {
        Armor* armor = player.getInventory().getMutableArmor(armorIndex);

        if (armor == nullptr)
        {
            MessageScreen::show("ARMURE INTROUVABLE", "inventory.armor.repair.missing", {"Cette armure n'existe plus.", "La réparation est annulée."});
            return false;
        }

        if (armor->isIndestructible())
        {
            MessageScreen::show("RÉPARATION INUTILE", "inventory.armor.repair.indestructible", {"Cette armure est indestructible.", "Elle n'a pas besoin de réparation."});
            return false;
        }

        if (armor->getDurability() >= armor->getMaxDurability())
        {
            MessageScreen::show("ARMURE INTACTE", "inventory.armor.repair.full", {"Cette armure est déjà en parfait état.", "Aucun kit n'est consommé."});
            return false;
        }

        std::vector<RepairKitChoice> choices = getRepairKitChoices(player);
        int kitChoiceIndex = chooseRepairKit(player);

        if (kitChoiceIndex < 0)
        {
            return false;
        }

        RepairKitChoice kitChoice = choices[kitChoiceIndex];
        int durabilityBefore = armor->getDurability();
        int cap = repairedDurabilityCap(armor->getMaxDurability(), kitChoice.thresholdPercent);

        if (armor->getDurability() >= cap)
        {
            MessageScreen::show(
                "KIT TROP FAIBLE",
                "inventory.armor.repair.cap_blocked",
                {
                    "Armure : " + armor->getName(),
                    "Durabilité actuelle : " + std::to_string(armor->getDurability()) + "/" + std::to_string(armor->getMaxDurability()),
                    "Seuil du kit : " + std::to_string(cap) + "/" + std::to_string(armor->getMaxDurability()),
                    "Ce kit ne peut pas améliorer davantage cette armure."
                }
            );
            return false;
        }

        if (!confirmRepairCost(player, armor->getName(), true, kitChoice, armor->getDurability(), armor->getMaxDurability(), cap))
        {
            return false;
        }

        std::string kitStatusBefore = repairKitStatusText(kitChoice.id);
        std::vector<std::string> consumedLines = buildRepairMaterialCostLines(player, true, kitChoice.thresholdPercent);
        consumeRepairMaterials(player, true, kitChoice.thresholdPercent);
        bool kitDurabilitySaved = false;
        applyRepairKitWear(player, kitChoice.id, kitDurabilitySaved);

        int amountToRepair = cap - armor->getDurability();
        armor->repair(amountToRepair);
        if (!armor->getPersistentId().empty() && (durabilityBefore <= 0 || amountToRepair >= std::max(1, armor->getMaxDurability() / 3)))
        {
            player.recordHistoricalEvent(
                "item_memory_repair",
                armor->getPersistentId(),
                armor->getName() + " a subi une réparation importante avec " + kitChoice.label + "."
            );
            player.recordCanonicalEvent("objets_avec_memoire", armor->getPersistentId(), armor->getName() + " porte une trace de réparation", 1);
        }

        std::vector<std::string> lines;
        lines.push_back("Armure : " + armor->getName());
        lines.push_back("Kit utilisé : " + kitChoice.label + " | état avant usage : " + kitStatusBefore);
        lines.push_back("Durabilité avant : " + std::to_string(durabilityBefore) + "/" + std::to_string(armor->getMaxDurability()));
        lines.push_back("Durabilité après : " + std::to_string(armor->getDurability()) + "/" + std::to_string(armor->getMaxDurability()));
        lines.push_back("Matériaux consommés :");
        for (const std::string& line : consumedLines)
        {
            lines.push_back("- " + line);
        }
        lines.push_back(repairKitWearResultText(kitChoice.id, kitDurabilitySaved));

        MessageScreen::show("ARMURE RÉPARÉE", "inventory.armor.repair.result", lines);
        return false;
    }


    void displayMaterialUtility(const Player& player, const Material& material)
    {
        std::vector<std::string> lines;
        lines.push_back(material.getName() + " | " + material.getCategory());

        if (material.getCategory() != "Livre" && material.getCategory() != "Renseignement" && material.getCategory() != "Outil")
        {
            lines.push_back("Qualité : " + material.getQualityLabel());
            lines.push_back("Craft : faible/impur compte moins, pur/haute qualité compte plus.");
        }

        if (MagicStudyRules::isMagicStudyItem(material.getId()))
        {
            const std::vector<std::string> requirementLines = MagicStudyRules::studyRequirementLines(player, material.getId());
            lines.insert(lines.end(), requirementLines.begin(), requirementLines.end());
        }

        if (isRepairKitId(material.getId()))
        {
            lines.push_back("Usage : réparation autonome jusqu'à environ " + std::to_string(repairThresholdPercentForKit(material.getId())) + "% de durabilité.");
            lines.push_back("Durabilité par kit : " + std::to_string(repairKitCurrentDurability(material.getId())) + "/" + std::to_string(repairKitMaxDurability(material.getId())));
            lines.push_back("Kits empilés ici : " + std::to_string(material.getQuantity()));
            lines.push_back("La réparation se lance depuis l'arme ou l'armure, pas directement depuis le kit.");
        }
        else if (material.getId() == "rusted_metal_fragment" || material.getId() == "worn_leather_piece")
        {
            lines.push_back("Usages connus : craft basique, réparation et amélioration d'équipement commun.");
        }
        else if (material.getId() == "wolf_fang" || material.getId() == "goblin_ear" || material.getId() == "cracked_bone")
        {
            lines.push_back("Usages connus : trophées, recettes de monstres, contrats de guilde et artisanat spécialisé.");
        }
        else if (material.getId() == "arcane_dust")
        {
            lines.push_back("Usages connus : enchantements, catalyseurs de sorts et équipements magiques.");
        }
        else if (material.getId() == "runic_iron_shard")
        {
            lines.push_back("Usages connus : lames runiques, cottes renforcées, réparation de rainures et stabilisation d'armes intermédiaires.");
        }
        else if (material.getId() == "polished_scale_plate")
        {
            lines.push_back("Usages connus : harnais d'écailles, protections semi-lourdes et renforts qui demandent plus d'entretien.");
        }
        else if (material.getId() == "amber_tempering_oil")
        {
            lines.push_back("Usages connus : trempe d'armes, stabilisation de catalyseurs et réveil d'effets latents simples.");
        }
        else if (material.getId() == "slime_residue")
        {
            lines.push_back("Usages connus : colle, pièges, potions et réparations de fortune.");
        }
        else if (material.getCategory() == "Plante")
        {
            lines.push_back("Usages connus : potions, remèdes, quêtes botaniques et expériences.");
        }
        else if (material.getCategory() == "Livre" || material.getCategory() == "Renseignement")
        {
            lines.push_back("Usages connus : lecture, recoupement d'archives et progression du bestiaire.");
        }
        else if (material.getId() == "battle_torn_badge")
        {
            lines.push_back("Usages connus : guildes, contrats, réputation et rencontres d'aventuriers.");
        }
        else if (material.getId() == "beast_hide")
        {
            lines.push_back("Usage supposé : armures, réparations épaisses, équipements lourds et survie.");
        }
        else if (material.getId() == "shadow_thread")
        {
            lines.push_back("Usages connus : ombres de Hazak, objets d'assassin, nécromancie et améliorations furtives.");
        }
        else if (material.getId() == "kitsune_ember")
        {
            lines.push_back("Usages connus : flammes kitsune, invocations d'Aoi, potions avancées et enchantements feu.");
        }
        else if (material.getId() == "draconic_scale_fragment")
        {
            lines.push_back("Usages connus : protections rares, armures lourdes et crafts semi-dragons.");
        }
        else if (material.getId() == "unstable_core")
        {
            lines.push_back("Usage supposé : alchimie risquée, expériences de Fail, invocations instables et objets explosifs.");
        }
        else if (material.getId() == "fitoria_feather")
        {
            lines.push_back("Usage supposé : bénédictions, soins rares, équipements de lumière et reliques angéliques.");
        }
        else if (material.getId() == "zelef_demon_blood")
        {
            lines.push_back("Usages connus : alchimie dangereuse, armes démoniaques, malédictions et contrats sombres.");
        }
        else if (material.getId() == "atlas_broken_plate")
        {
            lines.push_back("Usages connus : armures lourdes, réparation extrême, reliques défensives et forge de haut niveau.");
        }
        else if (material.getId() == "precision_harvest_tools")
        {
            lines.push_back("Usages connus : bonus passif de récupération propre tant que l'outil est conservé.");
        }
        else if (material.getId() == "preservation_vials")
        {
            lines.push_back("Usages connus : bonus passif de conservation des composants fragiles.");
        }
        else if (material.getId() == "clean_harvest_manual")
        {
            lines.push_back("Usages connus : technique passive de récolte propre après lecture.");
        }
        else if (material.getId() == "monster_dissection_guide")
        {
            lines.push_back("Usages connus : technique passive pour récupérer des composants de monstres.");
        }
        else
        {
            lines.push_back("Usage supposé : craft, réparation ou expérimentation artisanale.");
        }

        MessageScreen::show("UTILITÉ PRÉVUE", "inventory.material.utility", lines);
    }


    bool readMaterialIfPossible(Player& player, const Material& material)
    {
        if (material.getCategory() != "Livre" && material.getCategory() != "Renseignement")
        {
            inventoryNotice << "Tu manipules " << material.getName() << ", mais tu ne trouves pas comment l'utiliser sans risque." << std::endl;
            inventoryNotice << "[rien ne se passe]" << std::endl;
            inventoryNotice << std::endl;
            return false;
        }

        BestiaryRuntimeProgress::unlockCommonInformation(material.getId());

        inventoryNotice << "Tu prends le temps de lire : " << material.getName() << "." << std::endl;

        if (MagicStudyRules::isMagicStudyItem(material.getId()))
        {
            std::vector<std::string> studyNotes;
            const MagicStudyOutcome outcome = MagicStudyRules::attemptStudy(player, material.getId(), studyNotes);
            for (const std::string& note : studyNotes)
            {
                inventoryNotice << note << std::endl;
            }
            inventoryNotice << std::endl;
            return outcome == MagicStudyOutcome::Learned || outcome == MagicStudyOutcome::AlreadyKnown;
        }

        if (material.getId() == "clean_harvest_manual" || material.getId() == "monster_dissection_guide")
        {
            inventoryNotice << "Technique passive comprise : ses effets restent actifs tant que l'apprentissage est conservé dans l'inventaire." << std::endl;
        }
        inventoryNotice << "Les informations compatibles rejoignent les notes déjà connues du bestiaire de session." << std::endl;
        inventoryNotice << std::endl;
        return true;
    }
}

namespace InventoryCraftSupport
{
    bool isRepairKitId(const std::string& kitId)
    {
        return ::isRepairKitId(kitId);
    }

    int repairKitCurrentDurability(const std::string& kitId)
    {
        return ::repairKitCurrentDurability(kitId);
    }

    int repairKitMaxDurability(const std::string& kitId)
    {
        return ::repairKitMaxDurability(kitId);
    }

    bool readMaterialIfPossible(Player& player, const Material& material)
    {
        return ::readMaterialIfPossible(player, material);
    }
}

bool InventorySelection::openWeapons(Player& player)
{
    if (player.getInventory().getWeaponCount() <= 0)
    {
        showInventoryNotice(
            "ARMES",
            "inventory.weapons.empty",
            {"Tu n'as aucune arme dans ton inventaire.", "Les armes obtenues en combat, boutique ou craft apparaîtront ici."}
        );
        return false;
    }

    constexpr std::size_t itemsPerPage = 10;
    std::size_t pageIndex = 0;

    while (true)
    {
        std::vector<int> orderedIndices;
        for (int i = 0; i < player.getInventory().getWeaponCount(); ++i) orderedIndices.push_back(i);
        std::stable_sort(orderedIndices.begin(), orderedIndices.end(), [&](int left, int right) {
            return player.getInventory().isPinnedItemKey(Inventory::weaponItemKey(player.getInventory().getWeapon(left)))
                && !player.getInventory().isPinnedItemKey(Inventory::weaponItemKey(player.getInventory().getWeapon(right)));
        });
        const std::size_t totalItems = orderedIndices.size();
        const std::size_t totalPages = PagedMenu::pageCount(totalItems, itemsPerPage);

        if (pageIndex >= totalPages)
        {
            pageIndex = totalPages - 1;
        }

        const std::size_t first = PagedMenu::firstIndex(pageIndex, itemsPerPage);
        const std::size_t last = PagedMenu::lastIndexExclusive(totalItems, pageIndex, itemsPerPage);

        MenuScreen screen("ARMES", "inventory.weapons.page");
        screen.addSubtitle(PagedMenu::pageInfoText(pageIndex, totalPages, totalItems));
        screen.addLine("Affichage : " + PagedMenu::rangeText(first, last, totalItems));
        for (std::size_t i = first; i < last; ++i)
        {
            const int inventoryIndex = orderedIndices[i];
            Weapon weapon = player.getInventory().getWeapon(inventoryIndex);
            const std::string itemKey = Inventory::weaponItemKey(weapon);
            std::ostringstream label;
            label << inventoryPreferencePrefix(player.getInventory(), itemKey) << weapon.getName() << weaponClassCompatibilityTagForInventory(player, weapon)
                  << " | Durabilité : " << InventoryUtils::weaponDurabilityText(weapon);

            if (weapon.isBroken())
            {
                label << " | Cassée";
            }

            MenuOptionItemData itemData;
            itemData.structured = true;
            itemData.kind = "weapon";
            itemData.section = "Armes";
            itemData.actionType = "select";
            itemData.name = weapon.getName() + weaponClassCompatibilityTagForInventory(player, weapon);
            itemData.detail = "Dégâts : " + std::to_string(weapon.getMinDamageBonus()) + "-" + std::to_string(weapon.getMaxDamageBonus())
                + " | Critique : +" + std::to_string(weapon.getCriticalBonus());
            itemData.status = weapon.isBroken() ? "Cassée" : "Utilisable";
            itemData.progress = "Durabilité : " + InventoryUtils::weaponDurabilityText(weapon);
            if (CombatClassSystem::hasWeaponAffinity(player, weapon.getType(), weapon.getName()))
            {
                itemData.reward = "Synergie : " + CombatClassSystem::getWeaponAffinityLabel(player, weapon.getType(), weapon.getName());
            }
            else if (hasWeaponClassPenaltyForInventory(player, weapon))
            {
                itemData.status = weapon.isBroken() ? "Cassée | Malus de classe" : "Malus de classe";
                itemData.reward = "Avertissement : " + CombatClassSystem::getWeaponHandlingLabel(player, weapon.getType(), weapon.getName());
            }
            itemData.price = Money::formatEconomyUnits(weapon.getValue());
            itemData.important = weapon.isBroken();

            screen.addOption(
                static_cast<int>(i - first + 1),
                label.str(),
                "",
                true,
                "inventory.weapon.select",
                itemData
            );
        }

        PagedMenu::addNavigationOptions(screen, pageIndex, totalPages);
        screen.addFooterLine("Sélectionne une arme affichée.");

        int choice = TerminalInterface::askMenuChoiceFromOptions(
            screen,
            "Choix invalide. Choisis une entrée visible, une page disponible ou 0 pour revenir."
        );
        Console::clear();

        if (choice == 0)
        {
            return false;
        }

        if (choice == 98 && pageIndex > 0)
        {
            --pageIndex;
            continue;
        }

        if (choice == 99 && pageIndex + 1 < totalPages)
        {
            ++pageIndex;
            continue;
        }

        const int visibleCount = static_cast<int>(last - first);
        if (choice < 1 || choice > visibleCount)
        {
            showInventoryNotice("CHOIX REFUSÉ", "inventory.weapons.invalid_choice", {"Ce numéro ne correspond à aucune arme affichée.", "Change de page ou choisis une entrée visible."});
            continue;
        }

        int index = orderedIndices[first + static_cast<std::size_t>(choice - 1)];

        if (!player.getInventory().hasWeapon(index))
        {
            showInventoryNotice("ARME INTROUVABLE", "inventory.weapons.missing", {"Cette arme n'existe plus dans ton inventaire.", "Le registre se mettra à jour au prochain affichage."});
            continue;
        }

        Weapon weapon = player.getInventory().getWeapon(index);
        const std::string weaponKey = Inventory::weaponItemKey(weapon);
        MenuScreen selectedWeaponScreen = InventoryDisplay::buildSelectedWeaponScreen(
            weapon,
            player.getInventory().isPinnedItemKey(weaponKey),
            player.getInventory().isLockedItemKey(weaponKey)
        );
        int action = TerminalInterface::askMenuChoiceFromOptions(
            selectedWeaponScreen,
            "Choix invalide. Choisis une action visible pour cette arme."
        );

        Console::clear();

        if (action == 1)
        {
            showWeaponInspectionScreen(player, weapon);
            continue;
        }

        if (action == 3)
        {
            BestiaryMenu::displayObjectEntry(weapon.getName());
            continue;
        }

        if (action == 4)
        {
            repairSelectedWeapon(player, index);
            continue;
        }

        if (action == 5)
        {
            player.getInventory().togglePinnedItemKey(weaponKey);
            continue;
        }

        if (action == 6)
        {
            player.getInventory().toggleLockedItemKey(weaponKey);
            continue;
        }

        if (action == 2)
        {
            if (!confirmLockedInventoryAction(player, weaponKey, weapon.getName(), "équiper")) continue;
            bool equipped = player.equipWeapon(index);
            Weapon equippedWeapon = equipped ? player.getEquippedWeapon() : weapon;
            showEquipWeaponResultScreen(player, equippedWeapon, equipped);
            continue;
        }

        return false;
    }
}

bool InventorySelection::openArmors(Player& player)
{
    if (player.getInventory().getArmorCount() <= 0)
    {
        showInventoryNotice(
            "ARMURES",
            "inventory.armors.empty",
            {"Tu n'as aucune armure dans ton inventaire.", "Les protections obtenues en combat, boutique ou craft apparaîtront ici."}
        );
        return false;
    }

    constexpr std::size_t itemsPerPage = 10;
    std::size_t pageIndex = 0;

    while (true)
    {
        std::vector<int> orderedIndices;
        for (int i = 0; i < player.getInventory().getArmorCount(); ++i) orderedIndices.push_back(i);
        std::stable_sort(orderedIndices.begin(), orderedIndices.end(), [&](int left, int right) {
            return player.getInventory().isPinnedItemKey(Inventory::armorItemKey(player.getInventory().getArmor(left)))
                && !player.getInventory().isPinnedItemKey(Inventory::armorItemKey(player.getInventory().getArmor(right)));
        });
        const std::size_t totalItems = orderedIndices.size();
        const std::size_t totalPages = PagedMenu::pageCount(totalItems, itemsPerPage);

        if (pageIndex >= totalPages)
        {
            pageIndex = totalPages - 1;
        }

        const std::size_t first = PagedMenu::firstIndex(pageIndex, itemsPerPage);
        const std::size_t last = PagedMenu::lastIndexExclusive(totalItems, pageIndex, itemsPerPage);

        MenuScreen screen("ARMURES", "inventory.armors.page");
        screen.addSubtitle(PagedMenu::pageInfoText(pageIndex, totalPages, totalItems));
        screen.addLine("Affichage : " + PagedMenu::rangeText(first, last, totalItems));

        for (std::size_t i = first; i < last; ++i)
        {
            const int inventoryIndex = orderedIndices[i];
            Armor armor = player.getInventory().getArmor(inventoryIndex);
            const std::string itemKey = Inventory::armorItemKey(armor);
            std::ostringstream label;
            label << inventoryPreferencePrefix(player.getInventory(), itemKey) << armor.getName()
                  << " | Durabilité : " << InventoryUtils::armorDurabilityText(armor);

            if (armor.isBroken())
            {
                label << " | Cassée";
            }

            MenuOptionItemData itemData;
            itemData.structured = true;
            itemData.kind = "armor";
            itemData.section = "Armures";
            itemData.actionType = "select";
            itemData.name = armor.getName();
            itemData.detail = "PV : +" + std::to_string(armor.getMaxHpBonus()) + " | Réduction : " + std::to_string(armor.getDamageReduction());
            itemData.status = armor.isBroken() ? "Cassée" : "Utilisable";
            itemData.progress = "Durabilité : " + InventoryUtils::armorDurabilityText(armor);
            itemData.price = Money::formatEconomyUnits(armor.getValue());
            itemData.important = armor.isBroken();

            screen.addOption(
                static_cast<int>(i - first + 1),
                label.str(),
                "",
                true,
                "inventory.armor.select",
                itemData
            );
        }

        PagedMenu::addNavigationOptions(screen, pageIndex, totalPages);
        screen.addFooterLine("Sélectionne une armure affichée.");

        int choice = TerminalInterface::askMenuChoiceFromOptions(
            screen,
            "Choix invalide. Choisis une entrée visible, une page disponible ou 0 pour revenir."
        );
        Console::clear();

        if (choice == 0)
        {
            return false;
        }

        if (choice == 98 && pageIndex > 0)
        {
            --pageIndex;
            continue;
        }

        if (choice == 99 && pageIndex + 1 < totalPages)
        {
            ++pageIndex;
            continue;
        }

        const int visibleCount = static_cast<int>(last - first);
        if (choice < 1 || choice > visibleCount)
        {
            showInventoryNotice("CHOIX REFUSÉ", "inventory.armors.invalid_choice", {"Ce numéro ne correspond à aucune armure affichée.", "Change de page ou choisis une entrée visible."});
            continue;
        }

        int index = orderedIndices[first + static_cast<std::size_t>(choice - 1)];

        if (!player.getInventory().hasArmor(index))
        {
            showInventoryNotice("ARMURE INTROUVABLE", "inventory.armors.missing", {"Cette armure n'existe plus dans ton inventaire.", "Le registre se mettra à jour au prochain affichage."});
            continue;
        }

        Armor armor = player.getInventory().getArmor(index);
        const std::string armorKey = Inventory::armorItemKey(armor);
        MenuScreen selectedArmorScreen = InventoryDisplay::buildSelectedArmorScreen(
            armor,
            player.getInventory().isPinnedItemKey(armorKey),
            player.getInventory().isLockedItemKey(armorKey)
        );
        int action = TerminalInterface::askMenuChoiceFromOptions(
            selectedArmorScreen,
            "Choix invalide. Choisis une action visible pour cette armure."
        );

        Console::clear();

        if (action == 1)
        {
            showArmorInspectionScreen(player, armor);
            continue;
        }

        if (action == 3)
        {
            BestiaryMenu::displayObjectEntry(armor.getName());
            continue;
        }

        if (action == 4)
        {
            repairSelectedArmor(player, index);
            continue;
        }

        if (action == 5)
        {
            player.getInventory().togglePinnedItemKey(armorKey);
            continue;
        }

        if (action == 6)
        {
            player.getInventory().toggleLockedItemKey(armorKey);
            continue;
        }

        if (action == 2)
        {
            if (!confirmLockedInventoryAction(player, armorKey, armor.getName(), "équiper")) continue;
            bool equipped = player.equipArmor(index);
            Armor equippedArmor = equipped ? player.getEquippedArmor() : armor;
            showEquipArmorResultScreen(player, equippedArmor, equipped);
            continue;
        }

        return false;
    }
}

bool InventorySelection::openConsumables(Player& player, bool inCombat)
{
    bool hasClassicConsumables = player.getInventory().getConsumableCount() > 0;
    bool hasRepairKits = hasAnyRepairKit(player);

    if (!hasClassicConsumables && !hasRepairKits)
    {
        showInventoryNotice(
            "CONSOMMABLES",
            "inventory.consumables.empty",
            {"Tu n'as aucun consommable dans ton inventaire.", "Les potions, objets rapides et préparations apparaîtront ici."}
        );
        return false;
    }

    constexpr std::size_t itemsPerPage = 10;
    std::size_t pageIndex = 0;

    while (true)
    {
        std::vector<ConsumableGroup> groups = InventoryUtils::groupConsumables(player);
        std::stable_sort(groups.begin(), groups.end(), [&](const ConsumableGroup& left, const ConsumableGroup& right) {
            const bool leftPinned = player.getInventory().isPinnedItemKey(Inventory::consumableItemKey(player.getInventory().getConsumable(left.firstIndex)));
            const bool rightPinned = player.getInventory().isPinnedItemKey(Inventory::consumableItemKey(player.getInventory().getConsumable(right.firstIndex)));
            return leftPinned && !rightPinned;
        });
        hasRepairKits = hasAnyRepairKit(player);
        const std::size_t totalItems = groups.size();
        const std::size_t totalPages = PagedMenu::pageCount(totalItems, itemsPerPage);

        if (pageIndex >= totalPages)
        {
            pageIndex = totalPages - 1;
        }

        const std::size_t first = PagedMenu::firstIndex(pageIndex, itemsPerPage);
        const std::size_t last = PagedMenu::lastIndexExclusive(totalItems, pageIndex, itemsPerPage);

        MenuScreen screen("CONSOMMABLES", "inventory.consumables.page");
        screen.addSubtitle(PagedMenu::pageInfoText(pageIndex, totalPages, totalItems));
        screen.addLine("Affichage : " + PagedMenu::rangeText(first, last, totalItems));

        for (std::size_t i = first; i < last; ++i)
        {
            const ConsumableGroup& group = groups[i];
            const Consumable groupItem = player.getInventory().getConsumable(group.firstIndex);
            const std::string groupKey = Inventory::consumableItemKey(groupItem);
            std::ostringstream label;
            label << inventoryPreferencePrefix(player.getInventory(), groupKey) << InventoryUtils::stackLabel(group.name, group.amount)
                  << " | " << InventoryUtils::consumableTypeToText(group.type)
                  << " | Puissance : " << group.power;

            MenuOptionItemData itemData;
            itemData.structured = true;
            itemData.kind = "consumable";
            itemData.section = "Consommables";
            itemData.actionType = "select";
            itemData.name = group.name;
            itemData.quantity = std::to_string(group.amount);
            itemData.detail = InventoryUtils::consumableTypeToText(group.type);
            itemData.progress = "Puissance : " + std::to_string(group.power);
            itemData.important = group.amount <= 1;

            screen.addOption(
                static_cast<int>(i - first + 1),
                label.str(),
                "",
                true,
                "inventory.consumable.select",
                itemData
            );
        }

        if (hasRepairKits)
        {
            screen.addFooterLine("Kits de réparation : visibles avec les consommables, utilisables depuis l'équipement à réparer.");
        }

        if (groups.empty())
        {
            screen.addLine("Aucun consommable utilisable directement ici.");
            screen.addLine(hasRepairKits
                ? "Les kits se lancent depuis l'équipement à réparer."
                : "La section est maintenant vide.");
            screen.addBackOption();
            TerminalInterface::askMenuChoiceFromOptions(screen, "Entre 0 pour revenir.");
            Console::clear();
            return false;
        }

        PagedMenu::addNavigationOptions(screen, pageIndex, totalPages);
        screen.addFooterLine("Sélectionne un consommable affiché.");

        int choice = TerminalInterface::askMenuChoiceFromOptions(
            screen,
            "Choix invalide. Choisis une entrée visible, une page disponible ou 0 pour revenir."
        );
        Console::clear();

        if (choice == 0)
        {
            return false;
        }

        if (choice == 98 && pageIndex > 0)
        {
            --pageIndex;
            continue;
        }

        if (choice == 99 && pageIndex + 1 < totalPages)
        {
            ++pageIndex;
            continue;
        }

        const int visibleCount = static_cast<int>(last - first);
        if (choice < 1 || choice > visibleCount)
        {
            showInventoryNotice("CHOIX REFUSÉ", "inventory.consumables.invalid_choice", {"Ce numéro ne correspond à aucun consommable affiché.", "Change de page ou choisis une entrée visible."});
            continue;
        }

        ConsumableGroup selectedGroup = groups[first + static_cast<std::size_t>(choice - 1)];
        int index = selectedGroup.firstIndex;

        if (!player.getInventory().hasConsumable(index))
        {
            showInventoryNotice("CONSOMMABLE INTROUVABLE", "inventory.consumables.missing", {"Ce consommable n'existe plus dans ton inventaire.", "Le registre se mettra à jour au prochain affichage."});
            continue;
        }

        Consumable consumable = player.getInventory().getConsumable(index);
        const std::string consumableKey = Inventory::consumableItemKey(consumable);

        MenuScreen selectedConsumableScreen = InventoryDisplay::buildSelectedConsumableScreen(
            consumable, selectedGroup.amount,
            player.getInventory().isPinnedItemKey(consumableKey),
            player.getInventory().isLockedItemKey(consumableKey)
        );
        int action = TerminalInterface::askMenuChoiceFromOptions(
            selectedConsumableScreen,
            "Choix invalide. Choisis une action visible pour ce consommable."
        );

        Console::clear();

        if (action == 1)
        {
            showConsumableInspectionScreen(consumable, selectedGroup.amount);
            continue;
        }

        if (action == 3)
        {
            BestiaryMenu::displayObjectEntry(consumable.getName());
            continue;
        }

        if (action == 4)
        {
            player.getInventory().togglePinnedItemKey(consumableKey);
            continue;
        }

        if (action == 5)
        {
            player.getInventory().toggleLockedItemKey(consumableKey);
            continue;
        }

        if (action == 2)
        {
            if (consumable.getType() != ConsumableType::Healing)
            {
                showInventoryNotice(
                    "UTILISATION BLOQUÉE",
                    "inventory.consumable.use.locked",
                    {"Ce consommable demande une cible ou un effet spécial.", "Utilise plutôt l'option Potions du menu de combat."}
                );
                continue;
            }

            if (!confirmLockedInventoryAction(player, consumableKey, consumable.getName(), "utiliser")) continue;

            int hpBefore = player.getHp();
            player.heal(consumable.getHealingAmountForMaxHp(player.getMaxHp()));
            if (inCombat)
            {
                ThreatSystem::markSelfHealingAction(player);
            }

            if (!player.hasInfiniteConsumables())
            {
                player.getInventory().removeConsumable(index);
            }

            showHealingConsumableResultScreen(player, consumable, hpBefore);
            if (inCombat)
            {
                return true;
            }
            continue;
        }

        return false;
    }
}

bool InventorySelection::openMaterials(Player& player)
{
    if (player.getInventory().getMaterials().empty())
    {
        showInventoryNotice(
            "MATÉRIAUX / PLANTES / INFOS",
            "inventory.materials.empty",
            {"Tu n'as aucun matériau, plante ou renseignement dans ton inventaire.", "Les loots, les boutiques et la bibliothèque pourront remplir cette partie."}
        );
        return false;
    }

    constexpr std::size_t itemsPerPage = 12;
    std::size_t pageIndex = 0;

    while (true)
    {
        const std::vector<Material>& materials = player.getInventory().getMaterials();
        std::vector<int> orderedIndices;
        for (int i = 0; i < static_cast<int>(materials.size()); ++i) orderedIndices.push_back(i);
        std::stable_sort(orderedIndices.begin(), orderedIndices.end(), [&](int left, int right) {
            return player.getInventory().isPinnedItemKey(Inventory::materialItemKey(materials[static_cast<std::size_t>(left)]))
                && !player.getInventory().isPinnedItemKey(Inventory::materialItemKey(materials[static_cast<std::size_t>(right)]));
        });
        const std::size_t totalItems = orderedIndices.size();
        const std::size_t totalPages = PagedMenu::pageCount(totalItems, itemsPerPage);

        if (pageIndex >= totalPages)
        {
            pageIndex = totalPages - 1;
        }

        const std::size_t first = PagedMenu::firstIndex(pageIndex, itemsPerPage);
        const std::size_t last = PagedMenu::lastIndexExclusive(totalItems, pageIndex, itemsPerPage);

        MenuScreen screen("MATÉRIAUX / PLANTES / INFOS", "inventory.materials.page");
        screen.addSubtitle(PagedMenu::pageInfoText(pageIndex, totalPages, totalItems));
        screen.addLine("Affichage : " + PagedMenu::rangeText(first, last, totalItems));

        for (std::size_t i = first; i < last; ++i)
        {
            const int inventoryIndex = orderedIndices[i];
            Material material = player.getInventory().getMaterial(inventoryIndex);
            const std::string materialKey = Inventory::materialItemKey(material);
            std::ostringstream label;
            label << inventoryPreferencePrefix(player.getInventory(), materialKey, player.getInventory().isTrackedMaterialId(material.getId()));
            if (player.getInventory().isFavoriteAmmunitionId(material.getId())) label << "[MUNITION FAVORITE] ";
            label << material.getName();

            const bool readableMaterial = material.getCategory() == "Livre" || material.getCategory() == "Renseignement";
            bool materialAlreadyRead = false;
            if (readableMaterial)
            {
                const std::string id = material.getId();
                if (id == "common_goblin_notes") materialAlreadyRead = BestiaryRuntimeProgress::hasBoughtInformation("Gobelin peureux");
                else if (id == "common_wolf_notes") materialAlreadyRead = BestiaryRuntimeProgress::hasBoughtInformation("Loup affamé");
                else if (id == "basic_plant_manual") materialAlreadyRead = BestiaryRuntimeProgress::hasBoughtInformation("Feuille amère de soin");
                else if (id == "class_identity_manual") materialAlreadyRead = BestiaryRuntimeProgress::hasBoughtInformation("Différences de classes");
                else if (id == "biome_field_notes") materialAlreadyRead = BestiaryRuntimeProgress::hasBoughtInformation("Évolution des zones");
                else if (id == "magic_learning_notes") materialAlreadyRead = BestiaryRuntimeProgress::hasBoughtInformation("Supports magiques");
                else if (id == "elemental_weakness_notes") materialAlreadyRead = BestiaryRuntimeProgress::hasBoughtInformation("Résistances et faiblesses");
                else if (id == "special_adventurer_notes") materialAlreadyRead = BestiaryRuntimeProgress::hasBoughtInformation("Groupes spéciaux");
                else if (id == "special_identity_rumors") materialAlreadyRead = BestiaryRuntimeProgress::hasBoughtInformation("Matt (PRO)");
                else if (id == "summoning_notes") materialAlreadyRead = BestiaryRuntimeProgress::hasBoughtInformation("Invocations");
                else if (id == "boss_identity_scrap") materialAlreadyRead = BestiaryRuntimeProgress::hasBoughtInformation("Identité des boss");
                else if (id == "potion_recipe_page") materialAlreadyRead = BestiaryRuntimeProgress::hasBoughtInformation("Recettes de potions simples");
                else if (id == "repair_recipe_page") materialAlreadyRead = BestiaryRuntimeProgress::hasBoughtInformation("Réparation de fortune");
                else if (id == "advanced_monster_notes") materialAlreadyRead = BestiaryRuntimeProgress::hasBoughtInformation("Loots de monstres avancés");
                else if (id == "slime_color_codex") materialAlreadyRead = BestiaryRuntimeProgress::hasBoughtInformation("Codex des slimes colorés");
                else if (id == "monster_family_evolution_notes") materialAlreadyRead = BestiaryRuntimeProgress::hasBoughtInformation("Familles de monstres");
                else if (id == "weapon_training_notes") materialAlreadyRead = BestiaryRuntimeProgress::hasBoughtInformation("Techniques débloquables");
                else if (id == "necromancy_warning") materialAlreadyRead = BestiaryRuntimeProgress::hasBoughtInformation("Nécromancie instable");
                else if (id == "clean_harvest_manual") materialAlreadyRead = BestiaryRuntimeProgress::hasBoughtInformation("Technique passive : récolte propre");
                else if (id == "monster_dissection_guide") materialAlreadyRead = BestiaryRuntimeProgress::hasBoughtInformation("Technique passive : dissection de monstre");
            }

            if (materialAlreadyRead)
            {
                label << " [lu]";
            }

            label << " x" << material.getQuantity();

            if (material.hasSpecialQuality())
            {
                label << " | " << material.getQualityLabel();
            }

            label << " | " << material.getCategory();

            MenuOptionItemData itemData;
            itemData.structured = true;
            itemData.kind = "material";
            itemData.section = "Matériaux";
            itemData.actionType = "select";
            itemData.name = material.getName();
            itemData.quantity = std::to_string(material.getQuantity());
            itemData.detail = material.getCategory();
            itemData.status = materialAlreadyRead ? "Lu" : (material.hasSpecialQuality() ? material.getQualityLabel() : "Qualité normale");
            itemData.price = Money::formatEconomyUnits(material.getValue()) + "/unité";
            itemData.important = material.hasSpecialQuality();

            screen.addOption(
                static_cast<int>(i - first + 1),
                label.str(),
                "",
                true,
                "inventory.material.select",
                itemData
            );
        }

        PagedMenu::addNavigationOptions(screen, pageIndex, totalPages);
        screen.addFooterLine("Sélectionne une entrée affichée.");

        int choice = TerminalInterface::askMenuChoiceFromOptions(
            screen,
            "Choix invalide. Choisis une entrée visible, une page disponible ou 0 pour revenir."
        );
        Console::clear();

        if (choice == 0)
        {
            return false;
        }

        if (choice == 98 && pageIndex > 0)
        {
            --pageIndex;
            continue;
        }

        if (choice == 99 && pageIndex + 1 < totalPages)
        {
            ++pageIndex;
            continue;
        }

        const int visibleCount = static_cast<int>(last - first);
        if (choice < 1 || choice > visibleCount)
        {
            showInventoryNotice("CHOIX REFUSÉ", "inventory.materials.invalid_choice", {"Ce numéro ne correspond à aucune entrée affichée.", "Change de page ou choisis une entrée visible."});
            continue;
        }

        int index = orderedIndices[first + static_cast<std::size_t>(choice - 1)];

        if (!player.getInventory().hasMaterial(index))
        {
            showInventoryNotice("ENTRÉE INTROUVABLE", "inventory.materials.missing", {"Cette entrée n'existe plus dans ton inventaire.", "Le registre se mettra à jour au prochain affichage."});
            continue;
        }

        Material material = player.getInventory().getMaterial(index);
        const std::string materialKey = Inventory::materialItemKey(material);
        MenuScreen selectedMaterialScreen = InventoryDisplay::buildSelectedMaterialScreen(
            material,
            player.getInventory().isPinnedItemKey(materialKey),
            player.getInventory().isLockedItemKey(materialKey),
            player.getInventory().isTrackedMaterialId(material.getId()),
            player.getInventory().isFavoriteAmmunitionId(material.getId())
        );
        int action = TerminalInterface::askMenuChoiceFromOptions(
            selectedMaterialScreen,
            "Choix invalide. Choisis une action visible pour cette entrée."
        );

        Console::clear();

        if (action == 1)
        {
            showMaterialInspectionScreen(material);
            continue;
        }

        if (action == 2)
        {
            BestiaryMenu::displayObjectEntry(material.getName());
            continue;
        }

        if (action == 3)
        {
            displayMaterialUtility(player, material);
            continue;
        }

        if (action == 5)
        {
            player.getInventory().togglePinnedItemKey(materialKey);
            continue;
        }

        if (action == 6)
        {
            player.getInventory().toggleLockedItemKey(materialKey);
            continue;
        }

        if (action == 7)
        {
            player.getInventory().toggleTrackedMaterialId(material.getId());
            continue;
        }

        if (action == 8 && Inventory::isAmmunitionMaterialId(material.getId()))
        {
            player.getInventory().toggleFavoriteAmmunitionId(material.getId());
            continue;
        }

        if (action == 4)
        {
            if (!confirmLockedInventoryAction(player, materialKey, material.getName(), "lire / utiliser")) continue;
            useMaterialIfPossible(player, material);
            continue;
        }

        return false;
    }
}
