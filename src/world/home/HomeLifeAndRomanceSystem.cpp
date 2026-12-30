// EN: HomeLifeAndRomanceSystem.cpp implements 120+ catalog & infinite procedural romanceable NPCs, realistic orientations and racial preferences, the Ring of Bond quest, cohabitation, divorce, and daily spouse domestic life.
// FR: HomeLifeAndRomanceSystem.cpp implémente 120+ PNJ prédéfinis et PNJ procéduraux infinis, les orientations et préférences raciales réalistes, la quête de la Bague de Lien, la cohabitation, le divorce et la vie du foyer.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais ; les textes affichés au joueur peuvent rester en français.

#include "world/home/HomeLifeAndRomanceSystem.hpp"
#include "world/AccountCharacterEchoSystem.hpp"

#include "combat/group/AdventurerRecruitPoolSystem.hpp"
#include "core/CanonicalJournalUtils.hpp"
#include "core/TextUtils.hpp"
#include "entity/Player.hpp"
#include "progression/ActionMasterySystem.hpp"
#include "item/Inventory.hpp"
#include "world/clan/ClanHeadquartersSystem.hpp"
#include "world/home/PlayerHomeSystem.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <sstream>

namespace
{
    using CanonicalJournalUtils::findRecord;
    using CanonicalJournalUtils::recordCount;
    using CanonicalJournalUtils::stableHash;
    using CanonicalJournalUtils::stringField;

    enum class PlayerGenderKind
    {
        Female,
        Male,
        NonBinary,
        Unspecified
    };

    PlayerGenderKind resolvePlayerGender(const Player& player)
    {
        const std::string lower = TextUtils::toLowerUtf8(player.getVisualPresentation());
        if (lower.find("femme") != std::string::npos || lower.find("féminin") != std::string::npos)
            return PlayerGenderKind::Female;
        if (lower.find("homme") != std::string::npos || lower.find("masculin") != std::string::npos)
            return PlayerGenderKind::Male;
        if (lower.find("non-binaire") != std::string::npos || lower.find("autre") != std::string::npos)
            return PlayerGenderKind::NonBinary;
        return PlayerGenderKind::Unspecified;
    }

    int raceKindredGroup(CharacterRace race)
    {
        switch (race)
        {
            case CharacterRace::Human:
            case CharacterRace::Halfling:
            case CharacterRace::Aasimar:
            case CharacterRace::SemiHuman:
                return 1; // Peuples mortels communs
            case CharacterRace::Elf:
            case CharacterRace::DarkElf:
            case CharacterRace::Fairy:
            case CharacterRace::Kitsune:
                return 2; // Peuples sylvestres & féeriques
            case CharacterRace::Dwarf:
            case CharacterRace::Gnome:
            case CharacterRace::MinerKobold:
            case CharacterRace::ForgeAutomaton:
                return 3; // Peuples des montagnes & forges
            case CharacterRace::SemiWolf:
            case CharacterRace::SemiFox:
            case CharacterRace::SemiDog:
            case CharacterRace::SemiCat:
            case CharacterRace::SemiLizard:
            case CharacterRace::SemiBird:
            case CharacterRace::HalfDragon:
                return 4; // Peuples bestiaux & semi-humains
            case CharacterRace::Vampire:
            case CharacterRace::Demon:
            case CharacterRace::Tiefling:
            case CharacterRace::ScholarSkeleton:
                return 5; // Peuples nocturnes & anciens
            case CharacterRace::Orc:
            case CharacterRace::CounterGoblin:
            case CharacterRace::AwakenedSlime:
            default:
                return 6; // Peuples frontaliers & singuliers
        }
    }

    std::vector<CharacterRace> cityDemographicPool(const std::string& cityId)
    {
        if (cityId == "karak_nain")
        {
            return {
                CharacterRace::Dwarf, CharacterRace::Dwarf, CharacterRace::Dwarf,
                CharacterRace::Gnome, CharacterRace::MinerKobold, CharacterRace::Human,
                CharacterRace::ForgeAutomaton, CharacterRace::Orc
            };
        }
        if (cityId == "fleche_lymerie")
        {
            return {
                CharacterRace::Elf, CharacterRace::Elf, CharacterRace::Elf,
                CharacterRace::Fairy, CharacterRace::Kitsune, CharacterRace::Aasimar,
                CharacterRace::SemiFox, CharacterRace::Human
            };
        }
        if (cityId == "umbra_noctis")
        {
            return {
                CharacterRace::Vampire, CharacterRace::DarkElf, CharacterRace::DarkElf,
                CharacterRace::Tiefling, CharacterRace::Demon, CharacterRace::ScholarSkeleton,
                CharacterRace::Human, CharacterRace::SemiCat
            };
        }
        if (cityId == "palentopia")
        {
            return {
                CharacterRace::Human, CharacterRace::Gnome, CharacterRace::ForgeAutomaton,
                CharacterRace::Aasimar, CharacterRace::Elf, CharacterRace::AwakenedSlime,
                CharacterRace::Kitsune, CharacterRace::HalfDragon
            };
        }
        if (cityId == "oasis_protecteur")
        {
            return {
                CharacterRace::Human, CharacterRace::SemiLizard, CharacterRace::SemiCat,
                CharacterRace::SemiBird, CharacterRace::HalfDragon, CharacterRace::Tiefling,
                CharacterRace::Elf, CharacterRace::CounterGoblin
            };
        }
        if (cityId == "bastion_pyrite")
        {
            return {
                CharacterRace::Human, CharacterRace::Orc, CharacterRace::Dwarf,
                CharacterRace::HalfDragon, CharacterRace::SemiWolf, CharacterRace::Tiefling,
                CharacterRace::ForgeAutomaton, CharacterRace::CounterGoblin
            };
        }
        if (cityId == "lys_de_givre")
        {
            return {
                CharacterRace::Human, CharacterRace::Elf, CharacterRace::SemiWolf,
                CharacterRace::Dwarf, CharacterRace::Aasimar, CharacterRace::SemiFox,
                CharacterRace::Kitsune, CharacterRace::HalfDragon
            };
        }
        if (cityId == "port_lanterne")
        {
            return {
                CharacterRace::Human, CharacterRace::Human, CharacterRace::Halfling,
                CharacterRace::SemiCat, CharacterRace::SemiBird, CharacterRace::CounterGoblin,
                CharacterRace::Elf, CharacterRace::Gnome
            };
        }
        if (cityId == "rocheveille")
        {
            return {
                CharacterRace::Human, CharacterRace::Dwarf, CharacterRace::Human,
                CharacterRace::SemiDog, CharacterRace::Orc, CharacterRace::MinerKobold,
                CharacterRace::Gnome, CharacterRace::Halfling
            };
        }
        // valebrume & fallback cosmopolitan valley
        return {
            CharacterRace::Human, CharacterRace::Human, CharacterRace::Human,
            CharacterRace::Elf, CharacterRace::Dwarf, CharacterRace::Halfling,
            CharacterRace::SemiHuman, CharacterRace::SemiCat, CharacterRace::SemiWolf,
            CharacterRace::CounterGoblin, CharacterRace::Kitsune, CharacterRace::Tiefling
        };
    }

    std::vector<CharacterRace> buildDislikedRacesFor(CharacterRace npcRace, std::uint32_t seed)
    {
        // Grounded medieval-fantasy historical/cultural distrust (1 to 2 races), never self-race.
        static const std::vector<CharacterRace> tensionPoolA = {
            CharacterRace::Demon, CharacterRace::Vampire, CharacterRace::Orc,
            CharacterRace::DarkElf, CharacterRace::CounterGoblin, CharacterRace::ScholarSkeleton
        };
        static const std::vector<CharacterRace> tensionPoolB = {
            CharacterRace::Human, CharacterRace::Elf, CharacterRace::Dwarf,
            CharacterRace::Aasimar, CharacterRace::Tiefling, CharacterRace::HalfDragon
        };

        const std::vector<CharacterRace>& pool =
            (raceKindredGroup(npcRace) == 5 || raceKindredGroup(npcRace) == 6) ? tensionPoolB : tensionPoolA;

        std::vector<CharacterRace> disliked;
        const std::size_t count = ((seed >> 7) % 3u == 0u) ? 2u : 1u;
        for (std::size_t step = 0; step < pool.size() && disliked.size() < count; ++step)
        {
            const CharacterRace candidate = pool[(seed + step * 3u) % pool.size()];
            if (candidate != npcRace
                && std::find(disliked.begin(), disliked.end(), candidate) == disliked.end())
            {
                disliked.push_back(candidate);
            }
        }
        return disliked;
    }

    RomanceableNpcProfile generateDeterministicNpc(
        const std::string& id,
        const std::string& cityId,
        std::uint32_t seed,
        bool procedural
    )
    {
        static const std::array<const char*, 32> femaleFirst = {
            "Aline", "Béatrice", "Céleste", "Diane", "Élodie", "Fanny", "Gaëlle", "Hélène",
            "Iris", "Jeanne", "Klara", "Léonie", "Maëlys", "Naomi", "Ophélie", "Pauline",
            "Romane", "Salomé", "Tessa", "Valérie", "Ysaline", "Zoé", "Ambre", "Brune",
            "Coralie", "Delphine", "Estelle", "Faustine", "Gisèle", "Hanaé", "Inaya", "Lise"
        };
        static const std::array<const char*, 32> maleFirst = {
            "Adrien", "Bastien", "Cédric", "Damien", "Étienne", "Florent", "Gaspard", "Henri",
            "Ilias", "Julien", "Kévin", "Laurent", "Maxime", "Nathan", "Olivier", "Pierre",
            "Quentin", "Raphaël", "Sébastien", "Thibault", "Ulysse", "Victor", "Willem", "Xavier",
            "Yann", "Zacharie", "Alban", "Benoît", "Corentin", "Dorian", "Émeric", "Fabien"
        };
        static const std::array<const char*, 12> nbFirst = {
            "Alex", "Camille", "Sacha", "Morgan", "Charlie", "Éden",
            "Lou", "Maël", "Alix", "Robin", "Nox", "Sloan"
        };
        static const std::array<const char*, 36> surnames = {
            "Valmont", "Dorin", "Verneuil", "Delacroix", "Ferrand", "Clairval", "Marchal", "Lorient",
            "Brume", "Solier", "Rocher", "Vasseur", "Deschamps", "Lemaire", "Bouchard", "Garnier",
            "Morel", "Chevalier", "Fontaine", "Mercier", "Blanc", "Perrin", "Gauthier", "Caron",
            "Dumont", "Vidal", "Rivière", "Lacroix", "Hamel", "Tanguy", "Benoit", "Picard",
            "Charpentier", "Giraud", "Aubry", "Renaud"
        };
        static const std::array<const char*, 24> professions = {
            "Herboriste", "Charpentier", "Cartographe", "Copiste d'archives", "Forgeron d'outils",
            "Apothicaire", "Négociant de convois", "Barde d'auberge", "Éclaireur de route", "Relieur",
            "Boulanger de quartier", "Tailleur de pierre", "Tisserand", "Horloger", "Tonnelier",
            "Verrerie fine", "Cordonnier", "Médecin de dispensaire", "Bibliothécaire", "Cuisinier de relais",
            "Teinturier", "Joaillier apprenti", "Éleveur de montures", "Courrier inter-villes"
        };
        static const std::array<const char*, 16> personalities = {
            "Calme, attentif aux petits détails et très fidèle en amitié.",
            "Franc du collier, travailleur et toujours prêt à partager un bon repas.",
            "Curieux du vaste monde, aime écouter les récits d'expéditions autour d'un feu.",
            "Discret au premier abord, mais chaleureux dès que la confiance s'installe.",
            "Rieur, débrouillard et très apprécié des voisins du quartier.",
            "Pragmatique, organisé et attaché à la tranquillité d'un vrai foyer.",
            "Rêveur, passionné par son métier et admiratif du courage discret.",
            "Méfiant envers les beaux parleurs, sensible aux actes concrets et constants.",
            "Patient, généreux et toujours prêt à rendre service sans compter.",
            "Vif d'esprit, amateur de joutes verbales et de soirées d'auberge animées.",
            "Solide, posé et rassurant quand la région traverse des jours agités.",
            "Indépendant, fier de son artisanat et respectueux des promesses tenues.",
            "Doux, observateur et capable de lire une humeur en un seul regard.",
            "Énergique, optimiste et toujours partant pour une promenade hors les murs.",
            "Traditionnel dans ses repères, mais capable d'une vraie tendresse durable.",
            "Libre, curieux des autres cultures et allergique aux faux-semblants."
        };

        RomanceableNpcProfile prof;
        prof.id = id;
        prof.cityId = cityId;
        prof.procedural = procedural;

        const std::uint32_t gBucket = seed % 100u;
        if (gBucket < 46u) prof.gender = NpcGenderPresentation::Female;
        else if (gBucket < 92u) prof.gender = NpcGenderPresentation::Male;
        else prof.gender = NpcGenderPresentation::NonBinary;

        const std::uint32_t s1 = stableHash(id + ":fn");
        const std::uint32_t s2 = stableHash(id + ":ln");
        const std::uint32_t s3 = stableHash(id + ":job");
        const std::uint32_t s4 = stableHash(id + ":race");
        const std::uint32_t s5 = stableHash(id + ":policy");

        std::string firstName;
        if (prof.gender == NpcGenderPresentation::Female)
            firstName = femaleFirst[s1 % femaleFirst.size()];
        else if (prof.gender == NpcGenderPresentation::Male)
            firstName = maleFirst[s1 % maleFirst.size()];
        else
            firstName = nbFirst[s1 % nbFirst.size()];

        std::string surname = surnames[s2 % surnames.size()];
        if (procedural)
        {
            // Keep procedural names distinct with an occasional quiet region/guild epithetic surname variation.
            const std::uint32_t suffixRoll = (s2 >> 8) % 5u;
            if (suffixRoll == 0u) surname = "de " + surname;
        }
        prof.name = firstName + " " + surname;
        prof.profession = professions[s3 % professions.size()];
        prof.personalityLine = personalities[(s3 >> 5) % personalities.size()];
        prof.dailyTradeIncomeCopper = 14 + static_cast<int>(s3 % 6u); // 14-19 PC/day (bounded)

        const std::vector<CharacterRace> racePool = cityDemographicPool(cityId);
        prof.race = racePool[s4 % racePool.size()];

        // Realistic orientation distribution (~72% hetero, ~10% homo, ~12% bi, ~6% pan)
        prof.orientation = HomeLifeAndRomanceSystem::inferOrientationForName(prof.name + "|" + id, prof.gender);

        // Realistic racial preference distribution (~56% open, ~18% same-race, ~10% kindred, ~16% dislikes 1-2 races)
        const std::uint32_t pBucket = s5 % 100u;
        if (pBucket < 56u)
        {
            prof.racialPolicy = NpcRacialPreferencePolicy::OpenToAll;
        }
        else if (pBucket < 74u)
        {
            prof.racialPolicy = NpcRacialPreferencePolicy::SameRaceOnly;
        }
        else if (pBucket < 84u)
        {
            prof.racialPolicy = NpcRacialPreferencePolicy::KindredOnly;
        }
        else
        {
            prof.racialPolicy = NpcRacialPreferencePolicy::DislikesSpecificRaces;
            prof.dislikedRaces = buildDislikedRacesFor(prof.race, s5);
        }

        // Minimum player level requirement on ~55% of romanceable NPCs (0 = accessible as soon as level 25 unlocks flirts / 30 marriage)
        const std::uint32_t lvlBucket = (s5 >> 16) % 100u;
        if (lvlBucket < 45u)
        {
            prof.minPlayerLevel = 0;
        }
        else
        {
            static const std::array<int, 7> levelTiers = {26, 28, 30, 32, 35, 38, 42};
            prof.minPlayerLevel = levelTiers[(s5 >> 20) % levelTiers.size()];
        }

        return prof;
    }

    int closedRingQuestCycles(const Player& player)
    {
        return std::max(0, recordCount(player, "quete_bague_lien", "cycle_closed"));
    }
}

const std::vector<RomanceableNpcProfile>& HomeLifeAndRomanceSystem::catalog()
{
    static const std::vector<RomanceableNpcProfile> profiles = []() {
        // 10 handcrafted signature NPCs preserved at the front + 110 seeded residents across all 10 cities = 120 accessible named NPCs!
        std::vector<RomanceableNpcProfile> list = {
            {"claire_herboriste", "Claire Valmont", "valebrume", "Herboriste de comptoir", NpcGenderPresentation::Female, NpcRomanticOrientation::Heterosexual, 15, "Chaleureuse, pragmatique et très attachée aux plantes médicinales.", CharacterRace::Human, NpcRacialPreferencePolicy::OpenToAll, {}, 0, false},
            {"matthieu_menuisier", "Matthieu Dorin", "valebrume", "Charpentier-menuisier", NpcGenderPresentation::Male, NpcRomanticOrientation::Heterosexual, 16, "Calme, adroit de ses mains, toujours prêt à réparer une poutre ou un meuble.", CharacterRace::Human, NpcRacialPreferencePolicy::OpenToAll, {}, 0, false},
            {"elena_cartographe", "Éléna Verneuil", "valebrume", "Cartographe itinérante", NpcGenderPresentation::Female, NpcRomanticOrientation::Bisexual, 17, "Curieuse, vive d'esprit et passionnée par les routes anciennes.", CharacterRace::Elf, NpcRacialPreferencePolicy::OpenToAll, {}, 0, false},
            {"soren_archiviste", "Soren Delacroix", "port_lanterne", "Copiste d'archives", NpcGenderPresentation::Male, NpcRomanticOrientation::Homosexual, 16, "Discret, raffiné et passionné par les manuscrits rares.", CharacterRace::Human, NpcRacialPreferencePolicy::OpenToAll, {}, 28, false},
            {"nadia_forgeronne", "Nadia Ferrand", "rocheveille", "Forgeronne de précision", NpcGenderPresentation::Female, NpcRomanticOrientation::Heterosexual, 18, "Directe, franche et fière de son métier.", CharacterRace::Dwarf, NpcRacialPreferencePolicy::KindredOnly, {}, 28, false},
            {"noa_apothicaire", "Noa Clairval", "port_lanterne", "Apothicaire libre", NpcGenderPresentation::NonBinary, NpcRomanticOrientation::Pansexual, 16, "Libre, attentif aux gens au-delà des étiquettes, expert en infusions et baumes.", CharacterRace::SemiFox, NpcRacialPreferencePolicy::OpenToAll, {}, 0, false},
            {"hugo_marchand", "Hugo Marchal", "rocheveille", "Négociant de convois", NpcGenderPresentation::Male, NpcRomanticOrientation::Heterosexual, 17, "Organisé, bon vivant et toujours au courant des prix locaux.", CharacterRace::Human, NpcRacialPreferencePolicy::DislikesSpecificRaces, {CharacterRace::Demon, CharacterRace::Vampire}, 32, false},
            {"camille_barde", "Camille Lorient", "port_lanterne", "Barde et tisseuse", NpcGenderPresentation::Female, NpcRomanticOrientation::Homosexual, 15, "Drôle, loyale et très appréciée dans les auberges du port.", CharacterRace::Human, NpcRacialPreferencePolicy::OpenToAll, {}, 0, false},
            {"thomas_eclaireur", "Thomas Brume", "lys_de_givre", "Guide de montagne", NpcGenderPresentation::Male, NpcRomanticOrientation::Heterosexual, 16, "Endurant, protecteur et habitué aux nuits froides.", CharacterRace::Human, NpcRacialPreferencePolicy::SameRaceOnly, {}, 35, false},
            {"ines_enlumineuse", "Inès Solier", "palentopia", "Enlumineuse et relieuse", NpcGenderPresentation::Female, NpcRomanticOrientation::Pansexual, 17, "Douce, observatrice et fascinée par les récits d'aventure.", CharacterRace::Aasimar, NpcRacialPreferencePolicy::OpenToAll, {}, 26, false}
        };

        static const std::array<const char*, 10> allCities = {
            "valebrume", "rocheveille", "port_lanterne", "lys_de_givre", "karak_nain",
            "oasis_protecteur", "bastion_pyrite", "umbra_noctis", "palentopia", "fleche_lymerie"
        };

        // Add 11 deterministic named locals per city (10 + 110 = 120 total in catalog)
        std::vector<std::string> usedNames;
        usedNames.reserve(130);
        for (const RomanceableNpcProfile& p : list) usedNames.push_back(p.name);

        for (std::size_t cIdx = 0; cIdx < allCities.size(); ++cIdx)
        {
            const std::string cityId = allCities[cIdx];
            for (int slot = 1; slot <= 11; ++slot)
            {
                const std::string npcId = "local_" + cityId + "_" + std::to_string(slot);
                std::uint32_t seed = stableHash("dinotofu_romance_catalog:" + npcId);
                RomanceableNpcProfile prof = generateDeterministicNpc(npcId, cityId, seed, false);

                // Avoid duplicate full names across the 120 catalog entries
                int salt = 1;
                while (std::find(usedNames.begin(), usedNames.end(), prof.name) != usedNames.end() && salt < 32)
                {
                    seed = stableHash("dinotofu_romance_catalog:" + npcId + "#" + std::to_string(salt));
                    prof = generateDeterministicNpc(npcId, cityId, seed, false);
                    ++salt;
                }
                usedNames.push_back(prof.name);
                list.push_back(std::move(prof));
            }
        }
        return list;
    }();
    return profiles;
}

const RomanceableNpcProfile* HomeLifeAndRomanceSystem::findById(const std::string& npcId)
{
    for (const RomanceableNpcProfile& p : catalog())
    {
        if (p.id == npcId) return &p;
    }
    return nullptr;
}

const RomanceableNpcProfile* HomeLifeAndRomanceSystem::findByName(const std::string& npcName)
{
    const std::string low = TextUtils::toLowerUtf8(npcName);
    for (const RomanceableNpcProfile& p : catalog())
    {
        if (TextUtils::toLowerUtf8(p.name) == low) return &p;
    }
    return nullptr;
}

bool HomeLifeAndRomanceSystem::isProceduralNpcId(const std::string& npcId)
{
    return npcId.rfind("proc_npc_", 0) == 0;
}

bool HomeLifeAndRomanceSystem::buildProceduralProfileFromId(const std::string& npcId, RomanceableNpcProfile& outProfile)
{
    if (!isProceduralNpcId(npcId)) return false;
    const std::string tail = npcId.substr(9); // after "proc_npc_"
    const std::size_t sep = tail.rfind('_');
    if (sep == std::string::npos || sep == 0 || sep + 1 >= tail.size()) return false;
    const std::string cityId = tail.substr(0, sep);
    const std::uint32_t seed = stableHash("dinotofu_procedural_npc:" + npcId);
    outProfile = generateDeterministicNpc(npcId, cityId, seed, true);
    return true;
}

bool HomeLifeAndRomanceSystem::resolveProfile(const std::string& npcId, RomanceableNpcProfile& outProfile)
{
    if (const RomanceableNpcProfile* predefined = findById(npcId))
    {
        outProfile = *predefined;
        return true;
    }
    return buildProceduralProfileFromId(npcId, outProfile);
}

std::vector<RomanceableNpcProfile> HomeLifeAndRomanceSystem::npcsInCity(const std::string& cityId)
{
    std::vector<RomanceableNpcProfile> result;
    for (const RomanceableNpcProfile& p : catalog())
    {
        if (p.cityId == cityId) result.push_back(p);
    }
    if (result.empty())
    {
        for (const RomanceableNpcProfile& p : catalog())
        {
            if (p.cityId == "valebrume") result.push_back(p);
        }
    }
    return result;
}

std::vector<RomanceableNpcProfile> HomeLifeAndRomanceSystem::discoveredProceduralNpcsInCity(
    const Player& player,
    const std::string& cityId
)
{
    std::vector<RomanceableNpcProfile> result;
    for (const PlayerJournalRecord& rec : player.getCanonicalJournalRecords())
    {
        if (rec.category != "rencontres_romantiques_proc" || rec.count <= 0) continue;
        RomanceableNpcProfile prof;
        if (buildProceduralProfileFromId(rec.key, prof) && prof.cityId == cityId)
        {
            result.push_back(std::move(prof));
        }
    }
    return result;
}

std::vector<RomanceableNpcProfile> HomeLifeAndRomanceSystem::allAccessibleNpcsInCity(
    const Player& player,
    const std::string& cityId
)
{
    std::vector<RomanceableNpcProfile> result = npcsInCity(cityId);
    const std::vector<RomanceableNpcProfile> proc = discoveredProceduralNpcsInCity(player, cityId);
    result.insert(result.end(), proc.begin(), proc.end());
    const std::vector<RomanceableNpcProfile> echoes = AccountCharacterEchoSystem::socialEchoNpcsFor(player);
    result.insert(result.end(), echoes.begin(), echoes.end());
    return result;
}

bool HomeLifeAndRomanceSystem::meetNewProceduralNpc(
    Player& player,
    const std::string& cityId,
    RomanceableNpcProfile& outProfile,
    std::vector<std::string>& outLines
)
{
    const std::string effectiveCity = cityId.empty() ? "valebrume" : cityId;
    const int nextSeq = std::max(0, recordCount(player, "rencontres_romantiques_seq", effectiveCity)) + 1;
    player.recordCanonicalEvent("rencontres_romantiques_seq", effectiveCity, "Séquence de rencontres locales", 1);

    const std::string npcId = "proc_npc_" + effectiveCity + "_" + std::to_string(nextSeq);
    if (!buildProceduralProfileFromId(npcId, outProfile))
    {
        return false;
    }

    player.recordCanonicalEvent(
        "rencontres_romantiques_proc",
        npcId,
        "name=" + outProfile.name + " | job=" + outProfile.profession,
        1
    );

    outLines.push_back("Au détour d'une place animée, tu fais la connaissance de " + outProfile.name + ".");
    outLines.push_back("Origine : " + characterRaceToText(outProfile.race) + " (" + genderLabel(outProfile.gender) + ") | Métier : " + outProfile.profession + ".");
    outLines.push_back(outProfile.personalityLine);
    outLines.push_back("Cette personne reste désormais accessible dans ta liste de rencontres locales.");
    return true;
}

std::string HomeLifeAndRomanceSystem::genderLabel(NpcGenderPresentation gender)
{
    switch (gender)
    {
        case NpcGenderPresentation::Female: return "Femme";
        case NpcGenderPresentation::Male: return "Homme";
        case NpcGenderPresentation::NonBinary: return "Non-binaire";
    }
    return "Non précisé";
}

std::string HomeLifeAndRomanceSystem::orientationLabel(NpcRomanticOrientation orientation)
{
    switch (orientation)
    {
        case NpcRomanticOrientation::Heterosexual: return "Hétérosexuel(le)";
        case NpcRomanticOrientation::Homosexual: return "Homosexuel(le)";
        case NpcRomanticOrientation::Bisexual: return "Bisexuel(le)";
        case NpcRomanticOrientation::Pansexual: return "Pansexuel(le) / ouvert(e) sans critère de genre";
    }
    return "Inconnue";
}

std::string HomeLifeAndRomanceSystem::racialPolicyLabel(NpcRacialPreferencePolicy policy)
{
    switch (policy)
    {
        case NpcRacialPreferencePolicy::OpenToAll: return "Ouvert(e) à tous les peuples";
        case NpcRacialPreferencePolicy::SameRaceOnly: return "Uniquement son propre peuple";
        case NpcRacialPreferencePolicy::KindredOnly: return "Peuples proches uniquement";
        case NpcRacialPreferencePolicy::DislikesSpecificRaces: return "Préjugés envers certains peuples";
    }
    return "Inconnue";
}

NpcRomanticOrientation HomeLifeAndRomanceSystem::inferOrientationForName(const std::string& name, NpcGenderPresentation gender)
{
    if (gender == NpcGenderPresentation::NonBinary)
    {
        return NpcRomanticOrientation::Pansexual;
    }
    const std::uint32_t bucket = stableHash(name + ":romantic_orientation") % 100u;
    if (bucket < 72u) return NpcRomanticOrientation::Heterosexual;
    if (bucket < 82u) return NpcRomanticOrientation::Homosexual;
    if (bucket < 94u) return NpcRomanticOrientation::Bisexual;
    return NpcRomanticOrientation::Pansexual;
}

bool HomeLifeAndRomanceSystem::isRaciallyCompatible(
    const Player& player,
    const RomanceableNpcProfile& npc,
    std::string& rpExplanation
)
{
    const CharacterRace playerRace = player.getRace();
    if (npc.racialPolicy == NpcRacialPreferencePolicy::OpenToAll)
    {
        rpExplanation = npc.name + " ne s'arrête pas aux origines ni à la lignée.";
        return true;
    }

    if (npc.racialPolicy == NpcRacialPreferencePolicy::SameRaceOnly)
    {
        if (playerRace == npc.race)
        {
            rpExplanation = npc.name + " se sent immédiatement en confiance avec quelqu'un de son propre peuple ("
                + characterRaceToText(npc.race) + ").";
            return true;
        }
        rpExplanation = npc.name + " te confie franchement qu'il/elle n'envisage de fonder un foyer qu'avec quelqu'un de son propre peuple ("
            + characterRaceToText(npc.race) + ").";
        return false;
    }

    if (npc.racialPolicy == NpcRacialPreferencePolicy::KindredOnly)
    {
        if (raceKindredGroup(playerRace) == raceKindredGroup(npc.race))
        {
            rpExplanation = npc.name + " trouve vos origines proches et naturelles à accorder.";
            return true;
        }
        rpExplanation = npc.name + " garde de la sympathie pour toi, mais juge vos peuples trop éloignés pour envisager une union durable.";
        return false;
    }

    // DislikesSpecificRaces
    if (std::find(npc.dislikedRaces.begin(), npc.dislikedRaces.end(), playerRace) != npc.dislikedRaces.end())
    {
        rpExplanation = npc.name + " laisse paraître une méfiance tenace héritée de vieux conflits envers les "
            + characterRaceToText(playerRace) + " et refuse toute relation amoureuse.";
        return false;
    }

    rpExplanation = npc.name + " n'a aucune rancœur envers ton peuple (" + characterRaceToText(playerRace) + ").";
    return true;
}

bool HomeLifeAndRomanceSystem::isRomanticallyCompatible(
    const Player& player,
    const RomanceableNpcProfile& npc,
    std::string& rpExplanation
)
{
    // 0. Check NPC minimum level expectation (some seasoned residents expect a proven adventurer)
    if (npc.minPlayerLevel > 0 && player.getLevel() < npc.minPlayerLevel)
    {
        rpExplanation = npc.name + " apprécie ton enthousiasme, mais cherche quelqu'un de déjà plus aguerri (niveau "
            + std::to_string(npc.minPlayerLevel) + " minimum requis ; ton niveau : " + std::to_string(player.getLevel()) + ").";
        return false;
    }

    // 1. Check racial preference / prejudice condition first
    std::string racialRp;
    if (!isRaciallyCompatible(player, npc, racialRp))
    {
        rpExplanation = racialRp;
        return false;
    }

    // 2. Check romantic orientation against player visual presentation
    const PlayerGenderKind pg = resolvePlayerGender(player);
    if (npc.orientation == NpcRomanticOrientation::Pansexual)
    {
        rpExplanation = npc.name + " s'attache à la personne avant tout, sans barrière de genre.";
        return true;
    }
    if (npc.orientation == NpcRomanticOrientation::Bisexual)
    {
        if (pg == PlayerGenderKind::Female || pg == PlayerGenderKind::Male || pg == PlayerGenderKind::NonBinary)
        {
            rpExplanation = npc.name + " ressent une vraie attirance réciproque.";
            return true;
        }
        rpExplanation = npc.name + " apprécie beaucoup ta compagnie, même si ta présentation reste encore très secrète.";
        return true;
    }
    if (npc.orientation == NpcRomanticOrientation::Heterosexual)
    {
        const bool ok = (npc.gender == NpcGenderPresentation::Female && pg == PlayerGenderKind::Male)
            || (npc.gender == NpcGenderPresentation::Male && pg == PlayerGenderKind::Female);
        if (ok)
        {
            rpExplanation = npc.name + " répond sincèrement à ton rapprochement.";
            return true;
        }
        rpExplanation = npc.name + " te répond avec tact qu'il/elle tient beaucoup à votre amitié, mais n'est pas attiré(e) romantiquement dans ce sens.";
        return false;
    }
    // Homosexual
    const bool ok = (npc.gender == NpcGenderPresentation::Female && pg == PlayerGenderKind::Female)
        || (npc.gender == NpcGenderPresentation::Male && pg == PlayerGenderKind::Male);
    if (ok)
    {
        rpExplanation = npc.name + " répond sincèrement à ton rapprochement.";
        return true;
    }
    rpExplanation = npc.name + " te confie doucement qu'il/elle te considère comme un(e) ami(e) précieux(se), sans attirance amoureuse réciproque.";
    return false;
}

int HomeLifeAndRomanceSystem::affinityWith(const Player& player, const std::string& npcId)
{
    return std::max(0, recordCount(player, "affinite_pnj_foyer", npcId));
}

bool HomeLifeAndRomanceSystem::hasDiscoveredRomanticCompatibility(const Player& player, const std::string& npcId)
{
    return recordCount(player, "affinite_orientation_connue", npcId) > 0;
}

bool HomeLifeAndRomanceSystem::spendTimeWithNpc(
    Player& player,
    const std::string& npcId,
    std::vector<std::string>& outLines,
    std::string& reason
)
{
    RomanceableNpcProfile npc;
    if (!resolveProfile(npcId, npc)
        && !AccountCharacterEchoSystem::buildRomanceProfileForEcho(player, npcId, npc))
    {
        reason = "PNJ introuvable.";
        return false;
    }
    const std::string dayKey = npcId + "_day_" + std::to_string(player.getWorldDaysElapsed());
    if (recordCount(player, "affinite_pnj_jour", dayKey) > 0)
    {
        reason = "Tu as déjà passé du temps avec " + npc.name + " aujourd'hui.";
        return false;
    }

    player.recordCanonicalEvent("affinite_pnj_jour", dayKey, "Moment partagé avec " + npc.name, 1);
    player.recordCanonicalEvent("affinite_pnj_foyer", npcId, "Proximité avec " + npc.name, 1);
    ActionMasterySystem::recordPractice(player, ActionMasteryKind::CrowdDiplomacy, 1);
    const int aff = affinityWith(player, npcId);

    outLines.push_back("Tu partages un vrai moment avec " + npc.name + " (" + characterRaceToText(npc.race) + ", " + npc.profession + ").");
    outLines.push_back(npc.personalityLine);
    outLines.push_back("Proximité actuelle : " + std::to_string(aff) + "/" + std::to_string(RequiredAffinityForProposal) + ".");

    if (AccountCharacterEchoSystem::isAccountEchoNpcId(npcId) && aff >= 2
        && AdventurerRecruitPoolSystem::canEnableRomanceSearch(player)
        && AdventurerRecruitPoolSystem::romanceSearchMode(player) == RomanceSearchMode::Open)
    {
        player.recordCanonicalEvent("echo_compte_romance", npcId, "Romance avec un écho du compte (" + npc.name + ")", 1);
    }

    // Non-omniscient discovery: both romantic orientation and racial stance emerge naturally around affinity 2+.
    if (aff >= 2 && !hasDiscoveredRomanticCompatibility(player, npcId))
    {
        if (!AdventurerRecruitPoolSystem::canEnableRomanceSearch(player))
        {
            outLines.push_back("Votre lien reste amical pour le moment (la recherche de couple se débloque à partir du niveau "
                + std::to_string(MinLevelForFlirt) + ").");
        }
        else if (AdventurerRecruitPoolSystem::romanceSearchMode(player) == RomanceSearchMode::Closed
            && !AdventurerRecruitPoolSystem::isStubbornSolicitor(npcId))
        {
            outLines.push_back(npc.name + " respecte que tu ne cherches pas de relation amoureuse : l'échange reste sincèrement amical.");
        }
        else
        {
            std::string rpCompat;
            const bool compat = isRomanticallyCompatible(player, npc, rpCompat);
            player.recordCanonicalEvent(
                "affinite_orientation_connue",
                npcId,
                compat ? "compatible=1" : "compatible=0",
                1
            );
            if (AdventurerRecruitPoolSystem::romanceSearchMode(player) == RomanceSearchMode::Closed)
            {
                player.grantTitle("Tête de mule");
                outLines.push_back(npc.name + " sait pourtant que tu dis ne chercher personne, mais tente quand même sa chance avec aplomb :");
            }
            if (!compat)
            {
                std::string racialRp;
                const bool levelBlocked = npc.minPlayerLevel > 0 && player.getLevel() < npc.minPlayerLevel;
                if (levelBlocked)
                {
                    player.grantTitle("CV classé sans suite. Reviens quand tu auras plus d'auras");
                    player.recordCanonicalEvent("refus_niveau_pnj", npcId, "Refus niveau insuffisant", 1);
                }
                else if (!isRaciallyCompatible(player, npc, racialRp))
                {
                    player.grantTitle("Les vieux préjugés ont la vie dure");
                }
                else if (!levelBlocked)
                {
                    player.grantTitle("Juste amis... vraiment");
                }
            }
            outLines.push_back("Au fil de la discussion, la nature de votre lien se précise : " + rpCompat);
        }
    }

    if (const PlayerJournalRecord* orient = findRecord(player, "affinite_orientation_connue", npcId))
    {
        if (orient->label.find("compatible=0") != std::string::npos && affinityWith(player, npcId) >= 25)
        {
            player.grantTitle("On peut rester amis");
        }
    }

    reason = "Moment partagé avec " + npc.name + ".";
    return true;
}

RingQuestStatus HomeLifeAndRomanceSystem::ringQuestStatus(const Player& player)
{
    RingQuestStatus st;
    if (!player.getHomeState().npcSpouseName.empty())
    {
        st.stage = RingQuestStage::Completed;
        st.targetNpcName = player.getHomeState().npcSpouseName;
        if (const RomanceableNpcProfile* p = findByName(st.targetNpcName))
        {
            st.targetNpcId = p->id;
        }
        else if (const PlayerJournalRecord* start = findRecord(player, "quete_bague_lien", "started"))
        {
            st.targetNpcId = stringField(start->label, "npc_id", "");
        }
        st.blessed = recordCount(player, "quete_bague_lien", "blessed") > closedRingQuestCycles(player);
        return st;
    }

    const int closedCycles = closedRingQuestCycles(player);
    const PlayerJournalRecord* start = findRecord(player, "quete_bague_lien", "started");
    if (start == nullptr || start->count <= closedCycles) return st;

    st.targetNpcId = stringField(start->label, "npc_id", "");
    st.targetNpcName = stringField(start->label, "npc_name", "Compagnon");
    st.blessed = recordCount(player, "quete_bague_lien", "blessed") > closedCycles;

    if (recordCount(player, "quete_bague_lien", "forged") > closedCycles)
    {
        st.stage = st.blessed ? RingQuestStage::RingBlessed : RingQuestStage::RingForged;
    }
    else
    {
        st.stage = RingQuestStage::GatheringMaterials;
    }
    return st;
}

bool HomeLifeAndRomanceSystem::startRingQuest(
    Player& player,
    const std::string& npcId,
    std::vector<std::string>& outLines,
    std::string& reason
)
{
    if (!player.getHomeState().npcSpouseName.empty())
    {
        reason = "Tu es déjà marié(e) à " + player.getHomeState().npcSpouseName + ".";
        return false;
    }
    if (ringQuestStatus(player).stage != RingQuestStage::NotStarted)
    {
        reason = "Une quête de la Bague de Lien est déjà en cours.";
        return false;
    }
    RomanceableNpcProfile npc;
    if (!resolveProfile(npcId, npc)
        && !AccountCharacterEchoSystem::buildRomanceProfileForEcho(player, npcId, npc))
    {
        reason = "PNJ introuvable.";
        return false;
    }
    if (AccountCharacterEchoSystem::isAccountEchoNpcId(npcId))
    {
        player.recordCanonicalEvent("echo_compte_romance", npcId, "Bague de Lien avec un écho du compte (" + npc.name + ")", 1);
    }
    if (player.getLevel() < MinLevelForMarriage)
    {
        player.grantTitle("Le niveau, ça sert à quoi ?");
        reason = "Il est encore un peu tôt pour franchir ce cap ensemble (niveau "
            + std::to_string(MinLevelForMarriage) + " requis ; niveau actuel : " + std::to_string(player.getLevel()) + ").";
        return false;
    }
    if (affinityWith(player, npcId) < RequiredAffinityForProposal)
    {
        reason = "Construis d'abord une vraie relation avec " + npc.name
            + " (" + std::to_string(affinityWith(player, npcId)) + "/" + std::to_string(RequiredAffinityForProposal) + ").";
        return false;
    }
    std::string rpCompat;
    if (!isRomanticallyCompatible(player, npc, rpCompat))
    {
        player.recordCanonicalEvent("affinite_orientation_connue", npcId, "compatible=0", 1);
        std::string racialRp;
        const bool levelBlocked = npc.minPlayerLevel > 0 && player.getLevel() < npc.minPlayerLevel;
        if (levelBlocked)
        {
            player.grantTitle("CV classé sans suite. Reviens quand tu auras plus d'auras");
            player.recordCanonicalEvent("refus_niveau_pnj", npcId, "Refus niveau insuffisant", 1);
        }
        else if (!isRaciallyCompatible(player, npc, racialRp))
        {
            player.grantTitle("Les vieux préjugés ont la vie dure");
        }
        else if (!levelBlocked)
        {
            player.grantTitle("Juste amis... vraiment");
        }
        outLines.push_back(rpCompat);
        reason = npc.name + " ne peut pas répondre à une demande romantique pour l'instant.";
        return false;
    }

    player.recordCanonicalEvent("affinite_orientation_connue", npcId, "compatible=1", 1);
    if (recordCount(player, "refus_niveau_pnj", npcId) > 0)
    {
        player.grantTitle("Qui c'est le bleu maintenant ?");
    }
    player.recordCanonicalEvent(
        "quete_bague_lien",
        "started",
        "npc_id=" + npc.id + " | npc_name=" + npc.name,
        1
    );
    outLines.push_back("Quête lancée : La Bague de Lien pour " + npc.name + " (" + characterRaceToText(npc.race) + ").");
    outLines.push_back("Étape 1 — Rassembler les composants : Fragments de métal x6, Poussière arcanique x2, Argile séchée x4 et " + std::to_string(RingCraftingCostCopper) + " PC.");
    outLines.push_back("Étape 2 — Faire forger et sertir la bague.");
    outLines.push_back("Étape 3 (facultative) — Faire bénir la bague à l'église avant ta demande.");
    if (!player.getHomeState().owned)
    {
        outLines.push_back("Note : tu peux préparer la bague dès maintenant ; il faudra posséder une maison principale pour emménager ensemble au moment de la demande.");
    }
    reason = "Quête de la Bague de Lien démarrée pour " + npc.name + ".";
    return true;
}

bool HomeLifeAndRomanceSystem::forgeRingOfBond(
    Player& player,
    std::vector<std::string>& outLines,
    std::string& reason
)
{
    const RingQuestStatus st = ringQuestStatus(player);
    if (st.stage != RingQuestStage::GatheringMaterials)
    {
        reason = "Aucune bague de lien en attente de forge.";
        return false;
    }
    if (player.getInventory().countMaterialById("rusted_metal_fragment") < 6
        || player.getInventory().countMaterialById("arcane_dust") < 2
        || player.getInventory().countMaterialById("sun_dried_clay") < 4)
    {
        reason = "Matériaux manquants : Fragments de métal x6, Poussière arcanique x2 et Argile rouge séchée x4 requis.";
        return false;
    }
    if (player.getInventory().getTotalCopper() < RingCraftingCostCopper
        || !player.getInventory().spendCopper(RingCraftingCostCopper))
    {
        reason = "Fonds insuffisants (" + std::to_string(RingCraftingCostCopper) + " PC requis pour le sertissage).";
        return false;
    }
    player.getInventory().removeMaterialQuantityById("rusted_metal_fragment", 6);
    player.getInventory().removeMaterialQuantityById("arcane_dust", 2);
    player.getInventory().removeMaterialQuantityById("sun_dried_clay", 4);
    player.recordCanonicalEvent("quete_bague_lien", "forged", "Bague de Lien sertie pour " + st.targetNpcName, 1);
    if (!player.getHomeState().owned)
    {
        player.grantTitle("On a la bague, manque les murs");
    }

    outLines.push_back("L'artisan sertit une Bague de Lien sobre et unique, gravée pour " + st.targetNpcName + ".");
    outLines.push_back("Tu peux maintenant faire bénir la bague (facultatif) ou présenter ta demande dès que votre maison est prête.");
    reason = "Bague de Lien forgée !";
    return true;
}

bool HomeLifeAndRomanceSystem::blessRingOfBond(
    Player& player,
    std::vector<std::string>& outLines,
    std::string& reason
)
{
    const RingQuestStatus st = ringQuestStatus(player);
    if (st.stage != RingQuestStage::RingForged)
    {
        reason = "Il faut d'abord forger la Bague de Lien (et ne pas l'avoir déjà bénie).";
        return false;
    }
    if (player.getInventory().countMaterialById("sanctuary_candle") >= 1)
    {
        player.getInventory().removeMaterialQuantityById("sanctuary_candle", 1);
        outLines.push_back("Un cierge de veille accompagne la bénédiction sobre de la Bague de Lien.");
    }
    else if (player.getInventory().getTotalCopper() >= RingBlessingCostCopper
        && player.getInventory().spendCopper(RingBlessingCostCopper))
    {
        outLines.push_back("Offrande de " + std::to_string(RingBlessingCostCopper) + " PC : l'église prononce une bénédiction calme sur la bague.");
    }
    else
    {
        reason = "Prévois 1 Cierge de veille ou " + std::to_string(RingBlessingCostCopper) + " PC pour la bénédiction (étape facultative).";
        return false;
    }

    player.recordCanonicalEvent("quete_bague_lien", "blessed", "Bague de Lien bénie", 1);
    reason = "Bague de Lien bénie !";
    return true;
}

bool HomeLifeAndRomanceSystem::completeMarriageProposal(
    Player& player,
    std::vector<std::string>& outLines,
    std::string& reason
)
{
    const RingQuestStatus st = ringQuestStatus(player);
    if (st.stage != RingQuestStage::RingForged && st.stage != RingQuestStage::RingBlessed)
    {
        reason = "Il faut d'abord terminer la forge de la Bague de Lien.";
        return false;
    }
    if (player.getLevel() < MinLevelForMarriage)
    {
        reason = "Il faut atteindre le niveau " + std::to_string(MinLevelForMarriage) + " pour officialiser un mariage et accueillir un conjoint au foyer.";
        return false;
    }
    if (!player.getHomeState().owned)
    {
        reason = "Tu dois d'abord acheter ou louer une maison principale pour que " + st.targetNpcName + " puisse emménager avec toi.";
        return false;
    }
    if (!PlayerHomeSystem::registerNpcSpouse(player, st.targetNpcName, true))
    {
        reason = "Impossible d'enregistrer le mariage (maison requise ou conjoint déjà présent).";
        return false;
    }
    player.recordCanonicalEvent("foyer_revenus_clock", "last_check", "Horloge des revenus du foyer initialisée", 1);
    player.recordCanonicalEvent(
        "quete_bague_lien",
        "spouse_id",
        "npc_id=" + st.targetNpcId + " | npc_name=" + st.targetNpcName + " | level=" + std::to_string(player.getLevel()),
        1
    );
    player.grantTitle("Un anneau pour les unir");
    if (st.blessed)
    {
        player.grantTitle("Avec l'aval du clocher");
    }
    if (closedRingQuestCycles(player) > 0)
    {
        player.grantTitle("Jamais deux sans... deux");
    }
    RomanceableNpcProfile spouseProf;
    if (resolveProfile(st.targetNpcId, spouseProf)
        || AccountCharacterEchoSystem::buildRomanceProfileForEcho(player, st.targetNpcId, spouseProf))
    {
        if (AccountCharacterEchoSystem::isAccountEchoNpcId(st.targetNpcId))
        {
            player.recordCanonicalEvent("echo_compte_romance", st.targetNpcId, "Mariage avec un écho du compte (" + st.targetNpcName + ")", 1);
        }
        if (spouseProf.procedural)
        {
            player.grantTitle("L'amour au coin de la rue");
        }
        if (spouseProf.race != player.getRace())
        {
            player.grantTitle("Union au-delà des lignées");
        }
    }
    outLines.push_back(st.targetNpcName + " accepte ta Bague de Lien" + std::string(st.blessed ? " bénie" : "") + " !");
    outLines.push_back(st.targetNpcName + " emménage dans ta maison principale et continue son activité quotidienne.");
    outLines.push_back("Vie de foyer débloquée : 1 repas maison par jour et petits revenus d'activité cumulés dans le coffre domestique (plafonnés, sans usine à bonus).");
    reason = "Mariage célébré avec " + st.targetNpcName + " !";
    return true;
}

bool HomeLifeAndRomanceSystem::divorceSpouse(
    Player& player,
    std::vector<std::string>& outLines,
    std::string& reason
)
{
    PlayerHomeState& home = player.getMutableHomeState();
    if (home.npcSpouseName.empty())
    {
        reason = "Tu n'as actuellement aucun conjoint PNJ au foyer.";
        return false;
    }

    const std::string formerSpouse = home.npcSpouseName;
    home.npcSpouseName.clear();
    // Close current Ring Quest cycle so the player can cleanly court and marry again later if desired.
    player.recordCanonicalEvent("quete_bague_lien", "cycle_closed", "Cycle clos après séparation avec " + formerSpouse, 1);
    // Align blessed count if the dissolved marriage had not been blessed, keeping counts synchronized for future quests.
    const int closedNow = closedRingQuestCycles(player);
    if (recordCount(player, "quete_bague_lien", "blessed") < closedNow)
    {
        player.recordCanonicalEvent("quete_bague_lien", "blessed", "Alignement de cycle après séparation", 1);
    }
    player.recordHistoricalEvent(
        "rupture_foyer",
        formerSpouse,
        "Séparation volontaire d'avec " + formerSpouse + " ; le foyer redevient libre.",
        true
    );
    player.grantTitle("Retour sur le marché");

    outLines.push_back("Après une discussion grave et posée, vos chemins se séparent d'avec " + formerSpouse + ".");
    outLines.push_back(formerSpouse + " rassemble ses affaires et quitte la maison principale.");
    outLines.push_back("Ta maison reste à toi, et tu pourras un jour rebâtir une nouvelle histoire si tu le souhaites.");
    reason = "Séparation enregistrée avec " + formerSpouse + ".";
    return true;
}

std::string HomeLifeAndRomanceSystem::buildSpouseMourningEpilogue(const Player& deceasedPlayer)
{
    const PlayerHomeState& home = deceasedPlayer.getHomeState();
    if (home.npcSpouseName.empty())
    {
        return "";
    }
    return "Au foyer de " + (home.cityId.empty() ? "la ville" : home.cityId) + ", "
        + home.npcSpouseName + " laisse une chaise vide près de l'âtre et conserve la Bague de Lien en mémoire de "
        + deceasedPlayer.getName() + ".";
}

std::string HomeLifeAndRomanceSystem::closestAllyResident(const Player& player)
{
    const PlayerJournalRecord* rec = findRecord(player, "foyer_coloc_allie", "active");
    const int removed = recordCount(player, "foyer_coloc_allie", "removed");
    if (rec == nullptr || rec->count <= removed) return "";
    return stringField(rec->label, "name", "");
}

bool HomeLifeAndRomanceSystem::setClosestAllyResident(Player& player, const std::string& recruitName, std::string& reason)
{
    if (!player.getHomeState().owned)
    {
        reason = "Tu dois d'abord posséder une maison principale.";
        return false;
    }
    if (recruitName.empty())
    {
        reason = "Nom d'allié invalide.";
        return false;
    }
    const std::vector<std::string> eligible = ClanHeadquartersSystem::eligibleRecruitNames(player);
    if (std::find(eligible.begin(), eligible.end(), recruitName) == eligible.end())
    {
        reason = recruitName + " doit être une vraie recrue engagée pour partager ton foyer.";
        return false;
    }
    const std::string current = closestAllyResident(player);
    if (!current.empty())
    {
        reason = current + " occupe déjà la seule place d'allié proche du foyer (cohabitation bornée).";
        return false;
    }
    player.recordCanonicalEvent("foyer_coloc_allie", "active", "name=" + recruitName, 1);
    reason = recruitName + " s'installe comme allié le plus proche dans ta maison principale.";
    return true;
}

bool HomeLifeAndRomanceSystem::removeClosestAllyResident(Player& player, std::string& reason)
{
    const std::string current = closestAllyResident(player);
    if (current.empty())
    {
        reason = "Aucun allié proche ne réside actuellement dans ta maison.";
        return false;
    }
    player.recordCanonicalEvent("foyer_coloc_allie", "removed", "name=" + current, 1);
    reason = current + " libère la chambre d'allié du foyer sans aucune baisse de relation.";
    return true;
}

std::string HomeLifeAndRomanceSystem::invitedPlayerGuest(const Player& player)
{
    const PlayerJournalRecord* rec = findRecord(player, "foyer_invite_joueur", "active");
    if (rec == nullptr || rec->count <= 0) return "";
    return stringField(rec->label, "guest", "");
}

bool HomeLifeAndRomanceSystem::invitePlayerGuest(
    Player& player,
    const std::string& guestPlayerId,
    int sharedMissionsCompleted,
    std::string& reason
)
{
    if (!player.getHomeState().owned)
    {
        reason = "Il faut posséder une maison principale pour inviter un autre joueur.";
        return false;
    }
    if (guestPlayerId.empty())
    {
        reason = "Identifiant de joueur invalide.";
        return false;
    }
    if (sharedMissionsCompleted < RequiredSharedMissionsForPlayerGuest)
    {
        reason = "Un joueur invité ne peut résider au foyer qu'après au moins "
            + std::to_string(RequiredSharedMissionsForPlayerGuest) + " missions partagées ("
            + std::to_string(sharedMissionsCompleted) + "/" + std::to_string(RequiredSharedMissionsForPlayerGuest) + ").";
        return false;
    }
    player.recordCanonicalEvent("foyer_invite_joueur", "active", "guest=" + guestPlayerId, 1);
    reason = guestPlayerId + " est désormais accueilli(e) comme invité(e) de confiance au foyer.";
    return true;
}

bool HomeLifeAndRomanceSystem::takeHomeCookedMeal(Player& player, int& healedHp, std::string& reason)
{
    healedHp = 0;
    const PlayerHomeState& home = player.getHomeState();
    if (!home.owned || home.npcSpouseName.empty())
    {
        reason = "Un repas maison quotidien demande un conjoint résidant au foyer.";
        return false;
    }
    if (player.getCurrentCityId() != home.cityId)
    {
        reason = "Tu dois être dans la ville de ta maison principale.";
        return false;
    }
    if (!PlayerHomeSystem::servicesActive(player, player.getWorldDaysElapsed()))
    {
        reason = "Les services du foyer sont suspendus tant que le loyer n'est pas réglé.";
        return false;
    }
    const std::string dayKey = "day_" + std::to_string(player.getWorldDaysElapsed());
    if (recordCount(player, "foyer_repas_maison", dayKey) > 0)
    {
        reason = "Tu as déjà partagé le repas maison aujourd'hui.";
        return false;
    }

    const int missing = std::max(0, player.getMaxHp() - player.getHp());
    healedHp = std::min(missing, std::max(6, player.getMaxHp() * 20 / 100));
    if (healedHp > 0) player.heal(healedHp);
    player.recordCanonicalEvent("foyer_repas_maison", dayKey, "Repas maison préparé par " + home.npcSpouseName, 1);
    const int totalMeals = player.getCanonicalJournalCategoryTotal("foyer_repas_maison");
    if ((player.getWorldDaysElapsed() + totalMeals) % 7 == 0)
    {
        player.grantTitle("Le dîner a encore brûlé");
        reason = "Tu as voulu aider en cuisine et le gratin a légèrement cramé sur les bords... mais "
            + home.npcSpouseName + " en rit et sauve le repas avec du pain chaud et du fromage"
            + (healedHp > 0 ? (" (+" + std::to_string(healedHp) + " PV, aucune pénalité).") : " (aucune pénalité, bon moment au foyer).");
        return true;
    }
    reason = home.npcSpouseName + " t'a préparé un vrai repas chaud"
        + (healedHp > 0 ? (" (+" + std::to_string(healedHp) + " PV, aucun buff de combat artificiel).") : " (tu étais déjà en forme, bon moment au foyer).");
    return true;
}

HomeDomesticIncomeReport HomeLifeAndRomanceSystem::refreshHouseholdIncome(Player& player)
{
    HomeDomesticIncomeReport rep;
    rep.capCopper = HouseholdChestCapCopper;
    const PlayerHomeState& home = player.getHomeState();
    if (!home.owned || home.npcSpouseName.empty()) return rep;

    const PlayerJournalRecord* clock = findRecord(player, "foyer_revenus_clock", "last_check");
    const int today = player.getWorldDaysElapsed();
    if (clock == nullptr)
    {
        player.recordCanonicalEvent("foyer_revenus_clock", "last_check", "Horloge des revenus du foyer initialisée", 1);
    }
    else
    {
        rep.elapsedDays = std::max(0, today - clock->lastDay);
        const int cycles = std::min(6, rep.elapsedDays / 3);
        if (cycles > 0 && PlayerHomeSystem::servicesActive(player, today))
        {
            long long perCycle = 45LL;
            if (const RomanceableNpcProfile* prof = findByName(home.npcSpouseName))
            {
                perCycle = static_cast<long long>(prof->dailyTradeIncomeCopper) * 3LL;
            }
            else if (const PlayerJournalRecord* spRec = findRecord(player, "quete_bague_lien", "spouse_id"))
            {
                RomanceableNpcProfile resolved;
                const std::string spId = stringField(spRec->label, "npc_id", "");
                if (resolveProfile(spId, resolved)
                    || AccountCharacterEchoSystem::buildRomanceProfileForEcho(player, spId, resolved))
                {
                    perCycle = static_cast<long long>(resolved.dailyTradeIncomeCopper) * 3LL;
                }
            }
            const long long deposited = std::max(0, recordCount(player, "foyer_coffre_depots", "funds"));
            const long long withdrawn = std::max(0, recordCount(player, "foyer_coffre_retraits", "funds"));
            const long long currentStored = std::clamp<long long>(deposited - withdrawn, 0, HouseholdChestCapCopper);
            const long long freeCap = std::max<long long>(0, HouseholdChestCapCopper - currentStored);
            rep.newlyGeneratedCopper = std::min(freeCap, perCycle * cycles);
            if (rep.newlyGeneratedCopper > 0)
            {
                player.recordCanonicalEvent("foyer_coffre_depots", "funds", "Part d'activité du conjoint", static_cast<int>(rep.newlyGeneratedCopper));
            }
            player.recordCanonicalEvent("foyer_revenus_clock", "last_check", "Mise à jour des revenus du foyer", 1);
        }
    }

    const long long deposited = std::max(0, recordCount(player, "foyer_coffre_depots", "funds"));
    const long long withdrawn = std::max(0, recordCount(player, "foyer_coffre_retraits", "funds"));
    rep.storedCopper = std::clamp<long long>(deposited - withdrawn, 0, HouseholdChestCapCopper);
    return rep;
}

bool HomeLifeAndRomanceSystem::collectHouseholdIncome(Player& player, long long& collectedCopper, std::string& reason)
{
    collectedCopper = 0;
    const PlayerHomeState& home = player.getHomeState();
    if (!home.owned || home.npcSpouseName.empty())
    {
        reason = "Aucun conjoint n'alimente le coffre domestique pour l'instant.";
        return false;
    }
    if (player.getCurrentCityId() != home.cityId)
    {
        reason = "Tu dois être dans la ville de ta maison principale pour ouvrir le coffre du foyer.";
        return false;
    }
    const HomeDomesticIncomeReport rep = refreshHouseholdIncome(player);
    if (rep.storedCopper <= 0)
    {
        reason = "Le coffre domestique est vide pour le moment (revenus versés tous les 3 jours d'activité du conjoint).";
        return false;
    }
    collectedCopper = rep.storedCopper;
    player.getInventory().earnCopper(collectedCopper);
    player.recordCanonicalEvent("foyer_coffre_retraits", "funds", "Retrait du coffre domestique", static_cast<int>(collectedCopper));
    reason = home.npcSpouseName + " a mis de côté " + std::to_string(collectedCopper) + " PC de son activité dans le coffre du foyer.";
    return true;
}

bool HomeLifeAndRomanceSystem::shareSpouseMoment(
    Player& player,
    SpouseDailyActivity activity,
    std::vector<std::string>& outLines,
    std::string& reason
)
{
    const PlayerHomeState& home = player.getHomeState();
    if (!home.owned || home.npcSpouseName.empty())
    {
        reason = "Aucun conjoint ne partage actuellement ta maison principale.";
        return false;
    }

    const std::string spouse = home.npcSpouseName;
    const std::string ally = closestAllyResident(player);
    const bool hestiaHome = player.getHestiaStoryState().rescued && player.getHestiaStoryState().residence == "player_home";
    const int rollIdx = static_cast<int>(stableHash(
        player.getName() + ":" + spouse + ":" + std::to_string(player.getWorldDaysElapsed())
        + ":" + std::to_string(recordCount(player, "foyer_moments_conjoint", "total"))
        + ":" + std::to_string(static_cast<int>(activity))
    ) % 5u);

    player.recordCanonicalEvent("foyer_moments_conjoint", "total", "Moment partagé avec " + spouse, 1);

    if (activity == SpouseDailyActivity::TalkAboutDay)
    {
        static const std::array<const char*, 5> scenes = {
            " te raconte les petites anecdotes de son métier aujourd'hui, entre clients pressés et habitués du quartier.",
            " pose sa tasse fumante sur la table et écoute tranquillement le récit de ta dernière sortie hors des remparts.",
            " rit doucement en imitant un marchand du marché qui essayait de négocier un demi-cuivre pendant dix minutes.",
            " te confie qu'avoir un vrai port d'attache change tout quand le soir tombe sur la ville.",
            " vérifie avec tendresse si tu n'as pas une nouvelle égratignure cachée sous ton manteau."
        };
        outLines.push_back(spouse + scenes[static_cast<std::size_t>(rollIdx)]);
    }
    else if (activity == SpouseDailyActivity::StrollInCity)
    {
        static const std::array<const char*, 5> scenes = {
            "Vous marchez sans presse le long des étals et des lanternes, sans contrat ni chrono pour une fois.",
            "Deux commerçants du coin vous saluent en souriant : le quartier commence vraiment à vous connaître tous les deux.",
            "Vous partagez une pâtisserie chaude sur un muret en regardant les caravanes entrer par la porte principale.",
            "Une légère brise traverse la place ; vous prenez le temps de flâner par les ruelles calmes loin du panneau de guilde.",
            "En rentrant de balade, vous ramenez quelques herbes aromatiques et un bouquet tout simple pour la table."
        };
        outLines.push_back("Balade en ville avec " + spouse + " :");
        outLines.push_back(scenes[static_cast<std::size_t>(rollIdx)]);
    }
    else if (activity == SpouseDailyActivity::CozyEveningByFire)
    {
        static const std::array<const char*, 5> scenes = {
            "Le feu crépite doucement dans l'âtre. Pour une soirée, les donjons et les monstres semblent à mille lieues d'ici.",
            "Vous refaites le monde autour d'une tisane chaude en riant des débuts chaotiques de ton aventure.",
            "Le silence du soir est doux et complice ; rien à prouver, aucune jauge à surveiller, juste un vrai foyer.",
            "Vous planifiez à voix basse un futur voyage de pure détente — sans aucun boss caché au bout de la route.",
            "Avant d'aller dormir, une petite couverture bien chaude attend déjà près du fauteuil principal."
        };
        outLines.push_back("Soirée au coin du feu avec " + spouse + " :");
        outLines.push_back(scenes[static_cast<std::size_t>(rollIdx)]);
    }
    else
    {
        static const std::array<const char*, 5> scenes = {
            "Vous montez ensemble une nouvelle étagère : elle penche d'un millimètre à gauche, mais vous décidez que ça donne du charme.",
            "Vous réorganisez le coin entrée pour que tes bottes boueuses ne conquièrent pas le reste du salon.",
            "Vous accrochez un petit souvenir de voyage près de la fenêtre : la maison vous ressemble de plus en plus.",
            "Un grand rangement improvisé vous fait retrouver trois pièces de cuivre oubliées derrière un coffre !",
            "Vous installez des coussins neufs et une lanterne plus chaude près de la table commune."
        };
        outLines.push_back("Bricolage & aménagement avec " + spouse + " :");
        outLines.push_back(scenes[static_cast<std::size_t>(rollIdx)]);
    }

    if (hestiaHome && ally.empty())
    {
        outLines.push_back("Clin d'œil du foyer : Hestia passe la tête par la porte pour s'assurer que vous allez bien avant de retourner ranger ses cailloux.");
    }
    else if (hestiaHome && !ally.empty())
    {
        outLines.push_back("Maison au complet : entre " + spouse + ", " + ally + " qui bricole dans un coin et Hestia qui fait goûter ses biscuits, il va vraiment falloir acheter des chaises !");
    }
    else if (!ally.empty())
    {
        outLines.push_back("Clin d'œil du foyer : " + ally + " lève son verre depuis l'autre bout de la pièce avec un sourire complice.");
    }

    reason = "Beau moment partagé au foyer avec " + spouse + ".";
    return true;
}

bool HomeLifeAndRomanceSystem::shareBestFriendMoment(
    Player& player,
    RoommateActivity activity,
    std::vector<std::string>& outLines,
    std::string& reason
)
{
    const std::string ally = closestAllyResident(player);
    if (!player.getHomeState().owned || ally.empty())
    {
        reason = "Aucun allié proche ne réside actuellement en colocation dans ta maison.";
        return false;
    }

    const std::string spouse = player.getHomeState().npcSpouseName;
    const bool hestiaHome = player.getHestiaStoryState().rescued && player.getHestiaStoryState().residence == "player_home";
    const int rollIdx = static_cast<int>(stableHash(
        player.getName() + ":" + ally + ":bestfriend:" + std::to_string(player.getWorldDaysElapsed())
        + ":" + std::to_string(recordCount(player, "foyer_moments_coloc", "total"))
        + ":" + std::to_string(static_cast<int>(activity))
    ) % 5u);

    player.recordCanonicalEvent("foyer_moments_coloc", "total", "Moment partagé avec " + ally, 1);

    if (activity == RoommateActivity::ReminisceBattles)
    {
        static const std::array<const char*, 5> scenes = {
            " refait le film de votre dernier combat en exagérant volontairement la taille du monstre à chaque verre.",
            " éclate de rire en rappelant ce tour où vous avez tous les deux raté la même cible de deux mètres.",
            " lève sa chope : \"Franchement, j'ai vu pas mal de chefs d'escouade, mais je ne changerais pas de binôme.\"",
            " imite la démarche d'un gobelin paniqué devant la table, au grand amusement de la maison.",
            " discute tactique à voix basse : \"La prochaine fois qu'un boss charge, je couvre le flanc droit et tu prends l'ouverture.\""
        };
        outLines.push_back(ally + scenes[static_cast<std::size_t>(rollIdx)]);
    }
    else if (activity == RoommateActivity::MaintainGearTogether)
    {
        static const std::array<const char*, 5> scenes = {
            "Vous sortez pierres à aiguiser, chiffons et huile d'armure autour de la grande table.",
            " vérifie les sangles de ton armure et resserre une boucle qui menaçait de lâcher au prochain donjon.",
            " te montre une astuce de terrain pour éviter que la rouille ne morde les tranchants par temps humide.",
            " polit son équipement à côté du tien en sifflotant un air de garnison.",
            " inspecte les attaches de ton sac : \"Un bon aventurier commence par ne pas perdre ses fioles en courant.\""
        };
        outLines.push_back("Entretien d'équipement avec " + ally + " :");
        outLines.push_back(scenes[static_cast<std::size_t>(rollIdx)]);
        const std::string dayKey = "gear_day_" + std::to_string(player.getWorldDaysElapsed());
        if (recordCount(player, "foyer_moments_coloc", dayKey) == 0)
        {
            player.recordCanonicalEvent("foyer_moments_coloc", dayKey, "Entretien quotidien en coloc", 1);
            ActionMasterySystem::recordPractice(player, ActionMasteryKind::ArtisanEye, 1);
            outLines.push_back("(Pratique organique légère : +1 sur Œil d'artisan aujourd'hui.)");
        }
    }
    else if (activity == RoommateActivity::DiceOrCardGame)
    {
        const std::array<std::string, 5> scenes = {
            "Partie de dés endiablée : " + ally + " sort un bluff tellement mauvais que tu éclates de rire avant même qu'il/elle pose sa main.",
            "Deux parties de cartes serrées d'affilée : tu gagnes la première d'un cheveu, " + ally + " réclame immédiatement la revanche !",
            "Vous pariez symboliquement la corvée de bois du lendemain ; un jet de dé catastrophique te coûte trois bûches.",
            ally + " jure que les dés de la maison sont truqués après avoir fait trois « 1 » naturels en cinq minutes.",
            "Entre deux tours de cartes, vous inventez une variante absurde où le 2 bat le roi « si on fait une tête sérieuse »."
        };
        outLines.push_back(scenes[static_cast<std::size_t>(rollIdx)]);
    }
    else
    {
        const std::array<std::string, 5> scenes = {
            "Débat très sérieux sur qui a encore laissé ses bottes en travers du couloir (vous accusez tous les deux les courants d'air).",
            ally + " te remercie sincèrement pour le toit : \"C'est quand même mieux que de dormir sous la pluie entre deux contrats.\"",
            "Vous établissez un règlement de colocation en trois règles : « 1. On partage le café. 2. Pas de slimes dans le salon. 3. Règle 1 prioritaire. »",
            ally + " a fait le ménage du séjour pendant ton absence et te lance fièrement : \"Regarde, on revoit même la couleur du parquet !\"",
            "Petit moment simple au pas de la porte à regarder la rue s'animer : la vraie camaraderie hors combat."
        };
        outLines.push_back(scenes[static_cast<std::size_t>(rollIdx)]);
    }

    if (hestiaHome)
    {
        outLines.push_back("Hestia arbitre officiellement vos débats avec un sérieux imperturbable (et donne toujours raison à celui qui a des biscuits).");
    }
    if (!spouse.empty())
    {
        outLines.push_back(spouse + " observe vos chamailleries amicales en secouant la tête avec un grand sourire.");
    }

    reason = "Super moment de camaraderie partagé avec " + ally + ".";
    return true;
}
