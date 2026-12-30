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
    if ((category == "villes_visitees" || category == "lieux_visites")
        && std::max(distinctKeys(player, "villes_visitees"), distinctKeys(player, "lieux_visites")) >= 10)
        player.grantTitle("Citoyen des dix bannières");
    if ((category == "atelier_ville_commandes" && total(player, category) > 0)
        || (category == "metier_artisan" && key == "commandes_honorees" && total(player, category) > 0))
        player.grantTitle("Client exigeant");
    if (category == "atelier_ville_commandes" && distinctKeys(player, category) >= 5)
        player.grantTitle("Pèlerin des comptoirs");
    if (category == "specialites_locales_achetees" && distinctKeys(player, category) >= 6)
        player.grantTitle("Connaisseur des terroirs");
    if ((category == "serments_actifs" && total(player, category) > 0)
        || (category == "serments_eglise" && total(player, category) > 0))
        player.grantTitle("Parole gravée");
    if ((category == "serments_actifs" || category == "serments_eglise")
        && std::max(distinctKeys(player, "serments_actifs"), distinctKeys(player, "serments_eglise")) >= 3)
        player.grantTitle("Porteur de trois vœux");
    if (category == "serments_rompus" && total(player, category) >= 1)
        player.grantTitle("Parole en carton");
    if (category == "serments_rompus" && distinctKeys(player, category) >= 2)
        player.grantTitle("Pas très catholique tout ça");
    if ((category == "serments_penitence" && total(player, category) > 0)
        || (category == "eglise" && key == "rupture_serment" && total(player, category) > 0))
        player.grantTitle("Retour à la case prière");
    if (category == "traumatismes_recus" || category == "traumatismes" || category == "cicatrices")
    {
        const int combinedTrauma = total(player, "traumatismes_recus") + total(player, "traumatismes") + total(player, "cicatrices");
        if (combinedTrauma >= 1) player.grantTitle("Marqué par le terrain");
        if (combinedTrauma >= 3) player.grantTitle("Collectionneur de pansements");
    }
    if (category == "traumatismes_apaises" && total(player, category) > 0)
        player.grantTitle("Thérapeutiquement validé");
    if ((category == "benediction_veille" && total(player, category) > 0)
        || (category == "eglise" && key == "veille_contre_le_seuil" && countFor(player, "eglise", "veille_contre_le_seuil") > 0))
        player.grantTitle("Pas aujourd'hui la faucheuse");
    if ((category == "heritage_recueilli" && total(player, category) > 0)
        || (category == "heritage" && total(player, category) > 0))
        player.grantTitle("Passage de flambeau");
    if (category == "archives_morts_consultees" && total(player, category) > 0)
        player.grantTitle("Mémoire des anciens");
    if ((category == "attributs_dnd_depenses" && total(player, category) > 0)
        || (category == "attributs_dnd" && key == "points_depenses" && countFor(player, "attributs_dnd", "points_depenses") > 0))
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
    if ((category == "atelier_ville_commandes" || category == "metier_artisan"
            || category == "reparations_forge_locale" || category == "preparations_alchimie_locale")
        && (total(player, "atelier_ville_commandes") + countFor(player, "metier_artisan", "commandes_honorees")) > 0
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

    // -------------------------------------------------------------------------
    // Complete canonical-event wiring for economy, companions, exploration,
    // oaths, rumors, rivals, bestiary, survival, morphology, and integrity.
    // -------------------------------------------------------------------------
    // Quests & Guild contracts
    if (category == "sessions_grand_rangement" || category == "sessions_rangement_radical" || category == "reparations_forge_locale")
    {
        if (total(player, category) >= 1) player.grantTitle("Intendant de terrain");
    }
    if (category == "chaines_quetes_finies" && total(player, category) >= 1)
        player.grantTitle("Chaîne tenue");
    if ((category == "quetes_groupe_terminees" || category == "tests_groupe_guilde_reussis") && total(player, category) >= 1)
        player.grantTitle("Partenaire fiable");
    if (category == "contrats_proceduraux_jour" && countFor(player, category, key) >= 5)
        player.grantTitle("Le panneau est vide, chef");
    if ((category == "contrats_encadres_bas_rang" && total(player, category) >= 3)
        || (category == "micro_quetes_route_partielles" && total(player, category) >= 2))
        player.grantTitle("Pas payé assez cher pour ça");
    if ((category == "micro_quetes_route_partielles" || category == "missions_deleguees_partielles") && total(player, category) >= 1)
        player.grantTitle("Presque héroïque");
    if ((category == "quetes_echouees" && total(player, category) >= 3)
        || (category == "amendes_guilde_payees" && total(player, category) >= 2))
        player.grantTitle("Désolé la guilde");

    // Economy, Vaults, Guild finance & Exchanges
    if (category == "coffres_achetes" || category == "monnaie_deposee_coffre"
        || category == "objets_deposes" || category == "materiaux_deposes" || category == "foyer_coffre_depots")
    {
        const int deposits = total(player, "monnaie_deposee_coffre")
            + total(player, "objets_deposes")
            + total(player, "materiaux_deposes")
            + total(player, "foyer_coffre_depots");
        if ((player.hasCityVault() || total(player, "coffres_achetes") > 0) && deposits >= 1)
            player.grantTitle("Sous clé");
        if (deposits >= 10)
            player.grantTitle("Écureuil prévoyant");
    }
    if (player.getInventory().getTotalCopper() >= 100000)
        player.grantTitle("Client VIP du continent");
    if (player.getInventory().getTotalCopper() >= 50000 && !player.hasCityVault())
        player.grantTitle("Toute ma fortune sur moi");
    if (player.getLevel() >= 2 && player.getInventory().getTotalCopper() == 0)
        player.grantTitle("Compte à zéro, style au max");
    if (player.getWorldDaysElapsed() >= 15 && player.getInventory().getTotalCopper() < 50 && total(player, "remboursements_guilde") == 0)
        player.grantTitle("Chaque pièce compte");
    if (category == "remboursements_guilde" || category == "guild_finance_credit_services")
    {
        const int repayments = total(player, "remboursements_guilde");
        if (repayments >= 1 && player.getInventory().getTotalCopper() < 25)
            player.grantTitle("Jusqu'au dernier cuivre");
        if (repayments >= 1)
            player.grantTitle("Dans le rouge");
        if (repayments >= 2)
            player.grantTitle("Dette réglée");
        if (repayments >= 3)
            player.grantTitle("La parole vaut de l'or");
    }
    if ((category == "achats_boutique" && total(player, category) >= 50)
        || (category == "consommables_utilises" && total(player, category) >= 50))
        player.grantTitle("Sponsor officiel de l'apothicaire");
    if (category == "ventes_boutique" && total(player, category) >= 30)
        player.grantTitle("Vide-grenier ambulant");
    if ((category == "echanges_donnes" || category == "echanges_recus") && total(player, category) >= 1)
        player.grantTitle("Marché conclu");
    if (category == "loyers_logement_payes" && total(player, category) >= 4)
        player.grantTitle("Le propriétaire avait déjà les clés en main");
    if ((category == "retours_ville_charge_extreme" && total(player, category) >= 1)
        || (category == "sorties_equipement_lourd" && total(player, category) >= 3))
        player.grantTitle("Inventaire trop lourd");
    if (category == "consommables_utilises" && total(player, category) >= 15)
        player.grantTitle("Potion avant réflexion");

    // Companions, Command, Duo & Employer Teams
    if (category == "recrues_engagees")
    {
        if (distinctKeys(player, category) >= 5)
            player.grantTitle("La bande est réunie");
        if (distinctKeys(player, category) >= 4)
            player.grantTitle("Chef de bande internationale");
    }
    if (category == "salaires_recrues_payes" && total(player, category) >= 10 && total(player, "salaires_recrues_impayes") == 0)
        player.grantTitle("RH exemplaire");
    if (category == "equipement_recrues" && distinctKeys(player, category) >= 3)
        player.grantTitle("Garde-robe d'escouade");
    if ((category == "recrues_evacuees_infirmerie" || category == "recrues_retour_soins") && total(player, category) >= 1)
        player.grantTitle("Personne derrière");
    if ((total(player, "recrues_evacuees_infirmerie") + total(player, "recrues_infirmerie_recuperees")) >= 3)
        player.grantTitle("On te ramènera");
    if (category == "quetes_personnelles_recrues_terminees" && total(player, category) >= 1)
        player.grantTitle("Ce n'était pas qu'un contrat");
    if (category == "semaines_actives_recrues" && total(player, category) >= 4)
        player.grantTitle("Vieille équipe");
    if (category == "paiements_dettes_infirmerie" && total(player, category) >= 1)
        player.grantTitle("La facture est réglée");
    if ((category == "ordres_tactiques_joueur" || category == "ordre_manuel_recrues") && total(player, category) >= 5)
        player.grantTitle("À vos ordres");
    if ((category == "rotations_tactiques_alliees" || category == "rotations_tactiques_alliees_boss"
            || category == "rotations_tactiques_employeur" || category == "rotations_tactiques_employeur_boss")
        && (total(player, "rotations_tactiques_alliees") + total(player, "rotations_tactiques_alliees_boss")
            + total(player, "rotations_tactiques_employeur") + total(player, "rotations_tactiques_employeur_boss")) >= 3)
        player.grantTitle("Chef de terrain");
    if (category == "participation_recrues" && total(player, category) >= 5 && total(player, "recrues_tombees_combat") == 0)
        player.grantTitle("Tout le monde rentre");
    if ((category == "sauvetages_relation_recrues" || category == "sauvetages_groupes_reussis")
        && (total(player, "sauvetages_relation_recrues") + total(player, "sauvetages_groupes_reussis")) >= 2)
        player.grantTitle("Je couvre tes arrières");
    if (category == "relation_recrues" && total(player, category) >= 10)
        player.grantTitle("Pas besoin de le répéter");
    if (category == "recrues_refus_ordres_dangereux" && total(player, category) >= 1)
    {
        player.grantTitle("Tu avais raison");
        player.grantTitle("Mauvais ordre");
    }
    if (category == "switch_recrues_combat" && total(player, category) >= 1)
        player.grantTitle("Relève assurée");
    if ((category == "rotations_tactiques_alliees_boss" || category == "team_employer_order_reviews") && total(player, category) >= 1)
    {
        player.grantTitle("Le chef tombe, l'équipe reste");
        player.grantTitle("Je prends la suite");
    }
    if (category == "team_employer_reserve_entries" && total(player, category) >= 1)
    {
        player.grantTitle("Relève assurée");
        player.grantTitle("À mon tour");
    }
    if (category == "soins_relation_recrues" && total(player, category) >= 1)
        player.grantTitle("T'avais pas le droit de tomber");
    if (category == "techniques_combinees_alliees")
    {
        const int duos = total(player, category);
        if (duos >= 1 && total(player, "duo_combats_partages") >= 1) player.grantTitle("Mieux à deux");
        if (duos >= 3) player.grantTitle("Comme un seul homme");
        if (duos >= 6) player.grantTitle("Sans un mot");
        if (duos >= 10) player.grantTitle("Parfaitement synchronisés");
    }
    if (category == "sauvetages_relation_recrues" && total(player, category) >= 2)
        player.grantTitle("Je savais que tu serais là");
    if (category == "duo_combats_partages")
    {
        if (total(player, category) >= 5) player.grantTitle("Jusqu'au bout");
        if (total(player, category) >= 10) player.grantTitle("Confiance aveugle");
    }
    if (category == "team_employment_history" && total(player, category) >= 1)
        player.grantTitle("Sous contrat");
    if (category == "team_employment_missions_completed")
    {
        if (total(player, category) >= 3 && total(player, "team_employment_discipline_history") == 0)
            player.grantTitle("Employé modèle");
        if (total(player, category) >= 5 && distinctKeys(player, "team_employment_history") >= 2)
            player.grantTitle("Sans rancune");
    }
    if (category == "team_employment_discipline_history")
    {
        if (total(player, category) >= 1) player.grantTitle("Mise à pied");
        if (total(player, category) >= 2) player.grantTitle("Vous êtes viré.");
    }
    if (category == "boss_finie_par_recrues" || category == "boss_finie_par_equipe_employeuse_reserve"
        || category == "team_victories_without_personal_clear")
    {
        if (total(player, category) >= 1) player.grantTitle("Mission accomplie, techniquement");
    }

    // Survival, Lethal Rescue, Mana & Hybrid Mastery
    if (category == "survies_lethales_equipe" || category == "tentatives_sauvetage_lethal_equipe")
    {
        if (total(player, "survies_lethales_equipe") >= 1)
        {
            player.grantTitle("Deuxième souffle");
            player.grantTitle("Ils m'ont ramené");
            player.grantTitle("Revenu de loin");
            player.grantTitle("Je leur dois la vie");
        }
    }
    if ((category == "survies_lethales_esprit" || category == "survies_lethales_equipe")
        && (total(player, "survies_lethales_esprit") + total(player, "survies_lethales_equipe")) >= 2)
        player.grantTitle("Pas aujourd'hui");
    if ((category == "recrues_tombees_combat" || category == "team_employer_members_fallen")
        && total(player, category) >= 1 && player.getVictories() > 0)
    {
        player.grantTitle("Le dernier témoin");
        player.grantTitle("Dernier rempart");
    }
    if ((category == "soins_infirmerie_joueur" || category == "infirmerie_joueur_transferts") && total(player, category) >= 1)
        player.grantTitle("On me croyait mort");
    if (category == "mana_awakening" && key != "cheat_awakening" && total(player, category) >= 1)
        player.grantTitle("Je le sens...");
    if (category == "competences_actives_utilisees")
    {
        if (total(player, "mana_awakening") >= 1 && total(player, category) >= 5) player.grantTitle("Premier écho");
        if (total(player, "mana_awakening") >= 1 && total(player, category) >= 25) player.grantTitle("Résonance");
    }
    if (category == "entrainement_croise" && total(player, category) >= 1)
    {
        player.grantTitle("Pas né pour ça");
        player.grantTitle("Finalement, peut-être");
    }
    if (category == "maitrise_action")
    {
        if (total(player, category) >= 20) player.grantTitle("Maître de sa voie");
        if (distinctKeys(player, category) >= 2) player.grantTitle("Finalement, peut-être");
        if (distinctKeys(player, category) >= 4) player.grantTitle("Deux voies, un seul combattant");
    }
    if ((category == "artisanat_combat" && total(player, category) >= 3)
        || (category == "categories_armes_utilisees" && distinctKeys(player, category) >= 3))
        player.grantTitle("Tout est une arme");
    if (category == "interruptions_competences_ennemies")
    {
        if (total(player, category) >= 2) player.grantTitle("J'avais prévu le coup");
        if (total(player, category) >= 5) player.grantTitle("Casseur de rythme");
    }
    if (category == "actions_tactiques_combat" && total(player, category) >= 15)
        player.grantTitle("Pas besoin de force brute");
    if (category == "posture_tir" && total(player, category) >= 1)
        player.grantTitle("Corde tendue à bloc");

    // Exploration, Biomes, Rumors, Rivals, Reputation, Oaths, Equipment Memory & Bestiary
    if (category == "voyages" && total(player, category) >= 25)
        player.grantTitle("Semelles usées jusqu'à la corde");
    if (category == "lieux_visites")
    {
        if (distinctKeys(player, category) >= 5
            && (player.getInventory().getWeaponCount() + player.getInventory().getArmorCount()) >= 5)
            player.grantTitle("Pas là pour les cartes postales");
        if (distinctKeys(player, category) >= 6)
            player.grantTitle("Plus loin encore");
    }
    if ((category == "repos_auberge" || category == "repos_maison")
        && (total(player, "repos_auberge") + total(player, "repos_maison")) >= 30)
        player.grantTitle("Encore cinq minutes...");
    if ((category == "nuits_lunaires" || category == "nuits_securisees" || category == "lunes_participees")
        && (total(player, "nuits_lunaires") + total(player, "nuits_securisees") + total(player, "lunes_participees")) >= 15)
        player.grantTitle("Pas peur du noir");
    if (category == "materiaux_ramasses" && total(player, category) >= 50)
        player.grantTitle("Cueilleur compulsif");
    if (category == "interactions_non_combat_biome")
    {
        if (distinctKeys(player, category) >= 3) player.grantTitle("Curieux de nature");
        if (total(player, category) >= 10) player.grantTitle("Rien n'est décoratif");
    }
    if ((category == "micro_evenements_biome" && total(player, category) >= 1)
        || (category == "decouvertes_route" && total(player, category) >= 3))
        player.grantTitle("Là où personne ne regarde");
    if ((total(player, "evenements_route") + total(player, "micro_evenements_biome") + total(player, "interactions_non_combat_biome")) >= 15)
        player.grantTitle("J'ai laissé des traces");
    if (category == "decouvertes_route" && total(player, category) >= 5)
        player.grantTitle("Plus loin encore");
    if (category == "world_rumors" || category == "rumeurs_route" || category == "rumeurs_groupes_pnj" || category == "rumeurs_rivaux")
    {
        const int rumorCount = total(player, "world_rumors") + total(player, "rumeurs_route")
            + total(player, "rumeurs_groupes_pnj") + total(player, "rumeurs_rivaux");
        if (rumorCount >= 1) player.grantTitle("On raconte que...");
        if (rumorCount >= 3) player.grantTitle("On parle de toi");
        if (rumorCount >= 20) player.grantTitle("Radio taverne officielle");
        if (distinctKeys(player, "world_rumors") >= 2) player.grantTitle("De bouche à oreille");
        if (distinctKeys(player, "world_rumors") >= 5) player.grantTitle("Tout se sait");
    }
    if (category == "world_rumor_contradictions" && total(player, category) >= 1)
        player.grantTitle("J'ai entendu autre chose");
    if (category == "world_rumor_confirmations" && total(player, category) >= 2)
        player.grantTitle("La vérité voyage lentement");
    if (category == "rivaux_confirmes" || category == "rumeurs_rivaux")
    {
        const int rivals = total(player, "rivaux_confirmes");
        if (rivals >= 1) player.grantTitle("On se connaît, non ?");
        if (rivals >= 2)
        {
            player.grantTitle("Cicatrices partagées");
            player.grantTitle("Il revient encore...");
        }
        if (rivals >= 3)
        {
            player.grantTitle("Cette fois, c'est fini");
            player.grantTitle("Une vieille affaire");
            player.grantTitle("Chasseur de chasseurs");
        }
    }
    if ((category == "biens_voles_recuperes" || category == "grinka_biens_recuperes") && total(player, category) >= 1)
        player.grantTitle("Pas touche à mes affaires !");
    if (category == "objets_avec_memoire")
    {
        if (total(player, category) >= 3) player.grantTitle("Cette lame a une histoire");
        if (total(player, category) >= 5)
        {
            player.grantTitle("Pas qu'un bout de métal");
            player.grantTitle("Lié à l'acier");
        }
        if (total(player, category) >= 10) player.grantTitle("Je ne la remplacerai pas");
    }
    if (category == "battlefield_recovery_success" && total(player, category) >= 1)
        player.grantTitle("C'est bien la mienne");
    if (category == "serments_eglise" && total(player, category) >= 1)
    {
        player.grantTitle("Ma parole me lie");
        if (total(player, "serments_rompus") == 0 && player.getWorldDaysElapsed() >= 15)
        {
            player.grantTitle("Parole tenue");
            if (distinctKeys(player, "serments_eglise") >= 2)
                player.grantTitle("Équilibre sur le fil");
        }
    }
    if (category == "serments_rompus" && total(player, category) >= 1)
        player.grantTitle("Parjure");
    if (category == "reputation_locale_positive" || category == "reputation_locale_negative"
        || category == "rehabilitations_locales" || category == "pardons_guilde_progressifs"
        || category == "bannissements_guilde_actifs")
    {
        int highCities = 0;
        int badCities = 0;
        for (const City& city : City::getCatalog())
        {
            const int sc = LocalReputationSystem::score(player, city.getId());
            if (sc >= 25) player.grantTitle("Enfant du pays");
            if (sc >= 10) ++highCities;
            if (sc <= -5) ++badCities;
        }
        if (badCities >= 1 || total(player, "bannissements_guilde_actifs") >= 1)
            player.grantTitle("Persona non grata");
        if (total(player, "rehabilitations_locales") >= 1 || total(player, "pardons_guilde_progressifs") >= 1)
            player.grantTitle("Racheter ses erreurs");
        if (highCities >= 1 && badCities >= 1)
            player.grantTitle("Deux villes, deux visages");
        if (countPositiveReputationCities(player) >= 8)
            player.grantTitle("Tout le monde me connaît");
        if (total(player, "reputation_locale_positive") >= 5 && total(player, "reputation_locale_negative") >= 3)
            player.grantTitle("Pas partout en bien");
    }
    if (player.getHistoricalEvents().size() >= 40u)
        player.grantTitle("Une histoire à raconter");
    if ((total(player, "relations_pnj_positives") + total(player, "groupes_pnj_contacts") + total(player, "reseau_aventuriers_retenus")) >= 5)
        player.grantTitle("Je connais quelqu'un");
    if (player.getLevel() >= 25 && total(player, "team_employment_history") == 0 && total(player, "clan_hq_state") == 0)
        player.grantTitle("Aucun camp");
    if (player.getCanonicalJournalRecords().size() >= 60u)
        player.grantTitle("Plusieurs vies");
    if (category == "reapers13_protocol_responses" && total(player, category) >= 1)
        player.grantTitle("Signal reçu");
    if (category == "reapers13_observation" && total(player, category) >= 1)
        player.grantTitle("Sous observation");
    if (!player.isAlteredByCheats() && player.getLevel() >= 30)
        player.grantTitle("Rien à signaler");
    if (!player.isAlteredByCheats() && (player.getLevel() >= 100 || player.getBossesKilled() >= 10))
        player.grantTitle("Pur jusqu'au bout");
    if (category == "changements_morphologie" || category == "programme_morphologie")
    {
        if (contains(label, "Fine") || contains(label, "Fin"))
        {
            player.grantTitle("Plume au vent");
            if (total(player, "changements_morphologie") >= 1) player.grantTitle("Affûté comme une lame");
        }
    }
    if (category == "ennemis_tues" || category == "ennemis_croises")
    {
        int slimes = 0;
        int wolves = 0;
        int undead = 0;
        int goblins = 0;
        for (const PlayerJournalRecord& rec : player.getCanonicalJournalRecords())
        {
            if (rec.category != "ennemis_tues" || rec.count <= 0) continue;
            const std::string low = rec.key + " " + rec.label;
            if (contains(low, "Slime") || contains(low, "slime") || contains(low, "Gelée") || contains(low, "gelée")) slimes += rec.count;
            if (contains(low, "Loup") || contains(low, "loup") || contains(low, "Bête") || contains(low, "bête")) wolves += rec.count;
            if (contains(low, "Squelette") || contains(low, "squelette") || contains(low, "Goule") || contains(low, "goule") || contains(low, "Mort") || contains(low, "mort")) undead += rec.count;
            if (contains(low, "Gobelin") || contains(low, "gobelin") || contains(low, "Pillard") || contains(low, "pillard")) goblins += rec.count;
        }
        if (slimes >= 10) player.grantTitle("Encore un slime ?");
        if (slimes >= 25) player.grantTitle("Ça colle aux bottes");
        if (wolves >= 20) player.grantTitle("Plus un os pour les loups");
        if (undead >= 10) player.grantTitle("Os remis au silence");
        if (undead >= 20) player.grantTitle("Démonteur de squelettes");
        if (goblins >= 25) player.grantTitle("Pas touche à mon sac !");
        if (std::max(distinctKeys(player, "ennemis_croises"), distinctKeys(player, "ennemis_tues")) >= 30)
            player.grantTitle("Bestiaire bien garni");
    }
    if (category == "boss_tues" && (player.isBossDefeated(11) || player.isBossDefeated(36)))
    {
        player.grantTitle("Erreur impossible");
        player.grantTitle("Je lis les menus maintenant");
    }
    if (category == "heritage" && total(player, category) >= 1)
        player.grantTitle("C'est technique, c'est dans la famille");
    if (category == "d20_crit_fail" && total(player, category) >= 5)
        player.grantTitle("Banni de la chance");
    if (category == "d20_crit_success")
    {
        if (total(player, category) >= 10) player.grantTitle("Les dés sont pipés ?");
        if (total(player, category) >= 5) player.grantTitle("Luck is a skill");
        if (total(player, category) >= 15) player.grantTitle("C'était prévu.");
    }
    if (category == "element_burn_applied" && total(player, category) >= 20)
        player.grantTitle("Ça sent le roussi par ici");
    if (category == "element_frost_applied" && total(player, category) >= 20)
        player.grantTitle("Reste cool (littéralement)");
    if (category == "element_shock_applied" && total(player, category) >= 20)
        player.grantTitle("Coup de jus maison");
    if (category == "element_poison_applied" && total(player, category) >= 20)
        player.grantTitle("Ça pique un peu, non ?");
    if (category == "element_reactions" && total(player, category) >= 15)
        player.grantTitle("Réaction en chaîne");
    if (category == "garde_utilisee" && total(player, category) >= 25)
        player.grantTitle("Bloquer, c'est tout un art");
    if (category == "armes_cassees_combat" && total(player, category) >= 3)
        player.grantTitle("Encore une arme au cimetière");
    if (category == "pieges_declenches_explo" && countFor(player, category, key) >= 3)
        player.grantTitle("Aimant à pièges");
    if (category == "pieges_dejoues_explo" && total(player, category) >= 10)
        player.grantTitle("Démineur au pas de velours");
    if (category == "sessions_jeu" && total(player, category) >= 10)
        player.grantTitle("Et c'est reparti !");
    if (category == "menus_parametres_ouverts" && distinctKeys(player, category) >= 4)
        player.grantTitle("Explorateur de menus");
    if (category == "boutiques_visitees_sans_achat" && total(player, category) >= 5)
        player.grantTitle("Lèche-vitrine");
    if (category == "achats_boutique_promo" && total(player, category) >= 1)
        player.grantTitle("Chasseur de bonnes affaires");
    if (category == "achats_boutique_jour_j" && total(player, category) >= 1)
        player.grantTitle("Premier devant l'étal");
    if (category == "achats_boutique_convoite" && total(player, category) >= 1)
        player.grantTitle("Ça vaut son prix");
    if (category == "plans_artisanat_appris")
    {
        // 3 plans de depart sont connus de base -> +2 appris = 5 connus, +21 appris = les 24 du catalogue.
        const int learnedCount = distinctKeys(player, category);
        if (learnedCount >= 2) player.grantTitle("Carnet d'atelier");
        if (learnedCount >= 21) player.grantTitle("Bibliothèque d'artisan");
    }
    if (category == "plans_decouverts_terrain" && total(player, category) >= 1)
        player.grantTitle("Trouvé dans la poussière");
    if (category == "crafts_maitre_oeuvre" && total(player, category) >= 1)
        player.grantTitle("Sceau du maître-œuvre");
    if (category == "crafts_potions_pct" && total(player, category) >= 1)
        player.grantTitle("Alchimie proportionnelle");
    if (category == "evolution_classe" && total(player, category) >= 1)
        player.grantTitle("Éveil de vocation");
    if (category == "objet_trait_natif" && total(player, category) >= 1)
        player.grantTitle("Pièce singulière");
    if (category == "objet_qualite_legende" && total(player, category) >= 1)
        player.grantTitle("Travail de légende");
    if (category == "objet_qualite_defectueuse" && total(player, category) >= 1)
        player.grantTitle("Système D");
    if (category == "echos_compte_rencontres" && total(player, category) >= 1)
        player.grantTitle("Une impression de déjà vu");
    if (category == "echos_compte_duels" && total(player, category) >= 1)
        player.grantTitle("Miroir sur le sable");
    if (category == "echos_compte_recrutes" && distinctKeys(player, category) >= 2)
        player.grantTitle("Équipe 100 % maison");
    if (category == "echo_compte_romance" && total(player, category) >= 1)
        player.grantTitle("Un peu narcissique quand même");
    if (category == "echo_compte_tromperie" && total(player, category) >= 1)
        player.grantTitle("Pris(e) la main dans le multivers");
    if (category == "echos_compte_adieu" && total(player, category) >= 1)
        player.grantTitle("Dernier adieu d'un écho");
    if (category == "reservations_boutique_prises" && total(player, category) >= 1)
        player.grantTitle("Mets-le moi de côté");
    if (category == "echo_compte_refus_eveil" && total(player, category) >= 1)
        player.grantTitle("C'est pas toi qui décides");
    if (category == "reservations_boutique_expirees" && total(player, category) >= 1)
        player.grantTitle("J'avais oublié mon ticket");
    if (category == "pieces_regionales_obtenues" && total(player, category) >= 1)
        player.grantTitle("Savoir-faire local");
    if (category == "contrats_regionaux_reussis" && total(player, category) >= 1)
        player.grantTitle("Aux couleurs de la région");
}
