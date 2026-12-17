#include "world/clan/ClanHeadquartersSystem.hpp"

#include "combat/ally/RecruitedAllyCombatRoster.hpp"
#include "core/CanonicalJournalUtils.hpp"
#include "entity/Player.hpp"
#include "item/Inventory.hpp"
#include "item/material/MaterialCatalog.hpp"
#include "progression/ActionMasterySystem.hpp"
#include "progression/CrossTrainingSystem.hpp"
#include "progression/DndSystem.hpp"
#include "quest/GuildQuestAccessPolicy.hpp"
#include "world/clan/ClanBlacksmithSystem.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <sstream>

namespace
{
    using CanonicalJournalUtils::boolField;
    using CanonicalJournalUtils::findRecord;
    using CanonicalJournalUtils::intField;
    using CanonicalJournalUtils::recordCount;
    using CanonicalJournalUtils::stringField;

    ClanHeadquartersUpgradeKind upgradeKindFromId(const std::string& id)
    {
        if (id == "building_expansion") return ClanHeadquartersUpgradeKind::BuildingExpansion;
        if (id == "extra_bed") return ClanHeadquartersUpgradeKind::ExtraBed;
        if (id == "quest_board") return ClanHeadquartersUpgradeKind::QuestBoard;
        if (id == "mission_chest") return ClanHeadquartersUpgradeKind::MissionChest;
        if (id == "common_room_bar") return ClanHeadquartersUpgradeKind::CommonRoomBar;
        if (id == "comfort_decor") return ClanHeadquartersUpgradeKind::ComfortDecor;
        if (id == "forge_workshop") return ClanHeadquartersUpgradeKind::ForgeWorkshop;
        if (id == "alchemy_workshop") return ClanHeadquartersUpgradeKind::AlchemyWorkshop;
        if (id == "infirmary_module") return ClanHeadquartersUpgradeKind::InfirmaryModule;
        if (id == "arcane_library") return ClanHeadquartersUpgradeKind::ArcaneLibrary;
        if (id == "training_hall") return ClanHeadquartersUpgradeKind::TrainingHall;
        if (id == "logistics_depot") return ClanHeadquartersUpgradeKind::LogisticsDepot;
        return ClanHeadquartersUpgradeKind::None;
    }

    std::string upgradeKindId(ClanHeadquartersUpgradeKind kind)
    {
        switch (kind)
        {
            case ClanHeadquartersUpgradeKind::BuildingExpansion: return "building_expansion";
            case ClanHeadquartersUpgradeKind::ExtraBed: return "extra_bed";
            case ClanHeadquartersUpgradeKind::QuestBoard: return "quest_board";
            case ClanHeadquartersUpgradeKind::MissionChest: return "mission_chest";
            case ClanHeadquartersUpgradeKind::CommonRoomBar: return "common_room_bar";
            case ClanHeadquartersUpgradeKind::ComfortDecor: return "comfort_decor";
            case ClanHeadquartersUpgradeKind::ForgeWorkshop: return "forge_workshop";
            case ClanHeadquartersUpgradeKind::AlchemyWorkshop: return "alchemy_workshop";
            case ClanHeadquartersUpgradeKind::InfirmaryModule: return "infirmary_module";
            case ClanHeadquartersUpgradeKind::ArcaneLibrary: return "arcane_library";
            case ClanHeadquartersUpgradeKind::TrainingHall: return "training_hall";
            case ClanHeadquartersUpgradeKind::LogisticsDepot: return "logistics_depot";
            case ClanHeadquartersUpgradeKind::None: break;
        }
        return "none";
    }

    ClanSpecialization clanSpecializationFromId(const std::string& id)
    {
        if (id == "expedition_company") return ClanSpecialization::ExpeditionCompany;
        if (id == "merchant_guild") return ClanSpecialization::MerchantGuild;
        if (id == "artisan_circle") return ClanSpecialization::ArtisanCircle;
        if (id == "watch_order") return ClanSpecialization::WatchOrder;
        return ClanSpecialization::None;
    }

    std::string clanSpecializationId(ClanSpecialization spec)
    {
        switch (spec)
        {
            case ClanSpecialization::ExpeditionCompany: return "expedition_company";
            case ClanSpecialization::MerchantGuild: return "merchant_guild";
            case ClanSpecialization::ArtisanCircle: return "artisan_circle";
            case ClanSpecialization::WatchOrder: return "watch_order";
            case ClanSpecialization::None: break;
        }
        return "none";
    }

    ClanBarTheme barThemeFromId(const std::string& id)
    {
        if (id == "warm_tavern") return ClanBarTheme::WarmTavern;
        if (id == "tactical_counter") return ClanBarTheme::TacticalCounter;
        if (id == "artisan_lounge") return ClanBarTheme::ArtisanLounge;
        if (id == "quiet_refuge") return ClanBarTheme::QuietRefuge;
        return ClanBarTheme::Default;
    }

    std::string barThemeId(ClanBarTheme theme)
    {
        switch (theme)
        {
            case ClanBarTheme::WarmTavern: return "warm_tavern";
            case ClanBarTheme::TacticalCounter: return "tactical_counter";
            case ClanBarTheme::ArtisanLounge: return "artisan_lounge";
            case ClanBarTheme::QuietRefuge: return "quiet_refuge";
            case ClanBarTheme::Default: break;
        }
        return "default";
    }

    bool hasNamedClan(const Player& player)
    {
        for (const PlayerJournalRecord& record : player.getCanonicalJournalRecords())
        {
            if (record.category == "clan_nom" && record.key == "nom_actuel" && !record.label.empty()) return true;
        }
        return false;
    }

    bool groupTestPassed(const Player& player)
    {
        return player.getCanonicalJournalCategoryTotal("tests_groupe_guilde_reussis") > 0;
    }

    bool recruitDismissed(const Player& player, const std::string& name)
    {
        return recordCount(player, "recrues_renvoyees", name) > 0;
    }

    bool recruitActuallyRecruited(const Player& player, const PlayerJournalRecord& record)
    {
        if (!boolField(record.label, "profil_seulement", false)) return true;
        return recordCount(player, "recrues_engagees", record.key) > 0;
    }

    bool recruitEquipped(const Player& player, const std::string& name)
    {
        return (recordCount(player, "recrues_equipees_toggle", name) % 2) == 1;
    }

    bool recruitUnavailable(const Player& player, const std::string& name)
    {
        const bool infirmary = recordCount(player, "recrues_infirmerie_sejours", name)
            > recordCount(player, "recrues_infirmerie_recuperees", name);
        const bool awaitingTransfer = recordCount(player, "recrues_a_evacuer", name)
            > recordCount(player, "recrues_evacuees_infirmerie", name);
        return infirmary || awaitingTransfer;
    }

    unsigned int stableHash(const std::string& seed)
    {
        unsigned int hash = 2166136261u;
        for (unsigned char c : seed)
        {
            hash ^= c;
            hash *= 16777619u;
        }
        return hash;
    }

    struct RecruitMissionProfile
    {
        int rankIndex = 0;
        int estimatedLevel = 1;
    };

    RecruitMissionProfile missionProfileFor(const Player& player, const std::string& name)
    {
        const auto active = RecruitedAllyCombatRoster::collectActive(player);
        for (const RecruitedAllyCombatSupport& ally : active)
        {
            if (ally.name == name) return {ally.currentRankIndex, ally.estimatedLevel};
        }
        const auto reserve = RecruitedAllyCombatRoster::collectReserve(player);
        for (const RecruitedAllyCombatSupport& ally : reserve)
        {
            if (ally.name == name) return {ally.currentRankIndex, ally.estimatedLevel};
        }
        return {};
    }

    std::string recruitRankName(int index)
    {
        static const std::vector<std::string> ranks = {"F", "E", "D", "C", "B", "A", "S"};
        index = std::clamp(index, 0, static_cast<int>(ranks.size()) - 1);
        return ranks[static_cast<std::size_t>(index)];
    }

    int typicalActiveQuestExperience(int rankIndex, int level)
    {
        static const int rankPower[] = {1, 2, 3, 4, 5, 7, 10};
        rankIndex = std::clamp(rankIndex, 0, 6);
        level = std::max(1, level);
        const int typicalTarget = 2 + std::min(4, rankIndex / 2);
        return 10 + level * 5 + typicalTarget * 6 + rankPower[rankIndex] * 10;
    }

    int passiveExperiencePercent(const std::string& recruitName, int currentDay, int cycleIndex)
    {
        return 15 + static_cast<int>(stableHash(recruitName + ":clan_xp:" + std::to_string(currentDay) + ":" + std::to_string(cycleIndex)) % 11u);
    }

    long long passiveMissionCopper(int questRankIndex, int estimatedLevel)
    {
        // Deliberately small clan share: the adventurer keeps most of their own pay/equipment costs.
        return std::max<long long>(4, 5 + questRankIndex * 5 + estimatedLevel / 4);
    }

    bool hasMaterialsFor(const Player& player, const std::vector<ClanHeadquartersMaterialRequirement>& requirements, std::string& reason)
    {
        for (const ClanHeadquartersMaterialRequirement& requirement : requirements)
        {
            if (player.getInventory().countMaterialById(requirement.materialId) < requirement.quantity)
            {
                reason = "Matériaux insuffisants : " + requirement.label + ".";
                return false;
            }
        }
        return true;
    }
}

std::vector<ClanHeadquartersMaterialRequirement> ClanHeadquartersSystem::baseConstructionMaterials()
{
    return {
        {"sun_dried_clay", "Argile rouge séchée", 36},
        {"rusted_metal_fragment", "Fragments de métal utilisables", 28},
        {"worn_leather_piece", "Pièces de cuir / attaches", 16},
        {"salted_rope_knot", "Cordages solides", 10}
    };
}

std::vector<ClanHeadquartersMaterialRequirement> ClanHeadquartersSystem::upgradeMaterials(ClanHeadquartersUpgradeKind kind)
{
    switch (kind)
    {
        case ClanHeadquartersUpgradeKind::BuildingExpansion:
            return {
                {"sun_dried_clay", "Argile rouge séchée", 72},
                {"rusted_metal_fragment", "Fragments de métal utilisables", 58},
                {"worn_leather_piece", "Pièces de cuir / attaches", 30},
                {"salted_rope_knot", "Cordages solides", 20}
            };
        case ClanHeadquartersUpgradeKind::ExtraBed:
            return {
                {"sun_dried_clay", "Argile rouge séchée", 8},
                {"rusted_metal_fragment", "Fragments de métal utilisables", 8},
                {"worn_leather_piece", "Pièces de cuir / literie", 12},
                {"salted_rope_knot", "Cordages solides", 6}
            };
        case ClanHeadquartersUpgradeKind::QuestBoard:
            return {
                {"sun_dried_clay", "Argile rouge séchée", 10},
                {"rusted_metal_fragment", "Ferrures / métal utilisable", 14},
                {"worn_leather_piece", "Cuir pour pochettes et registres", 8},
                {"salted_rope_knot", "Cordages solides", 6}
            };
        case ClanHeadquartersUpgradeKind::MissionChest:
            return {
                {"sun_dried_clay", "Argile rouge séchée", 12},
                {"rusted_metal_fragment", "Métal pour coffre et serrurerie", 24},
                {"worn_leather_piece", "Cuir pour registres / sacoches", 8},
                {"salted_rope_knot", "Cordages de manutention", 4}
            };
        case ClanHeadquartersUpgradeKind::CommonRoomBar:
            return {
                {"sun_dried_clay", "Argile / maçonnerie de la salle commune", 14},
                {"rusted_metal_fragment", "Ferrures, comptoir et équipements", 18},
                {"worn_leather_piece", "Assises et garnitures", 16},
                {"salted_rope_knot", "Cordages / suspensions", 6}
            };
        case ClanHeadquartersUpgradeKind::ComfortDecor:
            return {
                {"sun_dried_clay", "Petites finitions / cloisons", 8},
                {"rusted_metal_fragment", "Ferrures et supports de mobilier", 6},
                {"worn_leather_piece", "Literie, coussins et garnitures", 18},
                {"salted_rope_knot", "Suspensions et attaches décoratives", 8}
            };
        case ClanHeadquartersUpgradeKind::ForgeWorkshop:
            return {
                {"sun_dried_clay", "Briques réfractaires / maçonnerie de forge", 24},
                {"rusted_metal_fragment", "Métal pour enclume, outils et foyer", 46},
                {"worn_leather_piece", "Soufflets, tabliers et protections", 14},
                {"salted_rope_knot", "Cordages de levage et de manutention", 8}
            };
        case ClanHeadquartersUpgradeKind::AlchemyWorkshop:
            return {
                {"sun_dried_clay", "Fourneaux et paillasses réfractaires", 22},
                {"rusted_metal_fragment", "Supports d'alambic et grilles", 24},
                {"worn_leather_piece", "Gants épais et étanchéité", 12},
                {"arcane_dust", "Poussière arcanique de calibrage", 4}
            };
        case ClanHeadquartersUpgradeKind::InfirmaryModule:
            return {
                {"sun_dried_clay", "Cloisons propres et dallage", 20},
                {"rusted_metal_fragment", "Armoires et supports médicaux", 18},
                {"worn_leather_piece", "Couchettes et sangles de soin", 22},
                {"bitter_healing_leaf", "Réserve initiale de plantes médicinales", 8}
            };
        case ClanHeadquartersUpgradeKind::ArcaneLibrary:
            return {
                {"sun_dried_clay", "Rayonnages et maçonnerie sèche", 20},
                {"rusted_metal_fragment", "Ferrures et lutrins de lecture", 18},
                {"worn_leather_piece", "Reliures et protections de manuscrits", 22},
                {"arcane_dust", "Encre stabilisatrice d'étude", 4}
            };
        case ClanHeadquartersUpgradeKind::TrainingHall:
            return {
                {"sun_dried_clay", "Sol stabilisé et cloisons renforcées", 24},
                {"rusted_metal_fragment", "Râteliers, poids et armatures", 32},
                {"worn_leather_piece", "Mannequins rembourrés et protections", 24},
                {"salted_rope_knot", "Cordages de traction et suspension", 14}
            };
        case ClanHeadquartersUpgradeKind::LogisticsDepot:
            return {
                {"sun_dried_clay", "Aire de stockage et murets secs", 18},
                {"rusted_metal_fragment", "Cerclages, caisses et verrous", 26},
                {"worn_leather_piece", "Bâches et sacoches de convoi", 18},
                {"salted_rope_knot", "Cordages de chargement", 16}
            };
        case ClanHeadquartersUpgradeKind::None:
            break;
    }
    return {};
}

std::vector<ClanHeadquartersMaterialRequirement> ClanHeadquartersSystem::upgradeMaterials(const Player& player, ClanHeadquartersUpgradeKind kind)
{
    const ClanHeadquartersStatus st = statusFor(player);
    if (kind == ClanHeadquartersUpgradeKind::BuildingExpansion)
    {
        if (st.buildingLevel == 2)
        {
            return {
                {"sun_dried_clay", "Argile rouge séchée", 120},
                {"rusted_metal_fragment", "Métal pour charpente, renforts et nouvelles ailes", 100},
                {"worn_leather_piece", "Cuir / garnitures / isolations", 50},
                {"salted_rope_knot", "Cordages de chantier lourds", 36}
            };
        }
        if (st.buildingLevel == 3)
        {
            return {
                {"sun_dried_clay", "Maçonnerie de bastion niveau 4", 180},
                {"rusted_metal_fragment", "Armatures et poutrelles de renfort", 150},
                {"worn_leather_piece", "Isolations et garnitures d'ailes", 75},
                {"salted_rope_knot", "Cordages de levage lourds", 55}
            };
        }
        if (st.buildingLevel == 4)
        {
            return {
                {"sun_dried_clay", "Grand ouvrage de pierre et argile (niv. 5)", 260},
                {"rusted_metal_fragment", "Charpente métallique complète (niv. 5)", 220},
                {"worn_leather_piece", "Aménagements complets de bastion", 110},
                {"salted_rope_knot", "Échafaudages et cordages lourds", 80}
            };
        }
    }
    if (kind == ClanHeadquartersUpgradeKind::QuestBoard && st.questBoardLevel >= 2)
    {
        const int mult = st.questBoardLevel >= 3 ? 3 : 2;
        return {
            {"sun_dried_clay", "Maçonnerie de grand tableau", 10 * mult},
            {"rusted_metal_fragment", "Ferrures et panneaux scellés", 16 * mult},
            {"worn_leather_piece", "Registres et reliures de contrats", 10 * mult},
            {"salted_rope_knot", "Attaches et suspensions", 6 * mult}
        };
    }
    if (kind == ClanHeadquartersUpgradeKind::MissionChest && st.missionChestLevel >= 1)
    {
        const int mult = st.missionChestLevel >= 2 ? 3 : 2;
        return {
            {"sun_dried_clay", "Voûte renforcée de trésorerie", 12 * mult},
            {"rusted_metal_fragment", "Blindage et serrures renforcées", 26 * mult},
            {"worn_leather_piece", "Registres comptables", 8 * mult}
        };
    }
    if (kind == ClanHeadquartersUpgradeKind::CommonRoomBar && st.commonRoomBarLevel >= 1)
    {
        return {
            {"sun_dried_clay", "Grande cheminée et salle commune II", 28},
            {"rusted_metal_fragment", "Fûts cerclés et lustres de salle", 32},
            {"worn_leather_piece", "Banquettes et tentures personnalisables", 28},
            {"salted_rope_knot", "Suspensions et cordages", 12}
        };
    }
    if (kind == ClanHeadquartersUpgradeKind::ComfortDecor && st.comfortDecorLevel >= 1)
    {
        return {
            {"sun_dried_clay", "Enduits et finitions soignées", 18},
            {"rusted_metal_fragment", "Luminaires et supports forgés", 16},
            {"worn_leather_piece", "Literie supérieure et tapisseries", 30},
            {"salted_rope_knot", "Cordages et tentures", 14}
        };
    }
    if (kind == ClanHeadquartersUpgradeKind::ForgeWorkshop && st.forgeWorkshopLevel >= 1)
    {
        return {
            {"sun_dried_clay", "Double foyer réfractaire (Forge II)", 42},
            {"rusted_metal_fragment", "Seconde enclume et outillage de maître", 70},
            {"worn_leather_piece", "Doubles soufflets et tabliers renforcés", 24},
            {"arcane_dust", "Poussière de trempe fine", 4}
        };
    }
    return upgradeMaterials(kind);
}

long long ClanHeadquartersSystem::upgradeCostCopper(ClanHeadquartersUpgradeKind kind)
{
    switch (kind)
    {
        case ClanHeadquartersUpgradeKind::BuildingExpansion: return BuildingLevel2CostCopper;
        case ClanHeadquartersUpgradeKind::ExtraBed: return ExtraBedCostCopper;
        case ClanHeadquartersUpgradeKind::QuestBoard: return QuestBoardLevel2CostCopper;
        case ClanHeadquartersUpgradeKind::MissionChest: return MissionChestLevel1CostCopper;
        case ClanHeadquartersUpgradeKind::CommonRoomBar: return CommonRoomBarLevel1CostCopper;
        case ClanHeadquartersUpgradeKind::ComfortDecor: return ComfortDecorLevel1CostCopper;
        case ClanHeadquartersUpgradeKind::ForgeWorkshop: return ForgeWorkshopLevel1CostCopper;
        case ClanHeadquartersUpgradeKind::AlchemyWorkshop: return AlchemyWorkshopCostCopper;
        case ClanHeadquartersUpgradeKind::InfirmaryModule: return InfirmaryModuleCostCopper;
        case ClanHeadquartersUpgradeKind::ArcaneLibrary: return ArcaneLibraryCostCopper;
        case ClanHeadquartersUpgradeKind::TrainingHall: return TrainingHallCostCopper;
        case ClanHeadquartersUpgradeKind::LogisticsDepot: return LogisticsDepotCostCopper;
        case ClanHeadquartersUpgradeKind::None: break;
    }
    return 0;
}

long long ClanHeadquartersSystem::upgradeCostCopper(const Player& player, ClanHeadquartersUpgradeKind kind)
{
    const ClanHeadquartersStatus st = statusFor(player);
    if (kind == ClanHeadquartersUpgradeKind::BuildingExpansion)
    {
        if (st.buildingLevel == 2) return BuildingLevel3CostCopper;
        if (st.buildingLevel == 3) return BuildingLevel4CostCopper;
        if (st.buildingLevel == 4) return BuildingLevel5CostCopper;
    }
    if (kind == ClanHeadquartersUpgradeKind::QuestBoard)
    {
        if (st.questBoardLevel == 2) return QuestBoardLevel3CostCopper;
        if (st.questBoardLevel == 3) return QuestBoardLevel4CostCopper;
    }
    if (kind == ClanHeadquartersUpgradeKind::MissionChest)
    {
        if (st.missionChestLevel == 1) return MissionChestLevel2CostCopper;
        if (st.missionChestLevel == 2) return MissionChestLevel3CostCopper;
    }
    if (kind == ClanHeadquartersUpgradeKind::CommonRoomBar && st.commonRoomBarLevel == 1)
        return CommonRoomBarLevel2CostCopper;
    if (kind == ClanHeadquartersUpgradeKind::ComfortDecor && st.comfortDecorLevel == 1)
        return ComfortDecorLevel2CostCopper;
    if (kind == ClanHeadquartersUpgradeKind::ForgeWorkshop && st.forgeWorkshopLevel == 1)
        return ForgeWorkshopLevel2CostCopper;
    return upgradeCostCopper(kind);
}

int ClanHeadquartersSystem::upgradeDurationDays(ClanHeadquartersUpgradeKind kind)
{
    switch (kind)
    {
        case ClanHeadquartersUpgradeKind::BuildingExpansion: return BuildingLevel2Days;
        case ClanHeadquartersUpgradeKind::ExtraBed: return ExtraBedDays;
        case ClanHeadquartersUpgradeKind::QuestBoard: return QuestBoardLevel2Days;
        case ClanHeadquartersUpgradeKind::MissionChest: return MissionChestLevel1Days;
        case ClanHeadquartersUpgradeKind::CommonRoomBar: return CommonRoomBarLevel1Days;
        case ClanHeadquartersUpgradeKind::ComfortDecor: return ComfortDecorLevel1Days;
        case ClanHeadquartersUpgradeKind::ForgeWorkshop: return ForgeWorkshopLevel1Days;
        case ClanHeadquartersUpgradeKind::AlchemyWorkshop: return AlchemyWorkshopDays;
        case ClanHeadquartersUpgradeKind::InfirmaryModule: return InfirmaryModuleDays;
        case ClanHeadquartersUpgradeKind::ArcaneLibrary: return ArcaneLibraryDays;
        case ClanHeadquartersUpgradeKind::TrainingHall: return TrainingHallDays;
        case ClanHeadquartersUpgradeKind::LogisticsDepot: return LogisticsDepotDays;
        case ClanHeadquartersUpgradeKind::None: break;
    }
    return 0;
}

int ClanHeadquartersSystem::upgradeDurationDays(const Player& player, ClanHeadquartersUpgradeKind kind)
{
    const ClanHeadquartersStatus st = statusFor(player);
    if (kind == ClanHeadquartersUpgradeKind::BuildingExpansion)
    {
        if (st.buildingLevel == 2) return BuildingLevel3Days;
        if (st.buildingLevel == 3) return BuildingLevel4Days;
        if (st.buildingLevel == 4) return BuildingLevel5Days;
    }
    if (kind == ClanHeadquartersUpgradeKind::QuestBoard)
    {
        if (st.questBoardLevel == 2) return QuestBoardLevel3Days;
        if (st.questBoardLevel == 3) return QuestBoardLevel4Days;
    }
    if (kind == ClanHeadquartersUpgradeKind::MissionChest)
    {
        if (st.missionChestLevel == 1) return MissionChestLevel2Days;
        if (st.missionChestLevel == 2) return MissionChestLevel3Days;
    }
    if (kind == ClanHeadquartersUpgradeKind::CommonRoomBar && st.commonRoomBarLevel == 1)
        return CommonRoomBarLevel2Days;
    if (kind == ClanHeadquartersUpgradeKind::ComfortDecor && st.comfortDecorLevel == 1)
        return ComfortDecorLevel2Days;
    if (kind == ClanHeadquartersUpgradeKind::ForgeWorkshop && st.forgeWorkshopLevel == 1)
        return ForgeWorkshopLevel2Days;
    return upgradeDurationDays(kind);
}

std::string ClanHeadquartersSystem::upgradeDisplayName(ClanHeadquartersUpgradeKind kind)
{
    switch (kind)
    {
        case ClanHeadquartersUpgradeKind::BuildingExpansion: return "Agrandissement général du QG";
        case ClanHeadquartersUpgradeKind::ExtraBed: return "Nouvelle chambre / lit de recrue";
        case ClanHeadquartersUpgradeKind::QuestBoard: return "Amélioration du tableau de quêtes";
        case ClanHeadquartersUpgradeKind::MissionChest: return "Caisse de missions du clan";
        case ClanHeadquartersUpgradeKind::CommonRoomBar: return "Bar / salle commune du clan";
        case ClanHeadquartersUpgradeKind::ComfortDecor: return "Confort & décoration du QG";
        case ClanHeadquartersUpgradeKind::ForgeWorkshop: return "Atelier de forge du clan";
        case ClanHeadquartersUpgradeKind::AlchemyWorkshop: return "Atelier d'alchimie du clan";
        case ClanHeadquartersUpgradeKind::InfirmaryModule: return "Infirmerie du clan";
        case ClanHeadquartersUpgradeKind::ArcaneLibrary: return "Bibliothèque arcanique & tactique";
        case ClanHeadquartersUpgradeKind::TrainingHall: return "Salle d'entraînement du clan";
        case ClanHeadquartersUpgradeKind::LogisticsDepot: return "Logistique & entrepôt du clan";
        case ClanHeadquartersUpgradeKind::None: break;
    }
    return "Aucune amélioration";
}

ClanHeadquartersStatus ClanHeadquartersSystem::statusFor(const Player& player)
{
    ClanHeadquartersStatus status;
    const PlayerJournalRecord* start = findRecord(player, "clan_hq_construction", "base");
    const PlayerJournalRecord* built = findRecord(player, "clan_hq_state", "built");

    if (start != nullptr)
    {
        status.constructionStarted = true;
        status.cityId = stringField(start->label, "city", start->locationId);
        status.constructionStartedDay = intField(start->label, "started_day", start->lastDay);
        status.constructionReadyDay = intField(start->label, "ready_day", status.constructionStartedDay + BaseConstructionDays);
    }
    if (built != nullptr && built->count > 0)
    {
        status.built = true;
        status.cityId = stringField(built->label, "city", status.cityId.empty() ? built->locationId : status.cityId);
        status.buildingLevel = std::clamp(1 + player.getCanonicalJournalCategoryTotal("clan_hq_building_expansions"), 1, MaxBuildingLevel);
        status.bedCapacity = BaseBedCapacity + player.getCanonicalJournalCategoryTotal("clan_hq_extra_beds");
        if (status.buildingLevel >= 5)
        {
            status.maxBedCapacity = BuildingLevel5MaxBeds;
            status.moduleCapacity = BuildingLevel5ModuleCapacity;
        }
        else if (status.buildingLevel >= 4)
        {
            status.maxBedCapacity = BuildingLevel4MaxBeds;
            status.moduleCapacity = BuildingLevel4ModuleCapacity;
        }
        else if (status.buildingLevel >= 3)
        {
            status.maxBedCapacity = BuildingLevel3MaxBeds;
            status.moduleCapacity = BuildingLevel3ModuleCapacity;
        }
        else if (status.buildingLevel >= 2)
        {
            status.maxBedCapacity = BuildingLevel2MaxBeds;
            status.moduleCapacity = BuildingLevel2ModuleCapacity;
        }
        else
        {
            status.maxBedCapacity = BaseBedCapacity;
            status.moduleCapacity = BaseModuleCapacity;
        }
        status.questBoardLevel = 1 + player.getCanonicalJournalCategoryTotal("clan_hq_quest_board_upgrades");
        status.missionChestLevel = player.getCanonicalJournalCategoryTotal("clan_hq_mission_chest_upgrades");
        status.commonRoomBarLevel = player.getCanonicalJournalCategoryTotal("clan_hq_common_room_bar_upgrades");
        status.comfortDecorLevel = player.getCanonicalJournalCategoryTotal("clan_hq_comfort_decor_upgrades");
        status.forgeWorkshopLevel = player.getCanonicalJournalCategoryTotal("clan_hq_forge_workshop_upgrades");
        status.alchemyWorkshopLevel = player.getCanonicalJournalCategoryTotal("clan_hq_alchemy_workshop_upgrades");
        status.infirmaryLevel = player.getCanonicalJournalCategoryTotal("clan_hq_infirmary_upgrades");
        status.arcaneLibraryLevel = player.getCanonicalJournalCategoryTotal("clan_hq_arcane_library_upgrades");
        status.trainingHallLevel = player.getCanonicalJournalCategoryTotal("clan_hq_training_hall_upgrades");
        status.logisticsDepotLevel = player.getCanonicalJournalCategoryTotal("clan_hq_logistics_depot_upgrades");

        if (const PlayerJournalRecord* specRec = findRecord(player, "clan_hq_specialization", "chosen"))
        {
            if (specRec->count > 0)
            {
                status.clanSpecialization = clanSpecializationFromId(stringField(specRec->label, "spec", "none"));
            }
        }
        if (const PlayerJournalRecord* themeRec = findRecord(player, "clan_hq_bar_theme", "active"))
        {
            if (themeRec->count > 0)
            {
                status.barTheme = barThemeFromId(stringField(themeRec->label, "theme", "default"));
            }
        }

        long long baseChestCap = 0;
        if (status.missionChestLevel >= 3) baseChestCap = MissionChestLevel3CapacityCopper;
        else if (status.missionChestLevel == 2) baseChestCap = MissionChestLevel2CapacityCopper;
        else if (status.missionChestLevel == 1) baseChestCap = MissionChestLevel1CapacityCopper;
        if (status.clanSpecialization == ClanSpecialization::MerchantGuild && baseChestCap > 0)
        {
            baseChestCap = baseChestCap * 120 / 100;
        }
        status.missionChestCapacityCopper = baseChestCap;
        const long long deposited = std::max(0, recordCount(player, "clan_hq_mission_chest_deposits", "funds"));
        const long long withdrawn = std::max(0, recordCount(player, "clan_hq_mission_chest_withdrawals", "funds"));
        status.missionChestStoredCopper = std::clamp<long long>(deposited - withdrawn, 0, status.missionChestCapacityCopper);
        status.modulesUsed = BaseModuleCapacity
            + (status.missionChestLevel > 0 ? 1 : 0)
            + (status.commonRoomBarLevel > 0 ? 1 : 0)
            + (status.forgeWorkshopLevel > 0 ? 1 : 0)
            + (status.alchemyWorkshopLevel > 0 ? 1 : 0)
            + (status.infirmaryLevel > 0 ? 1 : 0)
            + (status.arcaneLibraryLevel > 0 ? 1 : 0)
            + (status.trainingHallLevel > 0 ? 1 : 0)
            + (status.logisticsDepotLevel > 0 ? 1 : 0);
        status.counterAvailable = true;
    }
    return status;
}

ClanHeadquartersUpgradeStatus ClanHeadquartersSystem::upgradeStatusFor(const Player& player)
{
    ClanHeadquartersUpgradeStatus status;
    const PlayerJournalRecord* started = findRecord(player, "clan_hq_upgrade_jobs_started", "active");
    if (started == nullptr) return status;

    const int completed = recordCount(player, "clan_hq_upgrade_jobs_completed", "active");
    if (started->count <= completed) return status;

    status.active = true;
    status.kind = upgradeKindFromId(stringField(started->label, "kind", "none"));
    status.targetLevel = intField(started->label, "target", 0);
    status.startedDay = intField(started->label, "started_day", started->lastDay);
    status.readyDay = intField(started->label, "ready_day", status.startedDay + upgradeDurationDays(status.kind));
    return status;
}

bool ClanHeadquartersSystem::canStartConstruction(const Player& player, std::string& reason)
{
    const ClanHeadquartersStatus status = statusFor(player);
    if (status.built)
    {
        reason = "Ce personnage possède déjà son unique QG de clan.";
        return false;
    }
    if (status.constructionStarted)
    {
        reason = "La construction de l'unique QG est déjà lancée.";
        return false;
    }
    if (!groupTestPassed(player) || !hasNamedClan(player))
    {
        reason = "Le QG demande d'abord le test de groupe de la guilde et un nom de clan enregistré.";
        return false;
    }
    if (player.getInventory().getTotalCopper() < BaseConstructionCostCopper)
    {
        reason = "Fonds insuffisants pour lancer le chantier.";
        return false;
    }
    if (!hasMaterialsFor(player, baseConstructionMaterials(), reason)) return false;
    reason = "Le chantier peut être lancé.";
    return true;
}

bool ClanHeadquartersSystem::startConstruction(Player& player, std::string& reason)
{
    if (!canStartConstruction(player, reason)) return false;

    if (!player.getInventory().spendCopper(BaseConstructionCostCopper))
    {
        reason = "Le paiement du chantier a échoué.";
        return false;
    }

    for (const ClanHeadquartersMaterialRequirement& requirement : baseConstructionMaterials())
    {
        if (!player.getInventory().removeMaterialQuantityById(requirement.materialId, requirement.quantity))
        {
            player.getInventory().earnCopper(BaseConstructionCostCopper);
            reason = "Le chantier n'a pas pu réserver tous les matériaux. Le paiement a été rendu.";
            return false;
        }
    }

    const int startedDay = player.getWorldDaysElapsed();
    const int readyDay = startedDay + BaseConstructionDays;
    std::ostringstream label;
    label << "city=" << player.getCurrentCityId()
          << " | started_day=" << startedDay
          << " | ready_day=" << readyDay
          << " | base_beds=" << BaseBedCapacity
          << " | base_board=1 | counter=1";
    player.recordCanonicalEvent("clan_hq_construction", "base", label.str(), 1);
    player.recordCanonicalEvent("clan_hq_investment", "base", "Construction initiale du QG", 1);
    reason = "Construction lancée. Le QG de base demande plusieurs jours de chantier.";
    return true;
}

bool ClanHeadquartersSystem::completeConstructionIfReady(Player& player)
{
    ClanHeadquartersStatus status = statusFor(player);
    if (status.built || !status.constructionStarted || status.constructionReadyDay < 0) return false;
    if (player.getWorldDaysElapsed() < status.constructionReadyDay) return false;

    std::ostringstream label;
    label << "city=" << status.cityId
          << " | built_day=" << player.getWorldDaysElapsed()
          << " | building_level=1 | beds=2 | quest_board=1 | counter=1";
    player.recordCanonicalEvent("clan_hq_state", "built", label.str(), 1);
    player.recordCanonicalEvent("clan_hq_modules", "counter", "Comptoir du QG installé", 1);
    player.recordCanonicalEvent("clan_hq_modules", "quest_board", "Tableau de quêtes de clan niveau 1 installé", 1);
    player.recordCanonicalEvent("clan_hq_modules", "bedroom_base", "Deux chambres/lits de recrues disponibles", 1);
    player.recordCanonicalEvent("clan_hq_passive_clock", "last_check", "Horloge d'activité du QG initialisée", 1);
    return true;
}

bool ClanHeadquartersSystem::canStartUpgrade(const Player& player, ClanHeadquartersUpgradeKind kind, std::string& reason)
{
    const ClanHeadquartersStatus status = statusFor(player);
    if (!status.built)
    {
        reason = "Le QG doit d'abord être construit.";
        return false;
    }
    if (player.getCurrentCityId() != status.cityId)
    {
        reason = "Les travaux doivent être commandés depuis la ville où se trouve le QG.";
        return false;
    }
    if (upgradeStatusFor(player).active)
    {
        reason = "Un chantier d'amélioration est déjà en cours au QG.";
        return false;
    }

    switch (kind)
    {
        case ClanHeadquartersUpgradeKind::BuildingExpansion:
            if (status.buildingLevel >= MaxBuildingLevel)
            {
                reason = "Le QG a déjà atteint le niveau structurel maximum prévu (5).";
                return false;
            }
            if (status.buildingLevel == 2)
            {
                const int optionalModules = std::max(0, status.modulesUsed - BaseModuleCapacity);
                if (status.questBoardLevel < 2)
                {
                    reason = "Le passage au QG niveau 3 demande au minimum un tableau de quêtes niveau 2.";
                    return false;
                }
                if (optionalModules < 2)
                {
                    reason = "Le passage au QG niveau 3 demande au moins deux vrais modules de service installés (caisse, bar, forge...).";
                    return false;
                }
                if (status.bedCapacity < 3)
                {
                    reason = "Le passage au QG niveau 3 demande au moins une chambre supplémentaire : le clan doit déjà avoir réellement commencé à grandir.";
                    return false;
                }
            }
            else if (status.buildingLevel == 3)
            {
                const int optionalModules = std::max(0, status.modulesUsed - BaseModuleCapacity);
                if (status.questBoardLevel < 3)
                {
                    reason = "Le passage au QG niveau 4 demande un tableau de quêtes niveau 3.";
                    return false;
                }
                if (status.bedCapacity < 5)
                {
                    reason = "Le passage au QG niveau 4 demande au moins 5 lits installés.";
                    return false;
                }
                if (status.forgeWorkshopLevel < 1 || optionalModules < 4)
                {
                    reason = "Le passage au QG niveau 4 demande la forge et au moins 4 vrais modules de service installés.";
                    return false;
                }
            }
            else if (status.buildingLevel == 4)
            {
                const int optionalModules = std::max(0, status.modulesUsed - BaseModuleCapacity);
                if (status.questBoardLevel < 4)
                {
                    reason = "Le bastion niveau 5 demande un tableau de quêtes niveau 4.";
                    return false;
                }
                if (status.bedCapacity < 8)
                {
                    reason = "Le bastion niveau 5 demande au moins 8 lits installés.";
                    return false;
                }
                if (status.commonRoomBarLevel < 2 || status.comfortDecorLevel < 2)
                {
                    reason = "Le bastion niveau 5 demande le Bar niveau 2 et le Confort niveau 2.";
                    return false;
                }
                if (status.alchemyWorkshopLevel < 1 || optionalModules < 6)
                {
                    reason = "Le bastion niveau 5 demande l'atelier d'alchimie et au moins 6 modules de service installés.";
                    return false;
                }
                if (status.clanSpecialization == ClanSpecialization::None)
                {
                    reason = "Le bastion niveau 5 demande d'avoir choisi une spécialisation globale de clan.";
                    return false;
                }
            }
            break;
        case ClanHeadquartersUpgradeKind::ExtraBed:
            if (status.buildingLevel < 2)
            {
                reason = "Le QG de base est plein : agrandis d'abord le bâtiment au niveau 2.";
                return false;
            }
            if (status.bedCapacity >= status.maxBedCapacity)
            {
                reason = "La capacité de chambres actuelle est déjà au maximum pour cette taille de bâtiment.";
                return false;
            }
            break;
        case ClanHeadquartersUpgradeKind::QuestBoard:
            if (status.buildingLevel < 2)
            {
                reason = "Le tableau niveau 2 demande d'abord un QG agrandi.";
                return false;
            }
            if (status.questBoardLevel == 2 && status.buildingLevel < 3)
            {
                reason = "Le tableau niveau 3 demande un QG niveau 3.";
                return false;
            }
            if (status.questBoardLevel == 3 && status.buildingLevel < 4)
            {
                reason = "Le tableau niveau 4 demande un QG niveau 4.";
                return false;
            }
            if (status.questBoardLevel >= 4)
            {
                reason = "Le tableau de quêtes a déjà atteint son niveau maximal (4).";
                return false;
            }
            break;
        case ClanHeadquartersUpgradeKind::MissionChest:
            if (status.buildingLevel < 2 || status.questBoardLevel < 2)
            {
                reason = "La caisse de missions demande un QG niveau 2 et un tableau de quêtes niveau 2.";
                return false;
            }
            if (status.missionChestLevel == 1 && status.buildingLevel < 3)
            {
                reason = "La caisse de missions niveau 2 demande un QG niveau 3.";
                return false;
            }
            if (status.missionChestLevel == 2 && status.buildingLevel < 4)
            {
                reason = "La caisse de missions niveau 3 demande un QG niveau 4.";
                return false;
            }
            if (status.missionChestLevel >= 3)
            {
                reason = "La caisse de missions est déjà au niveau maximal (3).";
                return false;
            }
            if (status.missionChestLevel == 0 && status.modulesUsed >= status.moduleCapacity)
            {
                reason = "Aucun emplacement de module n'est disponible dans le bâtiment actuel.";
                return false;
            }
            break;
        case ClanHeadquartersUpgradeKind::CommonRoomBar:
            if (status.buildingLevel < 2)
            {
                reason = "Le bar / salle commune demande un QG agrandi au niveau 2.";
                return false;
            }
            if (status.commonRoomBarLevel == 1 && status.buildingLevel < 3)
            {
                reason = "Le Bar niveau 2 (personnalisable) demande un QG niveau 3.";
                return false;
            }
            if (status.commonRoomBarLevel >= 2)
            {
                reason = "Le bar / salle commune est déjà au niveau maximal (2).";
                return false;
            }
            if (status.commonRoomBarLevel == 0 && status.modulesUsed >= status.moduleCapacity)
            {
                reason = "Aucun emplacement de module n'est disponible dans le bâtiment actuel.";
                return false;
            }
            break;
        case ClanHeadquartersUpgradeKind::ComfortDecor:
            if (status.buildingLevel < 2)
            {
                reason = "Le confort / la décoration niveau 1 demande d'abord un QG agrandi au niveau 2.";
                return false;
            }
            if (status.comfortDecorLevel == 1 && status.buildingLevel < 3)
            {
                reason = "Le confort / la décoration niveau 2 demande un QG niveau 3.";
                return false;
            }
            if (status.comfortDecorLevel >= 2)
            {
                reason = "Le confort / la décoration est déjà au niveau maximal (2).";
                return false;
            }
            // Furnishings improve existing rooms and therefore do not consume a workshop/module slot.
            break;
        case ClanHeadquartersUpgradeKind::ForgeWorkshop:
            if (status.buildingLevel < 2)
            {
                reason = "L'atelier de forge demande un QG agrandi au niveau 2.";
                return false;
            }
            if (status.forgeWorkshopLevel == 1)
            {
                const ClanBlacksmithStatus smith = ClanBlacksmithSystem::statusFor(player);
                if (status.buildingLevel < 3 || !smith.hired || smith.skillLevel < 3)
                {
                    reason = "La forge niveau 2 demande un QG niveau 3 et un forgeron recruté niveau 3 minimum.";
                    return false;
                }
            }
            if (status.forgeWorkshopLevel >= 2)
            {
                reason = "L'atelier de forge est déjà au niveau maximal (2).";
                return false;
            }
            if (status.forgeWorkshopLevel == 0 && status.modulesUsed >= status.moduleCapacity)
            {
                reason = "Aucun emplacement de module n'est disponible dans le bâtiment actuel.";
                return false;
            }
            break;
        case ClanHeadquartersUpgradeKind::AlchemyWorkshop:
            if (status.buildingLevel < 3)
            {
                reason = "L'atelier d'alchimie demande un QG niveau 3.";
                return false;
            }
            if (status.alchemyWorkshopLevel >= 1)
            {
                reason = "L'atelier d'alchimie du clan est déjà construit.";
                return false;
            }
            if (status.modulesUsed >= status.moduleCapacity)
            {
                reason = "Aucun emplacement de module n'est disponible dans le bâtiment actuel.";
                return false;
            }
            break;
        case ClanHeadquartersUpgradeKind::InfirmaryModule:
            if (status.buildingLevel < 3)
            {
                reason = "L'infirmerie du clan demande un QG niveau 3.";
                return false;
            }
            if (status.infirmaryLevel >= 1)
            {
                reason = "L'infirmerie du clan est déjà construite.";
                return false;
            }
            if (status.modulesUsed >= status.moduleCapacity)
            {
                reason = "Aucun emplacement de module n'est disponible dans le bâtiment actuel.";
                return false;
            }
            break;
        case ClanHeadquartersUpgradeKind::ArcaneLibrary:
            if (status.buildingLevel < 3)
            {
                reason = "La bibliothèque arcanique demande un QG niveau 3.";
                return false;
            }
            if (status.arcaneLibraryLevel >= 1)
            {
                reason = "La bibliothèque arcanique du clan est déjà construite.";
                return false;
            }
            if (status.modulesUsed >= status.moduleCapacity)
            {
                reason = "Aucun emplacement de module n'est disponible dans le bâtiment actuel.";
                return false;
            }
            break;
        case ClanHeadquartersUpgradeKind::TrainingHall:
            if (status.buildingLevel < 3)
            {
                reason = "La salle d'entraînement du clan demande un QG niveau 3.";
                return false;
            }
            if (status.trainingHallLevel >= 1)
            {
                reason = "La salle d'entraînement du clan est déjà construite.";
                return false;
            }
            if (status.modulesUsed >= status.moduleCapacity)
            {
                reason = "Aucun emplacement de module n'est disponible dans le bâtiment actuel.";
                return false;
            }
            break;
        case ClanHeadquartersUpgradeKind::LogisticsDepot:
            if (status.buildingLevel < 3)
            {
                reason = "La logistique & entrepôt du clan demande un QG niveau 3.";
                return false;
            }
            if (status.logisticsDepotLevel >= 1)
            {
                reason = "La logistique & entrepôt du clan est déjà installée.";
                return false;
            }
            if (status.modulesUsed >= status.moduleCapacity)
            {
                reason = "Aucun emplacement de module n'est disponible dans le bâtiment actuel.";
                return false;
            }
            break;
        case ClanHeadquartersUpgradeKind::None:
            reason = "Aucune amélioration valide n'a été choisie.";
            return false;
    }

    const long long cost = upgradeCostCopper(player, kind);
    if (player.getInventory().getTotalCopper() < cost)
    {
        reason = "Fonds insuffisants pour cette amélioration.";
        return false;
    }
    if (!hasMaterialsFor(player, upgradeMaterials(player, kind), reason)) return false;

    reason = "Le chantier d'amélioration peut être lancé.";
    return true;
}

bool ClanHeadquartersSystem::startUpgrade(Player& player, ClanHeadquartersUpgradeKind kind, std::string& reason)
{
    if (!canStartUpgrade(player, kind, reason)) return false;

    const long long cost = upgradeCostCopper(player, kind);
    if (!player.getInventory().spendCopper(cost))
    {
        reason = "Le paiement de l'amélioration a échoué.";
        return false;
    }
    for (const ClanHeadquartersMaterialRequirement& requirement : upgradeMaterials(player, kind))
    {
        if (!player.getInventory().removeMaterialQuantityById(requirement.materialId, requirement.quantity))
        {
            player.getInventory().earnCopper(cost);
            reason = "Le chantier n'a pas pu réserver tous les matériaux. Le paiement a été rendu.";
            return false;
        }
    }

    const ClanHeadquartersStatus current = statusFor(player);
    int target = 0;
    if (kind == ClanHeadquartersUpgradeKind::BuildingExpansion) target = current.buildingLevel + 1;
    else if (kind == ClanHeadquartersUpgradeKind::ExtraBed) target = current.bedCapacity + 1;
    else if (kind == ClanHeadquartersUpgradeKind::QuestBoard) target = current.questBoardLevel + 1;
    else if (kind == ClanHeadquartersUpgradeKind::MissionChest) target = current.missionChestLevel + 1;
    else if (kind == ClanHeadquartersUpgradeKind::CommonRoomBar) target = current.commonRoomBarLevel + 1;
    else if (kind == ClanHeadquartersUpgradeKind::ComfortDecor) target = current.comfortDecorLevel + 1;
    else if (kind == ClanHeadquartersUpgradeKind::ForgeWorkshop) target = current.forgeWorkshopLevel + 1;
    else if (kind == ClanHeadquartersUpgradeKind::AlchemyWorkshop) target = current.alchemyWorkshopLevel + 1;
    else if (kind == ClanHeadquartersUpgradeKind::InfirmaryModule) target = current.infirmaryLevel + 1;
    else if (kind == ClanHeadquartersUpgradeKind::ArcaneLibrary) target = current.arcaneLibraryLevel + 1;
    else if (kind == ClanHeadquartersUpgradeKind::TrainingHall) target = current.trainingHallLevel + 1;
    else if (kind == ClanHeadquartersUpgradeKind::LogisticsDepot) target = current.logisticsDepotLevel + 1;

    const int startedDay = player.getWorldDaysElapsed();
    const int readyDay = startedDay + upgradeDurationDays(player, kind);
    std::ostringstream label;
    label << "kind=" << upgradeKindId(kind)
          << " | target=" << target
          << " | started_day=" << startedDay
          << " | ready_day=" << readyDay
          << " | city=" << current.cityId;
    player.recordCanonicalEvent("clan_hq_upgrade_jobs_started", "active", label.str(), 1);
    player.recordCanonicalEvent("clan_hq_investment", upgradeKindId(kind), upgradeDisplayName(kind), 1);
    reason = upgradeDisplayName(kind) + " : chantier lancé pour environ " + std::to_string(upgradeDurationDays(player, kind)) + " jour(s).";
    return true;
}

bool ClanHeadquartersSystem::completeUpgradeIfReady(Player& player, std::string* completionMessage)
{
    const ClanHeadquartersUpgradeStatus upgrade = upgradeStatusFor(player);
    if (!upgrade.active || upgrade.readyDay < 0 || player.getWorldDaysElapsed() < upgrade.readyDay) return false;

    std::string message;
    switch (upgrade.kind)
    {
        case ClanHeadquartersUpgradeKind::BuildingExpansion:
            player.recordCanonicalEvent(
                "clan_hq_building_expansions",
                "level_" + std::to_string(upgrade.targetLevel),
                "Agrandissement général terminé : QG niveau " + std::to_string(upgrade.targetLevel),
                1
            );
            player.recordCanonicalEvent(
                "clan_hq_modules",
                "expansion_level_" + std::to_string(upgrade.targetLevel),
                upgrade.targetLevel >= 3 ? "Nouvelle aile de clan, réserves et fondations renforcées" : "Aile supplémentaire et fondations renforcées",
                1
            );
            if (upgrade.targetLevel >= 5)
                message = "Le QG atteint son palier final : Bastion de Clan niveau 5 (" + std::to_string(BuildingLevel5MaxBeds) + " lits max, " + std::to_string(BuildingLevel5ModuleCapacity) + " modules max).";
            else if (upgrade.targetLevel == 4)
                message = "Le QG atteint le niveau 4 (" + std::to_string(BuildingLevel4MaxBeds) + " lits max, " + std::to_string(BuildingLevel4ModuleCapacity) + " modules max). Le tableau niveau 4 et la caisse niveau 3 sont désormais accessibles.";
            else if (upgrade.targetLevel == 3)
                message = "Le QG atteint le niveau 3 (" + std::to_string(BuildingLevel3MaxBeds) + " lits max, " + std::to_string(BuildingLevel3ModuleCapacity) + " modules max). Les ateliers spécialisés (alchimie, infirmerie, bibliothèque, entraînement, logistique) et la spécialisation de clan s'ouvrent.";
            else
                message = "Le QG atteint le niveau 2. Le plafond de chambres passe à " + std::to_string(BuildingLevel2MaxBeds) + " et davantage de modules pourront être installés.";
            break;
        case ClanHeadquartersUpgradeKind::ExtraBed:
            player.recordCanonicalEvent(
                "clan_hq_extra_beds",
                "bed_" + std::to_string(upgrade.targetLevel),
                "Nouvelle chambre de recrue terminée : capacité " + std::to_string(upgrade.targetLevel),
                1
            );
            message = "Une nouvelle chambre est terminée. Le QG peut maintenant loger " + std::to_string(upgrade.targetLevel) + " recrue(s).";
            break;
        case ClanHeadquartersUpgradeKind::QuestBoard:
            player.recordCanonicalEvent(
                "clan_hq_quest_board_upgrades",
                "level_" + std::to_string(upgrade.targetLevel),
                "Tableau de quêtes du clan amélioré au niveau " + std::to_string(upgrade.targetLevel),
                1
            );
            player.recordCanonicalEvent("clan_hq_modules", "quest_board_level_2", "Tableau de quêtes renforcé : contrats E/D accessibles", 1);
            message = "Le tableau de quêtes atteint le niveau " + std::to_string(upgrade.targetLevel) + ". Il peut maintenant proposer des contrats de clan plus sérieux, jusqu'aux rangs E/D.";
            break;
        case ClanHeadquartersUpgradeKind::MissionChest:
            player.recordCanonicalEvent(
                "clan_hq_mission_chest_upgrades",
                "level_" + std::to_string(upgrade.targetLevel),
                "Caisse de missions installée au niveau " + std::to_string(upgrade.targetLevel),
                1
            );
            player.recordCanonicalEvent("clan_hq_modules", "mission_chest_level_1", "Caisse de missions et registre de versements installés", 1);
            message = "La caisse de missions est opérationnelle. Une petite part des contrats autonomes peut désormais être versée au clan, avec un plafond de " + std::to_string(MissionChestLevel1CapacityCopper) + " PC.";
            break;
        case ClanHeadquartersUpgradeKind::CommonRoomBar:
            player.recordCanonicalEvent(
                "clan_hq_common_room_bar_upgrades",
                "level_" + std::to_string(upgrade.targetLevel),
                "Bar / salle commune installé au niveau " + std::to_string(upgrade.targetLevel),
                1
            );
            player.recordCanonicalEvent("clan_hq_modules", "common_room_bar_level_1", "Bar, tables et espace commun du clan installés", 1);
            message = "Le bar / salle commune est opérationnel. Il offre un moment social et une petite récupération payante une fois par jour, sans bonus de combat permanent.";
            break;
        case ClanHeadquartersUpgradeKind::ComfortDecor:
            player.recordCanonicalEvent(
                "clan_hq_comfort_decor_upgrades",
                "level_" + std::to_string(upgrade.targetLevel),
                "Confort et décoration du QG améliorés au niveau " + std::to_string(upgrade.targetLevel),
                1
            );
            player.recordCanonicalEvent("clan_hq_furnishings", "comfort_decor_level_1", "Literie, éclairage, tables et décoration commune améliorés", 1);
            message = "Le QG gagne en confort : meilleure literie, éclairage, mobilier et décoration commune. Cela ne consomme pas un emplacement d'atelier et débloque l'organisation de fêtes de QG.";
            break;
        case ClanHeadquartersUpgradeKind::ForgeWorkshop:
            player.recordCanonicalEvent(
                "clan_hq_forge_workshop_upgrades",
                "level_" + std::to_string(upgrade.targetLevel),
                "Atelier de forge du clan installé au niveau " + std::to_string(upgrade.targetLevel),
                1
            );
            player.recordCanonicalEvent(
                "clan_hq_modules",
                "forge_workshop_level_" + std::to_string(upgrade.targetLevel),
                upgrade.targetLevel >= 2 ? "Double foyer, seconde enclume et poste d'apprenti installés" : "Foyer, enclume, établi et outils de forge de base installés",
                1
            );
            message = upgrade.targetLevel >= 2
                ? "La forge niveau 2 est terminée : plafond de réparation rehaussé, armures magiques prises en charge et mentorat d'un apprenti débloqué."
                : "L'atelier de forge niveau 1 est opérationnel. Il faut encore recruter un vrai artisan : le bâtiment seul ne sait ni réparer ni fabriquer quoi que ce soit.";
            break;
        case ClanHeadquartersUpgradeKind::AlchemyWorkshop:
            player.recordCanonicalEvent("clan_hq_alchemy_workshop_upgrades", "level_1", "Atelier d'alchimie du clan installé", 1);
            player.recordCanonicalEvent("clan_hq_modules", "alchemy_workshop_level_1", "Paillasses, alambics et réserve d'alchimie installés", 1);
            message = "L'atelier d'alchimie est terminé. Recrute un alchimiste de clan pour préparer potions, antidotes et élixirs à partir de tes matériaux.";
            break;
        case ClanHeadquartersUpgradeKind::InfirmaryModule:
            player.recordCanonicalEvent("clan_hq_infirmary_upgrades", "level_1", "Infirmerie du clan installée", 1);
            player.recordCanonicalEvent("clan_hq_modules", "infirmary_level_1", "Couchettes médicales et armoire de soins du clan installées", 1);
            message = "L'infirmerie du clan est prête : soins quotidiens ciblés et soutien de récupération pour le joueur et les recrues (sans annuler les cicatrices permanentes).";
            break;
        case ClanHeadquartersUpgradeKind::ArcaneLibrary:
            player.recordCanonicalEvent("clan_hq_arcane_library_upgrades", "level_1", "Bibliothèque arcanique et tactique installée", 1);
            player.recordCanonicalEvent("clan_hq_modules", "arcane_library_level_1", "Rayonnages, manuscrits et table d'étude arcanique installés", 1);
            message = "La bibliothèque arcanique du clan est ouverte : séances d'étude quotidiennes faisant progresser Œil du détail et Focalisation arcanique.";
            break;
        case ClanHeadquartersUpgradeKind::TrainingHall:
            player.recordCanonicalEvent("clan_hq_training_hall_upgrades", "level_1", "Salle d'entraînement du clan installée", 1);
            player.recordCanonicalEvent("clan_hq_modules", "training_hall_level_1", "Mannequins, râteliers et piste d'entraînement installés", 1);
            message = "La salle d'entraînement du clan est ouverte : exercices quotidiens pour tes maîtrises organiques et l'entraînement mêlée des mages.";
            break;
        case ClanHeadquartersUpgradeKind::LogisticsDepot:
            player.recordCanonicalEvent("clan_hq_logistics_depot_upgrades", "level_1", "Logistique et entrepôt du clan installés", 1);
            player.recordCanonicalEvent("clan_hq_modules", "logistics_depot_level_1", "Caisses, stocks de route et registre logistique installés", 1);
            message = "La logistique & entrepôt du clan est opérationnelle : +15% sur la part de caisse des missions autonomes et rations de survie à tarif de clan.";
            break;
        case ClanHeadquartersUpgradeKind::None:
            return false;
    }

    player.recordCanonicalEvent("clan_hq_upgrade_jobs_completed", "active", "Chantier terminé : " + upgradeDisplayName(upgrade.kind), 1);
    if (completionMessage != nullptr) *completionMessage = message;
    return true;
}

std::vector<std::string> ClanHeadquartersSystem::eligibleRecruitNames(const Player& player)
{
    std::vector<std::string> names;
    for (const PlayerJournalRecord& record : player.getCanonicalJournalRecords())
    {
        if (record.category != "pnj_recrutables_retenus" || record.count <= 0 || record.key.empty()) continue;
        if (recruitDismissed(player, record.key) || !recruitActuallyRecruited(player, record)) continue;
        if (std::find(names.begin(), names.end(), record.key) == names.end()) names.push_back(record.key);
    }
    std::sort(names.begin(), names.end());
    return names;
}

bool ClanHeadquartersSystem::isResidentRecruit(const Player& player, const std::string& recruitName)
{
    if (recruitName.empty()) return false;
    return recordCount(player, "clan_hq_members_joined", recruitName)
        > recordCount(player, "clan_hq_members_left", recruitName);
}

std::vector<std::string> ClanHeadquartersSystem::residentRecruitNames(const Player& player)
{
    std::vector<std::string> names;
    for (const std::string& name : eligibleRecruitNames(player))
    {
        if (isResidentRecruit(player, name)) names.push_back(name);
    }
    return names;
}

bool ClanHeadquartersSystem::assignRecruit(Player& player, const std::string& recruitName, std::string& reason)
{
    const ClanHeadquartersStatus status = statusFor(player);
    if (!status.built)
    {
        reason = "Le QG doit être terminé avant d'y rattacher une recrue.";
        return false;
    }
    const std::vector<std::string> eligible = eligibleRecruitNames(player);
    if (std::find(eligible.begin(), eligible.end(), recruitName) == eligible.end())
    {
        reason = "Cette recrue n'est pas un membre recruté disponible du clan.";
        return false;
    }
    if (isResidentRecruit(player, recruitName))
    {
        reason = recruitName + " est déjà rattaché au QG.";
        return false;
    }
    if (static_cast<int>(residentRecruitNames(player).size()) >= status.bedCapacity)
    {
        reason = status.bedCapacity >= status.maxBedCapacity
            ? "Tous les lits sont attribués et le bâtiment a atteint son plafond actuel. Un agrandissement sera nécessaire."
            : "Tous les lits sont attribués. Construis une chambre supplémentaire au QG.";
        return false;
    }

    player.recordCanonicalEvent("clan_hq_members_joined", recruitName, recruitName + " rejoint le QG du clan", 1);
    reason = recruitName + " possède désormais une place au QG et reste dans l'entourage du clan.";
    return true;
}

bool ClanHeadquartersSystem::removeRecruit(Player& player, const std::string& recruitName, std::string& reason)
{
    if (!isResidentRecruit(player, recruitName))
    {
        reason = "Cette recrue n'est pas actuellement rattachée au QG.";
        return false;
    }
    player.recordCanonicalEvent("clan_hq_members_left", recruitName, recruitName + " quitte sa chambre du QG sans être effacé de l'historique", 1);
    reason = recruitName + " libère sa place au QG. Son historique de clan reste conservé.";
    return true;
}

bool ClanHeadquartersSystem::collectMissionChest(Player& player, long long& collectedCopper, std::string& reason)
{
    collectedCopper = 0;
    const ClanHeadquartersStatus status = statusFor(player);
    if (!status.built || status.missionChestLevel <= 0)
    {
        reason = "Aucune caisse de missions n'est installée au QG.";
        return false;
    }
    if (player.getCurrentCityId() != status.cityId)
    {
        reason = "Il faut être dans la ville du QG pour récupérer la caisse de missions.";
        return false;
    }
    if (status.missionChestStoredCopper <= 0)
    {
        reason = "La caisse de missions est vide.";
        return false;
    }

    collectedCopper = status.missionChestStoredCopper;
    player.getInventory().earnCopper(collectedCopper);
    player.recordCanonicalEvent(
        "clan_hq_mission_chest_withdrawals",
        "funds",
        "Retrait manuel de la caisse de missions du clan",
        static_cast<int>(collectedCopper)
    );
    reason = "Tu récupères " + std::to_string(collectedCopper) + " PC de la caisse de missions.";
    return true;
}

bool ClanHeadquartersSystem::useCommonRoomBar(Player& player, int& healedHp, long long& paidCopper, std::string& reason)
{
    healedHp = 0;
    paidCopper = 0;
    const ClanHeadquartersStatus status = statusFor(player);
    if (!status.built || status.commonRoomBarLevel <= 0)
    {
        reason = "Aucun bar / salle commune n'est installé au QG.";
        return false;
    }
    if (player.getCurrentCityId() != status.cityId)
    {
        reason = "Il faut être dans la ville du QG pour profiter de la salle commune.";
        return false;
    }

    const std::string dayKey = "day_" + std::to_string(player.getWorldDaysElapsed());
    if (recordCount(player, "clan_hq_bar_visits", dayKey) > 0)
    {
        reason = "Tu as déjà profité du bar / de la salle commune aujourd'hui. Le QG n'est pas une fontaine de soins infinie.";
        return false;
    }
    if (player.getInventory().getTotalCopper() < CommonRoomBarVisitCostCopper)
    {
        reason = "Fonds insuffisants pour le repas / service du bar.";
        return false;
    }
    if (!player.getInventory().spendCopper(CommonRoomBarVisitCostCopper))
    {
        reason = "Le paiement du bar a échoué.";
        return false;
    }

    paidCopper = CommonRoomBarVisitCostCopper;
    const int missingHp = std::max(0, player.getMaxHp() - player.getHp());
    const int smallRecovery = status.commonRoomBarLevel >= 2
        ? std::max(8, player.getMaxHp() / 7)
        : (status.comfortDecorLevel > 0 ? std::max(5, player.getMaxHp() / 10) : std::max(4, player.getMaxHp() / 12));
    healedHp = std::min(missingHp, smallRecovery);
    if (healedHp > 0) player.heal(healedHp);

    const std::vector<std::string> residents = residentRecruitNames(player);
    std::string socialLabel = status.commonRoomBarLevel >= 2
        ? ("Moment de détente au Bar II (" + barThemeLabel(status.barTheme) + ")")
        : "Moment de détente dans la salle commune";
    if (!residents.empty())
    {
        const std::size_t index = stableHash(dayKey + ":bar_social") % residents.size();
        socialLabel += " avec " + residents[index];
    }
    player.recordCanonicalEvent("clan_hq_bar_visits", dayKey, socialLabel, 1);
    player.recordCanonicalEvent("clan_hq_social_moments", "bar", socialLabel, 1);

    if (healedHp > 0)
    {
        reason = "Un repas et un moment au calme rendent " + std::to_string(healedHp) + " PV. Le reste est surtout du confort et de la vie de clan.";
    }
    else
    {
        reason = "Tu étais déjà en pleine forme : aucun PV gagné, mais le passage compte comme moment social du clan.";
    }
    return true;
}

long long ClanHeadquartersSystem::celebrationCostCopper(const Player& player)
{
    const ClanHeadquartersStatus status = statusFor(player);
    long long discount = status.commonRoomBarLevel > 0 ? CelebrationBarDiscountCopper : 0;
    if (status.commonRoomBarLevel >= 2) discount += CelebrationBarLevel2ExtraDiscountCopper;
    long long cost = CelebrationBaseCostCopper - discount;
    if (status.clanSpecialization == ClanSpecialization::ExpeditionCompany) cost += 120;
    return std::max<long long>(200, cost);
}

bool ClanHeadquartersSystem::canOrganizeCelebration(const Player& player, std::string& reason)
{
    const ClanHeadquartersStatus status = statusFor(player);
    if (!status.built)
    {
        reason = "Le QG doit d'abord être construit.";
        return false;
    }
    if (player.getCurrentCityId() != status.cityId)
    {
        reason = "Il faut être dans la ville du QG pour organiser une fête de clan.";
        return false;
    }
    if (status.comfortDecorLevel <= 0)
    {
        reason = "Améliore d'abord le confort / la décoration du QG : il faut un espace réellement accueillant pour organiser une fête.";
        return false;
    }
    const std::vector<std::string> residents = residentRecruitNames(player);
    if (residents.size() < 2)
    {
        reason = "Il faut au moins deux membres résidents au QG pour organiser une vraie fête de clan.";
        return false;
    }
    const int effectiveCooldown = status.comfortDecorLevel >= 2 ? CelebrationLevel2CooldownDays : CelebrationCooldownDays;
    const PlayerJournalRecord* previous = findRecord(player, "clan_hq_festivals", "headquarters_party");
    if (previous != nullptr)
    {
        const int nextDay = previous->lastDay + effectiveCooldown;
        if (player.getWorldDaysElapsed() < nextDay)
        {
            reason = "Le clan vient déjà d'organiser une fête. Prochaine grande soirée possible vers le jour " + std::to_string(nextDay) + ".";
            return false;
        }
    }
    const long long cost = celebrationCostCopper(player);
    if (player.getInventory().getTotalCopper() < cost)
    {
        reason = "Fonds insuffisants pour nourriture, boissons, musique et organisation de la fête.";
        return false;
    }
    reason = "La fête peut être organisée.";
    return true;
}

bool ClanHeadquartersSystem::organizeCelebration(Player& player, ClanHeadquartersCelebrationReport& report, std::string& reason)
{
    report = ClanHeadquartersCelebrationReport{};
    if (!canOrganizeCelebration(player, reason)) return false;

    const long long cost = celebrationCostCopper(player);
    if (!player.getInventory().spendCopper(cost))
    {
        reason = "Le paiement de la fête a échoué.";
        return false;
    }

    report.paidCopper = cost;
    report.participantNames = residentRecruitNames(player);
    report.participantCount = static_cast<int>(report.participantNames.size());
    report.moraleChargesGranted = report.participantCount;
    report.clanReputationGranted = std::clamp(1 + report.participantCount / 3, 1, 3);

    std::ostringstream label;
    label << "Fête du QG organisée au jour " << player.getWorldDaysElapsed()
          << " | participants=" << report.participantCount
          << " | coût=" << cost;
    player.recordCanonicalEvent("clan_hq_festivals", "headquarters_party", label.str(), 1);
    player.recordCanonicalEvent("clan_hq_social_moments", "festival", "Grande soirée organisée au QG avec les membres résidents", 1);
    player.recordCanonicalEvent("reputation_clan", "fetes_qg", "Vie communautaire et cohésion du clan", report.clanReputationGranted);

    for (const std::string& name : report.participantNames)
    {
        player.recordCanonicalEvent("clan_hq_festival_participants", name, name + " participe à la fête du QG", 1);
        player.recordCanonicalEvent("clan_hq_festive_morale", name, "Motivation sociale pour la prochaine mission autonome", 1);
    }

    report.lines.push_back("La fête rassemble " + std::to_string(report.participantCount) + " membre(s) résident(s) du clan.");
    report.lines.push_back("Coût d'organisation : " + std::to_string(cost) + " PC. Aucun revenu ni buff de combat permanent n'est créé.");
    report.lines.push_back("Chaque participant gagne une petite motivation sociale consommée lors de sa prochaine mission autonome (+2 points de pourcentage d'XP, toujours plafonnés à 25%).");
    report.lines.push_back("Réputation de clan : +" + std::to_string(report.clanReputationGranted) + ". Prochaine grande fête possible dans environ " + std::to_string(CelebrationCooldownDays) + " jours.");
    if (statusFor(player).commonRoomBarLevel > 0)
        report.lines.push_back("Le bar déjà installé réduit légèrement le coût logistique de la soirée.");

    reason = "La fête du QG s'est bien déroulée.";
    return true;
}

ClanHeadquartersPassiveReport ClanHeadquartersSystem::processPassiveActivity(Player& player)
{
    ClanHeadquartersPassiveReport report;
    if (!statusFor(player).built)
    {
        report.lines.push_back("Aucun QG terminé : aucune activité de clan autonome à traiter.");
        return report;
    }

    const PlayerJournalRecord* clock = findRecord(player, "clan_hq_passive_clock", "last_check");
    if (clock == nullptr)
    {
        player.recordCanonicalEvent("clan_hq_passive_clock", "last_check", "Horloge d'activité du QG initialisée", 1);
        report.lines.push_back("Horloge du QG initialisée. Les prochaines activités seront calculées avec le temps du monde.");
        return report;
    }

    const int currentDay = player.getWorldDaysElapsed();
    report.elapsedDays = std::max(0, currentDay - clock->lastDay);
    report.missionCycles = std::min(6, report.elapsedDays / 3);
    if (report.missionCycles <= 0)
    {
        report.lines.push_back("Pas assez de temps écoulé pour une nouvelle mission autonome du clan (environ une fenêtre tous les 3 jours). ");
        return report;
    }

    const ClanHeadquartersStatus status = statusFor(player);
    const int boardMaxRankIndex = status.questBoardLevel >= 4 ? 4
        : (status.questBoardLevel == 3 ? 3 : (status.questBoardLevel >= 2 ? 2 : 1)); // lv1: F/E, lv2: D, lv3: C, lv4: B.
    std::vector<std::string> availableResidents;
    for (const std::string& name : residentRecruitNames(player))
    {
        if (!recruitEquipped(player, name) && !recruitUnavailable(player, name)) availableResidents.push_back(name);
    }
    const bool grouped = availableResidents.size() >= 2;
    int groupMaximumRankIndex = -1;
    if (grouped)
    {
        std::vector<int> availableRanks;
        availableRanks.reserve(availableResidents.size());
        for (const std::string& name : availableResidents) availableRanks.push_back(missionProfileFor(player, name).rankIndex);
        std::vector<int> allyRanks(availableRanks.begin() + 1, availableRanks.end());
        groupMaximumRankIndex = GuildQuestAccessPolicy::groupMaximumQuestRankIndex(availableRanks.front(), allyRanks);
    }

    for (const std::string& name : residentRecruitNames(player))
    {
        if (recruitEquipped(player, name) || recruitUnavailable(player, name))
        {
            report.lines.push_back("- " + name + " n'est pas envoyé en mission autonome : actuellement avec le joueur ou indisponible.");
            continue;
        }

        const RecruitMissionProfile profile = missionProfileFor(player, name);
        const int maxAllowedByRecruit = grouped ? groupMaximumRankIndex : profile.rankIndex;
        const int missionRankIndex = std::min(boardMaxRankIndex, maxAllowedByRecruit);
        const std::string missionRank = recruitRankName(missionRankIndex);
        int totalXp = 0;
        long long recruitGeneratedCopper = 0;
        int minPercent = 100;
        int maxPercent = 0;

        const int festiveGranted = recordCount(player, "clan_hq_festive_morale", name);
        const int festiveConsumed = recordCount(player, "clan_hq_festive_morale_consumed", name);
        bool festiveChargeAvailable = festiveGranted > festiveConsumed;
        bool festiveChargeUsed = false;
        for (int cycle = 0; cycle < report.missionCycles; ++cycle)
        {
            int percent = passiveExperiencePercent(name, currentDay, cycle);
            if (festiveChargeAvailable && !festiveChargeUsed)
            {
                percent = std::min(25, percent + 2);
                festiveChargeUsed = true;
            }
            if (status.clanSpecialization == ClanSpecialization::ExpeditionCompany)
            {
                percent = std::min(25, percent + 2);
            }
            minPercent = std::min(minPercent, percent);
            maxPercent = std::max(maxPercent, percent);
            const int normalXp = typicalActiveQuestExperience(missionRankIndex, profile.estimatedLevel);
            totalXp += std::max(1, normalXp * percent / 100);
            long long cycleCopper = passiveMissionCopper(missionRankIndex, profile.estimatedLevel);
            if (status.logisticsDepotLevel > 0) cycleCopper = cycleCopper * 115 / 100;
            if (status.clanSpecialization == ClanSpecialization::MerchantGuild) cycleCopper = cycleCopper * 115 / 100;
            else if (status.clanSpecialization == ClanSpecialization::ArtisanCircle) cycleCopper = std::max<long long>(3, cycleCopper * 90 / 100);
            recruitGeneratedCopper += cycleCopper;
        }
        if (festiveChargeUsed)
        {
            player.recordCanonicalEvent("clan_hq_festive_morale_consumed", name, "Motivation de fête consommée sur une mission autonome", 1);
        }

        player.recordCanonicalEvent("clan_hq_missions_completed", name, name + " accomplit des missions du tableau du clan", report.missionCycles);
        player.recordCanonicalEvent("xp_recrues", name, name + " gagne 15-25% de l'XP normale via les missions autonomes du QG", totalXp);
        report.missionsCompleted += report.missionCycles;
        report.totalRecruitXp += totalXp;
        report.generatedMissionCopper += recruitGeneratedCopper;
        report.lines.push_back(
            "- " + name + " : " + std::to_string(report.missionCycles) + " contrat(s) rang " + missionRank
            + (availableResidents.size() >= 5 ? " (plafond calculé sur la moyenne du groupe)"
                : (grouped && missionRankIndex > profile.rankIndex ? " (un rang au-dessus grâce au groupe)" : ""))
            + ", +" + std::to_string(totalXp) + " XP (" + std::to_string(minPercent) + "-" + std::to_string(maxPercent)
            + "% d'une quête active équivalente)."
        );
    }

    if (report.missionsCompleted > 0)
    {
        const int divisor = status.questBoardLevel >= 2 ? 2 : 3;
        const int clanReputation = std::max(1, report.missionsCompleted / divisor);
        player.recordCanonicalEvent("reputation_clan", "missions_qg", "Missions autonomes correctement terminées par le QG", clanReputation);

        if (status.missionChestLevel > 0 && report.generatedMissionCopper > 0)
        {
            const long long freeCapacity = std::max<long long>(0, status.missionChestCapacityCopper - status.missionChestStoredCopper);
            report.storedMissionCopper = std::min(freeCapacity, report.generatedMissionCopper);
            report.discardedMissionCopper = std::max<long long>(0, report.generatedMissionCopper - report.storedMissionCopper);
            if (report.storedMissionCopper > 0)
            {
                player.recordCanonicalEvent(
                    "clan_hq_mission_chest_deposits",
                    "funds",
                    "Petite part des contrats autonomes versée à la caisse du clan",
                    static_cast<int>(report.storedMissionCopper)
                );
            }
            report.lines.push_back(
                "Caisse de missions : +" + std::to_string(report.storedMissionCopper) + " PC stockés sur "
                + std::to_string(report.generatedMissionCopper) + " PC générés pour le clan."
            );
            if (report.discardedMissionCopper > 0)
            {
                report.lines.push_back(
                    "La caisse est pleine : " + std::to_string(report.discardedMissionCopper)
                    + " PC ne sont pas stockés. Les aventuriers restent libres de privilégier des contrats de guilde plutôt que de travailler gratuitement pour le clan."
                );
            }
        }
        else if (status.missionChestLevel <= 0)
        {
            report.lines.push_back("Sans caisse de missions, les recrues couvrent leurs propres frais : aucun argent autonome n'arrive directement dans la poche du joueur.");
        }
    }
    else
    {
        report.lines.push_back("Aucun membre disponible n'a effectué de mission autonome pendant cette période.");
    }

    player.recordCanonicalEvent("clan_hq_passive_clock", "last_check", "Activité autonome du QG traitée", 1);
    return report;
}

std::string ClanHeadquartersSystem::barThemeLabel(ClanBarTheme theme)
{
    switch (theme)
    {
        case ClanBarTheme::WarmTavern: return "Taverne chaleureuse";
        case ClanBarTheme::TacticalCounter: return "Comptoir tactique";
        case ClanBarTheme::ArtisanLounge: return "Cercle d'artisans";
        case ClanBarTheme::QuietRefuge: return "Refuge discret";
        case ClanBarTheme::Default: break;
    }
    return "Salle commune classique";
}

bool ClanHeadquartersSystem::setBarTheme(Player& player, ClanBarTheme theme, std::string& reason)
{
    const ClanHeadquartersStatus status = statusFor(player);
    if (!status.built || status.commonRoomBarLevel < 2)
    {
        reason = "La personnalisation du thème demande le Bar / salle commune niveau 2.";
        return false;
    }
    if (player.getCurrentCityId() != status.cityId)
    {
        reason = "L'aménagement du bar se fait depuis la ville du QG.";
        return false;
    }
    player.recordCanonicalEvent("clan_hq_bar_theme", "active", "theme=" + barThemeId(theme), 1);
    reason = "Ambiance du Bar II mise à jour : " + barThemeLabel(theme) + ".";
    return true;
}

std::string ClanHeadquartersSystem::clanSpecializationLabel(ClanSpecialization spec)
{
    switch (spec)
    {
        case ClanSpecialization::ExpeditionCompany: return "Compagnie d'Expédition";
        case ClanSpecialization::MerchantGuild: return "Guilde Marchande";
        case ClanSpecialization::ArtisanCircle: return "Cercle d'Artisans";
        case ClanSpecialization::WatchOrder: return "Ordre de Veille";
        case ClanSpecialization::None: break;
    }
    return "Aucune spécialisation";
}

std::string ClanHeadquartersSystem::clanSpecializationSummary(ClanSpecialization spec)
{
    switch (spec)
    {
        case ClanSpecialization::ExpeditionCompany:
            return "+2 pts d'XP sur missions autonomes (plafond 25%) et rations logistiques moins chères ; fêtes +120 PC.";
        case ClanSpecialization::MerchantGuild:
            return "+20% capacité de caisse et +15% part de cuivre des missions ; exigence accrue sur la réputation du clan.";
        case ClanSpecialization::ArtisanCircle:
            return "+20% XP Forgeron/Alchimiste et remises d'ateliers renforcées ; -10% cuivre sur missions autonomes.";
        case ClanSpecialization::WatchOrder:
            return "Infirmerie/Entraînement renforcés et +3 défense face aux rivalités de clans ; discipline plus stricte.";
        case ClanSpecialization::None: break;
    }
    return "Choisissable dès le QG niveau 3.";
}

bool ClanHeadquartersSystem::canChooseClanSpecialization(const Player& player, std::string& reason)
{
    const ClanHeadquartersStatus status = statusFor(player);
    if (!status.built || status.buildingLevel < 3)
    {
        reason = "La spécialisation globale du clan se choisit à partir du QG niveau 3.";
        return false;
    }
    if (status.clanSpecialization != ClanSpecialization::None)
    {
        reason = "Spécialisation déjà engagée : " + clanSpecializationLabel(status.clanSpecialization) + ".";
        return false;
    }
    reason = "Le clan peut désormais définir sa spécialisation globale.";
    return true;
}

bool ClanHeadquartersSystem::chooseClanSpecialization(Player& player, ClanSpecialization spec, std::string& reason)
{
    if (spec == ClanSpecialization::None)
    {
        reason = "Spécialisation invalide.";
        return false;
    }
    if (!canChooseClanSpecialization(player, reason)) return false;
    player.recordCanonicalEvent(
        "clan_hq_specialization",
        "chosen",
        "spec=" + clanSpecializationId(spec) + " | day=" + std::to_string(player.getWorldDaysElapsed()),
        1
    );
    reason = "Le clan adopte officiellement l'identité : " + clanSpecializationLabel(spec) + " (" + clanSpecializationSummary(spec) + ")";
    return true;
}

bool ClanHeadquartersSystem::useInfirmaryCare(Player& player, int& healedHp, long long& paidCopper, std::string& reason)
{
    healedHp = 0;
    paidCopper = 0;
    const ClanHeadquartersStatus status = statusFor(player);
    if (!status.built || status.infirmaryLevel <= 0)
    {
        reason = "L'infirmerie du clan n'est pas encore construite.";
        return false;
    }
    if (player.getCurrentCityId() != status.cityId)
    {
        reason = "Les soins d'infirmerie se font au QG.";
        return false;
    }
    const std::string dayKey = "day_" + std::to_string(player.getWorldDaysElapsed());
    if (recordCount(player, "clan_hq_infirmary_visits", dayKey) > 0)
    {
        reason = "Tu es déjà passé à l'infirmerie du clan aujourd'hui.";
        return false;
    }
    const long long cost = status.clanSpecialization == ClanSpecialization::WatchOrder
        ? InfirmaryCareCostCopper * 80 / 100
        : InfirmaryCareCostCopper;
    if (player.getInventory().getTotalCopper() < cost || !player.getInventory().spendCopper(cost))
    {
        reason = "Fonds insuffisants pour les fournitures médicales (" + std::to_string(cost) + " PC).";
        return false;
    }
    paidCopper = cost;
    const int missing = std::max(0, player.getMaxHp() - player.getHp());
    const int pct = status.clanSpecialization == ClanSpecialization::WatchOrder ? 45 : 35;
    healedHp = std::min(missing, std::max(8, player.getMaxHp() * pct / 100));
    if (healedHp > 0) player.heal(healedHp);
    player.recordCanonicalEvent("clan_hq_infirmary_visits", dayKey, "Soins à l'infirmerie du clan", 1);
    reason = healedHp > 0
        ? ("L'infirmerie du clan te remet sur pied (+" + std::to_string(healedHp) + " PV pour " + std::to_string(cost) + " PC). Les cicatrices profondes restent permanentes.")
        : ("Bilan médical rassurant à l'infirmerie du clan (" + std::to_string(cost) + " PC).");
    return true;
}

bool ClanHeadquartersSystem::useArcaneLibraryStudy(Player& player, std::vector<std::string>& outLines, std::string& reason)
{
    const ClanHeadquartersStatus status = statusFor(player);
    if (!status.built || status.arcaneLibraryLevel <= 0)
    {
        reason = "La bibliothèque arcanique du clan n'est pas encore construite.";
        return false;
    }
    if (player.getCurrentCityId() != status.cityId)
    {
        reason = "La bibliothèque du clan se consulte au QG.";
        return false;
    }
    const std::string dayKey = "day_" + std::to_string(player.getWorldDaysElapsed());
    if (recordCount(player, "clan_hq_library_study", dayKey) > 0)
    {
        reason = "Tu as déjà fait ta séance d'étude à la bibliothèque du clan aujourd'hui.";
        return false;
    }
    player.recordCanonicalEvent("clan_hq_library_study", dayKey, "Étude calme à la bibliothèque du clan", 1);
    const std::string detailNote = ActionMasterySystem::recordPractice(player, ActionMasteryKind::DetailObservation, 1);
    const std::string arcaneNote = ActionMasterySystem::recordPractice(player, ActionMasteryKind::ArcaneFocus, 1);
    outLines.push_back("Séance d'étude au calme dans la bibliothèque du clan : prise d'information et lecture arcanique affinées.");
    if (!detailNote.empty()) outLines.push_back(detailNote);
    if (!arcaneNote.empty()) outLines.push_back(arcaneNote);
    reason = "Séance d'étude terminée.";
    return true;
}

bool ClanHeadquartersSystem::useTrainingHallSession(Player& player, ActionMasteryKind focus, std::vector<std::string>& outLines, std::string& reason)
{
    const ClanHeadquartersStatus status = statusFor(player);
    if (!status.built || status.trainingHallLevel <= 0)
    {
        reason = "La salle d'entraînement du clan n'est pas encore construite.";
        return false;
    }
    if (player.getCurrentCityId() != status.cityId)
    {
        reason = "La salle d'entraînement s'utilise au QG.";
        return false;
    }
    const std::string dayKey = "day_" + std::to_string(player.getWorldDaysElapsed());
    if (recordCount(player, "clan_hq_training_sessions", dayKey) > 0)
    {
        reason = "Tu as déjà effectué ta séance d'entraînement de clan aujourd'hui.";
        return false;
    }
    const long long cost = status.clanSpecialization == ClanSpecialization::WatchOrder
        ? TrainingHallDrillCostCopper * 80 / 100
        : TrainingHallDrillCostCopper;
    if (player.getInventory().getTotalCopper() < cost || !player.getInventory().spendCopper(cost))
    {
        reason = "Fonds insuffisants pour l'entretien de la séance (" + std::to_string(cost) + " PC).";
        return false;
    }
    player.recordCanonicalEvent("clan_hq_training_sessions", dayKey, "Entraînement en salle de clan", 1);
    const int practiceGain = status.clanSpecialization == ClanSpecialization::WatchOrder ? 3 : 2;
    const std::string masteryNote = ActionMasterySystem::recordPractice(player, focus, practiceGain);
    outLines.push_back("Séance en salle d'entraînement terminée (" + std::to_string(cost) + " PC) : +" + std::to_string(practiceGain) + " pratique sur " + ActionMasterySystem::displayNameFor(focus) + ".");
    if (!masteryNote.empty()) outLines.push_back(masteryNote);

    if (CrossTrainingSystem::isPureMageClass(player) && !CrossTrainingSystem::hasCompletedMeleeCrossTraining(player))
    {
        player.recordCanonicalEvent("entrainement_croise", "melee_mage", "Séance martiale au QG de clan", 1);
        const int after = CrossTrainingSystem::meleeCrossTrainingSessions(player);
        outLines.push_back("La salle du clan fait aussi progresser ton entraînement corps-à-corps de mage (" + std::to_string(after) + "/" + std::to_string(CrossTrainingSystem::MELEE_TRAINING_SESSIONS_REQUIRED) + ").");
    }
    reason = "Séance d'entraînement validée.";
    return true;
}

bool ClanHeadquartersSystem::buyLogisticsRations(Player& player, int quantity, long long& paidCopper, std::string& reason)
{
    paidCopper = 0;
    if (quantity <= 0)
    {
        reason = "Quantité invalide.";
        return false;
    }
    const ClanHeadquartersStatus status = statusFor(player);
    if (!status.built || status.logisticsDepotLevel <= 0)
    {
        reason = "Le module Logistique & entrepôt n'est pas encore installé.";
        return false;
    }
    if (player.getCurrentCityId() != status.cityId)
    {
        reason = "L'approvisionnement logistique se fait dans la ville du QG.";
        return false;
    }
    long long unitCost = LogisticsRationCostCopper;
    if (status.clanSpecialization == ClanSpecialization::ExpeditionCompany) unitCost = std::max<long long>(15, unitCost - 6);
    const long long totalCost = unitCost * quantity;
    if (player.getInventory().getTotalCopper() < totalCost || !player.getInventory().spendCopper(totalCost))
    {
        reason = "Fonds insuffisants (" + std::to_string(totalCost) + " PC requis).";
        return false;
    }
    paidCopper = totalCost;
    player.getInventory().addMaterial(MaterialCatalog::createSurvivalRation(quantity));
    reason = "Logistique du clan : " + std::to_string(quantity) + " ration(s) de survie récupérée(s) pour " + std::to_string(totalCost) + " PC.";
    return true;
}

ClanRivalryStatus ClanHeadquartersSystem::rivalryStatusFor(const Player& player)
{
    ClanRivalryStatus r;
    const PlayerJournalRecord* active = findRecord(player, "clan_hq_rivalry", "active");
    const int resolved = recordCount(player, "clan_hq_rivalry", "resolved");
    if (active == nullptr || active->count <= resolved) return r;

    r.rivalClanName = stringField(active->label, "rival", "Compagnie du Fer Froid");
    r.causeSummary = stringField(active->label, "cause", "Jalousie sur les contrats locaux");
    r.startedDay = intField(active->label, "started_day", active->lastDay);
    r.escalationDay = intField(active->label, "escalation_day", r.startedDay + 5);
    r.stage = player.getWorldDaysElapsed() >= r.escalationDay
        ? ClanRivalryStage::OpenTension
        : ClanRivalryStage::TelegraphedWarning;
    return r;
}

bool ClanHeadquartersSystem::maybeTelegraphRivalry(Player& player, std::string& noticeOut)
{
    const ClanHeadquartersStatus status = statusFor(player);
    if (!status.built || status.buildingLevel < 3) return false;
    if (rivalryStatusFor(player).stage != ClanRivalryStage::None) return false;

    const PlayerJournalRecord* lastResolved = findRecord(player, "clan_hq_rivalry", "resolved");
    if (lastResolved != nullptr && player.getWorldDaysElapsed() < lastResolved->lastDay + RivalryCooldownDays)
    {
        return false;
    }

    const int clanRep = player.getCanonicalJournalCategoryTotal("reputation_clan");
    const int residents = static_cast<int>(residentRecruitNames(player).size());
    if (clanRep < 3 && residents < 2 && status.missionChestStoredCopper < 800)
    {
        return false;
    }

    static const std::vector<std::string> rivals = {
        "Compagnie du Fer Froid", "Ligue de l'Écu d'Ocre", "Fraternité des Sabres Gris"
    };
    const std::string rivalName = rivals[stableHash(player.getName() + ":" + std::to_string(player.getWorldDaysElapsed())) % rivals.size()];
    const std::string cause = status.clanSpecialization == ClanSpecialization::MerchantGuild
        ? "Concurrence vive sur les contrats marchands locaux"
        : "Jalousie face à la montée en puissance de ton QG";
    const int today = player.getWorldDaysElapsed();
    const int escalation = today + 5;

    std::ostringstream lbl;
    lbl << "rival=" << rivalName << " | cause=" << cause << " | started_day=" << today << " | escalation_day=" << escalation;
    player.recordCanonicalEvent("clan_hq_rivalry", "active", lbl.str(), 1);
    noticeOut = "Rumeur télégraphiée : " + rivalName + " observe ton clan (" + cause
        + "). Tu disposes de 5 jours avant escalade ouverte pour négocier, relever un défi de contrats ou préparer la défense.";
    return true;
}

bool ClanHeadquartersSystem::resolveRivalry(
    Player& player,
    ClanRivalryResolutionKind resolution,
    std::vector<std::string>& outLines,
    std::string& reason
)
{
    const ClanRivalryStatus r = rivalryStatusFor(player);
    if (r.stage == ClanRivalryStage::None)
    {
        reason = "Aucune rivalité de clan active à régler.";
        return false;
    }

    const ClanHeadquartersStatus status = statusFor(player);
    const int residents = static_cast<int>(residentRecruitNames(player).size());
    const int clanRep = player.getCanonicalJournalCategoryTotal("reputation_clan");
    bool success = false;

    if (resolution == ClanRivalryResolutionKind::Negotiate)
    {
        const int score = DndSystem::attributeModifier(player.getAttributes().getCharisma())
            + clanRep + (status.commonRoomBarLevel >= 2 ? 2 : 0);
        success = score >= 4;
        outLines.push_back(success
            ? ("Négociation réussie avec " + r.rivalClanName + " : accord de partage des zones sans perte inutile.")
            : ("Les pourparlers avec " + r.rivalClanName + " restent tendus : ton clan cède un peu d'influence locale."));
    }
    else if (resolution == ClanRivalryResolutionKind::ContractContest)
    {
        const int score = status.questBoardLevel * 2 + residents + (status.clanSpecialization == ClanSpecialization::ExpeditionCompany ? 2 : 0);
        success = score >= 7;
        outLines.push_back(success
            ? ("Défi de contrats remporté devant la guilde : " + r.rivalClanName + " reconnaît la valeur de ton clan.")
            : (r.rivalClanName + " devance temporairement ton tableau de contrats cette saison."));
    }
    else
    {
        const int score = status.buildingLevel * 2 + residents + (player.getLevel() / 10)
            + (status.clanSpecialization == ClanSpecialization::WatchOrder ? 3 : 0);
        success = score >= 9;
        outLines.push_back(success
            ? ("Défense préparée tenue : " + r.rivalClanName + " recule sans endommager le QG.")
            : ("L'accrochage avec " + r.rivalClanName + " coûte en réputation et en frais de remise en ordre, mais le QG reste debout."));
    }

    player.recordCanonicalEvent("clan_hq_rivalry", "resolved", "Rivalité réglée avec " + r.rivalClanName, 1);
    if (success)
    {
        player.recordCanonicalEvent("reputation_clan", "rivalite_gagnee", "Prestige gagné contre " + r.rivalClanName, 3);
        outLines.push_back("Prestige de clan : +3 réputation. Aucune nouvelle rivalité avant au moins " + std::to_string(RivalryCooldownDays) + " jours.");
    }
    else
    {
        outLines.push_back("Le QG n'est jamais détruit, mais le clan devra regagner du terrain. Accalmie garantie pour au moins " + std::to_string(RivalryCooldownDays) + " jours.");
    }
    reason = success ? "Rivalité résolue à l'avantage de ton clan." : "Rivalité close sur un revers mesuré.";
    return true;
}

std::string ClanHeadquartersSystem::recruitSpecialtyLabel(ClanRecruitFieldSpecialty spec)
{
    switch (spec)
    {
        case ClanRecruitFieldSpecialty::Scout: return "Éclaireur (sécurise convois et pistes)";
        case ClanRecruitFieldSpecialty::Porter: return "Porteur logistique (+rendement cargaison et fournitures)";
        case ClanRecruitFieldSpecialty::GuardBreaker: return "Brise-garde (appui tactique contre cibles lourdes)";
        case ClanRecruitFieldSpecialty::None: break;
    }
    return "Aucune spécialité";
}

ClanRecruitFieldSpecialty ClanHeadquartersSystem::residentSpecialtyFor(const Player& player, const std::string& recruitName)
{
    const PlayerJournalRecord* rec = findRecord(player, "clan_hq_recruit_specialty", recruitName);
    if (rec == nullptr || rec->count <= 0) return ClanRecruitFieldSpecialty::None;
    const std::string id = stringField(rec->label, "spec", "none");
    if (id == "scout") return ClanRecruitFieldSpecialty::Scout;
    if (id == "porter") return ClanRecruitFieldSpecialty::Porter;
    if (id == "guard_breaker") return ClanRecruitFieldSpecialty::GuardBreaker;
    return ClanRecruitFieldSpecialty::None;
}

bool ClanHeadquartersSystem::trainResidentSpecialty(
    Player& player,
    const std::string& recruitName,
    ClanRecruitFieldSpecialty spec,
    std::string& reason
)
{
    if (spec == ClanRecruitFieldSpecialty::None)
    {
        reason = "Spécialité invalide.";
        return false;
    }
    const ClanHeadquartersStatus status = statusFor(player);
    if (!status.built || (status.trainingHallLevel <= 0 && status.arcaneLibraryLevel <= 0))
    {
        reason = "Former une spécialité de recrue demande la Salle d'entraînement ou la Bibliothèque du QG.";
        return false;
    }
    if (!isResidentRecruit(player, recruitName))
    {
        reason = recruitName + " doit être rattaché au QG pour suivre cette formation.";
        return false;
    }
    if (player.getCurrentCityId() != status.cityId)
    {
        reason = "La formation de recrue se lance depuis la ville du QG.";
        return false;
    }
    if (player.getInventory().getTotalCopper() < RecruitSpecialtyTrainingCostCopper
        || !player.getInventory().spendCopper(RecruitSpecialtyTrainingCostCopper))
    {
        reason = "Fonds insuffisants (" + std::to_string(RecruitSpecialtyTrainingCostCopper) + " PC requis).";
        return false;
    }
    const std::string specId = spec == ClanRecruitFieldSpecialty::Scout ? "scout"
        : (spec == ClanRecruitFieldSpecialty::Porter ? "porter" : "guard_breaker");
    player.recordCanonicalEvent(
        "clan_hq_recruit_specialty",
        recruitName,
        "spec=" + specId + " | day=" + std::to_string(player.getWorldDaysElapsed()),
        1
    );
    reason = recruitName + " maîtrise désormais la spécialité d'équipe : " + recruitSpecialtyLabel(spec) + ".";
    return true;
}

bool ClanHeadquartersSystem::canDispatchIntercityConvoy(
    const Player& player,
    const std::string& destinationCityId,
    std::string& reason
)
{
    const ClanHeadquartersStatus status = statusFor(player);
    if (!status.built || status.logisticsDepotLevel <= 0)
    {
        reason = "Les convois inter-villes demandent le module Logistique & entrepôt du QG.";
        return false;
    }
    if (player.getCurrentCityId() != status.cityId)
    {
        reason = "Le départ d'un convoi se prépare dans la ville du QG.";
        return false;
    }
    if (destinationCityId.empty() || destinationCityId == status.cityId)
    {
        reason = "Choisis une autre ville de destination que celle du QG.";
        return false;
    }
    if (residentRecruitNames(player).empty())
    {
        reason = "Il faut au moins une recrue résidente au QG pour escorter un convoi inter-villes.";
        return false;
    }
    const PlayerJournalRecord* last = findRecord(player, "clan_hq_convoys", "dispatched");
    if (last != nullptr && player.getWorldDaysElapsed() < last->lastDay + IntercityConvoyCooldownDays)
    {
        reason = "Un convoi vient de partir. Prochain départ possible vers le jour " + std::to_string(last->lastDay + IntercityConvoyCooldownDays) + ".";
        return false;
    }
    if (player.getInventory().getTotalCopper() < IntercityConvoyCargoCostCopper)
    {
        reason = "Fonds insuffisants pour financer la cargaison (" + std::to_string(IntercityConvoyCargoCostCopper) + " PC).";
        return false;
    }
    reason = "Le convoi peut partir vers " + destinationCityId + ".";
    return true;
}

bool ClanHeadquartersSystem::dispatchIntercityConvoy(
    Player& player,
    const std::string& destinationCityId,
    ClanConvoyReport& report,
    std::string& reason
)
{
    report = ClanConvoyReport{};
    if (!canDispatchIntercityConvoy(player, destinationCityId, reason)) return false;
    if (!player.getInventory().spendCopper(IntercityConvoyCargoCostCopper))
    {
        reason = "Financement de la cargaison refusé.";
        return false;
    }

    report.dispatched = true;
    report.destinationCityId = destinationCityId;
    report.investedCopper = IntercityConvoyCargoCostCopper;

    const ClanHeadquartersStatus status = statusFor(player);
    const std::vector<std::string> residents = residentRecruitNames(player);
    bool hasScout = false;
    bool hasPorter = false;
    for (const std::string& name : residents)
    {
        const ClanRecruitFieldSpecialty sp = residentSpecialtyFor(player, name);
        if (sp == ClanRecruitFieldSpecialty::Scout) hasScout = true;
        if (sp == ClanRecruitFieldSpecialty::Porter) hasPorter = true;
    }

    int incidentRiskPercent = 30;
    if (hasScout) incidentRiskPercent -= 12;
    if (status.clanSpecialization == ClanSpecialization::ExpeditionCompany) incidentRiskPercent -= 8;
    if (status.clanSpecialization == ClanSpecialization::WatchOrder) incidentRiskPercent -= 8;
    incidentRiskPercent = std::clamp(incidentRiskPercent, 6, 40);

    const int roll = static_cast<int>(stableHash(player.getName() + ":" + destinationCityId + ":" + std::to_string(player.getWorldDaysElapsed())) % 100u) + 1;
    report.incidentOccurred = (roll <= incidentRiskPercent);

    if (report.incidentOccurred)
    {
        // Partial recovery on road incident (real risk, never free infinite gold).
        report.returnedCopper = IntercityConvoyCargoCostCopper * 65 / 100;
        report.lines.push_back("Incident de route vers " + destinationCityId + " : embuscade ou avarie de chariot.");
        report.lines.push_back("L'escorte sauve une partie de la cargaison : " + std::to_string(report.returnedCopper) + " PC récupérés sur " + std::to_string(IntercityConvoyCargoCostCopper) + " PC engagés.");
    }
    else
    {
        long long payout = IntercityConvoyCargoCostCopper * 135 / 100;
        if (hasPorter) payout += 90;
        if (status.clanSpecialization == ClanSpecialization::MerchantGuild) payout += 80;
        report.returnedCopper = payout;
        report.lines.push_back("Convoi arrivé sans encombre à " + destinationCityId + " !");
        report.lines.push_back("Recette nette ramenée : " + std::to_string(report.returnedCopper) + " PC (pour " + std::to_string(IntercityConvoyCargoCostCopper) + " PC engagés).");
        player.recordCanonicalEvent("reputation_clan", "convois_inter_villes", "Convoi de clan réussi", 1);
    }

    player.getInventory().earnCopper(report.returnedCopper);
    player.recordCanonicalEvent("clan_hq_convoys", "dispatched", "dest=" + destinationCityId, 1);
    reason = report.incidentOccurred ? "Convoi revenu avec incident de route." : "Convoi inter-villes réussi.";
    return true;
}

bool ClanHeadquartersSystem::shareHqDailyLife(
    Player& player,
    ClanHqLifeActivity activity,
    std::vector<std::string>& outLines,
    std::string& reason
)
{
    const ClanHeadquartersStatus st = statusFor(player);
    if (!st.built)
    {
        reason = "Le QG de clan doit d'abord être construit.";
        return false;
    }

    const std::vector<std::string> residents = residentRecruitNames(player);
    const int roll = static_cast<int>(stableHash(
        player.getName() + ":hq_life:" + std::to_string(player.getWorldDaysElapsed())
        + ":" + std::to_string(recordCount(player, "clan_hq_daily_moments", "total"))
        + ":" + std::to_string(static_cast<int>(activity))
    ) % 5u);
    player.recordCanonicalEvent("clan_hq_daily_moments", "total", "Moment de vie quotidienne au QG", 1);

    if (activity == ClanHqLifeActivity::ChatWithResidents)
    {
        if (residents.empty())
        {
            outLines.push_back("Le QG est calme aujourd'hui : aucune recrue n'y réside encore, mais les bancs et le tableau n'attendent que tes premiers compagnons.");
        }
        else
        {
            const std::string& speaker = residents[static_cast<std::size_t>(roll) % residents.size()];
            static const std::array<const char*, 5> lines = {
                " nettoie son équipement près du tableau de quêtes et te raconte le dernier contrat du quartier avec entrain.",
                " t'offre un café brûlant : \"Depuis qu'on a ce QG, même la pluie dehors a l'air moins pénible.\"",
                " compare les itinéraires sur la carte commune et demande quelle sera votre prochaine grande expédition.",
                " plaisante sur la dernière mission autonome : \"On a failli ramener un slime comme mascotte, puis on s'est ravisé.\"",
                " vérifie les provisions du garde-manger et te salue avec une vraie fierté d'appartenir au clan."
            };
            outLines.push_back("Discussion au QG avec " + speaker + " :");
            outLines.push_back(speaker + lines[static_cast<std::size_t>(roll)]);
            if (residents.size() >= 2)
            {
                const std::string& other = residents[(static_cast<std::size_t>(roll) + 1u) % residents.size()];
                outLines.push_back(other + " approuve depuis l'autre bout de la salle commune en levant sa chope.");
            }
        }
    }
    else if (activity == ClanHqLifeActivity::TourWorkshops)
    {
        outLines.push_back("Tu fais le tour complet des pièces et ateliers du bastion (QG niveau " + std::to_string(st.buildingLevel) + ") :");
        if (st.forgeWorkshopLevel > 0)
        {
            outLines.push_back("- Atelier de forge : les braises ronflent régulièrement ; ça sent le métal chaud et le travail bien fait.");
        }
        if (st.alchemyWorkshopLevel > 0)
        {
            outLines.push_back("- Atelier d'alchimie : deux alambics glougloutent doucement dans une odeur d'herbes médicinales et de menthe.");
        }
        if (st.infirmaryLevel > 0)
        {
            outLines.push_back("- Infirmerie : bandages roulés au cordeau et armoire à baumes impeccablement rangée.");
        }
        if (st.arcaneLibraryLevel > 0)
        {
            outLines.push_back("- Bibliothèque arcanique : grimoires annotés, cartes annotées et calme studieux.");
        }
        if (st.trainingHallLevel > 0)
        {
            outLines.push_back("- Salle d'entraînement : deux mannequins en paille portent déjà les traces des derniers exercices.");
        }
        if (st.logisticsDepotLevel > 0)
        {
            outLines.push_back("- Dépôt logistique : caisses numérotées, sangles de convoi et rations prêtes pour la route.");
        }
        if (st.forgeWorkshopLevel == 0 && st.alchemyWorkshopLevel == 0 && st.infirmaryLevel == 0
            && st.arcaneLibraryLevel == 0 && st.trainingHallLevel == 0 && st.logisticsDepotLevel == 0)
        {
            outLines.push_back("- Le bâtiment principal est propre et accueillant ; dès que tu construiras tes premiers ateliers, le QG s'animera encore davantage !");
        }
    }
    else if (activity == ClanHqLifeActivity::CheckNoticeBoardAnecdotes)
    {
        static const std::array<const char*, 5> notes = {
            "Note épinglée au tableau : « Celui qui a emprunté la grande chope gravée est prié de la rendre avant la prochaine tournée. »",
            "Petit mot à la craie : « NE PAS boire la fiole vert fluo sur l'étagère du bas. Ce n'est PAS du sirop de menthe. »",
            "Tableau des paris amicaux : trois recrues parient sur le nombre de tours qu'il te faudra pour tomber ton prochain boss.",
            "Liste de courses du clan : « Du pain, des chandelles, deux pierres à aiguiser, et quelqu'un pour graisser la porte qui grince. »",
            "Gribouillage en marge du registre : « Meilleur QG de la région — signé : quelqu'un qui veut garder sa chambre. »"
        };
        outLines.push_back("Petits mots et anecdotes du tableau du QG :");
        outLines.push_back(notes[static_cast<std::size_t>(roll)]);
    }
    else
    {
        outLines.push_back("Soirée tranquille dans la salle commune du QG :");
        if (st.commonRoomBarLevel >= 2)
        {
            outLines.push_back("L'ambiance « " + barThemeLabel(st.barTheme) + " » donne un cachet fou au bastion ce soir.");
        }
        static const std::array<const char*, 5> eveningScenes = {
            "Quelqu'un sort un luth légèrement désaccordé ; personne ne chante juste, mais tout le monde sourit.",
            "Autour de la grande table, les histoires de route se croisent pendant que la soupe mijote sur le foyer.",
            "Les lanternes projettent une lueur dorée sur la bannière du clan : on sent que le QG est devenu une vraie famille.",
            "Une partie improvisée de bras de fer se termine par un fou rire général et une tournée d'eau fraîche.",
            "Tu prends une minute de recul en observant tout ce que tu as bâti depuis tes débuts de simple aventurier rang F."
        };
        outLines.push_back(eveningScenes[static_cast<std::size_t>(roll)]);
    }

    reason = "Moment chaleureux partagé au QG du clan.";
    return true;
}
