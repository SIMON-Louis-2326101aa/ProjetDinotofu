// EN: SurvivalTimer.hpp tracks and formats world days survived and real play time for a character or run.
// FR: SurvivalTimer.hpp suit et formate les jours monde survécus ainsi que le temps réel de jeu d'un personnage ou d'une partie.
// English: This file belongs to Dinotofu. Code identifiers are written in English; player-facing text can stay in French.
// Français : Ce fichier appartient à Dinotofu. Les identifiants du code sont en anglais ; les textes affichés au joueur peuvent rester en français.

#ifndef INCLUDE_PROGRESSION_STATISTICS_SURVIVALTIMER_HPP
#define INCLUDE_PROGRESSION_STATISTICS_SURVIVALTIMER_HPP

#include "entity/Player.hpp"

#include <algorithm>
#include <string>

struct SurvivalTimer
{
    int worldDaysSurvived = 0;
    long long realPlayTimeSeconds = 0;

    static SurvivalTimer fromPlayer(const Player& player)
    {
        SurvivalTimer timer;
        timer.worldDaysSurvived = std::max(0, player.getWorldDaysElapsed());
        timer.realPlayTimeSeconds = std::max(0LL, player.getRealPlayTimeSeconds());
        return timer;
    }

    std::string formatPlayTime() const
    {
        const long long total = std::max(0LL, realPlayTimeSeconds);
        const long long hours = total / 3600;
        const long long minutes = (total % 3600) / 60;
        const long long seconds = total % 60;
        if (hours > 0)
        {
            return std::to_string(hours) + "h " + std::to_string(minutes) + "m";
        }
        if (minutes > 0)
        {
            return std::to_string(minutes) + "m " + std::to_string(seconds) + "s";
        }
        return std::to_string(seconds) + "s";
    }
};

#endif
