// EN: World calendar progression, end-of-day upkeep, and local subscription management for Player.
// FR: Progression du calendrier du monde, entretien de fin de journée et gestion des abonnements locaux pour Player.

#include "entity/Player.hpp"
#include "economy/EconomyBalance.hpp"
#include "economy/GuildFinanceSystem.hpp"
#include "economy/Money.hpp"
#include "world/LunarCycleSystem.hpp"

#include <algorithm>
#include <functional>
#include <string>
#include <vector>

namespace
{
    int defaultLocalSubscriptionRenewalPrice(const std::string& subscriptionId)
    {
        if (subscriptionId == "lodging_modest_weekly") return 110;
        if (subscriptionId == "stable_relay_weekly") return 135;
        if (subscriptionId == "guild_adventurer_standard_weekly") return 160;
        if (subscriptionId == "guild_adventurer_silver_weekly") return 260;
        if (subscriptionId == "trade_route_weekly") return 240;
        if (subscriptionId == "merchant_cotisation_weekly") return 210;
        return 0;
    }
}

int Player::getWorldDayProgressUnits() const
{
    return worldDayProgressUnits;
}

int Player::getWorldDayUnitsPerDay() const
{
    return 5;
}

int Player::getCurrentWorldDayNumber() const
{
    return worldDaysElapsed + 1;
}

std::string Player::getCurrentWeekdayName() const
{
    static const std::vector<std::string> names = {
        "dimanche",
        "lundi",
        "mardi",
        "mercredi",
        "jeudi",
        "vendredi",
        "samedi"
    };

    const int dayIndex = ((getCurrentWorldDayNumber() - 1) % static_cast<int>(names.size()) + static_cast<int>(names.size())) % static_cast<int>(names.size());
    return names[static_cast<std::size_t>(dayIndex)];
}

std::string Player::getCurrentDayPartName() const
{
    const int unit = std::max(0, std::min(worldDayProgressUnits, getWorldDayUnitsPerDay() - 1));
    if (unit == 0) return "Matin";
    if (unit == 1) return "Midi";
    if (unit == 2) return "Après-midi";
    if (unit == 3) return "Soir";
    return "Nuit";
}

std::string Player::formatWorldDateLine() const
{
    return "Jour " + std::to_string(getCurrentWorldDayNumber()) + " (" + getCurrentWeekdayName() + ")";
}

std::string Player::formatWorldDayPartLine() const
{
    const int part = std::max(0, std::min(worldDayProgressUnits, getWorldDayUnitsPerDay() - 1)) + 1;
    return getCurrentDayPartName() + " (" + std::to_string(part) + "/" + std::to_string(getWorldDayUnitsPerDay()) + ")";
}

std::string Player::formatWorldDateTimeLine() const
{
    std::string line = formatWorldDateLine() + " — " + formatWorldDayPartLine();
    const std::string moonBanner = LunarCycleSystem::shortBannerText(*this);
    if (!moonBanner.empty())
    {
        line += " [" + moonBanner + "]";
    }
    return line;
}

std::string Player::formatWorldTimeChange(int beforeDay, int beforeProgress) const
{
    const int unitsPerDay = getWorldDayUnitsPerDay();
    if (beforeDay < 0) beforeDay = 0;
    if (beforeProgress < 0) beforeProgress = 0;
    if (beforeProgress >= unitsPerDay)
    {
        beforeDay += beforeProgress / unitsPerDay;
        beforeProgress %= unitsPerDay;
    }

    const int beforeDayNumber = beforeDay + 1;
    static const std::vector<std::string> names = {"dimanche", "lundi", "mardi", "mercredi", "jeudi", "vendredi", "samedi"};
    static const std::vector<std::string> moments = {"Matin", "Midi", "Après-midi", "Soir", "Nuit"};
    const int beforeWeekdayIndex = ((beforeDayNumber - 1) % static_cast<int>(names.size()) + static_cast<int>(names.size())) % static_cast<int>(names.size());
    const int beforeMomentIndex = std::max(0, std::min(beforeProgress, unitsPerDay - 1));
    const std::string beforeMoment = moments[static_cast<std::size_t>(beforeMomentIndex)];

    return "Date : Jour " + std::to_string(beforeDayNumber) + " (" + names[static_cast<std::size_t>(beforeWeekdayIndex)] + ") -> " + formatWorldDateLine()
        + " | Moment : " + beforeMoment + " (" + std::to_string(beforeMomentIndex + 1) + "/" + std::to_string(unitsPerDay) + ")"
        + " -> " + formatWorldDayPartLine() + ".";
}

void Player::processEndOfWorldDay()
{
    int paidToday = 0;
    int renewedToday = 0;
    std::vector<std::string> dayLines;

    for (PlayerLocalSubscription& subscription : localSubscriptions)
    {
        if (subscription.expiresAtDay != worldDaysElapsed)
        {
            continue;
        }

        const std::string subscriptionName = subscription.name.empty() ? subscription.id : subscription.name;

        if (subscription.cancellationRequested)
        {
            dayLines.push_back("Abonnement terminé : " + subscriptionName + " (annulation demandée, aucun renouvellement payé).");
            continue;
        }

        int renewalPrice = subscription.renewalPrice > 0
            ? subscription.renewalPrice
            : defaultLocalSubscriptionRenewalPrice(subscription.id);

        if (renewalPrice <= 0)
        {
            dayLines.push_back("Abonnement expiré : " + subscriptionName + " (aucun tarif de renouvellement connu).");
            continue;
        }

        subscription.renewalPrice = renewalPrice;
        if (inventory.spendEconomyUnits(renewalPrice))
        {
            subscription.expiresAtDay = worldDaysElapsed + 7;
            subscription.cancellationRequested = false;
            paidToday += renewalPrice;
            ++renewedToday;
            dayLines.push_back(
                "Renouvellement payé : " + subscriptionName
                + " — " + Money::formatEconomyUnits(renewalPrice)
                + " (actif jusqu'à la fin du jour " + std::to_string(subscription.expiresAtDay + 1) + ")."
            );
        }
        else
        {
            dayLines.push_back(
                "Renouvellement impossible : " + subscriptionName
                + " demandait " + Money::formatEconomyUnits(renewalPrice)
                + ", mais les fonds sont insuffisants. L'abonnement s'arrête."
            );
        }
    }

    const GuildLoanDayResult loanDayResult = GuildFinanceSystem::processEndOfWorldDayLoan(*this);
    dayLines.insert(dayLines.end(), loanDayResult.reportLines.begin(), loanDayResult.reportLines.end());

    processCityVaultSecurityEndOfDay(dayLines);

    const int sleepPressure = getCursePressureForCategory("sleep");
    const int equipmentPressure = getCursePressureForCategory("equipment");
    const int socialPressure = getCursePressureForCategory("social");
    const int manaPressure = getCursePressureForCategory("mana");
    const int spiritPressure = getCursePressureForCategory("spirit");
    const int corruptionPressure = getCursePressureForCategory("corruption");
    const int interfacePressure = getCursePressureForCategory("interface");
    const int hallucinationPressure = getCursePressureForCategory("hallucination");
    if (sleepPressure + equipmentPressure + socialPressure + manaPressure + spiritPressure + corruptionPressure + interfacePressure + hallucinationPressure > 0)
    {
        static std::mt19937 generator(std::random_device{}());
        std::uniform_int_distribution<int> chance(1, 100);
        if (sleepPressure > 0 && chance(generator) <= std::min(45, 12 + sleepPressure * 6))
        {
            dayLines.push_back(
                getKnownCursePressureForCategory("sleep") > 0
                    ? "Sommeil maudit : le repos compte, mais il laisse un rêve collé derrière les paupières."
                    : "Sommeil étrange : tu te réveilles avec l'impression d'avoir oublié un rêve important."
            );
        }
        if (equipmentPressure > 0 && chance(generator) <= std::min(35, 8 + equipmentPressure * 5))
        {
            dayLines.push_back(
                getKnownCursePressureForCategory("equipment") > 0
                    ? "Équipement maudit : l'arme ou l'armure répond avec un léger retard quand tu la ranges."
                    : "Équipement étrange : une boucle, une lame ou une couture semble avoir bougé sans raison."
            );
        }
        if (socialPressure > 0 && chance(generator) <= std::min(30, 7 + socialPressure * 4))
        {
            dayLines.push_back(
                getKnownCursePressureForCategory("social") > 0
                    ? "Présence sociale troublée : quelques regards restent trop longtemps sur toi."
                    : "Présence étrange : tu as l'impression qu'une conversation s'arrête quand tu arrives."
            );
        }
        if (manaPressure > 0 && chance(generator) <= std::min(35, 8 + manaPressure * 5))
        {
            dayLines.push_back(
                getKnownCursePressureForCategory("mana") > 0
                    ? "Mana instable : ta réserve magique semble respirer à contretemps."
                    : "Sensation étrange : quelque chose circule mal, sans que tu saches si c'est magique ou nerveux."
            );
        }
        if (spiritPressure > 0 && chance(generator) <= std::min(32, 7 + spiritPressure * 4))
        {
            dayLines.push_back(
                getKnownCursePressureForCategory("spirit") > 0
                    ? "Esprit troublé : une pensée étrangère revient toujours au même endroit."
                    : "Esprit étrange : tu perds une phrase simple, puis elle revient comme si quelqu'un l'avait gardée pour toi."
            );
        }
        if (corruptionPressure > 0 && chance(generator) <= std::min(30, 6 + corruptionPressure * 4))
        {
            dayLines.push_back(
                getKnownCursePressureForCategory("corruption") > 0
                    ? "Corruption diagnostiquée : la trace sombre ne progresse pas forcément, mais elle réagit au repos."
                    : "Sensation sombre : une fatigue sale reste sur la peau même après t'être posé."
            );
        }
        if (interfacePressure > 0 && chance(generator) <= std::min(42, 10 + interfacePressure * 5))
        {
            dayLines.push_back(
                getKnownCursePressureForCategory("interface") > 0
                    ? "Interface maudite : une ligne de menu apparaît hors combat, affiche [PV=???], puis se ferme toute seule."
                    : "Interface étrange : pendant une seconde, un choix inexistant semble flotter devant toi."
            );
        }
        if (hallucinationPressure > 0 && chance(generator) <= std::min(42, 10 + hallucinationPressure * 5))
        {
            dayLines.push_back(
                getKnownCursePressureForCategory("hallucination") > 0
                    ? "Hallucination diagnostiquée : les contours doublent brièvement, comme si ta vision refusait de choisir une seule réalité."
                    : "Trouble de la vision : un passant se dédouble, puis redevient normal quand tu clignes des yeux."
            );
        }
    }

    const int cityRepairDaysBefore = inventory.countMaterialById("city_repair_days_marker");
    if (cityRepairDaysBefore > 0)
    {
        inventory.removeMaterialQuantityById("city_repair_days_marker", 1);
        const int cityRepairDaysAfter = std::max(0, cityRepairDaysBefore - 1);
        if (cityRepairDaysAfter > 0)
        {
            dayLines.push_back("Ville : les réparations continuent. Boutiques ouvertes au compte-gouttes pendant encore " + std::to_string(cityRepairDaysAfter) + " jour(s).");
        }
        else
        {
            const int noticeCount = inventory.countMaterialById("city_damage_notice");
            if (noticeCount > 0)
            {
                inventory.removeMaterialQuantityById("city_damage_notice", noticeCount);
            }
            dayLines.push_back("Ville : les réparations principales sont terminées. Les boutiques reprennent un rythme normal.");
        }
    }

    const int cityEventRecentDaysBefore = inventory.countMaterialById("city_event_recent_days_marker");
    if (cityEventRecentDaysBefore > 0)
    {
        inventory.removeMaterialQuantityById("city_event_recent_days_marker", 1);
        const int cityEventRecentDaysAfter = std::max(0, cityEventRecentDaysBefore - 1);
        if (cityEventRecentDaysAfter > 0)
        {
            dayLines.push_back("Ville : les affiches récentes occupent encore les organisateurs pendant " + std::to_string(cityEventRecentDaysAfter) + " jour(s). Les événements exceptionnels restent moins probables.");
        }
    }

    const int defenseGratitudeDaysBefore = inventory.countMaterialById("city_defense_gratitude_days_marker");
    if (defenseGratitudeDaysBefore > 0)
    {
        inventory.removeMaterialQuantityById("city_defense_gratitude_days_marker", 1);
        const int defenseGratitudeDaysAfter = std::max(0, defenseGratitudeDaysBefore - 1);
        if (defenseGratitudeDaysAfter > 0)
        {
            dayLines.push_back("Ville : la reconnaissance après la défense tient encore " + std::to_string(defenseGratitudeDaysAfter) + " jour(s) chez les commerçants locaux.");
        }
        else
        {
            dayLines.push_back("Ville : les petites remises de défense s'effacent. Les marchands reviennent à leurs prix habituels.");
        }
    }

    if (!dayLines.empty())
    {
        pendingWorldTimeReportLines.push_back(
            "Fin de journée : " + std::to_string(renewedToday)
            + " renouvellement(s) payé(s), total " + Money::formatEconomyUnits(paidToday) + "."
        );
        pendingWorldTimeReportLines.insert(pendingWorldTimeReportLines.end(), dayLines.begin(), dayLines.end());
    }

    localSubscriptionRenewalPaidThisWeek += paidToday;
}

void Player::appendWeeklyRenewalSummaryIfNeeded()
{
    if (worldDaysElapsed > 0 && worldDaysElapsed % 7 == 0)
    {
        pendingWorldTimeReportLines.push_back(
            "Bilan de fin de semaine : renouvellements d'abonnements payés cette semaine = "
            + Money::formatEconomyUnits(localSubscriptionRenewalPaidThisWeek) + "."
        );
        localSubscriptionRenewalPaidThisWeek = 0;
    }
}

void Player::advanceWorldDays(int days)
{
    if (days <= 0)
    {
        return;
    }

    for (int i = 0; i < days; ++i)
    {
        processEndOfWorldDay();
        ++worldDaysElapsed;
        removeExpiredLocalSubscriptions();
        processCurseEscalations();
        removeExpiredCurses();
        appendWeeklyRenewalSummaryIfNeeded();
        maybeAppendCurseMalaiseLine(i + 1);
    }
    if (worldDaysElapsed >= 100)
    {
        grantTitle("Le temps passe vite quand on survit");
    }
    if (worldDaysElapsed >= 365)
    {
        grantTitle("365 jours de mauvaises décisions avec Dinotofu");
    }
}

void Player::restUntilNextMorning()
{
    // Dormir une nuit complète (auberge, écurie, logement) réveille au Matin (1/5) du jour suivant
    // et ne laisse jamais le joueur bloqué à Nuit (5/5) avec les boutiques fermées.
    advanceWorldDays(1);
    worldDayProgressUnits = 0;
    clearAllCombatStatuses();
}

void Player::napUntilNight()
{
    // Sieste diurne volontaire : avance jusqu'à la Nuit (5/5) du même jour sans forcer un coma jusqu'au lendemain.
    if (worldDayProgressUnits < 4)
    {
        worldDayProgressUnits = 4;
        grantTitle("Veille préparée");
    }
    clearAllCombatStatuses();
}

int Player::getConsecutiveLateNightSleeps() const
{
    for (const PlayerJournalRecord& rec : canonicalJournalRecords)
    {
        if (rec.category == "sommeil_tardif" && rec.key == "consecutif")
        {
            return std::max(0, rec.count);
        }
    }
    return 0;
}

Player::SleepRestOutcome Player::restForNight(int forcedRollPercent)
{
    SleepRestOutcome out;
    const bool sleptDuringNight = (worldDayProgressUnits >= 4);
    out.wasLateNight = sleptDuringNight;

    // Mise à jour du compteur de couchers tardifs consécutifs (journal canonique, 0 bump de schéma).
    const int currentStreak = getConsecutiveLateNightSleeps();
    const int nextStreak = sleptDuringNight ? (currentStreak + 1) : 0;

    bool foundStreak = false;
    for (PlayerJournalRecord& rec : canonicalJournalRecords)
    {
        if (rec.category == "sommeil_tardif" && rec.key == "consecutif")
        {
            rec.count = nextStreak;
            rec.lastDay = worldDaysElapsed;
            rec.label = "Couchers tardifs consécutifs en pleine nuit";
            foundStreak = true;
            break;
        }
    }
    if (!foundStreak && nextStreak > 0)
    {
        recordCanonicalEvent("sommeil_tardif", "consecutif", "Couchers tardifs consécutifs en pleine nuit", nextStreak);
    }
    out.consecutiveLateNights = nextStreak;

    advanceWorldDays(1);
    worldDayProgressUnits = 0;
    clearAllCombatStatuses();

    // Si on dort le Soir (4/5) ou avant : réveil 100 % garanti Matin (1/5).
    // Si on dort en pleine Nuit (5/5) pour la 2e+ fois d'affilée : 1 chance sur 5 (20 %) de réveil à Midi (2/5) par fatigue !
    if (sleptDuringNight && nextStreak >= 2)
    {
        int roll = forcedRollPercent;
        if (roll < 1 || roll > 100)
        {
            const std::size_t h = std::hash<std::string>{}(
                name + "|sleep|" + std::to_string(worldDaysElapsed) + "|" + std::to_string(nextStreak)
            );
            roll = static_cast<int>(h % 100u) + 1;
        }
        if (roll <= 20)
        {
            worldDayProgressUnits = 1; // Midi (2/5)
            out.wokeAtNoon = true;
            grantTitle("Réveil à midi, sans regret");
        }
    }
    return out;
}

void Player::advanceWorldDayUnits(int units)
{
    if (units <= 0)
    {
        return;
    }

    worldDayProgressUnits += units;

    const int unitsPerDay = getWorldDayUnitsPerDay();
    while (worldDayProgressUnits >= unitsPerDay)
    {
        processEndOfWorldDay();
        ++worldDaysElapsed;
        worldDayProgressUnits -= unitsPerDay;
        removeExpiredLocalSubscriptions();
        processCurseEscalations();
        removeExpiredCurses();
        appendWeeklyRenewalSummaryIfNeeded();
    }

    removeExpiredLocalSubscriptions();
    removeExpiredCurses();
    maybeAppendCurseMalaiseLine(units);
}

const std::vector<PlayerLocalSubscription>& Player::getLocalSubscriptions() const
{
    return localSubscriptions;
}

bool Player::hasActiveLocalSubscription(const std::string& subscriptionId) const
{
    for (const PlayerLocalSubscription& subscription : localSubscriptions)
    {
        if (subscription.id == subscriptionId && subscription.expiresAtDay >= worldDaysElapsed)
        {
            return true;
        }
    }

    return false;
}

bool Player::isLocalSubscriptionCancellationRequested(const std::string& subscriptionId) const
{
    for (const PlayerLocalSubscription& subscription : localSubscriptions)
    {
        if (subscription.id == subscriptionId && subscription.expiresAtDay >= worldDaysElapsed)
        {
            return subscription.cancellationRequested;
        }
    }

    return false;
}

int Player::getLocalSubscriptionExpiresAtDay(const std::string& subscriptionId) const
{
    for (const PlayerLocalSubscription& subscription : localSubscriptions)
    {
        if (subscription.id == subscriptionId && subscription.expiresAtDay >= worldDaysElapsed)
        {
            return subscription.expiresAtDay;
        }
    }

    return -1;
}

void Player::activateLocalSubscription(const std::string& subscriptionId, const std::string& name, int durationDays, int renewalPrice)
{
    if (subscriptionId.empty())
    {
        return;
    }

    if (durationDays <= 0)
    {
        durationDays = 7;
    }

    if (renewalPrice <= 0)
    {
        renewalPrice = defaultLocalSubscriptionRenewalPrice(subscriptionId);
    }

    const int newExpiresAtDay = worldDaysElapsed + durationDays - 1;
    for (PlayerLocalSubscription& subscription : localSubscriptions)
    {
        if (subscription.id == subscriptionId)
        {
            subscription.name = name.empty() ? subscription.id : name;
            subscription.expiresAtDay = newExpiresAtDay;
            subscription.cancellationRequested = false;
            subscription.renewalPrice = renewalPrice;
            return;
        }
    }

    PlayerLocalSubscription subscription;
    subscription.id = subscriptionId;
    subscription.name = name.empty() ? subscriptionId : name;
    subscription.expiresAtDay = newExpiresAtDay;
    subscription.cancellationRequested = false;
    subscription.renewalPrice = renewalPrice;
    localSubscriptions.push_back(subscription);
}

bool Player::requestLocalSubscriptionCancellation(const std::string& subscriptionId)
{
    for (PlayerLocalSubscription& subscription : localSubscriptions)
    {
        if (subscription.id == subscriptionId && subscription.expiresAtDay >= worldDaysElapsed)
        {
            subscription.cancellationRequested = true;
            return true;
        }
    }

    return false;
}

void Player::removeExpiredLocalSubscriptions()
{
    localSubscriptions.erase(
        std::remove_if(localSubscriptions.begin(), localSubscriptions.end(), [this](const PlayerLocalSubscription& subscription) {
            return subscription.expiresAtDay >= 0 && subscription.expiresAtDay < worldDaysElapsed;
        }),
        localSubscriptions.end()
    );
}

void Player::setLoadedLocalSubscriptions(const std::vector<PlayerLocalSubscription>& subscriptions)
{
    localSubscriptions.clear();
    for (PlayerLocalSubscription subscription : subscriptions)
    {
        if (subscription.id.empty() || subscription.expiresAtDay < worldDaysElapsed)
        {
            continue;
        }

        if (subscription.name.empty())
        {
            subscription.name = subscription.id;
        }
        if (subscription.renewalPrice <= 0)
        {
            subscription.renewalPrice = defaultLocalSubscriptionRenewalPrice(subscription.id);
        }
        localSubscriptions.push_back(subscription);
    }
}


int Player::getLocalSubscriptionRenewalPaidThisWeek() const
{
    return localSubscriptionRenewalPaidThisWeek;
}

void Player::setLocalSubscriptionRenewalPaidThisWeek(int amount)
{
    localSubscriptionRenewalPaidThisWeek = std::max(0, amount);
}

const std::vector<std::string>& Player::getPendingWorldTimeReportLines() const
{
    return pendingWorldTimeReportLines;
}

std::vector<std::string> Player::consumeWorldTimeReportLines()
{
    std::vector<std::string> lines = pendingWorldTimeReportLines;
    pendingWorldTimeReportLines.clear();
    return lines;
}

