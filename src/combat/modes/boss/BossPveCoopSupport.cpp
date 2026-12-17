// EN: Cooperative boss battle helpers: party vitals, threat targeting, support potions, summon interception, and individual rewards.
// FR: Helpers de combat de boss coopératif : état du groupe, ciblage par menace, potions de soutien, interception par invocations et récompenses individuelles.

#include "combat/modes/boss/BossPveCoopSupport.hpp"
#include "combat/modes/boss/BossPveRulesAndConsequences.hpp"

#include "boss/BossCatalog.hpp"
#include "combat/group/CombatGroupBuilder.hpp"
#include "combat/summon/SummonCombatSystem.hpp"
#include "combat/system/CombatClassSystem.hpp"
#include "core/Console.hpp"
#include "interface/TerminalInterface.hpp"
#include "interface/menu/common/MessageScreen.hpp"
#include "interface/menu/common/PagedMenu.hpp"
#include "interface/menu/potions/CombatPotionUtils.hpp"
#include "interface/model/MenuScreen.hpp"

#include <algorithm>
#include <cstdint>
#include <numeric>
#include <sstream>
#include <string>
#include <vector>

namespace BossPveSupport
{
    int countAliveBossParty(const std::vector<Player*>& party)
    {
        int alive = 0;
        for (Player* player : party)
        {
            if (player != nullptr && !player->isDead())
            {
                ++alive;
            }
        }
        return alive;
    }

    constexpr std::size_t BOSS_COOP_SUPPORT_PAGE_SIZE = 8;

    MenuOptionItemData makeBossCoopSupportData(
        const Player& healer,
        const std::string& actionType,
        const std::string& name,
        const std::string& detail,
        const std::string& status,
        bool important = false
    )
    {
        MenuOptionItemData itemData;
        itemData.structured = true;
        itemData.kind = "boss_coop_support";
        itemData.section = "Soutien boss coop";
        itemData.actionType = actionType;
        itemData.name = name;
        itemData.detail = detail;
        itemData.status = status;
        itemData.owner = healer.getName();
        itemData.progress = "PV : " + std::to_string(healer.getHp()) + "/" + std::to_string(healer.getMaxHp());
        itemData.important = important;
        return itemData;
    }

    MenuOptionItemData makeBossCoopHealingTargetData(
        const Player& healer,
        const Player& target,
        std::size_t partyIndex
    )
    {
        MenuOptionItemData itemData;
        itemData.structured = true;
        itemData.kind = "ally";
        itemData.section = "Cibles de soin";
        itemData.actionType = "support";
        itemData.name = target.getName();
        itemData.detail = target.isDead() ? "Allié au sol à réveiller" : "Allié blessé à soigner";
        itemData.status = "PV : " + std::to_string(target.getHp()) + "/" + std::to_string(target.getMaxHp());
        itemData.owner = healer.getName();
        itemData.progress = "J" + std::to_string(partyIndex + 1)
            + " - " + CombatGroupBuilder::getFormationSlotLabel(static_cast<int>(partyIndex));
        itemData.important = target.isDead()
            || (target.getMaxHp() > 0 && target.getHp() * 100 <= target.getMaxHp() * 35);
        return itemData;
    }

    MenuOptionItemData makeBossCoopPotionData(
        const Player& healer,
        const Consumable& potion,
        int inventoryIndex,
        int amount = 1
    )
    {
        MenuOptionItemData itemData;
        itemData.structured = true;
        itemData.kind = "potion";
        itemData.section = "Potions de soutien";
        itemData.actionType = "heal";
        itemData.name = potion.getName();
        itemData.quantity = std::to_string(std::max(1, amount));
        itemData.detail = potion.getDescription();
        itemData.status = "Soin : " + potion.getPowerDisplayText();
        itemData.price = "Valeur : " + Money::formatEconomyUnits(potion.getValue());
        itemData.stock = "Index inventaire : " + std::to_string(inventoryIndex + 1);
        itemData.owner = healer.getName();
        itemData.important = potion.getPower() >= 35;
        return itemData;
    }

    Player* askBossCoopHealingTarget(Player& healer, std::vector<Player*>& party)
    {
        std::vector<Player*> targets;
        std::vector<std::size_t> partyIndexes;

        for (std::size_t i = 0; i < party.size(); ++i)
        {
            Player* ally = party[i];
            if (ally != nullptr && ally != &healer && (ally->isDead() || ally->getHp() < ally->getMaxHp()))
            {
                targets.push_back(ally);
                partyIndexes.push_back(i);
            }
        }

        if (targets.empty())
        {
            return nullptr;
        }

        std::size_t pageIndex = 0;

        while (true)
        {
            const std::size_t totalPages = PagedMenu::pageCount(targets.size(), BOSS_COOP_SUPPORT_PAGE_SIZE);
            const std::size_t safePageIndex = std::min(pageIndex, totalPages - 1);
            const std::size_t start = PagedMenu::firstIndex(safePageIndex, BOSS_COOP_SUPPORT_PAGE_SIZE);
            const std::size_t end = PagedMenu::lastIndexExclusive(targets.size(), safePageIndex, BOSS_COOP_SUPPORT_PAGE_SIZE);

            MenuScreen targetScreen("CIBLE DU SOIN", "boss.coop.support.target");
            targetScreen.setPagination(safePageIndex, totalPages);
            targetScreen.addSubtitle(PagedMenu::pageInfoText(safePageIndex, totalPages, targets.size()));
            targetScreen.addLine("Choisis l'allié à soigner ou réveiller.");
            targetScreen.addOption(0, "Annuler", "Revenir au tour normal.", true, "boss.coop.support.target.cancel");

            for (std::size_t index = start; index < end; ++index)
            {
                Player* ally = targets[index];
                const std::size_t partyIndex = partyIndexes[index];
                std::string label = "J" + std::to_string(partyIndex + 1) + " - " + ally->getName();
                if (ally->isDead())
                {
                    label += " [au sol]";
                }

                targetScreen.addOption(
                    static_cast<int>(index - start + 1),
                    label,
                    std::to_string(ally->getHp()) + "/" + std::to_string(ally->getMaxHp()) + " PV",
                    true,
                    "boss.coop.support.target.select." + std::to_string(partyIndex + 1),
                    makeBossCoopHealingTargetData(healer, *ally, partyIndex)
                );
            }

            if (safePageIndex > 0)
            {
                targetScreen.addOption(98, "Page précédente", "Revoir les alliés précédents.", true, "boss.coop.support.target.previous_page");
            }
            if (safePageIndex + 1 < totalPages)
            {
                targetScreen.addOption(99, "Page suivante", "Voir les alliés suivants.", true, "boss.coop.support.target.next_page");
            }

            int targetChoice = TerminalInterface::askMenuChoiceFromOptions(targetScreen, "Choisis une cible affichée.");
            Console::clear();

            if (targetChoice == 0)
            {
                return nullptr;
            }
            if (targetChoice == 98 && safePageIndex > 0)
            {
                pageIndex = safePageIndex - 1;
                continue;
            }
            if (targetChoice == 99 && safePageIndex + 1 < totalPages)
            {
                pageIndex = safePageIndex + 1;
                continue;
            }

            const std::size_t selectedIndex = start + static_cast<std::size_t>(targetChoice - 1);
            if (selectedIndex < targets.size())
            {
                return targets[selectedIndex];
            }
        }
    }

    int askBossCoopSupportPotionIndex(Player& healer, const std::vector<int>& potionIndices)
    {
        if (potionIndices.empty())
        {
            return -1;
        }

        std::size_t pageIndex = 0;

        while (true)
        {
            std::vector<PotionStack> potionStacks = CombatPotionUtils::groupPotionIndices(healer, potionIndices);
            if (potionStacks.empty())
            {
                return -1;
            }

            const std::size_t totalPages = PagedMenu::pageCount(potionStacks.size(), BOSS_COOP_SUPPORT_PAGE_SIZE);
            const std::size_t safePageIndex = std::min(pageIndex, totalPages - 1);
            const std::size_t start = PagedMenu::firstIndex(safePageIndex, BOSS_COOP_SUPPORT_PAGE_SIZE);
            const std::size_t end = PagedMenu::lastIndexExclusive(potionStacks.size(), safePageIndex, BOSS_COOP_SUPPORT_PAGE_SIZE);

            MenuScreen potionScreen("POTION DE SOUTIEN", "boss.coop.support.potion");
            potionScreen.setPagination(safePageIndex, totalPages);
            potionScreen.addSubtitle(PagedMenu::pageInfoText(safePageIndex, totalPages, potionStacks.size()));
            potionScreen.addLine("Choisis la potion à utiliser.");
            potionScreen.addOption(0, "Annuler", "Garder la potion pour plus tard.", true, "boss.coop.support.potion.cancel");

            for (std::size_t index = start; index < end; ++index)
            {
                const PotionStack& stack = potionStacks[index];
                const int inventoryIndex = stack.firstIndex;
                Consumable potion = healer.getInventory().getConsumable(inventoryIndex);
                potionScreen.addOption(
                    static_cast<int>(index - start + 1),
                    CombatPotionUtils::stackLabel(potion.getName(), stack.amount),
                    "Soin " + potion.getPowerDisplayText() + " | quantité " + std::to_string(stack.amount) + " | valeur " + std::to_string(potion.getValue()),
                    true,
                    "boss.coop.support.potion.select." + std::to_string(inventoryIndex + 1),
                    makeBossCoopPotionData(healer, potion, inventoryIndex, stack.amount)
                );
            }

            if (safePageIndex > 0)
            {
                potionScreen.addOption(98, "Page précédente", "Revoir les potions précédentes.", true, "boss.coop.support.potion.previous_page");
            }
            if (safePageIndex + 1 < totalPages)
            {
                potionScreen.addOption(99, "Page suivante", "Voir les potions suivantes.", true, "boss.coop.support.potion.next_page");
            }

            int potionChoice = TerminalInterface::askMenuChoiceFromOptions(potionScreen, "Choisis une potion affichée.");
            Console::clear();

            if (potionChoice == 0)
            {
                return -1;
            }
            if (potionChoice == 98 && safePageIndex > 0)
            {
                pageIndex = safePageIndex - 1;
                continue;
            }
            if (potionChoice == 99 && safePageIndex + 1 < totalPages)
            {
                pageIndex = safePageIndex + 1;
                continue;
            }

            const std::size_t selectedIndex = start + static_cast<std::size_t>(potionChoice - 1);
            if (selectedIndex < potionStacks.size())
            {
                return potionStacks[selectedIndex].firstIndex;
            }
        }
    }

    std::vector<bool> extractBossDownedFlags(const std::vector<BossCoopContribution>& contributions)
    {
        std::vector<bool> flags;
        for (const BossCoopContribution& contribution : contributions) flags.push_back(contribution.wasDowned);
        return flags;
    }

    int scoreBossTargetThreat(Player& player, const BossCoopContribution& contribution)
    {
        if (player.isProvoking()) return 10000 + player.getProvocationTurns() * 100;

        int score = 20;
        if (player.hasHealingThreat()) score += 130;
        score += std::min(180, contribution.damageDealt / 2);
        score += std::min(120, contribution.healingDone);
        score += std::min(80, contribution.damageTaken / 3);

        if (player.getMaxHp() > 0)
        {
            int missingPercent = (player.getMaxHp() - player.getHp()) * 100 / player.getMaxHp();
            if (missingPercent >= 70) score += 45;
            else if (missingPercent >= 40) score += 25;
        }

        std::string type = CombatClassSystem::normalizeClassText(player.getType());
        if (type.find("clerc") != std::string::npos || type.find("pretre") != std::string::npos || type.find("prêtre") != std::string::npos || type.find("alchimiste") != std::string::npos) score += 50;
        if (type.find("gardien") != std::string::npos || type.find("tank") != std::string::npos || type.find("colosse") != std::string::npos || player.isInDefensePosture()) score += 25;

        return score;
    }

    Player* chooseAliveBossTarget(std::vector<Player*>& party, Random& random, const std::vector<BossCoopContribution>* contributions)
    {
        std::vector<Player*> candidates;
        std::vector<int> scores;

        for (std::size_t i = 0; i < party.size(); ++i)
        {
            Player* player = party[i];
            if (player == nullptr || player->isDead()) continue;

            BossCoopContribution empty;
            const BossCoopContribution& contribution = (contributions != nullptr && i < contributions->size()) ? (*contributions)[i] : empty;
            candidates.push_back(player);
            scores.push_back(scoreBossTargetThreat(*player, contribution));
        }

        if (candidates.empty()) return nullptr;

        Player* firstProvoker = nullptr;
        std::uint64_t firstProvocationPriority = 0;
        for (Player* candidate : candidates)
        {
            if (!candidate->isProvoking()) continue;
            const std::uint64_t priority = candidate->getProvocationPriority();
            if (firstProvoker == nullptr || (priority > 0 && priority < firstProvocationPriority))
            {
                firstProvoker = candidate;
                firstProvocationPriority = priority;
            }
        }
        if (firstProvoker != nullptr) return firstProvoker;

        int totalScore = std::accumulate(scores.begin(), scores.end(), 0);
        int roll = random.between(1, std::max(1, totalScore));
        int cursor = 0;
        for (std::size_t i = 0; i < candidates.size(); ++i)
        {
            cursor += scores[i];
            if (roll <= cursor) return candidates[i];
        }
        return candidates.back();
    }

    void scaleBossForCoop(Boss& boss, int partySize)
    {
        if (partySize <= 1) return;

        int hpPercent = 100 + (partySize - 1) * 55;
        int damagePercent = 100 + (partySize - 1) * 12;
        boss.scaleCombatStats(hpPercent, damagePercent);

        showBossPveLines(
            "STABILISATION COOP",
            "boss.coop.scaling",
            {
                "Stabilisation coop : le boss adapte son enveloppe.",
                "PV x" + std::to_string(hpPercent) + "% | puissance x" + std::to_string(damagePercent) + "% selon le nombre de joueurs réels.",
                "Le sceau refuse qu'un adversaire majeur perde sa forme face au nombre."
            }
        );
    }

    void displayBossCoopPartyStatus(const std::vector<Player*>& party, const std::vector<bool>& wasDowned)
    {
        std::vector<std::string> lines;
        lines.push_back("État actuel du groupe face au boss.");
        for (std::size_t i = 0; i < party.size(); ++i)
        {
            Player* player = party[i];
            if (player == nullptr)
            {
                continue;
            }

            std::ostringstream line;
            line << "J" << (i + 1) << " ["
                 << CombatGroupBuilder::getFormationSlotLabel(static_cast<int>(i))
                 << "] - " << player->getName()
                 << " : " << player->getHp() << "/" << player->getMaxHp() << " PV";
            if (player->isDead())
            {
                line << " [au sol]";
            }
            else if (i < wasDowned.size() && wasDowned[i])
            {
                line << " [a déjà chuté]";
            }
            lines.push_back(line.str());
        }

        showBossPveLines("ÉTAT DU GROUPE", "boss.coop.party_status", lines);
    }

    bool tryUseBossHealingPotionOnAlly(Player& healer, std::vector<Player*>& party, int& healingDone)
    {
        bool hasTarget = false;
        for (Player* ally : party)
        {
            if (ally != nullptr && ally != &healer && (ally->isDead() || ally->getHp() < ally->getMaxHp()))
            {
                hasTarget = true;
                break;
            }
        }

        if (!hasTarget)
        {
            return false;
        }

        std::vector<int> potionIndices = CombatPotionUtils::getPotionIndices(healer, ConsumableType::Healing);
        if (potionIndices.empty())
        {
            return false;
        }

        MenuScreen supportScreen("SOUTIEN COOP BOSS", "boss.coop.support.choice");
        supportScreen.addLine("Action de soutien disponible pour " + healer.getName() + ".");
        supportScreen.addLine("Le soin coop consomme le tour du personnage qui aide.");
        supportScreen.addOption(
            1,
            "Utiliser une potion de soin sur un allié",
            "Le tour de ce personnage sera consommé.",
            true,
            "boss.coop.support.heal",
            makeBossCoopSupportData(
                healer,
                "heal",
                "Potion de soin allié",
                "Choisir un allié blessé ou au sol, puis une potion.",
                "Action consommée",
                true
            )
        );
        supportScreen.addOption(
            0,
            "Jouer normalement",
            "Ne pas prendre le rôle de soigneur ce tour-ci.",
            true,
            "boss.coop.support.skip",
            makeBossCoopSupportData(
                healer,
                "attack",
                "Jouer normalement",
                "Garde le tour normal : attaque, potion personnelle, défense ou autre action disponible.",
                "Sans soutien"
            )
        );

        int supportChoice = TerminalInterface::askMenuChoiceFromOptions(supportScreen, "Choisis 0 ou 1.");
        Console::clear();

        if (supportChoice == 0)
        {
            return false;
        }

        Player* target = askBossCoopHealingTarget(healer, party);

        if (target == nullptr)
        {
            return false;
        }

        int consumableIndex = askBossCoopSupportPotionIndex(healer, potionIndices);

        if (consumableIndex < 0)
        {
            return false;
        }
        if (!healer.getInventory().hasConsumable(consumableIndex))
        {
            showBossPveLines(
                "POTION INDISPONIBLE",
                "boss.coop.support.potion.missing",
                {"Cette potion n'est plus disponible."}
            );
            return false;
        }

        Consumable potion = healer.getInventory().getConsumable(consumableIndex);
        bool revivedTarget = target->isDead();
        if (revivedTarget)
        {
            target->reviveWithHealthPercentage(1);
            if (target->getHp() <= 0)
            {
                target->heal(1);
            }
        }
        int beforeHealHp = target->getHp();
        const int announcedHeal = potion.getHealingAmountForMaxHp(target->getMaxHp());
        target->heal(announcedHeal);
        healingDone += std::max(0, target->getHp() - beforeHealHp);
        healer.markHealingThreat();
        healer.recordChallengeCombatAction("ally_consumable");

        if (!healer.hasInfiniteConsumables())
        {
            healer.getInventory().removeConsumable(consumableIndex);
        }

        std::vector<std::string> supportLines;
        supportLines.push_back(healer.getName() + " devient soigneur ce tour-ci et utilise " + potion.getName() + " sur " + target->getName() + ".");
        if (revivedTarget)
        {
            supportLines.push_back(target->getName() + " est réveillé à 1 PV avant de recevoir le soin.");
        }
        supportLines.push_back(target->getName() + " possède maintenant " + std::to_string(target->getHp()) + "/" + std::to_string(target->getMaxHp()) + " PV.");
        supportLines.push_back("Le tour de " + healer.getName() + " est consommé.");
        showBossPveLines("SOIN COOP", "boss.coop.support.result", supportLines);
        return true;
    }

    bool isBossUnlockedForWholeParty(const std::vector<Player*>& party, int bossId)
    {
        for (Player* player : party)
        {
            if (player == nullptr || !player->isBossUnlocked(bossId))
            {
                return false;
            }
        }
        return true;
    }

    void displayBossLockForParty(const std::vector<Player*>& party, int bossId)
    {
        std::vector<std::string> lines;
        lines.push_back("Ce boss ne peut pas être stabilisé en coop.");
        lines.push_back("Tous les joueurs doivent l'avoir débloqué.");
        lines.push_back("Joueurs qui bloquent l'accès :");
        for (std::size_t i = 0; i < party.size(); ++i)
        {
            Player* player = party[i];
            if (player == nullptr || !player->isBossUnlocked(bossId))
            {
                lines.push_back("- J" + std::to_string(i + 1) + " : " + (player == nullptr ? "slot vide" : player->getName()));
            }
        }

        showBossPveLines("BOSS COOP VERROUILLÉ", "boss.coop.locked", lines);
    }

    CombatReward buildIndividualBossCoopReward(
        const CombatReward& baseReward,
        const Player& player,
        const Player& leader,
        const BossCoopContribution& contribution
    )
    {
        int participation = contribution.turnsTaken > 0 ? 35 : 0;
        participation += std::min(45, contribution.damageDealt / 10);
        participation += std::min(30, contribution.healingDone / 6);
        participation += std::min(20, contribution.damageTaken / 10);
        participation += contribution.supportActions * 8;
        if (contribution.wasDowned)
        {
            participation = std::max(15, participation - 25);
        }

        int levelGap = leader.getLevel() - player.getLevel();
        if (levelGap >= 30) participation = std::min(participation, 25);
        else if (levelGap >= 20) participation = std::min(participation, 45);
        else if (levelGap >= 12) participation = std::min(participation, 70);

        participation = std::max(0, std::min(100, participation));
        return baseReward.getPercentage(participation);
    }

    bool bossCanTargetAnySummon(const std::vector<std::vector<Summon>>& partySummons)
    {
        for (const std::vector<Summon>& summons : partySummons)
        {
            if (SummonCombatSystem::hasTargetableSummons(summons))
            {
                return true;
            }
        }

        return false;
    }

    bool tryBossAttackPartySummon(
        Boss& boss,
        std::vector<std::vector<Summon>>& partySummons,
        std::vector<BossCoopContribution>& contributions,
        Random& random
    )
    {
        if (!bossCanTargetAnySummon(partySummons) || random.between(1, 100) > 25)
        {
            return false;
        }

        std::vector<std::size_t> ownerIndexes;
        for (std::size_t i = 0; i < partySummons.size(); ++i)
        {
            if (SummonCombatSystem::hasTargetableSummons(partySummons[i]))
            {
                ownerIndexes.push_back(i);
            }
        }

        if (ownerIndexes.empty())
        {
            return false;
        }

        std::size_t ownerIndex = ownerIndexes[random.between(0, static_cast<int>(ownerIndexes.size()) - 1)];
        int summonIndex = SummonCombatSystem::chooseStrategicTargetableSummonIndex(
            partySummons[ownerIndex],
            boss,
            random
        );

        if (summonIndex < 0)
        {
            return false;
        }

        showBossPveLines(
            "LIEN D'INVOCATION",
            "boss.coop.summon_target",
            {boss.getName() + " sent le lien d'invocation et tente de couper le soutien avant le joueur."}
        );

        SummonCombatSystem::entityAttacksSummon(
            boss,
            partySummons[ownerIndex][static_cast<std::size_t>(summonIndex)],
            random
        );
        SummonCombatSystem::removeInactiveSummons(partySummons[ownerIndex]);

        if (ownerIndex < contributions.size())
        {
            contributions[ownerIndex].damageTaken += 4;
            contributions[ownerIndex].supportActions++;
        }

        return true;
    }

}
