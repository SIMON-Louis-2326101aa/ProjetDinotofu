// EN: EnemyCombatQueue.cpp briefly defines this Dinotofu module and its responsibilities.
// FR: EnemyCombatQueue.cpp résume brièvement ce module de Dinotofu et ses responsabilités.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#include "combat/EnemyCombatQueue.hpp"
#include "combat/flavor/MonsterFlavorCatalog.hpp"

#include "interface/menu/common/MessageScreen.hpp"

#include "core/Random.hpp"

#include <algorithm>
#include <sstream>

// EN: EnemyCombatQueue declares or implements a focused behavior used by this module.
// FR: EnemyCombatQueue déclare ou implémente un comportement précis utilisé par ce module.
EnemyCombatQueue::EnemyCombatQueue()
    : frontLineInitialized(false),
      nextCombatInstanceId(1),
      reinforcementCallCount(0),
      brokeEliteLeaderAura(false)
{
}

bool EnemyCombatQueue::didBreakEliteLeaderAura() const
{
    return brokeEliteLeaderAura;
}

// EN: addWaitingEnemy declares or implements a focused behavior used by this module.
// FR: addWaitingEnemy déclare ou implémente un comportement précis utilisé par ce module.
void EnemyCombatQueue::recordReinforcementCall()
{
    ++reinforcementCallCount;
}

int EnemyCombatQueue::getReinforcementCallCount() const
{
    return reinforcementCallCount;
}

void EnemyCombatQueue::addWaitingEnemy(const Monster& monster)
{
    Monster queued = monster;
    assignCombatInstanceId(queued);
    if (queued.wasSpawnedByReinforcementCall())
    {
        queued.setReinforcementSpawnGroupSize(getActiveEnemyCount() + getWaitingEnemyCount() + 1);
    }
    waitingEnemies.push_back(queued);
}

// EN: initializeFrontLine declares or implements a focused behavior used by this module.
// FR: initializeFrontLine déclare ou implémente un comportement précis utilisé par ce module.
void EnemyCombatQueue::initializeFrontLine(bool silent)
{
    while (canAddActiveEnemy() && !waitingEnemies.empty())
    {
        bringNextEnemyIn(false, silent);
    }
    frontLineInitialized = true;
    synchronizeEliteLeaderAuras(!silent);
}

// EN: hasEnemiesLeft declares or implements a focused behavior used by this module.
// FR: hasEnemiesLeft déclare ou implémente un comportement précis utilisé par ce module.
bool EnemyCombatQueue::hasEnemiesLeft() const
{
    return !activeEnemies.empty() || !waitingEnemies.empty();
}

// EN: hasActiveEnemies declares or implements a focused behavior used by this module.
// FR: hasActiveEnemies déclare ou implémente un comportement précis utilisé par ce module.
bool EnemyCombatQueue::hasActiveEnemies() const
{
    return !activeEnemies.empty();
}

// EN: hasWaitingEnemies declares or implements a focused behavior used by this module.
// FR: hasWaitingEnemies déclare ou implémente un comportement précis utilisé par ce module.
bool EnemyCombatQueue::hasWaitingEnemies() const
{
    return !waitingEnemies.empty();
}

// EN: getActiveEnemyCount declares or implements a focused behavior used by this module.
// FR: getActiveEnemyCount déclare ou implémente un comportement précis utilisé par ce module.
int EnemyCombatQueue::getActiveEnemyCount() const
{
    return static_cast<int>(activeEnemies.size());
}

// EN: getWaitingEnemyCount declares or implements a focused behavior used by this module.
// FR: getWaitingEnemyCount déclare ou implémente un comportement précis utilisé par ce module.
int EnemyCombatQueue::getWaitingEnemyCount() const
{
    return static_cast<int>(waitingEnemies.size());
}

// EN: getTotalRemainingEnemyCount declares or implements a focused behavior used by this module.
// FR: getTotalRemainingEnemyCount déclare ou implémente un comportement précis utilisé par ce module.
int EnemyCombatQueue::getTotalRemainingEnemyCount() const
{
    return getActiveEnemyCount() + getWaitingEnemyCount();
}

// EN: getDefeatedEnemyCount declares or implements a focused behavior used by this module.
// FR: getDefeatedEnemyCount déclare ou implémente un comportement précis utilisé par ce module.
int EnemyCombatQueue::getDefeatedEnemyCount() const
{
    return static_cast<int>(defeatedEnemies.size());
}

// EN: getEscapedEnemyCount declares or implements a focused behavior used by this module.
// FR: getEscapedEnemyCount déclare ou implémente un comportement précis utilisé par ce module.
int EnemyCombatQueue::getEscapedEnemyCount() const
{
    return static_cast<int>(escapedEnemies.size());
}

int EnemyCombatQueue::getSurrenderedEnemyCount() const
{
    return static_cast<int>(surrenderedEnemies.size());
}

// EN: getDamagedAliveEnemyCount declares or implements a focused behavior used by this module.
// FR: getDamagedAliveEnemyCount déclare ou implémente un comportement précis utilisé par ce module.
int EnemyCombatQueue::getDamagedAliveEnemyCount() const
{
    int total = 0;

    for (const Monster& monster : activeEnemies)
    {
        if (isDamagedAndAlive(monster))
        {
            ++total;
        }
    }

    return total;
}

// EN: isActiveIndexValid declares or implements a focused behavior used by this module.
// FR: isActiveIndexValid déclare ou implémente un comportement précis utilisé par ce module.
bool EnemyCombatQueue::isActiveIndexValid(int index) const
{
    return index >= 0 && index < getActiveEnemyCount();
}

// EN: getActiveEnemy declares or implements a focused behavior used by this module.
// FR: getActiveEnemy déclare ou implémente un comportement précis utilisé par ce module.
Monster& EnemyCombatQueue::getActiveEnemy(int index)
{
    return activeEnemies[index];
}

// EN: getActiveEnemy declares or implements a focused behavior used by this module.
// FR: getActiveEnemy déclare ou implémente un comportement précis utilisé par ce module.
const Monster& EnemyCombatQueue::getActiveEnemy(int index) const
{
    return activeEnemies[index];
}

// EN: getWaitingEnemy declares or implements a focused behavior used by this module.
// FR: getWaitingEnemy déclare ou implémente un comportement précis utilisé par ce module.
const Monster& EnemyCombatQueue::getWaitingEnemy(int index) const
{
    return waitingEnemies[index];
}

int EnemyCombatQueue::damageWaitingEnemy(int index, int damage)
{
    if (index < 0 || index >= static_cast<int>(waitingEnemies.size()) || damage <= 0)
    {
        return 0;
    }

    Monster& target = waitingEnemies[static_cast<std::size_t>(index)];
    const int before = target.getHp();
    target.takeDamage(damage);
    const int effective = std::max(0, before - target.getHp());
    if (target.isDead())
    {
        defeatedEnemies.push_back(target);
        waitingEnemies.erase(waitingEnemies.begin() + index);
    }
    return effective;
}

int EnemyCombatQueue::healWaitingEnemy(int index, int healing)
{
    if (index < 0 || index >= static_cast<int>(waitingEnemies.size()) || healing <= 0)
    {
        return 0;
    }

    Monster& target = waitingEnemies[static_cast<std::size_t>(index)];
    const int before = target.getHp();
    target.heal(healing);
    return std::max(0, target.getHp() - before);
}

// EN: getDefeatedEnemy declares or implements a focused behavior used by this module.
// FR: getDefeatedEnemy déclare ou implémente un comportement précis utilisé par ce module.
const Monster& EnemyCombatQueue::getDefeatedEnemy(int index) const
{
    return defeatedEnemies[index];
}

// EN: getEscapedEnemy declares or implements a focused behavior used by this module.
// FR: getEscapedEnemy déclare ou implémente un comportement précis utilisé par ce module.
const Monster& EnemyCombatQueue::getEscapedEnemy(int index) const
{
    return escapedEnemies[index];
}

const Monster& EnemyCombatQueue::getSurrenderedEnemy(int index) const
{
    return surrenderedEnemies[index];
}

// EN: getDamagedAliveEnemy declares or implements a focused behavior used by this module.
// FR: getDamagedAliveEnemy déclare ou implémente un comportement précis utilisé par ce module.
const Monster& EnemyCombatQueue::getDamagedAliveEnemy(int index) const
{
    int found = 0;

    for (const Monster& monster : activeEnemies)
    {
        if (isDamagedAndAlive(monster))
        {
            if (found == index)
            {
                return monster;
            }

            ++found;
        }
    }

    return activeEnemies.front();
}

// EN: removeActiveEnemy declares or implements a focused behavior used by this module.
// FR: removeActiveEnemy déclare ou implémente un comportement précis utilisé par ce module.
void EnemyCombatQueue::removeActiveEnemy(int index)
{
    if (!isActiveIndexValid(index))
    {
        return;
    }

    Monster removedEnemy = activeEnemies[index];
    const bool defeated = removedEnemy.isDead();

    if (defeated)
    {
        defeatedEnemies.push_back(removedEnemy);
    }

    activeEnemies.erase(activeEnemies.begin() + index);

    if (defeated && removedEnemy.doesSplitOnDeath())
    {
        Random random;
        const int childCount = random.between(
            removedEnemy.getSplitMinCount(),
            removedEnemy.getSplitMaxCount()
        );

        std::vector<Monster> children;
        children.reserve(static_cast<std::size_t>(childCount));
        for (int childIndex = 1; childIndex <= childCount; ++childIndex)
        {
            Monster child = removedEnemy.createSplitChild(childIndex);
            assignCombatInstanceId(child);
            children.push_back(child);
        }

        waitingEnemies.insert(waitingEnemies.begin(), children.begin(), children.end());

        const bool invocationStage = removedEnemy.splitChildrenWillBeInvocations();
        MessageScreen::show(
            invocationStage ? "ÂMES GÉLATINEUSES" : "DIVISION GÉLATINEUSE",
            invocationStage ? "combat.wave.slime_soul_split" : "combat.wave.slime_split",
            {
                removedEnemy.getName() + " s'écrase au sol sans réellement disparaître.",
                invocationStage
                    ? "Son dernier noyau libère " + std::to_string(childCount) + " Âmes de slime comptées comme des invocations."
                    : "Sa masse se déchire et libère " + std::to_string(childCount) + " sous-formes gélatineuses.",
                invocationStage
                    ? "Ces présences sont faibles, mais elles prolongent encore le combat."
                    : "Chaque sous-forme peut encore cacher un étage de division."
            },
            false
        );
    }

    while (canAddActiveEnemy() && !waitingEnemies.empty())
    {
        bringNextEnemyIn(true);
    }
}

// EN: removeActiveEnemyAsEscaped declares or implements a focused behavior used by this module.
// FR: removeActiveEnemyAsEscaped déclare ou implémente un comportement précis utilisé par ce module.
void EnemyCombatQueue::removeActiveEnemyAsEscaped(int index)
{
    if (!isActiveIndexValid(index))
    {
        return;
    }

    escapedEnemies.push_back(activeEnemies[index]);
    activeEnemies.erase(activeEnemies.begin() + index);

    if (canAddActiveEnemy() && !waitingEnemies.empty())
    {
        bringNextEnemyIn(true);
    }
}

void EnemyCombatQueue::removeActiveEnemyAsSurrendered(int index)
{
    if (!isActiveIndexValid(index))
    {
        return;
    }

    surrenderedEnemies.push_back(activeEnemies[index]);
    activeEnemies.erase(activeEnemies.begin() + index);

    if (canAddActiveEnemy() && !waitingEnemies.empty())
    {
        bringNextEnemyIn(true);
    }
}

// EN: switchActiveEnemyWithWaiting rotates one active enemy with one waiting enemy without defeat/escape.
// FR: switchActiveEnemyWithWaiting échange un ennemi actif avec un ennemi en réserve sans défaite/fuite.
bool EnemyCombatQueue::switchActiveEnemyWithWaiting(int activeIndex, int waitingIndex)
{
    if (!isActiveIndexValid(activeIndex) || waitingIndex < 0 || waitingIndex >= getWaitingEnemyCount())
    {
        return false;
    }

    std::swap(activeEnemies[static_cast<std::size_t>(activeIndex)], waitingEnemies[static_cast<std::size_t>(waitingIndex)]);
    return true;
}

bool EnemyCombatQueue::moveActiveEnemyToFront(int activeIndex)
{
    if (!isActiveIndexValid(activeIndex))
    {
        return false;
    }
    if (activeIndex == 0)
    {
        return true;
    }

    Monster selected = activeEnemies[static_cast<std::size_t>(activeIndex)];
    activeEnemies.erase(activeEnemies.begin() + activeIndex);
    activeEnemies.insert(activeEnemies.begin(), selected);
    return true;
}

// EN: removeDeadAndReplace declares or implements a focused behavior used by this module.
// FR: removeDeadAndReplace déclare ou implémente un comportement précis utilisé par ce module.
void EnemyCombatQueue::synchronizeEliteLeaderAuras(bool announceChanges)
{
    std::vector<std::pair<Race, std::string>> activeLeaders;
    for (const Monster& m : activeEnemies)
    {
        if (!m.isDead() && m.isElite())
        {
            bool raceAlreadyListed = false;
            for (const auto& entry : activeLeaders)
            {
                if (entry.first == m.getRace())
                {
                    raceAlreadyListed = true;
                    break;
                }
            }
            if (!raceAlreadyListed)
            {
                activeLeaders.emplace_back(m.getRace(), m.getName());
            }
        }
    }

    std::vector<std::string> announcements;
    for (Monster& m : activeEnemies)
    {
        if (m.isDead() || m.isElite())
        {
            m.setEliteLeaderAura(false);
            continue;
        }

        const bool hadAura = m.hasEliteLeaderAura();
        const std::string previousLeader = m.getEliteLeaderAuraSource();
        std::string foundLeader;
        for (const auto& entry : activeLeaders)
        {
            if (entry.first == m.getRace())
            {
                foundLeader = entry.second;
                break;
            }
        }

        const bool hasNow = !foundLeader.empty();
        m.setEliteLeaderAura(hasNow, foundLeader);

        if (!hasNow && hadAura)
        {
            for (const Monster& fallen : defeatedEnemies)
            {
                if (fallen.isElite() && fallen.getRace() == m.getRace())
                {
                    brokeEliteLeaderAura = true;
                    break;
                }
            }
        }

        if (announceChanges && hasNow && !hadAura)
        {
            announcements.push_back(
                "Aura de meneur : guidé par " + foundLeader + ", " + m.getName()
                + " (" + m.getRaceText() + ") gagne +12% de dégâts et +10% de résistance."
            );
        }
        else if (announceChanges && !hasNow && hadAura)
        {
            announcements.push_back(
                "Rupture d'aura : " + previousLeader + " n'est plus là — " + m.getName()
                + " perd son bonus de meneur (+12% dégâts / +10% résistance)."
            );
        }
    }

    if (announceChanges && !announcements.empty())
    {
        MessageScreen::show("AURA DE MENEUR ÉLITE", "combat.wave.elite_leader_aura", announcements, false);
    }
}

void EnemyCombatQueue::removeDeadAndReplace()
{
    int i = 0;

    while (i < getActiveEnemyCount())
    {
        if (activeEnemies[i].isDead())
        {
            const std::string enemyName = activeEnemies[i].getName();

            MessageScreen::show(
                "LIGNE ENNEMIE",
                "combat.wave.enemy_removed",
                {
                    activeEnemies[i].doesSplitOnDeath()
                        ? enemyName + " s'affaisse et sa masse commence à se diviser. " + MonsterFlavorCatalog::buildDeathLine(activeEnemies[i])
                        : enemyName + " disparaît de la première ligne. " + MonsterFlavorCatalog::buildDeathLine(activeEnemies[i])
                },
                false
            );

            removeActiveEnemy(i);
            continue;
        }

        ++i;
    }

    synchronizeEliteLeaderAuras(true);
}

// EN: getActiveEnemyDisplayLines returns active enemies as reusable interface lines.
// FR: getActiveEnemyDisplayLines renvoie les ennemis actifs sous forme de lignes réutilisables par l'interface.
std::vector<std::string> EnemyCombatQueue::getActiveEnemyDisplayLines() const
{
    std::vector<std::string> lines;

    if (activeEnemies.empty())
    {
        lines.push_back("Aucun ennemi actif.");
        return lines;
    }

    for (int i = 0; i < static_cast<int>(activeEnemies.size()); ++i)
    {
        const Monster& monster = activeEnemies[i];
        std::ostringstream line;
        line << (i + 1)
             << " : "
             << monster.getName()
             << " | Niv. "
             << monster.getLevel()
             << " | "
             << monster.getHp()
             << "/"
             << monster.getMaxHp()
             << " PV";

        if (monster.isInvocation())
        {
            line << " | invocation ennemie";
        }
        else if (monster.isEvolved())
        {
            line << " | variation évoluée";
        }
        else if (monster.isElite())
        {
            line << " | élite";
        }

        if (monster.hasEliteLeaderAura())
        {
            line << " | aura meneur (+12% ATQ/+10% DEF)";
        }

        if (monster.isProvoking())
        {
            line << " | provocation";
        }

        if (monster.hasHealingThreat())
        {
            line << " | soigneur marqué";
        }

        if (monster.hasFlight())
        {
            line << " | Vol " << monster.getFlightTurns() << "t";
        }

        if (monster.hasIllusion())
        {
            line << " | illusions " << monster.getIllusionTurns() << "t";
        }

        if (monster.hasEntanglement())
        {
            line << " | entravé " << monster.getEntanglementTurns() << "t";
        }

        lines.push_back(line.str());
    }

    return lines;
}

// EN: getQueueSummaryLines returns wave information without forcing terminal rendering.
// FR: getQueueSummaryLines renvoie les informations de vague sans imposer le rendu terminal.
std::vector<std::string> EnemyCombatQueue::getQueueSummaryLines() const
{
    return {
        "Ennemis actifs : " + std::to_string(getActiveEnemyCount()),
        "Ennemis en attente : " + std::to_string(getWaitingEnemyCount()),
        "Ennemis blessés encore en vie : " + std::to_string(getDamagedAliveEnemyCount()),
        "Ennemis vaincus : " + std::to_string(getDefeatedEnemyCount()),
        "Ennemis en fuite : " + std::to_string(getEscapedEnemyCount()),
        "Ennemis rendus : " + std::to_string(getSurrenderedEnemyCount()),
        "Total restant : " + std::to_string(getTotalRemainingEnemyCount())
    };
}

// EN: displayActiveEnemies declares or implements a focused behavior used by this module.
// FR: displayActiveEnemies déclare ou implémente un comportement précis utilisé par ce module.
void EnemyCombatQueue::displayActiveEnemies() const
{
    MessageScreen::show(
        "ENNEMIS ACTIFS",
        "combat.wave.active_enemies",
        getActiveEnemyDisplayLines(),
        false
    );
}

// EN: displayQueueSummary declares or implements a focused behavior used by this module.
// FR: displayQueueSummary déclare ou implémente un comportement précis utilisé par ce module.
void EnemyCombatQueue::displayQueueSummary() const
{
    MessageScreen::show(
        "ÉTAT DE LA VAGUE",
        "combat.wave.summary",
        getQueueSummaryLines(),
        false
    );
}

// EN: canAddActiveEnemy declares or implements a focused behavior used by this module.
// FR: canAddActiveEnemy déclare ou implémente un comportement précis utilisé par ce module.
bool EnemyCombatQueue::canAddActiveEnemy() const
{
    return getActiveEnemyCount() < MAX_ACTIVE_ENEMIES;
}

// EN: bringNextEnemyIn declares or implements a focused behavior used by this module.
// FR: bringNextEnemyIn déclare ou implémente un comportement précis utilisé par ce module.
void EnemyCombatQueue::bringNextEnemyIn(bool delayedEntry, bool silent)
{
    if (waitingEnemies.empty())
    {
        return;
    }

    Monster next = waitingEnemies.front();
    waitingEnemies.erase(waitingEnemies.begin());

    if (delayedEntry && frontLineInitialized)
    {
        next.setReinforcementEntryCooldown(waitingEnemies.empty() ? 2 : 3);
        next.setReinforcementSpawnGroupSize(getActiveEnemyCount() + getWaitingEnemyCount() + 1);
    }

    activeEnemies.push_back(next);

    if (silent)
    {
        return;
    }

    std::string line = next.getName();

    if (next.isEvolved())
    {
        line += " [variation évoluée]";
    }

    line += " entre dans la première ligne.";

    MessageScreen::show(
        "RENFORT ENNEMI",
        "combat.wave.enemy_reinforcement",
        { line },
        false
    );
}

// EN: isDamagedAndAlive declares or implements a focused behavior used by this module.
// FR: isDamagedAndAlive déclare ou implémente un comportement précis utilisé par ce module.
void EnemyCombatQueue::assignCombatInstanceId(Monster& monster)
{
    monster.setCombatInstanceId("enemy_" + std::to_string(nextCombatInstanceId++));
}

bool EnemyCombatQueue::isDamagedAndAlive(const Monster& monster) const
{
    return !monster.isDead() && monster.getHp() < monster.getMaxHp();
}
