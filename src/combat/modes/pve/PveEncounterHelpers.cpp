// EN: General PvE wave helpers: encounter checks, Bob Maurice ally turns, returning rivals, snapshots, temporary adventurer aid, and rare scavengers.
// FR: Helpers généraux des vagues PvE : vérifications de rencontre, tours alliés de Bob Maurice, rivaux de retour, états d'écran, aide d'aventuriers et charognards rares.

#include "combat/modes/pve/PveEncounterHelpers.hpp"

#include "combat/group/CombatGroupBuilder.hpp"
#include "combat/rival/RivalEmergenceSystem.hpp"
#include "core/Console.hpp"
#include "economy/Money.hpp"
#include "interface/CombatDisplay.hpp"
#include "interface/TerminalInterface.hpp"
#include "interface/menu/common/MessageScreen.hpp"
#include "interface/model/MenuScreen.hpp"
#include "progression/DifficultyRules.hpp"

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

namespace PveModeSupport
{
    int countDefeatedEvolvedMonsters(const EnemyCombatQueue& wave)
    {
        int total = 0;

        for (int i = 0; i < wave.getDefeatedEnemyCount(); ++i)
        {
            if (wave.getDefeatedEnemy(i).isEvolved())
            {
                ++total;
            }
        }

        return total;
    }

    int countLivingEscapeBlockers(
        const Player& player,
        const std::vector<RecruitedAllyCombatSupport>& activeAllies,
        const std::vector<RecruitedAllyCombatSupport>& reserveAllies,
        const std::vector<Summon>& summons)
    {
        int total = player.isDead() ? 0 : 1;
        for (const auto& ally : activeAllies)
        {
            if (ally.currentHp > 0) ++total;
        }
        // The waiting line is physically close to the battlefield in these modes. It can observe
        // and it can also close an escape route even if those members are not currently taking turns.
        for (const auto& ally : reserveAllies)
        {
            if (ally.currentHp > 0) ++total;
        }
        for (const Summon& summon : summons)
        {
            if (!summon.isDead() && !summon.isExpired()) ++total;
        }
        return std::max(1, total);
    }

    bool bobMauriceProtectionQuestActive(const Player& player)
    {
        for (const Quest& quest : player.getQuestLog().getQuests())
        {
            if (quest.id.rfind("bob_maurice_protection_", 0) == 0
                && quest.accepted
                && !quest.completed
                && !quest.turnedIn
                && !quest.failed)
            {
                return true;
            }
        }
        return false;
    }

    void playBobMauriceAlliedTurn(Player& player, EnemyCombatQueue& wave, Random& random)
    {
        if (!bobMauriceProtectionQuestActive(player) || !wave.hasActiveEnemies())
        {
            return;
        }

        std::vector<std::string> lines;

        Monster& bobTarget = wave.getActiveEnemy(0);
        const std::string bobTargetName = bobTarget.getName();
        bobTarget.takeDamage(1);
        lines.push_back("Bob : Hannnn... hummm... hammmm.");
        lines.push_back("Maurice : « Mon collègue Bob a dit qu'il vient d'infliger exactement 1 dégât à " + bobTargetName + ". Il insiste sur le mot exactement. »");
        wave.removeDeadAndReplace();

        if (wave.hasActiveEnemies())
        {
            Monster& mauriceTarget = wave.getActiveEnemy(0);
            const std::string mauriceTargetName = mauriceTarget.getName();
            mauriceTarget.takeDamage(1);
            lines.push_back("Maurice : Huuuhhhhh... hannn... hummm.");
            lines.push_back("Bob : « Maurice demande que son dégât contre " + mauriceTargetName + " soit inscrit séparément. Il en a fait 1 aussi. »");
            wave.removeDeadAndReplace();
        }
        else
        {
            lines.push_back("Maurice : Huuuhhhhh...");
            lines.push_back("Bob : « Maurice demande s'il peut garder son dégât pour plus tard. La réponse est probablement non. »");
        }

        const int effectRoll = random.between(1, 8);
        if (effectRoll == 1)
        {
            const int healed = std::max(2, player.getMaxHp() / 20);
            player.heal(healed);
            lines.push_back("Bob lance une petite fiole correctement étiquetée : tu récupères " + std::to_string(healed) + " PV.");
        }
        else if (effectRoll == 2)
        {
            player.applyElementalWard(2, 15);
            lines.push_back("Maurice renverse une poudre protectrice au bon endroit : protection élémentaire légère pendant 2 tours.");
        }
        else if (effectRoll == 3 && wave.hasActiveEnemies())
        {
            wave.getActiveEnemy(0).applyPoison(2, 1);
            lines.push_back("Une bouteille mal fermée roule sous un ennemi : poison léger pendant 2 tours.");
        }
        else if (effectRoll == 4)
        {
            player.takeDamage(1);
            lines.push_back("Bob te lance une potion. Maurice oublie de préciser qu'elle est encore dans sa bouteille : tu subis 1 dégât.");
        }
        else if (effectRoll == 5 && wave.hasActiveEnemies())
        {
            const int healed = std::max(2, wave.getActiveEnemy(0).getMaxHp() / 25);
            wave.getActiveEnemy(0).heal(healed);
            lines.push_back("Maurice soigne accidentellement l'ennemi actif de " + std::to_string(healed) + " PV. Bob prétend que c'était un test de loyauté.");
        }
        else if (effectRoll == 6)
        {
            player.applyWeakening(1, 10);
            lines.push_back("Une fumée commerciale te pique les yeux : affaiblissement léger pendant 1 tour.");
        }
        else if (effectRoll == 7)
        {
            player.applyRegeneration(2, 2);
            lines.push_back("Le tonique de Maurice fonctionne contre toute attente : régénération légère pendant 2 tours.");
        }
        else
        {
            lines.push_back("Les deux agitent une caisse vide avec conviction. Aucun effet mesurable, mais ils semblent satisfaits.");
        }

        MessageScreen::show(
            "TOUR DE BOB ET MAURICE",
            "combat.pve.bob_maurice.allied_turn",
            lines,
            false
        );
    }

    bool defeatedWaveContainedElite(const EnemyCombatQueue& wave)
    {
        for (int i = 0; i < wave.getDefeatedEnemyCount(); ++i)
        {
            if (wave.getDefeatedEnemy(i).isElite() || wave.getDefeatedEnemy(i).isEvolved())
            {
                return true;
            }
        }
        return false;
    }



    std::string returningRivalDisplayName(const PlayerRivalRecord& rival)
    {
        if (rival.notoriety >= 14 || rival.returns >= 4) return rival.enemyName + " — Némésis";
        if (rival.notoriety >= 10 || rival.returns >= 3) return rival.enemyName + " — Fléau familier";
        if (rival.notoriety >= 6 || rival.returns >= 2) return rival.enemyName + " — Ombre revenue";
        return rival.enemyName + " — Rancune tenace";
    }

    bool maybeAppendReturningRival(Player& player, EnemyCombatQueue& wave, Random& random)
    {
        std::vector<std::string> candidates;
        for (const PlayerRivalRecord& rival : player.getRivalRecords())
        {
            if (!rival.alive || rival.lastSeenDay >= player.getWorldDaysElapsed()) continue;
            const bool localTrace = rival.lastKnownLocationId.empty() || rival.lastKnownLocationId == player.getCurrentCityId();
            const int chance = RivalEmergenceSystem::returnChancePercent(
                localTrace,
                player.hasPassiveSkill("church_oath_rivals"),
                player.hasPassiveSkill("church_oath_memory"),
                rival.returns,
                player.getWorldDaysElapsed() - rival.lastSeenDay
            );
            if (random.between(1, 100) <= chance) candidates.push_back(rival.rivalId);
        }
        if (candidates.empty()) return false;

        const std::string rivalId = candidates[static_cast<std::size_t>(random.between(0, static_cast<int>(candidates.size()) - 1))];
        const PlayerRivalRecord* rival = player.findRival(rivalId);
        if (rival == nullptr || !rival->alive) return false;

        player.recordRivalReturn(rivalId, player.getCurrentCityId());
        rival = player.findRival(rivalId);
        if (rival == nullptr) return false;

        int hp = std::max(8, rival->baseMaxHp + rival->returns * std::max(4, rival->baseMaxHp / 5) + rival->wounds * 2);
        int attack = std::max(2, rival->baseAttack + rival->returns * 2);
        if (rival->temperament == "endurci") hp += std::max(3, rival->baseMaxHp / 8);
        else if (rival->temperament == "calculateur") attack += 2;
        else if (rival->temperament == "traqueur") attack += 1 + rival->returns / 2;
        else if (rival->temperament == "rancunier") attack += std::min(3, rival->wounds);
        Monster returning(
            returningRivalDisplayName(*rival),
            rival->enemyFamily.empty() ? "Rival" : rival->enemyFamily,
            Race::Unknown,
            rival->currentLevel,
            hp,
            std::max(1, attack - 2),
            attack,
            attack + 4,
            rival->returns >= 2 ? 1 : 0,
            rival->returns >= 3 ? 1 : 0,
            false,
            rival->returns >= 2,
            false,
            rival->returns >= 3
        );
        returning.setRivalId(rivalId);
        wave.addWaitingEnemy(returning);

        MessageScreen::show(
            "TRACE FAMILIÈRE",
            "combat.pve.rival.return",
            {
                "Une présence déjà connue suit la rencontre au lieu d'apparaître comme un ennemi anonyme.",
                returning.getName() + " | retour " + std::to_string(rival->returns) + " | niveau " + std::to_string(rival->currentLevel) + ".",
                "Dernière trace connue : " + (rival->lastKnownLocationId.empty() ? std::string("inconnue") : rival->lastKnownLocationId) + ".",
                "Tempérament observé : " + (rival->temperament.empty() ? std::string("survivant prudent") : rival->temperament) + ".",
                rival->visibleMark.empty() ? "Aucune marque physique certaine n'a encore été reconnue." : "Marque reconnue : " + rival->visibleMark + ".",
                "Ce retour existe parce que cet individu a survécu auparavant. Sa mort, elle, restera définitive."
            },
            false
        );
        return true;
    }


    void displayWaveCombatSnapshot(
        const Player& player,
        const EnemyCombatQueue& wave,
        const std::vector<Summon>& summons,
        const std::string& title,
        const std::string& phase,
        int turnNumber,
        bool waitAndClear
    )
    {
        GuiCombatStateSnapshot snapshot = CombatDisplay::buildWaveSnapshot(
            player,
            wave,
            summons,
            title,
            phase,
            turnNumber
        );

        if (!player.isDead())
        {
            snapshot.currentActorName = player.getName();
        }

        CombatDisplay::displayCombatState(snapshot, waitAndClear);
    }

    void showCombatPhaseGate(
        const std::string& title,
        const std::string& screenId,
        const std::vector<std::string>& lines
    )
    {
        MessageScreen::show(title, screenId, lines, false);
        Console::pauseSeconds(1);
    }


    void showPostCombatRouteScreen(
        const std::string& title,
        const std::string& screenId,
        const std::vector<std::string>& lines
    )
    {
        MenuScreen screen(title, screenId);
        screen.addSubtitle("Bilan de route de combat");

        for (const std::string& line : lines)
        {
            screen.addLine(line);
        }

        screen.setDisplayOnlyInput("Résumé affiché sans saisie directe.");
        TerminalInterface::renderMenuScreen(screen, false);
    }


    std::string rareCombatAidGroupName(Random& random)
    {
        const std::vector<std::string> groups = {
            "Les Lanternes de Prunigil",
            "Les Chasseurs du Croc Tordu",
            "Deux Lames et un Chariot",
            "L'Ordo de Pierre",
            "Les Éclats d'Azur"
        };
        return groups[static_cast<std::size_t>(random.between(0, static_cast<int>(groups.size()) - 1))];
    }

    int localJournalCount(const Player& player, const std::string& category, const std::string& key)
    {
        for (const PlayerJournalRecord& record : player.getCanonicalJournalRecords())
        {
            if (record.category == category && record.key == key)
            {
                return record.count;
            }
        }
        return 0;
    }

    std::string extractLabelStringField(const std::string& label, const std::string& fieldName, const std::string& fallback)
    {
        const std::string marker = fieldName + "=";
        const std::size_t pos = label.find(marker);
        if (pos == std::string::npos)
        {
            return fallback;
        }
        const std::size_t start = pos + marker.size();
        std::size_t end = label.find(" | ", start);
        if (end == std::string::npos)
        {
            end = label.size();
        }
        if (end <= start)
        {
            return fallback;
        }
        return label.substr(start, end - start);
    }

    int extractLabelIntField(const std::string& label, const std::string& fieldName, int fallback)
    {
        const std::string marker = fieldName + "=";
        const std::size_t pos = label.find(marker);
        if (pos == std::string::npos)
        {
            return fallback;
        }
        std::size_t start = pos + marker.size();
        std::size_t end = start;
        if (end < label.size() && label[end] == '-')
        {
            ++end;
        }
        while (end < label.size() && std::isdigit(static_cast<unsigned char>(label[end])))
        {
            ++end;
        }
        if (end <= start)
        {
            return fallback;
        }
        try
        {
            return std::stoi(label.substr(start, end - start));
        }
        catch (...)
        {
            return fallback;
        }
    }

    unsigned int stableAllyHash(const std::string& seed)
    {
        unsigned int hash = 2166136261u;
        for (unsigned char c : seed)
        {
            hash ^= c;
            hash *= 16777619u;
        }
        return hash;
    }

    int recruitedAllyRespawnHealthPercent(DifficultyMode difficulty)
    {
        return std::clamp(DifficultyRules::getNonLethalRespawnHealthPercentage(difficulty), 1, 100);
    }

    std::string recruitedAllyRankName(int index)
    {
        static const std::vector<std::string> ranks = {"F", "E", "D", "C", "B", "A", "S"};
        index = std::clamp(index, 0, static_cast<int>(ranks.size()) - 1);
        return ranks[static_cast<std::size_t>(index)];
    }


    std::string lowerCopy(std::string text)
    {
        std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        return text;
    }


    TemporaryAdventurerSupport maybeTriggerRareAdventurerCombatAid(Player& player, EnemyCombatQueue& wave, Random& random)
    {
        TemporaryAdventurerSupport support;
        if (!wave.hasActiveEnemies())
        {
            return support;
        }

        const int roll = random.between(1, 1000);
        if (roll > 18)
        {
            return support;
        }

        support.active = true;
        support.groupName = rareCombatAidGroupName(random);
        support.remainingTurns = random.between(1, 2);
        support.initiativeSlot = 2;

        const int targetIndex = random.between(0, wave.getActiveEnemyCount() - 1);
        Monster& target = wave.getActiveEnemy(targetIndex);
        const int aidDamage = std::max(4, player.getLevel() * 2 + random.between(2, 6));
        target.takeDamage(aidDamage);
        wave.removeDeadAndReplace();

        const bool healHelp = player.getHp() < player.getMaxHp();
        const int healAmount = healHelp ? std::max(3, player.getMaxHp() / 14) : 0;
        if (healAmount > 0)
        {
            player.heal(healAmount);
        }

        player.recordCanonicalEvent("aides_rares_groupes_combat", support.groupName, support.groupName + " intervient pendant un combat PvE");
        player.recordCanonicalEvent("alliés_temporaires_combat", support.groupName, support.groupName + " agit brièvement avec initiative limitée");
        MessageScreen::show(
            "AIDE RARE D'AVENTURIERS",
            "combat.pve.rare_adventurer_aid",
            {
                "Événement très rare : " + support.groupName + " passent près du combat.",
                "Ils rejoignent temporairement la file alliée : initiative limitée après le joueur et les invocations, avant les ennemis.",
                "Impact d'arrivée : " + std::to_string(aidDamage) + " dégâts infligés à une cible active." + (healAmount > 0 ? " Soin de secours : +" + std::to_string(healAmount) + " PV." : ""),
                "Durée : " + std::to_string(support.remainingTurns) + " tour(s) allié(s). C'est volontairement rare pour ne pas voler le combat au joueur."
            },
            false
        );
        return support;
    }

    void playTemporaryAdventurerSupportTurn(Player& player, EnemyCombatQueue& wave, Random& random, TemporaryAdventurerSupport& support)
    {
        if (!support.active || support.remainingTurns <= 0 || !wave.hasActiveEnemies())
        {
            return;
        }

        const int targetIndex = random.between(0, wave.getActiveEnemyCount() - 1);
        Monster& target = wave.getActiveEnemy(targetIndex);
        const int damage = std::max(3, player.getLevel() * 2 + random.between(1, 7));
        target.takeDamage(damage);
        wave.removeDeadAndReplace();

        int healAmount = 0;
        if (player.getHp() * 3 < player.getMaxHp() * 2 && random.between(1, 100) <= 35)
        {
            healAmount = std::max(2, player.getMaxHp() / 18);
            player.heal(healAmount);
        }

        --support.remainingTurns;
        player.recordCanonicalEvent("tours_allies_temporaires", support.groupName, support.groupName + " prend un tour allié temporaire");
        MessageScreen::show(
            "TOUR ALLIÉ TEMPORAIRE",
            "combat.pve.temporary_adventurer_turn",
            {
                support.groupName + " agit dans une fenêtre d'initiative alliée limitée.",
                "Dégâts infligés : " + std::to_string(damage) + "." + (healAmount > 0 ? " Soin rapide : +" + std::to_string(healAmount) + " PV." : ""),
                support.remainingTurns > 0 ? "Ils restent encore un instant dans la mêlée." : "Ils quittent le combat avant de devenir ton équipe permanente."
            },
            false
        );

        if (support.remainingTurns <= 0)
        {
            support.active = false;
        }
    }

    void maybeTriggerRareScavengerAfterCombat(Player& player, Random& random, const std::string& contextId)
    {
        const int roll = random.between(1, 1000);
        if (roll > 10)
        {
            return;
        }

        const std::vector<std::string> scavengers = {
            "deux novices trop confiants",
            "un ramasse-miette solitaire",
            "une petite bande opportuniste",
            "un faux secouriste beaucoup trop intéressé"
        };
        const std::string group = scavengers[static_cast<std::size_t>(random.between(0, static_cast<int>(scavengers.size()) - 1))];
        const bool vulnerable = player.getHp() * 4 < player.getMaxHp();
        int stolenCopper = 0;
        if (vulnerable)
        {
            stolenCopper = std::max(4, std::min(45, player.getLevel() * 5 + random.between(0, 12)));
            if (!player.getInventory().spendCopper(stolenCopper))
            {
                stolenCopper = 0;
            }
        }

        player.recordCanonicalEvent("tentatives_ramasse_miettes", contextId, group + " tente de profiter de la fin d'un combat");
        MessageScreen::show(
            "RAMASSE-MIETTES APRÈS COMBAT",
            "combat.pve.rare_scavenger",
            {
                "Événement très rare : " + group + " attend la fin du combat pour tenter de profiter de l'état du joueur.",
                vulnerable
                    ? "Tu es assez amoché pour qu'ils osent approcher."
                    : "Tu tiens encore assez debout : ils comprennent vite que ce n'est pas le bon cadavre à dépouiller.",
                stolenCopper > 0
                    ? "Perte légère : " + Money::formatCopper(stolenCopper) + " arrachés dans la confusion."
                    : "Perte : aucune. Ils reculent avant que ça devienne une vraie mauvaise idée.",
                "Note : l'événement reste volontairement rarissime pour rendre le monde vivant sans spammer le joueur."
            },
            false
        );
    }


}
