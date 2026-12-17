// EN: HomeLifeAndRomanceSystem.hpp manages realistic NPC orientations, racial preferences, 120+ catalog & infinite procedural romanceable NPCs, the Ring of Bond quest, cohabitation, divorce, and daily domestic life.
// FR: HomeLifeAndRomanceSystem.hpp gère les orientations PNJ réalistes, les préférences raciales, 120+ PNJ prédéfinis et PNJ procéduraux infinis, la quête de la Bague de Lien, la cohabitation, le divorce et la vie du foyer.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais ; les textes affichés au joueur peuvent rester en français.

#ifndef INCLUDE_WORLD_HOME_HOMELIFEANDROMANCESYSTEM_HPP
#define INCLUDE_WORLD_HOME_HOMELIFEANDROMANCESYSTEM_HPP

#include "character/CharacterRace.hpp"

#include <string>
#include <vector>

class Player;

enum class NpcGenderPresentation
{
    Female,
    Male,
    NonBinary
};

enum class NpcRomanticOrientation
{
    Heterosexual,
    Homosexual,
    Bisexual,
    Pansexual
};

enum class NpcRacialPreferencePolicy
{
    OpenToAll,
    SameRaceOnly,
    KindredOnly,
    DislikesSpecificRaces
};

struct RomanceableNpcProfile
{
    std::string id;
    std::string name;
    std::string cityId;
    std::string profession;
    NpcGenderPresentation gender = NpcGenderPresentation::Female;
    NpcRomanticOrientation orientation = NpcRomanticOrientation::Heterosexual;
    int dailyTradeIncomeCopper = 15; // Accumulated per 3-day cycle in the household chest (capped).
    std::string personalityLine;
    CharacterRace race = CharacterRace::Human;
    NpcRacialPreferencePolicy racialPolicy = NpcRacialPreferencePolicy::OpenToAll;
    std::vector<CharacterRace> dislikedRaces;
    int minPlayerLevel = 0; // 0 = aucun prérequis supplémentaire au-delà du déblocage général (flirts niv. 25 / mariage niv. 30)
    bool procedural = false;
};

enum class RingQuestStage
{
    NotStarted,
    GatheringMaterials,
    RingForged,
    RingBlessed,
    Completed
};

struct RingQuestStatus
{
    RingQuestStage stage = RingQuestStage::NotStarted;
    std::string targetNpcId;
    std::string targetNpcName;
    bool blessed = false;
};

struct HomeDomesticIncomeReport
{
    int elapsedDays = 0;
    long long newlyGeneratedCopper = 0;
    long long storedCopper = 0;
    long long capCopper = 900;
};

enum class SpouseDailyActivity
{
    TalkAboutDay,
    StrollInCity,
    CozyEveningByFire,
    ArrangeHomeTogether
};

enum class RoommateActivity
{
    ReminisceBattles,
    MaintainGearTogether,
    DiceOrCardGame,
    LaughAboutHousehold
};

class HomeLifeAndRomanceSystem
{
public:
    static constexpr int RequiredAffinityForProposal = 3;
    static constexpr int RequiredSharedMissionsForPlayerGuest = 3;
    static constexpr int MinLevelForFlirt = 25;
    static constexpr int MinLevelForMarriage = 30;
    static constexpr long long RingCraftingCostCopper = 1200;
    static constexpr long long RingBlessingCostCopper = 250;
    static constexpr long long HouseholdChestCapCopper = 900;

    // Rich catalog of 120+ living romanceable NPCs across all 10 cities (realistic orientation & racial-preference distribution)
    static const std::vector<RomanceableNpcProfile>& catalog();
    static const RomanceableNpcProfile* findById(const std::string& npcId);
    static const RomanceableNpcProfile* findByName(const std::string& npcName);
    static bool resolveProfile(const std::string& npcId, RomanceableNpcProfile& outProfile);
    static std::vector<RomanceableNpcProfile> npcsInCity(const std::string& cityId);

    // Infinite persistent procedural NPC encounters (reconstructed deterministically from proc_npc_<cityId>_<seq>)
    static bool isProceduralNpcId(const std::string& npcId);
    static bool buildProceduralProfileFromId(const std::string& npcId, RomanceableNpcProfile& outProfile);
    static std::vector<RomanceableNpcProfile> discoveredProceduralNpcsInCity(const Player& player, const std::string& cityId);
    static std::vector<RomanceableNpcProfile> allAccessibleNpcsInCity(const Player& player, const std::string& cityId);
    static bool meetNewProceduralNpc(
        Player& player,
        const std::string& cityId,
        RomanceableNpcProfile& outProfile,
        std::vector<std::string>& outLines
    );

    // Gender, orientation & racial compatibility (evaluated non-omnisciently against Player visual presentation & race)
    static std::string genderLabel(NpcGenderPresentation gender);
    static std::string orientationLabel(NpcRomanticOrientation orientation);
    static std::string racialPolicyLabel(NpcRacialPreferencePolicy policy);
    static bool isRaciallyCompatible(const Player& player, const RomanceableNpcProfile& npc, std::string& rpExplanation);
    static bool isRomanticallyCompatible(const Player& player, const RomanceableNpcProfile& npc, std::string& rpExplanation);
    static NpcRomanticOrientation inferOrientationForName(const std::string& name, NpcGenderPresentation gender);

    // Non-omniscient relationship building & discovery (available in city hub BEFORE owning a home as well as at home)
    static int affinityWith(const Player& player, const std::string& npcId);
    static bool hasDiscoveredRomanticCompatibility(const Player& player, const std::string& npcId);
    static bool spendTimeWithNpc(Player& player, const std::string& npcId, std::vector<std::string>& outLines, std::string& reason);

    // Artisan Ring of Bond quest (can start/forge/bless in city; moving in together requires owning a home)
    static RingQuestStatus ringQuestStatus(const Player& player);
    static bool startRingQuest(Player& player, const std::string& npcId, std::vector<std::string>& outLines, std::string& reason);
    static bool forgeRingOfBond(Player& player, std::vector<std::string>& outLines, std::string& reason);
    static bool blessRingOfBond(Player& player, std::vector<std::string>& outLines, std::string& reason);
    static bool completeMarriageProposal(Player& player, std::vector<std::string>& outLines, std::string& reason);

    // Voluntary divorce / separation and permanent-death mourning epilogue
    static bool divorceSpouse(Player& player, std::vector<std::string>& outLines, std::string& reason);
    static std::string buildSpouseMourningEpilogue(const Player& deceasedPlayer);

    // Bounded cohabitation (max: 1 closest ally + Hestia + 1 NPC spouse; player guest only after >= 3 shared missions)
    static std::string closestAllyResident(const Player& player);
    static bool setClosestAllyResident(Player& player, const std::string& recruitName, std::string& reason);
    static bool removeClosestAllyResident(Player& player, std::string& reason);
    static std::string invitedPlayerGuest(const Player& player);
    static bool invitePlayerGuest(Player& player, const std::string& guestPlayerId, int sharedMissionsCompleted, std::string& reason);

    // Daily domestic life with NPC spouse (1 home-cooked meal/day + capped spouse trade income in household chest)
    static bool takeHomeCookedMeal(Player& player, int& healedHp, std::string& reason);
    static HomeDomesticIncomeReport refreshHouseholdIncome(Player& player);
    static bool collectHouseholdIncome(Player& player, long long& collectedCopper, std::string& reason);

    // Rich optional everyday RP moments with spouse and closest ally roommate (zero obligation / zero combat farm)
    static bool shareSpouseMoment(Player& player, SpouseDailyActivity activity, std::vector<std::string>& outLines, std::string& reason);
    static bool shareBestFriendMoment(Player& player, RoommateActivity activity, std::vector<std::string>& outLines, std::string& reason);
};

#endif
