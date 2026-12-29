// EN: SaveJsonCodec.hpp declares JSON serialization, filesystem, and item-reconstruction helpers shared by the save modules.
// FR: SaveJsonCodec.hpp déclare les outils de sérialisation JSON, d'accès fichiers et de reconstruction d'objets partagés par la sauvegarde.

#ifndef DINOTOFU_SAVE_JSON_CODEC_HPP
#define DINOTOFU_SAVE_JSON_CODEC_HPP

#include "character/CharacterRace.hpp"
#include "core/AppPaths.hpp"
#include "item/armor/Armor.hpp"
#include "item/armor/ArmorType.hpp"
#include "item/consumable/Consumable.hpp"
#include "item/weapon/Weapon.hpp"
#include "item/weapon/WeaponType.hpp"
#include "progression/DifficultyMode.hpp"
#include "save/SaveManager.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace SaveJsonCodec
{
    // EN: Root directory holding accounts, playable/dead characters, bestiary, and exports.
    // FR: Dossier racine contenant les comptes, personnages vivants/morts, bestiaire et exports.
    inline const std::string SAVE_ROOT = AppPaths::savesRoot();

    // EN: Escapes quotes and backslashes before writing a string into a JSON field.
    // FR: Échappe les guillemets et antislashs avant d'écrire une chaîne dans un champ JSON.
    std::string escapeJson(const std::string& value);

    // EN: Reads a whole text file into memory (returns empty string if unavailable).
    // FR: Lit entièrement un fichier texte en mémoire (renvoie une chaîne vide si inaccessible).
    std::string readFileContent(const std::string& path);

    // EN: Formats a filesystem timestamp into a readable DD/MM/YYYY HH:MM string.
    // FR: Formate un horodatage système en date lisible JJ/MM/AAAA HH:MM.
    std::string formatLastActivityText(const std::filesystem::file_time_type& fileTime);
    std::string formatLastActivityText(const std::string& path);

    // EN: Writes text content to disk and flushes the stream.
    // FR: Écrit le contenu texte sur disque et vide le tampon d'écriture.
    bool writeFileContent(const std::string& path, const std::string& content);

    // EN: Updates or inserts a boolean or string JSON field in a save document.
    // FR: Met à jour ou insère un champ JSON booléen ou chaîne dans un fichier de sauvegarde.
    std::string withJsonBooleanField(const std::string& content, const std::string& key, bool value);
    std::string withJsonStringField(const std::string& content, const std::string& key, const std::string& value, bool insideCharacter);

    // EN: Copies an existing save file to <path>.bak before overwriting it.
    // FR: Copie une sauvegarde existante vers <chemin>.bak avant de l'écraser.
    void createBackupIfSaveExists(const std::string& path);

    // EN: Extracts typed fields and object arrays from a save JSON payload.
    // FR: Extrait les champs typés et tableaux d'objets d'un document JSON de sauvegarde.
    std::string extractStringValue(const std::string& content, const std::string& key, const std::string& fallback);
    int extractIntValue(const std::string& content, const std::string& key, int fallback);
    long long extractLongLongValue(const std::string& content, const std::string& key, long long fallback);
    bool extractBoolValue(const std::string& content, const std::string& key, bool fallback);
    std::vector<std::string> extractObjectsFromArray(const std::string& content, const std::string& key);
    std::vector<std::string> extractNamedStringObjectsFromArray(const std::string& content, const std::string& key);
    std::vector<AccountUnlockedTitleInfo> extractAccountTitleObjects(const std::string& content);
    std::string withJsonAccountTitleArrayField(const std::string& content, const std::vector<AccountUnlockedTitleInfo>& values);
    std::vector<AccountTournamentTitleInfo> extractAccountTournamentTitleObjects(const std::string& content);
    std::string withJsonAccountTournamentTitleArrayField(const std::string& content, const std::vector<AccountTournamentTitleInfo>& values);
    std::vector<std::string> extractAccountGuildExamPassedCharacters(const std::string& content);
    std::string withJsonAccountGuildExamPassedArrayField(const std::string& content, const std::vector<std::string>& values);
    std::vector<std::string> extractAccountGiftTokens(const std::string& content);
    std::string withJsonAccountGiftTokensArrayField(const std::string& content, const std::vector<std::string>& values);

    // EN: Serializes and reconstructs weapons, armors, consumables, durability, difficulty, and races.
    // FR: Sérialise et reconstruit les armes, armures, consommables, durabilités, difficultés et races.
    std::string weaponTypeToSaveText(WeaponType type);
    WeaponType weaponTypeFromSaveText(const std::string& value);
    std::string armorTypeToSaveText(ArmorType type);
    ArmorType armorTypeFromSaveText(const std::string& value);
    Weapon weaponFromName(const std::string& name);
    Armor armorFromName(const std::string& name);
    Consumable consumableFromName(const std::string& name);
    void applySavedWeaponDurability(Weapon& weapon, int savedDurability);
    void applySavedArmorDurability(Armor& armor, int savedDurability);
    std::string normalizeText(const std::string& value);
    DifficultyMode difficultyFromText(const std::string& value);
    std::string difficultyToText(DifficultyMode difficulty);
    CharacterRace raceFromText(const std::string& value);
}

#endif
