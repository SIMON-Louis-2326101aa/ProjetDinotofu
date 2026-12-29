// EN: LunarCycleSystem.hpp implements the 10-day / 2-night lunar cycle with 5 randomized-bag moons (Red, Blue, Green, White, Yellow), themed affinities, spectral out-of-biome spirits and sleep fatigue rules.
// FR: LunarCycleSystem.hpp implémente le cycle lunaire (2 nuits tous les 10 jours) avec 5 lunes en sac mélangé (Rouge, Bleue, Verte, Blanche pure, Jaune), affinités de monstres, esprits hors biome et effets nocturnes.

#ifndef INCLUDE_WORLD_LUNARCYCLESYSTEM_HPP
#define INCLUDE_WORLD_LUNARCYCLESYSTEM_HPP

#include "entity/Monster.hpp"
#include "entity/Race.hpp"

#include <cstdint>
#include <string>
#include <vector>

class Player;
class Random;

enum class LunarMoonType
{
    None,
    BloodRed,    // Lune de Sang (Rouge)
    ArcaneBlue,  // Lune d'Arcane (Bleue)
    SapGreen,    // Lune de Sève (Verte)
    PureWhite,   // Lune d'Éclat (Blanche pure)
    AmberYellow  // Lune d'Ambre (Jaune)
};

struct LunarCycleForecast
{
    LunarMoonType activeMoon = LunarMoonType::None;
    LunarMoonType upcomingMoon = LunarMoonType::None;
    LunarMoonType justEndedMoon = LunarMoonType::None; // Jour J+1 après les 2 nuits (J12, J22, J32...)
    int daysUntilUpcomingMoon = -1; // 0 if lunar day (waiting for Night 5/5), 1 if tomorrow
    int nightIndex = 0;             // 1 or 2 when on a 2-night lunar window
    bool isNightNow = false;
};

class LunarCycleSystem
{
public:
    static constexpr int CYCLE_DAYS = 10;
    static constexpr int CONSECUTIVE_LUNAR_NIGHTS = 2;

    // EN: Deterministic per-hero shuffle bag: every 5 cycles (50 days), all 5 moons appear exactly once in random order.
    // FR: Sac mélangé aléatoire par personnage : tous les 5 cycles (50 jours), les 5 lunes passent chacune exactement 1 fois.
    static LunarMoonType moonTypeForCycleIndex(int cycleIndex, std::uint32_t heroSeed);
    static std::uint32_t seedForPlayer(const Player& player);

    // EN: Returns true on days 10-11, 20-21, 30-31, ... (2 consecutive nights every 10 days).
    // FR: Renvoie vrai aux jours 10-11, 20-21, 30-31... (2 nuits consécutives tous les 10 jours).
    static bool isLunarWindowDay(int worldDay, int* outCycleIndex = nullptr, int* outNightNumber = nullptr);

    static LunarCycleForecast evaluate(const Player& player);
    static LunarCycleForecast evaluateForDayAndPart(int worldDay, int dayProgressUnits, std::uint32_t heroSeed);
    static LunarMoonType activeMoonFor(const Player& player);

    static std::string moonName(LunarMoonType type);
    static std::string moonColorLabel(LunarMoonType type);
    static std::string shortBannerText(const Player& player);
    static std::vector<std::string> detailedEffectLines(LunarMoonType type);
    static std::string cityAtmosphereLine(const Player& player);
    static std::string guildNoticeLine(const Player& player);
    static std::string innRumorLine(const Player& player);
    static std::string trophyTitleForMoon(LunarMoonType type);
    static bool recordLunarNightParticipation(Player& player);

    // Gameplay modifiers
    static bool isTheftBlocked(const Player& player);
    static bool preventsIrreparableBreak(const Player& player);
    static int explorationEncounterChancePercent(const Player& player, int baseChancePercent);
    static int healingEffectMultiplierPercent(const Player& player);
    static int manaCostMultiplierPercent(const Player& player);
    static int magicDamageMultiplierPercent(const Player& player);
    static int greenMoonMaxHpBonusPercent(const Player& player);
    static int bossStatBoostPercent(const Player& player);
    static int rewardMultiplierPercent(const Player& player, Random& random, bool& outJackpotDouble);
    static int explorationGatheringBonusPercent(const Player& player);

    // Monster affinity & spectral out-of-biome variant
    static bool raceMatchesMoonAffinity(LunarMoonType type, Race race);
    static Monster makeSpectralMoonVariant(const Monster& baseMonster, LunarMoonType moon);
    static Monster maybeApplyLunarBiomeSpawn(
        const Player& player,
        const std::string& biomeName,
        int targetLevel,
        const Monster& nativeCandidate,
        Random& random
    );
};

#endif
