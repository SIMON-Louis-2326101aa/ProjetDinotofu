// EN: LivingWorldPulseSystem computes deterministic world progression bulletins aligned with the 10 tiers, player renown, and elapsed days across the 10 cities.
// FR: LivingWorldPulseSystem calcule des bulletins déterministes d'évolution du monde alignés sur les 10 paliers, la renommée du joueur et les jours écoulés entre les 10 villes.

#include "world/LivingWorldPulseSystem.hpp"

#include "economy/shop/DynamicGearAndBlueprintSystem.hpp"
#include "world/City.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace
{
    std::uint32_t pulseHash(const std::string& s)
    {
        std::uint32_t h = 2166136261u;
        for (unsigned char c : s)
        {
            h ^= c;
            h *= 16777619u;
        }
        return h;
    }

    std::string eraTitleForTier(int tier)
    {
        switch (std::clamp(tier, 1, 10))
        {
            case 1: return "Palier I — Apprenti des frontières";
            case 2: return "Palier II — Coureur des routes provinciales";
            case 3: return "Palier III — Nom cité aux comptoirs";
            case 4: return "Palier IV — Vétéran des dix routes";
            case 5: return "Palier V — Figure respectée des guildes";
            case 6: return "Palier VI — Chasseur d'élites reconnu";
            case 7: return "Palier VII — Pilier des citadelles";
            case 8: return "Palier VIII — Champion des dix royaumes";
            case 9: return "Palier IX — Gardien face aux anomalies";
            case 10: default: return "Palier X — Légende vivante du registre";
        }
    }
}

LivingWorldBulletin LivingWorldPulseSystem::bulletinFor(const Player& player)
{
    LivingWorldBulletin out;
    const int level = std::max(1, player.getLevel());
    const int tier = DynamicGearAndBlueprintSystem::tierForPlayerLevel(level);
    const int day = std::max(0, player.getWorldDaysElapsed());
    const int week = day / 7;
    const int bosses = player.getBossesKilled();
    const int contracts = player.getCanonicalJournalCategoryTotal("contrats_proceduraux_total")
        + player.getCanonicalJournalCategoryTotal("commandes_atelier");

    out.worldTier = tier;
    out.eraLabel = eraTitleForTier(tier);

    // Renown perception evolves with the player's actual milestones (not artificial flat monster scaling).
    if (bosses >= 15 || tier >= 8)
    {
        out.renownLine = "Écho du monde : ton nom précède tes pas jusque dans les conseils de citadelle ("
            + std::to_string(bosses) + " boss vaincus, " + std::to_string(contracts) + " missions).";
    }
    else if (bosses >= 3 || tier >= 4)
    {
        out.renownLine = "Écho du monde : les guildes et caravanes commentent tes victoires ("
            + std::to_string(bosses) + " boss, " + std::to_string(contracts) + " missions) et proposent des contrats de palier "
            + DynamicGearAndBlueprintSystem::tierRomanLabel(tier) + ".";
    }
    else if (contracts >= 5 || tier >= 2)
    {
        out.renownLine = "Écho du monde : plusieurs comptoirs commencent à retenir ton visage ; des offres régionales de palier "
            + DynamicGearAndBlueprintSystem::tierRomanLabel(tier) + " circulent.";
    }
    else
    {
        out.renownLine = "Écho du monde : tu fais encore tes preuves sur les routes ; les anciens guettent la suite.";
    }

    // Parallel NPC / rival progression across the 10 cities as days pass.
    static const std::array<const char*, 8> travelers = {
        "Kael le messager", "Bram le foreur", "Sœur Maëlys", "Taldor l'éclaireur",
        "Néro des quais", "Aelys de la canopée", "Torvald le vétéran", "Lyss la cartographe"
    };
    static const std::array<const char*, 10> cityIds = {
        "valebrume", "rocheveille", "port_lanterne", "lys_de_givre", "karak_nain",
        "oasis_protecteur", "bastion_pyrite", "umbra_noctis", "palentopia", "fleche_lymerie"
    };
    static const std::array<const char*, 6> npcActivities = {
        "vient de passer au rang supérieur et mène une escorte",
        "enquête sur des traces de créatures plus agressives près de",
        "négocie un arrivage spécial d'équipement régional à",
        "a ouvert une série de demandes urgentes au comptoir de",
        "a échappé de peu à une embuscade sur la route de",
        "partage des cartes d'exploration actualisées vers"
    };

    const std::uint32_t hNpc = pulseHash("npc_pulse|" + std::to_string(week) + "|" + std::to_string(tier));
    const std::string npcName = travelers[hNpc % travelers.size()];
    const std::string destId = cityIds[(hNpc / 11u) % cityIds.size()];
    const City* destCity = City::findById(destId);
    const std::string destName = (destCity != nullptr) ? destCity->getName() : destId;
    const std::string activity = npcActivities[(hNpc / 29u) % npcActivities.size()];
    out.npcMovementLine = "Vie des PNJ (Semaine " + std::to_string(week + 1) + ") : "
        + npcName + " " + activity + " " + destName + ".";

    // Regional world event moving across the 10 cities every 3 days.
    static const std::array<const char*, 6> regionalEvents = {
        "Afflux de caravanes marchandes : nouvelles rotations d'armes/armures régionales signalées à ",
        "Pression de monstres aux portes : primes locales revalorisées autour de ",
        "Foire d'artisans et échanges de plans d'atelier en cours à ",
        "Passage de marchands itinérants avec promotions temporaires vers ",
        "Alerte météo régionale : demande accrue d'équipements résistants autour de ",
        "Relève de garnison et contrats d'escorte ouverts à "
    };
    const int cycle3 = day / 3;
    const std::uint32_t hEvt = pulseHash("reg_evt|" + std::to_string(cycle3));
    const std::string evtCityId = cityIds[hEvt % cityIds.size()];
    const City* evtCity = City::findById(evtCityId);
    const std::string evtCityName = (evtCity != nullptr) ? evtCity->getName() : evtCityId;
    out.highlightedCityId = evtCityId;
    out.regionalEventLine = "Nouvelles des dix cités : "
        + std::string(regionalEvents[(hEvt / 13u) % regionalEvents.size()]) + evtCityName + ".";

    return out;
}

std::vector<std::string> LivingWorldPulseSystem::buildCompactWorldLines(const Player& player)
{
    const LivingWorldBulletin b = bulletinFor(player);
    return {
        "Progression du monde : " + b.eraLabel + ".",
        b.npcMovementLine,
        b.regionalEventLine
    };
}
