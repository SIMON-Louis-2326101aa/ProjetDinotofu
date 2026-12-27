// EN: TerminalInterface.hpp renders shared interface models in the terminal and manages active verbosity preferences.
// FR: TerminalInterface.hpp rend les modèles d'interface partagés en terminal et gère les préférences actives de verbosité.

#ifndef INCLUDE_INTERFACE_TERMINALINTERFACE_HPP
#define INCLUDE_INTERFACE_TERMINALINTERFACE_HPP

#include "interface/model/MenuScreen.hpp"

#include <functional>
#include <string>

class TerminalInterface
{
public:
    static constexpr int GlobalQuickMenuSentinel = -9090;

    // EN: Updates active terminal hint frequency ("null", "faible", "normal", "forte") and combat display verbosity.
    // FR: Met à jour la fréquence active des indications ("null", "faible", "normal", "forte") et le mode d'affichage combat.
    static void setActiveHintFrequency(const std::string& frequency);
    static const std::string& getActiveHintFrequency();
    static void setConciseCombatDisplay(bool concise);
    static bool isConciseCombatDisplay();
    static void syncDisplayPreferences(const std::string& hintFrequency, bool conciseCombatDisplay);

    static void setOutOfCombatQuickMenuHandler(std::function<void()> handler);
    static void clearOutOfCombatQuickMenuHandler();
    static bool isOutOfCombatQuickMenuAvailable();

    static void renderMenuScreen(const MenuScreen& screen, bool showPrompt = true);
    static int askMenuChoice(
        const MenuScreen& screen,
        int minChoice,
        int maxChoice,
        const std::string& invalidMessage = "Choix invalide."
    );

    // EN: asks only for one of the real options declared in the screen.
    // FR: demande uniquement une des vraies options déclarées dans l'écran.
    static int askMenuChoiceFromOptions(
        const MenuScreen& screen,
        const std::string& invalidMessage = "Choix invalide.",
        bool allowDisabledOptions = false
    );
};

#endif
