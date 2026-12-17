#include "character/RaceCatalog.hpp"
#include "class_system/ClassCatalog.hpp"
#include "combat/group/AdventurerRecruitPoolSystem.hpp"
#include "combat/CombatActions.hpp"
#include "combat/EnemyCombatQueue.hpp"
#include "story/HestiaArcSystem.hpp"
#include "core/Random.hpp"
#include "combat/system/ElementalAffinitySystem.hpp"
#include "entity/Player.hpp"
#include "item/material/MaterialCatalog.hpp"
#include "item/weapon/Weapon.hpp"
#include "progression/ActionMasterySystem.hpp"
#include "progression/DndSystem.hpp"
#include "world/clan/ClanHeadquartersSystem.hpp"
#include "world/home/HomeLifeAndRomanceSystem.hpp"
#include "world/home/PlayerHomeSystem.hpp"

#include <cassert>
#include <iostream>
#include <string>
#include <vector>

int main()
{
    // 1. 7th mastery (ReflexParry), innate race/class starter masteries, Bow Draw Stance, and Night visibility D&D rules.
    {
        Player goblinTrader("Grim", ClassCatalog::createClassByName("Marchand"));
        goblinTrader.setRace(CharacterRace::CounterGoblin);
        assert(ActionMasterySystem::innateStarterRankFor(goblinTrader, ActionMasteryKind::CounterBargaining) == 2);
        assert(ActionMasterySystem::rankFor(goblinTrader, ActionMasteryKind::CounterBargaining) >= 2);

        Player catDodger("Mina", ClassCatalog::createClassByName("Voleur"));
        catDodger.setRace(CharacterRace::SemiCat);
        assert(ActionMasterySystem::innateStarterRankFor(catDodger, ActionMasteryKind::AcrobaticEvasion) == 2);
        assert(ActionMasterySystem::acrobaticEvasionArmorClassBonus(catDodger) >= 1);

        Player duelist("Vane", ClassCatalog::createClassByName("Guerrier"));
        duelist.startDefensePosture(15, 5, "Garde");
        assert(ActionMasterySystem::reflexParryDefenseArmorClassBonus(duelist) >= 1);

        // Bow draw stance toggle: PowerDraw vs PreciseAim
        Player archer("Lira", ClassCatalog::createClassByName("Archer"));
        DndAttributes strongDex;
        strongDex.setValues(18, 18, 12, 10, 10, 10);
        archer.setLoadedAttributes(strongDex, 0);
        Weapon bow("Arc long", "Arc de chasse", 80, WeaponType::Bow, 8, 14, 4, 100);

        DndSystem::setBowDrawStance(archer, BowDrawStance::PowerDraw);
        const RangedWeaponCombatProfile powerProf = DndSystem::evaluateRangedWeaponProfile(archer, bow);
        assert(powerProf.accuracyAdjustment < 0);
        assert(powerProf.bonusDamage >= 3);

        DndSystem::setBowDrawStance(archer, BowDrawStance::PreciseAim);
        const RangedWeaponCombatProfile preciseProf = DndSystem::evaluateRangedWeaponProfile(archer, bow);
        assert(preciseProf.accuracyAdjustment == 0);
        assert(preciseProf.bonusDamage < powerProf.bonusDamage);

        // Night visibility: advance time to Nuit
        Player elf("Lyra", ClassCatalog::createClassByName("Archer"));
        elf.setRace(CharacterRace::DarkElf);
        Player human("Luc", ClassCatalog::createClassByName("Archer"));
        human.setRace(CharacterRace::Human);
        while (elf.getCurrentDayPartName() != "Nuit")
        {
            elf.advanceWorldDayUnits(1);
            human.advanceWorldDayUnits(1);
        }
        assert(DndSystem::nightVisibilityAccuracyModifier(elf, false) == 1);
        assert(DndSystem::nightVisibilityEscapeBonusPercent(elf) == 4);
        assert(DndSystem::nightVisibilityAccuracyModifier(human, false) == -1);
        human.getInventory().addMaterial(MaterialCatalog::createById("sanctuary_candle", 1));
        assert(DndSystem::nightVisibilityAccuracyModifier(human, false) == 0);
    }

    // 2. HQ Recruit Field Specialties & Clan Intercity Convoys.
    {
        Player leader("Aurelia", ClassCatalog::createClassByName("Guerrier"));
        leader.recordCanonicalEvent("clan_hq_state", "built", "city=valebrume | built_day=0 | building_level=3 | beds=5 | quest_board=2 | counter=1", 1);
        leader.recordCanonicalEvent("clan_hq_building_expansions", "level_2", "lv2", 1);
        leader.recordCanonicalEvent("clan_hq_building_expansions", "level_3", "lv3", 1);
        leader.recordCanonicalEvent("clan_hq_training_hall_upgrades", "level_1", "training", 1);
        leader.recordCanonicalEvent("clan_hq_logistics_depot_upgrades", "level_1", "logistics", 1);
        leader.recordCanonicalEvent("pnj_recrutables_retenus", "Boros", "Boros | race=Humain | profil=Éclaireur | trait=fiable | niveau_recrutement=8 | rang_origine_index=1 | part_base=18 | salaire=90 | profil_seulement=1", 1);
        leader.recordCanonicalEvent("recrues_engagees", "Boros", "Boros engagé", 1);
        std::string reason;
        assert(ClanHeadquartersSystem::assignRecruit(leader, "Boros", reason));

        leader.getInventory().earnCopper(5000);
        assert(ClanHeadquartersSystem::trainResidentSpecialty(leader, "Boros", ClanRecruitFieldSpecialty::Scout, reason));
        assert(ClanHeadquartersSystem::residentSpecialtyFor(leader, "Boros") == ClanRecruitFieldSpecialty::Scout);

        ClanConvoyReport convoy;
        assert(ClanHeadquartersSystem::canDispatchIntercityConvoy(leader, "rocheveille", reason));
        assert(ClanHeadquartersSystem::dispatchIntercityConvoy(leader, "rocheveille", convoy, reason));
        assert(convoy.dispatched);
        assert(convoy.returnedCopper > 0);
        assert(!convoy.lines.empty());
        // Cooldown prevents immediate spam
        assert(!ClanHeadquartersSystem::canDispatchIntercityConvoy(leader, "rocheveille", reason));
    }

    // 3. Realistic NPC orientations, non-omniscient discovery, artisan Ring of Bond quest, bounded cohabitation, and daily spouse domestic life.
    {
        // Check realistic majority hetero + homo/bi/pan variety in catalog
        int heteroCount = 0, homoCount = 0, biCount = 0, panCount = 0;
        for (const RomanceableNpcProfile& p : HomeLifeAndRomanceSystem::catalog())
        {
            if (p.orientation == NpcRomanticOrientation::Heterosexual) ++heteroCount;
            else if (p.orientation == NpcRomanticOrientation::Homosexual) ++homoCount;
            else if (p.orientation == NpcRomanticOrientation::Bisexual) ++biCount;
            else if (p.orientation == NpcRomanticOrientation::Pansexual) ++panCount;
        }
        assert(heteroCount > homoCount + biCount + panCount - 1);
        assert(homoCount >= 1 && biCount >= 1 && panCount >= 1);

        const RomanceableNpcProfile* claire = HomeLifeAndRomanceSystem::findById("claire_herboriste"); // Female Hetero
        const RomanceableNpcProfile* camille = HomeLifeAndRomanceSystem::findById("camille_barde");    // Female Homo
        const RomanceableNpcProfile* noa = HomeLifeAndRomanceSystem::findById("noa_apothicaire");      // NonBinary Pan
        assert(claire != nullptr && camille != nullptr && noa != nullptr);

        Player maleHero("Louis", ClassCatalog::createClassByName("Guerrier"));
        maleHero.setAppearanceProfile(22, "Homme", "Morphologie standard");
        maleHero.setLoadedProgress(30, 0, 0);
        AdventurerRecruitPoolSystem::setRomanceSearchMode(maleHero, RomanceSearchMode::Open);
        Player femaleHero("Elena", ClassCatalog::createClassByName("Guerrier"));
        femaleHero.setAppearanceProfile(22, "Femme", "Morphologie standard");
        femaleHero.setLoadedProgress(30, 0, 0);
        Player nbHero("Alex", ClassCatalog::createClassByName("Guerrier"));
        nbHero.setAppearanceProfile(22, "Non-binaire / autre", "Morphologie standard");
        nbHero.setLoadedProgress(30, 0, 0);

        std::string rp;
        assert(HomeLifeAndRomanceSystem::isRomanticallyCompatible(maleHero, *claire, rp));
        assert(!HomeLifeAndRomanceSystem::isRomanticallyCompatible(femaleHero, *claire, rp));
        assert(HomeLifeAndRomanceSystem::isRomanticallyCompatible(femaleHero, *camille, rp));
        assert(!HomeLifeAndRomanceSystem::isRomanticallyCompatible(maleHero, *camille, rp));
        assert(HomeLifeAndRomanceSystem::isRomanticallyCompatible(nbHero, *noa, rp));

        // Buy home and test bounded cohabitation (max 1 closest ally + player guest >= 3 shared missions)
        maleHero.getInventory().earnCopper(30000);
        assert(PlayerHomeSystem::registerPurchase(maleHero, "valebrume", true, maleHero.getWorldDaysElapsed()));
        maleHero.recordCanonicalEvent("pnj_recrutables_retenus", "Aline", "Aline | profil_seulement=1", 1);
        maleHero.recordCanonicalEvent("recrues_engagees", "Aline", "Aline engagée", 1);
        maleHero.recordCanonicalEvent("pnj_recrutables_retenus", "Celia", "Celia | profil_seulement=1", 1);
        maleHero.recordCanonicalEvent("recrues_engagees", "Celia", "Celia engagée", 1);

        std::string reason;
        assert(HomeLifeAndRomanceSystem::setClosestAllyResident(maleHero, "Aline", reason));
        assert(HomeLifeAndRomanceSystem::closestAllyResident(maleHero) == "Aline");
        assert(!HomeLifeAndRomanceSystem::setClosestAllyResident(maleHero, "Celia", reason)); // Strictly max 1 closest ally!

        assert(!HomeLifeAndRomanceSystem::invitePlayerGuest(maleHero, "AmiCoop", 2, reason)); // < 3 shared missions blocked
        assert(HomeLifeAndRomanceSystem::invitePlayerGuest(maleHero, "AmiCoop", 3, reason));

        // Build affinity 3 with Claire across 3 days (non-omniscient discovery at affinity 2)
        std::vector<std::string> lines;
        assert(!HomeLifeAndRomanceSystem::hasDiscoveredRomanticCompatibility(maleHero, claire->id));
        assert(HomeLifeAndRomanceSystem::spendTimeWithNpc(maleHero, claire->id, lines, reason));
        maleHero.advanceWorldDays(1);
        assert(HomeLifeAndRomanceSystem::spendTimeWithNpc(maleHero, claire->id, lines, reason));
        assert(HomeLifeAndRomanceSystem::hasDiscoveredRomanticCompatibility(maleHero, claire->id));
        maleHero.advanceWorldDays(1);
        assert(HomeLifeAndRomanceSystem::spendTimeWithNpc(maleHero, claire->id, lines, reason));
        assert(HomeLifeAndRomanceSystem::affinityWith(maleHero, claire->id) == 3);

        // Full Ring of Bond quest: start -> forge -> optional bless -> propose -> married!
        assert(HomeLifeAndRomanceSystem::startRingQuest(maleHero, claire->id, lines, reason));
        assert(HomeLifeAndRomanceSystem::ringQuestStatus(maleHero).stage == RingQuestStage::GatheringMaterials);

        maleHero.getInventory().addMaterial(MaterialCatalog::createById("rusted_metal_fragment", 6));
        maleHero.getInventory().addMaterial(MaterialCatalog::createById("arcane_dust", 2));
        maleHero.getInventory().addMaterial(MaterialCatalog::createById("sun_dried_clay", 4));
        maleHero.getInventory().addMaterial(MaterialCatalog::createById("sanctuary_candle", 1));

        assert(HomeLifeAndRomanceSystem::forgeRingOfBond(maleHero, lines, reason));
        assert(HomeLifeAndRomanceSystem::ringQuestStatus(maleHero).stage == RingQuestStage::RingForged);
        assert(HomeLifeAndRomanceSystem::blessRingOfBond(maleHero, lines, reason));
        assert(HomeLifeAndRomanceSystem::ringQuestStatus(maleHero).stage == RingQuestStage::RingBlessed);
        assert(HomeLifeAndRomanceSystem::completeMarriageProposal(maleHero, lines, reason));
        assert(maleHero.getHomeState().npcSpouseName == claire->name);

        // Daily home-cooked meal (1/day) + spouse household income after 6 days (capped)
        maleHero.takeDamage(20);
        int healedHp = 0;
        assert(HomeLifeAndRomanceSystem::takeHomeCookedMeal(maleHero, healedHp, reason));
        assert(healedHp > 0);
        assert(!HomeLifeAndRomanceSystem::takeHomeCookedMeal(maleHero, healedHp, reason)); // 1/day cap

        maleHero.advanceWorldDays(6);
        long long collected = 0;
        const long long copperBefore = maleHero.getInventory().getTotalCopper();
        assert(HomeLifeAndRomanceSystem::collectHouseholdIncome(maleHero, collected, reason));
        assert(collected > 0 && collected <= HomeLifeAndRomanceSystem::HouseholdChestCapCopper);
        assert(maleHero.getInventory().getTotalCopper() == copperBefore + collected);

        // Spouse mourning epilogue on permanent death + voluntary divorce & clean remarriage cycle
        const std::string epilogue = HomeLifeAndRomanceSystem::buildSpouseMourningEpilogue(maleHero);
        assert(epilogue.find(claire->name) != std::string::npos);

        lines.clear();
        assert(HomeLifeAndRomanceSystem::divorceSpouse(maleHero, lines, reason));
        assert(maleHero.getHomeState().npcSpouseName.empty());
        assert(HomeLifeAndRomanceSystem::ringQuestStatus(maleHero).stage == RingQuestStage::NotStarted);
        assert(HomeLifeAndRomanceSystem::buildSpouseMourningEpilogue(maleHero).empty());

        // 5. Vast romance pool: 120+ catalog NPCs across all 10 cities + racial preference rules + infinite procedural encounters!
        assert(HomeLifeAndRomanceSystem::catalog().size() >= 120);
        int sameRacePolicyCount = 0;
        int kindredPolicyCount = 0;
        int dislikedPolicyCount = 0;
        for (const RomanceableNpcProfile& p : HomeLifeAndRomanceSystem::catalog())
        {
            if (p.racialPolicy == NpcRacialPreferencePolicy::SameRaceOnly) ++sameRacePolicyCount;
            else if (p.racialPolicy == NpcRacialPreferencePolicy::KindredOnly) ++kindredPolicyCount;
            else if (p.racialPolicy == NpcRacialPreferencePolicy::DislikesSpecificRaces) ++dislikedPolicyCount;
        }
        assert(sameRacePolicyCount >= 10 && kindredPolicyCount >= 5 && dislikedPolicyCount >= 10);

        // Test racial preference/prejudice checks directly (SameRaceOnly, KindredOnly, DislikesSpecificRaces)
        const RomanceableNpcProfile* hugo = HomeLifeAndRomanceSystem::findById("hugo_marchand");   // Human Male Hetero, dislikes Demon & Vampire
        const RomanceableNpcProfile* thomas = HomeLifeAndRomanceSystem::findById("thomas_eclaireur"); // Human Male Hetero, SameRaceOnly
        const RomanceableNpcProfile* nadia = HomeLifeAndRomanceSystem::findById("nadia_forgeronne");  // Dwarf Female Hetero, KindredOnly
        assert(hugo != nullptr && thomas != nullptr && nadia != nullptr);

        Player demonWoman("Lilith", ClassCatalog::createClassByName("Guerrier"));
        demonWoman.setRace(CharacterRace::Demon);
        demonWoman.setAppearanceProfile(24, "Femme", "Morphologie standard");
        demonWoman.setLoadedProgress(40, 0, 0);
        Player elfWoman("Lyra", ClassCatalog::createClassByName("Guerrier"));
        elfWoman.setRace(CharacterRace::Elf);
        elfWoman.setAppearanceProfile(24, "Femme", "Morphologie standard");
        elfWoman.setLoadedProgress(40, 0, 0);
        Player humanWoman("Marie", ClassCatalog::createClassByName("Guerrier"));
        humanWoman.setRace(CharacterRace::Human);
        humanWoman.setAppearanceProfile(24, "Femme", "Morphologie standard");
        humanWoman.setLoadedProgress(40, 0, 0);
        Player dwarfMan("Thorin", ClassCatalog::createClassByName("Guerrier"));
        dwarfMan.setRace(CharacterRace::Dwarf);
        dwarfMan.setAppearanceProfile(30, "Homme", "Morphologie standard");
        dwarfMan.setLoadedProgress(40, 0, 0);

        // Also test NPC minimum level criterion on seasoned romanceable NPCs (e.g. Thomas requires level 35)
        Player lowLevelHumanWoman("JeuneMarie", ClassCatalog::createClassByName("Guerrier"));
        lowLevelHumanWoman.setRace(CharacterRace::Human);
        lowLevelHumanWoman.setAppearanceProfile(20, "Femme", "Morphologie standard");
        lowLevelHumanWoman.setLoadedProgress(25, 0, 0);
        assert(!HomeLifeAndRomanceSystem::isRomanticallyCompatible(lowLevelHumanWoman, *thomas, rp));
        assert(rp.find("niveau 35") != std::string::npos);

        assert(!HomeLifeAndRomanceSystem::isRaciallyCompatible(demonWoman, *hugo, rp)); // Prejudice vs Demon
        assert(!HomeLifeAndRomanceSystem::isRomanticallyCompatible(demonWoman, *hugo, rp));
        assert(HomeLifeAndRomanceSystem::isRomanticallyCompatible(humanWoman, *hugo, rp));

        assert(!HomeLifeAndRomanceSystem::isRaciallyCompatible(elfWoman, *thomas, rp)); // SameRaceOnly (Human)
        assert(HomeLifeAndRomanceSystem::isRomanticallyCompatible(humanWoman, *thomas, rp));

        assert(!HomeLifeAndRomanceSystem::isRaciallyCompatible(maleHero, *nadia, rp));  // Human not in Dwarf kindred group
        assert(HomeLifeAndRomanceSystem::isRomanticallyCompatible(dwarfMan, *nadia, rp));

        // Infinite procedural NPC generation + pre-home courtship & Ring quest!
        Player traveler("Voyageur", ClassCatalog::createClassByName("Guerrier"));
        traveler.setRace(CharacterRace::Human);
        traveler.setAppearanceProfile(25, "Homme", "Morphologie standard");
        traveler.setLoadedProgress(25, 0, 0);
        AdventurerRecruitPoolSystem::setRomanceSearchMode(traveler, RomanceSearchMode::Open);
        traveler.getInventory().earnCopper(40000);
        traveler.getInventory().addMaterial(MaterialCatalog::createById("rusted_metal_fragment", 6));
        traveler.getInventory().addMaterial(MaterialCatalog::createById("arcane_dust", 2));
        traveler.getInventory().addMaterial(MaterialCatalog::createById("sun_dried_clay", 4));

        RomanceableNpcProfile proc1, proc2;
        lines.clear();
        assert(HomeLifeAndRomanceSystem::meetNewProceduralNpc(traveler, "karak_nain", proc1, lines));
        assert(HomeLifeAndRomanceSystem::meetNewProceduralNpc(traveler, "karak_nain", proc2, lines));
        assert(proc1.id != proc2.id && proc1.procedural && proc2.procedural);
        assert(HomeLifeAndRomanceSystem::discoveredProceduralNpcsInCity(traveler, "karak_nain").size() == 2);
        RomanceableNpcProfile resolvedProc1;
        assert(HomeLifeAndRomanceSystem::resolveProfile(proc1.id, resolvedProc1));
        assert(resolvedProc1.name == proc1.name && resolvedProc1.race == proc1.race);

        // Court Claire BEFORE buying a house: at level 25 flirts work, but Ring/marriage waits for level 30!
        for (int d = 0; d < 3; ++d)
        {
            traveler.advanceWorldDays(1);
            assert(HomeLifeAndRomanceSystem::spendTimeWithNpc(traveler, claire->id, lines, reason));
        }
        assert(HomeLifeAndRomanceSystem::hasDiscoveredRomanticCompatibility(traveler, claire->id)); // Flirt allowed at level 25!
        assert(!HomeLifeAndRomanceSystem::startRingQuest(traveler, claire->id, lines, reason));     // Marriage locked until level 30!
        traveler.setLoadedProgress(30, 0, 0);
        assert(HomeLifeAndRomanceSystem::startRingQuest(traveler, claire->id, lines, reason));
        assert(HomeLifeAndRomanceSystem::forgeRingOfBond(traveler, lines, reason));
        assert(!HomeLifeAndRomanceSystem::completeMarriageProposal(traveler, lines, reason)); // Needs a house to move in!
        assert(PlayerHomeSystem::registerPurchase(traveler, "valebrume", true, traveler.getWorldDaysElapsed()));
        assert(HomeLifeAndRomanceSystem::completeMarriageProposal(traveler, lines, reason));
        assert(traveler.getHomeState().npcSpouseName == claire->name);
    }

    // 6. 18 organic passive masteries (spawn affinities + Rank 5 signature perks + gameplay bonuses)
    {
        Player dwarfAlch("Bram", ClassCatalog::createClassByName("Alchimiste"));
        dwarfAlch.setRace(CharacterRace::Dwarf);
        assert(ActionMasterySystem::allKinds().size() == 18);
        assert(ActionMasterySystem::allProgress(dwarfAlch).size() == 18);
        assert(ActionMasterySystem::rankFor(dwarfAlch, ActionMasteryKind::FieldFirstAid) >= 2);
        assert(ActionMasterySystem::rankFor(dwarfAlch, ActionMasteryKind::ArtisanEye) >= 2);
        assert(ActionMasterySystem::fieldFirstAidHealBonusPercent(dwarfAlch) >= 8);

        Player nightAssassin("Vex", ClassCatalog::createClassByName("Assassin"));
        nightAssassin.setRace(CharacterRace::DarkElf);
        assert(ActionMasterySystem::rankFor(nightAssassin, ActionMasteryKind::NightInstinct) >= 2);
        assert(ActionMasterySystem::rankFor(nightAssassin, ActionMasteryKind::QuickFootwork) >= 1);
        assert(ActionMasterySystem::quickFootworkInitiativeBonus(nightAssassin) >= 1);

        // Practice to Rank 5 -> signature perk unlocked!
        const std::string rank5Msg = ActionMasterySystem::recordPractice(dwarfAlch, ActionMasteryKind::HeavyWeaponMomentum, 80);
        assert(ActionMasterySystem::hasRank5Signature(dwarfAlch, ActionMasteryKind::HeavyWeaponMomentum));
        assert(rank5Msg.find("Signature Rang 5") != std::string::npos);
        assert(ActionMasterySystem::heavyWeaponMomentumDamageBonus(dwarfAlch) == 6);
    }

    // 7. 120+ named adventurers + infinite procedural adventurers + class/race/rare gender/min-level criteria + OFF defaults & level gates (5 team / 10 romance) + ~10% stubborn NPCs
    {
        const auto& advCatalog = AdventurerRecruitPoolSystem::catalog();
        assert(advCatalog.size() >= 120);

        int classRestricted = 0;
        int raceRestricted = 0;
        int genderBiased = 0;
        int levelGatedAdv = 0;
        int stubbornCount = 0;
        for (const AdventurerCandidateProfile& a : advCatalog)
        {
            if (a.classPreference != AdventurerClassPreference::OpenToAnyClass) ++classRestricted;
            if (a.racialPolicy != NpcRacialPreferencePolicy::OpenToAll) ++raceRestricted;
            if (a.genderBias != AdventurerGenderBias::NoBias) ++genderBiased;
            if (a.minPlayerLevel > 0) ++levelGatedAdv;
            if (AdventurerRecruitPoolSystem::isStubbornSolicitor(a.id)) ++stubbornCount;
        }
        assert(classRestricted >= 30);
        assert(raceRestricted >= 25);
        assert(genderBiased >= 2 && genderBiased <= 25); // rare ~8% detail
        assert(levelGatedAdv >= 30); // seasoned adventurers require minimum player level
        assert(stubbornCount >= 3 && stubbornCount <= 28); // ~10% stubborn solicitors

        // Verify OFF defaults and level gates (level 15 for team, level 25 for flirts, level 30 for marriage)
        Player rookie("Débutant", ClassCatalog::createClassByName("Guerrier"));
        rookie.setRace(CharacterRace::Human);
        rookie.setAppearanceProfile(20, "Homme", "Morphologie standard");
        assert(AdventurerRecruitPoolSystem::romanceSearchMode(rookie) == RomanceSearchMode::Closed);
        assert(AdventurerRecruitPoolSystem::teamRecruitmentMode(rookie) == TeamRecruitmentMode::SoloOnly);
        std::string gateReason;
        assert(!AdventurerRecruitPoolSystem::trySetTeamRecruitmentMode(rookie, TeamRecruitmentMode::OpenBoth, gateReason));
        assert(!AdventurerRecruitPoolSystem::trySetRomanceSearchMode(rookie, RomanceSearchMode::Open, gateReason));
        assert(!AdventurerRecruitPoolSystem::willNpcAttemptTeamApproach(rookie, advCatalog.front().id, false));
        assert(!AdventurerRecruitPoolSystem::willNpcAttemptRomanceApproach(rookie, "claire_herboriste"));

        rookie.setLoadedProgress(14, 0, 0);
        assert(!AdventurerRecruitPoolSystem::trySetTeamRecruitmentMode(rookie, TeamRecruitmentMode::RecruitingOnly, gateReason));
        rookie.setLoadedProgress(15, 0, 0);
        assert(AdventurerRecruitPoolSystem::trySetTeamRecruitmentMode(rookie, TeamRecruitmentMode::RecruitingOnly, gateReason));
        assert(!AdventurerRecruitPoolSystem::trySetRomanceSearchMode(rookie, RomanceSearchMode::Open, gateReason));
        rookie.setLoadedProgress(24, 0, 0);
        assert(!AdventurerRecruitPoolSystem::trySetRomanceSearchMode(rookie, RomanceSearchMode::Open, gateReason));
        rookie.setLoadedProgress(25, 0, 0);
        assert(AdventurerRecruitPoolSystem::trySetRomanceSearchMode(rookie, RomanceSearchMode::Open, gateReason));

        Player captain("Capitaine", ClassCatalog::createClassByName("Guerrier"));
        captain.setRace(CharacterRace::Human);
        captain.setAppearanceProfile(26, "Homme", "Morphologie standard");
        captain.setLoadedProgress(40, 0, 0);

        // Verify high-level adventurer rejects under-levelled leader (level 15 vs veteran requiring 20+)
        Player lvl15Captain("Cap15", ClassCatalog::createClassByName("Guerrier"));
        lvl15Captain.setRace(CharacterRace::Human);
        lvl15Captain.setAppearanceProfile(24, "Homme", "Morphologie standard");
        lvl15Captain.setLoadedProgress(15, 0, 0);
        bool checkedLevelRejection = false;
        for (const AdventurerCandidateProfile& a : advCatalog)
        {
            if (a.minPlayerLevel >= 20)
            {
                std::string lvlRp;
                assert(!AdventurerRecruitPoolSystem::isTeamCompatible(lvl15Captain, a, lvlRp));
                assert(lvlRp.find("minimum requis") != std::string::npos);
                checkedLevelRejection = true;
                break;
            }
        }
        assert(checkedLevelRejection);

        // Infinite procedural adventurer generation & persistence
        AdventurerCandidateProfile pAdv1, pAdv2, resolved;
        std::vector<std::string> advLines;
        assert(AdventurerRecruitPoolSystem::meetNewProceduralAdventurer(captain, "valebrume", pAdv1, advLines));
        assert(AdventurerRecruitPoolSystem::meetNewProceduralAdventurer(captain, "valebrume", pAdv2, advLines));
        assert(pAdv1.id != pAdv2.id && pAdv1.procedural && pAdv2.procedural);
        assert(AdventurerRecruitPoolSystem::discoveredProceduralAdventurersInCity(captain, "valebrume").size() == 2);
        assert(AdventurerRecruitPoolSystem::resolveProfile(pAdv1.id, resolved));
        assert(resolved.name == pAdv1.name && resolved.className == pAdv1.className);

        // Social preferences ON/OFF + ~10% stubborn exception
        AdventurerRecruitPoolSystem::setRomanceSearchMode(captain, RomanceSearchMode::Closed);
        assert(AdventurerRecruitPoolSystem::romanceSearchMode(captain) == RomanceSearchMode::Closed);
        AdventurerRecruitPoolSystem::setTeamRecruitmentMode(captain, TeamRecruitmentMode::SoloOnly);
        assert(AdventurerRecruitPoolSystem::teamRecruitmentMode(captain) == TeamRecruitmentMode::SoloOnly);

        int willApproachWhenSolo = 0;
        for (const AdventurerCandidateProfile& a : advCatalog)
        {
            if (AdventurerRecruitPoolSystem::willNpcAttemptTeamApproach(captain, a.id, false))
            {
                ++willApproachWhenSolo;
            }
        }
        assert(willApproachWhenSolo == stubbornCount);

        // Switch back to RecruitingOnly and retain a compatible adventurer into real pnj_recrutables_retenus
        AdventurerRecruitPoolSystem::setTeamRecruitmentMode(captain, TeamRecruitmentMode::RecruitingOnly);
        bool retainedOne = false;
        for (const AdventurerCandidateProfile& a : advCatalog)
        {
            std::string compatRp;
            if (AdventurerRecruitPoolSystem::isTeamCompatible(captain, a, compatRp))
            {
                std::vector<std::string> outL;
                std::string outR;
                assert(AdventurerRecruitPoolSystem::attemptRetainCandidate(captain, a.id, outL, outR));
                retainedOne = true;
                break;
            }
        }
        assert(retainedOne);
    }

    // 8. Etape 7.2 Origins environmental traits across 26 races & elemental affinities
    {
        const RaceOriginsEnvironmentEffect vampSun = RaceCatalog::evaluateEnvironmentalModifiers(CharacterRace::Vampire, "Midi", "valebrume");
        const RaceOriginsEnvironmentEffect vampNight = RaceCatalog::evaluateEnvironmentalModifiers(CharacterRace::Vampire, "Nuit", "valebrume");
        assert(vampSun.accuracyDelta < 0 && vampSun.initiativeDelta < 0);
        assert(vampNight.accuracyDelta > 0 && vampNight.initiativeDelta > 0 && vampNight.escapeBonusPercent > 0);

        const RaceOriginsEnvironmentEffect lizardWater = RaceCatalog::evaluateEnvironmentalModifiers(CharacterRace::SemiLizard, "Matin", "palentopia");
        const RaceOriginsEnvironmentEffect lizardCold = RaceCatalog::evaluateEnvironmentalModifiers(CharacterRace::SemiLizard, "Matin", "lys_de_givre");
        assert(lizardWater.accuracyDelta > 0 && lizardWater.escapeBonusPercent >= 6);
        assert(lizardCold.initiativeDelta < 0);

        const RaceOriginsEnvironmentEffect dwarfMine = RaceCatalog::evaluateEnvironmentalModifiers(CharacterRace::Dwarf, "Matin", "karak_nain");
        assert(dwarfMine.accuracyDelta > 0 && dwarfMine.explorationVigilanceBonusPercent >= 8);

        const RaceOriginsEnvironmentEffect elfForest = RaceCatalog::evaluateEnvironmentalModifiers(CharacterRace::Elf, "Matin", "fleche_lymerie");
        assert(elfForest.escapeBonusPercent >= 5 && elfForest.explorationVigilanceBonusPercent >= 6);

        Player skel("Osselet", ClassCatalog::createClassByName("Mage"));
        skel.setRace(CharacterRace::ScholarSkeleton);
        assert(ElementalAffinitySystem::getElementalModifierPercent(skel, "fire") > 100);
        assert(ElementalAffinitySystem::getElementalModifierPercent(skel, "poison") < 100);
        assert(ElementalAffinitySystem::getElementalModifierPercent(skel, "bleeding") < 100);

        Player slime("Gelée", ClassCatalog::createClassByName("Guerrier"));
        slime.setRace(CharacterRace::AwakenedSlime);
        assert(ElementalAffinitySystem::getElementalModifierPercent(slime, "poison") < 100);
        assert(ElementalAffinitySystem::getElementalModifierPercent(slime, "frost") > 100);

        Player automaton("Boulon", ClassCatalog::createClassByName("Guerrier"));
        automaton.setRace(CharacterRace::ForgeAutomaton);
        assert(ElementalAffinitySystem::getElementalModifierPercent(automaton, "bleeding") < 100);
        assert(ElementalAffinitySystem::getElementalModifierPercent(automaton, "shock") > 100);
    }

    // 9. Broken weapon blocks weapon techniques & martial class skills (while pure casters stay usable),
    //    enemy reinforcement call counter, and innocent Hestia everyday visit moments!
    {
        Player warrior("LameBrisée", ClassCatalog::createClassByName("Guerrier"));
        Weapon sword("Épée d'acier", "Lame de test", 100, WeaponType::Sword, 10, 15, 2, 10);
        sword.loseDurability(10);
        assert(sword.isBroken());
        warrior.getInventory().addWeapon(sword);
        assert(warrior.equipWeapon(warrior.getInventory().getWeaponCount() - 1));

        std::string blockReason;
        assert(CombatActions::hasBrokenEquippedWeapon(warrior));
        assert(!CombatActions::canUseWeaponTechnique(warrior, blockReason));
        assert(!CombatActions::canUseClassWeaponSkill(warrior, blockReason));

        Player mage("Arcaniste", ClassCatalog::createClassByName("Mage"));
        Weapon brokenStaff("Bâton usé", "Catalyseur de test", 80, WeaponType::Staff, 5, 8, 1, 5);
        brokenStaff.loseDurability(5);
        assert(brokenStaff.isBroken());
        mage.getInventory().addWeapon(brokenStaff);
        assert(mage.equipWeapon(mage.getInventory().getWeaponCount() - 1));
        assert(!CombatActions::canUseWeaponTechnique(mage, blockReason));
        assert(CombatActions::canUseClassWeaponSkill(mage, blockReason)); // Pure caster can still cast spells!

        EnemyCombatQueue wave;
        assert(wave.getReinforcementCallCount() == 0);
        wave.recordReinforcementCall();
        wave.recordReinforcementCall();
        assert(wave.getReinforcementCallCount() == 2);

        Player protector("Protecteur", ClassCatalog::createClassByName("Guerrier"));
        assert(HestiaArcSystem::completeMainStoryRescue(protector, "guild_diane", false));
        Random rng;
        const std::vector<std::string> visitLines = HestiaArcSystem::visit(protector, 1, rng);
        assert(visitLines.size() >= 3); // Includes base line + innocent everyday scene + trust!
        assert(HestiaArcSystem::shareActivity(protector, 2, HestiaActivityKind::TellAdventureStory, rng).size() >= 3);
        assert(HestiaArcSystem::shareActivity(protector, 3, HestiaActivityKind::CookSnackTogether, rng).size() >= 3);
        assert(HestiaArcSystem::shareActivity(protector, 4, HestiaActivityKind::AdmireTreasures, rng).size() >= 3);
        assert(HestiaArcSystem::shareActivity(protector, 5, HestiaActivityKind::GardenAndNature, rng).size() >= 3);
        assert(HestiaArcSystem::shareActivity(protector, 6, HestiaActivityKind::MapLesson, rng).size() >= 3);

        // Rich daily interactions for spouse, best friend roommate, and Clan HQ!
        protector.setLoadedProgress(20, 0, 0);
        protector.setAppearanceProfile(24, "Homme", "Morphologie standard");
        protector.getInventory().earnCopper(60000);
        assert(PlayerHomeSystem::registerPurchase(protector, "valebrume", true, 1));
        assert(PlayerHomeSystem::registerNpcSpouse(protector, "Claire Valmont", true));
        protector.recordCanonicalEvent("pnj_recrutables_retenus", "Benoit", "Benoit | profil_seulement=1", 1);
        protector.recordCanonicalEvent("recrues_engagees", "Benoit", "Benoit engagé", 1);
        std::string socialReason;
        assert(HomeLifeAndRomanceSystem::setClosestAllyResident(protector, "Benoit", socialReason));

        std::vector<std::string> spLines, bfLines, hqLines;
        assert(HomeLifeAndRomanceSystem::shareSpouseMoment(protector, SpouseDailyActivity::TalkAboutDay, spLines, socialReason) && !spLines.empty());
        assert(HomeLifeAndRomanceSystem::shareSpouseMoment(protector, SpouseDailyActivity::StrollInCity, spLines, socialReason));
        assert(HomeLifeAndRomanceSystem::shareBestFriendMoment(protector, RoommateActivity::MaintainGearTogether, bfLines, socialReason) && !bfLines.empty());
        assert(HomeLifeAndRomanceSystem::shareBestFriendMoment(protector, RoommateActivity::DiceOrCardGame, bfLines, socialReason));

        protector.recordCanonicalEvent("clan_hq_state", "built", "city=valebrume | QG construit", 1);
        assert(ClanHeadquartersSystem::shareHqDailyLife(protector, ClanHqLifeActivity::ChatWithResidents, hqLines, socialReason) && !hqLines.empty());
        assert(ClanHeadquartersSystem::shareHqDailyLife(protector, ClanHqLifeActivity::TourWorkshops, hqLines, socialReason));
        assert(ClanHeadquartersSystem::shareHqDailyLife(protector, ClanHqLifeActivity::CheckNoticeBoardAnecdotes, hqLines, socialReason));
        assert(ClanHeadquartersSystem::shareHqDailyLife(protector, ClanHqLifeActivity::EveningCampfireRound, hqLines, socialReason));
    }

    std::cout << "HomeRomanceAndExpansionTest: PASS\n";
    return 0;
}
