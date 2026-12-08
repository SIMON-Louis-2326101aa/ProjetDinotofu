// EN: CharacterStatistics.hpp builds a structured long-term snapshot combining run metrics, D&D AC, and active oaths.
// FR: CharacterStatistics.hpp construit une fiche structurée long terme réunissant métriques de partie, CA D&D et serments actifs.
// English: This file belongs to Dinotofu. Code identifiers are written in English; player-facing text can stay in French.
// Français : Ce fichier appartient à Dinotofu. Les identifiants du code sont en anglais ; les textes affichés au joueur peuvent rester en français.

#ifndef INCLUDE_PROGRESSION_STATISTICS_CHARACTERSTATISTICS_HPP
#define INCLUDE_PROGRESSION_STATISTICS_CHARACTERSTATISTICS_HPP

#include "entity/Player.hpp"
#include "progression/DndSystem.hpp"
#include "progression/OathSystem.hpp"
#include "progression/statistics/RunStatistics.hpp"

#include <string>
#include <vector>

struct CharacterStatistics
{
    std::string characterName;
    std::string raceName;
    std::string className;
    int armorClass = 10;
    int activeOathCount = 0;
    RunStatistics run;

    static CharacterStatistics fromPlayer(const Player& player)
    {
        CharacterStatistics stats;
        stats.characterName = player.getName();
        stats.raceName = player.getRaceText();
        stats.className = player.getType();
        stats.armorClass = DndSystem::playerArmorClass(player);
        stats.activeOathCount = static_cast<int>(OathSystem::activeOathIds(player).size());
        stats.run = RunStatistics::fromPlayer(player);
        return stats;
    }

    std::vector<std::string> buildSummaryLines() const
    {
        std::vector<std::string> lines;
        lines.push_back(
            "Synthèse de carrière : " + characterName + " (" + raceName + " / " + className
            + ", niv. " + std::to_string(run.level) + ", CA " + std::to_string(armorClass) + ")."
        );
        lines.push_back(
            "Survie : " + std::to_string(run.survival.worldDaysSurvived) + " jour(s) monde | Temps réel : "
            + run.survival.formatPlayTime() + " | Serments actifs : " + std::to_string(activeOathCount) + "."
        );
        lines.push_back(
            "Bilan combat : " + std::to_string(run.victories) + " victoire(s), "
            + std::to_string(run.kills.enemiesKilled) + " ennemi(s), "
            + std::to_string(run.kills.bossesKilled) + " boss, "
            + std::to_string(run.escapes) + " fuite(s), "
            + std::to_string(run.deaths) + " chute(s)."
        );
        return lines;
    }
};

#endif
