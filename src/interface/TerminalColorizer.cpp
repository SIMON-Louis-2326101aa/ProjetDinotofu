// EN: TerminalColorizer.cpp implements semantic ANSI coloring for RPG keywords, HP ratio gradients, values, monster families, and player/ally/enemy names.
// FR: TerminalColorizer.cpp implémente la coloration ANSI sémantique des mots-clés RPG, dégradé PV, valeurs, familles de monstres et noms joueur/alliés/ennemis.

#include "interface/TerminalColorizer.hpp"

#include "core/Console.hpp"
#include "core/TextUtils.hpp"
#include "core/UiLocalizationSystem.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <string>
#include <vector>

namespace
{
    // Restores normal-weight bright white foreground without clearing the active theme background (black or combat dark-red).
    constexpr const char* kFgReset = "\033[22;97m";
    constexpr const char* kHealAnsi = "\033[1;92m";
    constexpr const char* kDamageAnsi = "\033[1;91m";
    constexpr const char* kOrangeAnsi = "\033[1;38;5;208m";
    constexpr const char* kDefenseAnsi = "\033[1;94m";
    constexpr const char* kManaAnsi = "\033[1;95m";
    constexpr const char* kGoldXpAnsi = "\033[1;93m";
    constexpr const char* kAllyAnsi = "\033[1;38;5;75m";
    constexpr const char* kAllyAltAnsi = "\033[1;38;5;81m";
    constexpr const char* kEnemyAnsi = "\033[1;91m";
    constexpr const char* kItemEquipAnsi = "\033[1;38;5;215m";
    constexpr const char* kMaterialAnsi = "\033[1;38;5;115m";
    constexpr const char* kConsumableAnsi = "\033[1;38;5;147m";
    constexpr const char* kMorningAnsi = "\033[1;38;5;222m";
    constexpr const char* kNoonAnsi = "\033[1;93m";
    constexpr const char* kAfternoonAnsi = "\033[1;38;5;214m";
    constexpr const char* kEveningAnsi = "\033[1;38;5;176m";
    constexpr const char* kNightAnsi = "\033[1;38;5;105m";

    std::string gPlayerColorId = "cyan";
    std::string gPlayerName;
    // Active allies only (Cobaye / Jean-Michel Test kept friendly in tutorial/combat; Hestia & recruits only when in team).
    std::vector<std::string> gAllyNames = {"Jean-Michel Test", "Cobaye", "cobaye"};
    std::vector<std::string> gEnemyNames;
    TerminalColorContext gActiveContext = TerminalColorContext::General;

    struct Span
    {
        std::size_t start = 0;
        std::size_t end = 0;
        int priority = 0; // higher wins on overlap
        std::string ansi;
    };

    bool isWordCharByte(unsigned char c)
    {
        if (std::isalnum(c) != 0 || c == '_') return true;
        return c >= 0x80;
    }

    bool hasWordBoundaries(const std::string& text, std::size_t start, std::size_t len)
    {
        if (len == 0 || start + len > text.size()) return false;
        if (start > 0 && isWordCharByte(static_cast<unsigned char>(text[start - 1]))) return false;
        const std::size_t end = start + len;
        if (end < text.size() && isWordCharByte(static_cast<unsigned char>(text[end]))) return false;
        return true;
    }

    bool isBuiltInFriendlyName(const std::string& name)
    {
        const std::string low = TextUtils::toLowerUtf8(name);
        return low.find("cobaye") != std::string::npos
            || low.find("jean-michel test") != std::string::npos;
    }

    // Continuous 24-bit TrueColor RGB gradient for HP ratio:
    // 100% green (46,224,96) -> 60% orange (255,165,32) -> 30% red (245,56,56) -> 0% deep red (175,24,24).
    std::string hpRatioColor(long long currentHp, long long maxHp)
    {
        if (maxHp <= 0) return "\033[1;38;2;46;224;96m";
        const long long pct = std::clamp<long long>((currentHp * 100LL) / maxHp, 0LL, 100LL);

        auto lerpChannel = [](int a, int b, long long num, long long den) -> int {
            return static_cast<int>(a + ((b - a) * num) / den);
        };

        int r = 46, g = 224, b = 96;
        if (pct >= 60)
        {
            const long long num = 100 - pct; // 0..40
            r = lerpChannel(46, 255, num, 40);
            g = lerpChannel(224, 165, num, 40);
            b = lerpChannel(96, 32, num, 40);
        }
        else if (pct >= 30)
        {
            const long long num = 60 - pct; // 0..30
            r = lerpChannel(255, 245, num, 30);
            g = lerpChannel(165, 56, num, 30);
            b = lerpChannel(32, 56, num, 30);
        }
        else
        {
            const long long num = 30 - pct; // 0..30
            r = lerpChannel(245, 175, num, 30);
            g = lerpChannel(56, 24, num, 30);
            b = lerpChannel(56, 24, num, 30);
        }

        return "\033[1;38;2;" + std::to_string(r) + ";" + std::to_string(g) + ";" + std::to_string(b) + "m";
    }

    std::string normalizeColorId(std::string id)
    {
        std::transform(id.begin(), id.end(), id.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        for (const PlayerColorOption& opt : TerminalColorizer::availablePlayerColors())
        {
            if (opt.id == id) return id;
        }
        return "cyan";
    }

    void addExactEntitySpans(
        const std::string& text,
        const std::string& name,
        const std::string& ansi,
        int priority,
        std::vector<Span>& spans
    )
    {
        if (name.size() < 2) return;
        std::size_t pos = 0;
        while ((pos = text.find(name, pos)) != std::string::npos)
        {
            if (hasWordBoundaries(text, pos, name.size()))
            {
                spans.push_back({pos, pos + name.size(), priority, ansi});
            }
            pos += name.size();
        }
    }

    void addKeywordSpans(
        const std::string& lower,
        const std::vector<std::string>& keywords,
        const std::string& ansi,
        int priority,
        std::vector<Span>& spans
    )
    {
        for (const std::string& kw : keywords)
        {
            std::size_t pos = 0;
            while ((pos = lower.find(kw, pos)) != std::string::npos)
            {
                if (hasWordBoundaries(lower, pos, kw.size()))
                {
                    spans.push_back({pos, pos + kw.size(), priority, ansi});
                }
                pos += kw.size();
            }
        }
    }

    // Recognizes common monster names like "Slime vert", "Loup des brumes", "Gobelin éclaireur", etc. as enemies,
    // while avoiding false positives on playable race labels ("Race : Slime éveillé", "Origine : Démon", etc.).
    void addMonsterFamilySpans(const std::string& text, const std::string& lower, std::vector<Span>& spans)
    {
        if (lower.size() != text.size()) return;

        // Skip lines explicitly describing a character/NPC's race/origin or racial policy.
        if (lower.find("race :") != std::string::npos
            || lower.find("origine :") != std::string::npos
            || lower.find("propre peuple") != std::string::npos
            || lower.find("semi-humain") != std::string::npos
            || lower.find("gobelin de comptoir") != std::string::npos
            || lower.find("slime éveillé") != std::string::npos
            || lower.find("squelette lettré") != std::string::npos)
        {
            return;
        }

        static const std::vector<std::string> monsterRoots = {
            "slime", "loup", "louve", "gobelin", "orc", "bandit", "brigand", "pillard",
            "squelette", "zombie", "goule", "araignée", "araignee", "golem", "troll",
            "ogre", "wyverne", "dragon", "spectre", "fantôme", "fantome", "basilic",
            "manticore", "hydre", "gargouille", "liche", "harpie", "minotaure",
            "scorpion", "sanglier", "vipère", "vipere", "chauve-souris", "molosse",
            "élémentaire", "elementaire", "chimère", "chimere", "corbeau géant", "rat géant"
        };

        // Stop words that signal the end of a monster noun phrase (verbs, conjunctions, punctuation)
        static const std::vector<std::string> stopWords = {
            "et", "ou", "est", "sont", "attaque", "frappe", "subit", "tombe", "meurt",
            "fuit", "esquive", "bloque", "lance", "prépare", "prepare", "inflige",
            "perd", "gagne", "se", "te", "le", "la", "les", "un", "une", "avec",
            "contre", "pour", "par", "dans", "sur", "sous", "vers", "mais", "qui",
            "que", "a", "à", "au", "aux", "en", "vs", "remporte"
        };

        for (const std::string& root : monsterRoots)
        {
            std::size_t pos = 0;
            while ((pos = lower.find(root, pos)) != std::string::npos)
            {
                if (!hasWordBoundaries(lower, pos, root.size()))
                {
                    pos += root.size();
                    continue;
                }

                // Extend phrase to capture up to 2 short trailing descriptors ("Slime vert", "Loup des brumes", "Gobelin rusé")
                std::size_t end = pos + root.size();
                int extraWords = 0;
                while (extraWords < 3 && end < lower.size() && lower[end] == ' ')
                {
                    const std::size_t wStart = end + 1;
                    std::size_t wEnd = wStart;
                    while (wEnd < lower.size() && (isWordCharByte(static_cast<unsigned char>(lower[wEnd])) || lower[wEnd] == '-' || lower[wEnd] == '\''))
                    {
                        ++wEnd;
                    }
                    if (wEnd <= wStart) break;
                    const std::string word = lower.substr(wStart, wEnd - wStart);
                    const bool isConnector = (word == "de" || word == "du" || word == "des" || word == "d'");
                    if (!isConnector && std::find(stopWords.begin(), stopWords.end(), word) != stopWords.end())
                    {
                        break;
                    }
                    // Do not swallow trailing connector if there is no word after it
                    if (isConnector)
                    {
                        std::size_t nextStart = wEnd;
                        if (nextStart >= lower.size() || lower[nextStart] != ' ') break;
                        ++nextStart;
                        std::size_t nextEnd = nextStart;
                        while (nextEnd < lower.size() && (isWordCharByte(static_cast<unsigned char>(lower[nextEnd])) || lower[nextEnd] == '-'))
                        {
                            ++nextEnd;
                        }
                        if (nextEnd <= nextStart) break;
                        const std::string nextWord = lower.substr(nextStart, nextEnd - nextStart);
                        if (std::find(stopWords.begin(), stopWords.end(), nextWord) != stopWords.end()) break;
                        end = nextEnd;
                        extraWords += 2;
                        continue;
                    }
                    end = wEnd;
                    ++extraWords;
                }

                spans.push_back({pos, end, 88, kEnemyAnsi});
                pos = end;
            }
        }
    }

    // Matches numeric tokens tied to RPG units:
    // - HP ratio gradient ("45/100 PV", "PV : 12/100", "PV combattant 1 : 80/100") -> green/orange/red
    // - "+25 PV", "-18 PV", "24 dégâts", "CA 17", "15 PM", "120 PC", "45 XP"
    void addNumericStatSpans(const std::string& text, const std::string& lower, std::vector<Span>& spans)
    {
        const std::size_t n = text.size();
        std::size_t i = 0;
        while (i < n)
        {
            if (text[i] == '\033' && i + 1 < n && text[i + 1] == '[')
            {
                i += 2;
                while (i < n && text[i] != 'm') ++i;
                if (i < n) ++i;
                continue;
            }

            // Pattern 1: "CA 18" / "AC 18"
            if ((lower.compare(i, 3, "ca ") == 0 || lower.compare(i, 3, "ac ") == 0)
                && (i == 0 || !isWordCharByte(static_cast<unsigned char>(lower[i - 1]))))
            {
                std::size_t j = i + 3;
                if (j < n && (text[j] == '+' || text[j] == '-')) ++j;
                const std::size_t numStart = j;
                while (j < n && std::isdigit(static_cast<unsigned char>(text[j])) != 0) ++j;
                if (j > numStart && (j == n || !isWordCharByte(static_cast<unsigned char>(text[j]))))
                {
                    spans.push_back({i, j, 75, kDefenseAnsi});
                    i = j;
                    continue;
                }
            }

            // Pattern 2: optional +/- followed by digits and optional "/digits", then unit keyword (or preceded by "pv")
            std::size_t start = i;
            char sign = '\0';
            if ((text[i] == '+' || text[i] == '-') && i + 1 < n && std::isdigit(static_cast<unsigned char>(text[i + 1])) != 0)
            {
                if (i == 0 || !isWordCharByte(static_cast<unsigned char>(text[i - 1])))
                {
                    sign = text[i];
                    ++i;
                }
            }

            if (std::isdigit(static_cast<unsigned char>(text[i])) != 0
                && (start == 0 || !isWordCharByte(static_cast<unsigned char>(text[start - 1]))))
            {
                const std::size_t firstNumStart = i;
                std::size_t j = i;
                while (j < n && std::isdigit(static_cast<unsigned char>(text[j])) != 0) ++j;
                const std::size_t firstNumEnd = j;

                bool hasSlash = false;
                std::size_t secondNumStart = 0;
                std::size_t secondNumEnd = 0;
                if (j + 1 < n && text[j] == '/' && std::isdigit(static_cast<unsigned char>(text[j + 1])) != 0)
                {
                    hasSlash = true;
                    secondNumStart = j + 1;
                    j = secondNumStart;
                    while (j < n && std::isdigit(static_cast<unsigned char>(text[j])) != 0) ++j;
                    secondNumEnd = j;
                }
                if (j < n && text[j] == '%')
                {
                    ++j;
                }

                // Peek unit token after 1 space
                std::size_t afterNum = j;
                std::string unit;
                std::size_t uEnd = j;
                if (afterNum < n && text[afterNum] == ' ')
                {
                    const std::size_t uStart = afterNum + 1;
                    uEnd = uStart;
                    while (uEnd < n && isWordCharByte(static_cast<unsigned char>(lower[uEnd]))) ++uEnd;
                    unit = lower.substr(uStart, uEnd - uStart);
                }

                // Check for HP ratio ("cur/max PV" or "PV ... : cur/max") -> 100-50% green, 49-15% orange, 14-0% red!
                if (hasSlash && sign == '\0')
                {
                    const bool trailingPv = (unit == "pv" || unit == "hp");
                    const std::size_t lookbackStart = start > 24 ? start - 24 : 0;
                    const std::string before = lower.substr(lookbackStart, start - lookbackStart);
                    const bool leadingPv = (before.find("pv") != std::string::npos || before.find("hp") != std::string::npos)
                        && (before.find(':') != std::string::npos || before.find("->") != std::string::npos);

                    if (trailingPv || leadingPv)
                    {
                        const long long curVal = std::strtoll(text.substr(firstNumStart, firstNumEnd - firstNumStart).c_str(), nullptr, 10);
                        const long long maxVal = std::strtoll(text.substr(secondNumStart, secondNumEnd - secondNumStart).c_str(), nullptr, 10);
                        const std::string col = hpRatioColor(curVal, maxVal);
                        const std::size_t spanEnd = trailingPv ? uEnd : secondNumEnd;
                        spans.push_back({start, spanEnd, 85, col});
                        i = spanEnd;
                        continue;
                    }
                }

                if (unit == "pv" || unit == "hp")
                {
                    const char* col = (sign == '-') ? kDamageAnsi : kHealAnsi;
                    if (sign == '\0' && !hasSlash)
                    {
                        const std::string ahead = lower.substr(uEnd, std::min<std::size_t>(24, n - uEnd));
                        if (ahead.find("perdu") != std::string::npos || ahead.find("subi") != std::string::npos)
                        {
                            col = kDamageAnsi;
                        }
                    }
                    spans.push_back({start, uEnd, 80, col});
                    i = uEnd;
                    continue;
                }
                if (unit == "dégât" || unit == "dégâts" || unit == "degat" || unit == "degats" || unit == "damage")
                {
                    spans.push_back({start, uEnd, 82, kDamageAnsi});
                    i = uEnd;
                    continue;
                }
                if (unit == "soin" || unit == "soins" || unit == "heal")
                {
                    spans.push_back({start, uEnd, 82, kHealAnsi});
                    i = uEnd;
                    continue;
                }
                if (unit == "ca" || unit == "ac" || unit == "défense" || unit == "defense" || unit == "réduction")
                {
                    spans.push_back({start, uEnd, 78, kDefenseAnsi});
                    i = uEnd;
                    continue;
                }
                if (unit == "pm" || unit == "mp" || unit == "mana")
                {
                    spans.push_back({start, uEnd, 78, kManaAnsi});
                    i = uEnd;
                    continue;
                }
                if (unit == "pc" || unit == "pf" || unit == "pe" || unit == "po" || unit == "pp" || unit == "xp")
                {
                    spans.push_back({start, uEnd, 76, kGoldXpAnsi});
                    i = uEnd;
                    continue;
                }
                i = j;
                continue;
            }
            ++i;
        }
    }

    std::string applySpans(const std::string& text, TerminalColorContext context)
    {
        if (text.empty()) return text;

        // Avoid re-processing strings that already embed explicit ANSI escape sequences.
        if (text.find('\033') != std::string::npos)
        {
            return text;
        }

        const std::string lower = TextUtils::toLowerUtf8(text);
        std::vector<Span> spans;
        spans.reserve(16);

        // 1. Player name (always colored) & active party allies (only in active team, never in race creation)
        addExactEntitySpans(text, gPlayerName, TerminalColorizer::currentPlayerColorAnsi(), 100, spans);

        if (context != TerminalColorContext::CharacterCreation)
        {
            const std::string allyColor = (gPlayerColorId == "sky") ? kAllyAltAnsi : kAllyAnsi;
            for (const std::string& ally : gAllyNames)
            {
                if (ally != gPlayerName)
                {
                    addExactEntitySpans(text, ally, allyColor, 95, spans);
                }
            }
        }

        // 2. Red enemies ONLY in Combat or Quest contexts (never during race selection or generic menus!)
        if (context == TerminalColorContext::Combat || context == TerminalColorContext::Quest)
        {
            for (const std::string& enemy : gEnemyNames)
            {
                if (enemy != gPlayerName && !isBuiltInFriendlyName(enemy))
                {
                    addExactEntitySpans(text, enemy, kEnemyAnsi, 92, spans);
                }
            }
            addMonsterFamilySpans(text, lower, spans);
        }

        // 3. Numeric stat + money + HP gradient spans (money, XP, PV/HP, CA stay consistent across contexts)
        addNumericStatSpans(text, lower, spans);

        // 4. Universal semantic keywords (critical hits + moments of the day) & context-specific keywords
        if (lower.size() == text.size())
        {
            static const std::vector<std::string> kCritFailWords = {
                "échec critique", "echec critique"
            };
            static const std::vector<std::string> kUniversalCritWords = {
                "coups critiques", "coup critique", "dégâts critiques", "degats critiques",
                "réussite critique", "reussite critique", "critiques", "critique", "critical", "crit"
            };
            static const std::vector<std::string> kMorningWords = {"matinée", "matinee", "matin", "aube"};
            static const std::vector<std::string> kNoonWords = {"midi", "zénith", "zenith"};
            static const std::vector<std::string> kAfternoonWords = {"après-midi", "apres-midi"};
            static const std::vector<std::string> kEveningWords = {"crépuscule", "crepuscule", "soirée", "soiree", "soir"};
            static const std::vector<std::string> kNightWords = {"minuit", "nuit"};

            addKeywordSpans(lower, kCritFailWords, kDamageAnsi, 80, spans);
            addKeywordSpans(lower, kUniversalCritWords, kOrangeAnsi, 78, spans);
            addKeywordSpans(lower, kMorningWords, kMorningAnsi, 54, spans);
            addKeywordSpans(lower, kNoonWords, kNoonAnsi, 54, spans);
            addKeywordSpans(lower, kAfternoonWords, kAfternoonAnsi, 54, spans);
            addKeywordSpans(lower, kEveningWords, kEveningAnsi, 54, spans);
            addKeywordSpans(lower, kNightWords, kNightAnsi, 54, spans);

            if (context == TerminalColorContext::Combat)
            {
                static const std::vector<std::string> kHealWords = {
                    "soin", "soins", "soigne", "soigné", "soignée", "guéri", "guérit",
                    "guérison", "régénère", "régénération", "heal", "healed", "avantage"
                };
                static const std::vector<std::string> kDisadvWords = {
                    "désavantage", "desavantage"
                };
                static const std::vector<std::string> kDamageWords = {
                    "dégât", "dégâts", "degat", "degats", "damage", "saignement",
                    "empoisonné", "poison", "brûlure"
                };
                // Objects ("bouclier", "armure") intentionally excluded from blue defense action words.
                static const std::vector<std::string> kDefenseWords = {
                    "défense", "defense", "défend", "parade", "paré", "esquive",
                    "esquivé", "bloqué", "bloque", "garde"
                };
                static const std::vector<std::string> kManaWords = {
                    "mana", "arcanique", "sortilège"
                };

                addKeywordSpans(lower, kDisadvWords, kOrangeAnsi, 70, spans);
                addKeywordSpans(lower, kHealWords, kHealAnsi, 65, spans);
                addKeywordSpans(lower, kDamageWords, kDamageAnsi, 62, spans);
                addKeywordSpans(lower, kDefenseWords, kDefenseAnsi, 60, spans);
                addKeywordSpans(lower, kManaWords, kManaAnsi, 55, spans);
            }
            else if (context == TerminalColorContext::ShopOrLoot)
            {
                // Dedicated item / armor / material / consumable colors ONLY inside shop, inventory, equipment & loot screens.
                static const std::vector<std::string> kEquipmentWords = {
                    "épée", "epee", "hache", "dague", "arc", "arbalète", "arbalete",
                    "lance", "marteau", "bâton", "baton", "baguette", "bouclier",
                    "armure", "plastron", "tunique", "robe", "casque", "bottes", "cape"
                };
                static const std::vector<std::string> kMaterialWords = {
                    "cuir", "minerai", "lingot", "acier", "herbe", "feuille",
                    "écaille", "ecaille", "croc", "peau", "poussière", "poussiere",
                    "cristal", "braise", "noyau", "résidu", "residu"
                };
                static const std::vector<std::string> kConsumableWords = {
                    "potion", "potions", "fiole", "antidote", "baume", "parchemin",
                    "grimoire", "flèche", "flèches", "carreau", "carreaux"
                };

                addKeywordSpans(lower, kEquipmentWords, kItemEquipAnsi, 58, spans);
                addKeywordSpans(lower, kMaterialWords, kMaterialAnsi, 56, spans);
                addKeywordSpans(lower, kConsumableWords, kConsumableAnsi, 57, spans);
            }
        }

        if (spans.empty()) return text;

        std::sort(spans.begin(), spans.end(), [](const Span& a, const Span& b) {
            if (a.priority != b.priority) return a.priority > b.priority;
            const std::size_t lenA = a.end - a.start;
            const std::size_t lenB = b.end - b.start;
            if (lenA != lenB) return lenA > lenB;
            return a.start < b.start;
        });

        std::vector<Span> accepted;
        accepted.reserve(spans.size());
        for (const Span& candidate : spans)
        {
            bool overlaps = false;
            for (const Span& existing : accepted)
            {
                if (candidate.start < existing.end && existing.start < candidate.end)
                {
                    overlaps = true;
                    break;
                }
            }
            if (!overlaps)
            {
                accepted.push_back(candidate);
            }
        }

        std::sort(accepted.begin(), accepted.end(), [](const Span& a, const Span& b) {
            return a.start < b.start;
        });

        std::string out;
        out.reserve(text.size() + accepted.size() * 18);
        std::size_t cursor = 0;
        for (const Span& sp : accepted)
        {
            if (sp.start > cursor)
            {
                out.append(text, cursor, sp.start - cursor);
            }
            out.append(sp.ansi);
            out.append(text, sp.start, sp.end - sp.start);
            out.append(kFgReset);
            cursor = sp.end;
        }
        if (cursor < text.size())
        {
            out.append(text, cursor, text.size() - cursor);
        }
        return out;
    }
}

const std::vector<PlayerColorOption>& TerminalColorizer::availablePlayerColors()
{
    static const std::vector<PlayerColorOption> options = {
        {"cyan",    "Cyan vif (défaut)",  "\033[1;96m"},
        {"gold",    "Or / Jaune",         "\033[1;93m"},
        {"emerald", "Vert émeraude",      "\033[1;92m"},
        {"violet",  "Magenta / Violet",   "\033[1;95m"},
        {"sky",     "Bleu ciel",          "\033[1;94m"},
        {"coral",   "Corail / Orange",    "\033[1;38;5;209m"},
        {"white",   "Blanc éclatant",     "\033[1;97m"}
    };
    return options;
}

std::string TerminalColorizer::currentPlayerColorId()
{
    return gPlayerColorId;
}

std::string TerminalColorizer::currentPlayerColorLabel()
{
    for (const PlayerColorOption& opt : availablePlayerColors())
    {
        if (opt.id == gPlayerColorId) return opt.label;
    }
    return "Cyan vif (défaut)";
}

std::string TerminalColorizer::currentPlayerColorAnsi()
{
    for (const PlayerColorOption& opt : availablePlayerColors())
    {
        if (opt.id == gPlayerColorId) return opt.ansiCode;
    }
    return "\033[1;96m";
}

void TerminalColorizer::setPlayerColorId(const std::string& colorId, bool persist)
{
    gPlayerColorId = normalizeColorId(colorId);
    if (persist)
    {
        UiLocalizationSystem::saveGlobalPreferences();
    }
}

void TerminalColorizer::setPlayerName(const std::string& name)
{
    gPlayerName = name;
}

TerminalColorizer::ScopedContext::ScopedContext(TerminalColorContext context)
    : previous_(gActiveContext)
{
    gActiveContext = context;
}

TerminalColorizer::ScopedContext::~ScopedContext()
{
    gActiveContext = previous_;
}

void TerminalColorizer::setContext(TerminalColorContext context)
{
    gActiveContext = context;
}

TerminalColorContext TerminalColorizer::currentContext()
{
    return gActiveContext;
}

TerminalColorContext TerminalColorizer::inferContextForScreenId(const std::string& screenId)
{
    if (screenId.empty()) return gActiveContext;
    if (screenId.rfind("character.creation", 0) == 0
        || screenId.find(".race") != std::string::npos
        || screenId.find("appearance") != std::string::npos)
    {
        return TerminalColorContext::CharacterCreation;
    }
    if (screenId.rfind("combat.", 0) == 0
        || screenId.rfind("wave.", 0) == 0
        || screenId.rfind("boss.", 0) == 0
        || screenId.rfind("potions.", 0) == 0
        || screenId.rfind("utility.settings.player_color", 0) == 0)
    {
        return TerminalColorContext::Combat;
    }
    if (screenId.rfind("shop.", 0) == 0
        || screenId.rfind("inventory.", 0) == 0
        || screenId.rfind("equipment.", 0) == 0
        || screenId.rfind("loot.", 0) == 0
        || screenId.rfind("craft.", 0) == 0)
    {
        return TerminalColorContext::ShopOrLoot;
    }
    if (screenId.rfind("quest.", 0) == 0
        || screenId.rfind("bounty.", 0) == 0)
    {
        return TerminalColorContext::Quest;
    }
    return gActiveContext == TerminalColorContext::Combat
        ? TerminalColorContext::Combat
        : TerminalColorContext::General;
}

void TerminalColorizer::setAllyNames(const std::vector<std::string>& names)
{
    gAllyNames = {"Jean-Michel Test", "Cobaye", "cobaye"};
    for (const std::string& name : names)
    {
        registerAllyName(name);
    }
}

void TerminalColorizer::registerAllyName(const std::string& name)
{
    if (name.size() < 2 || name == gPlayerName) return;
    if (std::find(gAllyNames.begin(), gAllyNames.end(), name) == gAllyNames.end())
    {
        gAllyNames.push_back(name);
        if (gAllyNames.size() > 28)
        {
            gAllyNames.erase(gAllyNames.begin() + 3); // preserve Cobaye defaults
        }
    }
}

void TerminalColorizer::setEnemyNames(const std::vector<std::string>& names)
{
    gEnemyNames.clear();
    for (const std::string& name : names)
    {
        registerEnemyName(name);
    }
}

void TerminalColorizer::registerEnemyName(const std::string& name)
{
    if (name.size() < 2 || name == gPlayerName || isBuiltInFriendlyName(name)) return;
    if (std::find(gEnemyNames.begin(), gEnemyNames.end(), name) == gEnemyNames.end())
    {
        gEnemyNames.push_back(name);
        if (gEnemyNames.size() > 24)
        {
            gEnemyNames.erase(gEnemyNames.begin());
        }
    }
}

void TerminalColorizer::clearEnemyNames()
{
    gEnemyNames.clear();
}

void TerminalColorizer::clearAllEntities()
{
    gPlayerName.clear();
    gAllyNames = {"Jean-Michel Test", "Cobaye", "cobaye"};
    gEnemyNames.clear();
}

std::string TerminalColorizer::hpGradientAnsi(int currentHp, int maxHp)
{
    return hpRatioColor(currentHp, maxHp);
}

std::string TerminalColorizer::colorize(const std::string& text)
{
    if (!Console::isAnsiStylingEnabled())
    {
        return text;
    }
    return applySpans(text, gActiveContext);
}

std::string TerminalColorizer::colorizeForced(const std::string& text, TerminalColorContext context)
{
    return applySpans(text, context);
}
