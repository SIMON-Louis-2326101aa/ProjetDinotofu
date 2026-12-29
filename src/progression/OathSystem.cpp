// EN: OathSystem.cpp implements church oath incompatibilities, spiritual tensions, bounded gameplay modifiers, and oath-specific breaking rules.
// FR: OathSystem.cpp implémente les incompatibilités de serments d'église, les tensions spirituelles, les modificateurs bornés de gameplay et les prix de rupture propres à chaque serment.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#include "progression/OathSystem.hpp"

#include "combat/system/CombatClassSystem.hpp"
#include "core/CanonicalJournalUtils.hpp"
#include "economy/Money.hpp"
#include "entity/Player.hpp"
#include "item/equipment/EquipmentWeightRules.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
    std::string breakFamilyLabel(OathBreakFamily family)
    {
        switch (family)
        {
            case OathBreakFamily::ThermalPenance:
                return "Pénitence thermique";
            case OathBreakFamily::RoadOffering:
                return "Offrande de route";
            case OathBreakFamily::PublicConfession:
                return "Aveu public paroissial";
            case OathBreakFamily::WitnessTribute:
            default:
                return "Tribut de témoin";
        }
    }

    std::string breakConsequenceSummary(const OathDefinition& def)
    {
        switch (def.breakFamily)
        {
            case OathBreakFamily::ThermalPenance:
                return "Pénitence thermique légère (2 jours, retirable à l'église) + trace durable de rupture.";
            case OathBreakFamily::RoadOffering:
                return "Don aux relais/voyageurs + note de route rompue au registre.";
            case OathBreakFamily::PublicConfession:
                return "Aveu public au registre paroissial : baisse modérée de réputation locale (-"
                    + std::to_string(def.localReputationPenalty) + ") + avertissement local + trace de rupture.";
            case OathBreakFamily::WitnessTribute:
            default:
                return "Acte de témoin gravé durablement au registre noir + fragilisation spirituelle + trace de rupture.";
        }
    }

    bool vectorContains(const std::vector<std::string>& items, const std::string& target)
    {
        return std::find(items.begin(), items.end(), target) != items.end();
    }

    int canonicalCategoryKeyTotal(const Player& player, const std::string& category, const std::string& key)
    {
        return std::max(0, CanonicalJournalUtils::recordCount(player, category, key));
    }

    bool isWearingHeavyArmor(const Player& player)
    {
        if (!player.hasEquippedArmor())
        {
            return false;
        }
        const Armor armor = player.getEquippedArmor();
        if (armor.isBroken())
        {
            return false;
        }
        return EquipmentWeightRules::getArmorWeightClass(armor) == EquipmentWeightClass::Heavy;
    }
}

const std::vector<OathDefinition>& OathSystem::allOaths()
{
    static const std::vector<OathDefinition> catalog = {
        {
            "church_oath_shield",
            "Serment du Bouclier",
            "Réduit les dégâts physiques reçus (-5%) et peut fermer une attaque en garde courte sous 70% PV.",
            "Ralentit la fuite (-4%) et bloque le Serment du Sang tant qu'il est actif.",
            OathBreakFamily::PublicConfession,
            48,
            "",
            "",
            0,
            0,
            8,
            {"church_oath_blood"},
            {}
        },
        {
            "church_oath_blood",
            "Serment du Sang",
            "Renforce l'impact offensif sous 55% PV quand la douleur paie l'élan.",
            "Augmente les dégâts reçus (+6%), réduit les soins par potion (-12%) et bloque le Serment du Bouclier.",
            OathBreakFamily::WitnessTribute,
            58,
            "",
            "",
            0,
            0,
            0,
            {"church_oath_shield"},
            {"church_oath_guarded_flame"}
        },
        {
            "church_oath_hunter",
            "Serment du Chasseur",
            "Ajoute un léger bonus offensif contre les créatures observées sur la durée.",
            "Exige des preuves réelles de piste et un tribut de témoin plus lourd en cas de rupture.",
            OathBreakFamily::WitnessTribute,
            52,
            "",
            "",
            0,
            0,
            0,
            {},
            {}
        },
        {
            "church_oath_king",
            "Serment du Roi",
            "Renforce la présence offensive et la coordination de meneur avec les alliés.",
            "Ralentit la fuite (-4%), entre en tension avec Ombres franches et expose la réputation locale en cas de rupture.",
            OathBreakFamily::PublicConfession,
            52,
            "",
            "",
            0,
            0,
            8,
            {},
            {"church_oath_shadow"}
        },
        {
            "church_oath_guarded_flame",
            "Serment de la Flamme gardée",
            "Réduit les dégâts magiques/élémentaires (-8%), soutient les potions de soin (+6%) et peut brûler brièvement.",
            "Entre en tension avec le Serment du Sang ; sa rupture inflige une pénitence thermique courte de 2 jours.",
            OathBreakFamily::ThermalPenance,
            54,
            "sanctuary_candle",
            "Cierge de veille",
            2,
            24,
            0,
            {},
            {"church_oath_blood"}
        },
        {
            "church_oath_shadow",
            "Serment des Ombres franches",
            "Facilite la fuite (+7%, réduit à +2% en armure lourde) et peut infliger une coupure discrète.",
            "Entre en tension avec Silence et Serment du Roi ; la rupture exige un aveu public paroissial.",
            OathBreakFamily::PublicConfession,
            46,
            "",
            "",
            0,
            0,
            6,
            {},
            {"church_oath_silence", "church_oath_king"}
        },
        {
            "church_oath_pilgrim",
            "Serment du Pèlerin",
            "Réduit la taxe de voyage entre villes (-8%) et facilite le décrochage en combat (+5% fuite).",
            "Demande une offrande de route (ration ou pièces) aux voyageurs si tu romps le contrat.",
            OathBreakFamily::RoadOffering,
            38,
            "survival_ration",
            "Ration de survie",
            1,
            16,
            0,
            {},
            {}
        },
        {
            "church_oath_memory",
            "Serment de Mémoire",
            "Ancrage narratif qui stabilise Héritage, Rivaux et Destin instable sans bonus gratuit.",
            "Rompre la mémoire laisse un acte durable et coûte un tribut de témoin élevé.",
            OathBreakFamily::WitnessTribute,
            54,
            "",
            "",
            0,
            0,
            0,
            {},
            {}
        },
        {
            "church_oath_silence",
            "Serment du Silence",
            "Réduit les dégâts magiques/mentaux (-6%) et stabilise les frappes contre illusions et provocations.",
            "Entre en tension avec Ombres franches et Destin instable ; rupture publique au registre.",
            OathBreakFamily::PublicConfession,
            48,
            "",
            "",
            0,
            0,
            6,
            {},
            {"church_oath_shadow", "church_oath_unstable_fate"}
        },
        {
            "church_oath_open_sky",
            "Serment du Ciel ouvert",
            "Aide à répondre aux cibles en Vol même avec une arme courte, sans annuler le besoin d'allonge.",
            "Rupture soumise à une offrande de route aux relais de passage.",
            OathBreakFamily::RoadOffering,
            40,
            "survival_ration",
            "Ration de survie",
            1,
            18,
            0,
            {},
            {}
        },
        {
            "church_oath_roots",
            "Serment des Racines",
            "Réduit les dégâts physiques (-4%), aide à arracher les entraves et appuie les coups sur cible entravée.",
            "Rupture soumise à une offrande de route aux relais et chemins traversés.",
            OathBreakFamily::RoadOffering,
            40,
            "survival_ration",
            "Ration de survie",
            1,
            18,
            0,
            {},
            {}
        },
        {
            "church_oath_broken_mirror",
            "Serment du Miroir brisé",
            "Réduit les dégâts magiques (-5%) et diminue le risque de frapper une illusion.",
            "Tribut de témoin ou poussière arcanique exigé en cas de rupture.",
            OathBreakFamily::WitnessTribute,
            52,
            "arcane_dust",
            "Poussière arcanique",
            1,
            28,
            0,
            {},
            {}
        },
        {
            "church_oath_witness",
            "Serment du Témoin",
            "Renforce légèrement les contre-lectures et coups portés sur une faille déjà observée.",
            "Rupture gravée au registre noir comme parole retirée devant témoin.",
            OathBreakFamily::WitnessTribute,
            50,
            "",
            "",
            0,
            0,
            0,
            {},
            {}
        },
        {
            "church_oath_scars",
            "Serment des Cicatrices",
            "Sous 50% PV : réduit les dégâts reçus (-4%) et stabilise mieux les soins d'urgence (+5% sous 40% PV).",
            "Ne s'active qu'une fois réellement blessé ; rupture coûteuse en tribut de témoin.",
            OathBreakFamily::WitnessTribute,
            54,
            "",
            "",
            0,
            0,
            0,
            {},
            {}
        },
        {
            "church_oath_legacy",
            "Serment de l'Héritage",
            "Donne du poids aux objets marqués, tombes et traces transmises quand la mémoire existe.",
            "Reste fragile sans le Serment de Mémoire ; tribut de témoin élevé à la rupture.",
            OathBreakFamily::WitnessTribute,
            60,
            "",
            "",
            0,
            0,
            0,
            {},
            {}
        },
        {
            "church_oath_bound_forge",
            "Serment de la Forge liée",
            "Renforce légèrement une arme cohérente avec ta classe et nourrit la mémoire d'objet.",
            "Exige d'entretenir son arme ; rupture payée en pièces ou fragments de métal rouillé.",
            OathBreakFamily::WitnessTribute,
            48,
            "rusted_metal_fragment",
            "Fragment de métal rouillé",
            2,
            24,
            0,
            {},
            {}
        },
        {
            "church_oath_bonds",
            "Serment des Liens",
            "Soutient les actions de groupe, la coordination alliée et les techniques combinées.",
            "Rupture soumise à un aveu public paroissial qui affecte la réputation locale.",
            OathBreakFamily::PublicConfession,
            50,
            "",
            "",
            0,
            0,
            7,
            {},
            {}
        },
        {
            "church_oath_rivals",
            "Serment des Rivaux",
            "Marque plus nettement les adversaires qui survivent à une fuite ou une faille vécue.",
            "Fragile sans Témoin ni Mémoire ; rupture inscrite au registre noir.",
            OathBreakFamily::WitnessTribute,
            52,
            "",
            "",
            0,
            0,
            0,
            {},
            {}
        },
        {
            "church_oath_unstable_fate",
            "Serment du Destin instable",
            "Fait osciller rarement un impact ou une garde courte lorsqu'une vraie trace existe.",
            "Entre en tension avec le Serment du Silence ; rupture coûteuse en tribut ou poussière arcanique.",
            OathBreakFamily::WitnessTribute,
            56,
            "arcane_dust",
            "Poussière arcanique",
            1,
            30,
            0,
            {},
            {"church_oath_silence"}
        }
    };
    return catalog;
}

const OathDefinition* OathSystem::findById(const std::string& oathId)
{
    for (const OathDefinition& def : allOaths())
    {
        if (def.id == oathId)
        {
            return &def;
        }
    }
    return nullptr;
}

std::vector<std::string> OathSystem::activeOathIds(const Player& player)
{
    std::vector<std::string> active;
    for (const OathDefinition& def : allOaths())
    {
        if (player.hasPassiveSkill(def.id))
        {
            active.push_back(def.id);
        }
    }
    return active;
}

std::vector<std::string> OathSystem::brokenOathIds(const Player& player)
{
    std::vector<std::string> broken;
    for (const OathDefinition& def : allOaths())
    {
        if (canonicalCategoryKeyTotal(player, "serments_rompus", def.id) > 0)
        {
            broken.push_back(def.id);
        }
    }
    return broken;
}

int OathSystem::activeOathCount(const Player& player)
{
    return static_cast<int>(activeOathIds(player).size());
}

int OathSystem::brokenOathCount(const Player& player)
{
    return static_cast<int>(brokenOathIds(player).size());
}

OathAcceptanceEvaluation OathSystem::evaluateAcceptance(const Player& player, const std::string& oathId)
{
    OathAcceptanceEvaluation eval;
    const OathDefinition* target = findById(oathId);
    if (target == nullptr)
    {
        return eval;
    }

    for (const std::string& incompatibleId : target->hardIncompatibleIds)
    {
        if (player.hasPassiveSkill(incompatibleId))
        {
            eval.allowed = false;
            eval.hardBlockedByIds.push_back(incompatibleId);
            const OathDefinition* blocker = findById(incompatibleId);
            const std::string blockerName = blocker != nullptr ? blocker->name : incompatibleId;
            eval.lines.push_back(
                "Incompatibilité directe : " + target->name + " ne peut pas être gravé tant que "
                + blockerName + " reste actif."
            );
            eval.lines.push_back(
                "L'un demande d'exposer son corps et ses soins pour l'élan ; l'autre exige de tenir la ligne."
            );
            eval.lines.push_back(
                "Si tu veux changer de voie, tu dois d'abord rompre " + blockerName
                + " proprement au registre de l'église, avec son prix et sa trace."
            );
        }
    }

    if (!eval.allowed)
    {
        return eval;
    }

    for (const std::string& tensionId : target->tensionIds)
    {
        if (player.hasPassiveSkill(tensionId))
        {
            eval.hasTension = true;
            eval.tensionWithIds.push_back(tensionId);
            const OathDefinition* other = findById(tensionId);
            const std::string otherName = other != nullptr ? other->name : tensionId;
            eval.lines.push_back(
                "Tension spirituelle enregistrée : " + target->name + " tiraille contre " + otherName
                + " (atténuation légère des protections de serment tant que les deux cohabitent)."
            );
        }
    }

    if (oathId == "church_oath_legacy" && !player.hasPassiveSkill("church_oath_memory"))
    {
        eval.hasTension = true;
        eval.lines.push_back(
            "Contrat fragilisé : le Serment de l'Héritage sans le Serment de Mémoire reste tendu tant qu'aucune mémoire portée ne l'ancre."
        );
    }

    if (oathId == "church_oath_rivals"
        && !player.hasPassiveSkill("church_oath_memory")
        && !player.hasPassiveSkill("church_oath_witness"))
    {
        eval.hasTension = true;
        eval.lines.push_back(
            "Contrat fragilisé : le Serment des Rivaux sans Mémoire ni Témoin risque de glisser vers une rancune privée."
        );
    }

    if (activeOathCount(player) >= 4)
    {
        eval.hasTension = true;
        eval.lines.push_back(
            "Surcharge de promesses : porter plus de quatre serments actifs crée une tension spirituelle qui réduit légèrement leurs protections."
        );
    }

    return eval;
}

int OathSystem::activeSpiritualTensionCount(const Player& player)
{
    int tensions = 0;
    const std::vector<std::string> active = activeOathIds(player);

    // Count each unordered tension pair once.
    for (std::size_t i = 0; i < active.size(); ++i)
    {
        const OathDefinition* def = findById(active[i]);
        if (def == nullptr)
        {
            continue;
        }
        for (std::size_t j = i + 1; j < active.size(); ++j)
        {
            if (vectorContains(def->tensionIds, active[j]))
            {
                ++tensions;
            }
        }
    }

    if (vectorContains(active, "church_oath_legacy") && !vectorContains(active, "church_oath_memory"))
    {
        ++tensions;
    }

    if (vectorContains(active, "church_oath_rivals")
        && !vectorContains(active, "church_oath_memory")
        && !vectorContains(active, "church_oath_witness"))
    {
        ++tensions;
    }

    if (static_cast<int>(active.size()) >= 5)
    {
        tensions += static_cast<int>(active.size()) - 4;
    }

    return tensions;
}

std::vector<std::string> OathSystem::activeTensionLines(const Player& player)
{
    std::vector<std::string> lines;
    const std::vector<std::string> active = activeOathIds(player);

    for (std::size_t i = 0; i < active.size(); ++i)
    {
        const OathDefinition* left = findById(active[i]);
        if (left == nullptr)
        {
            continue;
        }
        for (std::size_t j = i + 1; j < active.size(); ++j)
        {
            if (vectorContains(left->tensionIds, active[j]))
            {
                const OathDefinition* right = findById(active[j]);
                const std::string rightName = right != nullptr ? right->name : active[j];
                lines.push_back("Tension active : " + left->name + " <-> " + rightName + ".");
            }
        }
    }

    if (vectorContains(active, "church_oath_legacy") && !vectorContains(active, "church_oath_memory"))
    {
        lines.push_back("Tension active : Serment de l'Héritage porté sans Serment de Mémoire.");
    }
    if (vectorContains(active, "church_oath_rivals")
        && !vectorContains(active, "church_oath_memory")
        && !vectorContains(active, "church_oath_witness"))
    {
        lines.push_back("Tension active : Serment des Rivaux porté sans Mémoire ni Témoin.");
    }
    if (static_cast<int>(active.size()) >= 5)
    {
        lines.push_back(
            "Surcharge : " + std::to_string(active.size())
            + " serments actifs simultanément créent une fatigue spirituelle (-2% de protection de serment par excédent)."
        );
    }

    return lines;
}

std::vector<std::string> OathSystem::buildActiveOathStatusLines(const Player& player)
{
    std::vector<std::string> lines;
    const std::vector<std::string> active = activeOathIds(player);
    const std::vector<std::string> broken = brokenOathIds(player);

    lines.push_back(
        "Serments actifs : " + std::to_string(active.size())
        + " | Serments rompus au registre : " + std::to_string(broken.size()) + "."
    );

    if (active.empty())
    {
        lines.push_back("Aucun serment d'église actif pour le moment.");
    }
    else
    {
        for (const std::string& oathId : active)
        {
            const OathDefinition* def = findById(oathId);
            if (def == nullptr)
            {
                continue;
            }
            lines.push_back("- " + def->name + " : " + def->shortEffect);
            lines.push_back("  Contrepartie : " + def->tradeoff);
        }
    }

    const std::vector<std::string> tensions = activeTensionLines(player);
    if (tensions.empty())
    {
        lines.push_back("Cohérence spirituelle : aucune tension active entre tes serments.");
    }
    else
    {
        lines.push_back("Tensions spirituelles actives (" + std::to_string(tensions.size()) + ") :");
        for (const std::string& tensionLine : tensions)
        {
            lines.push_back("- " + tensionLine);
        }
    }

    if (!broken.empty())
    {
        std::string brokenList;
        for (std::size_t i = 0; i < broken.size(); ++i)
        {
            const OathDefinition* def = findById(broken[i]);
            if (i > 0)
            {
                brokenList += ", ";
            }
            brokenList += def != nullptr ? def->name : broken[i];
        }
        lines.push_back("Registre noir (rompus) : " + brokenList + ".");
    }

    return lines;
}

std::string OathSystem::menuStatusBadge(const Player& player, const std::string& oathId)
{
    if (player.hasPassiveSkill(oathId))
    {
        return " [actif]";
    }
    if (player.isPassiveSkillUnlocked(oathId))
    {
        return " [rompu]";
    }
    const OathAcceptanceEvaluation eval = evaluateAcceptance(player, oathId);
    if (!eval.allowed)
    {
        return " [incompatible]";
    }
    if (eval.hasTension)
    {
        return " [tension]";
    }
    return "";
}

bool OathSystem::hasLocalPublicOathBreak(const Player& player)
{
    const std::string& cityId = player.getCurrentCityId();
    for (const PlayerJournalRecord& record : player.getCanonicalJournalRecords())
    {
        if (record.category == "reputation_locale_negative"
            && record.locationId == cityId
            && record.key.rfind("oath_break_public:", 0) == 0
            && record.count > 0)
        {
            return true;
        }
    }
    return false;
}

int OathSystem::boundForgeRepairDiscountPercent(
    const Player& player,
    WeaponType weaponType,
    const std::string& weaponName
)
{
    if (!player.hasPassiveSkill("church_oath_bound_forge"))
    {
        return 0;
    }
    if (!CombatClassSystem::hasWeaponAffinity(player, weaponType, weaponName))
    {
        return 0;
    }
    return 5;
}

OathBreakRequirement OathSystem::breakRequirementFor(const std::string& oathId)
{
    OathBreakRequirement req;
    const OathDefinition* def = findById(oathId);
    if (def == nullptr)
    {
        req.oathId = oathId;
        req.oathName = oathId;
        req.familyLabel = breakFamilyLabel(req.family);
        req.consequenceSummary = "Trace durable au registre noir.";
        return req;
    }

    req.oathId = def->id;
    req.oathName = def->name;
    req.family = def->breakFamily;
    req.familyLabel = breakFamilyLabel(def->breakFamily);
    req.baseGoldCost = def->breakGoldCost;
    req.alternateMaterialId = def->alternateMaterialId;
    req.alternateMaterialLabel = def->alternateMaterialLabel;
    req.alternateMaterialCount = def->alternateMaterialCount;
    req.reducedGoldWithMaterial = def->reducedGoldWithMaterial;
    req.localReputationPenalty = def->localReputationPenalty;
    req.consequenceSummary = breakConsequenceSummary(*def);
    return req;
}

std::string OathSystem::describeBreakCost(const std::string& oathId)
{
    const OathBreakRequirement req = breakRequirementFor(oathId);
    std::string text = req.familyLabel + " — " + Money::formatEconomyUnits(req.baseGoldCost)
        + " ou Sceau de cire sanctuaire x1";
    if (!req.alternateMaterialId.empty() && req.alternateMaterialCount > 0)
    {
        text += " (ou " + req.alternateMaterialLabel + " x" + std::to_string(req.alternateMaterialCount)
            + " + " + Money::formatEconomyUnits(req.reducedGoldWithMaterial) + ")";
    }
    text += ". " + req.consequenceSummary;
    return text;
}

void OathSystem::applyOathBreakConsequences(
    Player& player,
    const std::string& oathId,
    bool suppliedAlternateMaterial,
    std::vector<std::string>& outLines
)
{
    const OathBreakRequirement req = breakRequirementFor(oathId);

    player.unlockPassiveSkill("church_oath_broken_trace", "Trace de serment rompu", true);
    player.recordCanonicalEvent("serments_rompus", req.oathId, req.oathName, 1);
    if (activeOathCount(player) >= 1)
    {
        player.grantTitle("Deux serments, un choix");
    }
    if (req.family == OathBreakFamily::WitnessTribute)
    {
        player.grantTitle("Encre indélébile");
    }
    player.recordCanonicalEvent("serments_fragilises", "rupture:" + req.oathId, "Rupture de " + req.oathName, 1);
    player.recordHistoricalEvent("oath_broken", req.oathId, "Rupture de " + req.oathName + " (" + req.familyLabel + ")", false);
    player.recordCanonicalEvent("eglise", "rupture_serment", "Le joueur a rompu un serment d'église", 1);

    outLines.push_back("Contrat rompu : " + req.oathName + " (" + req.familyLabel + ").");
    outLines.push_back("Effet : le contrat cesse d'agir immédiatement et ne peut pas être réactivé depuis le loadout passif.");

    if (req.family == OathBreakFamily::ThermalPenance)
    {
        PlayerCurse penance;
        penance.id = "oath_break_thermal_penance";
        penance.name = "Pénitence de cendre froide";
        penance.severity = "légère";
        penance.origin = "Rupture du " + req.oathName;
        penance.description = "Une brûlure sèche et froide rappelle la flamme abandonnée ; fatigue légèrement la tenue pendant deux jours.";
        penance.removalHint = "Se dissipe après 2 jours ou par un soin/rite d'église.";
        penance.symptomCategories = "health,defense";
        penance.discoveredSymptomCategories = "health,defense";
        penance.diagnosisLevel = 2;
        penance.appliedAtDay = player.getWorldDaysElapsed();
        penance.expiresAtDay = player.getWorldDaysElapsed() + 2;
        penance.exorcismRequiredVisits = 1;
        penance.removableByChurch = true;
        player.addOrRefreshCurse(penance);
        outLines.push_back("Prix thermique : Pénitence de cendre froide appliquée pour 2 jours (légère, retirable à l'église).");
    }
    else if (req.family == OathBreakFamily::RoadOffering)
    {
        player.recordCanonicalEvent("eglise", "offrande_route_rupture", "Offrande laissée aux relais après rupture d'un serment de route", 1);
        if (suppliedAlternateMaterial)
        {
            outLines.push_back("Prix de route : ton offrande de voyage est déposée pour les relais et caravanes de passage.");
        }
        else
        {
            outLines.push_back("Prix de route : les pièces sont reversées au fonds des relais locaux pour compenser la promesse retirée.");
        }
    }
    else if (req.family == OathBreakFamily::PublicConfession)
    {
        const int penalty = std::max(4, req.localReputationPenalty);
        player.recordCanonicalEvent(
            "reputation_locale_negative",
            "oath_break_public:" + req.oathId,
            "Aveu public de rupture : " + req.oathName,
            penalty
        );
        player.recordCanonicalEvent(
            "avertissements_locaux",
            "oath_break_notice:" + req.oathId,
            "Rupture de serment affichée au registre paroissial",
            1
        );
        outLines.push_back(
            "Prix public : l'aveu est affiché au registre de la ville (réputation locale -"
            + std::to_string(penalty) + " et note locale)."
        );
    }
    else
    {
        player.recordCanonicalEvent("eglise", "tribut_temoin_rupture", "Acte de témoin inscrit pour une rupture de serment", 1);
        outLines.push_back(
            "Prix de témoin : Frère Calixte scelle un acte signé qui restera opposable devant les prêtres, rivaux et héritiers concernés."
        );
    }

    outLines.push_back("Trace : la Trace de serment rompu reste lisible par les prêtres, villes, adversaires et compagnons concernés.");
}

int OathSystem::damageModifierPercent(
    const Player& player,
    DamageNature nature,
    std::vector<std::string>& notes
)
{
    int modifier = 0;

    if (nature == DamageNature::Physical)
    {
        if (player.hasPassiveSkill("church_oath_shield"))
        {
            modifier -= 5;
            notes.push_back("Serment du Bouclier : la garde promise amortit légèrement l'impact physique (-5%).");
        }
        if (player.hasPassiveSkill("church_oath_roots"))
        {
            modifier -= 4;
            notes.push_back("Serment des Racines : tes appuis encaissent mieux le choc au sol (-4%).");
        }
    }
    else if (nature == DamageNature::Magical)
    {
        if (player.hasPassiveSkill("church_oath_guarded_flame"))
        {
            modifier -= 8;
            notes.push_back("Serment de la Flamme gardée : ta chaleur intérieure contient une part de l'assaut magique (-8%).");
        }
        if (player.hasPassiveSkill("church_oath_silence"))
        {
            modifier -= 6;
            notes.push_back("Serment du Silence : le calme réduit l'emprise de la pression magique (-6%).");
        }
        if (player.hasPassiveSkill("church_oath_broken_mirror"))
        {
            modifier -= 5;
            notes.push_back("Serment du Miroir brisé : tu lis mieux les faux angles arcaniques (-5%).");
        }
    }

    if (player.hasPassiveSkill("church_oath_scars")
        && player.getMaxHp() > 0
        && player.getHp() * 100 <= player.getMaxHp() * 50)
    {
        modifier -= 4;
        notes.push_back("Serment des Cicatrices : la blessure déjà encaissée resserre ta tenue (-4%).");
    }

    if (player.hasPassiveSkill("church_oath_blood"))
    {
        modifier += 6;
        notes.push_back("Contrepartie — Serment du Sang : ton engagement offensif t'expose davantage au choc (+6% dégâts reçus).");
    }

    const int tensionCount = activeSpiritualTensionCount(player);
    if (tensionCount > 0 && modifier < 0)
    {
        const int dampening = std::min(-modifier, tensionCount * 2);
        modifier += dampening;
        notes.push_back(
            "Tension de serments : " + std::to_string(tensionCount)
            + " conflit(s) spirituel(s) atténuent légèrement la protection ("
            + std::string("+") + std::to_string(dampening) + "%)."
        );
    }

    return std::clamp(modifier, -18, 12);
}

int OathSystem::escapeModifierPercent(
    const Player& player,
    std::vector<std::string>& notes
)
{
    int modifier = 0;

    if (player.hasPassiveSkill("church_oath_shadow"))
    {
        if (isWearingHeavyArmor(player))
        {
            modifier += 2;
            notes.push_back("Serment des Ombres franches : l'armure lourde gêne l'angle de fuite (+2% seulement).");
        }
        else
        {
            modifier += 7;
            notes.push_back("Serment des Ombres franches : ton pas discret trouve mieux une sortie (+7%).");
        }
    }

    if (player.hasPassiveSkill("church_oath_pilgrim"))
    {
        modifier += 5;
        notes.push_back("Serment du Pèlerin : l'habitude des routes ouvre plus vite une issue (+5%).");
    }

    if (player.hasPassiveSkill("church_oath_shield"))
    {
        modifier -= 4;
        notes.push_back("Contrepartie — Serment du Bouclier : rompre la ligne pèse sur la fuite (-4%).");
    }

    if (player.hasPassiveSkill("church_oath_king"))
    {
        modifier -= 4;
        notes.push_back("Contrepartie — Serment du Roi : assumer ta présence complique le décrochage rapide (-4%).");
    }

    return std::clamp(modifier, -12, 12);
}

int OathSystem::healingPotionModifierPercent(
    const Player& player,
    std::vector<std::string>& notes
)
{
    int modifier = 0;

    if (player.hasPassiveSkill("church_oath_blood"))
    {
        modifier -= 12;
        notes.push_back("Contrepartie — Serment du Sang : la promesse rend les soins par potion moins dociles (-12%).");
    }

    if (player.hasPassiveSkill("church_oath_guarded_flame") && !player.hasPassiveSkill("church_oath_blood"))
    {
        modifier += 6;
        notes.push_back("Serment de la Flamme gardée : une chaleur stable soutient la récupération (+6%).");
    }

    if (player.hasPassiveSkill("church_oath_scars")
        && player.getMaxHp() > 0
        && player.getHp() * 100 <= player.getMaxHp() * 40)
    {
        modifier += 5;
        notes.push_back("Serment des Cicatrices : tu sais stabiliser une plaie ouverte sous pression (+5%).");
    }

    return std::clamp(modifier, -20, 15);
}

int OathSystem::travelTaxModifierPercent(const Player& player)
{
    int modifier = 0;
    if (player.hasPassiveSkill("church_oath_pilgrim"))
    {
        modifier -= 8;
    }
    if (brokenOathCount(player) >= 2)
    {
        modifier += 4;
    }
    return std::clamp(modifier, -12, 10);
}
