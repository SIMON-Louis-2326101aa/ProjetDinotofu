// EN: RaceOriginsAndWorldMapTest.cpp verifies the 5 new races, dietary regimes, Origins traits, save round-trip, WorldMap realms, and spoiler-free PantheonDatabase.
// FR: RaceOriginsAndWorldMapTest.cpp vérifie les 5 nouvelles races, les régimes alimentaires, les traits Origins, la sauvegarde, la cartographie et le panthéon public.

#include "character/CharacterRace.hpp"
#include "character/RaceCatalog.hpp"
#include "class_system/ClassCatalog.hpp"
#include "entity/Player.hpp"
#include "lore/PantheonDatabase.hpp"
#include "save/SaveJsonCodec.hpp"
#include "world/WorldMap.hpp"

#include <algorithm>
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
    // 1. All 26 playable races present (21 historic + 5 new semi-civilized/atypical)
    const std::vector<CharacterRace> races = RaceCatalog::getPlayableRaces();
    if (races.size() != 26)
    {
        return fail("Le catalogue de races devrait contenir exactement 26 races jouables.");
    }

    // 2. Verify every race has a diet label, diet rule, Origins bonus/malus, and round-trips through SaveJsonCodec
    for (CharacterRace race : races)
    {
        const std::string raceText = characterRaceToText(race);
        if (SaveJsonCodec::raceFromText(raceText) != race)
        {
            return fail("Round-trip SaveJsonCodec::raceFromText cassé pour : " + raceText);
        }
        if (RaceCatalog::getDietLabel(race).empty() || RaceCatalog::getDietRuleLine(race).empty())
        {
            return fail("Régime alimentaire manquant pour : " + raceText);
        }
        if (RaceCatalog::getOriginsBonusLine(race).empty() || RaceCatalog::getOriginsMalusLine(race).empty())
        {
            return fail("Traits bonus/malus (Origins) manquants pour : " + raceText);
        }
    }

    // 3. Specific dietary mechanics checks
    if (RaceCatalog::getDietType(CharacterRace::SemiWolf) != RaceDietType::Carnivore
        || RaceCatalog::getDietType(CharacterRace::Orc) != RaceDietType::Carnivore)
    {
        return fail("Semi-loup et Orc doivent être carnivores stricts.");
    }
    if (RaceCatalog::getDietType(CharacterRace::Elf) != RaceDietType::Vegetarian
        || RaceCatalog::getDietType(CharacterRace::Fairy) != RaceDietType::Vegetarian)
    {
        return fail("Elfe et Fée doivent être végétariens stricts.");
    }
    if (RaceCatalog::needsOrganicFoodRations(CharacterRace::ForgeAutomaton)
        || RaceCatalog::needsOrganicFoodRations(CharacterRace::ScholarSkeleton))
    {
        return fail("Automate de forge et Squelette lettré ne doivent pas consommer de rations organiques.");
    }
    if (!RaceCatalog::needsOrganicFoodRations(CharacterRace::Human)
        || RaceCatalog::getRationAutonomyModifier(CharacterRace::AwakenedSlime) <= 0)
    {
        return fail("Humain doit consommer des rations, et Slime éveillé doit avoir un bonus d'autonomie.");
    }

    // 4. Verify innate passives unlock properly for the 5 new races
    {
        Player automaton("Golem", ClassCatalog::createClassByName("Forgeron"));
        automaton.setRace(CharacterRace::ForgeAutomaton);
        automaton.refreshLevelAndIdentitySkills(true);
        if (!automaton.isPassiveSkillUnlocked("automaton_chassis"))
        {
            return fail("Automate de forge doit débloquer son passif automaton_chassis.");
        }

        Player slime("Bloop", ClassCatalog::createClassByName("Alchimiste"));
        slime.setRace(CharacterRace::AwakenedSlime);
        slime.refreshLevelAndIdentitySkills(true);
        if (!slime.isPassiveSkillUnlocked("slime_fluid_body") || !slime.isPassiveSkillUnlocked("fire_vulnerability"))
        {
            return fail("Slime éveillé doit débloquer slime_fluid_body et fire_vulnerability.");
        }

        Player goblin("Krik", ClassCatalog::createClassByName("Marchand"));
        goblin.setRace(CharacterRace::CounterGoblin);
        goblin.refreshLevelAndIdentitySkills(true);
        if (!goblin.isPassiveSkillUnlocked("goblin_ledger_instinct") || !goblin.isPassiveSkillUnlocked("night_vision"))
        {
            return fail("Gobelin de comptoir doit débloquer goblin_ledger_instinct et night_vision.");
        }

        Player skeleton("Osselet", ClassCatalog::createClassByName("Mage"));
        skeleton.setRace(CharacterRace::ScholarSkeleton);
        skeleton.refreshLevelAndIdentitySkills(true);
        if (!skeleton.isPassiveSkillUnlocked("skeleton_undead_calm") || !skeleton.isPassiveSkillUnlocked("fire_vulnerability"))
        {
            return fail("Squelette lettré doit débloquer skeleton_undead_calm et fire_vulnerability.");
        }
    }

    // 5. WorldMap enriched places & realms from cartography
    if (WorldMap::getPlaces().size() < 38)
    {
        return fail("WorldMap devrait contenir au moins 38 lieux détaillés.");
    }
    if (WorldMap::getRealms().size() < 8)
    {
        return fail("WorldMap::getRealms() devrait répertorier au moins 8 royaumes/régions.");
    }

    // 6. Non-omniscient PantheonDatabase: logical per-character knowledge + discovery
    {
        Player human("Voyageur", ClassCatalog::createClassByName("Guerrier"));
        human.setRace(CharacterRace::Human);
        human.setCurrentCityId("valebrume");

        Player dragonkin("Écaille", ClassCatalog::createClassByName("Chevalier draconique"));
        dragonkin.setRace(CharacterRace::HalfDragon);
        dragonkin.setCurrentCityId("valebrume");

        if (!PantheonDatabase::playerKnowsDeity(dragonkin, "thamarys"))
        {
            return fail("Un Semi-dragon doit logiquement connaître Thamarys.");
        }
        if (PantheonDatabase::playerKnowsDeity(human, "thamarys"))
        {
            return fail("Un Humain de départ à Valebrume ne doit pas connaître Thamarys par omniscience.");
        }
        if (PantheonDatabase::playerKnowsDeity(human, "elymaree"))
        {
            return fail("Un Humain à Valebrume ne doit pas connaître Elymarée avant voyage ou recherche.");
        }

        PantheonDatabase::recordDeityDiscovery(human, "elymaree", "Rumeur de marin à Port-Lanterne");
        if (!PantheonDatabase::playerKnowsDeity(human, "elymaree"))
        {
            return fail("Une divinité apprise en jeu doit être retenue par le personnage.");
        }

        if (PantheonDatabase::localChurchDevotionLine("valebrume").empty())
        {
            return fail("L'église locale doit disposer d'une ligne d'ambiance sur son culte local.");
        }
    }

    std::cout << "[OK] RaceOriginsAndWorldMapTest passed (26 races, "
              << WorldMap::getPlaces().size() << " places, non-omniscient pantheon)." << std::endl;
    return 0;
}
