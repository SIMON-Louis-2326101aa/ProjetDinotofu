// EN: BlessingSystem.cpp consolidates persistent blessings, blessing inventory, and lethal survival anomaly activation.
// FR: BlessingSystem.cpp regroupe les bénédictions persistantes, leur inventaire et l'activation de l'anomalie de survie létale.

#include "progression/blessing/Blessing.hpp"
#include "progression/blessing/BlessingInventory.hpp"
#include "progression/blessing/BlessingSystem.hpp"

#include "entity/Player.hpp"

#include <algorithm>

Blessing::Blessing()
    : id(""), name(""), description(""), survivalProtection(false)
{
}

Blessing::Blessing(
    const std::string& id,
    const std::string& name,
    const std::string& description,
    bool survivalProtection
)
    : id(id),
      name(name.empty() ? id : name),
      description(description),
      survivalProtection(survivalProtection)
{
}

const std::string& Blessing::getId() const
{
    return id;
}

const std::string& Blessing::getName() const
{
    return name;
}

const std::string& Blessing::getDescription() const
{
    return description;
}

bool Blessing::grantsLethalSurvival() const
{
    return survivalProtection;
}

bool Blessing::isValid() const
{
    return !id.empty();
}

const std::vector<Blessing>& BlessingInventory::getAll() const
{
    return blessings;
}

int BlessingInventory::count() const
{
    return static_cast<int>(blessings.size());
}

bool BlessingInventory::empty() const
{
    return blessings.empty();
}

bool BlessingInventory::contains(const std::string& blessingId) const
{
    for (const Blessing& blessing : blessings)
    {
        if (blessing.getId() == blessingId)
        {
            return true;
        }
    }
    return false;
}

bool BlessingInventory::hasLethalSurvivalProtection() const
{
    for (const Blessing& blessing : blessings)
    {
        if (blessing.grantsLethalSurvival())
        {
            return true;
        }
    }
    return false;
}

bool BlessingInventory::add(const Blessing& blessing)
{
    if (!blessing.isValid() || contains(blessing.getId()))
    {
        return false;
    }
    blessings.push_back(blessing);
    return true;
}

void BlessingInventory::clear()
{
    blessings.clear();
}

void BlessingInventory::setLoaded(const std::vector<Blessing>& loadedBlessings)
{
    blessings.clear();
    for (const Blessing& blessing : loadedBlessings)
    {
        add(blessing);
    }
}

bool BlessingSystem::tryTriggerLethalSurvival(Player& player)
{
    if (!player.isDead() || !player.canReceiveBlessings() || !player.hasLethalSurvivalBlessing())
    {
        return false;
    }

    player.consumeAllBlessings();
    player.grantTitle("L'au-delà était complet");
    player.unequipWeapon();
    player.unequipArmor();
    player.getInventory().clearAll();

    player.reviveWithHealthPercentage(1);
    if (player.getHp() > 1)
    {
        player.takeDamage(player.getHp() - 1);
    }
    if (player.getHp() <= 0)
    {
        player.heal(1);
    }

    PlayerCurse scar;
    scar.id = "lethal_survival_scar";
    scar.name = "Marque de survie interdite";
    scar.severity = "Irréversible";
    scar.origin = "Toutes les bénédictions ont été consumées pour repousser une mort définitive.";
    scar.description = "Le personnage ne peut plus jamais recevoir de bénédiction et reçoit seulement 95 % des soins normaux.";
    scar.removalHint = "Aucune église, aucun boss et aucun objet connu ne peut retirer cette marque.";
    scar.symptomCategories = "health,spirit,corruption";
    scar.discoveredSymptomCategories = "health,spirit,corruption";
    scar.excludedSymptomCategories = "";
    scar.diagnosisLevel = 3;
    scar.appliedAtDay = player.getWorldDaysElapsed();
    scar.expiresAtDay = -1;
    scar.exorcismProgress = 0;
    scar.exorcismRequiredVisits = 0;
    scar.curseLevel = 1;
    scar.maxCurseLevel = 1;
    scar.evolvesOverTime = false;
    scar.escalationIntervalDays = 0;
    scar.nextEscalationDay = -1;
    scar.churchRemovalMaxLevel = 0;
    scar.becomesSpecialRemovalWhenTooHigh = false;
    scar.highLevelRemovalHint = "Impossible à retirer.";
    scar.removableByChurch = false;
    scar.bossIdRequiredToBreak = 0;
    scar.lifeLong = true;

    player.addOrRefreshCurse(scar);
    player.setHealingReceivedPercent(95);
    return !player.isDead();
}
