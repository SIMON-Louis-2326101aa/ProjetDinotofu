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
};

#endif
