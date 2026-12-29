// EN: SaveIntegritySystem.cpp implements canonical in-memory HMAC-SHA256 sealing for saves (tolerant of legacy saves, migrations and CRLF/LF differences).
// FR: SaveIntegritySystem.cpp implémente un sceau d'intégrité HMAC-SHA256 canonique en mémoire (tolérant aux anciennes saves, migrations et fins de ligne CRLF/LF).

#include "save/SaveIntegritySystem.hpp"

#include "core/VersionInfo.hpp"
#include "economy/Money.hpp"
#include "progression/DeathRuleRules.hpp"
#include "security/Ed25519Verifier.hpp"

#include <sstream>

namespace
{
#ifdef DINOTOFU_INTEGRITY_BUILD_SECRET
    constexpr const char* INTEGRITY_SEAL_KEY = DINOTOFU_INTEGRITY_BUILD_SECRET;
#else
    constexpr const char* INTEGRITY_SEAL_KEY = "Dinotofu::SaveIntegritySeal::v1";
#endif

    std::string difficultyToken(DifficultyMode difficulty)
    {
        switch (difficulty)
        {
            case DifficultyMode::Easy: return "easy";
            case DifficultyMode::Hard: return "hard";
            case DifficultyMode::Nightmare: return "nightmare";
            case DifficultyMode::Lethal: return "lethal";
            case DifficultyMode::Normal:
            default: return "normal";
        }
    }
}

std::string SaveIntegritySystem::computeCanonicalSeal(
    const Player& player,
    const std::string& accountName,
    DifficultyMode difficulty,
    DeathRuleMode deathRule,
    long long realPlayTimeSecondsSnapshot
)
{
    const CoinBreakdown coins = player.getInventory().getCoinStacks();
    const long long effectivePlayTime = (realPlayTimeSecondsSnapshot >= 0)
        ? realPlayTimeSecondsSnapshot
        : player.getRealPlayTimeSeconds();
    std::ostringstream canonical;
    canonical.imbue(std::locale::classic());
    canonical
        << "v2"
        << "|acc=" << accountName
        << "|name=" << player.getName()
        << "|created=" << player.getCreatedAtText()
        << "|playtime=" << effectivePlayTime
        << "|lvl=" << player.getLevel()
        << "|xp=" << player.getExperience()
        << "|hpmax=" << player.getMaxHp()
        << "|dmg=" << player.getMinDamage() << ":" << player.getMaxDamage() << ":" << player.getCriticalDamage()
        << "|bosses=" << player.getBossesKilled()
        << "|copper=" << player.getInventory().getTotalCopper()
        << "|coins=" << coins.platinum << "," << coins.gold << "," << coins.electrum << "," << coins.iron << "," << coins.copper
        << "|tour=" << (player.isTournamentCharacter() ? "1" : "0") << ":" << player.getTournamentId()
        << "|diff=" << difficultyToken(difficulty)
        << "|death=" << DeathRuleRules::toSaveText(deathRule)
        << "|alt=" << (player.isAlteredByCheats() ? "1" : "0");

    return SecurityCrypto::hmacSha256Hex(INTEGRITY_SEAL_KEY, canonical.str());
}

SaveIntegrityStatus SaveIntegritySystem::verifyLoadedSave(
    const Player& player,
    const std::string& accountName,
    DifficultyMode difficulty,
    DeathRuleMode deathRule,
    const std::string& savedGameVersion,
    const std::string& savedSeal,
    int savedSealVersion,
    long long loadedRealPlayTimeSeconds
)
{
    // Guard 1: Legacy saves created before integrity seals existed are never falsely flagged.
    if (savedSeal.empty() || savedSealVersion <= 0)
    {
        return SaveIntegrityStatus::LegacyUnsealed;
    }

    // Guard 2: Saves crossing a game version update / adaptation are trusted and resealed on next save.
    if (!savedGameVersion.empty() && savedGameVersion != VersionInfo::currentVersion())
    {
        return SaveIntegrityStatus::VersionMigrated;
    }

    if (savedSealVersion != CurrentSealVersion)
    {
        return SaveIntegrityStatus::VersionMigrated;
    }

    const std::string expected = computeCanonicalSeal(
        player,
        accountName,
        difficulty,
        deathRule,
        loadedRealPlayTimeSeconds
    );
    if (expected == savedSeal)
    {
        return SaveIntegrityStatus::Valid;
    }

    return SaveIntegrityStatus::Tampered;
}
