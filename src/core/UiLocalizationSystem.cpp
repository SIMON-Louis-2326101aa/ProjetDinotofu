// EN: UiLocalizationSystem.cpp implements OS locale detection, global preference storage, external .lang packs, and central FR->EN/custom UI translation.
// FR: UiLocalizationSystem.cpp implémente la détection de locale OS, la persistance de préférence globale, les packs .lang externes et la traduction centrale FR->EN/custom.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#include "core/UiLocalizationSystem.hpp"

#include "core/AppPaths.hpp"
#include "core/Console.hpp"
#include "core/TextUtils.hpp"
#include "interface/TerminalColorizer.hpp"
#include "interface/TerminalInterface.hpp"
#include "interface/TerminalInterface.hpp"
#include "interface/menu/common/MessageScreen.hpp"
#include "interface/model/MenuScreen.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <unordered_map>
#include <utility>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace
{
    bool gInitialized = false;
    bool gUserChosen = false;
    std::string gActiveLanguage = "fr";
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>> gExternalTables;

    std::string trimCopy(const std::string& s)
    {
        return TextUtils::trim(s);
    }

    const std::unordered_map<std::string, std::string>& builtInEnglishExactTable()
    {
        static const std::unordered_map<std::string, std::string> table = {
            // Entry, Accounts & Characters
            {"COMPTES LOCAUX", "LOCAL ACCOUNTS"},
            {"Sauvegardes locales", "Local saves"},
            {"Créer / utiliser un nouveau compte", "Create / use a new account"},
            {"Importer un compte extrait", "Import an exported account"},
            {"PERSONNAGES DU COMPTE", "ACCOUNT CHARACTERS"},
            {"Créer un nouveau personnage", "Create a new character"},
            {"Se déconnecter du compte", "Log out of account"},
            {"PERSONNAGE SÉLECTIONNÉ", "SELECTED CHARACTER"},
            {"ACTIONS DU PERSONNAGE", "CHARACTER ACTIONS"},
            {"Charger ce personnage", "Load this character"},
            {"Retour", "Back"},
            {"Annuler", "Cancel"},
            {"Continuer", "Continue"},
            {"Inspecter", "Inspect"},
            {"Page précédente", "Previous page"},
            {"Page suivante", "Next page"},
            {"[Verrouillé]", "[Locked]"},
            {"Réponse : ", "Choice: "},
            {"Appuie sur Entrée pour continuer...", "Press Enter to continue..."},
            {"Valide pour continuer.", "Press Enter to continue."},
            {"Information affichée sans saisie obligatoire.", "Information displayed without required input."},
            {"Accès rapides hors combat", "Out-of-combat quick access"},

            // Combat & exploration UI
            {"COMBAT", "COMBAT"},
            {"RÉSULTAT DU COMBAT", "COMBAT RESULT"},
            {"ATTAQUE ESQUIVÉE", "ATTACK DODGED"},
            {"ATTAQUE DÉVIÉE", "ATTACK DEFLECTED"},
            {"ASSAUT DÉVIÉ", "ASSAULT DEFLECTED"},
            {"POTION DE SOIN", "HEALING POTION"},
            {"POTION DE SOIN INTROUVABLE", "HEALING POTION NOT FOUND"},
            {"ATTAQUE SIMPLE", "BASIC ATTACK"},
            {"Attaque simple", "Basic attack"},
            {"Posture défensive", "Defensive stance"},
            {"Se défendre", "Defend"},
            {"Boire une potion de soin", "Drink a healing potion"},
            {"Utiliser une potion de dégâts", "Use a damage potion"},
            {"Compétence active", "Active skill"},
            {"Actions tactiques", "Tactical actions"},
            {"Observer", "Observe"},
            {"Fuir", "Flee"},
            {"VICTOIRE", "VICTORY"},
            {"DÉFAITE", "DEFEAT"},
            {"NIVEAU SUPÉRIEUR", "LEVEL UP"},
            {"NOUVELLE COMPÉTENCE PASSIVE", "NEW PASSIVE SKILL"},
            {"MORT RACONTÉE", "NARRATED DEATH"},
            {"REGISTRE DES MORTS", "DEATH REGISTRY"},

            // Social, Romance & Adventurer Network
            {"RENCONTRES & RELATIONS LOCALES", "LOCAL ENCOUNTERS & RELATIONSHIPS"},
            {"Rencontres en ville & Relations", "City Encounters & Relationships"},
            {"Rencontrer un nouveau visage en ville", "Meet a new face in town"},
            {"NOUVELLE RENCONTRE", "NEW ENCOUNTER"},
            {"Passer un moment ensemble", "Spend time together"},
            {"Engager la quête de la Bague de Lien", "Start the Ring of Bond quest"},
            {"BAGUE DE LIEN", "RING OF BOND"},
            {"FORGE DE LA BAGUE", "FORGING THE RING"},
            {"BÉNÉDICTION", "BLESSING"},
            {"MARIAGE", "MARRIAGE"},
            {"SÉPARATION", "SEPARATION"},
            {"RECHERCHE DE COUPLE", "ROMANCE PREFERENCE"},
            {"STATUT D'ÉQUIPE", "TEAM STATUS"},
            {"COULEUR DU NOM JOUEUR", "PLAYER NAME COLOR"},
            {"NOUVEL AVENTURIER", "NEW ADVENTURER"},
            {"Réseau d'aventuriers locaux (120+ & illimité)", "Local Adventurer Network (120+ & unlimited)"},
            {"Chercher un nouvel aventurier en taverne", "Look for a new adventurer at the tavern"},
            {"Changer le statut d'équipe", "Change team status"},
            {"Résumé de la ville", "City summary"},
            {"Boutiques et comptoirs", "Shops and counters"},
            {"Auberge locale", "Local inn"},
            {"INFOS UTILES", "USEFUL INFO"},
            {"OPTIONS DE PARTIE", "GAME OPTIONS"},
            {"OPTIONS DE SAUVEGARDE", "SAVE OPTIONS"},
            {"SAUVEGARDE", "SAVE"},
            {"COULEURS TERMINAL", "TERMINAL COLORS"},
            {"VITESSE DES PAUSES", "PAUSE SPEED"},
            {"AFFICHAGE COMBAT", "COMBAT DISPLAY"},
            {"GARDIEN DU MONDE", "WORLD GUARDIAN"},
            {"COMPAGNON DINOTOFU", "DINOTOFU COMPANION"},
            {"JOURNAL BÊTA", "BETA LOG"},
            {"INVENTAIRE", "INVENTORY"},
            {"BESTIAIRE", "BESTIARY"},
            {"ÉQUIPEMENT DÉTAILLÉ", "DETAILED EQUIPMENT"},
            {"FICHE PERSONNAGE", "CHARACTER SHEET"},
            {"STATISTIQUES", "STATISTICS"},
            {"HISTOIRE", "STORY"},
            {"BIENVENUE DANS DINOTOFU", "WELCOME TO DINOTOFU"},
            {"TITRES DE SESSION", "SESSION TITLES"},
            {"SAISIE REFUSÉE", "INPUT REJECTED"},
            {"SAISIE TROP COURTE", "INPUT TOO SHORT"},
            {"SAISIE TROP LONGUE", "INPUT TOO LONG"},
            {"GROUPE COMPLET", "PARTY FULL"},
            {"ENGAGER UNE RECRUE", "HIRE A RECRUIT"},
            {"RECRUE RENVOYÉE", "RECRUIT DISMISSED"},

            // Character creation
            {"DIFFICULTÉ", "DIFFICULTY"},
            {"Facile", "Easy"},
            {"Normal", "Normal"},
            {"Difficile", "Hard"},
            {"Cauchemar", "Nightmare"},
            {"Léthal", "Lethal"},
            {"RÈGLE DE MORT", "DEATH RULE"},
            {"CHOIX DE LA RACE", "RACE SELECTION"},
            {"CHOIX DE LA CLASSE", "CLASS SELECTION"},
            {"PRÉSENTATION VISUELLE", "VISUAL PRESENTATION"},
            {"MORPHOLOGIE", "BODY MORPHOLOGY"},
            {"SESSION", "SESSION"},
            {"Solo", "Solo"},

            // Main activity & character menus
            {"MENU DE VOYAGE", "TRAVEL MENU"},
            {"PARAMÈTRES", "SETTINGS"},
            {"Réglages modifiables à tout moment", "Settings adjustable anytime"},
            {"Sauvegarder", "Save"},
            {"Sauvegarder et quitter", "Save and quit"},
            {"Sauvegarder et retourner au Menu de voyage", "Save and return to Travel Menu"},
            {"ATTRIBUTS D&D", "D&D ATTRIBUTES"},
            {"TIRAGE INITIAL DES ATTRIBUTS D&D", "INITIAL D&D ATTRIBUTE ROLL"},
            {"ATTRIBUTS DE DÉPART GRAVÉS", "STARTING ATTRIBUTES SAVED"},
            {"ARCHIVES DES MORTS, CICATRICES & HÉRITAGE", "DEATH ARCHIVES, SCARS & LEGACY"},
            {"QG DU CLAN", "CLAN HEADQUARTERS"},
            {"TRAVAUX ET AMÉLIORATIONS", "UPGRADES & CONSTRUCTION"},
            {"ATELIER DE FORGE DU CLAN", "CLAN BLACKSMITH WORKSHOP"},
            {"ATELIER D'ALCHIMIE DU CLAN", "CLAN ALCHEMY WORKSHOP"},
            {"SALLE D'ENTRAÎNEMENT DU CLAN", "CLAN TRAINING HALL"},
            {"LOGISTIQUE & CONVOIS DU CLAN", "CLAN LOGISTICS & CONVOYS"},
            {"RELATIONS & QUÊTE DE LA BAGUE DE LIEN", "RELATIONSHIPS & RING OF BOND QUEST"},

            // Common actions
            {"Personnage", "Character"},
            {"Inventaire", "Inventory"},
            {"Boutiques", "Shops"},
            {"Guilde", "Guild"},
            {"Exploration", "Exploration"},
            {"Combat", "Combat"},
            {"Quêtes", "Quests"},
            {"Attributs", "Attributes"},
            {"Compétences", "Skills"},
            {"Équipe", "Party"},
            {"Maison principale", "Main Home"},
            {"Dormir chez soi — gratuit", "Sleep at home — free"},
            {"Partager le repas maison du jour", "Share today's home-cooked meal"},
            {"État du QG", "HQ Status"},
            {"Gérer les lits / membres", "Manage beds / residents"},
            {"Consulter le tableau de quêtes", "Check clan quest board"},
            {"Travaux et améliorations", "Upgrades & construction"},
            {"Organiser une fête de QG", "Host an HQ celebration"},
            {"Récupérer la caisse de missions", "Collect mission chest"},
            {"Passer au bar / salle commune", "Visit common room / bar"},
            {"Infirmerie du clan", "Clan Infirmary"},
            {"Bibliothèque arcanique", "Arcane Library"},
            {"Salle d'entraînement du clan", "Clan Training Hall"},
            {"Rivalités de clans", "Clan Rivalries"}
        };
        return table;
    }

    const std::vector<std::pair<std::string, std::string>>& builtInEnglishPrefixes()
    {
        static const std::vector<std::pair<std::string, std::string>> prefixes = {
            {"Comptes trouvés : ", "Accounts found: "},
            {"Personnage : ", "Character: "},
            {"Race / classe : ", "Race / class: "},
            {"Niveau : ", "Level: "},
            {"Difficulté : ", "Difficulty: "},
            {"Règle de mort : ", "Death rule: "},
            {"Jour actuel : ", "Current day: "},
            {"Argent : ", "Money: "},
            {"Argent total : ", "Total money: "},
            {"PV : ", "HP: "},
            {"Points disponibles : ", "Available points: "},
            {"Plafond actuel : ", "Current cap: "},
            {"Classe d'Armure (CA D&D 2014) : ", "Armor Class (D&D 2014 AC): "},
            {"Bâtiment niveau ", "Building level "},
            {"Ville : ", "City: "},
            {"Implantation : ", "Location: "},
            {"Caisse de missions : ", "Mission chest: "},
            {"Spécialisation : ", "Specialization: "},
            {"Fréquence actuelle des indications : ", "Current hint frequency: "},
            {"Affichage combat : ", "Combat display: "},
            {"Vitesse des pauses : ", "Pause speed: "},
            {"Couleurs terminal (ANSI) : ", "Terminal colors (ANSI): "},
            {"Titres cachés : ", "Hidden titles: "},
            {"Posture de tir à l'arc : ", "Bow draw stance: "},
            {"Raccourcis : 0 / retour = précédent | ? / aide = choix valides", "Shortcuts: 0 / back = previous | ? / help = valid choices"},
            {"CHEZ TOI — ", "YOUR HOME — "},
            {"AUBERGE — ", "INN — "},
            {"LOGEMENT PRINCIPAL — ", "MAIN HOME — "},
            {"VILLE — ", "CITY — "},
            {"RÉSEAU D'AVENTURIERS — ", "ADVENTURER NETWORK — "},
            {"VIE DE FOYER — ", "HOME LIFE — "},
            {"LIEN AVEC ", "BOND WITH "},
            {"Couleur du nom joueur : ", "Player name color: "},
            {"Recherche de couple : ", "Romance search: "},
            {"Recherche couple : ", "Romance search: "},
            {"Statut d'équipe : ", "Team status: "},
            {"Statut équipe : ", "Team status: "},
            {"Statut d'équipe actif : ", "Active team status: "},
            {"Ville actuelle : ", "Current city: "},
            {"Rang actuel : ", "Current rank: "},
            {"Date : ", "Date: "},
            {"Moment : ", "Time of day: "},
            {"Argent séparé : ", "Separate money: "},
            {"Résultat : ", "Result: "},
            {"Vainqueur : ", "Winner: "},
            {"Vaincu : ", "Defeated: "},
            {"Combattant 1 : ", "Fighter 1: "},
            {"Combattant 2 : ", "Fighter 2: "},
            {"PV combattant 1 : ", "Fighter 1 HP: "},
            {"PV combattant 2 : ", "Fighter 2 HP: "},
            {"Soin annoncé : ", "Expected heal: "},
            {"Soin réel : ", "Actual heal: "},
            {"Proximité actuelle : ", "Current affinity: "},
            {"Origine : ", "Origin: "},
            {"Métier : ", "Profession: "},
            {"Classe : ", "Class: "},
            {"Race : ", "Race: "},
            {"Nom : ", "Name: "},
            {"Description : ", "Description: "},
            {"Durabilité : ", "Durability: "},
            {"État : ", "State: "},
            {"Fréquence : ", "Frequency: "},
            {"Affichage combat actif : ", "Active combat display: "},
            {"Indications : ", "Hints: "},
            {"Tour ", "Turn "},
            {"Page ", "Page "}
        };
        return prefixes;
    }

    const std::vector<std::pair<std::string, std::string>>& builtInEnglishPhrases()
    {
        static const std::vector<std::pair<std::string, std::string>> phrases = {
            {"option(s) verrouillée(s)", "locked option(s)"},
            {"personne(s) connue(s) dans cette ville", "known local(s) in this city"},
            {"profil(s) dans cette ville", "profile(s) in this city"},
            {"(120+ au monde + rencontres infinies)", "(120+ worldwide + infinite encounters)"},
            {"Proximité ", "Affinity "},
            {"proximité ", "affinity "},
            {"activées (auto TTY)", "enabled (auto TTY)"},
            {"activées", "enabled"},
            {"désactivées", "disabled"},
            {"affichés", "shown"},
            {"masqués", "hidden"},
            {"concis", "concise"},
            {"détaillé", "detailed"},
            {"Ouvert(e) (ON)", "Open (ON)"},
            {"Fermé(e) (OFF — sauf ~10 % têtus)", "Closed (OFF — except ~10% stubborn)"},
            {"Ouvert (recrute + offres d'équipe)", "Open (recruiting + team offers)"},
            {"Recrutement uniquement (je recrute)", "Recruiting only"},
            {"Recherche d'équipe (être recruté)", "Seeking a team"},
            {"Aucun / Solo (OFF — sauf ~10 % têtus)", "None / Solo (OFF — except ~10% stubborn)"},
            {"Cyan vif (défaut)", "Bright Cyan (default)"},
            {"Or / Jaune", "Gold / Yellow"},
            {"Vert émeraude", "Emerald Green"},
            {"Magenta / Violet", "Magenta / Violet"},
            {"Bleu ciel", "Sky Blue"},
            {"Corail / Orange", "Coral / Orange"},
            {"Blanc éclatant", "Bright White"},
            {"[actif]", "[active]"},
            {"[rencontré(e)]", "[met]"},
            {"[rencontré]", "[met]"},
            {"coup critique", "critical hit"},
            {"dégâts", "damage"},
            {"PV", "HP"},
            {"PM", "MP"}
        };
        return phrases;
    }

    std::string translateSingleSegment(const std::string& segment)
    {
        if (segment.empty()) return segment;
        if (segment == "LANGUAGE" || segment.rfind("Language:", 0) == 0 || segment.rfind("Language :", 0) == 0)
        {
            return segment;
        }

        const auto extIt = gExternalTables.find(gActiveLanguage);
        if (extIt != gExternalTables.end())
        {
            const auto exact = extIt->second.find(segment);
            if (exact != extIt->second.end())
            {
                return exact->second;
            }
            for (const auto& [src, dst] : extIt->second)
            {
                if (src.size() >= 4 && segment.rfind(src, 0) == 0)
                {
                    return dst + segment.substr(src.size());
                }
            }
        }

        if (gActiveLanguage == "en")
        {
            const auto& exactTable = builtInEnglishExactTable();
            auto it = exactTable.find(segment);
            if (it != exactTable.end())
            {
                return it->second;
            }

            std::string working = segment;
            for (const auto& [prefixFr, prefixEn] : builtInEnglishPrefixes())
            {
                if (working.rfind(prefixFr, 0) == 0)
                {
                    working = prefixEn + working.substr(prefixFr.size());
                    break;
                }
            }

            for (const auto& [frPhrase, enPhrase] : builtInEnglishPhrases())
            {
                std::size_t pos = 0;
                while ((pos = working.find(frPhrase, pos)) != std::string::npos)
                {
                    working.replace(pos, frPhrase.size(), enPhrase);
                    pos += enPhrase.size();
                }
            }
            return working;
        }

        return segment;
    }

    std::string extractJsonStringField(const std::string& content, const std::string& fieldName, const std::string& fallback)
    {
        const std::string needle = "\"" + fieldName + "\"";
        const std::size_t keyPos = content.find(needle);
        if (keyPos == std::string::npos) return fallback;
        const std::size_t colonPos = content.find(':', keyPos + needle.size());
        if (colonPos == std::string::npos) return fallback;
        const std::size_t q1 = content.find('"', colonPos + 1);
        if (q1 == std::string::npos) return fallback;
        const std::size_t q2 = content.find('"', q1 + 1);
        if (q2 == std::string::npos) return fallback;
        return content.substr(q1 + 1, q2 - q1 - 1);
    }

    bool extractJsonBoolField(const std::string& content, const std::string& fieldName, bool fallback)
    {
        const std::string needle = "\"" + fieldName + "\"";
        const std::size_t keyPos = content.find(needle);
        if (keyPos == std::string::npos) return fallback;
        const std::size_t colonPos = content.find(':', keyPos + needle.size());
        if (colonPos == std::string::npos) return fallback;
        const std::string tail = content.substr(colonPos + 1, 16);
        if (tail.find("true") != std::string::npos) return true;
        if (tail.find("false") != std::string::npos) return false;
        return fallback;
    }

    std::string displayNameForCode(const std::string& code)
    {
        if (code == "fr") return "Français (FR)";
        if (code == "en") return "English (EN)";
        if (code == "es") return "Español (ES)";
        if (code == "de") return "Deutsch (DE)";
        if (code == "it") return "Italiano (IT)";
        if (code == "pt") return "Português (PT)";
        if (code == "ja") return "日本語 (JA)";
        std::string upper = code;
        std::transform(upper.begin(), upper.end(), upper.begin(), [](unsigned char c) {
            return static_cast<char>(std::toupper(c));
        });
        return "Pack externe (" + upper + ")";
    }

    void ensureExternalPackLoaded(const std::string& code)
    {
        if (code == "fr") return;
        if (gExternalTables.find(code) != gExternalTables.end()) return;
        const std::filesystem::path packPath(AppPaths::assetsPath("lang/" + code + ".lang"));
        if (std::filesystem::exists(packPath))
        {
            UiLocalizationSystem::loadExternalLanguagePackFromFile(code, packPath.string());
        }
        else
        {
            gExternalTables[code] = {};
        }
    }
}

std::string UiLocalizationSystem::normalizeLanguageCode(const std::string& rawCode)
{
    std::string low = TextUtils::toLowerUtf8(trimCopy(rawCode));
    if (low.empty()) return "en";
    const std::size_t sep = low.find_first_of("_-.");
    if (sep != std::string::npos)
    {
        low = low.substr(0, sep);
    }
    if (low.size() > 8) low = low.substr(0, 8);
    std::string clean;
    for (char c : low)
    {
        if (c >= 'a' && c <= 'z') clean.push_back(c);
    }
    return clean.empty() ? "en" : clean;
}

std::string UiLocalizationSystem::detectSystemLanguageCode()
{
#if defined(_WIN32)
    LANGID langId = GetUserDefaultUILanguage();
    WORD primary = PRIMARYLANGID(langId);
    if (primary == LANG_FRENCH) return "fr";
    return "en";
#else
    const char* envCandidates[] = {"LC_ALL", "LC_MESSAGES", "LANG"};
    for (const char* envName : envCandidates)
    {
        const char* val = std::getenv(envName);
        if (val != nullptr && val[0] != '\0')
        {
            const std::string norm = normalizeLanguageCode(val);
            if (norm == "fr") return "fr";
            if (norm == "c" || norm == "posix") continue;
            return "en";
        }
    }
    return "en";
#endif
}

std::string UiLocalizationSystem::defaultPreferencesFilePath()
{
    return (std::filesystem::path(AppPaths::savesRoot()) / "global_preferences.json").string();
}

void UiLocalizationSystem::initializeFromGlobalPreferences()
{
    if (gInitialized) return;
    gInitialized = true;
    if (!loadPreferencesFromFile(defaultPreferencesFilePath()))
    {
        gActiveLanguage = detectSystemLanguageCode();
        gUserChosen = false;
    }
    ensureExternalPackLoaded(gActiveLanguage);
}

bool UiLocalizationSystem::loadPreferencesFromFile(const std::string& filePath)
{
    std::ifstream in(filePath);
    if (!in.is_open()) return false;
    std::ostringstream buffer;
    buffer << in.rdbuf();
    const std::string content = buffer.str();
    if (content.empty()) return false;

    const std::string lang = extractJsonStringField(content, "language", "");
    if (lang.empty()) return false;
    gActiveLanguage = normalizeLanguageCode(lang);
    gUserChosen = extractJsonBoolField(content, "languageChosenByUser", true);
    const std::string playerColor = extractJsonStringField(content, "playerNameColor", "");
    if (!playerColor.empty())
    {
        TerminalColorizer::setPlayerColorId(playerColor, false);
    }

    const std::string pauseMode = extractJsonStringField(content, "pauseMode", "");
    if (pauseMode == "fast")
    {
        Console::setPauseMode(ConsolePauseMode::Fast);
    }
    else if (pauseMode == "instant")
    {
        Console::setPauseMode(ConsolePauseMode::Instant);
    }
    else if (pauseMode == "normal")
    {
        Console::setPauseMode(ConsolePauseMode::Normal);
    }

    const std::string hintFreq = extractJsonStringField(content, "hintFrequency", "");
    const bool hasConcise = content.find("\"conciseCombatDisplay\"") != std::string::npos;
    if (!hintFreq.empty() || hasConcise)
    {
        TerminalInterface::syncDisplayPreferences(
            hintFreq.empty() ? TerminalInterface::getActiveHintFrequency() : hintFreq,
            hasConcise ? extractJsonBoolField(content, "conciseCombatDisplay", false) : TerminalInterface::isConciseCombatDisplay()
        );
    }

    if (content.find("\"ansiColorsEnabled\"") != std::string::npos)
    {
        Console::setAnsiColorUserEnabled(extractJsonBoolField(content, "ansiColorsEnabled", true));
    }

    gInitialized = true;
    ensureExternalPackLoaded(gActiveLanguage);
    return true;
}

bool UiLocalizationSystem::savePreferencesToFile(const std::string& filePath)
{
    std::error_code ec;
    const std::filesystem::path p(filePath);
    if (p.has_parent_path())
    {
        std::filesystem::create_directories(p.parent_path(), ec);
    }
    std::ofstream out(filePath, std::ios::trunc);
    if (!out.is_open()) return false;
    std::string pauseModeKey = "normal";
    if (Console::getPauseMode() == ConsolePauseMode::Fast) pauseModeKey = "fast";
    else if (Console::getPauseMode() == ConsolePauseMode::Instant) pauseModeKey = "instant";
    out << "{\n"
        << "  \"language\": \"" << TextUtils::jsonEscape(gActiveLanguage) << "\",\n"
        << "  \"languageChosenByUser\": " << (gUserChosen ? "true" : "false") << ",\n"
        << "  \"playerNameColor\": \"" << TextUtils::jsonEscape(TerminalColorizer::currentPlayerColorId()) << "\",\n"
        << "  \"pauseMode\": \"" << pauseModeKey << "\",\n"
        << "  \"hintFrequency\": \"" << TextUtils::jsonEscape(TerminalInterface::getActiveHintFrequency()) << "\",\n"
        << "  \"conciseCombatDisplay\": " << (TerminalInterface::isConciseCombatDisplay() ? "true" : "false") << ",\n"
        << "  \"ansiColorsEnabled\": " << (Console::isAnsiColorUserEnabled() ? "true" : "false") << "\n"
        << "}\n";
    return out.good();
}

bool UiLocalizationSystem::saveGlobalPreferences()
{
    return savePreferencesToFile(defaultPreferencesFilePath());
}

std::string UiLocalizationSystem::currentLanguageCode()
{
    if (!gInitialized) initializeFromGlobalPreferences();
    return gActiveLanguage;
}

std::string UiLocalizationSystem::currentLanguageDisplayName()
{
    return displayNameForCode(currentLanguageCode());
}

bool UiLocalizationSystem::hasUserChosenLanguage()
{
    if (!gInitialized) initializeFromGlobalPreferences();
    return gUserChosen;
}

void UiLocalizationSystem::setLanguage(const std::string& code, bool markUserChosen, bool persist)
{
    gInitialized = true;
    gActiveLanguage = normalizeLanguageCode(code);
    if (markUserChosen) gUserChosen = true;
    gExternalTables.erase(gActiveLanguage);
    ensureExternalPackLoaded(gActiveLanguage);
    if (persist) saveGlobalPreferences();
}

std::vector<UiLanguageDescriptor> UiLocalizationSystem::availableLanguages()
{
    std::vector<UiLanguageDescriptor> list = {
        {"fr", "Français (FR)", true},
        {"en", "English (EN)", true}
    };

    std::error_code ec;
    const std::filesystem::path langDir(AppPaths::assetsPath("lang"));
    if (std::filesystem::exists(langDir, ec) && std::filesystem::is_directory(langDir, ec))
    {
        for (const auto& entry : std::filesystem::directory_iterator(langDir, ec))
        {
            if (!entry.is_regular_file(ec)) continue;
            if (entry.path().extension() != ".lang") continue;
            const std::string code = normalizeLanguageCode(entry.path().stem().string());
            if (code == "fr" || code == "en" || code == "template") continue;
            bool exists = false;
            for (const auto& item : list)
            {
                if (item.code == code) { exists = true; break; }
            }
            if (!exists)
            {
                list.push_back({code, displayNameForCode(code), false});
            }
        }
    }
    return list;
}

int UiLocalizationSystem::loadExternalLanguagePackFromFile(const std::string& langCode, const std::string& filePath)
{
    const std::string code = normalizeLanguageCode(langCode);
    std::unordered_map<std::string, std::string>& table = gExternalTables[code];
    table.clear();

    std::ifstream in(filePath);
    if (!in.is_open()) return 0;

    int count = 0;
    std::string line;
    while (std::getline(in, line))
    {
        const std::string trimmed = trimCopy(line);
        if (trimmed.empty() || trimmed[0] == '#') continue;
        const std::size_t eq = trimmed.find('=');
        if (eq == std::string::npos || eq == 0) continue;
        const std::string src = trimCopy(trimmed.substr(0, eq));
        const std::string dst = trimCopy(trimmed.substr(eq + 1));
        if (!src.empty() && !dst.empty())
        {
            table[src] = dst;
            ++count;
        }
    }
    return count;
}

std::string UiLocalizationSystem::translate(const std::string& frenchText)
{
    if (frenchText.empty()) return frenchText;
    if (!gInitialized) initializeFromGlobalPreferences();
    if (gActiveLanguage == "fr") return frenchText;

    // Always keep the Language setting/selector label in English so players can always find it.
    if (frenchText == "LANGUAGE" || frenchText.rfind("Language:", 0) == 0 || frenchText.rfind("Language :", 0) == 0)
    {
        return frenchText;
    }

    ensureExternalPackLoaded(gActiveLanguage);
    const auto extIt = gExternalTables.find(gActiveLanguage);
    if (extIt != gExternalTables.end())
    {
        const auto exactExt = extIt->second.find(frenchText);
        if (exactExt != extIt->second.end())
        {
            return exactExt->second;
        }
    }
    if (gActiveLanguage == "en")
    {
        const auto& exactTable = builtInEnglishExactTable();
        const auto it = exactTable.find(frenchText);
        if (it != exactTable.end())
        {
            return it->second;
        }
        for (const auto& [prefixFr, prefixEn] : builtInEnglishPrefixes())
        {
            if (prefixFr.find(" | ") != std::string::npos && frenchText.rfind(prefixFr, 0) == 0)
            {
                return prefixEn + frenchText.substr(prefixFr.size());
            }
        }
    }

    if (frenchText.find(" | ") != std::string::npos)
    {
        std::string rebuilt;
        std::size_t start = 0;
        while (start <= frenchText.size())
        {
            const std::size_t sep = frenchText.find(" | ", start);
            const std::string seg = (sep == std::string::npos)
                ? frenchText.substr(start)
                : frenchText.substr(start, sep - start);
            if (!rebuilt.empty()) rebuilt += " | ";
            rebuilt += translateSingleSegment(seg);
            if (sep == std::string::npos) break;
            start = sep + 3;
        }
        return rebuilt;
    }

    return translateSingleSegment(frenchText);
}

void UiLocalizationSystem::openLanguageSelector(bool firstLaunch)
{
    initializeFromGlobalPreferences();
    const std::string detected = detectSystemLanguageCode();
    const std::vector<UiLanguageDescriptor> langs = availableLanguages();

    // Always presented in English by default so any player can always navigate back to their language.
    MenuScreen screen("LANGUAGE", "system.language.select");
    screen.addSubtitle(firstLaunch ? "First launch — select display language" : "Global local display language");
    screen.addLine("Language: detected OS locale = " + displayNameForCode(detected) + ".");
    screen.addLine("Language: currently active = " + currentLanguageDisplayName() + ".");
    screen.addLine("Language: saved globally and adjustable anytime (drop assets/lang/<code>.lang to add more languages).");
    if (!firstLaunch)
    {
        screen.addBackOption("Back", "system.language.back");
    }

    for (std::size_t i = 0; i < langs.size(); ++i)
    {
        const std::string hint = langs[i].code == detected
            ? "Recommended for your system."
            : (langs[i].builtIn ? "Built-in language." : "External pack detected in assets/lang/.");
        screen.addOption(
            static_cast<int>(i + 1),
            "Language: " + langs[i].displayName + (langs[i].code == currentLanguageCode() ? " [active]" : ""),
            hint,
            true,
            "system.language.pick." + langs[i].code
        );
    }

    const int choice = TerminalInterface::askMenuChoiceFromOptions(
        screen,
        "Choose a display language."
    );
    Console::clear();

    if (choice >= 1 && choice <= static_cast<int>(langs.size()))
    {
        setLanguage(langs[static_cast<std::size_t>(choice - 1)].code, true, true);
        MessageScreen::show(
            "LANGUAGE",
            "system.language.saved",
            {
                "Language: " + currentLanguageDisplayName() + ".",
                "Global preference saved locally (adjustable anytime in Settings or before account selection)."
            },
            false
        );
    }
    else if (firstLaunch)
    {
        setLanguage(detected, true, true);
    }
}
