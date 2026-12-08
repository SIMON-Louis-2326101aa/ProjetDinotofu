// EN: TextUtils.cpp implements shared UTF-8 French text normalization and JSON escaping utilities.
// FR: TextUtils.cpp implémente les utilitaires partagés de normalisation texte UTF-8 française et d'échappement JSON.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#include "core/TextUtils.hpp"

#include <algorithm>
#include <cctype>

namespace TextUtils
{
    std::string toLowerUtf8(const std::string& value)
    {
        std::string out;
        out.reserve(value.size());

        for (std::size_t i = 0; i < value.size(); ++i)
        {
            const unsigned char c = static_cast<unsigned char>(value[i]);
            if (c < 0x80)
            {
                out.push_back(static_cast<char>(std::tolower(c)));
                continue;
            }

            // Common 2-byte UTF-8 French uppercase letters (U+00C0..U+00DD -> U+00E0..U+00FD, plus Œ U+0152 -> œ U+0153).
            if (i + 1 < value.size())
            {
                const unsigned char next = static_cast<unsigned char>(value[i + 1]);
                if (c == 0xC3 && next >= 0x80 && next <= 0x9E && next != 0x97)
                {
                    out.push_back(static_cast<char>(0xC3));
                    out.push_back(static_cast<char>(next + 0x20));
                    ++i;
                    continue;
                }
                if (c == 0xC5 && next == 0x92)
                {
                    out.push_back(static_cast<char>(0xC5));
                    out.push_back(static_cast<char>(0x93));
                    ++i;
                    continue;
                }
            }

            out.push_back(static_cast<char>(c));
        }
        return out;
    }

    bool containsInsensitive(const std::string& haystack, const std::string& needle)
    {
        if (needle.empty()) return true;
        return toLowerUtf8(haystack).find(toLowerUtf8(needle)) != std::string::npos;
    }

    bool containsAny(const std::string& haystack, std::initializer_list<const char*> terms)
    {
        const std::string normalized = toLowerUtf8(haystack);
        for (const char* term : terms)
        {
            if (term != nullptr && term[0] != '\0'
                && normalized.find(toLowerUtf8(term)) != std::string::npos)
            {
                return true;
            }
        }
        return false;
    }

    std::string trim(const std::string& value)
    {
        const auto first = std::find_if(value.begin(), value.end(), [](unsigned char c) {
            return !std::isspace(c);
        });
        if (first == value.end()) return "";
        const auto last = std::find_if(value.rbegin(), value.rend(), [](unsigned char c) {
            return !std::isspace(c);
        }).base();
        return std::string(first, last);
    }

    bool startsWith(const std::string& value, const std::string& prefix)
    {
        return value.size() >= prefix.size() && value.compare(0, prefix.size(), prefix) == 0;
    }

    bool endsWith(const std::string& value, const std::string& suffix)
    {
        return value.size() >= suffix.size()
            && value.compare(value.size() - suffix.size(), suffix.size(), suffix) == 0;
    }

    std::string jsonEscape(const std::string& value)
    {
        std::string out;
        out.reserve(value.size() + 8);
        for (char c : value)
        {
            switch (c)
            {
                case '\\': out += "\\\\"; break;
                case '"': out += "\\\""; break;
                case '\n': out += "\\n"; break;
                case '\r': out += "\\r"; break;
                case '\t': out += "\\t"; break;
                default: out.push_back(c); break;
            }
        }
        return out;
    }
}
