// EN: LegacyAndScarSystem.cpp implements anti-farm combat scars/trauma, Mortal/Lethal legacy claims, and the earned Lethal Survival Blessing vigil.
// FR: LegacyAndScarSystem.cpp implémente les cicatrices/traumatismes anti-farm, l'héritage en Mortel/Léthal et la veille méritée de la Bénédiction de survie léthale.
// English: This file belongs to Dinotofu. Code identifiers are written in English; player-facing text can stay in French.
// Français : Ce fichier appartient à Dinotofu. Les identifiants du code sont en anglais ; les textes affichés au joueur peuvent rester en français.

#include "progression/death/LegacyAndScarSystem.hpp"

#include "core/CanonicalJournalUtils.hpp"
#include "economy/Money.hpp"
#include "entity/Player.hpp"
#include "item/material/Material.hpp"
#include "item/material/MaterialCatalog.hpp"
#include "progression/DifficultyRules.hpp"
#include "progression/OathSystem.hpp"
#include "progression/blessing/Blessing.hpp"
#include "world/rumor/WorldRumorSystem.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
    bool isTraumaHealed(const Player& player, const std::string& traumaId)
    {
        return CanonicalJournalUtils::recordCount(player, "traumatismes_apaises", traumaId) > 0;
    }

    int traumaTherapySessionsDone(const Player& player, const std::string& traumaId)
    {
        return std::max(0, CanonicalJournalUtils::recordCount(player, "suivi_traumatisme", traumaId));
    }

    int traumaTherapyLastDay(const Player& player, const std::string& traumaId)
    {
        return CanonicalJournalUtils::recordLastDay(player, "suivi_traumatisme", traumaId, -10000);
    }

    bool hasCanonicalScarKey(const Player& player, const std::string& scarId)
    {
        if (scarId == "trauma_ambush_dread" && isTraumaHealed(player, scarId))
        {
            return false;
        }
        for (const PlayerJournalRecord& record : player.getCanonicalJournalRecords())
        {
            if ((record.category == "cicatrices" || record.category == "traumatismes")
                && record.key == scarId
                && record.count > 0)
            {
                return true;
            }
        }
        return false;
    }

    int lastRecordedScarDay(const Player& player)
    {
        int latest = -10000;
        for (const PlayerJournalRecord& record : player.getCanonicalJournalRecords())
        {
            if ((record.category == "cicatrices" || record.category == "traumatismes") && record.count > 0)
            {
                latest = std::max(latest, record.lastDay);
            }
        }
        return latest;
    }

    int defeatedBossCount(const Player& player)
    {
        int count = 0;
        for (int bossId = 1; bossId <= 25; ++bossId)
        {
            if (player.isBossDefeated(bossId))
            {
                ++count;
            }
        }
        return count;
    }
}

const std::vector<ScarDefinition>& LegacyAndScarSystem::allScars()
{
    static const std::vector<ScarDefinition> catalog = {
        {
            "scar_lethal_threshold",
            "Marque du seuil",
            "Cicatrice profonde",
            "Sous 35% PV : -3% dégâts reçus (tenue de survie apprise au bord du gouffre).",
            "-3% chance de fuite (le corps se fige une fraction de seconde face à la mort)."
        },
        {
            "scar_boss_fracture",
            "Fêlure de géant",
            "Cicatrice de boss",
            "-3% dégâts sur les impacts lourds (>= 30 brut).",
            "-3% efficacité des potions de soin (tissus marqués par un choc massif)."
        },
        {
            "scar_blade_seam",
            "Entaille mal refermée",
            "Cicatrice de combat",
            "Sous 50% PV : -2% dégâts physiques reçus (garde instinctive).",
            "+2% dégâts magiques reçus (cicatrice sensible aux chocs arcaniques)."
        },
        {
            "trauma_ambush_dread",
            "Méfiance d'embuscade",
            "Traumatisme",
            "+4% chance de fuite (réflexe permanent de repérer une sortie).",
            "+2% dégâts physiques reçus (tension musculaire constante)."
        },
        {
            "scar_oath_ash",
            "Brûlure de veille",
            "Cicatrice rituelle",
            "-3% dégâts magiques reçus (habitude de contenir une pression élémentaire).",
            "-2% chance de fuite (refus réflexe de reculer trop vite)."
        }
    };
    return catalog;
}

const ScarDefinition* LegacyAndScarSystem::findScarById(const std::string& scarId)
{
    for (const ScarDefinition& def : allScars())
    {
        if (def.id == scarId) return &def;
    }
    return nullptr;
}

std::vector<std::string> LegacyAndScarSystem::activeScarIds(const Player& player)
{
    std::vector<std::string> ids;
    for (const ScarDefinition& def : allScars())
    {
        if (hasCanonicalScarKey(player, def.id))
        {
            ids.push_back(def.id);
        }
    }
    return ids;
}

int LegacyAndScarSystem::activeScarCount(const Player& player)
{
    return static_cast<int>(activeScarIds(player).size());
}

bool LegacyAndScarSystem::hasActiveTrauma(const Player& player)
{
    return hasCanonicalScarKey(player, "trauma_ambush_dread");
}

int LegacyAndScarSystem::traumaTherapyProgress(const Player& player, const std::string& traumaId)
{
    return std::min(TRAUMA_THERAPY_SESSIONS_REQUIRED, traumaTherapySessionsDone(player, traumaId));
}

bool LegacyAndScarSystem::canAdvanceTraumaTherapyToday(const Player& player, const std::string& traumaId)
{
    if (!hasCanonicalScarKey(player, traumaId))
    {
        return false;
    }
    const int lastDay = traumaTherapyLastDay(player, traumaId);
    if (lastDay >= 0 && (player.getWorldDaysElapsed() - lastDay) < TRAUMA_THERAPY_INTERVAL_DAYS)
    {
        return false;
    }
    return true;
}

bool LegacyAndScarSystem::advanceTraumaTherapy(
    Player& player,
    std::vector<std::string>& outLines,
    const std::string& traumaId
)
{
    if (!hasCanonicalScarKey(player, traumaId))
    {
        outLines.push_back("Aucun traumatisme apaisable n'est actuellement actif. Les cicatrices physiques, elles, restent permanentes.");
        return false;
    }

    const int lastDay = traumaTherapyLastDay(player, traumaId);
    if (lastDay >= 0 && (player.getWorldDaysElapsed() - lastDay) < TRAUMA_THERAPY_INTERVAL_DAYS)
    {
        const int waitDays = TRAUMA_THERAPY_INTERVAL_DAYS - (player.getWorldDaysElapsed() - lastDay);
        outLines.push_back(
            "Sœur Maëlys secoue la tête : l'esprit a besoin de temps entre deux séances. Reviens dans au moins "
            + std::to_string(waitDays) + " jour(s)."
        );
        return false;
    }

    player.recordCanonicalEvent("suivi_traumatisme", traumaId, "Séance de suivi de traumatisme à l'église", 1);
    const int done = traumaTherapySessionsDone(player, traumaId);
    if (done >= TRAUMA_THERAPY_SESSIONS_REQUIRED)
    {
        player.recordCanonicalEvent("traumatismes_apaises", traumaId, "Traumatisme apaisé après suivi complet", 1);
        player.recordHistoricalEvent(
            "traumatismes",
            traumaId,
            "Après trois séances espacées à l'église, le traumatisme Méfiance d'embuscade s'est apaisé.",
            true
        );
        outLines.push_back("Séance " + std::to_string(done) + "/" + std::to_string(TRAUMA_THERAPY_SESSIONS_REQUIRED) + " terminée.");
        outLines.push_back("Le traumatisme « Méfiance d'embuscade » est désormais apaisé : ses effets et contreparties en combat cessent.");
        outLines.push_back("Note : les cicatrices physiques profondes ne s'effacent jamais par ce suivi.");
    }
    else
    {
        outLines.push_back("Séance " + std::to_string(done) + "/" + std::to_string(TRAUMA_THERAPY_SESSIONS_REQUIRED) + " enregistrée.");
        outLines.push_back("Sœur Maëlys te demande de laisser passer au moins " + std::to_string(TRAUMA_THERAPY_INTERVAL_DAYS) + " jours avant la prochaine séance.");
    }
    return true;
}

int LegacyAndScarSystem::syncLocalTombRumorsForCityFromDirectory(
    Player& player,
    const std::string& accountName,
    const std::string& directoryPath
)
{
    int added = 0;
    const std::string& cityId = player.getCurrentCityId();
    const std::vector<DeathRecordData> all = DeathRecord::loadAllFromDirectory(directoryPath, accountName);
    for (const DeathRecordData& rec : all)
    {
        if (!rec.permanentDeath) continue;
        if (rec.cityId != cityId) continue;
        if (rec.characterName == player.getName()) continue;

        const bool legendaryHero = (rec.level >= 15);
        const bool levelOneMockery = (rec.level == 1);
        if (!legendaryHero && !levelOneMockery) continue;

        const std::string rumorId = "tomb_memory:" + rec.cityId + ":" + rec.characterName;
        if (WorldRumorSystem::statusFor(player, rumorId).known) continue;

        const std::string text = legendaryHero
            ? ("À " + rec.cityName + ", des habitants parlent encore de " + rec.characterName
                + " (niv. " + std::to_string(rec.level) + ", " + rec.className + "), tombé près d'ici face à "
                + rec.killerName + ".")
            : ("À la taverne de " + rec.cityName + ", certains rient encore de " + rec.characterName
                + " (niv. 1, " + rec.className + "), parti en grand héros en Mort définitive et fauché presque aussitôt par "
                + rec.killerName + ". Paraît qu'il avait quand même pris le soin de corriger sa Dextérité, pour ensuite mourir avec beaucoup plus de précision.");
        WorldRumorSystem::recordRumor(
            player,
            rumorId,
            "tomb:" + rec.characterName,
            text,
            WorldRumorSourceType::Tavern,
            legendaryHero ? 72 : 55,
            1
        );
        ++added;
    }
    return added;
}

int LegacyAndScarSystem::syncLocalTombRumorsForCity(
    Player& player,
    const std::string& accountName
)
{
    return syncLocalTombRumorsForCityFromDirectory(player, accountName, DeathRecord::defaultDirectory());
}

bool LegacyAndScarSystem::maybeRecordScar(
    Player& player,
    ScarTrigger trigger,
    int opponentLevel,
    const std::string& sourceLabel,
    std::vector<std::string>& outLines
)
{
    if (activeScarCount(player) >= MAX_ACTIVE_SCARS)
    {
        return false;
    }

    const bool isMajorThreshold = (trigger == ScarTrigger::LethalSpiritSurvival || trigger == ScarTrigger::BossTrauma);

    // Strict anti-farm guard: weak enemies can never grant scars, and ordinary defeats respect a multi-day cooldown.
    if (!isMajorThreshold)
    {
        const int minCredibleLevel = std::max(1, player.getLevel() - 3);
        if (opponentLevel > 0 && opponentLevel < minCredibleLevel)
        {
            return false;
        }
        const int lastDay = lastRecordedScarDay(player);
        if (lastDay >= 0 && (player.getWorldDaysElapsed() - lastDay) < SCAR_COOLDOWN_DAYS)
        {
            return false;
        }
    }

    std::string chosenId;
    std::string category = "cicatrices";
    if (trigger == ScarTrigger::LethalSpiritSurvival)
    {
        chosenId = "scar_lethal_threshold";
    }
    else if (trigger == ScarTrigger::BossTrauma)
    {
        chosenId = "scar_boss_fracture";
    }
    else if (trigger == ScarTrigger::AmbushCollapse)
    {
        chosenId = "trauma_ambush_dread";
        category = "traumatismes";
    }
    else
    {
        if (OathSystem::activeOathCount(player) > 0 && !hasCanonicalScarKey(player, "scar_oath_ash"))
        {
            chosenId = "scar_oath_ash";
        }
        else if (!hasCanonicalScarKey(player, "scar_blade_seam"))
        {
            chosenId = "scar_blade_seam";
        }
        else
        {
            chosenId = "trauma_ambush_dread";
            category = "traumatismes";
        }
    }

    if (chosenId.empty() || hasCanonicalScarKey(player, chosenId))
    {
        return false;
    }

    const ScarDefinition* def = findScarById(chosenId);
    if (def == nullptr) return false;

    const std::string cleanSource = sourceLabel.empty() ? "un combat sévère" : sourceLabel;
    player.recordCanonicalEvent(category, def->id, def->name + " (" + cleanSource + ")", 1);
    player.recordHistoricalEvent(
        category,
        def->id,
        def->kindLabel + " acquise face à " + cleanSource + " : " + def->name,
        false
    );

    outLines.push_back(def->kindLabel + " marquée : " + def->name + " (face à " + cleanSource + ").");
    outLines.push_back("Effet borné : " + def->effectSummary);
    outLines.push_back("Contrepartie : " + def->tradeoffSummary);
    return true;
}

int LegacyAndScarSystem::damageModifierPercent(
    const Player& player,
    DamageNature nature,
    int rawDamage,
    std::vector<std::string>& notes
)
{
    int modifier = 0;

    if (hasCanonicalScarKey(player, "scar_lethal_threshold")
        && player.getMaxHp() > 0
        && player.getHp() * 100 <= player.getMaxHp() * 35)
    {
        modifier -= 3;
        notes.push_back("Cicatrice — Marque du seuil : tu encaisses mieux au bord de la chute (-3%).");
    }

    if (hasCanonicalScarKey(player, "scar_boss_fracture") && rawDamage >= 30)
    {
        modifier -= 3;
        notes.push_back("Cicatrice — Fêlure de géant : tu connais déjà le poids d'un impact lourd (-3%).");
    }

    if (hasCanonicalScarKey(player, "scar_blade_seam"))
    {
        if (nature == DamageNature::Physical && player.getMaxHp() > 0 && player.getHp() * 100 <= player.getMaxHp() * 50)
        {
            modifier -= 2;
            notes.push_back("Cicatrice — Entaille mal refermée : réflexe de garde physique sous 50% PV (-2%).");
        }
        else if (nature == DamageNature::Magical)
        {
            modifier += 2;
            notes.push_back("Cicatrice — Entaille mal refermée : les nerfs à vif encaissent mal la magie (+2%).");
        }
    }

    if (hasCanonicalScarKey(player, "trauma_ambush_dread") && nature == DamageNature::Physical)
    {
        modifier += 2;
        notes.push_back("Traumatisme — Méfiance d'embuscade : la tension corporelle durcit les chocs physiques (+2%).");
    }

    if (hasCanonicalScarKey(player, "scar_oath_ash") && nature == DamageNature::Magical)
    {
        modifier -= 3;
        notes.push_back("Cicatrice — Brûlure de veille : ta peau connaît déjà la morsure élémentaire (-3%).");
    }

    return std::clamp(modifier, -8, 6);
}

int LegacyAndScarSystem::escapeModifierPercent(
    const Player& player,
    std::vector<std::string>& notes
)
{
    int modifier = 0;
    if (hasCanonicalScarKey(player, "trauma_ambush_dread"))
    {
        modifier += 4;
        notes.push_back("Traumatisme — Méfiance d'embuscade : tu repères instinctivement une issue (+4% fuite).");
    }
    if (hasCanonicalScarKey(player, "scar_lethal_threshold"))
    {
        modifier -= 3;
        notes.push_back("Cicatrice — Marque du seuil : le souvenir du gouffre te fige un instant (-3% fuite).");
    }
    if (hasCanonicalScarKey(player, "scar_oath_ash"))
    {
        modifier -= 2;
        notes.push_back("Cicatrice — Brûlure de veille : réflexe de tenir face au feu (-2% fuite).");
    }
    return std::clamp(modifier, -6, 6);
}

int LegacyAndScarSystem::healingModifierPercent(
    const Player& player,
    std::vector<std::string>& notes
)
{
    int modifier = 0;
    if (hasCanonicalScarKey(player, "scar_boss_fracture"))
    {
        modifier -= 3;
        notes.push_back("Cicatrice — Fêlure de géant : les vieux chocs ralentissent légèrement le soin (-3%).");
    }
    return std::clamp(modifier, -6, 0);
}

std::vector<std::string> LegacyAndScarSystem::buildScarStatusLines(const Player& player)
{
    std::vector<std::string> lines;
    const std::vector<std::string> ids = activeScarIds(player);
    lines.push_back(
        "Cicatrices & traumatismes actifs : " + std::to_string(ids.size())
        + " / " + std::to_string(MAX_ACTIVE_SCARS) + " maximum."
    );
    if (ids.empty())
    {
        lines.push_back("Aucune cicatrice durable ni traumatisme actif pour le moment.");
        lines.push_back("Règle : les ennemis trop faibles ne créent jamais de cicatrice (anti-farm).");
        return lines;
    }
    for (const std::string& id : ids)
    {
        const ScarDefinition* def = findScarById(id);
        if (def == nullptr) continue;
        lines.push_back("- " + def->name + " [" + def->kindLabel + "] : " + def->effectSummary);
        lines.push_back("  Contrepartie : " + def->tradeoffSummary);
    }
    return lines;
}

bool LegacyAndScarSystem::isLegacyEligible(DifficultyMode difficulty, DeathRuleMode deathRule)
{
    return DifficultyRules::isPermanentDeath(difficulty, deathRule);
}

std::vector<DeathRecordData> LegacyAndScarSystem::availableTombsInCityFromDirectory(
    const std::string& directoryPath,
    const std::string& accountName,
    const std::string& cityId,
    const std::string& currentCharacterName
)
{
    std::vector<DeathRecordData> available;
    const std::vector<DeathRecordData> all = DeathRecord::loadAllFromDirectory(directoryPath, accountName);
    for (const DeathRecordData& rec : all)
    {
        if (!rec.permanentDeath) continue;
        if (rec.legacyClaimed) continue;
        if (rec.cityId != cityId) continue;
        if (rec.characterName == currentCharacterName) continue;
        available.push_back(rec);
    }
    return available;
}

std::vector<DeathRecordData> LegacyAndScarSystem::availableTombsInCity(
    const std::string& accountName,
    const std::string& cityId,
    const std::string& currentCharacterName
)
{
    return availableTombsInCityFromDirectory(
        DeathRecord::defaultDirectory(),
        accountName,
        cityId,
        currentCharacterName
    );
}

bool LegacyAndScarSystem::honorTombAndClaimLegacy(
    Player& heir,
    DifficultyMode difficulty,
    DeathRuleMode deathRule,
    const DeathRecordData& tomb,
    std::vector<std::string>& outLines
)
{
    if (!isLegacyEligible(difficulty, deathRule))
    {
        outLines.push_back("L'héritage de tombe existe uniquement pour les personnages en mode Mortel ou Léthal.");
        return false;
    }
    if (!tomb.permanentDeath || tomb.legacyClaimed)
    {
        outLines.push_back("Cette stèle a déjà été honorée ou ne porte pas d'héritage transmissible.");
        return false;
    }
    if (tomb.characterName == heir.getName())
    {
        outLines.push_back("Un personnage ne peut pas réclamer sa propre tombe.");
        return false;
    }
    if (!tomb.recordFilePath.empty() && !DeathRecord::markLegacyClaimed(tomb.recordFilePath, heir.getName()))
    {
        outLines.push_back("Impossible de sceller l'acte d'héritage dans le registre des morts.");
        return false;
    }

    // Bounded, non-game-breaking legacy tribute (never hands out endgame gear to a level 1 character).
    const int legacyGold = std::clamp(15 + tomb.level * 2, 15, 60);
    heir.getInventory().earnEconomyUnits(legacyGold);
    heir.getInventory().addMaterial(MaterialCatalog::createById("blessing_note", 1));

    const bool oathResonance = heir.hasPassiveSkill("church_oath_legacy") || heir.hasPassiveSkill("church_oath_memory");
    if (oathResonance)
    {
        heir.getInventory().addMaterial(MaterialCatalog::createById("sanctuary_wax_seal", 1));
    }

    const bool levelOneDunceCapLegacy = (tomb.level <= 1 && tomb.permanentDeath);
    if (levelOneDunceCapLegacy)
    {
        const Material heritageDunceCap(
            "mj_heritage_bonnet_dane",
            "Bonnet d'âne d'héritage",
            "Souvenir transmis sur la stèle d'un ancêtre tombé au niveau 1 en Mort définitive ("
                + tomb.characterName + "). Non vendable : un rappel humble et glorieux à porter en descendance.",
            "Objet unique — Héritage de tombe",
            0,
            1
        );
        heir.getInventory().addMaterial(heritageDunceCap);
    }

    heir.recordCanonicalEvent(
        "heritage",
        "tombe:" + tomb.characterName,
        "Hommage rendu à la tombe de " + tomb.characterName + " (" + tomb.cityName + ")",
        1
    );
    heir.recordHistoricalEvent(
        "heritage",
        "tombe:" + tomb.characterName,
        "Héritage honoré sur la stèle de " + tomb.characterName + " (niv. " + std::to_string(tomb.level)
            + ", tombé face à " + tomb.killerName + ").",
        true
    );

    outLines.push_back("Tu te recueilles devant la stèle de " + tomb.characterName + " à " + tomb.cityName + ".");
    outLines.push_back("Souvenir gravé : " + tomb.epitaph);
    outLines.push_back("Hommage transmis : " + Money::formatEconomyUnits(legacyGold) + " et Note de bénédiction x1 (lettre scellée).");
    if (levelOneDunceCapLegacy)
    {
        heir.grantTitle("Tradition familiale douteuse");
        outLines.push_back("Héritage particulier de niveau 1 : posé sur la stèle, tu récupères le Bonnet d'âne d'héritage de " + tomb.characterName + " (objet souvenir non vendable).");
    }
    if (oathResonance)
    {
        outLines.push_back("Résonance de serment (Mémoire / Héritage) : tu récupères aussi un Sceau de cire sanctuaire x1 intact.");
    }
    outLines.push_back("Cet héritage est désormais clos : il ne peut plus être réclamé une seconde fois.");
    return true;
}

LethalBlessingEligibility LegacyAndScarSystem::evaluateLethalBlessingEligibility(const Player& player)
{
    LethalBlessingEligibility eval;
    eval.alreadyHasBlessing = player.hasLethalSurvivalBlessing();
    eval.permanentlyBlocked = !player.canReceiveBlessings();

    if (eval.permanentlyBlocked)
    {
        eval.checklistLines.push_back("Statut : impossible — la Marque de survie interdite empêche définitivement toute nouvelle bénédiction.");
        return eval;
    }
    if (eval.alreadyHasBlessing)
    {
        eval.checklistLines.push_back("Statut : tu portes déjà une Bénédiction de survie léthale active.");
        return eval;
    }

    const bool levelOk = player.getLevel() >= 15;
    const int bosses = defeatedBossCount(player);
    const bool bossesOk = bosses >= 2;
    const int activeOaths = OathSystem::activeOathCount(player);
    const int brokenOaths = OathSystem::brokenOathCount(player);
    const bool oathsOk = activeOaths >= 1 && brokenOaths == 0;

    const int scars = activeScarCount(player);
    const int quests = player.getCanonicalJournalCategoryTotal("quetes_terminees");
    const int pnj = player.getCanonicalJournalCategoryTotal("pnj_servis");
    const bool livedProofOk = scars >= 1 || quests >= 5 || pnj >= 3;

    const int notes = player.getInventory().countMaterialById("blessing_note");
    const int seals = player.getInventory().countMaterialById("sanctuary_wax_seal");
    const int candles = player.getInventory().countMaterialById("sanctuary_candle");
    const bool offeringsOk = notes >= 1 && seals >= 1 && candles >= 2;

    eval.checklistLines.push_back(std::string(levelOk ? "[OK] " : "[MANQUE] ")
        + "Niveau 15 minimum (actuel : " + std::to_string(player.getLevel()) + ").");
    eval.checklistLines.push_back(std::string(bossesOk ? "[OK] " : "[MANQUE] ")
        + "Au moins 2 boss vaincus (actuel : " + std::to_string(bosses) + ").");
    eval.checklistLines.push_back(std::string(oathsOk ? "[OK] " : "[MANQUE] ")
        + "Au moins 1 serment d'église actif et 0 serment rompu (actifs : " + std::to_string(activeOaths)
        + ", rompus : " + std::to_string(brokenOaths) + ").");
    eval.checklistLines.push_back(std::string(livedProofOk ? "[OK] " : "[MANQUE] ")
        + "Preuve vécue : >= 1 cicatrice, ou >= 5 quêtes terminées, ou >= 3 PNJ servis.");
    eval.checklistLines.push_back(std::string(offeringsOk ? "[OK] " : "[MANQUE] ")
        + "Offrandes rituelles (non achetables en bloc) : Note de bénédiction (" + std::to_string(notes)
        + "/1), Sceau de cire sanctuaire (" + std::to_string(seals) + "/1), Cierge de veille ("
        + std::to_string(candles) + "/2).");

    eval.eligible = levelOk && bossesOk && oathsOk && livedProofOk && offeringsOk;
    return eval;
}

bool LegacyAndScarSystem::grantLethalSurvivalVigil(Player& player, std::vector<std::string>& outLines)
{
    const LethalBlessingEligibility eval = evaluateLethalBlessingEligibility(player);
    if (!eval.eligible)
    {
        outLines.push_back("Père Orwan refuse de prononcer la Veille contre le seuil : les preuves ne sont pas toutes réunies.");
        outLines.insert(outLines.end(), eval.checklistLines.begin(), eval.checklistLines.end());
        return false;
    }

    if (!player.getInventory().removeMaterialQuantityById("blessing_note", 1)
        || !player.getInventory().removeMaterialQuantityById("sanctuary_wax_seal", 1)
        || !player.getInventory().removeMaterialQuantityById("sanctuary_candle", 2))
    {
        outLines.push_back("Les offrandes rituelles n'ont pas pu être prélevées.");
        return false;
    }

    const Blessing vigil(
        "lethal_survival_vigil",
        "Veille contre le seuil",
        "Bénédiction exceptionnelle méritée par les actes : peut repousser une unique mort définitive au prix irréversible de l'inventaire et de la Marque de survie interdite.",
        true
    );
    if (!player.addBlessing(vigil))
    {
        outLines.push_back("La bénédiction ne peut pas s'accrocher à ton personnage.");
        return false;
    }

    player.recordCanonicalEvent("eglise", "veille_contre_le_seuil", "Bénédiction de survie léthale obtenue par la Veille contre le seuil", 1);
    player.recordHistoricalEvent(
        "blessing_earned",
        "lethal_survival_vigil",
        "Père Orwan a célébré la Veille contre le seuil : Bénédiction de survie léthale accordée.",
        false
    );

    outLines.push_back("Père Orwan allume les deux cierges et scelle la note dans la cire froide.");
    outLines.push_back("Bénédiction obtenue : Veille contre le seuil (survie léthale exceptionnelle).");
    outLines.push_back("Rappel du prix : si elle te sauve un jour d'une mort définitive, toutes tes bénédictions et ton inventaire disparaîtront, et tu porteras à vie la Marque de survie interdite (-5% soins, plus jamais de bénédiction).");
    return true;
}

void LegacyAndScarSystem::recordLastFatalContext(
    Player& player,
    const std::string& cause,
    const std::string& killerName,
    const std::string& locationContext
)
{
    const std::string payload = cause + "|" + killerName + "|" + locationContext;
    player.recordCanonicalEvent("derniere_mort_contexte", "context", payload, 1);
}

void LegacyAndScarSystem::extractLastFatalContext(
    const Player& player,
    std::string& outCause,
    std::string& outKillerName,
    std::string& outLocationContext
)
{
    outCause = "Chute au combat";
    outKillerName = "Adversaire non identifié";
    outLocationContext = "";

    int bestDay = -1;
    std::string latestLabel;
    for (const PlayerJournalRecord& record : player.getCanonicalJournalRecords())
    {
        if (record.category == "derniere_mort_contexte" && record.key == "context" && record.count > 0)
        {
            if (record.lastDay >= bestDay)
            {
                bestDay = record.lastDay;
                latestLabel = record.label;
            }
        }
    }

    if (latestLabel.empty()) return;
    const std::size_t firstSep = latestLabel.find('|');
    if (firstSep == std::string::npos)
    {
        outCause = latestLabel;
        return;
    }
    const std::size_t secondSep = latestLabel.find('|', firstSep + 1);
    outCause = latestLabel.substr(0, firstSep);
    if (secondSep == std::string::npos)
    {
        outKillerName = latestLabel.substr(firstSep + 1);
        return;
    }
    outKillerName = latestLabel.substr(firstSep + 1, secondSep - firstSep - 1);
    outLocationContext = latestLabel.substr(secondSep + 1);
}
