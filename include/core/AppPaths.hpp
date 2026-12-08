// EN: AppPaths.hpp resolves the Dinotofu project root and assets/saves/logs paths reliably regardless of current working directory.
// FR: AppPaths.hpp résout de façon fiable la racine du projet Dinotofu et les chemins assets/saves/logs quel que soit le dossier courant.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#ifndef INCLUDE_CORE_APPPATHS_HPP
#define INCLUDE_CORE_APPPATHS_HPP

#include <filesystem>
#include <string>

namespace AppPaths
{
    std::filesystem::path projectRoot();
    std::string assetsPath(const std::string& relativePath);
    std::string savesRoot();
    std::string deadCharactersDirectory();
    std::string logsDirectory();
}

#endif
