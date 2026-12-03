# Dinotofu — GitHub Releases, Installers and Launchers   

This guide explains how Dinotofu is distributed and installed without requiring players to compile the project manually.   

## Per-OS Distribution   

Each GitHub Release publishes four archives. The two player-facing packages start with **INSTALLER-DINOTOFU**:   

- `INSTALLER-DINOTOFU-WINDOWS-vX.YY.ZZ.zip`: Windows installer + `Documentation/` folder (`.txt` files only);   
- `INSTALLER-DINOTOFU-LINUX-vX.YY.ZZ.7z`: Linux installer + `Documentation/` folder (`.txt` files only);   
- `Dinotofu-Windows-vX.YY.ZZ-TECHNICAL-PAYLOAD.zip` and `Dinotofu-Linux-vX.YY.ZZ-TECHNICAL-PAYLOAD.7z`: full technical game payloads downloaded automatically by the installer and updater.   

Installer packs stay intentionally small and free of developer spoilers.   

## Installing or Updating from a GitHub Release   

1. Open the latest GitHub Release;   
2. Download `INSTALLER-DINOTOFU-WINDOWS-v*.zip` or `INSTALLER-DINOTOFU-LINUX-v*.7z`;   
3. Extract the archive;   
4. Run `INSTALLER-DINOTOFU.cmd` on Windows or `INSTALLER-DINOTOFU.sh` on Linux;   
5. The installer downloads and updates the technical payload while preserving existing saves.   

## Launchers   

Default startup uses **Terminal mode** (the complete playable foundation).   
The native **Qt6** graphical interface (`DinotofuGUI`, built locally via `make gui`) is still under development and includes a dedicated button to hand off cleanly to Terminal mode.   

## Versioning Rules   

- Small fix: `patch` (`X.YY.ZZ`);   
- Compatible feature or content addition: `minor`;   
- Major foundational milestone: `major`.   

The save schema (`SaveSchemaVersion`) and mandatory checkpoint (`VersionInfo::importantSaveUpdateVersion()`) are managed independently through `scripts/bump_version.py`.   

## Pre-Publish Checks   

```bash   
make pre-push   
make gui   
./scripts/package_source_clean.sh   
```   

Source archives must never include `build/`, `output/`, compiled binaries, local caches, resume notes or private save data.   
