// EN: ShopReservationSystem.hpp allows trusted/regular shoppers to put an item on hold with a 30% deposit (+10% holding fee), +4 grace days after the planned date, and in-person 25% deposit refund (vendor next visit or Guild relay after +7 days).
// FR: ShopReservationSystem.hpp permet aux clients habitués ou bien vus de réserver un article (acompte 30 %, surcoût +10 %, +4j de grâce après la date prévue, puis revente et remise en main propre de 25 % de l'avance à la prochaine visite ou via la Guilde après +7j).

#ifndef INCLUDE_ECONOMY_SHOP_SHOPRESERVATIONSYSTEM_HPP
#define INCLUDE_ECONOMY_SHOP_SHOPRESERVATIONSYSTEM_HPP

#include "economy/shop/ShopItem.hpp"
#include "economy/shop/ShopType.hpp"

#include <string>
#include <vector>

class Player;

struct ShopReservationEntry
{
    std::string reservationKey;
    std::string itemId;
    std::string itemName;
    ShopItemCategory category = ShopItemCategory::Weapon;
    ShopType shopType = ShopType::Unknown;
    std::string cityId;
    int totalReservedPrice = 0; // Base price +10% holding fee
    int depositPaid = 0;        // 30% paid upfront
    int remainingBalance = 0;   // 70% due on pickup
    int expiresAtDay = 0;       // Planned hold end date
    int forfeitAtDay = 0;       // expiresAtDay + 4 grace days (sold to another client afterwards)
    bool inGracePeriod = false; // True when past expiresAtDay but still within the +4 grace days
};

class ShopReservationSystem
{
public:
    static constexpr int MinPurchasesForTrust = 3;
    static constexpr int HoldingFeePercent = 10;
    static constexpr int DepositPercent = 30;
    static constexpr int HoldDurationDays = 7;
    static constexpr int GraceDaysAfterDue = 4;
    static constexpr int ForfeitRefundPercent = 25;
    static constexpr int GuildRelayDelayDays = 7;
    static constexpr int MaxActiveReservations = 2;

    static bool canPlayerReserve(const Player& player, std::string& reason);
    static int computeReservedTotalPrice(int unitBuyPrice);
    static int computeDepositAmount(int reservedTotalPrice);
    static int computeForfeitRefundAmount(int depositPaid);

    static std::vector<ShopReservationEntry> activeReservations(
        const Player& player,
        const std::string& cityIdFilter = "",
        ShopType shopTypeFilter = ShopType::Unknown
    );
    static int totalActiveReservationCount(const Player& player);

    static bool reserveItem(
        Player& player,
        ShopType shopType,
        const ShopItem& item,
        int unitBuyPrice,
        std::vector<std::string>& outLines,
        std::string& reason
    );

    static bool claimReservation(
        Player& player,
        const std::string& reservationKey,
        std::vector<std::string>& outLines,
        std::string& reason
    );

    // Delivered IN PERSON at the vendor's counter on the player's next visit (never magically at a distance!)
    static int deliverPendingShopRefunds(
        Player& player,
        const std::string& cityId,
        ShopType shopType,
        std::vector<std::string>& outLines
    );

    // Delivered at the Guild counter if 7+ days have passed since forfeiture without visiting the vendor
    static int deliverPendingGuildRefunds(
        Player& player,
        std::vector<std::string>& outLines
    );
};

#endif
