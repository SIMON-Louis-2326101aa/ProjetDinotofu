// EN: SavePackageTransfer.cpp handles save backups, character death archiving, deletion, ownership transfers, and export/import packages.
// FR: SavePackageTransfer.cpp gère les sauvegardes de sécurité, l'archivage des morts, suppressions, transferts et exports/imports de comptes.

#include "save/SaveManager.hpp"
#include "combat/CombatResumeSystem.hpp"
#include "save/SaveJsonCodec.hpp"
#include "core/VersionInfo.hpp"
#include "diagnostic/RuntimeLog.hpp"

#include <cctype>
#include <filesystem>
#include <fstream>
#include <utility>
#include <vector>

using namespace SaveJsonCodec;

bool SaveManager::createImportantUpdateBackup(
    const CharacterSaveSummary& summary,
    std::string& backupDirectory
)
{
    backupDirectory.clear();

    try
    {
        if (summary.path.empty() || !std::filesystem::exists(summary.path))
        {
            return false;
        }

        const std::string checkpointVersion = VersionInfo::importantSaveUpdateVersion();
        const std::string safeAccount = buildSafeFileName(summary.accountName);
        const std::string safeCharacter = buildSafeFileName(summary.characterName);
        const std::string root = SAVE_ROOT
            + "/update_backups/V" + checkpointVersion
            + "/" + safeAccount;

        std::filesystem::create_directories(root);
        backupDirectory = root;

        const std::string characterBackup = root + "/" + safeCharacter + "__before_V" + checkpointVersion + ".json";
        if (!std::filesystem::exists(characterBackup))
        {
            std::filesystem::copy_file(summary.path, characterBackup, std::filesystem::copy_options::none);
        }

        const std::string accountSource = getAccountSavePath(summary.accountName);
        const std::string accountBackup = root + "/account__before_V" + checkpointVersion + ".json";
        if (std::filesystem::exists(accountSource) && !std::filesystem::exists(accountBackup))
        {
            std::filesystem::copy_file(accountSource, accountBackup, std::filesystem::copy_options::none);
        }

        const std::string manifestPath = root + "/checkpoint.txt";
        if (!std::filesystem::exists(manifestPath))
        {
            std::ofstream manifest(manifestPath);
            if (manifest.is_open())
            {
                manifest << "Dinotofu important save checkpoint\n";
                manifest << "targetVersion=V" << checkpointVersion << "\n";
                manifest << "character=" << summary.characterName << "\n";
                manifest << "account=" << summary.accountName << "\n";
                manifest << "lastAdaptedVersion=V" << summary.lastAdaptedVersion << "\n";
                manifest << "source=" << summary.path << "\n";
                manifest << "policy=pre_update_backup_never_overwritten\n";
            }
        }

        return std::filesystem::exists(characterBackup);
    }
    catch (...)
    {
        backupDirectory.clear();
        return false;
    }
}

bool SaveManager::movePlayableCharacterToDead(
    const std::string& accountName,
    const std::string& characterName
)
{
    if (!ensureSaveDirectories())
    {
        return false;
    }

    std::string sourcePath = getCharacterSavePath(accountName, characterName);
    std::string destinationPath = SAVE_ROOT
        + "/characters/dead/"
        + buildSafeFileName(accountName)
        + "__"
        + buildSafeFileName(characterName)
        + "__dead.json";

    try
    {
        if (!std::filesystem::exists(sourcePath))
        {
            return false;
        }

        std::filesystem::copy_file(
            sourcePath,
            destinationPath,
            std::filesystem::copy_options::overwrite_existing
        );

        std::filesystem::remove(sourcePath);
        return true;
    }
    catch (const std::exception& ex)
    {
        RuntimeLog::recordWarning("SaveManager::movePlayableCharacterToDead", ex.what());
        return false;
    }
    catch (...)
    {
        RuntimeLog::recordWarning("SaveManager::movePlayableCharacterToDead", "Erreur inconnue lors de l'archivage d'un personnage mort.");
        return false;
    }
}

bool SaveManager::deletePlayableCharacter(const CharacterSaveSummary& summary)
{
    if (!ensureSaveDirectories())
    {
        return false;
    }

    try
    {
        if (summary.path.empty() || !std::filesystem::exists(summary.path))
        {
            return false;
        }

        const bool removed = std::filesystem::remove(summary.path);
        if (removed)
        {
            // Also purge any pending active combat checkpoint so recreating a character with the same name never resumes a stale fight.
            CombatResumeSystem::clearPendingCombat(summary.accountName, summary.characterName);
        }
        return removed;
    }
    catch (const std::exception& ex)
    {
        RuntimeLog::recordWarning("SaveManager::deletePlayableCharacter", ex.what());
        return false;
    }
    catch (...)
    {
        RuntimeLog::recordWarning("SaveManager::deletePlayableCharacter", "Erreur inconnue lors de la suppression d'un personnage.");
        return false;
    }
}

bool SaveManager::deleteAccountAndLinkedCharacters(const std::string& accountName)
{
    if (!ensureSaveDirectories())
    {
        return false;
    }

    bool success = true;
    std::string safeAccount = buildSafeFileName(accountName);
    std::string accountPrefix = safeAccount + "__";

    std::vector<std::string> foldersToClean = {
        SAVE_ROOT + "/characters/playable",
        SAVE_ROOT + "/characters/dead",
        SAVE_ROOT + "/bestiary",
        SAVE_ROOT + "/materials",
        SAVE_ROOT + "/active_combats"
    };

    try
    {
        for (const std::string& folder : foldersToClean)
        {
            if (!std::filesystem::exists(folder))
            {
                continue;
            }

            for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(folder))
            {
                if (!entry.is_regular_file())
                {
                    continue;
                }

                std::string fileName = entry.path().filename().string();

                if (fileName.rfind(accountPrefix, 0) == 0 || fileName.rfind(safeAccount + ".", 0) == 0)
                {
                    if (!std::filesystem::remove(entry.path()))
                    {
                        success = false;
                    }
                }
            }
        }

        std::string accountPath = getAccountSavePath(accountName);

        if (std::filesystem::exists(accountPath))
        {
            if (!std::filesystem::remove(accountPath))
            {
                success = false;
            }
        }

        return success;
    }
    catch (...)
    {
        return false;
    }
}


bool SaveManager::exportAccountPackage(const std::string& accountName, std::string& exportedPath)
{
    exportedPath.clear();

    if (!ensureSaveDirectories())
    {
        return false;
    }

    std::string safeAccount = buildSafeFileName(accountName);
    std::string accountPath = getAccountSavePath(accountName);

    if (!std::filesystem::exists(accountPath))
    {
        return false;
    }

    std::string packageRoot = SAVE_ROOT + "/exported_accounts/" + safeAccount + "_dinotofu_account";

    try
    {
        const std::string accountPrefix = safeAccount + "__";
        const std::vector<std::pair<std::string, std::string>> folders = {
            {SAVE_ROOT + "/characters/playable", packageRoot + "/characters/playable"},
            {SAVE_ROOT + "/characters/dead", packageRoot + "/characters/dead"},
            {SAVE_ROOT + "/bestiary", packageRoot + "/bestiary"},
            {SAVE_ROOT + "/materials", packageRoot + "/materials"}
        };

        // Garde-fou anti-perte : vérifie s'il existe réellement des fichiers locaux à transférer
        // et ne supprime JAMAIS un export précédent qui contiendrait déjà les personnages déplacés !
        bool hasLocalLinkedFiles = false;
        for (const auto& folderPair : folders)
        {
            if (!std::filesystem::exists(folderPair.first)) continue;
            for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(folderPair.first))
            {
                if (!entry.is_regular_file()) continue;
                const std::string fileName = entry.path().filename().string();
                if (fileName.rfind(accountPrefix, 0) == 0 || fileName.rfind(safeAccount + ".", 0) == 0)
                {
                    hasLocalLinkedFiles = true;
                    break;
                }
            }
            if (hasLocalLinkedFiles) break;
        }

        auto directoryHasFiles = [](const std::string& dir) {
            if (!std::filesystem::exists(dir)) return false;
            for (const auto& entry : std::filesystem::directory_iterator(dir))
            {
                if (entry.is_regular_file()) return true;
            }
            return false;
        };

        const bool existingExportHasCharacters =
            directoryHasFiles(packageRoot + "/characters/playable")
            || directoryHasFiles(packageRoot + "/characters/dead");

        if (existingExportHasCharacters && !hasLocalLinkedFiles)
        {
            // Un export précédent contient déjà les personnages déplacés et il n'y a plus rien en local :
            // refuser un second export évite d'écraser l'archive avec un dossier vide.
            return false;
        }

        std::filesystem::create_directories(packageRoot + "/accounts");
        std::filesystem::create_directories(packageRoot + "/characters/playable");
        std::filesystem::create_directories(packageRoot + "/characters/dead");
        std::filesystem::create_directories(packageRoot + "/bestiary");
        std::filesystem::create_directories(packageRoot + "/materials");

        // EN: Local account remains visible while its characters and linked data travel in the export package.
        // FR: Le compte local reste visible, mais ses personnages et données liées partent en voyage.
        std::filesystem::copy_file(
            accountPath,
            packageRoot + "/accounts/" + safeAccount + ".json",
            std::filesystem::copy_options::overwrite_existing
        );

        for (const auto& folderPair : folders)
        {
            if (!std::filesystem::exists(folderPair.first))
            {
                continue;
            }

            for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(folderPair.first))
            {
                if (!entry.is_regular_file())
                {
                    continue;
                }

                std::string fileName = entry.path().filename().string();

                if (fileName.rfind(accountPrefix, 0) == 0 || fileName.rfind(safeAccount + ".", 0) == 0)
                {
                    std::string destination = folderPair.second + "/" + fileName;

                    if (std::filesystem::exists(destination))
                    {
                        std::filesystem::remove(destination);
                    }

                    std::filesystem::rename(entry.path(), destination);
                }
            }
        }

        std::ofstream manifest(packageRoot + "/LISEZ_MOI_IMPORT.txt");
        if (manifest.is_open())
        {
            manifest << "Export Dinotofu du compte : " << accountName << "\n";
            manifest << "Mode transfert : les personnages et données liées ont été retirés de cette installation.\n";
            manifest << "Le compte local reste présent, mais il peut être vide si tous ses personnages sont partis.\n";
            manifest << "Copie ce dossier sur clé USB puis importe-le depuis le menu des comptes.\n";
        }

        exportedPath = packageRoot;
        return true;
    }
    catch (...)
    {
        return false;
    }
}


bool SaveManager::transferCharacterOwnership(const CharacterSaveSummary& summary, const std::string& targetAccountName)
{
    if (!ensureSaveDirectories())
    {
        return false;
    }

    if (targetAccountName.empty() || summary.path.empty() || !std::filesystem::exists(summary.path))
    {
        return false;
    }

    if (buildSafeFileName(targetAccountName) == buildSafeFileName(summary.accountName))
    {
        return false;
    }

    std::string safeTargetAccount = buildSafeFileName(targetAccountName);
    std::string safeCharacter = buildSafeFileName(summary.characterName);
    std::string destination = SAVE_ROOT + "/characters/playable/" + safeTargetAccount + "__" + safeCharacter + ".json";

    if (std::filesystem::exists(destination))
    {
        return false;
    }

    try
    {
        saveAccountSnapshot(targetAccountName);

        std::string content = readFileContent(summary.path);
        if (content.empty())
        {
            return false;
        }

        std::string creator = extractStringValue(content, "creatorAccount", summary.creatorAccountName.empty() ? summary.accountName : summary.creatorAccountName);
        if (creator.empty())
        {
            creator = summary.accountName;
        }

        content = withJsonStringField(content, "account", targetAccountName, false);
        content = withJsonStringField(content, "creatorAccount", creator, false);
        content = withJsonStringField(content, "currentOwnerAccount", targetAccountName, false);
        content = withJsonStringField(content, "creatorAccount", creator, true);
        content = withJsonStringField(content, "currentOwnerAccount", targetAccountName, true);
        content = withJsonStringField(content, "lastTransferNote", "Maitrise transferee de maniere irreversible vers " + targetAccountName, true);

        if (!writeFileContent(destination, content))
        {
            return false;
        }

        std::filesystem::remove(summary.path);
        return true;
    }
    catch (...)
    {
        return false;
    }
}

bool SaveManager::exportCharacterPackage(const CharacterSaveSummary& summary, std::string& exportedPath)
{
    exportedPath.clear();

    if (!ensureSaveDirectories())
    {
        return false;
    }

    if (summary.path.empty() || !std::filesystem::exists(summary.path))
    {
        return false;
    }

    std::string safeAccount = buildSafeFileName(summary.accountName);
    std::string safeCharacter = buildSafeFileName(summary.characterName);
    std::string accountPath = getAccountSavePath(summary.accountName);
    std::string packageRoot = SAVE_ROOT + "/exported_accounts/" + safeAccount + "__" + safeCharacter + "_dinotofu_character";

    try
    {
        if (std::filesystem::exists(packageRoot))
        {
            std::filesystem::remove_all(packageRoot);
        }

        std::filesystem::create_directories(packageRoot + "/accounts");
        std::filesystem::create_directories(packageRoot + "/characters/playable");
        std::filesystem::create_directories(packageRoot + "/characters/dead");
        std::filesystem::create_directories(packageRoot + "/bestiary");
        std::filesystem::create_directories(packageRoot + "/materials");

        if (std::filesystem::exists(accountPath))
        {
            std::filesystem::copy_file(
                accountPath,
                packageRoot + "/accounts/" + safeAccount + ".json",
                std::filesystem::copy_options::overwrite_existing
            );
        }

        std::string destination = packageRoot + "/characters/playable/" + std::filesystem::path(summary.path).filename().string();

        if (std::filesystem::exists(destination))
        {
            std::filesystem::remove(destination);
        }

        // Le personnage quitte vraiment cette installation : pas de duplication locale.
        std::filesystem::rename(summary.path, destination);

        std::ofstream manifest(packageRoot + "/LISEZ_MOI_IMPORT.txt");
        if (manifest.is_open())
        {
            manifest << "Export Dinotofu du personnage : " << summary.characterName << "\n";
            manifest << "Compte d'origine : " << summary.accountName << "\n";
            manifest << "Mode voyage : le personnage a été retiré du compte local.\n";
            manifest << "Importe ce dossier depuis le menu des comptes pour le récupérer.\n";
        }

        exportedPath = packageRoot;
        return true;
    }
    catch (...)
    {
        return false;
    }
}


bool SaveManager::exportCharacterClonePackage(const CharacterSaveSummary& summary, std::string& exportedPath)
{
    exportedPath.clear();

    if (!ensureSaveDirectories())
    {
        return false;
    }

    if (summary.path.empty() || !std::filesystem::exists(summary.path))
    {
        return false;
    }

    std::string safeAccount = buildSafeFileName(summary.accountName);
    std::string safeCharacter = buildSafeFileName(summary.characterName);
    std::string accountPath = getAccountSavePath(summary.accountName);
    std::string packageRoot = SAVE_ROOT + "/exported_accounts/" + safeAccount + "__" + safeCharacter + "_dinotofu_clone";

    try
    {
        if (std::filesystem::exists(packageRoot))
        {
            std::filesystem::remove_all(packageRoot);
        }

        std::filesystem::create_directories(packageRoot + "/accounts");
        std::filesystem::create_directories(packageRoot + "/characters/playable");
        std::filesystem::create_directories(packageRoot + "/characters/dead");
        std::filesystem::create_directories(packageRoot + "/bestiary");
        std::filesystem::create_directories(packageRoot + "/materials");

        if (std::filesystem::exists(accountPath))
        {
            std::filesystem::copy_file(
                accountPath,
                packageRoot + "/accounts/" + safeAccount + ".json",
                std::filesystem::copy_options::overwrite_existing
            );
        }

        std::string cloneContent = withJsonBooleanField(readFileContent(summary.path), "clone", true);
        std::string destination = packageRoot + "/characters/playable/" + std::filesystem::path(summary.path).filename().string();

        if (!writeFileContent(destination, cloneContent))
        {
            return false;
        }

        std::ofstream manifest(packageRoot + "/LISEZ_MOI_IMPORT.txt");
        if (manifest.is_open())
        {
            manifest << "Clone Dinotofu du personnage : " << summary.characterName << "\n";
            manifest << "Compte d'origine : " << summary.accountName << "\n";
            manifest << "Mode clone : le personnage original reste sur ce compte.\n";
            manifest << "Un clone ne peut faire que des combats JcJ amicaux.\n";
            manifest << "Si le vrai personnage revient sur un compte qui possède ce clone, le clone est supprimé.\n";
        }

        exportedPath = packageRoot;
        return true;
    }
    catch (...)
    {
        return false;
    }
}

bool SaveManager::importAccountPackage(const std::string& packagePath, std::string& importedAccountName)
{
    importedAccountName.clear();

    if (!ensureSaveDirectories())
    {
        return false;
    }

    try
    {
        if (!std::filesystem::exists(packagePath) || !std::filesystem::is_directory(packagePath))
        {
            return false;
        }

        std::string accountFolder = packagePath + "/accounts";

        if (!std::filesystem::exists(accountFolder))
        {
            return false;
        }

        std::string detectedAccountPath;

        for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(accountFolder))
        {
            if (entry.is_regular_file() && entry.path().extension() == ".json")
            {
                detectedAccountPath = entry.path().string();
                break;
            }
        }

        if (detectedAccountPath.empty())
        {
            return false;
        }

        std::string accountContent = readFileContent(detectedAccountPath);
        importedAccountName = extractStringValue(accountContent, "accountName", std::filesystem::path(detectedAccountPath).stem().string());
        std::string safeAccount = buildSafeFileName(importedAccountName);

        std::filesystem::copy_file(
            detectedAccountPath,
            getAccountSavePath(importedAccountName),
            std::filesystem::copy_options::overwrite_existing
        );

        std::vector<std::pair<std::string, std::string>> folders = {
            {packagePath + "/characters/playable", SAVE_ROOT + "/characters/playable"},
            {packagePath + "/characters/dead", SAVE_ROOT + "/characters/dead"},
            {packagePath + "/bestiary", SAVE_ROOT + "/bestiary"},
            {packagePath + "/materials", SAVE_ROOT + "/materials"}
        };

        for (const auto& folderPair : folders)
        {
            if (!std::filesystem::exists(folderPair.first))
            {
                continue;
            }

            std::filesystem::create_directories(folderPair.second);

            for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(folderPair.first))
            {
                if (!entry.is_regular_file())
                {
                    continue;
                }

                std::string fileName = entry.path().filename().string();

                if (fileName.rfind(safeAccount + "__", 0) != 0 && fileName.rfind(safeAccount + ".", 0) != 0)
                {
                    continue;
                }

                std::string destination = folderPair.second + "/" + fileName;

                if (folderPair.second.find("/characters/playable") != std::string::npos)
                {
                    std::string incomingContent = readFileContent(entry.path().string());
                    bool incomingClone = extractBoolValue(incomingContent, "clone", false);
                    std::string deadMirror = SAVE_ROOT
                        + "/characters/dead/"
                        + std::filesystem::path(fileName).stem().string()
                        + "__dead.json";

                    if (std::filesystem::exists(deadMirror))
                    {
                        return false;
                    }

                    if (std::filesystem::exists(destination))
                    {
                        bool existingClone = extractBoolValue(readFileContent(destination), "clone", false);

                        if (incomingClone)
                        {
                            // Un clone ne peut pas revenir sur le compte si le vrai personnage existe deja.
                            return false;
                        }

                        if (!existingClone)
                        {
                            return false;
                        }

                        // EN: Original character returns, so the local clone is removed automatically.
                        // FR: Le vrai personnage revient : le clone local est supprimé automatiquement.
                        std::filesystem::remove(destination);
                    }
                }

                if (folderPair.second.find("/characters/dead") != std::string::npos)
                {
                    std::string stem = std::filesystem::path(fileName).stem().string();
                    std::string playableStem = stem;
                    std::string deadSuffix = "__dead";

                    if (playableStem.size() > deadSuffix.size()
                        && playableStem.rfind(deadSuffix) == playableStem.size() - deadSuffix.size())
                    {
                        playableStem = playableStem.substr(0, playableStem.size() - deadSuffix.size());
                    }

                    std::string playableMirror = SAVE_ROOT + "/characters/playable/" + playableStem + ".json";

                    if (std::filesystem::exists(destination) || std::filesystem::exists(playableMirror))
                    {
                        return false;
                    }
                }

                std::filesystem::copy_file(
                    entry.path(),
                    destination,
                    std::filesystem::copy_options::overwrite_existing
                );
            }
        }

        return true;
    }
    catch (...)
    {
        return false;
    }
}

std::string SaveManager::buildSafeFileName(const std::string& value)
{
    std::string safe;

    for (unsigned char character : value)
    {
        if (std::isalnum(character))
        {
            safe += static_cast<char>(std::tolower(character));
        }
        else if (character == '-' || character == '_')
        {
            safe += static_cast<char>(character);
        }
        else if (character == ' ')
        {
            safe += '-';
        }
    }

    if (safe.empty())
    {
        return "unknown";
    }

    return safe;
}

std::string SaveManager::getAccountSavePath(const std::string& accountName)
{
    return SAVE_ROOT
        + "/accounts/"
        + buildSafeFileName(accountName)
        + ".json";
}

std::string SaveManager::getCharacterSavePath(
    const std::string& accountName,
    const std::string& characterName
)
{
    return SAVE_ROOT
        + "/characters/playable/"
        + buildSafeFileName(accountName)
        + "__"
        + buildSafeFileName(characterName)
        + ".json";
}
