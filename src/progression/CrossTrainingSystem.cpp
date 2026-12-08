// EN: CrossTrainingSystem.cpp implements mana awakening for non-mages and persistent melee training for pure mages.
// FR: CrossTrainingSystem.cpp implémente l'éveil du mana pour les non-mages et l'entraînement corps-à-corps persistant pour les mages purs.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#include "progression/CrossTrainingSystem.hpp"

#include "core/TextUtils.hpp"
#include "economy/Money.hpp"
#include "entity/Player.hpp"
#include "progression/magic/MagicStudyRules.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
    int canonicalTotal(const Player& player, const std::string& category, const std::string& key)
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

    int canonicalLastDay(const Player& player, const std::string& category, const std::string& key)
    {
        int latest = -10000;
        for (const PlayerJournalRecord& record : player.getCanonicalJournalRecords())
        {
            if (record.category == category && record.key == key && record.count > 0)
            {
                latest = std::max(latest, record.lastDay);
            }
        }
        return latest;
    }
}

bool CrossTrainingSystem::isNaturallyMagicalClass(const Player& player)
{
    const std::string cls = TextUtils::toLowerUtf8(player.getType());
    return TextUtils::containsAny(cls, {
        "mage", "magicien", "sorc", "ensor", "arcan", "occult", "chronom", "démon", "demon",
        "nécro", "necro", "mancien", "run", "géom", "geom", "crist", "alchim", "joaill",
        "invoc", "clerc", "prêtre", "pretre", "paladin", "templier", "druide", "shaman",
        "chaman", "oracle", "mirag", "pyro", "cryo", "illusion", "conjur", "pactis", "barde"
    });
}

bool CrossTrainingSystem::isPureMageClass(const Player& player)
{
    const std::string cls = TextUtils::toLowerUtf8(player.getType());
    if (TextUtils::containsAny(cls, {"paladin", "templier", "lame", "chevalier", "guerrier", "moine", "chasseur", "rôdeur", "rodeur"}))
    {
        return false;
    }
    return TextUtils::containsAny(cls, {
        "mage", "magicien", "sorc", "ensor", "arcan", "occult", "chronom", "nécro", "necro",
        "pyromancien", "cryomancien", "aéromancien", "aeromancien", "illusionniste", "conjurateur",
        "invocateur", "oracle", "archimage", "runiste", "démoniste", "demoniste"
    });
}

bool CrossTrainingSystem::hasAwakenedMana(const Player& player)
{
    return canonicalTotal(player, "entrainement_croise", "eveil_mana") > 0;
}

bool CrossTrainingSystem::canCastTrueMagic(const Player& player)
{
    return isNaturallyMagicalClass(player) || hasAwakenedMana(player);
}

ManaAwakeningStatus CrossTrainingSystem::evaluateManaAwakening(const Player& player)
{
    ManaAwakeningStatus status;
    status.naturallyMagical = isNaturallyMagicalClass(player);
    status.awakened = hasAwakenedMana(player);

    if (status.naturallyMagical)
    {
        status.checklistLines.push_back("Ta classe possède déjà une affinité magique naturelle : aucun rituel d'éveil n'est requis.");
        return status;
    }
    if (status.awakened)
    {
        status.checklistLines.push_back("Éveil du mana déjà accompli : tu peux désormais étudier et canaliser la magie (+25 mana max).");
        return status;
    }

    const bool fieldOk = player.getLevel() >= 6 || player.getCanonicalJournalCategoryTotal("observations_combat") >= 2;
    const int knowledge = MagicStudyRules::magicKnowledgeScore(player);
    const bool studyOk = knowledge >= 2 || player.getAttributes().getIntelligence() >= 13;
    const int dust = player.getInventory().countMaterialById("arcane_dust");
    const int candles = player.getInventory().countMaterialById("sanctuary_candle");
    const bool componentsOk = dust >= 2 && candles >= 1;

    status.checklistLines.push_back(std::string(fieldOk ? "[OK] " : "[MANQUE] ")
        + "Jalon 1 — Expérience de terrain : niveau 6+ ou 2+ observations réelles de combat.");
    status.checklistLines.push_back(std::string(studyOk ? "[OK] " : "[MANQUE] ")
        + "Jalon 2 — Étude arcanique : connaissances magiques >= 2 (actuel : " + std::to_string(knowledge)
        + ") ou Intelligence >= 13.");
    status.checklistLines.push_back(std::string(componentsOk ? "[OK] " : "[MANQUE] ")
        + "Jalon 3 — Composants d'éveil : Poussière arcanique (" + std::to_string(dust) + "/2) + Cierge de veille ("
        + std::to_string(candles) + "/1).");

    status.readyToAwaken = fieldOk && studyOk && componentsOk;
    return status;
}

bool CrossTrainingSystem::performManaAwakeningRitual(Player& player, std::vector<std::string>& outLines)
{
    const ManaAwakeningStatus status = evaluateManaAwakening(player);
    if (status.naturallyMagical || status.awakened)
    {
        outLines.insert(outLines.end(), status.checklistLines.begin(), status.checklistLines.end());
        return false;
    }
    if (!status.readyToAwaken)
    {
        outLines.push_back("L'éveil du mana ne se donne pas gratuitement : tous les jalons doivent être prouvés.");
        outLines.insert(outLines.end(), status.checklistLines.begin(), status.checklistLines.end());
        return false;
    }

    if (!player.getInventory().removeMaterialQuantityById("arcane_dust", 2)
        || !player.getInventory().removeMaterialQuantityById("sanctuary_candle", 1))
    {
        outLines.push_back("Impossible de prélever les composants d'éveil.");
        return false;
    }

    player.recordCanonicalEvent("entrainement_croise", "eveil_mana", "Éveil du mana accompli pour un personnage non-mage", 1);
    player.recordHistoricalEvent(
        "mana_awakening",
        "eveil_mana",
        "Après étude et épreuve, le personnage a éveillé son mana intérieur (+25 mana max).",
        false
    );
    player.restoreMana(MANA_AWAKENING_BONUS_MAX_MANA);

    outLines.push_back("La poussière arcanique se dissout en un fil net au-dessus de la flamme du cierge.");
    outLines.push_back("Éveil du mana accompli : tu gagnes +" + std::to_string(MANA_AWAKENING_BONUS_MAX_MANA) + " mana maximum et l'accès réel aux grimoires et sorts.");
    return true;
}

int CrossTrainingSystem::meleeCrossTrainingSessions(const Player& player)
{
    return std::min(MELEE_TRAINING_SESSIONS_REQUIRED, canonicalTotal(player, "entrainement_croise", "melee_mage"));
}

bool CrossTrainingSystem::hasPureMageMeleeDisadvantage(const Player& player)
{
    return isPureMageClass(player) && meleeCrossTrainingSessions(player) < 3;
}

bool CrossTrainingSystem::hasCompletedMeleeCrossTraining(const Player& player)
{
    return meleeCrossTrainingSessions(player) >= MELEE_TRAINING_SESSIONS_REQUIRED;
}

MeleeCrossTrainingStatus CrossTrainingSystem::evaluateMeleeCrossTraining(const Player& player)
{
    MeleeCrossTrainingStatus status;
    status.pureMage = isPureMageClass(player);
    status.sessionsDone = meleeCrossTrainingSessions(player);
    status.completed = status.sessionsDone >= MELEE_TRAINING_SESSIONS_REQUIRED;

    if (!status.pureMage)
    {
        status.summaryLines.push_back("Ton profil possède déjà des bases martiales : aucun programme d'adaptation mage pur n'est nécessaire.");
        return status;
    }

    const int lastDay = canonicalLastDay(player, "entrainement_croise", "melee_mage");
    status.canTrainToday = !status.completed && (lastDay < 0 || player.getWorldDaysElapsed() > lastDay);

    status.summaryLines.push_back(
        "Programme martial pour mage pur : " + std::to_string(status.sessionsDone)
        + "/" + std::to_string(MELEE_TRAINING_SESSIONS_REQUIRED) + " séance(s) accomplie(s)."
    );
    if (status.sessionsDone < 3)
    {
        status.summaryLines.push_back("État actuel : Désavantage au corps-à-corps (levé à partir de 3 séances réelles).");
    }
    else if (!status.completed)
    {
        status.summaryLines.push_back("État actuel : Désavantage levé ! Encore " + std::to_string(MELEE_TRAINING_SESSIONS_REQUIRED - status.sessionsDone) + " séance(s) pour la maîtrise croisée complète.");
    }
    else
    {
        status.summaryLines.push_back("Programme terminé : ton corps tient proprement la mêlée (sans devenir un tank gratuit).");
    }
    return status;
}

bool CrossTrainingSystem::performMeleeCrossTrainingSession(Player& player, std::vector<std::string>& outLines)
{
    const MeleeCrossTrainingStatus status = evaluateMeleeCrossTraining(player);
    if (!status.pureMage || status.completed)
    {
        outLines.insert(outLines.end(), status.summaryLines.begin(), status.summaryLines.end());
        return false;
    }
    if (!status.canTrainToday)
    {
        outLines.push_back("Le maître d'armes t'arrête : une seule vraie séance de mêlée par jour pour que le corps assimile les appuis.");
        return false;
    }
    if (!player.getInventory().spendEconomyUnits(MELEE_TRAINING_SESSION_GOLD_COST))
    {
        outLines.push_back("Il faut " + Money::formatEconomyUnits(MELEE_TRAINING_SESSION_GOLD_COST) + " pour cette séance.");
        return false;
    }

    player.recordCanonicalEvent("entrainement_croise", "melee_mage", "Séance d'entraînement corps-à-corps pour mage pur", 1);
    const int done = meleeCrossTrainingSessions(player);
    outLines.push_back("Séance martiale terminée (" + std::to_string(done) + "/" + std::to_string(MELEE_TRAINING_SESSIONS_REQUIRED) + ").");
    if (done == 3)
    {
        outLines.push_back("Cap atteint : ton Désavantage naturel au corps-à-corps est désormais levé !");
    }
    else if (done >= MELEE_TRAINING_SESSIONS_REQUIRED)
    {
        player.recordHistoricalEvent(
            "melee_cross_training",
            "melee_mage",
            "Entraînement corps-à-corps complet accompli en tant que mage pur.",
            false
        );
        outLines.push_back("Maîtrise martiale croisée acquise : tes gestes de mêlée gagnent en tenue et en régularité.");
    }
    return true;
}
