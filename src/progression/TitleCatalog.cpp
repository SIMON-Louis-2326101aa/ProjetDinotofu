// EN: TitleCatalog.cpp implements character title metadata, hidden trophy rules and completion checks.
// FR: TitleCatalog.cpp implémente les métadonnées des titres, les trophées cachés et les vérifications de complétion.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#include "progression/TitleCatalog.hpp"

#include <algorithm>

namespace
{
    using TitleCatalog::TitleDefinition;

    const std::string& genericEffectForCategory(const std::string& category)
    {
        static const std::string guild = "Réputation de guilde : peut influencer certains dialogues, contrôles de rang et réactions de comptoir.";
        static const std::string hunt = "Réputation de chasse : peut influencer des dialogues de guilde, pistes de bestiaire et contrats liés aux monstres.";
        static const std::string boss = "Réputation de boss : prouve un exploit majeur, peut ouvrir des dialogues rares et réactions de PNJ.";
        static const std::string economy = "Réputation économique : peut influencer des dialogues de marchands, registres, taxes ou missions de comptoir.";
        static const std::string city = "Réputation locale : peut changer certaines réactions de ville, rumeurs et demandes de guilde.";
        static const std::string biome = "Mémoire d'exploration : peut influencer des dialogues de route, biomes et rapports de terrain.";
        static const std::string bestiary = "Mémoire de registre : peut enrichir les dialogues de bestiaire, matériaux et dossiers de découverte.";
        static const std::string anomaly = "Affinité d'anomalie : peut modifier certains dialogues liés aux interfaces, hallucinations et erreurs.";
        static const std::string curse = "Trace de malédiction : peut influencer l'église, les diagnostics, les réactions de boss et les états spéciaux.";
        static const std::string coop = "Réputation de groupe : peut influencer les dialogues coop, partages de primes et réactions d'alliés.";
        static const std::string story = "Trace d'histoire : marque une étape narrative majeure sans forcément donner un bonus de combat brut.";
        static const std::string funny = "Titre surtout roleplay : peut déclencher des répliques drôles ou humiliantes, sans bonus direct prévu.";
        static const std::string completion = "Titre de complétion : sert de preuve ultime et peut être utilisé par des scènes ou dialogues de fin.";
        static const std::string system = "Titre de système : marque une action méta du personnage, avec effet très faible surtout interface/lore.";
        static const std::string generic = "Titre de réputation : effet principalement narratif, social ou contextuel.";

        if (category.find("Guilde") != std::string::npos) return guild;
        if (category.find("Chasse") != std::string::npos) return hunt;
        if (category.find("Boss") != std::string::npos) return boss;
        if (category.find("Économie") != std::string::npos || category.find("Economie") != std::string::npos) return economy;
        if (category.find("Ville") != std::string::npos) return city;
        if (category.find("Biomes") != std::string::npos) return biome;
        if (category.find("Bestiaire") != std::string::npos) return bestiary;
        if (category.find("Anomalie") != std::string::npos) return anomaly;
        if (category.find("Malédictions") != std::string::npos || category.find("Maledictions") != std::string::npos) return curse;
        if (category.find("Coop") != std::string::npos) return coop;
        if (category.find("Histoire") != std::string::npos) return story;
        if (category.find("Drôle") != std::string::npos || category.find("Drole") != std::string::npos) return funny;
        if (category.find("Complétion") != std::string::npos || category.find("Completion") != std::string::npos) return completion;
        if (category.find("Système") != std::string::npos || category.find("Systeme") != std::string::npos) return system;
        return generic;
    }

    struct RawTitleDef
    {
        const char* name;
        const char* category;
        const char* unlockHint;
        bool visibleBeforeUnlock;
        const char* effect;
        bool requiredForUltimate;
        const char* ultimateAlternativeGroup;
    };

    constexpr RawTitleDef title(
        const char* name,
        const char* category,
        const char* unlockHint,
        bool visibleBeforeUnlock,
        const char* effect = "",
        bool requiredForUltimate = true,
        const char* ultimateAlternativeGroup = ""
    )
    {
        return RawTitleDef{
            name,
            category,
            unlockHint,
            visibleBeforeUnlock,
            effect,
            requiredForUltimate,
            ultimateAlternativeGroup
        };
    }

    bool containsTitle(const std::vector<std::string>& titles, const std::string& titleName)
    {
        const std::string canonicalTarget = TitleCatalog::canonicalizeTitleName(titleName);
        for (const std::string& owned : titles)
        {
            if (TitleCatalog::canonicalizeTitleName(owned) == canonicalTarget)
            {
                return true;
            }
        }
        return false;
    }
}

namespace TitleCatalog
{
    const std::vector<TitleDefinition>& availableTitleDefinitions()
    {
        static constexpr RawTitleDef kRawTitles[] = {
            // Titres visibles : repères simples que le joueur peut comprendre sans spoiler un secret.
            title("Bienvenue dans Dinotofu", "Système", "Lancer le jeu avec un personnage chargé ou créé.", true, "Titre de session : prouve que le personnage a ouvert le registre du jeu. Effet très faible : peut déclencher de petites lignes d'accueil."),
            title("Voix du terminal", "Système", "Lancer le jeu depuis la version terminal.", true, "Titre de session : identité terminal/console assumée. Effet très faible : peut modifier certaines répliques d'interface ou de registre."),
            title("Rencontre avec notre cobaye", "Système / tutoriel", "Lancer le tutoriel avec Jean-Michel Test au moins une fois.", true, "Trophée de compte : prouve que tu as rencontré le cobaye officiel. Aucun bonus de combat ; Jean-Michel a déjà assez de problèmes comme ça."),
            title("J'ai lu le manuel", "Système / tutoriel", "Terminer le tutoriel de Jean-Michel Test.", true, "Trophée de compte : confirme que les bases de la ville, des contrats, de l'exploration et du combat ont été vues."),
            title("Ami du petit Dinotofu", "Système / compagnon", "Consulter le compagnon Dinotofu au moins une fois.", true, "Titre de confort : le petit Dinotofu sait désormais que tu viens parfois demander conseil. Aucun bonus de combat direct.", true),
            title("Œil de serrure", "Combat / observation", "Avec un profil discret, répéter l'observation tactique jusqu'à apprendre à lire serrures, pièges et failles.", false, "Titre d'apprentissage : marque l'acquisition de la lecture des serrures et failles. Il reste hors complétion ultime car son accès dépend du profil joué.", false),
            title("Une sorte de titre ?", "Système", "Obtenir son premier titre, quel qu'il soit.", true, "Et une sorte de description..."),
            title("On ne dira rien...", "Système / altération", "Altérer volontairement au moins un personnage du compte avec un code de triche officiel.", false, "Trophée spécial de compte : le registre a parfaitement vu ce qui s'est passé. Il reste le seul trophée de compte accordé par la triche et ne compte jamais pour la complétion ultime.", false),
            title("Premier pas, dernier souffle", "Drôle / mort définitive", "Mourir au niveau 1 en Mort définitive.", false, "Trophée secret hors complétion ultime : les tavernes raconteront longtemps cet exploit éclair, et tout héritier qui honore cette tombe repartira avec un Bonnet d'âne d'héritage.", false),
            title("Serment du seuil tardif", "Système / mort définitive", "Passer volontairement et irréversiblement en Mort définitive en cours d'aventure (dès le niveau 12).", false, "Trophée optionnel hors complétion ultime : distingue un personnage ayant scellé la Mort définitive en cours de route plutôt que dès le niveau 1.", false),
            title("Témoin de la Lune de Sang", "Exploration / cycle lunaire", "Participer à une nuit de Lune de Sang (Rouge) en combat ou en exploration.", true, "Trophée lunaire : prouve que tu as affronté la nuit rouge et ses créatures déchaînées.", false),
            title("Veilleur de la Lune d'Arcane", "Exploration / cycle lunaire", "Participer à une nuit de Lune d'Arcane (Bleue) en combat ou en exploration.", true, "Trophée lunaire : prouve que tu as traversé une nuit saturée d'énergie arcanique.", false),
            title("Éveillé de la Lune de Sève", "Exploration / cycle lunaire", "Participer à une nuit de Lune de Sève (Verte) en combat ou en exploration.", true, "Trophée lunaire : prouve que tu as marché sous la vitalité débordante de la lune verte.", false),
            title("Sous la Lune d'Éclat", "Exploration / cycle lunaire", "Participer à une nuit de Lune d'Éclat (Blanche pure) en combat ou en exploration.", true, "Trophée lunaire : prouve que tu as agi sous la clarté blanche qui interdit tout vol.", false),
            title("Chasseur de la Lune d'Ambre", "Exploration / cycle lunaire", "Participer à une nuit de Lune d'Ambre (Jaune) en combat ou en exploration.", true, "Trophée lunaire : prouve que tu as tenté ta fortune durant une nuit de lune d'ambre.", false),
            title("Sous les cinq lunes", "Exploration / cycle lunaire", "Avoir participé aux cinq nuits lunaires différentes (Sang, Arcane, Sève, Éclat et Ambre).", true, "Trophée lunaire complet : salue un aventurier ayant affronté chacune des cinq lunes nocturnes.", false),
            title("Réveil à midi, sans regret", "Drôle / sommeil", "Se réveiller à Midi (2/5) par fatigue après au moins deux couchers tardifs consécutifs en pleine nuit.", false, "Trophée secret de sommeil : les aubergistes savent désormais qu'il vaut mieux frapper deux fois à ta porte.", false),
            title("Veille préparée", "Exploration / cycle lunaire", "Faire une sieste diurne volontaire jusqu'à la Nuit (5/5) pour préparer une sortie nocturne.", true, "Trophée nocturne : tu sais attendre la tombée de la nuit sans perdre une journée entière.", false),
            title("Bain de sang rentable", "Exploration / cycle lunaire", "Remporter un combat sous Lune de Sang (Rouge) et décrocher le jackpot de récompense x2.", true, "Trophée lunaire : la Lune de Sang mord fort, mais tu sais encaisser la prime maximale.", false),
            title("Défi sous lumière pure", "Boss / cycle lunaire", "Vaincre un boss durant une nuit de Lune d'Éclat (Blanche pure), alors que ses stats sont renforcées.", true, "Exploit lunaire : même renforcé par la lumière blanche, le boss n'a pas tenu.", false),
            title("Visiteur d'outre-biome", "Exploration / cycle lunaire", "Vaincre un esprit lunaire (« Esprit de ... ») attiré hors de son biome d'origine par la lune active.", true, "Trophée lunaire : tu as croisé et vaincu une manifestation nocturne venue d'un autre biome.", false),
            title("Couper la tête de la meute", "Combat / élite", "Éliminer un monstre Élite qui renforçait activement au moins un allié de sa propre race via son aura de meneur.", true, "Trophée tactique : abattre le meneur brise immédiatement la cohésion de sa meute.", false),
            title("L'autre visage", "Monde / clandestin", "Activer une double identité publique grâce à un masque ou aux réflexes d'une classe furtive.", true, "Trophée clandestin : en ville, peu de gens savent quel nom se cache vraiment derrière ton masque.", false),
            title("Rien à déclarer, monsieur l'agent", "Monde / clandestin", "Réussir un bluff ou une dissimulation lors d'une fouille de gardes tout en transportant des articles [ILLÉGAL].", false, "Trophée secret clandestin : un sourire calme vaut parfois mieux qu'un pot-de-vin.", false),
            title("Les mains dans le sac", "Drôle / clandestin", "Se faire confisquer au moins un article [ILLÉGAL] par la garde lors d'un contrôle.", false, "Trophée secret de contrebande : le sergent te connaît désormais par ton prénom.", false),
            title("Médecine d'arrière-cour", "Monde / clandestin", "Se faire soigner à bas prix par le soigneur clandestin du quartier discret.", true, "Trophée clandestin : pas de registre, pas de questions, juste des bandages qui tiennent.", false),
            title("L'ombre du premier jour", "Combat / furtivité", "Utiliser la technique Voile de dissimulation en combat (Voleur niv. 1 ou Assassin niv. 2).", true, "Trophée de furtivité : effacer ta trace en plein combat devient vite une seconde nature.", false),
            title("Tradition familiale douteuse", "Drôle / héritage", "Honorer la tombe d'un personnage mort au niveau 1 en Mort définitive et hériter de son Bonnet d'âne.", false, "Trophée secret d'héritage : certains héritent d'une épée ancestrale, d'autres d'un chapeau qui fait parler toute la taverne.", false),
            title("Inscrit au registre des rivalités", "Tournoi / système", "Créer un personnage officiellement inscrit dans une période de tournoi active.", true, "Trophée de tournoi : ton nom figure officiellement au registre d'une saison des rivalités.", false),
            title("Bilan scellé", "Tournoi / système", "Exporter une fiche de score officielle de tournoi avec son empreinte de vérification.", true, "Trophée de tournoi : ton bilan de parcours a été scellé et archivé proprement.", false),
            title("Chasseur de bonnes affaires", "Économie / boutiques", "Acheter un article marqué [PROMO] lors d'une rotation dynamique de boutique.", true, "Les marchands chuchotent que tu flaires les réductions avant même qu'ils ne retournent l'ardoise.", false),
            title("Premier devant l'étal", "Économie / boutiques", "Acheter un arrivage limité [Jour J !] en boutique.", true, "Arrivé tôt au comptoir : les pièces d'un seul jour ne t'échappent pas.", false),
            title("Ça vaut son prix", "Économie / boutiques", "Acheter un article marqué [CONVOITÉ] malgré la hausse locale de tarif.", true, "Quand on veut une pièce précise, on ne discute pas la file d'attente.", false),
            title("Carnet d'atelier", "Artisanat / plans", "Connaître au moins 5 plans d'artisanat différents (plans de départ compris).", true, "Ton carnet commence à ressembler à celui d'un vrai compagnon artisan.", false),
            title("Bibliothèque d'artisan", "Artisanat / plans", "Connaître l'intégralité des 24 plans d'artisanat du catalogue.", true, "Plus aucun schéma d'arme, d'armure ou d'élixir avancé n'a de secret pour ton établi.", true),
            title("Trouvé dans la poussière", "Exploration / artisanat", "Découvrir un plan d'artisanat sur le terrain (exploration ou butin de boss).", true, "Les meilleurs schémas ne dorment pas toujours sur une étagère de librairie.", false),
            title("Sceau du maître-œuvre", "Artisanat / forge", "Forger une arme ou assembler une armure de qualité [Maître-œuvre] depuis un plan.", true, "Ta signature d'atelier donne à l'acier une trempe supérieure aux modèles standards.", false),
            title("Alchimie proportionnelle", "Artisanat / alchimie", "Fabriquer une potion proportionnelle (% PV ou % dégâts) à l'atelier.", true, "Fini les fioles dépassées au bout de dix niveaux : tes mélanges suivent enfin ton échelle.", false),
            title("Éveil de vocation", "Classes / évolution", "Valider les 5 jalons d'éveil au Terrain d'entraînement et faire évoluer volontairement sa classe au palier supérieur.", true, "Ton métier n'est plus un simple apprentissage : tu portes désormais un vrai titre de maîtrise.", true),
            title("Pièce singulière", "Équipement / qualité", "Obtenir ou forger un objet doté d'au moins un trait natif singulier.", true, "Certaines pièces naissent avec un caractère propre dès la forge ou l'alambic.", false),
            title("Travail de légende", "Équipement / qualité", "Obtenir ou forger un équipement ou élixir de qualité Exceptionnelle, Légendaire ou Mythique.", true, "Les maîtres artisans se retournent pour examiner ton ouvrage.", false),
            title("Système D", "Équipement / drôle", "Acheter ou utiliser un objet défectueux (Mal forgé ou Diluée) sans complexe.", false, "Tant que ça tape ou que ça soigne un peu, ça fait l'affaire.", false),
            title("Une impression de déjà vu", "Monde / échos", "Croiser dans le monde l'écho vivant d'un autre personnage de ton propre compte.", true, "Deux destins issus du même joueur qui se saluent enfin à la taverne.", false),
            title("Miroir sur le sable", "Combat / échos", "Disputer un duel amical contre l'IA miroir d'un autre personnage de ton propre compte.", true, "Rien de mieux que de se mesurer à ses propres choix de build.", false),
            title("Équipe 100 % maison", "Guilde / échos", "Retenir au moins deux autres personnages de ton propre compte dans ton équipe miroir.", true, "Pourquoi faire confiance à des inconnus quand tu peux recruter tes propres héros ?", false),
            title("Un peu narcissique quand même", "Foyer / drôle", "Entamer une romance, une Bague de Lien ou un foyer avec un autre personnage issu de ton propre compte.", false, "On n'est jamais mieux compris que par un autre de ses propres personnages.", false),
            title("Pris(e) la main dans le multivers", "Foyer / drôle", "Confronter un écho amoureux après avoir découvert que son vrai homologue s'est marié ailleurs.", false, "Se faire tromper par sa propre sauvegarde, c'est quand même une première.", false),
            title("Dernier adieu d'un écho", "Monde / échos", "Recueillir les derniers souvenirs d'un écho arrivé à l'heure fatidique de son destin.", false, "Certains visages finissent par s'effacer, mais leurs lettres restent.", false),
            title("Mets-le moi de côté", "Économie / boutiques", "Gagner la confiance d'un marchand et réserver un article en versant un acompte.", true, "Les boutiquiers connaissent ton nom et te gardent les belles pièces sous le comptoir.", false),
            title("C'est pas toi qui décides", "Monde / échos", "Ordonner à un écho bloqué de forcer son Éveil de classe et essuyer son refus RP.", false, "Même un écho de ton propre compte a son caractère.", false),
            title("J'avais oublié mon ticket", "Économie / drôle", "Récupérer les 25 % d'avance d'une réservation expirée après les 4 jours de grâce (au comptoir ou via la Guilde).", false, "Au moins le marchand a gardé la monnaie honnêtement sous le comptoir.", false),
            title("Savoir-faire local", "Équipement / villes", "Acheter ou forger une pièce régionale propre à l'une des 10 villes du continent.", true, "Chaque cité forge son acier à sa manière, et tu sais en reconnaître la signature.", false),
            title("Aux couleurs de la région", "Guilde / villes", "Honorer une demande régionale ou locale propre à une ville du continent.", true, "Les comptoirs provinciaux se passent déjà ton nom pour les contrats locaux.", false),
            title("Aventurier", "Guilde", "Réussir l'inscription officielle de la guilde.", true),
            title("Aventurier rang F", "Guilde", "Valider des contrats officiels après inscription.", true),
            title("Aventurier rang E", "Guilde", "Monter le dossier de guilde avec assez de contrats et de niveau.", true),
            title("Aventurier rang D", "Guilde", "Atteindre le rang D de guilde.", true),
            title("Un bon entraînement", "Guilde / entraînement", "Battre Torvald dans un 1v1 amical de guilde.", true, "Reconnaissance d'entraînement : Torvald sait que tu tiens un duel propre et peut réagir autrement aux bases d'équipe."),
            title("On recrute !", "Guilde / clan", "Battre Torvald puis accepter d'ouvrir légalement ton équipe aux candidats.", true, "Titre actif de recrutement : augmente les occasions de croiser des PNJ recrutables jusqu'au groupe solo complet de 6 personnes (joueur + 5 recrues)."),
            title("Anti clan", "Guilde / clan", "Battre Torvald puis choisir une posture de groupe fermé.", true, "Titre actif de fermeture : bloque volontairement les rencontres de PNJ recrutables tant qu'il est équipé."),
            title("Aventurier rang C", "Guilde", "Atteindre le rang C de guilde.", true),
            title("Aventurier rang B", "Guilde", "Atteindre le rang B de guilde.", true),
            title("Aventurier rang A", "Guilde", "Atteindre le rang A de guilde.", true),
            title("Main fiable de la guilde", "Guilde", "Valider plusieurs contrats simples sans être un poids pour le panneau.", true),
            title("Aide de quartier", "Ville / guilde", "Rendre service aux habitants par des contrats sobres.", true),
            title("Sac discipliné", "Quêtes / inventaire", "Réussir une quête de tri de sac ou d'inventaire trop chargé sans perdre l'objet important.", false, "Influence faible : les intendants et marchands font davantage confiance à ton sens du tri."),
            title("Armurier qui écoute", "Quêtes / équipement", "Réussir une quête d'armure mal ajustée en respectant la morphologie d'une race ou sous-race.", false, "Influence faible : forgerons et semi-humains réagissent mieux à tes conseils d'ajustement."),
            title("Intendant de terrain", "Quêtes / inventaire", "Réussir une mission de préparation d'inventaire, équipement ou durabilité.", false, "Influence faible : la guilde te voit comme quelqu'un qui prépare son sac avant de mourir bêtement."),
            title("Chaîne tenue", "Quêtes de guilde", "Terminer une suite de demandes, délais ou priorités sans casser le fil de mission.", false, "Influence faible : le comptoir fait davantage confiance à ta gestion des priorités."),
            title("Partenaire fiable", "Coop", "Valider une mission liée à la participation ou aux récompenses de groupe.", false, "Influence faible : les alliés et la guilde remarquent que tu ne triches pas sur la participation."),
            title("Arme entretenue", "Équipement / durabilité", "Débloquer ou utiliser une habitude de soin d'arme avant une sortie risquée.", false, "Influence faible : forgerons et guildes remarquent que tu prépares ton arme avant qu'elle ne casse."),
            title("Armure qui respire", "Équipement / durabilité", "Respecter assez souvent l'ajustement d'une armure, surtout avec races ou sous-races.", false, "Influence faible : les artisans réagissent mieux à tes remarques d'ajustement."),
            title("Retour par le bon chemin", "Biomes / exploration", "Accumuler assez de routes, fuites ou explorations pour apprendre à revenir proprement.", false, "Influence faible : améliore surtout les dialogues de route et d'exploration."),
            title("Éclaireur de route", "Biomes / exploration", "Valider des missions de route, de piste ou d'exploration lisible.", true),
            title("Archiviste de terrain", "Bestiaire / matériaux", "Rapporter des observations utiles au registre.", true),
            title("Trieur de matériaux", "Bestiaire / matériaux", "Aider la guilde à classer des composants ou lots douteux.", true),
            title("Chasseur de guilde", "Chasse", "Valider une première chasse chiffrée officielle.", true),
            title("Chasseur confirmé", "Chasse", "Valider une chasse chiffrée de rang B ou plus.", true),
            title("Nettoyeur de nuisibles", "Chasse", "Valider une chasse contre rats, slimes, gobelins ou insectoïdes mineurs.", true),
            title("Pisteur de bêtes", "Chasse", "Valider une chasse contre loups, ours ou bêtes lourdes.", true),
            title("Gardien des tombes", "Chasse", "Valider une chasse de squelettes, goules, revenants ou morts-vivants.", true),
            title("Briseur d'automates", "Chasse", "Valider une chasse de golems, automates, armures vivantes, statues ou pantins animés.", true),
            title("Première chute officielle", "Drôle / survie", "Mourir au moins une fois en mode non définitif.", true, "Titre roleplay : rappelle que le personnage a déjà connu une vraie chute."),
            title("Survivant administratif", "Drôle / survie", "Revenir après une mort que le registre a dû noter.", true),

            // Titres secrets : volontairement nombreux et masqués pour préserver la découverte.
            title("Aventurier rang S", "Guilde", "Atteindre le rang S de guilde.", false),
            title("Aventurier rang SS", "Guilde", "Atteindre le rang SS de guilde.", false),
            title("Aventurier rang SSS", "Guilde", "Atteindre le rang SSS de guilde.", false),
            title("Aventurier - Héros mondial", "Guilde", "Atteindre le rang Héros mondial.", false),
            title("Aventurier - Légende", "Guilde", "Atteindre le rang Légende.", false),
            title("Aventurier - Rang divin", "Guilde", "Atteindre le rang Dieu.", false),
            title("Le registre n'a plus de rang", "Guilde", "Atteindre le rang maximum actuel de guilde.", false),
            title("Niveau maximum, problème minimum", "Guilde", "Atteindre le niveau maximum du personnage.", false, "Titre de progression : peut déclencher des réactions de PNJ qui comprennent que le niveau n'est plus le vrai problème."),
            title("Nom scellé par la guilde", "Guilde", "Valider une mission que le panneau préfère ne pas expliquer.", false),
            title("Sang-froid de rang S", "Guilde", "Terminer un contrat de rang S ou supérieur sans que la guilde le banalise.", false),
            title("Vétéran des contrats scellés", "Guilde", "Accumuler des contrats très dangereux ou confidentiels.", false),
            title("Mandataire des rois", "Guilde", "Réussir une mission de portée royale ou mondiale.", false),
            title("Ligne vivante du registre", "Guilde", "Approcher les contrats que les registres modifient eux-mêmes.", false),

            title("Premier éclat de platine", "Économie", "Obtenir et posséder au moins une pièce de platine pour la première fois.", false, "Titre de seuil monétaire : le platine attire immédiatement l’attention et peut colorer les réactions de marchands, notables ou aventuriers."),
            title("Millionnaire qui recompte", "Économie", "Posséder au moins 1 000 000 de pièces.", false),
            title("Banquier de l'impossible", "Économie", "Posséder au moins 10 000 000 de pièces.", false),
            title("Le coffre a peur de toi", "Économie", "Accumuler une richesse assez absurde pour inquiéter les marchands.", false, "Titre drôle et économique : peut provoquer des réactions de marchands ou de banquiers."),
            title("Contrôleur de prix", "Économie", "Corriger ou vérifier une mission liée aux prix, taxes, stocks ou monnaies.", false),
            title("Commis de crise", "Économie", "Aider une ville ou un comptoir pendant une tension économique réelle.", false),
            title("Livreur sous tension", "Économie", "Mener un convoi ou une livraison fragile malgré les routes et les coûts.", false),
            title("Marchand qui recompte", "Économie", "Démêler une facture, une monnaie ou un registre qui ne tombe pas juste.", false),
            title("Aide de comptoir", "Économie / commerce", "Rendre un premier service propre à Prunigil.", true, "Confiance marchande légère : Prunigil et certains vendeurs reconnaissent une aide déjà formée."),
            title("Apprenti de Prunigil", "Économie / commerce", "Accumuler plusieurs services réussis au comptoir de Prunigil.", true, "Confiance marchande : peut ouvrir des recommandations et quelques vendeurs temporaires."),
            title("Vérificateur de registre", "Économie / commerce", "Traiter assez de contrats, comptes et documents sensibles pour être reconnu comme vérificateur.", false, "Confiance marchande avancée : davantage de vendeurs temporaires et de suites de dossiers peuvent apparaître."),
            title("Mandataire du comptoir", "Économie / commerce", "Atteindre le plus haut palier actuel de confiance de Prunigil.", false, "Confiance marchande élevée : les vendeurs itinérants les plus prudents acceptent les recommandations de Prunigil."),
            title("Négociateur de crise", "Ville / guilde", "Résoudre une mission sociale ou politique sans transformer le problème en bagarre.", false),
            title("Main des réparations", "Ville / guilde", "Aider une ville abîmée avec des actions concrètes et modestes.", false),
            title("Rumeur calmée", "Ville / guilde", "Empêcher un panneau, une rumeur ou un témoin de déclencher une panique inutile.", false),
            title("Médiateur semi-humain", "Semi-humains / sous-races", "Désamorcer une mission liée aux races, sous-races ou malentendus sociaux.", false),
            title("Parole sans morsure", "Semi-humains / sous-races", "Faire respecter une différence raciale sans en faire un pouvoir gratuit.", false),

            title("Grand chasseur de guilde", "Chasse", "Valider une chasse chiffrée de rang S ou plus.", false),
            title("Ratier des caves", "Chasse", "Nettoyer assez de nuisibles pour que les caves respirent.", false),
            title("Gobelinophobe administratif", "Chasse", "Valider des contrats gobelins avec preuves de guilde.", false),
            title("Fléau des slimes", "Chasse", "Faire assez de nettoyage gélatineux pour marquer le registre.", false),
            title("Morsure rendue", "Chasse", "Valider des chasses de loups ou bêtes à crocs.", false),
            title("Tisseur coupé", "Chasse", "Nettoyer des nids ou fils insectoïdes sans y laisser la mission.", false),
            title("Os remis au silence", "Chasse", "Accumuler des contrats morts-vivants ou funéraires.", false),
            title("Traqueur de draconides", "Chasse", "Valider une chasse de draconides ou drakes.", false),
            title("Tueur de dragon", "Chasse", "Valider une chasse officielle visant des dragons.", false),
            title("Fléau infernal", "Chasse", "Valider une chasse visant des démons ou présences infernales.", false),
            title("Bourreau des nids impossibles", "Chasse", "Éteindre une source de monstres qui refuse les rapports normaux.", false),
            title("Ça compte comme entraînement", "Chasse", "Tuer au moins 10 monstres.", false),
            title("Nettoyeur professionnel", "Chasse", "Tuer au moins 100 monstres.", false),
            title("Le compteur a abandonné", "Chasse", "Tuer au moins 1 000 monstres.", false),
            title("Pourquoi ils étaient autant ?", "Chasse", "Tuer au moins 10 000 monstres.", false, "Titre drôle de massacre administratif : surtout utilisé pour réactions de guilde et registres."),
            title("Encore un slime ?", "Drôle / chasse", "Accumuler une réputation liée aux slimes ou aux nuisibles répétitifs.", false),

            title("Cartographe de biome", "Biomes / exploration", "Corriger ou explorer une mission où le terrain compte vraiment.", false),
            title("Marcheur de frontières", "Biomes / exploration", "Explorer une limite de biome ou de carte instable.", false),
            title("Pied sûr des ruines", "Biomes / exploration", "Revenir de ruines, carrières, caveaux ou ateliers dangereux.", false),
            title("Respiration de brume", "Biomes / exploration", "Survivre à une mission où la brume, l'eau ou les canaux troublent la route.", false),
            title("Corniche tenue", "Biomes / exploration", "Revenir d'une falaise, montagne ou route draconique sans y laisser le dossier.", false),
            title("Frontière refusée", "Biomes / exploration", "Stabiliser une région que les cartes refusent de garder.", false),

            title("Inspecteur de reliques", "Bestiaire / matériaux", "Classer une ressource rare, ancienne ou liée à un boss.", false),
            title("Lecteur de traces", "Bestiaire / matériaux", "Compléter un dossier de terrain sans révéler une faiblesse gratuite.", false),
            title("Catalogue vivant", "Bestiaire / matériaux", "Étudier une archive ou un bestiaire qui semble te lire en retour.", false),
            title("Main qui ne vend pas tout", "Bestiaire / matériaux", "Conserver assez de logique dans les matériaux rares pour ne pas les brader.", false),
            title("Œil des composants maudits", "Bestiaire / matériaux", "Identifier un lot dont la qualité ou la rareté ment.", false),

            title("Lecteur d'anomalies", "Anomalie", "Valider un contrat de guilde lié aux interfaces fausses, hallucinations ou anomalies.", false),
            title("Œil fissuré", "Anomalie", "Subir ou résoudre assez d'affichages impossibles pour apprendre à douter proprement.", false),
            title("Celui qui recompte les cibles", "Anomalie", "Survivre à des missions où le nombre d'ennemis ment.", false),
            title("Erreur impossible", "Anomalie", "Vaincre une source d'interface corrompue.", false),
            title("Erreur de surface", "Anomalie", "Vaincre la première émanation de l'Anomalie.", false),
            title("Source dissipée", "Anomalie", "Vaincre la Source stable de l'Anomalie.", false, "Titre secret : l'interface reconnaît que le joueur a brisé la source sans vraiment la tuer."),
            title("Texture qui respire", "Anomalie", "Voir la Source de l'Anomalie se dissiper dans les textures.", false),
            title("Menu qui répond", "Anomalie", "Être reconnu par une anomalie qui n'aurait pas dû lire le joueur.", false),
            title("Débogueur de cauchemar", "Anomalie", "Faire face à une corruption d'interface sans suivre ses provocations.", false),
            title("Je lis les menus maintenant", "Drôle / anomalie", "Survivre à une situation où l'interface mentait assez pour devenir traumatisante.", false),

            title("Exorcisé par revanche", "Malédictions", "Briser une malédiction de boss en rebattant sa source.", false),
            title("Porteur de trace", "Malédictions", "Continuer malgré une trace de boss ancrée hors combat.", false),
            title("Ancre brisée", "Malédictions", "Retirer une trace que l'église ne pouvait pas exorciser seule.", false),
            title("Sang noir rendu", "Malédictions", "Reprendre ce que Zelef avait marqué.", false),
            title("Proie qui mord", "Malédictions", "Revenir face à Lyknir avec la marque encore fraîche.", false),
            title("Rancune éteinte", "Malédictions", "Faire taire une rancune abyssale à sa source.", false),
            title("Triplement maudit", "Malédictions / défi", "Porter au moins trois malédictions actives en même temps.", false, "Titre de défi maudit : les exorcistes, la guilde et certains vendeurs remarquent que trois problèmes surnaturels cohabitent déjà sur toi."),
            title("Le quatrième problème", "Malédictions / défi", "Remporter un combat en portant au moins trois malédictions actives.", false, "Titre de défi : tu étais déjà triplement maudit, mais l'adversaire a quand même réussi à devenir le problème supplémentaire."),

            title("Pas une égratignure", "Défis de guilde", "Remporter un combat sans subir le moindre dégât.", false, "Marque d'exploit : peut provoquer des réactions de guilde, sans bonus de combat direct."),
            title("À l'ancienne", "Défis de guilde", "Remporter un combat uniquement avec des attaques simples, sans compétence ni consommable.", false),
            title("Boss sans réserve", "Défis de guilde / boss", "Vaincre un boss sans utiliser de consommable.", false),
            title("Seulement toi et le boss", "Défis de guilde / boss", "Vaincre un boss sans consommable, compétence de classe ni technique d'arme.", false),
            title("Encore debout, malheureusement", "Défis de guilde / drôle", "Remporter un combat avec au plus un quart de ses PV maximum.", false),
            title("Trois victoires, zéro gorgée", "Défis de guilde", "Remporter trois combats propres sans utiliser de consommable.", false),
            title("Le mur qui répond", "Défis de guilde", "Défendre plusieurs fois puis remporter le combat.", false),
            title("Victoire sous mauvaise influence", "Défis de guilde / malédictions", "Remporter plusieurs combats en portant au moins une malédiction.", false),
            title("Élite sans fiole", "Défis de guilde / élite", "Vaincre une créature élite ou un mini-boss sans consommable.", false),
            title("Ça devait être rapide", "Défis de guilde / drôle", "Remporter un combat ayant duré au moins six tours d'action.", false),
            title("Six problèmes de moins", "Défis de guilde", "Éliminer six créatures dans le cadre d'un même défi.", false),
            title("Survivant des caisses", "Défis marchands", "Remporter le défi amical de Bob et Maurice avec uniquement le contenu des caisses.", false),
            title("Témoin du marchand bleu", "Légendes / marchands", "Rencontrer le vendeur héroïque dont les rumeurs paraissaient trop absurdes.", false),
            title("Les deux du même comptoir", "Marchands / drôle", "Rencontrer Bob et Maurice et comprendre qu'ils ne voyageront jamais séparément.", false),
            title("Personne ne reste derrière", "Défis de groupe", "Remporter un combat collectif avec tous les aventuriers encore debout.", false),
            title("Escouade à l'ancienne", "Défis de groupe", "Remporter un combat collectif uniquement avec des attaques simples et de la défense.", false),
            title("Le groupe compte aussi les invoqués", "Défis de groupe / invocations", "Gagner un combat où une invocation alliée a réellement participé aux dégâts.", false),
            title("Groupe sans réserve", "Défis de groupe", "Remporter un combat collectif sans aucun consommable utilisé par l'équipe.", false),
            title("Porte-marque de la guilde", "Défis de guilde", "Échanger assez de Marques de défi pour recevoir la reconnaissance officielle du panneau.", false),
            title("Le troisième avis n'était pas demandé", "Marchands / drôle", "Terminer la première longue suite commerciale de Bob et Maurice.", false),

            title("Tombeur de boss", "Boss", "Vaincre un boss officiel.", false),
            title("Briseur de chaînes célestes", "Boss", "Vaincre Fitoria.", false),
            title("Survivant du sang noir", "Boss", "Vaincre Zelef.", false),
            title("Fissure du dernier rempart", "Boss", "Vaincre Atlas.", false),
            title("Voleur de reine", "Boss", "Vaincre Grinka.", false),
            title("Couronne brisée", "Boss", "Vaincre l'Avatar d'Azelanos.", false),
            title("Écaille de tempête", "Boss", "Vaincre le Fragment de Thamarys.", false),
            title("Ami des forêts furieuses", "Boss", "Vaincre Mojo.", false),
            title("Renard du vrai reflet", "Boss", "Vaincre le Reflet d'Inakari.", false),
            title("Acquitté du silence", "Boss", "Vaincre le Jugement Silencieux.", false),
            title("Minute volée", "Boss", "Vaincre l'Horloge des Chuchotements.", false),
            title("Nom sous les os", "Boss", "Vaincre l'Enfant des Os Enfouis.", false),
            title("Survivant de la guerre", "Boss", "Vaincre l'Avatar de Boros.", false),
            title("Cœur non soumis", "Boss", "Vaincre l'Avatar d'Anastasia.", false),
            title("Justiciable debout", "Boss", "Vaincre l'Avatar de Lexior.", false),
            title("Éveillé du cauchemar", "Boss", "Vaincre le Fragment de Luna / Onyrae.", false),
            title("Main des quatre éléments", "Boss", "Vaincre le Fragment de Syvaranelya.", false),
            title("Humain hors du registre", "Boss", "Vaincre l'Écho d'Hitogami.", false),
            title("Chance retournée", "Boss", "Vaincre l'Écho de Sérendys.", false),
            title("Passe-seuil", "Boss", "Vaincre le Gardien du Seuil.", false),
            title("Sujet sans royaume", "Boss", "Vaincre le Roi Sans Salle.", false),
            title("Nom donné à l'inconnu", "Boss", "Vaincre la Bête qui n'avait pas de nom.", false),
            title("Entre création et ruine", "Boss", "Vaincre Asterion et Nihilon.", false),
            title("Écho d'univers", "Boss", "Vaincre l'Écho fragmenté d'Obérion.", false),
            title("Regard du créateur", "Boss", "Vaincre l'Avatar affaibli de FireFlight, considéré comme boss final actuel.", false),
            title("Respiration volée", "Boss", "Vaincre le Souffle sans Visage.", false),
            title("Clou retiré", "Boss", "Vaincre la Marionnette aux Mille Clous.", false),
            title("Destin écarté", "Boss", "Vaincre la Manifestation de Moiran.", false),
            title("Berger des âmes", "Boss", "Vaincre le Cerf des Âmes Égarées.", false),
            title("Briseur de horde", "Boss", "Vaincre Gorvald.", false),
            title("Sang royal refusé", "Boss", "Vaincre Serana.", false),
            title("Filet arraché", "Boss", "Vaincre Draiite.", false),
            title("Vérité sans miroir", "Boss", "Vaincre les Jumelles du Miroir Fendu.", false),
            title("Avant la dernière porte", "Boss", "Vaincre tous les boss disponibles sauf le boss final actuel.", false),
            title("Une invitation ?", "Boss", "Obtenir la preuve qu'il ne reste plus que le dernier boss actuel.", false, "Titre de seuil final : peut servir à ouvrir des dialogues, invitations ou avertissements de fin."),
            title("Celui qui a tout vaincu", "Boss", "Battre le boss final actuel après avoir vaincu les autres boss.", false),

            // Titres ajoutés lors de l’audit rétrospectif V3.51.40.
            // Les titres de parcours général restent visibles lorsqu’ils n’annoncent pas une découverte majeure.
            title("Bon pour accord", "Économie / guilde", "Obtenir son premier prêt de guilde.", true),
            title("La confiance se mérite", "Économie / guilde", "Atteindre un niveau très élevé de confiance financière auprès de la guilde.", true),
            title("Bon payeur", "Économie / guilde", "Rembourser plusieurs prêts intégralement sans retard.", true),
            title("Avant l'échéance", "Économie / guilde", "Solder intégralement un prêt avant sa date limite.", true),
            title("Jusqu'au dernier cuivre", "Économie / guilde", "Rembourser une dette importante malgré une bourse presque vide.", false),
            title("Dans le rouge", "Économie / guilde", "Approcher son plafond de découvert puis revenir à zéro légitimement.", true),
            title("Dette réglée", "Économie / guilde", "Sortir d'une situation avec prêt et découvert actifs en même temps.", true),
            title("On peut s'arranger", "Économie / guilde", "Négocier une prolongation avant échéance puis rembourser entièrement.", true),
            title("La parole vaut de l'or", "Économie / guilde", "Respecter plusieurs contrats financiers consécutifs.", true),
            title("Sous clé", "Économie / coffre", "Acheter et utiliser le coffre-fort personnel.", true),
            title("Capital confiance", "Économie / guilde", "Atteindre le plafond maximal de prêt sans défaut de paiement.", false),
            title("Toute ma fortune sur moi", "Économie / drôle", "Transporter une fortune importante sans la sécuriser dans le coffre-fort.", false, "Titre surtout roleplay : les marchands et voleurs ont de bonnes raisons de te regarder.", false),
            title("Chaque pièce compte", "Économie", "Avancer longtemps avec très peu d'argent sans dette ni triche.", false),

            title("Personne derrière", "Compagnons", "Ramener une recrue mise KO jusqu'aux soins au lieu de l'abandonner.", true),
            title("Ce n'était pas qu'un contrat", "Compagnons", "Terminer la quête personnelle d'une recrue engagée.", false),
            title("Vieille équipe", "Compagnons", "Conserver longtemps le même noyau de compagnons.", true),
            title("On te ramènera", "Compagnons", "Faire soigner ou récupérer plusieurs compagnons tombés au lieu de les remplacer.", true),
            title("La facture est réglée", "Compagnons / économie", "Rembourser intégralement une dette importante liée aux soins d'un compagnon.", false),
            title("À vos ordres", "Commandement", "Mener plusieurs combats avec une équipe sous son commandement.", true),
            title("Chef de terrain", "Commandement", "Réussir plusieurs rotations tactiques comme chef.", true),
            title("Tout le monde rentre", "Commandement / compagnons", "Gagner un combat difficile sans perte définitive de compagnon.", false),
            title("Je couvre tes arrières", "Compagnons", "Sauver plusieurs fois un compagnon qui aurait dû tomber.", false),
            title("Pas besoin de le répéter", "Commandement / loyauté", "Atteindre une obéissance et une loyauté très élevées avec un compagnon.", false),
            title("Tu avais raison", "Commandement", "Désobéir à un ordre puis être reconnu comme ayant évité une mauvaise décision.", false, "Titre contextuel : récompense un jugement réellement justifié, pas la désobéissance gratuite.", false),
            title("Mauvais ordre", "Commandement", "Survivre après avoir refusé un ordre objectivement catastrophique.", false, "Titre contextuel rare : dépend d'un ordre réellement mauvais et de ses conséquences.", false),
            title("Dernier rempart", "Commandement / survie", "Rester seul actif pendant que l'équipe est hors combat et tenir assez longtemps.", false),
            title("Relève assurée", "Commandement / réserve", "Gagner grâce à un membre entré depuis la réserve.", true),
            title("Le chef tombe, l'équipe reste", "Commandement / survie", "Gagner après le KO du chef de l'équipe.", false),
            title("Je prends la suite", "Commandement", "Assumer temporairement le commandement après la chute du chef.", false),

            title("Comme un seul homme", "Duo / relations", "Réussir plusieurs techniques duo.", true),
            title("Sans un mot", "Duo / relations", "Réussir une technique duo avec une maîtrise très élevée.", false),
            title("Je savais que tu serais là", "Duo / relations", "Être sauvé plusieurs fois par le même compagnon.", false),
            title("Jusqu'au bout", "Duo / relations", "Voir un compagnon rester à tes côtés malgré une situation très défavorable.", false),
            title("Confiance aveugle", "Duo / relations", "Atteindre une relation et une loyauté exceptionnelles.", false),
            title("Mieux à deux", "Duo / relations", "Battre une cible importante grâce à une technique combinée.", false),
            title("Parfaitement synchronisés", "Duo / relations", "Réussir une technique duo à une fiabilité proche du maximum.", false),

            title("Tout est une arme", "Combat tactique", "Exploiter plusieurs types de matériaux, pièges ou enduits tactiques distincts.", false),
            title("J'avais prévu le coup", "Combat tactique", "Interrompre plusieurs familles de techniques ennemies préparées.", false),
            title("Casseur de rythme", "Combat tactique", "Interrompre plusieurs types de charges, rituels ou attaques lourdes.", false),
            title("Maître de sa voie", "Combat / maîtrise", "Pousser une vraie technique jusqu'à sa maîtrise maximale.", true),
            title("Pas besoin de force brute", "Combat tactique", "Gagner un combat difficile surtout grâce au contrôle, aux ouvertures et à la préparation.", false),

            title("Pas encore.", "Mort / survie", "Réussir l'unique résistance spirituelle d'une première mort létale.", false),
            title("Trois fois non", "Mort / survie", "Obtenir les trois réussites spirituelles avant les trois échecs.", false),
            title("Deuxième souffle", "Mort / survie", "Revenir d'une situation létale grâce à un allié survivant.", false),
            title("Ils m'ont ramené", "Mort / survie", "Être sauvé après que l'équipe a continué le combat sans toi.", false),
            title("Le dernier témoin", "Mort / survie", "Être le seul survivant d'un combat majeur.", false),
            title("Revenu de loin", "Mort / survie", "Survivre à une résolution létale avec une faible probabilité de sauvetage.", false),
            title("Pas aujourd'hui", "Mort / survie", "Survivre légitimement à plusieurs situations où la mort définitive était réellement possible.", false),
            title("On me croyait mort", "Mort / survie", "Revenir après une disparition ou un KO prolongé puis poursuivre l'aventure.", false),
            title("Je leur dois la vie", "Mort / relations", "Être sauvé d'une issue létale grâce à un compagnon précis.", false),

            title("Je le sens...", "Mana / progression", "Éveiller son mana légitimement après une vraie quête dédiée.", true),
            title("Premier écho", "Mana / progression", "Atteindre la première étape réelle de maîtrise du mana.", true),
            title("Résonance", "Mana / progression", "Atteindre une maîtrise avancée du système Écho / Résonance.", false),
            title("À sec", "Mana / survie", "Gagner un combat après être tombé à zéro mana.", false),
            title("Plus rien dans les veines", "Mana / survie", "Survivre à un épuisement de mana sévère.", false),
            title("Pas né pour ça", "Progression / hybride", "Devenir compétent en mêlée avec un personnage initialement pur mage.", false),
            title("Finalement, peut-être", "Progression / hybride", "Devenir réellement compétent dans une discipline initialement faible.", false),
            title("Deux voies, un seul combattant", "Progression / hybride", "Construire un véritable style hybride plutôt que simplement changer d'équipement.", false),

            title("Je crois avoir compris...", "Langues", "Réussir une interaction importante avec une compréhension intermédiaire d'une langue étrangère.", true),
            title("Sans traducteur", "Langues", "Comprendre complètement une rencontre étrangère grâce à une langue apprise.", true),
            title("Les mots ouvrent des portes", "Langues", "Résoudre ou débloquer une situation grâce à une langue apprise.", true),
            title("Polyglotte", "Langues", "Atteindre un niveau conversationnel ou courant dans plusieurs langues étrangères.", true),
            title("Ça ressemblait à du gobelin", "Langues / drôle", "Comprendre pour la première fois une partie seulement d'un texte étranger.", false),

            title("De bouche à oreille", "Rumeurs / mémoire", "Voir un fait lié au personnage voyager réellement jusqu'à une autre ville.", false),
            title("On raconte que...", "Rumeurs / mémoire", "Devenir le sujet d'une rumeur locale crédible.", false),
            title("J'ai entendu autre chose", "Rumeurs / mémoire", "Découvrir deux versions contradictoires du même événement.", false),
            title("La vérité voyage lentement", "Rumeurs / mémoire", "Faire corriger progressivement une rumeur par des preuves crédibles.", false),
            title("Tout se sait", "Rumeurs / mémoire", "Voir une action importante devenir connue dans plusieurs villes sans omniscience artificielle.", false),

            title("Curieux de nature", "Biomes / exploration", "Déclencher des interactions propres à plusieurs biomes différents.", true),
            title("Rien n'est décoratif", "Biomes / exploration", "Interagir avec de nombreux éléments environnementaux uniques.", false),
            title("Là où personne ne regarde", "Biomes / exploration", "Découvrir un micro-événement particulièrement rare.", false),
            title("J'ai laissé des traces", "Biomes / exploration", "Accumuler des événements d'exploration réellement mémorisés.", false),
            title("Plus loin encore", "Biomes / exploration", "Découvrir de nombreux biomes avancés.", false),

            title("On se connaît, non ?", "Rivaux", "Recroiser pour la première fois un rival vivant déjà rencontré.", false),
            title("Cicatrices partagées", "Rivaux", "Retrouver un rival portant une marque issue d'un ancien affrontement.", false),
            title("Il revient encore...", "Rivaux", "Voir le même rival revenir plusieurs fois.", false),
            title("Cette fois, c'est fini", "Rivaux", "Éliminer définitivement un rival ayant survécu à plusieurs rencontres.", false),
            title("Maintenant je te connais", "Boss / rivaux", "Vaincre un adversaire adaptatif après plusieurs rencontres où il a appris de toi.", false),
            title("Tu m'avais oublié ?", "Boss / rivaux", "Revenir vaincre une cible qui t'avait auparavant mis KO.", false),
            title("J'avais dit qu'il tomberait", "Boss / rivaux", "Vaincre une cible majeure après plusieurs défaites face à elle.", false),
            title("Plus gros que prévu", "Boss / chasse", "Vaincre un boss significativement au-dessus de l'estimation initiale.", false),
            title("Mission accomplie, techniquement", "Boss / drôle", "Voir son équipe achever le boss après son propre KO, sans clear personnel.", false),
            title("À mon tour", "Boss / réserve", "Entrer depuis la réserve contre un boss et jouer un rôle décisif.", false),
            title("Chasseur de chasseurs", "Boss / chasse", "Éliminer un ennemi spécialisé dans la traque du joueur.", false),
            title("Une vieille affaire", "Rivaux", "Mettre fin à une rivalité persistante après une longue histoire commune.", false),

            title("Cette lame a une histoire", "Équipement / mémoire", "Accumuler plusieurs souvenirs sur le même exemplaire précis d'une arme.", false),
            title("Pas qu'un bout de métal", "Équipement / mémoire", "Voir un équipement recevoir un surnom émergent lié à son histoire.", false),
            title("Je ne la remplacerai pas", "Équipement / mémoire", "Conserver et utiliser le même équipement pendant une très longue période.", false),
            title("Lié à l'acier", "Équipement / mémoire", "Construire une vraie histoire persistante autour d'un objet lié.", false),
            title("C'est bien la mienne", "Équipement / mémoire", "Perdre puis récupérer exactement le même équipement grâce à son identité persistante.", false),
            title("Rends-moi ça.", "Équipement / mémoire", "Récupérer un bien réellement volé par Grinka ou par un rival voleur retrouvé plus tard.", false),
            title("Ça valait le coup ?", "Équipement / enchantement", "Perdre réellement un équipement lors d'un échec critique d'enchantement.", false),
            title("Pas cette fois", "Équipement / enchantement", "Voir un sceau anti-casse sauver un équipement qui aurait dû être détruit.", false),
            title("Trophée de guerre", "Équipement / JcJ", "Obtenir en JcJ dangereux l'équipement exact d'un adversaire.", false),
            title("Marché conclu", "Équipement / échange", "Effectuer un vrai échange transactionnel entre personnages.", true),

            // V3.57.01 — consolidation des systèmes apparus depuis la dernière grande passe titres.
            title("On a un QG !", "Clan / QG", "Achever la construction du premier QG de clan.", true),
            title("Ce n'est plus une cabane", "Clan / QG", "Agrandir le QG jusqu'au niveau 2.", true),
            title("Ça devient sérieux", "Clan / QG", "Atteindre le QG niveau 3 avec ses vrais prérequis.", false),
            title("Il reste une chambre ?", "Clan / QG", "Porter la capacité du QG à au moins cinq lits.", false),
            title("Le tableau travaille aussi", "Clan / QG", "Installer le tableau de quêtes du clan niveau 2.", true),
            title("La caisse du patron", "Clan / QG", "Retirer pour la première fois un vrai versement de la caisse de missions.", false),
            title("Une tournée pour le clan !", "Clan / QG", "Profiter pour la première fois du bar / de la salle commune du QG.", false),
            title("On avait dit petite fête", "Clan / QG", "Organiser une première fête réelle au QG.", false),
            title("Comme à la maison", "Clan / QG", "Installer le premier niveau de confort et décoration du QG.", false),
            title("Ça va forger.", "Clan / artisanat", "Construire l'atelier de forge niveau 1 du QG.", true),
            title("Forgeron maison", "Clan / artisanat", "Recruter le premier forgeron permanent du clan.", true),
            title("C'est en forgeant...", "Clan / artisanat", "Faire progresser le forgeron du clan jusqu'au niveau d'artisan 5 par de vraies commandes.", false),
            title("Chacun sa spécialité", "Clan / artisanat", "Faire choisir au forgeron du clan sa première spécialisation permanente.", false),
            title("Prix d'ami", "Clan / artisanat", "Payer une vraie réparation bénéficiant de la remise du forgeron du clan.", false),

            title("Enfin chez moi", "Foyer", "Obtenir son premier logement principal.", true),
            title("Le loyer, cette quête hebdomadaire", "Foyer", "Payer trois loyers réels de son logement principal.", false, "Trophée de foyer : valide le parcours locatif régulier.", true, "home_financing_route"),
            title("Plus de propriétaire", "Foyer", "Acheter définitivement son logement principal.", false, "Trophée de foyer : valide le parcours d'achat direct.", true, "home_financing_route"),
            title("Mon lit, mes règles", "Foyer", "Dormir au moins une fois dans son propre logement.", true),
            title("J'ai dit oui", "Foyer / mariage", "Valider un mariage réel après les prérequis prévus.", false, "Titre de relation : la mécanique complète de mariage doit être jouable avant qu'il ne devienne un prérequis ultime.", false),
            title("Une place pour deux", "Foyer / mariage", "Installer réellement son conjoint PNJ au foyer.", false, "Titre de foyer vivant : gardé hors complétion ultime tant que la route mariage complète n'est pas ouverte.", false),
            title("Jusqu'à ce que la sauvegarde nous sépare", "Foyer / mariage", "Valider un mariage avec un conjoint PNJ.", false, "Titre de mariage PNJ : il pourra compter pour l'ultime lorsque toute la route mariage/divorce sera honnêtement jouable.", false),
            title("Jusqu'à ce que le ping nous sépare", "Foyer / mariage / coop", "Valider un mariage joueur-joueur.", false, "Titre coopératif : volontairement hors complétion ultime car il dépend d'un autre joueur humain.", false),

            title("Dossier : retrouvée", "Histoire / Hestia", "Terminer réellement le sauvetage de la personne disparue et ramener Hestia.", false),
            title("Une colocataire de plus", "Histoire / Hestia", "Proposer à Hestia de vivre dans le logement du joueur.", false, "Titre de relation : hors complétion ultime tant qu'une mort définitive d'alliée peut couper cette route sans alternative équivalente.", false),
            title("Elle apprend... doucement", "Histoire / Hestia", "Faire participer Hestia à au moins cinq vrais entraînements ou combats.", false, "Titre de progression de compagne : non requis tant que la mort définitive peut interrompre ce parcours.", false),
            title("Un gant un peu trop attachant", "Histoire / Hestia", "Recevoir l'artefact d'âme lié à Hestia.", false, "Titre d'artefact : non requis tant que la route Hestia peut être interrompue définitivement.", false),
            title("Deux formes valent mieux qu'une", "Histoire / Hestia", "Débloquer puis choisir la seconde forme de l'artefact d'Hestia.", false, "Titre d'artefact avancé : non requis tant que la route Hestia peut être interrompue définitivement.", false),
            title("Elle ne m'a pas laissé mourir", "Histoire / Hestia", "Être réellement sauvé par le sacrifice d'Hestia.", false, "Titre secret de sacrifice : événement exceptionnel et potentiellement incompatible avec d'autres destins d'Hestia.", false),
            title("C'était ma première vraie amie", "Histoire / Hestia", "Construire avec Hestia une confiance réelle à travers plusieurs visites et moments vécus.", false, "Titre secret de relation : une trace émotionnelle, pas un simple seuil affiché. Non requis tant qu'une alternative de mémoire n'existe pas en cas de mort définitive.", false),

            title("Sur la piste", "Primes / traque", "Faire réellement progresser l'enquête d'une prime ciblée.", true),
            title("Viens sans faire d'histoire", "Primes / capture", "Obtenir la reddition d'une cible et la capturer vivante.", false),
            title("Il fallait vraiment en arriver là ?", "Primes / capture", "Capturer vivante une cible après confrontation.", false),
            title("Pas assez loin", "Primes / traque", "Capturer une cible après qu'elle a réellement changé de ville.", false),
            title("Tu peux courir...", "Primes / traque", "Voir une même cible accumuler au moins trois tentatives d'évasion avant résolution.", false),
            title("J'avais gardé la piste", "Primes / traque", "Exploiter avec succès une piste inter-ville persistante laissée par une cible.", false),

            title("Évidemment, ce n'était pas fini.", "Quêtes / suites", "Terminer sa première phase 2 obligatoire.", true),
            title("Puisqu'on y est...", "Quêtes / suites", "Accepter puis terminer une phase 2 facultative.", true),
            title("Facteur officiel", "Quêtes / inter-ville", "Terminer un premier contrat rémunéré de transmission d'informations inter-ville.", true),
            title("Ce n'est pas une lettre, ça.", "Quêtes / inter-ville", "Terminer un premier transport rémunéré de matériaux inter-ville.", true),
            title("Avec correspondance", "Quêtes / inter-ville", "Terminer un contrat inter-ville comportant plusieurs relais réels.", false),

            title("J'ai touché de l'herbe", "Ville / événements", "Participer activement à la fête des moissons.", false),
            title("On barricade d'abord", "Ville / événements", "Participer aux préparatifs d'une mobilisation contre un raid annoncé.", false),
            title("Le convoi est arrivé... à peu près", "Économie / convois", "Résoudre puis clôturer un premier incident commercial jouable.", false),
            title("Il manquait quelque chose au chargement", "Économie / convois", "Faire déboucher l'enquête d'un incident commercial sur une vraie prime séparée.", false),

            // V3.51.51 — stockage, encombrement, sacs et morphologies.
            // Ces titres décrivent des styles de jeu parfois incompatibles entre eux : aucun n'est requis pour la complétion ultime.
            title("Enfin de la place", "Économie / stockage", "Acheter son premier coffre municipal.", true, "Trophée logistique : marque l'accès au stockage municipal local.", true),
            title("On pousse les murs", "Économie / stockage", "Améliorer un coffre municipal pour la première fois.", true, "Trophée logistique : marque le premier agrandissement d'un coffre.", true),
            title("Chaque chose à sa place", "Économie / stockage", "Installer l'amélioration Place optimisée sur un coffre de niveau 2 ou plus.", true, "Trophée logistique : récompense l'optimisation physique du rangement.", true),
            title("Optimisation maximale", "Économie / stockage", "Cumuler Place optimisée et Rangement anticipé sur un coffre niveau 5.", false, "Trophée logistique : le coffre utilise exactement 25 % de place en moins qu'à rangement brut.", true),
            title("Plein à craquer", "Inventaire / encombrement", "Atteindre au moins 100 % de la capacité portée.", true, "Trophée d'encombrement, sans bonus direct.", false),
            title("Ça rentre encore.", "Inventaire / encombrement", "Atteindre au moins 200 % de la capacité portée.", false, "Trophée drôle : le personnage doit s'alléger avant de pouvoir repartir.", false),
            title("Mule de compétition", "Inventaire / encombrement", "Terminer une exploration avec plus de 150 % de charge.", false, "Trophée de transport extrême.", false),
            title("Je garde tout", "Inventaire / encombrement", "Revenir en ville presque immobilisé sans avoir abandonné son butin en chemin.", false, "Trophée de collection obstinée.", false),
            title("Grand ménage", "Inventaire / stockage", "Décharger d'un coup la grande majorité d'un inventaire très rempli.", false, "Trophée de rangement.", false),
            title("Ça respire enfin", "Inventaire / stockage", "Passer d'une charge supérieure à 150 % à moins de 50 % grâce à une vente ou un stockage réel.", false, "Trophée de rangement radical.", false),
            title("Pas un espace de perdu", "Économie / stockage", "Remplir réellement un coffre municipal à 100 % de sa capacité effective.", false, "Trophée de stockage compact.", false),
            title("Conservateur", "Économie / stockage", "Remplir à 100 % un coffre municipal de niveau 5.", false, "Trophée prestigieux de collection et de conservation.", false),
            title("Réseau de stockage", "Économie / stockage", "Posséder des coffres municipaux dans au moins trois villes différentes.", false, "Trophée logistique multi-ville.", true),
            title("Empire logistique", "Économie / stockage", "Posséder des coffres municipaux dans au moins cinq villes différentes.", false, "Trophée logistique avancé.", false),
            title("Partout chez moi", "Économie / stockage", "Posséder un coffre dans un grand nombre de villes principales.", false, "Trophée de réseau de stockage étendu.", false),
            title("Collectionneur itinérant", "Économie / stockage", "Posséder plusieurs coffres municipaux de niveau 5 dans des villes différentes.", false, "Trophée de collection multi-ville.", false),
            title("Armurier malgré moi", "Équipement / collection", "Stocker au moins 100 armes différentes ou exemplaires conservés dans ses coffres.", false, "Trophée de collection d'armes.", false),
            title("Une pour chaque occasion", "Équipement / collection", "Stocker au moins 50 armures dans ses coffres.", false, "Trophée de collection d'armures.", false),
            title("Ça peut toujours servir", "Bestiaire / matériaux", "Accumuler une très grande réserve de matériaux dans ses coffres.", false, "Trophée de collection de matériaux.", false),
            title("Réserve stratégique", "Bestiaire / matériaux", "Stocker une grande diversité de familles de matériaux.", false, "Trophée de préparation matérielle.", false),
            title("Sous le matelas", "Économie / stockage", "Stocker une très grosse fortune en monnaie physique dans un coffre.", false, "Trophée futur de monnaie physique stockée ; le coffre doit réellement contenir les pièces.", false),
            title("Je préfère le tangible", "Économie / monnaie", "Conserver une très grande fortune sous forme de pièces physiques plutôt que de soldes abstraits.", false, "Trophée de monnaie physique.", false),
            title("Ça pèse moins comme ça", "Économie / monnaie", "Réduire fortement le nombre de pièces physiques transportées par un change vers de grosses dénominations.", false, "Trophée de change et de logistique monétaire.", false),
            title("Prêt pour le long voyage", "Inventaire / sacs", "Acheter le sac à dos de capacité maximale actuelle.", true, "Trophée de progression du sac.", true),
            title("Même ça, j'ai rempli", "Inventaire / sacs", "Atteindre 100 % de capacité avec le plus grand sac disponible.", false, "Trophée d'encombrement avancé.", false),
            title("Collection de sacs", "Inventaire / sacs", "Acheter successivement tous les paliers de sacs disponibles.", false, "Trophée de progression logistique.", false),
            title("Voyageur organisé", "Biomes / exploration", "Réaliser une exploration en restant sous 50 % d'encombrement malgré les trouvailles.", false, "Trophée de préparation légère.", true),
            title("Préparation impeccable", "Biomes / exploration", "Enchaîner plusieurs explorations sans jamais dépasser 85 % de capacité.", false, "Trophée de discipline logistique.", true),
            title("Minimaliste", "Biomes / exploration", "Partir en exploration avec moins de 10 % de la capacité d'inventaire utilisée.", true, "Trophée de départ volontairement léger.", false),
            title("L'essentiel seulement", "Biomes / exploration", "Partir sous 10 % et terminer la sortie sans dépasser 50 % de charge.", false, "Trophée de minimalisme tenu pendant toute une sortie.", false),
            title("Je voyage léger", "Biomes / exploration", "Enchaîner plusieurs sorties en restant sous 50 % de charge.", false, "Trophée de constance légère.", false),
            title("Un corps façonné", "Morphologie / progression", "Achever volontairement une transformation durable de morphologie par un parcours long et cohérent.", false, "Trophée de transformation corporelle volontaire.", false),
            title("Plus solide qu'avant", "Morphologie / progression", "Passer volontairement d'une morphologie Fine à Standard.", false, "Trophée de transformation vers une carrure plus solide.", false),
            title("Taillé pour porter", "Morphologie / progression", "Passer volontairement d'une morphologie Standard à Robuste.", false, "Trophée de transformation robuste.", false),
            title("Plus léger qu'avant", "Morphologie / progression", "Passer volontairement de Robuste à Standard.", false, "Trophée de transformation vers une carrure plus légère.", false),
            title("Affûté", "Morphologie / progression", "Passer volontairement de Standard à Fine.", false, "Trophée de transformation fine.", false),
            title("Silhouette travaillée", "Morphologie / progression", "Atteindre volontairement une morphologie Fine après un entraînement et une alimentation suivis.", false, "Trophée de transformation longue et volontaire.", false),
            title("Plume au vent", "Morphologie / mobilité", "Conserver une morphologie Fine et démontrer durablement une excellente mobilité.", false, "Trophée de mobilité légère.", false),
            title("Affûté comme une lame", "Morphologie / mobilité", "Devenir volontairement Fin puis atteindre un haut niveau de mobilité en situation réelle.", false, "Trophée de mobilité travaillée.", false),
            title("Ça flotte presque", "Morphologie / inventaire", "Être naturellement de petit gabarit, de morphologie Fine et voyager sous 25 % de charge.", false, "Trophée de légèreté extrême.", false),
            title("Bête de somme", "Morphologie / inventaire", "Combiner une morphologie Robuste avec le plus grand sac disponible.", false, "Trophée de capacité de portage.", false),
            title("Tout sur le dos", "Morphologie / inventaire", "Être Robuste et porter plus de 150 % de capacité sans atteindre 200 %.", false, "Trophée de portage extrême.", false),
            title("Déménageur", "Inventaire / équipement", "Transporter une très grosse quantité d'équipement lourd en une seule sortie sans atteindre 200 %.", false, "Trophée de logistique lourde.", false),
            title("L'art du minimum", "Morphologie / exploration", "Avec une morphologie Fine, enchaîner des sorties avec une charge très faible.", false, "Trophée de minimalisme durable.", false),
            title("Il m'a rendu service ?", "Drôle / rivaux", "Se faire voler par un fuyard alors qu'on était déjà extrêmement surchargé.", false, "Trophée ironique : le vol a techniquement allégé le sac.", false),

            title("Ma parole me lie", "Serments", "Prononcer son premier vrai serment.", true),
            title("Parole tenue", "Serments", "Respecter longtemps un serment alors que le rompre aurait été avantageux.", false),
            title("Parjure", "Serments", "Rompre volontairement un serment.", false, "Trace sociale négative : certains personnages pourront réagir à un serment volontairement brisé.", false),
            title("Deux serments, un choix", "Serments", "Être réellement forcé de sacrifier un serment pour en respecter un autre.", false, "Titre de dilemme : volontairement non requis pour la complétion car les serments peuvent être exclusifs.", false),

            title("Enfant du pays", "Ville / réputation", "Atteindre une réputation locale exceptionnelle dans une ville.", true),
            title("Persona non grata", "Ville / réputation", "Subir un vrai refus de service à cause d'une réputation locale très mauvaise.", false, "Trace négative de réputation : non requise pour la complétion.", false),
            title("Racheter ses erreurs", "Ville / réputation", "Revenir d'une réputation très négative par des réparations légitimes.", false),
            title("Deux villes, deux visages", "Ville / réputation", "Être très apprécié dans une ville et franchement mal vu dans une autre.", false),
            title("Tout le monde me connaît", "Monde / réputation", "Atteindre une très haute réputation générale ou multi-locale.", false),
            title("Pas partout en bien", "Monde / réputation", "Être célèbre avec des réputations très différentes selon les groupes et les villes.", false),
            title("Une histoire à raconter", "Monde / mémoire", "Accumuler de nombreux événements historiques uniques sur le même personnage.", true),
            title("On parle de toi", "Monde / rumeurs", "Devenir le sujet de plusieurs rumeurs indépendantes.", false),
            title("Je connais quelqu'un", "Monde / relations", "Disposer de contacts crédibles dans plusieurs organisations.", false),
            title("Aucun camp", "Monde / factions", "Rester indépendant malgré plusieurs propositions sérieuses de recrutement.", false, "Titre de parcours alternatif : non requis pour la complétion.", false),
            title("Plusieurs vies", "Monde / progression", "Traverser de nombreux systèmes majeurs sur le même personnage.", false),

            title("Le prix de la puissance", "Magie / matériaux", "Sacrifier volontairement un matériau exceptionnel dans une vraie canalisation.", false),
            title("À la bonne qualité", "Magie / matériaux", "Réussir une recette avancée avec des qualités de matériaux choisies précisément.", true),
            title("Ça devait marcher...", "Magie / drôle", "Perdre légitimement un support lors d'un échec de stabilité.", false),
            title("Le bâton est mort, pas moi", "Magie / catalyseurs", "Réussir une incantation de secours avec un catalyseur brisé.", false),
            title("Sans catalyseur", "Magie / maîtrise", "Réussir plusieurs incantations pures difficiles sans catalyseur.", false),
            title("Je l'ai enfin compris", "Magie / grimoires", "Étudier jusqu'au bout un grimoire exigeant langue, niveau et temps.", false),
            title("Trois voies, une seule magie", "Magie / maîtrise", "Expérimenter légitimement les trois approches magiques accessibles au personnage.", false),

            title("Sous contrat", "Emploi / équipes", "Signer son premier contrat avec une équipe externe.", true),
            title("Employé modèle", "Emploi / équipes", "Réussir plusieurs missions employeur sans avertissement disciplinaire.", true),
            title("Mise à pied", "Emploi / équipes", "Être réellement placé sur le banc pour raisons disciplinaires.", false, "Trace disciplinaire négative : non requise pour la complétion.", false),
            title("Vous êtes viré.", "Emploi / drôle", "Se faire réellement licencier d'une organisation.", false, "Titre négatif/humoristique : non requis pour la complétion.", false),
            title("Sans rancune", "Emploi / équipes", "Terminer proprement plusieurs contrats auprès d'organisations différentes.", false),

            title("La marque n'a pas suffi", "FireFlight", "Survivre jusqu'au bout à une marque mortelle de FireFlight.", false),
            title("Toujours debout", "FireFlight", "Survivre à une phase où FireFlight impose réellement des règles mortelles.", false),
            title("Tout le monde respire", "FireFlight", "Faire traverser à tout le groupe une marque collective sans mort définitive.", false),

            title("Canal interdit", "REAPERS-13", "Utiliser légitimement le Protocol 13 après avoir obtenu une connaissance crédible des Reapers.", false, "Titre secret lié à un canal classifié. Son existence reste cachée par défaut.", false),
            title("Signal reçu", "REAPERS-13", "Recevoir une vraie réponse à une balise Protocol 13.", false, "Titre secret Reaper : non requis pour la complétion générale.", false),
            title("Sous observation", "REAPERS-13", "Attirer officiellement l'attention des Reapers sans être encore recruté.", false, "Titre secret Reaper : non requis pour la complétion générale.", false),
            title("Ils t'ont choisi", "REAPERS-13", "Être sélectionné officiellement par les Reapers.", false, "Titre secret Reaper : non requis pour la complétion générale.", false),
            title("La treizième ligne", "REAPERS-13", "Intégrer officiellement la 13th-Line.", false, "Grade/faction Reaper : non requis pour la complétion générale.", false),
            title("Echo dans l'ombre", "REAPERS-13", "Être accepté dans l'Echo Unit.", false, "Grade/faction Reaper : non requis pour la complétion générale.", false),
            title("Operational-Reaper", "REAPERS-13", "Obtenir officiellement le grade Operational Reaper.", false, "Grade officiel Reaper, jamais accordé par simple puissance brute.", false),
            title("Reaper-Warden", "REAPERS-13", "Obtenir officiellement le grade Reapers Warden.", false, "Grade officiel extrêmement élevé, non requis pour la complétion générale.", false),
            title("Black Flag", "REAPERS-13", "Intégrer l'unité principale du Reaper-13 si elle conserve ce nom officiel.", false, "Titre d'unité classifié et non requis pour la complétion générale.", false),
            title("La fuite est terminée", "REAPERS-13", "Capturer une cible majeure après une longue traque Reaper.", false, "", false),
            title("Pas pour la gloire", "REAPERS-13", "Terminer plusieurs opérations Reaper en privilégiant l'objectif à la récompense personnelle.", false, "", false),
            title("Observer avant d'agir", "REAPERS-13", "Réussir une mission dangereuse après une vraie phase de renseignement.", false, "", false),
            title("Aucune erreur", "REAPERS-13", "Terminer une opération Reaper difficile sans perte, fuite de cible ni victime collatérale.", false, "", false),
            title("Cible prioritaire", "REAPERS-13 / secret", "Devenir une cible prioritaire du clan après un acte exceptionnellement hostile envers sa hiérarchie.", false, "Titre extrêmement secret ; il ne remplace jamais le grade Reaper-13.", false),

            title("Luck is a skill", "Chance / secret", "Prouver légitimement, sur plusieurs situations réellement improbables, que la chance n'était peut-être pas qu'un accident.", false),
            title("Je savais que ça marcherait", "Chance / secret", "Réussir une action significative avec une probabilité réellement très faible.", false),
            title("C'était prévu.", "Chance / secret", "Accumuler plusieurs événements favorables très improbables au cours d'une même aventure.", false),
            title("Pourquoi ça marche ?", "Système / secret", "Déclencher légitimement une combinaison très improbable de plusieurs systèmes.", false),
            title("Rien à signaler", "Système / intégrité", "Atteindre une très longue progression sans jamais altérer le personnage.", false),
            title("Pur jusqu'au bout", "Système / intégrité", "Atteindre une étape majeure de fin de progression sans aucune triche altérante.", false),

            title("Compagnon de revanche", "Coop", "Participer à une victoire de boss qui libère une trace d'un allié.", false),
            title("Partage de prime propre", "Coop", "Recevoir une récompense de groupe avec vraie participation.", false),
            title("Dernier debout du groupe", "Coop", "Survivre à une victoire de groupe quand le combat a vraiment coûté cher.", false),

            title("Fin de chapitre", "Histoire", "Terminer le mode histoire principal lorsqu'il sera branché.", false, "", false),
            title("Et ce n'était que le début...", "Histoire", "Terminer le mode histoire et révéler que la suite commence seulement.", false, "", false),
            title("La fin ???", "Complétion", "Atteindre la vraie conclusion globale du jeu.", false, "Titre de conclusion : volontairement exclu du prérequis du titre ultime.", false),
            title("Complétionniste de l'impossible", "Complétion", "Posséder tous les titres requis d'une aventure légitime sauf lui-même et La fin ???.", false, "Titre ultime (1 aventure) : preuve que le personnage a accompli tous les grands systèmes du registre.", false),
            title("Légende absolue du registre", "Complétion / compte", "Réunir sur un même compte (multi-runs, toutes races, classes et parcours) l'intégralité des titres légitimes du catalogue, hors triche et La fin ???.", false, "Ultime de l'Ultime (trophée de compte multi-runs) : preuve absolue que le compte a exploré, survécu, raté et conquis absolument tout Dinotofu.", false),

            title("J'ai glissé chef", "Drôle", "Tomber ou mourir d'une façon assez ridicule pour que le registre ait honte.", false),
            title("Promis c'était calculé", "Drôle", "Survivre à une situation qui ressemble beaucoup trop à une erreur.", false),
            title("Le plan était de survivre", "Drôle", "Gagner ou revenir d'un combat alors que le plan stratégique était flou.", false),
            title("Pas payé assez cher pour ça", "Drôle", "Accepter ou terminer une mission dont la récompense semblait trop petite pour le chaos.", false),
            title("Désolé la guilde", "Drôle", "Accumuler assez d'échecs, de dégâts ou d'anomalies pour embarrasser le comptoir.", false),
            title("Potion avant réflexion", "Drôle", "Abuser des consommables ou survivre grâce à une potion prise au dernier moment.", false),
            title("Inventaire trop lourd", "Drôle", "Accumuler assez d'objets ou matériaux pour que le sac devienne une menace.", false),
            title("Presque héroïque", "Drôle", "Faire quelque chose d'utile, mais pas assez propre pour que la guilde appelle ça héroïque.", false),

            // V3.68.00 : 96 nouveaux titres (Villes & artisans, Serments, Mort racontée, D&D 2014,
            // 18 maîtrises organiques, QG paliers 1-5, Foyer/Romance 120+, Réseau d'aventuriers,
            // Traits Origins 26 races, Système & clins d'œil dev).

            // 1. Artisans locaux & 10 villes
            title("Client exigeant", "Artisanat / villes", "Commander une pièce d'artisanat dans un atelier de ville reconnu.", true, "Petit clin d'œil des forgerons et artisans sur ton œil de connaisseur."),
            title("Pèlerin des comptoirs", "Artisanat / villes", "Utiliser un service d'artisanat ou d'atelier dans 5 villes différentes.", true, "Les artisans locaux te saluent comme un habitué des routes."),
            title("Ça passe ou ça casse (c'est passé)", "Artisanat / enchantement", "Réussir un enchantement risqué dans une ville à fort aléa sans casser l'objet.", false, "Les enchanteurs mentionnent ton sang-froid autour du brasero."),
            title("Oups, le marteau a glissé", "Artisanat / drôle", "Subir un incident ou une casse lors d'un enchantement risqué.", false, "Aucun bonus ; l'enchanteur évite de te regarder dans les yeux.", false),
            title("Connaisseur des terroirs", "Villes / économie", "Acheter ou exploiter les spécialités locales de 6 villes distinctes.", true, "Petites remarques des marchands sur ta connaissance des circuits régionaux."),
            title("Mieux vaut payer le vrai pro", "Artisanat / drôle", "Faire réparer chez un maître forgeron un équipement abîmé après un service cheap.", false, "Humour de comptoir chez les forgerons de Rocheveille et Karak-Sous-Pierre.", false),
            title("Citoyen des dix bannières", "Villes / exploration", "Visiter les 10 villes et royaumes du monde dans une même aventure.", true, "Reconnaissance globale dans les auberges et relais."),
            title("Pas là pour les cartes postales", "Villes / drôle", "Visiter 5 villes tout en transportant un arsenal d'armes et d'armures.", false, "Les gardes aux portes font un double-check amusant.", false),

            // 2. Serments d'église approfondis
            title("Parole gravée", "Serments", "Prononcer et honorer durablement un premier serment d'église.", true, "Respect discret des sanctuaires locaux."),
            title("Porteur de trois vœux", "Serments", "Maintenir simultanément 3 serments compatibles actifs.", true, "Les clercs saluent la cohérence de ta discipline."),
            title("J'ai lu les petites lignes", "Serments / drôle", "Tenter de combiner deux serments incompatibles et recevoir le rappel du sanctuaire.", false, "Les prêtres se méfient de ton talent pour lire entre les lignes.", false),
            title("Parole en carton", "Serments / drôle", "Rompre volontairement un serment d'église et en assumer la conséquence.", false, "Marque narrative dans les registres paroissiaux.", false),
            title("Retour à la case prière", "Serments", "Purger une pénitence ou un aveu public après rupture de serment.", false, "L'église reconnaît ton retour dans les rangs sans rancune excessive.", false),
            title("Encre indélébile", "Serments", "Subir une rupture de serment de famille Tribut de témoin.", false, "Les archivistes religieux baissent la voix à ton passage.", false),
            title("Équilibre sur le fil", "Serments", "Tenir deux serments en tension spirituelle sans en rompre aucun pendant 15 jours.", true, "Admiration discrète des ordres monastiques."),
            title("Ciel ouvert, tête en l'air", "Serments / combat", "Toucher un ennemi volant au corps-à-corps grâce au serment du Ciel ouvert.", false, "Les bardes se demandent comment tu as sauté aussi haut.", false),
            title("Pas très catholique tout ça", "Serments / drôle", "Rompre 2 serments différents au cours d'une même vie.", false, "Les cierges semblent vaciller quand tu entres dans un sanctuaire.", false),

            // 3. Mort racontée, cicatrices, héritage & Veille
            title("Marqué par le terrain", "Survie / cicatrices", "Recevoir une cicatrice ou un traumatisme durable après un vrai combat critique.", true, "Les vétérans reconnaissent que tu n'as pas appris dans les livres."),
            title("Thérapeutiquement validé", "Survie / église", "Achever un suivi complet d'apaisement d'un traumatisme à l'église.", true, "Dialogue apaisé auprès des soigneurs et clercs."),
            title("Pas aujourd'hui la faucheuse", "Survie / Veille", "Mériter la Bénédiction de survie léthale par la voie narrative de la Veille.", true, "Prestige rare auprès des sanctuaires et compagnons."),
            title("Passage de flambeau", "Héritage / mort", "Recueillir l'héritage d'un ancien personnage tombé en Mortel ou Léthal.", false, "Les habitants de la ville se souviennent du nom gravé sur la stèle.", false),
            title("L'au-delà était complet", "Survie / anomalie", "Survivre à une mort définitive grâce à une anomalie de survie léthale.", false, "Les gens te regardent avec un mélange de respect et de malaise.", false),
            title("C'est technique, c'est dans la famille", "Héritage / drôle", "Récupérer un équipement sur la stèle d'un précédent héros du même compte.", false, "Commentaire sarcastique du registre des morts.", false),
            title("Belle mort, zéro regret (presque)", "Héritage / mort", "Entrer au Registre des morts après avoir dépassé le niveau 30 en Mortel/Léthal.", false, "Trophée de compte conservé pour les héritiers futurs.", false),
            title("Collectionneur de pansements", "Survie / drôle", "Cumuler 3 cicatrices ou traumatismes actifs sans mourir.", false, "Les infirmiers te proposent une carte de fidélité.", false),
            title("Mémoire des anciens", "Héritage / ville", "Écouter une rumeur locale liée à une stèle ou consulter les archives des morts.", false, "Petit respect des archivistes de ville."),

            // 4. Système D&D 2014, attributs, CA, cross-training & boss
            title("Enfant du d20", "Progression / D&D", "Compléter son tirage initial 4d6 et dépenser ses premiers points d'attributs D&D.", true, "Clin d'œil rôliste dans les menus d'attributs."),
            title("Touche-moi si tu peux", "Combat / D&D", "Atteindre au moins 22 de Classe d'Armure (CA) effective.", true, "Les ennemis ordinaires hésitent visiblement devant ta garde."),
            title("Boîte de conserve essoufflée", "Équipement / drôle", "Porter une armure lourde sans remplir son prérequis FOR/CON (malus DEX actif).", false, "Bruit de ferraille mentionné avec humour dans le journal.", false),
            title("L'impossible était en promotion", "Combat / chance", "Toucher un ennemi quasi intouchable grâce à une réussite critique naturelle.", false, "Commentaire ahuri du narrateur de combat.", false),
            title("Fuite stratégique, ça se respecte", "Combat / tactique", "Recevoir un avertissement d'écart de CA > 5 et choisir la fuite plutôt que le suicide.", false, "La guilde applaudit ton instinct de survie.", false),
            title("Deux contre un, c'est mathématique", "Combat / tactique", "Profiter de l'Avantage de prise en tenaille avec tes alliés 10 fois en combat.", true, "Petits compliments tactiques de tes recrues."),
            title("Baratin de comptoir", "Économie / D&D", "Obtenir un vrai rabais boutique grâce au Charisme ou au Flair de comptoir.", true, "Les marchands vérifient deux fois leurs étiquettes."),
            title("Qui a dit qu'un guerrier ne savait pas lire ?", "Progression / entraînement", "Éveiller son mana en tant que classe non-magique ou finir l'entraînement mêlée en mage pur.", true, "Reconnu comme profil polyvalent à l'académie et au stand."),
            title("Double vocation", "Progression / classes", "Atteindre le niveau 50 et débloquer sa première classe bonus.", true, "Respect marqué des maîtres de classe."),
            title("Triple destinée", "Progression / classes", "Atteindre le niveau 100 et recevoir la classe bonus choisie par le monde.", true, "Renommée exceptionnelle dans toutes les guildes."),
            title("Le boss prend des notes", "Boss / tactique", "Vaincre un boss après qu'il s'est adapté en direct à ta tactique principale.", false, "Les chasseurs de boss saluent ta capacité d'improvisation."),
            title("L'avertissement était juste décoratif", "Boss / drôle", "Affronter un boss malgré l'avertissement de prévention pré-combat et gagner quand même.", false, "Bravo nerveux de la guilde.", false),
            title("Corde tendue à bloc", "Combat / archerie", "Utiliser la posture d'arc Tir tendu (FOR/DEX) et réussir un coup décisif.", false, "Les archers remarquent la puissance inhabituelle de tes flèches."),

            // 5. Les 18 maîtrises organiques passives & rang 5
            title("Mémoire musculaire", "Maîtrises organiques", "Faire progresser n'importe quelle maîtrise organique par la pratique au rang 2.", true, "Confirme que la pratique paie même sans stats parfaites."),
            title("Couteau suisse vivant", "Maîtrises organiques", "Atteindre au moins le rang 2 dans 6 maîtrises organiques différentes.", true, "Les formateurs du QG citent ton parcours en exemple."),
            title("Maître du geste pur", "Maîtrises organiques", "Atteindre le rang 5 (effet signature) sur au moins une maîtrise organique.", true, "Reconnu comme spécialiste absolu de cette action."),
            title("Pas besoin de cerveau quand on a l'habitude", "Maîtrises / drôle", "Atteindre le rang 4+ en Œil du détail ou Flair de comptoir avec une stat de base <= 9.", false, "Preuve vivante qu'un passif travaillé compense une stat catastrophique.", false),
            title("Danseur entre les lames", "Maîtrises organiques", "Atteindre le rang 5 en Esquive acrobatique.", false, "Les ennemis jurent qu'ils t'avaient pourtant touché.", true, "mastery_rank5_branch"),
            title("Contre-Uno en acier", "Maîtrises organiques", "Atteindre le rang 5 en Parade réflexe.", false, "Les duellistes respectent ta garde défensive.", true, "mastery_rank5_branch"),
            title("Dans le mille les yeux fermés", "Maîtrises organiques", "Atteindre le rang 5 en Tir instinctif.", false, "Renommée immédiate sur les stands de tir.", true, "mastery_rank5_branch"),
            title("Ambulancier de donjon", "Maîtrises organiques", "Atteindre le rang 5 en Premiers secours de terrain.", false, "Les apothicaires admirent ton dosage.", true, "mastery_rank5_branch"),
            title("Premier servi, premier frappé", "Maîtrises organiques", "Atteindre le rang 5 en Jeu de jambes.", false, "Tu donnes presque toujours le tempo du combat.", true, "mastery_rank5_branch"),
            title("Pas besoin de bougie", "Maîtrises organiques", "Atteindre le rang 5 en Instinct nocturne.", false, "La nuit ne te fait plus peur même sans vision nocturne innée.", true, "mastery_rank5_branch"),
            title("Coupeur de fil rouge", "Maîtrises organiques", "Atteindre le rang 5 en Sixième sens des pièges.", false, "Les pièges d'exploration perdent leur effet de surprise.", true, "mastery_rank5_branch"),
            title("L'arme dure plus longtemps que les ennemis", "Maîtrises organiques", "Atteindre le rang 5 en Œil d'artisan.", false, "Les forgerons s'étonnent de la longévité de ton équipement.", true, "mastery_rank5_branch"),
            title("Jamais bredouille", "Maîtrises organiques", "Atteindre le rang 5 en Cueillette & pistage.", false, "Les herboristes t'achètent toujours tes récoltes avec le sourire.", true, "mastery_rank5_branch"),
            title("Encyclopédie vivante du terrain", "Maîtrises organiques", "Atteindre le rang 5 dans au moins 5 maîtrises organiques différentes.", false, "Respect absolu des maîtres d'armes et d'académie.", true),

            // 6. QG de clan paliers 1 -> 5, alchimiste & convois
            title("Le château fort de la famille", "Guilde / clan", "Amener son QG de clan jusqu'au palier maximum (niveau 5).", true, "Prestige majeur auprès de toutes les guildes du continent."),
            title("Cuvée maison du QG", "Guilde / clan", "Recruter l'Alchimiste du QG et préparer des potions à l'atelier du clan.", true, "Le QG sent bon les herbes et les élixirs fraîchement distillés."),
            title("L'enclume et l'apprenti", "Guilde / clan", "Améliorer la Forge II du QG et engager un apprenti en mentorat.", true, "Fierté des artisans du QG."),
            title("Tournée générale, ambiance garantie !", "Guilde / clan", "Personnaliser le Bar II du QG avec un thème et organiser une fête de QG.", true, "Moral des recrues et blagues de taverne au QG."),
            title("Bannière des expéditions", "Guilde / clan", "Choisir la spécialisation globale de clan orientée Exploration/Convois.", true, "Les éclaireurs locaux reconnaissent la vocation de ton clan.", true, "clan_spec_choice"),
            title("Bannière de l'enclume", "Guilde / clan", "Choisir la spécialisation globale de clan orientée Artisanat/Forge.", true, "Les forgerons citent la qualité de ton QG.", true, "clan_spec_choice"),
            title("Bannière de la lame", "Guilde / clan", "Choisir la spécialisation globale de clan orientée Combat/Entraînement.", true, "Les aventuriers redoutent la discipline de ton escouade.", true, "clan_spec_choice"),
            title("Bannière du savoir", "Guilde / clan", "Choisir la spécialisation globale de clan orientée Arcane/Bibliothèque.", true, "Les érudit(e)s respectent la bibliothèque de ton bastion.", true, "clan_spec_choice"),
            title("Livraison express", "Guilde / clan", "Réussir 5 convois inter-villes depuis le Dépôt logistique du QG.", true, "Les négociants de route te saluent au passage."),
            title("Il ne restera qu'un QG dans ce quartier", "Guilde / clan", "Résoudre une rivalité de clan télégraphée sans perdre l'honneur du bastion.", false, "Les clans concurrents prennent leurs distances."),
            title("Tout équipé, clé en main", "Guilde / clan", "Construire Infirmerie, Bibliothèque arcanique, Salle d'entraînement et Dépôt logistique au QG.", true, "Ton QG est cité comme modèle par la guilde."),

            // 7. Foyer, romance 120+/infinie, règles raciales & divorce
            title("Habitué des places publiques", "Foyer / social", "Rencontrer au moins 5 nouveaux visages procéduraux en ville.", true, "Tu te fais facilement des connaissances dans toutes les villes."),
            title("Un anneau pour les unir", "Foyer / mariage", "Terminer la quête artisanale de la Bague de Lien et célébrer le mariage.", true, "Les voisins félicitaient encore la cérémonie des semaines plus tard."),
            title("Avec l'aval du clocher", "Foyer / mariage", "Faire bénir la Bague de Lien avant de présenter sa demande.", false, "Douce remarque du sanctuaire sur votre union.", false),
            title("À table !", "Foyer / vie quotidienne", "Partager 10 repas maison avec ton conjoint et récupérer les revenus du coffre domestique.", true, "Sourire complice à chaque retour à la maison."),
            title("Clé sous le paillasson", "Foyer / cohabitation", "Accueillir ton allié le plus proche en cohabitation bornée dans ta maison principale.", true, "Le foyer semble plus vivant sans jamais virer à l'auberge espagnole."),
            title("Juste amis... vraiment", "Foyer / drôle", "Découvrir qu'un PNJ n'est pas romantiquement compatible (orientation) et rester en bons termes.", false, "Aucun bonus ; tu prends le râteau avec classe.", false),
            title("Les vieux préjugés ont la vie dure", "Social / monde", "Essuyer un refus romantique ou d'équipe fondé sur la race ou les préjugés d'un PNJ.", false, "Rappel que ce monde n'est pas un conte de fées naïf.", false),
            title("Retour sur le marché", "Foyer / drôle", "Prononcer volontairement un divorce / séparation depuis le foyer.", false, "Trace gravée dans l'historique ; les commères de la ville jasent un peu.", false),
            title("Jamais deux sans... deux", "Foyer / drôle", "Se remarier après une séparation antérieure.", false, "L'artisan de la Bague de Lien te reconnaît avec un sourire discret.", false),
            title("Tête de mule", "Social / drôle", "Se faire aborder par un PNJ têtu alors que Recherche de couple ou Statut équipe est sur OFF.", false, "Les 10 % les plus têtus du continent n'écoutent jamais les panneaux.", false),
            title("L'amour au coin de la rue", "Foyer / mariage", "Épouser un PNJ rencontré procéduralement en ville (hors les 10 figures signatures).", false, "Preuve que les plus belles histoires naissent parfois par hasard.", false),
            title("On a la bague, manque les murs", "Foyer / drôle", "Forger la Bague de Lien avant d'avoir acheté une maison principale.", false, "L'agent immobilier sourit en te voyant arriver pressé.", false),
            title("Union au-delà des lignées", "Foyer / mariage", "Épouser un PNJ d'une race différente de la tienne.", false, "Les deux communautés observent votre couple avec curiosité.", false),

            // 8. Réseau d'aventuriers 120+/infini & critères d'équipe
            title("Recruteur de terrain", "Guilde / équipe", "Retenir 3 aventuriers via le Réseau d'aventuriers locaux (120+ & infini).", true, "Les taverniers te présentent plus vite les profils sérieux."),
            title("CV refusé à la taverne", "Guilde / drôle", "Se faire décliner par un aventurier à cause d'un critère de synergie ou méfiance de classe.", false, "Humour de recrutement entre mercenaires.", false),
            title("Retourne au siècle dernier", "Guilde / drôle", "Tomber sur un des rares aventuriers (~8 %) avec un biais de genre au recrutement.", false, "L'auberge entière lève les yeux au ciel avec toi.", false),
            title("Ne pas déranger", "Guilde / équipe", "Régler son statut d'équipe sur Solo (OFF) ou Recherche d'équipe dans les préférences.", true, "Les recruteurs ordinaires te laissent tranquille."),
            title("Escouade de rencontres fortuites", "Guilde / équipe", "Retenir et engager un aventurier rencontré procéduralement en taverne.", false, "Montre que les anonymes de taverne cachent parfois des perles.", false),
            title("Recruteur cosmopolite", "Guilde / équipe", "Retenir des aventuriers dans au moins 3 villes différentes.", true, "Réputé pour mélanger les talents de tout le continent."),

            // 9. Traits environnementaux Origins — 26 races (hors Ultime pour ne jamais bloquer une race)
            title("Allergique au midi", "Origines / races", "Combattre de nuit en tant que race nocturne (Vampire, Elfe noir, Démon) avec bonus actif.", true, "Les ombres semblent jouer dans ton équipe.", false),
            title("Crème solaire indice 500", "Origines / drôle", "Gagner un combat en plein midi à découvert en tant que Vampire malgré le malus solaire.", false, "Exploits racontés en chuchotant à Umbra Noctis.", false),
            title("Comme un lézard dans l'eau", "Origines / races", "Profiter d'un bonus aquatique/humide (Semi-lézard ou Slime éveillé) à Palentopia ou Port-Lanterne.", true, "Aisance naturelle remarquée sur les quais.", false),
            title("Né sous la roche", "Origines / races", "Profiter d'un bonus souterrain (Nain, Kobold mineur, Automate) à Karak-Sous-Pierre ou en mine.", true, "Tu ne perds jamais le nord sous la montagne.", false),
            title("Murmure de la canopée", "Origines / races", "Profiter d'un bonus sylvestre (Elfe, Fée, Kitsune, Semi-loup) à Flèche de Lymérie ou en forêt.", true, "Les bois semblent s'écarter sur ton passage.", false),
            title("Immunisé par manque d'organes", "Origines / drôle", "Encaisser une tentative de saignement ou poison en tant que Squelette lettré ou Automate de forge.", false, "Humour noir très apprécié des nécromanciens et mécanos.", false),
            title("Gelée comestible", "Origines / drôle", "Résister au poison en tant que Slime éveillé.", false, "Les alchimistes aimeraient prélever un échantillon (refuse poliment).", false),

            // 10. Système, couleurs, multilingue & clins d'œil dev
            title("Hablo Dinotofu", "Système / drôle", "Changer la langue d'affichage du jeu (FR / EN / ES ou pack externe .lang).", false, "Petit clin d'œil multilingue sans aucun impact gameplay.", false),
            title("C'est moi ou ça brille ?", "Système / drôle", "Personnaliser la couleur de son nom joueur dans Paramètres.", false, "Tu brilles littéralement dans la console.", false),
            title("J'ai failli quitter... non finalement", "Système / drôle", "Faire Ctrl+C puis répondre n pour reprendre la partie.", false, "Le jeu est content que tu sois resté !", false),
            title("Pas de spam ici", "Système / drôle", "Déclencher la protection anti-spam Ctrl+D sur le terminal sans crasher.", false, "Hommage discret à un bug historique désormais vaincu.", false),
            title("Vie bien remplie", "Complétion", "Débloquer 150 titres différents sur un même personnage.", true, "Le registre commence à manquer de place pour écrire tes titres."),
            title("Syndicat des cobayes", "Système / drôle", "Lancer le tutoriel après avoir déjà un personnage niveau 20+ sur le compte.", false, "Jean-Michel Test demande une augmentation.", false),

            // V3.69.00 : 37 nouveaux titres (Lot 2 parties 1-4 validées par Louis + 2 demandes de renforts ennemis)
            // 1. Paliers niv. 5 / niv. 10 & critères de niveau des PNJ
            title("On peut jouer dans la cour des grands", "Guilde / équipe", "Atteindre le niveau 15 et activer pour la première fois la recherche d'équipe / recrutement.", true, "Les taverniers commencent à te prendre au sérieux."),
            title("Fin du célibat, et prêt pour les rendez-vous", "Foyer / social", "Atteindre le niveau 25 et activer les flirts / recherche de couple dans les préférences.", true, "Petit sourire des habitants quand tu prends le temps de discuter."),
            title("CV classé sans suite. Reviens quand tu auras plus d'auras", "Social / drôle", "Essuyer un refus d'un aventurier ou d'un habitant à cause de son niveau minimum requis.", false, "Ça pique un peu l'ego, mais ça donne une bonne raison d'aller taper des monstres.", false),
            title("Qui c'est le bleu maintenant ?", "Social / progression", "Se faire recaler par un PNJ pour niveau insuffisant, monter en niveau, puis revenir et réussir.", false, "Le PNJ reconnaît humblement qu'il t'avait sous-estimé."),
            title("Pas besoin d'équipe, j'ai mon inventaire", "Guilde / drôle", "Atteindre le niveau 30 en ayant laissé le statut d'équipe sur Solo (OFF) depuis le début.", false, "Respect silencieux des mercenaires indépendants.", false),
            title("Le niveau, ça sert à quoi ?", "Système / drôle", "Tenter d'activer la recherche d'équipe, les flirts ou le mariage avant le niveau requis (équipe 15, flirt 25, mariage 30).", false, "Clin d'œil du registre sur ton enthousiasme précoce.", false),

            // 2. Combat absurde, survie à 1 PV, coups de chance & double renforts
            title("Il m'en restait largement assez (1 PV)", "Combat / survie", "Terminer et gagner un combat avec exactement 1 PV restant.", false, "Les soigneurs refusent de te laisser repartir sans bandage.", false),
            title("Ordonnance pour un gaspilleur imaginaire", "Combat / drôle", "Utiliser une potion de soin alors qu'il te manquait moins de 5 % de tes PV max.", false, "L'apothicaire adore ta façon de faire tourner son commerce.", false),
            title("Champion de l'escrime aérienne (Le vent a pris cher)", "Combat / drôle", "Rater 3 attaques consécutives dans un même combat.", false, "L'ennemi commence à se demander si tu vises un fantôme.", false),
            title("Tu tapes où là ?", "Combat / drôle", "Esquiver ou faire rater 3 attaques ennemies consécutives dans un même combat.", false, "Les brigands te maudissent entre deux coups ratés.", false),
            title("Je saignerai après le combat", "Combat / survie", "Gagner un combat en ayant simultanément au moins 2 altérations actives (poison, saignement, brûlure, etc.).", false, "Les guérisseurs secouent la tête devant ton entêtement.", false),
            title("Finition économique", "Combat / drôle", "Achever un ennemi (ou boss) avec un coup infligeant 3 dégâts ou moins.", false, "Humiliation maximale dans les archives du bestiaire.", false),
            title("Sans une égratignure", "Combat", "Gagner 5 combats de suite (hors tutoriel) sans perdre un seul PV.", true, "Ta tenue reste miraculeusement propre après la bataille."),
            title("Mon arme ? Mes phalanges.", "Combat / survie", "Remporter un vrai combat après que ton arme s'est cassée (ou sans arme équipée).", false, "Les moines de la ville te saluent avec respect.", false),
            title("Fallait vraiment être sûr qu'il bouge plus", "Combat / drôle", "Infliger un coup critique dépassant 3 fois les PV max d'un ennemi mineur.", false, "Il ne reste même plus assez de loot pour un porte-clés.", false),
            title("Combat d'usure assumé (bon c'est long là quand même...)", "Combat", "Remporter un combat qui dure au moins 15 tours.", true, "Les spectateurs avaient commandé un repas en attendant la fin."),
            title("Bonjour, au revoir", "Combat / drôle", "Remporter un combat contre un ennemi de niveau supérieur ou égal au tien en 1 seul tour.", false, "Tu n'as même pas eu le temps de transpirer.", false),
            title("Bloquer, c'est tout un art", "Combat / tactique", "Utiliser l'action Défendre / Garde 25 fois au total en combat.", false, "Les instructeurs de garde te citent en exemple.", false),
            title("Amenez toute la famille tant que vous y êtes !", "Combat / survie", "Tenir jusqu'au bout et gagner un combat malgré au moins 2 demandes de renforts ennemis sur le même affrontement.", false, "Les survivants d'en face ne comprendront jamais combien ils devaient être pour te tomber.", false),

            // 3. Économie, radinerie, fortune & loyers
            title("Compte à zéro, style au max", "Économie / drôle", "Tomber à exactement 0 pièce de cuivre (hors début de partie).", false, "Même les pickpockets passent leur chemin par compassion.", false),
            title("Radin olympique. Il y a pas de petites économies !", "Économie / drôle", "Faire jouer un rabais (Charisme / Flair de comptoir) sur un achat de moins de 20 PC.", false, "Le marchand te laisse les 2 pièces de cuivre juste pour que tu partes.", false),
            title("Client VIP du continent", "Économie", "Accumuler l'équivalent de 100 pièces d'or (100 000 PC) en liquide ou banque.", true, "Les banquiers et marchands déroulent le tapis rouge."),
            title("L'argent, c'est fait pour brûler", "Économie / drôle", "Dépenser plus de 10 000 PC en une seule visite de boutique.", false, "Le marchand vient de financer ses vacances grâce à toi.", false),
            title("Vide-grenier ambulant", "Économie / drôle", "Vendre 30 objets ou lots de matériaux en une seule journée de jeu.", false, "Le comptoir déborde derrière le marchand.", false),
            title("Le propriétaire avait déjà les clés en main", "Économie / foyer", "Régler son loyer de maison juste avant la suspension des services (ou juste après rappel).", false, "Petit soupir de soulagement de l'intendant immobilier.", false),
            title("Écureuil prévoyant", "Économie", "Déposer de l'argent ou des objets dans le coffre de ville / banque 10 fois.", true, "Les commis de banque connaissent ton numéro de coffre par cœur."),
            title("Sponsor officiel de l'apothicaire", "Économie / drôle", "Acheter 50 potions ou consommables au fil de ta carrière.", false, "L'apothicaire garde toujours ta fiole préférée sous le comptoir.", false),
            title("Lèche-vitrine", "Économie / drôle", "Ouvrir 5 boutiques différentes d'affilée sans rien acheter.", false, "Les vendeurs murmurent que tu fais une étude de marché.", false),

            // 4. Exploration, voyages, temps qui passe & pièges
            title("Le temps passe vite quand on survit", "Exploration / monde", "Dépasser 100 jours écoulés en jeu sur un même personnage.", true, "Les aubergistes remarquent que tu fais presque partie du décor."),
            title("365 jours de mauvaises décisions avec Dinotofu", "Exploration / monde", "Dépasser 365 jours écoulés en jeu sur un même personnage.", false, "Prestige discret de voyageur au long cours.", false),
            title("Aimant à pièges", "Exploration / drôle", "Déclencher 3 pièges d'exploration au cours d'une même sortie et rentrer vivant.", false, "Tes alliés te laissent volontiers passer devant... ou pas.", false),
            title("Démineur au pas de velours", "Exploration / tactique", "Détecter ou déjouer 10 pièges d'exploration au total.", true, "Les éclaireurs saluent ton œil aiguisé."),
            title("Pas peur du noir", "Exploration / nuit", "Effectuer 15 explorations ou combats de nuit.", false, "Les gardes de nuit connaissent déjà ta silhouette.", false),
            title("Semelles usées jusqu'à la corde", "Exploration / villes", "Effectuer 25 voyages entre villes différentes.", true, "Les cochers et guides te font un signe amical."),
            title("Cueilleur compulsif", "Exploration / récolte", "Ramasser 50 lots d'herbes, plantes ou matériaux sauvages en exploration.", false, "Ton sac sent bon la menthe, la mousse et la poudre arcanique.", false),
            title("Encore cinq minutes...", "Exploration / drôle", "Passer 30 nuits à l'auberge ou à la maison.", false, "On te garde toujours l'oreiller le plus moelleux.", false),
            title("C'était un raccourci, promis", "Exploration / drôle", "Déclencher une embuscade ou un événement imprévu en zone dangereuse et s'en sortir vivant.", false, "Tes compagnons vérifient désormais la carte deux fois.", false),

            // V3.70.00 : 54 nouveaux titres (fin Lot 2 parties 5-7 + Lot 3 parties 8-10 validés par Louis)
            // 5. Bestiaire, chasse & monstres iconiques
            title("Ça colle aux bottes", "Bestiaire / drôle", "Vaincre 25 slimes au cours de l'aventure.", false, "Tes bottes font un petit bruit suspect quand tu marches.", false),
            title("Plus un os pour les loups", "Bestiaire / chasse", "Vaincre 20 loups ou bêtes de meute.", false, "Les bergers de Val-Brume t'offrent volontiers un verre.", false),
            title("Démonteur de squelettes", "Bestiaire / chasse", "Vaincre 20 morts-vivants ou squelettes.", false, "Les clercs apprécient ton ménage dans les cryptes.", false),
            title("Pas touche à mon sac !", "Bestiaire / drôle", "Vaincre 25 gobelins ou pillards mineurs.", false, "Les campements gobelins font circuler ton portrait-robot.", false),
            title("Bestiaire bien garni", "Bestiaire", "Enregistrer au moins 30 espèces ou variantes différentes dans le bestiaire.", true, "Les érudits de la guilde consultent tes notes de terrain."),
            title("Chasseur de légendes", "Boss / chasse", "Vaincre 5 boss différents sur un même personnage.", true, "Les bardes commencent à exagérer tes exploits dans les tavernes.", true),
            title("La science attendra", "Boss / drôle", "Vaincre un boss sans avoir utilisé l'action Observer une seule fois.", false, "Les tacticiens soupireront, mais le résultat est là.", false),
            title("Mémoire photographique", "Bestiaire / tactique", "Utiliser l'observation tactique sur 30 ennemis différents.", true, "Tu repères les failles d'armure avant même le premier coup.", true),

            // 6. Équipe, camaraderie, clan & foyer
            title("La bande est réunie", "Guilde / équipe", "Avoir 5 recrues actives en même temps dans son équipe (groupe complet de 6 avec le joueur).", true, "Les aubergistes poussent deux tables dès que vous entrez."),
            title("RH exemplaire", "Guilde / équipe", "Verser 10 salaires d'équipe ou d'artisans sans aucun impayé.", true, "Tes recrues vantent ta fiabilité dans toute la guilde."),
            title("Garde-robe d'escouade", "Guilde / équipement", "Fournir ou améliorer l'équipement de 3 recrues différentes.", false, "Ton clan a fière allure même sous la pluie.", false),
            title("T'avais pas le droit de tomber", "Combat / équipe", "Soigner un allié tombé sous 15 % de ses PV en combat et gagner la bataille.", false, "Ton allié te doit au moins trois tournées à la taverne.", false),
            title("On va manquer de chaises", "Foyer / vie quotidienne", "Avoir simultanément au foyer un conjoint PNJ, ton allié proche en coloc et Hestia.", false, "La maison la plus vivante (et la plus bruyante) de la ville.", false),
            title("Chef de bande internationale", "Guilde / équipe", "Avoir au moins 4 races différentes en même temps dans son équipe active.", false, "Preuve que les compétences comptent plus que les préjugés.", false),
            title("On se souvient de rien, donc c'était bien", "Guilde / clan", "Organiser 5 fêtes de QG au cours de l'aventure.", false, "Le bar du QG a désormais sa propre réputation en ville.", false),
            title("Convoi sans rayure", "Guilde / clan", "Réussir 15 convois inter-villes depuis le QG de clan.", false, "Les guildes marchandes te confient leurs routes les plus rentables.", false),

            // 7. Méta, humour Dinotofu & clins d'œil
            title("Traducteur officiel de Dinotofu", "Système / drôle", "Tester au moins 3 langues différentes (FR, EN, ES ou pack .lang) dans les paramètres.", false, "Ton personnage semble comprendre tous les panneaux du continent.", false),
            title("Rat de bibliothèque", "Système / drôle", "Consulter le guide/aide complet et le journal d'encyclopédie.", true, "Rare joueur qui lit les explications avant de foncer dans le tas.", true),
            title("Valeur sentimentale", "Équipement / drôle", "Atteindre le niveau 15 en utilisant encore son arme de départ (réparée si besoin).", false, "Les forgerons sont partagés entre admiration et stupeur.", false),
            title("Annonce-moi pendant dix minutes", "Complétion / drôle", "Débloquer 200 titres différents sur un même personnage.", true, "Les hérauts prennent une grande inspiration avant de te présenter.", true),
            title("Indécis chromatique", "Système / drôle", "Changer la couleur de son nom joueur 5 fois dans les paramètres.", false, "Ton nom brille plus fort que les lanternes de Port-Lanterne.", false),
            title("Mode turbo enclenché", "Système / drôle", "Régler la vitesse des pauses sur Instantané et le combat en mode concis.", false, "Clin d'œil aux joueurs pressés qui connaissent déjà les menus par cœur.", false),
            title("Et c'est reparti !", "Système / fidélité", "Charger sa sauvegarde et jouer sur au moins 10 sessions différentes.", false, "Le registre reconnaît un vrai habitué du continent.", false),
            title("Explorateur de menus", "Système / drôle", "Ouvrir tous les sous-menus de Paramètres et de Statistiques au moins une fois.", false, "Tu connais maintenant chaque recoin de l'interface.", false),

            // 8. Hestia (innocence), armes cassées, clavier & renforts
            title("Gardien du caillou numéro 2", "Hestia / foyer", "Recevoir au moins 5 petites trouvailles d'Hestia au foyer.", false, "Tu gardes un tiroir rien que pour ses cailloux lisses et ses rubans.", false),
            title("Toujours un œil sur la protégée", "Hestia / lien", "Atteindre 80+ de confiance auprès d'Hestia grâce aux visites et moments partagés.", false, "Diane sourit en voyant à quel point Hestia se sent en sécurité avec toi.", false),
            title("Ça coupe moins bien en deux morceaux", "Combat / drôle", "Tenter d'utiliser une technique d'arme ou compétence d'arme alors que ton arme est cassée.", false, "Le forgeron t'avait pourtant dit de passer à l'atelier.", false),
            title("Encore une arme au cimetière", "Équipement / drôle", "Casser 3 armes différentes en plein combat au fil de l'aventure.", false, "Les forgerons du continent t'envoient leurs cartes de vœux.", false),
            title("Maître des flèches (du clavier)", "Système / drôle", "Naviguer dans les menus au clavier avec les flèches directionnelles.", false, "Petit clin d'œil discret à l'ergonomie terminal.", false),
            title("Vague interminable ? Même pas peur", "Combat / survie", "Vaincre au moins 8 ennemis dans un seul et même combat de vague (renforts inclus).", false, "Il n'y avait plus assez de place sur la première ligne.", false),
            title("Ils étaient combien déjà ?", "Combat / survie", "Subir au moins 3 appels de renforts ennemis dans un même combat et en sortir victorieux.", false, "La guilde pense sérieusement à doubler ta prime sur ce secteur.", false),
            title("Par ici la sortie (de secours)", "Combat / tactique", "Réussir 10 fuites propres en combat sans laisser aucun allié derrière.", false, "Savoir quand partir, c'est aussi ça être un vétéran.", false),

            // 9. Magie, alchimie, artisanat & statuts
            title("Ça sent le roussi par ici", "Combat / éléments", "Infliger l'état Brûlure à 20 ennemis différents.", false, "Les monstres de forêt te reconnaissent à l'odeur de fumée.", false),
            title("Reste cool (littéralement)", "Combat / éléments", "Infliger l'état Givre à 20 ennemis différents.", false, "Les taverniers aimeraient t'embaucher l'été pour leurs fûts.", false),
            title("Coup de jus maison", "Combat / éléments", "Infliger l'état Choc / Foudre à 20 ennemis différents.", false, "Tes cheveux restent légèrement dressés après les gros combats.", false),
            title("Ça pique un peu, non ?", "Combat / éléments", "Infliger l'état Poison à 20 ennemis différents.", false, "Personne n'ose goûter ta soupe au campement.", false),
            title("Mage en panne sèche", "Magie / drôle", "Tomber à exactement 0 de mana en combat et finir quand même par gagner.", false, "Quand il n'y a plus de mana, il reste toujours le bâton pour taper.", false),
            title("Une fiole pour eux, une fiole pour moi", "Combat / alchimie", "Utiliser à la fois une potion offensive et une potion de soin dans le même combat.", false, "L'alchimiste du QG prend des notes sur tes mélanges.", false),
            title("Ça tenait avec du fil", "Équipement / drôle", "Faire réparer une arme ou une armure tombée à moins de 10 % de durabilité avant qu'elle ne casse.", false, "Le forgeron siffle d'admiration en voyant l'état de la lame.", false),
            title("Réaction en chaîne", "Combat / éléments", "Déclencher 15 réactions ou synergies d'états élémentaires en combat.", true, "Les érudits de l'académie saluent ta maîtrise des effets combinés."),
            title("La pharmacie ambulante", "Inventaire / drôle", "Transporter simultanément au moins 20 potions dans ton inventaire.", false, "Ton sac fait un bruit de carillon à chaque pas.", false),
            title("À la dure", "Combat / survie", "Enchaîner 10 combats victorieux sans boire une seule potion de soin.", false, "Ton apothicaire s'inquiète pour son chiffre d'affaires.", false),

            // 10. Rumeurs, réputation, tavernes & humour
            title("Radio taverne officielle", "Villes / rumeurs", "Recueillir 20 rumeurs ou informations locales dans les villes et auberges.", true, "Rien ne se passe dans le coin sans que tu l'apprennes."),
            title("Comme d'habitude, patron", "Villes / exploration", "Discuter ou se reposer dans les auberges de 8 villes différentes.", true, "Les aubergistes te servent sans même attendre ta commande.", true),
            title("Toujours à l'heure (pour une fois)", "Guilde / contrats", "Terminer 10 contrats ou livraisons inter-villes avant l'échéance.", true, "Le comptoir de la guilde te confie les missions urgentes les yeux fermés.", true),
            title("Ami de tout le monde (ou presque)", "Villes / réputation", "Avoir une réputation positive dans au moins 6 villes en même temps.", true, "Les portes des citadelles s'ouvrent plus vite quand on annonce ton nom.", true),
            title("Pas touche à mes affaires !", "Monde / rivaux", "Récupérer un objet ou de l'argent volé par un rival ou un voleur.", false, "La rumeur conseille désormais aux pickpockets d'éviter tes poches.", false),
            title("Ça compte pas, je m'échauffais", "JcJ / drôle", "Disputer un combat amical ou JcJ local / IA sans rancune.", false, "Poignée de main respectueuse à la fin du duel.", false),
            title("Banni de la chance", "D&D / drôle", "Faire au moins 5 échecs critiques naturels (1 sur d20) au cours de ta carrière.", false, "Les rôlistes compatissent sincèrement avec ta malédiction de dés.", false),
            title("Les dés sont pipés ?", "D&D / chance", "Faire au moins 10 réussites critiques naturelles (20 sur d20) au cours de ta carrière.", false, "Le maître du jeu vérifie discrètement tes dés.", false),
            title("Pas besoin d'armure, j'esquive", "Combat / défi", "Gagner un vrai combat contre un ennemi de niveau supérieur ou égal à 10 sans armure équipée.", false, "Soit tu es très doué, soit tu as oublié de t'habiller ce matin.", false),
            title("Le panneau est vide, chef", "Guilde / contrats", "Valider 5 contrats de guilde dans la même journée de jeu.", false, "La réceptionniste doit déjà re-remplir le tableau d'affichage.", false),
            title("Encore entier, c'est l'essentiel", "Exploration / survie", "Rentrer en ville avec moins de 10 % de tes PV max après une exploration.", false, "Les gardes de la porte te tendent directement un verre d'eau.", false),
            title("Le jeu tourne encore ?", "Complétion / drôle", "Débloquer 300 titres différents sur un même personnage.", true, "Le registre de la guilde vient d'ouvrir un tome dédié rien qu'à toi.", true),

            // 11. Lot audit & complétion V3.70.02 (17 titres câblés sur de vrais événements moteur)
            title("La ville se souviendra", "Ville / reconstruction", "Aider une ville frappée par une perturbation à retrouver un état stable après avoir réellement participé à sa reprise.", true, "Les commerçants locaux citent ton nom quand la place retrouve son calme.", true),
            title("Une livraison, zéro détour", "Quêtes / logistique", "Terminer une vraie mission de relais inter-ville sans détour personnel ni retard.", true, "Le comptoir logistique te confie volontiers ses courriers sensibles.", true),
            title("Le registre est vivant", "Journal / mémoire", "Inscrire 100 événements de gameplay distincts dans le journal canonique.", true, "Ton journal de carrière ressemble désormais à une vraie chronique.", true),
            title("Un atelier, trois savoir-faire", "Artisanat / villes", "Utiliser trois services d'artisans professionnels distincts (commande d'atelier, forge locale, alchimie locale).", true, "Les corporations d'artisans reconnaissent ton sérieux sur l'équipement.", true),
            title("Pour une fois, tout s'est bien passé", "Guilde / contrats", "Terminer trois types de contrats distincts sans échec ni incident non résolu.", true, "La réceptionniste coche enfin un dossier sans sortir l'encre rouge.", true),
            title("Ni victime ni bourreau", "Primes / justice", "Rendre un dossier de prime recevable grâce à une vraie enquête et capturer la cible vivante sans condamner un innocent.", false, "Les magistrats de guilde respectent ta rigueur sur les dossiers de primes.", false),
            title("C'était pas dans le contrat", "Quêtes / incidents", "Surmonter un incident commercial ou de convoi imprévu puis mener à bien un contrat inter-ville.", false, "Rien ne t'arrête, même quand la route décide de compliquer les choses.", false),
            title("Le dernier mot au contremaître", "QG / artisans", "Terminer un vrai service important grâce à une spécialisation d'artisan du QG.", false, "L'atelier du QG tourne comme une horloge sous ta bannière.", false),
            title("La salle commune est pleine", "QG / camaraderie", "Vivre au moins cinq moments quotidiens ou sociaux au QG du clan.", false, "La salle commune du QG est devenue un vrai lieu de vie.", false),
            title("Le meilleur contrat : rentrer", "Équipe / survie", "Terminer dix missions d'équipe sans laisser un membre tomber définitivement.", false, "Les recrues savent qu'avec toi, on revient entier.", false),
            title("L'équipement a une histoire", "Équipement / mémoire", "Conserver et entretenir ton équipement assez longtemps pour y inscrire plusieurs traces de mémoire persistantes.", true, "Même les forgerons lisent tes campagnes sur les marques de ton acier.", false),
            title("On en parlera à la taverne", "Récit / monde vivant", "Déclencher et confirmer une vraie rumeur de monde racontant tes actions sur le terrain.", false, "Les voyageurs racontent ton passage — parfois presque sans exagérer.", false),
            title("Le dîner a encore brûlé", "Foyer / quotidien", "Vivre une petite maladresse culinaire au foyer sans drame ni pénalité.", false, "Au moins, personne ne pourra dire que tu n'as pas essayé.", false),
            title("C'était une journée normale", "Foyer / liens", "Partager dans la même journée un moment au foyer (conjoint ou colocataire) et un moment quotidien au QG.", false, "Entre maison et clan, ton monde respire enfin hors des donjons.", false),
            title("Encore un caillou ?", "Hestia / quotidien", "Découvrir plusieurs petites trouvailles différentes d'Hestia au foyer et les accueillir avec bienveillance.", false, "L'étagère du salon commence à ressembler à un musée de cailloux polis.", false),
            title("On peut rester amis", "Social / relations", "Respecter un refus romantique et entretenir ensuite une vraie relation amicale avec ce PNJ.", false, "Maturité rare dans un RPG : zéro drame, vraie amitié.", false),
            title("Les chiffres ne font pas tout", "Maîtrises / progression", "Développer une maîtrise organique assez haut pour compenser un attribut D&D naturellement faible.", false, "L'expérience de terrain finit toujours par rattraper les dés.", false)
        };

        static const std::vector<TitleDefinition> titles = []() {
            std::vector<TitleDefinition> built;
            built.reserve(sizeof(kRawTitles) / sizeof(kRawTitles[0]));
            for (const RawTitleDef& raw : kRawTitles)
            {
                TitleDefinition definition;
                definition.name = raw.name;
                definition.category = raw.category;
                definition.unlockHint = raw.unlockHint;
                definition.effect = (raw.effect != nullptr && raw.effect[0] != '\0')
                    ? std::string(raw.effect)
                    : genericEffectForCategory(definition.category);
                definition.visibleBeforeUnlock = raw.visibleBeforeUnlock;
                definition.requiredForUltimate = raw.requiredForUltimate;
                definition.ultimateAlternativeGroup = raw.ultimateAlternativeGroup;
                built.push_back(std::move(definition));
            }
            return built;
        }();

        return titles;
    }

    std::string catalogVersion()
    {
        return "V3.70.02";
    }

    std::string canonicalizeTitleName(const std::string& titleName)
    {
        if (titleName == "Premier titre du registre") return "Une sorte de titre ?";
        if (titleName == "Trop pressé pour attendre") return "Le niveau, ça sert à quoi ?";
        if (titleName == "Fashion victim du terminal") return "C'est moi ou ça brille ?";
        if (titleName == "Trop de potions, pas assez de poches") return "La pharmacie ambulante";
        if (titleName == "Une année avec Dinotofu") return "365 jours de mauvaises décisions avec Dinotofu";
        return titleName;
    }

    std::string primaryCategoryName(const std::string& rawCategory)
    {
        if (rawCategory.empty())
        {
            return "Autres";
        }

        std::string base = rawCategory;
        const std::size_t slashPos = base.find('/');
        if (slashPos != std::string::npos)
        {
            base = base.substr(0, slashPos);
        }

        const std::size_t first = base.find_first_not_of(" \t\r\n");
        if (first == std::string::npos)
        {
            return "Autres";
        }
        const std::size_t last = base.find_last_not_of(" \t\r\n");
        base = base.substr(first, last - first + 1);

        if (base == "Villes") return "Ville";
        return base;
    }

    const TitleDefinition* findTitleDefinition(const std::string& titleName)
    {
        const std::string canonical = canonicalizeTitleName(titleName);
        const std::vector<TitleDefinition>& titles = availableTitleDefinitions();
        for (const TitleDefinition& definition : titles)
        {
            if (definition.name == canonical)
            {
                return &definition;
            }
        }
        return nullptr;
    }

    std::string unlockHintFor(const std::string& titleName)
    {
        const TitleDefinition* definition = findTitleDefinition(titleName);
        return definition ? definition->unlockHint : "Obtention précise non répertoriée dans le catalogue actuel.";
    }

    std::string effectFor(const std::string& titleName)
    {
        const TitleDefinition* definition = findTitleDefinition(titleName);
        return definition ? definition->effect : "Effet non répertorié : titre conservé comme trophée historique du personnage.";
    }

    bool isVisibleBeforeUnlock(const std::string& titleName)
    {
        const TitleDefinition* definition = findTitleDefinition(titleName);
        return definition ? definition->visibleBeforeUnlock : false;
    }

    bool hasAllUltimatePrerequisites(const std::vector<std::string>& ownedTitles)
    {
        std::vector<std::string> validatedAlternativeGroups;
        for (const TitleDefinition& definition : availableTitleDefinitions())
        {
            if (!definition.requiredForUltimate)
            {
                continue;
            }

            if (definition.ultimateAlternativeGroup.empty())
            {
                if (!containsTitle(ownedTitles, definition.name)) return false;
                continue;
            }

            if (std::find(validatedAlternativeGroups.begin(), validatedAlternativeGroups.end(), definition.ultimateAlternativeGroup)
                != validatedAlternativeGroups.end())
            {
                continue;
            }

            bool oneAlternativeOwned = false;
            for (const TitleDefinition& alternative : availableTitleDefinitions())
            {
                if (alternative.requiredForUltimate
                    && alternative.ultimateAlternativeGroup == definition.ultimateAlternativeGroup
                    && containsTitle(ownedTitles, alternative.name))
                {
                    oneAlternativeOwned = true;
                    break;
                }
            }
            if (!oneAlternativeOwned) return false;
            validatedAlternativeGroups.push_back(definition.ultimateAlternativeGroup);
        }
        return true;
    }

    std::string accountUltimateOfUltimatesTitleName()
    {
        return "Légende absolue du registre";
    }

    bool isRequiredForAccountUltimateOfUltimates(const TitleDefinition& definition)
    {
        if (definition.name == accountUltimateOfUltimatesTitleName()) return false;
        if (definition.name == "La fin ???") return false;
        if (definition.name == "On ne dira rien...") return false;
        // Tournament-scoped titles live in tournamentUnlockedTitles rather than accountUnlockedTitles.
        if (definition.name == "Inscrit au registre des rivalités") return false;
        if (definition.name == "Bilan scellé") return false;
        // Future unimplemented arcs (final Story Mode & future REAPERS-13 ranks/operations) must not block 100% completion today.
        if (definition.name == "Fin de chapitre" || definition.name == "Et ce n'était que le début...") return false;
        if (definition.name == "Ils t'ont choisi" || definition.name == "La treizième ligne"
            || definition.name == "Echo dans l'ombre" || definition.name == "Operational-Reaper"
            || definition.name == "Reaper-Warden" || definition.name == "Black Flag"
            || definition.name == "La fuite est terminée" || definition.name == "Pas pour la gloire"
            || definition.name == "Observer avant d'agir" || definition.name == "Aucune erreur"
            || definition.name == "Cible prioritaire")
        {
            return false;
        }
        return true;
    }

    bool hasAllAccountUltimateOfUltimatesPrerequisites(const std::vector<std::string>& accountOwnedTitles)
    {
        for (const TitleDefinition& definition : availableTitleDefinitions())
        {
            if (!isRequiredForAccountUltimateOfUltimates(definition))
            {
                continue;
            }
            if (!containsTitle(accountOwnedTitles, definition.name))
            {
                return false;
            }
        }
        return true;
    }

    TitleRarity rarityFor(const std::string& titleName)
    {
        const std::string canonical = canonicalizeTitleName(titleName);
        if (canonical == accountUltimateOfUltimatesTitleName() || canonical == "La fin ???")
        {
            return TitleRarity::Mythic;
        }
        if (canonical == "Premier pas, dernier souffle") return TitleRarity::Rare;
        if (canonical == "Serment du seuil tardif") return TitleRarity::Epic;
        if (canonical == "On ne dira rien...") return TitleRarity::Uncommon;
        if (canonical == "Réveil à midi, sans regret") return TitleRarity::Rare;
        if (canonical == "Veille préparée") return TitleRarity::Uncommon;
        if (canonical == "Bain de sang rentable") return TitleRarity::Epic;
        if (canonical == "Défi sous lumière pure") return TitleRarity::Epic;
        if (canonical == "Visiteur d'outre-biome") return TitleRarity::Rare;
        if (canonical == "Couper la tête de la meute") return TitleRarity::Uncommon;
        if (canonical == "L'autre visage") return TitleRarity::Uncommon;
        if (canonical == "Rien à déclarer, monsieur l'agent") return TitleRarity::Rare;
        if (canonical == "Les mains dans le sac") return TitleRarity::Rare;
        if (canonical == "Médecine d'arrière-cour") return TitleRarity::Uncommon;
        if (canonical == "L'ombre du premier jour") return TitleRarity::Uncommon;
        if (canonical == "Tradition familiale douteuse") return TitleRarity::Rare;
        if (canonical == "Inscrit au registre des rivalités") return TitleRarity::Rare;
        if (canonical == "Bilan scellé") return TitleRarity::Uncommon;
        if (canonical == "Chasseur de bonnes affaires") return TitleRarity::Common;
        if (canonical == "Premier devant l'étal") return TitleRarity::Uncommon;
        if (canonical == "Ça vaut son prix") return TitleRarity::Uncommon;
        if (canonical == "Carnet d'atelier") return TitleRarity::Uncommon;
        if (canonical == "Bibliothèque d'artisan") return TitleRarity::Rare;
        if (canonical == "Trouvé dans la poussière") return TitleRarity::Uncommon;
        if (canonical == "Sceau du maître-œuvre") return TitleRarity::Rare;
        if (canonical == "Alchimie proportionnelle") return TitleRarity::Common;
        if (canonical == "Éveil de vocation") return TitleRarity::Rare;
        if (canonical == "Pièce singulière") return TitleRarity::Uncommon;
        if (canonical == "Travail de légende") return TitleRarity::Epic;
        if (canonical == "Système D") return TitleRarity::Common;
        if (canonical == "Une impression de déjà vu") return TitleRarity::Uncommon;
        if (canonical == "Miroir sur le sable") return TitleRarity::Rare;
        if (canonical == "Équipe 100 % maison") return TitleRarity::Rare;
        if (canonical == "Un peu narcissique quand même") return TitleRarity::Rare;
        if (canonical == "Pris(e) la main dans le multivers") return TitleRarity::Rare;
        if (canonical == "Dernier adieu d'un écho") return TitleRarity::Rare;
        if (canonical == "Mets-le moi de côté") return TitleRarity::Uncommon;
        if (canonical == "C'est pas toi qui décides") return TitleRarity::Uncommon;
        if (canonical == "J'avais oublié mon ticket") return TitleRarity::Common;
        if (canonical == "Savoir-faire local") return TitleRarity::Uncommon;
        if (canonical == "Aux couleurs de la région") return TitleRarity::Uncommon;
        if (canonical == "365 jours de mauvaises décisions avec Dinotofu") return TitleRarity::Legendary;
        if (canonical == "Aventurier rang A" || canonical == "Le temps passe vite quand on survit") return TitleRarity::Epic;

        const TitleDefinition* def = findTitleDefinition(canonical);
        if (def == nullptr) return TitleRarity::Uncommon;

        const std::string& cat = def->category;
        const std::string& hint = def->unlockHint;
        if (cat.find("Complétion") != std::string::npos || cat.find("Completion") != std::string::npos)
        {
            return TitleRarity::Mythic;
        }
        if (hint.find("255") != std::string::npos || hint.find("Léthal") != std::string::npos
            || hint.find("tous les boss") != std::string::npos || hint.find("FireFlight") != std::string::npos)
        {
            return TitleRarity::Legendary;
        }
        if (cat.find("Boss") != std::string::npos || cat.find("Anomalie") != std::string::npos
            || cat.find("Malédictions") != std::string::npos || hint.find("rang A") != std::string::npos
            || hint.find("rang B") != std::string::npos)
        {
            return def->visibleBeforeUnlock ? TitleRarity::Epic : TitleRarity::Legendary;
        }
        if (!def->visibleBeforeUnlock)
        {
            return TitleRarity::Rare;
        }
        if (cat.find("Système") != std::string::npos || cat.find("tutoriel") != std::string::npos
            || canonical == "Aventurier" || canonical == "Aventurier rang F" || canonical == "Une sorte de titre ?")
        {
            return TitleRarity::Common;
        }
        if (cat.find("Guilde") != std::string::npos || cat.find("Ville") != std::string::npos
            || cat.find("Économie") != std::string::npos)
        {
            return TitleRarity::Uncommon;
        }
        return TitleRarity::Rare;
    }

    TitleDifficulty difficultyFor(const std::string& titleName)
    {
        const std::string canonical = canonicalizeTitleName(titleName);
        if (canonical == accountUltimateOfUltimatesTitleName() || canonical == "La fin ???")
        {
            return TitleDifficulty::Extreme;
        }
        if (canonical == "Premier pas, dernier souffle") return TitleDifficulty::Easy;
        if (canonical == "Serment du seuil tardif") return TitleDifficulty::Hard;
        if (canonical == "On ne dira rien...") return TitleDifficulty::Easy;
        if (canonical == "Réveil à midi, sans regret") return TitleDifficulty::Easy;
        if (canonical == "Veille préparée") return TitleDifficulty::Easy;
        if (canonical == "Bain de sang rentable") return TitleDifficulty::Hard;
        if (canonical == "Défi sous lumière pure") return TitleDifficulty::Hard;
        if (canonical == "Visiteur d'outre-biome") return TitleDifficulty::Normal;
        if (canonical == "Couper la tête de la meute") return TitleDifficulty::Normal;
        if (canonical == "L'autre visage") return TitleDifficulty::Easy;
        if (canonical == "Rien à déclarer, monsieur l'agent") return TitleDifficulty::Normal;
        if (canonical == "Les mains dans le sac") return TitleDifficulty::Easy;
        if (canonical == "Médecine d'arrière-cour") return TitleDifficulty::Easy;
        if (canonical == "L'ombre du premier jour") return TitleDifficulty::Easy;
        if (canonical == "Tradition familiale douteuse") return TitleDifficulty::Normal;
        if (canonical == "Inscrit au registre des rivalités") return TitleDifficulty::Easy;
        if (canonical == "Bilan scellé") return TitleDifficulty::Easy;
        if (canonical == "Chasseur de bonnes affaires") return TitleDifficulty::Easy;
        if (canonical == "Premier devant l'étal") return TitleDifficulty::Easy;
        if (canonical == "Ça vaut son prix") return TitleDifficulty::Normal;
        if (canonical == "Carnet d'atelier") return TitleDifficulty::Normal;
        if (canonical == "Bibliothèque d'artisan") return TitleDifficulty::Hard;
        if (canonical == "Trouvé dans la poussière") return TitleDifficulty::Normal;
        if (canonical == "Sceau du maître-œuvre") return TitleDifficulty::Hard;
        if (canonical == "Alchimie proportionnelle") return TitleDifficulty::Normal;
        if (canonical == "Éveil de vocation") return TitleDifficulty::Hard;
        if (canonical == "Pièce singulière") return TitleDifficulty::Normal;
        if (canonical == "Travail de légende") return TitleDifficulty::Hard;
        if (canonical == "Système D") return TitleDifficulty::Easy;
        if (canonical == "Une impression de déjà vu") return TitleDifficulty::Easy;
        if (canonical == "Miroir sur le sable") return TitleDifficulty::Normal;
        if (canonical == "Équipe 100 % maison") return TitleDifficulty::Normal;
        if (canonical == "Un peu narcissique quand même") return TitleDifficulty::Easy;
        if (canonical == "Pris(e) la main dans le multivers") return TitleDifficulty::Easy;
        if (canonical == "Dernier adieu d'un écho") return TitleDifficulty::Normal;
        if (canonical == "Mets-le moi de côté") return TitleDifficulty::Easy;
        if (canonical == "C'est pas toi qui décides") return TitleDifficulty::Easy;
        if (canonical == "J'avais oublié mon ticket") return TitleDifficulty::Easy;
        if (canonical == "Savoir-faire local") return TitleDifficulty::Normal;
        if (canonical == "Aux couleurs de la région") return TitleDifficulty::Normal;

        const TitleDefinition* def = findTitleDefinition(canonical);
        if (def == nullptr) return TitleDifficulty::Normal;

        const std::string& cat = def->category;
        const std::string& hint = def->unlockHint;
        if (hint.find("FireFlight") != std::string::npos || hint.find("Anomalie") != std::string::npos)
        {
            return TitleDifficulty::GameMasterChallenge;
        }
        if (hint.find("Léthal") != std::string::npos || hint.find("Mort définitive") != std::string::npos
            || hint.find("255") != std::string::npos || hint.find("tous les boss") != std::string::npos
            || cat.find("Complétion") != std::string::npos)
        {
            return TitleDifficulty::Extreme;
        }
        if (cat.find("Boss") != std::string::npos || cat.find("Malédictions") != std::string::npos
            || hint.find("rang A") != std::string::npos || hint.find("rang B") != std::string::npos
            || hint.find("100") != std::string::npos || hint.find("365") != std::string::npos)
        {
            return TitleDifficulty::Hard;
        }
        if (cat.find("Système") != std::string::npos || cat.find("tutoriel") != std::string::npos
            || cat.find("Drôle") != std::string::npos || canonical == "Aventurier"
            || canonical == "Aventurier rang F" || canonical == "Une sorte de titre ?")
        {
            return TitleDifficulty::Easy;
        }
        return TitleDifficulty::Normal;
    }

    std::string rarityLabel(TitleRarity rarity)
    {
        switch (rarity)
        {
            case TitleRarity::Common: return "Commun";
            case TitleRarity::Uncommon: return "Peu commun";
            case TitleRarity::Rare: return "Rare";
            case TitleRarity::Epic: return "Épique";
            case TitleRarity::Legendary: return "Légendaire";
            case TitleRarity::Mythic: return "Mythique";
            default: return "Commun";
        }
    }

    std::string difficultyLabel(TitleDifficulty difficulty)
    {
        switch (difficulty)
        {
            case TitleDifficulty::Easy: return "Facile";
            case TitleDifficulty::Normal: return "Normal";
            case TitleDifficulty::Hard: return "Difficile";
            case TitleDifficulty::Extreme: return "Extrême";
            case TitleDifficulty::GameMasterChallenge: return "Défi MJ";
            default: return "Normal";
        }
    }

    std::string rarityColorHex(TitleRarity rarity)
    {
        switch (rarity)
        {
            case TitleRarity::Common: return "#b8c2d2";
            case TitleRarity::Uncommon: return "#5ef286";
            case TitleRarity::Rare: return "#58b8ff";
            case TitleRarity::Epic: return "#c678ff";
            case TitleRarity::Legendary: return "#ffb347";
            case TitleRarity::Mythic: return "#ff5e84";
            default: return "#b8c2d2";
        }
    }

    std::string difficultyColorHex(TitleDifficulty difficulty)
    {
        switch (difficulty)
        {
            case TitleDifficulty::Easy: return "#7de29c";
            case TitleDifficulty::Normal: return "#8ecaff";
            case TitleDifficulty::Hard: return "#ffbd59";
            case TitleDifficulty::Extreme: return "#ff6b6b";
            case TitleDifficulty::GameMasterChallenge: return "#ff7ce5";
            default: return "#8ecaff";
        }
    }

    std::string rarityAndDifficultyBadge(const std::string& titleName)
    {
        return "Rareté : " + rarityLabel(rarityFor(titleName))
            + " | Difficulté : " + difficultyLabel(difficultyFor(titleName));
    }

    const std::vector<GuildTrophyRewardSpec>& guildTrophyRewards()
    {
        // Très peu de trophées offrent une récompense, et uniquement en RP au comptoir de la Guilde
        // pour des exploits majeurs (jamais de spawn magique en forêt pour une action banale).
        static const std::vector<GuildTrophyRewardSpec> rewards = {
            {
                "Un bon entraînement",
                "guild_trophy_torvald",
                80,
                "guild_trophy_torvald_ribbon",
                "Ruban d'arène de Torvald",
                "Torvald te jette un ruban d'honneur et une petite bourse d'entraînement : « Tu tiens ta garde, c'est mérité. »"
            },
            {
                "Aventurier rang D",
                "guild_trophy_rank_d",
                150,
                "",
                "",
                "La réceptionniste tamponne ton passage au Rang D et te remet la prime réglementaire de promotion."
            },
            {
                "Aventurier rang C",
                "guild_trophy_rank_c",
                350,
                "guild_trophy_rank_c_medal",
                "Médaille de rang C de la Guilde",
                "Le comptoir te remet la Médaille de rang C gravée à ton nom ainsi qu'une bourse officielle."
            },
            {
                "Aventurier rang A",
                "guild_trophy_rank_a",
                1000,
                "guild_trophy_rank_a_insignia",
                "Insigne d'or du Haut Conseil",
                "Le Haut Conseil de la Guilde salue ton rang A : un Insigne d'or et une bourse d'honneur te sont remis."
            },
            {
                "Vague interminable ? Même pas peur",
                "guild_trophy_wave_8",
                200,
                "",
                "",
                "Les guetteurs confirment ta tenue face à une vague massive : prime de bravoure versée par la Guilde."
            },
            {
                "Le temps passe vite quand on survit",
                "guild_trophy_100_days",
                500,
                "guild_trophy_hourglass_100",
                "Sablier gravé des cent aubes",
                "Pour cent jours d'aventure enregistrés, l'archiviste t'offre un Sablier gravé et une bourse de vétéran."
            },
            {
                "Serment du seuil tardif",
                "guild_trophy_late_permadeath",
                0,
                "guild_trophy_wax_seal_threshold",
                "Sceau de cire du seuil tardif",
                "L'archiviste scelle ton passage volontaire en Mort définitive et te remet ce sceau honorifique."
            }
        };
        return rewards;
    }

    const GuildTrophyRewardSpec* findGuildTrophyReward(const std::string& titleName)
    {
        const std::string canonical = canonicalizeTitleName(titleName);
        for (const GuildTrophyRewardSpec& spec : guildTrophyRewards())
        {
            if (canonicalizeTitleName(spec.titleName) == canonical)
            {
                return &spec;
            }
        }
        return nullptr;
    }
}
