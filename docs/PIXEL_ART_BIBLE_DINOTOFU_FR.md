# Bible visuelle pixel-art Dinotofu   

## Objectif   

Préparer les futurs assets visuels de l'interface graphique Qt6 sans les produire prématurément. Ce document fixe le contrat esthétique et fonctionnel pour les villes, bâtiments, biomes, routes, événements, boss et portraits.   

## Principes généraux   

- **Style** : pixel-art lisible, médiéval-fantasy avec touches D&D/anime.   
- **Priorité gameplay** : la lisibilité et les corrections jouables passent toujours avant le visuel.   
- **Couche supplémentaire uniquement** : les images enrichissent l'ambiance sans jamais devenir la seule source d'information (coûts, conditions, dangers, distances, récompenses, stocks et conséquences restent toujours écrits).   
- **Terminal** : aucune image affichée, jamais activable en mode terminal.   
- **IG Qt6** : images optionnelles et désactivables dans les paramètres.   
- **Pas de faux assets** : tant qu'un asset validé n'existe pas, afficher une vue sobre ou une description plutôt qu'une image inventée.   

## Formats prévus   

- **Hub de ville** : grande image horizontale avec bâtiments nommés et cliquables uniquement si le service existe vraiment (marqué fermé/gardé/inaccessible si verrouillé).   
- **Carte d'exploration** : grande carte par biomes et lieux cliquables ; les lieux inconnus restent grisés/enfumés sans révéler leur nom.   
- **Exploration en deux temps** : fond de trajet (ville de départ -> route -> biome, y compris routes fermées de nuit et convois gardés nocturnes), puis fond propre au lieu choisi.   
- **Événements et quêtes** : petites illustrations réservées aux événements marquants ou rares (pont cassé, convoi bloqué, camp abandonné, marchand ambulant, comptoir de missions déléguées).   
- **Boss et PNJ** : portraits dédiés pour les boss majeurs et PNJ récurrents ; les rencontres élites doivent rester immédiatement lisibles dans le texte.   

## Identité visuelle des grandes villes   

- **Valebrume** : village fortifié en reconstruction (remparts simples, bois, pierre, brume légère, verts doux).   
- **Rocheveille** : ville minière verticale (forges lourdes, rails, ascenseur de mine, gris pierre, orange forge, fer froid).   
- **Port-Lanterne** : ville marchande humide (quais, ponts, lanternes, marché sous les arches, bleu brume, jaune lanterne, bois humide).   
- **Lys-de-Givre** : ville froide et magique (sanctuaire, porte nord, givre, vitraux bleus, bleu glacé, blanc, violet lunaire discret).   

## Accessibilité et confort   

- Taille d'interface réglable et réduction des animations.   
- Ne jamais dépendre uniquement du rouge/vert : toujours accompagner de `+`, `-`, flèches ou libellés.   
- Les fonds d'intérieurs restent derrière le texte ; la lisibilité du panneau de texte reste prioritaire.   

## Convention de nommage des futurs assets   

- `city_<id>_hub.png`   
- `city_<id>_building_<building_id>.png`   
- `route_<origin>_<destination>_<route_type>.png`   
- `biome_<biome_id>_map.png`   
- `place_<place_id>_background.png`   
- `event_<event_id>_illustration.png`   
- `boss_<boss_id>_portrait.png`   
- `npc_<npc_id>_portrait.png`   

## Branding officiel actif (`assets/branding/`)   

- `dinotofu_logo.png` / `dinotofu_site_logo.png` : logos principaux (la mascotte dino-tofu convient au logo titre).   
- `dinotofu_banner.png` / `dinotofu_intro_cover.png` : bannières et écrans larges représentant les races et personnages du monde (pas une équipe de petits dinotofus jouables).   
- `dinotofu_launcher_graphical.*` et `dinotofu_launcher_terminal.*` : icônes dédiées aux raccourcis Windows (`.ico`) et Linux (`_512.png`).   
