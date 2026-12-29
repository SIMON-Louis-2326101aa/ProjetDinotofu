// EN: TitleCatalog.hpp centralizes character title definitions and reveal rules.
// FR: TitleCatalog.hpp centralise les définitions de titres de personnage et les règles de révélation.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#ifndef INCLUDE_PROGRESSION_TITLECATALOG_HPP
#define INCLUDE_PROGRESSION_TITLECATALOG_HPP

#include <string>
#include <vector>

namespace TitleCatalog
{
    enum class TitleRarity
    {
        Common,
        Uncommon,
        Rare,
        Epic,
        Legendary,
        Mythic
    };

    enum class TitleDifficulty
    {
        Easy,
        Normal,
        Hard,
        Extreme,
        GameMasterChallenge
    };

    struct GuildTrophyRewardSpec
    {
        std::string titleName;
        std::string rewardId;
        int copperReward = 0;
        std::string souvenirItemId;
        std::string souvenirItemName;
        std::string rpDeliveryLine;
    };

    struct TitleDefinition
    {
        std::string name;
        std::string category;
        std::string unlockHint;
        std::string effect;
        bool visibleBeforeUnlock = false;
        bool requiredForUltimate = true;
        std::string ultimateAlternativeGroup;
    };

    const std::vector<TitleDefinition>& availableTitleDefinitions();
    std::string catalogVersion();
    std::string primaryCategoryName(const std::string& rawCategory);
    std::string canonicalizeTitleName(const std::string& titleName);
    const TitleDefinition* findTitleDefinition(const std::string& titleName);
    std::string unlockHintFor(const std::string& titleName);
    std::string effectFor(const std::string& titleName);
    bool isVisibleBeforeUnlock(const std::string& titleName);
    TitleRarity rarityFor(const std::string& titleName);
    TitleDifficulty difficultyFor(const std::string& titleName);
    std::string rarityLabel(TitleRarity rarity);
    std::string difficultyLabel(TitleDifficulty difficulty);
    std::string rarityColorHex(TitleRarity rarity);
    std::string difficultyColorHex(TitleDifficulty difficulty);
    std::string rarityAndDifficultyBadge(const std::string& titleName);
    const std::vector<GuildTrophyRewardSpec>& guildTrophyRewards();
    const GuildTrophyRewardSpec* findGuildTrophyReward(const std::string& titleName);
    bool hasAllUltimatePrerequisites(const std::vector<std::string>& ownedTitles);
    std::string accountUltimateOfUltimatesTitleName();
    bool isRequiredForAccountUltimateOfUltimates(const TitleDefinition& definition);
    bool hasAllAccountUltimateOfUltimatesPrerequisites(const std::vector<std::string>& accountOwnedTitles);
}

#endif
