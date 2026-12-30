// EN: LivingWorldPulseSystem provides parallel world progression (10-tier renown era, NPC/caravan news across the 10 cities, and regional tension hints) without artificial flat enemy scaling.
// FR: LivingWorldPulseSystem fait vivre le monde en parallèle du joueur (ère de renommée sur 10 paliers, nouvelles des PNJ/caravanes entre les 10 villes et tensions régionales) sans scaling plat artificiel.

#ifndef INCLUDE_WORLD_LIVINGWORLDPULSESYSTEM_HPP
#define INCLUDE_WORLD_LIVINGWORLDPULSESYSTEM_HPP

#include "entity/Player.hpp"

#include <string>
#include <vector>

struct LivingWorldBulletin
{
    int worldTier = 1; // 1..10
    std::string eraLabel;
    std::string renownLine;
    std::string npcMovementLine;
    std::string regionalEventLine;
    std::string highlightedCityId;
};

class LivingWorldPulseSystem
{
public:
    static LivingWorldBulletin bulletinFor(const Player& player);
    static std::vector<std::string> buildCompactWorldLines(const Player& player);
};

#endif
