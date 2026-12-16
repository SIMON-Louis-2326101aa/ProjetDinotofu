// EN: UiLocalizationSystem.hpp provides OS language detection, global FR/EN (and extensible .lang pack) preferences, and automatic UI text translation.
// FR: UiLocalizationSystem.hpp fournit la détection de langue OS, la préférence globale FR/EN (et packs .lang extensibles) et la traduction automatique des textes d'interface.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#ifndef INCLUDE_CORE_UILOCALIZATIONSYSTEM_HPP
#define INCLUDE_CORE_UILOCALIZATIONSYSTEM_HPP

#include <string>
#include <vector>

struct UiLanguageDescriptor
{
    std::string code;         // e.g. "fr", "en", "es"
    std::string displayName;  // e.g. "Français (FR)", "English (EN)"
    bool builtIn = false;
};

class UiLocalizationSystem
{
public:
    // Detects OS locale: "fr" for French locales, "en" for English or any other locale by default.
    static std::string detectSystemLanguageCode();
    static std::string normalizeLanguageCode(const std::string& rawCode);

    // Global preference persistence (independent from individual characters/accounts).
    static std::string defaultPreferencesFilePath();
    static void initializeFromGlobalPreferences();
    static bool loadPreferencesFromFile(const std::string& filePath);
    static bool savePreferencesToFile(const std::string& filePath);
    static bool saveGlobalPreferences();

    static std::string currentLanguageCode();
    static std::string currentLanguageDisplayName();
    static bool hasUserChosenLanguage();
    static void setLanguage(const std::string& code, bool markUserChosen = true, bool persist = true);

    // Discovers built-in FR/EN plus any external assets/lang/<code>.lang files.
    static std::vector<UiLanguageDescriptor> availableLanguages();
    static int loadExternalLanguagePackFromFile(const std::string& langCode, const std::string& filePath);

    // Translates French source UI strings to the active language (no-op in "fr", exact + smart prefix fallback in other languages).
    static std::string translate(const std::string& frenchText);

    // Interactive terminal selector (shown on first launch before accounts, and accessible from AccountMenu / Settings).
    static void openLanguageSelector(bool firstLaunch);
};

#endif
