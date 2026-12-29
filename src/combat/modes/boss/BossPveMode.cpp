// EN: Solo and cooperative boss combat loops (BossPveMode::run and BossPveMode::runTeam), leader rotation, and lethal rescue flows.
// FR: Boucles principales de combat de boss solo et coopératif (BossPveMode::run et BossPveMode::runTeam), rotation du chef et sauvetages létaux.
// EN: Special boss rules, consequences, selection menus, and coop support helpers live in BossPveRulesAndConsequences and BossPveCoopSupport.
// FR: Les règles spéciales, conséquences, menus de sélection et helpers coop sont séparés dans BossPveRulesAndConsequences et BossPveCoopSupport.

#include "combat/modes/boss/BossPveMode.hpp"
#include "combat/CombatResumeSystem.hpp"
#include "interface/menu/quest/QuestDeadlineSupport.hpp"
#include "combat/modes/boss/BossPveRulesAndConsequences.hpp"
#include "combat/modes/boss/BossPveCoopSupport.hpp"
#include "combat/death/PlayerDeathResolver.hpp"
#include "combat/TurnManager.hpp"
#include "combat/ally/RecruitedAllyCombatRoster.hpp"
#include "combat/ally/RecruitedAllyBossSupport.hpp"
#include "combat/ally/RecruitedAllyAftermathSystem.hpp"
#include "combat/death/LethalTeamRescueSystem.hpp"
#include "combat/death/LethalSpiritResistanceSystem.hpp"
#include "progression/DndSystem.hpp"
#include "combat/ai/AdaptiveBossLearningSystem.hpp"

#include "core/Console.hpp"
#include "economy/shop/DynamicGearAndBlueprintSystem.hpp"
#include "core/VersionInfo.hpp"
#include "economy/Money.hpp"
#include "class_system/ClassCatalog.hpp"
#include "boss/BossCatalog.hpp"
#include "class_system/ClassPowerPackSystem.hpp"
#include "world/LunarCycleSystem.hpp"
#include "entity/Monster.hpp"
#include "entity/Race.hpp"
#include "interface/CombatDisplay.hpp"
#include "interface/UiBridge.hpp"
#include "progression/DifficultyRules.hpp"
#include "progression/death/DeathPenaltyResult.hpp"
#include "progression/death/DeathPenaltySystem.hpp"
#include "progression/death/LegacyAndScarSystem.hpp"
#include "progression/bestiary/BestiaryRuntimeProgress.hpp"
#include "progression/blessing/BlessingSystem.hpp"
#include "combat/loot/LootGenerator.hpp"
#include "combat/reward/CombatRewardSystem.hpp"
#include "interface/menu/potions/CombatPotionUtils.hpp"
#include "combat/group/CombatGroupBuilder.hpp"
#include "combat/group/CombatLeaderRotationSystem.hpp"
#include "combat/group/TeamEmploymentSystem.hpp"
#include "combat/group/TeamEmploymentMissionSystem.hpp"
#include "combat/group/EmployerTeamRosterSystem.hpp"
#include "combat/group/EmployerTeamDisciplineSystem.hpp"
#include "combat/group/InitiativeSystem.hpp"
#include "combat/group/TurnOrder.hpp"
#include "combat/system/CombatClassSystem.hpp"
#include "combat/summon/SummonCombatSystem.hpp"
#include "combat/summon/SummonControlMode.hpp"
#include "interface/TerminalInterface.hpp"
#include "interface/menu/common/MessageScreen.hpp"
#include "interface/menu/common/PagedMenu.hpp"
#include "interface/model/MenuScreen.hpp"
#include "lore/LegendTriggerSystem.hpp"
#include "item/material/MaterialCatalog.hpp"
#include "item/equipment/EquipmentWeightRules.hpp"

#include <algorithm>
#include <cctype>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include <memory>
#include <numeric>
#include <set>



namespace
{
    using namespace BossPveSupport;

    struct TemporaryClassGuard
    {
        Player& player;
        PlayerClass baseClass;
        bool active;

        TemporaryClassGuard(Player& target)
            : player(target),
              baseClass(
                  target.getType(),
                  target.getMaxHp(),
                  target.getMinDamage(),
                  target.getMaxDamage(),
                  target.getCriticalDamage(),
                  target.getHealingPotionCount(),
                  target.getDamagePotionCount()
              ),
              active(false)
        {
        }

        void markActive()
        {
            active = true;
        }

        ~TemporaryClassGuard()
        {
            if (active)
            {
                int currentHp = player.getHp();
                player.restoreClassState(baseClass, currentHp);
            }
        }
    };

    std::string toLowerAscii(std::string value)
    {
        std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return value;
    }


    int recruitedBossAllyHpPercent(const RecruitedAllyCombatSupport& ally)
    {
        if (ally.maxHp <= 0) return 0;
        return std::clamp(ally.currentHp * 100 / ally.maxHp, 0, 100);
    }

    bool recruitedBossAllyLooksStubborn(const RecruitedAllyCombatSupport& ally)
    {
        const std::string profile = toLowerAscii(ally.trait + " " + ally.job + " " + ally.motivation);
        return profile.find("orgueill") != std::string::npos
            || profile.find("têtu") != std::string::npos
            || profile.find("tetu") != std::string::npos
            || profile.find("berser") != std::string::npos
            || profile.find("fanati") != std::string::npos;
    }

    bool openPlayerBossLeaderRotationMenu(
        Player& player,
        std::vector<RecruitedAllyCombatSupport>& activeAllies,
        std::vector<RecruitedAllyCombatSupport>& reserveAllies,
        Random& random,
        bool& rotationLockedForTurn)
    {
        if (rotationLockedForTurn || activeAllies.empty() || reserveAllies.empty()) return false;

        const int maxSwaps = std::min({2, static_cast<int>(activeAllies.size()), static_cast<int>(reserveAllies.size())});
        MenuScreen countScreen("ROTATION DU CHEF — BOSS", "boss.pve.player_team.leader_rotation.count");
        countScreen.addLine("Tu es le chef de ton équipe personnelle : tu peux sacrifier ton tour pour réorganiser la ligne face au boss.");
        countScreen.addLine("Le ou les membres appelés depuis la réserve n'obtiennent aucun tour gratuit pendant cette même phase.");
        countScreen.addBackOption("Retour", "boss.pve.player_team.leader_rotation.back");
        countScreen.addOption(1, "Échanger 1 membre", "Une place active contre une place de réserve.", true, "boss.pve.player_team.leader_rotation.one");
        countScreen.addOption(2, "Échanger 2 membres", "Deux échanges atomiques pour refaire la ligne en une seule action de chef.", maxSwaps >= 2, "boss.pve.player_team.leader_rotation.two");
        const int requested = TerminalInterface::askMenuChoiceFromOptions(countScreen, "Choisis le nombre d'échanges.");
        Console::clear();
        if (requested <= 0 || requested > maxSwaps) return false;

        std::vector<std::string> outgoingNames;
        std::vector<std::string> incomingNames;
        std::set<std::string> usedOutgoing;
        std::set<std::string> usedIncoming;
        for (int step = 0; step < requested; ++step)
        {
            MenuScreen outScreen("ROTATION BOSS — SORTIE", "boss.pve.player_team.leader_rotation.out");
            outScreen.addBackOption("Annuler toute la rotation", "boss.pve.player_team.leader_rotation.cancel");
            std::vector<std::size_t> outMap;
            int option = 1;
            for (std::size_t i = 0; i < activeAllies.size(); ++i)
            {
                if (usedOutgoing.count(activeAllies[i].name) > 0) continue;
                outMap.push_back(i);
                outScreen.addOption(option++, activeAllies[i].name,
                    activeAllies[i].job + " | PV " + std::to_string(activeAllies[i].currentHp) + "/" + std::to_string(activeAllies[i].maxHp),
                    true, "boss.pve.player_team.leader_rotation.out.member");
            }
            const int outChoice = TerminalInterface::askMenuChoiceFromOptions(outScreen, "Qui recule ?");
            Console::clear();
            if (outChoice <= 0 || outChoice > static_cast<int>(outMap.size())) return false;
            const auto& outgoing = activeAllies[outMap[static_cast<std::size_t>(outChoice - 1)]];

            MenuScreen inScreen("ROTATION BOSS — ENTRÉE", "boss.pve.player_team.leader_rotation.in");
            inScreen.addBackOption("Annuler toute la rotation", "boss.pve.player_team.leader_rotation.cancel");
            std::vector<std::size_t> inMap;
            option = 1;
            for (std::size_t i = 0; i < reserveAllies.size(); ++i)
            {
                if (usedIncoming.count(reserveAllies[i].name) > 0) continue;
                inMap.push_back(i);
                inScreen.addOption(option++, reserveAllies[i].name,
                    reserveAllies[i].job + " | PV " + std::to_string(reserveAllies[i].currentHp) + "/" + std::to_string(reserveAllies[i].maxHp),
                    true, "boss.pve.player_team.leader_rotation.in.member");
            }
            const int inChoice = TerminalInterface::askMenuChoiceFromOptions(inScreen, "Qui entre ?");
            Console::clear();
            if (inChoice <= 0 || inChoice > static_cast<int>(inMap.size())) return false;
            const auto& incoming = reserveAllies[inMap[static_cast<std::size_t>(inChoice - 1)]];

            outgoingNames.push_back(outgoing.name);
            incomingNames.push_back(incoming.name);
            usedOutgoing.insert(outgoing.name);
            usedIncoming.insert(incoming.name);
        }

        // A double rotation is atomic: all refusals are resolved before mutating either vector.
        for (int step = 0; step < requested; ++step)
        {
            auto outIt = std::find_if(activeAllies.begin(), activeAllies.end(), [&](const auto& a) { return a.name == outgoingNames[step]; });
            auto inIt = std::find_if(reserveAllies.begin(), reserveAllies.end(), [&](const auto& a) { return a.name == incomingNames[step]; });
            if (outIt == activeAllies.end() || inIt == reserveAllies.end()) return false;
            const int refusalHp = std::min(recruitedBossAllyHpPercent(*outIt), recruitedBossAllyHpPercent(*inIt));
            const int loyalty = std::min(
                RecruitedAllyCombatRoster::relationshipScore(player, outIt->name),
                RecruitedAllyCombatRoster::relationshipScore(player, inIt->name));
            if (CombatLeaderRotationSystem::refusesRotation(
                    refusalHp, loyalty, recruitedBossAllyLooksStubborn(*outIt) || recruitedBossAllyLooksStubborn(*inIt), random))
            {
                rotationLockedForTurn = true;
                MessageScreen::show(
                    "ROTATION REFUSÉE",
                    "boss.pve.player_team.leader_rotation.refused",
                    {
                        "Un membre en état critique refuse brièvement le changement.",
                        "Ton tour n'est pas consommé, mais tu ne peux pas relancer Rotation avant ton prochain tour.",
                        "Tu peux encore effectuer ton action normale contre le boss."
                    },
                    false);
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
            lines.push_back("- " + outgoingNames[step] + " recule ; " + incomingNames[step] + " prend sa place.");
        }
        lines.push_back("Ton tour de chef est consommé. Le boss conserve sa prochaine phase normale.");
        lines.push_back("Toute recrue venant d'entrer attend sa prochaine vraie fenêtre d'action : aucun tour gratuit.");
        player.recordCanonicalEvent(
            "rotations_tactiques_alliees_boss",
            "chef:" + player.getName(),
            player.getName() + " sacrifie son tour face à un boss pour " + std::to_string(requested) + " rotation(s) tactique(s).",
            requested);
        MessageScreen::show("ROTATION DU CHEF — BOSS", "boss.pve.player_team.leader_rotation.success", lines, false);
        return true;
    }

    bool tryBossLethalRecruitedTeamRescue(
        Player& player,
        const std::vector<RecruitedAllyCombatSupport>& activeAllies,
        const std::vector<RecruitedAllyCombatSupport>& reserveAllies,
        Random& random,
        const std::string& contextId)
    {
        const LethalTeamRescueResult rescue = LethalTeamRescueSystem::tryRecruitedTeamRescue(
            player, activeAllies, reserveAllies, random, contextId);
        if (!rescue.teamPresent) return false;

        std::vector<std::string> lines;
        lines.push_back(player.getName() + " est au bord de la mort. La suite a été résolue : seuls les alliés encore debout peuvent maintenant tenter le sauvetage.");
        if (rescue.hasCapableRescuer)
        {
            lines.push_back(rescue.rescuerName + " connaît réellement les gestes/soins nécessaires pour tenter de te ramener.");
        }
        else
        {
            lines.push_back(rescue.rescuerName + " n'a pas de compétence de réanimation : seule une stabilisation ou un transport d'urgence reste possible.");
        }
        lines.push_back("Chance de survie : " + std::to_string(rescue.survivalChancePercent) + "% | jet " + std::to_string(rescue.roll) + "/100.");
        lines.push_back(rescue.survived
            ? "La tentative réussit : la mort définitive est évitée, mais le boss n'est pas validé par ce sauvetage."
            : "La tentative échoue : la mort définitive reprend son cours normal.");
        showBossPveLines("SAUVETAGE LÉTAL D'ÉQUIPE", "boss.lethal.team_rescue." + contextId, lines);
        return rescue.survived;
    }

    bool tryBossFirstLethalSpiritResistance(
        Player& player,
        Random& random,
        const std::string& contextId)
    {
        const LethalSpiritResistanceResult spirit = LethalSpiritResistanceSystem::tryFirstLethalResistance(
            player, random, contextId.c_str());
        if (!spirit.consumed) return false;
        DeathPenaltySystem::displayLethalSpiritResistance(spirit);
        return spirit.survived;
    }

    RecruitedAllyBossPostKoOutcome simulateBossTeamAfterPlayerDownWithSpecialRules(
        Player& player,
        Boss& boss,
        std::vector<RecruitedAllyCombatSupport>& recruitedAllies,
        std::vector<RecruitedAllyCombatSupport>& reserveRecruitedAllies,
        Random& random,
        DifficultyMode difficulty,
        bool& hitogamiAlreadyRevived,
        const std::string& contextId)
    {
        RecruitedAllyBossPostKoOutcome teamOutcome;
        if (recruitedAllies.empty() && reserveRecruitedAllies.empty()) return teamOutcome;

        showBossPveLines(
            "CHEF À TERRE",
            "boss.pve.player.down.team_continues." + contextId,
            {
                "Ta vision décroche. Le combat ne s'arrête pas forcément avec toi.",
                "Les places libérées peuvent être reprises par la réserve, jusqu'à trois alliés non invoqués pendant ton inconscience.",
                "Le moteur continue le combat sans t'afficher des actions que ton personnage ne peut pas voir.",
                "Pour une mort définitive, seuls les alliés encore debout à la fin pourront ensuite tenter de te sauver."
            },
            false
        );

        const bool allowBossDefeatByAllies = boss.getBossId() != 27;
        teamOutcome = simulateRecruitedAlliesAfterPlayerDownAgainstBoss(
            player, boss, recruitedAllies, reserveRecruitedAllies, random, allowBossDefeatByAllies);

        // Hitogami conserve sa seconde vie même si les compagnons font tomber sa première barre.
        if (teamOutcome.bossDefeated && boss.getBossId() == 19 && !hitogamiAlreadyRevived)
        {
            maybeReviveHitogamiOnce(boss, hitogamiAlreadyRevived, difficulty, false);
            teamOutcome.bossDefeated = boss.isDead();
            if (!boss.isDead() && teamOutcome.playerRecovered)
            {
                for (RecruitedAllyCombatSupport& ally : recruitedAllies)
                {
                    ally.postKoObservedFinalOutcome = false;
                }
                for (RecruitedAllyCombatSupport& ally : reserveRecruitedAllies)
                {
                    ally.postKoObservedFinalOutcome = false;
                }
                RecruitedAllyBossPostKoOutcome secondPhase = simulateRecruitedAlliesAfterPlayerDownAgainstBoss(
                    player, boss, recruitedAllies, reserveRecruitedAllies, random, true, teamOutcome.simulatedRounds);
                teamOutcome.bossDefeated = secondPhase.bossDefeated;
                teamOutcome.playerRecovered = secondPhase.playerRecovered;
                teamOutcome.simulatedRounds += secondPhase.simulatedRounds;
                teamOutcome.reserveEntries += secondPhase.reserveEntries;
                teamOutcome.alliesFallen += secondPhase.alliesFallen;
                for (const auto& participant : secondPhase.participants)
                {
                    auto existing = std::find_if(teamOutcome.participants.begin(), teamOutcome.participants.end(), [&](const auto& current) {
                        return current.name == participant.name;
                    });
                    if (existing == teamOutcome.participants.end())
                        teamOutcome.participants.push_back(participant);
                    else if (participant.turnsTaken >= existing->turnsTaken)
                        *existing = participant;
                }
            }
        }

        if (boss.getBossId() == 27)
        {
            // FireFlight est un test personnel : les compagnons peuvent seulement créer une fenêtre
            // d'extraction. Ils ne valident ni son dernier PV ni le test final.
            teamOutcome.bossDefeated = false;
            if (teamOutcome.playerRecovered)
            {
                player.recordCanonicalEvent(
                    "fireflight_extractions_recrues",
                    "jour_" + std::to_string(player.getWorldDaysElapsed()),
                    "Les recrues ont pu extraire le joueur, mais le test final de FireFlight reste personnel.",
                    1
                );
            }
        }

        return teamOutcome;
    }

    void resolveBossLethalGroupDeathSave(
        Player& player,
        const std::vector<Player*>& party,
        Random& random,
        const std::string& contextId)
    {
        if (!player.isDead()) return;

        const LethalTeamRescueResult rescue = LethalTeamRescueSystem::tryHumanPartyRescue(
            player, party, random, contextId);

        std::vector<std::string> lines;
        lines.push_back("Mort définitive en équipe : " + player.getName() + " est au sol.");
        if (rescue.teamPresent)
        {
            if (rescue.hasCapableRescuer)
            {
                lines.push_back(rescue.rescuerName + " a les capacités nécessaires pour tenter un véritable sauvetage de terrain.");
            }
            else
            {
                lines.push_back(rescue.rescuerName + " n'est pas soigneur : il ne peut qu'essayer de stabiliser/transporter le corps vers un secours.");
            }
            lines.push_back("Chance réelle de survie : " + std::to_string(rescue.survivalChancePercent) + "%.");
            lines.push_back("Jet : " + std::to_string(rescue.roll) + "/100.");
            if (rescue.survived)
            {
                lines.push_back(player.getName() + " survit avec " + std::to_string(player.getHp()) + "/" + std::to_string(player.getMaxHp()) + " PV. La mort n'est pas comptée.");
                showBossPveLines("SURVIE EN MORT DÉFINITIVE COOP", "boss.coop.lethal.team_rescue", lines);
                return;
            }
            lines.push_back("La tentative de l'équipe échoue.");
        }
        else
        {
            lines.push_back("Aucun coéquipier encore debout ne peut tenter de te sauver.");
        }

        if (tryBossFirstLethalSpiritResistance(player, random, contextId))
        {
            lines.push_back("L'équipe n'a pas pu te sauver, mais ton esprit refuse de lâcher prise une unique fois.");
            showBossPveLines("RÉSISTANCE SPIRITUELLE", "boss.coop.lethal.spirit", lines);
            return;
        }

        if (BlessingSystem::tryTriggerLethalSurvival(player))
        {
            lines.push_back("L'équipe n'a pas pu te sauver, mais toutes tes bénédictions se consument avant l'effacement définitif.");
            showBossPveLines("SURVIE EN MORT DÉFINITIVE COOP", "boss.coop.lethal.blessing", lines);
            DeathPenaltySystem::displayLethalSurvivalAnomaly();
            return;
        }

        player.recordDeath(true);
        lines.push_back(player.getName() + " ne revient pas : mort définitive enregistrée.");
        showBossPveLines("MORT DÉFINITIVE COOP", "boss.coop.lethal.death", lines);
    }
}


void BossPveMode::run(
    Player& player1,
    Random& random,
    DifficultyMode difficulty,
    DeathRuleMode deathRule
)
{
    player1.resetEscapeOpeningProgress();
    MessageScreen::show(
        "AURA DE BOSS",
        "boss.pve.intro",
        {
            "Vous sentez une aura maléfique autour de vous.",
            "Par chance, votre âme est encore pure.",
            "À mesure que vous avancez, votre force change, comme si l'arène refusait de vous laisser mourir trop vite."
        },
        false
    );

    Console::pauseSeconds(2);

    int bossChoiceType = askBossChoiceType(player1.getName(), false);
    if (bossChoiceType == 0)
    {
        return;
    }

    std::vector<int> visibleBossIds = player1.getUnlockedBossIds();
    std::vector<int> availableBossIds = player1.getAvailableBossIds();
    if (!hasAllInvitationsBeforeFireFlight(player1))
    {
        visibleBossIds.erase(
            std::remove(visibleBossIds.begin(), visibleBossIds.end(), 27),
            visibleBossIds.end()
        );
        availableBossIds.erase(
            std::remove(availableBossIds.begin(), availableBossIds.end(), 27),
            availableBossIds.end()
        );
    }

    if (availableBossIds.empty())
    {
        MessageScreen::show(
            "AUCUN BOSS STABLE",
            "boss.pve.none_available",
            {
                "Aucune entité stable n'est disponible pour le moment.",
                "Affronte d'autres boss ou laisse quelques jours passer pour stabiliser le registre."
            }
        );
        return;
    }

    int bossChoice;

    if (bossChoiceType == 1)
    {
        int index = random.between(0, static_cast<int>(availableBossIds.size()) - 1);
        bossChoice = availableBossIds[index];
    }
    else
    {
        bossChoice = askBossSelectionChoice(
            visibleBossIds,
            availableBossIds,
            player1.getDefeatedBossIds(),
            player1,
            false
        );

        if (bossChoice == 0)
        {
            return;
        }

        if (!player1.isBossUnlocked(bossChoice))
        {
            MessageScreen::show(
                "ENTITÉ INCONNUE",
                "boss.pve.locked_unknown",
                {
                    "Cette entité n'est pas encore détectée dans le registre.",
                    "Un boss vaincu peut provoquer l'apparition d'une nouvelle variation anormale."
                }
            );
            return;
        }

        if (player1.isBossRecentlyDefeated(bossChoice))
        {
            MessageScreen::show(
                "ENTITÉ INSTABLE",
                "boss.pve.recently_defeated",
                {
                    "Cette entité vient d'être affrontée.",
                    "Le registre refuse de la stabiliser tout de suite : affronte deux autres boss avant."
                }
            );
            return;
        }
    }

    if (bossChoice == 27 && !hasAllInvitationsBeforeFireFlight(player1))
    {
        displayFireFlightLockedGate();
        Console::waitForEnter();
        return;
    }

    Boss boss = BossCatalog::createBoss(bossChoice);
    runWithBossInstance(player1, boss, random, difficulty, deathRule, 0);
}

void BossPveMode::resumePendingBoss(
    Player& player1,
    Random& random,
    DifficultyMode difficulty,
    DeathRuleMode deathRule,
    const PendingCombatSnapshot& snapshot
)
{
    if (snapshot.bossId <= 0)
    {
        CombatResumeSystem::clearPendingCombatForActiveSession();
        return;
    }

    Boss boss = CombatResumeSystem::rebuildBossFromSnapshot(snapshot);
    runWithBossInstance(player1, boss, random, difficulty, deathRule, snapshot.turnCount, &snapshot);
}

void BossPveMode::runWithBossInstance(
    Player& player1,
    Boss& boss,
    Random& random,
    DifficultyMode difficulty,
    DeathRuleMode deathRule,
    int startingTurnCount,
    const PendingCombatSnapshot* resumeSnapshot
)
{
    const bool resumedFromCheckpoint = (resumeSnapshot != nullptr);

    // Restores temporary boss-fight disruptions on exit:
    // - Boss #27 (FireFlight) cheat purge ("pour ce combat") restores prior cheat flags after combat
    // - Boss #26 (Oberion) forced unequip re-equips the player's previous gear once the seal lifts
    struct ScopedBossCombatSessionRestorer
    {
        Player& target;
        int targetBossId;
        bool hadGodMode = false;
        bool hadInfiniteConsumables = false;
        bool hadIndestructible = false;
        bool hadEquipmentProtection = false;
        bool hadStorySkip = false;
        bool hadSpecialChallenge = false;
        bool hadWeapon = false;
        std::string weaponPersistentId;
        std::string weaponName;
        bool hadArmor = false;
        std::string armorPersistentId;
        std::string armorName;

        ScopedBossCombatSessionRestorer(Player& p, int bId)
            : target(p), targetBossId(bId)
        {
            hadGodMode = p.isGodModeEnabled();
            hadInfiniteConsumables = p.hasInfiniteConsumables();
            hadIndestructible = p.hasIndestructibleEquipment();
            hadEquipmentProtection = p.hasEquipmentProtection();
            hadStorySkip = p.hasStorySkip();
            hadSpecialChallenge = p.hasSpecialChallengeAccess();
            if (p.hasEquippedWeapon())
            {
                hadWeapon = true;
                weaponPersistentId = p.getEquippedWeapon().getPersistentId();
                weaponName = p.getEquippedWeapon().getName();
            }
            if (p.hasEquippedArmor())
            {
                hadArmor = true;
                armorPersistentId = p.getEquippedArmor().getPersistentId();
                armorName = p.getEquippedArmor().getName();
            }
        }

        ~ScopedBossCombatSessionRestorer()
        {
            target.clearBossEquipmentSeal();
            if (targetBossId == 27 && !target.isDead())
            {
                if (hadGodMode && !target.isGodModeEnabled()) target.enableGodMode();
                if (hadInfiniteConsumables && !target.hasInfiniteConsumables()) target.enableInfiniteConsumables();
                if (hadIndestructible && !target.hasIndestructibleEquipment()) target.enableIndestructibleEquipment();
                if (hadEquipmentProtection && !target.hasEquipmentProtection()) target.enableEquipmentProtection();
                if (hadStorySkip && !target.hasStorySkip()) target.enableStorySkip();
                if (hadSpecialChallenge && !target.hasSpecialChallengeAccess()) target.unlockSpecialChallengeAccess();
            }
            if (targetBossId == 26 && !target.isDead())
            {
                if (hadWeapon && !target.hasEquippedWeapon())
                {
                    const Inventory& inv = target.getInventory();
                    for (int idx = 0; idx < inv.getWeaponCount(); ++idx)
                    {
                        const Weapon& w = inv.getWeapon(idx);
                        if ((!weaponPersistentId.empty() && w.getPersistentId() == weaponPersistentId)
                            || w.getName() == weaponName)
                        {
                            target.equipWeapon(idx);
                            break;
                        }
                    }
                }
                if (hadArmor && !target.hasEquippedArmor())
                {
                    const Inventory& inv = target.getInventory();
                    for (int idx = 0; idx < inv.getArmorCount(); ++idx)
                    {
                        const Armor& a = inv.getArmor(idx);
                        if ((!armorPersistentId.empty() && a.getPersistentId() == armorPersistentId)
                            || a.getName() == armorName)
                        {
                            target.equipArmor(idx);
                            break;
                        }
                    }
                }
            }
        }
    };
    ScopedBossCombatSessionRestorer scopedBossRestorer(player1, boss.getBossId());
    const bool employerMissionAvailableForBoss = TeamEmploymentSystem::hasActiveContract(player1)
        && TeamEmploymentMissionSystem::hasOpenEmployerMission(player1);

    bool employerPlayerStartsBossInReserve = false;
    std::vector<RecruitedAllyCombatSupport> recruitedAllies;
    std::vector<RecruitedAllyCombatSupport> reserveRecruitedAllies;
    if (employerMissionAvailableForBoss)
    {
        const EmployerTeamFormation formation = EmployerTeamRosterSystem::formationFor(player1, true);
        employerPlayerStartsBossInReserve = formation.playerInReserve;
        for (const EmployerTeamMember& member : formation.activeMembers)
            recruitedAllies.push_back(EmployerTeamRosterSystem::toCombatSupport(member));
        for (const EmployerTeamMember& member : formation.reserveMembers)
            reserveRecruitedAllies.push_back(EmployerTeamRosterSystem::toCombatSupport(member));
    }
    else
    {
        recruitedAllies = RecruitedAllyCombatRoster::collectActive(player1);
        reserveRecruitedAllies = RecruitedAllyCombatRoster::collectReserve(player1);
    }
    const bool employerBossTeam = std::any_of(recruitedAllies.begin(), recruitedAllies.end(), [](const RecruitedAllyCombatSupport& ally) {
        return ally.teamOrigin == AllyTeamOrigin::EmployerTeam;
    });
    bool employerPlayerInReserve = employerBossTeam && employerPlayerStartsBossInReserve;
    bool employerPlayerEntryDelayActive = false;
    bool employerPlayerActedAfterReserveStart = !employerPlayerStartsBossInReserve;
    bool employerReserveAssignmentResolved = false;
    int employerBossTeamRound = 0;

    const auto buildArenaResonanceClass = [](const Player& player, bool includeGreenMoonHp) -> PlayerClass
    {
        const int hpPct = 12 + (includeGreenMoonHp ? 12 : 0);
        const int hpBonus = std::max(15, (player.getMaxHp() * hpPct + 50) / 100);
        const int minBonus = std::max(1, (player.getMinDamage() * 12 + 50) / 100);
        const int maxBonus = std::max(2, (player.getMaxDamage() * 12 + 50) / 100);
        const int critBonus = std::max(3, (player.getCriticalDamage() * 12 + 50) / 100);
        return PlayerClass(
            player.getType(),
            player.getMaxHp() + hpBonus,
            player.getMinDamage() + minBonus,
            player.getMaxDamage() + maxBonus,
            player.getCriticalDamage() + critBonus,
            player.getHealingPotionCount(),
            player.getDamagePotionCount()
        );
    };

    const LunarMoonType activeMoon = LunarCycleSystem::activeMoonFor(player1);
    const bool greenMoonActive = (activeMoon == LunarMoonType::SapGreen);
    const int lunarBossBoostPct = LunarCycleSystem::bossStatBoostPercent(player1);
    const int bossRecommendedLevel = BossCatalog::getRecommendedLevel(boss.getBossId());
    const bool arenaResonanceEligible = (player1.getLevel() < bossRecommendedLevel + 5);
    const bool alreadyHasResumedArenaStats = resumedFromCheckpoint
        && resumeSnapshot->leaderMaxHp > 0
        && player1.getMaxHp() >= resumeSnapshot->leaderMaxHp;

    TemporaryClassGuard temporaryClassGuard(player1);
    const PlayerClass arenaBuffedClass = buildArenaResonanceClass(player1, greenMoonActive);

    if (!resumedFromCheckpoint)
    {
        Player simulatedPlayer = player1;
        if (arenaResonanceEligible)
        {
            simulatedPlayer.applyClass(arenaBuffedClass);
        }

        Console::clear();

        BossPowerAnalysis powerAnalysis = analyzeBossPower(simulatedPlayer, boss, difficulty);
        displayBossPowerAnalysis(simulatedPlayer, boss, difficulty, deathRule, powerAnalysis);

        if (!askBossFightConfirmation(powerAnalysis))
        {
            MessageScreen::show(
                "FAILLE REFERMÉE",
                "boss.pve.confirmation.back",
                {
                    "Le registre referme la faille avant qu'elle ne devienne une tombe.",
                    "L'entité reste quelque part dans le brouillard, en attendant que tu sois vraiment prêt."
                }
            );
            return;
        }

        Console::clear();

        // Nettoie d'éventuels statuts résiduels d'un combat précédent avant l'entrée en arène.
        player1.clearAllCombatStatuses();
        LunarCycleSystem::recordLunarNightParticipation(player1);

        if (lunarBossBoostPct > 0)
        {
            boss.scaleCombatStats(100 + lunarBossBoostPct, 100 + lunarBossBoostPct);
            MessageScreen::show(
                "INFLUENCE LUNAIRE SUR LE BOSS",
                "boss.pve.lunar_boost",
                {
                    LunarCycleSystem::moonName(activeMoon) + " (" + LunarCycleSystem::moonColorLabel(activeMoon) + ") renforce aussi " + boss.getName() + " !",
                    "PV et dégâts du boss augmentés de +" + std::to_string(lunarBossBoostPct) + "% pour cette nuit lunaire."
                },
                false
            );
        }
        else if (greenMoonActive)
        {
            boss.scaleCombatStats(112, 100);
            MessageScreen::show(
                "LUNE DE SÈVE DANS L'ARÈNE",
                "boss.pve.green_moon",
                {
                    "La Lune de Sève (Verte) gonfle la vitalité de tous les combattants (+12% PV max et actuels pour toi et " + boss.getName() + ")."
                },
                false
            );
        }

        // L'expédition boss (+3 jours au total : 1 jour de combat + 2 jours d'expédition)
        // n'est décomptée qu'une fois la faille réellement franchie.
        player1.recordCombatStarted();
        player1.advanceWorldDays(2);
        player1.getQuestLog().expireOverdueQuests(player1.getWorldDaysElapsed());
        QuestDeadlineSupport::synchronizeQuestConsequences(player1);

        if (arenaResonanceEligible)
        {
            const int hpBeforeResonance = player1.getHp();
            const int maxHpBeforeResonance = std::max(1, player1.getMaxHp());
            player1.applyClass(arenaBuffedClass);
            temporaryClassGuard.markActive();
            // Maintien strictement proportionnel des PV (jamais de full-heal gratuit si blessé).
            const int targetHp = std::clamp(
                (hpBeforeResonance * player1.getMaxHp() + maxHpBeforeResonance / 2) / maxHpBeforeResonance,
                1,
                player1.getMaxHp()
            );
            if (player1.getHp() > targetHp)
            {
                player1.takeDamage(player1.getHp() - targetHp);
            }

            MessageScreen::show(
                "RÉSONANCE D'ARÈNE",
                "boss.pve.arena_resonance",
                {
                    player1.getName() + ", la salle du boss est saturée de puissance et de mana.",
                    "Tes capacités reçoivent un renfort temporaire (+12% PV et dégâts) le temps du combat, sans modifier ta classe (" + player1.getType() + ").",
                    "Après le combat, cette résonance se dissipera naturellement."
                },
                false
            );
        }
        else
        {
            MessageScreen::show(
                "ENTRÉE DANS L'ARÈNE",
                "boss.pve.arena_no_resonance",
                {
                    player1.getName() + " domine déjà la pression de la salle (+5 niveaux ou plus sur le palier conseillé du boss).",
                    "Aucun renfort temporaire de résonance ne s'applique : tu combats avec tes seules capacités réelles."
                },
                false
            );
        }

        player1.displayStats();
        Console::pauseSeconds(3);

        if (boss.getBossId() == 27)
        {
            boss.revealIdentity();
            displayFireFlightFirstEntrance(player1);
            Console::pauseSeconds(3);
        }

        LegendTriggerSystem::maybeDisplayBossRoomLegend(boss, random);

        MessageScreen::show(
            "PRÉPARATION DU BOSS",
            "boss.pve.preparation",
            {
                "Préparation du boss...",
                boss.getName() + " entre dans l'arène.",
                boss.getName() + " est de type : " + boss.getType() + ".",
                "Fais attention : ce combat pourrait vraiment te coûter cher."
            },
            false
        );
        Console::pauseSeconds(2);
    }
    else
    {
        // Reprise de combat Boss : applique la résonance au maximum UNE fois (jamais de cumul)
        // et restaure exactement les PV sauvegardés dans le checkpoint (zéro full-heal gratuit).
        if (arenaResonanceEligible && !alreadyHasResumedArenaStats)
        {
            player1.applyClass(arenaBuffedClass);
            temporaryClassGuard.markActive();
        }
        if (resumeSnapshot->leaderHp > 0)
        {
            const int targetHp = std::clamp(resumeSnapshot->leaderHp, 1, player1.getMaxHp());
            if (player1.getHp() > targetHp)
            {
                player1.takeDamage(player1.getHp() - targetHp);
            }
            else if (player1.getHp() < targetHp)
            {
                player1.heal(targetHp - player1.getHp());
            }
        }
    }

    if (employerBossTeam && employerPlayerInReserve)
    {
        showBossPveLines(
            "LISTE D'ATTENTE — BOSS DE SERVICE",
            "boss.pve.employer_team.player_reserve.start",
            {
                "Ton chef maintient ton affectation en liste d'attente à l'ouverture de ce boss de service.",
                "Les trois places principales sont occupées par l'escouade : tu observes le combat mais tu n'agis pas encore.",
                "Le chef peut sacrifier son propre tour pour te rappeler sans attendre un KO ; si une place se libère naturellement, tu pourras aussi entrer.",
                "Entrer depuis la réserve ne donne jamais une action gratuite pendant la phase où le changement a lieu."
            },
            false
        );
        // Observer depuis la file d'attente compte comme une vraie rencontre de bestiaire : le
        // joueur peut apprendre en regardant, sans recevoir pour autant un clear ou un kill.
        BestiaryRuntimeProgress::recordEncounter(
            boss.getName(),
            "Boss observé",
            "Boss observé directement depuis la file d'attente d'une escouade employeuse.");
    }

    const std::vector<std::string> recruitedPresence = recruitedAllyBossPresenceLines(recruitedAllies);
    if (!recruitedPresence.empty())
    {
        showBossPveLines(
            "RECRUES ENGAGÉES",
            "boss.pve.recruited_allies.presence",
            recruitedPresence,
            false
        );
        Console::pauseSeconds(1);
    }

    if (player1.getLethalCheatAttemptCount() > 0
        && (boss.getBossId() == 11 || boss.getBossId() == 16 || boss.getBossId() == 26 || boss.getBossId() == 27 || boss.getBossId() == 30 || boss.getBossId() == 36))
    {
        std::vector<std::string> lethalLines;
        if (boss.getBossId() == 11 || boss.getBossId() == 36)
        {
            lethalLines.push_back(boss.getBossId() == 36 ? "La Source de l'Anomalie stabilise ton ancien refus." : "L'Anomalie incline la tête.");
            lethalLines.push_back("Ah. C'était donc toi qui avais essayé de griffer la page depuis une mort définitive.");
        }
        else if (boss.getBossId() == 16)
        {
            lethalLines.push_back("Lexior ouvre un dossier déjà marqué.");
            lethalLines.push_back("Tentative risquée précédemment constatée. Le verdict s'en souvient.");
        }
        else if (boss.getBossId() == 26)
        {
            lethalLines.push_back("L'écho d'Obérion te reconnaît sans colère.");
            lethalLines.push_back("Tu as déjà tenté de séparer la vie de ses conséquences.");
        }
        else if (boss.getBossId() == 27)
        {
            lethalLines.push_back("FireFlight soupire comme quelqu'un qui relit un vieux log.");
            lethalLines.push_back("Ah. C'est toi qui as tenté un code en mort définitive. J'avais laissé une note pour ça.");
        }
        else
        {
            lethalLines.push_back("Moiran déroule un fil déjà taché par une tentative interdite.");
            lethalLines.push_back("Tu as voulu sortir du destin en mort définitive. Le destin a simplement noté ton nom.");
        }
        showBossPveLines("TRACE DE MORT DÉFINITIVE", "boss.pve.lethal_cheat_memory", lethalLines);
    }

    Console::pauseSeconds(3);

    int turn = random.chooseFirstTurn();

    MessageScreen::show(
        "COMBAT BOSS",
        "boss.pve.combat_start",
        {
            "Prépare-toi...",
            "Le combat contre " + boss.getName() + " commence maintenant."
        },
        false
    );
    Console::pauseSeconds(2);

    int playerMaxHpBeforeBossFight = player1.getMaxHp();
    int playerHpBeforeBossFight = player1.getHp();
    int bossCombatTurnCount = std::max(0, startingTurnCount);
    bool hitogamiAlreadyRevived = false;
    bool fireFlightCheatPurgeAt75Done = false;
    int fireFlightMortalRuleBossTurnsRemaining = 0;
    int fireFlightMortalRuleCooldown = 2;
    bool fireFlightMortalRuleKilledPlayer = false;
    bool employerLeaderActedThisPlayerPhase = false;
    bool playerBossRotationLockedForTurn = false;

    auto consumeEmployerBossReserveAssignment = [&]() {
        if (employerReserveAssignmentResolved) return;
        if (EmployerTeamDisciplineSystem::consumeReserveBattle(player1))
        {
            employerReserveAssignmentResolved = true;
        }
    };

    auto callEmployerPlayerIntoOpenBossSlot = [&](const std::string& reason) {
        if (!employerPlayerInReserve) return false;
        const int aliveFrontliners = static_cast<int>(std::count_if(
            recruitedAllies.begin(), recruitedAllies.end(), [](const RecruitedAllyCombatSupport& ally) {
                return ally.currentHp > 0;
            }));
        if (aliveFrontliners > RecruitedAllyCombatRoster::MaxActiveRecruitsWithPlayer) return false;

        employerPlayerInReserve = false;
        employerPlayerEntryDelayActive = false; // La place s'est ouverte pendant la phase ennemie : le prochain tour joueur est normal.
        consumeEmployerBossReserveAssignment();
        player1.recordCanonicalEvent(
            "team_employer_reserve_entries",
            "boss_open_slot_jour_" + std::to_string(player1.getWorldDaysElapsed()),
            "Le joueur entre depuis la liste d'attente du boss après libération réelle d'une place : " + reason + ".",
            1);
        showBossPveLines(
            "PLACE LIBÉRÉE — RAPPEL DU JOUEUR",
            "boss.pve.employer_team.player_reserve.open_slot",
            {
                "Une place principale vient de se libérer dans l'escouade employeuse.",
                "Le chef te rappelle sur la ligne : " + reason + ".",
                "Tu n'obtiens aucun tour bonus ; tu agiras seulement lors de la prochaine phase normale de ton équipe."
            },
            false
        );
        return true;
    };

    auto playBossTurnAgainstEmployerFrontline = [&]() {
        std::vector<std::size_t> aliveIndices;
        for (std::size_t index = 0; index < recruitedAllies.size(); ++index)
        {
            if (recruitedAllies[index].currentHp > 0) aliveIndices.push_back(index);
        }
        if (aliveIndices.empty()) return false;

        const std::size_t chosen = aliveIndices[static_cast<std::size_t>(
            random.between(0, static_cast<int>(aliveIndices.size()) - 1))];
        RecruitedAllyCombatSupport& targetAlly = recruitedAllies[chosen];
        Monster proxyTarget(
            targetAlly.name,
            targetAlly.job.empty() ? std::string("Membre de l'escouade") : targetAlly.job,
            Race::Humain,
            std::max(1, targetAlly.estimatedLevel),
            std::max(1, targetAlly.maxHp),
            1, 1, 1, 0, 0);
        if (targetAlly.currentHp < targetAlly.maxHp)
        {
            proxyTarget.takeDamage(targetAlly.maxHp - std::max(0, targetAlly.currentHp));
        }

        const int beforeHp = proxyTarget.getHp();
        const bool finished = TurnManager::playBossTurn(boss, proxyTarget, random);
        targetAlly.currentHp = std::clamp(proxyTarget.getHp(), 0, targetAlly.maxHp);

        player1.recordCanonicalEvent(
            "team_employer_boss_frontline_pressure",
            targetAlly.persistentMemberId.empty() ? targetAlly.name : targetAlly.persistentMemberId,
            boss.getName() + " cible la ligne employeuse pendant que le joueur est en réserve : "
                + targetAlly.name + " perd " + std::to_string(std::max(0, beforeHp - proxyTarget.getHp())) + " PV.",
            1);

        if (targetAlly.currentHp <= 0)
        {
            const int readyDay = player1.getWorldDaysElapsed() + 3;
            EmployerTeamRosterSystem::setMemberVitals(
                player1, targetAlly.persistentMemberId, 0, false,
                "ko_boss_employeur | ready_day=" + std::to_string(readyDay));
            player1.recordCanonicalEvent(
                "team_employer_members_fallen",
                targetAlly.persistentMemberId,
                targetAlly.name + " tombe en protégeant la ligne face au boss " + boss.getName()
                    + " | retour_estime_jour=" + std::to_string(readyDay),
                1);
            const std::string fallenName = targetAlly.name;
            recruitedAllies.erase(recruitedAllies.begin() + static_cast<std::ptrdiff_t>(chosen));
            callEmployerPlayerIntoOpenBossSlot(fallenName + " est tombé");
        }
        return finished;
    };

    player1.beginChallengeCombatTracking();
    ObservedCombatMemory bossObservedMemory;
    CombatResumeSystem::CombatLockGuard combatResumeLock;

    while (!player1.isDead() && !boss.isDead())
    {
        if (UiBridge::isActive())
        {
            GuiCombatStateSnapshot bossSnap = CombatDisplay::buildDuelSnapshot(
                player1,
                boss,
                "COMBAT DE BOSS",
                turn == 1 ? "Tour du joueur" : "Tour du boss",
                bossCombatTurnCount + 1
            );
            for (const auto& ally : recruitedAllies)
            {
                GuiCombatUnitSnapshot aUnit;
                aUnit.unitId = "boss.ally." + ally.name;
                aUnit.name = ally.name;
                aUnit.type = ally.job;
                aUnit.raceName = ally.race;
                aUnit.side = "Allié";
                aUnit.kind = "Allié";
                aUnit.level = ally.estimatedLevel;
                aUnit.hp = ally.currentHp;
                aUnit.maxHp = ally.maxHp;
                aUnit.dead = ally.currentHp <= 0;
                bossSnap.playerUnits.push_back(aUnit);
            }
            UiBridge::publishCombatState(bossSnap);
        }
        CombatResumeSystem::saveBossCheckpoint(player1, boss, bossCombatTurnCount);
        int aliveAlliesForTurn = 0;
        for (const auto& ally : recruitedAllies)
        {
            if (ally.currentHp > 0) ++aliveAlliesForTurn;
        }
        DndSystem::CombatPartyContextGuard partyContextGuard(aliveAlliesForTurn);
        bool turnFinished = false;

        if (turn == 1)
        {
            bool playerSkippedThisPhase = false;
            if (employerBossTeam && !employerLeaderActedThisPlayerPhase && !boss.isDead())
            {
                ++employerBossTeamRound;
                std::vector<std::string> leaderLines;
                bool playerRecalled = false;
                bool rotated = false;

                if (employerPlayerInReserve)
                {
                    playerRecalled = tryEmployerBossLeaderRecallPlayer(
                        player1, recruitedAllies, reserveRecruitedAllies, random, employerBossTeamRound, leaderLines);
                    if (playerRecalled)
                    {
                        employerPlayerInReserve = false;
                        employerPlayerEntryDelayActive = true;
                        consumeEmployerBossReserveAssignment();
                    }
                }

                if (!playerRecalled)
                {
                    rotated = tryEmployerBossLeaderRotation(
                        player1, recruitedAllies, reserveRecruitedAllies, random, leaderLines);
                }
                if (!playerRecalled && !rotated)
                {
                    playRecruitedAlliesAgainstBoss(
                        player1, boss, recruitedAllies, random, leaderLines, RecruitedAllyBossTurnPhase::LeaderOnly);
                }

                employerLeaderActedThisPlayerPhase = true;
                if (!leaderLines.empty())
                {
                    const std::string title = playerRecalled
                        ? "RAPPEL DU JOUEUR"
                        : (rotated ? "ROTATION DU CHEF" : "OUVERTURE DU CHEF");
                    const std::string screenId = playerRecalled
                        ? "boss.pve.employer_team.player_reserve.rotation_call"
                        : (rotated ? "boss.pve.employer_team.leader_rotation" : "boss.pve.employer_team.leader_first");
                    showBossPveLines(title, screenId, leaderLines, false);
                }
                if (boss.isDead()) break;
            }

            if (employerBossTeam && employerPlayerInReserve)
            {
                playerSkippedThisPhase = true;
                turnFinished = true;
            }
            else if (employerBossTeam && employerPlayerEntryDelayActive)
            {
                playerSkippedThisPhase = true;
                employerPlayerEntryDelayActive = false;
                turnFinished = true;
                showBossPveLines(
                    "ENTRÉE SUR LA LIGNE",
                    "boss.pve.employer_team.player_reserve.entry_delay",
                    {
                        "Tu viens d'être rappelé depuis la réserve.",
                        "Le tour du chef a servi à la rotation : tu ne reçois donc pas une action gratuite dans cette même phase.",
                        "Tu pourras agir à la prochaine phase normale de l'escouade si le combat continue."
                    },
                    false
                );
            }
            else
            {
                bool playerLeaderRotationConsumedTurn = false;
                if (!employerBossTeam && !recruitedAllies.empty() && !reserveRecruitedAllies.empty())
                {
                    MenuScreen leaderScreen("COMMANDE D'ÉQUIPE — BOSS", "boss.pve.player_team.command");
                    leaderScreen.addLine("Tu commandes ton équipe personnelle. Une rotation réussie utilise ton tour mais ne déplace jamais le tour du boss.");
                    leaderScreen.addOption(1, "Agir normalement", "Ouvre ton tour de combat habituel.", true, "boss.pve.player_team.command.act");
                    leaderScreen.addOption(2, "Rotation du chef",
                        playerBossRotationLockedForTurn
                            ? "Une rotation a déjà été refusée pendant ce tour."
                            : "Échange 1 ou 2 recrues actives avec la réserve en sacrifiant ton action.",
                        !playerBossRotationLockedForTurn, "boss.pve.player_team.command.rotate");
                    const int leaderChoice = TerminalInterface::askMenuChoiceFromOptions(leaderScreen, "Choisis ton action de commandement.");
                    Console::clear();
                    if (leaderChoice == 2)
                    {
                        playerLeaderRotationConsumedTurn = openPlayerBossLeaderRotationMenu(
                            player1, recruitedAllies, reserveRecruitedAllies, random, playerBossRotationLockedForTurn);
                    }
                }

                if (playerLeaderRotationConsumedTurn)
                {
                    playerSkippedThisPhase = true;
                    turnFinished = true;
                }
                else
                {
                    const int playerHpBeforeTurn = player1.getHp();
                    const int playerHealingPotionsBeforeTurn = player1.getInventory().countConsumables(ConsumableType::Healing);
                    const int playerManaBeforeTurn = player1.getMana();
                    const int bossHpBeforeTurn = boss.getHp();
                    turnFinished = TurnManager::playHumanTurn(
                        player1,
                        boss,
                        random,
                        BOSS_POTION_HEAL_AMOUNT,
                        BOSS_POTION_DAMAGE_BONUS
                    );
                    if (turnFinished && !boss.isDead())
                    {
                        std::string adaptationLine;
                        const bool usedHealingPotionThisTurn =
                            player1.getInventory().countConsumables(ConsumableType::Healing) < playerHealingPotionsBeforeTurn
                            && player1.getHp() > playerHpBeforeTurn;
                        if (usedHealingPotionThisTurn)
                        {
                            adaptationLine = AdaptiveBossLearningSystem::observePlayerAction(
                                bossObservedMemory, boss.getName(), ObservedPlayerHabit::HealingPotion);
                        }
                        else if (player1.isInDefensePosture())
                        {
                            adaptationLine = AdaptiveBossLearningSystem::observePlayerAction(
                                bossObservedMemory, boss.getName(), ObservedPlayerHabit::DefensePosture);
                        }
                        else if (player1.getMana() < playerManaBeforeTurn)
                        {
                            adaptationLine = AdaptiveBossLearningSystem::observePlayerAction(
                                bossObservedMemory, boss.getName(), ObservedPlayerHabit::MagicCast);
                        }
                        else if (boss.getHp() < bossHpBeforeTurn)
                        {
                            adaptationLine = AdaptiveBossLearningSystem::observePlayerAction(
                                bossObservedMemory, boss.getName(), ObservedPlayerHabit::DirectMeleeStrike);
                        }

                        if (!adaptationLine.empty())
                        {
                            if (bossObservedMemory.learnedAcBonusThisTurn > 0)
                            {
                                boss.startDefensePosture(8, 2, "Adaptation tactique");
                            }
                            showBossPveLines(
                                "ADAPTATION DU BOSS",
                                "boss.pve.adaptive_learning",
                                {adaptationLine},
                                false
                            );
                        }
                    }
                    if (turnFinished && employerPlayerStartsBossInReserve)
                    {
                        employerPlayerActedAfterReserveStart = true;
                    }
                }
            }

            if (turnFinished)
            {
                ++bossCombatTurnCount;
                if (!boss.isDead() && !recruitedAllies.empty())
                {
                    std::vector<std::string> allyTurnLines;
                    playRecruitedAlliesAgainstBoss(
                        player1,
                        boss,
                        recruitedAllies,
                        random,
                        allyTurnLines,
                        employerBossTeam ? RecruitedAllyBossTurnPhase::NonLeaderOnly : RecruitedAllyBossTurnPhase::All
                    );
                    if (!allyTurnLines.empty())
                    {
                        showBossPveLines(
                            "TOUR DES RECRUES",
                            "boss.pve.recruited_allies.turn",
                            allyTurnLines,
                            false
                        );
                    }
                }
                if (!playerSkippedThisPhase)
                {
                    maybeTriggerFireFlightCheatPurgeAtSeventyFive(boss, player1, fireFlightCheatPurgeAt75Done);
                }
                maybeReviveHitogamiOnce(boss, hitogamiAlreadyRevived, difficulty);
                TurnManager::checkBossDecryption(boss);
                boss.reduceUltimateCooldown();
                turn = 2;
            }
        }
        else
        {
            const bool playerIsPrimaryBossTarget = !(employerBossTeam && employerPlayerInReserve);
            if (playerIsPrimaryBossTarget)
            {
                maybeStartFireFlightMortalRuleWindow(
                    boss,
                    random,
                    fireFlightMortalRuleBossTurnsRemaining,
                    fireFlightMortalRuleCooldown,
                    bossCombatTurnCount,
                    false,
                    player1.getName()
                );
            }
            const bool fireFlightMortalRuleActiveForThisBossTurn = playerIsPrimaryBossTarget
                && fireFlightMortalRuleBossTurnsRemaining > 0;
            if (fireFlightMortalRuleActiveForThisBossTurn && boss.getBossId() == 27)
            {
                showBossPveLines(
                    "MARQUE ACTIVE",
                    "boss.fireflight.mortal_mark.pressure",
                    {
                        "La marque de FireFlight reste accrochée au registre : mourir maintenant veut dire disparaître pour de vrai.",
                        "FireFlight : \"Tu peux attaquer. Tu peux te soigner. Tu peux paniquer. Je regarde seulement ce que tu choisis.\""
                    },
                    false
                );
            }

            if (employerBossTeam && employerPlayerInReserve)
            {
                if (std::none_of(recruitedAllies.begin(), recruitedAllies.end(), [](const RecruitedAllyCombatSupport& ally) { return ally.currentHp > 0; }))
                {
                    callEmployerPlayerIntoOpenBossSlot("la ligne principale n'a plus de combattant opérationnel");
                }
            }

            if (employerBossTeam && employerPlayerInReserve)
            {
                turnFinished = playBossTurnAgainstEmployerFrontline();
            }
            else
            {
                turnFinished = TurnManager::playBossTurn(
                    boss,
                    player1,
                    random
                );
            }

            if (fireFlightMortalRuleActiveForThisBossTurn && player1.isDead())
            {
                fireFlightMortalRuleKilledPlayer = true;
            }

            if (turnFinished)
            {
                ++bossCombatTurnCount;
                if (!player1.isDead() && !recruitedAllies.empty())
                {
                    std::vector<std::string> allyPressureLines;
                    applyBossPressureToRecruitedAllies(player1, boss, recruitedAllies, reserveRecruitedAllies, random, allyPressureLines);
                    if (!allyPressureLines.empty())
                    {
                        showBossPveLines(
                            "PRESSION SUR LES RECRUES",
                            "boss.pve.recruited_allies.pressure",
                            allyPressureLines,
                            false
                        );
                    }

                    if (employerBossTeam)
                    {
                        const std::size_t beforeCleanup = recruitedAllies.size();
                        recruitedAllies.erase(
                            std::remove_if(recruitedAllies.begin(), recruitedAllies.end(), [](const RecruitedAllyCombatSupport& ally) {
                                return ally.currentHp <= 0;
                            }),
                            recruitedAllies.end());
                        if (beforeCleanup != recruitedAllies.size() && employerPlayerInReserve)
                        {
                            callEmployerPlayerIntoOpenBossSlot("un collègue est tombé sous la pression de zone du boss");
                        }
                    }
                }
                finishFireFlightMortalRuleBossTurn(
                    fireFlightMortalRuleBossTurnsRemaining,
                    fireFlightMortalRuleCooldown,
                    false
                );
                turn = 1;
                employerLeaderActedThisPlayerPhase = false;
                playerBossRotationLockedForTurn = false;
            }
        }
    }

    if (boss.isDead() && !boss.isIdentityRevealed())
    {
        boss.revealIdentity();
    }

    if (boss.isDead()
        && employerBossTeam
        && employerPlayerStartsBossInReserve
        && !employerPlayerActedAfterReserveStart)
    {
        consumeEmployerBossReserveAssignment();
        player1.clearBossEquipmentSeal();
        player1.finishChallengeCombatTracking(false, true, true, 0);
        TeamEmploymentMissionSystem::progressServiceCombat(player1, 1);

        auto persistEmployerParticipants = [&](std::vector<RecruitedAllyCombatSupport>& participants, const std::string& status) {
            for (RecruitedAllyCombatSupport& ally : participants)
            {
                if (ally.turnsTaken > 0)
                {
                    const int activityScore = ally.damageDealt + ally.healingDone
                        + ally.supportActions * 8 + ally.finishBlows * 15 + ally.turnsTaken * 3;
                    EmployerTeamRosterSystem::recordMemberCombatProgress(
                        player1, ally.persistentMemberId, std::max(1, activityScore / 12));
                }
            }
            persistBossRecruitedAllyVitals(player1, participants, status);
        };
        persistEmployerParticipants(recruitedAllies, "boss_employeur_victoire_equipe");
        persistEmployerParticipants(reserveRecruitedAllies, "reserve_boss_employeur");

        player1.recordCanonicalEvent(
            "boss_finie_par_equipe_employeuse_reserve",
            std::to_string(boss.getBossId()) + ":jour_" + std::to_string(player1.getWorldDaysElapsed()),
            "L'escouade employeuse termine " + boss.getName()
                + " avant que le joueur, initialement en réserve, n'ait pu accomplir une action personnelle.",
            1);
        player1.recordCanonicalEvent(
            "team_employer_reserve_boss_observations",
            std::to_string(boss.getBossId()) + ":jour_" + std::to_string(player1.getWorldDaysElapsed()),
            "Le joueur a assisté au boss " + boss.getName()
                + " depuis la file d'attente sans entrer sur le terrain ; observation directe distincte d'une participation.",
            1);
        player1.recordCanonicalEvent(
            "observations_combat",
            "boss_reserve:" + std::to_string(boss.getBossId()) + ":jour_" + std::to_string(player1.getWorldDaysElapsed()),
            "Observation directe de " + boss.getName() + " depuis la réserve ; aucun kill ni clear personnel associé.",
            1);
        showBossPveLines(
            "VICTOIRE DE L'ESCOUADE — JOUEUR EN RÉSERVE",
            "boss.pve.employer_team.player_reserve.team_victory",
            {
                "L'escouade employeuse abat " + boss.getName() + " avant ta première action personnelle.",
                "Ton affectation de réserve est considérée comme effectuée et le combat de service progresse normalement.",
                "En revanche, ce résultat n'est pas transformé artificiellement en victoire personnelle : aucun clear de boss, titre, XP, butin ou récompense de boss ne t'est accordé.",
                "Le salaire de ton contrat reste géré séparément par l'organisation."
            },
            false
        );
        return;
    }

    CombatDisplay::displayCombatResult(player1, boss);

    player1.clearBossEquipmentSeal();

    if (player1.isDead())
    {
        persistBossRecruitedAllyVitals(player1, recruitedAllies, "boss_defaite");
        player1.finishChallengeCombatTracking(false, true, true, 0);
        player1.recordDefeat();

        applyBossVictoryConsequenceAfterDefeat(
            player1,
            boss,
            random,
            playerMaxHpBeforeBossFight,
            true
        );

        const PlayerDeathImmediateResolution immediateDeath = PlayerDeathResolver::resolveImmediate(
            player1, "boss_" + std::to_string(boss.getBossId()));
        if (immediateDeath.handled)
        {
            showBossPveLines("SACRIFICE D'HESTIA", "boss.pve.hestia_sacrifice", immediateDeath.lines, false);
            return;
        }

        const bool fireFlightTemporaryMortalDeath = fireFlightMortalRuleKilledPlayer && boss.getBossId() == 27;
        if (fireFlightTemporaryMortalDeath)
        {
            showBossPveLines(
                "MORT SOUS RÈGLE MORTELLE",
                "boss.fireflight.mortal_rules.death",
                {
                    "FireFlight referme les doigts, comme s'il avait seulement déplacé un pion.",
                    "La difficulté sauvegardée n'a pas changé, mais cette marque a rendu la mort définitive pour cette chute.",
                    "FireFlight : \"Je ne voulais pas te tuer. Je voulais voir si tu allais jouer pareil quand perdre voulait dire finir.\""
                }
            );
        }

        if (fireFlightTemporaryMortalDeath || DifficultyRules::isPermanentDeath(difficulty, deathRule))
        {
            const std::string lethalContext = fireFlightTemporaryMortalDeath
                ? "fireflight_mortal_rule"
                : "boss_" + std::to_string(boss.getBossId());
            simulateBossTeamAfterPlayerDownWithSpecialRules(
                player1, boss, recruitedAllies, reserveRecruitedAllies, random, difficulty, hitogamiAlreadyRevived,
                lethalContext + "_lethal");

            if (tryBossLethalRecruitedTeamRescue(
                    player1, recruitedAllies, reserveRecruitedAllies, random, lethalContext))
            {
                return;
            }
            if (tryBossFirstLethalSpiritResistance(player1, random, lethalContext))
            {
                std::vector<std::string> scarLines;
                if (LegacyAndScarSystem::maybeRecordScar(player1, ScarTrigger::LethalSpiritSurvival, player1.getLevel(), boss.getName(), scarLines))
                {
                    MessageScreen::show("CICATRICE DU SEUIL", "combat.boss.scar.lethal_threshold", scarLines, false);
                }
                return;
            }
            if (BlessingSystem::tryTriggerLethalSurvival(player1))
            {
                DeathPenaltySystem::displayLethalSurvivalAnomaly();
                return;
            }
            LegacyAndScarSystem::recordLastFatalContext(player1, "Chute face à un boss", boss.getName(), "Arène de boss : " + boss.getName());
            player1.recordDeath(true);
            DeathPenaltySystem::displayLethalDeathCorruption();
            return;
        }

        RecruitedAllyBossPostKoOutcome teamOutcome = simulateBossTeamAfterPlayerDownWithSpecialRules(
            player1, boss, recruitedAllies, reserveRecruitedAllies, random, difficulty, hitogamiAlreadyRevived,
            "boss_" + std::to_string(boss.getBossId()));

        int owedBossEconomyUnits = 0;
        if (teamOutcome.bossDefeated && teamOutcome.playerRecovered)
        {
            CombatReward bossReward = CombatRewardSystem::calculateBossReward(
                boss, difficulty, std::max(0, playerHpBeforeBossFight - player1.getHp()), bossCombatTurnCount + teamOutcome.simulatedRounds);
            std::vector<std::string> hiddenRewardLines;
            const CombatReward playerShare = splitBossRewardWithRecruitedAllies(
                player1, bossReward, teamOutcome.participants, hiddenRewardLines);
            owedBossEconomyUnits = playerShare.getEconomyUnits();
            player1.recordCanonicalEvent(
                "boss_finie_par_recrues",
                std::to_string(boss.getBossId()) + ":jour_" + std::to_string(player1.getWorldDaysElapsed()),
                "Le groupe termine " + boss.getName() + " après la chute du joueur ; aucun titre/clear personnel n'est accordé.",
                1
            );
            player1.recordCanonicalEvent(
                "team_victories_without_personal_clear",
                "boss_" + std::to_string(boss.getBossId()) + ":jour_" + std::to_string(player1.getWorldDaysElapsed()),
                "Victoire de l'équipe contre " + boss.getName() + " pendant l'inconscience du joueur ; aucun clear personnel gratuit.",
                1
            );
        }

        player1.recordDeath();
        {
            std::vector<std::string> scarLines;
            if (LegacyAndScarSystem::maybeRecordScar(player1, ScarTrigger::BossTrauma, player1.getLevel(), boss.getName(), scarLines))
            {
                MessageScreen::show("CICATRICE DE BOSS", "combat.boss.scar.trauma", scarLines, false);
            }
        }
        DeathPenaltyResult deathPenalty = DeathPenaltySystem::applyNonLethalDeathPenalty(
            player1,
            difficulty,
            random
        );

        DeathPenaltySystem::displayNonLethalDeathPenalty(deathPenalty);

        player1.reviveWithHealthPercentage(
            DifficultyRules::getNonLethalRespawnHealthPercentage(difficulty)
        );

        std::vector<std::string> wakeLines;
        if (teamOutcome.playerRecovered)
        {
            const RecruitedAllyAftermathDecision aftermath = RecruitedAllyAftermathSystem::decide(
                player1, teamOutcome.participants, random, "boss_" + std::to_string(boss.getBossId()));
            const int delivered = RecruitedAllyAftermathSystem::deliverPlayerEconomyShare(
                player1, owedBossEconomyUnits, aftermath, "boss_" + std::to_string(boss.getBossId()));

            if (!aftermath.memberName.empty() && aftermath.givesDetailedReport)
            {
                const RecruitedAllyAftermathKnowledgeReport knowledge = RecruitedAllyAftermathSystem::buildKnowledgeReport(
                    aftermath,
                    teamOutcome.participants,
                    teamOutcome.simulatedRounds,
                    teamOutcome.bossDefeated,
                    teamOutcome.bossDefeated ? 1 : 0,
                    teamOutcome.bossDefeated ? 0 : 1
                );
                wakeLines.push_back(aftermath.memberName + " te raconte ce qu'il/elle peut réellement établir après ta chute.");
                wakeLines.insert(wakeLines.end(), knowledge.lines.begin(), knowledge.lines.end());
                player1.recordCanonicalEvent(
                    "rapports_combat_boss_recrues_racontes",
                    "boss_" + std::to_string(boss.getBossId()) + ":jour_" + std::to_string(player1.getWorldDaysElapsed()),
                    aftermath.memberName
                        + " | direct=" + std::to_string(knowledge.directFirstRound) + "-" + std::to_string(knowledge.directLastRound)
                        + " | source_seconde_main=" + (knowledge.secondHandSourceName.empty() ? std::string("aucune") : knowledge.secondHandSourceName)
                        + " | lacune=" + std::string(knowledge.hasUnknownGap ? "oui" : "non"),
                    1
                );
            }
            else if (!aftermath.memberName.empty())
            {
                wakeLines.push_back(aftermath.memberName + " ne souhaite pas détailler la suite du combat. " + aftermath.refusalReason);
            }
            if (owedBossEconomyUnits > 0)
            {
                wakeLines.push_back(aftermath.stealsPlayerShare
                    ? "Part économique : " + aftermath.memberName + " est parti avec ta part du boss : " + Money::formatEconomyUnits(owedBossEconomyUnits) + "."
                    : "Part économique : la somme sécurisée par l'équipe t'est remise : " + Money::formatEconomyUnits(delivered) + ".");
            }
        }

        const RecruitedAllyLootTransportPlan postKoBossLootPlan = (teamOutcome.bossDefeated && teamOutcome.playerRecovered)
            ? RecruitedAllyAftermathSystem::buildLootTransportPlan(teamOutcome.participants, 1, true)
            : RecruitedAllyLootTransportPlan{};
        int postKoBossRemainingCarryUnits = postKoBossLootPlan.availableLootCarryUnits;

        std::vector<std::string> reviveLines = {
            player1.getName() + " reprend connaissance avec " + std::to_string(player1.getHp()) + "/" + std::to_string(player1.getMaxHp()) + " PV.",
            "Même vaincu, tu n'es pas encore sorti du registre des vivants."
        };
        reviveLines.insert(reviveLines.end(), wakeLines.begin(), wakeLines.end());
        if (boss.getBossId() == 27 && teamOutcome.playerRecovered)
        {
            reviveLines.push_back("FireFlight n'est pas validé : tes alliés ont pu te sortir de là, pas réussir ton test personnel à ta place.");
        }
        else if (teamOutcome.bossDefeated)
        {
            reviveLines.push_back("Victoire de l'équipe après ta chute : elle est historisée, mais ce n'est pas un clear personnel pour les titres et le registre.");
        }

        MessageScreen::show(
            "RETOUR À LA VIE",
            "combat.boss.revive",
            reviveLines,
            false
        );

        if (teamOutcome.bossDefeated && teamOutcome.playerRecovered)
        {
            if (boss.getBossId() == 5 && player1.hasGrinkaBossTheftPresent())
            {
                const GrinkaPostKoRecoveryResult grinkaRecovery = recoverGrinkaStashAfterTeamVictory(
                    player1, postKoBossRemainingCarryUnits);
                postKoBossRemainingCarryUnits = grinkaRecovery.remainingCarryUnits;
            }

            LootGenerator::givePostKoRecoveredBossLoot(
                player1, boss, random, difficulty,
                postKoBossRemainingCarryUnits,
                "boss_" + std::to_string(boss.getBossId()));
        }

        return;
    }

    if (boss.isDead())
    {
        if (boss.getBossId() == 27 && !runFireFlightFinalTest(player1, random))
        {
            persistBossRecruitedAllyVitals(player1, recruitedAllies, "fireflight_test_final_echoue");
            player1.finishChallengeCombatTracking(false, true, true, 0);
            player1.recordDefeat();

            const bool fireFlightTemporaryMortalDeath = fireFlightMortalRuleKilledPlayer && boss.getBossId() == 27;
            if (fireFlightTemporaryMortalDeath)
            {
                showBossPveLines(
                    "MORT SOUS RÈGLE MORTELLE",
                    "boss.fireflight.final_test.mortal_rules.death",
                    {
                        "Le test final s'arrête sur la marque que FireFlight avait posée sur toi.",
                        "La difficulté sauvegardée n'a pas changé, mais la marque a rendu cette chute définitive."
                    }
                );
            }

            if (fireFlightTemporaryMortalDeath || DifficultyRules::isPermanentDeath(difficulty, deathRule))
            {
                if (tryBossLethalRecruitedTeamRescue(
                        player1, recruitedAllies, reserveRecruitedAllies, random,
                        fireFlightTemporaryMortalDeath ? "fireflight_final_test" : "boss_final_test_" + std::to_string(boss.getBossId())))
                {
                    return;
                }
                if (tryBossFirstLethalSpiritResistance(
                        player1, random, fireFlightTemporaryMortalDeath ? "fireflight_final_test" : "boss_final_test_" + std::to_string(boss.getBossId())))
                {
                    return;
                }
                if (BlessingSystem::tryTriggerLethalSurvival(player1))
                {
                    DeathPenaltySystem::displayLethalSurvivalAnomaly();
                    return;
                }
                player1.recordDeath(true);
                DeathPenaltySystem::displayLethalDeathCorruption();
                return;
            }

            player1.recordDeath();
            DeathPenaltyResult deathPenalty = DeathPenaltySystem::applyNonLethalDeathPenalty(
                player1,
                difficulty,
                random
            );

            DeathPenaltySystem::displayNonLethalDeathPenalty(deathPenalty);
            player1.reviveWithHealthPercentage(
                DifficultyRules::getNonLethalRespawnHealthPercentage(difficulty)
            );
            return;
        }

        player1.finishChallengeCombatTracking(true, true, true, 1);
        player1.recordVictory();
        player1.recordBossKill();
        player1.recordBossKillByName(boss.getName());
        BestiaryRuntimeProgress::recordKill(
            boss.getName(),
            "Boss",
            boss.getType() + " (niv. conseillé " + std::to_string(BossCatalog::getRecommendedLevel(boss.getBossId())) + "). Entité vaincue en arène."
        );

        grantBossVictoryTitles(player1, boss, false);
        if (player1.getLevel() + 5 <= BossCatalog::getRecommendedLevel(boss.getBossId()))
        {
            player1.grantTitle("L'avertissement était juste décoratif");
            player1.grantTitle("Plus gros que prévu");
        }
        if (player1.getDefeats() >= 1)
        {
            player1.grantTitle("Tu m'avais oublié ?");
            player1.grantTitle("Maintenant je te connais");
        }
        if (player1.getDefeats() >= 2)
        {
            player1.grantTitle("J'avais dit qu'il tomberait");
        }
        if (boss.getBossId() == 27)
        {
            player1.grantTitle("La marque n'a pas suffi");
            player1.grantTitle("Toujours debout");
        }
        if (bossCombatTurnCount >= 4)
        {
            player1.grantTitle("Le boss prend des notes");
        }
        if (player1.getCanonicalJournalRecordCount("observations_combat", boss.getName()) == 0)
        {
            player1.grantTitle("La science attendra");
        }

        bool newEntityDetected = player1.recordBossVictoryInRegistry(boss.getBossId());
        if (LunarCycleSystem::activeMoonFor(player1) == LunarMoonType::PureWhite)
        {
            player1.grantTitle("Défi sous lumière pure");
        }
        {
            const int maxBossId = BossCatalog::getMaximumBossId();
            const std::vector<int>& defeatedIds = player1.getDefeatedBossIds();
            int uniqueOfficialBosses = 0;
            for (int id = 1; id <= maxBossId; ++id)
            {
                if (std::find(defeatedIds.begin(), defeatedIds.end(), id) != defeatedIds.end())
                {
                    ++uniqueOfficialBosses;
                }
            }
            if (maxBossId > 0 && uniqueOfficialBosses >= maxBossId
                && player1.getCanonicalJournalRecordCount("tournoi_objectif", "all_36_bosses_cleared") == 0)
            {
                player1.recordCanonicalEvent(
                    "tournoi_objectif",
                    "all_36_bosses_cleared",
                    VersionInfo::currentDateTimeText(),
                    1
                );
            }
        }

        if (player1.hasActiveCurse("boss_threshold_omen"))
        {
            player1.getInventory().addMaterial(MaterialCatalog::createById("source_defeat_notice", 1));
            MessageScreen::show(
                "TRACE DE SEUIL",
                "boss.threshold_omen.source_defeated",
                {
                    "La victoire laisse une preuve nette : la source liée à un seuil a réellement été affrontée.",
                    "Objet reçu : Note de source vaincue x1.",
                    "Avec un diagnostic total, l'église pourra confirmer la rupture au lieu de sceller au hasard."
                },
                false
            );
        }

        if (newEntityDetected)
        {
            MessageScreen::show(
                "REGISTRE BOSS",
                "boss.registry.new_entity",
                {
                    "Cette première victoire fournit une preuve assez forte pour stabiliser une nouvelle signature.",
                    "Nom : ???",
                    "Statut : prochaine présence inconnue détectée.",
                    "Une seule entrée a été ajoutée. Son identité, son emplacement précis et ses mécaniques restent inconnus."
                },
                false
            );
        }



        if (boss.getBossId() == 4 && player1.hasActiveCurse("lyknir_prey_mark"))
        {
            const int removedCurses = player1.removeCursesLockedByBoss(4);
            if (removedCurses > 0)
            {
                MessageScreen::show(
                    "MARQUE BRISÉE",
                    "boss.lyknir.curse_recovered",
                    {
                        "Récupération : malédiction de chasse rompue",
                        "Boss : Lyknir",
                        "Effet retiré : Marque de proie de Lyknir",
                        "La meute garde le silence. Cette fois, tu n'es plus la proie."
                    },
                    false
                );
            }
        }

        if (boss.getBossId() == 2 && player1.hasZelefCorrosionPresent())
        {
            int recovered = player1.getZelefMaxHpStolen();
            player1.restoreZelefCorrosionLoss();
            const int removedZelefCurses = player1.removeCursesLockedByBoss(2);
            std::vector<std::string> lines = {
                "Récupération : corruption rendue",
                "Boss : Zelef",
                "PV maximum récupérés : " + std::to_string(recovered),
                "Effet retiré : Corrosion présente",
                "Tu fais face au sang noir qui t'avait marqué.",
                "Rends-moi ce que tu m'as pris il y a longtemps."
            };
            if (removedZelefCurses > 0)
            {
                lines.push_back("Trace maudite rompue : Souillure de sang noir de Zelef.");
            }
            MessageScreen::show(
                "CORROSION RENDUE",
                "boss.zelef.corrosion_recovered",
                lines,
                false
            );
        }

        recoverConfiguredBossCurseAfterVictory(player1, boss);

        if (boss.getBossId() == 5 && player1.hasGrinkaBossTheftPresent())
        {
            player1.restoreGrinkaBossTheft();
            MessageScreen::show(
                "BUTIN RÉCUPÉRÉ",
                "boss.grinka.theft_recovered",
                {
                    "Récupération : butin volé rendu",
                    "Boss : Grinka",
                    "Effet retiré : Volé par un boss",
                    "Inventaire : biens volés réinjectés",
                    "Grinka lâche un sac de butin avec un sourire beaucoup moins royal.",
                    "Rends-moi ce que tu m'as pris il y a longtemps."
                },
                false
            );
        }

        CombatReward bossReward = CombatRewardSystem::calculateBossReward(
            boss,
            difficulty,
            std::max(0, playerHpBeforeBossFight - player1.getHp()),
            bossCombatTurnCount
        );
        std::vector<std::string> recruitRewardLines;
        CombatReward playerBossReward = splitBossRewardWithRecruitedAllies(
            player1,
            bossReward,
            recruitedAllies,
            recruitRewardLines
        );
        if (!recruitRewardLines.empty())
        {
            showBossPveLines(
                "PARTAGE AVEC RECRUES",
                "boss.pve.recruited_allies.reward",
                recruitRewardLines,
                false
            );
        }
        persistBossRecruitedAllyVitals(player1, recruitedAllies, "boss_victoire");
        if (player1.getLevel() >= Player::MAX_LEVEL)
        {
            playerBossReward = CombatReward(0, playerBossReward.getEconomyUnits());
        }
        CombatRewardSystem::displayReward(playerBossReward);
        CombatRewardSystem::giveRewardToPlayer(player1, playerBossReward);

        LootGenerator::giveDefeatedBossLoot(player1, boss, random, difficulty);
        {
            std::vector<std::string> bpLines;
            if (DynamicGearAndBlueprintSystem::tryDiscoverBlueprintFromBoss(player1, boss.getBossId(), random, bpLines))
            {
                showBossPveLines("PLAN D'ARTISANAT DÉCOUVERT", "boss.victory.blueprint_discovered", bpLines, false);
            }
        }
    }
}

namespace
{
    bool playDinotofuControlledAllyBossTurn(
        Player& ally,
        std::vector<Player*>& party,
        Boss& boss,
        Random& random,
        int potionHealAmount,
        int potionDamageBonus,
        int& healingDone
    )
    {
        const std::vector<int> potionIndices = CombatPotionUtils::getPotionIndices(
            ally,
            ConsumableType::Healing
        );
        if (!potionIndices.empty())
        {
            Player* criticalTarget = nullptr;
            int lowestRatio = 101;
            for (Player* member : party)
            {
                if (member == nullptr || member == &ally) continue;
                const int ratio = member->isDead()
                    ? 0
                    : (member->getMaxHp() > 0 ? (member->getHp() * 100 / member->getMaxHp()) : 100);
                if ((member->isDead() || ratio <= 35) && ratio < lowestRatio)
                {
                    lowestRatio = ratio;
                    criticalTarget = member;
                }
            }

            if (criticalTarget != nullptr && ally.getInventory().hasConsumable(potionIndices.front()))
            {
                const int consumableIndex = potionIndices.front();
                Consumable potion = ally.getInventory().getConsumable(consumableIndex);
                const bool revivedTarget = criticalTarget->isDead();
                if (revivedTarget)
                {
                    criticalTarget->reviveWithHealthPercentage(1);
                    if (criticalTarget->getHp() <= 0)
                    {
                        criticalTarget->heal(1);
                    }
                }
                const int beforeHealHp = criticalTarget->getHp();
                criticalTarget->heal(potion.getHealingAmountForMaxHp(criticalTarget->getMaxHp()));
                const int actualHeal = std::max(0, criticalTarget->getHp() - beforeHealHp);
                healingDone += actualHeal;
                ally.markHealingThreat();
                ally.recordChallengeCombatAction("ally_consumable");
                if (!ally.hasInfiniteConsumables())
                {
                    ally.getInventory().removeConsumable(consumableIndex);
                }

                MessageScreen::show(
                    "DINOTOFU AUX COMMANDES",
                    "boss.coop.dinotofu_support",
                    {
                        "Dinotofu pilote " + ally.getName() + " et jette une " + potion.getName() + " à " + criticalTarget->getName() + " !",
                        criticalTarget->getName() + " récupère " + std::to_string(actualHeal) + " PV ("
                            + std::to_string(criticalTarget->getHp()) + "/" + std::to_string(criticalTarget->getMaxHp()) + " PV)."
                    },
                    false
                );
                ally.reduceClassSkillCooldown();
                return true;
            }
        }

        MessageScreen::show(
            "DINOTOFU AUX COMMANDES",
            "boss.coop.dinotofu_action",
            {
                "Dinotofu guide " + ally.getName() + " face à " + boss.getName()
                    + " (contrôle temporaire jusqu'à la fin du combat)."
            },
            false
        );

        return TurnManager::playAITurn(ally, boss, random, potionHealAmount, potionDamageBonus, true);
    }

    void runTeamWithBoss(
        std::vector<Player*>& party,
        Boss& boss,
        Random& random,
        DifficultyMode difficulty,
        DeathRuleMode deathRule,
        int potionHealAmount,
        int potionDamageBonus,
        const PendingCombatSnapshot* resumeSnapshot,
        const std::vector<CoopAllyTakeoverMode>& allyTakeoverModes
    )
    {
        if (party.empty() || party[0] == nullptr)
        {
            return;
        }

        Player& leader = *party[0];
        const bool resumedFromCheckpoint = (resumeSnapshot != nullptr);

    // Restores temporary boss-fight disruptions on exit:
    // - Boss #27 (FireFlight) cheat purge ("pour ce combat") restores prior cheat flags after combat
    // - Boss #26 (Oberion) forced unequip re-equips the player's previous gear once the seal lifts
    struct ScopedCoopBossSessionRestorer
    {
        Player* target = nullptr;
        int targetBossId = 0;
        bool hadGodMode = false;
        bool hadInfiniteConsumables = false;
        bool hadIndestructible = false;
        bool hadEquipmentProtection = false;
        bool hadStorySkip = false;
        bool hadSpecialChallenge = false;
        bool hadWeapon = false;
        std::string weaponPersistentId;
        std::string weaponName;
        bool hadArmor = false;
        std::string armorPersistentId;
        std::string armorName;

        ScopedCoopBossSessionRestorer(Player* p, int bId)
            : target(p), targetBossId(bId)
        {
            if (p == nullptr) return;
            hadGodMode = p->isGodModeEnabled();
            hadInfiniteConsumables = p->hasInfiniteConsumables();
            hadIndestructible = p->hasIndestructibleEquipment();
            hadEquipmentProtection = p->hasEquipmentProtection();
            hadStorySkip = p->hasStorySkip();
            hadSpecialChallenge = p->hasSpecialChallengeAccess();
            if (p->hasEquippedWeapon())
            {
                hadWeapon = true;
                weaponPersistentId = p->getEquippedWeapon().getPersistentId();
                weaponName = p->getEquippedWeapon().getName();
            }
            if (p->hasEquippedArmor())
            {
                hadArmor = true;
                armorPersistentId = p->getEquippedArmor().getPersistentId();
                armorName = p->getEquippedArmor().getName();
            }
        }

        void restoreNow()
        {
            if (target == nullptr) return;
            target->clearBossEquipmentSeal();
            if (targetBossId == 27 && !target->isDead())
            {
                if (hadGodMode && !target->isGodModeEnabled()) target->enableGodMode();
                if (hadInfiniteConsumables && !target->hasInfiniteConsumables()) target->enableInfiniteConsumables();
                if (hadIndestructible && !target->hasIndestructibleEquipment()) target->enableIndestructibleEquipment();
                if (hadEquipmentProtection && !target->hasEquipmentProtection()) target->enableEquipmentProtection();
                if (hadStorySkip && !target->hasStorySkip()) target->enableStorySkip();
                if (hadSpecialChallenge && !target->hasSpecialChallengeAccess()) target->unlockSpecialChallengeAccess();
            }
            if (targetBossId == 26 && !target->isDead())
            {
                if (hadWeapon && !target->hasEquippedWeapon())
                {
                    const Inventory& inv = target->getInventory();
                    for (int idx = 0; idx < inv.getWeaponCount(); ++idx)
                    {
                        const Weapon& w = inv.getWeapon(idx);
                        if ((!weaponPersistentId.empty() && w.getPersistentId() == weaponPersistentId)
                            || w.getName() == weaponName)
                        {
                            target->equipWeapon(idx);
                            break;
                        }
                    }
                }
                if (hadArmor && !target->hasEquippedArmor())
                {
                    const Inventory& inv = target->getInventory();
                    for (int idx = 0; idx < inv.getArmorCount(); ++idx)
                    {
                        const Armor& a = inv.getArmor(idx);
                        if ((!armorPersistentId.empty() && a.getPersistentId() == armorPersistentId)
                            || a.getName() == armorName)
                        {
                            target->equipArmor(idx);
                            break;
                        }
                    }
                }
            }
        }
    };
    struct ScopedCoopBossPartyRestorer
    {
        std::vector<ScopedCoopBossSessionRestorer> items;
        ~ScopedCoopBossPartyRestorer()
        {
            for (auto& item : items) item.restoreNow();
        }
    };
    ScopedCoopBossPartyRestorer scopedPartyRestorer;
    for (Player* member : party)
    {
        if (member != nullptr) scopedPartyRestorer.items.emplace_back(member, boss.getBossId());
    }

        std::vector<CoopAllyTakeoverMode> liveModes = allyTakeoverModes;
        if (liveModes.size() < party.size())
        {
            liveModes.resize(party.size(), CoopAllyTakeoverMode::Human);
        }

        auto takeoverModeFor = [&](std::size_t idx) -> CoopAllyTakeoverMode {
            return idx < liveModes.size() ? liveModes[idx] : CoopAllyTakeoverMode::Human;
        };

        std::vector<std::unique_ptr<TemporaryClassGuard>> classGuards;
        std::vector<int> initialHp;
        std::vector<int> initialMaxHp;
        std::vector<BossCoopContribution> contributions(party.size());
        std::vector<std::vector<Summon>> partySummons(party.size());
        std::vector<SummonControlMode> summonControlModes(party.size(), SummonControlMode::Automatic);
        std::vector<int> allyFleeAttempts(party.size(), 0);
        std::vector<Player*> pendingReinforcements(party.size(), nullptr);
        std::vector<int> reinforcementAttempts(party.size(), 0);

        for (std::size_t partyIndex = 0; partyIndex < party.size(); ++partyIndex)
        {
            Player* player = party[partyIndex];
            if (player == nullptr)
            {
                initialHp.push_back(0);
                initialMaxHp.push_back(0);
                continue;
            }

            if (takeoverModeFor(partyIndex) == CoopAllyTakeoverMode::ReinforcementPending)
            {
                // Le joueur en renfort attend hors de la faille pendant 3 tours avant de pouvoir tenter d'entrer.
                pendingReinforcements[partyIndex] = player;
                party[partyIndex] = nullptr;
                initialHp.push_back(player->getHp());
                initialMaxHp.push_back(player->getMaxHp());
                partySummons[partyIndex].clear();
                continue;
            }

            const int coopBossRecommendedLevel = BossCatalog::getRecommendedLevel(boss.getBossId());
            const int expectedResumedMaxHp = resumedFromCheckpoint
                ? (partyIndex == 0
                    ? resumeSnapshot->leaderMaxHp
                    : ((partyIndex - 1) < resumeSnapshot->partyAllies.size()
                        ? resumeSnapshot->partyAllies[partyIndex - 1].maxHp
                        : 0))
                : 0;
            const bool alreadyHasCoopArenaStats = resumedFromCheckpoint
                && expectedResumedMaxHp > 0
                && player->getMaxHp() >= expectedResumedMaxHp;

            if (!resumedFromCheckpoint)
            {
                player->clearAllCombatStatuses();
            }

            if (player->getLevel() < coopBossRecommendedLevel + 5 && !alreadyHasCoopArenaStats)
            {
                const int hpBefore = player->getHp();
                const int maxBefore = std::max(1, player->getMaxHp());
                classGuards.push_back(std::make_unique<TemporaryClassGuard>(*player));
                const int coopHpBonus = std::max(15, (player->getMaxHp() * 12 + 50) / 100);
                const int coopMinBonus = std::max(1, (player->getMinDamage() * 12 + 50) / 100);
                const int coopMaxBonus = std::max(2, (player->getMaxDamage() * 12 + 50) / 100);
                const int coopCritBonus = std::max(3, (player->getCriticalDamage() * 12 + 50) / 100);
                const PlayerClass arenaBuffedClass(
                    player->getType(),
                    player->getMaxHp() + coopHpBonus,
                    player->getMinDamage() + coopMinBonus,
                    player->getMaxDamage() + coopMaxBonus,
                    player->getCriticalDamage() + coopCritBonus,
                    player->getHealingPotionCount(),
                    player->getDamagePotionCount()
                );
                player->applyClass(arenaBuffedClass);
                classGuards.back()->markActive();
                if (!resumedFromCheckpoint)
                {
                    const int propHp = std::clamp((hpBefore * player->getMaxHp() + maxBefore / 2) / maxBefore, 1, player->getMaxHp());
                    if (player->getHp() > propHp)
                    {
                        player->takeDamage(player->getHp() - propHp);
                    }
                }
            }

            if (resumedFromCheckpoint)
            {
                int targetHp = player->getHp();
                if (partyIndex == 0 && resumeSnapshot->leaderHp > 0)
                {
                    targetHp = std::clamp(resumeSnapshot->leaderHp, 1, player->getMaxHp());
                }
                else if (partyIndex > 0 && (partyIndex - 1) < resumeSnapshot->partyAllies.size())
                {
                    targetHp = std::clamp(resumeSnapshot->partyAllies[partyIndex - 1].hp, 0, player->getMaxHp());
                }
                const int missingHp = player->getHp() - targetHp;
                if (missingHp > 0)
                {
                    player->takeDamage(missingHp);
                }
            }

            initialHp.push_back(player->getHp());
            initialMaxHp.push_back(player->getMaxHp());
            if (takeoverModeFor(partyIndex) == CoopAllyTakeoverMode::FleeAndLeave)
            {
                partySummons[partyIndex].clear();
            }
            else
            {
                partySummons[partyIndex] = SummonCombatSystem::createInitialSummonsFor(*player);
            }
        }

        if (!resumedFromCheckpoint)
        {
            Console::clear();

            Player simulatedLeader = leader;
            if (leader.getLevel() < BossCatalog::getRecommendedLevel(boss.getBossId()) + 5)
            {
                simulatedLeader.applyClass(PlayerClass(
                    leader.getType(),
                    leader.getMaxHp() + std::max(15, (leader.getMaxHp() * 12 + 50) / 100),
                    leader.getMinDamage() + std::max(1, (leader.getMinDamage() * 12 + 50) / 100),
                    leader.getMaxDamage() + std::max(2, (leader.getMaxDamage() * 12 + 50) / 100),
                    leader.getCriticalDamage() + std::max(3, (leader.getCriticalDamage() * 12 + 50) / 100),
                    leader.getHealingPotionCount(),
                    leader.getDamagePotionCount()
                ));
            }
            scaleBossForCoop(boss, static_cast<int>(party.size()));
            BossPowerAnalysis powerAnalysis = analyzeBossPower(simulatedLeader, boss, difficulty);
            displayBossPowerAnalysis(simulatedLeader, boss, difficulty, deathRule, powerAnalysis);

            MessageScreen::show(
                "ANALYSE COOP",
                "boss.coop.power_context",
                {
                    "Analyse coop : le boss reste calibré depuis le joueur principal, mais il pourra cibler n'importe quel allié vivant.",
                    "Si un joueur secondaire n'aide presque pas, son registre ne progressera pas vraiment."
                },
                false
            );

            if (!askBossFightConfirmation(powerAnalysis))
            {
                MessageScreen::show(
                    "FAILLE REFERMÉE",
                    "boss.coop.confirmation.back",
                    {"Le groupe recule avant que la faille ne se referme sur lui."}
                );
                return;
            }

            leader.recordCombatStarted();
            leader.advanceWorldDays(2);
            leader.getQuestLog().expireOverdueQuests(leader.getWorldDaysElapsed());
            QuestDeadlineSupport::synchronizeQuestConsequences(leader);

            Console::clear();
        }

        for (Player* player : party)
        {
            if (player != nullptr) player->beginChallengeCombatTracking();
        }

        if (!resumedFromCheckpoint && boss.getBossId() == 27)
        {
            boss.revealIdentity();
            displayFireFlightFirstEntrance(leader);
            Console::pauseSeconds(3);
        }

        if (!resumedFromCheckpoint)
        {
            MessageScreen::show(
                "PRÉPARATION BOSS COOP",
                "boss.coop.preparation",
                {
                    "Préparation du boss coop...",
                    boss.getName() + " entre dans l'arène.",
                    boss.getName() + " est de type : " + boss.getType() + ".",
                    "Chaque joueur a temporairement évolué selon sa classe, puis reviendra à son état réel après le combat.",
                    "Les invocations actives peuvent maintenant aider en boss coop, mais restent en dernière priorité de placement."
                },
                false
            );
            Console::pauseSeconds(1);
        }

        for (std::size_t i = 0; i < party.size(); ++i)
        {
            if (party[i] != nullptr && !partySummons[i].empty())
            {
                SummonCombatSystem::displaySummonArrival(*party[i], partySummons[i]);
                summonControlModes[i] = (takeoverModeFor(i) == CoopAllyTakeoverMode::DinotofuControl)
                    ? SummonControlMode::Automatic
                    : SummonCombatSystem::askPlayerSummonControlMode(*party[i], partySummons[i]);
            }
        }

        int round = resumedFromCheckpoint ? std::max(1, resumeSnapshot->turnCount + 1) : 1;
        int bossCombatTurnCount = resumedFromCheckpoint ? std::max(0, resumeSnapshot->turnCount) : 0;
        int turnsElapsedSinceResume = 0;
        bool hitogamiAlreadyRevived = false;
        bool fireFlightCheatPurgeAt75Done = false;
        int fireFlightMortalRuleBossTurnsRemaining = 0;
        int fireFlightMortalRuleCooldown = 2;
        std::vector<bool> fireFlightMortalRuleDowned(party.size(), false);

        CombatResumeSystem::CombatLockGuard combatResumeLock;

        while (countAliveBossParty(party) > 0 && !boss.isDead())
        {
            if (UiBridge::isActive())
            {
                GuiCombatStateSnapshot coopBossSnap;
                coopBossSnap.screenId = "combat.snapshot.boss_coop";
                coopBossSnap.title = "COMBAT DE BOSS COOP";
                coopBossSnap.phase = "Tour de groupe";
                coopBossSnap.turnNumber = round;
                for (std::size_t pIdx = 0; pIdx < party.size(); ++pIdx)
                {
                    if (party[pIdx] == nullptr) continue;
                    coopBossSnap.playerUnits.push_back(
                        CombatStateSnapshot::fromEntity(*party[pIdx], "Allié", pIdx == 0 ? "Combattant" : "Allié", !party[pIdx]->isDead())
                    );
                }
                for (const auto& summonsVec : partySummons)
                {
                    for (const Summon& s : summonsVec)
                    {
                        if (!s.isDead() && !s.isExpired())
                        {
                            coopBossSnap.playerUnits.push_back(CombatStateSnapshot::fromSummon(s, "Allié", true));
                        }
                    }
                }
                coopBossSnap.enemyUnits.push_back(CombatStateSnapshot::fromEntity(boss, "Adversaire", "Boss", !boss.isDead()));
                UiBridge::publishCombatState(coopBossSnap);
            }
            for (std::size_t i = 1; i < party.size(); ++i)
            {
                Player* waitingAlly = pendingReinforcements[i];
                if (waitingAlly == nullptr) continue;

                if (turnsElapsedSinceResume < CombatResumeSystem::SOLO_RESUME_REINFORCEMENT_DELAY_TURNS)
                {
                    const int remaining = CombatResumeSystem::SOLO_RESUME_REINFORCEMENT_DELAY_TURNS - turnsElapsedSinceResume;
                    showBossPveLines(
                        "RENFORT EN APPROCHE",
                        "boss.coop.reinforcement.approaching." + std::to_string(i + 1),
                        {
                            waitingAlly->getName() + " [J" + std::to_string(i + 1) + "] approche du seuil du boss.",
                            "Encore " + std::to_string(remaining) + " tour(s) avant de pouvoir tenter de rejoindre."
                        },
                        false
                    );
                }
                else
                {
                    const int nextAttempt = reinforcementAttempts[i] + 1;
                    const int joinChance = CombatResumeSystem::computeFleeOrJoinChancePercent(nextAttempt, true);
                    MenuScreen joinScreen(
                        "RENFORT BOSS — " + waitingAlly->getName(),
                        "boss.coop.reinforcement.choice." + std::to_string(i + 1)
                    );
                    joinScreen.addSubtitle("Tour du joueur " + std::to_string(i + 1) + " au seuil du boss");
                    joinScreen.addLine("3 tours se sont écoulés depuis la reprise : " + waitingAlly->getName() + " peut tenter de forcer le seuil de l'arène !");
                    joinScreen.addLine("Essai d'entrée #" + std::to_string(nextAttempt) + " — chances de rejoindre : " + std::to_string(joinChance) + " % (même courbe que la fuite).");
                    joinScreen.addOption(
                        1,
                        "Tenter de rejoindre le combat de boss maintenant (" + std::to_string(joinChance) + " %)",
                        "Tente d'entrer dans l'arène du boss dès ce tour (avec évolution temporaire de classe).",
                        true,
                        "boss.coop.reinforcement.try_join"
                    );
                    joinScreen.addOption(
                        2,
                        "Attendre finalement la fin du combat",
                        waitingAlly->getName() + " reste hors de l'arène et rejoindra le groupe après ce combat.",
                        true,
                        "boss.coop.reinforcement.wait_end"
                    );

                    const int joinChoice = TerminalInterface::askMenuChoiceFromOptions(
                        joinScreen,
                        "Choisis l'action du joueur au seuil du boss."
                    );
                    Console::clear();

                    if (joinChoice == 1)
                    {
                        reinforcementAttempts[i] = nextAttempt;
                        const int roll = random.between(1, 100);
                        if (roll <= joinChance)
                        {
                            const bool allyResonanceEligible = (waitingAlly->getLevel() < BossCatalog::getRecommendedLevel(boss.getBossId()) + 5);
                            if (allyResonanceEligible)
                            {
                                classGuards.push_back(std::make_unique<TemporaryClassGuard>(*waitingAlly));
                                const PlayerClass allyArenaBuff(
                                    waitingAlly->getType(),
                                    waitingAlly->getMaxHp() + std::max(15, (waitingAlly->getMaxHp() * 12 + 50) / 100),
                                    waitingAlly->getMinDamage() + std::max(1, (waitingAlly->getMinDamage() * 12 + 50) / 100),
                                    waitingAlly->getMaxDamage() + std::max(2, (waitingAlly->getMaxDamage() * 12 + 50) / 100),
                                    waitingAlly->getCriticalDamage() + std::max(3, (waitingAlly->getCriticalDamage() * 12 + 50) / 100),
                                    waitingAlly->getHealingPotionCount(),
                                    waitingAlly->getDamagePotionCount()
                                );
                                waitingAlly->applyClass(allyArenaBuff);
                                classGuards.back()->markActive();
                            }
                            waitingAlly->beginChallengeCombatTracking();
                            initialHp[i] = waitingAlly->getHp();
                            initialMaxHp[i] = waitingAlly->getMaxHp();

                            party[i] = waitingAlly;
                            pendingReinforcements[i] = nullptr;
                            liveModes[i] = CoopAllyTakeoverMode::Human;
                            partySummons[i] = SummonCombatSystem::createInitialSummonsFor(*waitingAlly);
                            showBossPveLines(
                                "RENFORT DANS L'ARÈNE !",
                                "boss.coop.reinforcement.joined." + std::to_string(i + 1),
                                {
                                    waitingAlly->getName() + " brise le seuil (essai #" + std::to_string(nextAttempt) + ") et rejoint l'affrontement contre " + boss.getName() + " !",
                                    allyResonanceEligible
                                        ? "La résonance de la salle renforce ses capacités (+12% PV et dégâts) dès son entrée dans l'initiative."
                                        : "Son niveau dépasse déjà le seuil de résonance (+5 niveaux sur le boss) : il entre dans l'initiative avec ses seules capacités réelles."
                                },
                                false
                            );
                            if (!partySummons[i].empty())
                            {
                                SummonCombatSystem::displaySummonArrival(*waitingAlly, partySummons[i]);
                                summonControlModes[i] = SummonCombatSystem::askPlayerSummonControlMode(*waitingAlly, partySummons[i]);
                            }
                        }
                        else
                        {
                            showBossPveLines(
                                "SEUIL FERMÉ",
                                "boss.coop.reinforcement.failed." + std::to_string(i + 1),
                                {
                                    waitingAlly->getName() + " tente de forcer le seuil (essai #" + std::to_string(nextAttempt)
                                        + ", chance " + std::to_string(joinChance) + " %), mais la pression du boss le repousse encore !",
                                    "Il pourra retenter au prochain tour."
                                },
                                false
                            );
                        }
                    }
                    else
                    {
                        pendingReinforcements[i] = nullptr;
                        showBossPveLines(
                            "ATTENTE HORS ARÈNE",
                            "boss.coop.reinforcement.wait." + std::to_string(i + 1),
                            {waitingAlly->getName() + " décide d'attendre la fin du combat et rejoindra le groupe juste après."},
                            false
                        );
                    }
                }
            }

            bool hasActiveSecondary = false;
            for (std::size_t idx = 1; idx < party.size(); ++idx)
            {
                if (party[idx] != nullptr)
                {
                    hasActiveSecondary = true;
                    break;
                }
            }
            if (hasActiveSecondary)
            {
                CombatResumeSystem::saveCoopBossCheckpoint(party, boss, bossCombatTurnCount);
            }
            else
            {
                CombatResumeSystem::saveBossCheckpoint(leader, boss, bossCombatTurnCount);
            }
            DndSystem::CombatPartyContextGuard partyContextGuard(std::max(0, countAliveBossParty(party) - 1));
            MessageScreen::show(
                "TOUR DE GROUPE BOSS",
                "boss.coop.round." + std::to_string(round),
                {
                    "Tour " + std::to_string(round) + ".",
                    boss.getName() + " : " + std::to_string(boss.getHp()) + "/" + std::to_string(boss.getMaxHp()) + " PV.",
                    "Joueurs, invocations et boss agissent maintenant selon une initiative commune."
                },
                false
            );
            displayBossCoopPartyStatus(party, extractBossDownedFlags(contributions));

            InitiativeQueue initiative = InitiativeSystem::buildBossQueue(party, boss, partySummons, random);
            showBossPveLines(
                "ORDRE D'INITIATIVE",
                "boss.coop.initiative." + std::to_string(round),
                InitiativeSystem::buildDisplayLines(initiative)
            );

            for (const InitiativeRoll& entry : initiative.getEntries())
            {
                if (boss.isDead() || countAliveBossParty(party) <= 0) break;

                if (TurnOrder::isPlayer(entry.id))
                {
                    const std::size_t i = static_cast<std::size_t>(std::max(0, entry.slotIndex));
                    if (i >= party.size()) continue;
                    Player* player = party[i];
                    if (player == nullptr || player->isDead()) continue;

                    const CoopAllyTakeoverMode mode = takeoverModeFor(i);
                    if (mode == CoopAllyTakeoverMode::FleeAndLeave)
                    {
                        ++allyFleeAttempts[i];
                        const int attempt = allyFleeAttempts[i];
                        const int fleeChance = CombatResumeSystem::computeFleeOrJoinChancePercent(attempt, true);
                        const int roll = random.between(1, 100);
                        if (roll <= fleeChance)
                        {
                            player->recordEscape();
                            MessageScreen::show(
                                "EXTRACTION DU COMBAT",
                                "boss.coop.ally_flee.success." + std::to_string(i + 1),
                                {
                                    player->getName() + " force enfin une brèche hors de la faille (essai #" + std::to_string(attempt) + ") !",
                                    player->getName() + " se barre de l'arène du boss et te laisse gérer la suite."
                                },
                                false
                            );
                            party[i] = nullptr;
                            partySummons[i].clear();
                        }
                        else
                        {
                            MessageScreen::show(
                                "TENTATIVE DE FUITE",
                                "boss.coop.ally_flee.fail." + std::to_string(i + 1),
                                {
                                    player->getName() + " tente de rompre le seuil pour fuir (essai #" + std::to_string(attempt)
                                        + ", chance " + std::to_string(fleeChance) + " %), mais l'emprise de " + boss.getName() + " le retient encore !",
                                    "Il reste en retrait sans attaquer ni aider : il retentera de fuir au prochain tour."
                                },
                                false
                            );
                        }
                        Console::pauseSeconds(1);
                        continue;
                    }

                    const bool isDinotofuControlled = (mode == CoopAllyTakeoverMode::DinotofuControl);
                    MessageScreen::show(
                        isDinotofuControlled ? "TOUR JOUEUR (DINOTOFU)" : "TOUR JOUEUR",
                        "boss.coop.player_turn",
                        {
                            "Tour de " + player->getName() + " [J" + std::to_string(i + 1)
                            + (isDinotofuControlled ? " — contrôlé par Dinotofu" : "")
                            + "] — initiative " + std::to_string(entry.totalScore) + "."
                        },
                        false
                    );

                    int healingDoneThisTurn = 0;
                    const int bossHpBeforeTurn = boss.getHp();
                    bool finished = false;
                    if (isDinotofuControlled)
                    {
                        finished = playDinotofuControlledAllyBossTurn(
                            *player,
                            party,
                            boss,
                            random,
                            potionHealAmount,
                            potionDamageBonus,
                            healingDoneThisTurn
                        );
                    }
                    else
                    {
                        finished = tryUseBossHealingPotionOnAlly(*player, party, healingDoneThisTurn);
                        while (!finished && !player->isDead() && !boss.isDead())
                        {
                            finished = TurnManager::playHumanTurn(
                                *player,
                                boss,
                                random,
                                potionHealAmount,
                                potionDamageBonus
                            );
                        }
                    }

                    if (finished)
                    {
                        contributions[i].turnsTaken++;
                        contributions[i].damageDealt += std::max(0, bossHpBeforeTurn - boss.getHp());
                        contributions[i].healingDone += healingDoneThisTurn;
                        if (healingDoneThisTurn > 0) contributions[i].supportActions++;
                        ++bossCombatTurnCount;
                        maybeTriggerFireFlightCheatPurgeForParty(boss, party, fireFlightCheatPurgeAt75Done);
                        maybeReviveHitogamiOnce(boss, hitogamiAlreadyRevived, difficulty);
                        TurnManager::checkBossDecryption(boss);
                    }
                }
            else if (TurnOrder::isSummonGroup(entry.id))
            {
                const std::size_t i = static_cast<std::size_t>(std::max(0, entry.slotIndex));
                if (i >= party.size() || i >= partySummons.size()) continue;
                Player* owner = party[i];
                if (owner == nullptr || owner->isDead() || !SummonCombatSystem::hasActiveSummons(partySummons[i])) continue;

                showBossPveLines(
                    "TOUR DES INVOCATIONS",
                    "boss.coop.summon_turn." + std::to_string(i + 1),
                    {entry.label + " agissent à leur propre initiative : " + std::to_string(entry.totalScore) + "."}
                );
                const int before = boss.getHp();
                SummonCombatSystem::playPlayerSummonTurnsAgainstEntity(
                    partySummons[i],
                    boss,
                    random,
                    summonControlModes[i]
                );
                const int summonDamage = std::max(0, before - boss.getHp());
                owner->recordChallengeSummonAction(summonDamage);
                if (summonDamage > 0)
                {
                    contributions[i].supportActions++;
                    contributions[i].damageDealt += summonDamage;
                }
                maybeTriggerFireFlightCheatPurgeForParty(boss, party, fireFlightCheatPurgeAt75Done);
                maybeReviveHitogamiOnce(boss, hitogamiAlreadyRevived, difficulty);
                TurnManager::checkBossDecryption(boss);
            }
            else if (TurnOrder::isBoss(entry.id))
            {
                if (tryBossAttackPartySummon(boss, partySummons, contributions, random))
                {
                    boss.reduceUltimateCooldown();
                    continue;
                }

                Player* target = chooseAliveBossTarget(party, random, &contributions);
                if (target == nullptr) break;

                maybeStartFireFlightMortalRuleWindow(
                    boss,
                    random,
                    fireFlightMortalRuleBossTurnsRemaining,
                    fireFlightMortalRuleCooldown,
                    bossCombatTurnCount,
                    true,
                    "le groupe adverse"
                );
                const bool fireFlightMortalRuleActiveForThisBossTurn = fireFlightMortalRuleBossTurnsRemaining > 0;
                if (fireFlightMortalRuleActiveForThisBossTurn && boss.getBossId() == 27)
                {
                    showBossPveLines(
                        "MARQUE ACTIVE",
                        "boss.fireflight.coop.mortal_mark.pressure",
                        {
                            "La marque de FireFlight couvre encore tout le camp adverse : chaque erreur peut devenir définitive.",
                            "FireFlight : \"Je ne choisis plus une cible. Je veux voir comment un groupe respire quand tout le monde peut tomber pour de vrai.\""
                        },
                        false
                    );
                }
                std::vector<bool> fireFlightMortalRuleDeadBeforeTurn(party.size(), false);
                if (fireFlightMortalRuleActiveForThisBossTurn)
                {
                    for (std::size_t i = 0; i < party.size(); ++i)
                    {
                        fireFlightMortalRuleDeadBeforeTurn[i] = party[i] == nullptr || party[i]->isDead();
                    }
                }

                MessageScreen::show(
                    "TOUR DU BOSS",
                    "boss.coop.boss_turn",
                    {"Tour de " + boss.getName() + " : cible " + target->getName() + " — initiative " + std::to_string(entry.totalScore) + "."},
                    false
                );
                const int targetHpBeforeBossTurn = target->getHp();
                bool bossTurnFinished = false;
                while (!bossTurnFinished && !target->isDead())
                {
                    bossTurnFinished = TurnManager::playBossTurn(boss, *target, random);
                }

                for (std::size_t i = 0; i < party.size(); ++i)
                {
                    if (party[i] == target)
                    {
                        contributions[i].damageTaken += std::max(0, targetHpBeforeBossTurn - target->getHp());
                    }
                    if (fireFlightMortalRuleActiveForThisBossTurn
                        && i < fireFlightMortalRuleDowned.size()
                        && i < fireFlightMortalRuleDeadBeforeTurn.size()
                        && !fireFlightMortalRuleDeadBeforeTurn[i]
                        && party[i] != nullptr
                        && party[i]->isDead())
                    {
                        fireFlightMortalRuleDowned[i] = true;
                    }
                    if (party[i] != nullptr && party[i]->isDead())
                    {
                        contributions[i].wasDowned = true;
                    }
                }
                if (bossTurnFinished)
                {
                    ++bossCombatTurnCount;
                    finishFireFlightMortalRuleBossTurn(
                        fireFlightMortalRuleBossTurnsRemaining,
                        fireFlightMortalRuleCooldown,
                        true
                    );
                }
                boss.reduceUltimateCooldown();
            }
        }
        ++round;
        ++turnsElapsedSinceResume;
    }

    const int aliveAtCombatEnd = countAliveBossParty(party);
    int groupConsumables = 0;
    int groupSkills = 0;
    int groupNonBasic = 0;
    int groupBasic = 0;
    int groupDamageTaken = 0;
    int groupSummonActions = 0;
    int realPartySize = 0;
    for (Player* member : party)
    {
        if (member == nullptr) continue;
        ++realPartySize;
        groupConsumables += member->getChallengeCombatConsumablesUsed();
        groupSkills += member->getChallengeCombatSkillsUsed();
        groupNonBasic += member->getChallengeCombatNonBasicAttacksUsed();
        groupBasic += member->getChallengeCombatBasicAttacksUsed();
        groupDamageTaken += member->getChallengeCombatDamageTaken();
        groupSummonActions += member->getChallengeCombatSummonActions();
    }

    const bool groupVictory = boss.isDead() && aliveAtCombatEnd > 0;
    for (std::size_t i = 0; i < party.size(); ++i)
    {
        Player* member = party[i];
        if (member == nullptr || !member->isChallengeCombatTrackingActive()) continue;
        member->applyChallengeCombatGroupSummary(
            realPartySize,
            aliveAtCombatEnd,
            groupConsumables,
            groupSkills,
            groupNonBasic,
            groupBasic,
            groupDamageTaken,
            groupSummonActions
        );
        const bool participated = i < contributions.size() && contributions[i].turnsTaken > 0;
        member->finishChallengeCombatTracking(groupVictory && participated, true, true, 1);
    }

    if (boss.isDead() && !boss.isIdentityRevealed())
    {
        boss.revealIdentity();
    }

    MessageScreen::show(
        "RÉSULTAT BOSS COOP",
        "combat.boss.coop.result",
        {
            "Résultat : " + std::string(boss.isDead() ? "victoire du groupe" : "défaite du groupe"),
            "Boss : " + boss.getName(),
            "État du boss : " + std::string(boss.isDead() ? "vaincu" : "encore debout"),
            "PV du boss : " + std::to_string(boss.getHp()) + "/" + std::to_string(boss.getMaxHp()),
            "Tours de boss enregistrés : " + std::to_string(bossCombatTurnCount),
            boss.getName() + " : " + std::string(boss.isDead() ? "vaincu" : "encore debout") + "."
        },
        false
    );

    for (Player* player : party)
    {
        if (player != nullptr)
        {
            player->clearBossEquipmentSeal();
        }
    }

    if (!boss.isDead())
    {
        MessageScreen::show(
            "DÉFAITE DU GROUPE",
            "combat.boss.coop.defeat",
            {"Le groupe a été brisé par le boss."},
            false
        );

        for (std::size_t partyIndex = 0; partyIndex < party.size(); ++partyIndex)
        {
            Player* player = party[partyIndex];
            if (player == nullptr) continue;
            player->recordDefeat();
            const int maxHpBeforeFight = partyIndex < initialMaxHp.size() && initialMaxHp[partyIndex] > 0
                ? initialMaxHp[partyIndex]
                : player->getMaxHp();
            applyBossVictoryConsequenceAfterDefeat(
                *player,
                boss,
                random,
                maxHpBeforeFight,
                player == &leader
            );
            if (player->isDead())
            {
                const bool fireFlightTemporaryMortalDeath = partyIndex < fireFlightMortalRuleDowned.size() && fireFlightMortalRuleDowned[partyIndex];
                if (fireFlightTemporaryMortalDeath)
                {
                    showBossPveLines(
                        "MORT SOUS RÈGLE MORTELLE",
                        "boss.fireflight.coop.mortal_rules.death",
                        {
                            player->getName() + " est tombé sous la marque mortelle que FireFlight avait étendue à tout le groupe.",
                            "La difficulté sauvegardée ne change pas, mais cette chute est traitée comme une mort définitive.",
                            "FireFlight : \"Je n'ai pas visé ton nom. J'ai visé votre peur. Toi, tu es celui qui a cédé le premier.\""
                        }
                    );
                }
                if (fireFlightTemporaryMortalDeath || DifficultyRules::isPermanentDeath(difficulty, deathRule))
                {
                    resolveBossLethalGroupDeathSave(*player, party, random, "boss_coop_defaite");
                }
                else
                {
                    player->recordDeath();
                    player->reviveWithHealthPercentage(DifficultyRules::getNonLethalRespawnHealthPercentage(difficulty));
                    showBossPveLines(
                        "RÉVEIL APRÈS DÉFAITE",
                        "boss.coop.defeat.revive",
                        {player->getName() + " est réveillé après la défaite du groupe. Mort comptabilisée."}
                    );
                }
            }
        }
        Console::waitForEnter();
        return;
    }

    CombatReward baseReward = CombatRewardSystem::calculateBossReward(
        boss,
        difficulty,
        std::max(0, initialHp.empty() ? 0 : initialHp[0] - leader.getHp()),
        bossCombatTurnCount
    );

    MessageScreen::show(
        "RÉCOMPENSES INDIVIDUELLES",
        "combat.boss.coop.individual_rewards",
        {"Chaque personnage reçoit selon sa participation, sa survie et son rôle dans le combat."},
        false
    );

    bool atLeastOnePartyMemberDownAtReward = false;
    for (Player* partyMember : party)
    {
        if (partyMember != nullptr && partyMember->isDead())
        {
            atLeastOnePartyMemberDownAtReward = true;
            break;
        }
    }

    for (std::size_t i = 0; i < party.size(); ++i)
    {
        Player* player = party[i];
        if (player == nullptr)
        {
            continue;
        }

        if (player->isDead())
        {
            const bool fireFlightTemporaryMortalDeath = i < fireFlightMortalRuleDowned.size() && fireFlightMortalRuleDowned[i];
            if (fireFlightTemporaryMortalDeath)
            {
                showBossPveLines(
                    "MORT SOUS RÈGLE MORTELLE",
                    "boss.fireflight.coop.reward.mortal_rules.death",
                    {
                        player->getName() + " reste inscrit dans la marque mortelle collective de FireFlight.",
                        "Le réveil non définitif habituel est bloqué : cette chute suit la mort définitive.",
                        "La marque ne cherchait pas un duel loyal : elle voulait faire paniquer tout le camp adverse en même temps."
                    }
                );
            }
            if (fireFlightTemporaryMortalDeath || DifficultyRules::isPermanentDeath(difficulty, deathRule))
            {
                resolveBossLethalGroupDeathSave(*player, party, random, "boss_coop_victoire");
                if (player->isDead())
                {
                    showBossPveLines(
                        "AUCUNE RÉCOMPENSE",
                        "boss.coop.reward.dead",
                        {player->getName() + " reste au sol : aucune récompense supplémentaire après sa chute."}
                    );
                    continue;
                }
            }
            else
            {
                player->recordDeath();
                player->reviveWithHealthPercentage(DifficultyRules::getNonLethalRespawnHealthPercentage(difficulty));
                showBossPveLines(
                    "RÉVEIL APRÈS COMBAT",
                    "boss.coop.reward.revive",
                    {player->getName() + " est réveillé à la fin du combat. La mort est comptabilisée."}
                );
            }
        }

        CombatReward individualReward = buildIndividualBossCoopReward(
            baseReward,
            *player,
            leader,
            contributions[i]
        );

        std::vector<std::string> contributionLines;
        contributionLines.push_back(player->getName() + " :");
        if (contributions[i].turnsTaken <= 0)
        {
            contributionLines.push_back("Participation insuffisante : le registre ne donne presque rien.");
        }
        contributionLines.push_back(
            "Participation boss : tours " + std::to_string(contributions[i].turnsTaken)
            + ", dégâts " + std::to_string(contributions[i].damageDealt)
            + ", soins " + std::to_string(contributions[i].healingDone)
            + ", dégâts encaissés " + std::to_string(contributions[i].damageTaken) + "."
        );
        showBossPveLines("PARTICIPATION BOSS", "boss.coop.reward.contribution", contributionLines);

        if (player->getLevel() >= Player::MAX_LEVEL)
        {
            individualReward = CombatReward(0, individualReward.getEconomyUnits());
        }
        CombatRewardSystem::displayReward(individualReward);
        CombatRewardSystem::giveRewardToPlayer(*player, individualReward);

        if (contributions[i].turnsTaken > 0)
        {
            player->recordVictory();
            player->recordBossKill();
            player->recordBossKillByName(boss.getName());
            BestiaryRuntimeProgress::recordKill(
                boss.getName(),
                "Boss",
                boss.getType() + " (niv. conseillé " + std::to_string(BossCatalog::getRecommendedLevel(boss.getBossId())) + "). Entité vaincue en arène coop."
            );
            grantBossVictoryTitles(*player, boss, true);
            if (player->getLevel() + 5 <= BossCatalog::getRecommendedLevel(boss.getBossId()))
            {
                player->grantTitle("L'avertissement était juste décoratif");
                player->grantTitle("Plus gros que prévu");
            }
            if (boss.getBossId() == 27)
            {
                player->grantTitle("La marque n'a pas suffi");
                player->grantTitle("Toujours debout");
                if (!atLeastOnePartyMemberDownAtReward)
                {
                    player->grantTitle("Tout le monde respire");
                }
            }
            if (!player->isDead() && atLeastOnePartyMemberDownAtReward && player->grantTitle("Dernier debout du groupe"))
            {
                showBossPveLines(
                    "TITRE DE COOP",
                    "boss.coop.title.last_standing",
                    {player->getName() + " obtient le titre : Dernier debout du groupe."}
                );
            }
            bool newEntityDetected = player->recordBossVictoryInRegistry(boss.getBossId());
            if (LunarCycleSystem::activeMoonFor(*player) == LunarMoonType::PureWhite)
            {
                player->grantTitle("Défi sous lumière pure");
            }
            {
                const int maxBossId = BossCatalog::getMaximumBossId();
                const std::vector<int>& defeatedIds = player->getDefeatedBossIds();
                int uniqueOfficialBosses = 0;
                for (int id = 1; id <= maxBossId; ++id)
                {
                    if (std::find(defeatedIds.begin(), defeatedIds.end(), id) != defeatedIds.end())
                    {
                        ++uniqueOfficialBosses;
                    }
                }
                if (maxBossId > 0 && uniqueOfficialBosses >= maxBossId
                    && player->getCanonicalJournalRecordCount("tournoi_objectif", "all_36_bosses_cleared") == 0)
                {
                    player->recordCanonicalEvent(
                        "tournoi_objectif",
                        "all_36_bosses_cleared",
                        VersionInfo::currentDateTimeText(),
                        1
                    );
                }
            }
            if (player->hasActiveCurse("boss_threshold_omen"))
            {
                player->getInventory().addMaterial(MaterialCatalog::createById("source_defeat_notice", 1));
                showBossPveLines(
                    "TRACE DE SEUIL",
                    "boss.coop.threshold_omen.source_defeated",
                    {
                        player->getName() + " reçoit une Note de source vaincue : la victoire de groupe compte comme vraie preuve.",
                        "L'église pourra l'utiliser seulement avec un diagnostic total de la trace concernée."
                    }
                );
            }
            if (newEntityDetected)
            {
                showBossPveLines(
                    "REGISTRE BOSS",
                    "boss.coop.reward.new_entity",
                    {
                        "Registre de " + player->getName() + " : cette première victoire stabilise la prochaine présence inconnue.",
                        "Une seule nouvelle entrée est ajoutée, sous l'identité ???."
                    }
                );
            }



            if (boss.getBossId() == 4 && player->hasActiveCurse("lyknir_prey_mark"))
            {
                int removedCurses = player->removeCursesLockedByBoss(4);
                if (removedCurses > 0)
                {
                    showBossPveLines(
                        "MARQUE BRISÉE",
                        "boss.coop.lyknir.curse_recovered",
                        {player->getName() + " perd la Marque de proie de Lyknir : la victoire de groupe compte vraiment."}
                    );
                }
            }

            if (boss.getBossId() == 2 && player->hasActiveCurse("zelef_black_blood_stain"))
            {
                int removedCurses = player->removeCursesLockedByBoss(2);
                if (removedCurses > 0)
                {
                    showBossPveLines(
                        "SANG NOIR APAISÉ",
                        "boss.coop.zelef.curse_recovered",
                        {player->getName() + " perd la Souillure de sang noir de Zelef : la source a été affrontée en vrai."}
                    );
                }
            }

            recoverConfiguredBossCurseAfterVictory(*player, boss);

            LootGenerator::giveDefeatedBossLoot(*player, boss, random, difficulty);
        }
        else
        {
            showBossPveLines(
                "AUCUN LOOT",
                "boss.coop.reward.no_loot",
                {"Aucun loot de boss : le personnage n'a pas réellement participé."}
            );
        }
    }
    }
}

void BossPveMode::runTeam(
    std::vector<Player*>& party,
    Random& random,
    DifficultyMode difficulty,
    DeathRuleMode deathRule
)
{
    for (Player* member : party)
    {
        if (member != nullptr) member->resetEscapeOpeningProgress();
    }
    if (party.empty() || party[0] == nullptr)
    {
        return;
    }

    Player& leader = *party[0];

    Console::clear();
    MessageScreen::show(
        "BOSS COOP",
        "boss.coop.intro",
        {
            "Joueur principal : " + leader.getName(),
            "Les données de boss, niveau de session et validation d'arène suivent le joueur 1.",
            "Mais l'accès au boss exige que tous les joueurs l'aient débloqué.",
            "Les récompenses resteront individuelles selon participation, niveau et survie."
        }
    );

    int bossChoiceType = askBossChoiceType(leader.getName(), true);
    if (bossChoiceType == 0)
    {
        return;
    }

    std::vector<int> leaderVisibleBossIds = leader.getUnlockedBossIds();
    std::vector<int> leaderAvailableBossIds = leader.getAvailableBossIds();
    if (!hasAllInvitationsBeforeFireFlight(leader))
    {
        leaderVisibleBossIds.erase(
            std::remove(leaderVisibleBossIds.begin(), leaderVisibleBossIds.end(), 27),
            leaderVisibleBossIds.end()
        );
        leaderAvailableBossIds.erase(
            std::remove(leaderAvailableBossIds.begin(), leaderAvailableBossIds.end(), 27),
            leaderAvailableBossIds.end()
        );
    }

    std::vector<int> coopAvailableBossIds;
    for (int id : leaderAvailableBossIds)
    {
        if (isBossUnlockedForWholeParty(party, id))
        {
            coopAvailableBossIds.push_back(id);
        }
    }

    if (coopAvailableBossIds.empty())
    {
        MessageScreen::show(
            "AUCUN BOSS COMMUN",
            "boss.coop.none_available",
            {
                "Aucun boss commun n'est disponible pour ce groupe.",
                "Un joueur secondaire bloque probablement l'accès à tous les boss accessibles au joueur 1.",
                "Faites progresser les registres de boss des personnages secondaires, ou lancez un boss déjà commun."
            }
        );
        return;
    }

    int bossChoice = 0;

    if (bossChoiceType == 1)
    {
        int index = random.between(0, static_cast<int>(coopAvailableBossIds.size()) - 1);
        bossChoice = coopAvailableBossIds[index];
    }
    else
    {
        bossChoice = askBossSelectionChoice(
            leaderVisibleBossIds,
            coopAvailableBossIds,
            leader.getDefeatedBossIds(),
            leader,
            true
        );

        if (bossChoice == 0)
        {
            return;
        }

        if (!leader.isBossUnlocked(bossChoice))
        {
            MessageScreen::show(
                "ENTITÉ INCONNUE",
                "boss.coop.locked_leader_unknown",
                {"Cette entité n'est pas encore détectée dans le registre du joueur principal."}
            );
            return;
        }

        if (leader.isBossRecentlyDefeated(bossChoice))
        {
            MessageScreen::show(
                "ENTITÉ INSTABLE",
                "boss.coop.recently_defeated",
                {
                    "Cette entité vient d'être affrontée par le joueur principal.",
                    "Le registre refuse de la stabiliser tout de suite."
                }
            );
            return;
        }

        if (bossChoice == 27 && !hasAllInvitationsBeforeFireFlight(leader))
        {
            displayFireFlightLockedGate();
            Console::waitForEnter();
            return;
        }

        if (!isBossUnlockedForWholeParty(party, bossChoice))
        {
            displayBossLockForParty(party, bossChoice);
            Console::waitForEnter();
            return;
        }
    }

    Boss boss = BossCatalog::createBoss(bossChoice);
    const std::vector<CoopAllyTakeoverMode> allHuman(party.size(), CoopAllyTakeoverMode::Human);
    runTeamWithBoss(
        party,
        boss,
        random,
        difficulty,
        deathRule,
        BOSS_POTION_HEAL_AMOUNT,
        BOSS_POTION_DAMAGE_BONUS,
        nullptr,
        allHuman
    );
}

void BossPveMode::resumePendingTeamBoss(
    std::vector<Player*>& party,
    Random& random,
    DifficultyMode difficulty,
    DeathRuleMode deathRule,
    const PendingCombatSnapshot& snapshot,
    const std::vector<CoopAllyTakeoverMode>& allyTakeoverModes
)
{
    if (party.empty() || party[0] == nullptr || snapshot.bossId <= 0)
    {
        CombatResumeSystem::clearPendingCombatForActiveSession();
        return;
    }

    for (Player* member : party)
    {
        if (member != nullptr) member->resetEscapeOpeningProgress();
    }

    Boss boss = BossCatalog::createBoss(snapshot.bossId);
    if (snapshot.kind == PendingCombatKind::BossCoop)
    {
        scaleBossForCoop(boss, static_cast<int>(party.size()));
    }
    if (snapshot.bossIdentityRevealed)
    {
        boss.revealIdentity();
    }
    const int missingBossHp = boss.getMaxHp() - std::clamp(snapshot.bossHp, 1, boss.getMaxHp());
    if (missingBossHp > 0)
    {
        boss.takeDamage(missingBossHp);
    }
    while (boss.getHealingPotionCount() > snapshot.bossHealPotions)
    {
        boss.useHealingPotion(0);
    }
    while (boss.getDamagePotionCount() > snapshot.bossDamagePotions)
    {
        boss.consumeDamagePotion();
    }

    runTeamWithBoss(
        party,
        boss,
        random,
        difficulty,
        deathRule,
        BOSS_POTION_HEAL_AMOUNT,
        BOSS_POTION_DAMAGE_BONUS,
        &snapshot,
        allyTakeoverModes
    );
}
