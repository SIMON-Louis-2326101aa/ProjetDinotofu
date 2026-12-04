// EN: Boss power assessment, FireFlight/Hitogami special rules, defeat consequences/curses, victory titles, and boss selection menus.
// FR: Analyse de puissance des boss, règles spéciales FireFlight/Hitogami, conséquences/malédictions de défaite, titres de victoire et menus de sélection de boss.

#pragma once

#include "entity/Boss.hpp"
#include "entity/Player.hpp"
#include "progression/DeathRuleMode.hpp"
#include "progression/DifficultyMode.hpp"
#include "core/Random.hpp"

#include <string>
#include <vector>

namespace BossPveSupport
{
    enum class BossPowerRisk
    {
        PlayerAdvantage,
        Balanced,
        Risky,
        MajorDanger,
        ProbableExtermination
    };

    struct BossPowerAnalysis
    {
        int playerScore;
        int bossScore;
        int ratioPercent;
        BossPowerRisk risk;
    };

    struct GrinkaPostKoRecoveryResult
    {
        int remainingCarryUnits = 0;
        int recoveredGold = 0;
        bool recoveredWeapon = false;
        bool recoveredArmor = false;
        bool stashStillPresent = false;
    };

    // EN: Displays a non-empty list of lines in a standard boss PvE message screen.
    // FR: Affiche une liste non vide de lignes dans un écran de message PvE boss standard.
    void showBossPveLines(
        const std::string& title,
        const std::string& screenId,
        const std::vector<std::string>& lines,
        bool waitAndClear = false
    );

    // EN: Special FireFlight rules (75% cheat purge, mortal rule window, special-character dialogue, final test).
    // FR: Règles spéciales de FireFlight (purge des cheats à 75 %, fenêtre mortelle, dialogues spéciaux, test final).
    bool maybeTriggerFireFlightCheatPurgeAtSeventyFive(Boss& boss, Player& player, bool& alreadyTriggered);
    void maybeTriggerFireFlightCheatPurgeForParty(Boss& boss, std::vector<Player*>& party, bool& alreadyTriggered);
    bool maybeStartFireFlightMortalRuleWindow(
        Boss& boss,
        Random& random,
        int& remainingBossTurns,
        int& cooldownBossTurns,
        int combatTurnCount,
        bool coop,
        const std::string& targetName = ""
    );
    void finishFireFlightMortalRuleBossTurn(int& remainingBossTurns, int& cooldownBossTurns, bool coop);
    void displayFireFlightSpecialCharacterDialogue(const Player& player);
    bool runFireFlightFinalTest(Player& player, Random& random);
    bool hasAllInvitationsBeforeFireFlight(const Player& player);
    void displayFireFlightLockedGate();
    void displayFireFlightFirstEntrance(const Player& player);

    // EN: Pre-fight threat estimation and arena entry confirmation.
    // FR: Estimation de menace pré-combat et confirmation d'entrée en arène.
    BossPowerAnalysis analyzeBossPower(const Player& player, const Boss& boss, DifficultyMode difficulty);
    void displayBossPowerAnalysis(
        const Player& player,
        const Boss& boss,
        DifficultyMode difficulty,
        DeathRuleMode deathRule,
        const BossPowerAnalysis& analysis
    );
    bool askBossFightConfirmation(const BossPowerAnalysis& analysis);

    // EN: Boss defeat penalties, curses, Grinka stash recovery, Hitogami revival, and victory titles.
    // FR: Conséquences de défaite, malédictions, récupération du butin de Grinka, réveil d'Hitogami et titres de victoire.
    GrinkaPostKoRecoveryResult recoverGrinkaStashAfterTeamVictory(Player& player, int availableCarryUnits);
    void applyBossVictoryConsequenceAfterDefeat(
        Player& player,
        const Boss& boss,
        Random& random,
        int playerMaxHpBeforeFight,
        bool showNonCursingReminder
    );
    void recoverConfiguredBossCurseAfterVictory(Player& player, const Boss& boss);
    void grantBossVictoryTitles(Player& player, const Boss& boss, bool coopParticipant);
    void maybeReviveHitogamiOnce(Boss& boss, bool& alreadyRevived, DifficultyMode difficulty, bool showMessage = true);

    // EN: Boss registry selection menus (solo and coop).
    // FR: Menus de sélection du registre des boss (solo et coop).
    int askBossChoiceType(const std::string& playerName, bool coop);
    int askBossSelectionChoice(
        const std::vector<int>& visibleBossIds,
        const std::vector<int>& enabledBossIds,
        const std::vector<int>& defeatedBossIds,
        const Player& registryOwner,
        bool coop
    );
}
