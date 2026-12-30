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
#include "combat/system/CombatClassSystem.hpp"
#include "combat/system/DamageSystem.hpp"
#include "combat/system/ElementalAffinitySystem.hpp"
#include "combat/wave/WaveGenerator.hpp"
#include "progression/death/LegacyAndScarSystem.hpp"
#include "progression/statistics/DeathRecord.hpp"
#include "core/Console.hpp"
#include "core/ExchangeTransferSystem.hpp"
#include "core/Random.hpp"
#include "core/UiLocalizationSystem.hpp"
#include "core/VersionInfo.hpp"
#include "diagnostic/RuntimeLog.hpp"
#include "economy/GuildFinanceSystem.hpp"
#include "economy/shop/DynamicGearAndBlueprintSystem.hpp"
#include "economy/shop/ShopCatalog.hpp"
#include "economy/shop/ShopPriceRules.hpp"
#include "economy/shop/ShopReservationSystem.hpp"
#include "economy/shop/ShopTransactionSystem.hpp"
#include "entity/Player.hpp"
#include "interface/menu/PostCombatMenu.hpp"
#include "item/ItemQualityAndTraitSystem.hpp"
#include "item/equipment/EquipmentWeightRules.hpp"
#include "item/inventory/CarryLoadSystem.hpp"
#include "item/material/MaterialCatalog.hpp"
#include "progression/ActionMasterySystem.hpp"
#include "progression/CrossTrainingSystem.hpp"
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
#include "world/AccountCharacterEchoSystem.hpp"
#include "world/LivingWorldPulseSystem.hpp"
#include "world/reapers/ReaperWorldSystem.hpp"
#include "world/ArtisanTradeSystem.hpp"
#include "world/City.hpp"
#include "world/CityTravelRules.hpp"
#include "world/ClandestineUnderworldSystem.hpp"
#include "world/LunarCycleSystem.hpp"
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
            "3.73.00",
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

    // -------------------------------------------------------------------------
    // 12. Round 4 Fixes: Morning Wakeup, Status Clear, Real Elites + Compatibility + Leader Aura, Level-1 Heirloom Dunce Cap
    // -------------------------------------------------------------------------
    {
        // A) Sleeping at Nuit (5/5) MUST wake up at Matin (1/5) on the next day AND clear combat debuffs
        Player sleeper("SleepHero", ClassCatalog::createClassByName("Chevalier"));
        sleeper.advanceWorldDayUnits(4); // Nuit (5/5)
        assert(sleeper.formatWorldDayPartLine().find("Nuit") != std::string::npos);
        ElementalAffinitySystem::applyFrost(sleeper, 3);
        ElementalAffinitySystem::applyShock(sleeper, 2);
        assert(sleeper.hasActiveCombatStatus());
        const int dayBeforeSleep = sleeper.getWorldDaysElapsed();
        sleeper.restUntilNextMorning();
        assert(sleeper.getWorldDaysElapsed() == dayBeforeSleep + 1);
        assert(sleeper.formatWorldDayPartLine().find("Matin") != std::string::npos);
        assert(!sleeper.hasActiveCombatStatus());

        // B) Elite race compatibility rules (goblin+beast OK, construct+spirit OK, beast+construct FORBIDDEN)
        assert(WaveGenerator::areEliteRacesCompatible(Race::Gobelin, Race::Bete));
        assert(WaveGenerator::areEliteRacesCompatible(Race::Construction, Race::Esprit));
        assert(!WaveGenerator::areEliteRacesCompatible(Race::Bete, Race::Construction));
        assert(!WaveGenerator::areEliteRacesCompatible(Race::Gobelin, Race::Ange));

        // C) Tier 5+ waves must NOT be 100% Elites anymore (max 1 elite in Normal, max 2 compatible elites in Hard)
        Player lvl12Hero("WaveBalanceHero", ClassCatalog::createClassByName("Chevalier"));
        lvl12Hero.gainExperience(10000);
        Random waveRng(4242);
        int totalEnemiesSampled = 0;
        int totalElitesSampled = 0;
        for (int w = 0; w < 20; ++w)
        {
            EnemyCombatQueue normalWave = WaveGenerator::createWaveForPlayer(lvl12Hero, waveRng, DifficultyMode::Normal);
            int elitesInThisWave = 0;
            for (int i = 0; i < normalWave.getActiveEnemyCount(); ++i)
            {
                ++totalEnemiesSampled;
                if (normalWave.getActiveEnemy(i).isElite()) ++elitesInThisWave;
            }
            for (int i = 0; i < normalWave.getWaitingEnemyCount(); ++i)
            {
                ++totalEnemiesSampled;
                if (normalWave.getWaitingEnemy(i).isElite()) ++elitesInThisWave;
            }
            assert(elitesInThisWave <= 2); // Normal = max 2 compatible elites per wave (Easy=1, Normal=2, Hard=3, Nightmare=4, Lethal=5)
            totalElitesSampled += elitesInThisWave;
        }
        assert(totalEnemiesSampled >= 100);
        assert(totalElitesSampled < totalEnemiesSampled / 3); // Nowhere near 100% elites!

        // D) Elite Leader Aura: +12% ATK / +10% DEF for same-race non-elite while Elite lives, drops when Elite dies
        EnemyCombatQueue auraWave;
        Monster eliteWolf("Loup Alpha", "Chef de meute", Race::Bete, 6, 200, 20, 30, 40, 0, 0, false, true);
        Monster packWolf("Loup gris", "Meute", Race::Bete, 5, 120, 12, 20, 28, 0, 0, false, false);
        Monster strayGoblin("Gobelin", "Pillard", Race::Gobelin, 5, 100, 10, 18, 24, 0, 0, false, false);
        auraWave.addWaitingEnemy(eliteWolf);
        auraWave.addWaitingEnemy(packWolf);
        auraWave.addWaitingEnemy(strayGoblin);
        auraWave.initializeFrontLine(true);

        assert(!auraWave.getActiveEnemy(0).hasEliteLeaderAura()); // Elite does not buff itself
        assert(auraWave.getActiveEnemy(1).hasEliteLeaderAura());  // Same-race wolf gets aura!
        assert(!auraWave.getActiveEnemy(2).hasEliteLeaderAura()); // Different-race goblin does NOT!

        const DamageReport boostedHit = DamageSystem::calculateReceivedDamage(auraWave.getActiveEnemy(1), 100, DamageNature::Physical);
        auraWave.getActiveEnemy(0).takeDamage(9999);
        auraWave.removeDeadAndReplace();
        assert(!auraWave.getActiveEnemy(0).hasEliteLeaderAura()); // Now packWolf is index 0 and lost aura!
        const DamageReport unboostedHit = DamageSystem::calculateReceivedDamage(auraWave.getActiveEnemy(0), 100, DamageNature::Physical);
        assert(boostedHit.receivedDamage < unboostedHit.receivedDamage); // +10% resistance really worked!

        // E) Level-1 Permadeath Tomb Legacy grants non-sellable Heirloom Bonnet d'ane d'heritage
        DeathRecordData lvl1Tomb;
        lvl1Tomb.accountName = "TestLegacyAcct";
        lvl1Tomb.characterName = "AncetreNiv1";
        lvl1Tomb.className = "Chevalier";
        lvl1Tomb.cityId = "valebrume";
        lvl1Tomb.cityName = "Valebrume";
        lvl1Tomb.killerName = "Rat geant";
        lvl1Tomb.epitaph = "Tombe au premier pas.";
        lvl1Tomb.level = 1;
        lvl1Tomb.permanentDeath = true;
        lvl1Tomb.legacyClaimed = false;

        Player heirHero("HeritierTest", ClassCatalog::createClassByName("Chevalier"));
        std::vector<std::string> legacyOut;
        assert(LegacyAndScarSystem::honorTombAndClaimLegacy(heirHero, DifficultyMode::Normal, DeathRuleMode::Definitive, lvl1Tomb, legacyOut));
        assert(heirHero.getInventory().countMaterialById("mj_heritage_bonnet_dane") == 1);

        // F) Anti-data-loss guard: double-exporting an account MUST NEVER wipe previously exported characters!
        const std::string expAcct = "double_export_guard_acct";
        Player expHero("SafeExportHero", ClassCatalog::createClassByName("Chevalier"));
        assert(SaveManager::savePlayerSnapshot(expHero, expAcct, DifficultyMode::Normal, DeathRuleMode::NonDefinitive));
        std::string exportedDir;
        assert(SaveManager::exportAccountPackage(expAcct, exportedDir));
        const std::filesystem::path exportedHeroFile =
            std::filesystem::path(exportedDir) / "characters" / "playable" / "double_export_guard_acct__safeexporthero.json";
        assert(std::filesystem::exists(exportedHeroFile));
        // Second export when local account has no characters left MUST refuse and preserve exportedHeroFile!
        assert(!SaveManager::exportAccountPackage(expAcct, exportedDir));
        assert(std::filesystem::exists(exportedHeroFile));
    }

    // -------------------------------------------------------------------------
    // 13. Sleep Rules (Nap until Night, Evening -> Morning, 2nd+ Late Night -> 20% Noon) & 10-day / 2-night 5-Moon Cycle
    // -------------------------------------------------------------------------
    {
        // A) Daytime nap advances to Nuit (5/5) on the SAME day without skipping to tomorrow
        Player napHero("NapHero", ClassCatalog::createClassByName("Chevalier"));
        const int startDay = napHero.getCurrentWorldDayNumber();
        assert(napHero.getWorldDayProgressUnits() == 0); // Matin (1/5)
        napHero.napUntilNight();
        assert(napHero.getCurrentWorldDayNumber() == startDay);
        assert(napHero.getWorldDayProgressUnits() == 4); // Nuit (5/5)

        // B) Evening sleep ALWAYS wakes at Matin (1/5) and resets late-night streak
        // First late-night sleep -> Matin (streak=1, never oversleeps on 1st night)
        const auto night1 = napHero.restForNight(5); // even with low roll 5 <= 20, 1st night never wakes at noon!
        assert(night1.wasLateNight && night1.consecutiveLateNights == 1 && !night1.wokeAtNoon);
        assert(napHero.getWorldDayProgressUnits() == 0); // Matin

        // Second consecutive late-night sleep -> roll <= 20 wakes at Midi (2/5)
        napHero.napUntilNight();
        const auto night2Noon = napHero.restForNight(15);
        assert(night2Noon.wasLateNight && night2Noon.consecutiveLateNights == 2 && night2Noon.wokeAtNoon);
        assert(napHero.getWorldDayProgressUnits() == 1); // Midi (2/5)

        // Evening sleep resets streak back to 0 and guarantees Matin (1/5)
        napHero.advanceWorldDayUnits(2); // Soir (4/5) -> unit 3
        assert(napHero.getWorldDayProgressUnits() == 3);
        const auto eveningRest = napHero.restForNight(1);
        assert(!eveningRest.wasLateNight && eveningRest.consecutiveLateNights == 0 && !eveningRest.wokeAtNoon);
        assert(napHero.getWorldDayProgressUnits() == 0); // Matin (1/5)

        // C) 10-day / 2-night lunar cycle (J10-11, J20-21, J30-31, J40-41, J50-51) & shuffle-bag 5/5 guarantee
        assert(!LunarCycleSystem::isLunarWindowDay(1));
        assert(!LunarCycleSystem::isLunarWindowDay(9));
        assert(LunarCycleSystem::isLunarWindowDay(10));
        assert(LunarCycleSystem::isLunarWindowDay(11));
        assert(!LunarCycleSystem::isLunarWindowDay(12));
        assert(LunarCycleSystem::isLunarWindowDay(20));
        assert(LunarCycleSystem::isLunarWindowDay(21));

        std::set<int> bag1Moons;
        for (int c = 0; c < 5; ++c)
        {
            bag1Moons.insert(static_cast<int>(LunarCycleSystem::moonTypeForCycleIndex(c, 123456u)));
        }
        assert(bag1Moons.size() == 5); // All 5 colors guaranteed once every 5 cycles (50 days)!

        // Active ONLY at Nuit (5/5) on lunar days; forecasted strictly 1 day before (NOT 2 days before!)
        const auto day8Forecast = LunarCycleSystem::evaluateForDayAndPart(8, 0, 123456u);
        assert(day8Forecast.activeMoon == LunarMoonType::None && day8Forecast.upcomingMoon == LunarMoonType::None);
        const auto day9Forecast = LunarCycleSystem::evaluateForDayAndPart(9, 0, 123456u);
        assert(day9Forecast.activeMoon == LunarMoonType::None && day9Forecast.upcomingMoon != LunarMoonType::None && day9Forecast.daysUntilUpcomingMoon == 1);
        const auto day10Morning = LunarCycleSystem::evaluateForDayAndPart(10, 0, 123456u);
        assert(day10Morning.activeMoon == LunarMoonType::None && day10Morning.upcomingMoon != LunarMoonType::None && day10Morning.daysUntilUpcomingMoon == 0);
        const auto day10Night = LunarCycleSystem::evaluateForDayAndPart(10, 4, 123456u);
        const auto day11Night = LunarCycleSystem::evaluateForDayAndPart(11, 4, 123456u);
        assert(day10Night.activeMoon != LunarMoonType::None && day10Night.activeMoon == day11Night.activeMoon);
        assert(day10Night.nightIndex == 1 && day11Night.nightIndex == 2);
        // Day after (J12): aftermath village results & Guild closing notice!
        const auto day12Morning = LunarCycleSystem::evaluateForDayAndPart(12, 0, 123456u);
        assert(day12Morning.activeMoon == LunarMoonType::None && day12Morning.justEndedMoon == day10Night.activeMoon);

        // D) Spectral out-of-biome variant & exploration encounter x2 (capped < 100%)
        Monster baseWolf("Loup de plaine", "Prédateur", Race::Bete, 5, 100, 10, 20, 28, 0, 0);
        Monster spiritWolf = LunarCycleSystem::makeSpectralMoonVariant(baseWolf, LunarMoonType::ArcaneBlue);
        assert(spiritWolf.getName() == "Esprit de Loup de plaine");
        assert(spiritWolf.getRace() == Race::Esprit);

        // Put a hero directly onto a Lunar Night and verify exploration x2 multiplier & banner
        Player lunarHero("LunarTestHero", ClassCatalog::createClassByName("Mage"));
        lunarHero.advanceWorldDays(9); // Jour 10!
        lunarHero.napUntilNight();     // Nuit (5/5)!
        assert(LunarCycleSystem::activeMoonFor(lunarHero) != LunarMoonType::None);
        assert(LunarCycleSystem::explorationEncounterChancePercent(lunarHero, 26) == 52);
        assert(LunarCycleSystem::explorationEncounterChancePercent(lunarHero, 60) == 85); // Never 100%!
        assert(lunarHero.formatWorldDateTimeLine().find("ACTIVE") != std::string::npos);
        assert(LunarCycleSystem::recordLunarNightParticipation(lunarHero));
        assert(lunarHero.hasTitle(LunarCycleSystem::trophyTitleForMoon(LunarCycleSystem::activeMoonFor(lunarHero))));
    }

    // -------------------------------------------------------------------------
    // 14. Trophies V2 (Rarity + Difficulty + Guild RP Rewards), Voleur Lvl 1 Stealth, Clandestine Network & Double Identity
    // -------------------------------------------------------------------------
    {
        // A) Trophies V2: Independent Rarity & Difficulty axes (Steam rarity + Difficulty) + rare Guild RP rewards
        assert(TitleCatalog::rarityFor("Premier pas, dernier souffle") == TitleCatalog::TitleRarity::Rare);
        assert(TitleCatalog::difficultyFor("Premier pas, dernier souffle") == TitleCatalog::TitleDifficulty::Easy);
        assert(TitleCatalog::rarityFor("Légende absolue du registre") == TitleCatalog::TitleRarity::Mythic);
        assert(TitleCatalog::difficultyFor("Légende absolue du registre") == TitleCatalog::TitleDifficulty::Extreme);
        assert(TitleCatalog::findGuildTrophyReward("Aventurier rang C") != nullptr);
        assert(TitleCatalog::findGuildTrophyReward("Une sorte de titre ?") == nullptr); // Rare & RP only!

        // B) Voleur playable at Level 1 with Level 1-2 multi-aspect stealth ("Voile de dissimulation")
        const PlayerClass thiefClass = ClassCatalog::createClassByName("Voleur");
        assert(thiefClass.getName() == "Voleur");
        const ClassPowerPack thiefPack = ClassPowerPackSystem::getPackForClass("Voleur");
        assert(thiefPack.archetype == ClassArchetype::OpportunistRogue);
        bool foundEarlyStealth = false;
        for (const auto& t : thiefPack.techniques)
        {
            if (t.id == "voile_dissimulation" && t.unlockLevel == 1) foundEarlyStealth = true;
        }
        assert(foundEarlyStealth);

        // C) Clandestine Underworld: Illegal goods tagging, Double Identity Mask & Guard Searches
        Player rogueHero("OmbreTest", thiefClass);
        rogueHero.getInventory().earnCopper(500);
        assert(ClandestineUnderworldSystem::isStealthArchetypeClass(rogueHero));
        rogueHero.getInventory().addMaterial(ClandestineUnderworldSystem::createIdentityMaskItem());
        rogueHero.getInventory().addMaterial(ClandestineUnderworldSystem::createContrabandItemById("illegal_venom_vial"));
        assert(ClandestineUnderworldSystem::countIllegalMaterials(rogueHero) == 2);

        std::vector<std::string> disguiseLines;
        assert(ClandestineUnderworldSystem::activateDoubleIdentity(rogueHero, "MomonTest", disguiseLines));
        assert(ClandestineUnderworldSystem::isDisguiseActive(rogueHero));
        assert(ClandestineUnderworldSystem::activePublicIdentityName(rogueHero) == "MomonTest");

        // Guard search compliance confiscates all [ILLEGAL] goods & fines the carrier
        Random guardRng(777);
        const GuardInspectionResult searchRes = ClandestineUnderworldSystem::resolveGuardInspection(rogueHero, 1, guardRng, true);
        assert(searchRes.triggered && !searchRes.evaded);
        assert(searchRes.confiscatedItemsCount == 2);
        assert(searchRes.finePaidCopper > 0);
        assert(ClandestineUnderworldSystem::countIllegalMaterials(rogueHero) == 0);
        assert(rogueHero.hasTitle("L'autre visage"));
        assert(rogueHero.hasTitle("Les mains dans le sac"));
    }

    // -------------------------------------------------------------------------
    // 15. Tournament Finalization: Integrity Seal v2 (Playtime/CreatedAt/Bosses), Anti-Transfer Guard, Enriched Score Sheet & 14 New Trophies
    // -------------------------------------------------------------------------
    {
        // A) Integrity Seal v2: zero false positives, v1 migration safe, detects playtime / createdAt / bossesKilled tamper
        assert(SaveIntegritySystem::CurrentSealVersion == 2);
        const std::string sealV2Acct = "integrity_v2_test_acct";
        Player v2Hero("SealV2Hero", ClassCatalog::createClassByName("Chevalier"));
        v2Hero.setOwnershipMetadata(sealV2Acct, sealV2Acct);
        v2Hero.setVersionMetadata("2026-12-29 10:00:00", VersionInfo::currentVersion(), VersionInfo::currentVersion());
        v2Hero.setLoadedRealPlayTimeSeconds(7265);
        v2Hero.recordBossKill();
        assert(SaveManager::savePlayerSnapshot(v2Hero, sealV2Acct, DifficultyMode::Normal, DeathRuleMode::NonDefinitive));

        const auto v2Summaries = SaveManager::listPlayableCharacters(sealV2Acct);
        assert(!v2Summaries.empty());
        const CharacterSaveSummary v2Summary = v2Summaries.front();

        // Clean load -> ZERO false positive
        Player v2Loaded;
        DifficultyMode d2 = DifficultyMode::Normal;
        DeathRuleMode r2 = DeathRuleMode::NonDefinitive;
        assert(SaveManager::loadPlayerSnapshot(v2Summary, v2Loaded, d2, r2));
        assert(!v2Loaded.isAlteredByCheats());
        assert(v2Loaded.getRealPlayTimeSeconds() >= 7265);

        // Old v1 seal -> seamless VersionMigrated (ZERO false positive!)
        assert(SaveIntegritySystem::verifyLoadedSave(
            v2Loaded, sealV2Acct, DifficultyMode::Normal, DeathRuleMode::NonDefinitive,
            VersionInfo::currentVersion(), "old_v1_seal_hex", 1, 7265) == SaveIntegrityStatus::VersionMigrated);

        // Tamper realPlayTimeSeconds -> DETECTED!
        std::string cleanJsonBackup;
        {
            std::ifstream in(v2Summary.path, std::ios::binary);
            cleanJsonBackup.assign((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        }
        {
            std::string tampered = cleanJsonBackup;
            const std::size_t p = tampered.find("\"realPlayTimeSeconds\": 7265");
            assert(p != std::string::npos);
            tampered.replace(p, std::string("\"realPlayTimeSeconds\": 7265").size(), "\"realPlayTimeSeconds\": 120");
            std::ofstream out(v2Summary.path, std::ios::binary);
            out << tampered;
        }
        Player v2TamperedTime;
        assert(SaveManager::loadPlayerSnapshot(v2Summary, v2TamperedTime, d2, r2));
        assert(v2TamperedTime.isAlteredByCheats());

        // Tamper createdAt -> DETECTED!
        {
            std::string tampered = cleanJsonBackup;
            const std::size_t p = tampered.find("\"createdAt\": \"2026-12-29 10:00:00\"");
            assert(p != std::string::npos);
            tampered.replace(p, std::string("\"createdAt\": \"2026-12-29 10:00:00\"").size(), "\"createdAt\": \"2026-12-30 10:00:00\"");
            std::ofstream out(v2Summary.path, std::ios::binary);
            out << tampered;
        }
        Player v2TamperedCreated;
        assert(SaveManager::loadPlayerSnapshot(v2Summary, v2TamperedCreated, d2, r2));
        assert(v2TamperedCreated.isAlteredByCheats());

        // Tamper bossesKilled -> DETECTED!
        {
            std::string tampered = cleanJsonBackup;
            const std::size_t p = tampered.find("\"bossesKilled\": 1");
            assert(p != std::string::npos);
            tampered.replace(p, std::string("\"bossesKilled\": 1").size(), "\"bossesKilled\": 36");
            std::ofstream out(v2Summary.path, std::ios::binary);
            out << tampered;
        }
        Player v2TamperedBosses;
        assert(SaveManager::loadPlayerSnapshot(v2Summary, v2TamperedBosses, d2, r2));
        assert(v2TamperedBosses.isAlteredByCheats());

        // B) Tournament Resource-Sharing Guard (ExchangeTransferSystem)
        Player normalA("NormalA", ClassCatalog::createClassByName("Chevalier"));
        Player normalB("NormalB", ClassCatalog::createClassByName("Archer"));
        Player tourA1("TourA1", ClassCatalog::createClassByName("Chevalier"));
        Player tourA2("TourA2", ClassCatalog::createClassByName("Mage"));
        Player tourB1("TourB1", ClassCatalog::createClassByName("Archer"));
        tourA1.setTournamentMetadata(true, "tournoi_s1", "Tournoi S1", "2026-12-01", "2027-02-28");
        tourA2.setTournamentMetadata(true, "tournoi_s1", "Tournoi S1", "2026-12-01", "2027-02-28");
        tourB1.setTournamentMetadata(true, "tournoi_s2", "Tournoi S2", "2027-03-01", "2027-05-31");

        normalA.getInventory().earnCopper(500);
        tourA1.getInventory().earnCopper(500);
        tourA1.getInventory().addMaterial(MaterialCatalog::createById("healing_herb", 4));

        assert(ExchangeTransferSystem::areTournamentTransferCompatible(normalA, normalB));
        assert(!ExchangeTransferSystem::areTournamentTransferCompatible(normalA, tourA1));
        assert(!ExchangeTransferSystem::areTournamentTransferCompatible(tourA1, normalB));
        assert(!ExchangeTransferSystem::areTournamentTransferCompatible(tourA1, tourB1));
        assert(ExchangeTransferSystem::areTournamentTransferCompatible(tourA1, tourA2));

        assert(!ExchangeTransferSystem::transferEconomyUnits(normalA, tourA1, 50));
        assert(!ExchangeTransferSystem::transferEconomyUnits(tourA1, normalB, 50));
        assert(!ExchangeTransferSystem::transferEconomyUnits(tourA1, tourB1, 50));
        assert(!ExchangeTransferSystem::transferMaterial(tourA1, normalB, 0, 1));
        assert(ExchangeTransferSystem::transferEconomyUnits(tourA1, tourA2, 50));
        assert(ExchangeTransferSystem::transferMaterial(tourA1, tourA2, 0, 2));
        assert(tourA2.getInventory().countMaterialById("healing_herb") == 2);

        // C) Enriched Tournament Score Sheet: IGT, Net Fortune minus Debt, Trophy %, 36-Boss count without secret boss name leak
        tourA1.setVersionMetadata("2026-12-29 09:30:00", VersionInfo::currentVersion(), VersionInfo::currentVersion());
        tourA1.setLoadedRealPlayTimeSeconds(5445); // 1h 30min 45s
        tourA1.grantTitle("Inscrit au registre des rivalités");
        tourA1.grantTitle("Veille préparée");
        tourA1.recordBossVictoryInRegistry(1);
        tourA1.recordBossVictoryInRegistry(27); // Secret ultimate boss ID #27
        tourA1.recordBossKill();
        tourA1.recordBossKill();
        // Give guild debt to verify Net Fortune deducts debts!
        tourA1.recordCanonicalEvent("finance_guilde", "decouvert_utilise_cuivre", "Découvert guilde", 120);
        const long long expectedNetCopper = tourA1.getInventory().getTotalCopper()
            - GuildFinanceSystem::assessDebtSituation(tourA1).totalDebtCopper;

        std::string sheetPath;
        assert(TournamentSystem::exportTournamentScoreSheet(
            tourA1, "tourney_sheet_acct", DifficultyMode::Normal, DeathRuleMode::NonDefinitive, sheetPath));
        assert(!sheetPath.empty() && std::filesystem::exists(sheetPath));
        std::ifstream sheetIn(sheetPath);
        const std::string sheetText((std::istreambuf_iterator<char>(sheetIn)), std::istreambuf_iterator<char>());
        assert(sheetText.find("Créé le            : 2026-12-29 09:30:00") != std::string::npos);
        assert(sheetText.find("Temps réel (IGT)   : 1h 30min 45s") != std::string::npos);
        assert(sheetText.find("FORTUNE NETTE (DETTES DÉDUITES)") != std::string::npos);
        assert(sheetText.find("(" + std::to_string(expectedNetCopper) + " cuivre)") != std::string::npos);
        assert(sheetText.find("Trophées légitimes :") != std::string::npos);
        assert(sheetText.find("Boss uniques       : 2 / 36") != std::string::npos);
        assert(sheetText.find("Boss secret ultime : VAINCU") != std::string::npos);
        assert(sheetText.find("DTF-TRN-") != std::string::npos);
        // Secret boss #27's actual name MUST NEVER leak into the tournament score sheet!
        const std::string secretBossName = BossCatalog::createBoss(27).getName();
        assert(!secretBossName.empty());
        assert(sheetText.find(secretBossName) == std::string::npos);

        // D) Direct verification of new gameplay trophy triggers (Sleep, Elite Aura Break, Heirloom, Bluff)
        Player sleepTrophyHero("SleepTrophy", ClassCatalog::createClassByName("Chevalier"));
        sleepTrophyHero.napUntilNight();
        assert(sleepTrophyHero.hasTitle("Veille préparée"));
        sleepTrophyHero.restForNight(10); // 1st late night
        sleepTrophyHero.napUntilNight();
        sleepTrophyHero.restForNight(10); // 2nd late night -> wakes at noon!
        assert(sleepTrophyHero.hasTitle("Réveil à midi, sans regret"));

        EnemyCombatQueue leaderBreakWave;
        leaderBreakWave.addWaitingEnemy(Monster("Loup Alpha", "Chef", Race::Bete, 6, 150, 15, 25, 35, 0, 0, false, true));
        leaderBreakWave.addWaitingEnemy(Monster("Loup de meute", "Meute", Race::Bete, 5, 100, 10, 18, 24, 0, 0, false, false));
        leaderBreakWave.initializeFrontLine(true);
        assert(!leaderBreakWave.didBreakEliteLeaderAura());
        leaderBreakWave.getActiveEnemy(0).takeDamage(9999);
        leaderBreakWave.removeDeadAndReplace();
        assert(leaderBreakWave.didBreakEliteLeaderAura());
    }

    // -------------------------------------------------------------------------
    // 16. QA Fixes: 16 Repaired Trophies, Permanent-Death Title Guard, Boss Curve 15->255 & Boss #27 Strict Gate
    // -------------------------------------------------------------------------
    {
        // A) Boss scaling curve across tiers (no flat curve anymore; Grinka > Fitoria, endgame scales cleanly to lvl 255)
        const Boss b1 = BossCatalog::createBoss(1);
        const Boss b5 = BossCatalog::createBoss(5);
        const Boss b14 = BossCatalog::createBoss(14);
        const Boss b26 = BossCatalog::createBoss(26);
        const Boss b36 = BossCatalog::createBoss(36);
        const Boss b27 = BossCatalog::createBoss(27);
        assert(b1.getMaxHp() == 980);
        assert(b5.getMaxHp() > b1.getMaxHp() && b5.getMaxDamage() > b1.getMaxDamage());
        assert(b14.getMaxHp() >= 5000 && b14.getMaxDamage() >= 130);
        assert(b26.getMaxHp() >= 13000 && b26.getMaxDamage() >= 300);
        assert(b36.getMaxHp() >= 28000 && b36.getMaxDamage() >= 550);
        assert(b27.getMaxHp() >= 35000 && b27.getMaxDamage() >= 650);

        // B) Secret Boss #27 stays strictly locked until all 35 other bosses are defeated
        Player bossGateHero("BossGateTest", ClassCatalog::createClassByName("Chevalier"));
        bossGateHero.unlockBossRegistryExceptFinal(BossCatalog::getMaximumBossId(), 27);
        assert(!bossGateHero.isBossUnlocked(27));
        assert(bossGateHero.isBossUnlocked(36));

        // C) Permanent death MUST NOT grant non-definitive titles ("Première chute officielle" / "Survivant administratif")
        Player permDeathHero("PermDeathTest", ClassCatalog::createClassByName("Chevalier"));
        permDeathHero.recordDeath(true);
        assert(!permDeathHero.hasTitle("Première chute officielle"));
        assert(!permDeathHero.hasTitle("Survivant administratif"));
        assert(permDeathHero.hasTitle("J'ai glissé chef"));

        // D) Account Ultimate excludes Tournament-scoped titles (stored in tournamentUnlockedTitles)
        const auto* tInscrit = TitleCatalog::findTitleDefinition("Inscrit au registre des rivalités");
        const auto* tBilan = TitleCatalog::findTitleDefinition("Bilan scellé");
        assert(tInscrit != nullptr && !TitleCatalog::isRequiredForAccountUltimateOfUltimates(*tInscrit));
        assert(tBilan != nullptr && !TitleCatalog::isRequiredForAccountUltimateOfUltimates(*tBilan));

        // E) Repaired canonical-event trophy triggers in TitleProgressSystem
        Player fixHero("TrophyFixTest", ClassCatalog::createClassByName("Chevalier"));
        fixHero.recordCanonicalEvent("metier_artisan", "commandes_honorees", "Commande locale", 1);
        assert(fixHero.hasTitle("Client exigeant"));
        fixHero.recordCanonicalEvent("serments_eglise", "oath_1", "Serment 1", 1);
        assert(fixHero.hasTitle("Parole gravée"));
        fixHero.recordCanonicalEvent("serments_eglise", "oath_2", "Serment 2", 1);
        fixHero.recordCanonicalEvent("serments_eglise", "oath_3", "Serment 3", 1);
        assert(fixHero.hasTitle("Porteur de trois vœux"));
        fixHero.recordCanonicalEvent("eglise", "rupture_serment", "Rupture", 1);
        assert(fixHero.hasTitle("Retour à la case prière"));
        fixHero.recordCanonicalEvent("cicatrices", "scar_1", "Cicatrice", 1);
        assert(fixHero.hasTitle("Marqué par le terrain"));
        fixHero.recordCanonicalEvent("eglise", "veille_contre_le_seuil", "Veille", 1);
        assert(fixHero.hasTitle("Pas aujourd'hui la faucheuse"));
        fixHero.recordCanonicalEvent("heritage", "tombe:test", "Hommage", 1);
        assert(fixHero.hasTitle("Passage de flambeau"));
        fixHero.recordCanonicalEvent("attributs_dnd", "points_depenses", "Points D&D", 1);
        assert(fixHero.hasTitle("Enfant du d20"));
        fixHero.recordCanonicalEvent("archives_morts_consultees", "acct", "Archives", 1);
        assert(fixHero.hasTitle("Mémoire des anciens"));
        fixHero.recordCanonicalEvent("rabais_charisme_boutique", "item_1", "Rabais", 1);
        assert(fixHero.hasTitle("Baratin de comptoir"));
        for (int i = 1; i <= 10; ++i)
        {
            fixHero.recordCanonicalEvent("lieux_visites", "city_" + std::to_string(i), "Ville", 1);
        }
        assert(fixHero.hasTitle("Citoyen des dix bannières"));
        fixHero.recordCanonicalEvent("tenaille_avantage", "mob", "Tenaille", 10);
        assert(fixHero.hasTitle("Deux contre un, c'est mathématique"));

        // F) Boss fragments & unique keepsakes weigh 0 in CarryLoadSystem (no GESTE ENCOMBRE penalty from boss loot)
        const Material bossFrag("boss_test_frag", "Fragment de boss", "Preuve", "Objet unique — Boss", 0, 25);
        assert(CarryLoadSystem::materialLoad(bossFrag) == 0);
        // Future unimplemented arcs are excluded from 1-run & account ultimates
        const auto* storyEnd = TitleCatalog::findTitleDefinition("Fin de chapitre");
        assert(storyEnd != nullptr && !storyEnd->requiredForUltimate && !TitleCatalog::isRequiredForAccountUltimateOfUltimates(*storyEnd));
        // Newly wired trophies check
        fixHero.recordCanonicalEvent("voyages", "v_all", "Voyages", 25);
        assert(fixHero.hasTitle("Semelles usées jusqu'à la corde"));
        fixHero.recordCanonicalEvent("garde_utilisee", "guard", "Garde", 25);
        assert(fixHero.hasTitle("Bloquer, c'est tout un art"));
        fixHero.recordPvpVictory();
        assert(fixHero.hasTitle("Ça compte pas, je m'échauffais"));

        // G) Final 6 TrophyHunter V2 fixes: traps, window-shopping, settings explorer, and real city IDs (karak_nain, fleche_lymerie)
        fixHero.recordCanonicalEvent("pieges_dejoues_explo", "foret", "Piège déjoué", 10);
        assert(fixHero.hasTitle("Démineur au pas de velours"));
        fixHero.recordCanonicalEvent("pieges_declenches_explo", "day_1", "Piège déclenché", 3);
        assert(fixHero.hasTitle("Aimant à pièges"));
        fixHero.recordCanonicalEvent("boutiques_visitees_sans_achat", "streak", "Sans achat", 5);
        assert(fixHero.hasTitle("Lèche-vitrine"));
        for (int m = 1; m <= 4; ++m)
        {
            fixHero.recordCanonicalEvent("menus_parametres_ouverts", "opt_" + std::to_string(m), "Menu", 1);
        }
        assert(fixHero.hasTitle("Explorateur de menus"));
        Player dwarfHero("NainTest", ClassCatalog::createClassByName("Chevalier"));
        dwarfHero.setRace(CharacterRace::Dwarf);
        dwarfHero.setCurrentCityId("karak_nain");
        dwarfHero.recordVictory();
        assert(dwarfHero.hasTitle("Né sous la roche"));
        Player elfHero("ElfeTest", ClassCatalog::createClassByName("Archer"));
        elfHero.setRace(CharacterRace::Elf);
        elfHero.setCurrentCityId("fleche_lymerie");
        elfHero.recordVictory();
        assert(elfHero.hasTitle("Murmure de la canopée"));
    }

    // -------------------------------------------------------------------------
    // 17. Dynamic 10-Tier Gear, Regional Specialties (Resistances/Weaknesses), Shop Cycles, 24 Blueprints & Delete Active Combat Purge
    // -------------------------------------------------------------------------
    {
        assert(DynamicGearAndBlueprintSystem::tierForPlayerLevel(15) == 1);
        assert(DynamicGearAndBlueprintSystem::tierForPlayerLevel(70) == 3);
        assert(DynamicGearAndBlueprintSystem::tierForPlayerLevel(150) == 7);
        assert(DynamicGearAndBlueprintSystem::tierForPlayerLevel(248) == 10);
        assert(DynamicGearAndBlueprintSystem::totalBlueprintCount() == 24);

        Player highLvlHero("CraftScaleHero", ClassCatalog::createClassByName("Chevalier"));
        highLvlHero.setLoadedProgress(150, 0, 3500);
        highLvlHero.setCurrentCityId("lys_de_givre");
        highLvlHero.getInventory().earnCopper(800000);

        // Dynamic shop offers adapt to level 150 (Tier 7 weapons/armors + Lys-de-Givre regional specialty + % healing potions + blueprints)
        ShopInventory wpnShop = ShopCatalog::createPreviewShop(ShopType::Weapon);
        DynamicGearAndBlueprintSystem::augmentShopForPlayer(highLvlHero, wpnShop);
        bool sawDynT7Wpn = false;
        bool sawRegionalWpn = false;
        bool sawDailyArrival = false;
        int dynWpnIdx = -1;
        int regWpnIdx = -1;
        auto& wpnItems = wpnShop.getMutableItems();
        for (int i = 0; i < static_cast<int>(wpnItems.size()); ++i)
        {
            const ShopItem& it = wpnItems[i];
            if (it.getId().rfind("dyn_wpn_t7_", 0) == 0)
            {
                sawDynT7Wpn = true;
                if (dynWpnIdx < 0) dynWpnIdx = i;
                assert(it.getName().find("[Palier ") == std::string::npos); // Clean RP display name without [Palier X] clutter
                assert(it.getName().find("encore ") == std::string::npos);  // Natural stock turnover, no artificial countdown
            }
            if (it.getId().rfind("dyn_reg_wpn_lys_de_givre_t7", 0) == 0)
            {
                sawRegionalWpn = true;
                regWpnIdx = i;
            }
            if (it.getName().find("arrivage du jour") != std::string::npos) sawDailyArrival = true;
        }
        assert(sawDynT7Wpn && sawRegionalWpn && sawDailyArrival && dynWpnIdx >= 0 && regWpnIdx >= 0);

        // Buying a dynamic weapon & regional Lys-de-Givre weapon adds exact Tier 7 stats & frost resistance/fire weakness traits
        const int wpnsBefore = highLvlHero.getInventory().getWeaponCount();
        assert(ShopTransactionSystem::buyItem(highLvlHero, wpnItems[dynWpnIdx], wpnItems[dynWpnIdx].getBuyPrice()));
        assert(highLvlHero.getInventory().getWeaponCount() == wpnsBefore + 1);
        assert(highLvlHero.getInventory().getWeapon(wpnsBefore).getMaxDamageBonus() >= 170);
        assert(ShopTransactionSystem::buyItem(highLvlHero, wpnItems[regWpnIdx], wpnItems[regWpnIdx].getBuyPrice()));
        const Weapon regWpn = highLvlHero.getInventory().getWeapon(wpnsBefore + 1);
        assert(regWpn.getEnchantmentSummaryText().find("Résistance Givre") != std::string::npos);
        assert(regWpn.getEnchantmentSummaryText().find("Faiblesse Feu") != std::string::npos);
        assert(highLvlHero.hasTitle("Savoir-faire local"));

        // Percentage healing potions (45%, 65%, 85%) appear in Consumable shop and register as Healing in inventory
        ShopInventory potShop = ShopCatalog::createPreviewShop(ShopType::Consumable);
        DynamicGearAndBlueprintSystem::augmentShopForPlayer(highLvlHero, potShop);
        auto& potItems = potShop.getMutableItems();
        int pot85Idx = -1;
        for (int i = 0; i < static_cast<int>(potItems.size()); ++i)
        {
            if (potItems[i].getId().rfind("dyn_pot_heal_85", 0) == 0) pot85Idx = i;
        }
        assert(pot85Idx >= 0);
        const int consBefore = highLvlHero.getInventory().getConsumableCount();
        assert(ShopTransactionSystem::buyItem(highLvlHero, potItems[pot85Idx], potItems[pot85Idx].getBuyPrice()));
        assert(highLvlHero.getInventory().getConsumableCount() == consBefore + 1);
        assert(highLvlHero.getInventory().getConsumable(consBefore).getType() == ConsumableType::Healing);
        assert(highLvlHero.getInventory().getConsumable(consBefore).isPercentageBasedHealing());

        // Buying a blueprint in Library learns it permanently via canonical journal
        ShopInventory libShop = ShopCatalog::createPreviewShop(ShopType::Library);
        DynamicGearAndBlueprintSystem::augmentShopForPlayer(highLvlHero, libShop);
        auto& libItems = libShop.getMutableItems();
        int bpIdx = -1;
        std::string boughtBpId;
        for (int i = 0; i < static_cast<int>(libItems.size()); ++i)
        {
            if (DynamicGearAndBlueprintSystem::isBlueprintShopItemId(libItems[i].getId()))
            {
                bpIdx = i;
                boughtBpId = DynamicGearAndBlueprintSystem::blueprintIdFromShopItemId(libItems[i].getId());
                break;
            }
        }
        assert(bpIdx >= 0 && !boughtBpId.empty());
        assert(!DynamicGearAndBlueprintSystem::isBlueprintKnown(highLvlHero, boughtBpId));
        assert(ShopTransactionSystem::buyItem(highLvlHero, libItems[bpIdx], libItems[bpIdx].getBuyPrice()));
        assert(DynamicGearAndBlueprintSystem::isBlueprintKnown(highLvlHero, boughtBpId));

        // Crafting from starter blueprints (potion 35% + Tier 1 weapon + Tier 1 armor)
        assert(DynamicGearAndBlueprintSystem::isBlueprintKnown(highLvlHero, "bp_pot_heal_35"));
        highLvlHero.getInventory().addMaterial(MaterialCatalog::createBitterHealingLeaf(2));
        highLvlHero.getInventory().addMaterial(MaterialCatalog::createSlimeResidue(1));
        std::vector<std::string> craftLines;
        assert(DynamicGearAndBlueprintSystem::craftBlueprint(highLvlHero, "bp_pot_heal_35", craftLines));
        assert(highLvlHero.hasTitle("Alchimie proportionnelle"));

        // Verify the other 7 new dynamic-shop & blueprint trophies wire cleanly
        ShopItem promoDailyConvoite("dyn_pot_heal_35", "Décoction [Jour J !] [PROMO -15%] [CONVOITÉ +15%]", "Test", ShopItemCategory::Consumable, 50, 15, 2);
        assert(ShopTransactionSystem::buyItem(highLvlHero, promoDailyConvoite, 50));
        assert(highLvlHero.hasTitle("Chasseur de bonnes affaires"));
        assert(highLvlHero.hasTitle("Premier devant l'étal"));
        assert(highLvlHero.hasTitle("Ça vaut son prix"));

        std::vector<std::string> bpNotes;
        for (const auto& bp : DynamicGearAndBlueprintSystem::allBlueprints())
        {
            if (!bp.starterKnown)
            {
                DynamicGearAndBlueprintSystem::learnBlueprint(highLvlHero, bp.id, "test", bpNotes);
            }
        }
        assert(highLvlHero.hasTitle("Carnet d'atelier"));
        assert(highLvlHero.hasTitle("Bibliothèque d'artisan"));
        highLvlHero.recordCanonicalEvent("plans_decouverts_terrain", "bp_test", "Découverte test", 1);
        assert(highLvlHero.hasTitle("Trouvé dans la poussière"));

        Player smithHero("ForgeronTest", ClassCatalog::createClassByName("Forgeron"));
        smithHero.getInventory().addMaterial(MaterialCatalog::createRustedMetalFragment(4));
        smithHero.getInventory().addMaterial(MaterialCatalog::createWolfFang(2));
        assert(DynamicGearAndBlueprintSystem::craftBlueprint(smithHero, "bp_wpn_t1_sword", craftLines));
        assert(smithHero.hasTitle("Sceau du maître-œuvre"));

        // Deleting a playable character purges its stale active_combats checkpoint
        const std::string delAcct = "delete_purge_combat_acct";
        Player delHero("GhostFightHero", ClassCatalog::createClassByName("Chevalier"));
        delHero.setOwnershipMetadata(delAcct, delAcct);
        assert(SaveManager::savePlayerSnapshot(delHero, delAcct, DifficultyMode::Normal, DeathRuleMode::NonDefinitive));
        CombatResumeSystem::setActiveSession(delAcct, delHero.getName(), DifficultyMode::Normal, DeathRuleMode::NonDefinitive, true);
        Boss testBoss = BossCatalog::createBoss(1);
        assert(CombatResumeSystem::saveBossCheckpoint(delHero, testBoss, 3));
        PendingCombatSnapshot pendingSnap;
        assert(CombatResumeSystem::loadPendingCombat(delAcct, delHero.getName(), pendingSnap));
        const auto delSummaries = SaveManager::listPlayableCharacters(delAcct);
        assert(!delSummaries.empty());
        assert(SaveManager::deletePlayableCharacter(delSummaries.front()));
        assert(!CombatResumeSystem::loadPendingCombat(delAcct, delHero.getName(), pendingSnap));
        CombatResumeSystem::clearActiveSession();
    }

    // -------------------------------------------------------------------------
    // 18. Zero-Bug Fixes (Crossbow, Race Prices, Evolved Class Reload), Living World 10-Tier Regional Contracts & REAPERS-13 Covert Ops
    // -------------------------------------------------------------------------
    {
        // Crossbow is NO LONGER universal across all classes, and Maitre d'armes regains weapon affinity
        Player mageHero("MageCheck", ClassCatalog::createClassByName("Mage"));
        Player archerHero("ArcherCheck", ClassCatalog::createClassByName("Archer"));
        Player weaponsMaster("MaitreCheck", ClassCatalog::createClassByName("Maître d'armes"));
        assert(!CombatClassSystem::hasWeaponAffinity(mageHero, WeaponType::Bow, "Arbalète d'occasion"));
        assert(CombatClassSystem::hasWeaponAffinity(archerHero, WeaponType::Bow, "Arbalète d'occasion"));
        assert(CombatClassSystem::hasWeaponAffinity(weaponsMaster, WeaponType::Sword, "Épée de sentinelle"));

        // Racial shop price rules match RaceCatalog across all 26 races (including semi-civilized monsters)
        assert(ShopPriceRules::applyBuyModifier(100, "Gobelin de comptoir", "Voleur") == 115);
        assert(ShopPriceRules::applyBuyModifier(100, "Squelette lettré", "Nécromancien") == 120);
        assert(ShopPriceRules::applyBuyModifier(100, "Démon", "Chevalier") == 125);

        // ClassCatalog reloads any evolved class cleanly instead of falling back to Chevalier
        const PlayerClass evolvedPyro = ClassCatalog::createEvolvedClassFromClass("Pyromancien");
        const PlayerClass reloadedPyro = ClassCatalog::createClassByName(evolvedPyro.getName());
        assert(reloadedPyro.getName() == evolvedPyro.getName());

        // LivingWorldPulseSystem & 10-tier regional city contracts (no silent night-skip on contract resolution)
        Player worldHero("WorldPulseHero", ClassCatalog::createClassByName("Chevalier"));
        worldHero.setLoadedProgress(130, 0, 1200);
        worldHero.setCurrentCityId("karak_nain");
        const LivingWorldBulletin bull = LivingWorldPulseSystem::bulletinFor(worldHero);
        assert(bull.worldTier == 6 && !bull.eraLabel.empty() && !bull.npcMovementLine.empty() && !bull.regionalEventLine.empty());
        const auto karakContracts = ProceduralChallengeAndQuestSystem::dailyContractsForCity(worldHero, "karak_nain");
        assert(karakContracts.size() == 4);
        assert(karakContracts[0].archetype.find("Régional") != std::string::npos);
        assert(karakContracts[0].archetype.find("Palier VI") != std::string::npos);
        const int dayBeforeContract = worldHero.getWorldDaysElapsed();
        worldHero.napUntilNight();
        const auto cRes = ProceduralChallengeAndQuestSystem::resolveContract(worldHero, karakContracts[0], true);
        assert(cRes.completed);
        assert(worldHero.getWorldDaysElapsed() == dayBeforeContract); // Did not silently skip Night!
        assert(worldHero.hasTitle("Aux couleurs de la région"));

        // REAPERS-13 optional covert progression unlocks ranks 1..4 and all 11 REAPERS-13 titles cleanly
        Player opHero("EchoAgent", ClassCatalog::createClassByName("Assassin"));
        opHero.setLoadedProgress(80, 0, 500);
        assert(!ReaperWorldSystem::hasCredibleKnowledge(opHero));
        assert(ReaperWorldSystem::currentRankLevel(opHero) == 0);
        opHero.recordCanonicalEvent("reapers13_knowledge", "field_trace:test", "Trace crédible", 1);
        assert(ReaperWorldSystem::hasCredibleKnowledge(opHero));
        // Boost attributes so disciplined covert operations succeed deterministically during test
        DndAttributes highOps;
        highOps.setValues(20, 30, 20, 30, 30, 20);
        opHero.setLoadedAttributes(highOps, 0);
        Random opRng;
        for (int opIdx = 1; opIdx <= 4; ++opIdx)
        {
            const auto r = ReaperWorldSystem::executeOperation(opHero, opIdx, 1, opRng);
            assert(r.executed && r.cleanExecution && r.newRankLevel == opIdx);
        }
        assert(ReaperWorldSystem::currentRankLevel(opHero) == 4);
        assert(opHero.hasTitle("Ils t'ont choisi"));
        assert(opHero.hasTitle("Observer avant d'agir"));
        assert(opHero.hasTitle("Echo dans l'ombre"));
        assert(opHero.hasTitle("La treizième ligne"));
        assert(opHero.hasTitle("La fuite est terminée"));
        assert(opHero.hasTitle("Operational-Reaper"));
        assert(opHero.hasTitle("Pas pour la gloire"));
        assert(opHero.hasTitle("Aucune erreur"));
        assert(opHero.hasTitle("Reaper-Warden"));
        assert(opHero.hasTitle("Black Flag"));
        assert(opHero.hasTitle("Cible prioritaire"));

        // Voluntary multi-condition class evolution ritual at Training Ground + 'Éveil de vocation' trophy
        Player evoHero("EvoHero", ClassCatalog::createClassByName("Chevalier"));
        evoHero.setLoadedProgress(25, 0, 100);
        const auto evoBlocked = CrossTrainingSystem::evaluateClassEvolution(evoHero);
        assert(!evoBlocked.alreadyEvolved && !evoBlocked.readyToEvolve && evoBlocked.conditionsMet < evoBlocked.totalConditions);
        std::vector<std::string> evoFailLines;
        assert(!CrossTrainingSystem::performClassEvolutionRitual(evoHero, evoFailLines));
        // Satisfy all 5 milestones: level >= 25, boss kill, STR >= 18, martial/shield practice >= 10, reagents
        evoHero.recordBossKill();
        DndAttributes evoAttrs;
        evoAttrs.setValues(19, 14, 16, 12, 12, 12);
        evoHero.setLoadedAttributes(evoAttrs, 0);
        evoHero.recordCanonicalEvent("entrainement_arme_terrain", "epreuve_test", "Entraînement martial", 12);
        evoHero.getInventory().addMaterial(MaterialCatalog::createRunicIronShard(2));
        evoHero.getInventory().addMaterial(MaterialCatalog::createArcaneDust(1));
        const auto evoReady = CrossTrainingSystem::evaluateClassEvolution(evoHero);
        assert(evoReady.readyToEvolve && evoReady.conditionsMet == 5);
        std::vector<std::string> evoOkLines;
        assert(CrossTrainingSystem::performClassEvolutionRitual(evoHero, evoOkLines));
        assert(evoHero.getType() == ClassCatalog::createEvolvedClassFromClass("Chevalier").getName());
        assert(evoHero.hasTitle("Éveil de vocation"));
        assert(CrossTrainingSystem::evaluateClassEvolution(evoHero).alreadyEvolved);

        // Equipment audit surgical fixes: weight rules (name-only light priority), regional elemental affinities (>=118 weakness, <=80 resist), survival armors buyable
        Armor coldIronCoat;
        assert(DynamicGearAndBlueprintSystem::tryCreateDynamicArmor("dyn_arm_t2_light", coldIronCoat));
        assert(EquipmentWeightRules::getArmorWeightClass(coldIronCoat) == EquipmentWeightClass::Light);

        Player elemHero("ElemTester", ClassCatalog::createClassByName("Voyageur"));
        Armor lysArmor;
        assert(DynamicGearAndBlueprintSystem::tryCreateDynamicArmor("dyn_reg_arm_lys_de_givre_t2", lysArmor));
        elemHero.getInventory().addArmor(lysArmor);
        assert(elemHero.equipArmor(elemHero.getInventory().getArmorCount() - 1));
        assert(ElementalAffinitySystem::getElementalModifierPercent(elemHero, "frost") <= 80);
        assert(ElementalAffinitySystem::getElementalModifierPercent(elemHero, "fire") >= 118);

        Weapon portSabre;
        assert(DynamicGearAndBlueprintSystem::tryCreateDynamicWeapon("dyn_reg_wpn_port_lanterne_t2", portSabre));
        elemHero.getInventory().addWeapon(portSabre);
        assert(elemHero.equipWeapon(elemHero.getInventory().getWeaponCount() - 1));
        assert(ElementalAffinitySystem::getElementalModifierPercent(elemHero, "shock") <= 80);
        assert(ElementalAffinitySystem::getElementalModifierPercent(elemHero, "fire") >= 118);

        ShopItem parkaItem("cold_survival_parka", "Parka", "Test", ShopItemCategory::Armor, 100, 30, 1);
        ShopItem heatItem("heat_survival_suit", "Tenue", "Test", ShopItemCategory::Armor, 100, 30, 1);
        ShopItem coatItem("insulated_explorer_coat", "Manteau", "Test", ShopItemCategory::Armor, 100, 30, 1);
        assert(ShopTransactionSystem::canBeBoughtNow(parkaItem));
        assert(ShopTransactionSystem::canBeBoughtNow(heatItem));
        assert(ShopTransactionSystem::canBeBoughtNow(coatItem));
    }

    // -------------------------------------------------------------------------
    // 19. RP Item Qualities (9 Tiers x Category), Native Bonus/Malus Traits, Living-World Shop/Resale & Material-Driven Craft
    // -------------------------------------------------------------------------
    {
        // Category-aware RP labels
        assert(ItemQualityAndTraitSystem::qualityLabel(ItemQualityCategory::Weapon, ItemQualityTier::Flawed) == "Mal forgé");
        assert(ItemQualityAndTraitSystem::qualityLabel(ItemQualityCategory::Consumable, ItemQualityTier::Flawed) == "Diluée");
        assert(ItemQualityAndTraitSystem::qualityLabel(ItemQualityCategory::Consumable, ItemQualityTier::Mythic) == "Absolue");
        assert(ItemQualityAndTraitSystem::qualityLabel(ItemQualityCategory::Material, ItemQualityTier::Mythic) == "Primordial");

        // Encoding / decoding variant suffix inside dynamic IDs produces real stats, native traits & scaled value (for resale too!)
        RolledItemVariant flawVar{ItemQualityTier::Flawed, 1, 0, 100, ""};
        RolledItemVariant legVar{ItemQualityTier::Legendary, 4, 8, 100, ""};
        const std::string flawId = ItemQualityAndTraitSystem::encodeVariantIntoId("dyn_wpn_t3_sword", flawVar);
        const std::string legId = ItemQualityAndTraitSystem::encodeVariantIntoId("dyn_wpn_t3_sword", legVar);
        Weapon flawWpn, legWpn;
        assert(DynamicGearAndBlueprintSystem::tryCreateDynamicWeapon(flawId, flawWpn));
        assert(DynamicGearAndBlueprintSystem::tryCreateDynamicWeapon(legId, legWpn));
        assert(legWpn.getMaxDamageBonus() > flawWpn.getMaxDamageBonus());
        assert(legWpn.getValue() > flawWpn.getValue() * 3);
        assert(legWpn.getEnchantmentSummaryText().find("Finition vive") != std::string::npos);
        assert(legWpn.getEnchantmentSummaryText().find("Résistance Feu +16%") != std::string::npos);

        // Native elemental trait applies in ElementalAffinitySystem
        Player natElemHero("NativeElemHero", ClassCatalog::createClassByName("Voyageur"));
        natElemHero.getInventory().addWeapon(legWpn);
        assert(natElemHero.equipWeapon(natElemHero.getInventory().getWeaponCount() - 1));
        assert(ElementalAffinitySystem::getElementalModifierPercent(natElemHero, "fire") <= 85);

        // Same item returning across 3-day resets can roll DIFFERENT quality / native traits
        Player cycleHero("CycleHero", ClassCatalog::createClassByName("Chevalier"));
        cycleHero.setLoadedProgress(60, 0, 100);
        cycleHero.setCurrentCityId("karak_nain");
        std::set<std::string> distinctVariants;
        for (int c = 0; c < 12; ++c)
        {
            const RolledItemVariant rv = ItemQualityAndTraitSystem::rollShopVariant(
                cycleHero, ShopType::Weapon, ItemQualityCategory::Weapon, "dyn_wpn_t3_sword", c, false
            );
            distinctVariants.insert(ItemQualityAndTraitSystem::encodeVariantIntoId("dyn_wpn_t3_sword", rv));
        }
        assert(distinctVariants.size() >= 4);

        // Potion >100% vitality caps at 100% + triggers native Regeneration overflow in combat!
        RolledItemVariant absPotVar{ItemQualityTier::Mythic, 24, 25, 100, ""};
        const std::string absPotId = ItemQualityAndTraitSystem::encodeVariantIntoId("dyn_pot_heal_85", absPotVar);
        Consumable absPot;
        assert(DynamicGearAndBlueprintSystem::tryCreateDynamicConsumable(absPotId, absPot));
        assert(absPot.getPower() == 100);
        assert(absPot.getDescription().find("Excédent vital") != std::string::npos);
        assert(absPot.getDescription().find("Distillation de garde") != std::string::npos);

        // Buying flawed & legendary dynamic items unlocks 'Système D', 'Pièce singulière' and 'Travail de légende'
        Player buyerHero("QualityBuyer", ClassCatalog::createClassByName("Chevalier"));
        buyerHero.getInventory().earnCopper(500000);
        ShopItem flawShopItem(flawId, "Épée test [Mal forgé]", "Test", ShopItemCategory::Weapon, 200, 60, 1);
        ShopItem legShopItem(legId, "Épée test [Légendaire]", "Test", ShopItemCategory::Weapon, 2000, 600, 1);
        assert(ShopTransactionSystem::buyItem(buyerHero, flawShopItem, 200));
        assert(buyerHero.hasTitle("Système D"));
        assert(ShopTransactionSystem::buyItem(buyerHero, legShopItem, 2000));
        assert(buyerHero.hasTitle("Pièce singulière"));
        assert(buyerHero.hasTitle("Travail de légende"));

        // Resale value reflects quality & traits (Legendary sells dramatically higher than Flawed)
        const int flawIdx = buyerHero.getInventory().getWeaponCount() - 2;
        const int legIdx = buyerHero.getInventory().getWeaponCount() - 1;
        assert(ShopTransactionSystem::getSellPriceForEntry(buyerHero, ShopType::Weapon, legIdx)
            > ShopTransactionSystem::getSellPriceForEntry(buyerHero, ShopType::Weapon, flawIdx) * 3);

        // Material quality extensions ('sain', 'parfait', 'primordial') drive high-quality blueprint craft
        Material primIron = MaterialCatalog::createRunicIronShard(4);
        primIron.setQuality("primordial");
        assert(primIron.getQualityLabel() == "Primordial");
        assert(primIron.getQualityPricePercent() == 400);
        assert(primIron.getQualityCraftWeight() == 6);

        // Trusted-shopper item reservation (+10% holding fee, 30% deposit, 7-day hold preserving exact quality/trait)
        Player resHero("ReserveTester", ClassCatalog::createClassByName("Chevalier"));
        resHero.setCurrentCityId("valebrume");
        resHero.getInventory().earnCopper(50000);
        std::string trustReason;
        assert(!ShopReservationSystem::canPlayerReserve(resHero, trustReason)); // Newcomer refused
        resHero.recordCanonicalEvent("achats_boutique", "a1", "Achat", 3);
        assert(ShopReservationSystem::canPlayerReserve(resHero, trustReason)); // Regular trusted!
        ShopItem resTarget(legId, "Épée réservée", "Test", ShopItemCategory::Weapon, 1000, 300, 1);
        std::vector<std::string> resLines;
        std::string resReason;
        assert(ShopReservationSystem::reserveItem(resHero, ShopType::Weapon, resTarget, 1000, resLines, resReason));
        assert(resHero.hasTitle("Mets-le moi de côté"));
        const auto activeRes = ShopReservationSystem::activeReservations(resHero, "valebrume", ShopType::Weapon);
        assert(activeRes.size() == 1 && activeRes[0].totalReservedPrice == 1100 && activeRes[0].depositPaid == 330 && activeRes[0].remainingBalance == 770);
        const int wpnsBeforeClaim = resHero.getInventory().getWeaponCount();
        std::vector<std::string> claimLines;
        std::string claimReason;
        assert(ShopReservationSystem::claimReservation(resHero, activeRes[0].reservationKey, claimLines, claimReason));
        assert(resHero.getInventory().getWeaponCount() == wpnsBeforeClaim + 1);
        assert(resHero.getInventory().getWeapon(wpnsBeforeClaim).getEnchantmentSummaryText().find("Finition vive") != std::string::npos);
        assert(ShopReservationSystem::activeReservations(resHero, "valebrume", ShopType::Weapon).empty());

        // Grace period (+4 days) + overdue resale + in-person 25% deposit refund (vendor next visit OR Guild relay after +7 days)
        ShopItem resLate1(flawId, "Épée retard boutique", "Test", ShopItemCategory::Weapon, 400, 120, 1);
        ShopItem resLate2(flawId, "Épée retard guilde", "Test", ShopItemCategory::Weapon, 400, 120, 1);
        assert(ShopReservationSystem::reserveItem(resHero, ShopType::Weapon, resLate1, 400, resLines, resReason));
        assert(ShopReservationSystem::reserveItem(resHero, ShopType::Armor, resLate2, 400, resLines, resReason));
        // Total = 440, deposit = 132, 25% refund = 33 PC
        // Still claimable during the +4 grace days (day 7 + 3 = day 10)
        resHero.advanceWorldDays(10);
        const auto graceList = ShopReservationSystem::activeReservations(resHero, "valebrume", ShopType::Weapon);
        assert(graceList.size() == 1 && graceList[0].inGracePeriod);
        // After +4 grace days (day 12): resold to another client, NO magical refund yet until visiting vendor!
        resHero.advanceWorldDays(2);
        assert(ShopReservationSystem::activeReservations(resHero, "valebrume", ShopType::Weapon).empty());
        const long long economyBeforeVendorRefund = resHero.getInventory().getEconomyUnits();
        std::vector<std::string> vendorRefLines;
        const int refundedByVendor = ShopReservationSystem::deliverPendingShopRefunds(resHero, "valebrume", ShopType::Weapon, vendorRefLines);
        assert(refundedByVendor == 33);
        assert(resHero.getInventory().getEconomyUnits() == economyBeforeVendorRefund + 33);
        assert(resHero.hasTitle("J'avais oublié mon ticket"));
        // Guild relay not ready yet on day 12 (needs forfeitAtDay + 7 = day 18)
        std::vector<std::string> earlyGuildLines;
        assert(ShopReservationSystem::deliverPendingGuildRefunds(resHero, earlyGuildLines) == 0);
        // 7 days after forfeiture (day 18): Guild counter hands over the 25% deposit refund!
        resHero.advanceWorldDays(6);
        std::vector<std::string> guildRefLines;
        const int refundedByGuild = ShopReservationSystem::deliverPendingGuildRefunds(resHero, guildRefLines);
        assert(refundedByGuild == 33);
        assert(ShopReservationSystem::deliverPendingGuildRefunds(resHero, guildRefLines) == 0); // Paid once only
    }

    // -------------------------------------------------------------------------
    // 20. Account Living Mirror Echoes (Read-Only Save Isolation, Mirror AI, Team Recruit, Social/Romance & 4 Trophies)
    // -------------------------------------------------------------------------
    {
        const std::string echoAcct = "echo_mirror_unit_acct";
        Player heroA("EchoHeroA", ClassCatalog::createClassByName("Chevalier"));
        heroA.setOwnershipMetadata(echoAcct, echoAcct);
        heroA.setLoadedProgress(26, 0, 500);
        heroA.setCurrentCityId("valebrume");

        Player heroB("EchoHeroB", ClassCatalog::createClassByName("Archer"));
        heroB.setOwnershipMetadata(echoAcct, echoAcct);
        heroB.setRace(CharacterRace::Elf);
        heroB.setLoadedProgress(25, 0, 400); // Within +-3 levels AND >= 15

        Player heroC("EchoHeroC", ClassCatalog::createClassByName("Pyromancien"));
        heroC.setOwnershipMetadata(echoAcct, echoAcct);
        heroC.setRace(CharacterRace::Tiefling);
        heroC.setLoadedProgress(16, 0, 200); // Eligible via legend threshold (>= 15)

        Player heroLow("EchoTooLow", ClassCatalog::createClassByName("Voleur"));
        heroLow.setOwnershipMetadata(echoAcct, echoAcct);
        heroLow.setLoadedProgress(5, 0, 50); // Neither +-3 nor >= 15 -> excluded

        assert(SaveManager::savePlayerSnapshot(heroA, echoAcct, DifficultyMode::Normal, DeathRuleMode::NonDefinitive));
        assert(SaveManager::savePlayerSnapshot(heroB, echoAcct, DifficultyMode::Normal, DeathRuleMode::NonDefinitive));
        assert(SaveManager::savePlayerSnapshot(heroC, echoAcct, DifficultyMode::Normal, DeathRuleMode::NonDefinitive));
        assert(SaveManager::savePlayerSnapshot(heroLow, echoAcct, DifficultyMode::Normal, DeathRuleMode::NonDefinitive));

        const auto echoes = AccountCharacterEchoSystem::eligibleEchoesFor(heroA);
        assert(echoes.size() == 2); // HeroB and HeroC only (HeroA self-excluded, HeroLow excluded)

        // Capture exact file bytes of HeroB before interactions to prove 100% read-only isolation!
        std::string heroBSavePath;
        for (const auto& s : SaveManager::listPlayableCharacters(echoAcct))
        {
            if (s.characterName == "EchoHeroB") heroBSavePath = s.path;
        }
        assert(!heroBSavePath.empty());
        std::ifstream fBefore(heroBSavePath, std::ios::binary);
        const std::string bytesBefore((std::istreambuf_iterator<char>(fBefore)), std::istreambuf_iterator<char>());

        // RP encounter -> 'Une impression de déjà vu'
        std::vector<std::string> encLines;
        assert(AccountCharacterEchoSystem::recordEchoEncounter(heroA, echoes[0], encLines));
        assert(heroA.hasTitle("Une impression de déjà vu"));

        // Mirror AI combatant construction & friendly duel tracking -> 'Miroir sur le sable'
        const Player mirrorAi = AccountCharacterEchoSystem::buildMirrorCombatant(heroA, echoes[0]);
        assert(mirrorAi.getName() == echoes[0].characterName);
        assert(mirrorAi.getLevel() == echoes[0].mirrorLevel);
        AccountCharacterEchoSystem::recordFriendlyDuelCompleted(heroA, echoes[0]);
        assert(heroA.hasTitle("Miroir sur le sable"));

        // Retain 2 account echoes into mirror team -> 'Équipe 100 % maison'
        std::vector<std::string> teamLines;
        std::string teamReason;
        assert(AccountCharacterEchoSystem::retainEchoAsTeamMember(heroA, echoes[0], teamLines, teamReason));
        assert(AccountCharacterEchoSystem::retainEchoAsTeamMember(heroA, echoes[1], teamLines, teamReason));
        assert(heroA.hasTitle("Équipe 100 % maison"));

        // Social circle & romance compatibility -> 'Un peu narcissique quand même'
        std::vector<std::string> socLines;
        std::string socReason;
        assert(AccountCharacterEchoSystem::addEchoToSocialCircle(heroA, echoes[0], socLines, socReason));
        AdventurerRecruitPoolSystem::setRomanceSearchMode(heroA, RomanceSearchMode::Open);
        std::vector<std::string> romLines;
        std::string romReason;
        assert(HomeLifeAndRomanceSystem::spendTimeWithNpc(heroA, echoes[0].echoId, romLines, romReason));
        heroA.advanceWorldDays(1);
        assert(HomeLifeAndRomanceSystem::spendTimeWithNpc(heroA, echoes[0].echoId, romLines, romReason));
        assert(heroA.hasTitle("Un peu narcissique quand même"));

        // Setting OFF cleanly hides all account echoes
        AccountCharacterEchoSystem::setEchoesEnabled(heroA, false);
        assert(AccountCharacterEchoSystem::eligibleEchoesFor(heroA).empty());

        // Verify HeroB's save file is 100% untouched byte-for-byte
        std::ifstream fAfter(heroBSavePath, std::ios::binary);
        const std::string bytesAfter((std::istreambuf_iterator<char>(fAfter)), std::istreambuf_iterator<char>());
        assert(bytesBefore == bytesAfter);

        // Causal milestones verification:
        // (a) Evolved real character at level 35 -> low-level player (L4) sees base class at L5, then evolved class at L36!
        // (b) Non-evolved real character (HeroC) -> when echo reaches L28, evolutionLockedByParadox == true!
        // (c) Betrayal conflict when real HeroB marries someone else ("Élodie")!
        // (d) Fallen real character (died at L75 in dead/) -> ALIVE when player is L10, Omen at L70, Departed farewell at L74!
        AccountCharacterEchoSystem::setEchoesEnabled(heroA, true);
        Player evoSource("EchoEvoB", ClassCatalog::createClassByName("Chevalier"));
        evoSource.setOwnershipMetadata(echoAcct, echoAcct);
        evoSource.setLoadedProgress(47, 0, 900);
        evoSource.applyPermanentClassEvolution("Paladin", 30, 5, 10, 4);
        evoSource.recordCanonicalEvent("evolution_classe", "Paladin", "Chevalier -> Paladin | level=35", 1);
        evoSource.getMutableHomeState().npcSpouseName = "Élodie";
        evoSource.recordCanonicalEvent("quete_bague_lien", "spouse_id", "npc_id=elodie | npc_name=Élodie | level=30", 1);
        assert(SaveManager::savePlayerSnapshot(evoSource, echoAcct, DifficultyMode::Normal, DeathRuleMode::NonDefinitive));

        // Low-level hero (L4) sees EchoEvoB as base Chevalier (not yet evolved at L5!)
        Player youngHero("EchoYoung", ClassCatalog::createClassByName("Voyageur"));
        youngHero.setOwnershipMetadata(echoAcct, echoAcct);
        youngHero.setLoadedProgress(4, 0, 20);
        bool sawYoungUnEvolved = false;
        for (const auto& e : AccountCharacterEchoSystem::eligibleEchoesFor(youngHero))
        {
            if (e.characterName == "EchoEvoB")
            {
                assert(e.mirrorLevel == 5);
                assert(e.className == "Chevalier" && !e.evolutionActiveNow);
                sawYoungUnEvolved = true;
            }
        }
        assert(sawYoungUnEvolved);

        // High-level heroA (L36) sees EchoEvoB evolved into Paladin + EchoHeroC locked by paradox + betrayal conflict!
        heroA.setLoadedProgress(36, 0, 800);
        AccountEchoProfile evoAt36;
        bool sawEvolved36 = false;
        bool sawParadoxLockC = false;
        for (const auto& e : AccountCharacterEchoSystem::eligibleEchoesFor(heroA))
        {
            if (e.characterName == "EchoEvoB")
            {
                assert(e.evolutionActiveNow && e.className == "Paladin");
                evoAt36 = e;
                sawEvolved36 = true;
            }
            if (e.characterName == "EchoHeroC")
            {
                assert(e.evolutionLockedByParadox && !e.evolutionActiveNow);
                sawParadoxLockC = true;
            }
        }
        assert(sawEvolved36 && sawParadoxLockC);
        heroA.recordCanonicalEvent("echo_compte_refus_eveil", "acct_echo_echoheroc", "EchoHeroC", 1);
        assert(heroA.hasTitle("C'est pas toi qui décides"));

        // Bond heroA with EchoEvoB then resolve multiverse betrayal scene -> 'Pris(e) la main dans le multivers'
        std::vector<std::string> bSoc;
        std::string bReason;
        assert(AccountCharacterEchoSystem::addEchoToSocialCircle(heroA, evoAt36, bSoc, bReason));
        heroA.recordCanonicalEvent("affinite_pnj_foyer", evoAt36.echoId, "Lien", 2);
        bool sawBetrayal = false;
        for (const auto& e : AccountCharacterEchoSystem::eligibleEchoesFor(heroA))
        {
            if (e.characterName == "EchoEvoB" && e.betrayalConflictActive)
            {
                std::vector<std::string> confLines;
                assert(AccountCharacterEchoSystem::resolveMultiverseBetrayalScene(heroA, e, 3, confLines));
                assert(heroA.hasTitle("Pris(e) la main dans le multivers"));
                sawBetrayal = true;
            }
        }
        assert(sawBetrayal);

        // Fallen hero (died at L75 in assets/saves/characters/dead/): alive at L10, omen at L70, departed farewell at L74!
        Player deadHero("EchoFallen75", ClassCatalog::createClassByName("Chevalier"));
        deadHero.setOwnershipMetadata(echoAcct, echoAcct);
        deadHero.setLoadedProgress(75, 0, 2000);
        assert(SaveManager::savePlayerSnapshot(deadHero, echoAcct, DifficultyMode::Normal, DeathRuleMode::Definitive));
        std::string fallenPlayablePath;
        for (const auto& s : SaveManager::listPlayableCharacters(echoAcct))
        {
            if (s.characterName == "EchoFallen75") fallenPlayablePath = s.path;
        }
        assert(!fallenPlayablePath.empty());
        const std::filesystem::path deadTarget = std::filesystem::path("assets/saves/characters/dead") / std::filesystem::path(fallenPlayablePath).filename();
        std::filesystem::create_directories(deadTarget.parent_path(), ec);
        std::filesystem::rename(fallenPlayablePath, deadTarget, ec);
        assert(!ec);

        // Case 1: youngHero only briefly met EchoFallen75 (no duel/team/social -> never knew its real stats) -> still Departed early with tavern rumor surprise!
        youngHero.setLoadedProgress(10, 0, 50);
        youngHero.recordCanonicalEvent("echos_compte_rencontres", "acct_echo_echofallen75", "name=EchoFallen75 | class=Chevalier | level=10", 1);
        bool casualMetFallenDepartedAt10 = false;
        for (const auto& e : AccountCharacterEchoSystem::eligibleEchoesFor(youngHero))
        {
            if (e.characterName == "EchoFallen75")
            {
                assert(e.fatePhase == EchoFatePhase::Departed);
                casualMetFallenDepartedAt10 = true;
            }
        }
        assert(casualMetFallenDepartedAt10);

        // Case 2: youngHero ALREADY fought a duel / bonded with EchoFallen75 (knew its real stats) -> protected Alive at L10, Omen at L70, Departed farewell at L74!
        youngHero.recordCanonicalEvent("echos_compte_duels", "acct_echo_echofallen75", "Duel amical", 1);
        bool bondedFallenAliveAt10 = false;
        for (const auto& e : AccountCharacterEchoSystem::eligibleEchoesFor(youngHero))
        {
            if (e.characterName == "EchoFallen75")
            {
                assert(e.fatePhase == EchoFatePhase::Alive);
                bondedFallenAliveAt10 = true;
            }
        }
        assert(bondedFallenAliveAt10);

        heroA.recordCanonicalEvent("echos_compte_duels", "acct_echo_echofallen75", "Duel amical", 1);
        heroA.setLoadedProgress(70, 0, 1500);
        bool fallenOmenAt70 = false;
        for (const auto& e : AccountCharacterEchoSystem::eligibleEchoesFor(heroA))
        {
            if (e.characterName == "EchoFallen75")
            {
                assert(e.fatePhase == EchoFatePhase::OmenWarning);
                fallenOmenAt70 = true;
            }
        }
        assert(fallenOmenAt70);

        heroA.setLoadedProgress(74, 0, 1800);
        bool fallenDepartedAt74 = false;
        for (const auto& e : AccountCharacterEchoSystem::eligibleEchoesFor(heroA))
        {
            if (e.characterName == "EchoFallen75")
            {
                assert(e.fatePhase == EchoFatePhase::Departed);
                std::vector<std::string> fwLines;
                assert(AccountCharacterEchoSystem::collectEchoFarewellMemory(heroA, e, fwLines));
                assert(heroA.hasTitle("Dernier adieu d'un écho"));
                fallenDepartedAt74 = true;
            }
        }
        assert(fallenDepartedAt74);

        // Cleanup temporary test characters (playable + dead)
        std::filesystem::remove(deadTarget, ec);
        for (const auto& s : SaveManager::listPlayableCharacters(echoAcct))
        {
            SaveManager::deletePlayableCharacter(s);
        }
    }

    std::filesystem::remove_all(tempRoot, ec);
    std::cout << "EndToEndProgressionAndSaveIntegrityTest: PASS\n";
    return 0;
}
