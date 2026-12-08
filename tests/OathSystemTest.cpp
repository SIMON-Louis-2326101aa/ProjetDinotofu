#include "class_system/ClassCatalog.hpp"
#include "combat/system/DamageSystem.hpp"
#include "combat/system/EscapeSystem.hpp"
#include "entity/Player.hpp"
#include "item/armor/ArmorCatalog.hpp"
#include "progression/OathSystem.hpp"
#include "world/City.hpp"
#include "world/CityTravelRules.hpp"
#include "world/LocalReputationSystem.hpp"

#include <cassert>
#include <iostream>
#include <string>
#include <vector>

namespace
{
    void swearOath(Player& player, const std::string& oathId)
    {
        const OathDefinition* def = OathSystem::findById(oathId);
        assert(def != nullptr);
        player.unlockPassiveSkill(def->id, def->name, true);
        player.recordCanonicalEvent("serments_eglise", def->id, def->name, 1);
    }
}

int main()
{
    // 1. Full 19-oath catalog integrity.
    assert(OathSystem::allOaths().size() == 19);
    for (const OathDefinition& def : OathSystem::allOaths())
    {
        assert(!def.id.empty());
        assert(!def.name.empty());
        assert(!def.shortEffect.empty());
        assert(!def.tradeoff.empty());
        assert(def.breakGoldCost >= 30);
        assert(!OathSystem::describeBreakCost(def.id).empty());
    }

    // 2. Hard incompatibility Blood <-> Shield both directions, lifted only after breaking.
    {
        Player paladin;
        swearOath(paladin, "church_oath_shield");
        assert(paladin.hasPassiveSkill("church_oath_shield"));

        const OathAcceptanceEvaluation bloodEval = OathSystem::evaluateAcceptance(paladin, "church_oath_blood");
        assert(!bloodEval.allowed);
        assert(!bloodEval.hardBlockedByIds.empty());

        std::vector<std::string> breakLines;
        OathSystem::applyOathBreakConsequences(paladin, "church_oath_shield", false, breakLines);
        assert(!paladin.hasPassiveSkill("church_oath_shield"));
        assert(paladin.hasPassiveSkill("church_oath_broken_trace"));
        assert(OathSystem::brokenOathCount(paladin) == 1);

        const OathAcceptanceEvaluation bloodAfterBreak = OathSystem::evaluateAcceptance(paladin, "church_oath_blood");
        assert(bloodAfterBreak.allowed);
    }
    {
        Player berserker;
        swearOath(berserker, "church_oath_blood");
        const OathAcceptanceEvaluation shieldEval = OathSystem::evaluateAcceptance(berserker, "church_oath_shield");
        assert(!shieldEval.allowed);
        assert(!shieldEval.hardBlockedByIds.empty());
    }

    // 3. Minor spiritual tensions and bounded defensive dampening.
    {
        Player seeker;
        swearOath(seeker, "church_oath_shadow");
        assert(OathSystem::activeSpiritualTensionCount(seeker) == 0);

        const OathAcceptanceEvaluation silenceEval = OathSystem::evaluateAcceptance(seeker, "church_oath_silence");
        assert(silenceEval.allowed);
        assert(silenceEval.hasTension);
        swearOath(seeker, "church_oath_silence");
        assert(OathSystem::activeSpiritualTensionCount(seeker) == 1);

        std::vector<std::string> notes;
        const int magicMod = OathSystem::damageModifierPercent(seeker, DamageNature::Magical, notes);
        // Silence gives -6%, 1 tension dampens by +2% => -4%.
        assert(magicMod == -4);

        const OathAcceptanceEvaluation fateEval = OathSystem::evaluateAcceptance(seeker, "church_oath_unstable_fate");
        assert(fateEval.allowed);
        assert(fateEval.hasTension);
        swearOath(seeker, "church_oath_unstable_fate");
        assert(OathSystem::activeSpiritualTensionCount(seeker) == 2);

        swearOath(seeker, "church_oath_legacy");
        assert(OathSystem::activeSpiritualTensionCount(seeker) == 3);
        assert(!OathSystem::activeTensionLines(seeker).empty());
    }

    // 4. Bounded damage modifiers & Blood tradeoff wired into DamageSystem.
    {
        Player baseline;
        const DamageReport basePhysical = DamageSystem::calculateReceivedDamage(baseline, 100, DamageNature::Physical);
        const DamageReport baseMagical = DamageSystem::calculateReceivedDamage(baseline, 100, DamageNature::Magical);

        Player shielded;
        swearOath(shielded, "church_oath_shield");
        const DamageReport shieldPhysical = DamageSystem::calculateReceivedDamage(shielded, 100, DamageNature::Physical);
        assert(shieldPhysical.receivedDamage < basePhysical.receivedDamage);
        assert(shieldPhysical.receivedDamage > 0); // never free 100% immunity

        Player flame;
        swearOath(flame, "church_oath_guarded_flame");
        const DamageReport flameMagical = DamageSystem::calculateReceivedDamage(flame, 100, DamageNature::Magical);
        assert(flameMagical.receivedDamage < baseMagical.receivedDamage);
        assert(flameMagical.receivedDamage > 0);

        Player blood;
        swearOath(blood, "church_oath_blood");
        const DamageReport bloodPhysical = DamageSystem::calculateReceivedDamage(blood, 100, DamageNature::Physical);
        assert(bloodPhysical.receivedDamage > basePhysical.receivedDamage);
    }

    // 5. Escape modifiers wired into EscapeSystem (including heavy armor check for Shadow).
    {
        Player base;
        const int baseEscape = EscapeSystem::playerEscapeMobilityModifier(base);

        Player shadowLight;
        swearOath(shadowLight, "church_oath_shadow");
        assert(EscapeSystem::playerEscapeMobilityModifier(shadowLight) == baseEscape + 7);

        Player shadowHeavy;
        DndAttributes heavyEnough;
        heavyEnough.setValues(15, 10, 14, 10, 10, 10);
        shadowHeavy.setLoadedAttributes(heavyEnough, 0);
        swearOath(shadowHeavy, "church_oath_shadow");
        shadowHeavy.getInventory().addArmor(ArmorCatalog::createCrudePlateArmor());
        assert(shadowHeavy.equipArmor(0));
        assert(EscapeSystem::playerEscapeMobilityModifier(shadowHeavy) == baseEscape + 2);

        Player shieldAndKing;
        swearOath(shieldAndKing, "church_oath_shield");
        swearOath(shieldAndKing, "church_oath_king");
        assert(EscapeSystem::playerEscapeMobilityModifier(shieldAndKing) == baseEscape - 8);
    }

    // 6. Healing potion modifiers (Blood penalty, Guarded Flame bonus, Scars low-HP bonus).
    {
        std::vector<std::string> notes;
        Player blood;
        swearOath(blood, "church_oath_blood");
        assert(OathSystem::healingPotionModifierPercent(blood, notes) == -12);

        notes.clear();
        Player flame;
        swearOath(flame, "church_oath_guarded_flame");
        assert(OathSystem::healingPotionModifierPercent(flame, notes) == 6);

        notes.clear();
        Player scarred;
        swearOath(scarred, "church_oath_scars");
        scarred.takeDamage(scarred.getMaxHp() * 70 / 100);
        assert(OathSystem::healingPotionModifierPercent(scarred, notes) == 5);
    }

    // 7. Travel tax modifier wired into CityTravelRules.
    {
        const City* destination = City::findById("port_lanterne");
        assert(destination != nullptr);

        Player normal;
        const int normalTax = CityTravelRules::getTravelTaxCopper(normal, *destination, 40);

        Player pilgrim;
        swearOath(pilgrim, "church_oath_pilgrim");
        const int pilgrimTax = CityTravelRules::getTravelTaxCopper(pilgrim, *destination, 40);
        assert(pilgrimTax < normalTax);
    }

    // 8. All 4 breaking-price families apply distinct real consequences.
    {
        // ThermalPenance -> minor 2-day curse.
        Player flameBreaker;
        swearOath(flameBreaker, "church_oath_guarded_flame");
        std::vector<std::string> lines;
        OathSystem::applyOathBreakConsequences(flameBreaker, "church_oath_guarded_flame", false, lines);
        assert(!flameBreaker.hasPassiveSkill("church_oath_guarded_flame"));
        assert(flameBreaker.hasActiveCurse("oath_break_thermal_penance"));

        // PublicConfession -> measurable local reputation loss + local public break flag.
        Player shieldBreaker;
        assert(!OathSystem::hasLocalPublicOathBreak(shieldBreaker));
        const int repBefore = LocalReputationSystem::score(shieldBreaker, shieldBreaker.getCurrentCityId());
        swearOath(shieldBreaker, "church_oath_shield");
        assert(OathSystem::menuStatusBadge(shieldBreaker, "church_oath_shield") == " [actif]");
        assert(OathSystem::menuStatusBadge(shieldBreaker, "church_oath_blood") == " [incompatible]");
        lines.clear();
        OathSystem::applyOathBreakConsequences(shieldBreaker, "church_oath_shield", false, lines);
        const int repAfter = LocalReputationSystem::score(shieldBreaker, shieldBreaker.getCurrentCityId());
        assert(repAfter < repBefore);
        assert(OathSystem::hasLocalPublicOathBreak(shieldBreaker));
        assert(OathSystem::menuStatusBadge(shieldBreaker, "church_oath_shield") == " [rompu]");

        // Bound Forge bridge discount for coherent class weapon.
        Player forgeHero("Forgron", ClassCatalog::createClassByName("Guerrier"));
        assert(OathSystem::boundForgeRepairDiscountPercent(forgeHero, WeaponType::Sword, "Épée en fer") == 0);
        swearOath(forgeHero, "church_oath_bound_forge");
        assert(OathSystem::boundForgeRepairDiscountPercent(forgeHero, WeaponType::Sword, "Épée en fer") == 5);

        // RoadOffering -> canonical road offering record.
        Player pilgrimBreaker;
        swearOath(pilgrimBreaker, "church_oath_pilgrim");
        lines.clear();
        OathSystem::applyOathBreakConsequences(pilgrimBreaker, "church_oath_pilgrim", true, lines);
        assert(!pilgrimBreaker.hasPassiveSkill("church_oath_pilgrim"));
        assert(OathSystem::brokenOathCount(pilgrimBreaker) == 1);

        // WitnessTribute -> canonical witness record & broken trace.
        Player bloodBreaker;
        swearOath(bloodBreaker, "church_oath_blood");
        lines.clear();
        OathSystem::applyOathBreakConsequences(bloodBreaker, "church_oath_blood", false, lines);
        assert(!bloodBreaker.hasPassiveSkill("church_oath_blood"));
        assert(bloodBreaker.hasPassiveSkill("church_oath_broken_trace"));
        assert(bloodBreaker.getCanonicalJournalCategoryTotal("serments_fragilises") >= 1);
    }

    std::cout << "OathSystemTest: PASS\n";
    return 0;
}
