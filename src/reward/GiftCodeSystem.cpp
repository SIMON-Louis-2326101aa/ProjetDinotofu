// EN: GiftCodeSystem.cpp implements Ed25519-signed gift codes, opt-in account-wide rewards, targeted auto-delivery, and unique MJ gift items (including Bonnet d'ane).
// FR: GiftCodeSystem.cpp implémente les codes cadeaux signés Ed25519, les récompenses de compte opt-in, la remise auto ciblée et les objets uniques MJ (dont le Bonnet d'âne).

#include "reward/GiftCodeSystem.hpp"

#include "core/Console.hpp"
#include "economy/Money.hpp"
#include "interface/TerminalInterface.hpp"
#include "interface/menu/common/MessageScreen.hpp"
#include "interface/model/MenuScreen.hpp"
#include "item/consumable/ConsumableCatalog.hpp"
#include "item/material/Material.hpp"
#include "save/SaveManager.hpp"
#include "security/Ed25519Verifier.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

namespace
{
    // FireFlight's trusted Ed25519 public keyring (private keys stay strictly local off-Git).
    // Adding a new key (k2, k3...) keeps ALL older k1 codes valid forever unless explicitly removed.
    const std::vector<TrustedGiftPublicKey>& trustedKeyring()
    {
        static const std::vector<TrustedGiftPublicKey> keys = {
            {"k1", "1c599988f9d15023897dd9e4be41814c12fae401a08f4c9a6700a556490b7106"}
        };
        return keys;
    }

    std::string trimCopy(const std::string& text)
    {
        std::size_t start = 0;
        while (start < text.size() && std::isspace(static_cast<unsigned char>(text[start]))) ++start;
        std::size_t end = text.size();
        while (end > start && std::isspace(static_cast<unsigned char>(text[end - 1]))) --end;
        return text.substr(start, end - start);
    }

    std::string lowerAscii(std::string text)
    {
        std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        return text;
    }

    std::string rewardDescriptionText(const std::string& rewardSpec)
    {
        if (rewardSpec.rfind("copper:", 0) == 0)
        {
            const long long amount = std::stoll(rewardSpec.substr(7));
            return Money::formatCopper(static_cast<int>(std::max(0LL, amount)));
        }
        if (rewardSpec == "item:bonnet_dane")
        {
            return "Objet unique MJ : Bonnet d'âne";
        }
        if (rewardSpec.rfind("unique:", 0) == 0)
        {
            const std::string rest = rewardSpec.substr(7);
            const std::size_t sep = rest.find(':');
            if (sep != std::string::npos && sep + 1 < rest.size())
            {
                return "Objet unique MJ : " + rest.substr(sep + 1);
            }
            return "Objet unique MJ : " + rest;
        }
        if (rewardSpec.rfind("potion:heal:", 0) == 0)
        {
            return "Potion de soin x" + rewardSpec.substr(12);
        }
        return rewardSpec;
    }

    bool grantRewardToPlayer(Player& player, const VerifiedGiftPayload& gift, std::vector<std::string>& outLines)
    {
        const std::string& spec = gift.rewardSpec;
        if (spec.rfind("copper:", 0) == 0)
        {
            long long amount = 0;
            try
            {
                amount = std::stoll(spec.substr(7));
            }
            catch (...)
            {
                return false;
            }
            if (amount <= 0) return false;
            player.getInventory().earnCopper(amount);
            outLines.push_back("Bourse créditée : +" + Money::formatCopper(static_cast<int>(amount)) + ".");
            return true;
        }

        if (spec == "item:bonnet_dane")
        {
            const Material dunceCap(
                "mj_unique_bonnet_dane",
                "Bonnet d'âne",
                "Objet unique exclusif décerné par le MJ (introuvable en boutique ou en butin). "
                "Porté en marque d'honneur inversée après des chutes trop rapides : offre symboliquement +1 CA contre la honte en RP.",
                "Objet unique — Cadeau MJ",
                0,
                1
            );
            player.getInventory().addMaterial(dunceCap);
            outLines.push_back("Objet unique reçu : Bonnet d'âne (non vendable, exclusif cadeau MJ).");
            return true;
        }

        if (spec.rfind("unique:", 0) == 0)
        {
            const std::string rest = spec.substr(7);
            const std::size_t sep = rest.find(':');
            const std::string itemId = (sep == std::string::npos) ? rest : rest.substr(0, sep);
            const std::string itemName = (sep == std::string::npos || sep + 1 >= rest.size()) ? itemId : rest.substr(sep + 1);
            if (itemId.empty()) return false;

            const Material uniqueGift(
                "mj_unique_" + itemId,
                itemName,
                gift.note.empty()
                    ? "Objet unique exclusif obtenu via un code cadeau officiel."
                    : gift.note,
                "Objet unique — Cadeau MJ",
                0,
                1
            );
            player.getInventory().addMaterial(uniqueGift);
            outLines.push_back("Objet unique reçu : " + itemName + " (non vendable, exclusif cadeau MJ).");
            return true;
        }

        if (spec.rfind("potion:heal:", 0) == 0)
        {
            int count = 0;
            try
            {
                count = std::stoi(spec.substr(12));
            }
            catch (...)
            {
                return false;
            }
            if (count <= 0 || count > 20) return false;
            for (int i = 0; i < count; ++i)
            {
                player.getInventory().addConsumable(ConsumableCatalog::createBasicHealingPotion());
            }
            outLines.push_back("Consommables reçus : Potion de soin x" + std::to_string(count) + ".");
            return true;
        }

        return false;
    }
}

std::string GiftCodeSystem::fireFlightPublicKeyHex()
{
    return trustedKeyring().front().publicKeyHex;
}

std::vector<TrustedGiftPublicKey> GiftCodeSystem::fireFlightTrustedPublicKeys()
{
    return trustedKeyring();
}

std::string GiftCodeSystem::defaultAutoGiftsFilePath()
{
    return "assets/config/mj_gifts.txt";
}

VerifiedGiftPayload GiftCodeSystem::verifySignedCode(
    const std::string& rawCode,
    const std::string& publicKeyHex
)
{
    VerifiedGiftPayload result;
    const std::string trimmed = trimCopy(rawCode);
    result.rawToken = trimmed;

    if (trimmed.rfind("DINO-", 0) != 0)
    {
        result.errorMessage = "Format invalide : un code cadeau signé commence par DINO-.";
        return result;
    }

    const std::string body = trimmed.substr(5);
    const std::size_t dotPos = body.find('.');
    if (dotPos == std::string::npos || dotPos == 0 || dotPos + 1 >= body.size())
    {
        result.errorMessage = "Format invalide : séparateur de signature manquant.";
        return result;
    }

    const std::string payloadB64 = body.substr(0, dotPos);
    const std::string sigB64 = body.substr(dotPos + 1);

    std::vector<std::uint8_t> payloadBytes;
    std::vector<std::uint8_t> sigBytes;
    if (!SecurityCrypto::base64UrlDecode(payloadB64, payloadBytes)
        || !SecurityCrypto::base64UrlDecode(sigB64, sigBytes)
        || sigBytes.size() != 64)
    {
        result.errorMessage = "Signature illisible ou tronquée.";
        return result;
    }

    const std::string payloadStr(payloadBytes.begin(), payloadBytes.end());

    // Build candidate public keys (either explicit caller override(s) separated by ',', or FireFlight's full keyring)
    std::vector<TrustedGiftPublicKey> candidates;
    if (!publicKeyHex.empty())
    {
        std::stringstream kss(publicKeyHex);
        std::string item;
        int idx = 1;
        while (std::getline(kss, item, ','))
        {
            const std::string clean = trimCopy(item);
            if (!clean.empty())
            {
                candidates.push_back({"override_" + std::to_string(idx++), clean});
            }
        }
    }
    else
    {
        candidates = fireFlightTrustedPublicKeys();
    }

    std::string matchedKeyId;
    bool sigValid = false;
    for (const TrustedGiftPublicKey& candidate : candidates)
    {
        if (SecurityCrypto::verifyEd25519HexKey(candidate.publicKeyHex, payloadStr, sigBytes))
        {
            sigValid = true;
            matchedKeyId = candidate.keyId;
            break;
        }
    }
    if (!sigValid)
    {
        result.errorMessage = "Signature Ed25519 invalide : ce code n'est pas officiel ou a été modifié.";
        return result;
    }
    result.keyId = matchedKeyId;

    // Parse canonical key=value;key=value payload
    std::stringstream ss(payloadStr);
    std::string field;
    while (std::getline(ss, field, ';'))
    {
        const std::size_t eq = field.find('=');
        if (eq == std::string::npos) continue;
        const std::string k = trimCopy(field.substr(0, eq));
        const std::string v = trimCopy(field.substr(eq + 1));
        if (k == "id") result.id = v;
        else if (k == "kid" && !v.empty()) result.keyId = v;
        else if (k == "scope")
        {
            const std::string low = lowerAscii(v);
            if (low == "account") result.scope = GiftScope::Account;
            else if (low == "auto") result.scope = GiftScope::AutoTargeted;
            else result.scope = GiftScope::Character;
        }
        else if (k == "target")
        {
            result.targets.clear();
            std::stringstream tss(v);
            std::string entry;
            while (std::getline(tss, entry, ','))
            {
                const std::string cleanEntry = trimCopy(entry);
                if (cleanEntry.empty()) continue;
                GiftTargetSpec spec;
                const std::size_t slash = cleanEntry.find('/');
                if (slash == std::string::npos)
                {
                    spec.account = cleanEntry.empty() ? "*" : cleanEntry;
                    spec.character = "*";
                }
                else
                {
                    spec.account = trimCopy(cleanEntry.substr(0, slash));
                    spec.character = trimCopy(cleanEntry.substr(slash + 1));
                    if (spec.account.empty()) spec.account = "*";
                    if (spec.character.empty()) spec.character = "*";
                }
                result.targets.push_back(spec);
            }
            if (!result.targets.empty())
            {
                result.targetAccount = result.targets.front().account;
                result.targetCharacter = result.targets.front().character;
            }
        }
        else if (k == "max_global")
        {
            try
            {
                result.maxGlobalUses = std::max(0, std::stoi(v));
            }
            catch (...)
            {
                result.maxGlobalUses = 0;
            }
        }
        else if (k == "reward") result.rewardSpec = v;
        else if (k == "title") result.title = v;
        else if (k == "note") result.note = v;
    }

    if (result.targets.empty())
    {
        result.targets.push_back({result.targetAccount, result.targetCharacter});
    }

    if (result.id.empty() || result.rewardSpec.empty())
    {
        result.errorMessage = "Contenu du code cadeau incomplet (id ou récompense manquant).";
        return result;
    }
    if (result.title.empty())
    {
        result.title = "Cadeau signé (" + result.id + ")";
    }

    result.valid = true;
    return result;
}

bool GiftCodeSystem::isGiftAlreadyClaimedByPlayer(const Player& player, const std::string& giftId)
{
    return player.getCanonicalJournalRecordCount("gift_codes_claimed", giftId) > 0;
}

bool GiftCodeSystem::matchesTarget(
    const VerifiedGiftPayload& gift,
    const std::string& accountName,
    const std::string& characterName
)
{
    if (gift.targets.empty())
    {
        const bool accountOk = (gift.targetAccount == "*")
            || (lowerAscii(gift.targetAccount) == lowerAscii(accountName));
        const bool charOk = (gift.targetCharacter == "*")
            || (lowerAscii(gift.targetCharacter) == lowerAscii(characterName));
        return accountOk && charOk;
    }

    for (const GiftTargetSpec& spec : gift.targets)
    {
        const bool accountOk = (spec.account == "*")
            || (lowerAscii(spec.account) == lowerAscii(accountName));
        const bool charOk = (spec.character == "*")
            || (lowerAscii(spec.character) == lowerAscii(characterName));
        if (accountOk && charOk) return true;
    }
    return false;
}

GiftRedeemResult GiftCodeSystem::redeemCode(
    Player& player,
    const std::string& accountName,
    const std::string& rawCode,
    bool activateAccountGiftNow,
    const std::string& publicKeyHex
)
{
    GiftRedeemResult res;
    const VerifiedGiftPayload gift = verifySignedCode(rawCode, publicKeyHex);
    if (!gift.valid)
    {
        res.message = gift.errorMessage;
        return res;
    }

    if (gift.maxGlobalUses > 0)
    {
        res.message = "Ce code à places limitées (max " + std::to_string(gift.maxGlobalUses)
            + " utilisation(s) globale(s)) nécessite la vérification serveur du futur mode en ligne.";
        return res;
    }

    if (!matchesTarget(gift, accountName, player.getName()))
    {
        res.message = "Ce code cadeau est réservé à un autre compte ou personnage.";
        return res;
    }

    if (player.isTournamentCharacter() && gift.scope != GiftScope::AutoTargeted)
    {
        res.message = "Les codes cadeaux sont désactivés sur un personnage Tournoi pour garantir l'équité.";
        return res;
    }

    if (gift.scope == GiftScope::Account)
    {
        SaveManager::addAccountGiftToken(accountName, gift.rawToken);
        res.registeredOnAccount = true;
        if (!activateAccountGiftNow)
        {
            res.succeeded = true;
            res.message = "Cadeau enregistré sur le compte " + accountName + " (activable au choix sur chaque personnage).";
            res.details.push_back("Cadeau : " + gift.title);
            res.details.push_back("Contenu : " + rewardDescriptionText(gift.rewardSpec));
            return res;
        }
        return activateAccountGiftForPlayer(player, accountName, gift.rawToken, publicKeyHex);
    }

    if (isGiftAlreadyClaimedByPlayer(player, gift.id))
    {
        res.message = "Ce personnage a déjà reçu ce cadeau (" + gift.title + ").";
        return res;
    }

    std::vector<std::string> grantLines;
    if (!grantRewardToPlayer(player, gift, grantLines))
    {
        res.message = "Récompense non reconnue dans cette version du jeu.";
        return res;
    }

    player.recordCanonicalEvent("gift_codes_claimed", gift.id, gift.title, 1);
    res.succeeded = true;
    res.message = "Cadeau validé : " + gift.title + ".";
    res.details = grantLines;
    if (!gift.note.empty())
    {
        res.details.push_back("Message du MJ : " + gift.note);
    }
    return res;
}

GiftRedeemResult GiftCodeSystem::activateAccountGiftForPlayer(
    Player& player,
    const std::string& accountName,
    const std::string& signedToken,
    const std::string& publicKeyHex
)
{
    GiftRedeemResult res;
    const VerifiedGiftPayload gift = verifySignedCode(signedToken, publicKeyHex);
    if (!gift.valid || gift.scope != GiftScope::Account)
    {
        res.message = "Signature invalide sur ce cadeau de compte.";
        return res;
    }
    if (gift.maxGlobalUses > 0)
    {
        res.message = "Ce code à places limitées (max " + std::to_string(gift.maxGlobalUses)
            + " utilisation(s) globale(s)) nécessite la vérification serveur du futur mode en ligne.";
        return res;
    }
    if (player.isTournamentCharacter())
    {
        res.message = "Impossible d'activer un cadeau de compte sur un personnage Tournoi.";
        return res;
    }
    if (!matchesTarget(gift, accountName, player.getName()))
    {
        res.message = "Ce cadeau de compte n'est pas valide pour ce compte.";
        return res;
    }
    if (isGiftAlreadyClaimedByPlayer(player, gift.id))
    {
        res.message = "Ce personnage a déjà activé le cadeau « " + gift.title + " ».";
        return res;
    }

    std::vector<std::string> grantLines;
    if (!grantRewardToPlayer(player, gift, grantLines))
    {
        res.message = "Récompense non prise en charge.";
        return res;
    }

    player.recordCanonicalEvent("gift_codes_claimed", gift.id, gift.title, 1);
    res.succeeded = true;
    res.registeredOnAccount = true;
    res.message = "Cadeau de compte activé sur " + player.getName() + " : " + gift.title + ".";
    res.details = grantLines;
    if (!gift.note.empty())
    {
        res.details.push_back("Message du MJ : " + gift.note);
    }
    return res;
}

std::vector<std::string> GiftCodeSystem::applyTargetedAutoGifts(
    Player& player,
    const std::string& accountName,
    bool showPopup,
    const std::string& giftsFilePath,
    const std::string& publicKeyHex
)
{
    std::vector<std::string> deliveredTitles;
    std::vector<std::string> candidatePaths;
    if (giftsFilePath.empty())
    {
        candidatePaths.push_back(defaultAutoGiftsFilePath());
        candidatePaths.push_back("assets/config/mj_gifts.local.txt");
    }
    else
    {
        candidatePaths.push_back(giftsFilePath);
    }

    for (const std::string& path : candidatePaths)
    {
        std::ifstream in(path);
        if (!in.is_open())
        {
            continue;
        }

        std::string line;
        while (std::getline(in, line))
        {
            const std::string trimmed = trimCopy(line);
            if (trimmed.empty() || trimmed[0] == '#') continue;

            const VerifiedGiftPayload gift = verifySignedCode(trimmed, publicKeyHex);
            if (!gift.valid || gift.scope != GiftScope::AutoTargeted) continue;
            if (gift.maxGlobalUses > 0) continue;
            // Auto-targeted gifts MUST specify explicit account + character on every target entry (never wildcard spam).
            bool hasWildcard = gift.targets.empty();
            for (const GiftTargetSpec& spec : gift.targets)
            {
                if (spec.account == "*" || spec.character == "*")
                {
                    hasWildcard = true;
                    break;
                }
            }
            if (hasWildcard) continue;
            if (!matchesTarget(gift, accountName, player.getName())) continue;
            if (isGiftAlreadyClaimedByPlayer(player, gift.id)) continue;

            std::vector<std::string> grantLines;
            if (!grantRewardToPlayer(player, gift, grantLines)) continue;

            player.recordCanonicalEvent("gift_codes_claimed", gift.id, gift.title, 1);
            deliveredTitles.push_back(gift.title);

            if (showPopup)
            {
                std::vector<std::string> popupLines;
                popupLines.push_back("Un envoi officiel signé vient d'être remis à " + player.getName() + " :");
                popupLines.push_back("Titre : " + gift.title);
                for (const std::string& l : grantLines) popupLines.push_back(l);
                if (!gift.note.empty())
                {
                    popupLines.push_back("");
                    popupLines.push_back("Note du MJ : « " + gift.note + " »");
                }
                MessageScreen::show("CADEAU OFFICIEL REÇU", "reward.gift.auto_received", popupLines, false);
            }
        }
    }

    return deliveredTitles;
}

void GiftCodeSystem::openGiftMenu(Player& player, const std::string& accountName)
{
    while (true)
    {
        const std::vector<std::string> accountTokens = SaveManager::getAccountGiftTokens(accountName);
        int availableAccountGifts = 0;
        for (const std::string& tok : accountTokens)
        {
            const VerifiedGiftPayload g = verifySignedCode(tok);
            if (g.valid && g.scope == GiftScope::Account && !isGiftAlreadyClaimedByPlayer(player, g.id))
            {
                ++availableAccountGifts;
            }
        }

        MenuScreen screen("CODES CADEAUX & RÉCOMPENSES MJ", "reward.gift.menu");
        screen.addSubtitle("Codes signés Ed25519 (portables hors-ligne et futurs serveurs en ligne)");
        if (player.isTournamentCharacter())
        {
            screen.addLine("Mode Tournoi actif : l'activation de codes cadeaux est désactivée pour ce personnage.");
        }
        else
        {
            screen.addLine("Les cadeaux de compte entier restent facultatifs : chaque personnage choisit s'il veut les activer.");
        }
        screen.addBackOption("Retour", "reward.gift.back");
        screen.addOption(
            1,
            "Entrer un code cadeau signé (DINO-...)",
            "Saisir un code cadeau officiel signé (personnage ou compte entier).",
            !player.isTournamentCharacter(),
            "reward.gift.enter_code"
        );
        screen.addOption(
            2,
            "Cadeaux de ce compte (" + std::to_string(availableAccountGifts) + " activable(s))",
            "Voir les cadeaux liés au compte " + accountName + " et choisir lesquels activer sur " + player.getName() + ".",
            !player.isTournamentCharacter(),
            "reward.gift.account_list"
        );
        screen.addOption(
            3,
            "Historique des cadeaux reçus sur ce personnage",
            "Consulter les cadeaux déjà activés ou remis automatiquement sur " + player.getName() + ".",
            true,
            "reward.gift.history"
        );

        const int choice = TerminalInterface::askMenuChoiceFromOptions(screen, "Choix invalide.");
        Console::clear();

        if (choice == 0) return;

        if (choice == 1 && !player.isTournamentCharacter())
        {
            MenuScreen inputScreen("ENTRER UN CODE CADEAU", "reward.gift.enter_code.input");
            inputScreen.addSubtitle("Code cadeau officiel signé (Ed25519)");
            inputScreen.addLine("Colle ou tape un code officiel commençant par DINO-.");
            inputScreen.addLine("Laisse vide ou tape 0 pour annuler.");
            inputScreen.setTextInput("Code cadeau (DINO-...)", "Saisie libre", true, 0, 512);
            TerminalInterface::renderMenuScreen(inputScreen);
            std::string entered;
            Console::readLine(entered, true);
            Console::clear();
            const std::string trimmed = trimCopy(entered);
            if (trimmed.empty() || trimmed == "0") continue;

            const VerifiedGiftPayload preview = verifySignedCode(trimmed);
            if (!preview.valid)
            {
                MessageScreen::show("CODE REFUSÉ", "reward.gift.invalid", {preview.errorMessage}, false);
                continue;
            }

            bool activateNow = true;
            if (preview.scope == GiftScope::Account)
            {
                MenuScreen optScreen("CADEAU DE COMPTE ENTIER DÉTECTÉ", "reward.gift.account_optin");
                optScreen.addLine("Cadeau : " + preview.title);
                optScreen.addLine("Contenu : " + rewardDescriptionText(preview.rewardSpec));
                if (!preview.note.empty()) optScreen.addLine("Note : " + preview.note);
                optScreen.addLine("Ce code sera enregistré sur tout le compte " + accountName + " (y compris futurs personnages).");
                optScreen.addBackOption("Annuler", "reward.gift.account_optin.cancel");
                optScreen.addOption(1, "Enregistrer sur le compte ET activer sur " + player.getName(), "Reçoit la récompense immédiatement sur ce personnage.", true, "reward.gift.account_optin.now");
                optScreen.addOption(2, "Enregistrer sur le compte sans activer ici", "Garde ce personnage intact ; activable plus tard ou sur d'autres personnages.", true, "reward.gift.account_optin.later");
                const int opt = TerminalInterface::askMenuChoiceFromOptions(optScreen, "Choix invalide.");
                Console::clear();
                if (opt == 0) continue;
                activateNow = (opt == 1);
            }

            const GiftRedeemResult res = redeemCode(player, accountName, trimmed, activateNow);
            std::vector<std::string> lines = {res.message};
            lines.insert(lines.end(), res.details.begin(), res.details.end());
            MessageScreen::show(
                res.succeeded ? "CADEAU VALIDÉ" : "CADEAU NON APPLIQUÉ",
                res.succeeded ? "reward.gift.ok" : "reward.gift.failed",
                lines,
                false
            );
            continue;
        }

        if (choice == 2 && !player.isTournamentCharacter())
        {
            std::vector<VerifiedGiftPayload> validAccountGifts;
            for (const std::string& tok : accountTokens)
            {
                const VerifiedGiftPayload g = verifySignedCode(tok);
                if (g.valid && g.scope == GiftScope::Account && matchesTarget(g, accountName, player.getName()))
                {
                    validAccountGifts.push_back(g);
                }
            }

            if (validAccountGifts.empty())
            {
                MessageScreen::show(
                    "CADEAUX DU COMPTE",
                    "reward.gift.account_empty",
                    {
                        "Aucun cadeau de compte entier n'est encore enregistré sur " + accountName + ".",
                        "Entre un code cadeau de compte via l'option 1 pour le débloquer sur tous tes personnages."
                    },
                    false
                );
                continue;
            }

            MenuScreen listScreen("CADEAUX DU COMPTE — " + accountName, "reward.gift.account_choose");
            listScreen.addLine("Choisis un cadeau à activer volontairement sur " + player.getName() + " (aucun n'est forcé).");
            listScreen.addBackOption("Retour", "reward.gift.account_choose.back");
            for (std::size_t i = 0; i < validAccountGifts.size(); ++i)
            {
                const VerifiedGiftPayload& g = validAccountGifts[i];
                const bool claimed = isGiftAlreadyClaimedByPlayer(player, g.id);
                listScreen.addOption(
                    static_cast<int>(i + 1),
                    g.title + (claimed ? " [Déjà activé]" : " [Disponible]"),
                    rewardDescriptionText(g.rewardSpec) + (g.note.empty() ? "" : (" | " + g.note)),
                    !claimed,
                    "reward.gift.account_claim." + std::to_string(i + 1)
                );
            }
            const int pick = TerminalInterface::askMenuChoiceFromOptions(listScreen, "Choix invalide.");
            Console::clear();
            if (pick >= 1 && pick <= static_cast<int>(validAccountGifts.size()))
            {
                const GiftRedeemResult res = activateAccountGiftForPlayer(
                    player,
                    accountName,
                    validAccountGifts[static_cast<std::size_t>(pick - 1)].rawToken
                );
                std::vector<std::string> lines = {res.message};
                lines.insert(lines.end(), res.details.begin(), res.details.end());
                MessageScreen::show(
                    res.succeeded ? "CADEAU ACTIVÉ" : "ACTIVATION IMPOSSIBLE",
                    "reward.gift.account_claim.result",
                    lines,
                    false
                );
            }
            continue;
        }

        if (choice == 3)
        {
            std::vector<std::string> lines;
            for (const PlayerJournalRecord& rec : player.getCanonicalJournalRecords())
            {
                if (rec.category == "gift_codes_claimed")
                {
                    lines.push_back("- " + rec.label + " (id : " + rec.key + ")");
                }
            }
            if (lines.empty())
            {
                lines.push_back("Aucun cadeau signé reçu sur " + player.getName() + " pour l'instant.");
            }
            MessageScreen::show("CADEAUX REÇUS — " + player.getName(), "reward.gift.history.view", lines, false);
        }
    }
}
