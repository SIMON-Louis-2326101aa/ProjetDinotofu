// EN: Console.cpp implements UTF-8 terminal I/O, safe TTY-only ANSI themes, GUI input bridge, and output capture.
// FR: Console.cpp implémente les E/S terminal UTF-8, les thèmes ANSI sur TTY réel, le pont d'entrée IG et la capture de sortie.

#include "core/Console.hpp"
#include "interface/UiBridge.hpp"
#include "core/UiLocalizationSystem.hpp"
#include "diagnostic/RuntimeLog.hpp"

#include "interface/GuiDebugExporter.hpp"
#include "interface/TerminalColorizer.hpp"

#include <cstdlib>
#include <chrono>
#include <thread>
#include <iostream>
#include <limits>
#include <sstream>
#include <streambuf>
#include <string>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <vector>
#include <cctype>
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <ctime>
#include <clocale>
#include <locale>

#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>
#include <conio.h>
#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
#else
#include <unistd.h>
#include <termios.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#endif

namespace
{
    enum class ConsoleTheme
    {
        Normal,
        Combat
    };

    ConsoleTheme activeConsoleTheme = ConsoleTheme::Normal;
    int activeCaptureDepth = 0;
    bool exitResetHookRegistered = false;
    bool interruptHandlerInstalled = false;
    volatile std::sig_atomic_t pendingInterruptFlag = 0;
    int consecutiveNonTtyEofs = 0;
    int consecutiveRapidTtyEofs = 0;
    std::chrono::steady_clock::time_point lastTtyEofTime{};
    bool cancelledCtrlCOccurred = false;
    bool ctrlDProtectionTriggered = false;
    bool arrowNavigationUsed = false;
    std::streambuf* const originalCinBuffer = std::cin.rdbuf();
#if defined(_WIN32)
    bool windowsAnsiVirtualTerminalEnabled = false;
#endif

#if defined(_WIN32)
    bool isWindowsConsoleHandle(HANDLE handle);
    bool readUtf8LineFromWindowsConsole(std::string& line);

    BOOL WINAPI handleWindowsCtrlEvent(DWORD ctrlType)
    {
        if (ctrlType == CTRL_C_EVENT || ctrlType == CTRL_BREAK_EVENT)
        {
            pendingInterruptFlag = 1;
            return TRUE;
        }
        return FALSE;
    }
#else
    void handlePosixSigInt(int)
    {
        pendingInterruptFlag = 1;
    }
#endif

    bool isUsingInteractiveStdin()
    {
        if (std::cin.rdbuf() != originalCinBuffer)
        {
            return false;
        }
#if defined(_WIN32)
        return isWindowsConsoleHandle(GetStdHandle(STD_INPUT_HANDLE));
#else
        return isatty(STDIN_FILENO) != 0;
#endif
    }

    void resetStdinErrorState()
    {
        std::cin.clear();
        if (std::cin.rdbuf() == originalCinBuffer)
        {
            std::clearerr(stdin);
        }
    }

    bool isYesConfirmation(std::string answer)
    {
        answer.erase(answer.begin(), std::find_if(answer.begin(), answer.end(), [](unsigned char c) {
            return !std::isspace(c);
        }));
        while (!answer.empty() && std::isspace(static_cast<unsigned char>(answer.back())))
        {
            answer.pop_back();
        }
        std::transform(answer.begin(), answer.end(), answer.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        return answer == "o" || answer == "oui" || answer == "y" || answer == "yes" || answer == "q" || answer == "quit";
    }

    bool confirmQuitOnInterrupt(const char* triggerLabel = "Ctrl+C")
    {
        const bool fromCtrlD = (std::string(triggerLabel) == "Ctrl+D");
        pendingInterruptFlag = 0;
        resetStdinErrorState();
        RuntimeLog::recordSignal(triggerLabel, "Demande de confirmation d'interruption");

        if (Console::isActiveCombatLocked())
        {
            std::cout << "\n\n[" << triggerLabel << "] COMBAT EN COURS — Anti-fermeture forcée actif :\n"
                      << "L'état exact du combat est déjà enregistré (PV, ennemis, ressources).\n"
                      << "Si tu quittes maintenant, le combat reprendra exactement au même point au prochain chargement.\n"
                      << "Quitter quand même Dinotofu ? (o/N) : " << std::flush;
        }
        else
        {
            std::cout << "\n\n[" << triggerLabel << "] Interruption détectée. Quitter Dinotofu ? (o/N) : " << std::flush;
        }

        int consecutivePromptEofs = 0;
        while (true)
        {
            std::string answer;
            bool readOk = false;
            errno = 0;
#if defined(_WIN32)
            if (std::cin.rdbuf() == originalCinBuffer && isWindowsConsoleHandle(GetStdHandle(STD_INPUT_HANDLE)))
            {
                readOk = readUtf8LineFromWindowsConsole(answer);
            }
            else
            {
                readOk = static_cast<bool>(std::getline(std::cin, answer));
            }
#else
            readOk = static_cast<bool>(std::getline(std::cin, answer));
#endif
            const int savedErrno = errno;

            if (pendingInterruptFlag != 0)
            {
                pendingInterruptFlag = 0;
                resetStdinErrorState();
                RuntimeLog::recordSignal("Ctrl+C", "Recu pendant confirmation : nouvelle demande o/N");
                std::cout << "\nRéponds par 'o' (quitter) ou 'n' (continuer) : " << std::flush;
                continue;
            }

            if (!readOk)
            {
                resetStdinErrorState();
                if (!isUsingInteractiveStdin() || savedErrno == EIO || savedErrno == EBADF)
                {
                    RuntimeLog::recordSignal(triggerLabel, "EOF non-interactif ou terminal ferme -> sortie");
                    return true;
                }
                ++consecutivePromptEofs;
                RuntimeLog::recordSignal("Ctrl+D", "Recu pendant confirmation : ignore (attend o/N)");
                if (consecutivePromptEofs >= 6)
                {
                    RuntimeLog::recordSignal("Ctrl+D", "Terminal ferme detecte apres EOF repetes -> sortie");
                    return true;
                }
                ctrlDProtectionTriggered = true;
                std::cout << "\n[Ctrl+D] Réponds par 'o' (quitter) ou 'n' (continuer) : " << std::flush;
                continue;
            }

            if (!answer.empty() && answer.back() == '\r')
            {
                answer.pop_back();
            }

            if (isYesConfirmation(answer))
            {
                RuntimeLog::recordSignal(triggerLabel, "Sortie confirmee par l'utilisateur");
                std::cout << "Fermeture propre de Dinotofu...\n" << std::flush;
                return true;
            }

            cancelledCtrlCOccurred = true;
            if (fromCtrlD)
            {
                ctrlDProtectionTriggered = true;
            }
            RuntimeLog::recordSignal(triggerLabel, "Sortie annulee -> reprise");
            std::cout << "Reprise de la partie.\n> " << std::flush;
            return false;
        }
    }

    void resetConsoleAttributesOnExit()
    {
        if (Console::isAnsiStylingEnabled())
        {
            std::cout << "\033[0m" << std::flush;
        }
    }

    void applyConsoleTheme()
    {
        // FR: aucun code ANSI en mode IG, en capture ou lorsque stdout est redirigé.
        // EN: skip ANSI escape codes in GUI mode, capture mode, or redirected stdout.
        if (!Console::isAnsiStylingEnabled())
        {
            return;
        }

        if (activeConsoleTheme == ConsoleTheme::Combat)
        {
            std::cout << "\033[48;2;28;0;0m\033[97m";
        }
        else
        {
            std::cout << "\033[48;2;18;18;22m\033[97m";
        }
    }


#if defined(_WIN32)
    bool isWindowsConsoleHandle(HANDLE handle)
    {
        if (handle == nullptr || handle == INVALID_HANDLE_VALUE)
        {
            return false;
        }

        DWORD mode = 0;
        return GetConsoleMode(handle, &mode) != 0;
    }

    std::wstring utf8ToWide(const std::string& text)
    {
        if (text.empty())
        {
            return {};
        }

        int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), nullptr, 0);
        if (size <= 0)
        {
            size = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
        }

        if (size <= 0)
        {
            return {};
        }

        std::wstring output(static_cast<std::size_t>(size), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), output.data(), size);
        return output;
    }

    std::string wideToUtf8(const std::wstring& text)
    {
        if (text.empty())
        {
            return {};
        }

        int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
        if (size <= 0)
        {
            return {};
        }

        std::string output(static_cast<std::size_t>(size), '\0');
        WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), output.data(), size, nullptr, nullptr);
        return output;
    }

    bool writeUtf8ToWindowsConsole(HANDLE handle, const std::string& text)
    {
        if (!isWindowsConsoleHandle(handle))
        {
            return false;
        }

        const std::wstring wideText = utf8ToWide(text);
        if (wideText.empty() && !text.empty())
        {
            return false;
        }

        std::size_t writtenTotal = 0;
        while (writtenTotal < wideText.size())
        {
            const DWORD chunkSize = static_cast<DWORD>(std::min<std::size_t>(wideText.size() - writtenTotal, 32000));
            DWORD written = 0;
            if (WriteConsoleW(handle, wideText.data() + writtenTotal, chunkSize, &written, nullptr) == 0)
            {
                return false;
            }
            writtenTotal += written;
        }

        return true;
    }

    class WindowsUtf8ConsoleBuffer final : public std::streambuf
    {
    public:
        WindowsUtf8ConsoleBuffer(HANDLE handleValue, std::streambuf* fallbackValue)
            : handle(handleValue), fallback(fallbackValue)
        {
        }

    protected:
        int overflow(int character) override
        {
            if (character == traits_type::eof())
            {
                return sync() == 0 ? traits_type::not_eof(character) : traits_type::eof();
            }

            pending.push_back(static_cast<char>(character));
            if (character == '\n' || pending.size() >= 4096)
            {
                sync();
            }

            return character;
        }

        std::streamsize xsputn(const char* text, std::streamsize count) override
        {
            if (count <= 0)
            {
                return 0;
            }

            pending.append(text, static_cast<std::size_t>(count));
            if (pending.find('\n') != std::string::npos || pending.size() >= 4096)
            {
                sync();
            }

            return count;
        }

        int sync() override
        {
            if (pending.empty())
            {
                return 0;
            }

            const std::string text = pending;
            pending.clear();

            if (!writeUtf8ToWindowsConsole(handle, text) && fallback != nullptr)
            {
                fallback->sputn(text.data(), static_cast<std::streamsize>(text.size()));
                fallback->pubsync();
            }

            return 0;
        }

    private:
        HANDLE handle = nullptr;
        std::streambuf* fallback = nullptr;
        std::string pending;
    };

    void installWindowsUtf8ConsoleBuffers()
    {
        static bool installed = false;
        if (installed)
        {
            return;
        }

        HANDLE outputHandle = GetStdHandle(STD_OUTPUT_HANDLE);
        HANDLE errorHandle = GetStdHandle(STD_ERROR_HANDLE);
        if (!isWindowsConsoleHandle(outputHandle) && !isWindowsConsoleHandle(errorHandle))
        {
            return;
        }

        static WindowsUtf8ConsoleBuffer outputBuffer(outputHandle, std::cout.rdbuf());
        static WindowsUtf8ConsoleBuffer errorBuffer(errorHandle, std::cerr.rdbuf());
        if (isWindowsConsoleHandle(outputHandle))
        {
            std::cout.rdbuf(&outputBuffer);
        }
        if (isWindowsConsoleHandle(errorHandle))
        {
            std::cerr.rdbuf(&errorBuffer);
        }
        installed = true;
    }

    bool readUtf8LineFromWindowsConsole(std::string& line)
    {
        HANDLE inputHandle = GetStdHandle(STD_INPUT_HANDLE);
        if (!isWindowsConsoleHandle(inputHandle))
        {
            return false;
        }

        std::wstring wideLine;
        wchar_t buffer[256];
        while (true)
        {
            DWORD readCount = 0;
            if (ReadConsoleW(inputHandle, buffer, static_cast<DWORD>(sizeof(buffer) / sizeof(buffer[0])), &readCount, nullptr) == 0)
            {
                return false;
            }

            if (readCount == 0)
            {
                if (pendingInterruptFlag != 0)
                {
                    return false;
                }
                continue;
            }

            for (DWORD index = 0; index < readCount; ++index)
            {
                const wchar_t character = buffer[index];
                if (character == L'\r')
                {
                    continue;
                }
                if (character == L'\n')
                {
                    line = wideToUtf8(wideLine);
                    return true;
                }
                wideLine.push_back(character);
            }
        }
    }
#endif

    bool isTruthyEnvironmentValue(const char* value)
    {
        if (value == nullptr)
        {
            return false;
        }

        std::string text(value);
        std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });

        return text == "1" || text == "true" || text == "yes" || text == "on" || text == "gui";
    }

    bool guiInputModeEnabled()
    {
        return isTruthyEnvironmentValue(std::getenv("DINOTOFU_GUI_INPUT_MODE"));
    }

    std::filesystem::path guiInputFilePath()
    {
        const char* explicitPath = std::getenv("DINOTOFU_GUI_INPUT_FILE");
        if (explicitPath != nullptr && std::string(explicitPath).empty() == false)
        {
            return std::filesystem::path(explicitPath);
        }

        const char* debugDirectory = std::getenv("DINOTOFU_GUI_DEBUG_DIR");
        if (debugDirectory != nullptr && std::string(debugDirectory).empty() == false)
        {
            return std::filesystem::path(debugDirectory) / "pending_input.txt";
        }

        return {};
    }

    std::filesystem::path guiInputQueueDirectory()
    {
        const char* explicitPath = std::getenv("DINOTOFU_GUI_INPUT_QUEUE_DIR");
        if (explicitPath != nullptr && std::string(explicitPath).empty() == false)
        {
            return std::filesystem::path(explicitPath);
        }

        const char* debugDirectory = std::getenv("DINOTOFU_GUI_DEBUG_DIR");
        if (debugDirectory != nullptr && std::string(debugDirectory).empty() == false)
        {
            return std::filesystem::path(debugDirectory) / "input_queue";
        }

        const std::filesystem::path inputPath = guiInputFilePath();
        if (!inputPath.empty() && inputPath.has_parent_path())
        {
            return inputPath.parent_path() / "input_queue";
        }

        return {};
    }

    std::filesystem::path guiConsumedInputFilePath()
    {
        const char* debugDirectory = std::getenv("DINOTOFU_GUI_DEBUG_DIR");
        if (debugDirectory != nullptr && std::string(debugDirectory).empty() == false)
        {
            return std::filesystem::path(debugDirectory) / "last_consumed_input.json";
        }

        const std::filesystem::path inputPath = guiInputFilePath();
        if (!inputPath.empty() && inputPath.has_parent_path())
        {
            return inputPath.parent_path() / "last_consumed_input.json";
        }

        return {};
    }

    std::filesystem::path guiForceStopFilePath()
    {
        const char* debugDirectory = std::getenv("DINOTOFU_GUI_DEBUG_DIR");
        if (debugDirectory != nullptr && std::string(debugDirectory).empty() == false)
        {
            return std::filesystem::path(debugDirectory) / "force_stop.txt";
        }

        const std::filesystem::path inputPath = guiInputFilePath();
        if (!inputPath.empty() && inputPath.has_parent_path())
        {
            return inputPath.parent_path() / "force_stop.txt";
        }

        return {};
    }

    bool tryConsumeGuiForceStopRequest()
    {
        const std::filesystem::path forceStopPath = guiForceStopFilePath();
        if (forceStopPath.empty() || !std::filesystem::exists(forceStopPath))
        {
            return false;
        }

        try
        {
            std::filesystem::remove(forceStopPath);
        }
        catch (...)
        {
            // EN: even if cleanup fails, the GUI request must still stop the hidden backend.
            // FR: meme si le nettoyage echoue, la demande IG doit quand meme arreter le moteur cache.
        }

        return true;
    }

    std::string escapeSmallJsonString(const std::string& value)
    {
        std::string escaped;
        for (char character : value)
        {
            switch (character)
            {
                case '\\': escaped += "\\\\"; break;
                case '"': escaped += "\\\""; break;
                case '\n': escaped += "\\n"; break;
                case '\r': escaped += "\\r"; break;
                case '\t': escaped += "\\t"; break;
                default: escaped.push_back(character); break;
            }
        }
        return escaped;
    }

    void writeConsumedGuiInput(const std::string& line, const std::string& source, const std::string& metadataJson = "")
    {
        const std::filesystem::path consumedPath = guiConsumedInputFilePath();
        if (consumedPath.empty())
        {
            return;
        }

        try
        {
            std::filesystem::create_directories(consumedPath.parent_path());
            const std::filesystem::path temporaryPath = consumedPath.string() + ".tmp";
            {
                std::ofstream outputFile(temporaryPath, std::ios::out | std::ios::trunc);
                if (!outputFile)
                {
                    return;
                }

                outputFile << "{\n";
                outputFile << "  \"consumedAtEpoch\": " << static_cast<long long>(std::time(nullptr)) << ",\n";
                outputFile << "  \"source\": \"" << escapeSmallJsonString(source) << "\",\n";
                outputFile << "  \"command\": \"" << escapeSmallJsonString(line) << "\",\n";
                outputFile << "  \"display\": \"" << escapeSmallJsonString(line.empty() ? "[Entree]" : line) << "\",\n";
                outputFile << "  \"metadata\": ";

                if (!metadataJson.empty() && metadataJson.find('{') != std::string::npos)
                {
                    outputFile << metadataJson << "\n";
                }
                else
                {
                    outputFile << "null\n";
                }

                outputFile << "}\n";
            }
            std::filesystem::rename(temporaryPath, consumedPath);
        }
        catch (...)
        {
            // EN: GUI acknowledgement is diagnostic only.
            // FR: L'accuse de reception IG sert seulement au diagnostic.
        }
    }

    bool tryReadGuiInputQueueLine(std::string& line)
    {
        const std::filesystem::path queueDirectory = guiInputQueueDirectory();
        if (queueDirectory.empty() || !std::filesystem::exists(queueDirectory))
        {
            return false;
        }

        try
        {
            std::vector<std::filesystem::path> queuedFiles;
            for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(queueDirectory))
            {
                if (entry.is_regular_file() && entry.path().extension() == ".cmd")
                {
                    queuedFiles.push_back(entry.path());
                }
            }

            if (queuedFiles.empty())
            {
                return false;
            }

            std::sort(queuedFiles.begin(), queuedFiles.end());
            const std::filesystem::path commandPath = queuedFiles.front();

            {
                std::ifstream inputFile(commandPath);
                if (!inputFile)
                {
                    std::filesystem::remove(commandPath);
                    return false;
                }

                std::getline(inputFile, line);
                if (!line.empty() && line.back() == '\r')
                {
                    line.pop_back();
                }
            }

            const std::filesystem::path metadataPath = commandPath.parent_path() / (commandPath.stem().string() + ".meta.json");
            std::string metadataJson;
            if (std::filesystem::exists(metadataPath))
            {
                std::ifstream metadataFile(metadataPath);
                if (metadataFile)
                {
                    std::ostringstream metadataStream;
                    metadataStream << metadataFile.rdbuf();
                    metadataJson = metadataStream.str();
                }
            }

            std::filesystem::remove(commandPath);
            std::filesystem::remove(metadataPath);
            writeConsumedGuiInput(line, "queue", metadataJson);
            return true;
        }
        catch (...)
        {
            return false;
        }
    }

    bool tryReadGuiInputLine(std::string& line)
    {
        if (tryReadGuiInputQueueLine(line))
        {
            return true;
        }

        const std::filesystem::path inputPath = guiInputFilePath();
        if (inputPath.empty() || !std::filesystem::exists(inputPath))
        {
            return false;
        }

        try
        {
            std::ifstream inputFile(inputPath);
            if (!inputFile)
            {
                return false;
            }

            std::vector<std::string> lines;
            std::string current;
            while (std::getline(inputFile, current))
            {
                if (!current.empty() && current.back() == '\r')
                {
                    current.pop_back();
                }
                lines.push_back(current);
            }

            if (lines.empty())
            {
                return false;
            }

            line = lines.front();

            const std::filesystem::path temporaryPath = inputPath.string() + ".tmp";
            {
                std::ofstream outputFile(temporaryPath, std::ios::out | std::ios::trunc);
                if (!outputFile)
                {
                    return true;
                }

                for (std::size_t index = 1; index < lines.size(); ++index)
                {
                    outputFile << lines[index] << '\n';
                }
            }

            std::filesystem::rename(temporaryPath, inputPath);
            writeConsumedGuiInput(line, "legacy_file");
            return true;
        }
        catch (...)
        {
            return false;
        }
    }

    void trimLeadingWhitespaceInPlace(std::string& line)
    {
        line.erase(line.begin(), std::find_if(line.begin(), line.end(), [](unsigned char c) {
            return !std::isspace(c);
        }));
    }
}

// EN: configureTerminalEncoding declares or implements a focused behavior used by this module.
// FR: configureTerminalEncoding déclare ou implémente un comportement précis utilisé par ce module.
void Console::configureTerminalEncoding()
{
    if (std::setlocale(LC_ALL, "") == nullptr)
    {
        std::setlocale(LC_ALL, "C.UTF-8");
    }
#if defined(_WIN32)
    std::setlocale(LC_ALL, ".UTF-8");
#endif
    // Garde le formatage numérique "C" (sans espace séparateur de milliers) afin
    // d'éviter les dates "2 026" et les nombres JSON cassés ("3 015") en locale FR.
    std::setlocale(LC_NUMERIC, "C");

    try
    {
        std::locale utf8ClassicNumeric(std::locale(""), std::locale::classic(), std::locale::numeric);
        std::locale::global(utf8ClassicNumeric);
        std::cout.imbue(utf8ClassicNumeric);
        std::cin.imbue(utf8ClassicNumeric);
    }
    catch (...)
    {
        // Some minimal Windows terminals do not expose a named UTF-8 locale.
        // The code page switch below still keeps narrow UTF-8 output usable.
    }

#if defined(_WIN32)
    // EN: Dinotofu texts are encoded in UTF-8. Windows terminals may still start
    // with an old code page, which breaks French accents. We switch the current
    // console to UTF-8 and enable ANSI virtual terminal processing at runtime.
    // FR: les textes Dinotofu sont encodés en UTF-8. On bascule la console Windows
    // en UTF-8 et on active le traitement ANSI natif à l'exécution.
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    HANDLE outputHandle = GetStdHandle(STD_OUTPUT_HANDLE);
    if (isWindowsConsoleHandle(outputHandle))
    {
        DWORD mode = 0;
        if (GetConsoleMode(outputHandle, &mode) != 0)
        {
            if (SetConsoleMode(outputHandle, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0)
            {
                windowsAnsiVirtualTerminalEnabled = true;
            }
        }
    }
    installWindowsUtf8ConsoleBuffers();
#endif

    if (!exitResetHookRegistered)
    {
        exitResetHookRegistered = true;
        std::atexit(resetConsoleAttributesOnExit);
    }

    installInterruptHandler();
}

void Console::installInterruptHandler()
{
    if (interruptHandlerInstalled)
    {
        return;
    }
    interruptHandlerInstalled = true;

#if defined(_WIN32)
    SetConsoleCtrlHandler(handleWindowsCtrlEvent, TRUE);
#else
    struct sigaction sa {};
    sa.sa_handler = handlePosixSigInt;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0; // Explicitly omit SA_RESTART so blocking reads return promptly on Ctrl+C.
    sigaction(SIGINT, &sa, nullptr);
#endif
}

bool Console::isInterruptPending()
{
    return pendingInterruptFlag != 0;
}

void Console::requestInterruptForTest()
{
    pendingInterruptFlag = 1;
}

void Console::clearInterruptForTest()
{
    pendingInterruptFlag = 0;
}

bool activeCombatLocked = false;

void Console::setActiveCombatLock(bool locked)
{
    activeCombatLocked = locked;
}

bool Console::isActiveCombatLocked()
{
    return activeCombatLocked;
}

bool ansiColorUserEnabled = true;
ConsolePauseMode activePauseMode = ConsolePauseMode::Normal;

bool Console::isAnsiStylingEnabled()
{
    if (!ansiColorUserEnabled)
    {
        return false;
    }

    if (activeCaptureDepth > 0)
    {
        return false;
    }

    if (UiBridge::isActive())
    {
        return true;
    }

    if (std::getenv("DINOTOFU_GUI_INPUT_MODE") != nullptr)
    {
        return false;
    }

    const char* noColor = std::getenv("NO_COLOR");
    if (noColor != nullptr && noColor[0] != '\0')
    {
        return false;
    }

#if defined(_WIN32)
    return windowsAnsiVirtualTerminalEnabled
        && isWindowsConsoleHandle(GetStdHandle(STD_OUTPUT_HANDLE));
#else
    if (isatty(STDOUT_FILENO) == 0)
    {
        return false;
    }

    const char* term = std::getenv("TERM");
    if (term != nullptr && std::string(term) == "dumb")
    {
        return false;
    }

    return true;
#endif
}

void Console::setAnsiColorUserEnabled(bool enabled)
{
    ansiColorUserEnabled = enabled;
}

bool Console::isAnsiColorUserEnabled()
{
    return ansiColorUserEnabled;
}

void Console::setPauseMode(ConsolePauseMode mode)
{
    activePauseMode = mode;
}

ConsolePauseMode Console::getPauseMode()
{
    return activePauseMode;
}

std::string Console::getPauseModeLabel()
{
    switch (activePauseMode)
    {
        case ConsolePauseMode::Fast: return "rapide";
        case ConsolePauseMode::Instant: return "instantané";
        case ConsolePauseMode::Normal:
        default: return "normal";
    }
}

// EN: clear declares or implements a focused behavior used by this module.
// FR: clear déclare ou implémente un comportement précis utilisé par ce module.
void Console::printLine(const std::string& text)
{
    if (UiBridge::isActive() && activeCaptureDepth == 0)
    {
        UiBridge::printLine(TerminalColorizer::colorize(UiLocalizationSystem::translate(text)));
        return;
    }
    std::cout << TerminalColorizer::colorize(UiLocalizationSystem::translate(text)) << std::endl;
}

void Console::useNormalTheme()
{
    activeConsoleTheme = ConsoleTheme::Normal;
    TerminalColorizer::setContext(TerminalColorContext::General);
    TerminalColorizer::clearEnemyNames();
    if (UiBridge::isActive())
    {
        UiBridge::clearCombatState();
        UiBridge::notifyThemeChanged(false);
        return;
    }
    applyConsoleTheme();
}

void Console::useCombatTheme()
{
    activeConsoleTheme = ConsoleTheme::Combat;
    TerminalColorizer::setContext(TerminalColorContext::Combat);
    if (UiBridge::isActive())
    {
        UiBridge::notifyThemeChanged(true);
        return;
    }
    applyConsoleTheme();
}

std::vector<std::string> Console::captureLines(const std::function<void()>& action)
{
    struct CaptureDepthGuard
    {
        CaptureDepthGuard() { ++activeCaptureDepth; }
        ~CaptureDepthGuard() { --activeCaptureDepth; }
    };

    CaptureDepthGuard guard;
    std::ostringstream capture;
    std::streambuf* previousBuffer = std::cout.rdbuf(capture.rdbuf());

    try
    {
        action();
    }
    catch (...)
    {
        std::cout.rdbuf(previousBuffer);
        throw;
    }

    std::cout.rdbuf(previousBuffer);

    std::vector<std::string> lines;
    std::istringstream input(capture.str());
    std::string line;

    while (std::getline(input, line))
    {
        if (!line.empty() && line.back() == '\r')
        {
            line.pop_back();
        }

        const auto first = std::find_if(line.begin(), line.end(), [](unsigned char c) {
            return !std::isspace(c);
        });

        if (first == line.end())
        {
            continue;
        }

        const auto last = std::find_if(line.rbegin(), line.rend(), [](unsigned char c) {
            return !std::isspace(c);
        }).base();

        lines.emplace_back(first, last);
    }

    return lines;
}

void Console::clear()
{
    if (UiBridge::isActive() && activeCaptureDepth == 0)
    {
        UiBridge::clear();
        return;
    }

    if (isAnsiStylingEnabled())
    {
        applyConsoleTheme();
        // \033[3J vide aussi le tampon de défilement (scrollback) sous Windows Terminal / Linux
        // pour éviter l'accumulation de kilomètres d'anciens écrans lors des vrais changements de menu.
        std::cout << "\033[3J\033[2J\033[H" << std::flush;
        return;
    }

#if defined(_WIN32)
    if (isWindowsConsoleHandle(GetStdHandle(STD_OUTPUT_HANDLE)))
    {
        const int clearResult = system("cls");
        (void)clearResult;
    }
#else
    if (isatty(STDOUT_FILENO) != 0)
    {
        const char* term = std::getenv("TERM");
        if (term != nullptr && std::string(term).empty() == false && std::string(term) != "dumb")
        {
            const int clearResult = system("clear");
            (void)clearResult;
            applyConsoleTheme();
            return;
        }
    }

    if (std::getenv("DINOTOFU_GUI_INPUT_MODE") == nullptr && activeCaptureDepth == 0)
    {
        std::cout << std::string(60, '\n');
    }
#endif
    applyConsoleTheme();
}

// EN: pauseSeconds declares or implements a focused behavior used by this module.
// FR: pauseSeconds déclare ou implémente un comportement précis utilisé par ce module.
void Console::pauseSeconds(int seconds)
{
    if (seconds <= 0 || activePauseMode == ConsolePauseMode::Instant)
    {
        return;
    }
    if (UiBridge::isActive())
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(std::min(250, seconds * 120)));
        return;
    }
    if (activePauseMode == ConsolePauseMode::Fast)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(seconds * 350));
        return;
    }
    std::this_thread::sleep_for(std::chrono::seconds(seconds));
}

// EN: flushAvailableInputBuffer declares or implements a focused behavior used by this module.
// FR: flushAvailableInputBuffer déclare ou implémente un comportement précis utilisé par ce module.
void Console::flushAvailableInputBuffer()
{
    while (std::cin.rdbuf()->in_avail() > 0)
    {
        std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    }
}

bool Console::consumeCancelledCtrlCFlag()
{
    const bool hit = cancelledCtrlCOccurred;
    cancelledCtrlCOccurred = false;
    return hit;
}

bool Console::consumeCtrlDProtectedFlag()
{
    const bool hit = ctrlDProtectionTriggered;
    ctrlDProtectionTriggered = false;
    return hit;
}

bool Console::consumeArrowNavigationUsedFlag()
{
    const bool hit = arrowNavigationUsed;
    arrowNavigationUsed = false;
    return hit;
}

bool Console::isInteractiveArrowMenuAvailable()
{
    if (guiInputModeEnabled() || activeCaptureDepth > 0)
    {
        return false;
    }
    if (!isUsingInteractiveStdin())
    {
        return false;
    }
#if defined(_WIN32)
    return isWindowsConsoleHandle(GetStdHandle(STD_OUTPUT_HANDLE));
#else
    return isatty(STDOUT_FILENO) != 0;
#endif
}

void Console::reapplyActiveTheme()
{
    applyConsoleTheme();
}

int Console::terminalWidth()
{
#if defined(_WIN32)
    CONSOLE_SCREEN_BUFFER_INFO csbi{};
    if (GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &csbi) != 0)
    {
        const int w = static_cast<int>(csbi.srWindow.Right - csbi.srWindow.Left + 1);
        if (w >= 40) return w;
    }
    return 100;
#else
    winsize ws{};
    if (::ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col >= 40)
    {
        return static_cast<int>(ws.ws_col);
    }
    return 100;
#endif
}

int Console::terminalHeight()
{
#if defined(_WIN32)
    CONSOLE_SCREEN_BUFFER_INFO csbi{};
    if (GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &csbi) != 0)
    {
        const int h = static_cast<int>(csbi.srWindow.Bottom - csbi.srWindow.Top + 1);
        if (h >= 12) return h;
    }
    return 30;
#else
    winsize ws{};
    if (::ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_row >= 12)
    {
        return static_cast<int>(ws.ws_row);
    }
    return 30;
#endif
}

void Console::handleInteractiveInterruptPrompt(bool fromCtrlD)
{
    pendingInterruptFlag = 1;
    if (confirmQuitOnInterrupt(fromCtrlD ? "Ctrl+D" : "Ctrl+C"))
    {
        throw ExitRequested();
    }
}

void Console::notifyInteractiveCtrlDBlocked()
{
    ctrlDProtectionTriggered = true;
}

ConsoleMenuKey Console::readInteractiveMenuKey(char& outChar)
{
    outChar = '\0';
    if (!isInteractiveArrowMenuAvailable())
    {
        return ConsoleMenuKey::None;
    }

#if defined(_WIN32)
    const int ch = _getch();
    if (ch == 3) return ConsoleMenuKey::CtrlC;
    if (ch == 4) return ConsoleMenuKey::CtrlD;
    if (ch == '\r' || ch == '\n') return ConsoleMenuKey::Enter;
    if (ch == 8 || ch == 127) return ConsoleMenuKey::Backspace;
    if (ch == 27) return ConsoleMenuKey::Escape;
    if (ch == 0 || ch == 224)
    {
        const int ext = _getch();
        if (ext == 72) { arrowNavigationUsed = true; return ConsoleMenuKey::Up; }
        if (ext == 80) { arrowNavigationUsed = true; return ConsoleMenuKey::Down; }
        if (ext == 75) { arrowNavigationUsed = true; return ConsoleMenuKey::Left; }
        if (ext == 77) { arrowNavigationUsed = true; return ConsoleMenuKey::Right; }
        return ConsoleMenuKey::None;
    }
    if (ch >= 32 && ch <= 126)
    {
        outChar = static_cast<char>(ch);
        return ConsoleMenuKey::Character;
    }
    return ConsoleMenuKey::None;
#else
    struct TermiosGuard
    {
        termios saved{};
        bool active = false;
        TermiosGuard()
        {
            if (::tcgetattr(STDIN_FILENO, &saved) == 0)
            {
                termios raw = saved;
                raw.c_lflag &= static_cast<tcflag_t>(~(ICANON | ECHO | ISIG));
                raw.c_cc[VMIN] = 1;
                raw.c_cc[VTIME] = 0;
                if (::tcsetattr(STDIN_FILENO, TCSANOW, &raw) == 0)
                {
                    active = true;
                }
            }
        }
        ~TermiosGuard()
        {
            if (active)
            {
                ::tcsetattr(STDIN_FILENO, TCSANOW, &saved);
            }
        }
    };

    auto readByteWithTimeoutMs = [](unsigned char& out, int timeoutMs) -> bool {
        fd_set set;
        FD_ZERO(&set);
        FD_SET(STDIN_FILENO, &set);
        timeval tv{};
        tv.tv_sec = timeoutMs / 1000;
        tv.tv_usec = (timeoutMs % 1000) * 1000;
        const int ready = ::select(STDIN_FILENO + 1, &set, nullptr, nullptr, &tv);
        if (ready <= 0) return false;
        return ::read(STDIN_FILENO, &out, 1) == 1;
    };

    TermiosGuard guard;
    if (!guard.active)
    {
        return ConsoleMenuKey::None;
    }

    unsigned char ch = 0;
    errno = 0;
    const ssize_t n = ::read(STDIN_FILENO, &ch, 1);
    if (pendingInterruptFlag != 0 || (n < 0 && errno == EINTR))
    {
        return ConsoleMenuKey::CtrlC;
    }
    if (n <= 0)
    {
        return ConsoleMenuKey::CtrlD;
    }

    if (ch == 3) return ConsoleMenuKey::CtrlC;
    if (ch == 4) return ConsoleMenuKey::CtrlD;
    if (ch == '\r' || ch == '\n') return ConsoleMenuKey::Enter;
    if (ch == 127 || ch == 8) return ConsoleMenuKey::Backspace;

    if (ch == 27)
    {
        unsigned char seq1 = 0;
        if (!readByteWithTimeoutMs(seq1, 35))
        {
            return ConsoleMenuKey::Escape;
        }
        if (seq1 == '[' || seq1 == 'O')
        {
            unsigned char seq2 = 0;
            if (readByteWithTimeoutMs(seq2, 35))
            {
                if (seq2 == 'A') { arrowNavigationUsed = true; return ConsoleMenuKey::Up; }
                if (seq2 == 'B') { arrowNavigationUsed = true; return ConsoleMenuKey::Down; }
                if (seq2 == 'C') { arrowNavigationUsed = true; return ConsoleMenuKey::Right; }
                if (seq2 == 'D') { arrowNavigationUsed = true; return ConsoleMenuKey::Left; }
            }
        }
        return ConsoleMenuKey::None;
    }

    if (ch >= 32 && ch <= 126)
    {
        outChar = static_cast<char>(ch);
        return ConsoleMenuKey::Character;
    }

    return ConsoleMenuKey::None;
#endif
}

bool Console::readLine(std::string& line, bool trimLeadingWhitespace)
{
    if (UiBridge::isActive())
    {
        const bool ok = UiBridge::readLine(line);
        if (ok && trimLeadingWhitespace)
        {
            trimLeadingWhitespaceInPlace(line);
        }
        return ok;
    }

    if (guiInputModeEnabled())
    {
        while (true)
        {
            if (tryConsumeGuiForceStopRequest())
            {
                std::exit(0);
            }

            if (tryReadGuiInputLine(line))
            {
                if (trimLeadingWhitespace)
                {
                    trimLeadingWhitespaceInPlace(line);
                }
                return true;
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(80));
        }
    }

    if (tryReadGuiInputLine(line))
    {
        if (trimLeadingWhitespace)
        {
            trimLeadingWhitespaceInPlace(line);
        }
        return true;
    }

    while (true)
    {
        if (pendingInterruptFlag != 0)
        {
            if (confirmQuitOnInterrupt())
            {
                throw ExitRequested();
            }
            continue;
        }

#if defined(_WIN32)
        if (std::cin.rdbuf() == originalCinBuffer && isWindowsConsoleHandle(GetStdHandle(STD_INPUT_HANDLE)))
        {
            if (readUtf8LineFromWindowsConsole(line))
            {
                consecutiveNonTtyEofs = 0;
                consecutiveRapidTtyEofs = 0;
                if (trimLeadingWhitespace)
                {
                    trimLeadingWhitespaceInPlace(line);
                }
                return true;
            }
            if (pendingInterruptFlag != 0)
            {
                if (confirmQuitOnInterrupt())
                {
                    throw ExitRequested();
                }
                continue;
            }
        }
#endif

        // EN: Always read a full line so pressing Enter on an empty line never blocks silently.
        // FR: Lit toujours une ligne complète pour éviter qu'un appui sur Entrée vide ne bloque silencieusement.
        errno = 0;
        if (!std::getline(std::cin, line))
        {
            const int savedErrno = errno;
            if (pendingInterruptFlag != 0)
            {
                if (confirmQuitOnInterrupt())
                {
                    throw ExitRequested();
                }
                continue;
            }

            // FR: Sur un vrai terminal interactif, Ctrl+D marque EOF sur stdin ET std::cin.
            // Il faut réinitialiser les deux (std::cin.clear + clearerr(stdin)) pour éviter
            // la boucle infinie de spam EOF.
            if (isUsingInteractiveStdin())
            {
                resetStdinErrorState();
                if (savedErrno == EIO || savedErrno == EBADF)
                {
                    throw ExitRequested();
                }

                const auto now = std::chrono::steady_clock::now();
                if (lastTtyEofTime.time_since_epoch().count() != 0
                    && std::chrono::duration_cast<std::chrono::milliseconds>(now - lastTtyEofTime).count() < 25)
                {
                    ++consecutiveRapidTtyEofs;
                }
                else
                {
                    consecutiveRapidTtyEofs = 1;
                }
                lastTtyEofTime = now;

                if (consecutiveRapidTtyEofs >= 4)
                {
                    throw ExitRequested();
                }

                ctrlDProtectionTriggered = true;
                if (confirmQuitOnInterrupt("Ctrl+D"))
                {
                    throw ExitRequested();
                }
                continue;
            }

            // FR: Entrée redirigée / pipe fermé : tolère quelques EOF pour les tests unitaires,
            // mais coupe proprement avant toute boucle infinie de spam.
            resetStdinErrorState();
            ++consecutiveNonTtyEofs;
            if (consecutiveNonTtyEofs >= 6)
            {
                consecutiveNonTtyEofs = 0;
                throw ExitRequested();
            }
            return false;
        }

        consecutiveNonTtyEofs = 0;
        consecutiveRapidTtyEofs = 0;

        if (!line.empty() && line.back() == '\r')
        {
            line.pop_back();
        }

        if (trimLeadingWhitespace)
        {
            trimLeadingWhitespaceInPlace(line);
        }

        return true;
    }
}

// EN: waitForEnter declares or implements a focused behavior used by this module.
// FR: waitForEnter déclare ou implémente un comportement précis utilisé par ce module.
void Console::waitForEnter()
{
    if (UiBridge::isActive())
    {
        UiBridge::waitForEnter();
        return;
    }

    // FR: si l'IG affiche un écran sans choix puis que le moteur attend Entrée,
    // on réexporte ce même écran avec un vrai bouton Continuer. Sans ça, la vue
    // peut rester bloquée sur une lecture seule, notamment après création/reprise.
    // EN: keep GUI wait screens actionable.
    GuiDebugExporter::exportContinueFromLastMenu("Valide pour continuer.");

    flushAvailableInputBuffer();

    std::cout << std::endl;
    std::cout << UiLocalizationSystem::translate("Appuie sur Entrée pour continuer...");
    std::cout.flush();

    std::string ligne;
    if (!guiInputModeEnabled() && !isUsingInteractiveStdin())
    {
        if (pendingInterruptFlag != 0)
        {
            if (confirmQuitOnInterrupt())
            {
                throw ExitRequested();
            }
        }
        else if (!tryReadGuiInputLine(ligne))
        {
            if (!std::getline(std::cin, ligne))
            {
                resetStdinErrorState();
            }
        }
    }
    else
    {
        readLine(ligne, false);
    }

    flushAvailableInputBuffer();

    std::cout << std::endl;
}

// EN: askNumberBetween declares or implements a focused behavior used by this module.
// FR: askNumberBetween déclare ou implémente un comportement précis utilisé par ce module.
int Console::askNumberBetween(int min, int max, const std::string& errorMessage)
{
    while (true)
    {
        std::string ligne;

        if (!readLine(ligne, true))
        {
            std::cin.clear();
            int fallbackChoice = (min <= 0 && 0 <= max) ? 0 : min;
            std::cout << "Entrée interrompue. Choix de secours appliqué." << std::endl;
            return fallbackChoice;
        }

        std::istringstream flux(ligne);

        int choice;
        char caractereEnTrop;

        if (!(flux >> choice))
        {
            std::cout << errorMessage << std::endl;
            std::cout << "> ";
            continue;
        }

        if (flux >> caractereEnTrop)
        {
            std::cout << errorMessage << std::endl;
            std::cout << "> ";
            continue;
        }

        if (choice < min || choice > max)
        {
            std::cout << errorMessage << std::endl;
            std::cout << "> ";
            continue;
        }

        flushAvailableInputBuffer();

        return choice;
    }
}
