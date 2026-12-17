// EN: TerminalColorizer.hpp highlights combat keywords, numbers, and player/ally/enemy names with safe TTY-only ANSI colors.
// FR: TerminalColorizer.hpp colore les mots-clés de combat, valeurs chiffrées et noms du joueur, alliés et ennemis en ANSI sûr sur TTY.

#ifndef INCLUDE_INTERFACE_TERMINALCOLORIZER_HPP
#define INCLUDE_INTERFACE_TERMINALCOLORIZER_HPP

#include <string>
#include <vector>

struct PlayerColorOption
{
    std::string id;
    std::string label;
    std::string ansiCode;
};

enum class TerminalColorContext
{
    General,
    Combat,
    ShopOrLoot,
    CharacterCreation,
    Quest
};

class TerminalColorizer
{
public:
    class ScopedContext
    {
    public:
        explicit ScopedContext(TerminalColorContext context);
        ~ScopedContext();
        ScopedContext(const ScopedContext&) = delete;
        ScopedContext& operator=(const ScopedContext&) = delete;
    private:
        TerminalColorContext previous_;
    };

    static void setContext(TerminalColorContext context);
    static TerminalColorContext currentContext();
    static TerminalColorContext inferContextForScreenId(const std::string& screenId);

    // Available customizable colors for the player's name (persisted in global_preferences.json).
    static const std::vector<PlayerColorOption>& availablePlayerColors();
    static std::string currentPlayerColorId();
    static std::string currentPlayerColorLabel();
    static std::string currentPlayerColorAnsi();
    static void setPlayerColorId(const std::string& colorId, bool persist = false);

    // Dynamic entity registry for smart name highlighting in menus & combat.
    static void setPlayerName(const std::string& name);
    static void setAllyNames(const std::vector<std::string>& names);
    static void registerAllyName(const std::string& name);
    static void setEnemyNames(const std::vector<std::string>& names);
    static void registerEnemyName(const std::string& name);
    static void clearEnemyNames();
    static void clearAllEntities();

    // Continuous TrueColor RGB ANSI gradient for HP ratio: 100% green -> 60% orange -> 30% red -> 0% deep red.
    static std::string hpGradientAnsi(int currentHp, int maxHp);

    // Applies context-aware semantic keyword, numeric stat, and entity-name coloring when ANSI styling is enabled.
    // Returns text unchanged when ANSI styling is disabled (pipes, captureLines, GUI mode, NO_COLOR).
    static std::string colorize(const std::string& text);

    // Deterministic variant ignoring TTY checks — for unit testing color spans.
    static std::string colorizeForced(const std::string& text, TerminalColorContext context = TerminalColorContext::Combat);
};

#endif
