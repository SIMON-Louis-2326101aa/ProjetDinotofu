// EN: PantheonDatabase.hpp declares public world deities, mythic spirits, and regional cult knowledge (spoiler-free).
// FR: PantheonDatabase.hpp déclare les divinités et esprits mythiques connus publiquement dans le monde (sans spoilers).

#ifndef INCLUDE_LORE_PANTHEONDATABASE_HPP
#define INCLUDE_LORE_PANTHEONDATABASE_HPP

#include <string>
#include <vector>

// EN: Publicly known deity or mythic spirit entry usable in temples, rumors, and world cartography.
// FR: Entrée publique de divinité ou d'esprit mythique utilisable dans les temples, rumeurs et cartes du monde.
struct PantheonDeityEntry
{
    std::string id;
    std::string name;
    std::string domain;
    std::string rankLabel;
    std::string publicAwareness;
    std::string regionalPresence;
    std::string publicSummary;
};

class PantheonDatabase
{
public:
    // EN: Returns the spoiler-free public pantheon known across mortal kingdoms.
    // FR: Renvoie le panthéon public (sans secrets cachés) connu des peuples mortels.
    static const std::vector<PantheonDeityEntry>& getPublicDeities();

    // EN: Finds a public deity by id or name (returns nullptr if unknown/secret).
    // FR: Recherche une divinité publique par identifiant ou nom (renvoie nullptr si inconnue/secrète).
    static const PantheonDeityEntry* findById(const std::string& deityId);

    // EN: Builds readable lines summarizing public faiths for libraries, temples, and cartography screens.
    // FR: Construit un résumé lisible des cultes publics pour les bibliothèques, temples et cartes.
    static std::vector<std::string> buildPublicPantheonLines();
};

#endif
