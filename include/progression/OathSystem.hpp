// EN: OathSystem.hpp centralizes church oath metadata, incompatibilities, spiritual tensions, bounded gameplay modifiers, and oath-specific breaking rules.
// FR: OathSystem.hpp centralise les métadonnées des serments d'église, les incompatibilités, les tensions spirituelles, les modificateurs de gameplay bornés et les règles de rupture par serment.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#ifndef INCLUDE_PROGRESSION_OATHSYSTEM_HPP
#define INCLUDE_PROGRESSION_OATHSYSTEM_HPP

#include "combat/system/DamageSystem.hpp"
#include "item/weapon/WeaponType.hpp"

#include <string>
#include <vector>

class Player;

enum class OathBreakFamily
{
    ThermalPenance,
    RoadOffering,
    PublicConfession,
    WitnessTribute
};

struct OathDefinition
{
    std::string id;
    std::string name;
    std::string shortEffect;
    std::string tradeoff;
    OathBreakFamily breakFamily = OathBreakFamily::WitnessTribute;
    int breakGoldCost = 48;
    std::string alternateMaterialId;
    std::string alternateMaterialLabel;
    int alternateMaterialCount = 0;
    int reducedGoldWithMaterial = 0;
    int localReputationPenalty = 0;
    std::vector<std::string> hardIncompatibleIds;
    std::vector<std::string> tensionIds;
};

struct OathAcceptanceEvaluation
{
    bool allowed = true;
    bool hasTension = false;
    std::vector<std::string> hardBlockedByIds;
    std::vector<std::string> tensionWithIds;
    std::vector<std::string> lines;
};

struct OathBreakRequirement
{
    std::string oathId;
    std::string oathName;
    OathBreakFamily family = OathBreakFamily::WitnessTribute;
    std::string familyLabel;
    int baseGoldCost = 48;
    std::string alternateMaterialId;
    std::string alternateMaterialLabel;
    int alternateMaterialCount = 0;
    int reducedGoldWithMaterial = 0;
    int localReputationPenalty = 0;
    std::string consequenceSummary;
};

class OathSystem
{
public:
    static const std::vector<OathDefinition>& allOaths();
    static const OathDefinition* findById(const std::string& oathId);

    static std::vector<std::string> activeOathIds(const Player& player);
    static std::vector<std::string> brokenOathIds(const Player& player);
    static int activeOathCount(const Player& player);
    static int brokenOathCount(const Player& player);

    static OathAcceptanceEvaluation evaluateAcceptance(const Player& player, const std::string& oathId);
    static int activeSpiritualTensionCount(const Player& player);
    static std::vector<std::string> activeTensionLines(const Player& player);
    static std::vector<std::string> buildActiveOathStatusLines(const Player& player);
    static std::string menuStatusBadge(const Player& player, const std::string& oathId);
    static bool hasLocalPublicOathBreak(const Player& player);
    static int boundForgeRepairDiscountPercent(const Player& player, WeaponType weaponType, const std::string& weaponName);

    static OathBreakRequirement breakRequirementFor(const std::string& oathId);
    static std::string describeBreakCost(const std::string& oathId);
    static void applyOathBreakConsequences(
        Player& player,
        const std::string& oathId,
        bool suppliedAlternateMaterial,
        std::vector<std::string>& outLines
    );

    static int damageModifierPercent(
        const Player& player,
        DamageNature nature,
        std::vector<std::string>& notes
    );
    static int escapeModifierPercent(
        const Player& player,
        std::vector<std::string>& notes
    );
    static int healingPotionModifierPercent(
        const Player& player,
        std::vector<std::string>& notes
    );
    static int travelTaxModifierPercent(const Player& player);
};

#endif
