// EN: PantheonDatabase.cpp provides logical, non-omniscient deity knowledge per character and subtle local church ambiance.
// FR: PantheonDatabase.cpp gère la connaissance logique et non-omnisciente des divinités par personnage et l'ambiance des églises locales.

#include "lore/PantheonDatabase.hpp"

#include "character/CharacterRace.hpp"
#include "class_system/ClassPowerPackSystem.hpp"
#include "entity/Player.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
    struct BaseDeityCatalogEntry
    {
        std::string id;
        std::string name;
        std::string domain;
        std::string shortNote;
    };

    const std::vector<BaseDeityCatalogEntry>& baseCatalog()
    {
        // EN: Kept intentionally concise and spoiler-free; unknown or secret entities are never exposed here.
        // FR: Volontairement sobre et sans spoilers ; les entités inconnues ou secrètes ne sont jamais exposées ici.
        static const std::vector<BaseDeityCatalogEntry> catalog = {
            {"orimaru", "Orimaru", "Ordre", "Divinité de l'ordre couramment évoquée dans les chapelles de village."},
            {"ariel_numaios", "Ariel & Numaios", "Lumière", "Figures de la lumière invoquées dans certains sanctuaires et rites de soin."},
            {"hitogami", "Hitogami", "Humains", "Figure répandue dans les récits et proverbes humains."},
            {"lamilis", "Lamilis", "Nature", "Déesse de la nature surtout connue des fées, des bois anciens et de certains elfes."},
            {"thamarys", "Thamarys", "Dragons", "Figure draconique presque toujours connue des lignées draconiques."},
            {"lymerie", "Lymerie", "Connaissance", "Déesse du savoir évoquée dans les archives, ateliers érudits et bibliothèques."},
            {"boros", "Boros", "Guerre", "Figure guerrière citée dans les arènes et traditions martiales."},
            {"thanasia", "Thanasia", "Mort", "Déesse de la mort évoquée discrètement dans les rites funéraires."},
            {"valerios", "Valerios", "Vie", "Dieu de la vie invoqué par certains guérisseurs."},
            {"luna", "Luna", "Lune", "Demi-déesse nocturne dont les statues veillent sur plusieurs routes de nuit."},
            {"ignis", "Ignis", "Soleil", "Demi-dieu solaire connu dans les chants et bénédictions de route."},
            {"lyknir", "Lyknir", "Meute", "Figure liée aux loups et aux meutes, connue surtout des peuples proches des forêts sombres."},
            {"protector_desert", "Le Protecteur", "Désert antique", "Figure vénérée publiquement dans les cités du Royaume Protecteur."},
            {"elymaree", "Elymarée", "Océan", "Esprit océanique surtout connu sur les côtes et à Palentopia."},
            {"gorvald", "Gorvald", "Roi Orc", "Figure majeure des récits orques."},
            {"grinka", "Grinka", "Reine Gobeline", "Nom bien connu chez les gobelins et les marchands méfiants."},
            {"serana", "Serana", "Reine Vampire", "Nom évoqué avec prudence dans les lignées vampiriques."},
            {"azelanos", "Azelanos", "Roi Démon", "Figure redoutée connue des démons et de rares érudits."}
        };
        return catalog;
    }

    const BaseDeityCatalogEntry* findBaseEntry(const std::string& id)
    {
        for (const BaseDeityCatalogEntry& entry : baseCatalog())
        {
            if (entry.id == id)
            {
                return &entry;
            }
        }
        return nullptr;
    }

    void addIfMissing(
        std::vector<PantheonDeityEntry>& out,
        const std::string& id,
        const std::string& origin
    )
    {
        for (const PantheonDeityEntry& existing : out)
        {
            if (existing.id == id)
            {
                return;
            }
        }

        const BaseDeityCatalogEntry* base = findBaseEntry(id);
        if (base == nullptr)
        {
            return;
        }

        out.push_back({base->id, base->name, base->domain, origin, base->shortNote});
    }
}

std::vector<PantheonDeityEntry> PantheonDatabase::knownDeitiesForPlayer(const Player& player)
{
    std::vector<PantheonDeityEntry> known;

    // 1. Common everyday knowledge in starting mortal lands (very limited by default).
    addIfMissing(known, "orimaru", "Notoriété courante");

    // 2. Logical origin knowledge based on race (e.g. HalfDragon -> Thamarys, Fairy/Elf -> Lamilis, etc.).
    switch (player.getRace())
    {
        case CharacterRace::Human:
            addIfMissing(known, "hitogami", "Culture humaine");
            addIfMissing(known, "ariel_numaios", "Chapelles locales");
            break;
        case CharacterRace::HalfDragon:
            addIfMissing(known, "thamarys", "Mémoire draconique");
            break;
        case CharacterRace::Fairy:
        case CharacterRace::Elf:
            addIfMissing(known, "lamilis", "Tradition naturelle");
            break;
        case CharacterRace::Orc:
            addIfMissing(known, "boros", "Tradition guerrière");
            addIfMissing(known, "gorvald", "Récits orques");
            break;
        case CharacterRace::CounterGoblin:
            addIfMissing(known, "grinka", "Récits gobelins");
            break;
        case CharacterRace::Vampire:
            addIfMissing(known, "thanasia", "Lignée nocturne");
            addIfMissing(known, "serana", "Récits vampiriques");
            break;
        case CharacterRace::Demon:
            addIfMissing(known, "azelanos", "Origine démoniaque");
            break;
        case CharacterRace::SemiWolf:
        case CharacterRace::SemiDog:
            addIfMissing(known, "lyknir", "Légendes de meute");
            break;
        case CharacterRace::Aasimar:
            addIfMissing(known, "ariel_numaios", "Affinité lumineuse");
            addIfMissing(known, "ignis", "Chants solaires");
            break;
        case CharacterRace::ForgeAutomaton:
        case CharacterRace::ScholarSkeleton:
        case CharacterRace::Gnome:
        case CharacterRace::Dwarf:
            addIfMissing(known, "lymerie", "Archives et ateliers");
            break;
        case CharacterRace::DarkElf:
            addIfMissing(known, "luna", "Routes nocturnes");
            break;
        default:
            break;
    }

    // 3. Class-specific baseline knowledge (sacred / scholarly backgrounds know a bit more).
    const ClassArchetype archetype = ClassPowerPackSystem::resolveArchetype(player.getType());
    if (archetype == ClassArchetype::SacredSupport)
    {
        addIfMissing(known, "ariel_numaios", "Formation cléricale");
        addIfMissing(known, "valerios", "Rites de soin");
    }
    else if (archetype == ClassArchetype::ArcaneElementalist)
    {
        addIfMissing(known, "lymerie", "Études arcaniques");
    }

    // 4. Current visited city naturally exposes its local prominent cult (1 figure max).
    const std::string cityId = player.getCurrentCityId();
    if (cityId == "oasis_protecteur") addIfMissing(known, "protector_desert", "Présence au Royaume Protecteur");
    else if (cityId == "umbra_noctis") addIfMissing(known, "luna", "Statues d'Umbra Noctis");
    else if (cityId == "palentopia") addIfMissing(known, "elymaree", "Sanctuaires de Palentopia");
    else if (cityId == "fleche_lymerie") addIfMissing(known, "lymerie", "Flèche de Lymerie");

    // 5. Explicit knowledge learned via dialogues, travel, or research in the player's canonical journal.
    for (const PlayerJournalRecord& record : player.getCanonicalJournalRecords())
    {
        if (record.category == "connaissances_divinites" && record.count > 0)
        {
            addIfMissing(known, record.key, record.label.empty() ? "Découvert en jeu" : record.label);
        }
    }

    return known;
}

bool PantheonDatabase::playerKnowsDeity(const Player& player, const std::string& deityId)
{
    const std::vector<PantheonDeityEntry> known = knownDeitiesForPlayer(player);
    return std::any_of(known.begin(), known.end(), [&](const PantheonDeityEntry& entry) {
        return entry.id == deityId;
    });
}

void PantheonDatabase::recordDeityDiscovery(Player& player, const std::string& deityId, const std::string& sourceLabel)
{
    if (findBaseEntry(deityId) == nullptr)
    {
        return;
    }

    player.recordCanonicalEvent(
        "connaissances_divinites",
        deityId,
        sourceLabel.empty() ? "Entendu en jeu" : sourceLabel,
        1
    );
}

std::string PantheonDatabase::localChurchDevotionLine(const std::string& cityId)
{
    if (cityId == "oasis_protecteur")
    {
        return "Culte local : ici, les prières et les effigies s'adressent surtout au Protecteur du désert.";
    }
    if (cityId == "umbra_noctis")
    {
        return "Culte local : quelques cierges discrets brûlent devant une statue de Luna ; le reste se murmure à voix basse.";
    }
    if (cityId == "palentopia")
    {
        return "Culte local : les chants d'eau rendent hommage à Elymarée, avec quelques niches dédiées au savoir nain.";
    }
    if (cityId == "fleche_lymerie")
    {
        return "Culte local : le sanctuaire met surtout en avant Lymerie, tout en tolérant d'autres prières calmes.";
    }
    if (cityId == "bastion_pyrite")
    {
        return "Culte local : les petites chapelles hors capitale s'accrochent prudemment à l'Ordre, loin des grands temples sombres.";
    }
    if (cityId == "karak_nain")
    {
        return "Culte local : les halls nains honorent surtout l'Ordre, les forges ancestrales et la Connaissance.";
    }

    return "Culte local : cette chapelle de province prie surtout Orimaru (l'Ordre), parfois accompagné d'un cierge pour la Lumière.";
}
