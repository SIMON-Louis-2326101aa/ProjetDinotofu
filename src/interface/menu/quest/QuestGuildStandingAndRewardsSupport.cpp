// EN: Guild standing/rank progression, balanced quest rewards, Prunigil merchant trust follow-ups, and legendary merchant encounters.
// FR: Progression de rang/pastille de guilde, récompenses équilibrées de quêtes, suivi de confiance Prunigil et rencontres de marchands légendaires.

#include "interface/menu/quest/QuestGuildStandingAndRewardsSupport.hpp"
#include "interface/menu/quest/QuestDialogueSupport.hpp"
#include "interface/menu/quest/QuestMenuInternalSupport.hpp"
#include "interface/menu/quest/QuestPresentationSupport.hpp"
#include "interface/menu/quest/QuestStorySupport.hpp"

#include "economy/Money.hpp"
#include "item/material/MaterialCatalog.hpp"
#include "progression/bestiary/BestiaryRuntimeProgress.hpp"
#include "quest/GuildQuestAccessPolicy.hpp"
#include "quest/QuestLog.hpp"

#include <algorithm>
#include <string>
#include <vector>

using QuestMenuInternalSupport::showExplorationNotice;

namespace QuestGuildStandingSupport
{
    using namespace QuestStorySupport;
    using namespace QuestPresentationSupport;
    using namespace QuestDialogueSupport;

    std::string questStateText(const Quest& quest)
    {
        if (quest.failed)
        {
            return "Échouée / délai dépassé";
        }

        if (quest.turnedIn)
        {
            return "Validée";
        }

        if (quest.phaseTwoActive)
        {
            return quest.phaseTwoMandatory ? "Phase 2 obligatoire en cours" : "Phase 2 facultative en cours";
        }

        if (quest.phaseTwoOffered && !quest.phaseTwoDeclined)
        {
            return "Phase 1 terminée - suite facultative disponible";
        }

        if (quest.completed)
        {
            return "À rendre au client";
        }

        return "En cours";
    }


    std::string guildRankFromProgress(int completedGuildContracts, int playerLevel)
    {
        struct Threshold
        {
            int requiredContracts;
            int requiredLevel;
            std::string rank;
        };

        const std::vector<Threshold> thresholds = {
            {130, 90, "Dieu"},
            {100, 70, "Légende"},
            {75, 55, "Héros mondial"},
            {55, 42, "SSS"},
            {40, 35, "SS"},
            {28, 24, "S"},
            {20, 18, "A"},
            {14, 12, "B"},
            {9, 8, "C"},
            {5, 5, "D"},
            {2, 2, "E"}
        };

        for (const Threshold& threshold : thresholds)
        {
            if (completedGuildContracts >= threshold.requiredContracts && playerLevel >= threshold.requiredLevel)
            {
                return threshold.rank;
            }
        }

        return "F";
    }

    std::string guildReliabilityPelletFromFailureScore(int effectiveFailureScore)
    {
        if (effectiveFailureScore >= 7) return "rouge";
        if (effectiveFailureScore >= 4) return "orange";
        if (effectiveFailureScore >= 1) return "jaune";
        return "verte";
    }

    int guildRehabilitationCreditsFromContracts(int completedGuildContracts, int completedSimpleGuildContracts)
    {
        // FR: les petits contrats propres réhabilitent plus vite un dossier qu'un seul gros exploit isolé.
        // EN: small clean contracts rehabilitate a record faster than one isolated big win.
        return completedSimpleGuildContracts / 2 + std::max(0, completedGuildContracts - completedSimpleGuildContracts) / 4;
    }

    int guildMaxAllowedRankPower(const std::string& rank, const std::string& pellet)
    {
        // Solo baseline: never above the player's actual guild rank.
        // The +1 group exception is handled explicitly by GuildQuestAccessPolicy.
        int maxPower = rankPowerForQuestReward(rank);

        if (pellet == "orange")
        {
            maxPower = std::min(maxPower, rankPowerForQuestReward("B"));
        }
        else if (pellet == "rouge")
        {
            maxPower = std::min(maxPower, rankPowerForQuestReward("D"));
        }

        return std::max(1, maxPower);
    }

    bool heroVillagerProgressGateIsOpen(const Player& player)
    {
        if (player.hasTitle("Témoin du marchand bleu"))
        {
            return true;
        }

        if (player.getWorldDaysElapsed() < 10 || player.getLevel() < 4)
        {
            return false;
        }

        int completedGuildContracts = 0;
        for (const Quest& quest : player.getQuestLog().getQuests())
        {
            if (quest.guildQuest && quest.turnedIn)
            {
                ++completedGuildContracts;
            }
        }

        if (completedGuildContracts >= 2)
        {
            return true;
        }

        if (player.hasStoryModeStarted())
        {
            if (player.getStoryChapter() >= 2)
            {
                return true;
            }

            if (player.getStoryChapter() == 1 && player.getStoryStep() >= 5)
            {
                return true;
            }
        }

        return player.getCanonicalJournalCategoryTotal("actions_tactiques_combat") >= 6
            || player.getCanonicalJournalCategoryTotal("observations_terrain") >= 3;
    }

    GuildStanding guildStandingForPlayer(const Player& player)
    {
        GuildStanding standing;

        for (const Quest& quest : player.getQuestLog().getQuests())
        {
            if (quest.guildQuest)
            {
                if (quest.turnedIn)
                {
                    standing.completedGuildContracts++;
                    if (rankPowerForQuestReward(quest.rank) <= rankPowerForQuestReward("D"))
                    {
                        standing.completedSimpleGuildContracts++;
                    }
                }
                if (quest.failed)
                {
                    standing.failedGuildContracts++;
                }
            }
            else if (quest.failed)
            {
                standing.failedPersonalRequests++;
            }
        }

        if (!player.hasTitle("Aventurier"))
        {
            standing.rank = "Non inscrit";
            standing.pellet = "aucune";
            standing.maxAllowedRankPower = 0;
            return standing;
        }

        standing.rank = guildRankFromProgress(standing.completedGuildContracts, player.getLevel());
        standing.rawFailureScore = standing.failedGuildContracts * 2 + standing.failedPersonalRequests;
        standing.rehabilitationCredits = guildRehabilitationCreditsFromContracts(
            standing.completedGuildContracts,
            standing.completedSimpleGuildContracts
        );
        standing.effectiveFailureScore = std::max(0, standing.rawFailureScore - standing.rehabilitationCredits);
        standing.pellet = guildReliabilityPelletFromFailureScore(standing.effectiveFailureScore);
        standing.maxAllowedRankPower = guildMaxAllowedRankPower(standing.rank, standing.pellet);
        return standing;
    }

    std::string guildNoticeIdForRank(const std::string& rank)
    {
        if (rank == "E") return "guild_rank_e_notice";
        if (rank == "D") return "guild_rank_d_notice";
        if (rank == "C") return "guild_rank_c_notice";
        if (rank == "B") return "guild_rank_b_notice";
        if (rank == "A") return "guild_rank_a_notice";
        if (rank == "S") return "guild_rank_s_notice";
        if (rank == "SS") return "guild_rank_ss_notice";
        if (rank == "SSS") return "guild_rank_sss_notice";
        if (rank == "Héros mondial") return "guild_rank_world_hero_notice";
        if (rank == "Légende") return "guild_rank_legend_notice";
        if (rank == "Dieu") return "guild_rank_god_notice";
        return "guild_rank_f_notice";
    }

    std::string guildTitleForRank(const std::string& rank)
    {
        if (rank == "Non inscrit") return "";
        if (rank == "Héros mondial") return "Aventurier - Héros mondial";
        if (rank == "Légende") return "Aventurier - Légende";
        if (rank == "Dieu") return "Aventurier - Rang divin";
        return "Aventurier rang " + rank;
    }

    std::string guildPelletIdForStanding(const std::string& pellet)
    {
        if (pellet == "jaune") return "guild_reliability_yellow_pellet";
        if (pellet == "orange") return "guild_reliability_orange_pellet";
        if (pellet == "rouge") return "guild_reliability_red_pellet";
        return "guild_reliability_green_pellet";
    }

    bool isGuildQuestRankAllowedForStanding(const Player& player, const Quest& quest, const GuildStanding& standing)
    {
        return GuildQuestAccessPolicy::canAccept(player, quest, standing.rank, standing.pellet);
    }

    int guildActiveQuestLimitForStanding(const GuildStanding& standing)
    {
        if (rankPowerForQuestReward(standing.rank) >= rankPowerForQuestReward("A"))
        {
            return 5;
        }
        if (rankPowerForQuestReward(standing.rank) >= rankPowerForQuestReward("D"))
        {
            return 4;
        }
        return 3;
    }

    int guildBoardOfferBonusForStanding(const GuildStanding& standing)
    {
        if (rankPowerForQuestReward(standing.rank) >= rankPowerForQuestReward("A"))
        {
            return 4;
        }
        if (rankPowerForQuestReward(standing.rank) >= rankPowerForQuestReward("D"))
        {
            return 2;
        }
        return 0;
    }

    std::vector<std::string> guildStandingSummaryLines(const Player& player)
    {
        const GuildStanding standing = guildStandingForPlayer(player);

        if (!player.hasTitle("Aventurier"))
        {
            return {"Carte de guilde : non inscrite."};
        }

        std::vector<std::string> lines;
        lines.push_back("Carte de guilde : rang " + standing.rank + " / pastille " + standing.pellet + ".");
        lines.push_back("Contrats officiels validés : " + std::to_string(standing.completedGuildContracts)
            + " | échecs officiels : " + std::to_string(standing.failedGuildContracts)
            + " | demandes informelles échouées : " + std::to_string(standing.failedPersonalRequests) + ".");
        lines.push_back("Réhabilitation : " + std::to_string(standing.rehabilitationCredits)
            + " crédit(s) de fiabilité | score brut " + std::to_string(standing.rawFailureScore)
            + " -> score actif " + std::to_string(standing.effectiveFailureScore) + ".");
        if (standing.pellet != "verte")
        {
            lines.push_back("Pour améliorer la pastille : réussir plusieurs petits contrats officiels propres avant de reprendre trop haut.");
        }
        const int maxRankIndex = GuildQuestAccessPolicy::maximumQuestRankIndex(player, standing.rank, standing.pellet);
        lines.push_back("Accès actuel : contrats jusqu'au rang " + GuildQuestAccessPolicy::rankName(maxRankIndex)
            + (GuildQuestAccessPolicy::hasActiveGroup(player) ? " (groupe actif : jusqu'à 4 membres, limite du plus faible +1 ; dès 5 membres, plafond par moyenne)" : " (solo : rang du dossier maximum)") + ".");
        return lines;
    }

    void applyGuildStandingRewards(Player& player, std::vector<std::string>& resultLines)
    {
        const GuildStanding standing = guildStandingForPlayer(player);
        if (!player.hasTitle("Aventurier"))
        {
            return;
        }

        const std::string title = guildTitleForRank(standing.rank);
        if (!title.empty() && player.grantTitle(title))
        {
            resultLines.push_back("Titre de guilde reconnu : " + title + ".");
        }

        if (standing.rank == "Dieu" && player.grantTitle("Le registre n'a plus de rang"))
        {
            resultLines.push_back("Titre secret révélé : Le registre n'a plus de rang.");
        }
        if (standing.completedGuildContracts >= 6 && player.grantTitle("Main fiable de la guilde"))
        {
            resultLines.push_back("Titre de guilde reconnu : Main fiable de la guilde.");
        }

        const std::string noticeId = guildNoticeIdForRank(standing.rank);
        if (!noticeId.empty() && player.getInventory().countMaterialById(noticeId) <= 0)
        {
            player.getInventory().addMaterial(MaterialCatalog::createById(noticeId, 1));
            resultLines.push_back("Nouvelle notice ajoutée à la carte magique : rang " + standing.rank + ".");
        }

        const std::string pelletId = guildPelletIdForStanding(standing.pellet);
        if (!pelletId.empty())
        {
            const std::vector<std::string> pelletIds = {
                "guild_reliability_green_pellet",
                "guild_reliability_yellow_pellet",
                "guild_reliability_orange_pellet",
                "guild_reliability_red_pellet"
            };
            for (const std::string& oldPelletId : pelletIds)
            {
                const int owned = player.getInventory().countMaterialById(oldPelletId);
                if (owned > 0)
                {
                    player.getInventory().removeMaterialQuantityById(oldPelletId, owned);
                }
            }
            player.getInventory().addMaterial(MaterialCatalog::createById(pelletId, 1));
            resultLines.push_back("Pastille de dossier mise à jour : " + standing.pellet + ".");
        }

        resultLines.push_back("Dossier de guilde : " + std::to_string(standing.completedGuildContracts)
            + " contrat(s) officiel(s) validé(s), rang actuel " + standing.rank
            + ", pastille " + standing.pellet + ".");
        resultLines.push_back("Réhabilitation : " + std::to_string(standing.rehabilitationCredits)
            + " crédit(s), score de sanction " + std::to_string(standing.rawFailureScore)
            + " -> " + std::to_string(standing.effectiveFailureScore) + ".");
    }

    int balancedQuestExperience(const Quest& quest)
    {
        if (quest.rewardExperience <= 0)
        {
            // A revealed phase 2 always represents extra work. Even a contract that
            // had no authored base XP still pays the explicit follow-up XP bonus.
            return quest.phaseTwoCompleted ? std::max(0, quest.phaseTwoRewardExperience) : 0;
        }

        const int power = rankPowerForQuestReward(quest.rank);
        const int target = std::max(1, quest.target);
        int balanced = quest.rewardExperience;

        if (quest.objectiveType == "service")
        {
            balanced = std::min(quest.rewardExperience, 3 + target + power * 2);
        }
        else if (quest.objectiveType == "livraison")
        {
            balanced = quest.rewardExperience * 50 / 100;
        }
        else if (quest.objectiveType == "intercity_information")
        {
            balanced = quest.rewardExperience * 72 / 100;
        }
        else if (quest.objectiveType == "intercity_material")
        {
            balanced = quest.rewardExperience * 78 / 100;
        }
        else if (quest.objectiveType == "bestiaire")
        {
            balanced = quest.rewardExperience * 48 / 100;
        }
        else if (quest.objectiveType == "exploration")
        {
            balanced = quest.rewardExperience * 60 / 100;
        }
        else if (quest.objectiveType == "material")
        {
            balanced = quest.rewardExperience * 55 / 100;
        }

        if (quest.phaseTwoCompleted && quest.phaseTwoRewardExperience > 0)
        {
            balanced += quest.phaseTwoRewardExperience;
        }
        return std::max(1, balanced);
    }

    int balancedQuestGold(const Quest& quest)
    {
        if (Money::coinStacksValueInCopper(quest.rewardCoins) > 0)
        {
            // An explicitly authored physical payout is contractual: do not rebalance or
            // silently replace its denominations with the legacy PF reward field.
            return 0;
        }

        if (quest.rewardGold <= 0)
        {
            return 0;
        }

        const int power = rankPowerForQuestReward(quest.rank);
        const int target = std::max(1, quest.target);
        int balanced = quest.rewardGold;

        // FR: Filet de sécurité pour les anciennes quêtes acceptées avant le rééquilibrage du panneau.
        // EN: Safety net for old accepted quests created before the board rebalance.
        if (quest.objectiveType == "service")
        {
            balanced = std::min(quest.rewardGold, 3 + power * 3 + target * 2);
        }
        else if (quest.objectiveType == "livraison")
        {
            balanced = quest.rewardGold * 60 / 100;
        }
        else if (quest.objectiveType == "intercity_information")
        {
            balanced = quest.rewardGold * 82 / 100;
        }
        else if (quest.objectiveType == "intercity_material")
        {
            balanced = quest.rewardGold * 90 / 100;
        }
        else if (quest.objectiveType == "bestiaire")
        {
            balanced = quest.rewardGold * 55 / 100;
        }
        else if (quest.objectiveType == "exploration")
        {
            balanced = quest.rewardGold * 72 / 100;
        }
        else if (quest.objectiveType == "material")
        {
            balanced = quest.rewardGold * 65 / 100;
        }

        if (!quest.rewardMaterialId.empty() && quest.rewardMaterialQuantity > 0)
        {
            balanced = balanced * 75 / 100;
        }

        int displayCap = 60 + power * 18 + target * 4;
        if (quest.objectiveType == "service") displayCap = 10 + power * 5 + target;
        else if (quest.objectiveType == "livraison") displayCap = 28 + power * 8 + target * 3;
        else if (quest.objectiveType == "intercity_information") displayCap = 45 + power * 12 + target * 6;
        else if (quest.objectiveType == "intercity_material") displayCap = 52 + power * 14 + target * 7;
        else if (quest.objectiveType == "bestiaire") displayCap = 26 + power * 7 + target * 3;
        else if (quest.objectiveType == "material") displayCap = 34 + power * 10 + target * 3;
        else if (quest.objectiveType == "exploration") displayCap = 52 + power * 14 + target * 4;

        balanced = std::min(balanced, displayCap);
        if (quest.phaseTwoCompleted && quest.phaseTwoRewardGold > 0)
        {
            balanced += quest.phaseTwoRewardGold;
        }
        return std::max(0, balanced);
    }

    std::string questRewardText(const Quest& quest)
    {
        std::string text = "XP +" + std::to_string(balancedQuestExperience(quest));
        const long long exactCoinCopper = Money::coinStacksValueInCopper(quest.rewardCoins);
        const int displayedGold = balancedQuestGold(quest);

        if (exactCoinCopper > 0)
        {
            text += " | Pièces exactes +" + Money::formatCoinStacks(quest.rewardCoins, false);
        }
        else if (displayedGold > 0)
        {
            text += " | Argent : +" + Money::formatEconomyUnits(displayedGold);
        }

        if (!quest.rewardMaterialId.empty() && quest.rewardMaterialQuantity > 0)
        {
            text += " | Objet : " + quest.rewardMaterialName + " x" + std::to_string(quest.rewardMaterialQuantity);
        }

        if (!quest.rewardNote.empty())
        {
            text += " | " + quest.rewardNote;
        }

        if (exactCoinCopper <= 0 && displayedGold <= 0 && quest.rewardMaterialId.empty() && quest.rewardNote.empty())
        {
            text += " | Pas de prime en pièces";
        }

        return text;
    }





    std::string countedHuntQuestLine(const Quest& quest)
    {
        return "Chasse chiffrée : " + std::to_string(quest.progress) + "/" + std::to_string(quest.target)
            + " cible" + (quest.target > 1 ? "s" : "")
            + " validée" + (quest.target > 1 ? "s" : "")
            + " pour ce rang.";
    }


    std::vector<std::string> guildServiceTrialLines(const Quest& quest)
    {
        std::vector<std::string> lines;
        if (quest.objectiveType != "service")
        {
            return lines;
        }

        if (questDialogueContainsAny(quest, {"tri de sac", "inventaire trop", "sac trop", "poids", "fragilité", "fragilite"}))
        {
            lines.push_back("Épreuve : tri logique d'inventaire.");
            lines.push_back("À faire : choisir quoi garder, déposer, vendre ou signaler selon poids, valeur, fragilité et utilité de quête.");
            lines.push_back("Réussite : les objets importants restent protégés et la guilde évite une perte bête avant le départ.");
            return lines;
        }

        if (questDialogueContainsAny(quest, {"armure mal ajustée", "armure mal ajustee", "sangles", "morphologie", "semi-humain", "ailes", "queue", "écailles", "ecailles"}))
        {
            lines.push_back("Épreuve : diagnostic d'équipement morphologique.");
            lines.push_back("À faire : repérer ce qui gêne la race ou sous-race puis proposer l'ajustement cohérent : ailes, queue, cornes, écailles, fourrure, taille ou masse.");
            lines.push_back("Réussite : l'équipement devient crédible sans créer un bonus de combat gratuit.");
            return lines;
        }

        if (questDialogueContainsAny(quest, {"caisse de réparation", "caisse de reparation", "entretien de terrain", "pièces réparables", "pieces reparables"}))
        {
            lines.push_back("Épreuve : tri d'entretien et de réparation.");
            lines.push_back("À faire : séparer pièces réparables, déchets dangereux et composants utiles avant livraison à l'artisan.");
            return lines;
        }

        return lines;
    }



    int prunigilTrustScore(const Player& player)
    {
        int completed = 0;
        int failed = 0;
        for (const Quest& quest : player.getQuestLog().getQuests())
        {
            if (quest.client != "Prunigil le marchand") continue;
            if (quest.turnedIn) ++completed;
            if (quest.failed) ++failed;
        }
        return std::max(0, completed * 2 - failed * 2);
    }

    std::string prunigilTrustRankLabel(int score)
    {
        if (score >= 20) return "Mandataire du comptoir";
        if (score >= 12) return "Vérificateur de registre";
        if (score >= 6) return "Apprenti de Prunigil";
        if (score >= 2) return "Aide de comptoir";
        return "Client encore à l'essai";
    }

    std::string prunigilNextMilestoneLine(int score)
    {
        if (score < 2) return "Prochain palier : Aide de comptoir à 2 points de confiance.";
        if (score < 6) return "Prochain palier : Apprenti de Prunigil à 6 points, avec une première recommandation.";
        if (score < 12) return "Prochain palier : Vérificateur de registre à 12 points, avec de nouveaux contacts itinérants.";
        if (score < 20) return "Prochain palier : Mandataire du comptoir à 20 points, pour les recommandations les plus rares.";
        return "Palier maximal actuel : Prunigil peut engager ton nom auprès de tous ses contacts connus.";
    }

    void grantPrunigilProgressRewards(Player& player, std::vector<std::string>& lines)
    {
        const int score = prunigilTrustScore(player);

        auto grantMilestone = [&](int requiredScore, const std::string& title, const std::string& reason, bool recommendation)
        {
            if (score < requiredScore || !player.grantTitle(title)) return;
            lines.push_back("Titre obtenu : " + title + ".");
            lines.push_back("  > " + reason);
            if (recommendation)
            {
                player.getInventory().addMaterial(MaterialCatalog::createById("client_recommendation", 1));
                lines.push_back("Prunigil rédige aussi une recommandation de client. Certains vendeurs itinérants pourront désormais te reconnaître.");
            }
        };

        grantMilestone(2, "Aide de comptoir", "Prunigil te confie enfin autre chose que la pile la moins dangereuse.", false);
        grantMilestone(6, "Apprenti de Prunigil", "Trois services propres suffisent pour que ton nom reste dans son registre.", true);
        grantMilestone(12, "Vérificateur de registre", "Les comptes, contrats et documents sensibles passent désormais par toi sans surveillance constante.", true);
        grantMilestone(20, "Mandataire du comptoir", "Prunigil peut te recommander à des vendeurs qui ne restent jamais longtemps en ville.", true);
    }

    Quest buildMerchantFollowUpQuest(
        const Quest& sourceQuest,
        const std::string& suffix,
        const std::string& title,
        const std::string& client,
        const std::string& location,
        const std::string& objective,
        const std::string& objectiveType,
        const std::string& targetFamily,
        int target,
        int currentDay
    )
    {
        Quest followUp;
        followUp.id = "merchant_followup_" + suffix + "_" + sourceQuest.id;
        followUp.rank = sourceQuest.rank.empty() ? "E" : sourceQuest.rank;
        followUp.title = title;
        followUp.origin = "Suite de client";
        followUp.client = client;
        followUp.location = location;
        followUp.objective = objective;
        followUp.objectiveType = objectiveType;
        followUp.targetFamily = targetFamily;
        followUp.rewardExperience = std::max(24, sourceQuest.rewardExperience / 2 + 12);
        followUp.rewardGold = std::max(8, sourceQuest.rewardGold / 2 + 4);
        followUp.rewardNote = "Demande secondaire déclenchée par un document traité au comptoir de Prunigil.";
        followUp.target = std::max(1, target);
        followUp.availableFromDay = currentDay;
        followUp.expiresAtDay = currentDay + 8;
        followUp.accepted = true;
        return followUp;
    }

    bool historyMentions(const Quest& quest, const std::string& fragment)
    {
        return quest.serviceChallengeHistory.find(fragment) != std::string::npos;
    }

    bool maybeAddMerchantFollowUp(Player& player, const Quest& sourceQuest, std::vector<std::string>& lines)
    {
        if (sourceQuest.client != "Prunigil le marchand") return false;

        Quest followUp;
        std::string dialogue;
        const int day = player.getWorldDaysElapsed();

        if (historyMentions(sourceQuest, "mise_jour_de_client") || historyMentions(sourceQuest, "mise_a_jour_de_client"))
        {
            followUp = buildMerchantFollowUpQuest(
                sourceQuest, "updated_order", "La commande qui change encore", "Prunigil le marchand", "Comptoir de Prunigil",
                "Recevoir le client revenu au comptoir, vérifier les deux caisses à remplacer et mettre à jour la commande sans effacer les conditions déjà validées.",
                "service", "Marchand / client / modification de commande", 2, day
            );
            dialogue = "Le client n'a même pas attendu que l'encre sèche. Prunigil te tend le dossier : « Puisque tu as compris sa mise à jour, tu vas aussi la faire respecter. »";
        }
        else if (historyMentions(sourceQuest, "bidon_bleu"))
        {
            followUp = buildMerchantFollowUpQuest(
                sourceQuest, "blue_barrel", "Le bidon qui respire", "Alchimiste", "Atelier d'alchimie",
                "Apporter le rapport du bidon bleu à l'alchimiste, puis déterminer comment isoler son contenu sans respirer une deuxième fois dedans.",
                "service", "Alchimie / sécurité / substance inconnue", 2, day
            );
            dialogue = "Prunigil éloigne le papier du bout des doigts : « Va voir l'alchimiste. Et évite de sentir le bidon pour vérifier. »";
        }
        else if (historyMentions(sourceQuest, "coffre_maudit"))
        {
            followUp = buildMerchantFollowUpQuest(
                sourceQuest, "talking_chest", "Le coffre qui répond", "Prunigil le marchand", "Ruines effondrées",
                "Retrouver l'origine du coffre parlant et rapporter une preuve qu'il s'agit d'une malédiction, d'un mécanisme ou d'un très mauvais plaisantin.",
                "exploration", "Ruines effondrées / coffre maudit", 1, day
            );
            dialogue = "Prunigil ferme la réserve à clef : « Très bien. Puisqu'il parle, demande-lui d'où il vient. Mais ne lui promets rien. »";
        }
        else if (historyMentions(sourceQuest, "demande_urgente") || historyMentions(sourceQuest, "message_press"))
        {
            followUp = buildMerchantFollowUpQuest(
                sourceQuest, "overturned_cart", "Le chariot éventré", "Prunigil le marchand", "Route commerciale",
                "Rejoindre le chariot renversé, sécuriser les survivants et récupérer ce qui peut encore l'être avant l'arrivée des pillards.",
                "exploration", "Route commerciale / chariot renversé", 1, day
            );
            dialogue = "Prunigil cesse immédiatement de plaisanter : « Le papier est corrigé. Maintenant, il faut quelqu'un sur la route. »";
        }
        else if (historyMentions(sourceQuest, "achat_suspect") || historyMentions(sourceQuest, "facture_foir"))
        {
            followUp = buildMerchantFollowUpQuest(
                sourceQuest, "dubious_purchase", "L'objet qui n'existe peut-être pas", "Prunigil le marchand", "Marché sous les ponts",
                "Identifier le vendeur itinérant, comparer son histoire avec les registres de brocante et décider si l'objet est une invention, une arnaque ou une vraie curiosité mal nommée.",
                "service", "Marchand / brocante / provenance douteuse", 2, day
            );
            dialogue = "Prunigil relit le nom de l'objet : « Frigo-froid... soit c'est génial, soit on s'est encore fait avoir. Trouve-moi lequel. »";
        }
        else if (historyMentions(sourceQuest, "entr_e_comptable") || historyMentions(sourceQuest, "note_au_comptable"))
        {
            followUp = buildMerchantFollowUpQuest(
                sourceQuest, "missing_copper", "Les 212 cuivres manquants", "Prunigil le marchand", "Comptoir de Prunigil",
                "Comparer les reçus, les notes de caisse et les paiements différés afin de retrouver l'origine d'un écart de 212 cuivre.",
                "service", "Marchand / enquête / registre comptable", 2, day
            );
            dialogue = "Prunigil sort un second registre, beaucoup plus épais : « Puisque tu tiens à laisser des notes propres, retrouvons maintenant mes 212 cuivres. »";
        }
        else
        {
            int checksum = 0;
            for (unsigned char c : sourceQuest.id) checksum += c;
            if (checksum % 3 != 0) return false;

            followUp = buildMerchantFollowUpQuest(
                sourceQuest, "client_return", "Le client revient avec une autre demande", "Prunigil le marchand", "Comptoir de Prunigil",
                "Recevoir le client concerné, vérifier sa nouvelle demande et déterminer si elle prolonge réellement le premier dossier.",
                "service", "Marchand / client / mise à jour de quête", 1, day
            );
            dialogue = "À peine le dossier rangé, le client revient. Prunigil te lance le nouveau papier : « Bon. Apparemment, ce n'était que la première partie. »";
        }

        if (followUp.id.empty() || player.getQuestLog().hasQuest(followUp.id)) return false;
        if (!player.getQuestLog().addQuest(followUp))
        {
            lines.push_back("Prunigil garde une nouvelle demande de côté : ton journal contient déjà trop de services actifs pour ce contact.");
            return false;
        }

        lines.push_back("");
        lines.push_back("Mise à jour de quête : " + followUp.title + ".");
        lines.push_back(dialogue);
        lines.push_back("Nouvelle demande acceptée automatiquement : " + followUp.objective);
        lines.push_back("Délai : jusqu'au jour " + std::to_string(followUp.expiresAtDay + 1) + ".");
        return true;
    }

    bool maybeAddBobMauriceFollowUp(Player& player, const Quest& sourceQuest, std::vector<std::string>& lines)
    {
        if (sourceQuest.client != "Bob et Maurice") return false;

        Quest followUp;
        followUp.rank = "C";
        followUp.origin = "Suite de Bob et Maurice";
        followUp.client = "Bob et Maurice";
        followUp.location = "Route commerciale / prochain combat PvE";
        followUp.objectiveType = "combat";
        followUp.targetFamily = "Générale";
        followUp.target = 1;
        followUp.rewardExperience = 28 + player.getLevel() * 3;
        followUp.rewardGold = 1;
        followUp.rewardMaterialId = "guild_challenge_mark";
        followUp.rewardMaterialName = "Marque de défi";
        followUp.rewardMaterialQuantity = 1;
        followUp.availableFromDay = player.getWorldDaysElapsed();
        followUp.expiresAtDay = player.getWorldDaysElapsed() + 8;
        followUp.accepted = true;

        std::vector<std::string> dialogue;
        if (sourceQuest.id.rfind("bob_maurice_protection_", 0) == 0)
        {
            followUp.id = "bob_maurice_chain_missing_wheel";
            followUp.title = "Une affaire qui ne roule plus";
            followUp.objective = "Protéger Bob et Maurice pendant qu'ils récupèrent une roue de leur propre comptoir, vendue par erreur à un client armé.";
            followUp.rewardNote = "Première suite automatique du duo : la roue est devenue une affaire commerciale et diplomatique.";
            dialogue = {
                "Bob : Hannnn... hammmm... huuuh.",
                "Maurice : « Mon collègue Bob a dit que la protection était parfaite. Il a aussi vendu une roue de notre chariot pendant le combat. »",
                "Maurice : Hummm... hannn ?",
                "Bob : « Maurice demande si tu peux nous protéger une deuxième fois pendant qu'on la récupère. Il dit aussi que ce n'est pas entièrement sa faute. »"
            };
        }
        else if (sourceQuest.id == "bob_maurice_chain_missing_wheel")
        {
            followUp.id = "bob_maurice_chain_breathing_crate";
            followUp.title = "La caisse refuse d'être vendue";
            followUp.objective = "Escorter une caisse qui respire jusqu'à un lieu isolé et survivre à ce qu'elle attire avant que Bob tente de lui fixer un prix.";
            followUp.rewardNote = "La caisse est traitée comme marchandise jusqu'à preuve du contraire.";
            dialogue = {
                "Maurice : Hammmm... huuuhhhhh.",
                "Bob : « Maurice dit qu'on a retrouvé la roue. Il aimerait maintenant parler de la caisse qui respire derrière toi. »",
                "Bob : Hannnn... hummm.",
                "Maurice : « Mon collègue Bob affirme qu'elle vaut plus cher si elle est vivante. Je demande surtout qu'on l'éloigne du comptoir. »"
            };
        }
        else if (sourceQuest.id == "bob_maurice_chain_breathing_crate")
        {
            followUp.id = "bob_maurice_chain_wrong_customer";
            followUp.title = "Le client qui n'avait rien commandé";
            followUp.objective = "Défendre le duo contre les créatures attirées par un reçu établi au nom d'un client inexistant.";
            followUp.rewardNote = "Le reçu semble pourtant porter une signature récente.";
            dialogue = {
                "Bob : Huuuh... hannnn... hammmm.",
                "Maurice : « Mon collègue Bob dit que la caisse est maintenant calme. Le problème, c'est que son acheteur n'existe pas. »",
                "Maurice : Hannn... hummm ?",
                "Bob : « Maurice demande pourquoi des monstres suivent le reçu. Moi, je demande surtout s'ils comptent payer. »"
            };
        }
        else if (sourceQuest.id == "bob_maurice_chain_wrong_customer")
        {
            followUp.id = "bob_maurice_chain_final_inventory";
            followUp.title = "L'inventaire qui compte trois vendeurs";
            followUp.objective = "Remporter un dernier combat pendant que Bob et Maurice vérifient pourquoi leur registre insiste sur la présence d'un troisième vendeur invisible.";
            followUp.rewardMaterialQuantity = 2;
            followUp.rewardExperience += 18;
            followUp.rewardNote = "Fin de la première chaîne longue du duo et reconnaissance spéciale.";
            dialogue = {
                "Maurice : Hummm... hammmm... huuuh.",
                "Bob : « Maurice dit que le faux client a disparu du reçu. Mais notre inventaire compte toujours trois vendeurs. »",
                "Bob : Hannnn... huuuh ?",
                "Maurice : « Mon collègue Bob demande si tu peux rester pendant qu'on recompte. Personnellement, je préférerais que le troisième vendeur ne réponde pas. »"
            };
        }
        else if (sourceQuest.id == "bob_maurice_chain_final_inventory")
        {
            if (player.grantTitle("Le troisième avis n'était pas demandé"))
            {
                lines.push_back("Titre obtenu : Le troisième avis n'était pas demandé.");
            }
            lines.push_back("Bob : Hannnn... hummm... huuuhhhhh.");
            lines.push_back("Maurice : « Mon collègue Bob dit que le troisième vendeur a quitté le registre. Il refuse de préciser où il est allé. »");
            lines.push_back("La première longue affaire de Bob et Maurice est terminée. Ils pourront revenir avec d'autres demandes plus tard.");
            return true;
        }
        else
        {
            return false;
        }

        if (player.getQuestLog().hasQuest(followUp.id)) return false;
        if (!player.getQuestLog().addQuest(followUp))
        {
            lines.push_back("Bob et Maurice gardent leur nouvelle demande de côté : leur dossier existe déjà ou ton journal refuse le doublon.");
            return false;
        }

        lines.push_back("");
        lines.push_back("Mise à jour de quête : " + followUp.title + ".");
        lines.insert(lines.end(), dialogue.begin(), dialogue.end());
        lines.push_back("Nouvelle demande acceptée automatiquement : " + followUp.objective);
        lines.push_back("Délai : jusqu'au jour " + std::to_string(followUp.expiresAtDay + 1) + ".");
        return true;
    }


    bool maybeTriggerLegendaryMerchantEncounter(
        Player& player,
        Random& random,
        const std::string& biomeName
    )
    {
        const int dayPart = player.getWorldDayProgressUnits();
        const bool civilizedOrRoad = biomeName.find("Route") != std::string::npos
            || biomeName.find("Plaine") != std::string::npos
            || biomeName.find("village") != std::string::npos
            || biomeName.find("Marché") != std::string::npos
            || biomeName.find("Quartier") != std::string::npos;

        // Le Hero Villager refuse les apparitions ordinaires et la nuit complète.
        if (dayPart >= 1 && dayPart <= 3
            && heroVillagerProgressGateIsOpen(player)
            && !player.isExplorationSceneOnCooldown("legendary_merchant_hero_villager")
            && random.between(1, 500) == 1)
        {
            const bool firstMeeting = !player.hasTitle("Témoin du marchand bleu");
            std::vector<std::string> lines;
            if (firstMeeting)
            {
                lines.push_back("Une silhouette se tient au milieu du passage sans qu'aucune trace n'annonce son arrivée.");
                lines.push_back("C'est un homme très musclé, vêtu d'un t-shirt bleu-vert et d'un pantalon violet.");
                lines.push_back("Une armure de diamant bleu couvre ses épaules, son torse et ses bras sans sembler ralentir le moindre de ses mouvements.");
                lines.push_back("Il porte plusieurs objets de vente comme si leur poids n'existait pas.");
            }
            else
            {
                lines.push_back("Le marchand à l'armure de diamant bleu est revenu sans bruit, exactement là où il n'était pas une seconde plus tôt.");
            }
            lines.push_back("Hero Villager : « Hmmm... Tu as survécu assez longtemps pour voir mon comptoir. Ne confonds pas cela avec une récompense... Huuuh. »");
            lines.push_back("Sa boutique restera accessible pendant cette journée et la suivante.");
            lines.push_back("Il peut aussi proposer des défis bien plus durs que les contrats ordinaires.");
            showExplorationNotice("UNE LÉGENDE AU BORD DE LA ROUTE", "exploration.legendary_merchant.hero", lines, false);

            player.grantTitle("Témoin du marchand bleu");
            BestiaryRuntimeProgress::recordEncounter(
                "Le marchand bleu qui juge les routes",
                "Légendes / contes",
                "Rumeur confirmée par une rencontre directe avec le Hero Villager."
            );
            player.startExplorationSceneCooldown("legendary_merchant_hero_villager", 35);
            player.recordExplorationEventKey("legendary_merchant_hero_villager");
            return true;
        }

        if (civilizedOrRoad
            && dayPart >= 0 && dayPart <= 3
            && !player.isExplorationSceneOnCooldown("legendary_merchant_bob_maurice")
            && random.between(1, 180) == 1)
        {
            const bool firstMeeting = !player.hasTitle("Les deux du même comptoir");
            std::vector<std::string> lines = {
                firstMeeting
                    ? "Deux vendeurs poussent le même comptoir ambulant, chacun persuadé que l'autre connaît la direction."
                    : "Le comptoir à deux voix réapparaît sur le chemin, toujours poussé par les mêmes vendeurs inséparables.",
                "Bob : Hannnn... hummm... hammmm...",
                "Maurice : « Mon collègue Bob a dit qu'il nous restait exactement le bon nombre de caisses. Il refuse de préciser ce que signifie le bon nombre. »",
                "Maurice : Huuuhhhhh... hannn...",
                "Bob : « Maurice demande si tu veux acheter quelque chose avant qu'il découvre ce que j'ai mis dans les caisses. »",
                "Leur boutique commune restera accessible pendant trois jours.",
                "Les voyageurs racontent qu'ils sont toujours ensemble, même lorsqu'ils essaient de partir dans deux directions opposées."
            };
            showExplorationNotice("BOB ET MAURICE", "exploration.legendary_merchant.duo", lines, false);

            player.grantTitle("Les deux du même comptoir");
            BestiaryRuntimeProgress::recordEncounter(
                "Le comptoir qui ne sait pas se séparer",
                "Légendes / contes",
                "Rumeur confirmée par la rencontre de Bob et Maurice, toujours ensemble."
            );
            player.startExplorationSceneCooldown("legendary_merchant_bob_maurice", 14);
            player.recordExplorationEventKey("legendary_merchant_bob_maurice");
            return true;
        }

        return false;
    }

}

namespace QuestMenuInternalSupport
{
    bool maybeTriggerLegendaryMerchantEncounter(
        Player& player,
        Random& random,
        const std::string& biomeName
    )
    {
        return QuestGuildStandingSupport::maybeTriggerLegendaryMerchantEncounter(player, random, biomeName);
    }
}
