// EN: Core Player state: constructors, preferences, titles, identity/appearance, canonical journal, and exploration history.
// FR: État central de Player : constructeurs, préférences, titres, identité/apparence, journal canonique et historique d'exploration.
// EN: Specialized responsibilities live in src/entity/player/ (skills, city storage, curses/blessings, world time, boss registry, progression/display).
// FR: Les responsabilités spécialisées vivent dans src/entity/player/ (compétences, coffre, malédictions/bénédictions, temps du monde, boss, progression/affichage).

#include "entity/Player.hpp"
#include "entity/player/PlayerUiSupport.hpp"
#include "progression/language/LanguageSystem.hpp"
#include "economy/EconomyBalance.hpp"
#include "core/VersionInfo.hpp"
#include "economy/Money.hpp"
#include "economy/GuildFinanceSystem.hpp"

#include "item/weapon/WeaponCatalog.hpp"
#include "item/armor/ArmorCatalog.hpp"
#include "item/consumable/ConsumableCatalog.hpp"
#include "item/material/MaterialCatalog.hpp"
#include "progression/DifficultyRules.hpp"
#include "progression/DndSystem.hpp"
#include "progression/Level.hpp"
#include "progression/TitleCatalog.hpp"
#include "progression/TitleProgressSystem.hpp"
#include "save/SaveManager.hpp"
#include "character/RaceCatalog.hpp"
#include "combat/system/CombatClassSystem.hpp"
#include "interface/menu/common/MessageScreen.hpp"
#include "item/equipment/EquipmentWeightRules.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <random>
#include <sstream>
#include <tuple>
#include <vector>


namespace
{

    bool canonicalCategoryIsLocalScoped(const std::string& category)
    {
        static const std::vector<std::string> localCategories = {
            "pnj_servis", "types_quetes_completees", "lieux_visites", "coffres",
            "reputation_locale_positive", "reputation_locale_negative",
            "services_locaux_reussis", "services_locaux_echoues", "avertissements_locaux", "rehabilitations_locales",
            "quetes_reussies", "quetes_echouees", "quetes_personnage_important",
            "consultations_comptoir_mercenaire", "participation_recrues",
            "fuites_ennemies", "fugitifs_signales", "rivaux_confirmes", "rumeurs_rivaux",
            "primes_capturees_vivantes", "primes_resolutions_mortelles", "primes_traques_bruyantes",
            "primes_evasions_cibles", "reactions_reseaux_primes",
            "securite_coffres", "alertes_pillage_coffres", "defenses_coffres_reussies", "defenses_coffres_echouees", "pillages_coffres_non_defendus"
        };
        return std::find(localCategories.begin(), localCategories.end(), category) != localCategories.end();
    }

    bool canonicalCategoryIsNarrativePersistent(const std::string& category)
    {
        static const std::vector<std::string> protectedCategories = {
            "rivaux_potentiels", "rivaux_confirmes", "rumeurs_rivaux", "destin_instable", "serments_eglise", "serments_rompus",
            "objets_avec_memoire", "cicatrices", "traumatismes", "heritage", "tombes",
            "techniques_combinees_alliees", "serments_fragilises",
            "resistance_spirituelle_lethale", "survies_lethales_esprit",
            "team_leadership_state", "team_membership_history",
            "team_employment_state", "team_employment_history", "team_employment_payments",
            "team_employment_missions_assigned", "team_employment_missions_completed", "team_employment_missions_failed",
            "team_employer_roster_state", "team_employer_roster_vitals", "team_employer_roster_progress", "team_employer_roster_history",
            "team_employer_member_mood", "team_employer_after_action_reports",
            "team_employer_share_thefts", "team_employer_share_deliveries",
            "team_employer_post_ko_victories", "team_employer_post_ko_extractions",
            "parts_joueur_a_remettre_equipe_employeuse",
            "cheat_code_usage", "secret_code_usage", "cheat_effects", "protocoles_secrets", "reapers13_knowledge",
            "guild_finance_deposits", "guild_finance_withdrawals", "guild_finance_membership",
            "guild_finance_overdraft_draws", "guild_finance_overdraft_repayments", "guild_finance_credit_services",
            "guild_finance_loan_principals", "guild_finance_loan_initial_totals", "guild_finance_loan_term_weeks",
            "guild_finance_loan_base_rates", "guild_finance_loan_long_surcharges", "guild_finance_loan_auto",
            "guild_finance_loan_repayments", "guild_finance_loan_extension_weeks", "guild_finance_loan_extension_rates",
            "guild_finance_loan_extension_fees", "guild_finance_loan_overdue", "guild_finance_loan_closed",
            "guild_finance_loan_closed_on_time",
            "hestia_companion_config", "hestia_companion_training", "hestia_companion_choices", "hestia_artefact_state",
            "hestia_residence", "hestia_visites",
            "logement_principal", "loyers_logement_payes", "repos_maison", "mariage_pnj", "mariage_joueur",
            "clan_hq_construction", "clan_hq_state", "clan_hq_investment", "clan_hq_modules",
            "clan_hq_building_expansions", "clan_hq_extra_beds", "clan_hq_quest_board_upgrades",
            "clan_hq_mission_chest_upgrades", "clan_hq_mission_chest_deposits", "clan_hq_mission_chest_withdrawals",
            "clan_hq_common_room_bar_upgrades", "clan_hq_bar_visits", "clan_hq_social_moments",
            "clan_hq_comfort_decor_upgrades", "clan_hq_furnishings", "clan_hq_festivals",
            "clan_hq_festival_participants", "clan_hq_festive_morale", "clan_hq_festive_morale_consumed",
            "clan_hq_forge_workshop_upgrades", "clan_hq_blacksmith_hires", "clan_hq_artisans_joined",
            "clan_hq_blacksmith_contracts", "clan_hq_blacksmith_xp", "clan_hq_blacksmith_jobs",
            "clan_hq_blacksmith_payments", "clan_hq_blacksmith_milestones", "clan_hq_blacksmith_specializations",
            "clan_hq_blacksmith_friend_discounts",
            "clan_hq_upgrade_jobs_started", "clan_hq_upgrade_jobs_completed",
            "clan_hq_members_joined", "clan_hq_members_left", "clan_hq_passive_clock", "clan_hq_missions_completed"
        };
        return std::find(protectedCategories.begin(), protectedCategories.end(), category) != protectedCategories.end();
    }

    std::string normalizeLegacyTitleName(const std::string& title)
    {
        return TitleCatalog::canonicalizeTitleName(title);
    }

}

Player::Player() : Entity()
{
    level = 1;
    experience = 0;
    currentMana = 0;
    manaExhaustionTurns = 0;
    equippedWeaponIndex = -1;
    equippedArmorIndex = -1;
    cityVaultPurchased = false;
    cityVaultLevel = 0;
    cityVaultPlaceOptimized = false;
    cityVaultPreparedStorage = false;
    cityVaultSecurityDaysRemaining = 0;
    cityVaultRaidPending = false;
    cityVaultRaidDeadlineDay = -1;
    cityVaultLastRaidCheckDay = -1;
    backpackTier = 0;
    currentCityId = "valebrume";
    registeredGuildCityIds.clear();
    race = CharacterRace::Human;
    unspentAttributePoints = 0;
    daggerKillProgress = 0;
    bowKillProgress = 0;
    bareHandKillProgress = 0;
    staffKillProgress = 0;
    swordKillProgress = 0;
    axeKillProgress = 0;
    hammerKillProgress = 0;
    spearKillProgress = 0;

    combatsStarted = 0;
    worldDaysElapsed = 0;
    worldDayProgressUnits = 0;
    activeCurses.clear();
    blessingInventory.clear();
    localSubscriptionRenewalPaidThisWeek = 0;
    pendingWorldTimeReportLines.clear();
    victories = 0;
    defeats = 0;
    escapes = 0;
    escapeOpeningProgress = 0;
    successfulEscapeOpenings = 0;
    deaths = 0;
    enemiesKilled = 0;
    bossesKilled = 0;
    pvpVictories = 0;
    pvpDefeats = 0;
    pvpLethalEliminations.clear();
    unlockedBossIds = {1, 2, 3};
    recentBossIds.clear();
    defeatedBossIds.clear();
    recentBossCooldownExpiresAtDay = -1;
    rareBossDiscoveryCooldownExpiresAtDay = -1;
    bossDiscoveryLocations.assign(37, "");
    recentExplorationEventKeys.clear();
    recentExplorationChallengeKeys.clear();
    explorationSceneCooldowns.clear();
    shopPromotionPurchaseCounters.clear();
    recentCombatEquipmentUsage.clear();
    bossEquipmentSealActive = false;
    bossEquipmentSealReason = "";
    challengeCombatTrackingActive = false;
    challengeCombatConsumablesUsed = 0;
    challengeCombatSkillsUsed = 0;
    challengeCombatNonBasicAttacksUsed = 0;
    challengeCombatBasicAttacksUsed = 0;
    challengeCombatDefenseTurns = 0;
    challengeCombatTurnsTaken = 0;
    challengeCombatDamageTaken = 0;
    challengeCombatSummonActions = 0;
    challengeCombatPartySize = 1;
    challengeCombatAlivePartyCount = 1;
    zelefCorrosionPresent = false;
    zelefMaxHpStolen = 0;
    grinkaBossTheftPresent = false;
    grinkaStolenGold = 0;
    grinkaHasStolenWeapon = false;
    grinkaHasStolenArmor = false;
    cloneCharacter = false;

    alteredByCheats = false;
    godModeEnabled = false;
    infiniteConsumablesEnabled = false;
    indestructibleEquipmentEnabled = false;
    equipmentProtectionEnabled = false;
    storySkipEnabled = false;
    specialChallengeAccessUnlocked = false;

    godModeKnown = false;
    infiniteConsumablesKnown = false;
    indestructibleEquipmentKnown = false;
    equipmentProtectionKnown = false;
    storySkipKnown = false;
    specialChallengeAccessKnown = false;
    creatorMessageKnown = false;

    goldCheatUseCount = 0;
    levelCheatUseCount = 0;
    maxLevelCheatUseCount = 0;
    refundCheatUseCount = 0;
    resetCheatUseCount = 0;
    switchClassCheatUseCount = 0;
    lethalCheatAttemptCount = 0;
    worldGazeCombatsRemaining = 0;
    worldGazeMaxHpPenalty = 0;

    refundUsesRemaining = 3;
    createdAtText = VersionInfo::currentDateText();
    accumulatedRealPlaySeconds = 0;
    realPlaySessionStartedAt = std::chrono::steady_clock::now();
    createdForVersion = VersionInfo::currentVersion();
    lastAdaptedVersion = VersionInfo::currentVersion();
    creatorAccountName = "";
    currentOwnerAccountName = "";
    titles.clear();
    activeTitle = "";
    activeTitles.clear();
    interfaceHintFrequency = "faible";
    revealHiddenTitles = false;
    conciseCombatDisplay = false;
    graphicalImagesEnabled = false;
    storyChapter = 0;
    storyStep = 0;
    storyCityDevelopmentLevel = 0;
    storyModeStarted = false;
    nextAmmunitionChoiceId = "";
    lastConsumedAmmunitionId = "";
    ammunitionSelectionPolicy = "ask";
    magicMaterialSelectionPolicy = "ask";
    lootPickupPolicy = "all";
    ignoredLootCategoryIds.clear();
    ignoredLootMaterialIds.clear();
    currentMana = getMaxMana();
}

Player::Player(
    const std::string& name,
    const PlayerClass& playerClass
) : Entity(
        name,
        playerClass.getName(),
        playerClass.getMaxHp(),
        playerClass.getMinDamage(),
        playerClass.getMaxDamage(),
        playerClass.getCriticalDamage(),
        playerClass.getHealingPotionCount(),
        playerClass.getDamagePotionCount()
    )
{
    level = 1;
    experience = 0;
    currentMana = 0;
    manaExhaustionTurns = 0;
    equippedWeaponIndex = -1;
    equippedArmorIndex = -1;
    cityVaultPurchased = false;
    cityVaultLevel = 0;
    cityVaultPlaceOptimized = false;
    cityVaultPreparedStorage = false;
    cityVaultSecurityDaysRemaining = 0;
    cityVaultRaidPending = false;
    cityVaultRaidDeadlineDay = -1;
    cityVaultLastRaidCheckDay = -1;
    backpackTier = 0;
    currentCityId = "valebrume";
    registeredGuildCityIds.clear();
    race = CharacterRace::Human;
    unspentAttributePoints = 0;
    daggerKillProgress = 0;
    bowKillProgress = 0;
    bareHandKillProgress = 0;
    staffKillProgress = 0;
    swordKillProgress = 0;
    axeKillProgress = 0;
    hammerKillProgress = 0;
    spearKillProgress = 0;

    combatsStarted = 0;
    worldDaysElapsed = 0;
    worldDayProgressUnits = 0;
    activeCurses.clear();
    blessingInventory.clear();
    localSubscriptionRenewalPaidThisWeek = 0;
    pendingWorldTimeReportLines.clear();
    victories = 0;
    defeats = 0;
    escapes = 0;
    escapeOpeningProgress = 0;
    successfulEscapeOpenings = 0;
    deaths = 0;
    enemiesKilled = 0;
    bossesKilled = 0;
    pvpVictories = 0;
    pvpDefeats = 0;
    pvpLethalEliminations.clear();
    unlockedBossIds = {1, 2, 3};
    recentBossIds.clear();
    defeatedBossIds.clear();
    recentBossCooldownExpiresAtDay = -1;
    rareBossDiscoveryCooldownExpiresAtDay = -1;
    bossDiscoveryLocations.assign(37, "");
    recentExplorationEventKeys.clear();
    recentExplorationChallengeKeys.clear();
    explorationSceneCooldowns.clear();
    shopPromotionPurchaseCounters.clear();
    recentCombatEquipmentUsage.clear();
    bossEquipmentSealActive = false;
    bossEquipmentSealReason = "";
    challengeCombatTrackingActive = false;
    challengeCombatConsumablesUsed = 0;
    challengeCombatSkillsUsed = 0;
    challengeCombatNonBasicAttacksUsed = 0;
    challengeCombatBasicAttacksUsed = 0;
    challengeCombatDefenseTurns = 0;
    challengeCombatTurnsTaken = 0;
    challengeCombatDamageTaken = 0;
    challengeCombatSummonActions = 0;
    challengeCombatPartySize = 1;
    challengeCombatAlivePartyCount = 1;
    zelefCorrosionPresent = false;
    zelefMaxHpStolen = 0;
    grinkaBossTheftPresent = false;
    grinkaStolenGold = 0;
    grinkaHasStolenWeapon = false;
    grinkaHasStolenArmor = false;
    cloneCharacter = false;

    alteredByCheats = false;
    godModeEnabled = false;
    infiniteConsumablesEnabled = false;
    indestructibleEquipmentEnabled = false;
    equipmentProtectionEnabled = false;
    storySkipEnabled = false;
    specialChallengeAccessUnlocked = false;

    godModeKnown = false;
    infiniteConsumablesKnown = false;
    indestructibleEquipmentKnown = false;
    equipmentProtectionKnown = false;
    storySkipKnown = false;
    specialChallengeAccessKnown = false;
    creatorMessageKnown = false;

    goldCheatUseCount = 0;
    levelCheatUseCount = 0;
    maxLevelCheatUseCount = 0;
    refundCheatUseCount = 0;
    resetCheatUseCount = 0;
    switchClassCheatUseCount = 0;
    lethalCheatAttemptCount = 0;
    worldGazeCombatsRemaining = 0;
    worldGazeMaxHpPenalty = 0;

    refundUsesRemaining = 3;
    createdAtText = VersionInfo::currentDateText();
    accumulatedRealPlaySeconds = 0;
    realPlaySessionStartedAt = std::chrono::steady_clock::now();
    createdForVersion = VersionInfo::currentVersion();
    lastAdaptedVersion = VersionInfo::currentVersion();
    creatorAccountName = "";
    currentOwnerAccountName = "";
    titles.clear();
    activeTitle = "";
    activeTitles.clear();
    interfaceHintFrequency = "faible";
    revealHiddenTitles = false;
    conciseCombatDisplay = false;
    graphicalImagesEnabled = false;
    storyChapter = 0;
    storyStep = 0;
    storyCityDevelopmentLevel = 0;
    storyModeStarted = false;
    nextAmmunitionChoiceId = "";
    lastConsumedAmmunitionId = "";
    ammunitionSelectionPolicy = "ask";
    magicMaterialSelectionPolicy = "ask";
    lootPickupPolicy = "all";
    ignoredLootCategoryIds.clear();
    ignoredLootMaterialIds.clear();
    currentMana = getMaxMana();
}


void Player::setNextAmmunitionChoice(const std::string& ammunitionId)
{
    nextAmmunitionChoiceId = ammunitionId;
}

std::string Player::getNextAmmunitionChoice() const
{
    return nextAmmunitionChoiceId;
}

void Player::clearNextAmmunitionChoice()
{
    nextAmmunitionChoiceId.clear();
}

void Player::setLastConsumedAmmunition(const std::string& ammunitionId)
{
    lastConsumedAmmunitionId = ammunitionId;
}

std::string Player::getLastConsumedAmmunition() const
{
    return lastConsumedAmmunitionId;
}

void Player::clearLastConsumedAmmunition()
{
    lastConsumedAmmunitionId.clear();
}

void Player::setAmmunitionSelectionPolicy(const std::string& policy)
{
    ammunitionSelectionPolicy = (policy == "favorite" || policy == "auto") ? policy : "ask";
}

std::string Player::getAmmunitionSelectionPolicy() const
{
    return ammunitionSelectionPolicy.empty() ? "ask" : ammunitionSelectionPolicy;
}

void Player::setMagicMaterialSelectionPolicy(const std::string& policy)
{
    magicMaterialSelectionPolicy = (policy == "auto") ? policy : "ask";
}

std::string Player::getMagicMaterialSelectionPolicy() const
{
    return magicMaterialSelectionPolicy.empty() ? "ask" : magicMaterialSelectionPolicy;
}

void Player::setLootPickupPolicy(const std::string& policy)
{
    lootPickupPolicy = (policy == "manual" || policy == "filter") ? policy : "all";
}

std::string Player::getLootPickupPolicy() const
{
    return lootPickupPolicy.empty() ? "all" : lootPickupPolicy;
}

bool Player::isLootCategoryIgnored(const std::string& categoryId) const
{
    return std::find(ignoredLootCategoryIds.begin(), ignoredLootCategoryIds.end(), categoryId) != ignoredLootCategoryIds.end();
}

void Player::setLootCategoryIgnored(const std::string& categoryId, bool ignored)
{
    const auto it = std::find(ignoredLootCategoryIds.begin(), ignoredLootCategoryIds.end(), categoryId);
    if (ignored && it == ignoredLootCategoryIds.end()) ignoredLootCategoryIds.push_back(categoryId);
    if (!ignored && it != ignoredLootCategoryIds.end()) ignoredLootCategoryIds.erase(it);
}

const std::vector<std::string>& Player::getIgnoredLootCategoryIds() const
{
    return ignoredLootCategoryIds;
}

bool Player::isLootMaterialIgnored(const std::string& materialId) const
{
    return std::find(ignoredLootMaterialIds.begin(), ignoredLootMaterialIds.end(), materialId) != ignoredLootMaterialIds.end();
}

void Player::setLootMaterialIgnored(const std::string& materialId, bool ignored)
{
    const auto it = std::find(ignoredLootMaterialIds.begin(), ignoredLootMaterialIds.end(), materialId);
    if (ignored && it == ignoredLootMaterialIds.end()) ignoredLootMaterialIds.push_back(materialId);
    if (!ignored && it != ignoredLootMaterialIds.end()) ignoredLootMaterialIds.erase(it);
}

const std::vector<std::string>& Player::getIgnoredLootMaterialIds() const
{
    return ignoredLootMaterialIds;
}

void Player::setLoadedLootPreferences(const std::string& policy, const std::vector<std::string>& categoryIds, const std::vector<std::string>& materialIds)
{
    setLootPickupPolicy(policy);
    ignoredLootCategoryIds = categoryIds;
    ignoredLootMaterialIds = materialIds;
}

const std::string& Player::getCreatedAtText() const
{
    return createdAtText;
}

long long Player::getRealPlayTimeSeconds() const
{
    const auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::steady_clock::now() - realPlaySessionStartedAt
    ).count();
    return std::max(0LL, accumulatedRealPlaySeconds + elapsed);
}

void Player::setLoadedRealPlayTimeSeconds(long long seconds)
{
    accumulatedRealPlaySeconds = std::max(0LL, seconds);
    realPlaySessionStartedAt = std::chrono::steady_clock::now();
}

const std::string& Player::getCreatorAccountName() const
{
    return creatorAccountName;
}

const std::string& Player::getCurrentOwnerAccountName() const
{
    return currentOwnerAccountName;
}

void Player::setOwnershipMetadata(const std::string& creatorAccount, const std::string& currentOwnerAccount)
{
    creatorAccountName = creatorAccount;
    currentOwnerAccountName = currentOwnerAccount;
}

bool Player::isTournamentCharacter() const
{
    return tournamentCharacter;
}

const std::string& Player::getTournamentId() const
{
    return tournamentId;
}

const std::string& Player::getTournamentName() const
{
    return tournamentName;
}

const std::string& Player::getTournamentStartDate() const
{
    return tournamentStartDate;
}

const std::string& Player::getTournamentEndDate() const
{
    return tournamentEndDate;
}

std::string Player::getTournamentBadgeSummary() const
{
    if (!tournamentCharacter)
    {
        return "";
    }
    std::string label = tournamentName.empty() ? "Tournoi" : tournamentName;
    if (!tournamentStartDate.empty() && !tournamentEndDate.empty())
    {
        label += " (du " + tournamentStartDate + " au " + tournamentEndDate + ")";
    }
    return label;
}

void Player::setTournamentMetadata(
    bool active,
    const std::string& id,
    const std::string& name,
    const std::string& startDate,
    const std::string& endDate
)
{
    tournamentCharacter = active;
    if (!active)
    {
        tournamentId.clear();
        tournamentName.clear();
        tournamentStartDate.clear();
        tournamentEndDate.clear();
        return;
    }
    tournamentId = id;
    tournamentName = name;
    tournamentStartDate = startDate;
    tournamentEndDate = endDate;
}


const std::string& Player::getCreatedForVersion() const
{
    return createdForVersion;
}

const std::string& Player::getLastAdaptedVersion() const
{
    return lastAdaptedVersion;
}

void Player::setVersionMetadata(const std::string& createdAt, const std::string& createdFor, const std::string& lastAdapted)
{
    std::string cleanedDate = createdAt.empty() ? "Inconnue" : createdAt;
    // Sanitize legacy locale-grouped years like "27/12/2 026" or narrow no-break space "2\xE2\x80\xAF026".
    for (const std::string& sep : {std::string(" "), std::string("\xC2\xA0"), std::string("\xE2\x80\xAF")})
    {
        const std::string needle = "/2" + sep + "0";
        std::size_t pos = 0;
        while ((pos = cleanedDate.find(needle, pos)) != std::string::npos)
        {
            cleanedDate.replace(pos, needle.size(), "/20");
            pos += 3;
        }
    }
    createdAtText = cleanedDate;
    createdForVersion = createdFor.empty() ? "inconnue" : createdFor;
    lastAdaptedVersion = lastAdapted.empty() ? createdForVersion : lastAdapted;
}

const std::vector<std::string>& Player::getTitles() const
{
    return titles;
}

const std::string& Player::getActiveTitle() const
{
    return activeTitle;
}

const std::vector<std::string>& Player::getActiveTitles() const
{
    return activeTitles;
}

std::string Player::getActiveTitleSummary() const
{
    if (activeTitles.empty())
    {
        return "Aucun";
    }

    std::string summary;
    for (std::size_t i = 0; i < activeTitles.size(); ++i)
    {
        if (i > 0)
        {
            summary += " / ";
        }
        summary += activeTitles[i];
    }
    return summary;
}

const std::string& Player::getInterfaceHintFrequency() const
{
    return interfaceHintFrequency;
}

std::string Player::getInterfaceHintFrequencyLabel() const
{
    if (interfaceHintFrequency == "null")
    {
        return "null";
    }
    if (interfaceHintFrequency == "normal")
    {
        return "normal";
    }
    if (interfaceHintFrequency == "forte")
    {
        return "forte";
    }
    return "faible";
}

void Player::setInterfaceHintFrequency(const std::string& frequency)
{
    if (frequency == "null" || frequency == "faible" || frequency == "normal" || frequency == "forte")
    {
        interfaceHintFrequency = frequency;
        return;
    }

    interfaceHintFrequency = "faible";
}

bool Player::areHiddenTitlesRevealed() const
{
    return revealHiddenTitles;
}

void Player::setRevealHiddenTitles(bool enabled)
{
    revealHiddenTitles = enabled;
}

bool Player::usesConciseCombatDisplay() const
{
    return conciseCombatDisplay;
}

void Player::setConciseCombatDisplay(bool enabled)
{
    conciseCombatDisplay = enabled;
}

bool Player::areInterfaceHintsDisabled() const
{
    return interfaceHintFrequency == "null";
}

bool Player::areInterfaceHintsFrequent() const
{
    return interfaceHintFrequency == "forte";
}


bool Player::areGraphicalImagesEnabled() const
{
    return graphicalImagesEnabled;
}

std::string Player::getGraphicalImagesSettingLabel() const
{
    return graphicalImagesEnabled ? "activées en IG" : "désactivées";
}

void Player::setGraphicalImagesEnabled(bool enabled)
{
    graphicalImagesEnabled = enabled;
}

void Player::forceTerminalImagePolicy()
{
    graphicalImagesEnabled = false;
}

int Player::getStoryChapter() const
{
    return storyChapter;
}

int Player::getStoryStep() const
{
    return storyStep;
}

int Player::getStoryCityDevelopmentLevel() const
{
    return storyCityDevelopmentLevel;
}

bool Player::hasStoryModeStarted() const
{
    return storyModeStarted;
}

std::string Player::getStoryProgressLabel() const
{
    if (!storyModeStarted || storyChapter <= 0)
    {
        return "Histoire non commencée";
    }

    if (storyChapter >= 99)
    {
        return "Archives ouvertes par altération";
    }

    return "Chapitre " + std::to_string(storyChapter)
        + " | étape " + std::to_string(storyStep)
        + " | développement ville " + std::to_string(storyCityDevelopmentLevel);
}

void Player::setLoadedStoryProgress(int chapter, int step, int cityDevelopment, bool started)
{
    storyChapter = chapter < 0 ? 0 : chapter;
    storyStep = step < 0 ? 0 : step;
    storyCityDevelopmentLevel = cityDevelopment < 0 ? 0 : cityDevelopment;
    storyModeStarted = started || storyChapter > 0 || storyStep > 0 || storyCityDevelopmentLevel > 0;
}

const PlayerHomeState& Player::getHomeState() const
{
    return homeState;
}

PlayerHomeState& Player::getMutableHomeState()
{
    return homeState;
}

void Player::setLoadedHomeState(const PlayerHomeState& state)
{
    homeState = state;
}

const PlayerHestiaStoryState& Player::getHestiaStoryState() const
{
    return hestiaStoryState;
}

PlayerHestiaStoryState& Player::getMutableHestiaStoryState()
{
    return hestiaStoryState;
}

void Player::setLoadedHestiaStoryState(const PlayerHestiaStoryState& state)
{
    hestiaStoryState = state;
    hestiaStoryState.trust = std::clamp(hestiaStoryState.trust, 0, 100);
    hestiaStoryState.awakeningStage = std::clamp(hestiaStoryState.awakeningStage, 0, 3);
}

const PlayerHestiaArtifactState& Player::getHestiaArtifactState() const
{
    return hestiaArtifactState;
}

PlayerHestiaArtifactState& Player::getMutableHestiaArtifactState()
{
    return hestiaArtifactState;
}

void Player::setLoadedHestiaArtifactState(const PlayerHestiaArtifactState& state)
{
    hestiaArtifactState = state;
    hestiaArtifactState.level = std::max(1, hestiaArtifactState.level);
    hestiaArtifactState.killsTowardNextLevel = std::clamp(
        hestiaArtifactState.killsTowardNextLevel, 0, std::max(0, hestiaArtifactState.level - 1));
    if (hestiaArtifactState.level >= 16) hestiaArtifactState.secondFormUnlocked = true;
    if (hestiaArtifactState.primaryForm.empty()) hestiaArtifactState.primaryForm = "adaptive";
    if (hestiaArtifactState.activeForm != "secondary") hestiaArtifactState.activeForm = "primary";
    if (hestiaArtifactState.secondaryForm.empty() && hestiaArtifactState.activeForm == "secondary")
        hestiaArtifactState.activeForm = "primary";
    for (HestiaArtifactEssenceRecord& essence : hestiaArtifactState.absorbedEssences)
        essence.acceptedKills = std::max(0, essence.acceptedKills);
}

bool Player::startStoryMode()
{
    bool changed = false;
    if (!storyModeStarted)
    {
        storyModeStarted = true;
        changed = true;
    }
    if (storyChapter < 1)
    {
        storyChapter = 1;
        changed = true;
    }
    if (storyStep < 1)
    {
        storyStep = 1;
        changed = true;
    }
    if (storyCityDevelopmentLevel < 1)
    {
        storyCityDevelopmentLevel = 1;
        changed = true;
    }
    return changed;
}

bool Player::setStoryProgress(int chapter, int step, int cityDevelopment)
{
    const int normalizedChapter = chapter < 0 ? 0 : chapter;
    const int normalizedStep = step < 0 ? 0 : step;
    const int normalizedCity = cityDevelopment < 0 ? 0 : cityDevelopment;

    const bool changed = storyChapter != normalizedChapter
        || storyStep != normalizedStep
        || storyCityDevelopmentLevel != normalizedCity
        || (!storyModeStarted && normalizedChapter > 0);

    storyChapter = normalizedChapter;
    storyStep = normalizedStep;
    storyCityDevelopmentLevel = normalizedCity;
    if (normalizedChapter > 0 || normalizedStep > 0 || normalizedCity > 0)
    {
        storyModeStarted = true;
    }

    return changed;
}

std::vector<std::string> Player::describeActiveTitleEffects() const
{
    std::vector<std::string> lines;
    if (activeTitles.empty())
    {
        lines.push_back("- Aucun titre équipé : aucune influence de réputation affichée.");
        return lines;
    }

    for (std::size_t i = 0; i < activeTitles.size(); ++i)
    {
        const std::string& title = activeTitles[i];
        lines.push_back("- Emplacement " + std::to_string(i + 1) + " : " + title);
        lines.push_back("  > Influence : " + TitleCatalog::effectFor(title));
        lines.push_back("  > Bonus : très faible et surtout lore/dialogues ; aucun gros bonus brut de combat.");
    }

    lines.push_back("Note : les trois titres équipés servent à afficher l'identité du personnage. Ils peuvent orienter de petites réactions sociales, mais ne doivent pas remplacer les compétences, l'équipement ou le niveau.");
    return lines;
}

bool Player::hasTitle(const std::string& title) const
{
    const std::string normalizedTitle = normalizeLegacyTitleName(title);
    return std::find(titles.begin(), titles.end(), normalizedTitle) != titles.end();
}

bool Player::grantTitleInternal(const std::string& title, bool allowWhenAltered, bool allowAutomaticMetaTitles)
{
    const std::string normalizedTitle = normalizeLegacyTitleName(title);
    if (normalizedTitle.empty() || (alteredByCheats && !allowWhenAltered))
    {
        return false;
    }

    const bool alreadyOwned = hasTitle(normalizedTitle);
    const std::string firstTitle = "Une sorte de titre ?";
    const bool shouldGrantFirstTitle = allowAutomaticMetaTitles
        && !alreadyOwned
        && normalizedTitle != firstTitle
        && !hasTitle(firstTitle);

    if (!alreadyOwned)
    {
        titles.push_back(normalizedTitle);
        if (shouldGrantFirstTitle)
        {
            titles.push_back(firstTitle);
        }

        if (allowAutomaticMetaTitles
            && titles.size() >= 150
            && !hasTitle("Vie bien remplie"))
        {
            titles.push_back("Vie bien remplie");
        }
        if (allowAutomaticMetaTitles
            && titles.size() >= 200
            && !hasTitle("Annonce-moi pendant dix minutes"))
        {
            titles.push_back("Annonce-moi pendant dix minutes");
        }
        if (allowAutomaticMetaTitles
            && titles.size() >= 300
            && !hasTitle("Le jeu tourne encore ?"))
        {
            titles.push_back("Le jeu tourne encore ?");
        }

        if (activeTitles.empty())
        {
            activeTitles.push_back(normalizedTitle);
            activeTitle = normalizedTitle;
        }
        else if (activeTitle.empty())
        {
            activeTitle = activeTitles.front();
        }
    }

    // Ultimate completion is account-aware. Tutorial/account trophies are legitimate progress
    // even though Jean-Michel Test is never persisted as a playable character.
    const std::string ultimateTitle = "Complétionniste de l'impossible";
    if (allowAutomaticMetaTitles
        && normalizedTitle != ultimateTitle
        && !hasTitle(ultimateTitle))
    {
        std::vector<std::string> completionTitles = titles;
        if (!currentOwnerAccountName.empty())
        {
            const std::vector<std::string> accountTitles = SaveManager::getAccountUnlockedTitles(currentOwnerAccountName);
            for (const std::string& accountTitle : accountTitles)
            {
                if (std::find(completionTitles.begin(), completionTitles.end(), accountTitle) == completionTitles.end())
                    completionTitles.push_back(accountTitle);
            }
        }

        if (TitleCatalog::hasAllUltimatePrerequisites(completionTitles))
        {
            titles.push_back(ultimateTitle);
            if (std::find(completionTitles.begin(), completionTitles.end(), ultimateTitle) == completionTitles.end())
            {
                completionTitles.push_back(ultimateTitle);
            }
        }
    }

    // Account-wide Ultimate of Ultimates (multi-run): requires EVERY legitimate title in the catalog
    // across all characters on the account (excluding cheats, "La fin ???", and itself).
    const std::string absoluteUltimateTitle = TitleCatalog::accountUltimateOfUltimatesTitleName();
    if (allowAutomaticMetaTitles
        && normalizedTitle != absoluteUltimateTitle
        && !hasTitle(absoluteUltimateTitle))
    {
        std::vector<std::string> accountCompletionTitles = titles;
        if (!currentOwnerAccountName.empty())
        {
            const std::vector<std::string> accountTitles = SaveManager::getAccountUnlockedTitles(currentOwnerAccountName);
            for (const std::string& accountTitle : accountTitles)
            {
                if (std::find(accountCompletionTitles.begin(), accountCompletionTitles.end(), accountTitle) == accountCompletionTitles.end())
                {
                    accountCompletionTitles.push_back(accountTitle);
                }
            }
        }

        if (TitleCatalog::hasAllAccountUltimateOfUltimatesPrerequisites(accountCompletionTitles))
        {
            titles.push_back(absoluteUltimateTitle);
        }
    }

    return !alreadyOwned;
}

bool Player::grantTitle(const std::string& title)
{
    return grantTitleInternal(title, false, true);
}

bool Player::grantCharacterOnlyTitleFromCheat(const std::string& title)
{
    return grantTitleInternal(title, true, false);
}

bool Player::setActiveTitle(const std::string& title)
{
    const std::string normalizedTitle = normalizeLegacyTitleName(title);
    if (normalizedTitle.empty())
    {
        activeTitle.clear();
        activeTitles.clear();
        return true;
    }

    if (!hasTitle(normalizedTitle))
    {
        return false;
    }

    activeTitles.erase(std::remove(activeTitles.begin(), activeTitles.end(), normalizedTitle), activeTitles.end());
    activeTitles.insert(activeTitles.begin(), normalizedTitle);
    while (activeTitles.size() > 3)
    {
        activeTitles.pop_back();
    }

    activeTitle = activeTitles.front();
    return true;
}

bool Player::setActiveTitleSlot(int slotIndex, const std::string& title)
{
    const std::string normalizedTitle = normalizeLegacyTitleName(title);
    if (slotIndex < 0 || slotIndex >= 3)
    {
        return false;
    }

    if (normalizedTitle.empty())
    {
        return unequipActiveTitleSlot(slotIndex);
    }

    if (!hasTitle(normalizedTitle))
    {
        return false;
    }

    activeTitles.erase(std::remove(activeTitles.begin(), activeTitles.end(), normalizedTitle), activeTitles.end());
    while (activeTitles.size() <= static_cast<std::size_t>(slotIndex))
    {
        activeTitles.push_back("");
    }

    activeTitles[static_cast<std::size_t>(slotIndex)] = normalizedTitle;
    activeTitles.erase(std::remove(activeTitles.begin(), activeTitles.end(), std::string()), activeTitles.end());
    while (activeTitles.size() > 3)
    {
        activeTitles.pop_back();
    }

    activeTitle = activeTitles.empty() ? std::string() : activeTitles.front();
    return true;
}

bool Player::unequipActiveTitleSlot(int slotIndex)
{
    if (slotIndex < 0 || slotIndex >= 3)
    {
        return false;
    }

    if (static_cast<std::size_t>(slotIndex) >= activeTitles.size())
    {
        return true;
    }

    activeTitles.erase(activeTitles.begin() + slotIndex);
    activeTitle = activeTitles.empty() ? std::string() : activeTitles.front();
    return true;
}

bool Player::equipTitle(const std::string& title)
{
    const std::string normalizedTitle = normalizeLegacyTitleName(title);
    if (normalizedTitle.empty() || !hasTitle(normalizedTitle))
    {
        return false;
    }

    if (std::find(activeTitles.begin(), activeTitles.end(), normalizedTitle) != activeTitles.end())
    {
        return true;
    }

    if (activeTitles.size() >= 3)
    {
        return false;
    }

    activeTitles.push_back(normalizedTitle);
    if (activeTitle.empty())
    {
        activeTitle = activeTitles.front();
    }
    return true;
}

void Player::setLoadedTitles(const std::vector<std::string>& loadedTitles, const std::string& loadedActiveTitle)
{
    setLoadedTitles(loadedTitles, loadedActiveTitle, {});
}

void Player::setLoadedTitles(const std::vector<std::string>& loadedTitles, const std::string& loadedActiveTitle, const std::vector<std::string>& loadedActiveTitles)
{
    titles.clear();
    activeTitles.clear();

    for (const std::string& title : loadedTitles)
    {
        const std::string normalizedTitle = normalizeLegacyTitleName(title);
        if (!normalizedTitle.empty() && !hasTitle(normalizedTitle))
        {
            titles.push_back(normalizedTitle);
        }
    }

    for (const std::string& title : loadedActiveTitles)
    {
        const std::string normalizedTitle = normalizeLegacyTitleName(title);
        if (!normalizedTitle.empty()
            && hasTitle(normalizedTitle)
            && std::find(activeTitles.begin(), activeTitles.end(), normalizedTitle) == activeTitles.end())
        {
            activeTitles.push_back(normalizedTitle);
            if (activeTitles.size() >= 3)
            {
                break;
            }
        }
    }

    const std::string normalizedLoadedActiveTitle = normalizeLegacyTitleName(loadedActiveTitle);
    if (activeTitles.empty() && !normalizedLoadedActiveTitle.empty() && hasTitle(normalizedLoadedActiveTitle))
    {
        activeTitles.push_back(normalizedLoadedActiveTitle);
    }
    else if (activeTitles.empty() && !titles.empty())
    {
        activeTitles.push_back(titles.front());
    }

    // Old altered saves predate the dedicated visible marker. Add it locally without
    // triggering the normal first-title/completion chain and without involving account trophies.
    if (alteredByCheats && !hasTitle("On ne dira rien..."))
    {
        grantCharacterOnlyTitleFromCheat("On ne dira rien...");
    }

    activeTitle = activeTitles.empty() ? std::string() : activeTitles.front();
}

void Player::markAdaptedToCurrentVersion()
{
    lastAdaptedVersion = VersionInfo::currentVersion();
}

const std::vector<std::string>& Player::getStarterKitLog() const
{
    return starterKitLog;
}

void Player::setLoadedStarterKitLog(const std::vector<std::string>& log)
{
    starterKitLog = log;
}

void Player::recordStarterKitEntry(const std::string& entry)
{
    if (!entry.empty())
    {
        starterKitLog.push_back(entry);
    }
}

void Player::applyRaceStartingBonus(CharacterRace selectedRace)
{
    RaceStartingBonus bonus = RaceCatalog::getStartingBonus(selectedRace);

    maxHp += bonus.maxHpBonus;
    hp += bonus.maxHpBonus;

    minDamage += bonus.minDamageBonus;
    maxDamage += bonus.maxDamageBonus;
    criticalDamage += bonus.criticalDamageBonus;

    if (maxHp < 1)
    {
        maxHp = 1;
    }

    if (hp < 1)
    {
        hp = 1;
    }

    if (minDamage < 0)
    {
        minDamage = 0;
    }

    if (maxDamage < minDamage)
    {
        maxDamage = minDamage;
    }

    if (criticalDamage < maxDamage)
    {
        criticalDamage = maxDamage;
    }
}

int Player::getEquippedArmorMaxHpBonus() const
{
    if (!hasEquippedArmor())
    {
        return 0;
    }

    Armor armor = getEquippedArmor();

    if (armor.isBroken())
    {
        return 0;
    }

    return armor.getMaxHpBonus();
}

int Player::getLevel() const
{
    return level;
}

int Player::getExperience() const
{
    return experience;
}

int Player::getUnspentAttributePoints() const
{
    return unspentAttributePoints;
}

const DndAttributes& Player::getAttributes() const
{
    return attributes;
}

CharacterRace Player::getRace() const
{
    return race;
}

std::string Player::getRaceText() const
{
    return characterRaceToText(race);
}

int Player::getCharacterAge() const
{
    return characterAge;
}

const std::string& Player::getVisualPresentation() const
{
    return visualPresentation;
}

const std::string& Player::getVisualVariant() const
{
    return visualVariant;
}

std::string Player::getBodyMorphology() const
{
    if (!bodyMorphology.empty()) return bodyMorphology;
    std::string v = visualVariant;
    std::transform(v.begin(), v.end(), v.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (v.find("fine") != std::string::npos || v.find("dynamique") != std::string::npos || v.find("variante a") != std::string::npos) return "Fine";
    if (v.find("robuste") != std::string::npos || v.find("imposante") != std::string::npos || v.find("variante b") != std::string::npos) return "Robuste";
    return "Standard";
}

bool Player::hasActiveMorphologyProgram() const { return !morphologyProgramTarget.empty(); }
const std::string& Player::getMorphologyProgramTarget() const { return morphologyProgramTarget; }
int Player::getMorphologyProgramSessions() const { return morphologyProgramSessions; }
int Player::getMorphologyProgramStartedDay() const { return morphologyProgramStartedDay; }
int Player::getMorphologyProgramLastSessionDay() const { return morphologyProgramLastSessionDay; }

bool Player::canStartMorphologyProgram(const std::string& target) const
{
    if (hasActiveMorphologyProgram()) return false;
    const std::string current = getBodyMorphology();
    if (target == current) return false;
    if (current == "Fine") return target == "Standard";
    if (current == "Robuste") return target == "Standard";
    return target == "Fine" || target == "Robuste";
}

bool Player::startMorphologyProgram(const std::string& target)
{
    if (!canStartMorphologyProgram(target)) return false;
    morphologyProgramTarget = target;
    morphologyProgramSessions = 0;
    morphologyProgramStartedDay = worldDaysElapsed;
    morphologyProgramLastSessionDay = -1;
    recordCanonicalEvent("programme_morphologie", getBodyMorphology() + "->" + target, "Programme morphologique volontaire commencé", 1);
    return true;
}

bool Player::canPerformMorphologySession() const
{
    return hasActiveMorphologyProgram() && morphologyProgramLastSessionDay != worldDaysElapsed;
}

bool Player::performMorphologySession()
{
    if (!canPerformMorphologySession()) return false;
    morphologyProgramLastSessionDay = worldDaysElapsed;
    ++morphologyProgramSessions;
    recordCanonicalEvent("sessions_morphologie", morphologyProgramTarget, "Entraînement + alimentation suivis pour le programme morphologique", 1);
    return true;
}

bool Player::cancelMorphologyProgram()
{
    if (!hasActiveMorphologyProgram()) return false;
    recordCanonicalEvent("programme_morphologie_annule", morphologyProgramTarget, "Programme morphologique annulé sans changement corporel automatique", 1);
    morphologyProgramTarget.clear();
    morphologyProgramSessions = 0;
    morphologyProgramStartedDay = -1;
    morphologyProgramLastSessionDay = -1;
    return true;
}

bool Player::tryCompleteMorphologyProgram()
{
    if (!hasActiveMorphologyProgram()) return false;
    if (morphologyProgramSessions < 8) return false;
    if (morphologyProgramStartedDay < 0 || worldDaysElapsed - morphologyProgramStartedDay < 14) return false;

    const std::string before = getBodyMorphology();
    const std::string target = morphologyProgramTarget;
    bodyMorphology = target;
    morphologyProgramTarget.clear();
    morphologyProgramSessions = 0;
    morphologyProgramStartedDay = -1;
    morphologyProgramLastSessionDay = -1;

    recordCanonicalEvent("changements_morphologie", before + "->" + target, "Morphologie modifiée après programme long volontaire", 1);
    recordHistoricalEvent("morphology_change", before + "->" + target, "Le corps du personnage évolue volontairement de " + before + " vers " + target + " après entraînement, alimentation et temps.", true);
    grantTitle("Un corps façonné");
    if (target == "Robuste") { grantTitle("Plus solide qu'avant"); grantTitle("Taillé pour porter"); }
    if (target == "Fine") { grantTitle("Plus léger qu'avant"); grantTitle("Affûté"); }
    if (getCanonicalJournalCategoryTotal("changements_morphologie") >= 2) grantTitle("Silhouette travaillée");
    refreshCarryAndStorageTitles();
    return true;
}

void Player::setLoadedMorphologyProgramState(const std::string& morphology, const std::string& target, int sessions, int startedDay, int lastSessionDay)
{
    bodyMorphology = (morphology == "Fine" || morphology == "Standard" || morphology == "Robuste") ? morphology : "";
    morphologyProgramTarget = (target == "Fine" || target == "Standard" || target == "Robuste") ? target : "";
    morphologyProgramSessions = std::max(0, sessions);
    morphologyProgramStartedDay = startedDay;
    morphologyProgramLastSessionDay = lastSessionDay;
    if (morphologyProgramTarget.empty())
    {
        morphologyProgramSessions = 0;
        morphologyProgramStartedDay = -1;
        morphologyProgramLastSessionDay = -1;
    }
}

std::string Player::getAgeBandText() const
{
    return RaceCatalog::getAgeBand(race, characterAge);
}

std::string Player::getAppearanceDescription() const
{
    std::ostringstream description;
    description << getRaceText() << " · " << characterAge << " ans (" << getAgeBandText() << ")";
    if (!visualPresentation.empty()) description << " · " << visualPresentation;
    if (!visualVariant.empty()) description << " · " << visualVariant;
    description << " · silhouette adaptée à la classe " << type;
    return description.str();
}

void Player::setAppearanceProfile(int age, const std::string& presentation, const std::string& variant)
{
    characterAge = std::max(15, std::min(age, RaceCatalog::getMaximumAge(race)));
    visualPresentation = presentation.empty() ? "Non précisé" : presentation;
    visualVariant = variant.empty() ? "Morphologie standard" : variant;
}

void Player::setRace(CharacterRace selectedRace, bool silent)
{
    race = selectedRace;
    characterAge = std::max(15, std::min(characterAge, RaceCatalog::getMaximumAge(selectedRace)));
    LanguageSystem::ensureStarterLanguages(*this);
    applyRaceStartingBonus(selectedRace);
    refreshLevelAndIdentitySkills(silent);
}


void Player::setLoadedProgress(int loadedLevel, int loadedExperience, int loadedHp)
{
    if (loadedLevel < 1)
    {
        loadedLevel = 1;
    }

    if (loadedLevel > MAX_LEVEL)
    {
        loadedLevel = MAX_LEVEL;
    }

    if (loadedExperience < 0)
    {
        loadedExperience = 0;
    }

    if (loadedHp < 1)
    {
        loadedHp = 1;
    }

    if (loadedHp > maxHp)
    {
        loadedHp = maxHp;
    }

    level = loadedLevel;
    experience = loadedExperience;
    hp = loadedHp;
}


void Player::setLoadedCombatStats(
    int loadedMaxHp,
    int loadedMinDamage,
    int loadedMaxDamage,
    int loadedCriticalDamage,
    int loadedHp
)
{
    if (loadedMaxHp < 1)
    {
        loadedMaxHp = 1;
    }

    if (loadedMinDamage < 0)
    {
        loadedMinDamage = 0;
    }

    if (loadedMaxDamage < loadedMinDamage)
    {
        loadedMaxDamage = loadedMinDamage;
    }

    if (loadedCriticalDamage < loadedMaxDamage)
    {
        loadedCriticalDamage = loadedMaxDamage;
    }

    if (loadedHp < 1)
    {
        loadedHp = 1;
    }

    if (loadedHp > loadedMaxHp)
    {
        loadedHp = loadedMaxHp;
    }

    maxHp = loadedMaxHp;
    minDamage = loadedMinDamage;
    maxDamage = loadedMaxDamage;
    criticalDamage = loadedCriticalDamage;
    hp = loadedHp;
}

void Player::setLoadedAttributes(const DndAttributes& loadedAttributes, int loadedUnspentPoints)
{
    attributes = loadedAttributes;

    if (loadedUnspentPoints < 0)
    {
        loadedUnspentPoints = 0;
    }

    unspentAttributePoints = loadedUnspentPoints;
}

bool Player::spendAttributePoint(int attributeChoice)
{
    std::string refusalReason;
    if (!DndSystem::canIncreaseAttribute(*this, attributeChoice, refusalReason))
    {
        return false;
    }

    const int previousMana = getMana();
    const int previousMaxMana = std::max(1, getMaxMana());
    if (!attributes.increaseByChoice(attributeChoice))
    {
        return false;
    }
    const int updatedMaxMana = getMaxMana();
    if (updatedMaxMana > previousMaxMana)
    {
        if (previousMana <= 0)
        {
            currentMana = 0;
        }
        else if (previousMana >= previousMaxMana)
        {
            currentMana = updatedMaxMana;
        }
        else
        {
            const long long scaledMana = (static_cast<long long>(previousMana) * updatedMaxMana + (previousMaxMana / 2)) / previousMaxMana;
            currentMana = std::clamp(static_cast<int>(scaledMana), 0, updatedMaxMana);
        }
    }

    unspentAttributePoints--;
    recordCanonicalEvent(
        "attributs_dnd",
        "points_depenses",
        "Point d'attribut dépensé en " + DndAttributes::getChoiceName(attributeChoice),
        1
    );

    if (attributeChoice == 1)
    {
        minDamage += 1;
        maxDamage += 1;
    }
    else if (attributeChoice == 2)
    {
        criticalDamage += 2;
    }
    else if (attributeChoice == 3)
    {
        const int previousHp = std::max(0, hp);
        const int previousMaxHp = std::max(1, maxHp);
        maxHp += 5;
        if (previousHp <= 0)
        {
            hp = 0;
        }
        else if (previousHp >= previousMaxHp)
        {
            hp = maxHp;
        }
        else
        {
            const long long scaledHp = (static_cast<long long>(previousHp) * maxHp + (previousMaxHp / 2)) / previousMaxHp;
            hp = std::clamp(static_cast<int>(scaledHp), 1, maxHp);
        }
    }

    if (maxDamage < minDamage)
    {
        maxDamage = minDamage;
    }

    if (criticalDamage < maxDamage)
    {
        criticalDamage = maxDamage;
    }

    if (hp > maxHp)
    {
        hp = maxHp;
    }

    return true;
}


void Player::displayAttributes() const
{
    PlayerUiSupport::showPlayerScreen(
        "ATTRIBUTS",
        "player.attributes",
        {
            "Force : " + std::to_string(attributes.getStrength()),
            "Dextérité : " + std::to_string(attributes.getDexterity()),
            "Constitution : " + std::to_string(attributes.getConstitution()),
            "Intelligence : " + std::to_string(attributes.getIntelligence()),
            "Sagesse : " + std::to_string(attributes.getWisdom()),
            "Charisme : " + std::to_string(attributes.getCharisma()),
            "Points disponibles : " + std::to_string(unspentAttributePoints)
        },
        false
    );
}


int Player::getCombatsStarted() const
{
    return combatsStarted;
}

int Player::getWorldDaysElapsed() const
{
    return worldDaysElapsed;
}

int Player::getShopPromotionPurchaseCount(const std::string& key) const
{
    if (key.empty())
    {
        return 0;
    }

    for (const PlayerPersistentCounter& counter : shopPromotionPurchaseCounters)
    {
        if (counter.key == key)
        {
            return std::max(0, counter.value);
        }
    }
    return 0;
}

void Player::recordShopPromotionPurchase(const std::string& key, int amount)
{
    if (key.empty() || amount <= 0)
    {
        return;
    }

    for (PlayerPersistentCounter& counter : shopPromotionPurchaseCounters)
    {
        if (counter.key == key)
        {
            counter.value = std::max(0, counter.value + amount);
            return;
        }
    }

    shopPromotionPurchaseCounters.push_back({key, amount});
    if (shopPromotionPurchaseCounters.size() > 48)
    {
        shopPromotionPurchaseCounters.erase(shopPromotionPurchaseCounters.begin(), shopPromotionPurchaseCounters.begin() + 16);
    }
}

const std::vector<PlayerPersistentCounter>& Player::getShopPromotionPurchaseCounters() const
{
    return shopPromotionPurchaseCounters;
}

void Player::setLoadedShopPromotionPurchaseCounters(const std::vector<PlayerPersistentCounter>& counters)
{
    shopPromotionPurchaseCounters.clear();
    for (const PlayerPersistentCounter& counter : counters)
    {
        if (!counter.key.empty() && counter.value > 0)
        {
            shopPromotionPurchaseCounters.push_back(counter);
        }
    }
    if (shopPromotionPurchaseCounters.size() > 48)
    {
        shopPromotionPurchaseCounters.erase(shopPromotionPurchaseCounters.begin(), shopPromotionPurchaseCounters.end() - 48);
    }
}

void Player::rebuildCanonicalJournalIndex()
{
    canonicalJournalIndex.clear();
    canonicalJournalScopedIndex.clear();
    canonicalJournalIndex.reserve(canonicalJournalRecords.size() * 2 + 1);
    canonicalJournalScopedIndex.reserve(canonicalJournalRecords.size() * 2 + 1);
    for (std::size_t i = 0; i < canonicalJournalRecords.size(); ++i)
    {
        const PlayerJournalRecord& record = canonicalJournalRecords[i];
        std::string baseKey;
        baseKey.reserve(record.category.size() + 1 + record.key.size());
        baseKey.append(record.category);
        baseKey.push_back('\x1f');
        baseKey.append(record.key);
        canonicalJournalIndex.try_emplace(baseKey, i);

        std::string scopedKey;
        scopedKey.reserve(baseKey.size() + 1 + record.locationId.size());
        scopedKey.append(baseKey);
        scopedKey.push_back('\x1f');
        scopedKey.append(record.locationId);
        canonicalJournalScopedIndex.try_emplace(scopedKey, i);
    }
}

void Player::recordCanonicalEvent(const std::string& category, const std::string& key, const std::string& label, int amount)
{
    if (category.empty() || key.empty() || amount <= 0)
    {
        return;
    }

    const std::string cleanLabel = label.empty() ? key : label;
    const bool localScoped = canonicalCategoryIsLocalScoped(category);

    std::string baseKey;
    baseKey.reserve(category.size() + 1 + key.size());
    baseKey.append(category);
    baseKey.push_back('\x1f');
    baseKey.append(key);

    std::string scopedKey;
    if (localScoped)
    {
        scopedKey.reserve(baseKey.size() + 1 + currentCityId.size());
        scopedKey.append(baseKey);
        scopedKey.push_back('\x1f');
        scopedKey.append(currentCityId);
    }

    const auto existingIt = localScoped
        ? canonicalJournalScopedIndex.find(scopedKey)
        : canonicalJournalIndex.find(baseKey);
    const auto endIt = localScoped ? canonicalJournalScopedIndex.end() : canonicalJournalIndex.end();

    if (existingIt != endIt && existingIt->second < canonicalJournalRecords.size())
    {
        PlayerJournalRecord& record = canonicalJournalRecords[existingIt->second];
        record.count = std::max(0, record.count + amount);
        record.label = cleanLabel;
        // A global historical/statistical record keeps its original place. A local record
        // is already matched against the current city and therefore cannot migrate.
        if (record.locationId.empty())
        {
            record.locationId = currentCityId;
            if (!localScoped)
            {
                std::string updatedScoped = baseKey;
                updatedScoped.push_back('\x1f');
                updatedScoped.append(currentCityId);
                canonicalJournalScopedIndex.try_emplace(std::move(updatedScoped), existingIt->second);
            }
        }
        record.lastDay = worldDaysElapsed;
        TitleProgressSystem::onCanonicalEvent(*this, category, key, cleanLabel);
        return;
    }

    PlayerJournalRecord record;
    record.category = category;
    record.key = key;
    record.label = cleanLabel;
    record.locationId = currentCityId;
    record.count = amount;
    record.lastDay = worldDaysElapsed;
    const std::size_t newIndex = canonicalJournalRecords.size();
    canonicalJournalRecords.push_back(record);
    canonicalJournalIndex.try_emplace(baseKey, newIndex);
    if (localScoped)
    {
        canonicalJournalScopedIndex.try_emplace(std::move(scopedKey), newIndex);
    }
    else
    {
        std::string fullScoped = std::move(baseKey);
        fullScoped.push_back('\x1f');
        fullScoped.append(currentCityId);
        canonicalJournalScopedIndex.try_emplace(std::move(fullScoped), newIndex);
    }
    TitleProgressSystem::onCanonicalEvent(*this, category, key, cleanLabel);

    if (canonicalJournalRecords.size() > 260)
    {
        std::stable_sort(canonicalJournalRecords.begin(), canonicalJournalRecords.end(), [](const PlayerJournalRecord& a, const PlayerJournalRecord& b) {
            const bool aProtected = canonicalCategoryIsNarrativePersistent(a.category);
            const bool bProtected = canonicalCategoryIsNarrativePersistent(b.category);
            if (aProtected != bProtected) return aProtected;
            if (a.count != b.count) return a.count > b.count;
            return a.lastDay > b.lastDay;
        });
        canonicalJournalRecords.resize(220);
        rebuildCanonicalJournalIndex();
    }
}

const std::vector<PlayerJournalRecord>& Player::getCanonicalJournalRecords() const
{
    return canonicalJournalRecords;
}

const PlayerJournalRecord* Player::findCanonicalJournalRecord(
    const std::string& category,
    const std::string& key,
    const std::string& locationId
) const
{
    if (category.empty() || key.empty())
    {
        return nullptr;
    }

    std::string lookup;
    lookup.reserve(category.size() + 1 + key.size() + (locationId.empty() ? 0 : 1 + locationId.size()));
    lookup.append(category);
    lookup.push_back('\x1f');
    lookup.append(key);

    if (!locationId.empty())
    {
        lookup.push_back('\x1f');
        lookup.append(locationId);
        const auto it = canonicalJournalScopedIndex.find(lookup);
        if (it != canonicalJournalScopedIndex.end() && it->second < canonicalJournalRecords.size())
        {
            return &canonicalJournalRecords[it->second];
        }
        return nullptr;
    }

    const auto it = canonicalJournalIndex.find(lookup);
    if (it != canonicalJournalIndex.end() && it->second < canonicalJournalRecords.size())
    {
        return &canonicalJournalRecords[it->second];
    }
    return nullptr;
}

int Player::getCanonicalJournalRecordCount(
    const std::string& category,
    const std::string& key,
    const std::string& locationId
) const
{
    const PlayerJournalRecord* record = findCanonicalJournalRecord(category, key, locationId);
    return record != nullptr ? record->count : 0;
}

std::vector<PlayerJournalRecord> Player::getTopCanonicalJournalRecords(const std::string& category, int limit) const
{
    std::vector<PlayerJournalRecord> records;
    if (limit <= 0)
    {
        return records;
    }

    for (const PlayerJournalRecord& record : canonicalJournalRecords)
    {
        if (record.category == category && record.count > 0)
        {
            records.push_back(record);
        }
    }

    std::sort(records.begin(), records.end(), [](const PlayerJournalRecord& a, const PlayerJournalRecord& b) {
        if (a.count != b.count) return a.count > b.count;
        if (a.lastDay != b.lastDay) return a.lastDay > b.lastDay;
        return a.label < b.label;
    });

    if (records.size() > static_cast<std::size_t>(limit))
    {
        records.resize(static_cast<std::size_t>(limit));
    }
    return records;
}


int Player::getCanonicalJournalCategoryTotal(const std::string& category) const
{
    int total = 0;
    for (const PlayerJournalRecord& record : canonicalJournalRecords)
    {
        if (record.category == category && record.count > 0)
        {
            total += record.count;
        }
    }
    return total;
}

void Player::recordEnemyEncounter(const std::string& enemyName, int amount)
{
    recordCanonicalEvent("ennemis_croises", enemyName, enemyName, amount);
}

void Player::recordEnemyKillByName(const std::string& enemyName, int amount)
{
    recordCanonicalEvent("ennemis_tues", enemyName, enemyName, amount);
}

void Player::recordBossKillByName(const std::string& bossName, int amount)
{
    recordCanonicalEvent("boss_tues", bossName, bossName, amount);
}

void Player::recordMaterialCollected(const std::string& materialId, const std::string& materialName, int quantity)
{
    recordCanonicalEvent("materiaux_ramasses", materialId.empty() ? materialName : materialId, materialName.empty() ? materialId : materialName, quantity);
}

void Player::recordConsumableUsed(const std::string& consumableName, int amount)
{
    recordCanonicalEvent("consommables_utilises", consumableName, consumableName, amount);
}

void Player::recordWeaponCategoryUsed(const std::string& categoryName, int amount)
{
    recordCanonicalEvent("categories_armes_utilisees", categoryName, categoryName, amount);
}

void Player::recordPnjServed(const std::string& pnjName, int amount)
{
    recordCanonicalEvent("pnj_servis", pnjName, pnjName, amount);
}

void Player::recordQuestTypeCompleted(const std::string& questTypeName, int amount)
{
    recordCanonicalEvent("types_quetes_completees", questTypeName, questTypeName, amount);
}

void Player::setLoadedCanonicalJournalRecords(const std::vector<PlayerJournalRecord>& records)
{
    canonicalJournalRecords.clear();
    for (const PlayerJournalRecord& record : records)
    {
        if (record.category.empty() || record.key.empty() || record.count <= 0)
        {
            continue;
        }
        PlayerJournalRecord clean = record;
        clean.label = clean.label.empty() ? clean.key : clean.label;
        clean.count = std::max(1, clean.count);
        clean.lastDay = std::max(0, clean.lastDay);
        canonicalJournalRecords.push_back(clean);
    }
    if (canonicalJournalRecords.size() > 260)
    {
        canonicalJournalRecords.resize(260);
    }
    rebuildCanonicalJournalIndex();
}


bool Player::wasExplorationEventRecentlySeen(const std::string& key) const
{
    return !key.empty() && std::find(recentExplorationEventKeys.begin(), recentExplorationEventKeys.end(), key) != recentExplorationEventKeys.end();
}

bool Player::wasExplorationChallengeRecentlySeen(const std::string& key) const
{
    return !key.empty() && std::find(recentExplorationChallengeKeys.begin(), recentExplorationChallengeKeys.end(), key) != recentExplorationChallengeKeys.end();
}

void Player::recordExplorationEventKey(const std::string& key)
{
    if (key.empty()) return;
    recentExplorationEventKeys.erase(
        std::remove(recentExplorationEventKeys.begin(), recentExplorationEventKeys.end(), key),
        recentExplorationEventKeys.end()
    );
    recentExplorationEventKeys.push_back(key);
    while (recentExplorationEventKeys.size() > 6)
    {
        recentExplorationEventKeys.erase(recentExplorationEventKeys.begin());
    }
}

void Player::recordExplorationChallengeKey(const std::string& key)
{
    if (key.empty()) return;
    recentExplorationChallengeKeys.erase(
        std::remove(recentExplorationChallengeKeys.begin(), recentExplorationChallengeKeys.end(), key),
        recentExplorationChallengeKeys.end()
    );
    recentExplorationChallengeKeys.push_back(key);
    while (recentExplorationChallengeKeys.size() > 10)
    {
        recentExplorationChallengeKeys.erase(recentExplorationChallengeKeys.begin());
    }
}

const std::vector<std::string>& Player::getRecentExplorationEventKeys() const
{
    return recentExplorationEventKeys;
}

const std::vector<std::string>& Player::getRecentExplorationChallengeKeys() const
{
    return recentExplorationChallengeKeys;
}

void Player::setLoadedExplorationVarietyHistory(
    const std::vector<std::string>& eventKeys,
    const std::vector<std::string>& challengeKeys
)
{
    recentExplorationEventKeys.clear();
    recentExplorationChallengeKeys.clear();
    for (const std::string& key : eventKeys) recordExplorationEventKey(key);
    for (const std::string& key : challengeKeys) recordExplorationChallengeKey(key);
}

bool Player::isExplorationSceneOnCooldown(const std::string& key) const
{
    if (key.empty()) return false;
    for (const PlayerExplorationCooldown& cooldown : explorationSceneCooldowns)
    {
        if (cooldown.key == key && cooldown.expiresAtDay > worldDaysElapsed)
        {
            return true;
        }
    }
    return false;
}

int Player::getExplorationSceneCooldownRemainingDays(const std::string& key) const
{
    if (key.empty()) return 0;
    for (const PlayerExplorationCooldown& cooldown : explorationSceneCooldowns)
    {
        if (cooldown.key == key)
        {
            return std::max(0, cooldown.expiresAtDay - worldDaysElapsed);
        }
    }
    return 0;
}

void Player::startExplorationSceneCooldown(const std::string& key, int durationDays)
{
    if (key.empty() || durationDays <= 0) return;
    const int expiresAtDay = worldDaysElapsed + durationDays;
    for (PlayerExplorationCooldown& cooldown : explorationSceneCooldowns)
    {
        if (cooldown.key == key)
        {
            cooldown.expiresAtDay = std::max(cooldown.expiresAtDay, expiresAtDay);
            return;
        }
    }
    explorationSceneCooldowns.push_back({key, expiresAtDay});
}

const std::vector<PlayerExplorationCooldown>& Player::getExplorationSceneCooldowns() const
{
    return explorationSceneCooldowns;
}

void Player::setLoadedExplorationSceneCooldowns(const std::vector<PlayerExplorationCooldown>& cooldowns)
{
    explorationSceneCooldowns.clear();
    for (const PlayerExplorationCooldown& cooldown : cooldowns)
    {
        if (cooldown.key.empty() || cooldown.expiresAtDay <= worldDaysElapsed) continue;
        startExplorationSceneCooldown(cooldown.key, cooldown.expiresAtDay - worldDaysElapsed);
    }
}
