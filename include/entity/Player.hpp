// EN: Player.hpp briefly defines this Dinotofu module and its responsibilities.
// FR: Player.hpp résume brièvement ce module de Dinotofu et ses responsabilités.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#ifndef INCLUDE_ENTITY_PLAYER_HPP
#define INCLUDE_ENTITY_PLAYER_HPP

#include "entity/Entity.hpp"
#include "class_system/PlayerClass.hpp"
#include "item/Inventory.hpp"
#include "progression/DifficultyMode.hpp"
#include "character/CharacterRace.hpp"
#include "progression/language/LanguageKnowledge.hpp"
#include "progression/DndAttributes.hpp"
#include "quest/QuestLog.hpp"
#include "progression/blessing/BlessingInventory.hpp"
#include "entity/player/PlayerHistoryTypes.hpp"
#include "world/npc/NpcKnownFact.hpp"

#include <chrono>
#include <string>
#include <unordered_map>
#include <vector>

class Random;

struct PlayerLocalSubscription
{
    std::string id;
    std::string name;
    int expiresAtDay = -1;
    bool cancellationRequested = false;
    int renewalPrice = 0;
};

struct PlayerExplorationCooldown
{
    std::string key;
    int expiresAtDay = -1;
};

struct PlayerPersistentCounter
{
    std::string key;
    int value = 0;
};

struct PlayerJournalRecord
{
    std::string category;
    std::string key;
    std::string label;
    std::string locationId;
    int count = 0;
    int lastDay = 0;
};

struct PlayerCityVault
{
    std::string cityId;
    Inventory inventory;
    bool purchased = false;
    int level = 0;
    bool placeOptimized = false;
    bool preparedStorage = false;
    // V3.51.52: paid protection counts only days spent away from this city.
    int securityDaysRemaining = 0;
    bool raidPending = false;
    int raidDeadlineDay = -1;
    int lastRaidCheckDay = -1;
};

struct PlayerVaultTheftCase
{
    std::string caseId;
    std::string cityId;
    int createdDay = 0;
    int lastLeadDay = 0;
    int clues = 0;
    bool culpritIdentified = false;
    std::string identifiedRivalId;
    std::string holderType = "unknown";
    std::string holderLabel = "auteur inconnu";
    std::string holderWorldContactId;
    std::string holderLocationId;
    std::string holderLocationLabel;
    std::string holderExplorationBiome;
    int handoffCount = 0;
    int holderObservationCount = 0;
    int negotiationAttempts = 0;
    int confrontationAttempts = 0;
    int holderPressure = 0;
    int holderCooperation = 0;
    int holderClosedUntilDay = -1;
    bool holderReportedToGuard = false;
    int lastHolderInteractionDay = -1;
    bool holderAlerted = false;
    bool resolved = false;

    long long stolenCopper = 0;
    bool hasWeapon = false;
    Weapon stolenWeapon;
    bool hasArmor = false;
    Armor stolenArmor;
    bool hasConsumable = false;
    Consumable stolenConsumable;
    std::string stolenMaterialId;
    std::string stolenMaterialName;
    std::string stolenMaterialQuality = "normal";
    int stolenMaterialQuantity = 0;
};

enum class VaultTheftExplorationObservation
{
    SuspiciousTrail,
    SuspiciousExchange,
    RecognizedProperty
};

struct VaultTheftExplorationObservationResult
{
    bool occurred = false;
    std::string caseId;
    int cluesBefore = 0;
    int cluesGained = 0;
    int cluesAfter = 0;
    bool recognizedStolenProperty = false;
    bool targetIdentifiedNow = false;
    std::string targetLabel;
    std::vector<std::string> lines;
};

enum class VaultTheftContactAction
{
    Observe,
    NegotiateReturn,
    RequestGuardIntervention,
    SearchCache
};

struct VaultTheftContactInteractionResult
{
    bool available = false;
    bool success = false;
    bool propertyRecovered = false;
    bool guardInvolved = false;
    bool contactCooperated = false;
    bool contactTemporarilyClosed = false;
    int economyCost = 0;
    int cluesBefore = 0;
    int cluesAfter = 0;
    std::string caseId;
    std::string contactLabel;
    std::string locationLabel;
    std::vector<std::string> lines;
};



struct PlayerBattlefieldRecoveryCache
{
    std::string cacheId;
    std::string cityId;
    std::string contextId;
    std::string locationLabel;
    int createdDay = 0;
    int lastAttemptDay = -1;
    int searchAttempts = 0;
    int disturbanceLevel = 0;
    // V3.51.62: an unresolved important-loot cache can physically move through the world.
    // Values stay generic (field / nearby_cache / guard / civilian / unknown_holder) so the
    // recovery system does not invent a named culprit without evidence.
    std::string custodyState = "field";
    std::string custodyLabel;
    int lastMovementDay = -1;
    int movementCount = 0;
    bool locationKnown = true;
    bool resolved = false;
    Inventory inventory;
};

struct BattlefieldRecoveryAttemptResult
{
    bool available = false;
    bool success = false;
    bool recoveredProperty = false;
    bool relocated = false;
    bool custodyChanged = false;
    bool securedByGuard = false;
    bool foundByCivilian = false;
    int chancePercent = 0;
    int ageDays = 0;
    std::string cacheId;
    std::string locationLabel;
    std::string custodyState;
    std::string custodyLabel;
    std::vector<std::string> lines;
};

struct PlayerCrimeContactState
{
    std::string contactId;
    std::string displayName;
    int firstSeenDay = 0;
    int lastInteractionDay = -1;
    int encounters = 0;
    int observations = 0;
    int negotiations = 0;
    int guardConfrontations = 0;
    int pressure = 0;
    int cooperation = 0;
    int fledUntilDay = -1;
    int detainedUntilDay = -1;
    int provisionalDetentions = 0;
    int releases = 0;
    int returnsAfterFlight = 0;
    int lastReleaseDay = -1;
    int lastReturnDay = -1;
    std::string knownRole;
    // V3.51.65: known inter-city affiliation. This is a warning channel, not omniscience.
    std::string homeCityId;
    std::string networkId;
    int networkWarnings = 0;
    int lastNetworkWarningDay = -1;
    std::string lastWarningSourceId;
    // Persistent social memory for known criminal contacts. Positive favorBalance means the contact
    // owes the player; negative means the player owes the contact. These fields are optional in saves.
    int reliability = 50;
    int favorBalance = 0;
    int rivalry = 0;
    int fulfilledDeals = 0;
    int brokenDeals = 0;
    int ruptureUntilDay = -1;
    bool reportedToGuard = false;
    bool arrested = false; // Reserved for a future proven/long-term arrest, not provisional detention.
};

struct PlayerHomeState
{
    bool owned = false;
    std::string cityId;
    bool fullyPurchased = false;
    int rentAmount = 0;
    int nextRentDueDay = -1;
    std::string npcSpouseName;
    std::string playerSpouseId;
    bool playerMarriageSlotUsed = false;
};

struct PlayerHestiaStoryState
{
    bool rescued = false;
    bool materialized = false;
    std::string residence = "unknown"; // active_party / guild_diane / player_home / unavailable
    int trust = 0;
    int awakeningStage = 0; // 0..3 large divine/light awakenings
    int lastVisitDay = -1;
    int nextSmallFindDay = -1;
    bool sacrificeConsumed = false;
};


struct HestiaArtifactEssenceRecord
{
    std::string familyId;
    int acceptedKills = 0;
};

struct PlayerHestiaArtifactState
{
    bool granted = false;
    int level = 1;
    int killsTowardNextLevel = 0;
    std::string primaryForm = "adaptive";
    std::string secondaryForm;
    std::string activeForm = "primary";
    bool secondFormUnlocked = false;
    std::vector<HestiaArtifactEssenceRecord> absorbedEssences;
};

struct PlayerCurse
{
    std::string id;
    std::string name;
    std::string severity;
    std::string origin;
    std::string description;
    std::string removalHint;
    std::string symptomCategories;
    std::string discoveredSymptomCategories;
    std::string excludedSymptomCategories;
    int diagnosisLevel = 0;
    int appliedAtDay = 0;
    int expiresAtDay = -1;
    int exorcismProgress = 0;
    int exorcismRequiredVisits = 0;
    int curseLevel = 1;
    int maxCurseLevel = 1;
    bool evolvesOverTime = false;
    int escalationIntervalDays = 0;
    int nextEscalationDay = -1;
    int churchRemovalMaxLevel = 99;
    bool becomesSpecialRemovalWhenTooHigh = false;
    std::string highLevelRemovalHint;
    bool removableByChurch = false;
    int bossIdRequiredToBreak = 0;
    bool lifeLong = false;
};

class Player : public Entity
{
public:
    static const int MAX_LEVEL = 255;
    static const int MAX_EQUIPPED_ACTIVE_SKILLS = 10;
    static const int MAX_ENABLED_PASSIVE_SKILLS = 10;

private:
    int level;
    int experience;
    int currentMana;
    int manaExhaustionTurns;

    Inventory inventory;
    Inventory cityVault;
    bool cityVaultPurchased;
    int cityVaultLevel;
    bool cityVaultPlaceOptimized;
    bool cityVaultPreparedStorage;
    int cityVaultSecurityDaysRemaining;
    bool cityVaultRaidPending;
    int cityVaultRaidDeadlineDay;
    int cityVaultLastRaidCheckDay;
    // V3.51.53: short batching window for recall messenger fees. Optional save fields keep reloads honest.
    int cityVaultLastRecallMessengerStamp = -1000000;
    std::string cityVaultLastRecallMessengerSourceCityId;
    std::string cityVaultLastRecallMessengerDestinationCityId;
    std::vector<PlayerCityVault> cityVaults;
    std::vector<PlayerVaultTheftCase> vaultTheftCases;
    std::vector<PlayerBattlefieldRecoveryCache> battlefieldRecoveryCaches;
    std::vector<PlayerCrimeContactState> crimeContactStates;
    int backpackTier;
    std::string currentCityId;
    std::vector<std::string> registeredGuildCityIds;
    int equippedWeaponIndex;
    int equippedArmorIndex;
    CharacterRace race;
    std::vector<PlayerLanguageKnowledge> languageKnowledge;
    int characterAge = 18;
    std::string visualPresentation = "Non précisé";
    std::string visualVariant = "Morphologie standard";
    // V3.51.58: morphology can evolve in-play without rewriting the creation-time visual variant.
    std::string bodyMorphology;
    std::string morphologyProgramTarget;
    int morphologyProgramSessions = 0;
    int morphologyProgramStartedDay = -1;
    int morphologyProgramLastSessionDay = -1;
    DndAttributes attributes;
    QuestLog questLog;
    int unspentAttributePoints;

    std::vector<std::string> unlockedPassiveSkills;
    std::vector<std::string> unlockedActiveSkills;
    std::vector<std::string> enabledPassiveSkills;
    std::vector<std::string> equippedActiveSkills;
    int daggerKillProgress;
    int bowKillProgress;
    int bareHandKillProgress;
    int staffKillProgress;
    int swordKillProgress;
    int axeKillProgress;
    int hammerKillProgress;
    int spearKillProgress;

    int combatsStarted;
    int worldDaysElapsed;
    int worldDayProgressUnits;
    std::vector<PlayerLocalSubscription> localSubscriptions;
    std::vector<PlayerCurse> activeCurses;
    BlessingInventory blessingInventory;
    int localSubscriptionRenewalPaidThisWeek;
    std::vector<std::string> pendingWorldTimeReportLines;
    int victories;
    int defeats;
    int escapes;
    // Transient combat-only escape progress. Never serialized: it is reset when a new combat starts.
    int escapeOpeningProgress;
    int successfulEscapeOpenings;
    int deaths;
    int enemiesKilled;
    int bossesKilled;
    int pvpVictories;
    int pvpDefeats;
    std::vector<std::string> pvpLethalEliminations;
    std::vector<int> unlockedBossIds;
    std::vector<int> recentBossIds;
    std::vector<int> defeatedBossIds;
    int recentBossCooldownExpiresAtDay;
    int rareBossDiscoveryCooldownExpiresAtDay;
    std::vector<std::string> bossDiscoveryLocations;
    std::vector<std::string> recentExplorationEventKeys;
    std::vector<std::string> recentExplorationChallengeKeys;
    std::vector<PlayerExplorationCooldown> explorationSceneCooldowns;
    std::vector<PlayerPersistentCounter> shopPromotionPurchaseCounters;
    std::vector<PlayerJournalRecord> canonicalJournalRecords;
    std::unordered_map<std::string, std::size_t> canonicalJournalIndex;
    std::unordered_map<std::string, std::size_t> canonicalJournalScopedIndex;
    void rebuildCanonicalJournalIndex();
    std::vector<PlayerHistoricalEvent> historicalEvents;
    std::vector<PlayerRivalRecord> rivalRecords;
    std::vector<NpcKnownFact> npcKnownFacts;
    std::vector<std::string> recentCombatEquipmentUsage;
    bool bossEquipmentSealActive;
    std::string bossEquipmentSealReason;
    bool challengeCombatTrackingActive;
    int challengeCombatConsumablesUsed;
    int challengeCombatSkillsUsed;
    int challengeCombatNonBasicAttacksUsed;
    int challengeCombatBasicAttacksUsed;
    int challengeCombatDefenseTurns;
    int challengeCombatTurnsTaken;
    int challengeCombatDamageTaken;
    int challengeCombatSummonActions;
    int challengeCombatPartySize;
    int challengeCombatAlivePartyCount;

    bool zelefCorrosionPresent;
    int zelefMaxHpStolen;
    bool grinkaBossTheftPresent;
    int grinkaStolenGold;
    bool grinkaHasStolenWeapon;
    bool grinkaHasStolenArmor;
    Weapon grinkaStolenWeapon;
    Armor grinkaStolenArmor;

    bool cloneCharacter;

    bool alteredByCheats;
    bool godModeEnabled;
    bool infiniteConsumablesEnabled;
    bool indestructibleEquipmentEnabled;
    bool equipmentProtectionEnabled;
    bool storySkipEnabled;
    bool specialChallengeAccessUnlocked;

    bool godModeKnown;
    bool infiniteConsumablesKnown;
    bool indestructibleEquipmentKnown;
    bool equipmentProtectionKnown;
    bool storySkipKnown;
    bool specialChallengeAccessKnown;
    bool creatorMessageKnown;

    std::string nextAmmunitionChoiceId;
    std::string lastConsumedAmmunitionId;
    std::string ammunitionSelectionPolicy;
    std::string magicMaterialSelectionPolicy;
    std::string lootPickupPolicy;
    std::vector<std::string> ignoredLootCategoryIds;
    std::vector<std::string> ignoredLootMaterialIds;

    int goldCheatUseCount;
    int levelCheatUseCount;
    int maxLevelCheatUseCount;
    int refundCheatUseCount;
    int resetCheatUseCount;
    int switchClassCheatUseCount;
    int lethalCheatAttemptCount;
    int worldGazeCombatsRemaining;
    int worldGazeMaxHpPenalty;

    int refundUsesRemaining;

    std::string createdAtText;
    long long accumulatedRealPlaySeconds;
    std::chrono::steady_clock::time_point realPlaySessionStartedAt;
    std::string createdForVersion;
    std::string lastAdaptedVersion;
    std::string creatorAccountName;
    std::string currentOwnerAccountName;
    bool tournamentCharacter = false;
    std::string tournamentId;
    std::string tournamentName;
    std::string tournamentStartDate;
    std::string tournamentEndDate;
    std::vector<std::string> starterKitLog;
    std::vector<std::string> titles;
    std::string activeTitle;
    std::vector<std::string> activeTitles;
    std::string interfaceHintFrequency;
    bool revealHiddenTitles;
    bool conciseCombatDisplay;
    bool graphicalImagesEnabled;
    int storyChapter;
    int storyStep;
    int storyCityDevelopmentLevel;
    bool storyModeStarted;
    PlayerHomeState homeState;
    PlayerHestiaStoryState hestiaStoryState;
    PlayerHestiaArtifactState hestiaArtifactState;
    // EN: reduceWorldGazeDurationAfterCombat declares or implements a focused behavior used by this module.
    // FR: reduceWorldGazeDurationAfterCombat déclare ou implémente un comportement précis utilisé par ce module.

    void syncCurrentCityVaultRecord();
    void loadCurrentCityVaultRecord();
    const PlayerCityVault* findCityVaultRecord(const std::string& cityId) const;
    PlayerCityVault* findCityVaultRecord(const std::string& cityId);
    static int calculateVaultCapacity(bool purchased, int level);
    static int calculateVaultUsedSlots(const Inventory& vault, bool placeOptimized = false, bool preparedStorage = false);

    void reduceWorldGazeDurationAfterCombat();
    void normalizeSkillLoadout();

    // EN: getEquippedArmorMaxHpBonus declares or implements a focused behavior used by this module.
    // FR: getEquippedArmorMaxHpBonus déclare ou implémente un comportement précis utilisé par ce module.
    int getEquippedArmorMaxHpBonus() const;
    // EN: applyRaceStartingBonus declares or implements a focused behavior used by this module.
    // FR: applyRaceStartingBonus déclare ou implémente un comportement précis utilisé par ce module.
    void applyRaceStartingBonus(CharacterRace selectedRace);
    void processEndOfWorldDay();
    void maybeAppendCurseMalaiseLine(int salt);
    void appendWeeklyRenewalSummaryIfNeeded();
    bool grantTitleInternal(const std::string& title, bool allowWhenAltered, bool allowAutomaticMetaTitles);

public:
    // EN: Player declares or implements a focused behavior used by this module.
    // FR: Player déclare ou implémente un comportement précis utilisé par ce module.
    Player();

    Player(
        const std::string& name,
        const PlayerClass& playerClass
    );

    // EN: getLevel declares or implements a focused behavior used by this module.
    // FR: getLevel déclare ou implémente un comportement précis utilisé par ce module.
    int getLevel() const;
    // EN: getExperience declares or implements a focused behavior used by this module.
    // FR: getExperience déclare ou implémente un comportement précis utilisé par ce module.
    int getExperience() const;
    int getMaxMana() const;
    int getMana() const;
    int getManaExhaustionTurns() const;
    bool spendMana(int amount);
    void restoreMana(int amount);
    void restoreManaToFull();
    void regenerateManaForCombatTurn();
    void applyManaExhaustion(int turns);
    bool consumeManaExhaustionTurn();
    void setLoadedManaState(int mana, int exhaustionTurns);
    void applyPermanentClassEvolution(
        const std::string& evolvedClassName,
        int hpGain,
        int minDamageGain,
        int maxDamageGain,
        int critGain
    );
    std::string getMagicChannelingStyleLabel() const;
    std::string getMagicRecoveryLabel() const;
    std::string getMagicSupportStatusLine() const;
    int getMagicRecoveryAdjustment() const;
    // EN: getUnspentAttributePoints declares or implements a focused behavior used by this module.
    // FR: getUnspentAttributePoints déclare ou implémente un comportement précis utilisé par ce module.
    int getUnspentAttributePoints() const;
    // EN: getAttributes declares or implements a focused behavior used by this module.
    // FR: getAttributes déclare ou implémente un comportement précis utilisé par ce module.
    const DndAttributes& getAttributes() const;

    // EN: getRace declares or implements a focused behavior used by this module.
    // FR: getRace déclare ou implémente un comportement précis utilisé par ce module.
    CharacterRace getRace() const;
    const std::vector<PlayerLanguageKnowledge>& getLanguageKnowledge() const;
    int getLanguageKnowledgeLevel(const std::string& languageId) const;
    int getLanguageStudyProgress(const std::string& languageId) const;
    void setLanguageKnowledgeLevel(const std::string& languageId, int level, bool nativeLanguage = false);
    void setLanguageStudyProgress(const std::string& languageId, int progress);
    void addLanguageStudyProgress(const std::string& languageId, int amount);
    void setLoadedLanguageKnowledge(const std::vector<PlayerLanguageKnowledge>& loadedKnowledge);
    std::string getRaceText() const;
    int getCharacterAge() const;
    const std::string& getVisualPresentation() const;
    const std::string& getVisualVariant() const;
    std::string getBodyMorphology() const;
    bool hasActiveMorphologyProgram() const;
    const std::string& getMorphologyProgramTarget() const;
    int getMorphologyProgramSessions() const;
    int getMorphologyProgramStartedDay() const;
    int getMorphologyProgramLastSessionDay() const;
    bool canStartMorphologyProgram(const std::string& target) const;
    bool startMorphologyProgram(const std::string& target);
    bool canPerformMorphologySession() const;
    bool performMorphologySession();
    bool cancelMorphologyProgram();
    bool tryCompleteMorphologyProgram();
    void setLoadedMorphologyProgramState(const std::string& morphology, const std::string& target, int sessions, int startedDay, int lastSessionDay);
    std::string getAgeBandText() const;
    std::string getAppearanceDescription() const;
    void setAppearanceProfile(int age, const std::string& presentation, const std::string& variant);
    const std::string& getCreatedAtText() const;
    long long getRealPlayTimeSeconds() const;
    void setLoadedRealPlayTimeSeconds(long long seconds);
    const std::string& getCreatedForVersion() const;
    const std::string& getLastAdaptedVersion() const;
    void setVersionMetadata(const std::string& createdAt, const std::string& createdFor, const std::string& lastAdapted);

    const std::vector<std::string>& getTitles() const;
    const std::string& getActiveTitle() const;
    const std::vector<std::string>& getActiveTitles() const;
    std::string getActiveTitleSummary() const;
    std::vector<std::string> describeActiveTitleEffects() const;
    const std::string& getInterfaceHintFrequency() const;
    std::string getInterfaceHintFrequencyLabel() const;
    void setInterfaceHintFrequency(const std::string& frequency);
    bool areHiddenTitlesRevealed() const;
    void setRevealHiddenTitles(bool enabled);
    bool usesConciseCombatDisplay() const;
    void setConciseCombatDisplay(bool enabled);
    bool areInterfaceHintsDisabled() const;
    bool areInterfaceHintsFrequent() const;
    bool areGraphicalImagesEnabled() const;
    std::string getGraphicalImagesSettingLabel() const;
    void setGraphicalImagesEnabled(bool enabled);
    void forceTerminalImagePolicy();
    int getStoryChapter() const;
    int getStoryStep() const;
    int getStoryCityDevelopmentLevel() const;
    bool hasStoryModeStarted() const;
    std::string getStoryProgressLabel() const;
    void setLoadedStoryProgress(int chapter, int step, int cityDevelopment, bool started);
    const PlayerHomeState& getHomeState() const;
    PlayerHomeState& getMutableHomeState();
    void setLoadedHomeState(const PlayerHomeState& state);
    const PlayerHestiaStoryState& getHestiaStoryState() const;
    PlayerHestiaStoryState& getMutableHestiaStoryState();
    void setLoadedHestiaStoryState(const PlayerHestiaStoryState& state);
    const PlayerHestiaArtifactState& getHestiaArtifactState() const;
    PlayerHestiaArtifactState& getMutableHestiaArtifactState();
    void setLoadedHestiaArtifactState(const PlayerHestiaArtifactState& state);
    bool startStoryMode();
    bool setStoryProgress(int chapter, int step, int cityDevelopment);
    bool hasTitle(const std::string& title) const;
    bool grantTitle(const std::string& title);
    // EN: Explicit cheat-only title grant. It can affect this character but must never be treated as legitimate account progression.
    // FR: Attribution explicite réservée aux cheats. Elle peut toucher ce personnage mais ne doit jamais valider la progression légitime du compte.
    bool grantCharacterOnlyTitleFromCheat(const std::string& title);
    bool setActiveTitle(const std::string& title);
    bool setActiveTitleSlot(int slotIndex, const std::string& title);
    bool unequipActiveTitleSlot(int slotIndex);
    bool equipTitle(const std::string& title);
    void setLoadedTitles(const std::vector<std::string>& loadedTitles, const std::string& loadedActiveTitle);
    void setLoadedTitles(const std::vector<std::string>& loadedTitles, const std::string& loadedActiveTitle, const std::vector<std::string>& loadedActiveTitles);
    void markAdaptedToCurrentVersion();
    const std::string& getCreatorAccountName() const;
    const std::string& getCurrentOwnerAccountName() const;
    void setOwnershipMetadata(const std::string& creatorAccount, const std::string& currentOwnerAccount);

    bool isTournamentCharacter() const;
    const std::string& getTournamentId() const;
    const std::string& getTournamentName() const;
    const std::string& getTournamentStartDate() const;
    const std::string& getTournamentEndDate() const;
    std::string getTournamentBadgeSummary() const;
    void setTournamentMetadata(
        bool active,
        const std::string& id,
        const std::string& name,
        const std::string& startDate,
        const std::string& endDate
    );
    const std::vector<std::string>& getStarterKitLog() const;
    void setLoadedStarterKitLog(const std::vector<std::string>& log);
    void recordStarterKitEntry(const std::string& entry);
    std::vector<std::string> applyHeavyVersionAdaptation(DifficultyMode difficulty);
    // EN: setRace declares or implements a focused behavior used by this module.
    // FR: setRace déclare ou implémente un comportement précis utilisé par ce module.
    void setRace(CharacterRace selectedRace, bool silent = true);
    // EN: applyFlatStatBonus declares or implements a focused behavior used by this module.
    // FR: applyFlatStatBonus déclare ou implémente un comportement précis utilisé par ce module.
    void applyFlatStatBonus(int maxHpBonus, int minDamageBonus, int maxDamageBonus, int criticalDamageBonus);
    // EN: setLoadedProgress declares or implements a focused behavior used by this module.
    // FR: setLoadedProgress déclare ou implémente un comportement précis utilisé par ce module.
    void setLoadedProgress(int loadedLevel, int loadedExperience, int loadedHp);
    void setLoadedCombatStats(
        int loadedMaxHp,
        int loadedMinDamage,
        int loadedMaxDamage,
        int loadedCriticalDamage,
        int loadedHp
    );
    // EN: setLoadedAttributes declares or implements a focused behavior used by this module.
    // FR: setLoadedAttributes déclare ou implémente un comportement précis utilisé par ce module.
    void setLoadedAttributes(const DndAttributes& loadedAttributes, int loadedUnspentPoints);
    // EN: spendAttributePoint declares or implements a focused behavior used by this module.
    // FR: spendAttributePoint déclare ou implémente un comportement précis utilisé par ce module.
    bool spendAttributePoint(int attributeChoice);
    // EN: displayAttributes declares or implements a focused behavior used by this module.
    // FR: displayAttributes déclare ou implémente un comportement précis utilisé par ce module.
    void displayAttributes() const;

    // EN: getUnlockedPassiveSkills declares or implements a focused behavior used by this module.
    // FR: getUnlockedPassiveSkills déclare ou implémente un comportement précis utilisé par ce module.
    const std::vector<std::string>& getUnlockedPassiveSkills() const;
    // EN: getUnlockedActiveSkills declares or implements a focused behavior used by this module.
    // FR: getUnlockedActiveSkills déclare ou implémente un comportement précis utilisé par ce module.
    const std::vector<std::string>& getUnlockedActiveSkills() const;
    const std::vector<std::string>& getEnabledPassiveSkills() const;
    const std::vector<std::string>& getEquippedActiveSkills() const;
    static std::string getSkillDisplayName(const std::string& skillId);
    bool isPassiveSkillUnlocked(const std::string& skillId) const;
    bool isActiveSkillUnlocked(const std::string& skillId) const;
    bool isPassiveSkillEnabled(const std::string& skillId) const;
    bool isActiveSkillEquipped(const std::string& skillId) const;
    bool enablePassiveSkill(const std::string& skillId);
    bool disablePassiveSkill(const std::string& skillId);
    bool equipActiveSkill(const std::string& skillId);
    bool unequipActiveSkill(const std::string& skillId);
    int getSkillUseCount(const std::string& category, const std::string& key) const;
    int getActiveSkillMasteryLevel(const std::string& actionKey) const;
    std::string getActiveSkillMasteryLabel(const std::string& actionKey) const;
    std::string getActiveSkillMasteryProgressHint(const std::string& actionKey) const;
    std::string getActiveSkillMasteryEffectHint(const std::string& actionKey) const;
    int getPassiveMasteryLevelFromAction(const std::string& actionKey) const;
    std::string getPassiveMasteryLabelFromAction(const std::string& actionKey) const;
    std::string getPassiveMasteryProgressHintFromAction(const std::string& actionKey) const;
    std::string getPassiveMasteryEffectHintFromAction(const std::string& actionKey) const;
    // EN: getDaggerKillProgress declares or implements a focused behavior used by this module.
    // FR: getDaggerKillProgress déclare ou implémente un comportement précis utilisé par ce module.
    int getDaggerKillProgress() const;
    // EN: getBowKillProgress declares or implements a focused behavior used by this module.
    // FR: getBowKillProgress déclare ou implémente un comportement précis utilisé par ce module.
    int getBowKillProgress() const;
    // EN: getBareHandKillProgress declares or implements a focused behavior used by this module.
    // FR: getBareHandKillProgress déclare ou implémente un comportement précis utilisé par ce module.
    int getBareHandKillProgress() const;
    // EN: getStaffKillProgress declares or implements a focused behavior used by this module.
    // FR: getStaffKillProgress déclare ou implémente un comportement précis utilisé par ce module.
    int getStaffKillProgress() const;
    int getSwordKillProgress() const;
    int getAxeKillProgress() const;
    int getHammerKillProgress() const;
    int getSpearKillProgress() const;
    // EN: hasPassiveSkill declares or implements a focused behavior used by this module.
    // FR: hasPassiveSkill déclare ou implémente un comportement précis utilisé par ce module.
    bool hasPassiveSkill(const std::string& skillId) const;
    // EN: hasActiveSkill declares or implements a focused behavior used by this module.
    // FR: hasActiveSkill déclare ou implémente un comportement précis utilisé par ce module.
    bool hasActiveSkill(const std::string& skillId) const;
    // EN: unlockPassiveSkill declares or implements a focused behavior used by this module.
    // FR: unlockPassiveSkill déclare ou implémente un comportement précis utilisé par ce module.
    bool unlockPassiveSkill(const std::string& skillId, const std::string& skillName, bool silent = false);
    // EN: unlockActiveSkill declares or implements a focused behavior used by this module.
    // FR: unlockActiveSkill déclare ou implémente un comportement précis utilisé par ce module.
    bool unlockActiveSkill(const std::string& skillId, const std::string& skillName, bool silent = false);
    // EN: recordGameplaySkillProgressForKills declares or implements a focused behavior used by this module.
    // FR: recordGameplaySkillProgressForKills déclare ou implémente un comportement précis utilisé par ce module.
    void recordGameplaySkillProgressForKills(int amount);
    // EN: refreshLevelAndIdentitySkills declares or implements a focused behavior used by this module.
    // FR: refreshLevelAndIdentitySkills déclare ou implémente un comportement précis utilisé par ce module.
    void refreshLevelAndIdentitySkills(bool silent = false);
    // EN: refreshCareerSkillProgress unlocks passive skills from long-term play statistics.
    // FR: refreshCareerSkillProgress débloque des passifs selon les statistiques durables du personnage.
    void refreshCareerSkillProgress();
    // EN: refreshCurrencyTitles grants permanent money milestones after the wallet really changes.
    // FR: refreshCurrencyTitles accorde les jalons monétaires permanents après un vrai changement de bourse.
    void refreshCurrencyTitles();
    void setLoadedSkillState(
        const std::vector<std::string>& passiveSkills,
        const std::vector<std::string>& activeSkills,
        int daggerProgress,
        int bowProgress,
        int bareHandProgress,
        int staffProgress,
        int swordProgress,
        int axeProgress,
        int hammerProgress,
        int spearProgress
    );
    void setLoadedSkillLoadout(
        const std::vector<std::string>& enabledPassives,
        const std::vector<std::string>& equippedActives
    );
    // EN: displaySkillProgress declares or implements a focused behavior used by this module.
    // FR: displaySkillProgress déclare ou implémente un comportement précis utilisé par ce module.
    void displaySkillProgress() const;

    // EN: getCombatsStarted declares or implements a focused behavior used by this module.
    // FR: getCombatsStarted déclare ou implémente un comportement précis utilisé par ce module.
    int getCombatsStarted() const;
    int getWorldDaysElapsed() const;
    int getWorldDayProgressUnits() const;
    int getWorldDayUnitsPerDay() const;
    int getCurrentWorldDayNumber() const;
    std::string getCurrentWeekdayName() const;
    std::string getCurrentDayPartName() const;
    std::string formatWorldDateLine() const;
    std::string formatWorldDayPartLine() const;
    std::string formatWorldDateTimeLine() const;
    std::string formatWorldTimeChange(int beforeDay, int beforeProgress) const;
    struct SleepRestOutcome
    {
        bool wokeAtNoon = false;
        bool wasLateNight = false;
        int consecutiveLateNights = 0;
    };

    void advanceWorldDays(int days);
    void restUntilNextMorning();
    void napUntilNight();
    SleepRestOutcome restForNight(int forcedRollPercent = -1);
    int getConsecutiveLateNightSleeps() const;
    void advanceWorldDayUnits(int units);

    int getShopPromotionPurchaseCount(const std::string& key) const;
    void recordShopPromotionPurchase(const std::string& key, int amount = 1);
    const std::vector<PlayerPersistentCounter>& getShopPromotionPurchaseCounters() const;
    void setLoadedShopPromotionPurchaseCounters(const std::vector<PlayerPersistentCounter>& counters);

    void recordCanonicalEvent(const std::string& category, const std::string& key, const std::string& label, int amount = 1);
    const std::vector<PlayerJournalRecord>& getCanonicalJournalRecords() const;
    const PlayerJournalRecord* findCanonicalJournalRecord(const std::string& category, const std::string& key, const std::string& locationId = "") const;
    int getCanonicalJournalRecordCount(const std::string& category, const std::string& key, const std::string& locationId = "") const;
    std::vector<PlayerJournalRecord> getTopCanonicalJournalRecords(const std::string& category, int limit = 3) const;
    int getCanonicalJournalCategoryTotal(const std::string& category) const;
    void recordEnemyEncounter(const std::string& enemyName, int amount = 1);
    void recordEnemyKillByName(const std::string& enemyName, int amount = 1);
    void recordBossKillByName(const std::string& bossName, int amount = 1);
    void recordMaterialCollected(const std::string& materialId, const std::string& materialName, int quantity = 1);
    void recordConsumableUsed(const std::string& consumableName, int amount = 1);
    void recordWeaponCategoryUsed(const std::string& categoryName, int amount = 1);
    void recordPnjServed(const std::string& pnjName, int amount = 1);
    void recordQuestTypeCompleted(const std::string& questTypeName, int amount = 1);
    void setLoadedCanonicalJournalRecords(const std::vector<PlayerJournalRecord>& records);

    void recordHistoricalEvent(const std::string& category, const std::string& subjectId, const std::string& label, bool resolved = false);
    const std::vector<PlayerHistoricalEvent>& getHistoricalEvents() const;
    std::vector<PlayerHistoricalEvent> getHistoricalEventsForSubject(const std::string& subjectId, int limit = 12) const;
    void resolveHistoricalEvent(const std::string& eventId);
    void setLoadedHistoricalEvents(const std::vector<PlayerHistoricalEvent>& events);
    void migrateImportantCanonicalHistory();

    std::string createRivalFromEnemy(
        const std::string& enemyName,
        const std::string& enemyFamily,
        int level,
        int maxHp,
        int attack,
        const std::string& reason,
        const std::string& temperament = "survivant prudent",
        int emergenceScore = 0
    );
    PlayerRivalRecord* findMutableRival(const std::string& rivalId);
    const PlayerRivalRecord* findRival(const std::string& rivalId) const;
    const std::vector<PlayerRivalRecord>& getRivalRecords() const;
    void recordRivalEscape(const std::string& rivalId, const std::string& locationId = "");
    void recordRivalReturn(const std::string& rivalId, const std::string& locationId = "");
    void recordRivalWound(const std::string& rivalId, int amount = 1);
    bool rivalHasStolenProperty(const std::string& rivalId) const;
    void recordRivalStolenCopper(const std::string& rivalId, long long copperAmount);
    void recordRivalStolenMaterial(const std::string& rivalId, const Material& material, int quantity);
    bool recoverRivalStolenProperty(const std::string& rivalId);
    void markRivalDefeated(const std::string& rivalId, const std::string& locationId = "");
    void setLoadedRivalRecords(const std::vector<PlayerRivalRecord>& rivals);

    void rememberNpcFact(
        const std::string& npcId,
        const std::string& factType,
        const std::string& subjectId,
        const std::string& label,
        const std::string& sourceType,
        const std::string& sourceId,
        int confidence,
        int evidenceLevel,
        const std::string& claimVariant = "default",
        const std::string& relayChannel = ""
    );
    const std::vector<NpcKnownFact>& getNpcKnownFacts() const;
    std::vector<NpcKnownFact> getNpcKnownFactsFor(const std::string& npcId, int limit = 8) const;
    bool npcKnowsFact(const std::string& npcId, const std::string& factType, const std::string& subjectId) const;
    void setLoadedNpcKnownFacts(const std::vector<NpcKnownFact>& facts);

    const std::vector<PlayerLocalSubscription>& getLocalSubscriptions() const;
    bool hasActiveLocalSubscription(const std::string& subscriptionId) const;
    bool isLocalSubscriptionCancellationRequested(const std::string& subscriptionId) const;
    int getLocalSubscriptionExpiresAtDay(const std::string& subscriptionId) const;
    void activateLocalSubscription(const std::string& subscriptionId, const std::string& name, int durationDays = 7, int renewalPrice = 0);
    bool requestLocalSubscriptionCancellation(const std::string& subscriptionId);
    void removeExpiredLocalSubscriptions();
    void setLoadedLocalSubscriptions(const std::vector<PlayerLocalSubscription>& subscriptions);

    const std::vector<PlayerBattlefieldRecoveryCache>& getBattlefieldRecoveryCaches() const;
    bool hasOpenBattlefieldRecoveryCacheForCity(const std::string& cityId) const;
    std::string createBattlefieldRecoveryCache(
        const std::string& contextId,
        const std::string& locationLabel,
        const Inventory& inventory
    );
    BattlefieldRecoveryAttemptResult attemptBattlefieldRecovery(const std::string& cacheId, Random& random);
    void setLoadedBattlefieldRecoveryCaches(const std::vector<PlayerBattlefieldRecoveryCache>& caches);

    std::vector<PlayerCrimeContactState>& getCrimeContactStates();
    const std::vector<PlayerCrimeContactState>& getCrimeContactStates() const;
    const PlayerCrimeContactState* findCrimeContactState(const std::string& contactId) const;
    PlayerCrimeContactState& getOrCreateCrimeContactState(const std::string& contactId, const std::string& displayName);
    void setLoadedCrimeContactStates(const std::vector<PlayerCrimeContactState>& states);

    const std::vector<PlayerCurse>& getActiveCurses() const;
    int getActiveCurseCount() const;
    bool hasActiveCurse(const std::string& curseId) const;
    bool addOrRefreshCurse(const PlayerCurse& curse);
    bool removeCurse(const std::string& curseId);
    int removeExpiredCurses();
    void setLoadedCurses(const std::vector<PlayerCurse>& curses);

    const std::vector<Blessing>& getActiveBlessings() const;
    int getActiveBlessingCount() const;
    bool hasBlessing(const std::string& blessingId) const;
    bool hasLethalSurvivalBlessing() const;
    bool canReceiveBlessings() const;
    bool addBlessing(const Blessing& blessing);
    void consumeAllBlessings();
    void setLoadedBlessings(const std::vector<Blessing>& blessings);
    bool advanceChurchExorcism(const std::string& curseId);
    bool revealCurseSymptomCategory(const std::string& curseId, const std::string& category);
    bool excludeCurseSymptomCategory(const std::string& curseId, const std::string& category);
    int autoExcludeWrongCurseSymptomCategories(const std::string& curseId, int percentToExclude);
    bool setCurseDiagnosisLevel(const std::string& curseId, int level);
    int processCurseEscalations();
    int removeCursesLockedByBoss(int bossId);
    bool hasCurseEligibleForSpecialSolution(const std::string& solutionId) const;
    int resolveSpecialCurseSolution(const std::string& solutionId);
    int getCursePressureForCategory(const std::string& category) const;
    int getKnownCursePressureForCategory(const std::string& category) const;
    bool hasHighRunicBacklashNeedingEnchanter() const;
    bool stabilizeHighRunicBacklashForEnchanter();
    std::vector<std::string> describeActiveCurses() const;
    void recordLyknirDefeatCurse();

    int getLocalSubscriptionRenewalPaidThisWeek() const;
    void setLocalSubscriptionRenewalPaidThisWeek(int amount);
    const std::vector<std::string>& getPendingWorldTimeReportLines() const;
    std::vector<std::string> consumeWorldTimeReportLines();
    // EN: getVictories declares or implements a focused behavior used by this module.
    // FR: getVictories déclare ou implémente un comportement précis utilisé par ce module.
    int getVictories() const;
    // EN: getDefeats declares or implements a focused behavior used by this module.
    // FR: getDefeats déclare ou implémente un comportement précis utilisé par ce module.
    int getDefeats() const;
    // EN: getEscapes declares or implements a focused behavior used by this module.
    // FR: getEscapes déclare ou implémente un comportement précis utilisé par ce module.
    int getEscapes() const;
    int getEscapeOpeningProgress() const;
    int getSuccessfulEscapeOpenings() const;
    void recordSuccessfulEscapeOpening();
    void resetEscapeOpeningProgress();
    // EN: getDeaths declares or implements a focused behavior used by this module.
    // FR: getDeaths déclare ou implémente un comportement précis utilisé par ce module.
    int getDeaths() const;
    // EN: getEnemiesKilled declares or implements a focused behavior used by this module.
    // FR: getEnemiesKilled déclare ou implémente un comportement précis utilisé par ce module.
    int getEnemiesKilled() const;
    // EN: getBossesKilled declares or implements a focused behavior used by this module.
    // FR: getBossesKilled déclare ou implémente un comportement précis utilisé par ce module.
    int getBossesKilled() const;
    // EN: getPvpVictories declares or implements a focused behavior used by this module.
    // FR: getPvpVictories déclare ou implémente un comportement précis utilisé par ce module.
    int getPvpVictories() const;
    // EN: getPvpDefeats declares or implements a focused behavior used by this module.
    // FR: getPvpDefeats déclare ou implémente un comportement précis utilisé par ce module.
    int getPvpDefeats() const;
    // EN: getPvpLethalEliminations declares or implements a focused behavior used by this module.
    // FR: getPvpLethalEliminations déclare ou implémente un comportement précis utilisé par ce module.
    const std::vector<std::string>& getPvpLethalEliminations() const;
    // EN: getUnlockedBossIds declares or implements a focused behavior used by this module.
    // FR: getUnlockedBossIds déclare ou implémente un comportement précis utilisé par ce module.
    const std::vector<int>& getUnlockedBossIds() const;
    // EN: getRecentBossIds declares or implements a focused behavior used by this module.
    // FR: getRecentBossIds déclare ou implémente un comportement précis utilisé par ce module.
    const std::vector<int>& getRecentBossIds() const;
    int getRecentBossCooldownExpiresAtDay() const;
    int getRareBossDiscoveryCooldownExpiresAtDay() const;
    bool canUseRareBossDiscovery() const;
    bool unlockNextBossVariationFromRareDiscovery(const std::string& location, int cooldownDays = 30);
    std::string getBossDiscoveryLocation(int bossId) const;
    const std::vector<std::string>& getBossDiscoveryLocations() const;
    void setLoadedBossDiscoveryLocations(const std::vector<std::string>& locations);
    bool wasExplorationEventRecentlySeen(const std::string& key) const;
    bool wasExplorationChallengeRecentlySeen(const std::string& key) const;
    void recordExplorationEventKey(const std::string& key);
    void recordExplorationChallengeKey(const std::string& key);
    const std::vector<std::string>& getRecentExplorationEventKeys() const;
    const std::vector<std::string>& getRecentExplorationChallengeKeys() const;
    void setLoadedExplorationVarietyHistory(const std::vector<std::string>& eventKeys, const std::vector<std::string>& challengeKeys);
    bool isExplorationSceneOnCooldown(const std::string& key) const;
    int getExplorationSceneCooldownRemainingDays(const std::string& key) const;
    void startExplorationSceneCooldown(const std::string& key, int durationDays);
    const std::vector<PlayerExplorationCooldown>& getExplorationSceneCooldowns() const;
    void setLoadedExplorationSceneCooldowns(const std::vector<PlayerExplorationCooldown>& cooldowns);
    // EN: getRecentCombatEquipmentUsage declares or implements a focused behavior used by this module.
    // FR: getRecentCombatEquipmentUsage déclare ou implémente un comportement précis utilisé par ce module.
    const std::vector<std::string>& getRecentCombatEquipmentUsage() const;
    // EN: recordCurrentEquipmentUsage declares or implements a focused behavior used by this module.
    // FR: recordCurrentEquipmentUsage déclare ou implémente un comportement précis utilisé par ce module.
    void recordCurrentEquipmentUsage();
    // EN: setLoadedRecentCombatEquipmentUsage declares or implements a focused behavior used by this module.
    // FR: setLoadedRecentCombatEquipmentUsage déclare ou implémente un comportement précis utilisé par ce module.
    void setLoadedRecentCombatEquipmentUsage(const std::vector<std::string>& usage);
    // EN: hasBossEquipmentSeal declares or implements a focused behavior used by this module.
    // FR: hasBossEquipmentSeal déclare ou implémente un comportement précis utilisé par ce module.
    bool hasBossEquipmentSeal() const;
    std::string getBossEquipmentSealReason() const;
    // EN: activateBossEquipmentSeal declares or implements a focused behavior used by this module.
    // FR: activateBossEquipmentSeal déclare ou implémente un comportement précis utilisé par ce module.
    void activateBossEquipmentSeal(const std::string& reason);
    // EN: clearBossEquipmentSeal declares or implements a focused behavior used by this module.
    // FR: clearBossEquipmentSeal déclare ou implémente un comportement précis utilisé par ce module.
    void clearBossEquipmentSeal();
    std::vector<int> getAvailableBossIds() const;
    // EN: isBossUnlocked declares or implements a focused behavior used by this module.
    // FR: isBossUnlocked déclare ou implémente un comportement précis utilisé par ce module.
    bool isBossUnlocked(int bossId) const;
    bool unlockBoss(int bossId);
    // EN: isBossRecentlyDefeated declares or implements a focused behavior used by this module.
    // FR: isBossRecentlyDefeated déclare ou implémente un comportement précis utilisé par ce module.
    bool isBossRecentlyDefeated(int bossId) const;
    bool isBossDefeated(int bossId) const;
    const std::vector<int>& getDefeatedBossIds() const;
    // EN: unlockNextBossVariation declares or implements a focused behavior used by this module.
    // FR: unlockNextBossVariation déclare ou implémente un comportement précis utilisé par ce module.
    bool unlockNextBossVariation();
    // EN: recordBossVictoryInRegistry declares or implements a focused behavior used by this module.
    // FR: recordBossVictoryInRegistry déclare ou implémente un comportement précis utilisé par ce module.
    bool recordBossVictoryInRegistry(int bossId);
    // EN: setLoadedBossRegistry declares or implements a focused behavior used by this module.
    // FR: setLoadedBossRegistry déclare ou implémente un comportement précis utilisé par ce module.
    void setLoadedBossRegistry(const std::vector<int>& unlockedIds, const std::vector<int>& recentIds, const std::vector<int>& defeatedIds = {}, int recentCooldownExpiresAtDay = -1, int rareDiscoveryCooldownExpiresAtDay = -1);

    // EN: hasZelefCorrosionPresent declares or implements a focused behavior used by this module.
    // FR: hasZelefCorrosionPresent déclare ou implémente un comportement précis utilisé par ce module.
    bool hasZelefCorrosionPresent() const;
    // EN: getZelefMaxHpStolen declares or implements a focused behavior used by this module.
    // FR: getZelefMaxHpStolen déclare ou implémente un comportement précis utilisé par ce module.
    int getZelefMaxHpStolen() const;
    // EN: hasGrinkaBossTheftPresent declares or implements a focused behavior used by this module.
    // FR: hasGrinkaBossTheftPresent déclare ou implémente un comportement précis utilisé par ce module.
    bool hasGrinkaBossTheftPresent() const;
    // EN: getGrinkaStolenGold declares or implements a focused behavior used by this module.
    // FR: getGrinkaStolenGold déclare ou implémente un comportement précis utilisé par ce module.
    int getGrinkaStolenGold() const;
    // EN: hasGrinkaStolenWeapon declares or implements a focused behavior used by this module.
    // FR: hasGrinkaStolenWeapon déclare ou implémente un comportement précis utilisé par ce module.
    bool hasGrinkaStolenWeapon() const;
    // EN: hasGrinkaStolenArmor declares or implements a focused behavior used by this module.
    // FR: hasGrinkaStolenArmor déclare ou implémente un comportement précis utilisé par ce module.
    bool hasGrinkaStolenArmor() const;
    // EN: getGrinkaStolenWeapon declares or implements a focused behavior used by this module.
    // FR: getGrinkaStolenWeapon déclare ou implémente un comportement précis utilisé par ce module.
    Weapon getGrinkaStolenWeapon() const;
    // EN: getGrinkaStolenArmor declares or implements a focused behavior used by this module.
    // FR: getGrinkaStolenArmor déclare ou implémente un comportement précis utilisé par ce module.
    Armor getGrinkaStolenArmor() const;
    // EN: recordZelefCorrosionLoss declares or implements a focused behavior used by this module.
    // FR: recordZelefCorrosionLoss déclare ou implémente un comportement précis utilisé par ce module.
    void recordZelefCorrosionLoss(int maxHpLoss);
    // EN: restoreZelefCorrosionLoss declares or implements a focused behavior used by this module.
    // FR: restoreZelefCorrosionLoss déclare ou implémente un comportement précis utilisé par ce module.
    void restoreZelefCorrosionLoss();
    // EN: recordGrinkaGoldTheft declares or implements a focused behavior used by this module.
    // FR: recordGrinkaGoldTheft déclare ou implémente un comportement précis utilisé par ce module.
    void recordGrinkaGoldTheft(int goldAmount);
    // EN: recordGrinkaStolenWeapon declares or implements a focused behavior used by this module.
    // FR: recordGrinkaStolenWeapon déclare ou implémente un comportement précis utilisé par ce module.
    void recordGrinkaStolenWeapon(const Weapon& weapon);
    // EN: recordGrinkaStolenArmor declares or implements a focused behavior used by this module.
    // FR: recordGrinkaStolenArmor déclare ou implémente un comportement précis utilisé par ce module.
    void recordGrinkaStolenArmor(const Armor& armor);
    // Selective recovery is used when allies defeat Grinka while the player is unconscious:
    // only what they can physically carry is returned; unrecovered property stays registered.
    int recoverGrinkaStolenGold();
    bool recoverGrinkaStolenWeapon();
    bool recoverGrinkaStolenArmor();
    // EN: restoreGrinkaBossTheft declares or implements a focused behavior used by this module.
    // FR: restoreGrinkaBossTheft déclare ou implémente un comportement précis utilisé par ce module.
    void restoreGrinkaBossTheft();
    void setLoadedBossConsequences(
        bool zelefCorrosion,
        int zelefMaxHpLoss,
        bool grinkaTheft,
        int grinkaGoldLoss,
        bool hasStolenWeapon,
        const Weapon& stolenWeapon,
        bool hasStolenArmor,
        const Armor& stolenArmor
    );

    // EN: isClone declares or implements a focused behavior used by this module.
    // FR: isClone déclare ou implémente un comportement précis utilisé par ce module.
    bool isClone() const;
    // EN: setClone declares or implements a focused behavior used by this module.
    // FR: setClone déclare ou implémente un comportement précis utilisé par ce module.
    void setClone(bool clone);

    void setLoadedStatistics(
        int loadedCombatsStarted,
        int loadedWorldDaysElapsed,
        int loadedWorldDayProgressUnits,
        int loadedVictories,
        int loadedDefeats,
        int loadedEscapes,
        int loadedDeaths,
        int loadedEnemiesKilled,
        int loadedBossesKilled,
        int loadedPvpVictories = 0,
        int loadedPvpDefeats = 0
    );

    // EN: recordCombatStarted declares or implements a focused behavior used by this module.
    // FR: recordCombatStarted déclare ou implémente un comportement précis utilisé par ce module.
    void recordCombatStarted();
    // EN: recordVictory declares or implements a focused behavior used by this module.
    // FR: recordVictory déclare ou implémente un comportement précis utilisé par ce module.
    void recordVictory();
    // EN: recordDefeat declares or implements a focused behavior used by this module.
    // FR: recordDefeat déclare ou implémente un comportement précis utilisé par ce module.
    void recordDefeat();
    // EN: recordEscape declares or implements a focused behavior used by this module.
    // FR: recordEscape déclare ou implémente un comportement précis utilisé par ce module.
    void recordEscape();
    // EN: recordDeath declares or implements a focused behavior used by this module.
    // FR: recordDeath déclare ou implémente un comportement précis utilisé par ce module.
    void recordDeath(bool permanentDeath = false);
    // EN: recordEnemyKills declares or implements a focused behavior used by this module.
    // FR: recordEnemyKills déclare ou implémente un comportement précis utilisé par ce module.
    void recordEnemyKills(int amount);
    // EN: recordBossKill declares or implements a focused behavior used by this module.
    // FR: recordBossKill déclare ou implémente un comportement précis utilisé par ce module.
    void recordBossKill();
    // EN: recordPvpVictory declares or implements a focused behavior used by this module.
    // FR: recordPvpVictory déclare ou implémente un comportement précis utilisé par ce module.
    void recordPvpVictory();
    // EN: recordPvpDefeat declares or implements a focused behavior used by this module.
    // FR: recordPvpDefeat déclare ou implémente un comportement précis utilisé par ce module.
    void recordPvpDefeat();
    // EN: recordPvpLethalElimination declares or implements a focused behavior used by this module.
    // FR: recordPvpLethalElimination déclare ou implémente un comportement précis utilisé par ce module.
    void recordPvpLethalElimination(const std::string& characterName, const std::string& accountName);
    // EN: setLoadedPvpLethalEliminations declares or implements a focused behavior used by this module.
    // FR: setLoadedPvpLethalEliminations déclare ou implémente un comportement précis utilisé par ce module.
    void setLoadedPvpLethalEliminations(const std::vector<std::string>& eliminations);
    // EN: displayCareerStatistics declares or implements a focused behavior used by this module.
    // FR: displayCareerStatistics déclare ou implémente un comportement précis utilisé par ce module.
    void displayCareerStatistics(DifficultyMode difficulty) const;

    // EN: isAlteredByCheats declares or implements a focused behavior used by this module.
    // FR: isAlteredByCheats déclare ou implémente un comportement précis utilisé par ce module.
    bool isAlteredByCheats() const;
    std::vector<std::string> describeCheatAndProtocolHistory() const;
    // EN: isGodModeEnabled declares or implements a focused behavior used by this module.
    // FR: isGodModeEnabled déclare ou implémente un comportement précis utilisé par ce module.
    bool isGodModeEnabled() const;
    // EN: hasInfiniteConsumables declares or implements a focused behavior used by this module.
    // FR: hasInfiniteConsumables déclare ou implémente un comportement précis utilisé par ce module.
    bool hasInfiniteConsumables() const;
    // EN: hasIndestructibleEquipment declares or implements a focused behavior used by this module.
    // FR: hasIndestructibleEquipment déclare ou implémente un comportement précis utilisé par ce module.
    bool hasIndestructibleEquipment() const;
    // EN: hasEquipmentProtection declares or implements a focused behavior used by this module.
    // FR: hasEquipmentProtection déclare ou implémente un comportement précis utilisé par ce module.
    bool hasEquipmentProtection() const;
    // EN: hasStorySkip declares or implements a focused behavior used by this module.
    // FR: hasStorySkip déclare ou implémente un comportement précis utilisé par ce module.
    bool hasStorySkip() const;
    // EN: hasSpecialChallengeAccess declares or implements a focused behavior used by this module.
    // FR: hasSpecialChallengeAccess déclare ou implémente un comportement précis utilisé par ce module.
    bool hasSpecialChallengeAccess() const;
    // EN: getRefundUsesRemaining declares or implements a focused behavior used by this module.
    // FR: getRefundUsesRemaining déclare ou implémente un comportement précis utilisé par ce module.
    int getRefundUsesRemaining() const;

    // EN: isGodModeKnown declares or implements a focused behavior used by this module.
    // FR: isGodModeKnown déclare ou implémente un comportement précis utilisé par ce module.
    bool isGodModeKnown() const;
    // EN: isInfiniteConsumablesKnown declares or implements a focused behavior used by this module.
    // FR: isInfiniteConsumablesKnown déclare ou implémente un comportement précis utilisé par ce module.
    bool isInfiniteConsumablesKnown() const;
    // EN: isIndestructibleEquipmentKnown declares or implements a focused behavior used by this module.
    // FR: isIndestructibleEquipmentKnown déclare ou implémente un comportement précis utilisé par ce module.
    bool isIndestructibleEquipmentKnown() const;
    // EN: isEquipmentProtectionKnown declares or implements a focused behavior used by this module.
    // FR: isEquipmentProtectionKnown déclare ou implémente un comportement précis utilisé par ce module.
    bool isEquipmentProtectionKnown() const;
    // EN: isStorySkipKnown declares or implements a focused behavior used by this module.
    // FR: isStorySkipKnown déclare ou implémente un comportement précis utilisé par ce module.
    bool isStorySkipKnown() const;
    // EN: isSpecialChallengeAccessKnown declares or implements a focused behavior used by this module.
    // FR: isSpecialChallengeAccessKnown déclare ou implémente un comportement précis utilisé par ce module.
    bool isSpecialChallengeAccessKnown() const;
    // EN: isCreatorMessageKnown declares or implements a focused behavior used by this module.
    // FR: isCreatorMessageKnown déclare ou implémente un comportement précis utilisé par ce module.
    bool isCreatorMessageKnown() const;

    // EN: getGoldCheatUseCount declares or implements a focused behavior used by this module.
    // FR: getGoldCheatUseCount déclare ou implémente un comportement précis utilisé par ce module.
    int getGoldCheatUseCount() const;
    // EN: getLevelCheatUseCount declares or implements a focused behavior used by this module.
    // FR: getLevelCheatUseCount déclare ou implémente un comportement précis utilisé par ce module.
    int getLevelCheatUseCount() const;
    // EN: getMaxLevelCheatUseCount declares or implements a focused behavior used by this module.
    // FR: getMaxLevelCheatUseCount déclare ou implémente un comportement précis utilisé par ce module.
    int getMaxLevelCheatUseCount() const;
    // EN: getRefundCheatUseCount declares or implements a focused behavior used by this module.
    // FR: getRefundCheatUseCount déclare ou implémente un comportement précis utilisé par ce module.
    int getRefundCheatUseCount() const;
    // EN: getResetCheatUseCount declares or implements a focused behavior used by this module.
    // FR: getResetCheatUseCount déclare ou implémente un comportement précis utilisé par ce module.
    int getResetCheatUseCount() const;
    // EN: getSwitchClassCheatUseCount declares or implements a focused behavior used by this module.
    // FR: getSwitchClassCheatUseCount déclare ou implémente un comportement précis utilisé par ce module.
    int getSwitchClassCheatUseCount() const;
    // EN: getLethalCheatAttemptCount declares or implements a focused behavior used by this module.
    // FR: getLethalCheatAttemptCount déclare ou implémente un comportement précis utilisé par ce module.
    int getLethalCheatAttemptCount() const;
    // EN: getWorldGazeCombatsRemaining declares or implements a focused behavior used by this module.
    // FR: getWorldGazeCombatsRemaining déclare ou implémente un comportement précis utilisé par ce module.
    int getWorldGazeCombatsRemaining() const;
    // EN: getWorldGazeMaxHpPenalty declares or implements a focused behavior used by this module.
    // FR: getWorldGazeMaxHpPenalty déclare ou implémente un comportement précis utilisé par ce module.
    int getWorldGazeMaxHpPenalty() const;
    // EN: hasWorldGazePenalty declares or implements a focused behavior used by this module.
    // FR: hasWorldGazePenalty déclare ou implémente un comportement précis utilisé par ce module.
    bool hasWorldGazePenalty() const;

    // EN: setLethalCheatPenaltyState declares or implements a focused behavior used by this module.
    // FR: setLethalCheatPenaltyState déclare ou implémente un comportement précis utilisé par ce module.
    void setLethalCheatPenaltyState(int attempts, int remainingCombats, int maxHpPenalty);
    // EN: applyLethalCheatAttemptPenalty declares or implements a focused behavior used by this module.
    // FR: applyLethalCheatAttemptPenalty déclare ou implémente un comportement précis utilisé par ce module.
    void applyLethalCheatAttemptPenalty();

    void setCheatState(
        bool altered,
        bool godMode,
        bool infiniteConsumables,
        bool indestructibleEquipment,
        bool equipmentProtection,
        bool storySkip,
        bool specialChallengeAccess,
        int refundUses
    );
    void setCheatKnowledgeState(
        bool godModeWasKnown,
        bool infiniteConsumablesWasKnown,
        bool indestructibleEquipmentWasKnown,
        bool equipmentProtectionWasKnown,
        bool storySkipWasKnown,
        bool specialChallengeAccessWasKnown,
        bool creatorMessageWasKnown
    );

    // EN: markAsAlteredByCheats declares or implements a focused behavior used by this module.
    // FR: markAsAlteredByCheats déclare ou implémente un comportement précis utilisé par ce module.
    void markAsAlteredByCheats();

    // EN: toggleGodMode declares or implements a focused behavior used by this module.
    // FR: toggleGodMode déclare ou implémente un comportement précis utilisé par ce module.
    bool toggleGodMode();
    // EN: toggleInfiniteConsumables declares or implements a focused behavior used by this module.
    // FR: toggleInfiniteConsumables déclare ou implémente un comportement précis utilisé par ce module.
    bool toggleInfiniteConsumables();
    // EN: toggleIndestructibleEquipment declares or implements a focused behavior used by this module.
    // FR: toggleIndestructibleEquipment déclare ou implémente un comportement précis utilisé par ce module.
    bool toggleIndestructibleEquipment();
    // EN: toggleEquipmentProtection declares or implements a focused behavior used by this module.
    // FR: toggleEquipmentProtection déclare ou implémente un comportement précis utilisé par ce module.
    bool toggleEquipmentProtection();
    // EN: toggleStorySkip declares or implements a focused behavior used by this module.
    // FR: toggleStorySkip déclare ou implémente un comportement précis utilisé par ce module.
    bool toggleStorySkip();
    // EN: unlockSpecialChallengeAccess declares or implements a focused behavior used by this module.
    // FR: unlockSpecialChallengeAccess déclare ou implémente un comportement précis utilisé par ce module.
    void unlockSpecialChallengeAccess();
    // EN: unlockBossRegistryExceptFinal declares or implements a focused behavior used by this module.
    // FR: unlockBossRegistryExceptFinal déclare ou implémente un comportement précis utilisé par ce module.
    void unlockBossRegistryExceptFinal(int maximumBossId, int finalBossId);

    // EN: enableGodMode declares or implements a focused behavior used by this module.
    // FR: enableGodMode déclare ou implémente un comportement précis utilisé par ce module.
    void enableGodMode();
    // EN: enableInfiniteConsumables declares or implements a focused behavior used by this module.
    // FR: enableInfiniteConsumables déclare ou implémente un comportement précis utilisé par ce module.
    void enableInfiniteConsumables();
    // EN: enableIndestructibleEquipment declares or implements a focused behavior used by this module.
    // FR: enableIndestructibleEquipment déclare ou implémente un comportement précis utilisé par ce module.
    void enableIndestructibleEquipment();
    // EN: enableEquipmentProtection declares or implements a focused behavior used by this module.
    // FR: enableEquipmentProtection déclare ou implémente un comportement précis utilisé par ce module.
    void enableEquipmentProtection();
    // EN: enableStorySkip declares or implements a focused behavior used by this module.
    // FR: enableStorySkip déclare ou implémente un comportement précis utilisé par ce module.
    void enableStorySkip();
    bool hasActiveCheatPower() const;
    int clearActiveCheatPowersForFireFlight();
    bool disableGodModeForFireFlight();

    // EN: markCreatorMessageSeen declares or implements a focused behavior used by this module.
    // FR: markCreatorMessageSeen déclare ou implémente un comportement précis utilisé par ce module.
    void markCreatorMessageSeen();
    // EN: recordGoldCheatUse declares or implements a focused behavior used by this module.
    // FR: recordGoldCheatUse déclare ou implémente un comportement précis utilisé par ce module.
    void recordGoldCheatUse();
    // EN: recordLevelCheatUse declares or implements a focused behavior used by this module.
    // FR: recordLevelCheatUse déclare ou implémente un comportement précis utilisé par ce module.
    void recordLevelCheatUse();
    // EN: recordMaxLevelCheatUse declares or implements a focused behavior used by this module.
    // FR: recordMaxLevelCheatUse déclare ou implémente un comportement précis utilisé par ce module.
    void recordMaxLevelCheatUse();
    // EN: recordRefundCheatUse declares or implements a focused behavior used by this module.
    // FR: recordRefundCheatUse déclare ou implémente un comportement précis utilisé par ce module.
    void recordRefundCheatUse();
    // EN: recordResetCheatUse declares or implements a focused behavior used by this module.
    // FR: recordResetCheatUse déclare ou implémente un comportement précis utilisé par ce module.
    void recordResetCheatUse();
    // EN: recordSwitchClassCheatUse declares or implements a focused behavior used by this module.
    // FR: recordSwitchClassCheatUse déclare ou implémente un comportement précis utilisé par ce module.
    void recordSwitchClassCheatUse();
    // EN: consumeRefundUse declares or implements a focused behavior used by this module.
    // FR: consumeRefundUse déclare ou implémente un comportement précis utilisé par ce module.
    bool consumeRefundUse();
    // EN: forceLevelToMaximum declares or implements a focused behavior used by this module.
    // FR: forceLevelToMaximum déclare ou implémente un comportement précis utilisé par ce module.
    void forceLevelToMaximum();
    // EN: gainOneLevelByCheat declares or implements a focused behavior used by this module.
    // FR: gainOneLevelByCheat déclare ou implémente un comportement précis utilisé par ce module.
    void gainOneLevelByCheat();

    // EN: takeDamage declares or implements a focused behavior used by this module.
    // FR: takeDamage déclare ou implémente un comportement précis utilisé par ce module.
    void takeDamage(int damage) override;
    void beginChallengeCombatTracking();
    void recordChallengeCombatAction(const std::string& actionKind);
    void recordChallengeSummonAction(int damageDone);
    void applyChallengeCombatGroupSummary(
        int partySize,
        int alivePartyCount,
        int groupConsumablesUsed,
        int groupSkillsUsed,
        int groupNonBasicAttacksUsed,
        int groupBasicAttacksUsed,
        int groupDamageTaken,
        int groupSummonActions
    );
    int getChallengeCombatConsumablesUsed() const;
    int getChallengeCombatSkillsUsed() const;
    int getChallengeCombatNonBasicAttacksUsed() const;
    int getChallengeCombatBasicAttacksUsed() const;
    int getChallengeCombatDamageTaken() const;
    int getChallengeCombatSummonActions() const;
    void finishChallengeCombatTracking(bool victory, bool bossFight, bool eliteFight, int defeatedEnemyCount = 1);
    bool isChallengeCombatTrackingActive() const;

    // EN: getInventory declares or implements a focused behavior used by this module.
    // FR: getInventory déclare ou implémente un comportement précis utilisé par ce module.
    Inventory& getInventory();
    const Inventory& getInventory() const;

    Inventory& getCityVault();
    const Inventory& getCityVault() const;

    const std::vector<PlayerCityVault>& getCityVaultRecords() const;
    const Inventory& getCityVaultForCity(const std::string& cityId) const;
    bool hasCityVaultInCity(const std::string& cityId) const;
    int getCityVaultLevelForCity(const std::string& cityId) const;
    int getCityVaultCapacityForCity(const std::string& cityId) const;
    int getCityVaultUsedSlotsForCity(const std::string& cityId) const;
    bool hasCityVaultPlaceOptimizationForCity(const std::string& cityId) const;
    bool hasCityVaultPreparedStorageForCity(const std::string& cityId) const;
    int getOwnedCityVaultCount() const;
    int getCityVaultSecurityDaysRemainingForCity(const std::string& cityId) const;
    bool hasCityVaultRaidPendingForCity(const std::string& cityId) const;
    int getCityVaultRaidDeadlineDayForCity(const std::string& cityId) const;
    int getCityVaultSecuritySubscriptionCost() const;
    bool buyCityVaultSecuritySubscription();
    bool canReuseRecentCityVaultRecallMessenger(const std::string& sourceCityId, const std::string& destinationCityId) const;
    int getCityVaultRecallMessengerSurchargeCopper(const std::string& sourceCityId, const std::string& destinationCityId, int distanceKm) const;
    void markCityVaultRecallMessengerSent(const std::string& sourceCityId, const std::string& destinationCityId);
    int getCityVaultLastRecallMessengerStamp() const;
    const std::string& getCityVaultLastRecallMessengerSourceCityId() const;
    const std::string& getCityVaultLastRecallMessengerDestinationCityId() const;
    void setLoadedCityVaultRecallMessengerState(int absoluteStamp, const std::string& sourceCityId, const std::string& destinationCityId);
    bool resolveCurrentCityVaultRaid(bool defendedSuccessfully);
    bool triggerCityVaultRaidAlertForCity(const std::string& cityId, int deadlineDays = 7);
    int getCurrentCityVaultPurchaseDiscountTier() const;
    std::string getCurrentCityVaultPurchaseDiscountLabel() const;
    bool hasCityVault() const;
    int getCityVaultLevel() const;
    int getCityVaultCapacity() const;
    int getCityVaultUsedSlots() const;
    bool hasCityVaultPlaceOptimization() const;
    bool hasCityVaultPreparedStorage() const;
    int getCityVaultStorageReductionPercent() const;
    int getCityVaultPlaceOptimizationCost() const;
    int getCityVaultPreparedStorageCost() const;
    bool canBuyCityVaultPlaceOptimization() const;
    bool canBuyCityVaultPreparedStorage() const;
    bool buyCityVaultPlaceOptimization();
    bool buyCityVaultPreparedStorage();
    int getCityVaultPurchaseCost() const;
    int getCityVaultUpgradeCost() const;
    bool canUpgradeCityVault() const;
    bool purchaseCityVault();
    bool upgradeCityVault();
    bool depositWeaponInCityVault(int index);
    bool depositArmorInCityVault(int index);
    bool depositConsumableInCityVault(int index);
    bool depositMaterialInCityVault(int index, int quantity = 0);
    bool depositAllCoinsInCityVault();
    bool withdrawAllCoinsFromCityVault();
    bool withdrawWeaponFromCityVault(int index);
    bool withdrawArmorFromCityVault(int index);
    bool withdrawConsumableFromCityVault(int index);
    bool withdrawMaterialFromCityVault(int index, int quantity = 0);
    bool transferMaterialBetweenCityVaults(const std::string& destinationCityId, int materialIndex, int quantity, int costCopper);
    bool transferMaterialBetweenOwnedCityVaults(const std::string& sourceCityId, const std::string& destinationCityId, int materialIndex, int quantity, int costCopper);
    bool transferWeaponBetweenOwnedCityVaults(const std::string& sourceCityId, const std::string& destinationCityId, int weaponIndex, int costCopper);
    bool transferArmorBetweenOwnedCityVaults(const std::string& sourceCityId, const std::string& destinationCityId, int armorIndex, int costCopper);
    bool transferConsumableBetweenOwnedCityVaults(const std::string& sourceCityId, const std::string& destinationCityId, int consumableIndex, int costCopper);
    bool transferAllCoinsBetweenOwnedCityVaults(const std::string& sourceCityId, const std::string& destinationCityId, int costCopper);

    int getBackpackTier() const;
    int getBackpackBaseCapacity() const;
    int getNextBackpackUpgradeCost() const;
    bool canUpgradeBackpack() const;
    bool upgradeBackpack();
    void setLoadedBackpackTier(int tier);
    void refreshCarryAndStorageTitles();
    void evaluateStorageSessionTitles(int carriedLoadBefore, int capacityBefore);
    void evaluateExplorationReturnTitles(int expeditionPeakCarryPercent, int expeditionPeakHeavyEquipment);

    const std::string& getCurrentCityId() const;
    void setCurrentCityId(const std::string& cityId);
    const std::vector<std::string>& getRegisteredGuildCityIds() const;
    bool isRegisteredAtCityGuild(const std::string& cityId) const;
    bool isRegisteredAtCurrentCityGuild() const;
    bool registerAtCurrentCityGuild();
    void processCityVaultSecurityEndOfDay(std::vector<std::string>& dayLines);
    const std::vector<PlayerVaultTheftCase>& getVaultTheftCases() const;
    bool hasOpenVaultTheftCaseForCity(const std::string& cityId) const;
    const PlayerVaultTheftCase* getOpenVaultTheftCaseForCity(const std::string& cityId) const;
    std::string investigateVaultTheftCase(const std::string& cityId);
    VaultTheftExplorationObservationResult observeVaultTheftCaseDuringExploration(
        const std::string& cityId,
        const std::string& biomeName,
        VaultTheftExplorationObservation observation
    );
    bool recoverVaultTheftCaseProperty(const std::string& caseId);
    VaultTheftContactInteractionResult interactWithVaultTheftHolder(
        const std::string& cityId,
        VaultTheftContactAction action,
        Random& random
    );
    void setLoadedVaultTheftCases(const std::vector<PlayerVaultTheftCase>& cases);

    void setLoadedCityState(
        bool vaultPurchased,
        int vaultLevel,
        const std::string& loadedCurrentCityId,
        const Inventory& loadedVault,
        const std::vector<std::string>& loadedRegisteredGuildCityIds,
        const std::vector<PlayerCityVault>& loadedCityVaults = std::vector<PlayerCityVault>(),
        bool loadedVaultPlaceOptimized = false,
        bool loadedVaultPreparedStorage = false
    );

    // EN: getQuestLog declares or implements a focused behavior used by this module.
    // FR: getQuestLog déclare ou implémente un comportement précis utilisé par ce module.
    QuestLog& getQuestLog();
    const QuestLog& getQuestLog() const;

    // EN: getEquippedWeaponIndex declares or implements a focused behavior used by this module.
    // FR: getEquippedWeaponIndex déclare ou implémente un comportement précis utilisé par ce module.
    int getEquippedWeaponIndex() const;
    // EN: hasEquippedWeapon declares or implements a focused behavior used by this module.
    // FR: hasEquippedWeapon déclare ou implémente un comportement précis utilisé par ce module.
    bool hasEquippedWeapon() const;
    // EN: getEquippedWeapon declares or implements a focused behavior used by this module.
    // FR: getEquippedWeapon déclare ou implémente un comportement précis utilisé par ce module.
    Weapon getEquippedWeapon() const;

    void setNextAmmunitionChoice(const std::string& ammunitionId);
    std::string getNextAmmunitionChoice() const;
    void clearNextAmmunitionChoice();
    void setLastConsumedAmmunition(const std::string& ammunitionId);
    std::string getLastConsumedAmmunition() const;
    void clearLastConsumedAmmunition();
    void setAmmunitionSelectionPolicy(const std::string& policy);
    std::string getAmmunitionSelectionPolicy() const;
    void setMagicMaterialSelectionPolicy(const std::string& policy);
    std::string getMagicMaterialSelectionPolicy() const;
    void setLootPickupPolicy(const std::string& policy);
    std::string getLootPickupPolicy() const;
    bool isLootCategoryIgnored(const std::string& categoryId) const;
    void setLootCategoryIgnored(const std::string& categoryId, bool ignored);
    const std::vector<std::string>& getIgnoredLootCategoryIds() const;
    bool isLootMaterialIgnored(const std::string& materialId) const;
    void setLootMaterialIgnored(const std::string& materialId, bool ignored);
    const std::vector<std::string>& getIgnoredLootMaterialIds() const;
    void setLoadedLootPreferences(const std::string& policy, const std::vector<std::string>& categoryIds, const std::vector<std::string>& materialIds);
    // EN: equipWeapon declares or implements a focused behavior used by this module.
    // FR: equipWeapon déclare ou implémente un comportement précis utilisé par ce module.
    bool equipWeapon(int index);
    // EN: unequipWeapon declares or implements a focused behavior used by this module.
    // FR: unequipWeapon déclare ou implémente un comportement précis utilisé par ce module.
    void unequipWeapon();

    // EN: getEquippedArmorIndex declares or implements a focused behavior used by this module.
    // FR: getEquippedArmorIndex déclare ou implémente un comportement précis utilisé par ce module.
    int getEquippedArmorIndex() const;
    // EN: hasEquippedArmor declares or implements a focused behavior used by this module.
    // FR: hasEquippedArmor déclare ou implémente un comportement précis utilisé par ce module.
    bool hasEquippedArmor() const;
    // EN: getEquippedArmor declares or implements a focused behavior used by this module.
    // FR: getEquippedArmor déclare ou implémente un comportement précis utilisé par ce module.
    Armor getEquippedArmor() const;
    // EN: equipArmor declares or implements a focused behavior used by this module.
    // FR: equipArmor déclare ou implémente un comportement précis utilisé par ce module.
    bool equipArmor(int index);
    // EN: unequipArmor declares or implements a focused behavior used by this module.
    // FR: unequipArmor déclare ou implémente un comportement précis utilisé par ce module.
    void unequipArmor();

    // EN: initializeStarterInventory declares or implements a focused behavior used by this module.
    // FR: initializeStarterInventory déclare ou implémente un comportement précis utilisé par ce module.
    void initializeStarterInventory();
    void initializeStarterInventory(DifficultyMode difficulty);

    // EN: destroyEquippedWeapon declares or implements a focused behavior used by this module.
    // FR: destroyEquippedWeapon déclare ou implémente un comportement précis utilisé par ce module.
    bool destroyEquippedWeapon();
    // EN: destroyEquippedArmor declares or implements a focused behavior used by this module.
    // FR: destroyEquippedArmor déclare ou implémente un comportement précis utilisé par ce module.
    bool destroyEquippedArmor();

    // EN: gainExperience declares or implements a focused behavior used by this module.
    // FR: gainExperience déclare ou implémente un comportement précis utilisé par ce module.
    void gainExperience(int amount);
    // EN: loseExperience declares or implements a focused behavior used by this module.
    // FR: loseExperience déclare ou implémente un comportement précis utilisé par ce module.
    void loseExperience(int amount);
    // EN: levelUp declares or implements a focused behavior used by this module.
    // FR: levelUp déclare ou implémente un comportement précis utilisé par ce module.
    void levelUp();

    int attack(Random& random, bool& dodged, bool& critical, int damageBonus = 0) override;

    // EN: displayStats declares or implements a focused behavior used by this module.
    // FR: displayStats déclare ou implémente un comportement précis utilisé par ce module.
    void displayStats() const override;
    // EN: displayInventory declares or implements a focused behavior used by this module.
    // FR: displayInventory déclare ou implémente un comportement précis utilisé par ce module.
    void displayInventory() const;
    // EN: displaySimpleEquipment declares or implements a focused behavior used by this module.
    // FR: displaySimpleEquipment déclare ou implémente un comportement précis utilisé par ce module.
    void displaySimpleEquipment() const;
    // EN: displayDetailedEquipment declares or implements a focused behavior used by this module.
    // FR: displayDetailedEquipment déclare ou implémente un comportement précis utilisé par ce module.
    void displayDetailedEquipment() const;
};

#endif
