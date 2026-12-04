// EN: Recruited-ally and employer-squad PvE tactics: orders, maturity scoring, active techniques, targeting, and leader rotation menus.
// FR: Tactique PvE des recrues et escouades employeuses : ordres, maturité, techniques actives, ciblage et menus de rotation du chef.

#include "combat/modes/pve/PveRecruitedAllyTacticsSupport.hpp"
#include "combat/modes/pve/PveEncounterHelpers.hpp"

#include "combat/ally/RecruitedAllyActionPlanner.hpp"
#include "combat/group/CombatLeaderRotationSystem.hpp"
#include "combat/group/EmployerTeamDisciplineSystem.hpp"
#include "combat/group/EmployerTeamRosterSystem.hpp"
#include "combat/group/TeamEmploymentMissionSystem.hpp"
#include "combat/group/TeamEmploymentSystem.hpp"
#include "combat/group/TeamLeadershipSystem.hpp"
#include "combat/profile/MonsterBehaviorProfile.hpp"
#include "combat/system/ElementalAffinitySystem.hpp"
#include "core/Console.hpp"
#include "interface/TerminalInterface.hpp"
#include "interface/menu/common/MessageScreen.hpp"
#include "interface/model/MenuScreen.hpp"

#include <algorithm>
#include <cctype>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace PveModeSupport
{
    int playerOrderAuthorityPercent(const Player& player)
    {
        int issued = 0;
        for (const PlayerJournalRecord& record : player.getCanonicalJournalRecords())
        {
            if (record.category == "ordres_tactiques_joueur") issued += std::max(0, record.count);
        }
        return std::clamp(45 + std::min(40, issued * 2), 45, 85);
    }

    void recordPlayerOrderUse(Player& player, const std::string& key, const std::string& label)
    {
        player.recordCanonicalEvent("ordres_tactiques_joueur", key, label, 1);
    }


    EmployerTacticalOrder issueEmployerTacticalOrder(
        Player& player,
        EnemyCombatQueue& wave,
        const std::vector<RecruitedAllyCombatSupport>& activeAllies,
        const std::vector<RecruitedAllyCombatSupport>& reserveAllies,
        Random& random,
        const std::string& contextId)
    {
        EmployerTacticalOrderContext context;
        context.activeEnemyCount = wave.getActiveEnemyCount();
        context.reserveAvailable = !reserveAllies.empty();
        context.professionalTrust = EmployerTeamDisciplineSystem::stateFor(player).professionalTrust;
        for (const auto& ally : activeAllies)
        {
            if (ally.currentHp <= 0) continue;
            const int hp = ally.maxHp > 0 ? std::clamp(ally.currentHp * 100 / ally.maxHp, 0, 100) : 100;
            if (hp <= 45) ++context.lowHpAllies;
            if (hp <= 24) ++context.criticalHpAllies;
            if (RecruitedAllyActionPlanner::isSupportProfile(ally)) context.supportMemberActive = true;
            if (ally.teamLeader)
            {
                context.leaderIntelligence = std::clamp(48 + ally.estimatedLevel / 2 + ally.currentRankIndex * 5, 35, 95);
            }
        }

        EmployerTacticalOrder order = EmployerTacticalOrderSystem::decide(context, random);
        if (order.kind == EmployerTacticalOrderKind::FocusFire && wave.hasActiveEnemies())
        {
            order.targetName = wave.getActiveEnemy(0).getName();
            order.targetId = wave.getActiveEnemy(0).getCombatInstanceId();
            order.instruction += " Cible désignée : " + order.targetName + ".";
        }
        if (order.kind == EmployerTacticalOrderKind::None)
        {
            return order;
        }

        player.recordCanonicalEvent(
            "team_employer_tactical_orders_issued",
            contextId + ":" + order.code + ":jour_" + std::to_string(player.getWorldDaysElapsed()),
            TeamLeadershipSystem::leaderDisplayName(player) + " | " + order.title + " | " + order.instruction,
            1
        );
        MessageScreen::show(
            "ORDRE DU CHEF — " + order.title,
            "combat.pve.employer_team.tactical_order." + order.code,
            {
                TeamLeadershipSystem::leaderDisplayName(player) + " donne une consigne pour cet engagement.",
                "« " + order.instruction + " »",
                "Raison visible : " + order.rationale + ".",
                "Tu restes libre de ton propre personnage. Une désobéissance ne sera sanctionnée que si elle peut être constatée et jugée de façon crédible."
            },
            false
        );
        return order;
    }

    void applyEmployerTacticalOrderToAllies(
        const EmployerTacticalOrder& order,
        EnemyCombatQueue& wave,
        RecruitedAllyOrderState& orders)
    {
        switch (order.kind)
        {
            case EmployerTacticalOrderKind::ProtectSupport:
            case EmployerTacticalOrderKind::HoldLine:
            case EmployerTacticalOrderKind::ExtractWounded:
                orders.groupGuardOneTurn = true;
                break;
            case EmployerTacticalOrderKind::FocusFire:
            {
                orders.groupPriorityTarget = false;
                orders.groupPriorityTargetName.clear();
                for (int index = 0; index < wave.getActiveEnemyCount(); ++index)
                {
                    if (wave.getActiveEnemy(index).getCombatInstanceId() == order.targetId)
                    {
                        orders.groupPriorityTarget = true;
                        orders.groupPriorityTargetName = order.targetName;
                        break;
                    }
                }
                break;
            }
            case EmployerTacticalOrderKind::ControlledBreakthrough:
                orders.groupTechniqueOneTurn = true;
                break;
            case EmployerTacticalOrderKind::None:
            default:
                break;
        }
    }

    bool employerLeaderCanObservePlayer(
        const std::vector<RecruitedAllyCombatSupport>& activeAllies)
    {
        return std::any_of(activeAllies.begin(), activeAllies.end(), [](const RecruitedAllyCombatSupport& ally) {
            return ally.teamOrigin == AllyTeamOrigin::EmployerTeam
                && ally.teamLeader
                && ally.currentHp > 0;
        });
    }

    int employerColleagueWitnessCount(
        const std::vector<RecruitedAllyCombatSupport>& activeAllies,
        const std::vector<RecruitedAllyCombatSupport>& reserveAllies)
    {
        auto countIn = [](const std::vector<RecruitedAllyCombatSupport>& allies) {
            return static_cast<int>(std::count_if(allies.begin(), allies.end(), [](const RecruitedAllyCombatSupport& ally) {
                return ally.teamOrigin == AllyTeamOrigin::EmployerTeam
                    && !ally.teamLeader
                    && ally.currentHp > 0;
            }));
        };
        return countIn(activeAllies) + countIn(reserveAllies);
    }

    void observeEmployerPlayerAction(
        Player& player,
        const EmployerTacticalOrder& order,
        EmployerOrderCombatReview& review,
        const std::vector<RecruitedAllyCombatSupport>& activeAllies,
        const std::vector<RecruitedAllyCombatSupport>& reserveAllies,
        const EnemyCombatQueue& wave,
        const PlayerWaveObservedAction& observedAction,
        bool escapeSucceeded,
        const std::string& combatContextId,
        int turnNumber)
    {
        if (order.kind == EmployerTacticalOrderKind::None || order.code.empty()) return;

        EmployerObservedOrderActionContext context;
        context.orderKind = order.kind;
        context.orderCode = order.code;
        context.actionKind = observedAction.actionKind;
        context.actionTargetName = observedAction.targetKnown ? observedAction.targetName : std::string();
        context.actionTargetId = observedAction.targetKnown ? observedAction.targetId : std::string();
        context.orderedTargetName = order.targetName;
        context.orderedTargetId = order.targetId;
        context.targetForcedByCombatRules = observedAction.targetForcedByCombatRules;
        context.orderedTargetStillActive = false;
        if (!order.targetName.empty())
        {
            for (int index = 0; index < wave.getActiveEnemyCount(); ++index)
            {
                if (wave.getActiveEnemy(index).getCombatInstanceId() == order.targetId)
                {
                    context.orderedTargetStillActive = true;
                    break;
                }
            }
        }
        context.leaderPresent = employerLeaderCanObservePlayer(activeAllies);
        context.witnessCount = employerColleagueWitnessCount(activeAllies, reserveAllies);
        context.playerHpPercent = player.getMaxHp() > 0
            ? std::clamp(player.getHp() * 100 / player.getMaxHp(), 0, 100)
            : 0;
        context.escapeSucceeded = escapeSucceeded;
        context.immediateSurvivalThreat = context.playerHpPercent <= 20;

        EmployerTeamDisciplineSystem::appendObservedOrderAction(
            player, review, context, combatContextId, turnNumber);
    }

    void finalizeEmployerOrderReview(
        Player& player,
        const EmployerTacticalOrder& order,
        const EmployerOrderCombatReview& review,
        const std::string& combatContextId,
        bool displayReaction)
    {
        if (order.kind == EmployerTacticalOrderKind::None || order.code.empty()) return;
        if (review.observedActions <= 0 && review.unobservedActions <= 0) return;

        const EmployerOrderReviewOutcome outcome = EmployerTeamDisciplineSystem::finalizeOrderReview(
            player, review, order.code, combatContextId);

        if (!displayReaction) return;

        std::vector<std::string> lines;
        lines.push_back("Ordre initial : " + order.title + ".");
        lines.push_back("Actions réellement observées : " + std::to_string(review.observedActions)
            + " ; non observées : " + std::to_string(review.unobservedActions) + ".");
        if (review.directLeaderObservations > 0)
        {
            lines.push_back("Le chef a vu directement " + std::to_string(review.directLeaderObservations) + " action(s).");
        }
        if (review.reportedObservations > 0)
        {
            lines.push_back(std::to_string(review.reportedObservations) + " action(s) peuvent être rapportées par des collègues présents.");
        }
        lines.push_back("Conclusion : " + EmployerTeamDisciplineSystem::orderObservationVerdictLabel(outcome.verdict) + ".");
        lines.push_back(outcome.reaction);

        MessageScreen::show(
            "RETOUR DU CHEF — " + order.title,
            "combat.pve.employer_team.order_review." + combatContextId + "." + order.code,
            lines,
            false
        );
    }

    bool usesEmployerTeam(const std::vector<RecruitedAllyCombatSupport>& allies)
    {
        return std::any_of(allies.begin(), allies.end(), [](const RecruitedAllyCombatSupport& ally) {
            return ally.teamOrigin == AllyTeamOrigin::EmployerTeam;
        });
    }

    std::vector<RecruitedAllyCombatSupport> collectActiveRecruitedAllies(const Player& player)
    {
        if (employerTeamMissionIsActive(player))
        {
            std::vector<RecruitedAllyCombatSupport> result;
            const EmployerTeamFormation formation = EmployerTeamRosterSystem::formationFor(player, true);
            for (const EmployerTeamMember& member : formation.activeMembers)
            {
                result.push_back(EmployerTeamRosterSystem::toCombatSupport(member));
            }
            return result;
        }
        return RecruitedAllyCombatRoster::collectActive(player);
    }

    std::vector<RecruitedAllyCombatSupport> collectReserveRecruitedAllies(const Player& player)
    {
        if (employerTeamMissionIsActive(player))
        {
            std::vector<RecruitedAllyCombatSupport> result;
            const EmployerTeamFormation formation = EmployerTeamRosterSystem::formationFor(player, true);
            for (const EmployerTeamMember& member : formation.reserveMembers)
            {
                result.push_back(EmployerTeamRosterSystem::toCombatSupport(member));
            }
            return result;
        }
        return RecruitedAllyCombatRoster::collectReserve(player);
    }

    bool recruitedAllyJobContains(const RecruitedAllyCombatSupport& ally, const std::string& token)
    {
        std::string text = ally.job + " " + ally.trait;
        std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        return text.find(token) != std::string::npos;
    }


    int recruitedAllyMaturityScore(const RecruitedAllyCombatSupport& ally)
    {
        return std::clamp(ally.currentRankIndex * 16 + ally.estimatedLevel / 4 + ally.weaponQuality + ally.armorQuality + ally.supportKitQuality, 0, 140);
    }

    int recruitedAllyMaturityTier(const RecruitedAllyCombatSupport& ally)
    {
        const int score = recruitedAllyMaturityScore(ally);
        if (score >= 92) return 5;
        if (score >= 72) return 4;
        if (score >= 52) return 3;
        if (score >= 34) return 2;
        if (score >= 18) return 1;
        return 0;
    }

    std::string recruitedAllyMaturityName(const RecruitedAllyCombatSupport& ally)
    {
        switch (recruitedAllyMaturityTier(ally))
        {
            case 0: return "débutant";
            case 1: return "apprenti";
            case 2: return "habitué";
            case 3: return "aguerri";
            case 4: return "vétéran";
            default: return "maître de terrain";
        }
    }

    bool recruitedAllyIsStillLearning(const RecruitedAllyCombatSupport& ally)
    {
        return ally.currentRankIndex <= 1 || recruitedAllyMaturityTier(ally) <= 1;
    }

    bool recruitedAllyHasAdvancedReading(const RecruitedAllyCombatSupport& ally)
    {
        return ally.currentRankIndex >= 2 && recruitedAllyMaturityTier(ally) >= 2;
    }

    int recruitedAllyOrderTechniqueChance(const RecruitedAllyCombatSupport& ally, bool forced)
    {
        const int base = forced ? 56 : 28;
        const int rankBonus = ally.currentRankIndex * (forced ? 7 : 8);
        const int levelBonus = ally.estimatedLevel / (forced ? 10 : 12);
        return std::clamp(base + rankBonus + levelBonus, forced ? 58 : 25, forced ? 96 : 86);
    }

    int recruitedAllyNaturalTechniqueChance(const RecruitedAllyCombatSupport& ally, EnemyCombatQueue& wave)
    {
        int chance = 7 + ally.currentRankIndex * 4 + ally.estimatedLevel / 20 + recruitedAllyMaturityTier(ally) * 4;
        if (recruitedAllyJobContains(ally, "roublard") || recruitedAllyJobContains(ally, "assassin") || recruitedAllyJobContains(ally, "brigand"))
        {
            chance += 11;
        }
        else if ((recruitedAllyJobContains(ally, "archer") || recruitedAllyJobContains(ally, "mage") || recruitedAllyJobContains(ally, "lancier")) && wave.getActiveEnemyCount() >= 2)
        {
            chance += 9;
        }
        else if (recruitedAllyJobContains(ally, "soigneur") || recruitedAllyJobContains(ally, "mage d'appui"))
        {
            chance += 6;
        }
        if (recruitedAllyIsStillLearning(ally))
        {
            chance = chance * 55 / 100;
        }
        if (recruitedAllyMaturityTier(ally) >= 4)
        {
            chance += 5;
        }
        return std::clamp(chance, 3, 56);
    }


    std::string recruitedAllyHealthLine(const RecruitedAllyCombatSupport& ally)
    {
        return "PV " + std::to_string(std::max(0, ally.currentHp)) + "/" + std::to_string(std::max(1, ally.maxHp))
            + " | potions " + std::to_string(std::max(0, ally.healingPotionCharges))
            + " | arme " + std::to_string(std::max(1, ally.weaponQuality))
            + " | armure " + std::to_string(std::max(1, ally.armorQuality))
            + " | maturité " + recruitedAllyMaturityName(ally) + " (" + std::to_string(recruitedAllyMaturityScore(ally)) + "/140)"
            + " | technique CD " + std::to_string(std::max(0, ally.activeSkillCooldown));
    }

    bool recruitedAllyShouldUseTechnique(const RecruitedAllyCombatSupport& ally, EnemyCombatQueue& wave, Random& random, bool hasDirectOrder, bool forceTechnique)
    {
        if (ally.activeSkillCooldown > 0 || !wave.hasActiveEnemies())
        {
            return false;
        }
        if (forceTechnique)
        {
            return random.between(1, 100) <= recruitedAllyOrderTechniqueChance(ally, true);
        }
        if (hasDirectOrder)
        {
            return random.between(1, 100) <= recruitedAllyOrderTechniqueChance(ally, false);
        }
        return random.between(1, 100) <= recruitedAllyNaturalTechniqueChance(ally, wave);
    }

    void recordRecruitedAllyHitContribution(RecruitedAllyCombatSupport& ally, int damage, bool killedTarget)
    {
        ally.damageDealt += std::max(0, damage);
        if (killedTarget)
        {
            ++ally.finishBlows;
        }
    }

    void recordRecruitedAllySupportContribution(RecruitedAllyCombatSupport& ally, int amount)
    {
        ally.supportActions += std::max(1, amount);
    }

    std::string recruitedAllyTechniqueGesture(const RecruitedAllyCombatSupport& ally, const std::string& defaultGesture)
    {
        const std::string profile = lowerCopy(ally.name + " " + ally.race + " " + ally.job + " " + ally.trait);
        if (profile.find("assassin") != std::string::npos || profile.find("roublard") != std::string::npos || profile.find("brigand") != std::string::npos)
        {
            if (profile.find("elfe") != std::string::npos)
            {
                return ally.name + " disparaît dans un pas trop silencieux pour être honnête";
            }
            return ally.name + " baisse l'épaule, montre une fausse ouverture et passe sous la garde";
        }
        if (profile.find("archer") != std::string::npos || profile.find("tireur") != std::string::npos)
        {
            return ally.name + " cale sa respiration, puis coupe la ligne ennemie avec un tir sec";
        }
        if (profile.find("lancier") != std::string::npos)
        {
            return ally.name + " avance d'un demi-pas et force les ennemis à respecter la pointe";
        }
        if (profile.find("gardien") != std::string::npos || profile.find("tank") != std::string::npos || profile.find("protecteur") != std::string::npos)
        {
            return ally.name + " plante sa garde devant la ligne et transforme l'avancée en mur";
        }
        if (profile.find("soigneur") != std::string::npos || profile.find("mage d'appui") != std::string::npos || profile.find("intendant") != std::string::npos)
        {
            return ally.name + " pose un repère calme au milieu du chaos et désigne la faille";
        }
        if (profile.find("mage") != std::string::npos || profile.find("sorcier") != std::string::npos)
        {
            return ally.name + " serre les doigts autour d'une formule courte et laisse l'air se tendre";
        }
        if (profile.find("kitsune") != std::string::npos)
        {
            return ally.name + " laisse une flamme courte suivre son mouvement";
        }
        if (profile.find("dragon") != std::string::npos || profile.find("dracon") != std::string::npos)
        {
            return ally.name + " fait vibrer sa force ancienne dans l'impact";
        }
        return defaultGesture;
    }

    std::string recruitedAllyReadinessLine(const RecruitedAllyCombatSupport& ally, const Player& player)
    {
        const std::string profile = lowerCopy(ally.name + " " + ally.race + " " + ally.job + " " + ally.trait);
        const int allyHpPercent = ally.maxHp > 0 ? ally.currentHp * 100 / ally.maxHp : 0;
        const int playerHpPercent = player.getMaxHp() > 0 ? player.getHp() * 100 / player.getMaxHp() : 100;
        if (recruitedAllyMaturityTier(ally) <= 0)
        {
            return ally.name + " reste proche de la ligne et attend surtout de comprendre ce que tu vas ordonner";
        }
        if (recruitedAllyMaturityTier(ally) == 1 && playerHpPercent > 35)
        {
            return ally.name + " connaît son rôle, mais garde encore plus les yeux sur toi que sur tout le champ de bataille";
        }
        if (allyHpPercent <= 30)
        {
            return ally.name + " arrive en serrant les dents : elle peut encore agir, mais pas encaisser n'importe quoi";
        }
        if (playerHpPercent <= 35 && (profile.find("soigneur") != std::string::npos || profile.find("mage d'appui") != std::string::npos || profile.find("gardien") != std::string::npos))
        {
            return ally.name + " garde déjà un oeil sur ton état avant même que la ligne bouge";
        }
        if (profile.find("assassin") != std::string::npos || profile.find("roublard") != std::string::npos)
        {
            return ally.name + " prend une place légèrement décalée, assez loin pour chercher un angle mort";
        }
        if (profile.find("archer") != std::string::npos || profile.find("tireur") != std::string::npos)
        {
            return ally.name + " vérifie les distances comme si chaque pas ennemi comptait déjà";
        }
        if (profile.find("gardien") != std::string::npos || profile.find("tank") != std::string::npos || profile.find("protecteur") != std::string::npos)
        {
            return ally.name + " se place naturellement entre le danger et le reste du groupe";
        }
        if (profile.find("mage") != std::string::npos || profile.find("chaman") != std::string::npos || profile.find("sorcier") != std::string::npos)
        {
            return ally.name + " attend le premier désordre pour lancer sa magie";
        }
        return ally.name + " rejoint la ligne sans grand discours, mais avec une intention claire";
    }

    std::string recruitedAllyPresenceLine(const RecruitedAllyCombatSupport& ally, const Player& player, EnemyCombatQueue& wave)
    {
        const std::string profile = lowerCopy(ally.name + " " + ally.race + " " + ally.job + " " + ally.trait);
        const int allyHpPercent = ally.maxHp > 0 ? ally.currentHp * 100 / ally.maxHp : 0;
        const int playerHpPercent = player.getMaxHp() > 0 ? player.getHp() * 100 / player.getMaxHp() : 100;

        if (recruitedAllyMaturityTier(ally) <= 0)
        {
            return ally.name + " suit la cadence avec prudence, sans encore lire toute la scène";
        }
        if (recruitedAllyMaturityTier(ally) == 1 && ally.turnsTaken % 2 == 1)
        {
            return ally.name + " hésite une demi-seconde, puis se replace sur une consigne simple";
        }
        if (allyHpPercent <= 30)
        {
            return ally.name + " garde un bras près de ses côtes, mais reste dans la ligne tant que ses jambes tiennent";
        }
        if (playerHpPercent <= 35 && (profile.find("soigneur") != std::string::npos || profile.find("mage d'appui") != std::string::npos || profile.find("intendant") != std::string::npos))
        {
            return ally.name + " surveille ton souffle plus que la cible et prépare déjà une couverture";
        }
        if (playerHpPercent <= 35 && (profile.find("gardien") != std::string::npos || profile.find("tank") != std::string::npos || profile.find("protecteur") != std::string::npos))
        {
            return ally.name + " se décale d'un pas pour couper l'angle le plus dangereux vers toi";
        }
        if (wave.getActiveEnemyCount() >= 3 && (profile.find("chef") != std::string::npos || profile.find("capitaine") != std::string::npos || profile.find("stratège") != std::string::npos || profile.find("stratege") != std::string::npos))
        {
            return ally.name + " compte les lignes ennemies avant de choisir qui doit vraiment tomber";
        }
        if (profile.find("assassin") != std::string::npos || profile.find("roublard") != std::string::npos || profile.find("brigand") != std::string::npos)
        {
            return ally.name + " ne fixe pas la cible principale, seulement l'espace où elle va finir par se tromper";
        }
        if (profile.find("archer") != std::string::npos || profile.find("tireur") != std::string::npos || profile.find("éclaireur") != std::string::npos || profile.find("eclaireur") != std::string::npos)
        {
            return ally.name + " suit les épaules ennemies et attend une respiration trop longue";
        }
        if (profile.find("kitsune") != std::string::npos)
        {
            return ally.name + " laisse passer un sourire nerveux, comme si la prochaine feinte était déjà prête";
        }
        if (profile.find("orc") != std::string::npos || profile.find("barbare") != std::string::npos || profile.find("berserker") != std::string::npos)
        {
            return ally.name + " serre sa prise et cherche le moment où la ligne ennemie fera enfin du bruit";
        }
        if (profile.find("mage") != std::string::npos || profile.find("sorcier") != std::string::npos || profile.find("chaman") != std::string::npos)
        {
            return ally.name + " écoute le combat comme une formule qui n'a pas encore choisi sa fin";
        }
        return ally.name + " relit rapidement la distance avant de reprendre son rôle dans la ligne";
    }

    std::string recruitedAllyTacticalCommentLine(const RecruitedAllyCombatSupport& ally, const Player& player, EnemyCombatQueue& wave, bool hasActiveOrder)
    {
        if (!wave.hasActiveEnemies())
        {
            return "";
        }

        const std::string profile = lowerCopy(ally.name + " " + ally.race + " " + ally.job + " " + ally.trait);
        const int playerHpPercent = player.getMaxHp() > 0 ? player.getHp() * 100 / player.getMaxHp() : 100;
        const Monster& frontEnemy = wave.getActiveEnemy(0);
        const MonsterBehaviorProfile enemyProfile = MonsterBehaviorProfileCatalog::build(frontEnemy);
        const std::string enemyArchetype = lowerCopy(enemyProfile.archetype);
        const int enemyHpPercent = frontEnemy.getMaxHp() > 0 ? frontEnemy.getHp() * 100 / frontEnemy.getMaxHp() : 100;

        if (recruitedAllyMaturityTier(ally) <= 0 && !hasActiveOrder)
        {
            return ally.turnsTaken % 3 == 0 ? ally.name + " attend une indication claire avant de tenter quelque chose de trop technique" : "";
        }
        if (recruitedAllyMaturityTier(ally) == 1 && !hasActiveOrder && ally.turnsTaken % 2 == 1)
        {
            return "";
        }
        if (recruitedAllyMaturityTier(ally) <= 1 && hasActiveOrder)
        {
            return ally.name + " suit l'ordre donné, même si sa lecture du terrain reste encore limitée";
        }
        if (!recruitedAllyHasAdvancedReading(ally) && enemyArchetype.find("soigneur") == std::string::npos && enemyArchetype.find("rameuteur") == std::string::npos)
        {
            return "";
        }

        if (playerHpPercent <= 35 && (profile.find("soigneur") != std::string::npos || profile.find("mage d'appui") != std::string::npos || profile.find("intendant") != std::string::npos))
        {
            return ally.name + " garde sa main libre, comme si le prochain mauvais souffle du chef était déjà prévu";
        }
        if (playerHpPercent <= 35 && (profile.find("gardien") != std::string::npos || profile.find("protecteur") != std::string::npos || profile.find("tank") != std::string::npos))
        {
            return ally.name + " resserre la ligne vers toi au lieu de chercher un duel héroïque";
        }
        if (enemyArchetype.find("rameuteur") != std::string::npos)
        {
            if (profile.find("assassin") != std::string::npos || profile.find("roublard") != std::string::npos)
            {
                return ally.name + " fixe surtout la gorge du rameuteur : couper le signal vaut plus qu'un joli coup";
            }
            return ally.name + " garde le signal ennemi dans son champ de vision pour éviter une mauvaise surprise";
        }
        if (enemyArchetype.find("soigneur") != std::string::npos || enemyArchetype.find("transfuseur") != std::string::npos)
        {
            return ally.name + " cherche la main qui soigne, pas seulement le corps le plus proche";
        }
        if (enemyArchetype.find("porte-bouclier") != std::string::npos || enemyArchetype.find("garde runique") != std::string::npos)
        {
            if (profile.find("lancier") != std::string::npos || profile.find("archer") != std::string::npos || profile.find("mage") != std::string::npos)
            {
                return ally.name + " lit les bords de la garde et attend la jointure plutôt que le centre";
            }
            return ally.name + " évite de gaspiller son impact sur la partie la plus solide";
        }
        if (enemyArchetype.find("slime") != std::string::npos || enemyArchetype.find("fongique") != std::string::npos || enemyArchetype.find("champignon") != std::string::npos)
        {
            return ally.name + " surveille surtout le sol, parce que la cible attaque presque autant avec l'espace qu'avec son corps";
        }
        if (enemyArchetype.find("illusionniste") != std::string::npos || enemyArchetype.find("piégeur") != std::string::npos)
        {
            return ally.name + " ralentit volontairement son geste pour ne pas répondre à la première fausse ouverture";
        }
        if (wave.getActiveEnemyCount() >= 3 && (profile.find("chef") != std::string::npos || profile.find("capitaine") != std::string::npos || profile.find("stratège") != std::string::npos || profile.find("stratege") != std::string::npos))
        {
            return ally.name + " découpe la mêlée en petites priorités au lieu de regarder le groupe comme une masse";
        }
        if (enemyHpPercent <= 30 && (profile.find("orc") != std::string::npos || profile.find("barbare") != std::string::npos || profile.find("berserker") != std::string::npos))
        {
            return ally.name + " sent que la cible peut tomber et serre sa prise avec beaucoup trop d'envie";
        }
        if (profile.find("fée") != std::string::npos || profile.find("fee") != std::string::npos)
        {
            return ally.name + " laisse ses appuis légers, prêt à punir le moindre angle trop lourd";
        }
        if (profile.find("dragon") != std::string::npos || profile.find("dracon") != std::string::npos)
        {
            return ally.name + " respire plus lentement, comme si son sang refusait de paniquer devant la ligne";
        }

        return "";
    }

    std::string recruitedAllyTargetResultLine(const RecruitedAllyCombatSupport& ally, const Monster& target, bool killed)
    {
        const std::string profile = lowerCopy(ally.name + " " + ally.race + " " + ally.job + " " + ally.trait);
        const MonsterBehaviorProfile targetProfile = MonsterBehaviorProfileCatalog::build(target);
        if (recruitedAllyIsStillLearning(ally))
        {
            if (killed)
            {
                return "La cible tombe, mais la recrue semble surtout surprise d'avoir trouvé le bon angle.";
            }
            return "La recrue touche, sans encore comprendre tout ce que la cible vient de révéler.";
        }
        if (killed)
        {
            if (profile.find("assassin") != std::string::npos || profile.find("roublard") != std::string::npos)
            {
                return "La cible tombe sans avoir eu le temps de refermer son angle.";
            }
            if (profile.find("gardien") != std::string::npos || profile.find("tank") != std::string::npos)
            {
                return "La ligne alliée avance d'un cran derrière ce choc.";
            }
            return "La cible quitte la ligne ennemie et laisse un vide exploitable.";
        }
        if (target.getMaxHp() > 0 && target.getHp() * 100 <= target.getMaxHp() * 35)
        {
            return "La cible reste debout, mais " + targetProfile.archetype + " montre une vraie fissure.";
        }
        if (recruitedAllyMaturityTier(ally) >= 4 && !targetProfile.counterplayLine.empty())
        {
            return "Lecture vétérane : " + targetProfile.counterplayLine;
        }
        if (!targetProfile.durabilityLine.empty())
        {
            return "Lecture de cible : " + targetProfile.durabilityLine;
        }
        return "Le coup force surtout la cible à révéler davantage sa façon de combattre.";
    }

    int chooseRecruitedAllyTargetIndexWithOrders(
        RecruitedAllyCombatSupport& ally,
        EnemyCombatQueue& wave,
        Random& random,
        RecruitedAllyOrderState& orders
    );


    int recruitedAllyTechniqueImpactBonus(const RecruitedAllyCombatSupport& ally, bool hasDirectOrder, bool forceTechnique)
    {
        int bonus = recruitedAllyMaturityTier(ally) * 3 + ally.currentRankIndex + ally.weaponQuality / 3;
        if (hasDirectOrder)
        {
            bonus += 3;
        }
        if (forceTechnique)
        {
            bonus += recruitedAllyMaturityTier(ally) <= 1 ? 2 : 4;
        }
        return std::clamp(bonus, 0, 24);
    }

    int recruitedAllyTechniqueCooldown(const RecruitedAllyCombatSupport& ally, int baseCooldown, bool hasDirectOrder, bool forceTechnique)
    {
        int reduction = 0;
        if (recruitedAllyMaturityTier(ally) >= 3) ++reduction;
        if (recruitedAllyMaturityTier(ally) >= 5) ++reduction;
        if (hasDirectOrder && recruitedAllyMaturityTier(ally) >= 2) ++reduction;
        if (forceTechnique && recruitedAllyMaturityTier(ally) <= 1) reduction = std::max(0, reduction - 1);
        return std::max(1, baseCooldown - reduction);
    }

    std::string recruitedAllyTechniqueMaturityLine(const RecruitedAllyCombatSupport& ally, bool hasDirectOrder)
    {
        if (recruitedAllyMaturityTier(ally) >= 4)
        {
            return "  Lecture alliée : " + ally.name + " transforme son expérience en avantage tactique, pas seulement en dégâts. Sa technique doit changer le tour.";
        }
        if (recruitedAllyMaturityTier(ally) >= 2)
        {
            return "  Lecture alliée : " + ally.name + " comprend assez la scène pour choisir un effet utile.";
        }
        if (hasDirectOrder)
        {
            return "  Ordre clair : la recrue reste limitée, mais l'ordre évite une partie de l'hésitation.";
        }
        return "  Lecture alliée : recrue encore basse maturité, technique volontairement simple.";
    }

    bool executeRecruitedAllyActiveTechnique(
        RecruitedAllyCombatSupport& ally,
        EnemyCombatQueue& wave,
        Random& random,
        RecruitedAllyOrderState& orders,
        std::vector<std::string>& lines,
        bool plannerSelectedTechnique
    )
    {
        RecruitedAllyUniqueOrder& techniqueOrder = orders.uniqueOrders[ally.name];
        const bool forceTechnique = techniqueOrder.forceTechniqueOneTurn || orders.groupTechniqueOneTurn;
        const bool hasDirectOrder = techniqueOrder.hasPriorityTarget || orders.groupPriorityTarget || forceTechnique;
        if (!plannerSelectedTechnique && !recruitedAllyShouldUseTechnique(ally, wave, random, hasDirectOrder, forceTechnique))
        {
            return false;
        }

        const int techniqueImpactBonus = recruitedAllyTechniqueImpactBonus(ally, hasDirectOrder, forceTechnique);
        const int baseDamage = std::max(3, ally.estimatedLevel / 2 + ally.currentRankIndex * 4 + ally.weaponQuality * 2 + techniqueImpactBonus + random.between(2, 7));

        if (recruitedAllyIsStillLearning(ally) && !hasDirectOrder && random.between(1, 100) <= 25)
        {
            lines.push_back("- " + ally.name + " commence une technique, voit trop d'informations d'un coup, puis revient à une attaque simple. Une consigne claire l'aurait probablement stabilisée.");
            return false;
        }

        if (recruitedAllyIsStillLearning(ally))
        {
            const int targetIndex = chooseRecruitedAllyTargetIndexWithOrders(ally, wave, random, orders);
            Monster& target = wave.getActiveEnemy(targetIndex);
            const std::string targetName = target.getName();
            const int damage = std::max(2, baseDamage * (forceTechnique ? 68 : (hasDirectOrder ? 58 : 50)) / 100 + random.between(0, 2));
            target.takeDamage(damage);
            const bool killed = target.isDead();
            wave.removeDeadAndReplace();
            recordRecruitedAllyHitContribution(ally, damage, killed);
            ally.activeSkillCooldown = recruitedAllyTechniqueCooldown(ally, forceTechnique ? 3 : (hasDirectOrder ? 3 : 4), hasDirectOrder, forceTechnique);
            lines.push_back("- " + ally.name + (forceTechnique ? " applique l'ordre avec une technique encore hésitante" : (hasDirectOrder ? " transforme la consigne en technique simple" : " tente une technique simple")) + " : " + targetName + " subit " + std::to_string(damage) + " dégâts. Maîtrise " + recruitedAllyMaturityName(ally) + ", CD " + std::to_string(ally.activeSkillCooldown) + " tours.");
            lines.push_back(recruitedAllyTechniqueMaturityLine(ally, hasDirectOrder));
            return true;
        }

        if (recruitedAllyJobContains(ally, "gardien") || recruitedAllyJobContains(ally, "tank"))
        {
            const int targetIndex = chooseRecruitedAllyTargetIndexWithOrders(ally, wave, random, orders);
            Monster& target = wave.getActiveEnemy(targetIndex);
            const std::string targetName = target.getName();
            const int damage = std::max(2, baseDamage * 50 / 100 + ally.armorQuality);
            target.takeDamage(damage);
            target.applyWeakening(2, 10 + ally.currentRankIndex * 2);
            const bool killed = target.isDead();
            wave.removeDeadAndReplace();
            recordRecruitedAllyHitContribution(ally, damage, killed);
            recordRecruitedAllySupportContribution(ally, 2);
            ally.protectedThisRound = true;
            ally.activeSkillCooldown = recruitedAllyTechniqueCooldown(ally, 3, hasDirectOrder, forceTechnique);
            lines.push_back("- " + recruitedAllyTechniqueGesture(ally, ally.name + " plante sa garde devant la ligne") + " : " + targetName + " subit " + std::to_string(damage) + " dégâts et perd de la force. Couverture alliée active. CD " + std::to_string(ally.activeSkillCooldown) + " tours.");
            lines.push_back(recruitedAllyTechniqueMaturityLine(ally, hasDirectOrder));
            return true;
        }

        if (recruitedAllyJobContains(ally, "roublard") || recruitedAllyJobContains(ally, "assassin") || recruitedAllyJobContains(ally, "brigand"))
        {
            const int targetIndex = chooseRecruitedAllyTargetIndexWithOrders(ally, wave, random, orders);
            Monster& target = wave.getActiveEnemy(targetIndex);
            const std::string targetName = target.getName();
            int totalDamage = 0;
            const int hitCount = 3 + (ally.currentRankIndex >= 4 ? 1 : 0);
            for (int hit = 0; hit < hitCount && !target.isDead(); ++hit)
            {
                const int damage = std::max(2, baseDamage * (hit == 0 ? 60 : 42) / 100 + random.between(0, 3));
                target.takeDamage(damage);
                totalDamage += damage;
            }
            ElementalAffinitySystem::applyPoison(target, 2, std::max(1, 1 + ally.currentRankIndex / 2));
            ElementalAffinitySystem::applyBleeding(target, 2, std::max(1, 1 + ally.weaponQuality / 4));
            const bool killed = target.isDead();
            wave.removeDeadAndReplace();
            recordRecruitedAllyHitContribution(ally, totalDamage, killed);
            ally.activeSkillCooldown = recruitedAllyTechniqueCooldown(ally, 4, hasDirectOrder, forceTechnique);
            lines.push_back("- " + recruitedAllyTechniqueGesture(ally, ally.name + " glisse dans l'angle mort") + " : " + targetName + " subit " + std::to_string(hitCount) + " coups, " + std::to_string(totalDamage) + " dégâts, poison et saignement. CD " + std::to_string(ally.activeSkillCooldown) + " tours.");
            lines.push_back(recruitedAllyTechniqueMaturityLine(ally, hasDirectOrder));
            return true;
        }

        if ((recruitedAllyJobContains(ally, "archer") || recruitedAllyJobContains(ally, "mage") || recruitedAllyJobContains(ally, "lancier")) && wave.getActiveEnemyCount() >= 2)
        {
            const int maxHits = std::min(wave.getActiveEnemyCount(), 2 + (ally.currentRankIndex >= 3 ? 1 : 0));
            int totalDamage = 0;
            std::vector<std::string> touched;
            for (int i = 0; i < maxHits && wave.hasActiveEnemies(); ++i)
            {
                const int targetIndex = std::min(i, wave.getActiveEnemyCount() - 1);
                Monster& target = wave.getActiveEnemy(targetIndex);
                const std::string targetName = target.getName();
                const int damage = std::max(2, baseDamage * 70 / 100 + random.between(0, 3));
                target.takeDamage(damage);
                totalDamage += damage;
                const bool killed = target.isDead();
                if (killed) ++ally.finishBlows;
                touched.push_back(targetName + " (" + std::to_string(damage) + ")");
                wave.removeDeadAndReplace();
            }
            ally.damageDealt += totalDamage;
            ally.activeSkillCooldown = recruitedAllyTechniqueCooldown(ally, 3, hasDirectOrder, forceTechnique);
            lines.push_back("- " + recruitedAllyTechniqueGesture(ally, ally.name + " coupe plusieurs lignes ennemies") + " : " + std::to_string(totalDamage) + " dégâts répartis sur " + std::to_string(static_cast<int>(touched.size())) + " cible(s). CD " + std::to_string(ally.activeSkillCooldown) + " tours.");
            lines.push_back(recruitedAllyTechniqueMaturityLine(ally, hasDirectOrder));
            return true;
        }

        if (recruitedAllyJobContains(ally, "soigneur") || recruitedAllyJobContains(ally, "mage d'appui") || recruitedAllyJobContains(ally, "intendant"))
        {
            const int targetIndex = chooseRecruitedAllyTargetIndexWithOrders(ally, wave, random, orders);
            Monster& target = wave.getActiveEnemy(targetIndex);
            const std::string targetName = target.getName();
            const int damage = std::max(2, baseDamage * 55 / 100);
            target.takeDamage(damage);
            target.applyVulnerability(2, 15 + std::min(8, ally.supportKitQuality));
            const bool killed = target.isDead();
            wave.removeDeadAndReplace();
            recordRecruitedAllyHitContribution(ally, damage, killed);
            const int supportValue = std::max(1, ally.currentRankIndex + 1 + ally.supportKitQuality / 2);
            ally.healingDone += supportValue;
            recordRecruitedAllySupportContribution(ally, 2);
            ally.activeSkillCooldown = recruitedAllyTechniqueCooldown(ally, 4, hasDirectOrder, forceTechnique);
            lines.push_back("- " + recruitedAllyTechniqueGesture(ally, ally.name + " désigne une faille") + " : " + targetName + " subit " + std::to_string(damage) + " dégâts et une vulnérabilité 2 tours. CD " + std::to_string(ally.activeSkillCooldown) + " tours.");
            lines.push_back(recruitedAllyTechniqueMaturityLine(ally, hasDirectOrder));
            return true;
        }

        const int targetIndex = chooseRecruitedAllyTargetIndexWithOrders(ally, wave, random, orders);
        Monster& target = wave.getActiveEnemy(targetIndex);
        const std::string targetName = target.getName();
        int totalDamage = 0;
        const int hitCount = 2;
        for (int hit = 0; hit < hitCount && !target.isDead(); ++hit)
        {
            const int damage = std::max(2, baseDamage * (hit == 0 ? 75 : 55) / 100 + random.between(0, 3));
            target.takeDamage(damage);
            totalDamage += damage;
        }
        const bool killed = target.isDead();
        wave.removeDeadAndReplace();
        recordRecruitedAllyHitContribution(ally, totalDamage, killed);
        ally.activeSkillCooldown = recruitedAllyTechniqueCooldown(ally, 3, hasDirectOrder, forceTechnique);
        lines.push_back("- " + recruitedAllyTechniqueGesture(ally, ally.name + " cherche une ouverture sûre") + " : " + targetName + " subit " + std::to_string(hitCount) + " frappe(s), " + std::to_string(totalDamage) + " dégâts. CD " + std::to_string(ally.activeSkillCooldown) + " tours.");
        lines.push_back(recruitedAllyTechniqueMaturityLine(ally, hasDirectOrder));
        return true;
    }

    int chooseRecruitedAllyTargetIndex(const RecruitedAllyCombatSupport& ally, EnemyCombatQueue& wave, Random& random)
    {
        const int activeCount = wave.getActiveEnemyCount();
        if (activeCount <= 1)
        {
            return 0;
        }
        if (recruitedAllyIsStillLearning(ally))
        {
            return 0;
        }
        if (recruitedAllyMaturityTier(ally) == 2 && random.between(1, 100) <= 45)
        {
            return random.between(0, activeCount - 1);
        }
        if (recruitedAllyJobContains(ally, "roublard") || recruitedAllyJobContains(ally, "archer"))
        {
            return random.between(0, activeCount - 1);
        }
        int bestIndex = 0;
        int bestHp = wave.getActiveEnemy(0).getHp();
        for (int i = 1; i < activeCount; ++i)
        {
            const int hp = wave.getActiveEnemy(i).getHp();
            if (hp < bestHp)
            {
                bestHp = hp;
                bestIndex = i;
            }
        }
        return bestIndex;
    }


    int findActiveEnemyIndexByName(EnemyCombatQueue& wave, const std::string& targetName)
    {
        if (targetName.empty())
        {
            return -1;
        }
        for (int i = 0; i < wave.getActiveEnemyCount(); ++i)
        {
            if (wave.getActiveEnemy(i).getName() == targetName)
            {
                return i;
            }
        }
        return -1;
    }

    std::string selectActiveEnemyNameForOrder(EnemyCombatQueue& wave, const std::string& title, const std::string& id)
    {
        if (!wave.hasActiveEnemies())
        {
            MessageScreen::show(title, id + ".empty", {"Aucun ennemi actif à prioriser pour le moment."}, false);
            return "";
        }

        MenuScreen targetScreen(title, id);
        targetScreen.addLine("La priorité reste active jusqu'à la mort/disparition de cette cible.");
        targetScreen.addBackOption("Retour", id + ".back");
        for (int i = 0; i < wave.getActiveEnemyCount(); ++i)
        {
            const Monster& enemy = wave.getActiveEnemy(i);
            targetScreen.addOption(
                i + 1,
                enemy.getName(),
                "PV " + std::to_string(enemy.getHp()) + "/" + std::to_string(enemy.getMaxHp()) + " | niv. " + std::to_string(enemy.getLevel()),
                true,
                id + ".target"
            );
        }
        const int choice = TerminalInterface::askMenuChoiceFromOptions(targetScreen, "Choisis une cible active.");
        Console::clear();
        if (choice <= 0 || choice > wave.getActiveEnemyCount())
        {
            return "";
        }
        return wave.getActiveEnemy(choice - 1).getName();
    }

    int chooseRecruitedAllyTargetIndexWithOrders(
        RecruitedAllyCombatSupport& ally,
        EnemyCombatQueue& wave,
        Random& random,
        RecruitedAllyOrderState& orders
    )
    {
        RecruitedAllyUniqueOrder& unique = orders.uniqueOrders[ally.name];
        if (unique.hasPriorityTarget)
        {
            const int index = findActiveEnemyIndexByName(wave, unique.priorityTargetName);
            if (index >= 0)
            {
                return index;
            }
            unique.hasPriorityTarget = false;
            unique.priorityTargetName.clear();
        }

        if (orders.groupPriorityTarget)
        {
            const int index = findActiveEnemyIndexByName(wave, orders.groupPriorityTargetName);
            if (index >= 0)
            {
                return index;
            }
            orders.groupPriorityTarget = false;
            orders.groupPriorityTargetName.clear();
        }

        if (orders.groupSpreadTargetsOneTurn && wave.getActiveEnemyCount() > 1)
        {
            return static_cast<int>(stableAllyHash(ally.name + ":spread:" + std::to_string(ally.turnsTaken)) % static_cast<unsigned>(wave.getActiveEnemyCount()));
        }

        return chooseRecruitedAllyTargetIndex(ally, wave, random);
    }

    bool executeRequestedAllySwitch(
        Player& player,
        RecruitedAllyCombatSupport& ally,
        std::vector<RecruitedAllyCombatSupport>& reserveAllies,
        RecruitedAllyUniqueOrder& unique,
        std::vector<std::string>& lines
    )
    {
        if (!unique.switchRequested || unique.switchInName.empty())
        {
            return false;
        }

        auto reserveIt = std::find_if(reserveAllies.begin(), reserveAllies.end(), [&](const RecruitedAllyCombatSupport& reserve) {
            return reserve.name == unique.switchInName;
        });
        if (reserveIt == reserveAllies.end())
        {
            lines.push_back("- " + ally.name + " devait switch, mais la réserve demandée n'est plus disponible.");
            unique.switchRequested = false;
            unique.switchInName.clear();
            return true;
        }

        const std::string outgoingName = ally.name;
        const std::string incomingName = reserveIt->name;
        RecruitedAllyCombatSupport incoming = *reserveIt;
        reserveAllies.erase(reserveIt);
        reserveAllies.push_back(ally);

        player.recordCanonicalEvent("switch_recrues_combat", outgoingName + "->" + incomingName, "Switch tactique temporaire en combat", 1);

        lines.push_back("- " + outgoingName + " applique le switch temporaire demandé avec " + incomingName + ". La place hors combat ne change pas.");
        ally = incoming;
        unique.switchRequested = false;
        unique.switchInName.clear();
        return true;
    }


    int recruitedAllyHpPercent(const RecruitedAllyCombatSupport& ally)
    {
        return ally.maxHp > 0 ? std::clamp(ally.currentHp * 100 / ally.maxHp, 0, 100) : 100;
    }

    int employerMemberLoyalty(const Player& player, const RecruitedAllyCombatSupport& ally)
    {
        if (player.getCanonicalJournalCategoryTotal("cheat_trustmebro") > 0) return 100;
        if (ally.teamOrigin != AllyTeamOrigin::EmployerTeam) return 70;
        for (const EmployerTeamMember& member : EmployerTeamRosterSystem::rosterFor(player))
        {
            if (member.memberId == ally.persistentMemberId || member.name == ally.name)
            {
                return member.loyalty;
            }
        }
        return 55;
    }

    bool allyLooksStubbornForRotation(const RecruitedAllyCombatSupport& ally)
    {
        const std::string profile = lowerCopy(ally.trait + " " + ally.job + " " + ally.motivation);
        return profile.find("orgueill") != std::string::npos
            || profile.find("têtu") != std::string::npos
            || profile.find("tetu") != std::string::npos
            || profile.find("berser") != std::string::npos
            || profile.find("fanati") != std::string::npos;
    }

    bool openLeaderRotationMenu(
        Player& player,
        std::vector<RecruitedAllyCombatSupport>& activeAllies,
        std::vector<RecruitedAllyCombatSupport>& reserveAllies,
        Random& random,
        bool& rotationLockedForTurn)
    {
        if (rotationLockedForTurn)
        {
            MessageScreen::show(
                "ROTATION DÉJÀ TENTÉE",
                "combat.team_rotation.locked",
                {"Une rotation a déjà été refusée pendant ce tour.", "Le chef garde son action normale, mais ne peut pas répéter l'ordre jusqu'à son prochain tour."},
                false
            );
            return false;
        }
        if (activeAllies.empty() || reserveAllies.empty())
        {
            MessageScreen::show("ROTATION DU CHEF", "combat.team_rotation.unavailable", {"Il faut au moins un membre actif et un membre en réserve."}, false);
            return false;
        }

        const int maxSwaps = std::min({2, static_cast<int>(activeAllies.size()), static_cast<int>(reserveAllies.size())});
        MenuScreen countScreen("ROTATION DU CHEF", "combat.team_rotation.count");
        countScreen.addLine("La rotation échange 1 ou 2 membres entre la ligne et la réserve.");
        countScreen.addLine("Une rotation réussie ne consomme pas ton tour de combat. Une rotation refusée bloque seulement une nouvelle tentative immédiate.");
        countScreen.addBackOption("Retour", "combat.team_rotation.back");
        countScreen.addOption(1, "Échanger 1 membre", "Remplace un membre actif par un membre en réserve.", true, "combat.team_rotation.one");
        countScreen.addOption(2, "Échanger 2 membres", "Réorganise deux places principales en une seule action de chef.", maxSwaps >= 2, "combat.team_rotation.two");
        const int requested = TerminalInterface::askMenuChoiceFromOptions(countScreen, "Choisis le nombre d'échanges.");
        Console::clear();
        if (requested <= 0 || requested > maxSwaps) return false;

        std::vector<std::string> outgoingNames;
        std::vector<std::string> incomingNames;
        std::set<std::string> usedOutgoing;
        std::set<std::string> usedIncoming;
        for (int step = 0; step < requested; ++step)
        {
            MenuScreen outScreen("ROTATION — SORTIE", "combat.team_rotation.out");
            outScreen.addLine("Choisis le membre actif qui quitte temporairement la ligne.");
            outScreen.addBackOption("Annuler toute la rotation", "combat.team_rotation.cancel");
            int option = 1;
            std::vector<std::size_t> outMap;
            for (std::size_t i = 0; i < activeAllies.size(); ++i)
            {
                if (usedOutgoing.count(activeAllies[i].name) > 0) continue;
                outMap.push_back(i);
                outScreen.addOption(option++, activeAllies[i].name,
                    activeAllies[i].job + " | PV " + std::to_string(activeAllies[i].currentHp) + "/" + std::to_string(activeAllies[i].maxHp), true,
                    "combat.team_rotation.out.member");
            }
            const int outChoice = TerminalInterface::askMenuChoiceFromOptions(outScreen, "Choisis le membre à retirer.");
            Console::clear();
            if (outChoice <= 0 || outChoice > static_cast<int>(outMap.size())) return false;
            const RecruitedAllyCombatSupport& outgoing = activeAllies[outMap[static_cast<std::size_t>(outChoice - 1)]];

            MenuScreen inScreen("ROTATION — ENTRÉE", "combat.team_rotation.in");
            inScreen.addLine("Choisis le membre de réserve appelé sur la ligne.");
            inScreen.addBackOption("Annuler toute la rotation", "combat.team_rotation.cancel");
            option = 1;
            std::vector<std::size_t> inMap;
            for (std::size_t i = 0; i < reserveAllies.size(); ++i)
            {
                if (usedIncoming.count(reserveAllies[i].name) > 0) continue;
                inMap.push_back(i);
                inScreen.addOption(option++, reserveAllies[i].name,
                    reserveAllies[i].job + " | PV " + std::to_string(reserveAllies[i].currentHp) + "/" + std::to_string(reserveAllies[i].maxHp), true,
                    "combat.team_rotation.in.member");
            }
            const int inChoice = TerminalInterface::askMenuChoiceFromOptions(inScreen, "Choisis le membre à faire entrer.");
            Console::clear();
            if (inChoice <= 0 || inChoice > static_cast<int>(inMap.size())) return false;
            const RecruitedAllyCombatSupport& incoming = reserveAllies[inMap[static_cast<std::size_t>(inChoice - 1)]];

            outgoingNames.push_back(outgoing.name);
            incomingNames.push_back(incoming.name);
            usedOutgoing.insert(outgoing.name);
            usedIncoming.insert(incoming.name);
        }

        // On vérifie tous les refus AVANT de muter la formation : une rotation de deux membres reste atomique.
        for (int step = 0; step < requested; ++step)
        {
            auto outIt = std::find_if(activeAllies.begin(), activeAllies.end(), [&](const auto& a) { return a.name == outgoingNames[step]; });
            auto inIt = std::find_if(reserveAllies.begin(), reserveAllies.end(), [&](const auto& a) { return a.name == incomingNames[step]; });
            if (outIt == activeAllies.end() || inIt == reserveAllies.end()) return false;
            const int refusalHp = std::min(recruitedAllyHpPercent(*outIt), recruitedAllyHpPercent(*inIt));
            const int loyalty = std::min(employerMemberLoyalty(player, *outIt), employerMemberLoyalty(player, *inIt));
            const bool stubborn = allyLooksStubbornForRotation(*outIt) || allyLooksStubbornForRotation(*inIt);
            if (CombatLeaderRotationSystem::refusesRotation(refusalHp, loyalty, stubborn, random))
            {
                rotationLockedForTurn = true;
                MessageScreen::show(
                    "ROTATION REFUSÉE",
                    "combat.team_rotation.refused",
                    {
                        (refusalHp == recruitedAllyHpPercent(*outIt) ? outIt->name : inIt->name) + " refuse brièvement le changement alors que son état est très mauvais.",
                        "Ton tour de chef n'est PAS consommé.",
                        "En revanche, l'action Rotation est verrouillée jusqu'à ton prochain tour : impossible de spammer l'ordre jusqu'à obtenir un oui."
                    },
                    false
                );
                return false;
            }
        }

        std::vector<std::string> lines;
        for (int step = 0; step < requested; ++step)
        {
            auto outIt = std::find_if(activeAllies.begin(), activeAllies.end(), [&](const auto& a) { return a.name == outgoingNames[step]; });
            auto inIt = std::find_if(reserveAllies.begin(), reserveAllies.end(), [&](const auto& a) { return a.name == incomingNames[step]; });
            if (outIt == activeAllies.end() || inIt == reserveAllies.end()) continue;
            std::swap(*outIt, *inIt);
            RecruitedAllyCombatRoster::markReserveEntryDelay(*outIt);
            inIt->enteredFromReserveThisPhase = false;
            lines.push_back("- " + outgoingNames[step] + " recule ; " + incomingNames[step] + " prend sa place. Son entrée n'accorde aucun tour gratuit pendant cette phase.");
        }
        lines.push_back("La rotation est réussie : ton tour de combat reste disponible.");
        player.recordCanonicalEvent("rotations_tactiques_alliees", "chef:" + player.getName(),
            player.getName() + " a ordonné " + std::to_string(requested) + " rotation(s) tactique(s) sans consommer son action de combat.", requested);
        recordPlayerOrderUse(player, "rotation_chef", "Ordre de rotation du chef");
        MessageScreen::show("ROTATION DU CHEF", "combat.team_rotation.success", lines, false);
        return false;
    }


    EmployerLeaderRotationOutcome maybeEmployerLeaderUsesRotation(
        Player& player,
        std::vector<RecruitedAllyCombatSupport>& activeAllies,
        std::vector<RecruitedAllyCombatSupport>& reserveAllies,
        Random& random,
        int roundNumber,
        bool playerWaiting)
    {
        auto leaderIt = std::find_if(activeAllies.begin(), activeAllies.end(), [](const RecruitedAllyCombatSupport& ally) {
            return ally.teamLeader && ally.currentHp > 0;
        });
        if (leaderIt == activeAllies.end() || (reserveAllies.empty() && !playerWaiting)) return EmployerLeaderRotationOutcome::NoAction;

        int lowHp = 0;
        int critical = 0;
        for (const auto& ally : activeAllies)
        {
            if (ally.teamLeader || ally.currentHp <= 0) continue;
            const int hp = recruitedAllyHpPercent(ally);
            if (hp <= 45) ++lowHp;
            if (hp <= 24) ++critical;
        }

        CombatLeaderRotationContext context;
        context.leaderPresent = true;
        context.activeCount = static_cast<int>(activeAllies.size());
        context.reserveCount = static_cast<int>(reserveAllies.size()) + (playerWaiting ? 1 : 0);
        context.lowHpActiveCount = lowHp;
        context.criticalHpActiveCount = critical;
        context.playerWaiting = playerWaiting;
        context.roundNumber = roundNumber;
        context.leaderIntelligence = std::clamp(48 + leaderIt->estimatedLevel / 2 + leaderIt->currentRankIndex * 5, 35, 95);
        context.groupSolidarity = std::clamp((employerMemberLoyalty(player, *leaderIt) + 55) / 2, 20, 95);
        const CombatLeaderRotationDecision decision = CombatLeaderRotationSystem::decide(context, random);
        if (!decision.attempt) return EmployerLeaderRotationOutcome::NoAction;

        auto outgoingIt = std::min_element(activeAllies.begin(), activeAllies.end(), [](const auto& a, const auto& b) {
            if (a.teamLeader != b.teamLeader) return !a.teamLeader;
            if (a.teamLeader && b.teamLeader) return false;
            return static_cast<long long>(a.currentHp) * std::max(1, b.maxHp)
                < static_cast<long long>(b.currentHp) * std::max(1, a.maxHp);
        });
        if (outgoingIt == activeAllies.end() || outgoingIt->teamLeader) return EmployerLeaderRotationOutcome::NoAction;

        if (playerWaiting)
        {
            ++leaderIt->turnsTaken;
            if (leaderIt->activeSkillCooldown > 0) --leaderIt->activeSkillCooldown;
            const std::string outgoingName = outgoingIt->name;
            reserveAllies.push_back(*outgoingIt);
            activeAllies.erase(outgoingIt);
            player.recordCanonicalEvent("team_employer_reserve_entries",
                "rotation_jour_" + std::to_string(player.getWorldDaysElapsed()),
                "Le chef a consommé son tour pour rappeler le joueur depuis la liste d'attente et faire reculer " + outgoingName + ".", 1);
            MessageScreen::show(
                "ROTATION DU CHEF",
                "combat.pve.employer_team.player_reserve.rotation_call",
                {
                    TeamLeadershipSystem::leaderDisplayName(player) + " renonce à son action pour modifier la formation.",
                    outgoingName + " recule vers la réserve et le chef te fait entrer sur la ligne.",
                    "Aucun membre n'avait besoin de mourir : l'entrée vient d'une vraie décision tactique."
                },
                false
            );
            return EmployerLeaderRotationOutcome::PlayerCalledIn;
        }

        const int wanted = std::min({decision.swapCount, static_cast<int>(reserveAllies.size()), static_cast<int>(activeAllies.size()) - 1});
        if (wanted <= 0) return EmployerLeaderRotationOutcome::NoAction;

        std::vector<std::pair<std::string, std::string>> plan;
        std::vector<std::size_t> outgoingIndices;
        for (std::size_t i = 0; i < activeAllies.size(); ++i)
        {
            if (!activeAllies[i].teamLeader) outgoingIndices.push_back(i);
        }
        std::sort(outgoingIndices.begin(), outgoingIndices.end(), [&](std::size_t a, std::size_t b) {
            return recruitedAllyHpPercent(activeAllies[a]) < recruitedAllyHpPercent(activeAllies[b]);
        });
        for (int step = 0; step < wanted; ++step)
        {
            const auto& outgoing = activeAllies[outgoingIndices[static_cast<std::size_t>(step)]];
            const auto& incoming = reserveAllies[static_cast<std::size_t>(step)];
            const int refusalHp = std::min(recruitedAllyHpPercent(outgoing), recruitedAllyHpPercent(incoming));
            const int loyalty = std::min(employerMemberLoyalty(player, outgoing), employerMemberLoyalty(player, incoming));
            if (CombatLeaderRotationSystem::refusesRotation(refusalHp, loyalty,
                    allyLooksStubbornForRotation(outgoing) || allyLooksStubbornForRotation(incoming), random))
            {
                MessageScreen::show(
                    "ROTATION REFUSÉE",
                    "combat.pve.employer_team.rotation_refused",
                    {
                        TeamLeadershipSystem::leaderDisplayName(player) + " tente de modifier la ligne, mais un membre très mal en point refuse le changement.",
                        "Le chef garde donc son tour normal, mais ne retentera pas une rotation pendant ce même tour."
                    }, false);
                return EmployerLeaderRotationOutcome::NoAction;
            }
            plan.push_back({outgoing.name, incoming.name});
        }

        std::vector<std::string> lines = {TeamLeadershipSystem::leaderDisplayName(player) + " sacrifie son tour pour réorganiser l'escouade."};
        for (const auto& rotation : plan)
        {
            const std::string outName = rotation.first;
            const std::string inName = rotation.second;
            auto outIt = std::find_if(activeAllies.begin(), activeAllies.end(), [&](const auto& a) { return a.name == outName; });
            auto inIt = std::find_if(reserveAllies.begin(), reserveAllies.end(), [&](const auto& a) { return a.name == inName; });
            if (outIt == activeAllies.end() || inIt == reserveAllies.end()) continue;
            std::swap(*outIt, *inIt);
            RecruitedAllyCombatRoster::markReserveEntryDelay(*outIt);
            inIt->enteredFromReserveThisPhase = false;
            lines.push_back("- " + outName + " recule ; " + inName + " entre sans action immédiate gratuite.");
        }
        ++leaderIt->turnsTaken;
        if (leaderIt->activeSkillCooldown > 0) --leaderIt->activeSkillCooldown;
        player.recordCanonicalEvent("rotations_tactiques_employeur", TeamLeadershipSystem::leaderDisplayName(player),
            "Le chef employeur a consommé son tour pour réorganiser " + std::to_string(plan.size()) + " place(s).", static_cast<int>(plan.size()));
        MessageScreen::show("ROTATION DE L'ESCOUADE", "combat.pve.employer_team.rotation", lines, false);
        return EmployerLeaderRotationOutcome::TurnConsumed;
    }


}
