// EN: Black-market barter catalog and Bob & Maurice crate-trial event helpers for ShopMenu.
// FR: Catalogue de troc du marché noir et épreuve des caisses de Bob et Maurice pour ShopMenu.

#include "interface/menu/shop/ShopBarterAndTrialSupport.hpp"
#include "interface/menu/shop/ShopCatalogAndVendorSupport.hpp"

#include "combat/modes/pve/MonsterPveMode.hpp"
#include "core/Console.hpp"
#include "core/Random.hpp"
#include "economy/Money.hpp"
#include "economy/shop/ShopTransactionSystem.hpp"
#include "entity/Monster.hpp"
#include "interface/TerminalInterface.hpp"
#include "interface/menu/EquipmentMenu.hpp"
#include "interface/menu/common/MessageScreen.hpp"
#include "interface/model/MenuScreen.hpp"
#include "item/armor/ArmorCatalog.hpp"
#include "item/consumable/ConsumableCatalog.hpp"
#include "item/material/MaterialCatalog.hpp"
#include "item/weapon/WeaponCatalog.hpp"
#include "progression/bestiary/BestiaryRuntimeProgress.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace ShopMenuSupport
{
    std::vector<BarterRequirement> getBlackMarketBarterRequirements(const ShopItem& item)
    {
        const std::string id = item.getId();

        if (id == "experimental_damage_potion")
        {
            return {
                {"slime_residue", "Résidu de slime", 4},
                {"arcane_dust", "Poussière arcanique", 2}
            };
        }

        if (id == "smoke_escape_vial")
        {
            return {
                {"slime_residue", "Résidu de slime", 3},
                {"shadow_thread", "Fil d'ombre", 1}
            };
        }

        if (id == "major_healing_potion")
        {
            return {
                {"bitter_healing_leaf", "Feuille amère de soin", 6},
                {"mountain_blue_flower", "Fleur bleue de montagne", 1}
            };
        }

        if (id == "greater_defensive_potion")
        {
            return {
                {"rusted_metal_fragment", "Fragment de métal rouillé", 4},
                {"arcane_dust", "Poussière arcanique", 2}
            };
        }

        if (id == "balanced_throwing_knives")
        {
            return {
                {"rusted_metal_fragment", "Fragment de métal rouillé", 2},
                {"worn_leather_piece", "Morceau de cuir abîmé", 1}
            };
        }

        if (id == "barbed_arrows")
        {
            return {
                {"rusted_metal_fragment", "Fragment de métal rouillé", 2},
                {"wolf_fang", "Croc de loup", 1}
            };
        }

        if (id == "piercing_bolts")
        {
            return {
                {"rusted_metal_fragment", "Fragment de métal rouillé", 3},
                {"cracked_bone", "Os fissuré", 1}
            };
        }

        if (id == "ash_arrows")
        {
            return {
                {"arcane_dust", "Poussière arcanique", 2},
                {"bitter_healing_leaf", "Feuille amère de soin", 2}
            };
        }

        if (id == "frozen_bolts")
        {
            return {
                {"mountain_blue_flower", "Fleur bleue de montagne", 2},
                {"arcane_dust", "Poussière arcanique", 1}
            };
        }

        if (id == "conductive_knives")
        {
            return {
                {"rusted_metal_fragment", "Fragment de métal rouillé", 3},
                {"unstable_core", "Noyau instable", 1}
            };
        }

        if (id == "venom_arrows")
        {
            return {
                {"bitter_healing_leaf", "Feuille amère de soin", 3},
                {"slime_residue", "Résidu de slime", 2}
            };
        }

        if (id == "shock_bolts")
        {
            return {
                {"rusted_metal_fragment", "Fragment de métal rouillé", 4},
                {"unstable_core", "Noyau instable", 1}
            };
        }

        if (id == "smoke_knives")
        {
            return {
                {"balanced_throwing_knives", "Couteaux équilibrés", 1},
                {"slime_residue", "Résidu de slime", 3}
            };
        }

        if (id == "unstable_core")
        {
            return {
                {"slime_residue", "Résidu de slime", 6},
                {"arcane_dust", "Poussière arcanique", 3}
            };
        }

        if (id == "shadow_thread")
        {
            return {
                {"wolf_fang", "Croc de loup", 3},
                {"arcane_dust", "Poussière arcanique", 2}
            };
        }

        if (id == "kitsune_ember")
        {
            return {
                {"mountain_blue_flower", "Fleur bleue de montagne", 2},
                {"arcane_dust", "Poussière arcanique", 4}
            };
        }

        if (id == "draconic_scale_fragment")
        {
            return {
                {"beast_hide", "Peau de bête", 3},
                {"rusted_metal_fragment", "Fragment de métal rouillé", 5}
            };
        }

        if (id == "precision_harvest_tools")
        {
            return {
                {"worn_leather_piece", "Morceau de cuir abîmé", 3},
                {"rusted_metal_fragment", "Fragment de métal rouillé", 6},
                {"arcane_dust", "Poussière arcanique", 1}
            };
        }

        if (id == "preservation_vials")
        {
            return {
                {"slime_residue", "Résidu de slime", 4},
                {"arcane_dust", "Poussière arcanique", 4}
            };
        }

        if (id == "anomaly_glitch_fragment")
        {
            return {
                {"unstable_core", "Noyau instable", 1},
                {"shadow_thread", "Fil d'ombre", 2},
                {"arcane_dust", "Poussière arcanique", 5}
            };
        }

        if (id == "tinkerer_complete_repair_kit")
        {
            return {
                {"medium_repair_kit", "Kit de réparation moyen", 1},
                {"draconic_scale_fragment", "Fragment d'écaille draconique", 1},
                {"rusted_metal_fragment", "Fragment de métal rouillé", 8}
            };
        }

        if (id == "sealed_debt_slip")
        {
            return {
                {"smuggler_token", "Jeton de contrebandier", 1},
                {"local_service_letter", "Lettre de service local", 2}
            };
        }

        if (id == "minor_purification_scroll")
        {
            return {
                {"holy_water_vial", "Fiole d'eau bénite", 1},
                {"arcane_dust", "Poussière arcanique", 3}
            };
        }

        if (id == "resistance_rift_scroll")
        {
            return {
                {"runic_iron_shard", "Éclat de fer runique", 1},
                {"arcane_dust", "Poussière arcanique", 4}
            };
        }

        if (id == "crawling_venom_scroll")
        {
            return {
                {"venom_arrows", "Flèches empoisonnées", 1},
                {"bitter_healing_leaf", "Feuille amère de soin", 5}
            };
        }

        if (id == "resistance_rift_grimoire")
        {
            return {
                {"runic_extraction_note", "Note d'extraction runique", 2},
                {"unstable_core", "Noyau instable", 1},
                {"arcane_dust", "Poussière arcanique", 8}
            };
        }

        return {};
    }

    bool hasBlackMarketBarterOffer(const ShopInventory& shop, const ShopItem& item)
    {
        return shop.getType() == ShopType::BlackMarket
            && ShopTransactionSystem::canBeBoughtNow(item)
            && !getBlackMarketBarterRequirements(item).empty();
    }

    int getMaxBarterQuantity(const ShopItem& item, const Player& player)
    {
        if (!ShopTransactionSystem::canBeBoughtNow(item) || item.isSoldOut())
        {
            return 0;
        }

        std::vector<BarterRequirement> requirements = getBlackMarketBarterRequirements(item);
        if (requirements.empty())
        {
            return 0;
        }

        int maxQuantity = item.getStock() > 0 ? item.getStock() : 99;

        for (const BarterRequirement& requirement : requirements)
        {
            if (requirement.quantity <= 0)
            {
                continue;
            }

            int available = player.getInventory().countMaterialById(requirement.materialId);
            maxQuantity = std::min(maxQuantity, available / requirement.quantity);
        }

        if (item.isCommonInformation())
        {
            maxQuantity = std::min(maxQuantity, 1);
        }

        return std::max(0, maxQuantity);
    }

    std::string formatBarterRequirements(const ShopItem& item, int multiplier)
    {
        std::vector<BarterRequirement> requirements = getBlackMarketBarterRequirements(item);
        std::string text;

        multiplier = std::max(1, multiplier);

        for (std::size_t i = 0; i < requirements.size(); ++i)
        {
            if (i > 0)
            {
                text += " + ";
            }

            text += requirements[i].label + " x" + std::to_string(requirements[i].quantity * multiplier);
        }

        return text;
    }


    void refundBarterRequirements(Player& player, const ShopItem& item, int quantity)
    {
        if (quantity <= 0)
        {
            return;
        }

        for (const BarterRequirement& requirement : getBlackMarketBarterRequirements(item))
        {
            if (requirement.quantity <= 0)
            {
                continue;
            }

            player.getInventory().addMaterial(
                MaterialCatalog::createById(requirement.materialId, requirement.quantity * quantity)
            );
        }
    }


    bool isBobMauriceTemporaryShop(const ShopInventory& shop)
    {
        return shop.getName().rfind("Bob et Maurice — ", 0) == 0;
    }

    void addBobMauriceCrateEquipment(Player& trialPlayer, Random& random, std::vector<std::string>& openedLines)
    {
        const std::vector<Weapon> weapons = {
            WeaponCatalog::createTrainingDagger(),
            WeaponCatalog::createTrainingSpear(),
            WeaponCatalog::createTrainingBow(),
            WeaponCatalog::createTrainingStaff(),
            WeaponCatalog::createHeavyTrainingAxe(),
            WeaponCatalog::createBalancedRapier()
        };
        const std::vector<Armor> armors = {
            ArmorCatalog::createWornLeatherArmor(),
            ArmorCatalog::createApprenticeRobe(),
            ArmorCatalog::createPaddedVest(),
            ArmorCatalog::createHeavyPaddedArmor(),
            ArmorCatalog::createReinforcedLeatherArmor(),
            ArmorCatalog::createTravelerScaleVest()
        };
        const std::vector<Consumable> consumables = {
            ConsumableCatalog::createBasicHealingPotion(),
            ConsumableCatalog::createMinorHealingPotion(),
            ConsumableCatalog::createBasicDamagePotion(),
            ConsumableCatalog::createDefensivePotion(),
            ConsumableCatalog::createPrecisionPotion(),
            ConsumableCatalog::createSmokeEscapeVial(),
            ConsumableCatalog::createLuckyPotion(),
            ConsumableCatalog::createUnluckyPotion()
        };

        const int firstWeapon = random.between(0, static_cast<int>(weapons.size()) - 1);
        int secondWeapon = random.between(0, static_cast<int>(weapons.size()) - 1);
        if (secondWeapon == firstWeapon) secondWeapon = (secondWeapon + 1) % static_cast<int>(weapons.size());
        const int firstArmor = random.between(0, static_cast<int>(armors.size()) - 1);
        int secondArmor = random.between(0, static_cast<int>(armors.size()) - 1);
        if (secondArmor == firstArmor) secondArmor = (secondArmor + 1) % static_cast<int>(armors.size());

        trialPlayer.getInventory().addWeapon(weapons[firstWeapon]);
        trialPlayer.getInventory().addWeapon(weapons[secondWeapon]);
        trialPlayer.getInventory().addArmor(armors[firstArmor]);
        trialPlayer.getInventory().addArmor(armors[secondArmor]);

        openedLines.push_back("Caisse d'armes : " + weapons[firstWeapon].getName() + " ou " + weapons[secondWeapon].getName() + ".");
        openedLines.push_back("Caisse de protections : " + armors[firstArmor].getName() + " ou " + armors[secondArmor].getName() + ".");

        const int consumableCount = random.between(2, 4);
        std::string consumableLine = "Petite caisse de survie : ";
        for (int i = 0; i < consumableCount; ++i)
        {
            const Consumable& item = consumables[random.between(0, static_cast<int>(consumables.size()) - 1)];
            trialPlayer.getInventory().addConsumable(item);
            if (i > 0) consumableLine += ", ";
            consumableLine += item.getName();
        }
        consumableLine += ".";
        openedLines.push_back(consumableLine);
    }

    bool prepareBobMauriceTrialEquipment(Player& trialPlayer)
    {
        while (true)
        {
            MenuScreen screen("SOUS-INVENTAIRE DES CAISSES", "shop.bob_maurice.crate_trial.equipment");
            screen.addLine("Seuls les objets sortis des caisses existent dans cet inventaire temporaire.");
            screen.addLine("Arme équipée : " + (trialPlayer.hasEquippedWeapon() ? trialPlayer.getEquippedWeapon().getName() : std::string("aucune")) + ".");
            screen.addLine("Armure équipée : " + (trialPlayer.hasEquippedArmor() ? trialPlayer.getEquippedArmor().getName() : std::string("aucune")) + ".");
            screen.addLine("Le véritable inventaire, l'argent et l'équipement du personnage restent hors de cette épreuve.");
            screen.addOption(0, "Abandonner le défi", "Rend les objets temporaires à Bob et Maurice.", true, "shop.bob_maurice.crate_trial.cancel");
            screen.addOption(1, "Choisir une arme des caisses", "Inspecter puis équiper l'une des deux armes obtenues.", true, "shop.bob_maurice.crate_trial.weapon");
            screen.addOption(2, "Choisir une armure des caisses", "Inspecter puis équiper l'une des deux protections obtenues.", true, "shop.bob_maurice.crate_trial.armor");
            screen.addOption(3, "Partir au combat", "Lancer l'épreuve amicale avec l'équipement temporaire.", trialPlayer.hasEquippedWeapon() && trialPlayer.hasEquippedArmor(), "shop.bob_maurice.crate_trial.start");

            const int choice = TerminalInterface::askMenuChoiceFromOptions(
                screen,
                "Équipe une arme et une armure issues des caisses avant de lancer le combat."
            );
            Console::clear();

            if (choice == 0) return false;
            if (choice == 1)
            {
                EquipmentMenu::equipWeaponFromInventory(trialPlayer);
                continue;
            }
            if (choice == 2)
            {
                EquipmentMenu::equipArmorFromInventory(trialPlayer);
                continue;
            }
            if (choice == 3 && trialPlayer.hasEquippedWeapon() && trialPlayer.hasEquippedArmor())
            {
                return true;
            }
        }
    }

    void runBobMauriceCrateTrial(Player& player)
    {
        if (player.getExplorationSceneCooldownRemainingDays("bob_maurice_crate_trial") > 0)
        {
            return;
        }

        const bool accepted = askShopConfirmation(
            "UN DERNIER PETIT DÉFI",
            "shop.bob_maurice.crate_trial.offer",
            {
                "Bob : Hannnn... hummm... HUUUHHH.",
                "Maurice : « Mon collègue Bob a dit qu'avant de partir, tu pourrais ouvrir quelques caisses et affronter un mini-boss avec uniquement ce qui tombe dedans. »",
                "Maurice : Hammmm... huuuhhhhh...",
                "Bob : « Maurice demande de préciser que la défaite ne compte pas comme une mort. Il dit aussi que les monstres n'ont pas été prévenus du mot amical. »",
                "Règle : un sous-inventaire temporaire remplace tout ton équipement pendant l'épreuve."
            },
            "Ouvrir les caisses",
            "Partir normalement",
            "shop.bob_maurice.crate_trial"
        );
        if (!accepted)
        {
            return;
        }

        Random random;
        Player trialPlayer = player;
        trialPlayer.unequipWeapon();
        trialPlayer.unequipArmor();
        trialPlayer.getInventory().clearAll();
        trialPlayer.reviveWithHealthPercentage(100);
        for (Quest& quest : trialPlayer.getQuestLog().getQuests())
        {
            if (quest.guildChallenge
                || quest.origin == "Défi du Hero Villager"
                || quest.id.rfind("bob_maurice_protection_", 0) == 0)
            {
                quest.accepted = false;
            }
        }

        std::vector<std::string> openedLines = {
            "Bob pose trois caisses au sol sans jamais expliquer d'où elles viennent.",
            "Maurice vérifie discrètement qu'aucune ne respire. Deux sur trois passent le contrôle."
        };
        addBobMauriceCrateEquipment(trialPlayer, random, openedLines);
        MessageScreen::show("CAISSES OUVERTES", "shop.bob_maurice.crate_trial.opened", openedLines, false);

        if (!prepareBobMauriceTrialEquipment(trialPlayer))
        {
            MessageScreen::show(
                "DÉFI ANNULÉ",
                "shop.bob_maurice.crate_trial.cancelled",
                {
                    "Bob : Hmmmm...",
                    "Maurice : « Mon collègue Bob a dit qu'il allait remettre les objets dans les mauvaises caisses pour la prochaine fois. »",
                    "Aucun objet temporaire n'est conservé."
                },
                false
            );
            return;
        }

        const int level = std::max(2, player.getLevel() + 1);
        std::vector<Monster> enemies;
        enemies.emplace_back(
            "Le Champion de la caisse cabossée",
            "Mini-boss amical / contenu non contractuel",
            Race::Aberration,
            level,
            95 + level * 22,
            7 + level * 2,
            11 + level * 3,
            17 + level * 4,
            0,
            0,
            false,
            true,
            false,
            false
        );
        if (player.getLevel() >= 10)
        {
            enemies.emplace_back(
                "Le Petit supplément non demandé",
                "Créature de caisse / assistant du mini-boss",
                Race::Bete,
                std::max(2, level - 1),
                45 + level * 12,
                4 + level,
                8 + level * 2,
                12 + level * 3,
                0,
                0,
                false,
                false,
                false,
                false
            );
        }

        player.startExplorationSceneCooldown("bob_maurice_crate_trial", 7);
        Console::useCombatTheme();
        const bool victory = MonsterPveMode::runExplorationWave(
            trialPlayer,
            random,
            DifficultyMode::Normal,
            DeathRuleMode::NonDefinitive,
            enemies,
            "Défi des caisses de Bob et Maurice",
            true
        );
        Console::useNormalTheme();

        if (victory)
        {
            const int experienceReward = 16 + player.getLevel() * 2;
            const int copperReward = 45 + player.getLevel() * 4;
            player.gainExperience(experienceReward);
            player.getInventory().earnCopper(copperReward);
            player.getInventory().addMaterial(MaterialCatalog::createById("guild_challenge_mark", 1));
            const bool newTitle = player.grantTitle("Survivant des caisses");
            MessageScreen::show(
                "DÉFI DES CAISSES RÉUSSI",
                "shop.bob_maurice.crate_trial.success",
                {
                    "Bob : HANN... hummm... hammmm !",
                    "Maurice : « Mon collègue Bob a dit que tout était parfaitement équilibré. C'est faux, mais il est très content. »",
                    "Expérience : +" + std::to_string(experienceReward) + ".",
                    "Récompense : " + Money::formatCurrencyOverviewFromCopper(copperReward) + ".",
                    "Marque de défi : +1.",
                    newTitle ? "Titre obtenu : Survivant des caisses." : "Titre déjà connu : Survivant des caisses.",
                    "Tous les objets des caisses disparaissent avec le sous-inventaire temporaire."
                },
                false
            );
            return;
        }

        if (!trialPlayer.isDead())
        {
            MessageScreen::show(
                "ÉPREUVE QUITTÉE",
                "shop.bob_maurice.crate_trial.escaped",
                {
                    "Bob : Hmmmm... hannn.",
                    "Maurice : « Mon collègue Bob a dit que fuir reste une décision commerciale parfaitement valable. Il est un peu vexé. »",
                    "Aucune récompense n'est accordée et aucun objet temporaire n'est conservé.",
                    "Le Hero Villager n'intervient pas : personne n'a été mis hors combat."
                },
                false
            );
            return;
        }

        player.grantTitle("Témoin du marchand bleu");
        BestiaryRuntimeProgress::recordEncounter(
            "Le marchand bleu qui juge les routes",
            "Légendes / contes",
            "Rumeur confirmée après son intervention dans l'épreuve des caisses."
        );
        MessageScreen::show(
            "UN MIRAGE EN ARMURE BLEUE",
            "shop.bob_maurice.crate_trial.hero_rescue",
            {
                "Au moment où le mini-boss tente de poursuivre le combat, l'air se découpe derrière lui.",
                "Un homme très musclé apparaît : t-shirt bleu-vert, pantalon violet et armure de diamant bleu.",
                "Hmmm... Le défi est terminé. Pas la peine d'insister... Huuuh.",
                "Il traverse le champ de bataille en un mouvement. Le ou les ennemis s'effondrent avant même que le bruit du coup arrive.",
                "Sa silhouette se fragmente ensuite en carrés bleutés et s'efface comme un mirage.",
                "Cette défaite amicale n'a provoqué aucune mort, aucune pénalité et aucune perte réelle."
            },
            false
        );
    }


}
