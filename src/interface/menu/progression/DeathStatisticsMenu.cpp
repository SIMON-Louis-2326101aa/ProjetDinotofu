// EN: DeathStatisticsMenu.cpp implements the terminal archive for DeathRecords, active scars/trauma, and Mortal/Lethal tomb legacy claims.
// FR: DeathStatisticsMenu.cpp implémente les archives terminal des DeathRecords, cicatrices/traumatismes actifs et hommages d'héritage en Mortel/Léthal.
// English: This file belongs to Dinotofu. Code identifiers are written in English; player-facing text can stay in French.
// Français : Ce fichier appartient à Dinotofu. Les identifiants du code sont en anglais ; les textes affichés au joueur peuvent rester en français.

#include "interface/menu/progression/DeathStatisticsMenu.hpp"

#include "core/Console.hpp"
#include "entity/Player.hpp"
#include "interface/TerminalInterface.hpp"
#include "interface/menu/common/MessageScreen.hpp"
#include "interface/model/MenuScreen.hpp"
#include "progression/death/LegacyAndScarSystem.hpp"
#include "progression/statistics/AccountStatisticsTracker.hpp"
#include "progression/statistics/CharacterStatistics.hpp"
#include "progression/statistics/DeathRecord.hpp"
#include "world/City.hpp"

#include <string>
#include <vector>

void DeathStatisticsMenu::open(
    Player& player,
    const std::string& accountName,
    DifficultyMode difficulty,
    DeathRuleMode deathRule
)
{
    while (true)
    {
        const int newTombRumors = LegacyAndScarSystem::syncLocalTombRumorsForCity(player, accountName);
        const std::vector<DeathRecordData> allRecords = DeathRecord::loadAllForAccount(accountName);
        const std::vector<DeathRecordData> localTombs = LegacyAndScarSystem::availableTombsInCity(
            accountName,
            player.getCurrentCityId(),
            player.getName()
        );
        const bool legacyAllowed = LegacyAndScarSystem::isLegacyEligible(difficulty, deathRule);
        const City* currentCity = City::findById(player.getCurrentCityId());
        const std::string cityName = currentCity != nullptr ? currentCity->getName() : "Ville locale";

        MenuScreen screen("ARCHIVES DES MORTS, CICATRICES & HÉRITAGE", "progression.death_statistics.hub");
        for (const std::string& statLine : CharacterStatistics::fromPlayer(player).buildSummaryLines())
        {
            screen.addLine(statLine);
        }
        for (const std::string& accLine : AccountStatisticsTracker::buildAccountSummaryLines(accountName))
        {
            screen.addLine(accLine);
        }
        if (newTombRumors > 0)
        {
            screen.addLine("Rumeur locale entendue : les habitants de " + cityName + " évoquent encore " + std::to_string(newTombRumors) + " ancien(s) héros tombé(s) près d'ici.");
        }
        screen.addLine("Cicatrices / traumatismes actifs : " + std::to_string(LegacyAndScarSystem::activeScarCount(player))
            + "/" + std::to_string(LegacyAndScarSystem::MAX_ACTIVE_SCARS) + ".");
        screen.addLine("Registre des morts du compte (" + accountName + ") : " + std::to_string(allRecords.size()) + " stèle(s) archivée(s).");
        if (legacyAllowed)
        {
            screen.addLine("Tombes d'héritage honorables à " + cityName + " : " + std::to_string(localTombs.size()) + ".");
        }
        else
        {
            screen.addLine("Héritage de tombe : réservé aux parties en mode Mortel ou Léthal.");
        }

        screen.addBackOption("Retour", "progression.death_statistics.back");
        screen.addOption(1, "Cicatrices et traumatismes actifs", "Voir les effets bornés et contreparties de tes marques vécues.", true, "progression.death_statistics.scars");
        screen.addOption(2, "Registre des morts du compte", "Relire la mort racontée et les stèles des anciens personnages tombés.", true, "progression.death_statistics.records");
        screen.addOption(
            3,
            "Honorer une tombe d'héritage ici (" + std::to_string(localTombs.size()) + ")",
            legacyAllowed
                ? ("Se recueillir sur une stèle d'ancien personnage tombé près de " + cityName + " (hommage unique borné).")
                : "Indisponible hors mode Mortel ou Léthal.",
            legacyAllowed && !localTombs.empty(),
            "progression.death_statistics.legacy"
        );

        const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis une section.");
        Console::clear();
        if (choice == 0) return;

        if (choice == 1)
        {
            MessageScreen::show(
                "CICATRICES ET TRAUMATISMES",
                "progression.death_statistics.scars.view",
                LegacyAndScarSystem::buildScarStatusLines(player)
            );
            continue;
        }

        if (choice == 2)
        {
            player.recordCanonicalEvent("archives_morts_consultees", accountName.empty() ? "local" : accountName, "Consultation des archives des morts", 1);
            std::vector<std::string> lines;
            if (allRecords.empty())
            {
                lines.push_back("Aucune mort définitive n'est encore archivée pour le compte " + accountName + ".");
            }
            else
            {
                for (const DeathRecordData& rec : allRecords)
                {
                    lines.push_back("- " + rec.epitaph);
                    lines.push_back("  Cause : " + rec.cause + " | Lieu : " + rec.locationContext + " | Mode : " + rec.difficultyLabel + "/" + rec.deathRuleLabel);
                    lines.push_back("  Serments : " + rec.activeOathsSummary + " | Héritage : "
                        + (rec.legacyClaimed ? ("honoré par " + rec.legacyClaimedBy) : "encore disponible en Mortel/Léthal"));
                }
            }
            MessageScreen::show("STÈLES ET MORTS RACONTÉES", "progression.death_statistics.records.view", lines);
            continue;
        }

        if (choice == 3 && legacyAllowed && !localTombs.empty())
        {
            MenuScreen tombScreen("STÈLES D'HÉRITAGE — " + cityName, "progression.death_statistics.legacy.select");
            tombScreen.addLine("Chaque tombe ne peut être honorée qu'une seule fois par un héritier en Mortel/Léthal.");
            tombScreen.addBackOption("Retour", "progression.death_statistics.legacy.back");
            for (std::size_t i = 0; i < localTombs.size(); ++i)
            {
                const DeathRecordData& tomb = localTombs[i];
                tombScreen.addOption(
                    static_cast<int>(i + 1),
                    tomb.characterName + " (niv. " + std::to_string(tomb.level) + ", " + tomb.className + ")",
                    "Tombé face à " + tomb.killerName + " après " + std::to_string(tomb.worldDaysSurvived) + " jour(s).",
                    true,
                    "progression.death_statistics.legacy." + std::to_string(i)
                );
            }
            const int tombChoice = TerminalInterface::askMenuChoiceFromOptions(tombScreen, "Choisis une stèle à honorer.");
            Console::clear();
            if (tombChoice >= 1 && tombChoice <= static_cast<int>(localTombs.size()))
            {
                std::vector<std::string> legacyLines;
                LegacyAndScarSystem::honorTombAndClaimLegacy(
                    player,
                    difficulty,
                    deathRule,
                    localTombs[static_cast<std::size_t>(tombChoice - 1)],
                    legacyLines
                );
                MessageScreen::show("HOMMAGE D'HÉRITAGE", "progression.death_statistics.legacy.result", legacyLines);
            }
        }
    }
}
