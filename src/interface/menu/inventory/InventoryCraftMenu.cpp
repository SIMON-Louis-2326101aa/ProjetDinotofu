// EN: Inventory crafting workshop (InventorySelection::openCraft), recipe catalog, exceptional crafting quality, and direct material crafting.
// FR: Atelier d'artisanat de l'inventaire (InventorySelection::openCraft), catalogue de recettes, qualité exceptionnelle et fabrication directe depuis un matériau.

#include "interface/menu/inventory/InventorySelection.hpp"
#include "interface/menu/inventory/InventoryCraftSupport.hpp"

#include "core/Console.hpp"
#include "economy/shop/DynamicGearAndBlueprintSystem.hpp"
#include "interface/TerminalInterface.hpp"
#include "interface/menu/common/MessageScreen.hpp"
#include "interface/menu/common/PagedMenu.hpp"
#include "interface/menu/inventory/InventoryDisplay.hpp"
#include "interface/menu/inventory/InventoryUtils.hpp"
#include "interface/model/MenuScreen.hpp"
#include "item/Inventory.hpp"
#include "item/armor/Armor.hpp"
#include "item/armor/ArmorCatalog.hpp"
#include "item/consumable/Consumable.hpp"
#include "item/consumable/ConsumableCatalog.hpp"
#include "item/consumable/ConsumableType.hpp"
#include "item/material/MaterialCatalog.hpp"
#include "item/weapon/Weapon.hpp"
#include "item/weapon/WeaponCatalog.hpp"
#include "progression/bestiary/BestiaryRuntimeProgress.hpp"
#include "progression/magic/MagicStudyRules.hpp"
#include "progression/material/MaterialExperimentLog.hpp"
#include "progression/material/MaterialKnowledgeProgress.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <functional>
#include <ostream>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace
{
    using InventoryCraftSupport::confirmLockedInventoryAction;
    using InventoryCraftSupport::showInventoryNotice;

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



    std::string normalizeText(std::string value)
    {
        std::transform(value.begin(), value.end(), value.begin(), [](unsigned char character) {
            return static_cast<char>(std::tolower(character));
        });

        return value;
    }

    bool playerClassIs(const Player& player, const std::string& expectedClass)
    {
        return normalizeText(player.getType()) == normalizeText(expectedClass);
    }

    bool isAlchemist(const Player& player)
    {
        return playerClassIs(player, "Alchimiste");
    }


    using InventoryCraftSupport::isBlacksmith;
    using InventoryCraftSupport::rollPercent;

    bool isArtificer(const Player& player)
    {
        return playerClassIs(player, "Artificier");
    }

    int exceptionalCraftChanceFor(const Player& player, const std::string& craftKind)
    {
        int chance = 12;

        if (craftKind == "consumable" && isAlchemist(player))
        {
            chance += 10;
        }
        else if ((craftKind == "weapon" || craftKind == "armor") && isBlacksmith(player))
        {
            chance += 10;
        }
        else if (craftKind == "tool" && isArtificer(player))
        {
            chance += 10;
        }

        if (isArtificer(player) && craftKind != "consumable")
        {
            chance += 4;
        }

        return std::min(35, chance);
    }



    void showCraftResultScreen(const std::string& recipeName, int crafted, int requested)
    {
        std::vector<std::string> lines;
        lines.push_back("Schéma : " + recipeName);
        lines.push_back("Fabrication(s) réussie(s) : " + std::to_string(crafted) + "/" + std::to_string(requested) + ".");

        if (crafted <= 0)
        {
            lines.push_back("Rien n'a été produit. Les composants ont été vérifiés avant l'essai ou la fabrication s'est arrêtée immédiatement.");
        }
        else
        {
            lines.push_back("Les composants consommés et les objets obtenus sont enregistrés dans l'inventaire.");
            lines.push_back("Le journal d'expérimentation garde la trace de cette fabrication.");
        }

        MessageScreen::show("RÉSUMÉ CRAFT", "inventory.craft.result", lines);
    }




    int alchemistSaveCatalystChance(const Player& player)
    {
        return isAlchemist(player) ? 60 : 0;
    }

    void maybeRestoreAlchemistCatalyst(Player& player, const std::string& catalystId, const std::string& catalystName)
    {
        int saveChance = alchemistSaveCatalystChance(player);

        if (saveChance > 0 && rollPercent(saveChance))
        {
            player.getInventory().addMaterial(MaterialCatalog::createById(catalystId, 1));
            inventoryNotice << "Spécial Alchimiste : tu récupères/économises " << catalystName << " pendant la préparation." << std::endl;
        }
    }



    struct RecipeIngredient
    {
        std::string id;
        int quantity;
    };

    int countExceptionalQualityPointsForId(Player& player, const std::string& id)
    {
        int total = 0;

        for (const Material& material : player.getInventory().getMaterials())
        {
            if (material.getId() == id && material.getQuality() == "exceptional")
            {
                total += material.getQuantity() * material.getQualityCraftWeight();
            }
        }

        return total;
    }

    bool recipeUsesExceptionalMajority(Player& player, const std::vector<RecipeIngredient>& ingredients)
    {
        int requiredNormalQualityPoints = 0;
        int availableExceptionalPoints = 0;

        for (const RecipeIngredient& ingredient : ingredients)
        {
            requiredNormalQualityPoints += ingredient.quantity * 2;
            availableExceptionalPoints += std::min(
                countExceptionalQualityPointsForId(player, ingredient.id),
                ingredient.quantity * 2
            );
        }

        return requiredNormalQualityPoints > 0
            && availableExceptionalPoints * 2 > requiredNormalQualityPoints;
    }

    bool removeExceptionalMaterialPointsFirst(Player& player, const std::string& id, int& requiredPoints)
    {
        for (int i = 0; i < player.getInventory().getMaterialCount() && requiredPoints > 0; ++i)
        {
            if (!player.getInventory().hasMaterial(i))
            {
                continue;
            }

            Material material = player.getInventory().getMaterial(i);

            if (material.getId() != id || material.getQuality() != "exceptional")
            {
                continue;
            }

            int weight = material.getQualityCraftWeight();
            int toRemove = std::min(material.getQuantity(), (requiredPoints + weight - 1) / weight);

            if (toRemove <= 0)
            {
                continue;
            }

            player.getInventory().removeMaterialQuantity(i, toRemove);
            requiredPoints -= toRemove * weight;
            --i;
        }

        return requiredPoints <= 0;
    }

    bool consumeRecipeIngredient(Player& player, const std::string& id, int quantity, bool preferExceptional)
    {
        if (quantity <= 0)
        {
            return true;
        }

        int requiredPoints = quantity * 2;

        if (player.getInventory().countMaterialQualityPointsById(id) < requiredPoints)
        {
            return false;
        }

        if (preferExceptional)
        {
            removeExceptionalMaterialPointsFirst(player, id, requiredPoints);
        }

        if (requiredPoints <= 0)
        {
            return true;
        }

        int remainingNormalQualityQuantity = (requiredPoints + 1) / 2;
        return player.getInventory().removeMaterialQuantityByIdFlexible(id, remainingNormalQualityQuantity);
    }

    Consumable createExceptionalCraftedConsumable(const Consumable& base)
    {
        if (base.isHealing())
        {
            return Consumable(
                base.getName() + " — particularité stable",
                base.getDescription() + " Une faible particularité issue de matériaux exceptionnels augmente légèrement son effet.",
                base.getValue() + 18,
                ConsumableType::Healing,
                base.getPower() + 8
            );
        }

        if (base.isDamage())
        {
            return Consumable(
                base.getName() + " — particularité agressive",
                base.getDescription() + " Une faible particularité issue de matériaux exceptionnels augmente légèrement son effet.",
                base.getValue() + 20,
                ConsumableType::Damage,
                base.getPower() + 6
            );
        }

        return base;
    }

    void addCraftedConsumableWithExceptionalChance(Player& player, const Consumable& base, bool exceptionalMajority)
    {
        int chance = exceptionalCraftChanceFor(player, "consumable");

        if (exceptionalMajority && rollPercent(chance))
        {
            Consumable special = createExceptionalCraftedConsumable(base);
            player.getInventory().addConsumable(special);
            inventoryNotice << "Matériaux exceptionnels majoritaires : la fabrication ajoute une faible particularité à l'objet créé." << std::endl;
            inventoryNotice << "Chance appliquée : " << chance << "% grâce à la qualité et au métier." << std::endl;
            return;
        }

        player.getInventory().addConsumable(base);
    }

    Weapon createExceptionalCraftedWeapon(const Weapon& base)
    {
        return Weapon(
            base.getName() + " — particularité précise",
            base.getDescription() + " Une faible particularité née de matériaux exceptionnels rend l'équilibre légèrement meilleur.",
            base.getValue() + 35,
            base.getType(),
            base.getMinDamageBonus() + 1,
            base.getMaxDamageBonus() + 2,
            base.getCriticalBonus() + 1,
            base.getMaxDurability() < 0 ? base.getMaxDurability() : base.getMaxDurability() + 8
        );
    }

    Armor createExceptionalCraftedArmor(const Armor& base)
    {
        return Armor(
            base.getName() + " — particularité renforcée",
            base.getDescription() + " Une faible particularité née de matériaux exceptionnels stabilise mieux les protections.",
            base.getValue() + 40,
            base.getType(),
            base.getMaxHpBonus() + 6,
            base.getDamageReduction() + 1,
            base.getMaxDurability() < 0 ? base.getMaxDurability() : base.getMaxDurability() + 10
        );
    }

    void addCraftedWeaponWithExceptionalChance(Player& player, const Weapon& base, bool exceptionalMajority)
    {
        int chance = exceptionalCraftChanceFor(player, "weapon");

        if (exceptionalMajority && rollPercent(chance))
        {
            player.getInventory().addWeapon(createExceptionalCraftedWeapon(base));
            inventoryNotice << "Matériaux exceptionnels majoritaires : l'arme gagne une faible particularité." << std::endl;
            inventoryNotice << "Chance appliquée : " << chance << "% grâce à la qualité et au métier." << std::endl;
            return;
        }

        player.getInventory().addWeapon(base);
    }

    void addCraftedArmorWithExceptionalChance(Player& player, const Armor& base, bool exceptionalMajority)
    {
        int chance = exceptionalCraftChanceFor(player, "armor");

        if (exceptionalMajority && rollPercent(chance))
        {
            player.getInventory().addArmor(createExceptionalCraftedArmor(base));
            inventoryNotice << "Matériaux exceptionnels majoritaires : l'armure gagne une faible particularité." << std::endl;
            inventoryNotice << "Chance appliquée : " << chance << "% grâce à la qualité et au métier." << std::endl;
            return;
        }

        player.getInventory().addArmor(base);
    }

    bool hasRecipeIngredients(Player& player, const std::string& id, int quantity)
    {
        return player.getInventory().countMaterialQualityPointsById(id) >= quantity * 2;
    }

    bool consumeRecipeIngredient(Player& player, const std::string& id, int quantity)
    {
        return consumeRecipeIngredient(player, id, quantity, false);
    }

    bool consumeRecipeIngredients(Player& player, const std::vector<RecipeIngredient>& ingredients, const std::string& recipeName)
    {
        for (const RecipeIngredient& ingredient : ingredients)
        {
            if (!hasRecipeIngredients(player, ingredient.id, ingredient.quantity))
            {
                inventoryNotice << "Il manque des composants pour : " << recipeName << "." << std::endl << std::endl;
                return false;
            }
        }

        bool exceptionalMajority = recipeUsesExceptionalMajority(player, ingredients);
        for (const RecipeIngredient& ingredient : ingredients)
        {
            consumeRecipeIngredient(player, ingredient.id, ingredient.quantity, exceptionalMajority);
        }
        return true;
    }

    bool craftBasicHealingPotion(Player& player)
    {
        if (!hasRecipeIngredients(player, "bitter_healing_leaf", 2)
            || !hasRecipeIngredients(player, "slime_residue", 1))
        {
            inventoryNotice << "Recette incomplète : il faut 2 Feuilles amères de soin et 1 Résidu de slime." << std::endl;
            inventoryNotice << std::endl;
            return false;
        }

        std::vector<RecipeIngredient> ingredients = {{"bitter_healing_leaf", 2}, {"slime_residue", 1}};
        bool exceptionalMajority = recipeUsesExceptionalMajority(player, ingredients);
        consumeRecipeIngredient(player, "bitter_healing_leaf", 2, exceptionalMajority);
        consumeRecipeIngredient(player, "slime_residue", 1, exceptionalMajority);
        addCraftedConsumableWithExceptionalChance(player, ConsumableCatalog::createBasicHealingPotion(), exceptionalMajority);
        maybeRestoreAlchemistCatalyst(player, "slime_residue", "le résidu de slime");

        inventoryNotice << "Tu écrases les feuilles, stabilises le mélange avec le résidu de slime," << std::endl;
        inventoryNotice << "et obtiens une Potion de soin." << std::endl;
        inventoryNotice << std::endl;
        return true;
    }

    bool craftReinforcedHealingPotion(Player& player)
    {
        if (!hasRecipeIngredients(player, "mountain_blue_flower", 1)
            || !hasRecipeIngredients(player, "arcane_dust", 1))
        {
            inventoryNotice << "Recette incomplète : il faut 1 Fleur bleue de montagne et 1 Poussière arcanique." << std::endl;
            inventoryNotice << std::endl;
            return false;
        }

        std::vector<RecipeIngredient> ingredients = {{"mountain_blue_flower", 1}, {"arcane_dust", 1}};
        bool exceptionalMajority = recipeUsesExceptionalMajority(player, ingredients);
        consumeRecipeIngredient(player, "mountain_blue_flower", 1, exceptionalMajority);
        consumeRecipeIngredient(player, "arcane_dust", 1, exceptionalMajority);
        addCraftedConsumableWithExceptionalChance(player, ConsumableCatalog::createReinforcedHealingPotion(), exceptionalMajority);
        maybeRestoreAlchemistCatalyst(player, "arcane_dust", "la poussière arcanique");

        inventoryNotice << "La fleur bleue absorbe la poussière arcanique sans se briser." << std::endl;
        inventoryNotice << "Tu obtiens une Potion de soin renforcée." << std::endl;
        inventoryNotice << std::endl;
        return true;
    }


    bool craftAntidotePotion(Player& player)
    {
        if (!consumeRecipeIngredients(player, {{"slime_residue", 1}, {"bitter_healing_leaf", 1}}, "Antidote simple")) return false;
        addCraftedConsumableWithExceptionalChance(player, ConsumableCatalog::createAntidotePotion(), false);
        maybeRestoreAlchemistCatalyst(player, "slime_residue", "le résidu de slime");
        inventoryNotice << "Tu filtres le résidu et obtiens un Antidote simple contre les poisons faibles." << std::endl << std::endl;
        return true;
    }

    bool craftBurnSalvePotion(Player& player)
    {
        if (!consumeRecipeIngredients(player, {{"bitter_healing_leaf", 1}, {"slime_residue", 1}, {"arcane_dust", 1}}, "Baume anti-brûlure")) return false;
        addCraftedConsumableWithExceptionalChance(player, ConsumableCatalog::createBurnSalvePotion(), false);
        maybeRestoreAlchemistCatalyst(player, "arcane_dust", "la poussière arcanique");
        inventoryNotice << "Tu obtiens un Baume anti-brûlure, assez stable pour stopper une brûlure faible." << std::endl << std::endl;
        return true;
    }

    bool craftFrostResistancePotion(Player& player)
    {
        if (!consumeRecipeIngredients(player, {{"mountain_blue_flower", 1}, {"slime_residue", 1}}, "Potion tiède anti-givre")) return false;
        addCraftedConsumableWithExceptionalChance(player, ConsumableCatalog::createFrostResistancePotion(), false);
        maybeRestoreAlchemistCatalyst(player, "slime_residue", "le résidu de slime");
        inventoryNotice << "Tu obtiens une Potion tiède anti-givre, utile contre les ralentissements froids." << std::endl << std::endl;
        return true;
    }

    bool craftShockResistancePotion(Player& player)
    {
        if (!consumeRecipeIngredients(player, {{"rusted_metal_fragment", 1}, {"arcane_dust", 1}, {"slime_residue", 1}}, "Potion isolante")) return false;
        addCraftedConsumableWithExceptionalChance(player, ConsumableCatalog::createShockResistancePotion(), false);
        maybeRestoreAlchemistCatalyst(player, "arcane_dust", "la poussière arcanique");
        inventoryNotice << "Tu obtiens une Potion isolante, pensée pour couper les décharges avant le prochain geste raté." << std::endl << std::endl;
        return true;
    }

    bool craftDamagePotion(Player& player)
    {
        if (!hasRecipeIngredients(player, "wolf_fang", 1)
            || !hasRecipeIngredients(player, "arcane_dust", 1))
        {
            inventoryNotice << "Recette incomplète : il faut 1 Croc de loup et 1 Poussière arcanique." << std::endl;
            inventoryNotice << std::endl;
            return false;
        }

        std::vector<RecipeIngredient> ingredients = {{"wolf_fang", 1}, {"arcane_dust", 1}};
        bool exceptionalMajority = recipeUsesExceptionalMajority(player, ingredients);
        consumeRecipeIngredient(player, "wolf_fang", 1, exceptionalMajority);
        consumeRecipeIngredient(player, "arcane_dust", 1, exceptionalMajority);
        addCraftedConsumableWithExceptionalChance(player, ConsumableCatalog::createBasicDamagePotion(), exceptionalMajority);
        maybeRestoreAlchemistCatalyst(player, "arcane_dust", "la poussière arcanique");

        inventoryNotice << "Le croc garde une agressivité étrange une fois broyé." << std::endl;
        inventoryNotice << "Tu obtiens une Potion de rage." << std::endl;
        inventoryNotice << std::endl;
        return true;
    }

    bool craftReinforcedDamagePotion(Player& player)
    {
        if (!hasRecipeIngredients(player, "wolf_fang", 2)
            || !hasRecipeIngredients(player, "cracked_bone", 1)
            || !hasRecipeIngredients(player, "arcane_dust", 1))
        {
            inventoryNotice << "Recette incomplète : il faut 2 Crocs de loup, 1 Os fissuré et 1 Poussière arcanique." << std::endl;
            inventoryNotice << std::endl;
            return false;
        }

        std::vector<RecipeIngredient> ingredients = {{"wolf_fang", 2}, {"cracked_bone", 1}, {"arcane_dust", 1}};
        bool exceptionalMajority = recipeUsesExceptionalMajority(player, ingredients);
        consumeRecipeIngredient(player, "wolf_fang", 2, exceptionalMajority);
        consumeRecipeIngredient(player, "cracked_bone", 1, exceptionalMajority);
        consumeRecipeIngredient(player, "arcane_dust", 1, exceptionalMajority);
        addCraftedConsumableWithExceptionalChance(player, ConsumableCatalog::createReinforcedDamagePotion(), exceptionalMajority);
        maybeRestoreAlchemistCatalyst(player, "arcane_dust", "la poussière arcanique");

        inventoryNotice << "L'os fissuré absorbe la rage du croc et la poussière arcanique la stabilise à peine." << std::endl;
        inventoryNotice << "Tu obtiens une Potion de rage supérieure." << std::endl;
        inventoryNotice << std::endl;
        return true;
    }

    bool craftKitsuneHealingPotion(Player& player)
    {
        if (!hasRecipeIngredients(player, "kitsune_ember", 1)
            || !hasRecipeIngredients(player, "mountain_blue_flower", 1)
            || !hasRecipeIngredients(player, "slime_residue", 1))
        {
            inventoryNotice << "Recette incomplète : il faut 1 Braise kitsune, 1 Fleur bleue de montagne et 1 Résidu de slime." << std::endl;
            inventoryNotice << std::endl;
            return false;
        }

        std::vector<RecipeIngredient> ingredients = {{"kitsune_ember", 1}, {"mountain_blue_flower", 1}, {"slime_residue", 1}};
        bool exceptionalMajority = recipeUsesExceptionalMajority(player, ingredients);
        consumeRecipeIngredient(player, "kitsune_ember", 1, exceptionalMajority);
        consumeRecipeIngredient(player, "mountain_blue_flower", 1, exceptionalMajority);
        consumeRecipeIngredient(player, "slime_residue", 1, exceptionalMajority);
        addCraftedConsumableWithExceptionalChance(player, ConsumableCatalog::createReinforcedHealingPotion(), exceptionalMajority);
        maybeRestoreAlchemistCatalyst(player, "slime_residue", "le résidu de slime");

        inventoryNotice << "La braise kitsune réchauffe la fleur sans la brûler." << std::endl;
        inventoryNotice << "Tu obtiens une Potion de soin renforcée." << std::endl;
        inventoryNotice << std::endl;
        return true;
    }

    bool craftUnstableRagePotion(Player& player)
    {
        if (!hasRecipeIngredients(player, "unstable_core", 1)
            || !hasRecipeIngredients(player, "wolf_fang", 1)
            || !hasRecipeIngredients(player, "arcane_dust", 1))
        {
            inventoryNotice << "Recette incomplète : il faut 1 Noyau instable, 1 Croc de loup et 1 Poussière arcanique." << std::endl;
            inventoryNotice << std::endl;
            return false;
        }

        std::vector<RecipeIngredient> ingredients = {{"unstable_core", 1}, {"wolf_fang", 1}, {"arcane_dust", 1}};
        bool exceptionalMajority = recipeUsesExceptionalMajority(player, ingredients);
        consumeRecipeIngredient(player, "unstable_core", 1, exceptionalMajority);
        consumeRecipeIngredient(player, "wolf_fang", 1, exceptionalMajority);
        consumeRecipeIngredient(player, "arcane_dust", 1, exceptionalMajority);
        addCraftedConsumableWithExceptionalChance(player, ConsumableCatalog::createReinforcedDamagePotion(), exceptionalMajority);
        maybeRestoreAlchemistCatalyst(player, "arcane_dust", "la poussière arcanique");

        inventoryNotice << "Le noyau instable pulse une dernière fois avant d'être scellé." << std::endl;
        inventoryNotice << "Tu obtiens une Potion de rage supérieure." << std::endl;
        inventoryNotice << std::endl;
        return true;
    }

    bool craftRepairKit(Player& player)
    {
        if (!hasRecipeIngredients(player, "rusted_metal_fragment", 2)
            || !hasRecipeIngredients(player, "worn_leather_piece", 1)
            || !hasRecipeIngredients(player, "slime_residue", 1))
        {
            inventoryNotice << "Recette incomplète : il faut 2 Fragments de métal rouillé, 1 Morceau de cuir abîmé et 1 Résidu de slime." << std::endl;
            inventoryNotice << std::endl;
            return false;
        }

        consumeRecipeIngredient(player, "rusted_metal_fragment", 2);
        consumeRecipeIngredient(player, "worn_leather_piece", 1);
        consumeRecipeIngredient(player, "slime_residue", 1);
        player.getInventory().addMaterial(MaterialCatalog::createWeakRepairKit());

        inventoryNotice << "Tu relies le cuir, coinces les fragments métalliques et utilises le slime comme liant." << std::endl;
        inventoryNotice << "Tu obtiens un Kit de réparation faible. Sa durabilité est limitée." << std::endl;
        inventoryNotice << std::endl;
        return true;
    }

    bool craftMediumRepairKit(Player& player)
    {
        if (!hasRecipeIngredients(player, "weak_repair_kit", 1)
            || !hasRecipeIngredients(player, "rusted_metal_fragment", 3)
            || !hasRecipeIngredients(player, "worn_leather_piece", 1)
            || !hasRecipeIngredients(player, "arcane_dust", 1))
        {
            inventoryNotice << "Recette incomplète : il faut 1 Kit faible intact, 3 Fragments de métal rouillé, 1 Morceau de cuir abîmé et 1 Poussière arcanique." << std::endl;
            inventoryNotice << std::endl;
            return false;
        }

        consumeRecipeIngredient(player, "weak_repair_kit", 1);
        consumeRecipeIngredient(player, "rusted_metal_fragment", 3);
        consumeRecipeIngredient(player, "worn_leather_piece", 1);
        consumeRecipeIngredient(player, "arcane_dust", 1);
        player.getInventory().addMaterial(MaterialCatalog::createMediumRepairKit());

        inventoryNotice << "La poussière arcanique stabilise les plaques de réparation." << std::endl;
        inventoryNotice << "Tu obtiens un Kit de réparation moyen." << std::endl;
        inventoryNotice << std::endl;
        return true;
    }

    bool craftBigRepairKit(Player& player)
    {
        if (!hasRecipeIngredients(player, "medium_repair_kit", 1)
            || !hasRecipeIngredients(player, "rusted_metal_fragment", 5)
            || !hasRecipeIngredients(player, "worn_leather_piece", 3)
            || !hasRecipeIngredients(player, "arcane_dust", 2))
        {
            inventoryNotice << "Recette incomplète : il faut 1 Kit moyen intact, 5 Fragments de métal rouillé, 3 Morceaux de cuir abîmé et 2 Poussières arcaniques." << std::endl;
            inventoryNotice << std::endl;
            return false;
        }

        consumeRecipeIngredient(player, "medium_repair_kit", 1);
        consumeRecipeIngredient(player, "rusted_metal_fragment", 5);
        consumeRecipeIngredient(player, "worn_leather_piece", 3);
        consumeRecipeIngredient(player, "arcane_dust", 2);
        player.getInventory().addMaterial(MaterialCatalog::createBigRepairKit());

        inventoryNotice << "Tu renforces les attaches et solidifies les outils." << std::endl;
        inventoryNotice << "Tu obtiens un Gros kit de réparation." << std::endl;
        inventoryNotice << std::endl;
        return true;
    }

    bool craftTinkererCompleteRepairKit(Player& player)
    {
        if (!hasRecipeIngredients(player, "big_repair_kit", 1)
            || !hasRecipeIngredients(player, "rusted_metal_fragment", 8)
            || !hasRecipeIngredients(player, "worn_leather_piece", 5)
            || !hasRecipeIngredients(player, "arcane_dust", 4)
            || !hasRecipeIngredients(player, "slime_residue", 3))
        {
            inventoryNotice << "Recette incomplète : il faut 1 Gros kit intact, 8 Fragments de métal rouillé, 5 Morceaux de cuir abîmé, 4 Poussières arcaniques et 3 Résidus de slime." << std::endl;
            inventoryNotice << std::endl;
            return false;
        }

        consumeRecipeIngredient(player, "big_repair_kit", 1);
        consumeRecipeIngredient(player, "rusted_metal_fragment", 8);
        consumeRecipeIngredient(player, "worn_leather_piece", 5);
        consumeRecipeIngredient(player, "arcane_dust", 4);
        consumeRecipeIngredient(player, "slime_residue", 3);
        player.getInventory().addMaterial(MaterialCatalog::createTinkererCompleteRepairKit());

        inventoryNotice << "Tu assembles une vraie trousse presque complète." << std::endl;
        inventoryNotice << "Tu obtiens un Kit complet du bricoleur." << std::endl;
        inventoryNotice << std::endl;
        return true;
    }

    bool craftFieldArmorPatch(Player& player)
    {
        if (!hasRecipeIngredients(player, "beast_hide", 1)
            || !hasRecipeIngredients(player, "worn_leather_piece", 2)
            || !hasRecipeIngredients(player, "slime_residue", 1))
        {
            inventoryNotice << "Recette incomplète : il faut 1 Peau de bête robuste, 2 Morceaux de cuir abîmé et 1 Résidu de slime." << std::endl;
            inventoryNotice << std::endl;
            return false;
        }

        consumeRecipeIngredient(player, "beast_hide", 1);
        consumeRecipeIngredient(player, "worn_leather_piece", 2);
        consumeRecipeIngredient(player, "slime_residue", 1);
        player.getInventory().addMaterial(MaterialCatalog::createMediumRepairKit());

        inventoryNotice << "Tu transformes la peau robuste en plaques de rafistolage renforcées." << std::endl;
        inventoryNotice << "Tu obtiens un Kit de réparation moyen." << std::endl;
        inventoryNotice << std::endl;
        return true;
    }

    bool craftRecoveryBlade(Player& player)
    {
        if (!hasRecipeIngredients(player, "rusted_metal_fragment", 4)
            || !hasRecipeIngredients(player, "worn_leather_piece", 1)
            || !hasRecipeIngredients(player, "arcane_dust", 1))
        {
            inventoryNotice << "Recette incomplète : il faut 4 Fragments de métal rouillé, 1 Morceau de cuir abîmé et 1 Poussière arcanique." << std::endl;
            inventoryNotice << std::endl;
            return false;
        }

        std::vector<RecipeIngredient> ingredients = {{"rusted_metal_fragment", 4}, {"worn_leather_piece", 1}, {"arcane_dust", 1}};
        bool exceptionalMajority = recipeUsesExceptionalMajority(player, ingredients);

        consumeRecipeIngredient(player, "rusted_metal_fragment", 4, exceptionalMajority);
        consumeRecipeIngredient(player, "worn_leather_piece", 1, exceptionalMajority);
        consumeRecipeIngredient(player, "arcane_dust", 1, exceptionalMajority);

        Weapon blade(
            "Lame de récupération",
            "Une lame assemblée avec des matériaux récupérés. Pas noble, mais plus fiable qu'une rouille abandonnée.",
            65,
            WeaponType::Sword,
            4,
            8,
            5,
            115
        );

        addCraftedWeaponWithExceptionalChance(player, blade, exceptionalMajority);

        inventoryNotice << "Tu ajustes les fragments et obtiens une Lame de récupération." << std::endl;
        inventoryNotice << std::endl;
        return true;
    }

    bool craftHunterLeatherArmor(Player& player)
    {
        if (!hasRecipeIngredients(player, "beast_hide", 2)
            || !hasRecipeIngredients(player, "worn_leather_piece", 3)
            || !hasRecipeIngredients(player, "slime_residue", 1))
        {
            inventoryNotice << "Recette incomplète : il faut 2 Peaux de bête robustes, 3 Morceaux de cuir abîmé et 1 Résidu de slime." << std::endl;
            inventoryNotice << std::endl;
            return false;
        }

        std::vector<RecipeIngredient> ingredients = {{"beast_hide", 2}, {"worn_leather_piece", 3}, {"slime_residue", 1}};
        bool exceptionalMajority = recipeUsesExceptionalMajority(player, ingredients);

        consumeRecipeIngredient(player, "beast_hide", 2, exceptionalMajority);
        consumeRecipeIngredient(player, "worn_leather_piece", 3, exceptionalMajority);
        consumeRecipeIngredient(player, "slime_residue", 1, exceptionalMajority);

        Armor armor(
            "Armure de chasseur rafistolée",
            "Une armure souple faite pour survivre aux mauvaises rencontres plutôt que briller dans une forge royale.",
            90,
            ArmorType::Leather,
            38,
            4,
            125
        );

        addCraftedArmorWithExceptionalChance(player, armor, exceptionalMajority);

        inventoryNotice << "Tu tends la peau, renforces les coutures et obtiens une Armure de chasseur rafistolée." << std::endl;
        inventoryNotice << std::endl;
        return true;
    }

    bool craftShadowThreadDagger(Player& player)
    {
        std::vector<RecipeIngredient> ingredients = {{"shadow_thread", 2}, {"rusted_metal_fragment", 3}, {"arcane_dust", 1}};

        if (!hasRecipeIngredients(player, "shadow_thread", 2)
            || !hasRecipeIngredients(player, "rusted_metal_fragment", 3)
            || !hasRecipeIngredients(player, "arcane_dust", 1))
        {
            inventoryNotice << "Recette incomplète : il faut 2 Fils d'ombre, 3 Fragments de métal rouillé et 1 Poussière arcanique." << std::endl;
            inventoryNotice << std::endl;
            return false;
        }

        bool exceptionalMajority = recipeUsesExceptionalMajority(player, ingredients);
        consumeRecipeIngredient(player, "shadow_thread", 2, exceptionalMajority);
        consumeRecipeIngredient(player, "rusted_metal_fragment", 3, exceptionalMajority);
        consumeRecipeIngredient(player, "arcane_dust", 1, exceptionalMajority);

        Weapon dagger(
            "Dague cousue d'ombre",
            "Une lame courte retenue par un fil sombre. Elle préfère les gestes précis aux grands coups héroïques.",
            155,
            WeaponType::Dagger,
            6,
            11,
            10,
            105
        );

        addCraftedWeaponWithExceptionalChance(player, dagger, exceptionalMajority);
        inventoryNotice << "Tu tends le fil d'ombre autour de la lame et obtiens une Dague cousue d'ombre." << std::endl;
        inventoryNotice << std::endl;
        return true;
    }

    bool craftFangRecurveBow(Player& player)
    {
        std::vector<RecipeIngredient> ingredients = {{"wolf_fang", 3}, {"beast_hide", 1}, {"worn_leather_piece", 2}};

        if (!hasRecipeIngredients(player, "wolf_fang", 3)
            || !hasRecipeIngredients(player, "beast_hide", 1)
            || !hasRecipeIngredients(player, "worn_leather_piece", 2))
        {
            inventoryNotice << "Recette incomplète : il faut 3 Crocs de loup, 1 Peau de bête robuste et 2 Morceaux de cuir abîmé." << std::endl;
            inventoryNotice << std::endl;
            return false;
        }

        bool exceptionalMajority = recipeUsesExceptionalMajority(player, ingredients);
        consumeRecipeIngredient(player, "wolf_fang", 3, exceptionalMajority);
        consumeRecipeIngredient(player, "beast_hide", 1, exceptionalMajority);
        consumeRecipeIngredient(player, "worn_leather_piece", 2, exceptionalMajority);

        Weapon bow(
            "Arc recourbé aux crocs",
            "Un arc léger renforcé par des crocs polis. Il frappe moins fort qu'une hache, mais il reste propre et précis.",
            145,
            WeaponType::Bow,
            5,
            10,
            7,
            115
        );

        addCraftedWeaponWithExceptionalChance(player, bow, exceptionalMajority);
        inventoryNotice << "Tu tends le cuir et fixes les crocs : l'Arc recourbé aux crocs est prêt." << std::endl;
        inventoryNotice << std::endl;
        return true;
    }

    bool craftUnstableStaff(Player& player)
    {
        std::vector<RecipeIngredient> ingredients = {{"unstable_core", 1}, {"arcane_dust", 3}, {"worn_leather_piece", 1}};

        if (!hasRecipeIngredients(player, "unstable_core", 1)
            || !hasRecipeIngredients(player, "arcane_dust", 3)
            || !hasRecipeIngredients(player, "worn_leather_piece", 1))
        {
            inventoryNotice << "Recette incomplète : il faut 1 Noyau instable, 3 Poussières arcaniques et 1 Morceau de cuir abîmé." << std::endl;
            inventoryNotice << std::endl;
            return false;
        }

        bool exceptionalMajority = recipeUsesExceptionalMajority(player, ingredients);
        consumeRecipeIngredient(player, "unstable_core", 1, exceptionalMajority);
        consumeRecipeIngredient(player, "arcane_dust", 3, exceptionalMajority);
        consumeRecipeIngredient(player, "worn_leather_piece", 1, exceptionalMajority);

        Weapon staff(
            "Bâton au noyau instable",
            "Un catalyseur dangereux. Il n'est pas totalement fiable, mais il donne envie aux mages de tenter des choses stupides.",
            210,
            WeaponType::Staff,
            7,
            14,
            6,
            95
        );

        addCraftedWeaponWithExceptionalChance(player, staff, exceptionalMajority);
        inventoryNotice << "Le noyau pulse au bout du bâton. C'est probablement stable. Probablement." << std::endl;
        inventoryNotice << std::endl;
        return true;
    }

    bool craftDraconicPatchArmor(Player& player)
    {
        std::vector<RecipeIngredient> ingredients = {{"draconic_scale_fragment", 2}, {"beast_hide", 2}, {"arcane_dust", 2}};

        if (!hasRecipeIngredients(player, "draconic_scale_fragment", 2)
            || !hasRecipeIngredients(player, "beast_hide", 2)
            || !hasRecipeIngredients(player, "arcane_dust", 2))
        {
            inventoryNotice << "Recette incomplète : il faut 2 Fragments d'écaille draconique, 2 Peaux de bête robustes et 2 Poussières arcaniques." << std::endl;
            inventoryNotice << std::endl;
            return false;
        }

        bool exceptionalMajority = recipeUsesExceptionalMajority(player, ingredients);
        consumeRecipeIngredient(player, "draconic_scale_fragment", 2, exceptionalMajority);
        consumeRecipeIngredient(player, "beast_hide", 2, exceptionalMajority);
        consumeRecipeIngredient(player, "arcane_dust", 2, exceptionalMajority);

        Armor armor(
            "Armure rapiécée d'écailles",
            "Une protection lourde et irrégulière. Chaque écaille semble refuser de céder au premier choc.",
            245,
            ArmorType::Plate,
            62,
            8,
            150
        );

        addCraftedArmorWithExceptionalChance(player, armor, exceptionalMajority);
        inventoryNotice << "Tu fixes les écailles sur une base robuste : l'armure encaisse déjà mieux." << std::endl;
        inventoryNotice << std::endl;
        return true;
    }

    bool craftKitsuneEmberRobe(Player& player)
    {
        std::vector<RecipeIngredient> ingredients = {{"kitsune_ember", 2}, {"mountain_blue_flower", 1}, {"arcane_dust", 2}};

        if (!hasRecipeIngredients(player, "kitsune_ember", 2)
            || !hasRecipeIngredients(player, "mountain_blue_flower", 1)
            || !hasRecipeIngredients(player, "arcane_dust", 2))
        {
            inventoryNotice << "Recette incomplète : il faut 2 Braises kitsune, 1 Fleur bleue de montagne et 2 Poussières arcaniques." << std::endl;
            inventoryNotice << std::endl;
            return false;
        }

        bool exceptionalMajority = recipeUsesExceptionalMajority(player, ingredients);
        consumeRecipeIngredient(player, "kitsune_ember", 2, exceptionalMajority);
        consumeRecipeIngredient(player, "mountain_blue_flower", 1, exceptionalMajority);
        consumeRecipeIngredient(player, "arcane_dust", 2, exceptionalMajority);

        Armor robe(
            "Robe aux braises kitsune",
            "Un vêtement magique plus protecteur qu'il n'en a l'air. Les braises refusent de s'éteindre complètement.",
            230,
            ArmorType::Magical,
            48,
            6,
            110
        );

        addCraftedArmorWithExceptionalChance(player, robe, exceptionalMajority);
        inventoryNotice << "Les braises se calment autour du tissu : la Robe aux braises kitsune est terminée." << std::endl;
        inventoryNotice << std::endl;
        return true;
    }


    // EN: craftSerratedMonsterDagger creates an aggressive dagger from monster components.
    // FR: craftSerratedMonsterDagger fabrique une dague agressive avec des composants de monstre.
    bool craftSerratedMonsterDagger(Player& player)
    {
        std::vector<RecipeIngredient> ingredients = {{"goblin_ear", 2}, {"wolf_fang", 2}, {"rusted_metal_fragment", 2}};

        if (!hasRecipeIngredients(player, "goblin_ear", 2)
            || !hasRecipeIngredients(player, "wolf_fang", 2)
            || !hasRecipeIngredients(player, "rusted_metal_fragment", 2))
        {
            inventoryNotice << "Recette incomplète : il faut 2 Oreilles de gobelin, 2 Crocs de loup et 2 Fragments de métal rouillé." << std::endl;
            inventoryNotice << std::endl;
            return false;
        }

        bool exceptionalMajority = recipeUsesExceptionalMajority(player, ingredients);
        consumeRecipeIngredient(player, "goblin_ear", 2, exceptionalMajority);
        consumeRecipeIngredient(player, "wolf_fang", 2, exceptionalMajority);
        consumeRecipeIngredient(player, "rusted_metal_fragment", 2, exceptionalMajority);

        Weapon dagger(
            "Dague dentelée de traque",
            "Une dague courte faite pour les enchaînements rapides. Les crocs mal polis accrochent la cible.",
            125,
            WeaponType::Dagger,
            5,
            10,
            12,
            100
        );

        addCraftedWeaponWithExceptionalChance(player, dagger, exceptionalMajority);
        inventoryNotice << "Tu ajustes les crocs contre la lame : la Dague dentelée de traque est prête." << std::endl;
        inventoryNotice << std::endl;
        return true;
    }

    // EN: craftStabilizedMageRobe creates a safer magical armor from unstable materials.
    // FR: craftStabilizedMageRobe crée une armure magique plus sûre à partir de matériaux instables.
    bool craftStabilizedMageRobe(Player& player)
    {
        std::vector<RecipeIngredient> ingredients = {{"unstable_core", 1}, {"slime_residue", 2}, {"arcane_dust", 2}, {"worn_leather_piece", 1}};

        if (!hasRecipeIngredients(player, "unstable_core", 1)
            || !hasRecipeIngredients(player, "slime_residue", 2)
            || !hasRecipeIngredients(player, "arcane_dust", 2)
            || !hasRecipeIngredients(player, "worn_leather_piece", 1))
        {
            inventoryNotice << "Recette incomplète : il faut 1 Noyau instable, 2 Résidus de slime, 2 Poussières arcaniques et 1 Morceau de cuir abîmé." << std::endl;
            inventoryNotice << std::endl;
            return false;
        }

        bool exceptionalMajority = recipeUsesExceptionalMajority(player, ingredients);
        consumeRecipeIngredient(player, "unstable_core", 1, exceptionalMajority);
        consumeRecipeIngredient(player, "slime_residue", 2, exceptionalMajority);
        consumeRecipeIngredient(player, "arcane_dust", 2, exceptionalMajority);
        consumeRecipeIngredient(player, "worn_leather_piece", 1, exceptionalMajority);

        Armor robe(
            "Robe stabilisée du laboratoire",
            "Une robe magique dont les coutures absorbent les ratés d'énergie avant qu'ils ne deviennent trop visibles.",
            260,
            ArmorType::Magical,
            55,
            7,
            115
        );

        addCraftedArmorWithExceptionalChance(player, robe, exceptionalMajority);
        inventoryNotice << "Le noyau cesse de vibrer dans les coutures : la Robe stabilisée du laboratoire est terminée." << std::endl;
        inventoryNotice << std::endl;
        return true;
    }

    // EN: craftWeightedOrcHammer creates a heavy weapon for slower physical classes.
    // FR: craftWeightedOrcHammer fabrique une arme lourde adaptée aux classes physiques lentes.
    bool craftWeightedOrcHammer(Player& player)
    {
        std::vector<RecipeIngredient> ingredients = {{"battle_torn_badge", 1}, {"rusted_metal_fragment", 6}, {"beast_hide", 1}, {"cracked_bone", 2}};

        if (!hasRecipeIngredients(player, "battle_torn_badge", 1)
            || !hasRecipeIngredients(player, "rusted_metal_fragment", 6)
            || !hasRecipeIngredients(player, "beast_hide", 1)
            || !hasRecipeIngredients(player, "cracked_bone", 2))
        {
            inventoryNotice << "Recette incomplète : il faut 1 Insigne abîmé, 6 Fragments de métal rouillé, 1 Peau de bête robuste et 2 Os fissurés." << std::endl;
            inventoryNotice << std::endl;
            return false;
        }

        bool exceptionalMajority = recipeUsesExceptionalMajority(player, ingredients);
        consumeRecipeIngredient(player, "battle_torn_badge", 1, exceptionalMajority);
        consumeRecipeIngredient(player, "rusted_metal_fragment", 6, exceptionalMajority);
        consumeRecipeIngredient(player, "beast_hide", 1, exceptionalMajority);
        consumeRecipeIngredient(player, "cracked_bone", 2, exceptionalMajority);

        Weapon hammer(
            "Marteau lesté d'arène",
            "Un marteau lent, malpoli et efficace. Il récompense les combattants qui acceptent de frapper moins souvent mais plus fort.",
            235,
            WeaponType::Hammer,
            9,
            18,
            3,
            135
        );

        addCraftedWeaponWithExceptionalChance(player, hammer, exceptionalMajority);
        inventoryNotice << "Tu serres les plaques autour du manche : le Marteau lesté d'arène est prêt." << std::endl;
        inventoryNotice << std::endl;
        return true;
    }

    bool craftRunicIronBlade(Player& player)
    {
        std::vector<RecipeIngredient> ingredients = {{"runic_iron_shard", 3}, {"rusted_metal_fragment", 4}, {"amber_tempering_oil", 1}, {"arcane_dust", 1}};

        if (!hasRecipeIngredients(player, "runic_iron_shard", 3)
            || !hasRecipeIngredients(player, "rusted_metal_fragment", 4)
            || !hasRecipeIngredients(player, "amber_tempering_oil", 1)
            || !hasRecipeIngredients(player, "arcane_dust", 1))
        {
            inventoryNotice << "Recette incomplète : il faut 3 Éclats de fer runique, 4 Fragments de métal rouillé, 1 Huile de trempe ambrée et 1 Poussière arcanique." << std::endl;
            inventoryNotice << std::endl;
            return false;
        }

        bool exceptionalMajority = recipeUsesExceptionalMajority(player, ingredients);
        consumeRecipeIngredient(player, "runic_iron_shard", 3, exceptionalMajority);
        consumeRecipeIngredient(player, "rusted_metal_fragment", 4, exceptionalMajority);
        consumeRecipeIngredient(player, "amber_tempering_oil", 1, exceptionalMajority);
        consumeRecipeIngredient(player, "arcane_dust", 1, exceptionalMajority);

        addCraftedWeaponWithExceptionalChance(player, WeaponCatalog::createRunicIronBlade(), exceptionalMajority);
        inventoryNotice << "Tu graves une rainure propre dans la lame : la Lame de fer runique est prête." << std::endl;
        inventoryNotice << "Effet actif en combat : brise-garde léger si la cible se protège." << std::endl;
        inventoryNotice << std::endl;
        return true;
    }

    bool craftAmberEdgeDagger(Player& player)
    {
        std::vector<RecipeIngredient> ingredients = {{"amber_tempering_oil", 2}, {"rusted_metal_fragment", 3}, {"shadow_thread", 1}, {"wolf_fang", 1}};

        if (!hasRecipeIngredients(player, "amber_tempering_oil", 2)
            || !hasRecipeIngredients(player, "rusted_metal_fragment", 3)
            || !hasRecipeIngredients(player, "shadow_thread", 1)
            || !hasRecipeIngredients(player, "wolf_fang", 1))
        {
            inventoryNotice << "Recette incomplète : il faut 2 Huiles de trempe ambrée, 3 Fragments de métal rouillé, 1 Fil d'ombre et 1 Croc de loup." << std::endl;
            inventoryNotice << std::endl;
            return false;
        }

        bool exceptionalMajority = recipeUsesExceptionalMajority(player, ingredients);
        consumeRecipeIngredient(player, "amber_tempering_oil", 2, exceptionalMajority);
        consumeRecipeIngredient(player, "rusted_metal_fragment", 3, exceptionalMajority);
        consumeRecipeIngredient(player, "shadow_thread", 1, exceptionalMajority);
        consumeRecipeIngredient(player, "wolf_fang", 1, exceptionalMajority);

        addCraftedWeaponWithExceptionalChance(player, WeaponCatalog::createAmberEdgeDagger(), exceptionalMajority);
        inventoryNotice << "La trempe ambrée accroche le tranchant : la Dague d'ambre vive est prête." << std::endl;
        inventoryNotice << "Effet actif en combat : saignement faible surtout sur cible fragilisée." << std::endl;
        inventoryNotice << std::endl;
        return true;
    }

    bool craftAshenLongbow(Player& player)
    {
        std::vector<RecipeIngredient> ingredients = {{"kitsune_ember", 1}, {"beast_hide", 2}, {"worn_leather_piece", 2}, {"amber_tempering_oil", 1}};

        if (!hasRecipeIngredients(player, "kitsune_ember", 1)
            || !hasRecipeIngredients(player, "beast_hide", 2)
            || !hasRecipeIngredients(player, "worn_leather_piece", 2)
            || !hasRecipeIngredients(player, "amber_tempering_oil", 1))
        {
            inventoryNotice << "Recette incomplète : il faut 1 Braise kitsune, 2 Peaux de bête robustes, 2 Morceaux de cuir abîmé et 1 Huile de trempe ambrée." << std::endl;
            inventoryNotice << std::endl;
            return false;
        }

        bool exceptionalMajority = recipeUsesExceptionalMajority(player, ingredients);
        consumeRecipeIngredient(player, "kitsune_ember", 1, exceptionalMajority);
        consumeRecipeIngredient(player, "beast_hide", 2, exceptionalMajority);
        consumeRecipeIngredient(player, "worn_leather_piece", 2, exceptionalMajority);
        consumeRecipeIngredient(player, "amber_tempering_oil", 1, exceptionalMajority);

        addCraftedWeaponWithExceptionalChance(player, WeaponCatalog::createAshenLongbow(), exceptionalMajority);
        inventoryNotice << "La corde garde une chaleur sèche : l'Arc long cendré est prêt." << std::endl;
        inventoryNotice << "Effet actif en combat : amorce de brûlure, meilleure avec munitions de cendre." << std::endl;
        inventoryNotice << std::endl;
        return true;
    }

    bool craftChannelingScepter(Player& player)
    {
        std::vector<RecipeIngredient> ingredients = {{"runic_iron_shard", 2}, {"arcane_dust", 3}, {"amber_tempering_oil", 1}, {"unstable_core", 1}};

        if (!hasRecipeIngredients(player, "runic_iron_shard", 2)
            || !hasRecipeIngredients(player, "arcane_dust", 3)
            || !hasRecipeIngredients(player, "amber_tempering_oil", 1)
            || !hasRecipeIngredients(player, "unstable_core", 1))
        {
            inventoryNotice << "Recette incomplète : il faut 2 Éclats de fer runique, 3 Poussières arcaniques, 1 Huile de trempe ambrée et 1 Noyau instable." << std::endl;
            inventoryNotice << std::endl;
            return false;
        }

        bool exceptionalMajority = recipeUsesExceptionalMajority(player, ingredients);
        consumeRecipeIngredient(player, "runic_iron_shard", 2, exceptionalMajority);
        consumeRecipeIngredient(player, "arcane_dust", 3, exceptionalMajority);
        consumeRecipeIngredient(player, "amber_tempering_oil", 1, exceptionalMajority);
        consumeRecipeIngredient(player, "unstable_core", 1, exceptionalMajority);

        addCraftedWeaponWithExceptionalChance(player, WeaponCatalog::createChannelingScepter(), exceptionalMajority);
        inventoryNotice << "Le noyau cesse de vibrer contre les runes : le Sceptre canalisateur est prêt." << std::endl;
        inventoryNotice << "Effet actif en combat : stabilisation légère des attaques magiques." << std::endl;
        inventoryNotice << std::endl;
        return true;
    }

    bool craftRunicChainmail(Player& player)
    {
        std::vector<RecipeIngredient> ingredients = {{"runic_iron_shard", 4}, {"rusted_metal_fragment", 5}, {"worn_leather_piece", 2}, {"arcane_dust", 1}};

        if (!hasRecipeIngredients(player, "runic_iron_shard", 4)
            || !hasRecipeIngredients(player, "rusted_metal_fragment", 5)
            || !hasRecipeIngredients(player, "worn_leather_piece", 2)
            || !hasRecipeIngredients(player, "arcane_dust", 1))
        {
            inventoryNotice << "Recette incomplète : il faut 4 Éclats de fer runique, 5 Fragments de métal rouillé, 2 Morceaux de cuir abîmé et 1 Poussière arcanique." << std::endl;
            inventoryNotice << std::endl;
            return false;
        }

        bool exceptionalMajority = recipeUsesExceptionalMajority(player, ingredients);
        consumeRecipeIngredient(player, "runic_iron_shard", 4, exceptionalMajority);
        consumeRecipeIngredient(player, "rusted_metal_fragment", 5, exceptionalMajority);
        consumeRecipeIngredient(player, "worn_leather_piece", 2, exceptionalMajority);
        consumeRecipeIngredient(player, "arcane_dust", 1, exceptionalMajority);

        addCraftedArmorWithExceptionalChance(player, ArmorCatalog::createRunicChainmail(), exceptionalMajority);
        inventoryNotice << "Tu relies les mailles autour de runes simples : la Cotte runique de garde est prête." << std::endl;
        inventoryNotice << "Effet actif en combat : meilleure absorption des chocs faibles." << std::endl;
        inventoryNotice << std::endl;
        return true;
    }

    bool craftShadowThreadCoat(Player& player)
    {
        std::vector<RecipeIngredient> ingredients = {{"shadow_thread", 4}, {"worn_leather_piece", 3}, {"amber_tempering_oil", 1}, {"arcane_dust", 1}};

        if (!hasRecipeIngredients(player, "shadow_thread", 4)
            || !hasRecipeIngredients(player, "worn_leather_piece", 3)
            || !hasRecipeIngredients(player, "amber_tempering_oil", 1)
            || !hasRecipeIngredients(player, "arcane_dust", 1))
        {
            inventoryNotice << "Recette incomplète : il faut 4 Fils d'ombre, 3 Morceaux de cuir abîmé, 1 Huile de trempe ambrée et 1 Poussière arcanique." << std::endl;
            inventoryNotice << std::endl;
            return false;
        }

        bool exceptionalMajority = recipeUsesExceptionalMajority(player, ingredients);
        consumeRecipeIngredient(player, "shadow_thread", 4, exceptionalMajority);
        consumeRecipeIngredient(player, "worn_leather_piece", 3, exceptionalMajority);
        consumeRecipeIngredient(player, "amber_tempering_oil", 1, exceptionalMajority);
        consumeRecipeIngredient(player, "arcane_dust", 1, exceptionalMajority);

        addCraftedArmorWithExceptionalChance(player, ArmorCatalog::createShadowThreadCoat(), exceptionalMajority);
        inventoryNotice << "Les coutures deviennent presque invisibles : le Manteau cousu d'ombre est prêt." << std::endl;
        inventoryNotice << "Effet actif en combat : bon contre coups rapides, moins fiable contre chocs lourds." << std::endl;
        inventoryNotice << std::endl;
        return true;
    }

    bool craftPolishedScaleHarness(Player& player)
    {
        std::vector<RecipeIngredient> ingredients = {{"polished_scale_plate", 4}, {"draconic_scale_fragment", 2}, {"beast_hide", 2}, {"amber_tempering_oil", 1}};

        if (!hasRecipeIngredients(player, "polished_scale_plate", 4)
            || !hasRecipeIngredients(player, "draconic_scale_fragment", 2)
            || !hasRecipeIngredients(player, "beast_hide", 2)
            || !hasRecipeIngredients(player, "amber_tempering_oil", 1))
        {
            inventoryNotice << "Recette incomplète : il faut 4 Plaques d'écailles polies, 2 Fragments d'écaille draconique, 2 Peaux de bête robustes et 1 Huile de trempe ambrée." << std::endl;
            inventoryNotice << std::endl;
            return false;
        }

        bool exceptionalMajority = recipeUsesExceptionalMajority(player, ingredients);
        consumeRecipeIngredient(player, "polished_scale_plate", 4, exceptionalMajority);
        consumeRecipeIngredient(player, "draconic_scale_fragment", 2, exceptionalMajority);
        consumeRecipeIngredient(player, "beast_hide", 2, exceptionalMajority);
        consumeRecipeIngredient(player, "amber_tempering_oil", 1, exceptionalMajority);

        addCraftedArmorWithExceptionalChance(player, ArmorCatalog::createPolishedScaleHarness(), exceptionalMajority);
        inventoryNotice << "Les plaques se superposent sans trop gêner le mouvement : le Harnais d'écailles polies est prêt." << std::endl;
        inventoryNotice << "Effet actif en combat : excellente absorption, mais entretien plus coûteux sur gros impacts." << std::endl;
        inventoryNotice << std::endl;
        return true;
    }

    bool craftPrecisionHarvestTools(Player& player)
    {
        if (!hasRecipeIngredients(player, "rusted_metal_fragment", 3)
            || !hasRecipeIngredients(player, "worn_leather_piece", 2)
            || !hasRecipeIngredients(player, "arcane_dust", 1))
        {
            inventoryNotice << "Recette incomplète : il faut 3 Fragments de métal rouillé, 2 Morceaux de cuir abîmé et 1 Poussière arcanique." << std::endl;
            inventoryNotice << std::endl;
            return false;
        }

        consumeRecipeIngredient(player, "rusted_metal_fragment", 3);
        consumeRecipeIngredient(player, "worn_leather_piece", 2);
        consumeRecipeIngredient(player, "arcane_dust", 1);
        player.getInventory().addMaterial(MaterialCatalog::createPrecisionHarvestTools());

        inventoryNotice << "Tu assembles des outils fins pour récupérer les ressources plus proprement." << std::endl;
        inventoryNotice << std::endl;
        return true;
    }

    bool craftPreservationVials(Player& player)
    {
        if (!hasRecipeIngredients(player, "slime_residue", 2)
            || !hasRecipeIngredients(player, "arcane_dust", 1)
            || !hasRecipeIngredients(player, "mountain_blue_flower", 1))
        {
            inventoryNotice << "Recette incomplète : il faut 2 Résidus de slime, 1 Poussière arcanique et 1 Fleur bleue de montagne." << std::endl;
            inventoryNotice << std::endl;
            return false;
        }

        consumeRecipeIngredient(player, "slime_residue", 2);
        consumeRecipeIngredient(player, "arcane_dust", 1);
        consumeRecipeIngredient(player, "mountain_blue_flower", 1);
        player.getInventory().addMaterial(MaterialCatalog::createPreservationVials());

        inventoryNotice << "Tu obtiens des Fioles de conservation pour préserver les composants fragiles." << std::endl;
        inventoryNotice << std::endl;
        return true;
    }

    bool craftMonsterDissectionGuide(Player& player)
    {
        if (!hasRecipeIngredients(player, "goblin_ear", 2)
            || !hasRecipeIngredients(player, "wolf_fang", 2)
            || !hasRecipeIngredients(player, "battle_torn_badge", 1))
        {
            inventoryNotice << "Recette incomplète : il faut 2 Oreilles de gobelin, 2 Crocs de loup et 1 Insigne abîmé d'aventurier." << std::endl;
            inventoryNotice << std::endl;
            return false;
        }

        consumeRecipeIngredient(player, "goblin_ear", 2);
        consumeRecipeIngredient(player, "wolf_fang", 2);
        consumeRecipeIngredient(player, "battle_torn_badge", 1);
        player.getInventory().addMaterial(MaterialCatalog::createMonsterDissectionGuide());

        inventoryNotice << "Tu compares plusieurs restes de combat et rédiges une vraie méthode de dissection." << std::endl;
        inventoryNotice << std::endl;
        return true;
    }



    bool craftBarbedArrows(Player& player)
    {
        if (!consumeRecipeIngredients(player, {{"wolf_fang", 1}, {"worn_leather_piece", 1}}, "Flèches barbelées")) return false;
        player.getInventory().addMaterial(MaterialCatalog::createById("barbed_arrows", 8));
        MaterialExperimentLog::recordCraft("Flèches barbelées", 8);
        inventoryNotice << "Tu fabriques 8 flèches barbelées. Elles peuvent maintenant provoquer du saignement sur une attaque réussie." << std::endl << std::endl;
        return true;
    }

    bool craftPiercingBolts(Player& player)
    {
        if (!consumeRecipeIngredients(player, {{"rusted_metal_fragment", 2}, {"arcane_dust", 1}}, "Carreaux perforants")) return false;
        player.getInventory().addMaterial(MaterialCatalog::createById("piercing_bolts", 6));
        MaterialExperimentLog::recordCraft("Carreaux perforants", 6);
        inventoryNotice << "Tu fabriques 6 carreaux perforants. C'est cher, mais pensé pour les cibles solides." << std::endl << std::endl;
        return true;
    }

    bool craftBalancedThrowingKnives(Player& player)
    {
        if (!consumeRecipeIngredients(player, {{"rusted_metal_fragment", 2}, {"worn_leather_piece", 1}}, "Couteaux de lancer équilibrés")) return false;
        player.getInventory().addMaterial(MaterialCatalog::createById("balanced_throwing_knives", 5));
        MaterialExperimentLog::recordCraft("Couteaux de lancer équilibrés", 5);
        inventoryNotice << "Tu fabriques 5 couteaux de lancer équilibrés. Les classes mobiles devraient mieux les rentabiliser." << std::endl << std::endl;
        return true;
    }

    bool craftAshArrows(Player& player)
    {
        if (!consumeRecipeIngredients(player, {{"training_arrows", 6}, {"arcane_dust", 1}}, "Flèches de cendre")) return false;
        player.getInventory().addMaterial(MaterialCatalog::createById("ash_arrows", 6));
        MaterialExperimentLog::recordCraft("Flèches de cendre", 6);
        inventoryNotice << "Tu transformes 6 flèches en flèches de cendre. Elles peuvent maintenant accrocher une brûlure faible sur une attaque réussie." << std::endl << std::endl;
        return true;
    }

    bool craftFrozenBolts(Player& player)
    {
        if (!consumeRecipeIngredients(player, {{"training_bolts", 5}, {"mountain_blue_flower", 1}}, "Carreaux givrés")) return false;
        player.getInventory().addMaterial(MaterialCatalog::createById("frozen_bolts", 5));
        MaterialExperimentLog::recordCraft("Carreaux givrés", 5);
        inventoryNotice << "Tu fabriques 5 carreaux givrés. Ils peuvent maintenant ralentir une cible avec du givre." << std::endl << std::endl;
        return true;
    }

    bool craftConductiveKnives(Player& player)
    {
        if (!consumeRecipeIngredients(player, {{"training_throwing_knives", 5}, {"rusted_metal_fragment", 2}, {"arcane_dust", 1}}, "Couteaux conducteurs")) return false;
        player.getInventory().addMaterial(MaterialCatalog::createById("conductive_knives", 5));
        MaterialExperimentLog::recordCraft("Couteaux conducteurs", 5);
        inventoryNotice << "Tu fabriques 5 couteaux conducteurs. Ils peuvent maintenant infliger un choc, surtout contre l'équipement métallique." << std::endl << std::endl;
        return true;
    }

    bool craftVenomArrows(Player& player)
    {
        if (!consumeRecipeIngredients(player, {{"training_arrows", 6}, {"slime_residue", 1}, {"goblin_ear", 1}}, "Flèches enduites de venin")) return false;
        player.getInventory().addMaterial(MaterialCatalog::createById("venom_arrows", 6));
        MaterialExperimentLog::recordCraft("Flèches enduites de venin", 6);
        inventoryNotice << "Tu fabriques 6 flèches enduites de venin. Elles sont sales, pas nobles, mais efficaces si le tir blesse vraiment." << std::endl << std::endl;
        return true;
    }

    bool craftShockBolts(Player& player)
    {
        if (!consumeRecipeIngredients(player, {{"training_bolts", 5}, {"rusted_metal_fragment", 3}, {"arcane_dust", 2}}, "Carreaux à pointe conductrice")) return false;
        player.getInventory().addMaterial(MaterialCatalog::createById("shock_bolts", 5));
        MaterialExperimentLog::recordCraft("Carreaux à pointe conductrice", 5);
        inventoryNotice << "Tu fabriques 5 carreaux conducteurs. Très utile contre les ennemis équipés de métal." << std::endl << std::endl;
        return true;
    }

    bool craftSmokeKnives(Player& player)
    {
        if (!consumeRecipeIngredients(player, {{"training_throwing_knives", 5}, {"slime_residue", 1}, {"arcane_dust", 1}}, "Couteaux fumigènes")) return false;
        player.getInventory().addMaterial(MaterialCatalog::createById("smoke_knives", 5));
        MaterialExperimentLog::recordCraft("Couteaux fumigènes", 5);
        inventoryNotice << "Tu fabriques 5 couteaux fumigènes. Ce n'est pas magique : le projectile éclate une petite poudre qui gêne l'ennemi." << std::endl << std::endl;
        return true;
    }

    struct CraftRecipe
    {
        std::string name;
        std::string category;
        std::vector<RecipeIngredient> ingredients;
        bool alchemistOnly;
        bool blacksmithHint;
        std::function<bool(Player&)> craft;
    };

    std::string materialNameById(const std::string& id)
    {
        return MaterialCatalog::createById(id, 1).getName();
    }

    bool playerKnowsMaterialId(const Player& player, const std::string& id)
    {
        if (id.empty())
        {
            return false;
        }

        if (player.getInventory().countMaterialById(id) > 0)
        {
            return true;
        }

        return MaterialKnowledgeProgress::knowsMaterialId(id);
    }

    bool recipeIsKnown(const Player& player, const CraftRecipe& recipe)
    {
        if (recipe.ingredients.empty())
        {
            return false;
        }

        for (const RecipeIngredient& ingredient : recipe.ingredients)
        {
            if (!playerKnowsMaterialId(player, ingredient.id))
            {
                return false;
            }
        }

        return true;
    }

    int maxCraftsForRecipe(Player& player, const CraftRecipe& recipe)
    {
        if (!recipeIsKnown(player, recipe))
        {
            return 0;
        }

        if (recipe.alchemistOnly && !isAlchemist(player))
        {
            return 0;
        }

        if (recipe.ingredients.empty())
        {
            return 0;
        }

        int maxCrafts = 999999;

        for (const RecipeIngredient& ingredient : recipe.ingredients)
        {
            int requiredPoints = ingredient.quantity * 2;

            if (requiredPoints <= 0)
            {
                continue;
            }

            int possible = player.getInventory().countMaterialQualityPointsById(ingredient.id) / requiredPoints;
            maxCrafts = std::min(maxCrafts, possible);
        }

        if (maxCrafts == 999999)
        {
            return 0;
        }

        return std::max(0, maxCrafts);
    }

    std::vector<std::string> buildRecipeIngredientLines(Player& player, const CraftRecipe& recipe)
    {
        std::vector<std::string> lines;

        if (!recipeIsKnown(player, recipe))
        {
            lines.push_back("- ????? : tous les composants de cette recette n'ont pas encore été découverts.");
            return lines;
        }

        for (const RecipeIngredient& ingredient : recipe.ingredients)
        {
            int requiredPoints = ingredient.quantity * 2;
            int ownedPoints = player.getInventory().countMaterialQualityPointsById(ingredient.id);
            int ownedEquivalent = ownedPoints / 2;

            std::ostringstream line;
            line << "- " << materialNameById(ingredient.id)
                 << " x" << ingredient.quantity
                 << " (possédé : " << player.getInventory().countMaterialById(ingredient.id)
                 << ", équiv. qualité normale : " << ownedEquivalent
                 << ", points : " << ownedPoints << "/" << requiredPoints
                 << ")";

            lines.push_back(line.str());
        }

        return lines;
    }


    std::vector<CraftRecipe> buildCraftRecipes()
    {
        std::vector<CraftRecipe> recipes;

        recipes.push_back({"Potion de soin", "Potion", {{"bitter_healing_leaf", 2}, {"slime_residue", 1}}, false, false, craftBasicHealingPotion});
        recipes.push_back({"Potion de soin renforcée", "Potion avancée", {{"mountain_blue_flower", 1}, {"arcane_dust", 1}}, true, false, craftReinforcedHealingPotion});
        recipes.push_back({"Antidote simple", "Potion anti-statut", {{"slime_residue", 1}, {"bitter_healing_leaf", 1}}, false, false, craftAntidotePotion});
        recipes.push_back({"Baume anti-brûlure", "Potion anti-statut", {{"bitter_healing_leaf", 1}, {"slime_residue", 1}, {"arcane_dust", 1}}, true, false, craftBurnSalvePotion});
        recipes.push_back({"Potion tiède anti-givre", "Potion anti-statut", {{"mountain_blue_flower", 1}, {"slime_residue", 1}}, false, false, craftFrostResistancePotion});
        recipes.push_back({"Potion isolante", "Potion anti-statut", {{"rusted_metal_fragment", 1}, {"arcane_dust", 1}, {"slime_residue", 1}}, true, false, craftShockResistancePotion});
        recipes.push_back({"Potion de rage", "Potion", {{"wolf_fang", 1}, {"arcane_dust", 1}}, false, false, craftDamagePotion});
        recipes.push_back({"Potion de rage supérieure", "Potion avancée", {{"wolf_fang", 2}, {"cracked_bone", 1}, {"arcane_dust", 1}}, true, false, craftReinforcedDamagePotion});
        recipes.push_back({"Potion kitsune de soin", "Potion avancée", {{"kitsune_ember", 1}, {"mountain_blue_flower", 1}, {"slime_residue", 1}}, true, false, craftKitsuneHealingPotion});
        recipes.push_back({"Potion de rage instable", "Potion avancée", {{"unstable_core", 1}, {"wolf_fang", 2}, {"arcane_dust", 1}}, true, false, craftUnstableRagePotion});

        recipes.push_back({"Kit de réparation faible", "Outil", {{"rusted_metal_fragment", 2}, {"worn_leather_piece", 1}, {"slime_residue", 1}}, false, true, craftRepairKit});
        recipes.push_back({"Kit de réparation moyen", "Outil", {{"weak_repair_kit", 1}, {"rusted_metal_fragment", 3}, {"worn_leather_piece", 1}, {"arcane_dust", 1}}, false, true, craftMediumRepairKit});
        recipes.push_back({"Gros kit de réparation", "Outil", {{"medium_repair_kit", 1}, {"rusted_metal_fragment", 5}, {"worn_leather_piece", 3}, {"arcane_dust", 2}}, false, true, craftBigRepairKit});
        recipes.push_back({"Kit complet du bricoleur", "Outil", {{"big_repair_kit", 1}, {"rusted_metal_fragment", 8}, {"worn_leather_piece", 5}, {"arcane_dust", 4}, {"slime_residue", 3}}, false, true, craftTinkererCompleteRepairKit});
        recipes.push_back({"Kit moyen par rafistolage renforcé", "Outil", {{"beast_hide", 1}, {"worn_leather_piece", 2}, {"slime_residue", 1}}, false, true, craftFieldArmorPatch});

        recipes.push_back({"Lame de récupération", "Arme", {{"rusted_metal_fragment", 4}, {"worn_leather_piece", 1}, {"arcane_dust", 1}}, false, true, craftRecoveryBlade});
        recipes.push_back({"Dague cousue d'ombre", "Arme rare", {{"shadow_thread", 2}, {"rusted_metal_fragment", 3}, {"arcane_dust", 1}}, false, true, craftShadowThreadDagger});
        recipes.push_back({"Arc recourbé aux crocs", "Arme", {{"wolf_fang", 3}, {"beast_hide", 1}, {"worn_leather_piece", 2}}, false, false, craftFangRecurveBow});
        recipes.push_back({"Bâton au noyau instable", "Arme magique", {{"unstable_core", 1}, {"arcane_dust", 3}, {"worn_leather_piece", 1}}, false, false, craftUnstableStaff});
        recipes.push_back({"Armure de chasseur rafistolée", "Armure", {{"beast_hide", 2}, {"worn_leather_piece", 3}, {"slime_residue", 1}}, false, true, craftHunterLeatherArmor});
        recipes.push_back({"Armure rapiécée d'écailles", "Armure rare", {{"draconic_scale_fragment", 2}, {"beast_hide", 2}, {"arcane_dust", 2}}, false, true, craftDraconicPatchArmor});
        recipes.push_back({"Robe aux braises kitsune", "Armure magique", {{"kitsune_ember", 2}, {"mountain_blue_flower", 1}, {"arcane_dust", 2}}, false, false, craftKitsuneEmberRobe});
        recipes.push_back({"Dague dentelée de traque", "Arme rare", {{"goblin_ear", 2}, {"wolf_fang", 2}, {"rusted_metal_fragment", 2}}, false, true, craftSerratedMonsterDagger});
        recipes.push_back({"Robe stabilisée du laboratoire", "Armure magique", {{"unstable_core", 1}, {"slime_residue", 2}, {"arcane_dust", 2}, {"worn_leather_piece", 1}}, false, false, craftStabilizedMageRobe});
        recipes.push_back({"Marteau lesté d'arène", "Arme lourde", {{"battle_torn_badge", 1}, {"rusted_metal_fragment", 6}, {"beast_hide", 1}, {"cracked_bone", 2}}, false, true, craftWeightedOrcHammer});

        recipes.push_back({"Lame de fer runique", "Arme intermédiaire", {{"runic_iron_shard", 3}, {"rusted_metal_fragment", 4}, {"amber_tempering_oil", 1}, {"arcane_dust", 1}}, false, true, craftRunicIronBlade});
        recipes.push_back({"Dague d'ambre vive", "Arme intermédiaire", {{"amber_tempering_oil", 2}, {"rusted_metal_fragment", 3}, {"shadow_thread", 1}, {"wolf_fang", 1}}, false, true, craftAmberEdgeDagger});
        recipes.push_back({"Arc long cendré", "Arme intermédiaire", {{"kitsune_ember", 1}, {"beast_hide", 2}, {"worn_leather_piece", 2}, {"amber_tempering_oil", 1}}, false, true, craftAshenLongbow});
        recipes.push_back({"Sceptre canalisateur", "Arme magique intermédiaire", {{"runic_iron_shard", 2}, {"arcane_dust", 3}, {"amber_tempering_oil", 1}, {"unstable_core", 1}}, false, true, craftChannelingScepter});
        recipes.push_back({"Cotte runique de garde", "Armure intermédiaire", {{"runic_iron_shard", 4}, {"rusted_metal_fragment", 5}, {"worn_leather_piece", 2}, {"arcane_dust", 1}}, false, true, craftRunicChainmail});
        recipes.push_back({"Manteau cousu d'ombre", "Armure furtive", {{"shadow_thread", 4}, {"worn_leather_piece", 3}, {"amber_tempering_oil", 1}, {"arcane_dust", 1}}, false, true, craftShadowThreadCoat});
        recipes.push_back({"Harnais d'écailles polies", "Armure de monstre", {{"polished_scale_plate", 4}, {"draconic_scale_fragment", 2}, {"beast_hide", 2}, {"amber_tempering_oil", 1}}, false, true, craftPolishedScaleHarness});

        recipes.push_back({"Outils de récupération précise", "Outil passif", {{"rusted_metal_fragment", 3}, {"worn_leather_piece", 2}, {"arcane_dust", 1}}, false, false, craftPrecisionHarvestTools});
        recipes.push_back({"Fioles de conservation", "Outil passif", {{"slime_residue", 2}, {"arcane_dust", 1}, {"mountain_blue_flower", 1}}, false, false, craftPreservationVials});
        recipes.push_back({"Technique passive : dissection de monstre", "Livre / technique", {{"goblin_ear", 2}, {"wolf_fang", 2}, {"battle_torn_badge", 1}}, false, false, craftMonsterDissectionGuide});
        recipes.push_back({"Flèches barbelées x8", "Munition", {{"wolf_fang", 1}, {"worn_leather_piece", 1}}, false, false, craftBarbedArrows});
        recipes.push_back({"Carreaux perforants x6", "Munition avancée", {{"rusted_metal_fragment", 2}, {"arcane_dust", 1}}, false, true, craftPiercingBolts});
        recipes.push_back({"Couteaux de lancer équilibrés x5", "Munition", {{"rusted_metal_fragment", 2}, {"worn_leather_piece", 1}}, false, true, craftBalancedThrowingKnives});
        recipes.push_back({"Flèches de cendre x6", "Munition élémentaire", {{"training_arrows", 6}, {"arcane_dust", 1}}, false, false, craftAshArrows});
        recipes.push_back({"Carreaux givrés x5", "Munition élémentaire", {{"training_bolts", 5}, {"mountain_blue_flower", 1}}, false, false, craftFrozenBolts});
        recipes.push_back({"Couteaux conducteurs x5", "Munition élémentaire", {{"training_throwing_knives", 5}, {"rusted_metal_fragment", 2}, {"arcane_dust", 1}}, false, true, craftConductiveKnives});
        recipes.push_back({"Flèches enduites de venin x6", "Munition toxique", {{"training_arrows", 6}, {"slime_residue", 1}, {"goblin_ear", 1}}, false, false, craftVenomArrows});
        recipes.push_back({"Carreaux à pointe conductrice x5", "Munition électrique", {{"training_bolts", 5}, {"rusted_metal_fragment", 3}, {"arcane_dust", 2}}, false, true, craftShockBolts});
        recipes.push_back({"Couteaux fumigènes x5", "Munition utilitaire", {{"training_throwing_knives", 5}, {"slime_residue", 1}, {"arcane_dust", 1}}, false, false, craftSmokeKnives});

        return recipes;
    }


    bool runMaterialCraftAttempt(Player& player, const std::string& recipeName, const std::string& screenId, const std::function<bool(Player&)>& craftAction)
    {
        bool success = false;
        {
            success = craftAction(player);
        }

        MessageScreen::show(
            success ? "EXPÉRIENCE RÉUSSIE" : "EXPÉRIENCE IMPOSSIBLE",
            screenId,
            {
                "Essai : " + recipeName,
                success
                    ? "Le résultat rejoint l'inventaire ou confirme une trace déjà connue dans le registre correspondant."
                    : "Les composants nécessaires ne sont pas réunis, ou la préparation demande une meilleure maîtrise.",
                "Les détails de composants restent consultables dans le menu Craft / schémas."
            }
        );

        return success;
    }

}

namespace InventoryCraftSupport
{
    bool isBlacksmith(const Player& player)
    {
        return playerClassIs(player, "Forgeron");
    }


    bool rollPercent(int percent)
    {
        static std::mt19937 generator(std::random_device{}());
        std::uniform_int_distribution<int> distribution(1, 100);
        return distribution(generator) <= percent;
    }

    bool hasRecipeIngredients(Player& player, const std::string& id, int quantity)
    {
        return ::hasRecipeIngredients(player, id, quantity);
    }

    bool consumeRecipeIngredient(Player& player, const std::string& id, int quantity)
    {
        return ::consumeRecipeIngredient(player, id, quantity);
    }


    bool useMaterialIfPossible(Player& player, const Material& material)
    {
        if (material.getCategory() == "Livre" || material.getCategory() == "Renseignement")
        {
            if (MagicStudyRules::isMagicStudyItem(material.getId()))
            {
                BestiaryRuntimeProgress::unlockCommonInformation(material.getId());
                std::vector<std::string> studyNotes;
                const MagicStudyOutcome outcome = MagicStudyRules::attemptStudy(player, material.getId(), studyNotes);
                studyNotes.insert(studyNotes.begin(), "Entrée : " + material.getName());
                MessageScreen::show(
                    outcome == MagicStudyOutcome::Blocked ? "ÉTUDE INCOMPLÈTE" : "ÉTUDE MAGIQUE",
                    outcome == MagicStudyOutcome::Blocked ? "inventory.material.magic_study.blocked" : "inventory.material.magic_study.result",
                    studyNotes
                );
                return outcome == MagicStudyOutcome::Learned || outcome == MagicStudyOutcome::AlreadyKnown;
            }

            const bool read = readMaterialIfPossible(player, material);
            MessageScreen::show(
                "LECTURE",
                "inventory.material.read.result",
                {
                    "Entrée : " + material.getName(),
                    read ? "Lecture utile confirmée." : "Le contenu est parcouru, puis archivé mentalement.",
                    "Les informations compatibles rejoignent les notes déjà connues du bestiaire de session."
                }
            );
            return read;
        }

        if (isRepairKitId(material.getId()))
        {
            MessageScreen::show(
                "KIT DE RÉPARATION",
                "inventory.material.repair_kit.info",
                {
                    "Ce kit est prêt, mais la réparation se lance depuis l'arme ou l'armure à réparer.",
                    "Chemin conseillé : Inventaire > armes/armures > sélectionner l'équipement > Réparer.",
                    "Durabilité du kit : " + std::to_string(repairKitCurrentDurability(material.getId())) + "/" + std::to_string(repairKitMaxDurability(material.getId()))
                }
            );
            return false;
        }

        if (material.getId() == "bitter_healing_leaf" || material.getId() == "slime_residue")
        {
            MessageScreen::show(
                "PRÉPARATION DE FORTUNE",
                "inventory.material.quick_alchemy.info",
                {
                    isAlchemist(player)
                        ? "Spécial Alchimiste : tu stabilises naturellement la préparation."
                        : "Tu tentes une recette de fortune. Un vrai Alchimiste ferait ça plus naturellement.",
                    "Essai proposé : Potion de soin."
                }
            );
            return runMaterialCraftAttempt(player, "Potion de soin", "inventory.material.quick_alchemy.result", craftBasicHealingPotion);
        }

        if (material.getId() == "mountain_blue_flower")
        {
            if (!isAlchemist(player))
            {
                MessageScreen::show(
                    "RECETTE INSTABLE",
                    "inventory.material.alchemist_locked",
                    {
                        "Cette fleur demande une vraie main d'Alchimiste pour devenir une potion stable.",
                        "[◘ recette avancée réservée à l'Alchimiste]"
                    }
                );
                return false;
            }

            return runMaterialCraftAttempt(player, "Potion de soin renforcée", "inventory.material.mountain_flower.result", craftReinforcedHealingPotion);
        }

        if (material.getId() == "wolf_fang" || material.getId() == "arcane_dust" || material.getId() == "cracked_bone")
        {
            MenuScreen screen("EXPÉRIENCE DE COMPOSANT", "inventory.material.monster_component.choice");
            screen.addLine("Composant : " + material.getName());
            screen.addBackOption("Annuler", "inventory.material.experiment.cancel");
            screen.addOption(1, "Potion de rage simple", "Essai agressif basique.", true, "inventory.material.craft.damage");
            screen.addOption(2, "Potion de soin renforcée", isAlchemist(player) ? "Préparation alchimique avancée." : "[◘ réservé à l'Alchimiste]", isAlchemist(player), "inventory.material.craft.heal_plus");
            screen.addOption(3, "Potion de rage supérieure", isAlchemist(player) ? "Préparation alchimique avancée." : "[◘ réservé à l'Alchimiste]", isAlchemist(player), "inventory.material.craft.damage_plus");
            bool canKit = isBlacksmith(player) || material.getId() == "arcane_dust";
            screen.addOption(4, "Améliorer / renforcer un kit", canKit ? "Ouvre le choix du kit à fabriquer." : "[◘ connaissances de forge insuffisantes]", canKit, "inventory.material.craft.kit_branch");

            int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis une expérience affichée.");
            Console::clear();

            if (choice == 1) return runMaterialCraftAttempt(player, "Potion de rage simple", "inventory.material.damage_potion.result", craftDamagePotion);
            if (choice == 2) return runMaterialCraftAttempt(player, "Potion de soin renforcée", "inventory.material.reinforced_heal.result", craftReinforcedHealingPotion);
            if (choice == 3) return runMaterialCraftAttempt(player, "Potion de rage supérieure", "inventory.material.reinforced_damage.result", craftReinforcedDamagePotion);
            if (choice == 4)
            {
                MenuScreen kitScreen("RENFORCER UN KIT", "inventory.material.kit.choice");
                kitScreen.addBackOption("Annuler", "inventory.material.kit.cancel");
                kitScreen.addOption(1, "Kit moyen (+50%)", "Nécessite un kit faible intact et des composants de forge.", true, "inventory.material.kit.medium");
                kitScreen.addOption(2, "Gros kit (+75%)", "Nécessite un kit moyen intact et plus de matériaux.", true, "inventory.material.kit.big");
                kitScreen.addOption(3, "Kit complet du bricoleur (+95%)", "Nécessite un gros kit intact et beaucoup de composants.", true, "inventory.material.kit.complete");
                int kitChoice = TerminalInterface::askMenuChoiceFromOptions(kitScreen, "Choisis un kit à fabriquer.");
                Console::clear();
                if (kitChoice == 1) return runMaterialCraftAttempt(player, "Kit de réparation moyen", "inventory.material.kit.medium.result", craftMediumRepairKit);
                if (kitChoice == 2) return runMaterialCraftAttempt(player, "Gros kit de réparation", "inventory.material.kit.big.result", craftBigRepairKit);
                if (kitChoice == 3) return runMaterialCraftAttempt(player, "Kit complet du bricoleur", "inventory.material.kit.complete.result", craftTinkererCompleteRepairKit);
            }
            return false;
        }

        if (material.getId() == "kitsune_ember" || material.getId() == "unstable_core")
        {
            if (!isAlchemist(player))
            {
                MessageScreen::show(
                    "COMPOSANT INSTABLE",
                    "inventory.material.unstable.locked",
                    {
                        "Ce composant est trop instable sans vraie maîtrise d'Alchimiste.",
                        "Garde-le pour une recette avancée ou un artisan plus compétent."
                    }
                );
                return false;
            }

            MenuScreen screen("ALCHIMIE AVANCÉE", "inventory.material.advanced_alchemy.choice");
            screen.addLine("Composant : " + material.getName());
            screen.addBackOption("Annuler", "inventory.material.advanced_alchemy.cancel");
            screen.addOption(1, "Potion de soin renforcée à la braise kitsune", "Préparation chaude et fragile.", true, "inventory.material.kitsune_heal");
            screen.addOption(2, "Potion de rage supérieure au noyau instable", "Préparation dangereuse mais puissante.", true, "inventory.material.unstable_rage");
            int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis une expérience affichée.");
            Console::clear();
            if (choice == 1) return runMaterialCraftAttempt(player, "Potion kitsune renforcée", "inventory.material.kitsune_heal.result", craftKitsuneHealingPotion);
            if (choice == 2) return runMaterialCraftAttempt(player, "Potion de rage au noyau instable", "inventory.material.unstable_rage.result", craftUnstableRagePotion);
            return false;
        }

        if (material.getId() == "beast_hide")
        {
            MenuScreen screen("TRAVAIL DE PEAU ROBUSTE", "inventory.material.beast_hide.choice");
            screen.addBackOption("Annuler", "inventory.material.beast_hide.cancel");
            screen.addOption(1, "Kit moyen par rafistolage renforcé", "Transforme la peau en plaques de réparation.", true, "inventory.material.beast_hide.kit");
            screen.addOption(2, "Armure de chasseur rafistolée", "Fabrique une protection souple.", true, "inventory.material.beast_hide.armor");
            int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis une expérience affichée.");
            Console::clear();
            if (choice == 1) return runMaterialCraftAttempt(player, "Kit moyen renforcé", "inventory.material.beast_hide.kit.result", craftFieldArmorPatch);
            if (choice == 2) return runMaterialCraftAttempt(player, "Armure de chasseur rafistolée", "inventory.material.beast_hide.armor.result", craftHunterLeatherArmor);
            return false;
        }

        if (material.getId() == "rusted_metal_fragment" || material.getId() == "worn_leather_piece")
        {
            MenuScreen screen("ARTISANAT DE BASE", "inventory.material.basic_craft.choice");
            screen.addLine("Composant : " + material.getName());
            screen.addBackOption("Annuler", "inventory.material.basic_craft.cancel");
            screen.addOption(1, "Kit de réparation faible", "Outil basique pour réparer jusqu'à 25%.", true, "inventory.material.basic_craft.kit");
            screen.addOption(2, "Lame de récupération", "Arme bricolée mais fiable.", true, "inventory.material.basic_craft.weapon");
            screen.addOption(3, "Armure de chasseur rafistolée", "Protection simple de survie.", true, "inventory.material.basic_craft.armor");
            int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis une expérience affichée.");
            Console::clear();
            if (choice == 1) return runMaterialCraftAttempt(player, "Kit de réparation faible", "inventory.material.basic_craft.kit.result", craftRepairKit);
            if (choice == 2) return runMaterialCraftAttempt(player, "Lame de récupération", "inventory.material.basic_craft.weapon.result", craftRecoveryBlade);
            if (choice == 3) return runMaterialCraftAttempt(player, "Armure de chasseur rafistolée", "inventory.material.basic_craft.armor.result", craftHunterLeatherArmor);
            return false;
        }

        MessageScreen::show(
            "UTILISATION INCERTAINE",
            "inventory.material.use.unknown",
            {
                "Tu manipules " + material.getName() + ", mais tu ne trouves pas comment l'utiliser sans risque.",
                "[rien ne se passe]"
            }
        );
        return false;
    }
}

bool InventorySelection::openCraft(Player& player)
{
    std::size_t pageIndex = 0;
    constexpr std::size_t recipesPerPage = 8;

    while (true)
    {
        const std::vector<CraftRecipe> allRecipes = buildCraftRecipes();
        std::vector<CraftRecipe> recipes;
        int lockedRecipeCount = 0;

        for (const CraftRecipe& recipe : allRecipes)
        {
            if (recipeIsKnown(player, recipe))
            {
                recipes.push_back(recipe);
            }
            else
            {
                lockedRecipeCount++;
            }
        }

        const std::size_t totalItems = recipes.size();
        const std::size_t totalPages = PagedMenu::pageCount(totalItems, recipesPerPage);

        if (recipes.empty())
        {
            MenuScreen emptyScreen("CRAFT / SCHÉMAS", "inventory.craft.empty");
            emptyScreen.addLine("Aucun schéma de base par matériaux découverts n'est encore déverrouillé (" + std::to_string(lockedRecipeCount) + " masqués).");
            emptyScreen.addLine("Tu peux néanmoins ouvrir tes Plans & Artisanat avancé (Potions, Armes & Armures) !");
            emptyScreen.addBackOption("Retour");
            emptyScreen.addOption(
                90,
                "Plans & Artisanat avancé (" + std::to_string(DynamicGearAndBlueprintSystem::knownBlueprintCount(player))
                    + "/" + std::to_string(DynamicGearAndBlueprintSystem::totalBlueprintCount()) + " plans)",
                "Crafter potions %, armes et armures à partir de tes plans achetés ou découverts.",
                true,
                "inventory.craft.blueprints.open"
            );
            const int emptyPick = TerminalInterface::askMenuChoiceFromOptions(emptyScreen, "Choisis une option affichée.");
            Console::clear();
            if (emptyPick == 90)
            {
                DynamicGearAndBlueprintSystem::openBlueprintWorkshopMenu(player);
                continue;
            }
            return false;
        }

        if (pageIndex >= totalPages)
        {
            pageIndex = totalPages - 1;
        }

        const std::size_t first = PagedMenu::firstIndex(pageIndex, recipesPerPage);
        const std::size_t last = PagedMenu::lastIndexExclusive(totalItems, pageIndex, recipesPerPage);

        MenuScreen screen("CRAFT / SCHÉMAS", "inventory.craft.page");
        screen.addSubtitle(PagedMenu::pageInfoText(pageIndex, totalPages, totalItems));
        screen.addLine("Affichage : " + PagedMenu::rangeText(first, last, totalItems));
        screen.addLine("Schémas masqués faute de composants tous connus : " + std::to_string(lockedRecipeCount));

        for (std::size_t i = first; i < last; ++i)
        {
            const CraftRecipe& recipe = recipes[i];
            int maxCrafts = maxCraftsForRecipe(player, recipe);

            std::ostringstream label;
            label << recipe.name << " | " << recipe.category << " | max : " << maxCrafts;

            std::string hint;
            if (recipe.alchemistOnly && !isAlchemist(player))
            {
                hint = "Réservé à l'Alchimiste, mais consultable pour préparer les composants.";
            }
            else if (recipe.blacksmithHint && isBlacksmith(player))
            {
                hint = "Maîtrise Forgeron : tu comprends mieux cette fabrication.";
            }
            else if (maxCrafts <= 0)
            {
                hint = "Composants insuffisants pour l'instant.";
            }

            MenuOptionItemData itemData;
            itemData.structured = true;
            itemData.kind = "material";
            itemData.section = "Craft";
            itemData.actionType = "select";
            itemData.name = recipe.name;
            itemData.detail = recipe.category;
            itemData.status = hint;
            itemData.maxQuantity = std::to_string(maxCrafts);
            itemData.progress = maxCrafts > 0 ? "Fabricable" : "Composants insuffisants";
            itemData.important = maxCrafts <= 0;

            screen.addOption(
                static_cast<int>(i - first + 1),
                label.str(),
                hint,
                true,
                "inventory.craft.recipe.select",
                itemData
            );
        }

        screen.addOption(
            90,
            "Plans & Artisanat avancé (" + std::to_string(DynamicGearAndBlueprintSystem::knownBlueprintCount(player))
                + "/" + std::to_string(DynamicGearAndBlueprintSystem::totalBlueprintCount()) + " plans)",
            "Crafter potions %, armes et armures depuis tes plans achetés en boutique ou découverts en aventure.",
            true,
            "inventory.craft.blueprints.open"
        );
        PagedMenu::addNavigationOptions(screen, pageIndex, totalPages);
        screen.addFooterLine("Une recette ne révèle ni son nom ni ses composants tant que tous les objets nécessaires ne sont pas connus.");
        screen.addFooterLine("Les max utilisent l'équivalence de qualité : faible/impur compte moins, pur/haute qualité/exceptionnel compte plus.");

        int choice = TerminalInterface::askMenuChoiceFromOptions(
            screen,
            "Sélectionne un schéma affiché, une page, ou 0 pour revenir."
        );
        Console::clear();

        if (choice == 0)
        {
            return false;
        }

        if (choice == 90)
        {
            DynamicGearAndBlueprintSystem::openBlueprintWorkshopMenu(player);
            continue;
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
            MessageScreen::show(
                "SCHÉMA INTROUVABLE",
                "inventory.craft.invalid_choice",
                {"Ce numéro ne correspond à aucun schéma sur cette page.", "Change de page ou choisis une entrée visible."}
            );
            continue;
        }

        CraftRecipe recipe = recipes[first + static_cast<std::size_t>(choice - 1)];
        int maxCrafts = maxCraftsForRecipe(player, recipe);

        MenuScreen detailScreen("SCHÉMA DE CRAFT", "inventory.craft.detail");
        detailScreen.setDisplayOnlyInput("Détail temporaire avant la quantité ou la confirmation de craft.");
        detailScreen.addLine("Schéma : " + recipe.name);
        detailScreen.addLine("Catégorie : " + recipe.category);
        detailScreen.addLine("Nombre maximum possible : " + std::to_string(maxCrafts));

        if (recipe.alchemistOnly && !isAlchemist(player))
        {
            detailScreen.addLine("Condition : réservé à l'Alchimiste.");
        }

        if (recipe.blacksmithHint && isBlacksmith(player))
        {
            detailScreen.addLine("Bonus métier : le Forgeron comprend mieux cette fabrication.");
        }

        detailScreen.addLine("Matériaux nécessaires pour 1 craft :");
        for (const std::string& line : buildRecipeIngredientLines(player, recipe))
        {
            detailScreen.addLine(line);
        }

        TerminalInterface::renderMenuScreen(detailScreen, false);

        if (maxCrafts <= 0)
        {
            MessageScreen::show(
                "CRAFT IMPOSSIBLE",
                "inventory.craft.blocked",
                {
                    "Schéma : " + recipe.name,
                    "Tu ne peux pas fabriquer ce schéma pour le moment.",
                    "Les lignes de composants indiquent ce qui manque."
                }
            );
            continue;
        }

        int quantityToCraft = 1;

        if (maxCrafts > 1)
        {
            MenuScreen quantityScreen("QUANTITÉ DE CRAFT", "inventory.craft.quantity");
            quantityScreen.addLine("Schéma : " + recipe.name);
            quantityScreen.addLine("Maximum possible : " + std::to_string(maxCrafts));
            quantityScreen.addBackOption("Annuler");
            quantityScreen.addOption(1, "Choisir une quantité", "Entre ensuite un nombre entre 1 et " + std::to_string(maxCrafts) + ".", true, "inventory.craft.quantity.custom");

            int quantityChoice = TerminalInterface::askMenuChoiceFromOptions(quantityScreen, "Choisis une option affichée.");
            Console::clear();

            if (quantityChoice == 0)
            {
                continue;
            }

            quantityToCraft = MessageScreen::askQuantity(
                "QUANTITÉ À FABRIQUER",
                "inventory.craft.quantity.input",
                {
                    "Schéma : " + recipe.name,
                    "Maximum possible : " + std::to_string(maxCrafts),
                    "0 : Annuler"
                },
                0,
                maxCrafts,
                "Quantité invalide."
            );

            if (quantityToCraft == 0)
            {
                Console::clear();
                continue;
            }
        }

        MenuScreen confirmScreen("CONFIRMATION CRAFT", "inventory.craft.confirm");
        confirmScreen.addLine("Schéma : " + recipe.name);
        confirmScreen.addLine("Quantité : " + std::to_string(quantityToCraft));
        confirmScreen.addBackOption("Annuler");
        confirmScreen.addOption(1, "Confirmer la fabrication", "Les composants seront consommés.", true, "inventory.craft.confirm.accept");

        int confirm = TerminalInterface::askMenuChoiceFromOptions(confirmScreen, "Choisis une option affichée.");
        Console::clear();

        if (confirm == 0)
        {
            continue;
        }

        bool lockedIngredientRefused = false;
        std::vector<std::string> confirmedLockedIds;
        for (const RecipeIngredient& ingredient : recipe.ingredients)
        {
            if (std::find(confirmedLockedIds.begin(), confirmedLockedIds.end(), ingredient.id) != confirmedLockedIds.end()) continue;
            const std::string ingredientKey = Inventory::materialItemKeyById(ingredient.id);
            if (player.getInventory().isLockedItemKey(ingredientKey))
            {
                confirmedLockedIds.push_back(ingredient.id);
                if (!confirmLockedInventoryAction(player, ingredientKey, materialNameById(ingredient.id), "consommer pour le craft " + recipe.name))
                {
                    lockedIngredientRefused = true;
                    break;
                }
            }
        }
        if (lockedIngredientRefused)
        {
            showInventoryNotice("CRAFT ANNULÉ", "inventory.craft.locked_cancelled", {"Un composant verrouillé a été préservé.", "Aucune fabrication n'a été lancée."});
            continue;
        }

        int crafted = 0;

        for (int i = 0; i < quantityToCraft; ++i)
        {
            bool success = false;
            {
                success = recipe.craft(player);
            }

            if (!success)
            {
                break;
            }

            ++crafted;
        }

        if (crafted > 0)
        {
            MaterialExperimentLog::recordCraft(recipe.name, crafted);
        }

        showCraftResultScreen(recipe.name, crafted, quantityToCraft);
    }
}
