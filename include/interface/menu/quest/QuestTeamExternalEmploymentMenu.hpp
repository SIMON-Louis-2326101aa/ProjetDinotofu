// EN: External employer-team contract menu and field observation desk extracted from QuestTeamMenu.
// FR: Menu de contrat d'équipe employeuse externe et bureau d'observation de terrain extraits de QuestTeamMenu.

#pragma once

#include "quest/Quest.hpp"

#include <vector>

class Player;

namespace QuestTeamExternalMenu
{
    std::vector<Quest> collectActiveReadableQuests(const Player& player);
    void showExternalTeamEmploymentMenu(Player& player);
}
