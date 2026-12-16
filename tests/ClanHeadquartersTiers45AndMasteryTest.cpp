#include "class_system/ClassCatalog.hpp"
#include "entity/Player.hpp"
#include "item/armor/Armor.hpp"
#include "item/material/MaterialCatalog.hpp"
#include "item/weapon/Weapon.hpp"
#include "progression/ActionMasterySystem.hpp"
#include "progression/CrossTrainingSystem.hpp"
#include "progression/DndSystem.hpp"
#include "world/clan/ClanAlchemistSystem.hpp"
#include "world/clan/ClanBlacksmithSystem.hpp"
#include "world/clan/ClanHeadquartersSystem.hpp"

#include <cassert>
#include <iostream>
#include <string>
#include <vector>

namespace
{
    void fundAndCompleteUpgrade(Player& player, ClanHeadquartersUpgradeKind kind)
    {
        const long long cost = ClanHeadquartersSystem::upgradeCostCopper(player, kind);
        if (player.getInventory().getTotalCopper() < cost)
        {
            player.getInventory().earnCopper(cost - player.getInventory().getTotalCopper());
        }
        for (const ClanHeadquartersMaterialRequirement& req : ClanHeadquartersSystem::upgradeMaterials(player, kind))
        {
            const int have = player.getInventory().countMaterialById(req.materialId);
            if (have < req.quantity)
            {
                player.getInventory().addMaterial(MaterialCatalog::createById(req.materialId, req.quantity - have));
            }
        }
        std::string reason;
        const bool can = ClanHeadquartersSystem::canStartUpgrade(player, kind, reason);
        if (!can)
        {
            std::cerr << "Upgrade blocked (" << ClanHeadquartersSystem::upgradeDisplayName(kind) << "): " << reason << "\n";
        }
        assert(can);
        assert(ClanHeadquartersSystem::startUpgrade(player, kind, reason));
        const int days = ClanHeadquartersSystem::upgradeDurationDays(player, kind);
        player.advanceWorldDays(days);
        std::string doneMsg;
        assert(ClanHeadquartersSystem::completeUpgradeIfReady(player, &doneMsg));
        assert(!doneMsg.empty());
    }
}

int main()
{
    // 1. ActionMasterySystem: organic growth by doing compensates weak base stats on targeted actions.
    {
        Player demonScout("Kael", ClassCatalog::createClassByName("Rôdeur"));
        DndAttributes lowWisHighStr;
        lowWisHighStr.setValues(16, 18, 12, 10, 4, 4); // Terrible SAG (4) and CHA (4)
        demonScout.setLoadedAttributes(lowWisHighStr, 0);

        const int vigilanceBefore = DndSystem::wisdomExplorationVigilanceBonusPercent(demonScout);
        assert(vigilanceBefore < 0);

        // Practice detail observation until rank 5 -> compensates terrible SAG on observation/vigilance!
        std::string unlockMsg;
        for (int i = 0; i < 80; ++i)
        {
            const std::string m = ActionMasterySystem::recordPractice(demonScout, ActionMasteryKind::DetailObservation, 1);
            if (!m.empty()) unlockMsg = m;
        }
        assert(!unlockMsg.empty());
        assert(ActionMasterySystem::rankFor(demonScout, ActionMasteryKind::DetailObservation) == ActionMasterySystem::MaxRank);
        const int vigilanceAfter = DndSystem::wisdomExplorationVigilanceBonusPercent(demonScout);
        assert(vigilanceAfter > 0); // Positive despite SAG 4!

        // Terrible CHA (4) compensated on shop bargaining through real CounterBargaining mastery.
        assert(DndSystem::charismaShopBuyModifierPercent(demonScout) > 0);
        ActionMasterySystem::recordPractice(demonScout, ActionMasteryKind::CounterBargaining, 80);
        assert(DndSystem::charismaShopBuyModifierPercent(demonScout) < 0);

        // Acrobatic Evasion dodge god: raises AC & escape without needing high offensive stats.
        Player dodger("Nyx", ClassCatalog::createClassByName("Voleur"));
        const int baseAc = DndSystem::playerArmorClass(dodger);
        const int baseEsc = DndSystem::escapeDexterityModifierPercent(dodger);
        ActionMasterySystem::recordPractice(dodger, ActionMasteryKind::AcrobaticEvasion, 80);
        assert(DndSystem::playerArmorClass(dodger) == baseAc + 4);
        assert(DndSystem::escapeDexterityModifierPercent(dodger) == baseEsc + 15);
    }

    // 2. Custom DEX + STR ranged weapon profiles (Bow tension vs Crossbow mechanical vs Thrown hybrid).
    {
        Player archer("Robin", ClassCatalog::createClassByName("Archer"));
        DndAttributes strongArcher;
        strongArcher.setValues(18, 18, 12, 10, 10, 10);
        archer.setLoadedAttributes(strongArcher, 0);

        Weapon bow("Arc long en if", "Arc à forte tension", 90, WeaponType::Bow, 8, 14, 4, 100);
        Weapon crossbow("Arbalète lourde", "Mécanisme acier", 110, WeaponType::Unknown, 9, 15, 4, 100);
        Weapon javelins("Javelots de chasse", "Armes de lancer", 60, WeaponType::Spear, 6, 10, 3, 100);

        const RangedWeaponCombatProfile bowProfile = DndSystem::evaluateRangedWeaponProfile(archer, bow);
        assert(bowProfile.style == RangedWeaponStyle::BowTension);
        assert(bowProfile.bonusDamage >= 3); // STR tension + DEX weakpoint
        assert(bowProfile.accuracyAdjustment < 0); // Custom tension tradeoff (-DEX/4)

        const RangedWeaponCombatProfile xbowProfile = DndSystem::evaluateRangedWeaponProfile(archer, crossbow);
        assert(xbowProfile.style == RangedWeaponStyle::CrossbowMechanical);
        assert(xbowProfile.accuracyAdjustment == 0);
        assert(xbowProfile.bonusDamage >= 2);

        const RangedWeaponCombatProfile thrownProfile = DndSystem::evaluateRangedWeaponProfile(archer, javelins);
        assert(thrownProfile.style == RangedWeaponStyle::ThrownHybrid);
        assert(thrownProfile.bonusDamage >= 2);
    }

    // 3. Complete Clan HQ Tiers 1 -> 2 -> 3 -> 4 -> 5, artisans (Alchemist + Forge II mentoring), modules, specialization, Bar II, & rare telegraphed rivalries.
    {
        Player leader("Aurelia", ClassCatalog::createClassByName("Mage"));
        leader.recordCanonicalEvent("clan_hq_state", "built", "city=valebrume | built_day=0 | building_level=1 | beds=2 | quest_board=1 | counter=1", 1);
        leader.recordCanonicalEvent("clan_hq_modules", "counter", "Comptoir installé", 1);
        leader.recordCanonicalEvent("clan_hq_modules", "quest_board", "Tableau niveau 1", 1);
        leader.recordCanonicalEvent("clan_hq_modules", "bedroom_base", "Deux lits", 1);
        leader.recordCanonicalEvent("clan_hq_passive_clock", "last_check", "Horloge", 1);

        // Tier 2 + prerequisites for Tier 3
        fundAndCompleteUpgrade(leader, ClanHeadquartersUpgradeKind::BuildingExpansion); // lv 2
        assert(ClanHeadquartersSystem::statusFor(leader).buildingLevel == 2);
        fundAndCompleteUpgrade(leader, ClanHeadquartersUpgradeKind::ExtraBed); // 3 beds
        fundAndCompleteUpgrade(leader, ClanHeadquartersUpgradeKind::QuestBoard); // lv 2
        fundAndCompleteUpgrade(leader, ClanHeadquartersUpgradeKind::MissionChest); // lv 1
        fundAndCompleteUpgrade(leader, ClanHeadquartersUpgradeKind::CommonRoomBar); // lv 1
        fundAndCompleteUpgrade(leader, ClanHeadquartersUpgradeKind::ComfortDecor); // lv 1
        fundAndCompleteUpgrade(leader, ClanHeadquartersUpgradeKind::ForgeWorkshop); // lv 1
        fundAndCompleteUpgrade(leader, ClanHeadquartersUpgradeKind::BuildingExpansion); // lv 3
        assert(ClanHeadquartersSystem::statusFor(leader).buildingLevel == 3);

        // Hire & level Blacksmith to 3, then upgrade Forge -> lv 2 + Apprentice Mentoring!
        std::string reason;
        leader.getInventory().earnCopper(ClanBlacksmithSystem::HireCostCopper + 20000);
        assert(ClanBlacksmithSystem::hire(leader, reason));
        leader.recordCanonicalEvent(
            "clan_hq_blacksmith_xp",
            ClanBlacksmithSystem::statusFor(leader).name,
            "XP forge",
            ClanBlacksmithSystem::experienceRequiredForLevel(3)
        );
        assert(ClanBlacksmithSystem::statusFor(leader).skillLevel >= 3);
        fundAndCompleteUpgrade(leader, ClanHeadquartersUpgradeKind::ForgeWorkshop); // Forge lv 2
        assert(ClanHeadquartersSystem::statusFor(leader).forgeWorkshopLevel == 2);
        leader.getInventory().earnCopper(ClanBlacksmithSystem::ApprenticeHireCostCopper + 1000);
        assert(ClanBlacksmithSystem::canHireApprentice(leader, reason));
        assert(ClanBlacksmithSystem::hireApprentice(leader, reason));
        assert(ClanBlacksmithSystem::statusFor(leader).apprenticeHired);

        // Build 3 tier-3 specialized modules (fills 9/9 module slots at HQ lv 3) + Bar II + Comfort II + Chest II + Board III + Extra beds for Tier 4!
        fundAndCompleteUpgrade(leader, ClanHeadquartersUpgradeKind::AlchemyWorkshop);
        fundAndCompleteUpgrade(leader, ClanHeadquartersUpgradeKind::InfirmaryModule);
        fundAndCompleteUpgrade(leader, ClanHeadquartersUpgradeKind::ArcaneLibrary);
        fundAndCompleteUpgrade(leader, ClanHeadquartersUpgradeKind::QuestBoard); // lv 3 (C contracts)
        fundAndCompleteUpgrade(leader, ClanHeadquartersUpgradeKind::MissionChest); // lv 2 (8000 PC)
        fundAndCompleteUpgrade(leader, ClanHeadquartersUpgradeKind::CommonRoomBar); // Bar II
        fundAndCompleteUpgrade(leader, ClanHeadquartersUpgradeKind::ComfortDecor); // Comfort II
        fundAndCompleteUpgrade(leader, ClanHeadquartersUpgradeKind::ExtraBed); // 4 beds
        fundAndCompleteUpgrade(leader, ClanHeadquartersUpgradeKind::ExtraBed); // 5 beds

        // Customize Bar II theme
        assert(ClanHeadquartersSystem::setBarTheme(leader, ClanBarTheme::TacticalCounter, reason));
        assert(ClanHeadquartersSystem::statusFor(leader).barTheme == ClanBarTheme::TacticalCounter);

        // Clan Alchemist hire + craft real healing potion
        leader.getInventory().earnCopper(ClanAlchemistSystem::HireCostCopper + 5000);
        assert(ClanAlchemistSystem::hire(leader, reason));
        leader.getInventory().addMaterial(MaterialCatalog::createById("bitter_healing_leaf", 6));
        ClanAlchemyCraftQuote craftQuote;
        const int consBefore = leader.getInventory().getConsumableCount();
        assert(ClanAlchemistSystem::craftRecipe(leader, ClanAlchemyRecipeKind::HealingPotion, craftQuote, reason));
        assert(leader.getInventory().getConsumableCount() == consBefore + 1);
        assert(ClanAlchemistSystem::statusFor(leader).experience > 0);

        // Playable modules at Tier 3: Infirmary & Arcane Library
        leader.takeDamage(20);
        int healedHp = 0;
        long long paid = 0;
        assert(ClanHeadquartersSystem::useInfirmaryCare(leader, healedHp, paid, reason));
        assert(healedHp > 0);

        std::vector<std::string> studyLines;
        assert(ClanHeadquartersSystem::useArcaneLibraryStudy(leader, studyLines, reason));
        assert(ActionMasterySystem::practiceCount(leader, ActionMasteryKind::DetailObservation) >= 1);
        assert(ActionMasterySystem::practiceCount(leader, ActionMasteryKind::ArcaneFocus) >= 1);

        // Tier 4 opens 13 module slots -> now build Training Hall & Logistics Depot!
        fundAndCompleteUpgrade(leader, ClanHeadquartersUpgradeKind::BuildingExpansion); // lv 4
        assert(ClanHeadquartersSystem::statusFor(leader).buildingLevel == 4);
        assert(ClanHeadquartersSystem::statusFor(leader).maxBedCapacity == ClanHeadquartersSystem::BuildingLevel4MaxBeds);

        fundAndCompleteUpgrade(leader, ClanHeadquartersUpgradeKind::TrainingHall);
        fundAndCompleteUpgrade(leader, ClanHeadquartersUpgradeKind::LogisticsDepot);

        leader.getInventory().earnCopper(2000);
        std::vector<std::string> drillLines;
        assert(ClanHeadquartersSystem::useTrainingHallSession(leader, ActionMasteryKind::AcrobaticEvasion, drillLines, reason));
        assert(ActionMasterySystem::practiceCount(leader, ActionMasteryKind::AcrobaticEvasion) >= 2);
        assert(CrossTrainingSystem::meleeCrossTrainingSessions(leader) >= 1);

        const int rationsBefore = leader.getInventory().countMaterialById("survival_ration");
        assert(ClanHeadquartersSystem::buyLogisticsRations(leader, 3, paid, reason));
        assert(leader.getInventory().countMaterialById("survival_ration") == rationsBefore + 3);

        // Tier 5 prerequisites: Board IV, Chest III, 8 beds, AND Clan Global Specialization!
        fundAndCompleteUpgrade(leader, ClanHeadquartersUpgradeKind::QuestBoard); // lv 4 (B contracts)
        fundAndCompleteUpgrade(leader, ClanHeadquartersUpgradeKind::MissionChest); // lv 3 (20000 PC)
        fundAndCompleteUpgrade(leader, ClanHeadquartersUpgradeKind::ExtraBed); // 6
        fundAndCompleteUpgrade(leader, ClanHeadquartersUpgradeKind::ExtraBed); // 7
        fundAndCompleteUpgrade(leader, ClanHeadquartersUpgradeKind::ExtraBed); // 8

        // Without Clan Specialization, Tier 5 is blocked!
        assert(!ClanHeadquartersSystem::canStartUpgrade(leader, ClanHeadquartersUpgradeKind::BuildingExpansion, reason));
        assert(ClanHeadquartersSystem::chooseClanSpecialization(leader, ClanSpecialization::MerchantGuild, reason));
        assert(ClanHeadquartersSystem::statusFor(leader).clanSpecialization == ClanSpecialization::MerchantGuild);
        // MerchantGuild boosts Chest III capacity by +20% (20000 -> 24000)!
        assert(ClanHeadquartersSystem::statusFor(leader).missionChestCapacityCopper == 24000);

        // Now Tier 5 succeeds!
        fundAndCompleteUpgrade(leader, ClanHeadquartersUpgradeKind::BuildingExpansion); // lv 5 Bastion!
        const ClanHeadquartersStatus finalStatus = ClanHeadquartersSystem::statusFor(leader);
        assert(finalStatus.buildingLevel == 5);
        assert(finalStatus.maxBedCapacity == ClanHeadquartersSystem::BuildingLevel5MaxBeds);
        assert(finalStatus.moduleCapacity == ClanHeadquartersSystem::BuildingLevel5ModuleCapacity);

        // Rare telegraphed Clan Rivalry -> warning -> resolution -> 21-day cooldown
        leader.recordCanonicalEvent("reputation_clan", "fetes_qg", "Réputation de clan", 6);
        std::string notice;
        assert(ClanHeadquartersSystem::maybeTelegraphRivalry(leader, notice));
        assert(!notice.empty());
        assert(ClanHeadquartersSystem::rivalryStatusFor(leader).stage == ClanRivalryStage::TelegraphedWarning);

        std::vector<std::string> rivLines;
        assert(ClanHeadquartersSystem::resolveRivalry(leader, ClanRivalryResolutionKind::Negotiate, rivLines, reason));
        assert(ClanHeadquartersSystem::rivalryStatusFor(leader).stage == ClanRivalryStage::None);
        // Immediately after resolution, cooldown prevents spamming another rivalry!
        assert(!ClanHeadquartersSystem::maybeTelegraphRivalry(leader, notice));
    }

    std::cout << "ClanHeadquartersTiers45AndMasteryTest: PASS\n";
    return 0;
}
