// EN: DndSystem.cpp implements Dinotofu's D&D-inspired attribute rules, advantage/disadvantage d20 rolls, enemy AC scaling, and level 50/100 bonus classes.
// FR: DndSystem.cpp implémente les règles d'attributs D&D de Dinotofu, les jets d20 avantage/désavantage, la CA évolutive des ennemis et les classes bonus niv. 50/100.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#include "progression/DndSystem.hpp"

#include "boss/BossCatalog.hpp"
#include "character/RaceCatalog.hpp"
#include "class_system/ClassCatalog.hpp"
#include "class_system/ClassPowerPackSystem.hpp"
#include "combat/system/CombatClassSystem.hpp"
#include "core/Random.hpp"
#include "core/TextUtils.hpp"
#include "entity/Boss.hpp"
#include "entity/Entity.hpp"
#include "entity/Monster.hpp"
#include "entity/Player.hpp"
#include "item/equipment/EquipmentWeightRules.hpp"
#include "item/inventory/CarryLoadSystem.hpp"
#include "progression/ActionMasterySystem.hpp"
#include "progression/CrossTrainingSystem.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <string>
#include <vector>

namespace
{
    thread_local int gActiveCombatAlliesCount = 0;
    thread_local bool gArcaneAttackActive = false;

    int statValueByChoice(const DndAttributes& attrs, int choice)
    {
        switch (choice)
        {
            case 1: return attrs.getStrength();
            case 2: return attrs.getDexterity();
            case 3: return attrs.getConstitution();
            case 4: return attrs.getIntelligence();
            case 5: return attrs.getWisdom();
            case 6: return attrs.getCharisma();
            default: return 0;
        }
    }

    int canonicalKeyTotal(const Player& player, const std::string& category, const std::string& key)
    {
        int total = 0;
        for (const PlayerJournalRecord& record : player.getCanonicalJournalRecords())
        {
            if (record.category == category && record.key == key && record.count > 0)
            {
                total += record.count;
            }
        }
        return total;
    }

    std::string canonicalKeyLabel(const Player& player, const std::string& category, const std::string& key)
    {
        for (const PlayerJournalRecord& record : player.getCanonicalJournalRecords())
        {
            if (record.category == category && record.key == key && record.count > 0)
            {
                return record.label;
            }
        }
        return "";
    }

    int bossEstimatedLevel(const Boss& boss)
    {
        const int recommended = BossCatalog::getRecommendedLevel(boss.getBossId());
        if (recommended > 0)
        {
            return std::clamp(recommended, 1, Player::MAX_LEVEL);
        }
        return std::clamp(boss.getBossId() * 8, 1, Player::MAX_LEVEL);
    }
}

int DndSystem::maxStatForLevel(int level)
{
    level = std::clamp(level, 1, Player::MAX_LEVEL);
    return BASE_STAT_CAP + (level / CAP_STEP_LEVELS) * CAP_STEP_BONUS;
}

int DndSystem::pointsGrantedOnLevelUp(int newLevel)
{
    if (newLevel <= 1 || newLevel > Player::MAX_LEVEL) return 0;
    if (newLevel < 15) return 1;
    if (newLevel < 50) return ((newLevel - 15) % 2 == 0) ? 1 : 0;
    if (newLevel < 100) return ((newLevel - 50) % 3 == 0) ? 1 : 0;
    return ((newLevel - 100) % 4 == 0) ? 1 : 0;
}

int DndSystem::totalExpectedPointsForLevel(int level)
{
    level = std::clamp(level, 1, Player::MAX_LEVEL);
    int total = 0;
    for (int lv = 2; lv <= level; ++lv)
    {
        total += pointsGrantedOnLevelUp(lv);
    }
    return total;
}

int DndSystem::attributeModifier(int statValue)
{
    const double raw = std::floor((static_cast<double>(statValue) - 10.0) / 2.0);
    return std::clamp(static_cast<int>(raw), -5, 45);
}

int DndSystem::rollInitialAttribute(Random& random)
{
    std::array<int, 4> dice = {
        random.between(1, 6),
        random.between(1, 6),
        random.between(1, 6),
        random.between(1, 6)
    };
    const int sum = dice[0] + dice[1] + dice[2] + dice[3];
    const int minDie = *std::min_element(dice.begin(), dice.end());
    const int maxDie = *std::max_element(dice.begin(), dice.end());

    // Louis's custom house rule: if 4d6 sum >= 15 drop the highest die; otherwise drop the lowest die.
    const int kept = (sum >= 15) ? (sum - maxDie) : (sum - minDie);
    return std::clamp(kept, 3, BASE_STAT_CAP);
}

DndAttributes DndSystem::rollInitialAttributes(Random& random)
{
    const std::vector<int> pool = rollInitialStatPool(random);
    DndAttributes attrs;
    attrs.setValues(
        std::clamp(pool[0], MIN_STAT_FLOOR, SPAWN_STAT_CAP),
        std::clamp(pool[1], MIN_STAT_FLOOR, SPAWN_STAT_CAP),
        std::clamp(pool[2], MIN_STAT_FLOOR, SPAWN_STAT_CAP),
        std::clamp(pool[3], MIN_STAT_FLOOR, SPAWN_STAT_CAP),
        std::clamp(pool[4], MIN_STAT_FLOOR, SPAWN_STAT_CAP),
        std::clamp(pool[5], MIN_STAT_FLOOR, SPAWN_STAT_CAP)
    );
    return attrs;
}

std::vector<int> DndSystem::rollInitialStatPool(Random& random)
{
    std::vector<int> pool;
    pool.reserve(6);
    for (int i = 0; i < 6; ++i)
    {
        pool.push_back(std::clamp(rollInitialAttribute(random), MIN_STAT_FLOOR, SPAWN_STAT_CAP));
    }
    std::sort(pool.begin(), pool.end(), std::greater<int>());
    return pool;
}

AttributeModifiers DndSystem::raceAttributeModifiers(CharacterRace race)
{
    switch (race)
    {
        case CharacterRace::Human:          return { 0,  0,  0,  0,  0,  0, "Humain : équilibré, aucun malus racial."};
        case CharacterRace::Orc:            return { 2,  0,  1, -1,  0, -1, "Orc : +2 FOR, +1 CON, -1 INT, -1 CHA."};
        case CharacterRace::Elf:            return { 0,  2, -1,  1,  0,  0, "Elfe : +2 DEX, +1 INT, -1 CON."};
        case CharacterRace::DarkElf:        return { 0,  2, -1,  0,  0,  1, "Elfe noir : +2 DEX, +1 CHA, -1 CON."};
        case CharacterRace::Dwarf:          return { 1, -1,  2,  0,  0,  0, "Nain : +2 CON, +1 FOR, -1 DEX."};
        case CharacterRace::Gnome:          return {-1,  1,  0,  2,  0,  0, "Gnome : +2 INT, +1 DEX, -1 FOR."};
        case CharacterRace::Halfling:       return {-1,  2,  0,  0,  0,  1, "Halfelin : +2 DEX, +1 CHA, -1 FOR."};
        case CharacterRace::Tiefling:       return { 0,  0,  0,  1, -1,  2, "Tieffelin : +2 CHA, +1 INT, -1 SAG."};
        case CharacterRace::Aasimar:        return { 0, -1,  0,  0,  2,  1, "Aasimar : +2 SAG, +1 CHA, -1 DEX."};
        case CharacterRace::Kitsune:        return { 0,  1, -1,  0,  0,  2, "Kitsune : +2 CHA, +1 DEX, -1 CON."};
        case CharacterRace::Fairy:          return {-2,  2, -1,  0,  0,  2, "Fée : +2 DEX, +2 CHA, -2 FOR, -1 CON."};
        case CharacterRace::HalfDragon:     return { 2, -1,  2,  0,  0, -1, "Semi-dragon : +2 FOR, +2 CON, -1 DEX, -1 CHA."};
        case CharacterRace::Vampire:        return { 0,  2, -1,  0, -1,  1, "Vampire : +2 DEX, +1 CHA, -1 CON, -1 SAG."};
        case CharacterRace::Demon:          return { 2,  1,  1,  1, -6,  2, "Démon (extrême inversé) : +2 FOR/CHA, +1 DEX/CON/INT, -6 SAG."};
        case CharacterRace::SemiHuman:      return { 0,  1,  1, -1,  0,  0, "Semi-humain : +1 DEX, +1 CON, -1 INT."};
        case CharacterRace::SemiWolf:       return { 2,  1,  0, -1,  0, -1, "Semi-loup : +2 FOR, +1 DEX, -1 INT, -1 CHA."};
        case CharacterRace::SemiFox:        return {-1,  2,  0,  0,  0,  1, "Semi-renard : +2 DEX, +1 CHA, -1 FOR."};
        case CharacterRace::SemiDog:        return { 0,  0,  1, -1,  1,  1, "Semi-chien : +1 CON, +1 SAG, +1 CHA, -1 INT."};
        case CharacterRace::SemiCat:        return {-1,  2, -1,  0,  1,  0, "Semi-chat : +2 DEX, +1 SAG, -1 FOR, -1 CON."};
        case CharacterRace::SemiLizard:     return { 1,  0,  2,  0,  0, -1, "Semi-lézard : +2 CON, +1 FOR, -1 CHA."};
        case CharacterRace::SemiBird:       return { 0,  2, -1,  0,  1,  0, "Semi-oiseau : +2 DEX, +1 SAG, -1 CON."};
        case CharacterRace::ForgeAutomaton: return { 2,  1,  2,  1,  1, -6, "Automate de forge (extrême inversé) : +2 FOR/CON, +1 DEX/INT/SAG, -6 CHA."};
        case CharacterRace::AwakenedSlime:  return {-2, -2,  6, -2, -2, -2, "Slime éveillé (extrême) : +6 CON, -2 FOR/DEX/INT/SAG/CHA."};
        case CharacterRace::CounterGoblin:  return {-2,  1,  0,  0,  0,  2, "Gobelin de comptoir : +2 CHA, +1 DEX, -2 FOR."};
        case CharacterRace::MinerKobold:    return {-2,  2,  1,  0,  0,  0, "Kobold mineur : +2 DEX, +1 CON, -2 FOR."};
        case CharacterRace::ScholarSkeleton:return {-2, -2, -2,  6, -2, -2, "Squelette lettré (extrême) : +6 INT, -2 FOR/DEX/CON/SAG/CHA."};
        default:                            return { 0,  0,  0,  0,  0,  0, "Origine atypique : aucun modificateur racial fixe."};
    }
}

AttributeModifiers DndSystem::classAttributeModifiers(const std::string& className)
{
    switch (ClassPowerPackSystem::resolveArchetype(className))
    {
        case ClassArchetype::MartialVanguard:       return { 2,  0,  1, -1,  0, -1, "Classe martiale : +2 FOR, +1 CON, -1 INT, -1 CHA."};
        case ClassArchetype::AgileDuelist:          return { 0,  2, -1, -1,  1,  0, "Classe duelliste : +2 DEX, +1 SAG, -1 CON, -1 INT."};
        case ClassArchetype::HeavyBastion:          return { 1, -2,  2,  0,  0,  0, "Classe bastion : +2 CON, +1 FOR, -2 DEX."};
        case ClassArchetype::FuryBreaker:           return { 2,  0,  1, -1, -1,  0, "Classe briseur : +2 FOR, +1 CON, -1 INT, -1 SAG."};
        case ClassArchetype::ShadowAssassin:        return { 0,  2, -2,  1,  0,  0, "Classe d'ombre : +2 DEX, +1 INT, -2 CON."};
        case ClassArchetype::OpportunistRogue:      return {-1,  2,  0,  0, -1,  1, "Classe roublarde : +2 DEX, +1 CHA, -1 FOR, -1 SAG."};
        case ClassArchetype::MarksmanTracker:       return {-1,  2,  0,  0,  1, -1, "Classe tireur/pisteur : +2 DEX, +1 SAG, -1 FOR, -1 CHA."};
        case ClassArchetype::ArcaneElementalist:    return {-2,  0, -1,  2,  1,  0, "Classe arcanique : +2 INT, +1 SAG, -2 FOR, -1 CON."};
        case ClassArchetype::SummonerCaller:        return {-2, -1,  0,  2,  0,  1, "Classe invocateur : +2 INT, +1 CHA, -2 FOR, -1 DEX."};
        case ClassArchetype::SacredSupport:         return { 0, -1,  1,  0,  2,  0, "Classe sacrée : +2 SAG, +1 CON, -1 DEX."};
        case ClassArchetype::FieldTacticianSupport: return {-1,  0, -1,  0,  1,  2, "Classe tacticien/barde : +2 CHA, +1 SAG, -1 FOR, -1 CON."};
        case ClassArchetype::SpellbladeHybrid:      return { 1,  0,  0,  1,  0, -1, "Classe hybride lame-sort : +1 FOR, +1 INT, -1 CHA."};
        case ClassArchetype::AlchemistArtificer:    return {-1,  1,  0,  2,  0, -1, "Classe alchimiste/artificier : +2 INT, +1 DEX, -1 FOR, -1 CHA."};
        case ClassArchetype::GuildArtisan:          return {-1, -1,  1,  1,  0,  1, "Classe artisan de guilde : +1 CON, +1 INT, +1 CHA, -1 FOR, -1 DEX."};
    }
    return {0, 0, 0, 0, 0, 0, "Classe neutre."};
}

std::vector<int> DndSystem::classStatPriorityOrder(const std::string& className)
{
    // Returns 1-based attribute choices (1=FOR, 2=DEX, 3=CON, 4=INT, 5=SAG, 6=CHA) ordered highest to lowest priority.
    switch (ClassPowerPackSystem::resolveArchetype(className))
    {
        case ClassArchetype::MartialVanguard:       return {1, 3, 2, 5, 6, 4};
        case ClassArchetype::AgileDuelist:          return {2, 1, 5, 3, 6, 4};
        case ClassArchetype::HeavyBastion:          return {3, 1, 5, 2, 6, 4};
        case ClassArchetype::FuryBreaker:           return {1, 3, 2, 6, 5, 4};
        case ClassArchetype::ShadowAssassin:        return {2, 4, 1, 6, 5, 3};
        case ClassArchetype::OpportunistRogue:      return {2, 6, 4, 3, 5, 1};
        case ClassArchetype::MarksmanTracker:       return {2, 5, 3, 4, 1, 6};
        case ClassArchetype::ArcaneElementalist:    return {4, 5, 2, 3, 6, 1};
        case ClassArchetype::SummonerCaller:        return {4, 6, 5, 3, 2, 1};
        case ClassArchetype::SacredSupport:         return {5, 3, 6, 1, 4, 2};
        case ClassArchetype::FieldTacticianSupport: return {6, 5, 2, 4, 3, 1};
        case ClassArchetype::SpellbladeHybrid:      return {1, 4, 2, 3, 5, 6};
        case ClassArchetype::AlchemistArtificer:    return {4, 2, 3, 5, 6, 1};
        case ClassArchetype::GuildArtisan:          return {4, 6, 3, 5, 1, 2};
    }
    return {1, 2, 3, 4, 5, 6};
}

DndAttributes DndSystem::buildSpawnAttributesFromAssignedPool(
    const std::vector<int>& assignedBaseStats6,
    CharacterRace race,
    const std::string& className
)
{
    int vals[6] = {10, 10, 10, 10, 10, 10};
    for (std::size_t i = 0; i < 6 && i < assignedBaseStats6.size(); ++i)
    {
        vals[i] = assignedBaseStats6[i];
    }
    const AttributeModifiers rMod = raceAttributeModifiers(race);
    const AttributeModifiers cMod = classAttributeModifiers(className);
    const int deltas[6] = {
        rMod.str + cMod.str,
        rMod.dex + cMod.dex,
        rMod.con + cMod.con,
        rMod.intel + cMod.intel,
        rMod.wis + cMod.wis,
        rMod.cha + cMod.cha
    };
    for (int i = 0; i < 6; ++i)
    {
        vals[i] = std::clamp(vals[i] + deltas[i], MIN_STAT_FLOOR, SPAWN_STAT_CAP);
    }
    DndAttributes result;
    result.setValues(vals[0], vals[1], vals[2], vals[3], vals[4], vals[5]);
    return result;
}

DndAttributes DndSystem::autoAssignInitialAttributes(
    const std::vector<int>& pool,
    CharacterRace race,
    const std::string& className
)
{
    std::vector<int> sorted = pool;
    while (sorted.size() < 6) sorted.push_back(10);
    std::sort(sorted.begin(), sorted.end(), std::greater<int>());

    const std::vector<int> order = classStatPriorityOrder(className);
    std::vector<int> assigned(6, 10);
    for (std::size_t i = 0; i < 6 && i < order.size(); ++i)
    {
        const int idx = std::clamp(order[i] - 1, 0, 5);
        assigned[static_cast<std::size_t>(idx)] = sorted[i];
    }
    return buildSpawnAttributesFromAssignedPool(assigned, race, className);
}

bool DndSystem::needsInitialAttributeRoll(const Player& player)
{
    if (canonicalKeyTotal(player, "attributs_dnd", "jet_initial") > 0)
    {
        return false;
    }
    const DndAttributes& attrs = player.getAttributes();
    return attrs.getStrength() == 10 && attrs.getDexterity() == 10
        && attrs.getConstitution() == 10 && attrs.getIntelligence() == 10
        && attrs.getWisdom() == 10 && attrs.getCharisma() == 10;
}

bool DndSystem::finalizeInitialAttributes(
    Player& player,
    const DndAttributes& finalSpawnAttributes,
    std::vector<std::string>& outLines
)
{
    if (canonicalKeyTotal(player, "attributs_dnd", "jet_initial") > 0)
    {
        return false;
    }
    player.setLoadedAttributes(finalSpawnAttributes, player.getUnspentAttributePoints());
    player.recordCanonicalEvent("attributs_dnd", "jet_initial", "Tirage initial des attributs D&D initialisé", 1);
    outLines.push_back(
        "Attributs de départ gravés (plafond spawn " + std::to_string(SPAWN_STAT_CAP) + ") : "
        "FOR " + std::to_string(finalSpawnAttributes.getStrength())
        + " | DEX " + std::to_string(finalSpawnAttributes.getDexterity())
        + " | CON " + std::to_string(finalSpawnAttributes.getConstitution())
        + " | INT " + std::to_string(finalSpawnAttributes.getIntelligence())
        + " | SAG " + std::to_string(finalSpawnAttributes.getWisdom())
        + " | CHA " + std::to_string(finalSpawnAttributes.getCharisma()) + "."
    );
    outLines.push_back(raceAttributeModifiers(player.getRace()).summary);
    outLines.push_back(classAttributeModifiers(player.getType()).summary);
    return true;
}

void DndSystem::saveInitialStatPool(Player& player, const std::vector<int>& pool)
{
    std::string serialized;
    for (std::size_t i = 0; i < pool.size(); ++i)
    {
        if (i > 0) serialized += ",";
        serialized += std::to_string(pool[i]);
    }
    if (!serialized.empty())
    {
        player.recordCanonicalEvent("attributs_dnd", "initial_pool", serialized, 1);
    }
}

std::vector<int> DndSystem::savedInitialStatPool(const Player& player)
{
    const std::string raw = canonicalKeyLabel(player, "attributs_dnd", "initial_pool");
    std::vector<int> pool;
    if (!raw.empty())
    {
        std::size_t start = 0;
        while (start < raw.size())
        {
            std::size_t comma = raw.find(',', start);
            if (comma == std::string::npos) comma = raw.size();
            const std::string tok = raw.substr(start, comma - start);
            try
            {
                pool.push_back(std::clamp(std::stoi(tok), MIN_STAT_FLOOR, 18));
            }
            catch (...) {}
            start = comma + 1;
        }
    }
    if (pool.size() == 6)
    {
        std::sort(pool.begin(), pool.end(), std::greater<int>());
        return pool;
    }
    const DndAttributes& a = player.getAttributes();
    pool = {a.getStrength(), a.getDexterity(), a.getConstitution(), a.getIntelligence(), a.getWisdom(), a.getCharisma()};
    std::sort(pool.begin(), pool.end(), std::greater<int>());
    return pool;
}

bool DndSystem::canReallocateInitialAttributes(const Player& player)
{
    return player.getLevel() < 3 && !needsInitialAttributeRoll(player);
}

bool DndSystem::reallocateInitialAttributes(
    Player& player,
    const DndAttributes& newSpawnAttributes,
    std::vector<std::string>& outLines
)
{
    if (!canReallocateInitialAttributes(player))
    {
        outLines.push_back("La réattribution gratuite des attributs de départ n'est possible qu'avant d'atteindre le niveau 3.");
        return false;
    }
    const int oldHp = player.getHp();
    const int oldMaxHp = std::max(1, player.getMaxHp());
    const int oldMana = player.getMana();
    const int oldMaxMana = std::max(1, player.getMaxMana());
    const bool wasFullHp = (oldHp >= oldMaxHp);
    const bool wasFullMana = (oldMana >= oldMaxMana);

    const int totalEarned = totalExpectedPointsForLevel(player.getLevel());
    player.setLoadedAttributes(newSpawnAttributes, totalEarned);

    const int newMaxHp = std::max(1, player.getMaxHp());
    const int targetHp = wasFullHp
        ? newMaxHp
        : std::clamp(static_cast<int>((static_cast<long long>(oldHp) * newMaxHp + oldMaxHp / 2) / oldMaxHp), 1, newMaxHp);
    if (player.getHp() < targetHp)
    {
        player.heal(targetHp - player.getHp());
    }
    else if (player.getHp() > targetHp)
    {
        player.takeDamage(player.getHp() - targetHp);
    }

    const int newMaxMana = std::max(1, player.getMaxMana());
    const int targetMana = wasFullMana
        ? newMaxMana
        : std::clamp(static_cast<int>((static_cast<long long>(oldMana) * newMaxMana + oldMaxMana / 2) / oldMaxMana), 0, newMaxMana);
    if (player.getMana() < targetMana)
    {
        player.restoreMana(targetMana - player.getMana());
    }
    else if (player.getMana() > targetMana)
    {
        player.spendMana(player.getMana() - targetMana);
    }

    player.recordCanonicalEvent("attributs_dnd", "early_respec", "Réattribution gratuite avant le niveau 3", 1);
    outLines.push_back(
        "Attributs de départ replacés (gratuit avant niv. 3) : "
        + std::string("FOR ") + std::to_string(newSpawnAttributes.getStrength())
        + " | DEX " + std::to_string(newSpawnAttributes.getDexterity())
        + " | CON " + std::to_string(newSpawnAttributes.getConstitution())
        + " | INT " + std::to_string(newSpawnAttributes.getIntelligence())
        + " | SAG " + std::to_string(newSpawnAttributes.getWisdom())
        + " | CHA " + std::to_string(newSpawnAttributes.getCharisma()) + "."
    );
    if (totalEarned > 0)
    {
        outLines.push_back("Tes " + std::to_string(totalEarned) + " point(s) d'attribut de montée de niveau ont aussi été rendus pour être replacés.");
    }
    return true;
}

bool DndSystem::ensureInitialRollAndRetroactivePoints(
    Player& player,
    Random& random,
    std::vector<std::string>& outLines
)
{
    bool changed = false;

    if (canonicalKeyTotal(player, "attributs_dnd", "jet_initial") == 0)
    {
        if (needsInitialAttributeRoll(player))
        {
            const std::vector<int> pool = rollInitialStatPool(random);
            const DndAttributes autoAttrs = autoAssignInitialAttributes(pool, player.getRace(), player.getType());
            changed = finalizeInitialAttributes(player, autoAttrs, outLines) || changed;
        }
        else
        {
            player.recordCanonicalEvent("attributs_dnd", "jet_initial", "Tirage initial des attributs D&D déjà présent", 1);
        }
    }

    if (canonicalKeyTotal(player, "attributs_dnd", "points_retroactifs_v361") == 0)
    {
        const int expected = totalExpectedPointsForLevel(player.getLevel());
        const int spent = canonicalKeyTotal(player, "attributs_dnd", "points_depenses");
        const int missing = std::max(0, expected - spent - player.getUnspentAttributePoints());
        if (missing > 0)
        {
            player.setLoadedAttributes(player.getAttributes(), player.getUnspentAttributePoints() + missing);
            outLines.push_back(
                "Points d'attributs rétroactifs accordés pour le niveau " + std::to_string(player.getLevel())
                + " : +" + std::to_string(missing) + " point(s) à répartir."
            );
            changed = true;
        }
        player.recordCanonicalEvent("attributs_dnd", "points_retroactifs_v361", "Synchronisation rétroactive des points d'attributs V3.61", 1);
    }

    return changed;
}

bool DndSystem::canIncreaseAttribute(const Player& player, int choice, std::string& reason)
{
    if (choice < 1 || choice > DndAttributes::getChoiceCount())
    {
        reason = "Attribut inconnu.";
        return false;
    }
    if (player.getUnspentAttributePoints() <= 0)
    {
        reason = "Aucun point d'attribut disponible.";
        return false;
    }
    const int current = statValueByChoice(player.getAttributes(), choice);
    const int cap = maxStatForLevel(player.getLevel());
    if (current >= cap)
    {
        reason = DndAttributes::getChoiceName(choice) + " est déjà au plafond actuel (" + std::to_string(cap)
            + " pour le niveau " + std::to_string(player.getLevel())
            + " ; prochain +5 au niveau " + std::to_string(((player.getLevel() / CAP_STEP_LEVELS) + 1) * CAP_STEP_LEVELS) + ").";
        return false;
    }
    return true;
}

int DndSystem::availableRespecSwaps(const Player& player)
{
    const int earned = player.getLevel() / SWAP_INTERVAL_LEVELS;
    const int used = canonicalKeyTotal(player, "attributs_dnd", "echanges_utilises");
    return std::max(0, earned - used);
}

bool DndSystem::swapAttributePoint(Player& player, int fromChoice, int toChoice, std::string& reason)
{
    if (availableRespecSwaps(player) <= 0)
    {
        reason = "Aucun échange d'attribut disponible (1 échange débloqué tous les 20 niveaux).";
        return false;
    }
    if (fromChoice < 1 || fromChoice > 6 || toChoice < 1 || toChoice > 6 || fromChoice == toChoice)
    {
        reason = "Choisis deux attributs distincts valides.";
        return false;
    }
    const DndAttributes& cur = player.getAttributes();
    int vals[6] = {
        cur.getStrength(), cur.getDexterity(), cur.getConstitution(),
        cur.getIntelligence(), cur.getWisdom(), cur.getCharisma()
    };
    if (vals[fromChoice - 1] <= 3)
    {
        reason = DndAttributes::getChoiceName(fromChoice) + " est déjà trop bas (minimum 3) pour retirer un point.";
        return false;
    }
    const int cap = maxStatForLevel(player.getLevel());
    if (vals[toChoice - 1] >= cap)
    {
        reason = DndAttributes::getChoiceName(toChoice) + " est déjà au plafond actuel (" + std::to_string(cap) + ").";
        return false;
    }

    vals[fromChoice - 1] -= 1;
    vals[toChoice - 1] += 1;
    DndAttributes updated;
    updated.setValues(vals[0], vals[1], vals[2], vals[3], vals[4], vals[5]);
    player.setLoadedAttributes(updated, player.getUnspentAttributePoints());
    player.recordCanonicalEvent(
        "attributs_dnd",
        "echanges_utilises",
        "Échange de 1 point : " + DndAttributes::getChoiceName(fromChoice) + " -> " + DndAttributes::getChoiceName(toChoice),
        1
    );
    return true;
}

RollAdvantageMode DndSystem::combineAdvantage(bool hasAdvantage, bool hasDisadvantage)
{
    if (hasAdvantage && hasDisadvantage) return RollAdvantageMode::Normal;
    if (hasAdvantage) return RollAdvantageMode::Advantage;
    if (hasDisadvantage) return RollAdvantageMode::Disadvantage;
    return RollAdvantageMode::Normal;
}

D20RollResult DndSystem::rollD20(Random& random, RollAdvantageMode mode)
{
    D20RollResult res;
    res.mode = mode;
    res.roll1 = random.between(1, 20);
    if (mode == RollAdvantageMode::Normal)
    {
        res.roll2 = res.roll1;
        res.chosenRoll = res.roll1;
    }
    else
    {
        res.roll2 = random.between(1, 20);
        res.chosenRoll = (mode == RollAdvantageMode::Advantage)
            ? std::max(res.roll1, res.roll2)
            : std::min(res.roll1, res.roll2);
    }
    res.natural20 = (res.chosenRoll == 20);
    res.natural1 = (res.chosenRoll == 1);
    return res;
}

std::string DndSystem::advantageModeLabel(RollAdvantageMode mode)
{
    switch (mode)
    {
        case RollAdvantageMode::Advantage: return "Avantage (2d20, meilleur retenu)";
        case RollAdvantageMode::Disadvantage: return "Désavantage (2d20, moins bon retenu)";
        case RollAdvantageMode::Normal:
        default: return "Normal (1d20)";
    }
}

EnemyDefenseProfile DndSystem::evaluateEnemyDefense(
    const Entity& defender,
    bool attackerUsesMelee,
    int extraAcModifier
)
{
    EnemyDefenseProfile profile;
    const Monster* monster = dynamic_cast<const Monster*>(&defender);
    const Boss* boss = dynamic_cast<const Boss*>(&defender);

    if (monster != nullptr)
    {
        profile.level = std::max(1, monster->getLevel());
        const std::string desc = monster->getName() + " " + monster->getType() + " " + monster->getRaceText();

        // Low-level foes start close together; higher levels diverge between accessible creatures
        // (so crafting materials stay reachable solo) and tough/agile/armored threats (needing tactics/group).
        const bool accessibleBody = TextUtils::containsAny(desc, {
            "slime", "plante", "zombie", "rat", "ver", "champignon", "limon", "lent", "sanglier", "ours"
        });
        const bool agileThreat = TextUtils::containsAny(desc, {
            "fée", "fee", "ombre", "spectre", "kitsune", "assassin", "rapide", "agile", "vent", "fantôme", "fantome"
        });
        const bool armoredThreat = TextUtils::containsAny(desc, {
            "dragon", "draconide", "golem", "colosse", "cuirass", "gardien", "chevalier", "automate"
        });

        if (accessibleBody)
        {
            profile.baseArmorClass = std::min(24, 8 + (profile.level / 8));
        }
        else
        {
            profile.baseArmorClass = 9 + (profile.level / 6);
        }

        if (monster->isElite()) profile.baseArmorClass += 2;
        if (monster->isEvolved()) profile.baseArmorClass += 2;

        if (agileThreat)
        {
            profile.baseArmorClass += 2;
            profile.dexMod = 2 + profile.level / 12;
        }
        else if (armoredThreat)
        {
            profile.baseArmorClass += 3;
            profile.strMod = 2 + profile.level / 10;
        }
    }
    else if (boss != nullptr)
    {
        profile.level = bossEstimatedLevel(*boss);
        // Calibrated against BossCatalog recommended level so bosses feel formidable (23+ at high tier)
        // without becoming mathematically impossible for prepared solo or group builds.
        profile.baseArmorClass = 11 + (profile.level / 6);
        profile.strMod = 3 + profile.level / 12;
        profile.dexMod = 2 + profile.level / 14;
        profile.wisMod = 2 + profile.level / 14;
    }
    else
    {
        profile.level = 1;
        profile.baseArmorClass = 10;
    }

    int effective = profile.baseArmorClass + extraAcModifier;

    if (defender.hasEntanglement())
    {
        effective -= 3;
        profile.statusNotes.push_back("Entrave : la cible ne peut plus esquiver librement.");
    }
    if (defender.hasVulnerability())
    {
        effective -= 3;
        profile.statusNotes.push_back("Vulnérabilité : une faille nette expose sa garde.");
    }
    if (defender.hasWeakening())
    {
        effective -= 2;
        profile.statusNotes.push_back("Affaiblissement : ses appuis cèdent plus facilement.");
    }
    if (defender.hasFrost())
    {
        effective -= 2;
        profile.statusNotes.push_back("Givre : ses gestes défensifs ralentissent.");
    }
    if (defender.isInDefensePosture())
    {
        effective += 2;
        profile.statusNotes.push_back("Garde active : l'adversaire ferme ses angles.");
    }
    if (attackerUsesMelee && defender.hasFlight())
    {
        effective += 3;
        profile.statusNotes.push_back("En vol : hors de portée naturelle au corps-à-corps.");
    }

    profile.effectiveArmorClass = std::max(5, effective);
    return profile;
}

int DndSystem::playerAttackBonus(const Player& player, bool meleeAttack)
{
    // DEX applies to melee precision as well as ranged precision (using effective DEX after any heavy armor STR/CON penalty).
    const int dexMod = std::clamp(attributeModifier(effectiveDexterity(player)), -5, 30);
    const int proficiency = std::clamp(player.getLevel() / 8, 0, 32);
    int bonus = dexMod + proficiency;

    if (meleeAttack)
    {
        // Slight STR contribution for controlling heavy melee swings, capped cleanly.
        const int strMod = attributeModifier(player.getAttributes().getStrength());
        if (strMod > 0)
        {
            bonus += std::min(4, strMod / 3);
        }
        bonus -= heavyWeaponAccuracyPenalty(player);
    }
    else
    {
        if (player.hasEquippedWeapon())
        {
            const RangedWeaponCombatProfile rangedProfile = evaluateRangedWeaponProfile(player, player.getEquippedWeapon());
            bonus += rangedProfile.accuracyAdjustment;
        }
        bonus += ActionMasterySystem::instinctiveAimAccuracyBonus(player);
    }

    if (player.hasEquippedWeapon())
    {
        const Weapon weapon = player.getEquippedWeapon();
        if (!weapon.isBroken() && CombatClassSystem::hasWeaponAffinity(player, weapon.getType(), weapon.getName()))
        {
            bonus += 1;
        }
    }

    if (player.getCanonicalJournalCategoryTotal("observations_combat") >= 3)
    {
        bonus += 1;
    }

    bonus += nightVisibilityAccuracyModifier(player, meleeAttack);
    const RaceOriginsEnvironmentEffect originsEnv = RaceCatalog::evaluateEnvironmentalModifiers(
        player.getRace(),
        player.getCurrentDayPartName(),
        player.getCurrentCityId()
    );
    // Avoid double-counting night accuracy when nightVisibilityAccuracyModifier already granted +1.
    if (!(player.getCurrentDayPartName() == "Nuit" && RaceCatalog::hasInnateNightVision(player.getRace()) && originsEnv.accuracyDelta > 0))
    {
        bonus += originsEnv.accuracyDelta;
    }

    return bonus;
}

PlayerAttackCheckResult DndSystem::resolvePlayerAttackCheck(
    const Player& attacker,
    const Entity& defender,
    Random& random,
    bool meleeAttack,
    bool extraAdvantage,
    bool extraDisadvantage,
    int extraTargetAcModifier
)
{
    PlayerAttackCheckResult result;
    const bool arcaneAttack = isArcaneAttackActive();
    const bool effectiveMelee = !arcaneAttack && meleeAttack;
    const EnemyDefenseProfile enemyDef = evaluateEnemyDefense(defender, effectiveMelee, extraTargetAcModifier);
    result.targetArmorClass = enemyDef.effectiveArmorClass;
    result.attackBonus = arcaneAttack ? arcaneAttackBonus(attacker) : playerAttackBonus(attacker, effectiveMelee);

    const bool hasAdv = extraAdvantage
        || defender.hasEntanglement()
        || defender.hasVulnerability()
        || (attacker.hasPassiveSkill("church_oath_shadow") && defender.hasBleeding());

    const bool mageMeleeDisadv = effectiveMelee && CrossTrainingSystem::hasPureMageMeleeDisadvantage(attacker);
    const bool heavyCarryDisadv = effectiveMelee && CarryLoadSystem::meleeAccuracyModifierPercent(attacker) <= -12;
    const bool hasDisadv = extraDisadvantage
        || attacker.hasWeakening()
        || attacker.hasFrost()
        || (effectiveMelee && defender.hasFlight())
        || mageMeleeDisadv
        || heavyCarryDisadv;

    const RollAdvantageMode mode = combineAdvantage(hasAdv, hasDisadv);
    result.d20 = rollD20(random, mode);
    result.totalRoll = result.d20.chosenRoll + result.attackBonus;

    const int maxPossibleRoll = 20 + result.attackBonus;
    result.gapAboveMaxRoll = result.targetArmorClass - maxPossibleRoll;

    if (arcaneAttack)
    {
        result.rpLines.push_back("Canalisation arcanique (INT/SAG) : le sort suit ta maîtrise mentale plutôt que la force brute.");
    }
    if (mode == RollAdvantageMode::Advantage)
    {
        result.rpLines.push_back("Avantage tactique : tu exploites une ouverture nette sur la posture adverse.");
    }
    else if (mode == RollAdvantageMode::Disadvantage)
    {
        if (mageMeleeDisadv)
        {
            result.rpLines.push_back("Désavantage au corps-à-corps : ton profil de mage manque encore d'entraînement martial réel.");
        }
        else
        {
            result.rpLines.push_back("Désavantage tactique : ta posture ou la position adverse gêne la précision du coup.");
        }
    }

    // Rule 1: Gap > 5 above max reachable roll => impossible in frontal clash, even on a natural 20!
    if (result.gapAboveMaxRoll > MAX_CRIT_REACH_GAP)
    {
        result.outcome = AttackCheckOutcome::OutOfReach;
        result.rpLines.push_back(
            "Écart de maîtrise trop grand : " + defender.getName()
            + " lit et ferme chaque angle avant même que ton arme n'arrive."
        );
        result.rpLines.push_back(
            "Dans cet état, un assaut frontal direct ne passera même pas sur un coup chanceux : il faut l'entraver, l'affaiblir, jouer en groupe ou te replier."
        );
        return result;
    }

    // Rule 2: Gap 1..5 => quasi-impossible in normal hit, only a natural 20 breaks through!
    if (result.gapAboveMaxRoll > 0)
    {
        if (result.d20.natural20)
        {
            result.outcome = AttackCheckOutcome::CriticalHit;
            result.rpLines.push_back(
                "Ouverture critique : malgré une garde presque imprenable, tu trouves l'unique faille infime de "
                + defender.getName() + " !"
            );
            return result;
        }

        result.outcome = AttackCheckOutcome::QuasiImpossibleMiss;
        result.rpLines.push_back(
            "Cible hors rythme : tes gestes actuels restent trop justes face à la garde de " + defender.getName() + "."
        );
        result.rpLines.push_back(
            "Seule une ouverture exceptionnelle, une entrave, un affaiblissement ou l'appui d'alliés te permettra de passer proprement."
        );
        return result;
    }

    // Rule 3: Normal reachable target
    if (result.d20.natural20)
    {
        result.outcome = AttackCheckOutcome::CriticalHit;
        if (mode == RollAdvantageMode::Advantage && result.d20.roll1 != 20
            && (result.d20.roll1 + result.attackBonus < result.targetArmorClass))
        {
            result.advantageSavedHit = true;
            result.rpLines.push_back("Avantage décisif : l'ouverture créée sur sa garde transforme un coup raté en touche critique !");
        }
        return result;
    }
    if (result.d20.natural1 || result.totalRoll < result.targetArmorClass)
    {
        result.outcome = AttackCheckOutcome::Miss;
        if (mode == RollAdvantageMode::Disadvantage)
        {
            const int bestDie = std::max(result.d20.roll1, result.d20.roll2);
            if (bestDie == 20 || (bestDie > 1 && bestDie + result.attackBonus >= result.targetArmorClass))
            {
                result.disadvantageCausedMiss = true;
                result.rpLines.push_back("Désavantage décisif : ta posture gênée fait dévier une attaque qui aurait pu passer.");
            }
        }
        return result;
    }

    result.outcome = AttackCheckOutcome::Hit;
    if (mode == RollAdvantageMode::Advantage)
    {
        const int worstDie = std::min(result.d20.roll1, result.d20.roll2);
        if (worstDie == 1 || worstDie + result.attackBonus < result.targetArmorClass)
        {
            result.advantageSavedHit = true;
            result.rpLines.push_back("Avantage décisif : l'ouverture créée sur sa garde sauve un coup qui allait dévier.");
        }
    }
    return result;
}

int DndSystem::enemyAttackBonus(const Entity& attacker)
{
    const Monster* monster = dynamic_cast<const Monster*>(&attacker);
    const Boss* boss = dynamic_cast<const Boss*>(&attacker);
    if (monster != nullptr)
    {
        const int lv = std::max(1, monster->getLevel());
        int bonus = 3 + (lv / 5);
        if (monster->isElite()) bonus += 2;
        if (monster->isEvolved()) bonus += 2;
        return bonus;
    }
    if (boss != nullptr)
    {
        const int lv = bossEstimatedLevel(*boss);
        return 5 + (lv / 5);
    }
    return 3;
}

PlayerAttackCheckResult DndSystem::resolveEnemyAttackCheck(
    const Entity& attacker,
    const Player& defender,
    Random& random,
    bool extraDisadvantage
)
{
    PlayerAttackCheckResult result;
    result.targetArmorClass = playerArmorClass(defender);
    result.attackBonus = enemyAttackBonus(attacker);

    const bool enemyHasAdv = defender.hasEntanglement() || defender.hasVulnerability();
    const bool enemyHasDisadv = extraDisadvantage || attacker.hasWeakening() || attacker.hasFrost();
    const RollAdvantageMode mode = combineAdvantage(enemyHasAdv, enemyHasDisadv);
    result.d20 = rollD20(random, mode);
    result.totalRoll = result.d20.chosenRoll + result.attackBonus;

    if (result.d20.natural20)
    {
        result.outcome = AttackCheckOutcome::CriticalHit;
        return result;
    }
    if (result.d20.natural1 || result.totalRoll < result.targetArmorClass)
    {
        result.outcome = AttackCheckOutcome::Miss;
        if (defender.hasEquippedArmor() && !defender.hasBossEquipmentSeal() && !defender.getEquippedArmor().isBroken())
        {
            result.rpLines.push_back(
                "Classe d'Armure : ton armure et ta garde dévient proprement l'attaque de " + attacker.getName() + "."
            );
        }
        else
        {
            result.rpLines.push_back(
                "Esquive / réflexes : tu glisses hors de l'axe d'attaque de " + attacker.getName() + "."
            );
        }
        if (mode == RollAdvantageMode::Disadvantage)
        {
            const int bestDie = std::max(result.d20.roll1, result.d20.roll2);
            if (bestDie == 20 || (bestDie > 1 && bestDie + result.attackBonus >= result.targetArmorClass))
            {
                result.disadvantageCausedMiss = true;
                result.rpLines.push_back("Désavantage ennemi décisif : l'état ou l'hésitation de " + attacker.getName() + " fait dévier son coup.");
            }
        }
        return result;
    }

    result.outcome = AttackCheckOutcome::Hit;
    return result;
}

int DndSystem::armorTemporaryConstitutionBonus(const Player& player)
{
    if (!player.hasEquippedArmor() || player.hasBossEquipmentSeal())
    {
        return 0;
    }
    const Armor armor = player.getEquippedArmor();
    if (armor.isBroken())
    {
        return 0;
    }
    const int dr = armor.getDamageReduction();
    switch (armor.getType())
    {
        case ArmorType::Plate:
            return dr >= 18 ? 4 : 3;
        case ArmorType::Chainmail:
            return dr >= 14 ? 3 : 2;
        case ArmorType::Leather:
            return dr >= 10 ? 2 : 1;
        case ArmorType::Cloth:
        case ArmorType::Magical:
            return dr >= 6 ? 1 : 0;
        default:
            return dr >= 8 ? 1 : 0;
    }
}

int DndSystem::effectiveConstitution(const Player& player)
{
    return player.getAttributes().getConstitution() + armorTemporaryConstitutionBonus(player);
}

int DndSystem::armorDexterityPenalty(const Player& player)
{
    if (!player.hasEquippedArmor() || player.hasBossEquipmentSeal())
    {
        return 0;
    }
    const Armor armor = player.getEquippedArmor();
    if (armor.isBroken())
    {
        return 0;
    }

    const int str = player.getAttributes().getStrength();
    const int con = player.getAttributes().getConstitution();
    const int dr = armor.getDamageReduction();

    if (armor.getType() == ArmorType::Plate)
    {
        const int reqStr = (dr >= 18) ? 15 : 13;
        const int reqCon = (dr >= 18) ? 16 : 14;
        if (str < reqStr && con < reqCon)
        {
            return (dr >= 18) ? 3 : 2;
        }
        return 0;
    }

    if (armor.getType() == ArmorType::Chainmail)
    {
        if (str < 11 && con < 12)
        {
            return 1;
        }
        return 0;
    }

    return 0;
}

int DndSystem::effectiveDexterity(const Player& player)
{
    return std::max(1, player.getAttributes().getDexterity() - armorDexterityPenalty(player));
}

std::string DndSystem::armorRequirementWarningLine(const Player& player)
{
    const int penalty = armorDexterityPenalty(player);
    if (penalty <= 0 || !player.hasEquippedArmor())
    {
        return "";
    }
    const Armor armor = player.getEquippedArmor();
    if (armor.getType() == ArmorType::Plate)
    {
        const int reqStr = (armor.getDamageReduction() >= 18) ? 15 : 13;
        const int reqCon = (armor.getDamageReduction() >= 18) ? 16 : 14;
        return "Armure lourde exigeante (" + armor.getName() + ") : sans FOR " + std::to_string(reqStr)
            + " ou CON " + std::to_string(reqCon) + ", tu subis -" + std::to_string(penalty) + " en DEX effective (précision/fuite).";
    }
    return "Armure moyenne exigeante (" + armor.getName() + ") : sans FOR 11 ou CON 12, tu subis -"
        + std::to_string(penalty) + " en DEX effective.";
}

int DndSystem::heavyWeaponAccuracyPenalty(const Player& player)
{
    if (!player.hasEquippedWeapon() || player.hasBossEquipmentSeal())
    {
        return 0;
    }
    const Weapon weapon = player.getEquippedWeapon();
    if (weapon.isBroken())
    {
        return 0;
    }
    if (EquipmentWeightRules::getWeaponWeightClass(weapon) == EquipmentWeightClass::Heavy)
    {
        if (player.getAttributes().getStrength() < 12)
        {
            return 1;
        }
    }
    return 0;
}

std::string DndSystem::weaponRequirementWarningLine(const Player& player)
{
    if (heavyWeaponAccuracyPenalty(player) <= 0 || !player.hasEquippedWeapon())
    {
        return "";
    }
    return "Arme lourde exigeante (" + player.getEquippedWeapon().getName()
        + ") : sans FOR 12+, tu subis -1 en précision au corps-à-corps.";
}

int DndSystem::playerArmorClass(const Player& player)
{
    const int dexMod = std::clamp(attributeModifier(effectiveDexterity(player)), -5, 10);
    int ac = 10 + dexMod;

    if (player.hasEquippedArmor() && !player.hasBossEquipmentSeal())
    {
        const Armor armor = player.getEquippedArmor();
        if (!armor.isBroken())
        {
            const int dr = std::max(0, armor.getDamageReduction());
            switch (armor.getType())
            {
                case ArmorType::Plate:
                    // D&D 2014 heavy armor: balanced Plate AC (15 on crude plate, up to 18 on high-DR plate), no DEX addition.
                    ac = 14 + std::min(4, dr / 4);
                    break;
                case ArmorType::Chainmail:
                    // D&D 2014 medium armor: base AC + DEX mod capped at +2.
                    ac = 13 + std::min(3, dr / 5) + std::min(2, dexMod);
                    break;
                case ArmorType::Leather:
                case ArmorType::Cloth:
                case ArmorType::Magical:
                default:
                    // D&D 2014 light armor: base AC + full DEX mod.
                    ac = 11 + std::min(3, dr / 4) + dexMod;
                    break;
            }
        }
    }

    if (player.isInDefensePosture())
    {
        ac += 2 + ActionMasterySystem::reflexParryDefenseArmorClassBonus(player);
    }

    ac += ActionMasterySystem::acrobaticEvasionArmorClassBonus(player);

    return std::max(6, ac);
}

std::vector<std::string> DndSystem::buildBossReadinessWarningLines(const Player& player, const Boss& boss)
{
    std::vector<std::string> lines;
    bool meleeStrike = true;
    if (player.hasEquippedWeapon())
    {
        meleeStrike = player.getEquippedWeapon().getType() != WeaponType::Bow;
    }
    const EnemyDefenseProfile bossDef = evaluateEnemyDefense(boss, meleeStrike, 0);
    const int atkBonus = playerAttackBonus(player, meleeStrike);
    const int maxReach = 20 + atkBonus;
    const int gap = bossDef.effectiveArmorClass - maxReach;

    if (gap > MAX_CRIT_REACH_GAP)
    {
        lines.push_back("Prévention tactique (garde & stats) : l'écart de maîtrise est trop grand pour un assaut frontal direct.");
        lines.push_back("En l'état, même tes meilleures ouvertures glisseront sur la garde de " + boss.getName() + " : entraves, affaiblissements, magie, alliés ou entraînement sont fortement conseillés avant d'entrer.");
    }
    else if (gap > 0)
    {
        lines.push_back("Prévention tactique (garde & stats) : la garde de " + boss.getName() + " dépasse légèrement ta portée frontale ordinaire.");
        lines.push_back("Un coup direct aura très peu de chances de passer sans ouverture critique, entrave, vulnérabilité ou soutien d'équipe.");
    }
    else if (BossCatalog::getRecommendedLevel(boss.getBossId()) - player.getLevel() >= 8)
    {
        lines.push_back("Prévention tactique (garde & écart de niveau) : même si certains coups peuvent toucher, l'écart de niveau rend le combat extrêmement punitif.");
    }
    else
    {
        lines.push_back("Lecture de garde : ta précision actuelle permet d'affronter " + boss.getName() + " sur un rythme jouable si tu restes attentif.");
    }
    return lines;
}

DndSystem::CombatPartyContextGuard::CombatPartyContextGuard(int aliveAlliesCount)
    : previousCount_(gActiveCombatAlliesCount)
{
    gActiveCombatAlliesCount = std::max(0, aliveAlliesCount);
}

DndSystem::CombatPartyContextGuard::~CombatPartyContextGuard()
{
    gActiveCombatAlliesCount = previousCount_;
}

DndSystem::ArcaneAttackContextGuard::ArcaneAttackContextGuard(bool active)
    : previousActive_(gArcaneAttackActive)
{
    gArcaneAttackActive = active;
}

DndSystem::ArcaneAttackContextGuard::~ArcaneAttackContextGuard()
{
    gArcaneAttackActive = previousActive_;
}

int DndSystem::activeCombatAlliesCount()
{
    return gActiveCombatAlliesCount;
}

bool DndSystem::isArcaneAttackActive()
{
    return gArcaneAttackActive;
}

bool DndSystem::isRangedWeapon(const Weapon& weapon)
{
    return rangedWeaponStyle(weapon) != RangedWeaponStyle::None;
}

RangedWeaponStyle DndSystem::rangedWeaponStyle(const Weapon& weapon)
{
    const std::string lower = TextUtils::toLowerUtf8(weapon.getName());
    if (TextUtils::containsAny(lower, {"arbal", "pistole"}))
    {
        return RangedWeaponStyle::CrossbowMechanical;
    }
    if (TextUtils::containsAny(lower, {"fronde", "javelot", "lancer", "shuriken", "sarbacane"}))
    {
        return RangedWeaponStyle::ThrownHybrid;
    }
    if (weapon.getType() == WeaponType::Bow || TextUtils::containsAny(lower, {"arc"}))
    {
        return RangedWeaponStyle::BowTension;
    }
    return RangedWeaponStyle::None;
}

namespace
{
    bool gHasBowDrawOverride = false;
    BowDrawStance gBowDrawOverride = BowDrawStance::PowerDraw;
}

DndSystem::BowDrawStanceOverrideGuard::BowDrawStanceOverrideGuard(BowDrawStance stance)
    : previousHasOverride_(gHasBowDrawOverride), previousStance_(gBowDrawOverride)
{
    gHasBowDrawOverride = true;
    gBowDrawOverride = stance;
}

DndSystem::BowDrawStanceOverrideGuard::~BowDrawStanceOverrideGuard()
{
    gHasBowDrawOverride = previousHasOverride_;
    gBowDrawOverride = previousStance_;
}

BowDrawStance DndSystem::bowDrawStanceFor(const Player& player)
{
    const std::string lbl = canonicalKeyLabel(player, "posture_tir", "mode");
    if (lbl == "precise_aim") return BowDrawStance::PreciseAim;
    if (lbl == "ask_each_shot") return BowDrawStance::AskEachShot;
    return BowDrawStance::PowerDraw;
}

BowDrawStance DndSystem::effectiveBowDrawStanceFor(const Player& player)
{
    if (gHasBowDrawOverride)
    {
        return gBowDrawOverride;
    }
    const BowDrawStance stored = bowDrawStanceFor(player);
    return stored == BowDrawStance::AskEachShot ? BowDrawStance::PowerDraw : stored;
}

void DndSystem::setBowDrawStance(Player& player, BowDrawStance stance)
{
    std::string modeTag = "power_draw";
    if (stance == BowDrawStance::PreciseAim) modeTag = "precise_aim";
    else if (stance == BowDrawStance::AskEachShot) modeTag = "ask_each_shot";
    player.recordCanonicalEvent(
        "posture_tir",
        "mode",
        modeTag,
        1
    );
}

std::string DndSystem::bowDrawStanceLabel(BowDrawStance stance)
{
    if (stance == BowDrawStance::PreciseAim)
    {
        return "Tir précis (visée DEX pure, dégâts modérés)";
    }
    if (stance == BowDrawStance::AskEachShot)
    {
        return "Demander à chaque tir en combat";
    }
    return "Tir tendu (compromis -DEX/4 précision / +FOR/2 tension de corde)";
}

int DndSystem::nightVisibilityAccuracyModifier(const Player& player, bool meleeAttack)
{
    if (player.getCurrentDayPartName() != "Nuit") return 0;
    if (RaceCatalog::hasInnateNightVision(player.getRace()))
    {
        return 1;
    }
    if (!meleeAttack && player.getInventory().countMaterialById("sanctuary_candle") <= 0)
    {
        const int mitigation = ActionMasterySystem::nightInstinctPenaltyMitigation(player);
        return std::min(0, -1 + mitigation);
    }
    return 0;
}

int DndSystem::nightVisibilityEscapeBonusPercent(const Player& player)
{
    if (player.getCurrentDayPartName() == "Nuit" && RaceCatalog::hasInnateNightVision(player.getRace()))
    {
        return 4;
    }
    return 0;
}

RangedWeaponCombatProfile DndSystem::evaluateRangedWeaponProfile(const Player& player, const Weapon& weapon)
{
    RangedWeaponCombatProfile profile;
    profile.style = rangedWeaponStyle(weapon);
    if (profile.style == RangedWeaponStyle::None)
    {
        return profile;
    }

    const int str = player.getAttributes().getStrength();
    const int dex = effectiveDexterity(player);
    const int strMod = attributeModifier(str);
    const int dexMod = attributeModifier(dex);
    const int masteryWeakpoint = ActionMasterySystem::instinctiveAimWeakpointDamageBonus(player);

    if (profile.style == RangedWeaponStyle::BowTension)
    {
        const BowDrawStance stance = effectiveBowDrawStanceFor(player);
        if (stance == BowDrawStance::PreciseAim)
        {
            const int weakpointDamage = std::clamp(std::max(0, dexMod / 3) + masteryWeakpoint, 0, 10);
            profile.bonusDamage = weakpointDamage;
            profile.accuracyAdjustment = (str < 10 && weapon.getMaxDamageBonus() >= 12) ? -1 : 0;
            profile.rpSummary = "Arc [Tir précis] : pleine visée DEX, dégâts points faibles +" + std::to_string(profile.bonusDamage) + ".";
            return profile;
        }
        // Custom bow tension rule: drawing hard uses STR (+FOR/2 damage) + DEX weakpoint,
        // trading a small fraction of precision (-DEX/4) when drawing heavy tension, or -1 if STR < 10 on a heavy bow.
        const int tensionDamage = std::clamp(strMod / 2, -1, 10);
        const int weakpointDamage = std::clamp(dexMod / 3, 0, 6);
        profile.bonusDamage = std::clamp(tensionDamage + weakpointDamage + masteryWeakpoint, -1, 16);

        int accShift = 0;
        if (strMod >= 2 && dexMod >= 4)
        {
            accShift -= std::min(3, dexMod / 4);
        }
        if (str < 10 && weapon.getMaxDamageBonus() >= 12)
        {
            accShift -= 1;
        }
        profile.accuracyAdjustment = accShift;
        profile.rpSummary = "Arc [Tir tendu FOR+DEX] : dégâts "
            + std::string(profile.bonusDamage >= 0 ? "+" : "") + std::to_string(profile.bonusDamage)
            + (profile.accuracyAdjustment < 0 ? (", compromis tension " + std::to_string(profile.accuracyAdjustment) + " précision.") : ".");
        return profile;
    }

    if (profile.style == RangedWeaponStyle::CrossbowMechanical)
    {
        // Mechanical crossbow: no draw-strength penalty, pure DEX weakpoint precision.
        profile.bonusDamage = std::clamp(std::max(0, dexMod / 2) + masteryWeakpoint, 0, 14);
        profile.accuracyAdjustment = 0;
        profile.rpSummary = "Arbalète (mécanisme + points faibles DEX) : dégâts +"
            + std::to_string(profile.bonusDamage) + ".";
        return profile;
    }

    // Thrown / sling / javelin: balanced STR propulsion + DEX angle.
    profile.bonusDamage = std::clamp((strMod + dexMod) / 3 + masteryWeakpoint, -1, 14);
    profile.accuracyAdjustment = 0;
    profile.rpSummary = "Arme de lancer (propulsion FOR + angle DEX) : dégâts "
        + std::string(profile.bonusDamage >= 0 ? "+" : "") + std::to_string(profile.bonusDamage) + ".";
    return profile;
}

int DndSystem::meleeStrengthBonusDamage(const Player& player)
{
    const int mod = attributeModifier(player.getAttributes().getStrength());
    return std::clamp(mod / 2, -2, 12);
}

int DndSystem::arcaneSpellBonusDamage(const Player& player)
{
    const int bestMental = std::max(
        player.getAttributes().getIntelligence(),
        player.getAttributes().getWisdom()
    );
    const int mod = attributeModifier(bestMental);
    return std::clamp(mod / 2 + ActionMasterySystem::arcaneFocusDamageBonus(player), -2, 18);
}

int DndSystem::arcaneAttackBonus(const Player& player)
{
    const int lv = std::max(1, player.getLevel());
    const int proficiency = 2 + (lv / 8) + (lv / 24);
    const int bestMental = std::max(
        player.getAttributes().getIntelligence(),
        player.getAttributes().getWisdom()
    );
    int bonus = proficiency + attributeModifier(bestMental) + ActionMasterySystem::arcaneFocusAttackBonus(player);
    if (player.hasEquippedWeapon())
    {
        const Weapon weapon = player.getEquippedWeapon();
        if (!weapon.isBroken() && weapon.getType() == WeaponType::Staff)
        {
            bonus += 1;
        }
    }
    if (player.getCanonicalJournalCategoryTotal("observations_combat") >= 3)
    {
        bonus += 1;
    }
    return bonus;
}

int DndSystem::carryCapacityStrengthBonus(const Player& player)
{
    const int mod = attributeModifier(player.getAttributes().getStrength());
    return std::clamp(mod * 2, -6, 30);
}

int DndSystem::escapeDexterityModifierPercent(const Player& player)
{
    const int mod = attributeModifier(effectiveDexterity(player));
    const RaceOriginsEnvironmentEffect originsEnv = RaceCatalog::evaluateEnvironmentalModifiers(
        player.getRace(),
        player.getCurrentDayPartName(),
        player.getCurrentCityId()
    );
    return std::clamp(
        mod + ActionMasterySystem::acrobaticEvasionEscapeBonusPercent(player)
            + nightVisibilityEscapeBonusPercent(player)
            + originsEnv.escapeBonusPercent,
        -10,
        28
    );
}

int DndSystem::physicalReductionConstitutionPercent(const Player& player)
{
    const int mod = attributeModifier(effectiveConstitution(player));
    return std::clamp(mod / 2 + ActionMasterySystem::battlefieldGritPhysicalReductionPercent(player), 0, 14);
}

int DndSystem::magicalReductionWisdomPercent(const Player& player)
{
    const int mod = attributeModifier(player.getAttributes().getWisdom());
    return std::clamp(mod / 2, 0, 8);
}

int DndSystem::healingWisdomBonusPercent(const Player& player)
{
    const int mod = attributeModifier(player.getAttributes().getWisdom());
    return std::clamp(mod, 0, 8);
}

int DndSystem::charismaPressureBonus(const Player& player)
{
    const int mod = attributeModifier(player.getAttributes().getCharisma());
    return std::clamp(mod, -3, 12);
}

int DndSystem::charismaShopBuyModifierPercent(const Player& player)
{
    const int delta = (player.getAttributes().getCharisma() - 10) / 3;
    const int masteryDiscount = ActionMasterySystem::counterBargainingBuyDiscountPercent(player);
    return std::clamp(-delta - masteryDiscount, -8, 5);
}

int DndSystem::charismaShopSellModifierPercent(const Player& player)
{
    const int delta = (player.getAttributes().getCharisma() - 10) / 3;
    const int masteryBonus = ActionMasterySystem::counterBargainingSellBonusPercent(player);
    return std::clamp(delta + masteryBonus, -5, 8);
}

int DndSystem::wisdomExplorationVigilanceBonusPercent(const Player& player)
{
    const int delta = (player.getAttributes().getWisdom() - 10) / 2;
    const int masteryBonus = ActionMasterySystem::detailObservationVigilanceBonusPercent(player);
    const RaceOriginsEnvironmentEffect originsEnv = RaceCatalog::evaluateEnvironmentalModifiers(
        player.getRace(),
        player.getCurrentDayPartName(),
        player.getCurrentCityId()
    );
    return std::clamp(delta + masteryBonus + originsEnv.explorationVigilanceBonusPercent, -6, 30);
}

bool DndSystem::hasLevel50BonusClass(const Player& player)
{
    return !level50BonusClassName(player).empty();
}

bool DndSystem::hasLevel100BonusClass(const Player& player)
{
    return !level100BonusClassName(player).empty();
}

std::string DndSystem::level50BonusClassName(const Player& player)
{
    return canonicalKeyLabel(player, "classes_bonus", "niveau_50");
}

std::string DndSystem::level100BonusClassName(const Player& player)
{
    return canonicalKeyLabel(player, "classes_bonus", "niveau_100");
}

bool DndSystem::chooseLevel50BonusClass(Player& player, const std::string& className, std::vector<std::string>& outLines)
{
    if (player.getLevel() < 50)
    {
        outLines.push_back("La première classe bonus se débloque au niveau 50.");
        return false;
    }
    if (hasLevel50BonusClass(player))
    {
        outLines.push_back("Classe bonus de niveau 50 déjà choisie : " + level50BonusClassName(player) + ".");
        return false;
    }
    if (className.empty() || TextUtils::toLowerUtf8(className) == TextUtils::toLowerUtf8(player.getType()))
    {
        outLines.push_back("Choisis une classe bonus différente de ta classe principale (" + player.getType() + ").");
        return false;
    }

    const ClassPowerPack pack = ClassPowerPackSystem::getPackForClass(className);
    player.recordCanonicalEvent("classes_bonus", "niveau_50", className, 1);
    player.recordHistoricalEvent("bonus_class_50", className, "Classe bonus (niv. 50) choisie : " + className, false);
    if (!pack.identitySkillId.empty())
    {
        if (pack.identityIsActive)
        {
            player.unlockActiveSkill(pack.identitySkillId, pack.identitySkillName, true);
        }
        else
        {
            player.unlockPassiveSkill(pack.identitySkillId, pack.identitySkillName, true);
        }
    }

    outLines.push_back("Classe bonus niveau 50 acquise : " + className + " (" + pack.packName + ").");
    if (!pack.identitySkillName.empty())
    {
        outLines.push_back("Identité ajoutée : " + pack.identitySkillName + ".");
    }
    return true;
}

std::string DndSystem::computeGameChosenLevel100Class(const Player& player)
{
    const DndAttributes& a = player.getAttributes();
    std::vector<std::pair<int, int>> ranked = {
        {a.getStrength(), 1},
        {a.getDexterity(), 2},
        {a.getConstitution(), 3},
        {a.getIntelligence(), 4},
        {a.getWisdom(), 5},
        {a.getCharisma(), 6}
    };
    std::stable_sort(ranked.begin(), ranked.end(), [](const auto& x, const auto& y) {
        return x.first > y.first;
    });

    const int top1 = ranked[0].second;
    const int top2 = ranked[1].second;

    std::vector<std::string> candidates;
    if ((top1 == 1 && top2 == 3) || (top1 == 3 && top2 == 1))
        candidates = {"Colosse", "Paladin", "Chevalier"};
    else if ((top1 == 2 && top2 == 6) || (top1 == 6 && top2 == 2))
        candidates = {"Ombrelame", "Duelliste", "Barde"};
    else if ((top1 == 4 && top2 == 5) || (top1 == 5 && top2 == 4))
        candidates = {"Archimage", "Chronomancien", "Oracle"};
    else if ((top1 == 1 && top2 == 2) || (top1 == 2 && top2 == 1))
        candidates = {"Sabreur", "Rôdeur", "Assassin"};
    else if ((top1 == 3 && top2 == 5) || (top1 == 5 && top2 == 3))
        candidates = {"Templier", "Druide", "Gardien"};
    else if ((top1 == 4 && top2 == 6) || (top1 == 6 && top2 == 4))
        candidates = {"Conjurateur", "Illusionniste", "Occultiste"};
    else if (top1 == 1) candidates = {"Berserker", "Guerrier", "Chevalier"};
    else if (top1 == 2) candidates = {"Assassin", "Archer", "Duelliste"};
    else if (top1 == 3) candidates = {"Gardien", "Paladin", "Colosse"};
    else if (top1 == 4) candidates = {"Arcaniste", "Pyromancien", "Runiste"};
    else if (top1 == 5) candidates = {"Clerc", "Oracle", "Moine"};
    else candidates = {"Barde", "Commandant", "Invocateur"};

    const std::string mainLower = TextUtils::toLowerUtf8(player.getType());
    const std::string lv50Lower = TextUtils::toLowerUtf8(level50BonusClassName(player));
    for (const std::string& candidate : candidates)
    {
        const std::string low = TextUtils::toLowerUtf8(candidate);
        if (low != mainLower && low != lv50Lower)
        {
            return candidate;
        }
    }
    return "Aventurier éveillé";
}

bool DndSystem::maybeGrantLevel100BonusClass(Player& player, std::vector<std::string>& outLines)
{
    if (player.getLevel() < 100 || hasLevel100BonusClass(player))
    {
        return false;
    }

    const std::string chosen = computeGameChosenLevel100Class(player);
    const ClassPowerPack pack = ClassPowerPackSystem::getPackForClass(chosen);
    player.recordCanonicalEvent("classes_bonus", "niveau_100", chosen, 1);
    player.recordHistoricalEvent(
        "bonus_class_100",
        chosen,
        "Dernière classe bonus (niv. 100) révélée par le jeu : " + chosen,
        false
    );
    if (!pack.identitySkillId.empty())
    {
        if (pack.identityIsActive)
        {
            player.unlockActiveSkill(pack.identitySkillId, pack.identitySkillName, true);
        }
        else
        {
            player.unlockPassiveSkill(pack.identitySkillId, pack.identitySkillName, true);
        }
    }

    outLines.push_back("Palier niveau 100 atteint : tes stats et tes actes révèlent ta dernière classe bonus — " + chosen + " !");
    if (!pack.identitySkillName.empty())
    {
        outLines.push_back("Identité ajoutée : " + pack.identitySkillName + ".");
    }
    return true;
}

std::vector<std::string> DndSystem::buildAttributeSummaryLines(const Player& player)
{
    const DndAttributes& a = player.getAttributes();
    const int cap = maxStatForLevel(player.getLevel());
    std::vector<std::string> lines;
    lines.push_back(
        "Plafond actuel par attribut : " + std::to_string(cap)
        + " (base 19, +5 tous les 15 niveaux) | Points à répartir : " + std::to_string(player.getUnspentAttributePoints())
        + " | Échanges niv. 20 dispo : " + std::to_string(availableRespecSwaps(player))
    );
    auto fmt = [&](int v) {
        const int mod = attributeModifier(v);
        return std::to_string(v) + "/" + std::to_string(cap) + " (" + (mod >= 0 ? "+" : "") + std::to_string(mod) + ")";
    };
    const int dexPenalty = armorDexterityPenalty(player);
    std::string dexText = fmt(a.getDexterity());
    if (dexPenalty > 0)
    {
        dexText += " [-" + std::to_string(dexPenalty) + " armure -> " + std::to_string(effectiveDexterity(player)) + "]";
    }
    const int tempCon = armorTemporaryConstitutionBonus(player);
    std::string conText = fmt(a.getConstitution());
    if (tempCon > 0)
    {
        conText += " [+" + std::to_string(tempCon) + " armure -> " + std::to_string(a.getConstitution() + tempCon) + "]";
    }
    lines.push_back("FOR : " + fmt(a.getStrength()) + " | DEX : " + dexText + " | CON : " + conText);
    const std::string armorWarn = armorRequirementWarningLine(player);
    if (!armorWarn.empty())
    {
        lines.push_back(armorWarn);
    }
    const std::string weaponWarn = weaponRequirementWarningLine(player);
    if (!weaponWarn.empty())
    {
        lines.push_back(weaponWarn);
    }
    lines.push_back("INT : " + fmt(a.getIntelligence()) + " | SAG : " + fmt(a.getWisdom()) + " | CHA : " + fmt(a.getCharisma()));
    const auto fmtSigned = [](int value) -> std::string {
        return (value >= 0 ? "+" : "") + std::to_string(value);
    };
    lines.push_back(
        "Classe d'Armure (CA D&D 2014) : " + std::to_string(playerArmorClass(player))
        + " | Toucher mêlée : " + fmtSigned(playerAttackBonus(player, true))
        + " | Toucher distance : " + fmtSigned(playerAttackBonus(player, false))
    );
    if (hasLevel50BonusClass(player))
    {
        lines.push_back("Classe bonus niv. 50 : " + level50BonusClassName(player) + ".");
    }
    else if (player.getLevel() >= 50)
    {
        lines.push_back("Classe bonus niv. 50 : disponible à choisir !");
    }
    if (hasLevel100BonusClass(player))
    {
        lines.push_back("Dernière classe bonus niv. 100 (révélée) : " + level100BonusClassName(player) + ".");
    }
    return lines;
}
