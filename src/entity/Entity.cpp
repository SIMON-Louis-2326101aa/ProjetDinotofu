// EN: Entity.cpp briefly defines this Dinotofu module and its responsibilities.
// FR: Entity.cpp résume brièvement ce module de Dinotofu et ses responsabilités.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#include "entity/Entity.hpp"
#include "combat/system/CombatClassSystem.hpp"
#include "interface/menu/common/MessageScreen.hpp"

#include <algorithm>

#include <iostream>
#include <string>
#include <vector>

namespace
{
    std::uint64_t nextProvocationPriority = 1;

    int stableNormalDamageRoll(Random& random, int minimumDamage, int maximumDamage)
    {
        if (maximumDamage < minimumDamage)
        {
            maximumDamage = minimumDamage;
        }

        const int spread = maximumDamage - minimumDamage;
        if (spread <= 8)
        {
            return random.between(minimumDamage, maximumDamage);
        }

        const int firstRoll = random.between(minimumDamage, maximumDamage);
        const int secondRoll = random.between(minimumDamage, maximumDamage);
        int stabilized = (firstRoll + secondRoll + 1) / 2;

        if (spread >= 18 && random.between(1, 100) <= 10)
        {
            stabilized = random.between(minimumDamage, maximumDamage);
        }

        return std::clamp(stabilized, minimumDamage, maximumDamage);
    }
}

// EN: Entity declares or implements a focused behavior used by this module.
// FR: Entity déclare ou implémente un comportement précis utilisé par ce module.
Entity::Entity()
{
    name = "Inconnu";
    type = "Aucun";

    hp = 100;
    maxHp = 100;

    minDamage = 1;
    maxDamage = 5;
    criticalDamage = 10;

    healingPotionCount = 0;
    damagePotionCount = 0;

    healingThreatMarked = false;
    provocationActive = false;
    provocationTurns = 0;
    provocationPriority = 0;
    defensePostureActive = false;
    defenseReductionPercent = 0;
    defenseCounterChance = 0;
    defensePostureLabel = "";
    burningTurns = 0;
    burningDamage = 0;
    poisonTurns = 0;
    poisonDamage = 0;
    frostTurns = 0;
    shockTurns = 0;
    bleedingTurns = 0;
    bleedingDamage = 0;
    weakeningTurns = 0;
    weakeningDamagePenaltyPercent = 0;
    vulnerabilityTurns = 0;
    vulnerabilityDamageTakenPercent = 0;
    nextHitVulnerabilityTurns = 0;
    nextHitVulnerabilityDamageTakenPercent = 0;
    elementalWardTurns = 0;
    elementalWardResistancePercent = 0;
    regenerationTurns = 0;
    regenerationPerTurn = 0;
    powerBoostTurns = 0;
    powerBoostPercent = 0;
    precisionBoostTurns = 0;
    precisionRollBonus = 0;
    guardBoostTurns = 0;
    guardReductionPercent = 0;
    classSkillCooldownTurns = 0;
    healingReceivedPercent = 100;
    flightTurns = 0;
    entanglementTurns = 0;
    illusionTurns = 0;
}

Entity::Entity(
    const std::string& name,
    const std::string& type,
    int maxHp,
    int minDamage,
    int maxDamage,
    int criticalDamage,
    int healingPotionCount,
    int damagePotionCount
)
{
    this->name = name;
    this->type = type;

    this->hp = maxHp;
    this->maxHp = maxHp;

    this->minDamage = minDamage;
    this->maxDamage = maxDamage;
    this->criticalDamage = criticalDamage;

    this->healingPotionCount = healingPotionCount;
    this->damagePotionCount = damagePotionCount;

    healingThreatMarked = false;
    provocationActive = false;
    provocationTurns = 0;
    provocationPriority = 0;
    defensePostureActive = false;
    defenseReductionPercent = 0;
    defenseCounterChance = 0;
    defensePostureLabel = "";
    burningTurns = 0;
    burningDamage = 0;
    poisonTurns = 0;
    poisonDamage = 0;
    frostTurns = 0;
    shockTurns = 0;
    bleedingTurns = 0;
    bleedingDamage = 0;
    weakeningTurns = 0;
    weakeningDamagePenaltyPercent = 0;
    vulnerabilityTurns = 0;
    vulnerabilityDamageTakenPercent = 0;
    nextHitVulnerabilityTurns = 0;
    nextHitVulnerabilityDamageTakenPercent = 0;
    elementalWardTurns = 0;
    elementalWardResistancePercent = 0;
    regenerationTurns = 0;
    regenerationPerTurn = 0;
    powerBoostTurns = 0;
    powerBoostPercent = 0;
    precisionBoostTurns = 0;
    precisionRollBonus = 0;
    guardBoostTurns = 0;
    guardReductionPercent = 0;
    classSkillCooldownTurns = 0;
    healingReceivedPercent = 100;
    flightTurns = 0;
    entanglementTurns = 0;
    illusionTurns = 0;
}

std::string Entity::getName() const
{
    return name;
}

std::string Entity::getType() const
{
    return type;
}

// EN: getHp declares or implements a focused behavior used by this module.
// FR: getHp déclare ou implémente un comportement précis utilisé par ce module.
int Entity::getHp() const
{
    return hp;
}

// EN: getMaxHp declares or implements a focused behavior used by this module.
// FR: getMaxHp déclare ou implémente un comportement précis utilisé par ce module.
int Entity::getMaxHp() const
{
    return maxHp;
}

// EN: getMinDamage declares or implements a focused behavior used by this module.
// FR: getMinDamage déclare ou implémente un comportement précis utilisé par ce module.
int Entity::getMinDamage() const
{
    return minDamage;
}

// EN: getMaxDamage declares or implements a focused behavior used by this module.
// FR: getMaxDamage déclare ou implémente un comportement précis utilisé par ce module.
int Entity::getMaxDamage() const
{
    return maxDamage;
}

// EN: getCriticalDamage declares or implements a focused behavior used by this module.
// FR: getCriticalDamage déclare ou implémente un comportement précis utilisé par ce module.
int Entity::getCriticalDamage() const
{
    return criticalDamage;
}

// EN: getHealingPotionCount declares or implements a focused behavior used by this module.
// FR: getHealingPotionCount déclare ou implémente un comportement précis utilisé par ce module.
int Entity::getHealingPotionCount() const
{
    return healingPotionCount;
}

// EN: getDamagePotionCount declares or implements a focused behavior used by this module.
// FR: getDamagePotionCount déclare ou implémente un comportement précis utilisé par ce module.
int Entity::getDamagePotionCount() const
{
    return damagePotionCount;
}

// EN: isDead declares or implements a focused behavior used by this module.
// FR: isDead déclare ou implémente un comportement précis utilisé par ce module.
bool Entity::isDead() const
{
    return hp <= 0;
}

// EN: hasHealingThreat declares or implements a focused behavior used by this module.
// FR: hasHealingThreat déclare ou implémente un comportement précis utilisé par ce module.
bool Entity::hasHealingThreat() const
{
    return healingThreatMarked;
}

// EN: isProvoking declares or implements a focused behavior used by this module.
// FR: isProvoking déclare ou implémente un comportement précis utilisé par ce module.
bool Entity::isProvoking() const
{
    return provocationActive && provocationTurns > 0;
}

// EN: getProvocationTurns declares or implements a focused behavior used by this module.
// FR: getProvocationTurns déclare ou implémente un comportement précis utilisé par ce module.
int Entity::getProvocationTurns() const
{
    return provocationTurns;
}

std::uint64_t Entity::getProvocationPriority() const
{
    return provocationPriority;
}

// EN: markHealingThreat declares or implements a focused behavior used by this module.
// FR: markHealingThreat déclare ou implémente un comportement précis utilisé par ce module.
void Entity::markHealingThreat()
{
    healingThreatMarked = true;
}

// EN: clearHealingThreat declares or implements a focused behavior used by this module.
// FR: clearHealingThreat déclare ou implémente un comportement précis utilisé par ce module.
void Entity::clearHealingThreat()
{
    healingThreatMarked = false;
}

// EN: startProvocation declares or implements a focused behavior used by this module.
// FR: startProvocation déclare ou implémente un comportement précis utilisé par ce module.
void Entity::startProvocation(int turns)
{
    if (turns <= 0)
    {
        return;
    }

    if (!isProvoking())
    {
        provocationPriority = nextProvocationPriority++;
        if (nextProvocationPriority == 0) nextProvocationPriority = 1;
    }

    provocationActive = true;
    provocationTurns = std::max(provocationTurns, turns);
}

// EN: decreaseProvocationTurn declares or implements a focused behavior used by this module.
// FR: decreaseProvocationTurn déclare ou implémente un comportement précis utilisé par ce module.
void Entity::decreaseProvocationTurn()
{
    if (provocationTurns > 0)
    {
        provocationTurns--;
    }

    if (provocationTurns <= 0)
    {
        clearProvocation();
    }
}

// EN: clearProvocation declares or implements a focused behavior used by this module.
// FR: clearProvocation déclare ou implémente un comportement précis utilisé par ce module.
void Entity::clearProvocation()
{
    provocationActive = false;
    provocationTurns = 0;
    provocationPriority = 0;
}


// EN: isInDefensePosture declares or implements a focused behavior used by this module.
// FR: isInDefensePosture déclare ou implémente un comportement précis utilisé par ce module.
bool Entity::isInDefensePosture() const
{
    return defensePostureActive;
}

// EN: getDefenseReductionPercent declares or implements a focused behavior used by this module.
// FR: getDefenseReductionPercent déclare ou implémente un comportement précis utilisé par ce module.
int Entity::getDefenseReductionPercent() const
{
    return defenseReductionPercent;
}

// EN: getDefenseCounterChance declares or implements a focused behavior used by this module.
// FR: getDefenseCounterChance déclare ou implémente un comportement précis utilisé par ce module.
int Entity::getDefenseCounterChance() const
{
    return defenseCounterChance;
}

std::string Entity::getDefensePostureLabel() const
{
    return defensePostureLabel;
}

// EN: startDefensePosture declares or implements a focused behavior used by this module.
// FR: startDefensePosture déclare ou implémente un comportement précis utilisé par ce module.
void Entity::startDefensePosture(int reductionPercent, int counterChance, const std::string& label)
{
    if (reductionPercent < 0) reductionPercent = 0;
    if (reductionPercent > 80) reductionPercent = 80;
    if (counterChance < 0) counterChance = 0;
    if (counterChance > 80) counterChance = 80;

    defensePostureActive = true;
    defenseReductionPercent = reductionPercent;
    defenseCounterChance = counterChance;
    defensePostureLabel = label;
}

// EN: clearDefensePosture declares or implements a focused behavior used by this module.
// FR: clearDefensePosture déclare ou implémente un comportement précis utilisé par ce module.
void Entity::clearDefensePosture()
{
    defensePostureActive = false;
    defenseReductionPercent = 0;
    defenseCounterChance = 0;
    defensePostureLabel = "";
}


void Entity::applyBurning(int turns, int damage)
{
    if (turns <= 0 || damage <= 0) return;
    burningTurns = std::max(burningTurns, turns);
    burningDamage = std::max(burningDamage, damage);
}

void Entity::applyPoison(int turns, int damage)
{
    if (turns <= 0 || damage <= 0) return;
    poisonTurns = std::max(poisonTurns, turns);
    poisonDamage = std::max(poisonDamage, damage);
}

void Entity::applyFrost(int turns)
{
    if (turns <= 0) return;
    frostTurns = std::max(frostTurns, turns);
}

void Entity::applyShock(int turns)
{
    if (turns <= 0) return;
    shockTurns = std::max(shockTurns, turns);
}

void Entity::applyBleeding(int turns, int damage)
{
    if (turns <= 0 || damage <= 0) return;
    bleedingTurns = std::max(bleedingTurns, turns);
    bleedingDamage = std::max(bleedingDamage, damage);
}

void Entity::applyWeakening(int turns, int damagePenaltyPercent)
{
    if (turns <= 0 || damagePenaltyPercent <= 0) return;
    if (damagePenaltyPercent > 60) damagePenaltyPercent = 60;
    weakeningTurns = std::max(weakeningTurns, turns);
    weakeningDamagePenaltyPercent = std::max(weakeningDamagePenaltyPercent, damagePenaltyPercent);
}

void Entity::applyVulnerability(int turns, int damageTakenPercent)
{
    if (turns <= 0 || damageTakenPercent <= 0) return;
    if (damageTakenPercent > 55) damageTakenPercent = 55;
    vulnerabilityTurns = std::max(vulnerabilityTurns, turns);
    vulnerabilityDamageTakenPercent = std::max(vulnerabilityDamageTakenPercent, damageTakenPercent);
}

void Entity::applyNextHitVulnerability(int turns, int damageTakenPercent)
{
    if (turns <= 0 || damageTakenPercent <= 0) return;
    if (damageTakenPercent > 45) damageTakenPercent = 45;
    nextHitVulnerabilityTurns = std::max(nextHitVulnerabilityTurns, turns);
    nextHitVulnerabilityDamageTakenPercent = std::max(nextHitVulnerabilityDamageTakenPercent, damageTakenPercent);
}

void Entity::applyElementalWard(int turns, int resistancePercent)
{
    if (turns <= 0 || resistancePercent <= 0) return;
    if (resistancePercent > 45) resistancePercent = 45;
    elementalWardTurns = std::max(elementalWardTurns, turns);
    elementalWardResistancePercent = std::max(elementalWardResistancePercent, resistancePercent);
}

void Entity::applyRegeneration(int turns, int healPerTurn)
{
    if (turns <= 0 || healPerTurn <= 0) return;
    int maxReasonableHeal = std::max(1, maxHp / 4);
    if (healPerTurn > maxReasonableHeal) healPerTurn = maxReasonableHeal;
    regenerationTurns = std::max(regenerationTurns, turns);
    regenerationPerTurn = std::max(regenerationPerTurn, healPerTurn);
}

void Entity::applyPowerBoost(int turns, int damagePercent)
{
    if (turns <= 0 || damagePercent <= 0) return;
    if (damagePercent > 60) damagePercent = 60;
    powerBoostTurns = std::max(powerBoostTurns, turns);
    powerBoostPercent = std::max(powerBoostPercent, damagePercent);
}

void Entity::applyPrecisionBoost(int turns, int rollBonus)
{
    if (turns <= 0 || rollBonus <= 0) return;
    if (rollBonus > 5) rollBonus = 5;
    precisionBoostTurns = std::max(precisionBoostTurns, turns);
    precisionRollBonus = std::max(precisionRollBonus, rollBonus);
}

void Entity::applyGuardBoost(int turns, int reductionPercent)
{
    if (turns <= 0 || reductionPercent <= 0) return;
    if (reductionPercent > 45) reductionPercent = 45;
    guardBoostTurns = std::max(guardBoostTurns, turns);
    guardReductionPercent = std::max(guardReductionPercent, reductionPercent);
}


void Entity::applyFlight(int turns)
{
    if (turns <= 0) return;
    flightTurns = std::max(flightTurns, turns);
}

void Entity::applyEntanglement(int turns)
{
    if (turns <= 0) return;
    entanglementTurns = std::max(entanglementTurns, turns);
}

void Entity::applyIllusion(int turns)
{
    if (turns <= 0) return;
    illusionTurns = std::max(illusionTurns, turns);
}

bool Entity::hasFlight() const { return flightTurns > 0; }
bool Entity::hasEntanglement() const { return entanglementTurns > 0; }
bool Entity::hasIllusion() const { return illusionTurns > 0; }
int Entity::getFlightTurns() const { return flightTurns; }
int Entity::getEntanglementTurns() const { return entanglementTurns; }
int Entity::getIllusionTurns() const { return illusionTurns; }

bool Entity::consumeEntanglementTurn()
{
    if (entanglementTurns <= 0) return false;
    --entanglementTurns;
    return true;
}

bool Entity::cureEntanglement()
{
    if (entanglementTurns <= 0) return false;
    entanglementTurns = 0;
    return true;
}

bool Entity::cureBurning()
{
    if (burningTurns <= 0) return false;
    burningTurns = 0;
    burningDamage = 0;
    return true;
}

bool Entity::curePoison()
{
    if (poisonTurns <= 0) return false;
    poisonTurns = 0;
    poisonDamage = 0;
    return true;
}

bool Entity::cureFrost()
{
    if (frostTurns <= 0) return false;
    frostTurns = 0;
    return true;
}

bool Entity::cureShock()
{
    if (shockTurns <= 0) return false;
    shockTurns = 0;
    return true;
}

bool Entity::cureBleeding()
{
    if (bleedingTurns <= 0) return false;
    bleedingTurns = 0;
    bleedingDamage = 0;
    return true;
}

bool Entity::cureWeakening()
{
    if (weakeningTurns <= 0) return false;
    weakeningTurns = 0;
    weakeningDamagePenaltyPercent = 0;
    return true;
}

bool Entity::cureVulnerability()
{
    if (vulnerabilityTurns <= 0 && nextHitVulnerabilityTurns <= 0) return false;
    vulnerabilityTurns = 0;
    vulnerabilityDamageTakenPercent = 0;
    nextHitVulnerabilityTurns = 0;
    nextHitVulnerabilityDamageTakenPercent = 0;
    return true;
}

bool Entity::hasBurning() const { return burningTurns > 0; }
bool Entity::hasPoison() const { return poisonTurns > 0; }
bool Entity::hasFrost() const { return frostTurns > 0; }
bool Entity::hasShock() const { return shockTurns > 0; }
bool Entity::hasBleeding() const { return bleedingTurns > 0; }
bool Entity::hasWeakening() const { return weakeningTurns > 0; }
bool Entity::hasVulnerability() const { return vulnerabilityTurns > 0; }
bool Entity::hasNextHitVulnerability() const { return nextHitVulnerabilityTurns > 0; }
bool Entity::hasElementalWard() const { return elementalWardTurns > 0; }
bool Entity::hasRegeneration() const { return regenerationTurns > 0; }
bool Entity::hasPowerBoost() const { return powerBoostTurns > 0; }
bool Entity::hasPrecisionBoost() const { return precisionBoostTurns > 0; }
bool Entity::hasGuardBoost() const { return guardBoostTurns > 0; }
int Entity::getElementalWardResistancePercent() const { return elementalWardResistancePercent; }
int Entity::getPowerBoostPercent() const { return powerBoostPercent; }
int Entity::getPrecisionRollBonus() const { return precisionRollBonus; }
int Entity::getGuardReductionPercent() const { return guardReductionPercent; }

int Entity::applyPowerBoostToDamage(int damage) const
{
    if (damage <= 0 || powerBoostTurns <= 0 || powerBoostPercent <= 0)
    {
        return damage;
    }
    return std::max(1, damage * (100 + powerBoostPercent) / 100);
}

bool Entity::hasActiveCombatStatus() const
{
    return burningTurns > 0 || poisonTurns > 0 || frostTurns > 0 || shockTurns > 0 || bleedingTurns > 0 || weakeningTurns > 0 || vulnerabilityTurns > 0 || nextHitVulnerabilityTurns > 0 || elementalWardTurns > 0 || regenerationTurns > 0 || powerBoostTurns > 0 || precisionBoostTurns > 0 || guardBoostTurns > 0 || flightTurns > 0 || entanglementTurns > 0 || illusionTurns > 0;
}

void Entity::clearAllCombatStatuses()
{
    defensePostureActive = false;
    defenseReductionPercent = 0;
    defenseCounterChance = 0;
    defensePostureLabel.clear();

    burningTurns = 0;
    burningDamage = 0;
    poisonTurns = 0;
    poisonDamage = 0;
    frostTurns = 0;
    shockTurns = 0;
    bleedingTurns = 0;
    bleedingDamage = 0;
    weakeningTurns = 0;
    weakeningDamagePenaltyPercent = 0;
    vulnerabilityTurns = 0;
    vulnerabilityDamageTakenPercent = 0;
    nextHitVulnerabilityTurns = 0;
    nextHitVulnerabilityDamageTakenPercent = 0;
    elementalWardTurns = 0;
    elementalWardResistancePercent = 0;
    regenerationTurns = 0;
    regenerationPerTurn = 0;

    powerBoostTurns = 0;
    powerBoostPercent = 0;
    precisionBoostTurns = 0;
    precisionRollBonus = 0;
    guardBoostTurns = 0;
    guardReductionPercent = 0;

    flightTurns = 0;
    entanglementTurns = 0;
    illusionTurns = 0;
    classSkillCooldownTurns = 0;
}

void Entity::processStatusTickAtTurnStart()
{
    if (hp <= 0) return;

    int totalDamage = 0;
    std::vector<std::string> lines;

    if (burningTurns > 0)
    {
        totalDamage += burningDamage;
        lines.push_back(name + " subit une brûlure persistante (" + std::to_string(burningDamage) + " dégâts).");
        burningTurns--;
        if (burningTurns <= 0)
        {
            burningDamage = 0;
            lines.push_back("La brûlure de " + name + " s'éteint.");
        }
    }

    if (poisonTurns > 0)
    {
        totalDamage += poisonDamage;
        lines.push_back(name + " subit le poison (" + std::to_string(poisonDamage) + " dégâts).");
        poisonTurns--;
        if (poisonTurns <= 0)
        {
            poisonDamage = 0;
            lines.push_back("Le poison quitte enfin le corps de " + name + ".");
        }
    }

    if (bleedingTurns > 0)
    {
        totalDamage += bleedingDamage;
        lines.push_back(name + " perd du sang (" + std::to_string(bleedingDamage) + " dégâts).");
        bleedingTurns--;
        if (bleedingTurns <= 0)
        {
            bleedingDamage = 0;
            lines.push_back("Le saignement de " + name + " se calme.");
        }
    }

    if (frostTurns > 0)
    {
        lines.push_back(name + " reste ralenti par le froid.");
        frostTurns--;
        if (frostTurns <= 0)
        {
            lines.push_back(name + " retrouve une mobilité normale.");
        }
    }

    if (shockTurns > 0)
    {
        lines.push_back("Des arcs électriques perturbent encore " + name + ".");
        shockTurns--;
        if (shockTurns <= 0)
        {
            lines.push_back("L'électricité autour de " + name + " se dissipe.");
        }
    }

    if (weakeningTurns > 0)
    {
        lines.push_back(name + " reste affaibli : ses prochains gestes perdent " + std::to_string(weakeningDamagePenaltyPercent) + "% de force.");
        weakeningTurns--;
        if (weakeningTurns <= 0)
        {
            weakeningDamagePenaltyPercent = 0;
            lines.push_back(name + " retrouve assez de stabilité pour frapper normalement.");
        }
    }

    if (vulnerabilityTurns > 0)
    {
        lines.push_back(name + " garde une faille ouverte : les prochains impacts mordent " + std::to_string(vulnerabilityDamageTakenPercent) + "% plus fort.");
        vulnerabilityTurns--;
        if (vulnerabilityTurns <= 0)
        {
            vulnerabilityDamageTakenPercent = 0;
            lines.push_back("La faille autour de " + name + " se referme.");
        }
    }

    if (nextHitVulnerabilityTurns > 0)
    {
        lines.push_back(name + " garde une faille de garde : le prochain coup reçu mordra " + std::to_string(nextHitVulnerabilityDamageTakenPercent) + "% plus fort.");
        nextHitVulnerabilityTurns--;
        if (nextHitVulnerabilityTurns <= 0)
        {
            nextHitVulnerabilityDamageTakenPercent = 0;
            lines.push_back("La faille de garde autour de " + name + " se referme avant d'être punie.");
        }
    }

    if (elementalWardTurns > 0)
    {
        lines.push_back("Un voile élémentaire protège encore " + name + " : les altérations mordent " + std::to_string(elementalWardResistancePercent) + "% moins fort.");
        elementalWardTurns--;
        if (elementalWardTurns <= 0)
        {
            elementalWardResistancePercent = 0;
            lines.push_back("Le voile élémentaire autour de " + name + " se dissipe.");
        }
    }

    if (flightTurns > 0)
    {
        lines.push_back(name + " garde l'avantage du vol : les armes courtes peinent à l'atteindre.");
        flightTurns--;
        if (flightTurns <= 0)
        {
            lines.push_back(name + " redescend assez bas pour être touché normalement.");
        }
    }

    if (illusionTurns > 0)
    {
        lines.push_back("Les reflets autour de " + name + " brouillent encore la vraie position.");
        illusionTurns--;
        if (illusionTurns <= 0)
        {
            lines.push_back("Les illusions autour de " + name + " se déchirent enfin.");
        }
    }

    if (totalDamage > 0)
    {
        const int storedNextHitVulnerabilityTurns = nextHitVulnerabilityTurns;
        const int storedNextHitVulnerabilityDamageTakenPercent = nextHitVulnerabilityDamageTakenPercent;
        takeDamage(totalDamage);
        if (storedNextHitVulnerabilityTurns > 0 && hp > 0)
        {
            nextHitVulnerabilityTurns = storedNextHitVulnerabilityTurns;
            nextHitVulnerabilityDamageTakenPercent = storedNextHitVulnerabilityDamageTakenPercent;
        }
        lines.push_back(name + " possède maintenant " + std::to_string(hp) + "/" + std::to_string(maxHp) + " PV après les statuts.");
    }

    if (regenerationTurns > 0 && hp > 0)
    {
        int before = hp;
        heal(regenerationPerTurn);
        lines.push_back("La suture de mana referme une partie des blessures de " + name + " (+" + std::to_string(hp - before) + " PV).");
        regenerationTurns--;
        if (regenerationTurns <= 0)
        {
            regenerationPerTurn = 0;
            lines.push_back("La suture de mana autour de " + name + " se défait.");
        }
    }

    if (powerBoostTurns > 0)
    {
        powerBoostTurns--;
        if (powerBoostTurns > 0)
        {
            lines.push_back(name + " conserve un élan chanceux : dégâts infligés +" + std::to_string(powerBoostPercent) + "%.");
        }
        else
        {
            powerBoostPercent = 0;
            lines.push_back("L'élan chanceux de " + name + " s'épuise.");
        }
    }

    if (precisionBoostTurns > 0)
    {
        precisionBoostTurns--;
        if (precisionBoostTurns > 0)
        {
            lines.push_back(name + " garde une précision anormalement favorable (+" + std::to_string(precisionRollBonus) + " au jet d'attaque).");
        }
        else
        {
            precisionRollBonus = 0;
            lines.push_back("La précision chanceuse de " + name + " redevient normale.");
        }
    }

    if (guardBoostTurns > 0)
    {
        guardBoostTurns--;
        if (guardBoostTurns > 0)
        {
            lines.push_back("Une chance protectrice réduit encore les dégâts reçus par " + name + " de " + std::to_string(guardReductionPercent) + "%.");
        }
        else
        {
            guardReductionPercent = 0;
            lines.push_back("La chance protectrice autour de " + name + " se dissipe.");
        }
    }

    if (!lines.empty())
    {
        MessageScreen::show("EFFETS DE STATUT", "combat.status.tick", lines, false);
    }
}



int Entity::getClassSkillCooldownTurns() const
{
    return classSkillCooldownTurns;
}

bool Entity::isClassSkillReady() const
{
    return classSkillCooldownTurns <= 0;
}

void Entity::startClassSkillCooldown(int turns)
{
    if (turns < 0)
    {
        turns = 0;
    }

    classSkillCooldownTurns = turns;
}

void Entity::reduceClassSkillCooldown()
{
    if (classSkillCooldownTurns > 0)
    {
        classSkillCooldownTurns--;
    }
}

void Entity::resetClassSkillCooldown()
{
    classSkillCooldownTurns = 0;
}

// EN: reviveWithHealthPercentage declares or implements a focused behavior used by this module.
// FR: reviveWithHealthPercentage déclare ou implémente un comportement précis utilisé par ce module.
void Entity::reviveWithHealthPercentage(int percentage)
{
    clearAllCombatStatuses();
    if (percentage <= 0)
    {
        percentage = 1;
    }

    if (percentage > 100)
    {
        percentage = 100;
    }

    int restoredHp = maxHp * percentage / 100;

    if (restoredHp <= 0)
    {
        restoredHp = 1;
    }

    hp = restoredHp;
}

// EN: takeDamage declares or implements a focused behavior used by this module.
// FR: takeDamage déclare ou implémente un comportement précis utilisé par ce module.
void Entity::takeDamage(int damage)
{
    if (damage < 0)
    {
        return;
    }

    if (vulnerabilityTurns > 0 && vulnerabilityDamageTakenPercent > 0 && damage > 0)
    {
        damage = std::max(1, damage * (100 + vulnerabilityDamageTakenPercent) / 100);
    }

    if (nextHitVulnerabilityTurns > 0 && nextHitVulnerabilityDamageTakenPercent > 0 && damage > 0)
    {
        damage = std::max(1, damage * (100 + nextHitVulnerabilityDamageTakenPercent) / 100);
        nextHitVulnerabilityTurns = 0;
        nextHitVulnerabilityDamageTakenPercent = 0;
    }

    if (guardBoostTurns > 0 && guardReductionPercent > 0 && damage > 0)
    {
        damage = std::max(1, damage * (100 - guardReductionPercent) / 100);
    }

    hp -= damage;

    if (hp < 0)
    {
        hp = 0;
    }
}

// EN: heal declares or implements a focused behavior used by this module.
// FR: heal déclare ou implémente un comportement précis utilisé par ce module.
void Entity::heal(int healAmount)
{
    if (healAmount <= 0)
    {
        return;
    }

    const int adjustedHeal = healingReceivedPercent <= 0
        ? 0
        : std::max(1, healAmount * healingReceivedPercent / 100);
    hp += adjustedHeal;

    if (hp > maxHp)
    {
        hp = maxHp;
    }
}

int Entity::getHealingReceivedPercent() const
{
    return healingReceivedPercent;
}

void Entity::setHealingReceivedPercent(int percentage)
{
    healingReceivedPercent = std::max(0, std::min(200, percentage));
}

// EN: reduceMaxHp declares or implements a focused behavior used by this module.
// FR: reduceMaxHp déclare ou implémente un comportement précis utilisé par ce module.
void Entity::reduceMaxHp(int value)
{
    if (value <= 0)
    {
        return;
    }

    maxHp -= value;

    if (maxHp < 1)
    {
        maxHp = 1;
    }

    if (hp > maxHp)
    {
        hp = maxHp;
    }
}

void Entity::adjustMaxHpProportional(int delta)
{
    if (delta == 0) return;
    const int oldMax = std::max(1, maxHp);
    const int oldHp = hp;
    maxHp = std::max(1, maxHp + delta);
    if (oldHp > 0)
    {
        hp = std::clamp((oldHp * maxHp + oldMax / 2) / oldMax, 1, maxHp);
    }
    if (hp > maxHp) hp = maxHp;
}

// EN: attack declares or implements a focused behavior used by this module.
// FR: attack déclare ou implémente un comportement précis utilisé par ce module.

void Entity::scaleCombatStats(int hpPercent, int damagePercent)
{
    if (hpPercent < 1) hpPercent = 1;
    if (damagePercent < 1) damagePercent = 1;

    int oldMaxHp = maxHp;
    maxHp = std::max(1, maxHp * hpPercent / 100);
    minDamage = std::max(1, minDamage * damagePercent / 100);
    maxDamage = std::max(minDamage, maxDamage * damagePercent / 100);
    criticalDamage = std::max(maxDamage, criticalDamage * damagePercent / 100);

    if (oldMaxHp > 0)
    {
        hp = std::max(1, hp * maxHp / oldMaxHp);
    }

    if (hp > maxHp) hp = maxHp;
}

int Entity::attack(Random& random, bool& dodged, bool& critical, int damageBonus)
{
    int resultat = random.rollD20();

    if (precisionBoostTurns > 0 && precisionRollBonus > 0)
    {
        resultat = std::min(20, resultat + precisionRollBonus);
    }

    dodged = false;
    critical = false;

    if (shockTurns > 0 && random.between(1, 100) <= 18)
    {
        dodged = true;
        MessageScreen::show(
            "CHOC ÉLECTRIQUE",
            "combat.status.shock.attack_failed",
            {name + " est perturbé par le choc électrique et rate son geste."},
            false
        );
        return 0;
    }

    int dodgeThreshold = 3;
    int normalHitThreshold = CombatClassSystem::getClassCriticalRollThreshold(*this);
    int frostDamagePercent = 100;

    if (frostTurns > 0)
    {
        dodgeThreshold += 1;
        normalHitThreshold += 1;
        frostDamagePercent = 85;
        MessageScreen::show(
            "FROID",
            "combat.status.frost.slow_attack",
            {name + " attaque avec des mouvements ralentis par le froid."},
            false
        );
    }

    if (resultat <= dodgeThreshold)
    {
        dodged = true;
        return 0;
    }

    if (resultat <= normalHitThreshold)
    {
        int dealtDamage = stableNormalDamageRoll(random, minDamage, maxDamage) + damageBonus;
        if (frostDamagePercent < 100)
        {
            dealtDamage = std::max(1, dealtDamage * frostDamagePercent / 100);
        }
        if (weakeningTurns > 0 && weakeningDamagePenaltyPercent > 0)
        {
            dealtDamage = std::max(1, dealtDamage * (100 - weakeningDamagePenaltyPercent) / 100);
        }
        return applyPowerBoostToDamage(dealtDamage);
    }

    critical = true;
    int criticalResult = criticalDamage + damageBonus;
    if (frostDamagePercent < 100)
    {
        criticalResult = std::max(1, criticalResult * frostDamagePercent / 100);
    }
    if (weakeningTurns > 0 && weakeningDamagePenaltyPercent > 0)
    {
        criticalResult = std::max(1, criticalResult * (100 - weakeningDamagePenaltyPercent) / 100);
    }
    return applyPowerBoostToDamage(criticalResult);
}

// EN: useHealingPotion declares or implements a focused behavior used by this module.
// FR: useHealingPotion déclare ou implémente un comportement précis utilisé par ce module.
bool Entity::useHealingPotion(int healAmount)
{
    if (healingPotionCount <= 0)
    {
        return false;
    }

    healingPotionCount--;
    heal(healAmount);

    return true;
}

// EN: consumeDamagePotion declares or implements a focused behavior used by this module.
// FR: consumeDamagePotion déclare ou implémente un comportement précis utilisé par ce module.
bool Entity::consumeDamagePotion()
{
    if (damagePotionCount <= 0)
    {
        return false;
    }

    damagePotionCount--;
    return true;
}

// EN: applyClass declares or implements a focused behavior used by this module.
// FR: applyClass déclare ou implémente un comportement précis utilisé par ce module.
void Entity::applyClass(const PlayerClass& newClass)
{
    type = newClass.getName();

    maxHp = newClass.getMaxHp();
    hp = maxHp;

    minDamage = newClass.getMinDamage();
    maxDamage = newClass.getMaxDamage();
    criticalDamage = newClass.getCriticalDamage();

    healingPotionCount = newClass.getHealingPotionCount();
    damagePotionCount = newClass.getDamagePotionCount();
}

void Entity::restoreClassState(const PlayerClass& baseClass, int currentHp)
{
    type = baseClass.getName();

    maxHp = baseClass.getMaxHp();
    minDamage = baseClass.getMinDamage();
    maxDamage = baseClass.getMaxDamage();
    criticalDamage = baseClass.getCriticalDamage();

    healingPotionCount = baseClass.getHealingPotionCount();
    damagePotionCount = baseClass.getDamagePotionCount();

    if (currentHp < 0)
    {
        currentHp = 0;
    }

    hp = currentHp;

    if (hp > maxHp)
    {
        hp = maxHp;
    }
}

// EN: areStatsVisible declares or implements a focused behavior used by this module.
// FR: areStatsVisible déclare ou implémente un comportement précis utilisé par ce module.
bool Entity::areStatsVisible() const
{
    return true;
}

// EN: displayStats declares or implements a focused behavior used by this module.
// FR: displayStats déclare ou implémente un comportement précis utilisé par ce module.
void Entity::displayStats() const
{
    std::vector<std::string> lines;
    lines.push_back(name);
    lines.push_back("Type : " + type);
    lines.push_back("PV : " + std::to_string(hp) + "/" + std::to_string(maxHp));
    lines.push_back("Dégâts min : " + std::to_string(minDamage));
    lines.push_back("Dégâts max : " + std::to_string(maxDamage));
    lines.push_back("Dégâts crit : " + std::to_string(criticalDamage));
    lines.push_back("Potions de soin : " + std::to_string(healingPotionCount));
    lines.push_back("Potions de dégâts : " + std::to_string(damagePotionCount));

    if (hasActiveCombatStatus())
    {
        lines.push_back("États actifs :");
        if (burningTurns > 0) lines.push_back("- Brûlure : " + std::to_string(burningTurns) + " tour(s)");
        if (poisonTurns > 0) lines.push_back("- Poison : " + std::to_string(poisonTurns) + " tour(s)");
        if (frostTurns > 0) lines.push_back("- Froid : " + std::to_string(frostTurns) + " tour(s)");
        if (shockTurns > 0) lines.push_back("- Choc : " + std::to_string(shockTurns) + " tour(s)");
        if (bleedingTurns > 0) lines.push_back("- Saignement : " + std::to_string(bleedingTurns) + " tour(s)");
        if (weakeningTurns > 0) lines.push_back("- Affaiblissement : " + std::to_string(weakeningTurns) + " tour(s)");
        if (vulnerabilityTurns > 0) lines.push_back("- Faille ouverte : " + std::to_string(vulnerabilityTurns) + " tour(s)");
        if (elementalWardTurns > 0) lines.push_back("- Voile élémentaire : " + std::to_string(elementalWardTurns) + " tour(s)");
        if (regenerationTurns > 0) lines.push_back("- Suture de mana : " + std::to_string(regenerationTurns) + " tour(s)");
    }

    MessageScreen::show("STATISTIQUES", "entity.stats", lines, false);
}
