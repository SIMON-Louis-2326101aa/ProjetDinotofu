// EN: AdaptiveBossLearningSystem.cpp implements non-omniscient habit adaptation and psychological combat stances.
// FR: AdaptiveBossLearningSystem.cpp implémente l'adaptation non-omnisciente aux habitudes observées et les postures psychologiques de combat.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#include "combat/ai/AdaptiveBossLearningSystem.hpp"

#include "entity/Entity.hpp"
#include "entity/Player.hpp"
#include "progression/DndSystem.hpp"

#include <algorithm>
#include <string>

std::string AdaptiveBossLearningSystem::observePlayerAction(
    ObservedCombatMemory& memory,
    const std::string& observerName,
    ObservedPlayerHabit habit
)
{
    memory.learnedAcBonusThisTurn = 0;
    memory.counterAdvantageNextAttack = false;

    switch (habit)
    {
        case ObservedPlayerHabit::HealingPotion:
            ++memory.healingPotionsSeen;
            if (memory.healingPotionsSeen >= 2)
            {
                memory.counterAdvantageNextAttack = true;
                return "Adaptation observée : " + observerName
                    + " a repéré ton réflexe de potion et resserre son tempo pour punir la prochaine ouverture.";
            }
            return "";

        case ObservedPlayerHabit::DefensePosture:
            ++memory.defensesSeen;
            if (memory.defensesSeen >= 2)
            {
                memory.counterAdvantageNextAttack = true;
                return "Adaptation observée : " + observerName
                    + " lit maintenant ta garde répétée et cherche un angle pour la casser.";
            }
            return "";

        case ObservedPlayerHabit::DirectMeleeStrike:
            ++memory.directMeleeSeen;
            if (memory.directMeleeSeen >= 3)
            {
                memory.learnedAcBonusThisTurn = 2;
                return "Adaptation observée : " + observerName
                    + " anticipe tes frappes frontales répétées et ferme davantage sa garde (varie avec magie, entrave ou alliés).";
            }
            return "";

        case ObservedPlayerHabit::MagicCast:
            ++memory.magicCastsSeen;
            if (memory.magicCastsSeen >= 3)
            {
                memory.learnedAcBonusThisTurn = 1;
                return "Adaptation observée : " + observerName
                    + " reconnaît le rythme de tes incantations et brise sa ligne pour perturber ta visée.";
            }
            return "";

        case ObservedPlayerHabit::EscapeAttempt:
            ++memory.escapeAttemptsSeen;
            if (memory.escapeAttemptsSeen >= 2)
            {
                memory.counterAdvantageNextAttack = true;
                return "Adaptation observée : " + observerName
                    + " anticipe ton décrochage et coupe l'issue la plus évidente.";
            }
            return "";
    }

    return "";
}

PsychologicalCombatAssessment AdaptiveBossLearningSystem::assessEnemyPsychology(
    const Player& player,
    const Entity& enemy,
    int aliveAlliesCount,
    bool isBoss
)
{
    PsychologicalCombatAssessment assessment;
    if (enemy.getMaxHp() <= 0 || enemy.isDead())
    {
        return assessment;
    }

    const int enemyHpPct = (enemy.getHp() * 100) / std::max(1, enemy.getMaxHp());
    int pressureScore = DndSystem::charismaPressureBonus(player);
    pressureScore += std::min(3, std::max(0, aliveAlliesCount));
    if (player.hasPassiveSkill("church_oath_king")) pressureScore += 2;
    if (player.hasPassiveSkill("church_oath_bonds") && aliveAlliesCount > 0) pressureScore += 2;
    if (player.hasPassiveSkill("church_oath_silence")) pressureScore += 1;

    if (enemyHpPct <= 25)
    {
        if (!isBoss && pressureScore >= 4)
        {
            assessment.stance = PsychologicalStance::OpenToNegotiation;
            assessment.enemyHasDisadvantage = true;
            assessment.enemyAcDelta = -1;
            assessment.rpLine = "Pression morale : " + enemy.getName()
                + " recule d'un pas, la garde hésitante — une négociation ou une reddition devient crédible.";
            return assessment;
        }

        // Cornered enemy lashes out desperately: stronger hit, but leaves its guard open (-2 AC).
        assessment.stance = PsychologicalStance::Desperate;
        assessment.enemyDesperateDamageBoost = true;
        assessment.enemyAcDelta = -2;
        assessment.rpLine = "Attaque désespérée : acculé, " + enemy.getName()
            + " jette ses dernières forces dans l'assaut mais ouvre sa garde.";
        return assessment;
    }

    if (enemyHpPct <= 50 && pressureScore >= 5)
    {
        assessment.stance = PsychologicalStance::Hesitant;
        assessment.enemyHasDisadvantage = true;
        assessment.rpLine = "Hésitation : la présence et la tenue de ton groupe font douter "
            + enemy.getName() + " (posture moins sûre).";
        return assessment;
    }

    return assessment;
}
