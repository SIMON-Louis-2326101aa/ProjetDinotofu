// EN: SaveIntegritySystem.hpp computes and verifies canonical HMAC-SHA256 integrity seals on character saves without causing false positives.
// FR: SaveIntegritySystem.hpp calcule et vérifie des sceaux d'intégrité HMAC-SHA256 canoniques sur les sauvegardes sans faux positifs.

#ifndef INCLUDE_SAVE_SAVEINTEGRITYSYSTEM_HPP
#define INCLUDE_SAVE_SAVEINTEGRITYSYSTEM_HPP

#include "entity/Player.hpp"
#include "progression/DifficultyMode.hpp"
#include "progression/DeathRuleMode.hpp"

#include <string>

enum class SaveIntegrityStatus
{
    Valid,
    LegacyUnsealed,
    VersionMigrated,
    Tampered
};

class SaveIntegritySystem
{
public:
    static constexpr int CurrentSealVersion = 2;

    static std::string computeCanonicalSeal(
        const Player& player,
        const std::string& accountName,
        DifficultyMode difficulty,
        DeathRuleMode deathRule,
        long long realPlayTimeSecondsSnapshot = -1
    );

    static SaveIntegrityStatus verifyLoadedSave(
        const Player& player,
        const std::string& accountName,
        DifficultyMode difficulty,
        DeathRuleMode deathRule,
        const std::string& savedGameVersion,
        const std::string& savedSeal,
        int savedSealVersion,
        long long loadedRealPlayTimeSeconds = -1
    );
};

#endif
