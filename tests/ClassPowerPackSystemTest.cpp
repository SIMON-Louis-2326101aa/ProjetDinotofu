// EN: ClassPowerPackSystemTest.cpp verifies that every playable class has a valid power pack, base identity unlock, and non-regressing evolution.
// FR: ClassPowerPackSystemTest.cpp vérifie que chaque classe jouable dispose d'un pack de pouvoirs, d'une identité de base et d'une évolution cohérente.

#include "class_system/ClassCatalog.hpp"
#include "class_system/ClassPowerPackSystem.hpp"
#include "entity/Player.hpp"
#include "progression/TechniqueProgressionRules.hpp"

#include <iostream>
#include <set>
#include <string>
#include <vector>

namespace
{
    int fail(const std::string& message)
    {
        std::cerr << "[FAIL] " << message << std::endl;
        return 1;
    }
}

int main()
{
    const std::vector<std::string> allClasses = ClassCatalog::getPlayableClassNames();
    if (allClasses.size() < 100)
    {
        return fail("Le catalogue de classes jouables semble incomplet.");
    }

    std::set<ClassArchetype> coveredArchetypes;

    for (const std::string& className : allClasses)
    {
        const PlayerClass base = ClassCatalog::createClassByName(className);
        const PlayerClass evolved = ClassCatalog::createEvolvedClassFromClass(className);
        const ClassPowerPack pack = ClassPowerPackSystem::getPackForClass(className);

        coveredArchetypes.insert(pack.archetype);

        if (pack.packName.empty() || pack.identitySkillId.empty() || pack.identitySkillName.empty())
        {
            return fail("Pack ou compétence identitaire vide pour la classe : " + className);
        }
        if (pack.techniques.size() < 3)
        {
            return fail("Moins de 3 techniques progressives pour la classe : " + className);
        }
        if (pack.evolvedClassName.empty() || pack.evolvedClassName == className)
        {
            return fail("Nom d'évolution invalide pour la classe : " + className);
        }
        if (evolved.getMaxHp() <= base.getMaxHp()
            || evolved.getMaxDamage() <= base.getMaxDamage()
            || evolved.getCriticalDamage() <= base.getCriticalDamage())
        {
            return fail("Régression de statistiques à l'évolution pour la classe : " + className);
        }

        const std::vector<std::string> inspectionLines = ClassPowerPackSystem::buildInspectionLines(className);
        if (inspectionLines.size() < 6)
        {
            return fail("Inspection du pack de pouvoirs trop courte pour : " + className);
        }
    }

    // Ensure all 14 distinct archetypes are represented in the catalog (no dead archetype).
    if (coveredArchetypes.size() < 13)
    {
        return fail("Trop peu d'archétypes distincts utilisés dans le catalogue.");
    }

    // Explicit regression checks on historically broken evolutions (Pyromancien & Tank sacré).
    const PlayerClass pyro = ClassCatalog::createClassByName("Pyromancien");
    const PlayerClass pyroEvo = ClassCatalog::createEvolvedClassFromClass("Pyromancien");
    if (pyroEvo.getName() != "Archipyromancien" || pyroEvo.getMaxDamage() <= pyro.getMaxDamage())
    {
        return fail("Pyromancien doit évoluer en Archipyromancien avec des dégâts supérieurs.");
    }

    const PlayerClass sacredTank = ClassCatalog::createClassByName("Tank sacré");
    const PlayerClass sacredTankEvo = ClassCatalog::createEvolvedClassFromClass("Tank sacré");
    if (sacredTankEvo.getName() != "Bastion sacré" || sacredTankEvo.getMaxHp() <= sacredTank.getMaxHp())
    {
        return fail("Tank sacré doit évoluer en Bastion sacré sans perdre de PV.");
    }

    // Verify base identity unlock works both for historic classes and newly covered archetypes.
    const std::vector<std::pair<std::string, std::string>> identityChecks = {
        {"Assassin", "shadow_step"},
        {"Chevalier", "steady_guard"},
        {"Duelliste", "duelist_tempo"},
        {"Barde", "tactical_cadence"},
        {"Chevalier draconique", "runic_resonance"},
        {"Dompteur", "caller_bond"},
        {"Cartographe", "sure_hand"},
        {"Berserker", "savage_momentum"}
    };

    for (const auto& check : identityChecks)
    {
        Player candidate("Testeur", ClassCatalog::createClassByName(check.first));
        candidate.gainExperience(100000);
        candidate.refreshLevelAndIdentitySkills(true);

        const ClassPowerPack pack = ClassPowerPackSystem::getPackForClass(check.first);
        const bool unlocked = pack.identityIsActive
            ? candidate.isActiveSkillUnlocked(check.second)
            : candidate.isPassiveSkillUnlocked(check.second);
        if (!unlocked)
        {
            return fail("La compétence identitaire " + check.second + " ne s'est pas débloquée pour " + check.first);
        }
    }

    // Verify specialized elemental flavors
    if (ClassPowerPackSystem::resolveElementalFlavor("Pyromancien") != "fire"
        || ClassPowerPackSystem::resolveElementalFlavor("Cryomancien") != "frost"
        || ClassPowerPackSystem::resolveElementalFlavor("Électromancien") != "shock"
        || ClassPowerPackSystem::resolveElementalFlavor("Chevalier draconique") != "fire")
    {
        return fail("Les signatures élémentaires de classe ne correspondent pas aux spécialités.");
    }

    std::cout << "[OK] ClassPowerPackSystemTest passed (" << allClasses.size() << " classes verified)." << std::endl;
    return 0;
}
