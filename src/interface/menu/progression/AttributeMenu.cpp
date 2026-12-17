// EN: AttributeMenu.cpp lets the player manage D&D attributes, level-20 point swaps, and level 50/100 bonus classes.
// FR: AttributeMenu.cpp permet de gérer les attributs D&D, les échanges tous les 20 niveaux et les classes bonus niv. 50/100.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#include "interface/menu/progression/AttributeMenu.hpp"

#include "class_system/ClassCatalog.hpp"
#include "core/Console.hpp"
#include "core/Random.hpp"
#include "interface/TerminalInterface.hpp"
#include "interface/menu/common/MessageScreen.hpp"
#include "interface/model/MenuScreen.hpp"
#include "progression/ActionMasterySystem.hpp"
#include "progression/DndAttributes.hpp"
#include "progression/DndSystem.hpp"

#include <string>
#include <vector>

namespace
{
    int attributeNumericValue(const Player& player, int choice)
    {
        const DndAttributes& attributes = player.getAttributes();
        if (choice == 1) return attributes.getStrength();
        if (choice == 2) return attributes.getDexterity();
        if (choice == 3) return attributes.getConstitution();
        if (choice == 4) return attributes.getIntelligence();
        if (choice == 5) return attributes.getWisdom();
        if (choice == 6) return attributes.getCharisma();
        return 0;
    }

    MenuScreen buildAttributeScreen(const Player& player)
    {
        const int cap = DndSystem::maxStatForLevel(player.getLevel());
        const int swaps = DndSystem::availableRespecSwaps(player);

        MenuScreen screen("ATTRIBUTS D&D", "attributes.spend");
        screen.addSubtitle(
            "Points disponibles : " + std::to_string(player.getUnspentAttributePoints())
            + " | Plafond actuel : " + std::to_string(cap)
        );
        for (const std::string& line : DndSystem::buildAttributeSummaryLines(player))
        {
            screen.addLine(line);
        }
        if (player.hasEquippedWeapon() && DndSystem::isRangedWeapon(player.getEquippedWeapon()))
        {
            const RangedWeaponCombatProfile rangedProfile = DndSystem::evaluateRangedWeaponProfile(player, player.getEquippedWeapon());
            if (!rangedProfile.rpSummary.empty())
            {
                screen.addLine(rangedProfile.rpSummary);
            }
        }
        for (const std::string& masteryLine : ActionMasterySystem::buildSummaryLines(player))
        {
            screen.addLine(masteryLine);
        }
        screen.addBackOption("Retour", "attributes.back");

        for (int choice = 1; choice <= DndAttributes::getChoiceCount(); choice++)
        {
            const int current = attributeNumericValue(player, choice);
            const int mod = DndSystem::attributeModifier(current);
            const std::string modStr = (mod >= 0 ? "+" : "") + std::to_string(mod);
            std::string reason;
            const bool canRaise = DndSystem::canIncreaseAttribute(player, choice, reason);

            MenuOptionItemData itemData;
            itemData.structured = true;
            itemData.kind = "attribute";
            itemData.section = "Attributs";
            itemData.actionType = "upgrade";
            itemData.name = DndAttributes::getChoiceName(choice);
            itemData.detail = DndAttributes::getChoiceDescription(choice);
            itemData.status = std::to_string(current) + "/" + std::to_string(cap) + " (" + modStr + ")";
            itemData.progress = "Points disponibles : " + std::to_string(player.getUnspentAttributePoints());
            itemData.important = canRaise;

            screen.addOption(
                choice,
                DndAttributes::getChoiceName(choice) + " : " + std::to_string(current) + "/" + std::to_string(cap) + " (" + modStr + ")",
                DndAttributes::getChoiceDescription(choice),
                true,
                "attributes.upgrade." + std::to_string(choice),
                itemData
            );
        }

        screen.addOption(
            7,
            "Échanger 1 point entre deux attributs (dispo : " + std::to_string(swaps) + ")",
            "Tous les 20 niveaux, tu peux déplacer 1 point d'un attribut vers un autre si tu le souhaites.",
            swaps > 0,
            "attributes.swap"
        );

        const bool canPick50 = player.getLevel() >= 50 && !DndSystem::hasLevel50BonusClass(player);
        screen.addOption(
            8,
            DndSystem::hasLevel50BonusClass(player)
                ? ("Classe bonus niv. 50 : " + DndSystem::level50BonusClassName(player) + " [acquise]")
                : "Choisir sa classe bonus (palier niveau 50)",
            "Ajoute une classe secondaire et son identité passive en plus de ta classe principale.",
            canPick50,
            "attributes.bonus_class_50"
        );

        const bool canClaim100 = player.getLevel() >= 100 && !DndSystem::hasLevel100BonusClass(player);
        screen.addOption(
            9,
            DndSystem::hasLevel100BonusClass(player)
                ? ("Classe bonus niv. 100 : " + DndSystem::level100BonusClassName(player) + " [révélée]")
                : "Révéler la dernière classe bonus (palier niveau 100)",
            "Choisie automatiquement par le jeu à partir de tes attributs dominants et de ton vécu.",
            canClaim100,
            "attributes.bonus_class_100"
        );

        const bool canEarlyRespec = DndSystem::canReallocateInitialAttributes(player);
        screen.addOption(
            10,
            canEarlyRespec
                ? "Re-répartir mes attributs de départ (gratuit avant niv. 3)"
                : "Re-répartir les attributs de départ [verrouillé dès le niv. 3]",
            canEarlyRespec
                ? "Permet de replacer tes 6 jets initiaux (et récupérer tes points dépensés) en cas d'erreur avant d'atteindre le niveau 3."
                : "Disponible uniquement tant que ton personnage n'a pas atteint le niveau 3 (ensuite utilise l'échange tous les 20 niveaux).",
            canEarlyRespec,
            "attributes.early_respec"
        );

        return screen;
    }

    void runAttributeSwap(Player& player)
    {
        MenuScreen fromScreen("ÉCHANGE D'ATTRIBUT — RETIRER 1 POINT", "attributes.swap.from");
        fromScreen.addLine("Choisis l'attribut auquel retirer 1 point (minimum 3).");
        fromScreen.addBackOption("Annuler", "attributes.swap.from.back");
        for (int i = 1; i <= 6; ++i)
        {
            const int v = attributeNumericValue(player, i);
            fromScreen.addOption(i, DndAttributes::getChoiceName(i) + " (" + std::to_string(v) + ")", "Retirer 1 point ici.", v > 3, "attributes.swap.from." + std::to_string(i));
        }
        const int fromChoice = TerminalInterface::askMenuChoiceFromOptions(fromScreen, "Choisis un attribut source.");
        Console::clear();
        if (fromChoice == 0) return;

        MenuScreen toScreen("ÉCHANGE D'ATTRIBUT — AJOUTER 1 POINT", "attributes.swap.to");
        toScreen.addLine("Choisis l'attribut qui recevra le point retiré de " + DndAttributes::getChoiceName(fromChoice) + ".");
        toScreen.addBackOption("Annuler", "attributes.swap.to.back");
        const int cap = DndSystem::maxStatForLevel(player.getLevel());
        for (int i = 1; i <= 6; ++i)
        {
            const int v = attributeNumericValue(player, i);
            toScreen.addOption(i, DndAttributes::getChoiceName(i) + " (" + std::to_string(v) + "/" + std::to_string(cap) + ")", "Ajouter 1 point ici.", i != fromChoice && v < cap, "attributes.swap.to." + std::to_string(i));
        }
        const int toChoice = TerminalInterface::askMenuChoiceFromOptions(toScreen, "Choisis un attribut cible.");
        Console::clear();
        if (toChoice == 0) return;

        std::string reason;
        if (DndSystem::swapAttributePoint(player, fromChoice, toChoice, reason))
        {
            MessageScreen::show("ÉCHANGE EFFECTUÉ", "attributes.swap.done", {
                "1 point transféré de " + DndAttributes::getChoiceName(fromChoice) + " vers " + DndAttributes::getChoiceName(toChoice) + ".",
                "Échanges restants : " + std::to_string(DndSystem::availableRespecSwaps(player)) + "."
            });
        }
        else
        {
            MessageScreen::show("ÉCHANGE REFUSÉ", "attributes.swap.failed", {reason});
        }
    }

    void runChooseLevel50BonusClass(Player& player)
    {
        static const std::vector<std::string> choices = {
            "Guerrier", "Chevalier", "Paladin", "Berserker", "Gardien",
            "Assassin", "Voleur", "Rôdeur", "Archer", "Moine",
            "Mage", "Arcaniste", "Pyromancien", "Clerc", "Druide",
            "Invocateur", "Barde", "Alchimiste"
        };
        MenuScreen screen("CLASSE BONUS — PALIER NIVEAU 50", "attributes.bonus50.select");
        screen.addLine("Choisis une classe secondaire qui s'ajoute à " + player.getType() + ".");
        screen.addBackOption("Annuler", "attributes.bonus50.back");
        for (std::size_t i = 0; i < choices.size(); ++i)
        {
            const bool different = choices[i] != player.getType();
            screen.addOption(
                static_cast<int>(i + 1),
                choices[i] + (different ? "" : " [classe principale]"),
                "Ajoute cette classe bonus et son identité passive de base.",
                different,
                "attributes.bonus50." + std::to_string(i)
            );
        }
        const int pick = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis ta classe bonus niveau 50.");
        Console::clear();
        if (pick < 1 || pick > static_cast<int>(choices.size())) return;

        std::vector<std::string> lines;
        DndSystem::chooseLevel50BonusClass(player, choices[static_cast<std::size_t>(pick - 1)], lines);
        MessageScreen::show("CLASSE BONUS NIVEAU 50", "attributes.bonus50.result", lines);
    }
    DndAttributes askAttributeAssignmentForPool(
        const Player& player,
        const std::vector<int>& pool,
        const std::string& screenTitle
    )
    {
        std::string poolText;
        for (std::size_t i = 0; i < pool.size(); ++i)
        {
            if (i > 0) poolText += " / ";
            poolText += std::to_string(pool[i]);
        }

        MenuScreen modeScreen(screenTitle, "attributes.initial_roll.mode");
        modeScreen.addLine("Tes 6 jets 4d6 équilibrés (triés) : " + poolText + ".");
        modeScreen.addLine(DndSystem::raceAttributeModifiers(player.getRace()).summary);
        modeScreen.addLine(DndSystem::classAttributeModifiers(player.getType()).summary);
        modeScreen.addLine("Règle de départ : après bonus et malus de race/classe, aucune stat de spawn ne peut dépasser "
            + std::to_string(DndSystem::SPAWN_STAT_CAP) + " (minimum " + std::to_string(DndSystem::MIN_STAT_FLOOR) + ").");
        modeScreen.addOption(1, "Placer moi-même mes 6 résultats", "Assigne chaque valeur à FOR, DEX, CON, INT, SAG ou CHA comme sur une fiche D&D.", true, "attributes.initial_roll.manual");
        modeScreen.addOption(2, "Tri automatique selon ma classe (" + player.getType() + ")", "Place automatiquement les plus hauts jets sur les stats prioritaires de ta classe.", true, "attributes.initial_roll.auto");

        const int mode = TerminalInterface::askMenuChoiceFromOptions(modeScreen, "Choisis comment répartir tes 6 jets.");
        Console::clear();

        if (mode == 2)
        {
            return DndSystem::autoAssignInitialAttributes(pool, player.getRace(), player.getType());
        }

        std::vector<int> assigned(6, 10);
        std::vector<bool> taken(6, false);
        for (std::size_t step = 0; step < pool.size(); ++step)
        {
            const int val = pool[step];
            MenuScreen pickScreen("PLACER LE JET : " + std::to_string(val), "attributes.initial_roll.assign");
            pickScreen.addLine("Jet " + std::to_string(step + 1) + "/6 à placer : " + std::to_string(val) + " (avant bonus/malus de race et classe).");
            pickScreen.addLine(DndSystem::raceAttributeModifiers(player.getRace()).summary);
            pickScreen.addLine(DndSystem::classAttributeModifiers(player.getType()).summary);
            for (int i = 0; i < 6; ++i)
            {
                const std::string label = DndAttributes::getChoiceName(i + 1)
                    + (taken[static_cast<std::size_t>(i)]
                        ? (" [déjà reçu : " + std::to_string(assigned[static_cast<std::size_t>(i)]) + "]")
                        : " [libre]");
                pickScreen.addOption(
                    i + 1,
                    label,
                    DndAttributes::getChoiceDescription(i + 1),
                    !taken[static_cast<std::size_t>(i)],
                    "attributes.initial_roll.slot." + std::to_string(i + 1)
                );
            }
            const int slot = TerminalInterface::askMenuChoiceFromOptions(pickScreen, "Choisis un attribut libre.");
            Console::clear();
            if (slot >= 1 && slot <= 6 && !taken[static_cast<std::size_t>(slot - 1)])
            {
                assigned[static_cast<std::size_t>(slot - 1)] = val;
                taken[static_cast<std::size_t>(slot - 1)] = true;
            }
        }
        return DndSystem::buildSpawnAttributesFromAssignedPool(assigned, player.getRace(), player.getType());
    }

    void runInteractiveInitialRoll(Player& player, Random& random)
    {
        const std::vector<int> pool = DndSystem::rollInitialStatPool(random);
        DndSystem::saveInitialStatPool(player, pool);
        const DndAttributes finalAttrs = askAttributeAssignmentForPool(player, pool, "TIRAGE INITIAL DES ATTRIBUTS D&D");

        std::vector<std::string> lines;
        DndSystem::finalizeInitialAttributes(player, finalAttrs, lines);
        DndSystem::ensureInitialRollAndRetroactivePoints(player, random, lines);
        lines.push_back("Astuce : tu pourras encore replacer ces attributs gratuitement depuis Personnage > Attributs tant que tu n'as pas atteint le niveau 3.");
        MessageScreen::show("ATTRIBUTS DE DÉPART GRAVÉS", "attributes.initial_roll.done", lines);
    }

    void runEarlyAttributeReallocation(Player& player)
    {
        if (!DndSystem::canReallocateInitialAttributes(player))
        {
            MessageScreen::show("RÉATTRIBUTION VERROUILLÉE", "attributes.early_respec.locked", {
                "La réattribution gratuite des attributs initiaux n'est disponible qu'avant le niveau 3."
            });
            return;
        }
        const std::vector<int> pool = DndSystem::savedInitialStatPool(player);
        const DndAttributes reassigned = askAttributeAssignmentForPool(player, pool, "RE-RÉPARTIR MES ATTRIBUTS (AVANT NIV. 3)");
        std::vector<std::string> lines;
        DndSystem::reallocateInitialAttributes(player, reassigned, lines);
        MessageScreen::show("ATTRIBUTS REPLACÉS", "attributes.early_respec.done", lines);
    }
}

void AttributeMenu::runInitialRollIfNeeded(Player& player)
{
    Random random;
    if (DndSystem::needsInitialAttributeRoll(player))
    {
        runInteractiveInitialRoll(player, random);
    }
    else
    {
        std::vector<std::string> syncLines;
        if (DndSystem::ensureInitialRollAndRetroactivePoints(player, random, syncLines) && !syncLines.empty())
        {
            MessageScreen::show("REGISTRE D'ATTRIBUTS INITIALISÉ", "attributes.sync.init", syncLines);
        }
    }
}

void AttributeMenu::open(Player& player)
{
    runInitialRollIfNeeded(player);

    while (true)
    {
        int choice = TerminalInterface::askMenuChoiceFromOptions(
            buildAttributeScreen(player),
            "Veuillez choisir une option affichée."
        );

        Console::clear();

        if (choice == 0)
        {
            return;
        }

        if (choice == 7)
        {
            runAttributeSwap(player);
            continue;
        }

        if (choice == 8)
        {
            runChooseLevel50BonusClass(player);
            continue;
        }

        if (choice == 9)
        {
            std::vector<std::string> lines;
            if (!DndSystem::maybeGrantLevel100BonusClass(player, lines))
            {
                lines.push_back("Palier niveau 100 non atteint ou classe bonus déjà révélée.");
            }
            MessageScreen::show("CLASSE BONUS NIVEAU 100", "attributes.bonus100.result", lines);
            continue;
        }

        if (choice == 10)
        {
            runEarlyAttributeReallocation(player);
            continue;
        }

        std::string reason;
        if (!DndSystem::canIncreaseAttribute(player, choice, reason))
        {
            MessageScreen::show("ATTRIBUT REFUSÉ", "attributes.upgrade.failed", {reason});
            continue;
        }

        if (player.spendAttributePoint(choice))
        {
            const int updated = attributeNumericValue(player, choice);
            MessageScreen::show(
                "ATTRIBUT AMÉLIORÉ",
                "attributes.upgrade.success",
                {
                    DndAttributes::getChoiceName(choice) + " passe à " + std::to_string(updated)
                        + "/" + std::to_string(DndSystem::maxStatForLevel(player.getLevel())) + ".",
                    "Points restants : " + std::to_string(player.getUnspentAttributePoints()) + "."
                }
            );
        }
    }
}

void AttributeMenu::displayLockedDevelopmentMessage()
{
    MessageScreen::show(
        "ATTRIBUTS D&D",
        "attributes.locked",
        {
            "Les attributs D&D sont désormais actifs depuis le menu Personnage -> Attributs."
        }
    );
}
