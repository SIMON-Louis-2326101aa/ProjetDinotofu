// EN: Shared UI helpers for character-to-character exchange selection/valuation and out-of-combat utility screens.
// FR: Helpers UI partagés pour la sélection/estimation des échanges entre personnages et les écrans utilitaires hors combat.

#pragma once

#include "entity/Player.hpp"
#include "interface/model/MenuOption.hpp"
#include "save/SaveManager.hpp"

#include <exception>
#include <string>
#include <vector>

namespace GameUiSupport
{
    struct ReturnToActivityMenuRequest final : public std::exception
    {
        const char* what() const noexcept override { return "return_to_activity_menu"; }
    };

    struct ReturnToCharacterSelectionRequest final : public std::exception
    {
        const char* what() const noexcept override { return "return_to_character_selection"; }
    };

    struct QuitGameRequest final : public std::exception
    {
        const char* what() const noexcept override { return "quit_game"; }
    };

    MenuOptionItemData makeUtilityItemData(
        const Player& player,
        const std::string& actionType,
        const std::string& name,
        const std::string& detail,
        const std::string& status = ""
    );

    MenuOptionItemData makeExchangeItemData(
        const Player& owner,
        const std::string& kind,
        const std::string& section,
        const std::string& actionType,
        const std::string& name,
        const std::string& detail,
        const std::string& status = "",
        const std::string& progress = "",
        const std::string& reward = "",
        int price = 0,
        int stock = 0,
        int quantity = 0,
        bool important = false
    );

    MenuOptionItemData makeExchangeAccountItemData(
        const std::string& section,
        const std::string& actionType,
        const std::string& name,
        const std::string& detail,
        const std::string& status = "",
        const std::string& progress = "",
        bool important = false
    );

    void displayExchangeValueEstimation(const Player& first, const Player& second);
    int askExchangeAccountIndex(
        const std::vector<AccountSaveSummary>& accounts,
        const std::string& currentAccountName
    );
    int askExchangeCharacterIndex(
        const std::vector<CharacterSaveSummary>& characters,
        const std::string& targetAccount,
        const std::string& currentAccountName,
        const std::string& currentCharacterName
    );
    int askExchangeWeaponIndex(const Player& giver);
    int askExchangeArmorIndex(const Player& giver);
    int askExchangeConsumableIndex(const Player& giver);
    int askExchangeMaterialIndex(const Player& giver);
}
