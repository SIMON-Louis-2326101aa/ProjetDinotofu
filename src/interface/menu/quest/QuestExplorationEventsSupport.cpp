// EN: Exploration chests, rare discoveries, city defense events, field NPC quest offers, mini-bosses, dangerous sites, and Hestia rescue operation.
// FR: Coffres d'exploration, découvertes rares, défense de ville, offres de quêtes PNJ, mini-boss, sites dangereux et opération de sauvetage d'Hestia.

#include "interface/menu/quest/QuestExplorationEventsSupport.hpp"
#include "interface/menu/quest/QuestExplorationSupport.hpp"
#include "interface/menu/quest/QuestMenuInternalSupport.hpp"
#include "interface/menu/quest/QuestPresentationSupport.hpp"
#include "interface/menu/quest/QuestStorySupport.hpp"

#include "adventure/flavor/ExplorationBiomeFlavor.hpp"
#include "core/Console.hpp"
#include "economy/Money.hpp"
#include "economy/shop/ShopTransactionSystem.hpp"
#include "entity/MonsterCatalog.hpp"
#include "interface/TerminalInterface.hpp"
#include "interface/menu/common/MessageScreen.hpp"
#include "interface/menu/inventory/InventoryProtection.hpp"
#include "interface/model/MenuScreen.hpp"
#include "item/material/MaterialCatalog.hpp"
#include "progression/bestiary/BestiaryRuntimeProgress.hpp"
#include "quest/QuestCatalog.hpp"
#include "story/HestiaMissingPersonQuestSystem.hpp"
#include "story/StoryCampaign.hpp"

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

using QuestMenuInternalSupport::appendDeadlineLine;
using QuestMenuInternalSupport::askChoiceScreen;
using QuestMenuInternalSupport::askQuestOfferDecision;
using QuestMenuInternalSupport::clientQuestAcceptedDialogueLines;
using QuestMenuInternalSupport::maybeTriggerLegendaryMerchantEncounter;
using QuestMenuInternalSupport::prepareQuestForAcceptance;
using QuestMenuInternalSupport::runTrackedExplorationWave;
using QuestMenuInternalSupport::showExplorationNotice;
using QuestMenuInternalSupport::toLowerChoiceText;

namespace QuestExplorationEvents
{
    using namespace QuestStorySupport;
    using namespace QuestPresentationSupport;

    bool chestClassContainsAny(const Player& player, const std::vector<std::string>& needles)
    {
        const std::string classText = toLowerChoiceText(player.getType());
        for (const std::string& needle : needles)
        {
            if (classText.find(toLowerChoiceText(needle)) != std::string::npos)
            {
                return true;
            }
        }
        return false;
    }

    bool playerHasChestTool(const Player& player)
    {
        const Inventory& inventory = player.getInventory();
        return inventory.countMaterialById("rusted_metal_fragment") > 0
            || inventory.countMaterialById("weak_repair_kit") > 0
            || inventory.countMaterialById("medium_repair_kit") > 0
            || inventory.countMaterialById("big_repair_kit") > 0
            || inventory.countMaterialById("tinkerer_complete_repair_kit") > 0
            || inventory.countMaterialById("small_repair_kit") > 0
            || inventory.countMaterialById("reinforced_repair_kit") > 0;
    }

    std::string consumeImprovisedChestToolIfNeeded(Player& player)
    {
        Inventory& inventory = player.getInventory();
        if (inventory.countMaterialById("rusted_metal_fragment") > 0)
        {
            if (!InventoryProtection::confirmLockedMaterialUse(
                    player,
                    "rusted_metal_fragment",
                    "Fragment de métal rouillé",
                    "consommer ce fragment comme outil improvisé pour le coffre",
                    "exploration.chest.locked_improvised_tool"
                ))
            {
                return "Outil improvisé verrouillé conservé : la tentative continue sans le consommer.";
            }
            if (inventory.removeMaterialQuantityById("rusted_metal_fragment", 1))
            {
                return "Outil improvisé consommé : fragment métallique rouillé x1.";
            }
        }
        return "Aucun outil consommé : la classe ou le matériel déjà adapté suffit pour cette tentative.";
    }

    int chestOpeningGoldMultiplier(int methodChoice)
    {
        if (methodChoice == 3) return 86; // Force : parfois le contenu fragile prend cher.
        if (methodChoice == 4) return 82; // Prudence : moins de risque, mais fouille moins agressive.
        if (methodChoice == 2) return 112; // Crochetage/observation : meilleur accès aux caches propres.
        return 100;
    }

    std::vector<std::string> buildChestMethodLines(const Player& player)
    {
        std::vector<std::string> lines;
        lines.push_back("Un coffre est posé là, presque trop calmement.");
        lines.push_back("Tous les coffres ne sont pas fermés à clef : certains sont déjà entrouverts, piégés, vides ou juste suspects.");
        lines.push_back("Ta méthode change surtout le risque de piège, de casse et la qualité de la fouille.");
        if (chestClassContainsAny(player, {"voleur", "roublard", "brigand", "assassin", "rôdeur", "rodeur", "trappeur"}))
        {
            lines.push_back("Profil utile : ton style aide pour observer/crocheter sans tout casser.");
        }
        if (chestClassContainsAny(player, {"forgeron", "bricoleur", "artificier", "alchim", "récupérateur", "recuperateur", "artisan"}))
        {
            lines.push_back("Profil utile : ton côté artisan aide à comprendre les mécanismes et les charnières.");
        }
        if (playerHasChestTool(player))
        {
            lines.push_back("Matériel utile détecté : fragment métallique ou kit pouvant servir d'outil improvisé.");
        }
        if (player.hasPassiveSkill("lock_reader"))
        {
            lines.push_back("Lecture acquise : tes observations de combat aident aussi à lire serrures, pièges et fausses ouvertures.");
        }
        return lines;
    }

    // EN: openExplorationChest declares or implements a focused behavior used by this module.
    // FR: openExplorationChest déclare ou implémente un comportement précis utilisé par ce module.
    void openExplorationChest(Player& player, Random& random, const ExplorationBiome& biome, const ExplorationIntensity& intensity, DifficultyMode difficulty, DeathRuleMode deathRule)
    {
        const bool lockReader = player.hasPassiveSkill("lock_reader");
        const bool nimbleOrThief = lockReader || chestClassContainsAny(player, {"voleur", "roublard", "brigand", "assassin", "rôdeur", "rodeur", "trappeur"});
        const bool craftSpecialist = chestClassContainsAny(player, {"forgeron", "bricoleur", "artificier", "alchim", "récupérateur", "recuperateur", "artisan"});
        const bool bruteSpecialist = chestClassContainsAny(player, {"barbare", "berserker", "briseur", "colosse", "orc", "guerrier", "chevalier"});
        const bool hasTool = playerHasChestTool(player);
        const bool hasWeapon = player.hasEquippedWeapon();

        int choice = askChoiceScreen(
            "COFFRE SUSPECT",
            "exploration.chest.choice",
            buildChestMethodLines(player),
            {
                {1, "Ouvrir normalement"},
                {2, "Observer / crocheter proprement"},
                {3, "Forcer avec arme ou outil"},
                {4, "Ouvrir très prudemment"},
                {0, "Le laisser tranquille"}
            },
            0,
            4
        );
        Console::clear();

        if (choice == 0)
        {
            showExplorationNotice(
                "COFFRE IGNORÉ",
                "exploration.chest.left",
                {"Tu décides que survivre vaut parfois mieux que satisfaire ta curiosité."}
            );
            return;
        }

        std::vector<std::string> methodLines;
        int trapThreshold = 16;
        int mimicThreshold = 28;
        int emptyThreshold = 42;
        int modestThreshold = 76;
        int rewardQuantityBonus = 0;
        bool alreadyUnlocked = false;

        if (choice == 2)
        {
            if (nimbleOrThief || craftSpecialist || hasTool)
            {
                trapThreshold -= 6;
                mimicThreshold -= 2;
                emptyThreshold -= 3;
                modestThreshold -= 5;
                rewardQuantityBonus = 1;
                methodLines.push_back("Méthode : observation/crochetage. Tu cherches les charnières, pièges et caches avant de tirer dessus.");
                if (lockReader)
                {
                    methodLines.push_back("Lecture des serrures et failles : l'expérience d'observation réduit le risque même sans être voleur pur.");
                }
                if (!nimbleOrThief && !craftSpecialist)
                {
                    methodLines.push_back(consumeImprovisedChestToolIfNeeded(player));
                }
            }
            else
            {
                trapThreshold += 8;
                mimicThreshold += 4;
                emptyThreshold += 2;
                methodLines.push_back("Méthode : crochetage improvisé sans vrai outil. C'est possible, mais franchement pas élégant.");
            }
        }
        else if (choice == 3)
        {
            if (!hasWeapon && !hasTool && !bruteSpecialist)
            {
                trapThreshold += 10;
                emptyThreshold += 6;
                methodLines.push_back("Méthode : forçage sans arme, sans outil et sans vrai profil de force. Le coffre prend ça personnellement.");
            }
            else
            {
                trapThreshold += bruteSpecialist ? 2 : 6;
                mimicThreshold -= 3;
                emptyThreshold += 4;
                rewardQuantityBonus = -1;
                methodLines.push_back("Méthode : forçage. Rapide, utile si c'est déjà fragile, mais le contenu peut souffrir.");
            }
        }
        else if (choice == 4)
        {
            trapThreshold -= 8;
            mimicThreshold -= 4;
            emptyThreshold += 8;
            modestThreshold += 6;
            rewardQuantityBonus = -1;
            methodLines.push_back("Méthode : prudence maximale. Tu limites le risque, mais tu n'oses pas fouiller les caches les plus agressives.");
        }
        else
        {
            methodLines.push_back("Méthode : ouverture normale. Simple, pas forcément stupide : certains coffres ne sont même pas verrouillés.");
        }

        trapThreshold = std::clamp(trapThreshold, 5, 34);
        mimicThreshold = std::clamp(std::max(mimicThreshold, trapThreshold + 3), trapThreshold + 3, 45);
        emptyThreshold = std::clamp(std::max(emptyThreshold, mimicThreshold + 4), mimicThreshold + 4, 62);
        modestThreshold = std::clamp(std::max(modestThreshold, emptyThreshold + 10), emptyThreshold + 10, 92);

        if (random.between(1, 100) <= (choice == 4 ? 18 : 11))
        {
            alreadyUnlocked = true;
            methodLines.push_back("Surprise correcte : le coffre n'était pas fermé. La méthode sert surtout à ne pas le manipuler n'importe comment.");
        }

        int roll = random.between(1, 100);
        if (alreadyUnlocked)
        {
            roll = std::max(roll, emptyThreshold + 1);
        }

        if (!methodLines.empty())
        {
            showExplorationNotice("MÉTHODE DE COFFRE", "exploration.chest.method", methodLines);
        }

        if (roll <= trapThreshold)
        {
            int damage = std::min(random.between(5, 18 + player.getLevel()), std::max(0, player.getHp() - 1));
            if (choice == 4)
            {
                damage = damage * 65 / 100;
            }
            else if (choice == 3)
            {
                damage = damage * 115 / 100;
            }
            if (damage > 0)
            {
                player.takeDamage(damage);
                std::vector<std::string> trapLines = {
                    "Un mécanisme claque.",
                    "Méthode utilisée : " + std::to_string(choice) + ".",
                    "Tu prends " + std::to_string(damage) + " dégâts, mais tu restes debout."
                };
                if (random.between(1, 100) <= 18)
                {
                    applyExplorationCurse(
                        player,
                        "haunted_chest_echo",
                        "Écho de coffre envouté",
                        "Coffre suspect de " + biome.name,
                        "Le piège n'a pas seulement touché la peau : il a laissé une petite trace de possession d'objet.",
                        "diagnostic niveau 1, puis rite court ou destruction de l'objet source si la trace revient.",
                        "luck,equipment,spirit",
                        1,
                        2,
                        false,
                        0,
                        5,
                        1,
                        false,
                        trapLines
                    );
                }
                showExplorationNotice(
                    "PIÈGE",
                    "exploration.chest.trap",
                    trapLines
                );
            }
            else
            {
                showExplorationNotice("PIÈGE", "exploration.chest.trap_no_damage", {"Un mécanisme claque, mais tu restes hors de portée."});
            }
        }
        else if (roll <= mimicThreshold)
        {
            showExplorationNotice(
                "MIMIC",
                "exploration.chest.mimic",
                {"Le coffre se déplie d'un coup. Ce n'était pas un coffre. Mimic.", "Bonne nouvelle relative : le forcer pouvait au moins l'énerver avant qu'il te morde."}
            );
            simulateUnexpectedExplorationFight(player, random, biome, intensity, difficulty, deathRule);
            int baseGold = random.between(8, 24 + player.getLevel() * 2);
            baseGold = baseGold * chestOpeningGoldMultiplier(choice) / 100;
            int gold = applyExplorationGoldReward(std::max(1, baseGold), player, intensity, difficulty, 1);
            player.getInventory().earnEconomyUnits(gold);
            player.refreshCurrencyTitles();
            std::vector<std::string> mimicLines = {"Dans les restes visqueux, tu récupères " + Money::formatEconomyUnits(gold) + "."};
            if (random.between(1, 100) <= 16)
            {
                applyExplorationCurse(
                    player,
                    "mimic_bite_memory",
                    "Mémoire de morsure",
                    "Mimic de " + biome.name,
                    "La morsure continue d'exister dans les réflexes du personnage, comme si le coffre mordait encore après sa mort.",
                    "diagnostic ciblé esprit ou santé, puis exorcisme progressif à l'église.",
                    "health,spirit,precision",
                    1,
                    3,
                    true,
                    4,
                    8,
                    2,
                    false,
                    mimicLines
                );
            }
            showExplorationNotice(
                "RESTES DU MIMIC",
                "exploration.chest.mimic.reward",
                mimicLines
            );
        }
        else if (roll <= emptyThreshold)
        {
            showExplorationNotice("COFFRE VIDE", "exploration.chest.empty", {"Le coffre est vide. Quelqu'un a déjà eu l'idée avant toi.", "Au moins, cette fois, le coffre ne t'a pas expliqué sa philosophie avec des dents."});
        }
        else if (roll <= modestThreshold)
        {
            int baseGold = random.between(8, 30 + player.getLevel() * 3);
            baseGold = baseGold * chestOpeningGoldMultiplier(choice) / 100;
            int gold = applyExplorationGoldReward(std::max(1, baseGold), player, intensity, difficulty, 1);
            player.getInventory().earnEconomyUnits(gold);
            player.refreshCurrencyTitles();
            const int quantity = std::max(1, applyExplorationQuantityBonus(1 + std::max(0, rewardQuantityBonus), intensity));
            std::vector<std::string> rewardLines = {
                alreadyUnlocked ? "Le coffre était déjà ouvert, mais personne n'avait regardé assez correctement." : "Le coffre est réel, mais son contenu reste modeste.",
                "Argent gagné : " + Money::formatEconomyUnits(gold),
                addExplorationMaterial(player, biome.commonMaterialId, quantity, chooseExplorationQuality(random, true))
            };
            if (random.between(1, 100) <= 8)
            {
                rewardLines.push_back("Un bracelet rouillé colle une seconde à ton gant. Il retombe tout seul, mais le métal a laissé une sensation de froid.");
                applyExplorationCurse(
                    player,
                    "cursed_equipment_whisper",
                    "Murmure d'équipement maudit",
                    "Coffre d'équipement de " + biome.name,
                    "Un petit objet porteur de trace a touché l'équipement avant de tomber. La source doit être identifiée avant destruction sûre.",
                    "diagnostic total, objet source identifié, puis destruction contrôlée à l'église.",
                    "equipment,luck,corruption",
                    1,
                    2,
                    false,
                    0,
                    6,
                    0,
                    false,
                    rewardLines,
                    false,
                    0,
                    false
                );
            }
            showExplorationNotice("COFFRE MODESTE", "exploration.chest.modest", rewardLines);
        }
        else
        {
            int baseGold = random.between(35 + player.getLevel() * 3, 90 + player.getLevel() * 8);
            baseGold = baseGold * chestOpeningGoldMultiplier(choice) / 100;
            int gold = applyExplorationGoldReward(std::max(1, baseGold), player, intensity, difficulty, 2);
            player.getInventory().earnEconomyUnits(gold);
            player.refreshCurrencyTitles();
            const int quantity = std::max(1, applyExplorationQuantityBonus(1 + std::max(0, rewardQuantityBonus), intensity));
            std::vector<std::string> rewardLines = {
                alreadyUnlocked ? "Le coffre n'était pas fermé : le vrai gain vient de la fouille propre." : "Le coffre est réel, et pour une fois il n'a pas décidé de te mordre.",
                "Argent gagné : " + Money::formatEconomyUnits(gold),
                addExplorationMaterial(player, biome.rareMaterialId, quantity, chooseExplorationQuality(random, true))
            };
            if (choice == 2 && (nimbleOrThief || craftSpecialist) && random.between(1, 100) <= 28)
            {
                rewardLines.push_back(addExplorationMaterial(player, biome.commonMaterialId, 1, chooseExplorationQuality(random, true)));
                rewardLines.push_back("Bonus méthode : l'ouverture propre révèle un petit double fond.");
            }
            if (random.between(1, 100) <= 12)
            {
                rewardLines.push_back("Une boucle d'armure sans propriétaire tinte comme si elle avait reconnu ton sac.");
                applyExplorationCurse(
                    player,
                    "cursed_equipment_whisper",
                    "Murmure d'équipement maudit",
                    "Coffre intact de " + biome.name,
                    "Un vestige d'équipement cherche à se faire porter sans être équipé. La trace vise surtout les gestes et le matériel.",
                    "diagnostic total, objet source identifié, puis destruction contrôlée à l'église.",
                    "equipment,precision,corruption",
                    1,
                    2,
                    false,
                    0,
                    0,
                    0,
                    false,
                    rewardLines,
                    false,
                    0,
                    true
                );
            }
            showExplorationNotice("COFFRE INTACT", "exploration.chest.good", rewardLines);
        }
    }

    void startCityRepairCrisis(Player& player, Random& random, const std::string& cause, std::vector<std::string>& lines)
    {
        const int currentRepairDays = player.getInventory().countMaterialById("city_repair_days_marker");
        if (currentRepairDays > 0)
        {
            lines.push_back("Ville : une crise est déjà en cours, les réparations ne sont pas empilées gratuitement.");
            lines.push_back("Réparations restantes : " + std::to_string(currentRepairDays) + " jour(s).");
            return;
        }

        const int repairDays = std::clamp(random.between(3, 21), 3, 21);
        player.getInventory().addMaterial(MaterialCatalog::createById("city_repair_days_marker", repairDays));
        player.getInventory().addMaterial(MaterialCatalog::createById("city_damage_notice", 1));
        lines.push_back("Conséquence : " + cause + ".");
        lines.push_back("La ville entre en réparations pendant " + std::to_string(repairDays) + " jour(s). Maximum prévu : 3 semaines.");
        lines.push_back("Pendant ce temps, presque toutes les boutiques ferment ; l'auberge, l'église, le bureau de ville et 1-2 comptoirs du jour restent accessibles.");
        lines.push_back("Les demandes locales deviennent surtout : réparer, récolter des ressources, garder les échoppes et remettre les rues en état.");
    }

    void triggerRareCityDefenseEvent(Player& player, Random& random, const ExplorationBiome& biome, const ExplorationIntensity& intensity, DifficultyMode difficulty, DeathRuleMode deathRule)
    {
        int choice = askChoiceScreen(
            "APPEL DE LA VILLE",
            "exploration.rare.city_defense",
            {
                "Un messager arrive à bout de souffle : une menace fonce vers la ville pendant que les gardes tiennent déjà plusieurs rues.",
                "Ce n'est pas un événement banal de tableau de quêtes. Si la défense échoue, les boutiques fermeront pendant les réparations.",
                "La guilde promet de noter chaque aide, mais personne ne garantit que la ville restera intacte."
            },
            {{1, "Revenir défendre la ville"}, {0, "Continuer l'exploration"}},
            0,
            1
        );
        Console::clear();

        if (choice == 0)
        {
            std::vector<std::string> lines = {
                "Tu ne peux pas être partout. La décision est logique... mais la ville encaisse sans toi."
            };
            startCityRepairCrisis(player, random, "défense de ville non assurée", lines);
            showExplorationNotice("VILLE ENDOMMAGÉE", "exploration.rare.city_defense.refused", lines);
            return;
        }

        showExplorationNotice(
            "DÉFENSE DE VILLE",
            "exploration.rare.city_defense.start",
            {
                "Tu reviens vers les portes. Les marchands ferment déjà leurs volets, les prêtres tirent les blessés derrière les bancs.",
                "Cette fois, le but n'est pas de farmer : il faut empêcher la ville de perdre ses comptoirs."
            }
        );

        std::vector<Monster> cityAttackers;
        const int attackerCount = random.between(3, 6);
        for (int i = 0; i < attackerCount; ++i)
        {
            cityAttackers.push_back(createExplorationMonsterForBiome(player, random, biome, intensity));
        }

        const bool victory = runTrackedExplorationWave(
            player,
            random,
            difficulty,
            deathRule,
            cityAttackers,
            "Défense de ville : menace venue de " + biome.name
        );

        if (victory)
        {
            const int rewardGold = applyExplorationGoldReward(random.between(40 + player.getLevel() * 2, 90 + player.getLevel() * 4), player, intensity, difficulty, 2);
            player.getInventory().earnEconomyUnits(rewardGold);
            player.refreshCurrencyTitles();
            player.getInventory().addMaterial(MaterialCatalog::createById("city_defense_medal", 1));
            player.getInventory().addMaterial(MaterialCatalog::createById("city_service_stamp", 1));
            const int previousGratitudeDays = player.getInventory().countMaterialById("city_defense_gratitude_days_marker");
            if (previousGratitudeDays > 0)
            {
                player.getInventory().removeMaterialQuantityById("city_defense_gratitude_days_marker", previousGratitudeDays);
            }
            const int gratitudeDays = std::min(10, previousGratitudeDays + random.between(5, 7));
            player.getInventory().addMaterial(MaterialCatalog::createById("city_defense_gratitude_days_marker", gratitudeDays));
            std::vector<std::string> lines = {
                "La ligne tient. Quelques vitrines sont abîmées, mais la ville ne bascule pas en état de réparation générale.",
                "Attestation obtenue : défense de ville x1.",
                "Tampon de service municipal x1.",
                "Reconnaissance locale : certains commerçants feront une petite remise pendant " + std::to_string(gratitudeDays) + " jour(s).",
                "Limite : la gratitude commerciale ne dépasse jamais 10 jours, même si la ville te doit une fière chandelle.",
                "Prime de défense : " + Money::formatEconomyUnits(rewardGold) + "."
            };
            appendCombatQuestProgressLine(player, 2, "Défense de ville", lines, "La défense de ville fait progresser certains contrats de protection");
            showExplorationNotice("VILLE DÉFENDUE", "exploration.rare.city_defense.victory", lines);
            return;
        }

        std::vector<std::string> lines = {
            "La défense ne suffit pas. Les habitants survivent, mais plusieurs rues doivent être reconstruites avant de rouvrir normalement."
        };
        startCityRepairCrisis(player, random, "défense de ville perdue", lines);
        showExplorationNotice("VILLE ABÎMÉE", "exploration.rare.city_defense.defeat", lines);
    }

    // EN: triggerRareExplorationDiscovery declares or implements a focused behavior used by this module.
    // FR: triggerRareExplorationDiscovery déclare ou implémente un comportement précis utilisé par ce module.
    void triggerRareExplorationDiscovery(Player& player, Random& random, const ExplorationBiome& biome, const ExplorationIntensity& intensity, DifficultyMode difficulty, DeathRuleMode deathRule)
    {
        int roll = random.between(1, 100);

        if (roll <= 10)
        {
            triggerRareCityDefenseEvent(player, random, biome, intensity, difficulty, deathRule);
            return;
        }

        if (roll <= 22)
        {
            std::vector<std::string> lines = {
                "Un filon / bouquet intact a survécu aux passages précédents.",
                "Tu prends le temps de récupérer proprement ce qui peut l'être.",
                addExplorationMaterial(player, biome.rareMaterialId, applyExplorationQuantityBonus(random.between(1, 2), intensity), chooseExplorationQuality(random, true)),
                addExplorationMaterial(player, biome.commonMaterialId, applyExplorationQuantityBonus(1, intensity), chooseExplorationQuality(random, true))
            };
            appendExplorationQuestProgressLine(player, biome, 2, lines, "Des notes d'exploration progressent grâce à cette découverte rare");
            showExplorationNotice("DÉCOUVERTE RARE", "exploration.rare.discovery.resource", lines);
            return;
        }

        if (roll <= 40)
        {
            int gold = applyExplorationGoldReward(random.between(45 + player.getLevel() * 4, 120 + player.getLevel() * 9), player, intensity, difficulty, 3);
            player.getInventory().earnEconomyUnits(gold);
            player.refreshCurrencyTitles();
            std::vector<std::string> lines = {
                "Une cache ancienne est dissimulée sous des marques presque effacées.",
                "Ce n'est pas un trésor de roi, mais ce n'est clairement pas une trouvaille normale.",
                "Argent gagné : " + Money::formatEconomyUnits(gold),
                addExplorationMaterial(player, biome.rareMaterialId, applyExplorationQuantityBonus(1, intensity), chooseExplorationQuality(random, true))
            };
            if (random.between(1, 100) <= 12)
            {
                lines.push_back("Sous les pièces, tu trouves un contrat trop propre pour son âge. Ton nom n'y est pas écrit, mais l'encre bouge quand même.");
                applyExplorationCurse(
                    player,
                    "oath_binding_trace",
                    "Trace de serment déplacé",
                    "Contrat ancien de " + biome.name,
                    "Un serment qui ne t'appartenait pas essaie pourtant de se faire reconnaître. Le problème n'est pas médical : il faut nommer puis briser la parole.",
                    "diagnostic total, témoignage de serment nommé, puis rupture du serment auprès de l'église.",
                    "social,spirit,health",
                    1,
                    2,
                    false,
                    0,
                    0,
                    0,
                    false,
                    lines,
                    false,
                    0,
                    true
                );
            }
            appendExplorationQuestProgressLine(player, biome, 1, lines, "Le journal d'exploration progresse grâce à cette cache");
            showExplorationNotice("CACHE ANCIENNE", "exploration.rare.discovery.cache", lines);
            return;
        }

        if (roll <= 58)
        {
            std::vector<std::string> lines = {
                "Tu trouves des traces parfaitement conservées.",
                "Elles ne donnent pas un objet immédiat, mais elles valent beaucoup pour les quêtes et le carnet de terrain."
            };
            recordBiomeFieldObservation(biome, "Trace rare conservée : " + biome.name + " révèle des présences locales plus anciennes que les rencontres normales.");
            appendExplorationQuestProgressLine(
                player,
                biome,
                3,
                lines,
                "Plusieurs notes de quête progressent grâce à ces traces",
                "Tu notes mentalement le lieu : ce genre de trace intéresserait clairement une guilde ou un client."
            );
            if (random.between(1, 100) <= 14)
            {
                applyExplorationCurse(
                    player,
                    "unread_legend_weight",
                    "Poids d'une légende non lue",
                    "Trace ancienne de " + biome.name,
                    "Le personnage a touché une histoire qui ne veut pas rester simple rumeur. Elle pèse surtout dans les rêves et les regards.",
                    "retrouver la légende correspondante en bibliothèque, lire la contre-version, puis laisser les archives refermer l'histoire.",
                    "sleep,spirit,social",
                    1,
                    2,
                    true,
                    5,
                    0,
                    0,
                    false,
                    lines,
                    false,
                    0,
                    true
                );
            }
            showExplorationNotice("TRACES CONSERVÉES", "exploration.rare.discovery.traces", lines);
            return;
        }

        if (roll <= 76)
        {
            std::vector<std::string> lines = {
                "Une petite anomalie de matériaux pulse au sol.",
                "Tu n'en comprends pas tout, mais tu arrives à détacher un résidu stable.",
                addExplorationMaterial(player, "variation_residue", applyExplorationQuantityBonus(1, intensity), chooseExplorationQuality(random, true))
            };
            if (random.between(1, 100) <= 18)
            {
                applyExplorationCurse(
                    player,
                    "anchored_relic_shadow",
                    "Ombre d'objet lié",
                    "Reliquat instable de " + biome.name,
                    "Un objet invisible semble avoir choisi le personnage comme nouveau coffret. L'église peut le comprendre, pas forcément le retirer.",
                    "retrouver ou reconstituer l'objet source, puis le détruire dans un cercle sûr au lieu de l'exorciser directement.",
                    "equipment,corruption,luck",
                    2,
                    2,
                    false,
                    0,
                    0,
                    0,
                    false,
                    lines,
                    false,
                    0,
                    true
                );
            }
            appendExplorationQuestProgressLine(player, biome, 2, lines, "Les notes d'exploration progressent grâce à l'anomalie");
            showExplorationNotice("ANOMALIE DE MATÉRIAUX", "exploration.rare.discovery.anomaly", lines);
            return;
        }

        if (roll <= 90)
        {
            showExplorationNotice(
                "SILENCE FISSURÉ",
                "exploration.rare.discovery.boss_trace",
                {
                    "Le silence se fissure autour de toi.",
                    "Le carnet des boss ne grave aucun nom complet, mais ses pages tremblent comme devant une présence éveillée.",
                    "Trace perçue : " + ExplorationBiomeFlavor::bossTrace(biome.name) + "."
                }
            );

            ExplorationBossUnlockResult bossTrace = tryUnlockExplorationBossVariation(player, random, false, biome.name);
            std::vector<std::string> registryLines = {
                bossTrace.line,
                "Nom : ???",
                "Statut : emplacement approximatif découvert par exploration rarissime."
            };
            appendExplorationQuestProgressLine(
                player,
                biome,
                2,
                registryLines,
                "La trace de boss fait progresser les notes d'exploration"
            );
            showExplorationNotice(
                "REGISTRE DES BOSS",
                bossTrace.unlocked ? "exploration.rare.discovery.boss_trace.new" : "exploration.rare.discovery.boss_trace.old",
                registryLines
            );
            return;
        }

        showExplorationNotice(
            "DÉCOUVERTE RARISSIME",
            "exploration.rare.discovery.predator",
            {
                "Quelque chose t'a vu avant que tu ne le voies.",
                "Ton instinct refuse de rester, mais la chose est déjà trop proche : les armes doivent parler."
            }
        );

        Monster hunter = createExplorationMonsterForBiome(player, random, biome, intensity);
        bool victory = runTrackedExplorationWave(
            player,
            random,
            difficulty,
            deathRule,
            std::vector<Monster>{hunter},
            "Découverte rarissime : prédateur de " + biome.name
        );

        if (victory)
        {
            std::vector<std::string> lines = {
                addExplorationMaterial(player, biome.rareMaterialId, applyExplorationQuantityBonus(1, intensity), "exceptional")
            };
            appendExplorationQuestProgressLine(player, biome, 3, lines, "Le journal d'exploration progresse après cette rencontre rarissime");
            showExplorationNotice("RÉCOMPENSE DU PRÉDATEUR", "exploration.rare.discovery.predator.reward", lines);
        }
    }

    Quest buildNpcQuestByRoll(Player& player, int roll, std::string& intro, const std::string& biomeName)
    {
        if (!biomeName.empty())
        {
            std::vector<std::string> clients = {
                "Villageois nerveux", "Marchand inquiet", "Prunigil le marchand", "Forgeron", "Alchimiste", "Vendeur de composants",
                "Vendeur de matériaux", "Herboriste", "Armurier", "Vendeur d'armes", "Vendeur de consommables", "Bibliothécaire",
                "Sœur Cléria", "Père Lior", "Noé le sonneur",
                "Batia des barques", "Malo du quai bleu", "Ysée la brumeuse",
                "Tarek le carrier", "Blanche des fossiles", "Gorin au marteau pâle",
                "Niko sous le pont", "Vera aux dettes", "Gilda la troqueuse",
                "Rosalie des statues", "Ilan le jardinier muet", "Dame Séraphine"
            };

            std::string client = clients[std::clamp(roll, 1, static_cast<int>(clients.size())) - 1];
            intro = client + " te confie une demande liée à " + biomeName + ". Ce n'est pas un contrat officiel : plutôt un pourparler griffonné à la hâte.";
            return QuestCatalog::createBiomeRequest(player.getLevel(), biomeName, client);
        }

        if (roll == 1)
        {
            intro = "Un villageois nerveux t'intercepte avant que tu ne repartes.";
            return QuestCatalog::createVillagerMonsterFearRequest(player.getLevel());
        }

        if (roll == 2)
        {
            intro = biomeName.empty()
                ? "Un marchand inquiet te fait signe depuis le bord de la route."
                : "Un marchand inquiet s'est visiblement perdu jusque dans cette zone.";
            return QuestCatalog::createMerchantDeliveryRequest(player.getLevel());
        }

        if (roll == 3)
        {
            intro = biomeName.empty()
                ? "Le forgeron semble avoir besoin d'un service rapide."
                : "Un forgeron itinérant inspecte les environs et cherche des matériaux exploitables.";
            return QuestCatalog::createForgemasterMaterialRequest(player.getLevel());
        }

        if (roll == 4)
        {
            intro = biomeName.empty()
                ? "L'alchimiste surgit avec une liste d'ingrédients griffonnée de travers."
                : "Un alchimiste fouille la zone avec beaucoup trop d'enthousiasme.";
            return QuestCatalog::createAlchemistIngredientRequest(player.getLevel());
        }

        if (roll == 5)
        {
            intro = biomeName.empty()
                ? "Un vendeur de composants t'appelle avec un bocal vide à la main."
                : "Un vendeur de composants observe les traces de monstres avec un sourire commercial.";
            return QuestCatalog::createMonsterMaterialVendorRequest(player.getLevel());
        }

        if (roll == 6)
        {
            intro = biomeName.empty()
                ? "Un vendeur de matériaux cherche quelqu'un qui n'a pas peur de fouiller les restes."
                : "Un vendeur de matériaux te demande si tu comptes vraiment laisser tout ça au sol.";
            return QuestCatalog::createMaterialVendorRequest(player.getLevel());
        }

        if (roll == 7)
        {
            intro = biomeName.empty()
                ? "Une herboriste te demande de surveiller les plantes avant qu'elles ne fanent."
                : "Une herboriste reconnaît plusieurs plantes du biome et te propose une demande.";
            return QuestCatalog::createHerbalistRequest(player.getLevel());
        }

        if (roll == 8)
        {
            intro = biomeName.empty()
                ? "Un armurier cherche des pièces assez solides pour arrêter autre chose que du vent."
                : "Un armurier inspecte les dangers du coin et comprend vite ce qu'il lui manque.";
            return QuestCatalog::createArmorerRequest(player.getLevel());
        }

        if (roll == 9)
        {
            intro = biomeName.empty()
                ? "Un vendeur d'armes a besoin de matériaux avant que ses clients ne deviennent agressifs."
                : "Un vendeur d'armes itinérant pense que cette zone cache de bons composants.";
            return QuestCatalog::createWeaponVendorRequest(player.getLevel());
        }

        if (roll == 10)
        {
            intro = biomeName.empty()
                ? "Un vendeur de consommables manque d'ingrédients et essaie de ne pas paniquer."
                : "Un vendeur de consommables cherche des ingrédients avant que sa réserve ne devienne une blague.";
            return QuestCatalog::createConsumableVendorRequest(player.getLevel());
        }

        if (roll == 11)
        {
            Quest quest;
            quest.id = "church_cursed_patient_" + std::to_string(player.getWorldDaysElapsed()) + "_" + std::to_string(player.getLevel());
            quest.rank = player.getLevel() >= 25 ? "C" : "D";
            quest.title = "Patient marqué à accompagner";
            quest.origin = "PNJ notable";
            quest.client = "Sœur Maëlys l'exorciste";
            quest.location = "Église et exorcisme";
            quest.objective = "Apporter de quoi aider un PNJ porteur d'une trace inconnue, sans prétendre connaître sa malédiction à sa place.";
            quest.objectiveType = "material";
            quest.targetFamily = "Malédiction de PNJ";
            quest.requiredMaterialId = "exorcism_incense";
            quest.requiredMaterialName = "Encens d'exorcisme";
            quest.requiredMaterialQuantity = 1;
            quest.rewardExperience = 18 + player.getLevel() * 2;
            quest.rewardGold = 55 + player.getLevel() * 3;
            quest.rewardMaterialId = "blessing_note";
            quest.rewardMaterialName = "Note de bénédiction";
            quest.rewardMaterialQuantity = 1;
            quest.rewardNote = "L'église note que les PNJ peuvent aussi porter des malédictions, mais leur diagnostic reste un travail séparé.";
            quest.target = 1;
            intro = "Sœur Maëlys te parle d'un patient non-joueur qui refuse d'entrer dans l'église. Elle ne donne pas son diagnostic : elle demande seulement de préparer le rite.";
            return quest;
        }

        if (roll == 12)
        {
            Quest quest;
            quest.id = "church_oath_witness_" + std::to_string(player.getWorldDaysElapsed()) + "_" + std::to_string(player.getLevel());
            quest.rank = player.getLevel() >= 35 ? "B" : "C";
            quest.title = "Témoin d'un serment qui serre trop";
            quest.origin = "PNJ notable";
            quest.client = "Père Orwan";
            quest.location = "Église et archives";
            quest.objective = "Aider l'église à préparer le dossier d'un PNJ lié par un serment étrange. Le but est d'enquêter, pas de frapper le patient.";
            quest.objectiveType = "material";
            quest.targetFamily = "Serment maudit";
            quest.requiredMaterialId = "sanctuary_wax_seal";
            quest.requiredMaterialName = "Sceau de cire sanctuaire";
            quest.requiredMaterialQuantity = 1;
            quest.rewardExperience = 28 + player.getLevel() * 2;
            quest.rewardGold = 70 + player.getLevel() * 4;
            quest.rewardMaterialId = "exorcist_note";
            quest.rewardMaterialName = "Note d'exorciste";
            quest.rewardMaterialQuantity = 1;
            quest.rewardNote = "Les serments maudits se brisent rarement avec une simple prière : il faut souvent une preuve, un témoin ou une condition précise.";
            quest.target = 1;
            intro = "Père Orwan prépare un dossier sur un PNJ lié par un serment. Il insiste : certaines malédictions sociales se soignent par vérité, pas par violence.";
            return quest;
        }

        intro = biomeName.empty()
            ? "Une bibliothécaire veut vérifier des notes de terrain avant de les classer."
            : "Une bibliothécaire de terrain prend des notes sur ce biome et te demande de vérifier une hypothèse.";
        return QuestCatalog::createLibrarianRequest(player.getLevel());
    }

    // EN: displayQuestOffer declares or implements a focused behavior used by this module.
    // FR: displayQuestOffer déclare ou implémente un comportement précis utilisé par ce module.
    void displayQuestOffer(Player& player, const Quest& offeredQuest, const std::string& intro)
    {
        std::vector<std::string> introLines;
        if (!intro.empty())
        {
            introLines.push_back(intro);
        }

        if (!player.getQuestLog().canAcceptPersonalQuestForClient(offeredQuest.client))
        {
            MessageScreen::show(
                "DEMANDE BLOQUÉE",
                "quest.event.offer.blocked",
                {
                    offeredQuest.client + " a déjà deux demandes actives dans ton journal.",
                    "Tant qu'au moins une de ses demandes n'est pas rendue, ce PNJ évite de t'en confier une autre."
                }
            );
            return;
        }

        int choice = askQuestOfferDecision("ÉVÉNEMENT DE QUÊTE", "quest.event.offer", player, offeredQuest, introLines);
        Console::clear();

        if (choice == 1)
        {
            Quest acceptedQuest = offeredQuest;
            prepareQuestForAcceptance(acceptedQuest, player.getWorldDaysElapsed());

            if (player.getQuestLog().addQuest(acceptedQuest))
            {
                player.rememberNpcFact(
                    acceptedQuest.client.empty() ? std::string("Contact inconnu") : acceptedQuest.client,
                    "quest_accepted",
                    acceptedQuest.id,
                    "Demande acceptée : " + acceptedQuest.title,
                    "interaction_directe",
                    player.getName(),
                    100,
                    3
                );
                player.getQuestLog().refreshMaterialDeliveryQuests(player.getInventory());
                std::vector<std::string> lines = {"Demande ajoutée au journal : " + acceptedQuest.title};
                std::vector<std::string> dialogue = clientQuestAcceptedDialogueLines(player, acceptedQuest);
                lines.insert(lines.end(), dialogue.begin(), dialogue.end());
                appendDeadlineLine(lines, acceptedQuest, player.getWorldDaysElapsed());
                MessageScreen::show("DEMANDE ACCEPTÉE", "quest.event.offer.accepted", lines);
            }
            else
            {
                MessageScreen::show(
                    "DEMANDE REFUSÉE PAR LE JOURNAL",
                    "quest.event.offer.failed",
                    {
                        "Impossible d'ajouter cette demande au journal.",
                        "Elle est peut-être déjà active ou incompatible avec tes demandes actuelles."
                    }
                );
            }
        }
        else
        {
            const std::string contact = offeredQuest.client.empty() ? std::string("Contact local") : offeredQuest.client;
            player.rememberNpcFact(
                contact,
                "quest_declined",
                offeredQuest.id,
                "Demande déclinée : " + offeredQuest.title,
                "interaction_directe",
                player.getName(),
                100,
                3
            );
            MessageScreen::show(
                "DEMANDE REFUSÉE",
                "quest.event.offer.declined",
                {"Tu refuses la demande pour l'instant.", "Le contact pourra s'en souvenir, sans considérer cela comme une promesse rompue."}
            );
        }
    }

    // EN: offerExplorationNpcQuest declares or implements a focused behavior used by this module.
    // FR: offerExplorationNpcQuest déclare ou implémente un comportement précis utilisé par ce module.
    void offerExplorationNpcQuest(Player& player, Random& random, const ExplorationBiome& biome)
    {
        std::string intro;
        Quest offeredQuest = buildNpcQuestByRoll(player, random.between(1, 26), intro, biome.name);
        displayQuestOffer(player, offeredQuest, intro);
    }

    // EN: simulateExplorationMiniBoss declares or implements a focused behavior used by this module.
    // FR: simulateExplorationMiniBoss déclare ou implémente un comportement précis utilisé par ce module.
    void simulateExplorationMiniBoss(Player& player, Random& random, const ExplorationBiome& biome, const ExplorationIntensity& intensity, DifficultyMode difficulty, DeathRuleMode deathRule)
    {
        const bool giantSlimeEncounter = player.getLevel() >= 4 && random.between(1, 100) <= 12;
        bool evolved = !giantSlimeEncounter && random.between(1, 100) <= 45;
        std::string miniBossName = giantSlimeEncounter
            ? "Géant slime des quatre divisions"
            : ExplorationBiomeFlavor::miniBossName(biome.name, evolved);
        std::string questFamily = giantSlimeEncounter
            ? "Mini-boss / slime à divisions successives"
            : ExplorationBiomeFlavor::miniBossQuestFamily(biome.name, evolved);

        Monster miniBoss = giantSlimeEncounter
            ? MonsterCatalog::createGiantSlimeMiniBoss(std::max(4, player.getLevel() + random.between(0, 2)))
            : createExplorationEliteForBiome(player, random, biome, intensity);

        std::vector<std::string> introLines = {
            "L'air se tasse autour de toi.",
            "Mini-boss d'exploration : " + miniBossName + ".",
            "Forme rencontrée : " + miniBoss.getName() + " [niveau " + std::to_string(miniBoss.getLevel()) + "].",
            "Zone : " + biome.name + " | Approche : " + intensity.name + "."
        };

        if (giantSlimeEncounter)
        {
            introLines.push_back("Quatre noyaux sont emboîtés dans sa masse : Géant slime, Gros slime, Slime, Petit slime, puis Âme du slime.");
            introLines.push_back("Chaque sous-forme se divisera à son tour. Les dégâts restent modérés, mais la file ennemie risque de déborder.");
        }
        else if (evolved)
        {
            introLines.push_back("Cette chose ressemble à une version évoluée d'un monstre local.");
        }

        showExplorationNotice("MINI-BOSS D'EXPLORATION", "exploration.miniboss.intro", introLines);

        bool victory = runTrackedExplorationWave(
            player,
            random,
            difficulty,
            deathRule,
            std::vector<Monster>{miniBoss},
            "Mini-boss d'exploration : " + miniBossName
        );

        if (!victory)
        {
            return;
        }

        std::vector<std::string> rewardLines = {
            addExplorationMaterial(
                player,
                giantSlimeEncounter ? "slime_residue" : (evolved ? biome.rareMaterialId : biome.commonMaterialId),
                giantSlimeEncounter ? applyExplorationQuantityBonus(random.between(4, 7), intensity) : applyExplorationQuantityBonus(1, intensity),
                chooseExplorationQuality(random, giantSlimeEncounter || evolved)
            )
        };
        if (giantSlimeEncounter)
        {
            rewardLines.push_back("Le noyau principal s'est dissous après quatre étages complets de division.");
            rewardLines.push_back("Les Âmes de slime finales ont été comptées comme des invocations ennemies.");
        }

        int updated = player.getQuestLog().progressCombatQuestsByFamily(evolved ? 2 : 1, questFamily);
        if (updated > 0)
        {
            rewardLines.push_back("Des quêtes de combat progressent grâce à cette rencontre.");
        }

        showExplorationNotice("RÉCOMPENSE DU MINI-BOSS", "exploration.miniboss.reward", rewardLines);
    }

    // EN: simulateAfterCombatMiniBoss declares or implements a focused behavior used by this module.
    // FR: simulateAfterCombatMiniBoss déclare ou implémente un comportement précis utilisé par ce module.
    void simulateAfterCombatMiniBoss(Player& player, Random& random, DifficultyMode difficulty, DeathRuleMode deathRule)
    {
        bool evolved = random.between(1, 100) <= 35;
        std::string miniBossName = evolved ? "forme évoluée attirée par le sang" : "menace opportuniste";
        std::string questFamily = evolved ? "Mini-boss / menace évoluée" : "Élite / menace";

        int enemyCount = evolved ? random.between(1, 2) : 1;
        std::vector<Monster> monsters;

        for (int i = 0; i < enemyCount; ++i)
        {
            int levelOffset = evolved ? random.between(1, 4) : random.between(-1, 2);
            Monster monster = MonsterCatalog::createRandomMonsterForLevel(
                std::max(1, player.getLevel() + levelOffset),
                random
            );

            if (evolved)
            {
                monster = MonsterCatalog::createEvolvedVariant(monster, random);
            }

            monsters.push_back(monster);
        }

        int choice = askChoiceScreen(
            "ÉVÉNEMENT APRÈS-COMBAT",
            "exploration.after_combat.choice",
            {
                "Tu pensais pouvoir souffler, mais quelque chose a suivi le bruit du combat.",
                "Mini-boss détecté : " + miniBossName + ".",
                "La menace est trop proche pour être ignorée : il va falloir survivre."
            },
            {{1, "Affronter la menace"}, {0, "Tenter de l'éviter avant contact"}},
            0,
            1
        );
        Console::clear();

        if (choice == 0)
        {
            int escapeChance = evolved ? 45 : 65;
            if (random.between(1, 100) <= escapeChance)
            {
                showExplorationNotice(
                    "MENACE ÉVITÉE",
                    "exploration.after_combat.escaped",
                    {
                        "Tu t'éloignes avant que la menace ne verrouille vraiment ta position.",
                        "L'événement est évité, mais aucune récompense supplémentaire n'est obtenue."
                    }
                );
                return;
            }

            showExplorationNotice(
                "TROP TARD",
                "exploration.after_combat.escape_failed",
                {"La menace a déjà senti ta fatigue."}
            );
        }

        bool victory = runTrackedExplorationWave(
            player,
            random,
            difficulty,
            deathRule,
            monsters,
            "Événement après-combat : " + miniBossName
        );

        if (!victory)
        {
            return;
        }

        std::vector<std::string> resultLines = {
            "La menace attirée par le combat est repoussée.",
            evolved ? "Nature : forme évoluée / dangereuse." : "Nature : menace opportuniste."
        };

        appendCombatQuestProgressLine(
            player,
            evolved ? 2 : 1,
            questFamily,
            resultLines,
            "Le sang versé après l'embuscade fait avancer les contrats de chasse"
        );

        showExplorationNotice(
            "APRÈS-COMBAT STABILISÉ",
            "exploration.after_combat.result",
            resultLines
        );
    }

    // EN: openDangerousExplorationSite declares or implements a focused behavior used by this module.
    // FR: openDangerousExplorationSite déclare ou implémente un comportement précis utilisé par ce module.
    void openDangerousExplorationSite(Player& player, Random& random, const ExplorationBiome& biome, const ExplorationIntensity& intensity, DifficultyMode difficulty, DeathRuleMode deathRule)
    {
        int visitChoice = askChoiceScreen(
            "LIEU DANGEREUX",
            "exploration.dangerous_site.choice",
            {
                "Tu remarques un passage récent vers un lieu qui n'a clairement pas envie d'être visité.",
                "Lieu repéré : " + ExplorationBiomeFlavor::dangerousSiteName(biome.name) + ".",
                ExplorationBiomeFlavor::dangerousSiteWarning(biome.name),
                "L'air est trop lourd, les traces trop profondes, et ton instinct te conseille poliment de rentrer."
            },
            {{1, "Visiter quand même ce lieu dangereux"}, {0, "Ignorer l'endroit"}},
            0,
            1
        );
        Console::clear();

        if (visitChoice == 0)
        {
            showExplorationNotice(
                "LIEU IGNORÉ",
                "exploration.dangerous_site.ignored",
                {"Tu décides de ne pas offrir ton nom au premier trou suspect venu."}
            );
            return;
        }

        bool bossEntrance = random.between(1, 100) <= 35;

        if (!bossEntrance)
        {
            int fightChoice = askChoiceScreen(
                "EMBUSCADE NATURELLE",
                "exploration.dangerous_site.wave_choice",
                {
                    "Le lieu abrite une vague de gros monstres.",
                    "Ce n'est pas un simple détour : c'est une embuscade naturelle.",
                    "Tu reconnais assez la zone pour comprendre que ce danger appartient à " + biome.name + "."
                },
                {{1, "Tenter l'affrontement"}, {0, "Reculer maintenant"}},
                0,
                1
            );
            Console::clear();

            if (fightChoice == 0)
            {
                showExplorationNotice(
                    "REPLI",
                    "exploration.dangerous_site.wave_retreat",
                    {"Tu recules avant que la zone ne se referme sur toi."}
                );
                return;
            }

            std::vector<Monster> monsters;
            int enemyCount = random.between(2, 4);
            for (int i = 0; i < enemyCount; ++i)
            {
                monsters.push_back(createExplorationMonsterForBiome(player, random, biome, intensity));
            }

            bool victory = runTrackedExplorationWave(
                player,
                random,
                difficulty,
                deathRule,
                monsters,
                "Lieu dangereux : vague de " + biome.name
            );

            if (victory)
            {
                std::vector<std::string> rewardLines = {
                    addExplorationMaterial(player, biome.rareMaterialId, applyExplorationQuantityBonus(1, intensity), chooseExplorationQuality(random, true))
                };
                appendCombatQuestProgressLine(
                    player,
                    3,
                    "Menace avancée",
                    rewardLines,
                    "Des contrats de menace avancée progressent grâce à ce lieu"
                );
                showExplorationNotice("LIEU NETTOYÉ", "exploration.dangerous_site.wave_reward", rewardLines);
            }
            return;
        }

        int bossChoice = askChoiceScreen(
            "ENTRÉE DE BOSS",
            "exploration.dangerous_site.boss_choice",
            {
                "Ce n'est pas une simple tanière.",
                "C'est une entrée de boss.",
                "Description rapide : " + ExplorationBiomeFlavor::bossTrace(biome.name) + ",",
                "mais trop brouillée pour que le registre accepte son nom.",
                "Le sol vibre comme si une variation d'énergie anormale venait de respirer."
            },
            {{1, "Tenter l'affrontement malgré l'avertissement"}, {0, "Reculer et mémoriser l'entrée"}},
            0,
            1
        );
        Console::clear();

        if (bossChoice == 0)
        {
            int updated = progressExplorationQuests(player, biome.name, 1);
            std::vector<std::string> lines = {"Tu recules. Le registre note seulement : Boss potentiel — nom inconnu."};
            if (updated > 0)
            {
                lines.push_back("Des notes d'exploration progressent grâce à cette entrée mémorisée.");
            }
            showExplorationNotice("ENTRÉE MÉMORISÉE", "exploration.dangerous_site.boss_retreat", lines);
            return;
        }

        std::vector<std::string> bossLines = {
            "Tu franchis la limite... puis ton instinct te ramène brutalement en arrière.",
            "Le carnet des boss grave maintenant son sceau. Reviens par cette voie si tu veux vraiment l'affronter."
        };

        ExplorationBossUnlockResult bossTrace = tryUnlockExplorationBossVariation(player, random, true, biome.name);
        bossLines.push_back(bossTrace.line);
        if (bossTrace.unlocked)
        {
            bossLines.push_back("Nom : ???");
            bossLines.push_back("Statut : entrée approximative mémorisée après une découverte dangereuse rarissime.");
        }

        int updated = progressExplorationQuests(player, biome.name, 2);
        if (updated > 0)
        {
            bossLines.push_back("Des notes d'exploration progressent grâce à cette découverte dangereuse.");
        }

        if (random.between(1, 100) <= 22)
        {
            applyExplorationCurse(
                player,
                "boss_threshold_omen",
                "Présage de seuil",
                "Entrée de boss inconnue — " + biome.name,
                "Le personnage a touché une limite de boss sans l'affronter. Le seuil garde une copie imparfaite de son passage.",
                "retrouver l'entrée, effectuer un diagnostic total, puis affronter ou sceller la source selon le boss concerné.",
                "spirit,corruption,sleep",
                2,
                4,
                true,
                3,
                0,
                3,
                true,
                bossLines
            );
        }

        showExplorationNotice("REGISTRE DES BOSS", "exploration.dangerous_site.boss_register", bossLines);
    }



    std::string chooseHestiaResidenceAfterRescue(Player& player)
    {
        MenuScreen screen("PERSONNE RETROUVÉE", "exploration.hestia.residence");
        screen.addSubtitle("Où la mettre en sécurité ?");
        screen.addLine("La jeune fille est vivante, mais extrêmement faible. Elle ne répond presque pas et rien n'indique encore ce qu'elle est réellement.");
        screen.addLine("Ce choix n'est pas définitif : elle pourra plus tard rester avec toi, chez Diane ou dans ta maison.");
        screen.addOption(1, "La confier à Diane", "Diane la garde en sécurité à l'accueil de la guilde. Aucune visite obligatoire, aucune pénalité d'absence.", true, "exploration.hestia.residence.diane");
        screen.addOption(2, "La garder avec moi", "Elle reste dans ton groupe de proches et peut voyager avec toi.", true, "exploration.hestia.residence.party");
        screen.addOption(3, "La conduire à ma maison", player.getHomeState().owned ? "Elle y sera en sécurité et pourra cohabiter avec un conjoint." : "Tu ne possèdes pas encore de maison principale.", player.getHomeState().owned, "exploration.hestia.residence.home");

        const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choix invalide.");
        Console::clear();
        if (choice == 2) return "active_party";
        if (choice == 3 && player.getHomeState().owned) return "player_home";
        return "guild_diane";
    }

    void finishHestiaMissingPersonRescue(Player& player)
    {
        const std::string residence = chooseHestiaResidenceAfterRescue(player);
        if (!HestiaMissingPersonQuestSystem::completeRescue(player, residence, player.getHomeState().owned))
        {
            showExplorationNotice(
                "SAUVETAGE DÉJÀ RÉSOLU",
                "exploration.hestia.already_resolved",
                {"Cette disparition a déjà été résolue pour ce personnage."},
                false
            );
            return;
        }

        std::vector<std::string> lines = {
            "Au fond du sous-sol, tu trouves une jeune fille ligotée et enchaînée, inconsciente et au bord de la mort.",
            "Aucun signe ne permet de deviner qu'elle est liée à une divinité. Pour l'instant, c'est simplement une personne qu'il fallait sortir de là.",
            "Après les premiers soins, elle reste muette. Elle observe davantage qu'elle ne répond et ne semble pas comprendre elle-même ce qui lui est arrivé.",
            "Quête principale terminée : Une personne disparue.",
            "Son histoire personnelle n'est pas obligatoire : la confier à Diane ou la laisser vivre tranquillement chez toi ne bloque aucune progression."
        };
        if (residence == "guild_diane") lines.push_back("Résidence actuelle : auprès de Diane à la guilde.");
        else if (residence == "player_home") lines.push_back("Résidence actuelle : ta maison principale.");
        else lines.push_back("Résidence actuelle : elle voyage avec toi.");

        showExplorationNotice("PERSONNE RETROUVÉE", "exploration.hestia.rescued", lines, false);
    }

    void runHestiaMissingPersonOperation(Player& player, DifficultyMode difficulty, DeathRuleMode deathRule)
    {
        if (!HestiaMissingPersonQuestSystem::questActive(player))
        {
            showExplorationNotice(
                "PISTE INDISPONIBLE",
                "exploration.hestia.unavailable",
                {"Aucune disparition liée à cette piste n'est actuellement active dans le journal."},
                false
            );
            return;
        }

        std::vector<std::string> intro = HestiaMissingPersonQuestSystem::introLines(player);
        std::vector<std::string> approach = HestiaMissingPersonQuestSystem::approachLines(player);
        intro.insert(intro.end(), approach.begin(), approach.end());

        MenuScreen screen("UNE PERSONNE DISPARUE", "exploration.hestia.approach");
        screen.addSubtitle("Sous-sol abandonné — piste spéciale");
        for (const std::string& line : intro) screen.addLine(line);
        screen.addBackOption("Revenir plus tard", "exploration.hestia.back");
        screen.addOption(1, "Tenter l'infiltration", "Éviter le gros de la garde et atteindre directement la pièce fermée. Difficile, mais le combat peut être évité.", true, "exploration.hestia.stealth");
        screen.addOption(2, "Entrer de force", "Affronter les occupants du sous-sol et ouvrir ensuite la pièce où la disparue est retenue.", true, "exploration.hestia.frontal");

        const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choix invalide.");
        Console::clear();
        if (choice == 0) return;

        const int beforeDay = player.getWorldDaysElapsed();
        const int beforeUnit = player.getWorldDayProgressUnits();
        player.advanceWorldDayUnits(2);

        Random random;
        bool mustFight = choice == 2;
        if (choice == 1)
        {
            HestiaStealthAttempt attempt = HestiaMissingPersonQuestSystem::attemptStealth(player, random);
            attempt.lines.push_back(player.formatWorldTimeChange(beforeDay, beforeUnit));
            showExplorationNotice(
                attempt.success ? "INFILTRATION RÉUSSIE" : "INFILTRATION REPÉRÉE",
                attempt.success ? "exploration.hestia.stealth.success" : "exploration.hestia.stealth.failed",
                attempt.lines,
                false
            );
            if (attempt.success)
            {
                finishHestiaMissingPersonRescue(player);
                return;
            }
            mustFight = true;
        }

        if (!mustFight) return;

        const bool skeletons = HestiaMissingPersonQuestSystem::usesSkeletonVariant(player);
        std::vector<std::string> warningLines = HestiaMissingPersonQuestSystem::approachLines(player);
        warningLines.push_back(player.formatWorldTimeChange(beforeDay, beforeUnit));
        if (skeletons)
        {
            warningLines.push_back("Le crâne du squelette suicidaire est piégé : tant que tu n'as pas une ouverture propre, mieux vaut éviter d'y porter un coup direct.");
        }
        showExplorationNotice(
            skeletons ? "SOUS-SOL DES SQUELETTES" : "SOUS-SOL DES GOBELINS",
            skeletons ? "exploration.hestia.skeleton_warning" : "exploration.hestia.goblin_warning",
            warningLines,
            false
        );

        std::vector<Monster> defenders = HestiaMissingPersonQuestSystem::buildDefenderWave(player);
        const bool victory = runTrackedExplorationWave(
            player,
            random,
            difficulty,
            deathRule,
            defenders,
            "Sous-sol abandonné — personne disparue"
        );

        if (!victory || player.isDead())
        {
            showExplorationNotice(
                "RETRAIT DU SOUS-SOL",
                "exploration.hestia.rescue_failed",
                {
                    "La personne disparue n'est pas encore sortie du sous-sol.",
                    "La quête reste active : tu pourras revenir plus tard sans pénalité de délai ni perte de relation."
                },
                false
            );
            return;
        }

        finishHestiaMissingPersonRescue(player);
    }
}
