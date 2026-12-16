// EN: ActionMasterySystem.hpp implements 18 organic, practice-grown action passives (and innate race/class spawn affinities) with Rank 5 signature perks.
// FR: ActionMasterySystem.hpp implémente 18 maîtrises d'actions organiques (et affinités innées au spawn par race/classe) avec bonus signatures au rang 5.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#ifndef INCLUDE_PROGRESSION_ACTIONMASTERYSYSTEM_HPP
#define INCLUDE_PROGRESSION_ACTIONMASTERYSYSTEM_HPP

#include <string>
#include <vector>

class Player;

enum class ActionMasteryKind
{
    // Original 7 core organic masteries
    DetailObservation,
    AcrobaticEvasion,
    InstinctiveAim,
    CounterBargaining,
    ArcaneFocus,
    BattlefieldGrit,
    ReflexParry,

    // 11 expanded organic masteries (total: 18 distinct passive masteries!)
    HeavyWeaponMomentum,
    QuickFootwork,
    FieldFirstAid,
    WildernessForaging,
    NightInstinct,
    TacticalFlanking,
    SpellwardInstinct,
    TrapSense,
    ArtisanEye,
    CrowdDiplomacy,
    MonsterAnatomyReading
};

struct ActionMasteryProgress
{
    ActionMasteryKind kind = ActionMasteryKind::DetailObservation;
    std::string id;
    std::string displayName;
    std::string description;
    int practiceCount = 0;
    int rank = 0;
    int nextRankPracticeRequired = 4;
    std::string currentEffectSummary;
    std::string rank5SignaturePerk;
};

class ActionMasterySystem
{
public:
    static constexpr int MaxRank = 5;
    static constexpr int TotalMasteryCount = 18;

    static const std::vector<ActionMasteryKind>& allKinds();
    static std::string idFor(ActionMasteryKind kind);
    static std::string displayNameFor(ActionMasteryKind kind);
    static std::string descriptionFor(ActionMasteryKind kind);
    static std::string rank5SignaturePerkFor(ActionMasteryKind kind);
    static int practiceRequiredForRank(int rank);
    static int rankForPracticeCount(int practiceCount);

    static int practiceCount(const Player& player, ActionMasteryKind kind);
    static int innateStarterRankFor(const Player& player, ActionMasteryKind kind);
    static int rankFor(const Player& player, ActionMasteryKind kind);
    static bool hasRank5Signature(const Player& player, ActionMasteryKind kind);
    static ActionMasteryProgress progressFor(const Player& player, ActionMasteryKind kind);
    static std::vector<ActionMasteryProgress> allProgress(const Player& player);

    // Records real practice of an action; returns non-empty RP message when a new mastery rank is unlocked.
    static std::string recordPractice(Player& player, ActionMasteryKind kind, int amount = 1);

    // Bounded gameplay bonuses: subtle at rank 1-2, genuinely decisive at rank 4-5 even if the base stat is very low.
    static int detailObservationVigilanceBonusPercent(const Player& player);
    static int acrobaticEvasionArmorClassBonus(const Player& player);
    static int acrobaticEvasionEscapeBonusPercent(const Player& player);
    static int instinctiveAimAccuracyBonus(const Player& player);
    static int instinctiveAimWeakpointDamageBonus(const Player& player);
    static int counterBargainingBuyDiscountPercent(const Player& player);
    static int counterBargainingSellBonusPercent(const Player& player);
    static int arcaneFocusAttackBonus(const Player& player);
    static int arcaneFocusDamageBonus(const Player& player);
    static int battlefieldGritPhysicalReductionPercent(const Player& player);
    static int reflexParryDefenseArmorClassBonus(const Player& player);
    static int reflexParryCounterDamageBonus(const Player& player);

    // New 11 mastery gameplay bonuses
    static int heavyWeaponMomentumDamageBonus(const Player& player);
    static int quickFootworkInitiativeBonus(const Player& player);
    static int fieldFirstAidHealBonusPercent(const Player& player);
    static int wildernessForagingBonusPercent(const Player& player);
    static int nightInstinctPenaltyMitigation(const Player& player);
    static int tacticalFlankingAllyDamageBonus(const Player& player, int activeAlliesCount);
    static int spellwardMagicReductionPercent(const Player& player);
    static int trapSenseAvoidanceBonusPercent(const Player& player);
    static int artisanEyeDurabilitySavePercent(const Player& player);
    static int crowdDiplomacyReputationBonusPercent(const Player& player);
    static int monsterAnatomyCritBonusPercent(const Player& player);

    static std::vector<std::string> buildSummaryLines(const Player& player);
};

#endif
