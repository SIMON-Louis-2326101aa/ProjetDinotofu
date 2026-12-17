# Dinotofu   

Dinotofu est un RPG / jeu d'arène en C++23. La version terminal reste le socle stable et jouable, tandis qu'une vraie application graphique desktop native en **Qt6** (`make gui`) remplace désormais l'ancien prototype HTML/JS.   

## Version actuelle   

- Version actuelle : **V3.71.00**   
- Point de sauvegarde important : **V3.71.00**. Tout personnage dont la dernière adaptation est antérieure à ce jalon doit effectuer explicitement le rituel de transition avant un chargement normal. Ce jalon protège les sauvegardes antérieures avant l'adaptation au rééquilibrage des classes (`Colosse` devient l'évolution de `Rempart lourd`), aux restrictions de 1re classe par race, aux présentations forcées de certaines races, au gameplay métier des artisans, aux défis/contrats procéduraux et à la refonte combat/potions/esquive IA.   
- Avant cette transition, Dinotofu crée une copie de sécurité pré-mise-à-jour dédiée qui n'est jamais écrasée. Les très anciennes sauvegardes — y compris celles sans métadonnée de version — conservent l’alerte historique forte, mais ne peuvent plus contourner le backup + rituel obligatoire du jalon V3.71.00.   

## Ce qu'il y a déjà dans le jeu   

Le jeu permet déjà de :   

- créer, charger et sauvegarder des comptes/personnages ;   
- choisir race, âge exact compatible avec la race, présentation visuelle, variante finale, classe, difficulté et certaines identités spéciales protégées ;   
- combattre en PvP IA, PvP deux joueurs, PvE monstres, boss solo et boss coop, avec une équipe de voyage solo limitée à six personnes (joueur + jusqu’à cinq vraies recrues), deux recrues actives à la fois tant que le joueur est conscient, consignes d’équipe, rotations/switchs avec autorité de chef et réserve réellement exposée aux grands soins/zones à puissance réduite, ainsi que des techniques combinées gagnant une maîtrise de duo persistante et vécue, fuites ennemies ordinaires et rivaux persistants plus rares capables de revenir logiquement ;   
- gérer inventaire, armes, armures, consommables, matériaux, durabilité, réparation et qualités ; les armes et armures possèdent une identité individuelle persistante permettant à un exemplaire précis de gagner souvenirs, renommée et surnom émergent ;   
- acheter, vendre et troquer via un menu unifié **Boutiques et comptoirs** proposant catégories rapides ou liste complète, avec profils économiques de ville, spécialités, besoins temporaires, stocks réellement tendus/renforcés et désormais **convois d’import/export inter-villes**, dont les routes réelles peuvent désormais aussi influencer les fuites et indices de certaines primes mobiles ; des incidents commerciaux rares (escorte, vol, convoi introuvable, arrivée endommagée, route obstruée) peuvent aussi affecter réellement les stocks ; visiter des lieux, consulter la guilde, la bibliothèque, le poste d’observation, le comptoir mercenaire, Torvald au rang D, louer le stand d’entraînement, et acheter/améliorer des coffres municipaux indépendants selon la ville ;   
- explorer des biomes avec ressources, coffres, pièges, traces, événements, lieux dangereux, rencontres, slimes fusionnés et un mini-boss gélatineux à quatre étages de division ;   
- suivre des quêtes de guilde, de clients, d'exploration, de combat, de livraison, de service, de bestiaire et de quête principale ; certaines quêtes peuvent révéler une phase 2 après leur objectif initial, et les contrats de rang D+ peuvent désormais payer de vrais relais inter-ville pour transmettre des informations ou transporter des matériaux ;   
- accepter jusqu’à trois défis quotidiens de guilde, gagner des Marques de défi et obtenir des titres liés à de véritables contraintes de combat ;   
- consulter trois registres spéciaux impossibles à perdre : Bestiaire pour les êtres, Encyclopédie pour les systèmes/objets/zones et Carnet de découvertes pour le lore, les légendes et les rumeurs ;   
- utiliser des systèmes cachés comme les codes, les données altérées, les personnages spéciaux, les marchands légendaires et certains événements de lore ;   
- en équipe, tenter un sauvetage de mort définitive selon les survivants réellement capables d'intervenir (15 % sans soigneur compétent, jusqu'à 66 % avec un vrai spécialiste encore debout), puis disposer une seule fois dans toute la vie du personnage d'une résistance spirituelle de première mort avant l'éventuel recours rare à une bénédiction de survie ;   
- lancer un mode histoire construit comme un bac à sable guidé et progressivement bridé ; la version actuelle est volontairement jouable jusqu’à l’introduction du chapitre 3, puis affiche une fin temporaire de développement pendant que le contenu, les entités et les systèmes sont approfondis.   

## Mode histoire   

Le mode histoire démarre volontairement limité : peu de boutiques, peu de routes, peu de stocks et des quêtes principales non refusables. Il utilise exactement les mêmes entrées que le bac à sable — **Combats**, **Exploration**, **Personnage** et **Monde / ville** — sans créer de parcours parallèle. La différence vient uniquement du contenu réellement disponible : les PNJ pas encore arrivés, les bâtiments détruits ou en construction, les boutiques non rouvertes et les zones futures restent cachés. **Lieux notables** est classé partout en trois sections : **Ville**, **Extérieur** et **Boutiques**, avec une vue **Tout afficher** pour les joueurs qui veulent accéder directement à la liste complète. **PNJ notables** possède la même vue complète avant ses catégories. Les objectifs à étapes ne révèlent que l’étape actuelle et marquent les étapes terminées avec `[fait]`. Dans le chapitre 1, Mira reste l’unique premier contact obligatoire. Orren, Lysa, Bram et Soryn deviennent ensuite disponibles ensemble ; chacun donne immédiatement une quête principale séparée, qui peut progresser ou être terminée dans n’importe quel ordre. Après les quatre conversations, Mira crée une quête de synthèse qui relit l’état réel des quatre demandes, y compris celles déjà rendues plus tôt. Les objectifs principaux terminés restent consultables dans une archive dédiée.   

Le bac à sable reste disponible à côté pour tester, jouer librement, affronter des boss, explorer et utiliser les systèmes sans suivre l'ordre narratif.   

## Progression du registre des boss   

La progression des boss est ordonnée sans révéler la liste complète au joueur. Une première victoire contre un boss ajoute au maximum la prochaine présence encore inconnue sous le nom `???`. Refaire un boss déjà vaincu ne révèle rien de nouveau. Une exploration peut exceptionnellement faire découvrir un emplacement approximatif sans victoire, mais cette occurrence est rarissime, impose un long délai en jeu et ne révèle aucune identité. FireFlight reste soumis à sa condition finale séparée.   

## Interface graphique   

L’ancienne interface HTML/CSS a été retirée et remplacée par une nouvelle application desktop **Qt6** (`make gui` -> `output/DinotofuGUI`), encore **en cours de développement**. Elle gère déjà le menu principal et les comptes locaux (création, import, export, suppression) via le vrai moteur `SaveManager`, puis affiche un écran **Interface graphique en production** permettant d'arrêter l'interface et de basculer directement vers le Terminal. Aucun moteur de partie n’est lancé en arrière-plan pendant cette attente. Le terminal reste l’interface complète et le mode lancé par défaut sous Windows et Linux.   

## Installer depuis une release GitHub   

Pour installer Dinotofu sans compiler le projet manuellement :   

1. ouvrir la dernière Release GitHub ;   
2. télécharger `INSTALLER-DINOTOFU-WINDOWS-vX.YY.ZZ.zip` ou `INSTALLER-DINOTOFU-LINUX-vX.YY.ZZ.7z` ;   
3. décompresser le petit pack : sa racine contient uniquement l'installateur et `Documentation/` ;   
4. lancer **INSTALLER-DINOTOFU**. L'installateur télécharge ensuite le payload technique complet du jeu depuis la release.   

Le raccourci **ProjetDinotofu Launcher** lance actuellement le Terminal par défaut. Le mode graphique est réservé au développement jusqu'à sa refonte.   


## Structure rapide   

- `src/` : code C++ du jeu ;   
- `include/` : headers C++ ;   
- `assets/config/` : données JSON de référence ;   
- `assets/branding/` : logo, bannière, couverture/menu et icônes officielles des launchers/raccourcis ;   
- `assets/logo/` : copies propres des logos et du fond de l'interface Qt6 ;   
- `docs/` : guides techniques bilingues FR/EN (installation, interface Qt6, bible visuelle) et notes techniques ;   
- `CHEATS_DINOTOFU_FR.md` / `CHEATS_DINOTOFU.md` : règles des codes de triche et introduction à `SYSTEM CALL` ;   
- `src/interface/qt/` et `styles/dinotofu.qss` : nouvelle interface graphique desktop Qt6 (en développement, compilée via `make gui`) ;   
- `tools/windows/` et `tools/linux/` : launchers/installateurs ;   
- `scripts/` : packaging, version, release et contrôles ;   
- `release/` : manifeste et données de publication ;   
- `assets/saves/` : dossiers de sauvegarde locaux, sans données privées dans les archives de release.   
- `logs/dinotofu_session_latest.txt` : journal local de session bêta, supprimable sans risque, utile à envoyer au dev en cas de bug ou combat étrange.   

## Développement et contrôle avant push   

Compilation locale :   

```bash   
make       # Version terminale (output/Dinotofu)   
make gui   # Interface graphique Qt6 (output/DinotofuGUI)   
```   

Validation complète avant un commit/push :   

```bash   
make pre-push   
```   

`make pre-push` nettoie les artefacts générés, valide l'arborescence, contrôle tous les JSON, compile le projet et exécute toute la suite de tests. Si la copie provient d'un **backup essentiel**, les images officielles de branding peuvent être absentes volontairement : le push des sources peut alors être validé avec ce manque clairement signalé, mais une release installable complète doit restaurer `assets/branding/`.   

La CI minimale de `.github/workflows/ci.yml` répète sur GitHub les contrôles source et la suite de tests à chaque push et pull request.   

## Note spéciale du développeur   

Salut à toi, futur aventurier, futur héros, futur cadavre statistiquement probable.   

Bienvenue dans Dinotofu. Ici, on peut gagner avec une vraie stratégie, mourir parce qu'on a voulu faire le malin, ou découvrir qu'un gobelin fiscalement motivé est parfois plus dangereux qu'un boss mythique. Le jeu est encore en construction, mais il existe déjà pour être joué, cassé, critiqué, trollé, amélioré et retesté.   

J'ai envie que Dinotofu reste libre : tu peux optimiser, tenter des trucs stupides, mourir comme une légende ou survivre alors que tu ne méritais clairement pas. Si une mécanique te frustre, si un boss te semble injuste, si une stratégie détruit l'équilibrage, ou si une idée te donne envie de continuer l'aventure, dis-le. Le jeu doit grandir avec les retours des joueurs, pas seulement avec mes idées dans mon coin.   

Défi numéro un : survivre assez longtemps pour comprendre ce qu'il se passe.   

Défi numéro deux : battre un boss sans dire que le jeu triche. Spoiler : parfois il triche peut-être, mais au moins il le fait avec style.   

Défi numéro trois : trouver une stratégie qui casse le jeu, me la montrer, et me laisser faire semblant que c'était prévu depuis le début.   

Jouez sérieusement, mais pas trop sérieusement. Plaignez-vous si besoin, proposez des idées, insultez poliment les boss, et surtout dites-moi ce qui vous donne envie de relancer une partie. Si vous trouvez un combo trop fort, je nierai sûrement avoir paniqué en voyant les chiffres, puis je dirai que c'était un test d'équilibrage avancé et que tout était prévu d'avance. C'est faux, mais c'est plus professionnel.   

Si vous arrivez à devenir une légende dans Dinotofu, félicitations. Si vous mourez contre les premiers ennemis, félicitations aussi, mais différemment. Si vous perdez contre un coffre, un piège ou votre propre confiance en vous, sachez que le jeu ne vous juge pas. Moi un peu, mais avec affection.   

## Notes de publication   

L’historique détaillé existe dans `CHANGELOG.md` en anglais et `CHANGELOG_FR.md` en français. Les README et fichiers de suivi restent centrés sur les informations utiles aux joueurs et au projet.   

