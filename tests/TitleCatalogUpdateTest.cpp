#include "progression/TitleCatalog.hpp"
#include "entity/Player.hpp"
#include "save/SaveManager.hpp"
#include "progression/DifficultyMode.hpp"
#include "progression/DeathRuleMode.hpp"

#include <cassert>
#include <filesystem>
#include <set>
#include <string>

int main()
{
    namespace fs = std::filesystem;
    fs::remove_all("assets/saves");

    assert(TitleCatalog::catalogVersion() == "V3.70.00");
    const auto& titles = TitleCatalog::availableTitleDefinitions();
    assert(titles.size() == 607);

    // Ensure zero duplicate title names across all 515 entries
    std::set<std::string> uniqueNames;
    for (const auto& def : titles)
    {
        assert(uniqueNames.insert(def.name).second);
    }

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

    const char* profileOrOptionalTitles[] = {
        "Ami du petit Dinotofu",
        "Œil de serrure"
    };
    for (const char* titleName : profileOrOptionalTitles)
    {
        const auto* definition = TitleCatalog::findTitleDefinition(titleName);
        assert(definition != nullptr);
        assert(!definition->requiredForUltimate);
    }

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

    // Inventory / storage / morphology title family added in V3.51.51.
    const char* expectedLifestyleTitles[] = {
        "Enfin de la place", "On pousse les murs", "Chaque chose à sa place",
        "Optimisation maximale", "Plein à craquer", "Ça rentre encore.",
        "Minimaliste", "Conservateur", "Réseau de stockage",
        "Plus léger qu'avant", "Taillé pour porter", "Silhouette travaillée",
        "Déménageur", "Sous le matelas", "Prêt pour le long voyage"
    };
    for (const char* titleName : expectedLifestyleTitles)
    {
        const auto* definition = TitleCatalog::findTitleDefinition(titleName);
        assert(definition != nullptr);
        assert(!definition->requiredForUltimate);
    }

    Player player;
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
