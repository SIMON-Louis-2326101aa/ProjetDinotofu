// EN: UiBridge.cpp implements the thread-safe Qt-free UI callback dispatcher used when Dinotofu runs inside a native GUI.
// FR: UiBridge.cpp implémente le répartiteur de callbacks UI thread-safe et sans Qt utilisé lorsque Dinotofu tourne dans une IG native.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#include "interface/UiBridge.hpp"

#include <atomic>
#include <mutex>
#include <utility>

namespace
{
    std::mutex& bridgeMutex()
    {
        static std::mutex m;
        return m;
    }

    UiBridgeCallbacks& activeCallbacks()
    {
        static UiBridgeCallbacks cb;
        return cb;
    }

    std::atomic<bool>& bridgeInstalled()
    {
        static std::atomic<bool> installed{false};
        return installed;
    }

    UiBridgeCallbacks copyCallbacks()
    {
        std::lock_guard<std::mutex> lock(bridgeMutex());
        return activeCallbacks();
    }
}

void UiBridge::install(UiBridgeCallbacks callbacks)
{
    std::lock_guard<std::mutex> lock(bridgeMutex());
    activeCallbacks() = std::move(callbacks);
    bridgeInstalled().store(true, std::memory_order_release);
}

void UiBridge::uninstall()
{
    std::lock_guard<std::mutex> lock(bridgeMutex());
    bridgeInstalled().store(false, std::memory_order_release);
    activeCallbacks() = UiBridgeCallbacks();
}

bool UiBridge::isActive()
{
    return bridgeInstalled().load(std::memory_order_acquire);
}

void UiBridge::renderScreen(const MenuScreen& screen, bool showPrompt)
{
    const UiBridgeCallbacks cb = copyCallbacks();
    if (cb.onRenderScreen)
    {
        cb.onRenderScreen(screen, showPrompt);
    }
}

int UiBridge::askMenuChoice(
    const MenuScreen& screen,
    int minChoice,
    int maxChoice,
    const std::string& invalidMessage,
    bool fromOptionsOnly,
    bool allowDisabledOptions
)
{
    const UiBridgeCallbacks cb = copyCallbacks();
    if (cb.onAskMenuChoice)
    {
        return cb.onAskMenuChoice(screen, minChoice, maxChoice, invalidMessage, fromOptionsOnly, allowDisabledOptions);
    }
    return 0;
}

void UiBridge::printLine(const std::string& text)
{
    const UiBridgeCallbacks cb = copyCallbacks();
    if (cb.onPrintLine)
    {
        cb.onPrintLine(text);
    }
}

void UiBridge::clear()
{
    const UiBridgeCallbacks cb = copyCallbacks();
    if (cb.onClear)
    {
        cb.onClear();
    }
}

void UiBridge::waitForEnter()
{
    const UiBridgeCallbacks cb = copyCallbacks();
    if (cb.onWaitForEnter)
    {
        cb.onWaitForEnter();
    }
}

bool UiBridge::readLine(std::string& outLine)
{
    const UiBridgeCallbacks cb = copyCallbacks();
    if (cb.onReadLine)
    {
        return cb.onReadLine(outLine);
    }
    return false;
}

void UiBridge::notifyThemeChanged(bool inCombat)
{
    const UiBridgeCallbacks cb = copyCallbacks();
    if (cb.onThemeChanged)
    {
        cb.onThemeChanged(inCombat);
    }
}

void UiBridge::publishHud(const UiHudSnapshot& snapshot)
{
    const UiBridgeCallbacks cb = copyCallbacks();
    if (cb.onHudUpdated)
    {
        cb.onHudUpdated(snapshot);
    }
}

void UiBridge::publishHudFromPlayer(
    const Player& player,
    const std::string& accountName,
    const std::string& difficultyName,
    const std::string& deathRuleName,
    bool inCombat
)
{
    if (!isActive())
    {
        return;
    }

    UiHudSnapshot hud;
    hud.active = !player.getName().empty() && player.getName() != "Inconnu";
    hud.accountName = accountName;
    hud.playerName = player.getName();
    hud.className = player.getType();
    hud.raceName = player.getRaceText();
    hud.level = player.getLevel();
    hud.hp = player.getHp();
    hud.maxHp = player.getMaxHp();
    hud.mana = player.getMana();
    hud.maxMana = player.getMaxMana();
    hud.walletLine = player.getInventory().getWalletLine();
    hud.cityName = player.getCurrentCityId().empty() ? "valebrume" : player.getCurrentCityId();
    hud.dayPart = player.formatWorldDayPartLine();
    hud.difficultyName = difficultyName;
    hud.deathRuleName = deathRuleName;
    hud.inCombat = inCombat;
    publishHud(hud);
}

void UiBridge::publishCombatState(const GuiCombatStateSnapshot& snapshot)
{
    const UiBridgeCallbacks cb = copyCallbacks();
    if (cb.onCombatStateUpdated)
    {
        cb.onCombatStateUpdated(snapshot);
    }
}

void UiBridge::clearCombatState()
{
    const UiBridgeCallbacks cb = copyCallbacks();
    if (cb.onCombatStateCleared)
    {
        cb.onCombatStateCleared();
    }
}

void UiBridge::publishCombatInitiative(const std::vector<std::string>& order)
{
    const UiBridgeCallbacks cb = copyCallbacks();
    if (cb.onCombatInitiativeUpdated)
    {
        cb.onCombatInitiativeUpdated(order);
    }
}
