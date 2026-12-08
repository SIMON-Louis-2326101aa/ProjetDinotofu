#include "boss/BossCatalog.hpp"
#include "class_system/ClassCatalog.hpp"
#include "combat/ai/AdaptiveBossLearningSystem.hpp"
#include "core/Random.hpp"
#include "entity/Boss.hpp"
#include "entity/Monster.hpp"
#include "entity/Player.hpp"
#include "item/armor/ArmorCatalog.hpp"
#include "item/material/MaterialCatalog.hpp"
#include "item/weapon/WeaponCatalog.hpp"
#include "progression/CrossTrainingSystem.hpp"
#include "progression/DndSystem.hpp"
#include "progression/magic/MagicStudyRules.hpp"

#include <cassert>
#include <iostream>
#include <string>
#include <vector>

namespace
{
    void raiseToLevel(Player& player, int targetLevel)
    {
        while (player.getLevel() < targetLevel)
        {
            player.levelUp();
        }
    }
}

int main()
{
    Random random;

    // 1. Stat cap progression: base 19, +5 every 15 levels up to 255.
    assert(DndSystem::maxStatForLevel(1) == 19);
    assert(DndSystem::maxStatForLevel(14) == 19);
    assert(DndSystem::maxStatForLevel(15) == 24);
    assert(DndSystem::maxStatForLevel(30) == 29);
    assert(DndSystem::maxStatForLevel(255) == 104);

    // 2. Point cadence: 1/lv (2..14), 1/2 (15..49), 1/3 (50..99), 1/4 (100..255).
    assert(DndSystem::pointsGrantedOnLevelUp(1) == 0);
    assert(DndSystem::pointsGrantedOnLevelUp(2) == 1);
    assert(DndSystem::pointsGrantedOnLevelUp(14) == 1);
    assert(DndSystem::pointsGrantedOnLevelUp(15) == 1);
    assert(DndSystem::pointsGrantedOnLevelUp(16) == 0);
    assert(DndSystem::pointsGrantedOnLevelUp(17) == 1);
    assert(DndSystem::pointsGrantedOnLevelUp(50) == 1);
    assert(DndSystem::pointsGrantedOnLevelUp(51) == 0);
    assert(DndSystem::pointsGrantedOnLevelUp(52) == 0);
    assert(DndSystem::pointsGrantedOnLevelUp(53) == 1);
    assert(DndSystem::pointsGrantedOnLevelUp(100) == 1);
    assert(DndSystem::pointsGrantedOnLevelUp(101) == 0);
    assert(DndSystem::pointsGrantedOnLevelUp(104) == 1);

    // 3. Custom 4d6 roll bounds, spawn cap 15, race/class bonuses+penalties, extreme races, and class auto-assignment.
    for (int i = 0; i < 200; ++i)
    {
        const int stat = DndSystem::rollInitialAttribute(random);
        assert(stat >= 3 && stat <= 18);
    }
    {
        const std::vector<int> strongPool = {15, 14, 13, 12, 11, 10};
        const DndAttributes skelMage = DndSystem::autoAssignInitialAttributes(strongPool, CharacterRace::ScholarSkeleton, "Mage");
        // Extreme race +6 INT & Mage +2 INT, strictly capped at SPAWN_STAT_CAP == 15 at level 1!
        assert(skelMage.getIntelligence() == DndSystem::SPAWN_STAT_CAP);
        assert(skelMage.getStrength() < 10);
        assert(skelMage.getStrength() >= DndSystem::MIN_STAT_FLOOR);

        const DndAttributes slimeTank = DndSystem::autoAssignInitialAttributes(strongPool, CharacterRace::AwakenedSlime, "Colosse");
        assert(slimeTank.getConstitution() == DndSystem::SPAWN_STAT_CAP);
        assert(slimeTank.getDexterity() < 10);

        const DndAttributes elfMage = DndSystem::autoAssignInitialAttributes(strongPool, CharacterRace::Elf, "Mage");
        assert(elfMage.getIntelligence() >= elfMage.getStrength());
        assert(elfMage.getIntelligence() <= DndSystem::SPAWN_STAT_CAP);

        // Heavy weapon STR 12+ requirement check.
        Player lowStrAxe("Bori", ClassCatalog::createClassByName("Guerrier"));
        DndAttributes lowStr;
        lowStr.setValues(10, 12, 12, 10, 10, 10);
        lowStrAxe.setLoadedAttributes(lowStr, 0);
        lowStrAxe.getInventory().addWeapon(WeaponCatalog::createHeavyIronAxe());
        assert(lowStrAxe.equipWeapon(0));
        assert(DndSystem::heavyWeaponAccuracyPenalty(lowStrAxe) == 1);
        assert(!DndSystem::weaponRequirementWarningLine(lowStrAxe).empty());

        DndAttributes okStr;
        okStr.setValues(13, 12, 12, 10, 10, 10);
        lowStrAxe.setLoadedAttributes(okStr, 0);
        assert(DndSystem::heavyWeaponAccuracyPenalty(lowStrAxe) == 0);
    }

    // 4. Advantage / Disadvantage combination and d20 roll bounds.
    assert(DndSystem::combineAdvantage(true, false) == RollAdvantageMode::Advantage);
    assert(DndSystem::combineAdvantage(false, true) == RollAdvantageMode::Disadvantage);
    assert(DndSystem::combineAdvantage(true, true) == RollAdvantageMode::Normal);
    for (int i = 0; i < 60; ++i)
    {
        const D20RollResult adv = DndSystem::rollD20(random, RollAdvantageMode::Advantage);
        assert(adv.chosenRoll == std::max(adv.roll1, adv.roll2));
        const D20RollResult dis = DndSystem::rollD20(random, RollAdvantageMode::Disadvantage);
        assert(dis.chosenRoll == std::min(dis.roll1, dis.roll2));
    }

    // 5. Leveling grants points, cap blocks spending above 19 at level 10, level 20 grants swap, level 50 & 100 bonus classes.
    {
        Player hero("Talia", ClassCatalog::createClassByName("Guerrier"));
        DndAttributes base;
        base.setValues(19, 14, 12, 10, 10, 12);
        hero.setLoadedAttributes(base, 5);

        std::string reason;
        assert(!DndSystem::canIncreaseAttribute(hero, 1, reason)); // already at cap 19 at level 1
        assert(DndSystem::canIncreaseAttribute(hero, 2, reason));

        // DEX directly boosts melee attack bonus.
        const int meleeBonusBefore = DndSystem::playerAttackBonus(hero, true);
        assert(hero.spendAttributePoint(2)); // DEX 14 -> 15
        assert(hero.spendAttributePoint(2)); // DEX 15 -> 16 (mod +2 -> +3)
        assert(DndSystem::playerAttackBonus(hero, true) == meleeBonusBefore + 1);

        raiseToLevel(hero, 20);
        assert(DndSystem::maxStatForLevel(hero.getLevel()) == 24);
        assert(DndSystem::canIncreaseAttribute(hero, 1, reason));
        assert(DndSystem::availableRespecSwaps(hero) == 1);
        assert(DndSystem::swapAttributePoint(hero, 4, 2, reason)); // INT -> DEX
        assert(DndSystem::availableRespecSwaps(hero) == 0);

        raiseToLevel(hero, 50);
        std::vector<std::string> b50Lines;
        assert(DndSystem::chooseLevel50BonusClass(hero, "Paladin", b50Lines));
        assert(DndSystem::hasLevel50BonusClass(hero));
        assert(DndSystem::level50BonusClassName(hero) == "Paladin");

        raiseToLevel(hero, 100);
        assert(DndSystem::hasLevel100BonusClass(hero));
        assert(!DndSystem::level100BonusClassName(hero).empty());
    }

    // 6. Enemy AC scaling (> 23), status AC reductions, and gap > 5 OutOfReach rule even on nat 20.
    {
        Player rookie("Milo", ClassCatalog::createClassByName("Guerrier"));
        DndAttributes low;
        low.setValues(10, 10, 10, 10, 10, 10);
        rookie.setLoadedAttributes(low, 0);

        Monster dragon("Dragon ancien", "Dragon cuirassé", Race::Dragon, 75, 500, 40, 60, 80, 1, 1, false, true);
        const EnemyDefenseProfile defHigh = DndSystem::evaluateEnemyDefense(dragon, true);
        assert(defHigh.effectiveArmorClass > 23);

        // Rookie max reachable roll is 20 + 0 = 20; dragon AC >= 27 => gap > 5 => OutOfReach ALWAYS.
        for (int attempt = 0; attempt < 25; ++attempt)
        {
            const PlayerAttackCheckResult check = DndSystem::resolvePlayerAttackCheck(rookie, dragon, random, true);
            assert(check.outcome == AttackCheckOutcome::OutOfReach);
            assert(!check.rpLines.empty());
        }

        // Entangling and making the dragon vulnerable measurably lowers effective AC.
        dragon.applyEntanglement(2);
        dragon.applyVulnerability(2, 10);
        const EnemyDefenseProfile defDebuffed = DndSystem::evaluateEnemyDefense(dragon, true);
        assert(defDebuffed.effectiveArmorClass == defHigh.effectiveArmorClass - 6);

        // Accessible high-level creature (e.g. giant slime) keeps much lower AC so materials stay farmable solo.
        Monster slime("Slime ancien", "Slime géant", Race::Slime, 75, 420, 22, 34, 48, 0, 0);
        const EnemyDefenseProfile slimeDef = DndSystem::evaluateEnemyDefense(slime, true);
        assert(slimeDef.effectiveArmorClass < defHigh.effectiveArmorClass - 6);

        // D&D 2014 player Armor Class + armor temporary Constitution bonus.
        Player armored("Doran", ClassCatalog::createClassByName("Guerrier"));
        DndAttributes stats;
        stats.setValues(14, 16, 12, 10, 10, 10); // DEX mod +3
        armored.setLoadedAttributes(stats, 0);
        const int unarmoredAc = DndSystem::playerArmorClass(armored);
        assert(unarmoredAc == 13); // 10 + 3 DEX
        assert(DndSystem::armorTemporaryConstitutionBonus(armored) == 0);

        armored.getInventory().addArmor(ArmorCatalog::createCrudePlateArmor());
        assert(armored.equipArmor(0));
        assert(DndSystem::armorTemporaryConstitutionBonus(armored) >= 3);
        assert(DndSystem::effectiveConstitution(armored) >= 15);
        assert(DndSystem::playerArmorClass(armored) >= 15);

        // STR/CON armor requirement check: low STR/CON wearing Plate suffers DEX penalty; raising STR lifts it cleanly.
        Player weakPlate("Pip", ClassCatalog::createClassByName("Guerrier"));
        DndAttributes weakStats;
        weakStats.setValues(10, 14, 10, 10, 10, 10);
        weakPlate.setLoadedAttributes(weakStats, 0);
        weakPlate.getInventory().addArmor(ArmorCatalog::createCrudePlateArmor());
        assert(weakPlate.equipArmor(0));
        assert(DndSystem::armorDexterityPenalty(weakPlate) >= 2);
        assert(DndSystem::effectiveDexterity(weakPlate) < 14);
        assert(!DndSystem::armorRequirementWarningLine(weakPlate).empty());

        DndAttributes strongStats;
        strongStats.setValues(15, 14, 10, 10, 10, 10);
        weakPlate.setLoadedAttributes(strongStats, 0);
        assert(DndSystem::armorDexterityPenalty(weakPlate) == 0);
        assert(DndSystem::effectiveDexterity(weakPlate) == 14);

        // Symmetric enemy attack roll vs player D&D 2014 Armor Class.
        Player fragile("Naked", ClassCatalog::createClassByName("Mage"));
        DndAttributes fragileStats;
        fragileStats.setValues(8, 8, 8, 14, 10, 10); // AC 9
        fragile.setLoadedAttributes(fragileStats, 0);

        Player fortress("Fortress", ClassCatalog::createClassByName("Paladin"));
        DndAttributes fortStats;
        fortStats.setValues(16, 12, 16, 10, 12, 12);
        fortress.setLoadedAttributes(fortStats, 0);
        fortress.getInventory().addArmor(ArmorCatalog::createCrudePlateArmor());
        assert(fortress.equipArmor(0));
        fortress.startDefensePosture(15, 5, "Mur"); // AC >= 18

        Monster scout("Éclaireur", "Gobelin", Race::Gobelin, 4, 40, 5, 8, 12, 0, 0);
        int fragileHits = 0;
        int fortressHits = 0;
        for (int r = 0; r < 120; ++r)
        {
            if (DndSystem::resolveEnemyAttackCheck(scout, fragile, random).outcome != AttackCheckOutcome::Miss) ++fragileHits;
            if (DndSystem::resolveEnemyAttackCheck(scout, fortress, random).outcome != AttackCheckOutcome::Miss) ++fortressHits;
        }
        assert(fortressHits < fragileHits);

        // Pre-boss RP readiness warning: rookie vs high boss triggers warning; high-level prepared player passes cleanly.
        Boss highBoss = BossCatalog::createBoss(20);
        const std::vector<std::string> rookieWarn = DndSystem::buildBossReadinessWarningLines(rookie, highBoss);
        assert(!rookieWarn.empty());
        assert(rookieWarn[0].find("Prévention tactique") != std::string::npos);

        Player veteran("Vex", ClassCatalog::createClassByName("Guerrier"));
        raiseToLevel(veteran, 150);
        DndAttributes vetStats;
        vetStats.setValues(30, 32, 24, 14, 14, 14);
        veteran.setLoadedAttributes(vetStats, 0);
        const std::vector<std::string> vetReadiness = DndSystem::buildBossReadinessWarningLines(veteran, highBoss);
        assert(!vetReadiness.empty());
        assert(vetReadiness[0].find("Lecture de garde") != std::string::npos);
    }

    // 7. CrossTrainingSystem: non-mage mana awakening & pure mage 5-session melee training.
    {
        Player warrior("Bram", ClassCatalog::createClassByName("Guerrier"));
        assert(!CrossTrainingSystem::isNaturallyMagicalClass(warrior));
        assert(!CrossTrainingSystem::canCastTrueMagic(warrior));

        raiseToLevel(warrior, 8);
        DndAttributes smart;
        smart.setValues(12, 12, 12, 14, 12, 10);
        warrior.setLoadedAttributes(smart, 0);
        warrior.getInventory().addMaterial(MaterialCatalog::createById("arcane_dust", 2));
        warrior.getInventory().addMaterial(MaterialCatalog::createById("sanctuary_candle", 1));

        const int manaBefore = warrior.getMaxMana();
        std::vector<std::string> wakeLines;
        assert(CrossTrainingSystem::performManaAwakeningRitual(warrior, wakeLines));
        assert(CrossTrainingSystem::hasAwakenedMana(warrior));
        assert(CrossTrainingSystem::canCastTrueMagic(warrior));
        assert(warrior.getMaxMana() == manaBefore + CrossTrainingSystem::MANA_AWAKENING_BONUS_MAX_MANA);

        Player mage("Elira", ClassCatalog::createClassByName("Mage"));
        assert(CrossTrainingSystem::isPureMageClass(mage));
        assert(CrossTrainingSystem::hasPureMageMeleeDisadvantage(mage));
        mage.getInventory().earnEconomyUnits(300);

        std::vector<std::string> trainLines;
        for (int s = 1; s <= 5; ++s)
        {
            if (s > 1) mage.advanceWorldDays(1);
            assert(CrossTrainingSystem::performMeleeCrossTrainingSession(mage, trainLines));
            if (s < 3) assert(CrossTrainingSystem::hasPureMageMeleeDisadvantage(mage));
            else assert(!CrossTrainingSystem::hasPureMageMeleeDisadvantage(mage));
        }
        assert(CrossTrainingSystem::hasCompletedMeleeCrossTraining(mage));
    }

    // 8. Non-omniscient adaptive boss learning & psychological combat stances.
    {
        ObservedCombatMemory mem;
        assert(AdaptiveBossLearningSystem::observePlayerAction(mem, "Seigneur Cendre", ObservedPlayerHabit::HealingPotion).empty());
        const std::string adaptPotion = AdaptiveBossLearningSystem::observePlayerAction(mem, "Seigneur Cendre", ObservedPlayerHabit::HealingPotion);
        assert(!adaptPotion.empty());
        assert(mem.counterAdvantageNextAttack);

        assert(AdaptiveBossLearningSystem::observePlayerAction(mem, "Seigneur Cendre", ObservedPlayerHabit::DirectMeleeStrike).empty());
        assert(AdaptiveBossLearningSystem::observePlayerAction(mem, "Seigneur Cendre", ObservedPlayerHabit::DirectMeleeStrike).empty());
        const std::string adaptMelee = AdaptiveBossLearningSystem::observePlayerAction(mem, "Seigneur Cendre", ObservedPlayerHabit::DirectMeleeStrike);
        assert(!adaptMelee.empty());
        assert(mem.learnedAcBonusThisTurn == 2);

        Player leader("Aurelia", ClassCatalog::createClassByName("Paladin"));
        DndAttributes highCha;
        highCha.setValues(12, 12, 12, 12, 12, 18);
        leader.setLoadedAttributes(highCha, 0);

        Monster bandit("Brigand", "Bandit", Race::Humain, 8, 100, 8, 12, 16, 0, 0);
        bandit.takeDamage(80); // 20% HP left
        const PsychologicalCombatAssessment psych = AdaptiveBossLearningSystem::assessEnemyPsychology(leader, bandit, 2, false);
        assert(psych.stance == PsychologicalStance::OpenToNegotiation);
        assert(psych.enemyHasDisadvantage);
        assert(!psych.rpLine.empty());
    }

    // 9. Inverted extreme races (+1/+2 everywhere, -6 on one stat), ranged detection, tactical contexts, and CHA/SAG/INT hooks.
    {
        const AttributeModifiers automatonMod = DndSystem::raceAttributeModifiers(CharacterRace::ForgeAutomaton);
        assert(automatonMod.cha == -6 && automatonMod.str == 2 && automatonMod.con == 2 && automatonMod.dex == 1 && automatonMod.intel == 1 && automatonMod.wis == 1);
        const AttributeModifiers demonMod = DndSystem::raceAttributeModifiers(CharacterRace::Demon);
        assert(demonMod.wis == -6 && demonMod.str == 2 && demonMod.cha == 2 && demonMod.dex == 1 && demonMod.con == 1 && demonMod.intel == 1);

        const DndAttributes automatonSpawn = DndSystem::buildSpawnAttributesFromAssignedPool(
            {14, 14, 14, 14, 14, 8}, CharacterRace::ForgeAutomaton, "Guerrier"
        );
        assert(automatonSpawn.getStrength() == 15);
        assert(automatonSpawn.getConstitution() == 15);
        assert(automatonSpawn.getCharisma() == DndSystem::MIN_STAT_FLOOR);

        Weapon bow("Arc long", "Arc de chasse", 50, WeaponType::Bow, 6, 10, 4, 100);
        Weapon crossbow("Arbalète légère", "Arbalète compacte", 55, WeaponType::Unknown, 7, 11, 4, 100);
        Weapon knives("Couteaux de lancer", "Lames équilibrées", 30, WeaponType::Dagger, 4, 7, 5, 100);
        Weapon sword("Épée longue", "Acier trempé", 60, WeaponType::Sword, 8, 12, 3, 100);
        assert(DndSystem::isRangedWeapon(bow));
        assert(DndSystem::isRangedWeapon(crossbow));
        assert(DndSystem::isRangedWeapon(knives));
        assert(!DndSystem::isRangedWeapon(sword));

        // Scoped tactical contexts reset cleanly on scope exit.
        assert(DndSystem::activeCombatAlliesCount() == 0);
        assert(!DndSystem::isArcaneAttackActive());
        {
            DndSystem::CombatPartyContextGuard partyGuard(2);
            DndSystem::ArcaneAttackContextGuard arcaneGuard;
            assert(DndSystem::activeCombatAlliesCount() == 2);
            assert(DndSystem::isArcaneAttackActive());

            Player caster("Sera", ClassCatalog::createClassByName("Mage"));
            DndAttributes highInt;
            highInt.setValues(8, 10, 10, 18, 14, 10);
            caster.setLoadedAttributes(highInt, 0);
            assert(DndSystem::arcaneSpellBonusDamage(caster) > 0);
            assert(DndSystem::arcaneAttackBonus(caster) > DndSystem::playerAttackBonus(caster, true));

            Monster target("Gobelin", "Gobelin", Race::Gobelin, 3, 50, 5, 5, 10, 0, 0);
            const PlayerAttackCheckResult spellCheck = DndSystem::resolvePlayerAttackCheck(caster, target, random, true);
            assert(spellCheck.d20.mode != RollAdvantageMode::Disadvantage);
        }
        assert(DndSystem::activeCombatAlliesCount() == 0);
        assert(!DndSystem::isArcaneAttackActive());

        // CHA shop negotiation & SAG exploration vigilance: neutral at 10, real bonuses/penalties away from 10.
        Player neutral("Base", ClassCatalog::createClassByName("Guerrier"));
        assert(DndSystem::charismaShopBuyModifierPercent(neutral) == 0);
        assert(DndSystem::charismaShopSellModifierPercent(neutral) == 0);
        assert(DndSystem::wisdomExplorationVigilanceBonusPercent(neutral) == 0);

        DndAttributes smoothTalker;
        smoothTalker.setValues(10, 10, 10, 10, 18, 19);
        neutral.setLoadedAttributes(smoothTalker, 0);
        assert(DndSystem::charismaShopBuyModifierPercent(neutral) < 0);
        assert(DndSystem::charismaShopSellModifierPercent(neutral) > 0);
        assert(DndSystem::wisdomExplorationVigilanceBonusPercent(neutral) > 0);

        DndAttributes awkwardLowWis;
        awkwardLowWis.setValues(14, 12, 14, 10, 4, 4);
        neutral.setLoadedAttributes(awkwardLowWis, 0);
        assert(DndSystem::charismaShopBuyModifierPercent(neutral) > 0);
        assert(DndSystem::charismaShopSellModifierPercent(neutral) < 0);
        assert(DndSystem::wisdomExplorationVigilanceBonusPercent(neutral) < 0);
    }

    std::cout << "DndAndCrossTrainingSystemTest: PASS\n";
    return 0;
}
