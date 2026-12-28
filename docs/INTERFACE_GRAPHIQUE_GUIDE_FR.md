# Dinotofu — Guide de l'interface graphique (Qt6)   

## État actuel   

L'ancien prototype HTML/CSS/Python (`tools/gui/`) a été retiré au profit d'une véritable application desktop native en **Qt6** (`src/gui_main.cpp`, `src/interface/qt/`, `styles/dinotofu.qss`).   

Ce qui est déjà fonctionnel dans `output/DinotofuGUI` (`make gui`) :   

- sélecteur de mode graphique au lancement (`ModeChoiceScreen`) avec logo officiel, lancement direct en Qt6 ou bascule propre vers le Terminal ;   
- gestion complète des comptes locaux branchée directement sur `SaveManager` (liste scrollable, recherche, création, import, export, suppression avec confirmation) ;   
- sélection de personnages, badges de difficulté / mort définitive / tournoi / altération / reprise de combat en cours, profil de compte avec onglets **Titres du compte** et **Tournois** ;   
- session de jeu complète (`GameSessionScreen`) exécutant le vrai moteur C++23 dans un thread dédié via un pont non-dupliqué (`GuiIoBridge`), avec HUD temps réel (PV, Mana, niveau, ville, bourse), grille d'options adaptative (1/2/3 colonnes), raccourcis clavier (`↑`/`↓`, `←`/`→`, `1..9`, `Entrée`), pagination unifiée et bouton constant **Menu rapide** hors combat.   

## Architecture et séparation des couches   

- `build/libdinotofu.a` : moteur C++23 commun (partagé entre le binaire terminal et le binaire Qt6) ;   
- `src/gui_main.cpp` et `src/interface/qt/` : couche desktop Qt6 strictement isolée du build terminal (`output/Dinotofu` reste 100 % sans dépendance Qt6) ;   
- `src/interface/qt/TerminalHandoff.{hpp,cpp}` : bascule propre vers le mode Terminal (code de sortie `42` avec `DINOTOFU_LAUNCHER_HANDOFF=1` pour les lanceurs, ou lancement direct en mode autonome) ;   
- `styles/dinotofu.qss` et `assets/fonts/` : thème visuel Qt6 et typographie ;   
- `include/interface/model/` : modèles de données neutres (`MenuScreen`, `GuiMenuSnapshot`, `CombatStateSnapshot`, `GuiSchemaVersion`).   

## Principes de conception de la cible complète   

1. **Moteur autoritaire** : le moteur C++ reste la seule source de vérité ; l'interface Qt6 ne doit jamais dupliquer les règles de combat, d'économie ou de sauvegarde.   
2. **Parité avec le Terminal** : toute information visible en terminal reste accessible en IG, et aucune information cachée (lore non découvert, identité de boss masquée, statistiques secrètes) ne doit être révélée par déduction visuelle.   
3. **Un seul écran principal actif** : menu/scène hors combat ou vue de combat active, sans empiler de panneaux redondants.   
4. **Lisibilité avant tout** : retours à la ligne propres, actions verrouillées expliquant leur vraie cause moteur, gains/pertes accompagnés de signes ou de texte (pas uniquement de couleur).   
5. **Terminal toujours prioritaire** : la version terminale reste le socle de référence jouable sur Linux et Windows.   

## Cibles visuelles futures par domaine   

- **Navigation et ville** : accès directs Combats, Exploration, Quêtes, PNJ notables, Lieux notables et bâtiments de ville cliquables (guilde, boutiques, coffre municipal indépendant par ville, auberge, forge, porte des remparts).   
- **Inventaire et commerce** : vue deux panneaux (liste cliquable + fiche d'inspection/comparaison), marqueurs Épinglé / Verrouillé / Suivi / Favori munitions, sélecteur de quantité interactif.   
- **Combat** : regroupement lisible des camps (joueur/alliés, invocations, ennemis), file d'initiative basée uniquement sur ce qui est connu, modes détaillé/concis et journal filtrable.   
- **Quêtes et registres** : suivi des objectifs parallèles et phases 2 sans spoiler les étapes futures, accès direct aux trois registres permanents (Bestiaire, Encyclopédie, Carnet de découvertes).   
- **Accessibilité** : taille d'interface réglable, réduction des animations et possibilité de désactiver les images décoratives.   

## Compilation locale   

```bash   
make gui       # Compile output/DinotofuGUI (requiert Qt6Widgets et moc)   
make run-gui   # Compile puis lance l'interface Qt6   
```   
