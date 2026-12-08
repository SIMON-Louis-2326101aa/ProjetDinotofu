// EN: DeathRecord.cpp implements persistent JSON death records and narrated death summaries without altering save schema 26.
// FR: DeathRecord.cpp implémente les fiches de mort JSON persistantes et la mort racontée sans modifier le schéma de sauvegarde 26.
// English: This file belongs to Dinotofu. Code identifiers are written in English; player-facing text can stay in French.
// Français : Ce fichier appartient à Dinotofu. Les identifiants du code sont en anglais ; les textes affichés au joueur peuvent rester en français.

#include "progression/statistics/DeathRecord.hpp"

#include "core/AppPaths.hpp"
#include "core/TextUtils.hpp"
#include "diagnostic/RuntimeLog.hpp"
#include "entity/Player.hpp"
#include "progression/DeathRuleRules.hpp"
#include "progression/DifficultyRules.hpp"
#include "progression/OathSystem.hpp"
#include "world/City.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace
{
    std::string difficultyLabelFor(DifficultyMode difficulty)
    {
        switch (difficulty)
        {
            case DifficultyMode::Easy: return "Facile";
            case DifficultyMode::Normal: return "Normal";
            case DifficultyMode::Hard: return "Difficile";
            case DifficultyMode::Nightmare: return "Cauchemar";
            case DifficultyMode::Lethal: return "Léthal";
            default: return "Normal";
        }
    }

    std::string safeFileToken(const std::string& value)
    {
        std::string out;
        out.reserve(value.size());
        for (unsigned char c : value)
        {
            if (std::isalnum(c) || c == '_' || c == '-')
            {
                out.push_back(static_cast<char>(c));
            }
            else
            {
                out.push_back('_');
            }
        }
        return out.empty() ? "inconnu" : out;
    }

    std::string jsonEscape(const std::string& value)
    {
        return TextUtils::jsonEscape(value);
    }

    std::string extractJsonString(const std::string& content, const std::string& key)
    {
        const std::string pattern = "\"" + key + "\"";
        const std::size_t keyPos = content.find(pattern);
        if (keyPos == std::string::npos) return "";
        const std::size_t colonPos = content.find(':', keyPos + pattern.size());
        if (colonPos == std::string::npos) return "";
        const std::size_t openQuote = content.find('"', colonPos + 1);
        if (openQuote == std::string::npos) return "";

        std::string out;
        bool escaped = false;
        for (std::size_t i = openQuote + 1; i < content.size(); ++i)
        {
            const char c = content[i];
            if (escaped)
            {
                switch (c)
                {
                    case 'n': out.push_back('\n'); break;
                    case 'r': out.push_back('\r'); break;
                    case 't': out.push_back('\t'); break;
                    default: out.push_back(c); break;
                }
                escaped = false;
                continue;
            }
            if (c == '\\')
            {
                escaped = true;
                continue;
            }
            if (c == '"')
            {
                break;
            }
            out.push_back(c);
        }
        return out;
    }

    int extractJsonInt(const std::string& content, const std::string& key, int fallback = 0)
    {
        const std::string pattern = "\"" + key + "\"";
        const std::size_t keyPos = content.find(pattern);
        if (keyPos == std::string::npos) return fallback;
        const std::size_t colonPos = content.find(':', keyPos + pattern.size());
        if (colonPos == std::string::npos) return fallback;
        std::size_t i = colonPos + 1;
        while (i < content.size() && std::isspace(static_cast<unsigned char>(content[i]))) ++i;
        bool negative = false;
        if (i < content.size() && content[i] == '-')
        {
            negative = true;
            ++i;
        }
        if (i >= content.size() || !std::isdigit(static_cast<unsigned char>(content[i]))) return fallback;
        int value = 0;
        while (i < content.size() && std::isdigit(static_cast<unsigned char>(content[i])))
        {
            value = value * 10 + (content[i] - '0');
            ++i;
        }
        return negative ? -value : value;
    }

    bool extractJsonBool(const std::string& content, const std::string& key, bool fallback = false)
    {
        const std::string pattern = "\"" + key + "\"";
        const std::size_t keyPos = content.find(pattern);
        if (keyPos == std::string::npos) return fallback;
        const std::size_t colonPos = content.find(':', keyPos + pattern.size());
        if (colonPos == std::string::npos) return fallback;
        std::size_t i = colonPos + 1;
        while (i < content.size() && std::isspace(static_cast<unsigned char>(content[i]))) ++i;
        if (content.compare(i, 4, "true") == 0) return true;
        if (content.compare(i, 5, "false") == 0) return false;
        return fallback;
    }

    std::string serializeRecord(const DeathRecordData& record)
    {
        std::ostringstream out;
        out << "{\n";
        out << "  \"accountName\": \"" << jsonEscape(record.accountName) << "\",\n";
        out << "  \"characterName\": \"" << jsonEscape(record.characterName) << "\",\n";
        out << "  \"raceName\": \"" << jsonEscape(record.raceName) << "\",\n";
        out << "  \"className\": \"" << jsonEscape(record.className) << "\",\n";
        out << "  \"level\": " << record.level << ",\n";
        out << "  \"worldDaysSurvived\": " << record.worldDaysSurvived << ",\n";
        out << "  \"cityId\": \"" << jsonEscape(record.cityId) << "\",\n";
        out << "  \"cityName\": \"" << jsonEscape(record.cityName) << "\",\n";
        out << "  \"locationContext\": \"" << jsonEscape(record.locationContext) << "\",\n";
        out << "  \"cause\": \"" << jsonEscape(record.cause) << "\",\n";
        out << "  \"killerName\": \"" << jsonEscape(record.killerName) << "\",\n";
        out << "  \"difficultyLabel\": \"" << jsonEscape(record.difficultyLabel) << "\",\n";
        out << "  \"deathRuleLabel\": \"" << jsonEscape(record.deathRuleLabel) << "\",\n";
        out << "  \"permanentDeath\": " << (record.permanentDeath ? "true" : "false") << ",\n";
        out << "  \"equippedWeaponName\": \"" << jsonEscape(record.equippedWeaponName) << "\",\n";
        out << "  \"equippedArmorName\": \"" << jsonEscape(record.equippedArmorName) << "\",\n";
        out << "  \"activeOathsSummary\": \"" << jsonEscape(record.activeOathsSummary) << "\",\n";
        out << "  \"epitaph\": \"" << jsonEscape(record.epitaph) << "\",\n";
        out << "  \"legacyClaimed\": " << (record.legacyClaimed ? "true" : "false") << ",\n";
        out << "  \"legacyClaimedBy\": \"" << jsonEscape(record.legacyClaimedBy) << "\"\n";
        out << "}\n";
        return out.str();
    }

    bool parseRecordFromFile(const std::string& filePath, DeathRecordData& outRecord)
    {
        std::ifstream in(filePath);
        if (!in.is_open()) return false;
        std::ostringstream buffer;
        buffer << in.rdbuf();
        const std::string content = buffer.str();
        if (content.empty()) return false;

        outRecord.accountName = extractJsonString(content, "accountName");
        outRecord.characterName = extractJsonString(content, "characterName");
        if (outRecord.characterName.empty()) return false;
        outRecord.raceName = extractJsonString(content, "raceName");
        outRecord.className = extractJsonString(content, "className");
        outRecord.level = extractJsonInt(content, "level", 1);
        outRecord.worldDaysSurvived = extractJsonInt(content, "worldDaysSurvived", 0);
        outRecord.cityId = extractJsonString(content, "cityId");
        outRecord.cityName = extractJsonString(content, "cityName");
        outRecord.locationContext = extractJsonString(content, "locationContext");
        outRecord.cause = extractJsonString(content, "cause");
        outRecord.killerName = extractJsonString(content, "killerName");
        outRecord.difficultyLabel = extractJsonString(content, "difficultyLabel");
        outRecord.deathRuleLabel = extractJsonString(content, "deathRuleLabel");
        outRecord.permanentDeath = extractJsonBool(content, "permanentDeath", false);
        outRecord.equippedWeaponName = extractJsonString(content, "equippedWeaponName");
        outRecord.equippedArmorName = extractJsonString(content, "equippedArmorName");
        outRecord.activeOathsSummary = extractJsonString(content, "activeOathsSummary");
        outRecord.epitaph = extractJsonString(content, "epitaph");
        outRecord.legacyClaimed = extractJsonBool(content, "legacyClaimed", false);
        outRecord.legacyClaimedBy = extractJsonString(content, "legacyClaimedBy");
        outRecord.recordFilePath = filePath;
        return true;
    }
}

DeathRecordData DeathRecord::buildFromPlayer(
    const Player& player,
    const std::string& accountName,
    DifficultyMode difficulty,
    DeathRuleMode deathRule,
    const std::string& cause,
    const std::string& killerName,
    const std::string& locationContext
)
{
    DeathRecordData record;
    record.accountName = accountName;
    record.characterName = player.getName();
    record.raceName = player.getRaceText();
    record.className = player.getType();
    record.level = player.getLevel();
    record.worldDaysSurvived = std::max(1, player.getWorldDaysElapsed() + 1);
    record.cityId = player.getCurrentCityId();
    const City* city = City::findById(record.cityId);
    record.cityName = city != nullptr ? city->getName() : "Route inconnue";
    record.locationContext = locationContext.empty() ? ("Abords de " + record.cityName) : locationContext;
    record.cause = cause.empty() ? "Chute au combat" : cause;
    record.killerName = killerName.empty() ? "Adversaire non identifié" : killerName;
    record.difficultyLabel = difficultyLabelFor(difficulty);
    record.deathRuleLabel = DeathRuleRules::displayName(deathRule);
    record.permanentDeath = DifficultyRules::isPermanentDeath(difficulty, deathRule);
    record.equippedWeaponName = player.hasEquippedWeapon() ? player.getEquippedWeapon().getName() : "Mains nues";
    record.equippedArmorName = player.hasEquippedArmor() ? player.getEquippedArmor().getName() : "Sans armure";

    const std::vector<std::string> activeOaths = OathSystem::activeOathIds(player);
    std::string oathsText;
    for (std::size_t i = 0; i < activeOaths.size(); ++i)
    {
        const OathDefinition* def = OathSystem::findById(activeOaths[i]);
        if (i > 0) oathsText += ", ";
        oathsText += def != nullptr ? def->name : activeOaths[i];
    }
    record.activeOathsSummary = oathsText.empty() ? "Aucun serment actif" : oathsText;

    record.epitaph = record.characterName + " (" + record.raceName + ", " + record.className + " niv. "
        + std::to_string(record.level) + ") a tenu " + std::to_string(record.worldDaysSurvived)
        + " jour(s) avant de tomber face à " + record.killerName + " près de " + record.cityName + ".";
    return record;
}

std::vector<std::string> DeathRecord::buildNarratedDeathLines(const DeathRecordData& record)
{
    std::vector<std::string> lines;
    lines.push_back(record.epitaph);
    lines.push_back("Lieu / contexte : " + record.locationContext + " (ville rattachée : " + record.cityName + ").");
    lines.push_back("Cause retenue : " + record.cause + " — dernier adversaire connu : " + record.killerName + ".");
    lines.push_back("Mode de mort : " + record.difficultyLabel + " / " + record.deathRuleLabel + ".");
    lines.push_back("Dernier équipement porté : " + record.equippedWeaponName + " | " + record.equippedArmorName + ".");
    lines.push_back("Serments portés jusqu'au bout : " + record.activeOathsSummary + ".");

    if (record.permanentDeath)
    {
        lines.push_back("Trace laissée au monde : une stèle et une mémoire d'héritage restent liées à " + record.cityName + ".");
        lines.push_back("Un futur personnage Mortel/Léthal de ce compte pourra s'y recueillir une fois pour honorer ce passage.");
    }
    else
    {
        lines.push_back("Souvenir archivé : cette chute ne ferme pas le registre définitif, mais elle reste inscrite.");
    }

    return lines;
}

std::string DeathRecord::defaultDirectory()
{
    return AppPaths::deadCharactersDirectory();
}

std::string DeathRecord::buildRecordPath(
    const std::string& directoryPath,
    const std::string& accountName,
    const std::string& characterName
)
{
    return directoryPath + "/" + safeFileToken(accountName) + "__" + safeFileToken(characterName) + "__death_record.json";
}

bool DeathRecord::saveToDirectory(const DeathRecordData& record, const std::string& directoryPath)
{
    try
    {
        std::filesystem::create_directories(directoryPath);
        const std::string filePath = record.recordFilePath.empty()
            ? buildRecordPath(directoryPath, record.accountName, record.characterName)
            : record.recordFilePath;
        std::ofstream out(filePath, std::ios::trunc);
        if (!out.is_open()) return false;
        out << serializeRecord(record);
        return out.good();
    }
    catch (const std::exception& ex)
    {
        RuntimeLog::recordWarning("DeathRecord::save", ex.what());
        return false;
    }
    catch (...)
    {
        RuntimeLog::recordWarning("DeathRecord::save", "Exception inconnue lors de la sauvegarde d'un DeathRecord.");
        return false;
    }
}

bool DeathRecord::saveForAccount(const DeathRecordData& record)
{
    return saveToDirectory(record, defaultDirectory());
}

std::vector<DeathRecordData> DeathRecord::loadAllFromDirectory(
    const std::string& directoryPath,
    const std::string& accountName
)
{
    std::vector<DeathRecordData> results;
    try
    {
        if (!std::filesystem::exists(directoryPath)) return results;
        const std::string prefix = safeFileToken(accountName) + "__";
        const std::string suffix = "__death_record.json";
        for (const auto& entry : std::filesystem::directory_iterator(directoryPath))
        {
            if (!entry.is_regular_file()) continue;
            const std::string filename = entry.path().filename().string();
            if (!TextUtils::startsWith(filename, prefix)) continue;
            if (!TextUtils::endsWith(filename, suffix)) continue;

            DeathRecordData parsed;
            if (parseRecordFromFile(entry.path().string(), parsed))
            {
                results.push_back(parsed);
            }
        }
    }
    catch (...)
    {
        return results;
    }

    std::sort(results.begin(), results.end(), [](const DeathRecordData& a, const DeathRecordData& b) {
        if (a.worldDaysSurvived != b.worldDaysSurvived) return a.worldDaysSurvived > b.worldDaysSurvived;
        return a.characterName < b.characterName;
    });
    return results;
}

std::vector<DeathRecordData> DeathRecord::loadAllForAccount(const std::string& accountName)
{
    return loadAllFromDirectory(defaultDirectory(), accountName);
}

bool DeathRecord::markLegacyClaimed(const std::string& recordFilePath, const std::string& heirName)
{
    DeathRecordData record;
    if (!parseRecordFromFile(recordFilePath, record))
    {
        return false;
    }
    if (record.legacyClaimed)
    {
        return false;
    }
    record.legacyClaimed = true;
    record.legacyClaimedBy = heirName;
    record.recordFilePath = recordFilePath;
    try
    {
        std::ofstream out(recordFilePath, std::ios::trunc);
        if (!out.is_open()) return false;
        out << serializeRecord(record);
        return out.good();
    }
    catch (const std::exception& ex)
    {
        RuntimeLog::recordWarning("DeathRecord::save", ex.what());
        return false;
    }
    catch (...)
    {
        RuntimeLog::recordWarning("DeathRecord::save", "Exception inconnue lors de la sauvegarde d'un DeathRecord.");
        return false;
    }
}
