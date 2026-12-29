// EN: UiBridge.hpp provides a Qt-free callback bridge so native desktop UIs (Qt6) can drive the exact same MenuScreen/Console engine as Terminal mode.
// FR: UiBridge.hpp fournit un pont de callbacks sans dépendance Qt afin qu'une interface native (Qt6) pilote exactement le même moteur MenuScreen/Console que le Terminal.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#ifndef INCLUDE_INTERFACE_UIBRIDGE_HPP
#define INCLUDE_INTERFACE_UIBRIDGE_HPP

#include "entity/Player.hpp"
#include "interface/model/CombatStateSnapshot.hpp"
#include "interface/model/MenuScreen.hpp"

#include <functional>
#include <string>
#include <vector>

struct UiWorldMapNode
{
    std::string id;
    std::string name;
    bool visited = false;
    bool current = false;
};

struct UiHudSnapshot
{
    bool active = false;
    std::string accountName;
    std::string playerName;
    std::string disguiseAlias;
    std::string className;
    std::string raceName;
    int level = 1;
    int hp = 1;
    int maxHp = 1;
    int mana = 0;
    int maxMana = 0;
    std::string walletLine;
    std::string cityName;
    std::string dayPart;
    std::string lunarBanner;
    std::string lunarColorHex;
    std::string difficultyName;
    std::string deathRuleName;
    bool inCombat = false;
    // Règle anti-spoil stricte : contient UNIQUEMENT les villes débloquées (villes non débloquées absentes).
    std::vector<UiWorldMapNode> unlockedCities;
};

struct UiBridgeCallbacks
{
    std::function<void(const MenuScreen&, bool)> onRenderScreen;
    std::function<int(const MenuScreen&, int, int, const std::string&, bool, bool)> onAskMenuChoice;
    std::function<void(const std::string&)> onPrintLine;
    std::function<void()> onClear;
    std::function<void()> onWaitForEnter;
    std::function<bool(std::string&)> onReadLine;
    std::function<void(bool)> onThemeChanged;
    std::function<void(const UiHudSnapshot&)> onHudUpdated;
    std::function<void(const GuiCombatStateSnapshot&)> onCombatStateUpdated;
    std::function<void()> onCombatStateCleared;
    std::function<void(const std::vector<std::string>&)> onCombatInitiativeUpdated;
};

class UiBridge
{
public:
    static void install(UiBridgeCallbacks callbacks);
    static void uninstall();
    static bool isActive();

    static void renderScreen(const MenuScreen& screen, bool showPrompt);
    static int askMenuChoice(
        const MenuScreen& screen,
        int minChoice,
        int maxChoice,
        const std::string& invalidMessage,
        bool fromOptionsOnly,
        bool allowDisabledOptions
    );
    static void printLine(const std::string& text);
    static void clear();
    static void waitForEnter();
    static bool readLine(std::string& outLine);
    static void notifyThemeChanged(bool inCombat);
    static void publishHud(const UiHudSnapshot& snapshot);
    static void publishHudFromPlayer(
        const Player& player,
        const std::string& accountName,
        const std::string& difficultyName,
        const std::string& deathRuleName,
        bool inCombat
    );
    static void publishCombatState(const GuiCombatStateSnapshot& snapshot);
    static void clearCombatState();
    static void publishCombatInitiative(const std::vector<std::string>& order);
};

#endif
