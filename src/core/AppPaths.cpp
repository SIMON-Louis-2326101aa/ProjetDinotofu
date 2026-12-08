// EN: AppPaths.cpp resolves Dinotofu's project root from cwd, DINOTOFU_ROOT, or executable ancestry.
// FR: AppPaths.cpp résout la racine du projet Dinotofu depuis le dossier courant, DINOTOFU_ROOT ou l'emplacement de l'exécutable.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#include "core/AppPaths.hpp"

#include <cstdlib>
#include <filesystem>

#if defined(_WIN32)
#include <windows.h>
#elif defined(__linux__)
#include <unistd.h>
#endif

namespace AppPaths
{
    namespace
    {
        bool looksLikeProjectRoot(const std::filesystem::path& candidate)
        {
            std::error_code ec;
            return !candidate.empty()
                && std::filesystem::exists(candidate / "assets", ec)
                && std::filesystem::is_directory(candidate / "assets", ec);
        }

        std::filesystem::path executableDirectory()
        {
            std::error_code ec;
#if defined(_WIN32)
            char buffer[MAX_PATH];
            const DWORD len = GetModuleFileNameA(nullptr, buffer, MAX_PATH);
            if (len > 0 && len < MAX_PATH)
            {
                return std::filesystem::path(std::string(buffer, len)).parent_path();
            }
#elif defined(__linux__)
            std::filesystem::path exePath = std::filesystem::read_symlink("/proc/self/exe", ec);
            if (!ec && !exePath.empty())
            {
                return exePath.parent_path();
            }
#endif
            return {};
        }

        std::filesystem::path resolveRoot()
        {
            std::error_code ec;
            const char* envRoot = std::getenv("DINOTOFU_ROOT");
            if (envRoot != nullptr && envRoot[0] != '\0')
            {
                const std::filesystem::path envPath(envRoot);
                if (looksLikeProjectRoot(envPath))
                {
                    return envPath;
                }
            }

            const std::filesystem::path cwd = std::filesystem::current_path(ec);
            if (!ec && looksLikeProjectRoot(cwd))
            {
                return cwd;
            }

            std::filesystem::path probe = executableDirectory();
            for (int depth = 0; depth < 4 && !probe.empty(); ++depth)
            {
                if (looksLikeProjectRoot(probe))
                {
                    return probe;
                }
                const std::filesystem::path parent = probe.parent_path();
                if (parent == probe) break;
                probe = parent;
            }

            return std::filesystem::path(".");
        }
    }

    std::filesystem::path projectRoot()
    {
        return resolveRoot();
    }

    std::string assetsPath(const std::string& relativePath)
    {
        const std::filesystem::path root = resolveRoot();
        std::filesystem::path full = (root == ".") ? std::filesystem::path("assets") : (root / "assets");
        if (!relativePath.empty())
        {
            full /= relativePath;
        }
        return full.lexically_normal().string();
    }

    std::string savesRoot()
    {
        return assetsPath("saves");
    }

    std::string deadCharactersDirectory()
    {
        return assetsPath("saves/characters/dead");
    }

    std::string logsDirectory()
    {
        const std::filesystem::path root = resolveRoot();
        std::filesystem::path full = (root == ".") ? std::filesystem::path("logs") : (root / "logs");
        return full.lexically_normal().string();
    }
}
