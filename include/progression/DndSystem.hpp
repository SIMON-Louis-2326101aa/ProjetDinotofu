// EN: DndSystem.hpp implements Dinotofu's D&D-inspired attribute rules (caps, leveling cadence, 4d6 custom roll, advantage/disadvantage, enemy AC/reach rules, and level 50/100 bonus classes).
// FR: DndSystem.hpp implémente les règles d'attributs D&D de Dinotofu (plafonds, cadence par niveau, jet 4d6 spécial, avantage/désavantage, CA ennemis/écart >5 et classes bonus niv. 50/100).
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#ifndef INCLUDE_PROGRESSION_DNDSYSTEM_HPP
#define INCLUDE_PROGRESSION_DNDSYSTEM_HPP

#include "character/CharacterRace.hpp"
#include "progression/DndAttributes.hpp"

#include <string>
#include <vector>

class Boss;
class Entity;
class Monster;
class Player;
class Random;
class Weapon;

enum class RollAdvantageMode
{
    Normal,
    Advantage,
    Disadvantage
};

struct D20RollResult
{
    int roll1 = 10;
    int roll2 = 10;
    int chosenRoll = 10;
    RollAdvantageMode mode = RollAdvantageMode::Normal;
    bool natural20 = false;
    bool natural1 = false;
};

struct EnemyDefenseProfile
{
    int level = 1;
    int baseArmorClass = 10;
    int effectiveArmorClass = 10;
    int strMod = 0;
    int dexMod = 0;
    int wisMod = 0;
    std::vector<std::string> statusNotes;
};

enum class AttackCheckOutcome
{
    Hit,
    CriticalHit,
    Miss,
    QuasiImpossibleMiss,
    OutOfReach
};

struct PlayerAttackCheckResult
{
    AttackCheckOutcome outcome = AttackCheckOutcome::Hit;
    D20RollResult d20;
    int attackBonus = 0;
    int totalRoll = 0;
    int targetArmorClass = 10;
    int gapAboveMaxRoll = 0;
    bool advantageSavedHit = false;
    bool disadvantageCausedMiss = false;
    std::vector<std::string> rpLines;
};

enum class RangedWeaponStyle
{
    None,
    BowTension,
    CrossbowMechanical,
    ThrownHybrid
};

enum class BowDrawStance
{
    PowerDraw,
    PreciseAim,
    AskEachShot
};

struct RangedWeaponCombatProfile
{
    RangedWeaponStyle style = RangedWeaponStyle::None;
    int accuracyAdjustment = 0;
    int bonusDamage = 0;
    std::string rpSummary;
};

struct AttributeModifiers
{
    int str = 0;
    int dex = 0;
    int con = 0;
    int intel = 0;
    int wis = 0;
    int cha = 0;
    std::string summary;
};

class DndSystem
{
public:
    static constexpr int SPAWN_STAT_CAP = 15;
    static constexpr int MIN_STAT_FLOOR = 3;
    static constexpr int BASE_STAT_CAP = 19;
    static constexpr int CAP_STEP_LEVELS = 15;
    static constexpr int CAP_STEP_BONUS = 5;
    static constexpr int SWAP_INTERVAL_LEVELS = 20;
    static constexpr int MAX_CRIT_REACH_GAP = 5;

    // Leveling & stat cap rules
    static int maxStatForLevel(int level);
    static int pointsGrantedOnLevelUp(int newLevel);
    static int totalExpectedPointsForLevel(int level);
    static int attributeModifier(int statValue);

    // Custom 4d6 roll, race & class bonuses/penalties, spawn cap 15, and auto-assignment by class
    static int rollInitialAttribute(Random& random);
    static std::vector<int> rollInitialStatPool(Random& random);
    static AttributeModifiers raceAttributeModifiers(CharacterRace race);
    static AttributeModifiers classAttributeModifiers(const std::string& className);
    static std::vector<int> classStatPriorityOrder(const std::string& className);
    static DndAttributes buildSpawnAttributesFromAssignedPool(
        const std::vector<int>& assignedBaseStats6,
        CharacterRace race,
        const std::string& className
    );
    static DndAttributes autoAssignInitialAttributes(
        const std::vector<int>& pool,
        CharacterRace race,
        const std::string& className
    );
    static DndAttributes rollInitialAttributes(Random& random);
    static bool needsInitialAttributeRoll(const Player& player);
    static bool finalizeInitialAttributes(
        Player& player,
        const DndAttributes& finalSpawnAttributes,
        std::vector<std::string>& outLines
    );
    static void saveInitialStatPool(Player& player, const std::vector<int>& pool);
    static std::vector<int> savedInitialStatPool(const Player& player);
    static bool canReallocateInitialAttributes(const Player& player);
    static bool reallocateInitialAttributes(
        Player& player,
        const DndAttributes& newSpawnAttributes,
        std::vector<std::string>& outLines
    );
    static bool ensureInitialRollAndRetroactivePoints(Player& player, Random& random, std::vector<std::string>& outLines);

    // Attribute spending & level-20 swaps
    static bool canIncreaseAttribute(const Player& player, int choice, std::string& reason);
    static int availableRespecSwaps(const Player& player);
    static bool swapAttributePoint(Player& player, int fromChoice, int toChoice, std::string& reason);

    // Advantage / Disadvantage d20 rolls
    static RollAdvantageMode combineAdvantage(bool hasAdvantage, bool hasDisadvantage);
    static D20RollResult rollD20(Random& random, RollAdvantageMode mode = RollAdvantageMode::Normal);
    static std::string advantageModeLabel(RollAdvantageMode mode);

    // Scoped combat tactical contexts (allies count for psychology/flanking & active arcane spell casts)
    class CombatPartyContextGuard
    {
    public:
        explicit CombatPartyContextGuard(int aliveAlliesCount);
        ~CombatPartyContextGuard();
        CombatPartyContextGuard(const CombatPartyContextGuard&) = delete;
        CombatPartyContextGuard& operator=(const CombatPartyContextGuard&) = delete;

    private:
        int previousCount_ = 0;
    };

    class ArcaneAttackContextGuard
    {
    public:
        explicit ArcaneAttackContextGuard(bool active = true);
        ~ArcaneAttackContextGuard();
        ArcaneAttackContextGuard(const ArcaneAttackContextGuard&) = delete;
        ArcaneAttackContextGuard& operator=(const ArcaneAttackContextGuard&) = delete;

    private:
        bool previousActive_ = false;
    };

    class BowDrawStanceOverrideGuard
    {
    public:
        explicit BowDrawStanceOverrideGuard(BowDrawStance stance);
        ~BowDrawStanceOverrideGuard();
        BowDrawStanceOverrideGuard(const BowDrawStanceOverrideGuard&) = delete;
        BowDrawStanceOverrideGuard& operator=(const BowDrawStanceOverrideGuard&) = delete;

    private:
        bool previousHasOverride_ = false;
        BowDrawStance previousStance_ = BowDrawStance::PowerDraw;
    };

    static int activeCombatAlliesCount();
    static bool isArcaneAttackActive();
    static bool isRangedWeapon(const Weapon& weapon);
    static RangedWeaponStyle rangedWeaponStyle(const Weapon& weapon);
    static BowDrawStance bowDrawStanceFor(const Player& player);
    static BowDrawStance effectiveBowDrawStanceFor(const Player& player);
    static void setBowDrawStance(Player& player, BowDrawStance stance);
    static std::string bowDrawStanceLabel(BowDrawStance stance);
    static RangedWeaponCombatProfile evaluateRangedWeaponProfile(const Player& player, const Weapon& weapon);
    static int nightVisibilityAccuracyModifier(const Player& player, bool meleeAttack);
    static int nightVisibilityEscapeBonusPercent(const Player& player);

    // Enemy defense/stats & player attack check (including DEX melee accuracy and gap > 5 RP rules)
    static EnemyDefenseProfile evaluateEnemyDefense(
        const Entity& defender,
        bool attackerUsesMelee,
        int extraAcModifier = 0
    );
    static int playerAttackBonus(const Player& player, bool meleeAttack);
    static PlayerAttackCheckResult resolvePlayerAttackCheck(
        const Player& attacker,
        const Entity& defender,
        Random& random,
        bool meleeAttack,
        bool extraAdvantage = false,
        bool extraDisadvantage = false,
        int extraTargetAcModifier = 0
    );
    static int enemyAttackBonus(const Entity& attacker);
    static PlayerAttackCheckResult resolveEnemyAttackCheck(
        const Entity& attacker,
        const Player& defender,
        Random& random,
        bool extraDisadvantage = false
    );

    // Bounded gameplay hooks for the 6 attributes & D&D 2014 Armor Class / temp CON / STR-CON armor requirements
    static int armorTemporaryConstitutionBonus(const Player& player);
    static int effectiveConstitution(const Player& player);
    static int armorDexterityPenalty(const Player& player);
    static int effectiveDexterity(const Player& player);
    static std::string armorRequirementWarningLine(const Player& player);
    static int heavyWeaponAccuracyPenalty(const Player& player);
    static std::string weaponRequirementWarningLine(const Player& player);
    static int playerArmorClass(const Player& player);
    static std::vector<std::string> buildBossReadinessWarningLines(const Player& player, const Boss& boss);

    static int meleeStrengthBonusDamage(const Player& player);
    static int arcaneSpellBonusDamage(const Player& player);
    static int arcaneAttackBonus(const Player& player);
    static int carryCapacityStrengthBonus(const Player& player);
    static int escapeDexterityModifierPercent(const Player& player);
    static int physicalReductionConstitutionPercent(const Player& player);
    static int magicalReductionWisdomPercent(const Player& player);
    static int healingWisdomBonusPercent(const Player& player);
    static int charismaPressureBonus(const Player& player);
    static int charismaShopBuyModifierPercent(const Player& player);
    static int charismaShopSellModifierPercent(const Player& player);
    static int wisdomExplorationVigilanceBonusPercent(const Player& player);

    // Level 50 (player-chosen) & Level 100 (game-chosen from stats/deeds) bonus classes
    static bool hasLevel50BonusClass(const Player& player);
    static bool hasLevel100BonusClass(const Player& player);
    static std::string level50BonusClassName(const Player& player);
    static std::string level100BonusClassName(const Player& player);
    static bool chooseLevel50BonusClass(Player& player, const std::string& className, std::vector<std::string>& outLines);
    static std::string computeGameChosenLevel100Class(const Player& player);
    static bool maybeGrantLevel100BonusClass(Player& player, std::vector<std::string>& outLines);
    static std::vector<std::string> buildAttributeSummaryLines(const Player& player);
};

#endif
