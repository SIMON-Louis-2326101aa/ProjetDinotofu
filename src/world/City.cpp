// English: Stable city metadata used by travel, local guilds, stocks and municipal storage.
// Français : Métadonnées stables des villes utilisées par le voyage, les guildes locales, les stocks et le coffre municipal.
#include "world/City.hpp"

#include <cmath>
#include <limits>

City::City()
    : id(""), name("Ville inconnue"), guildName("Guilde inconnue"), description(""), startingCity(false), mapX(0), mapY(0), minimumLevel(1), requiredBossId(0), accessRequirementText("")
{
}

City::City(
    const std::string& id,
    const std::string& name,
    const std::string& guildName,
    const std::string& description,
    const std::vector<std::string>& resourceSpecialties,
    const std::vector<std::string>& stockSpecialties,
    bool startingCity,
    int mapX,
    int mapY,
    int minimumLevel,
    int requiredBossId,
    const std::string& accessRequirementText,
    const std::vector<CityBiomeDistance>& biomeDistances
)
    : id(id),
      name(name),
      guildName(guildName),
      description(description),
      resourceSpecialties(resourceSpecialties),
      stockSpecialties(stockSpecialties),
      startingCity(startingCity),
      mapX(mapX),
      mapY(mapY),
      minimumLevel(minimumLevel < 1 ? 1 : minimumLevel),
      requiredBossId(requiredBossId < 0 ? 0 : requiredBossId),
      accessRequirementText(accessRequirementText),
      biomeDistances(biomeDistances)
{
}

const std::string& City::getId() const { return id; }
const std::string& City::getName() const { return name; }
const std::string& City::getGuildName() const { return guildName; }
const std::string& City::getDescription() const { return description; }
const std::vector<std::string>& City::getResourceSpecialties() const { return resourceSpecialties; }
const std::vector<std::string>& City::getStockSpecialties() const { return stockSpecialties; }
bool City::isStartingCity() const { return startingCity; }
int City::getMapX() const { return mapX; }
int City::getMapY() const { return mapY; }
int City::getMinimumLevel() const { return minimumLevel; }
int City::getRequiredBossId() const { return requiredBossId; }
const std::string& City::getAccessRequirementText() const { return accessRequirementText; }
const std::vector<CityBiomeDistance>& City::getBiomeDistances() const { return biomeDistances; }

int City::getDistanceToBiome(const std::string& biomeName) const
{
    for (const CityBiomeDistance& distance : biomeDistances)
    {
        if (distance.biomeName == biomeName)
        {
            return distance.distanceKm;
        }
    }
    return -1;
}

const std::vector<City>& City::getCatalog()
{
    static const std::vector<City> cities = {
        City(
            "valebrume",
            "Valebrume",
            "Guilde de Valebrume",
            "Ville de départ bâtie autour d'un ancien village. Elle mélange artisans, aventuriers, humains et semi-humains.",
            {"bois", "résines", "plantes de route", "matériaux de survie"},
            {"équipement de départ", "réparations", "potions simples", "renseignements locaux"},
            true,
            0,
            0,
            1,
            0,
            "Ville ouverte aux nouveaux aventuriers.",
            {
                {"Plaine sauvage", 3, "prairie ouverte / chemins de village", true},
                {"Route commerciale", 6, "route pavée, bornes et convois", true},
                {"Forêt ancienne", 12, "lisière verte et sous-bois", true},
                {"Mares gélatineuses", 15, "sol humide et flaques colorées", true},
                {"Marais trouble", 19, "roseaux noirs et eau opaque", false},
                {"Cimetière oublié", 23, "stèles effacées et brume basse", false},
                {"Verger des lucioles de fer", 25, "arbres noueux et essaims métalliques", false},
                {"Bocage aux lanternes", 28, "bosquets nocturnes et champignons-lampes", false},
                {"Désert d'argile rouge", 45, "poussière rouge et fausses oasis", false}
            }
        ),
        City(
            "rocheveille",
            "Rocheveille",
            "Guilde du Marteau Veilleur",
            "Ville minière accrochée aux parois, connue pour ses forges lourdes et ses convois protégés.",
            {"minerais", "fer froid", "cristaux", "pièces mécaniques"},
            {"armes lourdes", "armures", "outils de récolte", "réparations avancées"},
            false,
            32,
            -14,
            5,
            0,
            "Niveau 5 conseillé : les gardes refusent les aventuriers trop fragiles pour les routes de mine.",
            {
                {"Mine sifflante", 4, "galeries, rails et lampes de mine", true},
                {"Montagne froide", 8, "rochers froids et vent de pente", true},
                {"Ruines effondrées", 18, "pierres cassées et poussière arcanique", false},
                {"Jardin des statues qui pleurent", 22, "marbre humide et haies silencieuses", false},
                {"Carrière des os blancs", 25, "craie blanche, fossiles et machines de taille", false},
                {"Falaises des drakes gris", 31, "corniches et nids de drakes", false}
            }
        ),
        City(
            "port_lanterne",
            "Port-Lanterne",
            "Guilde des Routes Salées",
            "Cité marchande où se croisent caravanes, pêcheurs, contrebandiers et négociants venus de plusieurs régions.",
            {"poissons", "sels", "cordages", "marchandises importées"},
            {"stocks variables", "objets étrangers", "commandes marchandes", "transport"},
            false,
            -26,
            22,
            8,
            0,
            "Niveau 8 conseillé : la ville demande de savoir survivre à une vraie route marchande.",
            {
                {"Canaux de brume bleue", 5, "ponts bas, roseaux bleutés et barques", true},
                {"Archives noyées", 12, "bibliothèque inondée et couloirs humides", false},
                {"Marché sous les ponts", 9, "arches, étals illégaux et lanternes basses", true},
                {"Quartier abandonné", 16, "façades murées et cours envahies", false},
                {"Foire abandonnée", 22, "stands morts et fanions déchirés", false},
                {"Désert d'argile rouge", 38, "dunes rouges et caravanes", false}
            }
        ),
        City(
            "lys_de_givre",
            "Lys-de-Givre",
            "Guilde du Lys Boréal",
            "Ville froide tournée vers la magie, les soins rares et les expéditions dans les zones gelées.",
            {"herbes froides", "glace magique", "tissus isolants", "fragments lunaires"},
            {"résistances élémentaires", "objets magiques", "soins rares", "équipement d'expédition"},
            false,
            48,
            35,
            15,
            1,
            "Niveau 15 et victoire contre Fitoria demandés : le conseil veut une preuve de valeur avant d'ouvrir les portes du nord.",
            {
                {"Glacier des Serments froids", 5, "glace bleue, serments et congères", true},
                {"Montagne froide", 14, "cols gelés et vents coupants", true},
                {"Temple des cloches fendues", 26, "sanctuaire givré et cloches cassées", false},
                {"Bosquet des Fées du Mana", 33, "lumières de mana et fées joueuses", false},
                {"Sanctuaire kitsuné des Neuf Étincelles", 37, "torii givrés, lanternes et feux follets", false},
                {"Confluence du Mana pur", 42, "rivières magiques et halos instables", false},
                {"Archipel des îles flottantes", 51, "îlots suspendus et courants ascendants", false}
            }
        ),
        City(
            "karak_nain",
            "Karak-Sous-Pierre",
            "Guilde de l'Enclume Profonde",
            "Cité souterraine naine reliée par galeries sous les royaumes. Forges monumentales, tunnels gardés et ingénierie lourde.",
            {"fer froid", "minerais profonds", "cristaux souterrains", "pièces naines"},
            {"armures lourdes", "armes de forge", "entretien d'automates", "cartes de galeries"},
            false,
            95,
            -55,
            10,
            0,
            "Niveau 10 conseillé : les portes naines exigent assez d'expérience pour survivre aux galeries profondes.",
            {
                {"Mine sifflante", 7, "galeries naines, rails et lampes ambre", true},
                {"Carrière des os blancs", 16, "craie blanche, fossiles et treuils anciens", true},
                {"Montagne froide", 19, "cols rocheux et vent d'altitude", false},
                {"Ruines effondrées", 24, "voûtes brisées et poussière arcanique", false}
            }
        ),
        City(
            "oasis_protecteur",
            "Oasis du Protecteur",
            "Guilde des Sables Veilleurs",
            "Grande halte fortifiée du Royaume Protecteur. Les effigies du Protecteur y veillent sur les marchés d'épices, de sel lunaire et de reliques.",
            {"sel lunaire", "argile rouge", "verre du désert", "plantes sèches"},
            {"antidotes", "rations désertiques", "reliques antiques", "guides de caravane"},
            false,
            -96,
            -48,
            12,
            0,
            "Niveau 12 conseillé : la traversée du désert antique du Royaume Protecteur ne pardonne pas l'impréparation.",
            {
                {"Désert d'argile rouge", 4, "dunes rouges, oasis et effigies du Protecteur", true},
                {"Ruines effondrées", 18, "temples ensablés et arches anciennes", true},
                {"Carrière des os blancs", 26, "fossiles géants et craie brûlante", false},
                {"Jardin des statues qui pleurent", 34, "marbre humide au milieu des pierres sèches", false}
            }
        ),
        City(
            "bastion_pyrite",
            "Avant-poste de Pyrite",
            "Guilde Noire de Pyrite",
            "Marche frontalière de l'Empire de Pyrite : cité à étages durs où la force prime, entourée de forêts sombres et du lac couleur sang.",
            {"bois corrompu", "fer sombre", "spores noires", "trophées de bandits"},
            {"armes agressives", "marché noir", "contrats sanglants", "potions risquées"},
            false,
            -115,
            62,
            16,
            1,
            "Niveau 16 et victoire contre Fitoria requis : entrer dans l'Empire de Pyrite sans réputation martiale est suicidaire.",
            {
                {"Bois de la Corruption", 5, "sève noire, lac carmin et brume épaisse", true},
                {"Crypte du Sombre-Lien", 14, "bastions ruinés et chaînes froides", true},
                {"Cimetière oublié", 20, "stèles effacées et brume basse", false},
                {"Marais trouble", 27, "eaux noires et roseaux", false}
            }
        ),
        City(
            "umbra_noctis",
            "Umbra Noctis",
            "Guilde du Voile Lunaire",
            "Cité de montagne du Royaume de la Nuit, parsemée de statues de Luna et fréquentée par les lames discrètes, espions et chasseurs nocturnes.",
            {"herbes d'ombre", "venins rares", "pierre lunaire", "renseignements"},
            {"dagues et lames fines", "poisons", "équipement furtif", "contrats discrets"},
            false,
            124,
            -18,
            18,
            1,
            "Niveau 18 et victoire contre Fitoria requis : le Royaume de la Nuit n'accorde le passage qu'aux aventuriers aguerris.",
            {
                {"Falaises des drakes gris", 6, "crêtes noires d'Umbra Noctis et statues lunaires", true},
                {"Bocage aux lanternes", 15, "nuit bleue et spores lumineuses", true},
                {"Foire abandonnée", 21, "miroirs ternis et allées silencieuses", false},
                {"Crypte du Sombre-Lien", 25, "couloirs froids et ombres", false}
            }
        ),
        City(
            "palentopia",
            "Dôme de Palentopia",
            "Guilde des Marées d'Elymarée",
            "Cité sous-marine reliée aux galeries naines, éclairée par des algues bleues et dédiée à Elymarée, au commerce maritime et aux arcanes d'eau.",
            {"corail lumineux", "perles profondes", "sel bleu", "parchemins humides"},
            {"enchantements marins", "alchimie rare", "archives anciennes", "échanges inter-royaumes"},
            false,
            -138,
            -110,
            20,
            2,
            "Niveau 20 et 2 boss vaincus requis : l'accès au dôme sous-marin de Palentopia demande un sauf-conduit nain ou maritime.",
            {
                {"Canaux de brume bleue", 5, "dôme marin, courants bleus et écluses", true},
                {"Archives noyées", 11, "rayonnages engloutis et textes anciens", true},
                {"Marché sous les ponts", 17, "arches humides et échanges rares", false},
                {"Bosquet des Fées du Mana", 29, "clairières lumineuses", false}
            }
        ),
        City(
            "fleche_lymerie",
            "Flèche de Lymerie",
            "Guilde de la Connaissance Divine",
            "Cité flottante de l'archipel de la Connaissance Divine, habitée par des érudits, peuples anthropomorphes et automates de forge.",
            {"poussière de mana", "rouages anciens", "encre arcanique", "cristaux célestes"},
            {"grimoires rares", "enchantements majeurs", "atelier d'automates", "études de langues"},
            false,
            148,
            116,
            24,
            2,
            "Niveau 24 et 2 boss vaincus requis : atteindre les îles flottantes de la Connaissance exige une maîtrise éprouvée.",
            {
                {"Archipel des îles flottantes", 4, "tours de cuivre, ponts de mana et nuages", true},
                {"Confluence du Mana pur", 12, "rivières de mana et halos instables", true},
                {"Sanctuaire kitsuné des Neuf Étincelles", 19, "torii lumineux et feux follets", false},
                {"Temple des cloches fendues", 24, "sanctuaire d'altitude", false}
            }
        )
    };
    return cities;
}

const City* City::findById(const std::string& cityId)
{
    for (const City& city : getCatalog())
    {
        if (city.getId() == cityId)
        {
            return &city;
        }
    }
    return nullptr;
}

int City::calculateDistanceBetween(const City& from, const City& to)
{
    const int dx = from.getMapX() - to.getMapX();
    const int dy = from.getMapY() - to.getMapY();
    const double distance = std::sqrt(static_cast<double>(dx * dx + dy * dy));
    return static_cast<int>(std::round(distance));
}
