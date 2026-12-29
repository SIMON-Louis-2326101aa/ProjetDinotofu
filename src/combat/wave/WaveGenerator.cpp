// EN: WaveGenerator.cpp briefly defines this Dinotofu module and its responsibilities.
// FR: WaveGenerator.cpp résume brièvement ce module de Dinotofu et ses responsabilités.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#include "combat/wave/WaveGenerator.hpp"

#include "entity/MonsterCatalog.hpp"
#include "progression/DifficultyRules.hpp"
#include "world/LunarCycleSystem.hpp"

#include <algorithm>

namespace
{
    constexpr int MIN_WAVE_SIZE = 2;
    constexpr int MAX_WAVE_SIZE = 10;

    int waveSizeForPlayerLevel(int playerLevel)
    {
        const int size = MIN_WAVE_SIZE + (playerLevel / 2);
        return std::clamp(size, MIN_WAVE_SIZE, MAX_WAVE_SIZE);
    }

    int monsterLevelForPlayerLevel(int playerLevel, int variation)
    {
        return std::clamp(playerLevel + variation, 1, 99);
    }

    // EN: evolvedMonsterChanceForPlayerLevel declares or implements a focused behavior used by this module.
    // FR: evolvedMonsterChanceForPlayerLevel déclare ou implémente un comportement précis utilisé par ce module.
    int evolvedMonsterChanceForPlayerLevel(int playerLevel)
    {
        if (playerLevel <= 2) return 1;
        if (playerLevel <= 4) return 3;
        if (playerLevel <= 7) return 5;
        if (playerLevel <= 12) return 8;
        if (playerLevel <= 20) return 10;
        return 12;
    }

    int maxElitesForDifficulty(DifficultyMode difficulty)
    {
        switch (difficulty)
        {
            case DifficultyMode::Easy: return 1;
            case DifficultyMode::Normal: return 2;
            case DifficultyMode::Hard: return 3;
            case DifficultyMode::Nightmare: return 4;
            case DifficultyMode::Lethal: return 5;
            default: return 2;
        }
    }

    int evolvedMonsterChanceCapForDifficulty(DifficultyMode difficulty)
    {
        switch (difficulty)
        {
            case DifficultyMode::Easy: return 6;
            case DifficultyMode::Hard: return 15;
            case DifficultyMode::Nightmare: return 18;
            case DifficultyMode::Lethal: return 22;
            case DifficultyMode::Normal:
            default: return 12;
        }
    }

    bool shouldCreateEvolvedMonster(
        const Player& player,
        int monsterLevel,
        Random& random,
        DifficultyMode difficulty
    )
    {
        int chance = evolvedMonsterChanceForPlayerLevel(player.getLevel())
            + DifficultyRules::getEvolvedMonsterChanceModifier(difficulty);

        if (monsterLevel > player.getLevel())
        {
            chance += 1;
        }

        if (player.getLevel() >= 10)
        {
            chance += 1;
        }

        chance = std::max(0, std::min(chance, evolvedMonsterChanceCapForDifficulty(difficulty)));

        return random.between(1, 100) <= chance;
    }

    // EN: applyPercentage declares or implements a focused behavior used by this module.
    // FR: applyPercentage déclare ou implémente un comportement précis utilisé par ce module.
    int applyPercentage(int value, int percentage)
    {
        int modified = value * percentage / 100;
        return std::max(1, modified);
    }

    // EN: scaleMonsterForDifficulty declares or implements a focused behavior used by this module.
    // FR: scaleMonsterForDifficulty déclare ou implémente un comportement précis utilisé par ce module.
    Monster scaleMonsterForDifficulty(const Monster& monster, DifficultyMode difficulty)
    {
        int hpPercentage = DifficultyRules::getMonsterHealthPercentage(difficulty);
        int damagePercentage = DifficultyRules::getMonsterDamagePercentage(difficulty);

        if (hpPercentage == 100 && damagePercentage == 100)
        {
            return monster;
        }

        return Monster(
            monster.getName(),
            monster.getType(),
            monster.getRace(),
            monster.getLevel(),
            applyPercentage(monster.getMaxHp(), hpPercentage),
            applyPercentage(monster.getMinDamage(), damagePercentage),
            applyPercentage(monster.getMaxDamage(), damagePercentage),
            applyPercentage(monster.getCriticalDamage(), damagePercentage),
            monster.getHealingPotionCount(),
            monster.getDamagePotionCount(),
            monster.isInvocation(),
            monster.isElite(),
            !monster.areStatsVisible(),
            monster.isEvolved()
        );
    }
}

bool WaveGenerator::areEliteRacesCompatible(Race first, Race second)
{
    if (first == second) return true;

    auto pairMatches = [&](Race a, Race b) {
        return (first == a && second == b) || (first == b && second == a);
    };

    // Famille sauvage / meute / tribus (ex. gobelin + loup/bête, orc + hobgobelin + bête, plante + insectoïde)
    if (pairMatches(Race::Bete, Race::Gobelin)
        || pairMatches(Race::Bete, Race::Orc)
        || pairMatches(Race::Bete, Race::Hobgobelin)
        || pairMatches(Race::Bete, Race::Humain)
        || pairMatches(Race::Bete, Race::Plante)
        || pairMatches(Race::Bete, Race::Insectoide)
        || pairMatches(Race::Gobelin, Race::Orc)
        || pairMatches(Race::Gobelin, Race::Hobgobelin)
        || pairMatches(Race::Orc, Race::Hobgobelin)
        || pairMatches(Race::Plante, Race::Insectoide)
        || pairMatches(Race::Plante, Race::Fee)
        || pairMatches(Race::Slime, Race::Plante)
        || pairMatches(Race::Slime, Race::Insectoide))
    {
        return true;
    }

    // Famille constructions / arcanes / esprits (ex. automate + esprit, anomalie + élémentaire)
    if (pairMatches(Race::Construction, Race::Esprit)
        || pairMatches(Race::Construction, Race::AnomalieArcanique)
        || pairMatches(Race::Construction, Race::Elementaire)
        || pairMatches(Race::Construction, Race::Ange)
        || pairMatches(Race::Esprit, Race::AnomalieArcanique)
        || pairMatches(Race::Esprit, Race::Elementaire)
        || pairMatches(Race::Esprit, Race::MortVivant)
        || pairMatches(Race::Esprit, Race::Demon)
        || pairMatches(Race::Esprit, Race::Fee)
        || pairMatches(Race::AnomalieArcanique, Race::Elementaire)
        || pairMatches(Race::AnomalieArcanique, Race::Aberration))
    {
        return true;
    }

    // Famille ombres / morts-vivants / démons
    if (pairMatches(Race::MortVivant, Race::Demon)
        || pairMatches(Race::MortVivant, Race::Aberration)
        || pairMatches(Race::Demon, Race::Aberration)
        || pairMatches(Race::Demon, Race::Elementaire))
    {
        return true;
    }

    // Famille draconique
    if (pairMatches(Race::Dragon, Race::Draconide)
        || pairMatches(Race::Dragon, Race::Elementaire)
        || pairMatches(Race::Draconide, Race::Elementaire)
        || pairMatches(Race::Draconide, Race::Bete))
    {
        return true;
    }

    // Famille humaine / factions organisées
    if (pairMatches(Race::Humain, Race::Ange)
        || pairMatches(Race::Humain, Race::Construction))
    {
        return true;
    }

    return false;
}

EnemyCombatQueue WaveGenerator::createWaveForPlayer(
    const Player& player,
    Random& random
)
{
    return createWaveForPlayer(player, random, DifficultyMode::Normal);
}

EnemyCombatQueue WaveGenerator::createWaveForPlayer(
    const Player& player,
    Random& random,
    DifficultyMode difficulty
)
{
    EnemyCombatQueue wave;

    const LunarMoonType activeMoon = LunarCycleSystem::activeMoonFor(player);
    int waveSize = waveSizeForPlayerLevel(player.getLevel());
    int maxElitesInWave = maxElitesForDifficulty(difficulty);
    if (activeMoon == LunarMoonType::BloodRed)
    {
        // Lune de Sang : taille de vague x1.5 (plafonnée proprement à 15) et plafond d'Élites x1.5.
        waveSize = std::clamp((waveSize * 3 + 1) / 2, MIN_WAVE_SIZE, 15);
        maxElitesInWave = std::max(1, (maxElitesInWave * 3 + 1) / 2);
    }

    int eliteCountInWave = 0;
    std::vector<Race> eliteRacesInWave;

    for (int i = 0; i < waveSize; ++i)
    {
        int allowedVariation = 2;
        if (player.getLevel() >= 5)
        {
            allowedVariation = 4;
        }
        if (player.getLevel() >= 10)
        {
            allowedVariation = 7;
        }
        if (player.getLevel() >= 20)
        {
            allowedVariation = 12;
        }
        int levelVariation = random.between(-allowedVariation, allowedVariation);

        int monsterLevel = monsterLevelForPlayerLevel(
            player.getLevel(),
            levelVariation
        );

        if (monsterLevel < 1)
        {
            monsterLevel = 1;
        }

        int maximumRandomLevel = player.getLevel() + allowedVariation;
        if (maximumRandomLevel > Player::MAX_LEVEL)
        {
            maximumRandomLevel = Player::MAX_LEVEL;
        }

        if (monsterLevel > maximumRandomLevel)
        {
            monsterLevel = maximumRandomLevel;
        }

        auto isEliteAllowed = [&](const Monster& candidate) -> bool {
            if (!candidate.isElite()) return true;
            if (eliteCountInWave >= maxElitesInWave) return false;
            for (Race existingRace : eliteRacesInWave)
            {
                if (!areEliteRacesCompatible(existingRace, candidate.getRace()))
                {
                    return false;
                }
            }
            return true;
        };

        Monster monster = MonsterCatalog::createRandomMonsterForLevel(monsterLevel, random);
        if (activeMoon != LunarMoonType::None && activeMoon != LunarMoonType::BloodRed
            && !LunarCycleSystem::raceMatchesMoonAffinity(activeMoon, monster.getRace())
            && random.between(1, 100) <= 55)
        {
            for (int affinityTry = 0; affinityTry < 6; ++affinityTry)
            {
                Monster themed = MonsterCatalog::createRandomMonsterForLevel(monsterLevel, random);
                if (LunarCycleSystem::raceMatchesMoonAffinity(activeMoon, themed.getRace()))
                {
                    monster = themed;
                    break;
                }
            }
        }
        for (int attempt = 0; attempt < 8 && !isEliteAllowed(monster); ++attempt)
        {
            monster = MonsterCatalog::createRandomMonsterForLevel(monsterLevel, random);
        }
        if (!isEliteAllowed(monster))
        {
            // Fallback garanti non-élite si tous les tirages sont tombés sur un élite incompatible / hors plafond.
            monster = Monster(
                monster.getName(),
                monster.getType(),
                monster.getRace(),
                monster.getLevel(),
                std::max(1, monster.getMaxHp() * 82 / 100),
                std::max(1, monster.getMinDamage() * 85 / 100),
                std::max(1, monster.getMaxDamage() * 85 / 100),
                std::max(1, monster.getCriticalDamage() * 85 / 100),
                monster.getHealingPotionCount(),
                monster.getDamagePotionCount(),
                monster.isInvocation(),
                false,
                !monster.areStatsVisible(),
                false
            );
        }

        if (monster.isElite())
        {
            ++eliteCountInWave;
            eliteRacesInWave.push_back(monster.getRace());
        }

        if (!monster.isElite() && shouldCreateEvolvedMonster(player, monsterLevel, random, difficulty))
        {
            bool evolvedCompatible = (eliteCountInWave < maxElitesInWave);
            for (Race existingRace : eliteRacesInWave)
            {
                if (!areEliteRacesCompatible(existingRace, monster.getRace()))
                {
                    evolvedCompatible = false;
                    break;
                }
            }
            if (evolvedCompatible)
            {
                monster = MonsterCatalog::createEvolvedVariant(monster, random);
                if (monster.isElite())
                {
                    ++eliteCountInWave;
                    eliteRacesInWave.push_back(monster.getRace());
                }
            }
        }

        // Lune de Sang : chance supplémentaire d'Élite (+12 %) si sous le plafond x1.5 et compatible.
        if (activeMoon == LunarMoonType::BloodRed
            && !monster.isElite()
            && eliteCountInWave < maxElitesInWave
            && random.between(1, 100) <= 12)
        {
            bool compat = true;
            for (Race existingRace : eliteRacesInWave)
            {
                if (!areEliteRacesCompatible(existingRace, monster.getRace()))
                {
                    compat = false;
                    break;
                }
            }
            if (compat)
            {
                monster = MonsterCatalog::createEliteVariant(monster, random);
                if (monster.isElite())
                {
                    ++eliteCountInWave;
                    eliteRacesInWave.push_back(monster.getRace());
                }
            }
        }

        monster = scaleMonsterForDifficulty(monster, difficulty);

        if (activeMoon == LunarMoonType::BloodRed)
        {
            monster.scaleCombatStats(130, 130); // Lune de Sang : +30% PV et dégâts !
        }
        else if (activeMoon == LunarMoonType::SapGreen)
        {
            monster.scaleCombatStats(112, 100); // Lune Verte : +12% PV max et actuels !
        }

        wave.addWaitingEnemy(monster);
    }

    wave.initializeFrontLine();
    wave.synchronizeEliteLeaderAuras(false);

    return wave;
}
