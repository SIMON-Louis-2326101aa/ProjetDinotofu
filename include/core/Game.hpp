// EN: Game.hpp briefly defines this Dinotofu module and its responsibilities.
// FR: Game.hpp résume brièvement ce module de Dinotofu et ses responsabilités.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#ifndef INCLUDE_CORE_GAME_HPP
#define INCLUDE_CORE_GAME_HPP

#include <string>
#include <vector>

#include "entity/Player.hpp"
#include "core/GameMode.hpp"
#include "progression/DifficultyMode.hpp"
#include "progression/DeathRuleMode.hpp"
#include "character/CharacterRace.hpp"
#include "interface/model/MenuScreen.hpp"

class Game
{
private:
    struct CombatRecapSnapshot
    {
        int level = 0;
        int experience = 0;
        int hp = 0;
        int maxHp = 0;
        long long totalCopper = 0;
        CoinBreakdown coinStacks;
        int victories = 0;
        int defeats = 0;
        int escapes = 0;
        int enemiesKilled = 0;
        int bossesKilled = 0;
    };

    struct LastCombatRecap
    {
        bool available = false;
        std::string modeName;
        std::string difficultyName;
        CombatRecapSnapshot before;
        CombatRecapSnapshot after;
    };

    std::string accountName;
    std::string playerName;
    Player mainPlayer;
    GameMode selectedMode;
    DifficultyMode selectedDifficulty;
    DeathRuleMode selectedDeathRule;
    CharacterRace selectedRace;
    int selectedAge;
    std::string selectedVisualPresentation;
    std::string selectedVisualVariant;
    bool characterLoaded;
    bool specialIdentityValidated;
    bool ephemeralSandboxSession;
    std::vector<Player> partyPlayers;
    std::vector<std::string> partyAccountNames;
    std::vector<DifficultyMode> partyDifficulties;
    std::vector<DeathRuleMode> partyDeathRules;
    LastCombatRecap lastCombatRecap;

    // EN: displayIntroduction declares or implements a focused behavior used by this module.
    // FR: displayIntroduction déclare ou implémente un comportement précis utilisé par ce module.
    void displayIntroduction();
    // EN: askAccountName declares or implements a focused behavior used by this module.
    // FR: askAccountName déclare ou implémente un comportement précis utilisé par ce module.
    void askAccountName();
    // EN: askPlayerName declares or implements a focused behavior used by this module.
    // FR: askPlayerName déclare ou implémente un comportement précis utilisé par ce module.
    void askPlayerName();
    // EN: chooseDifficulty declares or implements a focused behavior used by this module.
    // FR: chooseDifficulty déclare ou implémente un comportement précis utilisé par ce module.
    void chooseDifficulty();
    void chooseDeathRule();
    // EN: choosePlayerRace declares or implements a focused behavior used by this module.
    // FR: choosePlayerRace déclare ou implémente un comportement précis utilisé par ce module.
    void choosePlayerRace();
    void choosePlayerAppearance();
    // EN: choosePlayerClass declares or implements a focused behavior used by this module.
    // FR: choosePlayerClass déclare ou implémente un comportement précis utilisé par ce module.
    void choosePlayerClass();
    // EN: chooseGameMode declares or implements a focused behavior used by this module.
    // FR: chooseGameMode déclare ou implémente un comportement précis utilisé par ce module.
    void chooseGameMode();
    void configurePartyMode();
    bool addSecondaryPlayerToParty(int playerNumber);
    bool isMultiplayerSession() const;
    std::vector<Player*> getActivePartyPointers();
    void savePartyProgress(const std::string& reason) const;
    // EN: displaySelectedMode declares or implements a focused behavior used by this module.
    // FR: displaySelectedMode déclare ou implémente un comportement précis utilisé par ce module.
    void displaySelectedMode();
    // EN: displayActivityInformation declares or implements a focused behavior used by this module.
    // FR: displayActivityInformation déclare ou implémente un comportement précis utilisé par ce module.
    void displayActivityInformation() const;
    void displayDinotofuCompanion();
    std::string getSelectedModeName() const;
    CombatRecapSnapshot captureCombatRecapSnapshot() const;
    void updateLastCombatRecap(const CombatRecapSnapshot& beforeSnapshot);
    void displayLastCombatRecap() const;
    // EN: launchSelectedMode declares or implements a focused behavior used by this module.
    // FR: launchSelectedMode déclare ou implémente un comportement précis utilisé par ce module.
    void launchSelectedMode();
    // EN: launchStoryModePlaceholder declares or implements a focused behavior used by this module.
    // FR: launchStoryModePlaceholder déclare ou implémente un comportement précis utilisé par ce module.
    void launchStoryModePlaceholder();
    bool shouldResetCharacterForStoryStart() const;
    void resetMainPlayerForStoryStart();
    void playStoryWhiteFogPrologue();
    void playStoryChapterOne();
    void playStoryChapterTwo();
    void playStoryChapterThree();
    void playStoryChapterFour();
    void startNewStoryFromMenu();
    void continueStoryRoute();
    void openStoryChapterSelectionMenu();
    void openStoryAccessMenu();
    void launchEphemeralSandboxCloneFromStory();
    void showStoryCompletionSandboxRule() const;
    // EN: launchChallengeBoard declares or implements a focused behavior used by this module.
    // FR: launchChallengeBoard déclare ou implémente un comportement précis utilisé par ce module.
    void launchChallengeBoard();
    // EN: openPostCombatMenu declares or implements a focused behavior used by this module.
    // FR: openPostCombatMenu déclare ou implémente un comportement précis utilisé par ce module.
    bool openPostCombatMenu();
    void addOutOfCombatUtilityOptions(MenuScreen& screen, bool inventoryAvailable = true, bool saveAvailable = true) const;
    bool handleOutOfCombatUtilityChoice(int choice, bool inventoryAvailable = true);
    void openOutOfCombatUtilityMenu(bool inventoryAvailable = true);
    void openQuickCharacterMenu(bool inventoryAvailable = true);
    void openQuickWorldMenu();
    void openQuickSessionOptionsMenu();
    void openQuickSaveOptionsMenu();
    void openInterfaceSettingsMenu();
    void openGuardianInputMenu();
    // EN: openExchangeMenu declares or implements a focused behavior used by this module.
    // FR: openExchangeMenu déclare ou implémente un comportement précis utilisé par ce module.
    void openExchangeMenu();
    // EN: saveCurrentProgress declares or implements a focused behavior used by this module.
    // FR: saveCurrentProgress déclare ou implémente un comportement précis utilisé par ce module.
    void saveCurrentProgress(const std::string& reason) const;

    std::string getDifficultyName() const;
    std::string getDeathRuleName() const;
    void publishGuiHud(bool inCombat = false) const;

public:
    // EN: Game declares or implements a focused behavior used by this module.
    // FR: Game déclare ou implémente un comportement précis utilisé par ce module.
    Game();
    // EN: run declares or implements a focused behavior used by this module.
    // FR: run déclare ou implémente un comportement précis utilisé par ce module.
    void run();
    // EN: runFromGuiSession launches the full Dinotofu gameplay engine directly inside an active GUI UiBridge session.
    // FR: runFromGuiSession lance le moteur complet Dinotofu directement dans une session IG Qt6 active via UiBridge.
    // Returns true when the player explicitly requested to quit the application (e.g. Save & Quit).
    bool runFromGuiSession(
        const std::string& preselectedAccount,
        const std::string& preselectedCharacterName = "",
        bool forceCharacterMenu = false
    );
};

#endif
