// EN: DeathRecord.hpp stores structured, persistent death records and builds narrated death summaries for Mortal/Lethal and archival views.
// FR: DeathRecord.hpp stocke des fiches de mort structurées et persistantes et génère la mort racontée pour Mortel/Léthal et les archives.
// English: This file belongs to Dinotofu. Code identifiers are written in English; player-facing text can stay in French.
// Français : Ce fichier appartient à Dinotofu. Les identifiants du code sont en anglais ; les textes affichés au joueur peuvent rester en français.

#ifndef INCLUDE_PROGRESSION_STATISTICS_DEATHRECORD_HPP
#define INCLUDE_PROGRESSION_STATISTICS_DEATHRECORD_HPP

#include "progression/DeathRuleMode.hpp"
#include "progression/DifficultyMode.hpp"

#include <string>
#include <vector>

class Player;

struct DeathRecordData
{
    std::string accountName;
    std::string characterName;
    std::string raceName;
    std::string className;
    int level = 1;
    int worldDaysSurvived = 0;
    std::string cityId;
    std::string cityName;
    std::string locationContext;
    std::string cause;
    std::string killerName;
    std::string difficultyLabel;
    std::string deathRuleLabel;
    bool permanentDeath = false;
    std::string equippedWeaponName;
    std::string equippedArmorName;
    std::string activeOathsSummary;
    std::string epitaph;
    bool legacyClaimed = false;
    std::string legacyClaimedBy;
    std::string recordFilePath;
};

class DeathRecord
{
public:
    static DeathRecordData buildFromPlayer(
        const Player& player,
        const std::string& accountName,
        DifficultyMode difficulty,
        DeathRuleMode deathRule,
        const std::string& cause,
        const std::string& killerName,
        const std::string& locationContext
    );

    static std::vector<std::string> buildNarratedDeathLines(const DeathRecordData& record);

    static std::string defaultDirectory();
    static std::string buildRecordPath(
        const std::string& directoryPath,
        const std::string& accountName,
        const std::string& characterName
    );

    static bool saveToDirectory(const DeathRecordData& record, const std::string& directoryPath);
    static bool saveForAccount(const DeathRecordData& record);

    static std::vector<DeathRecordData> loadAllFromDirectory(
        const std::string& directoryPath,
        const std::string& accountName
    );
    static std::vector<DeathRecordData> loadAllForAccount(const std::string& accountName);

    static bool markLegacyClaimed(const std::string& recordFilePath, const std::string& heirName);
};

#endif
