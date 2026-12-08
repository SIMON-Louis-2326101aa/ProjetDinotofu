// EN: AccountStatisticsTracker.hpp aggregates fallen character records and legacy claims across an account.
// FR: AccountStatisticsTracker.hpp agrège les fiches de personnages tombés et les héritages récupérés à l'échelle d'un compte.
// English: This file belongs to Dinotofu. Code identifiers are written in English; player-facing text can stay in French.
// Français : Ce fichier appartient à Dinotofu. Les identifiants du code sont en anglais ; les textes affichés au joueur peuvent rester en français.

#ifndef INCLUDE_PROGRESSION_STATISTICS_ACCOUNTSTATISTICSTRACKER_HPP
#define INCLUDE_PROGRESSION_STATISTICS_ACCOUNTSTATISTICSTRACKER_HPP

#include "progression/statistics/DeathRecord.hpp"

#include <algorithm>
#include <string>
#include <vector>

struct AccountStatisticsSnapshot
{
    std::string accountName;
    int totalDeathRecords = 0;
    int permanentDeaths = 0;
    int claimedLegacies = 0;
    int highestFallenLevel = 0;
    int totalWorldDaysOfFallen = 0;
};

class AccountStatisticsTracker
{
public:
    static AccountStatisticsSnapshot summarizeRecords(
        const std::string& accountName,
        const std::vector<DeathRecordData>& records
    )
    {
        AccountStatisticsSnapshot snap;
        snap.accountName = accountName;
        snap.totalDeathRecords = static_cast<int>(records.size());
        for (const DeathRecordData& rec : records)
        {
            if (rec.permanentDeath)
            {
                ++snap.permanentDeaths;
            }
            if (rec.legacyClaimed)
            {
                ++snap.claimedLegacies;
            }
            snap.highestFallenLevel = std::max(snap.highestFallenLevel, rec.level);
            snap.totalWorldDaysOfFallen += std::max(0, rec.worldDaysSurvived);
        }
        return snap;
    }

    static AccountStatisticsSnapshot summarizeAccount(const std::string& accountName)
    {
        return summarizeRecords(accountName, DeathRecord::loadAllForAccount(accountName));
    }

    static std::vector<std::string> buildAccountSummaryLines(const std::string& accountName)
    {
        const AccountStatisticsSnapshot snap = summarizeAccount(accountName);
        std::vector<std::string> lines;
        lines.push_back(
            "Archives du compte " + (accountName.empty() ? std::string("actif") : accountName)
            + " : " + std::to_string(snap.totalDeathRecords) + " fiche(s) de chute dont "
            + std::to_string(snap.permanentDeaths) + " définitive(s)."
        );
        if (snap.totalDeathRecords > 0)
        {
            lines.push_back(
                "Plus haut niveau tombé : niv. " + std::to_string(snap.highestFallenLevel)
                + " | Héritages transmis : " + std::to_string(snap.claimedLegacies)
                + " | Jours cumulés : " + std::to_string(snap.totalWorldDaysOfFallen) + "."
            );
        }
        return lines;
    }
};

#endif
