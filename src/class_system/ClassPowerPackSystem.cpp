// EN: ClassPowerPackSystem.cpp maps every playable class to a distinct archetype, base power, technique tree, and tailored evolution.
// FR: ClassPowerPackSystem.cpp associe chaque classe jouable à un archétype distinct, un pouvoir de base, un pack de techniques et une évolution dédiée.

#include "class_system/ClassPowerPackSystem.hpp"

#include "progression/TechniqueProgressionRules.hpp"

#include <algorithm>
#include <cctype>
#include <initializer_list>
#include <string>
#include <vector>

namespace
{
    std::string normalizeText(const std::string& value)
    {
        std::string lower;
        lower.reserve(value.size());
        for (std::size_t i = 0; i < value.size(); ++i)
        {
            const unsigned char c = static_cast<unsigned char>(value[i]);
            // EN: Lowercase UTF-8 Latin-1 uppercase accented letters (C3 80..9E -> C3 A0..BE, e.g. É -> é).
            // FR: Passe en minuscule les majuscules accentuées UTF-8 (ex. É -> é, À -> à, Ç -> ç).
            if (c == 0xC3 && i + 1 < value.size())
            {
                const unsigned char next = static_cast<unsigned char>(value[i + 1]);
                if (next >= 0x80 && next <= 0x9E && next != 0x97)
                {
                    lower.push_back(static_cast<char>(0xC3));
                    lower.push_back(static_cast<char>(next + 0x20));
                    ++i;
                    continue;
                }
            }
            lower.push_back(static_cast<char>(std::tolower(c)));
        }
        return lower;
    }

    bool containsAny(const std::string& value, std::initializer_list<const char*> terms)
    {
        for (const char* term : terms)
        {
            if (value.find(term) != std::string::npos)
            {
                return true;
            }
        }
        return false;
    }

    std::string stripEvolutionSuffix(const std::string& className)
    {
        std::string clean = className;
        const std::vector<std::string> suffixes = {" éveillé", " eveille", " éveillée", " eveillee"};
        for (const std::string& suffix : suffixes)
        {
            if (clean.size() > suffix.size()
                && clean.compare(clean.size() - suffix.size(), suffix.size(), suffix) == 0)
            {
                clean.erase(clean.size() - suffix.size());
                break;
            }
        }
        return clean;
    }

    std::string customEvolutionName(const std::string& className, ClassArchetype archetype)
    {
        const std::string normalized = normalizeText(className);
        if (ClassPowerPackSystem::isEvolvedClassName(className))
        {
            return className;
        }

        if (normalized == "chevalier") return "Chevalier éveillé";
        if (normalized == "assassin" || normalized == "classe légère" || normalized == "classe legere") return "Assassin éveillé";
        if (normalized == "rempart lourd") return "Colosse";
        if (normalized == "colosse" || normalized == "classe lourde") return "Colosse éveillé";
        if (normalized == "lancier" || normalized == "hallebardier") return "Maître de la hampe";
        if (normalized == "pyromancien" || normalized == "mage flame") return "Archipyromancien";
        if (normalized == "cryomancien") return "Seigneur du givre";
        if (normalized == "électromancien" || normalized == "electromancien") return "Tempête arcanique";
        if (normalized == "tank sacré" || normalized == "tank sacre" || normalized == "sanctus") return "Bastion sacré";
        if (normalized == "paladin" || normalized == "templier") return "Paladin éveillé";
        if (normalized == "archer" || normalized == "rôdeur" || normalized == "rodeur" || normalized == "chasseur") return "Tireur éveillé";
        if (normalized == "mage" || normalized == "magicien" || normalized == "ensorceleur" || normalized == "sorcier") return "Mage éveillé";
        if (normalized == "nécromancien" || normalized == "necromancien") return "Seigneur des os";
        if (normalized == "druide") return "Archidruide";
        if (normalized == "forgeron") return "Maître forgeron";
        if (normalized == "alchimiste") return "Grand alchimiste";
        if (normalized == "artificier") return "Maître artificier";
        if (normalized == "berserker" || normalized == "barbare") return "Fureur incarnée";
        if (normalized == "duelliste" || normalized == "sabreur rapide") return "Maître escrimeur";
        if (normalized == "ombrelame") return "Ombrelame éveillé";

        const std::string base = stripEvolutionSuffix(className);
        if (archetype == ClassArchetype::GuildArtisan || archetype == ClassArchetype::AlchemistArtificer)
        {
            return "Maître " + base;
        }
        return base + " éveillé";
    }
}

bool ClassPowerPackSystem::isEvolvedClassName(const std::string& className)
{
    const std::string normalized = normalizeText(className);
    return containsAny(normalized, {
        "éveillé", "eveille", "maître ", "maitre ", "archipyromancien",
        "seigneur du givre", "tempête arcanique", "tempete arcanique",
        "bastion sacré", "bastion sacre", "seigneur des os", "archidruide",
        "grand alchimiste", "fureur incarnée", "fureur incarnee"
    }) && normalized != "maître d'armes" && normalized != "maitre d'armes";
}

std::string ClassPowerPackSystem::resolveElementalFlavor(const std::string& className)
{
    const std::string normalized = normalizeText(className);
    if (containsAny(normalized, {"pyromancien", "mage flame", "draconique", "solaire"}))
    {
        return "fire";
    }
    if (containsAny(normalized, {"cryomancien", "hydromancien", "brumes", "nécro", "necro", "spectral", "givre"}))
    {
        return "frost";
    }
    if (containsAny(normalized, {"électro", "electro", "aéromancien", "aeromancien", "sonomancien", "runique", "brise-rune", "tempête", "tempete"}))
    {
        return "shock";
    }
    if (containsAny(normalized, {"alchim", "herboriste", "ruche", "essaim", "occultiste", "démoniste", "demoniste", "corbeaumancien"}))
    {
        return "poison";
    }
    if (containsAny(normalized, {"assassin", "ombrelame", "fauche", "sang", "berserker", "ravageur", "lame brisée", "lame brisee", "dague"}))
    {
        return "bleed";
    }
    if (containsAny(normalized, {"lumomancien", "clerc", "prêtre", "pretre", "paladin", "templier", "aumônier", "aumonier", "lanterne", "sacré", "sacre"}))
    {
        return "light";
    }
    return "none";
}

ClassArchetype ClassPowerPackSystem::resolveArchetype(const std::string& className)
{
    const std::string n = normalizeText(className);

    // 1. Shadow & lethal burst assassins
    if (containsAny(n, {"assassin", "ombrelame", "lanceur de dagues", "fauche-âme", "fauche-ame", "classe légère", "classe legere"}))
    {
        return ClassArchetype::ShadowAssassin;
    }

    // 2. Opportunists & rogues
    if (containsAny(n, {"voleur", "roublard", "brigand", "corsaire arcanique", "messager arm"}))
    {
        return ClassArchetype::OpportunistRogue;
    }

    // 3. Heavy tanks & front-line bastions
    if (containsAny(n, {
            "rempart lourd", "colosse", "gardien de porte", "gardien", "tank sac", "bastion sac",
            "chevalier bouclier", "protecteur", "porte-bannière", "porte-banniere",
            "sénéchal", "senechal", "classe lourde"
        }) && !containsAny(n, {"familiers", "totems"}))
    {
        return ClassArchetype::HeavyBastion;
    }

    // 4. Heavy fury & armor breakers
    if (containsAny(n, {"barbare", "berserker", "briseur lourd", "ravageur", "faucheur", "martelier", "fureur incarn"}))
    {
        return ClassArchetype::FuryBreaker;
    }

    // 5. Hybrid spellblades & primal warriors (checked before generic mage/chevalier)
    if (containsAny(n, {
            "druide", "archidruide", "chevalier runique", "mage-lame", "shaman",
            "chevalier draconique", "chaman de guerre", "lame tellurique",
            "brise-rune", "chevalier des brumes"
        }))
    {
        return ClassArchetype::SpellbladeHybrid;
    }

    // 6. Ranged marksmen & trackers (checked before generic mage/arcane)
    if (containsAny(n, {
            "archer", "rôdeur", "rodeur", "arbalétrier", "arbaletrier", "chasseur",
            "tireur", "pisteur", "frondeur", "éclaireur", "eclaireur", "javelinier",
            "trappeur", "guetteur", "arquebusier", "fauconnier", "sentinelle"
        }))
    {
        return ClassArchetype::MarksmanTracker;
    }

    // 7. Summoners, tamers & callers (checked before generic mancien)
    if (containsAny(n, {
            "invoc", "nécro", "necro", "seigneur des os", "dompteur", "pactisant",
            "marionnettiste", "totémiste", "totemiste", "corbeaumancien",
            "dresseur spectral", "gardien de familiers", "conjurateur",
            "belluaire", "porte-essaim", "reliquaire vivant", "gardien de totems",
            "appelant draconique"
        }))
    {
        return ClassArchetype::SummonerCaller;
    }

    // 8. Alchemists, artificers & gadgeteers
    if (containsAny(n, {"artificier", "alchimiste", "bricoleur", "herboriste", "mécanicien", "mecanicien"}))
    {
        return ClassArchetype::AlchemistArtificer;
    }

    // 9. Guild artisans, smiths & logistics
    if (containsAny(n, {
            "forgeron", "cuisinier", "cartographe", "récupérateur", "recuperateur",
            "runiste", "enchanteur", "intendant", "joaillier", "charpentier", "scribe"
        }))
    {
        return ClassArchetype::GuildArtisan;
    }

    // 10. Sacred support & faith frontliners
    if (containsAny(n, {"clerc", "prêtre", "pretre", "paladin", "templier", "aumônier", "aumonier", "juge novice", "porte-lanterne", "sanctus"}))
    {
        return ClassArchetype::SacredSupport;
    }

    // 11. Field medics, bards, oracles & tacticians
    if (containsAny(n, {"barde", "oracle", "médecin", "medecin", "infirmier", "chantre", "archiviste"}))
    {
        return ClassArchetype::FieldTacticianSupport;
    }

    // 12. Pure arcane & elemental casters
    if (containsAny(n, {
            "mage", "ensorceleur", "sorcier", "magicien", "mancien", "arcaniste",
            "occultiste", "miragien", "démoniste", "demoniste", "seigneur du givre",
            "tempête arcanique", "tempete arcanique"
        }))
    {
        return ClassArchetype::ArcaneElementalist;
    }

    // 13. Agile duelists, monks & rapid blades
    if (containsAny(n, {
            "duelliste", "sabreur", "moine", "pugiliste", "cogneur", "lame brisée",
            "lame brisee", "danseur lunaire", "escrimeur"
        }))
    {
        return ClassArchetype::AgileDuelist;
    }

    // 14. Martial vanguard (Chevalier, Guerrier, Lancier, Hallebardier, Gladiateur, Maître d'armes, Épéiste, Pèlerin martial)
    return ClassArchetype::MartialVanguard;
}

ClassPowerPack ClassPowerPackSystem::getPackForClass(const std::string& className)
{
    const ClassArchetype archetype = resolveArchetype(className);
    const std::string n = normalizeText(className);

    ClassPowerPack pack;
    pack.archetype = archetype;
    pack.elementalFlavor = resolveElementalFlavor(className);
    pack.evolvedClassName = customEvolutionName(className, archetype);

    switch (archetype)
    {
        case ClassArchetype::MartialVanguard:
            pack.packName = "Pack Avant-garde martiale";
            pack.tacticalSummary = "Tenue de ligne fiable, frappes disciplinées et ripostes propres sans extrême fragile.";
            pack.identitySkillId = "steady_guard";
            pack.identitySkillName = "Garde stable";
            pack.identityIsActive = false;
            pack.identitySummary = "Renforce la garde et stabilise la défense contre les coups soutenus.";
            pack.techniques = {
                {"discipline_strike", "Frappe de discipline", TechniqueProgressionRules::classTechniqueUnlockLevel("discipline_strike"), 3, "Impact propre + posture défensive légère.", false},
                {"martial_line_break", "Brise-ligne martial", TechniqueProgressionRules::classTechniqueUnlockLevel("martial_line_break"), 4, "Casse la posture adverse et ouvre une vulnérabilité.", false},
                {"vanguard_ascendant", "Ascendant du front", TechniqueProgressionRules::classTechniqueUnlockLevel("vanguard_ascendant"), 5, "Palier éveillé/haut niveau : gros choc + garde lourde + affaiblissement.", true}
            };
            pack.evolutionSummary = "Évolution équilibrée : forte montée en PV, dégâts constants et déblocage d'Ascendant du front.";
            pack.evolvedHpBonus = 105;
            pack.evolvedMinDamageBonus = 4;
            pack.evolvedMaxDamageBonus = 9;
            pack.evolvedCritBonus = 13;
            pack.evolvedHealPotionBonus = 1;
            pack.evolvedDamagePotionBonus = 0;
            break;

        case ClassArchetype::AgileDuelist:
            pack.packName = "Pack Tempo & Duel";
            pack.tacticalSummary = "Esquive, cadence rapide, critiques réguliers et punition des erreurs adverses.";
            pack.identitySkillId = "duelist_tempo";
            pack.identitySkillName = "Tempo du duelliste";
            pack.identityIsActive = false;
            pack.identitySummary = "Améliore la lecture d'échange, la précision et les fenêtres de contre.";
            pack.techniques = {
                {"tempo_feint", "Feinte de tempo", TechniqueProgressionRules::classTechniqueUnlockLevel("tempo_feint"), 3, "Frappe rapide + vulnérabilité courte + posture de contre.", false},
                {"swift_flurry", "Enchaînement vif", TechniqueProgressionRules::classTechniqueUnlockLevel("swift_flurry"), 4, "Pression soutenue avec saignement et précision accrue.", false},
                {"rupture_dance", "Danse de rupture", TechniqueProgressionRules::classTechniqueUnlockLevel("rupture_dance"), 5, "Palier éveillé/haut niveau : burst vif + vulnérabilité longue + contre élevé.", true}
            };
            pack.evolutionSummary = "Évolution agile : critiques nettement relevés, dégâts précis et Danse de rupture.";
            pack.evolvedHpBonus = 75;
            pack.evolvedMinDamageBonus = 4;
            pack.evolvedMaxDamageBonus = 10;
            pack.evolvedCritBonus = 18;
            pack.evolvedHealPotionBonus = 1;
            pack.evolvedDamagePotionBonus = 0;
            break;

        case ClassArchetype::HeavyBastion:
            pack.packName = "Pack Bastion & Ancrage";
            pack.tacticalSummary = "Encaisse les chocs lourds, capte la menace et protège la ligne de front.";
            pack.identitySkillId = "living_rampart";
            pack.identitySkillName = "Rempart vivant";
            pack.identityIsActive = false;
            pack.identitySummary = "Augmente la résilience brute et l'efficacité des postures défensives.";
            pack.techniques = {
                {"taunting_wall", "Rempart provoquant", TechniqueProgressionRules::classTechniqueUnlockLevel("taunting_wall"), 3, "Garde solide et provocation de la menace.", false},
                {"total_anchor", "Ancrage total", TechniqueProgressionRules::classTechniqueUnlockLevel("total_anchor"), 4, "Défense très lourde qui brise l'élan adverse.", false},
                {"bastion_aegis", "Égide inébranlable", TechniqueProgressionRules::classTechniqueUnlockLevel("bastion_aegis"), 5, "Palier éveillé/haut niveau : garde maximale + contre-choc + affaiblissement.", true}
            };
            pack.evolutionSummary = "Évolution forteresse : gain massif de PV, tenue de front supérieure et Égide inébranlable.";
            pack.evolvedHpBonus = 135;
            pack.evolvedMinDamageBonus = 2;
            pack.evolvedMaxDamageBonus = 7;
            pack.evolvedCritBonus = 10;
            pack.evolvedHealPotionBonus = 1;
            pack.evolvedDamagePotionBonus = 1;
            break;

        case ClassArchetype::FuryBreaker:
            pack.packName = "Pack Fureur & Brise-garde";
            pack.tacticalSummary = "Impact massif, brise-armure et pression brutale au prix d'une prise de risque assumée.";
            pack.identitySkillId = "savage_momentum";
            pack.identitySkillName = "Élan brutal";
            pack.identityIsActive = false;
            pack.identitySummary = "Convertit la pression offensive en dégâts lourds et usure de garde.";
            pack.techniques = {
                {"assumed_rage", "Rage assumée", TechniqueProgressionRules::classTechniqueUnlockLevel("assumed_rage"), 3, "Gros bonus de dégâts avec contrecoup assumé.", false},
                {"rupture_blow", "Coup de rupture", TechniqueProgressionRules::classTechniqueUnlockLevel("rupture_blow"), 4, "Frappe lourde + saignement durable.", false},
                {"cataclysm_cleave", "Fente cataclysmique", TechniqueProgressionRules::classTechniqueUnlockLevel("cataclysm_cleave"), 5, "Palier éveillé/haut niveau : frappe dévastatrice + saignement lourd + vulnérabilité.", true}
            };
            pack.evolutionSummary = "Évolution brutale : forte hausse de dégâts bruts et critiques, + Fente cataclysmique.";
            pack.evolvedHpBonus = 95;
            pack.evolvedMinDamageBonus = 5;
            pack.evolvedMaxDamageBonus = 12;
            pack.evolvedCritBonus = 18;
            pack.evolvedHealPotionBonus = 0;
            pack.evolvedDamagePotionBonus = 1;
            break;

        case ClassArchetype::ShadowAssassin:
            pack.packName = "Pack Ombre & Exécution";
            pack.tacticalSummary = "Fragile mais mortel sur les ouvertures : saignements, angle mort et critiques violents.";
            pack.identitySkillId = "shadow_blade_instinct";
            pack.identitySkillName = "Pas de l'ombre";
            pack.identityIsActive = true;
            pack.identitySummary = "Ouvre l'accès aux frappes d'angle mort et accélère les exécutions.";
            pack.techniques = {
                {"voile_dissimulation", "Voile de dissimulation", 2, 3, "Niv. 2 : efface la menace, pose 2 tours de dissimulation/esquive et prépare une ouverture précise (+2 d20).", false},
                {"shadow_step", "Pas dans l'angle mort", TechniqueProgressionRules::classTechniqueUnlockLevel("shadow_step"), 3, "Frappe d'angle mort avec saignement préparé.", false},
                {"low_disappearance", "Disparition basse", TechniqueProgressionRules::classTechniqueUnlockLevel("low_disappearance"), 4, "Défense d'esquive + blessure longue.", false},
                {"eclipse_execution", "Exécution d'éclipse", TechniqueProgressionRules::classTechniqueUnlockLevel("eclipse_execution"), 5, "Palier éveillé/haut niveau : exécution amplifiée sur cible blessée ou affaiblie.", true}
            };
            pack.evolutionSummary = "Évolution létale : énorme plafond critique, exécution renforcée et Exécution d'éclipse.";
            pack.evolvedHpBonus = 65;
            pack.evolvedMinDamageBonus = 4;
            pack.evolvedMaxDamageBonus = 10;
            pack.evolvedCritBonus = 22;
            pack.evolvedHealPotionBonus = 0;
            pack.evolvedDamagePotionBonus = 1;
            break;

        case ClassArchetype::OpportunistRogue:
            pack.packName = "Pack Roublardise & Sabotage";
            pack.tacticalSummary = "Ruse, fuite facile, sabotage d'équipement et exploitation des failles adverses.";
            pack.identitySkillId = "street_opening";
            pack.identitySkillName = "Ouverture de rue";
            pack.identityIsActive = true;
            pack.identitySummary = "Accentue les coups opportunistes, la fuite et la lecture des faiblesses.";
            pack.techniques = {
                {"voile_dissimulation", "Voile de dissimulation", 1, 3, "Niv. 1 : dissimulation multi-aspects (efface la menace, esquive/illusions 2 tours, ouverture précise +2 d20).", false},
                {"opportunist_hit", "Coup opportuniste", TechniqueProgressionRules::classTechniqueUnlockLevel("opportunist_hit"), 3, "Vulnérabilité courte + coup vif.", false},
                {"escape_powder", "Poudre d'échappée", TechniqueProgressionRules::classTechniqueUnlockLevel("escape_powder"), 4, "Garde d'esquive + affaiblissement de la cible.", false},
                {"pocket_strike", "Frappe aux poches", TechniqueProgressionRules::classTechniqueUnlockLevel("pocket_strike"), 5, "Blessure sale + gêne durable.", false},
                {"master_sabotage", "Sabotage magistral", TechniqueProgressionRules::classTechniqueUnlockLevel("master_sabotage"), 5, "Palier éveillé/haut niveau : vulnérabilité + affaiblissement + saignement.", true}
            };
            pack.evolutionSummary = "Évolution roublarde : critiques nets, meilleur contrôle de tempo et Sabotage magistral.";
            pack.evolvedHpBonus = 70;
            pack.evolvedMinDamageBonus = 4;
            pack.evolvedMaxDamageBonus = 9;
            pack.evolvedCritBonus = 17;
            pack.evolvedHealPotionBonus = 1;
            pack.evolvedDamagePotionBonus = 1;
            break;

        case ClassArchetype::MarksmanTracker:
            pack.packName = "Pack Distance & Pistage";
            pack.tacticalSummary = "Précision, contrôle de distance, casse-élan et lecture des cibles sur le terrain.";
            pack.identitySkillId = "tracking_mark";
            pack.identitySkillName = "Marque de pisteur";
            pack.identityIsActive = true;
            pack.identitySummary = "Verrouille les traces et rend les tirs de couverture plus précis.";
            pack.techniques = {
                {"cover_shot", "Tir de couverture", TechniqueProgressionRules::classTechniqueUnlockLevel("cover_shot"), 3, "Contrôle la cible et réduit sa pression.", false},
                {"stopping_shot", "Tir d'arrêt", TechniqueProgressionRules::classTechniqueUnlockLevel("stopping_shot"), 4, "Casse l'élan et freine une menace préparée.", false},
                {"pinpoint_barrage", "Tir de précision mortel", TechniqueProgressionRules::classTechniqueUnlockLevel("pinpoint_barrage"), 5, "Palier éveillé/haut niveau : tir perforant + vulnérabilité + entrave.", true}
            };
            pack.evolutionSummary = "Évolution tireur : forte précision, critiques fiables et Tir de précision mortel.";
            pack.evolvedHpBonus = 75;
            pack.evolvedMinDamageBonus = 4;
            pack.evolvedMaxDamageBonus = 10;
            pack.evolvedCritBonus = 16;
            pack.evolvedHealPotionBonus = 0;
            pack.evolvedDamagePotionBonus = 1;
            break;

        case ClassArchetype::ArcaneElementalist:
            pack.packName = "Pack Arcanes & Canalisation";
            pack.tacticalSummary = "Haute puissance magique, contrôle élémentaire et surcharge maîtrisée au fil des paliers.";
            pack.identitySkillId = "arcane_impulse";
            pack.identitySkillName = "Élan arcanique";
            pack.identityIsActive = true;
            pack.identitySummary = "Stabilise la canalisation et amplifie les réactions élémentaires de la voie choisie.";
            pack.techniques = {
                {"arcane_mark", "Marque arcanique", TechniqueProgressionRules::classTechniqueUnlockLevel("arcane_mark"), 3, "Ouvre une vulnérabilité arcanique et prépare un statut élémentaire.", false},
                {"arcane_binding", "Entrave arcanique", TechniqueProgressionRules::classTechniqueUnlockLevel("arcane_binding"), 4, "Freine et affaiblit la cible à distance.", false},
                {"elemental_ward", "Voile élémentaire", TechniqueProgressionRules::classTechniqueUnlockLevel("elemental_ward"), 4, "Protection magique + contre-effet élémentaire.", false},
                {"controlled_overload", "Surcharge contrôlée", TechniqueProgressionRules::classTechniqueUnlockLevel("controlled_overload"), 5, "Explosion arcanique puissante avec gestion de coût.", false},
                {"resistance_rift", "Faille de résistance", TechniqueProgressionRules::classTechniqueUnlockLevel("resistance_rift"), 5, "Palier avancé/éveillé : brise les résistances et expose la cible.", true}
            };
            pack.evolutionSummary = "Évolution arcanique : gros plafond de dégâts/critique magiques, +1 potion dégâts et affinité renforcée.";
            pack.evolvedHpBonus = 70;
            pack.evolvedMinDamageBonus = 4;
            pack.evolvedMaxDamageBonus = 11;
            pack.evolvedCritBonus = 18;
            pack.evolvedHealPotionBonus = 0;
            pack.evolvedDamagePotionBonus = 1;
            break;

        case ClassArchetype::SummonerCaller:
            pack.packName = "Pack Appel & Pactes";
            pack.tacticalSummary = "Pression de groupe, liens d'invocation/familiers et usure continue des cibles.";
            pack.identitySkillId = "caller_bond";
            pack.identitySkillName = "Lien d'appel";
            pack.identityIsActive = false;
            pack.identitySummary = "Renforce la cohésion entre le lanceur, ses invocations et ses pactes.";
            pack.techniques = {
                {"spectral_order", "Ordre spectral", TechniqueProgressionRules::classTechniqueUnlockLevel("spectral_order"), 3, "Appui d'appel froid/empoisonné + garde légère.", false},
                {"pack_shadow_link", "Lien de meute / ombre", TechniqueProgressionRules::classTechniqueUnlockLevel("pack_shadow_link"), 4, "Pression combinée + saignement/statut + posture.", false},
                {"sovereign_pact", "Pacte souverain", TechniqueProgressionRules::classTechniqueUnlockLevel("sovereign_pact"), 5, "Palier éveillé/haut niveau : double statut d'appel + garde solide + frappe amplifiée.", true}
            };
            pack.evolutionSummary = "Évolution invocateur : meilleure survie du lanceur, pression de pacte accrue et Pacte souverain.";
            pack.evolvedHpBonus = 85;
            pack.evolvedMinDamageBonus = 3;
            pack.evolvedMaxDamageBonus = 9;
            pack.evolvedCritBonus = 14;
            pack.evolvedHealPotionBonus = 1;
            pack.evolvedDamagePotionBonus = 1;
            break;

        case ClassArchetype::SacredSupport:
            pack.packName = "Pack Foi & Sanctuaire";
            pack.tacticalSummary = "Soins fiables, purification des altérations et tenue sacrée face aux ennemis dangereux.";
            pack.identitySkillId = "sanctuary_vow";
            pack.identitySkillName = "Vœu du sanctuaire";
            pack.identityIsActive = false;
            pack.identitySummary = "Renforce la survie, la résistance mentale et l'efficacité des prières.";
            pack.techniques = {
                {"survival_oath", "Serment de survie", TechniqueProgressionRules::classTechniqueUnlockLevel("survival_oath"), 3, "Soin personnel + posture de garde.", false},
                {"purifying_prayer", "Prière purificatrice", TechniqueProgressionRules::classTechniqueUnlockLevel("purifying_prayer"), 5, "Soin plus fort + purification des altérations.", false},
                {"radiant_bastion", "Jugement lumineux", TechniqueProgressionRules::classTechniqueUnlockLevel("radiant_bastion"), 5, "Palier éveillé/haut niveau : soin + purification + riposte sacrée.", true}
            };
            pack.evolutionSummary = "Évolution sacrée : grosse tenue en PV, +2 potions de soin et Jugement lumineux.";
            pack.evolvedHpBonus = 110;
            pack.evolvedMinDamageBonus = 3;
            pack.evolvedMaxDamageBonus = 8;
            pack.evolvedCritBonus = 11;
            pack.evolvedHealPotionBonus = 2;
            pack.evolvedDamagePotionBonus = 0;
            break;

        case ClassArchetype::FieldTacticianSupport:
            pack.packName = "Pack Soutien & Cadence";
            pack.tacticalSummary = "Triage de terrain, lecture des failles, moral et affaiblissement constant des menaces.";
            pack.identitySkillId = "tactical_cadence";
            pack.identitySkillName = "Cadence de soutien";
            pack.identityIsActive = false;
            pack.identitySummary = "Améliore l'endurance en combat long et la fiabilité des soins/lectures.";
            pack.techniques = {
                {"field_triage", "Soutien de terrain", TechniqueProgressionRules::classTechniqueUnlockLevel("field_triage"), 3, "Soin mesuré + affaiblissement de la cible.", false},
                {"cadence_disruption", "Cadence de rupture", TechniqueProgressionRules::classTechniqueUnlockLevel("cadence_disruption"), 4, "Soin léger + vulnérabilité adverse + garde.", false},
                {"grand_orchestration", "Direction d'ensemble", TechniqueProgressionRules::classTechniqueUnlockLevel("grand_orchestration"), 5, "Palier éveillé/haut niveau : soin + purification + affaiblissement + élan offensif.", true}
            };
            pack.evolutionSummary = "Évolution tacticien : survie et réserves de soin renforcées + Direction d'ensemble.";
            pack.evolvedHpBonus = 95;
            pack.evolvedMinDamageBonus = 2;
            pack.evolvedMaxDamageBonus = 7;
            pack.evolvedCritBonus = 12;
            pack.evolvedHealPotionBonus = 2;
            pack.evolvedDamagePotionBonus = 0;
            break;

        case ClassArchetype::SpellbladeHybrid:
            pack.packName = "Pack Lame & Résonance";
            pack.tacticalSummary = "Enchaîne arme réelle et infusion élémentaire/spirituelle pour s'adapter à chaque combat.";
            pack.identitySkillId = "runic_resonance";
            pack.identitySkillName = "Résonance hybride";
            pack.identityIsActive = true;
            pack.identitySummary = "Relie les coups d'arme aux effets élémentaires et aux sceaux défensifs.";
            pack.techniques = {
                {"infused_strike", "Frappe infusée", TechniqueProgressionRules::classTechniqueUnlockLevel("infused_strike"), 3, "Coup d'arme infusé de l'élément propre à la classe.", false},
                {"hybrid_seal_break", "Brise-sceau hybride", TechniqueProgressionRules::classTechniqueUnlockLevel("hybrid_seal_break"), 4, "Dégâts hybrides + vulnérabilité + protection élémentaire.", false},
                {"arcane_blade_convergence", "Convergence lame-arcane", TechniqueProgressionRules::classTechniqueUnlockLevel("arcane_blade_convergence"), 5, "Palier éveillé/haut niveau : choc hybride majeur + double effet + garde.", true}
            };
            pack.evolutionSummary = "Évolution hybride : progression conjointe PV + dégâts + critique + Convergence lame-arcane.";
            pack.evolvedHpBonus = 90;
            pack.evolvedMinDamageBonus = 4;
            pack.evolvedMaxDamageBonus = 10;
            pack.evolvedCritBonus = 16;
            pack.evolvedHealPotionBonus = 1;
            pack.evolvedDamagePotionBonus = 1;
            break;

        case ClassArchetype::AlchemistArtificer:
            pack.packName = "Pack Alchimie & Gadgets";
            pack.tacticalSummary = "Fioles tactiques, poudres de fragilisation et explosifs contrôlés qui renversent un duel.";
            if (containsAny(n, {"alchim", "herboriste"}))
            {
                pack.identitySkillId = "careful_dosage";
                pack.identitySkillName = "Dosage prudent";
                pack.identityIsActive = false;
                pack.identitySummary = "Optimise les fioles, remèdes et mélanges sans gaspiller les charges.";
            }
            else
            {
                pack.identitySkillId = "prepared_volley";
                pack.identitySkillName = "Salve préparée";
                pack.identityIsActive = true;
                pack.identitySummary = "Prépare des gadgets et charges de précision pour ouvrir le combat.";
            }
            pack.techniques = {
                {"improvised_mix", "Mélange improvisé", TechniqueProgressionRules::classTechniqueUnlockLevel("improvised_mix"), 3, "Effet chimique/gadget rapide sur la cible.", false},
                {"tactical_vial", "Fiole tactique", TechniqueProgressionRules::classTechniqueUnlockLevel("tactical_vial"), 4, "Choix ciblé entre brûlure, poison ou givre.", false},
                {"fragility_powder", "Poudre de fragilisation", TechniqueProgressionRules::classTechniqueUnlockLevel("fragility_powder"), 5, "Ouvre une vulnérabilité lourde sur la cible.", false},
                {"masterwork_catalyst", "Catalyseur de maître", TechniqueProgressionRules::classTechniqueUnlockLevel("masterwork_catalyst"), 5, "Palier éveillé/haut niveau : double réaction élémentaire + vulnérabilité.", true}
            };
            pack.evolutionSummary = "Évolution ingénierie/alchimie : réserves de potions augmentées + Catalyseur de maître.";
            pack.evolvedHpBonus = 80;
            pack.evolvedMinDamageBonus = 3;
            pack.evolvedMaxDamageBonus = 9;
            pack.evolvedCritBonus = 14;
            pack.evolvedHealPotionBonus = 1;
            pack.evolvedDamagePotionBonus = 2;
            break;

        case ClassArchetype::GuildArtisan:
            pack.packName = "Pack Atelier & Logistique";
            pack.tacticalSummary = "Entretien d'équipement, coups techniques d'atelier, renforts de terrain et endurance de campagne.";
            pack.identitySkillId = "sure_hand";
            pack.identitySkillName = "Main sûre";
            pack.identityIsActive = false;
            pack.identitySummary = "Préserve le matériel et rend chaque préparation d'atelier plus rentable.";
            pack.techniques = {
                {"workshop_strike", "Coup d'atelier", TechniqueProgressionRules::classTechniqueUnlockLevel("workshop_strike"), 3, "Frappe technique qui affaiblit la garde ennemie.", false},
                {"field_reinforcement", "Renfort de terrain", TechniqueProgressionRules::classTechniqueUnlockLevel("field_reinforcement"), 4, "Posture défensive + petit soin/ration + vulnérabilité cible.", false},
                {"masterwork_maneuver", "Chef-d'œuvre tactique", TechniqueProgressionRules::classTechniqueUnlockLevel("masterwork_maneuver"), 5, "Palier éveillé/haut niveau : impact lourd + affaiblissement + garde renforcée.", true}
            };
            pack.evolutionSummary = "Évolution maître artisan : bonne survie, utilité accrue et Chef-d'œuvre tactique.";
            pack.evolvedHpBonus = 95;
            pack.evolvedMinDamageBonus = 3;
            pack.evolvedMaxDamageBonus = 8;
            pack.evolvedCritBonus = 13;
            pack.evolvedHealPotionBonus = 1;
            pack.evolvedDamagePotionBonus = 1;
            break;
    }

    return pack;
}

std::string ClassPowerPackSystem::buildCompactSummary(const std::string& className)
{
    const ClassPowerPack pack = getPackForClass(className);
    std::string summary = pack.packName + " | Identité : " + pack.identitySkillName
        + " (" + std::string(pack.identityIsActive ? "actif" : "passif") + ")";
    if (!pack.techniques.empty())
    {
        summary += " | Base : " + pack.techniques.front().name
            + " (Niv. " + std::to_string(pack.techniques.front().unlockLevel) + ")";
    }
    summary += " | Évolution : " + pack.evolvedClassName;
    return summary;
}

std::vector<std::string> ClassPowerPackSystem::buildInspectionLines(const std::string& className)
{
    const ClassPowerPack pack = getPackForClass(className);
    const int identityLevel = TechniqueProgressionRules::classIdentityUnlockLevel(className);

    std::vector<std::string> lines;
    lines.push_back("Pack de pouvoirs : " + pack.packName + " — " + pack.tacticalSummary);
    lines.push_back(
        "Pouvoir identitaire (Niv. " + std::to_string(identityLevel) + ") : "
        + pack.identitySkillName + " [" + std::string(pack.identityIsActive ? "Actif" : "Passif") + "] — "
        + pack.identitySummary
    );

    if (pack.elementalFlavor != "none")
    {
        std::string flavorLabel = pack.elementalFlavor;
        if (pack.elementalFlavor == "fire") flavorLabel = "Feu / Brûlure";
        else if (pack.elementalFlavor == "frost") flavorLabel = "Givre / Ralentissement";
        else if (pack.elementalFlavor == "shock") flavorLabel = "Choc / Interruption";
        else if (pack.elementalFlavor == "poison") flavorLabel = "Poison / Usure";
        else if (pack.elementalFlavor == "bleed") flavorLabel = "Saignement / Exécution";
        else if (pack.elementalFlavor == "light") flavorLabel = "Lumière / Purification";
        lines.push_back("Signature élémentaire / statut : " + flavorLabel + ".");
    }

    lines.push_back("Progression des techniques de classe :");
    for (const ClassPowerTechniqueInfo& technique : pack.techniques)
    {
        std::string tag = technique.evolutionTier ? " [Palier avancé / Évolution]" : "";
        lines.push_back(
            "  - Niv. " + std::to_string(technique.unlockLevel) + " : " + technique.name
            + " (recharge " + std::to_string(technique.cooldownTurns) + " tours)" + tag
            + " — " + technique.summary
        );
    }

    lines.push_back(
        "Évolution future : " + pack.evolvedClassName
        + " (+" + std::to_string(pack.evolvedHpBonus) + " PV, +"
        + std::to_string(pack.evolvedMinDamageBonus) + "/+" + std::to_string(pack.evolvedMaxDamageBonus)
        + " dégâts, +" + std::to_string(pack.evolvedCritBonus) + " critique)."
    );
    lines.push_back("  > " + pack.evolutionSummary);
    return lines;
}
