// EN: TurnOrder.hpp provides inline helpers to classify combat initiative identifiers.
// FR: TurnOrder.hpp fournit des aides inline pour identifier le camp d'un identifiant d'initiative.

#ifndef INCLUDE_COMBAT_GROUP_TURNORDER_HPP
#define INCLUDE_COMBAT_GROUP_TURNORDER_HPP

#include <string>

class TurnOrder
{
public:
    static inline bool isPlayer(const std::string& id) { return id.rfind("player:", 0) == 0; }
    static inline bool isSummonGroup(const std::string& id) { return id.rfind("summons:", 0) == 0; }
    static inline bool isEnemy(const std::string& id) { return id.rfind("enemy:", 0) == 0; }
    static inline bool isBoss(const std::string& id) { return id == "boss"; }
};

#endif
