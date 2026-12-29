// EN: GiftCodeSystem.hpp implements Ed25519-signed gift codes (single-character, account-wide opt-in, and targeted auto-delivery) and unique MJ gift items.
// FR: GiftCodeSystem.hpp implémente les codes cadeaux signés Ed25519 (personnage, compte entier à activer volontairement, et remise auto ciblée) ainsi que les objets uniques MJ.

#ifndef INCLUDE_REWARD_GIFTCODESYSTEM_HPP
#define INCLUDE_REWARD_GIFTCODESYSTEM_HPP

#include "entity/Player.hpp"

#include <string>
#include <vector>

enum class GiftScope
{
    Character,
    Account,
    AutoTargeted
};

struct GiftTargetSpec
{
    std::string account = "*";
    std::string character = "*";
};

struct TrustedGiftPublicKey
{
    std::string keyId;
    std::string publicKeyHex;
};

struct VerifiedGiftPayload
{
    bool valid = false;
    std::string rawToken;
    std::string id;
    std::string keyId;
    GiftScope scope = GiftScope::Character;
    std::string targetAccount = "*";
    std::string targetCharacter = "*";
    std::vector<GiftTargetSpec> targets;
    int maxGlobalUses = 0; // 0 = no global server cap (offline usable); >0 = requires online server counter
    std::string rewardSpec;
    std::string title;
    std::string note;
    std::string errorMessage;
};

struct GiftRedeemResult
{
    bool succeeded = false;
    bool registeredOnAccount = false;
    std::string message;
    std::vector<std::string> details;
};

class GiftCodeSystem
{
public:
    static std::string fireFlightPublicKeyHex();
    static std::vector<TrustedGiftPublicKey> fireFlightTrustedPublicKeys();
    static std::string defaultAutoGiftsFilePath();

    static VerifiedGiftPayload verifySignedCode(
        const std::string& rawCode,
        const std::string& publicKeyHex = ""
    );

    static bool isGiftAlreadyClaimedByPlayer(const Player& player, const std::string& giftId);
    static bool matchesTarget(
        const VerifiedGiftPayload& gift,
        const std::string& accountName,
        const std::string& characterName
    );

    // EN: Redeems a signed code for a player (or stores an account-wide gift and optionally applies it to the current character).
    // FR: Valide un code signé sur un personnage (ou enregistre un cadeau de compte entier et l'applique si souhaité).
    static GiftRedeemResult redeemCode(
        Player& player,
        const std::string& accountName,
        const std::string& rawCode,
        bool activateAccountGiftNow = true,
        const std::string& publicKeyHex = ""
    );

    // EN: Applies a specific already-registered account-wide signed gift token to the current character (opt-in).
    // FR: Applique volontairement sur le personnage courant un cadeau de compte entier déjà enregistré.
    static GiftRedeemResult activateAccountGiftForPlayer(
        Player& player,
        const std::string& accountName,
        const std::string& signedToken,
        const std::string& publicKeyHex = ""
    );

    // EN: Checks assets/config/mj_gifts.txt for Ed25519-signed auto-targeted gifts matching this account + character.
    // FR: Vérifie assets/config/mj_gifts.txt pour appliquer automatiquement les cadeaux signés ciblés (compte + nom).
    static std::vector<std::string> applyTargetedAutoGifts(
        Player& player,
        const std::string& accountName,
        bool showPopup = true,
        const std::string& giftsFilePath = "",
        const std::string& publicKeyHex = ""
    );

    static void openGiftMenu(Player& player, const std::string& accountName);
};

#endif
