// EN: QuestDialogueSupport.cpp implements quest title awards, contextual race/title/passive advice, and NPC ambient dialogue.
// FR: QuestDialogueSupport.cpp implémente les titres de quête, les conseils contextuels (race/titre/passif) et les dialogues d'ambiance PNJ.

#include "interface/menu/quest/QuestDialogueSupport.hpp"
#include "interface/menu/quest/QuestMenuInternalSupport.hpp"
#include "interface/menu/quest/QuestPresentationSupport.hpp"
#include "interface/menu/quest/QuestStorySupport.hpp"
#include "quest/IntercityQuestSystem.hpp"
#include "quest/QuestObjectiveSystem.hpp"
#include "story/StoryCampaign.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace QuestDialogueSupport
{
    using QuestClientNavigationSupport::ClientQuestCounts;
    using QuestMenuInternalSupport::toLowerChoiceText;
    using namespace QuestPresentationSupport;
    using namespace QuestStorySupport;

    namespace
    {
        bool questContainsText(const Quest& quest, const std::string& needle)
        {
            const std::string combined = quest.location + " " + quest.targetFamily + " " + quest.objective + " " + quest.title + " " + quest.objectiveType;
            return toLowerChoiceText(combined).find(toLowerChoiceText(needle)) != std::string::npos;
        }
    }

    int rankPowerForQuestReward(const std::string& rank)
    {
        if (rank.find("Dieu") != std::string::npos) return 34;
        if (rank.find("Légende") != std::string::npos || rank.find("Legende") != std::string::npos) return 28;
        if (rank.find("Héros mondial") != std::string::npos || rank.find("Heros mondial") != std::string::npos) return 22;
        if (rank.find("SSS") != std::string::npos) return 18;
        if (rank.find("SS") != std::string::npos) return 14;
        if (rank.find("S") != std::string::npos) return 10;
        if (rank.find("A") != std::string::npos) return 7;
        if (rank.find("B") != std::string::npos) return 5;
        if (rank.find("C") != std::string::npos) return 4;
        if (rank.find("D") != std::string::npos) return 3;
        if (rank.find("E") != std::string::npos) return 2;
        return 1;
    }


    std::string questPlayableLocationHint(const Quest& quest)
    {
        if (quest.objectiveType == "service")
        {
            return quest.guildQuest ? "Guilde > Traiter un service de guilde" : "Retourner voir le contact concerné";
        }

        if (quest.objectiveType == "combat")
        {
            if (questContainsText(quest, "humano") || questContainsText(quest, "embuscade") || questContainsText(quest, "route")) return "Route commerciale ou combat contre humanoïdes";
            if (questContainsText(quest, "mort") || questContainsText(quest, "ombre") || questContainsText(quest, "os")) return "Cimetière oublié / Ruines effondrées";
            if (questContainsText(quest, "mini-boss") || questContainsText(quest, "menace") || questContainsText(quest, "élite") || questContainsText(quest, "elite")) return "Exploration audacieuse ou combat adapté au niveau";
            return "Combats PvE classiques contre la famille indiquée";
        }

        if (quest.intercityMission || quest.objectiveType == "intercity_information" || quest.objectiveType == "intercity_material")
        {
            const std::string next = IntercityQuestSystem::nextDestinationName(quest);
            return next.empty() ? "Guilde > contrat inter-ville (destination fixée à l'acceptation)" : "Voyage inter-ville > " + next;
        }

        if (quest.objectiveType == "livraison" && !quest.requiredMaterialId.empty())
        {
            return "Explorer/récupérer le matériau demandé, puis revenir au contact";
        }

        if (quest.objectiveType == "livraison")
        {
            return "Exploration > Route commerciale";
        }

        if (quest.objectiveType == "exploration" || quest.objectiveType == "bestiaire")
        {
            if (questContainsText(quest, "lanterne") || questContainsText(quest, "mycélium") || questContainsText(quest, "mycelium") || questContainsText(quest, "résine") || questContainsText(quest, "resine")) return "Exploration > Bocage aux lanternes";
            if (questContainsText(quest, "cloche") || questContainsText(quest, "sanctuaire") || questContainsText(quest, "serment") || questContainsText(quest, "temple")) return "Exploration > Temple des cloches fendues";
            if (questContainsText(quest, "brume bleue") || questContainsText(quest, "canaux") || questContainsText(quest, "barque") || questContainsText(quest, "roseau")) return "Exploration > Canaux de brume bleue";
            if (questContainsText(quest, "craie") || questContainsText(quest, "carrière") || questContainsText(quest, "carriere") || questContainsText(quest, "géant") || questContainsText(quest, "geant")) return "Exploration > Carrière des os blancs";
            if (questContainsText(quest, "pont") || questContainsText(quest, "contreband") || questContainsText(quest, "dette") || questContainsText(quest, "jeton")) return "Exploration > Marché sous les ponts";
            if (questContainsText(quest, "statue") || questContainsText(quest, "jardin") || questContainsText(quest, "pierre pleureuse") || questContainsText(quest, "rose pétrifiée")) return "Exploration > Jardin des statues qui pleurent";
            if (questContainsText(quest, "argile") || questContainsText(quest, "sel lunaire") || questContainsText(quest, "désert") || questContainsText(quest, "desert")) return "Exploration > Désert d'argile rouge";
            if (questContainsText(quest, "quartier") || questContainsText(quest, "contrat") || questContainsText(quest, "vieilles pièces") || questContainsText(quest, "carte de verre")) return "Exploration > Quartier abandonné";
            if (questContainsText(quest, "mine") || questContainsText(quest, "ressort") || questContainsText(quest, "fer froid") || questContainsText(quest, "clou")) return "Exploration > Mine sifflante";
            if (questContainsText(quest, "ruine") || questContainsText(quest, "relais") || questContainsText(quest, "archive")) return "Exploration > Ruines effondrées";
            if (questContainsText(quest, "cimetière") || questContainsText(quest, "cimetiere") || questContainsText(quest, "mort") || questContainsText(quest, "ombre")) return "Exploration > Cimetière oublié";
            if (questContainsText(quest, "slime") || questContainsText(quest, "gélatine") || questContainsText(quest, "gelatine")) return "Exploration > Mares gélatineuses";
            if (questContainsText(quest, "marais") || questContainsText(quest, "boue") || questContainsText(quest, "noy")) return "Exploration > Marais trouble";
            if (questContainsText(quest, "forêt") || questContainsText(quest, "foret") || questContainsText(quest, "plante")) return "Exploration > Forêt ancienne";
            if (questContainsText(quest, "montagne") || questContainsText(quest, "froid") || questContainsText(quest, "métal") || questContainsText(quest, "metal") || questContainsText(quest, "forge")) return "Exploration > Montagne froide ou Ruines effondrées";
            if (questContainsText(quest, "route") || questContainsText(quest, "livraison") || questContainsText(quest, "village") || questContainsText(quest, "client") || questContainsText(quest, "caisse")) return "Exploration > Route commerciale";
            if (quest.location.empty() || questContainsText(quest, "guilde")) return "Exploration > zone marquée [Objectif de quête probable]";
            return "Exploration > " + quest.location;
        }

        if (quest.location.empty())
        {
            return "À confirmer depuis le journal ou le contact";
        }

        return quest.location;
    }


    void tryGrantQuestTitle(Player& player, std::vector<std::string>& resultLines, const std::string& title, const std::string& reason)
    {
        if (title.empty())
        {
            return;
        }

        if (player.grantTitle(title))
        {
            resultLines.push_back("Titre obtenu : " + title + ".");
            if (!reason.empty())
            {
                resultLines.push_back("  > " + reason);
            }
        }
    }

    void applyQuestTitleRewards(Player& player, const Quest& quest, std::vector<std::string>& resultLines)
    {
        if (!quest.guildQuest)
        {
            return;
        }

        const int questPower = rankPowerForQuestReward(quest.rank);
        if (isCountedHuntQuest(quest))
        {
            tryGrantQuestTitle(player, resultLines, "Chasseur de guilde", "Première chasse chiffrée officiellement validée.");

            if (questPower >= rankPowerForQuestReward("B"))
            {
                tryGrantQuestTitle(player, resultLines, "Chasseur confirmé", "Chasse de rang B ou supérieur validée sans transformer le danger en simple routine.");
            }

            if (questPower >= rankPowerForQuestReward("S"))
            {
                tryGrantQuestTitle(player, resultLines, "Grand chasseur de guilde", "Chasse de rang S ou supérieur validée avec assez de preuves pour la carte magique.");
            }

            if (questDialogueContainsAny(quest, {"rat", "slime", "gobelin", "araignée", "araignee", "insect"}))
            {
                tryGrantQuestTitle(player, resultLines, "Nettoyeur de nuisibles", "Contrat de nuisibles validé : petit danger, vraie utilité pour les habitants.");
            }

            if (questDialogueContainsAny(quest, {"loup", "ours", "bête", "bete", "bêtes lourdes", "betes lourdes"}))
            {
                tryGrantQuestTitle(player, resultLines, "Pisteur de bêtes", "Chasse de créature naturelle validée avec suivi de terrain.");
            }

            if (questDialogueContainsAny(quest, {"squelette", "goule", "revenant", "mort-vivant", "morts-vivants", "tombe", "cimetière", "cimetiere"}))
            {
                tryGrantQuestTitle(player, resultLines, "Gardien des tombes", "Présence morte-vivante nettoyée sans laisser la guilde inventer une fausse paix.");
            }

            if (isArtificialHuntQuest(quest))
            {
                tryGrantQuestTitle(player, resultLines, "Briseur d'automates", "Créature artificielle neutralisée : automate, golem, armure vivante, statue ou pantin animé.");
            }

            if (questDialogueContainsAny(quest, {"draconide", "drake"}))
            {
                tryGrantQuestTitle(player, resultLines, "Traqueur de draconides", "Contrat draconique validé sans prétendre avoir réglé toute la région.");
            }

            if (questDialogueContainsAny(quest, {"dragon"}))
            {
                tryGrantQuestTitle(player, resultLines, "Tueur de dragon", "Chasse visant des dragons validée par la guilde.");
            }

            if (questDialogueContainsAny(quest, {"démon", "demon", "infernal"}))
            {
                tryGrantQuestTitle(player, resultLines, "Fléau infernal", "Présence démoniaque réduite et notée par la guilde.");
            }

            if (questDialogueContainsAny(quest, {"rat", "rats"}))
            {
                tryGrantQuestTitle(player, resultLines, "Ratier des caves", "Nuisibles de cave assez souvent nettoyés pour que les intendants retiennent le nom.");
            }
            if (questDialogueContainsAny(quest, {"gobelin", "gobelins"}))
            {
                tryGrantQuestTitle(player, resultLines, "Gobelinophobe administratif", "La guilde a dû écrire trop de fois le mot gobelin dans tes preuves de chasse.");
            }
            if (questDialogueContainsAny(quest, {"slime", "slimes"}))
            {
                tryGrantQuestTitle(player, resultLines, "Fléau des slimes", "Les résidus collants finissent par former une réputation.");
            }
            if (questDialogueContainsAny(quest, {"loup", "loups", "crocs"}))
            {
                tryGrantQuestTitle(player, resultLines, "Morsure rendue", "Chasses à crocs validées sans laisser la meute décider du rapport.");
            }
            if (questDialogueContainsAny(quest, {"araignée", "araignee", "insect", "nid"}))
            {
                tryGrantQuestTitle(player, resultLines, "Tisseur coupé", "Nids, fils ou insectoïdes nettoyés assez proprement pour marquer le registre.");
            }
            if (questPower >= rankPowerForQuestReward("SSS") && questDialogueContainsAny(quest, {"nid impossible", "source", "zone morte", "éradication", "eradication"}))
            {
                tryGrantQuestTitle(player, resultLines, "Bourreau des nids impossibles", "Source de monstres traitée à un niveau que la guilde garde volontairement flou.");
            }
        }

        if (questDialogueContainsAny(quest, {"anomalie", "interface", "hallucination", "caractères", "caracteres", "faux pve", "cible"}))
        {
            tryGrantQuestTitle(player, resultLines, "Lecteur d'anomalies", "Contrat lié aux affichages faux, cibles instables ou hallucinations validé.");
            if (questPower >= rankPowerForQuestReward("A"))
            {
                tryGrantQuestTitle(player, resultLines, "Œil fissuré", "Contrat d'anomalie assez sérieux pour apprendre à douter de l'affichage.");
            }
            if (questPower >= rankPowerForQuestReward("S"))
            {
                tryGrantQuestTitle(player, resultLines, "Celui qui recompte les cibles", "Contrat où le nombre d'ennemis, de témoins ou de cibles ne reste pas fiable.");
            }
        }

        if (quest.objectiveType == "service")
        {
            tryGrantQuestTitle(player, resultLines, "Aide de quartier", "Service de guilde validé : utile sans forcément devenir héroïque.");
            if (questDialogueContainsAny(quest, {"tri de sac", "inventaire trop", "sac trop"}))
            {
                tryGrantQuestTitle(player, resultLines, "Sac discipliné", "Inventaire trié sans sacrifier l'objet utile au nom du poids.");
            }
            if (questDialogueContainsAny(quest, {"armure mal ajustée", "armure mal ajustee", "sangles", "morphologie", "semi-humain"}))
            {
                tryGrantQuestTitle(player, resultLines, "Armurier qui écoute", "Équipement adapté à une morphologie au lieu d'être serré au hasard.");
            }
            if (questPower >= rankPowerForQuestReward("A") && questDialogueContainsAny(quest, {"noble", "client", "politique", "royal", "trois clients", "témoins", "temoins"}))
            {
                tryGrantQuestTitle(player, resultLines, "Négociateur de crise", "Mission sociale sensible réglée sans que le panneau devienne un champ de bataille.");
            }
        }

        if (quest.objectiveType == "exploration")
        {
            tryGrantQuestTitle(player, resultLines, "Éclaireur de route", "Exploration validée avec assez de retour pour aider les prochains.");
            if (questDialogueContainsAny(quest, {"frontière", "frontiere", "biome", "carte", "limite"}))
            {
                tryGrantQuestTitle(player, resultLines, "Cartographe de biome", "Mission où le terrain comptait vraiment, pas juste le niveau de la cible.");
            }
            if (questPower >= rankPowerForQuestReward("A") && questDialogueContainsAny(quest, {"frontière", "frontiere", "carte", "limite", "lieu impossible"}))
            {
                tryGrantQuestTitle(player, resultLines, "Marcheur de frontières", "Exploration d'une limite instable que la guilde ne peut pas dessiner simplement.");
            }
            if (questDialogueContainsAny(quest, {"ruine", "atelier", "caveau", "carrière", "carriere", "relais"}))
            {
                tryGrantQuestTitle(player, resultLines, "Pied sûr des ruines", "Retour d'un lieu ancien sans laisser le rapport devenir une épitaphe.");
            }
            if (questDialogueContainsAny(quest, {"brume", "canaux", "noyée", "noyee", "barque", "eau"}))
            {
                tryGrantQuestTitle(player, resultLines, "Respiration de brume", "Mission menée dans un lieu où l'eau ou la brume brouillait la route.");
            }
            if (questDialogueContainsAny(quest, {"falaise", "corniche", "montagne", "drake", "draconide"}))
            {
                tryGrantQuestTitle(player, resultLines, "Corniche tenue", "Mission de hauteur ou de corniche validée sans tomber dans le décor.");
            }
        }

        if (quest.objectiveType == "bestiaire")
        {
            tryGrantQuestTitle(player, resultLines, "Archiviste de terrain", "Observation de terrain utile ajoutée aux registres de la guilde.");
            if (questPower >= rankPowerForQuestReward("B"))
            {
                tryGrantQuestTitle(player, resultLines, "Lecteur de traces", "Dossier complété sans transformer une rumeur en vérité gratuite.");
            }
            if (questDialogueContainsAny(quest, {"archive", "registre", "bestiaire vivant", "vivante", "pages"}))
            {
                tryGrantQuestTitle(player, resultLines, "Catalogue vivant", "Le registre semblait presque répondre, mais tu es revenu avec des notes utiles.");
            }
        }

        if (questDialogueContainsAny(quest, {"matériau", "materiau", "matériaux", "materiaux", "composant", "cuir", "rare", "rareté", "rarete", "boss"}))
        {
            tryGrantQuestTitle(player, resultLines, "Trieur de matériaux", "Composants, qualités ou lots douteux classés proprement.");
            if (questPower >= rankPowerForQuestReward("A"))
            {
                tryGrantQuestTitle(player, resultLines, "Inspecteur de reliques", "Matériau rare ou lié à une menace supérieure étudié sans le vendre trop vite.");
            }
            if (questDialogueContainsAny(quest, {"maudite", "maudit", "interface maudite", "qualité affichée", "qualite affichee", "rareté affichée", "rarete affichee"}))
            {
                tryGrantQuestTitle(player, resultLines, "Œil des composants maudits", "Lot dont l'affichage ou la qualité mentait, identifié sans se fier au premier chiffre.");
            }
        }

        if (questDialogueContainsAny(quest, {"prix", "taxe", "taxes", "stock", "stocks", "monnaie", "facture", "économie", "economie", "prime", "récompense", "recompense"}))
        {
            tryGrantQuestTitle(player, resultLines, "Contrôleur de prix", "Mission économique validée : le registre ne tombe pas juste tout seul.");
            if (questDialogueContainsAny(quest, {"crise", "réparations", "reparations", "ville en réparations", "tension"}))
            {
                tryGrantQuestTitle(player, resultLines, "Commis de crise", "Aide économique ou logistique apportée pendant une vraie tension de ville.");
            }
            if (questDialogueContainsAny(quest, {"convoi", "livraison", "caravane", "route commerciale"}))
            {
                tryGrantQuestTitle(player, resultLines, "Livreur sous tension", "Livraison fragile ou convoi maintenu malgré les risques.");
            }
            if (questDialogueContainsAny(quest, {"facture", "monnaie", "registre", "calcul", "prix"}))
            {
                tryGrantQuestTitle(player, resultLines, "Marchand qui recompte", "Un compte douteux a été repris sans faire semblant qu'il était clair.");
            }
        }

        if (questDialogueContainsAny(quest, {"semi-humain", "semi-humains", "sous-race", "race", "loup", "chat", "renard", "piaf", "lézard", "lezard"})
            && questDialogueContainsAny(quest, {"dialogue", "dispute", "remarque", "malentendu", "ville", "guilde", "client"}))
        {
            tryGrantQuestTitle(player, resultLines, "Médiateur semi-humain", "Mission sociale liée aux races ou sous-races réglée sans caricaturer le passif racial.");
            if (questPower >= rankPowerForQuestReward("B"))
            {
                tryGrantQuestTitle(player, resultLines, "Parole sans morsure", "Différence raciale respectée sans donner au joueur une solution magique gratuite.");
            }
        }

        if (questDialogueContainsAny(quest, {"scellé", "scelle", "classée", "classee", "interdit", "interdite", "porte fermée", "porte fermee"}))
        {
            tryGrantQuestTitle(player, resultLines, "Nom scellé par la guilde", "Contrat que la guilde préfère garder moins visible que les primes ordinaires.");
        }

        if (questDialogueContainsAny(quest, {"matériau", "materiau", "matériaux", "materiaux", "rare", "relique", "boss"})
            && questPower >= rankPowerForQuestReward("S"))
        {
            tryGrantQuestTitle(player, resultLines, "Main qui ne vend pas tout", "Ressource assez rare pour apprendre à ne pas transformer tout le loot en monnaie rapide.");
        }

        if (questPower >= rankPowerForQuestReward("Héros mondial") && questDialogueContainsAny(quest, {"frontière", "frontiere", "cartes", "carte", "région", "region"}))
        {
            tryGrantQuestTitle(player, resultLines, "Frontière refusée", "Région ou carte stabilisée alors qu'elle refusait de rester simple.");
        }

        if (questPower >= rankPowerForQuestReward("S"))
        {
            tryGrantQuestTitle(player, resultLines, "Sang-froid de rang S", "Contrat de très haut rang validé sans que le panneau prétende que c'était normal.");
        }
        if (questPower >= rankPowerForQuestReward("SS"))
        {
            tryGrantQuestTitle(player, resultLines, "Vétéran des contrats scellés", "Contrat scellé ou catastrophique ajouté au dossier permanent.");
        }
        if (questPower >= rankPowerForQuestReward("Héros mondial"))
        {
            tryGrantQuestTitle(player, resultLines, "Mandataire des rois", "Mission dont l'impact dépasse une simple ville.");
        }
        if (questPower >= rankPowerForQuestReward("Légende"))
        {
            tryGrantQuestTitle(player, resultLines, "Ligne vivante du registre", "Contrat si haut que le registre semble hésiter à l'écrire.");
        }

        if (questDialogueContainsAny(quest, {"réparations", "reparations", "réparer", "reparer", "rations", "dépôt", "depot", "défense", "defense"}))
        {
            tryGrantQuestTitle(player, resultLines, "Main des réparations", "Aide concrète apportée à une ville ou un dépôt au lieu d'attendre une récompense gratuite.");
        }

        if (questDialogueContainsAny(quest, {"rumeur", "témoins", "temoins", "panneau", "affiche", "ligne", "brouillé", "brouille"}))
        {
            tryGrantQuestTitle(player, resultLines, "Rumeur calmée", "Information instable vérifiée avant que la guilde ne panique.");
        }
    }

    bool questHintsAllowedByFrequency(const Player& player, const Quest& quest, bool titleOrRaceLine)
    {
        const std::string frequency = player.getInterfaceHintFrequency();
        if (frequency == "null")
        {
            return false;
        }

        const int maxHp = player.getMaxHp();
        const bool lowHealth = maxHp > 0 && player.getHp() * 100 <= maxHp * 35;
        const bool dangerousRank = rankPowerForQuestReward(quest.rank) >= rankPowerForQuestReward("S");
        const bool solidRank = rankPowerForQuestReward(quest.rank) >= rankPowerForQuestReward("B");
        const bool explicitPreparation = questDialogueContainsAny(quest, {
            "préparation", "preparation", "avant départ", "avant depart", "réparation", "reparation",
            "équipement", "equipement", "armure", "arme", "boss", "zone morte", "route condamnée", "route condamnee",
            "inspection", "sangle", "durabilité", "durabilite", "biome", "tanière", "taniere", "piste"
        });
        const bool fieldQuest = quest.objectiveType == "combat"
            || quest.objectiveType == "bounty"
            || quest.objectiveType == "exploration"
            || quest.objectiveType == "bestiaire";

        if (frequency == "forte")
        {
            return true;
        }
        if (frequency == "normal")
        {
            return lowHealth || dangerousRank || explicitPreparation || fieldQuest || (titleOrRaceLine && solidRank);
        }

        return lowHealth || dangerousRank || explicitPreparation;
    }

    std::vector<std::string> racialQuestContextLines(const Player& player, const Quest& quest)
    {
        std::vector<std::string> lines;
        if (!questHintsAllowedByFrequency(player, quest, true))
        {
            return lines;
        }

        const CharacterRace race = player.getRace();
        const bool isTracking = questDialogueContainsAny(quest, {"trace", "piste", "route", "sentier", "embuscade", "caravane", "convoi"});
        const bool isForest = questDialogueContainsAny(quest, {"forêt", "foret", "bocage", "ronce", "mousse", "plante", "vigne", "mycélium", "mycelium"});
        const bool isColdOrMountain = questDialogueContainsAny(quest, {"montagne", "froid", "givre", "glace", "neige", "falaise", "drake"});
        const bool isDesertOrHeat = questDialogueContainsAny(quest, {"désert", "desert", "argile", "sel lunaire", "dune", "chaleur"});
        const bool isRuinOrDeath = questDialogueContainsAny(quest, {"ruine", "archive", "cimetière", "cimetiere", "mort", "os", "ombre", "sépulture", "sepulture"});
        const bool isUrbanOrSocial = questDialogueContainsAny(quest, {"ville", "quartier", "client", "noble", "dette", "marché", "marche", "registre", "facture", "comptoir"});
        const bool isAnomaly = questDialogueContainsAny(quest, {"anomalie", "interface", "caractères", "caracteres", "cible", "hallucination", "faux pve"});

        switch (race)
        {
            case CharacterRace::SemiWolf:
                if (isTracking || isForest)
                {
                    lines.push_back("Réaction raciale : ton instinct de semi-loup accroche déjà une piste possible, sans confirmer l'identité de la cible.");
                }
                else
                {
                    lines.push_back("Réaction raciale : ton odorat capte la tension du lieu, utile pour sentir un danger mais pas pour révéler une faiblesse cachée.");
                }
                break;
            case CharacterRace::SemiDog:
                if (isTracking || isUrbanOrSocial)
                {
                    lines.push_back("Réaction raciale : ton côté semi-chien rend les consignes de protection et de piste plus naturelles à suivre.");
                }
                else
                {
                    lines.push_back("Réaction raciale : tu lis mieux l'humeur du client que le détail réel du danger.");
                }
                break;
            case CharacterRace::SemiCat:
                if (isRuinOrDeath || isAnomaly)
                {
                    lines.push_back("Réaction raciale : tes yeux de semi-chat remarquent les angles qui bougent trop vite, mais l'information reste une alerte, pas une vérité fiable.");
                }
                else
                {
                    lines.push_back("Réaction raciale : ton instinct d'évitement signale les endroits où il vaut mieux avancer lentement.");
                }
                break;
            case CharacterRace::SemiFox:
                if (isAnomaly || isUrbanOrSocial)
                {
                    lines.push_back("Réaction raciale : ton instinct de semi-renard sent une entourloupe possible dans les mots, les contrats ou les panneaux.");
                }
                else
                {
                    lines.push_back("Réaction raciale : tu remarques surtout ce que la demande évite de dire clairement.");
                }
                break;
            case CharacterRace::Kitsune:
                if (isAnomaly || isRuinOrDeath)
                {
                    lines.push_back("Réaction raciale : tes affinités d'illusion rendent la fiche plus suspecte, mais pas assez pour trier le vrai du faux sans enquête.");
                }
                else
                {
                    lines.push_back("Réaction raciale : tu sens que certaines formulations cachent une couche symbolique ou spirituelle.");
                }
                break;
            case CharacterRace::SemiBird:
                if (isColdOrMountain || isTracking)
                {
                    lines.push_back("Réaction raciale : ton sens du vent et des hauteurs donne une meilleure lecture du trajet prévu.");
                }
                else
                {
                    lines.push_back("Réaction raciale : tu repères vite les issues, mais la mission devra quand même être vérifiée sur place.");
                }
                break;
            case CharacterRace::SemiLizard:
                if (isDesertOrHeat)
                {
                    lines.push_back("Réaction raciale : ta résistance à la chaleur rend ce terrain moins intimidant qu'il ne devrait.");
                }
                else if (isColdOrMountain)
                {
                    lines.push_back("Réaction raciale : ton sang froid n'aime pas ce biome ; le journal note une prudence de température.");
                }
                else
                {
                    lines.push_back("Réaction raciale : tes écailles donnent confiance contre les petits frottements du terrain, pas contre les vraies erreurs.");
                }
                break;
            case CharacterRace::SemiHuman:
                lines.push_back("Réaction raciale : ton identité semi-humaine rend certains PNJ curieux ou prudents, sans bonus social automatique.");
                break;
            case CharacterRace::Elf:
                if (isForest)
                {
                    lines.push_back("Réaction raciale : ton affinité elfique rend les signes naturels plus lisibles, tant qu'ils ne sont pas corrompus.");
                }
                break;
            case CharacterRace::DarkElf:
                if (isRuinOrDeath || isUrbanOrSocial)
                {
                    lines.push_back("Réaction raciale : ton habitude des zones sombres rend les silences et les mensonges un peu moins confortables pour les autres.");
                }
                break;
            case CharacterRace::Dwarf:
                if (isColdOrMountain || questDialogueContainsAny(quest, {"mine", "forge", "métal", "metal", "pierre"}))
                {
                    lines.push_back("Réaction raciale : ton regard nain vérifie déjà la pierre, le métal et les risques d'effondrement.");
                }
                break;
            case CharacterRace::Gnome:
                if (questDialogueContainsAny(quest, {"machine", "automate", "registre", "archive", "interface", "engrenage"}))
                {
                    lines.push_back("Réaction raciale : ta curiosité gnome trouve la mécanique suspecte intéressante, ce qui est rarement rassurant.");
                }
                break;
            case CharacterRace::Halfling:
                lines.push_back("Réaction raciale : ton instinct de survie discret te rappelle qu'un petit détour vaut parfois mieux qu'un grand discours héroïque.");
                break;
            case CharacterRace::Tiefling:
                if (isRuinOrDeath || questDialogueContainsAny(quest, {"malédiction", "malediction", "démon", "demon", "infernal"}))
                {
                    lines.push_back("Réaction raciale : ton héritage infernal rend certaines traces plus familières, sans les rendre moins dangereuses.");
                }
                break;
            case CharacterRace::Aasimar:
                if (isRuinOrDeath || questDialogueContainsAny(quest, {"temple", "serment", "cloche", "malédiction", "malediction"}))
                {
                    lines.push_back("Réaction raciale : ta part céleste réagit faiblement, comme une mise en garde plutôt qu'une réponse.");
                }
                break;
            case CharacterRace::Vampire:
                if (isRuinOrDeath || isUrbanOrSocial)
                {
                    lines.push_back("Réaction raciale : ta présence vampirique attire quelques regards ; utile pour intimider, mauvais pour passer inaperçu.");
                }
                break;
            case CharacterRace::Demon:
                lines.push_back("Réaction raciale : la gérante surveille les mots avec prudence ; ta nature démoniaque peut tendre les échanges commerciaux ou sociaux.");
                break;
            case CharacterRace::Fairy:
                if (isForest || isAnomaly)
                {
                    lines.push_back("Réaction raciale : ta magie féerique frissonne devant les détails trop vivants ou trop faux du contrat.");
                }
                break;
            case CharacterRace::HalfDragon:
                if (isColdOrMountain || isDesertOrHeat || questDialogueContainsAny(quest, {"drake", "dragon", "draconique"}))
                {
                    lines.push_back("Réaction raciale : ton sang draconique réagit au terrain et aux traces de créatures anciennes, sans identifier la menace à lui seul.");
                }
                break;
            case CharacterRace::Orc:
                if (quest.objectiveType == "combat")
                {
                    lines.push_back("Réaction raciale : ton tempérament orc rend l'approche frontale tentante, mais la guilde insiste quand même sur la lecture du terrain.");
                }
                break;
            default:
                break;
        }

        if (player.hasActiveCurse("anomaly_interface_desync") && isAnomaly)
        {
            lines.push_back("Malédiction active : la fiche semble te regarder en retour. Le journal marque cette réaction comme parasite, pas comme information fiable.");
        }

        return lines;
    }


    bool playerHasEquippedTitleContaining(const Player& player, const std::vector<std::string>& needles)
    {
        for (const std::string& title : player.getActiveTitles())
        {
            const std::string loweredTitle = lowerQuestDialogueText(title);
            for (const std::string& needle : needles)
            {
                if (loweredTitle.find(lowerQuestDialogueText(needle)) != std::string::npos)
                {
                    return true;
                }
            }
        }

        return false;
    }

    std::vector<std::string> equippedTitleQuestContextLines(const Player& player, const Quest& quest)
    {
        std::vector<std::string> lines;
        if (!questHintsAllowedByFrequency(player, quest, true))
        {
            return lines;
        }

        const std::vector<std::string>& equippedTitles = player.getActiveTitles();
        if (equippedTitles.empty())
        {
            return lines;
        }

        const bool economyQuest = questDialogueContainsAny(quest, {"prix", "taxe", "stock", "monnaie", "facture", "économie", "economie", "prime", "récompense", "recompense", "crise"});
        const bool materialQuest = questDialogueContainsAny(quest, {"matériau", "materiau", "matériaux", "materiaux", "composant", "cuir", "forge", "rare", "rareté", "rarete"});
        const bool anomalyQuest = questDialogueContainsAny(quest, {"anomalie", "interface", "hallucination", "cible", "faux pve", "caractères", "caracteres"});
        const bool huntQuest = isCountedHuntQuest(quest) || quest.objectiveType == "combat" || quest.objectiveType == "bounty";
        const bool socialQuest = questDialogueContainsAny(quest, {"client", "noble", "semi-humain", "semi-humains", "sous-race", "dialogue", "dispute", "ville", "guilde"});
        const bool biomeQuest = questDialogueContainsAny(quest, {"biome", "frontière", "frontiere", "forêt", "foret", "marais", "montagne", "désert", "desert", "brume", "corniche", "route"});

        bool matched = false;
        if (economyQuest && playerHasEquippedTitleContaining(player, {"prix", "marchand", "millionnaire", "banquier", "crise", "livreur", "coffre"}))
        {
            lines.push_back("Titres équipés : ta réputation économique aide surtout à obtenir des explications plus propres, pas une grosse remise gratuite.");
            matched = true;
        }
        if (materialQuest && playerHasEquippedTitleContaining(player, {"matériaux", "materiaux", "reliques", "composants", "vend pas tout", "automates"}))
        {
            lines.push_back("Titres équipés : le client te laisse regarder les composants d'un peu plus près, sans révéler leur usage final.");
            matched = true;
        }
        if (anomalyQuest && playerHasEquippedTitleContaining(player, {"anomal", "menu", "débogueur", "debug", "fissuré", "fissure", "cibles"}))
        {
            lines.push_back("Titres équipés : les mentions d'interface instable te rendent crédible... ou inquiétant. L'effet reste social, pas une immunité.");
            matched = true;
        }
        if (huntQuest && playerHasEquippedTitleContaining(player, {"chasseur", "tueur", "pisteur", "fléau", "fleau", "briseur", "traqueur", "tombeur"}))
        {
            lines.push_back("Titres équipés : la guilde note que ton identité affichée colle au danger. Petit respect, zéro garantie de survie.");
            matched = true;
        }
        if (socialQuest && playerHasEquippedTitleContaining(player, {"médiateur", "mediateur", "parole", "aide de quartier", "main fiable", "négociateur", "negociateur"}))
        {
            lines.push_back("Titres équipés : les PNJ commencent la discussion un peu moins sur la défensive, tant que tes actes suivent.");
            matched = true;
        }
        if (biomeQuest && playerHasEquippedTitleContaining(player, {"cartographe", "frontière", "frontiere", "corniche", "brume", "éclaireur", "eclaireur", "ruines"}))
        {
            lines.push_back("Titres équipés : les indications de terrain sont mieux prises au sérieux, mais le biome reste à lire sur place.");
            matched = true;
        }

        // FR: Pas de ligne générique à chaque quête : les titres équipés ne doivent ressortir que si le contrat leur donne vraiment un contexte.
        // EN: No generic line on every quest: equipped titles should surface only when the contract context matters.
        (void)matched;
        return lines;
    }

    bool shouldShowPassiveQuestAdvice(const Player& player, const Quest& quest)
    {
        return questHintsAllowedByFrequency(player, quest, false);
    }

    std::vector<std::string> passiveQuestContextLines(const Player& player, const Quest& quest)
    {
        std::vector<std::string> lines;
        if (!shouldShowPassiveQuestAdvice(player, quest))
        {
            return lines;
        }

        const bool combatQuest = quest.objectiveType == "combat" || quest.objectiveType == "bounty";
        const bool explorationQuest = quest.objectiveType == "exploration" || quest.objectiveType == "bestiaire";
        const bool materialQuest = questDialogueContainsAny(quest, {"matériau", "materiau", "composant", "réparation", "reparation", "forge", "cuir", "métal", "metal", "armure", "arme"});
        const bool routeQuest = questDialogueContainsAny(quest, {"route", "sentier", "convoi", "caravane", "piste", "frontière", "frontiere", "carte", "zone morte"});
        const bool familyQuest = questDialogueContainsAny(quest, {"famille", "bête", "bete", "slime", "gobelin", "mort-vivant", "automate", "dragon", "draconide", "démon", "demon"});

        auto addLimited = [&lines](const std::string& line) {
            if (lines.size() < 2)
            {
                lines.push_back(line);
            }
        };

        if (materialQuest && player.hasPassiveSkill("material_sorting_habit"))
        {
            addLimited("Rappel rare de passif : Tri des composants aide surtout à préparer le sac ou une réparation, sans révéler l'usage caché des matériaux.");
        }
        if ((materialQuest || combatQuest) && player.hasPassiveSkill("weapon_care_habit"))
        {
            addLimited("Rappel rare de passif : Soin d'arme te pousse à vérifier lame, manche, corde ou catalyseur avant une sortie longue.");
        }
        if ((materialQuest || explorationQuest) && player.hasPassiveSkill("armor_fit_memory"))
        {
            addLimited("Rappel rare de passif : Mémoire d'ajustement sert surtout à l'inspection d'armure, sangles et frottements avant départ.");
        }
        if (routeQuest && player.hasPassiveSkill("guild_route_memory"))
        {
            addLimited("Rappel rare de passif : Mémoire de route aide à relire les détours et délais, mais ne rend pas le trajet sûr.");
        }
        if ((routeQuest || explorationQuest) && player.hasPassiveSkill("cautious_pathing"))
        {
            addLimited("Rappel rare de passif : Pas prudent te fait vérifier sorties et repères surtout quand la mission sent mauvais.");
        }
        if ((combatQuest || explorationQuest) && player.hasPassiveSkill("threat_route_planner"))
        {
            addLimited("Rappel rare de passif : Plan de route dangereux aide à préparer la chasse ou l'exploration avant le premier coup.");
        }
        if (familyQuest && player.hasPassiveSkill("bestiary_family_reader"))
        {
            addLimited("Rappel rare de passif : Lecture des familles aide à classer la menace, pas à connaître ses faiblesses gratuitement.");
        }

        return lines;
    }

    std::vector<std::string> guildQuestAcceptedDialogueLines(const Player& player, const Quest& quest)
    {
        std::vector<std::string> lines;
        lines.push_back("La gérante pose un doigt sur la ligne du contrat.");

        if (quest.objectiveType == "combat")
        {
            lines.push_back("Elle précise que les témoins parlent d'une menace mobile, pas d'un simple sac de PV qui attend poliment.");
            lines.push_back("Si la zone devient trop calme, c'est probablement que quelque chose écoute déjà.");
        }
        else if (quest.objectiveType == "exploration" || quest.objectiveType == "bestiaire")
        {
            lines.push_back("Elle te demande de revenir avec des notes propres, pas juste avec une phrase du style 'j'ai vu un truc bizarre'.");
            lines.push_back("La guilde paie mieux les aventuriers qui savent lire le terrain avant de le piétiner.");
        }
        else if (quest.objectiveType == "livraison" || quest.objectiveType == "service")
        {
            lines.push_back("Elle résume le service demandé : rien d'héroïque sur le papier, mais les petites affaires tiennent parfois une ville entière.");
            lines.push_back("Le client veut du sérieux, pas une grande légende avec trois fautes dans son nom.");
        }
        else
        {
            lines.push_back("Elle reste vague, ce qui est rarement bon signe dans une guilde qui vend normalement le danger au mot près.");
        }

        lines.push_back("Zone/action annoncée : " + questPlayableLocationHint(quest) + ". La gérante précise que le panneau donne une piste jouable, pas une promesse de sécurité.");

        if (!quest.targetFamily.empty())
        {
            lines.push_back("Famille ciblée : " + quest.targetFamily + ". Elle recommande de noter ce qui est observé avant de tout régler à coups de panique.");
        }

        if (isCountedHuntQuest(quest))
        {
            lines.push_back("La gérante précise le chiffre : ce contrat demande " + std::to_string(quest.target) + " cible" + (quest.target > 1 ? "s" : "") + ", pas juste une sortie au hasard. Le rang de la quête augmente la quantité demandée.");
            if (isArtificialHuntQuest(quest))
            {
                lines.push_back("Elle ajoute que 'créature artificielle' signifie automate, golem, armure vivante, statue ou pantin animé : la guilde ne te demande pas de casser une maison.");
            }
        }

        if (quest.rank == "S" || quest.rank == "SS" || quest.rank == "SSS" || quest.rank == "Légende" || quest.rank == "Dieu")
        {
            lines.push_back("Avant de te laisser partir, elle ajoute que ce rang n'est pas une décoration : c'est une manière polie de prévenir les inconscients.");
        }

        std::vector<std::string> racialLines = racialQuestContextLines(player, quest);
        lines.insert(lines.end(), racialLines.begin(), racialLines.end());
        std::vector<std::string> titleLines = equippedTitleQuestContextLines(player, quest);
        lines.insert(lines.end(), titleLines.begin(), titleLines.end());
        std::vector<std::string> passiveLines = passiveQuestContextLines(player, quest);
        lines.insert(lines.end(), passiveLines.begin(), passiveLines.end());

        return lines;
    }

    std::vector<std::string> clientQuestAcceptedDialogueLines(const Player& player, const Quest& quest)
    {
        std::vector<std::string> lines;
        lines.push_back(quest.client + " garde la voix basse en détaillant la demande.");

        if (quest.objectiveType == "combat")
        {
            lines.push_back("Le problème a commencé par des bruits au loin, puis par des traces, puis par des gens qui ont arrêté de faire les malins.");
            lines.push_back("Le client ne veut pas seulement une victoire : il veut pouvoir dormir sans compter les ombres.");
        }
        else if (quest.objectiveType == "livraison")
        {
            lines.push_back("Ce qui manque paraît banal, mais tout devient urgent quand une boutique, un atelier ou une famille attend dessus.");
            lines.push_back("Le client te décrit rapidement où la trace se perd et ce qu'il ne faut pas confondre avec la bonne marchandise.");
        }
        else if (quest.objectiveType == "exploration" || quest.objectiveType == "bestiaire")
        {
            lines.push_back("Il ne demande pas de ramener le monde entier dans un sac, seulement assez d'informations pour éviter au prochain idiot de se perdre.");
            lines.push_back("Les détails du terrain comptent : couleur des traces, bruit des pierres, odeur trop forte, tout ce qui semble inutile jusqu'au moment où ça sauve une jambe.");
        }
        else
        {
            lines.push_back("Il ajoute quelques détails personnels, pas assez pour faire un roman, mais assez pour que la mission ressemble enfin à autre chose qu'une ligne de menu.");
        }

        lines.push_back("Lieu ou action évoquée : " + questPlayableLocationHint(quest) + ". Le client n'est pas certain de tout, mais il sait où chercher en premier.");

        if (!quest.targetFamily.empty())
        {
            lines.push_back("Indice donné : la demande semble liée à " + quest.targetFamily + ", sans garantie officielle tant que la guilde n'a rien vérifié.");
        }

        std::vector<std::string> racialLines = racialQuestContextLines(player, quest);
        lines.insert(lines.end(), racialLines.begin(), racialLines.end());
        std::vector<std::string> titleLines = equippedTitleQuestContextLines(player, quest);
        lines.insert(lines.end(), titleLines.begin(), titleLines.end());
        std::vector<std::string> passiveLines = passiveQuestContextLines(player, quest);
        lines.insert(lines.end(), passiveLines.begin(), passiveLines.end());

        return lines;
    }


std::vector<std::string> clientAmbientDialogueLines(
        const Player& player,
        const std::string& clientName,
        const ClientQuestCounts& counts
    )
    {
        std::vector<std::string> lines;
        const std::string raceText = toLowerChoiceText(player.getRaceText());
        if ((clientName == "Marchand inquiet" || clientName == "Prunigil le marchand")
            && (raceText.find("semi-renard") != std::string::npos || raceText.find("kitsune") != std::string::npos || raceText.find("gnome") != std::string::npos))
        {
            lines.push_back("Réaction raciale : le marchand surveille tes mots de près, comme s'il savait déjà que tu sais négocier.");
        }
        if ((clientName == "Villageois nerveux" || clientName == "Safa la pisteuse")
            && (raceText.find("semi-loup") != std::string::npos || raceText.find("semi-chien") != std::string::npos))
        {
            lines.push_back("Réaction raciale : on te parle plus volontiers de pistes, d'odeurs et de traces qu'à un aventurier sans flair.");
        }
        if ((clientName == "Sœur Cléria" || clientName == "Père Lior" || clientName == "Noé le sonneur")
            && (raceText.find("vampire") != std::string::npos || raceText.find("tieffelin") != std::string::npos || raceText.find("elfe noir") != std::string::npos))
        {
            lines.push_back("Réaction raciale : le temple reste poli, mais les regards sont plus prudents que chaleureux.");
        }

        if (clientName == "Maître de guilde")
        {
            lines.push_back("La gérante de guilde lève les yeux de son registre avant même que tu t'approches du comptoir.");

            if (counts.ready > 0)
            {
                lines.push_back("Elle tapote une pile de contrats terminés : certains tampons t'attendent déjà.");
            }
            else if (counts.active > 0)
            {
                lines.push_back("Elle ne sourit pas vraiment, mais son regard glisse vers les contrats que tu n'as pas encore fermés.");
            }
            else
            {
                lines.push_back("Elle te rappelle que les petites missions propres valent mieux qu'une grande mort ridicule.");
            }

            return lines;
        }

        if (clientName == "Mira")
        {
            lines.push_back("Mira garde son registre ouvert sur les pages les moins rassurantes.");
            lines.push_back("Elle ne cherche pas un héros gratuit : elle cherche quelqu'un capable d'écouter les besoins avant de courir dehors.");
        }
        else if (clientName == "Orren")
        {
            lines.push_back("Orren suit les routes avec un doigt lourd, comme si chaque pont avait une dette envers lui.");
            lines.push_back("Il ne demande pas d'aller loin. Il demande de revenir avec des repères qui ne mentent pas.");
        }
        else if (clientName == "Lysa")
        {
            lines.push_back("Lysa recompte des bandes propres et des flacons presque vides.");
            lines.push_back("Elle parle doucement, mais ses priorités sont nettes : herbes simples, symptômes notés, blessés vivants.");
        }
        else if (clientName == "Bram")
        {
            lines.push_back("Bram garde un marteau à la main même quand il ne frappe plus rien.");
            lines.push_back("Il accepte les promesses, mais seulement quand elles reviennent avec du métal, du cuir ou des outils encore utilisables.");
        }
        else if (clientName == "Soryn")
        {
            lines.push_back("Soryn protège ses archives de la poussière, des rumeurs et des aventuriers trop pressés.");
            lines.push_back("Il donnera des pistes quand les faits auront assez de poids pour ne pas devenir une légende idiote.");
            if (player.hasTitle("Triplement maudit") || player.hasTitle("Le quatrième problème"))
            {
                lines.push_back("En voyant tes marques surnaturelles, Soryn ouvre directement le registre des malédictions multiples : il ne plaisante plus sur les coïncidences.");
            }
            if (player.hasTitle("Témoin du marchand bleu"))
            {
                lines.push_back("Ton témoignage sur le marchand en armure bleue reste classé comme légende confirmée par une seule source étonnamment cohérente.");
            }
        }
        else if (clientName == "Nell la messagère")
        {
            lines.push_back("Nell garde sa sacoche contre elle comme si une mauvaise route pouvait encore la lui arracher.");
            if (player.hasStoryModeStarted() && player.getStoryChapter() >= 2 && player.getStoryStep() >= 8)
            {
                lines.push_back("Elle parle maintenant de bons de convoi, de routes courtes et d'encre froide avec assez de précision pour aider la ville.");
            }
            else
            {
                lines.push_back("Elle n'est pas seulement une survivante : elle devient la première voix capable de confirmer ce que le relais a entendu.");
            }
        }
        else if (clientName == "Forgeron")
        {
            lines.push_back("Le forgeron frappe le métal une dernière fois avant de parler, comme si la phrase devait aussi être trempée.");
            lines.push_back(player.getLevel() >= 8
                ? "À ton niveau, il ne demande plus seulement du fer : il veut des preuves que la route n'a pas menti."
                : "Il commence par une demande simple, mais ses yeux vérifient déjà l'état de ton équipement.");
        }
        else if (clientName == "Alchimiste")
        {
            lines.push_back("L'alchimiste tient un flacon trop coloré pour être entièrement rassurant.");
            lines.push_back("Elle promet que cette fois, la fumée devrait rester dans le récipient. Le mot 'devrait' fait tout le travail.");
        }
        else if (clientName == "Villageois nerveux")
        {
            lines.push_back("Le villageois regarde derrière lui avant chaque phrase.");
            lines.push_back("Il ne sait pas nommer la menace, mais il sait très bien ce que ça fait quand les volets restent fermés trop tôt.");
        }
        else if (clientName == "Marchand inquiet")
        {
            lines.push_back("Le marchand protège sa bourse d'une main et sa dignité de l'autre.");
            lines.push_back("Il insiste sur le fait qu'il n'a pas peur, seulement une relation très prudente avec les routes commerciales.");
        }
        else if (clientName == "Vendeur de composants")
        {
            lines.push_back("Le vendeur de composants désigne des bocaux où certaines choses bougent encore un peu.");
            lines.push_back("Il cherche des restes propres, pas une soupe héroïque impossible à identifier.");
        }
        else if (clientName == "Vendeur de matériaux")
        {
            lines.push_back("Le vendeur de matériaux passe un doigt sur une étagère presque vide.");
            lines.push_back("Il préfère payer une bonne pierre aujourd'hui plutôt qu'expliquer demain pourquoi tout l'atelier attend un miracle.");
        }
        else if (clientName == "Herboriste")
        {
            lines.push_back("L'herboriste parle doucement, mais ses ciseaux claquent avec une précision inquiétante.");
            lines.push_back("Elle veut des plantes intactes, pas des souvenirs verts collés au fond du sac.");
        }
        else if (clientName == "Armurier")
        {
            lines.push_back("L'armurier examine une cuirasse cabossée et soupire comme si le métal l'avait personnellement déçu.");
            lines.push_back("Il ne cherche pas seulement de quoi réparer : il cherche de quoi éviter que le prochain porteur revienne en pièces.");
        }
        else if (clientName == "Vendeur d'armes")
        {
            lines.push_back("Le vendeur d'armes aligne ses lames par taille, par prix, puis par mauvaise idée potentielle.");
            lines.push_back("Il demande des ressources capables de tenir un vrai choc, pas juste de briller sous la lampe.");
        }
        else if (clientName == "Vendeur de consommables")
        {
            lines.push_back("Le vendeur de consommables recompte des flacons scellés d'un air trop sérieux pour un simple marchand.");
            lines.push_back("Il rappelle qu'une potion vide au mauvais moment ressemble beaucoup à un dernier regret.");
        }
        else if (clientName == "Bibliothécaire")
        {
            lines.push_back("La bibliothécaire referme un livre épais en gardant un doigt sur la page, comme si le savoir pouvait s'enfuir.");
            lines.push_back("Elle ne promet pas une vérité complète, seulement assez de traces pour reconnaître un mensonge plus tard.");
        }
        else if (clientName == "Mila des lanternes" || clientName == "Orvan le récolteur de spores" || clientName == "Lysandre aux fioles claires")
        {
            lines.push_back(clientName + " baisse la voix : dans le bocage, même les lumières semblent écouter.");
            lines.push_back("Il veut une récolte propre, parce qu'une lanterne abîmée attire souvent quelque chose de plus grand.");
        }
        else if (clientName == "Safa la pisteuse" || clientName == "Boro le potier" || clientName == "Nelia du sel froid")
        {
            lines.push_back(clientName + " secoue la poussière rouge de ses manches avant de parler.");
            lines.push_back("Le désert d'argile paie bien ceux qui lisent les traces avant de courir après les fausses oasis.");
        }
        else if (clientName == "Maître Hulan" || clientName == "Rika des clés" || clientName == "Tomo le veilleur de rue")
        {
            lines.push_back(clientName + " garde une clé ancienne entre deux doigts, sans dire quelle porte elle ouvre.");
            lines.push_back("Le quartier abandonné a trop de maisons vides pour être honnête, et trop de contrats pour être mort.");
        }
        else if (clientName == "Bram le foreur" || clientName == "Sœur Elga" || clientName == "Pip l'engreneur")
        {
            lines.push_back(clientName + " parle avec une oreille tournée vers le sol, comme si la mine répondait.");
            lines.push_back("Dans la mine sifflante, les pièces utiles se trouvent souvent juste avant les bruits inquiétants.");
        }
        else if (clientName == "Sœur Cléria" || clientName == "Père Lior" || clientName == "Noé le sonneur")
        {
            lines.push_back(clientName + " garde une main près d'une cloche fendue, comme si elle pouvait encore dénoncer les menteurs.");
            lines.push_back("Le temple paie les preuves propres, mais déteste les rapports écrits comme des excuses.");
        }
        else if (clientName == "Batia des barques" || clientName == "Malo du quai bleu" || clientName == "Ysée la brumeuse")
        {
            lines.push_back(clientName + " sent la pluie froide et les cordes humides des canaux.");
            lines.push_back("Les canaux de brume bleue cachent les bons raccourcis, les mauvaises dettes et les barques qui reviennent seules.");
        }
        else if (clientName == "Tarek le carrier" || clientName == "Blanche des fossiles" || clientName == "Gorin au marteau pâle")
        {
            lines.push_back(clientName + " laisse de la craie blanche sur le comptoir en posant sa demande.");
            lines.push_back("La carrière a l'air vide, mais les empreintes trop grandes y sont rarement décoratives.");
        }
        else if (clientName == "Niko sous le pont" || clientName == "Vera aux dettes" || clientName == "Gilda la troqueuse")
        {
            lines.push_back(clientName + " sourit comme quelqu'un qui connaît le prix d'un silence et le revend plus cher.");
            lines.push_back("Au marché sous les ponts, même une petite commission peut finir avec trois témoins et zéro facture.");
        }
        else if (clientName == "Rosalie des statues" || clientName == "Ilan le jardinier muet" || clientName == "Dame Séraphine")
        {
            lines.push_back(clientName + " parle doucement, comme si les statues du jardin pouvaient répéter chaque mot.");
            lines.push_back("Le jardin semble noble, mais les roses de pierre ne poussent jamais sans raison.");
        }
        else
        {
            lines.push_back(clientName + " t'accueille avec une prudence qui sent la recommandation récente.");
            lines.push_back("Ce contact n'a pas encore de comptoir officiel, mais son problème semble déjà bien réel.");
        }

        if (player.hasStoryModeStarted() && player.getStoryChapter() >= 3)
        {
            const std::string routeChoice = StoryCampaign::getChapterThreeRouteChoice(player);
            const std::string convoyDecision = StoryCampaign::getChapterThreeConvoyDecision(player);

            if (clientName == "Mira")
            {
                if (routeChoice == "commerce") lines.push_back("Conséquence : Mira réserve maintenant des gardes aux cargaisons utiles, mais exige une liste avant chaque entrée.");
                else if (routeChoice == "secours") lines.push_back("Conséquence : Mira fait libérer les passages courts pour les blessés avant les chariots marchands.");
                else if (routeChoice == "recherche") lines.push_back("Conséquence : Mira accepte que des enquêteurs occupent une partie des réserves, tant que chaque preuve est numérotée.");

                if (convoyDecision == "marchandises") lines.push_back("Le convoi admis nourrit les étals, mais Mira fait vérifier chaque caisse revenue sans témoin.");
                else if (convoyDecision == "preuves") lines.push_back("Le convoi ne décharge que des preuves : la ville manque encore de marchandises, mais comprend mieux ce qui la menace.");
                else if (convoyDecision == "quarantaine") lines.push_back("Le convoi reste isolé hors des murs. Mira préfère un manque temporaire à une ville contaminée.");
            }
            else if (clientName == "Orren")
            {
                if (routeChoice == "commerce") lines.push_back("Orren râle contre les roues trop nombreuses, mais les nouvelles escortes lui donnent enfin des témoins réguliers.");
                else if (routeChoice == "secours") lines.push_back("Orren marque les abris et les demi-tours sûrs plutôt que les raccourcis rentables.");
                else if (routeChoice == "recherche") lines.push_back("Orren conserve désormais deux mesures pour chaque borne : celle de la route, et celle que la route prétend avoir.");
            }
            else if (clientName == "Lysa")
            {
                if (routeChoice == "secours") lines.push_back("Lysa reçoit plus vite les plantes et les blessés ; ses demandes portent désormais sur les cas que la route a modifiés.");
                else if (convoyDecision == "quarantaine") lines.push_back("Lysa supervise les signes suspects du convoi isolé et refuse qu'un symptôme soit appelé fatigue sans examen.");
                else if (convoyDecision == "marchandises") lines.push_back("Les caisses admises améliorent ses stocks, mais elle met de côté tout flacon dont l'étiquette ne correspond pas au départ déclaré.");
            }
            else if (clientName == "Bram")
            {
                if (routeChoice == "commerce") lines.push_back("Bram reçoit davantage de métal et de cuir. Il répare plus vite, tout en marquant les pièces revenues avec un poids impossible.");
                else if (convoyDecision == "quarantaine") lines.push_back("Bram ne touche pas encore la cargaison isolée ; il prépare des pinces et des caisses sacrificielles pour l'ouvrir sans exposer l'atelier.");
            }
            else if (clientName == "Soryn")
            {
                if (routeChoice == "recherche") lines.push_back("Soryn dispose enfin d'une route dédiée aux archives et aux prélèvements. Il devient presque agréable, ce qui reste inquiétant.");
                if (convoyDecision == "preuves") lines.push_back("Les preuves du convoi occupent une table entière : dates incompatibles, sceaux corrects et poussière venue d'un lieu absent.");
                else if (convoyDecision == "marchandises") lines.push_back("Soryn prélève un échantillon sur chaque cargaison avant que les marchands ne dispersent les indices.");
            }
            else if (clientName == "Nell la messagère")
            {
                if (routeChoice == "secours") lines.push_back("Nell transporte d'abord les appels de détresse et les listes de blessés, même quand les commerçants protestent.");
                else if (routeChoice == "commerce") lines.push_back("Nell accompagne les premiers convois réguliers et note les écarts de trajet au lieu de faire confiance aux horaires.");
                else if (routeChoice == "recherche") lines.push_back("Nell porte des enveloppes scellées entre Soryn, Eda et les équipes de terrain ; aucune copie ne voyage seule.");
            }
            else if (clientName == "Eda")
            {
                if (convoyDecision == "marchandises") lines.push_back("Eda recompte les stocks admis et isole tout surplus que personne n'a déclaré au départ.");
                else if (convoyDecision == "preuves") lines.push_back("Eda ne comptabilise plus seulement les caisses : elle comptabilise les contradictions entre les caisses.");
                else if (convoyDecision == "quarantaine") lines.push_back("Eda tient deux inventaires séparés, l'un pour la ville et l'autre pour ce qui attend encore derrière les barrières.");
            }
        }

        if (counts.ready > 0)
        {
            lines.push_back("Le contact remarque aussi que tu as déjà quelque chose à rendre ici.");
        }
        else if (counts.active > 0)
        {
            lines.push_back("Il garde un oeil sur les demandes en cours, sans presser plus que nécessaire.");
        }

        return lines;
    }


}
