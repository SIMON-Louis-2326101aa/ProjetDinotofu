// EN: CrossTrainingSystem.hpp implements hard-earned cross-access between magic (mana awakening for non-mages) and melee (martial training for pure mages).
// FR: CrossTrainingSystem.hpp implémente l'accès croisé mérité entre magie (éveil du mana pour non-mages) et corps-à-corps (entraînement martial pour mages purs).
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#ifndef INCLUDE_PROGRESSION_CROSSTRAININGSYSTEM_HPP
#define INCLUDE_PROGRESSION_CROSSTRAININGSYSTEM_HPP

#include <string>
#include <vector>

class Player;

struct ManaAwakeningStatus
{
    bool naturallyMagical = false;
    bool awakened = false;
    bool readyToAwaken = false;
    std::vector<std::string> checklistLines;
};

struct MeleeCrossTrainingStatus
{
    bool pureMage = false;
    int sessionsDone = 0;
    int sessionsRequired = 5;
    bool completed = false;
    bool canTrainToday = false;
    std::vector<std::string> summaryLines;
};

struct ClassEvolutionAwakeningStatus
{
    bool alreadyEvolved = false;
    bool readyToEvolve = false;
    std::string currentClassName;
    std::string targetClassName;
    int conditionsMet = 0;
    int totalConditions = 5;
    std::vector<std::string> checklistLines;
};

class CrossTrainingSystem
{
public:
    static constexpr int MELEE_TRAINING_SESSIONS_REQUIRED = 5;
    static constexpr int MELEE_TRAINING_SESSION_GOLD_COST = 30;
    static constexpr int MANA_AWAKENING_BONUS_MAX_MANA = 25;
    static constexpr int CLASS_EVOLUTION_MIN_LEVEL = 25;
    static constexpr int CLASS_EVOLUTION_MIN_ATTR = 18;
    static constexpr int CLASS_EVOLUTION_MIN_VICTORIES_ALT = 25;

    static bool isNaturallyMagicalClass(const Player& player);
    static bool isPureMageClass(const Player& player);

    // Non-mage -> Magic awakening
    static bool hasAwakenedMana(const Player& player);
    static bool canCastTrueMagic(const Player& player);
    static ManaAwakeningStatus evaluateManaAwakening(const Player& player);
    static bool performManaAwakeningRitual(Player& player, std::vector<std::string>& outLines);

    // Pure mage -> Melee training
    static int meleeCrossTrainingSessions(const Player& player);
    static bool hasPureMageMeleeDisadvantage(const Player& player);
    static bool hasCompletedMeleeCrossTraining(const Player& player);
    static MeleeCrossTrainingStatus evaluateMeleeCrossTraining(const Player& player);
    static bool performMeleeCrossTrainingSession(Player& player, std::vector<std::string>& outLines);

    // Voluntary multi-condition Class Evolution Awakening at the Training Ground
    static ClassEvolutionAwakeningStatus evaluateClassEvolution(const Player& player);
    static bool performClassEvolutionRitual(Player& player, std::vector<std::string>& outLines);
};

#endif
