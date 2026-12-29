// EN: SaveManager.hpp briefly defines this Dinotofu module and its responsibilities.
// FR: SaveManager.hpp résume brièvement ce module de Dinotofu et ses responsabilités.
// English: This file prepares Dinotofu save helpers. Code identifiers stay in English; player-facing text can stay in French.
// Français : Ce fichier prépare les helpers de sauvegarde Dinotofu. Les identifiants restent en anglais ; les textes affichés au joueur peuvent rester en français.
// Description: Minimal JSON-like save manager for accounts, playable characters, future bestiary and materials.

#ifndef INCLUDE_SAVE_SAVEMANAGER_HPP
#define INCLUDE_SAVE_SAVEMANAGER_HPP

#include "entity/Player.hpp"
#include "progression/DifficultyMode.hpp"
#include "progression/DeathRuleMode.hpp"

#include <string>
#include <vector>

struct AccountSaveSummary
{
    std::string accountName;
    std::string path;
    int playableCharacterCount = 0;
    int unlockedTitleCount = 0;
    int tournamentTitleCount = 0;
    long long totalRealPlayTimeSeconds = 0;
    std::string lastActivityText;
    std::string savedForVersion;
};

struct AccountUnlockedTitleInfo
{
    std::string name;
    std::string unlockedAt;
    std::string characterName;
};

struct AccountTournamentTitleInfo
{
    std::string name;
    std::string unlockedAt;
    std::string characterName;
    std::string tournamentId;
    std::string tournamentName;
    std::string tournamentStartDate;
    std::string tournamentEndDate;
};

struct CharacterSaveSummary
{
    std::string accountName;
    std::string creatorAccountName;
    std::string currentOwnerAccountName;
    std::string characterName;
    std::string raceName;
    int characterAge = 18;
    std::string visualPresentation = "Non précisé";
    std::string visualVariant = "Variante A";
    std::string className;
    DifficultyMode difficulty;
    DeathRuleMode deathRule;
    int level;
    bool clone;
    bool altered = false;
    std::string gameVersion;
    std::string createdAt;
    long long realPlayTimeSeconds = 0;
    long long totalCopperCurrency = 0;
    int worldDaysElapsed = 0;
    int worldDayProgressUnits = 0;
    std::string lastSavedAt;
    std::string createdForVersion;
    std::string lastAdaptedVersion;
    bool storyModeStarted = false;
    int storyChapter = 0;
    int storyStep = 0;
    bool tournamentCharacter = false;
    std::string tournamentId;
    std::string tournamentName;
    std::string tournamentStartDate;
    std::string tournamentEndDate;
    std::string lastActivityText;
    std::string path;
};

class SaveManager
{
public:
    // EN: ensureSaveDirectories declares or implements a focused behavior used by this module.
    // FR: ensureSaveDirectories déclare ou implémente un comportement précis utilisé par ce module.
    static bool ensureSaveDirectories();
    static int deleteEphemeralStoryCloneSaves();

    // EN: accountExists declares or implements a focused behavior used by this module.
    // FR: accountExists déclare ou implémente un comportement précis utilisé par ce module.
    static bool accountExists(const std::string& accountName);

    static bool saveAccountSnapshot(
        const std::string& accountName
    );

    // Account trophy history: only legitimate (non-altered) character progression is merged here.
    static std::vector<std::string> getAccountUnlockedTitles(const std::string& accountName);
    static std::vector<AccountUnlockedTitleInfo> getAccountUnlockedTitleDetails(const std::string& accountName);
    static bool mergeAccountUnlockedTitles(
        const std::string& accountName,
        const std::vector<std::string>& titles,
        const std::string& characterName = ""
    );

    // Separate tournament trophy history (kept strictly separate from base account titles).
    static std::vector<AccountTournamentTitleInfo> getAccountTournamentTitleDetails(const std::string& accountName);
    static bool mergeAccountTournamentUnlockedTitles(
        const std::string& accountName,
        const std::vector<std::string>& titles,
        const std::string& characterName,
        const std::string& tournamentId,
        const std::string& tournamentName,
        const std::string& tournamentStartDate,
        const std::string& tournamentEndDate
    );

    // Account-level Adventurer guild entry exam pass tracking (enables exam bypass after 2+ passes on non-tournament characters).
    static bool recordAccountGuildExamPassed(
        const std::string& accountName,
        const std::string& characterName
    );
    static int countAccountGuildExamPasses(
        const std::string& accountName,
        const std::string& excludeCharacterName = ""
    );

    // Account-wide signed Ed25519 gift tokens (opt-in per character, re-verified on every activation).
    static std::vector<std::string> getAccountGiftTokens(const std::string& accountName);
    static bool addAccountGiftToken(
        const std::string& accountName,
        const std::string& signedToken
    );

    static bool savePlayerSnapshot(
        const Player& player,
        const std::string& accountName,
        DifficultyMode difficulty
    );

    static bool savePlayerSnapshot(
        const Player& player,
        const std::string& accountName,
        DifficultyMode difficulty,
        DeathRuleMode deathRule
    );

    static bool savePlayerExchangePair(
        const Player& firstPlayer,
        const std::string& firstAccountName,
        DifficultyMode firstDifficulty,
        DeathRuleMode firstDeathRule,
        const Player& secondPlayer,
        const std::string& secondAccountName,
        DifficultyMode secondDifficulty,
        DeathRuleMode secondDeathRule
    );

    // EN: listAccounts declares or implements a focused behavior used by this module.
    // FR: listAccounts déclare ou implémente un comportement précis utilisé par ce module.
    static std::vector<AccountSaveSummary> listAccounts();
    // EN: listPlayableCharacters declares or implements a focused behavior used by this module.
    // FR: listPlayableCharacters déclare ou implémente un comportement précis utilisé par ce module.
    static std::vector<CharacterSaveSummary> listPlayableCharacters(const std::string& accountName);

    static bool loadPlayerSnapshot(
        const CharacterSaveSummary& summary,
        Player& player,
        DifficultyMode& difficulty
    );

    static bool loadPlayerSnapshot(
        const CharacterSaveSummary& summary,
        Player& player,
        DifficultyMode& difficulty,
        DeathRuleMode& deathRule
    );

    // EN: Creates a versioned, non-overwriting checkpoint before an important save migration.
    // FR: Crée un point de sauvegarde versionné et non écrasant avant une migration importante.
    static bool createImportantUpdateBackup(
        const CharacterSaveSummary& summary,
        std::string& backupDirectory
    );

    static bool movePlayableCharacterToDead(
        const std::string& accountName,
        const std::string& characterName
    );
    // EN: deletePlayableCharacter declares or implements a focused behavior used by this module.
    // FR: deletePlayableCharacter déclare ou implémente un comportement précis utilisé par ce module.
    static bool deletePlayableCharacter(const CharacterSaveSummary& summary);
    // EN: deleteAccountAndLinkedCharacters declares or implements a focused behavior used by this module.
    // FR: deleteAccountAndLinkedCharacters déclare ou implémente un comportement précis utilisé par ce module.
    static bool deleteAccountAndLinkedCharacters(const std::string& accountName);

    // EN: exportAccountPackage declares or implements a focused behavior used by this module.
    // FR: exportAccountPackage déclare ou implémente un comportement précis utilisé par ce module.
    static bool exportAccountPackage(const std::string& accountName, std::string& exportedPath);
    // EN: exportCharacterPackage declares or implements a focused behavior used by this module.
    // FR: exportCharacterPackage déclare ou implémente un comportement précis utilisé par ce module.
    static bool transferCharacterOwnership(const CharacterSaveSummary& summary, const std::string& targetAccountName);
    static bool exportCharacterPackage(const CharacterSaveSummary& summary, std::string& exportedPath);
    // EN: exportCharacterClonePackage declares or implements a focused behavior used by this module.
    // FR: exportCharacterClonePackage déclare ou implémente un comportement précis utilisé par ce module.
    static bool exportCharacterClonePackage(const CharacterSaveSummary& summary, std::string& exportedPath);
    // EN: importAccountPackage declares or implements a focused behavior used by this module.
    // FR: importAccountPackage déclare ou implémente un comportement précis utilisé par ce module.
    static bool importAccountPackage(const std::string& packagePath, std::string& importedAccountName);

    // EN: buildSafeFileName declares or implements a focused behavior used by this module.
    // FR: buildSafeFileName déclare ou implémente un comportement précis utilisé par ce module.
    static std::string buildSafeFileName(const std::string& value);
    // EN: getAccountSavePath declares or implements a focused behavior used by this module.
    // FR: getAccountSavePath déclare ou implémente un comportement précis utilisé par ce module.
    static std::string getAccountSavePath(const std::string& accountName);
    // EN: getCharacterSavePath declares or implements a focused behavior used by this module.
    // FR: getCharacterSavePath déclare ou implémente un comportement précis utilisé par ce module.
    static std::string getCharacterSavePath(const std::string& accountName, const std::string& characterName);
};

#endif
