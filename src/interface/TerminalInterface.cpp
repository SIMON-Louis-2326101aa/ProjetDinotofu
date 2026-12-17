// EN: TerminalInterface.cpp renders shared interface models in the current terminal UI.
// FR: TerminalInterface.cpp rend les modèles d'interface partagés dans l'interface terminal actuelle.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#include "interface/TerminalInterface.hpp"

#include "core/Console.hpp"
#include "core/UiLocalizationSystem.hpp"
#include "interface/menu/common/MenuFrame.hpp"
#include "interface/GuiDebugExporter.hpp"
#include "interface/TerminalColorizer.hpp"

#include <algorithm>
#include <cctype>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace
{
    std::string activeHintFrequency = "faible";
    bool activeConciseCombatDisplay = false;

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

    bool isPreviousPageOption(const MenuOption& option)
    {
        if (!option.isEnabled()) return false;
        const std::string id = normalizeMenuCommand(option.getActionId());
        const std::string lbl = normalizeMenuCommand(option.getLabel());
        return id.find("previous_page") != std::string::npos
            || id.find("page.previous") != std::string::npos
            || id.rfind(".prev") == (id.size() >= 5 ? id.size() - 5 : std::string::npos)
            || lbl.find("pagepr") != std::string::npos
            || lbl.find("previouspage") != std::string::npos;
    }

    bool isNextPageOption(const MenuOption& option)
    {
        if (!option.isEnabled()) return false;
        const std::string id = normalizeMenuCommand(option.getActionId());
        const std::string lbl = normalizeMenuCommand(option.getLabel());
        return id.find("next_page") != std::string::npos
            || id.find("page.next") != std::string::npos
            || id.rfind(".next") == (id.size() >= 5 ? id.size() - 5 : std::string::npos)
            || lbl.find("pagesuiv") != std::string::npos
            || lbl.find("nextpage") != std::string::npos;
    }

    void renderOptionLine(const MenuOption& option, const std::string& screenId, bool highlighted = false)
    {
        const std::string translatedLabel = UiLocalizationSystem::translate(option.getLabel());
        if (highlighted)
        {
            const bool ansi = Console::isAnsiStylingEnabled();
            if (!option.isEnabled())
            {
                if (ansi)
                {
                    std::cout << "\033[1;7;90m > [" << option.getNumber() << "] " << translatedLabel
                              << " " << UiLocalizationSystem::translate("[Verrouillé]") << " \033[0m" << std::endl;
                }
                else
                {
                    std::cout << "> " << option.getNumber() << " : " << translatedLabel
                              << " " << UiLocalizationSystem::translate("[Verrouillé]") << std::endl;
                }
            }
            else
            {
                if (ansi)
                {
                    std::cout << "\033[1;7;96m > [" << option.getNumber() << "] " << translatedLabel << " \033[0m" << std::endl;
                }
                else
                {
                    std::cout << "> " << option.getNumber() << " : " << translatedLabel << std::endl;
                }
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
        std::vector<MenuOption> orderedOptions;
        orderedOptions.reserve(screen.getOptions().size());
        for (const MenuOption& option : screen.getOptions())
        {
            if (!isOutOfCombatUtilityOption(option)) orderedOptions.push_back(option);
        }
        for (const MenuOption& option : screen.getOptions())
        {
            if (isOutOfCombatUtilityOption(option)) orderedOptions.push_back(option);
        }

        int prevPageOption = -1;
        int nextPageOption = -1;
        for (const MenuOption& option : orderedOptions)
        {
            if (prevPageOption < 0 && isPreviousPageOption(option)) prevPageOption = option.getNumber();
            if (nextPageOption < 0 && isNextPageOption(option)) nextPageOption = option.getNumber();
        }
        const bool hasPaginationArrows = (prevPageOption >= 0 || nextPageOption >= 0);

        // Start highlight on the first enabled non-back option (fallback to first enabled option)
        std::size_t selectedIndex = 0;
        bool foundInitial = false;
        for (std::size_t i = 0; i < orderedOptions.size(); ++i)
        {
            if ((allowDisabledOptions || orderedOptions[i].isEnabled()) && orderedOptions[i].getNumber() != 0)
            {
                selectedIndex = i;
                foundInitial = true;
                break;
            }
        }
        if (!foundInitial)
        {
            for (std::size_t i = 0; i < orderedOptions.size(); ++i)
            {
                if (allowDisabledOptions || orderedOptions[i].isEnabled())
                {
                    selectedIndex = i;
                    break;
                }
            }
        }

        std::string typedBuffer;
        std::string statusNotice;
        bool needsRedraw = true;

        while (true)
        {
            if (needsRedraw)
            {
                renderMenuScreenWithHighlight(
                    screen,
                    true,
                    true,
                    orderedOptions[selectedIndex].getNumber(),
                    typedBuffer,
                    statusNotice,
                    hasPaginationArrows
                );
                needsRedraw = false;
            }

            char ch = '\0';
            const ConsoleMenuKey key = Console::readInteractiveMenuKey(ch);
            if (key == ConsoleMenuKey::CtrlC)
            {
                Console::handleInteractiveInterruptPrompt();
                Console::clear();
                statusNotice = "Reprise de la partie.";
                needsRedraw = true;
                continue;
            }
            if (key == ConsoleMenuKey::CtrlD)
            {
                Console::notifyInteractiveCtrlDBlocked();
                Console::clear();
                statusNotice = "[Ctrl+D] Fin de saisie ignorée. Utilise 0 / Échap pour revenir ou Ctrl+C pour quitter proprement.";
                needsRedraw = true;
                continue;
            }
            if (key == ConsoleMenuKey::Escape)
            {
                if (!typedBuffer.empty())
                {
                    typedBuffer.clear();
                    Console::clear();
                    needsRedraw = true;
                    continue;
                }
                if (hasAllowedChoice(allowedChoices, 0))
                {
                    std::cout << std::endl;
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
                Console::clear();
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
                Console::clear();
                needsRedraw = true;
                continue;
            }
            if (key == ConsoleMenuKey::Left)
            {
                if (prevPageOption >= 0)
                {
                    std::cout << std::endl;
                    return prevPageOption;
                }
                continue;
            }
            if (key == ConsoleMenuKey::Right)
            {
                if (nextPageOption >= 0)
                {
                    std::cout << std::endl;
                    return nextPageOption;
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
                std::cout << std::endl;
                const std::string command = normalizeMenuCommand(typedBuffer);
                typedBuffer.clear();

                // Empty buffer -> validate currently highlighted option!
                if (command.empty())
                {
                    const MenuOption& currentOpt = orderedOptions[selectedIndex];
                    if (allowDisabledOptions || currentOpt.isEnabled())
                    {
                        return currentOpt.getNumber();
                    }
                    Console::clear();
                    statusNotice = "Option indisponible — " + currentOpt.getLabel()
                        + (currentOpt.getHint().empty() ? "." : (" (" + currentOpt.getHint() + ")"));
                    needsRedraw = true;
                    continue;
                }

                if ((command == "r" || command == "retour" || command == "back") && hasAllowedChoice(allowedChoices, 0))
                {
                    return 0;
                }
                if (command == "?" || command == "aide" || command == "help")
                {
                    Console::clear();
                    statusNotice = "Choix disponibles : " + formatAllowedChoices(allowedChoices)
                        + " (Flèches Haut/Bas + Entrée, ou tape directement le numéro).";
                    needsRedraw = true;
                    continue;
                }

                std::istringstream stream(command);
                int choice = 0;
                char extraCharacter = '\0';
                if (!(stream >> choice) || (stream >> extraCharacter))
                {
                    Console::clear();
                    statusNotice = invalidMessage + " Choix disponibles : " + formatAllowedChoices(allowedChoices) + ".";
                    needsRedraw = true;
                    continue;
                }

                if (std::find(allowedChoices.begin(), allowedChoices.end(), choice) == allowedChoices.end())
                {
                    const auto declaredOption = std::find_if(
                        screen.getOptions().begin(),
                        screen.getOptions().end(),
                        [choice](const MenuOption& option) { return option.getNumber() == choice; }
                    );
                    Console::clear();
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

                return choice;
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

void TerminalInterface::renderMenuScreen(const MenuScreen& screen, bool showPrompt)
{
    renderMenuScreenWithHighlight(screen, showPrompt, false, -1, "", "", false);
}

int TerminalInterface::askMenuChoice(
    const MenuScreen& screen,
    int minChoice,
    int maxChoice,
    const std::string& invalidMessage
)
{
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
