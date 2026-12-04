// EN: QuestGuildSubmenusSupport.hpp declares Hestia guild preparation and bounty/crime guild submenus extracted from QuestMenu.
// FR: QuestGuildSubmenusSupport.hpp déclare les sous-menus de guilde (préparation d'Hestia, garde des primes, crimes) extraits de QuestMenu.

#ifndef DINOTOFU_QUEST_GUILD_SUBMENUS_SUPPORT_HPP
#define DINOTOFU_QUEST_GUILD_SUBMENUS_SUPPORT_HPP

#include "entity/Player.hpp"

namespace QuestGuildSubmenusSupport
{
    // EN: Returns true when Hestia is eligible for gear/class preparation at the guild.
    // FR: Renvoie vrai lorsque Hestia peut préparer son équipement ou sa classe à la guilde.
    bool hestiaCanBePreparedAtGuild(const Player& player);

    // EN: Opens the guild preparation menu for Hestia's class, weapon style, and armor style.
    // FR: Ouvre le menu de préparation d'Hestia à la guilde (classe, style d'arme et d'armure).
    void openHestiaPreparationAtGuild(Player& player);

    // EN: Opens the bounty prisoner custody menu at the guild.
    // FR: Ouvre le menu de gestion des cibles de prime en garde à la guilde.
    void openBountyCustodyMenu(Player& player);

    // EN: Opens local crime network opportunities accessible from the current city.
    // FR: Ouvre les opportunités criminelles locales accessibles depuis la ville courante.
    void openCrimeLocalOpportunitiesMenu(Player& player);

    // EN: Opens the regional aftermath report for resolved bounty hunts.
    // FR: Ouvre le bilan des conséquences régionales des primes résolues.
    void openBountyAftermathMenu(Player& player);
}

#endif
