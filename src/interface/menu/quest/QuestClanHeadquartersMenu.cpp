// EN: Clan headquarters management menu: building upgrades, resident beds, common room, festivals, and clan blacksmith.
// FR: Menu de gestion du Quartier Général du clan : agrandissements, lits des résidents, salle commune, festivals et forgeron du clan.

#include "interface/menu/quest/QuestClanHeadquartersMenu.hpp"

#include "core/Console.hpp"
#include "economy/Money.hpp"
#include "entity/Player.hpp"
#include "interface/TerminalInterface.hpp"
#include "interface/menu/common/MessageScreen.hpp"
#include "interface/model/MenuScreen.hpp"
#include "world/City.hpp"
#include "world/clan/ClanBlacksmithSystem.hpp"
#include "world/clan/ClanHeadquartersSystem.hpp"

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

namespace
{
    std::string clanHeadquartersCityLabel(const ClanHeadquartersStatus& status)
    {
        const City* city = City::findById(status.cityId);
        return city == nullptr ? (status.cityId.empty() ? std::string("ville inconnue") : status.cityId) : city->getName();
    }

    void manageClanHeadquartersResidents(Player& player)
    {
        const ClanHeadquartersStatus status = ClanHeadquartersSystem::statusFor(player);
        const std::vector<std::string> eligible = ClanHeadquartersSystem::eligibleRecruitNames(player);
        const std::vector<std::string> residents = ClanHeadquartersSystem::residentRecruitNames(player);
        if (eligible.empty())
        {
            MessageScreen::show("MEMBRES DU QG", "team.clan_hq.members.empty", {"Aucune vraie recrue disponible à rattacher au QG pour le moment."}, false);
            return;
        }

        MenuScreen screen("MEMBRES DU QG", "team.clan_hq.members");
        screen.addLine("Lits occupés : " + std::to_string(residents.size()) + "/" + std::to_string(status.bedCapacity) + ".");
        screen.addLine("Être membre du QG ne force pas une recrue à rester inactive : elle peut encore repartir avec toi. Les lits représentent surtout la capacité stable du clan.");
        screen.addBackOption("Retour", "team.clan_hq.members.back");
        for (std::size_t i = 0; i < eligible.size(); ++i)
        {
            const bool resident = ClanHeadquartersSystem::isResidentRecruit(player, eligible[i]);
            screen.addOption(
                static_cast<int>(i + 1),
                std::string(resident ? "Libérer la place de " : "Rattacher ") + eligible[i],
                resident ? "Reste membre historique du clan, mais libère son lit au QG." : "Conserve cette recrue dans l'entourage stable du clan.",
                resident || static_cast<int>(residents.size()) < status.bedCapacity,
                "team.clan_hq.members.toggle"
            );
        }

        const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis une recrue.");
        Console::clear();
        if (choice <= 0 || choice > static_cast<int>(eligible.size())) return;

        const std::string name = eligible[static_cast<std::size_t>(choice - 1)];
        std::string reason;
        if (ClanHeadquartersSystem::isResidentRecruit(player, name))
        {
            ClanHeadquartersSystem::removeRecruit(player, name, reason);
        }
        else
        {
            ClanHeadquartersSystem::assignRecruit(player, name, reason);
        }
        MessageScreen::show("QG DU CLAN", "team.clan_hq.members.result", {reason}, false);
    }

    void showClanHeadquartersRoadmap()
    {
        MessageScreen::show(
            "EXTENSIONS DU QG",
            "team.clan_hq.roadmap",
            {
                "Déjà jouable : agrandissement général niveau 2, chambres supplémentaires et tableau de quêtes niveau 2.",
                "Le niveau 2 ouvre davantage d'espace et monte le plafond de lits/modules, mais chaque chambre reste un chantier séparé.",
                "Tableau niveau 2 : contrats de clan plus sérieux (E/D) et progression autonome légèrement meilleure, toujours bien inférieure aux aventures jouées.",
                "Caisse de missions : désormais jouable au QG niveau 2 avec tableau niveau 2 ; petite part des contrats autonomes stockée jusqu'à un plafond à récupérer manuellement.",
                "Bar / salle commune : jouable au QG niveau 2 ; vie sociale et petite récupération payante une fois par jour, jamais soin gratuit infini ni buff de combat permanent.",
                "Confort & décoration niveau 1 : désormais jouable ; améliore le mobilier/literie sans consommer un emplacement d'atelier et débloque les fêtes de QG.",
                "Fêtes de QG : désormais organisables avec au moins deux résidents ; coûteuses, espacées de 14 jours et donnant seulement une petite motivation sociale aux prochaines missions autonomes.",
                "Forge niveau 1 : artisan persistant, prix d'ami progressif et spécialisation au niveau artisan 3 (armes / armures / entretien). Plusieurs futurs postes de forge pourront donc avoir de vraies identités différentes.",
                "QG structurel : plafond prévu niveau 5. Chaque grande phase demande des prérequis réels (modules, tableau, chambres, puis futurs modules avancés), pas seulement un paiement.",
                "Alchimie / autres artisans : nécessiteront eux aussi leur atelier, un artisan recruté et sa propre expérience. Aucun PNJ niveau maximum gratuit.",
                "Rivalités de clans : prévues comme événements rares et contextualisés (jalousie, puissance, activités clandestines), pas comme attaque hebdomadaire obligatoire."
            },
            false
        );
    }

    void openClanBlacksmithRepairList(Player& player, bool armor)
    {
        while (true)
        {
            const ClanBlacksmithStatus smith = ClanBlacksmithSystem::statusFor(player);
            if (!smith.hired) return;

            MenuScreen screen(armor ? "FORGE DU CLAN — ARMURES" : "FORGE DU CLAN — ARMES", armor ? "team.clan_hq.blacksmith.armors" : "team.clan_hq.blacksmith.weapons");
            screen.addLine(smith.name + " | niveau artisan " + std::to_string(smith.skillLevel)
                + " | plafond atelier actuel : ~" + std::to_string(smith.repairCapPercent) + "% de durabilité.");
            screen.addLine("Le forgeron consomme de vrais matériaux du joueur et facture chaque commande. L'atelier niveau 1 ne remplace pas une forge spécialisée capable de restauration parfaite.");
            screen.addBackOption("Retour", armor ? "team.clan_hq.blacksmith.armors.back" : "team.clan_hq.blacksmith.weapons.back");

            std::vector<int> inventoryIndices;
            const int count = armor ? player.getInventory().getArmorCount() : player.getInventory().getWeaponCount();
            for (int index = 0; index < count; ++index)
            {
                ClanBlacksmithRepairQuote quote = armor
                    ? ClanBlacksmithSystem::quoteArmorRepair(player, index)
                    : ClanBlacksmithSystem::quoteWeaponRepair(player, index);
                inventoryIndices.push_back(index);
                const std::string durability = std::to_string(quote.currentDurability) + "/" + std::to_string(quote.maxDurability);
                std::string detail = "Durabilité " + durability + ". " + quote.reason;
                if (quote.valid)
                {
                    detail += " Coût : " + Money::formatCopper(quote.costCopper);
                    if (quote.friendDiscountPercent > 0)
                        detail += " (prix clan -" + std::to_string(quote.friendDiscountPercent) + "% ; tarif de travail normal " + Money::formatCopper(quote.baseCostCopper) + ")";
                    detail += " + " + quote.materialLabel + " x" + std::to_string(quote.materialQuantity) + ".";
                }
                screen.addOption(
                    static_cast<int>(inventoryIndices.size()),
                    quote.itemName.empty() ? std::string("Équipement #") + std::to_string(index + 1) : quote.itemName,
                    detail,
                    quote.valid,
                    armor ? "team.clan_hq.blacksmith.armors.repair" : "team.clan_hq.blacksmith.weapons.repair"
                );
            }

            if (inventoryIndices.empty())
            {
                screen.addLine(armor ? "Aucune armure dans l'inventaire." : "Aucune arme dans l'inventaire.");
            }

            const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis l'équipement à confier au forgeron.");
            Console::clear();
            if (choice <= 0 || choice > static_cast<int>(inventoryIndices.size())) return;

            const int inventoryIndex = inventoryIndices[static_cast<std::size_t>(choice - 1)];
            const ClanBlacksmithRepairQuote quote = armor
                ? ClanBlacksmithSystem::quoteArmorRepair(player, inventoryIndex)
                : ClanBlacksmithSystem::quoteWeaponRepair(player, inventoryIndex);
            if (!quote.valid)
            {
                MessageScreen::show("FORGE DU CLAN", "team.clan_hq.blacksmith.repair.blocked", {quote.reason}, false);
                continue;
            }

            const bool confirmed = MessageScreen::askKeywordConfirmation(
                "CONFIRMER LA RÉPARATION",
                "team.clan_hq.blacksmith.repair.confirm",
                {
                    quote.itemName + " : " + std::to_string(quote.currentDurability) + " -> " + std::to_string(quote.targetDurability) + " de durabilité.",
                    "Coût : " + Money::formatCopper(quote.costCopper)
                        + (quote.friendDiscountPercent > 0 ? " (prix d'ami du clan : -" + std::to_string(quote.friendDiscountPercent) + "%)." : "."),
                    "Matériau : " + quote.materialLabel + " x" + std::to_string(quote.materialQuantity) + ".",
                    "Tape REPARER pour confirmer."
                },
                "REPARER"
            );
            if (!confirmed) continue;

            ClanBlacksmithRepairQuote result;
            std::string reason;
            const bool repaired = armor
                ? ClanBlacksmithSystem::repairArmor(player, inventoryIndex, result, reason)
                : ClanBlacksmithSystem::repairWeapon(player, inventoryIndex, result, reason);
            MessageScreen::show(repaired ? "RÉPARATION TERMINÉE" : "RÉPARATION IMPOSSIBLE", "team.clan_hq.blacksmith.repair.result", {reason}, false);
        }
    }

    void openClanBlacksmithSpecializationMenu(Player& player)
    {
        while (true)
        {
            const ClanBlacksmithStatus smith = ClanBlacksmithSystem::statusFor(player);
            std::string availabilityReason;
            const bool canChoose = ClanBlacksmithSystem::canChooseSpecialization(player, availabilityReason);
            if (!canChoose)
            {
                MessageScreen::show("SPÉCIALISATION DU FORGERON", "team.clan_hq.blacksmith.specialization.blocked", {availabilityReason}, false);
                return;
            }

            MenuScreen screen("SPÉCIALISATION DU FORGERON", "team.clan_hq.blacksmith.specialization");
            screen.addLine(smith.name + " a assez d'expérience pour choisir une voie durable. Le choix est permanent pour cet artisan.");
            screen.addLine("Cela prépare aussi l'intérêt futur d'avoir plusieurs postes / artisans de forge aux spécialisations différentes.");
            screen.addBackOption("Retour", "team.clan_hq.blacksmith.specialization.back");
            screen.addOption(1, "Forge d'armes", "+5 points de plafond de restauration sur les armes uniquement (maximum 95% avec la Forge I).", true, "team.clan_hq.blacksmith.specialization.weapons");
            screen.addOption(2, "Armures et protections", "+5 points de plafond de restauration sur les armures ordinaires uniquement. Les armures magiques restent hors Forge I.", true, "team.clan_hq.blacksmith.specialization.armor");
            screen.addOption(3, "Entretien économique", "Prix d'ami renforcé de 3 points et économie d'un matériau sur les grosses réparations qui en demanderaient au moins 3.", true, "team.clan_hq.blacksmith.specialization.maintenance");

            const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis la spécialisation de cet artisan.");
            Console::clear();
            if (choice == 0) return;

            ClanBlacksmithSpecialization specialization = ClanBlacksmithSpecialization::None;
            if (choice == 1) specialization = ClanBlacksmithSpecialization::Weapons;
            else if (choice == 2) specialization = ClanBlacksmithSpecialization::Armor;
            else if (choice == 3) specialization = ClanBlacksmithSpecialization::Maintenance;
            else continue;

            const bool confirmed = MessageScreen::askKeywordConfirmation(
                "CONFIRMER LA SPÉCIALISATION",
                "team.clan_hq.blacksmith.specialization.confirm",
                {
                    "Choix : " + ClanBlacksmithSystem::specializationLabel(specialization) + ".",
                    "Ce choix est permanent pour ce forgeron ; un autre futur artisan pourra suivre une autre spécialité.",
                    "Tape SPECIALISER pour confirmer."
                },
                "SPECIALISER"
            );
            if (!confirmed) continue;
            std::string reason;
            ClanBlacksmithSystem::chooseSpecialization(player, specialization, reason);
            MessageScreen::show("SPÉCIALISATION DU FORGERON", "team.clan_hq.blacksmith.specialization.result", {reason}, false);
            return;
        }
    }

    void openClanBlacksmithMenu(Player& player)
    {
        while (true)
        {
            const ClanHeadquartersStatus hq = ClanHeadquartersSystem::statusFor(player);
            const ClanBlacksmithStatus smith = ClanBlacksmithSystem::statusFor(player);
            if (!hq.built || hq.forgeWorkshopLevel <= 0)
            {
                MessageScreen::show("FORGE DU CLAN", "team.clan_hq.blacksmith.missing_workshop", {"Aucun atelier de forge n'est encore construit au QG."}, false);
                return;
            }

            MenuScreen screen("ATELIER DE FORGE DU CLAN", "team.clan_hq.blacksmith");
            screen.addBackOption("Retour", "team.clan_hq.blacksmith.back");
            if (!smith.hired)
            {
                std::string hireReason;
                const bool canHire = ClanBlacksmithSystem::canHire(player, hireReason);
                const std::string candidate = ClanBlacksmithSystem::candidateNameFor(player);
                screen.addLine("L'atelier existe, mais un foyer et une enclume ne travaillent pas tout seuls.");
                screen.addLine("Candidat actuel : " + candidate + " — artisan encore modeste, qui devra réellement progresser par le travail.");
                screen.addOption(1, "Recruter " + candidate, hireReason + " Acompte : " + Money::formatCopper(ClanBlacksmithSystem::HireCostCopper) + ".", canHire, "team.clan_hq.blacksmith.hire");
            }
            else
            {
                screen.addLine("Forgeron : " + smith.name + ".");
                screen.addLine("Niveau artisan : " + std::to_string(smith.skillLevel) + "/" + std::to_string(ClanBlacksmithSystem::MaxSkillLevel)
                    + " | XP : " + std::to_string(smith.experience)
                    + (smith.skillLevel < ClanBlacksmithSystem::MaxSkillLevel ? "/" + std::to_string(smith.nextLevelExperience) : " (maximum actuel)")
                    + " | commandes terminées : " + std::to_string(smith.jobsCompleted) + ".");
                screen.addLine("Plafond de restauration de base avec l'atelier I : ~" + std::to_string(smith.repairCapPercent) + "% de durabilité. Même au meilleur niveau actuel, une forge spécialisée du monde peut rester supérieure.");
                screen.addLine("Spécialisation : " + smith.specializationLabel + " | remise d'ancienneté actuelle : " + std::to_string(smith.friendDiscountPercent) + "% sur la main-d'oeuvre"
                    + (smith.specialization == ClanBlacksmithSpecialization::Maintenance ? " (+3 points grâce à la spécialisation entretien)." : "."));
                screen.addOption(1, "Réparer une arme", "Consomme des matériaux adaptés + paiement. Une spécialisation armes peut améliorer légèrement le plafond.", player.getInventory().getWeaponCount() > 0, "team.clan_hq.blacksmith.weapon");
                screen.addOption(2, "Réparer une armure", "Une spécialisation armures améliore légèrement le plafond. Les armures magiques dépassent encore la Forge I.", player.getInventory().getArmorCount() > 0, "team.clan_hq.blacksmith.armor");
                if (smith.specializationChoiceAvailable)
                    screen.addOption(3, "Choisir sa spécialisation", "Débloqué au niveau artisan 3. Choix permanent pour cet artisan.", true, "team.clan_hq.blacksmith.specialization");
            }

            const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis une action de forge.");
            Console::clear();
            if (choice == 0) return;
            if (!smith.hired && choice == 1)
            {
                const bool confirmed = MessageScreen::askKeywordConfirmation(
                    "RECRUTER LE FORGERON",
                    "team.clan_hq.blacksmith.hire.confirm",
                    {
                        "Le recrutement coûte " + Money::formatCopper(ClanBlacksmithSystem::HireCostCopper) + ".",
                        "L'artisan commence au niveau 1 : il ne devient bon qu'en réalisant de vraies commandes.",
                        "Tape FORGERON pour confirmer."
                    },
                    "FORGERON"
                );
                if (!confirmed) continue;
                std::string reason;
                ClanBlacksmithSystem::hire(player, reason);
                MessageScreen::show("FORGERON DU CLAN", "team.clan_hq.blacksmith.hire.result", {reason}, false);
                continue;
            }
            if (smith.hired && choice == 1) openClanBlacksmithRepairList(player, false);
            else if (smith.hired && choice == 2) openClanBlacksmithRepairList(player, true);
            else if (smith.hired && choice == 3 && smith.specializationChoiceAvailable) openClanBlacksmithSpecializationMenu(player);
        }
    }

    void openClanHeadquartersUpgradeMenu(Player& player)
    {
        while (true)
        {
            std::string completionMessage;
            if (ClanHeadquartersSystem::completeUpgradeIfReady(player, &completionMessage))
            {
                MessageScreen::show("TRAVAUX DU QG", "team.clan_hq.upgrade.completed", {completionMessage}, false);
            }

            const ClanHeadquartersStatus status = ClanHeadquartersSystem::statusFor(player);
            const ClanHeadquartersUpgradeStatus upgrade = ClanHeadquartersSystem::upgradeStatusFor(player);
            MenuScreen screen("TRAVAUX ET AMÉLIORATIONS", "team.clan_hq.upgrades");
            screen.addLine("Bâtiment niveau " + std::to_string(status.buildingLevel)
                + " | lits " + std::to_string(status.bedCapacity) + "/" + std::to_string(status.maxBedCapacity)
                + " | modules " + std::to_string(status.modulesUsed) + "/" + std::to_string(status.moduleCapacity)
                + " | tableau niveau " + std::to_string(status.questBoardLevel)
                + " | caisse missions " + std::string(status.missionChestLevel > 0 ? "niv. 1" : "non installée")
                + " | bar " + std::string(status.commonRoomBarLevel > 0 ? "niv. 1" : "non installé")
                + " | confort " + std::string(status.comfortDecorLevel > 0 ? "niv. 1" : "basique")
                + " | forge " + std::string(status.forgeWorkshopLevel > 0 ? "niv. 1" : "non installée") + ".");
            screen.addLine("Un seul gros chantier peut être actif à la fois. Les travaux se commandent depuis la ville du QG.");
            screen.addBackOption("Retour", "team.clan_hq.upgrades.back");

            if (upgrade.active)
            {
                const int remaining = std::max(0, upgrade.readyDay - player.getWorldDaysElapsed());
                screen.addLine("CHANTIER ACTIF : " + ClanHeadquartersSystem::upgradeDisplayName(upgrade.kind)
                    + " | prêt vers le jour " + std::to_string(upgrade.readyDay)
                    + " | reste environ " + std::to_string(remaining) + " jour(s).");
                screen.addOption(1, "Vérifier le chantier", remaining <= 0 ? "Les travaux devraient pouvoir être livrés." : "Le chantier avance avec le temps du monde.", true, "team.clan_hq.upgrades.check");
            }
            else
            {
                std::string expandReason;
                const bool canExpand = ClanHeadquartersSystem::canStartUpgrade(player, ClanHeadquartersUpgradeKind::BuildingExpansion, expandReason);
                const int nextBuildingLevel = std::min(ClanHeadquartersSystem::MaxBuildingLevel, status.buildingLevel + 1);
                screen.addOption(1, "Agrandir le QG (niveau " + std::to_string(nextBuildingLevel) + ")", expandReason, canExpand, "team.clan_hq.upgrades.expand");

                std::string bedReason;
                const bool canBed = ClanHeadquartersSystem::canStartUpgrade(player, ClanHeadquartersUpgradeKind::ExtraBed, bedReason);
                screen.addOption(2, "Construire une chambre supplémentaire", bedReason, canBed, "team.clan_hq.upgrades.bed");

                std::string boardReason;
                const bool canBoard = ClanHeadquartersSystem::canStartUpgrade(player, ClanHeadquartersUpgradeKind::QuestBoard, boardReason);
                screen.addOption(3, "Améliorer le tableau de quêtes (niveau 2)", boardReason, canBoard, "team.clan_hq.upgrades.board");

                std::string chestReason;
                const bool canChest = ClanHeadquartersSystem::canStartUpgrade(player, ClanHeadquartersUpgradeKind::MissionChest, chestReason);
                screen.addOption(4, "Installer la caisse de missions", chestReason, canChest, "team.clan_hq.upgrades.mission_chest");

                std::string barReason;
                const bool canBar = ClanHeadquartersSystem::canStartUpgrade(player, ClanHeadquartersUpgradeKind::CommonRoomBar, barReason);
                screen.addOption(5, "Construire le bar / salle commune", barReason, canBar, "team.clan_hq.upgrades.common_room_bar");

                std::string comfortReason;
                const bool canComfort = ClanHeadquartersSystem::canStartUpgrade(player, ClanHeadquartersUpgradeKind::ComfortDecor, comfortReason);
                screen.addOption(6, "Améliorer confort & décoration (niveau 1)", comfortReason, canComfort, "team.clan_hq.upgrades.comfort_decor");

                std::string forgeReason;
                const bool canForge = ClanHeadquartersSystem::canStartUpgrade(player, ClanHeadquartersUpgradeKind::ForgeWorkshop, forgeReason);
                screen.addOption(7, "Construire l'atelier de forge (niveau 1)", forgeReason, canForge, "team.clan_hq.upgrades.forge_workshop");
                screen.addLine("Le confort / la décoration améliore des pièces existantes : il ne consomme PAS un emplacement réservé aux futurs ateliers.");
                if (status.buildingLevel == 1)
                    screen.addLine("Phase suivante : QG niveau 2 -> " + std::to_string(ClanHeadquartersSystem::BuildingLevel2MaxBeds) + " lits / " + std::to_string(ClanHeadquartersSystem::BuildingLevel2ModuleCapacity) + " modules.");
                else if (status.buildingLevel == 2)
                    screen.addLine("Phase suivante : QG niveau 3 -> " + std::to_string(ClanHeadquartersSystem::BuildingLevel3MaxBeds) + " lits / " + std::to_string(ClanHeadquartersSystem::BuildingLevel3ModuleCapacity) + " modules. Prérequis : tableau II + 2 modules de service + au moins 3 lits construits.");
                else
                    screen.addLine("Le QG est prévu jusqu'au niveau " + std::to_string(ClanHeadquartersSystem::MaxBuildingLevel) + ". Les phases 4/5 demanderont des modules plus avancés et ne sont pas encore ouvertes.");
            }

            const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis un chantier.");
            Console::clear();
            if (choice == 0) return;

            if (upgrade.active)
            {
                if (choice == 1)
                {
                    if (!ClanHeadquartersSystem::completeUpgradeIfReady(player, &completionMessage))
                    {
                        const ClanHeadquartersUpgradeStatus fresh = ClanHeadquartersSystem::upgradeStatusFor(player);
                        MessageScreen::show("TRAVAUX DU QG", "team.clan_hq.upgrade.wait", {"Le chantier n'est pas encore terminé. Jour prévu : " + std::to_string(fresh.readyDay) + "."}, false);
                    }
                }
                continue;
            }

            ClanHeadquartersUpgradeKind kind = ClanHeadquartersUpgradeKind::None;
            if (choice == 1) kind = ClanHeadquartersUpgradeKind::BuildingExpansion;
            else if (choice == 2) kind = ClanHeadquartersUpgradeKind::ExtraBed;
            else if (choice == 3) kind = ClanHeadquartersUpgradeKind::QuestBoard;
            else if (choice == 4) kind = ClanHeadquartersUpgradeKind::MissionChest;
            else if (choice == 5) kind = ClanHeadquartersUpgradeKind::CommonRoomBar;
            else if (choice == 6) kind = ClanHeadquartersUpgradeKind::ComfortDecor;
            else if (choice == 7) kind = ClanHeadquartersUpgradeKind::ForgeWorkshop;
            else continue;

            std::string reason;
            if (!ClanHeadquartersSystem::canStartUpgrade(player, kind, reason))
            {
                MessageScreen::show("TRAVAUX DU QG", "team.clan_hq.upgrade.blocked", {reason}, false);
                continue;
            }

            std::vector<std::string> quoteLines;
            quoteLines.push_back(ClanHeadquartersSystem::upgradeDisplayName(kind));
            quoteLines.push_back("Coût : " + Money::formatCopper(ClanHeadquartersSystem::upgradeCostCopper(player, kind)) + ".");
            quoteLines.push_back("Durée prévue : environ " + std::to_string(ClanHeadquartersSystem::upgradeDurationDays(player, kind)) + " jour(s).");
            quoteLines.push_back("Matériaux requis :");
            for (const ClanHeadquartersMaterialRequirement& requirement : ClanHeadquartersSystem::upgradeMaterials(player, kind))
            {
                quoteLines.push_back("- " + requirement.label + " : "
                    + std::to_string(player.getInventory().countMaterialById(requirement.materialId))
                    + "/" + std::to_string(requirement.quantity) + ".");
            }
            quoteLines.push_back("Les matériaux sont consommés au lancement du chantier.");
            MessageScreen::show("DEVIS DU CHANTIER", "team.clan_hq.upgrade.quote", quoteLines, false);
            const bool confirmed = MessageScreen::askKeywordConfirmation(
                "CONFIRMER LES TRAVAUX",
                "team.clan_hq.upgrade.confirm",
                {"Le chantier immobilise l'équipe de construction du QG jusqu'à sa livraison.", "Tape TRAVAUX pour confirmer."},
                "TRAVAUX"
            );
            if (!confirmed) continue;

            ClanHeadquartersSystem::startUpgrade(player, kind, reason);
            MessageScreen::show("TRAVAUX DU QG", "team.clan_hq.upgrade.started", {reason}, false);
        }
    }

    void openClanHeadquartersMenu(Player& player)
    {
        while (true)
        {
            const bool completedNow = ClanHeadquartersSystem::completeConstructionIfReady(player);
            if (completedNow)
            {
                MessageScreen::show(
                    "QG TERMINÉ",
                    "team.clan_hq.construction.done",
                    {
                        "Le chantier est terminé.",
                        "Le clan dispose maintenant d'un comptoir, d'un tableau de quêtes de base et de deux places de couchage pour ses recrues.",
                        "Le QG complète la guilde : il ne la remplace pas, et les aventuriers restent libres de prendre des quêtes officielles ailleurs."
                    },
                    false
                );
            }

            std::string upgradeCompletionMessage;
            if (ClanHeadquartersSystem::completeUpgradeIfReady(player, &upgradeCompletionMessage))
            {
                MessageScreen::show(
                    "AMÉLIORATION DU QG TERMINÉE",
                    "team.clan_hq.upgrade.auto_completed",
                    {upgradeCompletionMessage},
                    false
                );
            }

            const ClanHeadquartersStatus status = ClanHeadquartersSystem::statusFor(player);
            MenuScreen screen("QG DU CLAN", "team.clan_hq.menu");
            screen.addLine("Un seul QG de clan peut être construit par personnage. Il sert à garder des recrues proches, développer le clan et créer un vrai puits d'argent/matériaux.");
            screen.addBackOption("Retour", "team.clan_hq.back");

            if (!status.built)
            {
                if (status.constructionStarted)
                {
                    const int remaining = std::max(0, status.constructionReadyDay - player.getWorldDaysElapsed());
                    screen.addLine("Chantier : " + clanHeadquartersCityLabel(status) + " | prêt vers le jour " + std::to_string(status.constructionReadyDay) + " | reste environ " + std::to_string(remaining) + " jour(s).");
                    screen.addOption(1, "Vérifier le chantier", remaining <= 0 ? "Le bâtiment devrait pouvoir être livré." : "Le chantier avance avec le temps du monde.", true, "team.clan_hq.check_construction");
                    screen.addOption(4, "Voir les extensions du QG", "Certaines extensions deviennent achetables une fois le QG terminé.", true, "team.clan_hq.roadmap");
                }
                else
                {
                    screen.addLine("Coût de base : " + Money::formatCopper(ClanHeadquartersSystem::BaseConstructionCostCopper) + " + matériaux de chantier.");
                    for (const ClanHeadquartersMaterialRequirement& requirement : ClanHeadquartersSystem::baseConstructionMaterials())
                    {
                        screen.addLine("- " + requirement.label + " : " + std::to_string(player.getInventory().countMaterialById(requirement.materialId)) + "/" + std::to_string(requirement.quantity) + ".");
                    }
                    std::string reason;
                    const bool canBuild = ClanHeadquartersSystem::canStartConstruction(player, reason);
                    screen.addLine("État : " + reason);
                    screen.addOption(1, "Construire le QG de clan", "Chantier initial de plusieurs jours. Comprend comptoir + tableau niveau 1 + deux lits.", canBuild, "team.clan_hq.build");
                    screen.addOption(4, "Voir les extensions du QG", "Certaines extensions deviennent achetables une fois le QG terminé.", true, "team.clan_hq.roadmap");
                }
            }
            else
            {
                const std::vector<std::string> residents = ClanHeadquartersSystem::residentRecruitNames(player);
                const ClanHeadquartersUpgradeStatus upgrade = ClanHeadquartersSystem::upgradeStatusFor(player);
                screen.addLine("Implantation : " + clanHeadquartersCityLabel(status) + ".");
                screen.addLine("Bâtiment niveau " + std::to_string(status.buildingLevel)
                    + " | tableau de quêtes niveau " + std::to_string(status.questBoardLevel)
                    + " | lits occupés " + std::to_string(residents.size()) + "/" + std::to_string(status.bedCapacity)
                    + " (plafond bâtiment " + std::to_string(status.maxBedCapacity) + ")"
                    + " | modules " + std::to_string(status.modulesUsed) + "/" + std::to_string(status.moduleCapacity) + ".");
                if (status.missionChestLevel > 0)
                {
                    screen.addLine("Caisse de missions : " + Money::formatCopper(status.missionChestStoredCopper)
                        + "/" + Money::formatCopper(status.missionChestCapacityCopper) + ".");
                }
                if (status.commonRoomBarLevel > 0)
                {
                    screen.addLine("Bar / salle commune : niveau 1, petite récupération payante limitée à une fois par jour.");
                }
                if (status.forgeWorkshopLevel > 0)
                {
                    const ClanBlacksmithStatus smith = ClanBlacksmithSystem::statusFor(player);
                    screen.addLine("Forge du clan : atelier niveau 1 | "
                        + std::string(smith.hired ? (smith.name + " — artisan niv. " + std::to_string(smith.skillLevel)) : "aucun artisan recruté") + ".");
                }
                if (upgrade.active)
                {
                    screen.addLine("Chantier actif : " + ClanHeadquartersSystem::upgradeDisplayName(upgrade.kind)
                        + " | livraison prévue jour " + std::to_string(upgrade.readyDay) + ".");
                }
                screen.addLine("Les missions autonomes font progresser lentement les recrues ; elles restent bien moins rentables qu'une vraie aventure jouée.");
                screen.addOption(1, "État du QG", "Voir les installations et les membres actuellement rattachés.", true, "team.clan_hq.status");
                screen.addOption(2, "Gérer les lits / membres", "Rattacher ou retirer une recrue du QG sans l'effacer brutalement du clan.", true, "team.clan_hq.members");
                screen.addOption(3, "Consulter le tableau de quêtes", "Traite les missions autonomes accumulées avec le temps du monde.", true, "team.clan_hq.passive");
                screen.addOption(4, "Travaux et améliorations", "Agrandissement niveau 2, nouvelles chambres et tableau de quêtes niveau 2.", true, "team.clan_hq.upgrades");
                screen.addOption(5, "Voir la feuille de route du QG", "Bar, confort, artisans, fêtes et autres futurs modules.", true, "team.clan_hq.roadmap");
                if (status.missionChestLevel > 0)
                {
                    screen.addOption(6, "Récupérer la caisse de missions", "Transférer manuellement l'argent accumulé vers le joueur.", status.missionChestStoredCopper > 0, "team.clan_hq.mission_chest.collect");
                }
                if (status.commonRoomBarLevel > 0)
                {
                    screen.addOption(7, "Passer au bar / salle commune", "Petit moment social et récupération légère contre " + Money::formatCopper(ClanHeadquartersSystem::CommonRoomBarVisitCostCopper) + ", une fois par jour.", true, "team.clan_hq.common_room_bar.use");
                }
                if (status.comfortDecorLevel > 0)
                {
                    std::string celebrationReason;
                    const bool canCelebrate = ClanHeadquartersSystem::canOrganizeCelebration(player, celebrationReason);
                    screen.addOption(8, "Organiser une fête de QG", celebrationReason + " Coût actuel : " + Money::formatCopper(ClanHeadquartersSystem::celebrationCostCopper(player)) + ".", canCelebrate, "team.clan_hq.celebration");
                }
                if (status.forgeWorkshopLevel > 0)
                {
                    screen.addOption(9, "Atelier de forge du clan", "Recruter/gérer le forgeron et lui confier des réparations réelles.", true, "team.clan_hq.blacksmith");
                }
            }

            const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis une action du QG.");
            Console::clear();
            if (choice == 0) return;

            if (choice == 1 && !status.built && !status.constructionStarted)
            {
                const bool confirmed = MessageScreen::askKeywordConfirmation(
                    "CONSTRUIRE LE QG",
                    "team.clan_hq.build.confirm",
                    {
                        "Le chantier consommera immédiatement l'argent et les matériaux demandés.",
                        "Le QG est unique pour ce personnage et restera rattaché à cette ville.",
                        "Tape CONSTRUIRE pour confirmer."
                    },
                    "CONSTRUIRE"
                );
                if (!confirmed) continue;
                std::string reason;
                ClanHeadquartersSystem::startConstruction(player, reason);
                MessageScreen::show("CHANTIER DU QG", "team.clan_hq.build.result", {reason}, false);
                continue;
            }
            if (choice == 1 && !status.built && status.constructionStarted)
            {
                if (!ClanHeadquartersSystem::completeConstructionIfReady(player))
                {
                    const ClanHeadquartersStatus fresh = ClanHeadquartersSystem::statusFor(player);
                    MessageScreen::show("CHANTIER DU QG", "team.clan_hq.check.result", {"Le chantier n'est pas encore terminé. Jour prévu : " + std::to_string(fresh.constructionReadyDay) + "."}, false);
                }
                continue;
            }
            if (choice == 1 && status.built)
            {
                std::vector<std::string> lines;
                lines.push_back("Ville : " + clanHeadquartersCityLabel(status) + ".");
                lines.push_back("Comptoir : installé.");
                lines.push_back("Bâtiment : niveau " + std::to_string(status.buildingLevel) + " | capacité modules " + std::to_string(status.moduleCapacity) + ".");
                lines.push_back("Tableau de quêtes : niveau " + std::to_string(status.questBoardLevel) + (status.questBoardLevel >= 2 ? " (contrats de clan F/E/D, filtrés par rang réel des membres)." : " (petites missions F/E, filtrées par rang réel des membres)."));
                lines.push_back("Règle des missions : jusqu'à 4 membres, le plus faible fixe le plafond à son rang +1 ; à partir de 5, plafond par rang moyen et moyenne +1 seulement si elle reste proche du meilleur rang. XP autonome = 15 à 25% d'une quête active équivalente.");
                lines.push_back("Capacité de couchage : " + std::to_string(status.bedCapacity) + "/" + std::to_string(status.maxBedCapacity) + " pour cette taille de bâtiment.");
                lines.push_back("Modules : " + std::to_string(status.modulesUsed) + "/" + std::to_string(status.moduleCapacity) + ".");
                if (status.missionChestLevel > 0)
                {
                    lines.push_back("Caisse de missions : " + Money::formatCopper(status.missionChestStoredCopper) + "/" + Money::formatCopper(status.missionChestCapacityCopper) + ".");
                }
                if (status.commonRoomBarLevel > 0)
                {
                    lines.push_back("Bar / salle commune : niveau 1. Petit soin/confort payant, maximum une utilisation par jour ; aucun buff de combat permanent.");
                }
                if (status.comfortDecorLevel > 0)
                {
                    lines.push_back("Confort & décoration : niveau 1. Literie/mobilier/éclairage améliorés ; ne consomme aucun emplacement d'atelier et rend les fêtes de QG possibles.");
                }
                if (status.forgeWorkshopLevel > 0)
                {
                    const ClanBlacksmithStatus smith = ClanBlacksmithSystem::statusFor(player);
                    if (smith.hired)
                    {
                        lines.push_back("Forge : atelier niveau 1 avec " + smith.name + " | niveau artisan " + std::to_string(smith.skillLevel)
                            + " | plafond réparation ~" + std::to_string(smith.repairCapPercent) + "% | travaux terminés " + std::to_string(smith.jobsCompleted) + ".");
                    }
                    else lines.push_back("Forge : atelier niveau 1 construit, mais aucun artisan n'a encore été recruté.");
                }
                const std::vector<std::string> residents = ClanHeadquartersSystem::residentRecruitNames(player);
                if (residents.empty()) lines.push_back("Membres rattachés : aucun pour le moment.");
                else for (const std::string& name : residents) lines.push_back("- " + name + " possède une place au QG.");
                lines.push_back("La guilde reste indépendante : les membres du clan peuvent toujours y prendre leurs propres missions.");
                MessageScreen::show("ÉTAT DU QG", "team.clan_hq.status.view", lines, false);
                continue;
            }
            if (choice == 2 && status.built)
            {
                manageClanHeadquartersResidents(player);
                continue;
            }
            if (choice == 3 && status.built)
            {
                ClanHeadquartersPassiveReport report = ClanHeadquartersSystem::processPassiveActivity(player);
                std::vector<std::string> lines = report.lines;
                lines.insert(lines.begin(), "Temps écoulé : " + std::to_string(report.elapsedDays) + " jour(s) | cycles disponibles : " + std::to_string(report.missionCycles) + ".");
                MessageScreen::show("TABLEAU DE QUÊTES DU CLAN", "team.clan_hq.passive.result", lines, false);
                continue;
            }
            if (choice == 4 && status.built)
            {
                openClanHeadquartersUpgradeMenu(player);
                continue;
            }
            if (choice == 6 && status.built && status.missionChestLevel > 0)
            {
                long long collected = 0;
                std::string reason;
                ClanHeadquartersSystem::collectMissionChest(player, collected, reason);
                MessageScreen::show("CAISSE DE MISSIONS", "team.clan_hq.mission_chest.collect.result", {reason}, false);
                continue;
            }
            if (choice == 7 && status.built && status.commonRoomBarLevel > 0)
            {
                int healed = 0;
                long long paid = 0;
                std::string reason;
                ClanHeadquartersSystem::useCommonRoomBar(player, healed, paid, reason);
                MessageScreen::show("BAR / SALLE COMMUNE", "team.clan_hq.common_room_bar.result", {reason}, false);
                continue;
            }
            if (choice == 8 && status.built && status.comfortDecorLevel > 0)
            {
                const long long cost = ClanHeadquartersSystem::celebrationCostCopper(player);
                const bool confirmed = MessageScreen::askKeywordConfirmation(
                    "FÊTE DU QG",
                    "team.clan_hq.celebration.confirm",
                    {
                        "La fête coûte " + Money::formatCopper(cost) + " et ne donne aucun buff de combat permanent.",
                        "Elle crée surtout un moment social, un peu de réputation et une petite motivation pour la prochaine mission autonome des résidents présents.",
                        "Une grande fête ne peut être organisée qu'environ tous les " + std::to_string(ClanHeadquartersSystem::CelebrationCooldownDays) + " jours.",
                        "Tape FETE pour confirmer."
                    },
                    "FETE"
                );
                if (!confirmed) continue;
                ClanHeadquartersCelebrationReport report;
                std::string reason;
                if (ClanHeadquartersSystem::organizeCelebration(player, report, reason))
                {
                    std::vector<std::string> lines = report.lines;
                    if (!report.participantNames.empty())
                    {
                        std::string participants = "Participants : ";
                        for (std::size_t i = 0; i < report.participantNames.size(); ++i)
                        {
                            if (i > 0) participants += ", ";
                            participants += report.participantNames[i];
                        }
                        participants += ".";
                        lines.push_back(participants);
                    }
                    MessageScreen::show("FÊTE DU QG", "team.clan_hq.celebration.result", lines, false);
                }
                else
                {
                    MessageScreen::show("FÊTE DU QG", "team.clan_hq.celebration.blocked", {reason}, false);
                }
                continue;
            }
            if (choice == 9 && status.built && status.forgeWorkshopLevel > 0)
            {
                openClanBlacksmithMenu(player);
                continue;
            }
            if ((choice == 5 && status.built) || (choice == 4 && !status.built))
            {
                showClanHeadquartersRoadmap();
                continue;
            }
        }
    }
}

// EN: openTeamMenu declares or implements a focused behavior used by this module.
// FR: openTeamMenu déclare ou implémente un comportement précis utilisé par ce module.

namespace QuestClanHeadquartersMenu
{
    void open(Player& player)
    {
        openClanHeadquartersMenu(player);
    }
}
