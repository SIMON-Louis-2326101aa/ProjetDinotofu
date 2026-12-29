// EN: LunarCycleSystem.cpp implements the 10-day / 2-night lunar cycle (Red/Blue/Green/White/Yellow shuffle bag) and all combat/exploration/world modifiers.
// FR: LunarCycleSystem.cpp implémente le cycle lunaire (2 nuits tous les 10 jours, 5 lunes en sac mélangé) et leurs effets en combat, exploration et ville.

#include "world/LunarCycleSystem.hpp"

#include "core/Random.hpp"
#include "entity/MonsterCatalog.hpp"
#include "entity/Player.hpp"

#include <algorithm>
#include <array>

namespace
{
    std::uint32_t fnv1a32(const std::string& text)
    {
        std::uint32_t h = 2166136261u;
        for (unsigned char c : text)
        {
            h ^= c;
            h *= 16777619u;
        }
        return h;
    }

    std::uint32_t mixHash(std::uint32_t x)
    {
        x ^= x >> 16;
        x *= 0x7feb352du;
        x ^= x >> 15;
        x *= 0x846ca68bu;
        x ^= x >> 16;
        return x;
    }

    std::string spectralNameFor(const std::string& originalName)
    {
        if (originalName.rfind("Esprit de ", 0) == 0 || originalName.rfind("Esprit d'", 0) == 0)
        {
            return originalName;
        }
        return "Esprit de " + originalName;
    }
}

std::uint32_t LunarCycleSystem::seedForPlayer(const Player& player)
{
    const std::string key = player.getName() + "|" + player.getCreatedForVersion();
    return fnv1a32(key);
}

LunarMoonType LunarCycleSystem::moonTypeForCycleIndex(int cycleIndex, std::uint32_t heroSeed)
{
    if (cycleIndex < 0) cycleIndex = 0;
    const int bagIndex = cycleIndex / 5;
    const int slotInBag = cycleIndex % 5;

    std::array<LunarMoonType, 5> bag = {
        LunarMoonType::BloodRed,
        LunarMoonType::ArcaneBlue,
        LunarMoonType::SapGreen,
        LunarMoonType::PureWhite,
        LunarMoonType::AmberYellow
    };

    std::uint32_t state = mixHash(heroSeed ^ (static_cast<std::uint32_t>(bagIndex + 1) * 0x9e3779b9u));
    for (int i = 4; i > 0; --i)
    {
        state = mixHash(state + static_cast<std::uint32_t>(i * 1013904223u));
        const int j = static_cast<int>(state % static_cast<std::uint32_t>(i + 1));
        std::swap(bag[static_cast<std::size_t>(i)], bag[static_cast<std::size_t>(j)]);
    }

    return bag[static_cast<std::size_t>(slotInBag)];
}

bool LunarCycleSystem::isLunarWindowDay(int worldDay, int* outCycleIndex, int* outNightNumber)
{
    if (worldDay < CYCLE_DAYS)
    {
        return false;
    }
    const int mod = worldDay % CYCLE_DAYS;
    if (mod == 0 || mod == 1)
    {
        if (outCycleIndex != nullptr) *outCycleIndex = (worldDay / CYCLE_DAYS) - 1;
        if (outNightNumber != nullptr) *outNightNumber = (mod == 0) ? 1 : 2;
        return true;
    }
    return false;
}

LunarCycleForecast LunarCycleSystem::evaluateForDayAndPart(int worldDay, int dayProgressUnits, std::uint32_t heroSeed)
{
    LunarCycleForecast fc;
    fc.isNightNow = (dayProgressUnits >= 4);

    int cycleIdx = 0;
    int nightNo = 0;
    if (isLunarWindowDay(worldDay, &cycleIdx, &nightNo))
    {
        const LunarMoonType moon = moonTypeForCycleIndex(cycleIdx, heroSeed);
        fc.nightIndex = nightNo;
        if (fc.isNightNow)
        {
            fc.activeMoon = moon;
        }
        else
        {
            fc.upcomingMoon = moon;
            fc.daysUntilUpcomingMoon = 0; // Ce soir à la tombée de la nuit !
        }
        return fc;
    }

    // Lendemain de la clôture des 2 nuits lunaires (J12, J22, J32...) : bilan RP du village et de la Guilde !
    if (worldDay >= CYCLE_DAYS + 2 && (worldDay % CYCLE_DAYS) == 2)
    {
        const int endedCycle = (worldDay / CYCLE_DAYS) - 1;
        fc.justEndedMoon = moonTypeForCycleIndex(endedCycle, heroSeed);
        return fc;
    }

    // Prévision exactement 1 jour avant la prochaine fenêtre lunaire (J9, J19, J29...)
    const int nextLunarStart = ((worldDay / CYCLE_DAYS) + 1) * CYCLE_DAYS;
    const int daysLeft = nextLunarStart - worldDay;
    if (daysLeft == 1)
    {
        const int nextCycle = (nextLunarStart / CYCLE_DAYS) - 1;
        fc.upcomingMoon = moonTypeForCycleIndex(nextCycle, heroSeed);
        fc.daysUntilUpcomingMoon = 1;
    }
    return fc;
}

LunarCycleForecast LunarCycleSystem::evaluate(const Player& player)
{
    return evaluateForDayAndPart(
        player.getCurrentWorldDayNumber(),
        player.getWorldDayProgressUnits(),
        seedForPlayer(player)
    );
}

LunarMoonType LunarCycleSystem::activeMoonFor(const Player& player)
{
    return evaluate(player).activeMoon;
}

std::string LunarCycleSystem::moonName(LunarMoonType type)
{
    switch (type)
    {
        case LunarMoonType::BloodRed: return "Lune de Sang";
        case LunarMoonType::ArcaneBlue: return "Lune d'Arcane";
        case LunarMoonType::SapGreen: return "Lune de Sève";
        case LunarMoonType::PureWhite: return "Lune d'Éclat";
        case LunarMoonType::AmberYellow: return "Lune d'Ambre";
        case LunarMoonType::None:
        default: return "Lune ordinaire";
    }
}

std::string LunarCycleSystem::moonColorLabel(LunarMoonType type)
{
    switch (type)
    {
        case LunarMoonType::BloodRed: return "Rouge";
        case LunarMoonType::ArcaneBlue: return "Bleue";
        case LunarMoonType::SapGreen: return "Verte";
        case LunarMoonType::PureWhite: return "Blanche pure";
        case LunarMoonType::AmberYellow: return "Jaune";
        case LunarMoonType::None:
        default: return "";
    }
}

std::string LunarCycleSystem::shortBannerText(const Player& player)
{
    const LunarCycleForecast fc = evaluate(player);
    if (fc.activeMoon != LunarMoonType::None)
    {
        return moonName(fc.activeMoon) + " (" + moonColorLabel(fc.activeMoon) + ", nuit "
            + std::to_string(fc.nightIndex) + "/2) ACTIVE";
    }
    if (fc.upcomingMoon != LunarMoonType::None)
    {
        if (fc.daysUntilUpcomingMoon == 0)
        {
            return "Cette nuit (nuit " + std::to_string(fc.nightIndex) + "/2) : " + moonName(fc.upcomingMoon);
        }
        return "Demain soir : " + moonName(fc.upcomingMoon);
    }
    return "";
}

std::vector<std::string> LunarCycleSystem::detailedEffectLines(LunarMoonType type)
{
    switch (type)
    {
        case LunarMoonType::BloodRed:
            return {
                "Lune de Sang (Rouge) active cette nuit (2 nuits tous les 10 jours) :",
                "- Monstres +30% PV et dégâts, vagues x1.5, plafond et fréquence d'Élites augmentés, tout monstre confondu.",
                "- Exploration nocturne : probabilité de croiser des monstres x2 (sans jamais être garantie à 100%).",
                "- Récompenses de victoire x1.75 (avec 20% de chance d'atteindre x2 !)."
            };
        case LunarMoonType::ArcaneBlue:
            return {
                "Lune d'Arcane (Bleue) active cette nuit :",
                "- Coût en mana -25%, dégâts magiques +20% (pour tous), afflux de créatures arcaniques/élémentaires/esprits.",
                "- Les créatures étrangères au biome apparaissent en « Esprit de [Monstre] » ; probabilités de rencontre x2 en exploration."
            };
        case LunarMoonType::SapGreen:
            return {
                "Lune de Sève (Verte) active cette nuit :",
                "- PV max et actuels augmentés de +12% pour tout le monde (joueur, alliés et monstres).",
                "- Soins et potions curatives +30%, récolte naturelle/herbes x1.5, créatures sauvages/plantes plus fréquentes (rencontres x2 en explo)."
            };
        case LunarMoonType::PureWhite:
            return {
                "Lune d'Éclat (Blanche pure) active cette nuit :",
                "- La lumière blanche rend tout vol impossible et protège l'équipement contre la casse irréparable.",
                "- Morts-vivants/Démons affaiblis (-15% dégâts), +1 précision d20, mais les Boss aussi sont renforcés (+10% PV/dégâts, +20% récompenses)."
            };
        case LunarMoonType::AmberYellow:
            return {
                "Lune d'Ambre (Jaune) active cette nuit :",
                "- Butin et pièces de combat/exploration +50% ; créatures opportunistes et dragons plus fréquents (rencontres x2 en explo)."
            };
        case LunarMoonType::None:
        default:
            return {};
    }
}

std::string LunarCycleSystem::cityAtmosphereLine(const Player& player)
{
    const LunarCycleForecast fc = evaluate(player);
    if (fc.justEndedMoon != LunarMoonType::None)
    {
        switch (fc.justEndedMoon)
        {
            case LunarMoonType::BloodRed:
                return "Lendemain de Lune de Sang : les gardes réparent deux palissades griffées près des portes, l'infirmerie soigne quelques éclaireurs et le village respire enfin.";
            case LunarMoonType::ArcaneBlue:
                return "Lendemain de Lune d'Arcane : les lanternes runiques refroidissent ; l'archiviste consigne encore plusieurs phénomènes lumineux observés près des remparts.";
            case LunarMoonType::SapGreen:
                return "Lendemain de Lune de Sève : les étals débordent d'herbes fraîches cueillies à l'aube et la vitalité nocturne a laissé les jardins en fleurs.";
            case LunarMoonType::PureWhite:
                return "Lendemain de Lune d'Éclat : zéro vol déclaré en deux nuits dans le registre municipal — les marchands saluent ce calme rare.";
            case LunarMoonType::AmberYellow:
                return "Lendemain de Lune d'Ambre : plusieurs aventuriers étalent leurs trouvailles au comptoir pendant que la garde chasse les derniers gobelins traînards.";
            default:
                return "";
        }
    }

    const LunarMoonType moon = (fc.activeMoon != LunarMoonType::None) ? fc.activeMoon : fc.upcomingMoon;
    if (moon == LunarMoonType::None) return "";

    const bool active = (fc.activeMoon != LunarMoonType::None);
    const std::string timing = active
        ? "Ce soir, le ciel vire au " + moonColorLabel(moon) + " (" + moonName(moon) + ", nuit " + std::to_string(fc.nightIndex) + "/2) : "
        : (fc.daysUntilUpcomingMoon == 0
            ? "À la tombée de la nuit (" + moonName(moon) + ", nuit " + std::to_string(fc.nightIndex) + "/2) : "
            : "Demain soir commencera la " + moonName(moon) + " (2 nuits) : ");

    switch (moon)
    {
        case LunarMoonType::BloodRed:
            return timing + "les gardes doublent les rondes et les habitants rentrent les bêtes avant que les routes ne deviennent sanglantes.";
        case LunarMoonType::ArcaneBlue:
            return timing + "les mages et érudits sortent leurs lanternes runiques ; l'air crépite déjà d'énergie arcanique dans les ruelles.";
        case LunarMoonType::SapGreen:
            return timing + "les herboristes préparent leurs paniers : les plantes nocturnes s'ouvrent et toute vitalité semble gonflée de sève.";
        case LunarMoonType::PureWhite:
            return timing + "les marchands respirent sous cette lumière pure — aucun voleur n'ose agir, même si la rumeur dit que les Boss s'agitent.";
        case LunarMoonType::AmberYellow:
            return timing + "les colporteurs et aventuriers chuchotent partout : on parle de coffres, de bonnes prises et de gobelins nerveux hors les murs.";
        default:
            return "";
    }
}

std::string LunarCycleSystem::guildNoticeLine(const Player& player)
{
    const LunarCycleForecast fc = evaluate(player);
    if (fc.justEndedMoon != LunarMoonType::None)
    {
        return "Avis de la réceptionniste : « La " + moonName(fc.justEndedMoon) + " (" + moonColorLabel(fc.justEndedMoon)
            + ") est officiellement terminée ! Les rondes ordinaires reprennent et la guilde consigne le bilan des deux nuits passées. »";
    }
    const LunarMoonType moon = (fc.activeMoon != LunarMoonType::None) ? fc.activeMoon : fc.upcomingMoon;
    if (moon == LunarMoonType::None) return "";

    if (fc.activeMoon != LunarMoonType::None)
    {
        return "Avis de la réceptionniste : « La " + moonName(moon) + " (" + moonColorLabel(moon)
            + ", nuit " + std::to_string(fc.nightIndex) + "/2) est active cette nuit — équipe-toi en conséquence si tu sors ! »";
    }
    if (fc.daysUntilUpcomingMoon == 0)
    {
        return "Avis de la réceptionniste : « N'oublie pas, la " + moonName(moon)
            + " se lève dès la tombée de la nuit (nuit " + std::to_string(fc.nightIndex) + "/2). »";
    }
    return "Avis de la réceptionniste : « Petit rappel au passage : dès demain soir, la "
        + moonName(moon) + " (" + moonColorLabel(moon) + ") commencera pour deux nuits consécutives. »";
}

std::string LunarCycleSystem::innRumorLine(const Player& player)
{
    const LunarCycleForecast fc = evaluate(player);
    if (fc.justEndedMoon != LunarMoonType::None)
    {
        return "Rumeur de comptoir : « Sacrée " + moonName(fc.justEndedMoon)
            + " ces deux dernières nuits ! Tout le village en parle ce matin — on a maintenant plusieurs jours calmes devant nous. »";
    }
    const LunarMoonType moon = (fc.activeMoon != LunarMoonType::None) ? fc.activeMoon : fc.upcomingMoon;
    if (moon == LunarMoonType::None) return "";

    if (fc.activeMoon != LunarMoonType::None)
    {
        return "Rumeur de comptoir : « La " + moonName(moon) + " brille dehors (nuit " + std::to_string(fc.nightIndex)
            + "/2) — certains dorment pour passer l'orage, d'autres affûtent leurs lames ! »";
    }
    if (fc.daysUntilUpcomingMoon == 0)
    {
        return "Rumeur de comptoir : « Si tu veux voir la " + moonName(moon)
            + " ce soir sans rater la nuit, fais juste une petite sieste jusqu'à la Nuit (5/5) ! »";
    }
    return "Rumeur de comptoir : « Paraît que demain soir, la " + moonName(moon)
        + " se lève pour deux nuits. Prépare tes potions si tu comptes sortir ! »";
}

std::string LunarCycleSystem::trophyTitleForMoon(LunarMoonType type)
{
    switch (type)
    {
        case LunarMoonType::BloodRed: return "Témoin de la Lune de Sang";
        case LunarMoonType::ArcaneBlue: return "Veilleur de la Lune d'Arcane";
        case LunarMoonType::SapGreen: return "Éveillé de la Lune de Sève";
        case LunarMoonType::PureWhite: return "Sous la Lune d'Éclat";
        case LunarMoonType::AmberYellow: return "Chasseur de la Lune d'Ambre";
        case LunarMoonType::None:
        default: return "";
    }
}

bool LunarCycleSystem::recordLunarNightParticipation(Player& player)
{
    const LunarMoonType moon = activeMoonFor(player);
    if (moon == LunarMoonType::None) return false;
    const std::string title = trophyTitleForMoon(moon);
    if (title.empty()) return false;
    const bool hadBefore = player.hasTitle(title);
    player.grantTitle(title);
    player.recordCanonicalEvent("nuits_lunaires", moonName(moon), title, 1);

    // 6e trophée bonus si le joueur a participé aux 5 Lunes différentes
    if (player.hasTitle(trophyTitleForMoon(LunarMoonType::BloodRed))
        && player.hasTitle(trophyTitleForMoon(LunarMoonType::ArcaneBlue))
        && player.hasTitle(trophyTitleForMoon(LunarMoonType::SapGreen))
        && player.hasTitle(trophyTitleForMoon(LunarMoonType::PureWhite))
        && player.hasTitle(trophyTitleForMoon(LunarMoonType::AmberYellow)))
    {
        player.grantTitle("Sous les cinq lunes");
    }
    return !hadBefore;
}

bool LunarCycleSystem::isTheftBlocked(const Player& player)
{
    return activeMoonFor(player) == LunarMoonType::PureWhite;
}

bool LunarCycleSystem::preventsIrreparableBreak(const Player& player)
{
    return activeMoonFor(player) == LunarMoonType::PureWhite;
}

int LunarCycleSystem::explorationEncounterChancePercent(const Player& player, int baseChancePercent)
{
    if (activeMoonFor(player) == LunarMoonType::None)
    {
        return baseChancePercent;
    }
    // Probabilité x2 sous Lune active, mais jamais garantie à 100% (plafonnée à 85%).
    return std::min(85, std::max(baseChancePercent, baseChancePercent * 2));
}

int LunarCycleSystem::healingEffectMultiplierPercent(const Player& player)
{
    return activeMoonFor(player) == LunarMoonType::SapGreen ? 130 : 100;
}

int LunarCycleSystem::manaCostMultiplierPercent(const Player& player)
{
    return activeMoonFor(player) == LunarMoonType::ArcaneBlue ? 75 : 100;
}

int LunarCycleSystem::magicDamageMultiplierPercent(const Player& player)
{
    return activeMoonFor(player) == LunarMoonType::ArcaneBlue ? 120 : 100;
}

int LunarCycleSystem::greenMoonMaxHpBonusPercent(const Player& player)
{
    return activeMoonFor(player) == LunarMoonType::SapGreen ? 12 : 0;
}

int LunarCycleSystem::bossStatBoostPercent(const Player& player)
{
    const LunarMoonType moon = activeMoonFor(player);
    if (moon == LunarMoonType::PureWhite) return 10;
    if (moon == LunarMoonType::BloodRed) return 12;
    return 0;
}

int LunarCycleSystem::rewardMultiplierPercent(const Player& player, Random& random, bool& outJackpotDouble)
{
    outJackpotDouble = false;
    const LunarMoonType moon = activeMoonFor(player);
    if (moon == LunarMoonType::BloodRed)
    {
        if (random.between(1, 100) <= 20)
        {
            outJackpotDouble = true;
            return 200;
        }
        return 175;
    }
    if (moon == LunarMoonType::AmberYellow)
    {
        return 150;
    }
    if (moon == LunarMoonType::PureWhite || moon == LunarMoonType::ArcaneBlue)
    {
        return 115;
    }
    return 100;
}

int LunarCycleSystem::explorationGatheringBonusPercent(const Player& player)
{
    const LunarMoonType moon = activeMoonFor(player);
    if (moon == LunarMoonType::SapGreen) return 150;
    if (moon == LunarMoonType::AmberYellow) return 150;
    if (moon == LunarMoonType::ArcaneBlue) return 125;
    return 100;
}

bool LunarCycleSystem::raceMatchesMoonAffinity(LunarMoonType type, Race race)
{
    switch (type)
    {
        case LunarMoonType::BloodRed:
            return true; // Tout monstre confondu !
        case LunarMoonType::ArcaneBlue:
            return race == Race::Elementaire || race == Race::AnomalieArcanique
                || race == Race::Esprit || race == Race::Fee;
        case LunarMoonType::SapGreen:
            return race == Race::Plante || race == Race::Bete
                || race == Race::Insectoide || race == Race::Slime || race == Race::Fee;
        case LunarMoonType::PureWhite:
            return race == Race::Ange || race == Race::Construction
                || race == Race::Esprit || race == Race::MortVivant;
        case LunarMoonType::AmberYellow:
            return race == Race::Gobelin || race == Race::Hobgobelin
                || race == Race::Humain || race == Race::Dragon || race == Race::Draconide;
        case LunarMoonType::None:
        default:
            return false;
    }
}

Monster LunarCycleSystem::makeSpectralMoonVariant(const Monster& baseMonster, LunarMoonType moon)
{
    const std::string tag = (moon == LunarMoonType::None)
        ? baseMonster.getType()
        : (baseMonster.getType() + " — manifestation de " + moonName(moon));

    return Monster(
        spectralNameFor(baseMonster.getName()),
        tag,
        Race::Esprit,
        baseMonster.getLevel(),
        baseMonster.getMaxHp(),
        baseMonster.getMinDamage(),
        baseMonster.getMaxDamage(),
        baseMonster.getCriticalDamage(),
        baseMonster.getHealingPotionCount(),
        baseMonster.getDamagePotionCount(),
        baseMonster.isInvocation(),
        baseMonster.isElite(),
        !baseMonster.areStatsVisible(),
        baseMonster.isEvolved()
    );
}

Monster LunarCycleSystem::maybeApplyLunarBiomeSpawn(
    const Player& player,
    const std::string& biomeName,
    int targetLevel,
    const Monster& nativeCandidate,
    Random& random
)
{
    (void)biomeName;
    const LunarMoonType moon = activeMoonFor(player);
    if (moon == LunarMoonType::None)
    {
        return nativeCandidate;
    }

    // Si le monstre natif correspond déjà à la Lune (hors Lune de Sang qui peut attirer n'importe quoi), on le garde souvent.
    const bool alreadyMatches = (moon != LunarMoonType::BloodRed) && raceMatchesMoonAffinity(moon, nativeCandidate.getRace());
    const int pullChance = (moon == LunarMoonType::BloodRed) ? 45 : (alreadyMatches ? 15 : 55);
    if (random.between(1, 100) > pullChance)
    {
        return nativeCandidate;
    }

    // Cherche un monstre correspondant à l'affinité de la Lune (toutes familles confondues) ;
    // s'il est étranger au biome (ou de nom différent du natif), il se manifeste en « Esprit de [Monstre] » !
    for (int attempt = 0; attempt < 12; ++attempt)
    {
        Monster pulled = MonsterCatalog::createRandomMonsterForLevel(targetLevel, random);
        if (raceMatchesMoonAffinity(moon, pulled.getRace()))
        {
            if (pulled.getName() != nativeCandidate.getName() && moon != LunarMoonType::BloodRed)
            {
                return makeSpectralMoonVariant(pulled, moon);
            }
            if (pulled.getName() != nativeCandidate.getName() && moon == LunarMoonType::BloodRed)
            {
                // Sous Lune de Sang, un monstre rare hors-biome peut aussi surgir en esprit sanglant ou en chair et en os.
                return (random.between(1, 100) <= 50) ? makeSpectralMoonVariant(pulled, moon) : pulled;
            }
            return pulled;
        }
    }

    return nativeCandidate;
}
