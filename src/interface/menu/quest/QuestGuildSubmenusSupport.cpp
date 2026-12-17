// EN: QuestGuildSubmenusSupport.cpp implements Hestia guild preparation and bounty/crime guild submenus.
// FR: QuestGuildSubmenusSupport.cpp implémente la préparation d'Hestia à la guilde et les sous-menus de primes et crimes locaux.

#include "interface/menu/quest/QuestGuildSubmenusSupport.hpp"
#include "interface/menu/quest/QuestWorldMenuSupport.hpp"
#include "interface/menu/common/MessageScreen.hpp"
#include "interface/menu/common/PagedMenu.hpp"
#include "interface/TerminalInterface.hpp"
#include "interface/model/MenuScreen.hpp"
#include "core/Console.hpp"
#include "story/HestiaArcSystem.hpp"
#include "story/HestiaCompanionSystem.hpp"
#include "world/bounty/BountyAftermathSystem.hpp"
#include "world/bounty/BountyCustodySystem.hpp"
#include "world/crime/CrimeLocalImpactSystem.hpp"
#include "world/crime/CrimeLocalOpportunitySystem.hpp"
#include "world/crime/CrimeLocalStabilizationSystem.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace QuestGuildSubmenusSupport
{
    using QuestWorldMenuSupport::currentCityName;

    bool hestiaCanBePreparedAtGuild(const Player& player)
    {
        const PlayerHestiaStoryState& h = player.getHestiaStoryState();
        return h.rescued && h.materialized && (h.residence == "guild_diane" || h.residence == "active_party");
    }

    void chooseHestiaClassAtGuild(Player& player)
    {
        const std::vector<std::string> choices = HestiaCompanionSystem::classChoices();
        constexpr std::size_t perPage = 10;
        std::size_t page = 0;
        while (!choices.empty())
        {
            const std::size_t pages = PagedMenu::pageCount(choices.size(), perPage);
            if (page >= pages) page = pages - 1;
            const std::size_t first = PagedMenu::firstIndex(page, perPage);
            const std::size_t last = PagedMenu::lastIndexExclusive(choices.size(), page, perPage);
            MenuScreen screen("CLASSE D'HESTIA", "quest.guild.hestia.class");
            screen.addLine("Tu choisis ce qu'elle essaie d'apprendre. Aucune classe recommandée n'est révélée automatiquement.");
            screen.addLine(PagedMenu::pageInfoText(page, pages, choices.size()));
            screen.addBackOption("Retour", "quest.guild.hestia.class.back");
            for (std::size_t i = first; i < last; ++i)
                screen.addOption(static_cast<int>(i - first + 1), choices[i], "Essayer cette classe avec Hestia.", true, "quest.guild.hestia.class." + std::to_string(i));
            PagedMenu::addNavigationOptions(screen, page, pages);
            const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choix invalide.");
            Console::clear();
            if (choice == 0) return;
            if (choice == 98 && page > 0) { --page; continue; }
            if (choice == 99 && page + 1 < pages) { ++page; continue; }
            const int visible = static_cast<int>(last - first);
            if (choice >= 1 && choice <= visible)
            {
                const std::string selected = choices[first + static_cast<std::size_t>(choice - 1)];
                if (HestiaCompanionSystem::chooseClass(player, selected))
                    MessageScreen::show("HESTIA", "quest.guild.hestia.class.done", {"Classe actuelle choisie : " + selected + ".", "Ce choix décrit son entraînement actuel, pas une vérité cachée sur ses aptitudes."}, false);
                return;
            }
        }
    }

    void chooseHestiaWeaponStyleAtGuild(Player& player)
    {
        const std::vector<std::string> choices = HestiaCompanionSystem::weaponStyleChoices();
        MenuScreen screen("ARME D'ENTRAÎNEMENT D'HESTIA", "quest.guild.hestia.weapon");
        screen.addLine("Aucune option n'est présentée comme optimale. Il faut observer ce qui lui convient réellement.");
        screen.addBackOption("Retour", "quest.guild.hestia.weapon.back");
        for (std::size_t i = 0; i < choices.size(); ++i)
            screen.addOption(static_cast<int>(i + 1), choices[i], "Lui faire pratiquer ce style d'arme.", true, "quest.guild.hestia.weapon." + std::to_string(i));
        const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choix invalide.");
        Console::clear();
        if (choice > 0 && choice <= static_cast<int>(choices.size()))
            HestiaCompanionSystem::chooseWeaponStyle(player, choices[static_cast<std::size_t>(choice - 1)]);
    }

    void chooseHestiaArmorStyleAtGuild(Player& player)
    {
        const std::vector<std::string> choices = HestiaCompanionSystem::armorStyleChoices();
        MenuScreen screen("PROTECTION D'HESTIA", "quest.guild.hestia.armor");
        screen.addBackOption("Retour", "quest.guild.hestia.armor.back");
        for (std::size_t i = 0; i < choices.size(); ++i)
            screen.addOption(static_cast<int>(i + 1), choices[i], "Lui faire essayer ce niveau de protection.", true, "quest.guild.hestia.armor." + std::to_string(i));
        const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choix invalide.");
        Console::clear();
        if (choice > 0 && choice <= static_cast<int>(choices.size()))
            HestiaCompanionSystem::chooseArmorStyle(player, choices[static_cast<std::size_t>(choice - 1)]);
    }

    void openHestiaPreparationAtGuild(Player& player)
    {
        if (!hestiaCanBePreparedAtGuild(player)) return;
        while (hestiaCanBePreparedAtGuild(player))
        {
            MenuScreen screen("HESTIA — APPRENTISSAGE", "quest.guild.hestia.preparation");
            for (const std::string& line : HestiaCompanionSystem::statusLines(player)) screen.addLine(line);
            screen.addBackOption("Retour", "quest.guild.hestia.preparation.back");
            screen.addOption(1, "Choisir sa classe actuelle", "Définit la voie qu'elle essaie d'apprendre, sans conseil automatique.", true, "quest.guild.hestia.preparation.class");
            screen.addOption(2, "Choisir son style d'arme", "Changer ce qu'elle essaie de manier.", true, "quest.guild.hestia.preparation.weapon");
            screen.addOption(3, "Choisir sa protection", "Changer le type de protection qu'elle essaie de porter.", true, "quest.guild.hestia.preparation.armor");
            screen.addOption(4, "Faire une séance d'apprentissage", "Prend une unité de temps. Elle progresse surtout par essais, erreurs et accompagnement.", true, "quest.guild.hestia.preparation.practice");
            const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choix invalide.");
            Console::clear();
            if (choice == 0) return;
            if (choice == 1) chooseHestiaClassAtGuild(player);
            else if (choice == 2) chooseHestiaWeaponStyleAtGuild(player);
            else if (choice == 3) chooseHestiaArmorStyleAtGuild(player);
            else if (choice == 4)
            {
                if (HestiaCompanionSystem::practice(player))
                {
                    player.advanceWorldDayUnits(1);
                    MessageScreen::show("APPRENTISSAGE", "quest.guild.hestia.preparation.practice.done", {"Hestia s'entraîne réellement pendant un moment.", "Rien ne garantit que la voie choisie soit celle où elle progressera le mieux."}, false);
                }
            }
        }
    }

    void openBountyCustodyMenu(Player& player)
    {
        while (true)
        {
            const std::vector<BountyCustodyEntry> entries = BountyCustodySystem::pending(player);
            if (entries.empty())
            {
                MessageScreen::show(
                    "ENTRETIENS DE GARDE",
                    "quest.guild.bounty_custody.empty",
                    {"Aucune cible capturée n'attend d'entretien facultatif."},
                    false);
                return;
            }

            MenuScreen screen("ENTRETIENS DE GARDE", "quest.guild.bounty_custody");
            screen.addLine("Une capture vivante peut laisser un dernier entretien facultatif. Les déclarations obtenues restent des témoignages à recouper.");
            screen.addLine("Aucun entretien ne révèle automatiquement un contact criminel que tu n'as jamais découvert.");
            screen.addBackOption("Retour", "quest.guild.bounty_custody.back");
            const std::size_t shown = std::min<std::size_t>(entries.size(), 9);
            for (std::size_t i = 0; i < shown; ++i)
            {
                const BountyCustodyEntry& entry = entries[i];
                screen.addOption(
                    static_cast<int>(i + 1),
                    entry.targetName,
                    "Capture : " + entry.resolutionId + " | jour " + std::to_string(entry.captureDay),
                    true,
                    "quest.guild.bounty_custody.entry." + std::to_string(i));
            }

            const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis une cible capturée.");
            Console::clear();
            if (choice == 0) return;
            if (choice < 1 || choice > static_cast<int>(shown)) continue;

            const BountyCustodyEntry entry = entries[static_cast<std::size_t>(choice - 1)];
            MenuScreen detail("ENTRETIEN — " + entry.targetName, "quest.guild.bounty_custody.detail");
            for (const std::string& line : entry.lines) detail.addLine(line);
            detail.addLine("Tempérament observé : " + entry.temperament + ".");
            detail.addBackOption("Reporter l'entretien", "quest.guild.bounty_custody.detail.back");
            const std::vector<BountyCustodyOption> choices = BountyCustodySystem::options(entry);
            for (std::size_t i = 0; i < choices.size(); ++i)
            {
                detail.addOption(
                    static_cast<int>(i + 1),
                    choices[i].label,
                    choices[i].hint,
                    true,
                    "quest.guild.bounty_custody.choice." + std::to_string(i));
            }
            const int action = TerminalInterface::askMenuChoiceFromOptions(detail, "Choisis une approche.");
            Console::clear();
            if (action == 0) continue;
            if (action < 1 || action > static_cast<int>(choices.size())) continue;

            const BountyCustodyResult result = BountyCustodySystem::resolve(
                player, entry.eventId, choices[static_cast<std::size_t>(action - 1)].approach);
            MessageScreen::show(
                result.resolved ? "ENTRETIEN TERMINÉ" : "ENTRETIEN INCHANGÉ",
                "quest.guild.bounty_custody.result",
                result.lines.empty() ? std::vector<std::string>{"Aucun nouvel élément exploitable."} : result.lines,
                false);
        }
    }

    void openCrimeLocalOpportunitiesMenu(Player& player)
    {
        while (true)
        {
            const std::vector<CrimeLocalOpportunityEntry> entries = CrimeLocalOpportunitySystem::pending(player, player.getCurrentCityId());
            if (entries.empty())
            {
                MessageScreen::show(
                    "SUIVIS LOCAUX",
                    "quest.guild.crime_local.empty",
                    {"Aucune conséquence criminelle locale ne demande de petit suivi pour le moment."},
                    false);
                return;
            }

            MenuScreen screen("SUIVIS LOCAUX", "quest.guild.crime_local");
            screen.addLine("Ces demandes existent parce qu'une perturbation réellement observée a laissé un travail local à faire.");
            screen.addLine("Elles restent modestes : une arrestation ne transforme pas automatiquement la ville en zone de guerre.");
            for (const std::string& line : CrimeLocalImpactSystem::informationLines(player, player.getCurrentCityId()))
                screen.addLine(line);
            screen.addBackOption("Retour", "quest.guild.crime_local.back");

            const std::size_t shown = std::min<std::size_t>(entries.size(), 9);
            for (std::size_t i = 0; i < shown; ++i)
            {
                const CrimeLocalOpportunityEntry& entry = entries[i];
                screen.addOption(
                    static_cast<int>(i + 1),
                    entry.title,
                    "Suite locale du jour " + std::to_string(entry.eventDay) + " | récompense modeste",
                    true,
                    "quest.guild.crime_local.entry." + std::to_string(i));
            }

            const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis un suivi local.");
            Console::clear();
            if (choice == 0) return;
            if (choice < 1 || choice > static_cast<int>(shown)) continue;

            const CrimeLocalOpportunityEntry entry = entries[static_cast<std::size_t>(choice - 1)];
            MenuScreen detail("SUIVI LOCAL — " + entry.title, "quest.guild.crime_local.detail");
            for (const std::string& line : entry.lines) detail.addLine(line);
            detail.addLine("Objectif proposé : " + entry.objective);
            detail.addBackOption("Laisser le dossier", "quest.guild.crime_local.detail.back");
            detail.addOption(1, "Accepter ce petit contrat", "Ajoute un service de guilde court, avec une récompense volontairement limitée.", true, "quest.guild.crime_local.accept");
            const int action = TerminalInterface::askMenuChoiceFromOptions(detail, "Choix invalide.");
            Console::clear();
            if (action != 1) continue;

            const CrimeLocalOpportunityAcceptResult accepted = CrimeLocalOpportunitySystem::accept(player, entry.eventId);
            MessageScreen::show(
                accepted.accepted ? "SUIVI ACCEPTÉ" : "SUIVI CONSERVÉ",
                "quest.guild.crime_local.result",
                accepted.lines.empty() ? std::vector<std::string>{"Aucun changement."} : accepted.lines,
                false);
        }
    }

    void openBountyAftermathMenu(Player& player)
    {
        while (true)
        {
            const std::vector<BountyAftermathEntry> entries = BountyAftermathSystem::pending(player);
            if (entries.empty())
            {
                MessageScreen::show(
                    "SUIVIS DE PRIMES",
                    "quest.guild.bounty_aftermath.empty",
                    {"Aucun suivi post-prime n'attend de réponse pour le moment."},
                    false);
                return;
            }

            MenuScreen screen("SUIVIS DE PRIMES", "quest.guild.bounty_aftermath");
            screen.addLine("Ces échanges viennent de contrats déjà résolus. Ils peuvent modifier des relations ou ouvrir des opportunités, mais ne réécrivent jamais l'issue passée.");
            screen.addLine("Un proche n'apparaît pas instantanément après une capture ou une mort : son message n'arrive qu'à partir du jour suivant.");
            screen.addBackOption("Retour", "quest.guild.bounty_aftermath.back");

            const std::size_t shown = std::min<std::size_t>(entries.size(), 9);
            for (std::size_t i = 0; i < shown; ++i)
            {
                const BountyAftermathEntry& entry = entries[i];
                screen.addOption(
                    static_cast<int>(i + 1),
                    entry.actorName + " — " + entry.targetName,
                    BountyAftermathSystem::actorTypeLabel(entry.actorType)
                        + " | dossier du jour " + std::to_string(entry.eventDay),
                    true,
                    "quest.guild.bounty_aftermath.entry." + std::to_string(i));
            }

            const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis un suivi de prime.");
            Console::clear();
            if (choice == 0) return;
            if (choice < 1 || choice > static_cast<int>(shown)) continue;

            const BountyAftermathEntry entry = entries[static_cast<std::size_t>(choice - 1)];
            MenuScreen detail("SUIVI — " + entry.actorName, "quest.guild.bounty_aftermath.detail");
            for (const std::string& line : entry.lines) detail.addLine(line);
            detail.addLine("Issue enregistrée : " + entry.resolutionId + ".");
            detail.addBackOption("Revenir sans répondre", "quest.guild.bounty_aftermath.detail.back");

            const std::vector<BountyAftermathResponseOption> options = BountyAftermathSystem::responseOptions(entry);
            for (std::size_t i = 0; i < options.size(); ++i)
            {
                detail.addOption(
                    static_cast<int>(i + 1),
                    options[i].label,
                    options[i].hint,
                    true,
                    "quest.guild.bounty_aftermath.response." + std::to_string(i));
            }

            const int responseChoice = TerminalInterface::askMenuChoiceFromOptions(detail, "Choisis une réponse.");
            Console::clear();
            if (responseChoice == 0) continue;
            if (responseChoice < 1 || responseChoice > static_cast<int>(options.size())) continue;

            const BountyAftermathResolutionResult resolution = BountyAftermathSystem::respond(
                player,
                entry.eventId,
                options[static_cast<std::size_t>(responseChoice - 1)].response);
            MessageScreen::show(
                resolution.resolved ? "SUIVI CLASSÉ" : "SUIVI INCHANGÉ",
                "quest.guild.bounty_aftermath.result",
                resolution.lines.empty() ? std::vector<std::string>{"Aucune conséquence supplémentaire."} : resolution.lines,
                false);
        }
    }
}
