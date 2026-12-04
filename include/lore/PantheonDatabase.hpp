// EN: PantheonDatabase.hpp models non-omniscient character knowledge of deities and local church traditions.
// FR: PantheonDatabase.hpp modélise la connaissance non-omnisciente des divinités par le personnage et les cultes locaux d'église.

#ifndef INCLUDE_LORE_PANTHEONDATABASE_HPP
#define INCLUDE_LORE_PANTHEONDATABASE_HPP

#include <string>
#include <vector>

class Player;

// EN: Represents one deity or mythic figure as known by a specific character (kept intentionally light and extensible).
// FR: Représente une divinité ou figure mythique telle que connue par un personnage précis (volontairement sobre et évolutive).
struct PantheonDeityEntry
{
    std::string id;
    std::string name;
    std::string domain;
    std::string knowledgeOrigin;
    std::string shortNote;
};

class PantheonDatabase
{
public:
    // EN: Returns only the deities/figures a given player logically knows (origin, race, visited region, or explicit research/rumors).
    // FR: Renvoie uniquement les divinités/figures que ce personnage connaît logiquement (origine, race, lieu visité ou recherches/rumeurs).
    static std::vector<PantheonDeityEntry> knownDeitiesForPlayer(const Player& player);

    // EN: Checks whether this specific player currently knows a deity by id.
    // FR: Vérifie si ce personnage précis connaît actuellement une divinité par identifiant.
    static bool playerKnowsDeity(const Player& player, const std::string& deityId);

    // EN: Records that the player learned about a deity through dialogue, travel, or research.
    // FR: Enregistre que le personnage a entendu parler d'une divinité via un dialogue, voyage ou recherche.
    static void recordDeityDiscovery(Player& player, const std::string& deityId, const std::string& sourceLabel);

    // EN: Returns a subtle ambient line describing the local church's 1-2 main devotions (never a global encyclopedia).
    // FR: Renvoie une ligne discrète décrivant les 1 à 2 cultes locaux de l'église actuelle (jamais une encyclopédie globale).
    static std::string localChurchDevotionLine(const std::string& cityId);
};

#endif
