// EN: Boss unlock/defeat registry, rare boss discoveries, equipment seal, boss aftermath (Zelef/Grinka), and World Gaze penalty.
// FR: Registre des boss débloqués/vaincus, découvertes rares, sceau d'équipement, conséquences de boss (Zelef/Grinka) et Regard du monde.

#include "entity/Player.hpp"
#include "combat/system/CombatClassSystem.hpp"
#include "interface/menu/common/MessageScreen.hpp"
#include "item/armor/ArmorCatalog.hpp"
#include "item/weapon/WeaponCatalog.hpp"

#include <algorithm>
#include <random>
#include <string>
#include <vector>

const std::vector<int>& Player::getUnlockedBossIds() const
{
    return unlockedBossIds;
}

const std::vector<int>& Player::getRecentBossIds() const
{
    return recentBossIds;
}

int Player::getRecentBossCooldownExpiresAtDay() const
{
    return recentBossCooldownExpiresAtDay;
}

int Player::getRareBossDiscoveryCooldownExpiresAtDay() const
{
    return rareBossDiscoveryCooldownExpiresAtDay;
}

bool Player::canUseRareBossDiscovery() const
{
    return rareBossDiscoveryCooldownExpiresAtDay < 0
        || worldDaysElapsed >= rareBossDiscoveryCooldownExpiresAtDay;
}

const std::vector<std::string>& Player::getRecentCombatEquipmentUsage() const
{
    return recentCombatEquipmentUsage;
}

void Player::recordCurrentEquipmentUsage()
{
    std::string label;

    if (hasEquippedWeapon())
    {
        label += "Arme:" + getEquippedWeapon().getName();
    }

    if (hasEquippedArmor())
    {
        if (!label.empty())
        {
            label += " | ";
        }
        label += "Armure:" + getEquippedArmor().getName();
    }

    if (label.empty())
    {
        label = "Aucun équipement majeur";
    }

    recentCombatEquipmentUsage.push_back(label);

    while (recentCombatEquipmentUsage.size() > 10)
    {
        recentCombatEquipmentUsage.erase(recentCombatEquipmentUsage.begin());
    }
}

void Player::setLoadedRecentCombatEquipmentUsage(const std::vector<std::string>& usage)
{
    recentCombatEquipmentUsage.clear();

    std::size_t start = usage.size() > 10 ? usage.size() - 10 : 0;
    for (std::size_t i = start; i < usage.size(); ++i)
    {
        if (!usage[i].empty())
        {
            recentCombatEquipmentUsage.push_back(usage[i]);
        }
    }
}

bool Player::hasBossEquipmentSeal() const
{
    return bossEquipmentSealActive;
}

std::string Player::getBossEquipmentSealReason() const
{
    return bossEquipmentSealReason;
}

void Player::activateBossEquipmentSeal(const std::string& reason)
{
    bossEquipmentSealActive = true;
    bossEquipmentSealReason = reason;
}

void Player::clearBossEquipmentSeal()
{
    bossEquipmentSealActive = false;
    bossEquipmentSealReason = "";
}

bool Player::isBossUnlocked(int bossId) const
{
    for (int id : unlockedBossIds)
    {
        if (id == bossId)
        {
            return true;
        }
    }

    return false;
}

bool Player::unlockBoss(int bossId)
{
    if (bossId <= 0 || bossId > 36 || isBossUnlocked(bossId))
    {
        return false;
    }

    unlockedBossIds.push_back(bossId);
    std::sort(unlockedBossIds.begin(), unlockedBossIds.end());
    return true;
}

bool Player::isBossRecentlyDefeated(int bossId) const
{
    if (recentBossCooldownExpiresAtDay >= 0 && worldDaysElapsed >= recentBossCooldownExpiresAtDay)
    {
        return false;
    }

    for (int id : recentBossIds)
    {
        if (id == bossId)
        {
            return true;
        }
    }

    return false;
}

bool Player::isBossDefeated(int bossId) const
{
    return std::find(defeatedBossIds.begin(), defeatedBossIds.end(), bossId) != defeatedBossIds.end();
}

const std::vector<int>& Player::getDefeatedBossIds() const
{
    return defeatedBossIds;
}

bool hasDefeatedEveryBossExceptFinalInternal(const std::vector<int>& defeatedIds, int finalBossId)
{
    const int maximumBossId = 36;

    for (int id = 1; id <= maximumBossId; ++id)
    {
        if (id == finalBossId)
        {
            continue;
        }

        if (std::find(defeatedIds.begin(), defeatedIds.end(), id) == defeatedIds.end())
        {
            return false;
        }
    }

    return true;
}

std::vector<int> Player::getAvailableBossIds() const
{
    std::vector<int> available;

    for (int id : unlockedBossIds)
    {
        if (!isBossRecentlyDefeated(id))
        {
            available.push_back(id);
        }
    }

    if (available.empty())
    {
        return unlockedBossIds;
    }

    return available;
}

bool Player::unlockNextBossVariation()
{
    // FireFlight is not a normal ordered reveal. The final entry opens only when every
    // other required boss is genuinely defeated.
    if (!isBossUnlocked(27) && hasDefeatedEveryBossExceptFinalInternal(defeatedBossIds, 27))
    {
        unlockedBossIds.push_back(27);
        std::sort(unlockedBossIds.begin(), unlockedBossIds.end());
        return true;
    }

    // Internal progression order. It is never exposed as a complete list to the player.
    // One unique victory normally advances one position. If that position was already
    // defeated through story/coop, the registry may look only three entries farther.
    const std::vector<int> progressionOrder = {
        4, 5, 6,
        7, 8, 9,
        10, 12,
        13, 14, 15,
        16, 17, 18,
        19, 20, 21,
        22, 24, 25,
        28, 29, 31,
        32, 33, 34, 35,
        23,
        30,
        11,
        26,
        36,
        27
    };

    const int uniqueVictoryCount = static_cast<int>(defeatedBossIds.size());
    if (uniqueVictoryCount <= 0)
    {
        return false;
    }

    const std::size_t expectedIndex = static_cast<std::size_t>(uniqueVictoryCount - 1);
    if (expectedIndex >= progressionOrder.size())
    {
        return false;
    }

    constexpr std::size_t maximumForwardSkip = 3;
    const std::size_t lastIndex = std::min(progressionOrder.size() - 1, expectedIndex + maximumForwardSkip);

    for (std::size_t index = expectedIndex; index <= lastIndex; ++index)
    {
        const int nextId = progressionOrder[index];

        // Only an entry already defeated can be skipped. An already known but undefeated
        // entry is still the current target, so no farther information is revealed.
        if (isBossDefeated(nextId))
        {
            continue;
        }
        if (isBossUnlocked(nextId))
        {
            return false;
        }

        // FireFlight remains outside normal progression. Its entry only stabilizes after
        // every other required boss has genuinely been defeated.
        if (nextId == 27 && !hasDefeatedEveryBossExceptFinalInternal(defeatedBossIds, 27))
        {
            return false;
        }

        unlockedBossIds.push_back(nextId);
        std::sort(unlockedBossIds.begin(), unlockedBossIds.end());
        return true;
    }

    // More than three already-defeated entries separate the player from the next unknown
    // presence: this victory gives no additional location or registry information.
    return false;
}

bool Player::unlockNextBossVariationFromRareDiscovery(const std::string& location, int cooldownDays)
{
    if (!canUseRareBossDiscovery())
    {
        return false;
    }

    // The final FireFlight condition can never be consumed by an exploration clue.
    if (hasDefeatedEveryBossExceptFinalInternal(defeatedBossIds, 27))
    {
        return false;
    }

    const std::vector<int> previouslyUnlocked = unlockedBossIds;
    if (!unlockNextBossVariation())
    {
        return false;
    }

    int newlyUnlockedBossId = 0;
    for (int id : unlockedBossIds)
    {
        if (std::find(previouslyUnlocked.begin(), previouslyUnlocked.end(), id) == previouslyUnlocked.end())
        {
            newlyUnlockedBossId = id;
            break;
        }
    }

    if (newlyUnlockedBossId > 0)
    {
        if (bossDiscoveryLocations.size() <= static_cast<std::size_t>(newlyUnlockedBossId))
        {
            bossDiscoveryLocations.resize(static_cast<std::size_t>(newlyUnlockedBossId) + 1);
        }
        bossDiscoveryLocations[static_cast<std::size_t>(newlyUnlockedBossId)] = location.empty()
            ? "Zone non précisée"
            : location;
    }

    rareBossDiscoveryCooldownExpiresAtDay = worldDaysElapsed + std::max(1, cooldownDays);
    return true;
}

std::string Player::getBossDiscoveryLocation(int bossId) const
{
    if (bossId <= 0 || static_cast<std::size_t>(bossId) >= bossDiscoveryLocations.size())
    {
        return "";
    }
    return bossDiscoveryLocations[static_cast<std::size_t>(bossId)];
}

const std::vector<std::string>& Player::getBossDiscoveryLocations() const
{
    return bossDiscoveryLocations;
}

void Player::setLoadedBossDiscoveryLocations(const std::vector<std::string>& locations)
{
    bossDiscoveryLocations.assign(37, "");
    const std::size_t limit = std::min<std::size_t>(bossDiscoveryLocations.size(), locations.size());
    for (std::size_t index = 1; index < limit; ++index)
    {
        bossDiscoveryLocations[index] = locations[index];
    }
}


bool Player::recordBossVictoryInRegistry(int bossId)
{
    if (bossId <= 0)
    {
        return false;
    }

    const bool firstVictory = !isBossDefeated(bossId);
    if (firstVictory)
    {
        // A boss reached through story, coop or an exceptional route must remain visible
        // in the registry after the victory, even if its entry was not unlocked normally.
        unlockBoss(bossId);
        defeatedBossIds.push_back(bossId);
        std::sort(defeatedBossIds.begin(), defeatedBossIds.end());
    }

    recentBossIds.push_back(bossId);

    while (recentBossIds.size() > 2)
    {
        recentBossIds.erase(recentBossIds.begin());
    }

    recentBossCooldownExpiresAtDay = worldDaysElapsed + 3;

    // Repeating an already defeated boss can still give rewards and clear its curse,
    // but it must never reveal another registry entry.
    if (!firstVictory)
    {
        return false;
    }

    return unlockNextBossVariation();
}

void Player::setLoadedBossRegistry(const std::vector<int>& unlockedIds, const std::vector<int>& recentIds, const std::vector<int>& defeatedIds, int recentCooldownExpiresAtDay, int rareDiscoveryCooldownExpiresAtDay)
{
    unlockedBossIds.clear();

    if (unlockedIds.empty())
    {
        unlockedBossIds = {1, 2, 3};
    }
    else
    {
        for (int id : unlockedIds)
        {
            if (id > 0 && !isBossUnlocked(id))
            {
                unlockedBossIds.push_back(id);
            }
        }
    }

    for (int baseId = 1; baseId <= 3; ++baseId)
    {
        if (!isBossUnlocked(baseId))
        {
            unlockedBossIds.push_back(baseId);
        }
    }

    recentBossIds.clear();

    for (int id : recentIds)
    {
        if (id > 0 && isBossUnlocked(id))
        {
            recentBossIds.push_back(id);
        }
    }

    while (recentBossIds.size() > 2)
    {
        recentBossIds.erase(recentBossIds.begin());
    }

    defeatedBossIds.clear();
    for (int id : defeatedIds)
    {
        if (id > 0 && !isBossDefeated(id))
        {
            defeatedBossIds.push_back(id);
            if (!isBossUnlocked(id))
            {
                unlockedBossIds.push_back(id);
            }
        }
    }
    std::sort(unlockedBossIds.begin(), unlockedBossIds.end());
    std::sort(defeatedBossIds.begin(), defeatedBossIds.end());

    this->recentBossCooldownExpiresAtDay = recentCooldownExpiresAtDay;
    this->rareBossDiscoveryCooldownExpiresAtDay = rareDiscoveryCooldownExpiresAtDay;
}


bool Player::hasZelefCorrosionPresent() const
{
    return zelefCorrosionPresent;
}

int Player::getZelefMaxHpStolen() const
{
    return zelefMaxHpStolen;
}

bool Player::hasGrinkaBossTheftPresent() const
{
    return grinkaBossTheftPresent;
}

int Player::getGrinkaStolenGold() const
{
    return grinkaStolenGold;
}

bool Player::hasGrinkaStolenWeapon() const
{
    return grinkaHasStolenWeapon;
}

bool Player::hasGrinkaStolenArmor() const
{
    return grinkaHasStolenArmor;
}

Weapon Player::getGrinkaStolenWeapon() const
{
    return grinkaStolenWeapon;
}

Armor Player::getGrinkaStolenArmor() const
{
    return grinkaStolenArmor;
}

void Player::recordZelefCorrosionLoss(int maxHpLoss)
{
    if (maxHpLoss <= 0)
    {
        return;
    }

    zelefCorrosionPresent = true;
    zelefMaxHpStolen += maxHpLoss;
}

void Player::restoreZelefCorrosionLoss()
{
    if (!zelefCorrosionPresent || zelefMaxHpStolen <= 0)
    {
        zelefCorrosionPresent = false;
        zelefMaxHpStolen = 0;
        return;
    }

    maxHp += zelefMaxHpStolen;
    hp += zelefMaxHpStolen;
    zelefCorrosionPresent = false;
    zelefMaxHpStolen = 0;
}

void Player::recordGrinkaGoldTheft(int goldAmount)
{
    if (goldAmount <= 0)
    {
        return;
    }

    grinkaBossTheftPresent = true;
    grinkaStolenGold += goldAmount;
}

void Player::recordGrinkaStolenWeapon(const Weapon& weapon)
{
    grinkaBossTheftPresent = true;
    grinkaHasStolenWeapon = true;
    grinkaStolenWeapon = weapon;
    grinkaStolenWeapon.setPersonalRecoveryItem(true);
    grinkaStolenWeapon.setRecoveryPriority(100);
}

void Player::recordGrinkaStolenArmor(const Armor& armor)
{
    grinkaBossTheftPresent = true;
    grinkaHasStolenArmor = true;
    grinkaStolenArmor = armor;
    grinkaStolenArmor.setPersonalRecoveryItem(true);
    grinkaStolenArmor.setRecoveryPriority(100);
}

int Player::recoverGrinkaStolenGold()
{
    if (grinkaStolenGold <= 0)
    {
        return 0;
    }

    const int recovered = grinkaStolenGold;
    inventory.earnEconomyUnits(recovered);
    refreshCurrencyTitles();
    grinkaStolenGold = 0;
    grinkaBossTheftPresent = grinkaHasStolenWeapon || grinkaHasStolenArmor;
    return recovered;
}

bool Player::recoverGrinkaStolenWeapon()
{
    if (!grinkaHasStolenWeapon)
    {
        return false;
    }

    inventory.addWeapon(grinkaStolenWeapon);
    grinkaStolenWeapon = Weapon();
    grinkaHasStolenWeapon = false;
    grinkaBossTheftPresent = grinkaStolenGold > 0 || grinkaHasStolenArmor;
    return true;
}

bool Player::recoverGrinkaStolenArmor()
{
    if (!grinkaHasStolenArmor)
    {
        return false;
    }

    inventory.addArmor(grinkaStolenArmor);
    grinkaStolenArmor = Armor();
    grinkaHasStolenArmor = false;
    grinkaBossTheftPresent = grinkaStolenGold > 0 || grinkaHasStolenWeapon;
    return true;
}

void Player::restoreGrinkaBossTheft()
{
    if (!grinkaBossTheftPresent)
    {
        return;
    }

    recoverGrinkaStolenWeapon();
    recoverGrinkaStolenArmor();
    recoverGrinkaStolenGold();

    grinkaBossTheftPresent = false;
}

void Player::setLoadedBossConsequences(
    bool zelefCorrosion,
    int zelefMaxHpLoss,
    bool grinkaTheft,
    int grinkaGoldLoss,
    bool hasStolenWeapon,
    const Weapon& stolenWeapon,
    bool hasStolenArmor,
    const Armor& stolenArmor
)
{
    zelefCorrosionPresent = zelefCorrosion;
    zelefMaxHpStolen = zelefMaxHpLoss < 0 ? 0 : zelefMaxHpLoss;

    grinkaBossTheftPresent = grinkaTheft;
    grinkaStolenGold = grinkaGoldLoss < 0 ? 0 : grinkaGoldLoss;
    grinkaHasStolenWeapon = hasStolenWeapon;
    grinkaStolenWeapon = stolenWeapon;
    grinkaHasStolenArmor = hasStolenArmor;
    grinkaStolenArmor = stolenArmor;
}


int Player::getLethalCheatAttemptCount() const
{
    return lethalCheatAttemptCount;
}

int Player::getWorldGazeCombatsRemaining() const
{
    return worldGazeCombatsRemaining;
}

int Player::getWorldGazeMaxHpPenalty() const
{
    return worldGazeMaxHpPenalty;
}

bool Player::hasWorldGazePenalty() const
{
    return worldGazeCombatsRemaining > 0 || worldGazeMaxHpPenalty > 0;
}

void Player::setLethalCheatPenaltyState(int attempts, int remainingCombats, int maxHpPenalty)
{
    lethalCheatAttemptCount = attempts < 0 ? 0 : attempts;
    worldGazeCombatsRemaining = remainingCombats < 0 ? 0 : remainingCombats;
    worldGazeMaxHpPenalty = maxHpPenalty < 0 ? 0 : maxHpPenalty;
}

void Player::applyLethalCheatAttemptPenalty()
{
    lethalCheatAttemptCount++;

    int directDamage = hp / 2;
    if (directDamage < 1 && hp > 1)
    {
        directDamage = 1;
    }
    hp -= directDamage;
    if (hp < 1)
    {
        hp = 1;
    }

    const long long currentCopper = inventory.getTotalCopper();
    const long long copperLoss = currentCopper / 4;
    inventory.spendCopper(copperLoss);

    if (worldGazeMaxHpPenalty > 0)
    {
        applyFlatStatBonus(worldGazeMaxHpPenalty, 0, 0, 0);
        worldGazeMaxHpPenalty = 0;
    }

    int maxHpLoss = maxHp * 15 / 100;
    if (maxHpLoss < 1)
    {
        maxHpLoss = 1;
    }

    reduceMaxHp(maxHpLoss);
    worldGazeMaxHpPenalty = maxHpLoss;
    worldGazeCombatsRemaining = 3;
}

void Player::reduceWorldGazeDurationAfterCombat()
{
    if (worldGazeCombatsRemaining <= 0)
    {
        return;
    }

    worldGazeCombatsRemaining--;

    if (worldGazeCombatsRemaining == 0 && worldGazeMaxHpPenalty > 0)
    {
        applyFlatStatBonus(worldGazeMaxHpPenalty, 0, 0, 0);
        worldGazeMaxHpPenalty = 0;
        MessageScreen::show(
            "REGARD DU MONDE",
            "player.world_gaze.removed",
            {"Le Regard du monde se retire. Tes PV maximum reviennent à leur état précédent."},
            false
        );
    }
}

