// EN: AccountCharacterEchoSystem.cpp implements read-only living mirror echoes with level-synchronized causal milestones.
// FR: AccountCharacterEchoSystem.cpp implémente les échos vivants (lecture seule) avec chronologie causale par niveau.

#include "world/AccountCharacterEchoSystem.hpp"

#include "character/RaceCatalog.hpp"
#include "class_system/ClassCatalog.hpp"
#include "combat/group/AdventurerRecruitPoolSystem.hpp"
#include "combat/modes/pvp/AIPvpMode.hpp"
#include "core/Console.hpp"
#include "core/Random.hpp"
#include "core/TextUtils.hpp"
#include "economy/shop/DynamicGearAndBlueprintSystem.hpp"
#include "interface/TerminalInterface.hpp"
#include "interface/menu/common/MessageScreen.hpp"
#include "interface/model/MenuScreen.hpp"
#include "progression/ActionMasterySystem.hpp"
#include "progression/DndSystem.hpp"
#include "save/SaveManager.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace
{
    std::string sanitizeEchoKey(const std::string& name)
    {
        std::string out;
        for (unsigned char c : name)
        {
            if (std::isalnum(c))
            {
                out.push_back(static_cast<char>(std::tolower(c)));
            }
            else if (c == ' ' || c == '-' || c == '_')
            {
                if (!out.empty() && out.back() != '_') out.push_back('_');
            }
        }
        if (out.empty()) out = "voyageur";
        return "acct_echo_" + out;
    }

    std::string safeAccountFilePrefix(const std::string& accountName)
    {
        std::string safe;
        for (unsigned char c : accountName)
        {
            if (std::isalnum(c) || c == '_' || c == '-')
            {
                safe.push_back(static_cast<char>(c));
            }
            else if (c == ' ')
            {
                safe.push_back('_');
            }
        }
        if (safe.empty()) safe = "account";
        return safe + "__";
    }

    const PlayerJournalRecord* findRecord(const Player& player, const std::string& category, const std::string& key)
    {
        for (const PlayerJournalRecord& rec : player.getCanonicalJournalRecords())
        {
            if (rec.category == category && rec.key == key) return &rec;
        }
        return nullptr;
    }

    std::string extractTagValue(const std::string& label, const std::string& field, const std::string& fallback)
    {
        const std::string token = field + "=";
        const std::size_t pos = label.find(token);
        if (pos == std::string::npos) return fallback;
        const std::size_t start = pos + token.size();
        const std::size_t end = label.find(" | ", start);
        if (end == std::string::npos) return label.substr(start);
        return label.substr(start, end - start);
    }

    int extractIntTag(const std::string& label, const std::string& field, int fallback)
    {
        const std::string raw = extractTagValue(label, field, "");
        if (raw.empty()) return fallback;
        try { return std::stoi(raw); } catch (...) { return fallback; }
    }

    // Minimal read-only JSON field readers (strictly read-only, tolerant of optional whitespace after ':')
    std::string readJsonStringField(const std::string& json, const std::string& field, const std::string& fallback = "")
    {
        const std::string key = "\"" + field + "\"";
        std::size_t pos = json.find(key);
        while (pos != std::string::npos)
        {
            std::size_t idx = pos + key.size();
            while (idx < json.size() && (json[idx] == ' ' || json[idx] == '\t')) ++idx;
            if (idx < json.size() && json[idx] == ':')
            {
                ++idx;
                while (idx < json.size() && (json[idx] == ' ' || json[idx] == '\t')) ++idx;
                if (idx < json.size() && json[idx] == '"')
                {
                    ++idx;
                    std::string value;
                    for (std::size_t i = idx; i < json.size(); ++i)
                    {
                        if (json[i] == '\\' && i + 1 < json.size())
                        {
                            value.push_back(json[i + 1]);
                            ++i;
                            continue;
                        }
                        if (json[i] == '"') break;
                        value.push_back(json[i]);
                    }
                    return value;
                }
            }
            pos = json.find(key, pos + key.size());
        }
        return fallback;
    }

    int readJsonIntField(const std::string& json, const std::string& field, int fallback = 0)
    {
        const std::string key = "\"" + field + "\"";
        std::size_t pos = json.find(key);
        while (pos != std::string::npos)
        {
            std::size_t idx = pos + key.size();
            while (idx < json.size() && (json[idx] == ' ' || json[idx] == '\t')) ++idx;
            if (idx < json.size() && json[idx] == ':')
            {
                ++idx;
                while (idx < json.size() && (json[idx] == ' ' || json[idx] == '\t')) ++idx;
                std::size_t end = idx;
                if (end < json.size() && json[end] == '-') ++end;
                while (end < json.size() && std::isdigit(static_cast<unsigned char>(json[end]))) ++end;
                if (end > idx)
                {
                    try { return std::stoi(json.substr(idx, end - idx)); } catch (...) { return fallback; }
                }
            }
            pos = json.find(key, pos + key.size());
        }
        return fallback;
    }

    bool readJsonBoolField(const std::string& json, const std::string& field, bool fallback = false)
    {
        const std::string key = "\"" + field + "\"";
        std::size_t pos = json.find(key);
        while (pos != std::string::npos)
        {
            std::size_t idx = pos + key.size();
            while (idx < json.size() && (json[idx] == ' ' || json[idx] == '\t')) ++idx;
            if (idx < json.size() && json[idx] == ':')
            {
                ++idx;
                while (idx < json.size() && (json[idx] == ' ' || json[idx] == '\t')) ++idx;
                const std::string tail = json.substr(idx, 8);
                if (tail.rfind("true", 0) == 0) return true;
                if (tail.rfind("false", 0) == 0) return false;
            }
            pos = json.find(key, pos + key.size());
        }
        return fallback;
    }

    struct SourceSaveMilestones
    {
        std::string characterName;
        std::string raceName;
        std::string className;
        std::string visualPresentation;
        int level = 1;
        bool clone = false;
        bool altered = false;

        bool hasEvolved = false;
        int evolutionLevel = 25;
        std::string baseClassName;
        std::string evolvedClassName;

        std::string spouseName;
        int marriageLevel = 30;
        int bossKills = 0;
        bool fromDeadFolder = false;
    };

    bool readSourceSaveMilestones(const std::string& path, bool fromDeadFolder, SourceSaveMilestones& out)
    {
        std::ifstream in(path);
        if (!in) return false;
        std::ostringstream ss;
        ss << in.rdbuf();
        const std::string content = ss.str();
        if (content.empty()) return false;

        out.fromDeadFolder = fromDeadFolder;
        out.characterName = readJsonStringField(content, "characterName", "");
        if (out.characterName.empty()) out.characterName = readJsonStringField(content, "name", "");
        if (out.characterName.empty()) return false;

        out.raceName = readJsonStringField(content, "race", "Humain");
        out.className = readJsonStringField(content, "class", "Voyageur");
        out.visualPresentation = readJsonStringField(content, "visualPresentation", "Non précisé");
        out.level = std::max(1, readJsonIntField(content, "level", 1));
        out.clone = readJsonBoolField(content, "clone", false);
        out.altered = readJsonBoolField(content, "altered", false);
        out.spouseName = readJsonStringField(content, "homeNpcSpouseName", "");
        out.bossKills = std::max(0, readJsonIntField(content, "bossesKilled", 0));

        out.baseClassName = out.className;
        out.evolvedClassName = "";

        // Inspect canonical journal entry for "evolution_classe" (read-only)
        const std::size_t evoPos = content.find("\"evolution_classe\"");
        if (evoPos != std::string::npos)
        {
            const std::size_t sliceEnd = std::min(content.size(), evoPos + 320);
            const std::string slice = content.substr(evoPos, sliceEnd - evoPos);
            const std::string label = readJsonStringField(slice, "label", "");
            out.hasEvolved = true;
            out.evolutionLevel = std::clamp(extractIntTag(label, "level", 25), 25, 255);
            const std::size_t arrow = label.find(" -> ");
            if (arrow != std::string::npos)
            {
                out.baseClassName = label.substr(0, arrow);
                std::string rhs = label.substr(arrow + 4);
                const std::size_t pipe = rhs.find(" | ");
                if (pipe != std::string::npos) rhs = rhs.substr(0, pipe);
                if (!rhs.empty()) out.evolvedClassName = rhs;
            }
            if (out.evolvedClassName.empty()) out.evolvedClassName = out.className;
        }

        // Inspect canonical journal entry for marriage level if spouse exists
        if (!out.spouseName.empty())
        {
            const std::size_t spPos = content.find("\"spouse_id\"");
            if (spPos != std::string::npos)
            {
                const std::size_t sliceEnd = std::min(content.size(), spPos + 260);
                const std::string slice = content.substr(spPos, sliceEnd - spPos);
                const std::string label = readJsonStringField(slice, "label", "");
                out.marriageLevel = std::clamp(extractIntTag(label, "level", 30), 25, 255);
            }
        }

        return true;
    }

    CharacterRace resolveRaceByText(const std::string& raceName)
    {
        const std::string needle = TextUtils::toLowerUtf8(raceName);
        for (CharacterRace r : RaceCatalog::getPlayableRaces())
        {
            if (TextUtils::toLowerUtf8(characterRaceToText(r)) == needle)
            {
                return r;
            }
        }
        return CharacterRace::Human;
    }

    NpcGenderPresentation inferGenderFromPresentation(const std::string& visualPresentation)
    {
        const std::string low = TextUtils::toLowerUtf8(visualPresentation);
        if (low.find("femme") != std::string::npos || low.find("féminin") != std::string::npos || low.find("feminin") != std::string::npos)
        {
            return NpcGenderPresentation::Female;
        }
        if (low.find("homme") != std::string::npos || low.find("masculin") != std::string::npos)
        {
            return NpcGenderPresentation::Male;
        }
        return NpcGenderPresentation::NonBinary;
    }

    std::string accountNameForPlayer(const Player& player)
    {
        if (!player.getCurrentOwnerAccountName().empty()) return player.getCurrentOwnerAccountName();
        return player.getCreatorAccountName();
    }

    std::string mirrorGearSummaryFor(int mirrorLevel, const std::string& className)
    {
        const int tier = DynamicGearAndBlueprintSystem::tierForPlayerLevel(mirrorLevel);
        const std::string roman = DynamicGearAndBlueprintSystem::tierRomanLabel(tier);
        const AdventurerArchetype arch = AdventurerRecruitPoolSystem::inferArchetypeForClassName(className);
        if (arch == AdventurerArchetype::ArcaneCaster) return "Bâton & tenue arcanique [Palier " + roman + "]";
        if (arch == AdventurerArchetype::RangedScout) return "Arc & manteau d'éclaireur [Palier " + roman + "]";
        if (arch == AdventurerArchetype::MeleeStriker) return "Lames agiles & cuir souple [Palier " + roman + "]";
        if (arch == AdventurerArchetype::SupportHealer) return "Sceptre & cotte de soutien [Palier " + roman + "]";
        return "Arme de ligne & harnois [Palier " + roman + "]";
    }

    std::uint32_t stableEchoHash(const std::string& input)
    {
        std::uint32_t h = 2166136261u;
        for (unsigned char c : input)
        {
            h ^= static_cast<std::uint32_t>(c);
            h *= 16777619u;
        }
        return h;
    }

    std::vector<SourceSaveMilestones> readAllAccountCandidateSaves(const std::string& account)
    {
        std::vector<SourceSaveMilestones> results;
        const std::vector<CharacterSaveSummary> playable = SaveManager::listPlayableCharacters(account);
        for (const CharacterSaveSummary& s : playable)
        {
            SourceSaveMilestones m;
            if (readSourceSaveMilestones(s.path, false, m))
            {
                results.push_back(std::move(m));
            }
        }

        // Also scan dead/ folder read-only for fallen heroes (level 15+) so their younger echo can still live & later deliver a farewell!
        const std::string deadDir = "assets/saves/characters/dead";
        const std::string prefix = safeAccountFilePrefix(account);
        std::error_code ec;
        if (std::filesystem::exists(deadDir, ec))
        {
            for (const auto& entry : std::filesystem::directory_iterator(deadDir, ec))
            {
                if (!entry.is_regular_file() || entry.path().extension() != ".json") continue;
                const std::string fn = entry.path().filename().string();
                if (fn.rfind(prefix, 0) != 0) continue;
                SourceSaveMilestones m;
                if (readSourceSaveMilestones(entry.path().string(), true, m))
                {
                    if (m.level >= AccountCharacterEchoSystem::LegendThresholdLevel)
                    {
                        results.push_back(std::move(m));
                    }
                }
            }
        }

        std::sort(results.begin(), results.end(), [](const SourceSaveMilestones& a, const SourceSaveMilestones& b) {
            return a.characterName < b.characterName;
        });
        return results;
    }
}

bool AccountCharacterEchoSystem::areEchoesEnabled(const Player& player)
{
    const PlayerJournalRecord* rec = findRecord(player, "preferences_sociales", "account_echoes");
    if (rec == nullptr) return true; // ON by default
    return extractTagValue(rec->label, "enabled", "1") != "0";
}

void AccountCharacterEchoSystem::setEchoesEnabled(Player& player, bool enabled)
{
    player.recordCanonicalEvent(
        "preferences_sociales",
        "account_echoes",
        std::string("enabled=") + (enabled ? "1" : "0"),
        1
    );
}

std::string AccountCharacterEchoSystem::echoesSettingLabel(const Player& player)
{
    return areEchoesEnabled(player) ? "Activé (ON)" : "Désactivé (OFF)";
}

std::vector<AccountEchoProfile> AccountCharacterEchoSystem::eligibleEchoesFor(const Player& player)
{
    std::vector<AccountEchoProfile> echoes;
    if (!areEchoesEnabled(player)) return echoes;

    const std::string account = accountNameForPlayer(player);
    if (account.empty()) return echoes;

    const std::vector<SourceSaveMilestones> sources = readAllAccountCandidateSaves(account);
    for (const SourceSaveMilestones& s : sources)
    {
        if (s.characterName.empty() || s.characterName == player.getName()) continue;
        if (s.clone || s.altered) continue;

        const std::string echoId = sanitizeEchoKey(s.characterName);
        const PlayerJournalRecord* metRec = findRecord(player, "echos_compte_rencontres", echoId);
        const bool alreadyMet = (metRec != nullptr && metRec->count > 0);
        const bool withinWindow = std::abs(s.level - player.getLevel()) <= LevelWindowDelta;
        const bool isKnownLegend = s.level >= LegendThresholdLevel;

        if (!withinWindow && !isKnownLegend && !alreadyMet)
        {
            continue;
        }

        AccountEchoProfile p;
        p.echoId = echoId;
        p.characterName = s.characterName;
        p.raceName = s.raceName.empty() ? "Humain" : s.raceName;
        p.race = resolveRaceByText(p.raceName);
        p.sourceBaseClassName = s.baseClassName.empty() ? "Voyageur" : s.baseClassName;
        p.sourceEvolvedClassName = s.evolvedClassName;
        p.visualPresentation = s.visualPresentation;
        p.sourceSaveLevel = std::max(1, s.level);
        p.sourceHasEvolved = s.hasEvolved;
        p.sourceEvolutionLevel = s.evolutionLevel;
        p.sourceBossKills = s.bossKills;
        p.sourceSpouseName = s.spouseName;
        p.sourceMarriageLevel = s.marriageLevel;
        p.sourceDiedPermanently = s.fromDeadFolder;
        p.sourceDeathLevel = s.fromDeadFolder ? s.level : 0;

        // Level-adapted mirror progression (NEVER alters the real save!):
        // If player is low level (e.g. L4) while the real save is L47, the echo meets you near your level (L4-6)
        // and grows alongside you so it experiences its evolution (e.g. L35) and fate at the right moment!
        if (s.level > player.getLevel() + LevelWindowDelta)
        {
            p.mirrorLevel = std::clamp(player.getLevel() + 1, 1, s.level);
        }
        else if (alreadyMet)
        {
            // Once met, the echo can grow alongside the player's journey (even outpacing its real save -> paradox lock!)
            p.mirrorLevel = std::clamp(std::max(p.sourceSaveLevel, player.getLevel()), 1, 255);
        }
        else
        {
            p.mirrorLevel = p.sourceSaveLevel;
        }

        // 1. Causal Class Evolution Rule:
        // - If real character evolved at level E (e.g. 35), echo evolves ONLY once mirrorLevel >= E!
        // - If echo outpaces its real counterpart (mirrorLevel >= 25) while real character has NOT evolved yet,
        //   its evolution is mysteriously blocked until the real character evolves!
        if (p.sourceHasEvolved && !p.sourceEvolvedClassName.empty())
        {
            if (p.mirrorLevel >= p.sourceEvolutionLevel)
            {
                p.className = p.sourceEvolvedClassName;
                p.evolutionActiveNow = true;
            }
            else
            {
                p.className = p.sourceBaseClassName;
                p.evolutionActiveNow = false;
            }
        }
        else
        {
            p.className = p.sourceBaseClassName;
            p.evolutionActiveNow = false;
            if (p.mirrorLevel >= 25)
            {
                p.evolutionLockedByParadox = true;
            }
        }

        p.alreadyMet = alreadyMet;
        p.retainedInTeam = player.getCanonicalJournalRecordCount("pnj_recrutables_retenus", p.characterName) > 0;
        p.inSocialCircle = player.getCanonicalJournalRecordCount("echos_compte_social", p.echoId) > 0;
        const bool hasDuelHistory = player.getCanonicalJournalRecordCount("echos_compte_duels", p.echoId) > 0;
        // Only a deep bond or observed real stats (duel, team recruit, or social circle) locks the echo's timeline alive.
        // A brief tavern chat without knowing its true stats lets rumors of its lvl-75 fall arrive early ("Wait, I met a lvl 75 legend?!")!
        const bool hasKnownStatsOrDeepBond = p.retainedInTeam || p.inSocialCircle || hasDuelHistory;

        // 2. Causal Death & Foreshadowed Farewell Rule (for fallen heroes in dead/):
        if (p.sourceDiedPermanently && p.sourceDeathLevel >= LegendThresholdLevel)
        {
            const int omenWindow = std::clamp(p.sourceDeathLevel / 10, 2, 6);
            const int earlyFarewellMargin = std::clamp(p.sourceDeathLevel / 25, 1, 3);
            p.omenStartLevel = std::max(LegendThresholdLevel, p.sourceDeathLevel - omenWindow);
            p.farewellLevel = std::max(p.omenStartLevel + 1, p.sourceDeathLevel - earlyFarewellMargin);

            if (!hasKnownStatsOrDeepBond || p.mirrorLevel >= p.farewellLevel)
            {
                p.fatePhase = EchoFatePhase::Departed;
            }
            else if (p.mirrorLevel >= p.omenStartLevel)
            {
                p.fatePhase = EchoFatePhase::OmenWarning;
            }
            else
            {
                p.fatePhase = EchoFatePhase::Alive;
            }
        }

        p.mirrorGearSummary = mirrorGearSummaryFor(p.mirrorLevel, p.className);

        // 3. Multiverse Romance / Betrayal Check:
        // If current player is romantically close/married to this echo, and the real character married someone else
        // (once mirrorLevel reaches the marriage milestone window), trigger a juicy RP confrontation!
        const bool playerBondedWithEcho =
            (HomeLifeAndRomanceSystem::affinityWith(player, p.echoId) >= 2)
            || (player.getHomeState().npcSpouseName == p.characterName);
        const bool betrayalAlreadyResolved =
            player.getCanonicalJournalRecordCount("echo_compte_tromperie", p.echoId) > 0;
        if (playerBondedWithEcho
            && !p.sourceSpouseName.empty()
            && p.sourceSpouseName != player.getName()
            && p.mirrorLevel >= std::max(25, p.sourceMarriageLevel - 2)
            && !betrayalAlreadyResolved)
        {
            p.betrayalConflictActive = true;
        }

        if (p.fatePhase == EchoFatePhase::Departed)
        {
            p.eligibilityReason = "Dernier souvenir RP (destin accompli vers niv. " + std::to_string(p.farewellLevel) + ")";
        }
        else if (p.fatePhase == EchoFatePhase::OmenWarning)
        {
            p.eligibilityReason = "Présage sombre (approche de son heure, niv. " + std::to_string(p.mirrorLevel) + ")";
        }
        else if (alreadyMet)
        {
            p.eligibilityReason = "Déjà croisé dans ce monde (évolue à ton rythme)";
        }
        else if (withinWindow && isKnownLegend)
        {
            p.eligibilityReason = "Même tranche de niveau (±3) & renommée (niv. 15+)";
        }
        else if (isKnownLegend)
        {
            p.eligibilityReason = "Renommée établie (adapté à ton niveau : niv. miroir " + std::to_string(p.mirrorLevel) + ")";
        }
        else
        {
            p.eligibilityReason = "Même tranche de niveau (±" + std::to_string(LevelWindowDelta) + ")";
        }

        echoes.push_back(std::move(p));
    }

    return echoes;
}

std::string AccountCharacterEchoSystem::dailyEncounterHeadline(const Player& player)
{
    const std::vector<AccountEchoProfile> echoes = eligibleEchoesFor(player);
    if (echoes.empty()) return "";

    const std::string seed = player.getName() + "|echo_day|" + player.getCurrentCityId() + "|" + std::to_string(player.getWorldDaysElapsed());
    const std::size_t idx = stableEchoHash(seed) % echoes.size();
    const AccountEchoProfile& e = echoes[idx];
    if (e.fatePhase == EchoFatePhase::Departed)
    {
        return "Un voyageur te remet une lettre scellée portant la signature familière de " + e.characterName + " (dernier souvenir RP).";
    }
    if (e.betrayalConflictActive)
    {
        return "Rumeur troublante en salle : on murmure que " + e.characterName + " porterait déjà la Bague de Lien de " + e.sourceSpouseName + " ailleurs…";
    }
    return "Visage familier en salle : " + e.characterName + " (" + e.raceName + " / " + e.className
        + ", niv. miroir " + std::to_string(e.mirrorLevel) + ") fait escale ici aujourd'hui.";
}

Player AccountCharacterEchoSystem::buildMirrorCombatant(const Player& currentPlayer, const AccountEchoProfile& echo)
{
    Player mirror(echo.characterName, ClassCatalog::createClassByName(echo.className));
    mirror.setRace(echo.race);

    const int targetLevel = std::clamp(echo.mirrorLevel, 1, 255);
    if (targetLevel > 1)
    {
        mirror.setLoadedProgress(targetLevel, 0, targetLevel * 20);
        const int tier = DynamicGearAndBlueprintSystem::tierForPlayerLevel(targetLevel);
        DndAttributes attrs;
        const int mainStat = std::clamp(12 + tier * 2, 12, 32);
        const int offStat = std::clamp(11 + tier, 11, 24);
        const AdventurerArchetype arch = AdventurerRecruitPoolSystem::inferArchetypeForClassName(echo.className);
        if (arch == AdventurerArchetype::ArcaneCaster) attrs.setValues(offStat, offStat, offStat, mainStat, mainStat - 2, offStat);
        else if (arch == AdventurerArchetype::RangedScout || arch == AdventurerArchetype::MeleeStriker) attrs.setValues(offStat, mainStat, offStat, offStat, offStat, offStat);
        else if (arch == AdventurerArchetype::SupportHealer) attrs.setValues(offStat, offStat, offStat + 2, offStat, mainStat, mainStat - 2);
        else attrs.setValues(mainStat, offStat, mainStat - 1, offStat, offStat, offStat);
        mirror.setLoadedAttributes(attrs, 0);

        std::string wpnSuffix = "sword";
        std::string armSuffix = "medium";
        if (arch == AdventurerArchetype::ArcaneCaster) { wpnSuffix = "staff"; armSuffix = "light"; }
        else if (arch == AdventurerArchetype::RangedScout) { wpnSuffix = "bow"; armSuffix = "light"; }
        else if (arch == AdventurerArchetype::MeleeStriker) { wpnSuffix = "dagger"; armSuffix = "light"; }
        else if (arch == AdventurerArchetype::Frontline) { wpnSuffix = "sword"; armSuffix = "heavy"; }

        Weapon mirrorWpn;
        if (DynamicGearAndBlueprintSystem::tryCreateDynamicWeapon("dyn_wpn_t" + std::to_string(tier) + "_" + wpnSuffix, mirrorWpn))
        {
            mirror.getInventory().addWeapon(mirrorWpn);
            mirror.equipWeapon(mirror.getInventory().getWeaponCount() - 1);
        }
        Armor mirrorArm;
        if (DynamicGearAndBlueprintSystem::tryCreateDynamicArmor("dyn_arm_t" + std::to_string(tier) + "_" + armSuffix, mirrorArm))
        {
            mirror.getInventory().addArmor(mirrorArm);
            mirror.equipArmor(mirror.getInventory().getArmorCount() - 1);
        }
    }

    mirror.setCurrentCityId(currentPlayer.getCurrentCityId());
    mirror.heal(mirror.getMaxHp());
    mirror.restoreManaToFull();
    return mirror;
}

bool AccountCharacterEchoSystem::recordEchoEncounter(
    Player& player,
    const AccountEchoProfile& echo,
    std::vector<std::string>& outLines
)
{
    if (echo.fatePhase == EchoFatePhase::Departed)
    {
        return collectEchoFarewellMemory(player, echo, outLines);
    }

    const bool firstTime = !echo.alreadyMet;
    player.recordCanonicalEvent(
        "echos_compte_rencontres",
        echo.echoId,
        "name=" + echo.characterName + " | class=" + echo.className + " | level=" + std::to_string(echo.mirrorLevel),
        1
    );
    ActionMasterySystem::recordPractice(player, ActionMasteryKind::CrowdDiplomacy, 1);

    if (firstTime)
    {
        outLines.push_back("Tu croises le regard de " + echo.characterName + " (" + echo.raceName + " / " + echo.className + ") — une drôle d'impression de déjà vu t'envahit.");
        outLines.push_back("« Tiens, on dirait qu'on partage la même étoile sur ces routes… »");
        outLines.push_back("Équipement observé dans ce monde : " + echo.mirrorGearSummary + " (niveau miroir " + std::to_string(echo.mirrorLevel) + ").");
    }
    else
    {
        outLines.push_back("Tu retrouves " + echo.characterName + " autour d'une table pour échanger vos récits de route.");
        outLines.push_back("Dans ce monde, son niveau miroir est désormais " + std::to_string(echo.mirrorLevel) + " (" + echo.mirrorGearSummary + ").");
    }

    if (echo.evolutionActiveNow)
    {
        outLines.push_back("Éveil accompli : " + echo.characterName + " porte désormais la vocation évoluée de " + echo.className + " (synchronisée dès le niv. " + std::to_string(echo.sourceEvolutionLevel) + ").");
    }
    else if (echo.evolutionLockedByParadox)
    {
        if ((stableEchoHash(echo.echoId + "|lock_style") % 2u) == 0u)
        {
            outLines.push_back("Refus d'éveil : « Même si tu me l'ordonnais aujourd'hui, je refuse de forcer mon éveil… je ne me sens tout simplement pas encore prêt(e). »");
        }
        else
        {
            outLines.push_back("Mystère causal : « J'ai beau m'entraîner, mon éveil de classe reste inexplicablement bloqué… comme si mon propre destin attendait encore un choix ailleurs. »");
        }
        outLines.push_back("(Indice RP : fais évoluer la classe du vrai personnage " + echo.characterName + " pour que son écho se sente enfin prêt !)");
    }

    if (echo.sourceBossKills > 0 && echo.mirrorLevel >= 12)
    {
        outLines.push_back("Renommée : des récits de ses " + std::to_string(echo.sourceBossKills) + " grand(s) combat(s) de boss circulent jusqu'ici.");
    }

    if (echo.fatePhase == EchoFatePhase::OmenWarning)
    {
        outLines.push_back("Présage sombre : " + echo.characterName + " baisse les yeux un instant : « J'ai un drôle de pressentiment sur la suite de ma route… garde nos souvenirs précieusement si jamais je disparais bientôt. »");
    }

    if (echo.betrayalConflictActive)
    {
        outLines.push_back("Tension inattendue : tu surprends une rumeur affirmant que " + echo.characterName + " serait déjà marié(e) à " + echo.sourceSpouseName + " dans une autre vie…");
    }

    return true;
}

void AccountCharacterEchoSystem::recordFriendlyDuelCompleted(
    Player& player,
    const AccountEchoProfile& echo
)
{
    player.recordCanonicalEvent(
        "echos_compte_duels",
        echo.echoId,
        "Duel amical contre " + echo.characterName,
        1
    );
}

bool AccountCharacterEchoSystem::retainEchoAsTeamMember(
    Player& player,
    const AccountEchoProfile& echo,
    std::vector<std::string>& outLines,
    std::string& reason
)
{
    if (echo.fatePhase == EchoFatePhase::Departed)
    {
        reason = echo.characterName + " a déjà tiré sa révérence dans cette chronologie : il ne reste que ses derniers souvenirs.";
        return false;
    }
    if (player.getCanonicalJournalRecordCount("pnj_recrutables_retenus", echo.characterName) > 0)
    {
        reason = echo.characterName + " figure déjà dans tes profils retenus pour l'équipe.";
        return false;
    }
    if (!AdventurerRecruitPoolSystem::canEnableTeamSearch(player))
    {
        reason = "Le recrutement d'équipe se débloque à partir du niveau "
            + std::to_string(AdventurerRecruitPoolSystem::MinLevelForTeamSearch)
            + " (niveau actuel : " + std::to_string(player.getLevel()) + ").";
        return false;
    }

    const int fairSalary = std::max(120, 95 + echo.mirrorLevel * 12);
    const std::string label = echo.characterName
        + " | classe=" + echo.className
        + " | niveau=" + std::to_string(echo.mirrorLevel)
        + " | salaire=" + std::to_string(fairSalary)
        + " | profil_seulement=1";
    player.recordCanonicalEvent("pnj_recrutables_retenus", echo.characterName, label, 1);
    player.recordCanonicalEvent("echos_compte_recrutes", echo.echoId, echo.characterName, 1);
    player.recordCanonicalEvent(
        "echos_compte_rencontres",
        echo.echoId,
        "name=" + echo.characterName + " | class=" + echo.className + " | level=" + std::to_string(echo.mirrorLevel),
        1
    );

    outLines.push_back(echo.characterName + " (" + echo.className + ", niv. miroir " + std::to_string(echo.mirrorLevel) + ") accepte de rejoindre ton registre d'équipe !");
    outLines.push_back("Salaire hebdomadaire équitable : " + std::to_string(fairSalary) + " PC (identique aux recrues de guilde).");
    outLines.push_back("Sa progression dans ton groupe reste 100 % isolée de sa sauvegarde personnelle.");
    outLines.push_back("Engage-le/la depuis Équipe -> Engager un profil retenu.");
    reason = echo.characterName + " ajouté(e) à tes profils retenus !";
    return true;
}

bool AccountCharacterEchoSystem::addEchoToSocialCircle(
    Player& player,
    const AccountEchoProfile& echo,
    std::vector<std::string>& outLines,
    std::string& reason
)
{
    if (echo.fatePhase == EchoFatePhase::Departed)
    {
        reason = echo.characterName + " a déjà disparu de cette chronologie.";
        return false;
    }
    if (player.getCanonicalJournalRecordCount("echos_compte_social", echo.echoId) > 0)
    {
        reason = echo.characterName + " figure déjà dans tes Rencontres en ville & Relations.";
        return false;
    }

    const std::string cityId = player.getCurrentCityId().empty() ? "valebrume" : player.getCurrentCityId();
    const std::string meta = "name=" + echo.characterName
        + " | race=" + echo.raceName
        + " | class=" + echo.className
        + " | pres=" + (echo.visualPresentation.empty() ? "Non précisé" : echo.visualPresentation)
        + " | city=" + cityId;

    player.recordCanonicalEvent("echos_compte_social", echo.echoId, meta, 1);
    player.recordCanonicalEvent(
        "echos_compte_rencontres",
        echo.echoId,
        "name=" + echo.characterName + " | class=" + echo.className + " | level=" + std::to_string(echo.mirrorLevel),
        1
    );

    outLines.push_back(echo.characterName + " fait désormais partie de ton cercle de relations en ville !");
    outLines.push_back("Tu peux passer du temps ensemble, développer votre affinité (et même tenter la romance/foyer dès les paliers requis) via [92] Rencontres en ville & Relations.");
    reason = echo.characterName + " ajouté(e) aux relations locales.";
    return true;
}

bool AccountCharacterEchoSystem::resolveMultiverseBetrayalScene(
    Player& player,
    const AccountEchoProfile& echo,
    int choiceCode,
    std::vector<std::string>& outLines
)
{
    if (!echo.betrayalConflictActive) return false;

    player.recordCanonicalEvent(
        "echo_compte_tromperie",
        echo.echoId,
        "Confrontation multivers (" + echo.characterName + " / " + echo.sourceSpouseName + ")",
        1
    );

    outLines.push_back("Tu confrontes " + echo.characterName + " au sujet des rumeurs parlant d'une Bague de Lien partagée avec " + echo.sourceSpouseName + ".");
    if (choiceCode == 1)
    {
        outLines.push_back("« Ce n'est pas la même vie… ici, c'est avec toi que j'avance. » Tu choisis de pardonner ce paradoxe temporel.");
    }
    else if (choiceCode == 2)
    {
        outLines.push_back("La confiance est brisée : tu mets fin à votre histoire dans ce monde sans détour.");
        if (player.getHomeState().npcSpouseName == echo.characterName)
        {
            std::vector<std::string> divLines;
            std::string divReason;
            HomeLifeAndRomanceSystem::divorceSpouse(player, divLines, divReason);
            outLines.insert(outLines.end(), divLines.begin(), divLines.end());
        }
    }
    else
    {
        outLines.push_back("Vous éclatez de rire devant l'absurdité de la situation : « C'est technique, se faire tromper par sa propre sauvegarde… »");
    }
    outLines.push_back("Trophée secret débloqué : Pris(e) la main dans le multivers !");
    return true;
}

bool AccountCharacterEchoSystem::collectEchoFarewellMemory(
    Player& player,
    const AccountEchoProfile& echo,
    std::vector<std::string>& outLines
)
{
    player.recordCanonicalEvent(
        "echos_compte_adieu",
        echo.echoId,
        "Dernier souvenir de " + echo.characterName + " (destin vers niv. " + std::to_string(echo.sourceDeathLevel) + ")",
        1
    );
    player.recordCanonicalEvent(
        "echos_compte_rencontres",
        echo.echoId,
        "name=" + echo.characterName + " | class=" + echo.className + " | level=" + std::to_string(echo.mirrorLevel),
        1
    );

    outLines.push_back("DERNIER SOUVENIR — " + echo.characterName);
    if (echo.alreadyMet && !echo.retainedInTeam && !echo.inSocialCircle
        && player.getCanonicalJournalRecordCount("echos_compte_duels", echo.echoId) == 0
        && player.getLevel() + 10 < echo.sourceDeathLevel)
    {
        outLines.push_back("Les rumeurs de la taverne te glacent d'un coup : ce visage discret que tu avais croisé sans connaître sa vraie force était en réalité une légende de niveau "
            + std::to_string(echo.sourceDeathLevel) + " !");
    }
    outLines.push_back("L'écho de " + echo.characterName + " a atteint l'heure fatidique de son destin dans cette chronologie (mort réelle niv. " + std::to_string(echo.sourceDeathLevel) + ").");
    outLines.push_back("Un aubergiste te remet une lettre laissée à ton nom :");
    outLines.push_back("« Si tu lis ces lignes, c'est que nos chemins se sont séparés avant le dernier combat. Continue d'avancer pour nous deux. »");
    if (echo.sourceBossKills > 0)
    {
        outLines.push_back("Son nom reste gravé pour ses " + std::to_string(echo.sourceBossKills) + " victoire(s) face aux grands boss.");
    }
    outLines.push_back("Trophée débloqué : Dernier adieu d'un écho.");
    return true;
}

bool AccountCharacterEchoSystem::isAccountEchoNpcId(const std::string& npcId)
{
    return npcId.rfind("acct_echo_", 0) == 0;
}

bool AccountCharacterEchoSystem::buildRomanceProfileForEcho(
    const Player& player,
    const std::string& npcId,
    RomanceableNpcProfile& outProfile
)
{
    if (!isAccountEchoNpcId(npcId)) return false;
    const PlayerJournalRecord* rec = findRecord(player, "echos_compte_social", npcId);
    if (rec == nullptr || rec->count <= 0) return false;

    outProfile = RomanceableNpcProfile{};
    outProfile.id = npcId;
    outProfile.name = extractTagValue(rec->label, "name", "Voyageur familier");
    outProfile.cityId = extractTagValue(rec->label, "city", player.getCurrentCityId().empty() ? "valebrume" : player.getCurrentCityId());
    outProfile.profession = "Aventurier familier (" + extractTagValue(rec->label, "class", "Voyageur") + ")";
    outProfile.race = resolveRaceByText(extractTagValue(rec->label, "race", "Humain"));
    outProfile.gender = inferGenderFromPresentation(extractTagValue(rec->label, "pres", ""));
    outProfile.orientation = NpcRomanticOrientation::Pansexual;
    outProfile.racialPolicy = NpcRacialPreferencePolicy::OpenToAll;
    outProfile.dailyTradeIncomeCopper = 22;
    outProfile.personalityLine = "Un visage étrangement familier issu de tes propres chroniques : complice, curieux et toujours sur la même longueur d'onde.";
    outProfile.minPlayerLevel = 0;
    outProfile.procedural = true;
    return true;
}

std::vector<RomanceableNpcProfile> AccountCharacterEchoSystem::socialEchoNpcsFor(const Player& player)
{
    std::vector<RomanceableNpcProfile> out;
    if (!areEchoesEnabled(player)) return out;
    for (const PlayerJournalRecord& rec : player.getCanonicalJournalRecords())
    {
        if (rec.category != "echos_compte_social" || rec.count <= 0) continue;
        RomanceableNpcProfile prof;
        if (buildRomanceProfileForEcho(player, rec.key, prof))
        {
            out.push_back(std::move(prof));
        }
    }
    return out;
}

void AccountCharacterEchoSystem::openAccountEchoMenu(Player& player, Random& random)
{
    while (true)
    {
        if (!areEchoesEnabled(player))
        {
            MessageScreen::show(
                "VISAGES FAMILIERS DÉSACTIVÉS",
                "world.account_echo.disabled",
                {
                    "Les rencontres avec les autres personnages de ton compte sont désactivées dans les Paramètres.",
                    "Tu peux les réactiver à tout moment depuis Paramètres -> Échos du compte."
                },
                false
            );
            return;
        }

        const std::vector<AccountEchoProfile> echoes = eligibleEchoesFor(player);
        MenuScreen screen("VISAGES FAMILIERS (ÉCHOS DU COMPTE)", "world.account_echo.menu");
        screen.addLine("Autres personnages de ton compte croisés en miroir (lecture seule : leurs vraies sauvegardes ne sont jamais modifiées).");
        screen.addLine("Chronologie adaptée : leurs évolutions, exploits et destins suivent le niveau auquel ils les ont vécus.");
        screen.addBackOption("Retour", "world.account_echo.back");

        if (echoes.empty())
        {
            screen.addLine("");
            screen.addLine("Aucun autre personnage de ton compte ne correspond encore à ces critères dans cette région.");
            screen.addLine("Crée ou fais progresser un autre personnage (tranche ±3 niveaux ou niveau 15+) pour le croiser ici !");
            TerminalInterface::askMenuChoiceFromOptions(screen, "Choix invalide.");
            Console::clear();
            return;
        }

        for (std::size_t i = 0; i < echoes.size(); ++i)
        {
            const AccountEchoProfile& e = echoes[i];
            std::string tags;
            if (e.fatePhase == EchoFatePhase::Departed) tags += " [Dernier souvenir]";
            else if (e.fatePhase == EchoFatePhase::OmenWarning) tags += " [Présage sombre]";
            if (e.evolutionLockedByParadox) tags += " [Éveil bloqué]";
            else if (e.evolutionActiveNow) tags += " [Éveillé]";
            if (e.betrayalConflictActive) tags += " [Rumeur de couple !]";
            if (e.retainedInTeam) tags += " [Équipe]";
            if (e.inSocialCircle) tags += " [Relations]";
            screen.addOption(
                static_cast<int>(i + 1),
                e.characterName + " — " + e.raceName + " / " + e.className + " (niv. miroir " + std::to_string(e.mirrorLevel) + ")" + tags,
                e.eligibilityReason + " | " + e.mirrorGearSummary,
                true,
                "world.account_echo.pick." + e.echoId
            );
        }

        const int pick = TerminalInterface::askMenuChoiceFromOptions(screen, "Choix invalide.");
        Console::clear();
        if (pick <= 0 || pick > static_cast<int>(echoes.size())) return;

        const AccountEchoProfile selected = echoes[static_cast<std::size_t>(pick - 1)];
        if (selected.fatePhase == EchoFatePhase::Departed)
        {
            std::vector<std::string> lines;
            collectEchoFarewellMemory(player, selected, lines);
            MessageScreen::show("DERNIER SOUVENIR — " + selected.characterName, "world.account_echo.farewell", lines, false);
            continue;
        }

        MenuScreen act("RENCONTRE — " + selected.characterName, "world.account_echo.actions");
        act.addLine(selected.characterName + " | " + selected.raceName + " / " + selected.className + " | Niveau miroir : " + std::to_string(selected.mirrorLevel));
        act.addLine("Équipement miroir : " + selected.mirrorGearSummary + ".");
        act.addLine("Origine : " + selected.eligibilityReason + " (sa vraie sauvegarde reste intacte).");
        if (selected.evolutionLockedByParadox)
        {
            act.addLine("Éveil de classe bloqué par un mystère causal (débloqué dès que le vrai personnage accomplit son éveil).");
        }
        act.addBackOption("Retour", "world.account_echo.actions.back");
        act.addOption(1, "Discuter et échanger vos nouvelles (RP)", "Créer ou approfondir le lien dans ce monde.", true, "world.account_echo.talk");
        act.addOption(2, "Duel amical contre son IA (1v1)", "Combat d'entraînement sans mort définitive ni perte d'objet.", true, "world.account_echo.duel");
        act.addOption(3,
            selected.retainedInTeam ? "Déjà dans tes profils d'équipe" : "Proposer de rejoindre ton équipe miroir",
            "Mêmes règles et salaire qu'une recrue normale (niv. 15+ requis).",
            !selected.retainedInTeam,
            "world.account_echo.recruit");
        act.addOption(4,
            selected.inSocialCircle ? "Déjà dans tes Rencontres & Relations" : "Ajouter à tes Rencontres en ville & Relations",
            "Permet amitié, rendez-vous, Bague de Lien et foyer (sans modifier sa vraie save).",
            !selected.inSocialCircle,
            "world.account_echo.social");
        if (selected.betrayalConflictActive)
        {
            act.addOption(5,
                "Confronter sur la rumeur de couple (" + selected.sourceSpouseName + ")",
                "Son autre vie mentionne une Bague de Lien avec " + selected.sourceSpouseName + " !",
                true,
                "world.account_echo.betrayal");
        }
        if (selected.evolutionLockedByParadox)
        {
            act.addOption(6,
                "Lui ordonner de passer son Éveil de classe maintenant",
                "Tenter de pousser l'écho à évoluer alors que le vrai personnage ne l'a pas encore fait.",
                true,
                "world.account_echo.push_evolution");
        }

        const int aChoice = TerminalInterface::askMenuChoiceFromOptions(act, "Choix invalide.");
        Console::clear();
        if (aChoice == 0) continue;

        if (aChoice == 1)
        {
            std::vector<std::string> lines;
            recordEchoEncounter(player, selected, lines);
            MessageScreen::show("ÉCHANGE AVEC " + selected.characterName, "world.account_echo.talk.result", lines, false);
        }
        else if (aChoice == 2)
        {
            std::vector<std::string> introLines;
            recordEchoEncounter(player, selected, introLines);
            MessageScreen::show("DUEL AMICAL — " + selected.characterName, "world.account_echo.duel.intro", {
                selected.characterName + " sourit et se met en garde : « Voyons ce que tu vaux vraiment ! »",
                "Règle : duel amical 1v1 joué par l'IA miroir (aucune mort définitive, aucun objet perdu)."
            }, false);
            Player aiMirror = buildMirrorCombatant(player, selected);
            AIPvpMode::runFriendlyDuelAgainst(player, aiMirror, random);
            recordFriendlyDuelCompleted(player, selected);
        }
        else if (aChoice == 3)
        {
            std::vector<std::string> lines;
            std::string reason;
            if (!retainEchoAsTeamMember(player, selected, lines, reason)) lines.push_back(reason);
            MessageScreen::show("ÉQUIPE MIROIR", "world.account_echo.recruit.result", lines, false);
        }
        else if (aChoice == 4)
        {
            std::vector<std::string> lines;
            std::string reason;
            if (!addEchoToSocialCircle(player, selected, lines, reason)) lines.push_back(reason);
            MessageScreen::show("RELATIONS LOCALES", "world.account_echo.social.result", lines, false);
        }
        else if (aChoice == 5 && selected.betrayalConflictActive)
        {
            MenuScreen conf("PARADOXE AMOUREUX — " + selected.characterName, "world.account_echo.betrayal.choice");
            conf.addLine("Des rumeurs racontent que dans son autre vie, " + selected.characterName + " s'est marié(e) à " + selected.sourceSpouseName + ".");
            conf.addBackOption("Laisser passer pour l'instant", "world.account_echo.betrayal.back");
            conf.addOption(1, "Pardonner ce paradoxe multivers", "Deux vies différentes, deux histoires différentes.", true, "world.account_echo.betrayal.forgive");
            conf.addOption(2, "Rompre le lien ici", "Mettre fin à votre histoire (et au mariage éventuel dans cette partie).", true, "world.account_echo.betrayal.breakup");
            conf.addOption(3, "En rire ensemble", "« Se faire tromper par sa propre sauvegarde, c'est fort quand même. »", true, "world.account_echo.betrayal.laugh");
            const int bPick = TerminalInterface::askMenuChoiceFromOptions(conf, "Choix invalide.");
            Console::clear();
            if (bPick >= 1 && bPick <= 3)
            {
                std::vector<std::string> bLines;
                resolveMultiverseBetrayalScene(player, selected, bPick, bLines);
                MessageScreen::show("PARADOXE AMOUREUX", "world.account_echo.betrayal.done", bLines, false);
            }
        }
        else if (aChoice == 6 && selected.evolutionLockedByParadox)
        {
            player.recordCanonicalEvent("echo_compte_refus_eveil", selected.echoId, selected.characterName, 1);
            MessageScreen::show("REFUS D'ÉVEIL", "world.account_echo.push_evolution.refused", {
                selected.characterName + " secoue fermement la tête malgré ton insistance :",
                "« Non. Même sous tes ordres, je ne forcerai pas mon éveil de classe aujourd'hui — je ne me sens pas encore prêt(e). »",
                "Quelque chose dans sa propre destinée retient encore ce passage (accompli automatiquement dès que le vrai personnage " + selected.characterName + " réussit son Éveil de classe).",
                "Trophée secret débloqué : C'est pas toi qui décides !"
            }, false);
        }
    }
}
