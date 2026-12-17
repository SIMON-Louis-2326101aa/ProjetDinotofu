#include "core/VersionInfo.hpp"
#include "entity/Player.hpp"
#include "save/SaveManager.hpp"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

namespace
{
    std::string readText(const std::filesystem::path& path)
    {
        std::ifstream input(path);
        std::ostringstream buffer;
        buffer << input.rdbuf();
        return buffer.str();
    }
}

int main()
{
    namespace fs = std::filesystem;

    const std::string currentVersion = VersionInfo::currentVersion();
    const std::string checkpointVersion = VersionInfo::importantSaveUpdateVersion();
    assert(VersionInfo::compare(currentVersion, checkpointVersion) >= 0);
    assert(checkpointVersion == "3.71.00");
    assert(VersionInfo::importantSaveUpdateReason().find("V3.71.00") != std::string::npos);
    assert(VersionInfo::requiresImportantSaveUpdate("3.70.03"));
    assert(VersionInfo::requiresImportantSaveUpdate("3.70.00"));
    assert(VersionInfo::requiresImportantSaveUpdate("3.61.00"));
    assert(VersionInfo::requiresImportantSaveUpdate("3.61.02"));
    assert(VersionInfo::requiresImportantSaveUpdate("3.50.08"));
    assert(VersionInfo::requiresImportantSaveUpdate("3.49.93"));
    assert(VersionInfo::requiresImportantSaveUpdate("2.99.99"));
    assert(VersionInfo::requiresImportantSaveUpdate("1.00.00"));
    assert(VersionInfo::requiresImportantSaveUpdate("inconnue"));
    assert(VersionInfo::requiresImportantSaveUpdate(""));
    assert(VersionInfo::requiresImportantSaveUpdate("3.50.12"));
    assert(VersionInfo::requiresImportantSaveUpdate("3.50.18"));
    assert(VersionInfo::requiresImportantSaveUpdate("3.50.30"));
    assert(VersionInfo::requiresImportantSaveUpdate("3.50.32"));
    assert(VersionInfo::requiresImportantSaveUpdate("3.51.15"));
    assert(!VersionInfo::requiresImportantSaveUpdate(currentVersion));
    assert(VersionInfo::requiresImportantSaveUpdate("3.51.00"));
    assert(VersionInfo::requiresImportantSaveUpdate("3.51.14"));
    assert(VersionInfo::requiresImportantSaveUpdate("3.51.15"));
    assert(VersionInfo::requiresImportantSaveUpdate("3.56.00"));
    assert(VersionInfo::requiresImportantSaveUpdate("3.57.00"));
    assert(VersionInfo::requiresImportantSaveUpdate("3.57.10"));
    assert(!VersionInfo::requiresImportantSaveUpdate(checkpointVersion));

    fs::remove_all("assets/saves");

    const std::string account = "important_checkpoint_test";
    Player player;
    assert(SaveManager::saveAccountSnapshot(account));
    assert(SaveManager::savePlayerSnapshot(player, account, DifficultyMode::Normal, DeathRuleMode::NonDefinitive));

    const auto summaries = SaveManager::listPlayableCharacters(account);
    assert(!summaries.empty());

    std::string backupDirectory;
    assert(SaveManager::createImportantUpdateBackup(summaries.front(), backupDirectory));
    assert(!backupDirectory.empty());
    assert(fs::exists(backupDirectory));

    const fs::path expectedCharacterBackup = fs::path(backupDirectory)
        / (SaveManager::buildSafeFileName(summaries.front().characterName) + "__before_V" + checkpointVersion + ".json");
    const fs::path expectedAccountBackup = fs::path(backupDirectory) / ("account__before_V" + checkpointVersion + ".json");
    const fs::path manifest = fs::path(backupDirectory) / "checkpoint.txt";

    assert(fs::exists(expectedCharacterBackup));
    assert(fs::exists(expectedAccountBackup));
    assert(fs::exists(manifest));

    const std::string firstBackupContent = readText(expectedCharacterBackup);
    assert(!firstBackupContent.empty());
    assert(readText(manifest).find("policy=pre_update_backup_never_overwritten") != std::string::npos);

    // A later ordinary save must not overwrite the dedicated pre-update checkpoint.
    player.gainExperience(77);
    assert(SaveManager::savePlayerSnapshot(player, account, DifficultyMode::Normal, DeathRuleMode::NonDefinitive));
    std::string secondDirectory;
    assert(SaveManager::createImportantUpdateBackup(summaries.front(), secondDirectory));
    assert(secondDirectory == backupDirectory);
    assert(readText(expectedCharacterBackup) == firstBackupContent);

    // A recent V3.51.14 character crossing the material-magic checkpoint must keep its inventory exactly as-is.
    Player recentCharacter;
    recentCharacter.setVersionMetadata("12/10/2026", "3.51.14", "3.51.14");
    const int recentWeaponsBefore = recentCharacter.getInventory().getWeaponCount();
    const int recentArmorsBefore = recentCharacter.getInventory().getArmorCount();
    const int recentConsumablesBefore = recentCharacter.getInventory().getConsumableCount();
    const int recentMaterialsBefore = recentCharacter.getInventory().getMaterialCount();
    const std::vector<std::string> recentChanges = recentCharacter.applyHeavyVersionAdaptation(DifficultyMode::Normal);
    assert(recentCharacter.getInventory().getWeaponCount() == recentWeaponsBefore);
    assert(recentCharacter.getInventory().getArmorCount() == recentArmorsBefore);
    assert(recentCharacter.getInventory().getConsumableCount() == recentConsumablesBefore);
    assert(recentCharacter.getInventory().getMaterialCount() == recentMaterialsBefore);
    bool foundMaterialTransition = false;
    bool foundDndTransition = false;
    for (const std::string& line : recentChanges)
    {
        if (line.find("Transition magie matérielle") != std::string::npos)
        {
            foundMaterialTransition = true;
        }
        if (line.find("Transition D&D 2014") != std::string::npos)
        {
            foundDndTransition = true;
        }
        assert(line.find("ajouté") == std::string::npos);
        assert(line.find("restaurées") == std::string::npos);
    }
    assert(foundMaterialTransition);
    assert(foundDndTransition);
    assert(recentCharacter.getLastAdaptedVersion() == VersionInfo::currentVersion());

    fs::remove_all("assets/saves");
    return 0;
}
