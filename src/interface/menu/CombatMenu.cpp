// EN: CombatMenu.cpp builds combat turn menus, respecting the player's concise or detailed combat display preference.
// FR: CombatMenu.cpp construit les menus de tour de combat en respectant le mode concis ou détaillé du joueur.

#include "interface/menu/CombatMenu.hpp"

#include "interface/TerminalInterface.hpp"
#include "interface/menu/common/MessageScreen.hpp"
#include "entity/Player.hpp"

#include <sstream>
#include <string>
#include <vector>

namespace
{
    std::string activeCombatStatusSummary(const Entity& entity, bool concise)
    {
        std::vector<std::string> statuses;
        if (entity.isInDefensePosture()) statuses.push_back("garde : " + entity.getDefensePostureLabel());
        if (entity.hasBurning()) statuses.push_back("brûlure");
        if (entity.hasPoison()) statuses.push_back("poison");
        if (entity.hasFrost()) statuses.push_back("givre");
        if (entity.hasShock()) statuses.push_back("choc");
        if (entity.hasBleeding()) statuses.push_back("saignement");
        if (entity.hasEntanglement()) statuses.push_back("entrave");
        if (entity.hasWeakening()) statuses.push_back("affaiblissement");
        if (entity.hasVulnerability()) statuses.push_back("vulnérabilité");
        if (entity.hasNextHitVulnerability()) statuses.push_back("prochain impact aggravé");
        if (entity.hasElementalWard()) statuses.push_back("protection élémentaire");
        if (entity.hasRegeneration()) statuses.push_back("régénération");
        if (entity.hasPowerBoost()) statuses.push_back("puissance renforcée");
        if (entity.hasPrecisionBoost()) statuses.push_back("précision renforcée");
        if (entity.hasGuardBoost()) statuses.push_back("garde renforcée");
        if (entity.hasFlight()) statuses.push_back("vol");
        if (entity.hasIllusion()) statuses.push_back("illusion");

        if (statuses.empty()) return concise ? "" : "Aucun état de combat actif notable.";

        std::ostringstream out;
        out << "États actifs : ";
        for (std::size_t i = 0; i < statuses.size(); ++i)
        {
            if (i > 0) out << ", ";
            out << statuses[i];
        }
        out << ".";
        return out.str();
    }

    MenuOptionItemData buildCombatTurnActionData(
        const Entity& entity,
        const std::string& actionType,
        const std::string& name,
        const std::string& detail,
        const std::string& status = "Disponible",
        bool important = false
    )
    {
        MenuOptionItemData itemData;
        itemData.structured = true;
        itemData.kind = "combat_action";
        itemData.section = "Actions de combat";
        itemData.actionType = actionType;
        itemData.name = name;
        itemData.detail = detail;
        itemData.status = status;
        itemData.owner = entity.getName();
        itemData.progress = "PV : " + std::to_string(entity.getHp()) + "/" + std::to_string(entity.getMaxHp());
        itemData.important = important;
        return itemData;
    }
}

MenuScreen CombatMenu::buildTurnScreen(const Entity& entity, bool teamOrdersAvailable, bool canFlee)
{
    const Player* player = dynamic_cast<const Player*>(&entity);
    const bool concise = (player != nullptr)
        ? player->usesConciseCombatDisplay()
        : TerminalInterface::isConciseCombatDisplay();

    MenuScreen screen("COMBAT", "combat.turn");
    screen.addSubtitle("Tour de " + entity.getName() + " (PV " + std::to_string(entity.getHp()) + "/" + std::to_string(entity.getMaxHp()) + ")");
    if (player != nullptr)
    {
        if (concise)
        {
            screen.addLine("Mana : " + std::to_string(player->getMana()) + "/" + std::to_string(player->getMaxMana()));
        }
        else
        {
            screen.addLine("Mana : " + std::to_string(player->getMana()) + "/" + std::to_string(player->getMaxMana())
                + " | Voie : " + player->getMagicChannelingStyleLabel() + " | Rythme : " + player->getMagicRecoveryLabel());
            if (player->getMagicChannelingStyleLabel() != "Réserve mineure")
            {
                screen.addLine(player->getMagicSupportStatusLine());
            }
        }
        if (player->getManaExhaustionTurns() > 0)
        {
            screen.addLine("Épuisement magique : " + std::to_string(player->getManaExhaustionTurns()) + " tour(s) de malaise restant(s).");
        }
    }

    const std::string statusLine = activeCombatStatusSummary(entity, concise);
    if (!statusLine.empty())
    {
        screen.addLine(statusLine);
    }

    if (entity.isInDefensePosture())
    {
        if (concise)
        {
            screen.addLine("Garde active : -" + std::to_string(entity.getDefenseReductionPercent()) + "% dégâts.");
        }
        else
        {
            screen.addLine(
                "Posture actuelle : -" + std::to_string(entity.getDefenseReductionPercent())
                + "% sur le prochain impact, contre " + std::to_string(entity.getDefenseCounterChance()) + "% si la posture le permet."
            );
        }
    }

    if (entity.getClassSkillCooldownTurns() > 0)
    {
        std::ostringstream cooldownText;
        cooldownText << "Compétence de classe : récupération "
                     << entity.getClassSkillCooldownTurns()
                     << " tour(s).";
        screen.addLine(cooldownText.str());
    }

    const bool lowHealth = entity.getMaxHp() > 0 && entity.getHp() * 100 <= entity.getMaxHp() * 35;
    const int realHealingCount = player != nullptr
        ? player->getInventory().countConsumables(ConsumableType::Healing)
        : entity.getHealingPotionCount();
    const bool hasHealingTool = realHealingCount > 0;
    const std::string quickHealActionId = (lowHealth && hasHealingTool)
        ? "combat.quick_heal.recommend_heal.low_hp"
        : "combat.quick_heal";

    auto hintFor = [concise](const std::string& detailed, const std::string& compact = "") -> std::string {
        return concise ? compact : detailed;
    };

    screen.addOption(
        1,
        "Attaquer",
        hintFor("Attaque simple, technique d'arme, attaque lourde/rapide ou compétence."),
        true,
        "combat.attack",
        buildCombatTurnActionData(
            entity,
            "attack",
            "Attaquer",
            "Ouvre les styles offensifs disponibles pour ce tour.",
            "Action principale",
            true
        )
    );
    screen.addOption(
        2,
        "Potion de soin rapide",
        hintFor(
            hasHealingTool
                ? "Utilise rapidement une potion de soin."
                : "Aucune potion de soin en poche.",
            (lowHealth && hasHealingTool) ? "PV bas : soin recommandé." : ""
        ),
        hasHealingTool,
        quickHealActionId,
        buildCombatTurnActionData(
            entity,
            "use",
            "Potion de soin rapide",
            "Raccourci vers les potions de soin utilisables immédiatement.",
            hasHealingTool ? "Potion disponible" : "Aucune potion détectée",
            lowHealth && hasHealingTool
        )
    );
    screen.addOption(
        3,
        "Potions",
        hintFor("Curatif, défensif, buff, offensive ou debuff."),
        true,
        "combat.potions",
        buildCombatTurnActionData(entity, "use", "Potions", "Ouvre toutes les familles de potions de combat.")
    );
    screen.addOption(
        4,
        "Équipement",
        hintFor("Voir ou changer rapidement l'arme et la tenue."),
        true,
        "combat.equipment",
        buildCombatTurnActionData(entity, "equip", "Équipement", "Consulte ou modifie l'équipement sans consommer le tour.")
    );
    screen.addOption(
        5,
        "Inventaire / bestiaire",
        hintFor("Consulter les objets, matériaux et informations connues."),
        true,
        "combat.inventory",
        buildCombatTurnActionData(entity, "inspect", "Inventaire / bestiaire", "Consulte les objets et les informations connues sans révéler de faiblesse cachée.")
    );
    screen.addOption(
        6,
        "Posture de défense",
        hintFor(
            "Renforce la survie jusqu'au prochain coup, y compris contre une attaque préparée qui aboutit.",
            entity.isInDefensePosture() ? "Garde déjà active." : ""
        ),
        true,
        "combat.defend",
        buildCombatTurnActionData(
            entity,
            "defend",
            "Posture de défense",
            "Consomme le tour pour réduire le prochain impact ; utile aussi si une grosse attaque télégraphiée n'est pas interrompue.",
            entity.isInDefensePosture() ? "Déjà active — la reprendre remplace la garde actuelle" : "Action défensive",
            entity.isInDefensePosture()
        )
    );
    screen.addOption(
        7,
        "Passer son tour",
        hintFor("Ne rien faire volontairement."),
        true,
        "combat.wait",
        buildCombatTurnActionData(entity, "wait", "Passer son tour", "Abandonne volontairement l'action de ce tour.", "Action volontaire")
    );
    screen.addOption(
        8,
        "Fuir",
        canFlee
            ? hintFor("Impossible contre un boss, variable contre les autres ennemis.")
            : "Verrouillé : impossible de fuir face à un Boss.",
        canFlee,
        canFlee ? "combat.flee" : "combat.flee.locked",
        buildCombatTurnActionData(entity, "flee", "Fuir", canFlee ? "Tente de quitter le combat quand le contexte le permet." : "L'arène du boss bloque toute fuite.", canFlee ? "Risque : tour consommé" : "Verrouillé face au Boss")
    );
    screen.addOption(
        9,
        "Consignes d'équipe",
        teamOrdersAvailable
            ? hintFor("Donner une directive aux recrues équipées sans consommer le tour du joueur.", "Action gratuite.")
            : "Disponible seulement avec au moins une recrue ou IA alliée stable équipée.",
        teamOrdersAvailable,
        teamOrdersAvailable ? "combat.team_orders" : "combat.team_orders.unavailable",
        buildCombatTurnActionData(
            entity,
            "directive",
            "Consignes d'équipe",
            "Consignes ciblées ou de groupe. Donner une consigne ne consomme pas le tour du chef.",
            teamOrdersAvailable ? "Consigne gratuite" : "Aucun allié stable"
        )
    );
    screen.addOption(
        10,
        "Actions tactiques",
        hintFor("Lanterne, coup de pied, poussière, observation, ouvertures et pièges improvisés."),
        true,
        "combat.tactical_actions",
        buildCombatTurnActionData(
            entity,
            "tactical",
            "Actions tactiques",
            "Consomme le tour pour utiliser un objet, le terrain, une ouverture ou un piège sans spammer l'attaque classique.",
            "Choix de terrain",
            true
        )
    );
    screen.addOption(
        0,
        "Interface / aide rapide",
        hintFor("Rappelle les règles principales du combat."),
        true,
        "combat.help"
    );

    return screen;
}

void CombatMenu::displayTurnMenu(const Entity& entity)
{
    TerminalInterface::renderMenuScreen(buildTurnScreen(entity));
}

// EN: displayUnavailableOption declares or implements a focused behavior used by this module.
// FR: displayUnavailableOption déclare ou implémente un comportement précis utilisé par ce module.
void CombatMenu::displayUnavailableOption()
{
    MessageScreen::show(
        "OPTION INACCESSIBLE",
        "combat.option.unavailable",
        {
            "Cette option est inaccessible dans ce combat.",
            "Choisis une action encore possible pour ce tour."
        }
    );
}
