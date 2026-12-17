// EN: Shared UI helpers for character-to-character exchange selection/valuation and out-of-combat utility screens.
// FR: Helpers UI partagés pour la sélection/estimation des échanges entre personnages et les écrans utilitaires hors combat.

#include "core/GameExchangeUiSupport.hpp"

#include "core/Console.hpp"
#include "economy/Money.hpp"
#include "interface/TerminalInterface.hpp"
#include "interface/menu/common/MessageScreen.hpp"
#include "interface/menu/common/PagedMenu.hpp"
#include "interface/model/MenuScreen.hpp"
#include "item/armor/Armor.hpp"
#include "item/consumable/Consumable.hpp"
#include "item/material/Material.hpp"
#include "item/weapon/Weapon.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>
#include <string>
#include <vector>

namespace GameUiSupport
{
    std::string normalizeClassAuditText(std::string value)
    {
        std::string out;
        for (unsigned char character : value)
        {
            if (std::isalnum(character))
            {
                out += static_cast<char>(std::tolower(character));
            }
        }
        return out;
    }

    bool classAuditContainsAny(const std::string& value, const std::vector<std::string>& words)
    {
        const std::string normalized = normalizeClassAuditText(value);
        for (const std::string& word : words)
        {
            if (normalized.find(normalizeClassAuditText(word)) != std::string::npos)
            {
                return true;
            }
        }
        return false;
    }







    MenuOptionItemData makeUtilityItemData(
        const Player& player,
        const std::string& actionType,
        const std::string& name,
        const std::string& detail,
        const std::string& status
    )
    {
        MenuOptionItemData itemData;
        itemData.structured = true;
        itemData.kind = "utility";
        itemData.section = "Sous-menu hors combat";
        itemData.actionType = actionType;
        itemData.name = name;
        itemData.detail = detail;
        itemData.status = status;
        itemData.owner = player.getName();
        itemData.progress = "Niveau " + std::to_string(player.getLevel());
        itemData.important = actionType == "save" || actionType == "guardian" || status == "Altéré";
        return itemData;
    }



    MenuOptionItemData makeExchangeItemData(
        const Player& owner,
        const std::string& kind,
        const std::string& section,
        const std::string& actionType,
        const std::string& name,
        const std::string& detail,
        const std::string& status,
        const std::string& progress,
        const std::string& reward,
        int price,
        int stock,
        int quantity,
        bool important
    )
    {
        MenuOptionItemData itemData;
        itemData.structured = true;
        itemData.kind = kind;
        itemData.section = section;
        itemData.actionType = actionType;
        itemData.name = name;
        itemData.detail = detail;
        itemData.status = status;
        itemData.progress = progress;
        itemData.reward = reward;
        itemData.price = price;
        itemData.stock = stock;
        itemData.quantity = quantity;
        itemData.owner = owner.getName();
        itemData.important = important || status.find("équip") != std::string::npos || status.find("port") != std::string::npos;
        return itemData;
    }

    MenuOptionItemData makeExchangeAccountItemData(
        const std::string& section,
        const std::string& actionType,
        const std::string& name,
        const std::string& detail,
        const std::string& status,
        const std::string& progress,
        bool important
    )
    {
        MenuOptionItemData itemData;
        itemData.structured = true;
        itemData.kind = "exchange";
        itemData.section = section;
        itemData.actionType = actionType;
        itemData.name = name;
        itemData.detail = detail;
        itemData.status = status;
        itemData.progress = progress;
        itemData.owner = "Registre local";
        itemData.important = important;
        return itemData;
    }


    int rarityEstimateMultiplier(const std::string& name)
    {
        if (classAuditContainsAny(name, {"Relique", "Unique", "Divin", "God"})) return 5;
        if (classAuditContainsAny(name, {"Héroïque", "Heroique", "Légendaire", "Legendaire"})) return 3;
        if (classAuditContainsAny(name, {"Rare", "Mystique"})) return 2;
        return 1;
    }

    int estimateWeaponTradeValue(const Weapon& weapon)
    {
        int value = weapon.getValue();
        value += weapon.getMinDamageBonus() * 8;
        value += weapon.getMaxDamageBonus() * 10;
        value += weapon.getCriticalBonus() * 6;
        value *= rarityEstimateMultiplier(weapon.getName());

        if (!weapon.isIndestructible() && weapon.getMaxDurability() > 0)
        {
            value = value * std::max(1, weapon.getDurability()) / weapon.getMaxDurability();
        }

        return std::max(1, value);
    }

    int estimateArmorTradeValue(const Armor& armor)
    {
        int value = armor.getValue();
        value += armor.getMaxHpBonus() * 8;
        value *= rarityEstimateMultiplier(armor.getName());

        if (!armor.isIndestructible() && armor.getMaxDurability() > 0)
        {
            value = value * std::max(1, armor.getDurability()) / armor.getMaxDurability();
        }

        return std::max(1, value);
    }

    int estimatePlayerTradeValue(const Player& player)
    {
        int total = static_cast<int>(std::min<long long>(2147483647LL, player.getInventory().getEconomyUnits()));

        for (const Weapon& weapon : player.getInventory().getWeapons())
        {
            total += estimateWeaponTradeValue(weapon);
        }

        for (const Armor& armor : player.getInventory().getArmors())
        {
            total += estimateArmorTradeValue(armor);
        }

        for (const Consumable& consumable : player.getInventory().getConsumables())
        {
            total += consumable.getValue();
        }

        for (const Material& material : player.getInventory().getMaterials())
        {
            total += std::max(1, material.getValue() * material.getQualityPricePercent() / 100) * material.getQuantity();
        }

        return total;
    }

    void displayExchangeValueEstimation(const Player& first, const Player& second)
    {
        MessageScreen::show(
            "ESTIMATION D'ÉCHANGE",
            "exchange.value_estimation",
            {
                "Valeur estimée de " + first.getName() + " : " + Money::formatEconomyUnits(estimatePlayerTradeValue(first)) + ".",
                "Valeur estimée de " + second.getName() + " : " + Money::formatEconomyUnits(estimatePlayerTradeValue(second)) + "."
            },
            false
        );
    }


    int askExchangeAccountIndex(
        const std::vector<AccountSaveSummary>& accounts,
        const std::string& currentAccountName
    )
    {
        if (accounts.empty())
        {
            return -1;
        }

        constexpr std::size_t itemsPerPage = 8;
        std::size_t page = 0;

        while (true)
        {
            const std::size_t totalPages = PagedMenu::pageCount(accounts.size(), itemsPerPage);
            const std::size_t first = PagedMenu::firstIndex(page, itemsPerPage);
            const std::size_t last = PagedMenu::lastIndexExclusive(accounts.size(), page, itemsPerPage);

            MenuScreen screen("ÉCHANGE / DON", "exchange.account.select");
            screen.addSubtitle("Choisis le compte cible.");
            screen.addLine("Affichage : " + PagedMenu::rangeText(first, last, accounts.size()));

            for (std::size_t i = first; i < last; ++i)
            {
                const AccountSaveSummary& account = accounts[i];
                const bool currentAccount = account.accountName == currentAccountName;
                screen.addOption(
                    static_cast<int>(i - first + 1),
                    account.accountName,
                    currentAccount ? "Ton compte actuel : seuls les autres personnages peuvent être ciblés." : "Compte local disponible.",
                    true,
                    "exchange.account.select",
                    makeExchangeAccountItemData(
                        "Comptes disponibles",
                        "select_account",
                        account.accountName,
                        currentAccount ? "Compte actuel." : "Compte local disponible pour l'échange.",
                        currentAccount ? "Compte actuel" : "Disponible",
                        PagedMenu::rangeText(first, last, accounts.size()),
                        currentAccount
                    )
                );
            }

            PagedMenu::addNavigationOptions(screen, page, totalPages);

            const int choice = TerminalInterface::askMenuChoiceFromOptions(
                screen,
                "Veuillez choisir un compte affiché."
            );
            Console::clear();

            if (choice == 0)
            {
                return -1;
            }

            if (choice == 98 && page > 0)
            {
                --page;
                continue;
            }

            if (choice == 99 && page + 1 < totalPages)
            {
                ++page;
                continue;
            }

            const int visibleCount = static_cast<int>(last - first);
            if (choice >= 1 && choice <= visibleCount)
            {
                return static_cast<int>(first + static_cast<std::size_t>(choice - 1));
            }
        }
    }

    int askExchangeCharacterIndex(
        const std::vector<CharacterSaveSummary>& characters,
        const std::string& targetAccount,
        const std::string& currentAccountName,
        const std::string& currentCharacterName
    )
    {
        if (characters.empty())
        {
            return -1;
        }

        constexpr std::size_t itemsPerPage = 8;
        std::size_t page = 0;

        while (true)
        {
            const std::size_t totalPages = PagedMenu::pageCount(characters.size(), itemsPerPage);
            const std::size_t first = PagedMenu::firstIndex(page, itemsPerPage);
            const std::size_t last = PagedMenu::lastIndexExclusive(characters.size(), page, itemsPerPage);

            MenuScreen screen("PERSONNAGE CIBLE", "exchange.character.select");
            screen.addSubtitle("Compte cible : " + targetAccount);
            screen.addLine("Affichage : " + PagedMenu::rangeText(first, last, characters.size()));

            for (std::size_t i = first; i < last; ++i)
            {
                const CharacterSaveSummary& character = characters[i];
                const bool sameCharacter = targetAccount == currentAccountName && character.characterName == currentCharacterName;
                const std::string label = character.characterName
                    + " | " + character.raceName
                    + " / " + character.className
                    + " | Niveau " + std::to_string(character.level);

                std::string status = sameCharacter ? "Personnage actuel" : "Disponible";
                if (character.clone)
                {
                    status += " | clone";
                }

                screen.addOption(
                    static_cast<int>(i - first + 1),
                    label,
                    sameCharacter ? "C'est ton personnage actuel : échange impossible avec soi-même." : "Maître : " + character.currentOwnerAccountName,
                    !sameCharacter,
                    "exchange.character.select",
                    makeExchangeAccountItemData(
                        "Personnages disponibles",
                        "select_character",
                        character.characterName,
                        character.raceName + " / " + character.className,
                        status,
                        "Niveau " + std::to_string(character.level) + " | Version " + character.gameVersion,
                        sameCharacter || character.clone
                    )
                );
            }

            PagedMenu::addNavigationOptions(screen, page, totalPages);

            const int choice = TerminalInterface::askMenuChoiceFromOptions(
                screen,
                "Veuillez choisir un personnage affiché."
            );
            Console::clear();

            if (choice == 0)
            {
                return -1;
            }

            if (choice == 98 && page > 0)
            {
                --page;
                continue;
            }

            if (choice == 99 && page + 1 < totalPages)
            {
                ++page;
                continue;
            }

            const int visibleCount = static_cast<int>(last - first);
            if (choice >= 1 && choice <= visibleCount)
            {
                return static_cast<int>(first + static_cast<std::size_t>(choice - 1));
            }
        }
    }

    int askExchangeWeaponIndex(const Player& giver)
    {
        const std::vector<Weapon>& weapons = giver.getInventory().getWeapons();

        if (weapons.empty())
        {
            MenuScreen screen("ARME À TRANSFÉRER", "exchange.weapon.empty");
            screen.addLine(giver.getName() + " n'a aucune arme transférable dans son sac.");
            screen.setDisplayOnlyInput("Aucune arme transférable : retour automatique au choix précédent.");
            TerminalInterface::renderMenuScreen(screen, false);
            return -1;
        }

        constexpr std::size_t itemsPerPage = 8;
        std::size_t page = 0;

        while (true)
        {
            const std::size_t totalPages = PagedMenu::pageCount(weapons.size(), itemsPerPage);
            const std::size_t first = PagedMenu::firstIndex(page, itemsPerPage);
            const std::size_t last = PagedMenu::lastIndexExclusive(weapons.size(), page, itemsPerPage);

            MenuScreen screen("ARME À TRANSFÉRER", "exchange.weapon.select");
            screen.addSubtitle("Source : " + giver.getName());
            screen.addLine("Affichage : " + PagedMenu::rangeText(first, last, weapons.size()));

            for (std::size_t i = first; i < last; ++i)
            {
                const Weapon& weapon = weapons[i];
                const bool equipped = static_cast<int>(i) == giver.getEquippedWeaponIndex();
                const bool ownerBound = !weapon.canChangeOwner();
                std::ostringstream hint;
                hint << "Dégâts +" << weapon.getMinDamageBonus() << "/+" << weapon.getMaxDamageBonus()
                     << " | Critique +" << weapon.getCriticalBonus();

                if (weapon.isIndestructible())
                {
                    hint << " | Durabilité : indestructible";
                }
                else
                {
                    hint << " | Durabilité " << weapon.getDurability() << "/" << weapon.getMaxDurability();
                }

                if (equipped)
                {
                    hint << " | équipée";
                }
                if (ownerBound)
                {
                    hint << " | liée à l'âme";
                }

                screen.addOption(
                    static_cast<int>(i - first + 1),
                    weapon.getName(),
                    hint.str(),
                    !equipped && !ownerBound,
                    "exchange.weapon.select",
                    makeExchangeItemData(
                        giver,
                        "weapon",
                        "Armes transférables",
                        "select_weapon",
                        weapon.getName(),
                        hint.str(),
                        equipped ? "Équipée - non transférable" : (ownerBound ? "Liée à l'âme - non transférable" : "Transférable"),
                        "Valeur estimée " + Money::formatEconomyUnits(estimateWeaponTradeValue(weapon)),
                        "",
                        estimateWeaponTradeValue(weapon),
                        1,
                        1,
                        equipped || ownerBound
                    )
                );
            }

            PagedMenu::addNavigationOptions(screen, page, totalPages);

            int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis une arme affichée.");

            if (choice == 0)
            {
                return -1;
            }

            if (choice == 98 && page > 0)
            {
                --page;
                Console::clear();
                continue;
            }

            if (choice == 99 && page + 1 < totalPages)
            {
                ++page;
                Console::clear();
                continue;
            }

            const int visibleCount = static_cast<int>(last - first);
            if (choice >= 1 && choice <= visibleCount)
            {
                return static_cast<int>(first + static_cast<std::size_t>(choice - 1));
            }
        }
    }

    int askExchangeArmorIndex(const Player& giver)
    {
        const std::vector<Armor>& armors = giver.getInventory().getArmors();

        if (armors.empty())
        {
            MenuScreen screen("ARMURE À TRANSFÉRER", "exchange.armor.empty");
            screen.addLine(giver.getName() + " n'a aucune armure transférable dans son sac.");
            screen.setDisplayOnlyInput("Aucune armure transférable : retour automatique au choix précédent.");
            TerminalInterface::renderMenuScreen(screen, false);
            return -1;
        }

        constexpr std::size_t itemsPerPage = 8;
        std::size_t page = 0;

        while (true)
        {
            const std::size_t totalPages = PagedMenu::pageCount(armors.size(), itemsPerPage);
            const std::size_t first = PagedMenu::firstIndex(page, itemsPerPage);
            const std::size_t last = PagedMenu::lastIndexExclusive(armors.size(), page, itemsPerPage);

            MenuScreen screen("ARMURE À TRANSFÉRER", "exchange.armor.select");
            screen.addSubtitle("Source : " + giver.getName());
            screen.addLine("Affichage : " + PagedMenu::rangeText(first, last, armors.size()));

            for (std::size_t i = first; i < last; ++i)
            {
                const Armor& armor = armors[i];
                const bool equipped = static_cast<int>(i) == giver.getEquippedArmorIndex();
                const bool ownerBound = !armor.canChangeOwner();
                std::ostringstream hint;
                hint << "PV +" << armor.getMaxHpBonus() << " | Réduction " << armor.getDamageReduction();

                if (armor.isIndestructible())
                {
                    hint << " | Durabilité : indestructible";
                }
                else
                {
                    hint << " | Durabilité " << armor.getDurability() << "/" << armor.getMaxDurability();
                }

                if (equipped)
                {
                    hint << " | portée";
                }
                if (ownerBound)
                {
                    hint << " | liée à l'âme";
                }

                screen.addOption(
                    static_cast<int>(i - first + 1),
                    armor.getName(),
                    hint.str(),
                    !equipped && !ownerBound,
                    "exchange.armor.select",
                    makeExchangeItemData(
                        giver,
                        "armor",
                        "Armures transférables",
                        "select_armor",
                        armor.getName(),
                        hint.str(),
                        equipped ? "Portée - non transférable" : (ownerBound ? "Liée à l'âme - non transférable" : "Transférable"),
                        "Valeur estimée " + Money::formatEconomyUnits(estimateArmorTradeValue(armor)),
                        "",
                        estimateArmorTradeValue(armor),
                        1,
                        1,
                        equipped || ownerBound
                    )
                );
            }

            PagedMenu::addNavigationOptions(screen, page, totalPages);

            int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis une armure affichée.");

            if (choice == 0)
            {
                return -1;
            }

            if (choice == 98 && page > 0)
            {
                --page;
                Console::clear();
                continue;
            }

            if (choice == 99 && page + 1 < totalPages)
            {
                ++page;
                Console::clear();
                continue;
            }

            const int visibleCount = static_cast<int>(last - first);
            if (choice >= 1 && choice <= visibleCount)
            {
                return static_cast<int>(first + static_cast<std::size_t>(choice - 1));
            }
        }
    }

    int askExchangeConsumableIndex(const Player& giver)
    {
        const std::vector<Consumable>& consumables = giver.getInventory().getConsumables();

        if (consumables.empty())
        {
            MenuScreen screen("CONSOMMABLE À TRANSFÉRER", "exchange.consumable.empty");
            screen.addLine(giver.getName() + " n'a aucun consommable dans son sac.");
            screen.setDisplayOnlyInput("Aucun consommable transférable : retour automatique au choix précédent.");
            TerminalInterface::renderMenuScreen(screen, false);
            return -1;
        }

        constexpr std::size_t itemsPerPage = 8;
        std::size_t page = 0;

        while (true)
        {
            const std::size_t totalPages = PagedMenu::pageCount(consumables.size(), itemsPerPage);
            const std::size_t first = PagedMenu::firstIndex(page, itemsPerPage);
            const std::size_t last = PagedMenu::lastIndexExclusive(consumables.size(), page, itemsPerPage);

            MenuScreen screen("CONSOMMABLE À TRANSFÉRER", "exchange.consumable.select");
            screen.addSubtitle("Source : " + giver.getName());
            screen.addLine("Affichage : " + PagedMenu::rangeText(first, last, consumables.size()));

            for (std::size_t i = first; i < last; ++i)
            {
                const Consumable& consumable = consumables[i];
                const bool ownerBound = !consumable.canChangeOwner();
                screen.addOption(
                    static_cast<int>(i - first + 1),
                    consumable.getName(),
                    "Puissance " + consumable.getPowerDisplayText() + " | Valeur " + Money::formatEconomyUnits(consumable.getValue()),
                    !ownerBound,
                    "exchange.consumable.select",
                    makeExchangeItemData(
                        giver,
                        "consumable",
                        "Consommables transférables",
                        "select_consumable",
                        consumable.getName(),
                        "Puissance " + consumable.getPowerDisplayText(),
                        ownerBound ? "Lié à l'âme - non transférable" : "Transférable",
                        "Valeur " + Money::formatEconomyUnits(consumable.getValue()),
                        "",
                        consumable.getValue(),
                        1,
                        1
                    )
                );
            }

            PagedMenu::addNavigationOptions(screen, page, totalPages);

            int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis un consommable affiché.");

            if (choice == 0)
            {
                return -1;
            }

            if (choice == 98 && page > 0)
            {
                --page;
                Console::clear();
                continue;
            }

            if (choice == 99 && page + 1 < totalPages)
            {
                ++page;
                Console::clear();
                continue;
            }

            const int visibleCount = static_cast<int>(last - first);
            if (choice >= 1 && choice <= visibleCount)
            {
                return static_cast<int>(first + static_cast<std::size_t>(choice - 1));
            }
        }
    }

    int askExchangeMaterialIndex(const Player& giver)
    {
        const std::vector<Material>& materials = giver.getInventory().getMaterials();

        if (materials.empty())
        {
            MenuScreen screen("MATÉRIAU À TRANSFÉRER", "exchange.material.empty");
            screen.addLine(giver.getName() + " n'a aucun matériau dans son sac.");
            screen.setDisplayOnlyInput("Aucun matériau transférable : retour automatique au choix précédent.");
            TerminalInterface::renderMenuScreen(screen, false);
            return -1;
        }

        constexpr std::size_t itemsPerPage = 8;
        std::size_t page = 0;

        while (true)
        {
            const std::size_t totalPages = PagedMenu::pageCount(materials.size(), itemsPerPage);
            const std::size_t first = PagedMenu::firstIndex(page, itemsPerPage);
            const std::size_t last = PagedMenu::lastIndexExclusive(materials.size(), page, itemsPerPage);

            MenuScreen screen("MATÉRIAU À TRANSFÉRER", "exchange.material.select");
            screen.addSubtitle("Source : " + giver.getName());
            screen.addLine("Affichage : " + PagedMenu::rangeText(first, last, materials.size()));

            for (std::size_t i = first; i < last; ++i)
            {
                const Material& material = materials[i];
                const bool ownerBound = !material.canChangeOwner();
                screen.addOption(
                    static_cast<int>(i - first + 1),
                    material.getName() + " x" + std::to_string(material.getQuantity()),
                    material.getCategory() + " | Qualité " + material.getQualityLabel() + " | Valeur " + Money::formatEconomyUnits(material.getValue()),
                    !ownerBound,
                    "exchange.material.select",
                    makeExchangeItemData(
                        giver,
                        "material",
                        "Matériaux transférables",
                        "select_material",
                        material.getName(),
                        material.getCategory() + " | Qualité " + material.getQualityLabel(),
                        ownerBound ? "Lié à l'âme - non transférable" : "Transférable",
                        "Valeur unitaire " + Money::formatEconomyUnits(material.getValue()),
                        "",
                        material.getValue(),
                        material.getQuantity(),
                        material.getQuantity(),
                        material.getQualityPricePercent() > 120
                    )
                );
            }

            PagedMenu::addNavigationOptions(screen, page, totalPages);

            int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis un matériau affiché.");

            if (choice == 0)
            {
                return -1;
            }

            if (choice == 98 && page > 0)
            {
                --page;
                Console::clear();
                continue;
            }

            if (choice == 99 && page + 1 < totalPages)
            {
                ++page;
                Console::clear();
                continue;
            }

            const int visibleCount = static_cast<int>(last - first);
            if (choice >= 1 && choice <= visibleCount)
            {
                return static_cast<int>(first + static_cast<std::size_t>(choice - 1));
            }
        }
    }

}
