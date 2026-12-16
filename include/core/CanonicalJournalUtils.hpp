// EN: CanonicalJournalUtils.hpp centralizes O(1) canonical journal lookups, record field parsing, and FNV-1a hashing.
// FR: CanonicalJournalUtils.hpp centralise les lectures O(1) du journal canonique, l'extraction de champs et le hachage FNV-1a.

#ifndef INCLUDE_CORE_CANONICALJOURNALUTILS_HPP
#define INCLUDE_CORE_CANONICALJOURNALUTILS_HPP

#include "entity/Player.hpp"

#include <cctype>
#include <cstdint>
#include <string>

namespace CanonicalJournalUtils
{
    inline const PlayerJournalRecord* findRecord(
        const Player& player,
        const std::string& category,
        const std::string& key,
        const std::string& locationId = ""
    )
    {
        return player.findCanonicalJournalRecord(category, key, locationId);
    }

    inline int recordCount(
        const Player& player,
        const std::string& category,
        const std::string& key,
        const std::string& locationId = ""
    )
    {
        return player.getCanonicalJournalRecordCount(category, key, locationId);
    }

    inline int recordLastDay(
        const Player& player,
        const std::string& category,
        const std::string& key,
        int fallback = -10000
    )
    {
        const PlayerJournalRecord* record = findRecord(player, category, key);
        return (record != nullptr && record->count > 0) ? record->lastDay : fallback;
    }

    inline std::string recordLabel(
        const Player& player,
        const std::string& category,
        const std::string& key,
        const std::string& fallback = ""
    )
    {
        const PlayerJournalRecord* record = findRecord(player, category, key);
        return record != nullptr ? record->label : fallback;
    }

    // EN: Extracts "fieldName=value" from " | "-delimited journal record labels.
    // FR: Extrait "fieldName=valeur" depuis un libellé de journal séparé par " | ".
    inline std::string stringField(
        const std::string& label,
        const std::string& fieldName,
        const std::string& fallback = ""
    )
    {
        const std::string marker = fieldName + "=";
        const std::size_t position = label.find(marker);
        if (position == std::string::npos)
        {
            return fallback;
        }
        const std::size_t start = position + marker.size();
        std::size_t end = label.find(" | ", start);
        if (end == std::string::npos)
        {
            end = label.size();
        }
        return end > start ? label.substr(start, end - start) : fallback;
    }

    inline int intField(
        const std::string& label,
        const std::string& fieldName,
        int fallback = 0
    )
    {
        const std::string marker = fieldName + "=";
        const std::size_t position = label.find(marker);
        if (position == std::string::npos)
        {
            return fallback;
        }
        const std::size_t start = position + marker.size();
        std::size_t end = start;
        if (end < label.size() && label[end] == '-')
        {
            ++end;
        }
        while (end < label.size() && std::isdigit(static_cast<unsigned char>(label[end])))
        {
            ++end;
        }
        if (end <= start)
        {
            return fallback;
        }
        try
        {
            return std::stoi(label.substr(start, end - start));
        }
        catch (...)
        {
            return fallback;
        }
    }

    inline bool boolField(
        const std::string& label,
        const std::string& fieldName,
        bool fallback = false
    )
    {
        const std::string raw = stringField(label, fieldName, "");
        if (raw.empty())
        {
            return fallback;
        }
        if (raw == "1" || raw == "true" || raw == "yes" || raw == "oui")
        {
            return true;
        }
        if (raw == "0" || raw == "false" || raw == "no" || raw == "non")
        {
            return false;
        }
        return intField(label, fieldName, fallback ? 1 : 0) != 0;
    }

    // EN: Deterministic 32-bit FNV-1a hash shared across world/NPC/clan generators.
    // FR: Hachage déterministe FNV-1a 32 bits partagé entre générateurs monde/PNJ/clan.
    inline std::uint32_t stableHash32(const std::string& seed)
    {
        std::uint32_t hash = 2166136261u;
        for (unsigned char c : seed)
        {
            hash ^= c;
            hash *= 16777619u;
        }
        return hash;
    }

    inline std::uint32_t stableHash(const std::string& seed)
    {
        return stableHash32(seed);
    }
}

#endif
