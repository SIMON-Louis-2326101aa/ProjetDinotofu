// EN: CombatPotion.cpp briefly defines this Dinotofu module and its responsibilities.
// FR: CombatPotion.cpp résume brièvement ce module de Dinotofu et ses responsabilités.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#include "combat/action/CombatPotion.hpp"

#include "combat/action/CombatAttack.hpp"
#include "combat/threat/ThreatSystem.hpp"

#include "core/Console.hpp"
#include "interface/menu/common/MessageScreen.hpp"

#include "entity/Player.hpp"

#include "item/consumable/Consumable.hpp"
#include "item/consumable/ConsumableType.hpp"
#include "progression/ActionMasterySystem.hpp"
#include "progression/OathSystem.hpp"
#include "progression/DndSystem.hpp"
#include "world/LunarCycleSystem.hpp"
#include "progression/death/LegacyAndScarSystem.hpp"

#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

bool CombatPotion::executeHealingPotion(
    Entity& entity,
    int potionHealAmount
)
{
    Player* player = dynamic_cast<Player*>(&entity);

    if (player != nullptr)
    {
        Consumable potion;
        int potionIndex = player->getInventory().findFirstConsumable(ConsumableType::Healing);

        if (potionIndex == -1)
        {
            MessageScreen::show(
                "POTION DE SOIN INTROUVABLE",
                "combat.potion.healing.missing.player",
                {
                    player->getName() + " fouille son inventaire...",
                    "Mais aucune potion de soin n'est disponible.",
                    "Il peut encore tenter autre chose."
                }
            );

            return false;
        }

        potion = player->getInventory().getConsumable(potionIndex);

        if (!player->hasInfiniteConsumables())
        {
            player->getInventory().removeConsumable(potionIndex);
            // Synchronise aussi le compteur Entity::healingPotionCount avec l'inventaire réel.
            if (player->getHealingPotionCount() > 0)
            {
                player->useHealingPotion(0);
            }
        }

        int hpBefore = player->getHp();
        const int announcedHeal = potion.getHealingAmountForMaxHp(player->getMaxHp());
        std::vector<std::string> oathNotes;
        const int oathHealModifier = OathSystem::healingPotionModifierPercent(*player, oathNotes);
        std::vector<std::string> scarNotes;
        const int scarHealModifier = LegacyAndScarSystem::healingModifierPercent(*player, scarNotes);
        const int wisdomHealBonus = DndSystem::healingWisdomBonusPercent(*player);
        const int firstAidBonus = ActionMasterySystem::fieldFirstAidHealBonusPercent(*player);
        const int lunarHealBonus = LunarCycleSystem::healingEffectMultiplierPercent(*player) - 100;
        const int totalHealModifier = std::clamp(oathHealModifier + scarHealModifier + wisdomHealBonus + firstAidBonus + lunarHealBonus, -25, 65);
        const int effectiveHeal = announcedHeal > 0
            ? std::max(1, announcedHeal * (100 + totalHealModifier) / 100)
            : 0;
        player->heal(effectiveHeal);
        const std::string firstAidMsg = ActionMasterySystem::recordPractice(*player, ActionMasteryKind::FieldFirstAid, 1);
        ThreatSystem::markSelfHealingAction(*player);

        // Native potion quality traits & >100% vitality overflow effects
        const std::string potDesc = potion.getDescription();
        std::vector<std::string> nativePotionNotes;
        if (potDesc.find("Infusion apaisante") != std::string::npos
            || potDesc.find("Excédent vital") != std::string::npos)
        {
            const int regenPerTurn = std::max(5, player->getMaxHp() / 16);
            player->applyRegeneration(2, regenPerTurn);
            nativePotionNotes.push_back("Effet natif : Régénération active pendant 2 tours (+" + std::to_string(regenPerTurn) + " PV/tour).");
        }
        if (potDesc.find("Distillation de garde") != std::string::npos)
        {
            player->applyGuardBoost(2, 12);
            nativePotionNotes.push_back("Effet natif : Voile protecteur actif pendant 2 tours (-12 % dégâts subis).");
        }
        if (potion.getName().find("Diluée") != std::string::npos
            || potDesc.find("Défaut :") != std::string::npos)
        {
            player->recordCanonicalEvent("objet_qualite_defectueuse", potion.getName(), potion.getName(), 1);
        }

        const int remainingHealing = player->getInventory().countConsumables(ConsumableType::Healing);
        std::vector<std::string> healLines = {
            player->getName() + " utilise : " + potion.getName() + ".",
            "Soin annoncé : " + potion.getPowerDisplayText() + "."
        };
        for (const std::string& note : nativePotionNotes)
        {
            healLines.push_back(note);
        }
        if (firstAidBonus > 0 && !firstAidMsg.empty())
        {
            healLines.push_back("Maîtrise Premiers secours : +" + std::to_string(firstAidBonus) + "% d'efficacité.");
            healLines.push_back(firstAidMsg);
        }
        for (const std::string& note : oathNotes)
        {
            healLines.push_back(note);
        }
        for (const std::string& note : scarNotes)
        {
            healLines.push_back(note);
        }
        healLines.push_back("Soin réel : +" + std::to_string(player->getHp() - hpBefore) + " PV.");
        healLines.push_back("PV : " + std::to_string(hpBefore) + " -> " + std::to_string(player->getHp()) + "/" + std::to_string(player->getMaxHp()) + ".");
        healLines.push_back("Potions de soin restantes : " + std::to_string(remainingHealing) + ".");

        MessageScreen::show(
            "POTION DE SOIN",
            "combat.potion.healing.result.player",
            healLines
        );

        return true;
    }

    if (entity.useHealingPotion(potionHealAmount))
    {
        ThreatSystem::markSelfHealingAction(entity);

        MessageScreen::show(
            "POTION DE SOIN",
            "combat.potion.healing.result.entity",
            {
                entity.getName() + " utilise une potion de soin.",
                "Sa vitalité revient lentement.",
                "PV actuels : " + std::to_string(entity.getHp()) + "/" + std::to_string(entity.getMaxHp()) + "."
            }
        );

        return true;
    }

    MessageScreen::show(
        "POTION DE SOIN INTROUVABLE",
        "combat.potion.healing.missing.entity",
        {
            entity.getName() + " n'a plus aucune potion de soin.",
            "L'action est annulée."
        }
    );

    return false;
}

bool CombatPotion::executeDamagePotion(
    Entity& attacker,
    Entity& defender,
    Random& random,
    int potionDamageBonus
)
{
    int usedBonus = potionDamageBonus;

    Player* player = dynamic_cast<Player*>(&attacker);

    if (player != nullptr)
    {
        Consumable potion;
        int potionIndex = player->getInventory().findFirstConsumable(ConsumableType::Damage);

        if (potionIndex == -1)
        {
            MessageScreen::show(
                "POTION OFFENSIVE INTROUVABLE",
                "combat.potion.damage.missing.player",
                {
                    player->getName() + " cherche une potion de rage dans son inventaire...",
                    "Mais aucune potion offensive n'est disponible.",
                    "Il peut encore tenter autre chose."
                }
            );

            return false;
        }

        potion = player->getInventory().getConsumable(potionIndex);

        if (!player->hasInfiniteConsumables())
        {
            player->getInventory().removeConsumable(potionIndex);
        }

        usedBonus = potion.getPower();

        MessageScreen::show(
            "POTION OFFENSIVE",
            "combat.potion.damage.consume.player",
            {
                player->getName() + " utilise : " + potion.getName() + ".",
                "Bonus de puissance : +" + std::to_string(usedBonus) + ".",
                "L'attaque renforcée va être résolue."
            },
            false
        );
    }
    else
    {
        if (!attacker.consumeDamagePotion())
        {
            MessageScreen::show(
                "POTION OFFENSIVE ÉPUISÉE",
                "combat.potion.damage.missing.entity",
                {
                    attacker.getName() + " cherche une potion offensive, mais sa rage est déjà épuisée.",
                    "Il peut encore tenter autre chose."
                }
            );

            return false;
        }
    }

    MessageScreen::show(
        "RAGE OFFENSIVE",
        "combat.potion.damage.charge",
        {
            attacker.getName() + " sent ses forces monter d'un coup.",
            "Une rage brutale l'envahit..."
        },
        false
    );

    Console::pauseSeconds(1);

    CombatAttack::executeBoostedAttack(
        attacker,
        defender,
        random,
        usedBonus
    );

    return true;
}
