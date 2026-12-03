# Dinotofu — GitHub Releases, installateurs et lanceurs   

Ce guide explique comment distribuer et installer Dinotofu sans demander aux joueurs de compiler le projet.   

## Distribution par système d'exploitation   

Chaque release GitHub publie quatre archives. Les deux fichiers destinés aux joueurs commencent par **INSTALLER-DINOTOFU** :   

- `INSTALLER-DINOTOFU-WINDOWS-vX.YY.ZZ.zip` : installateur Windows + dossier `Documentation/` (fichiers `.txt` uniquement) ;   
- `INSTALLER-DINOTOFU-LINUX-vX.YY.ZZ.7z` : installateur Linux + dossier `Documentation/` (fichiers `.txt` uniquement) ;   
- `Dinotofu-Windows-vX.YY.ZZ-TECHNICAL-PAYLOAD.zip` et `Dinotofu-Linux-vX.YY.ZZ-TECHNICAL-PAYLOAD.7z` : payloads techniques complets téléchargés automatiquement par l'installateur et l'updater.   

Le pack installateur reste volontairement léger et sans spoilers développeur.   

## Installer ou mettre à jour depuis une release GitHub   

1. Ouvrir la dernière Release GitHub ;   
2. Télécharger `INSTALLER-DINOTOFU-WINDOWS-v*.zip` ou `INSTALLER-DINOTOFU-LINUX-v*.7z` ;   
3. Décompresser l'archive ;   
4. Lancer `INSTALLER-DINOTOFU.cmd` sous Windows ou `INSTALLER-DINOTOFU.sh` sous Linux ;   
5. L'installateur télécharge et met à jour le payload technique tout en préservant les sauvegardes existantes.   

## Lanceurs   

Le lancement par défaut utilise le **mode Terminal** (socle complet et jouable).   
Le mode graphique natif **Qt6** (`DinotofuGUI`, compilé localement via `make gui`) reste en cours de développement et propose un bouton dédié pour basculer directement vers le Terminal.   

## Logique de versionnage   

- Correction mineure : `patch` (`X.YY.ZZ`) ;   
- Ajout de contenu ou système compatible : version intermédiaire (`minor`) ;   
- Gros jalon modifiant profondément le socle : version majeure (`major`).   

Le schéma de sauvegarde (`SaveSchemaVersion`) et le checkpoint obligatoire (`VersionInfo::importantSaveUpdateVersion()`) évoluent indépendamment via `scripts/bump_version.py`.   

## Contrôles avant publication   

```bash   
make pre-push   
make gui   
./scripts/package_source_clean.sh   
```   

L'archive source ne doit jamais contenir `build/`, `output/`, d'exécutables, de caches locaux, de fichiers de reprise ou de données privées de sauvegarde.   
