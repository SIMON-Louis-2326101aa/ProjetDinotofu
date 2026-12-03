# Dinotofu Pixel-Art Visual Bible   

## Purpose   

Prepare future visual assets for the native Qt6 graphical interface without generating them prematurely. This document sets the visual and functional contract for cities, buildings, biomes, roads, events, bosses and portraits.   

## Core Principles   

- **Style**: readable pixel art, medieval fantasy with D&D/anime accents.   
- **Gameplay priority**: playable mechanics and fixes always come before visual polish.   
- **Supplementary layer only**: artwork enhances atmosphere and readability without ever being the sole source of information (costs, conditions, dangers, distances, rewards, stocks and consequences always stay written in text).   
- **Terminal**: never displays gameplay imagery and cannot enable it.   
- **Qt6 GUI**: images remain optional and toggleable in settings.   
- **No fake placeholders**: until a validated asset exists, show a clean layout or text description rather than invented filler art.   

## Planned Formats   

- **City hub**: wide scene with named buildings clickable only when the service truly exists (clearly marked closed, guarded or locked otherwise).   
- **Exploration map**: biome-based map with clickable locations; undiscovered places stay greyed/foggy without revealing their exact names.   
- **Two-stage exploration**: travel background (origin city -> road -> biome, including night-closed roads and guarded night convoys), followed by a location-specific background.   
- **Events and quests**: small illustrations reserved for notable or rare encounters (broken bridge, stalled convoy, abandoned camp, traveling merchant, delegated mission board).   
- **Bosses and NPCs**: dedicated portraits for major bosses and recurring NPCs; elite encounters must remain immediately legible in text.   

## Major City Visual Identities   

- **Valebrume**: fortified village under reconstruction (simple ramparts, timber, stone, light mist, soft greens).   
- **Rocheveille**: vertical mining city (heavy forges, rails, mine lift, stone grey, forge orange, cold iron).   
- **Port-Lanterne**: damp merchant port (quays, bridges, lanterns, arched markets, misty blue, lantern gold, wet wood).   
- **Lys-de-Givre**: cold arcane city (sanctuary, northern gate, frost, blue stained glass, ice blue, white, subtle lunar violet).   

## Accessibility and Comfort   

- Adjustable UI scaling and reduced-animation option.   
- Never rely solely on red/green colors: always pair with `+`, `-`, arrows or text labels.   
- Interior backdrops stay behind text layers; text contrast always takes priority.   

## Naming Convention for Future Assets   

- `city_<id>_hub.png`   
- `city_<id>_building_<building_id>.png`   
- `route_<origin>_<destination>_<route_type>.png`   
- `biome_<biome_id>_map.png`   
- `place_<place_id>_background.png`   
- `event_<event_id>_illustration.png`   
- `boss_<boss_id>_portrait.png`   
- `npc_<npc_id>_portrait.png`   

## Active Official Branding (`assets/branding/`)   

- `dinotofu_logo.png` / `dinotofu_site_logo.png`: primary logos (the dino-tofu mascot fits the title logo).   
- `dinotofu_banner.png` / `dinotofu_intro_cover.png`: banners and wide screens showcasing the races and characters of the world (not a party of tiny playable dinotofus).   
- `dinotofu_launcher_graphical.*` and `dinotofu_launcher_terminal.*`: dedicated shortcut icons for Windows (`.ico`) and Linux (`_512.png`).   
