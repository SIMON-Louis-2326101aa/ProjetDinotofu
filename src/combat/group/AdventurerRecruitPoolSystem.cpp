// EN: AdventurerRecruitPoolSystem.cpp implements 120+ catalog & infinite procedural adventurers with class, racial, and rare gender criteria, plus player romance/team search preferences.
// FR: AdventurerRecruitPoolSystem.cpp implémente 120+ aventuriers prédéfinis et procéduraux infinis avec critères de classe, race et rares biais de genre, ainsi que les réglages couple/équipe.

#include "combat/group/AdventurerRecruitPoolSystem.hpp"

#include "core/CanonicalJournalUtils.hpp"
#include "core/TextUtils.hpp"
#include "entity/Player.hpp"
#include "progression/ActionMasterySystem.hpp"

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

    int raceKindredGroup(CharacterRace race)
    {
        switch (race)
        {
            case CharacterRace::Human:
            case CharacterRace::Halfling:
            case CharacterRace::Aasimar:
            case CharacterRace::SemiHuman:
                return 1;
            case CharacterRace::Elf:
            case CharacterRace::DarkElf:
            case CharacterRace::Fairy:
            case CharacterRace::Kitsune:
                return 2;
            case CharacterRace::Dwarf:
            case CharacterRace::Gnome:
            case CharacterRace::MinerKobold:
            case CharacterRace::ForgeAutomaton:
                return 3;
            case CharacterRace::SemiWolf:
            case CharacterRace::SemiFox:
            case CharacterRace::SemiDog:
            case CharacterRace::SemiCat:
            case CharacterRace::SemiLizard:
            case CharacterRace::SemiBird:
            case CharacterRace::HalfDragon:
                return 4;
            case CharacterRace::Vampire:
            case CharacterRace::Demon:
            case CharacterRace::Tiefling:
            case CharacterRace::ScholarSkeleton:
                return 5;
            case CharacterRace::Orc:
            case CharacterRace::CounterGoblin:
            case CharacterRace::AwakenedSlime:
            default:
                return 6;
        }
    }

    std::vector<CharacterRace> cityAdventurerRacePool(const std::string& cityId)
    {
        if (cityId == "karak_nain")
        {
            return {CharacterRace::Dwarf, CharacterRace::Dwarf, CharacterRace::Gnome, CharacterRace::MinerKobold, CharacterRace::ForgeAutomaton, CharacterRace::Human, CharacterRace::Orc};
        }
        if (cityId == "fleche_lymerie")
        {
            return {CharacterRace::Elf, CharacterRace::Elf, CharacterRace::Fairy, CharacterRace::Kitsune, CharacterRace::Aasimar, CharacterRace::SemiFox, CharacterRace::Human};
        }
        if (cityId == "umbra_noctis")
        {
            return {CharacterRace::DarkElf, CharacterRace::Vampire, CharacterRace::Tiefling, CharacterRace::Demon, CharacterRace::ScholarSkeleton, CharacterRace::SemiCat, CharacterRace::Human};
        }
        if (cityId == "palentopia")
        {
            return {CharacterRace::Human, CharacterRace::ForgeAutomaton, CharacterRace::Gnome, CharacterRace::Aasimar, CharacterRace::AwakenedSlime, CharacterRace::Elf, CharacterRace::HalfDragon};
        }
        if (cityId == "oasis_protecteur")
        {
            return {CharacterRace::Human, CharacterRace::SemiLizard, CharacterRace::SemiBird, CharacterRace::HalfDragon, CharacterRace::SemiCat, CharacterRace::Tiefling, CharacterRace::CounterGoblin};
        }
        if (cityId == "bastion_pyrite")
        {
            return {CharacterRace::Orc, CharacterRace::Dwarf, CharacterRace::Human, CharacterRace::HalfDragon, CharacterRace::SemiWolf, CharacterRace::ForgeAutomaton, CharacterRace::Tiefling};
        }
        if (cityId == "lys_de_givre")
        {
            return {CharacterRace::Human, CharacterRace::SemiWolf, CharacterRace::Dwarf, CharacterRace::Elf, CharacterRace::Aasimar, CharacterRace::Kitsune, CharacterRace::HalfDragon};
        }
        if (cityId == "port_lanterne")
        {
            return {CharacterRace::Human, CharacterRace::Halfling, CharacterRace::SemiCat, CharacterRace::SemiBird, CharacterRace::CounterGoblin, CharacterRace::Elf, CharacterRace::Gnome};
        }
        if (cityId == "rocheveille")
        {
            return {CharacterRace::Human, CharacterRace::Dwarf, CharacterRace::SemiDog, CharacterRace::Orc, CharacterRace::MinerKobold, CharacterRace::Halfling, CharacterRace::Gnome};
        }
        return {CharacterRace::Human, CharacterRace::Human, CharacterRace::Elf, CharacterRace::Dwarf, CharacterRace::Halfling, CharacterRace::SemiWolf, CharacterRace::SemiCat, CharacterRace::CounterGoblin, CharacterRace::Tiefling};
    }

    std::vector<CharacterRace> buildDislikedRacesForAdventurer(CharacterRace advRace, std::uint32_t seed)
    {
        static const std::vector<CharacterRace> poolA = {
            CharacterRace::Demon, CharacterRace::Vampire, CharacterRace::Orc,
            CharacterRace::DarkElf, CharacterRace::CounterGoblin, CharacterRace::ScholarSkeleton
        };
        static const std::vector<CharacterRace> poolB = {
            CharacterRace::Human, CharacterRace::Elf, CharacterRace::Dwarf,
            CharacterRace::Aasimar, CharacterRace::HalfDragon, CharacterRace::ForgeAutomaton
        };
        const std::vector<CharacterRace>& pool =
            (raceKindredGroup(advRace) == 5 || raceKindredGroup(advRace) == 6) ? poolB : poolA;

        std::vector<CharacterRace> result;
        const std::size_t count = ((seed >> 6) % 3u == 0u) ? 2u : 1u;
        for (std::size_t step = 0; step < pool.size() && result.size() < count; ++step)
        {
            const CharacterRace c = pool[(seed + step * 5u) % pool.size()];
            if (c != advRace && std::find(result.begin(), result.end(), c) == result.end())
            {
                result.push_back(c);
            }
        }
        return result;
    }

    bool areArchetypesComplementary(AdventurerArchetype a, AdventurerArchetype b)
    {
        if (a == b) return false;
        // Frontline pairs well with Ranged/Arcane/Support; Casters/Support pair well with Frontline/Melee
        if (a == AdventurerArchetype::Frontline)
            return b == AdventurerArchetype::RangedScout || b == AdventurerArchetype::ArcaneCaster || b == AdventurerArchetype::SupportHealer;
        if (a == AdventurerArchetype::ArcaneCaster || a == AdventurerArchetype::SupportHealer)
            return b == AdventurerArchetype::Frontline || b == AdventurerArchetype::MeleeStriker;
        return true;
    }

    AdventurerCandidateProfile generateAdventurer(
        const std::string& id,
        const std::string& cityId,
        std::uint32_t seed,
        bool procedural
    )
    {
        static const std::array<const char*, 30> femaleFirst = {
            "Aurore", "Bérénice", "Cassandre", "Daphné", "Elen", "Freya", "Gwendoline", "Hilda",
            "Iseult", "Jade", "Kaela", "Liora", "Morgaine", "Nadia", "Orlane", "Perrine",
            "Roxane", "Sybille", "Talia", "Valéria", "Yona", "Zelda", "Alba", "Bryn",
            "Célia", "Daria", "Erika", "Fiora", "Gala", "Hana"
        };
        static const std::array<const char*, 30> maleFirst = {
            "Arnaud", "Brice", "Caleb", "Darius", "Erwan", "Félix", "Gautier", "Hector",
            "Ivan", "Joris", "Kael", "Léon", "Malo", "Nils", "Orson", "Paulin",
            "Rémi", "Sandro", "Tancrède", "Ulric", "Valentin", "Wulf", "Yorick", "Zoran",
            "Alaric", "Bram", "Cyrus", "Dragan", "Ewan", "Garrick"
        };
        static const std::array<const char*, 10> nbFirst = {
            "Aven", "Soren", "Kiran", "Luka", "Nox", "Rowan", "Sage", "Tarin", "Val", "Zeph"
        };
        static const std::array<const char*, 34> surnames = {
            "Fer-Froid", "Brise-Lame", "Valsec", "Noire-Roche", "Haute-Garde", "Clair-Vent", "Cendre-Pas", "Long-Arc",
            "Roc-Fort", "Sombre-Val", "Chêne-Vert", "Givre-Loup", "Aube-Claire", "Rive-Haute", "Marteau-Doux", "Lune-Grise",
            "Bourg-Neuf", "Mont-Rude", "Faucon", "Renard", "Sanglier", "Corbeau", "Hérisson", "Garde-Pont",
            "Duroc", "Varenne", "Kestrel", "Tormund", "Bellerive", "Lacombe", "Sorel", "Deveraux", "Marcheur", "Briseglace"
        };
        static const std::array<const char*, 16> classes = {
            "Guerrier", "Chevalier", "Paladin", "Moine",
            "Assassin", "Duelliste", "Barbare", "Chasseur",
            "Rôdeur", "Archer", "Mage", "Pyromancien",
            "Nécromancien", "Prêtre", "Clerc", "Alchimiste"
        };
        static const std::array<const char*, 12> personalities = {
            "Discipliné, tient sa ligne même quand le combat tourne mal.",
            "Pragmatique : exige un partage clair avant de dégainer.",
            "Vétéran de route, aime les groupes soudés qui couvrent leurs arrières.",
            "Tête brûlée mais fiable dès que les flèches commencent à voler.",
            "Observateur silencieux, lit les terrains et les embuscades avant tout le monde.",
            "Protecteur envers ses alliés, déteste les chefs imprudents.",
            "Ambitieux, cherche des contrats sérieux pour monter en rang.",
            "Ancien garde de caravane habitué aux longues nuits dehors.",
            "Loyal à la parole donnée, ne supporte pas les traîtres.",
            "Détendu au campement, redoutablement précis dès l'engagement.",
            "Cherche une équipe équilibrée où chacun connaît son rôle.",
            "Indépendant, accepte un chef uniquement s'il inspire confiance."
        };

        AdventurerCandidateProfile prof;
        prof.id = id;
        prof.cityId = cityId;
        prof.procedural = procedural;

        const std::uint32_t gRoll = seed % 100u;
        if (gRoll < 46u) prof.gender = NpcGenderPresentation::Female;
        else if (gRoll < 93u) prof.gender = NpcGenderPresentation::Male;
        else prof.gender = NpcGenderPresentation::NonBinary;

        const std::uint32_t s1 = stableHash(id + ":afn");
        const std::uint32_t s2 = stableHash(id + ":aln");
        const std::uint32_t s3 = stableHash(id + ":acls");
        const std::uint32_t s4 = stableHash(id + ":arace");
        const std::uint32_t s5 = stableHash(id + ":acrit");

        std::string fn;
        if (prof.gender == NpcGenderPresentation::Female) fn = femaleFirst[s1 % femaleFirst.size()];
        else if (prof.gender == NpcGenderPresentation::Male) fn = maleFirst[s1 % maleFirst.size()];
        else fn = nbFirst[s1 % nbFirst.size()];

        prof.name = fn + " " + surnames[s2 % surnames.size()];
        prof.className = classes[s3 % classes.size()];
        prof.archetype = AdventurerRecruitPoolSystem::inferArchetypeForClassName(prof.className);
        prof.estimatedLevel = 2 + static_cast<int>((s3 >> 5) % 18u);
        prof.weeklySalaryCopper = 90 + prof.estimatedLevel * 18;
        prof.personalityLine = personalities[(s3 >> 10) % personalities.size()];

        const std::vector<CharacterRace> races = cityAdventurerRacePool(cityId);
        prof.race = races[s4 % races.size()];

        // Class preference (~52% open, ~22% complementary, ~12% same archetype, ~14% distrusts one archetype)
        const std::uint32_t cBucket = s5 % 100u;
        if (cBucket < 52u) prof.classPreference = AdventurerClassPreference::OpenToAnyClass;
        else if (cBucket < 74u) prof.classPreference = AdventurerClassPreference::PrefersComplementaryArchetype;
        else if (cBucket < 86u) prof.classPreference = AdventurerClassPreference::SameArchetypeBond;
        else
        {
            prof.classPreference = AdventurerClassPreference::DistrustsArchetype;
            static const std::array<AdventurerArchetype, 5> archs = {
                AdventurerArchetype::Frontline, AdventurerArchetype::MeleeStriker,
                AdventurerArchetype::RangedScout, AdventurerArchetype::ArcaneCaster,
                AdventurerArchetype::SupportHealer
            };
            AdventurerArchetype disliked = archs[(s5 >> 7) % archs.size()];
            if (disliked == prof.archetype) disliked = archs[((s5 >> 7) + 1u) % archs.size()];
            prof.distrustedArchetype = disliked;
        }

        // Racial preference (~58% open, ~14% same race, ~12% kindred, ~16% dislikes 1-2 races)
        const std::uint32_t rBucket = (s5 >> 10) % 100u;
        if (rBucket < 58u) prof.racialPolicy = NpcRacialPreferencePolicy::OpenToAll;
        else if (rBucket < 72u) prof.racialPolicy = NpcRacialPreferencePolicy::SameRaceOnly;
        else if (rBucket < 84u) prof.racialPolicy = NpcRacialPreferencePolicy::KindredOnly;
        else
        {
            prof.racialPolicy = NpcRacialPreferencePolicy::DislikesSpecificRaces;
            prof.dislikedRaces = buildDislikedRacesForAdventurer(prof.race, s5 >> 3);
        }

        // Rare gender bias (~8% total: ~4% macho/prefers male leader, ~4% prefers female leader)
        const std::uint32_t bBucket = (s5 >> 17) % 100u;
        if (bBucket < 4u) prof.genderBias = AdventurerGenderBias::PrefersMaleLeader;
        else if (bBucket < 8u) prof.genderBias = AdventurerGenderBias::PrefersFemaleLeader;
        else prof.genderBias = AdventurerGenderBias::NoBias;

        // Minimum player level requirement on ~55% of adventurers (veterans expect an experienced leader >= 16)
        const std::uint32_t lvlBucket = (s5 >> 22) % 100u;
        if (lvlBucket < 45u)
        {
            prof.minPlayerLevel = 0; // Accessible as soon as team search unlocks (level 15)
        }
        else
        {
            const int targetMin = 16 + static_cast<int>((s5 >> 24) % 20u);
            prof.minPlayerLevel = std::clamp(targetMin, 16, 35);
        }

        return prof;
    }
}

bool AdventurerRecruitPoolSystem::canEnableTeamSearch(const Player& player)
{
    return player.getLevel() >= MinLevelForTeamSearch;
}

bool AdventurerRecruitPoolSystem::canEnableRomanceSearch(const Player& player)
{
    return player.getLevel() >= MinLevelForRomanceSearch;
}

RomanceSearchMode AdventurerRecruitPoolSystem::romanceSearchMode(const Player& player)
{
    const PlayerJournalRecord* rec = findRecord(player, "preferences_sociales", "romance_mode");
    if (rec == nullptr) return RomanceSearchMode::Closed; // OFF by default (unlockable at level 10)
    if (stringField(rec->label, "mode", "closed") == "open")
    {
        return RomanceSearchMode::Open;
    }
    return RomanceSearchMode::Closed;
}

void AdventurerRecruitPoolSystem::setRomanceSearchMode(Player& player, RomanceSearchMode mode)
{
    player.recordCanonicalEvent(
        "preferences_sociales",
        "romance_mode",
        std::string("mode=") + (mode == RomanceSearchMode::Open ? "open" : "closed"),
        1
    );
}

bool AdventurerRecruitPoolSystem::trySetRomanceSearchMode(Player& player, RomanceSearchMode mode, std::string& reason)
{
    if (mode == RomanceSearchMode::Open && !canEnableRomanceSearch(player))
    {
        player.grantTitle("Le niveau, ça sert à quoi ?");
        reason = "Les flirts et la recherche de couple sont désactivés par défaut et se débloquent à partir du niveau "
            + std::to_string(MinLevelForRomanceSearch) + " (mariage/conjoint au niveau 30 ; niveau actuel : " + std::to_string(player.getLevel()) + ").";
        return false;
    }
    setRomanceSearchMode(player, mode);
    if (mode == RomanceSearchMode::Open)
    {
        player.grantTitle("Fin du célibat, et prêt pour les rendez-vous");
    }
    reason = "Statut romance réglé sur : " + romanceSearchModeLabel(mode) + ".";
    return true;
}

std::string AdventurerRecruitPoolSystem::romanceSearchModeLabel(RomanceSearchMode mode)
{
    return mode == RomanceSearchMode::Open ? "Ouvert(e) (ON)" : "Fermé(e) (OFF — sauf ~10 % têtus)";
}

TeamRecruitmentMode AdventurerRecruitPoolSystem::teamRecruitmentMode(const Player& player)
{
    const PlayerJournalRecord* rec = findRecord(player, "preferences_sociales", "team_mode");
    if (rec == nullptr) return TeamRecruitmentMode::SoloOnly; // OFF by default (unlockable at level 5)
    const std::string mode = stringField(rec->label, "mode", "solo");
    if (mode == "both") return TeamRecruitmentMode::OpenBoth;
    if (mode == "recruiting") return TeamRecruitmentMode::RecruitingOnly;
    if (mode == "seeking") return TeamRecruitmentMode::SeekingTeamOnly;
    return TeamRecruitmentMode::SoloOnly;
}

void AdventurerRecruitPoolSystem::setTeamRecruitmentMode(Player& player, TeamRecruitmentMode mode)
{
    std::string tag = "solo";
    if (mode == TeamRecruitmentMode::OpenBoth) tag = "both";
    else if (mode == TeamRecruitmentMode::RecruitingOnly) tag = "recruiting";
    else if (mode == TeamRecruitmentMode::SeekingTeamOnly) tag = "seeking";
    player.recordCanonicalEvent("preferences_sociales", "team_mode", "mode=" + tag, 1);
    if (mode == TeamRecruitmentMode::SoloOnly || mode == TeamRecruitmentMode::SeekingTeamOnly)
    {
        player.grantTitle("Ne pas déranger");
    }
}

bool AdventurerRecruitPoolSystem::trySetTeamRecruitmentMode(Player& player, TeamRecruitmentMode mode, std::string& reason)
{
    if (mode != TeamRecruitmentMode::SoloOnly && !canEnableTeamSearch(player))
    {
        player.grantTitle("Le niveau, ça sert à quoi ?");
        reason = "La recherche d'équipe et le recrutement sont désactivés par défaut et se débloquent à partir du niveau "
            + std::to_string(MinLevelForTeamSearch) + " (niveau actuel : " + std::to_string(player.getLevel()) + ").";
        return false;
    }
    setTeamRecruitmentMode(player, mode);
    if (mode != TeamRecruitmentMode::SoloOnly)
    {
        player.grantTitle("On peut jouer dans la cour des grands");
    }
    reason = "Statut d'équipe réglé sur : " + teamRecruitmentModeLabel(mode) + ".";
    return true;
}

std::string AdventurerRecruitPoolSystem::teamRecruitmentModeLabel(TeamRecruitmentMode mode)
{
    switch (mode)
    {
        case TeamRecruitmentMode::OpenBoth: return "Ouvert (recrute + offres d'équipe)";
        case TeamRecruitmentMode::RecruitingOnly: return "Recrutement uniquement (je recrute)";
        case TeamRecruitmentMode::SeekingTeamOnly: return "Recherche d'équipe (être recruté)";
        case TeamRecruitmentMode::SoloOnly: return "Aucun / Solo (OFF — sauf ~10 % têtus)";
    }
    return "Aucun / Solo (OFF — sauf ~10 % têtus)";
}

bool AdventurerRecruitPoolSystem::isStubbornSolicitor(const std::string& npcId)
{
    return (stableHash(npcId + ":stubborn_approach") % 100u) < 10u;
}

bool AdventurerRecruitPoolSystem::willNpcAttemptRomanceApproach(const Player& player, const std::string& npcId)
{
    if (!canEnableRomanceSearch(player)) return false;
    if (romanceSearchMode(player) == RomanceSearchMode::Open) return true;
    return isStubbornSolicitor(npcId);
}

bool AdventurerRecruitPoolSystem::willNpcAttemptTeamApproach(
    const Player& player,
    const std::string& npcId,
    bool npcWantsToRecruitPlayer
)
{
    if (!canEnableTeamSearch(player)) return false;
    const TeamRecruitmentMode mode = teamRecruitmentMode(player);
    if (mode == TeamRecruitmentMode::OpenBoth) return true;
    if (mode == TeamRecruitmentMode::RecruitingOnly && !npcWantsToRecruitPlayer) return true;
    if (mode == TeamRecruitmentMode::SeekingTeamOnly && npcWantsToRecruitPlayer) return true;
    return isStubbornSolicitor(npcId);
}

const std::vector<AdventurerCandidateProfile>& AdventurerRecruitPoolSystem::catalog()
{
    static const std::vector<AdventurerCandidateProfile> profiles = []() {
        static const std::array<const char*, 10> allCities = {
            "valebrume", "rocheveille", "port_lanterne", "lys_de_givre", "karak_nain",
            "oasis_protecteur", "bastion_pyrite", "umbra_noctis", "palentopia", "fleche_lymerie"
        };
        std::vector<AdventurerCandidateProfile> list;
        list.reserve(120);
        std::vector<std::string> usedNames;
        usedNames.reserve(130);

        // 12 deterministic named adventurers per city across all 10 cities = 120 catalog adventurers!
        for (const char* city : allCities)
        {
            const std::string cityId(city);
            for (int slot = 1; slot <= 12; ++slot)
            {
                const std::string advId = "adv_" + cityId + "_" + std::to_string(slot);
                std::uint32_t seed = stableHash("dinotofu_adv_catalog:" + advId);
                AdventurerCandidateProfile prof = generateAdventurer(advId, cityId, seed, false);
                int salt = 1;
                while (std::find(usedNames.begin(), usedNames.end(), prof.name) != usedNames.end() && salt < 32)
                {
                    seed = stableHash("dinotofu_adv_catalog:" + advId + "#" + std::to_string(salt));
                    prof = generateAdventurer(advId, cityId, seed, false);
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

const AdventurerCandidateProfile* AdventurerRecruitPoolSystem::findById(const std::string& advId)
{
    for (const AdventurerCandidateProfile& p : catalog())
    {
        if (p.id == advId) return &p;
    }
    return nullptr;
}

bool AdventurerRecruitPoolSystem::isProceduralAdventurerId(const std::string& advId)
{
    return advId.rfind("proc_adv_", 0) == 0;
}

bool AdventurerRecruitPoolSystem::buildProceduralProfileFromId(const std::string& advId, AdventurerCandidateProfile& outProfile)
{
    if (!isProceduralAdventurerId(advId)) return false;
    const std::string tail = advId.substr(9);
    const std::size_t sep = tail.rfind('_');
    if (sep == std::string::npos || sep == 0 || sep + 1 >= tail.size()) return false;
    const std::string cityId = tail.substr(0, sep);
    const std::uint32_t seed = stableHash("dinotofu_procedural_adv:" + advId);
    outProfile = generateAdventurer(advId, cityId, seed, true);
    return true;
}

bool AdventurerRecruitPoolSystem::resolveProfile(const std::string& advId, AdventurerCandidateProfile& outProfile)
{
    if (const AdventurerCandidateProfile* predefined = findById(advId))
    {
        outProfile = *predefined;
        return true;
    }
    return buildProceduralProfileFromId(advId, outProfile);
}

std::vector<AdventurerCandidateProfile> AdventurerRecruitPoolSystem::adventurersInCity(const std::string& cityId)
{
    std::vector<AdventurerCandidateProfile> result;
    for (const AdventurerCandidateProfile& p : catalog())
    {
        if (p.cityId == cityId) result.push_back(p);
    }
    if (result.empty())
    {
        for (const AdventurerCandidateProfile& p : catalog())
        {
            if (p.cityId == "valebrume") result.push_back(p);
        }
    }
    return result;
}

std::vector<AdventurerCandidateProfile> AdventurerRecruitPoolSystem::discoveredProceduralAdventurersInCity(
    const Player& player,
    const std::string& cityId
)
{
    std::vector<AdventurerCandidateProfile> result;
    for (const PlayerJournalRecord& rec : player.getCanonicalJournalRecords())
    {
        if (rec.category != "rencontres_aventuriers_proc" || rec.count <= 0) continue;
        AdventurerCandidateProfile prof;
        if (buildProceduralProfileFromId(rec.key, prof) && prof.cityId == cityId)
        {
            result.push_back(std::move(prof));
        }
    }
    return result;
}

std::vector<AdventurerCandidateProfile> AdventurerRecruitPoolSystem::allAccessibleAdventurersInCity(
    const Player& player,
    const std::string& cityId
)
{
    std::vector<AdventurerCandidateProfile> result = adventurersInCity(cityId);
    const std::vector<AdventurerCandidateProfile> proc = discoveredProceduralAdventurersInCity(player, cityId);
    result.insert(result.end(), proc.begin(), proc.end());
    return result;
}

bool AdventurerRecruitPoolSystem::meetNewProceduralAdventurer(
    Player& player,
    const std::string& cityId,
    AdventurerCandidateProfile& outProfile,
    std::vector<std::string>& outLines
)
{
    const std::string effectiveCity = cityId.empty() ? "valebrume" : cityId;
    const int nextSeq = std::max(0, recordCount(player, "rencontres_aventuriers_seq", effectiveCity)) + 1;
    player.recordCanonicalEvent("rencontres_aventuriers_seq", effectiveCity, "Séquence aventuriers locaux", 1);

    const std::string advId = "proc_adv_" + effectiveCity + "_" + std::to_string(nextSeq);
    if (!buildProceduralProfileFromId(advId, outProfile)) return false;

    player.recordCanonicalEvent(
        "rencontres_aventuriers_proc",
        advId,
        "name=" + outProfile.name + " | class=" + outProfile.className,
        1
    );

    outLines.push_back("À la table des contrats, tu croises un nouvel aventurier : " + outProfile.name + ".");
    outLines.push_back("Classe : " + outProfile.className + " (" + archetypeLabel(outProfile.archetype) + ") | Race : " + characterRaceToText(outProfile.race) + " | Niv. estimé : " + std::to_string(outProfile.estimatedLevel) + ".");
    outLines.push_back(outProfile.personalityLine);
    outLines.push_back("Ce profil reste désormais consultable dans le réseau d'aventuriers de cette ville.");
    return true;
}

AdventurerArchetype AdventurerRecruitPoolSystem::inferArchetypeForClassName(const std::string& className)
{
    const std::string low = TextUtils::toLowerUtf8(className);
    if (TextUtils::containsAny(low, {"prêtre", "pretre", "clerc", "soign", "alchim", "barde", "druide", "oracle", "chaman"}))
        return AdventurerArchetype::SupportHealer;
    if (TextUtils::containsAny(low, {"mage", "sorc", "ensor", "nécro", "necro", "pyro", "cryo", "arcan", "invoc", "occult", "chronom"}))
        return AdventurerArchetype::ArcaneCaster;
    if (TextUtils::containsAny(low, {"archer", "rôdeur", "rodeur", "chasseur", "tireur", "éclaireur", "eclaireur"}))
        return AdventurerArchetype::RangedScout;
    if (TextUtils::containsAny(low, {"assassin", "duelliste", "voleur", "ninja", "moine", "lame"}))
        return AdventurerArchetype::MeleeStriker;
    return AdventurerArchetype::Frontline;
}

std::string AdventurerRecruitPoolSystem::archetypeLabel(AdventurerArchetype archetype)
{
    switch (archetype)
    {
        case AdventurerArchetype::Frontline: return "Ligne de front";
        case AdventurerArchetype::MeleeStriker: return "Mêlée agile";
        case AdventurerArchetype::RangedScout: return "Distance / Éclaireur";
        case AdventurerArchetype::ArcaneCaster: return "Arcanes / Magie";
        case AdventurerArchetype::SupportHealer: return "Soutien / Soins";
    }
    return "Polyvalent";
}

bool AdventurerRecruitPoolSystem::isTeamCompatible(
    const Player& player,
    const AdventurerCandidateProfile& candidate,
    std::string& rpExplanation
)
{
    // 0. Minimum level criterion (some veterans expect a proven leader)
    if (candidate.minPlayerLevel > 0 && player.getLevel() < candidate.minPlayerLevel)
    {
        rpExplanation = candidate.name + " estime que tu manques encore d'expérience sur le terrain (niveau "
            + std::to_string(candidate.minPlayerLevel) + " minimum requis ; ton niveau : " + std::to_string(player.getLevel()) + ").";
        return false;
    }

    // 1. Racial compatibility
    const CharacterRace playerRace = player.getRace();
    if (candidate.racialPolicy == NpcRacialPreferencePolicy::SameRaceOnly && playerRace != candidate.race)
    {
        rpExplanation = candidate.name + " préfère ne combattre qu'aux côtés de son propre peuple (" + characterRaceToText(candidate.race) + ").";
        return false;
    }
    if (candidate.racialPolicy == NpcRacialPreferencePolicy::KindredOnly && raceKindredGroup(playerRace) != raceKindredGroup(candidate.race))
    {
        rpExplanation = candidate.name + " ne fait confiance sur le terrain qu'aux peuples proches du sien.";
        return false;
    }
    if (candidate.racialPolicy == NpcRacialPreferencePolicy::DislikesSpecificRaces
        && std::find(candidate.dislikedRaces.begin(), candidate.dislikedRaces.end(), playerRace) != candidate.dislikedRaces.end())
    {
        rpExplanation = candidate.name + " garde une vieille rancœur envers les " + characterRaceToText(playerRace) + " et refuse de marcher sous tes ordres.";
        return false;
    }

    // 2. Rare gender bias (~8% macho / gender-biased leaders)
    if (candidate.genderBias != AdventurerGenderBias::NoBias)
    {
        const std::string pres = TextUtils::toLowerUtf8(player.getVisualPresentation());
        const bool isMale = pres.find("homme") != std::string::npos || pres.find("masculin") != std::string::npos;
        const bool isFemale = pres.find("femme") != std::string::npos || pres.find("féminin") != std::string::npos;
        if (candidate.genderBias == AdventurerGenderBias::PrefersMaleLeader && !isMale)
        {
            rpExplanation = candidate.name + " affiche un vieux préjugé macho et refuse de servir sous une direction qui ne correspond pas à ses vieilles habitudes.";
            return false;
        }
        if (candidate.genderBias == AdventurerGenderBias::PrefersFemaleLeader && !isFemale)
        {
            rpExplanation = candidate.name + " n'accepte de s'engager que dans une compagnie dirigée par une femme.";
            return false;
        }
    }

    // 3. Class / archetype synergy criterion
    const AdventurerArchetype playerArch = inferArchetypeForClassName(player.getType());
    if (candidate.classPreference == AdventurerClassPreference::SameArchetypeBond && playerArch != candidate.archetype)
    {
        rpExplanation = candidate.name + " cherche une escouade de même école (" + archetypeLabel(candidate.archetype) + ") et décline pour cette fois.";
        return false;
    }
    if (candidate.classPreference == AdventurerClassPreference::PrefersComplementaryArchetype
        && !areArchetypesComplementary(candidate.archetype, playerArch))
    {
        rpExplanation = candidate.name + " (" + candidate.className + ") cherche un chef au rôle plus complémentaire que " + player.getType() + ".";
        return false;
    }
    if (candidate.classPreference == AdventurerClassPreference::DistrustsArchetype && playerArch == candidate.distrustedArchetype)
    {
        rpExplanation = candidate.name + " se méfie par principe des profils " + archetypeLabel(candidate.distrustedArchetype) + " sur le terrain.";
        return false;
    }

    rpExplanation = candidate.name + " (" + candidate.className + ", " + characterRaceToText(candidate.race)
        + ") trouve ton profil (" + player.getType() + ") solide et accepte d'être retenu(e) dans ton registre d'équipe !";
    return true;
}

bool AdventurerRecruitPoolSystem::attemptRetainCandidate(
    Player& player,
    const std::string& advId,
    std::vector<std::string>& outLines,
    std::string& reason
)
{
    AdventurerCandidateProfile candidate;
    if (!resolveProfile(advId, candidate))
    {
        reason = "Aventurier introuvable.";
        return false;
    }

    if (recordCount(player, "pnj_recrutables_retenus", candidate.name) > 0)
    {
        reason = candidate.name + " figure déjà dans tes profils retenus.";
        return false;
    }

    if (!canEnableTeamSearch(player))
    {
        reason = "La recherche d'équipe et le recrutement se débloquent à partir du niveau "
            + std::to_string(MinLevelForTeamSearch) + " (niveau actuel : " + std::to_string(player.getLevel()) + ").";
        return false;
    }

    const TeamRecruitmentMode mode = teamRecruitmentMode(player);
    if (mode == TeamRecruitmentMode::SoloOnly || mode == TeamRecruitmentMode::SeekingTeamOnly)
    {
        if (!isStubbornSolicitor(candidate.id))
        {
            reason = "Ton statut d'équipe actuel est réglé sur : " + teamRecruitmentModeLabel(mode)
                + ". Passe en mode Recrutement ou Ouvert pour approcher de nouvelles recrues.";
            return false;
        }
        player.grantTitle("Tête de mule");
        outLines.push_back(candidate.name + " remarque pourtant que tu ne cherches pas à recruter, mais tente culottément sa chance malgré tout !");
    }

    std::string rpCompat;
    if (!isTeamCompatible(player, candidate, rpCompat))
    {
        // Trigger subtle RP titles based on the reason for refusal
        const CharacterRace playerRace = player.getRace();
        const bool raceFailed =
            (candidate.racialPolicy == NpcRacialPreferencePolicy::SameRaceOnly && playerRace != candidate.race)
            || (candidate.racialPolicy == NpcRacialPreferencePolicy::KindredOnly && raceKindredGroup(playerRace) != raceKindredGroup(candidate.race))
            || (candidate.racialPolicy == NpcRacialPreferencePolicy::DislikesSpecificRaces
                && std::find(candidate.dislikedRaces.begin(), candidate.dislikedRaces.end(), playerRace) != candidate.dislikedRaces.end());
        const bool levelFailed = candidate.minPlayerLevel > 0 && player.getLevel() < candidate.minPlayerLevel;
        if (levelFailed)
        {
            player.grantTitle("CV classé sans suite. Reviens quand tu auras plus d'auras");
            player.recordCanonicalEvent("refus_niveau_pnj", candidate.id, "Refus niveau insuffisant", 1);
        }
        else if (raceFailed)
        {
            player.grantTitle("Les vieux préjugés ont la vie dure");
        }
        else if (!levelFailed && candidate.genderBias != AdventurerGenderBias::NoBias
            && rpCompat.find("dirigée") != std::string::npos)
        {
            player.grantTitle("Retourne au siècle dernier");
        }
        else if (!levelFailed && candidate.genderBias != AdventurerGenderBias::NoBias
            && rpCompat.find("macho") != std::string::npos)
        {
            player.grantTitle("Retourne au siècle dernier");
        }
        else if (!levelFailed)
        {
            player.grantTitle("CV refusé à la taverne");
        }
        outLines.push_back(rpCompat);
        reason = candidate.name + " a décliné ta proposition d'équipe.";
        return false;
    }

    // Store directly in the canonical format read by QuestTeamMenu & RecruitedAllyCombatRoster!
    const std::string label = candidate.name
        + " | classe=" + candidate.className
        + " | niveau=" + std::to_string(candidate.estimatedLevel)
        + " | salaire=" + std::to_string(candidate.weeklySalaryCopper)
        + " | profil_seulement=1";
    player.recordCanonicalEvent("pnj_recrutables_retenus", candidate.name, label, 1);
    player.recordCanonicalEvent("reseau_aventuriers_retenus", candidate.id, "city=" + candidate.cityId, 1);
    player.recordCanonicalEvent("reseau_aventuriers_villes", candidate.cityId, "Recrutement à " + candidate.cityId, 1);
    if (candidate.procedural)
    {
        player.grantTitle("Escouade de rencontres fortuites");
    }
    if (recordCount(player, "refus_niveau_pnj", candidate.id) > 0)
    {
        player.grantTitle("Qui c'est le bleu maintenant ?");
    }
    ActionMasterySystem::recordPractice(player, ActionMasteryKind::CrowdDiplomacy, 1);

    outLines.push_back(rpCompat);
    outLines.push_back("Salaire hebdomadaire estimé : " + std::to_string(candidate.weeklySalaryCopper) + " PC.");
    outLines.push_back("Tu peux maintenant l'engager définitivement depuis Équipe -> Engager un profil retenu.");
    reason = candidate.name + " a été ajouté(e) à tes profils retenus !";
    return true;
}
