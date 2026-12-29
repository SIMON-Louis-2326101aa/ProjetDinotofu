// EN: DynamicGearAndBlueprintSystem.cpp implements level-scaled equipment/potions, shop stock cycles (Constant/3-day/Daily),
//     promo/high-demand pricing, and learnable/discoverable crafting blueprints (potions, weapons, armors).
// FR: DynamicGearAndBlueprintSystem.cpp implémente l'équipement et les potions évolutifs, les cycles boutique (Constant/3j/Jour J),
//     les prix Promo/Convoité, et les plans d'artisanat achetables/découvrables (potions, armes, armures).

#include "economy/shop/DynamicGearAndBlueprintSystem.hpp"

#include "core/Console.hpp"
#include "core/Random.hpp"
#include "economy/Money.hpp"
#include "economy/shop/ShopItem.hpp"
#include "economy/shop/ShopItemCategory.hpp"
#include "entity/Player.hpp"
#include "interface/TerminalInterface.hpp"
#include "interface/menu/common/MessageScreen.hpp"
#include "interface/model/MenuScreen.hpp"
#include "item/armor/ArmorType.hpp"
#include "item/consumable/ConsumableType.hpp"
#include "item/weapon/WeaponType.hpp"

#include <algorithm>
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

namespace
{
    std::uint32_t stableHash(const std::string& s)
    {
        std::uint32_t h = 2166136261u;
        for (unsigned char c : s)
        {
            h ^= c;
            h *= 16777619u;
        }
        return h;
    }

    struct DynamicWeaponTemplate
    {
        const char* id;
        const char* name;
        const char* description;
        int tier;
        WeaponType type;
        int minDamage;
        int maxDamage;
        int criticalBonus;
        int durability;
        int basePrice; // economy units (1 unit = 1 PF = 10 PC)
    };

    struct DynamicArmorTemplate
    {
        const char* id;
        const char* name;
        const char* description;
        int tier;
        ArmorType type;
        int maxHpBonus;
        int damageReduction;
        int durability;
        int basePrice;
    };

    struct DynamicPotionTemplate
    {
        const char* id;
        const char* name;
        const char* description;
        int minLevel;
        ConsumableType type;
        int power;
        bool percentageBased;
        int basePrice;
        int baseStock;
    };

    const std::vector<DynamicWeaponTemplate>& weaponTemplates()
    {
        static const std::vector<DynamicWeaponTemplate> catalog = {
            // Tier 1 (niv. 15-34)
            {"dyn_wpn_t1_sword", "Épée d'acier de sentinelle", "Lame équilibrée de palier I, forgée pour encaisser les premiers boss.", 1, WeaponType::Sword, 13, 24, 11, 165, 360},
            {"dyn_wpn_t1_dagger", "Dague de vif-argent", "Dague vive et nerveuse, idéale pour les critiques rapides.", 1, WeaponType::Dagger, 11, 21, 16, 150, 330},
            {"dyn_wpn_t1_spear", "Lance de patrouille d'argent", "Allonge sûre et pointe renforcée pour tenir la distance.", 1, WeaponType::Spear, 14, 25, 10, 170, 370},
            {"dyn_wpn_t1_bow", "Arc recourbé de cime", "Bois tendu offrant un tir régulier sur les cibles rapides.", 1, WeaponType::Bow, 12, 23, 13, 155, 355},
            {"dyn_wpn_t1_staff", "Bâton de quartz clair", "Catalyseur de palier I stabilisant les incantations offensives.", 1, WeaponType::Staff, 11, 22, 13, 160, 350},
            {"dyn_wpn_t1_axe", "Hache de garde-frontière", "Tranchant lourd capable d'entamer les carapaces solides.", 1, WeaponType::Axe, 16, 29, 9, 175, 390},
            {"dyn_wpn_t1_hammer", "Marteau de forge lourde", "Masse de chantier reconvertie : frappe sourde sur armures.", 1, WeaponType::Hammer, 15, 28, 8, 185, 385},

            // Tier 2 (niv. 35-64)
            {"dyn_wpn_t2_sword", "Lame runique de vétéran", "Acier gravé de palier II : coupe nette et tenue prolongée.", 2, WeaponType::Sword, 26, 46, 20, 205, 820},
            {"dyn_wpn_t2_dagger", "Dague des ombres courtes", "Lame sombre de palier II aux critiques tranchants.", 2, WeaponType::Dagger, 22, 41, 28, 185, 760},
            {"dyn_wpn_t2_spear", "Hallebarde de bastion", "Arme d'hast de citadelle, redoutable contre les charges.", 2, WeaponType::Spear, 28, 49, 18, 215, 850},
            {"dyn_wpn_t2_bow", "Arc long de vent vif", "Arc de chasseur chevronné : cadence stable et impact sec.", 2, WeaponType::Bow, 24, 44, 23, 195, 810},
            {"dyn_wpn_t2_staff", "Sceptre de saphir pur", "Catalyseur de palier II amplifiant les sorts élémentaires.", 2, WeaponType::Staff, 23, 43, 24, 200, 800},
            {"dyn_wpn_t2_axe", "Hache double des falaises", "Hache à double tranchant forgée pour briser les gardes.", 2, WeaponType::Axe, 31, 55, 16, 220, 890},
            {"dyn_wpn_t2_hammer", "Marteau brise-carapace", "Tête lestée de fer froid conçue contre les colosses.", 2, WeaponType::Hammer, 30, 53, 15, 235, 880},

            // Tier 3 (niv. 65-109)
            {"dyn_wpn_t3_sword", "Espadon de cobalt gravé", "Grande lame de palier III taillée pour affronter les avatars divins.", 3, WeaponType::Sword, 50, 88, 36, 250, 1850},
            {"dyn_wpn_t3_dagger", "Dague d'éclat nocturne", "Lame furtive de palier III : précision chirurgicale et critiques mortels.", 3, WeaponType::Dagger, 44, 78, 52, 225, 1720},
            {"dyn_wpn_t3_spear", "Lance draconique tempérée", "Pointe trempée à l'huile d'écaille pour percer les défenses épaisses.", 3, WeaponType::Spear, 54, 94, 32, 260, 1920},
            {"dyn_wpn_t3_bow", "Arc de bois chantant", "Arc de palier III vibrant à l'unisson avec la tension du tireur.", 3, WeaponType::Bow, 48, 84, 42, 235, 1820},
            {"dyn_wpn_t3_staff", "Bâton d'arcane souverain", "Catalyseur de haute académie : puissance brute et stabilité.", 3, WeaponType::Staff, 46, 82, 44, 240, 1800},
            {"dyn_wpn_t3_axe", "Hache de fureur ancienne", "Lame massive de palier III punissant chaque ouverture.", 3, WeaponType::Axe, 60, 105, 30, 270, 2020},
            {"dyn_wpn_t3_hammer", "Marteau des piliers", "Masse colossale de palier III ébranlant même les gardiens.", 3, WeaponType::Hammer, 58, 102, 28, 285, 1980},

            // Tier 4 (niv. 110-164)
            {"dyn_wpn_t4_sword", "Lame d'orichalque scellé", "Épée de palier IV capable de tenir tête aux souverains anciens.", 4, WeaponType::Sword, 90, 154, 62, 300, 3900},
            {"dyn_wpn_t4_dagger", "Dague de faille silencieuse", "Lame de palier IV glissant dans le moindre interstice de garde.", 4, WeaponType::Dagger, 80, 138, 88, 275, 3650},
            {"dyn_wpn_t4_spear", "Lance des remparts d'or", "Arme d'hast de palier IV forgée pour les champs de bataille légendaires.", 4, WeaponType::Spear, 96, 164, 56, 310, 4050},
            {"dyn_wpn_t4_bow", "Arc de lune haute", "Arc de palier IV dont les traits fendent la brume et l'armure.", 4, WeaponType::Bow, 86, 148, 72, 285, 3820},
            {"dyn_wpn_t4_staff", "Sceptre d'éther condensé", "Catalyseur de palier IV concentrant un flux d'énergie pur.", 4, WeaponType::Staff, 84, 145, 76, 290, 3780},
            {"dyn_wpn_t4_axe", "Hache du titan déchu", "Tranchant titanesque de palier IV aux coups dévastateurs.", 4, WeaponType::Axe, 108, 182, 52, 320, 4250},
            {"dyn_wpn_t4_hammer", "Marteau de jugement lourd", "Masse runique de palier IV écrasant toute garde obstinée.", 4, WeaponType::Hammer, 104, 176, 48, 340, 4180},

            // Tier 5 (niv. 165-214)
            {"dyn_wpn_t5_sword", "Épée d'obsidienne astrale", "Lame de palier V forgée pour les rois, reines et horreurs terminales.", 5, WeaponType::Sword, 145, 245, 96, 355, 7400},
            {"dyn_wpn_t5_dagger", "Dague d'éclipse vive", "Dague de palier V aux frappes éclair et critiques redoutables.", 5, WeaponType::Dagger, 130, 220, 136, 325, 6950},
            {"dyn_wpn_t5_spear", "Lance du seuil éternel", "Pointe de palier V taillée pour percer les entités du destin.", 5, WeaponType::Spear, 154, 260, 88, 365, 7650},
            {"dyn_wpn_t5_bow", "Arc des constellations", "Arc de palier V tendu de fibres astrales, précis à toute distance.", 5, WeaponType::Bow, 138, 236, 112, 335, 7250},
            {"dyn_wpn_t5_staff", "Bâton de convergence pure", "Catalyseur de palier V canalisant les éléments sans trembler.", 5, WeaponType::Staff, 136, 232, 118, 345, 7200},
            {"dyn_wpn_t5_axe", "Hache des rois oubliés", "Hache colossale de palier V pour briser les souverains.", 5, WeaponType::Axe, 172, 290, 82, 375, 8000},
            {"dyn_wpn_t5_hammer", "Marteau de forge primordiale", "Masse de palier V lourde comme un rempart.", 5, WeaponType::Hammer, 166, 280, 76, 395, 7850},

            // Tier 6 (niv. 215-255)
            {"dyn_wpn_t6_sword", "Lame du firmament brisé", "Chef-d'œuvre de palier VI conçu pour les sources terminales et le test ultime.", 6, WeaponType::Sword, 215, 355, 140, 420, 12800},
            {"dyn_wpn_t6_dagger", "Dague du néant calme", "Lame ultime de palier VI aux critiques foudroyants.", 6, WeaponType::Dagger, 192, 320, 195, 390, 12100},
            {"dyn_wpn_t6_spear", "Lance d'origine scellée", "Arme d'hast ultime de palier VI perçant même les failles.", 6, WeaponType::Spear, 228, 376, 128, 435, 13200},
            {"dyn_wpn_t6_bow", "Arc du crépuscule absolu", "Arc ultime de palier VI aux tirs implacables.", 6, WeaponType::Bow, 204, 342, 162, 400, 12500},
            {"dyn_wpn_t6_staff", "Sceptre des quatre échos", "Catalyseur ultime de palier VI résonnant avec tout le continent.", 6, WeaponType::Staff, 200, 336, 170, 410, 12400},
            {"dyn_wpn_t6_axe", "Hache de rupture ultime", "Tranchant ultime de palier VI taillé pour abattre l'impossible.", 6, WeaponType::Axe, 252, 418, 120, 450, 13800},
            {"dyn_wpn_t6_hammer", "Marteau d'Atlas restauré", "Masse ultime de palier VI inspirée du protecteur déchu.", 6, WeaponType::Hammer, 244, 404, 112, 470, 13500}
        };
        return catalog;
    }

    const std::vector<DynamicArmorTemplate>& armorTemplates()
    {
        static const std::vector<DynamicArmorTemplate> catalog = {
            // Tier 1 (niv. 15-34)
            {"dyn_arm_t1_light", "Manteau tissé de veille", "Tenue souple de palier I : mobilité préservée et bonne résistance.", 1, ArmorType::Leather, 75, 6, 165, 340},
            {"dyn_arm_t1_medium", "Cotte d'écailles de sentinelle", "Armure moyenne de palier I équilibrant défense et agilité.", 1, ArmorType::Chainmail, 110, 10, 185, 390},
            {"dyn_arm_t1_heavy", "Cuirasse de bastion local", "Armure lourde de palier I pour encaisser les coups de boss.", 1, ArmorType::Plate, 150, 14, 210, 440},

            // Tier 2 (niv. 35-64)
            {"dyn_arm_t2_light", "Robe d'éther renforcé", "Tenue arcanique souple de palier II protégeant sans alourdir.", 2, ArmorType::Magical, 145, 13, 200, 780},
            {"dyn_arm_t2_medium", "Harnais de mailles runiques", "Armure moyenne de palier II aux anneaux gravés.", 2, ArmorType::Chainmail, 210, 19, 225, 880},
            {"dyn_arm_t2_heavy", "Plaques de fer froid", "Armure lourde de palier II encaissant les charges brutales.", 2, ArmorType::Plate, 285, 25, 255, 980},

            // Tier 3 (niv. 65-109)
            {"dyn_arm_t3_light", "Voile de soie draconique", "Armure légère de palier III tissée de fils résistants.", 3, ArmorType::Leather, 280, 24, 245, 1750},
            {"dyn_arm_t3_medium", "Brigandine de cobalt", "Armure moyenne de palier III forgée pour les chasses d'avatars.", 3, ArmorType::Chainmail, 395, 34, 275, 1980},
            {"dyn_arm_t3_heavy", "Harnois de guerre scellé", "Armure lourde de palier III conçue pour survivre aux ultimes.", 3, ArmorType::Plate, 520, 44, 310, 2200},

            // Tier 4 (niv. 110-164)
            {"dyn_arm_t4_light", "Tunique d'orichalque souple", "Tenue légère de palier IV protégeant sans sacrifier l'esquive.", 4, ArmorType::Magical, 470, 38, 295, 3700},
            {"dyn_arm_t4_medium", "Cuirasse des remparts d'or", "Armure moyenne de palier IV d'une robustesse exceptionnelle.", 4, ArmorType::Chainmail, 660, 52, 330, 4150},
            {"dyn_arm_t4_heavy", "Armure complète des gardiens", "Armure lourde de palier IV digne des plus grands remparts.", 4, ArmorType::Plate, 860, 66, 370, 4600},

            // Tier 5 (niv. 165-214)
            {"dyn_arm_t5_light", "Manteau d'éclipse astrale", "Tenue légère de palier V aux coutures imprégnées d'éther.", 5, ArmorType::Leather, 740, 56, 345, 7000},
            {"dyn_arm_t5_medium", "Écailles des rois anciens", "Armure moyenne de palier V trempée pour les batailles souveraines.", 5, ArmorType::Chainmail, 1020, 74, 385, 7800},
            {"dyn_arm_t5_heavy", "Bastion d'obsidienne", "Armure lourde de palier V encaissant les coups titanesques.", 5, ArmorType::Plate, 1320, 92, 430, 8600},

            // Tier 6 (niv. 215-255)
            {"dyn_arm_t6_light", "Habit du firmament silencieux", "Tenue ultime légère de palier VI, souple et quasi imperméable.", 6, ArmorType::Magical, 1080, 78, 405, 12200},
            {"dyn_arm_t6_medium", "Harnois d'origine équilibré", "Armure ultime moyenne de palier VI pour affronter le sommet.", 6, ArmorType::Chainmail, 1480, 102, 450, 13400},
            {"dyn_arm_t6_heavy", "Rempart absolu d'Atlas", "Armure ultime lourde de palier VI : protection maximale connue.", 6, ArmorType::Plate, 1920, 128, 500, 14800}
        };
        return catalog;
    }

    const std::vector<DynamicPotionTemplate>& potionTemplates()
    {
        static const std::vector<DynamicPotionTemplate> catalog = {
            {"dyn_pot_heal_35", "Décoction de terrain (35 % PV)", "Potion proportionnelle fiable : restaure 35 % de tes PV max, utile à tout niveau.", 8, ConsumableType::Healing, 35, true, 55, 8},
            {"dyn_pot_heal_45", "Fiole de vitalité supérieure (45 % PV)", "Restaure 45 % de tes PV maximum : indispensable dès les premiers boss avancés.", 18, ConsumableType::Healing, 45, true, 105, 8},
            {"dyn_pot_heal_65", "Élixir de vigueur majeure (65 % PV)", "Concentré alchimique de haut palier : restaure 65 % de tes PV max.", 45, ConsumableType::Healing, 65, true, 240, 6},
            {"dyn_pot_heal_85", "Nectar de résurgence (85 % PV)", "Remède rare de vétéran : restaure 85 % de tes PV max en un geste.", 95, ConsumableType::Healing, 85, true, 480, 5},
            {"dyn_pot_heal_100", "Phiole d'aube absolue (100 % PV)", "Élixir suprême de palier final : restaure intégralement les PV (100 %).", 160, ConsumableType::Healing, 100, true, 880, 3},
            {"dyn_pot_dmg_t2", "Fiole incendiaire runique (135 %)", "Fiole offensive proportionnelle : inflige 135 % de tes dégâts max.", 25, ConsumableType::Damage, 135, true, 115, 6},
            {"dyn_pot_dmg_t4", "Bombe arcanique concentrée (185 %)", "Charge alchimique avancée : inflige 185 % de tes dégâts max.", 85, ConsumableType::Damage, 185, true, 290, 5},
            {"dyn_pot_dmg_t6", "Flasque cataclysmique (240 %)", "Mélange dévastateur de fin de jeu : inflige 240 % de tes dégâts max.", 165, ConsumableType::Damage, 240, true, 560, 4}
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
            return {pct, " [PROMO -" + std::to_string(disc) + "%]", "Promotion locale active aujourd'hui."};
        }
        if (roll >= 80u)
        {
            const int pct = (roll % 2u == 0u) ? 120 : 115;
            const int up = pct - 100;
            return {pct, " [CONVOITÉ +" + std::to_string(up) + "%]", "Article très convoité en ville : tarif légèrement relevé."};
        }
        return {100, "", ""};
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
}

int DynamicGearAndBlueprintSystem::tierForPlayerLevel(int level)
{
    if (level >= 215) return 6;
    if (level >= 165) return 5;
    if (level >= 110) return 4;
    if (level >= 65) return 3;
    if (level >= 35) return 2;
    return 1;
}

bool DynamicGearAndBlueprintSystem::isDynamicItemId(const std::string& itemId)
{
    return itemId.rfind("dyn_wpn_", 0) == 0
        || itemId.rfind("dyn_arm_", 0) == 0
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
    for (const DynamicWeaponTemplate& t : weaponTemplates())
    {
        if (itemId == t.id)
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
            return true;
        }
    }
    return false;
}

bool DynamicGearAndBlueprintSystem::tryCreateDynamicArmor(const std::string& itemId, Armor& outArmor)
{
    for (const DynamicArmorTemplate& t : armorTemplates())
    {
        if (itemId == t.id)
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
            return true;
        }
    }
    return false;
}

bool DynamicGearAndBlueprintSystem::tryCreateDynamicConsumable(const std::string& itemId, Consumable& outConsumable)
{
    for (const DynamicPotionTemplate& t : potionTemplates())
    {
        if (itemId == t.id)
        {
            outConsumable = Consumable(
                t.name,
                t.description,
                std::max(5, t.basePrice / 2),
                t.type,
                t.power,
                t.percentageBased
            );
            return true;
        }
    }
    return false;
}

const std::vector<CraftingBlueprintSpec>& DynamicGearAndBlueprintSystem::allBlueprints()
{
    static const std::vector<CraftingBlueprintSpec> blueprints = {
        // 3 starter blueprints (always known so crafting works from early game)
        {
            "bp_pot_heal_35", "Plan : Décoction de terrain (35 % PV)", "Potion", "dyn_pot_heal_35", 1, 90, true,
            "Formule de base pour brasser une potion de soin proportionnelle (35 % PV).",
            {{"bitter_healing_leaf", "Feuille amère de soin", 2}, {"slime_residue", "Résidu de slime", 1}}
        },
        {
            "bp_wpn_t1_sword", "Plan : Épée d'acier de sentinelle", "Arme", "dyn_wpn_t1_sword", 1, 160, true,
            "Schéma de forge fiable pour façonner une épée de palier I.",
            {{"rusted_metal_fragment", "Fragment de métal rouillé", 4}, {"wolf_fang", "Croc de loup", 2}}
        },
        {
            "bp_arm_t1_medium", "Plan : Cotte d'écailles de sentinelle", "Armure", "dyn_arm_t1_medium", 1, 170, true,
            "Patron d'armurier permettant d'assembler une cotte solide de palier I.",
            {{"worn_leather_piece", "Morceau de cuir abîmé", 4}, {"rusted_metal_fragment", "Fragment de métal rouillé", 3}}
        },

        // 15 buyable / discoverable blueprints across all tiers (potions, weapons, armors)
        {
            "bp_pot_heal_45", "Plan : Fiole de vitalité supérieure (45 % PV)", "Potion", "dyn_pot_heal_45", 1, 190, false,
            "Recette d'apothicaire confirmé pour distiller une fiole 45 % PV.",
            {{"bitter_healing_leaf", "Feuille amère de soin", 3}, {"mountain_blue_flower", "Fleur bleue de montagne", 1}}
        },
        {
            "bp_pot_heal_65", "Plan : Élixir de vigueur majeure (65 % PV)", "Potion", "dyn_pot_heal_65", 2, 420, false,
            "Protocole alchimique de palier intermédiaire : soin de 65 % PV max.",
            {{"mountain_blue_flower", "Fleur bleue de montagne", 2}, {"arcane_dust", "Poussière arcanique", 2}}
        },
        {
            "bp_pot_heal_85", "Plan : Nectar de résurgence (85 % PV)", "Potion", "dyn_pot_heal_85", 4, 980, false,
            "Formule rare d'alchimiste maître : restaure 85 % des PV max.",
            {{"mountain_blue_flower", "Fleur bleue de montagne", 3}, {"amber_tempering_oil", "Huile de trempe ambrée", 2}, {"arcane_dust", "Poussière arcanique", 2}}
        },
        {
            "bp_pot_dmg_t4", "Plan : Bombe arcanique concentrée (185 %)", "Potion", "dyn_pot_dmg_t4", 3, 620, false,
            "Schéma d'artificier pour concocter une charge offensive proportionnelle (185 %).",
            {{"arcane_dust", "Poussière arcanique", 3}, {"tiny_gear_spring", "Petit ressort d'engrenage", 2}}
        },
        {
            "bp_wpn_t2_dagger", "Plan : Dague des ombres courtes", "Arme", "dyn_wpn_t2_dagger", 2, 380, false,
            "Schéma discret de palier II optimisant les frappes critiques.",
            {{"runic_iron_shard", "Éclat de fer runique", 3}, {"shadow_thread", "Fil d'ombre", 1}}
        },
        {
            "bp_wpn_t2_bow", "Plan : Arc long de vent vif", "Arme", "dyn_wpn_t2_bow", 2, 390, false,
            "Plan de facteur d'arcs de palier II pour tirs rapides.",
            {{"beast_hide", "Peau de bête robuste", 2}, {"runic_iron_shard", "Éclat de fer runique", 2}}
        },
        {
            "bp_wpn_t3_sword", "Plan : Espadon de cobalt gravé", "Arme", "dyn_wpn_t3_sword", 3, 860, false,
            "Plan de maîtrise pour forger une lame de palier III contre les avatars.",
            {{"runic_iron_shard", "Éclat de fer runique", 5}, {"amber_tempering_oil", "Huile de trempe ambrée", 2}}
        },
        {
            "bp_wpn_t3_staff", "Plan : Bâton d'arcane souverain", "Arme", "dyn_wpn_t3_staff", 3, 840, false,
            "Gravures d'académie permettant d'assembler un catalyseur de palier III.",
            {{"arcane_dust", "Poussière arcanique", 5}, {"runic_iron_shard", "Éclat de fer runique", 3}}
        },
        {
            "bp_wpn_t4_hammer", "Plan : Marteau de jugement lourd", "Arme", "dyn_wpn_t4_hammer", 4, 1650, false,
            "Plan d'atelier royal pour forger une masse lourde de palier IV.",
            {{"cold_iron_nail", "Clou de fer froid", 6}, {"runic_iron_shard", "Éclat de fer runique", 4}, {"amber_tempering_oil", "Huile de trempe ambrée", 2}}
        },
        {
            "bp_wpn_t5_sword", "Plan : Épée d'obsidienne astrale", "Arme", "dyn_wpn_t5_sword", 5, 2900, false,
            "Schéma légendaire de palier V forgé pour les souverains et horreurs.",
            {{"runic_iron_shard", "Éclat de fer runique", 8}, {"amber_tempering_oil", "Huile de trempe ambrée", 4}, {"arcane_dust", "Poussière arcanique", 4}}
        },
        {
            "bp_wpn_t6_sword", "Plan : Lame du firmament brisé", "Arme", "dyn_wpn_t6_sword", 6, 4800, false,
            "Plan mythique de palier VI conçu pour les sources terminales et le test final.",
            {{"runic_iron_shard", "Éclat de fer runique", 10}, {"amber_tempering_oil", "Huile de trempe ambrée", 6}, {"cold_iron_nail", "Clou de fer froid", 6}}
        },
        {
            "bp_arm_t2_heavy", "Plan : Plaques de fer froid", "Armure", "dyn_arm_t2_heavy", 2, 430, false,
            "Patron d'armurier de palier II pour une cuirasse lourde renforcée.",
            {{"cold_iron_nail", "Clou de fer froid", 4}, {"polished_scale_plate", "Plaque d'écailles polies", 2}}
        },
        {
            "bp_arm_t3_medium", "Plan : Brigandine de cobalt", "Armure", "dyn_arm_t3_medium", 3, 920, false,
            "Schéma d'armure moyenne de palier III résistant aux chocs prolongés.",
            {{"polished_scale_plate", "Plaque d'écailles polies", 4}, {"runic_iron_shard", "Éclat de fer runique", 4}}
        },
        {
            "bp_arm_t4_heavy", "Plan : Armure complète des gardiens", "Armure", "dyn_arm_t4_heavy", 4, 1850, false,
            "Plan de citadelle pour forger un harnois complet de palier IV.",
            {{"polished_scale_plate", "Plaque d'écailles polies", 6}, {"cold_iron_nail", "Clou de fer froid", 6}, {"amber_tempering_oil", "Huile de trempe ambrée", 2}}
        },
        {
            "bp_arm_t6_heavy", "Plan : Rempart absolu d'Atlas", "Armure", "dyn_arm_t6_heavy", 6, 5200, false,
            "Plan suprême de palier VI inspiré du protecteur universel.",
            {{"polished_scale_plate", "Plaque d'écailles polies", 8}, {"cold_iron_nail", "Clou de fer froid", 8}, {"amber_tempering_oil", "Huile de trempe ambrée", 5}}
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
    outLines.push_back("Disponible immédiatement dans ton Atelier d'artisanat -> Plans & Artisanat avancé.");
    return true;
}

bool DynamicGearAndBlueprintSystem::tryDiscoverBlueprintInExploration(
    Player& player,
    Random& random,
    std::vector<std::string>& outLines
)
{
    // 14% natural chance to find an unlearned blueprint matching player's tier (+1 max)
    if (random.between(1, 100) > 14) return false;
    const int maxTier = std::min(6, tierForPlayerLevel(player.getLevel()) + 1);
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
    // 45% chance on boss victory to uncover a high-tier unlearned blueprint
    if (random.between(1, 100) > 45) return false;
    const int maxTier = std::min(6, tierForPlayerLevel(player.getLevel()) + 1);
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
        // Fallback: any unlearned blueprint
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
    const int day = std::max(0, player.getWorldDaysElapsed());
    const int cycle3Day = day / 3;
    const int cycle7Day = day / 7;
    const std::string cityId = player.getCurrentCityId().empty() ? "valebrume" : player.getCurrentCityId();

    auto makeWeaponShopItem = [&](const DynamicWeaponTemplate& t, const std::string& cycleTag, int stock, int daySeed) -> ShopItem {
        const PriceMood mood = priceMoodForOffer(cityId, daySeed, t.id);
        const int buy = adjustedPrice(t.basePrice, mood.multiplierPercent);
        const int sell = std::max(5, t.basePrice / 3);
        std::string desc = std::string(t.description)
            + " [Palier " + std::to_string(t.tier) + " | " + std::to_string(t.minDamage) + "-" + std::to_string(t.maxDamage)
            + " dmg, crit +" + std::to_string(t.criticalBonus) + "]";
        if (!mood.note.empty()) desc += " " + mood.note;
        return ShopItem(t.id, std::string(t.name) + " " + cycleTag + mood.badge, desc, ShopItemCategory::Weapon, buy, sell, stock);
    };

    auto makeArmorShopItem = [&](const DynamicArmorTemplate& t, const std::string& cycleTag, int stock, int daySeed) -> ShopItem {
        const PriceMood mood = priceMoodForOffer(cityId, daySeed, t.id);
        const int buy = adjustedPrice(t.basePrice, mood.multiplierPercent);
        const int sell = std::max(5, t.basePrice / 3);
        std::string desc = std::string(t.description)
            + " [Palier " + std::to_string(t.tier) + " | +" + std::to_string(t.maxHpBonus)
            + " PV, -" + std::to_string(t.damageReduction) + " dmg]";
        if (!mood.note.empty()) desc += " " + mood.note;
        return ShopItem(t.id, std::string(t.name) + " " + cycleTag + mood.badge, desc, ShopItemCategory::Armor, buy, sell, stock);
    };

    auto makePotionShopItem = [&](const DynamicPotionTemplate& t, const std::string& cycleTag, int stock, int daySeed) -> ShopItem {
        const PriceMood mood = priceMoodForOffer(cityId, daySeed, t.id);
        const int buy = adjustedPrice(t.basePrice, mood.multiplierPercent);
        const int sell = std::max(3, t.basePrice / 3);
        std::string desc = std::string(t.description);
        if (!mood.note.empty()) desc += " " + mood.note;
        return ShopItem(t.id, std::string(t.name) + " " + cycleTag + mood.badge, desc, ShopItemCategory::Consumable, buy, sell, stock);
    };

    auto makeBlueprintShopItem = [&](const CraftingBlueprintSpec& bp, const std::string& cycleTag, int daySeed) -> ShopItem {
        const PriceMood mood = priceMoodForOffer(cityId, daySeed, bp.id);
        const int buy = adjustedPrice(bp.shopBuyPrice, mood.multiplierPercent);
        std::string desc = bp.description + " [Catégorie : " + bp.category + " | Palier " + std::to_string(bp.recommendedTier) + "]";
        if (isBlueprintKnown(player, bp.id)) desc += " (Déjà connu)";
        if (!mood.note.empty()) desc += " " + mood.note;
        return ShopItem("dyn_bp_" + bp.id, bp.name + " " + cycleTag + mood.badge, desc, ShopItemCategory::Information, buy, 0, 1, false);
    };

    // 1. Weapons (Weapon shop & Blacksmith) — only activate dynamic tier offers from level 12+
    if ((type == ShopType::Weapon || type == ShopType::Blacksmith) && level >= 12)
    {
        std::vector<const DynamicWeaponTemplate*> tierPool;
        std::vector<const DynamicWeaponTemplate*> nextTierPool;
        for (const DynamicWeaponTemplate& t : weaponTemplates())
        {
            if (t.tier == tier) tierPool.push_back(&t);
            else if (t.tier == std::min(6, tier + 1) && tier < 6) nextTierPool.push_back(&t);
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
                        if (existing.getId() == candidate->id)
                        {
                            exists = true;
                            break;
                        }
                    }
                    if (!exists) return candidate;
                }
                return nullptr;
            };

            // Constant reliable weapon of player's tier
            const std::size_t constIdx = stableHash(cityId + "|wpn_const|" + std::to_string(tier)) % tierPool.size();
            if (const DynamicWeaponTemplate* c = pickDistinctFrom(tierPool, constIdx))
            {
                addUniqueDynamicItem(shop, makeWeaponShopItem(*c, "[Constant]", 2, cycle3Day));
            }

            // 1 weekly limited weapon (max 7-day cycle)
            const std::size_t weekIdx = stableHash(cityId + "|wpn_7d|" + std::to_string(cycle7Day)) % tierPool.size();
            if (const DynamicWeaponTemplate* w7 = pickDistinctFrom(tierPool, weekIdx))
            {
                addUniqueDynamicItem(shop, makeWeaponShopItem(*w7, "[Semaine 7j]", 1, cycle7Day));
            }

            // 1 distinct rotating 3-day weapon of player's tier
            const std::size_t idx3d = stableHash(cityId + "|wpn_3d|" + std::to_string(cycle3Day)) % tierPool.size();
            if (const DynamicWeaponTemplate* w3 = pickDistinctFrom(tierPool, idx3d))
            {
                addUniqueDynamicItem(shop, makeWeaponShopItem(*w3, "[Offre 3j]", 1, cycle3Day));
            }

            // Daily arrival (Jour J !): distinct rare variant or +1 tier preview on Blacksmith/Weapon shop
            const auto& dailyPool = (!nextTierPool.empty() && (stableHash(cityId + "|wpn_daily_hi|" + std::to_string(day)) % 3u == 0u))
                ? nextTierPool
                : tierPool;
            const std::size_t dailyIdx = stableHash(cityId + "|wpn_day|" + std::to_string(day)) % dailyPool.size();
            if (const DynamicWeaponTemplate* wd = pickDistinctFrom(dailyPool, dailyIdx))
            {
                addUniqueDynamicItem(shop, makeWeaponShopItem(*wd, "[Jour J !]", 1, day));
            }
        }
    }

    // 2. Armors (Armor shop & Blacksmith) — adapted from level 12+
    if ((type == ShopType::Armor || type == ShopType::Blacksmith) && level >= 12)
    {
        std::vector<const DynamicArmorTemplate*> tierPool;
        std::vector<const DynamicArmorTemplate*> nextTierPool;
        for (const DynamicArmorTemplate& t : armorTemplates())
        {
            if (t.tier == tier) tierPool.push_back(&t);
            else if (t.tier == std::min(6, tier + 1) && tier < 6) nextTierPool.push_back(&t);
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
                        if (existing.getId() == candidate->id)
                        {
                            exists = true;
                            break;
                        }
                    }
                    if (!exists) return candidate;
                }
                return nullptr;
            };

            // Constant medium/balanced armor of player's tier
            const std::size_t constIdx = std::min<std::size_t>(1, tierPool.size() - 1);
            if (const DynamicArmorTemplate* c = pickDistinctArmorFrom(tierPool, constIdx))
            {
                addUniqueDynamicItem(shop, makeArmorShopItem(*c, "[Constant]", 2, cycle3Day));
            }

            // Distinct weekly limited armor (max 7-day cycle)
            const std::size_t idx7d = stableHash(cityId + "|arm_7d|" + std::to_string(cycle7Day)) % tierPool.size();
            if (const DynamicArmorTemplate* a7 = pickDistinctArmorFrom(tierPool, idx7d))
            {
                addUniqueDynamicItem(shop, makeArmorShopItem(*a7, "[Semaine 7j]", 1, cycle7Day));
            }

            // Distinct daily arrival (Jour J !) — or 3-day preview of next tier
            const auto& dailyPool = (!nextTierPool.empty() && (stableHash(cityId + "|arm_daily_hi|" + std::to_string(day)) % 3u == 0u))
                ? nextTierPool
                : tierPool;
            const std::size_t dailyIdx = stableHash(cityId + "|arm_day|" + std::to_string(day)) % dailyPool.size();
            if (const DynamicArmorTemplate* ad = pickDistinctArmorFrom(dailyPool, dailyIdx))
            {
                addUniqueDynamicItem(shop, makeArmorShopItem(*ad, "[Jour J !]", 1, day));
            }
        }
    }

    // 3. Percentage-based Consumables & Potions (Consumable shop & Alchemist)
    if (type == ShopType::Consumable || type == ShopType::Alchemist)
    {
        for (const DynamicPotionTemplate& t : potionTemplates())
        {
            if (level < t.minLevel) continue;
            if (t.type == ConsumableType::Healing && t.power <= 65)
            {
                // Reliable % healing potions stay CONSTANT once unlocked
                addUniqueDynamicItem(shop, makePotionShopItem(t, "[Constant]", t.baseStock, cycle3Day));
            }
            else if (t.type == ConsumableType::Healing && t.power == 85)
            {
                const std::string tag = (level >= 130) ? "[Constant]" : "[Offre 3j]";
                addUniqueDynamicItem(shop, makePotionShopItem(t, tag, t.baseStock, cycle3Day));
            }
            else if (t.power == 100)
            {
                // Full 100% elixir: Jour J arrival (guaranteed at level 210+ every other day, or high level daily)
                if (level >= 200 || (stableHash(cityId + "|pot100|" + std::to_string(day)) % 2u == 0u))
                {
                    addUniqueDynamicItem(shop, makePotionShopItem(t, "[Jour J !]", t.baseStock, day));
                }
            }
            else
            {
                // High-tier % damage bombs rotate every 3 days
                if ((stableHash(cityId + "|potdmg|" + std::to_string(cycle3Day) + "|" + t.id) % 2u) == 0u || level >= t.minLevel + 30)
                {
                    addUniqueDynamicItem(shop, makePotionShopItem(t, "[Offre 3j]", t.baseStock, cycle3Day));
                }
            }
        }
    }

    // 4. Crafting Blueprints (Library, Blacksmith, Alchemist, BlackMarket)
    if (type == ShopType::Library || type == ShopType::Blacksmith || type == ShopType::Alchemist || type == ShopType::BlackMarket)
    {
        std::vector<const CraftingBlueprintSpec*> pool;
        const int maxBpTier = std::min(6, tier + 1);
        for (const CraftingBlueprintSpec& bp : allBlueprints())
        {
            if (bp.starterKnown || bp.recommendedTier > maxBpTier) continue;
            if (type == ShopType::Alchemist && bp.category != "Potion") continue;
            if (type == ShopType::Blacksmith && bp.category == "Potion") continue;
            pool.push_back(&bp);
        }

        if (!pool.empty())
        {
            // 1 weekly limited blueprint (max 7-day cycle)
            const std::size_t idx7d = stableHash(cityId + "|bp7d|" + std::to_string(static_cast<int>(type)) + "|" + std::to_string(cycle7Day)) % pool.size();
            addUniqueDynamicItem(shop, makeBlueprintShopItem(*pool[idx7d], "[Semaine 7j]", cycle7Day));

            // 1 blueprint rotating every 3 days
            if (pool.size() > 1)
            {
                std::size_t idx3d = stableHash(cityId + "|bp3d|" + std::to_string(static_cast<int>(type)) + "|" + std::to_string(cycle3Day)) % pool.size();
                if (idx3d == idx7d) idx3d = (idx3d + 1) % pool.size();
                addUniqueDynamicItem(shop, makeBlueprintShopItem(*pool[idx3d], "[Offre 3j]", cycle3Day));

                // 1 daily blueprint (Jour J !)
                if (pool.size() > 2)
                {
                    std::size_t idxDay = stableHash(cityId + "|bpday|" + std::to_string(static_cast<int>(type)) + "|" + std::to_string(day)) % pool.size();
                    while (idxDay == idx7d || idxDay == idx3d) idxDay = (idxDay + 1) % pool.size();
                    addUniqueDynamicItem(shop, makeBlueprintShopItem(*pool[idxDay], "[Jour J !]", day));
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
    for (const BlueprintIngredientSpec& ing : bp->ingredients)
    {
        const int owned = player.getInventory().countMaterialById(ing.materialId);
        if (owned < ing.quantity)
        {
            outLines.push_back("Composant manquant : " + ing.displayName + " (" + std::to_string(owned) + "/" + std::to_string(ing.quantity) + ").");
            return false;
        }
    }

    for (const BlueprintIngredientSpec& ing : bp->ingredients)
    {
        if (!player.getInventory().removeMaterialQuantityById(ing.materialId, ing.quantity))
        {
            outLines.push_back("Erreur lors du prélèvement de " + ing.displayName + ".");
            return false;
        }
    }

    const bool specialist = isArtisanSpecialist(player, bp->category);
    const bool masterwork = specialist || (player.getCanonicalJournalCategoryTotal("plans_artisanat_fabriques") >= 5);

    if (bp->category == "Potion")
    {
        Consumable pot;
        if (!tryCreateDynamicConsumable(bp->outputDynamicItemId, pot)) return false;
        const int createdCount = specialist ? 2 : 1;
        for (int i = 0; i < createdCount; ++i)
        {
            player.getInventory().addConsumable(pot);
        }
        player.recordCanonicalEvent("crafts_potions_pct", bp->id, pot.getName(), createdCount);
        outLines.push_back("Fabrication réussie : " + pot.getName() + " x" + std::to_string(createdCount) + ".");
        if (specialist) outLines.push_back("Bonus de métier (Alchimiste/Herboriste) : une seconde fiole est obtenue avec les mêmes composants !");
    }
    else if (bp->category == "Arme")
    {
        Weapon w;
        if (!tryCreateDynamicWeapon(bp->outputDynamicItemId, w)) return false;
        if (masterwork)
        {
            w = Weapon(
                w.getName() + " [Maître-œuvre]",
                w.getDescription() + " Forgée avec soin par l'aventurier (+15% puissance).",
                w.getValue() * 115 / 100,
                w.getType(),
                std::max(w.getMinDamageBonus() + 1, w.getMinDamageBonus() * 115 / 100),
                std::max(w.getMaxDamageBonus() + 2, w.getMaxDamageBonus() * 115 / 100),
                std::max(w.getCriticalBonus() + 2, w.getCriticalBonus() * 115 / 100),
                w.getMaxDurability() * 115 / 100
            );
        }
        player.getInventory().addWeapon(w);
        if (masterwork)
        {
            player.recordCanonicalEvent("crafts_maitre_oeuvre", bp->id, w.getName(), 1);
        }
        outLines.push_back("Arme forgée : " + w.getName() + " (" + std::to_string(w.getMinDamageBonus()) + "-" + std::to_string(w.getMaxDamageBonus()) + " dmg).");
    }
    else if (bp->category == "Armure")
    {
        Armor a;
        if (!tryCreateDynamicArmor(bp->outputDynamicItemId, a)) return false;
        if (masterwork)
        {
            a = Armor(
                a.getName() + " [Maître-œuvre]",
                a.getDescription() + " Assemblée avec précision (+15% protection).",
                a.getValue() * 115 / 100,
                a.getType(),
                std::max(a.getMaxHpBonus() + 10, a.getMaxHpBonus() * 115 / 100),
                std::max(a.getDamageReduction() + 2, a.getDamageReduction() * 115 / 100),
                a.getMaxDurability() * 115 / 100
            );
        }
        player.getInventory().addArmor(a);
        if (masterwork)
        {
            player.recordCanonicalEvent("crafts_maitre_oeuvre", bp->id, a.getName(), 1);
        }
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
        screen.addLine("Astuce : achète de nouveaux plans en Librairie / Forgeron / Alchimiste (rotations 3j & Jour J) ou découvre-les en exploration et sur les boss !");
        screen.addBackOption("Retour à l'atelier", "inventory.craft.blueprints.back");

        for (std::size_t i = 0; i < known.size(); ++i)
        {
            const CraftingBlueprintSpec& bp = *known[i];
            const bool craftable = canCraftBlueprint(player, bp.id);
            std::ostringstream hint;
            hint << "[" << bp.category << " | Palier " << bp.recommendedTier << "] ";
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
