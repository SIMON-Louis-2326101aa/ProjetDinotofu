// EN: TournamentSystem.hpp loads date-bounded tournament periods from TournamentDate.txt and checks active windows.
// FR: TournamentSystem.hpp charge les périodes de tournoi depuis TournamentDate.txt et détecte les fenêtres actives.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#ifndef INCLUDE_PROGRESSION_TOURNAMENTSYSTEM_HPP
#define INCLUDE_PROGRESSION_TOURNAMENTSYSTEM_HPP

#include "progression/DeathRuleMode.hpp"
#include "progression/DifficultyMode.hpp"

#include <string>
#include <vector>

class Player;

struct TournamentPeriod
{
    std::string id;
    std::string name;
    std::string startDate; // YYYY-MM-DD
    std::string endDate;   // YYYY-MM-DD
};

class TournamentSystem
{
public:
    static constexpr int GUILD_ANNOUNCE_WINDOW_DAYS = 14;

    static std::string defaultConfigPath();
    static std::string currentLocalDateIso();
    static bool isValidIsoDate(const std::string& isoDate);
    static int daysBetweenIsoDates(const std::string& fromIso, const std::string& toIso);
    static bool isTournamentEnded(
        const std::string& endDateIso,
        const std::string& referenceIsoDate = ""
    );

    static std::vector<TournamentPeriod> loadConfiguredTournaments(
        const std::string& configPath = "",
        const std::string& publicKeyHexOverride = ""
    );
    static bool findActiveTournament(
        TournamentPeriod& outPeriod,
        const std::string& configPath = "",
        const std::string& publicKeyHexOverride = ""
    );
    static bool findActiveTournamentForDate(
        const std::string& isoDate,
        TournamentPeriod& outPeriod,
        const std::string& configPath = "",
        const std::string& publicKeyHexOverride = ""
    );
    static bool findUpcomingOrActiveTournament(
        TournamentPeriod& outPeriod,
        int& outDaysUntilStart,
        int windowDays = GUILD_ANNOUNCE_WINDOW_DAYS,
        const std::string& configPath = "",
        const std::string& publicKeyHexOverride = ""
    );
    static bool findUpcomingOrActiveTournamentForDate(
        const std::string& isoDate,
        TournamentPeriod& outPeriod,
        int& outDaysUntilStart,
        int windowDays = GUILD_ANNOUNCE_WINDOW_DAYS,
        const std::string& configPath = "",
        const std::string& publicKeyHexOverride = ""
    );

    static bool exportTournamentScoreSheet(
        const Player& player,
        const std::string& accountName,
        DifficultyMode difficulty,
        DeathRuleMode deathRule,
        std::string& outExportPath
    );

    static std::string formatPeriodRange(
        const std::string& startDate,
        const std::string& endDate
    );
};

#endif
