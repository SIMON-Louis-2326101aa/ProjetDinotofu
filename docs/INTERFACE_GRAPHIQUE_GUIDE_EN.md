# Dinotofu — Graphical Interface Guide (Qt6)   

## Current Status   

The legacy HTML/CSS/Python prototype (`tools/gui/`) has been retired in favor of a native **Qt6** desktop application (`src/gui_main.cpp`, `src/interface/qt/`, `styles/dinotofu.qss`).   

What already works in `output/DinotofuGUI` (`make gui`):   

- main menu (account login/creation, options, direct Terminal handoff, quit);   
- full local account management wired directly to `SaveManager` (list, create, import, export, delete with confirmation);   
- **Interface graphique en production** screen at the end of the current flow, with an **Arrêter et passer à la version terminale** button (with no hidden game engine running in the background).   

## Architecture and Layer Isolation   

- `build/libdinotofu.a`: shared C++23 game engine linked by both the terminal binary and the Qt6 binary;   
- `src/gui_main.cpp` and `src/interface/qt/`: Qt6 desktop layer strictly isolated from the terminal build (`output/Dinotofu` has zero Qt6 dependencies);   
- `src/interface/qt/TerminalHandoff.{hpp,cpp}`: clean switch to Terminal mode (exit code `42` with `DINOTOFU_LAUNCHER_HANDOFF=1` for launchers, or direct launch when run standalone);   
- `styles/dinotofu.qss` and `assets/fonts/`: Qt6 stylesheet and typography;   
- `include/interface/model/`: display-neutral data contracts (`MenuScreen`, `GuiMenuSnapshot`, `CombatStateSnapshot`, `GuiSchemaVersion`).   

## Target Design Principles   

1. **Authoritative engine**: the C++ engine remains the single source of truth; the Qt6 UI must never duplicate combat, economy or save rules.   
2. **Terminal parity**: every gameplay fact available in Terminal must remain visible in the GUI, and no hidden data (undiscovered lore, masked boss identities, hidden stats) may leak visually.   
3. **Single active primary view**: either the current out-of-combat menu/scene or the active combat screen, without redundant side clutter.   
4. **Readability first**: clean word wrapping, locked actions displaying their real engine reason, and stat deltas pairing signs/text with color.   
5. **Terminal stays primary**: Terminal mode remains the playable baseline on both Linux and Windows.   

## Planned Visual Domains   

- **World and cities**: direct access to Combat, Exploration, Quests, Notable NPCs, Notable Locations and clickable city buildings (guild, shops, per-city independent vault, inn, smithy, city gate).   
- **Inventory and trade**: two-pane layout (clickable list + inspection/comparison pane), Pinned / Locked / Tracked / Favorite ammo states and interactive quantity selector.   
- **Combat**: grouped unit lists (player/allies, summons, enemies), initiative display limited strictly to known information, detailed/concise combat modes and filterable log.   
- **Quests and registers**: parallel objectives and phase-2 tracking without spoiling future steps, plus direct access to the three permanent registers (Bestiary, Encyclopedia, Discovery Journal).   
- **Accessibility**: adjustable UI scaling, reduced animations and optional toggle for decorative imagery.   

## Local Build   

```bash   
make gui       # Build output/DinotofuGUI (requires Qt6Widgets and moc)   
make run-gui   # Build and launch the Qt6 interface   
```   
