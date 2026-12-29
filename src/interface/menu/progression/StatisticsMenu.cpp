// EN: StatisticsMenu.cpp implements a normalized statistics hub for terminal navigation.
// FR: StatisticsMenu.cpp implémente un centre de statistiques normalisé pour la navigation terminal.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#include "interface/menu/progression/StatisticsMenu.hpp"
#include "interface/menu/progression/CharacterHistoryMenu.hpp"

#include "character/RaceCatalog.hpp"
#include "class_system/ClassPowerPackSystem.hpp"
#include "core/Console.hpp"
#include "entity/Player.hpp"
#include "economy/Money.hpp"
#include "interface/menu/common/MessageScreen.hpp"
#include "interface/TerminalInterface.hpp"
#include "item/Inventory.hpp"
#include "item/durability/DurabilityRules.hpp"
#include "progression/Level.hpp"
#include "progression/language/LanguageSystem.hpp"
#include "progression/magic/MagicStudyRules.hpp"
#include "progression/TitleCatalog.hpp"
#include "world/ClandestineUnderworldSystem.hpp"

#include <algorithm>
#include <cctype>
#include <iostream>
#include <map>
#include <string>
#include <sstream>
#include <vector>


namespace
{


    bool equippedStatisticsTitleContains(const Player& player, const std::vector<std::string>& needles)
    {
        for (const std::string& title : player.getActiveTitles())
        {
            std::string loweredTitle = title;
            std::transform(loweredTitle.begin(), loweredTitle.end(), loweredTitle.begin(), [](unsigned char c) {
                return static_cast<char>(std::tolower(c));
            });
            for (std::string needle : needles)
            {
                std::transform(needle.begin(), needle.end(), needle.begin(), [](unsigned char c) {
                    return static_cast<char>(std::tolower(c));
                });
                if (loweredTitle.find(needle) != std::string::npos)
                {
                    return true;
                }
            }
        }
        return false;
    }

    std::vector<std::string> equippedTitleEquipmentLines(const Player& player)
    {
        std::vector<std::string> lines;
        if (player.getActiveTitles().empty())
        {
            return lines;
        }

        if (equippedStatisticsTitleContains(player, {"briseur", "automates", "armure", "forge", "reliques", "matériaux", "materiaux"}))
        {
            lines.push_back("- Titres équipés : lecture d'atelier un peu plus crédible. Effet faible : meilleurs commentaires d'usure, pas de réparation gratuite.");
        }
        if (equippedStatisticsTitleContains(player, {"tueur", "chasseur", "pisteur", "fléau", "fleau", "traqueur"}))
        {
            lines.push_back("- Titres équipés : identité de combattant affichée. Effet faible : intimidation/réputation, pas de bonus brut aux dégâts.");
        }
        if (equippedStatisticsTitleContains(player, {"anomal", "menu", "fissuré", "fissure", "débogueur", "debug"}))
        {
            lines.push_back("- Titres équipés : lecture des anomalies plus assumée. Effet faible : dialogues et méfiance, jamais immunité à l'interface.");
        }
        if (lines.empty())
        {
            lines.push_back("- Titres équipés : " + player.getActiveTitleSummary() + " | influence surtout lore/dialogues/réputation.");
        }
        return lines;
    }

    MenuOptionItemData makeStatisticsItemData(const std::string& actionType, const std::string& name, const std::string& detail)
    {
        MenuOptionItemData itemData;
        itemData.structured = true;
        itemData.kind = "progression";
        itemData.section = "Statistiques / progression";
        itemData.actionType = actionType;
        itemData.name = name;
        itemData.detail = detail;
        itemData.status = "Consultable";
        itemData.important = actionType == "inspect";
        return itemData;
    }

    bool titleIsRevealed(const Player& player, const TitleCatalog::TitleDefinition& title)
    {
        return player.areHiddenTitlesRevealed() || title.visibleBeforeUnlock || player.hasTitle(title.name);
    }

    std::string skillNameFromId(const std::string& id)
    {
        static const std::map<std::string, std::string> names = {
            {"night_vision", "Vision nocturne"},
            {"survival_breath", "Souffle de survie"},
            {"steady_guard", "Garde stable"},
            {"living_rampart", "Rempart vivant"},
            {"sure_hand", "Main sûre"},
            {"careful_dosage", "Dosage prudent"},
            {"ranger_eye", "Œil de rôdeur"},
            {"chain_execution", "Enchaînement"},
            {"reflex_counter", "Contre réflexe"},
            {"cautious_channeling", "Canalisation prudente"},
            {"shadow_step", "Pas de l'ombre"},
            {"arcane_impulse", "Élan arcanique"},
            {"tracking_mark", "Marque de pisteur"},
            {"prepared_volley", "Salve préparée"},
            {"blade_discipline", "Discipline de lame"},
            {"splitting_blow", "Frappe fendue"},
            {"armor_crack", "Fracasse-garde"},
            {"reach_control", "Contrôle d'allonge"},
            {"semi_wolf_tracking", "Flair de meute"},
            {"semi_fox_cunning", "Flair rusé de renard"},
            {"semi_dog_loyal_scent", "Flair loyal"},
            {"semi_cat_reflexes", "Réflexes félins"},
            {"semi_lizard_scales", "Écailles tempérées"},
            {"semi_bird_open_sky", "Vue des hauteurs"},
            {"dragon_weather_blood", "Sang draconique d'endurance"},
            {"orcish_forced_march", "Marche forcée orque"},
            {"fairy_mana_sense", "Sens féerique du mana"},
            {"dwarven_mine_sense", "Sens des galeries"},
            {"elven_fine_perception", "Perception elfique"},
            {"halfling_lucky_step", "Pas chanceux"},
            {"temperature_adaptation", "Adaptation aux températures"},
            {"minor_fire_resistance", "Résistance légère au feu"},
            {"infernal_fire_resistance", "Résistance infernale"},
            {"minor_cold_resistance", "Résistance légère au froid"},
            {"fire_vulnerability", "Vulnérabilité au feu"},
            {"armor_habit", "Habitude d'armure"},
            {"loadout_memory", "Mémoire d'équipement"},
            {"field_maintenance", "Entretien de terrain"},
            {"curse_anchor_awareness", "Conscience d'ancrage"},
            {"rage_control_mastery", "Rage canalisée"},
            {"mastered_rage", "Rage maîtrisée"},
            {"battle_order_mastery", "Voix de bataille"},
            {"battle_order", "Ordre de bataille"},
            {"breath_totem_mastery", "Ancrage du souffle"},
            {"breath_totem", "Totem de souffle"},
            {"workshop_bomb_mastery", "Bricolage explosif"},
            {"workshop_bomber", "Bricolage explosif"},
            {"steel_prayer_mastery", "Foi d'acier"},
            {"steel_prayer", "Prière d'acier"},
            {"signal_cut_awareness", "Lecture coupe-signal"},
            {"signal_cutter", "Lecture coupe-signal"},
            {"shadow_step_mastery", "Maîtrise du pas de l'ombre"},
            {"shadow_stepper", "Maîtrise du pas de l'ombre"},
            {"arc_sweep_mastery", "Amplitude contrôlée"},
            {"arc_sweeper", "Amplitude contrôlée"},
            {"vigor_sign_mastery", "Souffle de vigueur"},
            {"vigor_sign", "Signe de vigueur"},
            {"rogue_feint_mastery", "Angle de feinte"},
            {"rogue_feinter", "Angle de feinte"},
            {"battle_suture_mastery", "Gestes de suture"},
            {"battle_suture", "Suture de bataille"},
            {"arcane_channel_mastery", "Canalisation stabilisée"},
            {"arcane_channeler", "Canalisation stabilisée"},
            {"rampart_oath_mastery", "Tenue du rempart"},
            {"rampart_oath", "Serment du rempart"},
            {"stopping_shot_mastery", "Œil d'arrêt"},
            {"stopping_shot", "Tir d'arrêt"},
            {"inner_mantra_mastery", "Souffle intérieur"},
            {"inner_mantra", "Mantra intérieur"},
            {"trick_image_mastery", "Angle trompeur"},
            {"trick_image", "Image trompeuse"},
            {"summoning_link_mastery", "Lien stabilisé"},
            {"summoning_link", "Lien d'invocation"},
            {"blood_pact_mastery", "Sang discipliné"},
            {"blood_pact", "Pacte sanguin"},
            {"field_remedy_mastery", "Gestes de terrain"},
            {"field_remedy", "Remède de fortune"},
            {"elemental_blade_mastery", "Maîtrise élémentaire"},
            {"elemental_blade", "Lame élémentaire"},
            {"protective_circle_mastery", "Garde circulaire"},
            {"protective_circle", "Cercle protecteur"},
            {"binding_shot_mastery", "Trait entravant"},
            {"binding_shot", "Flèche entravante"},
            {"inspiring_chant_mastery", "Voix revigorante"},
            {"inspiring_chant", "Chant revigorant"},
            {"beast_instinct_mastery", "Instinct canalisé"},
            {"beast_instinct", "Instinct de bête"},
            {"blade_dance_mastery", "Rythme de lame"},
            {"blade_dance", "Danse de lame"}
        };

        auto found = names.find(id);
        if (found != names.end())
        {
            return found->second;
        }

        const std::string resolved = Player::getSkillDisplayName(id);
        if (!resolved.empty() && resolved != id)
        {
            return resolved;
        }

        return id;
    }

    bool skillListContains(const std::vector<std::string>& skills, const std::string& skillId)
    {
        return std::find(skills.begin(), skills.end(), skillId) != skills.end();
    }

    std::string activeSkillActionKeyFromId(const std::string& skillId)
    {
        static const std::map<std::string, std::string> actionKeys = {
            {"shadow_step", "pas_ombre"},
            {"arc_sweep", "coup_arc"},
            {"vigor_sign", "signe_vigueur"},
            {"rogue_feint", "feinte_sournoise"},
            {"battle_suture", "suture_bataille"},
            {"arcane_channel", "canalisation_arcanique"},
            {"rampart_oath", "serment_rempart"},
            {"stopping_shot", "tir_arret"},
            {"mastered_rage", "rage_maitrisee"},
            {"battle_order", "ordre_bataille"},
            {"breath_totem", "totem_souffle"},
            {"workshop_bomb", "bombe_atelier"},
            {"steel_prayer", "priere_acier"},
            {"inner_mantra", "mantra_interieur"},
            {"trick_image", "image_trompeuse"},
            {"summoning_link", "lien_invocation"},
            {"blood_pact", "pacte_sanguin"},
            {"field_remedy", "remede_fortune"},
            {"elemental_blade", "lame_elementaire"},
            {"protective_circle", "cercle_protecteur"},
            {"binding_shot", "fleche_entravante"},
            {"inspiring_chant", "chant_revigorant"},
            {"beast_instinct", "instinct_bete"},
            {"blade_dance", "danse_lame"}
        };

        auto found = actionKeys.find(skillId);
        return found == actionKeys.end() ? std::string() : found->second;
    }

    std::string activeSkillLoadoutDetail(const Player& player, const std::string& skillId)
    {
        const std::string actionKey = activeSkillActionKeyFromId(skillId);
        if (actionKey.empty())
        {
            return "Action choisie quand elle est équipée.";
        }

        return "Action choisie | " + player.getActiveSkillMasteryLabel(actionKey);
    }

    void showSkillLoadoutResult(const std::string& title, const std::string& screenId, const std::string& message)
    {
        MessageScreen::show(title, screenId, {message}, false);
    }

    std::string chooseSkillFromList(
        const std::string& title,
        const std::string& screenId,
        const std::vector<std::string>& skillIds,
        const std::string& introLine,
        const std::string& prompt,
        const Player& player,
        bool activeSkill
    )
    {
        if (skillIds.empty())
        {
            return std::string();
        }

        while (true)
        {
            MenuScreen screen(title, screenId);
            screen.addLine(introLine);
            screen.addBackOption("Retour", screenId + ".back");

            for (std::size_t index = 0; index < skillIds.size(); ++index)
            {
                const std::string& skillId = skillIds[index];
                const std::string detail = activeSkill
                    ? activeSkillLoadoutDetail(player, skillId)
                    : "Passif connu : fonctionne seulement s'il est activé.";

                screen.addOption(
                    static_cast<int>(index + 1),
                    skillNameFromId(skillId),
                    detail,
                    true,
                    screenId + ".skill"
                );
            }

            const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, prompt);
            Console::clear();

            if (choice == 0)
            {
                return std::string();
            }
            if (choice >= 1 && choice <= static_cast<int>(skillIds.size()))
            {
                return skillIds[static_cast<std::size_t>(choice - 1)];
            }
        }
    }

    void appendSkillList(std::vector<std::string>& lines, const std::string& title, const std::vector<std::string>& skills)
    {
        lines.push_back(title);
        if (skills.empty())
        {
            lines.push_back("- Aucune pour le moment.");
            return;
        }

        for (const std::string& skillId : skills)
        {
            lines.push_back("- " + skillNameFromId(skillId));
        }
    }

    std::string progressLine(const std::string& label, int current, int target)
    {
        if (current >= target)
        {
            return "- " + label + " : trace maîtrisée";
        }

        return "- " + label + " : " + std::to_string(current) + "/" + std::to_string(target);
    }

    std::string toLowerLocal(std::string value)
    {
        std::transform(value.begin(), value.end(), value.begin(), [](unsigned char character) {
            return static_cast<char>(std::tolower(character));
        });
        return value;
    }

    std::string masteryState(int current, int target)
    {
        if (target <= 0 || current >= target)
        {
            return "maîtrisée";
        }

        if (current <= 0)
        {
            return "à découvrir";
        }

        if (current * 2 >= target)
        {
            return "proche";
        }

        return "en éveil";
    }

    std::string curseCategorySummary(const std::string& categories)
    {
        if (categories.empty())
        {
            return "non classée";
        }

        std::stringstream input(categories);
        std::string token;
        std::vector<std::string> labels;

        while (std::getline(input, token, ','))
        {
            token.erase(std::remove_if(token.begin(), token.end(), [](unsigned char c) {
                return std::isspace(c) != 0;
            }), token.end());

            if (token == "health") labels.push_back("santé");
            else if (token == "attack") labels.push_back("attaque");
            else if (token == "mana") labels.push_back("mana");
            else if (token == "precision") labels.push_back("précision");
            else if (token == "defense") labels.push_back("défense");
            else if (token == "sleep") labels.push_back("sommeil");
            else if (token == "luck") labels.push_back("chance");
            else if (token == "equipment") labels.push_back("équipement");
            else if (token == "spirit") labels.push_back("esprit");
            else if (token == "corruption") labels.push_back("corruption");
            else if (token == "travel") labels.push_back("voyage");
            else if (token == "social") labels.push_back("social");
            else if (token == "interface") labels.push_back("interface");
            else if (token == "hallucination") labels.push_back("hallucinations");
            else if (!token.empty()) labels.push_back(token);
        }

        if (labels.empty())
        {
            return "non classée";
        }

        std::string result;
        for (const std::string& label : labels)
        {
            if (!result.empty()) result += ", ";
            result += label;
        }
        return result;
    }

    std::string curseAnchorText(const PlayerCurse& curse)
    {
        if (curse.bossIdRequiredToBreak > 0)
        {
            return "ancrée à un boss : reste hors combat jusqu'à revanche contre la source";
        }

        if (curse.removableByChurch)
        {
            return "diagnostic/exorcisme possible à l'église";
        }

        if (curse.lifeLong)
        {
            return "trace durable : solution spéciale requise";
        }

        if (curse.expiresAtDay >= 0)
        {
            return "trace temporaire";
        }

        return "source à confirmer";
    }

    void appendSkillRoadmap(std::vector<std::string>& lines, const Player& player)
    {
        const std::string playerClass = toLowerLocal(player.getType());

        lines.push_back("");
        lines.push_back("Pistes de maîtrise visibles :");

        if (playerClass.find("assassin") != std::string::npos)
        {
            lines.push_back("- Voie de classe | Source : assassin | État : mobilité et exécution à renforcer");
        }
        else if (playerClass.find("colosse") != std::string::npos)
        {
            lines.push_back("- Voie de classe | Source : colosse | État : endurance et protection à renforcer");
        }
        else if (playerClass.find("mage") != std::string::npos)
        {
            lines.push_back("- Voie de classe | Source : mage | État : canalisation et grimoires à renforcer");
        }
        else
        {
            lines.push_back("- Voie de classe | Source : " + player.getType() + " | État : style de combat à stabiliser");
        }

        lines.push_back("- Héritage racial | Source : " + player.getRaceText() + " | État : affinités à observer en combat");
        lines.push_back(
            "- Arme dominante | Source : " + player.getEquippedWeapon().getName()
            + " | État : " + masteryState(
                std::max({
                    player.getDaggerKillProgress(),
                    player.getBowKillProgress(),
                    player.getBareHandKillProgress(),
                    player.getStaffKillProgress(),
                    player.getSwordKillProgress(),
                    player.getAxeKillProgress(),
                    player.getHammerKillProgress(),
                    player.getSpearKillProgress()
                }),
                7
            )
        );
        lines.push_back("- Apprentissage libre | Source : bibliothèques, grimoires, essais et conditions spéciales | État : verrouillé par rareté et prérequis");
    }

    void showStatisticsScreen(const std::string& title, const std::string& screenId, const std::vector<std::string>& lines)
    {
        MessageScreen::show(title, screenId, lines);
    }
}


MenuScreen StatisticsMenu::buildHubScreen(bool allowSkillLoadoutManagement)
{
    MenuScreen screen("STATISTIQUES", "statistics.hub");
    screen.addOption(1, "Résumé du personnage", "Identité, niveau, expérience et état général.", true, "statistics.summary", makeStatisticsItemData("inspect", "Résumé du personnage", "Identité, niveau, expérience et état général."));
    screen.addOption(2, "Statistiques de combat", "Combats, boss, JcJ, morts et difficulté.", true, "statistics.combat", makeStatisticsItemData("inspect", "Statistiques de combat", "Combats, boss, JcJ, morts et difficulté."));
    screen.addOption(3, "Équipement et objets récents", "Équipement actuel et traces d'utilisation.", true, "statistics.equipment", makeStatisticsItemData("inspect", "Équipement et objets récents", "Équipement actuel et traces d'utilisation."));
    screen.addOption(4, "Compétences / progression", "Passifs, techniques et traces d'apprentissage.", true, "statistics.skills", makeStatisticsItemData("inspect", "Compétences / progression", "Passifs, techniques et traces d'apprentissage."));
    screen.addOption(5, "États spéciaux et conséquences", "Altérations, clones, dettes et marques de boss.", true, "statistics.states", makeStatisticsItemData("inspect", "États spéciaux", "Altérations, clones, dettes et marques de boss."));
    screen.addOption(6, "Titres disponibles et obtenus", "Lister les titres connus : guilde, chasse, anomalies et rangs.", true, "statistics.titles", makeStatisticsItemData("inspect", "Titres", "Lister les titres connus : guilde, chasse, anomalies et rangs."));
    screen.addOption(7, "Affichage complet historique", "Afficher les statistiques longues du personnage.", true, "statistics.full_history", makeStatisticsItemData("inspect", "Historique complet", "Afficher les statistiques longues du personnage."));
    screen.addOption(8, "Top 3 du personnage", "Ennemis, boss, matériaux, consommables, armes, lieux, PNJ et quêtes avec total complet de chaque catégorie.", true, "statistics.top3", makeStatisticsItemData("inspect", "Top 3", "Compteurs persistants du journal moteur."));
    screen.addOption(9, "Mémoire du monde / Rivaux", "Souvenirs persistants et adversaires réellement rencontrés, sans prédiction de leurs actions futures.", true, "statistics.world_memory", makeStatisticsItemData("inspect", "Mémoire du monde / Rivaux", "Traces historiques persistantes connues du personnage."));
    screen.addOption(10, "Historique du personnage", "Achats, ventes, rachats, équipements portés et événements durables réellement enregistrés.", true, "statistics.character_history", makeStatisticsItemData("inspect", "Historique du personnage", "Registre canonique persistant des actions réellement vécues."));
    if (allowSkillLoadoutManagement)
    {
        screen.addOption(11, "Gérer actifs / passifs", "Équiper ou déséquiper des actifs, activer ou désactiver des passifs. Les serments d'église sont gérés séparément comme contrats.", true, "statistics.skills.loadout", makeStatisticsItemData("equip", "Gérer actifs / passifs", "Limite : 10 actifs équipés et 10 passifs activés ; serments hors loadout."));
    }
    screen.addBackOption("Retour", "statistics.back");
    return screen;
}

void StatisticsMenu::open(Player& player, DifficultyMode difficulty, bool allowSkillLoadoutManagement)
{
    const bool difficultyKnown = true;
    while (true)
    {
        int choice = TerminalInterface::askMenuChoiceFromOptions(
            buildHubScreen(allowSkillLoadoutManagement),
            "Choix invalide. Choisis une option affichée."
        );
        Console::clear();

        if (choice == 0)
        {
            return;
        }

        if (choice == 1)
        {
            displaySummary(player);
        }
        else if (choice == 2)
        {
            displayCombatStats(player, difficulty, difficultyKnown);
        }
        else if (choice == 3)
        {
            displayEquipmentUsage(player);
        }
        else if (choice == 4)
        {
            displaySkillStats(player);
        }
        else if (choice == 5)
        {
            displaySpecialStates(player);
        }
        else if (choice == 6)
        {
            displayTitleCatalog(player);
        }
        else if (choice == 7)
        {
            MessageScreen::show(
                "HISTORIQUE COMPLET",
                "statistics.full_history.intro",
                {
                    "Affichage long du personnage.",
                    "Cette vue garde encore le registre complet, même si certaines lignes restent très compactes."
                }
            );
            player.displayStats();
            player.displayCareerStatistics(difficulty);
            Console::waitForEnter();
            Console::clear();
        }
        else if (choice == 8)
        {
            displayTopThreeStats(player);
        }
        else if (choice == 9)
        {
            displayWorldMemory(player);
        }
        else if (choice == 10)
        {
            CharacterHistoryMenu::open(player);
        }
        else if (choice == 11 && allowSkillLoadoutManagement)
        {
            displaySkillLoadoutMenu(player);
        }
    }
}

void StatisticsMenu::open(Player& player, bool allowSkillLoadoutManagement)
{
    const bool difficultyKnown = false;
    DifficultyMode difficulty = DifficultyMode::Normal;

    while (true)
    {
        int choice = TerminalInterface::askMenuChoiceFromOptions(
            buildHubScreen(allowSkillLoadoutManagement),
            "Choix invalide. Choisis une option affichée."
        );
        Console::clear();

        if (choice == 0)
        {
            return;
        }

        if (choice == 1)
        {
            displaySummary(player);
        }
        else if (choice == 2)
        {
            displayCombatStats(player, difficulty, difficultyKnown);
        }
        else if (choice == 3)
        {
            displayEquipmentUsage(player);
        }
        else if (choice == 4)
        {
            displaySkillStats(player);
        }
        else if (choice == 5)
        {
            displaySpecialStates(player);
        }
        else if (choice == 6)
        {
            displayTitleCatalog(player);
        }
        else if (choice == 7)
        {
            MessageScreen::show(
                "HISTORIQUE COMPLET",
                "statistics.full_history.intro.unknown_difficulty",
                {
                    "Affichage long du personnage.",
                    "La difficulté exacte n'est pas transmise par ce chemin de menu.",
                    "Cette vue garde encore le registre complet, même si certaines lignes restent très compactes."
                }
            );
            player.displayStats();
            player.displayCareerStatistics(difficulty);
            Console::waitForEnter();
            Console::clear();
        }
        else if (choice == 8)
        {
            displayTopThreeStats(player);
        }
        else if (choice == 9)
        {
            displayWorldMemory(player);
        }
        else if (choice == 10)
        {
            CharacterHistoryMenu::open(player);
        }
        else if (choice == 11 && allowSkillLoadoutManagement)
        {
            displaySkillLoadoutMenu(player);
        }
    }
}

void StatisticsMenu::openSkillLoadoutMenu(Player& player)
{
    displaySkillLoadoutMenu(player);
}


void StatisticsMenu::displayWorldMemory(const Player& player)
{
    std::vector<std::string> lines;
    lines.push_back("Cette vue montre seulement des faits déjà vécus, observés ou enregistrés.");
    lines.push_back("Elle ne révèle jamais la prochaine action, la prochaine apparition ou l'intention cachée d'un rival.");
    lines.push_back("Fuites ennemies observées : " + std::to_string(player.getCanonicalJournalCategoryTotal("fuites_ennemies"))
        + " | rivalités réellement fixées : " + std::to_string(player.getCanonicalJournalCategoryTotal("rivaux_confirmes")) + ".");
    lines.push_back("Une fuite n'est donc pas une promesse de retour : les fuyards ordinaires restent distincts des rivaux persistants.");

    const std::vector<PlayerRivalRecord>& rivals = player.getRivalRecords();
    lines.push_back("");
    lines.push_back("Rivaux connus : " + std::to_string(rivals.size()));
    if (rivals.empty())
    {
        lines.push_back("- Aucun adversaire n'a encore acquis une identité de rival persistante.");
    }
    else
    {
        std::vector<PlayerRivalRecord> ordered = rivals;
        std::stable_sort(ordered.begin(), ordered.end(), [](const PlayerRivalRecord& a, const PlayerRivalRecord& b) {
            if (a.alive != b.alive) return a.alive > b.alive;
            if (a.lastSeenDay != b.lastSeenDay) return a.lastSeenDay > b.lastSeenDay;
            return a.enemyName < b.enemyName;
        });
        for (const PlayerRivalRecord& rival : ordered)
        {
            std::ostringstream line;
            line << "- " << rival.enemyName
                 << " | " << (rival.alive ? "vivant" : "vaincu")
                 << " | niv. " << rival.currentLevel
                 << " | rencontres " << rival.encounters
                 << " | fuites " << rival.escapes
                 << " | retours " << rival.returns
                 << " | blessures " << rival.wounds
                 << " | notoriété " << rival.notoriety;
            if (!rival.lastKnownLocationId.empty())
            {
                line << " | dernière trace : " << rival.lastKnownLocationId;
            }
            lines.push_back(line.str());
            if (!rival.rivalryReason.empty())
            {
                lines.push_back("  Origine de la rivalité : " + rival.rivalryReason);
            }
            lines.push_back("  Tempérament observé : " + (rival.temperament.empty() ? std::string("survivant prudent") : rival.temperament) + ".");
            if (!rival.visibleMark.empty()) lines.push_back("  Marque visible : " + rival.visibleMark + ".");
            if (rival.stolenCopper > 0 || rival.stolenMaterialQuantity > 0)
            {
                std::ostringstream stolen;
                stolen << "  Bien volé à récupérer : ";
                bool wrote = false;
                if (rival.stolenMaterialQuantity > 0)
                {
                    stolen << (rival.stolenMaterialName.empty() ? rival.stolenMaterialId : rival.stolenMaterialName)
                           << " x" << rival.stolenMaterialQuantity;
                    wrote = true;
                }
                if (rival.stolenCopper > 0)
                {
                    if (wrote) stolen << " + ";
                    stolen << Money::formatCopper(rival.stolenCopper);
                }
                stolen << ".";
                lines.push_back(stolen.str());
            }
            if (!rival.lastOutcome.empty()) lines.push_back("  Dernier fait connu : " + rival.lastOutcome + ".");
        }
    }

    lines.push_back("");
    lines.push_back("Souvenirs persistants récents :");
    const std::vector<PlayerHistoricalEvent>& events = player.getHistoricalEvents();
    if (events.empty())
    {
        lines.push_back("- Aucun souvenir historique distinct n'a encore été enregistré.");
    }
    else
    {
        int shown = 0;
        for (auto it = events.rbegin(); it != events.rend() && shown < 14; ++it, ++shown)
        {
            std::ostringstream line;
            line << "- Jour " << (it->day + 1) << " | " << it->label;
            if (!it->locationId.empty()) line << " | " << it->locationId;
            if (it->resolved) line << " | résolu";
            lines.push_back(line.str());
        }
    }

    showStatisticsScreen("MÉMOIRE DU MONDE / RIVAUX", "statistics.world_memory.detail", lines);
}

void StatisticsMenu::displayTopThreeStats(const Player& player)
{
    struct CategoryView
    {
        std::string id;
        std::string title;
        std::string emptyHint;
    };

    const std::vector<CategoryView> categories = {
        {"ennemis_tues", "Ennemis les plus tués", "Aucun ennemi précis tué n'a encore été enregistré."},
        {"ennemis_croises", "Ennemis les plus croisés", "Aucune rencontre précise n'a encore été enregistrée."},
        {"boss_tues", "Boss les plus tués", "Aucun boss précis n'a encore été enregistré."},
        {"materiaux_ramasses", "Matériaux les plus ramassés", "Aucun ramassage de matériau précis n'a encore été enregistré."},
        {"consommables_utilises", "Consommables les plus utilisés", "Aucun consommable utilisé n'a encore été enregistré."},
        {"categories_armes_utilisees", "Catégories d'armes les plus utilisées", "Aucune catégorie d'arme n'a encore été enregistrée."},
        {"lieux_visites", "Lieux les plus visités", "Aucun lieu visité n'a encore été enregistré."},
        {"pnj_servis", "PNJ les plus servis", "Aucun service de PNJ n'a encore été enregistré."},
        {"types_quetes_completees", "Types de quêtes les plus complétés", "Aucun type de quête complété n'a encore été enregistré."},
        {"taxes_ville", "Taxes de changement de ville", "Aucune taxe de trajet n'a encore été payée."}
    };

    std::vector<std::string> lines;
    lines.push_back("Ces Top 3 viennent du journal moteur canonique : ils utilisent des compteurs persistants, pas du texte deviné par l'interface.");
    lines.push_back("Important : le total affiché est le total complet de la catégorie entière, même hors Top 3.");

    for (const CategoryView& category : categories)
    {
        lines.push_back("");
        lines.push_back(category.title + " — total catégorie : " + std::to_string(player.getCanonicalJournalCategoryTotal(category.id)));
        const std::vector<PlayerJournalRecord> top = player.getTopCanonicalJournalRecords(category.id, 3);
        if (top.empty())
        {
            lines.push_back("- " + category.emptyHint);
            continue;
        }
        for (std::size_t i = 0; i < top.size(); ++i)
        {
            lines.push_back(std::to_string(i + 1) + ". " + top[i].label + " — " + std::to_string(top[i].count) + " | dernier jour " + std::to_string(top[i].lastDay + 1) + ".");
        }
    }

    showStatisticsScreen("TOP 3 DU PERSONNAGE", "statistics.top3.detail", lines);
}

void StatisticsMenu::displaySummary(const Player& player)
{
    std::vector<std::string> lines;
    lines.push_back("Nom : " + player.getName());
    lines.push_back("Race : " + player.getRaceText());
    lines.push_back("Morphologie : " + player.getBodyMorphology());
    if (player.hasActiveMorphologyProgram())
    {
        lines.push_back(
            "Programme morphologique : vers " + player.getMorphologyProgramTarget()
            + " | séances " + std::to_string(player.getMorphologyProgramSessions()) + "/8"
            + " | changement seulement après la durée minimale et validation finale."
        );
    }
    lines.push_back("Classe : " + player.getType());
    lines.push_back("Pack de classe : " + ClassPowerPackSystem::buildCompactSummary(player.getType()));
    lines.push_back("Régime racial : " + RaceCatalog::getDietLabel(player.getRace()));
    lines.push_back("Titres équipés : " + player.getActiveTitleSummary());
    lines.push_back("Titres possédés : " + std::to_string(player.getTitles().size()));
    lines.push_back("Niveau : " + std::to_string(player.getLevel()));
    lines.push_back("Date actuelle : " + player.formatWorldDateLine());
    lines.push_back("Moment actuel : " + player.formatWorldDayPartLine());

    int nextLevelExperience = Level::getExperienceRequiredForNextLevel(player.getLevel());
    if (nextLevelExperience > 0)
    {
        lines.push_back("Expérience : " + std::to_string(player.getExperience()) + "/" + std::to_string(nextLevelExperience));
    }
    else
    {
        lines.push_back("Expérience : niveau maximum");
    }

    lines.push_back("PV : " + std::to_string(player.getHp()) + "/" + std::to_string(player.getMaxHp()));
    lines.push_back("Mana : " + std::to_string(player.getMana()) + "/" + std::to_string(player.getMaxMana())
        + " | Voie : " + player.getMagicChannelingStyleLabel() + " | Rythme : " + player.getMagicRecoveryLabel());
    const int magicKnowledge = MagicStudyRules::magicKnowledgeScore(player);
    lines.push_back("Connaissances magiques : " + std::to_string(magicKnowledge) + " (" + MagicStudyRules::magicKnowledgeLabel(magicKnowledge) + ").");
    lines.push_back(player.getMagicSupportStatusLine());
    lines.push_back("Argent : " + player.getInventory().getWalletLine());
    lines.push_back("État : " + std::string(player.isAlteredByCheats() ? "Altéré" : "Normal"));
    if (ClandestineUnderworldSystem::isDisguiseActive(player))
    {
        lines.push_back("Double identité active : « " + ClandestineUnderworldSystem::activePublicIdentityName(player)
            + " » (couverture " + std::to_string(ClandestineUnderworldSystem::disguiseCoverIntegrity(player)) + "%).");
    }
    const int illegalItemsCount = ClandestineUnderworldSystem::countIllegalMaterials(player);
    if (illegalItemsCount > 0)
    {
        lines.push_back("Articles [ILLÉGAL] transportés : " + std::to_string(illegalItemsCount) + " (risque de fouille en ville).");
    }
    for (const PlayerJournalRecord& rec : player.getCanonicalJournalRecords())
    {
        if (rec.category == "statuts_speciaux" && rec.key == "serment_mort_definitive_tardif" && rec.count > 0)
        {
            lines.push_back("Statut spécial : " + (rec.label.empty() ? "Serment de Mort définitive tardif" : rec.label));
            break;
        }
    }
    lines.push_back("Clone : " + std::string(player.isClone() ? "oui" : "non"));

    showStatisticsScreen("RÉSUMÉ DU PERSONNAGE", "statistics.summary.detail", lines);
}

void StatisticsMenu::displayCombatStats(const Player& player, DifficultyMode difficulty, bool difficultyKnown)
{
    std::vector<std::string> lines;
    lines.push_back("Combats lancés : " + std::to_string(player.getCombatsStarted()));
    lines.push_back("Victoires : " + std::to_string(player.getVictories()));
    lines.push_back("Défaites : " + std::to_string(player.getDefeats()));
    lines.push_back("Fuites réussies : " + std::to_string(player.getEscapes()));
    lines.push_back("Ennemis vaincus : " + std::to_string(player.getEnemiesKilled()));
    lines.push_back("Boss vaincus : " + std::to_string(player.getBossesKilled()));
    lines.push_back("JcJ remportés : " + std::to_string(player.getPvpVictories()));
    lines.push_back("JcJ perdus : " + std::to_string(player.getPvpDefeats()));

    if (difficultyKnown && difficulty == DifficultyMode::Lethal)
    {
        lines.push_back("Morts du personnage : [STATISTIQUE CORROMPUE]");
        lines.push_back("Vous ne deviez pas mourir.");
    }
    else
    {
        lines.push_back("Morts du personnage : " + std::to_string(player.getDeaths()));

        if (!difficultyKnown)
        {
            lines.push_back("Note : le contexte de difficulté exact n'est pas connu depuis ce sous-menu.");
        }
    }

    const std::vector<std::string>& eliminations = player.getPvpLethalEliminations();
    if (!eliminations.empty())
    {
        lines.push_back("Éliminations Léthal en JcJ :");
        for (const std::string& entry : eliminations)
        {
            lines.push_back("- " + entry);
        }
    }

    showStatisticsScreen("STATISTIQUES DE COMBAT", "statistics.combat.detail", lines);
}

void StatisticsMenu::displayEquipmentUsage(const Player& player)
{
    std::vector<std::string> lines;
    lines.push_back("Équipement actuel :");
    lines.push_back("Note : les conseils d'entretien sont surtout regroupés ici pour éviter de spammer le joueur pendant toutes les quêtes.");
    lines.push_back("- Arme : " + player.getEquippedWeapon().getName());
    for (const std::string& warning : DurabilityRules::describeWeaponUseWarnings(player.getEquippedWeapon(), player.getRace()))
    {
        lines.push_back("  > " + warning);
    }
    lines.push_back("- Armure : " + player.getEquippedArmor().getName());
    for (const std::string& warning : DurabilityRules::describeArmorFitWarnings(player.getEquippedArmor(), player.getRace()))
    {
        lines.push_back("  > " + warning);
    }

    if (player.getCursePressureForCategory("equipment") > 0)
    {
        lines.push_back("- Pression maudite sur l'équipement : " + std::to_string(player.getCursePressureForCategory("equipment")) + "/12.");
        lines.push_back("  > Les alertes d'usure restent lisibles, mais une trace maudite peut rendre l'entretien moins fiable.");
    }

    std::vector<std::string> titleEquipmentLines = equippedTitleEquipmentLines(player);
    if (!titleEquipmentLines.empty())
    {
        lines.push_back("");
        lines.push_back("Influence faible des titres équipés :");
        lines.insert(lines.end(), titleEquipmentLines.begin(), titleEquipmentLines.end());
    }

    lines.push_back("");
    lines.push_back("Équipement récent :");

    const std::vector<std::string>& usage = player.getRecentCombatEquipmentUsage();
    if (usage.empty())
    {
        lines.push_back("- Aucun historique récent d'équipement.");
    }
    else
    {
        std::map<std::string, int> counts;
        for (const std::string& itemName : usage)
        {
            counts[itemName]++;
        }

        for (const auto& pair : counts)
        {
            lines.push_back("- " + pair.first + " : " + std::to_string(pair.second) + " apparition(s) récente(s)");
        }

        lines.push_back("");
        lines.push_back("Lecture durable :");
        lines.push_back("- 5 combats récents avec armure nourrissent Habitude d'armure.");
        lines.push_back("- 5 combats récents avec arme + armure nourrissent Mémoire d'équipement.");
        lines.push_back("- Une usure très basse peut nourrir Entretien de terrain si le personnage survit assez longtemps.");
    }

    showStatisticsScreen("ÉQUIPEMENT ET OBJETS RÉCENTS", "statistics.equipment.detail", lines);
}

void StatisticsMenu::displaySkillStats(const Player& player)
{
    std::vector<std::string> lines;
    lines.push_back("Charge de compétences :");
    lines.push_back("- Passifs activés : " + std::to_string(player.getEnabledPassiveSkills().size()) + "/" + std::to_string(Player::MAX_ENABLED_PASSIVE_SKILLS));
    lines.push_back("- Actifs équipés : " + std::to_string(player.getEquippedActiveSkills().size()) + "/" + std::to_string(Player::MAX_EQUIPPED_ACTIVE_SKILLS));
    lines.push_back("- Les autres compétences connues restent apprises, mais ne surchargent pas automatiquement le personnage.");
    lines.push_back("");
    appendSkillList(lines, "Passifs activés :", player.getEnabledPassiveSkills());
    lines.push_back("");
    appendSkillList(lines, "Actifs équipés :", player.getEquippedActiveSkills());
    lines.push_back("");
    appendSkillList(lines, "Passifs connus :", player.getUnlockedPassiveSkills());
    lines.push_back("");
    appendSkillList(lines, "Actifs connus :", player.getUnlockedActiveSkills());
    lines.push_back("");
    lines.push_back("Traces d'entraînement visibles :");
    lines.push_back(progressLine("Armes courtes / dagues", player.getDaggerKillProgress(), 5));
    lines.push_back(progressLine("Arcs et tirs", player.getBowKillProgress(), 8));
    lines.push_back(progressLine("Combat à mains nues", player.getBareHandKillProgress(), 10));
    lines.push_back(progressLine("Bâtons et canalisation", player.getStaffKillProgress(), 6));
    lines.push_back(progressLine("Épées et discipline", player.getSwordKillProgress(), 7));
    lines.push_back(progressLine("Haches et ouverture", player.getAxeKillProgress(), 7));
    lines.push_back(progressLine("Marteaux et fracture de garde", player.getHammerKillProgress(), 7));
    lines.push_back(progressLine("Lances et contrôle de distance", player.getSpearKillProgress(), 7));
    lines.push_back("");
    lines.push_back("Ces traces montrent ce que ton personnage répète assez souvent pour l'intégrer à son style.");
    lines.push_back("");
    lines.push_back("Langues comprises :");
    for (const PlayerLanguageKnowledge& knowledge : player.getLanguageKnowledge())
    {
        if (knowledge.level <= 0) continue;
        std::string line = "- " + LanguageSystem::displayName(knowledge.languageId) + " : " + LanguageSystem::knowledgeLabel(knowledge.level);
        if (knowledge.nativeLanguage) line += " (langue de départ)";
        lines.push_back(line);
    }
    lines.push_back("Les cours de bibliothèque peuvent débloquer des dialogues, indices et contrats étrangers sans révéler leurs conséquences futures.");
    appendSkillRoadmap(lines, player);

    showStatisticsScreen("COMPÉTENCES", "statistics.skills.detail", lines);
}

void StatisticsMenu::displaySkillLoadoutMenu(Player& player)
{
    while (true)
    {
        const std::vector<std::string>& unlockedActives = player.getUnlockedActiveSkills();
        const std::vector<std::string>& equippedActives = player.getEquippedActiveSkills();
        const std::vector<std::string>& unlockedPassives = player.getUnlockedPassiveSkills();
        const std::vector<std::string>& enabledPassives = player.getEnabledPassiveSkills();

        std::vector<std::string> activesToEquip;
        for (const std::string& skillId : unlockedActives)
        {
            if (!skillListContains(equippedActives, skillId))
            {
                activesToEquip.push_back(skillId);
            }
        }

        std::vector<std::string> passivesToEnable;
        for (const std::string& skillId : unlockedPassives)
        {
            if (skillId.rfind("church_oath_", 0) == 0)
            {
                continue;
            }
            if (!skillListContains(enabledPassives, skillId))
            {
                passivesToEnable.push_back(skillId);
            }
        }

        const bool canEquipActive = !activesToEquip.empty()
            && static_cast<int>(equippedActives.size()) < Player::MAX_EQUIPPED_ACTIVE_SKILLS;
        const bool canEnablePassive = !passivesToEnable.empty()
            && static_cast<int>(enabledPassives.size()) < Player::MAX_ENABLED_PASSIVE_SKILLS;

        MenuScreen screen("GESTION DES COMPÉTENCES", "statistics.skills.loadout.hub");
        screen.addLine("Actifs équipés : " + std::to_string(equippedActives.size()) + "/" + std::to_string(Player::MAX_EQUIPPED_ACTIVE_SKILLS));
        screen.addLine("Passifs activés : " + std::to_string(enabledPassives.size()) + "/" + std::to_string(Player::MAX_ENABLED_PASSIVE_SKILLS));
        screen.addLine("Une technique active reste choisie volontairement. Un passif peut agir seul uniquement s'il est activé.");
        screen.addLine("Cette gestion est pensée pour éviter la surcharge : ce qui est connu n'est pas forcément équipé.");
        screen.addOption(1, "Équiper une active", canEquipActive ? "Choisir une compétence active connue à ajouter au paquet équipé." : "Indisponible : aucun actif libre à équiper ou limite atteinte.", canEquipActive, "statistics.skills.loadout.active.equip");
        screen.addOption(2, "Déséquiper une active", equippedActives.empty() ? "Aucune active équipée." : "Retirer une compétence active du paquet équipé.", !equippedActives.empty(), "statistics.skills.loadout.active.unequip");
        screen.addOption(3, "Activer un passif", canEnablePassive ? "Choisir un passif connu à activer." : "Indisponible : aucun passif libre à activer ou limite atteinte.", canEnablePassive, "statistics.skills.loadout.passive.enable");
        screen.addOption(4, "Désactiver un passif", enabledPassives.empty() ? "Aucun passif activé." : "Couper temporairement un passif pour libérer une place.", !enabledPassives.empty(), "statistics.skills.loadout.passive.disable");
        screen.addOption(5, "Voir le détail", "Relire les actifs/passifs connus, équipés et désactivés.", true, "statistics.skills.loadout.detail");
        screen.addBackOption("Retour", "statistics.skills.loadout.back");

        const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis une option de gestion affichée.");
        Console::clear();

        if (choice == 0)
        {
            return;
        }

        if (choice == 1 && canEquipActive)
        {
            const std::string selected = chooseSkillFromList(
                "ÉQUIPER UNE ACTIVE",
                "statistics.skills.loadout.active.equip.select",
                activesToEquip,
                "Choisis l'actif à rendre disponible dans tes actions.",
                "Choix invalide.",
                player,
                true
            );
            if (selected.empty()) continue;

            if (player.equipActiveSkill(selected))
            {
                showSkillLoadoutResult("ACTIVE ÉQUIPÉE", "statistics.skills.loadout.active.equip.done", skillNameFromId(selected) + " est maintenant équipée.");
            }
            else
            {
                showSkillLoadoutResult("ACTIVE NON ÉQUIPÉE", "statistics.skills.loadout.active.equip.failed", "Impossible d'équiper cette active maintenant. Libère une place si la limite est atteinte.");
            }
        }
        else if (choice == 2 && !equippedActives.empty())
        {
            const std::string selected = chooseSkillFromList(
                "DÉSÉQUIPER UNE ACTIVE",
                "statistics.skills.loadout.active.unequip.select",
                equippedActives,
                "Choisis l'actif à retirer de tes actions disponibles.",
                "Choix invalide.",
                player,
                true
            );
            if (selected.empty()) continue;

            if (player.unequipActiveSkill(selected))
            {
                showSkillLoadoutResult("ACTIVE DÉSÉQUIPÉE", "statistics.skills.loadout.active.unequip.done", skillNameFromId(selected) + " reste apprise, mais n'est plus équipée.");
            }
            else
            {
                showSkillLoadoutResult("ACTIVE CONSERVÉE", "statistics.skills.loadout.active.unequip.failed", "Impossible de retirer cette active maintenant.");
            }
        }
        else if (choice == 3 && canEnablePassive)
        {
            const std::string selected = chooseSkillFromList(
                "ACTIVER UN PASSIF",
                "statistics.skills.loadout.passive.enable.select",
                passivesToEnable,
                "Choisis le passif à laisser agir automatiquement.",
                "Choix invalide.",
                player,
                false
            );
            if (selected.empty()) continue;

            if (player.enablePassiveSkill(selected))
            {
                showSkillLoadoutResult("PASSIF ACTIVÉ", "statistics.skills.loadout.passive.enable.done", skillNameFromId(selected) + " est maintenant activé.");
            }
            else
            {
                showSkillLoadoutResult("PASSIF NON ACTIVÉ", "statistics.skills.loadout.passive.enable.failed", "Impossible d'activer ce passif maintenant. Libère une place si la limite est atteinte.");
            }
        }
        else if (choice == 4 && !enabledPassives.empty())
        {
            const std::string selected = chooseSkillFromList(
                "DÉSACTIVER UN PASSIF",
                "statistics.skills.loadout.passive.disable.select",
                enabledPassives,
                "Choisis le passif à couper temporairement.",
                "Choix invalide.",
                player,
                false
            );
            if (selected.empty()) continue;

            if (player.disablePassiveSkill(selected))
            {
                showSkillLoadoutResult("PASSIF DÉSACTIVÉ", "statistics.skills.loadout.passive.disable.done", skillNameFromId(selected) + " reste connu, mais n'agit plus pour le moment.");
            }
            else
            {
                showSkillLoadoutResult("PASSIF CONSERVÉ", "statistics.skills.loadout.passive.disable.failed", "Impossible de désactiver ce passif maintenant.");
            }
        }
        else if (choice == 5)
        {
            displaySkillStats(player);
        }
    }
}

void StatisticsMenu::displayTitleCatalog(Player& player)
{
    while (true)
    {
        MenuScreen screen("TITRES", "statistics.titles.hub");
        screen.addLine("Titres équipés : " + player.getActiveTitleSummary());
        screen.addLine("Titres possédés : " + std::to_string(player.getTitles().size()));
        screen.addLine("Catalogue des titres : " + TitleCatalog::catalogVersion() + " (dernière mise à jour du catalogue).");
        screen.addLine(player.areHiddenTitlesRevealed()
            ? "Mode spoilers titres : ACTIVÉ — les titres cachés sont volontairement révélés."
            : "Les titres cachés restent en ???? tant qu'ils ne sont pas obtenus. Le mode spoilers est désactivé par défaut.");
        screen.addOption(1, "Titres obtenus — liste simple", "Nom des titres possédés, avec marque des titres équipés.", true, "statistics.titles.owned.simple");
        screen.addOption(2, "Titres obtenus — liste détaillée", "Nom, obtention et effet de chaque titre possédé.", true, "statistics.titles.owned.detail");
        screen.addOption(3, "Titres disponibles — semi-détaillé",
            player.areHiddenTitlesRevealed()
                ? "Tous les titres sont volontairement révélés avec leur condition d'obtention."
                : "Titres visibles avec condition d'obtention ; titres secrets masqués en ????.",
            true, "statistics.titles.available.visible");
        screen.addOption(4, "Équiper / changer les titres", "Choisir jusqu'à 3 titres équipés, surtout pour le style et le lore.", true, "statistics.titles.equip");
        screen.addBackOption("Retour", "statistics.titles.back");

        const int choice = TerminalInterface::askMenuChoiceFromOptions(
            screen,
            "Choix invalide. Choisis une option affichée."
        );
        Console::clear();

        if (choice == 0)
        {
            return;
        }

        std::vector<std::string> lines;
        lines.push_back("Titres équipés : " + player.getActiveTitleSummary());
        lines.push_back("Titres possédés : " + std::to_string(player.getTitles().size()));
        lines.push_back("");

        const bool ansi = Console::isAnsiStylingEnabled();
        auto formatTitleHeader = [ansi](const std::string& prefix, const std::string& titleName, const std::string& suffix) -> std::string {
            if (!ansi) return prefix + titleName + suffix;
            return prefix + "\033[1;93m" + titleName + "\033[22;97m" + suffix;
        };
        auto formatMutedDetail = [ansi](const std::string& text) -> std::string {
            if (!ansi) return text;
            return "\033[38;5;250m" + text + "\033[22;97m";
        };

        if (choice == 1)
        {
            lines.push_back("Titres obtenus — simple :");
            if (player.getTitles().empty())
            {
                lines.push_back("- Aucun titre obtenu pour l'instant.");
            }
            else
            {
                for (const std::string& title : player.getTitles())
                {
                    const bool equipped = std::find(player.getActiveTitles().begin(), player.getActiveTitles().end(), title) != player.getActiveTitles().end();
                    const std::string eqSuffix = equipped ? (ansi ? " \033[1;96m[équipé]\033[22;97m" : " [équipé]") : "";
                    lines.push_back(formatTitleHeader("- ", title, eqSuffix));
                }
            }
            showStatisticsScreen("TITRES OBTENUS — SIMPLE", "statistics.titles.owned.simple.detail", lines);
        }
        else if (choice == 2)
        {
            lines.push_back("Titres obtenus — détaillé :");
            lines.push_back("");
            if (player.getTitles().empty())
            {
                lines.push_back("- Aucun titre obtenu pour l'instant.");
            }
            else
            {
                for (const std::string& title : player.getTitles())
                {
                    const bool equipped = std::find(player.getActiveTitles().begin(), player.getActiveTitles().end(), title) != player.getActiveTitles().end();
                    const std::string eqSuffix = equipped ? (ansi ? " \033[1;96m[équipé]\033[22;97m" : " [équipé]") : "";
                    lines.push_back(formatTitleHeader("- ", title, eqSuffix));
                    lines.push_back(formatMutedDetail("  " + TitleCatalog::rarityAndDifficultyBadge(title)));
                    lines.push_back(formatMutedDetail("  Obtention : " + TitleCatalog::unlockHintFor(title)));
                    lines.push_back(formatMutedDetail("  Effet : " + TitleCatalog::effectFor(title)));
                    lines.push_back("");
                }
            }
            lines.push_back("Note : l'effet d'un titre reste surtout contextuel/roleplay. Les gros bonus directs seront évités pour ne pas forcer le joueur à optimiser les titres.");
            showStatisticsScreen("TITRES OBTENUS — DÉTAILLÉ", "statistics.titles.owned.detail.detail", lines);
        }
        else if (choice == 3)
        {
            lines.push_back("Titres disponibles — semi-détaillé :");
            lines.push_back("Version du catalogue : " + TitleCatalog::catalogVersion() + ".");
            lines.push_back(player.areHiddenTitlesRevealed()
                ? "Mode spoilers volontaire actif : tous les titres cachés sont révélés avec leur condition."
                : "Les titres visibles affichent seulement comment les obtenir. Les titres secrets restent volontairement cachés.");
            std::string currentCategory;
            int visibleRemainingCount = 0;
            int hiddenCount = 0;
            std::map<std::string, int> hiddenByCategory;
            for (const TitleCatalog::TitleDefinition& title : TitleCatalog::availableTitleDefinitions())
            {
                const std::string primaryCat = TitleCatalog::primaryCategoryName(title.category);
                if (!titleIsRevealed(player, title))
                {
                    ++hiddenCount;
                    ++hiddenByCategory[primaryCat];
                    continue;
                }

                if (primaryCat != currentCategory)
                {
                    currentCategory = primaryCat;
                    lines.push_back("");
                    lines.push_back(ansi ? ("\033[1;36m=== " + currentCategory + " ===\033[22;97m") : (currentCategory + " :"));
                    lines.push_back("");
                }

                const bool owned = player.hasTitle(title.name);
                if (!owned)
                {
                    ++visibleRemainingCount;
                }
                const std::string statusPrefix = owned
                    ? (ansi ? "- \033[1;92m[obtenu]\033[22;97m " : "- [obtenu] ")
                    : (ansi ? "- \033[38;5;250m[visible]\033[22;97m " : "- [visible] ");
                lines.push_back(formatTitleHeader(statusPrefix, title.name, ""));
                lines.push_back(formatMutedDetail("  " + TitleCatalog::rarityAndDifficultyBadge(title.name)));
                lines.push_back(formatMutedDetail("  Comment l'obtenir : " + title.unlockHint));
                lines.push_back("");
            }

            if (hiddenCount > 0)
            {
                const int totalRemaining = visibleRemainingCount + hiddenCount;
                lines.push_back("");
                lines.push_back(
                    "Total des titres restants à débloquer : " + std::to_string(totalRemaining)
                    + " (" + std::to_string(visibleRemainingCount) + " visible(s) + " + std::to_string(hiddenCount) + " caché(s))."
                );
                lines.push_back("Titres cachés restants par catégorie (total : " + std::to_string(hiddenCount) + ") :");
                lines.push_back("");
                for (const auto& [category, count] : hiddenByCategory)
                {
                    lines.push_back("- " + category + " : " + std::to_string(count));
                }
            }

            lines.push_back("");
            if (!player.areHiddenTitlesRevealed())
            {
                lines.push_back("Note : cacher les titres rares protège la découverte et évite de révéler boss, factions, issues et systèmes secrets.");
                lines.push_back("Le réglage de révélation volontaire se trouve dans Paramètres et affiche un avertissement avant activation.");
            }
            else
            {
                lines.push_back("Attention : ce catalogue révèle volontairement des informations normalement cachées.");
            }
            showStatisticsScreen("TITRES DISPONIBLES", "statistics.titles.available.detail", lines);
        }
        else if (choice == 4)
        {
            displayTitleEquipMenu(player);
        }
    }
}

void StatisticsMenu::displayTitleEquipMenu(Player& player)
{
    if (player.getTitles().empty())
    {
        MessageScreen::show(
            "TITRES ÉQUIPÉS",
            "statistics.titles.equip.empty",
            {
                "Aucun titre possédé pour l\'instant.",
                "Les titres équipés servent surtout à afficher le style, la réputation et le lore du personnage."
            }
        );
        Console::clear();
        return;
    }

    while (true)
    {
        MenuScreen screen("ÉQUIPER DES TITRES", "statistics.titles.equip.hub");
        screen.addLine("Jusqu\'à 3 titres peuvent être équipés.");
        screen.addLine("Effets : très faibles, surtout dialogues, réputation et ambiance.");
        screen.addLine("Titres équipés : " + player.getActiveTitleSummary());
        screen.addLine("");
        const std::vector<std::string>& equipped = player.getActiveTitles();
        for (int slot = 0; slot < 3; ++slot)
        {
            const std::string slotText = static_cast<std::size_t>(slot) < equipped.size() ? equipped[static_cast<std::size_t>(slot)] : std::string("Vide");
            screen.addLine("Emplacement " + std::to_string(slot + 1) + " : " + slotText);
            screen.addOption(slot + 1, "Changer l\'emplacement " + std::to_string(slot + 1), "Choisir un titre possédé ou vider cet emplacement.", true, "statistics.titles.equip.slot");
        }
        screen.addOption(4, "Voir les influences équipées", "Résumé des effets faibles et contextuels des titres équipés.", true, "statistics.titles.equip.effects");
        screen.addBackOption("Retour", "statistics.titles.equip.back");

        const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choix invalide. Choisis un emplacement affiché.");
        Console::clear();

        if (choice == 0)
        {
            return;
        }

        if (choice == 4)
        {
            std::vector<std::string> lines = player.describeActiveTitleEffects();
            showStatisticsScreen("INFLUENCE DES TITRES", "statistics.titles.equip.effects.detail", lines);
            continue;
        }

        if (choice < 1 || choice > 3)
        {
            continue;
        }

        const int slotIndex = choice - 1;
        MenuScreen chooseScreen("CHOISIR UN TITRE", "statistics.titles.equip.choose");
        chooseScreen.addLine("Emplacement " + std::to_string(choice) + ".");
        chooseScreen.addLine("Les doublons sont évités automatiquement.");
        chooseScreen.addOption(1, "Vider cet emplacement", "Retire le titre équipé de cet emplacement.", true, "statistics.titles.equip.clear");

        const std::vector<std::string>& ownedTitles = player.getTitles();
        for (std::size_t i = 0; i < ownedTitles.size(); ++i)
        {
            const bool alreadyEquipped = std::find(player.getActiveTitles().begin(), player.getActiveTitles().end(), ownedTitles[i]) != player.getActiveTitles().end();
            chooseScreen.addOption(static_cast<int>(i) + 2, ownedTitles[i] + (alreadyEquipped ? " [déjà équipé]" : ""), TitleCatalog::effectFor(ownedTitles[i]), true, "statistics.titles.equip.title");
        }
        chooseScreen.addBackOption("Retour", "statistics.titles.equip.choose.back");

        const int titleChoice = TerminalInterface::askMenuChoiceFromOptions(chooseScreen, "Choix invalide. Choisis un titre affiché.");
        Console::clear();

        if (titleChoice == 0)
        {
            continue;
        }

        if (titleChoice == 1)
        {
            player.unequipActiveTitleSlot(slotIndex);
            MessageScreen::show("TITRE RETIRÉ", "statistics.titles.equip.cleared", {"Emplacement vidé.", "Titres équipés : " + player.getActiveTitleSummary()});
            Console::clear();
            continue;
        }

        const int ownedIndex = titleChoice - 2;
        if (ownedIndex >= 0 && static_cast<std::size_t>(ownedIndex) < ownedTitles.size())
        {
            const std::string chosenTitle = ownedTitles[static_cast<std::size_t>(ownedIndex)];
            if (player.setActiveTitleSlot(slotIndex, chosenTitle))
            {
                MessageScreen::show("TITRE ÉQUIPÉ", "statistics.titles.equip.updated", {"Titre équipé : " + chosenTitle, "Titres équipés : " + player.getActiveTitleSummary(), "Bonus : très faible, surtout lore/dialogues."});
            }
            else
            {
                MessageScreen::show("TITRE NON ÉQUIPÉ", "statistics.titles.equip.failed", {"Impossible d\'équiper ce titre pour le moment."});
            }
            Console::clear();
        }
    }
}

void StatisticsMenu::displaySpecialStates(const Player& player)
{
    std::vector<std::string> lines;
    lines.push_back("Altéré : " + std::string(player.isAlteredByCheats() ? "oui" : "non"));
    lines.push_back("Clone : " + std::string(player.isClone() ? "oui" : "non"));

    if (player.hasWorldGazePenalty())
    {
        lines.push_back("Regard du monde : actif");
        lines.push_back("Tentatives de rupture Léthal : " + std::to_string(player.getLethalCheatAttemptCount()));
    }
    else if (player.getLethalCheatAttemptCount() > 0)
    {
        lines.push_back("Trace interdite : ancienne tentative de cheat Léthal détectée");
        lines.push_back("Tentatives : " + std::to_string(player.getLethalCheatAttemptCount()));
    }

    if (player.hasZelefCorrosionPresent())
    {
        lines.push_back("Corrosion présente : " + std::to_string(player.getZelefMaxHpStolen()) + " PV max retenus");
    }

    if (player.hasGrinkaBossTheftPresent())
    {
        lines.push_back("Volé par un boss : Grinka détient encore quelque chose.");
    }

    if (player.hasBossEquipmentSeal())
    {
        lines.push_back("Équipement scellé : " + player.getBossEquipmentSealReason());
    }

    const std::vector<PlayerCurse>& curses = player.getActiveCurses();
    if (!curses.empty())
    {
        lines.push_back("");
        lines.push_back("Malédictions actives :");
        for (const PlayerCurse& curse : curses)
        {
            lines.push_back("- " + curse.name + " | niveau " + std::to_string(curse.curseLevel) + "/" + std::to_string(curse.maxCurseLevel) + " | " + curse.severity);
            lines.push_back("  > Catégories : " + curseCategorySummary(curse.symptomCategories));
            lines.push_back("  > Ancrage : " + curseAnchorText(curse));
            if (!curse.removalHint.empty())
            {
                lines.push_back("  > Piste : " + curse.removalHint);
            }
        }
    }

    if (lines.size() == 2)
    {
        lines.push_back("Aucune conséquence spéciale majeure visible pour le moment.");
    }

    showStatisticsScreen("ÉTATS SPÉCIAUX", "statistics.states.detail", lines);
}
