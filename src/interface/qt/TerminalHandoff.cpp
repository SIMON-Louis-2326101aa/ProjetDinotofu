// EN: Cross-platform helper to hand off cleanly from the Qt6 GUI to the Terminal binary (Windows, Linux, macOS).
// FR: Utilitaire multiplateforme pour basculer proprement de l'interface Qt6 vers le binaire Terminal (Windows, Linux, macOS).

#include "TerminalHandoff.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QStringList>

#include <cstdlib>
#include <vector>

#if !defined(_WIN32)
#include <unistd.h>
#endif

namespace TerminalHandoff
{
    bool isLaunchedByLauncher()
    {
        const char* envValue = std::getenv("DINOTOFU_LAUNCHER_HANDOFF");
        return envValue != nullptr && std::string(envValue) == "1";
    }

    std::string findTerminalExecutable()
    {
        const QString appDir = QCoreApplication::applicationDirPath();
        const QString cwd = QDir::currentPath();

#if defined(_WIN32)
        const QStringList candidates = {
            appDir + "/Dinotofu.exe",
            appDir + "/../Dinotofu.exe",
            cwd + "/output/Dinotofu.exe",
            cwd + "/Dinotofu.exe",
        };
#else
        const QStringList candidates = {
            appDir + "/Dinotofu",
            appDir + "/../Dinotofu",
            cwd + "/output/Dinotofu",
            cwd + "/Dinotofu",
        };
#endif

        for (const QString& candidate : candidates)
        {
            const QFileInfo info(candidate);
            if (info.exists() && info.isFile() && info.isExecutable())
            {
                return info.canonicalFilePath().toStdString();
            }
        }

        return {};
    }

    void requestSwitchToTerminal()
    {
        QCoreApplication::exit(kSwitchToTerminalExitCode);
    }

    int performStandaloneHandoff(int argc, char* argv[])
    {
        (void)argc;
        (void)argv;

        const std::string executable = findTerminalExecutable();
        if (executable.empty())
        {
            return 0;
        }

        const QFileInfo exeInfo(QString::fromStdString(executable));
        QDir workDir = exeInfo.dir();
        if (workDir.dirName() == "output")
        {
            workDir.cdUp();
        }
        const QString workingDirectory = workDir.absolutePath();

#if defined(_WIN32)
        QProcess::startDetached(
            "cmd.exe",
            QStringList{"/c", "start", "", QString::fromStdString(executable)},
            workingDirectory
        );
        return 0;
#elif defined(__APPLE__)
        if (isatty(STDIN_FILENO) && isatty(STDOUT_FILENO))
        {
            if (chdir(workingDirectory.toUtf8().constData()) == 0)
            {
                std::vector<char*> args;
                args.push_back(const_cast<char*>(executable.c_str()));
                args.push_back(nullptr);
                execv(executable.c_str(), args.data());
            }
            return 0;
        }
        QProcess::startDetached(
            "open",
            QStringList{"-a", "Terminal", QString::fromStdString(executable)},
            workingDirectory
        );
        return 0;
#else
        if (isatty(STDIN_FILENO) && isatty(STDOUT_FILENO))
        {
            if (chdir(workingDirectory.toUtf8().constData()) == 0)
            {
                std::vector<char*> args;
                args.push_back(const_cast<char*>(executable.c_str()));
                args.push_back(nullptr);
                execv(executable.c_str(), args.data());
            }
            return 0;
        }

        struct TerminalCandidate
        {
            const char* binary;
            QStringList prefixArgs;
        };

        const char* desktopEnv = std::getenv("XDG_CURRENT_DESKTOP");
        const QString desktop = desktopEnv ? QString::fromUtf8(desktopEnv).toLower() : QString();

        std::vector<TerminalCandidate> terminals;
        if (desktop.contains("kde") || desktop.contains("plasma"))
        {
            terminals.push_back({"konsole", {"--workdir", workingDirectory, "-e"}});
        }
        else if (desktop.contains("gnome") || desktop.contains("ubuntu"))
        {
            terminals.push_back({"gnome-terminal", {"--working-directory=" + workingDirectory, "--"}});
        }

        const std::vector<TerminalCandidate> genericTerminals = {
            {"konsole", {"--workdir", workingDirectory, "-e"}},
            {"alacritty", {"--working-directory", workingDirectory, "-e"}},
            {"kitty", {"--directory", workingDirectory}},
            {"ghostty", {"-e"}},
            {"wezterm", {"start", "--cwd", workingDirectory, "--"}},
            {"gnome-terminal", {"--working-directory=" + workingDirectory, "--"}},
            {"xfce4-terminal", {"--working-directory", workingDirectory, "-x"}},
            {"foot", {"-D", workingDirectory}},
            {"tilix", {"-e"}},
            {"terminator", {"-x"}},
            {"lxterminal", {"-e"}},
            {"mate-terminal", {"-x"}},
            {"x-terminal-emulator", {"-e"}},
            {"xterm", {"-e"}},
        };
        terminals.insert(terminals.end(), genericTerminals.begin(), genericTerminals.end());

        for (const TerminalCandidate& candidate : terminals)
        {
            const QString found = QStandardPaths::findExecutable(candidate.binary);
            if (found.isEmpty())
            {
                continue;
            }

            QStringList fullArgs = candidate.prefixArgs;
            fullArgs << QString::fromStdString(executable);
            if (QProcess::startDetached(found, fullArgs, workingDirectory))
            {
                return 0;
            }
        }

        return 0;
#endif
    }
}
