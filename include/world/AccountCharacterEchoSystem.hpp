// EN: AccountCharacterEchoSystem.hpp allows players to encounter read-only living mirror echoes of other characters from their own account with level-synchronized causal milestones (class evolution lock/unlock, major deeds, multiverse romance conflict, and foreshadowed farewells).
// FR: AccountCharacterEchoSystem.hpp permet de croiser des échos vivants (lecture seule) des autres personnages du même compte avec synchronisation causale par niveau (éveil de classe bloqué/débloqué, exploits, tromperie multivers et présages/derniers souvenirs de mort).

#ifndef INCLUDE_WORLD_ACCOUNTCHARACTERECHOSYSTEM_HPP
#define INCLUDE_WORLD_ACCOUNTCHARACTERECHOSYSTEM_HPP

#include "character/CharacterRace.hpp"
#include "entity/Player.hpp"
#include "world/home/HomeLifeAndRomanceSystem.hpp"

#include <string>
#include <vector>

class Random;

enum class EchoFatePhase
{
    Alive,      // Vivant et actif dans cette chronologie
    OmenWarning,// Approche de l'heure fatidique du vrai perso (présages & derniers souvenirs)
    Departed    // A atteint son heure fatidique dans cette chronologie (dernier souvenir RP uniquement)
};

struct AccountEchoProfile
{
    std::string echoId;            // e.g. "acct_echo_liora"
    std::string characterName;
    std::string raceName;
    CharacterRace race = CharacterRace::Human;
    std::string className;         // Effective class at mirrorLevel (respects causal evolution milestone!)
    std::string sourceBaseClassName;
    std::string sourceEvolvedClassName;
    std::string visualPresentation;
    int sourceSaveLevel = 1;       // Level read from the other character's save (read-only)
    int mirrorLevel = 1;           // Living mirror level adapted to currentPlayer's progression
    std::string mirrorGearSummary; // Dynamic mirror gear tier summary in this world
    std::string eligibilityReason; // "Même tranche de niveau (±3)" or "Renommée (niv. 15+)" or "Déjà croisé"
    bool alreadyMet = false;
    bool retainedInTeam = false;
    bool inSocialCircle = false;

    // Causal milestones synced read-only from the real character's save
    bool sourceHasEvolved = false;
    int sourceEvolutionLevel = 25;
    bool evolutionActiveNow = false;        // True once sourceHasEvolved && mirrorLevel >= sourceEvolutionLevel
    bool evolutionLockedByParadox = false;  // True if mirrorLevel >= 25 while real character has NOT evolved yet!
    int sourceBossKills = 0;

    // Multiverse couple / betrayal RP check
    std::string sourceSpouseName;
    int sourceMarriageLevel = 30;
    bool betrayalConflictActive = false;    // True if bonded with player while real character married someone else

    // Foreshadowed farewell / death causality (never triggers prematurely at low level!)
    bool sourceDiedPermanently = false;
    int sourceDeathLevel = 0;
    int omenStartLevel = 0;
    int farewellLevel = 0;
    EchoFatePhase fatePhase = EchoFatePhase::Alive;
};

class AccountCharacterEchoSystem
{
public:
    static constexpr int LevelWindowDelta = 3;
    static constexpr int LegendThresholdLevel = 15;

    // Per-character setting (enabled by default; stored in canonical journal, 0 schema bump)
    static bool areEchoesEnabled(const Player& player);
    static void setEchoesEnabled(Player& player, bool enabled);
    static std::string echoesSettingLabel(const Player& player);

    // Read-only discovery of eligible characters from the same account (playable/ + dead/, NEVER writes to their save files)
    static std::vector<AccountEchoProfile> eligibleEchoesFor(const Player& player);

    // RP ambient line when a familiar character from the account is spotted in town / tavern today
    static std::string dailyEncounterHeadline(const Player& player);

    // Construct a live in-memory AI combatant mirroring the echo's effective class, race, mirror level & dynamic gear
    static Player buildMirrorCombatant(const Player& currentPlayer, const AccountEchoProfile& echo);

    // RP interactions (all strictly isolated inside currentPlayer's save)
    static bool recordEchoEncounter(
        Player& player,
        const AccountEchoProfile& echo,
        std::vector<std::string>& outLines
    );
    static void recordFriendlyDuelCompleted(
        Player& player,
        const AccountEchoProfile& echo
    );
    static bool retainEchoAsTeamMember(
        Player& player,
        const AccountEchoProfile& echo,
        std::vector<std::string>& outLines,
        std::string& reason
    );
    static bool addEchoToSocialCircle(
        Player& player,
        const AccountEchoProfile& echo,
        std::vector<std::string>& outLines,
        std::string& reason
    );
    static bool resolveMultiverseBetrayalScene(
        Player& player,
        const AccountEchoProfile& echo,
        int choiceCode, // 1 = pardonner le paradoxe, 2 = rompre le lien, 3 = en rire ensemble
        std::vector<std::string>& outLines
    );
    static bool collectEchoFarewellMemory(
        Player& player,
        const AccountEchoProfile& echo,
        std::vector<std::string>& outLines
    );

    // Bridge for HomeLifeAndRomanceSystem (makes social echoes work seamlessly with affinity, Ring of Bond, marriage & home)
    static bool isAccountEchoNpcId(const std::string& npcId);
    static bool buildRomanceProfileForEcho(
        const Player& player,
        const std::string& npcId,
        RomanceableNpcProfile& outProfile
    );
    static std::vector<RomanceableNpcProfile> socialEchoNpcsFor(const Player& player);

    // Interactive menu (Tavern / City Hub / Arena)
    static void openAccountEchoMenu(Player& player, Random& random);
};

#endif
