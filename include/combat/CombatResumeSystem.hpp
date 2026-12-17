// EN: CombatResumeSystem.hpp persists active solo combat checkpoints to prevent force-quit exploits.
// FR: CombatResumeSystem.hpp persiste des points de reprise de combat actif pour empêcher la triche par fermeture forcée.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#ifndef INCLUDE_COMBAT_COMBATRESUMESYSTEM_HPP
#define INCLUDE_COMBAT_COMBATRESUMESYSTEM_HPP

#include "combat/EnemyCombatQueue.hpp"
#include "entity/Boss.hpp"
#include "entity/Player.hpp"
#include "progression/DeathRuleMode.hpp"
#include "progression/DifficultyMode.hpp"

#include <string>
#include <vector>

enum class PendingCombatKind
{
    None,
    PveWave,
    PveExploration,
    BossSolo,
    PvpAi
};

struct SavedMonsterSnapshot
{
    std::string name;
    std::string type;
    int raceId = 0;
    int level = 1;
    int hp = 1;
    int maxHp = 1;
    int minDamage = 1;
    int maxDamage = 2;
    int criticalDamage = 3;
    int healingPotionCount = 0;
    int damagePotionCount = 0;
    bool invocation = false;
    bool elite = false;
    bool hiddenStats = false;
    bool evolved = false;
    std::string rivalId;
};

struct PendingCombatSnapshot
{
    PendingCombatKind kind = PendingCombatKind::None;
    std::string title;
    int turnCount = 0;
    int initialPlayerHp = 0;
    bool friendlyTrial = false;
    bool municipalGuardSupport = false;
    int authorityRewardPercent = 100;
    int authorizedLootPercent = 100;

    int bossId = 0;
    int bossHp = 0;
    int bossMaxHp = 0;
    int bossHealPotions = 0;
    int bossDamagePotions = 0;
    bool bossIdentityRevealed = false;

    std::string aiName;
    std::string aiClassName;
    int aiHp = 0;
    int aiMaxHp = 0;
    int aiHealPotions = 0;
    int aiDamagePotions = 0;

    std::vector<SavedMonsterSnapshot> enemies;
};

class CombatResumeSystem
{
public:
    class CombatLockGuard
    {
    public:
        CombatLockGuard();
        ~CombatLockGuard();
        CombatLockGuard(const CombatLockGuard&) = delete;
        CombatLockGuard& operator=(const CombatLockGuard&) = delete;

    private:
        int initialUncaughtExceptions = 0;
    };

    static void setActiveSession(
        const std::string& accountName,
        const std::string& characterName,
        DifficultyMode difficulty,
        DeathRuleMode deathRule,
        bool persistent
    );
    static void clearActiveSession();
    static bool isPersistentSessionActive();

    static std::string getPendingCombatPath(
        const std::string& accountName,
        const std::string& characterName
    );
    static bool hasPendingCombat(
        const std::string& accountName,
        const std::string& characterName
    );
    static bool loadPendingCombat(
        const std::string& accountName,
        const std::string& characterName,
        PendingCombatSnapshot& outSnapshot
    );

    static bool saveWaveCheckpoint(
        const Player& player,
        const EnemyCombatQueue& wave,
        int turnCount,
        int initialPlayerHp,
        PendingCombatKind kind,
        const std::string& title,
        bool friendlyTrial = false,
        bool municipalGuardSupport = false,
        int authorityRewardPercent = 100,
        int authorizedLootPercent = 100
    );
    static bool saveBossCheckpoint(
        const Player& player,
        const Boss& boss,
        int turnCount
    );
    static bool saveAiDuelCheckpoint(
        const Player& player,
        const Player& aiOpponent,
        int turnCount
    );

    static void clearPendingCombatForActiveSession();
    static void clearPendingCombat(
        const std::string& accountName,
        const std::string& characterName
    );

    static EnemyCombatQueue rebuildQueueFromSnapshot(const PendingCombatSnapshot& snapshot);
    static Boss rebuildBossFromSnapshot(const PendingCombatSnapshot& snapshot);
    static Player rebuildAiOpponentFromSnapshot(const PendingCombatSnapshot& snapshot);
    static std::string describeKind(PendingCombatKind kind);
};

#endif
