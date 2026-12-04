// EN: QuestExplorationChallengeCatalog.hpp declares field micro-challenge and guild service challenge builders for exploration.
// FR: QuestExplorationChallengeCatalog.hpp déclare les catalogues de micro-épreuves de terrain et de services de guilde pour l'exploration.

#ifndef DINOTOFU_QUEST_EXPLORATION_CHALLENGE_CATALOG_HPP
#define DINOTOFU_QUEST_EXPLORATION_CHALLENGE_CATALOG_HPP

#include "core/Random.hpp"
#include "quest/Quest.hpp"

#include <string>
#include <utility>
#include <vector>

namespace QuestExplorationChallengeCatalog
{
    // EN: Describes a field micro-challenge triggered during biome exploration.
    // FR: Décrit une micro-épreuve de terrain déclenchée pendant l'exploration d'un biome.
    struct ExplorationFieldChallenge
    {
        std::string id;
        std::string title;
        std::string question;
        std::vector<std::pair<int, std::string>> options;
        int correctChoice = 1;
        std::string successLine;
        std::string failureLine;
        int cooldownDays = 2;
        std::string category = "terrain";
    };

    // EN: Describes a guild or merchant service micro-challenge (optionally with a two-step unusual document check).
    // FR: Décrit une épreuve de service de guilde ou de marchand (avec vérification optionnelle de document inhabituel).
    struct GuildServiceChallenge
    {
        GuildServiceChallenge(
            std::string challengeTitle,
            std::string challengeQuestion,
            std::vector<std::pair<int, std::string>> challengeOptions,
            int challengeCorrectChoice,
            std::string challengeSuccessLine,
            std::string challengeFailureLine
        )
            : title(std::move(challengeTitle)),
              question(std::move(challengeQuestion)),
              options(std::move(challengeOptions)),
              correctChoice(challengeCorrectChoice),
              successLine(std::move(challengeSuccessLine)),
              failureLine(std::move(challengeFailureLine))
        {
        }

        std::string title;
        std::string question;
        std::vector<std::pair<int, std::string>> options;
        int correctChoice = 1;
        std::string successLine;
        std::string failureLine;
        std::string id;
        std::string family;
        bool unusualDocument = false;
        std::string handlingQuestion;
        std::vector<std::pair<int, std::string>> handlingOptions;
        int correctHandlingChoice = 0;
        std::string handlingSuccessLine;
        std::string handlingFailureLine;
    };

    // EN: Builds the pool of field challenges tailored to the explored biome.
    // FR: Construit la liste d'épreuves de terrain adaptées au biome exploré.
    std::vector<ExplorationFieldChallenge> buildExplorationFieldChallenges(const std::string& biomeName);

    // EN: Builds the pool of service challenges tailored to the active guild/NPC service quest.
    // FR: Construit la liste d'épreuves de service adaptées à la quête active de guilde ou de PNJ.
    std::vector<GuildServiceChallenge> buildGuildServiceChallenges(
        Quest& quest,
        const std::string& questText,
        Random& random,
        std::vector<GuildServiceChallenge>& merchantSelectedChallenges
    );
}

#endif
