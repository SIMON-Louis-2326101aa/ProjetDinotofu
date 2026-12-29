// EN: EndToEndProgressionAndSaveIntegrityTest.cpp validates P0.2 (1-15-30-50 progression), P0.3 (long-session save/load diff), P0.5 (anti-exploit economy), P1.2 (12 localized quest chains), and P2.1 (anonymized diagnostic report).
// FR: EndToEndProgressionAndSaveIntegrityTest.cpp valide P0.2 (parcours 1-15-30-50), P0.3 (intégrité save/load longue durée), P0.5 (anti-exploit économique), P1.2 (12 chaînes de quêtes locales) et P2.1 (rapport diagnostic anonymisé).

#include "boss/BossCatalog.hpp"
#include "character/RaceCatalog.hpp"
#include "character/RandomCharacterGenerator.hpp"
#include "class_system/ClassCatalog.hpp"
#include "class_system/ClassPowerPackSystem.hpp"
#include "combat/CombatResumeSystem.hpp"
#include "combat/EnemyCombatQueue.hpp"
#include "combat/modes/boss/BossPveRulesAndConsequences.hpp"
#include "combat/action/CombatPotion.hpp"
#include "combat/ai/CombatAI.hpp"
#include "combat/group/AdventurerRecruitPoolSystem.hpp"
#include "core/Console.hpp"
#include "core/Random.hpp"
#include "core/UiLocalizationSystem.hpp"
#include "core/VersionInfo.hpp"
#include "diagnostic/RuntimeLog.hpp"
#include "economy/shop/ShopCatalog.hpp"
#include "economy/shop/ShopTransactionSystem.hpp"
#include "entity/Player.hpp"
#include "interface/menu/PostCombatMenu.hpp"
#include "item/material/MaterialCatalog.hpp"
#include "progression/ActionMasterySystem.hpp"
#include "progression/DndSystem.hpp"
#include "progression/OathSystem.hpp"
#include "progression/TitleCatalog.hpp"
#include "progression/TournamentSystem.hpp"
#include "quest/LocalizedQuestChainSystem.hpp"
#include "quest/ProceduralChallengeAndQuestSystem.hpp"
#include "reward/GiftCodeSystem.hpp"
#include "save/SaveIntegritySystem.hpp"
#include "save/SaveJsonCodec.hpp"
#include "save/SaveManager.hpp"
#include "security/Ed25519Verifier.hpp"
#include "world/ArtisanTradeSystem.hpp"
#include "world/City.hpp"
#include "world/CityTravelRules.hpp"
#include "world/home/HomeLifeAndRomanceSystem.hpp"

#include <algorithm>
#include <cassert>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

namespace
{
    void levelUpTo(Player& player, int targetLevel)
    {
        while (player.getLevel() < targetLevel)
        {
            player.gainExperience(10000);
        }
    }
}

int main()
{
    const std::filesystem::path tempRoot = "/tmp/dinotofu_e2e_p0_test";
    std::error_code ec;
    std::filesystem::remove_all(tempRoot, ec);
    std::filesystem::create_directories(tempRoot, ec);
    setenv("DINOTOFU_ROOT", tempRoot.string().c_str(), 1);

    // =========================================================================
    // 1. P1.2: 12 localized quest chains covering ALL 10 real Dinotofu cities
    // =========================================================================
    {
        const auto& chains = LocalizedQuestChainSystem::catalog();
        assert(chains.size() == 12);

        std::set<std::string> coveredCities;
        for (const auto& def : chains)
        {
            assert(City::findById(def.cityId) != nullptr);
            assert(def.steps.size() >= 2);
            coveredCities.insert(def.cityId);
        }
        for (const City& city : City::getCatalog())
        {
            assert(coveredCities.count(city.getId()) == 1);
        }
    }

    // =========================================================================
    // 2. P0.2: End-to-end 3-stage progression run (1 -> 15 -> 30 -> 50)
    // =========================================================================
    Player hero("E2E_Voyageur", PlayerClass());
    hero.setRace(CharacterRace::CounterGoblin);
    hero.setCurrentCityId("valebrume");

    Random rng;
    const std::vector<int> pool = DndSystem::rollInitialStatPool(rng);
    assert(pool.size() == 6);
    DndSystem::saveInitialStatPool(hero, pool);
    std::vector<std::string> dndLogs;
    DndAttributes initAttrs = DndSystem::autoAssignInitialAttributes(pool, hero.getRace(), hero.getType());
    assert(DndSystem::finalizeInitialAttributes(hero, initAttrs, dndLogs));
    assert(DndSystem::canReallocateInitialAttributes(hero));

    // Stage 1 (lv 1 -> 15): complete "cargaison_fantome" in Valebrume, check no repeat exploit
    assert(LocalizedQuestChainSystem::availableChainCountInCity(hero, "valebrume") >= 1);
    const long long copperBeforeChain = hero.getInventory().getTotalCopper();
    auto step1 = LocalizedQuestChainSystem::advanceStep(hero, "cargaison_fantome", 1);
    assert(step1.succeeded && !step1.finishedChain);
    auto step2 = LocalizedQuestChainSystem::advanceStep(hero, "cargaison_fantome", 2);
    assert(step2.succeeded && !step2.finishedChain);
    auto step3 = LocalizedQuestChainSystem::advanceStep(hero, "cargaison_fantome", 1);
    assert(step3.succeeded && step3.finishedChain && step3.copperReward > 0 && step3.xpReward > 0);
    assert(hero.getInventory().getTotalCopper() > copperBeforeChain);
    assert(LocalizedQuestChainSystem::progressFor(hero, "cargaison_fantome").finished);
    assert(LocalizedQuestChainSystem::progressFor(hero, "cargaison_fantome").chosenEnding == "A");

    // Replaying the same finished chain MUST be blocked (zero infinite repeat!)
    auto replayAttempt = LocalizedQuestChainSystem::advanceStep(hero, "cargaison_fantome", 1);
    assert(!replayAttempt.succeeded);

    // Social gates before level 15 / 25 must be locked AND must NOT spoil "mariage"
    std::string lockReason;
    assert(!AdventurerRecruitPoolSystem::trySetTeamRecruitmentMode(hero, TeamRecruitmentMode::OpenBoth, lockReason));
    assert(!AdventurerRecruitPoolSystem::trySetRomanceSearchMode(hero, RomanceSearchMode::Open, lockReason));
    assert(lockReason.find("mariage") == std::string::npos);
    assert(lockReason.find("flirt") == std::string::npos);

    levelUpTo(hero, 15);
    assert(!DndSystem::canReallocateInitialAttributes(hero));
    assert(AdventurerRecruitPoolSystem::trySetTeamRecruitmentMode(hero, TeamRecruitmentMode::OpenBoth, lockReason));
    assert(!AdventurerRecruitPoolSystem::trySetRomanceSearchMode(hero, RomanceSearchMode::Open, lockReason));

    // Stage 2 (lv 15 -> 30): travel, practice mastery, complete a second chain, unlock romance at 25
    hero.setCurrentCityId("rocheveille");
    ActionMasterySystem::recordPractice(hero, ActionMasteryKind::DetailObservation, 12);
    auto r1 = LocalizedQuestChainSystem::advanceStep(hero, "atelier_faillite", 1);
    auto r2 = LocalizedQuestChainSystem::advanceStep(hero, "atelier_faillite", 1);
    auto r3 = LocalizedQuestChainSystem::advanceStep(hero, "atelier_faillite", 2);
    assert(r1.succeeded && r2.succeeded && r3.succeeded && r3.finishedChain);
    assert(LocalizedQuestChainSystem::completedChainCount(hero) == 2);

    levelUpTo(hero, 30);
    assert(AdventurerRecruitPoolSystem::trySetRomanceSearchMode(hero, RomanceSearchMode::Open, lockReason));

    // Stage 3 (lv 30 -> 50): level 50 bonus class, high CHA anti-exploit verification
    levelUpTo(hero, 50);
    DndSystem::ensureInitialRollAndRetroactivePoints(hero, rng, dndLogs);
    assert(hero.getLevel() >= 50);

    // =========================================================================
    // 3. P0.5: Economic anti-exploit audit (material buy/sell arbitrage & travel tax floor)
    // =========================================================================
    {
        Player merchant = hero;
        DndAttributes maxChaAttrs = merchant.getAttributes();
        maxChaAttrs.setValues(14, 14, 14, 14, 14, 50);
        merchant.setLoadedAttributes(maxChaAttrs, 0);
        merchant.setRace(CharacterRace::CounterGoblin);

        // Verify material sell price NEVER beats material shop buy price (no infinite copper loop)
        const std::vector<std::pair<std::string, int>> shopBuyReference = {
            {"rusted_metal_fragment", 10},
            {"worn_leather_piece", 14},
            {"sun_dried_clay", 42},
            {"arcane_dust", 38},
            {"fire_lantern", 42}
        };
        for (const auto& entry : shopBuyReference)
        {
            Player probe = merchant;
            Material mat = MaterialCatalog::createById(entry.first, 1);
            probe.getInventory().addMaterial(mat);
            const int sellNormal = ShopTransactionSystem::getSellPriceForEntry(probe, ShopType::Material, 0);
            const int sellMonster = ShopTransactionSystem::getSellPriceForEntry(probe, ShopType::MonsterMaterial, 0);
            const int sellAlch = ShopTransactionSystem::getSellPriceForEntry(probe, ShopType::Alchemist, 0);
            const int bestSell = std::max({sellNormal, sellMonster, sellAlch});
            // Even with max CHA discount (-8%) on buy price, buy price stays strictly above best sell price!
            const int discountedBuy = std::max(1, entry.second * 92 / 100);
            assert(bestSell < discountedBuy);
        }

        // Verify city travel tax never drops to 0 unintentionally
        for (const City& dest : City::getCatalog())
        {
            if (dest.getId() == merchant.getCurrentCityId()) continue;
            const int tax = CityTravelRules::getTravelTaxCopper(merchant, dest, 10);
            assert(tax >= 1);
        }
    }

    // =========================================================================
    // 4. P0.3: Long-session Save/Load round-trip diff check (zero data loss)
    // =========================================================================
    {
        const std::string account = "e2e_audit_account";
        assert(SaveManager::saveAccountSnapshot(account));
        assert(SaveManager::savePlayerSnapshot(hero, account, DifficultyMode::Normal, DeathRuleMode::Definitive));

        const std::vector<CharacterSaveSummary> chars = SaveManager::listPlayableCharacters(account);
        assert(!chars.empty());
        const CharacterSaveSummary* found = nullptr;
        for (const auto& s : chars)
        {
            if (s.characterName == hero.getName()) found = &s;
        }
        assert(found != nullptr);

        Player reloaded;
        DifficultyMode loadedDiff = DifficultyMode::Easy;
        DeathRuleMode loadedDeath = DeathRuleMode::NonDefinitive;
        assert(SaveManager::loadPlayerSnapshot(*found, reloaded, loadedDiff, loadedDeath));

        assert(loadedDiff == DifficultyMode::Normal);
        assert(loadedDeath == DeathRuleMode::Definitive);
        assert(reloaded.getName() == hero.getName());
        assert(reloaded.getLevel() == hero.getLevel());
        assert(reloaded.getCurrentCityId() == hero.getCurrentCityId());
        assert(reloaded.getInventory().getTotalCopper() == hero.getInventory().getTotalCopper());
        assert(reloaded.getAttributes().getStrength() == hero.getAttributes().getStrength());
        assert(reloaded.getAttributes().getDexterity() == hero.getAttributes().getDexterity());
        assert(reloaded.getAttributes().getCharisma() == hero.getAttributes().getCharisma());
        assert(LocalizedQuestChainSystem::completedChainCount(reloaded) == 2);
        assert(LocalizedQuestChainSystem::progressFor(reloaded, "cargaison_fantome").finished);
        assert(LocalizedQuestChainSystem::progressFor(reloaded, "atelier_faillite").chosenEnding == "B");
        assert(AdventurerRecruitPoolSystem::teamRecruitmentMode(reloaded) == TeamRecruitmentMode::OpenBoth);
        assert(AdventurerRecruitPoolSystem::romanceSearchMode(reloaded) == RomanceSearchMode::Open);
        assert(ActionMasterySystem::rankFor(reloaded, ActionMasteryKind::DetailObservation)
            == ActionMasterySystem::rankFor(hero, ActionMasteryKind::DetailObservation));

        // Ensure finished chain stays non-repeatable after reload!
        assert(!LocalizedQuestChainSystem::advanceStep(reloaded, "cargaison_fantome", 1).succeeded);

        SaveManager::deleteAccountAndLinkedCharacters(account);
    }

    // =========================================================================
    // 5. P2.1: Anonymized diagnostic report scrubs player & account names
    // =========================================================================
    {
        RuntimeLog::recordAction("e2e_test", "Action de E2E_Voyageur sur compte e2e_secret_acct");
        std::string reportPath;
        assert(RuntimeLog::exportAnonymizedDiagnosticReport(
            "3.72.00",
            "Test E2E",
            hero.getLevel(),
            hero.getCurrentCityId(),
            "E2E_Voyageur",
            "e2e_secret_acct",
            reportPath
        ));
        std::ifstream in(reportPath);
        assert(in.good());
        std::string full((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        assert(full.find("RAPPORT DE DIAGNOSTIC ANONYMISE") != std::string::npos);
        assert(full.find("E2E_Voyageur") == std::string::npos);
        assert(full.find("e2e_secret_acct") == std::string::npos);
    }

    // =========================================================================
    // 6. Forced gender, race->class restrictions, Rempart lourd->Colosse,
    //    AI potion cap, Artisan trade gameplay, and Procedural challenges/quests
    // =========================================================================
    {
        // Forced gender
        std::string forcedLabel, forcedReason;
        assert(RaceCatalog::forcedVisualPresentation(CharacterRace::AwakenedSlime, forcedLabel, forcedReason));
        assert(forcedLabel == "Non-binaire");
        assert(RaceCatalog::forcedVisualPresentation(CharacterRace::ForgeAutomaton, forcedLabel, forcedReason));
        assert(RaceCatalog::forcedVisualPresentation(CharacterRace::ScholarSkeleton, forcedLabel, forcedReason));
        assert(!RaceCatalog::forcedVisualPresentation(CharacterRace::Human, forcedLabel, forcedReason));

        // Starter class restrictions
        std::string restrictReason;
        assert(RaceCatalog::isStarterClassRestrictedForRace(CharacterRace::AwakenedSlime, "Rempart lourd", restrictReason));
        assert(!restrictReason.empty());
        assert(RaceCatalog::isStarterClassRestrictedForRace(CharacterRace::ScholarSkeleton, "Paladin", restrictReason));
        assert(RaceCatalog::isStarterClassRestrictedForRace(CharacterRace::Aasimar, "Nécromancien", restrictReason));
        assert(!RaceCatalog::isStarterClassRestrictedForRace(CharacterRace::Human, "Chevalier", restrictReason));

        // Colosse rebalanced to Rempart lourd at spawn, evolves into Colosse, backward-compatible alias works
        const PlayerClass slot3 = ClassCatalog::createBaseClass(3);
        assert(slot3.getName() == "Rempart lourd");
        assert(slot3.getMaxHp() < 320);
        const PlayerClass evolvedSlot3 = ClassCatalog::createEvolvedClassFromClass("Rempart lourd");
        assert(evolvedSlot3.getName() == "Colosse");
        const PlayerClass legacyColosse = ClassCatalog::createClassByName("Colosse");
        assert(legacyColosse.getName() == "Colosse");

        // AI opponent keeps its real potion inventory AND genuinely consumes every potion down to 0 (no infinite heal, no forgotten stock!)
        Player nurseAi = RandomCharacterGenerator::generateClassicOpponentWithClass(
            ClassCatalog::createClassByName("Infirmier de guilde"),
            rng
        );
        const int initialNursePotions = nurseAi.getInventory().countConsumables(ConsumableType::Healing);
        assert(initialNursePotions >= 4);
        nurseAi.takeDamage(nurseAi.getMaxHp() * 75 / 100);
        int healPicks = 0;
        int nonHealPicks = 0;
        for (int roll = 0; roll < 80; ++roll)
        {
            if (CombatAI::chooseAIAction(nurseAi, rng) == AIAction::HealingPotion)
            {
                ++healPicks;
            }
            else
            {
                ++nonHealPicks;
            }
        }
        // Uses its real stock logically, yet stays human (can still attack / forget a potion in the heat of battle)
        assert(healPicks > 0);
        assert(nonHealPicks > 0);

        // At critical HP (<= 20%), a stocked healer has overwhelming survival instinct to heal
        nurseAi.takeDamage(nurseAi.getHp() > 12 ? (nurseAi.getHp() - 10) : 0);
        int criticalHealPicks = 0;
        for (int roll = 0; roll < 80; ++roll)
        {
            if (CombatAI::chooseAIAction(nurseAi, rng) == AIAction::HealingPotion)
            {
                ++criticalHealPicks;
            }
        }
        assert(criticalHealPicks >= 60);

        // Title primary category collapses "Catégorie / Type" cleanly to "Catégorie"
        assert(TitleCatalog::primaryCategoryName("Combat / observation") == "Combat");
        assert(TitleCatalog::primaryCategoryName("Économie / commerce") == "Économie");
        assert(TitleCatalog::primaryCategoryName("Villes") == "Ville");
        assert(TitleCatalog::primaryCategoryName("") == "Autres");

        for (int used = 0; used < initialNursePotions; ++used)
        {
            const int idx = nurseAi.getInventory().findFirstConsumable(ConsumableType::Healing);
            assert(idx >= 0);
            assert(nurseAi.getInventory().removeConsumable(idx));
        }
        assert(nurseAi.getInventory().countConsumables(ConsumableType::Healing) == 0);
        for (int roll = 0; roll < 40; ++roll)
        {
            assert(CombatAI::chooseAIAction(nurseAi, rng) != AIAction::HealingPotion);
        }

        // Menu rapide must be a special pinned choice (90) rather than sequential 1..N
        const MenuScreen postScreen = PostCombatMenu::buildScreen(nurseAi, true);
        bool hasSpecialQuickMenu90 = false;
        for (const auto& opt : postScreen.getOptions())
        {
            if (opt.getNumber() == 90)
            {
                hasSpecialQuickMenu90 = true;
            }
        }
        assert(hasSpecialQuickMenu90);

        // Artisan trade gameplay
        Player smith("ArtisanTest", ClassCatalog::createClassByName("Forgeron"));
        assert(ArtisanTradeSystem::isArtisanPlayer(smith));
        const auto jobs = ArtisanTradeSystem::dailyCommissionsFor(smith, "valebrume");
        assert(jobs.size() >= 2);
        const auto r1 = ArtisanTradeSystem::fulfillCommission(smith, jobs[0], 2);
        assert(r1.completed && r1.copperEarned > 0);
        const auto r2 = ArtisanTradeSystem::fulfillCommission(smith, jobs[1], 1);
        assert(r2.completed);
        const auto r3 = ArtisanTradeSystem::fulfillCommission(smith, jobs[0], 2);
        assert(!r3.completed); // daily cap enforced
        assert(ArtisanTradeSystem::completedCommissionsCount(smith) == 2);

        // Procedural reflection challenges (anti-repeat window) & procedural contracts
        ProceduralChallengeAndQuestSystem::clearSessionHistoryForTests();
        std::set<std::string> seenSigs;
        for (int i = 0; i < 14; ++i)
        {
            const auto ch = ProceduralChallengeAndQuestSystem::generateReflectionChallenge(smith, "test", rng);
            assert(ch.options.size() == 3);
            assert(ch.correctChoice >= 1 && ch.correctChoice <= 3);
            assert(seenSigs.count(ch.signature) == 0);
            seenSigs.insert(ch.signature);
            ProceduralChallengeAndQuestSystem::recordAnsweredChallengeSignature(ch.signature);
        }
        const auto contracts = ProceduralChallengeAndQuestSystem::dailyContractsForCity(smith, "valebrume");
        assert(contracts.size() == 4);
        const auto cRes1 = ProceduralChallengeAndQuestSystem::resolveContract(smith, contracts[0], true);
        assert(cRes1.completed && cRes1.bonusEarned && cRes1.copperReward > 0);
        assert(!ProceduralChallengeAndQuestSystem::resolveContract(smith, contracts[0], true).completed); // no duplicate

        // Anti-force-quit combat resume system: preserves exact state on interrupt/crash, clears on normal finish
        const std::string resumeAccount = "anti_quit_test_acct";
        Player ironHero("MortelTest", ClassCatalog::createClassByName("Chevalier"));
        ironHero.takeDamage(ironHero.getMaxHp() / 2);
        const int damagedPlayerHp = ironHero.getHp();
        CombatResumeSystem::setActiveSession(
            resumeAccount,
            ironHero.getName(),
            DifficultyMode::Hard,
            DeathRuleMode::Definitive,
            true
        );

        // 1) Simulated force-quit / Ctrl+C during PvE wave keeps exact snapshot & synced player HP
        bool caughtInterrupt = false;
        try
        {
            CombatResumeSystem::CombatLockGuard guard;
            assert(Console::isActiveCombatLocked());
            EnemyCombatQueue wave;
            Monster wolf("Loup alpha", "Bête", Race::Bete, 6, 120, 8, 15, 22, 1, 0, false, true);
            wolf.takeDamage(55); // 65 HP left
            wave.addWaitingEnemy(wolf);
            wave.initializeFrontLine();
            assert(CombatResumeSystem::saveWaveCheckpoint(
                ironHero, wave, 4, ironHero.getMaxHp(), PendingCombatKind::PveWave, "Test vague"
            ));
            throw Console::ExitRequested();
        }
        catch (const Console::ExitRequested&)
        {
            caughtInterrupt = true;
        }
        assert(caughtInterrupt);
        assert(!Console::isActiveCombatLocked());
        assert(CombatResumeSystem::hasPendingCombat(resumeAccount, ironHero.getName()));

        PendingCombatSnapshot loadedWave;
        assert(CombatResumeSystem::loadPendingCombat(resumeAccount, ironHero.getName(), loadedWave));
        assert(loadedWave.kind == PendingCombatKind::PveWave);
        assert(loadedWave.turnCount == 4);
        assert(loadedWave.enemies.size() == 1);
        assert(loadedWave.enemies[0].hp == 65);
        EnemyCombatQueue rebuiltQueue = CombatResumeSystem::rebuildQueueFromSnapshot(loadedWave);
        assert(rebuiltQueue.getActiveEnemyCount() == 1);
        assert(rebuiltQueue.getActiveEnemy(0).getHp() == 65);

        // Verify player's damaged HP was also synced to disk so reload cannot heal them
        Player reloadedIronHero;
        DifficultyMode loadedDiff = DifficultyMode::Normal;
        DeathRuleMode loadedRule = DeathRuleMode::NonDefinitive;
        const auto resumeSummaries = SaveManager::listPlayableCharacters(resumeAccount);
        assert(!resumeSummaries.empty());
        assert(SaveManager::loadPlayerSnapshot(resumeSummaries.front(), reloadedIronHero, loadedDiff, loadedRule));
        assert(reloadedIronHero.getHp() == damagedPlayerHp);
        assert(loadedRule == DeathRuleMode::Definitive);

        // 2) Boss checkpoint round-trip
        Boss boss = BossCatalog::createBoss(1);
        boss.takeDamage(boss.getMaxHp() / 3);
        const int bossExpectedHp = boss.getHp();
        assert(CombatResumeSystem::saveBossCheckpoint(ironHero, boss, 7));
        PendingCombatSnapshot loadedBoss;
        assert(CombatResumeSystem::loadPendingCombat(resumeAccount, ironHero.getName(), loadedBoss));
        assert(loadedBoss.kind == PendingCombatKind::BossSolo);
        assert(loadedBoss.bossId == 1);
        assert(loadedBoss.bossHp == bossExpectedHp);
        Boss rebuiltBoss = CombatResumeSystem::rebuildBossFromSnapshot(loadedBoss);
        assert(rebuiltBoss.getHp() == bossExpectedHp);

        // 3) PvP AI checkpoint round-trip
        Player aiFoe("DuelisteIA", ClassCatalog::createClassByName("Infirmier de guilde"));
        aiFoe.takeDamage(40);
        const int aiExpectedHp = aiFoe.getHp();
        assert(CombatResumeSystem::saveAiDuelCheckpoint(ironHero, aiFoe, 3));
        PendingCombatSnapshot loadedAi;
        assert(CombatResumeSystem::loadPendingCombat(resumeAccount, ironHero.getName(), loadedAi));
        assert(loadedAi.kind == PendingCombatKind::PvpAi);
        assert(loadedAi.aiHp == aiExpectedHp);
        Player rebuiltAi = CombatResumeSystem::rebuildAiOpponentFromSnapshot(loadedAi);
        assert(rebuiltAi.getHp() == aiExpectedHp);

        // 3b) Coop wave & boss checkpoints preserve exact ally account/character & Dinotofu fallback
        const std::string coopAllyAccount = "TestCoopAllyAccount_Antigravity";
        SaveManager::deleteAccountAndLinkedCharacters(coopAllyAccount);
        Player coopAlly("AllieCoopTest", ClassCatalog::createClassByName("Infirmier de guilde"));
        coopAlly.takeDamage(25);
        const int allyExpectedHp = coopAlly.getHp();
        SaveManager::savePlayerSnapshot(coopAlly, coopAllyAccount, DifficultyMode::Normal, DeathRuleMode::NonDefinitive);

        ActivePartyAllyContext allyCtx;
        allyCtx.accountName = coopAllyAccount;
        allyCtx.characterName = coopAlly.getName();
        allyCtx.difficulty = DifficultyMode::Normal;
        allyCtx.deathRule = DeathRuleMode::NonDefinitive;
        CombatResumeSystem::setActivePartyAllies({allyCtx});

        std::vector<Player*> coopParty = {&ironHero, &coopAlly};
        assert(CombatResumeSystem::HIGH_LEVEL_CARRY_THRESHOLD == 5);
        assert(CombatResumeSystem::SOLO_RESUME_REINFORCEMENT_DELAY_TURNS == 3);
        assert(CombatResumeSystem::computeFleeOrJoinChancePercent(1, false) == 35);
        assert(CombatResumeSystem::computeFleeOrJoinChancePercent(2, false) == 55);
        assert(CombatResumeSystem::computeFleeOrJoinChancePercent(5, false) == 100);
        assert(CombatResumeSystem::computeFleeOrJoinChancePercent(1, true) == 25);
        assert(CombatResumeSystem::computeFleeOrJoinChancePercent(5, true) == 100);
        assert(CombatResumeSystem::saveCoopWaveCheckpoint(coopParty, rebuiltQueue, 5, ironHero.getMaxHp(), "Vague coop test"));
        PendingCombatSnapshot loadedCoopWave;
        assert(CombatResumeSystem::loadPendingCombat(resumeAccount, ironHero.getName(), loadedCoopWave));
        assert(loadedCoopWave.kind == PendingCombatKind::PveCoopWave);
        assert(loadedCoopWave.partyAllies.size() == 1);
        assert(loadedCoopWave.partyAllies[0].accountName == coopAllyAccount);
        assert(loadedCoopWave.partyAllies[0].characterName == coopAlly.getName());
        assert(loadedCoopWave.partyAllies[0].hp == allyExpectedHp);
        assert(loadedCoopWave.enemies.size() >= 1);

        Player fallbackAlly = CombatResumeSystem::rebuildFallbackAllyFromSnapshot(loadedCoopWave.partyAllies[0]);
        assert(fallbackAlly.getName() == coopAlly.getName());
        assert(fallbackAlly.getHp() == allyExpectedHp);

        assert(CombatResumeSystem::saveCoopBossCheckpoint(coopParty, boss, 9));
        PendingCombatSnapshot loadedCoopBoss;
        assert(CombatResumeSystem::loadPendingCombat(resumeAccount, ironHero.getName(), loadedCoopBoss));
        assert(loadedCoopBoss.kind == PendingCombatKind::BossCoop);
        assert(loadedCoopBoss.bossId == 1);
        assert(loadedCoopBoss.bossHp == bossExpectedHp);
        assert(loadedCoopBoss.partyAllies.size() == 1);
        assert(loadedCoopBoss.partyAllies[0].accountName == coopAllyAccount);
        assert(loadedCoopBoss.partyAllies[0].characterName == coopAlly.getName());

        CombatResumeSystem::clearActivePartyAllies();
        SaveManager::deleteAccountAndLinkedCharacters(coopAllyAccount);

        // 4) Normal combat exit clears pending combat automatically
        {
            CombatResumeSystem::CombatLockGuard normalGuard;
            assert(Console::isActiveCombatLocked());
        }
        assert(!Console::isActiveCombatLocked());
        assert(!CombatResumeSystem::hasPendingCombat(resumeAccount, ironHero.getName()));

        CombatResumeSystem::clearActiveSession();
        SaveManager::deleteAccountAndLinkedCharacters(resumeAccount);
    }

    // -------------------------------------------------------------------------
    // 7. TournamentSystem (Ed25519-signed TournamentDate.txt), separate account trophies & Guild exam bypass
    // -------------------------------------------------------------------------
    {
        const std::string testTourneyPubKeyHex =
            "a09aa5f47a6759802ff955f8dc2d2a14a5c99d23be97f864127ff9383455a4f0";
        const std::filesystem::path tourneyConfigPath = tempRoot / "TournamentDate.txt";
        {
            std::ofstream cfg(tourneyConfigPath);
            cfg << "# Test tournament schedule (Ed25519 signed with disposable test key)\n";
            // Validly signed entry (test key)
            cfg << "winter_2026 | Tournoi d'Hiver 2026 | 2026-12-20 | 2027-01-05 | SIG:er-08IymATPwQwrwpTrrbhrlplXdQpmZdaEOvvwh0SyMFchAGSBMSSjQY0-QvUdq3yJ6x6ji-Jn0_7jbxdoKDA\n";
            // Unsigned player-forged line -> MUST be rejected!
            cfg << "fake_unsigned | Faux Tournoi Joueur | 2026-01-01 | 2026-12-31\n";
            // Tampered date on signed line -> MUST be rejected!
            cfg << "winter_2026 | Tournoi d'Hiver 2026 | 2026-12-20 | 2027-01-09 | SIG:er-08IymATPwQwrwpTrrbhrlplXdQpmZdaEOvvwh0SyMFchAGSBMSSjQY0-QvUdq3yJ6x6ji-Jn0_7jbxdoKDA\n";
            cfg << "invalid_line | Bad | 2026-99-99 | 2026-12-01\n";
        }

        TournamentPeriod active;
        // Real production FireFlight key MUST reject disposable test-signed tournaments!
        assert(!TournamentSystem::findActiveTournamentForDate("2026-12-27", active, tourneyConfigPath.string()));
        // Unsigned forged tournament MUST be rejected even with test key!
        assert(!TournamentSystem::findActiveTournamentForDate("2026-06-15", active, tourneyConfigPath.string(), testTourneyPubKeyHex));
        // Tampered end date (2027-01-09) MUST be rejected!
        assert(!TournamentSystem::findActiveTournamentForDate("2027-01-08", active, tourneyConfigPath.string(), testTourneyPubKeyHex));

        // Legitimate test-signed period works strictly on its signed window
        assert(TournamentSystem::findActiveTournamentForDate("2026-12-20", active, tourneyConfigPath.string(), testTourneyPubKeyHex));
        assert(active.id == "winter_2026");
        assert(active.name == "Tournoi d'Hiver 2026");
        assert(TournamentSystem::findActiveTournamentForDate("2026-12-27", active, tourneyConfigPath.string(), testTourneyPubKeyHex));
        assert(TournamentSystem::findActiveTournamentForDate("2027-01-05", active, tourneyConfigPath.string(), testTourneyPubKeyHex));
        assert(!TournamentSystem::findActiveTournamentForDate("2026-12-19", active, tourneyConfigPath.string(), testTourneyPubKeyHex));
        assert(!TournamentSystem::findActiveTournamentForDate("2027-01-06", active, tourneyConfigPath.string(), testTourneyPubKeyHex));

        // Guild 1-2 week (<= 14 days) tournament announcement window + date math + end-date detection
        assert(TournamentSystem::daysBetweenIsoDates("2026-12-06", "2026-12-20") == 14);
        assert(TournamentSystem::daysBetweenIsoDates("2026-12-20", "2027-01-05") == 16);
        assert(!TournamentSystem::isTournamentEnded("2027-01-05", "2027-01-05"));
        assert(TournamentSystem::isTournamentEnded("2027-01-05", "2027-01-06"));
        TournamentPeriod upcoming;
        int daysUntil = -1;
        assert(!TournamentSystem::findUpcomingOrActiveTournamentForDate("2026-12-05", upcoming, daysUntil, 14, tourneyConfigPath.string(), testTourneyPubKeyHex));
        assert(TournamentSystem::findUpcomingOrActiveTournamentForDate("2026-12-06", upcoming, daysUntil, 14, tourneyConfigPath.string(), testTourneyPubKeyHex));
        assert(daysUntil == 14 && upcoming.id == "winter_2026");
        assert(TournamentSystem::findUpcomingOrActiveTournamentForDate("2026-12-13", upcoming, daysUntil, 14, tourneyConfigPath.string(), testTourneyPubKeyHex));
        assert(daysUntil == 7 && upcoming.id == "winter_2026");
        assert(TournamentSystem::findUpcomingOrActiveTournamentForDate("2026-12-27", upcoming, daysUntil, 14, tourneyConfigPath.string(), testTourneyPubKeyHex));
        assert(daysUntil == 0 && upcoming.id == "winter_2026");

        // Mana level-up scaling: strictly proportional (100% stays 100%, 50% stays ~50%, never free full heal!)
        Player manaHero("ManaCheck", ClassCatalog::createClassByName("Épéiste"));
        manaHero.restoreManaToFull();
        const int manaBeforeLvl = manaHero.getMaxMana();
        assert(manaHero.getMana() == manaBeforeLvl);
        manaHero.gainExperience(500);
        assert(manaHero.getLevel() >= 2);
        assert(manaHero.getMaxMana() > manaBeforeLvl);
        assert(manaHero.getMana() == manaHero.getMaxMana());

        Player halfManaHero("HalfManaCheck", ClassCatalog::createClassByName("Mage"));
        halfManaHero.restoreManaToFull();
        const int halfMaxBefore = halfManaHero.getMaxMana();
        halfManaHero.spendMana(halfMaxBefore / 2);
        const int halfBefore = halfManaHero.getMana();
        halfManaHero.gainExperience(1500);
        assert(halfManaHero.getMaxMana() > halfMaxBefore);
        assert(halfManaHero.getMana() < halfManaHero.getMaxMana());
        assert(halfManaHero.getMana() >= halfBefore);

        const std::string tourneyAccount = "TestTournamentAndBypass_Acct";
        SaveManager::deleteAccountAndLinkedCharacters(tourneyAccount);

        // Normal hero #1 (earns base account title + Adventurer)
        Player normalHero1("NormalHeroOne", ClassCatalog::createClassByName("Épéiste"));
        normalHero1.grantTitle("Bienvenue dans Dinotofu");
        normalHero1.grantTitle("Aventurier");
        assert(SaveManager::savePlayerSnapshot(normalHero1, tourneyAccount, DifficultyMode::Normal, DeathRuleMode::NonDefinitive));
        assert(SaveManager::recordAccountGuildExamPassed(tourneyAccount, normalHero1.getName()));
        assert(SaveManager::countAccountGuildExamPasses(tourneyAccount, "ThirdHero") == 1);

        // Normal hero #2 (earns Adventurer -> unlocks account bypass for a 3rd non-tournament character)
        Player normalHero2("NormalHeroTwo", ClassCatalog::createClassByName("Archer"));
        normalHero2.grantTitle("Aventurier");
        assert(SaveManager::savePlayerSnapshot(normalHero2, tourneyAccount, DifficultyMode::Normal, DeathRuleMode::NonDefinitive));
        assert(SaveManager::countAccountGuildExamPasses(tourneyAccount, "ThirdHero") == 2);
        assert(SaveManager::countAccountGuildExamPasses(tourneyAccount, normalHero1.getName()) == 1);

        // Tournament hero on the SAME older account -> trophies MUST stay strictly separate from base account titles!
        Player tourneyHero("TourneyHero", ClassCatalog::createClassByName("Épéiste"));
        tourneyHero.setTournamentMetadata(true, "winter_2026", "Tournoi d'Hiver 2026", "2026-12-20", "2027-01-05");
        tourneyHero.grantTitle("Voix du terminal");
        assert(SaveManager::savePlayerSnapshot(tourneyHero, tourneyAccount, DifficultyMode::Normal, DeathRuleMode::NonDefinitive));

        const std::vector<std::string> baseTitles = SaveManager::getAccountUnlockedTitles(tourneyAccount);
        assert(std::find(baseTitles.begin(), baseTitles.end(), "Bienvenue dans Dinotofu") != baseTitles.end());
        assert(std::find(baseTitles.begin(), baseTitles.end(), "Voix du terminal") == baseTitles.end());

        const std::vector<AccountTournamentTitleInfo> tourneyTitles = SaveManager::getAccountTournamentTitleDetails(tourneyAccount);
        assert(!tourneyTitles.empty());
        bool foundVoixInTourney = false;
        for (const AccountTournamentTitleInfo& tInfo : tourneyTitles)
        {
            assert(tInfo.characterName == "TourneyHero");
            assert(tInfo.tournamentId == "winter_2026");
            assert(tInfo.tournamentName == "Tournoi d'Hiver 2026");
            assert(tInfo.tournamentStartDate == "2026-12-20");
            assert(tInfo.tournamentEndDate == "2027-01-05");
            if (tInfo.name == "Voix du terminal")
            {
                foundVoixInTourney = true;
            }
        }
        assert(foundVoixInTourney);

        // Reload tournament hero metadata via SaveManager
        const std::vector<CharacterSaveSummary> chars = SaveManager::listPlayableCharacters(tourneyAccount);
        bool foundTourneySummary = false;
        for (const CharacterSaveSummary& s : chars)
        {
            if (s.characterName == "TourneyHero")
            {
                foundTourneySummary = true;
                assert(s.tournamentCharacter);
                assert(s.tournamentId == "winter_2026");
                assert(s.tournamentStartDate == "2026-12-20");
                assert(s.tournamentEndDate == "2027-01-05");
                Player reloadedTourney;
                DifficultyMode d = DifficultyMode::Normal;
                DeathRuleMode r = DeathRuleMode::NonDefinitive;
                assert(SaveManager::loadPlayerSnapshot(s, reloadedTourney, d, r));
                assert(reloadedTourney.isTournamentCharacter());
                assert(reloadedTourney.getTournamentName() == "Tournoi d'Hiver 2026");
                assert(reloadedTourney.getTournamentStartDate() == "2026-12-20");
                assert(reloadedTourney.getTournamentEndDate() == "2027-01-05");
            }
        }
        assert(foundTourneySummary);

        // Export signed tournament score sheet + verify ended-tournament title lock
        std::string exportedScorePath;
        assert(TournamentSystem::exportTournamentScoreSheet(
            tourneyHero,
            tourneyAccount,
            DifficultyMode::Normal,
            DeathRuleMode::NonDefinitive,
            exportedScorePath
        ));
        assert(!exportedScorePath.empty());
        assert(std::filesystem::exists(exportedScorePath));
        {
            std::ifstream scoreIn(exportedScorePath);
            std::string scoreContent((std::istreambuf_iterator<char>(scoreIn)), std::istreambuf_iterator<char>());
            assert(scoreContent.find("DTF-TRN-") != std::string::npos);
            assert(scoreContent.find("2026-12-20") != std::string::npos);
            assert(scoreContent.find("2027-01-05") != std::string::npos);
        }
        std::filesystem::remove(exportedScorePath, ec);

        // Ended tournament character must NOT push new titles into tournamentUnlockedTitles
        Player endedTourneyHero("EndedTourneyHero", ClassCatalog::createClassByName("Épéiste"));
        endedTourneyHero.setTournamentMetadata(true, "old_2020", "Ancien Tournoi 2020", "2020-01-01", "2020-01-15");
        endedTourneyHero.grantTitle("Ami du petit Dinotofu");
        assert(SaveManager::savePlayerSnapshot(endedTourneyHero, tourneyAccount, DifficultyMode::Normal, DeathRuleMode::NonDefinitive));
        const std::vector<AccountTournamentTitleInfo> afterEnded = SaveManager::getAccountTournamentTitleDetails(tourneyAccount);
        for (const AccountTournamentTitleInfo& item : afterEnded)
        {
            assert(item.tournamentId != "old_2020");
        }

        SaveManager::deleteAccountAndLinkedCharacters(tourneyAccount);
    }

    // =========================================================================
    // 9. Playtest P0/P1 regression checks: locale numeric grouping ("2 026" / "3 015"),
    //    altered summary flag, D&D early respec mana sync, Boss lvl-gap risk escalation
    // =========================================================================
    {
        Console::configureTerminalEncoding();

        // 1) Date formatting never inserts French thousands separator in the year ("2 026")
        const std::string todayDate = VersionInfo::currentDateText();
        const std::string todayDateTime = VersionInfo::currentDateTimeText();
        assert(todayDate.size() == 10); // DD/MM/YYYY
        assert(todayDate.find(' ') == std::string::npos);
        assert(todayDateTime.find("2 0") == std::string::npos);

        // 2) Legacy French-grouped JSON numbers ("3 015") still parse cleanly to 3015
        const std::string legacyJson = "{ \"totalCopperCurrency\": 3 015, \"level\": 1 024 }";
        assert(SaveJsonCodec::extractLongLongValue(legacyJson, "totalCopperCurrency", 0) == 3015);
        assert(SaveJsonCodec::extractIntValue(legacyJson, "level", 0) == 1024);

        // 3) Saving a character with >= 1000 copper writes clean JSON (no space) and preserves altered flag
        const std::string localeAcct = "e2e_locale_json_acct";
        Player richHero("RichHero", ClassCatalog::createClassByName("Artificier"));
        richHero.setOwnershipMetadata(localeAcct, localeAcct);
        richHero.getInventory().setTotalCopper(3015);
        richHero.markAsAlteredByCheats();
        assert(SaveManager::savePlayerSnapshot(richHero, localeAcct, DifficultyMode::Normal, DeathRuleMode::NonDefinitive));
        const std::vector<CharacterSaveSummary> summaries = SaveManager::listPlayableCharacters(localeAcct);
        bool foundRich = false;
        for (const CharacterSaveSummary& s : summaries)
        {
            if (s.characterName == "RichHero")
            {
                foundRich = true;
                assert(s.totalCopperCurrency == 3015);
                assert(s.altered);
                assert(s.currentOwnerAccountName == localeAcct);
                std::ifstream rawIn(s.path);
                std::string rawJson((std::istreambuf_iterator<char>(rawIn)), std::istreambuf_iterator<char>());
                assert(rawJson.find("\"totalCopperCurrency\": 3015") != std::string::npos);
                assert(rawJson.find("\"totalCopperCurrency\": 3 015") == std::string::npos);
            }
        }
        assert(foundRich);
        SaveManager::deleteAccountAndLinkedCharacters(localeAcct);

        // 4) D&D initial reallocation keeps full HP and full Mana synced (no 22/23 mismatch)
        Player respecHero("RespecHero", ClassCatalog::createClassByName("Mage"));
        std::vector<std::string> respecLines;
        DndAttributes initAttrs;
        initAttrs.setValues(10, 12, 12, 14, 12, 10);
        assert(DndSystem::finalizeInitialAttributes(respecHero, initAttrs, respecLines));
        respecHero.heal(respecHero.getMaxHp());
        respecHero.restoreMana(respecHero.getMaxMana());
        DndAttributes newAttrs;
        newAttrs.setValues(8, 10, 14, 16, 14, 10);
        respecLines.clear();
        assert(DndSystem::reallocateInitialAttributes(respecHero, newAttrs, respecLines));
        assert(respecHero.getHp() == respecHero.getMaxHp());
        assert(respecHero.getMana() == respecHero.getMaxMana());

        // 5) Boss power analysis escalates level-1 player vs recommended-level-15 boss to ProbableExtermination
        Player lvl1Hero("Lvl1Hero", ClassCatalog::createClassByName("Chevalier"));
        Boss fitoria = BossCatalog::createBoss(1);
        const BossPveSupport::BossPowerAnalysis fitoriaAnalysis =
            BossPveSupport::analyzeBossPower(lvl1Hero, fitoria, DifficultyMode::Hard);
        assert(fitoriaAnalysis.risk == BossPveSupport::BossPowerRisk::ProbableExtermination);
    }

    // =========================================================================
    // 10. Multilingual system regression checks (EN & ES packs, strict word
    //     boundaries: zero "Backner"/"Volverner"/"Equipoment"/"RENCONTRE HPE")
    // =========================================================================
    {
        const std::string savedLang = UiLocalizationSystem::currentLanguageCode();
        const bool savedUserChosen = UiLocalizationSystem::hasUserChosenLanguage();

        // 1) Built-in English + strict word-boundary checks (zero "RENCONTRE HPE" / "Backner")
        UiLocalizationSystem::setLanguage("en", false, false);
        assert(UiLocalizationSystem::translate("RENCONTRE PVE") == "PVE ENCOUNTER");
        assert(UiLocalizationSystem::translate("Retourner ailleurs").find("Backner") == std::string::npos);
        assert(UiLocalizationSystem::translate("Language: English (EN)") == "Language: English (EN)");

        // 2) External .lang pack (@prefix, @phrase, exact) with strict word boundaries
        const std::filesystem::path synthEsPack = tempRoot / "synthetic_es.lang";
        {
            std::ofstream out(synthEsPack);
            out << "Retour = Volver\n"
                << "Équipe = Equipo\n"
                << "Équipement = Equipamiento\n"
                << "RENCONTRE PVE = ENCUENTRO JcE\n"
                << "Retourner au Menu de voyage. = Volver al Menú de viaje.\n"
                << "Inspecter cette cible = Inspeccionar este objetivo\n"
                << "Ration de survie = Ración de supervivencia\n"
                << "@prefix: Catégorie :  = Categoría: \n"
                << "@prefix: Prix :  = Precio: \n"
                << "@prefix: Stock :  = Existencias: \n"
                << "@phrase: Matériau = Material\n"
                << "@phrase: électrum = electrum\n"
                << "@phrase: fer = hierro\n";
        }
        UiLocalizationSystem::setLanguage("es", false, false);
        assert(UiLocalizationSystem::loadExternalLanguagePackFromFile("es", synthEsPack.string()) >= 12);
        assert(UiLocalizationSystem::translate("RENCONTRE PVE") == "ENCUENTRO JcE");
        assert(UiLocalizationSystem::translate("Retourner au Menu de voyage.") == "Volver al Menú de viaje.");
        assert(UiLocalizationSystem::translate("Retourner ailleurs").find("Volverner") == std::string::npos);
        assert(UiLocalizationSystem::translate("Équipement") == "Equipamiento");
        assert(UiLocalizationSystem::translate("Équipement spécial").find("Equipoment") == std::string::npos);
        assert(UiLocalizationSystem::translate("Inspecter cette cible") == "Inspeccionar este objetivo");
        {
            const std::string shopLineEs = UiLocalizationSystem::translate(
                "Ration de survie | Catégorie : Matériau | Prix : 1 électrum, 3 fer | Stock : 3"
            );
            assert(shopLineEs == "Ración de supervivencia | Categoría: Material | Precio: 1 electrum, 3 hierro | Existencias: 3");
        }

        // 3) If run from repo root, also validate real assets/lang/{en,es}.lang packs
        if (std::filesystem::exists("assets/lang/en.lang"))
        {
            UiLocalizationSystem::setLanguage("en", false, false);
            assert(UiLocalizationSystem::loadExternalLanguagePackFromFile("en", "assets/lang/en.lang") > 150);
            assert(UiLocalizationSystem::translate("Retourner au Menu de voyage.") == "Return to the Travel Menu.");
            assert(UiLocalizationSystem::translate("Mort définitive") == "Permanent death");
            assert(UiLocalizationSystem::translate("Ration de survie | Catégorie : Matériau | Prix : 1 électrum, 3 fer | Stock : 3")
                == "Survival ration | Category: Material | Price: 1 electrum, 3 iron | Stock: 3");
        }
        if (std::filesystem::exists("assets/lang/es.lang"))
        {
            UiLocalizationSystem::setLanguage("es", false, false);
            assert(UiLocalizationSystem::loadExternalLanguagePackFromFile("es", "assets/lang/es.lang") > 150);
            assert(UiLocalizationSystem::translate("Retourner au Menu de voyage.") == "Volver al Menú de viaje.");
            assert(UiLocalizationSystem::translate("Équipement") == "Equipamiento");
        }

        UiLocalizationSystem::setLanguage(savedLang, savedUserChosen, false);
    }

    // -------------------------------------------------------------------------
    // 11. Ed25519 Signed Gift Codes, Account Opt-In, Auto Bonnet d'ane & Save Integrity Seal
    // -------------------------------------------------------------------------
    {
        // A) Disposable test-only Ed25519 keypair (NEVER valid in production!)
        const std::string testOnlyPubKeyHex =
            "79b5562e8fe654f94078b112e8a98ba7901f853ae695bed7e0e3910bad049664";
        const std::string testOnlyPubKey2Hex =
            "a09aa5f47a6759802ff955f8dc2d2a14a5c99d23be97f864127ff9383455a4f0";
        const std::string validAutoBonnetCode =
            "DINO-dj0xO2tpZD1rMjtpZD10ZXN0X2Jvbm5ldF91bml0O3Njb3BlPWF1dG87dGFyZ2V0PVRlc3RHaWZ0QWNjb3VudC9UZXN0R2lmdEhlcm87cmV3YXJkPWl0ZW06Ym9ubmV0X2RhbmU7dGl0bGU9Qm9ubmV0IHRlc3Q7bm90ZT1UZXN0IHVuaXRhaXJlIHVuaXF1ZW1lbnQ.B9oZPiMUR9wciTEcBzpyuJBaBZo4lrme4P28C1LjliEgBWpxHccG9K0xcVTnb00x1UHOIPrtXeXXNRQnxG47AQ";
        const std::string validAccountGiftCode =
            "DINO-dj0xO2lkPXRlc3RfYWNjb3VudF91bml0O3Njb3BlPWFjY291bnQ7dGFyZ2V0PSovKjtyZXdhcmQ9Y29wcGVyOjEwMDt0aXRsZT1Cb3Vyc2UgdGVzdDtub3RlPVRlc3Qgb3B0LWluIHVuaXF1ZW1lbnQ.BMagImlTiBInXikk8Qe2d6OsSK3m0S2ZjocPeiGWYU7Oma92Xcr1AVA7EB6ISvCPlHZDauSNhPEkDnWREMBeBQ";

        // Test codes MUST be rejected by FireFlight's real production public key!
        assert(!GiftCodeSystem::verifySignedCode(validAccountGiftCode).valid);
        assert(!GiftCodeSystem::verifySignedCode(validAutoBonnetCode).valid);

        const VerifiedGiftPayload bonnetParsed = GiftCodeSystem::verifySignedCode(validAutoBonnetCode, testOnlyPubKey2Hex);
        assert(bonnetParsed.valid);
        assert(bonnetParsed.id == "test_bonnet_unit");
        assert(bonnetParsed.scope == GiftScope::AutoTargeted);
        assert(bonnetParsed.targetAccount == "TestGiftAccount");
        assert(bonnetParsed.targetCharacter == "TestGiftHero");
        assert(bonnetParsed.rewardSpec == "item:bonnet_dane");

        // Tampering 1 character in signature or payload must fail verification
        std::string tamperedSig = validAccountGiftCode;
        tamperedSig.back() = (tamperedSig.back() == 'A') ? 'B' : 'A';
        assert(!GiftCodeSystem::verifySignedCode(tamperedSig, testOnlyPubKeyHex).valid);
        std::string tamperedPayload = validAccountGiftCode;
        tamperedPayload[10] = (tamperedPayload[10] == 'X') ? 'Y' : 'X';
        assert(!GiftCodeSystem::verifySignedCode(tamperedPayload, testOnlyPubKeyHex).valid);

        // B) Targeted auto-delivery of Bonnet d'ane: ONLY TestGiftAccount/TestGiftHero gets it, once, non-sellable
        const std::filesystem::path synthGiftsFile = tempRoot / "mj_gifts_test.txt";
        {
            std::ofstream out(synthGiftsFile);
            out << "# Test signed gift\n" << validAutoBonnetCode << "\n";
        }
        Player targetHero("TestGiftHero", ClassCatalog::createClassByName("Chevalier draconique"));
        Player otherHero("AutreHeros", ClassCatalog::createClassByName("Chevalier"));
        assert(GiftCodeSystem::applyTargetedAutoGifts(otherHero, "TestGiftAccount", false, synthGiftsFile.string(), testOnlyPubKey2Hex).empty());
        assert(GiftCodeSystem::applyTargetedAutoGifts(targetHero, "AutreCompte", false, synthGiftsFile.string(), testOnlyPubKey2Hex).empty());
        const auto delivered1 = GiftCodeSystem::applyTargetedAutoGifts(targetHero, "TestGiftAccount", false, synthGiftsFile.string(), testOnlyPubKey2Hex);
        assert(delivered1.size() == 1);
        assert(targetHero.getInventory().countMaterialById("mj_unique_bonnet_dane") == 1);
        // Must not duplicate on reload
        assert(GiftCodeSystem::applyTargetedAutoGifts(targetHero, "TestGiftAccount", false, synthGiftsFile.string(), testOnlyPubKey2Hex).empty());
        // Must be non-sellable in shops
        int bonnetIdx = -1;
        for (int i = 0; i < static_cast<int>(targetHero.getInventory().getMaterials().size()); ++i)
        {
            if (targetHero.getInventory().getMaterial(i).getId() == "mj_unique_bonnet_dane") bonnetIdx = i;
        }
        assert(bonnetIdx >= 0);
        assert(!ShopTransactionSystem::canShopBuyInventoryEntry(targetHero, ShopType::Material, bonnetIdx));

        // C) Account-wide opt-in gift: register without activating on Char A, activate voluntarily on Char B, block on Tournament
        const std::string giftAcct = "ed25519_gift_test_acct";
        assert(SaveManager::saveAccountSnapshot(giftAcct));
        Player charA("OptOutHero", ClassCatalog::createClassByName("Chevalier"));
        const long long charABefore = charA.getInventory().getTotalCopper();
        const GiftRedeemResult regOnly = GiftCodeSystem::redeemCode(charA, giftAcct, validAccountGiftCode, false, testOnlyPubKeyHex);
        assert(regOnly.succeeded && regOnly.registeredOnAccount);
        assert(charA.getInventory().getTotalCopper() == charABefore); // Opt-out respected!

        Player charB("OptInHero", ClassCatalog::createClassByName("Archer"));
        const long long charBBefore = charB.getInventory().getTotalCopper();
        const std::vector<std::string> storedTokens = SaveManager::getAccountGiftTokens(giftAcct);
        assert(!storedTokens.empty());
        const GiftRedeemResult actB = GiftCodeSystem::activateAccountGiftForPlayer(charB, giftAcct, storedTokens.front(), testOnlyPubKeyHex);
        assert(actB.succeeded);
        assert(charB.getInventory().getTotalCopper() == charBBefore + 100);
        // Anti-double-claim on same character
        assert(!GiftCodeSystem::activateAccountGiftForPlayer(charB, giftAcct, storedTokens.front(), testOnlyPubKeyHex).succeeded);

        // Tournament character must be blocked from redeeming gift codes
        Player tourHero("TournoiHero", ClassCatalog::createClassByName("Chevalier"));
        tourHero.setTournamentMetadata(true, "t_2026", "Tournoi Test", "2026-12-01", "2026-12-31");
        assert(!GiftCodeSystem::redeemCode(tourHero, giftAcct, validAccountGiftCode, true, testOnlyPubKeyHex).succeeded);
        assert(!GiftCodeSystem::activateAccountGiftForPlayer(tourHero, giftAcct, storedTokens.front(), testOnlyPubKeyHex).succeeded);

        // C2) Key rotation (k1 + k2 keyring), multi-target whitelist & online max_global cap guard
        const std::string combinedTestKeyring = testOnlyPubKeyHex + "," + testOnlyPubKey2Hex;
        const std::string validMultiTargetK2Code =
            "DINO-dj0xO2tpZD1rMjtpZD10ZXN0X211bHRpX3RhcmdldDtzY29wZT1jaGFyO3RhcmdldD1UZWFtQS8qLFRlYW1CL0JvYjtyZXdhcmQ9Y29wcGVyOjUwO3RpdGxlPU11bHRp.zoPFO4BXNm5ZQhzGrEkh4LmsiaEZ8zSEovbnBH4lBMdj85Wicl9os4uiyILz_8XG5ez7s5YIQsMRwcJkDZp9Ag";
        const std::string validGlobalCap1000Code =
            "DINO-dj0xO2tpZD1rMjtpZD10ZXN0X2NhcF8xMDAwO3Njb3BlPWNoYXI7dGFyZ2V0PSovKjttYXhfZ2xvYmFsPTEwMDA7cmV3YXJkPWNvcHBlcjo1MDt0aXRsZT1DYXAxMDAw.MZtZNDEWLXVX2T4t3xsyH8ZdV5eP7WZNxSiXN6KkwY8w7fVbOUCZqJPHEt_wPrLMDGU6EANSdQAQ_GjCc6mqCA";

        // Both old k1 and new k2 validate cleanly with combined keyring; real prod key rejects both!
        assert(!GiftCodeSystem::verifySignedCode(validMultiTargetK2Code).valid);
        assert(!GiftCodeSystem::verifySignedCode(validGlobalCap1000Code).valid);
        assert(GiftCodeSystem::verifySignedCode(validAccountGiftCode, combinedTestKeyring).valid);
        const VerifiedGiftPayload multiParsed = GiftCodeSystem::verifySignedCode(validMultiTargetK2Code, combinedTestKeyring);
        assert(multiParsed.valid && multiParsed.keyId == "k2" && multiParsed.targets.size() == 2);

        Player alice("Alice", ClassCatalog::createClassByName("Chevalier"));
        Player bob("Bob", ClassCatalog::createClassByName("Archer"));
        Player charlie("Charlie", ClassCatalog::createClassByName("Mage"));
        assert(GiftCodeSystem::redeemCode(alice, "TeamA", validMultiTargetK2Code, true, combinedTestKeyring).succeeded);
        assert(GiftCodeSystem::redeemCode(bob, "TeamB", validMultiTargetK2Code, true, combinedTestKeyring).succeeded);
        assert(!GiftCodeSystem::redeemCode(charlie, "TeamB", validMultiTargetK2Code, true, combinedTestKeyring).succeeded);
        assert(!GiftCodeSystem::redeemCode(charlie, "TeamC", validMultiTargetK2Code, true, combinedTestKeyring).succeeded);

        // Online global cap (max_global=1000) is parsed and blocked cleanly offline until server exists
        const VerifiedGiftPayload capParsed = GiftCodeSystem::verifySignedCode(validGlobalCap1000Code, combinedTestKeyring);
        assert(capParsed.valid && capParsed.maxGlobalUses == 1000);
        assert(!GiftCodeSystem::redeemCode(charlie, "TeamA", validGlobalCap1000Code, true, combinedTestKeyring).succeeded);

        // D) Save Integrity Seal: ZERO false positives (roundtrip, CRLF, legacy, version migration) + REAL tamper detection
        const std::string sealAcct = "integrity_seal_test_acct";
        Player cleanHero("SealHero", ClassCatalog::createClassByName("Paladin"));
        cleanHero.setOwnershipMetadata(sealAcct, sealAcct);
        cleanHero.getInventory().earnCopper(250);
        assert(SaveManager::savePlayerSnapshot(cleanHero, sealAcct, DifficultyMode::Normal, DeathRuleMode::NonDefinitive));

        const auto summaries = SaveManager::listPlayableCharacters(sealAcct);
        assert(!summaries.empty());
        const CharacterSaveSummary heroSummary = summaries.front();

        // 1) Normal round-trip -> ZERO false positive
        Player loaded1;
        DifficultyMode d1 = DifficultyMode::Normal;
        DeathRuleMode r1 = DeathRuleMode::NonDefinitive;
        assert(SaveManager::loadPlayerSnapshot(heroSummary, loaded1, d1, r1));
        assert(!loaded1.isAlteredByCheats());
        assert(loaded1.getCanonicalJournalRecordCount("save_integrity_tamper", "json_tamper") == 0);

        // 2) Windows CRLF line endings -> ZERO false positive
        {
            std::ifstream in(heroSummary.path, std::ios::binary);
            std::string raw((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            std::string crlf;
            for (char ch : raw)
            {
                if (ch == '\n') crlf += "\r\n";
                else crlf.push_back(ch);
            }
            std::ofstream out(heroSummary.path, std::ios::binary);
            out << crlf;
        }
        Player loadedCrlf;
        assert(SaveManager::loadPlayerSnapshot(heroSummary, loadedCrlf, d1, r1));
        assert(!loadedCrlf.isAlteredByCheats());

        // 3) Version migration (different gameVersion) -> ZERO false positive
        assert(SaveIntegritySystem::verifyLoadedSave(
            loaded1, sealAcct, DifficultyMode::Normal, DeathRuleMode::NonDefinitive,
            "3.60.00", "deadbeef", 1) == SaveIntegrityStatus::VersionMigrated);
        // 4) Legacy unsealed save -> ZERO false positive
        assert(SaveIntegritySystem::verifyLoadedSave(
            loaded1, sealAcct, DifficultyMode::Normal, DeathRuleMode::NonDefinitive,
            VersionInfo::currentVersion(), "", 0) == SaveIntegrityStatus::LegacyUnsealed);

        // 5) Real manual JSON tamper (editing currencyElectrumCoins / totalCopperCurrency) -> DETECTED!
        {
            std::ifstream in(heroSummary.path, std::ios::binary);
            std::string raw((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            const std::size_t pos = raw.find("\"currencyElectrumCoins\": 2");
            assert(pos != std::string::npos);
            raw.replace(pos, std::string("\"currencyElectrumCoins\": 2").size(), "\"currencyElectrumCoins\": 999");
            std::ofstream out(heroSummary.path, std::ios::binary);
            out << raw;
        }
        Player loadedTampered;
        assert(SaveManager::loadPlayerSnapshot(heroSummary, loadedTampered, d1, r1));
        assert(loadedTampered.isAlteredByCheats());
        assert(loadedTampered.getCanonicalJournalRecordCount("save_integrity_tamper", "json_tamper") >= 1);
    }

    std::filesystem::remove_all(tempRoot, ec);
    std::cout << "EndToEndProgressionAndSaveIntegrityTest: PASS\n";
    return 0;
}
