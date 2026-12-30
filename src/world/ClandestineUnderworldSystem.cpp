// EN: ClandestineUnderworldSystem.cpp implements anti-power clandestine services, double identity masks, illegal goods detection and guard searches (canonical journal persistence, zero schema bump).
// FR: ClandestineUnderworldSystem.cpp implémente les services clandestins anti-pouvoir, le masque de double identité, les objets illégaux et les fouilles de gardes (persistance journal canonique, 0 bump de schéma).

#include "world/ClandestineUnderworldSystem.hpp"
#include "world/reapers/ReaperWorldSystem.hpp"

#include "core/Console.hpp"
#include "core/Random.hpp"
#include "core/TextUtils.hpp"
#include "economy/Money.hpp"
#include "interface/TerminalInterface.hpp"
#include "interface/menu/common/MessageScreen.hpp"
#include "interface/model/MenuScreen.hpp"
#include "progression/DndSystem.hpp"
#include "world/City.hpp"
#include "world/LunarCycleSystem.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
    std::string trimClean(const std::string& raw)
    {
        std::size_t s = 0;
        while (s < raw.size() && std::isspace(static_cast<unsigned char>(raw[s]))) ++s;
        std::size_t e = raw.size();
        while (e > s && std::isspace(static_cast<unsigned char>(raw[e - 1]))) --e;
        return raw.substr(s, e - s);
    }

    int stealthBonusFor(const Player& player)
    {
        const DndAttributes& a = player.getAttributes();
        const int bestMod = std::max(
            DndSystem::attributeModifier(a.getDexterity()),
            DndSystem::attributeModifier(a.getCharisma())
        );
        int bonus = bestMod;
        if (ClandestineUnderworldSystem::isStealthArchetypeClass(player))
        {
            // Voleur / Assassin / classes furtives ont une vraie dissimulation dès les niveaux 1-2.
            bonus += 3 + (player.getLevel() >= 2 ? 1 : 0);
        }
        if (ClandestineUnderworldSystem::isDisguiseActive(player))
        {
            bonus += 2;
        }
        return bonus;
    }

    int confiscateAllIllegalMaterials(Player& player, std::vector<std::string>& outNames)
    {
        Inventory& inv = player.getInventory();
        int totalConfiscated = 0;
        for (int i = inv.getMaterialCount() - 1; i >= 0; --i)
        {
            const Material mat = inv.getMaterial(i);
            if (!ClandestineUnderworldSystem::isIllegalMaterial(mat)) continue;
            const int qty = mat.getQuantity();
            if (qty > 0 && inv.removeMaterialQuantity(i, qty))
            {
                totalConfiscated += qty;
                outNames.push_back(mat.getName() + " x" + std::to_string(qty));
            }
        }
        return totalConfiscated;
    }

    void setJournalRecordCount(Player& player, const std::string& category, const std::string& key, const std::string& label, int targetCount)
    {
        const int current = player.getCanonicalJournalRecordCount(category, key);
        const int delta = targetCount - current;
        if (delta != 0)
        {
            player.recordCanonicalEvent(category, key, label, delta);
        }
        else if (!label.empty() && current > 0)
        {
            player.recordCanonicalEvent(category, key, label, 0);
        }
    }
}

bool ClandestineUnderworldSystem::isStealthArchetypeClass(const Player& player)
{
    return TextUtils::containsAny(player.getType(), {
        "voleur", "assassin", "ombrelame", "roublard", "brigand", "miragien", "umbromancien", "rôdeur", "rodeur"
    });
}

bool ClandestineUnderworldSystem::isIllegalMaterial(const Material& material)
{
    if (material.getId().rfind("illegal_", 0) == 0) return true;
    const std::string combined = material.getCategory() + " " + material.getName();
    return TextUtils::containsAny(combined, {"illégal", "illegal", "contrebande", "prohibé", "prohibe", "illicite"});
}

int ClandestineUnderworldSystem::countIllegalMaterials(const Player& player)
{
    int total = 0;
    const Inventory& inv = player.getInventory();
    for (int i = 0; i < inv.getMaterialCount(); ++i)
    {
        const Material& mat = inv.getMaterial(i);
        if (isIllegalMaterial(mat))
        {
            total += std::max(0, mat.getQuantity());
        }
    }
    return total;
}

bool ClandestineUnderworldSystem::hasDisguiseMask(const Player& player)
{
    return player.getInventory().countMaterialById("illegal_identity_mask") > 0;
}

bool ClandestineUnderworldSystem::isDisguiseActive(const Player& player)
{
    return player.getCanonicalJournalRecordCount("double_identite", "active") > 0
        && (hasDisguiseMask(player) || isStealthArchetypeClass(player));
}

std::string ClandestineUnderworldSystem::activePublicIdentityName(const Player& player)
{
    if (!isDisguiseActive(player))
    {
        return player.getName();
    }
    for (const PlayerJournalRecord& rec : player.getCanonicalJournalRecords())
    {
        if (rec.category == "double_identite" && rec.key == "alias" && !rec.label.empty())
        {
            return rec.label;
        }
    }
    return "Voyageur masqué";
}

int ClandestineUnderworldSystem::disguiseCoverIntegrity(const Player& player)
{
    if (!isDisguiseActive(player)) return 0;
    const int illegalCount = countIllegalMaterials(player);
    int integrity = hasDisguiseMask(player) ? 85 : 65;
    if (isStealthArchetypeClass(player)) integrity += 10;
    integrity -= std::min(40, illegalCount * 8);
    if (LunarCycleSystem::isTheftBlocked(player)) integrity -= 15; // Lune Blanche : lumière vive
    return std::clamp(integrity, 15, 98);
}

bool ClandestineUnderworldSystem::activateDoubleIdentity(
    Player& player,
    const std::string& publicAlias,
    std::vector<std::string>& outLines
)
{
    const std::string cleanAlias = trimClean(publicAlias);
    if (cleanAlias.empty() || cleanAlias.size() > 32)
    {
        outLines.push_back("Choisis un nom d'emprunt valide (1 à 32 caractères).");
        return false;
    }
    if (!hasDisguiseMask(player) && !isStealthArchetypeClass(player))
    {
        outLines.push_back("Il faut posséder un Masque de Voile d'Identité [ILLÉGAL] ou appartenir à une classe furtive (Voleur, Assassin, etc.).");
        return false;
    }

    setJournalRecordCount(player, "double_identite", "active", "Double identité active", 1);
    setJournalRecordCount(player, "double_identite", "alias", cleanAlias, 1);
    player.grantTitle("L'autre visage");
    player.recordHistoricalEvent(
        "double_identite",
        "activation",
        "Identité publique masquée adoptée sous l'alias « " + cleanAlias + " ».",
        false
    );
    outLines.push_back("Double identité activée : tu te présentes désormais sous le nom « " + cleanAlias + " ».");
    outLines.push_back("Solidité estimée de ta couverture : " + std::to_string(disguiseCoverIntegrity(player)) + "%.");
    outLines.push_back("Attention : transporter trop d'objets [ILLÉGAL] ou tomber sur une fouille insistante peut fissurer ta couverture.");
    return true;
}

void ClandestineUnderworldSystem::deactivateDoubleIdentity(Player& player)
{
    setJournalRecordCount(player, "double_identite", "active", "Double identité retirée", 0);
}

Material ClandestineUnderworldSystem::createIdentityMaskItem()
{
    return Material(
        "illegal_identity_mask",
        "Masque de Voile d'Identité [ILLÉGAL]",
        "Masque arcanique de contrebande brouillant les traits et la voix : permet de créer une double identité publique. Confisqué si repéré lors d'une fouille de gardes.",
        "Contrebande — Illégal",
        90,
        1
    );
}

Material ClandestineUnderworldSystem::createContrabandItemById(const std::string& itemId)
{
    if (itemId == "illegal_identity_mask")
    {
        return createIdentityMaskItem();
    }
    if (itemId == "illegal_venom_vial")
    {
        return Material(
            "illegal_venom_vial",
            "Fiole de venin prohibé [ILLÉGAL]",
            "Toxine interdite par décret municipal. Utile au marché noir mais saisie immédiatement lors d'une fouille.",
            "Contrebande — Illégal",
            45,
            1
        );
    }
    if (itemId == "illegal_forged_pass")
    {
        return Material(
            "illegal_forged_pass",
            "Faux laissez-passer municipal [ILLÉGAL]",
            "Imitation presque convaincante d'un tampon de porte de ville. Réduit le risque de fouille mais aggrave l'amende si découvert.",
            "Contrebande — Illégal",
            60,
            1
        );
    }
    return Material(
        "illegal_smoke_powder",
        "Poudre fumigène illicite [ILLÉGAL]",
        "Mélange aveuglant interdit dans l'enceinte des cités. Pratique pour fausser compagnie à une patrouille.",
        "Contrebande — Illégal",
        35,
        1
    );
}

GuardInspectionResult ClandestineUnderworldSystem::resolveGuardInspection(
    Player& player,
    int responseChoice,
    Random& random,
    bool forceTrigger
)
{
    GuardInspectionResult res;
    const int illegalCount = countIllegalMaterials(player);
    if (illegalCount <= 0)
    {
        return res;
    }

    int triggerChance = std::min(75, 16 + illegalCount * 12);
    if (LunarCycleSystem::isTheftBlocked(player)) triggerChance += 18; // Lune Blanche : patrouilles très vigilantes
    if (player.getInventory().countMaterialById("illegal_forged_pass") > 0) triggerChance = std::max(8, triggerChance - 14);
    if (isStealthArchetypeClass(player)) triggerChance = std::max(8, triggerChance - 10);

    if (!forceTrigger && random.between(1, 100) > triggerChance)
    {
        return res;
    }

    res.triggered = true;
    const int baseFine = 35 + illegalCount * 30;
    const bool whiteMoon = LunarCycleSystem::isTheftBlocked(player);

    if (responseChoice == 2)
    {
        // Bluffer / dissimuler (jet d20 + DEX/CHA + bonus Voleur/Masque)
        const int roll = random.rollD20();
        const int bonus = stealthBonusFor(player);
        const int dc = 12 + std::min(6, illegalCount) + (whiteMoon ? 3 : 0);
        const int total = roll + bonus;
        res.lines.push_back(
            "Jet de dissimulation : d20(" + std::to_string(roll) + ") + bonus("
            + (bonus >= 0 ? "+" : "") + std::to_string(bonus) + ") = " + std::to_string(total)
            + " contre DD " + std::to_string(dc) + "."
        );
        if (roll == 20 || total >= dc)
        {
            res.evaded = true;
            player.grantTitle("Rien à déclarer, monsieur l'agent");
            res.lines.push_back("Tu détournes l'attention du garde avec sang-froid : tes effets [ILLÉGAL] passent inaperçus.");
            return res;
        }
        res.lines.push_back("Le garde tique sur un détail suspect et fouille ton sac sans ménagement !");
        if (isDisguiseActive(player))
        {
            deactivateDoubleIdentity(player);
            res.disguiseBlown = true;
            res.lines.push_back("Ta double identité est compromise par le contrôle : le masque est retiré de force !");
        }
        std::vector<std::string> seized;
        res.confiscatedItemsCount = confiscateAllIllegalMaterials(player, seized);
        if (res.confiscatedItemsCount > 0)
        {
            player.grantTitle("Les mains dans le sac");
        }
        const int heavyFine = std::min<int>(static_cast<int>(player.getInventory().getTotalCopper()), baseFine * 140 / 100);
        if (heavyFine > 0 && player.getInventory().spendCopper(heavyFine))
        {
            res.finePaidCopper = heavyFine;
        }
        player.recordCanonicalEvent("reputation_locale_negative", player.getCurrentCityId(), "Contrebande repérée lors d'une fouille", 2);
        res.lines.push_back("Objets illégaux saisis : " + std::to_string(res.confiscatedItemsCount) + ".");
        res.lines.push_back("Amende majorée payée : " + Money::formatCopper(res.finePaidCopper) + ".");
        return res;
    }

    if (responseChoice == 3)
    {
        const int bribeCost = baseFine;
        if (whiteMoon)
        {
            res.lines.push_back("Lune d'Éclat (Blanche pure) : le garde refuse sèchement tout pot-de-vin sous cette lumière !");
        }
        else if (player.getInventory().getTotalCopper() >= bribeCost && player.getInventory().spendCopper(bribeCost))
        {
            res.evaded = true;
            res.finePaidCopper = bribeCost;
            res.lines.push_back("Tu glisses discrètement " + Money::formatCopper(bribeCost) + " au garde, qui détourne le regard.");
            res.lines.push_back("Aucun objet illégal n'a été confisqué.");
            return res;
        }
        else
        {
            res.lines.push_back("Pas assez de pièces pour convaincre le garde (" + Money::formatCopper(bribeCost) + " requis). La fouille a lieu.");
        }
    }

    // Soumission calme (ou échec pot-de-vin)
    std::vector<std::string> seized;
    res.confiscatedItemsCount = confiscateAllIllegalMaterials(player, seized);
    if (res.confiscatedItemsCount > 0)
    {
        player.grantTitle("Les mains dans le sac");
    }
    if (isDisguiseActive(player) && !hasDisguiseMask(player))
    {
        deactivateDoubleIdentity(player);
        res.disguiseBlown = true;
        res.lines.push_back("Ton Masque de Voile d'Identité a été confisqué : ta double identité est immédiatement levée !");
    }
    const int fine = std::min<int>(static_cast<int>(player.getInventory().getTotalCopper()), baseFine);
    if (fine > 0 && player.getInventory().spendCopper(fine))
    {
        res.finePaidCopper = fine;
    }
    player.recordCanonicalEvent("reputation_locale_negative", player.getCurrentCityId(), "Objets illégaux confisqués par la garde", 1);
    res.lines.push_back("La garde inspecte tes sacoches et saisit les articles marqués [ILLÉGAL].");
    for (const std::string& s : seized)
    {
        res.lines.push_back("  - Saisi : " + s);
    }
    res.lines.push_back("Amende municipale réglée : " + Money::formatCopper(res.finePaidCopper) + ".");
    return res;
}

bool ClandestineUnderworldSystem::maybeRunInteractiveGuardInspection(Player& player, Random& random)
{
    const int illegalCount = countIllegalMaterials(player);
    if (illegalCount <= 0) return false;

    int triggerChance = std::min(65, 14 + illegalCount * 10);
    if (LunarCycleSystem::isTheftBlocked(player)) triggerChance += 15;
    if (isStealthArchetypeClass(player)) triggerChance = std::max(8, triggerChance - 10);
    if (random.between(1, 100) > triggerChance) return false;

    const int baseFine = 35 + illegalCount * 30;
    MenuScreen screen("CONTRÔLE DE LA GARDE", "world.clandestine.guard_search");
    const City* cityPtr = City::findById(player.getCurrentCityId());
    const std::string cityLabel = (cityPtr != nullptr) ? cityPtr->getName() : player.getCurrentCityId();
    screen.addSubtitle("Patrouille des portes — " + cityLabel);
    screen.addLine("Un sergent de garde t'arrête en remarquant un paquet suspect dans tes affaires.");
    screen.addLine("Identité présentée : " + activePublicIdentityName(player)
        + (isDisguiseActive(player) ? " [Masque actif — couverture " + std::to_string(disguiseCoverIntegrity(player)) + "%]" : ""));
    screen.addLine("Objets [ILLÉGAL] transportés : " + std::to_string(illegalCount) + ".");
    screen.addOption(1, "Accepter la fouille calmement", "Saisie des articles [ILLÉGAL] et amende standard (~" + Money::formatCopper(baseFine) + ").", true, "guard.search.comply");
    screen.addOption(2, "Dissimuler / bluffer (jet DEX/CHA)", "Tenter de faire passer la contrebande ; amende majorée si tu es repéré.", true, "guard.search.bluff");
    screen.addOption(3, "Soudoyer discrètement (" + Money::formatCopper(baseFine) + ")", "Évite la confiscation hors Lune Blanche si tu as la somme.", !LunarCycleSystem::isTheftBlocked(player), "guard.search.bribe");

    const int pick = TerminalInterface::askMenuChoiceFromOptions(screen, "Choix invalide.");
    Console::clear();
    const GuardInspectionResult res = resolveGuardInspection(player, pick, random, true);
    MessageScreen::show(
        res.evaded ? "CONTRÔLE ESQUIVÉ" : "FOUILLE DE LA GARDE",
        "world.clandestine.guard_search.result",
        res.lines,
        false
    );
    return true;
}

void ClandestineUnderworldSystem::openClandestineQuarterMenu(Player& player, Random& random)
{
    const City* cityPtr = City::findById(player.getCurrentCityId());
    const std::string cityName = (cityPtr != nullptr) ? cityPtr->getName() : player.getCurrentCityId();
    while (true)
    {
        const int missingHp = std::max(0, player.getMaxHp() - player.getHp());
        const int cheapHealCost = std::max(8, missingHp / 4);
        const int illegalCount = countIllegalMaterials(player);

        MenuScreen screen("QUARTIER CLANDESTIN — " + cityName, "world.clandestine.menu");
        screen.addSubtitle("Réseau anti-pouvoir, soins à bas prix, contrebande & double identité");
        screen.addLine("Identité publique actuelle : " + activePublicIdentityName(player)
            + (isDisguiseActive(player) ? " [Double identité active — couverture " + std::to_string(disguiseCoverIntegrity(player)) + "%]" : " [Visage découvert]"));
        screen.addLine("Articles [ILLÉGAL] dans le sac : " + std::to_string(illegalCount)
            + " | Bourse : " + player.getInventory().getWalletLine());
        screen.addBackOption("Quitter le quartier discret", "world.clandestine.back");
        screen.addOption(
            1,
            "Soigneur clandestin à bas prix (" + Money::formatCopper(cheapHealCost) + ")",
            missingHp <= 0 ? "Tu es déjà en pleine forme." : "Soigne jusqu'à 75% PV bien moins cher que l'infirmerie officielle (sans registre).",
            missingHp > 0 && player.getInventory().getTotalCopper() >= cheapHealCost,
            "world.clandestine.heal"
        );
        screen.addOption(
            2,
            "Rassemblement clandestin anti-pouvoir",
            "Écouter les dissidents locaux : rumeurs de patrouilles, Lune à venir et contacts discrets.",
            true,
            "world.clandestine.gathering"
        );
        screen.addOption(
            3,
            "Comptoir de contrebande [ILLÉGAL]",
            "Acheter le Masque de Voile d'Identité ou des articles marqués [ILLÉGAL] (risque de fouille des gardes).",
            true,
            "world.clandestine.shop"
        );
        screen.addOption(
            4,
            "Double identité & Masque",
            isDisguiseActive(player)
                ? "Gérer ou retirer ton alias public (« " + activePublicIdentityName(player) + " »)."
                : "Créer une identité d'emprunt (nécessite Masque de Voile d'Identité ou classe furtive Voleur/Assassin).",
            true,
            "world.clandestine.disguise"
        );
        const bool reaperRelayKnown = ReaperWorldSystem::hasCredibleKnowledge(player);
        if (reaperRelayKnown)
        {
            screen.addOption(
                5,
                "Relais silencieux (Echo Unit — " + ReaperWorldSystem::currentRankLabel(player) + ")",
                "Dossiers classifiés optionnels réservés aux aventuriers ayant déjà croisé une trace crédible.",
                true,
                "world.clandestine.reaper_relay"
            );
        }

        const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choix invalide.");
        Console::clear();
        if (choice == 5 && reaperRelayKnown)
        {
            ReaperWorldSystem::openEchoRelayMenu(player, random);
            continue;
        }

        if (choice == 0)
        {
            if (countIllegalMaterials(player) > 0)
            {
                maybeRunInteractiveGuardInspection(player, random);
            }
            return;
        }

        if (choice == 1 && missingHp > 0 && player.getInventory().spendCopper(cheapHealCost))
        {
            const int beforeHp = player.getHp();
            const int targetHp = std::max(beforeHp + 1, player.getMaxHp() * 75 / 100);
            if (targetHp > beforeHp) player.heal(targetHp - beforeHp);
            player.advanceWorldDayUnits(1);
            player.recordCanonicalEvent("reseau_clandestin", "soins_clandestins", "Soins clandestins à bas prix", 1);
            player.grantTitle("Médecine d'arrière-cour");
            MessageScreen::show("SOIN CLANDESTIN", "world.clandestine.heal.done", {
                "Une apothicaire radiée par la Guilde recoud tes blessures dans une arrière-cour, sans poser de questions.",
                "Coût payé : " + Money::formatCopper(cheapHealCost) + ".",
                "PV : " + std::to_string(beforeHp) + " -> " + std::to_string(player.getHp()) + "/" + std::to_string(player.getMaxHp()) + "."
            }, false);
            continue;
        }

        if (choice == 2)
        {
            player.advanceWorldDayUnits(1);
            player.recordCanonicalEvent("reseau_clandestin", "rassemblements", "Rassemblement clandestin à " + cityName, 1);
            const std::string moonHint = LunarCycleSystem::shortBannerText(player);
            std::vector<std::string> lines = {
                "Dans une cave éclairée par trois lanternes voilées, quelques artisans, ex-gardes et contrebandiers échangent à voix basse.",
                "- « Les taxes de porte montent, mais les patrouilles vérifient surtout ceux qui trimballent des articles [ILLÉGAL] à découvert. »",
                "- « Avec un Masque de Voile ou des réflexes de Voleur/Assassin, tu peux te faire passer pour un autre aventurier en ville. »"
            };
            if (!moonHint.empty())
            {
                lines.push_back("- « Garde l'œil sur le ciel : " + moonHint + ". »");
            }
            MessageScreen::show("RASSEMBLEMENT CLANDESTIN", "world.clandestine.gathering.done", lines, false);
            continue;
        }

        if (choice == 3)
        {
            struct Offer { const char* id; const char* name; int price; const char* hint; };
            static const Offer offers[] = {
                {"illegal_identity_mask", "Masque de Voile d'Identité [ILLÉGAL]", 240, "Permet de créer et porter une double identité publique."},
                {"illegal_forged_pass", "Faux laissez-passer municipal [ILLÉGAL]", 130, "Réduit le risque de fouille aux portes (amende majorée si repéré)."},
                {"illegal_venom_vial", "Fiole de venin prohibé [ILLÉGAL]", 95, "Composant interdit recherché dans les milieux sombres."},
                {"illegal_smoke_powder", "Poudre fumigène illicite [ILLÉGAL]", 75, "Mélange aveuglant interdit dans l'enceinte des cités."}
            };

            MenuScreen shopScreen("COMPTOIR DE CONTREBANDE [ILLÉGAL]", "world.clandestine.shop.menu");
            shopScreen.addLine("Bourse : " + player.getInventory().getWalletLine());
            shopScreen.addLine("Attention : chaque article porte la marque [ILLÉGAL] et peut être confisqué lors d'une fouille de garde !");
            shopScreen.addBackOption("Retour", "world.clandestine.shop.back");
            for (int i = 0; i < 4; ++i)
            {
                shopScreen.addOption(
                    i + 1,
                    std::string(offers[i].name) + " — " + Money::formatCopper(offers[i].price),
                    offers[i].hint,
                    player.getInventory().getTotalCopper() >= offers[i].price,
                    "world.clandestine.shop.buy." + std::to_string(i + 1)
                );
            }
            const int pick = TerminalInterface::askMenuChoiceFromOptions(shopScreen, "Choix invalide.");
            Console::clear();
            if (pick >= 1 && pick <= 4)
            {
                const Offer& o = offers[pick - 1];
                if (player.getInventory().spendCopper(o.price))
                {
                    player.getInventory().addMaterial(createContrabandItemById(o.id));
                    MessageScreen::show("ARTICLE ILLÉGAL ACQUIS", "world.clandestine.shop.bought", {
                        "Tu glisses discrètement : " + std::string(o.name) + ".",
                        "Prix payé : " + Money::formatCopper(o.price) + ".",
                        "Rappel : surveille les fouilles de gardes tant que cet objet est dans ton sac."
                    }, false);
                }
            }
            continue;
        }

        if (choice == 4)
        {
            MenuScreen dScreen("DOUBLE IDENTITÉ & MASQUE", "world.clandestine.disguise.menu");
            dScreen.addLine("Nom réel : " + player.getName());
            dScreen.addLine("Identité publique affichée : " + activePublicIdentityName(player));
            dScreen.addLine("Statut : " + std::string(isDisguiseActive(player)
                ? ("ACTIVE (couverture " + std::to_string(disguiseCoverIntegrity(player)) + "%)")
                : "Inactive"));
            dScreen.addBackOption("Retour", "world.clandestine.disguise.back");
            dScreen.addOption(
                1,
                "Activer / changer mon nom d'emprunt",
                (hasDisguiseMask(player) || isStealthArchetypeClass(player))
                    ? "Choisir un alias public distinct de ton vrai nom."
                    : "Requiert un Masque de Voile d'Identité [ILLÉGAL] ou une classe furtive (Voleur/Assassin).",
                hasDisguiseMask(player) || isStealthArchetypeClass(player),
                "world.clandestine.disguise.set"
            );
            dScreen.addOption(
                2,
                "Retirer le masque (revenir à ma vraie identité)",
                "Reprendre ton nom réel en public.",
                isDisguiseActive(player),
                "world.clandestine.disguise.off"
            );
            const int dPick = TerminalInterface::askMenuChoiceFromOptions(dScreen, "Choix invalide.");
            Console::clear();
            if (dPick == 1)
            {
                MenuScreen input("CHOISIR UN ALIAS PUBLIC", "world.clandestine.disguise.input");
                input.addLine("Entre le nom d'emprunt sous lequel tu veux apparaître en public (ex. Momon, Corbeau Gris...) :");
                input.addLine("Laisse vide ou tape 0 pour annuler.");
                input.setTextInput("Nom d'emprunt", "Saisie libre", true, 0, 32);
                TerminalInterface::renderMenuScreen(input);
                std::string alias;
                Console::readLine(alias, true);
                Console::clear();
                const std::string clean = trimClean(alias);
                if (!clean.empty() && clean != "0")
                {
                    std::vector<std::string> lines;
                    const bool ok = activateDoubleIdentity(player, clean, lines);
                    MessageScreen::show(ok ? "DOUBLE IDENTITÉ ACTIVE" : "IMPOSSIBLE", "world.clandestine.disguise.result", lines, false);
                }
            }
            else if (dPick == 2 && isDisguiseActive(player))
            {
                deactivateDoubleIdentity(player);
                MessageScreen::show("MASQUE RETIRÉ", "world.clandestine.disguise.removed", {
                    "Tu retires ton masque et reprends ton vrai nom : " + player.getName() + "."
                }, false);
            }
        }
    }
}
