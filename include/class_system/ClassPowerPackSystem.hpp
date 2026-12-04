// EN: ClassPowerPackSystem.hpp defines the central archetype, base power pack, and evolution progression system for all playable classes.
// FR: ClassPowerPackSystem.hpp définit le système central d'archétypes, de packs de pouvoirs de base et d'évolutions pour toutes les classes jouables.

#ifndef INCLUDE_CLASS_SYSTEM_CLASSPOWERPACKSYSTEM_HPP
#define INCLUDE_CLASS_SYSTEM_CLASSPOWERPACKSYSTEM_HPP

#include <string>
#include <vector>

// EN: High-level combat and progression archetypes covering every playable class in Dinotofu.
// FR: Archétypes de combat et de progression couvrant 100 % des classes jouables de Dinotofu.
enum class ClassArchetype
{
    MartialVanguard,
    AgileDuelist,
    HeavyBastion,
    FuryBreaker,
    ShadowAssassin,
    OpportunistRogue,
    MarksmanTracker,
    ArcaneElementalist,
    SummonerCaller,
    SacredSupport,
    FieldTacticianSupport,
    SpellbladeHybrid,
    AlchemistArtificer,
    GuildArtisan
};

// EN: Describes one combat technique belonging to a class power pack (base tier or future upgrade).
// FR: Décrit une technique de combat appartenant à un pack de classe (palier de base ou amélioration future).
struct ClassPowerTechniqueInfo
{
    std::string id;
    std::string name;
    int unlockLevel = 8;
    int cooldownTurns = 3;
    std::string summary;
    bool evolutionTier = false;
};

// EN: Central definition of a class's base identity power, progressive combat techniques, and evolution growth.
// FR: Définition centrale du pouvoir identitaire de base, des techniques progressives et de l'évolution d'une classe.
struct ClassPowerPack
{
    ClassArchetype archetype = ClassArchetype::MartialVanguard;
    std::string packName;
    std::string tacticalSummary;

    std::string identitySkillId;
    std::string identitySkillName;
    bool identityIsActive = false;
    std::string identitySummary;

    std::vector<ClassPowerTechniqueInfo> techniques;

    std::string evolvedClassName;
    std::string evolutionSummary;
    int evolvedHpBonus = 85;
    int evolvedMinDamageBonus = 3;
    int evolvedMaxDamageBonus = 8;
    int evolvedCritBonus = 12;
    int evolvedHealPotionBonus = 1;
    int evolvedDamagePotionBonus = 0;

    // EN: Elemental or status flavor ("fire", "frost", "shock", "poison", "bleed", "light", "none").
    // FR: Saveur élémentaire ou de statut ("fire", "frost", "shock", "poison", "bleed", "light", "none").
    std::string elementalFlavor = "none";
};

class ClassPowerPackSystem
{
public:
    // EN: Resolves the canonical archetype for any base or evolved class name.
    // FR: Résout l'archétype canonique pour n'importe quel nom de classe de base ou évoluée.
    static ClassArchetype resolveArchetype(const std::string& className);

    // EN: Returns true when the class name already represents an evolved/master tier.
    // FR: Renvoie vrai lorsque le nom de classe correspond déjà à un palier éveillé/maître.
    static bool isEvolvedClassName(const std::string& className);

    // EN: Builds the complete power pack (base identity + progressive techniques + evolution data) for a class.
    // FR: Construit le pack de pouvoirs complet (identité de base + techniques progressives + évolution) d'une classe.
    static ClassPowerPack getPackForClass(const std::string& className);

    // EN: Returns human-readable French lines detailing what a class has at base and unlocks over progression.
    // FR: Renvoie des lignes lisibles détaillant le pack de base et les améliorations futures d'une classe.
    static std::vector<std::string> buildInspectionLines(const std::string& className);

    // EN: Returns a compact one-line summary of the pack for class catalog listings.
    // FR: Renvoie un résumé compact sur une ligne du pack pour le catalogue des classes.
    static std::string buildCompactSummary(const std::string& className);

    // EN: Resolves the specialized elemental flavor ("fire", "frost", "shock", "poison", "bleed", "light", "none") for a class.
    // FR: Résout la saveur élémentaire spécialisée d'une classe.
    static std::string resolveElementalFlavor(const std::string& className);
};

#endif
