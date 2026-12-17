// EN: Active curse lifecycle, symptom diagnosis, exorcism escalation, malaise hints, and blessings for Player.
// FR: Cycle de vie des malédictions actives, diagnostic de symptômes, escalades/exorcismes, malaises et bénédictions pour Player.

#include "entity/Player.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace
{
    std::vector<std::string> splitCurseTokenList(const std::string& value)
    {
        std::vector<std::string> tokens;
        std::stringstream stream(value);
        std::string token;
        while (std::getline(stream, token, ','))
        {
            token.erase(std::remove_if(token.begin(), token.end(), [](unsigned char c) { return std::isspace(c) != 0; }), token.end());
            if (!token.empty() && std::find(tokens.begin(), tokens.end(), token) == tokens.end())
            {
                tokens.push_back(token);
            }
        }
        return tokens;
    }

    std::string joinCurseTokenList(const std::vector<std::string>& tokens)
    {
        std::string result;
        for (const std::string& token : tokens)
        {
            if (token.empty()) continue;
            if (!result.empty()) result += ",";
            result += token;
        }
        return result;
    }

    bool curseTokenListContains(const std::string& value, const std::string& token)
    {
        const std::vector<std::string> tokens = splitCurseTokenList(value);
        return std::find(tokens.begin(), tokens.end(), token) != tokens.end();
    }

    bool addCurseTokenToList(std::string& value, const std::string& token)
    {
        if (token.empty()) return false;
        std::vector<std::string> tokens = splitCurseTokenList(value);
        if (std::find(tokens.begin(), tokens.end(), token) != tokens.end())
        {
            return false;
        }
        tokens.push_back(token);
        value = joinCurseTokenList(tokens);
        return true;
    }

    std::string curseCategoryLabel(const std::string& category)
    {
        if (category == "health") return "santé";
        if (category == "attack") return "attaque";
        if (category == "mana") return "mana";
        if (category == "precision") return "précision";
        if (category == "defense") return "défense";
        if (category == "sleep") return "sommeil";
        if (category == "luck") return "chance";
        if (category == "equipment") return "équipement";
        if (category == "spirit") return "esprit";
        if (category == "corruption") return "corruption";
        if (category == "travel") return "voyage";
        if (category == "social") return "présence sociale";
        if (category == "interface") return "interface";
        if (category == "hallucination") return "hallucinations";
        return category;
    }

    std::string curseSeverityForLevel(int level)
    {
        if (level >= 4) return "critique";
        if (level >= 3) return "majeure";
        if (level == 2) return "moyenne";
        return "mineure";
    }

    void refreshCursePresentationFromLevel(PlayerCurse& curse)
    {
        curse.curseLevel = std::max(1, curse.curseLevel);
        curse.maxCurseLevel = std::max(curse.curseLevel, curse.maxCurseLevel);
        if (curse.severity.empty() || curse.evolvesOverTime)
        {
            curse.severity = curseSeverityForLevel(curse.curseLevel);
        }

        if (curse.id == "runic_backlash")
        {
            curse.name = "Contrecoup runique niv." + std::to_string(curse.curseLevel);
            if (curse.curseLevel >= 4)
            {
                curse.description = "La rune brisée ne colle plus seulement à la peau : elle cherche maintenant une logique plus profonde dans le personnage.";
            }
        }
        else if (curse.id == "lyknir_prey_mark" && curse.curseLevel > 1)
        {
            curse.name = "Marque de proie de Lyknir niv." + std::to_string(curse.curseLevel);
        }
        else if (curse.id == "anomaly_interface_desync" || curse.id == "anomaly_source_core_desync")
        {
            curse.name = (curse.id == "anomaly_source_core_desync" ? "Désynchronisation de la Source niv." : "Désynchronisation de l'Anomalie niv.") + std::to_string(curse.curseLevel);
            if (curse.curseLevel >= 4)
            {
                curse.description = "L'Anomalie ne perturbe plus seulement les sens : elle laisse croire au personnage que l'interface, les cibles et même son propre nom peuvent mentir.";
            }
        }

        if (curse.becomesSpecialRemovalWhenTooHigh && curse.curseLevel > curse.churchRemovalMaxLevel)
        {
            curse.removableByChurch = false;
            curse.lifeLong = true;
            curse.expiresAtDay = -1;
            if (!curse.highLevelRemovalHint.empty())
            {
                curse.removalHint = curse.highLevelRemovalHint;
            }
        }
    }
}

const std::vector<PlayerCurse>& Player::getActiveCurses() const
{
    return activeCurses;
}

int Player::getActiveCurseCount() const
{
    return static_cast<int>(activeCurses.size());
}

bool Player::hasActiveCurse(const std::string& curseId) const
{
    for (const PlayerCurse& curse : activeCurses)
    {
        if (curse.id == curseId)
        {
            return true;
        }
    }

    return false;
}

bool Player::addOrRefreshCurse(const PlayerCurse& curse)
{
    if (curse.id.empty())
    {
        return false;
    }

    PlayerCurse prepared = curse;
    if (prepared.name.empty()) prepared.name = prepared.id;
    if (prepared.appliedAtDay < 0) prepared.appliedAtDay = worldDaysElapsed;
    prepared.exorcismProgress = std::max(0, prepared.exorcismProgress);
    prepared.exorcismRequiredVisits = std::max(0, prepared.exorcismRequiredVisits);
    prepared.diagnosisLevel = std::max(0, std::min(3, prepared.diagnosisLevel));
    prepared.curseLevel = std::max(1, prepared.curseLevel);
    prepared.maxCurseLevel = std::max(prepared.curseLevel, prepared.maxCurseLevel);
    prepared.escalationIntervalDays = std::max(0, prepared.escalationIntervalDays);
    if (prepared.evolvesOverTime && prepared.nextEscalationDay < 0 && prepared.escalationIntervalDays > 0 && prepared.curseLevel < prepared.maxCurseLevel)
    {
        prepared.nextEscalationDay = worldDaysElapsed + prepared.escalationIntervalDays;
    }
    if (!prepared.evolvesOverTime)
    {
        prepared.nextEscalationDay = -1;
    }
    refreshCursePresentationFromLevel(prepared);

    for (PlayerCurse& active : activeCurses)
    {
        if (active.id == prepared.id)
        {
            const int preservedProgress = std::max(active.exorcismProgress, prepared.exorcismProgress);
            const int preservedDiagnosis = std::max(active.diagnosisLevel, prepared.diagnosisLevel);
            const std::string preservedDiscovered = active.discoveredSymptomCategories.empty() ? prepared.discoveredSymptomCategories : active.discoveredSymptomCategories;
            const std::string preservedExcluded = active.excludedSymptomCategories.empty() ? prepared.excludedSymptomCategories : active.excludedSymptomCategories;
            active = prepared;
            active.diagnosisLevel = std::min(3, preservedDiagnosis);
            active.discoveredSymptomCategories = preservedDiscovered;
            active.excludedSymptomCategories = preservedExcluded;
            active.exorcismProgress = std::min(preservedProgress, std::max(0, active.exorcismRequiredVisits));
            refreshCursePresentationFromLevel(active);
            if (active.id == "lethal_survival_scar")
            {
                setHealingReceivedPercent(95);
            }
            if (activeCurses.size() >= 3)
            {
                grantTitle("Triplement maudit");
            }
            return false;
        }
    }

    activeCurses.push_back(prepared);
    if (prepared.id == "lethal_survival_scar")
    {
        setHealingReceivedPercent(95);
    }
    if (activeCurses.size() >= 3)
    {
        grantTitle("Triplement maudit");
    }
    return true;
}

bool Player::removeCurse(const std::string& curseId)
{
    if (curseId == "lethal_survival_scar")
    {
        return false;
    }

    const std::size_t before = activeCurses.size();
    activeCurses.erase(
        std::remove_if(activeCurses.begin(), activeCurses.end(), [&curseId](const PlayerCurse& curse) {
            return curse.id == curseId;
        }),
        activeCurses.end()
    );

    return activeCurses.size() != before;
}

int Player::removeExpiredCurses()
{
    const std::size_t before = activeCurses.size();
    activeCurses.erase(
        std::remove_if(activeCurses.begin(), activeCurses.end(), [this](const PlayerCurse& curse) {
            return curse.expiresAtDay >= 0 && curse.expiresAtDay < worldDaysElapsed;
        }),
        activeCurses.end()
    );

    return static_cast<int>(before - activeCurses.size());
}

void Player::setLoadedCurses(const std::vector<PlayerCurse>& curses)
{
    activeCurses.clear();
    setHealingReceivedPercent(100);
    for (PlayerCurse curse : curses)
    {
        if (curse.id.empty())
        {
            continue;
        }
        if (curse.expiresAtDay >= 0 && curse.expiresAtDay < worldDaysElapsed)
        {
            continue;
        }
        if (curse.name.empty()) curse.name = curse.id;
        if (curse.appliedAtDay < 0) curse.appliedAtDay = worldDaysElapsed;
        curse.exorcismProgress = std::max(0, curse.exorcismProgress);
        curse.exorcismRequiredVisits = std::max(0, curse.exorcismRequiredVisits);
        curse.diagnosisLevel = std::max(0, std::min(3, curse.diagnosisLevel));
        curse.curseLevel = std::max(1, curse.curseLevel);
        curse.maxCurseLevel = std::max(curse.curseLevel, curse.maxCurseLevel);
        curse.escalationIntervalDays = std::max(0, curse.escalationIntervalDays);
        if (!curse.evolvesOverTime)
        {
            curse.nextEscalationDay = -1;
        }
        refreshCursePresentationFromLevel(curse);
        if (curse.exorcismRequiredVisits > 0)
        {
            curse.exorcismProgress = std::min(curse.exorcismProgress, curse.exorcismRequiredVisits);
        }
        activeCurses.push_back(curse);
        if (curse.id == "lethal_survival_scar")
        {
            setHealingReceivedPercent(95);
        }
    }
    if (activeCurses.size() >= 3)
    {
        grantTitle("Triplement maudit");
    }
}

const std::vector<Blessing>& Player::getActiveBlessings() const
{
    return blessingInventory.getAll();
}

int Player::getActiveBlessingCount() const
{
    return blessingInventory.count();
}

bool Player::hasBlessing(const std::string& blessingId) const
{
    return blessingInventory.contains(blessingId);
}

bool Player::hasLethalSurvivalBlessing() const
{
    return blessingInventory.hasLethalSurvivalProtection();
}

bool Player::canReceiveBlessings() const
{
    return !hasActiveCurse("lethal_survival_scar");
}

bool Player::addBlessing(const Blessing& blessing)
{
    if (!canReceiveBlessings())
    {
        return false;
    }
    return blessingInventory.add(blessing);
}

void Player::consumeAllBlessings()
{
    blessingInventory.clear();
}

void Player::setLoadedBlessings(const std::vector<Blessing>& blessings)
{
    if (!canReceiveBlessings())
    {
        blessingInventory.clear();
        return;
    }
    blessingInventory.setLoaded(blessings);
}

bool Player::revealCurseSymptomCategory(const std::string& curseId, const std::string& category)
{
    for (PlayerCurse& curse : activeCurses)
    {
        if (curse.id != curseId)
        {
            continue;
        }

        if (!curseTokenListContains(curse.symptomCategories, category))
        {
            return false;
        }

        addCurseTokenToList(curse.discoveredSymptomCategories, category);
        if (curse.diagnosisLevel < 1)
        {
            curse.diagnosisLevel = 1;
        }
        return true;
    }

    return false;
}

bool Player::excludeCurseSymptomCategory(const std::string& curseId, const std::string& category)
{
    for (PlayerCurse& curse : activeCurses)
    {
        if (curse.id != curseId)
        {
            continue;
        }

        if (curseTokenListContains(curse.symptomCategories, category))
        {
            return false;
        }

        return addCurseTokenToList(curse.excludedSymptomCategories, category);
    }

    return false;
}

int Player::autoExcludeWrongCurseSymptomCategories(const std::string& curseId, int percentToExclude)
{
    static const std::vector<std::string> allCategories = {
        "health", "attack", "mana", "precision", "defense", "sleep",
        "luck", "equipment", "spirit", "corruption", "travel", "social"
    };

    percentToExclude = std::max(0, std::min(100, percentToExclude));
    for (PlayerCurse& curse : activeCurses)
    {
        if (curse.id != curseId)
        {
            continue;
        }

        std::vector<std::string> candidates;
        for (const std::string& category : allCategories)
        {
            if (curseTokenListContains(curse.symptomCategories, category)) continue;
            if (curseTokenListContains(curse.excludedSymptomCategories, category)) continue;
            candidates.push_back(category);
        }

        if (candidates.empty())
        {
            return 0;
        }

        static std::mt19937 generator(std::random_device{}());
        std::shuffle(candidates.begin(), candidates.end(), generator);
        const int toRemove = std::max(1, static_cast<int>((candidates.size() * percentToExclude + 99) / 100));
        int removed = 0;
        for (const std::string& category : candidates)
        {
            if (removed >= toRemove) break;
            if (addCurseTokenToList(curse.excludedSymptomCategories, category))
            {
                ++removed;
            }
        }
        return removed;
    }

    return 0;
}

bool Player::setCurseDiagnosisLevel(const std::string& curseId, int level)
{
    level = std::max(0, std::min(3, level));
    for (PlayerCurse& curse : activeCurses)
    {
        if (curse.id == curseId)
        {
            if (level <= curse.diagnosisLevel)
            {
                return false;
            }
            curse.diagnosisLevel = level;
            return true;
        }
    }

    return false;
}

bool Player::advanceChurchExorcism(const std::string& curseId)
{
    for (std::size_t i = 0; i < activeCurses.size(); ++i)
    {
        PlayerCurse& curse = activeCurses[i];
        if (curse.id != curseId)
        {
            continue;
        }
        if (!curse.removableByChurch || curse.bossIdRequiredToBreak > 0 || curse.diagnosisLevel < 1)
        {
            return false;
        }

        if (curse.exorcismRequiredVisits <= 1)
        {
            activeCurses.erase(activeCurses.begin() + static_cast<std::ptrdiff_t>(i));
            return true;
        }

        curse.exorcismProgress = std::min(curse.exorcismRequiredVisits, curse.exorcismProgress + 1);
        if (curse.exorcismProgress >= curse.exorcismRequiredVisits)
        {
            activeCurses.erase(activeCurses.begin() + static_cast<std::ptrdiff_t>(i));
        }
        return true;
    }

    return false;
}

int Player::processCurseEscalations()
{
    int escalated = 0;
    for (PlayerCurse& curse : activeCurses)
    {
        if (!curse.evolvesOverTime || curse.escalationIntervalDays <= 0 || curse.curseLevel >= curse.maxCurseLevel)
        {
            continue;
        }

        if (curse.nextEscalationDay < 0)
        {
            curse.nextEscalationDay = curse.appliedAtDay + curse.escalationIntervalDays;
        }

        if (worldDaysElapsed < curse.nextEscalationDay)
        {
            continue;
        }

        while (curse.curseLevel < curse.maxCurseLevel
            && curse.nextEscalationDay >= 0
            && worldDaysElapsed >= curse.nextEscalationDay)
        {
            ++curse.curseLevel;
            ++escalated;
            curse.nextEscalationDay += curse.escalationIntervalDays;
        }

        refreshCursePresentationFromLevel(curse);

        if (curse.becomesSpecialRemovalWhenTooHigh && curse.curseLevel > curse.churchRemovalMaxLevel)
        {
            pendingWorldTimeReportLines.push_back(
                "Aggravation : une malédiction a dépassé ce que l'église peut retirer seule. Il faudra une autre solution."
            );
        }
        else
        {
            pendingWorldTimeReportLines.push_back(
                "Aggravation : une trace maudite semble plus lourde qu'hier. Un diagnostic à l'église serait prudent."
            );
        }
    }

    return escalated;
}

int Player::removeCursesLockedByBoss(int bossId)
{
    if (bossId <= 0)
    {
        return 0;
    }

    const std::size_t before = activeCurses.size();
    activeCurses.erase(
        std::remove_if(activeCurses.begin(), activeCurses.end(), [bossId](const PlayerCurse& curse) {
            return curse.bossIdRequiredToBreak == bossId;
        }),
        activeCurses.end()
    );

    return static_cast<int>(before - activeCurses.size());
}


bool Player::hasCurseEligibleForSpecialSolution(const std::string& solutionId) const
{
    for (const PlayerCurse& curse : activeCurses)
    {
        if (curse.diagnosisLevel < 3)
        {
            continue;
        }

        if (solutionId == "destroy_source_object"
            && (curse.id == "haunted_chest_echo" || curse.id == "anchored_relic_shadow" || curse.id == "cursed_equipment_whisper"))
        {
            return true;
        }

        if (solutionId == "break_oath" && curse.id == "oath_binding_trace")
        {
            return true;
        }

        if (solutionId == "break_pact" && curse.id == "voluntary_pact_mark")
        {
            return true;
        }

        if (solutionId == "read_counter_legend"
            && (curse.id == "unread_legend_weight" || curse.id == "boss_threshold_omen"))
        {
            return true;
        }

        if (solutionId == "seal_source" && (curse.id == "boss_threshold_omen" || curse.id == "abandoned_altar_brand"))
        {
            return true;
        }

        if (solutionId == "confirm_source_defeated" && curse.id == "boss_threshold_omen")
        {
            return true;
        }
    }

    return false;
}

int Player::resolveSpecialCurseSolution(const std::string& solutionId)
{
    const std::size_t before = activeCurses.size();

    activeCurses.erase(
        std::remove_if(activeCurses.begin(), activeCurses.end(), [&solutionId](const PlayerCurse& curse) {
            if (curse.diagnosisLevel < 3)
            {
                return false;
            }

            if (solutionId == "destroy_source_object")
            {
                return curse.id == "haunted_chest_echo" || curse.id == "anchored_relic_shadow" || curse.id == "cursed_equipment_whisper";
            }

            if (solutionId == "break_oath")
            {
                return curse.id == "oath_binding_trace";
            }

            if (solutionId == "break_pact")
            {
                return curse.id == "voluntary_pact_mark";
            }

            if (solutionId == "read_counter_legend")
            {
                return curse.id == "unread_legend_weight" || curse.id == "boss_threshold_omen";
            }

            if (solutionId == "seal_source")
            {
                return curse.id == "boss_threshold_omen" || curse.id == "abandoned_altar_brand";
            }

            if (solutionId == "confirm_source_defeated")
            {
                return curse.id == "boss_threshold_omen";
            }

            return false;
        }),
        activeCurses.end()
    );

    return static_cast<int>(before - activeCurses.size());
}

int Player::getCursePressureForCategory(const std::string& category) const
{
    if (category.empty())
    {
        return 0;
    }

    int pressure = 0;
    for (const PlayerCurse& curse : activeCurses)
    {
        if (curseTokenListContains(curse.symptomCategories, category))
        {
            pressure += std::max(1, curse.curseLevel);
        }
    }

    return std::min(12, pressure);
}

int Player::getKnownCursePressureForCategory(const std::string& category) const
{
    if (category.empty())
    {
        return 0;
    }

    int pressure = 0;
    for (const PlayerCurse& curse : activeCurses)
    {
        if (!curseTokenListContains(curse.symptomCategories, category))
        {
            continue;
        }

        const bool categoryKnown = curse.diagnosisLevel >= 3
            || curseTokenListContains(curse.discoveredSymptomCategories, category);
        if (categoryKnown)
        {
            pressure += std::max(1, curse.curseLevel);
        }
    }

    return std::min(12, pressure);
}

bool Player::hasHighRunicBacklashNeedingEnchanter() const
{
    for (const PlayerCurse& curse : activeCurses)
    {
        if (curse.id == "runic_backlash"
            && curse.becomesSpecialRemovalWhenTooHigh
            && curse.curseLevel > curse.churchRemovalMaxLevel)
        {
            return true;
        }
    }

    return false;
}

bool Player::stabilizeHighRunicBacklashForEnchanter()
{
    for (PlayerCurse& curse : activeCurses)
    {
        if (curse.id != "runic_backlash"
            || !curse.becomesSpecialRemovalWhenTooHigh
            || curse.curseLevel <= curse.churchRemovalMaxLevel)
        {
            continue;
        }

        curse.removableByChurch = true;
        curse.lifeLong = false;
        curse.expiresAtDay = -1;
        curse.exorcismProgress = 0;
        curse.exorcismRequiredVisits = std::max(curse.exorcismRequiredVisits, 3);
        curse.removalHint = "retourner à l'église après stabilisation runique pour accomplir un rite total.";
        curse.highLevelRemovalHint = "la rune est stabilisée : l'église peut reprendre le relais, mais pas en un seul passage.";
        curse.churchRemovalMaxLevel = std::max(curse.churchRemovalMaxLevel, curse.curseLevel);
        refreshCursePresentationFromLevel(curse);
        return true;
    }

    return false;
}

std::vector<std::string> Player::describeActiveCurses() const
{
    std::vector<std::string> lines;
    if (activeCurses.empty())
    {
        lines.push_back("Aucune malédiction active connue.");
        return lines;
    }

    for (const PlayerCurse& curse : activeCurses)
    {
        const bool unknown = curse.diagnosisLevel <= 0;
        std::string line = "- " + (unknown ? "?????" : curse.name);
        line += " | connaissance : " + std::to_string(std::max(0, std::min(3, curse.diagnosisLevel))) + "/3";
        if (curse.diagnosisLevel >= 1)
        {
            line += " | niveau : " + std::to_string(std::max(1, curse.curseLevel)) + "/" + std::to_string(std::max(1, curse.maxCurseLevel));
        }

        if (curse.diagnosisLevel >= 2 && !curse.origin.empty())
        {
            line += " | origine : " + curse.origin;
        }

        if (curse.diagnosisLevel >= 2)
        {
            if (curse.evolvesOverTime && curse.curseLevel < curse.maxCurseLevel && curse.nextEscalationDay >= 0)
            {
                line += " | aggravation possible après le jour " + std::to_string(curse.nextEscalationDay + 1);
            }
            if (curse.expiresAtDay >= 0)
            {
                line += " | expire après le jour " + std::to_string(curse.expiresAtDay + 1);
            }
            else if (curse.lifeLong)
            {
                line += " | durée : vie entière / indéfinie";
            }
            else
            {
                line += " | durée : indéfinie";
            }
        }
        else
        {
            line += " | durée : ?????";
        }
        lines.push_back(line);

        const std::vector<std::string> discovered = splitCurseTokenList(curse.discoveredSymptomCategories);
        if (!discovered.empty())
        {
            std::string categoriesLine = "  Symptômes confirmés : ";
            for (std::size_t i = 0; i < discovered.size(); ++i)
            {
                if (i > 0) categoriesLine += ", ";
                categoriesLine += curseCategoryLabel(discovered[i]);
            }
            lines.push_back(categoriesLine + ".");
        }
        else
        {
            lines.push_back(unknown ? "  Symptômes : ?????" : "  Symptômes : piste encore vague, rien de précis confirmé.");
        }

        const std::vector<std::string> excluded = splitCurseTokenList(curse.excludedSymptomCategories);
        if (!excluded.empty())
        {
            std::string excludedLine = "  Pistes presque écartées : ";
            for (std::size_t i = 0; i < excluded.size(); ++i)
            {
                if (i > 0) excludedLine += ", ";
                excludedLine += curseCategoryLabel(excluded[i]);
            }
            lines.push_back(excludedLine + ".");
        }

        if (curse.diagnosisLevel >= 3 && !curse.description.empty())
        {
            lines.push_back("  Lecture complète : " + curse.description);
        }

        if (curse.diagnosisLevel < 1)
        {
            lines.push_back("  Exorcisme : refusé tant que la trace n'est pas connue au moins au niveau 1.");
        }
        else if (curse.bossIdRequiredToBreak > 0)
        {
            lines.push_back("  Ancrage hors combat : la trace reste sur le personnage jusqu'à ce que le boss lié soit rebattu.");
            lines.push_back("  Exorcisme : impossible ici. Condition : " + (curse.diagnosisLevel >= 3 ? curse.removalHint : "source trop forte, recherche totale conseillée."));
        }
        else if (curse.removableByChurch)
        {
            if (curse.evolvesOverTime && curse.becomesSpecialRemovalWhenTooHigh && curse.curseLevel <= curse.churchRemovalMaxLevel)
            {
                lines.push_back("  Attention : si cette malédiction monte trop haut, l'église risque de ne plus suffire.");
            }
            if (curse.exorcismRequiredVisits > 1)
            {
                lines.push_back("  Exorcisme : " + std::to_string(curse.exorcismProgress) + "/" + std::to_string(curse.exorcismRequiredVisits) + " passage(s) terminé(s).");
            }
            else
            {
                lines.push_back("  Exorcisme : retirable par un prêtre/exorciste.");
            }
        }
        else if (!curse.removalHint.empty() && curse.diagnosisLevel >= 3)
        {
            lines.push_back("  Condition spéciale : " + curse.removalHint);
        }
        else
        {
            lines.push_back("  Condition spéciale : ?????");
        }
    }

    return lines;
}

void Player::recordLyknirDefeatCurse()
{
    PlayerCurse curse;
    curse.id = "lyknir_prey_mark";
    curse.name = "Marque de proie de Lyknir";
    curse.origin = "Écho de Lyknir";
    curse.description = "La meute garde ton odeur. Les prêtres peuvent la reconnaître, mais aucun rite ordinaire ne la rompt.";
    curse.removalHint = "vaincre Lyknir et reprendre symboliquement ta place de chasseur.";
    curse.severity = "majeure";
    curse.symptomCategories = "spirit,travel,precision";
    curse.discoveredSymptomCategories = "";
    curse.excludedSymptomCategories = "";
    curse.diagnosisLevel = 0;
    curse.appliedAtDay = worldDaysElapsed;
    curse.expiresAtDay = -1;
    curse.exorcismProgress = 0;
    curse.exorcismRequiredVisits = 0;
    curse.curseLevel = 1;
    curse.maxCurseLevel = 3;
    curse.evolvesOverTime = true;
    curse.escalationIntervalDays = 3;
    curse.nextEscalationDay = worldDaysElapsed + curse.escalationIntervalDays;
    curse.churchRemovalMaxLevel = 0;
    curse.becomesSpecialRemovalWhenTooHigh = false;
    curse.highLevelRemovalHint = "vaincre Lyknir : plus la chasse dure, plus son odeur reste sur toi.";
    curse.removableByChurch = false;
    curse.bossIdRequiredToBreak = 4;
    curse.lifeLong = false;
    addOrRefreshCurse(curse);
}

void Player::maybeAppendCurseMalaiseLine(int salt)
{
    if (activeCurses.empty())
    {
        return;
    }

    static std::mt19937 generator(std::random_device{}());
    std::uniform_int_distribution<int> chance(1, 100);

    const PlayerCurse* anomalyCurse = nullptr;
    for (const PlayerCurse& activeCurse : activeCurses)
    {
        if (activeCurse.id == "anomaly_interface_desync" || activeCurse.id == "anomaly_source_core_desync")
        {
            anomalyCurse = &activeCurse;
            break;
        }
    }

    if (anomalyCurse != nullptr)
    {
        const int anomalyLevel = std::max(1, anomalyCurse->curseLevel);
        const int anomalyChance = std::min(45, 12 + anomalyLevel * 6);
        if (chance(generator) <= anomalyChance)
        {
            std::vector<std::vector<std::string>> anomalyPanels = {
                {
                    "[INTERFACE] Rapport hors combat remplacé pendant une seconde.",
                    "1 : Continuer / 2 : Se retourner / 3 : Ne pas croire tes yeux / 4 : ▓▒░??",
                    "Trouble de la vision : les contours se décalent, puis le menu se recale avec un léger retard."
                },
                {
                    "[PV=???] [ZONE=ville?] [CIBLE=toi/eux/personne]",
                    "Une ligne parasite traverse l'air : 0xAN0M4L13::hors_combat::regarde_mieux",
                    "L'affichage se referme avant de pouvoir mentir plus fort."
                },
                {
                    "Pendant un instant, la rue prend le cadre d'une arène PvE.",
                    "Cibles détectées : 5. Cibles réelles : 0 ou 1. Confiance : non.",
                    "Les passants redeviennent des passants, mais ton interface garde une trace de griffure."
                },
                {
                    "Le titre du menu tremble : FIN DE JOURNÉE / FIN DE TOI / FIN DE ???",
                    "L'Anomalie grésille : \"Même sans combat, tu cherches encore quel bouton va te sauver ?\"",
                    "Les caractères se rangent d'eux-mêmes avant que la corruption devienne dangereuse."
                },
                {
                    "Un faux choix apparaît hors combat : 1 Attaquer, 2 Fuir, 3 S'excuser auprès de soi-même.",
                    "Ton instinct comprend que ce n'est qu'un mensonge visuel, pas un vrai ordre.",
                    "L'Anomalie souffle dans le texte : \"Tu hésites même quand rien ne t'attaque.\""
                },
                {
                    "▓▒░ RAPPORT_CASSÉ ░▒▓  NOM=" + getName() + " / NOM=??? / NOM=la cible",
                    "Trouble de la vision : ton ombre semble sélectionner une option à ta place.",
                    "L'interface revient lentement, comme si elle n'était pas certaine de t'appartenir."
                }
            };

            if (anomalyCurse->diagnosisLevel <= 0)
            {
                anomalyPanels.push_back({
                    "[INTERFACE] Une couche inconnue se superpose au monde hors combat.",
                    "Tu n'as pas encore de nom propre à mettre sur ce parasite visuel.",
                    "Le menu disparaît en laissant seulement quelques caractères : ?A?N?O?"
                });
            }
            else
            {
                anomalyPanels.push_back({
                    "Désynchronisation confirmée : l'Anomalie mord encore l'interface hors combat.",
                    "Tant qu'elle n'est pas rebattue, les menus peuvent clignoter, mentir ou provoquer sans prévenir.",
                    "La perturbation reste moins violente qu'en combat, mais elle n'a pas disparu."
                });
            }

            if (anomalyLevel >= 3)
            {
                anomalyPanels.push_back({
                    "[ERREUR VISUELLE PERSISTANTE] Journal / Inventaire / Cible / Toi : ordre illisible.",
                    "L'Anomalie chuchote : \"Je n'ai pas besoin d'être dans l'arène pour toucher tes yeux.\"",
                    "Quelques symboles restent imprimés derrière tes paupières : ░0░x░A░N░0░"
                });
            }

            std::uniform_int_distribution<int> anomalyPick(0, static_cast<int>(anomalyPanels.size()) - 1);
            const std::vector<std::string>& pickedPanel = anomalyPanels[static_cast<std::size_t>(anomalyPick(generator))];
            pendingWorldTimeReportLines.insert(pendingWorldTimeReportLines.end(), pickedPanel.begin(), pickedPanel.end());
            return;
        }
    }

    if (chance(generator) > 12)
    {
        return;
    }

    const PlayerCurse& curse = activeCurses[static_cast<std::size_t>(std::abs(salt + worldDaysElapsed + worldDayProgressUnits)) % activeCurses.size()];
    std::vector<std::string> lines;
    if (curse.diagnosisLevel <= 0)
    {
        lines = {
            "Ton personnage murmure : \"Je ne sais pas ce que j'ai... mais quelque chose cloche.\"",
            "Ton personnage ralentit un instant : \"Pourquoi j'ai l'impression que mon corps ment ?\"",
            "Ton personnage serre les dents : \"Ce n'est pas de la fatigue normale... enfin, je crois.\""
        };
    }
    else if (curseTokenListContains(curse.discoveredSymptomCategories, "mana"))
    {
        lines = {"Ton personnage frissonne : \"Ma magie ne circule pas comme d'habitude...\""};
    }
    else if (curseTokenListContains(curse.discoveredSymptomCategories, "health"))
    {
        lines = {"Ton personnage souffle : \"J'ai l'impression d'être malade sans vraiment l'être.\""};
    }
    else if (curseTokenListContains(curse.discoveredSymptomCategories, "sleep"))
    {
        lines = {
            "Ton personnage cligne des yeux : \"J'ai rêvé d'un endroit où je n'ai jamais mis les pieds...\"",
            "Ton personnage murmure : \"Même réveillé, j'ai l'impression qu'un cauchemar continue.\""
        };
    }
    else if (curseTokenListContains(curse.discoveredSymptomCategories, "equipment"))
    {
        lines = {"Ton personnage vérifie son équipement : \"Quelque chose répond trop lentement quand je le touche.\""};
    }
    else if (curseTokenListContains(curse.discoveredSymptomCategories, "interface"))
    {
        lines = {
            "Ton personnage fixe le vide : \"L'interface vient d'afficher un choix qui n'existe pas...\"",
            "Ton personnage cligne des yeux : \"Pourquoi mon nom vient d'apparaître à la place de la cible ?\""
        };
    }
    else if (curseTokenListContains(curse.discoveredSymptomCategories, "hallucination"))
    {
        lines = {
            "Ton personnage se retourne : \"J'ai entendu des pas derrière moi... alors qu'il n'y a personne.\"",
            "Ton personnage murmure : \"J'ai vu une équipe ennemie entière, puis plus rien.\""
        };
    }
    else if (curseTokenListContains(curse.discoveredSymptomCategories, "social"))
    {
        lines = {"Ton personnage baisse la voix : \"Les gens me regardent bizarrement... ou alors je l'imagine.\""};
    }
    else if (curseTokenListContains(curse.discoveredSymptomCategories, "spirit"))
    {
        lines = {"Ton personnage se fige : \"J'ai pensé quelque chose... mais ce n'était pas vraiment ma phrase.\""};
    }
    else if (curseTokenListContains(curse.discoveredSymptomCategories, "corruption"))
    {
        lines = {"Ton personnage essuie sa paume : \"Cette trace laisse une sensation sale, même quand rien ne se voit.\""};
    }
    else if (curseTokenListContains(curse.discoveredSymptomCategories, "luck"))
    {
        lines = {"Ton personnage soupire : \"Même les petits hasards tombent mal aujourd'hui.\""};
    }
    else if (curseTokenListContains(curse.discoveredSymptomCategories, "travel"))
    {
        lines = {"Ton personnage regarde derrière lui : \"La route donne l'impression de ne pas vouloir finir.\""};
    }
    else if (curseTokenListContains(curse.discoveredSymptomCategories, "attack") || curseTokenListContains(curse.discoveredSymptomCategories, "precision"))
    {
        lines = {"Ton personnage regarde ses mains : \"Mes gestes sont bizarres aujourd'hui...\""};
    }
    else
    {
        lines = {
            "Ton personnage murmure : \"Cette trace ne me laisse pas tranquille.\"",
            "Ton personnage détourne le regard : \"Je me sens étrange... mais pas assez pour comprendre pourquoi.\""
        };
    }

    if (!lines.empty())
    {
        std::uniform_int_distribution<int> pick(0, static_cast<int>(lines.size()) - 1);
        pendingWorldTimeReportLines.push_back(lines[static_cast<std::size_t>(pick(generator))]);
    }
}

