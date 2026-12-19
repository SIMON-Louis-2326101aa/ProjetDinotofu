// EN: AnsiRichText.cpp translates ANSI SGR (16-color, 256-color, and 24-bit TrueColor) into safe Qt HTML spans.
// FR: AnsiRichText.cpp traduit les codes ANSI SGR (16 couleurs, 256 couleurs et TrueColor 24 bits) en balises HTML sûres pour Qt.

#include "AnsiRichText.hpp"

#include <algorithm>
#include <cstdlib>
#include <vector>

namespace
{
    QString xterm256ToHex(int idx)
    {
        idx = std::clamp(idx, 0, 255);
        static const char* kBasic16[16] = {
            "#18181f", "#d64545", "#43c46b", "#e8c456",
            "#5a9cff", "#d070e8", "#4fd5e0", "#cfd6e0",
            "#7a869a", "#ff6666", "#5ef286", "#ffe36e",
            "#7ab4ff", "#ee8cff", "#6ef2ff", "#ffffff"
        };
        if (idx < 16)
        {
            return QString::fromLatin1(kBasic16[idx]);
        }
        if (idx >= 232)
        {
            const int gray = 8 + (idx - 232) * 10;
            return QString("#%1%2%3")
                .arg(gray, 2, 16, QLatin1Char('0'))
                .arg(gray, 2, 16, QLatin1Char('0'))
                .arg(gray, 2, 16, QLatin1Char('0'));
        }
        const int c = idx - 16;
        const int rIdx = c / 36;
        const int gIdx = (c / 6) % 6;
        const int bIdx = c % 6;
        static const int kLevels[6] = {0, 95, 135, 175, 215, 255};
        return QString("#%1%2%3")
            .arg(kLevels[rIdx], 2, 16, QLatin1Char('0'))
            .arg(kLevels[gIdx], 2, 16, QLatin1Char('0'))
            .arg(kLevels[bIdx], 2, 16, QLatin1Char('0'));
    }
}

namespace AnsiRichText
{
    QString stripAnsi(const std::string& ansiText)
    {
        std::string out;
        out.reserve(ansiText.size());
        for (std::size_t i = 0; i < ansiText.size(); ++i)
        {
            if (ansiText[i] == '\033' && i + 1 < ansiText.size() && ansiText[i + 1] == '[')
            {
                i += 2;
                while (i < ansiText.size() && ansiText[i] != 'm' && ansiText[i] != 'K' && ansiText[i] != 'J' && ansiText[i] != 'H')
                {
                    ++i;
                }
                continue;
            }
            out.push_back(ansiText[i]);
        }
        return QString::fromUtf8(out.c_str(), static_cast<int>(out.size()));
    }

    QString toHtml(const std::string& ansiText)
    {
        QString html;
        html.reserve(static_cast<int>(ansiText.size() * 1.4));

        bool bold = false;
        bool dim = false;
        QString fgHex;
        bool spanOpen = false;

        auto closeSpan = [&]() {
            if (spanOpen)
            {
                html += "</span>";
                spanOpen = false;
            }
        };

        auto openSpanIfNeeded = [&]() {
            if (!bold && !dim && fgHex.isEmpty())
            {
                return;
            }
            QString style;
            if (!fgHex.isEmpty())
            {
                style += "color:" + fgHex + ";";
            }
            else if (dim)
            {
                style += "color:#a9b4c4;";
            }
            if (bold)
            {
                style += "font-weight:700;";
            }
            if (!style.isEmpty())
            {
                html += "<span style=\"" + style + "\">";
                spanOpen = true;
            }
        };

        std::string pendingUtf8;
        auto flushUtf8 = [&]() {
            if (pendingUtf8.empty()) return;
            const QString chunk = QString::fromUtf8(pendingUtf8.c_str(), static_cast<int>(pendingUtf8.size()));
            pendingUtf8.clear();
            for (const QChar ch : chunk)
            {
                if (ch == '&') html += "&amp;";
                else if (ch == '<') html += "&lt;";
                else if (ch == '>') html += "&gt;";
                else if (ch == '"') html += "&quot;";
                else if (ch == '\n') html += "<br/>";
                else html += ch;
            }
        };

        for (std::size_t i = 0; i < ansiText.size(); ++i)
        {
            if (ansiText[i] == '\033' && i + 1 < ansiText.size() && ansiText[i + 1] == '[')
            {
                flushUtf8();
                std::size_t end = i + 2;
                while (end < ansiText.size() && ((ansiText[end] >= '0' && ansiText[end] <= '9') || ansiText[end] == ';'))
                {
                    ++end;
                }
                if (end < ansiText.size() && ansiText[end] == 'm')
                {
                    std::vector<int> params;
                    std::size_t p = i + 2;
                    while (p < end)
                    {
                        std::size_t semi = ansiText.find(';', p);
                        if (semi == std::string::npos || semi > end) semi = end;
                        const std::string token = ansiText.substr(p, semi - p);
                        params.push_back(token.empty() ? 0 : std::atoi(token.c_str()));
                        p = semi + 1;
                    }
                    if (params.empty()) params.push_back(0);

                    closeSpan();
                    for (std::size_t k = 0; k < params.size(); ++k)
                    {
                        const int code = params[k];
                        if (code == 0)
                        {
                            bold = false;
                            dim = false;
                            fgHex.clear();
                        }
                        else if (code == 1) bold = true;
                        else if (code == 2) dim = true;
                        else if (code == 22) { bold = false; dim = false; }
                        else if (code == 39) fgHex.clear();
                        else if (code >= 30 && code <= 37) fgHex = xterm256ToHex(code - 30);
                        else if (code >= 90 && code <= 97) fgHex = xterm256ToHex(8 + (code - 90));
                        else if (code == 38 && k + 2 < params.size() && params[k + 1] == 5)
                        {
                            fgHex = xterm256ToHex(params[k + 2]);
                            k += 2;
                        }
                        else if (code == 38 && k + 4 < params.size() && params[k + 1] == 2)
                        {
                            const int r = std::clamp(params[k + 2], 0, 255);
                            const int g = std::clamp(params[k + 3], 0, 255);
                            const int b = std::clamp(params[k + 4], 0, 255);
                            fgHex = QString("#%1%2%3")
                                .arg(r, 2, 16, QLatin1Char('0'))
                                .arg(g, 2, 16, QLatin1Char('0'))
                                .arg(b, 2, 16, QLatin1Char('0'));
                            k += 4;
                        }
                    }
                    openSpanIfNeeded();
                    i = end;
                    continue;
                }
                i = (end < ansiText.size()) ? end : (ansiText.size() - 1);
                continue;
            }
            pendingUtf8.push_back(ansiText[i]);
        }
        flushUtf8();
        closeSpan();
        return html;
    }

    QString hpColorHex(int hp, int maxHp)
    {
        if (maxHp <= 0) return "#36d970";
        const double ratio = std::clamp(static_cast<double>(hp) / static_cast<double>(maxHp), 0.0, 1.0);
        int r = 46;
        int g = 224;
        int b = 96;
        if (ratio >= 0.60)
        {
            const double t = (1.0 - ratio) / 0.40;
            r = static_cast<int>(46 + (255 - 46) * t);
            g = static_cast<int>(224 + (152 - 224) * t);
            b = static_cast<int>(96 + (32 - 96) * t);
        }
        else if (ratio >= 0.30)
        {
            const double t = (0.60 - ratio) / 0.30;
            r = static_cast<int>(255 + (235 - 255) * t);
            g = static_cast<int>(152 + (54 - 152) * t);
            b = static_cast<int>(32 + (46 - 32) * t);
        }
        else
        {
            const double t = (0.30 - ratio) / 0.30;
            r = static_cast<int>(235 + (168 - 235) * t);
            g = static_cast<int>(54 + (18 - 54) * t);
            b = static_cast<int>(46 + (24 - 46) * t);
        }
        return QString("#%1%2%3")
            .arg(std::clamp(r, 0, 255), 2, 16, QLatin1Char('0'))
            .arg(std::clamp(g, 0, 255), 2, 16, QLatin1Char('0'))
            .arg(std::clamp(b, 0, 255), 2, 16, QLatin1Char('0'));
    }
}
