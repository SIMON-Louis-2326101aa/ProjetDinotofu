#include "progression/TitleProgressSystem.hpp"

#include "entity/Player.hpp"
#include "world/City.hpp"
#include "world/LocalReputationSystem.hpp"

#include <algorithm>
#include <set>
#include <string>

namespace
{
    bool contains(const std::string& text, const std::string& fragment)
    {
        return text.find(fragment) != std::string::npos;
    }

    int total(const Player& player, const std::string& category)
    {
        return player.getCanonicalJournalCategoryTotal(category);
    }

    int countFor(const Player& player, const std::string& category, const std::string& key)
    {
        for (const PlayerJournalRecord& record : player.getCanonicalJournalRecords())
        {
            if (record.category == category && record.key == key) return record.count;
        }
        return 0;
    }

    int distinctKeys(const Player& player, const std::string& category)
    {
        int count = 0;
        for (const PlayerJournalRecord& record : player.getCanonicalJournalRecords())
        {
            if (record.category == category && record.count > 0) ++count;
        }
        return count;
    }

    int lastDayForCategory(const Player& player, const std::string& category)
    {
        int latest = -1;
        for (const PlayerJournalRecord& record : player.getCanonicalJournalRecords())
        {
            if (record.category == category && record.count > 0)
            {
                latest = std::max(latest, record.lastDay);
            }
        }
        return latest;
    }

    int countPositiveReputationCities(const Player& player)
    {
        int positiveCities = 0;
        for (const City& city : City::getCatalog())
        {
            if (LocalReputationSystem::score(player, city.getId()) > 0)
            {
                ++positiveCities;
            }
        }
        return positiveCities;
    }

    int distinctInnCities(const Player& player)
    {
        std::set<std::string> cities;
        for (const PlayerJournalRecord& record : player.getCanonicalJournalRecords())
        {
            if ((record.category == "repos_auberge" || record.category == "repas_auberge") && record.count > 0)
            {
                if (!record.key.empty()) cities.insert(record.key);
            }
        }
        return static_cast<int>(cities.size());
    }
}

void TitleProgressSystem::onCanonicalEvent(
    Player& player,
    const std::string& category,
    const std::string& key,
    const std::string& label)
{
    // Clan headquarters and artisans.
    if (category == "clan_hq_state" && key == "built") player.grantTitle("On a un QG !");
    if (category == "clan_hq_building_expansions" && key == "level_2") player.grantTitle("Ce n'est plus une cabane");
    if (category == "clan_hq_building_expansions" && key == "level_3") player.grantTitle("Ça devient sérieux");
    if (category == "clan_hq_building_expansions" && total(player, category) >= 4)
        player.grantTitle("Le château fort de la famille");
    if (category == "clan_hq_extra_beds" && key == "bed_5") player.grantTitle("Il reste une chambre ?");
    if (category == "clan_hq_quest_board_upgrades" && key == "level_2") player.grantTitle("Le tableau travaille aussi");
    if (category == "clan_hq_mission_chest_withdrawals" && total(player, category) > 0) player.grantTitle("La caisse du patron");
    if (category == "clan_hq_bar_visits" && total(player, category) > 0) player.grantTitle("Une tournée pour le clan !");
    if (category == "clan_hq_festivals" && total(player, category) > 0)
    {
        player.grantTitle("On avait dit petite fête");
        if (total(player, category) >= 5)
        {
            player.grantTitle("On se souvient de rien, donc c'était bien");
        }
        if (total(player, "clan_hq_bar_theme") > 0)
        {
            player.grantTitle("Tournée générale, ambiance garantie !");
        }
    }
    if (category == "clan_hq_bar_theme" && total(player, "clan_hq_festivals") > 0)
        player.grantTitle("Tournée générale, ambiance garantie !");
    if (category == "clan_hq_comfort_decor_upgrades" && key == "level_1") player.grantTitle("Comme à la maison");
    if (category == "clan_hq_forge_workshop_upgrades" && key == "level_1") player.grantTitle("Ça va forger.");
    if (category == "clan_hq_blacksmith_hires" && key == "active") player.grantTitle("Forgeron maison");
    if (category == "clan_hq_blacksmith_milestones" && contains(label, "niveau d'artisan 5")) player.grantTitle("C'est en forgeant...");
    if (category == "clan_hq_blacksmith_specializations" && total(player, category) > 0) player.grantTitle("Chacun sa spécialité");
    if (category == "clan_hq_blacksmith_friend_discounts" && total(player, category) > 0) player.grantTitle("Prix d'ami");
    if (category == "clan_hq_alchemist_jobs" && key == "completed") player.grantTitle("Cuvée maison du QG");
    if (category == "clan_hq_blacksmith_apprentice" && key == "active" && total(player, "clan_hq_forge_workshop_upgrades") >= 2)
        player.grantTitle("L'enclume et l'apprenti");
    if (category == "clan_hq_forge_workshop_upgrades" && total(player, category) >= 2 && total(player, "clan_hq_blacksmith_apprentice") > 0)
        player.grantTitle("L'enclume et l'apprenti");
    if (category == "clan_hq_specialization" && key == "chosen")
    {
        if (contains(label, "expedition_company")) player.grantTitle("Bannière des expéditions");
        else if (contains(label, "artisan_circle")) player.grantTitle("Bannière de l'enclume");
        else if (contains(label, "watch_order")) player.grantTitle("Bannière de la lame");
        else if (contains(label, "merchant_guild")) player.grantTitle("Bannière du savoir");
    }
    if (category == "clan_hq_convoys" && total(player, category) >= 5) player.grantTitle("Livraison express");
    if (category == "clan_hq_convoys" && total(player, category) >= 15) player.grantTitle("Convoi sans rayure");
    if (category == "clan_hq_rivalry" && key == "resolved") player.grantTitle("Il ne restera qu'un QG dans ce quartier");
    if (category == "clan_hq_infirmary_upgrades" || category == "clan_hq_arcane_library_upgrades"
        || category == "clan_hq_training_hall_upgrades" || category == "clan_hq_logistics_depot_upgrades")
    {
        if (total(player, "clan_hq_infirmary_upgrades") > 0
            && total(player, "clan_hq_arcane_library_upgrades") > 0
            && total(player, "clan_hq_training_hall_upgrades") > 0
            && total(player, "clan_hq_logistics_depot_upgrades") > 0)
        {
            player.grantTitle("Tout équipé, clé en main");
        }
    }

    // Home, romance, cohabitation & adventurer network.
    if (category == "logement_principal" && contains(label, "Maison")) player.grantTitle("Enfin chez moi");
    if (category == "logement_principal" && contains(label, "achetée définitivement")) player.grantTitle("Plus de propriétaire");
    if (category == "loyers_logement_payes" && total(player, category) >= 3) player.grantTitle("Le loyer, cette quête hebdomadaire");
    if (category == "repos_maison" && total(player, category) > 0) player.grantTitle("Mon lit, mes règles");
    if (category == "rencontres_romantiques_proc" && distinctKeys(player, category) >= 5)
        player.grantTitle("Habitué des places publiques");
    if (category == "foyer_coloc_allie" && key == "active")
    {
        player.grantTitle("Clé sous le paillasson");
        if (!player.getHomeState().npcSpouseName.empty()
            && player.getHestiaStoryState().rescued
            && player.getHestiaStoryState().residence == "player_home")
        {
            player.grantTitle("On va manquer de chaises");
        }
    }
    if (category == "hestia_trouvailles" && total(player, category) >= 5)
        player.grantTitle("Gardien du caillou numéro 2");
    if (category == "langues_testees" && distinctKeys(player, category) >= 3)
        player.grantTitle("Traducteur officiel de Dinotofu");
    if (category == "couleurs_nom_changees" && total(player, category) >= 5)
        player.grantTitle("Indécis chromatique");
    if ((category == "foyer_repas_maison" || category == "foyer_coffre_retraits")
        && total(player, "foyer_repas_maison") >= 10
        && total(player, "foyer_coffre_retraits") > 0)
    {
        player.grantTitle("À table !");
    }
    if (category == "reseau_aventuriers_retenus" && distinctKeys(player, category) >= 3)
        player.grantTitle("Recruteur de terrain");
    if (category == "reseau_aventuriers_villes" && distinctKeys(player, category) >= 3)
        player.grantTitle("Recruteur cosmopolite");

    // Cross-training, cities, artisans, oaths, scars & legacy.
    if (category == "entrainement_croise" && total(player, category) > 0)
        player.grantTitle("Qui a dit qu'un guerrier ne savait pas lire ?");
    if (category == "villes_visitees" && distinctKeys(player, category) >= 10)
        player.grantTitle("Citoyen des dix bannières");
    if (category == "atelier_ville_commandes" && total(player, category) > 0)
        player.grantTitle("Client exigeant");
    if (category == "atelier_ville_commandes" && distinctKeys(player, category) >= 5)
        player.grantTitle("Pèlerin des comptoirs");
    if (category == "specialites_locales_achetees" && distinctKeys(player, category) >= 6)
        player.grantTitle("Connaisseur des terroirs");
    if (category == "serments_actifs" && total(player, category) > 0)
        player.grantTitle("Parole gravée");
    if (category == "serments_actifs" && distinctKeys(player, category) >= 3)
        player.grantTitle("Porteur de trois vœux");
    if (category == "serments_rompus" && total(player, category) >= 1)
        player.grantTitle("Parole en carton");
    if (category == "serments_rompus" && distinctKeys(player, category) >= 2)
        player.grantTitle("Pas très catholique tout ça");
    if (category == "serments_penitence" && total(player, category) > 0)
        player.grantTitle("Retour à la case prière");
    if (category == "traumatismes_recus" && total(player, category) >= 1)
        player.grantTitle("Marqué par le terrain");
    if (category == "traumatismes_recus" && total(player, category) >= 3)
        player.grantTitle("Collectionneur de pansements");
    if (category == "traumatismes_apaises" && total(player, category) > 0)
        player.grantTitle("Thérapeutiquement validé");
    if (category == "benediction_veille" && total(player, category) > 0)
        player.grantTitle("Pas aujourd'hui la faucheuse");
    if (category == "heritage_recueilli" && total(player, category) > 0)
        player.grantTitle("Passage de flambeau");
    if (category == "archives_morts_consultees" && total(player, category) > 0)
        player.grantTitle("Mémoire des anciens");
    if (category == "attributs_dnd_depenses" && total(player, category) > 0)
        player.grantTitle("Enfant du d20");
    if (category == "tenaille_avantage" && total(player, category) >= 10)
        player.grantTitle("Deux contre un, c'est mathématique");
    if (category == "rabais_charisme_boutique" && total(player, category) > 0)
        player.grantTitle("Baratin de comptoir");
    if (category == "mariage_pnj")
    {
        player.grantTitle("J'ai dit oui");
        player.grantTitle("Une place pour deux");
        player.grantTitle("Jusqu'à ce que la sauvegarde nous sépare");
    }
    if (category == "mariage_joueur")
    {
        player.grantTitle("J'ai dit oui");
        player.grantTitle("Jusqu'à ce que le ping nous sépare");
    }

    // Hestia. Titles after the rescue are intentionally not all ultimate prerequisites:
    // permanent-death runs can lose an AI companion for good before later relationship milestones.
    if (category == "hestia_arc" && key == "rescue") player.grantTitle("Dossier : retrouvée");
    if (category == "hestia_residence" && key == "player_home") player.grantTitle("Une colocataire de plus");
    if (category == "hestia_companion_training" && total(player, category) >= 5) player.grantTitle("Elle apprend... doucement");
    if (category == "hestia_artefact" && key == "granted") player.grantTitle("Un gant un peu trop attachant");
    if (category == "hestia_artefact" && key == "second_form") player.grantTitle("Deux formes valent mieux qu'une");
    if (category == "hestia_arc" && key == "sacrifice") player.grantTitle("Elle ne m'a pas laissé mourir");
    if (category == "hestia_visites" && total(player, category) >= 5 && player.getHestiaStoryState().trust >= 25)
        player.grantTitle("C'était ma première vraie amie");

    // Targeted bounties and persistent pursuit.
    if (category == "primes_enquetes" && total(player, category) > 0) player.grantTitle("Sur la piste");
    if (category == "primes_capturees_vivantes" && contains(label, "après reddition")) player.grantTitle("Viens sans faire d'histoire");
    if (category == "primes_capturees_vivantes" && contains(label, "après confrontation")) player.grantTitle("Il fallait vraiment en arriver là ?");
    if (category == "primes_capture_apres_relocalisation" && total(player, category) > 0) player.grantTitle("Pas assez loin");
    if (category == "primes_evasions_cibles" && countFor(player, category, key) >= 3) player.grantTitle("Tu peux courir...");
    if (category == "primes_pistes_interville_exploitees" && total(player, category) > 0) player.grantTitle("J'avais gardé la piste");

    // Quest follow-ups and intercity work.
    if (category == "suites_quete_terminees" && key == "mandatory") player.grantTitle("Évidemment, ce n'était pas fini.");
    if (category == "suites_quete_terminees" && key == "optional") player.grantTitle("Puisqu'on y est...");
    if (category == "contrats_interville_termines" && key == "information") player.grantTitle("Facteur officiel");
    if (category == "contrats_interville_termines" && key == "materials") player.grantTitle("Ce n'est pas une lettre, ça.");
    if (category == "contrats_interville_relais_multiples" && total(player, category) > 0) player.grantTitle("Avec correspondance");

    // Living-city and trade incidents.
    if (category == "evenements_ville_participation" && key == "harvest_festival") player.grantTitle("J'ai touché de l'herbe");
    if (category == "evenements_ville_participation" && key == "raid_defense_mobilization") player.grantTitle("On barricade d'abord");
    if (category == "incidents_commerciaux_resolus" && total(player, category) > 0)
    {
        player.grantTitle("Le convoi est arrivé... à peu près");
        player.grantTitle("Livreur sous tension");
    }
    if (category == "incidents_commerciaux_primes_publiees" && total(player, category) > 0)
        player.grantTitle("Il manquait quelque chose au chargement");
    if (category == "tensions_economiques_aidees" && total(player, category) > 0)
        player.grantTitle("Commis de crise");

    // Groupe B & audit V3.70.02 wired triggers.
    if (category == "boss_tues" && distinctKeys(player, category) >= 5)
        player.grantTitle("Chasseur de légendes");
    if (category == "observations_combat" && distinctKeys(player, category) >= 30)
        player.grantTitle("Mémoire photographique");
    if ((category == "compagnon_dinotofu" || category == "encyclopedie_bestiaire_consultee")
        && total(player, "compagnon_dinotofu") > 0
        && total(player, "encyclopedie_bestiaire_consultee") > 0)
    {
        player.grantTitle("Rat de bibliothèque");
    }
    if ((category == "repos_auberge" || category == "repas_auberge") && distinctInnCities(player) >= 8)
        player.grantTitle("Comme d'habitude, patron");
    if (category == "contrats_interville_termines" && total(player, category) >= 10)
        player.grantTitle("Toujours à l'heure (pour une fois)");
    if (category == "reputation_locale_positive" || category == "services_locaux_reussis"
        || category == "rehabilitations_locales" || category == "crime_local_stabilizations"
        || category == "incidents_commerciaux_resolus" || category == "pnj_servis"
        || category == "types_quetes_completees" || category == "lieux_visites"
        || category == "coffres_achetes" || category == "coffres_ameliores")
    {
        if (countPositiveReputationCities(player) >= 6)
        {
            player.grantTitle("Ami de tout le monde (ou presque)");
        }
    }
    if ((category == "rehabilitations_locales" || category == "crime_local_stabilizations"
            || category == "incidents_commerciaux_resolus")
        && total(player, category) > 0
        && LocalReputationSystem::score(player, player.getCurrentCityId()) > 0)
    {
        player.grantTitle("La ville se souviendra");
    }
    if ((category == "contrats_interville_relais_multiples" && total(player, category) > 0)
        || (category == "contrats_interville_termines" && total(player, category) > 0 && key != "late"))
    {
        player.grantTitle("Une livraison, zéro détour");
    }
    if (player.getCanonicalJournalRecords().size() >= 100u)
        player.grantTitle("Le registre est vivant");
    if ((category == "atelier_ville_commandes" || category == "reparations_forge_locale"
            || category == "preparations_alchimie_locale")
        && total(player, "atelier_ville_commandes") > 0
        && total(player, "reparations_forge_locale") > 0
        && total(player, "preparations_alchimie_locale") > 0)
    {
        player.grantTitle("Un atelier, trois savoir-faire");
    }
    if (category == "types_quetes_completees" && distinctKeys(player, category) >= 3)
        player.grantTitle("Pour une fois, tout s'est bien passé");
    if ((category == "primes_enquetes" || category == "primes_capturees_vivantes")
        && total(player, "primes_enquetes") > 0
        && total(player, "primes_capturees_vivantes") > 0)
    {
        player.grantTitle("Ni victime ni bourreau");
    }
    if ((category == "incidents_commerciaux_resolus" || category == "contrats_interville_termines")
        && total(player, "incidents_commerciaux_resolus") > 0
        && total(player, "contrats_interville_termines") > 0)
    {
        player.grantTitle("C'était pas dans le contrat");
    }
    if ((category == "clan_hq_blacksmith_jobs" && total(player, "clan_hq_blacksmith_specializations") > 0)
        || (category == "clan_hq_alchemist_jobs" && total(player, "clan_hq_alchemist_specialization") > 0))
    {
        player.grantTitle("Le dernier mot au contremaître");
    }
    if ((category == "clan_hq_daily_moments" || category == "clan_hq_social_moments")
        && (total(player, "clan_hq_daily_moments") + total(player, "clan_hq_social_moments")) >= 5)
    {
        player.grantTitle("La salle commune est pleine");
    }
    if ((category == "team_employment_missions_completed" || category == "quetes_groupe_terminees")
        && (total(player, "team_employment_missions_completed") + total(player, "quetes_groupe_terminees")) >= 10
        && total(player, "recrues_tombees_combat") == 0)
    {
        player.grantTitle("Le meilleur contrat : rentrer");
    }
    if (category == "objets_avec_memoire" && total(player, category) >= 3)
        player.grantTitle("L'équipement a une histoire");
    if ((category == "world_rumor_confirmations" || category == "rumeurs_route_confirmees")
        && total(player, category) > 0)
    {
        player.grantTitle("On en parlera à la taverne");
    }
    if (category == "foyer_moments_conjoint" || category == "foyer_moments_coloc" || category == "clan_hq_daily_moments")
    {
        const int today = player.getWorldDaysElapsed();
        const int homeDay = std::max(
            lastDayForCategory(player, "foyer_moments_conjoint"),
            lastDayForCategory(player, "foyer_moments_coloc")
        );
        const int hqDay = lastDayForCategory(player, "clan_hq_daily_moments");
        if (homeDay == today && hqDay == today)
        {
            player.grantTitle("C'était une journée normale");
        }
    }
    if (category == "hestia_trouvailles" && distinctKeys(player, category) >= 3)
        player.grantTitle("Encore un caillou ?");
    if (player.getInventory().getConsumableCount() >= 20)
        player.grantTitle("La pharmacie ambulante");
}
