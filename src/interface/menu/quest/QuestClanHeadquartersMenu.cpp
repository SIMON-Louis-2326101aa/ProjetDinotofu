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
#include "world/clan/ClanAlchemistSystem.hpp"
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
            "EXTENSIONS DU QG (PALIERS 1 À 5)",
            "team.clan_hq.roadmap",
            {
                "Paliers structurels 1 à 5 complets : jusqu'à 15 lits et 17 emplacements de modules au Bastion de Clan niveau 5.",
                "Chaque phase exige de vrais prérequis (tableau, lits, ateliers et spécialisation de clan), jamais seulement de l'or.",
                "Tableaux de quêtes niveaux 1 à 4 (contrats jusqu'aux rangs C/B bornés par le rang réel des résidents) et Caisse de missions niveaux 1 à 3.",
                "Bar II personnalisable (4 ambiances), Confort II (fêtes espacées de 11 jours) et Forge II avec mentorat d'un apprenti forgeron.",
                "Nouveaux modules : Atelier d'Alchimie (artisan progressif niv. 1-5), Infirmerie, Bibliothèque arcanique, Salle d'entraînement (reliée aux maîtrises organiques) et Logistique.",
                "Spécialisation globale du clan (dès QG niv. 3) : Compagnie d'Expédition, Guilde Marchande, Cercle d'Artisans ou Ordre de Veille.",
                "Rivalités de clans rares et télégraphiées : prévenues 5 jours avant escalade, résolubles par négociation, défi de contrats ou défense préparée."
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
                screen.addLine("Plafond de restauration de base (Forge niv. " + std::to_string(smith.forgeWorkshopLevel) + ") : ~" + std::to_string(smith.repairCapPercent) + "% de durabilité.");
                screen.addLine("Spécialisation : " + smith.specializationLabel + " | remise clan : " + std::to_string(smith.friendDiscountPercent) + "% sur la main-d'oeuvre"
                    + (smith.apprenticeHired ? (" | Apprenti : " + smith.apprenticeName + ".") : "."));
                screen.addOption(1, "Réparer une arme", "Consomme des matériaux adaptés + paiement. Une spécialisation armes peut améliorer légèrement le plafond.", player.getInventory().getWeaponCount() > 0, "team.clan_hq.blacksmith.weapon");
                screen.addOption(2, "Réparer une armure", "Une spécialisation armures améliore le plafond. Forge II + artisan niv. 3 répare aussi les armures magiques.", player.getInventory().getArmorCount() > 0, "team.clan_hq.blacksmith.armor");
                if (smith.specializationChoiceAvailable)
                    screen.addOption(3, "Choisir sa spécialisation", "Débloqué au niveau artisan 3. Choix permanent pour cet artisan.", true, "team.clan_hq.blacksmith.specialization");
                if (smith.forgeWorkshopLevel >= 2 && !smith.apprenticeHired)
                {
                    std::string appReason;
                    const bool canApp = ClanBlacksmithSystem::canHireApprentice(player, appReason);
                    screen.addOption(4, "Mentorat : recruter un apprenti forgeron", appReason + " Coût : " + Money::formatCopper(ClanBlacksmithSystem::ApprenticeHireCostCopper) + ".", canApp, "team.clan_hq.blacksmith.apprentice");
                }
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
            else if (smith.hired && choice == 4 && smith.forgeWorkshopLevel >= 2 && !smith.apprenticeHired)
            {
                std::string reason;
                ClanBlacksmithSystem::hireApprentice(player, reason);
                MessageScreen::show("MENTORAT DE FORGE", "team.clan_hq.blacksmith.apprentice.result", {reason}, false);
            }
        }
    }

    void openClanAlchemistMenu(Player& player)
    {
        while (true)
        {
            const ClanAlchemistStatus alch = ClanAlchemistSystem::statusFor(player);
            if (!alch.workshopAvailable)
            {
                MessageScreen::show("ALCHIMIE DU CLAN", "team.clan_hq.alchemist.missing", {"Construis d'abord l'atelier d'alchimie du QG."}, false);
                return;
            }

            MenuScreen screen("ATELIER D'ALCHIMIE DU CLAN", "team.clan_hq.alchemist");
            screen.addBackOption("Retour", "team.clan_hq.alchemist.back");
            if (!alch.hired)
            {
                std::string reason;
                const bool canHire = ClanAlchemistSystem::canHire(player, reason);
                screen.addLine("Candidat : " + ClanAlchemistSystem::candidateNameFor(player) + " (niveau artisan 1).");
                screen.addOption(1, "Recruter l'alchimiste du clan", reason + " Coût : " + Money::formatCopper(ClanAlchemistSystem::HireCostCopper) + ".", canHire, "team.clan_hq.alchemist.hire");
            }
            else
            {
                screen.addLine("Alchimiste : " + alch.name + " | Niv. " + std::to_string(alch.skillLevel) + "/" + std::to_string(ClanAlchemistSystem::MaxSkillLevel)
                    + " | XP " + std::to_string(alch.experience) + "/" + std::to_string(alch.nextLevelExperience)
                    + " | Remise clan -" + std::to_string(alch.friendDiscountPercent) + "%.");
                screen.addLine("Spécialisation : " + alch.specializationLabel + ".");
                const ClanAlchemyRecipeKind recipes[4] = {
                    ClanAlchemyRecipeKind::HealingPotion,
                    ClanAlchemyRecipeKind::AntidoteTonic,
                    ClanAlchemyRecipeKind::ManaElixir,
                    ClanAlchemyRecipeKind::GreaterHealingPotion
                };
                for (int i = 0; i < 4; ++i)
                {
                    const ClanAlchemyCraftQuote q = ClanAlchemistSystem::quoteRecipe(player, recipes[i]);
                    screen.addOption(i + 1, q.itemName + " (" + Money::formatCopper(q.costCopper) + " + " + q.materialLabel + " x" + std::to_string(q.materialQuantity) + ")", q.reason, q.valid, "team.clan_hq.alchemist.recipe." + std::to_string(i + 1));
                }
                if (alch.specializationChoiceAvailable)
                {
                    screen.addOption(5, "Choisir sa spécialisation (niv. 3)", "Remèdes de terrain, Toniques de combat ou Raffinage d'extraits.", true, "team.clan_hq.alchemist.spec");
                }
            }

            const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis une action d'alchimie.");
            Console::clear();
            if (choice == 0) return;
            if (!alch.hired && choice == 1)
            {
                std::string reason;
                ClanAlchemistSystem::hire(player, reason);
                MessageScreen::show("ALCHIMISTE DU CLAN", "team.clan_hq.alchemist.hire.result", {reason}, false);
                continue;
            }
            if (alch.hired && choice >= 1 && choice <= 4)
            {
                const ClanAlchemyRecipeKind recipes[4] = {
                    ClanAlchemyRecipeKind::HealingPotion,
                    ClanAlchemyRecipeKind::AntidoteTonic,
                    ClanAlchemyRecipeKind::ManaElixir,
                    ClanAlchemyRecipeKind::GreaterHealingPotion
                };
                ClanAlchemyCraftQuote res;
                std::string reason;
                ClanAlchemistSystem::craftRecipe(player, recipes[choice - 1], res, reason);
                MessageScreen::show("PRÉPARATION D'ALCHIMIE", "team.clan_hq.alchemist.craft.result", {reason}, false);
            }
            else if (alch.hired && choice == 5 && alch.specializationChoiceAvailable)
            {
                MenuScreen specScreen("SPÉCIALISATION ALCHIMISTE", "team.clan_hq.alchemist.spec.pick");
                specScreen.addBackOption("Retour", "team.clan_hq.alchemist.spec.back");
                specScreen.addOption(1, "Remèdes de terrain", ClanAlchemistSystem::specializationLabel(ClanAlchemistSpecialization::FieldRemedies), true, "team.clan_hq.alchemist.spec.1");
                specScreen.addOption(2, "Toniques de combat", ClanAlchemistSystem::specializationLabel(ClanAlchemistSpecialization::CombatTonics), true, "team.clan_hq.alchemist.spec.2");
                specScreen.addOption(3, "Raffinage d'extraits", ClanAlchemistSystem::specializationLabel(ClanAlchemistSpecialization::ExtractRefining), true, "team.clan_hq.alchemist.spec.3");
                const int sp = TerminalInterface::askMenuChoiceFromOptions(specScreen, "Choisis une spécialisation.");
                Console::clear();
                if (sp >= 1 && sp <= 3)
                {
                    const ClanAlchemistSpecialization specs[3] = {
                        ClanAlchemistSpecialization::FieldRemedies,
                        ClanAlchemistSpecialization::CombatTonics,
                        ClanAlchemistSpecialization::ExtractRefining
                    };
                    std::string reason;
                    ClanAlchemistSystem::chooseSpecialization(player, specs[sp - 1], reason);
                    MessageScreen::show("SPÉCIALISATION ALCHIMISTE", "team.clan_hq.alchemist.spec.done", {reason}, false);
                }
            }
        }
    }

    void openClanSpecializationAndBarThemeMenu(Player& player)
    {
        const ClanHeadquartersStatus st = ClanHeadquartersSystem::statusFor(player);
        MenuScreen screen("IDENTITÉ DU CLAN & BAR II", "team.clan_hq.identity");
        screen.addLine("Spécialisation globale : " + ClanHeadquartersSystem::clanSpecializationLabel(st.clanSpecialization) + ".");
        screen.addLine(ClanHeadquartersSystem::clanSpecializationSummary(st.clanSpecialization));
        if (st.commonRoomBarLevel >= 2)
        {
            screen.addLine("Ambiance du Bar II : " + ClanHeadquartersSystem::barThemeLabel(st.barTheme) + ".");
        }
        screen.addBackOption("Retour", "team.clan_hq.identity.back");
        std::string specReason;
        const bool canSpec = ClanHeadquartersSystem::canChooseClanSpecialization(player, specReason);
        screen.addOption(1, "Compagnie d'Expédition", ClanHeadquartersSystem::clanSpecializationSummary(ClanSpecialization::ExpeditionCompany), canSpec, "team.clan_hq.spec.expedition");
        screen.addOption(2, "Guilde Marchande", ClanHeadquartersSystem::clanSpecializationSummary(ClanSpecialization::MerchantGuild), canSpec, "team.clan_hq.spec.merchant");
        screen.addOption(3, "Cercle d'Artisans", ClanHeadquartersSystem::clanSpecializationSummary(ClanSpecialization::ArtisanCircle), canSpec, "team.clan_hq.spec.artisan");
        screen.addOption(4, "Ordre de Veille", ClanHeadquartersSystem::clanSpecializationSummary(ClanSpecialization::WatchOrder), canSpec, "team.clan_hq.spec.watch");
        if (st.commonRoomBarLevel >= 2)
        {
            screen.addOption(5, "Bar II : Taverne chaleureuse", "Personnaliser l'ambiance du Bar II.", true, "team.clan_hq.bar.theme.1");
            screen.addOption(6, "Bar II : Comptoir tactique", "Personnaliser l'ambiance du Bar II.", true, "team.clan_hq.bar.theme.2");
            screen.addOption(7, "Bar II : Cercle d'artisans", "Personnaliser l'ambiance du Bar II.", true, "team.clan_hq.bar.theme.3");
            screen.addOption(8, "Bar II : Refuge discret", "Personnaliser l'ambiance du Bar II.", true, "team.clan_hq.bar.theme.4");
        }
        const int c = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis une orientation.");
        Console::clear();
        std::string reason;
        if (c >= 1 && c <= 4)
        {
            const ClanSpecialization specs[4] = {
                ClanSpecialization::ExpeditionCompany,
                ClanSpecialization::MerchantGuild,
                ClanSpecialization::ArtisanCircle,
                ClanSpecialization::WatchOrder
            };
            ClanHeadquartersSystem::chooseClanSpecialization(player, specs[c - 1], reason);
            MessageScreen::show("SPÉCIALISATION DU CLAN", "team.clan_hq.spec.result", {reason}, false);
        }
        else if (c >= 5 && c <= 8)
        {
            const ClanBarTheme themes[4] = {
                ClanBarTheme::WarmTavern,
                ClanBarTheme::TacticalCounter,
                ClanBarTheme::ArtisanLounge,
                ClanBarTheme::QuietRefuge
            };
            ClanHeadquartersSystem::setBarTheme(player, themes[c - 5], reason);
            MessageScreen::show("BAR II PERSONNALISÉ", "team.clan_hq.bar.theme.result", {reason}, false);
        }
    }

    void openTrainingHallMenu(Player& player)
    {
        MenuScreen screen("SALLE D'ENTRAÎNEMENT DU CLAN", "team.clan_hq.training");
        screen.addLine("1 séance par jour (" + Money::formatCopper(ClanHeadquartersSystem::TrainingHallDrillCostCopper) + ") : fait progresser tes maîtrises organiques et l'entraînement mêlée des mages.");
        screen.addBackOption("Retour", "team.clan_hq.training.back");
        screen.addOption(1, "Atelier Esquive acrobatique", "Progresse sur l'esquive agile (CA d'esquive + fuite).", true, "team.clan_hq.training.evasion");
        screen.addOption(2, "Atelier Tir instinctif", "Progresse sur la précision et les points faibles à distance.", true, "team.clan_hq.training.aim");
        screen.addOption(3, "Atelier Endurance de terrain", "Progresse sur la résistance aux chocs physiques.", true, "team.clan_hq.training.grit");
        screen.addOption(4, "Atelier Parade réflexe", "Progresse sur la lecture de garde et la parade en posture défensive.", true, "team.clan_hq.training.parry");
        screen.addOption(5, "Former une spécialité de recrue résidente (" + Money::formatCopper(ClanHeadquartersSystem::RecruitSpecialtyTrainingCostCopper) + ")", "Éclaireur, Porteur ou Brise-garde pour un résident du QG.", !ClanHeadquartersSystem::residentRecruitNames(player).empty(), "team.clan_hq.training.recruit_spec");
        const int c = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis un exercice.");
        Console::clear();
        if (c == 5)
        {
            const std::vector<std::string> residents = ClanHeadquartersSystem::residentRecruitNames(player);
            if (residents.empty()) return;
            MenuScreen recScreen("SPÉCIALITÉ DE RECRUE", "team.clan_hq.training.recruit_pick");
            recScreen.addBackOption("Retour", "team.clan_hq.training.recruit_back");
            for (std::size_t i = 0; i < residents.size(); ++i)
            {
                const ClanRecruitFieldSpecialty cur = ClanHeadquartersSystem::residentSpecialtyFor(player, residents[i]);
                recScreen.addOption(static_cast<int>(i + 1), residents[i], "Spécialité actuelle : " + ClanHeadquartersSystem::recruitSpecialtyLabel(cur) + ".", true, "team.clan_hq.training.recruit." + std::to_string(i + 1));
            }
            const int rPick = TerminalInterface::askMenuChoiceFromOptions(recScreen, "Choisis une recrue.");
            Console::clear();
            if (rPick <= 0 || rPick > static_cast<int>(residents.size())) return;
            MenuScreen spScreen("CHOISIR LA SPÉCIALITÉ", "team.clan_hq.training.spec_pick");
            spScreen.addBackOption("Retour", "team.clan_hq.training.spec_back");
            spScreen.addOption(1, "Éclaireur", ClanHeadquartersSystem::recruitSpecialtyLabel(ClanRecruitFieldSpecialty::Scout), true, "team.clan_hq.training.sp.1");
            spScreen.addOption(2, "Porteur logistique", ClanHeadquartersSystem::recruitSpecialtyLabel(ClanRecruitFieldSpecialty::Porter), true, "team.clan_hq.training.sp.2");
            spScreen.addOption(3, "Brise-garde", ClanHeadquartersSystem::recruitSpecialtyLabel(ClanRecruitFieldSpecialty::GuardBreaker), true, "team.clan_hq.training.sp.3");
            const int spPick = TerminalInterface::askMenuChoiceFromOptions(spScreen, "Choisis une spécialité.");
            Console::clear();
            if (spPick < 1 || spPick > 3) return;
            const ClanRecruitFieldSpecialty specs[3] = {
                ClanRecruitFieldSpecialty::Scout,
                ClanRecruitFieldSpecialty::Porter,
                ClanRecruitFieldSpecialty::GuardBreaker
            };
            std::string reason;
            ClanHeadquartersSystem::trainResidentSpecialty(player, residents[static_cast<std::size_t>(rPick - 1)], specs[spPick - 1], reason);
            MessageScreen::show("FORMATION DE RECRUE", "team.clan_hq.training.recruit_done", {reason}, false);
            return;
        }
        if (c < 1 || c > 4) return;
        const ActionMasteryKind kinds[4] = {
            ActionMasteryKind::AcrobaticEvasion,
            ActionMasteryKind::InstinctiveAim,
            ActionMasteryKind::BattlefieldGrit,
            ActionMasteryKind::ReflexParry
        };
        std::vector<std::string> lines;
        std::string reason;
        if (!ClanHeadquartersSystem::useTrainingHallSession(player, kinds[c - 1], lines, reason))
        {
            lines.push_back(reason);
        }
        MessageScreen::show("ENTRAÎNEMENT DU CLAN", "team.clan_hq.training.result", lines, false);
    }

    void openRivalryMenu(Player& player)
    {
        const ClanRivalryStatus r = ClanHeadquartersSystem::rivalryStatusFor(player);
        if (r.stage == ClanRivalryStage::None)
        {
            MessageScreen::show("RIVALITÉS DE CLANS", "team.clan_hq.rivalry.none", {"Aucune tension rivale active actuellement. Les rivalités restent rares et toujours prévenues à l'avance."}, false);
            return;
        }
        MenuScreen screen("RIVALITÉ DE CLAN", "team.clan_hq.rivalry");
        screen.addLine("Clan rival : " + r.rivalClanName + " | Cause : " + r.causeSummary + ".");
        screen.addLine(r.stage == ClanRivalryStage::TelegraphedWarning
            ? ("Phase d'avertissement télégraphié (escalade prévue vers le jour " + std::to_string(r.escalationDay) + ").")
            : "Tension ouverte : il est temps de régler l'affaire proprement.");
        screen.addBackOption("Retour", "team.clan_hq.rivalry.back");
        screen.addOption(1, "Négocier un accord territorial", "Appuyé par ton Charisme, la réputation de clan et le Bar II.", true, "team.clan_hq.rivalry.negotiate");
        screen.addOption(2, "Relever un défi de contrats", "Appuyé par ton tableau de quêtes, tes résidents et la Compagnie d'Expédition.", true, "team.clan_hq.rivalry.contest");
        screen.addOption(3, "Tenir une défense préparée", "Appuyé par le niveau du QG, ton niveau, tes résidents et l'Ordre de Veille.", true, "team.clan_hq.rivalry.defense");
        const int c = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis une réponse.");
        Console::clear();
        if (c < 1 || c > 3) return;
        const ClanRivalryResolutionKind kinds[3] = {
            ClanRivalryResolutionKind::Negotiate,
            ClanRivalryResolutionKind::ContractContest,
            ClanRivalryResolutionKind::PreparedDefense
        };
        std::vector<std::string> lines;
        std::string reason;
        ClanHeadquartersSystem::resolveRivalry(player, kinds[c - 1], lines, reason);
        MessageScreen::show("ISSUE DE LA RIVALITÉ", "team.clan_hq.rivalry.result", lines, false);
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
                screen.addOption(3, "Améliorer le tableau de quêtes (niv. " + std::to_string(std::min(4, status.questBoardLevel + 1)) + ")", boardReason, canBoard, "team.clan_hq.upgrades.board");

                std::string chestReason;
                const bool canChest = ClanHeadquartersSystem::canStartUpgrade(player, ClanHeadquartersUpgradeKind::MissionChest, chestReason);
                screen.addOption(4, "Caisse de missions (niv. " + std::to_string(std::min(3, status.missionChestLevel + 1)) + ")", chestReason, canChest, "team.clan_hq.upgrades.mission_chest");

                std::string barReason;
                const bool canBar = ClanHeadquartersSystem::canStartUpgrade(player, ClanHeadquartersUpgradeKind::CommonRoomBar, barReason);
                screen.addOption(5, "Bar / salle commune (niv. " + std::to_string(std::min(2, status.commonRoomBarLevel + 1)) + ")", barReason, canBar, "team.clan_hq.upgrades.common_room_bar");

                std::string comfortReason;
                const bool canComfort = ClanHeadquartersSystem::canStartUpgrade(player, ClanHeadquartersUpgradeKind::ComfortDecor, comfortReason);
                screen.addOption(6, "Confort & décoration (niv. " + std::to_string(std::min(2, status.comfortDecorLevel + 1)) + ")", comfortReason, canComfort, "team.clan_hq.upgrades.comfort_decor");

                std::string forgeReason;
                const bool canForge = ClanHeadquartersSystem::canStartUpgrade(player, ClanHeadquartersUpgradeKind::ForgeWorkshop, forgeReason);
                screen.addOption(7, "Atelier de forge (niv. " + std::to_string(std::min(2, status.forgeWorkshopLevel + 1)) + ")", forgeReason, canForge, "team.clan_hq.upgrades.forge_workshop");

                std::string alchReason;
                const bool canAlch = ClanHeadquartersSystem::canStartUpgrade(player, ClanHeadquartersUpgradeKind::AlchemyWorkshop, alchReason);
                screen.addOption(8, "Construire l'atelier d'alchimie", alchReason, canAlch, "team.clan_hq.upgrades.alchemy");

                std::string infReason;
                const bool canInf = ClanHeadquartersSystem::canStartUpgrade(player, ClanHeadquartersUpgradeKind::InfirmaryModule, infReason);
                screen.addOption(9, "Construire l'infirmerie du clan", infReason, canInf, "team.clan_hq.upgrades.infirmary");

                std::string libReason;
                const bool canLib = ClanHeadquartersSystem::canStartUpgrade(player, ClanHeadquartersUpgradeKind::ArcaneLibrary, libReason);
                screen.addOption(10, "Construire la bibliothèque arcanique", libReason, canLib, "team.clan_hq.upgrades.library");

                std::string trReason;
                const bool canTr = ClanHeadquartersSystem::canStartUpgrade(player, ClanHeadquartersUpgradeKind::TrainingHall, trReason);
                screen.addOption(11, "Construire la salle d'entraînement", trReason, canTr, "team.clan_hq.upgrades.training");

                std::string logReason;
                const bool canLog = ClanHeadquartersSystem::canStartUpgrade(player, ClanHeadquartersUpgradeKind::LogisticsDepot, logReason);
                screen.addOption(12, "Construire la logistique & entrepôt", logReason, canLog, "team.clan_hq.upgrades.logistics");

                screen.addLine("Le confort / la décoration améliore des pièces existantes : il ne consomme PAS un emplacement d'atelier.");
                if (status.buildingLevel == 1)
                    screen.addLine("Phase suivante : QG niveau 2 -> " + std::to_string(ClanHeadquartersSystem::BuildingLevel2MaxBeds) + " lits / " + std::to_string(ClanHeadquartersSystem::BuildingLevel2ModuleCapacity) + " modules.");
                else if (status.buildingLevel == 2)
                    screen.addLine("Phase suivante : QG niveau 3 -> " + std::to_string(ClanHeadquartersSystem::BuildingLevel3MaxBeds) + " lits / " + std::to_string(ClanHeadquartersSystem::BuildingLevel3ModuleCapacity) + " modules. Prérequis : tableau II + 2 modules + 3 lits.");
                else if (status.buildingLevel == 3)
                    screen.addLine("Phase suivante : QG niveau 4 -> " + std::to_string(ClanHeadquartersSystem::BuildingLevel4MaxBeds) + " lits / " + std::to_string(ClanHeadquartersSystem::BuildingLevel4ModuleCapacity) + " modules. Prérequis : tableau III + 5 lits + forge + 4 modules.");
                else if (status.buildingLevel == 4)
                    screen.addLine("Phase finale : Bastion niveau 5 -> " + std::to_string(ClanHeadquartersSystem::BuildingLevel5MaxBeds) + " lits / " + std::to_string(ClanHeadquartersSystem::BuildingLevel5ModuleCapacity) + " modules. Prérequis : tableau IV + 8 lits + Bar II + Confort II + alchimie + 6 modules + spécialisation de clan.");
                else
                    screen.addLine("Bastion de Clan niveau 5 atteint : capacité structurelle maximale débloquée.");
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
            else if (choice == 8) kind = ClanHeadquartersUpgradeKind::AlchemyWorkshop;
            else if (choice == 9) kind = ClanHeadquartersUpgradeKind::InfirmaryModule;
            else if (choice == 10) kind = ClanHeadquartersUpgradeKind::ArcaneLibrary;
            else if (choice == 11) kind = ClanHeadquartersUpgradeKind::TrainingHall;
            else if (choice == 12) kind = ClanHeadquartersUpgradeKind::LogisticsDepot;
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

            std::string rivalryNotice;
            if (ClanHeadquartersSystem::maybeTelegraphRivalry(player, rivalryNotice))
            {
                MessageScreen::show("TENSION DE CLAN TÉLÉGRAPHIÉE", "team.clan_hq.rivalry.telegraph", {rivalryNotice}, false);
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
                    screen.addOption(9, "Atelier de forge du clan", "Recruter/gérer le forgeron, mentorat d'apprenti et réparations réelles.", true, "team.clan_hq.blacksmith");
                }
                if (status.alchemyWorkshopLevel > 0)
                {
                    screen.addOption(10, "Atelier d'alchimie du clan", "Recruter/gérer l'alchimiste et préparer potions, antidotes et élixirs.", true, "team.clan_hq.alchemist");
                }
                if (status.infirmaryLevel > 0)
                {
                    screen.addOption(11, "Infirmerie du clan", "Soins médicaux quotidiens (" + Money::formatCopper(ClanHeadquartersSystem::InfirmaryCareCostCopper) + "), sans effacer les cicatrices permanentes.", true, "team.clan_hq.infirmary");
                }
                if (status.arcaneLibraryLevel > 0)
                {
                    screen.addOption(12, "Bibliothèque arcanique", "Séance d'étude quotidienne (progresse sur Œil du détail et Focalisation arcanique).", true, "team.clan_hq.library");
                }
                if (status.trainingHallLevel > 0)
                {
                    screen.addOption(13, "Salle d'entraînement du clan", "Exercices martiaux quotidiens pour tes maîtrises organiques et l'entraînement mêlée des mages.", true, "team.clan_hq.training");
                }
                if (status.logisticsDepotLevel > 0)
                {
                    screen.addOption(14, "Logistique : rations & convois inter-villes", "Acheter des rations à prix de clan ou envoyer un convoi vers une autre ville (risque réel).", true, "team.clan_hq.logistics");
                }
                if (status.buildingLevel >= 3)
                {
                    screen.addOption(15, "Identité de clan & Bar II", "Spécialisation globale : " + ClanHeadquartersSystem::clanSpecializationLabel(status.clanSpecialization) + ".", true, "team.clan_hq.identity");
                    const ClanRivalryStatus riv = ClanHeadquartersSystem::rivalryStatusFor(player);
                    screen.addOption(16, riv.stage != ClanRivalryStage::None ? ("Rivalité active : " + riv.rivalClanName) : "Rivalités de clans", "Consulter ou régler les tensions rares avec les autres clans.", true, "team.clan_hq.rivalry");
                }
                screen.addOption(17, "Vie quotidienne & moments au QG", "Discuter avec les résidents, faire le tour des ateliers, lire les anecdotes du tableau ou passer la soirée au bastion.", true, "team.clan_hq.daily_life");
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
            if (choice == 10 && status.built && status.alchemyWorkshopLevel > 0)
            {
                openClanAlchemistMenu(player);
                continue;
            }
            if (choice == 11 && status.built && status.infirmaryLevel > 0)
            {
                int healed = 0;
                long long paid = 0;
                std::string reason;
                ClanHeadquartersSystem::useInfirmaryCare(player, healed, paid, reason);
                MessageScreen::show("INFIRMERIE DU CLAN", "team.clan_hq.infirmary.result", {reason}, false);
                continue;
            }
            if (choice == 12 && status.built && status.arcaneLibraryLevel > 0)
            {
                std::vector<std::string> lines;
                std::string reason;
                if (!ClanHeadquartersSystem::useArcaneLibraryStudy(player, lines, reason)) lines.push_back(reason);
                MessageScreen::show("BIBLIOTHÈQUE ARCANIQUE", "team.clan_hq.library.result", lines, false);
                continue;
            }
            if (choice == 13 && status.built && status.trainingHallLevel > 0)
            {
                openTrainingHallMenu(player);
                continue;
            }
            if (choice == 14 && status.built && status.logisticsDepotLevel > 0)
            {
                MenuScreen logScreen("LOGISTIQUE & CONVOIS DU CLAN", "team.clan_hq.logistics.hub");
                logScreen.addBackOption("Retour", "team.clan_hq.logistics.back");
                logScreen.addOption(1, "Acheter 3 rations de survie (tarif clan)", "Approvisionnement rapide pour les expéditions.", true, "team.clan_hq.logistics.rations");
                logScreen.addOption(2, "Envoyer un convoi inter-villes (" + Money::formatCopper(ClanHeadquartersSystem::IntercityConvoyCargoCostCopper) + ")", "Escorté par tes résidents (délai 5 jours, risque d'incident de route réel).", true, "team.clan_hq.logistics.convoy");
                const int lc = TerminalInterface::askMenuChoiceFromOptions(logScreen, "Choisis une opération logistique.");
                Console::clear();
                if (lc == 1)
                {
                    long long paid = 0;
                    std::string reason;
                    ClanHeadquartersSystem::buyLogisticsRations(player, 3, paid, reason);
                    MessageScreen::show("LOGISTIQUE DU CLAN", "team.clan_hq.logistics.result", {reason}, false);
                }
                else if (lc == 2)
                {
                    MenuScreen destScreen("DESTINATION DU CONVOI", "team.clan_hq.logistics.dest");
                    destScreen.addBackOption("Retour", "team.clan_hq.logistics.dest.back");
                    std::vector<std::string> cityIds;
                    int idx = 1;
                    for (const City& city : City::getCatalog())
                    {
                        if (city.getId() == status.cityId) continue;
                        cityIds.push_back(city.getId());
                        destScreen.addOption(idx++, city.getName(), "Envoyer un convoi de clan vers " + city.getName() + ".", true, "team.clan_hq.logistics.dest." + city.getId());
                    }
                    const int dc = TerminalInterface::askMenuChoiceFromOptions(destScreen, "Choisis une ville.");
                    Console::clear();
                    if (dc >= 1 && dc <= static_cast<int>(cityIds.size()))
                    {
                        ClanConvoyReport report;
                        std::string reason;
                        if (!ClanHeadquartersSystem::dispatchIntercityConvoy(player, cityIds[static_cast<std::size_t>(dc - 1)], report, reason))
                        {
                            report.lines.push_back(reason);
                        }
                        MessageScreen::show("CONVOI INTER-VILLES", "team.clan_hq.logistics.convoy.result", report.lines, false);
                    }
                }
                continue;
            }
            if (choice == 15 && status.built && status.buildingLevel >= 3)
            {
                openClanSpecializationAndBarThemeMenu(player);
                continue;
            }
            if (choice == 16 && status.built && status.buildingLevel >= 3)
            {
                openRivalryMenu(player);
                continue;
            }
            if (choice == 17 && status.built)
            {
                MenuScreen lifeScreen("VIE QUOTIDIENNE DU QG", "team.clan_hq.daily_life.menu");
                lifeScreen.addLine("Prends un moment pour profiter de l'ambiance de ton bastion (100 % facultatif).");
                lifeScreen.addBackOption("Retour", "team.clan_hq.daily_life.back");
                lifeScreen.addOption(1, "Discuter avec les résidents du QG", "Prendre des nouvelles des recrues présentes et de leurs missions.", true, "team.clan_hq.daily_life.residents");
                lifeScreen.addOption(2, "Faire le tour des ateliers et salles", "Observer la forge, l'alchimie, l'infirmerie, la bibliothèque et le dépôt.", true, "team.clan_hq.daily_life.workshops");
                lifeScreen.addOption(3, "Lire les petits mots du tableau du QG", "Anecdotes, paris amicaux et notes drôles laissées par le clan.", true, "team.clan_hq.daily_life.notes");
                lifeScreen.addOption(4, "Soirée calme dans la salle commune", "Ambiance chaleureuse au coin du feu ou du bar thématique.", true, "team.clan_hq.daily_life.evening");
                const int lc = TerminalInterface::askMenuChoiceFromOptions(lifeScreen, "Choix invalide.");
                Console::clear();
                if (lc >= 1 && lc <= 4)
                {
                    ClanHqLifeActivity act = ClanHqLifeActivity::ChatWithResidents;
                    if (lc == 2) act = ClanHqLifeActivity::TourWorkshops;
                    else if (lc == 3) act = ClanHqLifeActivity::CheckNoticeBoardAnecdotes;
                    else if (lc == 4) act = ClanHqLifeActivity::EveningCampfireRound;
                    std::vector<std::string> lines;
                    std::string reason;
                    if (!ClanHeadquartersSystem::shareHqDailyLife(player, act, lines, reason)) lines.push_back(reason);
                    MessageScreen::show("VIE AU QG", "team.clan_hq.daily_life.done", lines, false);
                }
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
