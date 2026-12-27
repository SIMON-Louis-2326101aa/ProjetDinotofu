// EN: TerminalInterface.cpp renders shared interface models in the current terminal UI.
// FR: TerminalInterface.cpp rend les modèles d'interface partagés dans l'interface terminal actuelle.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#include "interface/TerminalInterface.hpp"
#include "interface/UiBridge.hpp"

#include "core/Console.hpp"
#include "core/UiLocalizationSystem.hpp"
#include "diagnostic/RuntimeLog.hpp"
#include "interface/menu/common/MenuFrame.hpp"
#include "interface/GuiDebugExporter.hpp"
#include "interface/TerminalColorizer.hpp"

#include <algorithm>
#include <cctype>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace
{
    constexpr std::size_t kAutoPageMaxRegular = 9;
    constexpr int kAutoPrevSentinel = -1001;
    constexpr int kAutoNextSentinel = -1002;

    std::string activeHintFrequency = "faible";
    bool activeConciseCombatDisplay = false;

    std::function<void()>& quickMenuOverlayHandlerState()
    {
        static std::function<void()> handler;
        return handler;
    }

    bool& quickMenuOverlayActiveFlag()
    {
        static bool active = false;
        return active;
    }

    void invokeOutOfCombatQuickMenuHandler()
    {
        auto handler = quickMenuOverlayHandlerState();
        if (!handler || quickMenuOverlayActiveFlag() || Console::isActiveCombatLocked())
        {
            return;
        }
        struct OverlayGuard
        {
            OverlayGuard() { quickMenuOverlayActiveFlag() = true; }
            ~OverlayGuard() { quickMenuOverlayActiveFlag() = false; }
        } guard;
        Console::clear();
        handler();
    }

    std::string normalizeHintFrequencyValue(const std::string& value)
    {
        if (value == "null" || value == "faible" || value == "normal" || value == "forte")
        {
            return value;
        }
        return "faible";
    }

    bool isOutOfCombatUtilityOption(const MenuOption& option)
    {
        const std::string& actionId = option.getActionId();
        return actionId.rfind("utility.", 0) == 0;
    }

    std::string normalizeMenuCommand(std::string value)
    {
        value.erase(
            std::remove_if(value.begin(), value.end(), [](unsigned char c) { return std::isspace(c); }),
            value.end()
        );
        std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return value;
    }

    bool hasAllowedChoice(const std::vector<int>& allowedChoices, int choice)
    {
        return std::find(allowedChoices.begin(), allowedChoices.end(), choice) != allowedChoices.end();
    }

    std::string formatAllowedChoices(const std::vector<int>& allowedChoices)
    {
        std::ostringstream out;
        for (std::size_t i = 0; i < allowedChoices.size(); ++i)
        {
            if (i > 0) out << ", ";
            out << allowedChoices[i];
        }
        return out.str();
    }

    bool shouldShowHintForOption(const MenuOption& option, const std::string& screenId)
    {
        if (option.getHint().empty())
        {
            return false;
        }

        // EN: Always keep hints on disabled/locked options and inside the settings menu itself so players stay informed.
        // FR: Conserve toujours les indications sur les options verrouillées et dans le menu Paramètres lui-même.
        if (!option.isEnabled() || screenId == "utility.settings.menu")
        {
            return true;
        }

        return activeHintFrequency != "null";
    }

    bool footerMentionsShortcuts(const std::vector<std::string>& footerLines)
    {
        for (const std::string& line : footerLines)
        {
            if (line.find("retour") != std::string::npos || line.find("aide") != std::string::npos)
            {
                return true;
            }
        }
        return false;
    }

    bool endsWith(const std::string& text, const std::string& suffix)
    {
        return text.size() >= suffix.size()
            && text.compare(text.size() - suffix.size(), suffix.size(), suffix) == 0;
    }

    bool isPreviousPageOption(const MenuScreen& screen, const MenuOption& option)
    {
        if (!option.isEnabled()) return false;
        const std::string actionType = normalizeMenuCommand(option.getItemData().actionType);
        if (actionType == "previous_page") return true;
        const std::string id = normalizeMenuCommand(option.getActionId());
        const std::string lbl = normalizeMenuCommand(option.getLabel());
        const bool explicitPageLabel = (lbl.find("pagepr") != std::string::npos || lbl.find("previouspage") != std::string::npos);
        if (explicitPageLabel) return true;
        if (screen.getTotalPages() <= 1) return false;
        return id.find("previous_page") != std::string::npos
            || id.find("page.previous") != std::string::npos
            || endsWith(id, ".prev");
    }

    bool isNextPageOption(const MenuScreen& screen, const MenuOption& option)
    {
        if (!option.isEnabled()) return false;
        const std::string actionType = normalizeMenuCommand(option.getItemData().actionType);
        if (actionType == "next_page") return true;
        const std::string id = normalizeMenuCommand(option.getActionId());
        const std::string lbl = normalizeMenuCommand(option.getLabel());
        const bool explicitPageLabel = (lbl.find("pagesuiv") != std::string::npos || lbl.find("nextpage") != std::string::npos);
        if (explicitPageLabel) return true;
        if (screen.getTotalPages() <= 1) return false;
        return id.find("next_page") != std::string::npos
            || id.find("page.next") != std::string::npos
            || endsWith(id, ".next");
    }

    int countVisualRows(const std::string& rendered, int termWidth)
    {
        const int width = std::max(40, termWidth);
        int rows = 0;
        int col = 0;
        std::size_t i = 0;
        const std::size_t n = rendered.size();
        while (i < n)
        {
            if (rendered[i] == '\033' && i + 1 < n && rendered[i + 1] == '[')
            {
                i += 2;
                while (i < n && rendered[i] != 'm' && rendered[i] != 'A' && rendered[i] != 'J' && rendered[i] != 'K')
                {
                    ++i;
                }
                if (i < n) ++i;
                continue;
            }
            if (rendered[i] == '\n')
            {
                rows += std::max(1, (col > 0 ? ((col - 1) / width) + 1 : 1));
                col = 0;
                ++i;
                continue;
            }
            if (rendered[i] == '\r')
            {
                ++i;
                continue;
            }
            // Count UTF-8 leading byte as 1 column (skip continuation bytes 10xxxxxx)
            const unsigned char byte = static_cast<unsigned char>(rendered[i]);
            if ((byte & 0xC0u) != 0x80u)
            {
                ++col;
            }
            ++i;
        }
        if (col > 0)
        {
            rows += (col - 1) / width;
        }
        return rows;
    }

    void renderOptionLine(const MenuOption& option, const std::string& screenId, bool highlighted = false)
    {
        const std::string translatedLabel = UiLocalizationSystem::translate(option.getLabel());
        const bool isAutoPageNav = (option.getNumber() == kAutoPrevSentinel || option.getNumber() == kAutoNextSentinel);
        const std::string numberToken =
            option.getNumber() == kAutoPrevSentinel
                ? "<"
                : (option.getNumber() == kAutoNextSentinel ? ">" : std::to_string(option.getNumber()));

        if (highlighted)
        {
            const bool ansi = Console::isAnsiStylingEnabled();
            if (!option.isEnabled())
            {
                if (ansi)
                {
                    std::cout << "\033[48;5;235m\033[1;90m >> [" << numberToken << "] " << translatedLabel
                              << " " << UiLocalizationSystem::translate("[Verrouillé]") << " \033[0m";
                    Console::reapplyActiveTheme();
                    std::cout << std::endl;
                }
                else
                {
                    std::cout << " >> " << numberToken << " : " << translatedLabel
                              << " " << UiLocalizationSystem::translate("[Verrouillé]") << std::endl;
                }
            }
            else
            {
                if (ansi)
                {
                    // Subtle dark charcoal highlight + bright cyan ">>" marker so text always stays ultra-readable.
                    std::cout << "\033[48;5;236m\033[1;96m >> \033[1;97m[" << numberToken << "] "
                              << TerminalColorizer::colorize(translatedLabel) << " \033[0m";
                    Console::reapplyActiveTheme();
                    std::cout << std::endl;
                }
                else
                {
                    std::cout << " >> " << numberToken << " : " << translatedLabel << std::endl;
                }
            }
        }
        else if (isAutoPageNav)
        {
            if (Console::isAnsiStylingEnabled())
            {
                std::cout << "  \033[1;36m[" << numberToken << "]\033[22;97m "
                          << TerminalColorizer::colorize(translatedLabel) << std::endl;
            }
            else
            {
                std::cout << "  [" << numberToken << "] " << translatedLabel << std::endl;
            }
        }
        else if (!option.isEnabled())
        {
            MenuFrame::lockedOption(option.getNumber(), translatedLabel);
        }
        else
        {
            MenuFrame::option(option.getNumber(), TerminalColorizer::colorize(translatedLabel));
        }

        if (shouldShowHintForOption(option, screenId))
        {
            MenuFrame::hint(UiLocalizationSystem::translate(option.getHint()));
        }

        // FR: espace visuel entre deux choix (plus compact quand les indications sont sur null).
        // EN: keep a visual gap between options (tighter when hints are disabled).
        if (activeHintFrequency != "null" || shouldShowHintForOption(option, screenId))
        {
            std::cout << std::endl;
        }
    }

    void renderMenuScreenWithHighlight(
        const MenuScreen& screen,
        bool showPrompt,
        bool useHighlight,
        int highlightedOptionNumber,
        const std::string& typedBuffer,
        const std::string& statusNotice,
        bool hasPaginationArrows
    )
    {
        TerminalColorizer::ScopedContext colorGuard(TerminalColorizer::inferContextForScreenId(screen.getScreenId()));
        if (GuiDebugExporter::isEnabled())
        {
            if (!showPrompt &&
                screen.getInputMode() == "choice" &&
                screen.getOptions().empty())
            {
                MenuScreen guiScreen = screen;
                guiScreen.setContinueInput("Appuie sur Entrée pour continuer.");
                GuiDebugExporter::exportMenu(guiScreen);
            }
            else
            {
                GuiDebugExporter::exportMenu(screen);
            }
        }

        MenuFrame::title(UiLocalizationSystem::translate(screen.getTitle()));

        for (const std::string& subtitle : screen.getSubtitles())
        {
            MenuFrame::subtitle(UiLocalizationSystem::translate(subtitle));
        }

        if (!screen.getSubtitles().empty() && (!screen.getLines().empty() || !screen.getOptions().empty()))
        {
            MenuFrame::separator();
        }

        for (const std::string& line : screen.getLines())
        {
            std::cout << TerminalColorizer::colorize(UiLocalizationSystem::translate(line)) << std::endl;
        }

        if (!screen.getLines().empty() && !screen.getOptions().empty())
        {
            MenuFrame::separator();
        }

        std::vector<MenuOption> utilityOptions;

        for (const MenuOption& option : screen.getOptions())
        {
            if (isOutOfCombatUtilityOption(option))
            {
                utilityOptions.push_back(option);
                continue;
            }

            renderOptionLine(option, screen.getScreenId(), useHighlight && option.getNumber() == highlightedOptionNumber);
        }

        if (!utilityOptions.empty())
        {
            MenuFrame::separator();
            MenuFrame::subtitle(UiLocalizationSystem::translate("Accès rapides hors combat"));
            for (const MenuOption& option : utilityOptions)
            {
                renderOptionLine(option, screen.getScreenId(), useHighlight && option.getNumber() == highlightedOptionNumber);
            }
        }

        std::vector<std::string> contextualFooter;
        if (showPrompt && !screen.getOptions().empty())
        {
            if (useHighlight)
            {
                contextualFooter.push_back(
                    hasPaginationArrows
                        ? "Clavier : Flèches Haut/Bas + Entrée | Gauche/Droite = pages | ou tape un numéro"
                        : "Clavier : Flèches Haut/Bas + Entrée | ou tape un numéro (0 / Échap = retour)"
                );
            }
            if (!footerMentionsShortcuts(screen.getFooterLines()))
            {
                if (activeHintFrequency == "normal" || activeHintFrequency == "forte")
                {
                    contextualFooter.push_back("Raccourcis : 0 / retour = précédent | ? / aide = choix valides");
                }
                if (activeHintFrequency == "forte")
                {
                    int lockedCount = 0;
                    for (const MenuOption& option : screen.getOptions())
                    {
                        if (!option.isEnabled()) ++lockedCount;
                    }
                    std::string extraLine = std::string("Affichage combat actif : ")
                        + (activeConciseCombatDisplay ? "concis" : "détaillé")
                        + " | Indications : forte";
                    if (lockedCount > 0)
                    {
                        extraLine += " | " + std::to_string(lockedCount) + " option(s) verrouillée(s)";
                    }
                    contextualFooter.push_back(extraLine);
                }
            }
        }

        if (!screen.getFooterLines().empty() || !contextualFooter.empty())
        {
            MenuFrame::separator();
            for (const std::string& line : screen.getFooterLines())
            {
                std::cout << TerminalColorizer::colorize(UiLocalizationSystem::translate(line)) << std::endl;
            }
            for (const std::string& line : contextualFooter)
            {
                MenuFrame::hint(UiLocalizationSystem::translate(line));
            }
        }

        MenuFrame::end();

        if (!statusNotice.empty())
        {
            std::cout << TerminalColorizer::colorize(statusNotice) << std::endl;
        }

        if (showPrompt)
        {
            MenuFrame::prompt();
            if (!typedBuffer.empty())
            {
                std::cout << typedBuffer << std::flush;
            }
        }
    }

    int runInteractiveArrowMenuLoop(
        const MenuScreen& screen,
        const std::vector<int>& allowedChoices,
        const std::string& invalidMessage,
        bool allowDisabledOptions
    )
    {
        // Build ordered selectable options matching visual order (normal options first, utility options second)
        std::vector<MenuOption> rawOrderedOptions;
        rawOrderedOptions.reserve(screen.getOptions().size());
        for (const MenuOption& option : screen.getOptions())
        {
            if (!isOutOfCombatUtilityOption(option)) rawOrderedOptions.push_back(option);
        }
        for (const MenuOption& option : screen.getOptions())
        {
            if (isOutOfCombatUtilityOption(option)) rawOrderedOptions.push_back(option);
        }

        int manualPrevPageOption = -1;
        int manualNextPageOption = -1;
        for (const MenuOption& option : rawOrderedOptions)
        {
            if (manualPrevPageOption < 0 && isPreviousPageOption(screen, option)) manualPrevPageOption = option.getNumber();
            if (manualNextPageOption < 0 && isNextPageOption(screen, option)) manualNextPageOption = option.getNumber();
        }
        const bool alreadyManuallyPaginated =
            screen.getTotalPages() > 1 || manualPrevPageOption >= 0 || manualNextPageOption >= 0;

        // Classify regular options (1..N sequential, < 50) vs pinned 0 (Retour) vs special options (50+, gaps >= 4, or bottom utility bar on non-utility screens).
        bool hasNonUtilityRegular = false;
        for (const MenuOption& option : rawOrderedOptions)
        {
            if (option.getNumber() >= 1 && option.getNumber() < 50 && !isOutOfCombatUtilityOption(option))
            {
                hasNonUtilityRegular = true;
                break;
            }
        }

        bool hasZeroOption = false;
        MenuOption zeroOption(0, "Retour", "", true, "back");
        std::vector<MenuOption> regularOptions;
        std::vector<MenuOption> specialOptions;
        int lastRegularNumber = 0;
        bool gapDetected = false;
        for (const MenuOption& option : rawOrderedOptions)
        {
            const int num = option.getNumber();
            if (num == 0 && !hasZeroOption)
            {
                hasZeroOption = true;
                zeroOption = option;
                continue;
            }
            const bool isSeparateUtilityBar = hasNonUtilityRegular && isOutOfCombatUtilityOption(option);
            if (!isSeparateUtilityBar && !gapDetected && num >= 1 && num < 50)
            {
                if (lastRegularNumber > 0 && (num - lastRegularNumber) >= 4)
                {
                    gapDetected = true;
                    specialOptions.push_back(option);
                }
                else
                {
                    regularOptions.push_back(option);
                    lastRegularNumber = num;
                }
            }
            else
            {
                specialOptions.push_back(option);
            }
        }

        const bool autoPaginated = !alreadyManuallyPaginated && regularOptions.size() > kAutoPageMaxRegular;
        const std::size_t totalAutoPages = autoPaginated
            ? ((regularOptions.size() + kAutoPageMaxRegular - 1) / kAutoPageMaxRegular)
            : 1;
        std::size_t currentAutoPage = 0;

        MenuScreen activeScreen = screen;
        std::vector<MenuOption> orderedOptions = rawOrderedOptions;
        std::map<int, int> displayToActualNumber;

        auto pickDefaultSelectedIndex = [&](const std::vector<MenuOption>& opts) -> std::size_t {
            for (std::size_t i = 0; i < opts.size(); ++i)
            {
                const int num = opts[i].getNumber();
                if ((allowDisabledOptions || opts[i].isEnabled())
                    && num != 0
                    && num != kAutoPrevSentinel
                    && num != kAutoNextSentinel)
                {
                    return i;
                }
            }
            for (std::size_t i = 0; i < opts.size(); ++i)
            {
                if (allowDisabledOptions || opts[i].isEnabled())
                {
                    return i;
                }
            }
            return 0;
        };

        auto rebuildAutoPage = [&]() {
            displayToActualNumber.clear();
            if (!autoPaginated)
            {
                activeScreen = screen;
                orderedOptions = rawOrderedOptions;
                for (const MenuOption& opt : orderedOptions)
                {
                    displayToActualNumber[opt.getNumber()] = opt.getNumber();
                }
                return;
            }

            const std::size_t startIdx = currentAutoPage * kAutoPageMaxRegular;
            const std::size_t endIdx = std::min(regularOptions.size(), startIdx + kAutoPageMaxRegular);
            const std::size_t sliceCount = (endIdx > startIdx) ? (endIdx - startIdx) : 0;

            MenuScreen pageScreen(screen.getTitle(), screen.getScreenId());
            for (const std::string& sub : screen.getSubtitles())
            {
                pageScreen.addSubtitle(sub);
            }
            pageScreen.addSubtitle(
                "Page " + std::to_string(currentAutoPage + 1) + " / " + std::to_string(totalAutoPages)
                + "  |  Choix 1-" + std::to_string(sliceCount)
                + (hasZeroOption ? " (0 = retour)" : "")
                + "  |  Flèches Gauche/Droite pour changer de page"
            );
            for (const std::string& line : screen.getLines())
            {
                pageScreen.addLine(line);
            }
            for (const std::string& footer : screen.getFooterLines())
            {
                pageScreen.addFooterLine(footer);
            }
            pageScreen.setPagination(currentAutoPage + 1, totalAutoPages);

            if (hasZeroOption)
            {
                pageScreen.addOption(
                    0,
                    zeroOption.getLabel(),
                    zeroOption.getHint(),
                    zeroOption.isEnabled(),
                    zeroOption.getActionId(),
                    zeroOption.getItemData()
                );
                displayToActualNumber[0] = 0;
            }

            for (std::size_t i = startIdx; i < endIdx; ++i)
            {
                const int displayNum = static_cast<int>(i - startIdx + 1);
                const MenuOption& orig = regularOptions[i];
                pageScreen.addOption(
                    displayNum,
                    orig.getLabel(),
                    orig.getHint(),
                    orig.isEnabled(),
                    orig.getActionId(),
                    orig.getItemData()
                );
                displayToActualNumber[displayNum] = orig.getNumber();
            }

            if (currentAutoPage > 0)
            {
                pageScreen.addOption(
                    kAutoPrevSentinel,
                    "Page précédente (" + std::to_string(currentAutoPage) + "/" + std::to_string(totalAutoPages) + ")",
                    "Afficher les choix précédents (ou Flèche Gauche / <).",
                    true,
                    "auto.page.previous"
                );
            }
            if (currentAutoPage + 1 < totalAutoPages)
            {
                pageScreen.addOption(
                    kAutoNextSentinel,
                    "Page suivante (" + std::to_string(currentAutoPage + 2) + "/" + std::to_string(totalAutoPages) + ")",
                    "Voir la suite des choix (ou Flèche Droite / >).",
                    true,
                    "auto.page.next"
                );
            }

            for (const MenuOption& spec : specialOptions)
            {
                pageScreen.addOption(
                    spec.getNumber(),
                    spec.getLabel(),
                    spec.getHint(),
                    spec.isEnabled(),
                    spec.getActionId(),
                    spec.getItemData()
                );
                displayToActualNumber[spec.getNumber()] = spec.getNumber();
            }

            activeScreen = pageScreen;
            orderedOptions.clear();
            for (const MenuOption& opt : activeScreen.getOptions())
            {
                if (!isOutOfCombatUtilityOption(opt)) orderedOptions.push_back(opt);
            }
            for (const MenuOption& opt : activeScreen.getOptions())
            {
                if (isOutOfCombatUtilityOption(opt)) orderedOptions.push_back(opt);
            }
        };

        rebuildAutoPage();
        const bool hasPaginationArrows = autoPaginated || manualPrevPageOption >= 0 || manualNextPageOption >= 0;
        std::size_t selectedIndex = pickDefaultSelectedIndex(orderedOptions);

        std::string typedBuffer;
        std::string statusNotice;
        bool needsRedraw = true;
        bool forceFullClear = false;
        bool hasDrawnOnce = false;
        int lastVisualRows = 0;

        auto drawCurrentMenu = [&]() {
            std::ostringstream buffer;
            std::streambuf* savedBuf = std::cout.rdbuf(buffer.rdbuf());
            try
            {
                renderMenuScreenWithHighlight(
                    activeScreen,
                    true,
                    true,
                    orderedOptions[selectedIndex].getNumber(),
                    typedBuffer,
                    statusNotice,
                    hasPaginationArrows
                );
            }
            catch (...)
            {
                std::cout.rdbuf(savedBuf);
                throw;
            }
            std::cout.rdbuf(savedBuf);

            const std::string rendered = buffer.str();
            const int termW = Console::terminalWidth();
            const int termH = Console::terminalHeight();
            const int rows = countVisualRows(rendered, termW);

            if (hasDrawnOnce)
            {
                if (!forceFullClear && Console::isAnsiStylingEnabled())
                {
                    if (lastVisualRows > 0 && lastVisualRows < termH - 1)
                    {
                        std::cout << "\r\033[" << lastVisualRows << "A\033[J";
                    }
                    else
                    {
                        // Menu taller than terminal viewport: overwrite in-place from top-left
                        // without spawning system("clear") or spamming terminal scrollback.
                        std::cout << "\033[H\033[J";
                    }
                }
                else
                {
                    Console::clear();
                }
            }
            std::cout << rendered << std::flush;
            hasDrawnOnce = true;
            forceFullClear = false;
            lastVisualRows = rows;
        };

        auto goToAutoPage = [&](std::size_t nextPage) {
            currentAutoPage = nextPage;
            typedBuffer.clear();
            statusNotice.clear();
            rebuildAutoPage();
            selectedIndex = pickDefaultSelectedIndex(orderedOptions);
            needsRedraw = true;
        };

        while (true)
        {
            if (needsRedraw)
            {
                drawCurrentMenu();
                needsRedraw = false;
            }

            char ch = '\0';
            const ConsoleMenuKey key = Console::readInteractiveMenuKey(ch);
            if (key == ConsoleMenuKey::CtrlC)
            {
                RuntimeLog::recordInput("key", "Ctrl+C", screen.getScreenId());
                Console::handleInteractiveInterruptPrompt(false);
                forceFullClear = true;
                statusNotice = "Reprise de la partie.";
                needsRedraw = true;
                continue;
            }
            if (key == ConsoleMenuKey::CtrlD)
            {
                RuntimeLog::recordInput("key", "Ctrl+D", screen.getScreenId());
                Console::handleInteractiveInterruptPrompt(true);
                forceFullClear = true;
                statusNotice = "Reprise de la partie.";
                needsRedraw = true;
                continue;
            }
            if (key == ConsoleMenuKey::Escape)
            {
                RuntimeLog::recordInput("key", "Escape", screen.getScreenId());
                if (!typedBuffer.empty())
                {
                    typedBuffer.clear();
                    needsRedraw = true;
                    continue;
                }
                if (hasAllowedChoice(allowedChoices, 0))
                {
                    std::cout << std::endl;
                    RuntimeLog::recordAction("menu_choice", screen.getScreenId() + " -> 0 (Escape)");
                    return 0;
                }
                continue;
            }
            if (key == ConsoleMenuKey::Up)
            {
                typedBuffer.clear();
                statusNotice.clear();
                if (!orderedOptions.empty())
                {
                    selectedIndex = (selectedIndex == 0) ? (orderedOptions.size() - 1) : (selectedIndex - 1);
                }
                needsRedraw = true;
                continue;
            }
            if (key == ConsoleMenuKey::Down)
            {
                typedBuffer.clear();
                statusNotice.clear();
                if (!orderedOptions.empty())
                {
                    selectedIndex = (selectedIndex + 1) % orderedOptions.size();
                }
                needsRedraw = true;
                continue;
            }
            if (key == ConsoleMenuKey::Left)
            {
                if (autoPaginated)
                {
                    if (currentAutoPage > 0)
                    {
                        RuntimeLog::recordInput("key", "Left->AutoPrevPage", screen.getScreenId());
                        goToAutoPage(currentAutoPage - 1);
                    }
                    continue;
                }
                if (manualPrevPageOption >= 0)
                {
                    RuntimeLog::recordInput("key", "Left->PrevPage", screen.getScreenId());
                    std::cout << std::endl;
                    return manualPrevPageOption;
                }
                continue;
            }
            if (key == ConsoleMenuKey::Right)
            {
                if (autoPaginated)
                {
                    if (currentAutoPage + 1 < totalAutoPages)
                    {
                        RuntimeLog::recordInput("key", "Right->AutoNextPage", screen.getScreenId());
                        goToAutoPage(currentAutoPage + 1);
                    }
                    continue;
                }
                if (manualNextPageOption >= 0)
                {
                    RuntimeLog::recordInput("key", "Right->NextPage", screen.getScreenId());
                    std::cout << std::endl;
                    return manualNextPageOption;
                }
                continue;
            }
            if (key == ConsoleMenuKey::Backspace)
            {
                if (!typedBuffer.empty())
                {
                    typedBuffer.pop_back();
                    std::cout << "\b \b" << std::flush;
                }
                continue;
            }
            if (key == ConsoleMenuKey::Character)
            {
                if (typedBuffer.size() < 24)
                {
                    typedBuffer.push_back(ch);
                    std::cout << ch << std::flush;
                }
                continue;
            }
            if (key == ConsoleMenuKey::Enter)
            {
                const std::string command = normalizeMenuCommand(typedBuffer);
                typedBuffer.clear();

                // Empty buffer -> validate currently highlighted option!
                if (command.empty())
                {
                    const MenuOption& currentOpt = orderedOptions[selectedIndex];
                    if (autoPaginated && currentOpt.getNumber() == kAutoPrevSentinel)
                    {
                        if (currentAutoPage > 0)
                        {
                            RuntimeLog::recordInput("key", "Enter->AutoPrevPage", screen.getScreenId());
                            goToAutoPage(currentAutoPage - 1);
                        }
                        continue;
                    }
                    if (autoPaginated && currentOpt.getNumber() == kAutoNextSentinel)
                    {
                        if (currentAutoPage + 1 < totalAutoPages)
                        {
                            RuntimeLog::recordInput("key", "Enter->AutoNextPage", screen.getScreenId());
                            goToAutoPage(currentAutoPage + 1);
                        }
                        continue;
                    }

                    if (allowDisabledOptions || currentOpt.isEnabled())
                    {
                        std::cout << std::endl;
                        const auto mapped = displayToActualNumber.find(currentOpt.getNumber());
                        const int actualNumber = (mapped != displayToActualNumber.end()) ? mapped->second : currentOpt.getNumber();
                        RuntimeLog::recordAction("menu_choice", screen.getScreenId() + " -> " + std::to_string(actualNumber) + " (" + currentOpt.getLabel() + ")");
                        return actualNumber;
                    }
                    statusNotice = "Option indisponible — " + currentOpt.getLabel()
                        + (currentOpt.getHint().empty() ? "." : (" (" + currentOpt.getHint() + ")"));
                    needsRedraw = true;
                    continue;
                }

                if (autoPaginated && (command == "<" || command == "p" || command == "prec" || command == "precedent" || command == "prev"))
                {
                    if (currentAutoPage > 0)
                    {
                        goToAutoPage(currentAutoPage - 1);
                    }
                    else
                    {
                        statusNotice = "Tu es déjà sur la première page.";
                        needsRedraw = true;
                    }
                    continue;
                }
                if (autoPaginated && (command == ">" || command == "s" || command == "n" || command == "suiv" || command == "suivant" || command == "next"))
                {
                    if (currentAutoPage + 1 < totalAutoPages)
                    {
                        goToAutoPage(currentAutoPage + 1);
                    }
                    else
                    {
                        statusNotice = "Tu es déjà sur la dernière page.";
                        needsRedraw = true;
                    }
                    continue;
                }

                if ((command == "r" || command == "retour" || command == "back") && hasAllowedChoice(allowedChoices, 0))
                {
                    std::cout << std::endl;
                    RuntimeLog::recordAction("menu_choice", screen.getScreenId() + " -> 0 (" + command + ")");
                    return 0;
                }
                if (command == "?" || command == "aide" || command == "help")
                {
                    statusNotice = autoPaginated
                        ? ("Page " + std::to_string(currentAutoPage + 1) + "/" + std::to_string(totalAutoPages)
                           + " : tape 1-9 (0 = retour), < / > ou Flèches Gauche/Droite pour changer de page.")
                        : ("Choix disponibles : " + formatAllowedChoices(allowedChoices)
                           + " (Flèches Haut/Bas + Entrée, ou tape directement le numéro).");
                    needsRedraw = true;
                    continue;
                }

                std::istringstream stream(command);
                int typedChoice = 0;
                char extraCharacter = '\0';
                if (!(stream >> typedChoice) || (stream >> extraCharacter))
                {
                    statusNotice = invalidMessage;
                    needsRedraw = true;
                    continue;
                }

                int resolvedChoice = typedChoice;
                if (autoPaginated)
                {
                    const auto mapped = displayToActualNumber.find(typedChoice);
                    if (mapped != displayToActualNumber.end())
                    {
                        resolvedChoice = mapped->second;
                    }
                    else
                    {
                        statusNotice = "Numéro hors de cette page. Tape 1-9"
                            + std::string(hasZeroOption ? " (ou 0 pour revenir)" : "")
                            + ", ou change de page avec Flèches Gauche/Droite (< / >).";
                        needsRedraw = true;
                        continue;
                    }
                }

                if (std::find(allowedChoices.begin(), allowedChoices.end(), resolvedChoice) == allowedChoices.end())
                {
                    const auto declaredOption = std::find_if(
                        screen.getOptions().begin(),
                        screen.getOptions().end(),
                        [resolvedChoice](const MenuOption& option) { return option.getNumber() == resolvedChoice; }
                    );
                    if (declaredOption != screen.getOptions().end() && !declaredOption->isEnabled() && !allowDisabledOptions)
                    {
                        statusNotice = "Option indisponible — " + declaredOption->getLabel()
                            + (declaredOption->getHint().empty() ? "." : (" (" + declaredOption->getHint() + ")"));
                    }
                    else
                    {
                        statusNotice = invalidMessage + " Choix disponibles : " + formatAllowedChoices(allowedChoices) + ".";
                    }
                    needsRedraw = true;
                    continue;
                }

                std::cout << std::endl;
                RuntimeLog::recordAction("menu_choice", screen.getScreenId() + " -> " + std::to_string(resolvedChoice));
                return resolvedChoice;
            }
        }
    }
}

void TerminalInterface::setActiveHintFrequency(const std::string& frequency)
{
    activeHintFrequency = normalizeHintFrequencyValue(frequency);
}

const std::string& TerminalInterface::getActiveHintFrequency()
{
    return activeHintFrequency;
}

void TerminalInterface::setConciseCombatDisplay(bool concise)
{
    activeConciseCombatDisplay = concise;
}

bool TerminalInterface::isConciseCombatDisplay()
{
    return activeConciseCombatDisplay;
}

void TerminalInterface::syncDisplayPreferences(const std::string& hintFrequency, bool conciseCombatDisplay)
{
    setActiveHintFrequency(hintFrequency);
    setConciseCombatDisplay(conciseCombatDisplay);
}

void TerminalInterface::setOutOfCombatQuickMenuHandler(std::function<void()> handler)
{
    quickMenuOverlayHandlerState() = std::move(handler);
}

void TerminalInterface::clearOutOfCombatQuickMenuHandler()
{
    quickMenuOverlayHandlerState() = nullptr;
}

bool TerminalInterface::isOutOfCombatQuickMenuAvailable()
{
    return static_cast<bool>(quickMenuOverlayHandlerState())
        && !quickMenuOverlayActiveFlag()
        && !Console::isActiveCombatLocked();
}

void TerminalInterface::renderMenuScreen(const MenuScreen& screen, bool showPrompt)
{
    if (UiBridge::isActive())
    {
        UiBridge::renderScreen(screen, showPrompt);
        return;
    }
    renderMenuScreenWithHighlight(screen, showPrompt, false, -1, "", "", false);
}

int TerminalInterface::askMenuChoice(
    const MenuScreen& screen,
    int minChoice,
    int maxChoice,
    const std::string& invalidMessage
)
{
    if (UiBridge::isActive())
    {
        while (true)
        {
            const int chosen = UiBridge::askMenuChoice(screen, minChoice, maxChoice, invalidMessage, false, false);
            if (chosen == GlobalQuickMenuSentinel && isOutOfCombatQuickMenuAvailable())
            {
                invokeOutOfCombatQuickMenuHandler();
                Console::clear();
                continue;
            }
            return chosen;
        }
    }

    if (Console::isInteractiveArrowMenuAvailable() && !screen.getOptions().empty())
    {
        std::vector<int> allowedChoices;
        for (int n = minChoice; n <= maxChoice; ++n)
        {
            allowedChoices.push_back(n);
        }
        return runInteractiveArrowMenuLoop(screen, allowedChoices, invalidMessage, true);
    }

    renderMenuScreen(screen);

    while (true)
    {
        std::string line;
        if (!Console::readLine(line, true))
        {
            std::cin.clear();
            return (minChoice <= 0 && maxChoice >= 0) ? 0 : minChoice;
        }

        const std::string command = normalizeMenuCommand(line);
        if (command.empty())
        {
            std::cout << "Saisie vide. Choisis un nombre entre " << minChoice << " et " << maxChoice << " (ou ? pour l'aide)." << std::endl;
            MenuFrame::prompt();
            continue;
        }
        if ((command == "r" || command == "retour" || command == "back")
            && minChoice <= 0 && maxChoice >= 0)
        {
            Console::flushAvailableInputBuffer();
            return 0;
        }

        if (command == "?" || command == "aide" || command == "help")
        {
            std::cout << "Choisis un nombre entre " << minChoice << " et " << maxChoice << "." << std::endl;
            if (minChoice <= 0 && maxChoice >= 0)
            {
                std::cout << "Astuce : 0, r ou retour reviennent à l'écran précédent." << std::endl;
            }
            Console::waitForEnter();
            Console::clear();
            renderMenuScreen(screen);
            continue;
        }

        std::istringstream stream(line);
        int choice = 0;
        char extraCharacter = '\0';
        if (!(stream >> choice) || (stream >> extraCharacter) || choice < minChoice || choice > maxChoice)
        {
            std::cout << invalidMessage << " Valeurs autorisées : " << minChoice << " à " << maxChoice << "." << std::endl;
            MenuFrame::prompt();
            continue;
        }

        Console::flushAvailableInputBuffer();
        return choice;
    }
}


int TerminalInterface::askMenuChoiceFromOptions(
    const MenuScreen& screen,
    const std::string& invalidMessage,
    bool allowDisabledOptions
)
{
    if (UiBridge::isActive())
    {
        while (true)
        {
            const int chosen = UiBridge::askMenuChoice(screen, 0, 0, invalidMessage, true, allowDisabledOptions);
            if (chosen == GlobalQuickMenuSentinel && isOutOfCombatQuickMenuAvailable())
            {
                invokeOutOfCombatQuickMenuHandler();
                Console::clear();
                continue;
            }
            return chosen;
        }
    }

    std::vector<int> allowedChoices;

    for (const MenuOption& option : screen.getOptions())
    {
        if (allowDisabledOptions || option.isEnabled())
        {
            allowedChoices.push_back(option.getNumber());
        }
    }

    if (Console::isInteractiveArrowMenuAvailable() && !screen.getOptions().empty())
    {
        return runInteractiveArrowMenuLoop(screen, allowedChoices, invalidMessage, allowDisabledOptions);
    }

    renderMenuScreen(screen);

    while (true)
    {
        std::string line;

        if (!Console::readLine(line, true))
        {
            std::cin.clear();
            std::cout << "Entrée interrompue. Retour appliqué." << std::endl;
            return 0;
        }

        const std::string command = normalizeMenuCommand(line);
        if (command.empty())
        {
            std::cout << "Saisie vide. Choix disponibles : " << formatAllowedChoices(allowedChoices) << " (ou ? pour l'aide)." << std::endl;
            MenuFrame::prompt();
            continue;
        }
        if ((command == "r" || command == "retour" || command == "back") && hasAllowedChoice(allowedChoices, 0))
        {
            Console::flushAvailableInputBuffer();
            return 0;
        }

        if (command == "?" || command == "aide" || command == "help")
        {
            std::cout << "Choix disponibles : " << formatAllowedChoices(allowedChoices) << "." << std::endl;
            if (hasAllowedChoice(allowedChoices, 0))
            {
                std::cout << "Astuce : 0, r ou retour reviennent à l'écran précédent." << std::endl;
            }
            std::cout << "Le menu est réaffiché pour retrouver les descriptions." << std::endl;
            Console::waitForEnter();
            Console::clear();
            renderMenuScreen(screen);
            continue;
        }

        std::istringstream stream(line);
        int choice = 0;
        char extraCharacter = '\0';

        if (!(stream >> choice) || (stream >> extraCharacter))
        {
            std::cout << invalidMessage << " Choix disponibles : " << formatAllowedChoices(allowedChoices) << "." << std::endl;
            MenuFrame::prompt();
            continue;
        }

        if (std::find(allowedChoices.begin(), allowedChoices.end(), choice) == allowedChoices.end())
        {
            const auto declaredOption = std::find_if(
                screen.getOptions().begin(),
                screen.getOptions().end(),
                [choice](const MenuOption& option)
                {
                    return option.getNumber() == choice;
                }
            );

            if (declaredOption != screen.getOptions().end() && !declaredOption->isEnabled() && !allowDisabledOptions)
            {
                std::cout << "Option indisponible — " << declaredOption->getLabel() << "." << std::endl;
                if (!declaredOption->getHint().empty())
                {
                    std::cout << declaredOption->getHint() << std::endl;
                }
                else
                {
                    std::cout << "Cette action demande une condition qui n'est pas encore remplie." << std::endl;
                }
            }
            else
            {
                std::cout << invalidMessage << " Choix disponibles : " << formatAllowedChoices(allowedChoices) << "." << std::endl;
            }

            MenuFrame::prompt();
            continue;
        }

        Console::flushAvailableInputBuffer();
        return choice;
    }
}
