// EN: ShopReservationSystem.cpp implements trusted-customer item holds with +4 grace days and in-person / Guild-relayed 25% deposit refunds.
// FR: ShopReservationSystem.cpp implémente la réservation d'articles avec +4j de grâce et remise en main propre (ou relais Guilde après +7j) de 25 % de l'avance.

#include "economy/shop/ShopReservationSystem.hpp"

#include "economy/Money.hpp"
#include "economy/shop/ShopTransactionSystem.hpp"
#include "entity/Player.hpp"
#include "world/LocalReputationSystem.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
    std::string extractField(const std::string& label, const std::string& field, const std::string& fallback = "")
    {
        const std::string token = field + "=";
        const std::size_t pos = label.find(token);
        if (pos == std::string::npos) return fallback;
        const std::size_t start = pos + token.size();
        const std::size_t end = label.find(" | ", start);
        if (end == std::string::npos) return label.substr(start);
        return label.substr(start, end - start);
    }

    int extractInt(const std::string& label, const std::string& field, int fallback = 0)
    {
        const std::string raw = extractField(label, field, "");
        if (raw.empty()) return fallback;
        try { return std::stoi(raw); } catch (...) { return fallback; }
    }

    std::string sanitizeSafeText(std::string value)
    {
        for (char& c : value)
        {
            if (c == '|' || c == '\n' || c == '\r') c = '-';
        }
        return value;
    }
}

bool ShopReservationSystem::canPlayerReserve(const Player& player, std::string& reason)
{
    const int totalPurchases = player.getCanonicalJournalCategoryTotal("achats_boutique");
    const int npcServices = player.getCanonicalJournalCategoryTotal("pnj_servis");
    const std::string cityId = player.getCurrentCityId().empty() ? "valebrume" : player.getCurrentCityId();
    const int localRepScore = LocalReputationSystem::score(player, cityId);

    if (totalPurchases >= MinPurchasesForTrust || npcServices >= MinPurchasesForTrust || localRepScore >= 2)
    {
        reason = "Client connu et apprécié : réservation autorisée.";
        return true;
    }

    reason = "Le marchand ne met pas encore d'articles de côté pour un visage de passage ("
        + std::to_string(totalPurchases) + "/" + std::to_string(MinPurchasesForTrust)
        + " achats en boutique, ou bonne réputation locale requise).";
    return false;
}

int ShopReservationSystem::computeReservedTotalPrice(int unitBuyPrice)
{
    const int safe = std::max(5, unitBuyPrice);
    return std::max(safe + 1, (safe * (100 + HoldingFeePercent) + 50) / 100);
}

int ShopReservationSystem::computeDepositAmount(int reservedTotalPrice)
{
    return std::max(5, (std::max(5, reservedTotalPrice) * DepositPercent + 50) / 100);
}

int ShopReservationSystem::computeForfeitRefundAmount(int depositPaid)
{
    return std::max(1, (std::max(1, depositPaid) * ForfeitRefundPercent + 50) / 100);
}

std::vector<ShopReservationEntry> ShopReservationSystem::activeReservations(
    const Player& player,
    const std::string& cityIdFilter,
    ShopType shopTypeFilter
)
{
    std::vector<ShopReservationEntry> out;
    const int today = std::max(0, player.getWorldDaysElapsed());

    for (const PlayerJournalRecord& rec : player.getCanonicalJournalRecords())
    {
        if (rec.category != "reservations_boutique" || rec.count <= 0) continue;
        if (extractField(rec.label, "state", "") != "active") continue;

        const int expires = extractInt(rec.label, "expires", -1);
        const int forfeit = extractInt(rec.label, "forfeit", expires >= 0 ? (expires + GraceDaysAfterDue) : -1);
        // Once past expires + 4 grace days, the vendor sold the item to another client!
        if (forfeit >= 0 && today > forfeit) continue;

        ShopReservationEntry entry;
        entry.reservationKey = rec.key;
        entry.itemId = extractField(rec.label, "item_id", "");
        entry.itemName = extractField(rec.label, "item_name", "Article réservé");
        entry.category = static_cast<ShopItemCategory>(extractInt(rec.label, "cat", static_cast<int>(ShopItemCategory::Weapon)));
        entry.shopType = static_cast<ShopType>(extractInt(rec.label, "shop", static_cast<int>(ShopType::Unknown)));
        entry.cityId = extractField(rec.label, "city", "valebrume");
        entry.totalReservedPrice = extractInt(rec.label, "total", 0);
        entry.depositPaid = extractInt(rec.label, "deposit", 0);
        entry.remainingBalance = std::max(0, entry.totalReservedPrice - entry.depositPaid);
        entry.expiresAtDay = expires;
        entry.forfeitAtDay = forfeit;
        entry.inGracePeriod = (expires >= 0 && today > expires && today <= forfeit);

        if (!cityIdFilter.empty() && entry.cityId != cityIdFilter) continue;
        if (shopTypeFilter != ShopType::Unknown && entry.shopType != shopTypeFilter) continue;
        if (entry.itemId.empty()) continue;

        out.push_back(std::move(entry));
    }

    return out;
}

int ShopReservationSystem::totalActiveReservationCount(const Player& player)
{
    return static_cast<int>(activeReservations(player).size());
}

bool ShopReservationSystem::reserveItem(
    Player& player,
    ShopType shopType,
    const ShopItem& item,
    int unitBuyPrice,
    std::vector<std::string>& outLines,
    std::string& reason
)
{
    std::string trustReason;
    if (!canPlayerReserve(player, trustReason))
    {
        reason = trustReason;
        return false;
    }

    if (!ShopTransactionSystem::canBeBoughtNow(item) || item.isSoldOut())
    {
        reason = "Cet article ne peut pas être mis de côté pour le moment.";
        return false;
    }

    if (totalActiveReservationCount(player) >= MaxActiveReservations)
    {
        reason = "Tu as déjà " + std::to_string(MaxActiveReservations)
            + " réservations actives. Retire ou laisse expirer une mise de côté avant d'en ouvrir une autre.";
        return false;
    }

    const int totalReserved = computeReservedTotalPrice(unitBuyPrice);
    const int deposit = computeDepositAmount(totalReserved);
    const int balance = std::max(0, totalReserved - deposit);

    if (!player.getInventory().spendEconomyUnits(deposit))
    {
        reason = "Fonds insuffisants pour l'acompte de réservation (" + Money::formatEconomyUnits(deposit) + " requis).";
        return false;
    }

    const int today = std::max(0, player.getWorldDaysElapsed());
    const int expiresAt = today + HoldDurationDays;
    const int forfeitAt = expiresAt + GraceDaysAfterDue;
    const std::string cityId = player.getCurrentCityId().empty() ? "valebrume" : player.getCurrentCityId();
    const int seq = player.getCanonicalJournalCategoryTotal("reservations_boutique_seq") + 1;
    player.recordCanonicalEvent("reservations_boutique_seq", "seq", "Compteur de réservations", 1);

    const std::string key = "res_" + cityId + "_" + std::to_string(seq);
    const std::string payload =
        "state=active"
        " | item_id=" + sanitizeSafeText(item.getId())
        + " | item_name=" + sanitizeSafeText(item.getName())
        + " | cat=" + std::to_string(static_cast<int>(item.getCategory()))
        + " | shop=" + std::to_string(static_cast<int>(shopType))
        + " | city=" + sanitizeSafeText(cityId)
        + " | total=" + std::to_string(totalReserved)
        + " | deposit=" + std::to_string(deposit)
        + " | expires=" + std::to_string(expiresAt)
        + " | forfeit=" + std::to_string(forfeitAt);

    player.recordCanonicalEvent("reservations_boutique", key, payload, 1);
    player.recordCanonicalEvent("reservations_boutique_prises", key, item.getName(), 1);

    outLines.push_back("Article mis de côté rien que pour toi : " + item.getName() + ".");
    outLines.push_back("Tarif réservé (+10 % de garde) : " + Money::formatEconomyUnits(totalReserved) + ".");
    outLines.push_back("Acompte versé (30 %) : " + Money::formatEconomyUnits(deposit) + " | Solde au retrait : " + Money::formatEconomyUnits(balance) + ".");
    outLines.push_back("Date prévue : jusqu'au jour " + std::to_string(expiresAt + 1) + " (avec 4 jours de tolérance avant revente à un autre client).");
    outLines.push_back("Au-delà des 4 jours de retard, l'article est remis en vente et seuls 25 % de ton avance te seront rendus en main propre (ou via la Guilde 7 jours plus tard).");
    reason = "Article réservé avec succès !";
    return true;
}

bool ShopReservationSystem::claimReservation(
    Player& player,
    const std::string& reservationKey,
    std::vector<std::string>& outLines,
    std::string& reason
)
{
    const std::vector<ShopReservationEntry> all = activeReservations(player);
    const ShopReservationEntry* target = nullptr;
    for (const ShopReservationEntry& entry : all)
    {
        if (entry.reservationKey == reservationKey)
        {
            target = &entry;
            break;
        }
    }

    if (target == nullptr)
    {
        reason = "Cette réservation a expiré au-delà des 4 jours de grâce : l'article a déjà été revendu à un autre client.";
        return false;
    }

    const std::string currentCity = player.getCurrentCityId().empty() ? "valebrume" : player.getCurrentCityId();
    if (target->cityId != currentCity)
    {
        reason = "Cet article t'attend en arrière-boutique dans sa ville d'origine (" + target->cityId + ").";
        return false;
    }

    ShopItem synthetic(
        target->itemId,
        target->itemName,
        "Article réservé au comptoir.",
        target->category,
        target->remainingBalance,
        std::max(1, target->totalReservedPrice / 3),
        1
    );

    if (!ShopTransactionSystem::buyItem(player, synthetic, target->remainingBalance))
    {
        reason = "Impossible de finaliser le retrait (fonds insuffisants pour le solde de "
            + Money::formatEconomyUnits(target->remainingBalance) + " ?).";
        return false;
    }

    player.recordCanonicalEvent(
        "reservations_boutique",
        target->reservationKey,
        "state=claimed | item_id=" + sanitizeSafeText(target->itemId) + " | item_name=" + sanitizeSafeText(target->itemName),
        1
    );

    outLines.push_back("Retrait effectué : " + target->itemName + " !");
    outLines.push_back("Solde réglé : " + Money::formatEconomyUnits(target->remainingBalance) + " (acompte déjà versé : " + Money::formatEconomyUnits(target->depositPaid) + ").");
    if (target->inGracePeriod)
    {
        outLines.push_back("Le marchand sourit : « Tu arrives juste pendant les 4 jours de tolérance — j'allais bientôt le remettre en vitrine ! »");
    }
    else
    {
        outLines.push_back("Le marchand te sourit : « Je l'avais gardé bien au chaud comme promis ! »");
    }
    reason = "Article réservé récupéré !";
    return true;
}

int ShopReservationSystem::deliverPendingShopRefunds(
    Player& player,
    const std::string& cityId,
    ShopType shopType,
    std::vector<std::string>& outLines
)
{
    const int today = std::max(0, player.getWorldDaysElapsed());
    const std::string effectiveCity = cityId.empty() ? "valebrume" : cityId;

    struct PendingRefund
    {
        std::string key;
        std::string itemId;
        std::string itemName;
        int deposit = 0;
        int refund = 0;
    };
    std::vector<PendingRefund> due;

    for (const PlayerJournalRecord& rec : player.getCanonicalJournalRecords())
    {
        if (rec.category != "reservations_boutique" || rec.count <= 0) continue;
        if (extractField(rec.label, "state", "") != "active") continue;

        const std::string recCity = extractField(rec.label, "city", "valebrume");
        const ShopType recShop = static_cast<ShopType>(extractInt(rec.label, "shop", static_cast<int>(ShopType::Unknown)));
        if (recCity != effectiveCity || recShop != shopType) continue;

        const int expires = extractInt(rec.label, "expires", -1);
        const int forfeit = extractInt(rec.label, "forfeit", expires >= 0 ? (expires + GraceDaysAfterDue) : -1);
        if (forfeit < 0 || today <= forfeit) continue;

        const int deposit = extractInt(rec.label, "deposit", 0);
        due.push_back({
            rec.key,
            extractField(rec.label, "item_id", ""),
            extractField(rec.label, "item_name", "Article réservé"),
            deposit,
            computeForfeitRefundAmount(deposit)
        });
    }

    int totalRefunded = 0;
    for (const PendingRefund& r : due)
    {
        player.getInventory().earnEconomyUnits(r.refund);
        player.refreshCurrencyTitles();
        player.recordCanonicalEvent(
            "reservations_boutique",
            r.key,
            "state=refunded_vendor | item_id=" + sanitizeSafeText(r.itemId) + " | item_name=" + sanitizeSafeText(r.itemName) + " | refund=" + std::to_string(r.refund),
            1
        );
        player.recordCanonicalEvent("reservations_boutique_expirees", r.key, r.itemName, 1);
        totalRefunded += r.refund;
        outLines.push_back("Le marchand te reconnaît et sort une petite bourse de sous le comptoir :");
        outLines.push_back("« Pour ta réservation de " + r.itemName + " : 4 jours après la date prévue, un autre client me l'a prise. Tiens, voilà les 25 % de ton avance (" + Money::formatEconomyUnits(r.refund) + "). »");
    }

    return totalRefunded;
}

int ShopReservationSystem::deliverPendingGuildRefunds(
    Player& player,
    std::vector<std::string>& outLines
)
{
    const int today = std::max(0, player.getWorldDaysElapsed());

    struct PendingGuildRefund
    {
        std::string key;
        std::string itemId;
        std::string itemName;
        std::string cityId;
        int refund = 0;
    };
    std::vector<PendingGuildRefund> due;

    for (const PlayerJournalRecord& rec : player.getCanonicalJournalRecords())
    {
        if (rec.category != "reservations_boutique" || rec.count <= 0) continue;
        if (extractField(rec.label, "state", "") != "active") continue;

        const int expires = extractInt(rec.label, "expires", -1);
        const int forfeit = extractInt(rec.label, "forfeit", expires >= 0 ? (expires + GraceDaysAfterDue) : -1);
        // Guild only takes over 7+ days AFTER the vendor resold the overdue item!
        if (forfeit < 0 || today < forfeit + GuildRelayDelayDays) continue;

        const int deposit = extractInt(rec.label, "deposit", 0);
        due.push_back({
            rec.key,
            extractField(rec.label, "item_id", ""),
            extractField(rec.label, "item_name", "Article réservé"),
            extractField(rec.label, "city", "valebrume"),
            computeForfeitRefundAmount(deposit)
        });
    }

    int totalRefunded = 0;
    for (const PendingGuildRefund& r : due)
    {
        player.getInventory().earnEconomyUnits(r.refund);
        player.refreshCurrencyTitles();
        player.recordCanonicalEvent(
            "reservations_boutique",
            r.key,
            "state=refunded_guild | item_id=" + sanitizeSafeText(r.itemId) + " | item_name=" + sanitizeSafeText(r.itemName) + " | refund=" + std::to_string(r.refund),
            1
        );
        player.recordCanonicalEvent("reservations_boutique_expirees", r.key, r.itemName, 1);
        totalRefunded += r.refund;
        outLines.push_back("Relais de la Guilde : après plus de 7 jours sans revoir le marchand (" + r.cityId + "), celui-ci a transmis ton reliquat au comptoir.");
        outLines.push_back("Article revendu à un autre client : " + r.itemName + " -> 25 % de ton avance remis en main propre : " + Money::formatEconomyUnits(r.refund) + ".");
    }

    return totalRefunded;
}
