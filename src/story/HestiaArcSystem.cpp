#include "story/HestiaArcSystem.hpp"

#include "core/Random.hpp"
#include "entity/Player.hpp"
#include "item/material/MaterialCatalog.hpp"
#include "world/home/HomeLifeAndRomanceSystem.hpp"

#include <algorithm>
#include <cctype>

namespace
{
    std::string normalize(std::string value)
    {
        std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c){ return static_cast<char>(std::tolower(c)); });
        return value;
    }
}

HestiaRescueScenario HestiaArcSystem::rescueScenario(bool skeletonVariant)
{
    HestiaRescueScenario s;
    if (skeletonVariant)
    {
        s.variantId = "hestia_cellar_skeletons";
        s.defenders = "Squelettes dans le sous-sol abandonné";
        s.eliteThreat = "Squelette suicidaire explosif";
        s.warnings = {
            "Le crâne du suicidaire est piégé : le frapper directement peut déclencher l'explosion.",
            "Explosion : hallucination, poison et brûlure possibles.",
            "Une infiltration reste possible, mais les couloirs morts-vivants rendent la discrétion difficile."
        };
    }
    else
    {
        s.variantId = "hestia_cellar_goblins";
        s.defenders = "Gobelins occupant le sous-sol abandonné";
        s.eliteThreat = "Gobelin ninja expérimenté";
        s.warnings = {
            "Le ninja peut couper les routes de sortie et punir une avance trop bruyante.",
            "Une infiltration est possible, mais exige d'éviter les postes gobelins et de libérer Hestia sans alerte générale."
        };
    }
    return s;
}

bool HestiaArcSystem::completeMainStoryRescue(Player& player, const std::string& initialResidence, bool playerHasHome)
{
    PlayerHestiaStoryState& h = player.getMutableHestiaStoryState();
    if (h.rescued) return false;
    h.rescued = true;
    h.materialized = true;
    h.trust = 1;
    h.awakeningStage = 0;
    h.lastVisitDay = player.getWorldDaysElapsed();
    h.nextSmallFindDay = h.lastVisitDay + 2;
    h.sacrificeConsumed = false;

    if (!moveResidence(player, initialResidence, playerHasHome))
        h.residence = "guild_diane";

    player.recordCanonicalEvent("hestia_arc", "rescue", "Hestia sauvée du sous-sol abandonné et ajoutée aux proches du joueur", 1);
    return true;
}

bool HestiaArcSystem::moveResidence(Player& player, const std::string& residence, bool playerHasHome)
{
    PlayerHestiaStoryState& h = player.getMutableHestiaStoryState();
    if (!h.rescued || !h.materialized) return false;
    if (residence == "player_home")
    {
        if (!playerHasHome || !player.getHomeState().owned) return false;
        h.residence = residence;
        player.recordCanonicalEvent("hestia_residence", residence, "Hestia change de lieu de vie", 1);
        return true;
    }
    if (residence == "active_party" || residence == "guild_diane")
    {
        h.residence = residence;
        player.recordCanonicalEvent("hestia_residence", residence, "Hestia change de lieu de vie", 1);
        return true;
    }
    return false;
}

std::vector<std::string> HestiaArcSystem::visit(Player& player, int currentDay, Random& random)
{
    return shareActivity(player, currentDay, HestiaActivityKind::GentleChat, random);
}

std::vector<std::string> HestiaArcSystem::shareActivity(
    Player& player,
    int currentDay,
    HestiaActivityKind activity,
    Random& random
)
{
    PlayerHestiaStoryState& h = player.getMutableHestiaStoryState();
    if (!h.rescued || !h.materialized) return {"Hestia n'est pas disponible."};
    h.lastVisitDay = std::max(0, currentDay);
    h.trust = std::clamp(h.trust + random.between(3, 7), 0, 100);
    player.recordCanonicalEvent("hestia_visites", h.residence.empty() ? "unknown" : h.residence, "Moment volontaire passé avec Hestia", 1);

    std::vector<std::string> lines;
    if (h.residence == "guild_diane")
        lines.push_back("Hestia reste près de Diane à l'accueil de la guilde. Elle parle peu, mais ta visite la rassure.");
    else if (h.residence == "player_home")
        lines.push_back("Hestia semble heureuse de te voir rentrer à la maison. Elle s'y sent vraiment en sécurité.");
    else
        lines.push_back("Hestia marche près de toi. Elle essaie encore d'aider même quand elle ne sait pas vraiment comment.");

    if (activity == HestiaActivityKind::TellAdventureStory)
    {
        static const std::vector<std::string> storyScenes = {
            "Tu lui racontes ton dernier donjon. Elle écoute les yeux grands ouverts avant de demander très sérieusement : \"Et le monstre, il avait quand même un prénom ?\"",
            "À la fin de ton récit, Hestia hoche gravement la tête : \"Donc si un squelette te court après, on peut lui lancer un os pour qu'il aille chercher ?\"",
            "Tu décris un grand boss redoutable. Elle reste silencieuse une seconde puis chuchote : \"Peut-être qu'il est juste de mauvaise humeur parce qu'il dort sur de la pierre froide...\"",
            "Elle boit tes paroles en serrant ses genoux, puis te fait promettre du petit doigt : \"Tu fais quand même attention à tes PV la prochaine fois, hein ?\"",
            "Quand tu mentionnes les pièces d'or gagnées, elle demande naïvement : \"Avec tout ça, on peut acheter combien de tartes aux pommes ?\"",
            "Elle note scrupuleusement ton récit en petits bonshommes bâtons dans son carnet : \"Comme ça, si j'oublie encore des choses, je me souviendrai toujours de tes histoires.\""
        };
        lines.push_back(storyScenes[static_cast<std::size_t>(random.between(0, static_cast<int>(storyScenes.size()) - 1))]);
    }
    else if (activity == HestiaActivityKind::CookSnackTogether)
    {
        static const std::vector<std::string> cookScenes = {
            "Vous préparez un goûter simple ensemble. Hestia se retrouve avec de la farine sur le bout du nez en trois secondes chrono et jure que \"c'est la farine qui a commencé\".",
            "Hestia compte chaque carotte à voix haute avant de la mettre dans la marmite, \"pour qu'aucune ne se sente oubliée\".",
            "Elle tente de couper le pain avec le dos du couteau pendant une bonne minute avant de te regarder avec un grand sourire gêné : \"Il est particulièrement courageux, ce pain.\"",
            "Elle souffle trois fois très consciencieusement sur sa cuillère pour goûter la soupe, exactement comme elle a vu Diane le faire, puis déclare fièrement que c'est \"au moins rang S\".",
            "Elle met soigneusement deux petites parts de côté dans un linge propre : \"Une pour ton sac d'aventure, et une pour ne pas que les autres soient jaloux !\""
        };
        lines.push_back(cookScenes[static_cast<std::size_t>(random.between(0, static_cast<int>(cookScenes.size()) - 1))]);
    }
    else if (activity == HestiaActivityKind::AdmireTreasures)
    {
        static const std::vector<std::string> treasureScenes = {
            "Elle ouvre sa petite boîte en bois et aligne ses cailloux lisses : elle te confie le \"numéro 2\", parce que \"le numéro 1 est encore en formation\".",
            "Elle te montre fièrement son carnet de dessins au charbon : à chaque nouvelle page, l'épée qu'elle te dessine est un peu plus grande que la précédente.",
            "Parmi ses trésors se trouve une feuille d'automne séchée qu'elle appelle \"le mini Dinotofu\" parce que son contour ressemble vaguement à une petite créature.",
            "Elle a noué un ruban un peu froissé autour d'un bouton en laiton brillant et t'assure que \"c'est un porte-bonheur officiel de niveau 99\".",
            "Elle range minutieusement ses petites trouvailles par taille, puis te demande si tu as trouvé \"un caillou rigolo\" pendant ton dernier voyage."
        };
        lines.push_back(treasureScenes[static_cast<std::size_t>(random.between(0, static_cast<int>(treasureScenes.size()) - 1))]);
    }
    else if (activity == HestiaActivityKind::GardenAndNature)
    {
        static const std::vector<std::string> gardenScenes = {
            "Elle arrose les fleurs devant la porte en leur parlant doucement pour les encourager, puis arrose accidentellement le bout de tes bottes en s'excusant vingt fois.",
            "Elle a donné un prénom à chaque petite pousse sur le rebord de la fenêtre : \"Lui c'est Barnabé, il pousse de travers mais il a bon cœur.\"",
            "Une coccinelle se pose sur son doigt ; elle reste immobile comme une statue pendant deux minutes en chuchotant : \"Ne bouge pas, c'est peut-être la reine des insectes !\"",
            "Elle essaie de tresser une couronne de pâquerettes pour la poser sur ton casque, puis décide que ça te va \"très bien pour impressionner les gobelins\".",
            "Elle remarque une petite fourmi qui porte une miette énorme et l'applaudit très sérieusement : \"Elle a sûrement au moins 18 en Force !\""
        };
        lines.push_back(gardenScenes[static_cast<std::size_t>(random.between(0, static_cast<int>(gardenScenes.size()) - 1))]);
    }
    else if (activity == HestiaActivityKind::MapLesson)
    {
        static const std::vector<std::string> mapScenes = {
            "Tu déplies la carte du continent sur la table. Elle pointe les montagnes de Karak-Sous-Pierre et demande : \"On dirait des gâteaux pointus, c'est vraiment en pierre ?\"",
            "Elle trace un itinéraire tout tordu entre deux villes au doigt en expliquant : \"Là on fait un détour parce que je suis sûre qu'il y a une bonne boulangerie.\"",
            "Elle regarde la mer près de Port-Lanterne et te demande très sérieusement si l'océan est salé \"parce que quelqu'un a renversé une très grosse salière\".",
            "Elle essaie de placer les dix bannières sur la carte, réussit sept noms, puis pose un caillou au milieu en disant : \"Ici c'est chez nous, c'est le plus important.\"",
            "Elle observe la rose des vents et déclare fièrement que le Nord, \"c'est toujours tout droit quand on ne tourne pas\"."
        };
        lines.push_back(mapScenes[static_cast<std::size_t>(random.between(0, static_cast<int>(mapScenes.size()) - 1))]);
    }
    else
    {
        static const std::vector<std::string> innocentMoments = {
            "Elle te demande très sérieusement si les slimes sont vraiment méchants ou s'ils veulent juste un câlin un peu trop collant.",
            "Tu la surprends en train de trier des fioles par couleur : \"Les rouges ont l'air goût fraise, non ?\" (Diane la surveille du coin de l'œil en souriant).",
            "Elle te montre fièrement un dessin tracé au charbon : un grand aventurier avec une épée immense, un petit Dinotofu, et elle qui brandit un caillou lisse.",
            "Elle se penche vers toi et chuchote : \"Pourquoi les marchands crient aussi fort sur la place alors que les clients sont juste devant eux ?\"",
            "Elle tente d'imiter ta posture de garde avec un balai en bois, perd l'équilibre et éclate de rire en affirmant que \"c'était une esquive avancée\".",
            "Elle sort un mouchoir propre contenant une part de tarte un peu écrasée : \"Je te l'ai gardée au cas où tu rentrais fatigué d'un donjon.\"",
            "Elle a posé une petite couverture pliée sur ton équipement \"pour ne pas que ton armure attrape froid pendant la nuit\".",
            "Elle essaie de compter les nuages par la fenêtre, s'embrouille à sept et décide que \"le huitième avait de toute façon triché en bougeant\".",
            "Elle regarde un chat errant passer devant la porte et lui fait un signe de la main très solennel : \"Bonjour Monsieur le Chevalier Moustache.\"",
            "Elle te tend une gourde d'eau fraîche en répétant d'un air très appliqué : \"Diane a dit que les grands aventuriers oublient toujours de boire de l'eau.\"",
            "Elle essaie de plier ta cape proprement, obtient une boule froissée absolument parfaite et la tapote fièrement : \"Voilà, prête pour l'expédition !\"",
            "Elle te demande doucement si les étoiles au-dessus des autres villes sont les mêmes qu'ici, ou si chaque royaume a les siennes.",
            "Tu la vois concentrée à réciter les noms des 10 villes sur ses doigts ; elle invente la dixième en l'appelant \"Tarte-sur-Nuage\" avant de rigoler toute seule.",
            "Elle s'assied à côté de toi sans rien demander pendant un long moment calme, visiblement contente simplement de savoir que tu es rentré entier."
        };
        const int sceneIndex = random.between(0, static_cast<int>(innocentMoments.size()) - 1);
        lines.push_back(innocentMoments[static_cast<std::size_t>(sceneIndex)]);
    }

    if (h.residence == "player_home")
    {
        const std::string spouse = player.getHomeState().npcSpouseName;
        const std::string ally = HomeLifeAndRomanceSystem::closestAllyResident(player);
        if (!spouse.empty() && random.between(1, 100) <= 55)
        {
            lines.push_back("Petit mot du foyer : elle raconte avec fierté que " + spouse + " l'a laissée goûter le plat du soir avant tout le monde.");
        }
        else if (!ally.empty() && random.between(1, 100) <= 55)
        {
            lines.push_back("Petit mot du foyer : elle chuchote en riant que " + ally + " ronfle \"comme un petit ours tranquille, mais ça rassure la maison\".");
        }
    }

    if (h.trust >= 80)
    {
        player.grantTitle("Toujours un œil sur la protégée");
    }

    lines.push_back("Confiance d'Hestia : " + std::to_string(h.trust) + "/100.");
    return lines;
}

HestiaSmallFind HestiaArcSystem::maybeBringSmallFind(Player& player, int currentDay, Random& random)
{
    HestiaSmallFind out;
    PlayerHestiaStoryState& h = player.getMutableHestiaStoryState();
    if (!h.rescued || !h.materialized || h.residence != "player_home") return out;
    if (h.nextSmallFindDay >= 0 && currentDay < h.nextSmallFindDay) return out;
    if (random.between(1, 100) > 42)
    {
        h.nextSmallFindDay = currentDay + 2;
        return out;
    }

    out.occurred = true;
    const int roll = random.between(1, 12);
    if (roll == 1) { out.copper = random.between(1, 8); out.label = "quelques petites pièces trouvées sans importance"; player.getInventory().earnCopper(out.copper); }
    else if (roll == 2) { out.materialId = "bitter_healing_leaf"; out.materialQuantity = 1; out.label = "une feuille amère de soin"; player.getInventory().addMaterial(MaterialCatalog::createById(out.materialId, 1)); }
    else if (roll == 3) { out.materialId = "rusted_metal_fragment"; out.materialQuantity = 1; out.label = "un fragment de métal rouillé"; player.getInventory().addMaterial(MaterialCatalog::createById(out.materialId, 1)); }
    else if (roll == 4) { out.materialId = "slime_residue"; out.materialQuantity = 1; out.label = "un résidu de slime qu'elle trouvait joli"; player.getInventory().addMaterial(MaterialCatalog::createById(out.materialId, 1)); }
    else if (roll == 5) { out.label = "un ruban un peu froissé qu'elle déclare officiellement porte-bonheur"; }
    else if (roll == 6) { out.label = "un croquis tout simple de ton groupe tracé au charbon"; }
    else if (roll == 7) { out.label = "une pomme de pin qui, selon elle, \"ressemble beaucoup à un hérisson poli\""; }
    else if (roll == 8) { out.label = "un bouton en laiton brillant qu'elle a astiqué pendant dix minutes"; }
    else if (roll == 9) { out.label = "un trèfle à trois feuilles (\"presque quatre, il fait de son mieux\")"; }
    else if (roll == 10) { out.label = "un dessin de Diane avec des lunettes géantes qui la fait beaucoup rire"; }
    else if (roll == 11) { out.label = "une fleur séchée glissée dans une vieille page pour te porter chance"; }
    else { out.label = "un caillou étrangement lisse"; }

    h.nextSmallFindDay = currentDay + random.between(2, 4);
    out.lines.push_back("Hestia t'attend avec " + out.label + ". Elle a l'air beaucoup trop fière de sa trouvaille.");
    player.recordCanonicalEvent("hestia_trouvailles", out.materialId.empty() ? "petit_objet" : out.materialId, out.label, 1);
    return out;
}

std::string HestiaArcSystem::wellbeingLabel(const Player& player, int currentDay)
{
    (void)currentDay;
    const PlayerHestiaStoryState& h = player.getHestiaStoryState();
    if (!h.rescued) return "inconnue";
    if (!h.materialized) return "non matérialisée";
    if (h.residence == "guild_diane") return "en sécurité auprès de Diane";
    if (h.residence == "player_home") return "installée tranquillement à la maison";
    if (h.residence == "active_party") return "présente avec toi";
    return "en sécurité";
}

bool HestiaArcSystem::setAwakeningStage(Player& player, int stage)
{
    PlayerHestiaStoryState& h = player.getMutableHestiaStoryState();
    if (!h.rescued || !h.materialized) return false;
    const int normalized = std::clamp(stage, 0, 3);
    if (normalized <= h.awakeningStage) return false;
    h.awakeningStage = normalized;
    player.recordCanonicalEvent("hestia_eveils_lumiere", std::to_string(normalized), "Grande magie divine/lumineuse d'Hestia", 1);
    if (normalized >= 3)
    {
        h.materialized = false;
        h.residence = "returned_to_heavens";
    }
    return true;
}

int HestiaArcSystem::combatAptitudeScore(const Player& player, const std::string& discipline)
{
    const PlayerHestiaStoryState& h = player.getHestiaStoryState();
    if (!h.rescued) return -100;
    const std::string d = normalize(discipline);
    if (d.find("divin") != std::string::npos || d.find("lumi") != std::string::npos)
        return -4 + 16 * h.awakeningStage; // starts bad during readaptation, then becomes absurdly gifted.
    if (d.find("mag") != std::string::npos)
        return -4 + 7 * h.awakeningStage;
    return -4;
}

bool HestiaArcSystem::canSacrificeForPlayer(const Player& player, bool hestiaActiveInParty)
{
    const PlayerHestiaStoryState& h = player.getHestiaStoryState();
    return h.rescued && h.materialized && h.awakeningStage >= 1 && !h.sacrificeConsumed
        && hestiaActiveInParty && h.residence == "active_party";
}

bool HestiaArcSystem::consumeSacrificeForPlayer(Player& player, bool hestiaActiveInParty)
{
    if (!canSacrificeForPlayer(player, hestiaActiveInParty)) return false;
    PlayerHestiaStoryState& h = player.getMutableHestiaStoryState();
    h.sacrificeConsumed = true;
    h.materialized = false;
    h.residence = "sacrificed_for_player";
    player.recordCanonicalEvent("hestia_arc", "sacrifice", "Hestia a téléporté le joueur en sécurité au prix de sa matérialisation", 1);
    return true;
}
