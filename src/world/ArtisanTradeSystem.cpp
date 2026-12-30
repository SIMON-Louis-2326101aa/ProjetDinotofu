// EN: ArtisanTradeSystem.cpp implements dedicated job/trade gameplay for Artisan classes persisted via canonical journal (zero save schema bump).
// FR: ArtisanTradeSystem.cpp implémente le gameplay métier dédié aux classes d'Artisans, persisté via le journal canonique (sans toucher au schéma de sauvegarde).

#include "world/ArtisanTradeSystem.hpp"
#include "economy/shop/DynamicGearAndBlueprintSystem.hpp"

#include "core/CanonicalJournalUtils.hpp"
#include "core/Console.hpp"
#include "core/TextUtils.hpp"
#include "economy/Money.hpp"
#include "entity/Player.hpp"
#include "interface/TerminalInterface.hpp"
#include "interface/menu/common/MessageScreen.hpp"
#include "interface/model/MenuScreen.hpp"
#include "progression/ActionMasterySystem.hpp"
#include "progression/DndSystem.hpp"
#include "world/City.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace
{
    using CanonicalJournalUtils::recordCount;
    using CanonicalJournalUtils::stableHash;

    int statModFor(const Player& player, const std::string& statTag)
    {
        const DndAttributes& a = player.getAttributes();
        if (statTag == "FOR") return DndSystem::attributeModifier(a.getStrength());
        if (statTag == "DEX") return DndSystem::attributeModifier(a.getDexterity());
        if (statTag == "CON") return DndSystem::attributeModifier(a.getConstitution());
        if (statTag == "SAG") return DndSystem::attributeModifier(a.getWisdom());
        if (statTag == "CHA") return DndSystem::attributeModifier(a.getCharisma());
        return DndSystem::attributeModifier(a.getIntelligence());
    }
}

bool ArtisanTradeSystem::isArtisanClass(const std::string& className)
{
    return TextUtils::containsAny(className, {
        "forgeron", "alchimiste", "enchanteur", "artificier", "cuisinier",
        "cartographe", "récupérateur", "recuperateur", "runiste", "bricoleur",
        "intendant", "joaillier", "charpentier", "scribe", "herboriste", "mécanicien", "mecanicien"
    });
}

bool ArtisanTradeSystem::isArtisanPlayer(const Player& player)
{
    return isArtisanClass(player.getType())
        || isArtisanClass(DndSystem::level50BonusClassName(player))
        || isArtisanClass(DndSystem::level100BonusClassName(player));
}

std::string ArtisanTradeSystem::tradeBranchLabel(const std::string& className)
{
    if (TextUtils::containsAny(className, {"forgeron", "charpentier", "bricoleur"})) return "Forge & Charpente";
    if (TextUtils::containsAny(className, {"alchimiste", "herboriste", "cuisinier"})) return "Alchimie, Herboristerie & Rations";
    if (TextUtils::containsAny(className, {"enchanteur", "runiste", "joaillier"})) return "Runes, Gemmes & Enchantement";
    if (TextUtils::containsAny(className, {"artificier", "mécanicien", "mecanicien", "récupérateur", "recuperateur"})) return "Mécanique & Artifice";
    if (TextUtils::containsAny(className, {"cartographe", "scribe", "intendant"})) return "Cartographie, Plans & Logistique";
    return "Apprenti polyvalent";
}

int ArtisanTradeSystem::completedCommissionsCount(const Player& player)
{
    return recordCount(player, "metier_artisan", "commandes_honorees");
}

std::string ArtisanTradeSystem::artisanRankLabel(const Player& player)
{
    const int done = completedCommissionsCount(player);
    if (done >= 30) return "Grand Maître d'atelier";
    if (done >= 15) return "Maître artisan";
    if (done >= 5) return "Compagnon reconnu";
    return "Apprenti de comptoir";
}

int ArtisanTradeSystem::commissionsDoneToday(const Player& player)
{
    const std::string dayKey = "day_" + std::to_string(player.getWorldDaysElapsed());
    return recordCount(player, "metier_artisan_jour", dayKey);
}

std::vector<ArtisanCommission> ArtisanTradeSystem::dailyCommissionsFor(const Player& player, const std::string& cityId)
{
    const int day = player.getWorldDaysElapsed();
    const int lv = std::max(1, player.getLevel());
    const std::string branch = tradeBranchLabel(player.getType());
    const bool specialist = isArtisanPlayer(player);

    static const std::array<const char*, 10> clients = {
        "Capitaine de garde", "Maître caravanier", "Aubergiste local", "Éclaireur de route",
        "Intendant municipal", "Herboriste de quartier", "Archiviste du conseil",
        "Maître-charpentier", "Courrier inter-cité", "Négociant du port"
    };

    struct WorkTemplate
    {
        const char* title;
        const char* desc;
        const char* stat;
        int dcOffset;
        int payFactor;
    };

    std::vector<WorkTemplate> pool;
    if (branch == "Forge & Charpente")
    {
        pool = {
            {"Reforger des ferrures de chariot", "Ajuster quatre essieux tordus avant le départ du convoi.", "FOR", 0, 100},
            {"Tremper une lame de patrouille", "Corriger l'équilibre et affûter sans fragiliser le tranchant.", "DEX", 1, 115},
            {"Renforcer un bouclier fissuré", "Poser des rivets propres et rééquilibrer la poignée interne.", "FOR", 2, 125}
        };
    }
    else if (branch == "Alchimie, Herboristerie & Rations")
    {
        pool = {
            {"Préparer des onguents de route", "Doser un lot de baumes anti-ampoules et anti-gel pour la garde.", "INT", 0, 100},
            {"Stabiliser un extrait d'herbes rares", "Filtrer l'amertume sans perdre la puissance curative.", "SAG", 1, 115},
            {"Composer des rations longue conservation", "Équilibrer sel, séchage et aromates pour 10 jours de marche.", "INT", 2, 120}
        };
    }
    else if (branch == "Runes, Gemmes & Enchantement")
    {
        pool = {
            {"Graver un sceau de coffre", "Tracer une rune d'alerte discrète sans surcharger le métal.", "INT", 0, 105},
            {"Sertir une gemme de lanterne", "Calibrer la monture pour doubler la portée lumineuse nocturne.", "DEX", 1, 120},
            {"Purger une résonance instable", "Apaiser un charme mal gravé ramené d'exploration.", "SAG", 2, 130}
        };
    }
    else if (branch == "Mécanique & Artifice")
    {
        pool = {
            {"Réparer un treuil de porte", "Remplacer les cliquets usés et graisser le mécanisme de levage.", "DEX", 0, 105},
            {"Calibrer un déclencheur de piège non létal", "Régler la tension pour capturer des nuisibles sans blesser les civils.", "INT", 1, 115},
            {"Remettre en état un mécanisme ancien", "Nettoyer les engrenages grippés sans casser les ressorts.", "INT", 2, 130}
        };
    }
    else if (branch == "Cartographie, Plans & Logistique")
    {
        pool = {
            {"Mettre à jour un relevé de routes", "Reporter les nouveaux ponts, gués et postes de garde sur la carte.", "SAG", 0, 100},
            {"Auditer un inventaire d'entrepôt", "Repérer les caisses manquantes et optimiser le rangement.", "INT", 1, 115},
            {"Recopier un plan d'atelier précieux", "Reproduire cotes et annotations au millimètre près.", "DEX", 2, 125}
        };
    }
    else
    {
        pool = {
            {"Aider à l'entretien du comptoir", "Trier des pièces, réparer des sangles et nettoyer les outils.", "DEX", 0, 80},
            {"Vérifier des caisses de fournitures", "Contrôler l'état des emballages avant expédition.", "SAG", 1, 85}
        };
    }

    const int rankBonusPct = std::min(35, completedCommissionsCount(player) * 2);
    std::vector<ArtisanCommission> result;
    for (std::size_t i = 0; i < pool.size(); ++i)
    {
        const std::uint32_t h = stableHash(cityId + ":" + std::to_string(day) + ":" + std::to_string(i) + ":" + branch);
        ArtisanCommission c;
        c.id = cityId + "_d" + std::to_string(day) + "_w" + std::to_string(i);
        c.clientName = clients[h % clients.size()];
        c.tradeBranch = branch;
        c.title = pool[i].title;
        c.description = pool[i].desc;
        c.primaryStat = pool[i].stat;
        c.difficultyDc = std::clamp(11 + pool[i].dcOffset + lv / 10, 11, 20);
        const int base = (specialist ? 70 : 42) + std::min(220, lv * 6);
        c.basePayCopper = std::max(25, base * pool[i].payFactor / 100 * (100 + rankBonusPct) / 100);
        c.baseXp = std::max(18, (specialist ? 38 : 22) + lv * 3);
        result.push_back(c);
    }
    return result;
}

ArtisanWorkResult ArtisanTradeSystem::fulfillCommission(
    Player& player,
    const ArtisanCommission& commission,
    int methodChoice
)
{
    ArtisanWorkResult res;
    if (commissionsDoneToday(player) >= MaxCommissionsPerDay)
    {
        res.lines.push_back("Tu as déjà honoré tes " + std::to_string(MaxCommissionsPerDay) + " commandes d'atelier du jour. Reviens demain.");
        return res;
    }

    const bool specialist = isArtisanPlayer(player);
    const int roll = static_cast<int>(stableHash(player.getName() + ":" + commission.id + ":" + std::to_string(methodChoice) + ":" + std::to_string(commissionsDoneToday(player))) % 20u) + 1;
    const int mod = statModFor(player, commission.primaryStat);
    const int artisanBonus = (specialist ? 2 : 0) + std::min(3, ActionMasterySystem::rankFor(player, ActionMasteryKind::ArtisanEye));
    const int total = roll + mod + artisanBonus;

    int pay = commission.basePayCopper;
    int xp = commission.baseXp;
    int timeUnits = 2;

    if (methodChoice == 1)
    {
        // Finition minutieuse
        res.lines.push_back(
            "Travail minutieux (" + commission.primaryStat + ") : d20(" + std::to_string(roll) + ") + mod(" + std::to_string(mod)
            + ") + métier(+" + std::to_string(artisanBonus) + ") = " + std::to_string(total) + " vs DD " + std::to_string(commission.difficultyDc) + "."
        );
        if (roll == 20 || total >= commission.difficultyDc)
        {
            res.masterwork = true;
            pay = pay * 135 / 100;
            xp = xp * 125 / 100;
            res.lines.push_back("Ouvrage remarquable ! " + commission.clientName + " salue la finition et ajoute un pourboire de qualité.");
        }
        else
        {
            pay = pay * 90 / 100;
            res.lines.push_back("L'ouvrage demande quelques retouches de plus, mais la commande est livrée proprement.");
        }
        timeUnits = 2;
    }
    else if (methodChoice == 3)
    {
        // Cadence rapide
        timeUnits = 1;
        if (total >= commission.difficultyDc - 1)
        {
            pay = pay * 95 / 100;
            res.lines.push_back("Livraison express réussie : " + commission.clientName + " apprécie la rapidité d'exécution.");
        }
        else
        {
            pay = pay * 75 / 100;
            res.lines.push_back("Travail un peu pressé : fonctionnel, mais quelques défauts réduisent légèrement la paie.");
        }
    }
    else
    {
        // Travail standard fiable
        timeUnits = 2;
        res.lines.push_back("Exécution propre et régulière : " + commission.clientName + " règle la commande comme convenu.");
    }

    const int dayBefore = player.getWorldDaysElapsed();
    player.getInventory().earnCopper(pay);
    player.gainExperience(xp);
    player.advanceWorldDayUnits(timeUnits);
    const int dayAfter = player.getWorldDaysElapsed();
    // Enregistre la commande sur la journée effective de livraison (évite de réinitialiser le quota
    // gratuitement si une commande du soir/nuit déborde sur le lendemain).
    const std::string effectiveDayKey = "day_" + std::to_string(dayAfter);
    player.recordCanonicalEvent("metier_artisan", "commandes_honorees", commission.title, 1);
    player.recordCanonicalEvent("atelier_ville_commandes", player.getCurrentCityId(), commission.title, 1);
    player.recordCanonicalEvent("metier_artisan_jour", effectiveDayKey, commission.id, 1);
    if (dayAfter > dayBefore)
    {
        res.lines.push_back("Fin de journée atteinte pendant l'ouvrage : le temps passe au lendemain (" + player.formatWorldDateTimeLine() + ").");
    }
    ActionMasterySystem::recordPractice(player, ActionMasteryKind::ArtisanEye, res.masterwork ? 2 : 1);

    res.completed = true;
    res.copperEarned = pay;
    res.xpEarned = xp;
    res.lines.push_back("Paie reçue : +" + Money::formatCopper(pay) + " | +" + std::to_string(xp) + " XP.");
    res.lines.push_back("Rang d'atelier actuel : " + artisanRankLabel(player) + " (" + std::to_string(completedCommissionsCount(player)) + " commande(s) honorée(s)).");
    return res;
}

bool ArtisanTradeSystem::performDailyWorkshopMaintenance(Player& player, std::vector<std::string>& outLines)
{
    if (!isArtisanPlayer(player))
    {
        outLines.push_back("L'entretien personnel d'atelier gratuit est réservé aux classes d'Artisans.");
        return false;
    }
    const std::string key = "maint_day_" + std::to_string(player.getWorldDaysElapsed());
    if (recordCount(player, "metier_artisan_entretien", key) > 0)
    {
        outLines.push_back("Tu as déjà effectué ton entretien d'atelier aujourd'hui.");
        return false;
    }

    int repairedCount = 0;
    const int restoreBonus = 22 + std::min(25, completedCommissionsCount(player));
    if (player.hasEquippedWeapon())
    {
        Weapon* w = player.getInventory().getMutableWeapon(player.getEquippedWeaponIndex());
        if (w != nullptr && w->getMaxDurability() > 0 && w->getDurability() < w->getMaxDurability())
        {
            const int before = w->getDurability();
            w->repair(restoreBonus);
            outLines.push_back("Arme entretenue (" + w->getName() + ") : durabilité " + std::to_string(before) + " -> " + std::to_string(w->getDurability()) + "/" + std::to_string(w->getMaxDurability()) + ".");
            ++repairedCount;
        }
    }
    if (player.hasEquippedArmor())
    {
        Armor* a = player.getInventory().getMutableArmor(player.getEquippedArmorIndex());
        if (a != nullptr && a->getMaxDurability() > 0 && a->getDurability() < a->getMaxDurability())
        {
            const int before = a->getDurability();
            a->repair(restoreBonus);
            outLines.push_back("Armure entretenue (" + a->getName() + ") : durabilité " + std::to_string(before) + " -> " + std::to_string(a->getDurability()) + "/" + std::to_string(a->getMaxDurability()) + ".");
            ++repairedCount;
        }
    }

    if (repairedCount == 0)
    {
        outLines.push_back("Ton équipement équipé est déjà en parfait état : inutile d'user ta séance d'entretien.");
        return false;
    }

    player.advanceWorldDayUnits(1);
    player.recordCanonicalEvent("metier_artisan_entretien", key, "Entretien quotidien d'atelier", 1);
    ActionMasterySystem::recordPractice(player, ActionMasteryKind::ArtisanEye, 1);
    outLines.push_back("Ton savoir-faire d'artisan t'évite des frais de réparation en boutique.");
    return true;
}

void ArtisanTradeSystem::openArtisanTradeMenu(Player& player, const std::string& cityId)
{
    const City* city = City::findById(cityId);
    const std::string cityName = (city != nullptr) ? city->getName() : cityId;

    while (true)
    {
        const bool specialist = isArtisanPlayer(player);
        const int doneToday = commissionsDoneToday(player);
        const int remainingToday = std::max(0, MaxCommissionsPerDay - doneToday);

        MenuScreen screen("MÉTIER & ATELIER — " + cityName, "world.artisan_trade.menu");
        screen.addSubtitle(
            "Spécialité : " + tradeBranchLabel(player.getType())
            + " | Rang : " + artisanRankLabel(player)
            + " | Commandes du jour restantes : " + std::to_string(remainingToday) + "/" + std::to_string(MaxCommissionsPerDay)
        );
        screen.addLine(specialist
            ? "En tant qu'Artisan, tu accèdes aux commandes spécialisées, aux bonus de qualité et à l'entretien quotidien de ton matériel."
            : "Tu n'es pas d'une classe d'Artisan : tu peux quand même prendre de petits travaux d'apprenti au comptoir.");
        screen.addBackOption("Retour à la ville", "world.artisan_trade.back");
        screen.addOption(1, "Prendre une commande client (" + std::to_string(remainingToday) + " restante(s) aujourd'hui)",
            remainingToday > 0
                ? "Réaliser un ouvrage rémunéré selon ta spécialité et choisir ta méthode d'atelier."
                : "Raison : quota journalier de " + std::to_string(MaxCommissionsPerDay) + " commandes atteint pour aujourd'hui.",
            remainingToday > 0, "world.artisan_trade.commissions");
        screen.addOption(2, "Entretien personnel d'atelier (gratuit 1x/jour)",
            specialist
                ? "Répare gratuitement une partie de la durabilité de ton arme et armure équipées."
                : "Raison : réservé aux classes d'Artisans (Forgeron, Alchimiste, Enchanteur, Artificier, etc.).",
            specialist, "world.artisan_trade.maintenance");
        screen.addOption(3, "Carnet de métier & réputation d'atelier",
            "Consulter ton rang d'artisan, ton nombre total d'ouvrages livrés et tes avantages.",
            true, "world.artisan_trade.ledger");
        screen.addOption(90, "Plans & Artisanat avancé (" + std::to_string(DynamicGearAndBlueprintSystem::knownBlueprintCount(player)) + "/" + std::to_string(DynamicGearAndBlueprintSystem::totalBlueprintCount()) + ")",
            "Fabriquer potions %, armes et armures depuis tes plans appris (3 plans connus dès le départ ; d'autres à acheter en Forge/Bibliothèque/Alchimiste ou découvrir sur le terrain).",
            true, "world.artisan_trade.blueprints");

        const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choisis une action d'atelier.");
        Console::clear();
        if (choice == 0) return;

        if (choice == 90)
        {
            DynamicGearAndBlueprintSystem::openBlueprintWorkshopMenu(player);
            continue;
        }

        if (choice == 1)
        {
            const std::vector<ArtisanCommission> list = dailyCommissionsFor(player, cityId);
            MenuScreen cScreen("COMMANDES D'ATELIER DU JOUR", "world.artisan_trade.commissions.list");
            cScreen.addSubtitle("Choisis une commande puis ta méthode de fabrication.");
            cScreen.addBackOption("Retour", "world.artisan_trade.commissions.back");
            for (std::size_t i = 0; i < list.size(); ++i)
            {
                const ArtisanCommission& c = list[i];
                cScreen.addOption(
                    static_cast<int>(i + 1),
                    c.title + " (" + c.clientName + ")",
                    c.description + " | Paie de base : " + Money::formatCopper(c.basePayCopper) + " | Test : " + c.primaryStat + " DD " + std::to_string(c.difficultyDc),
                    true,
                    "world.artisan_trade.commissions.pick"
                );
            }
            const int cPick = TerminalInterface::askMenuChoiceFromOptions(cScreen, "Choisis une commande.");
            Console::clear();
            if (cPick < 1 || cPick > static_cast<int>(list.size())) continue;

            const ArtisanCommission& selected = list[static_cast<std::size_t>(cPick - 1)];
            MenuScreen mScreen("MÉTHODE D'ATELIER", "world.artisan_trade.method");
            mScreen.addSubtitle(selected.title + " — " + selected.clientName);
            mScreen.addLine(selected.description);
            mScreen.addBackOption("Annuler la commande", "world.artisan_trade.method.back");
            mScreen.addOption(1, "Finition minutieuse (jet " + selected.primaryStat + " DD " + std::to_string(selected.difficultyDc) + ")",
                "Si réussi : qualité remarquable (+35 % paie, +25 % XP, +2 pratique Œil d'artisan).", true, "world.artisan_trade.method.fine");
            mScreen.addOption(2, "Exécution standard fiable",
                "Aucun risque d'imperfection : paie et XP de base garantis.", true, "world.artisan_trade.method.std");
            mScreen.addOption(3, "Cadence rapide (1 unité de temps)",
                "Plus rapide, mais léger risque de finition imparfaite.", true, "world.artisan_trade.method.fast");

            const int mPick = TerminalInterface::askMenuChoiceFromOptions(mScreen, "Choisis ta méthode.");
            Console::clear();
            if (mPick == 0) continue;

            const ArtisanWorkResult res = fulfillCommission(player, selected, mPick);
            MessageScreen::show("COMPTE-RENDU D'ATELIER", "world.artisan_trade.result", res.lines, false);
            continue;
        }

        if (choice == 2)
        {
            std::vector<std::string> lines;
            performDailyWorkshopMaintenance(player, lines);
            MessageScreen::show("ENTRETIEN D'ATELIER", "world.artisan_trade.maintenance.result", lines, false);
            continue;
        }

        if (choice == 3)
        {
            const int done = completedCommissionsCount(player);
            MessageScreen::show(
                "CARNET DE MÉTIER",
                "world.artisan_trade.ledger.view",
                {
                    "Classe active : " + player.getType() + " (" + (specialist ? "Classe d'Artisan" : "Non-Artisan") + ").",
                    "Branche : " + tradeBranchLabel(player.getType()) + ".",
                    "Rang d'atelier : " + artisanRankLabel(player) + ".",
                    "Commandes honorées au total : " + std::to_string(done) + ".",
                    "Bonus de paie lié au rang : +" + std::to_string(std::min(35, done * 2)) + " %.",
                    "Maîtrise Œil d'artisan : rang " + std::to_string(ActionMasterySystem::rankFor(player, ActionMasteryKind::ArtisanEye)) + "/5."
                },
                false
            );
        }
    }
}
