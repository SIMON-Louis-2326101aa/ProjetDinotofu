// EN: Guild standing/rank progression, balanced quest rewards, Prunigil merchant trust follow-ups, and legendary merchant encounters.
// FR: Progression de rang/pastille de guilde, récompenses équilibrées de quêtes, suivi de confiance Prunigil et rencontres de marchands légendaires.

#pragma once

#include "core/Random.hpp"
#include "entity/Player.hpp"
#include "quest/Quest.hpp"

#include <string>
#include <vector>

namespace QuestGuildStandingSupport
{
    struct GuildStanding
    {
        std::string rank = "F";
        std::string pellet = "verte";
        int completedGuildContracts = 0;
        int completedSimpleGuildContracts = 0;
        int failedGuildContracts = 0;
        int failedPersonalRequests = 0;
        int rawFailureScore = 0;
        int rehabilitationCredits = 0;
        int effectiveFailureScore = 0;
        int maxAllowedRankPower = 2;
    };

    std::string questStateText(const Quest& quest);
    bool heroVillagerProgressGateIsOpen(const Player& player);
    GuildStanding guildStandingForPlayer(const Player& player);
    bool isGuildQuestRankAllowedForStanding(const Player& player, const Quest& quest, const GuildStanding& standing);
    int guildActiveQuestLimitForStanding(const GuildStanding& standing);
    int guildBoardOfferBonusForStanding(const GuildStanding& standing);
    std::vector<std::string> guildStandingSummaryLines(const Player& player);
    void applyGuildStandingRewards(Player& player, std::vector<std::string>& resultLines);

    int balancedQuestExperience(const Quest& quest);
    int balancedQuestGold(const Quest& quest);
    std::string questRewardText(const Quest& quest);
    std::string countedHuntQuestLine(const Quest& quest);
    std::vector<std::string> guildServiceTrialLines(const Quest& quest);

    int prunigilTrustScore(const Player& player);
    std::string prunigilTrustRankLabel(int score);
    std::string prunigilNextMilestoneLine(int score);
    void grantPrunigilProgressRewards(Player& player, std::vector<std::string>& lines);
    bool maybeAddMerchantFollowUp(Player& player, const Quest& sourceQuest, std::vector<std::string>& lines);
    bool maybeAddBobMauriceFollowUp(Player& player, const Quest& sourceQuest, std::vector<std::string>& lines);
}
