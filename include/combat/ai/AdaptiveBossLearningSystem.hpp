// EN: AdaptiveBossLearningSystem.hpp implements non-omniscient combat habit tracking for select bosses/rivals and psychological combat morale assessment.
// FR: AdaptiveBossLearningSystem.hpp implémente l'apprentissage adaptatif non-omniscient de certains boss/rivaux et l'évaluation psychologique du combat.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#ifndef INCLUDE_COMBAT_AI_ADAPTIVEBOSSLEARNINGSYSTEM_HPP
#define INCLUDE_COMBAT_AI_ADAPTIVEBOSSLEARNINGSYSTEM_HPP

#include <string>
#include <vector>

class Entity;
class Player;

enum class ObservedPlayerHabit
{
    HealingPotion,
    DefensePosture,
    DirectMeleeStrike,
    MagicCast,
    EscapeAttempt
};

enum class PsychologicalStance
{
    Steady,
    Hesitant,
    Desperate,
    OpenToNegotiation
};

struct ObservedCombatMemory
{
    int healingPotionsSeen = 0;
    int defensesSeen = 0;
    int directMeleeSeen = 0;
    int magicCastsSeen = 0;
    int escapeAttemptsSeen = 0;
    int learnedAcBonusThisTurn = 0;
    bool counterAdvantageNextAttack = false;
};

struct PsychologicalCombatAssessment
{
    PsychologicalStance stance = PsychologicalStance::Steady;
    int enemyAcDelta = 0;
    bool enemyHasDisadvantage = false;
    bool enemyDesperateDamageBoost = false;
    std::string rpLine;
};

class AdaptiveBossLearningSystem
{
public:
    // Records an action actually witnessed during the fight (never omniscient) and returns RP adaptation feedback if triggered.
    static std::string observePlayerAction(
        ObservedCombatMemory& memory,
        const std::string& observerName,
        ObservedPlayerHabit habit
    );

    // Evaluates enemy morale/psychology from Charisma, HP pressure, active allies, and relevant oaths.
    static PsychologicalCombatAssessment assessEnemyPsychology(
        const Player& player,
        const Entity& enemy,
        int aliveAlliesCount,
        bool isBoss
    );
};

#endif
