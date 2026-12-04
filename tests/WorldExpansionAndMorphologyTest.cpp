// EN: WorldExpansionAndMorphologyTest.cpp verifies the 10 playable cities/realms and real morphology/race combat & carry differences.
// FR: WorldExpansionAndMorphologyTest.cpp vérifie les 10 villes jouables/royaumes et les différences réelles de morphologie/race en combat et portage.

#include "character/CharacterRace.hpp"
#include "class_system/ClassCatalog.hpp"
#include "combat/system/DamageSystem.hpp"
#include "combat/system/EscapeSystem.hpp"
#include "entity/Player.hpp"
#include "item/inventory/CarryLoadSystem.hpp"
#include "world/City.hpp"
#include "world/CityProfileSystem.hpp"

#include <iostream>
#include <string>
#include <vector>

namespace
{
    int fail(const std::string& message)
    {
        std::cerr << "[FAIL] " << message << std::endl;
        return 1;
    }
}

int main()
{
    // 1. All 10 cities exist with real profiles and biome links
    const std::vector<std::string> expectedCityIds = {
        "valebrume", "rocheveille", "port_lanterne", "lys_de_givre",
        "karak_nain", "oasis_protecteur", "bastion_pyrite",
        "umbra_noctis", "palentopia", "fleche_lymerie"
    };
    if (City::getCatalog().size() < expectedCityIds.size())
    {
        return fail("Le catalogue des villes devrait contenir au moins 10 villes.");
    }
    for (const std::string& cityId : expectedCityIds)
    {
        const City* city = City::findById(cityId);
        if (city == nullptr)
        {
            return fail("Ville manquante dans City::getCatalog() : " + cityId);
        }
        if (city->getBiomeDistances().empty())
        {
            return fail("Aucun biome relié à la ville : " + cityId);
        }
        const CityGameplayProfile profile = CityProfileSystem::profileFor(cityId);
        if (profile.specializations.empty())
        {
            return fail("Aucune spécialisation économique pour la ville : " + cityId);
        }
    }

    // 2. Morphology & race differences on escape mobility
    Player fineHuman("Agile", ClassCatalog::createClassByName("Chevalier"));
    fineHuman.setRace(CharacterRace::Human);
    fineHuman.setAppearanceProfile(22, "Non précisé", "Morphologie fine");

    Player robustHuman("Solide", ClassCatalog::createClassByName("Chevalier"));
    robustHuman.setRace(CharacterRace::Human);
    robustHuman.setAppearanceProfile(22, "Non précisé", "Morphologie robuste");

    if (EscapeSystem::playerEscapeMobilityModifier(fineHuman) <= EscapeSystem::playerEscapeMobilityModifier(robustHuman))
    {
        return fail("Morphologie fine doit avoir une meilleure mobilité de fuite que Morphologie robuste.");
    }

    Player goblin("Gobi", ClassCatalog::createClassByName("Voleur"));
    goblin.setRace(CharacterRace::CounterGoblin);
    Player automaton("Fer", ClassCatalog::createClassByName("Forgeron"));
    automaton.setRace(CharacterRace::ForgeAutomaton);
    if (EscapeSystem::playerEscapeMobilityModifier(goblin) <= EscapeSystem::playerEscapeMobilityModifier(automaton))
    {
        return fail("Gobelin de comptoir doit fuir plus facilement qu'Automate de forge.");
    }

    // 3. Carry capacity reflects new races
    const CarryLoadSummary automatonLoad = CarryLoadSystem::evaluate(automaton);
    const CarryLoadSummary goblinLoad = CarryLoadSystem::evaluate(goblin);
    if (automatonLoad.capacity <= goblinLoad.capacity)
    {
        return fail("Automate de forge doit pouvoir porter plus lourd que Gobelin de comptoir.");
    }

    // 4. Morphology & race differences in DamageSystem
    const DamageReport finePhysical = DamageSystem::calculateReceivedDamage(fineHuman, 40, DamageNature::Physical);
    const DamageReport robustPhysical = DamageSystem::calculateReceivedDamage(robustHuman, 40, DamageNature::Physical);
    if (robustPhysical.receivedDamage >= finePhysical.receivedDamage)
    {
        return fail("Morphologie robuste doit réduire davantage un gros coup physique que Morphologie fine.");
    }

    Player automatonKnight("Chassis", ClassCatalog::createClassByName("Chevalier"));
    automatonKnight.setRace(CharacterRace::ForgeAutomaton);
    const DamageReport automatonPhysical = DamageSystem::calculateReceivedDamage(automatonKnight, 40, DamageNature::Physical);
    if (automatonPhysical.receivedDamage >= finePhysical.receivedDamage)
    {
        return fail("Automate de forge doit mieux encaisser un impact physique grâce à son châssis.");
    }

    Player skeleton("Scribe", ClassCatalog::createClassByName("Mage"));
    skeleton.setRace(CharacterRace::ScholarSkeleton);
    Player humanMage("Apprenti", ClassCatalog::createClassByName("Mage"));
    humanMage.setRace(CharacterRace::Human);
    const DamageReport skeletonMagic = DamageSystem::calculateReceivedDamage(skeleton, 40, DamageNature::Magical);
    const DamageReport humanMagic = DamageSystem::calculateReceivedDamage(humanMage, 40, DamageNature::Magical);
    if (skeletonMagic.receivedDamage >= humanMagic.receivedDamage)
    {
        return fail("Squelette lettré doit mieux résister aux dégâts magiques qu'un Humain de même classe.");
    }

    std::cout << "[OK] WorldExpansionAndMorphologyTest passed (10 cities + morphology/race combat verified)." << std::endl;
    return 0;
}
