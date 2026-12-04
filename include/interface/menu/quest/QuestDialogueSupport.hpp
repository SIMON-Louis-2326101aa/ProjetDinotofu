// EN: QuestDialogueSupport.hpp declares quest title rewards, contextual race/title/passive quest advice, and NPC ambient dialogue helpers.
// FR: QuestDialogueSupport.hpp déclare les récompenses de titres de quête, les conseils contextuels (race/titre/passif) et les dialogues d'ambiance PNJ.

#ifndef DINOTOFU_QUEST_DIALOGUE_SUPPORT_HPP
#define DINOTOFU_QUEST_DIALOGUE_SUPPORT_HPP

#include "entity/Player.hpp"
#include "interface/menu/quest/QuestClientNavigationSupport.hpp"
#include "quest/Quest.hpp"

#include <string>
#include <vector>

namespace QuestDialogueSupport
{
    // EN: Maps a quest rank label (F..Dieu) to a numeric reward/danger weight.
    // FR: Associe un rang de quête (F..Dieu) à un poids numérique de récompense/danger.
    int rankPowerForQuestReward(const std::string& rank);

    // EN: Returns a readable hint indicating where or how the player can advance a quest.
    // FR: Renvoie une indication lisible précisant où ou comment faire avancer une quête.
    std::string questPlayableLocationHint(const Quest& quest);

    // EN: Grants a title if newly unlocked and appends the announcement lines.
    // FR: Attribue un titre s'il est nouvellement débloqué et ajoute les lignes d'annonce.
    void tryGrantQuestTitle(Player& player, std::vector<std::string>& resultLines, const std::string& title, const std::string& reason);

    // EN: Evaluates and awards guild/quest progression titles upon turning in a quest.
    // FR: Évalue et attribue les titres de progression de guilde/quête lors d'une validation.
    void applyQuestTitleRewards(Player& player, const Quest& quest, std::vector<std::string>& resultLines);

    // EN: Checks whether contextual quest advice should be shown according to the player's hint frequency setting.
    // FR: Vérifie si les conseils contextuels de quête doivent s'afficher selon la fréquence d'indications du joueur.
    bool questHintsAllowedByFrequency(const Player& player, const Quest& quest, bool titleOrRaceLine = false);

    // EN: Builds racial, equipped-title, and passive contextual lines for a quest.
    // FR: Construit les lignes contextuelles liées à la race, au titre équipé et aux passifs pour une quête.
    std::vector<std::string> racialQuestContextLines(const Player& player, const Quest& quest);
    bool playerHasEquippedTitleContaining(const Player& player, const std::vector<std::string>& needles);
    std::vector<std::string> equippedTitleQuestContextLines(const Player& player, const Quest& quest);
    bool shouldShowPassiveQuestAdvice(const Player& player, const Quest& quest);
    std::vector<std::string> passiveQuestContextLines(const Player& player, const Quest& quest);

    // EN: Generates acceptance dialogue for guild contracts and personal NPC requests.
    // FR: Génère les dialogues d'acceptation pour les contrats de guilde et demandes personnelles PNJ.
    std::vector<std::string> guildQuestAcceptedDialogueLines(const Player& player, const Quest& quest);
    std::vector<std::string> clientQuestAcceptedDialogueLines(const Player& player, const Quest& quest);

    // EN: Generates ambient NPC greeting lines reacting to player race and quest status.
    // FR: Génère les répliques d'ambiance des PNJ selon la race du joueur et l'état de ses quêtes.
    std::vector<std::string> clientAmbientDialogueLines(
        const Player& player,
        const std::string& clientName,
        const QuestClientNavigationSupport::ClientQuestCounts& counts
    );
}

#endif
