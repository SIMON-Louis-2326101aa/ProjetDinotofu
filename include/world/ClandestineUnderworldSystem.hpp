// EN: ClandestineUnderworldSystem.hpp implements the optional anti-power clandestine network, cheap illicit healing, Overlord-style double identity / disguise mask, illegal goods tagging, and guard inspections.
// FR: ClandestineUnderworldSystem.hpp implémente le réseau clandestin anti-pouvoir optionnel, soins à bas prix, double identité / masque de dissimulation, marquage des objets illégaux et fouilles de gardes.

#ifndef INCLUDE_WORLD_CLANDESTINEUNDERWORLDSYSTEM_HPP
#define INCLUDE_WORLD_CLANDESTINEUNDERWORLDSYSTEM_HPP

#include "entity/Player.hpp"
#include "item/material/Material.hpp"

#include <string>
#include <vector>

class Random;

struct GuardInspectionResult
{
    bool triggered = false;
    bool evaded = false;
    bool disguiseBlown = false;
    int confiscatedItemsCount = 0;
    int finePaidCopper = 0;
    std::vector<std::string> lines;
};

class ClandestineUnderworldSystem
{
public:
    static bool isStealthArchetypeClass(const Player& player);
    static bool isIllegalMaterial(const Material& material);
    static int countIllegalMaterials(const Player& player);

    // Double identité / Masque (façon Overlord : Ainz / Momon)
    static bool hasDisguiseMask(const Player& player);
    static bool isDisguiseActive(const Player& player);
    static std::string activePublicIdentityName(const Player& player);
    static int disguiseCoverIntegrity(const Player& player);

    static bool activateDoubleIdentity(
        Player& player,
        const std::string& publicAlias,
        std::vector<std::string>& outLines
    );
    static void deactivateDoubleIdentity(Player& player);

    // Création d'objets illégaux clairement marqués [ILLÉGAL]
    static Material createIdentityMaskItem();
    static Material createContrabandItemById(const std::string& itemId);

    // Fouilles de gardes (non-interactif pour tests/logique + interactif en jeu)
    static GuardInspectionResult resolveGuardInspection(
        Player& player,
        int responseChoice, // 1 = se soumettre, 2 = bluffer/dissimuler, 3 = soudoyer
        Random& random,
        bool forceTrigger = false
    );
    static bool maybeRunInteractiveGuardInspection(Player& player, Random& random);

    // Menu complet du Quartier clandestin / Réseau anti-pouvoir
    static void openClandestineQuarterMenu(Player& player, Random& random);
};

#endif
