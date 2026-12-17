// EN: RaceCatalog.cpp briefly defines this Dinotofu module and its responsibilities.
// FR: RaceCatalog.cpp résume brièvement ce module de Dinotofu et ses responsabilités.
// English: This file belongs to Dinotofu. Code identifiers are written in English; player-facing text can stay in French.
// Français : Ce fichier appartient à Dinotofu. Les identifiants du code sont en anglais ; les textes affichés au joueur peuvent rester en français.
// Description: Playable race catalog, racial starting bonuses and future trade modifiers.

#include "character/RaceCatalog.hpp"
#include "core/TextUtils.hpp"

#include "interface/menu/common/MessageScreen.hpp"

#include <vector>
#include <string>
#include <algorithm>

std::vector<CharacterRace> RaceCatalog::getPlayableRaces()
{
    return {
        CharacterRace::Human,
        CharacterRace::Elf,
        CharacterRace::DarkElf,
        CharacterRace::Dwarf,
        CharacterRace::Gnome,
        CharacterRace::Halfling,
        CharacterRace::Tiefling,
        CharacterRace::Aasimar,
        CharacterRace::Kitsune,
        CharacterRace::Fairy,
        CharacterRace::HalfDragon,
        CharacterRace::Orc,
        CharacterRace::Vampire,
        CharacterRace::Demon,
        CharacterRace::SemiHuman,
        CharacterRace::SemiWolf,
        CharacterRace::SemiFox,
        CharacterRace::SemiDog,
        CharacterRace::SemiCat,
        CharacterRace::SemiLizard,
        CharacterRace::SemiBird,
        CharacterRace::ForgeAutomaton,
        CharacterRace::AwakenedSlime,
        CharacterRace::CounterGoblin,
        CharacterRace::MinerKobold,
        CharacterRace::ScholarSkeleton
    };
}

// EN: getPlayableRaceCount declares or implements a focused behavior used by this module.
// FR: getPlayableRaceCount déclare ou implémente un comportement précis utilisé par ce module.
int RaceCatalog::getPlayableRaceCount()
{
    return static_cast<int>(getPlayableRaces().size());
}

// EN: getPlayableRaceByChoice declares or implements a focused behavior used by this module.
// FR: getPlayableRaceByChoice déclare ou implémente un comportement précis utilisé par ce module.
CharacterRace RaceCatalog::getPlayableRaceByChoice(int choice)
{
    std::vector<CharacterRace> races = getPlayableRaces();

    if (choice < 1 || choice > static_cast<int>(races.size()))
    {
        return CharacterRace::Human;
    }

    return races[choice - 1];
}

// EN: displayPlayableRaces declares or implements a focused behavior used by this module.
// FR: displayPlayableRaces déclare ou implémente un comportement précis utilisé par ce module.
std::vector<std::string> RaceCatalog::getPlayableRaceDisplayLines()
{
    std::vector<std::string> lines;

    auto appendGroup = [&](const std::string& title, const std::vector<CharacterRace>& races)
    {
        lines.push_back("--- " + title + " ---");
        for (CharacterRace race : races)
        {
            RaceStartingBonus bonus = getStartingBonus(race);
            std::string line = characterRaceToText(race)
                + " — " + getGameplayIdentity(race)
                + " | PV " + std::to_string(bonus.maxHpBonus)
                + " | Dégâts " + std::to_string(bonus.minDamageBonus) + "/" + std::to_string(bonus.maxDamageBonus)
                + " | Critique " + std::to_string(bonus.criticalDamageBonus);
            if (hasInnateNightVision(race))
            {
                line += " | Vision nocturne";
            }
            if (race == CharacterRace::Demon || isSemiCivilizedMonsterRace(race))
            {
                line += " | Commerce/regard tendu";
            }
            line += " | Régime : " + getDietLabel(race);
            lines.push_back(line);
        }
        lines.push_back("");
    };

    appendGroup(
        "Races classiques",
        {
            CharacterRace::Human,
            CharacterRace::Elf,
            CharacterRace::DarkElf,
            CharacterRace::Dwarf,
            CharacterRace::Gnome,
            CharacterRace::Halfling,
            CharacterRace::Orc
        }
    );

    appendGroup(
        "Races mystiques",
        {
            CharacterRace::Tiefling,
            CharacterRace::Aasimar,
            CharacterRace::Kitsune,
            CharacterRace::Fairy,
            CharacterRace::Vampire,
            CharacterRace::Demon
        }
    );

    appendGroup(
        "Semi-humains",
        {
            CharacterRace::SemiHuman,
            CharacterRace::SemiWolf,
            CharacterRace::SemiFox,
            CharacterRace::SemiDog,
            CharacterRace::SemiCat,
            CharacterRace::SemiLizard,
            CharacterRace::SemiBird
        }
    );

    appendGroup(
        "Hybrides rares",
        {
            CharacterRace::HalfDragon
        }
    );

    appendGroup(
        "Monstres semi-civilisés & atypiques",
        {
            CharacterRace::ForgeAutomaton,
            CharacterRace::AwakenedSlime,
            CharacterRace::CounterGoblin,
            CharacterRace::MinerKobold,
            CharacterRace::ScholarSkeleton
        }
    );

    lines.push_back("Note : pendant la création, les races sont sélectionnées par catégorie pour éviter les pages trop longues.");
    lines.push_back("Les descriptions longues, passifs et affinités détaillées apparaissent après la sélection ou dans les menus de détail.");

    return lines;
}


// EN: displayPlayableRaces declares or implements a focused behavior used by this module.
// FR: displayPlayableRaces déclare ou implémente un comportement précis utilisé par ce module.
void RaceCatalog::displayPlayableRaces()
{
    MessageScreen::show("RACES JOUABLES", "catalog.races.playable", getPlayableRaceDisplayLines(), false);
}

// EN: getStartingBonus declares or implements a focused behavior used by this module.
// FR: getStartingBonus déclare ou implémente un comportement précis utilisé par ce module.
RaceStartingBonus RaceCatalog::getStartingBonus(CharacterRace race)
{
    switch (race)
    {
        case CharacterRace::Human:
            return {5, 0, 0, 0};

        case CharacterRace::Elf:
            return {0, 0, 2, 1};

        case CharacterRace::DarkElf:
            return {-5, 1, 1, 3};

        case CharacterRace::Dwarf:
            return {15, 0, 0, 0};

        case CharacterRace::Gnome:
            return {-5, 0, 1, 2};

        case CharacterRace::Halfling:
            return {0, 0, 1, 2};

        case CharacterRace::Tiefling:
            return {0, 1, 2, 2};

        case CharacterRace::Aasimar:
            return {10, 0, 1, 1};

        case CharacterRace::Kitsune:
            return {-5, 0, 2, 3};

        case CharacterRace::Fairy:
            return {-10, 0, 2, 5};

        case CharacterRace::HalfDragon:
            return {10, 1, 2, 1};

        case CharacterRace::Orc:
            return {10, 3, 0, 0};

        case CharacterRace::Vampire:
            return {5, 1, 1, 2};

        case CharacterRace::Demon:
            return {5, 2, 2, 2};

        case CharacterRace::SemiHuman:
            return {5, 1, 1, 1};

        case CharacterRace::SemiWolf:
            return {8, 2, 1, 0};

        case CharacterRace::SemiFox:
            return {0, 0, 2, 3};

        case CharacterRace::SemiDog:
            return {7, 1, 1, 1};

        case CharacterRace::SemiCat:
            return {-2, 0, 2, 4};

        case CharacterRace::SemiLizard:
            return {8, 1, 1, 0};

        case CharacterRace::SemiBird:
            return {-4, 0, 3, 3};

        case CharacterRace::ForgeAutomaton:
            return {22, 1, 1, -2};

        case CharacterRace::AwakenedSlime:
            return {8, 0, 1, 1};

        case CharacterRace::CounterGoblin:
            return {-8, 1, 2, 4};

        case CharacterRace::MinerKobold:
            return {-6, 1, 2, 3};

        case CharacterRace::ScholarSkeleton:
            return {-10, 0, 2, 4};

        case CharacterRace::Other:
        default:
            return {0, 0, 0, 0};
    }
}

std::string RaceCatalog::getShortDescription(CharacterRace race)
{
    switch (race)
    {
        case CharacterRace::Human:
            return "Adaptable, stable, compatible avec presque toutes les voies.";

        case CharacterRace::Elf:
            return "Agile, précis, naturellement lié à la perception et à la magie fine.";

        case CharacterRace::DarkElf:
            return "Furtif, dangereux, excellent pour les critiques et les styles d'ombre.";

        case CharacterRace::Dwarf:
            return "Solide, endurant, difficile à faire tomber.";

        case CharacterRace::Gnome:
            return "Petit, malin, très adapté aux inventions et à la magie curieuse.";

        case CharacterRace::Halfling:
            return "Chanceux, discret, plus dangereux qu'il n'en a l'air.";

        case CharacterRace::Tiefling:
            return "Marqué par l'infernal, naturellement doué pour les pouvoirs risqués.";

        case CharacterRace::Aasimar:
            return "Touché par le céleste, affinité avec la lumière, la protection et la foi.";

        case CharacterRace::Kitsune:
            return "Mystique, rapide, très proche des illusions, du feu spirituel et des invocations.";

        case CharacterRace::Fairy:
            return "Très fragile physiquement, mais incroyablement connectée à la magie.";

        case CharacterRace::HalfDragon:
            return "Sang draconique, corps robuste et potentiel élémentaire élevé.";

        case CharacterRace::Orc:
            return "Puissant, frontal, très adapté aux armes lourdes et au combat brutal.";

        case CharacterRace::Vampire:
            return "Prédateur élégant, attiré par le sang et fragile face à la lumière.";

        case CharacterRace::Demon:
            return "Force sombre, présence inquiétante, mais relations commerciales et sociales compliquées.";

        case CharacterRace::SemiHuman:
            return "Catégorie large de peuples semi-humains : instinct animal, identité sociale et adaptation.";

        case CharacterRace::SemiWolf:
            return "Semi-humain loup, endurant, pisteur et très bon pour lire une route ou une menace.";

        case CharacterRace::SemiFox:
            return "Semi-humain renard, rusé, discret, proche des pistes nocturnes sans être un kitsune mystique.";

        case CharacterRace::SemiDog:
            return "Semi-humain chien, loyal, robuste et très fiable pour suivre une trace ou protéger un groupe.";

        case CharacterRace::SemiCat:
            return "Semi-humain chat, agile, prudent, doté d'une bonne vision nocturne et d'un instinct d'évitement.";

        case CharacterRace::SemiLizard:
            return "Semi-humain lézard, peau écailleuse, bonne tenue à la chaleur mais froid plus pénible.";

        case CharacterRace::SemiBird:
            return "Semi-humain piaf, léger, mobile et perceptif, mais ses plumes craignent fortement les flammes.";

        case CharacterRace::ForgeAutomaton:
            return "Automate né d'ateliers anciens : châssis très solide, insensible aux poisons et à la faim, mais vulnérable à la foudre et à l'usure mécanique.";

        case CharacterRace::AwakenedSlime:
            return "Slime conscient ayant appris les usages de ville : corps fluide et absorption facile, mais craint fortement le feu et le sel.";

        case CharacterRace::CounterGoblin:
            return "Gobelin débrouillard habitué aux marchés et ruelles : œil affûté pour la valeur et la fuite, fragile au choc direct et surveillé par les gardes.";

        case CharacterRace::MinerKobold:
            return "Kobold des galeries ayant choisi la vie d'aventurier : redoutable sous terre et dans le noir, mais fragile et sensible au grand froid.";

        case CharacterRace::ScholarSkeleton:
            return "Squelette conscient attaché aux livres et aux serments : aucune faim ni peur du poison, mais regard très tendu des temples et fragilité au feu/sacré.";

        case CharacterRace::Other:
        default:
            return "Race non classée. Son potentiel reste enveloppé de brouillard.";
    }
}

std::string RaceCatalog::getGameplayIdentity(CharacterRace race)
{
    switch (race)
    {
        case CharacterRace::Human:
            return "polyvalence";
        case CharacterRace::Elf:
            return "précision / esquive instinctive";
        case CharacterRace::DarkElf:
            return "critique / furtivité naturelle";
        case CharacterRace::Dwarf:
            return "résistance / endurance physique";
        case CharacterRace::Gnome:
            return "artificier / magie technique";
        case CharacterRace::Halfling:
            return "chance / discrétion";
        case CharacterRace::Tiefling:
            return "magie sombre / pactes";
        case CharacterRace::Aasimar:
            return "lumière / protection";
        case CharacterRace::Kitsune:
            return "illusion / feu spirituel / invocation";
        case CharacterRace::Fairy:
            return "magie pure / fragilité";
        case CharacterRace::HalfDragon:
            return "élémentaire / puissance hybride";
        case CharacterRace::Orc:
            return "force physique / brutalité";
        case CharacterRace::Vampire:
            return "vol de vie latent / nuit";
        case CharacterRace::Demon:
            return "puissance sombre / commerce difficile";
        case CharacterRace::SemiHuman:
            return "adaptation / identité mixte";
        case CharacterRace::SemiWolf:
            return "piste / endurance / meute";
        case CharacterRace::SemiFox:
            return "ruse / discrétion / route nocturne";
        case CharacterRace::SemiDog:
            return "loyauté / flair / protection";
        case CharacterRace::SemiCat:
            return "agilité / nuit / esquive";
        case CharacterRace::SemiLizard:
            return "écailles / chaleur / froid difficile";
        case CharacterRace::SemiBird:
            return "mobilité / perception / plumes inflammables";
        case CharacterRace::ForgeAutomaton:
            return "châssis lourd / sans faim / vulnérable au choc";
        case CharacterRace::AwakenedSlime:
            return "corps fluide / absorption / faiblesse feu et sel";
        case CharacterRace::CounterGoblin:
            return "revente habile / agilité / fragile";
        case CharacterRace::MinerKobold:
            return "galeries / vision nocturne / craint le froid";
        case CharacterRace::ScholarSkeleton:
            return "érudition / mort-vivant sans faim / méfiance sociale";
        case CharacterRace::Other:
        default:
            return "inconnue";
    }
}


bool RaceCatalog::isSemiHumanFamily(CharacterRace race)
{
    return race == CharacterRace::SemiHuman
        || race == CharacterRace::SemiWolf
        || race == CharacterRace::SemiFox
        || race == CharacterRace::SemiDog
        || race == CharacterRace::SemiCat
        || race == CharacterRace::SemiLizard
        || race == CharacterRace::SemiBird
        || race == CharacterRace::HalfDragon;
}

bool RaceCatalog::isSemiCivilizedMonsterRace(CharacterRace race)
{
    return race == CharacterRace::AwakenedSlime
        || race == CharacterRace::CounterGoblin
        || race == CharacterRace::MinerKobold
        || race == CharacterRace::ScholarSkeleton;
}

std::string RaceCatalog::getRaceFamilyLine(CharacterRace race)
{
    if (race == CharacterRace::ForgeAutomaton)
    {
        return "Famille : créature artificielle / automate (originaire des ateliers anciens et cités de la Connaissance).";
    }

    if (isSemiCivilizedMonsterRace(race))
    {
        return "Famille : monstre semi-civilisé. Autorisé en ville sous regard prudent, avec compromis sociaux et biologiques marqués.";
    }

    if (race == CharacterRace::HalfDragon)
    {
        return "Famille : hybride draconique, proche de la logique semi-humaine mais traité comme lignée spéciale.";
    }

    if (race == CharacterRace::SemiHuman)
    {
        return "Famille : semi-humain générique. Ce choix représente une identité hybride sans sous-type imposé.";
    }

    if (isSemiHumanFamily(race))
    {
        return "Famille : semi-humain / sous-type animal. Les dialogues, morphologies et équipements pourront réagir à ce sous-type.";
    }

    return "Famille : race principale.";
}

bool RaceCatalog::hasInnateNightVision(CharacterRace race)
{
    return race == CharacterRace::DarkElf
        || race == CharacterRace::Kitsune
        || race == CharacterRace::Vampire
        || race == CharacterRace::Demon
        || race == CharacterRace::SemiCat
        || race == CharacterRace::SemiFox
        || race == CharacterRace::CounterGoblin
        || race == CharacterRace::MinerKobold
        || race == CharacterRace::ScholarSkeleton;
}

int RaceCatalog::getEnvironmentalTemperatureScore(CharacterRace race, const std::string& hazard)
{
    int score = 0;

    // Kitsune et semi-dragon passent par leurs passifs explicites : adaptation de température + faible résistance feu.
    // On évite de doubler leur score ici pour qu'ils restent aidés, mais pas gratuits en zones extrêmes.

    if (race == CharacterRace::Tiefling || race == CharacterRace::Demon)
    {
        if (hazard == "chaleur" || hazard == "feu") score += 2;
    }

    if (race == CharacterRace::SemiLizard)
    {
        if (hazard == "chaleur") score += 2;
        if (hazard == "feu") score += 1;
        if (hazard == "froid") score -= 1;
    }

    if (race == CharacterRace::SemiWolf || race == CharacterRace::SemiDog)
    {
        if (hazard == "froid") score += 1;
    }

    if (race == CharacterRace::Dwarf)
    {
        if (hazard == "froid") score += 1;
    }

    if (race == CharacterRace::Vampire)
    {
        if (hazard == "froid") score += 1;
        if (hazard == "chaleur" || hazard == "feu") score -= 1;
    }

    if (race == CharacterRace::ForgeAutomaton)
    {
        if (hazard == "froid" || hazard == "chaleur") score += 2;
        if (hazard == "choc" || hazard == "foudre") score -= 2;
    }

    if (race == CharacterRace::ScholarSkeleton)
    {
        if (hazard == "froid") score += 2;
        if (hazard == "feu") score -= 1;
    }

    if (race == CharacterRace::MinerKobold)
    {
        if (hazard == "froid") score -= 1;
    }

    if (hasFireWeakness(race) && (hazard == "chaleur" || hazard == "feu"))
    {
        score -= 1;
    }

    return score;
}

bool RaceCatalog::hasFireWeakness(CharacterRace race)
{
    return race == CharacterRace::Fairy
        || race == CharacterRace::Vampire
        || race == CharacterRace::SemiBird
        || race == CharacterRace::AwakenedSlime
        || race == CharacterRace::ScholarSkeleton;
}

std::string RaceCatalog::getElementalAffinityLine(CharacterRace race)
{
    switch (race)
    {
        case CharacterRace::Kitsune:
            return "Affinités : faible résistance au feu/chaleur et aux températures tempérées difficiles ; pas assez pour un volcan extrême sans équipement.";
        case CharacterRace::HalfDragon:
            return "Affinités : sang draconique, faible résistance feu/chaleur/froid et meilleure endurance météo ; les zones extrêmes demandent quand même mieux.";
        case CharacterRace::Tiefling:
            return "Affinités : résistance infernale au feu et à la chaleur, utile aussi contre les brûlures en combat.";
        case CharacterRace::Demon:
            return "Affinités : résistance sombre au feu, à la chaleur et à plusieurs altérations, mais présence sociale difficile.";
        case CharacterRace::Dwarf:
            return "Affinités : corps dense, meilleure tenue au froid, au poison et au saignement.";
        case CharacterRace::Fairy:
            return "Affinités : magie très vive, mais faiblesse aux flammes sur les ailes/plumes fines ; les brûlures sont plus dangereuses.";
        case CharacterRace::Vampire:
            return "Affinités : très bon dans la nuit et le froid, mais vulnérable au feu et aux fortes chaleurs.";
        case CharacterRace::Aasimar:
            return "Affinités : lumière protectrice, petite résistance au poison et aux flammes légères.";
        case CharacterRace::SemiWolf:
            return "Affinités : flair de pisteur, meilleure endurance au froid léger et aux longues routes.";
        case CharacterRace::SemiFox:
            return "Affinités : flair rusé et vision nocturne légère, très utile pour les sorties prudentes.";
        case CharacterRace::SemiDog:
            return "Affinités : flair loyal, bonne endurance et meilleure tenue au froid léger.";
        case CharacterRace::SemiCat:
            return "Affinités : vision nocturne, réflexes de survie et discrétion ; peu de grosses résistances élémentaires.";
        case CharacterRace::SemiLizard:
            return "Affinités : écailles et chaleur, légère protection contre le feu faible, mais froid plus difficile.";
        case CharacterRace::SemiBird:
            return "Affinités : grande perception et mobilité, mais faiblesse au feu à cause des plumes.";
        case CharacterRace::Orc:
            return "Affinités : marche forcée et endurance physique ; peu sensible aux saignements simples.";
        case CharacterRace::ForgeAutomaton:
            return "Affinités : châssis insensible au poison, au saignement et aux écarts thermiques, mais très conducteur face à la foudre/choc.";
        case CharacterRace::AwakenedSlime:
            return "Affinités : amortit bien les coups contondants et digère presque tout, mais vulnérable au feu et aux zones salines/arides.";
        case CharacterRace::CounterGoblin:
            return "Affinités : vision nocturne et réflexes de fuite, mais constitution légère face aux gros chocs.";
        case CharacterRace::MinerKobold:
            return "Affinités : vision nocturne et sens des galeries souterraines, mais sensible au grand froid.";
        case CharacterRace::ScholarSkeleton:
            return "Affinités : insensible au poison, au saignement et au froid, mais vulnérable au feu et aux énergies sacrées.";
        default:
            return "Affinités : aucune résistance ou faiblesse élémentaire majeure.";
    }
}

std::string RaceCatalog::getInnatePassiveLine(CharacterRace race)
{
    if (race == CharacterRace::Kitsune)
    {
        return "Passif racial : Vision nocturne, adaptation légère aux températures et petite résistance au feu spirituel. Cette résistance compte aussi contre les brûlures de combat, mais reste légère.";
    }

    if (race == CharacterRace::HalfDragon)
    {
        return "Passif racial : Sang draconique d'endurance, adaptation légère aux températures et petite résistance au feu. Cette résistance aide aussi contre les attaques de feu, sans annuler les biomes extrêmes.";
    }

    if (hasInnateNightVision(race))
    {
        if (race == CharacterRace::SemiCat)
        {
            return "Passif racial : Vision nocturne féline. Les sorties de nuit restent dangereuses, mais les ombres bougent moins vite que tes yeux.";
        }
        if (race == CharacterRace::SemiFox)
        {
            return "Passif racial : Vision nocturne de renard et flair rusé. Très utile pour les pistes secondaires et les retours prudents.";
        }
        return "Passif racial : Vision nocturne de base. Les sorties de nuit restent dangereuses, mais cette race lit mieux les ombres.";
    }

    if (race == CharacterRace::SemiWolf)
    {
        return "Passif racial : Flair de meute. Les traces, odeurs et pistes de chasse sont plus faciles à lire, surtout en forêt ou sur route sauvage.";
    }

    if (race == CharacterRace::SemiDog)
    {
        return "Passif racial : Flair loyal. Les missions d'escorte, de recherche et de protection profitent d'un instinct fiable.";
    }

    if (race == CharacterRace::SemiLizard)
    {
        return "Passif racial : Écailles tempérées. La chaleur et le feu faible passent mieux, mais le froid devient plus pénible. Kanadé risque aussi de mal prendre certaines comparaisons.";
    }

    if (race == CharacterRace::SemiBird)
    {
        return "Passif racial : Vue des hauteurs. Meilleure lecture des routes et des dangers ouverts, mais les plumes craignent les flammes.";
    }

    if (race == CharacterRace::Dwarf || race == CharacterRace::Gnome)
    {
        return "Passif racial : Sens des galeries. Les mines, ruines et zones rocheuses sont plus faciles à lire en exploration.";
    }

    if (race == CharacterRace::Elf)
    {
        return "Passif racial : Perception elfique. Les traces, pistes et détails naturels ressortent mieux pendant les sorties.";
    }

    if (race == CharacterRace::Fairy || race == CharacterRace::Aasimar)
    {
        if (race == CharacterRace::Fairy)
        {
            return "Passif racial : Sens magique léger, mais ailes très vulnérables aux flammes. Les lieux chargés de mana donnent moins vite de mauvaises surprises, le feu en donne davantage.";
        }
        return "Passif racial : Sens magique léger. Les lieux chargés de mana ou de lumière donnent moins vite de mauvaises surprises.";
    }

    if (race == CharacterRace::Halfling)
    {
        return "Passif racial : Pas chanceux. Les petits accidents de route ont un peu moins de chances de tourner mal.";
    }


    if (race == CharacterRace::ForgeAutomaton)
    {
        return "Passif racial : Châssis de forge. Aucune ration organique requise et forte tenue thermique, mais les décharges électriques font plus mal.";
    }

    if (race == CharacterRace::AwakenedSlime)
    {
        return "Passif racial : Corps gélatineux. Absorption efficace sur le terrain (+autonomie), mais grande sensibilité au feu et à la sécheresse.";
    }

    if (race == CharacterRace::CounterGoblin)
    {
        return "Passif racial : Flair de comptoir & vision nocturne. Vend ses trouvailles plus cher, mais les marchands se méfient à l'achat.";
    }

    if (race == CharacterRace::MinerKobold)
    {
        return "Passif racial : Sens des galeries kobold & vision nocturne. Lit les mines et pièges facilement, mais supporte mal le froid extrême.";
    }

    if (race == CharacterRace::ScholarSkeleton)
    {
        return "Passif racial : Calme d'outre-tombe & vision nocturne. Aucune faim ni sensibilité au poison, mais vulnérable au feu et mal vu des temples.";
    }

    if (race == CharacterRace::Orc)
    {
        return "Passif racial : Marche forcée orque. Les trajets physiques restent pénibles, mais la race encaisse mieux les longues distances.";
    }

    return "Identité raciale surtout sociale et statistique, sans affinité élémentaire majeure supplémentaire.";
}

RaceDietType RaceCatalog::getDietType(CharacterRace race)
{
    switch (race)
    {
        case CharacterRace::SemiWolf:
        case CharacterRace::SemiFox:
        case CharacterRace::SemiCat:
        case CharacterRace::SemiLizard:
        case CharacterRace::Orc:
        case CharacterRace::HalfDragon:
            return RaceDietType::Carnivore;

        case CharacterRace::Elf:
        case CharacterRace::Fairy:
        case CharacterRace::Gnome:
            return RaceDietType::Vegetarian;

        case CharacterRace::Vampire:
            return RaceDietType::SanguineNocturnal;

        case CharacterRace::ForgeAutomaton:
            return RaceDietType::MechanicalMaintenance;

        case CharacterRace::AwakenedSlime:
            return RaceDietType::GelatinousAbsorption;

        case CharacterRace::ScholarSkeleton:
            return RaceDietType::UndeadNoFood;

        default:
            return RaceDietType::Omnivore;
    }
}

std::string RaceCatalog::getDietLabel(CharacterRace race)
{
    switch (getDietType(race))
    {
        case RaceDietType::Carnivore: return "Carnivore strict";
        case RaceDietType::Vegetarian: return "Végétarien strict";
        case RaceDietType::SanguineNocturnal: return "Sanguin / nocturne";
        case RaceDietType::MechanicalMaintenance: return "Entretien mécanique (sans nourriture)";
        case RaceDietType::GelatinousAbsorption: return "Absorption gélatineuse";
        case RaceDietType::UndeadNoFood: return "Aucun (mort-vivant)";
        case RaceDietType::Omnivore:
        default:
            return "Omnivore";
    }
}

std::string RaceCatalog::getDietRuleLine(CharacterRace race)
{
    switch (getDietType(race))
    {
        case RaceDietType::Carnivore:
            return "Régime carnivore strict : exige des protéines/viandes ; les rations standard mixtes tiennent un peu moins longtemps en expédition.";
        case RaceDietType::Vegetarian:
            return "Régime végétarien strict : refuse les viandes lourdes, profite mieux des plantes/tisanes et gère sobrement ses rations légères.";
        case RaceDietType::SanguineNocturnal:
            return "Régime sanguin nocturne : la nourriture ordinaire nourrit très mal ; la récupération nocturne et la chasse compensent.";
        case RaceDietType::MechanicalMaintenance:
            return "Entretien mécanique : aucune ration organique nécessaire en expédition ; l'entretien d'atelier remplace les repas.";
        case RaceDietType::GelatinousAbsorption:
            return "Absorption gélatineuse : assimile presque toute matière organique simple sur le terrain (+1 moment d'autonomie par ration).";
        case RaceDietType::UndeadNoFood:
            return "Mort-vivant sans faim : aucune ration alimentaire nécessaire en expédition, mais le feu et le sacré restent dangereux.";
        case RaceDietType::Omnivore:
        default:
            return "Régime omnivore : tolère toutes les rations de survie et repas d'auberge sans pénalité.";
    }
}

bool RaceCatalog::needsOrganicFoodRations(CharacterRace race)
{
    const RaceDietType diet = getDietType(race);
    return diet != RaceDietType::MechanicalMaintenance && diet != RaceDietType::UndeadNoFood;
}

int RaceCatalog::getRationAutonomyModifier(CharacterRace race)
{
    switch (getDietType(race))
    {
        case RaceDietType::GelatinousAbsorption: return 1;
        case RaceDietType::Carnivore: return -1;
        case RaceDietType::SanguineNocturnal: return -1;
        default: return 0;
    }
}

std::string RaceCatalog::getOriginsBonusLine(CharacterRace race)
{
    switch (race)
    {
        case CharacterRace::ForgeAutomaton: return "Bonus (Origins) : +22 PV, aucune faim, résiste au froid, à la chaleur et aux poisons.";
        case CharacterRace::AwakenedSlime: return "Bonus (Origins) : +8 PV, absorption de terrain (+autonomie), corps souple face aux chocs.";
        case CharacterRace::CounterGoblin: return "Bonus (Origins) : vision nocturne, +4 critique et meilleur prix de revente (+5%).";
        case CharacterRace::MinerKobold: return "Bonus (Origins) : vision nocturne, sens des galeries souterraines et +3 critique.";
        case CharacterRace::ScholarSkeleton: return "Bonus (Origins) : vision nocturne, aucune faim, résiste au froid/poison, +4 critique.";
        case CharacterRace::Vampire: return "Bonus (Origins) : vision nocturne, +froid, fort en combat nocturne et +2 critique.";
        case CharacterRace::Demon: return "Bonus (Origins) : +2/+2 dégâts, +2 critique, vision nocturne et forte résistance au feu.";
        case CharacterRace::Fairy: return "Bonus (Origins) : +5 critique et sens féerique du mana.";
        case CharacterRace::Orc: return "Bonus (Origins) : +10 PV, +3 dégâts min et marche forcée endurante.";
        case CharacterRace::Dwarf: return "Bonus (Origins) : +15 PV, sens des galeries et résistance au froid.";
        case CharacterRace::Elf: return "Bonus (Origins) : perception elfique, +2 dégâts max et sobriété végétarienne.";
        case CharacterRace::SemiWolf: return "Bonus (Origins) : flair de meute, +8 PV, +2 dégâts min et tenue au froid.";
        case CharacterRace::SemiBird: return "Bonus (Origins) : vue des hauteurs, +3 dégâts max et +3 critique.";
        default: return "Bonus (Origins) : " + getGameplayIdentity(race) + ".";
    }
}

std::string RaceCatalog::getOriginsMalusLine(CharacterRace race)
{
    switch (race)
    {
        case CharacterRace::ForgeAutomaton: return "Malus (Origins) : -2 critique, lourd et très vulnérable aux décharges électriques/choc.";
        case CharacterRace::AwakenedSlime: return "Malus (Origins) : faiblesse marquée au feu et aux zones arides/salines, regard méfiant en boutique (+12% achat).";
        case CharacterRace::CounterGoblin: return "Malus (Origins) : -8 PV (fragile) et méfiance des marchands/gardes à l'achat (+15%).";
        case CharacterRace::MinerKobold: return "Malus (Origins) : -6 PV, sensible au grand froid et prix d'achat un peu tendus (+12%).";
        case CharacterRace::ScholarSkeleton: return "Malus (Origins) : -10 PV, faiblesse au feu/sacré et forte méfiance sociale (+20% achat).";
        case CharacterRace::Vampire: return "Malus (Origins) : faiblesse au feu/chaleur, régime sanguin exigeant et méfiance marchande (+10%).";
        case CharacterRace::Demon: return "Malus (Origins) : forte méfiance en ville (+25% achat, -20% vente).";
        case CharacterRace::Fairy: return "Malus (Origins) : -10 PV, ailes vulnérables au feu et régime végétarien strict.";
        case CharacterRace::SemiBird: return "Malus (Origins) : -4 PV et plumes très vulnérables au feu.";
        case CharacterRace::SemiLizard: return "Malus (Origins) : supporte mal le froid et régime carnivore strict.";
        case CharacterRace::SemiWolf:
        case CharacterRace::SemiFox:
        case CharacterRace::SemiCat:
        case CharacterRace::Orc:
        case CharacterRace::HalfDragon:
            return "Malus (Origins) : régime carnivore strict (rations mixtes moins efficaces en longue sortie).";
        case CharacterRace::Elf:
        case CharacterRace::Gnome:
            return "Malus (Origins) : régime végétarien strict (refuse les plats purement carnés).";
        default:
            return "Malus (Origins) : aucun handicap biologique extrême, compromis équilibré.";
    }
}

int RaceCatalog::getMaximumAge(CharacterRace race)
{
    switch (race)
    {
        case CharacterRace::Human: return 110;
        case CharacterRace::DarkElf: return 850;
        case CharacterRace::Elf: return 900;
        case CharacterRace::Dwarf: return 420;
        case CharacterRace::Gnome: return 500;
        case CharacterRace::Halfling: return 180;
        case CharacterRace::Tiefling: return 170;
        case CharacterRace::Aasimar: return 320;
        case CharacterRace::Kitsune: return 1000;
        case CharacterRace::Fairy: return 1200;
        case CharacterRace::HalfDragon: return 600;
        case CharacterRace::Orc: return 125;
        case CharacterRace::Vampire: return 2000;
        case CharacterRace::Demon: return 3000;
        case CharacterRace::SemiHuman:
        case CharacterRace::SemiWolf:
        case CharacterRace::SemiFox:
        case CharacterRace::SemiDog:
        case CharacterRace::SemiCat:
        case CharacterRace::SemiLizard:
        case CharacterRace::SemiBird:
            return 150;
        case CharacterRace::ForgeAutomaton:
            return 500;
        case CharacterRace::AwakenedSlime:
            return 300;
        case CharacterRace::CounterGoblin:
            return 90;
        case CharacterRace::MinerKobold:
            return 110;
        case CharacterRace::ScholarSkeleton:
            return 1500;
        case CharacterRace::Other:
        default:
            return 120;
    }
}

std::string RaceCatalog::getAgeBand(CharacterRace race, int age)
{
    const int maximumAge = getMaximumAge(race);
    const int clampedAge = std::max(15, std::min(age, maximumAge));
    const int youngLimit = std::max(24, 15 + (maximumAge - 15) * 8 / 100);
    const int adultLimit = 15 + (maximumAge - 15) * 55 / 100;
    const int matureLimit = 15 + (maximumAge - 15) * 80 / 100;

    if (clampedAge <= youngLimit) return "Jeune";
    if (clampedAge <= adultLimit) return "Adulte";
    if (clampedAge <= matureLimit) return "Mature";
    return "Ancien";
}

int RaceCatalog::getMerchantPurchasePricePercentage(CharacterRace race)
{
    if (race == CharacterRace::Demon) return 125;
    if (race == CharacterRace::ScholarSkeleton) return 120;
    if (race == CharacterRace::CounterGoblin) return 115;
    if (race == CharacterRace::AwakenedSlime || race == CharacterRace::MinerKobold) return 112;
    if (race == CharacterRace::Vampire || race == CharacterRace::Tiefling) return 110;
    if (race == CharacterRace::Human || race == CharacterRace::Halfling || race == CharacterRace::SemiDog) return 95;
    return 100;
}

int RaceCatalog::getMerchantSalePricePercentage(CharacterRace race)
{
    if (race == CharacterRace::Demon) return 80;
    if (race == CharacterRace::ScholarSkeleton) return 88;
    if (race == CharacterRace::Vampire || race == CharacterRace::Tiefling) return 90;
    if (race == CharacterRace::AwakenedSlime) return 92;
    if (race == CharacterRace::MinerKobold) return 95;
    if (race == CharacterRace::Human || race == CharacterRace::Halfling || race == CharacterRace::SemiFox || race == CharacterRace::CounterGoblin) return 105;
    return 100;
}

RaceOriginsEnvironmentEffect RaceCatalog::evaluateEnvironmentalModifiers(
    CharacterRace race,
    const std::string& dayPartName,
    const std::string& locationOrBiome
)
{
    RaceOriginsEnvironmentEffect eff;
    const std::string dayLow = TextUtils::toLowerUtf8(dayPartName);
    const std::string locLow = TextUtils::toLowerUtf8(locationOrBiome);

    const bool isNight = dayLow.find("nuit") != std::string::npos;
    const bool isMiddaySun = dayLow.find("midi") != std::string::npos
        || dayLow.find("après-midi") != std::string::npos
        || dayLow.find("apres-midi") != std::string::npos;

    const bool isUnderground = TextUtils::containsAny(locLow, {"karak", "mine", "caverne", "galerie", "souterrain", "crypte", "umbra"});
    const bool isWetOrAquatic = TextUtils::containsAny(locLow, {"palentopia", "port_lanterne", "port-lanterne", "oasis", "marais", "rivière", "riviere", "canal", "lac", "côte", "cote"});
    const bool isColdOrFrost = TextUtils::containsAny(locLow, {"lys_de_givre", "givre", "neige", "glace", "montagne", "toundra"});
    const bool isForest = TextUtils::containsAny(locLow, {"fleche_lymerie", "lymerie", "forêt", "foret", "bois", "clairière", "clairiere", "verger"});
    const bool isHotOrVolcanic = TextUtils::containsAny(locLow, {"pyrite", "désert", "desert", "volcan", "forge", "cendre"});

    // 1. Vampire: solar discomfort in bright open day, strong night edge
    if (race == CharacterRace::Vampire)
    {
        if (isNight)
        {
            eff.accuracyDelta += 1;
            eff.initiativeDelta += 1;
            eff.escapeBonusPercent += 4;
            eff.activeNote = "Origins (Vampire — Nuit) : +1 précision, +1 initiative, +4 % esquive/fuite nocturne.";
        }
        else if (isMiddaySun && !isUnderground)
        {
            eff.accuracyDelta -= 1;
            eff.initiativeDelta -= 1;
            eff.activeNote = "Origins (Vampire — Soleil direct) : -1 précision et -1 initiative en plein jour à découvert.";
        }
    }
    // 2. DarkElf / Demon: nocturnal edge & underground/heat ease
    else if (race == CharacterRace::DarkElf)
    {
        if (isNight || isUnderground)
        {
            eff.accuracyDelta += 1;
            eff.escapeBonusPercent += 4;
            eff.activeNote = "Origins (Elfe noir — Pénombre) : +1 précision et +4 % esquive dans l'ombre ou sous terre.";
        }
    }
    else if (race == CharacterRace::Demon || race == CharacterRace::Tiefling || race == CharacterRace::HalfDragon)
    {
        if (isHotOrVolcanic)
        {
            eff.accuracyDelta += 1;
            eff.explorationVigilanceBonusPercent += 5;
            eff.activeNote = "Origins (Sang ardent) : +1 précision et +5 % vigilance en zone chaude ou volcanique.";
        }
    }
    // 3. SemiLizard: aquatic/canal agility, sluggish in bitter cold
    else if (race == CharacterRace::SemiLizard)
    {
        if (isWetOrAquatic)
        {
            eff.accuracyDelta += 1;
            eff.escapeBonusPercent += 6;
            eff.explorationVigilanceBonusPercent += 6;
            eff.activeNote = "Origins (Semi-lézard — Eau/Canaux) : +1 précision, +6 % fuite et +6 % vigilance en terrain humide.";
        }
        else if (isColdOrFrost)
        {
            eff.initiativeDelta -= 1;
            eff.activeNote = "Origins (Semi-lézard — Grand froid) : -1 initiative dans le givre.";
        }
    }
    // 4. Dwarf / MinerKobold / ForgeAutomaton: underground mastery
    else if (race == CharacterRace::Dwarf || race == CharacterRace::MinerKobold || race == CharacterRace::ForgeAutomaton)
    {
        if (isUnderground)
        {
            eff.accuracyDelta += 1;
            eff.explorationVigilanceBonusPercent += 8;
            eff.activeNote = "Origins (Peuple des galeries) : +1 précision et +8 % vigilance/pièges sous terre.";
        }
    }
    // 5. Elf / Fairy / Kitsune: sylvan affinity
    else if (race == CharacterRace::Elf || race == CharacterRace::Fairy || race == CharacterRace::Kitsune)
    {
        if (isForest)
        {
            eff.escapeBonusPercent += 5;
            eff.explorationVigilanceBonusPercent += 6;
            eff.activeNote = "Origins (Affinité sylvestre) : +5 % esquive/fuite et +6 % vigilance en forêt.";
        }
    }
    // 6. SemiWolf: thrives in cold & forest
    else if (race == CharacterRace::SemiWolf)
    {
        if (isColdOrFrost || isForest)
        {
            eff.initiativeDelta += 1;
            eff.explorationVigilanceBonusPercent += 5;
            eff.activeNote = "Origins (Semi-loup — Piste sauvage) : +1 initiative et +5 % vigilance en forêt ou en froid.";
        }
    }
    // 7. SemiBird: open skies / altitude edge, slightly cramped underground
    else if (race == CharacterRace::SemiBird)
    {
        if (!isUnderground)
        {
            eff.initiativeDelta += 1;
            eff.activeNote = "Origins (Semi-oiseau — Ciel ouvert) : +1 initiative en plein air.";
        }
        else
        {
            eff.escapeBonusPercent -= 3;
            eff.activeNote = "Origins (Semi-oiseau — Espace confiné) : -3 % fuite en galerie fermée.";
        }
    }
    // 8. AwakenedSlime: moist/underground adaptability, stiff in frost
    else if (race == CharacterRace::AwakenedSlime)
    {
        if (isWetOrAquatic || isUnderground)
        {
            eff.escapeBonusPercent += 5;
            eff.activeNote = "Origins (Slime éveillé — Milieu humide) : +5 % esquive/glisse en terrain humide ou souterrain.";
        }
        else if (isColdOrFrost)
        {
            eff.initiativeDelta -= 1;
            eff.activeNote = "Origins (Slime éveillé — Givre) : -1 initiative par froid intense.";
        }
    }

    return eff;
}

bool RaceCatalog::forcedVisualPresentation(
    CharacterRace race,
    std::string& outForcedLabel,
    std::string& outReason
)
{
    switch (race)
    {
        case CharacterRace::AwakenedSlime:
            outForcedLabel = "Non-binaire";
            outReason = "Un slime éveillé est un organisme gélatineux fluide sans sexe biologique : sa présentation est fixée à Non-binaire.";
            return true;
        case CharacterRace::ForgeAutomaton:
            outForcedLabel = "Non-binaire";
            outReason = "Un automate de forge est un corps mécanique assemblé sans sexe biologique : sa présentation est fixée à Non-binaire.";
            return true;
        case CharacterRace::ScholarSkeleton:
            outForcedLabel = "Non-binaire";
            outReason = "Un squelette lettré ne possède plus d'enveloppe charnelle sexuée : sa présentation est fixée à Non-binaire.";
            return true;
        default:
            outForcedLabel.clear();
            outReason.clear();
            return false;
    }
}

bool RaceCatalog::isStarterClassRestrictedForRace(
    CharacterRace race,
    const std::string& className,
    std::string& outReason
)
{
    outReason.clear();
    const std::string low = TextUtils::toLowerUtf8(className);
    auto hasAny = [&](const std::vector<std::string>& tokens) -> bool {
        for (const std::string& t : tokens)
        {
            if (low.find(t) != std::string::npos) return true;
        }
        return false;
    };

    const bool isPureSacred = hasAny({"paladin", "prêtre", "pretre", "clerc", "lumomancien", "tank sacré", "tank sacre", "aumônier", "aumonier", "moine solaire", "templier"});
    const bool isDarkOrBlood = hasAny({"nécromancien", "necromancien", "démoniste", "demoniste", "mage de sang", "fauche-âme", "fauche-ame", "occultiste"});
    const bool isBloodMagic = hasAny({"mage de sang"});
    const bool isOrganicNature = hasAny({"druide", "shaman", "chaman", "herboriste", "dompteur", "belluaire"});
    const bool isRigidHeavyPlate = hasAny({"rempart lourd", "colosse", "chevalier bouclier", "tank sacré", "tank sacre"});

    switch (race)
    {
        case CharacterRace::AwakenedSlime:
            if (isRigidHeavyPlate)
            {
                outReason = "Impossible en 1re classe pour un Slime éveillé : ton corps gélatineux ne peut pas encore ancrer une cuirasse rigide de départ.";
                return true;
            }
            if (isBloodMagic)
            {
                outReason = "Impossible en 1re classe pour un Slime éveillé : tu ne possèdes pas de sang pour canaliser cette magie.";
                return true;
            }
            return false;

        case CharacterRace::ScholarSkeleton:
            if (isPureSacred)
            {
                outReason = "Impossible en 1re classe pour un Squelette lettré : les ordres de lumière sacrée refusent les morts-vivants à l'initiation.";
                return true;
            }
            if (isBloodMagic)
            {
                outReason = "Impossible en 1re classe pour un Squelette lettré : aucun sang ne coule dans tes os.";
                return true;
            }
            return false;

        case CharacterRace::ForgeAutomaton:
            if (isOrganicNature || isBloodMagic)
            {
                outReason = "Impossible en 1re classe pour un Automate de forge : ton châssis mécanique ne canalise ni sang ni liens organiques sauvages.";
                return true;
            }
            return false;

        case CharacterRace::Vampire:
        case CharacterRace::Demon:
            if (isPureSacred)
            {
                outReason = "Impossible en 1re classe pour cette lignée : la magie sacrée de lumière brûle ou rejette ta nature au départ.";
                return true;
            }
            return false;

        case CharacterRace::Aasimar:
        case CharacterRace::Fairy:
            if (isDarkOrBlood)
            {
                outReason = "Impossible en 1re classe pour cette lignée : ta nature lumineuse/féerique rejette les pactes sombres et la magie de sang au départ.";
                return true;
            }
            return false;

        default:
            return false;
    }
}
