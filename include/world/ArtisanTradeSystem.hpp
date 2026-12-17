// EN: ArtisanTradeSystem.hpp implements dedicated trade-job gameplay for Artisan classes (custom client commissions, workshop rank progression, and daily self-maintenance).
// FR: ArtisanTradeSystem.hpp implémente le gameplay spécial métier pour les classes d'Artisans (commandes clients sur mesure, rangs d'atelier et entretien personnel quotidien).

#ifndef INCLUDE_WORLD_ARTISANTRADESYSTEM_HPP
#define INCLUDE_WORLD_ARTISANTRADESYSTEM_HPP

#include <string>
#include <vector>

class Player;

struct ArtisanCommission
{
    std::string id;
    std::string clientName;
    std::string tradeBranch;
    std::string title;
    std::string description;
    int basePayCopper = 65;
    int baseXp = 35;
    int difficultyDc = 12;
    std::string primaryStat = "INT"; // INT, DEX, FOR, SAG
};

struct ArtisanWorkResult
{
    bool completed = false;
    bool masterwork = false;
    int copperEarned = 0;
    int xpEarned = 0;
    std::vector<std::string> lines;
};

class ArtisanTradeSystem
{
public:
    static constexpr int MaxCommissionsPerDay = 2;

    static bool isArtisanClass(const std::string& className);
    static bool isArtisanPlayer(const Player& player);
    static std::string tradeBranchLabel(const std::string& className);

    static int completedCommissionsCount(const Player& player);
    static std::string artisanRankLabel(const Player& player);
    static int commissionsDoneToday(const Player& player);

    static std::vector<ArtisanCommission> dailyCommissionsFor(const Player& player, const std::string& cityId);

    // methodChoice: 1 = Finition minutieuse (stat check -> masterwork bonus), 2 = Travail fiable standard, 3 = Cadence rapide
    static ArtisanWorkResult fulfillCommission(
        Player& player,
        const ArtisanCommission& commission,
        int methodChoice
    );

    static bool performDailyWorkshopMaintenance(Player& player, std::vector<std::string>& outLines);

    static void openArtisanTradeMenu(Player& player, const std::string& cityId);
};

#endif
