// EN: LocalizedQuestChainSystem.cpp implements 12 short multi-step localized quest chains across all 10 Dinotofu cities, persisted via canonical journal (zero save schema bump).
// FR: LocalizedQuestChainSystem.cpp implémente 12 chaînes de quêtes locales en 3-4 étapes sur les 10 villes de Dinotofu, persistées via le journal canonique (sans toucher au schéma de sauvegarde).

#include "quest/LocalizedQuestChainSystem.hpp"

#include "core/CanonicalJournalUtils.hpp"
#include "core/Console.hpp"
#include "economy/Money.hpp"
#include "entity/Player.hpp"
#include "interface/TerminalInterface.hpp"
#include "interface/menu/common/MessageScreen.hpp"
#include "interface/model/MenuScreen.hpp"
#include "progression/ActionMasterySystem.hpp"
#include "progression/DndSystem.hpp"
#include "world/City.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace
{
    using CanonicalJournalUtils::findRecord;
    using CanonicalJournalUtils::recordCount;

    std::uint32_t deterministicHash(const std::string& s)
    {
        std::uint32_t h = 2166136261u;
        for (unsigned char c : s)
        {
            h ^= c;
            h *= 16777619u;
        }
        return h;
    }

    int statModifierForTag(const Player& player, const std::string& tag)
    {
        const DndAttributes& a = player.getAttributes();
        if (tag == "FOR") return DndSystem::attributeModifier(a.getStrength());
        if (tag == "DEX") return DndSystem::attributeModifier(a.getDexterity());
        if (tag == "CON") return DndSystem::attributeModifier(a.getConstitution());
        if (tag == "INT") return DndSystem::attributeModifier(a.getIntelligence());
        if (tag == "SAG") return DndSystem::attributeModifier(a.getWisdom());
        if (tag == "CHA") return DndSystem::attributeModifier(a.getCharisma());
        return 0;
    }

    bool evaluateStepCheck(const Player& player, const std::string& chainId, int stepIdx, const std::string& statTag, int dc, int& outRoll, int& outTotal)
    {
        if (statTag.empty())
        {
            outRoll = 12;
            outTotal = 12;
            return true;
        }
        const std::string seed = player.getName() + ":" + chainId + ":" + std::to_string(stepIdx) + ":" + std::to_string(player.getLevel());
        outRoll = static_cast<int>(deterministicHash(seed) % 20u) + 1;
        const int mod = statModifierForTag(player, statTag);
        const int levelBonus = std::min(4, player.getLevel() / 6);
        outTotal = outRoll + mod + levelBonus;
        return outRoll == 20 || outTotal >= dc;
    }

    std::vector<LocalizedQuestChainDef> buildCatalog()
    {
        std::vector<LocalizedQuestChainDef> list;
        list.reserve(12);

        // 1. Valebrume — La Cargaison Fantôme
        list.push_back({
            "cargaison_fantome",
            "La Cargaison Fantôme",
            "valebrume",
            "Un chariot d'épices et d'outils a disparu sur la route de Valebrume sans laisser de témoin officiel.",
            "Maître Orven, marchand de gros",
            1,
            {
                {
                    "Étape 1 : Les ornières de la porte Nord",
                    "Maître Orven te montre le bordereau d'un chariot attendu depuis l'aube. Deux gardes n'ont rien vu, mais la boue garde des traces récentes.",
                    "Inspecter les traces et la terre déplacée (SAG)",
                    "Test de Sagesse pour suivre la piste sans alerter personne.",
                    "SAG", 11,
                    "Tu repères une roue voilée qui bifurque vers un vieil entrepôt désaffecté avant le pont.",
                    "La piste est brouillée par la pluie, mais un gamin des étals te vend l'indice du vieil entrepôt contre quelques mots aimables.",
                    "Interroger les portefaix du marché",
                    "Approche directe sans jet : plus lent, mais fiable.",
                    "En croisant deux témoignages au comptoir, tu apprends qu'un chariot bâché a été rentré en douce dans l'entrepôt du bas-quartier."
                },
                {
                    "Étape 2 : Le receleur improvisé",
                    "Dans l'entrepôt, un ancien convoyeur licencié trie les caisses à la lanterne. Il tremble plus qu'il ne menace.",
                    "Le désarmer moralement par le dialogue (CHA)",
                    "Test de Charisme pour obtenir les aveux sans casse.",
                    "CHA", 12,
                    "Il pose sa barre de fer et reconnaît avoir détourné le chariot pour payer ses dettes d'hiver.",
                    "La discussion tourne court, mais ton assurance suffit à le faire reculer et abandonner les caisses intactes.",
                    "Bloquer la sortie et récupérer les caisses de force",
                    "Approche ferme : sécurise immédiatement la marchandise.",
                    "Tu verrouilles la porte de service et reprends le contrôle de la cargaison avant qu'il ne file par la lucarne."
                }
            },
            "Restituer toute la cargaison à Maître Orven",
            "Gagne une solide réputation à Valebrume et une prime honnête.",
            "Orven vérifie chaque caisse avec soulagement. La nouvelle de ton intégrité circule vite sur la place du marché.",
            145, 95, 3,
            "Garder une caisse d'épices rares avant de rendre le reste",
            "Bourse plus garnie, mais Orven reste soupçonneux.",
            "Tu livres le gros du convoi et écoules discrètement le surplus. Les pièces tintent, mais le marchand note ton regard fuyant.",
            255, 75, -1
        });

        // 2. Valebrume — Le Rival du Comptoir
        list.push_back({
            "rival_comptoir",
            "Le Rival du Comptoir",
            "valebrume",
            "Un aventurier beau parleur raconte à toute la taverne que tes victoires sont exagérées.",
            "Dorian le Fanfaron",
            2,
            {
                {
                    "Étape 1 : Observer ses tics",
                    "À la taverne de Valebrume, Dorian tient la salle avec ses récits. Il te lance un regard narquois devant les habitués.",
                    "Étudier sa posture et ses appuis (SAG)",
                    "Test de Sagesse pour repérer sa faille avant tout échange.",
                    "SAG", 11,
                    "Tu remarques qu'il protège mal son flanc gauche et s'emporte dès qu'on cite ses échecs de patrouille.",
                    "Difficile de lire son jeu dans le brouhaha, mais tu comprends vite qu'il cherche surtout un public.",
                    "Demander aux habitués son vrai palmarès",
                    "Approche prudente : collecte de rumeurs locales.",
                    "Le tavernier te glisse que Dorian a fui devant un sanglier cuirassé le mois dernier."
                },
                {
                    "Étape 2 : L'épreuve devant la salle",
                    "Dorian propose une démonstration d'adresse au milieu de la cour pour régler l'affaire sans bain de sang.",
                    "L'emporter par la technique pure (DEX)",
                    "Test de Dextérité pour une démonstration propre.",
                    "DEX", 12,
                    "En trois passes nettes, tu désarmes son bâton d'entraînement sous les applaudissements de la cour.",
                    "L'échange est accroché, mais ton sang-froid finit par le faire trébucher sur la dernière feinte.",
                    "Encaisser son élan et briser son rythme (FOR/tenue)",
                    "Approche directe : impose ton rythme sur la durée.",
                    "Tu bloques sèchement son assaut initial : surpris par ta solidité, il baisse sa garde."
                }
            },
            "Lui tendre la main et conclure une trêve respectueuse",
            "Transforme un rival en contact utile et renforce ta réputation.",
            "Dorian avale sa fierté, serre ta main et paie sa tournée. Les habitués saluent ton panache.",
            160, 120, 3,
            "Exiger sa bourse de pari devant toute la taverne",
            "Plus de cuivre immédiat, mais Dorian garde une rancune tenace.",
            "Il jette sa bourse sur la table et sort en claquant la porte. Tu empoches la mise, et gagnes un ennemi bavard.",
            280, 95, -1
        });

        // 3. Rocheveille — L'Atelier au Bord de la Faillite
        list.push_back({
            "atelier_faillite",
            "L'Atelier au Bord de la Faillite",
            "rocheveille",
            "Le forgeron Galdor menace de fermer boutique à cause de livraisons de minerai sabotées.",
            "Galdor, vieux forgeron de Rocheveille",
            3,
            {
                {
                    "Étape 1 : Les factures truquées",
                    "Galdor te montre des lingots pleins de scories livrés au prix du fer pur. Son fournisseur nie tout en bloc.",
                    "Éplucher le registre et peser les lingots (INT)",
                    "Test d'Intelligence pour prouver la fraude sur pièce.",
                    "INT", 12,
                    "Les poids ne collent pas d'un quart : tu isoles la preuve exacte de la substitution à la pesée.",
                    "Les chiffres sont brouillons, mais un poinçon gratté sur deux barres suffit à trahir le fraudeur.",
                    "Aller confronter directement le convoyeur au dépôt",
                    "Approche directe sur le terrain.",
                    "Face à ta présence au dépôt, le convoyeur lâche le nom du courtier qui échangeait les caisses."
                },
                {
                    "Étape 2 : Remettre le foyer en route",
                    "Le fraudeur écarté, il faut convaincre un maître-charpentier local de maintenir sa commande chez Galdor.",
                    "Plaider la fiabilité de l'atelier (CHA)",
                    "Test de Charisme pour sceller un contrat durable.",
                    "CHA", 12,
                    "Le charpentier accepte de renouveler toute sa commande d'outils pour la saison.",
                    "Il hésite encore, mais accepte une première commande d'essai qui sauve le mois de Galdor.",
                    "Mettre la main au soufflet pour finir la commande à temps",
                    "Approche concrète : aide physique à la forge.",
                    "En sueur jusqu'au soir, vous livrez des ferrures impeccables qui parlent mieux que n'importe quel discours."
                }
            },
            "Laisser tout le bénéfice à Galdor pour relancer son atelier",
            "Forte gratitude artisanale et réputation durable à Rocheveille.",
            "Galdor te remercie d'une voix rauque : son enclume résonne de nouveau dans tout le quartier minier.",
            210, 140, 4,
            "Négocier une commission sur les commandes sauvées",
            "Gros revenu immédiat, relation plus strictement commerciale.",
            "Galdor signe l'accord sans rechigner mais sans sourire. Tu repartis la bourse lourde.",
            370, 110, -1
        });

        // 4. Rocheveille — La Galerie Silencieuse
        list.push_back({
            "mineurs_oublies",
            "La Galerie Silencieuse",
            "rocheveille",
            "Un éboulement a coupé le retour de deux jeunes mineurs dans la veine basse.",
            "Contremaître Taldor",
            5,
            {
                {
                    "Étape 1 : Atteindre la poche d'air",
                    "La galerie principale est obstruée par des poutres brisées. On entend encore des coups réguliers contre la roche.",
                    "Dégager les poutres et étayer le passage (FOR)",
                    "Test de Force pour ouvrir une brèche rapide.",
                    "FOR", 13,
                    "Tes épaules tiennent le choc : tu cales un étai solide et ouvres un passage sûr.",
                    "Les gravats résistent, mais en travaillant par paliers avec les mineurs dehors, le passage finit par céder.",
                    "Chercher le conduit d'aération latéral",
                    "Approche prudente sans forcer la voûte.",
                    "Tu rampes par l'ancien boyau de ventilation et atteins les deux mineurs indemnes avec de l'eau."
                },
                {
                    "Étape 2 : Sortir avant la réplique",
                    "La roche craque de nouveau. L'un des mineurs a la cheville foulée et panique dans la poussière.",
                    "Le porter et guider la corde dans le noir (CON)",
                    "Test de Constitution pour encaisser la poussière et la charge.",
                    "CON", 13,
                    "Tu gardes ton souffle jusqu'à la lumière du puits principal sans lâcher le blessé.",
                    "La sortie est rude et tu tousses longtemps, mais tout le monde franchit la sortie entier.",
                    "Calmer les deux mineurs et avancer par courts relais",
                    "Approche posée : limite les risques de chute.",
                    "Pas à pas, tu fais passer le blessé d'abord puis tu refermes la marche juste avant un petit éboulis."
                }
            },
            "Refuser la collecte des familles et laisser la prime aux soins",
            "Haute estime parmi les mineurs et belle expérience de terrain.",
            "Les familles insistent pour te préparer un repas chaud et chantent ton nom dans tout Rocheveille.",
            240, 190, 4,
            "Accepter la prime d'urgence de la compagnie minière",
            "Solide paiement immédiat pour un travail dangereux.",
            "La compagnie règle rubis sur l'ongle pour ta réactivité. Une journée risquée mais bien payée.",
            430, 150, 0
        });

        // 5. Port-Lanterne — L'Eau Amère des Quais (4 étapes)
        list.push_back({
            "eau_amere",
            "L'Eau Amère des Quais",
            "port_lanterne",
            "Plusieurs familles des quais souffrent de fièvres soudaines autour d'une citerne publique.",
            "Sœur Maelis, soigneuse du port",
            5,
            {
                {
                    "Étape 1 : Prélever sans contaminer",
                    "La citerne dégage une odeur métallique inhabituelle. Les habitants s'inquiètent déjà d'une épidémie.",
                    "Prélever l'échantillon au fond du bassin (CON)",
                    "Test de Constitution contre les vapeurs âcres.",
                    "CON", 12,
                    "Tu récupères un dépôt verdâtre intact sans inhaler les émanations.",
                    "Les vapeurs te piquent les yeux, mais tu rapportes assez de résidu pour une analyse fiable.",
                    "Utiliser une perche et un flacon lesté",
                    "Approche méthodique sans exposition directe.",
                    "En quelques minutes, tu remontes une fiole claire et un dépôt net du fond de la citerne."
                },
                {
                    "Étape 2 : L'analyse de l'alchimiste",
                    "L'alchimiste du port identifie un solvant de carène utilisé par un seul chantier naval.",
                    "Recouper la formule et les dates de livraison (INT)",
                    "Test d'Intelligence pour remonter à l'entrepôt exact.",
                    "INT", 13,
                    "Tu identifies immédiatement le hangar n°4 et l'heure du déversement nocturne.",
                    "L'alchimiste t'aide à compléter le recoupement jusqu'au bon hangar en bord de canal.",
                    "Suivre l'écoulement des rigoles jusqu'au quai",
                    "Approche de terrain le long des caniveaux.",
                    "La trace huileuse te mène droit sous la porte d'un hangar de réparation de coques."
                },
                {
                    "Étape 3 : Colmater la fuite",
                    "Deux fûts mal arrimés fuient lentement vers le conduit d'eau. Le contremaître affolé n'ose pas prévenir le port.",
                    "Redresser les fûts et neutraliser la nappe à la chaux (FOR)",
                    "Test de Force pour sécuriser les fûts sans rien renverser de plus.",
                    "FOR", 13,
                    "Tu redresses les deux tonneaux et colmates la rigole avant que la marée ne pousse le reste.",
                    "Tu t'y prends à deux fois avec l'aide du contremaître, mais la fuite est enfin stoppée net.",
                    "Organiser une chaîne rapide avec les dockers voisins",
                    "Approche collective : propre et sûre.",
                    "En un quart d'heure, sable et chaux absorbent le solvant et la citerne est purgée."
                }
            },
            "Dépolluer gratuitement et remettre les preuves à la soigneuse",
            "Grosse réputation à Port-Lanterne et reconnaissance durable.",
            "Sœur Maelis fait rouvrir la citerne assainie dès le lendemain. Les marins te saluent sur tout le quai.",
            310, 230, 5,
            "Facturer l'intervention et le silence au propriétaire du chantier",
            "Rémunération très élevée, mais le conseil du port garde un doute.",
            "Le patron du chantier paie généreusement pour éviter l'amende. L'eau est propre, et ta bourse bien remplie.",
            540, 180, -2
        });

        // 6. Oasis Protecteur — Le Messager sans Sceau
        list.push_back({
            "messager_sans_sceau",
            "Le Messager sans Sceau",
            "oasis_protecteur",
            "Un coursier blessé s'effondre près des tentes avec un pli anonyme urgent.",
            "Kael, coursier des dunes",
            6,
            {
                {
                    "Étape 1 : Semer les pisteurs",
                    "Kael murmure que deux cavaliers le suivent depuis le dernier puits. Ils inspectent déjà l'entrée de l'Oasis.",
                    "Brouiller les pistes dans les ruelles d'argile (DEX)",
                    "Test de Dextérité pour passer sans être repéré.",
                    "DEX", 13,
                    "Tu te glisses par les toits plats et ressors du côté des caravanes sans un regard derrière toi.",
                    "Un pisteur t'aperçoit de loin, mais tu le perds dans la foule du marché aux dattes.",
                    "Payer un conducteur de caravane pour un détour discret",
                    "Approche pragmatique : passage sûr sous une bâche.",
                    "Caché parmi des sacs d'épices, tu franchis la sortie sans jamais croiser les pisteurs."
                },
                {
                    "Étape 2 : Le point de remise",
                    "Le destinataire t'attend près d'un vieux cadran solaire hors des remparts. Il doute de ta bonne foi.",
                    "Répéter exactement le mot de passe et lire son attitude (SAG)",
                    "Test de Sagesse pour éviter un piège.",
                    "SAG", 13,
                    "Tu détectes son faux test et réponds juste : il détend enfin sa main sur son sabre.",
                    "L'échange est tendu, mais les marques de Kael sur l'enveloppe finissent par le convaincre.",
                    "Poser le pli à distance et garder ta garde haute",
                    "Approche prudente : zéro risque de coup bas.",
                    "Le contact récupère le pli sans incident et confirme que tu as bien rempli la mission."
                }
            },
            "Livrer le pli intact sans jamais briser la cire",
            "Confiance des courriers et prime honnête.",
            "Le destinataire vérifie le cachet vierge et te glisse une bourse scellée ainsi que son respect.",
            340, 210, 4,
            "Lire le message en route et vendre une copie à un marchand rival",
            "Très gros gain immédiat, mais les courriers te marquent comme peu fiable.",
            "Tu recopies l'itinéraire commercial avant de livrer. L'or tombe vite, mais les courriers éviteront désormais ton nom.",
            580, 165, -2
        });

        // 7. Lys de Givre — Le Banquet des Deux Maisons
        list.push_back({
            "banquet_deux_maisons",
            "Le Banquet des Deux Maisons",
            "lys_de_givre",
            "Deux maisons marchandes bloquent les convois de chauffage et de vivres à cause d'une vieille querelle.",
            "Dame Solène, intendante du conseil",
            7,
            {
                {
                    "Étape 1 : Écouter les deux griefs",
                    "Maison Vesper accuse Maison Rivegel de sous-facturer ses cargaisons ; l'autre dénonce un péage abusif.",
                    "Démêler les comptes des deux maisons (INT)",
                    "Test d'Intelligence pour trouver le vrai point de blocage.",
                    "INT", 14,
                    "Tu montres que la pénurie profite surtout à un troisième intermédiaire qui alimente la querelle.",
                    "Les deux camps restent fiers, mais tu repères la clause précise qui permet un compromis sans perdre la face.",
                    "Rencontrer les deux chefs séparément avant le dîner",
                    "Approche diplomatique patiente.",
                    "En écoutant chaque maison en privé, tu obtiens leurs lignes rouges réelles avant la réunion."
                },
                {
                    "Étape 2 : L'arbitrage au banquet",
                    "Dans la grande salle glacée, les verres claquent et les voix montent. Tout le monde attend ton verdict.",
                    "Prononcer un arbitrage ferme et impartial (CHA)",
                    "Test de Charisme pour calmer la salle et imposer l'accord.",
                    "CHA", 14,
                    "Ton discours coupe court aux provocations : les deux blasons acceptent de signer devant témoins.",
                    "Il faut deux reprises de discussion, mais la peur d'un hiver bloqué pousse enfin les deux maisons à signer.",
                    "Menacer d'ouvrir les réserves aux marchands extérieurs",
                    "Approche réaliste par levier économique.",
                    "L'argument fait mouche instantanément : aucune des deux maisons ne veut perdre son monopole local."
                }
            },
            "Sceller un accord équilibré pour toute la cité",
            "Forte réputation à Lys de Givre et déblocage propre des vivres.",
            "Les convois reprennent dès l'aube sous la neige. Le conseil te remercie publiquement.",
            420, 260, 5,
            "Favoriser discrètement la maison la plus généreuse",
            "Grosse récompense privée, mais l'autre moitié de la ville te regarde de travers.",
            "Une bourse bien lourde arrive à ta porte le soir même, pendant que les boutiques rivales doublent de méfiance.",
            720, 200, -2
        });

        // 8. Karak-Nain — Le Marteau qui Sonne Faux
        list.push_back({
            "marteau_sonne_faux",
            "Le Marteau qui Sonne Faux",
            "karak_nain",
            "Un jeune apprenti de Karak-Sous-Pierre risque l'expulsion après la fissure d'une enclume d'honneur.",
            "Maître Borin, gardien des fours",
            8,
            {
                {
                    "Étape 1 : Examiner la fissure",
                    "L'enclume présente une cassure nette en plein milieu. Un vieux rival accuse l'apprenti d'avoir trempé l'acier trop froid.",
                    "Analyser la teinte du métal et les résidus d'huile (INT)",
                    "Test d'Intelligence pour lire la vraie cause de la casse.",
                    "INT", 14,
                    "Des traces d'acide de gravure dans la micro-fissure prouvent un sabotage délibéré la veille.",
                    "Tu ne connais pas toute la métallurgie naine, mais l'odeur piquante dans le bac de trempe trahit la fraude.",
                    "Questionner le veilleur de nuit des forges",
                    "Approche d'enquête directe.",
                    "Le veilleur avoue avoir vu le rival de l'apprenti rôder près du bac d'huile avant l'ouverture."
                },
                {
                    "Étape 2 : L'épreuve devant les maîtres",
                    "Il faut prouver l'innocence du jeune artisan devant le cercle des forgerons sans déclencher de bagarre.",
                    "Démontrer le défaut de trempe par un essai net (FOR)",
                    "Test de Force et maîtrise sur une barre d'essai.",
                    "FOR", 14,
                    "Sous trois coups francs, la barre trempée dans le bac saboté casse net comme du verre : la salle se fige.",
                    "L'essai demande un second coup, mais la preuve saute aux yeux de tous les maîtres.",
                    "Présenter la fiole d'acide retrouvée sous l'établi du rival",
                    "Approche par preuve matérielle.",
                    "Le rival pâlit en voyant sa propre fiole posée sur l'enclume devant Maître Borin."
                }
            },
            "Réhabiliter publiquement l'apprenti devant le conseil des fours",
            "Haute estime à Karak-Sous-Pierre et récompense d'honneur.",
            "L'apprenti garde son tablier et les maîtres nains lèvent leurs chopes à ta clairvoyance.",
            470, 290, 5,
            "Régler l'affaire à l'amiable contre un dédommagement du saboteur",
            "Très grosse bourse immédiate, mais le saboteur reste impuni.",
            "Le coupable paie cher pour éviter la honte publique et retire sa plainte. L'apprenti est sauvé, mais l'injustice flotte encore.",
            790, 225, -2
        });

        // 9. Umbra Noctis — La Nuit des Lanternes Éteintes
        list.push_back({
            "lanternes_eteintes",
            "La Nuit des Lanternes Éteintes",
            "umbra_noctis",
            "Depuis une semaine, les lanternes d'une rue entière s'éteignent à heure fixe pour couvrir des larcins.",
            "Capitaine Veyra, ronde de nuit",
            9,
            {
                {
                    "Étape 1 : La ronde dans le noir",
                    "À minuit, trois lanternes meurent d'un coup. Une silhouette agile saute d'un auvent avec une sarbacane à sable humide.",
                    "Repérer sa trajectoire dans la pénombre (SAG)",
                    "Test de Sagesse (bonus naturel si habitude nocturne).",
                    "SAG", 14,
                    "Tu anticipes son point de chute dans l'impasse et lui coupes toute retraite avant qu'il ne réagisse.",
                    "Tu perds sa trace un instant, mais le bruit d'une tuile te guide droit sur son abri.",
                    "Allumer une lanterne vive au carrefour pour le forcer à sortir",
                    "Approche tactique sans jet.",
                    "Ébloui dans la ruelle étroite, le guetteur laisse tomber son sac et recule contre le mur."
                },
                {
                    "Étape 2 : Le guetteur acculé",
                    "C'est un gamin rapide qui travaille pour une bande de cambrioleurs en échange d'un toit.",
                    "Le pousser à livrer le point de rendez-vous des voleurs (CHA)",
                    "Test de Charisme pour obtenir les noms sans violence.",
                    "CHA", 14,
                    "Il craque et te donne la cave où les cambrioleurs entreposent leur butin de la semaine.",
                    "Il reste méfiant, mais accepte de te glisser un plan rapide du rendez-vous.",
                    "Le maîtriser proprement jusqu'à l'arrivée de la patrouille",
                    "Approche ferme de maintien de l'ordre.",
                    "Tu le tiens en respect jusqu'aux pas bottés de la ronde nocturne."
                }
            },
            "Remettre le guetteur et la piste à la garde d'Umbra Noctis",
            "Prime officielle et rues plus sûres la nuit.",
            "La capitaine Veyra sécurise la rue dès le lendemain et fait inscrire ton aide au registre de la veille.",
            530, 320, 4,
            "Laisser filer le guetteur en échange d'une part du repaire repéré",
            "Gros butin immédiat, mais la garde reste frustrée.",
            "Le gamin disparaît sur les toits et tu mets la main sur la cache avant tout le monde. Lucratif, mais risqué.",
            880, 260, -2
        });

        // 10. Bastion Pyrite — Le Serment des Cendres Froides (4 étapes)
        list.push_back({
            "serment_cendres",
            "Le Serment des Cendres Froides",
            "bastion_pyrite",
            "Un vieux vétéran veut retrouver les plaques de trois éclaireurs tombés hors des remparts.",
            "Sergent-retraité Korr",
            10,
            {
                {
                    "Étape 1 : Les anciennes bornes",
                    "Korr te confie une vieille carte roussie indiquant trois balises de patrouille sur la crête de cendre.",
                    "Lire le relief et retrouver le premier cairn (SAG)",
                    "Test de Sagesse pour éviter les failles instables.",
                    "SAG", 15,
                    "Tu retrouves la première plaque intacte sous une pierre marquée de trois encoches.",
                    "La cendre recouvre presque tout, mais un éclat métallique finit par briller au ras du sol.",
                    "Sonder systématiquement la crête au bâton",
                    "Approche méthodique et prudente.",
                    "Plus long, mais tu retrouves la première plaque sans mettre le pied sur une poche brûlante."
                },
                {
                    "Étape 2 : Le camp abandonné",
                    "Près d'un abri rocheux, une meute de charognards rôde autour des sacs des éclaireurs.",
                    "Les disperser d'une charge maîtrisée (FOR)",
                    "Test de Force pour imposer ta présence sans combat prolongé.",
                    "FOR", 15,
                    "Ton assaut net fait détaler la meute ; tu récupères les deux dernières plaques sans accroc.",
                    "Deux bêtes tentent de mordre avant de fuir, mais tu récupères tout le paquetage.",
                    "Jeter une torche ou un appât au vent pour les éloigner",
                    "Approche rusée sans blessure inutile.",
                    "Les charognards filent sur le flanc opposé, te laissant tout le temps de rassembler les plaques."
                },
                {
                    "Étape 3 : Le coffret scellé",
                    "Sous les plaques se trouve aussi une bourse de solde de garnison oubliée depuis dix ans.",
                    "Vérifier l'état du coffret et recenser chaque pièce (CON/rigueur)",
                    "Test de sang-froid dans la tempête de poussière qui se lève.",
                    "CON", 14,
                    "Tu rentres au Bastion avant la bourrasque avec les trois plaques et le coffret intacts.",
                    "La poussière te cingle le visage, mais tu atteins la porte sud sain et sauf.",
                    "Attendre l'accalmie sous l'abri avant de repartir",
                    "Approche sûre : consomme un peu plus de temps, zéro risque.",
                    "Une fois le vent retombé, tu redescends tranquillement vers les remparts du Bastion."
                }
            },
            "Remettre les trois plaques et le coffret au mémorial de Korr",
            "Profond respect de la garnison et grosse XP de vétéran.",
            "Korr grave enfin les trois noms sur la stèle du Bastion. La garnison entière te rend un salut silencieux.",
            580, 400, 5,
            "Rendre les plaques mais garder le coffret de solde oublié",
            "Gros profit immédiat, mais une ombre sur ta parole.",
            "Korr pleure en retrouvant les plaques et ne soupçonne rien du coffret. Ta bourse s'alourdit en silence.",
            980, 310, -2
        });

        // 11. Flèche de Lymerie — L'Écho des Pierres Anciennes
        list.push_back({
            "echo_pierres",
            "L'Écho des Pierres Anciennes",
            "fleche_lymerie",
            "Une archiviste cherche trois relevés d'inscriptions pré-guilde menacées par des pilleurs.",
            "Archiviste Linéa",
            11,
            {
                {
                    "Étape 1 : Relever les glyphes",
                    "Sur les arches extérieures de Lymerie, la mousse ronge des gravures anciennes sur l'architecture des ponts de mana.",
                    "Décalquer et interpréter la syntaxe ancienne (INT)",
                    "Test d'Intelligence pour obtenir un relevé complet.",
                    "INT", 15,
                    "Ton relevé est d'une précision remarquable : chaque symbole d'ancrage est parfaitement lisible.",
                    "Quelques signes t'échappent, mais tu recopies fidèlement l'ensemble pour Linéa.",
                    "Faire une empreinte au charbon sur parchemin",
                    "Approche pratique qui ne rate aucun trait.",
                    "Trois feuilles propres au fusain capturent intégralement les trois inscriptions."
                },
                {
                    "Étape 2 : Les pilleurs d'arches",
                    "Au retour, deux chasseurs de reliques exigent tes relevés pour les revendre hors de l'archipel.",
                    "Les dissuader par ton aplomb et la garde de pont (CHA)",
                    "Test de Charisme pour les faire reculer sans dégâts aux parchemins.",
                    "CHA", 15,
                    "Tu leur fais comprendre que les sentinelles du pont les observent déjà : ils détalent sans insister.",
                    "L'échange est vif, mais ils préfèrent renoncer devant ta détermination.",
                    "Les contourner par la passerelle supérieure (DEX)",
                    "Approche agile pour protéger les parchemins.",
                    "Tu franchis l'arche haute d'un bond souple et laisses les pilleurs plantés en bas."
                }
            },
            "Remettre tous les relevés aux archives publiques de Lymerie",
            "Haute estime des érudits et très belle progression d'expérience.",
            "Linéa publie ton relevé sous ton nom : les ponts de Lymerie seront restaurés grâce à tes notes.",
            620, 440, 5,
            "Vendre les originaux à un collectionneur privé",
            "Somme considérable, mais les archives ferment leur porte un moment.",
            "Le collectionneur règle en pièces brillantes. Linéa reste sans nouvelle de ses parchemins.",
            1080, 320, -2
        });

        // 12. Palentopia — Les Cloches Englouties de Palentopia
        list.push_back({
            "cloches_palentopia",
            "Les Cloches Englouties de Palentopia",
            "palentopia",
            "Les balises sonores de l'écluse sud sonnent de travers et risquent d'égarer les navires.",
            "Ingénieur-plongeur Néris",
            12,
            {
                {
                    "Étape 1 : Descendre dans la chambre d'écluse",
                    "La pression monte vite dans le sas noyé. Des concrétions et un banc de crustacés blindés bloquent le battant principal.",
                    "Tenir la pression et dégager les câbles (CON)",
                    "Test de Constitution dans l'eau glacée.",
                    "CON", 15,
                    "Tu coupes les amarres corrodées et libères la chaîne d'une seule plongée nette.",
                    "Tu dois remonter reprendre souffle une fois, mais le câble est enfin dégagé.",
                    "Utiliser la cloche de plongée lestée de Néris",
                    "Approche technique sécurisée.",
                    "À l'abri de la cloche de bronze, tu travailles proprement et libères le mécanisme."
                },
                {
                    "Étape 2 : Réaccorder la cloche maîtresse",
                    "Le battant libéré, il faut recaler le contrepoids d'orichalque avant la haute mer.",
                    "Soulever et verrouiller le contrepoids (FOR)",
                    "Test de Force pour replacer l'axe en un seul geste.",
                    "FOR", 15,
                    "Le contrepoids clique dans son logement et une note claire résonne sous tout le dôme !",
                    "Avec le palan de secours, tu finis par recaler l'axe juste avant la sirène de marée.",
                    "Synchroniser le treuil avec Néris par signaux",
                    "Approche coordonnée sans effort excessif.",
                    "Deux coups de marteau sur le tube, le treuil tire, et la cloche retrouve sa voix juste."
                }
            },
            "Sécuriser l'écluse et rendre les pièces anciennes à la guilde du dôme",
            "Grande réputation maritime et solide expérience.",
            "Les pilotes de Palentopia saluent le retour de la balise claire. Néris inscrit ton nom sur la plaque de l'écluse.",
            720, 490, 5,
            "Récupérer discrètement les vieux alliages sonores du fond",
            "Butin marchand exceptionnel, mais Néris soupçonne un prélèvement.",
            "L'écluse fonctionne de nouveau, et les fragments de bronze ancien se revendent une fortune au comptoir.",
            1220, 360, -2
        });

        return list;
    }
}

const std::vector<LocalizedQuestChainDef>& LocalizedQuestChainSystem::catalog()
{
    static const std::vector<LocalizedQuestChainDef> kCatalog = buildCatalog();
    return kCatalog;
}

const LocalizedQuestChainDef* LocalizedQuestChainSystem::findById(const std::string& chainId)
{
    for (const LocalizedQuestChainDef& def : catalog())
    {
        if (def.id == chainId) return &def;
    }
    return nullptr;
}

std::vector<const LocalizedQuestChainDef*> LocalizedQuestChainSystem::chainsForCity(const std::string& cityId)
{
    std::vector<const LocalizedQuestChainDef*> result;
    for (const LocalizedQuestChainDef& def : catalog())
    {
        if (def.cityId == cityId)
        {
            result.push_back(&def);
        }
    }
    return result;
}

LocalizedQuestChainProgress LocalizedQuestChainSystem::progressFor(const Player& player, const std::string& chainId)
{
    LocalizedQuestChainProgress p;
    p.chainId = chainId;
    p.completedSteps = recordCount(player, "chaines_quetes_etapes", chainId);
    const PlayerJournalRecord* done = findRecord(player, "chaines_quetes_finies", chainId);
    if (done != nullptr && done->count > 0)
    {
        p.finished = true;
        if (done->label.find("ending=A") != std::string::npos) p.chosenEnding = "A";
        else if (done->label.find("ending=B") != std::string::npos) p.chosenEnding = "B";
    }
    return p;
}

int LocalizedQuestChainSystem::completedChainCount(const Player& player)
{
    int total = 0;
    for (const LocalizedQuestChainDef& def : catalog())
    {
        if (progressFor(player, def.id).finished) ++total;
    }
    return total;
}

int LocalizedQuestChainSystem::availableChainCountInCity(const Player& player, const std::string& cityId)
{
    int count = 0;
    for (const LocalizedQuestChainDef* def : chainsForCity(cityId))
    {
        const LocalizedQuestChainProgress prog = progressFor(player, def->id);
        if (!prog.finished && player.getLevel() >= def->minLevel)
        {
            ++count;
        }
    }
    return count;
}

LocalizedQuestChainStepResult LocalizedQuestChainSystem::advanceStep(
    Player& player,
    const std::string& chainId,
    int choiceIndex
)
{
    LocalizedQuestChainStepResult res;
    const LocalizedQuestChainDef* def = findById(chainId);
    if (def == nullptr)
    {
        res.lines.push_back("Chaîne de quêtes introuvable.");
        return res;
    }

    const LocalizedQuestChainProgress prog = progressFor(player, chainId);
    if (prog.finished)
    {
        res.lines.push_back("Cette histoire locale est déjà terminée pour ce personnage (pas de répétition infinie).");
        return res;
    }
    if (player.getLevel() < def->minLevel)
    {
        res.lines.push_back("Niveau insuffisant pour lancer cette histoire locale (niveau " + std::to_string(def->minLevel) + " requis).");
        return res;
    }

    const int totalSteps = static_cast<int>(def->steps.size());
    if (prog.completedSteps < totalSteps)
    {
        const LocalizedQuestChainStep& step = def->steps[static_cast<std::size_t>(prog.completedSteps)];
        res.lines.push_back(step.title);
        if (choiceIndex == 1)
        {
            int roll = 0;
            int total = 0;
            const bool passed = evaluateStepCheck(player, def->id, prog.completedSteps, step.statCheckA, step.dcA, roll, total);
            if (!step.statCheckA.empty())
            {
                res.lines.push_back(
                    "Jet " + step.statCheckA + " : d20(" + std::to_string(roll) + ") -> total "
                    + std::to_string(total) + " vs DD " + std::to_string(step.dcA)
                    + (passed ? " [RÉUSSITE]" : " [REPLI RP]")
                );
            }
            res.lines.push_back(passed ? step.outcomeASuccess : step.outcomeAFallback);
            if (passed)
            {
                ActionMasterySystem::recordPractice(player, ActionMasteryKind::DetailObservation, 1);
            }
        }
        else
        {
            res.lines.push_back(step.outcomeB);
        }

        player.recordCanonicalEvent("chaines_quetes_etapes", def->id, "step=" + std::to_string(prog.completedSteps + 1), 1);
        player.advanceWorldDayUnits(1);
        res.succeeded = true;
        res.lines.push_back(
            "Progression : étape " + std::to_string(prog.completedSteps + 1) + "/" + std::to_string(totalSteps + 1)
            + " validée. Reviens dans ce menu pour la suite !"
        );
        return res;
    }

    // Final branching resolution (once per character, zero infinite exploit)
    const bool endingA = (choiceIndex != 2);
    const int copper = endingA ? def->endingACopper : def->endingBCopper;
    const int xp = endingA ? def->endingAXp : def->endingBXp;
    const int repDelta = endingA ? def->endingARepDelta : def->endingBRepDelta;

    player.getInventory().earnCopper(copper);
    player.gainExperience(xp);
    player.advanceWorldDayUnits(1);

    player.recordCanonicalEvent(
        "chaines_quetes_finies",
        def->id,
        std::string("ending=") + (endingA ? "A" : "B") + " | " + def->title,
        1
    );
    if (repDelta > 0)
    {
        player.recordCanonicalEvent("reputation_locale_positive", def->cityId + "_" + def->id, "Histoire locale : " + def->title, repDelta);
        player.recordCanonicalEvent("entraide_locale", def->cityId + "_" + def->id, "Histoire locale : " + def->title, repDelta);
    }
    else if (repDelta < 0)
    {
        player.recordCanonicalEvent("reputation_locale_negative", def->cityId + "_" + def->id, "Choix opportuniste : " + def->title, -repDelta);
        player.recordCanonicalEvent("incidents_locaux", def->cityId + "_" + def->id, "Choix opportuniste : " + def->title, -repDelta);
    }

    res.succeeded = true;
    res.finishedChain = true;
    res.copperReward = copper;
    res.xpReward = xp;
    res.lines.push_back(endingA ? def->endingANarrative : def->endingBNarrative);
    res.lines.push_back("Récompenses : +" + Money::formatCopper(copper) + " | +" + std::to_string(xp) + " XP.");
    if (repDelta > 0)
    {
        res.lines.push_back("Conséquence durable : ta réputation dans la cité progresse (+" + std::to_string(repDelta) + ").");
    }
    else if (repDelta < 0)
    {
        res.lines.push_back("Conséquence durable : certains habitants gardent une trace prudente de ce dénouement.");
    }
    return res;
}

void LocalizedQuestChainSystem::openCityQuestChainsMenu(Player& player, const std::string& cityId)
{
    const City* city = City::findById(cityId);
    const std::string cityName = (city != nullptr) ? city->getName() : cityId;

    while (true)
    {
        const std::vector<const LocalizedQuestChainDef*> localChains = chainsForCity(cityId);
        MenuScreen screen("HISTOIRES LOCALES — " + cityName, "quest.localized_chains.menu");
        screen.addSubtitle(
            "Chaînes de quêtes en 3-4 étapes avec choix durables | Terminées au total : "
            + std::to_string(completedChainCount(player)) + "/" + std::to_string(catalog().size())
        );
        screen.addLine("Chaque histoire locale se joue une fois par personnage, avec des pistes accessibles à tous les builds.");
        screen.addBackOption("Retour à la ville", "quest.localized_chains.back");

        for (std::size_t i = 0; i < localChains.size(); ++i)
        {
            const LocalizedQuestChainDef* def = localChains[i];
            const LocalizedQuestChainProgress prog = progressFor(player, def->id);
            const int totalStages = static_cast<int>(def->steps.size()) + 1;

            std::string statusTag;
            bool enabled = true;
            if (prog.finished)
            {
                statusTag = " [Terminée — issue " + (prog.chosenEnding.empty() ? "?" : prog.chosenEnding) + "]";
                enabled = false;
            }
            else if (player.getLevel() < def->minLevel)
            {
                statusTag = " [Niveau " + std::to_string(def->minLevel) + " requis]";
                enabled = false;
            }
            else if (prog.completedSteps > 0)
            {
                statusTag = " [En cours : étape " + std::to_string(prog.completedSteps + 1) + "/" + std::to_string(totalStages) + "]";
            }
            else
            {
                statusTag = " [Nouvelle — " + std::to_string(totalStages) + " étapes]";
            }

            screen.addOption(
                static_cast<int>(i + 1),
                def->title + statusTag,
                def->npcContact + " — " + def->hookSummary,
                enabled,
                "quest.localized_chains.open." + def->id
            );
        }

        const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis une histoire locale.");
        Console::clear();
        if (choice == 0) return;
        if (choice < 1 || choice > static_cast<int>(localChains.size())) continue;

        const LocalizedQuestChainDef* def = localChains[static_cast<std::size_t>(choice - 1)];
        const LocalizedQuestChainProgress prog = progressFor(player, def->id);
        if (prog.finished || player.getLevel() < def->minLevel) continue;

        const int totalSteps = static_cast<int>(def->steps.size());
        MenuScreen stepScreen(def->title, "quest.localized_chains.step." + def->id);
        stepScreen.addSubtitle("Contact : " + def->npcContact + " | Étape " + std::to_string(prog.completedSteps + 1) + "/" + std::to_string(totalSteps + 1));
        stepScreen.addBackOption("Remettre à plus tard", "quest.localized_chains.step.back");

        if (prog.completedSteps < totalSteps)
        {
            const LocalizedQuestChainStep& step = def->steps[static_cast<std::size_t>(prog.completedSteps)];
            stepScreen.addLine(step.title);
            stepScreen.addLine(step.narrative);
            stepScreen.addOption(1, step.actionALabel, step.actionAHint, true, "quest.localized_chains.step.a");
            stepScreen.addOption(2, step.actionBLabel, step.actionBHint, true, "quest.localized_chains.step.b");
        }
        else
        {
            stepScreen.addLine("Dénouement de l'histoire : ton choix final laisse une trace durable dans " + cityName + ".");
            stepScreen.addOption(1, def->endingALabel, def->endingAHint, true, "quest.localized_chains.ending.a");
            stepScreen.addOption(2, def->endingBLabel, def->endingBHint, true, "quest.localized_chains.ending.b");
        }

        const int stepPick = TerminalInterface::askMenuChoiceFromOptions(stepScreen, "Choisis ton approche.");
        Console::clear();
        if (stepPick == 0) continue;

        const LocalizedQuestChainStepResult result = advanceStep(player, def->id, stepPick);
        MessageScreen::show(
            result.finishedChain ? ("HISTOIRE TERMINÉE — " + def->title) : def->title,
            "quest.localized_chains.result." + def->id,
            result.lines,
            false
        );
    }
}
