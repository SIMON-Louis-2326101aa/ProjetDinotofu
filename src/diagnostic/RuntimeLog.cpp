// EN: RuntimeLog.cpp writes a lightweight local text log for testers.
// FR: RuntimeLog.cpp écrit un journal texte local léger pour les testeurs.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#include "diagnostic/RuntimeLog.hpp"
#include "core/AppPaths.hpp"

#include <chrono>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace
{
    bool runtimeLogEnabled()
    {
        const char* disabled = std::getenv("DINOTOFU_RUNTIME_LOG");
        if (disabled == nullptr)
        {
            return true;
        }

        const std::string value(disabled);
        return !(value == "0" || value == "false" || value == "FALSE" || value == "off" || value == "OFF");
    }

    std::string currentTimestamp()
    {
        const auto now = std::chrono::system_clock::now();
        const std::time_t nowTime = std::chrono::system_clock::to_time_t(now);
        std::tm localTime{};
#if defined(_WIN32)
        localtime_s(&localTime, &nowTime);
#else
        localtime_r(&nowTime, &localTime);
#endif
        std::ostringstream stream;
        stream << std::put_time(&localTime, "%Y-%m-%d %H:%M:%S");
        return stream.str();
    }

    std::filesystem::path logDirectory()
    {
        return std::filesystem::path(AppPaths::logsDirectory());
    }

    std::filesystem::path latestLogPath()
    {
        return logDirectory() / "dinotofu_session_latest.txt";
    }

    void ensureHeaderIfNeeded(const std::filesystem::path& path)
    {
        if (std::filesystem::exists(path) && std::filesystem::file_size(path) > 0)
        {
            return;
        }

        std::ofstream file(path, std::ios::app);
        file << "DINOTOFU - journal technique de session" << '\n';
        file << "Journal silencieux des actions, entrees clavier et signaux (utile en cas de diagnostic)." << '\n';
        file << "Il ne remplace pas une sauvegarde et peut etre supprime sans risque." << '\n';
        file << "---" << '\n';
    }
}

void RuntimeLog::recordScreen(
    const std::string& title,
    const std::string& screenId,
    const std::vector<std::string>& lines
)
{
    if (!runtimeLogEnabled())
    {
        return;
    }

    try
    {
        std::filesystem::create_directories(logDirectory());
        const std::filesystem::path path = latestLogPath();
        ensureHeaderIfNeeded(path);

        std::ofstream file(path, std::ios::app);
        if (!file)
        {
            return;
        }

        file << '[' << currentTimestamp() << "] ";
        file << title << " <" << screenId << '>' << '\n';
        for (const std::string& line : lines)
        {
            file << "  - " << line << '\n';
        }
        file << '\n';
    }
    catch (...)
    {
        // Logging must never crash the game.
    }
}

void RuntimeLog::recordWarning(
    const std::string& category,
    const std::string& message
)
{
    if (!runtimeLogEnabled())
    {
        return;
    }

    try
    {
        std::filesystem::create_directories(logDirectory());
        const std::filesystem::path path = latestLogPath();
        ensureHeaderIfNeeded(path);

        std::ofstream file(path, std::ios::app);
        if (!file)
        {
            return;
        }

        file << '[' << currentTimestamp() << "] [WARN:" << category << "] " << message << '\n';
    }
    catch (...)
    {
        // Logging must never crash the game.
    }
}

void RuntimeLog::recordInput(
    const std::string& inputType,
    const std::string& value,
    const std::string& context
)
{
    if (!runtimeLogEnabled()) return;
    try
    {
        std::filesystem::create_directories(logDirectory());
        const std::filesystem::path path = latestLogPath();
        ensureHeaderIfNeeded(path);
        std::ofstream file(path, std::ios::app);
        if (!file) return;
        file << '[' << currentTimestamp() << "] [INPUT:" << inputType << "] " << value;
        if (!context.empty()) file << " (" << context << ')';
        file << '\n';
    }
    catch (...) {}
}

void RuntimeLog::recordSignal(
    const std::string& signalName,
    const std::string& detail
)
{
    if (!runtimeLogEnabled()) return;
    try
    {
        std::filesystem::create_directories(logDirectory());
        const std::filesystem::path path = latestLogPath();
        ensureHeaderIfNeeded(path);
        std::ofstream file(path, std::ios::app);
        if (!file) return;
        file << '[' << currentTimestamp() << "] [SIGNAL:" << signalName << ']';
        if (!detail.empty()) file << ' ' << detail;
        file << '\n';
    }
    catch (...) {}
}

void RuntimeLog::recordAction(
    const std::string& category,
    const std::string& message
)
{
    if (!runtimeLogEnabled()) return;
    try
    {
        std::filesystem::create_directories(logDirectory());
        const std::filesystem::path path = latestLogPath();
        ensureHeaderIfNeeded(path);
        std::ofstream file(path, std::ios::app);
        if (!file) return;
        file << '[' << currentTimestamp() << "] [ACTION:" << category << "] " << message << '\n';
    }
    catch (...) {}
}

std::string RuntimeLog::currentLogPath()
{
    return latestLogPath().string();
}

bool RuntimeLog::exportAnonymizedDiagnosticReport(
    const std::string& version,
    const std::string& modeLabel,
    int playerLevel,
    const std::string& cityId,
    const std::string& playerNameToScrub,
    const std::string& accountNameToScrub,
    std::string& outReportPath
)
{
    try
    {
        std::filesystem::create_directories(logDirectory());
        const std::filesystem::path reportPath = logDirectory() / "dinotofu_diagnostic_report.txt";
        outReportPath = reportPath.string();

        auto scrubLine = [&](std::string line) -> std::string {
            auto replaceAll = [](std::string& s, const std::string& from, const std::string& to) {
                if (from.empty() || from.size() < 2) return;
                std::size_t pos = 0;
                while ((pos = s.find(from, pos)) != std::string::npos)
                {
                    s.replace(pos, from.size(), to);
                    pos += to.size();
                }
            };
            replaceAll(line, accountNameToScrub, "<compte>");
            replaceAll(line, playerNameToScrub, "<personnage>");
            // Scrub local filesystem paths and save filenames so usernames/folders never leak.
            const std::size_t savesPos = line.find("assets/saves");
            const std::size_t winSavesPos = line.find("assets\\saves");
            const std::size_t anchor = (savesPos != std::string::npos) ? savesPos : winSavesPos;
            if (anchor != std::string::npos)
            {
                const std::size_t colonPos = line.find("Chemin :");
                if (colonPos != std::string::npos)
                {
                    line = line.substr(0, colonPos) + "Chemin : <dossier_jeu>/assets/saves/<sauvegarde_masquee>.json";
                }
            }
            // Never leak hidden titles or secret codes into shared reports.
            if (line.find("TITRE") != std::string::npos && line.find("secret") != std::string::npos)
            {
                return "[entree masquee pour eviter tout spoiler]";
            }
            return line;
        };

        std::vector<std::string> recentLines;
        const std::filesystem::path srcLog = latestLogPath();
        if (std::filesystem::exists(srcLog))
        {
            std::ifstream in(srcLog);
            std::string line;
            while (std::getline(in, line))
            {
                recentLines.push_back(scrubLine(line));
            }
        }
        const std::size_t maxTail = 60;
        const std::size_t startIdx = (recentLines.size() > maxTail) ? (recentLines.size() - maxTail) : 0;

        std::ofstream out(reportPath, std::ios::trunc);
        if (!out) return false;

        out << "==================================================\n";
        out << "DINOTOFU - RAPPORT DE DIAGNOSTIC ANONYMISE\n";
        out << "==================================================\n";
        out << "Date/Heure      : " << currentTimestamp() << "\n";
        out << "Version         : " << version << "\n";
#if defined(_WIN32)
        out << "Plateforme      : Windows\n";
#elif defined(__APPLE__)
        out << "Plateforme      : macOS\n";
#else
        out << "Plateforme      : Linux\n";
#endif
        out << "Mode actif      : " << modeLabel << "\n";
        out << "Niveau          : " << playerLevel << "\n";
        out << "Ville courante  : " << (cityId.empty() ? "inconnue" : cityId) << "\n";
        out << "Donnees privees : exclues (aucune sauvegarde, aucun nom de compte/personnage, aucun spoiler)\n";
        out << "--------------------------------------------------\n";
        out << "Dernieres entrees techniques (" << (recentLines.size() - startIdx) << " lignes) :\n";
        for (std::size_t i = startIdx; i < recentLines.size(); ++i)
        {
            out << recentLines[i] << "\n";
        }
        return true;
    }
    catch (...)
    {
        return false;
    }
}
