// EN: MenuFrame.cpp centralizes terminal menu framing with safe TTY-only ANSI styling.
// FR: MenuFrame.cpp centralise l'encadrement des menus terminal avec un style ANSI sûr (actif uniquement sur TTY réel).

#include "interface/menu/common/MenuFrame.hpp"

#include "core/Console.hpp"
#include "core/UiLocalizationSystem.hpp"

#include <iostream>

namespace
{
    // EN: Restores foreground weight and bright white text without resetting the active theme background.
    // FR: Restaure l'épaisseur et le blanc vif sans casser la couleur de fond du thème actif (normal ou combat).
    const char* fgReset()
    {
        return "\033[22;97m";
    }
}

void MenuFrame::title(const std::string& text)
{
    if (Console::isAnsiStylingEnabled())
    {
        std::cout << "\033[1;93m========== " << text << " ==========" << fgReset() << std::endl;
        return;
    }

    std::cout << "========== " << text << " ==========" << std::endl;
}

void MenuFrame::subtitle(const std::string& text)
{
    if (Console::isAnsiStylingEnabled())
    {
        std::cout << "\033[36m" << text << fgReset() << std::endl;
        return;
    }

    std::cout << text << std::endl;
}

void MenuFrame::separator()
{
    if (Console::isAnsiStylingEnabled())
    {
        std::cout << "\033[90m--------------------------------------------------" << fgReset() << std::endl;
        return;
    }

    std::cout << "----------------------------------------" << std::endl;
}

void MenuFrame::option(int number, const std::string& label)
{
    if (Console::isAnsiStylingEnabled())
    {
        const char* numberColor = (number == 0) ? "\033[1;90m" : "\033[1;96m";
        std::cout << numberColor << "[" << number << "]" << fgReset() << " " << label << std::endl;
        return;
    }

    std::cout << number << " : " << label << std::endl;
}

void MenuFrame::lockedOption(int number, const std::string& label)
{
    const std::string lockedTag = UiLocalizationSystem::translate("[Verrouillé]");
    if (Console::isAnsiStylingEnabled())
    {
        std::cout << "\033[90m[" << number << "] " << lockedTag << " " << label << fgReset() << std::endl;
        return;
    }

    std::cout << number << " : " << lockedTag << " " << label << std::endl;
}

void MenuFrame::hint(const std::string& text)
{
    if (Console::isAnsiStylingEnabled())
    {
        std::cout << "\033[38;5;250m    " << text << fgReset() << std::endl;
        return;
    }

    std::cout << "    " << text << std::endl;
}

void MenuFrame::backOption(const std::string& label)
{
    option(0, label);
}

void MenuFrame::prompt()
{
    const std::string promptLabel = UiLocalizationSystem::translate("Réponse : ");
    std::cout << std::endl;
    if (Console::isAnsiStylingEnabled())
    {
        std::cout << "\033[1;92m" << promptLabel << fgReset() << std::flush;
        return;
    }

    std::cout << promptLabel;
}

void MenuFrame::end()
{
    if (Console::isAnsiStylingEnabled())
    {
        std::cout << "\033[1;93m==================================================" << fgReset() << std::endl;
        return;
    }

    std::cout << "========================================" << std::endl;
}
