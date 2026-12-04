// EN: Post-turn and post-KO PvE aftermath for recruited allies and players: vitals persistence, infirmary transfers, injuries, and group economy settlement.
// FR: Après-tour et post-KO PvE des alliés recrutés et du joueur : persistance des PV, transferts d'infirmerie, blessures et règlement économique de groupe.

#include "combat/modes/pve/PveRecruitedAllyAftermathSupport.hpp"
#include "combat/modes/pve/PveEncounterHelpers.hpp"

#include "combat/ally/RecruitedAllyActionPlanner.hpp"
#include "combat/ally/RecruitedAllyConditionSystem.hpp"
#include "combat/group/EmployerTeamRosterSystem.hpp"
#include "economy/Money.hpp"
#include "interface/menu/common/MessageScreen.hpp"
#include "progression/DifficultyRules.hpp"

#include <algorithm>
#include <sstream>
#include <string>
#include <vector>

namespace PveModeSupport
{
    void persistRecruitedAllyVitals(Player& player, const RecruitedAllyCombatSupport& ally, const std::string& status)
    {
        if (ally.name.empty() || ally.temporaryNoReward)
        {
            return;
        }
        if (ally.teamOrigin == AllyTeamOrigin::EmployerTeam)
        {
            EmployerTeamRosterSystem::setMemberVitals(
                player,
                ally.persistentMemberId,
                ally.currentHp,
                ally.currentHp > 0,
                status.empty() ? "operationnel" : status
            );
            return;
        }
        std::ostringstream label;
        label << ally.name
              << " | hp=" << std::clamp(ally.currentHp, 0, std::max(1, ally.maxHp))
              << " | max=" << std::max(1, ally.maxHp)
              << " | potions=" << std::clamp(ally.healingPotionCharges, 0, 9)
              << " | statut=" << (status.empty() ? "stable" : status)
              << " | jour=" << player.getWorldDaysElapsed();
        player.recordCanonicalEvent("pv_recrues_persistants", ally.name, label.str(), 1);
    }

    void persistRecruitedAllyVitals(Player& player, const std::vector<RecruitedAllyCombatSupport>& allies, const std::string& status)
    {
        for (const RecruitedAllyCombatSupport& ally : allies)
        {
            persistRecruitedAllyVitals(player, ally, status);
        }
    }

    void sendRecruitedAllyNameToInfirmary(
        Player& player,
        const std::string& recruitName,
        int recoveryDays,
        const std::string& severity,
        int exitHealthPercent,
        const std::string& origin,
        std::vector<std::string>& lines
    )
    {
        if (recruitName.empty())
        {
            return;
        }
        const int readyDay = player.getWorldDaysElapsed() + std::max(1, recoveryDays);
        std::ostringstream label;
        label << recruitName
              << " | pret_jour=" << readyDay
              << " | gravite=" << severity
              << " | ville=" << player.getCurrentCityId()
              << " | sortie_pct=" << std::clamp(exitHealthPercent, 1, 100)
              << " | origine=" << origin;
        player.recordCanonicalEvent("recrues_infirmerie_sejours", recruitName, label.str(), 1);
        player.recordCanonicalEvent("recrues_evacuees_infirmerie", recruitName, recruitName + " amené à l'infirmerie", 1);
        lines.push_back("- " + recruitName + " est pris en charge par l'infirmerie. Retour possible jour " + std::to_string(readyDay) + ", au seuil de PV imposé par la difficulté.");
    }

    void markRecruitedAllyAwaitingInfirmaryTransfer(
        Player& player,
        const RecruitedAllyCombatSupport& ally,
        int recoveryDaysHint,
        const std::string& severity,
        DifficultyMode difficulty,
        std::vector<std::string>& lines
    )
    {
        if (ally.teamOrigin == AllyTeamOrigin::EmployerTeam)
        {
            const int readyDay = player.getWorldDaysElapsed() + std::max(1, recoveryDaysHint);
            EmployerTeamRosterSystem::setMemberVitals(
                player,
                ally.persistentMemberId,
                0,
                false,
                "ko_escouade | ready_day=" + std::to_string(readyDay) + " | gravite=" + severity
            );
            player.recordCanonicalEvent(
                "team_employer_roster_history",
                ally.persistentMemberId + ":ko:day_" + std::to_string(player.getWorldDaysElapsed()),
                ally.name + " tombe au combat pour l'équipe employeuse | retour estimé jour=" + std::to_string(readyDay),
                1
            );
            lines.push_back("- " + ally.name + " tombe à 0 PV. L'escouade employeuse le retire de la ligne ; retour estimé jour " + std::to_string(readyDay) + ".");
            return;
        }
        persistRecruitedAllyVitals(player, ally, "ko_a_evacuer");
        std::ostringstream label;
        label << ally.name
              << " | gravite=" << severity
              << " | ville=" << player.getCurrentCityId()
              << " | jour_chute=" << player.getWorldDaysElapsed()
              << " | repos_base=" << std::max(1, recoveryDaysHint)
              << " | sortie_pct=" << recruitedAllyRespawnHealthPercent(difficulty);
        player.recordCanonicalEvent("recrues_a_evacuer", ally.name, label.str(), 1);
        player.recordCanonicalEvent("recrues_tombees_combat", ally.name, ally.name + " tombe au combat et attend une évacuation", 1);
        lines.push_back("- " + ally.name + " tombe à 0 PV. Elle n'est pas téléportée : il faudra l'amener à l'infirmerie avant qu'elle redevienne opérationnelle.");
    }

    void transferPendingFallenRecruitsToInfirmary(
        Player& player,
        DifficultyMode difficulty,
        Random& random,
        const std::string& contextId,
        std::vector<std::string>& lines
    )
    {
        int moved = 0;
        for (const PlayerJournalRecord& record : player.getCanonicalJournalRecords())
        {
            if (record.category != "recrues_a_evacuer" || record.count <= 0)
            {
                continue;
            }
            const std::string recruitName = record.key.empty() ? record.label : record.key;
            if (recruitName.empty())
            {
                continue;
            }
            if (localJournalCount(player, "recrues_evacuees_infirmerie", recruitName) >= record.count)
            {
                continue;
            }
            const std::string severity = extractLabelStringField(record.label, "gravite", "surveillance");
            int recoveryDays = extractLabelIntField(record.label, "repos_base", severity == "grave" ? random.between(2, 5) : random.between(1, 2));
            if (contextId.find("joueur_ko") != std::string::npos || contextId.find("player") != std::string::npos)
            {
                recoveryDays = std::max(recoveryDays, severity == "grave" ? 3 : 1);
            }
            const int exitPercent = extractLabelIntField(record.label, "sortie_pct", recruitedAllyRespawnHealthPercent(difficulty));
            sendRecruitedAllyNameToInfirmary(player, recruitName, recoveryDays, severity, exitPercent, contextId, lines);
            ++moved;
        }
        if (moved > 0)
        {
            lines.push_back("Les recrues tombées suivent le transfert vers l'infirmerie : personne ne redevient disponible sans soin ni récupération.");
        }
    }

    void resolveRecruitedAllyInjuriesAfterEnemyTurn(
        Player& player,
        EnemyCombatQueue& wave,
        std::vector<RecruitedAllyCombatSupport>& allies,
        RecruitedAllyOrderState& orders,
        Random& random,
        DifficultyMode difficulty,
        int playerHpBeforeEnemyTurn
    )
    {
        if (allies.empty())
        {
            return;
        }

        const int originalPlayerLoss = std::max(0, playerHpBeforeEnemyTurn - player.getHp());
        const int enemyPressure = wave.hasActiveEnemies()
            ? std::max(1, wave.getActiveEnemy(0).getLevel())
            : std::max(1, player.getLevel());

        std::map<std::string, int> redirectedDamage;
        std::vector<std::string> lines;

        // Protection dédiée : une recrue explicitement chargée de protéger le chef se place
        // réellement entre lui et une attaque. On simule une attaque de la phase, pas toute la salve.
        if (originalPlayerLoss > 0)
        {
            for (RecruitedAllyCombatSupport& ally : allies)
            {
                auto orderIt = orders.uniqueOrders.find(ally.name);
                const bool dedicatedGuard = orderIt != orders.uniqueOrders.end() && orderIt->second.guardOneTurn;
                if (!dedicatedGuard || ally.currentHp <= 0) continue;

                if (random.between(1, 100) <= 95)
                {
                    const int oneHit = std::min(originalPlayerLoss, std::max(4, enemyPressure / 2 + player.getMaxHp() / 10));
                    player.heal(oneHit);
                    int protectorDamage = std::max(1, oneHit - std::max(0, ally.armorQuality / 2));
                    redirectedDamage[ally.name] += protectorDamage;
                    ally.protectedThisRound = true;
                    lines.push_back("- " + ally.name + " se place directement devant " + player.getName()
                        + " : " + std::to_string(oneHit) + " dégâts destinés au joueur sont interceptés.");
                }
                else
                {
                    lines.push_back("- " + ally.name + " tente de couvrir " + player.getName()
                        + ", mais l'angle de l'attaque passe cette fois hors de sa garde.");
                }
                break;
            }
        }

        // Protection standard de groupe : elle redistribue une partie raisonnable de la pression,
        // sans transformer toute la ligne en immunité permanente.
        const int remainingPlayerLoss = std::max(0, playerHpBeforeEnemyTurn - player.getHp());
        if (remainingPlayerLoss > 0 && orders.groupGuardOneTurn)
        {
            auto protectorIt = std::find_if(allies.begin(), allies.end(), [](const RecruitedAllyCombatSupport& ally) {
                return ally.currentHp > 0 && RecruitedAllyActionPlanner::isGuardProfile(ally);
            });
            if (protectorIt == allies.end())
            {
                protectorIt = std::find_if(allies.begin(), allies.end(), [](const RecruitedAllyCombatSupport& ally) {
                    return ally.currentHp > 0;
                });
            }
            if (protectorIt != allies.end())
            {
                const int transferPercent = std::clamp(35 + protectorIt->armorQuality, 25, 45);
                const int transferred = std::max(1, remainingPlayerLoss * transferPercent / 100);
                player.heal(transferred);
                int protectorDamage = std::max(1, transferred - std::max(0, protectorIt->armorQuality / 3));
                redirectedDamage[protectorIt->name] += protectorDamage;
                protectorIt->protectedThisRound = true;
                lines.push_back("- Protection de ligne : " + protectorIt->name + " reprend "
                    + std::to_string(transferred) + " dégâts qui visaient " + player.getName() + ".");
            }
        }

        // Les ennemis ne lisent pas la fiche de classe. Un soigneur devient une vraie priorité
        // surtout après avoir été vu en train de soigner. Un rôle très évident peut seulement éveiller
        // les soupçons. Même identifié, il n'est pas ciblé à 100 % : on garde de l'adaptation et du hasard.
        std::string directTargetName;
        if (wave.hasActiveEnemies() && !allies.empty())
        {
            std::vector<std::size_t> knownPriority;
            std::vector<int> weights;
            int totalWeight = 0;
            for (std::size_t i = 0; i < allies.size(); ++i)
            {
                const RecruitedAllyCombatSupport& ally = allies[i];
                if (ally.currentHp <= 0)
                {
                    weights.push_back(0);
                    continue;
                }

                const bool observedSupport = ally.healingDone > 0 || ally.supportActions > 0;
                if (observedSupport) knownPriority.push_back(i);

                int weight = 12;
                if (observedSupport) weight += 75;
                else if (RecruitedAllyActionPlanner::isSupportProfile(ally)) weight += 12;
                if (ally.teamLeader) weight += 10;
                if (RecruitedAllyActionPlanner::isGuardProfile(ally)) weight += 5;
                weight += std::min(18, ally.damageDealt / 20);
                weights.push_back(weight);
                totalWeight += weight;
            }

            const int allyTargetChance = std::clamp(28 + wave.getActiveEnemyCount() * 9, 32, 68);
            if (random.between(1, 100) <= allyTargetChance)
            {
                std::size_t chosen = allies.size();
                if (!knownPriority.empty() && random.between(1, 100) <= 83)
                {
                    chosen = knownPriority[static_cast<std::size_t>(random.between(0, static_cast<int>(knownPriority.size()) - 1))];
                }
                else if (totalWeight > 0)
                {
                    int roll = random.between(1, totalWeight);
                    int cursor = 0;
                    for (std::size_t i = 0; i < weights.size(); ++i)
                    {
                        cursor += weights[i];
                        if (roll <= cursor)
                        {
                            chosen = i;
                            break;
                        }
                    }
                }
                if (chosen < allies.size()) directTargetName = allies[chosen].name;
            }
        }

        int directTargetDamage = 0;
        bool directTargetRedirectedPlayerHit = false;
        if (!directTargetName.empty())
        {
            const int lossStillOnPlayer = std::max(0, playerHpBeforeEnemyTurn - player.getHp());
            const int estimatedHit = std::max(3, enemyPressure / 2 + random.between(3, 10));
            if (lossStillOnPlayer > 0)
            {
                directTargetDamage = std::min(lossStillOnPlayer, estimatedHit);
                player.heal(directTargetDamage);
                directTargetRedirectedPlayerHit = true;
            }
            else
            {
                directTargetDamage = estimatedHit;
            }
        }

        for (auto it = allies.begin(); it != allies.end();)
        {
            RecruitedAllyCombatSupport& ally = *it;
            const bool directlyTargeted = !directTargetName.empty() && directTargetName == ally.name;
            if (ally.turnsTaken <= 0 && redirectedDamage[ally.name] <= 0 && !directlyTargeted)
            {
                ++it;
                continue;
            }

            int damage = redirectedDamage[ally.name];
            if (directlyTargeted)
            {
                damage += directTargetDamage;
            }
            else if (damage <= 0 && random.between(1, 100) <= 4)
            {
                damage = std::max(2, enemyPressure / 3 + random.between(1, 5));
            }

            if (damage <= 0)
            {
                ++it;
                continue;
            }

            if (!directlyTargeted && (orders.groupGuardOneTurn || ally.protectedThisRound))
            {
                damage = std::max(1, damage * 70 / 100);
            }
            damage = std::max(1, damage - std::max(0, ally.armorQuality / 2));
            if (RecruitedAllyActionPlanner::isGuardProfile(ally))
            {
                damage = std::max(1, damage * 85 / 100);
            }

            ally.currentHp -= damage;
            if (directlyTargeted)
            {
                const bool observedSupport = ally.healingDone > 0 || ally.supportActions > 0;
                lines.push_back("- " + ally.name + " est directement visé par la riposte ennemie et encaisse "
                    + std::to_string(damage) + " dégâts (" + recruitedAllyHealthLine(ally) + ")."
                    + (directTargetRedirectedPlayerHit ? " L'attaque a été dirigée vers la recrue plutôt que vers le joueur." : "")
                    + (observedSupport ? " Son soutien a été repéré pendant le combat." : ""));
            }
            else
            {
                lines.push_back("- " + ally.name + " encaisse " + std::to_string(damage)
                    + " dégâts pendant la mêlée (" + recruitedAllyHealthLine(ally) + ").");
            }

            if (ally.currentHp > 0)
            {
                ++it;
                continue;
            }

            const bool severe = player.isDead() || damage > ally.maxHp / 3 || random.between(1, 100) <= 25;
            const int recoveryDays = severe ? random.between(2, 4) : 1;
            const std::string severity = severe ? "grave" : "surveillance";
            markRecruitedAllyAwaitingInfirmaryTransfer(player, ally, recoveryDays, severity, difficulty, lines);
            orders.uniqueOrders.erase(ally.name);
            it = allies.erase(it);
        }

        if (!lines.empty())
        {
            lines.push_back("Les ennemis choisissent leurs cibles selon ce qu'ils ont réellement vu, leur profil et la situation : aucune priorité n'est totalement automatique.");
            lines.push_back("Une recrue tombée reste hors de la ligne tant que l'infirmerie ne l'a pas remise sur pied.");
            MessageScreen::show("PRESSION SUR L'ÉQUIPE", "combat.pve.recruited_allies.enemy_pressure", lines, false);
        }
    }


    int estimatePlayerInfirmaryCostCopper(const Player& player, DifficultyMode difficulty, bool rescuedByTeam)
    {
        int base = 28 + player.getLevel() * 7;
        switch (difficulty)
        {
            case DifficultyMode::Easy:
                base = base * 70 / 100;
                break;
            case DifficultyMode::Normal:
                break;
            case DifficultyMode::Hard:
                base = base * 125 / 100;
                break;
            case DifficultyMode::Nightmare:
                base = base * 145 / 100;
                break;
            case DifficultyMode::Lethal:
                base = base * 160 / 100;
                break;
        }
        if (rescuedByTeam)
        {
            base = base * 75 / 100;
        }
        return std::max(15, base);
    }

    long long recruitedAllyWeeklyGoldPartsTotal(const Player& player)
    {
        const std::string currentWeekSuffix = ":semaine_" + std::to_string(std::max(0, player.getWorldDaysElapsed() / 7));
        long long total = 0;
        for (const PlayerJournalRecord& record : player.getCanonicalJournalRecords())
        {
            if (record.category != "parts_or_recrues")
            {
                continue;
            }
            if (record.key.find(currentWeekSuffix) != std::string::npos)
            {
                total += std::max(0, record.count);
            }
        }
        return total;
    }


    void mergePostKoParticipant(
        std::vector<RecruitedAllyCombatSupport>& participants,
        const RecruitedAllyCombatSupport& ally)
    {
        if (ally.name.empty() || (ally.turnsTaken <= 0 && !RecruitedAllyCombatRoster::hasPostKoObservation(ally))) return;
        auto existing = std::find_if(participants.begin(), participants.end(), [&](const auto& current) {
            return current.name == ally.name;
        });
        if (existing == participants.end())
        {
            participants.push_back(ally);
            return;
        }

        // Les objets déplacés entre ligne et réserve conservent déjà leurs compteurs cumulés.
        // On garde donc l'état le plus avancé au lieu d'additionner deux fois les mêmes tours.
        if (ally.turnsTaken >= existing->turnsTaken)
        {
            *existing = ally;
        }
    }

    int settlePostKoGroupEconomy(
        Player& player,
        const CombatReward& reward,
        std::vector<RecruitedAllyCombatSupport>& survivingAllies,
        const std::string& contextId
    )
    {
        if (usesEmployerTeam(survivingAllies))
        {
            for (RecruitedAllyCombatSupport& ally : survivingAllies)
            {
                if (ally.turnsTaken <= 0) continue;
                const int activityScore = ally.damageDealt + ally.healingDone + ally.supportActions * 8 + ally.finishBlows * 15 + ally.turnsTaken * 3;
                EmployerTeamRosterSystem::recordMemberCombatProgress(
                    player, ally.persistentMemberId, std::max(1, activityScore / 12));
                persistRecruitedAllyVitals(player, ally, "post_ko_employeur");
            }

            const int owed = std::max(0, reward.getEconomyUnits());
            if (owed > 0)
            {
                player.recordCanonicalEvent(
                    "parts_joueur_a_remettre_equipe_employeuse",
                    contextId + ":jour_" + std::to_string(player.getWorldDaysElapsed()),
                    "Part économique du joueur conservée par l'escouade employeuse pendant son inconscience.",
                    owed
                );
            }
            return owed;
        }

        std::vector<RecruitedAllyCombatSupport> contributors;
        for (const RecruitedAllyCombatSupport& ally : survivingAllies)
        {
            if (ally.turnsTaken > 0) contributors.push_back(ally);
        }
        const int playerShare = RecruitedAllyCombatRoster::normalizeShares(contributors);
        for (RecruitedAllyCombatSupport& ally : survivingAllies)
        {
            if (ally.turnsTaken <= 0)
            {
                ally.normalizedShare = 0;
                continue;
            }
            const auto contributor = std::find_if(contributors.begin(), contributors.end(), [&](const auto& current) {
                return (!ally.persistentMemberId.empty() && ally.persistentMemberId == current.persistentMemberId)
                    || ally.name == current.name;
            });
            ally.normalizedShare = contributor == contributors.end() ? 0 : contributor->normalizedShare;
        }

        const int weekIndex = std::max(0, player.getWorldDaysElapsed() / 7);
        for (RecruitedAllyCombatSupport& ally : survivingAllies)
        {
            if (ally.turnsTaken <= 0) continue;
            const int economyUnits = std::max(0, reward.getEconomyUnits() * ally.normalizedShare / 100);
            const int activityScore = ally.damageDealt + ally.healingDone + ally.supportActions * 8 + ally.finishBlows * 15 + ally.turnsTaken * 3;
            const int xp = std::max(0, reward.getExperience() * std::max(5, activityScore) / std::max(100, activityScore + player.getLevel() * 8));
            if (economyUnits > 0)
            {
                player.recordCanonicalEvent("recrues_equipees_semaines", ally.name + ":semaine_" + std::to_string(weekIndex), ally.name + " a été équipé cette semaine", 1);
                player.recordCanonicalEvent("parts_or_recrues", ally.name + ":semaine_" + std::to_string(weekIndex), ally.name + " reçoit sa part après la chute du chef", economyUnits);
            }
            if (xp > 0)
            {
                player.recordCanonicalEvent("xp_recrues", ally.name, ally.name + " gagne de l'expérience pendant la simulation post-KO", xp);
            }
            player.recordCanonicalEvent("participation_recrues", ally.name, ally.name + " continue le combat après la chute du chef", std::max(1, ally.turnsTaken));
            persistRecruitedAllyVitals(player, ally, "post_ko_recompense");
        }

        const int owed = std::max(0, reward.getEconomyUnits() * playerShare / 100);
        if (owed > 0)
        {
            player.recordCanonicalEvent(
                "parts_joueur_a_remettre_recrues",
                contextId + ":jour_" + std::to_string(player.getWorldDaysElapsed()),
                "Part économique due au joueur après sa chute ; elle doit être remise au réveil.",
                owed
            );
        }
        return owed;
    }

    void resolvePlayerInfirmaryTransferAfterNonLethalDeath(
        Player& player,
        DifficultyMode difficulty,
        Random& random,
        bool rescuedByTeam,
        const RecruitedAllyPostKoOutcome& outcome,
        int owedEconomyUnits,
        const std::vector<RecruitedAllyCombatSupport>& remainingAllies,
        const std::string& contextId
    )
    {
        const int costCopper = estimatePlayerInfirmaryCostCopper(player, difficulty, rescuedByTeam);
        int recoveryDays = outcome.teamFinishedFight
            ? random.between(1, 2)
            : random.between(2, 4);
        if (!rescuedByTeam)
        {
            recoveryDays += random.between(0, 1);
        }
        if (difficulty == DifficultyMode::Hard || difficulty == DifficultyMode::Nightmare)
        {
            recoveryDays += 1;
        }
        recoveryDays = std::clamp(recoveryDays, 1, 6);
        const int startDay = player.getWorldDaysElapsed();
        const int readyDay = startDay + std::max(1, recoveryDays);
        std::vector<std::string> lines;

        if (rescuedByTeam)
        {
            const bool employerTeam = usesEmployerTeam(remainingAllies);
            const long long teamCopper = employerTeam ? 0 : recruitedAllyWeeklyGoldPartsTotal(player);
            const bool coveredByTeam = employerTeam || teamCopper >= costCopper || !remainingAllies.empty();
            player.recordCanonicalEvent(
                "infirmerie_joueur_transferts",
                contextId + ":equipe",
                std::string(employerTeam ? "L'escouade employeuse ramène son membre à l'infirmerie" : "Le groupe ramène le chef à l'infirmerie")
                    + " | pret_jour=" + std::to_string(readyDay),
                1
            );
            player.recordCanonicalEvent(
                coveredByTeam ? "frais_infirmerie_couverts_par_groupe" : "dettes_infirmerie_groupe",
                contextId + ":jour_" + std::to_string(player.getWorldDaysElapsed()),
                coveredByTeam
                    ? "Le groupe couvre le transport et les soins du chef."
                    : "Le groupe n'a pas assez de réserve : dette d'infirmerie notée.",
                costCopper
            );

            lines.push_back((employerTeam ? "L'escouade pour laquelle tu travailles" : "Ton équipe")
                + std::string(" te récupère après ta chute et te ramène à l'infirmerie de ") + player.getCurrentCityId() + ".");
            lines.push_back(outcome.teamFinishedFight
                ? (employerTeam ? "Tes collègues ont réussi à finir le combat avant le transport." : "Les recrues ont réussi à finir le combat avant le transport.")
                : (employerTeam ? "Tes collègues ont surtout sécurisé ton extraction avant de décrocher." : "Les recrues ont surtout sécurisé ton extraction avant de décrocher."));
            const RecruitedAllyAftermathDecision aftermath = RecruitedAllyAftermathSystem::decide(
                player, remainingAllies, random, contextId);
            const int deliveredShare = RecruitedAllyAftermathSystem::deliverPlayerEconomyShare(
                player, owedEconomyUnits, aftermath, contextId);

            if (!aftermath.memberName.empty())
            {
                if (aftermath.givesDetailedReport)
                {
                    const RecruitedAllyAftermathKnowledgeReport knowledge = RecruitedAllyAftermathSystem::buildKnowledgeReport(
                        aftermath,
                        remainingAllies,
                        outcome.simulatedRounds,
                        outcome.teamFinishedFight,
                        outcome.defeatedWhileUnconscious,
                        outcome.enemiesRemaining
                    );
                    lines.push_back(aftermath.memberName + " reste près de toi au réveil et te fait un compte rendu.");
                    lines.insert(lines.end(), knowledge.lines.begin(), knowledge.lines.end());
                    player.recordCanonicalEvent(
                        employerTeam ? "team_employer_after_action_reports" : "rapports_combat_recrues_racontes",
                        contextId + ":jour_" + std::to_string(player.getWorldDaysElapsed()),
                        aftermath.memberName + " raconte la phase post-KO"
                            + " | direct=" + std::to_string(knowledge.directFirstRound) + "-" + std::to_string(knowledge.directLastRound)
                            + " | source_seconde_main=" + (knowledge.secondHandSourceName.empty() ? std::string("aucune") : knowledge.secondHandSourceName)
                            + " | lacune=" + std::string(knowledge.hasUnknownGap ? "oui" : "non"),
                        1
                    );
                }
                else
                {
                    lines.push_back(aftermath.memberName + " ne te fait pas de compte rendu détaillé. " + aftermath.refusalReason);
                }

                if (owedEconomyUnits > 0)
                {
                    if (aftermath.stealsPlayerShare)
                    {
                        lines.push_back("Part économique : mauvaise nouvelle, " + aftermath.memberName + " s'est cassé avec la part qui devait te revenir : "
                            + Money::formatEconomyUnits(owedEconomyUnits) + ".");
                    }
                    else
                    {
                        lines.push_back("Part économique : " + aftermath.memberName + " te remet ce qui te revient de droit : "
                            + Money::formatEconomyUnits(deliveredShare) + ".");
                    }
                }
            }
            else if (owedEconomyUnits > 0)
            {
                // Aucun survivant de l'équipe n'est en état de faire le débrief : aucune remise
                // artificielle n'est inventée ici. La trace reste due et pourra être traitée plus tard.
                lines.push_back("Aucun coéquipier n'est en état de te remettre immédiatement la part notée comme due.");
            }
            lines.push_back(coveredByTeam
                ? (employerTeam
                    ? "Coût joueur : 0. L'équipe employeuse prend en charge le transport et les soins de terrain pour ce retour."
                    : "Coût joueur : 0. Le groupe couvre les frais avec ses parts/réserves.")
                : "Coût joueur immédiat : 0, mais une dette de groupe est notée : " + Money::formatCopper(costCopper) + ".");
        }
        else
        {
            const bool paid = player.getInventory().spendCopper(costCopper);
            player.recordCanonicalEvent(
                "infirmerie_joueur_transferts",
                contextId + ":secours_lambda",
                "Un groupe lambda ramène le joueur à l'infirmerie | pret_jour=" + std::to_string(readyDay),
                1
            );
            player.recordCanonicalEvent(
                paid ? "frais_infirmerie_payes" : "dettes_infirmerie_joueur",
                contextId + ":jour_" + std::to_string(player.getWorldDaysElapsed()),
                paid ? "Facture d'infirmerie payée après sauvetage lambda." : "Facture d'infirmerie impayée après sauvetage lambda.",
                costCopper
            );

            lines.push_back("Tu étais seul : un groupe lambda te retrouve et te transporte à l'infirmerie de " + player.getCurrentCityId() + ".");
            lines.push_back(paid
                ? "Facture payée : " + Money::formatCopper(costCopper) + "."
                : "Tu n'avais pas assez d'argent : dette d'infirmerie notée pour " + Money::formatCopper(costCopper) + ".");
        }

        transferPendingFallenRecruitsToInfirmary(player, difficulty, random, contextId + ":joueur_ko", lines);
        persistRecruitedAllyVitals(player, remainingAllies, "chef_infirmerie");

        lines.push_back("Repos estimé : " + std::to_string(recoveryDays) + " jour(s). Retour opérationnel prévu jour " + std::to_string(readyDay) + ".");
        lines.push_back("Le monde avance réellement de " + std::to_string(recoveryDays) + " jour(s) pendant les soins.");
        lines.push_back(usesEmployerTeam(remainingAllies)
            ? "Sous contrat, l'escouade employeuse prend en charge le retour de son membre ; cela ne transforme pas le joueur en chef de cette équipe."
            : "En solo, le secours d'un inconnu coûte cher ; en équipe, le groupe amortit le retour du chef, sauf manque de réserve.");
        MessageScreen::show("INFIRMERIE DU JOUEUR", "combat.pve.player.infirmary." + contextId, lines, false);
        player.advanceWorldDays(recoveryDays);
    }


}
