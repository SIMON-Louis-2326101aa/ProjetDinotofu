// EN: ClassCatalog.cpp briefly defines this Dinotofu module and its responsibilities.
// FR: ClassCatalog.cpp résume brièvement ce module de Dinotofu et ses responsabilités.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.
// Description: Central catalog for playable classes. It keeps the old direct index access, while adding category menus.
// Description : Catalogue central des classes jouables. Il conserve l'ancien accès par index direct tout en ajoutant les menus par catégories.

#include "class_system/ClassCatalog.hpp"
#include "class_system/ClassPowerPackSystem.hpp"

#include <algorithm>
#include <cctype>
#include "interface/menu/common/MessageScreen.hpp"

#include <vector>

namespace
{
    struct ClassTemplate
    {
        const char* name;
        int maxHp;
        int minDamage;
        int maxDamage;
        int criticalDamage;
        int healingPotionCount;
        int damagePotionCount;
        const char* role;
        ClassCategory category;
    };

    // EN: getClassTemplates declares or implements a focused behavior used by this module.
    // FR: getClassTemplates déclare ou implémente un comportement précis utilisé par ce module.
    const std::vector<ClassTemplate>& getClassTemplates()
    {
        static const std::vector<ClassTemplate> classes = {
            {"Chevalier", 210, 7, 22, 34, 4, 3, "équilibré, simple et fiable", ClassCategory::Melee},
            {"Assassin", 145, 12, 31, 52, 6, 3, "rapide, fragile, critique vraiment dangereux", ClassCategory::Melee},
            {"Rempart lourd", 290, 6, 16, 28, 3, 1, "tank lourd équilibré, ancrage et défense (évolue en Colosse)", ClassCategory::Melee},
            {"Barbare", 260, 12, 28, 38, 3, 3, "brutal, violent, peu subtil", ClassCategory::Melee},
            {"Guerrier", 230, 9, 24, 34, 4, 3, "maîtrise des armes", ClassCategory::Melee},
            {"Moine", 175, 9, 25, 36, 5, 2, "esquive, discipline et poings", ClassCategory::Melee},
            {"Duelliste", 170, 12, 27, 43, 4, 2, "1v1, style et précision", ClassCategory::Melee},
            {"Berserker", 240, 14, 34, 46, 2, 4, "énormes dégâts, défense discutable", ClassCategory::Melee},
            {"Lancier", 210, 10, 27, 39, 4, 3, "portée, contrôle et contre-attaque", ClassCategory::Melee},
            {"Briseur lourd", 295, 14, 35, 54, 2, 2, "précision instable, dégâts énormes", ClassCategory::Melee},
            {"Gladiateur", 220, 13, 30, 44, 3, 3, "arène, riposte et pression constante", ClassCategory::Melee},
            {"Ravageur", 250, 15, 34, 50, 2, 4, "attaque frontale, casse-garde et risque", ClassCategory::Melee},
            {"Maître d'armes", 235, 11, 29, 42, 4, 3, "polyvalence martiale et lecture d'équipement", ClassCategory::Melee},
            {"Pugiliste", 185, 10, 27, 42, 5, 2, "poings, garde courte et enchaînements rapides", ClassCategory::Melee},
            {"Faucheur", 205, 13, 32, 49, 3, 4, "grande lame, pression et finition risquée", ClassCategory::Melee},
            {"Sabreur rapide", 175, 13, 29, 47, 4, 2, "lame légère, initiative et critiques propres", ClassCategory::Melee},
            {"Chevalier bouclier", 285, 7, 20, 31, 5, 2, "protection frontale, contre et stabilité", ClassCategory::Melee},
            {"Hallebardier", 225, 11, 31, 45, 4, 3, "allonge, balayage et garde d'entrée", ClassCategory::Melee},
            {"Épéiste errant", 195, 12, 28, 44, 4, 3, "duel mobile, lecture et survie de voyage", ClassCategory::Melee},
            {"Cogneur de taverne", 210, 13, 30, 41, 4, 2, "bagarre sale, pression courte et résistance bancale", ClassCategory::Melee},
            {"Gardien de porte", 275, 8, 23, 35, 5, 2, "tenir un passage, empêcher le contournement", ClassCategory::Melee},
            {"Lame brisée", 180, 14, 32, 50, 3, 4, "risque, revanche et coups décisifs", ClassCategory::Melee},
            {"Martelier", 250, 14, 33, 50, 2, 3, "marteau, armure et brise-construction", ClassCategory::Melee},
            {"Voleur", 155, 11, 27, 46, 5, 3, "discret, agile, dissimulation dès le niveau 1 et lecture d'ouvertures", ClassCategory::Melee},

            {"Archer", 158, 10, 30, 46, 4, 3, "distance pure, précision et mobilité", ClassCategory::Distance},
            {"Rôdeur", 185, 9, 27, 40, 5, 3, "distance polyvalente, pistage et survie", ClassCategory::Distance},
            {"Arbalétrier", 178, 13, 33, 47, 3, 3, "tir lourd, plancher élevé mais moins mobile", ClassCategory::Distance},
            {"Chasseur", 200, 10, 26, 41, 4, 3, "traque robuste, pièges et endurance", ClassCategory::Distance},
            {"Lanceur de dagues", 148, 12, 28, 52, 5, 3, "distance courte, multi-projectiles et critiques nets", ClassCategory::Distance},
            {"Tireur", 162, 11, 32, 48, 3, 3, "visée froide, armes de trait et gros critiques", ClassCategory::Distance},
            {"Pisteur", 190, 9, 25, 39, 6, 2, "lecture de traces, endurance et économie de soins", ClassCategory::Distance},
            {"Frondeur tactique", 155, 9, 25, 39, 5, 2, "harcèlement, contrôle léger et économie de munitions", ClassCategory::Distance},
            {"Éclaireur d'élite", 170, 12, 30, 47, 4, 3, "initiative, vision et retrait propre", ClassCategory::Distance},
            {"Javelinier", 190, 11, 29, 43, 4, 3, "projectiles lourds, allonge et repli court", ClassCategory::Distance},
            {"Trappeur", 180, 8, 24, 38, 5, 3, "pièges, patience et contrôle de terrain", ClassCategory::Distance},
            {"Guetteur", 165, 9, 26, 41, 5, 2, "surveillance, alerte et tir opportuniste", ClassCategory::Distance},
            {"Messager armé", 170, 8, 25, 39, 6, 2, "mobilité, fuite propre et petites lames", ClassCategory::Distance},
            {"Arquebusier expérimental", 145, 13, 34, 52, 2, 4, "tir très lourd, préparation et raté coûteux", ClassCategory::Distance},
            {"Fauconnier", 165, 9, 25, 39, 5, 3, "vision aérienne, harcèlement et repérage", ClassCategory::Distance},
            {"Sentinelle de rempart", 185, 10, 28, 42, 4, 3, "tir défensif, garde de mur et patience", ClassCategory::Distance},
            {"Chasseur de reliques", 170, 11, 30, 46, 4, 3, "pièges propres, fouille et tir opportuniste", ClassCategory::Distance},
            {"Tireur nomade", 160, 12, 31, 48, 5, 3, "mobilité, précision et économie de ressources", ClassCategory::Distance},

            {"Mage", 140, 6, 29, 46, 4, 5, "magie classique, fragile mais dangereux", ClassCategory::Magic},
            {"Ensorceleur", 145, 8, 27, 42, 4, 4, "magie instinctive et explosive", ClassCategory::Magic},
            {"Sorcier", 160, 7, 25, 40, 4, 4, "pactes, malédictions et risques", ClassCategory::Magic},
            {"Magicien", 135, 6, 30, 48, 4, 5, "gros potentiel magique, fragile", ClassCategory::Magic},
            {"Pyromancien", 138, 7, 35, 55, 3, 5, "feu explosif, très haut plafond mais fragile", ClassCategory::Magic},
            {"Cryomancien", 175, 7, 24, 37, 5, 4, "contrôle, ralentissement et meilleure tenue", ClassCategory::Magic},
            {"Arcaniste", 148, 7, 31, 50, 4, 5, "magie pure, polyvalente et instable", ClassCategory::Magic},
            {"Occultiste", 160, 10, 29, 44, 3, 5, "ombres, malédictions durables et pactes", ClassCategory::Magic},
            {"Mage fou", 140, 1, 38, 58, 3, 6, "variance extrême : résultats absurdes ou brillants", ClassCategory::Magic},
            {"Mage flame", 156, 11, 30, 46, 4, 5, "flammes rapides, dégâts réguliers et cadence soutenue", ClassCategory::Magic},
            {"Mage zodiacal", 155, 7, 33, 52, 4, 5, "sorts imprévisibles liés aux signes", ClassCategory::Magic},
            {"Électromancien", 142, 6, 33, 56, 3, 5, "choc, critiques nerveux et anti-armure métallique", ClassCategory::Magic},
            {"Gravemage", 155, 7, 28, 44, 4, 5, "runes lentes, défense magique et préparation", ClassCategory::Magic},
            {"Miragien", 140, 6, 26, 46, 4, 5, "illusions, erreurs de cible et duel mental", ClassCategory::Magic},
            {"Hydromancien", 155, 6, 25, 39, 5, 4, "eau, amortissement et soins mineurs", ClassCategory::Magic},
            {"Géomancien", 175, 6, 24, 37, 5, 4, "terre, résistance et terrain difficile", ClassCategory::Magic},
            {"Chronomancien", 135, 5, 28, 52, 4, 5, "manipulation du temps, retard et fort risque d'instabilité", ClassCategory::Magic},
            {"Démoniste", 150, 9, 30, 48, 3, 5, "malédictions, pactes et dégâts sombres", ClassCategory::Magic},
            {"Aéromancien", 145, 7, 27, 44, 4, 5, "vent, esquive et déplacement", ClassCategory::Magic},
            {"Lumomancien", 150, 6, 24, 38, 6, 4, "lumière, soin mineur et anti-morts", ClassCategory::Magic},
            {"Umbromancien", 145, 8, 30, 48, 3, 5, "ombre, affaiblissement et duel mental", ClassCategory::Magic},
            {"Cristallomancien", 160, 7, 26, 41, 5, 4, "barrières, éclats et terrain tranchant", ClassCategory::Magic},
            {"Sonomancien", 140, 6, 25, 45, 4, 5, "ondes, interruption et confusion légère", ClassCategory::Magic},
            {"Mage de sang", 155, 10, 31, 50, 3, 5, "sacrifice, drain d'énergie et danger personnel", ClassCategory::Magic},
            {"Bibliomancien", 135, 5, 27, 47, 5, 5, "grimoires, préparation et savoir dangereux", ClassCategory::Magic},

            {"Invocateur", 160, 6, 22, 34, 5, 4, "alliés invoqués et stratégie", ClassCategory::Invocation},
            {"Nécromancien", 150, 7, 26, 42, 4, 5, "morts-vivants, sacrifices et contrôle", ClassCategory::Invocation},
            {"Dompteur", 185, 8, 23, 35, 5, 3, "compagnons, bêtes et adaptation", ClassCategory::Invocation},
            {"Pactisant", 175, 9, 28, 43, 4, 4, "contrats dangereux et pouvoirs empruntés", ClassCategory::Invocation},
            {"Marionnettiste", 155, 7, 24, 39, 4, 4, "contrôle d'alliés fragiles et fils dangereux", ClassCategory::Invocation},
            {"Totémiste", 190, 6, 21, 32, 5, 3, "totems, protection de zone et patience", ClassCategory::Invocation},
            {"Corbeaumancien", 150, 8, 27, 42, 4, 4, "familier, vision et petites malédictions", ClassCategory::Invocation},
            {"Dresseur spectral", 160, 7, 25, 41, 4, 4, "compagnons d'âme, peur et protection fragile", ClassCategory::Invocation},
            {"Gardien de familiers", 195, 7, 22, 34, 6, 3, "protège ses créatures et encaisse à leur place", ClassCategory::Invocation},
            {"Conjurateur de ruche", 150, 6, 24, 39, 4, 4, "petites invocations nombreuses et pression constante", ClassCategory::Invocation},
            {"Belluaire", 185, 8, 24, 36, 5, 3, "bêtes dressées, morsures et protection fragile", ClassCategory::Invocation},
            {"Porte-essaim", 150, 7, 25, 40, 4, 4, "nuées temporaires, gêne et pression d'usure", ClassCategory::Invocation},
            {"Reliquaire vivant", 170, 6, 23, 37, 5, 4, "artefacts invoqués, charges et danger latent", ClassCategory::Invocation},
            {"Gardien de totems", 205, 5, 20, 32, 6, 3, "totems résistants, zone lente et défense", ClassCategory::Invocation},
            {"Appelant draconique", 165, 8, 27, 43, 4, 5, "souffles mineurs, pacte d'écailles et risque", ClassCategory::Invocation},

            {"Barde", 170, 6, 18, 28, 5, 3, "support, charme et chaos social", ClassCategory::Support},
            {"Clerc", 220, 6, 17, 26, 6, 2, "soin, foi et protection", ClassCategory::Support},
            {"Prêtre", 205, 5, 18, 28, 7, 2, "soin, lumière et soutien", ClassCategory::Support},
            {"Paladin", 280, 8, 22, 34, 5, 3, "tank sacré, protection et lumière", ClassCategory::Support},
            {"Gardien", 320, 5, 16, 25, 4, 1, "protection pure, très défensif", ClassCategory::Support},
            {"Templier", 260, 7, 22, 33, 5, 3, "foi martiale et anti-magie", ClassCategory::Support},
            {"Tank sacré", 340, 5, 16, 26, 4, 1, "mur vivant, entrave et lumière", ClassCategory::Support},
            {"Oracle", 180, 5, 20, 33, 6, 3, "lecture du danger et soutien fragile", ClassCategory::Support},
            {"Protecteur", 300, 5, 17, 27, 5, 1, "garde d'allié, interception et stabilité", ClassCategory::Support},
            {"Médecin de terrain", 185, 5, 16, 25, 7, 2, "soins pratiques, pansements et survie", ClassCategory::Support},
            {"Infirmier de guilde", 175, 4, 15, 24, 8, 1, "soins sûrs, peu offensif, très stable", ClassCategory::Support},
            {"Porte-bannière", 210, 6, 19, 31, 6, 2, "moral, défense de groupe et présence", ClassCategory::Support},
            {"Juge novice", 190, 7, 21, 35, 5, 3, "sanction légère, protection et lecture des fautes", ClassCategory::Support},
            {"Chantre de bataille", 185, 6, 20, 32, 6, 3, "chants courts, moral et protection légère", ClassCategory::Support},
            {"Archiviste de terrain", 165, 5, 18, 29, 7, 3, "notes, identification et soutien prudent", ClassCategory::Support},
            {"Aumônier itinérant", 205, 5, 17, 27, 8, 2, "foi douce, soin et résistance mentale", ClassCategory::Support},
            {"Porte-lanterne", 180, 6, 19, 31, 6, 3, "lumière, anti-ombre et escorte", ClassCategory::Support},
            {"Sénéchal de guilde", 220, 5, 18, 30, 7, 2, "ordre, gestion de groupe et défense calme", ClassCategory::Support},

            {"Druide", 195, 8, 23, 34, 5, 3, "nature, survie et magie sauvage", ClassCategory::Hybrid},
            {"Chevalier runique", 240, 8, 26, 39, 4, 4, "arme lourde et magie gravée", ClassCategory::Hybrid},
            {"Ombrelame", 155, 12, 31, 52, 4, 3, "assassin magique, critique sombre et agressif", ClassCategory::Hybrid},
            {"Mage-lame", 180, 9, 28, 43, 4, 4, "mélange arme réelle et magie", ClassCategory::Hybrid},
            {"Shaman", 180, 7, 24, 36, 5, 4, "esprits, rituels et soutien", ClassCategory::Hybrid},
            {"Chevalier draconique", 250, 10, 29, 43, 4, 3, "écailles, arme lourde et souffle mineur", ClassCategory::Hybrid},
            {"Rôdeur arcanique", 175, 10, 30, 45, 4, 4, "distance, magie légère et contrôle de terrain", ClassCategory::Hybrid},
            {"Moine solaire", 190, 9, 26, 40, 5, 3, "discipline, lumière et contre-pression", ClassCategory::Hybrid},
            {"Chaman de guerre", 205, 9, 26, 39, 5, 4, "rituels courts, arme simple et pression spirituelle", ClassCategory::Hybrid},
            {"Lame tellurique", 220, 10, 27, 41, 4, 3, "terre et lame, défense active et choc lourd", ClassCategory::Hybrid},
            {"Danseur lunaire", 165, 11, 29, 48, 5, 3, "esquive, rythme et magie lunaire légère", ClassCategory::Hybrid},
            {"Corsaire arcanique", 175, 12, 30, 47, 4, 4, "lame, tir court et ruse magique", ClassCategory::Hybrid},
            {"Pèlerin martial", 210, 8, 24, 36, 6, 3, "foi, voyage et endurance au contact", ClassCategory::Hybrid},
            {"Fauche-âme", 170, 13, 32, 51, 3, 5, "lame sombre, cible blessée et pacte instable", ClassCategory::Hybrid},
            {"Brise-rune", 215, 11, 29, 44, 4, 4, "arme réelle, anti-magie et choc de sceau", ClassCategory::Hybrid},
            {"Chevalier des brumes", 200, 10, 27, 42, 5, 4, "esquive voilée, défense et contre doux", ClassCategory::Hybrid},

            {"Artificier", 175, 8, 24, 36, 4, 4, "gadgets, précision et projectiles", ClassCategory::Craft},
            {"Forgeron", 185, 14, 28, 38, 3, 2, "force, forge et économie d'usure des kits", ClassCategory::Craft},
            {"Alchimiste", 165, 5, 18, 28, 6, 5, "potions, mélanges et effets instables", ClassCategory::Craft},
            {"Cuisinier de guilde", 175, 6, 19, 29, 6, 3, "rations, buffs légers et économie de consommables", ClassCategory::Craft},
            {"Cartographe", 160, 7, 22, 34, 5, 3, "lecture de zone, repérage et préparation", ClassCategory::Craft},
            {"Récupérateur", 180, 9, 23, 35, 4, 3, "loot propre, matériaux et bricolage rapide", ClassCategory::Craft},
            {"Runiste", 165, 7, 22, 36, 5, 4, "runes, catalyseurs et réparation magique", ClassCategory::Craft},
            {"Enchanteur", 155, 6, 21, 35, 5, 5, "améliorations d'équipement et instabilité utile", ClassCategory::Craft},
            {"Bricoleur de siège", 190, 10, 24, 34, 4, 3, "gros outils, pièges lourds et entretien", ClassCategory::Craft},
            {"Intendant", 180, 5, 17, 27, 7, 2, "stocks, économie de consommables et organisation", ClassCategory::Craft},
            {"Joaillier runique", 150, 5, 18, 30, 6, 5, "gemmes, stabilisation et économie de catalyseur", ClassCategory::Craft},
            {"Charpentier de guerre", 205, 9, 23, 34, 5, 3, "bois renforcé, barricades et réparation de terrain", ClassCategory::Craft},
            {"Scribe d'atelier", 155, 4, 16, 27, 7, 4, "plans, recettes et amélioration de connaissance", ClassCategory::Craft},
            {"Herboriste de combat", 160, 5, 17, 28, 8, 3, "plantes, remèdes et anti-poison", ClassCategory::Craft},
            {"Mécanicien de reliques", 170, 7, 22, 36, 5, 5, "objets anciens, charges et réparation risquée", ClassCategory::Craft}
        };

        return classes;
    }



    std::string normalizeCatalogClassName(const std::string& className)
    {
        std::string normalized = className;
        std::transform(normalized.begin(), normalized.end(), normalized.begin(), [](unsigned char character) {
            return static_cast<char>(std::tolower(character));
        });
        return normalized;
    }

    int estimateClassAverageOutput(const ClassTemplate& currentClass)
    {
        const int normalAverage = (currentClass.minDamage + currentClass.maxDamage) / 2;
        int critChancePercent = 20;
        const std::string name = normalizeCatalogClassName(currentClass.name);
        if (name.find("assassin") != std::string::npos || name.find("duelliste") != std::string::npos || name.find("sabreur") != std::string::npos || name.find("tireur") != std::string::npos || name.find("archer") != std::string::npos)
        {
            critChancePercent = 25;
        }
        else if (name.find("colosse") != std::string::npos || name.find("gardien") != std::string::npos || name.find("soigneur") != std::string::npos || name.find("infirmier") != std::string::npos || name.find("intendant") != std::string::npos)
        {
            critChancePercent = 15;
        }

        return (normalAverage * (100 - critChancePercent) + currentClass.criticalDamage * critChancePercent) / 100;
    }

    std::string classSurvivalBand(const ClassTemplate& currentClass)
    {
        const int durability = currentClass.maxHp + currentClass.healingPotionCount * 28;
        if (durability >= 520)
        {
            return "survie très haute";
        }
        if (durability >= 400)
        {
            return "survie solide";
        }
        if (durability >= 300)
        {
            return "survie moyenne";
        }
        if (durability >= 230)
        {
            return "survie fragile mais jouable";
        }
        return "survie très fragile";
    }

    std::string classCritBand(const ClassTemplate& currentClass)
    {
        const std::string name = normalizeCatalogClassName(currentClass.name);
        if (name.find("assassin") != std::string::npos || name.find("ombre") != std::string::npos || name.find("sabreur") != std::string::npos || name.find("duelliste") != std::string::npos || name.find("tireur") != std::string::npos || name.find("archer") != std::string::npos || name.find("fauche") != std::string::npos)
        {
            return "critique fréquent/important";
        }
        if (name.find("colosse") != std::string::npos || name.find("gardien") != std::string::npos || name.find("tank") != std::string::npos || name.find("intendant") != std::string::npos || name.find("infirmier") != std::string::npos)
        {
            return "critique rare, rôle de tenue";
        }
        if (currentClass.criticalDamage >= 50)
        {
            return "critique rare mais très violent";
        }
        return "critique standard";
    }

    std::string classEquipmentExpectationLine(const ClassTemplate& currentClass)
    {
        const std::string name = normalizeCatalogClassName(currentClass.name);
        if (name.find("assassin") != std::string::npos || name.find("voleur") != std::string::npos || name.find("roublard") != std::string::npos || name.find("sabreur") != std::string::npos)
        {
            return "équipement attendu : arme courte/lame légère et armure mobile, sinon la classe perd son fonctionnement";
        }
        if (name.find("colosse") != std::string::npos || name.find("gardien") != std::string::npos || name.find("tank") != std::string::npos || name.find("bouclier") != std::string::npos)
        {
            return "équipement attendu : protection lourde ou tenue de front, avec arme capable de garder la ligne";
        }
        if (name.find("mage") != std::string::npos || name.find("mancien") != std::string::npos || name.find("sorcier") != std::string::npos || name.find("arcaniste") != std::string::npos)
        {
            return "équipement attendu : catalyseur/bâton et tenue légère ou magique, sinon la fenêtre de sort devient sale";
        }
        if (currentClass.category == ClassCategory::Distance)
        {
            return "équipement attendu : arme de tir ou d'allonge courte, armure qui ne casse pas la ligne de visée";
        }
        if (currentClass.category == ClassCategory::Support)
        {
            return "équipement attendu : survie, canalisation ou arme simple ; l'utilité doit compenser le DPS plus bas";
        }
        if (currentClass.category == ClassCategory::Craft)
        {
            return "équipement attendu : outils, arme simple ou technique et armure pratique pour exploiter les préparations";
        }
        return "équipement attendu : cohérence entre arme, armure, PV et fenêtre d'action";
    }

    std::string classBalanceBand(const ClassTemplate& currentClass)
    {
        const int output = estimateClassAverageOutput(currentClass);
        const int durability = currentClass.maxHp + currentClass.healingPotionCount * 28;
        if (output >= 35 && durability < 300)
        {
            return "burst risqué";
        }
        if (output >= 32 && durability >= 330)
        {
            return "pression solide";
        }
        if (durability >= 440 && output <= 26)
        {
            return "mur de terrain";
        }
        if (output <= 24 && currentClass.healingPotionCount >= 6)
        {
            return "soutien durable";
        }
        if (output <= 22)
        {
            return "utilité avant dégâts";
        }
        return "équilibre lisible";
    }

    std::string classBalanceWarning(const ClassTemplate& currentClass)
    {
        const std::string name = normalizeCatalogClassName(currentClass.name);
        if (name.find("éveillé") != std::string::npos || name.find("eveille") != std::string::npos || name.find("maître") != std::string::npos || name.find("maitre") != std::string::npos)
        {
            return "palier évolué : doit se sentir, mais rester dépendant de l'arme et du bon tour";
        }
        if (name.find("assassin") != std::string::npos || name.find("ombre") != std::string::npos || name.find("lame brisée") != std::string::npos)
        {
            return "attention : gros critique, mauvaise survie si la lecture rate";
        }
        if (name.find("colosse") != std::string::npos || name.find("gardien") != std::string::npos || name.find("bouclier") != std::string::npos)
        {
            return "attention : tenir ne doit pas devenir one-shot gratuit";
        }
        if (name.find("mage fou") != std::string::npos || name.find("arquebusier") != std::string::npos || name.find("chronomancien") != std::string::npos)
        {
            return "attention : pics très forts, raté ou fenêtre doivent rester importants";
        }
        if (currentClass.category == ClassCategory::Support || currentClass.category == ClassCategory::Craft)
        {
            return "attention : puissance basse acceptable si l'utilité change vraiment la sortie";
        }
        return "attention : cohérence à vérifier avec arme, armure, coût et rang";
    }

    void appendClassTemplateLines(std::vector<std::string>& lines, std::size_t displayedIndex, const ClassTemplate& currentClass)
    {
        lines.push_back(std::to_string(displayedIndex) + " : " + currentClass.name);
        lines.push_back("    Famille : " + classCategoryToText(currentClass.category));
        lines.push_back(std::string("    Rôle : ") + currentClass.role);
        lines.push_back("    PV : " + std::to_string(currentClass.maxHp));
        lines.push_back(
            "    Dégâts : " + std::to_string(currentClass.minDamage)
            + " - " + std::to_string(currentClass.maxDamage)
            + " | Critique : " + std::to_string(currentClass.criticalDamage)
        );
        lines.push_back("    Audit rapide : " + classBalanceBand(currentClass)
            + " | dégâts moyens attendus ~" + std::to_string(estimateClassAverageOutput(currentClass))
            + " | " + classSurvivalBand(currentClass)
            + " | " + classCritBand(currentClass)
            + " | " + classBalanceWarning(currentClass));
        lines.push_back("    Pack de pouvoirs : " + ClassPowerPackSystem::buildCompactSummary(currentClass.name));
        lines.push_back("    Synergie attendue : " + classEquipmentExpectationLine(currentClass));
        lines.push_back("    Potions de soin : " + std::to_string(currentClass.healingPotionCount));
        lines.push_back("    Potions de dégâts : " + std::to_string(currentClass.damagePotionCount));
        lines.push_back("");
    }

    std::vector<const ClassTemplate*> getClassesByCategory(ClassCategory category)
    {
        std::vector<const ClassTemplate*> filteredClasses;

        for (const ClassTemplate& currentClass : getClassTemplates())
        {
            if (currentClass.category == category)
            {
                filteredClasses.push_back(&currentClass);
            }
        }

        return filteredClasses;
    }

    // EN: createPlayerClassFromTemplate declares or implements a focused behavior used by this module.
    // FR: createPlayerClassFromTemplate déclare ou implémente un comportement précis utilisé par ce module.
    PlayerClass createPlayerClassFromTemplate(const ClassTemplate& selectedClass)
    {
        return PlayerClass(
            selectedClass.name,
            selectedClass.maxHp,
            selectedClass.minDamage,
            selectedClass.maxDamage,
            selectedClass.criticalDamage,
            selectedClass.healingPotionCount,
            selectedClass.damagePotionCount
        );
    }

    ClassOptionInfo toClassOptionInfo(const ClassTemplate& currentClass)
    {
        ClassOptionInfo info;
        info.name = currentClass.name;
        info.role = currentClass.role;
        info.categoryName = classCategoryToText(currentClass.category);
        info.maxHp = currentClass.maxHp;
        info.minDamage = currentClass.minDamage;
        info.maxDamage = currentClass.maxDamage;
        info.criticalDamage = currentClass.criticalDamage;
        info.healingPotionCount = currentClass.healingPotionCount;
        info.damagePotionCount = currentClass.damagePotionCount;
        return info;
    }
}

// EN: displayBasicClasses declares or implements a focused behavior used by this module.
// FR: displayBasicClasses déclare ou implémente un comportement précis utilisé par ce module.
std::vector<std::string> ClassCatalog::getBasicClassDisplayLines()
{
    std::vector<std::string> lines;
    const std::vector<ClassTemplate>& classes = getClassTemplates();

    for (std::size_t i = 0; i < classes.size(); ++i)
    {
        appendClassTemplateLines(lines, i + 1, classes[i]);
    }

    return lines;
}

void ClassCatalog::displayBasicClasses()
{
    MessageScreen::show("CLASSES", "catalog.classes.basic", getBasicClassDisplayLines(), false);
}

// EN: displayClassCategories declares or implements a focused behavior used by this module.
// FR: displayClassCategories déclare ou implémente un comportement précis utilisé par ce module.
std::vector<std::string> ClassCatalog::getClassCategoryDisplayLines()
{
    std::vector<std::string> lines;
    std::vector<ClassCategory> categories = getClassCategories();

    for (std::size_t i = 0; i < categories.size(); ++i)
    {
        ClassCategory category = categories[i];
        lines.push_back(
            std::to_string(i + 1) + " : " + classCategoryToText(category)
            + " (" + std::to_string(getPlayableClassCountByCategory(category)) + " classes)"
        );
    }

    return lines;
}

void ClassCatalog::displayClassCategories()
{
    MessageScreen::show("CATÉGORIES DE CLASSES", "catalog.classes.categories", getClassCategoryDisplayLines(), false);
}

// EN: displayClassesByCategory declares or implements a focused behavior used by this module.
// FR: displayClassesByCategory déclare ou implémente un comportement précis utilisé par ce module.
std::vector<std::string> ClassCatalog::getClassDisplayLinesByCategory(ClassCategory category)
{
    std::vector<std::string> lines;
    std::vector<const ClassTemplate*> classes = getClassesByCategory(category);

    for (std::size_t i = 0; i < classes.size(); ++i)
    {
        appendClassTemplateLines(lines, i + 1, *classes[i]);
    }

    return lines;
}

void ClassCatalog::displayClassesByCategory(ClassCategory category)
{
    MessageScreen::show("CLASSES PAR CATÉGORIE", "catalog.classes.by_category", getClassDisplayLinesByCategory(category), false);
}

// EN: displayClassesByCategoryChoice declares or implements a focused behavior used by this module.
// FR: displayClassesByCategoryChoice déclare ou implémente un comportement précis utilisé par ce module.
void ClassCatalog::displayClassesByCategoryChoice(int categoryChoice)
{
    displayClassesByCategory(getClassCategoryByChoice(categoryChoice));
}

// EN: getPlayableClassCount declares or implements a focused behavior used by this module.
// FR: getPlayableClassCount déclare ou implémente un comportement précis utilisé par ce module.
int ClassCatalog::getPlayableClassCount()
{
    return static_cast<int>(getClassTemplates().size());
}

// EN: getClassCategoryCount declares or implements a focused behavior used by this module.
// FR: getClassCategoryCount déclare ou implémente un comportement précis utilisé par ce module.
int ClassCatalog::getClassCategoryCount()
{
    return static_cast<int>(getClassCategories().size());
}

// EN: getPlayableClassCountByCategory declares or implements a focused behavior used by this module.
// FR: getPlayableClassCountByCategory déclare ou implémente un comportement précis utilisé par ce module.
int ClassCatalog::getPlayableClassCountByCategory(ClassCategory category)
{
    return static_cast<int>(getClassesByCategory(category).size());
}

// EN: getPlayableClassCountByCategoryChoice declares or implements a focused behavior used by this module.
// FR: getPlayableClassCountByCategoryChoice déclare ou implémente un comportement précis utilisé par ce module.
int ClassCatalog::getPlayableClassCountByCategoryChoice(int categoryChoice)
{
    return getPlayableClassCountByCategory(getClassCategoryByChoice(categoryChoice));
}

std::vector<std::string> ClassCatalog::getPlayableClassNames()
{
    std::vector<std::string> names;

    for (const ClassTemplate& currentClass : getClassTemplates())
    {
        names.push_back(currentClass.name);
    }

    return names;
}

std::vector<ClassCategory> ClassCatalog::getClassCategories()
{
    return {
        ClassCategory::Melee,
        ClassCategory::Distance,
        ClassCategory::Magic,
        ClassCategory::Invocation,
        ClassCategory::Support,
        ClassCategory::Hybrid,
        ClassCategory::Craft
    };
}

// EN: getClassCategoryByChoice declares or implements a focused behavior used by this module.
// FR: getClassCategoryByChoice déclare ou implémente un comportement précis utilisé par ce module.
ClassCategory ClassCatalog::getClassCategoryByChoice(int categoryChoice)
{
    std::vector<ClassCategory> categories = getClassCategories();

    if (categoryChoice < 1 || categoryChoice > static_cast<int>(categories.size()))
    {
        categoryChoice = 1;
    }

    return categories[categoryChoice - 1];
}

std::string ClassCatalog::getClassCategoryNameByChoice(int categoryChoice)
{
    return classCategoryToText(getClassCategoryByChoice(categoryChoice));
}

std::vector<ClassOptionInfo> ClassCatalog::getClassOptionsByCategoryChoice(int categoryChoice)
{
    std::vector<ClassOptionInfo> options;
    ClassCategory category = getClassCategoryByChoice(categoryChoice);

    for (const ClassTemplate* currentClass : getClassesByCategory(category))
    {
        options.push_back(toClassOptionInfo(*currentClass));
    }

    return options;
}

// EN: createBaseClass declares or implements a focused behavior used by this module.
// FR: createBaseClass déclare ou implémente un comportement précis utilisé par ce module.
PlayerClass ClassCatalog::createBaseClass(int choice)
{
    const std::vector<ClassTemplate>& classes = getClassTemplates();

    if (choice < 1 || choice > static_cast<int>(classes.size()))
    {
        choice = 1;
    }

    return createPlayerClassFromTemplate(classes[choice - 1]);
}

// EN: createClassByCategoryChoice declares or implements a focused behavior used by this module.
// FR: createClassByCategoryChoice déclare ou implémente un comportement précis utilisé par ce module.
PlayerClass ClassCatalog::createClassByCategoryChoice(int categoryChoice, int classChoice)
{
    ClassCategory category = getClassCategoryByChoice(categoryChoice);
    std::vector<const ClassTemplate*> classes = getClassesByCategory(category);

    if (classes.empty())
    {
        return createBaseClass(1);
    }

    if (classChoice < 1 || classChoice > static_cast<int>(classes.size()))
    {
        classChoice = 1;
    }

    return createPlayerClassFromTemplate(*classes[classChoice - 1]);
}

// EN: createClassByName declares or implements a focused behavior used by this module.
// FR: createClassByName déclare ou implémente un comportement précis utilisé par ce module.
PlayerClass ClassCatalog::createClassByName(const std::string& className)
{
    return createClassFromNormalizedName(normalizeClassName(className));
}

// EN: createEvolvedClassFromClass builds a role-appropriate evolved class using ClassPowerPackSystem.
// FR: createEvolvedClassFromClass construit une classe évoluée cohérente avec le rôle via ClassPowerPackSystem.
PlayerClass ClassCatalog::createEvolvedClassFromClass(const std::string& currentClass)
{
    const PlayerClass baseClass = createClassByName(currentClass);
    const ClassPowerPack pack = ClassPowerPackSystem::getPackForClass(currentClass);

    // EN: Ensure every evolution is a genuine upgrade aligned with its archetype (fixing legacy Pyromancer/Sacred Tank regressions).
    // FR: Garantit que chaque évolution est une vraie progression cohérente avec son archétype (sans régression de stats).
    return PlayerClass(
        pack.evolvedClassName,
        baseClass.getMaxHp() + pack.evolvedHpBonus,
        baseClass.getMinDamage() + pack.evolvedMinDamageBonus,
        baseClass.getMaxDamage() + pack.evolvedMaxDamageBonus,
        baseClass.getCriticalDamage() + pack.evolvedCritBonus,
        baseClass.getHealingPotionCount() + pack.evolvedHealPotionBonus,
        baseClass.getDamagePotionCount() + pack.evolvedDamagePotionBonus
    );
}

// EN: createClassFromNormalizedName declares or implements a focused behavior used by this module.
// FR: createClassFromNormalizedName déclare ou implémente un comportement précis utilisé par ce module.
PlayerClass ClassCatalog::createClassFromNormalizedName(const std::string& normalizedName)
{
    if (normalizedName == "colosse")
    {
        // Rétro-compatibilité (anciennes sauvegardes, personnages spéciaux, classe évoluée / bonus niv. 50).
        return PlayerClass("Colosse", 355, 7, 18, 30, 3, 1);
    }

    const std::vector<ClassTemplate>& classes = getClassTemplates();

    for (const ClassTemplate& currentClass : classes)
    {
        if (normalizeClassName(currentClass.name) == normalizedName)
        {
            return createPlayerClassFromTemplate(currentClass);
        }
    }

    // Reconstruct any evolved class cleanly when reloading a save instead of falling back to Chevalier.
    for (const ClassTemplate& currentClass : classes)
    {
        const ClassPowerPack pack = ClassPowerPackSystem::getPackForClass(currentClass.name);
        if (!pack.evolvedClassName.empty()
            && normalizeClassName(pack.evolvedClassName) == normalizedName)
        {
            return createEvolvedClassFromClass(currentClass.name);
        }
    }

    return createBaseClass(1);
}

std::string ClassCatalog::normalizeClassName(const std::string& className)
{
    std::string normalized = className;

    std::transform(
        normalized.begin(),
        normalized.end(),
        normalized.begin(),
        // EN: [] declares or implements a focused behavior used by this module.
        // FR: [] déclare ou implémente un comportement précis utilisé par ce module.
        [](unsigned char character)
        {
            return static_cast<char>(std::tolower(character));
        }
    );

    return normalized;
}
