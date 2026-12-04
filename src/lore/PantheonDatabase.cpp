// EN: PantheonDatabase.cpp stores the spoiler-free public pantheon and mythic spirits known to mortals in Dinotofu.
// FR: PantheonDatabase.cpp stocke le panthéon public et les esprits mythiques connus des mortels dans Dinotofu (sans spoilers).

#include "lore/PantheonDatabase.hpp"

const std::vector<PantheonDeityEntry>& PantheonDatabase::getPublicDeities()
{
    static const std::vector<PantheonDeityEntry> deities = {
        {"orimaru", "Orimaru", "Ordre", "Dieu primordial", "Culte répandu", "Terres de départ, villages de Pyrite, temples discrets du Royaume de la Nuit", "Divinité de l'ordre et des lois ; la plupart des villages possèdent une petite chapelle dédiée."},
        {"nyssara", "Nyssara", "Chaos", "Déesse primordiale", "Rumeurs prudentes", "Zones instables et frontières troublées", "Rivale de l'Ordre, rarement priée en public mais souvent évoquée dans les récits d'anomalies."},
        {"ariel_numaios", "Ariel & Numaios", "Lumière", "Dieux primordiaux", "Culte connu", "Chapelle principale de la capitale de départ, terres naines", "Couple divin de la lumière, invoqué pour protéger les routes, les soins et les serments."},
        {"xermeros", "Xermeros", "Ténèbres", "Dieu primordial", "Nom redouté", "Capitale de l'Empire de Pyrite", "Divinité des ténèbres opposée à la lumière, surtout crainte hors des frontières impériales."},
        {"thanasia", "Thanasia", "Mort", "Déesse primordiale", "Culte discret", "Cimetières anciens, sanctuaires du Royaume de la Nuit", "Sœur du dieu de la vie, respectée lors des rites funéraires et par les gardiens de sépultures."},
        {"valerios", "Valerios", "Vie", "Dieu primordial", "Culte connu", "Temples de soins, sanctuaires ruraux", "Frère de la déesse de la mort, prié par les guérisseurs et les voyageurs blessés."},
        {"lymerie", "Lymerie", "Connaissance", "Déesse", "Culte lettré", "Archives, bibliothèques, Pays de la Connaissance Divine, cités naines", "Déesse du savoir et des registres, vénérée par les archivistes, artisans et érudits."},
        {"lamilis", "Lamilis", "Nature", "Déesse", "Légende vivante", "Forêts anciennes, Manaologie, bosquets féeriques", "Fille de la vie et de la mort, très vénérée chez les fées et respectée dans les bois anciens."},
        {"boros", "Boros", "Guerre", "Dieu", "Légende connue", "Arènes, garnisons, camps orques", "Dieu de la guerre né des conflits eux-mêmes, invoqué avant les grands duels."},
        {"anastasia", "Anastasia", "Amour", "Déesse", "Légende connue", "Villes marchandes, fêtes populaires", "Déesse des liens entre les êtres, opposée au dieu de la guerre."},
        {"luna", "Luna", "Lune", "Demi-déesse", "Culte nocturne", "Royaume de la Nuit, routes maritimes", "Figure protectrice des nuits ; ses statues ornent les maisons et places du Royaume de la Nuit."},
        {"ignis", "Ignis", "Soleil", "Demi-dieu", "Culte solaire", "Routes ouvertes, terres agricoles", "Époux de la Lune dans les chants populaires, symbole de chaleur et de récolte."},
        {"protector_desert", "Le Protecteur", "Désert antique", "Entité vénérée", "Culte majeur local", "Royaume Protecteur", "Figure colossale vénérée publiquement dans tout le désert, dont les effigies gardent les marchés."},
        {"syvara", "Syvara", "Feu", "Esprit mythique", "Légende élémentaire", "Versant volcanique de la Toundra des Éléments", "Esprit majeur du feu prié sur les terres volcaniques draconiques."},
        {"varanel", "Varanel", "Terre", "Esprit mythique", "Légende élémentaire", "Montagnes et carrières anciennes", "Esprit majeur de la terre évoqué par les mineurs et bâtisseurs."},
        {"nelya", "Nelya", "Eau & Glace", "Esprit mythique", "Légende élémentaire", "Versant glacé de la Toundra des Éléments", "Esprit majeur des eaux et des glaces vénéré dans les régions boréales."},
        {"yalis", "Yalis", "Vent", "Esprit mythique", "Légende élémentaire", "Falaises et archipels venteux", "Esprit majeur des courants aériens cité par les éclaireurs et navigateurs."},
        {"mojo", "Mojo", "Forêt", "Esprit mythique", "Récit forestier", "Grandes forêts anciennes", "Esprit sylvestre lié à la déesse de la nature, rarement aperçu par les mortels."},
        {"elymaree", "Elymarée", "Océan", "Esprit mythique", "Culte côtier", "Palentopia et routes maritimes", "Esprit océanique vénéré dans la cité sous-marine de Palentopia."}
    };
    return deities;
}

const PantheonDeityEntry* PantheonDatabase::findById(const std::string& deityId)
{
    for (const PantheonDeityEntry& entry : getPublicDeities())
    {
        if (entry.id == deityId)
        {
            return &entry;
        }
    }
    return nullptr;
}

std::vector<std::string> PantheonDatabase::buildPublicPantheonLines()
{
    std::vector<std::string> lines;
    lines.push_back("Panthéon public connu des peuples (sans les mythes interdits) :");
    for (const PantheonDeityEntry& entry : getPublicDeities())
    {
        lines.push_back(
            "- " + entry.name + " (" + entry.domain + " — " + entry.rankLabel + ") [" + entry.publicAwareness + "]"
        );
        lines.push_back("  Présence : " + entry.regionalPresence + ".");
        lines.push_back("  " + entry.publicSummary);
    }
    return lines;
}
