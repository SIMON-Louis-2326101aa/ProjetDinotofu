// EN: ActionMasterySystem.cpp implements 18 practice-driven organic action masteries, rich race/class spawn affinities, and Rank 5 signature perks.
// FR: ActionMasterySystem.cpp implémente 18 maîtrises organiques par la pratique, des affinités innées au spawn par race/classe et des effets signatures au rang 5.
// English: This file is part of Dinotofu. Code identifiers are written in English, while player-facing text can stay in French.
// Français : Ce fichier fait partie de Dinotofu. Les identifiants du code sont en anglais, tandis que les textes affichés au joueur peuvent rester en français.

#include "progression/ActionMasterySystem.hpp"

#include "class_system/ClassPowerPackSystem.hpp"
#include "core/CanonicalJournalUtils.hpp"
#include "entity/Player.hpp"
#include "item/armor/Armor.hpp"
#include "item/armor/ArmorType.hpp"
#include "progression/DndSystem.hpp"

#include <algorithm>

namespace
{
    int canonicalPracticeCount(const Player& player, const std::string& key)
    {
        return std::max(0, CanonicalJournalUtils::recordCount(player, "maitrise_action", key));
    }

    std::string effectSummaryFor(ActionMasteryKind kind, int rank)
    {
        if (rank <= 0) return "Aucun rang débloqué (en apprentissage passif).";
        switch (kind)
        {
            case ActionMasteryKind::DetailObservation:
            {
                static const int bonuses[] = {0, 2, 5, 8, 12, 16};
                return "+" + std::to_string(bonuses[rank]) + "% vigilance/détails (compense même une SAG faible).";
            }
            case ActionMasteryKind::AcrobaticEvasion:
            {
                static const int acBonus[] = {0, 0, 1, 2, 3, 4};
                static const int escBonus[] = {0, 2, 5, 8, 11, 15};
                return "+" + std::to_string(acBonus[rank]) + " CA d'esquive (hors armure lourde gênante) et +"
                    + std::to_string(escBonus[rank]) + "% fuite.";
            }
            case ActionMasteryKind::InstinctiveAim:
            {
                static const int accBonus[] = {0, 1, 1, 2, 3, 4};
                static const int dmgBonus[] = {0, 0, 1, 2, 3, 4};
                return "+" + std::to_string(accBonus[rank]) + " précision distance et +"
                    + std::to_string(dmgBonus[rank]) + " dégâts points faibles.";
            }
            case ActionMasteryKind::CounterBargaining:
            {
                static const int pct[] = {0, 1, 2, 3, 4, 5};
                return "-" + std::to_string(pct[rank]) + "% achat / +" + std::to_string(pct[rank]) + "% revente (compense même un CHA bas).";
            }
            case ActionMasteryKind::ArcaneFocus:
            {
                static const int acc[] = {0, 1, 1, 2, 3, 4};
                static const int dmg[] = {0, 0, 1, 2, 3, 4};
                return "+" + std::to_string(acc[rank]) + " canalisation arcanique et +"
                    + std::to_string(dmg[rank]) + " dégâts de sort.";
            }
            case ActionMasteryKind::BattlefieldGrit:
            {
                static const int red[] = {0, 1, 2, 3, 4, 5};
                return "-" + std::to_string(red[rank]) + "% dégâts physiques subis par tenue de terrain.";
            }
            case ActionMasteryKind::ReflexParry:
            {
                static const int acDef[] = {0, 1, 1, 2, 2, 3};
                static const int riposte[] = {0, 1, 2, 3, 4, 5};
                return "+" + std::to_string(acDef[rank]) + " CA en posture défensive et +"
                    + std::to_string(riposte[rank]) + " lecture de contre-attaque.";
            }
            case ActionMasteryKind::HeavyWeaponMomentum:
            {
                static const int dmg[] = {0, 1, 2, 3, 4, 6};
                return "+" + std::to_string(dmg[rank]) + " dégâts d'élan avec armes lourdes/deux mains.";
            }
            case ActionMasteryKind::QuickFootwork:
            {
                static const int init[] = {0, 1, 2, 3, 4, 6};
                return "+" + std::to_string(init[rank]) + " bonus d'initiative en combat.";
            }
            case ActionMasteryKind::FieldFirstAid:
            {
                static const int pct[] = {0, 4, 8, 13, 18, 25};
                return "+" + std::to_string(pct[rank]) + "% efficacité des potions de soin sur le terrain.";
            }
            case ActionMasteryKind::WildernessForaging:
            {
                static const int pct[] = {0, 5, 10, 15, 20, 28};
                return "+" + std::to_string(pct[rank]) + "% rendement de cueillette et pistage en exploration.";
            }
            case ActionMasteryKind::NightInstinct:
            {
                static const int mit[] = {0, 1, 1, 2, 2, 3};
                return "Réduit de " + std::to_string(mit[rank]) + " les malus d'obscurité/nuit (même sans vision nocturne innée).";
            }
            case ActionMasteryKind::TacticalFlanking:
            {
                static const int dmg[] = {0, 1, 2, 3, 4, 5};
                return "+" + std::to_string(dmg[rank]) + " dégâts en prise en tenaille avec au moins un allié.";
            }
            case ActionMasteryKind::SpellwardInstinct:
            {
                static const int red[] = {0, 2, 4, 6, 8, 12};
                return "-" + std::to_string(red[rank]) + "% dégâts magiques/élémentaires subis.";
            }
            case ActionMasteryKind::TrapSense:
            {
                static const int pct[] = {0, 4, 8, 13, 18, 25};
                return "+" + std::to_string(pct[rank]) + "% détection et esquive des pièges de terrain.";
            }
            case ActionMasteryKind::ArtisanEye:
            {
                static const int pct[] = {0, 4, 8, 12, 16, 22};
                return "+" + std::to_string(pct[rank]) + "% préservation d'usure / soin d'équipement.";
            }
            case ActionMasteryKind::CrowdDiplomacy:
            {
                static const int pct[] = {0, 3, 6, 10, 14, 20};
                return "+" + std::to_string(pct[rank]) + "% aisance en réputation locale et interactions PNJ.";
            }
            case ActionMasteryKind::MonsterAnatomyReading:
            {
                static const int pct[] = {0, 1, 2, 3, 4, 6};
                return "+" + std::to_string(pct[rank]) + "% chance de viser une faille critique sur les créatures.";
            }
        }
        return "";
    }
}

const std::vector<ActionMasteryKind>& ActionMasterySystem::allKinds()
{
    static const std::vector<ActionMasteryKind> kinds = {
        ActionMasteryKind::DetailObservation,
        ActionMasteryKind::AcrobaticEvasion,
        ActionMasteryKind::InstinctiveAim,
        ActionMasteryKind::CounterBargaining,
        ActionMasteryKind::ArcaneFocus,
        ActionMasteryKind::BattlefieldGrit,
        ActionMasteryKind::ReflexParry,
        ActionMasteryKind::HeavyWeaponMomentum,
        ActionMasteryKind::QuickFootwork,
        ActionMasteryKind::FieldFirstAid,
        ActionMasteryKind::WildernessForaging,
        ActionMasteryKind::NightInstinct,
        ActionMasteryKind::TacticalFlanking,
        ActionMasteryKind::SpellwardInstinct,
        ActionMasteryKind::TrapSense,
        ActionMasteryKind::ArtisanEye,
        ActionMasteryKind::CrowdDiplomacy,
        ActionMasteryKind::MonsterAnatomyReading
    };
    return kinds;
}

std::string ActionMasterySystem::idFor(ActionMasteryKind kind)
{
    switch (kind)
    {
        case ActionMasteryKind::DetailObservation: return "detail_observation";
        case ActionMasteryKind::AcrobaticEvasion: return "acrobatic_evasion";
        case ActionMasteryKind::InstinctiveAim: return "instinctive_aim";
        case ActionMasteryKind::CounterBargaining: return "counter_bargaining";
        case ActionMasteryKind::ArcaneFocus: return "arcane_focus";
        case ActionMasteryKind::BattlefieldGrit: return "battlefield_grit";
        case ActionMasteryKind::ReflexParry: return "reflex_parry";
        case ActionMasteryKind::HeavyWeaponMomentum: return "heavy_weapon_momentum";
        case ActionMasteryKind::QuickFootwork: return "quick_footwork";
        case ActionMasteryKind::FieldFirstAid: return "field_first_aid";
        case ActionMasteryKind::WildernessForaging: return "wilderness_foraging";
        case ActionMasteryKind::NightInstinct: return "night_instinct";
        case ActionMasteryKind::TacticalFlanking: return "tactical_flanking";
        case ActionMasteryKind::SpellwardInstinct: return "spellward_instinct";
        case ActionMasteryKind::TrapSense: return "trap_sense";
        case ActionMasteryKind::ArtisanEye: return "artisan_eye";
        case ActionMasteryKind::CrowdDiplomacy: return "crowd_diplomacy";
        case ActionMasteryKind::MonsterAnatomyReading: return "monster_anatomy_reading";
    }
    return "detail_observation";
}

std::string ActionMasterySystem::displayNameFor(ActionMasteryKind kind)
{
    switch (kind)
    {
        case ActionMasteryKind::DetailObservation: return "Œil du détail";
        case ActionMasteryKind::AcrobaticEvasion: return "Esquive acrobatique";
        case ActionMasteryKind::InstinctiveAim: return "Tir instinctif";
        case ActionMasteryKind::CounterBargaining: return "Flair de comptoir";
        case ActionMasteryKind::ArcaneFocus: return "Focalisation arcanique";
        case ActionMasteryKind::BattlefieldGrit: return "Endurance de terrain";
        case ActionMasteryKind::ReflexParry: return "Parade réflexe";
        case ActionMasteryKind::HeavyWeaponMomentum: return "Élan d'arme lourde";
        case ActionMasteryKind::QuickFootwork: return "Jeu de jambes";
        case ActionMasteryKind::FieldFirstAid: return "Premiers secours de terrain";
        case ActionMasteryKind::WildernessForaging: return "Cueillette & pistage";
        case ActionMasteryKind::NightInstinct: return "Instinct nocturne";
        case ActionMasteryKind::TacticalFlanking: return "Lecture de tenaille";
        case ActionMasteryKind::SpellwardInstinct: return "Instinct anti-magie";
        case ActionMasteryKind::TrapSense: return "Sixième sens des pièges";
        case ActionMasteryKind::ArtisanEye: return "Œil d'artisan";
        case ActionMasteryKind::CrowdDiplomacy: return "Aisance sociale";
        case ActionMasteryKind::MonsterAnatomyReading: return "Lecture anatomique";
    }
    return "Maîtrise";
}

std::string ActionMasterySystem::descriptionFor(ActionMasteryKind kind)
{
    switch (kind)
    {
        case ActionMasteryKind::DetailObservation: return "Prise d'information, lecture d'indices et détection d'embuscades par habitude de terrain.";
        case ActionMasteryKind::AcrobaticEvasion: return "Réflexes d'esquive pure et décrochage agile, indépendants de la précision offensive.";
        case ActionMasteryKind::InstinctiveAim: return "Lecture naturelle des points faibles et constance au tir à distance.";
        case ActionMasteryKind::CounterBargaining: return "Habitude du négoce et lecture des prix en boutique.";
        case ActionMasteryKind::ArcaneFocus: return "Stabilité de canalisation des formules arcaniques en plein combat.";
        case ActionMasteryKind::BattlefieldGrit: return "Habitude d'encaisser les chocs lourds sans casser sa posture.";
        case ActionMasteryKind::ReflexParry: return "Lecture de garde adverse et parade réflexe en posture défensive.";
        case ActionMasteryKind::HeavyWeaponMomentum: return "Maîtrise du poids et de l'inertie des armes lourdes pour frapper plus fort.";
        case ActionMasteryKind::QuickFootwork: return "Mise en garde éclair et placements rapides au début de chaque engagement.";
        case ActionMasteryKind::FieldFirstAid: return "Application précise des baumes, bandages et potions de soin sous pression.";
        case ActionMasteryKind::WildernessForaging: return "Repérage instinctif des plantes utiles, traces et matériaux rares hors des villes.";
        case ActionMasteryKind::NightInstinct: return "Adaptation auditive et spatiale à la pénombre après de nombreuses sorties nocturnes.";
        case ActionMasteryKind::TacticalFlanking: return "Coordination immédiate avec les alliés pour exploiter les ouvertures latérales.";
        case ActionMasteryKind::SpellwardInstinct: return "Réflexes d'esquive et de dissipation partielle face aux assauts magiques.";
        case ActionMasteryKind::TrapSense: return "Repérage des fils tendus, dalles piégées et embuscades mécaniques.";
        case ActionMasteryKind::ArtisanEye: return "Gestes propres qui fatiguent moins les lames, armures et outils au fil du temps.";
        case ActionMasteryKind::CrowdDiplomacy: return "Sens naturel des coutumes locales, des tavernes et des discussions délicates.";
        case ActionMasteryKind::MonsterAnatomyReading: return "Connaissance vécue des articulations et points faibles des créatures combattues.";
    }
    return "";
}

std::string ActionMasterySystem::rank5SignaturePerkFor(ActionMasteryKind kind)
{
    switch (kind)
    {
        case ActionMasteryKind::DetailObservation: return "Signature Rang 5 : Lecture éclair — repère immédiatement un détail caché ou une menace d'embuscade.";
        case ActionMasteryKind::AcrobaticEvasion: return "Signature Rang 5 : Pas fantôme — transforme un coup frôlé en décrochage fluide sans perte d'élan.";
        case ActionMasteryKind::InstinctiveAim: return "Signature Rang 5 : Tir chirurgical — lit la fenêtre de tir même sur cible mobile ou nocturne.";
        case ActionMasteryKind::CounterBargaining: return "Signature Rang 5 : Regard d'expert — repère immédiatement les marges réelles de tout marchand.";
        case ActionMasteryKind::ArcaneFocus: return "Signature Rang 5 : Canal pur — maintient la précision de sort même sous pression rapprochée.";
        case ActionMasteryKind::BattlefieldGrit: return "Signature Rang 5 : Roc vivant — absorbe les chocs répétés sans briser sa ligne.";
        case ActionMasteryKind::ReflexParry: return "Signature Rang 5 : Riposte éclair — chaque parade ouvre une fenêtre nette de contre-attaque.";
        case ActionMasteryKind::HeavyWeaponMomentum: return "Signature Rang 5 : Impact brise-garde — l'inertie d'une arme lourde traverse les gardes ordinaires.";
        case ActionMasteryKind::QuickFootwork: return "Signature Rang 5 : Départ fulgurant — prend presque toujours l'initiative au premier échange.";
        case ActionMasteryKind::FieldFirstAid: return "Signature Rang 5 : Main sûre — tire jusqu'à la dernière goutte utile de chaque fiole de soin.";
        case ActionMasteryKind::WildernessForaging: return "Signature Rang 5 : Instinct de piste — ne revient presque jamais bredouille d'un biome.";
        case ActionMasteryKind::NightInstinct: return "Signature Rang 5 : Enfant de la pénombre — agit la nuit presque aussi à l'aise qu'en plein jour.";
        case ActionMasteryKind::TacticalFlanking: return "Signature Rang 5 : Tenaille parfaite — synchronise instinctivement ses frappes avec tout allié actif.";
        case ActionMasteryKind::SpellwardInstinct: return "Signature Rang 5 : Brise-flux — dévie partiellement les ondes arcaniques à l'impact.";
        case ActionMasteryKind::TrapSense: return "Signature Rang 5 : Pas sûr — anticipe la majorité des déclencheurs de pièges avant le clic fatal.";
        case ActionMasteryKind::ArtisanEye: return "Signature Rang 5 : Entretien instinctif — prolonge nettement la durée de vie des armes et armures.";
        case ActionMasteryKind::CrowdDiplomacy: return "Signature Rang 5 : Voix écoutée — inspire confiance plus vite dans les villes et tavernes.";
        case ActionMasteryKind::MonsterAnatomyReading: return "Signature Rang 5 : Coup d'anatomiste — exploite naturellement les failles des monstres déjà étudiés.";
    }
    return "";
}

int ActionMasterySystem::practiceRequiredForRank(int rank)
{
    switch (rank)
    {
        case 1: return 4;
        case 2: return 12;
        case 3: return 26;
        case 4: return 48;
        case 5: return 80;
        default: return 0;
    }
}

int ActionMasterySystem::rankForPracticeCount(int practice)
{
    int rank = 0;
    for (int r = 1; r <= MaxRank; ++r)
    {
        if (practice >= practiceRequiredForRank(r))
        {
            rank = r;
        }
    }
    return rank;
}

int ActionMasterySystem::practiceCount(const Player& player, ActionMasteryKind kind)
{
    return canonicalPracticeCount(player, idFor(kind));
}

int ActionMasterySystem::innateStarterRankFor(const Player& player, ActionMasteryKind kind)
{
    const CharacterRace race = player.getRace();
    const ClassArchetype arch = ClassPowerPackSystem::resolveArchetype(player.getType());
    int starter = 0;

    switch (kind)
    {
        case ActionMasteryKind::CounterBargaining:
            if (race == CharacterRace::CounterGoblin) starter = 2;
            else if (race == CharacterRace::Halfling) starter = 1;
            if (arch == ClassArchetype::GuildArtisan) starter = std::max(starter, 1);
            break;
        case ActionMasteryKind::AcrobaticEvasion:
            if (race == CharacterRace::SemiCat || race == CharacterRace::Fairy) starter = 2;
            else if (race == CharacterRace::SemiFox || race == CharacterRace::Halfling) starter = 1;
            if (arch == ClassArchetype::AgileDuelist || arch == ClassArchetype::ShadowAssassin) starter = std::max(starter, 1);
            break;
        case ActionMasteryKind::InstinctiveAim:
            if (race == CharacterRace::Elf || race == CharacterRace::SemiBird) starter = 1;
            if (arch == ClassArchetype::MarksmanTracker) starter = std::max(starter, 2);
            break;
        case ActionMasteryKind::ArcaneFocus:
            if (race == CharacterRace::ScholarSkeleton) starter = 2;
            else if (race == CharacterRace::Gnome || race == CharacterRace::Tiefling || race == CharacterRace::Fairy) starter = 1;
            if (arch == ClassArchetype::ArcaneElementalist || arch == ClassArchetype::SummonerCaller) starter = std::max(starter, 1);
            break;
        case ActionMasteryKind::BattlefieldGrit:
            if (race == CharacterRace::AwakenedSlime || race == CharacterRace::Dwarf || race == CharacterRace::ForgeAutomaton) starter = 1;
            if (arch == ClassArchetype::HeavyBastion || arch == ClassArchetype::FuryBreaker) starter = std::max(starter, 1);
            break;
        case ActionMasteryKind::DetailObservation:
            if (race == CharacterRace::Aasimar || race == CharacterRace::Kitsune || race == CharacterRace::SemiDog) starter = 1;
            if (arch == ClassArchetype::OpportunistRogue || arch == ClassArchetype::FieldTacticianSupport) starter = std::max(starter, 1);
            break;
        case ActionMasteryKind::ReflexParry:
            if (arch == ClassArchetype::AgileDuelist || arch == ClassArchetype::MartialVanguard) starter = 1;
            break;
        case ActionMasteryKind::HeavyWeaponMomentum:
            if (race == CharacterRace::Orc || race == CharacterRace::HalfDragon) starter = 1;
            if (arch == ClassArchetype::FuryBreaker || arch == ClassArchetype::HeavyBastion) starter = std::max(starter, 1);
            break;
        case ActionMasteryKind::QuickFootwork:
            if (race == CharacterRace::SemiWolf || race == CharacterRace::SemiBird || race == CharacterRace::SemiCat) starter = 1;
            if (arch == ClassArchetype::ShadowAssassin || arch == ClassArchetype::AgileDuelist) starter = std::max(starter, 1);
            break;
        case ActionMasteryKind::FieldFirstAid:
            if (race == CharacterRace::Aasimar) starter = 1;
            if (arch == ClassArchetype::SacredSupport || arch == ClassArchetype::AlchemistArtificer) starter = std::max(starter, 2);
            break;
        case ActionMasteryKind::WildernessForaging:
            if (race == CharacterRace::Elf || race == CharacterRace::SemiLizard || race == CharacterRace::SemiWolf) starter = 1;
            if (arch == ClassArchetype::MarksmanTracker) starter = std::max(starter, 1);
            break;
        case ActionMasteryKind::NightInstinct:
            if (race == CharacterRace::DarkElf || race == CharacterRace::Vampire || race == CharacterRace::Demon) starter = 2;
            else if (race == CharacterRace::MinerKobold || race == CharacterRace::Tiefling) starter = 1;
            if (arch == ClassArchetype::ShadowAssassin) starter = std::max(starter, 1);
            break;
        case ActionMasteryKind::TacticalFlanking:
            if (race == CharacterRace::SemiWolf || race == CharacterRace::SemiDog) starter = 1;
            if (arch == ClassArchetype::FieldTacticianSupport || arch == ClassArchetype::MartialVanguard) starter = std::max(starter, 1);
            break;
        case ActionMasteryKind::SpellwardInstinct:
            if (race == CharacterRace::Dwarf || race == CharacterRace::HalfDragon || race == CharacterRace::Demon) starter = 1;
            if (arch == ClassArchetype::SpellbladeHybrid) starter = std::max(starter, 1);
            break;
        case ActionMasteryKind::TrapSense:
            if (race == CharacterRace::MinerKobold || race == CharacterRace::Gnome || race == CharacterRace::Halfling) starter = 1;
            if (arch == ClassArchetype::OpportunistRogue) starter = std::max(starter, 2);
            break;
        case ActionMasteryKind::ArtisanEye:
            if (race == CharacterRace::Dwarf || race == CharacterRace::ForgeAutomaton || race == CharacterRace::Gnome) starter = 1;
            if (arch == ClassArchetype::GuildArtisan || arch == ClassArchetype::AlchemistArtificer) starter = std::max(starter, 2);
            break;
        case ActionMasteryKind::CrowdDiplomacy:
            if (race == CharacterRace::Human || race == CharacterRace::Kitsune || race == CharacterRace::SemiHuman) starter = 1;
            if (arch == ClassArchetype::FieldTacticianSupport) starter = std::max(starter, 1);
            break;
        case ActionMasteryKind::MonsterAnatomyReading:
            if (race == CharacterRace::ScholarSkeleton || race == CharacterRace::SemiLizard) starter = 1;
            if (arch == ClassArchetype::MarksmanTracker || arch == ClassArchetype::ShadowAssassin) starter = std::max(starter, 1);
            break;
    }
    return std::clamp(starter, 0, 2);
}

int ActionMasterySystem::rankFor(const Player& player, ActionMasteryKind kind)
{
    return std::min(MaxRank, std::max(innateStarterRankFor(player, kind), rankForPracticeCount(practiceCount(player, kind))));
}

bool ActionMasterySystem::hasRank5Signature(const Player& player, ActionMasteryKind kind)
{
    return rankFor(player, kind) >= MaxRank;
}

ActionMasteryProgress ActionMasterySystem::progressFor(const Player& player, ActionMasteryKind kind)
{
    ActionMasteryProgress p;
    p.kind = kind;
    p.id = idFor(kind);
    p.displayName = displayNameFor(kind);
    p.description = descriptionFor(kind);
    p.practiceCount = practiceCount(player, kind);
    p.rank = rankFor(player, kind);
    p.nextRankPracticeRequired = p.rank < MaxRank ? practiceRequiredForRank(p.rank + 1) : practiceRequiredForRank(MaxRank);
    p.currentEffectSummary = effectSummaryFor(kind, p.rank);
    p.rank5SignaturePerk = rank5SignaturePerkFor(kind);
    return p;
}

std::vector<ActionMasteryProgress> ActionMasterySystem::allProgress(const Player& player)
{
    std::vector<ActionMasteryProgress> result;
    result.reserve(allKinds().size());
    for (ActionMasteryKind kind : allKinds())
    {
        result.push_back(progressFor(player, kind));
    }
    return result;
}

std::string ActionMasterySystem::recordPractice(Player& player, ActionMasteryKind kind, int amount)
{
    if (amount <= 0) return "";
    const int beforeRank = rankFor(player, kind);

    player.recordCanonicalEvent(
        "maitrise_action",
        idFor(kind),
        displayNameFor(kind) + " (pratique accumulée)",
        amount
    );

    const int afterRank = rankFor(player, kind);
    if (afterRank > beforeRank)
    {
        const std::string passiveId = "action_mastery_" + idFor(kind);
        player.unlockPassiveSkill(
            passiveId,
            displayNameFor(kind) + " (rang " + std::to_string(afterRank) + ")",
            true
        );
        std::string msg = "Maîtrise organique progressée : " + displayNameFor(kind)
            + " passe au rang " + std::to_string(afterRank) + "/" + std::to_string(MaxRank)
            + " (" + effectSummaryFor(kind, afterRank) + ")";
        if (afterRank >= 2)
        {
            player.grantTitle("Mémoire musculaire");
        }
        int rank2Count = 0;
        int rank5Count = 0;
        for (ActionMasteryKind k : allKinds())
        {
            const int r = rankFor(player, k);
            if (r >= 2) ++rank2Count;
            if (r >= MaxRank) ++rank5Count;
        }
        if (rank2Count >= 6)
        {
            player.grantTitle("Couteau suisse vivant");
        }
        if (afterRank >= 3)
        {
            const auto& attrs = player.getAttributes();
            bool compensatesWeakStat = false;
            switch (kind)
            {
                case ActionMasteryKind::DetailObservation:
                case ActionMasteryKind::WildernessForaging:
                case ActionMasteryKind::FieldFirstAid:
                case ActionMasteryKind::TrapSense:
                case ActionMasteryKind::NightInstinct:
                    compensatesWeakStat = attrs.getWisdom() <= 9;
                    break;
                case ActionMasteryKind::CounterBargaining:
                    compensatesWeakStat = attrs.getCharisma() <= 9;
                    break;
                case ActionMasteryKind::AcrobaticEvasion:
                case ActionMasteryKind::InstinctiveAim:
                case ActionMasteryKind::QuickFootwork:
                    compensatesWeakStat = attrs.getDexterity() <= 9;
                    break;
                case ActionMasteryKind::ReflexParry:
                    compensatesWeakStat = attrs.getStrength() <= 9;
                    break;
                case ActionMasteryKind::ArtisanEye:
                    compensatesWeakStat = attrs.getIntelligence() <= 9;
                    break;
                default:
                    break;
            }
            if (compensatesWeakStat)
            {
                player.grantTitle("Les chiffres ne font pas tout");
            }
        }
        if (afterRank >= 4)
        {
            if (kind == ActionMasteryKind::DetailObservation && player.getAttributes().getWisdom() <= 9)
            {
                player.grantTitle("Pas besoin de cerveau quand on a l'habitude");
            }
            else if (kind == ActionMasteryKind::CounterBargaining && player.getAttributes().getCharisma() <= 9)
            {
                player.grantTitle("Pas besoin de cerveau quand on a l'habitude");
            }
        }
        if (afterRank >= MaxRank)
        {
            player.grantTitle("Maître du geste pur");
            switch (kind)
            {
                case ActionMasteryKind::AcrobaticEvasion: player.grantTitle("Danseur entre les lames"); break;
                case ActionMasteryKind::ReflexParry: player.grantTitle("Contre-Uno en acier"); break;
                case ActionMasteryKind::InstinctiveAim: player.grantTitle("Dans le mille les yeux fermés"); break;
                case ActionMasteryKind::FieldFirstAid: player.grantTitle("Ambulancier de donjon"); break;
                case ActionMasteryKind::QuickFootwork: player.grantTitle("Premier servi, premier frappé"); break;
                case ActionMasteryKind::NightInstinct: player.grantTitle("Pas besoin de bougie"); break;
                case ActionMasteryKind::TrapSense: player.grantTitle("Coupeur de fil rouge"); break;
                case ActionMasteryKind::ArtisanEye: player.grantTitle("L'arme dure plus longtemps que les ennemis"); break;
                case ActionMasteryKind::WildernessForaging: player.grantTitle("Jamais bredouille"); break;
                default: break;
            }
            if (rank5Count >= 5)
            {
                player.grantTitle("Encyclopédie vivante du terrain");
            }
            msg += " — " + rank5SignaturePerkFor(kind);
        }
        return msg;
    }
    return "";
}

int ActionMasterySystem::detailObservationVigilanceBonusPercent(const Player& player)
{
    static const int bonuses[] = {0, 2, 5, 8, 12, 16};
    return bonuses[std::clamp(rankFor(player, ActionMasteryKind::DetailObservation), 0, MaxRank)];
}

int ActionMasterySystem::acrobaticEvasionArmorClassBonus(const Player& player)
{
    static const int acBonus[] = {0, 0, 1, 2, 3, 4};
    const int rank = std::clamp(rankFor(player, ActionMasteryKind::AcrobaticEvasion), 0, MaxRank);
    if (rank <= 0) return 0;
    if (DndSystem::armorDexterityPenalty(player) >= 2)
    {
        return std::max(0, acBonus[rank] - 2);
    }
    if (player.hasEquippedArmor() && !player.hasBossEquipmentSeal()
        && !player.getEquippedArmor().isBroken()
        && player.getEquippedArmor().getType() == ArmorType::Plate)
    {
        return std::min(1, acBonus[rank]);
    }
    return acBonus[rank];
}

int ActionMasterySystem::acrobaticEvasionEscapeBonusPercent(const Player& player)
{
    static const int escBonus[] = {0, 2, 5, 8, 11, 15};
    return escBonus[std::clamp(rankFor(player, ActionMasteryKind::AcrobaticEvasion), 0, MaxRank)];
}

int ActionMasterySystem::instinctiveAimAccuracyBonus(const Player& player)
{
    static const int accBonus[] = {0, 1, 1, 2, 3, 4};
    return accBonus[std::clamp(rankFor(player, ActionMasteryKind::InstinctiveAim), 0, MaxRank)];
}

int ActionMasterySystem::instinctiveAimWeakpointDamageBonus(const Player& player)
{
    static const int dmgBonus[] = {0, 0, 1, 2, 3, 4};
    return dmgBonus[std::clamp(rankFor(player, ActionMasteryKind::InstinctiveAim), 0, MaxRank)];
}

int ActionMasterySystem::counterBargainingBuyDiscountPercent(const Player& player)
{
    static const int pct[] = {0, 1, 2, 3, 4, 5};
    return pct[std::clamp(rankFor(player, ActionMasteryKind::CounterBargaining), 0, MaxRank)];
}

int ActionMasterySystem::counterBargainingSellBonusPercent(const Player& player)
{
    static const int pct[] = {0, 1, 2, 3, 4, 5};
    return pct[std::clamp(rankFor(player, ActionMasteryKind::CounterBargaining), 0, MaxRank)];
}

int ActionMasterySystem::arcaneFocusAttackBonus(const Player& player)
{
    static const int acc[] = {0, 1, 1, 2, 3, 4};
    return acc[std::clamp(rankFor(player, ActionMasteryKind::ArcaneFocus), 0, MaxRank)];
}

int ActionMasterySystem::arcaneFocusDamageBonus(const Player& player)
{
    static const int dmg[] = {0, 0, 1, 2, 3, 4};
    return dmg[std::clamp(rankFor(player, ActionMasteryKind::ArcaneFocus), 0, MaxRank)];
}

int ActionMasterySystem::battlefieldGritPhysicalReductionPercent(const Player& player)
{
    static const int red[] = {0, 1, 2, 3, 4, 5};
    return red[std::clamp(rankFor(player, ActionMasteryKind::BattlefieldGrit), 0, MaxRank)];
}

int ActionMasterySystem::reflexParryDefenseArmorClassBonus(const Player& player)
{
    if (!player.isInDefensePosture()) return 0;
    static const int acDef[] = {0, 1, 1, 2, 2, 3};
    return acDef[std::clamp(rankFor(player, ActionMasteryKind::ReflexParry), 0, MaxRank)];
}

int ActionMasterySystem::reflexParryCounterDamageBonus(const Player& player)
{
    static const int riposte[] = {0, 1, 2, 3, 4, 5};
    return riposte[std::clamp(rankFor(player, ActionMasteryKind::ReflexParry), 0, MaxRank)];
}

int ActionMasterySystem::heavyWeaponMomentumDamageBonus(const Player& player)
{
    static const int dmg[] = {0, 1, 2, 3, 4, 6};
    return dmg[std::clamp(rankFor(player, ActionMasteryKind::HeavyWeaponMomentum), 0, MaxRank)];
}

int ActionMasterySystem::quickFootworkInitiativeBonus(const Player& player)
{
    static const int init[] = {0, 1, 2, 3, 4, 6};
    return init[std::clamp(rankFor(player, ActionMasteryKind::QuickFootwork), 0, MaxRank)];
}

int ActionMasterySystem::fieldFirstAidHealBonusPercent(const Player& player)
{
    static const int pct[] = {0, 4, 8, 13, 18, 25};
    return pct[std::clamp(rankFor(player, ActionMasteryKind::FieldFirstAid), 0, MaxRank)];
}

int ActionMasterySystem::wildernessForagingBonusPercent(const Player& player)
{
    static const int pct[] = {0, 5, 10, 15, 20, 28};
    return pct[std::clamp(rankFor(player, ActionMasteryKind::WildernessForaging), 0, MaxRank)];
}

int ActionMasterySystem::nightInstinctPenaltyMitigation(const Player& player)
{
    static const int mit[] = {0, 1, 1, 2, 2, 3};
    return mit[std::clamp(rankFor(player, ActionMasteryKind::NightInstinct), 0, MaxRank)];
}

int ActionMasterySystem::tacticalFlankingAllyDamageBonus(const Player& player, int activeAlliesCount)
{
    if (activeAlliesCount <= 0) return 0;
    static const int dmg[] = {0, 1, 2, 3, 4, 5};
    return dmg[std::clamp(rankFor(player, ActionMasteryKind::TacticalFlanking), 0, MaxRank)];
}

int ActionMasterySystem::spellwardMagicReductionPercent(const Player& player)
{
    static const int red[] = {0, 2, 4, 6, 8, 12};
    return red[std::clamp(rankFor(player, ActionMasteryKind::SpellwardInstinct), 0, MaxRank)];
}

int ActionMasterySystem::trapSenseAvoidanceBonusPercent(const Player& player)
{
    static const int pct[] = {0, 4, 8, 13, 18, 25};
    return pct[std::clamp(rankFor(player, ActionMasteryKind::TrapSense), 0, MaxRank)];
}

int ActionMasterySystem::artisanEyeDurabilitySavePercent(const Player& player)
{
    static const int pct[] = {0, 4, 8, 12, 16, 22};
    return pct[std::clamp(rankFor(player, ActionMasteryKind::ArtisanEye), 0, MaxRank)];
}

int ActionMasterySystem::crowdDiplomacyReputationBonusPercent(const Player& player)
{
    static const int pct[] = {0, 3, 6, 10, 14, 20};
    return pct[std::clamp(rankFor(player, ActionMasteryKind::CrowdDiplomacy), 0, MaxRank)];
}

int ActionMasterySystem::monsterAnatomyCritBonusPercent(const Player& player)
{
    static const int pct[] = {0, 1, 2, 3, 4, 6};
    return pct[std::clamp(rankFor(player, ActionMasteryKind::MonsterAnatomyReading), 0, MaxRank)];
}

std::vector<std::string> ActionMasterySystem::buildSummaryLines(const Player& player)
{
    std::vector<std::string> lines;
    bool anyStarted = false;
    for (const ActionMasteryProgress& p : allProgress(player))
    {
        if (p.practiceCount <= 0 && p.rank <= 0) continue;
        anyStarted = true;
        std::string line = "- " + p.displayName + " : rang " + std::to_string(p.rank) + "/" + std::to_string(MaxRank);
        if (p.practiceCount == 0 && p.rank > 0)
        {
            line += " (affinité innée au départ)";
        }
        else if (p.rank < MaxRank)
        {
            line += " (" + std::to_string(p.practiceCount) + "/" + std::to_string(p.nextRankPracticeRequired) + " pratiques)";
        }
        else
        {
            line += " (maîtrise maximale — " + p.rank5SignaturePerk + ")";
        }
        if (p.rank > 0)
        {
            line += " | " + p.currentEffectSummary;
        }
        lines.push_back(line);
    }
    if (!anyStarted)
    {
        lines.push_back("18 maîtrises organiques d'action disponibles : elles se débloquent au départ selon ta race/classe ou automatiquement à force de pratiquer.");
    }
    return lines;
}
