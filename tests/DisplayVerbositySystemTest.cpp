// EN: DisplayVerbositySystemTest.cpp verifies hint frequency levels, concise vs detailed combat displays, locked labels, and JSON string escape round-trips.
// FR: DisplayVerbositySystemTest.cpp vérifie les niveaux de fréquence d'indications, l'affichage combat concis/détaillé, les libellés verrouillés et l'échappement JSON.

#include "class_system/ClassCatalog.hpp"
#include "core/Console.hpp"
#include "core/UiLocalizationSystem.hpp"
#include "entity/Monster.hpp"
#include "entity/Player.hpp"
#include "interface/CombatDisplay.hpp"
#include "interface/TerminalInterface.hpp"
#include "interface/menu/CombatMenu.hpp"
#include "interface/model/CombatStateSnapshot.hpp"
#include "interface/model/MenuScreen.hpp"
#include "save/SaveJsonCodec.hpp"

#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

namespace
{
    bool containsText(const std::vector<std::string>& lines, const std::string& needle)
    {
        return std::any_of(lines.begin(), lines.end(), [&](const std::string& line) {
            return line.find(needle) != std::string::npos;
        });
    }

    int fail(const std::string& message)
    {
        std::cerr << "[FAIL] " << message << std::endl;
        return 1;
    }
}

int main()
{
    // Fixer la langue FR pour les vérifications de libellés français, indépendamment de LANG du système.
    const std::string previousLang = UiLocalizationSystem::currentLanguageCode();
    UiLocalizationSystem::setLanguage("fr", false);

    // 1. Hint frequency levels on TerminalInterface::renderMenuScreen
    MenuScreen menu("TEST MENU", "test.verbosity.menu");
    menu.addOption(1, "Action ouverte", "Indication normale d'une option active.", true, "test.open");
    menu.addOption(2, "Action bloquée", "Condition requise : niveau 5.", false, "test.locked");
    menu.addBackOption();

    TerminalInterface::syncDisplayPreferences("null", false);
    const std::vector<std::string> nullLines = Console::captureLines([&]() {
        TerminalInterface::renderMenuScreen(menu, true);
    });
    if (containsText(nullLines, "Indication normale d'une option active."))
    {
        return fail("Le mode null devrait masquer l'indication d'une option active.");
    }
    if (!containsText(nullLines, "Condition requise : niveau 5."))
    {
        return fail("Le mode null doit conserver l'indication d'une option verrouillée.");
    }
    if (!containsText(nullLines, "[Verrouillé] Action bloquée"))
    {
        return fail("Une option verrouillée doit afficher [Verrouillé] et non un glyphe cassé.");
    }
    if (containsText(nullLines, "\xE2\x97\x98"))
    {
        return fail("L'ancien glyphe ◘ ne doit plus apparaître dans le terminal.");
    }

    // Settings screen keeps hints visible even when frequency is set to null.
    MenuScreen settingsMenu("PARAMÈTRES", "utility.settings.menu");
    settingsMenu.addOption(1, "Fréquence : null", "Désactive les indications volontaires.", true, "settings.hints.null");
    const std::vector<std::string> settingsLines = Console::captureLines([&]() {
        TerminalInterface::renderMenuScreen(settingsMenu, true);
    });
    if (!containsText(settingsLines, "Désactive les indications volontaires."))
    {
        return fail("Le menu Paramètres doit rester lisible même quand la fréquence est sur null.");
    }

    TerminalInterface::syncDisplayPreferences("normal", false);
    const std::vector<std::string> normalLines = Console::captureLines([&]() {
        TerminalInterface::renderMenuScreen(menu, true);
    });
    if (!containsText(normalLines, "Indication normale d'une option active."))
    {
        return fail("Le mode normal doit afficher les indications des options actives.");
    }
    if (!containsText(normalLines, "Raccourcis : 0 / retour"))
    {
        return fail("Le mode normal doit afficher le rappel de raccourcis clavier.");
    }

    TerminalInterface::syncDisplayPreferences("forte", true);
    const std::vector<std::string> forteLines = Console::captureLines([&]() {
        TerminalInterface::renderMenuScreen(menu, true);
    });
    if (!containsText(forteLines, "Affichage combat actif : concis"))
    {
        return fail("Le mode forte doit indiquer le mode d'affichage combat actif.");
    }
    if (!containsText(forteLines, "1 option(s) verrouillée(s)"))
    {
        return fail("Le mode forte doit compter les options verrouillées présentes sur l'écran.");
    }

    // 2. CombatMenu concise vs detailed turn screen
    Player hero("Testeuse", ClassCatalog::createClassByName("Chevalier"));
    hero.setConciseCombatDisplay(false);
    const MenuScreen detailedTurn = CombatMenu::buildTurnScreen(hero, false);
    hero.setConciseCombatDisplay(true);
    const MenuScreen conciseTurn = CombatMenu::buildTurnScreen(hero, false);

    if (!containsText(detailedTurn.getLines(), "Aucun état de combat actif notable."))
    {
        return fail("Le mode combat détaillé doit conserver le résumé complet d'état.");
    }
    if (containsText(conciseTurn.getLines(), "Aucun état de combat actif notable."))
    {
        return fail("Le mode combat concis doit supprimer la ligne d'état vide inutile.");
    }
    if (conciseTurn.getOptions().empty() || !conciseTurn.getOptions().front().getHint().empty())
    {
        return fail("Le mode combat concis doit alléger les descriptions répétitives d'actions.");
    }
    if (detailedTurn.getOptions().empty() || detailedTurn.getOptions().front().getHint().empty())
    {
        return fail("Le mode combat détaillé doit afficher les descriptions d'actions.");
    }

    // 3. CombatStateSnapshot concise vs detailed lines
    Monster slime("Slime vert", "Slime", Race::Slime, 1, 40, 3, 6, 10, 1, 1);
    const GuiCombatStateSnapshot snapshot = CombatStateSnapshot::fromDuel(hero, slime, "DUEL", "Tour joueur", 2);
    const std::vector<std::string> detailedSnap = CombatStateSnapshot::toDisplayLines(snapshot, false);
    const std::vector<std::string> conciseSnap = CombatStateSnapshot::toDisplayLines(snapshot, true);
    if (conciseSnap.size() >= detailedSnap.size())
    {
        return fail("L'instantané combat concis doit être plus compact que la version détaillée.");
    }
    if (!containsText(conciseSnap, "Tour 2 | Tour joueur"))
    {
        return fail("L'instantané combat concis doit regrouper tour et phase sur une ligne.");
    }

    // 4. CombatDisplay::displayCombatResult concise vs detailed
    slime.takeDamage(999);
    hero.setConciseCombatDisplay(false);
    TerminalInterface::syncDisplayPreferences("faible", false);
    const std::vector<std::string> detailedResult = Console::captureLines([&]() {
        CombatDisplay::displayCombatResult(hero, slime);
    });
    hero.setConciseCombatDisplay(true);
    TerminalInterface::syncDisplayPreferences("faible", true);
    const std::vector<std::string> conciseResult = Console::captureLines([&]() {
        CombatDisplay::displayCombatResult(hero, slime);
    });
    if (conciseResult.size() >= detailedResult.size())
    {
        return fail("Le résultat de combat concis doit être plus court que le résultat détaillé.");
    }

    // 5. SaveJsonCodec escaped quotes and backslashes round-trip
    const std::string rawNote = "Note \"spéciale\" \\ chemin\\test";
    const std::string payload = "{ \"note\": \"" + SaveJsonCodec::escapeJson(rawNote) + "\" }";
    const std::string extracted = SaveJsonCodec::extractStringValue(payload, "note", "");
    if (extracted != rawNote)
    {
        return fail("SaveJsonCodec::extractStringValue a tronqué ou corrompu les guillemets/antislashs échappés.");
    }

    // 6. Vérifier la traduction anglaise sans dépendre de LANG système
    UiLocalizationSystem::setLanguage("en", false);
    TerminalInterface::syncDisplayPreferences("normal", false);
    const std::vector<std::string> enLines = Console::captureLines([&]() {
        TerminalInterface::renderMenuScreen(menu, true);
    });
    if (!containsText(enLines, "Shortcuts: 0 / back = previous"))
    {
        UiLocalizationSystem::setLanguage(previousLang, false);
        return fail("En langue EN, le rappel de raccourcis clavier doit être traduit en anglais.");
    }

    // Reset global state cleanly
    UiLocalizationSystem::setLanguage(previousLang, false);
    TerminalInterface::syncDisplayPreferences("faible", false);
    std::cout << "[OK] DisplayVerbositySystemTest passed." << std::endl;
    return 0;
}
