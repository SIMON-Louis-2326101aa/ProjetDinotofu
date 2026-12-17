// EN: RaceCatalog.hpp briefly defines this Dinotofu module and its responsibilities.
// FR: RaceCatalog.hpp résume brièvement ce module de Dinotofu et ses responsabilités.
// English: This file belongs to Dinotofu. Code identifiers are written in English; player-facing text can stay in French.
// Français : Ce fichier appartient à Dinotofu. Les identifiants du code sont en anglais ; les textes affichés au joueur peuvent rester en français.
// Description: Playable race catalog, racial starting bonuses and future trade modifiers.

#ifndef INCLUDE_CHARACTER_RACECATALOG_HPP
#define INCLUDE_CHARACTER_RACECATALOG_HPP

#include "character/CharacterRace.hpp"

#include <string>
#include <vector>

// EN: Dietary regime inspired by tabletop/Origins trade-offs (impacts expedition rations and food compatibility).
// FR: Régime alimentaire inspiré des compromis JDR/Origins (impacte les rations d'expédition et la compatibilité alimentaire).
enum class RaceDietType
{
    Omnivore,
    Carnivore,
    Vegetarian,
    SanguineNocturnal,
    MechanicalMaintenance,
    GelatinousAbsorption,
    UndeadNoFood
};

struct RaceStartingBonus
{
    int maxHpBonus;
    int minDamageBonus;
    int maxDamageBonus;
    int criticalDamageBonus;
};

// EN: Active Origins-style environmental modifiers evaluated from race, time of day, and city/biome.
// FR: Modificateurs environnementaux actifs (style Origins) évalués selon race, moment de journée et ville/biome.
struct RaceOriginsEnvironmentEffect
{
    int accuracyDelta = 0;
    int initiativeDelta = 0;
    int escapeBonusPercent = 0;
    int explorationVigilanceBonusPercent = 0;
    std::string activeNote;
};

class RaceCatalog
{
public:
    // EN: getPlayableRaceCount declares or implements a focused behavior used by this module.
    // FR: getPlayableRaceCount déclare ou implémente un comportement précis utilisé par ce module.
    static int getPlayableRaceCount();
    // EN: getPlayableRaces declares or implements a focused behavior used by this module.
    // FR: getPlayableRaces déclare ou implémente un comportement précis utilisé par ce module.
    static std::vector<CharacterRace> getPlayableRaces();

    // EN: getPlayableRaceByChoice declares or implements a focused behavior used by this module.
    // FR: getPlayableRaceByChoice déclare ou implémente un comportement précis utilisé par ce module.
    static CharacterRace getPlayableRaceByChoice(int choice);
    // EN: displayPlayableRaces declares or implements a focused behavior used by this module.
    // FR: displayPlayableRaces déclare ou implémente un comportement précis utilisé par ce module.
    static std::vector<std::string> getPlayableRaceDisplayLines();
    static void displayPlayableRaces();

    // EN: getStartingBonus declares or implements a focused behavior used by this module.
    // FR: getStartingBonus déclare ou implémente un comportement précis utilisé par ce module.
    static RaceStartingBonus getStartingBonus(CharacterRace race);
    // EN: getShortDescription declares or implements a focused behavior used by this module.
    // FR: getShortDescription déclare ou implémente un comportement précis utilisé par ce module.
    static std::string getShortDescription(CharacterRace race);
    // EN: getGameplayIdentity declares or implements a focused behavior used by this module.
    // FR: getGameplayIdentity déclare ou implémente un comportement précis utilisé par ce module.
    static std::string getGameplayIdentity(CharacterRace race);
    static bool hasInnateNightVision(CharacterRace race);
    static int getEnvironmentalTemperatureScore(CharacterRace race, const std::string& hazard);
    static bool hasFireWeakness(CharacterRace race);
    static std::string getElementalAffinityLine(CharacterRace race);
    static std::string getInnatePassiveLine(CharacterRace race);
    static bool isSemiHumanFamily(CharacterRace race);
    static bool isSemiCivilizedMonsterRace(CharacterRace race);
    static std::string getRaceFamilyLine(CharacterRace race);
    static int getMaximumAge(CharacterRace race);
    static std::string getAgeBand(CharacterRace race, int age);

    // EN: Dietary regime and Origins-style racial bonus/malus helpers.
    // FR: Régime alimentaire et compromis bonus/malus raciaux (style Origins).
    static RaceDietType getDietType(CharacterRace race);
    static std::string getDietLabel(CharacterRace race);
    static std::string getDietRuleLine(CharacterRace race);
    static bool needsOrganicFoodRations(CharacterRace race);
    static int getRationAutonomyModifier(CharacterRace race);
    static std::string getOriginsBonusLine(CharacterRace race);
    static std::string getOriginsMalusLine(CharacterRace race);
    static RaceOriginsEnvironmentEffect evaluateEnvironmentalModifiers(
        CharacterRace race,
        const std::string& dayPartName,
        const std::string& locationOrBiome
    );

    // EN: getMerchantPurchasePricePercentage computes racial shop buy multiplier.
    // FR: getMerchantPurchasePricePercentage calcule le multiplicateur d'achat racial en boutique.
    static int getMerchantPurchasePricePercentage(CharacterRace race);
    static int getMerchantSalePricePercentage(CharacterRace race);

    // EN: Races with a biologically/ontologically fixed visual presentation (e.g. Slime -> Non-binaire).
    // FR: Races dont la présentation/sexe est fixé par nature (ex. Slime -> Non-binaire).
    static bool forcedVisualPresentation(
        CharacterRace race,
        std::string& outForcedLabel,
        std::string& outReason
    );

    // EN: Logical first-class restrictions at character creation depending on racial nature.
    // FR: Restrictions cohérentes de première classe à la création selon la nature raciale.
    static bool isStarterClassRestrictedForRace(
        CharacterRace race,
        const std::string& className,
        std::string& outReason
    );
};

#endif
