# Dinotofu — Cheat Codes and `SYSTEM CALL`   

Cheat codes are here for testing, sandbox fun, experimenting or getting unstuck. They are completely optional and have zero effect if you never use them.   

See also the French version: [CHEATS_DINOTOFU_FR.md](./CHEATS_DINOTOFU_FR.md).   

---   

## 1. General Rules and "Altered" Status   

- All standard codes are **case-insensitive**.   
- Almost every cheat permanently marks the character as **Altered** (`Altéré`) upon first accepted use.   
- Even when a specific cheat effect can later be toggled off, the **Altered** status stays permanently on that character.   
- Used codes are recorded in the character's sheet/statistics log.   

### Consequences of Altered Status   

- The character keeps all titles unlocked **before** becoming Altered, and the account keeps its previously earned legitimate trophies.   
- An Altered character can no longer unlock new normal titles or add legitimate trophies to the account collection.   
- **Intentional exception**: the first alteration grants the special title **"On ne dira rien..."** to both character and account (the only cheat-obtained account trophy, never required for ultimate completion).   
- An Altered character cannot join real PvP or trade real resources with other characters.   
- In **Permanent Death (Lethal)** mode, altering cheats are rejected and may trigger a temporary penalty.   
- Certain major entities in the world may react if you abuse alterations.   

### Non-Altering Exceptions   

- A few secret creator notes or in-world protocols do not mark the character as Altered (`Altered: No` in the tables below).   

---   

## 2. Known Codes by Category   

### Survival, Comfort and Recovery   

| Code | Effect | Reusable | Altered |   
| :--- | :--- | :---: | :---: |   
| `idontwanttodie` | God mode: HP loss is blocked. | No | Yes |   
| `infinituseforeverything` | Consumables are no longer depleted on use. | No | Yes |   
| `bedrockequipment` | Equipment becomes indestructible. | No | Yes |   
| `myweaponandnotother` | Equipment can no longer be stolen or lost. | No | Yes |   
| `nottoday` | Full HP and mana restore, clearing major negative combat statuses. | Yes | Yes |   
| `thatsalotofpower` | Boosts existing combat power by 25% (does not grant mana awakening or martial mastery). | No | Yes |   
| `fearmeinstead` | Grants artificial fear/panic resistance and unlocks *Steady Guard*. | No | Yes |   
| `onemorechance` | Rearms one extra lethal spirit-resistance attempt. | Yes | Yes |   
| `helpmerefundmyaction` | Undoes an accidental action or sale (**strict limit: 3 times per character**). | Yes (max 3) | Yes |   

### Progression, Economy and Shortcuts   

| Code | Effect | Reusable | Altered |   
| :--- | :--- | :---: | :---: |   
| `givemesomegolds` | Grants between 100 and 1,000 gold coins. | Yes | Yes |   
| `givemealevel` | Grants one level. | Yes | Yes |   
| `skipalllevels` | Jumps the character straight to maximum level. | No | Yes |   
| `skipallstory` | Unlocks story and bestiary knowledge covered by this code (does not unlock account titles). | No | Yes |   
| `switchmyclassandweapon` | Changes class and provides progression-matched gear. | No | Yes |   
| `fillmypocket` | Adds 1 to 5 units of several ordinary materials (monsters, ores, plants, arcane). Never grants unique, quest or boss items. | Yes | Yes |   
| `whatdebt` | Artificially clears active guild overdraft and loan without paying (grants no good-payer credit history). | Yes | Yes |   
| `justanotherday` | Advances the world by one full day with normal time consequences. | Yes | Yes |   
| `everybodylovesme` | Artificially boosts positive local reputation. | Yes | Yes |   
| `trustmebro` | Artificially sets loyalty/trust to maximum. | No | Yes |   
| `icanfeelit` | Registers an artificial mana awakening and restores mana. | No | Yes |   
| `bornforit` | Grants an artificial martial baseline and unlocks *Inner Mantra*. | No | Yes |   
| `fuckgrindinggimifight` | Anti-grind shortcut opening special arena fights and revealing non-final bosses in the registry. | No | Yes |   

### Fun and Chaos   

| Code | Effect | Reusable | Altered |   
| :--- | :--- | :---: | :---: |   
| `iamnotgoblinfood` | Goblins fear the character in an upcoming encounter. | No | Yes |   
| `letmecook` | Temporary critical-chance bonus. | No | Yes |   
| `whereismyplotarmor` | Temporary anti-death blessing. | No | Yes |   
| `luckytofu` | Enables artificial luck (never unlocks legitimate luck titles). | No | Yes |   
| `oopsallbosses` | Reveals/unlocks all currently cataloged bosses in the registry. | No | Yes |   
| `randomizemyfate` | Randomly reassigns class, weapon and inventory. | No | Yes |   
| `resetmycharacter` | Resets or destroys and recreates the current character (be careful). | No | Yes |   

### Secrets and Easter Eggs   

| Code | Effect | Reusable | Altered |   
| :--- | :--- | :---: | :---: |   
| `1302313` | Personal message from the creator. | No | **No** |   
| `talktothedev` | Secret developer note. | No | **No** |   
| `13023131302313` | Full HP/mana heal followed by an armed execution on the next ordinary hostile target actually attacked (bosses keep their own rules). | No | Yes |   

> Other hidden in-world protocols or secret codes may exist in the game. No spoilers here — discover them by playing.   

---   

## 3. `SYSTEM CALL` and `generate` Commands   

### How to Open It   

- Enter the code `system_call` to open the dedicated console.   
- The screen intentionally shows only `SYSTEM CALL` and a `>` prompt — no help text, no menu and no autocomplete.   
- Type `exit`, `quit`, `back` or press Enter on an empty line to leave.   

### How Item Generation Works   

- Generation commands (`generate_*`) are **pure item giving**: once wired into the engine, they let you look up IDs for an item category and spawn a specific item by its ID.   
- Any generated item **always** marks the character as **Altered**, even if used to replace a lost, broken or accidentally sold item (use `helpmerefundmyaction` instead to undo a mistake).   
- Hidden `generate_*` subcommands are added progressively across updates and are **intentionally not listed here**.   

### Dummy Example (Intentionally Useless Item)   

```text   
> generate_<category>_element   
> generate_id0000000000   
-> Dummy example: "Bent Wooden Spoon" (completely useless joke item)   
```   

As for the real commands, available categories and useful item IDs: no handout list here. It is literally item giving, so explore, experiment and share your discoveries with other players online!   
