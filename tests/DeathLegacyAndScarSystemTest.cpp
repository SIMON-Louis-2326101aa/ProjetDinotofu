#include "class_system/ClassCatalog.hpp"
#include "combat/system/DamageSystem.hpp"
#include "combat/system/EscapeSystem.hpp"
#include "entity/Player.hpp"
#include "item/material/MaterialCatalog.hpp"
#include "progression/DeathRuleMode.hpp"
#include "progression/DifficultyMode.hpp"
#include "progression/OathSystem.hpp"
#include "progression/blessing/BlessingSystem.hpp"
#include "progression/death/LegacyAndScarSystem.hpp"
#include "progression/statistics/AccountStatisticsTracker.hpp"
#include "progression/statistics/CharacterStatistics.hpp"
#include "progression/statistics/DeathRecord.hpp"
#include "world/rumor/WorldRumorSystem.hpp"

#include <cassert>
#include <filesystem>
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
    const std::string tempDir = "/tmp/dinotofu_death_legacy_test_dir";
    std::error_code ec;
    std::filesystem::remove_all(tempDir, ec);

    // 1. DeathRecord build, narrated lines, JSON round-trip, and account loading.
    {
        Player fallen("Aldric \"le Veilleur\"", ClassCatalog::createClassByName("Guerrier"));
        raiseToLevel(fallen, 18);
        fallen.advanceWorldDays(11);
        fallen.unlockPassiveSkill("church_oath_shield", "Serment du Bouclier", true);
        fallen.recordCanonicalEvent("serments_eglise", "church_oath_shield", "Serment du Bouclier", 1);

        LegacyAndScarSystem::recordLastFatalContext(fallen, "Chute face à un boss", "Seigneur Cendre", "Arène de boss : Seigneur Cendre");
        std::string cause, killer, location;
        LegacyAndScarSystem::extractLastFatalContext(fallen, cause, killer, location);
        assert(cause == "Chute face à un boss");
        assert(killer == "Seigneur Cendre");

        DeathRecordData rec = DeathRecord::buildFromPlayer(
            fallen,
            "TestAccount",
            DifficultyMode::Hard,
            DeathRuleMode::Definitive,
            cause,
            killer,
            location
        );
        assert(rec.permanentDeath);
        assert(rec.level == 18);
        assert(rec.worldDaysSurvived == 12);

        const std::vector<std::string> narrated = DeathRecord::buildNarratedDeathLines(rec);
        assert(narrated.size() >= 6);
        assert(DeathRecord::saveToDirectory(rec, tempDir));

        const std::vector<DeathRecordData> loaded = DeathRecord::loadAllFromDirectory(tempDir, "TestAccount");
        assert(loaded.size() == 1);
        assert(loaded[0].characterName == "Aldric \"le Veilleur\"");
        assert(loaded[0].killerName == "Seigneur Cendre");
        assert(!loaded[0].legacyClaimed);

        // 2. Legacy strictly Mortal/Lethal and single-claim anti-duplication.
        Player normalPlayer("Sera", ClassCatalog::createClassByName("Guerrier"));
        std::vector<std::string> deniedLines;
        assert(!LegacyAndScarSystem::honorTombAndClaimLegacy(
            normalPlayer,
            DifficultyMode::Normal,
            DeathRuleMode::NonDefinitive,
            loaded[0],
            deniedLines
        ));

        Player mortalHeir("Sera", ClassCatalog::createClassByName("Guerrier"));
        mortalHeir.unlockPassiveSkill("church_oath_legacy", "Serment de l'Héritage", true);
        mortalHeir.recordCanonicalEvent("serments_eglise", "church_oath_legacy", "Serment de l'Héritage", 1);
        const int goldBefore = mortalHeir.getInventory().getEconomyUnits();
        std::vector<std::string> claimLines;
        assert(LegacyAndScarSystem::honorTombAndClaimLegacy(
            mortalHeir,
            DifficultyMode::Lethal,
            DeathRuleMode::Definitive,
            loaded[0],
            claimLines
        ));
        assert(mortalHeir.getInventory().getEconomyUnits() > goldBefore);
        assert(mortalHeir.getInventory().getEconomyUnits() - goldBefore <= 60);
        assert(mortalHeir.getInventory().countMaterialById("blessing_note") >= 1);
        assert(mortalHeir.getInventory().countMaterialById("sanctuary_wax_seal") >= 1);

        // Reload and verify anti-duplication: no available tomb anymore.
        const std::vector<DeathRecordData> remaining = LegacyAndScarSystem::availableTombsInCityFromDirectory(
            tempDir,
            "TestAccount",
            mortalHeir.getCurrentCityId(),
            mortalHeir.getName()
        );
        assert(remaining.empty());

        // Automatic local tomb rumor for fallen level 15+ hero in the current city (added once).
        const int rumorsFirst = LegacyAndScarSystem::syncLocalTombRumorsForCityFromDirectory(mortalHeir, "TestAccount", tempDir);
        assert(rumorsFirst == 1);
        const int rumorsSecond = LegacyAndScarSystem::syncLocalTombRumorsForCityFromDirectory(mortalHeir, "TestAccount", tempDir);
        assert(rumorsSecond == 0);
        const WorldRumorStatus tombRumor = WorldRumorSystem::statusFor(
            mortalHeir,
            "tomb_memory:" + mortalHeir.getCurrentCityId() + ":Aldric \"le Veilleur\""
        );
        assert(tombRumor.known);
    }

    // 3. Anti-farm Scars & Trauma: weak enemy blocked, cooldown enforced, max 3 cap, real bounded combat effects.
    {
        Player fighter("Kael", ClassCatalog::createClassByName("Guerrier"));
        raiseToLevel(fighter, 15);
        std::vector<std::string> lines;

        // Weak enemy (level 2 vs player level 15) must NEVER grant a scar.
        assert(!LegacyAndScarSystem::maybeRecordScar(fighter, ScarTrigger::NonLethalDefeat, 2, "Rat faible", lines));
        assert(LegacyAndScarSystem::activeScarCount(fighter) == 0);

        // Credible enemy grants a scar.
        assert(LegacyAndScarSystem::maybeRecordScar(fighter, ScarTrigger::NonLethalDefeat, 14, "Chevalier errant", lines));
        assert(LegacyAndScarSystem::activeScarCount(fighter) == 1);

        // Immediate second ordinary defeat within cooldown (< 3 days) is blocked.
        lines.clear();
        assert(!LegacyAndScarSystem::maybeRecordScar(fighter, ScarTrigger::AmbushCollapse, 15, "Embuscade", lines));
        assert(LegacyAndScarSystem::activeScarCount(fighter) == 1);

        // Major BossTrauma and LethalSpiritSurvival bypass ordinary cooldown, up to MAX_ACTIVE_SCARS == 3.
        assert(LegacyAndScarSystem::maybeRecordScar(fighter, ScarTrigger::BossTrauma, 15, "Golem ancien", lines));
        assert(LegacyAndScarSystem::maybeRecordScar(fighter, ScarTrigger::LethalSpiritSurvival, 15, "Seigneur Cendre", lines));
        assert(LegacyAndScarSystem::activeScarCount(fighter) == 3);

        // 4th scar is strictly capped.
        fighter.advanceWorldDays(10);
        assert(!LegacyAndScarSystem::maybeRecordScar(fighter, ScarTrigger::AmbushCollapse, 15, "Brigands", lines));
        assert(LegacyAndScarSystem::activeScarCount(fighter) == 3);

        // Verify bounded healing, escape, and damage hooks work cleanly.
        std::vector<std::string> notes;
        assert(LegacyAndScarSystem::healingModifierPercent(fighter, notes) == -3);
        notes.clear();
        assert(LegacyAndScarSystem::escapeModifierPercent(fighter, notes) == -3);

        Player cleanBaseline("KaelBaseline", ClassCatalog::createClassByName("Guerrier"));
        raiseToLevel(cleanBaseline, 15);
        const DamageReport baseHeavy = DamageSystem::calculateReceivedDamage(cleanBaseline, 40, DamageNature::Physical);
        const DamageReport scarredHeavy = DamageSystem::calculateReceivedDamage(fighter, 40, DamageNature::Physical);
        assert(scarredHeavy.receivedDamage < baseHeavy.receivedDamage);
        assert(scarredHeavy.receivedDamage > 0);
    }

    // 3b. Trauma therapy (3 spaced sessions at church soothe trauma_ambush_dread, never physical scars).
    {
        Player survivor("Lyra", ClassCatalog::createClassByName("Guerrier"));
        raiseToLevel(survivor, 12);
        std::vector<std::string> lines;
        assert(LegacyAndScarSystem::maybeRecordScar(survivor, ScarTrigger::AmbushCollapse, 12, "Embuscade nocturne", lines));
        assert(LegacyAndScarSystem::hasActiveTrauma(survivor));

        lines.clear();
        assert(LegacyAndScarSystem::advanceTraumaTherapy(survivor, lines));
        assert(LegacyAndScarSystem::traumaTherapyProgress(survivor) == 1);
        assert(!LegacyAndScarSystem::canAdvanceTraumaTherapyToday(survivor));

        // Same day attempt must be rejected.
        lines.clear();
        assert(!LegacyAndScarSystem::advanceTraumaTherapy(survivor, lines));

        // After 2 days, 2nd session works; after 2 more days, 3rd session heals the trauma.
        survivor.advanceWorldDays(2);
        assert(LegacyAndScarSystem::advanceTraumaTherapy(survivor, lines));
        assert(LegacyAndScarSystem::hasActiveTrauma(survivor));

        survivor.advanceWorldDays(2);
        assert(LegacyAndScarSystem::advanceTraumaTherapy(survivor, lines));
        assert(!LegacyAndScarSystem::hasActiveTrauma(survivor));
        assert(LegacyAndScarSystem::activeScarCount(survivor) == 0);
    }

    // 4. Narrative earned Lethal Survival Blessing route (never sold for gold; blocked permanently after use).
    {
        Player candidate("Nora", ClassCatalog::createClassByName("Guerrier"));
        raiseToLevel(candidate, 10);
        assert(!LegacyAndScarSystem::evaluateLethalBlessingEligibility(candidate).eligible);

        raiseToLevel(candidate, 16);
        candidate.recordBossVictoryInRegistry(1);
        candidate.recordBossVictoryInRegistry(2);
        candidate.unlockPassiveSkill("church_oath_shield", "Serment du Bouclier", true);
        candidate.recordCanonicalEvent("serments_eglise", "church_oath_shield", "Serment du Bouclier", 1);
        candidate.recordCanonicalEvent("quetes_terminees", "q1", "Quête", 5);
        candidate.getInventory().addMaterial(MaterialCatalog::createById("blessing_note", 1));
        candidate.getInventory().addMaterial(MaterialCatalog::createById("sanctuary_wax_seal", 1));
        candidate.getInventory().addMaterial(MaterialCatalog::createById("sanctuary_candle", 2));

        const LethalBlessingEligibility ready = LegacyAndScarSystem::evaluateLethalBlessingEligibility(candidate);
        assert(ready.eligible);

        std::vector<std::string> grantLines;
        assert(LegacyAndScarSystem::grantLethalSurvivalVigil(candidate, grantLines));
        assert(candidate.hasLethalSurvivalBlessing());
        assert(candidate.getInventory().countMaterialById("sanctuary_candle") == 0);

        // Trigger survival anomaly -> consumes blessing and permanently blocks future blessings.
        candidate.takeDamage(candidate.getMaxHp() + 50);
        assert(candidate.isDead());
        assert(BlessingSystem::tryTriggerLethalSurvival(candidate));
        assert(!candidate.isDead());
        assert(candidate.getHp() == 1);
        const LethalBlessingEligibility afterAnomaly = LegacyAndScarSystem::evaluateLethalBlessingEligibility(candidate);
        assert(!afterAnomaly.eligible);
        assert(afterAnomaly.permanentlyBlocked);
    }

    // 5. Activated statistics headers (SurvivalTimer, KillCounter, RunStatistics, CharacterStatistics, AccountStatisticsTracker).
    {
        Player hero("Talia", ClassCatalog::createClassByName("Guerrier"));
        raiseToLevel(hero, 12);
        hero.advanceWorldDays(9);
        const CharacterStatistics charStats = CharacterStatistics::fromPlayer(hero);
        assert(charStats.run.level == 12);
        assert(charStats.run.survival.worldDaysSurvived == 9);
        assert(!charStats.run.survival.formatPlayTime().empty());
        assert(charStats.run.kills.totalCombatEliminations() >= 0);
        assert(charStats.buildSummaryLines().size() == 3);

        const AccountStatisticsSnapshot accStats = AccountStatisticsTracker::summarizeRecords(
            "TestAccount",
            DeathRecord::loadAllFromDirectory(tempDir, "TestAccount")
        );
        assert(accStats.totalDeathRecords >= 1);
        assert(accStats.permanentDeaths >= 1);
        assert(!AccountStatisticsTracker::buildAccountSummaryLines("TestAccount").empty());
    }

    std::filesystem::remove_all(tempDir, ec);
    std::cout << "DeathLegacyAndScarSystemTest: PASS\n";
    return 0;
}
