// EN: Weapon techniques, heavy/quick attacks, AI class skills, and shared combat action helpers.
// FR: Techniques d'armes, attaques lourdes/rapides, compétences de classe de l'IA et helpers partagés des actions de combat.

#include "combat/CombatActions.hpp"
#include "combat/CombatActionsInternalSupport.hpp"

#include "class_system/ClassPowerPackSystem.hpp"
#include "combat/action/CombatAttack.hpp"
#include "combat/system/CombatClassSystem.hpp"
#include "combat/system/DamageSystem.hpp"
#include "combat/system/ElementalAffinitySystem.hpp"
#include "entity/Boss.hpp"
#include "entity/Monster.hpp"
#include "entity/Player.hpp"
#include "interface/menu/common/MessageScreen.hpp"
#include "progression/TechniqueProgressionRules.hpp"

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

namespace CombatActionsInternal
{
    void showCombatActionMessage(
        const std::string& title,
        const std::string& screenId,
        const std::vector<std::string>& lines,
        bool waitAndClear
    )
    {
        MessageScreen::show(title, screenId, lines, waitAndClear);
    }

    std::string normalizeCombatActionText(std::string value)
    {
        for (char& character : value)
        {
            character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
        }
        return value;
    }

    int applyStatusComboReactions(Entity& attacker, Entity& defender, std::vector<std::string>& notes)
    {
        int bonus = 0;

        if (defender.hasBurning() && defender.hasFrost())
        {
            defender.applyWeakening(2, 10);
            bonus += 2;
            notes.push_back("Réaction de statut : chaleur + givre créent un choc de vapeur qui gêne la cible.");
        }

        if (defender.hasPoison() && defender.hasBleeding())
        {
            defender.applyVulnerability(2, 9);
            bonus += 2;
            notes.push_back("Réaction de statut : poison + saignement rendent la blessure plus exploitable.");
        }

        if (defender.hasShock() && defender.hasVulnerability())
        {
            attacker.applyPrecisionBoost(2, 1);
            bonus += 1;
            notes.push_back("Réaction de statut : choc + vulnérabilité donnent une lecture plus propre du prochain geste.");
        }

        if (defender.hasWeakening() && defender.hasVulnerability())
        {
            bonus += 3;
            notes.push_back("Combo d'ouverture : cible affaiblie et vulnérable, la technique profite vraiment de la préparation.");
        }

        if (defender.hasFrost() && defender.hasShock())
        {
            defender.applyWeakening(1, 8);
            bonus += 1;
            notes.push_back("Réaction de contrôle : givre + choc cassent un peu le rythme adverse.");
        }

        return bonus;
    }
}

using namespace CombatActionsInternal;

void CombatActions::executeWeaponTechnique(
    Entity& attacker,
    Entity& defender,
    Random& random
)
{
    int bonus = 5;
    std::string techniqueName = "Technique improvisée";

    Player* player = dynamic_cast<Player*>(&attacker);
    std::string className = CombatClassSystem::normalizeClassText(attacker.getType());

    if (player != nullptr)
    {
        std::string blockedReason;
        if (!canUseWeaponTechnique(*player, blockedReason))
        {
            MessageScreen::show(
                "TECHNIQUE D'ARME BLOQUÉE",
                "combat.weapon_technique.broken_blocked",
                {
                    blockedReason,
                    "Répare ton arme, équipe-en une autre depuis l'inventaire ou combats à mains nues."
                },
                false
            );
            player->grantTitle("Ça coupe moins bien en deux morceaux");
            return;
        }
    }

    std::vector<std::string> techniqueNotes;

    if (player != nullptr && player->hasEquippedWeapon())
    {
        WeaponType weaponType = player->getEquippedWeapon().getType();

        if (weaponType == WeaponType::Dagger)
        {
            bonus = 7;
            techniqueName = "Entaille vive";
        }
        else if (weaponType == WeaponType::Spear)
        {
            bonus = 8;
            techniqueName = "Poussée de contrôle";
        }
        else if (weaponType == WeaponType::Bow)
        {
            bonus = 9;
            techniqueName = "Tir préparé";
        }
        else if (weaponType == WeaponType::Staff)
        {
            bonus = 8;
            techniqueName = "Canalisation prudente";
        }
        else if (weaponType == WeaponType::Axe || weaponType == WeaponType::Hammer)
        {
            bonus = 11;
            techniqueName = "Coup brise-garde";
        }
        else if (weaponType == WeaponType::Sword)
        {
            bonus = 7;
            techniqueName = "Coupe maîtrisée";
        }
        else if (weaponType == WeaponType::BareHands)
        {
            bonus = 3;
            techniqueName = "Frappe réflexe";
        }

        if (weaponType == WeaponType::Dagger && player->hasActiveSkill("chain_execution"))
        {
            bonus += 4;
            techniqueName += " / enchaînement appris";
            ElementalAffinitySystem::applyBleeding(defender, 1, 1 + std::max(1, player->getLevel() / 35));
            techniqueNotes.push_back("Le geste à la dague se prolonge en entaille courte.");
        }
        else if (weaponType == WeaponType::Staff && player->hasActiveSkill("cautious_channeling"))
        {
            bonus += 3;
            attacker.startDefensePosture(8, 4, "Canalisation prudente");
            techniqueName += " / canalisation stable";
            techniqueNotes.push_back("Le bâton canalise sans exposer complètement son porteur.");
        }
        else if (weaponType == WeaponType::BareHands && player->hasActiveSkill("reflex_counter"))
        {
            bonus += 2;
            attacker.startDefensePosture(10, 12, "Contre réflexe");
            techniqueName += " / contre prêt";
            techniqueNotes.push_back("Le corps garde assez d'élan pour répondre si l'ennemi rate.");
        }
        else if (weaponType == WeaponType::Axe && player->hasActiveSkill("splitting_blow"))
        {
            bonus += 5;
            ElementalAffinitySystem::applyBleeding(defender, 2, 2 + std::max(1, player->getLevel() / 30));
            techniqueName += " / frappe fendue";
            techniqueNotes.push_back("La hache ouvre une trajectoire large qui mord après l'impact.");
        }
        else if (weaponType == WeaponType::Hammer && player->hasActiveSkill("armor_crack"))
        {
            bonus += 5;
            ElementalAffinitySystem::applyShock(defender, 1);
            techniqueName += " / fracasse-garde";
            techniqueNotes.push_back("Le choc du marteau casse le rythme défensif adverse.");
        }

        if (weaponType == WeaponType::Sword && player->hasPassiveSkill("blade_discipline"))
        {
            bonus += 3;
            techniqueName += " / discipline de lame";
            techniqueNotes.push_back("La lame reste dans un axe propre : le coup perd moins de force.");
        }
        else if (weaponType == WeaponType::Spear && player->hasPassiveSkill("reach_control"))
        {
            bonus += 2;
            attacker.startDefensePosture(6, 5, "Contrôle d'allonge");
            techniqueName += " / allonge tenue";
            techniqueNotes.push_back("La lance garde une distance sûre après la poussée.");
        }
    }

    if (className.find("assassin") != std::string::npos || className.find("ombrelame") != std::string::npos)
    {
        bonus += 6;
        techniqueName += " / angle mort";
    }
    else if (className.find("lancier") != std::string::npos)
    {
        bonus += 4;
        techniqueName += " / distance royale";
    }
    else if (className.find("archer") != std::string::npos || className.find("rôdeur") != std::string::npos || className.find("rodeur") != std::string::npos || className.find("arbal") != std::string::npos || className.find("tireur") != std::string::npos)
    {
        bonus += 5;
        techniqueName += " / visée de classe";
    }
    else if (className.find("mage") != std::string::npos || className.find("sorcier") != std::string::npos || className.find("arcaniste") != std::string::npos)
    {
        bonus += 7;
        techniqueName += " / surcharge arcanique";
    }
    else if (className.find("gardien") != std::string::npos || className.find("tank") != std::string::npos || className.find("colosse") != std::string::npos)
    {
        bonus -= 2;
        techniqueName += " / garde lourde";
        attacker.startDefensePosture(20, 5, "Technique de garde lourde");
    }
    else if (className.find("clerc") != std::string::npos || className.find("prêtre") != std::string::npos || className.find("pretre") != std::string::npos || className.find("paladin") != std::string::npos)
    {
        bonus += 2;
        techniqueName += " / frappe protectrice";
    }
    else if (className.find("alchim") != std::string::npos || className.find("artific") != std::string::npos)
    {
        bonus += 4;
        techniqueName += " / dosage instable";
    }
    else if (className.find("nécro") != std::string::npos || className.find("necro") != std::string::npos)
    {
        bonus += 3;
        techniqueName += " / dette des morts";
    }
    else if (className.find("invoc") != std::string::npos || className.find("dresseur") != std::string::npos)
    {
        bonus += 1;
        techniqueName += " / ordre de soutien";
        attacker.startDefensePosture(8, 3, "Ordre de soutien");
    }
    else if (className.find("duelliste") != std::string::npos || className.find("moine") != std::string::npos)
    {
        bonus += 4;
        techniqueName += " / lecture du rythme";
    }

    techniqueNotes.insert(techniqueNotes.begin(), "La technique dépend de l'arme équipée et de la classe : certaines formations imposent naturellement leur propre rythme.");

    const int comboBonus = applyStatusComboReactions(attacker, defender, techniqueNotes);
    if (comboBonus > 0)
    {
        bonus += comboBonus;
    }

    if (className.find("assassin") != std::string::npos || className.find("ombrelame") != std::string::npos)
    {
        ElementalAffinitySystem::applyBleeding(defender, 1, 2 + std::max(1, attacker.getMaxDamage() / 18));
        techniqueNotes.push_back("L'angle mort prépare un petit saignement si la cible survit.");
    }
    else if (className.find("mage") != std::string::npos || className.find("sorcier") != std::string::npos || className.find("arcaniste") != std::string::npos)
    {
        int elementalRoll = random.between(1, 3);
        if (elementalRoll == 1)
        {
            ElementalAffinitySystem::applyBurning(defender, 1, 2 + std::max(1, attacker.getMaxDamage() / 20));
            techniqueNotes.push_back("La surcharge laisse une brûlure arcanique faible.");
        }
        else if (elementalRoll == 2)
        {
            ElementalAffinitySystem::applyFrost(defender, 2);
            techniqueNotes.push_back("La surcharge refroidit la cible et prépare un ralentissement.");
        }
        else
        {
            ElementalAffinitySystem::applyShock(defender, 2);
            techniqueNotes.push_back("La surcharge perturbe la cible avec une décharge instable.");
        }
    }
    else if (className.find("clerc") != std::string::npos || className.find("prêtre") != std::string::npos || className.find("pretre") != std::string::npos || className.find("paladin") != std::string::npos)
    {
        int selfHeal = std::max(2, attacker.getMaxHp() / 25);
        attacker.heal(selfHeal);
        techniqueNotes.push_back("La frappe protectrice rend " + std::to_string(selfHeal) + " PV au lanceur.");
    }
    else if (className.find("alchim") != std::string::npos || className.find("artific") != std::string::npos)
    {
        int effectRoll = random.between(1, 3);
        if (effectRoll == 1)
        {
            ElementalAffinitySystem::applyPoison(defender, 2, 2 + std::max(1, attacker.getMaxDamage() / 18));
            techniqueNotes.push_back("Le dosage instable accroche un poison faible.");
        }
        else if (effectRoll == 2)
        {
            ElementalAffinitySystem::applyShock(defender, 1);
            techniqueNotes.push_back("Le mécanisme bricolé produit une petite décharge.");
        }
        else
        {
            attacker.startDefensePosture(10, 4, "Couverture d'artificier");
            techniqueNotes.push_back("Le bricolage crée une petite couverture défensive.");
        }
    }
    else if (className.find("nécro") != std::string::npos || className.find("necro") != std::string::npos)
    {
        ElementalAffinitySystem::applyBleeding(defender, 2, 2 + std::max(1, attacker.getMaxDamage() / 20));
        techniqueNotes.push_back("La dette des morts laisse une trace sombre, proche d'un saignement.");
    }
    else if (className.find("duelliste") != std::string::npos || className.find("moine") != std::string::npos)
    {
        attacker.startDefensePosture(8, 10, "Lecture du rythme");
        techniqueNotes.push_back("Le rythme lu prépare une petite fenêtre de contre.");
    }
    else if (className.find("lancier") != std::string::npos)
    {
        attacker.startDefensePosture(12, 4, "Allonge de lancier");
        techniqueNotes.push_back("Le lancier garde l'ennemi à distance après sa technique.");
    }

    showCombatActionMessage(
        "TECHNIQUE D'ARME",
        "combat.weapon_technique",
        [&]() {
            std::vector<std::string> lines;
            lines.push_back(attacker.getName() + " utilise : " + techniqueName + ".");
            lines.insert(lines.end(), techniqueNotes.begin(), techniqueNotes.end());
            lines.push_back("Bonus de technique : " + std::to_string(bonus) + ".");
            return lines;
        }(),
        false
    );

    executeBoostedAttack(attacker, defender, random, bonus);
}

void CombatActions::executeHeavyAttack(
    Entity& attacker,
    Entity& defender,
    Random& random
)
{
    std::string className = CombatClassSystem::normalizeClassText(attacker.getType());
    int bonus = 10;

    if (className.find("berserker") != std::string::npos || className.find("barbare") != std::string::npos || className.find("briseur") != std::string::npos) bonus += 8;
    if (className.find("colosse") != std::string::npos || className.find("gardien") != std::string::npos) bonus += 4;
    if (className.find("assassin") != std::string::npos || className.find("archer") != std::string::npos) bonus -= 3;

    showCombatActionMessage(
        "ATTAQUE LOURDE",
        "combat.attack.heavy",
        {
            attacker.getName() + " prépare une attaque lourde.",
            "Le coup demande de l'engagement : les profils lourds et berserkers y trouvent plus facilement leur force.",
            "Bonus d'attaque : " + std::to_string(bonus) + "."
        },
        false
    );

    executeBoostedAttack(attacker, defender, random, bonus);
}

void CombatActions::executeQuickAttack(
    Entity& attacker,
    Entity& defender,
    Random& random
)
{
    std::string className = CombatClassSystem::normalizeClassText(attacker.getType());
    int bonus = -3;
    int chainChance = 55;

    if (className.find("assassin") != std::string::npos || className.find("duelliste") != std::string::npos || className.find("moine") != std::string::npos)
    {
        bonus += 3;
        chainChance += 20;
    }

    Player* trainedPlayer = dynamic_cast<Player*>(&attacker);
    if (trainedPlayer != nullptr && trainedPlayer->hasPassiveSkill("footwork_drill"))
    {
        bonus += 1;
        chainChance += 8;
        attacker.startDefensePosture(5, 5, "Duel d'appuis");
    }
    if (className.find("colosse") != std::string::npos || className.find("tank") != std::string::npos || className.find("briseur") != std::string::npos)
    {
        bonus -= 3;
        chainChance -= 18;
    }

    showCombatActionMessage(
        "ATTAQUE RAPIDE",
        "combat.attack.quick",
        {
            attacker.getName() + " tente une attaque rapide.",
            "Les classes agiles enchaînent plus naturellement, les classes lourdes moins.",
            "Chance d'enchaînement : " + std::to_string(chainChance) + "%.",
            "Bonus d'attaque : " + std::to_string(bonus) + "."
        },
        false
    );

    executeBoostedAttack(attacker, defender, random, bonus);

    if (!defender.isDead() && random.between(1, 100) <= chainChance)
    {
        showCombatActionMessage(
            "ENCHAÎNEMENT RAPIDE",
            "combat.attack.quick.chain",
            {"L'ouverture reste présente : second geste rapide !"},
            false
        );
        executeBoostedAttack(attacker, defender, random, -5);
    }
}



bool CombatActions::executeAIClassSkill(
    Entity& attacker,
    Entity& defender,
    Random& random
)
{
    if (!attacker.isClassSkillReady())
    {
        return false;
    }

    std::string className = CombatClassSystem::normalizeClassText(attacker.getType());
    Player* player = dynamic_cast<Player*>(&attacker);
    Monster* monster = dynamic_cast<Monster*>(&attacker);
    Boss* boss = dynamic_cast<Boss*>(&attacker);

    int level = 1;
    if (player != nullptr)
    {
        level = player->getLevel();
    }
    else if (monster != nullptr)
    {
        level = monster->getLevel();
    }
    else if (boss != nullptr)
    {
        level = 12;
    }
    else
    {
        level = std::max(1, (attacker.getMaxDamage() + attacker.getCriticalDamage()) / 12);
    }

    std::string profile = normalizeCombatActionText(attacker.getName() + " " + attacker.getType());

    auto hasAny = [&](std::initializer_list<const char*> terms) {
        for (const char* term : terms)
        {
            if (className.find(term) != std::string::npos) return true;
        }
        return false;
    };

    auto finishAIClassSkill = [&](int cooldown) {
        attacker.startClassSkillCooldown(cooldown);
        showCombatActionMessage(
            "RÉCUPÉRATION IA",
            "combat.ai.class_skill.cooldown",
            {
                attacker.getName() + " reprend son souffle après cette technique.",
                "Récupération restante : " + std::to_string(cooldown) + " tour(s)."
            },
            false
        );
    };

    auto advancedProfile = [&]() {
        return profile.find("elite") != std::string::npos
            || profile.find("élite") != std::string::npos
            || profile.find("veteran") != std::string::npos
            || profile.find("vétéran") != std::string::npos
            || profile.find("chef") != std::string::npos
            || profile.find("champion") != std::string::npos
            || profile.find("oracle") != std::string::npos
            || profile.find("ancien") != std::string::npos
            || profile.find("hazak") != std::string::npos
            || profile.find("skuro") != std::string::npos
            || profile.find("kanade") != std::string::npos
            || profile.find("aoi") != std::string::npos
            || profile.find("sanctus") != std::string::npos
            || profile.find("fail") != std::string::npos
            || profile.find("hestia") != std::string::npos
            || profile.find("fire flight") != std::string::npos
            || profile.find("louis") != std::string::npos
            || profile.find("mattzelda") != std::string::npos
            || profile.find("trexof") != std::string::npos
            || profile.find("henrique") != std::string::npos;
    };

    bool knowsAdvancedMove = advancedProfile();

    if (hasAny({"voleur", "roublard", "brigand"}))
    {
        if (level >= 10 && knowsAdvancedMove && random.between(1, 100) <= 42)
        {
            showCombatActionMessage("TECHNIQUE IA", "combat.ai.class_skill.thief.pocket", {attacker.getName() + " frappe les attaches et le rythme plutôt que de chercher seulement les dégâts.", "Effet : affaiblissement, vulnérabilité et saignement léger."}, false);
            defender.applyWeakening(3, 11 + level / 12);
            defender.applyVulnerability(2, 9 + level / 16);
            ElementalAffinitySystem::applyBleeding(defender, 2, 2 + level / 20);
            executeBoostedAttack(attacker, defender, random, 3 + level / 24);
            finishAIClassSkill(5);
            return true;
        }

        if (level >= 7 && random.between(1, 100) <= (knowsAdvancedMove ? 44 : 28))
        {
            showCombatActionMessage("TECHNIQUE IA", "combat.ai.class_skill.thief.powder", {attacker.getName() + " jette une poudre courte pour brouiller la lecture du tour.", "Effet : posture défensive et affaiblissement."}, false);
            attacker.startDefensePosture(16, 14, "Poudre d'échappée");
            defender.applyWeakening(2, 9 + level / 14);
            if (random.between(1, 100) <= 40) ElementalAffinitySystem::applyPoison(defender, 2, 2 + level / 26);
            executeBoostedAttack(attacker, defender, random, 1 + level / 32);
            finishAIClassSkill(4);
            return true;
        }

        showCombatActionMessage("TECHNIQUE IA", "combat.ai.class_skill.thief.opportunist", {attacker.getName() + " vise une petite ouverture au lieu d'une grosse frappe.", "Effet : vulnérabilité courte."}, false);
        defender.applyVulnerability(2, 8 + level / 14);
        if (random.between(1, 100) <= 35) ElementalAffinitySystem::applyBleeding(defender, 1, 2 + level / 26);
        executeBoostedAttack(attacker, defender, random, 2 + level / 26);
        finishAIClassSkill(3);
        return true;
    }

    if (hasAny({"assassin", "ombrelame", "lanceur de dagues"}))
    {
        if (level >= 8 && knowsAdvancedMove && random.between(1, 100) <= 55)
        {
            showCombatActionMessage("TECHNIQUE IA", "combat.ai.class_skill.assassin.advanced", {attacker.getName() + " s'abaisse dans un angle mort et laisse une blessure plus longue.", "Effets : posture défensive et saignement prolongé."}, false);
            attacker.startDefensePosture(12, 14, "Disparition basse");
            ElementalAffinitySystem::applyBleeding(defender, 4, 3 + std::max(1, level / 16));
            executeBoostedAttack(attacker, defender, random, 4 + level / 20);
            finishAIClassSkill(4);
        }
        else
        {
            showCombatActionMessage("TECHNIQUE IA", "combat.ai.class_skill.assassin.basic", {attacker.getName() + " disparaît brièvement de l'angle de vision.", "Effet : saignement préparé avant l'attaque."}, false);
            ElementalAffinitySystem::applyBleeding(defender, 3, 2 + std::max(1, level / 18));
            executeBoostedAttack(attacker, defender, random, 2 + level / 22);
            finishAIClassSkill(3);
        }
        return true;
    }

    if (hasAny({"gardien", "tank", "colosse"}))
    {
        if (level >= 8 && knowsAdvancedMove && random.between(1, 100) <= 50)
        {
            showCombatActionMessage("TECHNIQUE IA", "combat.ai.class_skill.defense.advanced", {attacker.getName() + " s'ancre au sol et transforme sa défense en mur vivant.", "Effet : posture défensive majeure."}, false);
            attacker.startDefensePosture(32, 10, "Ancrage total");
            executeBoostedAttack(attacker, defender, random, -5);
            finishAIClassSkill(4);
        }
        else
        {
            showCombatActionMessage("TECHNIQUE IA", "combat.ai.class_skill.defense.basic", {attacker.getName() + " impose sa présence et verrouille sa posture.", "Effet : défense et menace renforcées."}, false);
            attacker.startDefensePosture(20, 6, "Rempart instinctif");
            executeBoostedAttack(attacker, defender, random, -2);
            finishAIClassSkill(3);
        }
        return true;
    }

    if (hasAny({"clerc", "prêtre", "pretre", "paladin"}))
    {
        int heal = std::max(4, attacker.getMaxHp() / 14 + level / 6);
        if (level >= 7 && knowsAdvancedMove && random.between(1, 100) <= 45)
        {
            int cured = 0;
            if (attacker.cureBurning()) cured++;
            if (attacker.curePoison()) cured++;
            if (attacker.cureFrost()) cured++;
            if (attacker.cureShock()) cured++;
            if (attacker.cureBleeding()) cured++;
            if (attacker.cureWeakening()) cured++;
            if (attacker.cureVulnerability()) cured++;
            attacker.heal(heal + level / 4);
            attacker.startDefensePosture(12, 4, "Prière purificatrice");
            showCombatActionMessage("TECHNIQUE IA", "combat.ai.class_skill.sacred.purify", {attacker.getName() + " purifie " + std::to_string(cured) + " effet(s).", "Soin reçu : " + std::to_string(heal + level / 4) + " PV."}, false);
            finishAIClassSkill(5);
        }
        else
        {
            showCombatActionMessage("TECHNIQUE IA", "combat.ai.class_skill.sacred.oath", {attacker.getName() + " murmure un serment et tient la ligne.", "Effet : soin personnel et garde discrète."}, false);
            attacker.heal(heal);
            attacker.startDefensePosture(10, 3, "Serment discret");
            showCombatActionMessage("SOIN IA", "combat.ai.class_skill.sacred.heal", {attacker.getName() + " récupère " + std::to_string(heal) + " PV."}, false);
            finishAIClassSkill(4);
        }
        return true;
    }

    if (hasAny({"mage", "magicien", "ensorceleur", "sorcier", "arcaniste", "pyromancien", "cryomancien", "occultiste", "invocateur", "nécromancien", "necromancien", "pactisant", "clerc", "prêtre", "pretre", "paladin", "druide", "shaman", "templier", "mage-lame", "chevalier runique"}))
    {
        int hpPercent = attacker.getMaxHp() > 0 ? attacker.getHp() * 100 / attacker.getMaxHp() : 100;
        if (level >= 9 && hpPercent <= 45 && knowsAdvancedMove && random.between(1, 100) <= 30)
        {
            showCombatActionMessage("TECHNIQUE IA", "combat.ai.class_skill.arcane.suture", {attacker.getName() + " recoud une blessure avec un fil de mana tremblant.", "Effet : régénération et garde légère."}, false);
            attacker.applyRegeneration(3, std::max(4, attacker.getMaxHp() / 22 + level / 10));
            attacker.startDefensePosture(6, 2, "Suture de mana");
            finishAIClassSkill(5);
            return true;
        }

        if (level >= 8 && hpPercent <= 55 && random.between(1, 100) <= (knowsAdvancedMove ? 48 : 28))
        {
            showCombatActionMessage("TECHNIQUE IA", "combat.ai.class_skill.arcane.ward", {attacker.getName() + " referme un voile élémentaire autour de son corps.", "Effet : résistance élémentaire temporaire."}, false);
            attacker.applyElementalWard(3, 16 + level / 10);
            attacker.startDefensePosture(8, 3, "Voile élémentaire");
            finishAIClassSkill(4);
            return true;
        }

        if (level >= 11 && knowsAdvancedMove && random.between(1, 100) <= 34)
        {
            showCombatActionMessage("TECHNIQUE IA", "combat.ai.class_skill.arcane.rift", {attacker.getName() + " ouvre une faille magique au lieu de chercher le coup direct.", "Effet : vulnérabilité et altération élémentaire."}, false);
            defender.applyVulnerability(3, 15 + level / 12);
            int element = random.between(1, 3);
            if (element == 1) ElementalAffinitySystem::applyBurning(defender, 3, 3 + level / 20);
            else if (element == 2) ElementalAffinitySystem::applyFrost(defender, 3);
            else ElementalAffinitySystem::applyShock(defender, 2);
            executeBoostedAttack(attacker, defender, random, 3 + level / 26);
            finishAIClassSkill(5);
            return true;
        }

        if (level >= 6 && random.between(1, 100) <= (knowsAdvancedMove ? 38 : 24))
        {
            showCombatActionMessage("TECHNIQUE IA", "combat.ai.class_skill.arcane.binding", {attacker.getName() + " serre la trame magique autour du souffle adverse.", "Effet : affaiblissement et perturbation."}, false);
            defender.applyWeakening(3, 12 + level / 10);
            if (random.between(1, 100) <= 50) ElementalAffinitySystem::applyShock(defender, 1);
            else ElementalAffinitySystem::applyFrost(defender, 1);
            executeBoostedAttack(attacker, defender, random, 2 + level / 30);
            finishAIClassSkill(4);
            return true;
        }

        showCombatActionMessage("TECHNIQUE IA", "combat.ai.class_skill.arcane.mark", {attacker.getName() + " condense une marque élémentaire.", "Effet : altération élémentaire appliquée avant l'attaque."}, false);
        int element = random.between(1, 4);
        if (element == 1) ElementalAffinitySystem::applyBurning(defender, 3, 2 + level / 22);
        else if (element == 2) ElementalAffinitySystem::applyFrost(defender, 3);
        else if (element == 3) ElementalAffinitySystem::applyShock(defender, 2);
        else ElementalAffinitySystem::applyPoison(defender, 3, 2 + level / 24);
        if (level >= 9 && knowsAdvancedMove && random.between(1, 100) <= 45)
        {
            int secondElement = random.between(1, 3);
            if (secondElement == 1) ElementalAffinitySystem::applyBurning(defender, 2, 2 + level / 24);
            else if (secondElement == 2) ElementalAffinitySystem::applyShock(defender, 1);
            else ElementalAffinitySystem::applyFrost(defender, 2);
            executeBoostedAttack(attacker, defender, random, 4 + level / 24);
            finishAIClassSkill(5);
        }
        else
        {
            executeBoostedAttack(attacker, defender, random, 1 + level / 32);
            finishAIClassSkill(3);
        }
        return true;
    }

    if (hasAny({"archer", "rôdeur", "rodeur", "tireur"}))
    {
        if (level >= 8 && knowsAdvancedMove && random.between(1, 100) <= 45)
        {
            showCombatActionMessage("TECHNIQUE IA", "combat.ai.class_skill.ranged.stop", {attacker.getName() + " vise l'élan adverse et cherche à clouer le rythme.", "Effet : ralentissement et saignement."}, false);
            ElementalAffinitySystem::applyFrost(defender, 2);
            ElementalAffinitySystem::applyBleeding(defender, 2, 2 + level / 20);
            executeBoostedAttack(attacker, defender, random, 5 + level / 18);
            finishAIClassSkill(4);
        }
        else
        {
            showCombatActionMessage("TECHNIQUE IA", "combat.ai.class_skill.ranged.cover", {attacker.getName() + " choisit un tir de contrôle plutôt qu'un tir gratuit.", "Effet : contrôle léger avant l'impact."}, false);
            ElementalAffinitySystem::applyFrost(defender, 1);
            executeBoostedAttack(attacker, defender, random, 3 + level / 20);
            finishAIClassSkill(3);
        }
        return true;
    }

    if (hasAny({"berserker", "barbare", "briseur"}))
    {
        int recoil = std::max(1, attacker.getMaxHp() / 45);
        showCombatActionMessage("TECHNIQUE IA", "combat.ai.class_skill.brutal.rage", {attacker.getName() + " laisse la rage guider le prochain impact.", "Effet : contrecoup personnel avant l'attaque."}, false);
        attacker.takeDamage(recoil);
        if (level >= 8 && knowsAdvancedMove && random.between(1, 100) <= 50)
        {
            ElementalAffinitySystem::applyBleeding(defender, 2, 2 + level / 18);
            executeBoostedAttack(attacker, defender, random, 8 + level / 12);
            finishAIClassSkill(4);
        }
        else
        {
            executeBoostedAttack(attacker, defender, random, 5 + level / 14);
            finishAIClassSkill(3);
        }
        return true;
    }

    if (hasAny({"alchim", "artific", "bricoleur"}))
    {
        showCombatActionMessage("TECHNIQUE IA", "combat.ai.class_skill.experimental.mix", {attacker.getName() + " libère un mélange préparé à la va-vite.", "Effet : résultat instable selon la fiole."}, false);
        int roll = random.between(1, 4);
        if (roll == 1) ElementalAffinitySystem::applyPoison(defender, 3, 2 + level / 22);
        else if (roll == 2) ElementalAffinitySystem::applyBurning(defender, 2, 2 + level / 24);
        else if (roll == 3) ElementalAffinitySystem::applyShock(defender, 2);
        else attacker.startDefensePosture(12, 5, "Écran expérimental");
        if (level >= 9 && knowsAdvancedMove && random.between(1, 100) <= 35)
        {
            showCombatActionMessage("POUDRE IA", "combat.ai.class_skill.experimental.powder", {"Une poudre fine trouve les fissures de la défense adverse.", "Effet : vulnérabilité temporaire."}, false);
            defender.applyVulnerability(3, 13 + level / 14);
            executeBoostedAttack(attacker, defender, random, 3 + level / 24);
            finishAIClassSkill(5);
        }
        else if (level >= 8 && knowsAdvancedMove && random.between(1, 100) <= 45)
        {
            attacker.startDefensePosture(10, 4, "Fiole tactique");
            executeBoostedAttack(attacker, defender, random, 4 + level / 24);
            finishAIClassSkill(4);
        }
        else
        {
            executeBoostedAttack(attacker, defender, random, 2 + level / 28);
            finishAIClassSkill(3);
        }
        return true;
    }

    if (hasAny({"invoc", "dresseur", "nécro", "necro"}))
    {
        if (level >= 8 && knowsAdvancedMove && random.between(1, 100) <= 45)
        {
            showCombatActionMessage("TECHNIQUE IA", "combat.ai.class_skill.call.link", {attacker.getName() + " renforce un lien invisible avant de donner l'ordre.", "Effet : pression de meute et garde."}, false);
            ElementalAffinitySystem::applyFrost(defender, 2);
            ElementalAffinitySystem::applyBleeding(defender, 2, 2 + level / 22);
            attacker.startDefensePosture(12, 5, "Lien de meute");
            executeBoostedAttack(attacker, defender, random, 4 + level / 22);
            finishAIClassSkill(4);
        }
        else
        {
            showCombatActionMessage("TECHNIQUE IA", "combat.ai.class_skill.call.order", {attacker.getName() + " donne un ordre à quelque chose que l'on distingue à peine.", "Effet : froid spectral et garde."}, false);
            ElementalAffinitySystem::applyFrost(defender, 2);
            attacker.startDefensePosture(8, 3, "Ordre spectral");
            executeBoostedAttack(attacker, defender, random, 2 + level / 24);
            finishAIClassSkill(3);
        }
        return true;
    }

    const ClassArchetype aiArchetype = ClassPowerPackSystem::resolveArchetype(attacker.getType());
    if (aiArchetype == ClassArchetype::SpellbladeHybrid)
    {
        showCombatActionMessage("TECHNIQUE IA", "combat.ai.class_skill.spellblade", {attacker.getName() + " infuse son arme d'une résonance élémentaire.", "Effet : vulnérabilité et frappe hybride."}, false);
        defender.applyVulnerability(2, 10 + level / 14);
        executeBoostedAttack(attacker, defender, random, 4 + level / 20);
        finishAIClassSkill(3);
        return true;
    }

    if (aiArchetype == ClassArchetype::AgileDuelist)
    {
        showCombatActionMessage("TECHNIQUE IA", "combat.ai.class_skill.duelist", {attacker.getName() + " place une feinte rapide et se prépare au contre.", "Effet : vulnérabilité courte et posture de contre."}, false);
        defender.applyVulnerability(2, 9 + level / 15);
        attacker.startDefensePosture(12, 16, "Feinte de tempo");
        executeBoostedAttack(attacker, defender, random, 3 + level / 22);
        finishAIClassSkill(3);
        return true;
    }

    if (aiArchetype == ClassArchetype::FieldTacticianSupport)
    {
        const int heal = std::max(5, attacker.getMaxHp() / 12 + level / 6);
        showCombatActionMessage("TECHNIQUE IA", "combat.ai.class_skill.tactician", {attacker.getName() + " temporise l'échange et soigne ses blessures.", "Effet : soin personnel et affaiblissement."}, false);
        attacker.heal(heal);
        defender.applyWeakening(2, 9 + level / 15);
        finishAIClassSkill(3);
        return true;
    }

    if (aiArchetype == ClassArchetype::MartialVanguard || aiArchetype == ClassArchetype::GuildArtisan)
    {
        showCombatActionMessage("TECHNIQUE IA", "combat.ai.class_skill.vanguard", {attacker.getName() + " lance une frappe disciplinée puis referme sa garde.", "Effet : frappe renforcée et posture défensive."}, false);
        attacker.startDefensePosture(14, 10, "Frappe de discipline");
        executeBoostedAttack(attacker, defender, random, 3 + level / 22);
        finishAIClassSkill(3);
        return true;
    }

    return false;
}

