// EN: KillCounter.hpp counts enemy, boss, and PvP victories from live player progression data.
// FR: KillCounter.hpp agrège les éliminations d'ennemis, de boss et de victoires JcJ depuis la progression réelle du joueur.
// English: This file belongs to Dinotofu. Code identifiers are written in English; player-facing text can stay in French.
// Français : Ce fichier appartient à Dinotofu. Les identifiants du code sont en anglais ; les textes affichés au joueur peuvent rester en français.

#ifndef INCLUDE_PROGRESSION_STATISTICS_KILLCOUNTER_HPP
#define INCLUDE_PROGRESSION_STATISTICS_KILLCOUNTER_HPP

#include "entity/Player.hpp"

#include <algorithm>

struct KillCounter
{
    int enemiesKilled = 0;
    int bossesKilled = 0;
    int pvpVictories = 0;

    static KillCounter fromPlayer(const Player& player)
    {
        KillCounter counter;
        counter.enemiesKilled = std::max(0, player.getEnemiesKilled());
        counter.bossesKilled = std::max(0, player.getBossesKilled());
        counter.pvpVictories = std::max(0, player.getPvpVictories());
        return counter;
    }

    int totalCombatEliminations() const
    {
        return enemiesKilled + bossesKilled + pvpVictories;
    }
};

#endif
