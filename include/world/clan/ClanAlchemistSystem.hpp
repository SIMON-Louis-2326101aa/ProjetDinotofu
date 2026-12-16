// EN: ClanAlchemistSystem.hpp manages the persistent Clan HQ Alchemist artisan, skill progression, specializations, and potion crafting.
// FR: ClanAlchemistSystem.hpp gère l'alchimiste persistant du QG de clan, sa progression, ses spécialisations et la préparation de potions.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#ifndef INCLUDE_WORLD_CLAN_CLANALCHEMISTSYSTEM_HPP
#define INCLUDE_WORLD_CLAN_CLANALCHEMISTSYSTEM_HPP

#include <string>
#include <vector>

class Player;

enum class ClanAlchemistSpecialization
{
    None,
    FieldRemedies,
    CombatTonics,
    ExtractRefining
};

enum class ClanAlchemyRecipeKind
{
    HealingPotion,
    GreaterHealingPotion,
    ManaElixir,
    AntidoteTonic
};

struct ClanAlchemistStatus
{
    bool workshopAvailable = false;
    bool hired = false;
    std::string name;
    int skillLevel = 0;
    int experience = 0;
    int jobsCompleted = 0;
    int nextLevelExperience = 0;
    ClanAlchemistSpecialization specialization = ClanAlchemistSpecialization::None;
    std::string specializationLabel;
    int friendDiscountPercent = 0;
    bool specializationChoiceAvailable = false;
};

struct ClanAlchemyCraftQuote
{
    bool valid = false;
    ClanAlchemyRecipeKind recipe = ClanAlchemyRecipeKind::HealingPotion;
    std::string itemName;
    std::string materialId;
    std::string materialLabel;
    int materialQuantity = 0;
    long long baseCostCopper = 0;
    long long costCopper = 0;
    int friendDiscountPercent = 0;
    int requiredSkillLevel = 1;
    std::string reason;
};

class ClanAlchemistSystem
{
public:
    static constexpr long long HireCostCopper = 3600;
    static constexpr int MaxSkillLevel = 5;

    static ClanAlchemistStatus statusFor(const Player& player);
    static std::string candidateNameFor(const Player& player);
    static int experienceRequiredForLevel(int level);
    static int friendDiscountPercentForSkill(int skillLevel);
    static std::string specializationLabel(ClanAlchemistSpecialization specialization);

    static bool canHire(const Player& player, std::string& reason);
    static bool hire(Player& player, std::string& reason);
    static bool canChooseSpecialization(const Player& player, std::string& reason);
    static bool chooseSpecialization(Player& player, ClanAlchemistSpecialization specialization, std::string& reason);

    static ClanAlchemyCraftQuote quoteRecipe(const Player& player, ClanAlchemyRecipeKind recipe);
    static bool craftRecipe(Player& player, ClanAlchemyRecipeKind recipe, ClanAlchemyCraftQuote& result, std::string& reason);
};

#endif
