// EN: AdventurerRecruitPoolSystem.hpp manages 120+ named and infinite procedural adventurer candidates with class, racial, and rare gender criteria, plus player romance/team availability preferences (with ~10% stubborn NPCs).
// FR: AdventurerRecruitPoolSystem.hpp gère 120+ aventuriers prédéfinis et aventuriers procéduraux infinis avec critères de classe, race et rares biais de genre, ainsi que les préférences couple/équipe du joueur (~10% de PNJ têtus).

#ifndef INCLUDE_COMBAT_GROUP_ADVENTURERRECRUITPOOLSYSTEM_HPP
#define INCLUDE_COMBAT_GROUP_ADVENTURERRECRUITPOOLSYSTEM_HPP

#include "character/CharacterRace.hpp"
#include "world/home/HomeLifeAndRomanceSystem.hpp"

#include <string>
#include <vector>

class Player;

enum class RomanceSearchMode
{
    Open,
    Closed
};

enum class TeamRecruitmentMode
{
    OpenBoth,
    RecruitingOnly,
    SeekingTeamOnly,
    SoloOnly
};

enum class AdventurerArchetype
{
    Frontline,
    MeleeStriker,
    RangedScout,
    ArcaneCaster,
    SupportHealer
};

enum class AdventurerClassPreference
{
    OpenToAnyClass,
    PrefersComplementaryArchetype,
    SameArchetypeBond,
    DistrustsArchetype
};

enum class AdventurerGenderBias
{
    NoBias,
    PrefersMaleLeader,
    PrefersFemaleLeader
};

struct AdventurerCandidateProfile
{
    std::string id;
    std::string name;
    std::string cityId;
    std::string className;
    AdventurerArchetype archetype = AdventurerArchetype::Frontline;
    CharacterRace race = CharacterRace::Human;
    NpcGenderPresentation gender = NpcGenderPresentation::Male;
    int estimatedLevel = 3;
    int weeklySalaryCopper = 120;
    std::string personalityLine;
    AdventurerClassPreference classPreference = AdventurerClassPreference::OpenToAnyClass;
    AdventurerArchetype distrustedArchetype = AdventurerArchetype::ArcaneCaster;
    NpcRacialPreferencePolicy racialPolicy = NpcRacialPreferencePolicy::OpenToAll;
    std::vector<CharacterRace> dislikedRaces;
    AdventurerGenderBias genderBias = AdventurerGenderBias::NoBias;
    int minPlayerLevel = 0; // 0 = aucun prérequis supplémentaire au-delà du déblocage général (niv. 15)
    bool procedural = false;
};

class AdventurerRecruitPoolSystem
{
public:
    static constexpr int MinLevelForTeamSearch = 15;
    static constexpr int MinLevelForRomanceSearch = 25; // Flirts dès niv. 25 (mariage / conjoint au niv. 30)

    // Player social & team availability settings (stored per-character in canonical journal, 0 schema bump)
    // Default is OFF (Closed / SoloOnly), unlockable at level 15 (team) and level 25 (flirts / romance search).
    static bool canEnableTeamSearch(const Player& player);
    static bool canEnableRomanceSearch(const Player& player);

    static RomanceSearchMode romanceSearchMode(const Player& player);
    static void setRomanceSearchMode(Player& player, RomanceSearchMode mode);
    static bool trySetRomanceSearchMode(Player& player, RomanceSearchMode mode, std::string& reason);
    static std::string romanceSearchModeLabel(RomanceSearchMode mode);

    static TeamRecruitmentMode teamRecruitmentMode(const Player& player);
    static void setTeamRecruitmentMode(Player& player, TeamRecruitmentMode mode);
    static bool trySetTeamRecruitmentMode(Player& player, TeamRecruitmentMode mode, std::string& reason);
    static std::string teamRecruitmentModeLabel(TeamRecruitmentMode mode);

    // ~10% stubborn NPCs still pitch romance or team offers even when the player toggled OFF.
    static bool isStubbornSolicitor(const std::string& npcId);
    static bool willNpcAttemptRomanceApproach(const Player& player, const std::string& npcId);
    static bool willNpcAttemptTeamApproach(const Player& player, const std::string& npcId, bool npcWantsToRecruitPlayer);

    // Catalog of 120 named adventurers across all 10 cities + infinite procedural adventurers
    static const std::vector<AdventurerCandidateProfile>& catalog();
    static const AdventurerCandidateProfile* findById(const std::string& advId);
    static bool isProceduralAdventurerId(const std::string& advId);
    static bool buildProceduralProfileFromId(const std::string& advId, AdventurerCandidateProfile& outProfile);
    static bool resolveProfile(const std::string& advId, AdventurerCandidateProfile& outProfile);

    static std::vector<AdventurerCandidateProfile> adventurersInCity(const std::string& cityId);
    static std::vector<AdventurerCandidateProfile> discoveredProceduralAdventurersInCity(const Player& player, const std::string& cityId);
    static std::vector<AdventurerCandidateProfile> allAccessibleAdventurersInCity(const Player& player, const std::string& cityId);

    static bool meetNewProceduralAdventurer(
        Player& player,
        const std::string& cityId,
        AdventurerCandidateProfile& outProfile,
        std::vector<std::string>& outLines
    );

    // Archetype inference and non-omniscient team compatibility evaluation (class + race + rare ~8% gender bias)
    static AdventurerArchetype inferArchetypeForClassName(const std::string& className);
    static std::string archetypeLabel(AdventurerArchetype archetype);
    static bool isTeamCompatible(const Player& player, const AdventurerCandidateProfile& candidate, std::string& rpExplanation);

    // Talk & attempt to retain an adventurer into the real recruit roster (pnj_recrutables_retenus)
    static bool attemptRetainCandidate(
        Player& player,
        const std::string& advId,
        std::vector<std::string>& outLines,
        std::string& reason
    );
};

#endif
