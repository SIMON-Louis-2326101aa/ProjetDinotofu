// EN: General PvE wave helpers: encounter checks, Bob Maurice ally turns, returning rivals, snapshots, temporary adventurer aid, and rare scavengers.
// FR: Helpers généraux des vagues PvE : vérifications de rencontre, tours alliés de Bob Maurice, rivaux de retour, états d'écran, aide d'aventuriers et charognards rares.

#pragma once

#include "combat/EnemyCombatQueue.hpp"
#include "combat/ally/RecruitedAllyCombatRoster.hpp"
#include "combat/summon/Summon.hpp"
#include "core/Random.hpp"
#include "entity/Player.hpp"
#include "progression/DifficultyMode.hpp"

#include <string>
#include <vector>

namespace PveModeSupport
{
    struct TemporaryAdventurerSupport
    {
        bool active = false;
        std::string groupName;
        int remainingTurns = 0;
        int initiativeSlot = 0;
    };

    int countDefeatedEvolvedMonsters(const EnemyCombatQueue& wave);
    int countLivingEscapeBlockers(
        const Player& player,
        const std::vector<RecruitedAllyCombatSupport>& activeAllies,
        const std::vector<RecruitedAllyCombatSupport>& reserveAllies,
        const std::vector<Summon>& summons
    );
    bool bobMauriceProtectionQuestActive(const Player& player);
    void playBobMauriceAlliedTurn(Player& player, EnemyCombatQueue& wave, Random& random);
    bool defeatedWaveContainedElite(const EnemyCombatQueue& wave);
    bool maybeAppendReturningRival(Player& player, EnemyCombatQueue& wave, Random& random);

    void displayWaveCombatSnapshot(
        const Player& player,
        const EnemyCombatQueue& wave,
        const std::vector<Summon>& summons,
        const std::string& title,
        const std::string& phase,
        int turnNumber,
        bool waitAndClear = false
    );
    void showCombatPhaseGate(
        const std::string& title,
        const std::string& screenId,
        const std::vector<std::string>& lines
    );
    void showPostCombatRouteScreen(
        const std::string& title,
        const std::string& screenId,
        const std::vector<std::string>& lines
    );

    int localJournalCount(const Player& player, const std::string& category, const std::string& key);
    std::string extractLabelStringField(const std::string& label, const std::string& fieldName, const std::string& fallback);
    int extractLabelIntField(const std::string& label, const std::string& fieldName, int fallback);
    unsigned int stableAllyHash(const std::string& seed);
    int recruitedAllyRespawnHealthPercent(DifficultyMode difficulty);
    std::string recruitedAllyRankName(int index);
    std::string lowerCopy(std::string text);

    TemporaryAdventurerSupport maybeTriggerRareAdventurerCombatAid(Player& player, EnemyCombatQueue& wave, Random& random);
    void playTemporaryAdventurerSupportTurn(Player& player, EnemyCombatQueue& wave, Random& random, TemporaryAdventurerSupport& support);
    void maybeTriggerRareScavengerAfterCombat(Player& player, Random& random, const std::string& contextId);
}
