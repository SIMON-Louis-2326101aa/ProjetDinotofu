#ifndef INCLUDE_WORLD_CLAN_CLANHEADQUARTERSSYSTEM_HPP
#define INCLUDE_WORLD_CLAN_CLANHEADQUARTERSSYSTEM_HPP

#include "progression/ActionMasterySystem.hpp"

#include <string>
#include <vector>

class Player;

struct ClanHeadquartersMaterialRequirement
{
    std::string materialId;
    std::string label;
    int quantity = 0;
};

enum class ClanHeadquartersUpgradeKind
{
    None,
    BuildingExpansion,
    ExtraBed,
    QuestBoard,
    MissionChest,
    CommonRoomBar,
    ComfortDecor,
    ForgeWorkshop,
    AlchemyWorkshop,
    InfirmaryModule,
    ArcaneLibrary,
    TrainingHall,
    LogisticsDepot
};

enum class ClanSpecialization
{
    None,
    ExpeditionCompany,
    MerchantGuild,
    ArtisanCircle,
    WatchOrder
};

enum class ClanBarTheme
{
    Default,
    WarmTavern,
    TacticalCounter,
    ArtisanLounge,
    QuietRefuge
};

enum class ClanRivalryStage
{
    None,
    TelegraphedWarning,
    OpenTension
};

enum class ClanRivalryResolutionKind
{
    Negotiate,
    ContractContest,
    PreparedDefense
};

enum class ClanHqLifeActivity
{
    ChatWithResidents,
    TourWorkshops,
    CheckNoticeBoardAnecdotes,
    EveningCampfireRound
};

enum class ClanRecruitFieldSpecialty
{
    None,
    Scout,
    Porter,
    GuardBreaker
};

struct ClanConvoyReport
{
    bool dispatched = false;
    bool incidentOccurred = false;
    std::string destinationCityId;
    long long investedCopper = 0;
    long long returnedCopper = 0;
    std::vector<std::string> lines;
};

struct ClanRivalryStatus
{
    ClanRivalryStage stage = ClanRivalryStage::None;
    std::string rivalClanName;
    std::string causeSummary;
    int startedDay = -1;
    int escalationDay = -1;
};

struct ClanHeadquartersStatus
{
    bool constructionStarted = false;
    bool built = false;
    std::string cityId;
    int constructionStartedDay = -1;
    int constructionReadyDay = -1;
    int buildingLevel = 0;
    int bedCapacity = 0;
    int maxBedCapacity = 0;
    int moduleCapacity = 0;
    int questBoardLevel = 0;
    int missionChestLevel = 0;
    int commonRoomBarLevel = 0;
    int comfortDecorLevel = 0;
    int forgeWorkshopLevel = 0;
    int alchemyWorkshopLevel = 0;
    int infirmaryLevel = 0;
    int arcaneLibraryLevel = 0;
    int trainingHallLevel = 0;
    int logisticsDepotLevel = 0;
    ClanSpecialization clanSpecialization = ClanSpecialization::None;
    ClanBarTheme barTheme = ClanBarTheme::Default;
    long long missionChestStoredCopper = 0;
    long long missionChestCapacityCopper = 0;
    int modulesUsed = 0;
    bool counterAvailable = false;
};

struct ClanHeadquartersUpgradeStatus
{
    bool active = false;
    ClanHeadquartersUpgradeKind kind = ClanHeadquartersUpgradeKind::None;
    int targetLevel = 0;
    int startedDay = -1;
    int readyDay = -1;
};

struct ClanHeadquartersCelebrationReport
{
    long long paidCopper = 0;
    int participantCount = 0;
    int moraleChargesGranted = 0;
    int clanReputationGranted = 0;
    std::vector<std::string> participantNames;
    std::vector<std::string> lines;
};

struct ClanHeadquartersPassiveReport
{
    int elapsedDays = 0;
    int missionCycles = 0;
    int missionsCompleted = 0;
    int totalRecruitXp = 0;
    long long generatedMissionCopper = 0;
    long long storedMissionCopper = 0;
    long long discardedMissionCopper = 0;
    std::vector<std::string> lines;
};

class ClanHeadquartersSystem
{
public:
    static constexpr long long BaseConstructionCostCopper = 16000;
    static constexpr int BaseConstructionDays = 4;
    static constexpr int BaseBedCapacity = 2;
    static constexpr int BaseModuleCapacity = 3;
    static constexpr int MaxBuildingLevel = 5;

    // First real progression tier. Values are deliberately meaningful money/material sinks.
    static constexpr long long BuildingLevel2CostCopper = 26000;
    static constexpr int BuildingLevel2Days = 7;
    static constexpr int BuildingLevel2MaxBeds = 5;
    static constexpr int BuildingLevel2ModuleCapacity = 6;

    // Structural tiers 3, 4 and 5 (final cap = 5).
    static constexpr long long BuildingLevel3CostCopper = 48000;
    static constexpr int BuildingLevel3Days = 10;
    static constexpr int BuildingLevel3MaxBeds = 8;
    static constexpr int BuildingLevel3ModuleCapacity = 9;

    static constexpr long long BuildingLevel4CostCopper = 92000;
    static constexpr int BuildingLevel4Days = 14;
    static constexpr int BuildingLevel4MaxBeds = 12;
    static constexpr int BuildingLevel4ModuleCapacity = 13;

    static constexpr long long BuildingLevel5CostCopper = 165000;
    static constexpr int BuildingLevel5Days = 18;
    static constexpr int BuildingLevel5MaxBeds = 15;
    static constexpr int BuildingLevel5ModuleCapacity = 17;

    static constexpr long long ExtraBedCostCopper = 4500;
    static constexpr int ExtraBedDays = 2;

    static constexpr long long QuestBoardLevel2CostCopper = 12000;
    static constexpr int QuestBoardLevel2Days = 3;
    static constexpr long long QuestBoardLevel3CostCopper = 22000;
    static constexpr int QuestBoardLevel3Days = 5;
    static constexpr long long QuestBoardLevel4CostCopper = 38000;
    static constexpr int QuestBoardLevel4Days = 7;

    static constexpr long long MissionChestLevel1CostCopper = 9000;
    static constexpr int MissionChestLevel1Days = 2;
    static constexpr long long MissionChestLevel1CapacityCopper = 2500;
    static constexpr long long MissionChestLevel2CostCopper = 16000;
    static constexpr int MissionChestLevel2Days = 4;
    static constexpr long long MissionChestLevel2CapacityCopper = 8000;
    static constexpr long long MissionChestLevel3CostCopper = 28000;
    static constexpr int MissionChestLevel3Days = 5;
    static constexpr long long MissionChestLevel3CapacityCopper = 20000;

    static constexpr long long CommonRoomBarLevel1CostCopper = 10500;
    static constexpr int CommonRoomBarLevel1Days = 3;
    static constexpr long long CommonRoomBarLevel2CostCopper = 18000;
    static constexpr int CommonRoomBarLevel2Days = 4;
    static constexpr long long CommonRoomBarVisitCostCopper = 35;

    static constexpr long long ComfortDecorLevel1CostCopper = 7500;
    static constexpr int ComfortDecorLevel1Days = 2;
    static constexpr long long ComfortDecorLevel2CostCopper = 14500;
    static constexpr int ComfortDecorLevel2Days = 3;
    static constexpr long long ForgeWorkshopLevel1CostCopper = 18000;
    static constexpr int ForgeWorkshopLevel1Days = 4;
    static constexpr long long ForgeWorkshopLevel2CostCopper = 26000;
    static constexpr int ForgeWorkshopLevel2Days = 5;

    static constexpr long long AlchemyWorkshopCostCopper = 20000;
    static constexpr int AlchemyWorkshopDays = 4;
    static constexpr long long InfirmaryModuleCostCopper = 18500;
    static constexpr int InfirmaryModuleDays = 4;
    static constexpr long long ArcaneLibraryCostCopper = 19000;
    static constexpr int ArcaneLibraryDays = 4;
    static constexpr long long TrainingHallCostCopper = 19500;
    static constexpr int TrainingHallDays = 4;
    static constexpr long long LogisticsDepotCostCopper = 17000;
    static constexpr int LogisticsDepotDays = 3;

    static constexpr long long InfirmaryCareCostCopper = 140;
    static constexpr long long TrainingHallDrillCostCopper = 200;
    static constexpr long long LogisticsRationCostCopper = 28;
    static constexpr long long RecruitSpecialtyTrainingCostCopper = 450;
    static constexpr long long IntercityConvoyCargoCostCopper = 400;
    static constexpr int IntercityConvoyCooldownDays = 5;
    static constexpr long long CelebrationBaseCostCopper = 900;
    static constexpr long long CelebrationBarDiscountCopper = 150;
    static constexpr long long CelebrationBarLevel2ExtraDiscountCopper = 120;
    static constexpr int CelebrationCooldownDays = 14;
    static constexpr int CelebrationLevel2CooldownDays = 11;
    static constexpr int RivalryCooldownDays = 21;

    static ClanHeadquartersStatus statusFor(const Player& player);
    static ClanHeadquartersUpgradeStatus upgradeStatusFor(const Player& player);

    static std::vector<ClanHeadquartersMaterialRequirement> baseConstructionMaterials();
    static std::vector<ClanHeadquartersMaterialRequirement> upgradeMaterials(ClanHeadquartersUpgradeKind kind);
    static std::vector<ClanHeadquartersMaterialRequirement> upgradeMaterials(const Player& player, ClanHeadquartersUpgradeKind kind);
    static long long upgradeCostCopper(ClanHeadquartersUpgradeKind kind);
    static long long upgradeCostCopper(const Player& player, ClanHeadquartersUpgradeKind kind);
    static int upgradeDurationDays(ClanHeadquartersUpgradeKind kind);
    static int upgradeDurationDays(const Player& player, ClanHeadquartersUpgradeKind kind);
    static std::string upgradeDisplayName(ClanHeadquartersUpgradeKind kind);

    static bool canStartConstruction(const Player& player, std::string& reason);
    static bool startConstruction(Player& player, std::string& reason);
    static bool completeConstructionIfReady(Player& player);

    static bool canStartUpgrade(const Player& player, ClanHeadquartersUpgradeKind kind, std::string& reason);
    static bool startUpgrade(Player& player, ClanHeadquartersUpgradeKind kind, std::string& reason);
    static bool completeUpgradeIfReady(Player& player, std::string* completionMessage = nullptr);

    static std::vector<std::string> eligibleRecruitNames(const Player& player);
    static std::vector<std::string> residentRecruitNames(const Player& player);
    static bool isResidentRecruit(const Player& player, const std::string& recruitName);
    static bool assignRecruit(Player& player, const std::string& recruitName, std::string& reason);
    static bool removeRecruit(Player& player, const std::string& recruitName, std::string& reason);

    static bool collectMissionChest(Player& player, long long& collectedCopper, std::string& reason);
    static bool useCommonRoomBar(Player& player, int& healedHp, long long& paidCopper, std::string& reason);
    static bool setBarTheme(Player& player, ClanBarTheme theme, std::string& reason);
    static std::string barThemeLabel(ClanBarTheme theme);

    // Global clan specialization (available from HQ level 3+)
    static std::string clanSpecializationLabel(ClanSpecialization spec);
    static std::string clanSpecializationSummary(ClanSpecialization spec);
    static bool canChooseClanSpecialization(const Player& player, std::string& reason);
    static bool chooseClanSpecialization(Player& player, ClanSpecialization spec, std::string& reason);

    // Specialized HQ module services (Infirmary, Library, Training Hall, Logistics)
    static bool useInfirmaryCare(Player& player, int& healedHp, long long& paidCopper, std::string& reason);
    static bool useArcaneLibraryStudy(Player& player, std::vector<std::string>& outLines, std::string& reason);
    static bool useTrainingHallSession(Player& player, ActionMasteryKind focus, std::vector<std::string>& outLines, std::string& reason);
    static bool buyLogisticsRations(Player& player, int quantity, long long& paidCopper, std::string& reason);

    // Resident recruit field specialties (trained via HQ Training Hall / Arcane Library)
    static std::string recruitSpecialtyLabel(ClanRecruitFieldSpecialty spec);
    static ClanRecruitFieldSpecialty residentSpecialtyFor(const Player& player, const std::string& recruitName);
    static bool trainResidentSpecialty(Player& player, const std::string& recruitName, ClanRecruitFieldSpecialty spec, std::string& reason);

    // Intercity clan convoys (via Logistics Depot, real road-incident risk)
    static bool canDispatchIntercityConvoy(const Player& player, const std::string& destinationCityId, std::string& reason);
    static bool dispatchIntercityConvoy(Player& player, const std::string& destinationCityId, ClanConvoyReport& report, std::string& reason);

    // Rare, telegraphed clan rivalries (never weekly spam; always warned first)
    static ClanRivalryStatus rivalryStatusFor(const Player& player);
    static bool maybeTelegraphRivalry(Player& player, std::string& noticeOut);
    static bool resolveRivalry(Player& player, ClanRivalryResolutionKind resolution, std::vector<std::string>& outLines, std::string& reason);

    static long long celebrationCostCopper(const Player& player);
    static bool canOrganizeCelebration(const Player& player, std::string& reason);
    static bool organizeCelebration(Player& player, ClanHeadquartersCelebrationReport& report, std::string& reason);

    // Slow off-party progression. This deliberately grants much less XP than adventuring with the player.
    static ClanHeadquartersPassiveReport processPassiveActivity(Player& player);

    // Rich optional everyday RP life inside the Clan HQ (residents, workshops, board anecdotes, evening round)
    static bool shareHqDailyLife(Player& player, ClanHqLifeActivity activity, std::vector<std::string>& outLines, std::string& reason);
};

#endif
