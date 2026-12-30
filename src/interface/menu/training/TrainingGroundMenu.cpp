// EN: TrainingGroundMenu implements the rentable practice stand requested by beta feedback.
// FR: TrainingGroundMenu implémente le stand d'entraînement louable demandé par les retours bêta.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#include "interface/menu/training/TrainingGroundMenu.hpp"
#include "economy/Money.hpp"
#include "interface/menu/inventory/InventoryProtection.hpp"
#include "progression/CrossTrainingSystem.hpp"
#include "progression/TechniqueProgressionRules.hpp"

#include "entity/Player.hpp"
#include "interface/TerminalInterface.hpp"
#include "interface/menu/common/MessageScreen.hpp"
#include "interface/model/MenuScreen.hpp"
#include "item/Inventory.hpp"
#include "item/weapon/Weapon.hpp"
#include "item/weapon/WeaponType.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
    struct TrainingUnlock
    {
        bool active;
        std::string id;
        std::string name;
        std::string explanation;
        int minLevel;
    };

    std::string weaponTrainingLabel(WeaponType type)
    {
        switch (type)
        {
            case WeaponType::Dagger: return "dague / ouverture courte";
            case WeaponType::Bow: return "arme à distance / lecture de visée";
            case WeaponType::Staff: return "bâton / catalyseur";
            case WeaponType::Sword: return "épée / ligne propre";
            case WeaponType::Axe: return "hache / brise-ouverture";
            case WeaponType::Hammer: return "marteau / garde fissurée";
            case WeaponType::Spear: return "lance / contrôle d'allonge";
            case WeaponType::BareHands: return "mains nues / réflexe";
            default: return "arme improvisée";
        }
    }

    TrainingUnlock unlockForCurrentWeapon(const Player& player)
    {
        if (!player.hasEquippedWeapon())
        {
            return {false, "combat_observation", "Observation tactique", "Sans arme équipée, le maître d'armes travaille surtout la lecture du rythme adverse.", TechniqueProgressionRules::weaponPracticeUnlockLevel("combat_observation")};
        }

        const WeaponType type = player.getEquippedWeapon().getType();
        switch (type)
        {
            case WeaponType::Dagger:
                return {true, "chain_execution", "Enchaînement", "La dague apprend à prolonger une ouverture déjà créée.", TechniqueProgressionRules::weaponPracticeUnlockLevel("chain_execution")};
            case WeaponType::Bow:
                return {false, "ranger_eye", "Œil de rôdeur", "La séance apprend à lire les trajectoires, les distances et les respirations.", TechniqueProgressionRules::weaponPracticeUnlockLevel("ranger_eye")};
            case WeaponType::Staff:
                return {true, "cautious_channeling", "Canalisation prudente", "Le bâton sert de catalyseur stable plutôt que de simple bâton de combat.", TechniqueProgressionRules::weaponPracticeUnlockLevel("cautious_channeling")};
            case WeaponType::Sword:
                return {false, "blade_discipline", "Discipline de lame", "La lame revient dans l'axe après chaque coup au lieu de flotter au hasard.", TechniqueProgressionRules::weaponPracticeUnlockLevel("blade_discipline")};
            case WeaponType::Axe:
                return {true, "splitting_blow", "Frappe fendue", "La hache travaille les trajectoires larges qui ouvrent les défenses.", TechniqueProgressionRules::weaponPracticeUnlockLevel("splitting_blow")};
            case WeaponType::Hammer:
                return {true, "armor_crack", "Fracasse-garde", "Le marteau cherche les points de rupture de la garde adverse.", TechniqueProgressionRules::weaponPracticeUnlockLevel("armor_crack")};
            case WeaponType::Spear:
                return {false, "reach_control", "Contrôle d'allonge", "La lance impose une distance lisible au lieu de seulement piquer plus fort.", TechniqueProgressionRules::weaponPracticeUnlockLevel("reach_control")};
            case WeaponType::BareHands:
                return {true, "reflex_counter", "Contre réflexe", "Le corps apprend à répondre quand l'ennemi rate son propre geste.", TechniqueProgressionRules::weaponPracticeUnlockLevel("reflex_counter")};
            default:
                return {false, "combat_observation", "Observation tactique", "La séance transforme une arme improvisée en lecture plus propre du combat.", TechniqueProgressionRules::weaponPracticeUnlockLevel("combat_observation")};
        }
    }

    bool alreadyKnows(const Player& player, const TrainingUnlock& unlock)
    {
        return unlock.active ? player.hasActiveSkill(unlock.id) : player.hasPassiveSkill(unlock.id);
    }

    bool unlockSkill(Player& player, const TrainingUnlock& unlock)
    {
        return unlock.active
            ? player.unlockActiveSkill(unlock.id, unlock.name)
            : player.unlockPassiveSkill(unlock.id, unlock.name);
    }

    bool payTraining(Player& player, int cost, const std::string& screenId)
    {
        if (player.getInventory().getEconomyUnits() < cost)
        {
            MessageScreen::show(
                "ENTRAÎNEMENT IMPOSSIBLE",
                screenId + ".not_enough_gold",
                {
                    "Coût demandé : " + Money::formatEconomyUnits(cost) + ".",
                    "Argent actuel : " + player.getInventory().getWalletLine() + ".",
                    "Le stand reste louable plus tard : pas besoin de forcer maintenant."
                }
            );
            return false;
        }

        player.getInventory().spendEconomyUnits(cost);
        return true;
    }

    MenuOptionItemData makeTrainingData(
        const Player& player,
        const std::string& name,
        const std::string& detail,
        const std::string& status,
        bool important = false
    )
    {
        MenuOptionItemData itemData;
        itemData.structured = true;
        itemData.kind = "training";
        itemData.section = "Stand d'entraînement";
        itemData.actionType = "train";
        itemData.name = name;
        itemData.detail = detail;
        itemData.status = status;
        itemData.owner = player.getName();
        itemData.progress = "Niveau " + std::to_string(player.getLevel());
        itemData.important = important;
        return itemData;
    }

    void showTrainingResult(const std::string& title, const std::string& screenId, const std::vector<std::string>& lines)
    {
        MessageScreen::show(title, screenId, lines, true);
    }
}

bool TrainingGroundMenu::open(Player& player)
{
    bool changed = false;

    while (true)
    {
        const int weaponCost = 35 + std::min(65, player.getLevel() * 3);
        const int observationCost = 42 + std::min(58, player.getLevel() * 2);
        const int environmentCost = 48 + std::min(72, player.getLevel() * 2);
        const int sparringCost = 55 + std::min(75, player.getLevel() * 3);
        const TrainingUnlock weaponUnlock = unlockForCurrentWeapon(player);
        const bool hasWeaponUnlock = alreadyKnows(player, weaponUnlock);
        const bool knowsObservation = player.hasActiveSkill("combat_observation");
        const bool knowsTemperatureDrill = player.hasPassiveSkill("temperature_drill");
        const bool knowsTerrainDrill = player.hasPassiveSkill("terrain_drill");
        const bool knowsFootworkDrill = player.hasPassiveSkill("footwork_drill");
        const bool weaponLevelReady = player.getLevel() >= weaponUnlock.minLevel;
        const int observationMinLevel = TechniqueProgressionRules::weaponPracticeUnlockLevel("combat_observation");
        const int temperatureMinLevel = TechniqueProgressionRules::weaponPracticeUnlockLevel("temperature_drill");
        const int terrainMinLevel = TechniqueProgressionRules::weaponPracticeUnlockLevel("terrain_drill");
        const int footworkMinLevel = TechniqueProgressionRules::weaponPracticeUnlockLevel("footwork_drill");

        MenuScreen screen("STAND D'ENTRAÎNEMENT", "training.ground.main");
        screen.addSubtitle("Louable entre deux combats");
        screen.addLine("Argent disponible : " + player.getInventory().getWalletTotalLine());
        screen.addLine("Le stand sert à apprendre plus vite, pas à remplacer toute la progression naturelle.");
        screen.addLine("Certaines séances débloquent des passifs qui se combinent plus tard avec d'autres passifs de température, terrain ou résistance.");
        if (player.hasEquippedWeapon())
        {
            screen.addLine("Arme équipée : " + player.getEquippedWeapon().getName() + " — axe d'entraînement : " + weaponTrainingLabel(player.getEquippedWeapon().getType()) + ".");
        }
        else
        {
            screen.addLine("Aucune arme équipée : la séance d'arme bascule vers de l'observation générale.");
        }
        screen.addBackOption("Retour", "training.ground.back");

        screen.addOption(
            1,
            "Séance technique d'arme",
            "Coût " + Money::formatEconomyUnits(weaponCost) + ". Débloque ou consolide : " + weaponUnlock.name + ". Niveau requis : " + std::to_string(weaponUnlock.minLevel) + ".",
            !hasWeaponUnlock && weaponLevelReady,
            "training.ground.weapon",
            makeTrainingData(player, "Séance technique d'arme", weaponUnlock.explanation, hasWeaponUnlock ? "Déjà maîtrisé" : (weaponLevelReady ? Money::formatEconomyUnits(weaponCost) : "Niveau " + std::to_string(weaponUnlock.minLevel) + " requis"), !hasWeaponUnlock && weaponLevelReady)
        );
        screen.addOption(
            2,
            "Observation tactique",
            "Coût " + Money::formatEconomyUnits(observationCost) + ". Compétence de combat : lire la cible, créer une faille courte. Niveau requis : " + std::to_string(observationMinLevel) + ".",
            !knowsObservation && player.getLevel() >= observationMinLevel,
            "training.ground.observation",
            makeTrainingData(player, "Observation tactique", "Débloque une compétence générale utilisable via Compétence de classe.", knowsObservation ? "Déjà appris" : (player.getLevel() >= observationMinLevel ? Money::formatEconomyUnits(observationCost) : "Niveau " + std::to_string(observationMinLevel) + " requis"), !knowsObservation && player.getLevel() >= observationMinLevel)
        );
        screen.addOption(
            3,
            "Habitude chaleur / froid",
            "Coût " + Money::formatEconomyUnits(environmentCost) + ". Ajoute un passif compatible Résilience environnementale. Niveau requis : " + std::to_string(temperatureMinLevel) + ".",
            !knowsTemperatureDrill && player.getLevel() >= temperatureMinLevel,
            "training.ground.temperature",
            makeTrainingData(player, "Habitude chaleur / froid", "Travaille les transitions de température sans donner une immunité gratuite.", knowsTemperatureDrill ? "Déjà appris" : (player.getLevel() >= temperatureMinLevel ? Money::formatEconomyUnits(environmentCost) : "Niveau " + std::to_string(temperatureMinLevel) + " requis"))
        );
        screen.addOption(
            4,
            "Habitude terrain difficile",
            "Coût " + Money::formatEconomyUnits(environmentCost) + ". Ajoute un passif compatible Résilience environnementale. Niveau requis : " + std::to_string(terrainMinLevel) + ".",
            !knowsTerrainDrill && player.getLevel() >= terrainMinLevel,
            "training.ground.terrain",
            makeTrainingData(player, "Habitude terrain difficile", "Travaille boue, pente, cailloux, souffle et appuis.", knowsTerrainDrill ? "Déjà appris" : (player.getLevel() >= terrainMinLevel ? Money::formatEconomyUnits(environmentCost) : "Niveau " + std::to_string(terrainMinLevel) + " requis"))
        );
        screen.addOption(
            5,
            "Appuis entraînés",
            "Coût " + Money::formatEconomyUnits(sparringCost) + ". Améliore aussi l'action tactique Coup de pied / repousser. Niveau requis : " + std::to_string(footworkMinLevel) + ".",
            !knowsFootworkDrill && player.getLevel() >= footworkMinLevel,
            "training.ground.footwork",
            makeTrainingData(player, "Appuis entraînés", "Apprend à replacer les pieds, attaquer moins mécaniquement et mieux repousser une cible.", knowsFootworkDrill ? "Déjà appris" : (player.getLevel() >= footworkMinLevel ? Money::formatEconomyUnits(sparringCost) : "Niveau " + std::to_string(footworkMinLevel) + " requis"))
        );
        screen.addOption(
            6,
            "Voir mes compétences",
            "Relire ce que le personnage connaît déjà avant de payer.",
            true,
            "training.ground.skills",
            makeTrainingData(player, "Voir mes compétences", "Consultation gratuite.", "Gratuit")
        );
        const ManaAwakeningStatus manaStatus = CrossTrainingSystem::evaluateManaAwakening(player);
        screen.addOption(
            7,
            "Éveil du mana (accès magie pour non-mages)" + std::string(manaStatus.awakened ? " [accompli]" : (manaStatus.naturallyMagical ? " [affinité naturelle]" : "")),
            "Épreuve en 3 jalons (terrain, étude arcanique, composants) pour éveiller son mana (+25 mana max et étude de grimoires).",
            !manaStatus.naturallyMagical && !manaStatus.awakened,
            "training.ground.mana_awakening",
            makeTrainingData(player, "Éveil du mana", "Accès croisé magie mérité par les actes.", manaStatus.readyToAwaken ? "Prêt" : "Jalons requis", manaStatus.readyToAwaken)
        );
        const MeleeCrossTrainingStatus meleeStatus = CrossTrainingSystem::evaluateMeleeCrossTraining(player);
        screen.addOption(
            8,
            "Entraînement corps-à-corps pour mage pur (" + std::to_string(meleeStatus.sessionsDone) + "/" + std::to_string(meleeStatus.sessionsRequired) + ")",
            "Programme martial de 5 séances (30 PF/séance, 1/jour) : lève le Désavantage en mêlée à 3 séances et stabilise les coups à 5.",
            meleeStatus.pureMage && !meleeStatus.completed,
            "training.ground.melee_cross",
            makeTrainingData(player, "Entraînement mêlée (mage pur)", "Accès croisé corps-à-corps progressif.", meleeStatus.canTrainToday ? Money::formatEconomyUnits(CrossTrainingSystem::MELEE_TRAINING_SESSION_GOLD_COST) : "Suivi", meleeStatus.canTrainToday)
        );
        const ClassEvolutionAwakeningStatus evoStatus = CrossTrainingSystem::evaluateClassEvolution(player);
        screen.addOption(
            9,
            "Éveil de classe (" + evoStatus.targetClassName + ")"
                + std::string(evoStatus.alreadyEvolved
                    ? " [accompli]"
                    : (" [" + std::to_string(evoStatus.conditionsMet) + "/" + std::to_string(evoStatus.totalConditions) + " jalons]")),
            evoStatus.alreadyEvolved
                ? "Ta classe est déjà éveillée au palier supérieur."
                : "Choix volontaire : valide les 5 conditions de vocation (niveau, épreuve du feu, attribut D&D, pratique du rôle, composants) pour faire évoluer ta classe.",
            !evoStatus.alreadyEvolved,
            "training.ground.class_evolution",
            makeTrainingData(player, "Éveil de classe", "Évolution permanente de vocation méritée par les actes.", evoStatus.readyToEvolve ? "Prêt !" : "Jalons requis", evoStatus.readyToEvolve)
        );

        const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis une séance affichée.");

        if (choice == 0)
        {
            return changed;
        }

        if (choice == 6)
        {
            player.displaySkillProgress();
            continue;
        }

        if (choice == 7)
        {
            std::vector<std::string> lines;
            if (!manaStatus.readyToAwaken)
            {
                CrossTrainingSystem::performManaAwakeningRitual(player, lines);
                showTrainingResult("ÉVEIL DU MANA", "training.ground.mana_awakening.status", lines);
                continue;
            }
            if (!InventoryProtection::confirmLockedMaterialUse(player, "arcane_dust", "Poussière arcanique", "accomplir le rituel d'éveil du mana", "training.ground.mana_awakening.lock_dust")
                || !InventoryProtection::confirmLockedMaterialUse(player, "sanctuary_candle", "Cierge de veille", "accomplir le rituel d'éveil du mana", "training.ground.mana_awakening.lock_candle"))
            {
                showTrainingResult("RITUEL ANNULÉ", "training.ground.mana_awakening.locked", {"Les composants verrouillés restent dans ton sac."});
                continue;
            }
            if (CrossTrainingSystem::performManaAwakeningRitual(player, lines))
            {
                changed = true;
            }
            showTrainingResult("ÉVEIL DU MANA", "training.ground.mana_awakening.done", lines);
            continue;
        }

        if (choice == 8)
        {
            std::vector<std::string> lines;
            if (CrossTrainingSystem::performMeleeCrossTrainingSession(player, lines))
            {
                changed = true;
            }
            showTrainingResult("ENTRAÎNEMENT MÊLÉE (MAGE PUR)", "training.ground.melee_cross.done", lines);
            continue;
        }

        if (choice == 9)
        {
            std::vector<std::string> lines;
            if (!evoStatus.readyToEvolve)
            {
                CrossTrainingSystem::performClassEvolutionRitual(player, lines);
                showTrainingResult("ÉVEIL DE CLASSE", "training.ground.class_evolution.status", lines);
                continue;
            }
            if (!InventoryProtection::confirmLockedMaterialUse(player, "runic_iron_shard", "Éclat de fer runique", "accomplir l'éveil de classe", "training.ground.class_evolution.lock_iron")
                || !InventoryProtection::confirmLockedMaterialUse(player, "arcane_dust", "Poussière arcanique", "accomplir l'éveil de classe", "training.ground.class_evolution.lock_dust"))
            {
                showTrainingResult("ÉVEIL ANNULÉ", "training.ground.class_evolution.locked", {"Les composants verrouillés restent dans ton sac."});
                continue;
            }
            if (CrossTrainingSystem::performClassEvolutionRitual(player, lines))
            {
                changed = true;
            }
            showTrainingResult("ÉVEIL DE CLASSE", "training.ground.class_evolution.done", lines);
            continue;
        }

        if (choice == 1)
        {
            if (hasWeaponUnlock || !weaponLevelReady)
            {
                continue;
            }
            if (!payTraining(player, weaponCost, "training.ground.weapon"))
            {
                continue;
            }
            unlockSkill(player, weaponUnlock);
            showTrainingResult(
                "SÉANCE TERMINÉE",
                "training.ground.weapon.done",
                {
                    "Séance : technique d'arme.",
                    "Déblocage : " + weaponUnlock.name + ".",
                    weaponUnlock.explanation,
                    "Le combat devrait avoir plus d'options que juste attaque normale / gros coup."
                }
            );
            changed = true;
        }
        else if (choice == 2)
        {
            if (knowsObservation || player.getLevel() < observationMinLevel)
            {
                continue;
            }
            if (!payTraining(player, observationCost, "training.ground.observation"))
            {
                continue;
            }
            player.unlockActiveSkill("combat_observation", "Observation tactique");
            showTrainingResult(
                "OBSERVATION APPRISE",
                "training.ground.observation.done",
                {
                    "Nouvelle compétence générale : Observation tactique.",
                    "En combat, ouvre Compétence de classe puis choisis Observation tactique.",
                    "Elle lit l'état de la cible et pose une faille/faiblesse courte au lieu de seulement faire plus de dégâts."
                }
            );
            changed = true;
        }
        else if (choice == 3)
        {
            if (knowsTemperatureDrill || player.getLevel() < temperatureMinLevel)
            {
                continue;
            }
            if (!payTraining(player, environmentCost, "training.ground.temperature"))
            {
                continue;
            }
            player.unlockPassiveSkill("temperature_drill", "Habitude chaleur / froid");
            player.refreshCareerSkillProgress();
            showTrainingResult(
                "PARCOURS VALIDÉ",
                "training.ground.temperature.done",
                {
                    "Passif appris : Habitude chaleur / froid.",
                    "Ce n'est pas une immunité, mais il compte dans les synergies d'environnement.",
                    "Avec assez de passifs compatibles, Résilience environnementale peut se déclencher."
                }
            );
            changed = true;
        }
        else if (choice == 4)
        {
            if (knowsTerrainDrill || player.getLevel() < terrainMinLevel)
            {
                continue;
            }
            if (!payTraining(player, environmentCost, "training.ground.terrain"))
            {
                continue;
            }
            player.unlockPassiveSkill("terrain_drill", "Habitude terrain difficile");
            player.refreshCareerSkillProgress();
            showTrainingResult(
                "PARCOURS VALIDÉ",
                "training.ground.terrain.done",
                {
                    "Passif appris : Habitude terrain difficile.",
                    "Il représente l'habitude des appuis compliqués, pas un bonus magique gratuit.",
                    "Il peut compléter d'autres passifs de résistance, température ou route."
                }
            );
            changed = true;
        }
        else if (choice == 5)
        {
            if (knowsFootworkDrill || player.getLevel() < footworkMinLevel)
            {
                continue;
            }
            if (!payTraining(player, sparringCost, "training.ground.footwork"))
            {
                continue;
            }
            player.unlockPassiveSkill("footwork_drill", "Appuis entraînés");
            showTrainingResult(
                "DUEL TERMINÉ",
                "training.ground.footwork.done",
                {
                    "Passif appris : Appuis entraînés.",
                    "Les attaques rapides gagnent un peu plus d'intérêt et une petite fenêtre défensive.",
                    "Le Coup de pied / repousser des actions tactiques devient aussi plus propre.",
                    "Ce passif ne remplace pas une classe agile, il rend seulement le rythme moins plat."
                }
            );
            changed = true;
        }
    }
}
