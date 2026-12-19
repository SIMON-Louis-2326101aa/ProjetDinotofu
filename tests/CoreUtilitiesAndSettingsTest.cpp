#include "class_system/ClassCatalog.hpp"
#include "core/AppPaths.hpp"
#include "core/Console.hpp"
#include "core/TextUtils.hpp"
#include "core/UiLocalizationSystem.hpp"
#include "diagnostic/RuntimeLog.hpp"
#include "entity/Player.hpp"
#include "interface/TerminalColorizer.hpp"
#include "interface/TerminalInterface.hpp"
#include "interface/UiBridge.hpp"
#include "progression/DndSystem.hpp"

#include <cassert>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

int main()
{
    // 1. UTF-8 French normalization & helpers in TextUtils.
    assert(TextUtils::toLowerUtf8("ÉPÉE D'ÂME À ŒIL ÇA") == "épée d'âme à œil ça");
    assert(TextUtils::containsInsensitive("Cotte Runique Écarlate", "écarlate"));
    assert(TextUtils::containsAny("Élan de Golem", {"gobelin", "golem"}));
    assert(!TextUtils::containsAny("Loup gris", {"dragon", "slime"}));
    assert(TextUtils::trim("   Dinotofu  \t\n") == "Dinotofu");
    assert(TextUtils::startsWith("church_oath_shield", "church_oath_"));
    assert(TextUtils::endsWith("hero__death_record.json", "__death_record.json"));
    assert(TextUtils::jsonEscape("A \"B\" \\ C") == "A \\\"B\\\" \\\\ C");

    // 2. AppPaths resolution works with explicit DINOTOFU_ROOT and falls back safely.
    {
        const std::filesystem::path fakeRoot = "/tmp/dinotofu_apppaths_test_root";
        std::error_code ec;
        std::filesystem::remove_all(fakeRoot, ec);
        std::filesystem::create_directories(fakeRoot / "assets" / "saves", ec);
        setenv("DINOTOFU_ROOT", fakeRoot.c_str(), 1);
        assert(AppPaths::projectRoot() == fakeRoot);
        assert(TextUtils::endsWith(AppPaths::savesRoot(), "assets/saves"));
        assert(TextUtils::endsWith(AppPaths::deadCharactersDirectory(), "assets/saves/characters/dead"));
        assert(TextUtils::endsWith(AppPaths::logsDirectory(), "logs"));
        unsetenv("DINOTOFU_ROOT");
        std::filesystem::remove_all(fakeRoot, ec);
    }

    // 3. Console pause modes and ANSI user toggle.
    Console::setPauseMode(ConsolePauseMode::Instant);
    assert(Console::getPauseMode() == ConsolePauseMode::Instant);
    assert(Console::getPauseModeLabel() == "instantané");
    const auto start = std::chrono::steady_clock::now();
    Console::pauseSeconds(2);
    const auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - start
    ).count();
    assert(elapsedMs < 200);

    Console::setPauseMode(ConsolePauseMode::Fast);
    assert(Console::getPauseModeLabel() == "rapide");
    Console::setPauseMode(ConsolePauseMode::Normal);
    assert(Console::getPauseModeLabel() == "normal");

    Console::setAnsiColorUserEnabled(false);
    assert(!Console::isAnsiColorUserEnabled());
    assert(!Console::isAnsiStylingEnabled());
    Console::setAnsiColorUserEnabled(true);
    assert(Console::isAnsiColorUserEnabled());

    // 4. UiLocalizationSystem: OS detection normalization, FR/EN translation, custom external .lang pack, and global_preferences.json round-trip.
    {
        assert(UiLocalizationSystem::normalizeLanguageCode("fr_FR.UTF-8") == "fr");
        assert(UiLocalizationSystem::normalizeLanguageCode("en_US.UTF-8") == "en");
        assert(UiLocalizationSystem::normalizeLanguageCode("es-ES") == "es");

        UiLocalizationSystem::setLanguage("fr", true, false);
        assert(UiLocalizationSystem::currentLanguageCode() == "fr");
        assert(UiLocalizationSystem::translate("COMPTES LOCAUX") == "COMPTES LOCAUX");

        UiLocalizationSystem::setLanguage("en", true, false);
        assert(UiLocalizationSystem::currentLanguageCode() == "en");
        assert(UiLocalizationSystem::translate("COMPTES LOCAUX") == "LOCAL ACCOUNTS");
        assert(UiLocalizationSystem::translate("Niveau : 18") == "Level: 18");
        assert(UiLocalizationSystem::translate("Texte inconnu intact") == "Texte inconnu intact");
        // Pipe-segmented deep translation + Language setting preserved in English
        assert(UiLocalizationSystem::translate("Niveau : 18 | PV : 80/100 | Argent total : 120 PC")
            == "Level: 18 | HP: 80/100 | Total money: 120 PC");
        assert(UiLocalizationSystem::translate("Language: Français (FR)") == "Language: Français (FR)");
        assert(UiLocalizationSystem::translate("[Verrouillé]") == "[Locked]");
        assert(UiLocalizationSystem::translate("Réponse : ") == "Choice: ");

        // External custom language pack (e.g., Spanish) loaded dynamically without recompiling.
        const std::filesystem::path tempLangDir = "/tmp/dinotofu_ui_lang_test";
        std::error_code langEc;
        std::filesystem::remove_all(tempLangDir, langEc);
        std::filesystem::create_directories(tempLangDir, langEc);
        const std::filesystem::path esPack = tempLangDir / "es.lang";
        {
            std::ofstream out(esPack);
            out << "# Test Spanish pack\n";
            out << "COMPTES LOCAUX = CUENTAS LOCALES\n";
            out << "Niveau :  = Nivel: \n";
        }
        assert(UiLocalizationSystem::loadExternalLanguagePackFromFile("es", esPack.string()) == 2);
        UiLocalizationSystem::setLanguage("es", true, false);
        assert(UiLocalizationSystem::loadExternalLanguagePackFromFile("es", esPack.string()) == 2);
        assert(UiLocalizationSystem::translate("COMPTES LOCAUX") == "CUENTAS LOCALES");

        const std::filesystem::path prefFile = tempLangDir / "global_preferences.json";
        assert(UiLocalizationSystem::savePreferencesToFile(prefFile.string()));
        UiLocalizationSystem::setLanguage("fr", false, false);
        assert(UiLocalizationSystem::loadPreferencesFromFile(prefFile.string()));
        assert(UiLocalizationSystem::currentLanguageCode() == "es");
        assert(UiLocalizationSystem::hasUserChosenLanguage());

        UiLocalizationSystem::setLanguage("fr", true, false);
        std::filesystem::remove_all(tempLangDir, langEc);
    }

    // 5. Console Ctrl+C confirmation & Ctrl+D EOF anti-spam guard.
    {
        Console::installInterruptHandler();

        // 5a. Ctrl+C followed by 'n' resumes cleanly and reads the next real input line.
        {
            std::istringstream fakeIn("n\nchoix_valide\n");
            std::streambuf* prevBuf = std::cin.rdbuf(fakeIn.rdbuf());
            std::string value;
            Console::requestInterruptForTest();
            const std::vector<std::string> output = Console::captureLines([&]() {
                const bool ok = Console::readLine(value, true);
                assert(ok);
            });
            std::cin.rdbuf(prevBuf);
            assert(value == "choix_valide");
            assert(!Console::isInterruptPending());
            bool sawPrompt = false;
            for (const std::string& l : output)
            {
                if (l.find("Ctrl+C") != std::string::npos) sawPrompt = true;
            }
            assert(sawPrompt);
        }

        // 5b. Ctrl+C followed by 'o' throws Console::ExitRequested cleanly.
        {
            std::istringstream fakeIn("o\n");
            std::streambuf* prevBuf = std::cin.rdbuf(fakeIn.rdbuf());
            std::string value;
            bool exitThrown = false;
            Console::requestInterruptForTest();
            Console::captureLines([&]() {
                try
                {
                    Console::readLine(value, true);
                }
                catch (const Console::ExitRequested&)
                {
                    exitThrown = true;
                }
            });
            std::cin.rdbuf(prevBuf);
            assert(exitThrown);
            assert(!Console::isInterruptPending());
        }

        // 5c. Repeated EOF on a closed/exhausted stream stops infinite spam with ExitRequested.
        {
            std::istringstream emptyIn("");
            std::streambuf* prevBuf = std::cin.rdbuf(emptyIn.rdbuf());
            std::string value;
            bool exitThrown = false;
            int iterations = 0;
            try
            {
                for (; iterations < 20; ++iterations)
                {
                    Console::readLine(value, true);
                }
            }
            catch (const Console::ExitRequested&)
            {
                exitThrown = true;
            }
            std::cin.rdbuf(prevBuf);
            assert(exitThrown);
            assert(iterations < 10);
        }
    }

    // 6. TerminalColorizer semantic keywords, player/ally/enemy names, and persistence.
    {
        TerminalColorizer::clearAllEntities();
        TerminalColorizer::setPlayerColorId("gold", false);
        assert(TerminalColorizer::currentPlayerColorId() == "gold");
        assert(TerminalColorizer::currentPlayerColorAnsi() == "\033[1;93m");
        TerminalColorizer::setPlayerName("FireFlight");
        TerminalColorizer::registerAllyName("Hestia");
        TerminalColorizer::registerEnemyName("Gobelin rusé");

        const std::string colored = TerminalColorizer::colorizeForced(
            "FireFlight inflige 24 dégâts (coup critique) à Gobelin rusé, soigne +18 PV à Hestia et passe à CA 17."
        );
        assert(colored.find("\033[1;93mFireFlight\033[22;97m") != std::string::npos);
        assert(colored.find("\033[1;91m24 dégâts\033[22;97m") != std::string::npos);
        assert(colored.find("\033[1;38;5;208mcoup critique\033[22;97m") != std::string::npos);
        assert(colored.find("\033[1;91mGobelin rusé\033[22;97m") != std::string::npos);
        assert(colored.find("\033[1;92m+18 PV\033[22;97m") != std::string::npos);
        assert(colored.find("\033[1;38;5;75mHestia\033[22;97m") != std::string::npos);
        assert(colored.find("\033[1;94mCA 17\033[22;97m") != std::string::npos);

        // Verify continuous RGB HP gradient (100% green -> 60% orange -> 30% red -> 0% deep red) + monster family + Cobaye ally!
        TerminalColorizer::clearEnemyNames();
        assert(TerminalColorizer::hpGradientAnsi(100, 100) == "\033[1;38;2;46;224;96m");
        assert(TerminalColorizer::hpGradientAnsi(60, 100) == "\033[1;38;2;255;165;32m");
        assert(TerminalColorizer::hpGradientAnsi(30, 100) == "\033[1;38;2;245;56;56m");
        assert(TerminalColorizer::hpGradientAnsi(0, 100) == "\033[1;38;2;175;24;24m");
        // Intermediate values smoothly interpolate between anchors!
        assert(TerminalColorizer::hpGradientAnsi(80, 100) != TerminalColorizer::hpGradientAnsi(100, 100));
        assert(TerminalColorizer::hpGradientAnsi(80, 100) != TerminalColorizer::hpGradientAnsi(60, 100));

        const std::string hpHigh = TerminalColorizer::colorizeForced("Slime vert (80/100 PV) attaque Cobaye.");
        assert(hpHigh.find("\033[1;91mSlime vert\033[22;97m") != std::string::npos);
        assert(hpHigh.find(TerminalColorizer::hpGradientAnsi(80, 100) + "80/100 PV\033[22;97m") != std::string::npos);
        assert(hpHigh.find("\033[1;38;5;75mCobaye\033[22;97m") != std::string::npos);

        const std::string hpMid = TerminalColorizer::colorizeForced("Loup des brumes | PV : 60/100");
        assert(hpMid.find("\033[1;91mLoup des brumes\033[22;97m") != std::string::npos);
        assert(hpMid.find("\033[1;38;2;255;165;32m60/100\033[22;97m") != std::string::npos);

        const std::string hpLow = TerminalColorizer::colorizeForced("PV : 30/100 (critique)");
        assert(hpLow.find("\033[1;38;2;245;56;56m30/100\033[22;97m") != std::string::npos);

        // Verify Cobaye can never be hijacked into enemies
        TerminalColorizer::registerEnemyName("Jean-Michel Test");
        const std::string cobayeLine = TerminalColorizer::colorizeForced("Jean-Michel Test encaisse le choc.");
        assert(cobayeLine.find("\033[1;38;5;75mJean-Michel Test\033[22;97m") != std::string::npos);

        // Verify context-aware rules:
        // - CharacterCreation: never color monster races red or 'bouclier' blue.
        TerminalColorizer::clearAllEntities();
        TerminalColorizer::setPlayerName("FireFlight");
        const std::string raceLine = TerminalColorizer::colorizeForced(
            "Slime éveillé / Gobelin / Orc / Hestia / bouclier en bois",
            TerminalColorContext::CharacterCreation
        );
        assert(raceLine.find("\033[1;91m") == std::string::npos);
        assert(raceLine.find("\033[1;38;5;75m") == std::string::npos);
        assert(raceLine.find("\033[1;94m") == std::string::npos);

        // - General: Hestia is NOT colored blue unless registered in active party; 'bouclier' is NOT blue.
        const std::string generalLine = TerminalColorizer::colorizeForced(
            "FireFlight parle à Hestia pour 120 PC avec un bouclier.",
            TerminalColorContext::General
        );
        assert(generalLine.find("\033[1;93mFireFlight\033[22;97m") != std::string::npos);
        assert(generalLine.find("\033[1;93m120 PC\033[22;97m") != std::string::npos);
        assert(generalLine.find("\033[1;38;5;75mHestia") == std::string::npos);
        assert(generalLine.find("\033[1;94mbouclier") == std::string::npos);

        // - ShopOrLoot: distinct item/material/consumable colors apply ONLY in ShopOrLoot context.
        const std::string shopLine = TerminalColorizer::colorizeForced(
            "Bouclier en cuir + Potion pour 250 PC",
            TerminalColorContext::ShopOrLoot
        );
        assert(shopLine.find("\033[1;38;5;215mBouclier\033[22;97m") != std::string::npos);
        assert(shopLine.find("\033[1;38;5;115mcuir\033[22;97m") != std::string::npos);
        assert(shopLine.find("\033[1;38;5;147mPotion\033[22;97m") != std::string::npos);
        assert(shopLine.find("\033[1;93m250 PC\033[22;97m") != std::string::npos);

        // Verify universal critical hit coloring & distinct time-of-day colors.
        const std::string critDayLine = TerminalColorizer::colorizeForced(
            "Coup critique au matin, midi, après-midi, soir et nuit.",
            TerminalColorContext::General
        );
        assert(critDayLine.find("\033[1;38;5;208mCoup critique\033[22;97m") != std::string::npos);
        assert(critDayLine.find("\033[1;38;5;222mmatin\033[22;97m") != std::string::npos);
        assert(critDayLine.find("\033[1;93mmidi\033[22;97m") != std::string::npos);
        assert(critDayLine.find("\033[1;38;5;214maprès-midi\033[22;97m") != std::string::npos);
        assert(critDayLine.find("\033[1;38;5;176msoir\033[22;97m") != std::string::npos);
        assert(critDayLine.find("\033[1;38;5;105mnuit\033[22;97m") != std::string::npos);

        // Verify silent RuntimeLog input/signal/action hooks + D&D early respec (< lv3) + AskEachShot stance.
        RuntimeLog::recordInput("key", "Up", "test.screen");
        RuntimeLog::recordSignal("Ctrl+D", "test");
        RuntimeLog::recordAction("menu_choice", "test -> 1");
        {
            Player rookie;
            assert(rookie.getLevel() == 1);
            std::vector<int> pool = {15, 14, 13, 12, 10, 9};
            DndSystem::saveInitialStatPool(rookie, pool);
            assert(DndSystem::savedInitialStatPool(rookie) == pool);
            std::vector<std::string> logLines;
            DndAttributes initAttrs = DndSystem::autoAssignInitialAttributes(pool, rookie.getRace(), rookie.getType());
            assert(DndSystem::finalizeInitialAttributes(rookie, initAttrs, logLines));
            assert(DndSystem::canReallocateInitialAttributes(rookie));
            DndAttributes swapped;
            swapped.setValues(10, 15, 12, 14, 13, 9);
            assert(DndSystem::reallocateInitialAttributes(rookie, swapped, logLines));
            assert(rookie.getAttributes().getDexterity() == 15);
            while (rookie.getLevel() < 3)
            {
                rookie.gainExperience(1000);
            }
            assert(!DndSystem::canReallocateInitialAttributes(rookie));
            DndSystem::setBowDrawStance(rookie, BowDrawStance::AskEachShot);
            assert(DndSystem::bowDrawStanceFor(rookie) == BowDrawStance::AskEachShot);
        }

        // Verify preference persistence round-trip in global_preferences.json.
        const std::filesystem::path tempPrefDir = "/tmp/dinotofu_color_pref_test";
        std::error_code prefEc;
        std::filesystem::remove_all(tempPrefDir, prefEc);
        std::filesystem::create_directories(tempPrefDir, prefEc);
        const std::filesystem::path prefPath = tempPrefDir / "global_preferences.json";
        Console::setPauseMode(ConsolePauseMode::Fast);
        TerminalInterface::syncDisplayPreferences("faible", true);
        Console::setAnsiColorUserEnabled(false);
        assert(UiLocalizationSystem::savePreferencesToFile(prefPath.string()));
        TerminalColorizer::setPlayerColorId("cyan", false);
        Console::setPauseMode(ConsolePauseMode::Normal);
        TerminalInterface::syncDisplayPreferences("normal", false);
        Console::setAnsiColorUserEnabled(true);
        assert(UiLocalizationSystem::loadPreferencesFromFile(prefPath.string()));
        assert(TerminalColorizer::currentPlayerColorId() == "gold");
        assert(Console::getPauseMode() == ConsolePauseMode::Fast);
        assert(TerminalInterface::getActiveHintFrequency() == "faible");
        assert(TerminalInterface::isConciseCombatDisplay());
        assert(!Console::isAnsiColorUserEnabled());
        Console::setPauseMode(ConsolePauseMode::Normal);
        TerminalInterface::syncDisplayPreferences("normal", false);
        Console::setAnsiColorUserEnabled(true);
        TerminalColorizer::setPlayerColorId("cyan", false);
        TerminalColorizer::clearAllEntities();
        std::filesystem::remove_all(tempPrefDir, prefEc);
    }

    // 7. Qt-free UiBridge callback routing (MenuScreen, Console I/O, HUD) + clean uninstall
    {
        assert(!UiBridge::isActive());
        int renderedCount = 0;
        int clearedCount = 0;
        int enterCount = 0;
        std::string lastPrinted;
        UiHudSnapshot lastHud;

        UiBridgeCallbacks cb;
        cb.onRenderScreen = [&](const MenuScreen&, bool) { ++renderedCount; };
        cb.onAskMenuChoice = [&](const MenuScreen& screen, int, int, const std::string&, bool, bool) -> int {
            assert(screen.getScreenId() == "bridge.test");
            return 2;
        };
        cb.onPrintLine = [&](const std::string& line) { lastPrinted = line; };
        cb.onClear = [&]() { ++clearedCount; };
        cb.onWaitForEnter = [&]() { ++enterCount; };
        cb.onReadLine = [&](std::string& out) { out = "  FireFlight"; return true; };
        cb.onHudUpdated = [&](const UiHudSnapshot& hud) { lastHud = hud; };

        UiBridge::install(cb);
        assert(UiBridge::isActive());
        assert(Console::isAnsiStylingEnabled());

        MenuScreen testScreen("BRIDGE", "bridge.test");
        testScreen.addOption(1, "Option A");
        testScreen.addOption(2, "Option B");
        TerminalInterface::renderMenuScreen(testScreen, false);
        assert(renderedCount == 1);
        assert(TerminalInterface::askMenuChoiceFromOptions(testScreen) == 2);

        Console::clear();
        assert(clearedCount == 1);
        Console::waitForEnter();
        assert(enterCount == 1);
        Console::printLine("Test ligne bridge");
        assert(!lastPrinted.empty());

        std::string input;
        assert(Console::readLine(input, true));
        assert(input == "FireFlight");

        Player hudHero("BridgeHero", ClassCatalog::createClassByName("Chevalier"));
        UiBridge::publishHudFromPlayer(hudHero, "test_acct", "Normal", "Non définitif", true);
        assert(lastHud.active);
        assert(lastHud.playerName == "BridgeHero");
        assert(lastHud.inCombat);

        UiBridge::uninstall();
        assert(!UiBridge::isActive());
    }

    std::cout << "CoreUtilitiesAndSettingsTest: PASS\n";
    return 0;
}
