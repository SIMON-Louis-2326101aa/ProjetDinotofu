// EN: SaveJsonCodec.cpp implements JSON parsing/escaping, file helpers, and catalog item reconstruction for saves.
// FR: SaveJsonCodec.cpp implémente l'extraction/échappement JSON, les accès fichiers et la reconstruction d'objets de sauvegarde.

#include "save/SaveJsonCodec.hpp"

#include "item/armor/ArmorCatalog.hpp"
#include "item/consumable/ConsumableCatalog.hpp"
#include "item/weapon/WeaponCatalog.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace SaveJsonCodec
{
    std::string escapeJson(const std::string& value)
    {
        std::string escaped;

        for (char character : value)
        {
            if (character == '"')
            {
                escaped += "\\\"";
            }
            else if (character == '\\')
            {
                escaped += "\\\\";
            }
            else
            {
                escaped += character;
            }
        }

        return escaped;
    }

    std::string readFileContent(const std::string& path)
    {
        std::ifstream file(path);

        if (!file.is_open())
        {
            return "";
        }

        std::ostringstream content;
        content << file.rdbuf();
        return content.str();
    }

    std::string formatLastActivityText(const std::filesystem::file_time_type& fileTime)
    {
        try
        {
            const auto systemTime = std::chrono::time_point_cast<std::chrono::system_clock::duration>(
                fileTime - std::filesystem::file_time_type::clock::now() + std::chrono::system_clock::now()
            );
            const std::time_t time = std::chrono::system_clock::to_time_t(systemTime);
            std::tm local{};
#if defined(_WIN32)
            localtime_s(&local, &time);
#else
            localtime_r(&time, &local);
#endif
            std::ostringstream out;
            out.imbue(std::locale::classic());
            out << std::put_time(&local, "%d/%m/%Y %H:%M");
            return out.str();
        }
        catch (...)
        {
            return "Inconnue";
        }
    }

    std::string formatLastActivityText(const std::string& path)
    {
        try
        {
            return formatLastActivityText(std::filesystem::last_write_time(path));
        }
        catch (...)
        {
            return "Inconnue";
        }
    }

    bool writeFileContent(const std::string& path, const std::string& content)
    {
        std::ofstream file(path);
        file.imbue(std::locale::classic());

        if (!file.is_open())
        {
            return false;
        }

        file << content;
        file.flush();
        return file.good();
    }

    std::string withJsonBooleanField(
        const std::string& content,
        const std::string& key,
        bool value
    )
    {
        std::string pattern = "\"" + key + "\"";
        std::size_t keyPosition = content.find(pattern);
        std::string replacement = "\"" + key + "\": " + std::string(value ? "true" : "false");

        if (keyPosition != std::string::npos)
        {
            std::size_t colonPosition = content.find(':', keyPosition);
            if (colonPosition == std::string::npos)
            {
                return content;
            }

            std::size_t valueStart = content.find_first_not_of(" \t\r\n", colonPosition + 1);
            if (valueStart == std::string::npos)
            {
                return content;
            }

            std::size_t valueEnd = valueStart;
            while (valueEnd < content.size()
                   && content[valueEnd] != ','
                   && content[valueEnd] != '\n'
                   && content[valueEnd] != '}')
            {
                ++valueEnd;
            }

            std::string updated = content;
            updated.replace(keyPosition, valueEnd - keyPosition, replacement);
            return updated;
        }

        std::string characterPattern = "\"character\"";
        std::size_t characterPosition = content.find(characterPattern);
        std::size_t openingBrace = content.find('{', characterPosition);

        if (characterPosition == std::string::npos || openingBrace == std::string::npos)
        {
            return content;
        }

        std::string updated = content;
        updated.insert(openingBrace + 1, "\n    " + replacement + ",");
        return updated;
    }

    std::string withJsonStringField(
        const std::string& content,
        const std::string& key,
        const std::string& value,
        bool insideCharacter
    )
    {
        std::string pattern = "\"" + key + "\"";
        std::size_t keyPosition = content.find(pattern);
        std::string replacement = "\"" + key + "\": \"" + escapeJson(value) + "\"";

        if (keyPosition != std::string::npos)
        {
            std::size_t colonPosition = content.find(':', keyPosition);
            if (colonPosition == std::string::npos) return content;

            std::size_t valueStart = content.find_first_not_of(" \t\r\n", colonPosition + 1);
            if (valueStart == std::string::npos) return content;

            std::size_t valueEnd = valueStart;
            bool quoted = content[valueStart] == '"';
            if (quoted)
            {
                valueEnd = valueStart + 1;
                while (valueEnd < content.size())
                {
                    if (content[valueEnd] == '\\' && valueEnd + 1 < content.size())
                    {
                        valueEnd += 2;
                        continue;
                    }
                    if (content[valueEnd] == '"')
                    {
                        break;
                    }
                    ++valueEnd;
                }
                if (valueEnd >= content.size()) return content;
                ++valueEnd;
            }
            else
            {
                while (valueEnd < content.size()
                       && content[valueEnd] != ','
                       && content[valueEnd] != '\n'
                       && content[valueEnd] != '}')
                {
                    ++valueEnd;
                }
            }

            std::string updated = content;
            updated.replace(keyPosition, valueEnd - keyPosition, replacement);
            return updated;
        }

        std::string updated = content;

        if (insideCharacter)
        {
            std::string characterPattern = "\"character\"";
            std::size_t characterPosition = updated.find(characterPattern);
            std::size_t openingBrace = updated.find('{', characterPosition);

            if (characterPosition == std::string::npos || openingBrace == std::string::npos)
            {
                return content;
            }

            updated.insert(openingBrace + 1, "\n    " + replacement + ",");
            return updated;
        }

        std::size_t openingBrace = updated.find('{');
        if (openingBrace == std::string::npos)
        {
            return content;
        }

        updated.insert(openingBrace + 1, "\n  " + replacement + ",");
        return updated;
    }

    void createBackupIfSaveExists(const std::string& path)
    {
        try
        {
            if (std::filesystem::exists(path))
            {
                std::filesystem::copy_file(
                    path,
                    path + ".bak",
                    std::filesystem::copy_options::overwrite_existing
                );
            }
        }
        catch (...)
        {
            // Backup failure must not block the current save.
        }
    }

    std::string extractStringValue(
        const std::string& content,
        const std::string& key,
        const std::string& fallback
    )
    {
        std::string pattern = "\"" + key + "\"";
        std::size_t keyPosition = content.find(pattern);

        if (keyPosition == std::string::npos)
        {
            return fallback;
        }

        std::size_t colonPosition = content.find(':', keyPosition);

        if (colonPosition == std::string::npos)
        {
            return fallback;
        }

        std::size_t firstQuote = content.find('"', colonPosition + 1);

        if (firstQuote == std::string::npos)
        {
            return fallback;
        }

        std::string result;
        for (std::size_t i = firstQuote + 1; i < content.size(); ++i)
        {
            if (content[i] == '\\' && i + 1 < content.size())
            {
                const char next = content[i + 1];
                if (next == '"' || next == '\\')
                {
                    result += next;
                    ++i;
                    continue;
                }
            }
            if (content[i] == '"')
            {
                return result;
            }
            result += content[i];
        }

        return fallback;
    }

    int extractIntValue(
        const std::string& content,
        const std::string& key,
        int fallback
    )
    {
        std::string pattern = "\"" + key + "\"";
        std::size_t keyPosition = content.find(pattern);

        if (keyPosition == std::string::npos)
        {
            return fallback;
        }

        std::size_t colonPosition = content.find(':', keyPosition);

        if (colonPosition == std::string::npos)
        {
            return fallback;
        }

        std::size_t start = colonPosition + 1;

        while (start < content.size() && std::isspace(static_cast<unsigned char>(content[start])))
        {
            start++;
        }

        std::string digits;
        std::size_t cursor = start;

        if (cursor < content.size() && content[cursor] == '-')
        {
            digits.push_back('-');
            cursor++;
        }

        while (cursor < content.size())
        {
            const unsigned char ch = static_cast<unsigned char>(content[cursor]);
            if (std::isdigit(ch))
            {
                digits.push_back(content[cursor]);
                cursor++;
                continue;
            }
            // Tolère les anciens séparateurs de milliers écrits par locale FR (ex: "3 015")
            if (ch == ' ' && cursor + 1 < content.size()
                && std::isdigit(static_cast<unsigned char>(content[cursor + 1])))
            {
                cursor++;
                continue;
            }
            if (ch == 0xC2 && cursor + 2 < content.size()
                && static_cast<unsigned char>(content[cursor + 1]) == 0xA0
                && std::isdigit(static_cast<unsigned char>(content[cursor + 2])))
            {
                cursor += 2;
                continue;
            }
            if (ch == 0xE2 && cursor + 3 < content.size()
                && static_cast<unsigned char>(content[cursor + 1]) == 0x80
                && static_cast<unsigned char>(content[cursor + 2]) == 0xAF
                && std::isdigit(static_cast<unsigned char>(content[cursor + 3])))
            {
                cursor += 3;
                continue;
            }
            break;
        }

        if (digits.empty() || digits == "-")
        {
            return fallback;
        }

        try
        {
            return std::stoi(digits);
        }
        catch (...)
        {
            return fallback;
        }
    }


    long long extractLongLongValue(
        const std::string& content,
        const std::string& key,
        long long fallback
    )
    {
        std::string pattern = "\"" + key + "\"";
        std::size_t keyPosition = content.find(pattern);

        if (keyPosition == std::string::npos)
        {
            return fallback;
        }

        std::size_t colonPosition = content.find(':', keyPosition);

        if (colonPosition == std::string::npos)
        {
            return fallback;
        }

        std::size_t start = colonPosition + 1;

        while (start < content.size() && std::isspace(static_cast<unsigned char>(content[start])))
        {
            start++;
        }

        std::string digits;
        std::size_t cursor = start;

        if (cursor < content.size() && content[cursor] == '-')
        {
            digits.push_back('-');
            cursor++;
        }

        while (cursor < content.size())
        {
            const unsigned char ch = static_cast<unsigned char>(content[cursor]);
            if (std::isdigit(ch))
            {
                digits.push_back(content[cursor]);
                cursor++;
                continue;
            }
            if (ch == ' ' && cursor + 1 < content.size()
                && std::isdigit(static_cast<unsigned char>(content[cursor + 1])))
            {
                cursor++;
                continue;
            }
            if (ch == 0xC2 && cursor + 2 < content.size()
                && static_cast<unsigned char>(content[cursor + 1]) == 0xA0
                && std::isdigit(static_cast<unsigned char>(content[cursor + 2])))
            {
                cursor += 2;
                continue;
            }
            if (ch == 0xE2 && cursor + 3 < content.size()
                && static_cast<unsigned char>(content[cursor + 1]) == 0x80
                && static_cast<unsigned char>(content[cursor + 2]) == 0xAF
                && std::isdigit(static_cast<unsigned char>(content[cursor + 3])))
            {
                cursor += 3;
                continue;
            }
            break;
        }

        if (digits.empty() || digits == "-")
        {
            return fallback;
        }

        try
        {
            return std::stoll(digits);
        }
        catch (...)
        {
            return fallback;
        }
    }

    bool extractBoolValue(
        const std::string& content,
        const std::string& key,
        bool fallback
    )
    {
        std::string pattern = "\"" + key + "\"";
        std::size_t keyPosition = content.find(pattern);

        if (keyPosition == std::string::npos)
        {
            return fallback;
        }

        std::size_t colonPosition = content.find(':', keyPosition);

        if (colonPosition == std::string::npos)
        {
            return fallback;
        }

        std::size_t start = colonPosition + 1;

        while (start < content.size() && std::isspace(static_cast<unsigned char>(content[start])))
        {
            start++;
        }

        if (content.compare(start, 4, "true") == 0)
        {
            return true;
        }

        if (content.compare(start, 5, "false") == 0)
        {
            return false;
        }

        return fallback;
    }

    std::vector<std::string> extractObjectsFromArray(
        const std::string& content,
        const std::string& key
    )
    {
        std::vector<std::string> objects;
        std::string pattern = "\"" + key + "\"";
        std::size_t keyPosition = content.find(pattern);

        if (keyPosition == std::string::npos)
        {
            return objects;
        }

        std::size_t arrayStart = content.find('[', keyPosition);

        if (arrayStart == std::string::npos)
        {
            return objects;
        }

        int depth = 0;
        bool insideObject = false;
        std::size_t objectStart = std::string::npos;

        for (std::size_t i = arrayStart; i < content.size(); ++i)
        {
            if (content[i] == ']')
            {
                break;
            }

            if (content[i] == '{')
            {
                if (depth == 0)
                {
                    objectStart = i;
                    insideObject = true;
                }

                depth++;
            }
            else if (content[i] == '}')
            {
                depth--;

                if (insideObject && depth == 0 && objectStart != std::string::npos)
                {
                    objects.push_back(content.substr(objectStart, i - objectStart + 1));
                    insideObject = false;
                    objectStart = std::string::npos;
                }
            }
        }

        return objects;
    }

    std::vector<std::string> extractNamedStringObjectsFromArray(
        const std::string& content,
        const std::string& key
    )
    {
        std::vector<std::string> values;
        for (const std::string& object : extractObjectsFromArray(content, key))
        {
            const std::string value = extractStringValue(object, "name", "");
            if (!value.empty() && std::find(values.begin(), values.end(), value) == values.end())
            {
                values.push_back(value);
            }
        }
        return values;
    }

    std::vector<AccountUnlockedTitleInfo> extractAccountTitleObjects(const std::string& content)
    {
        std::vector<AccountUnlockedTitleInfo> values;
        for (const std::string& object : extractObjectsFromArray(content, "accountUnlockedTitles"))
        {
            AccountUnlockedTitleInfo info;
            info.name = extractStringValue(object, "name", "");
            info.unlockedAt = extractStringValue(object, "unlockedAt", "");
            info.characterName = extractStringValue(object, "characterName", "");
            if (info.name.empty()) continue;

            const auto existing = std::find_if(values.begin(), values.end(), [&](const AccountUnlockedTitleInfo& value) {
                return value.name == info.name;
            });
            if (existing == values.end()) values.push_back(info);
        }
        return values;
    }

    std::string withJsonAccountTitleArrayField(
        const std::string& content,
        const std::vector<AccountUnlockedTitleInfo>& values)
    {
        std::ostringstream replacement;
        replacement << "\"accountUnlockedTitles\": [";
        if (!values.empty()) replacement << "\n";
        for (std::size_t i = 0; i < values.size(); ++i)
        {
            replacement << "    {\"name\": \"" << escapeJson(values[i].name) << "\"";
            if (!values[i].unlockedAt.empty())
            {
                replacement << ", \"unlockedAt\": \"" << escapeJson(values[i].unlockedAt) << "\"";
            }
            if (!values[i].characterName.empty())
            {
                replacement << ", \"characterName\": \"" << escapeJson(values[i].characterName) << "\"";
            }
            replacement << "}";
            if (i + 1 < values.size()) replacement << ",";
            replacement << "\n";
        }
        replacement << "  ]";

        const std::string key = "accountUnlockedTitles";
        const std::string pattern = "\"" + key + "\"";
        const std::size_t keyPosition = content.find(pattern);
        if (keyPosition != std::string::npos)
        {
            const std::size_t arrayStart = content.find('[', keyPosition);
            if (arrayStart == std::string::npos) return content;

            int depth = 0;
            std::size_t arrayEnd = std::string::npos;
            for (std::size_t i = arrayStart; i < content.size(); ++i)
            {
                if (content[i] == '[') ++depth;
                else if (content[i] == ']')
                {
                    --depth;
                    if (depth == 0)
                    {
                        arrayEnd = i;
                        break;
                    }
                }
            }
            if (arrayEnd == std::string::npos) return content;

            std::string updated = content;
            updated.replace(keyPosition, arrayEnd - keyPosition + 1, replacement.str());
            return updated;
        }

        const std::string insertionMarker = "  \"saveFolders\": {";
        const std::size_t insertionPosition = content.find(insertionMarker);
        if (insertionPosition == std::string::npos) return content;

        std::string updated = content;
        updated.insert(insertionPosition, "  " + replacement.str() + ",\n");
        return updated;
    }

    std::vector<AccountTournamentTitleInfo> extractAccountTournamentTitleObjects(const std::string& content)
    {
        std::vector<AccountTournamentTitleInfo> values;
        for (const std::string& object : extractObjectsFromArray(content, "tournamentUnlockedTitles"))
        {
            AccountTournamentTitleInfo info;
            info.name = extractStringValue(object, "name", "");
            info.unlockedAt = extractStringValue(object, "unlockedAt", "");
            info.characterName = extractStringValue(object, "characterName", "");
            info.tournamentId = extractStringValue(object, "tournamentId", "");
            info.tournamentName = extractStringValue(object, "tournamentName", "");
            info.tournamentStartDate = extractStringValue(object, "tournamentStartDate", "");
            info.tournamentEndDate = extractStringValue(object, "tournamentEndDate", "");
            if (info.name.empty()) continue;

            const auto existing = std::find_if(values.begin(), values.end(), [&](const AccountTournamentTitleInfo& item) {
                return item.name == info.name
                    && item.tournamentId == info.tournamentId
                    && item.characterName == info.characterName;
            });
            if (existing == values.end()) values.push_back(std::move(info));
        }
        return values;
    }

    std::string withJsonAccountTournamentTitleArrayField(
        const std::string& content,
        const std::vector<AccountTournamentTitleInfo>& values)
    {
        std::ostringstream replacement;
        replacement << "\"tournamentUnlockedTitles\": [";
        if (!values.empty()) replacement << "\n";
        for (std::size_t i = 0; i < values.size(); ++i)
        {
            replacement << "    {\"name\": \"" << escapeJson(values[i].name) << "\"";
            if (!values[i].unlockedAt.empty())
            {
                replacement << ", \"unlockedAt\": \"" << escapeJson(values[i].unlockedAt) << "\"";
            }
            if (!values[i].characterName.empty())
            {
                replacement << ", \"characterName\": \"" << escapeJson(values[i].characterName) << "\"";
            }
            if (!values[i].tournamentId.empty())
            {
                replacement << ", \"tournamentId\": \"" << escapeJson(values[i].tournamentId) << "\"";
            }
            if (!values[i].tournamentName.empty())
            {
                replacement << ", \"tournamentName\": \"" << escapeJson(values[i].tournamentName) << "\"";
            }
            if (!values[i].tournamentStartDate.empty())
            {
                replacement << ", \"tournamentStartDate\": \"" << escapeJson(values[i].tournamentStartDate) << "\"";
            }
            if (!values[i].tournamentEndDate.empty())
            {
                replacement << ", \"tournamentEndDate\": \"" << escapeJson(values[i].tournamentEndDate) << "\"";
            }
            replacement << "}";
            if (i + 1 < values.size()) replacement << ",";
            replacement << "\n";
        }
        replacement << "  ]";

        const std::string pattern = "\"tournamentUnlockedTitles\"";
        const std::size_t keyPosition = content.find(pattern);
        if (keyPosition != std::string::npos)
        {
            const std::size_t arrayStart = content.find('[', keyPosition);
            if (arrayStart == std::string::npos) return content;

            int depth = 0;
            std::size_t arrayEnd = std::string::npos;
            for (std::size_t i = arrayStart; i < content.size(); ++i)
            {
                if (content[i] == '[') ++depth;
                else if (content[i] == ']')
                {
                    --depth;
                    if (depth == 0)
                    {
                        arrayEnd = i;
                        break;
                    }
                }
            }
            if (arrayEnd == std::string::npos) return content;

            std::string updated = content;
            updated.replace(keyPosition, arrayEnd - keyPosition + 1, replacement.str());
            return updated;
        }

        const std::string insertionMarker = "  \"saveFolders\": {";
        const std::size_t insertionPosition = content.find(insertionMarker);
        if (insertionPosition == std::string::npos) return content;

        std::string updated = content;
        updated.insert(insertionPosition, "  " + replacement.str() + ",\n");
        return updated;
    }

    std::vector<std::string> extractAccountGuildExamPassedCharacters(const std::string& content)
    {
        return extractNamedStringObjectsFromArray(content, "guildExamPassedCharacters");
    }

    std::vector<std::string> extractAccountGiftTokens(const std::string& content)
    {
        return extractNamedStringObjectsFromArray(content, "accountGiftTokens");
    }

    std::string withJsonAccountGiftTokensArrayField(
        const std::string& content,
        const std::vector<std::string>& values)
    {
        std::ostringstream replacement;
        replacement << "\"accountGiftTokens\": [";
        if (!values.empty()) replacement << "\n";
        for (std::size_t i = 0; i < values.size(); ++i)
        {
            replacement << "    {\"name\": \"" << escapeJson(values[i]) << "\"}";
            if (i + 1 < values.size()) replacement << ",";
            replacement << "\n";
        }
        replacement << "  ]";

        const std::string pattern = "\"accountGiftTokens\"";
        const std::size_t keyPosition = content.find(pattern);
        if (keyPosition != std::string::npos)
        {
            const std::size_t arrayStart = content.find('[', keyPosition);
            if (arrayStart == std::string::npos) return content;

            int depth = 0;
            std::size_t arrayEnd = std::string::npos;
            for (std::size_t i = arrayStart; i < content.size(); ++i)
            {
                if (content[i] == '[') ++depth;
                else if (content[i] == ']')
                {
                    --depth;
                    if (depth == 0)
                    {
                        arrayEnd = i;
                        break;
                    }
                }
            }
            if (arrayEnd == std::string::npos) return content;

            std::string updated = content;
            updated.replace(keyPosition, (arrayEnd - keyPosition) + 1, replacement.str());
            return updated;
        }

        const std::string insertionMarker = "  \"saveFolders\":";
        const std::size_t insertionPosition = content.find(insertionMarker);
        if (insertionPosition == std::string::npos) return content;

        std::string updated = content;
        updated.insert(insertionPosition, "  " + replacement.str() + ",\n");
        return updated;
    }

    std::string withJsonAccountGuildExamPassedArrayField(
        const std::string& content,
        const std::vector<std::string>& values)
    {
        std::ostringstream replacement;
        replacement << "\"guildExamPassedCharacters\": [";
        if (!values.empty()) replacement << "\n";
        for (std::size_t i = 0; i < values.size(); ++i)
        {
            replacement << "    {\"name\": \"" << escapeJson(values[i]) << "\"}";
            if (i + 1 < values.size()) replacement << ",";
            replacement << "\n";
        }
        replacement << "  ]";

        const std::string pattern = "\"guildExamPassedCharacters\"";
        const std::size_t keyPosition = content.find(pattern);
        if (keyPosition != std::string::npos)
        {
            const std::size_t arrayStart = content.find('[', keyPosition);
            if (arrayStart == std::string::npos) return content;

            int depth = 0;
            std::size_t arrayEnd = std::string::npos;
            for (std::size_t i = arrayStart; i < content.size(); ++i)
            {
                if (content[i] == '[') ++depth;
                else if (content[i] == ']')
                {
                    --depth;
                    if (depth == 0)
                    {
                        arrayEnd = i;
                        break;
                    }
                }
            }
            if (arrayEnd == std::string::npos) return content;

            std::string updated = content;
            updated.replace(keyPosition, arrayEnd - keyPosition + 1, replacement.str());
            return updated;
        }

        const std::string insertionMarker = "  \"saveFolders\": {";
        const std::size_t insertionPosition = content.find(insertionMarker);
        if (insertionPosition == std::string::npos) return content;

        std::string updated = content;
        updated.insert(insertionPosition, "  " + replacement.str() + ",\n");
        return updated;
    }

    std::string weaponTypeToSaveText(WeaponType type)
    {
        switch (type)
        {
            case WeaponType::Sword: return "Sword";
            case WeaponType::Dagger: return "Dagger";
            case WeaponType::Axe: return "Axe";
            case WeaponType::Hammer: return "Hammer";
            case WeaponType::Spear: return "Spear";
            case WeaponType::Staff: return "Staff";
            case WeaponType::Bow: return "Bow";
            case WeaponType::BareHands: return "BareHands";
            default: return "Unknown";
        }
    }

    WeaponType weaponTypeFromSaveText(const std::string& value)
    {
        std::string normalized = normalizeText(value);

        if (normalized == normalizeText("Sword") || normalized == normalizeText("Épée")) return WeaponType::Sword;
        if (normalized == normalizeText("Dagger") || normalized == normalizeText("Dague")) return WeaponType::Dagger;
        if (normalized == normalizeText("Axe") || normalized == normalizeText("Hache")) return WeaponType::Axe;
        if (normalized == normalizeText("Hammer") || normalized == normalizeText("Marteau")) return WeaponType::Hammer;
        if (normalized == normalizeText("Spear") || normalized == normalizeText("Lance")) return WeaponType::Spear;
        if (normalized == normalizeText("Staff") || normalized == normalizeText("Bâton")) return WeaponType::Staff;
        if (normalized == normalizeText("Bow") || normalized == normalizeText("Arc")) return WeaponType::Bow;
        if (normalized == normalizeText("BareHands") || normalized == normalizeText("Mains nues")) return WeaponType::BareHands;

        return WeaponType::Sword;
    }

    std::string armorTypeToSaveText(ArmorType type)
    {
        switch (type)
        {
            case ArmorType::Cloth: return "Cloth";
            case ArmorType::Leather: return "Leather";
            case ArmorType::Chainmail: return "Chainmail";
            case ArmorType::Plate: return "Plate";
            case ArmorType::Magical: return "Magical";
            default: return "Unknown";
        }
    }

    ArmorType armorTypeFromSaveText(const std::string& value)
    {
        std::string normalized = normalizeText(value);

        if (normalized == normalizeText("Cloth") || normalized == normalizeText("Tissu")) return ArmorType::Cloth;
        if (normalized == normalizeText("Leather") || normalized == normalizeText("Cuir")) return ArmorType::Leather;
        if (normalized == normalizeText("Chainmail") || normalized == normalizeText("Maille")) return ArmorType::Chainmail;
        if (normalized == normalizeText("Plate") || normalized == normalizeText("Plaque")) return ArmorType::Plate;
        if (normalized == normalizeText("Magical") || normalized == normalizeText("Magique")) return ArmorType::Magical;

        return ArmorType::Unknown;
    }

    Weapon weaponFromName(const std::string& name)
    {
        std::string normalized = normalizeText(name);

        if (normalized == normalizeText("Mains nues")) return WeaponCatalog::createBareHands();
        if (normalized == normalizeText("Épée rouillée")) return WeaponCatalog::createRustySword();
        if (normalized == normalizeText("Dague d'entraînement")) return WeaponCatalog::createTrainingDagger();
        if (normalized == normalizeText("Lance d'entraînement")) return WeaponCatalog::createTrainingSpear();
        if (normalized == normalizeText("Arc d'entraînement")) return WeaponCatalog::createTrainingBow();
        if (normalized == normalizeText("Arbalète d'entraînement")) return WeaponCatalog::createTrainingCrossbow();
        if (normalized == normalizeText("Bandoulière de lancer")) return WeaponCatalog::createTrainingThrowingBandolier();
        if (normalized == normalizeText("Couteau de bois d'urgence")) return WeaponCatalog::createEmergencyWoodKnife();
        if (normalized == normalizeText("Bâton d'apprenti")) return WeaponCatalog::createTrainingStaff();
        if (normalized == normalizeText("Hache lourde émoussée")) return WeaponCatalog::createHeavyTrainingAxe();
        if (normalized == normalizeText("Lame d'arène")) return WeaponCatalog::createArenaBlade();
        if (normalized == normalizeText("Fauchon de relais")) return WeaponCatalog::createRelayFalchion();
        if (normalized == normalizeText("Marteau de mine sifflante")) return WeaponCatalog::createWhistlingMineHammer();
        if (normalized == normalizeText("Bâton de résine chantante")) return WeaponCatalog::createSingingResinStaff();
        if (normalized == normalizeText("Arc des lanternes froides")) return WeaponCatalog::createColdLanternBow();
        if (normalized == normalizeText("Sabre d'argile rouge")) return WeaponCatalog::createRedClaySabre();
        if (normalized == normalizeText("Dague de carte brisée")) return WeaponCatalog::createBrokenMapDagger();
        if (normalized == normalizeText("Rapière des lucioles de fer")) return WeaponCatalog::createFireflyIronRapier();
        if (normalized == normalizeText("Masse du registre noyé")) return WeaponCatalog::createDrownedLedgerMace();
        if (normalized == normalizeText("Lance des falaises grises")) return WeaponCatalog::createGreyCliffSpear();
        if (normalized == normalizeText("Fouet de foire cassée")) return WeaponCatalog::createBrokenCarnivalWhip();
        if (normalized.find(normalizeText("Lame de récupération")) != std::string::npos)
        {
            bool special = normalized.find(normalizeText("particularité")) != std::string::npos;
            bool downgraded = normalized.find(normalizeText("haute qualité")) != std::string::npos
                || normalized.find(normalizeText("haute qualite")) != std::string::npos;
            Weapon base(
                "Lame de récupération",
                "Une lame assemblée avec des matériaux récupérés. Pas noble, mais plus fiable qu'une rouille abandonnée.",
                65,
                WeaponType::Sword,
                4,
                8,
                5,
                115
            );

            if (downgraded)
            {
                return Weapon(
                    base.getName() + " - haute qualité abîmée",
                    base.getDescription() + " Qualité dégradée : l'arme était exceptionnelle, mais sa durabilité est tombée à 0 avant réparation. Elle reste haute qualité après réparation, sans récupérer son grade exceptionnel.",
                    std::max(1, (base.getValue() + 35) * 85 / 100),
                    base.getType(),
                    base.getMinDamageBonus() + 1,
                    base.getMaxDamageBonus() + 2,
                    base.getCriticalBonus() + 1,
                    base.getMaxDurability() + 8
                );
            }

            if (!special) return base;

            return Weapon(
                base.getName() + " — particularité précise",
                base.getDescription() + " Une faible particularité née de matériaux exceptionnels rend l'équilibre légèrement meilleur.",
                base.getValue() + 35,
                base.getType(),
                base.getMinDamageBonus() + 1,
                base.getMaxDamageBonus() + 2,
                base.getCriticalBonus() + 1,
                base.getMaxDurability() + 8
            );
        }

        return WeaponCatalog::createRustySword();
    }

    Armor armorFromName(const std::string& name)
    {
        std::string normalized = normalizeText(name);

        if (normalized == normalizeText("Tenue simple")) return ArmorCatalog::createSimpleOutfit();
        if (normalized == normalizeText("Armure en cuir usée")) return ArmorCatalog::createWornLeatherArmor();
        if (normalized == normalizeText("Robe d'apprenti renforcée")) return ArmorCatalog::createApprenticeRobe();
        if (normalized == normalizeText("Veste matelassée de départ")) return ArmorCatalog::createPaddedVest();
        if (normalized == normalizeText("Armure lourde rafistolée")) return ArmorCatalog::createHeavyPaddedArmor();
        if (normalized == normalizeText("Cotte de maille d'arène")) return ArmorCatalog::createArenaChainmail();
        if (normalized == normalizeText("Manteau de cartographe abîmé")) return ArmorCatalog::createDamagedCartographerCoat();
        if (normalized == normalizeText("Plastron d'argile séchée")) return ArmorCatalog::createSunDriedClayBreastplate();
        if (normalized == normalizeText("Robe aux fibres vivantes")) return ArmorCatalog::createLivingFiberRobe();
        if (normalized == normalizeText("Harnais de mineur sifflant")) return ArmorCatalog::createWhistlingMinerHarness();
        if (normalized == normalizeText("Gilet d'archiviste noyé")) return ArmorCatalog::createDrownedArchivistVest();
        if (normalized == normalizeText("Harnais de drake gris")) return ArmorCatalog::createGreyDrakeHarness();
        if (normalized == normalizeText("Cape de foire décousue")) return ArmorCatalog::createPatchworkCarnivalCape();
        if (normalized == normalizeText("Parka de survie glaciale")) return ArmorCatalog::createColdSurvivalParka();
        if (normalized == normalizeText("Tenue ignifugée de terrain")) return ArmorCatalog::createHeatSurvivalSuit();
        if (normalized == normalizeText("Manteau isolant d'explorateur")) return ArmorCatalog::createInsulatedExplorerCoat();
        if (normalized.find(normalizeText("Armure de chasseur rafistolée")) != std::string::npos)
        {
            bool special = normalized.find(normalizeText("particularité")) != std::string::npos;
            bool downgraded = normalized.find(normalizeText("haute qualité")) != std::string::npos
                || normalized.find(normalizeText("haute qualite")) != std::string::npos;
            Armor base(
                "Armure de chasseur rafistolée",
                "Une armure souple faite pour survivre aux mauvaises rencontres plutôt que briller dans une forge royale.",
                90,
                ArmorType::Leather,
                38,
                4,
                125
            );

            if (downgraded)
            {
                return Armor(
                    base.getName() + " - haute qualité abîmée",
                    base.getDescription() + " Qualité dégradée : l'armure était exceptionnelle, mais sa durabilité est tombée à 0 avant réparation. Elle reste haute qualité après réparation, sans récupérer son grade exceptionnel.",
                    std::max(1, (base.getValue() + 40) * 85 / 100),
                    base.getType(),
                    base.getMaxHpBonus() + 6,
                    base.getDamageReduction() + 1,
                    base.getMaxDurability() + 10
                );
            }

            if (!special) return base;

            return Armor(
                base.getName() + " — particularité renforcée",
                base.getDescription() + " Une faible particularité née de matériaux exceptionnels stabilise mieux les protections.",
                base.getValue() + 40,
                base.getType(),
                base.getMaxHpBonus() + 6,
                base.getDamageReduction() + 1,
                base.getMaxDurability() + 10
            );
        }

        return ArmorCatalog::createSimpleOutfit();
    }

    Consumable consumableFromName(const std::string& name)
    {
        std::string normalized = normalizeText(name);

        if (normalized == normalizeText("Petite potion de soin")) return ConsumableCatalog::createMinorHealingPotion();
        if (normalized == normalizeText("Potion de soin")) return ConsumableCatalog::createBasicHealingPotion();
        if (normalized == normalizeText("Potion de mana")) return ConsumableCatalog::createManaPotion();
        if (normalized == normalizeText("Potion de soin renforcée")) return ConsumableCatalog::createReinforcedHealingPotion();
        if (normalized == normalizeText("Potion de soin supérieure")) return ConsumableCatalog::createGreaterHealingPotion();
        if (normalized == normalizeText("Potion de soin majeure")) return ConsumableCatalog::createMajorHealingPotion();
        if (normalized == normalizeText("Potion de vitalité proportionnelle")) return ConsumableCatalog::createVitalityHealingPotion();
        if (normalized == normalizeText("Potion de vitalité royale")) return ConsumableCatalog::createRoyalVitalityHealingPotion();
        if (normalized == normalizeText("Potion d'élan proportionnel")) return ConsumableCatalog::createMomentumDamagePotion();
        if (normalized == normalizeText("Potion de garde proportionnelle")) return ConsumableCatalog::createGuardianPercentPotion();
        if (normalized == normalizeText("Fiole de rupture proportionnelle")) return ConsumableCatalog::createProportionalFragilityDebuffPotion();
        if (normalized == normalizeText("Petite potion de rage")) return ConsumableCatalog::createMinorDamagePotion();
        if (normalized == normalizeText("Potion de rage")) return ConsumableCatalog::createBasicDamagePotion();
        if (normalized == normalizeText("Potion de rage supérieure")) return ConsumableCatalog::createReinforcedDamagePotion();
        if (normalized == normalizeText("Potion de rage majeure")) return ConsumableCatalog::createGreaterDamagePotion();
        if (normalized == normalizeText("Potion de rage expérimentale")) return ConsumableCatalog::createExperimentalDamagePotion();
        if (normalized == normalizeText("Potion défensive")) return ConsumableCatalog::createDefensivePotion();
        if (normalized == normalizeText("Potion défensive supérieure")) return ConsumableCatalog::createGreaterDefensivePotion();
        if (normalized == normalizeText("Potion de précision")) return ConsumableCatalog::createPrecisionPotion();
        if (normalized == normalizeText("Fiole d'affaiblissement")) return ConsumableCatalog::createWeakeningDebuffPotion();
        if (normalized == normalizeText("Fiole de fragilisation")) return ConsumableCatalog::createFragilityDebuffPotion();
        if (normalized == normalizeText("Antidote simple")) return ConsumableCatalog::createAntidotePotion();
        if (normalized == normalizeText("Baume anti-brûlure")) return ConsumableCatalog::createBurnSalvePotion();
        if (normalized == normalizeText("Potion tiède anti-givre")) return ConsumableCatalog::createFrostResistancePotion();
        if (normalized == normalizeText("Potion isolante")) return ConsumableCatalog::createShockResistancePotion();
        if (normalized == normalizeText("Potion de voile élémentaire")) return ConsumableCatalog::createElementalWardPotion();
        if (normalized == normalizeText("Thé stabilisant")) return ConsumableCatalog::createStabilizingTea();
        if (normalized == normalizeText("Tonique de mineur")) return ConsumableCatalog::createMinerBracingTonic();
        if (normalized == normalizeText("Encre de concentration")) return ConsumableCatalog::createCartographerFocusInk();
        if (normalized == normalizeText("Purificateur au sel lunaire")) return ConsumableCatalog::createMoonSaltPurifier();
        if (normalized == normalizeText("Parchemin de pas de verre")) return ConsumableCatalog::createGlassStepScroll();
        if (normalized == normalizeText("Parchemin de ronce-lien")) return ConsumableCatalog::createVineSnareScroll();
        if (normalized == normalizeText("Encre de concentration d'archiviste")) return ConsumableCatalog::createArchivistFocusInk();
        if (normalized == normalizeText("Tisane de basilic des falaises")) return ConsumableCatalog::createCliffBasilTea();
        if (normalized == normalizeText("Ticket de diversion de foire")) return ConsumableCatalog::createCarnivalDiversionTicket();
        if (normalized == normalizeText("Fiole de garde-lucioles")) return ConsumableCatalog::createFireflyGuardVial();
        if (normalized == normalizeText("Lucky Potion")) return ConsumableCatalog::createLuckyPotion();
        if (normalized == normalizeText("Unlucky Potion")) return ConsumableCatalog::createUnluckyPotion();
        if (normalized == normalizeText("Fiole de fumée de secours")) return ConsumableCatalog::createSmokeEscapeVial();
        if (normalized == normalizeText("Parchemin d'étincelle arcanique")) return ConsumableCatalog::createArcaneSparkScroll();
        if (normalized == normalizeText("Parchemin de voile élémentaire")) return ConsumableCatalog::createElementalWardScroll();
        if (normalized == normalizeText("Parchemin de faille fragile")) return ConsumableCatalog::createResistanceRiftScroll();
        if (normalized == normalizeText("Parchemin de braise errante")) return ConsumableCatalog::createWanderingEmberScroll();
        if (normalized == normalizeText("Parchemin de purification mineure")) return ConsumableCatalog::createMinorPurificationScroll();
        if (normalized == normalizeText("Parchemin de purification volé")) return ConsumableCatalog::createMinorPurificationScroll();
        if (normalized == normalizeText("Parchemin de venin rampant")) return ConsumableCatalog::createCrawlingVenomScroll();
        if (normalized == normalizeText("Parchemin de venin rampant interdit")) return ConsumableCatalog::createCrawlingVenomScroll();

        if (normalized.find(normalizeText("particularité stable")) != std::string::npos)
        {
            bool reinforced = normalized.find(normalizeText("renforcée")) != std::string::npos;
            Consumable base = reinforced
                ? ConsumableCatalog::createReinforcedHealingPotion()
                : ConsumableCatalog::createBasicHealingPotion();
            return Consumable(
                base.getName() + " — particularité stable",
                base.getDescription() + " Une faible particularité issue de matériaux exceptionnels augmente légèrement son effet.",
                base.getValue() + 18,
                ConsumableType::Healing,
                base.getPower() + 8
            );
        }

        if (normalized.find(normalizeText("particularité agressive")) != std::string::npos)
        {
            bool superior = normalized.find(normalizeText("supérieure")) != std::string::npos;
            Consumable base = superior
                ? ConsumableCatalog::createReinforcedDamagePotion()
                : ConsumableCatalog::createBasicDamagePotion();
            return Consumable(
                base.getName() + " — particularité agressive",
                base.getDescription() + " Une faible particularité issue de matériaux exceptionnels augmente légèrement son effet.",
                base.getValue() + 20,
                ConsumableType::Damage,
                base.getPower() + 6
            );
        }

        return ConsumableCatalog::createBasicHealingPotion();
    }

    void applySavedWeaponDurability(Weapon& weapon, int savedDurability)
    {
        if (weapon.isIndestructible())
        {
            return;
        }

        int loss = weapon.getMaxDurability() - savedDurability;

        if (loss > 0)
        {
            weapon.loseDurability(loss);
        }
    }

    void applySavedArmorDurability(Armor& armor, int savedDurability)
    {
        if (armor.isIndestructible())
        {
            return;
        }

        int loss = armor.getMaxDurability() - savedDurability;

        if (loss > 0)
        {
            armor.loseDurability(loss);
        }
    }

    std::string normalizeText(const std::string& value)
    {
        std::string normalized;

        for (unsigned char character : value)
        {
            if (std::isalnum(character))
            {
                normalized += static_cast<char>(std::tolower(character));
            }
        }

        return normalized;
    }

    DifficultyMode difficultyFromText(const std::string& value)
    {
        std::string normalized = normalizeText(value);

        if (normalized == "facile" || normalized == "easy")
        {
            return DifficultyMode::Easy;
        }

        if (normalized == "difficile" || normalized == "hard")
        {
            return DifficultyMode::Hard;
        }

        if (normalized == "cauchemar" || normalized == "nightmare")
        {
            return DifficultyMode::Nightmare;
        }

        if (normalized == "lethal" || normalized == "lthal" || normalized == "mortel")
        {
            return DifficultyMode::Lethal;
        }

        return DifficultyMode::Normal;
    }

    std::string difficultyToText(DifficultyMode difficulty)
    {
        switch (difficulty)
        {
            case DifficultyMode::Easy:
                return "Facile";

            case DifficultyMode::Hard:
                return "Difficile";

            case DifficultyMode::Nightmare:
                return "Cauchemar";

            case DifficultyMode::Lethal:
                return "Léthal";

            case DifficultyMode::Normal:
            default:
                return "Normal";
        }
    }

    CharacterRace raceFromText(const std::string& value)
    {
        std::vector<CharacterRace> races = {
            CharacterRace::Human,
            CharacterRace::Elf,
            CharacterRace::DarkElf,
            CharacterRace::Dwarf,
            CharacterRace::Gnome,
            CharacterRace::Halfling,
            CharacterRace::Tiefling,
            CharacterRace::Aasimar,
            CharacterRace::Kitsune,
            CharacterRace::Fairy,
            CharacterRace::HalfDragon,
            CharacterRace::Orc,
            CharacterRace::Vampire,
            CharacterRace::Demon,
            CharacterRace::SemiHuman,
            CharacterRace::SemiWolf,
            CharacterRace::SemiFox,
            CharacterRace::SemiDog,
            CharacterRace::SemiCat,
            CharacterRace::SemiLizard,
            CharacterRace::SemiBird,
            CharacterRace::ForgeAutomaton,
            CharacterRace::AwakenedSlime,
            CharacterRace::CounterGoblin,
            CharacterRace::MinerKobold,
            CharacterRace::ScholarSkeleton,
            CharacterRace::Other
        };

        std::string normalized = normalizeText(value);

        for (CharacterRace race : races)
        {
            if (normalizeText(characterRaceToText(race)) == normalized)
            {
                return race;
            }
        }

        return CharacterRace::Human;
    }

}
