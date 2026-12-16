// EN: ClanAlchemistSystem.cpp implements the persistent Clan HQ Alchemist artisan and material-backed potion crafting.
// FR: ClanAlchemistSystem.cpp implémente l'alchimiste persistant du QG de clan et la préparation de potions à partir de vrais matériaux.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#include "world/clan/ClanAlchemistSystem.hpp"

#include "core/CanonicalJournalUtils.hpp"
#include "entity/Player.hpp"
#include "item/Inventory.hpp"
#include "item/consumable/ConsumableCatalog.hpp"
#include "world/clan/ClanHeadquartersSystem.hpp"

#include <algorithm>
#include <cstdint>
#include <sstream>
#include <vector>

namespace
{
    using CanonicalJournalUtils::findRecord;
    using CanonicalJournalUtils::recordCount;
    using CanonicalJournalUtils::stringField;

    using CanonicalJournalUtils::stableHash;

    ClanAlchemistSpecialization specializationFromId(const std::string& id)
    {
        if (id == "field_remedies") return ClanAlchemistSpecialization::FieldRemedies;
        if (id == "combat_tonics") return ClanAlchemistSpecialization::CombatTonics;
        if (id == "extract_refining") return ClanAlchemistSpecialization::ExtractRefining;
        return ClanAlchemistSpecialization::None;
    }

    std::string specializationId(ClanAlchemistSpecialization spec)
    {
        switch (spec)
        {
            case ClanAlchemistSpecialization::FieldRemedies: return "field_remedies";
            case ClanAlchemistSpecialization::CombatTonics: return "combat_tonics";
            case ClanAlchemistSpecialization::ExtractRefining: return "extract_refining";
            case ClanAlchemistSpecialization::None: break;
        }
        return "none";
    }
}

std::string ClanAlchemistSystem::candidateNameFor(const Player& player)
{
    static const std::vector<std::string> firstNames = {
        "Mireille", "Térence", "Solène", "Gaspard", "Nadia", "Benoît", "Ophélie", "Yanis"
    };
    static const std::vector<std::string> surnames = {
        "Clairherbe", "Verrerie", "Saugegrise", "Alambic", "Limpide", "Moussefine", "Cendrebleue", "Rameau"
    };
    const std::string seed = player.getName() + ":" + ClanHeadquartersSystem::statusFor(player).cityId + ":alchemist";
    const std::uint32_t h1 = stableHash(seed);
    const std::uint32_t h2 = stableHash(seed + ":surname");
    return firstNames[h1 % firstNames.size()] + " " + surnames[h2 % surnames.size()];
}

int ClanAlchemistSystem::experienceRequiredForLevel(int level)
{
    switch (level)
    {
        case 1: return 0;
        case 2: return 4;
        case 3: return 10;
        case 4: return 20;
        case 5: return 34;
        default: return 34;
    }
}

int ClanAlchemistSystem::friendDiscountPercentForSkill(int skillLevel)
{
    if (skillLevel <= 1) return 5;
    if (skillLevel == 2) return 10;
    if (skillLevel == 3) return 14;
    if (skillLevel == 4) return 18;
    return 22;
}

std::string ClanAlchemistSystem::specializationLabel(ClanAlchemistSpecialization specialization)
{
    switch (specialization)
    {
        case ClanAlchemistSpecialization::FieldRemedies: return "Remèdes de terrain (soins plus économiques)";
        case ClanAlchemistSpecialization::CombatTonics: return "Toniques de combat (élixirs et antidotes plus rapides)";
        case ClanAlchemistSpecialization::ExtractRefining: return "Raffinage d'extraits (économie de matériaux et meilleur prix d'ami)";
        case ClanAlchemistSpecialization::None: break;
    }
    return "Aucune spécialisation";
}

ClanAlchemistStatus ClanAlchemistSystem::statusFor(const Player& player)
{
    ClanAlchemistStatus status;
    const ClanHeadquartersStatus hq = ClanHeadquartersSystem::statusFor(player);
    status.workshopAvailable = hq.built && hq.alchemyWorkshopLevel > 0;
    if (!status.workshopAvailable) return status;

    const PlayerJournalRecord* hired = findRecord(player, "clan_hq_alchemist_state", "hired");
    if (hired == nullptr || hired->count <= 0) return status;

    status.hired = true;
    status.name = stringField(hired->label, "name", candidateNameFor(player));
    status.experience = std::max(0, recordCount(player, "clan_hq_alchemist_xp", "experience"));
    status.jobsCompleted = std::max(0, recordCount(player, "clan_hq_alchemist_jobs", "completed"));
    status.skillLevel = 1;
    for (int lv = 2; lv <= MaxSkillLevel; ++lv)
    {
        if (status.experience >= experienceRequiredForLevel(lv))
        {
            status.skillLevel = lv;
        }
    }
    status.nextLevelExperience = status.skillLevel < MaxSkillLevel
        ? experienceRequiredForLevel(status.skillLevel + 1)
        : experienceRequiredForLevel(MaxSkillLevel);

    const PlayerJournalRecord* specRec = findRecord(player, "clan_hq_alchemist_specialization", "chosen");
    if (specRec != nullptr && specRec->count > 0)
    {
        status.specialization = specializationFromId(stringField(specRec->label, "spec", "none"));
    }
    status.specializationLabel = specializationLabel(status.specialization);
    status.specializationChoiceAvailable = status.skillLevel >= 3 && status.specialization == ClanAlchemistSpecialization::None;

    int discount = friendDiscountPercentForSkill(status.skillLevel);
    if (status.specialization == ClanAlchemistSpecialization::ExtractRefining) discount += 4;
    if (hq.clanSpecialization == ClanSpecialization::ArtisanCircle) discount += 5;
    status.friendDiscountPercent = std::min(30, discount);
    return status;
}

bool ClanAlchemistSystem::canHire(const Player& player, std::string& reason)
{
    const ClanHeadquartersStatus hq = ClanHeadquartersSystem::statusFor(player);
    if (!hq.built || hq.alchemyWorkshopLevel <= 0)
    {
        reason = "Construis d'abord l'atelier d'alchimie du QG.";
        return false;
    }
    if (player.getCurrentCityId() != hq.cityId)
    {
        reason = "Le recrutement d'un alchimiste se fait dans la ville du QG.";
        return false;
    }
    if (statusFor(player).hired)
    {
        reason = "Un alchimiste travaille déjà dans l'atelier du clan.";
        return false;
    }
    if (player.getInventory().getTotalCopper() < HireCostCopper)
    {
        reason = "Fonds insuffisants pour recruter et installer l'alchimiste du clan.";
        return false;
    }
    reason = "Tu peux recruter " + candidateNameFor(player) + " pour tenir l'atelier d'alchimie.";
    return true;
}

bool ClanAlchemistSystem::hire(Player& player, std::string& reason)
{
    if (!canHire(player, reason)) return false;
    if (!player.getInventory().spendCopper(HireCostCopper))
    {
        reason = "Le paiement du recrutement a échoué.";
        return false;
    }
    const std::string name = candidateNameFor(player);
    player.recordCanonicalEvent(
        "clan_hq_alchemist_state",
        "hired",
        "name=" + name + " | hired_day=" + std::to_string(player.getWorldDaysElapsed()),
        1
    );
    reason = name + " rejoint l'atelier d'alchimie du QG (niveau artisan 1).";
    return true;
}

bool ClanAlchemistSystem::canChooseSpecialization(const Player& player, std::string& reason)
{
    const ClanAlchemistStatus status = statusFor(player);
    if (!status.hired)
    {
        reason = "Aucun alchimiste n'est encore recruté au QG.";
        return false;
    }
    if (status.skillLevel < 3)
    {
        reason = "L'alchimiste doit atteindre le niveau artisan 3 pour se spécialiser.";
        return false;
    }
    if (status.specialization != ClanAlchemistSpecialization::None)
    {
        reason = "Spécialisation déjà choisie : " + status.specializationLabel + ".";
        return false;
    }
    reason = "L'alchimiste peut choisir sa spécialisation.";
    return true;
}

bool ClanAlchemistSystem::chooseSpecialization(Player& player, ClanAlchemistSpecialization specialization, std::string& reason)
{
    if (specialization == ClanAlchemistSpecialization::None)
    {
        reason = "Spécialisation invalide.";
        return false;
    }
    if (!canChooseSpecialization(player, reason)) return false;
    player.recordCanonicalEvent(
        "clan_hq_alchemist_specialization",
        "chosen",
        "spec=" + specializationId(specialization),
        1
    );
    reason = statusFor(player).name + " se spécialise désormais en : " + specializationLabel(specialization) + ".";
    return true;
}

ClanAlchemyCraftQuote ClanAlchemistSystem::quoteRecipe(const Player& player, ClanAlchemyRecipeKind recipe)
{
    ClanAlchemyCraftQuote q;
    q.recipe = recipe;
    const ClanHeadquartersStatus hq = ClanHeadquartersSystem::statusFor(player);
    const ClanAlchemistStatus status = statusFor(player);
    if (!status.workshopAvailable || !status.hired)
    {
        q.reason = "L'atelier d'alchimie requiert un alchimiste recruté au QG.";
        return q;
    }
    if (player.getCurrentCityId() != hq.cityId)
    {
        q.reason = "Les préparations d'atelier se commandent dans la ville du QG.";
        return q;
    }

    switch (recipe)
    {
        case ClanAlchemyRecipeKind::HealingPotion:
            q.itemName = "Potion de soin (atelier clan)";
            q.materialId = "bitter_healing_leaf";
            q.materialLabel = "Feuille amère de soin";
            q.materialQuantity = 2;
            q.baseCostCopper = 120;
            q.requiredSkillLevel = 1;
            break;
        case ClanAlchemyRecipeKind::AntidoteTonic:
            q.itemName = "Antidote d'atelier";
            q.materialId = "bitter_healing_leaf";
            q.materialLabel = "Feuille amère de soin";
            q.materialQuantity = 2;
            q.baseCostCopper = 140;
            q.requiredSkillLevel = 1;
            break;
        case ClanAlchemyRecipeKind::ManaElixir:
            q.itemName = "Élixir de mana (atelier clan)";
            q.materialId = "arcane_dust";
            q.materialLabel = "Poussière arcanique";
            q.materialQuantity = 1;
            q.baseCostCopper = 220;
            q.requiredSkillLevel = 2;
            break;
        case ClanAlchemyRecipeKind::GreaterHealingPotion:
            q.itemName = "Grande potion de soin (atelier clan)";
            q.materialId = "bitter_healing_leaf";
            q.materialLabel = "Feuille amère de soin";
            q.materialQuantity = 4;
            q.baseCostCopper = 320;
            q.requiredSkillLevel = 3;
            break;
    }

    if (status.specialization == ClanAlchemistSpecialization::ExtractRefining && q.materialQuantity >= 2)
    {
        q.materialQuantity -= 1;
    }
    int discount = status.friendDiscountPercent;
    if (status.specialization == ClanAlchemistSpecialization::FieldRemedies
        && (recipe == ClanAlchemyRecipeKind::HealingPotion || recipe == ClanAlchemyRecipeKind::GreaterHealingPotion))
    {
        discount = std::min(35, discount + 8);
    }
    if (status.specialization == ClanAlchemistSpecialization::CombatTonics
        && (recipe == ClanAlchemyRecipeKind::ManaElixir || recipe == ClanAlchemyRecipeKind::AntidoteTonic))
    {
        discount = std::min(35, discount + 8);
    }
    q.friendDiscountPercent = discount;
    q.costCopper = std::max<long long>(20, q.baseCostCopper * (100 - discount) / 100);

    if (status.skillLevel < q.requiredSkillLevel)
    {
        q.reason = "Demande un alchimiste niveau " + std::to_string(q.requiredSkillLevel) + " minimum.";
        return q;
    }
    if (player.getInventory().countMaterialById(q.materialId) < q.materialQuantity)
    {
        q.reason = "Matériaux insuffisants : " + q.materialLabel + " x" + std::to_string(q.materialQuantity) + ".";
        return q;
    }
    if (player.getInventory().getTotalCopper() < q.costCopper)
    {
        q.reason = "Fonds insuffisants (" + std::to_string(q.costCopper) + " PC requis).";
        return q;
    }

    q.valid = true;
    q.reason = "Préparation disponible.";
    return q;
}

bool ClanAlchemistSystem::craftRecipe(Player& player, ClanAlchemyRecipeKind recipe, ClanAlchemyCraftQuote& result, std::string& reason)
{
    result = quoteRecipe(player, recipe);
    if (!result.valid)
    {
        reason = result.reason;
        return false;
    }
    if (!player.getInventory().spendCopper(result.costCopper))
    {
        reason = "Paiement de l'atelier refusé.";
        return false;
    }
    if (!player.getInventory().removeMaterialQuantityById(result.materialId, result.materialQuantity))
    {
        player.getInventory().earnCopper(result.costCopper);
        reason = "Matériaux indisponibles ; paiement restitué.";
        return false;
    }

    switch (recipe)
    {
        case ClanAlchemyRecipeKind::HealingPotion:
            player.getInventory().addConsumable(ConsumableCatalog::createBasicHealingPotion());
            break;
        case ClanAlchemyRecipeKind::GreaterHealingPotion:
            player.getInventory().addConsumable(ConsumableCatalog::createGreaterHealingPotion());
            break;
        case ClanAlchemyRecipeKind::ManaElixir:
            player.getInventory().addConsumable(ConsumableCatalog::createManaPotion());
            break;
        case ClanAlchemyRecipeKind::AntidoteTonic:
            player.getInventory().addConsumable(ConsumableCatalog::createAntidotePotion());
            break;
    }

    const ClanHeadquartersStatus hq = ClanHeadquartersSystem::statusFor(player);
    int xpGain = recipe == ClanAlchemyRecipeKind::GreaterHealingPotion ? 3 : 2;
    if (hq.clanSpecialization == ClanSpecialization::ArtisanCircle)
    {
        xpGain += 1;
    }
    player.recordCanonicalEvent("clan_hq_alchemist_xp", "experience", "Expérience d'alchimiste du QG", xpGain);
    player.recordCanonicalEvent("clan_hq_alchemist_jobs", "completed", "Préparation terminée : " + result.itemName, 1);

    reason = statusFor(player).name + " prépare " + result.itemName + " (" + std::to_string(result.costCopper) + " PC).";
    return true;
}
