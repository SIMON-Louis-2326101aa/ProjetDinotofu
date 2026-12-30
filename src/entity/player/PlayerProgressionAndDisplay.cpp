// EN: Career statistics, XP/level progression, stat adjustments, and terminal sheet display for Player.
// FR: Statistiques de carrière, progression d'expérience/niveaux, ajustements de stats et affichage de fiche pour Player.

#include "entity/Player.hpp"
#include "entity/player/PlayerUiSupport.hpp"
#include "character/RaceCatalog.hpp"
#include "class_system/ClassCatalog.hpp"
#include "class_system/ClassPowerPackSystem.hpp"
#include "combat/system/CombatClassSystem.hpp"
#include "economy/Money.hpp"
#include "interface/menu/common/MessageScreen.hpp"
#include "item/equipment/EquipmentWeightRules.hpp"
#include "progression/DifficultyRules.hpp"
#include "progression/DndSystem.hpp"
#include "progression/Level.hpp"
#include "progression/TitleProgressSystem.hpp"
#include "progression/language/LanguageSystem.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
    std::string playerWeaponCategoryLabel(WeaponType type)
    {
        switch (type)
        {
            case WeaponType::Dagger: return "Dague / arme légère";
            case WeaponType::Bow: return "Arc / arme à distance";
            case WeaponType::Staff: return "Bâton / catalyseur";
            case WeaponType::Sword: return "Épée";
            case WeaponType::Axe: return "Hache";
            case WeaponType::Hammer: return "Marteau / arme lourde";
            case WeaponType::Spear: return "Lance";
            case WeaponType::BareHands: return "Mains nues";
            default: return "Arme inconnue";
        }
    }
}

int Player::getVictories() const
{
    return victories;
}

int Player::getDefeats() const
{
    return defeats;
}

int Player::getEscapes() const
{
    return escapes;
}

int Player::getEscapeOpeningProgress() const
{
    return escapeOpeningProgress;
}

int Player::getSuccessfulEscapeOpenings() const
{
    return successfulEscapeOpenings;
}

void Player::recordSuccessfulEscapeOpening()
{
    ++escapeOpeningProgress;
    ++successfulEscapeOpenings;
}

void Player::resetEscapeOpeningProgress()
{
    escapeOpeningProgress = 0;
}

int Player::getDeaths() const
{
    return deaths;
}

int Player::getEnemiesKilled() const
{
    return enemiesKilled;
}

int Player::getBossesKilled() const
{
    return bossesKilled;
}

int Player::getPvpVictories() const
{
    return pvpVictories;
}

int Player::getPvpDefeats() const
{
    return pvpDefeats;
}

const std::vector<std::string>& Player::getPvpLethalEliminations() const
{
    return pvpLethalEliminations;
}


bool Player::isClone() const
{
    return cloneCharacter;
}

void Player::setClone(bool clone)
{
    cloneCharacter = clone;
}

void Player::setLoadedStatistics(
    int loadedCombatsStarted,
    int loadedWorldDaysElapsed,
    int loadedWorldDayProgressUnits,
    int loadedVictories,
    int loadedDefeats,
    int loadedEscapes,
    int loadedDeaths,
    int loadedEnemiesKilled,
    int loadedBossesKilled,
    int loadedPvpVictories,
    int loadedPvpDefeats
)
{
    combatsStarted = loadedCombatsStarted < 0 ? 0 : loadedCombatsStarted;
    worldDaysElapsed = loadedWorldDaysElapsed < 0 ? combatsStarted : loadedWorldDaysElapsed;
    if (worldDaysElapsed < combatsStarted)
    {
        worldDaysElapsed = combatsStarted;
    }

    worldDayProgressUnits = loadedWorldDayProgressUnits < 0 ? 0 : loadedWorldDayProgressUnits;
    if (worldDayProgressUnits >= getWorldDayUnitsPerDay())
    {
        worldDaysElapsed += worldDayProgressUnits / getWorldDayUnitsPerDay();
        worldDayProgressUnits %= getWorldDayUnitsPerDay();
    }

    victories = loadedVictories < 0 ? 0 : loadedVictories;
    defeats = loadedDefeats < 0 ? 0 : loadedDefeats;
    escapes = loadedEscapes < 0 ? 0 : loadedEscapes;
    deaths = loadedDeaths < 0 ? 0 : loadedDeaths;
    enemiesKilled = loadedEnemiesKilled < 0 ? 0 : loadedEnemiesKilled;
    bossesKilled = loadedBossesKilled < 0 ? 0 : loadedBossesKilled;
    pvpVictories = loadedPvpVictories < 0 ? 0 : loadedPvpVictories;
    pvpDefeats = loadedPvpDefeats < 0 ? 0 : loadedPvpDefeats;
}

void Player::recordCombatStarted()
{
    combatsStarted++;
    advanceWorldDays(1);
    resetClassSkillCooldown();
    recordCurrentEquipmentUsage();
    refreshCareerSkillProgress();
}

void Player::recordVictory()
{
    victories++;
    recordWeaponCategoryUsed(playerWeaponCategoryLabel(getEquippedWeapon().getType()));
    reduceWorldGazeDurationAfterCombat();

    if (getMaxMana() > 0 && currentMana == 0)
    {
        grantTitle("À sec");
    }
    if (manaExhaustionTurns > 0)
    {
        grantTitle("Plus rien dans les veines");
    }
    if (hp > 0 && maxHp > 0 && hp * 100 <= maxHp * 15)
    {
        grantTitle("Promis c'était calculé");
        grantTitle("Le plan était de survivre");
    }
    if (hp > 0 && maxHp > 0 && hp * 100 <= maxHp * 10)
    {
        grantTitle("Encore entier, c'est l'essentiel");
    }
    if (DndSystem::playerArmorClass(*this) >= 22)
    {
        grantTitle("Touche-moi si tu peux");
    }

    // Origin / Race situational combat trophies
    const bool isNightPart = (worldDayProgressUnits >= 4);
    const bool isNoonPart = (worldDayProgressUnits == 1);
    if (isNightPart && (race == CharacterRace::Vampire || race == CharacterRace::DarkElf || race == CharacterRace::Demon))
    {
        grantTitle("Allergique au midi");
    }
    if (isNoonPart && race == CharacterRace::Vampire)
    {
        grantTitle("Crème solaire indice 500");
    }
    if ((race == CharacterRace::SemiLizard || race == CharacterRace::AwakenedSlime)
        && (currentCityId == "palentopia" || currentCityId == "port_lanterne"))
    {
        grantTitle("Comme un lézard dans l'eau");
    }
    if ((race == CharacterRace::Dwarf || race == CharacterRace::MinerKobold || race == CharacterRace::ForgeAutomaton)
        && currentCityId == "karak_nain")
    {
        grantTitle("Né sous la roche");
    }
    if ((race == CharacterRace::Elf || race == CharacterRace::Fairy || race == CharacterRace::Kitsune || race == CharacterRace::SemiWolf)
        && currentCityId == "fleche_lymerie")
    {
        grantTitle("Murmure de la canopée");
    }

    // Streaks: 5 undamaged victories & 10 no-healing-potion victories
    const bool undamagedThisFight = (challengeCombatDamageTaken == 0);
    if (undamagedThisFight)
    {
        recordCanonicalEvent("combats_sans_degats_suite", "streak", "Combats victorieux sans subir de dégât", 1);
        if (getCanonicalJournalRecordCount("combats_sans_degats_suite", "streak") >= 5)
        {
            grantTitle("Sans une égratignure");
        }
    }
    else
    {
        const int cur = getCanonicalJournalRecordCount("combats_sans_degats_suite", "streak");
        if (cur > 0) recordCanonicalEvent("combats_sans_degats_suite", "streak", "Série réinitialisée", -cur);
    }

    if (challengeCombatConsumablesUsed == 0)
    {
        recordCanonicalEvent("combats_sans_potion_suite", "streak", "Combats victorieux sans potion", 1);
        if (getCanonicalJournalRecordCount("combats_sans_potion_suite", "streak") >= 10)
        {
            grantTitle("À la dure");
        }
    }
    else
    {
        const int cur = getCanonicalJournalRecordCount("combats_sans_potion_suite", "streak");
        if (cur > 0) recordCanonicalEvent("combats_sans_potion_suite", "streak", "Série réinitialisée", -cur);
    }

    refreshCareerSkillProgress();
}

void Player::recordDefeat()
{
    defeats++;
    reduceWorldGazeDurationAfterCombat();
    refreshCareerSkillProgress();
}

void Player::recordEscape()
{
    escapes++;
    if (escapes >= 10)
    {
        grantTitle("Par ici la sortie (de secours)");
    }
    if (getCanonicalJournalRecordCount("dnd_ecart_ca_avertissement", "vu") > 0)
    {
        grantTitle("Fuite stratégique, ça se respecte");
    }
    reduceWorldGazeDurationAfterCombat();
    refreshCareerSkillProgress();
}

void Player::recordDeath(bool permanentDeath)
{
    deaths++;
    if (deaths >= 1)
    {
        if (!permanentDeath)
        {
            grantTitle("Première chute officielle");
            grantTitle("Survivant administratif");
        }
        else if (level >= 30)
        {
            grantTitle("Belle mort, zéro regret (presque)");
        }
        grantTitle("J'ai glissé chef");
    }
    refreshCareerSkillProgress();
}

void Player::recordEnemyKills(int amount)
{
    if (amount <= 0)
    {
        return;
    }

    enemiesKilled += amount;

    if (enemiesKilled >= 10)
    {
        grantTitle("Ça compte comme entraînement");
    }
    if (enemiesKilled >= 100)
    {
        grantTitle("Nettoyeur professionnel");
    }
    if (enemiesKilled >= 1000)
    {
        grantTitle("Le compteur a abandonné");
    }
    if (enemiesKilled >= 10000)
    {
        grantTitle("Pourquoi ils étaient autant ?");
    }

    recordGameplaySkillProgressForKills(amount);
}

void Player::recordBossKill()
{
    bossesKilled++;
    refreshCareerSkillProgress();
}

void Player::recordPvpVictory()
{
    pvpVictories++;
    grantTitle("Ça compte pas, je m'échauffais");
}

void Player::recordPvpDefeat()
{
    pvpDefeats++;
    grantTitle("Ça compte pas, je m'échauffais");
}

void Player::recordPvpLethalElimination(const std::string& characterName, const std::string& accountName)
{
    std::string label = characterName + " | compte : " + accountName;
    pvpLethalEliminations.push_back(label);
}

void Player::setLoadedPvpLethalEliminations(const std::vector<std::string>& eliminations)
{
    pvpLethalEliminations = eliminations;
}

void Player::displayCareerStatistics(DifficultyMode difficulty) const
{
    std::vector<std::string> lines;
    lines.push_back("Date actuelle : " + formatWorldDateLine());
    lines.push_back("Moment actuel : " + formatWorldDayPartLine());
    lines.push_back("Jours écoulés : " + std::to_string(worldDaysElapsed));
    lines.push_back("Combats lancés : " + std::to_string(combatsStarted));
    lines.push_back("Victoires : " + std::to_string(victories));
    lines.push_back("Défaites : " + std::to_string(defeats));
    lines.push_back("Fuites : " + std::to_string(escapes));

    if (difficulty == DifficultyMode::Lethal)
    {
        lines.push_back("Morts du personnage : [STATISTIQUE CORROMPUE]");
        lines.push_back("But de mission : survivre.");
        lines.push_back("Vous ne deviez pas mourir.");
    }
    else
    {
        lines.push_back("Morts du personnage : " + std::to_string(deaths));
    }

    lines.push_back("Ennemis tués : " + std::to_string(enemiesKilled));
    lines.push_back("Boss vaincus : " + std::to_string(bossesKilled));
    lines.push_back("JcJ remportés : " + std::to_string(pvpVictories));
    lines.push_back("JcJ perdus : " + std::to_string(pvpDefeats));

    if (!pvpLethalEliminations.empty())
    {
        lines.push_back("");
        lines.push_back("Éliminations JcJ Léthal :");

        for (const std::string& elimination : pvpLethalEliminations)
        {
            lines.push_back("- " + elimination);
        }
    }

    PlayerUiSupport::showPlayerScreen("STATISTIQUES DE PARCOURS", "player.career_statistics", lines, false);
}


void Player::takeDamage(int damage)
{
    if (godModeEnabled && damage > 0)
    {
        MessageScreen::show(
            "MODE GOD",
            "player.god_mode.damage_refused",
            {name + " devrait perdre " + std::to_string(damage) + " PV, mais le mode god refuse la réalité."},
            false
        );
        return;
    }

    const int hpBefore = hp;
    Entity::takeDamage(damage);
    if (challengeCombatTrackingActive && hpBefore > hp)
    {
        challengeCombatDamageTaken += hpBefore - hp;
    }
}

void Player::applyFlatStatBonus(
    int maxHpBonus,
    int minDamageBonus,
    int maxDamageBonus,
    int criticalDamageBonus
)
{
    maxHp += maxHpBonus;
    hp += maxHpBonus;

    minDamage += minDamageBonus;
    maxDamage += maxDamageBonus;
    this->criticalDamage += criticalDamageBonus;

    if (maxHp < 1)
    {
        maxHp = 1;
    }

    if (hp < 1)
    {
        hp = 1;
    }

    if (minDamage < 0)
    {
        minDamage = 0;
    }

    if (maxDamage < minDamage)
    {
        maxDamage = minDamage;
    }

    if (this->criticalDamage < maxDamage)
    {
        this->criticalDamage = maxDamage;
    }
}

QuestLog& Player::getQuestLog()
{
    return questLog;
}

const QuestLog& Player::getQuestLog() const
{
    return questLog;
}

void Player::gainExperience(int amount)
{
    if (amount <= 0)
    {
        return;
    }

    experience += amount;

    while (level < MAX_LEVEL)
    {
        int experienceRequired = Level::getExperienceRequiredForNextLevel(level);

        if (experienceRequired <= 0 || experience < experienceRequired)
        {
            break;
        }

        experience -= experienceRequired;
        levelUp();
    }

    if (level >= MAX_LEVEL)
    {
        level = MAX_LEVEL;
        experience = 0;
    }
}

void Player::loseExperience(int amount)
{
    if (amount <= 0)
    {
        return;
    }

    experience -= amount;

    if (experience < 0)
    {
        experience = 0;
    }
}

void Player::levelUp()
{
    if (level >= MAX_LEVEL)
    {
        level = MAX_LEVEL;
        experience = 0;

        MessageScreen::show(
            "NIVEAU MAXIMUM",
            "player.level.max",
            {
                name + " est déjà au niveau maximum : 255.",
                "Tous les bits sont à 1. Plus haut, ce serait de la triche... enfin presque."
            },
            false
        );
        return;
    }

    const int previousHp = std::max(0, hp);
    const int previousMaxHp = std::max(1, maxHp);
    const int previousMana = getMana();
    const int previousMaxMana = std::max(1, getMaxMana());

    level++;

    if (level >= 15 && hasEquippedWeapon())
    {
        const std::string wName = getEquippedWeapon().getName();
        if (wName.find("entraînement") != std::string::npos
            || wName.find("rouillée") != std::string::npos
            || wName.find("apprenti") != std::string::npos
            || wName.find("émoussée") != std::string::npos
            || wName.find("en bois") != std::string::npos)
        {
            grantTitle("Valeur sentimentale");
        }
    }

    maxHp += 20;
    if (previousHp <= 0)
    {
        hp = 0;
    }
    else if (previousHp >= previousMaxHp)
    {
        hp = maxHp;
    }
    else
    {
        const long long scaledHp = (static_cast<long long>(previousHp) * maxHp + (previousMaxHp / 2)) / previousMaxHp;
        hp = std::clamp(static_cast<int>(scaledHp), 1, maxHp);
    }

    const int updatedMaxMana = getMaxMana();
    if (updatedMaxMana > previousMaxMana)
    {
        if (previousMana <= 0)
        {
            currentMana = 0;
        }
        else if (previousMana >= previousMaxMana)
        {
            currentMana = updatedMaxMana;
        }
        else
        {
            const long long scaledMana = (static_cast<long long>(previousMana) * updatedMaxMana + (previousMaxMana / 2)) / previousMaxMana;
            currentMana = std::clamp(static_cast<int>(scaledMana), 0, updatedMaxMana);
        }
    }

    minDamage += 1;
    maxDamage += 2;
    criticalDamage += 3;

    const int gainedAttrPoints = DndSystem::pointsGrantedOnLevelUp(level);
    unspentAttributePoints += gainedAttrPoints;

    std::vector<std::string> levelUpLines = {
        name + " monte au niveau " + std::to_string(level) + " !",
        "Ses PV maximum augmentent, mais ses blessures ne disparaissent pas gratuitement.",
        "PV conservés au même pourcentage : " + std::to_string(hp) + "/" + std::to_string(maxHp) + "."
    };
    if (gainedAttrPoints > 0)
    {
        levelUpLines.push_back(
            "Attributs D&D : +" + std::to_string(gainedAttrPoints)
            + " point à répartir (total dispo : " + std::to_string(unspentAttributePoints)
            + ", plafond actuel : " + std::to_string(DndSystem::maxStatForLevel(level)) + ")."
        );
    }
    if (level % DndSystem::CAP_STEP_LEVELS == 0)
    {
        levelUpLines.push_back(
            "Palier de maîtrise : le plafond de chaque attribut augmente de +5 (nouveau max : "
            + std::to_string(DndSystem::maxStatForLevel(level)) + ")."
        );
    }
    if (level % DndSystem::SWAP_INTERVAL_LEVELS == 0)
    {
        levelUpLines.push_back("Palier 20 : +1 crédit d'échange d'attribut (1 point transférable si voulu dans Attributs).");
    }
    if (level == 15)
    {
        levelUpLines.push_back("Palier niveau 15 : la recherche d'équipe et le recrutement sont désormais activables (Paramètres ou Réseau d'aventuriers).");
    }
    if (level == 25)
    {
        levelUpLines.push_back("Palier niveau 25 : les flirts et la recherche de couple sont désormais activables (Paramètres ou Rencontres locales ; mariage au niveau 30).");
        levelUpLines.push_back("Palier niveau 25 : l'épreuve volontaire d'Éveil de classe est désormais consultable au Terrain d'entraînement (conditions multiples requises).");
    }
    if (level == 30)
    {
        levelUpLines.push_back("Palier niveau 30 : l'engagement du mariage et la quête de la Bague de Lien sont désormais débloqués !");
        if (getCanonicalJournalCategoryTotal("preferences_sociales") == 0)
        {
            grantTitle("Pas besoin d'équipe, j'ai mon inventaire");
        }
    }
    if (level == 50)
    {
        levelUpLines.push_back("Palier niveau 50 : une classe bonus est maintenant disponible à choisir dans le menu Attributs !");
        grantTitle("Double vocation");
    }
    if (level >= 100 && !DndSystem::hasLevel100BonusClass(*this))
    {
        DndSystem::maybeGrantLevel100BonusClass(*this, levelUpLines);
        grantTitle("Triple destinée");
    }

    MessageScreen::show(
        "NIVEAU SUPÉRIEUR",
        "player.level.up",
        levelUpLines,
        false
    );

    refreshLevelAndIdentitySkills();
}

void Player::displayStats() const
{
    std::vector<std::string> lines;
    lines.push_back("Nom : " + name);
    lines.push_back("Race : " + getRaceText());
    lines.push_back("Âge : " + std::to_string(characterAge) + " ans (" + getAgeBandText() + ")");
    lines.push_back("Présentation visuelle : " + visualPresentation + " | " + visualVariant);
    lines.push_back("Description visuelle : " + getAppearanceDescription());
    lines.push_back("Classe : " + type);
    lines.push_back("Titres équipés : " + getActiveTitleSummary());
    lines.push_back("Titres possédés : " + std::to_string(titles.size()));
    if (!titles.empty())
    {
        std::string titleLine = "Liste des titres : ";
        for (std::size_t i = 0; i < titles.size(); ++i)
        {
            if (i > 0) titleLine += ", ";
            const bool equipped = std::find(activeTitles.begin(), activeTitles.end(), titles[i]) != activeTitles.end();
            titleLine += titles[i] + (equipped ? std::string(" [équipé]") : std::string());
        }
        lines.push_back(titleLine);
    }
    lines.push_back("Niveau : " + std::to_string(level));
    lines.push_back("Date actuelle : " + formatWorldDateLine());
    lines.push_back("Moment actuel : " + formatWorldDayPartLine());

    int nextLevelExperience = Level::getExperienceRequiredForNextLevel(level);
    if (nextLevelExperience > 0)
    {
        lines.push_back("Expérience : " + std::to_string(experience) + "/" + std::to_string(nextLevelExperience));
    }
    else
    {
        lines.push_back("Expérience : niveau maximum");
    }

    lines.push_back("PV : " + std::to_string(hp) + "/" + std::to_string(maxHp));
    lines.push_back("Dégâts de base : " + std::to_string(minDamage) + " - " + std::to_string(maxDamage));
    lines.push_back("Critique de base : " + std::to_string(criticalDamage));

    if (alteredByCheats)
    {
        lines.push_back("");
        lines.push_back("Statut : Altéré");
        lines.push_back("Les souvenirs de ce personnage portent déjà une trace anormale.");
    }

    const std::vector<std::string> codeHistory = describeCheatAndProtocolHistory();
    if (!codeHistory.empty())
    {
        lines.push_back("");
        lines.push_back("Codes / protocoles utilisés :");
        lines.insert(lines.end(), codeHistory.begin(), codeHistory.end());
    }

    if (hasWorldGazePenalty())
    {
        lines.push_back("");
        lines.push_back("Effet temporaire : Regard du monde");
        lines.push_back("Les règles t'ont vu essayer de les contourner.");
        lines.push_back("Combats restants : " + std::to_string(worldGazeCombatsRemaining));
        lines.push_back("PV maximum retenus temporairement : " + std::to_string(worldGazeMaxHpPenalty));
    }

    if (bossEquipmentSealActive)
    {
        lines.push_back("");
        lines.push_back("Effet temporaire de boss : équipement scellé");
        if (!bossEquipmentSealReason.empty())
        {
            lines.push_back(bossEquipmentSealReason);
        }
    }

    if (zelefCorrosionPresent)
    {
        lines.push_back("");
        lines.push_back("Effet boss : Corrosion présente");
        lines.push_back("Zelef garde encore " + std::to_string(zelefMaxHpStolen) + " PV maximum quelque part dans son sang noir.");
    }

    if (grinkaBossTheftPresent)
    {
        lines.push_back("");
        lines.push_back("Effet boss : Volé par un boss");
        lines.push_back("Grinka possède encore quelque chose qui appartenait à ce personnage.");
    }

    if (!unlockedPassiveSkills.empty() || !unlockedActiveSkills.empty())
    {
        lines.push_back("");
        lines.push_back(
            "Compétences : "
            + std::to_string(unlockedPassiveSkills.size())
            + " passives, "
            + std::to_string(unlockedActiveSkills.size())
            + " actives"
        );
    }

    lines.push_back("");
    lines.push_back("Potions de soin : " + std::to_string(inventory.countConsumables(ConsumableType::Healing)));
    lines.push_back("Potions de rage : " + std::to_string(inventory.countConsumables(ConsumableType::Damage)));
    lines.push_back("Argent séparé : " + inventory.getWalletLine());
    lines.push_back("Argent total : " + inventory.getWalletTotalLine());
    lines.push_back("Créé le : " + createdAtText + " | V" + createdForVersion);
    lines.push_back("Dernière adaptation faite pour la V" + lastAdaptedVersion);

    PlayerUiSupport::showPlayerScreen("STATS JOUEUR", "player.stats", lines, false);
}


void Player::displayInventory() const
{
    inventory.display();
    displaySimpleEquipment();
}

void Player::displaySimpleEquipment() const
{
    std::vector<std::string> lines;

    if (hasEquippedWeapon())
    {
        Weapon weapon = getEquippedWeapon();
        std::string weaponLine = "Arme équipée : " + weapon.getName();

        if (!weapon.isIndestructible())
        {
            weaponLine += " (" + std::to_string(weapon.getDurability()) + "/" + std::to_string(weapon.getMaxDurability()) + ")";
        }

        if (weapon.isBroken())
        {
            weaponLine += " - Cassée";
        }

        lines.push_back(weaponLine);

        if (!weapon.isBroken() && !hasBossEquipmentSeal())
        {
            std::string affinityLabel = CombatClassSystem::getWeaponAffinityLabel(
                *this,
                weapon.getType(),
                weapon.getName()
            );

            if (!affinityLabel.empty())
            {
                lines.push_back("Affinité arme/classe : active, " + affinityLabel + ".");
            }
            else
            {
                lines.push_back("Affinité arme/classe : aucune maîtrise particulière avec cette arme.");
            }
        }
        else if (weapon.isBroken())
        {
            lines.push_back("Affinité arme/classe : inactive, l'arme est cassée.");
        }
        else if (hasBossEquipmentSeal())
        {
            lines.push_back("Affinité arme/classe : bloquée par le sceau de boss.");
        }
    }
    else
    {
        lines.push_back("Arme équipée : Aucune");
    }

    if (hasEquippedArmor())
    {
        Armor armor = getEquippedArmor();
        std::string armorLine = "Armure équipée : " + armor.getName();

        if (!armor.isIndestructible())
        {
            armorLine += " (" + std::to_string(armor.getDurability()) + "/" + std::to_string(armor.getMaxDurability()) + ")";
        }

        if (armor.isBroken())
        {
            armorLine += " - Cassée";
        }

        lines.push_back(armorLine);
    }
    else
    {
        lines.push_back("Armure équipée : Aucune");
    }

    lines.push_back("Argent séparé : " + inventory.getWalletLine());
    lines.push_back("Argent total : " + inventory.getWalletTotalLine());
    PlayerUiSupport::showPlayerScreen("ÉQUIPEMENT", "player.equipment.simple", lines, false);
}


void Player::displayDetailedEquipment() const
{
    std::vector<std::string> lines;

    lines.push_back("Arme équipée :");
    if (hasEquippedWeapon())
    {
        Weapon weapon = getEquippedWeapon();
        lines.push_back("Nom : " + weapon.getName());
        lines.push_back("Description : " + weapon.getDescription());
        lines.push_back(
            "Bonus dégâts : +"
            + std::to_string(weapon.getMinDamageBonus())
            + " à +"
            + std::to_string(weapon.getMaxDamageBonus())
        );
        lines.push_back("Bonus critique : +" + std::to_string(weapon.getCriticalBonus()));

        if (weapon.isIndestructible())
        {
            lines.push_back("Durabilité : Indestructible");
        }
        else
        {
            lines.push_back("Durabilité : " + std::to_string(weapon.getDurability()) + "/" + std::to_string(weapon.getMaxDurability()));
        }

        if (weapon.isBroken())
        {
            lines.push_back("État : Cassée, ses bonus ne s'appliquent plus.");
            lines.push_back("Affinité arme/classe : inactive, l'arme est cassée.");
        }
        else if (hasBossEquipmentSeal())
        {
            lines.push_back("État : utilisable, mais le sceau de boss bloque ses bonus.");
            lines.push_back("Affinité arme/classe : bloquée par le sceau de boss.");
        }
        else
        {
            lines.push_back("État : Utilisable");

            std::string affinityLabel = CombatClassSystem::getWeaponAffinityLabel(
                *this,
                weapon.getType(),
                weapon.getName()
            );

            if (!affinityLabel.empty())
            {
                lines.push_back("Affinité arme/classe : active, " + affinityLabel + ".");
                lines.push_back("Effet : très léger bonus de dégâts en combat.");
            }
            else
            {
                lines.push_back("Affinité arme/classe : aucune maîtrise particulière avec cette arme.");
            }
        }
    }
    else
    {
        lines.push_back("Aucune arme équipée.");
    }

    lines.push_back("");
    lines.push_back("Armure équipée :");
    if (hasEquippedArmor())
    {
        Armor armor = getEquippedArmor();
        lines.push_back("Nom : " + armor.getName());
        lines.push_back("Description : " + armor.getDescription());
        lines.push_back("Bonus PV max : +" + std::to_string(armor.getMaxHpBonus()));
        lines.push_back("Réduction dégâts : " + std::to_string(armor.getDamageReduction()));

        if (armor.isIndestructible())
        {
            lines.push_back("Durabilité : Indestructible");
        }
        else
        {
            lines.push_back("Durabilité : " + std::to_string(armor.getDurability()) + "/" + std::to_string(armor.getMaxDurability()));
        }

        if (armor.isBroken())
        {
            lines.push_back("État : Cassée, ses bonus ne s'appliquent plus.");
        }
        else
        {
            lines.push_back("État : Utilisable");
        }
    }
    else
    {
        lines.push_back("Aucune armure équipée.");
    }

    lines.push_back("");
    lines.push_back("Argent séparé : " + inventory.getWalletLine());
    lines.push_back("Argent total : " + inventory.getWalletTotalLine());
    PlayerUiSupport::showPlayerScreen("ÉQUIPEMENT DÉTAILLÉ", "player.equipment.detailed", lines, false);
}

const std::vector<PlayerLanguageKnowledge>& Player::getLanguageKnowledge() const
{
    return languageKnowledge;
}

int Player::getLanguageKnowledgeLevel(const std::string& languageId) const
{
    for (const PlayerLanguageKnowledge& knowledge : languageKnowledge)
    {
        if (knowledge.languageId == languageId) return knowledge.level;
    }
    return 0;
}

int Player::getLanguageStudyProgress(const std::string& languageId) const
{
    for (const PlayerLanguageKnowledge& knowledge : languageKnowledge)
    {
        if (knowledge.languageId == languageId) return knowledge.studyProgress;
    }
    return 0;
}

void Player::setLanguageKnowledgeLevel(const std::string& languageId, int level, bool nativeLanguage)
{
    if (languageId.empty()) return;
    level = std::max(0, std::min(level, 3));
    for (PlayerLanguageKnowledge& knowledge : languageKnowledge)
    {
        if (knowledge.languageId == languageId)
        {
            knowledge.level = std::max(knowledge.level, level);
            knowledge.nativeLanguage = knowledge.nativeLanguage || nativeLanguage;
            if (knowledge.level >= 3) knowledge.studyProgress = 100;
            return;
        }
    }
    PlayerLanguageKnowledge knowledge;
    knowledge.languageId = languageId;
    knowledge.level = level;
    knowledge.studyProgress = level >= 3 ? 100 : 0;
    knowledge.nativeLanguage = nativeLanguage;
    languageKnowledge.push_back(knowledge);
}

void Player::setLanguageStudyProgress(const std::string& languageId, int progress)
{
    if (languageId.empty()) return;
    progress = std::max(0, std::min(progress, 100));
    for (PlayerLanguageKnowledge& knowledge : languageKnowledge)
    {
        if (knowledge.languageId != languageId) continue;
        knowledge.studyProgress = progress;
        if (knowledge.studyProgress >= 100 && knowledge.level >= 2 && languageId != "anormal")
        {
            knowledge.level = 3;
        }
        return;
    }
    PlayerLanguageKnowledge knowledge;
    knowledge.languageId = languageId;
    knowledge.level = 0;
    knowledge.studyProgress = progress;
    knowledge.nativeLanguage = false;
    languageKnowledge.push_back(knowledge);
}

void Player::addLanguageStudyProgress(const std::string& languageId, int amount)
{
    if (amount <= 0) return;
    setLanguageStudyProgress(languageId, getLanguageStudyProgress(languageId) + amount);
}

void Player::setLoadedLanguageKnowledge(const std::vector<PlayerLanguageKnowledge>& loadedKnowledge)
{
    languageKnowledge.clear();
    for (PlayerLanguageKnowledge entry : loadedKnowledge)
    {
        if (entry.languageId.empty()) continue;
        entry.level = std::max(0, std::min(entry.level, 3));
        entry.studyProgress = std::max(0, std::min(entry.studyProgress, 100));
        if (entry.level >= 3) entry.studyProgress = 100;
        languageKnowledge.push_back(entry);
    }
    LanguageSystem::ensureStarterLanguages(*this);
}

void Player::applyPermanentClassEvolution(
    const std::string& evolvedClassName,
    int hpGain,
    int minDamageGain,
    int maxDamageGain,
    int critGain
)
{
    if (!evolvedClassName.empty())
    {
        type = evolvedClassName;
    }

    const int safeHpGain = std::max(0, hpGain);
    if (safeHpGain > 0)
    {
        maxHp += safeHpGain;
        if (hp > 0)
        {
            hp = std::min(maxHp, hp + safeHpGain);
        }
    }

    minDamage += std::max(0, minDamageGain);
    maxDamage += std::max(0, maxDamageGain);
    if (maxDamage < minDamage)
    {
        maxDamage = minDamage;
    }
    criticalDamage += std::max(0, critGain);

    refreshLevelAndIdentitySkills();
    refreshCareerSkillProgress();
}
