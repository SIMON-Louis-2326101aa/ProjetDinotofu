// EN: Stable exploration map catalogue for future biome screens and current terminal previews.
// FR: Catalogue stable de carte d'exploration pour les futurs écrans de biomes et les aperçus terminal.
#include "world/WorldMap.hpp"

#include <algorithm>

const std::vector<WorldMapPlace>& WorldMap::getPlaces()
{
    static const std::vector<WorldMapPlace> places = {
        {"plain_gate_path", "Chemin de la grande porte", "Plaine sauvage", "Route juste après les remparts : faible danger, bons repères, herbes simples.", "prairie, remparts au loin, vent léger", 1, true, false, false},
        {"merchant_stone_marks", "Bornes des marchands", "Route commerciale", "Suite de bornes, traces de roues et points d'embuscade faciles à lire.", "route pavée, poussière de convois", 2, true, false, true},
        {"old_forest_edge", "Lisière ancienne", "Forêt ancienne", "Entrée de forêt où les racines gardent des marques de passage.", "sous-bois vert sombre", 4, true, false, true},
        {"slime_marsh_pools", "Flaques des slimes", "Mares gélatineuses", "Petites mares vivantes, utiles pour matériaux de slime mais salissantes.", "flaques colorées, brume basse", 3, true, false, true},
        {"lantern_bocage_core", "Bosquet aux lanternes", "Bocage aux lanternes", "Champignons lumineux, spores et pistes presque invisibles sans préparation.", "nuit bleue, lumières de champignons", 8, false, false, true},
        {"red_clay_first_dunes", "Premières dunes rouges", "Désert d'argile rouge", "Argile craquelée, chaleur sèche et illusions de distance.", "dunes rouges, mirages légers", 10, false, false, true},
        {"whistling_mine_lift", "Ascenseur de la Mine sifflante", "Mine sifflante", "Rails vibrants, cages métalliques et vieux échos de pioche.", "galerie minière, lampes chaudes", 5, true, false, true},
        {"cold_mountain_pass", "Col de la montagne froide", "Montagne froide", "Chemin exposé aux rafales, bon pour minerais et rencontres dangereuses.", "rochers froids, ciel blanc", 7, true, false, false},
        {"blue_mist_canals", "Canaux de brume bleue", "Canaux de brume bleue", "Canaux humides autour de Port-Lanterne, pleins de rumeurs et d'objets perdus.", "ponts bas, eau bleutée", 8, true, false, true},
        {"frost_oath_gate", "Porte du Glacier des Serments", "Glacier des Serments froids", "Glace bleue, serments anciens et froid mordant.", "glacier bleu, vent boréal", 15, true, false, true},
        {"troubled_marsh_reeds", "Roselière aux pas noyés", "Marais trouble", "Une langue d'eau sombre où des bulles suivent parfois les voyageurs à contre-courant.", "roseaux noirs, eau trouble, insectes pâles", 5, true, false, true},
        {"forgotten_cemetery_wall", "Mur des tombes sans nom", "Cimetière oublié", "Des stèles effacées se serrent derrière un mur fendu ; les traces fraîches y sont rarement rassurantes.", "pierres grises, herbes hautes, brume froide", 7, false, false, true},
        {"collapsed_ruins_gallery", "Galerie des arches tombées", "Ruines effondrées", "Un ancien passage dont les dalles réagissent encore parfois au mana et au poids des pas.", "arches brisées, poussière arcanique", 9, false, false, true},
        {"iron_firefly_orchard", "Verger des lucioles de fer", "Verger des lucioles de fer", "Des arbres noueux abritent des insectes métalliques dont les essaims dessinent des chemins trompeurs.", "arbres sombres, lueurs métalliques", 8, false, false, true},
        {"drowned_archive_stacks", "Rayonnages sous l'eau", "Archives noyées", "Des livres gonflés d'eau flottent entre des rayonnages inclinés ; certains fragments restent lisibles dans des langues anciennes.", "bibliothèque inondée, reflets verts", 10, false, false, true},
        {"gray_drake_nests", "Corniche des nids gris", "Falaises des drakes gris", "La roche porte des griffures profondes et des restes d'œufs trop gros pour des oiseaux.", "falaises, nids, ciel battu par le vent", 12, false, false, true},
        {"abandoned_fair_mirror", "Allée des miroirs ternis", "Foire abandonnée", "Des stands grincent sans vent et les miroirs cassés renvoient parfois un mouvement de trop.", "fanions déchirés, bois peint, miroirs", 11, false, false, true},
        {"split_bell_temple_steps", "Cent marches fendues", "Temple des cloches fendues", "Chaque marche porte une gravure différente ; les cloches sonnent parfois sans être touchées.", "sanctuaire givré, bronze fendu", 17, false, false, true},
        {"white_bone_quarry_cut", "Tranchée des fossiles blancs", "Carrière des os blancs", "La craie révèle ossements, outils abandonnés et sillons laissés par des machines disparues.", "craie blanche, fossiles, treuils", 12, false, false, true},
        {"underbridge_market", "Marché des arches basses", "Marché sous les ponts", "Une succession d'étals mobiles où l'origine d'un objet dépend beaucoup de la personne qui raconte son histoire.", "arches humides, lanternes basses", 9, true, false, true},
        {"weeping_statue_garden", "Jardin des visages mouillés", "Jardin des statues qui pleurent", "Les statues ruissellent même par temps sec et semblent changer d'expression quand on revient sur ses pas.", "marbre humide, haies silencieuses", 13, false, false, true},
        {"corruption_wood_vein", "Veine noire du sous-bois", "Bois de la Corruption", "La sève y est sombre et certaines racines se contractent au passage des êtres vivants.", "forêt malade, sève noire, spores", 16, false, false, true},
        {"dark_link_crypt", "Crypte des chaînes froides", "Crypte du Sombre-Lien", "Des anneaux rouillés couvrent les murs d'une crypte où le silence semble retenir les sons.", "crypte, chaînes, lueurs violettes", 18, false, false, true},
        {"mana_fairy_grove", "Clairière aux poussières bleues", "Bosquet des Fées du Mana", "Le mana se condense en poussière lumineuse et les petits habitants du lieu déplacent parfois les balises des voyageurs.", "clairière lumineuse, pollen de mana", 16, false, false, true},
        {"kitsune_nine_sparks", "Sentier des Neuf Étincelles", "Sanctuaire kitsuné des Neuf Étincelles", "Neuf lanternes marquent un sentier dont l'ordre change selon l'heure et l'humeur des esprits.", "torii, lanternes, feu follet", 18, false, false, true},
        {"pure_mana_confluence", "Confluence des trois halos", "Confluence du Mana pur", "Trois courants de mana se rencontrent sans se mélanger et altèrent brièvement sons, couleurs et sorts.", "rivières de mana, halos instables", 20, false, false, true},
        {"floating_island_anchor", "Ancre des îles flottantes", "Archipel des îles flottantes", "Des blocs de roche dérivent autour d'une ancienne ancre de pierre, reliés par des courants ascendants imprévisibles.", "îlots suspendus, nuages rapides", 23, false, false, true},
        {"city_arena_valebrume", "Arène urbaine de Valebrume", "Ville", "Arène de pierre réservée aux combats uniques et aux entraînements.", "arène de pierre, gradins simples", 1, true, true, false},
        {"pyrite_blood_lake", "Lac couleur sang de Pyrite", "Bois de la Corruption", "Étendue sombre bordée d'arbres tordus, réputée à la frontière de l'Empire de Pyrite pour ses rumeurs inquiétantes.", "lac carmin, forêt dense, brume lourde", 16, false, false, true},
        {"pyrite_tiered_ruins", "Bastions ruinés de Pyrite", "Crypte du Sombre-Lien", "Anciens postes de garde incendiés reconvertis en repaires de bandits et de cultes clandestins.", "remparts calcinés, bannières déchirées", 18, false, false, true},
        {"protector_oasis_market", "Oasis des effigies du Protecteur", "Désert d'argile rouge", "Halte caravanière du Royaume Protecteur où des statuettes du Protecteur veillent sur chaque étal.", "oasis chaude, voiles ocre, effigies de sable", 11, false, false, true},
        {"umbra_noctis_ridge", "Corniche d'Umbra Noctis", "Falaises des drakes gris", "Crête sombre menant vers les montagnes du Royaume de la Nuit, jalonnée de petites statues lunaires.", "roche noire, statues de lune, vent nocturne", 14, false, false, true},
        {"syvara_ash_caldera", "Caldeira de cendres de Syvara", "Montagne froide", "Faille volcanique aux confins de la Toundra des Éléments où la roche fume au milieu de la neige.", "basalte chaud, neige grise, fumerolles", 16, false, false, true},
        {"nelya_frost_spire", "Aiguille boréale de Nelya", "Glacier des Serments froids", "Flèche de glace bleue vénérée par les voyageurs du versant glacé de la Toundra des Éléments.", "cristaux boréaux, givre pur, reflets bleus", 17, false, false, true},
        {"manaology_crystal_bridge", "Ponts translucides de Manaologie", "Confluence du Mana pur", "Passerelles de mana figé qui vibrent sous les pas et relient des terrasses saturées d'énergie.", "ponts translucides, aurores d'arcane", 20, false, false, true},
        {"knowledge_automaton_spire", "Ateliers flottants de la Connaissance", "Archipel des îles flottantes", "Îlots d'érudits et d'automates de forge reliés par des arches lumineuses au-dessus des nuages.", "tours de cuivre, engrenages, ciel ouvert", 22, false, false, true},
        {"dwarven_underway_hub", "Carrefour des galeries naines", "Mine sifflante", "Nœud souterrain monumental appartenant au réseau nain qui relie discrètement les sous-sols de plusieurs pays.", "voûtes gravées, rails nains, lanternes ambre", 9, false, false, true},
        {"palentopia_tide_gate", "Dôme des marées de Palentopia", "Canaux de brume bleue", "Écluse côtière d'où partent les récits sur Palentopia, la cité sous-marine alliée aux forges naines.", "arches marines, courants bleus, algues lumineuses", 15, false, false, true}
    };
    return places;
}

const std::vector<WorldRealmInfo>& WorldMap::getRealms()
{
    static const std::vector<WorldRealmInfo> realms = {
        {"obliv_start", "Terres de départ (région de Valebrume)", "Chapelles locales de l'Ordre et cultes récents de la Lumière", "Jeune pays d'environ un siècle : forêts, grottes, villages et routes d'aventuriers.", 1, true},
        {"pyrite_empire", "Empire de Pyrite (Avant-poste de Pyrite)", "Cultes locaux tendus entre ordre rural et traditions sombres de capitale", "Capitale colossale à plusieurs niveaux, quatre grandes villes, forêts denses, ruines et lac couleur sang.", 2, true},
        {"protector_kingdom", "Royaume Protecteur (Oasis du Protecteur)", "Culte public du Protecteur du désert", "Grand désert antique vieux de plus de quatre siècles, oasis fortifiées et cités régies par des régents.", 3, true},
        {"night_kingdom", "Royaume de la Nuit (Umbra Noctis)", "Traditions nocturnes autour de Luna et chapelles discrètes", "Montagnes d'ombre comme Umbra Noctis, petites forêts dispersées et cités prisées des lames discrètes.", 4, true},
        {"elements_tundra", "Toundra des Éléments", "Traditions élémentaires de feu et de glace selon le versant", "Terres draconiques scindées entre chaleur volcanique et glaces éternelles, trois grandes cités par versant.", 5, false},
        {"manaology", "Manaologie", "Traditions naturelles et courants de mana locaux", "Contrées saturées d'arcane où coexistent fées, kitsuné et confluences élémentaires.", 6, false},
        {"divine_knowledge_archipelago", "Pays de la Connaissance Divine (Flèche de Lymerie)", "Cultes ouverts tournés vers le savoir et les archives", "Archipel de villes flottantes habitées par des érudits, peuples anthropomorphes et automates de forge.", 8, true},
        {"dwarf_palentopia_alliance", "Alliance des Nains et de Palentopia (Karak-Sous-Pierre & Palentopia)", "Traditions naines de forge/savoir et culte côtier d'Elymarée", "Immense réseau de cités souterraines naines reliées sous les pays jusqu'à la cité sous-marine de Palentopia.", 9, true}
    };
    return realms;
}

std::vector<WorldMapPlace> WorldMap::getPlacesForBiome(const std::string& biomeName)
{
    std::vector<WorldMapPlace> result;
    for (const WorldMapPlace& place : getPlaces())
    {
        if (place.biome == biomeName)
        {
            result.push_back(place);
        }
    }
    return result;
}

std::vector<std::string> WorldMap::buildPlacePreviewLines(const std::string& biomeName, int distanceKm, bool known)
{
    std::vector<std::string> lines;
    lines.push_back("Biome : " + biomeName + " — " + fogStateText(known) + ".");
    lines.push_back("Distance depuis la ville actuelle : " + (distanceKm >= 0 ? std::to_string(distanceKm) + " km." : std::string("inconnue.")));
    lines.push_back("Trajet : départ depuis la porte des remparts vers le lieu choisi.");

    const std::vector<WorldMapPlace> places = getPlacesForBiome(biomeName);
    if (places.empty())
    {
        lines.push_back("Aucun lieu détaillé n'est encore catalogué pour ce biome.");
        return lines;
    }

    for (const WorldMapPlace& place : places)
    {
        const bool placeKnown = known && place.initiallyKnown;
        lines.push_back("- " + (placeKnown ? place.name : std::string("???")) + " [" + fogStateText(placeKnown) + "]");
        if (placeKnown)
        {
            lines.push_back("  " + place.description);
            lines.push_back("  Décor : " + place.backgroundTheme + ". Niveau conseillé : " + std::to_string(place.recommendedLevel) + ".");
        }
        else
        {
            lines.push_back("  Silhouette de lieu grisée/enfumée : le nom et le détail restent inconnus.");
        }
    }
    return lines;
}

std::vector<std::string> WorldMap::buildWorldCartographyLines()
{
    std::vector<std::string> lines;
    lines.push_back("Cartographie connue de la guilde (régions et royaumes répertoriés) :");
    for (const WorldRealmInfo& realm : getRealms())
    {
        lines.push_back(
            "- " + realm.name
            + (realm.openInCurrentBuild ? " [Région active]" : " [Récits de cartographes / palier " + std::to_string(realm.estimatedTier) + "]")
        );
        lines.push_back("  Géographie : " + realm.geographySummary);
        lines.push_back("  Cultes publics connus : " + realm.mainReligion + ".");
    }
    return lines;
}

std::string WorldMap::fogStateText(bool known)
{
    return known ? "connu" : "grisé/enfumé";
}
