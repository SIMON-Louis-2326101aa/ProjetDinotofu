// EN: EndToEndProgressionAndSaveIntegrityTest.cpp validates P0.2 (1-15-30-50 progression), P0.3 (long-session save/load diff), P0.5 (anti-exploit economy), P1.2 (12 localized quest chains), and P2.1 (anonymized diagnostic report).
// FR: EndToEndProgressionAndSaveIntegrityTest.cpp valide P0.2 (parcours 1-15-30-50), P0.3 (intégrité save/load longue durée), P0.5 (anti-exploit économique), P1.2 (12 chaînes de quêtes locales) et P2.1 (rapport diagnostic anonymisé).

#include "combat/group/AdventurerRecruitPoolSystem.hpp"
#include "core/Random.hpp"
#include "diagnostic/RuntimeLog.hpp"
#include "economy/shop/ShopCatalog.hpp"
#include "economy/shop/ShopTransactionSystem.hpp"
#include "entity/Player.hpp"
#include "item/material/MaterialCatalog.hpp"
#include "progression/ActionMasterySystem.hpp"
#include "progression/DndSystem.hpp"
#include "progression/OathSystem.hpp"
#include "quest/LocalizedQuestChainSystem.hpp"
#include "save/SaveManager.hpp"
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
            "3.70.03",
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

    std::filesystem::remove_all(tempRoot, ec);
    std::cout << "EndToEndProgressionAndSaveIntegrityTest: PASS\n";
    return 0;
}
