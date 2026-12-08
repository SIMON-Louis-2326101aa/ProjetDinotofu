// EN: TextUtils.hpp centralizes UTF-8 French lowercase normalization, substring matching, trimming, and JSON escaping helpers.
// FR: TextUtils.hpp centralise la mise en minuscules UTF-8 française, la recherche de sous-chaînes, le nettoyage d'espaces et l'échappement JSON.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#ifndef INCLUDE_CORE_TEXTUTILS_HPP
#define INCLUDE_CORE_TEXTUTILS_HPP

#include <initializer_list>
#include <string>

namespace TextUtils
{
    std::string toLowerUtf8(const std::string& value);
    bool containsInsensitive(const std::string& haystack, const std::string& needle);
    bool containsAny(const std::string& haystack, std::initializer_list<const char*> terms);
    std::string trim(const std::string& value);
    bool startsWith(const std::string& value, const std::string& prefix);
    bool endsWith(const std::string& value, const std::string& suffix);
    std::string jsonEscape(const std::string& value);
}

#endif
