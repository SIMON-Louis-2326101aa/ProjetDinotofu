#include "progression/TitleCatalog.hpp"
#include "entity/Player.hpp"
#include "item/consumable/ConsumableCatalog.hpp"
#include "save/SaveManager.hpp"
#include "progression/DifficultyMode.hpp"
#include "progression/DeathRuleMode.hpp"
#include "world/City.hpp"

#include <cassert>
#include <filesystem>
#include <set>
#include <string>

int main()
{
    namespace fs = std::filesystem;
    fs::remove_all("assets/saves");

    assert(TitleCatalog::catalogVersion() == "V3.73.00");
    const auto& titles = TitleCatalog::availableTitleDefinitions();
    assert(titles.size() == 669);

    const auto* lvl1PermadeathTitle = TitleCatalog::findTitleDefinition("Premier pas, dernier souffle");
    assert(lvl1PermadeathTitle != nullptr && !lvl1PermadeathTitle->requiredForUltimate);
    const auto* latePermadeathTitle = TitleCatalog::findTitleDefinition("Serment du seuil tardif");
    assert(latePermadeathTitle != nullptr && !latePermadeathTitle->requiredForUltimate);
    assert(TitleCatalog::findTitleDefinition("Témoin de la Lune de Sang") != nullptr);
    assert(TitleCatalog::findTitleDefinition("Veilleur de la Lune d'Arcane") != nullptr);
    assert(TitleCatalog::findTitleDefinition("Éveillé de la Lune de Sève") != nullptr);
    assert(TitleCatalog::findTitleDefinition("Sous la Lune d'Éclat") != nullptr);
    assert(TitleCatalog::findTitleDefinition("Chasseur de la Lune d'Ambre") != nullptr);
    assert(TitleCatalog::findTitleDefinition("Sous les cinq lunes") != nullptr);
    const char* newFeatureTrophies[] = {
        "Réveil à midi, sans regret",
        "Veille préparée",
        "Bain de sang rentable",
        "Défi sous lumière pure",
        "Visiteur d'outre-biome",
        "Couper la tête de la meute",
        "L'autre visage",
        "Rien à déclarer, monsieur l'agent",
        "Les mains dans le sac",
        "Médecine d'arrière-cour",
        "L'ombre du premier jour",
        "Tradition familiale douteuse",
        "Inscrit au registre des rivalités",
        "Bilan scellé",
        "Chasseur de bonnes affaires",
        "Premier devant l'étal",
        "Ça vaut son prix",
        "Carnet d'atelier",
        "Trouvé dans la poussière",
        "Sceau du maître-œuvre",
        "Alchimie proportionnelle",
        "Pièce singulière",
        "Travail de légende",
        "Système D",
        "Une impression de déjà vu",
        "Miroir sur le sable",
        "Équipe 100 % maison",
        "Un peu narcissique quand même",
        "Pris(e) la main dans le multivers",
        "Dernier adieu d'un écho",
        "Mets-le moi de côté",
        "C'est pas toi qui décides",
        "J'avais oublié mon ticket",
        "Savoir-faire local",
        "Aux couleurs de la région"
    };
    for (const char* tName : newFeatureTrophies)
    {
        const auto* def = TitleCatalog::findTitleDefinition(tName);
        assert(def != nullptr && !def->requiredForUltimate);
    }
    const auto* fullBpTitle = TitleCatalog::findTitleDefinition("Bibliothèque d'artisan");
    assert(fullBpTitle != nullptr && fullBpTitle->requiredForUltimate);

    // Ensure zero duplicate title names across all 654 entries
    std::set<std::string> uniqueNames;
    for (const auto& def : titles)
    {
        assert(uniqueNames.insert(def.name).second);
    }

    // Lossless canonical rename alias verification
    assert(TitleCatalog::canonicalizeTitleName("Trop pressé pour attendre") == "Le niveau, ça sert à quoi ?");
    assert(TitleCatalog::canonicalizeTitleName("Fashion victim du terminal") == "C'est moi ou ça brille ?");
    assert(TitleCatalog::canonicalizeTitleName("Trop de potions, pas assez de poches") == "La pharmacie ambulante");
    assert(TitleCatalog::canonicalizeTitleName("Une année avec Dinotofu") == "365 jours de mauvaises décisions avec Dinotofu");
    assert(TitleCatalog::findTitleDefinition("Trop pressé pour attendre") == TitleCatalog::findTitleDefinition("Le niveau, ça sert à quoi ?"));
    assert(TitleCatalog::findTitleDefinition("Fashion victim du terminal") == TitleCatalog::findTitleDefinition("C'est moi ou ça brille ?"));
    assert(TitleCatalog::findTitleDefinition("Trop de potions, pas assez de poches") == TitleCatalog::findTitleDefinition("La pharmacie ambulante"));
    assert(TitleCatalog::findTitleDefinition("Une année avec Dinotofu") == TitleCatalog::findTitleDefinition("365 jours de mauvaises décisions avec Dinotofu"));

    // Spot-check V3.68.00 additions (including Louis's custom selections & alternative groups)
    const char* v36800Titles[] = {
        "Client exigeant", "Pèlerin des comptoirs", "Ça passe ou ça casse (c'est passé)",
        "Parole gravée", "Porteur de trois vœux", "Pas très catholique tout ça",
        "Marqué par le terrain", "Thérapeutiquement validé", "Pas aujourd'hui la faucheuse",
        "Enfant du d20", "Touche-moi si tu peux", "Double vocation", "Triple destinée",
        "Mémoire musculaire", "Couteau suisse vivant", "Maître du geste pur",
        "Contre-Uno en acier", "Danseur entre les lames", "Ambulancier de donjon",
        "Le château fort de la famille", "Cuvée maison du QG", "Tout équipé, clé en main",
        "Un anneau pour les unir", "À table !", "Clé sous le paillasson", "Tête de mule",
        "Recruteur de terrain", "Ne pas déranger", "Recruteur cosmopolite",
        "Allergique au midi", "Gelée comestible", "Hablo Dinotofu",
        "Fashion victim du terminal", "J'ai failli quitter... non finalement",
        "Pas de spam ici", "Vie bien remplie", "Syndicat des cobayes",
        "On peut jouer dans la cour des grands",
        "Fin du célibat, et prêt pour les rendez-vous",
        "CV classé sans suite. Reviens quand tu auras plus d'auras",
        "Qui c'est le bleu maintenant ?",
        "Il m'en restait largement assez (1 PV)",
        "Amenez toute la famille tant que vous y êtes !",
        "Combat d'usure assumé (bon c'est long là quand même...)",
        "Mon arme ? Mes phalanges.",
        "Une année avec Dinotofu",
        "Démineur au pas de velours",
        "Légende absolue du registre",
        "Ça colle aux bottes",
        "Plus un os pour les loups",
        "La bande est réunie",
        "RH exemplaire",
        "On va manquer de chaises",
        "Traducteur officiel de Dinotofu",
        "Gardien du caillou numéro 2",
        "Toujours un œil sur la protégée",
        "Ça coupe moins bien en deux morceaux",
        "Maître des flèches (du clavier)",
        "Ils étaient combien déjà ?",
        "Réaction en chaîne",
        "Radio taverne officielle",
        "Le jeu tourne encore ?"
    };
    for (const char* titleName : v36800Titles)
    {
        assert(TitleCatalog::findTitleDefinition(titleName) != nullptr);
    }

    const auto* parryRank5 = TitleCatalog::findTitleDefinition("Contre-Uno en acier");
    assert(parryRank5 != nullptr && parryRank5->requiredForUltimate && parryRank5->ultimateAlternativeGroup == "mastery_rank5_branch");
    const auto* clanBanner = TitleCatalog::findTitleDefinition("Bannière des expéditions");
    assert(clanBanner != nullptr && clanBanner->requiredForUltimate && clanBanner->ultimateAlternativeGroup == "clan_spec_choice");
    const auto* originsNight = TitleCatalog::findTitleDefinition("Allergique au midi");
    assert(originsNight != nullptr && !originsNight->requiredForUltimate); // Race-specific stays outside Ultimate!

    const char* tutorialTitles[] = {
        "Rencontre avec notre cobaye",
        "J'ai lu le manuel"
    };
    for (const char* titleName : tutorialTitles)
    {
        const auto* definition = TitleCatalog::findTitleDefinition(titleName);
        assert(definition != nullptr);
        assert(definition->requiredForUltimate);
    }

    const auto* guideCompanion = TitleCatalog::findTitleDefinition("Ami du petit Dinotofu");
    assert(guideCompanion != nullptr && guideCompanion->requiredForUltimate);
    const auto* lockEye = TitleCatalog::findTitleDefinition("Œil de serrure");
    assert(lockEye != nullptr && !lockEye->requiredForUltimate);

    const char* v35702Titles[] = {
        "On a un QG !", "Ça devient sérieux", "Prix d'ami",
        "Enfin chez moi", "Mon lit, mes règles", "Jusqu'à ce que la sauvegarde nous sépare",
        "Jusqu'à ce que le ping nous sépare",
        "Dossier : retrouvée", "C'était ma première vraie amie",
        "Sur la piste", "Viens sans faire d'histoire", "J'avais gardé la piste",
        "Évidemment, ce n'était pas fini.", "Puisqu'on y est...",
        "Facteur officiel", "Ce n'est pas une lettre, ça.", "Avec correspondance",
        "J'ai touché de l'herbe", "On barricade d'abord",
        "Le convoi est arrivé... à peu près", "Il manquait quelque chose au chargement"
    };
    for (const char* titleName : v35702Titles)
    {
        assert(TitleCatalog::findTitleDefinition(titleName) != nullptr);
    }

    const auto* rentRoute = TitleCatalog::findTitleDefinition("Le loyer, cette quête hebdomadaire");
    const auto* ownershipRoute = TitleCatalog::findTitleDefinition("Plus de propriétaire");
    assert(rentRoute != nullptr && ownershipRoute != nullptr);
    assert(rentRoute->requiredForUltimate && ownershipRoute->requiredForUltimate);
    assert(rentRoute->ultimateAlternativeGroup == "home_financing_route");
    assert(ownershipRoute->ultimateAlternativeGroup == "home_financing_route");

    const auto* cheatTrophy = TitleCatalog::findTitleDefinition("On ne dira rien...");
    assert(cheatTrophy != nullptr);
    assert(!cheatTrophy->requiredForUltimate);

    const auto* reaperSignal = TitleCatalog::findTitleDefinition("Canal interdit");
    assert(reaperSignal != nullptr);
    assert(!reaperSignal->visibleBeforeUnlock);

    // Reaper-13 appartient au chef existant : ce n'est pas un titre de progression du joueur.
    assert(TitleCatalog::findTitleDefinition("Reaper-13") == nullptr);
    assert(TitleCatalog::findTitleDefinition("Cible prioritaire") != nullptr);

    // Storage & preparation progression milestones promoted to Ultimate 1-run in V3.70.02.
    const char* promotedUltimateTitles[] = {
        "Ami du petit Dinotofu", "Enfin de la place", "On pousse les murs",
        "Chaque chose à sa place", "Optimisation maximale", "Réseau de stockage",
        "Prêt pour le long voyage", "Voyageur organisé", "Préparation impeccable",
        "Encyclopédie vivante du terrain", "Chasseur de légendes", "Mémoire photographique",
        "Rat de bibliothèque", "Annonce-moi pendant dix minutes", "Comme d'habitude, patron",
        "Toujours à l'heure (pour une fois)", "Ami de tout le monde (ou presque)",
        "Le jeu tourne encore ?", "La ville se souviendra", "Une livraison, zéro détour",
        "Le registre est vivant", "Un atelier, trois savoir-faire",
        "Pour une fois, tout s'est bien passé"
    };
    for (const char* titleName : promotedUltimateTitles)
    {
        const auto* definition = TitleCatalog::findTitleDefinition(titleName);
        assert(definition != nullptr);
        assert(definition->requiredForUltimate);
    }

    // Lifestyle / surcharge / optional titles remain outside 1-run Ultimate.
    const char* expectedLifestyleTitles[] = {
        "Plein à craquer", "Ça rentre encore.",
        "Minimaliste", "Conservateur",
        "Plus léger qu'avant", "Taillé pour porter", "Silhouette travaillée",
        "Déménageur", "Sous le matelas", "Convoi sans rayure",
        "Ça tenait avec du fil", "Ni victime ni bourreau",
        "C'était pas dans le contrat", "Le dernier mot au contremaître",
        "La salle commune est pleine", "Le meilleur contrat : rentrer",
        "L'équipement a une histoire", "On en parlera à la taverne",
        "Le dîner a encore brûlé", "C'était une journée normale",
        "Encore un caillou ?", "On peut rester amis",
        "Les chiffres ne font pas tout"
    };
    for (const char* titleName : expectedLifestyleTitles)
    {
        const auto* definition = TitleCatalog::findTitleDefinition(titleName);
        assert(definition != nullptr);
        assert(!definition->requiredForUltimate);
    }

    Player player;
    // Verify legacy title alias preservation on Player & account merge.
    player.setLoadedTitles({"Trop pressé pour attendre", "Fashion victim du terminal"}, "Trop pressé pour attendre");
    assert(player.hasTitle("Le niveau, ça sert à quoi ?"));
    assert(player.hasTitle("C'est moi ou ça brille ?"));

    // Verify real canonical triggers for Groupe B & new V3.70.02 titles.
    for (int i = 1; i <= 5; ++i)
        player.recordCanonicalEvent("boss_tues", "boss_" + std::to_string(i), "Boss vaincu", 1);
    assert(player.hasTitle("Chasseur de légendes"));

    for (int i = 1; i <= 30; ++i)
        player.recordCanonicalEvent("observations_combat", "mob_" + std::to_string(i), "Observation", 1);
    assert(player.hasTitle("Mémoire photographique"));

    player.recordCanonicalEvent("compagnon_dinotofu", "consultation", "Guide", 1);
    player.recordCanonicalEvent("encyclopedie_bestiaire_consultee", "bestiary", "Bestiaire", 1);
    assert(player.hasTitle("Rat de bibliothèque"));

    for (int i = 1; i <= 8; ++i)
        player.recordCanonicalEvent("repos_auberge", "city_" + std::to_string(i), "Repos auberge", 1);
    assert(player.hasTitle("Comme d'habitude, patron"));

    for (int i = 1; i <= 10; ++i)
        player.recordCanonicalEvent("contrats_interville_termines", "delivery_" + std::to_string(i), "Livraison", 1);
    assert(player.hasTitle("Toujours à l'heure (pour une fois)"));
    assert(player.hasTitle("Une livraison, zéro détour"));

    const auto& cities = City::getCatalog();
    for (std::size_t i = 0; i < 6 && i < cities.size(); ++i)
    {
        player.setCurrentCityId(cities[i].getId());
        player.recordCanonicalEvent("services_locaux_reussis", cities[i].getId(), "Service local", 3);
    }
    assert(player.hasTitle("Ami de tout le monde (ou presque)"));

    player.recordCanonicalEvent("rehabilitations_locales", cities[0].getId(), "Réhabilitation locale", 1);
    assert(player.hasTitle("La ville se souviendra"));

    player.recordCanonicalEvent("atelier_ville_commandes", "c1", "Commande", 1);
    player.recordCanonicalEvent("reparations_forge_locale", "c1", "Forge", 1);
    player.recordCanonicalEvent("preparations_alchimie_locale", "c1", "Alchimie", 1);
    assert(player.hasTitle("Un atelier, trois savoir-faire"));

    player.recordCanonicalEvent("types_quetes_completees", "chasse", "Chasse", 1);
    player.recordCanonicalEvent("types_quetes_completees", "escorte", "Escorte", 1);
    player.recordCanonicalEvent("types_quetes_completees", "enquete", "Enquête", 1);
    assert(player.hasTitle("Pour une fois, tout s'est bien passé"));

    player.recordCanonicalEvent("objets_avec_memoire", "sword_1", "Entretien", 3);
    assert(player.hasTitle("L'équipement a une histoire"));

    player.recordCanonicalEvent("foyer_moments_conjoint", "total", "Foyer", 1);
    player.recordCanonicalEvent("clan_hq_daily_moments", "total", "QG", 1);
    assert(player.hasTitle("C'était une journée normale"));

    player.recordCanonicalEvent("hestia_trouvailles", "find_1", "Caillou 1", 1);
    player.recordCanonicalEvent("hestia_trouvailles", "find_2", "Ruban", 1);
    player.recordCanonicalEvent("hestia_trouvailles", "find_3", "Fleur", 1);
    assert(player.hasTitle("Encore un caillou ?"));

    for (int i = 0; i < 20; ++i)
        player.getInventory().addConsumable(ConsumableCatalog::createBasicHealingPotion());
    player.recordCanonicalEvent("achats_boutique", "potion_check", "Vérification stock potions", 1);
    assert(player.hasTitle("La pharmacie ambulante"));

    for (int i = 1; i <= 60; ++i)
        player.recordCanonicalEvent("journal_divers_test", "ev_" + std::to_string(i), "Événement", 1);
    assert(player.hasTitle("Le registre est vivant"));

    assert(!player.areHiddenTitlesRevealed());
    player.setRevealHiddenTitles(true);
    assert(player.areHiddenTitlesRevealed());

    const std::string account = "title_catalog_update_test";
    player.setOwnershipMetadata(account, account);
    assert(SaveManager::saveAccountSnapshot(account));
    assert(SaveManager::savePlayerSnapshot(player, account, DifficultyMode::Normal, DeathRuleMode::NonDefinitive));

    const auto summaries = SaveManager::listPlayableCharacters(account);
    assert(!summaries.empty());
    Player loaded;
    DifficultyMode loadedDifficulty = DifficultyMode::Easy;
    DeathRuleMode loadedDeathRule = DeathRuleMode::NonDefinitive;
    assert(SaveManager::loadPlayerSnapshot(summaries.front(), loaded, loadedDifficulty, loadedDeathRule));
    assert(loaded.areHiddenTitlesRevealed());

    fs::remove_all("assets/saves");
    return 0;
}
