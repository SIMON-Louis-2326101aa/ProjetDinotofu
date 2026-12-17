// EN: Console.hpp declares the central UTF-8 console I/O, theme, ANSI styling, and output-capture utilities.
// FR: Console.hpp déclare les utilitaires centraux d'E/S console UTF-8, de thème, de style ANSI et de capture de sortie.

#ifndef INCLUDE_CORE_CONSOLE_HPP
#define INCLUDE_CORE_CONSOLE_HPP

#include <exception>
#include <functional>
#include <string>
#include <vector>

enum class ConsolePauseMode
{
    Normal,
    Fast,
    Instant
};

enum class ConsoleMenuKey
{
    None,
    Up,
    Down,
    Left,
    Right,
    Enter,
    Backspace,
    Escape,
    Character,
    CtrlC,
    CtrlD
};

class Console
{
public:
    struct ExitRequested final : public std::exception
    {
        const char* what() const noexcept override { return "console_exit_requested"; }
    };

    // EN: configureTerminalEncoding prepares UTF-8 console I/O and ANSI virtual terminal mode when supported.
    // FR: configureTerminalEncoding prépare l'encodage UTF-8 et le mode terminal virtuel ANSI quand c'est possible.
    static void configureTerminalEncoding();
    static void installInterruptHandler();
    static bool isInterruptPending();
    static void requestInterruptForTest();
    static void clearInterruptForTest();
    static void setActiveCombatLock(bool locked);
    static bool isActiveCombatLocked();

    // EN: Returns true when stdout is an interactive terminal safe for ANSI styling (disabled in GUI mode, pipes, NO_COLOR, user toggle, and captureLines).
    // FR: Renvoie vrai quand stdout est un terminal interactif sûr pour le style ANSI (désactivé en mode IG, tubes, NO_COLOR, réglage joueur et captureLines).
    static bool isAnsiStylingEnabled();
    static void setAnsiColorUserEnabled(bool enabled);
    static bool isAnsiColorUserEnabled();

    static void setPauseMode(ConsolePauseMode mode);
    static ConsolePauseMode getPauseMode();
    static std::string getPauseModeLabel();

    // EN: printLine writes one UTF-8 terminal line through the central console layer.
    // FR: printLine écrit une ligne terminal UTF-8 via le socle console central.
    static void printLine(const std::string& text);

    // EN: clear refreshes the terminal screen cleanly and reapplies the active theme.
    // FR: clear nettoie proprement l'écran terminal et réapplique le thème actif.
    static void clear();
    static void useNormalTheme();
    static void useCombatTheme();
    static void reapplyActiveTheme();
    static int terminalWidth();
    static int terminalHeight();
    static void pauseSeconds(int seconds);
    static void waitForEnter();

    static int askNumberBetween(int min, int max, const std::string& errorMessage);

    // EN: readLine receives terminal input or a queued GUI input line without blocking on blank lines.
    // FR: readLine lit une saisie terminal ou une ligne envoyée par l'IG sans bloquer sur une ligne vide.
    static bool readLine(std::string& line, bool trimLeadingWhitespace = false);

    // EN: Captures legacy terminal output and returns cleaned non-empty lines.
    // FR: Capture les anciens affichages terminal et renvoie les lignes utiles nettoyées.
    static std::vector<std::string> captureLines(const std::function<void()>& action);

    static void flushAvailableInputBuffer();

    // EN: Consumes one-shot interactive console easter-egg flags (cancelled Ctrl+C / blocked Ctrl+D).
    // FR: Consomme les indicateurs uniques d'événements console (Ctrl+C annulé / Ctrl+D protégé).
    static bool consumeCancelledCtrlCFlag();
    static bool consumeCtrlDProtectedFlag();
    static bool consumeArrowNavigationUsedFlag();

    // EN: True when stdin/stdout are a live interactive terminal (outside GUI/capture/pipes) supporting arrow keys.
    // FR: Vrai quand stdin/stdout forment un vrai terminal interactif (hors IG/capture/pipes) gérant les flèches.
    static bool isInteractiveArrowMenuAvailable();

    // EN: Reads one keypress in temporary non-canonical mode (arrows, Enter, Backspace, Escape, ASCII chars, Ctrl+C/D).
    // FR: Lit une touche en mode temporaire non-canonique (flèches, Entrée, Retour arrière, Échap, caractères, Ctrl+C/D).
    static ConsoleMenuKey readInteractiveMenuKey(char& outChar);

    // EN: Runs the unified Ctrl+C / Ctrl+D quit confirmation prompt in canonical mode; throws ExitRequested if confirmed.
    // FR: Lance la confirmation unifiée Ctrl+C / Ctrl+D en mode canonique ; lève ExitRequested si confirmée.
    static void handleInteractiveInterruptPrompt(bool fromCtrlD = false);

    // EN: Triggers the standard Ctrl+D anti-spam message and tracks the easter-egg flag.
    // FR: Déclenche la protection anti-spam Ctrl+D et note le drapeau associé.
    static void notifyInteractiveCtrlDBlocked();
};

#endif
