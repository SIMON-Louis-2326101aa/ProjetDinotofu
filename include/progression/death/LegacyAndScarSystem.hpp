// EN: LegacyAndScarSystem.hpp manages anti-farm combat scars/trauma, Mortal/Lethal tomb legacy claims, and the earned narrative route for Lethal Survival Blessing.
// FR: LegacyAndScarSystem.hpp gère les cicatrices/traumatismes anti-farm, l'héritage des tombes en Mortel/Léthal et la voie narrative méritée de la Bénédiction de survie léthale.
// English: This file belongs to Dinotofu. Code identifiers are written in English; player-facing text can stay in French.
// Français : Ce fichier appartient à Dinotofu. Les identifiants du code sont en anglais ; les textes affichés au joueur peuvent rester en français.

#ifndef INCLUDE_PROGRESSION_DEATH_LEGACYANDSCARSYSTEM_HPP
#define INCLUDE_PROGRESSION_DEATH_LEGACYANDSCARSYSTEM_HPP

#include "combat/system/DamageSystem.hpp"
#include "progression/DeathRuleMode.hpp"
#include "progression/DifficultyMode.hpp"
#include "progression/statistics/DeathRecord.hpp"

#include <string>
#include <vector>

class Player;

enum class ScarTrigger
{
    NonLethalDefeat,
    BossTrauma,
    LethalSpiritSurvival,
    AmbushCollapse
};

struct ScarDefinition
{
    std::string id;
    std::string name;
    std::string kindLabel;
    std::string effectSummary;
    std::string tradeoffSummary;
};

struct LethalBlessingEligibility
{
    bool eligible = false;
    bool alreadyHasBlessing = false;
    bool permanentlyBlocked = false;
    std::vector<std::string> checklistLines;
};

class LegacyAndScarSystem
{
public:
    static constexpr int MAX_ACTIVE_SCARS = 3;
    static constexpr int SCAR_COOLDOWN_DAYS = 3;
    static constexpr int TRAUMA_THERAPY_SESSIONS_REQUIRED = 3;
    static constexpr int TRAUMA_THERAPY_INTERVAL_DAYS = 2;
    static constexpr int TRAUMA_THERAPY_GOLD_COST = 35;

    static const std::vector<ScarDefinition>& allScars();
    static const ScarDefinition* findScarById(const std::string& scarId);

    static std::vector<std::string> activeScarIds(const Player& player);
    static int activeScarCount(const Player& player);
    static bool hasActiveTrauma(const Player& player);
    static int traumaTherapyProgress(const Player& player, const std::string& traumaId = "trauma_ambush_dread");
    static bool canAdvanceTraumaTherapyToday(const Player& player, const std::string& traumaId = "trauma_ambush_dread");
    static bool advanceTraumaTherapy(
        Player& player,
        std::vector<std::string>& outLines,
        const std::string& traumaId = "trauma_ambush_dread"
    );

    static int syncLocalTombRumorsForCityFromDirectory(
        Player& player,
        const std::string& accountName,
        const std::string& directoryPath
    );
    static int syncLocalTombRumorsForCity(
        Player& player,
        const std::string& accountName
    );

    static bool maybeRecordScar(
        Player& player,
        ScarTrigger trigger,
        int opponentLevel,
        const std::string& sourceLabel,
        std::vector<std::string>& outLines
    );

    static int damageModifierPercent(
        const Player& player,
        DamageNature nature,
        int rawDamage,
        std::vector<std::string>& notes
    );
    static int escapeModifierPercent(
        const Player& player,
        std::vector<std::string>& notes
    );
    static int healingModifierPercent(
        const Player& player,
        std::vector<std::string>& notes
    );
    static std::vector<std::string> buildScarStatusLines(const Player& player);

    // Mortal/Lethal tomb legacy
    static bool isLegacyEligible(DifficultyMode difficulty, DeathRuleMode deathRule);
    static std::vector<DeathRecordData> availableTombsInCityFromDirectory(
        const std::string& directoryPath,
        const std::string& accountName,
        const std::string& cityId,
        const std::string& currentCharacterName
    );
    static std::vector<DeathRecordData> availableTombsInCity(
        const std::string& accountName,
        const std::string& cityId,
        const std::string& currentCharacterName
    );
    static bool honorTombAndClaimLegacy(
        Player& heir,
        DifficultyMode difficulty,
        DeathRuleMode deathRule,
        const DeathRecordData& tomb,
        std::vector<std::string>& outLines
    );

    // Narrative earned route for Lethal Survival Blessing (never sold for gold)
    static LethalBlessingEligibility evaluateLethalBlessingEligibility(const Player& player);
    static bool grantLethalSurvivalVigil(Player& player, std::vector<std::string>& outLines);

    // Helper to store/read the latest fatal combat context for DeathRecord narration.
    static void recordLastFatalContext(
        Player& player,
        const std::string& cause,
        const std::string& killerName,
        const std::string& locationContext
    );
    static void extractLastFatalContext(
        const Player& player,
        std::string& outCause,
        std::string& outKillerName,
        std::string& outLocationContext
    );
};

#endif
