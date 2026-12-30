// EN: Dynamic level-scaled shop gear (10 D&D-aligned tiers), regional city specialties with elemental resistances/weaknesses, stock cycles (Constant/7d/3d/Daily), and 24 crafting blueprints.
// FR: Équipements dynamiques adaptés au niveau (10 paliers façon D&D), spécialités régionales des 10 villes avec effets/résistances/faiblesses, rotations (Constant/7j/3j/Jour J) et 24 plans d'artisanat.

#include "economy/shop/DynamicGearAndBlueprintSystem.hpp"

#include "core/Console.hpp"
#include "economy/Money.hpp"
#include "interface/TerminalInterface.hpp"
#include "interface/menu/common/MessageScreen.hpp"
#include "interface/model/MenuScreen.hpp"
#include "item/ItemQualityAndTraitSystem.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

namespace
{
    std::uint32_t stableHash(const std::string& value)
    {
        std::uint32_t h = 2166136261u;
        for (unsigned char c : value)
        {
            h ^= c;
            h *= 16777619u;
        }
        return h;
    }

    struct TierGearCurve
    {
        int tier;
        int minLevel;
        int wpnMin;
        int wpnMax;
        int wpnCrit;
        int wpnDur;
        int wpnPrice;
        int armHp;
        int armRed;
        int armDur;
        int armPrice;
        const char* metalTag;
        const char* armorTag;
    };

    const std::array<TierGearCurve, 10>& tierCurves()
    {
        static const std::array<TierGearCurve, 10> curves = {{
            //  T   lvl   wMin wMax crit dur  wPrice   aHp   aRed aDur  aPrice
            {   1,    1,    9,  16,   5, 110,   240,    55,    5, 115,   230, "de sentinelle",        "de sentinelle"        },
            {   2,   25,   18,  32,   8, 145,   540,   125,   11, 150,   520, "de fer froid",         "de fer froid"         },
            {   3,   50,   32,  56,  11, 185,  1050,   245,   20, 190,  1000, "d'acier runique",      "d'acier runique"      },
            {   4,   75,   50,  86,  14, 230,  1850,   400,   31, 235,  1750, "de cobalt gravé",      "de guerre scellé"     },
            {   5,  100,   72, 122,  17, 275,  2950,   590,   43, 280,  2800, "de mithril trempé",    "des remparts d'or"    },
            {   6,  125,   98, 164,  20, 325,  4450,   820,   57, 330,  4200, "d'orichalque scellé",  "des gardiens"         },
            {   7,  150,  128, 212,  24, 375,  6400,  1090,   73, 380,  6100, "d'astrium forgé",      "des rois anciens"     },
            {   8,  175,  160, 262,  28, 425,  8900,  1380,   91, 430,  8500, "du zénith souverain",  "d'obsidienne astrale" },
            {   9,  200,  194, 314,  32, 475, 11800,  1680,  110, 480, 11400, "de l'éclipse pure",    "du firmament d'or"    },
            {  10,  225,  230, 368,  36, 530, 15200,  1980,  132, 535, 14800, "du firmament brisé",   "absolu d'Atlas"       }
        }};
        return curves;
    }

    struct WeaponFamilySpec
    {
        const char* suffix;
        const char* baseName;
        WeaponType type;
        int minPct;
        int maxPct;
        int critDelta;
        int durPct;
        int pricePct;
        const char* flavour;
    };

    const std::array<WeaponFamilySpec, 7>& weaponFamilies()
    {
        static const std::array<WeaponFamilySpec, 7> fams = {{
            {"sword",  "Épée",    WeaponType::Sword,  100, 100,  0, 100, 100, "Lame équilibrée au tranchant régulier."},
            {"dagger", "Dague",   WeaponType::Dagger,  82,  92, +6,  88,  92, "Arme vive conçue pour les ouvertures et coups critiques."},
            {"spear",  "Lance",   WeaponType::Spear,   96, 103, +2, 105, 102, "Allonge stable pour tenir les monstres à distance."},
            {"bow",    "Arc",     WeaponType::Bow,     92, 104, +5,  94, 100, "Arc tendu pour percer les cibles mobiles."},
            {"staff",  "Bâton",   WeaponType::Staff,   88, 102, +3,  96,  98, "Catalyseur gravé pour canaliser les arts arcaniques."},
            {"axe",    "Hache",   WeaponType::Axe,    106, 116, +1, 108, 108, "Lame lourde capable de fendre les carapaces."},
            {"hammer", "Marteau", WeaponType::Hammer, 110, 114, -1, 116, 110, "Masse de choc implacable contre les armures épaisses."}
        }};
        return fams;
    }

    struct ArmorWeightSpec
    {
        const char* suffix;
        const char* baseName;
        ArmorType type;
        int hpPct;
        int redPct;
        int durPct;
        int pricePct;
        const char* flavour;
    };

    const std::array<ArmorWeightSpec, 3>& armorWeights()
    {
        static const std::array<ArmorWeightSpec, 3> weights = {{
            {"light",  "Manteau",  ArmorType::Leather,    64,  68,  88,  88, "Protection légère et souple qui préserve la mobilité."},
            {"medium", "Cotte",    ArmorType::Chainmail,  86,  86, 100, 100, "Armure moyenne équilibrée entre protection et endurance."},
            {"heavy",  "Harnois",  ArmorType::Plate,     112, 110, 114, 112, "Armure lourde renforcée taillée pour encaisser les boss."}
        }};
        return weights;
    }

    struct DynamicWeaponTemplate
    {
        std::string id;
        std::string name;
        std::string description;
        int tier = 1;
        WeaponType type = WeaponType::Sword;
        int minDamage = 8;
        int maxDamage = 15;
        int criticalBonus = 4;
        int durability = 100;
        int basePrice = 200;
        std::vector<std::string> traits;
    };

    struct DynamicArmorTemplate
    {
        std::string id;
        std::string name;
        std::string description;
        int tier = 1;
        ArmorType type = ArmorType::Chainmail;
        int maxHpBonus = 50;
        int damageReduction = 5;
        int durability = 110;
        int basePrice = 200;
        std::vector<std::string> traits;
    };

    struct DynamicPotionTemplate
    {
        const char* id;
        const char* name;
        const char* description;
        int tier; // 1..10
        int minLevel;
        ConsumableType type;
        int power;
        bool percentageBased;
        int basePrice;
        int baseStock;
    };

    const std::vector<DynamicWeaponTemplate>& weaponTemplates()
    {
        static const std::vector<DynamicWeaponTemplate> catalog = []() {
            std::vector<DynamicWeaponTemplate> out;
            out.reserve(70);
            for (const TierGearCurve& c : tierCurves())
            {
                const std::string roman = DynamicGearAndBlueprintSystem::tierRomanLabel(c.tier);
                for (const WeaponFamilySpec& f : weaponFamilies())
                {
                    DynamicWeaponTemplate t;
                    t.id = "dyn_wpn_t" + std::to_string(c.tier) + "_" + f.suffix;
                    t.name = std::string(f.baseName) + " " + c.metalTag;
                    t.description = std::string(f.flavour) + " Équipement de palier " + roman + " (niv. " + std::to_string(c.minLevel) + "+).";
                    t.tier = c.tier;
                    t.type = f.type;
                    t.minDamage = std::max(4, c.wpnMin * f.minPct / 100);
                    t.maxDamage = std::max(t.minDamage + 3, c.wpnMax * f.maxPct / 100);
                    t.criticalBonus = std::max(1, c.wpnCrit + f.critDelta);
                    t.durability = std::max(70, c.wpnDur * f.durPct / 100);
                    t.basePrice = std::max(50, c.wpnPrice * f.pricePct / 100);
                    out.push_back(std::move(t));
                }
            }
            return out;
        }();
        return catalog;
    }

    const std::vector<DynamicArmorTemplate>& armorTemplates()
    {
        static const std::vector<DynamicArmorTemplate> catalog = []() {
            std::vector<DynamicArmorTemplate> out;
            out.reserve(30);
            for (const TierGearCurve& c : tierCurves())
            {
                const std::string roman = DynamicGearAndBlueprintSystem::tierRomanLabel(c.tier);
                for (const ArmorWeightSpec& w : armorWeights())
                {
                    DynamicArmorTemplate t;
                    t.id = "dyn_arm_t" + std::to_string(c.tier) + "_" + w.suffix;
                    t.name = std::string(w.baseName) + " " + c.armorTag;
                    t.description = std::string(w.flavour) + " Protection de palier " + roman + " (niv. " + std::to_string(c.minLevel) + "+).";
                    t.tier = c.tier;
                    t.type = w.type;
                    t.maxHpBonus = std::max(25, c.armHp * w.hpPct / 100);
                    t.damageReduction = std::max(2, c.armRed * w.redPct / 100);
                    t.durability = std::max(80, c.armDur * w.durPct / 100);
                    t.basePrice = std::max(50, c.armPrice * w.pricePct / 100);
                    out.push_back(std::move(t));
                }
            }
            return out;
        }();
        return catalog;
    }

    const std::vector<DynamicPotionTemplate>& potionTemplates()
    {
        static const std::vector<DynamicPotionTemplate> catalog = {
            // 10-tier percentage healing potions (Palier I -> Palier X)
            {"dyn_pot_heal_25",  "Infusion de route (25 % PV)",            "Palier I : restaure 25 % de tes PV max, utile dès les premiers voyages.",      1,   1, ConsumableType::Healing,  25, true,  35, 8},
            {"dyn_pot_heal_35",  "Décoction de terrain (35 % PV)",         "Palier I-II : restaure 35 % de tes PV max, fiable sur tous les terrains.",     1,  10, ConsumableType::Healing,  35, true,  55, 8},
            {"dyn_pot_heal_45",  "Fiole de vitalité supérieure (45 % PV)", "Palier II : restaure 45 % de tes PV maximum pour encaisser les premiers boss.",2,  25, ConsumableType::Healing,  45, true, 105, 8},
            {"dyn_pot_heal_55",  "Baume concentré de guilde (55 % PV)",    "Palier III : restaure 55 % de tes PV max en un tour.",                         3,  50, ConsumableType::Healing,  55, true, 165, 7},
            {"dyn_pot_heal_65",  "Élixir de vigueur majeure (65 % PV)",    "Palier IV : concentré alchimique restaurant 65 % de tes PV max.",              4,  75, ConsumableType::Healing,  65, true, 240, 6},
            {"dyn_pot_heal_75",  "Quintessence vitale (75 % PV)",          "Palier V : distillat de maître restaurant 75 % de tes PV max.",                5, 100, ConsumableType::Healing,  75, true, 340, 6},
            {"dyn_pot_heal_85",  "Nectar de résurgence (85 % PV)",         "Palier VI : remède de vétéran restaurant 85 % de tes PV max.",                 6, 125, ConsumableType::Healing,  85, true, 480, 5},
            {"dyn_pot_heal_90",  "Sérum d'éther vivant (90 % PV)",         "Palier VII : formule rare restaurant 90 % de tes PV max.",                     7, 150, ConsumableType::Healing,  90, true, 620, 4},
            {"dyn_pot_heal_95",  "Ambrosie des citadelles (95 % PV)",      "Palier VIII-IX : élixir souverain restaurant 95 % de tes PV max.",             8, 185, ConsumableType::Healing,  95, true, 760, 4},
            {"dyn_pot_heal_100", "Phiole d'aube absolue (100 % PV)",       "Palier X : élixir suprême restaurant intégralement tes PV (100 %).",          10, 215, ConsumableType::Healing, 100, true, 920, 3},

            // 5 offensive percentage potions across the 10 tiers
            {"dyn_pot_dmg_t2",   "Fiole incendiaire runique (125 %)",      "Palier II : inflige 125 % de tes dégâts max.",                                 2,  25, ConsumableType::Damage,  125, true, 115, 6},
            {"dyn_pot_dmg_t4",   "Bombe arcanique concentrée (155 %)",     "Palier IV : charge alchimique infligeant 155 % de tes dégâts max.",             4,  75, ConsumableType::Damage,  155, true, 240, 5},
            {"dyn_pot_dmg_t6",   "Flasque fulgurante (185 %)",             "Palier VI : mélange instable infligeant 185 % de tes dégâts max.",             6, 125, ConsumableType::Damage,  185, true, 390, 5},
            {"dyn_pot_dmg_t8",   "Orbe de rupture solaire (215 %)",        "Palier VIII : charge de siège infligeant 215 % de tes dégâts max.",            8, 175, ConsumableType::Damage,  215, true, 540, 4},
            {"dyn_pot_dmg_t10",  "Flasque cataclysmique (245 %)",          "Palier X : mélange ultime infligeant 245 % de tes dégâts max.",               10, 225, ConsumableType::Damage,  245, true, 720, 3}
        };
        return catalog;
    }

    struct PriceMood
    {
        int multiplierPercent = 100;
        std::string badge;
        std::string note;
    };

    PriceMood priceMoodForOffer(const std::string& cityId, int day, const std::string& itemId)
    {
        const std::uint32_t roll = stableHash(cityId + "|price|" + std::to_string(day) + "|" + itemId) % 100u;
        if (roll < 25u)
        {
            const int pct = (roll % 2u == 0u) ? 80 : 85;
            const int disc = 100 - pct;
            return {pct, "promo -" + std::to_string(disc) + "%", "Promotion locale active aujourd'hui."};
        }
        if (roll >= 80u)
        {
            const int pct = (roll % 2u == 0u) ? 120 : 115;
            const int up = pct - 100;
            return {pct, "convoité +" + std::to_string(up) + "%", "Article très convoité en ville : tarif légèrement relevé."};
        }
        return {100, "", ""};
    }

    std::string formatOfferTagText(bool isDailyArrival, const std::string& extraPrefix = "")
    {
        // Keep shop shelves natural & RP: no artificial "encore Xj" countdowns so stock feels bought unpredictably by other travelers!
        const std::string core = isDailyArrival ? "arrivage du jour" : "";
        if (extraPrefix.empty()) return core;
        if (core.empty()) return extraPrefix;
        return extraPrefix + ", " + core;
    }

    // Randomized organic rotation bucket (duration varies between minDays..maxDays per city/slot so stock feels alive & unpredictable!)
    int organicRotationSeed(const std::string& cityId, const std::string& slotKey, int day, int minDays, int maxDays, int* outRemainingDays = nullptr)
    {
        const int span = std::max(1, maxDays - minDays + 1);
        int cursor = 0;
        int bucketIndex = 0;
        while (cursor <= day)
        {
            const int dur = minDays + static_cast<int>(stableHash(cityId + "|dur|" + slotKey + "|" + std::to_string(bucketIndex)) % static_cast<std::uint32_t>(span));
            if (day < cursor + dur)
            {
                if (outRemainingDays != nullptr) *outRemainingDays = std::max(1, (cursor + dur) - day);
                return bucketIndex;
            }
            cursor += dur;
            ++bucketIndex;
        }
        if (outRemainingDays != nullptr) *outRemainingDays = 1;
        return bucketIndex;
    }

    std::string merchantAvailabilityEstimateLine(
        bool isConstant,
        bool isDailyArrival,
        int remainingDays,
        const std::string& seedKey
    )
    {
        if (isConstant)
        {
            return "Estimation du marchand : « C'est du stock suivi à l'atelier, j'en refais régulièrement. »";
        }
        const std::uint32_t roll = stableHash("merch_est|" + seedKey) % 100u;

        // Leaves today or tomorrow: often warns it'll go very soon (~75%), sometimes casually gives a rough optimistic range (~25%)
        if (isDailyArrival || remainingDays <= 2)
        {
            if (roll < 40u)
            {
                return "Estimation du marchand : « À mon avis, il y a de fortes chances que ça parte dans les plus brefs délais — deux voyageurs l'ont déjà lorgné ce matin. »";
            }
            if (roll < 75u)
            {
                return "Estimation du marchand : « Je ne parierais pas qu'il soit encore là demain soir, honnêtement. »";
            }
            return "Estimation du marchand : « Oh, à vue de nez ça pourrait tenir 1 à 3 jours… enfin, si personne ne passe rafler l'étal avant. »";
        }

        // Several days left: sometimes spots the exact duration (~28%), otherwise gives a natural RP range (~72%)
        if (roll < 28u)
        {
            return "Estimation du marchand : « À vue de nez, je dirais environ " + std::to_string(remainingDays) + " jours avant que le lot ne tourne. »";
        }
        const int lo = std::max(1, remainingDays - 1);
        const int hi = remainingDays + 1;
        if (roll < 64u)
        {
            return "Estimation du marchand : « Ça devrait encore rester " + std::to_string(lo) + " à " + std::to_string(hi) + " jours, sauf si un client passe avant. »";
        }
        return "Estimation du marchand : « Compte grosso modo entre " + std::to_string(lo) + " et " + std::to_string(hi) + " jours, selon l'affluence sur la place. »";
    }

    std::string formatShopOfferDisplayName(
        const std::string& baseName,
        const std::string& qualityBadge,
        const std::string& durationNote,
        const std::string& moodBadge
    )
    {
        std::string out = baseName;
        if (!qualityBadge.empty())
        {
            out += " — " + qualityBadge;
        }
        std::string paren;
        if (!durationNote.empty()) paren = durationNote;
        if (!moodBadge.empty())
        {
            if (!paren.empty()) paren += ", ";
            paren += moodBadge;
        }
        if (!paren.empty())
        {
            out += " (" + paren + ")";
        }
        return out;
    }

    void addUniqueDynamicItem(ShopInventory& shop, const ShopItem& item)
    {
        for (const ShopItem& existing : shop.getItems())
        {
            if (existing.getId() == item.getId())
            {
                return;
            }
        }
        shop.addItem(item);
    }

    int adjustedPrice(int basePrice, int multiplierPercent)
    {
        return std::max(5, (basePrice * multiplierPercent + 50) / 100);
    }

    bool isArtisanSpecialist(const Player& player, const std::string& category)
    {
        const std::string cls = player.getType();
        if (category == "Potion")
        {
            return cls.find("Alchimiste") != std::string::npos || cls.find("Herboriste") != std::string::npos;
        }
        return cls.find("Forgeron") != std::string::npos || cls.find("Artificier") != std::string::npos;
    }

    bool parseRegionalItemId(const std::string& itemId, bool& outIsWeapon, std::string& outCityId, int& outTier)
    {
        std::string rest;
        if (itemId.rfind("dyn_reg_wpn_", 0) == 0)
        {
            outIsWeapon = true;
            rest = itemId.substr(12);
        }
        else if (itemId.rfind("dyn_reg_arm_", 0) == 0)
        {
            outIsWeapon = false;
            rest = itemId.substr(12);
        }
        else
        {
            return false;
        }

        const std::size_t pos = rest.rfind("_t");
        if (pos == std::string::npos || pos == 0 || pos + 2 >= rest.size()) return false;
        outCityId = rest.substr(0, pos);
        try
        {
            outTier = std::stoi(rest.substr(pos + 2));
        }
        catch (...)
        {
            return false;
        }
        return outTier >= 1 && outTier <= DynamicGearAndBlueprintSystem::MAX_GEAR_TIER;
    }
}

int DynamicGearAndBlueprintSystem::tierForPlayerLevel(int level)
{
    if (level >= 225) return 10;
    if (level >= 200) return 9;
    if (level >= 175) return 8;
    if (level >= 150) return 7;
    if (level >= 125) return 6;
    if (level >= 100) return 5;
    if (level >= 75) return 4;
    if (level >= 50) return 3;
    if (level >= 25) return 2;
    return 1;
}

std::string DynamicGearAndBlueprintSystem::tierRomanLabel(int tier)
{
    static const std::array<const char*, 10> romans = {"I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "X"};
    const int idx = std::clamp(tier, 1, 10) - 1;
    return romans[static_cast<std::size_t>(idx)];
}

RegionalGearSignature DynamicGearAndBlueprintSystem::regionalSignatureForCity(const std::string& cityId)
{
    if (cityId == "karak_nain")
    {
        return {
            "karak_nain", "Karak-Sous-Pierre",
            "Marteau runique de Karak", WeaponType::Hammer,
            "Harnois de forge naine", ArmorType::Plate,
            "Gravure ignifuge de forge", "Trempe lourde de montagne",
            "Résistance Feu +24% / Résistance Saignement +22%", "Faiblesse Foudre +20%",
            "Forgé dans les fourneaux profonds de Karak-Sous-Pierre : robuste au feu mais conducteur face à la foudre."
        };
    }
    if (cityId == "fleche_lymerie")
    {
        return {
            "fleche_lymerie", "Flèche de Lymerie",
            "Arc sylvain de Lymerie", WeaponType::Bow,
            "Manteau d'écorce vive", ArmorType::Leather,
            "Tension de canopée (+Critique)", "Tissage anti-venin sylvestre",
            "Résistance Poison +24% / Résistance Foudre +24%", "Faiblesse Feu +20%",
            "Ouvrage elfique d'une finesse rare : précis et résistant aux toxines, mais sensible aux flammes."
        };
    }
    if (cityId == "lys_de_givre")
    {
        return {
            "lys_de_givre", "Lys-de-Givre",
            "Lame boréale de Lys-de-Givre", WeaponType::Sword,
            "Cotte isolante du Nord", ArmorType::Chainmail,
            "Tranchant givrant boréal", "Doublure thermique boréale",
            "Résistance Givre +24%", "Faiblesse Feu +20%",
            "Trempée dans les vents glacés du Nord : repousse le givre mais cède plus vite sous la braise."
        };
    }
    if (cityId == "oasis_protecteur")
    {
        return {
            "oasis_protecteur", "Oasis du Protecteur",
            "Lance solaire d'Oasis", WeaponType::Spear,
            "Armure légère des dunes d'or", ArmorType::Chainmail,
            "Pointe chauffée au soleil", "Voile anti-chaleur des caravanes",
            "Résistance Feu +24%", "Faiblesse Givre +20%",
            "Conçue pour les longs trajets sous un soleil de plomb : brave le feu mais supporte mal le gel."
        };
    }
    if (cityId == "port_lanterne")
    {
        return {
            "port_lanterne", "Port-Lanterne",
            "Sabre d'orage de Port-Lanterne", WeaponType::Sword,
            "Manteau ciré des quais", ArmorType::Leather,
            "Fil conducteur d'embruns", "Cuir huilé anti-foudre",
            "Résistance Foudre +24%", "Faiblesse Feu +20%",
            "Équipement des capitaines de Port-Lanterne : isole bien de la foudre, mais la cire craint le feu."
        };
    }
    if (cityId == "rocheveille")
    {
        return {
            "rocheveille", "Rocheveille",
            "Hache minière de Rocheveille", WeaponType::Axe,
            "Cuirasse de fer-froid de Rocheveille", ArmorType::Plate,
            "Tranchant brise-roche", "Plaques de galerie anti-lame",
            "Résistance Saignement +22% / Résistance Foudre +24%", "Faiblesse Givre +20%",
            "Métal dense extrait des puits de Rocheveille : protège des coupures, mais durcit trop au froid."
        };
    }
    if (cityId == "bastion_pyrite")
    {
        return {
            "bastion_pyrite", "Avant-poste de Pyrite",
            "Hache volcanique de Pyrite", WeaponType::Axe,
            "Harnois de basalte sulfureux", ArmorType::Plate,
            "Arête brûlante de pyrite", "Plaques ignifuges volcaniques",
            "Résistance Feu +24% / Résistance Poison +24%", "Faiblesse Givre +20%",
            "Équipement d'assaut forgé dans la cendre de Pyrite : insensible aux vapeurs et flammes, fragile au gel."
        };
    }
    if (cityId == "umbra_noctis")
    {
        return {
            "umbra_noctis", "Umbra Noctis",
            "Dague d'éclipse d'Umbra", WeaponType::Dagger,
            "Voile d'ombre d'Umbra Noctis", ArmorType::Leather,
            "Lame enduite de venin d'ombre", "Tissu nocturne silencieux",
            "Résistance Poison +24% / Résistance Givre +24%", "Faiblesse Feu +20%",
            "Confectionnée dans les ruelles obscures d'Umbra Noctis : redoutable en embuscade, vulnérable à la flamme vive."
        };
    }
    if (cityId == "palentopia")
    {
        return {
            "palentopia", "Dôme de Palentopia",
            "Bâton de cristal de Palentopia", WeaponType::Staff,
            "Robe prismatique de Palentopia", ArmorType::Magical,
            "Prisme d'arcane stabilisé", "Tissage isolant anti-foudre",
            "Résistance Foudre +24% / Résistance Feu +24%", "Faiblesse Saignement +18%",
            "Chef-d'œuvre académique du Dôme : excellent contre les éléments, mais fin face aux lames tranchantes."
        };
    }
    // Default : valebrume
    return {
        "valebrume", "Valebrume",
        "Épée de garde de Valebrume", WeaponType::Sword,
        "Cotte de brume de Valebrume", ArmorType::Chainmail,
        "Équilibre de patrouille", "Doublure de résine des bois",
        "Résistance Poison +24%", "Faiblesse Foudre +20%",
        "Équipement polyvalent des patrouilleurs de Valebrume : protège bien des marais et toxines locales."
    };
}

bool DynamicGearAndBlueprintSystem::isDynamicItemId(const std::string& itemId)
{
    return itemId.rfind("dyn_wpn_", 0) == 0
        || itemId.rfind("dyn_arm_", 0) == 0
        || itemId.rfind("dyn_reg_wpn_", 0) == 0
        || itemId.rfind("dyn_reg_arm_", 0) == 0
        || itemId.rfind("dyn_pot_", 0) == 0
        || itemId.rfind("dyn_bp_", 0) == 0;
}

bool DynamicGearAndBlueprintSystem::isBlueprintShopItemId(const std::string& itemId)
{
    return itemId.rfind("dyn_bp_", 0) == 0;
}

std::string DynamicGearAndBlueprintSystem::blueprintIdFromShopItemId(const std::string& shopItemId)
{
    if (!isBlueprintShopItemId(shopItemId)) return "";
    return shopItemId.substr(7);
}

bool DynamicGearAndBlueprintSystem::tryCreateDynamicWeapon(const std::string& itemId, Weapon& outWeapon)
{
    std::string baseId = itemId;
    RolledItemVariant variant;
    const bool hasVariant = ItemQualityAndTraitSystem::decodeVariantFromId(itemId, baseId, variant);

    // 1. Regional specialty weapons (dyn_reg_wpn_<city>_t<1..10>)
    bool isWpn = false;
    std::string cityId;
    int tier = 1;
    if (parseRegionalItemId(baseId, isWpn, cityId, tier) && isWpn)
    {
        const RegionalGearSignature sig = regionalSignatureForCity(cityId);
        const TierGearCurve& c = tierCurves()[static_cast<std::size_t>(tier - 1)];
        const std::string roman = tierRomanLabel(tier);
        outWeapon = Weapon(
            sig.weaponPrefix,
            sig.loreNote + " [Palier " + roman + " | Régional | " + sig.resistanceTag + " | " + sig.weaknessTag + "]",
            std::max(15, c.wpnPrice * 58 / 100),
            sig.weaponType,
            std::max(5, c.wpnMin * 106 / 100),
            std::max(9, c.wpnMax * 108 / 100),
            c.wpnCrit + 3,
            c.wpnDur * 108 / 100
        );
        outWeapon.addEnchantment(sig.weaponTrait);
        outWeapon.addEnchantment(sig.resistanceTag);
        outWeapon.addEnchantment(sig.weaknessTag);
        if (hasVariant) outWeapon = ItemQualityAndTraitSystem::applyVariantToWeapon(outWeapon, variant);
        return true;
    }

    // 2. Standard 10-tier weapons (7 families x 10 tiers)
    for (const DynamicWeaponTemplate& t : weaponTemplates())
    {
        if (baseId == t.id)
        {
            outWeapon = Weapon(
                t.name,
                t.description,
                std::max(10, t.basePrice / 2),
                t.type,
                t.minDamage,
                t.maxDamage,
                t.criticalBonus,
                t.durability
            );
            for (const std::string& tr : t.traits) outWeapon.addEnchantment(tr);
            if (hasVariant) outWeapon = ItemQualityAndTraitSystem::applyVariantToWeapon(outWeapon, variant);
            return true;
        }
    }
    return false;
}

bool DynamicGearAndBlueprintSystem::tryCreateDynamicArmor(const std::string& itemId, Armor& outArmor)
{
    std::string baseId = itemId;
    RolledItemVariant variant;
    const bool hasVariant = ItemQualityAndTraitSystem::decodeVariantFromId(itemId, baseId, variant);

    // 1. Regional specialty armors (dyn_reg_arm_<city>_t<1..10>)
    bool isWpn = false;
    std::string cityId;
    int tier = 1;
    if (parseRegionalItemId(baseId, isWpn, cityId, tier) && !isWpn)
    {
        const RegionalGearSignature sig = regionalSignatureForCity(cityId);
        const TierGearCurve& c = tierCurves()[static_cast<std::size_t>(tier - 1)];
        const std::string roman = tierRomanLabel(tier);
        outArmor = Armor(
            sig.armorPrefix,
            sig.loreNote + " [Palier " + roman + " | Régional | " + sig.resistanceTag + " | " + sig.weaknessTag + "]",
            std::max(15, c.armPrice * 58 / 100),
            sig.armorType,
            std::max(30, c.armHp * 106 / 100),
            std::max(3, c.armRed * 106 / 100),
            c.armDur * 108 / 100
        );
        outArmor.addEnchantment(sig.armorTrait);
        outArmor.addEnchantment(sig.resistanceTag);
        outArmor.addEnchantment(sig.weaknessTag);
        if (hasVariant) outArmor = ItemQualityAndTraitSystem::applyVariantToArmor(outArmor, variant);
        return true;
    }

    // 2. Standard 10-tier armors (3 weights x 10 tiers)
    for (const DynamicArmorTemplate& t : armorTemplates())
    {
        if (baseId == t.id)
        {
            outArmor = Armor(
                t.name,
                t.description,
                std::max(10, t.basePrice / 2),
                t.type,
                t.maxHpBonus,
                t.damageReduction,
                t.durability
            );
            for (const std::string& tr : t.traits) outArmor.addEnchantment(tr);
            if (hasVariant) outArmor = ItemQualityAndTraitSystem::applyVariantToArmor(outArmor, variant);
            return true;
        }
    }
    return false;
}

bool DynamicGearAndBlueprintSystem::tryCreateDynamicConsumable(const std::string& itemId, Consumable& outConsumable)
{
    std::string baseId = itemId;
    RolledItemVariant variant;
    const bool hasVariant = ItemQualityAndTraitSystem::decodeVariantFromId(itemId, baseId, variant);

    for (const DynamicPotionTemplate& t : potionTemplates())
    {
        if (baseId == t.id)
        {
            outConsumable = Consumable(
                t.name,
                t.description,
                std::max(5, t.basePrice / 2),
                t.type,
                t.power,
                t.percentageBased
            );
            if (hasVariant) outConsumable = ItemQualityAndTraitSystem::applyVariantToConsumable(outConsumable, variant);
            return true;
        }
    }
    return false;
}

const std::vector<CraftingBlueprintSpec>& DynamicGearAndBlueprintSystem::allBlueprints()
{
    static const std::vector<CraftingBlueprintSpec> blueprints = {
        // 3 starter blueprints (always known from level 1)
        {
            "bp_pot_heal_35", "Plan : Décoction de terrain (35 % PV)", "Potion", "dyn_pot_heal_35", 1, 75, true,
            "Formule de base pour brasser une potion de soin proportionnelle (35 % PV).",
            {{"bitter_healing_leaf", "Feuille amère de soin", 2}, {"slime_residue", "Résidu de slime", 1}}
        },
        {
            "bp_wpn_t1_sword", "Plan : Épée de sentinelle [Palier I]", "Arme", "dyn_wpn_t1_sword", 1, 110, true,
            "Schéma de forge fiable pour façonner une épée de palier I.",
            {{"rusted_metal_fragment", "Fragment de métal rouillé", 4}, {"wolf_fang", "Croc de loup", 2}}
        },
        {
            "bp_arm_t1_medium", "Plan : Cotte de sentinelle [Palier I]", "Armure", "dyn_arm_t1_medium", 1, 120, true,
            "Patron d'armurier permettant d'assembler une cotte solide de palier I.",
            {{"worn_leather_piece", "Morceau de cuir abîmé", 4}, {"rusted_metal_fragment", "Fragment de métal rouillé", 3}}
        },

        // 15 general buyable / discoverable blueprints spanning Tiers I -> X
        {
            "bp_pot_heal_45", "Plan : Fiole de vitalité supérieure (45 % PV)", "Potion", "dyn_pot_heal_45", 2, 115, false,
            "Recette d'apothicaire confirmé pour distiller une fiole 45 % PV (Palier II).",
            {{"bitter_healing_leaf", "Feuille amère de soin", 3}, {"mountain_blue_flower", "Fleur bleue de montagne", 1}}
        },
        {
            "bp_pot_heal_65", "Plan : Élixir de vigueur majeure (65 % PV)", "Potion", "dyn_pot_heal_65", 4, 420, false,
            "Protocole alchimique de palier IV : soin de 65 % PV max.",
            {{"mountain_blue_flower", "Fleur bleue de montagne", 2}, {"arcane_dust", "Poussière arcanique", 2}}
        },
        {
            "bp_pot_heal_85", "Plan : Nectar de résurgence (85 % PV)", "Potion", "dyn_pot_heal_85", 6, 920, false,
            "Formule rare de palier VI : restaure 85 % des PV max.",
            {{"mountain_blue_flower", "Fleur bleue de montagne", 3}, {"amber_tempering_oil", "Huile de trempe ambrée", 2}, {"arcane_dust", "Poussière arcanique", 2}}
        },
        {
            "bp_pot_heal_100", "Plan : Phiole d'aube absolue (100 % PV)", "Potion", "dyn_pot_heal_100", 10, 2200, false,
            "Chef-d'œuvre d'alchimie de palier X : restaure 100 % des PV max.",
            {{"mountain_blue_flower", "Fleur bleue de montagne", 4}, {"amber_tempering_oil", "Huile de trempe ambrée", 3}, {"arcane_dust", "Poussière arcanique", 4}}
        },
        {
            "bp_pot_dmg_t4", "Plan : Bombe arcanique concentrée (155 %)", "Potion", "dyn_pot_dmg_t4", 4, 580, false,
            "Schéma d'artificier de palier IV pour une charge offensive 155 %.",
            {{"arcane_dust", "Poussière arcanique", 3}, {"tiny_gear_spring", "Petit ressort d'engrenage", 2}}
        },
        {
            "bp_wpn_t2_dagger", "Plan : Dague de fer froid [Palier II]", "Arme", "dyn_wpn_t2_dagger", 2, 185, false,
            "Schéma discret de palier II optimisant les frappes critiques.",
            {{"runic_iron_shard", "Éclat de fer runique", 3}, {"shadow_thread", "Fil d'ombre", 1}}
        },
        {
            "bp_wpn_t3_bow", "Plan : Arc d'acier runique [Palier III]", "Arme", "dyn_wpn_t3_bow", 3, 320, false,
            "Plan de facteur d'arcs de palier III pour tirs perçants.",
            {{"beast_hide", "Peau de bête robuste", 3}, {"runic_iron_shard", "Éclat de fer runique", 3}}
        },
        {
            "bp_wpn_t4_sword", "Plan : Épée de cobalt gravé [Palier IV]", "Arme", "dyn_wpn_t4_sword", 4, 860, false,
            "Plan de maîtrise pour forger une lame de palier IV.",
            {{"runic_iron_shard", "Éclat de fer runique", 5}, {"amber_tempering_oil", "Huile de trempe ambrée", 2}}
        },
        {
            "bp_wpn_t5_staff", "Plan : Bâton de mithril trempé [Palier V]", "Arme", "dyn_wpn_t5_staff", 5, 1180, false,
            "Gravures d'académie pour assembler un catalyseur de palier V.",
            {{"arcane_dust", "Poussière arcanique", 5}, {"runic_iron_shard", "Éclat de fer runique", 4}}
        },
        {
            "bp_wpn_t6_sword", "Plan : Épée d'orichalque scellé [Palier VI]", "Arme", "dyn_wpn_t6_sword", 6, 1750, false,
            "Schéma de vétéran pour forger une lame de palier VI.",
            {{"runic_iron_shard", "Éclat de fer runique", 6}, {"amber_tempering_oil", "Huile de trempe ambrée", 3}, {"cold_iron_nail", "Clou de fer froid", 4}}
        },
        {
            "bp_wpn_t8_axe", "Plan : Hache du zénith souverain [Palier VIII]", "Arme", "dyn_wpn_t8_axe", 8, 3200, false,
            "Plan de haute forge de palier VIII pour briser les carapaces de boss.",
            {{"runic_iron_shard", "Éclat de fer runique", 7}, {"amber_tempering_oil", "Huile de trempe ambrée", 4}, {"cold_iron_nail", "Clou de fer froid", 6}}
        },
        {
            "bp_wpn_t10_sword", "Plan : Épée du firmament brisé [Palier X]", "Arme", "dyn_wpn_t10_sword", 10, 5600, false,
            "Plan mythique de palier X permettant de forger une arme finale.",
            {{"runic_iron_shard", "Éclat de fer runique", 8}, {"amber_tempering_oil", "Huile de trempe ambrée", 5}, {"arcane_dust", "Poussière arcanique", 6}}
        },
        {
            "bp_arm_t3_heavy", "Plan : Harnois d'acier runique [Palier III]", "Armure", "dyn_arm_t3_heavy", 3, 360, false,
            "Patron d'armurier de palier III pour une cuirasse lourde.",
            {{"polished_scale_plate", "Plaque d'écailles polies", 4}, {"runic_iron_shard", "Éclat de fer runique", 4}}
        },
        {
            "bp_arm_t6_heavy", "Plan : Harnois des gardiens [Palier VI]", "Armure", "dyn_arm_t6_heavy", 6, 1950, false,
            "Plan de citadelle pour forger un harnois complet de palier VI.",
            {{"polished_scale_plate", "Plaque d'écailles polies", 6}, {"cold_iron_nail", "Clou de fer froid", 6}, {"amber_tempering_oil", "Huile de trempe ambrée", 2}}
        },
        {
            "bp_arm_t10_heavy", "Plan : Harnois absolu d'Atlas [Palier X]", "Armure", "dyn_arm_t10_heavy", 10, 5400, false,
            "Plan suprême de palier X inspiré du protecteur universel.",
            {{"polished_scale_plate", "Plaque d'écailles polies", 8}, {"cold_iron_nail", "Clou de fer froid", 8}, {"amber_tempering_oil", "Huile de trempe ambrée", 5}}
        },

        // 6 regional specialty blueprints (signature gear with resistances & weaknesses)
        {
            "bp_reg_karak_t3", "Plan régional : Marteau runique de Karak [III]", "Arme", "dyn_reg_wpn_karak_nain_t3", 3, 460, false,
            "Schéma de Karak-Sous-Pierre (Résistance Feu/Saignement, Faiblesse Foudre).",
            {{"runic_iron_shard", "Éclat de fer runique", 4}, {"cold_iron_nail", "Clou de fer froid", 3}}
        },
        {
            "bp_reg_lymerie_t4", "Plan régional : Arc sylvain de Lymerie [IV]", "Arme", "dyn_reg_wpn_fleche_lymerie_t4", 4, 1150, false,
            "Schéma de Flèche de Lymerie (Résistance Poison/Foudre, Faiblesse Feu).",
            {{"beast_hide", "Peau de bête robuste", 3}, {"runic_iron_shard", "Éclat de fer runique", 3}, {"bitter_healing_leaf", "Feuille amère de soin", 2}}
        },
        {
            "bp_reg_lys_t5", "Plan régional : Cotte isolante de Lys-de-Givre [V]", "Armure", "dyn_reg_arm_lys_de_givre_t5", 5, 1650, false,
            "Schéma boréal de Lys-de-Givre (Résistance Givre, Faiblesse Feu).",
            {{"polished_scale_plate", "Plaque d'écailles polies", 4}, {"beast_hide", "Peau de bête robuste", 3}, {"amber_tempering_oil", "Huile de trempe ambrée", 2}}
        },
        {
            "bp_reg_oasis_t6", "Plan régional : Lance solaire d'Oasis [VI]", "Arme", "dyn_reg_wpn_oasis_protecteur_t6", 6, 2200, false,
            "Schéma désertique d'Oasis du Protecteur (Résistance Feu, Faiblesse Givre).",
            {{"runic_iron_shard", "Éclat de fer runique", 5}, {"amber_tempering_oil", "Huile de trempe ambrée", 3}}
        },
        {
            "bp_reg_port_t7", "Plan régional : Manteau ciré de Port-Lanterne [VII]", "Armure", "dyn_reg_arm_port_lanterne_t7", 7, 2900, false,
            "Schéma naval de Port-Lanterne (Résistance Foudre, Faiblesse Feu).",
            {{"beast_hide", "Peau de bête robuste", 5}, {"amber_tempering_oil", "Huile de trempe ambrée", 3}, {"polished_scale_plate", "Plaque d'écailles polies", 3}}
        },
        {
            "bp_reg_palentopia_t9", "Plan régional : Robe prismatique de Palentopia [IX]", "Armure", "dyn_reg_arm_palentopia_t9", 9, 4400, false,
            "Schéma académique du Dôme de Palentopia (Résistance Foudre/Feu, Faiblesse Saignement).",
            {{"arcane_dust", "Poussière arcanique", 6}, {"amber_tempering_oil", "Huile de trempe ambrée", 4}, {"polished_scale_plate", "Plaque d'écailles polies", 4}}
        }
    };
    return blueprints;
}

const CraftingBlueprintSpec* DynamicGearAndBlueprintSystem::findBlueprint(const std::string& blueprintId)
{
    for (const CraftingBlueprintSpec& bp : allBlueprints())
    {
        if (bp.id == blueprintId) return &bp;
    }
    return nullptr;
}

bool DynamicGearAndBlueprintSystem::isBlueprintKnown(const Player& player, const std::string& blueprintId)
{
    const CraftingBlueprintSpec* bp = findBlueprint(blueprintId);
    if (bp == nullptr) return false;
    if (bp->starterKnown) return true;
    return player.getCanonicalJournalRecordCount("plans_artisanat_appris", blueprintId) > 0;
}

int DynamicGearAndBlueprintSystem::knownBlueprintCount(const Player& player)
{
    int count = 0;
    for (const CraftingBlueprintSpec& bp : allBlueprints())
    {
        if (isBlueprintKnown(player, bp.id)) ++count;
    }
    return count;
}

int DynamicGearAndBlueprintSystem::totalBlueprintCount()
{
    return static_cast<int>(allBlueprints().size());
}

bool DynamicGearAndBlueprintSystem::learnBlueprint(
    Player& player,
    const std::string& blueprintId,
    const std::string& sourceLabel,
    std::vector<std::string>& outLines
)
{
    const CraftingBlueprintSpec* bp = findBlueprint(blueprintId);
    if (bp == nullptr) return false;
    if (isBlueprintKnown(player, blueprintId))
    {
        outLines.push_back("Tu connais déjà ce schéma : " + bp->name + ".");
        return false;
    }
    player.recordCanonicalEvent("plans_artisanat_appris", bp->id, bp->name + " (" + sourceLabel + ")", 1);
    player.recordHistoricalEvent(
        "blueprint_learned",
        bp->id,
        "Nouveau plan d'artisanat appris : " + bp->name + " via " + sourceLabel + ".",
        false
    );
    outLines.push_back("Nouveau plan d'artisanat appris : " + bp->name + " !");
    outLines.push_back("Disponible immédiatement dans Atelier d'artisanat -> [90] Plans & Artisanat avancé.");
    return true;
}

bool DynamicGearAndBlueprintSystem::tryDiscoverBlueprintInExploration(
    Player& player,
    Random& random,
    std::vector<std::string>& outLines
)
{
    if (random.between(1, 100) > 14) return false;
    const int maxTier = std::min(MAX_GEAR_TIER, tierForPlayerLevel(player.getLevel()) + 1);
    std::vector<const CraftingBlueprintSpec*> candidates;
    for (const CraftingBlueprintSpec& bp : allBlueprints())
    {
        if (!isBlueprintKnown(player, bp.id) && bp.recommendedTier <= maxTier)
        {
            candidates.push_back(&bp);
        }
    }
    if (candidates.empty()) return false;
    const CraftingBlueprintSpec* picked = candidates[static_cast<std::size_t>(random.between(0, static_cast<int>(candidates.size()) - 1))];
    if (learnBlueprint(player, picked->id, "découverte en exploration", outLines))
    {
        player.recordCanonicalEvent("plans_decouverts_terrain", picked->id, picked->name + " (exploration)", 1);
        return true;
    }
    return false;
}

bool DynamicGearAndBlueprintSystem::tryDiscoverBlueprintFromBoss(
    Player& player,
    int bossId,
    Random& random,
    std::vector<std::string>& outLines
)
{
    if (random.between(1, 100) > 45) return false;
    const int maxTier = std::min(MAX_GEAR_TIER, tierForPlayerLevel(player.getLevel()) + 1);
    std::vector<const CraftingBlueprintSpec*> candidates;
    for (const CraftingBlueprintSpec& bp : allBlueprints())
    {
        if (!isBlueprintKnown(player, bp.id) && bp.recommendedTier <= maxTier)
        {
            candidates.push_back(&bp);
        }
    }
    if (candidates.empty())
    {
        for (const CraftingBlueprintSpec& bp : allBlueprints())
        {
            if (!isBlueprintKnown(player, bp.id)) candidates.push_back(&bp);
        }
    }
    if (candidates.empty()) return false;
    const CraftingBlueprintSpec* picked = candidates[static_cast<std::size_t>(random.between(0, static_cast<int>(candidates.size()) - 1))];
    if (learnBlueprint(player, picked->id, "butin de boss #" + std::to_string(bossId), outLines))
    {
        player.recordCanonicalEvent("plans_decouverts_terrain", picked->id, picked->name + " (boss #" + std::to_string(bossId) + ")", 1);
        return true;
    }
    return false;
}

void DynamicGearAndBlueprintSystem::augmentShopForPlayer(const Player& player, ShopInventory& shop)
{
    const ShopType type = shop.getType();
    const int level = std::max(1, player.getLevel());
    const int tier = tierForPlayerLevel(level);
    const std::string roman = tierRomanLabel(tier);
    const int day = std::max(0, player.getWorldDaysElapsed());
    const std::string cityId = player.getCurrentCityId().empty() ? "valebrume" : player.getCurrentCityId();
    int shortRemainingDays = 2;
    int longRemainingDays = 4;
    const int cycleShort = organicRotationSeed(cityId, "short", day, 2, 5, &shortRemainingDays); // Unpredictable 2..5 day turnover
    const int cycleLong = organicRotationSeed(cityId, "long", day, 4, 7, &longRemainingDays);    // Unpredictable 4..7 day turnover
    const RegionalGearSignature regional = regionalSignatureForCity(cityId);

    auto makeWeaponShopItem = [&](const DynamicWeaponTemplate& t, bool isDailyArrival, bool isConstantSlot, int estRemDays, const std::string& extraTag, int stock, int daySeed) -> ShopItem {
        const bool isRareSlot = isDailyArrival;
        RolledItemVariant var = ItemQualityAndTraitSystem::rollShopVariant(
            player, type, ItemQualityCategory::Weapon, t.id, daySeed, isRareSlot
        );
        if (isConstantSlot && var.quality == ItemQualityTier::Flawed)
        {
            var.quality = ItemQualityTier::Standard;
            if (const NativeItemTraitSpec* tr = ItemQualityAndTraitSystem::findTrait(var.traitId))
            {
                if (tr->isDefect) var.traitId = 0;
            }
        }
        const std::string encodedId = ItemQualityAndTraitSystem::encodeVariantIntoId(t.id, var);
        Weapon preview;
        tryCreateDynamicWeapon(encodedId, preview);
        const PriceMood mood = priceMoodForOffer(cityId, daySeed, encodedId);
        const int variantPricePct = ItemQualityAndTraitSystem::totalPriceMultiplierPercent(var);
        const int buy = adjustedPrice(adjustedPrice(t.basePrice, variantPricePct), mood.multiplierPercent);
        const int sell = std::max(5, preview.getValue() * 2 / 3);
        const std::string qBadge = ItemQualityAndTraitSystem::variantBadgeText(ItemQualityCategory::Weapon, var);
        std::string desc = preview.getDescription()
            + " [" + std::to_string(preview.getMinDamageBonus()) + "-" + std::to_string(preview.getMaxDamageBonus())
            + " dmg, crit +" + std::to_string(preview.getCriticalBonus()) + "] "
            + merchantAvailabilityEstimateLine(isConstantSlot, isDailyArrival, estRemDays, cityId + "|" + t.id + "|" + std::to_string(day));
        if (!var.worldContextNote.empty()) desc += " " + var.worldContextNote;
        if (!mood.note.empty()) desc += " " + mood.note;
        const std::string tagText = formatOfferTagText(isDailyArrival, extraTag);
        const std::string displayName = formatShopOfferDisplayName(t.name, qBadge, tagText, mood.badge);
        return ShopItem(encodedId, displayName, desc, ShopItemCategory::Weapon, buy, sell, stock);
    };

    auto makeArmorShopItem = [&](const DynamicArmorTemplate& t, bool isDailyArrival, bool isConstantSlot, int estRemDays, const std::string& extraTag, int stock, int daySeed) -> ShopItem {
        const bool isRareSlot = isDailyArrival;
        RolledItemVariant var = ItemQualityAndTraitSystem::rollShopVariant(
            player, type, ItemQualityCategory::Armor, t.id, daySeed, isRareSlot
        );
        if (isConstantSlot && var.quality == ItemQualityTier::Flawed)
        {
            var.quality = ItemQualityTier::Standard;
            if (const NativeItemTraitSpec* tr = ItemQualityAndTraitSystem::findTrait(var.traitId))
            {
                if (tr->isDefect) var.traitId = 0;
            }
        }
        const std::string encodedId = ItemQualityAndTraitSystem::encodeVariantIntoId(t.id, var);
        Armor preview;
        tryCreateDynamicArmor(encodedId, preview);
        const PriceMood mood = priceMoodForOffer(cityId, daySeed, encodedId);
        const int variantPricePct = ItemQualityAndTraitSystem::totalPriceMultiplierPercent(var);
        const int buy = adjustedPrice(adjustedPrice(t.basePrice, variantPricePct), mood.multiplierPercent);
        const int sell = std::max(5, preview.getValue() * 2 / 3);
        const std::string qBadge = ItemQualityAndTraitSystem::variantBadgeText(ItemQualityCategory::Armor, var);
        std::string desc = preview.getDescription()
            + " [+" + std::to_string(preview.getMaxHpBonus())
            + " PV, -" + std::to_string(preview.getDamageReduction()) + " dmg] "
            + merchantAvailabilityEstimateLine(isConstantSlot, isDailyArrival, estRemDays, cityId + "|" + t.id + "|" + std::to_string(day));
        if (!var.worldContextNote.empty()) desc += " " + var.worldContextNote;
        if (!mood.note.empty()) desc += " " + mood.note;
        const std::string tagText = formatOfferTagText(isDailyArrival, extraTag);
        const std::string displayName = formatShopOfferDisplayName(t.name, qBadge, tagText, mood.badge);
        return ShopItem(encodedId, displayName, desc, ShopItemCategory::Armor, buy, sell, stock);
    };

    auto makePotionShopItem = [&](const DynamicPotionTemplate& t, bool isDailyArrival, bool isConstantSlot, int estRemDays, const std::string& extraTag, int stock, int daySeed) -> ShopItem {
        const bool isRareSlot = isDailyArrival || (t.power >= 90);
        RolledItemVariant var = ItemQualityAndTraitSystem::rollShopVariant(
            player, type, ItemQualityCategory::Consumable, t.id, daySeed, isRareSlot
        );
        if (isConstantSlot && var.quality == ItemQualityTier::Flawed)
        {
            var.quality = ItemQualityTier::Standard;
            if (const NativeItemTraitSpec* tr = ItemQualityAndTraitSystem::findTrait(var.traitId))
            {
                if (tr->isDefect) var.traitId = 0;
            }
        }
        const std::string encodedId = ItemQualityAndTraitSystem::encodeVariantIntoId(t.id, var);
        Consumable preview;
        tryCreateDynamicConsumable(encodedId, preview);
        const PriceMood mood = priceMoodForOffer(cityId, daySeed, encodedId);
        const int variantPricePct = ItemQualityAndTraitSystem::totalPriceMultiplierPercent(var);
        const int buy = adjustedPrice(adjustedPrice(t.basePrice, variantPricePct), mood.multiplierPercent);
        const int sell = std::max(3, preview.getValue() * 2 / 3);
        const std::string qBadge = ItemQualityAndTraitSystem::variantBadgeText(ItemQualityCategory::Consumable, var);
        std::string desc = preview.getDescription() + " [Effet réel : " + preview.getPowerDisplayText() + "] "
            + merchantAvailabilityEstimateLine(isConstantSlot, isDailyArrival, estRemDays, cityId + "|" + t.id + "|" + std::to_string(day));
        if (!var.worldContextNote.empty()) desc += " " + var.worldContextNote;
        if (!mood.note.empty()) desc += " " + mood.note;
        const std::string tagText = formatOfferTagText(isDailyArrival, extraTag);
        const std::string displayName = formatShopOfferDisplayName(std::string(t.name), qBadge, tagText, mood.badge);
        return ShopItem(encodedId, displayName, desc, ShopItemCategory::Consumable, buy, sell, stock);
    };

    auto makeBlueprintShopItem = [&](const CraftingBlueprintSpec& bp, bool isDailyArrival, int estRemDays, int daySeed) -> ShopItem {
        const PriceMood mood = priceMoodForOffer(cityId, daySeed, bp.id);
        int dynamicBase = bp.shopBuyPrice;
        // Older-tier blueprints become slightly easier to acquire as the character outgrows them.
        if (bp.recommendedTier < tier)
        {
            dynamicBase = std::max(45, dynamicBase * 85 / 100);
        }
        const int buy = adjustedPrice(dynamicBase, mood.multiplierPercent);
        std::string desc = bp.description + " [Catégorie : " + bp.category + " | Palier " + tierRomanLabel(bp.recommendedTier) + "] "
            + merchantAvailabilityEstimateLine(false, isDailyArrival, estRemDays, cityId + "|" + bp.id + "|" + std::to_string(day));
        if (isBlueprintKnown(player, bp.id)) desc += " (Déjà connu)";
        if (!mood.note.empty()) desc += " " + mood.note;
        const std::string tagText = formatOfferTagText(isDailyArrival);
        const std::string displayName = formatShopOfferDisplayName(bp.name, "", tagText, mood.badge);
        return ShopItem("dyn_bp_" + bp.id, displayName, desc, ShopItemCategory::Information, buy, 0, 1, false);
    };

    // 1. Weapons (Weapon shop & Blacksmith) — 10-tier offers + city regional specialty
    if ((type == ShopType::Weapon || type == ShopType::Blacksmith) && level >= 5)
    {
        std::vector<const DynamicWeaponTemplate*> tierPool;
        std::vector<const DynamicWeaponTemplate*> nextTierPool;
        for (const DynamicWeaponTemplate& t : weaponTemplates())
        {
            if (t.tier == tier) tierPool.push_back(&t);
            else if (t.tier == std::min(MAX_GEAR_TIER, tier + 1) && tier < MAX_GEAR_TIER) nextTierPool.push_back(&t);
        }

        if (!tierPool.empty())
        {
            auto pickDistinctFrom = [&](const std::vector<const DynamicWeaponTemplate*>& pool, std::size_t startIdx) -> const DynamicWeaponTemplate* {
                for (std::size_t offset = 0; offset < pool.size(); ++offset)
                {
                    const DynamicWeaponTemplate* candidate = pool[(startIdx + offset) % pool.size()];
                    bool exists = false;
                    for (const ShopItem& existing : shop.getItems())
                    {
                        if (existing.getId() == candidate->id) { exists = true; break; }
                    }
                    if (!exists) return candidate;
                }
                return nullptr;
            };

            const std::size_t constIdx = stableHash(cityId + "|wpn_const|" + std::to_string(tier)) % tierPool.size();
            if (const DynamicWeaponTemplate* c = pickDistinctFrom(tierPool, constIdx))
            {
                addUniqueDynamicItem(shop, makeWeaponShopItem(*c, false, true, 0, "", 2, cycleShort));
            }

            const std::size_t weekIdx = stableHash(cityId + "|wpn_7d|" + std::to_string(cycleLong)) % tierPool.size();
            if (const DynamicWeaponTemplate* w7 = pickDistinctFrom(tierPool, weekIdx))
            {
                addUniqueDynamicItem(shop, makeWeaponShopItem(*w7, false, false, longRemainingDays, "", 1, cycleLong));
            }

            const std::size_t idx3d = stableHash(cityId + "|wpn_3d|" + std::to_string(cycleShort)) % tierPool.size();
            if (const DynamicWeaponTemplate* w3 = pickDistinctFrom(tierPool, idx3d))
            {
                addUniqueDynamicItem(shop, makeWeaponShopItem(*w3, false, false, shortRemainingDays, "", 1, cycleShort));
            }

            const auto& dailyPool = (!nextTierPool.empty() && (stableHash(cityId + "|wpn_daily_hi|" + std::to_string(day)) % 3u == 0u))
                ? nextTierPool
                : tierPool;
            const std::size_t dailyIdx = stableHash(cityId + "|wpn_day|" + std::to_string(day)) % dailyPool.size();
            if (const DynamicWeaponTemplate* wd = pickDistinctFrom(dailyPool, dailyIdx))
            {
                addUniqueDynamicItem(shop, makeWeaponShopItem(*wd, true, false, 1, "", 1, day));
            }

            // Occasional rare low-tier weapon still findable at high level (old stock)
            if (tier >= 3 && (stableHash(cityId + "|wpn_old|" + std::to_string(day)) % 4u == 0u))
            {
                std::vector<const DynamicWeaponTemplate*> lowerPool;
                for (const DynamicWeaponTemplate& t : weaponTemplates())
                {
                    if (t.tier < tier) lowerPool.push_back(&t);
                }
                if (!lowerPool.empty())
                {
                    const std::size_t oldIdx = stableHash(cityId + "|wpn_old_pick|" + std::to_string(day)) % lowerPool.size();
                    if (const DynamicWeaponTemplate* oldW = pickDistinctFrom(lowerPool, oldIdx))
                    {
                        addUniqueDynamicItem(shop, makeWeaponShopItem(*oldW, true, false, 1, "stock ancien", 1, day));
                    }
                }
            }

            // Regional specialty weapon of the current city (scaled to player's tier 1..10 + organic rotation)
            const std::string regBaseId = "dyn_reg_wpn_" + regional.cityId + "_t" + std::to_string(tier);
            RolledItemVariant regVar = ItemQualityAndTraitSystem::rollShopVariant(
                player, type, ItemQualityCategory::Weapon, regBaseId, cycleLong, true
            );
            if (static_cast<int>(regVar.quality) < static_cast<int>(ItemQualityTier::Standard))
            {
                regVar.quality = ItemQualityTier::Standard;
                if (const NativeItemTraitSpec* tr = ItemQualityAndTraitSystem::findTrait(regVar.traitId))
                {
                    if (tr->isDefect) regVar.traitId = 0;
                }
            }
            const std::string regId = ItemQualityAndTraitSystem::encodeVariantIntoId(regBaseId, regVar);
            const TierGearCurve& rc = tierCurves()[static_cast<std::size_t>(tier - 1)];
            const PriceMood regMood = priceMoodForOffer(cityId, cycleLong, regId);
            const int regVarPct = ItemQualityAndTraitSystem::totalPriceMultiplierPercent(regVar);
            const int regBuy = adjustedPrice(adjustedPrice(rc.wpnPrice * 116 / 100, regVarPct), regMood.multiplierPercent);
            const std::string regQBadge = ItemQualityAndTraitSystem::variantBadgeText(ItemQualityCategory::Weapon, regVar);
            std::string regDesc = regional.loreNote
                + " [Palier " + roman + " | Régional | " + regional.resistanceTag + " | " + regional.weaknessTag + "] "
                + merchantAvailabilityEstimateLine(false, false, longRemainingDays, cityId + "|" + regBaseId + "|" + std::to_string(day));
            if (!regVar.worldContextNote.empty()) regDesc += " " + regVar.worldContextNote;
            if (!regMood.note.empty()) regDesc += " " + regMood.note;
            addUniqueDynamicItem(
                shop,
                ShopItem(
                    regId,
                    formatShopOfferDisplayName(regional.weaponPrefix, regQBadge, formatOfferTagText(false, "régional"), regMood.badge),
                    regDesc,
                    ShopItemCategory::Weapon,
                    regBuy,
                    std::max(10, adjustedPrice(rc.wpnPrice * 38 / 100, regVarPct)),
                    1
                )
            );
        }
    }

    // 2. Armors (Armor shop & Blacksmith) — 10-tier offers + city regional specialty
    if ((type == ShopType::Armor || type == ShopType::Blacksmith) && level >= 5)
    {
        std::vector<const DynamicArmorTemplate*> tierPool;
        std::vector<const DynamicArmorTemplate*> nextTierPool;
        for (const DynamicArmorTemplate& t : armorTemplates())
        {
            if (t.tier == tier) tierPool.push_back(&t);
            else if (t.tier == std::min(MAX_GEAR_TIER, tier + 1) && tier < MAX_GEAR_TIER) nextTierPool.push_back(&t);
        }

        if (!tierPool.empty())
        {
            auto pickDistinctArmorFrom = [&](const std::vector<const DynamicArmorTemplate*>& pool, std::size_t startIdx) -> const DynamicArmorTemplate* {
                for (std::size_t offset = 0; offset < pool.size(); ++offset)
                {
                    const DynamicArmorTemplate* candidate = pool[(startIdx + offset) % pool.size()];
                    bool exists = false;
                    for (const ShopItem& existing : shop.getItems())
                    {
                        if (existing.getId() == candidate->id) { exists = true; break; }
                    }
                    if (!exists) return candidate;
                }
                return nullptr;
            };

            const std::size_t constIdx = std::min<std::size_t>(1, tierPool.size() - 1);
            if (const DynamicArmorTemplate* c = pickDistinctArmorFrom(tierPool, constIdx))
            {
                addUniqueDynamicItem(shop, makeArmorShopItem(*c, false, true, 0, "", 2, cycleShort));
            }

            const std::size_t idx7d = stableHash(cityId + "|arm_7d|" + std::to_string(cycleLong)) % tierPool.size();
            if (const DynamicArmorTemplate* a7 = pickDistinctArmorFrom(tierPool, idx7d))
            {
                addUniqueDynamicItem(shop, makeArmorShopItem(*a7, false, false, longRemainingDays, "", 1, cycleLong));
            }

            const auto& dailyPool = (!nextTierPool.empty() && (stableHash(cityId + "|arm_daily_hi|" + std::to_string(day)) % 3u == 0u))
                ? nextTierPool
                : tierPool;
            const std::size_t dailyIdx = stableHash(cityId + "|arm_day|" + std::to_string(day)) % dailyPool.size();
            if (const DynamicArmorTemplate* ad = pickDistinctArmorFrom(dailyPool, dailyIdx))
            {
                addUniqueDynamicItem(shop, makeArmorShopItem(*ad, true, false, 1, "", 1, day));
            }

            // Occasional rare low-tier armor still findable at high level (old stock)
            if (tier >= 3 && (stableHash(cityId + "|arm_old|" + std::to_string(day)) % 4u == 0u))
            {
                std::vector<const DynamicArmorTemplate*> lowerPool;
                for (const DynamicArmorTemplate& t : armorTemplates())
                {
                    if (t.tier < tier) lowerPool.push_back(&t);
                }
                if (!lowerPool.empty())
                {
                    const std::size_t oldIdx = stableHash(cityId + "|arm_old_pick|" + std::to_string(day)) % lowerPool.size();
                    if (const DynamicArmorTemplate* oldA = pickDistinctArmorFrom(lowerPool, oldIdx))
                    {
                        addUniqueDynamicItem(shop, makeArmorShopItem(*oldA, true, false, 1, "stock ancien", 1, day));
                    }
                }
            }

            // Regional specialty armor of the current city (scaled to player's tier 1..10 + organic rotation)
            const std::string regBaseId = "dyn_reg_arm_" + regional.cityId + "_t" + std::to_string(tier);
            RolledItemVariant regVar = ItemQualityAndTraitSystem::rollShopVariant(
                player, type, ItemQualityCategory::Armor, regBaseId, cycleLong, true
            );
            if (static_cast<int>(regVar.quality) < static_cast<int>(ItemQualityTier::Standard))
            {
                regVar.quality = ItemQualityTier::Standard;
                if (const NativeItemTraitSpec* tr = ItemQualityAndTraitSystem::findTrait(regVar.traitId))
                {
                    if (tr->isDefect) regVar.traitId = 0;
                }
            }
            const std::string regId = ItemQualityAndTraitSystem::encodeVariantIntoId(regBaseId, regVar);
            const TierGearCurve& rc = tierCurves()[static_cast<std::size_t>(tier - 1)];
            const PriceMood regMood = priceMoodForOffer(cityId, cycleLong, regId);
            const int regVarPct = ItemQualityAndTraitSystem::totalPriceMultiplierPercent(regVar);
            const int regBuy = adjustedPrice(adjustedPrice(rc.armPrice * 116 / 100, regVarPct), regMood.multiplierPercent);
            const std::string regQBadge = ItemQualityAndTraitSystem::variantBadgeText(ItemQualityCategory::Armor, regVar);
            std::string regDesc = regional.loreNote
                + " [Palier " + roman + " | Régional | " + regional.resistanceTag + " | " + regional.weaknessTag + "] "
                + merchantAvailabilityEstimateLine(false, false, longRemainingDays, cityId + "|" + regBaseId + "|" + std::to_string(day));
            if (!regVar.worldContextNote.empty()) regDesc += " " + regVar.worldContextNote;
            if (!regMood.note.empty()) regDesc += " " + regMood.note;
            addUniqueDynamicItem(
                shop,
                ShopItem(
                    regId,
                    formatShopOfferDisplayName(regional.armorPrefix, regQBadge, formatOfferTagText(false, "régional"), regMood.badge),
                    regDesc,
                    ShopItemCategory::Armor,
                    regBuy,
                    std::max(10, adjustedPrice(rc.armPrice * 38 / 100, regVarPct)),
                    1
                )
            );
        }
    }

    // 3. Percentage-based Consumables & Potions across all 10 tiers (Consumable shop & Alchemist)
    if (type == ShopType::Consumable || type == ShopType::Alchemist)
    {
        std::vector<const DynamicPotionTemplate*> rareLowerPotions;
        for (const DynamicPotionTemplate& t : potionTemplates())
        {
            if (level < t.minLevel) continue;
            // Lower-tier potions remain findable at high level, but rarer (occasional shelf rotation) instead of cluttering daily stock.
            if (t.type == ConsumableType::Healing && t.tier < std::max(1, tier - 2))
            {
                rareLowerPotions.push_back(&t);
                continue;
            }
            if (t.type == ConsumableType::Damage && t.tier < std::max(1, tier - 3))
            {
                rareLowerPotions.push_back(&t);
                continue;
            }
            if (t.type == ConsumableType::Healing)
            {
                if (t.power <= 85)
                {
                    const bool isConst = (t.tier <= tier);
                    addUniqueDynamicItem(shop, makePotionShopItem(t, false, isConst, isConst ? 0 : shortRemainingDays, "", t.baseStock, cycleShort));
                }
                else if (t.power < 100)
                {
                    addUniqueDynamicItem(shop, makePotionShopItem(t, false, false, longRemainingDays, "", t.baseStock, cycleLong));
                }
                else
                {
                    addUniqueDynamicItem(shop, makePotionShopItem(t, true, false, 1, "", t.baseStock, day));
                }
            }
            else if (t.tier <= tier + 1)
            {
                addUniqueDynamicItem(shop, makePotionShopItem(t, false, false, shortRemainingDays, "", t.baseStock, cycleShort));
            }
        }

        if (!rareLowerPotions.empty() && (stableHash(cityId + "|pot_old|" + std::to_string(day)) % 3u == 0u))
        {
            const std::size_t idx = stableHash(cityId + "|pot_old_pick|" + std::to_string(day)) % rareLowerPotions.size();
            addUniqueDynamicItem(shop, makePotionShopItem(*rareLowerPotions[idx], true, false, 1, "fonds d'étagère", 2, day));
        }
    }

    // 4. Crafting Blueprints (Library, Blacksmith, Alchemist, BlackMarket)
    if (type == ShopType::Library || type == ShopType::Blacksmith || type == ShopType::Alchemist || type == ShopType::BlackMarket)
    {
        std::vector<const CraftingBlueprintSpec*> pool;
        const int maxBpTier = std::min(MAX_GEAR_TIER, tier + 2);
        for (const CraftingBlueprintSpec& bp : allBlueprints())
        {
            if (bp.starterKnown || bp.recommendedTier > maxBpTier) continue;
            if (type == ShopType::Alchemist && bp.category != "Potion") continue;
            if (type == ShopType::Blacksmith && bp.category == "Potion") continue;
            pool.push_back(&bp);
        }

        if (!pool.empty())
        {
            const std::size_t idx7d = stableHash(cityId + "|bp7d|" + std::to_string(static_cast<int>(type)) + "|" + std::to_string(cycleLong)) % pool.size();
            addUniqueDynamicItem(shop, makeBlueprintShopItem(*pool[idx7d], false, longRemainingDays, cycleLong));

            if (pool.size() > 1)
            {
                std::size_t idx3d = stableHash(cityId + "|bp3d|" + std::to_string(static_cast<int>(type)) + "|" + std::to_string(cycleShort)) % pool.size();
                if (idx3d == idx7d) idx3d = (idx3d + 1) % pool.size();
                addUniqueDynamicItem(shop, makeBlueprintShopItem(*pool[idx3d], false, shortRemainingDays, cycleShort));

                if (pool.size() > 2)
                {
                    std::size_t idxDay = stableHash(cityId + "|bpday|" + std::to_string(static_cast<int>(type)) + "|" + std::to_string(day)) % pool.size();
                    while (idxDay == idx7d || idxDay == idx3d) idxDay = (idxDay + 1) % pool.size();
                    addUniqueDynamicItem(shop, makeBlueprintShopItem(*pool[idxDay], true, 1, day));
                }
            }
        }
    }
}

bool DynamicGearAndBlueprintSystem::canCraftBlueprint(const Player& player, const std::string& blueprintId)
{
    const CraftingBlueprintSpec* bp = findBlueprint(blueprintId);
    if (bp == nullptr || !isBlueprintKnown(player, blueprintId)) return false;
    for (const BlueprintIngredientSpec& ing : bp->ingredients)
    {
        if (player.getInventory().countMaterialById(ing.materialId) < ing.quantity)
        {
            return false;
        }
    }
    return true;
}

bool DynamicGearAndBlueprintSystem::craftBlueprint(
    Player& player,
    const std::string& blueprintId,
    std::vector<std::string>& outLines
)
{
    const CraftingBlueprintSpec* bp = findBlueprint(blueprintId);
    if (bp == nullptr)
    {
        outLines.push_back("Plan introuvable.");
        return false;
    }
    if (!isBlueprintKnown(player, blueprintId))
    {
        outLines.push_back("Tu n'as pas encore appris ce plan.");
        return false;
    }
    // Measure average quality weight of available ingredients BEFORE consuming them so pure/exceptional materials lift the crafted result!
    int totalQualityPts = 0;
    int totalIngredientCount = 0;
    for (const BlueprintIngredientSpec& ing : bp->ingredients)
    {
        const int owned = player.getInventory().countMaterialById(ing.materialId);
        if (owned < ing.quantity)
        {
            outLines.push_back("Composant manquant : " + ing.displayName + " (" + std::to_string(owned) + "/" + std::to_string(ing.quantity) + ").");
            return false;
        }
        const int pts = player.getInventory().countMaterialQualityPointsById(ing.materialId);
        if (owned > 0)
        {
            totalQualityPts += (pts * ing.quantity * 10) / owned;
            totalIngredientCount += ing.quantity;
        }
    }
    const int avgMaterialWeightX10 = (totalIngredientCount > 0) ? std::max(10, totalQualityPts / totalIngredientCount) : 20;

    for (const BlueprintIngredientSpec& ing : bp->ingredients)
    {
        if (!player.getInventory().removeMaterialQuantityById(ing.materialId, ing.quantity))
        {
            outLines.push_back("Erreur lors du prélèvement de " + ing.displayName + ".");
            return false;
        }
    }

    const bool specialist = isArtisanSpecialist(player, bp->category);
    const int priorCrafts = player.getCanonicalJournalCategoryTotal("plans_artisanat_fabriques");
    const ItemQualityCategory craftCat = (bp->category == "Potion")
        ? ItemQualityCategory::Consumable
        : ((bp->category == "Arme") ? ItemQualityCategory::Weapon : ItemQualityCategory::Armor);
    const RolledItemVariant craftVariant = ItemQualityAndTraitSystem::rollCraftVariant(
        player, craftCat, bp->id, avgMaterialWeightX10, specialist, priorCrafts
    );
    const bool isMasterworkOrAbove = static_cast<int>(craftVariant.quality) >= static_cast<int>(ItemQualityTier::Masterwork);

    auto recordCraftVariantTrophies = [&](const std::string& itemName) {
        if (isMasterworkOrAbove)
        {
            player.recordCanonicalEvent("crafts_maitre_oeuvre", bp->id, itemName, 1);
        }
        if (craftVariant.traitId > 0 || craftVariant.secondTraitId > 0)
        {
            player.recordCanonicalEvent("objet_trait_natif", bp->id, itemName, 1);
        }
        if (ItemQualityAndTraitSystem::isHighLegendQuality(craftVariant.quality))
        {
            player.recordCanonicalEvent("objet_qualite_legende", bp->id, itemName, 1);
        }
        if (ItemQualityAndTraitSystem::isFlawedQuality(craftVariant.quality))
        {
            player.recordCanonicalEvent("objet_qualite_defectueuse", bp->id, itemName, 1);
        }
        if (bp->outputDynamicItemId.rfind("dyn_reg_", 0) == 0)
        {
            player.recordCanonicalEvent("pieces_regionales_obtenues", bp->outputDynamicItemId, itemName, 1);
        }
    };

    if (bp->category == "Potion")
    {
        Consumable pot;
        if (!tryCreateDynamicConsumable(bp->outputDynamicItemId, pot)) return false;
        pot = ItemQualityAndTraitSystem::applyVariantToConsumable(pot, craftVariant);
        const int createdCount = specialist ? 2 : 1;
        for (int i = 0; i < createdCount; ++i)
        {
            player.getInventory().addConsumable(pot);
        }
        player.recordCanonicalEvent("crafts_potions_pct", bp->id, pot.getName(), createdCount);
        recordCraftVariantTrophies(pot.getName());
        outLines.push_back("Fabrication réussie : " + pot.getName() + " x" + std::to_string(createdCount) + " (" + pot.getPowerDisplayText() + ").");
        if (specialist) outLines.push_back("Bonus de métier (Alchimiste/Herboriste) : une seconde fiole est obtenue avec les mêmes composants !");
    }
    else if (bp->category == "Arme")
    {
        Weapon w;
        if (!tryCreateDynamicWeapon(bp->outputDynamicItemId, w)) return false;
        w = ItemQualityAndTraitSystem::applyVariantToWeapon(w, craftVariant);
        player.getInventory().addWeapon(w);
        recordCraftVariantTrophies(w.getName());
        outLines.push_back("Arme forgée : " + w.getName() + " (" + std::to_string(w.getMinDamageBonus()) + "-" + std::to_string(w.getMaxDamageBonus()) + " dmg).");
    }
    else if (bp->category == "Armure")
    {
        Armor a;
        if (!tryCreateDynamicArmor(bp->outputDynamicItemId, a)) return false;
        a = ItemQualityAndTraitSystem::applyVariantToArmor(a, craftVariant);
        player.getInventory().addArmor(a);
        recordCraftVariantTrophies(a.getName());
        outLines.push_back("Armure assemblée : " + a.getName() + " (+" + std::to_string(a.getMaxHpBonus()) + " PV, -" + std::to_string(a.getDamageReduction()) + " dmg).");
    }

    player.recordCanonicalEvent("plans_artisanat_fabriques", bp->id, bp->name, 1);
    player.recordCanonicalEvent("artisanat_combat", bp->id, bp->name, 1);
    return true;
}

void DynamicGearAndBlueprintSystem::openBlueprintWorkshopMenu(Player& player)
{
    while (true)
    {
        std::vector<const CraftingBlueprintSpec*> known;
        for (const CraftingBlueprintSpec& bp : allBlueprints())
        {
            if (isBlueprintKnown(player, bp.id)) known.push_back(&bp);
        }

        MenuScreen screen("PLANS & ARTISANAT AVANCÉ", "inventory.craft.blueprints");
        screen.addSubtitle("Plans appris : " + std::to_string(known.size()) + " / " + std::to_string(totalBlueprintCount()));
        screen.addLine("Astuce : achète de nouveaux plans en Bibliothèque / Forgeron / Alchimiste / Marché noir (cycles 7j, 3j & Jour J) ou découvre-les en exploration et sur les boss !");
        screen.addBackOption("Retour à l'atelier", "inventory.craft.blueprints.back");

        for (std::size_t i = 0; i < known.size(); ++i)
        {
            const CraftingBlueprintSpec& bp = *known[i];
            const bool craftable = canCraftBlueprint(player, bp.id);
            std::ostringstream hint;
            hint << "[" << bp.category << " | Palier " << tierRomanLabel(bp.recommendedTier) << "] ";
            for (std::size_t j = 0; j < bp.ingredients.size(); ++j)
            {
                const auto& ing = bp.ingredients[j];
                const int owned = player.getInventory().countMaterialById(ing.materialId);
                if (j > 0) hint << ", ";
                hint << ing.displayName << " " << owned << "/" << ing.quantity;
            }
            screen.addOption(
                static_cast<int>(i + 1),
                bp.name + (craftable ? " [Prêt]" : " [Composants manquants]"),
                hint.str(),
                true,
                "inventory.craft.blueprint." + bp.id
            );
        }

        const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis un plan affiché.");
        Console::clear();
        if (choice == 0) return;

        if (choice >= 1 && choice <= static_cast<int>(known.size()))
        {
            const CraftingBlueprintSpec& bp = *known[static_cast<std::size_t>(choice - 1)];
            std::vector<std::string> lines;
            const bool ok = craftBlueprint(player, bp.id, lines);
            MessageScreen::show(
                ok ? "FABRICATION RÉUSSIE" : "FABRICATION IMPOSSIBLE",
                ok ? "inventory.craft.blueprint.ok" : "inventory.craft.blueprint.fail",
                lines,
                false
            );
        }
    }
}
