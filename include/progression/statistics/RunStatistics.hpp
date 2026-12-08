// EN: RunStatistics.hpp captures per-run survival, combat, escape, and death metrics for one playable character.
// FR: RunStatistics.hpp regroupe les métriques de survie, combats, fuites et morts d'une partie pour un personnage.
// English: This file belongs to Dinotofu. Code identifiers are written in English; player-facing text can stay in French.
// Français : Ce fichier appartient à Dinotofu. Les identifiants du code sont en anglais ; les textes affichés au joueur peuvent rester en français.

#ifndef INCLUDE_PROGRESSION_STATISTICS_RUNSTATISTICS_HPP
#define INCLUDE_PROGRESSION_STATISTICS_RUNSTATISTICS_HPP

#include "entity/Player.hpp"
#include "progression/statistics/KillCounter.hpp"
#include "progression/statistics/SurvivalTimer.hpp"

#include <algorithm>

struct RunStatistics
{
    int level = 1;
    int victories = 0;
    int defeats = 0;
    int escapes = 0;
    int deaths = 0;
    SurvivalTimer survival;
    KillCounter kills;

    static RunStatistics fromPlayer(const Player& player)
    {
        RunStatistics stats;
        stats.level = std::max(1, player.getLevel());
        stats.victories = std::max(0, player.getVictories());
        stats.defeats = std::max(0, player.getDefeats());
        stats.escapes = std::max(0, player.getEscapes());
        stats.deaths = std::max(0, player.getDeaths());
        stats.survival = SurvivalTimer::fromPlayer(player);
        stats.kills = KillCounter::fromPlayer(player);
        return stats;
    }
};

#endif
