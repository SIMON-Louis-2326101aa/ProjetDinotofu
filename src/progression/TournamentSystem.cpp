// EN: TournamentSystem.cpp parses TournamentDate.txt and evaluates active date windows for tournament characters.
// FR: TournamentSystem.cpp lit TournamentDate.txt et vérifie les fenêtres de dates actives pour les personnages tournoi.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#include "progression/TournamentSystem.hpp"

#include "core/AppPaths.hpp"
#include "core/VersionInfo.hpp"
#include "entity/Player.hpp"
#include "progression/DeathRuleRules.hpp"
#include "save/SaveManager.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

namespace
{
    std::string trimCopy(const std::string& raw)
    {
        std::size_t start = 0;
        while (start < raw.size() && std::isspace(static_cast<unsigned char>(raw[start])))
        {
            ++start;
        }
        std::size_t end = raw.size();
        while (end > start && std::isspace(static_cast<unsigned char>(raw[end - 1])))
        {
            --end;
        }
        return raw.substr(start, end - start);
    }

    std::vector<std::string> splitPipes(const std::string& line)
    {
        std::vector<std::string> parts;
        std::size_t start = 0;
        while (start <= line.size())
        {
            const std::size_t pos = line.find('|', start);
            if (pos == std::string::npos)
            {
                parts.push_back(trimCopy(line.substr(start)));
                break;
            }
            parts.push_back(trimCopy(line.substr(start, pos - start)));
            start = pos + 1;
        }
        return parts;
    }

    bool isLeapYear(int year)
    {
        return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
    }

    int daysInMonth(int year, int month)
    {
        static const int kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
        if (month < 1 || month > 12) return 0;
        if (month == 2 && isLeapYear(year)) return 29;
        return kDays[month - 1];
    }

    // Conversion exacte calendrier civil -> nombre de jours depuis epoch (algorithme Howard Hinnant).
    long long civilDateToSerialDays(int y, int m, int d)
    {
        y -= (m <= 2) ? 1 : 0;
        const long long era = (y >= 0 ? y : y - 399) / 400;
        const unsigned yoe = static_cast<unsigned>(y - era * 400);
        const unsigned doy = (153 * static_cast<unsigned>(m + (m > 2 ? -3 : 9)) + 2) / 5 + static_cast<unsigned>(d) - 1;
        const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
        return era * 146097 + static_cast<long long>(doe) - 719468;
    }

    std::string difficultyNameForReport(DifficultyMode d)
    {
        switch (d)
        {
            case DifficultyMode::Easy: return "Facile";
            case DifficultyMode::Normal: return "Normal";
            case DifficultyMode::Hard: return "Difficile";
            case DifficultyMode::Nightmare: return "Cauchemar";
            case DifficultyMode::Lethal: return "Léthal";
            default: return "Normal";
        }
    }

    std::string computeFnv1aSignature(const std::string& payload)
    {
        std::uint64_t hash = 14695981039346656037ULL;
        for (unsigned char c : payload)
        {
            hash ^= static_cast<std::uint64_t>(c);
            hash *= 1099511628211ULL;
        }
        std::ostringstream oss;
        oss << std::uppercase << std::hex << std::setfill('0') << std::setw(16) << hash;
        return oss.str();
    }
}

std::string TournamentSystem::defaultConfigPath()
{
    return AppPaths::assetsPath("config/TournamentDate.txt");
}

std::string TournamentSystem::currentLocalDateIso()
{
    const std::time_t now = std::time(nullptr);
    std::tm localTm{};
#if defined(_WIN32)
    localtime_s(&localTm, &now);
#else
    localtime_r(&now, &localTm);
#endif
    std::ostringstream oss;
    oss << std::setfill('0')
        << std::setw(4) << (localTm.tm_year + 1900) << '-'
        << std::setw(2) << (localTm.tm_mon + 1) << '-'
        << std::setw(2) << localTm.tm_mday;
    return oss.str();
}

bool TournamentSystem::isValidIsoDate(const std::string& isoDate)
{
    if (isoDate.size() != 10 || isoDate[4] != '-' || isoDate[7] != '-')
    {
        return false;
    }
    for (std::size_t i = 0; i < isoDate.size(); ++i)
    {
        if (i == 4 || i == 7) continue;
        if (!std::isdigit(static_cast<unsigned char>(isoDate[i]))) return false;
    }
    try
    {
        const int year = std::stoi(isoDate.substr(0, 4));
        const int month = std::stoi(isoDate.substr(5, 2));
        const int day = std::stoi(isoDate.substr(8, 2));
        if (year < 1970 || year > 9999) return false;
        const int maxDay = daysInMonth(year, month);
        return day >= 1 && day <= maxDay;
    }
    catch (...)
    {
        return false;
    }
}

std::vector<TournamentPeriod> TournamentSystem::loadConfiguredTournaments(const std::string& configPath)
{
    std::vector<TournamentPeriod> periods;
    const std::string resolvedPath = configPath.empty() ? defaultConfigPath() : configPath;
    std::ifstream in(resolvedPath);
    if (!in.is_open())
    {
        return periods;
    }

    std::string line;
    int autoIndex = 0;
    while (std::getline(in, line))
    {
        const std::string cleaned = trimCopy(line);
        if (cleaned.empty() || cleaned[0] == '#' || cleaned[0] == ';')
        {
            continue;
        }
        if (cleaned.size() >= 2 && cleaned[0] == '/' && cleaned[1] == '/')
        {
            continue;
        }

        const std::vector<std::string> parts = splitPipes(cleaned);
        TournamentPeriod period;
        if (parts.size() >= 4)
        {
            period.id = parts[0];
            period.name = parts[1];
            period.startDate = parts[2];
            period.endDate = parts[3];
        }
        else if (parts.size() == 3)
        {
            // Tolère aussi : NOM | YYYY-MM-DD | YYYY-MM-DD
            ++autoIndex;
            period.id = "tournament_" + parts[1] + "_" + std::to_string(autoIndex);
            period.name = parts[0];
            period.startDate = parts[1];
            period.endDate = parts[2];
        }
        else if (parts.size() == 2)
        {
            // Tolère aussi : YYYY-MM-DD | YYYY-MM-DD
            ++autoIndex;
            period.id = "tournament_" + parts[0] + "_" + parts[1];
            period.name = "Tournoi " + parts[0];
            period.startDate = parts[0];
            period.endDate = parts[1];
        }
        else
        {
            continue;
        }

        if (!isValidIsoDate(period.startDate) || !isValidIsoDate(period.endDate))
        {
            continue;
        }
        if (period.startDate > period.endDate)
        {
            std::swap(period.startDate, period.endDate);
        }
        if (period.name.empty())
        {
            period.name = period.id.empty() ? ("Tournoi " + period.startDate) : period.id;
        }
        if (period.id.empty())
        {
            period.id = "tournament_" + period.startDate + "_" + period.endDate;
        }
        periods.push_back(std::move(period));
    }

    return periods;
}

bool TournamentSystem::findActiveTournament(
    TournamentPeriod& outPeriod,
    const std::string& configPath
)
{
    return findActiveTournamentForDate(currentLocalDateIso(), outPeriod, configPath);
}

bool TournamentSystem::findActiveTournamentForDate(
    const std::string& isoDate,
    TournamentPeriod& outPeriod,
    const std::string& configPath
)
{
    outPeriod = TournamentPeriod();
    if (!isValidIsoDate(isoDate))
    {
        return false;
    }

    const std::vector<TournamentPeriod> configured = loadConfiguredTournaments(configPath);
    for (const TournamentPeriod& period : configured)
    {
        if (isoDate >= period.startDate && isoDate <= period.endDate)
        {
            outPeriod = period;
            return true;
        }
    }
    return false;
}

int TournamentSystem::daysBetweenIsoDates(const std::string& fromIso, const std::string& toIso)
{
    if (!isValidIsoDate(fromIso) || !isValidIsoDate(toIso))
    {
        return 0;
    }
    const long long fromSerial = civilDateToSerialDays(
        std::stoi(fromIso.substr(0, 4)),
        std::stoi(fromIso.substr(5, 2)),
        std::stoi(fromIso.substr(8, 2))
    );
    const long long toSerial = civilDateToSerialDays(
        std::stoi(toIso.substr(0, 4)),
        std::stoi(toIso.substr(5, 2)),
        std::stoi(toIso.substr(8, 2))
    );
    return static_cast<int>(toSerial - fromSerial);
}

bool TournamentSystem::isTournamentEnded(
    const std::string& endDateIso,
    const std::string& referenceIsoDate
)
{
    if (!isValidIsoDate(endDateIso))
    {
        return false;
    }
    const std::string today = referenceIsoDate.empty() ? currentLocalDateIso() : referenceIsoDate;
    if (!isValidIsoDate(today))
    {
        return false;
    }
    return today > endDateIso;
}

bool TournamentSystem::findUpcomingOrActiveTournament(
    TournamentPeriod& outPeriod,
    int& outDaysUntilStart,
    int windowDays,
    const std::string& configPath
)
{
    return findUpcomingOrActiveTournamentForDate(
        currentLocalDateIso(),
        outPeriod,
        outDaysUntilStart,
        windowDays,
        configPath
    );
}

bool TournamentSystem::findUpcomingOrActiveTournamentForDate(
    const std::string& isoDate,
    TournamentPeriod& outPeriod,
    int& outDaysUntilStart,
    int windowDays,
    const std::string& configPath
)
{
    outPeriod = TournamentPeriod();
    outDaysUntilStart = -1;
    if (!isValidIsoDate(isoDate))
    {
        return false;
    }

    // 1. Priorité absolue à un tournoi actuellement en cours.
    if (findActiveTournamentForDate(isoDate, outPeriod, configPath))
    {
        outDaysUntilStart = 0;
        return true;
    }

    // 2. Sinon, cherche le prochain tournoi prévu dans la fenêtre de 1..windowDays jours (ex. 1 à 2 semaines).
    const int clampedWindow = std::max(1, windowDays);
    const std::vector<TournamentPeriod> configured = loadConfiguredTournaments(configPath);
    bool found = false;
    int bestDays = clampedWindow + 1;
    for (const TournamentPeriod& period : configured)
    {
        const int delta = daysBetweenIsoDates(isoDate, period.startDate);
        if (delta >= 1 && delta <= clampedWindow && delta < bestDays)
        {
            bestDays = delta;
            outPeriod = period;
            outDaysUntilStart = delta;
            found = true;
        }
    }
    return found;
}

bool TournamentSystem::exportTournamentScoreSheet(
    const Player& player,
    const std::string& accountName,
    DifficultyMode difficulty,
    DeathRuleMode deathRule,
    std::string& outExportPath
)
{
    outExportPath.clear();
    if (!player.isTournamentCharacter())
    {
        return false;
    }

    namespace fs = std::filesystem;
    const fs::path exportDir = fs::path(AppPaths::savesRoot()) / "tournament_scores";
    std::error_code ec;
    fs::create_directories(exportDir, ec);
    if (ec)
    {
        return false;
    }

    const std::string safeTourney = SaveManager::buildSafeFileName(
        player.getTournamentId().empty() ? player.getTournamentName() : player.getTournamentId()
    );
    const std::string safeAccount = SaveManager::buildSafeFileName(accountName.empty() ? "local" : accountName);
    const std::string safeChar = SaveManager::buildSafeFileName(player.getName());
    const fs::path targetPath = exportDir / (safeTourney + "__" + safeAccount + "__" + safeChar + ".txt");

    const std::string today = currentLocalDateIso();
    const bool ended = isTournamentEnded(player.getTournamentEndDate(), today);
    const std::string exportedAt = VersionInfo::currentDateTimeText();

    const std::vector<AccountTournamentTitleInfo> accountTourneyTitles =
        SaveManager::getAccountTournamentTitleDetails(accountName);
    std::vector<AccountTournamentTitleInfo> matchingTitles;
    for (const AccountTournamentTitleInfo& t : accountTourneyTitles)
    {
        if (t.tournamentId == player.getTournamentId() && t.characterName == player.getName())
        {
            matchingTitles.push_back(t);
        }
    }

    std::ostringstream body;
    body << "=====================================================\n";
    body << "DINOTOFU — FICHE DE SCORE OFFICIELLE DE TOURNOI\n";
    body << "=====================================================\n";
    body << "Version du jeu     : V" << VersionInfo::currentVersion() << "\n";
    body << "Exporté le         : " << exportedAt << "\n";
    body << "Tournoi            : " << player.getTournamentName() << " [" << player.getTournamentId() << "]\n";
    body << "Période officielle : " << formatPeriodRange(player.getTournamentStartDate(), player.getTournamentEndDate()) << "\n";
    body << "Statut période     : " << (ended ? "CLÔTURÉ (titres figés à la date de fin)" : "EN COURS") << "\n";
    body << "-----------------------------------------------------\n";
    body << "Compte             : " << (accountName.empty() ? "local" : accountName) << "\n";
    body << "Personnage         : " << player.getName() << "\n";
    body << "Race / Classe      : " << player.getRaceText() << " / " << player.getType() << "\n";
    body << "Difficulté         : " << difficultyNameForReport(difficulty)
         << " | Règle de mort : " << DeathRuleRules::displayName(deathRule) << "\n";
    body << "Altération / Cheat : " << (player.isAlteredByCheats() ? "OUI (DISQUALIFIÉ)" : "NON (CERTIFIÉ PROPRE)") << "\n";
    body << "-----------------------------------------------------\n";
    body << "Niveau atteint     : " << player.getLevel() << "\n";
    body << "Victoires          : " << player.getVictories() << "\n";
    body << "Défaites           : " << player.getDefeats() << "\n";
    body << "Morts              : " << player.getDeaths() << "\n";
    body << "Fuites             : " << player.getEscapes() << "\n";
    body << "Ennemis vaincus    : " << player.getEnemiesKilled() << "\n";
    body << "Boss vaincus       : " << player.getBossesKilled() << "\n";
    body << "Jours vécus (jeu)  : " << player.getWorldDaysElapsed() << "\n";
    body << "-----------------------------------------------------\n";
    body << "Titres certifiés pendant la période du tournoi (" << matchingTitles.size() << ") :\n";
    if (matchingTitles.empty())
    {
        body << "  - Aucun titre de tournoi enregistré pour le moment.\n";
    }
    else
    {
        for (const AccountTournamentTitleInfo& t : matchingTitles)
        {
            body << "  - " << t.name << " (" << (t.unlockedAt.empty() ? "date inconnue" : t.unlockedAt) << ")\n";
        }
    }

    const std::string payload = body.str();
    const std::string signature = computeFnv1aSignature(payload);

    std::ofstream out(targetPath, std::ios::trunc);
    out.imbue(std::locale::classic());
    if (!out.is_open())
    {
        return false;
    }
    out << payload;
    out << "-----------------------------------------------------\n";
    out << "Empreinte de vérification : DTF-TRN-" << signature << "\n";
    out << "=====================================================\n";
    out.flush();
    if (!out)
    {
        return false;
    }

    outExportPath = targetPath.string();
    return true;
}

std::string TournamentSystem::formatPeriodRange(
    const std::string& startDate,
    const std::string& endDate
)
{
    if (startDate.empty() && endDate.empty())
    {
        return "dates non précisées";
    }
    if (endDate.empty())
    {
        return "à partir du " + startDate;
    }
    if (startDate.empty())
    {
        return "jusqu'au " + endDate;
    }
    return "du " + startDate + " au " + endDate;
}
