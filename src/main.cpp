// EN: main.cpp briefly defines this Dinotofu module and its responsibilities.
// FR: main.cpp résume brièvement ce module de Dinotofu et ses responsabilités.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#include "core/Game.hpp"
#include "core/Console.hpp"
#include "core/UiLocalizationSystem.hpp"
#include "core/VersionInfo.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(__linux__)
#include <linux/limits.h>
#include <sys/stat.h>
#include <unistd.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace
{
    // EN: Resolves the absolute path to the executable binary.
    // FR: Résout le chemin absolu vers le binaire exécutable.
    std::filesystem::path resolveExecutablePath(const char* argv0)
    {
#if defined(_WIN32)
        wchar_t buffer[MAX_PATH];
        DWORD length = GetModuleFileNameW(nullptr, buffer, MAX_PATH);
        if (length > 0 && length < MAX_PATH)
        {
            return std::filesystem::path(buffer);
        }
#elif defined(__linux__)
        char buffer[PATH_MAX];
        ssize_t len = readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
        if (len > 0)
        {
            buffer[len] = '\0';
            return std::filesystem::path(buffer);
        }
#elif defined(__APPLE__)
        char buffer[1024];
        uint32_t size = sizeof(buffer);
        if (_NSGetExecutablePath(buffer, &size) == 0)
        {
            return std::filesystem::weakly_canonical(std::filesystem::path(buffer));
        }
#endif
        if (argv0 != nullptr && argv0[0] != '\0')
        {
            std::error_code ec;
            auto candidate = std::filesystem::weakly_canonical(std::filesystem::path(argv0), ec);
            if (!ec && !candidate.empty())
            {
                return candidate;
            }
        }
        return {};
    }

    // EN: Anchors working directory to the game root so saves, logs and assets remain self-contained.
    // FR: Ancre le répertoire de travail sur la racine du jeu pour que sauvegardes, logs et assets restent autonomes.
    void initializeGameWorkingDirectory(const std::filesystem::path& exePath)
    {
        if (exePath.empty())
        {
            return;
        }

        std::error_code ec;
        const std::filesystem::path exeDir = exePath.parent_path();

        // 1. If assets/ is directly next to the executable:
        if (std::filesystem::is_directory(exeDir / "assets", ec))
        {
            std::filesystem::current_path(exeDir, ec);
            return;
        }

        // 2. If assets/ is inside data/assets (tidy release package):
        if (std::filesystem::is_directory(exeDir / "data" / "assets", ec))
        {
            std::filesystem::current_path(exeDir / "data", ec);
            return;
        }

        // 3. If the executable is in output/ or bin/ and assets/ is in the parent directory:
        const std::filesystem::path parentDir = exeDir.parent_path();
        if (!parentDir.empty() && std::filesystem::is_directory(parentDir / "assets", ec))
        {
            std::filesystem::current_path(parentDir, ec);
            return;
        }

        // 4. If the executable is in output/ or bin/ and assets/ is in parentDir/data/assets:
        if (!parentDir.empty() && std::filesystem::is_directory(parentDir / "data" / "assets", ec))
        {
            std::filesystem::current_path(parentDir / "data", ec);
            return;
        }

        // 5. Fallback: change directory to the executable's folder:
        std::filesystem::current_path(exeDir, ec);
    }

#if defined(__linux__) || defined(__APPLE__)
    // EN: Checks whether a binary exists in PATH and is executable.
    // FR: Vérifie si un binaire existe dans PATH et est exécutable.
    std::string findInPath(const std::string& binaryName)
    {
        const char* pathEnv = std::getenv("PATH");
        if (pathEnv == nullptr)
        {
            return {};
        }

        std::string pathStr(pathEnv);
        std::size_t start = 0;
        while (start <= pathStr.size())
        {
            std::size_t sep = pathStr.find(':', start);
            std::string dir = (sep == std::string::npos)
                ? pathStr.substr(start)
                : pathStr.substr(start, sep - start);
            if (!dir.empty())
            {
                std::string full = dir + "/" + binaryName;
                if (access(full.c_str(), X_OK) == 0)
                {
                    return full;
                }
            }
            if (sep == std::string::npos)
            {
                break;
            }
            start = sep + 1;
        }
        return {};
    }

    // EN: When double-clicked from a Linux/macOS file manager (no TTY, no stdin pipe/file),
    // relaunches Dinotofu inside an available system terminal window.
    // FR: Lors d'un double-clic depuis un gestionnaire de fichiers Linux/macOS (sans TTY ni pipe/fichier),
    // relance Dinotofu dans une fenêtre de terminal système disponible.
    bool tryRelaunchInSystemTerminal(const std::filesystem::path& exePath)
    {
        if (exePath.empty())
        {
            return false;
        }

        if (isatty(STDIN_FILENO) || isatty(STDOUT_FILENO))
        {
            return false;
        }

        if (std::getenv("DINOTOFU_TERMINAL_SPAWNED") != nullptr
            || std::getenv("DINOTOFU_NON_INTERACTIVE") != nullptr)
        {
            return false;
        }

        // Preserve automated pipes and redirected input files (e.g. tests or echo | ./Dinotofu).
        struct stat stdinStat {};
        if (fstat(STDIN_FILENO, &stdinStat) == 0)
        {
            if (S_ISFIFO(stdinStat.st_mode) || S_ISREG(stdinStat.st_mode))
            {
                return false;
            }
        }

        const std::string exeStr = exePath.string();
        std::error_code ec;
        const std::string workDir = std::filesystem::current_path(ec).string();

#if defined(__APPLE__)
        const std::string openBin = findInPath("open");
        if (openBin.empty())
        {
            return false;
        }

        pid_t pid = fork();
        if (pid == 0)
        {
            setenv("DINOTOFU_TERMINAL_SPAWNED", "1", 1);
            std::vector<char*> argvExec = {
                const_cast<char*>(openBin.c_str()),
                const_cast<char*>("-a"),
                const_cast<char*>("Terminal"),
                const_cast<char*>(exeStr.c_str()),
                nullptr
            };
            execv(openBin.c_str(), argvExec.data());
            _exit(127);
        }
        return pid > 0;
#else
        if (std::getenv("DISPLAY") == nullptr && std::getenv("WAYLAND_DISPLAY") == nullptr)
        {
            return false;
        }

        struct TerminalSpec
        {
            std::string bin;
            std::vector<std::string> prefixArgs;
        };

        std::string desktop;
        if (const char* envDesktop = std::getenv("XDG_CURRENT_DESKTOP"))
        {
            desktop = envDesktop;
            std::transform(desktop.begin(), desktop.end(), desktop.begin(),
                [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        }

        std::vector<TerminalSpec> candidates;
        if (desktop.find("kde") != std::string::npos || desktop.find("plasma") != std::string::npos)
        {
            candidates.push_back({"konsole", {"--workdir", workDir, "-e"}});
        }
        else if (desktop.find("gnome") != std::string::npos || desktop.find("ubuntu") != std::string::npos)
        {
            candidates.push_back({"gnome-terminal", {"--working-directory=" + workDir, "--"}});
        }

        const std::vector<TerminalSpec> genericCandidates = {
            {"konsole", {"--workdir", workDir, "-e"}},
            {"alacritty", {"--working-directory", workDir, "-e"}},
            {"kitty", {"--directory", workDir}},
            {"ghostty", {"-e"}},
            {"wezterm", {"start", "--cwd", workDir, "--"}},
            {"gnome-terminal", {"--working-directory=" + workDir, "--"}},
            {"xfce4-terminal", {"--working-directory", workDir, "-x"}},
            {"foot", {"-D", workDir}},
            {"tilix", {"-e"}},
            {"terminator", {"-x"}},
            {"lxterminal", {"-e"}},
            {"mate-terminal", {"-x"}},
            {"x-terminal-emulator", {"-e"}},
            {"xterm", {"-e"}},
        };
        candidates.insert(candidates.end(), genericCandidates.begin(), genericCandidates.end());

        for (const TerminalSpec& spec : candidates)
        {
            const std::string resolvedBin = findInPath(spec.bin);
            if (resolvedBin.empty())
            {
                continue;
            }

            pid_t pid = fork();
            if (pid == 0)
            {
                setsid();
                setenv("DINOTOFU_TERMINAL_SPAWNED", "1", 1);
                std::vector<std::string> storage;
                storage.push_back(resolvedBin);
                for (const std::string& arg : spec.prefixArgs)
                {
                    storage.push_back(arg);
                }
                storage.push_back(exeStr);

                std::vector<char*> argvExec;
                argvExec.reserve(storage.size() + 1);
                for (std::string& item : storage)
                {
                    argvExec.push_back(item.data());
                }
                argvExec.push_back(nullptr);

                execv(resolvedBin.c_str(), argvExec.data());
                _exit(127);
            }
            if (pid > 0)
            {
                return true;
            }
        }
        return false;
#endif
    }
#endif
}

// EN: main declares or implements a focused behavior used by this module.
// FR: main déclare ou implémente un comportement précis utilisé par ce module.
int main(int argc, char* argv[])
{
    const std::filesystem::path exePath = resolveExecutablePath(argc > 0 ? argv[0] : nullptr);
    initializeGameWorkingDirectory(exePath);

    Console::configureTerminalEncoding();

    if (argc > 1)
    {
        const std::string argument = argv[1];

        if (argument == "--version" || argument == "-v")
        {
            Console::printLine("Dinotofu V" + VersionInfo::currentVersion());
            return 0;
        }

        if (argument == "--encoding-check")
        {
            Console::printLine("Dinotofu V" + VersionInfo::currentVersion());
            Console::printLine("Contrôle encodage terminal : accents français, Épée, ténèbres, forêt, dégâts, Léthal.");
            Console::printLine("Si cette ligne est lisible, le terminal accepte correctement l'UTF-8 pour Dinotofu.");
            return 0;
        }

        if (argument == "--help" || argument == "-h")
        {
            Console::printLine("Dinotofu V" + VersionInfo::currentVersion());
            Console::printLine("Usage : ./Dinotofu [--version] [--encoding-check] [--help]");
            Console::printLine("Sans argument, le jeu se lance normalement.");
            return 0;
        }
    }

#if defined(__linux__) || defined(__APPLE__)
    if (tryRelaunchInSystemTerminal(exePath))
    {
        return 0;
    }
#endif

    UiLocalizationSystem::initializeFromGlobalPreferences();
    Console::useNormalTheme();

    try
    {
        Game jeu;
        jeu.run();
    }
    catch (const Console::ExitRequested&)
    {
        return 0;
    }

    return 0;
}
