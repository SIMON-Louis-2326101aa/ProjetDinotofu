// EN: DeathStatisticsMenu.hpp displays character scars/trauma, persistent account DeathRecords, and Mortal/Lethal tomb legacy interactions.
// FR: DeathStatisticsMenu.hpp affiche les cicatrices/traumatismes du personnage, les DeathRecords persistants du compte et l'héritage des tombes en Mortel/Léthal.
// English: This file belongs to Dinotofu. Code identifiers are written in English; player-facing text can stay in French.
// Français : Ce fichier appartient à Dinotofu. Les identifiants du code sont en anglais ; les textes affichés au joueur peuvent rester en français.

#ifndef INCLUDE_INTERFACE_MENU_PROGRESSION_DEATHSTATISTICSMENU_HPP
#define INCLUDE_INTERFACE_MENU_PROGRESSION_DEATHSTATISTICSMENU_HPP

#include "progression/DeathRuleMode.hpp"
#include "progression/DifficultyMode.hpp"

#include <string>

class Player;

class DeathStatisticsMenu
{
public:
    static void open(
        Player& player,
        const std::string& accountName,
        DifficultyMode difficulty,
        DeathRuleMode deathRule
    );
};

#endif
