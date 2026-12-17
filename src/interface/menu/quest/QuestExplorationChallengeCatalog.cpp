// EN: QuestExplorationChallengeCatalog.cpp provides the pools of field exploration and guild service micro-challenges.
// FR: QuestExplorationChallengeCatalog.cpp fournit les catalogues de micro-épreuves d'exploration et de services de guilde.

#include "interface/menu/quest/QuestExplorationChallengeCatalog.hpp"
#include "interface/menu/quest/QuestMenuInternalSupport.hpp"
#include "quest/QuestObjectiveSystem.hpp"

#include <cctype>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace QuestExplorationChallengeCatalog
{
    using QuestMenuInternalSupport::toLowerChoiceText;

    std::vector<ExplorationFieldChallenge> buildExplorationFieldChallenges(const std::string& biomeName)
    {
        using Challenge = ExplorationFieldChallenge;
        std::vector<Challenge> challenges = {
            {
                "generic_orientation",
                "ÉPREUVE D'ORIENTATION",
                "Tu dois choisir rapidement une méthode avant de t'enfoncer plus loin.",
                {{1, "Marquer un repère discret et écouter la zone"}, {2, "Courir vers le premier bruit"}, {3, "Jeter une pierre très loin pour voir"}},
                1,
                "Bonne approche : tu avances avec un vrai repère, pas juste au feeling.",
                "Mauvaise approche : tu avances quand même, mais ton repère est moins fiable."
            },
            {
                "generic_calculation_markers",
                "ÉPREUVE DE CALCUL",
                "Tu disposes de 15 balises à répartir sur 3 chemins égaux. Combien de balises par chemin ?",
                {{1, "4 balises"}, {2, "5 balises"}, {3, "6 balises"}},
                2,
                "Calcul propre : chaque chemin reçoit assez de repères.",
                "Erreur de calcul : tu corriges la répartition, mais tu perds un peu de temps."
            },
            {
                "generic_french_notes",
                "ÉPREUVE DE FRANÇAIS",
                "Quelle phrase est correcte pour ton carnet de terrain ?",
                {{1, "Les traces sont récentes."}, {2, "Les trace sont récente."}, {3, "Les traces est récentes."}},
                1,
                "Note claire : ton carnet reste lisible et exploitable pour la guilde.",
                "Note maladroite : tu comprends l'idée, mais le rapport sera moins utile."
            },
            {
                "generic_observation",
                "ÉPREUVE D'OBSERVATION",
                "Le vent efface les traces légères. Quel indice vérifier en premier ?",
                {{1, "Les marques profondes près des pierres"}, {2, "Une feuille qui bouge"}, {3, "Le nuage le plus proche"}},
                1,
                "Observation utile : tu conserves un indice que le vent ne peut pas effacer.",
                "Observation faible : tu reviens vers les pierres après avoir suivi un faux indice."
            },
            {
                "generic_supply_weight",
                "ÉPREUVE DE CHARGEMENT",
                "Quatre sacs pèsent 3 kg chacun. Quel poids total ajoutes-tu à ton équipement ?",
                {{1, "7 kg"}, {2, "12 kg"}, {3, "16 kg"}},
                2,
                "Charge calculée : tu répartis le poids avant qu'il ne devienne un problème.",
                "Charge mal estimée : une sangle te rappelle brutalement le vrai total."
            },
            {
                "generic_safe_water",
                "ÉPREUVE DE SURVIE",
                "Tu trouves une eau claire dans une zone inconnue. Quelle réaction est la plus sûre ?",
                {{1, "La boire immédiatement"}, {2, "La filtrer ou la faire bouillir avant"}, {3, "La mélanger avec une potion"}},
                2,
                "Prudence utile : l'eau devient une ressource au lieu d'un pari.",
                "Choix risqué : tu renonces juste avant de transformer une pause en maladie."
            },
            {
                "generic_signal_code",
                "ÉPREUVE DE SIGNAL",
                "Ton groupe utilise deux coups courts puis un long pour signaler un danger. Quel motif reproduire ?",
                {{1, "Court, court, long"}, {2, "Long, court, long"}, {3, "Trois coups longs"}},
                1,
                "Signal exact : la zone reçoit le message sans attirer tout ce qui vit autour.",
                "Signal confus : personne ne sait si tu annonces un danger ou le repas."
            },
            {
                "generic_distance_pace",
                "ÉPREUVE D'ALLURE",
                "Tu parcours 2 km par heure pendant 3 heures. Quelle distance as-tu couverte ?",
                {{1, "5 km"}, {2, "6 km"}, {3, "8 km"}},
                2,
                "Allure maîtrisée : ton estimation correspond enfin au terrain.",
                "Estimation fausse : la carte te semble soudain plus longue que prévu."
            },
            {
                "generic_footprint_order",
                "ÉPREUVE DE DÉDUCTION",
                "Une empreinte nette recouvre une empreinte effacée. Laquelle est la plus récente ?",
                {{1, "L'empreinte nette au-dessus"}, {2, "L'empreinte effacée dessous"}, {3, "Impossible à savoir"}},
                1,
                "Déduction propre : tu lis l'ordre des passages sans inventer une histoire.",
                "Déduction fragile : tu reprends les couches une par une avant de continuer."
            },
            {
                "generic_inventory_count",
                "ÉPREUVE D'INVENTAIRE",
                "Tu avais 9 torches et en utilises 2. Combien t'en reste-t-il ?",
                {{1, "6"}, {2, "7"}, {3, "11"}},
                2,
                "Inventaire juste : tu sais exactement combien de nuits tu peux encore éclairer.",
                "Inventaire faux : tu recompte avant que l'obscurité ne fasse le calcul pour toi."
            }
        };

        auto setChallengeCategory = [&](const std::string& id, const std::string& category) {
            for (Challenge& challenge : challenges)
            {
                if (challenge.id == id)
                {
                    challenge.category = category;
                    return;
                }
            }
        };

        setChallengeCategory("generic_orientation", "orientation");
        setChallengeCategory("generic_calculation_markers", "logistique");
        setChallengeCategory("generic_french_notes", "rapport de terrain");
        setChallengeCategory("generic_observation", "observation");
        setChallengeCategory("generic_supply_weight", "logistique");
        setChallengeCategory("generic_safe_water", "survie");
        setChallengeCategory("generic_signal_code", "communication");
        setChallengeCategory("generic_distance_pace", "orientation");
        setChallengeCategory("generic_footprint_order", "pistage");
        setChallengeCategory("generic_inventory_count", "logistique");

        challenges.push_back({"generic_map_scale", "ÉPREUVE DE CARTOGRAPHIE", "Sur ta carte, 1 cm représente 2 km. Deux repères sont séparés de 3 cm. Quelle distance réelle les sépare ?", {{1, "5 km"}, {2, "6 km"}, {3, "8 km"}}, 2, "Échelle comprise : ton détour reste mesurable.", "Échelle mal lue : tu reprends la carte avant de transformer trois centimètres en expédition.", 3, "cartographie"});
        challenges.push_back({"generic_weather_shelter", "ÉPREUVE DE MÉTÉO", "Le vent forcit et des nuages très sombres arrivent vite. Quel choix protège le mieux une courte pause ?", {{1, "Le point le plus haut"}, {2, "Un abri bas, stable et hors d'un lit de rivière"}, {3, "Sous l'arbre isolé le plus grand"}}, 2, "Abri cohérent : tu évites d'ajouter la météo à la liste des monstres.", "Abri douteux : tu changes d'idée avant que le ciel ne tranche.", 3, "météo"});
        challenges.push_back({"generic_first_aid", "ÉPREUVE DE PREMIERS SOINS", "Une petite coupure saigne après avoir accroché une roche sale. Quel geste vient d'abord ?", {{1, "Nettoyer puis protéger la plaie"}, {2, "Mettre de la terre dessus"}, {3, "Continuer sans regarder"}}, 1, "Soin simple : tu évites qu'une égratignure devienne une vraie gêne.", "Mauvais réflexe : ton kit de soin te rappelle sa raison d'exister.", 4, "premiers soins"});
        challenges.push_back({"generic_camp_position", "ÉPREUVE DE CAMPEMENT", "Tu dois poser un camp temporaire. Quel emplacement paraît le plus raisonnable ?", {{1, "Au fond d'une ravine"}, {2, "Sur un sol sec, visible et hors du passage principal"}, {3, "Juste devant une tanière vide"}}, 2, "Camp propre : le repos n'annonce pas ta présence à toute la zone.", "Camp mal choisi : quelques indices suffisent à te faire déménager.", 3, "campement"});
        challenges.push_back({"generic_rope_length", "ÉPREUVE DE CORDAGE", "Tu as 18 m de corde. Tu réserves 3 m pour les nœuds et la sécurité. Quelle longueur reste réellement utilisable ?", {{1, "15 m"}, {2, "16 m"}, {3, "21 m"}}, 1, "Marge gardée : la corde est comptée comme du matériel, pas comme une promesse.", "Mauvais calcul : tu mesures avant d'apprendre la réponse au bord d'un vide.", 3, "cordage"});
        challenges.push_back({"generic_torch_reserve", "ÉPREUVE DE RESSOURCES", "Quatre torches durent chacune environ une heure et tu veux garder une torche de secours. Combien d'heures peux-tu planifier sans toucher à la réserve ?", {{1, "2 heures"}, {2, "3 heures"}, {3, "4 heures"}}, 2, "Réserve respectée : tu ne dépenses pas ta dernière lumière sur le trajet aller.", "Réserve oubliée : tu recompte avant de confondre autonomie et optimisme.", 3, "ressources"});
        challenges.push_back({"generic_crossing_tracks", "ÉPREUVE DE PISTAGE", "Deux pistes se croisent. L'une recouvre nettement l'autre au point de croisement. Que peux-tu conclure ?", {{1, "La piste du dessus est passée après"}, {2, "La piste du dessous est forcément animale"}, {3, "Les deux sont exactement simultanées"}}, 1, "Lecture correcte : l'ordre des passages devient un indice exploitable.", "Conclusion trop rapide : tu reviens aux couches visibles plutôt qu'à ton intuition.", 4, "pistage"});
        challenges.push_back({"generic_pack_balance", "ÉPREUVE D'ÉQUIPEMENT", "Ton sac tire fortement d'un seul côté. Quelle correction est la plus saine avant de repartir ?", {{1, "Répartir les objets lourds près du centre"}, {2, "Ajouter du poids de l'autre côté"}, {3, "Desserrer toutes les sangles"}}, 1, "Charge recentrée : tes épaules te remercieront plus tard.", "Correction bancale : tu réorganises avant que le sac ne décide de ta trajectoire.", 3, "équipement"});
        challenges.push_back({"generic_return_bearing", "ÉPREUVE DE RETOUR", "Tu pars plein nord sur une ligne simple. Sans détour, quelle direction générale te ramène vers ton point de départ ?", {{1, "Nord"}, {2, "Sud"}, {3, "Est"}}, 2, "Retour évident mais vérifié : même les choses simples méritent un repère.", "Direction fausse : mieux vaut corriger ici que plusieurs heures plus tard.", 3, "orientation"});
        challenges.push_back({"generic_bridge_load", "ÉPREUVE DE PASSAGE", "Une vieille passerelle supporte 120 kg. Deux sacs de 25 kg accompagnent un aventurier de 65 kg. Quel poids total passe ?", {{1, "90 kg"}, {2, "115 kg"}, {3, "130 kg"}}, 2, "Charge sous la limite : tu traverses sans demander au bois de faire un miracle.", "Total faux : les planches grincent assez pour provoquer un nouveau calcul.", 4, "estimation"});
        challenges.push_back({"generic_signal_visibility", "ÉPREUVE DE SIGNAL", "Ton groupe doit retrouver ton passage sans attirer toute la région. Quel repère est le plus discret ?", {{1, "Un petit ruban placé à hauteur convenue"}, {2, "Un feu énorme"}, {3, "Des cris réguliers"}}, 1, "Signal discret : tes alliés le voient, la moitié du biome non.", "Signal trop voyant : tu choisis finalement quelque chose de moins spectaculaire.", 3, "communication"});
        challenges.push_back({"generic_stream_direction", "ÉPREUVE DE TERRAIN", "Tu suis un petit cours d'eau pour rejoindre une vallée située en aval. Dans quel sens progresses-tu ?", {{1, "Contre le courant"}, {2, "Dans le sens du courant"}, {3, "Perpendiculairement sans regarder"}}, 2, "Lecture du terrain : l'eau te sert de repère plutôt que d'obstacle.", "Mauvaise direction : le courant finit par te corriger.", 3, "cartographie"});

        auto addBiomeChallenge = [&](const Challenge& challenge) {
            Challenge contextual = challenge;
            contextual.category = "terrain local";
            challenges.push_back(contextual);
        };

        if (biomeName == "Plaine sauvage")
        {
            addBiomeChallenge({"plain_grass_direction", "ÉPREUVE DE PLAINE", "Les herbes sont couchées vers l'est sur une large bande. Quelle hypothèse vérifier en premier ?", {{1, "Un passage récent venant de l'ouest"}, {2, "Une pluie verticale"}, {3, "Une pierre immobile"}}, 1, "Lecture juste : tu distingues un passage d'un simple mouvement du vent.", "Lecture trop rapide : tu observes plus longtemps avant de choisir une direction."});
            addBiomeChallenge({"plain_watch_rotation", "ÉPREUVE DE GARDE", "Trois aventuriers se relaient pendant 6 heures à parts égales. Combien de temps chacun surveille-t-il ?", {{1, "1 heure"}, {2, "2 heures"}, {3, "3 heures"}}, 2, "Relais propre : personne ne s'endort en prétendant que c'était son tour.", "Relais faux : la dispute dure presque aussi longtemps que la garde."});
        }
        else if (biomeName == "Route commerciale")
        {
            addBiomeChallenge({"road_wagon_tracks", "ÉPREUVE DE ROUTE", "Deux roues parallèles laissent quatre longues traces après deux chariots identiques. Combien de chariots sont passés ?", {{1, "Un"}, {2, "Deux"}, {3, "Quatre"}}, 2, "Comptage utile : tu sépares les véhicules des simples lignes dans la boue.", "Comptage hésitant : tu vérifies l'écartement avant de poursuivre."});
            addBiomeChallenge({"road_toll_change", "ÉPREUVE DE PÉAGE", "Un passage coûte 7 pièces et tu paies avec 10. Quelle monnaie doit revenir ?", {{1, "2 pièces"}, {2, "3 pièces"}, {3, "17 pièces"}}, 2, "Monnaie exacte : le péager comprend que tu comptes aussi vite que lui.", "Monnaie fausse : le sourire du péager devient beaucoup trop large."});
        }
        else if (biomeName == "Mares gélatineuses")
        {
            addBiomeChallenge({"slime_color_count", "ÉPREUVE GÉLATINEUSE", "Deux slimes bleus rejoignent trois slimes verts. Combien de slimes vois-tu au total ?", {{1, "4"}, {2, "5"}, {3, "6"}}, 2, "Comptage net : aucune masse colorée ne se cache dans ton total.", "Comptage faux : l'un des slimes se divise juste pour se moquer."});
            addBiomeChallenge({"slime_safe_step", "ÉPREUVE D'APPUI", "Une gelée brillante recouvre seulement le centre du passage. Où poses-tu le pied ?", {{1, "Au centre pour aller vite"}, {2, "Sur le bord sec et stable"}, {3, "Dans la flaque la plus profonde"}}, 2, "Appui sûr : tes bottes restent à toi.", "Appui mauvais : tu récupères ton pied avec un bruit humiliant."});
        }
        else if (biomeName == "Forêt ancienne")
        {
            addBiomeChallenge({"forest_moss", "ÉPREUVE DE SOUS-BOIS", "Quelle marque résiste le mieux sans blesser un arbre ancien ?", {{1, "Une entaille profonde"}, {2, "Un ruban récupérable sur une branche basse"}, {3, "Du feu sur l'écorce"}}, 2, "Repère respectueux : tu retrouves ta route sans transformer la forêt en ennemi.", "Repère agressif : tu renonces avant que les branches ne semblent se rapprocher."});
            addBiomeChallenge({"forest_canopy", "ÉPREUVE D'ÉCOUTE", "Des oiseaux cessent de chanter uniquement devant toi. Quelle réaction est la plus prudente ?", {{1, "Ralentir et observer la direction"}, {2, "Crier pour les faire revenir"}, {3, "Courir droit devant"}}, 1, "Silence compris : tu repères la zone qui inquiète la faune.", "Silence ignoré : une branche cassée te rappelle que la forêt prévenait."});
        }
        else if (biomeName == "Montagne froide")
        {
            addBiomeChallenge({"mountain_layers", "ÉPREUVE DE FROID", "Tu portes déjà deux couches et en ajoutes une. Combien de couches protègent maintenant ton torse ?", {{1, "2"}, {2, "3"}, {3, "4"}}, 2, "Préparation correcte : le froid reste un ennemi, pas une condamnation.", "Préparation confuse : tu recompte tes vêtements avant de perdre la sensation de tes doigts."});
            addBiomeChallenge({"mountain_avalanche", "ÉPREUVE DE CORNICHE", "La neige craque au-dessus de toi. Où cherches-tu d'abord un abri ?", {{1, "Sous une corniche rocheuse latérale"}, {2, "Au milieu de la pente"}, {3, "Sur la plaque qui craque"}}, 1, "Réflexe utile : tu quittes l'axe le plus exposé.", "Réflexe dangereux : tu changes de direction avant que la pente décide pour toi."});
        }
        else if (biomeName == "Marais trouble")
        {
            addBiomeChallenge({"swamp_bubbles", "ÉPREUVE DE MARAIS", "Des bulles remontent régulièrement devant toi. Quel geste est le plus sûr ?", {{1, "Tester le sol avec une perche depuis le bord"}, {2, "Sauter au centre"}, {3, "Allumer une torche au-dessus des bulles"}}, 1, "Test prudent : tu évites une poche profonde et peut-être inflammable.", "Geste risqué : l'odeur te convainc de ne pas terminer ton idée."});
            addBiomeChallenge({"swamp_board_count", "ÉPREUVE DE PASSERELLE", "Une passerelle demande 12 planches réparties sur 4 appuis. Combien par appui ?", {{1, "2"}, {2, "3"}, {3, "4"}}, 2, "Répartition propre : la passerelle ne choisit pas ton pied comme faiblesse.", "Répartition fausse : tu corriges avant de tester ton poids."});
        }
        else if (biomeName == "Ruines effondrées")
        {
            addBiomeChallenge({"ruins_arch", "ÉPREUVE DE RUINES", "Une arche fissurée perd de la poussière à chaque vibration. Quel passage privilégier ?", {{1, "Sous le centre de l'arche"}, {2, "Le détour dégagé le long du mur stable"}, {3, "Le sommet de l'arche"}}, 2, "Détour intelligent : les pierres restent au-dessus de toi au lieu de te rejoindre.", "Passage mauvais : une pluie de poussière suffit à te faire changer d'avis."});
            addBiomeChallenge({"ruins_symbols", "ÉPREUVE DE SYMBOLES", "Les plaques portent I, II, III puis V. Quel symbole manque ?", {{1, "IV"}, {2, "VI"}, {3, "X"}}, 1, "Suite comprise : le mécanisme accepte ton ordre.", "Suite ratée : une dalle grince jusqu'à ce que tu reprennes depuis le début."});
        }
        else if (biomeName == "Bocage aux lanternes")
        {
            addBiomeChallenge({"bocage_harvest", "ÉPREUVE DE RÉCOLTE", "Une lanterne de mycélium pulse doucement. Que fais-tu pour ne pas l'abîmer ?", {{1, "Couper la base d'un coup sec"}, {2, "Attendre que la lumière baisse puis détacher la terre autour"}, {3, "Souffler dessus pour l'éteindre"}}, 2, "Récolte intelligente : la lanterne reste presque intacte.", "Geste approximatif : une partie de sa lumière se perd."});
        }
        else if (biomeName == "Désert d'argile rouge")
        {
            addBiomeChallenge({"desert_tracks", "ÉPREUVE DE CALCUL SEC", "Tu notes 7 groupes de 6 traces. Combien de traces cela fait-il ?", {{1, "36"}, {2, "42"}, {3, "48"}}, 2, "Comptage propre : tu identifies la vraie piste.", "Comptage faux : tu repères l'erreur un peu trop tard."});
        }
        else if (biomeName == "Quartier abandonné")
        {
            addBiomeChallenge({"district_paperwork", "ÉPREUVE DE PAPERASSE", "Sur un formulaire de guilde, quelle formulation est la plus propre ?", {{1, "Les documents ont été remis."}, {2, "Les document on été remit."}, {3, "Les documents a été remis."}}, 1, "Formulaire propre : la guilde pourra l'exploiter.", "Formulaire sale : il reste compréhensible, mais pénible à relire."});
        }
        else if (biomeName == "Mine sifflante")
        {
            addBiomeChallenge({"mine_vibration", "ÉPREUVE DE LOGIQUE", "Un rail vibre toutes les 4 secondes. Entre la première et la cinquième vibration, combien de secondes passent ?", {{1, "16 secondes"}, {2, "20 secondes"}, {3, "24 secondes"}}, 1, "Logique nickel : tu comprends le rythme de la mine.", "Logique bancale : la mine te donne la réponse en vibrant sous tes pieds."});
        }
        else if (biomeName == "Verger des lucioles de fer")
        {
            addBiomeChallenge({"orchard_light", "ÉPREUVE DE LUMIÈRE", "Trois lucioles clignotent 2, 4 puis 6 fois. Quel rythme semble logique ensuite ?", {{1, "7"}, {2, "8"}, {3, "12"}}, 2, "Suite propre : tu synchronises ta marche avec l'essaim.", "Suite ratée : les lucioles se dispersent."});
        }
        else if (biomeName == "Archives noyées")
        {
            addBiomeChallenge({"archives_sorting", "ÉPREUVE DE CLASSEMENT", "Une archive porte les cotes A-12, A-13 et A-15. Quelle cote manque probablement ?", {{1, "A-14"}, {2, "B-12"}, {3, "A-16"}}, 1, "Classement net : la page accepte d'être lue.", "Classement faux : l'archive se referme."});
        }
        else if (biomeName == "Falaises des drakes gris")
        {
            addBiomeChallenge({"cliffs_rope", "ÉPREUVE DE CORDE", "Tu as 24 mètres de corde et 4 points d'ancrage égaux. Combien de mètres par point ?", {{1, "5 mètres"}, {2, "6 mètres"}, {3, "8 mètres"}}, 2, "Ancrage propre : la falaise te respecte presque.", "Mauvais partage : la corde tient, mais ton cœur descend avant tes pieds.", 6});
            addBiomeChallenge({"cliffs_wind", "ÉPREUVE DE VENT", "Une rafale arrive depuis l'ouest. Où places-tu ton appui le plus solide ?", {{1, "Du côté ouest, contre la poussée"}, {2, "Sur une pierre mobile"}, {3, "Le plus loin possible de la paroi"}}, 1, "Appui propre : la rafale passe sans t'arracher à la corniche.", "Appui mauvais : tu récupères ton équilibre au prix d'une belle frayeur."});
        }
        else if (biomeName == "Foire abandonnée")
        {
            addBiomeChallenge({"fair_french", "ÉPREUVE DE FRANÇAIS FORAIN", "Quel panneau est écrit correctement ?", {{1, "Les tickets sont valables."}, {2, "Les ticket sont valable."}, {3, "Les tickets est valables."}}, 1, "Panneau propre : même la caisse semble moins te juger.", "Panneau faux : la foire applaudit probablement pour se moquer."});
        }
        else if (biomeName == "Temple des cloches fendues")
        {
            addBiomeChallenge({"temple_bells", "ÉPREUVE DE SERMENT", "Une cloche sonne 3 fois, puis 6, puis 9. Combien devrait-elle sonner ensuite ?", {{1, "10"}, {2, "12"}, {3, "18"}}, 2, "Rythme compris : la cloche cesse de vibrer juste assez longtemps.", "Rythme raté : la cloche attire des regards invisibles."});
        }
        else if (biomeName == "Canaux de brume bleue")
        {
            addBiomeChallenge({"canals_crates", "ÉPREUVE DE PASSAGE", "Un bac porte 3 caisses par traversée. Combien de traversées chargées pour 9 caisses ?", {{1, "2"}, {2, "3"}, {3, "4"}}, 2, "Calcul net : les caisses passent sans voyage inutile.", "Calcul faux : tu comprends pourquoi les passeurs facturent au trajet."});
        }
        else if (biomeName == "Carrière des os blancs")
        {
            addBiomeChallenge({"quarry_measure", "ÉPREUVE DE MESURE", "Une trace mesure 40 cm. Une autre est deux fois plus grande. Combien mesure la deuxième ?", {{1, "60 cm"}, {2, "80 cm"}, {3, "120 cm"}}, 2, "Mesure propre : tu sais quand une empreinte devient inquiétante.", "Mesure bancale : la carrière paraît soudain moins vide."});
        }
        else if (biomeName == "Marché sous les ponts")
        {
            addBiomeChallenge({"market_contract", "ÉPREUVE DE CONTRAT", "Quelle phrase évite le mieux une arnaque dans un reçu ?", {{1, "Payé après livraison vérifiée."}, {2, "Payer quand le vendeur dit que c'est bon."}, {3, "Payé peut-être demain hier."}}, 1, "Reçu propre : même le vendeur douteux respecte ton sérieux.", "Reçu faible : tu viens peut-être d'acheter une explication."});
        }
        else if (biomeName == "Jardin des statues qui pleurent")
        {
            addBiomeChallenge({"garden_statues", "ÉPREUVE D'OBSERVATION", "Trois statues regardent la fontaine, sauf une qui regarde la sortie. Laquelle surveiller ?", {{1, "Celle qui regarde la sortie"}, {2, "La plus jolie"}, {3, "Aucune"}}, 1, "Observation utile : tu repères celle qui connaît ton chemin de fuite.", "Observation ratée : le jardin change quand tu clignes des yeux."});
        }


        return challenges;
    }

    std::vector<GuildServiceChallenge> buildGuildServiceChallenges(
        Quest& quest,
        const std::string& questText,
        Random& random,
        std::vector<GuildServiceChallenge>& merchantSelectedChallenges
    )
    {
        using Challenge = GuildServiceChallenge;
        merchantSelectedChallenges.clear();
        std::vector<Challenge> challenges = {
            {
                "PETITE PAPERASSE",
                "La guilde demande un total : 12 formulaires reçus, 4 refusés, 3 corrigés. Combien sont exploitables ?",
                {{1, "8"}, {2, "11"}, {3, "15"}},
                2,
                "Compte juste : le dossier passe sans aller-retour inutile.",
                "Compte faux : la gérante te rend la pile avec un regard de boss final administratif."
            },
            {
                "CORRECTION RAPIDE",
                "Quelle phrase est correcte dans le rapport ?",
                {{1, "Les caisses ont été livrées."}, {2, "Les caisse on été livrer."}, {3, "Les caisses a été livrées."}},
                1,
                "Phrase propre : le rapport peut être tamponné.",
                "Phrase ratée : le rapport reste compréhensible, mais pas tamponnable pour l'instant."
            },
            {
                "LOGIQUE DE GUILDE",
                "Un client doit signer avant le forgeron, et le forgeron avant la guilde. Quel ordre est correct ?",
                {{1, "Guilde > Forgeron > Client"}, {2, "Client > Forgeron > Guilde"}, {3, "Forgeron > Guilde > Client"}},
                2,
                "Ordre correct : le service avance vraiment.",
                "Ordre faux : personne ne signe, mais tout le monde perd du temps. Classic."
            },
            {
                "CALCUL DE REÇU",
                "Une facture indique 3 lots à 14 pièces. Total ?",
                {{1, "38 pièces"}, {2, "42 pièces"}, {3, "44 pièces"}},
                2,
                "Calcul juste : la guilde n'a rien à redire.",
                "Calcul faux : le reçu repart dans la pile maudite."
            },
            {
                "TAMPON MANQUANT",
                "Un dossier doit passer par Accueil, Vérification, puis Archive. Quel ordre est valide ?",
                {{1, "Archive > Accueil > Vérification"}, {2, "Accueil > Vérification > Archive"}, {3, "Vérification > Archive > Accueil"}},
                2,
                "Ordre nickel : le dossier évite le labyrinthe administratif.",
                "Ordre faux : le dossier revient avec plus de papier qu'au départ."
            },
            {
                "ERREUR DE FORMULAIRE",
                "Quelle phrase est correcte ?",
                {{1, "Les colis ont été pesés."}, {2, "Les colis on été peser."}, {3, "Les colis a été pesés."}},
                1,
                "Correction propre : la gérante tamponne sans soupirer.",
                "Correction ratée : la gérante soupire tellement fort que la quête perd 1 de dignité."
            },
            {
                "PETIT CALCUL DE PRIME",
                "Une prime de 80 pièces est partagée entre 4 porteurs. Combien chacun reçoit ?",
                {{1, "18 pièces"}, {2, "20 pièces"}, {3, "24 pièces"}},
                2,
                "Partage juste : personne ne crie au vol, ce qui est rare.",
                "Partage faux : même les gobelins trouveraient ça suspect."
            },
            {
                "REGISTRE DE LIVRAISON",
                "Une livraison comporte 5 caisses de fioles et 2 caisses de bandages. Combien de caisses noter au registre ?",
                {{1, "7"}, {2, "10"}, {3, "3"}},
                1,
                "Registre clair : la réserve sait enfin ce qu'elle possède.",
                "Registre faux : la réserve gagne une nouvelle légende administrative."
            },
            {
                "FAUTE DE RAPPORT",
                "Quelle phrase est correcte ?",
                {{1, "Le client a signé le reçu."}, {2, "Le client à signer le reçu."}, {3, "Le client a signé le reçus."}},
                1,
                "Phrase propre : le reçu peut rejoindre les archives sans honte.",
                "Phrase douteuse : l'archive accepte, mais elle jugera."
            },
            {
                "ORDRE DE TOURNÉE",
                "Tu dois passer au dépôt, au client, puis à la guilde. Quel ordre respecte la demande ?",
                {{1, "Client > Guilde > Dépôt"}, {2, "Dépôt > Client > Guilde"}, {3, "Guilde > Dépôt > Client"}},
                2,
                "Tournée efficace : tu évites l'aller-retour inutile qui donne envie de quitter la guilde.",
                "Tournée ratée : tu viens d'inventer la boucle administrative infinie."
            }
        };

        const bool merchantPaperwork = questText.find("marchand") != std::string::npos
            || questText.find("prunigil") != std::string::npos
            || questText.find("comptoir") != std::string::npos
            || questText.find("registre") != std::string::npos
            || questText.find("facture") != std::string::npos
            || questText.find("monnaie") != std::string::npos
            || questText.find("caravane") != std::string::npos
            || questText.find("client") != std::string::npos;

        if (questText.find("tri de sac") != std::string::npos
            || questText.find("inventaire trop") != std::string::npos
            || questText.find("sac trop") != std::string::npos)
        {
            challenges = {
                {
                    "TRI DE SAC — POIDS ET VALEUR",
                    "La caravane accepte 30 kg. Quel lot est le plus logique à garder ?",
                    {{1, "Minerai dense 25 kg + vieille épée rouillée 10 kg"}, {2, "Rations 5 kg + coffret scellé 4 kg + potion fragile 2 kg"}, {3, "Tout prendre, la caravane comprendra"}},
                    2,
                    "Tri propre : les objets utiles et fragiles sont protégés sans dépasser la limite.",
                    "Tri raté : le sac devient une punition logistique avant même le départ."
                },
                {
                    "TRI DE SAC — OBJET SUSPECT",
                    "Un coffret scellé pèse peu, vaut inconnu et porte une marque de quête. Que faire ?",
                    {{1, "Le vendre au premier marchand"}, {2, "Le jeter pour gagner du poids"}, {3, "Le signaler et le garder isolé jusqu'au client"}},
                    3,
                    "Objet suspect isolé : personne ne perd une preuve importante pour deux kilos de confort.",
                    "Objet suspect mal traité : le client sent déjà la catastrophe administrative."
                }
            };
        }

        if (questText.find("armure mal ajust") != std::string::npos
            || questText.find("sangles") != std::string::npos
            || questText.find("morphologie") != std::string::npos)
        {
            challenges = {
                {
                    "ARMURE — SEMI-PIAF",
                    "Une armure bloque les ailes d'un semi-piaf. Quelle adaptation est cohérente ?",
                    {{1, "Serrer les épaules pour qu'il bouge moins"}, {2, "Ouvrir et protéger les passages d'ailes"}, {3, "Ajouter du poids pour stabiliser le vol"}},
                    2,
                    "Ajustement propre : les ailes bougent sans transformer l'armure en passoire.",
                    "Ajustement raté : le client pourra peut-être marcher, mais sûrement pas voler."
                },
                {
                    "ARMURE — DEMI-DRAGON",
                    "Une cuirasse frotte contre les écailles d'un demi-dragon. Quelle solution évite l'usure ?",
                    {{1, "Doublure anti-friction et plaques mobiles"}, {2, "Plus de sangles serrées sur les écailles"}, {3, "Tissu fragile et très inflammable"}},
                    1,
                    "Morphologie comprise : l'équipement respecte les écailles au lieu de les poncer.",
                    "Morphologie ignorée : le forgeron t'enlève mentalement son titre d'artisan."
                },
                {
                    "ARMURE — QUEUE ET ÉQUILIBRE",
                    "Un semi-chat perd l'équilibre avec une ceinture trop basse. Que corriger ?",
                    {{1, "Laisser un passage de queue et répartir le poids"}, {2, "Bloquer la queue sous la ceinture"}, {3, "Ajouter une plaque lourde d'un seul côté"}},
                    1,
                    "Équilibre sauvé : la queue n'est pas traitée comme un accessoire décoratif.",
                    "Équilibre massacré : le client marche comme une chaise bancale."
                }
            };
        }

        if (merchantPaperwork)
        {
            std::vector<Challenge> merchantChallenges = {
                {
                    "MARCHAND — STOCK DE POTIONS",
                    "Stock : 7 potions à 12 fer, 3 potions à 2 électrum, 1 potion à 1 or et 5 électrum. Valeur totale ?",
                    {{1, "2 490 cuivre"}, {2, "2 940 cuivre"}, {3, "3 040 cuivre"}},
                    2,
                    "Compte juste : Prunigil arrête de regarder ses potions comme si elles allaient mentir.",
                    "Compte faux : les potions valent soudainement plus cher que la boutique, ce qui inquiète tout le monde."
                },
                {
                    "MARCHAND — CONVERSION",
                    "2 940 cuivre se convertissent comment avec 1 or = 10 électrum = 100 fer = 1000 cuivre ?",
                    {{1, "2 or, 9 électrum, 4 fer"}, {2, "2 or, 4 électrum, 9 fer"}, {3, "29 électrum, 40 cuivre"}},
                    1,
                    "Conversion propre : les pièces arrêtent de former une montagne inutile.",
                    "Conversion ratée : Prunigil soupire, puis recompte absolument tout depuis le début."
                },
                {
                    "MARCHAND — FAIRE LA MONNAIE",
                    "Un aventurier achète pour 3 électrum et 6 fer. Il paie avec 1 or. Combien rendre ?",
                    {{1, "460 cuivre"}, {2, "540 cuivre"}, {3, "640 cuivre"}},
                    3,
                    "Monnaie juste : le client ne peut pas prétendre que le marchand l'a volé.",
                    "Monnaie fausse : même la caisse semble vouloir te dénoncer."
                },
                {
                    "MARCHAND — MONNAIE MINIMALE",
                    "Pour rendre 640 cuivre avec le moins de pièces, quelle solution est logique ?",
                    {{1, "6 électrum et 4 fer"}, {2, "64 fer"}, {3, "640 cuivre"}},
                    1,
                    "Rendu efficace : peu de pièces, peu de drame.",
                    "Rendu nul : tu viens d'inventer le sac de monnaie le plus relou du royaume."
                },
                {
                    "MARCHAND — RÉDUCTION",
                    "25 rations à 15 cuivre coûtent 375 cuivre. Avec 10% de remise arrondie à 38 cuivre, prix final ?",
                    {{1, "337 cuivre"}, {2, "345 cuivre"}, {3, "413 cuivre"}},
                    1,
                    "Remise correcte : le gros client est content sans ruiner le marchand.",
                    "Remise fausse : quelqu'un va finir par appeler ça une arnaque pédagogique."
                },
                {
                    "MARCHAND — TAXE DU ROYAUME",
                    "La taxe est de 12% sur 3 or et 5 électrum, soit 3 500 cuivre. Taxe correcte ?",
                    {{1, "350 cuivre"}, {2, "420 cuivre"}, {3, "520 cuivre"}},
                    2,
                    "Taxe juste : le royaume ne viendra pas renifler le registre ce soir.",
                    "Taxe fausse : tu sens déjà l'ombre d'un contrôleur fiscal médiéval."
                },
                {
                    "MARCHAND — DEUX OFFRES",
                    "Fournisseur A : 40 bottes pour 2 or. Fournisseur B : 30 bottes pour 1 or et 5 électrum. Meilleure offre ?",
                    {{1, "A, car 40 bottes c'est plus grand"}, {2, "B, car 1 or semble moins cher"}, {3, "Aucune : les deux coûtent 50 cuivre par botte"}},
                    3,
                    "Piège évité : le nombre de bottes ne t'a pas hypnotisé.",
                    "Piège réussi : le marchand note 'facile à embrouiller' dans la marge."
                },
                {
                    "MARCHAND — REGISTRE AVEC ERREUR",
                    "Vente 1 : 2 potions à 12 fer = 24 fer. Vente 2 : 1 potion à 2 électrum = 2 électrum. Vente 3 : 5 antidotes à 18 cuivre = 90 cuivre. Où est l'erreur ?",
                    {{1, "Vente 1"}, {2, "Vente 3"}, {3, "Aucune, tout est correct"}},
                    3,
                    "Registre validé : parfois le piège, c'est qu'il n'y a pas de piège.",
                    "Erreur inventée : Prunigil te regarde comme si tu venais de créer une faute."
                },
                {
                    "MARCHAND — BÉNÉFICE DES GEMMES",
                    "10 gemmes achetées 4 électrum chacune, revendues 6 électrum et 5 fer chacune. Bénéfice total ?",
                    {{1, "1 or et 5 électrum"}, {2, "2 or et 5 électrum"}, {3, "3 or"}},
                    2,
                    "Bénéfice propre : Prunigil sourit, ce qui reste assez rare pour être noté.",
                    "Bénéfice faux : les gemmes deviennent mentalement plus dangereuses que des slimes."
                },
                {
                    "MARCHAND — CARAVANE À PAYER",
                    "4 gardes gagnent 8 fer par jour pendant 12 jours, puis 3 électrum pour le maître de caravane. Coût total ?",
                    {{1, "3 or, 8 électrum, 4 fer"}, {2, "4 or, 1 électrum, 4 fer"}, {3, "4 or, 4 électrum, 1 fer"}},
                    2,
                    "Caravane chiffrée : elle coûte cher, mais au moins tu sais pourquoi.",
                    "Caravane mal chiffrée : les gardes commencent à compter eux-mêmes, très mauvais signe."
                },
                {
                    "MARCHAND — RENDU DE MONNAIE",
                    "Un client paie 1 or pour une commande de 7 fer. Combien dois-tu rendre ?",
                    {{1, "9 électrum et 3 fer"}, {2, "7 fer"}, {3, "1 électrum"}},
                    1,
                    "Rendu propre : le client repart sans compter chaque pièce sous ton nez.",
                    "Rendu faux : Prunigil te regarde comme un coffre qui fuit."
                },
                {
                    "MARCHAND — LOT DE POTIONS",
                    "Une potion vaut 12 fer. Un lot de 3 potions coûte combien ?",
                    {{1, "36 fer"}, {2, "15 fer"}, {3, "3 or et 12 fer"}},
                    1,
                    "Lot chiffré : les potions restent dangereuses, mais la facture non.",
                    "Lot raté : la potion n'a même pas besoin d'effet secondaire pour faire mal."
                },
                {
                    "MARCHAND — REMISE DE FIDÉLITÉ",
                    "Une commande de 100 fer reçoit une remise de 10 fer. Montant final ?",
                    {{1, "90 fer"}, {2, "110 fer"}, {3, "10 fer"}},
                    1,
                    "Remise correcte : le client croit presque que la boutique est généreuse.",
                    "Remise ratée : la fidélité vient de perdre sa définition."
                },
                {
                    "MARCHAND — STOCK CASSÉ",
                    "Il y avait 18 fioles. 5 sont cassées, 4 sont vendues. Combien restent en stock ?",
                    {{1, "9"}, {2, "13"}, {3, "27"}},
                    1,
                    "Stock net : les fioles survivantes applaudissent en silence.",
                    "Stock faux : même les morceaux de verre se sentent mal comptés."
                },
                {
                    "MARCHAND — UNITÉ DE COMPTE",
                    "Quelle notation est la plus lisible sur une facture de ville ?",
                    {{1, "2 or, 4 électrum, 6 fer"}, {2, "2 gros trucs jaunes et des petites pièces"}, {3, "beaucoup, mais pas trop"}},
                    1,
                    "Notation claire : la banque peut lire sans invoquer un oracle.",
                    "Notation foireuse : la facture devient une énigme, donc invendable."
                },
                {
                    "FRANÇAIS — NOTE DE MARCHAND",
                    "Quelle correction est la plus propre ? 'J’ai reçu 14 caisse de blé, mais seulment 3 étais remplis...'",
                    {{1, "J’ai reçu 14 caisses de blé, mais seulement 3 étaient remplies."}, {2, "J’ai reçu 14 caisse de blé, mais seulement 3 était rempli."}, {3, "J’ai reçus 14 caisses de blé, mais seulemant 3 étais remplit."}},
                    1,
                    "Correction claire : même le blé paraît moins perdu.",
                    "Correction douteuse : les caisses restent grammaticalement traumatisées."
                },
                {
                    "FRANÇAIS — FACTURE NON FINALISÉE",
                    "La note dit : « Vente : 7 potions à 12 fer. Montant total : 84 [unité manquante] ». Quelle unité complète correctement le total ?",
                    {{1, "fer"}, {2, "feuilles"}, {3, "platines"}},
                    1,
                    "Unité corrigée : 7 potions à 12 fer, ça donne bien 84 fer.",
                    "Unité ratée : payer en feuilles reste interdit, même si c'est joli."
                },
                {
                    "FRANÇAIS — MESSAGE PRESSÉ",
                    "Quelle phrase est correcte ?",
                    {{1, "Urgent ! La caravane doit partir à l’aube, sinon le convoi sera compromis. Prévenez les gardes."}, {2, "Urgent ! la caravane doit partir a l’aube sinon le convoi sera compromi."}, {3, "Urgent ! La caravanes doit partire à l’aube sinon les garde sera compromis."}},
                    1,
                    "Message net : les gardes comprennent avant que le convoi parte sans eux.",
                    "Message bancal : le convoi est déjà compromis par la grammaire."
                },
                {
                    "FRANÇAIS — REGISTRE INCOMPLET",
                    "Dans 'j’ai oublié de noté le nom ?? client', quelle correction est la meilleure ?",
                    {{1, "de noter le nom du client"}, {2, "de noté le nom de client"}, {3, "de noter le nom des client"}},
                    1,
                    "Registre lisible : le client redevient une personne, pas une énigme.",
                    "Registre raté : le client reste anonyme, ce qui arrange surtout les mauvais payeurs."
                },
                {
                    "FRANÇAIS — LETTRE DE PLAINTE",
                    "Quelle correction garde le sens ?",
                    {{1, "Je vous signale un problème : une ration était moisie, je demande un remboursement."}, {2, "Je vous signale un problèm : une rations avais moisie."}, {3, "Je vous signales un problème : une ration avais moisies."}},
                    1,
                    "Plainte propre : le remboursement devient au moins discutable.",
                    "Plainte sale : même la ration moisie a honte."
                },
                {
                    "FRANÇAIS — LISTE DE STOCK",
                    "Quel objet complète le mieux '1 tonneau de [objet manquant]' dans un stock de marchand ?",
                    {{1, "vinaigre"}, {2, "silence administratif"}, {3, "probablement boss final"}},
                    1,
                    "Stock crédible : le tonneau peut être rangé sans prière.",
                    "Stock absurde : Prunigil refuse de vendre un boss final au litre."
                },
                {
                    "FRANÇAIS — ORDRE DE LIVRAISON",
                    "Quelle correction est la meilleure ?",
                    {{1, "Livrez au plus vite. Les emballages doivent être fermés correctement cette fois."}, {2, "Livré au plus vite. Les emballages doivent être fermer correctement."}, {3, "Livrez au plus vite. Les emballage doit être fermé correctement."}},
                    1,
                    "Ordre clair : les colis ont une chance de survivre.",
                    "Ordre flou : les colis préparent déjà leur chute."
                },
                {
                    "FRANÇAIS — NOTE INTERNE",
                    "Quelle phrase est correcte ?",
                    {{1, "N’oubliez pas de payer le garde du portail. Il se plaint depuis 2 jours qu’il n’a pas reçu sa solde."}, {2, "N’oublier pas de payer le garde. Il ce pleind depuis 2 jours."}, {3, "N'oubliez pas de payé le gardes. Il se plaint qu’il a pas reçus ça solde."}},
                    1,
                    "Note propre : le garde arrêtera peut-être de menacer la porte.",
                    "Note ratée : la solde se perd encore dans la syntaxe."
                },
                {
                    "FRANÇAIS — RAPPORT DE BANQUE",
                    "Quelle fin est correcte ? 'impossible de trouver...'",
                    {{1, "d’où vient l’erreur"}, {2, "d’ou vien l’erreure"}, {3, "d’où viens les erreurs"}},
                    1,
                    "Banque rassurée : l'erreur reste financière, pas orthographique.",
                    "Banque inquiète : le rapport perd encore 212 cuivres de dignité."
                },
                {
                    "FRANÇAIS — ÉTIQUETTE DE POTION",
                    "Quelle étiquette est la plus correcte ?",
                    {{1, "Effets secondaires possibles : tremblements, douleurs ou perte de conscience. Ne pas avaler plus de 2 par jour."}, {2, "Effait secondaire possible : trembloement, doulour. Ne pas avalé plus de 2 par jours."}, {3, "Effets secondaire possibles : tremblement, douleur. Ne pas avaler plus de 2 par jours."}},
                    1,
                    "Étiquette utile : quelqu'un évitera peut-être la troisième potion stupide.",
                    "Étiquette ratée : la potion semble corriger le lecteur en retour."
                },
                {
                    "FRANÇAIS — MESSAGE CODÉ FOIRÉ",
                    "Quelle correction est la plus propre ?",
                    {{1, "La clef est cachée dans le coffre, mais ne dis rien au marchand."}, {2, "La clef est cachée dans le ??, mais ne dit rien au marchant."}, {3, "La clef est cacher dans le coffre, mais ne dis rien au marchant."}},
                    1,
                    "Secret propre : au moins le complot sait écrire coffre.",
                    "Secret raté : même le message codé demande un correcteur."
                },
                {
                    "FRANÇAIS — JOURNAL PERSONNEL",
                    "Quelle phrase corrige le mieux ?",
                    {{1, "Je pense que quelqu’un me surveille. Les caisses bougent la nuit, j’en suis sûr."}, {2, "Je panse que quelqu’un me surveille. Les caisse bouge la nuit."}, {3, "Je pense que quelqu’un me surveilles. Les caisses bouge la nuit."}},
                    1,
                    "Journal propre : paranoïa lisible, c'est déjà ça.",
                    "Journal raté : les caisses gagnent contre la grammaire."
                },
                {
                    "FRANÇAIS — DEMANDE URGENTE",
                    "Quelle correction est la meilleure ?",
                    {{1, "Envoyez une équipe ! Le chariot s’est renversé, les caisses sont éventrées, tout part en miettes !"}, {2, "Envoyé une équipe ! Le chariot c’est renvrsé."}, {3, "Envoyez une équipe ! Les caisses sons éventré, tout par en miette."}},
                    1,
                    "Demande claire : l'équipe peut partir avant que tout devienne purée.",
                    "Demande ratée : le chariot n'est plus le seul renversé."
                },
                {
                    "FRANÇAIS — ENTRÉE COMPTABLE",
                    "Reçu 12 fer, dépensé 4 fer. Quelle différence faut-il noter ?",
                    {{1, "7 fer"}, {2, "8 fer"}, {3, "16 fer"}},
                    2,
                    "Calcul corrigé en note : le message original reste archivé, mais le compte est sauvé.",
                    "Calcul faux : le comptable commence à voir les chiffres danser."
                },
                {
                    "FRANÇAIS — CONTREMAÎTRE",
                    "Quelle correction est la meilleure ?",
                    {{1, "Les apprentis ont fait n’importe quoi, il faut tout recommencer depuis le début."}, {2, "Les apprenti on fait n’importe quoi, faut tout recomenssé depuis le débue."}, {3, "Les apprentis ont fait n’importe quoi, faut tout recommensé depuis le début."}},
                    1,
                    "Note corrigée : le chantier reste nul, mais lisible.",
                    "Note ratée : il faut aussi recommencer la phrase."
                },
                {
                    "FRANÇAIS — FORMULAIRE RATÉ",
                    "Quelle ligne est la plus propre ?",
                    {{1, "Profession : Livraison d’objets | Motif : Réclamation de remboursement"}, {2, "Profession : Livraysson d’objé | Motif : Reclamassion de remboussemement"}, {3, "Profession : Livraison d’objet | Motif : Réclamassion de remboursement"}},
                    1,
                    "Formulaire sauvé : même la bave noire paraît plus professionnelle.",
                    "Formulaire perdu : la bave noire reste la partie la plus claire."
                },
                {
                    "FRANÇAIS — NOTE DE L’APPRENTI",
                    "Quelle correction est la meilleure ?",
                    {{1, "J’ai essayé de ranger les caisses, mais le sol était trop glissant et je suis tombé."}, {2, "J’ai essayer de ranger les caisse, mais le sol étais trop glissant."}, {3, "J’ai essayé de rangé les caisses, mais j’ai tomber."}},
                    1,
                    "Apprenti compris : il est nul, mais on sait pourquoi.",
                    "Apprenti illisible : le blé explose une deuxième fois."
                },
                {
                    "FRANÇAIS — LETTRE AU MARCHAND",
                    "Quelle correction est la plus correcte ?",
                    {{1, "Monsieur le marchand, votre employé n’est pas compétent. Il m’a vendu une potion qui m’a fait du feu dans la bouche."}, {2, "Monsieure le marchan, votre employé n’est pas compaitant."}, {3, "Monsieur le marchand, il ma vendu une potion qui ma fais du feu."}},
                    1,
                    "Lettre propre : la plainte brûle moins que la potion.",
                    "Lettre ratée : la potion a visiblement touché la grammaire aussi."
                },
                {
                    "FRANÇAIS — FACTURE FOIRÉE",
                    "Une facture indique '3 or et 41 feuilles'. Que faut-il signaler ?",
                    {{1, "Les feuilles ne sont pas une monnaie officielle du système local."}, {2, "41 feuilles valent 4 électrum."}, {3, "C'est forcément un paiement noble."}},
                    1,
                    "Facture signalée : les arbres ne remplacent pas encore la banque.",
                    "Facture acceptée : le marchand vient d'être payé en automne."
                },
                {
                    "FRANÇAIS — ACHAT SUSPECT",
                    "Quelle correction est la plus propre ?",
                    {{1, "Acheté 7 frigo-froid à un vendeur itinérant. Je ne suis pas sûr que ça existe, mais il était convaincant."}, {2, "Acheté 7 frigo-froid à un vendeur itinairaire."}, {3, "Acheter 7 frigo-froid a un vendeur convainquand."}},
                    1,
                    "Note propre : l'objet reste suspect, mais le rapport est lisible.",
                    "Note ratée : le frigo-froid gagne en crédibilité par comparaison."
                },
                {
                    "FRANÇAIS — JOURNAL DE BORD",
                    "Quelle correction est la meilleure ?",
                    {{1, "Le maître de caravane dit que les roues sont fatiguées."}, {2, "Le maitre de caravane dit que les roue sont fatigué."}, {3, "Le maître de caravane dit que des roues pouvait être fatigue."}},
                    1,
                    "Journal propre : personne ne sait si les roues sont vraiment fatiguées, mais c'est écrit correctement.",
                    "Journal raté : même les roues demandent une pause."
                },
                {
                    "FRANÇAIS — BIDON BLEU",
                    "Quelle correction est la meilleure ?",
                    {{1, "NE PAS TOUCHER LE BIDON BLEU !!! J’ai respiré dedans et j’ai eu des hallucinations d’un lapin géant violet."}, {2, "NE PAS TOUCHÉ LE BIDON BLEU !!! j’ai réspirez dedans."}, {3, "Ne pas toucher le bidon bleu, j’ai eu des allusinassion."}},
                    1,
                    "Avertissement clair : le lapin géant reste inquiétant, mais documenté.",
                    "Avertissement raté : le bidon a gagné le combat contre l'orthographe."
                },
                {
                    "FRANÇAIS — COFFRE MAUDIT",
                    "Quelle correction est la meilleure ?",
                    {{1, "Je vous préviens : le coffre du fond est maudit. Quand je l’ai touché, il m’a parlé."}, {2, "Je vous prévien, le coffre du fond il est maudi."}, {3, "Je vous préviens, quand je l’ai toucher il ma parler."}},
                    1,
                    "Lettre dramatique propre : le coffre peut maintenant nier avec élégance.",
                    "Lettre ratée : le coffre parle peut-être mieux que l'auteur."
                },
                {
                    "FRANÇAIS — LISTE DE PRIX",
                    "Quelle ligne est correcte ?",
                    {{1, "Potion bleue : 1 électrum"}, {2, "Potion bleu : 1 electom"}, {3, "Potion bleue : 1 électom"}},
                    1,
                    "Prix corrigé : la boutique peut ouvrir sans provoquer une guerre des accents.",
                    "Prix raté : l'électom n'existe toujours pas."
                },
                {
                    "FRANÇAIS — REGISTRE CASSÉ",
                    "4 bottes de plantes à 13 fer la botte. Le total de 52 fer est-il juste ?",
                    {{1, "Oui, le calcul est correct"}, {2, "Non, il faut 48 fer"}, {3, "Non, il faut 56 fer"}},
                    1,
                    "Calcul validé : cette fois le doute était plus cassé que le registre.",
                    "Calcul inventé : le registre était bancal, mais pas à cet endroit."
                },
                {
                    "FRANÇAIS — MESSAGE AU COLLÈGUE",
                    "Quelle correction est la plus propre ?",
                    {{1, "Pense à prendre les clefs du magasin. Hier, tu les as oubliées et j’ai dû passer par la fenêtre."}, {2, "Pense a prend les clef du magassin."}, {3, "Pense à prendre les clefs, hier tu les a oublier."}},
                    1,
                    "Message propre : les échardes deviennent au moins une preuve.",
                    "Message raté : la fenêtre refuse d'être impliquée."
                },
                {
                    "FRANÇAIS — NOTE AU COMPTABLE",
                    "Quelle correction est la meilleure ?",
                    {{1, "Les nombres n’arrêtaient pas de danser devant mes yeux, je n’en peux plus."}, {2, "Les nombres arrêtez pas de dansé devant mes yeu."}, {3, "Les nombres n'arrêter pas de danser devant mes yeux."}},
                    1,
                    "Note claire : le comptable est perdu, mais correctement.",
                    "Note ratée : les chiffres dansent encore plus fort."
                },
                {
                    "FRANÇAIS — PETITE INSCRIPTION",
                    "Quelle correction est la meilleure ?",
                    {{1, "Si tu lis ça, remets le parchemin sur la table. Je te vois."}, {2, "Si tu lit sa, remet le parchmin sur la table."}, {3, "Si tu lis sa, remet le parchemin sur la tables."}},
                    1,
                    "Inscription propre : elle reste flippante, mais propre.",
                    "Inscription ratée : le parchemin te juge en silence."
                },
                {
                    "FRANÇAIS — CONTRAT CHAOTIQUE",
                    "Quelle correction est la plus professionnelle ?",
                    {{1, "Par la présente, je soussigné, Prunigil, marchand, promets à… [nom du client manquant]."}, {2, "Par la présente je ssoussigné le marchan Prunigil promet a qui déjà ???"}, {3, "Par la présente, je sous-signé le marchan Prunigil promet à quelqu'un."}},
                    1,
                    "Contrat corrigé : l'identité manquante reste signalée au lieu d'être inventée.",
                    "Contrat raté : juridiquement, même un gobelin refuserait de signer."
                },
                {
                    "FRANÇAIS — MISE À JOUR DE CLIENT",
                    "Quelle correction transmet correctement la nouvelle demande ?",
                    {{1, "Le client de la commande 17 est revenu. Il souhaite remplacer deux caisses et conserver le reste de la livraison."}, {2, "Le client de la commande 17 est revenue. Il veux changé deux caisse."}, {3, "Le clients veut tout changer sauf ce qu'il garde."}},
                    1,
                    "Mise à jour claire : la nouvelle demande peut être reliée au premier dossier.",
                    "Mise à jour floue : personne ne sait quelles caisses doivent encore partir."
                },
                {
                    "FRANÇAIS — LETTRE DE RECOMMANDATION",
                    "Quelle formulation est assez professionnelle pour recommander un aide-marchand ?",
                    {{1, "Je recommande cet aventurier pour son sérieux au comptoir, sa discrétion et la précision de ses vérifications."}, {2, "Je recommande cette aventurier car il est pas trop mauvais avec les papier."}, {3, "Prenez-le, il compte mieux que mon dernier apprenti."}},
                    1,
                    "Recommandation propre : un autre vendeur peut la prendre au sérieux.",
                    "Recommandation ratée : le prochain marchand risque surtout de plaindre Prunigil."
                },
                {
                    "FRANÇAIS — AVIS DE DÉSTOCKAGE",
                    "Quelle annonce explique correctement l'offre sans tromper les clients ?",
                    {{1, "Déstockage pendant trois jours : jusqu'à quatre paires de bottes usées sont proposées à prix réduit, dans la limite du stock disponible."}, {2, "Solde pour toujours pendant 3 jour sur toute les bottes qu'on a peut être."}, {3, "Tout est gratuit jusqu'à épuisement de Prunigil."}},
                    1,
                    "Annonce honnête : durée, quantité et état des invendus sont indiqués.",
                    "Annonce trompeuse : la garde commerciale finira par demander des explications."
                },
                {
                    "FRANÇAIS — VENDEUR TEMPORAIRE",
                    "Quelle affiche indique clairement la présence du vendeur ?",
                    {{1, "Mirette sera présente au marché pendant deux jours. Son stock est limité et dépend des tissus qu'elle a pu transporter."}, {2, "Mirette sera la tout le temps pendant deux jours sauf quand elle repart."}, {3, "Une vendeuse viendra quelque part bientôt, demandez à Prunigil."}},
                    1,
                    "Affiche claire : les clients savent qui vient, où et pour combien de temps.",
                    "Affiche floue : le vendeur temporaire risque de repartir sans avoir été trouvé."
                },
                {
                    "MARCHAND — LOT D'INVENDUS",
                    "Un déstockage porte sur 4 objets identiques à 18 fer chacun avec 20% de réduction. Quel total doit payer le client si la remise est arrondie au cuivre inférieur par objet ?",
                    {{1, "57 fer et 6 cuivre"}, {2, "72 fer"}, {3, "14 fer et 4 cuivre"}},
                    1,
                    "Déstockage calculé : quatre invendus quittent enfin l'étagère sans fausser la caisse.",
                    "Déstockage faux : Prunigil vient de retrouver une raison de recompter toute la soirée."
                }
            };

            auto challengeIdFromTitle = [](const std::string& title)
            {
                std::string id;
                for (unsigned char c : title)
                {
                    if (std::isalnum(c)) id.push_back(static_cast<char>(std::tolower(c)));
                    else if (!id.empty() && id.back() != '_') id.push_back('_');
                }
                while (!id.empty() && id.back() == '_') id.pop_back();
                return std::string("merchant_") + id;
            };

            auto historyContains = [&](const std::string& id)
            {
                std::stringstream stream(quest.serviceChallengeHistory);
                std::string value;
                while (std::getline(stream, value, '|'))
                {
                    if (value == id) return true;
                }
                return false;
            };

            auto configureMerchantChallenge = [&](Challenge& challenge)
            {
                challenge.id = challengeIdFromTitle(challenge.title);
                const std::string text = toLowerChoiceText(challenge.title + " " + challenge.question);

                if (text.find("caravane") != std::string::npos || text.find("livraison") != std::string::npos
                    || text.find("chariot") != std::string::npos || text.find("roue") != std::string::npos
                    || text.find("péage") != std::string::npos || text.find("peage") != std::string::npos)
                {
                    challenge.family = "transport";
                }
                else if (text.find("luxe") != std::string::npos || text.find("brocante") != std::string::npos
                    || text.find("offre") != std::string::npos || text.find("fournisseur") != std::string::npos
                    || text.find("achat suspect") != std::string::npos)
                {
                    challenge.family = "estimation";
                }
                else if (text.find("contrat") != std::string::npos || text.find("registre") != std::string::npos
                    || text.find("facture") != std::string::npos || text.find("comptable") != std::string::npos
                    || text.find("formulaire") != std::string::npos || text.find("note") != std::string::npos)
                {
                    challenge.family = "registre";
                }
                else if (text.find("monnaie") != std::string::npos || text.find("taxe") != std::string::npos
                    || text.find("réduction") != std::string::npos || text.find("reduction") != std::string::npos
                    || text.find("bénéfice") != std::string::npos || text.find("benefice") != std::string::npos
                    || text.find("stock") != std::string::npos || text.find("prix") != std::string::npos
                    || text.find("potions") != std::string::npos)
                {
                    challenge.family = "calcul";
                }
                else
                {
                    challenge.family = "francais";
                }

                challenge.unusualDocument = text.find("bidon bleu") != std::string::npos
                    || text.find("coffre maudit") != std::string::npos
                    || text.find("frigo-froid") != std::string::npos
                    || text.find("journal personnel") != std::string::npos
                    || text.find("message codé") != std::string::npos
                    || text.find("message code") != std::string::npos
                    || text.find("petite inscription") != std::string::npos;

                if (text.find("message codé") != std::string::npos || text.find("message code") != std::string::npos
                    || text.find("journal personnel") != std::string::npos)
                {
                    challenge.handlingQuestion = "Le texte ressemble à un message personnel ou confidentiel. Que fais-tu après la correction ?";
                    challenge.handlingOptions = {
                        {1, "J'avertis Prunigil, je lui lis le message, puis je poursuis sans le recopier dans le registre public."},
                        {2, "Je le publie sur le comptoir pour que tout le monde puisse aider."},
                        {3, "Je le détruis sans prévenir personne."}
                    };
                    challenge.correctHandlingChoice = 1;
                    challenge.handlingSuccessLine = "Confidentialité respectée : Prunigil est averti sans transformer une note privée en affiche publique.";
                    challenge.handlingFailureLine = "Le texte est corrigé, mais son traitement reste mauvais : Prunigil refuse de valider l'étape complète.";
                }
                else if (text.find("entrée comptable") != std::string::npos || text.find("entree comptable") != std::string::npos)
                {
                    challenge.handlingQuestion = "Le message original indique 7 fer alors que le calcul donne 8 fer. Comment archiver la correction ?";
                    challenge.handlingOptions = {
                        {1, "Je conserve le message original et j'ajoute une note séparée indiquant la différence correcte de 8 fer."},
                        {2, "Je remplace directement le 7 par un 8 sans laisser de trace."},
                        {3, "Je laisse 7 fer pour ne pas vexer l'apprenti."}
                    };
                    challenge.correctHandlingChoice = 1;
                    challenge.handlingSuccessLine = "Correction traçable : le document original reste intact et la note comptable répare le calcul.";
                    challenge.handlingFailureLine = "Le calcul est compris, mais la méthode d'archive est mauvaise : l'étape reste partiellement traitée.";
                }
                else if (text.find("contrat chaotique") != std::string::npos)
                {
                    challenge.handlingQuestion = "Le nom du client manque encore. Quelle décision est professionnelle ?";
                    challenge.handlingOptions = {
                        {1, "Je refuse la validation finale tant que l'identité du client n'est pas confirmée."},
                        {2, "J'invente un nom plausible pour gagner du temps."},
                        {3, "Je signe quand même parce que Prunigil est pressé."}
                    };
                    challenge.correctHandlingChoice = 1;
                    challenge.handlingSuccessLine = "Contrat suspendu proprement : mieux vaut une signature tardive qu'un engagement sans destinataire.";
                    challenge.handlingFailureLine = "La phrase est meilleure, mais le contrat reste juridiquement dangereux.";
                }
            };

            for (Challenge& challenge : merchantChallenges)
            {
                configureMerchantChallenge(challenge);
            }

            auto challengeMatchesQuest = [&](const Challenge& challenge)
            {
                if (questText.find("caravane") != std::string::npos || questText.find("péage") != std::string::npos || questText.find("peage") != std::string::npos)
                    return challenge.family == "transport" || challenge.family == "calcul";
                if (questText.find("brocante") != std::string::npos || questText.find("luxe") != std::string::npos || questText.find("estimation") != std::string::npos)
                    return challenge.family == "estimation" || challenge.family == "registre";
                if (questText.find("facture") != std::string::npos || questText.find("monnaie") != std::string::npos
                    || questText.find("réduction") != std::string::npos || questText.find("reduction") != std::string::npos
                    || questText.find("taxe") != std::string::npos || questText.find("auberge") != std::string::npos)
                    return challenge.family == "calcul" || challenge.family == "registre";
                if (questText.find("registre") != std::string::npos || questText.find("contrat") != std::string::npos
                    || questText.find("message") != std::string::npos)
                    return challenge.family == "registre" || challenge.family == "francais";
                return challenge.family == "registre" || challenge.family == "calcul" || challenge.family == "francais";
            };

            std::vector<Challenge> unusedAll;
            std::vector<Challenge> unusedRelevant;
            std::vector<Challenge> unusedUnusual;
            for (const Challenge& challenge : merchantChallenges)
            {
                if (historyContains(challenge.id)) continue;
                unusedAll.push_back(challenge);
                if (challengeMatchesQuest(challenge)) unusedRelevant.push_back(challenge);
                if (challenge.unusualDocument) unusedUnusual.push_back(challenge);
            }

            if (unusedAll.empty())
            {
                quest.serviceChallengeHistory.clear();
                unusedAll = merchantChallenges;
                for (const Challenge& challenge : merchantChallenges)
                {
                    if (challengeMatchesQuest(challenge)) unusedRelevant.push_back(challenge);
                    if (challenge.unusualDocument) unusedUnusual.push_back(challenge);
                }
            }

            const int poolRoll = random.between(1, 100);
            if (poolRoll <= 70 && !unusedRelevant.empty()) merchantSelectedChallenges = unusedRelevant;
            else if (poolRoll <= 90 || unusedUnusual.empty()) merchantSelectedChallenges = unusedAll;
            else merchantSelectedChallenges = unusedUnusual;
        }

        if (questText.find("papier") != std::string::npos
            || questText.find("formulaire") != std::string::npos
            || questText.find("archive") != std::string::npos
            || questText.find("rapport") != std::string::npos)
        {
            challenges.push_back({
                "DOSSIER À CLASSER",
                "Les dossiers A-01, A-02 et A-04 sont posés sur la table. Quel dossier manque ?",
                {{1, "A-03"}, {2, "A-05"}, {3, "B-01"}},
                1,
                "Classement propre : la gérante ne perd pas son âme dans la pile.",
                "Classement faux : la pile de papiers gagne un étage."
            });
            challenges.push_back({
                "ACCORD DU PARTICIPE",
                "Quelle phrase est correcte ?",
                {{1, "Les lettres ont été cachetées."}, {2, "Les lettres on été cacheté."}, {3, "Les lettre ont été cachetées."}},
                1,
                "Accord correct : même la plume semble fière.",
                "Accord raté : la plume préfère retourner dans l'encrier."
            });
        }

        if (questText.find("caisse") != std::string::npos
            || questText.find("stock") != std::string::npos
            || questText.find("inventaire") != std::string::npos
            || questText.find("réserve") != std::string::npos
            || questText.find("reserve") != std::string::npos)
        {
            challenges.push_back({
                "INVENTAIRE RÉEL",
                "Il y a 18 fioles, 6 sont cassées et 4 sont réservées. Combien sont disponibles ?",
                {{1, "8"}, {2, "12"}, {3, "14"}},
                1,
                "Stock lisible : le comptoir sait quoi vendre sans mentir.",
                "Stock faux : quelqu'un va promettre une fiole qui n'existe pas."
            });
        }

        if (questText.find("client") != std::string::npos
            || questText.find("dette") != std::string::npos
            || questText.find("marchand") != std::string::npos
            || questText.find("reçu") != std::string::npos
            || questText.find("recu") != std::string::npos)
        {
            challenges.push_back({
                "DETTE ET REÇU",
                "Un client devait 45 pièces. Il paie 20 puis 15. Combien reste-t-il ?",
                {{1, "5 pièces"}, {2, "10 pièces"}, {3, "15 pièces"}},
                2,
                "Compte juste : même le client ne peut pas faire semblant de ne pas comprendre.",
                "Compte faux : le client sourit, donc c'est probablement mauvais signe."
            });
        }

        if (questText.find("animal") != std::string::npos
            || questText.find("poule") != std::string::npos
            || questText.find("chat") != std::string::npos)
        {
            challenges.push_back({
                "TRACE D'ANIMAL",
                "Trois traces vont vers le grenier, une revient vers la cuisine. Où chercher d'abord ?",
                {{1, "Le grenier"}, {2, "La cuisine"}, {3, "Le puits"}},
                1,
                "Lecture propre : tu gagnes du temps avant que l'animal ne gagne une personnalité de boss.",
                "Lecture ratée : l'animal gagne une avance dramatique."
            });
        }


        if (questText.find("bibliothèque") != std::string::npos
            || questText.find("bibliotheque") != std::string::npos
            || questText.find("archiviste") != std::string::npos
            || questText.find("bestiaire") != std::string::npos
            || questText.find("connaissance") != std::string::npos
            || questText.find("magie") != std::string::npos)
        {
            challenges.push_back({
                "BIBLIOTHÈQUE — SPECTRE OU OMBRE",
                "Quelle différence est la plus logique entre un spectre et une ombre ?",
                {{1, "Le spectre garde une émotion ou un regret ; l'ombre est plus primitive et attaque lumière/âme"}, {2, "L'ombre vend des livres et le spectre tient la caisse"}, {3, "Il n'y a aucune différence utile"}},
                1,
                "Réponse claire : l'Archiviste peut enfin écrire une note qui ne tue pas les apprentis.",
                "Réponse floue : l'Archiviste note que le savoir a perdu contre le brouillard."
            });
            challenges.push_back({
                "BIBLIOTHÈQUE — TROLL",
                "Un troll se régénère. Qu'est-ce qui limite généralement cette régénération ?",
                {{1, "Le feu ou l'acide"}, {2, "Lui demander gentiment d'arrêter"}, {3, "Le chatouiller avec une plume sacrée"}},
                1,
                "Point faible validé : la fiche évite de recommander une décapitation inutile.",
                "Point faible raté : la fiche devient dangereuse, donc Meron la confisque."
            });
            challenges.push_back({
                "BIBLIOTHÈQUE — SORTS",
                "Quelle phrase décrit le mieux un sort canalisé ?",
                {{1, "Il doit être maintenu ou intensifié pendant un temps"}, {2, "Il touche toujours toute la carte"}, {3, "Il ne coûte jamais de mana"}},
                1,
                "Définition propre : les mages débutants éviteront peut-être de lâcher le sort au mauvais moment.",
                "Définition ratée : un apprenti vient probablement d'exploser une bougie."
            });
            challenges.push_back({
                "BIBLIOTHÈQUE — PLANTE DE SOMMEIL",
                "Quelle note doit être marquée comme dangereuse dans un herbier ?",
                {{1, "Une herbe qui provoque le sommeil en quelques secondes"}, {2, "Une carotte qui ressemble à une carotte"}, {3, "Une feuille qui fait tousser un peu"}},
                1,
                "Prudence validée : l'herbier ne sera pas utilisé comme oreiller mortel.",
                "Prudence ratée : l'herbier gagne un cadenas, par sécurité."
            });
        }

        if (questText.find("scribe") != std::string::npos
            || questText.find("administr") != std::string::npos
            || questText.find("inscription") != std::string::npos
            || questText.find("pastille") != std::string::npos
            || questText.find("abonnement") != std::string::npos
            || questText.find("litige") != std::string::npos)
        {
            challenges.push_back({
                "BUREAU — FICHE D'INSCRIPTION",
                "Une fiche manque la signature et la classe. Que faut-il faire avant validation magique ?",
                {{1, "La compléter ou demander confirmation"}, {2, "La tamponner plus fort"}, {3, "Inventer une classe stylée"}},
                1,
                "Fiche propre : Scribe Ysolde peut enregistrer sans maudire le registre.",
                "Fiche refusée : le registre refuse d'avaler n'importe quoi."
            });
            challenges.push_back({
                "BUREAU — PASTILLE",
                "Un aventurier abandonne une mission sans prévenir, mais revient avec une preuve valable. Quelle réaction est la plus juste ?",
                {{1, "Enquêter avant de passer directement en pastille noire"}, {2, "Pastille noire immédiate pour le style"}, {3, "Récompense bonus car il est revenu"}},
                1,
                "Jugement propre : l'administration distingue faute, urgence et trahison.",
                "Jugement raté : Ysolde range ta réponse dans le dossier 'abus de tampon'."
            });
            challenges.push_back({
                "BUREAU — ABONNEMENT",
                "Un abonnement donne 10% de réduction. Un service coûte 50 fer. Réduction ?",
                {{1, "5 fer"}, {2, "10 fer"}, {3, "45 fer"}},
                1,
                "Calcul propre : le reçu peut être signé sans duel comptable.",
                "Calcul faux : le client sourit trop, donc tu t'es sûrement trompé."
            });
            challenges.push_back({
                "BUREAU — LITIGE",
                "Quelle phrase est la plus correcte dans un rapport ?",
                {{1, "Le client affirme que la livraison est arrivée en retard."}, {2, "Le client affirme que la livraison et arriver en retard."}, {3, "Le client affirme que les livraison sont arrivé."}},
                1,
                "Rapport lisible : l'affaire peut avancer sans traducteur de catastrophe.",
                "Rapport raté : même le litige ne sait plus de quoi il parle."
            });
        }

        if (questText.find("alchim") != std::string::npos
            || questText.find("potion") != std::string::npos
            || questText.find("fiole") != std::string::npos
            || questText.find("dosage") != std::string::npos
            || questText.find("réactif") != std::string::npos
            || questText.find("reactif") != std::string::npos)
        {
            challenges.push_back({
                "ALCHIMIE — DOSE DE SOIN",
                "Une potion conseille maximum 2 prises par jour. Un client en veut 3 'pour aller plus vite'. Que répondre ?",
                {{1, "Refuser et expliquer le risque"}, {2, "Lui vendre 6 flacons, business"}, {3, "Mélanger avec du piment"}},
                1,
                "Sécurité validée : Maëra évite un client lumineux au sol.",
                "Sécurité ratée : Maëra éloigne doucement les fioles de toi."
            });
            challenges.push_back({
                "ALCHIMIE — INVENTAIRE",
                "Le labo a 18 fioles, 5 cassées et 4 contaminées. Combien restent utilisables ?",
                {{1, "9"}, {2, "13"}, {3, "17"}},
                1,
                "Inventaire juste : aucune potion ne sera servie dans du verre triste.",
                "Inventaire faux : le laboratoire gagne un nouveau danger administratif."
            });
            challenges.push_back({
                "ALCHIMIE — ÉTIQUETTE",
                "Quelle étiquette est correcte ?",
                {{1, "Potion de mana : effets secondaires possibles, ne pas dépasser deux prises par jour."}, {2, "Potion de manna, effait secondaire, avalé tout."}, {3, "Potion bleu magique truc, boire vite."}},
                1,
                "Étiquette propre : le client peut survivre à la lecture.",
                "Étiquette ratée : la potion est moins instable que la phrase."
            });
            challenges.push_back({
                "ALCHIMIE — MÉLANGE",
                "Un réactif fume déjà tout seul. Quelle action est la plus prudente ?",
                {{1, "L'isoler, noter l'anomalie et demander confirmation"}, {2, "Le secouer pour voir"}, {3, "Le mélanger au bidon bleu"}},
                1,
                "Prudence validée : le bidon bleu reste loin de l'histoire.",
                "Prudence ratée : quelque part, un lapin violet applaudit."
            });
        }

        if (questText.find("transport") != std::string::npos
            || questText.find("route") != std::string::npos
            || questText.find("caravane") != std::string::npos
            || questText.find("diligence") != std::string::npos
            || questText.find("portail") != std::string::npos
            || questText.find("pass") != std::string::npos)
        {
            challenges.push_back({
                "TRANSPORT — COÛT DE GARDE",
                "4 gardes coûtent 8 fer par jour chacun pendant 12 jours. Total ?",
                {{1, "384 fer"}, {2, "96 fer"}, {3, "32 fer"}},
                1,
                "Budget juste : la caravane part avec des gardes payés, donc moins grognons.",
                "Budget faux : les gardes regardent la caisse comme un monstre rare."
            });
            challenges.push_back({
                "TRANSPORT — PASS",
                "Quel document paraît le plus logique pour traverser plusieurs villes officiellement ?",
                {{1, "Un pass de commerce ou de voyage reconnu"}, {2, "Un dessin de cheval"}, {3, "Un reçu de soupe"}},
                1,
                "Document correct : Noro évite d'envoyer quelqu'un au contrôle avec une blague.",
                "Document raté : le garde du pont va rire, puis refuser."
            });
            challenges.push_back({
                "TRANSPORT — CHARGEMENT",
                "Une diligence porte 6 passagers. 4 places sont prises. Combien restent libres ?",
                {{1, "2"}, {2, "3"}, {3, "10"}},
                1,
                "Chargement propre : personne ne voyage sur le toit par accident.",
                "Chargement faux : le toit devient une option commerciale."
            });
            challenges.push_back({
                "TRANSPORT — BON DE LIVRAISON",
                "Quelle phrase est correcte ?",
                {{1, "Les caisses doivent être livrées avant l'aube."}, {2, "Les caisse doivent être livré avant l'aube."}, {3, "Les caisses doit être livrer avant l'aube."}},
                1,
                "Bon lisible : la marchandise part au bon endroit, ce qui est presque magique.",
                "Bon raté : une caisse va probablement découvrir le monde."
            });
        }

        if (questText.find("auberge") != std::string::npos
            || questText.find("hébergement") != std::string::npos
            || questText.find("hebergement") != std::string::npos
            || questText.find("chambre") != std::string::npos
            || questText.find("taverne") != std::string::npos
            || questText.find("repas") != std::string::npos)
        {
            challenges.push_back({
                "AUBERGE — CHAMBRES",
                "Une chambre commune a 6 lits. 4 voyageurs arrivent. Combien de lits restent libres ?",
                {{1, "2"}, {2, "4"}, {3, "10"}},
                1,
                "Répartition propre : personne ne dort dans le placard sauf décision personnelle.",
                "Répartition ratée : Tavia range ta réponse avec les chaussettes perdues."
            });
            challenges.push_back({
                "AUBERGE — ADDITION",
                "3 repas à 8 cuivre et 1 nuit à 3 fer. Total en cuivre ?",
                {{1, "54 cuivre"}, {2, "33 cuivre"}, {3, "240 cuivre"}},
                1,
                "Addition juste : la table ne se transforme pas en tribunal.",
                "Addition fausse : un client compte sur ses doigts avec colère."
            });
            challenges.push_back({
                "AUBERGE — PLAINTE",
                "Quelle phrase est correcte ?",
                {{1, "La soupe était froide, mais le pain était bon."}, {2, "La soupe étais froid, mais les pain été bon."}, {3, "La soupe été froide mais le pain étais bonnes."}},
                1,
                "Plainte propre : Tavia peut répondre sans deviner la langue utilisée.",
                "Plainte ratée : la soupe demande un avocat."
            });
            challenges.push_back({
                "AUBERGE — OBJETS OUBLIÉS",
                "Chambre 1 : cape. Chambre 2 : bottes. Chambre 3 : cape. Quel objet est unique ?",
                {{1, "Les bottes"}, {2, "La cape"}, {3, "Les murs"}},
                1,
                "Tri logique : l'objet oublié retrouve une chance d'avoir un propriétaire.",
                "Tri raté : l'auberge gagne une collection inutile."
            });
        }

        if (questText.find("service") != std::string::npos
            || questText.find("réparation") != std::string::npos
            || questText.find("reparation") != std::string::npos
            || questText.find("notaire") != std::string::npos
            || questText.find("garde") != std::string::npos
            || questText.find("lettre") != std::string::npos
            || questText.find("bal") != std::string::npos)
        {
            challenges.push_back({
                "VILLE — SERVICE ARTISANAL",
                "Une réparation d'armure coûte 4 fer et une gravure 3 fer. Total ?",
                {{1, "7 fer"}, {2, "12 fer"}, {3, "1 électrum et 7 fer"}},
                1,
                "Tarif propre : l'artisan peut travailler sans recompter dix fois.",
                "Tarif raté : l'artisan range son marteau par sécurité administrative."
            });
            challenges.push_back({
                "VILLE — LETTRE LOCALE",
                "Un envoi local coûte 2 cuivre. Trois lettres locales coûtent combien ?",
                {{1, "6 cuivre"}, {2, "6 fer"}, {3, "2 électrum"}},
                1,
                "Calcul simple validé : même un pigeon aurait compris.",
                "Calcul raté : le pigeon refuse d'être associé à cette facture."
            });
            challenges.push_back({
                "VILLE — CONTRAT OFFICIEL",
                "Quel service demande le plus logiquement un notaire ou un registre officiel ?",
                {{1, "Vente de terrain ou héritage"}, {2, "Acheter une soupe"}, {3, "Dormir sous un arbre"}},
                1,
                "Choix logique : le contrat peut éviter un futur procès idiot.",
                "Choix raté : le registre refuse de tamponner une soupe."
            });
            challenges.push_back({
                "VILLE — GARDE JOURNALIER",
                "Recruter 2 gardes à 1 électrum chacun pour une journée coûte combien ?",
                {{1, "2 électrum"}, {2, "2 fer"}, {3, "20 or"}},
                1,
                "Budget propre : les gardes seront payés, donc moins dangereux pour le client.",
                "Budget raté : les gardes deviennent soudainement très attentifs à ta bourse."
            });
        }


        if (questText.find("brocante") != std::string::npos
            || questText.find("troc") != std::string::npos
            || questText.find("luxe") != std::string::npos
            || questText.find("estimation") != std::string::npos
            || questText.find("marché") != std::string::npos
            || questText.find("marche") != std::string::npos)
        {
            challenges.push_back({
                "MARCHÉ — BROCANTE",
                "Un lot contient 3 vieilles lampes à 6 fer et 2 ressorts à 4 fer. Prix total ?",
                {{1, "26 fer"}, {2, "18 fer"}, {3, "30 électrum"}},
                1,
                "Estimation propre : le brocanteur ne vend pas une lampe cassée au prix d'une relique.",
                "Estimation ratée : quelqu'un vient d'inventer le luxe avec de la poussière."
            });
            challenges.push_back({
                "MARCHÉ — TROC",
                "Quel échange paraît le plus équilibré ?",
                {{1, "Un bon outil contre plusieurs petits composants utiles"}, {2, "Une chaussette humide contre une épée rare"}, {3, "Une promesse vague contre tout le stock"}},
                1,
                "Troc raisonnable : personne ne se sent assez volé pour appeler les gardes.",
                "Troc raté : même le marché noir trouve ça malhonnête."
            });
            challenges.push_back({
                "LUXE — ESTIMATION",
                "Un objet de luxe doit surtout être vérifié sur quoi avant achat ?",
                {{1, "Rareté, état, provenance et acheteur réel"}, {2, "La couleur la plus brillante seulement"}, {3, "Le fait que le vendeur parle vite"}},
                1,
                "Estimation prudente : le noble client évite le bijou maudit ou juste nul.",
                "Estimation ratée : le bijou brille, mais la facture aussi."
            });
        }

        if (questText.find("logement long") != std::string::npos
            || questText.find("long terme") != std::string::npos
            || questText.find("caution") != std::string::npos
            || questText.find("blanchisserie") != std::string::npos
            || questText.find("bain") != std::string::npos
            || questText.find("services ville") != std::string::npos)
        {
            challenges.push_back({
                "AUBERGE — LONG SÉJOUR",
                "Un voyageur loue 7 nuits à 3 fer la nuit et paie 5 fer de caution. Total avancé ?",
                {{1, "26 fer"}, {2, "21 fer"}, {3, "12 fer"}},
                1,
                "Contrat propre : la chambre ne devient pas une guerre de clés.",
                "Contrat raté : Tavia cache déjà les draps propres."
            });
            challenges.push_back({
                "VILLE — ORIENTATION",
                "Un client veut laver ses vêtements, envoyer une lettre et dormir. Quelle orientation est correcte ?",
                {{1, "Blanchisserie, messager, auberge"}, {2, "Forgeron, cimetière, armurerie"}, {3, "Bureau des boss, volcan, arène"}},
                1,
                "Orientation claire : le voyageur ne confond pas bain public et forge.",
                "Orientation ratée : quelqu'un va payer une épée pour laver une chemise."
            });
        }

        if (questText.find("inter-paliers") != std::string::npos
            || questText.find("inter paliers") != std::string::npos
            || questText.find("péage") != std::string::npos
            || questText.find("peage") != std::string::npos
            || questText.find("relais") != std::string::npos)
        {
            challenges.push_back({
                "TRANSPORT — INTER-PALIERS",
                "Pourquoi un voyage entre paliers demande souvent plus qu'un simple ticket ?",
                {{1, "Parce qu'il faut un pass, une escorte possible, une durée variable et un contrôle"}, {2, "Parce que les chevaux savent lire"}, {3, "Parce que la route disparaît quand on la regarde"}},
                1,
                "Plan réaliste : Noro peut prévenir le client sans promettre une téléportation gratuite.",
                "Plan raté : le voyageur partira sûrement avec trop peu d'eau et trop d'optimisme."
            });
            challenges.push_back({
                "TRANSPORT — PÉAGE",
                "Deux ponts coûtent 3 fer chacun, et un relais coûte 4 fer. Total ?",
                {{1, "10 fer"}, {2, "7 fer"}, {3, "14 électrum"}},
                1,
                "Péage compté : la caravane évite la surprise qui bloque tout le convoi.",
                "Péage raté : le pont devient soudainement un boss économique."
            });
        }

        if (questText.find("preuve") != std::string::npos
            || questText.find("réhabilitation") != std::string::npos
            || questText.find("rehabilitation") != std::string::npos
            || questText.find("service local") != std::string::npos)
        {
            challenges.push_back({
                "BUREAU — RÉHABILITATION",
                "Quelle preuve aide le mieux un dossier après des retards ?",
                {{1, "Plusieurs petits contrats officiels réussis proprement"}, {2, "Dire très fort que c'était pas grave"}, {3, "Changer de nom au comptoir"}},
                1,
                "Réhabilitation comprise : Ysolde peut corriger la pastille sans effacer l'historique.",
                "Réhabilitation ratée : Ysolde garde le tampon rouge loin de tes mains."
            });
        }


        return challenges;
    }
}
