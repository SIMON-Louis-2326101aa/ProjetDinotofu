// EN: CombatResumeSystem.cpp implements anti-force-quit active combat snapshots and restoration.
// FR: CombatResumeSystem.cpp implémente les points de reprise anti-fermeture forcée en plein combat.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#include "combat/CombatResumeSystem.hpp"

#include "boss/BossCatalog.hpp"
#include "class_system/ClassCatalog.hpp"
#include "core/Console.hpp"
#include "entity/Race.hpp"
#include "interface/UiBridge.hpp"
#include "item/consumable/ConsumableType.hpp"
#include "save/SaveManager.hpp"

#include <algorithm>
#include <exception>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace
{
    struct ActiveCombatSessionContext
    {
        std::string accountName;
        std::string characterName;
        DifficultyMode difficulty = DifficultyMode::Normal;
        DeathRuleMode deathRule = DeathRuleMode::NonDefinitive;
        bool persistent = false;
        std::vector<ActivePartyAllyContext> partyAllies;
    };

    ActiveCombatSessionContext& sessionContext()
    {
        static ActiveCombatSessionContext ctx;
        return ctx;
    }

    int& combatLockDepth()
    {
        static int depth = 0;
        return depth;
    }

    std::string sanitizeField(const std::string& raw)
    {
        std::string out;
        out.reserve(raw.size());
        for (char c : raw)
        {
            if (c == '\r' || c == '\n')
            {
                out.push_back(' ');
            }
            else if (c == '|')
            {
                out.push_back('/');
            }
            else
            {
                out.push_back(c);
            }
        }
        return out;
    }

    std::vector<std::string> splitPipe(const std::string& line)
    {
        std::vector<std::string> parts;
        std::size_t start = 0;
        while (start <= line.size())
        {
            const std::size_t pos = line.find('|', start);
            if (pos == std::string::npos)
            {
                parts.push_back(line.substr(start));
                break;
            }
            parts.push_back(line.substr(start, pos - start));
            start = pos + 1;
        }
        return parts;
    }

    int safeStoi(const std::string& value, int fallback = 0)
    {
        try
        {
            return std::stoi(value);
        }
        catch (...)
        {
            return fallback;
        }
    }

    std::string kindToString(PendingCombatKind kind)
    {
        switch (kind)
        {
            case PendingCombatKind::PveWave: return "pve_wave";
            case PendingCombatKind::PveExploration: return "pve_exploration";
            case PendingCombatKind::BossSolo: return "boss_solo";
            case PendingCombatKind::PvpAi: return "pvp_ai";
            case PendingCombatKind::PveCoopWave: return "pve_coop_wave";
            case PendingCombatKind::BossCoop: return "boss_coop";
            default: return "none";
        }
    }

    PendingCombatKind stringToKind(const std::string& text)
    {
        if (text == "pve_wave") return PendingCombatKind::PveWave;
        if (text == "pve_exploration") return PendingCombatKind::PveExploration;
        if (text == "boss_solo") return PendingCombatKind::BossSolo;
        if (text == "pvp_ai") return PendingCombatKind::PvpAi;
        if (text == "pve_coop_wave") return PendingCombatKind::PveCoopWave;
        if (text == "boss_coop") return PendingCombatKind::BossCoop;
        return PendingCombatKind::None;
    }

    SavedMonsterSnapshot captureMonster(const Monster& monster)
    {
        SavedMonsterSnapshot snap;
        snap.name = monster.getName();
        snap.type = monster.getType();
        snap.raceId = static_cast<int>(monster.getRace());
        snap.level = monster.getLevel();
        snap.hp = std::max(1, monster.getHp());
        snap.maxHp = std::max(snap.hp, monster.getMaxHp());
        snap.minDamage = monster.getMinDamage();
        snap.maxDamage = monster.getMaxDamage();
        snap.criticalDamage = monster.getCriticalDamage();
        snap.healingPotionCount = monster.getHealingPotionCount();
        snap.damagePotionCount = monster.getDamagePotionCount();
        snap.invocation = monster.isInvocation();
        snap.elite = monster.isElite();
        snap.hiddenStats = false;
        snap.evolved = monster.isEvolved();
        snap.rivalId = monster.getRivalId();
        return snap;
    }

    bool writeSnapshotToDisk(
        const PendingCombatSnapshot& snapshot,
        const Player& player,
        bool syncLeaderToSave = true
    )
    {
        const ActiveCombatSessionContext& ctx = sessionContext();
        if (UiBridge::isActive())
        {
            UiBridge::publishHudFromPlayer(player, ctx.accountName, "", "", true);
        }
        if (!ctx.persistent || ctx.accountName.empty() || ctx.characterName.empty())
        {
            return false;
        }

        if (player.getName() != ctx.characterName)
        {
            return false;
        }

        namespace fs = std::filesystem;
        const std::string targetPath = CombatResumeSystem::getPendingCombatPath(ctx.accountName, ctx.characterName);
        if (targetPath.empty())
        {
            return false;
        }

        std::error_code ec;
        const fs::path target(targetPath);
        fs::create_directories(target.parent_path(), ec);
        if (ec)
        {
            return false;
        }

        const fs::path tempPath = targetPath + ".tmp";
        std::ofstream out(tempPath, std::ios::trunc);
        out.imbue(std::locale::classic());
        if (!out.is_open())
        {
            return false;
        }

        out << "format=dinotofu_combat_resume_v2\n";
        out << "kind=" << kindToString(snapshot.kind) << "\n";
        out << "title=" << sanitizeField(snapshot.title) << "\n";
        out << "turnCount=" << snapshot.turnCount << "\n";
        out << "initialPlayerHp=" << snapshot.initialPlayerHp << "\n";
        out << "leaderHp=" << snapshot.leaderHp << "\n";
        out << "leaderMaxHp=" << snapshot.leaderMaxHp << "\n";
        out << "friendlyTrial=" << (snapshot.friendlyTrial ? 1 : 0) << "\n";
        out << "municipalGuardSupport=" << (snapshot.municipalGuardSupport ? 1 : 0) << "\n";
        out << "authorityRewardPercent=" << snapshot.authorityRewardPercent << "\n";
        out << "authorizedLootPercent=" << snapshot.authorizedLootPercent << "\n";
        out << "bossId=" << snapshot.bossId << "\n";
        out << "bossHp=" << snapshot.bossHp << "\n";
        out << "bossMaxHp=" << snapshot.bossMaxHp << "\n";
        out << "bossHealPotions=" << snapshot.bossHealPotions << "\n";
        out << "bossDamagePotions=" << snapshot.bossDamagePotions << "\n";
        out << "bossIdentityRevealed=" << (snapshot.bossIdentityRevealed ? 1 : 0) << "\n";
        out << "aiName=" << sanitizeField(snapshot.aiName) << "\n";
        out << "aiClassName=" << sanitizeField(snapshot.aiClassName) << "\n";
        out << "aiHp=" << snapshot.aiHp << "\n";
        out << "aiMaxHp=" << snapshot.aiMaxHp << "\n";
        out << "aiHealPotions=" << snapshot.aiHealPotions << "\n";
        out << "aiDamagePotions=" << snapshot.aiDamagePotions << "\n";

        for (const SavedPartyAllySnapshot& ally : snapshot.partyAllies)
        {
            out << "partyAlly="
                << sanitizeField(ally.accountName) << "|"
                << sanitizeField(ally.characterName) << "|"
                << sanitizeField(ally.className) << "|"
                << ally.raceId << "|"
                << ally.level << "|"
                << ally.hp << "|"
                << ally.maxHp << "|"
                << ally.difficultyId << "|"
                << ally.deathRuleId << "|"
                << (ally.wasDowned ? 1 : 0) << "\n";
        }

        for (const SavedMonsterSnapshot& enemy : snapshot.enemies)
        {
            out << "enemy="
                << sanitizeField(enemy.name) << "|"
                << sanitizeField(enemy.type) << "|"
                << enemy.raceId << "|"
                << enemy.level << "|"
                << enemy.hp << "|"
                << enemy.maxHp << "|"
                << enemy.minDamage << "|"
                << enemy.maxDamage << "|"
                << enemy.criticalDamage << "|"
                << enemy.healingPotionCount << "|"
                << enemy.damagePotionCount << "|"
                << (enemy.invocation ? 1 : 0) << "|"
                << (enemy.elite ? 1 : 0) << "|"
                << (enemy.hiddenStats ? 1 : 0) << "|"
                << (enemy.evolved ? 1 : 0) << "|"
                << sanitizeField(enemy.rivalId) << "\n";
        }

        out.flush();
        out.close();
        if (!out)
        {
            fs::remove(tempPath, ec);
            return false;
        }

        fs::rename(tempPath, target, ec);
        if (ec)
        {
            fs::remove(target, ec);
            ec.clear();
            fs::rename(tempPath, target, ec);
            if (ec)
            {
                return false;
            }
        }

        // Synchronize the player's current HP/mana/potions/durability immediately so force-quit
        // cannot roll back player damage or used items either.
        if (syncLeaderToSave)
        {
            SaveManager::savePlayerSnapshot(player, ctx.accountName, ctx.difficulty, ctx.deathRule);
        }
        return true;
    }

    std::vector<SavedPartyAllySnapshot> capturePartyAllies(
        const std::vector<Player*>& party,
        const ActiveCombatSessionContext& ctx
    )
    {
        std::vector<SavedPartyAllySnapshot> captured;
        for (std::size_t idx = 1; idx < party.size(); ++idx)
        {
            const Player* ally = party[idx];
            if (ally == nullptr)
            {
                continue;
            }

            SavedPartyAllySnapshot snap;
            const std::size_t allyCtxIndex = idx - 1;
            if (allyCtxIndex < ctx.partyAllies.size())
            {
                snap.accountName = ctx.partyAllies[allyCtxIndex].accountName;
                snap.characterName = ctx.partyAllies[allyCtxIndex].characterName.empty()
                    ? ally->getName()
                    : ctx.partyAllies[allyCtxIndex].characterName;
                snap.difficultyId = static_cast<int>(ctx.partyAllies[allyCtxIndex].difficulty);
                snap.deathRuleId = static_cast<int>(ctx.partyAllies[allyCtxIndex].deathRule);
            }
            else
            {
                snap.characterName = ally->getName();
                snap.difficultyId = static_cast<int>(ctx.difficulty);
                snap.deathRuleId = static_cast<int>(ctx.deathRule);
            }
            snap.className = ally->getType();
            snap.raceId = static_cast<int>(ally->getRace());
            snap.level = std::max(1, ally->getLevel());
            snap.hp = std::max(0, ally->getHp());
            snap.maxHp = std::max(1, ally->getMaxHp());
            snap.wasDowned = ally->isDead();
            captured.push_back(snap);
        }
        return captured;
    }
}

CombatResumeSystem::CombatLockGuard::CombatLockGuard()
    : initialUncaughtExceptions(std::uncaught_exceptions())
{
    ++combatLockDepth();
    Console::setActiveCombatLock(true);
}

CombatResumeSystem::CombatLockGuard::~CombatLockGuard()
{
    const bool exitedNormally = (std::uncaught_exceptions() == initialUncaughtExceptions);
    if (combatLockDepth() > 0)
    {
        --combatLockDepth();
    }
    if (combatLockDepth() == 0)
    {
        Console::setActiveCombatLock(false);
        if (exitedNormally)
        {
            CombatResumeSystem::clearPendingCombatForActiveSession();
        }
    }
}

void CombatResumeSystem::setActiveSession(
    const std::string& accountName,
    const std::string& characterName,
    DifficultyMode difficulty,
    DeathRuleMode deathRule,
    bool persistent
)
{
    ActiveCombatSessionContext& ctx = sessionContext();
    ctx.accountName = accountName;
    ctx.characterName = characterName;
    ctx.difficulty = difficulty;
    ctx.deathRule = deathRule;
    ctx.persistent = persistent && !accountName.empty() && !characterName.empty() && characterName != "Inconnu";
}

void CombatResumeSystem::setActivePartyAllies(const std::vector<ActivePartyAllyContext>& allies)
{
    sessionContext().partyAllies = allies;
}

void CombatResumeSystem::clearActivePartyAllies()
{
    sessionContext().partyAllies.clear();
}

void CombatResumeSystem::clearActiveSession()
{
    sessionContext() = ActiveCombatSessionContext();
}

bool CombatResumeSystem::isPersistentSessionActive()
{
    return sessionContext().persistent;
}

std::string CombatResumeSystem::getPendingCombatPath(
    const std::string& accountName,
    const std::string& characterName
)
{
    if (accountName.empty() || characterName.empty() || characterName == "Inconnu")
    {
        return std::string();
    }

    const std::string safeAccount = SaveManager::buildSafeFileName(accountName);
    const std::string safeChar = SaveManager::buildSafeFileName(characterName);
    return "assets/saves/active_combats/" + safeAccount + "__" + safeChar + ".combat.txt";
}

bool CombatResumeSystem::hasPendingCombat(
    const std::string& accountName,
    const std::string& characterName
)
{
    const std::string path = getPendingCombatPath(accountName, characterName);
    if (path.empty())
    {
        return false;
    }

    std::error_code ec;
    return std::filesystem::exists(path, ec) && std::filesystem::is_regular_file(path, ec);
}

bool CombatResumeSystem::loadPendingCombat(
    const std::string& accountName,
    const std::string& characterName,
    PendingCombatSnapshot& outSnapshot
)
{
    outSnapshot = PendingCombatSnapshot();
    const std::string path = getPendingCombatPath(accountName, characterName);
    if (path.empty())
    {
        return false;
    }

    std::ifstream in(path);
    if (!in.is_open())
    {
        return false;
    }

    std::string line;
    while (std::getline(in, line))
    {
        if (!line.empty() && line.back() == '\r')
        {
            line.pop_back();
        }
        const std::size_t eq = line.find('=');
        if (eq == std::string::npos)
        {
            continue;
        }
        const std::string key = line.substr(0, eq);
        const std::string value = line.substr(eq + 1);

        if (key == "kind") outSnapshot.kind = stringToKind(value);
        else if (key == "title") outSnapshot.title = value;
        else if (key == "turnCount") outSnapshot.turnCount = std::max(0, safeStoi(value, 0));
        else if (key == "initialPlayerHp") outSnapshot.initialPlayerHp = std::max(1, safeStoi(value, 1));
        else if (key == "leaderHp") outSnapshot.leaderHp = std::max(0, safeStoi(value, 0));
        else if (key == "leaderMaxHp") outSnapshot.leaderMaxHp = std::max(0, safeStoi(value, 0));
        else if (key == "friendlyTrial") outSnapshot.friendlyTrial = (safeStoi(value, 0) != 0);
        else if (key == "municipalGuardSupport") outSnapshot.municipalGuardSupport = (safeStoi(value, 0) != 0);
        else if (key == "authorityRewardPercent") outSnapshot.authorityRewardPercent = std::clamp(safeStoi(value, 100), 0, 200);
        else if (key == "authorizedLootPercent") outSnapshot.authorizedLootPercent = std::clamp(safeStoi(value, 100), 0, 200);
        else if (key == "bossId") outSnapshot.bossId = safeStoi(value, 0);
        else if (key == "bossHp") outSnapshot.bossHp = std::max(1, safeStoi(value, 1));
        else if (key == "bossMaxHp") outSnapshot.bossMaxHp = std::max(1, safeStoi(value, 1));
        else if (key == "bossHealPotions") outSnapshot.bossHealPotions = std::max(0, safeStoi(value, 0));
        else if (key == "bossDamagePotions") outSnapshot.bossDamagePotions = std::max(0, safeStoi(value, 0));
        else if (key == "bossIdentityRevealed") outSnapshot.bossIdentityRevealed = (safeStoi(value, 0) != 0);
        else if (key == "aiName") outSnapshot.aiName = value;
        else if (key == "aiClassName") outSnapshot.aiClassName = value;
        else if (key == "aiHp") outSnapshot.aiHp = std::max(1, safeStoi(value, 1));
        else if (key == "aiMaxHp") outSnapshot.aiMaxHp = std::max(1, safeStoi(value, 1));
        else if (key == "aiHealPotions") outSnapshot.aiHealPotions = std::max(0, safeStoi(value, 0));
        else if (key == "aiDamagePotions") outSnapshot.aiDamagePotions = std::max(0, safeStoi(value, 0));
        else if (key == "partyAlly")
        {
            const std::vector<std::string> parts = splitPipe(value);
            if (parts.size() >= 10)
            {
                SavedPartyAllySnapshot ally;
                ally.accountName = parts[0];
                ally.characterName = parts[1];
                ally.className = parts[2];
                ally.raceId = safeStoi(parts[3], 0);
                ally.level = std::max(1, safeStoi(parts[4], 1));
                ally.hp = std::max(0, safeStoi(parts[5], 1));
                ally.maxHp = std::max(1, safeStoi(parts[6], 1));
                ally.difficultyId = safeStoi(parts[7], static_cast<int>(DifficultyMode::Normal));
                ally.deathRuleId = safeStoi(parts[8], static_cast<int>(DeathRuleMode::NonDefinitive));
                ally.wasDowned = (safeStoi(parts[9], 0) != 0);
                if (!ally.characterName.empty())
                {
                    outSnapshot.partyAllies.push_back(ally);
                }
            }
        }
        else if (key == "enemy")
        {
            const std::vector<std::string> parts = splitPipe(value);
            if (parts.size() >= 15)
            {
                SavedMonsterSnapshot enemy;
                enemy.name = parts[0];
                enemy.type = parts[1];
                enemy.raceId = safeStoi(parts[2], 0);
                enemy.level = std::max(1, safeStoi(parts[3], 1));
                enemy.hp = std::max(1, safeStoi(parts[4], 1));
                enemy.maxHp = std::max(enemy.hp, safeStoi(parts[5], enemy.hp));
                enemy.minDamage = std::max(1, safeStoi(parts[6], 1));
                enemy.maxDamage = std::max(enemy.minDamage, safeStoi(parts[7], enemy.minDamage));
                enemy.criticalDamage = std::max(enemy.maxDamage, safeStoi(parts[8], enemy.maxDamage));
                enemy.healingPotionCount = std::max(0, safeStoi(parts[9], 0));
                enemy.damagePotionCount = std::max(0, safeStoi(parts[10], 0));
                enemy.invocation = (safeStoi(parts[11], 0) != 0);
                enemy.elite = (safeStoi(parts[12], 0) != 0);
                enemy.hiddenStats = (safeStoi(parts[13], 0) != 0);
                enemy.evolved = (safeStoi(parts[14], 0) != 0);
                if (parts.size() >= 16)
                {
                    enemy.rivalId = parts[15];
                }
                outSnapshot.enemies.push_back(enemy);
            }
        }
    }

    if (outSnapshot.kind == PendingCombatKind::None)
    {
        return false;
    }

    if ((outSnapshot.kind == PendingCombatKind::PveWave
            || outSnapshot.kind == PendingCombatKind::PveExploration
            || outSnapshot.kind == PendingCombatKind::PveCoopWave)
        && outSnapshot.enemies.empty())
    {
        return false;
    }
    if ((outSnapshot.kind == PendingCombatKind::BossSolo
            || outSnapshot.kind == PendingCombatKind::BossCoop)
        && outSnapshot.bossId <= 0)
    {
        return false;
    }
    if (outSnapshot.kind == PendingCombatKind::PvpAi && outSnapshot.aiClassName.empty())
    {
        return false;
    }

    return true;
}

bool CombatResumeSystem::saveWaveCheckpoint(
    const Player& player,
    const EnemyCombatQueue& wave,
    int turnCount,
    int initialPlayerHp,
    PendingCombatKind kind,
    const std::string& title,
    bool friendlyTrial,
    bool municipalGuardSupport,
    int authorityRewardPercent,
    int authorizedLootPercent
)
{
    if (!wave.hasEnemiesLeft() || player.isDead())
    {
        return false;
    }

    PendingCombatSnapshot snapshot;
    snapshot.kind = kind;
    snapshot.title = title;
    snapshot.turnCount = turnCount;
    snapshot.initialPlayerHp = initialPlayerHp;
    snapshot.friendlyTrial = friendlyTrial;
    snapshot.municipalGuardSupport = municipalGuardSupport;
    snapshot.authorityRewardPercent = authorityRewardPercent;
    snapshot.authorizedLootPercent = authorizedLootPercent;

    for (int i = 0; i < wave.getActiveEnemyCount(); ++i)
    {
        const Monster& m = wave.getActiveEnemy(i);
        if (!m.isDead())
        {
            snapshot.enemies.push_back(captureMonster(m));
        }
    }
    for (int i = 0; i < wave.getWaitingEnemyCount(); ++i)
    {
        const Monster& m = wave.getWaitingEnemy(i);
        if (!m.isDead())
        {
            snapshot.enemies.push_back(captureMonster(m));
        }
    }

    if (snapshot.enemies.empty())
    {
        return false;
    }

    return writeSnapshotToDisk(snapshot, player);
}

bool CombatResumeSystem::saveBossCheckpoint(
    const Player& player,
    const Boss& boss,
    int turnCount
)
{
    if (boss.isDead() || player.isDead())
    {
        return false;
    }

    PendingCombatSnapshot snapshot;
    snapshot.kind = PendingCombatKind::BossSolo;
    snapshot.title = boss.getName();
    snapshot.turnCount = turnCount;
    snapshot.bossId = boss.getBossId();
    snapshot.bossHp = std::max(1, boss.getHp());
    snapshot.bossMaxHp = std::max(snapshot.bossHp, boss.getMaxHp());
    snapshot.bossHealPotions = boss.getHealingPotionCount();
    snapshot.bossDamagePotions = boss.getDamagePotionCount();
    snapshot.bossIdentityRevealed = boss.isIdentityRevealed();

    return writeSnapshotToDisk(snapshot, player);
}

bool CombatResumeSystem::saveAiDuelCheckpoint(
    const Player& player,
    const Player& aiOpponent,
    int turnCount
)
{
    if (aiOpponent.isDead() || player.isDead())
    {
        return false;
    }

    PendingCombatSnapshot snapshot;
    snapshot.kind = PendingCombatKind::PvpAi;
    snapshot.title = aiOpponent.getName() + " (" + aiOpponent.getType() + ")";
    snapshot.turnCount = turnCount;
    snapshot.aiName = aiOpponent.getName();
    snapshot.aiClassName = aiOpponent.getType();
    snapshot.aiHp = std::max(1, aiOpponent.getHp());
    snapshot.aiMaxHp = std::max(snapshot.aiHp, aiOpponent.getMaxHp());
    snapshot.aiHealPotions = aiOpponent.getInventory().countConsumables(ConsumableType::Healing);
    snapshot.aiDamagePotions = aiOpponent.getInventory().countConsumables(ConsumableType::Damage);

    return writeSnapshotToDisk(snapshot, player);
}

bool CombatResumeSystem::saveCoopWaveCheckpoint(
    const std::vector<Player*>& party,
    const EnemyCombatQueue& wave,
    int turnCount,
    int initialLeaderHp,
    const std::string& title
)
{
    if (party.empty() || party[0] == nullptr || !wave.hasEnemiesLeft())
    {
        return false;
    }

    bool anyAlive = false;
    for (const Player* member : party)
    {
        if (member != nullptr && !member->isDead())
        {
            anyAlive = true;
            break;
        }
    }
    if (!anyAlive)
    {
        return false;
    }

    const ActiveCombatSessionContext& ctx = sessionContext();
    PendingCombatSnapshot snapshot;
    snapshot.kind = PendingCombatKind::PveCoopWave;
    snapshot.title = title;
    snapshot.turnCount = turnCount;
    snapshot.initialPlayerHp = initialLeaderHp;
    snapshot.leaderHp = std::max(0, party[0]->getHp());
    snapshot.leaderMaxHp = std::max(1, party[0]->getMaxHp());
    snapshot.partyAllies = capturePartyAllies(party, ctx);

    for (int i = 0; i < wave.getActiveEnemyCount(); ++i)
    {
        const Monster& m = wave.getActiveEnemy(i);
        if (!m.isDead())
        {
            snapshot.enemies.push_back(captureMonster(m));
        }
    }
    for (int i = 0; i < wave.getWaitingEnemyCount(); ++i)
    {
        const Monster& m = wave.getWaitingEnemy(i);
        if (!m.isDead())
        {
            snapshot.enemies.push_back(captureMonster(m));
        }
    }

    if (snapshot.enemies.empty())
    {
        return false;
    }

    const bool ok = writeSnapshotToDisk(snapshot, *party[0], true);
    if (ok && ctx.persistent)
    {
        for (std::size_t idx = 1; idx < party.size(); ++idx)
        {
            const Player* ally = party[idx];
            const std::size_t allyCtxIndex = idx - 1;
            if (ally != nullptr
                && allyCtxIndex < ctx.partyAllies.size()
                && !ctx.partyAllies[allyCtxIndex].accountName.empty())
            {
                SaveManager::savePlayerSnapshot(
                    *ally,
                    ctx.partyAllies[allyCtxIndex].accountName,
                    ctx.partyAllies[allyCtxIndex].difficulty,
                    ctx.partyAllies[allyCtxIndex].deathRule
                );
            }
        }
    }
    return ok;
}

bool CombatResumeSystem::saveCoopBossCheckpoint(
    const std::vector<Player*>& party,
    const Boss& boss,
    int turnCount
)
{
    if (party.empty() || party[0] == nullptr || boss.isDead())
    {
        return false;
    }

    bool anyAlive = false;
    for (const Player* member : party)
    {
        if (member != nullptr && !member->isDead())
        {
            anyAlive = true;
            break;
        }
    }
    if (!anyAlive)
    {
        return false;
    }

    const ActiveCombatSessionContext& ctx = sessionContext();
    PendingCombatSnapshot snapshot;
    snapshot.kind = PendingCombatKind::BossCoop;
    snapshot.title = boss.getName();
    snapshot.turnCount = turnCount;
    snapshot.leaderHp = std::max(0, party[0]->getHp());
    snapshot.leaderMaxHp = std::max(1, party[0]->getMaxHp());
    snapshot.bossId = boss.getBossId();
    snapshot.bossHp = std::max(1, boss.getHp());
    snapshot.bossMaxHp = std::max(snapshot.bossHp, boss.getMaxHp());
    snapshot.bossHealPotions = boss.getHealingPotionCount();
    snapshot.bossDamagePotions = boss.getDamagePotionCount();
    snapshot.bossIdentityRevealed = boss.isIdentityRevealed();
    snapshot.partyAllies = capturePartyAllies(party, ctx);

    // Avoid overwriting permanent base classes while TemporaryClassGuard is active;
    // combat HP/state for leader and allies are restored from the combat snapshot.
    return writeSnapshotToDisk(snapshot, *party[0], false);
}

void CombatResumeSystem::clearPendingCombatForActiveSession()
{
    const ActiveCombatSessionContext& ctx = sessionContext();
    clearPendingCombat(ctx.accountName, ctx.characterName);
}

void CombatResumeSystem::clearPendingCombat(
    const std::string& accountName,
    const std::string& characterName
)
{
    const std::string path = getPendingCombatPath(accountName, characterName);
    if (path.empty())
    {
        return;
    }

    std::error_code ec;
    std::filesystem::remove(path, ec);
    std::filesystem::remove(path + ".tmp", ec);
}

EnemyCombatQueue CombatResumeSystem::rebuildQueueFromSnapshot(const PendingCombatSnapshot& snapshot)
{
    EnemyCombatQueue wave;
    for (const SavedMonsterSnapshot& snap : snapshot.enemies)
    {
        Monster monster(
            snap.name,
            snap.type,
            static_cast<Race>(snap.raceId),
            snap.level,
            snap.maxHp,
            snap.minDamage,
            snap.maxDamage,
            snap.criticalDamage,
            snap.healingPotionCount,
            snap.damagePotionCount,
            snap.invocation,
            snap.elite,
            snap.hiddenStats,
            snap.evolved
        );
        const int missingHp = monster.getMaxHp() - std::clamp(snap.hp, 1, monster.getMaxHp());
        if (missingHp > 0)
        {
            monster.takeDamage(missingHp);
        }
        if (!snap.rivalId.empty())
        {
            monster.setRivalId(snap.rivalId);
        }
        wave.addWaitingEnemy(monster);
    }
    wave.initializeFrontLine(true);
    return wave;
}

Boss CombatResumeSystem::rebuildBossFromSnapshot(const PendingCombatSnapshot& snapshot)
{
    Boss boss = BossCatalog::createBoss(snapshot.bossId);
    if (snapshot.bossIdentityRevealed)
    {
        boss.revealIdentity();
    }
    const int missingHp = boss.getMaxHp() - std::clamp(snapshot.bossHp, 1, boss.getMaxHp());
    if (missingHp > 0)
    {
        boss.takeDamage(missingHp);
    }
    while (boss.getHealingPotionCount() > snapshot.bossHealPotions)
    {
        boss.useHealingPotion(0);
    }
    while (boss.getDamagePotionCount() > snapshot.bossDamagePotions)
    {
        boss.consumeDamagePotion();
    }
    return boss;
}

Player CombatResumeSystem::rebuildAiOpponentFromSnapshot(const PendingCombatSnapshot& snapshot)
{
    const std::string name = snapshot.aiName.empty() ? "Adversaire" : snapshot.aiName;
    const PlayerClass aiClass = ClassCatalog::createClassByName(snapshot.aiClassName);
    Player ai(name, aiClass);

    const int targetHp = std::clamp(snapshot.aiHp, 1, ai.getMaxHp());
    const int missingHp = ai.getMaxHp() - targetHp;
    if (missingHp > 0)
    {
        ai.takeDamage(missingHp);
    }
    while (ai.getInventory().countConsumables(ConsumableType::Healing) > snapshot.aiHealPotions)
    {
        const int idx = ai.getInventory().findFirstConsumable(ConsumableType::Healing);
        if (idx < 0) break;
        ai.getInventory().removeConsumable(idx);
        if (ai.getHealingPotionCount() > 0) ai.useHealingPotion(0);
    }
    while (ai.getInventory().countConsumables(ConsumableType::Damage) > snapshot.aiDamagePotions)
    {
        const int idx = ai.getInventory().findFirstConsumable(ConsumableType::Damage);
        if (idx < 0) break;
        ai.getInventory().removeConsumable(idx);
        if (ai.getDamagePotionCount() > 0) ai.consumeDamagePotion();
    }
    return ai;
}

Player CombatResumeSystem::rebuildFallbackAllyFromSnapshot(const SavedPartyAllySnapshot& allySnapshot)
{
    const std::string name = allySnapshot.characterName.empty() ? "Allié" : allySnapshot.characterName;
    const PlayerClass allyClass = ClassCatalog::createClassByName(
        allySnapshot.className.empty() ? "Guerrier" : allySnapshot.className
    );
    Player ally(name, allyClass);
    const int targetHp = std::clamp(allySnapshot.hp, 0, ally.getMaxHp());
    const int missingHp = ally.getMaxHp() - targetHp;
    if (missingHp > 0)
    {
        ally.takeDamage(missingHp);
    }
    return ally;
}

int CombatResumeSystem::computeFleeOrJoinChancePercent(int attemptNumber, bool bossCombat)
{
    const int safeAttempt = std::max(1, attemptNumber);
    const int baseChance = bossCombat ? 25 : 35;
    return std::min(100, baseChance + 20 * (safeAttempt - 1));
}

std::string CombatResumeSystem::describeKind(PendingCombatKind kind)
{
    switch (kind)
    {
        case PendingCombatKind::PveWave: return "Combat PvE (vague)";
        case PendingCombatKind::PveExploration: return "Combat d'exploration / quête";
        case PendingCombatKind::BossSolo: return "Combat de Boss";
        case PendingCombatKind::PvpAi: return "Duel d'arène contre l'IA";
        case PendingCombatKind::PveCoopWave: return "Combat PvE coop (vague)";
        case PendingCombatKind::BossCoop: return "Combat de Boss coop";
        default: return "Combat";
    }
}
