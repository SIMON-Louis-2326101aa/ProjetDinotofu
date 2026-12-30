// EN: GameSessionScreen.cpp implements the native Qt6 generic MenuScreen engine, live HUD, combat grid, and 2-column item inspector.
// FR: GameSessionScreen.cpp implémente le moteur Qt6 générique MenuScreen, le HUD live, la grille de combat et l'inspecteur 2 colonnes.

#include "GameSessionScreen.hpp"
#include "../AnsiRichText.hpp"
#include "../widgets/CombatTacticalPanel.hpp"

#include "core/Console.hpp"
#include "core/Game.hpp"
#include "core/UiLocalizationSystem.hpp"
#include "economy/Money.hpp"
#include "interface/TerminalColorizer.hpp"
#include "interface/TerminalInterface.hpp"

#include <QEvent>
#include <QFontMetrics>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMetaObject>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QResizeEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <QStyle>
#include <QTextBrowser>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <sstream>

namespace
{
    constexpr std::size_t kItemsPerPage = 9;

    bool isCombatScreenId(const std::string& screenId)
    {
        // Pre-combat selection menus & out-of-combat potion notices must NEVER force the red combat lock theme.
        if (screenId == "combat.pve.encounter_type"
            || screenId == "pvp.ai.opponent_type"
            || screenId.rfind("pvp.ai.class.", 0) == 0
            || screenId.rfind("pvp.ai.matt.", 0) == 0
            || screenId.rfind("pvp.ai.special.", 0) == 0
            || screenId.rfind("combat.boss.select", 0) == 0
            || screenId.rfind("boss.select", 0) == 0
            || screenId.rfind("combat.potion.", 0) == 0)
        {
            return false;
        }
        return screenId.rfind("combat.", 0) == 0
            || screenId.rfind("pve.", 0) == 0
            || screenId.rfind("pvp.", 0) == 0
            || screenId.rfind("boss.", 0) == 0
            || screenId.rfind("exploration.wave", 0) == 0;
    }

    bool isSpecialPinnedOption(const MenuOption& opt)
    {
        return opt.getNumber() == 0 || opt.getNumber() >= 50;
    }

    QString colorizedToHtml(const std::string& text, TerminalColorContext ctx)
    {
        const std::string translated = UiLocalizationSystem::translate(text);
        if (translated.find('\033') != std::string::npos)
        {
            return AnsiRichText::toHtml(translated);
        }
        TerminalColorizer::ScopedContext guard(ctx);
        const std::string colored = Console::isAnsiColorUserEnabled()
            ? TerminalColorizer::colorizeForced(translated, ctx)
            : translated;
        return AnsiRichText::toHtml(colored);
    }

    struct ParsedOptionDisplay
    {
        QString title;
        QString shortStatus;
        QStringList extraSegments;
    };

    QString normalizeCompactStatusToken(const QString& rawStatus)
    {
        const QString trimmed = rawStatus.trimmed();
        if (trimmed.isEmpty())
        {
            return {};
        }

        const QString lower = trimmed.toLower();
        if (lower == "disponible" || lower == "jouable" || lower == "accessible" || lower == "normal")
        {
            return {};
        }
        if (lower.contains("épuisé") || lower.contains("epuise") || lower.contains("rupture"))
        {
            return "Épuisé";
        }
        if (lower.contains("prête") || lower.contains("prete") || lower.contains("prêt à") || lower.contains("pret a"))
        {
            return "Prête";
        }
        if (lower.contains("proposé") || lower.contains("propose"))
        {
            return "Proposée";
        }
        if (lower.contains("même lieu") || lower.contains("meme lieu") || lower.contains("sur place"))
        {
            return "Même lieu";
        }
        if (lower.contains("à continuer") || lower.contains("a continuer"))
        {
            return "À continuer";
        }
        if (lower.contains("terminé") || lower.contains("termine") || lower.contains("rendu") || lower.contains("accompli"))
        {
            return "Terminée";
        }
        if (lower.contains("en cours") || lower == "active" || lower == "actif")
        {
            return "En cours";
        }
        if (lower.contains("équipé") || lower.contains("equipe"))
        {
            return "Équipé";
        }
        if (lower.contains("déstockage") || lower.contains("destockage") || lower.contains("promo") || lower.contains("réduction") || lower.contains("reduction"))
        {
            return "Promo";
        }
        if (lower.contains("troc"))
        {
            return "Troc";
        }
        if (lower.contains("gratuit"))
        {
            return "Gratuit";
        }
        if (lower.contains("épinglé") || lower.contains("epingle"))
        {
            return "Épinglé";
        }
        if (lower.contains("favori"))
        {
            return "Favori";
        }
        if (lower.contains("recommand") || lower.contains("conseill"))
        {
            return "Conseillé";
        }
        if (lower.contains("verrouill") || lower.contains("bloqué") || lower.contains("bloque") || lower.contains("indisponible"))
        {
            return "Verrouillé";
        }
        if (lower.contains("argent insuffisant") || lower.contains("fonds insuffisant"))
        {
            return "Trop cher";
        }

        // Ignore les champs descriptifs ("Catégorie : ...", "Prix : ...", etc.) qui ne sont pas un statut.
        static const QStringList ignoredPrefixes = {
            "catégorie", "categorie", "prix", "stock", "type", "niveau", "niv.",
            "dégâts", "degats", "défense", "defense", "durabilité", "durabilite",
            "poids", "qualité", "qualite", "portée", "portee", "client", "lieu", "rang"
        };
        for (const QString& pref : ignoredPrefixes)
        {
            if (lower.startsWith(pref))
            {
                return {};
            }
        }

        // Si le statut est déjà court et explicite, on le conserve tel quel (avant un éventuel séparateur).
        QString candidate = trimmed;
        const int dashPos = candidate.indexOf(" - ");
        if (dashPos > 0) candidate = candidate.left(dashPos).trimmed();
        const int pipePos = candidate.indexOf(" | ");
        if (pipePos > 0) candidate = candidate.left(pipePos).trimmed();
        if (candidate.contains(" : "))
        {
            return {};
        }

        if (!candidate.isEmpty() && candidate.size() <= 18)
        {
            const QString candLower = candidate.toLower();
            if (candLower != "disponible" && candLower != "jouable" && candLower != "accessible")
            {
                return candidate;
            }
        }
        return {};
    }

    QString formatCompactCopperDelta(long long copper)
    {
        if (copper <= 0) return "0 PC";
        QStringList parts;
        long long rem = copper;
        const long long pp = rem / Money::COPPER_PER_PLATINUM; rem %= Money::COPPER_PER_PLATINUM;
        const long long po = rem / Money::COPPER_PER_GOLD; rem %= Money::COPPER_PER_GOLD;
        const long long peUnit = static_cast<long long>(Money::COPPER_PER_IRON) * Money::IRON_PER_ELECTRUM;
        const long long pe = rem / peUnit; rem %= peUnit;
        const long long pf = rem / Money::COPPER_PER_IRON; rem %= Money::COPPER_PER_IRON;
        const long long pc = rem;
        if (pp > 0) parts << QString("%1 PP").arg(pp);
        if (po > 0) parts << QString("%1 PO").arg(po);
        if (pe > 0) parts << QString("%1 PE").arg(pe);
        if (pf > 0) parts << QString("%1 PF").arg(pf);
        if (pc > 0) parts << QString("%1 PC").arg(pc);
        return parts.join(' ');
    }

    ParsedOptionDisplay parseOptionDisplay(const MenuOption& opt)
    {
        ParsedOptionDisplay parsed;
        const QString cleanLabel = AnsiRichText::stripAnsi(UiLocalizationSystem::translate(opt.getLabel())).trimmed();

        QStringList pipeParts;
        for (const QString& part : cleanLabel.split('|'))
        {
            const QString trimmedPart = part.trimmed();
            if (!trimmedPart.isEmpty())
            {
                pipeParts << trimmedPart;
            }
        }

        if (opt.hasStructuredItemData() && !opt.getItemData().name.empty())
        {
            parsed.title = AnsiRichText::stripAnsi(UiLocalizationSystem::translate(opt.getItemData().name)).trimmed();
            // S'il y avait des infos en plus dans le label Terminal après '|', on garde celles qui apportent un plus.
            for (int i = 1; i < pipeParts.size(); ++i)
            {
                parsed.extraSegments << pipeParts[i];
            }
        }
        else if (!pipeParts.isEmpty())
        {
            parsed.title = pipeParts[0];
            for (int i = 1; i < pipeParts.size(); ++i)
            {
                parsed.extraSegments << pipeParts[i];
            }
        }
        else
        {
            parsed.title = cleanLabel;
        }

        // Détection du statut court pour le bouton : "Titre (statut)"
        if (!opt.isEnabled())
        {
            QString lockStatus;
            if (opt.hasStructuredItemData())
            {
                lockStatus = normalizeCompactStatusToken(
                    AnsiRichText::stripAnsi(UiLocalizationSystem::translate(opt.getItemData().status))
                );
            }
            parsed.shortStatus = (lockStatus == "Épuisé") ? "Épuisé" : "Verrouillé";
        }
        else
        {
            if (opt.hasStructuredItemData() && !opt.getItemData().status.empty())
            {
                parsed.shortStatus = normalizeCompactStatusToken(
                    AnsiRichText::stripAnsi(UiLocalizationSystem::translate(opt.getItemData().status))
                );
            }
            if (parsed.shortStatus.isEmpty())
            {
                for (const QString& seg : parsed.extraSegments)
                {
                    const QString detected = normalizeCompactStatusToken(seg);
                    if (!detected.isEmpty())
                    {
                        parsed.shortStatus = detected;
                        break;
                    }
                }
            }
        }

        // Évite les doublons du genre "Épée (Verrouillé) (Verrouillé)"
        if (!parsed.shortStatus.isEmpty()
            && parsed.title.toLower().contains("(" + parsed.shortStatus.toLower() + ")"))
        {
            parsed.shortStatus.clear();
        }

        return parsed;
    }

    bool parseCopperValueFromText(const QString& text, long long& outCopper)
    {
        if (text.trimmed().isEmpty())
        {
            return false;
        }
        static const QRegularExpression coinRe(
            R"((\d+(?:[ \x{00A0}]\d{3})*)\s*(PP|PO|PE|PF|PC|platines?|ors?|électrums?|electrums?|fers?|cuivres?)\b)",
            QRegularExpression::CaseInsensitiveOption
        );
        auto it = coinRe.globalMatch(text);
        long long total = 0;
        bool matchedAny = false;
        while (it.hasNext())
        {
            const QRegularExpressionMatch m = it.next();
            QString digits = m.captured(1);
            digits.remove(' ');
            digits.remove(QChar(0x00A0));
            bool ok = false;
            const long long value = digits.toLongLong(&ok);
            if (!ok) continue;

            const QString unit = m.captured(2).toLower();
            long long multiplier = 1;
            if (unit == "pp" || unit.startsWith("platine"))
            {
                multiplier = Money::COPPER_PER_PLATINUM;
            }
            else if (unit == "po" || unit == "or" || unit == "ors")
            {
                multiplier = Money::COPPER_PER_GOLD;
            }
            else if (unit == "pe" || unit.startsWith("électrum") || unit.startsWith("electrum"))
            {
                multiplier = static_cast<long long>(Money::COPPER_PER_IRON) * Money::IRON_PER_ELECTRUM;
            }
            else if (unit == "pf" || unit.startsWith("fer"))
            {
                multiplier = Money::COPPER_PER_IRON;
            }
            else
            {
                multiplier = 1;
            }
            total += value * multiplier;
            matchedAny = true;
        }
        if (matchedAny)
        {
            outCopper = total;
        }
        return matchedAny;
    }

    bool extractOptionPriceCopper(const MenuOption& opt, long long& outCopper)
    {
        if (opt.hasStructuredItemData() && !opt.getItemData().price.empty())
        {
            if (parseCopperValueFromText(QString::fromStdString(opt.getItemData().price), outCopper))
            {
                return true;
            }
        }
        const ParsedOptionDisplay parsed = parseOptionDisplay(opt);
        for (const QString& seg : parsed.extraSegments)
        {
            if (parseCopperValueFromText(seg, outCopper))
            {
                return true;
            }
        }
        return false;
    }

    bool resolveContextualOwnerField(
        const MenuOptionItemData& d,
        const QString& title,
        QString& outLabel,
        QString& outValue
    )
    {
        if (d.owner.empty())
        {
            return false;
        }

        QString val = QString::fromStdString(UiLocalizationSystem::translate(d.owner)).trimmed();
        if (val.isEmpty())
        {
            return false;
        }

        const QString lowerVal = val.toLower();
        // Masque les libellés techniques / génériques sans valeur pour le joueur.
        if (lowerVal == title.trimmed().toLower()
            || lowerVal == "ville / hors combat"
            || lowerVal == "création de personnage"
            || lowerVal == "creation de personnage"
            || lowerVal == "sac du personnage"
            || lowerVal == "registre local"
            || lowerVal == "registre personnel"
            || lowerVal == "registre commun"
            || lowerVal == "arène ia"
            || lowerVal == "arene ia"
            || lowerVal == "joueur"
            || lowerVal == "groupe")
        {
            return false;
        }

        const std::string& k = d.kind;
        if (k == "quest" || k == "challenge")
        {
            outLabel = "Commanditaire";
            outValue = val;
            return true;
        }
        if (k == "biome" || k == "biome_unknown" || k == "exploration")
        {
            if (val.startsWith("Monstres :", Qt::CaseInsensitive))
            {
                val = val.mid(10).trimmed();
            }
            if (val.isEmpty()) return false;
            outLabel = "Faune locale";
            outValue = val;
            return true;
        }
        if (k == "bestiary")
        {
            outLabel = "Origine / Habitat";
            outValue = val;
            return true;
        }
        if (k == "city_destination")
        {
            outLabel = "Guilde locale";
            outValue = val;
            return true;
        }
        if (k == "exchange")
        {
            outLabel = "Détenteur";
            outValue = val;
            return true;
        }
        if (k == "summon" || k == "summon_action" || k == "summon_control" || k == "summon_target")
        {
            outLabel = "Invocateur";
            outValue = val;
            return true;
        }
        if (k == "enemy" || k == "monster")
        {
            outLabel = "Espèce";
            outValue = val;
            return true;
        }
        if (k == "npc")
        {
            outLabel = "Contact";
            outValue = val;
            return true;
        }

        // Pour tous les autres menus (entraînement, éveil de mana, actions, lieux, inventaire, combat...),
        // le champ interne `owner` était du bruit : on ne l'affiche pas.
        return false;
    }

    QString buildOptionDetailsBodyHtml(const MenuOption& option)
    {
        QString html;
        const ParsedOptionDisplay parsed = parseOptionDisplay(option);

        if (option.hasStructuredItemData())
        {
            const MenuOptionItemData& d = option.getItemData();
            auto addField = [&](const QString& label, const std::string& val, const QString& color = "#f0e6d2")
            {
                if (val.empty()) return;
                html += QString("<div style='margin-bottom:5px;'><span style='color:#9fb2c9;font-weight:700;'>%1 :</span> "
                                "<span style='color:%2;'>%3</span></div>")
                    .arg(label)
                    .arg(color)
                    .arg(QString::fromStdString(UiLocalizationSystem::translate(val)).toHtmlEscaped());
            };
            addField("Section", d.section, "#6ef2ff");
            addField("Statut", d.status, d.important ? "#ffae42" : "#5ef286");
            addField("Prix", d.price, "#ffe36e");
            addField("Stock", d.stock, "#d6deea");
            addField("Quantité", d.quantity, "#d6deea");
            addField("Max achetable", d.maxQuantity, "#d6deea");
            addField("Récompense", d.reward, "#ffe36e");
            addField("Progression", d.progress, "#7ab4ff");
            QString ownerLabel;
            QString ownerValue;
            if (resolveContextualOwnerField(d, parsed.title, ownerLabel, ownerValue))
            {
                html += QString("<div style='margin-bottom:5px;'><span style='color:#9fb2c9;font-weight:700;'>%1 :</span> "
                                "<span style='color:#d6deea;'>%2</span></div>")
                    .arg(ownerLabel.toHtmlEscaped(), ownerValue.toHtmlEscaped());
            }
            addField("Détails", d.detail, "#f0e6d2");
        }

        if (!parsed.extraSegments.isEmpty())
        {
            QStringList usefulExtras;
            const QString existingLower = html.toLower();
            for (const QString& seg : parsed.extraSegments)
            {
                if (!existingLower.contains(seg.toLower().toHtmlEscaped()))
                {
                    usefulExtras << seg;
                }
            }
            if (!usefulExtras.isEmpty())
            {
                html += "<div style='margin-top:6px;margin-bottom:4px;'>";
                for (const QString& seg : usefulExtras)
                {
                    html += QString("<div style='color:#d6deea;margin-bottom:3px;'>• %1</div>")
                        .arg(seg.toHtmlEscaped());
                }
                html += "</div>";
            }
        }

        if (!option.getHint().empty())
        {
            html += "<div style='margin-top:7px;color:#c8d2e0;'>"
                + colorizedToHtml(option.getHint(), TerminalColorContext::General)
                + "</div>";
        }

        if (!option.isEnabled())
        {
            html += "<div style='margin-top:8px;color:#ff6b7d;font-weight:700;'>Option actuellement verrouillée.</div>";
        }

        if (html.isEmpty())
        {
            html = "<div style='color:#9fb2c9;'>Aucun détail supplémentaire pour cette option.</div>";
        }

        return html;
    }

    QString buildComparisonDiffHtml(const MenuOption& refOpt, const MenuOption& curOpt)
    {
        QStringList diffLines;

        long long refPrice = 0;
        long long curPrice = 0;
        if (extractOptionPriceCopper(refOpt, refPrice) && extractOptionPriceCopper(curOpt, curPrice))
        {
            const long long delta = curPrice - refPrice;
            if (delta == 0)
            {
                diffLines << "<span style='color:#d6deea;'><b>Prix :</b> identique</span>";
            }
            else if (delta < 0)
            {
                const QString diffText = formatCompactCopperDelta(-delta);
                diffLines << QString("<span style='color:#5ef286;'><b>Prix :</b> B moins cher de %1</span>").arg(diffText.toHtmlEscaped());
            }
            else
            {
                const QString diffText = formatCompactCopperDelta(delta);
                diffLines << QString("<span style='color:#ffae42;'><b>Prix :</b> B plus cher de %1</span>").arg(diffText.toHtmlEscaped());
            }
        }

        if (refOpt.hasStructuredItemData() && curOpt.hasStructuredItemData())
        {
            const MenuOptionItemData& a = refOpt.getItemData();
            const MenuOptionItemData& b = curOpt.getItemData();

            long long refRewardCopper = 0;
            long long curRewardCopper = 0;
            if (!a.reward.empty() && !b.reward.empty()
                && parseCopperValueFromText(QString::fromStdString(a.reward), refRewardCopper)
                && parseCopperValueFromText(QString::fromStdString(b.reward), curRewardCopper))
            {
                const long long delta = curRewardCopper - refRewardCopper;
                if (delta > 0)
                {
                    diffLines << QString("<span style='color:#5ef286;'><b>Gain :</b> B rapporte +%1</span>")
                        .arg(formatCompactCopperDelta(delta).toHtmlEscaped());
                }
                else if (delta < 0)
                {
                    diffLines << QString("<span style='color:#ffae42;'><b>Gain :</b> A rapporte +%1</span>")
                        .arg(formatCompactCopperDelta(-delta).toHtmlEscaped());
                }
            }

            if (a.progress != b.progress && (!a.progress.empty() || !b.progress.empty()))
            {
                const QString prA = a.progress.empty() ? "—" : QString::fromStdString(a.progress);
                const QString prB = b.progress.empty() ? "—" : QString::fromStdString(b.progress);
                diffLines << QString("<span style='color:#7ab4ff;'><b>Avancement :</b> A (%1) vs B (%2)</span>")
                    .arg(prA.toHtmlEscaped(), prB.toHtmlEscaped());
            }
        }

        if (diffLines.isEmpty())
        {
            return {};
        }

        return "<table width='100%' cellspacing='0' cellpadding='6' style='background-color:#152b47;border:1px solid #3c6ea0;margin-bottom:8px;font-size:12px;'><tr><td>"
               "<span style='color:#ffe36e;font-weight:700;'>COMPARAISON RAPIDE (A vs B)</span><br/>"
               + diffLines.join("<br/>")
               + "</td></tr></table>";
    }
}

GameSessionScreen::GameSessionScreen(
    const std::string& accountName,
    const std::string& characterName,
    bool forceCharacterMenu,
    QWidget* parent
)
    : QWidget(parent),
      accountName(accountName),
      characterName(characterName),
      forceCharacterMenu(forceCharacterMenu)
{
    setFocusPolicy(Qt::StrongFocus);

    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(18, 12, 18, 14);
    rootLayout->setSpacing(10);

    // =========================================================
    // 1. PERMANENT TOP HUD BAR (2 responsive rows — zero overlap)
    // =========================================================
    hudFrame = new QFrame(this);
    hudFrame->setObjectName("hudBar");
    auto* hudVBox = new QVBoxLayout(hudFrame);
    hudVBox->setContentsMargins(14, 7, 14, 7);
    hudVBox->setSpacing(6);

    auto* hudTopRow = new QHBoxLayout();
    hudTopRow->setContentsMargins(0, 0, 0, 0);
    hudTopRow->setSpacing(10);

    hudIdentityLabel = new QLabel(
        QString("Compte : %1").arg(QString::fromStdString(accountName)),
        hudFrame
    );
    hudIdentityLabel->setStyleSheet("color: #ffe36e; font-size: 15px; font-weight: bold;");
    hudIdentityLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

    quickMenuButton = new QPushButton("Menu rapide", hudFrame);
    quickMenuButton->setObjectName("compactButton");
    quickMenuButton->setFocusPolicy(Qt::NoFocus);
    quickMenuButton->setEnabled(false);
    quickMenuButton->setToolTip("Ouvrir le Menu rapide hors combat (raccourci M).");

    disembodyButton = new QPushButton("Se désincarner", hudFrame);
    disembodyButton->setObjectName("compactSecondaryButton");
    disembodyButton->setToolTip("Revenir à la sélection des personnages du compte.");

    hudTopRow->addWidget(hudIdentityLabel, 1);
    hudTopRow->addWidget(quickMenuButton, 0);
    hudTopRow->addWidget(disembodyButton, 0);

    auto* hudBottomRow = new QHBoxLayout();
    hudBottomRow->setContentsMargins(0, 0, 0, 0);
    hudBottomRow->setSpacing(10);

    hudHpBar = new QProgressBar(hudFrame);
    hudHpBar->setRange(0, 100);
    hudHpBar->setValue(100);
    hudHpBar->setMinimumWidth(135);
    hudHpBar->setMaximumWidth(210);
    hudHpBar->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    hudHpBar->setFormat("PV : --/--");

    hudManaBar = new QProgressBar(hudFrame);
    hudManaBar->setRange(0, 100);
    hudManaBar->setValue(100);
    hudManaBar->setMinimumWidth(115);
    hudManaBar->setMaximumWidth(185);
    hudManaBar->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    hudManaBar->setFormat("Mana : --/--");
    hudManaBar->setStyleSheet(
        "QProgressBar::chunk { background-color: #7b61ff; border-radius: 5px; }"
    );

    hudMetaLabel = new QLabel("En attente du personnage...", hudFrame);
    hudMetaLabel->setTextFormat(Qt::RichText);
    hudMetaLabel->setWordWrap(true);
    hudMetaLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    hudMetaLabel->setStyleSheet("color: #d6deea; font-size: 13px;");

    hudBottomRow->addWidget(hudHpBar, 0);
    hudBottomRow->addWidget(hudManaBar, 0);
    hudBottomRow->addWidget(hudMetaLabel, 1);

    hudVBox->addLayout(hudTopRow);
    hudVBox->addLayout(hudBottomRow);

    hudHpBar->setVisible(false);
    hudManaBar->setVisible(false);

    // =========================================================
    // 2. MAIN CONTENT CARD (LOG + 2-COLUMN INSPECTOR + OPTIONS)
    // =========================================================
    mainCard = new QFrame(this);
    mainCard->setObjectName("rpgCard");
    auto* cardLayout = new QVBoxLayout(mainCard);
    cardLayout->setContentsMargins(20, 16, 20, 16);
    cardLayout->setSpacing(10);

    screenTitleLabel = new QLabel("DINOTOFU", mainCard);
    screenTitleLabel->setObjectName("sectionHeader");

    screenSubtitleLabel = new QLabel("", mainCard);
    screenSubtitleLabel->setObjectName("screenSubtitle");
    screenSubtitleLabel->setWordWrap(true);
    screenSubtitleLabel->setVisible(false);

    combatTacticalPanel = new CombatTacticalPanel(mainCard);

    contextBannerFrame = new QFrame(mainCard);
    contextBannerFrame->setStyleSheet(
        "QFrame { background-color: #161d29; border: 1px solid #354761; border-radius: 8px; padding: 6px 10px; }"
    );
    auto* contextBannerLayout = new QHBoxLayout(contextBannerFrame);
    contextBannerLayout->setContentsMargins(6, 4, 6, 4);
    contextBannerLabel = new QLabel("", contextBannerFrame);
    contextBannerLabel->setWordWrap(true);
    contextBannerLabel->setTextFormat(Qt::RichText);
    contextBannerLayout->addWidget(contextBannerLabel);
    contextBannerFrame->setVisible(false);

    auto* middleSplit = new QHBoxLayout();
    middleSplit->setSpacing(12);

    logView = new QTextBrowser(mainCard);
    logView->setObjectName("richLogView");
    logView->setOpenExternalLinks(false);
    logView->setMinimumHeight(180);

    detailPanel = new QFrame(mainCard);
    detailPanel->setObjectName("detailPanel");
    detailPanel->setMinimumWidth(280);
    detailPanel->setMaximumWidth(380);
    detailPanel->setVisible(false);

    auto* detailLayout = new QVBoxLayout(detailPanel);
    detailLayout->setContentsMargins(14, 12, 14, 12);
    detailLayout->setSpacing(8);

    detailTitleLabel = new QLabel("INSPECTION", detailPanel);
    detailTitleLabel->setStyleSheet("color: #ffe36e; font-size: 15px; font-weight: bold;");
    detailTitleLabel->setWordWrap(true);

    compareBar = new QWidget(detailPanel);
    auto* compareBarLayout = new QHBoxLayout(compareBar);
    compareBarLayout->setContentsMargins(0, 0, 0, 0);
    compareBarLayout->setSpacing(6);

    comparePinButton = new QPushButton("Épingler pour comparer [C]", compareBar);
    comparePinButton->setObjectName("comparePinButton");
    comparePinButton->setFocusPolicy(Qt::NoFocus);
    comparePinButton->setToolTip("Épingle l'élément inspecté (objet, arme, potion, quête...) pour le comparer en naviguant sur les autres.");

    compareClearButton = new QPushButton("Fermer [X]", compareBar);
    compareClearButton->setObjectName("compareClearButton");
    compareClearButton->setFocusPolicy(Qt::NoFocus);
    compareClearButton->setToolTip("Quitter le mode comparaison (raccourci X ou Échap).");
    compareClearButton->setVisible(false);

    compareBarLayout->addWidget(comparePinButton, 1);
    compareBarLayout->addWidget(compareClearButton, 0);
    compareBar->setVisible(false);

    detailContentView = new QTextBrowser(detailPanel);
    detailContentView->setObjectName("richLogView");
    detailContentView->setStyleSheet("border: none; background: transparent; padding: 0px;");

    detailLayout->addWidget(detailTitleLabel);
    detailLayout->addWidget(compareBar);
    detailLayout->addWidget(detailContentView, 1);

    middleSplit->addWidget(logView, 3);
    middleSplit->addWidget(detailPanel, 2);

    // =========================================================
    // 3. INTERACTIVE OPTIONS + PAGINATION + CONTINUE + INPUT
    // =========================================================
    optionsScroll = new QScrollArea(mainCard);
    optionsScroll->setWidgetResizable(true);
    optionsScroll->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    optionsScroll->setMinimumHeight(46);
    optionsScroll->setMaximumHeight(320);
    optionsScroll->setVisible(false);

    optionsContainer = new QWidget(optionsScroll);
    optionsGrid = new QGridLayout(optionsContainer);
    optionsGrid->setContentsMargins(2, 2, 6, 2);
    optionsGrid->setSpacing(6);
    optionsScroll->setWidget(optionsContainer);

    paginationBar = new QWidget(mainCard);
    paginationBar->setMaximumHeight(28);
    auto* pagLayout = new QHBoxLayout(paginationBar);
    pagLayout->setContentsMargins(2, 0, 2, 0);
    pagLayout->setSpacing(8);

    prevPageButton = new QPushButton("◀ Préc.", paginationBar);
    prevPageButton->setObjectName("paginationMiniButton");
    prevPageButton->setFocusPolicy(Qt::NoFocus);
    pageIndicatorLabel = new QLabel("Page 1 / 1", paginationBar);
    pageIndicatorLabel->setAlignment(Qt::AlignCenter);
    pageIndicatorLabel->setStyleSheet("color: #ffe36e; font-size: 11px; font-weight: bold;");
    nextPageButton = new QPushButton("Suiv. ▶", paginationBar);
    nextPageButton->setObjectName("paginationMiniButton");
    nextPageButton->setFocusPolicy(Qt::NoFocus);

    pagLayout->addWidget(prevPageButton);
    pagLayout->addStretch();
    pagLayout->addWidget(pageIndicatorLabel);
    pagLayout->addStretch();
    pagLayout->addWidget(nextPageButton);
    paginationBar->setVisible(false);

    continueBar = new QWidget(mainCard);
    auto* contLayout = new QHBoxLayout(continueBar);
    contLayout->setContentsMargins(0, 4, 0, 0);
    continueButton = new QPushButton("Continuer [Entrée]", continueBar);
    continueButton->setObjectName("compactButton");
    continueButton->setFocusPolicy(Qt::NoFocus);
    contLayout->addStretch();
    contLayout->addWidget(continueButton);
    contLayout->addStretch();
    continueBar->setVisible(false);

    inputBar = new QWidget(mainCard);
    auto* inLayout = new QHBoxLayout(inputBar);
    inLayout->setContentsMargins(0, 4, 0, 0);
    inLayout->setSpacing(10);
    textInputEdit = new QLineEdit(inputBar);
    textSubmitButton = new QPushButton("Valider [Entrée]", inputBar);
    textSubmitButton->setObjectName("compactButton");
    inLayout->addWidget(textInputEdit, 1);
    inLayout->addWidget(textSubmitButton);
    inputBar->setVisible(false);

    cardLayout->addWidget(screenTitleLabel);
    cardLayout->addWidget(screenSubtitleLabel);
    cardLayout->addWidget(combatTacticalPanel);
    cardLayout->addWidget(contextBannerFrame);
    cardLayout->addLayout(middleSplit, 1);
    cardLayout->addWidget(optionsScroll);
    cardLayout->addWidget(paginationBar);
    cardLayout->addWidget(continueBar);
    cardLayout->addWidget(inputBar);

    rootLayout->addWidget(hudFrame);
    rootLayout->addWidget(mainCard, 1);

    connect(quickMenuButton, &QPushButton::clicked, this, [this]()
    {
        if (combatThemeActive || Console::isActiveCombatLocked())
        {
            return;
        }
        if (quickMenuOptionAvailable)
        {
            submitChoice(90);
        }
        else if (TerminalInterface::isOutOfCombatQuickMenuAvailable())
        {
            submitChoice(TerminalInterface::GlobalQuickMenuSentinel);
        }
    });

    connect(disembodyButton, &QPushButton::clicked, this, [this]()
    {
        requestStop();
    });

    connect(prevPageButton, &QPushButton::clicked, this, [this]()
    {
        if (totalPages > 1 && currentPage > 0)
        {
            --currentPage;
            rebuildOptionButtons();
        }
        else if (enginePrevPageAvailable)
        {
            submitChoice(98);
        }
    });

    connect(nextPageButton, &QPushButton::clicked, this, [this]()
    {
        if (totalPages > 1 && currentPage + 1 < totalPages)
        {
            ++currentPage;
            rebuildOptionButtons();
        }
        else if (engineNextPageAvailable)
        {
            submitChoice(99);
        }
    });

    connect(continueButton, &QPushButton::clicked, this, [this]()
    {
        submitContinue();
    });

    connect(comparePinButton, &QPushButton::clicked, this, [this]()
    {
        toggleComparePinForCurrentOption();
    });

    connect(compareClearButton, &QPushButton::clicked, this, [this]()
    {
        clearComparePin();
    });

    auto submitInputLambda = [this]()
    {
        submitLine(textInputEdit->text().toStdString());
    };
    connect(textSubmitButton, &QPushButton::clicked, this, submitInputLambda);
    connect(textInputEdit, &QLineEdit::returnPressed, this, submitInputLambda);

    startEngineThread();
}

GameSessionScreen::~GameSessionScreen()
{
    requestStop();
    if (workerThread.joinable())
    {
        workerThread.join();
    }
    UiBridge::uninstall();
}

void GameSessionScreen::requestStop()
{
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        stopRequested = true;
    }
    stateCv.notify_all();
}

void GameSessionScreen::startEngineThread()
{
    UiBridgeCallbacks callbacks;

    callbacks.onRenderScreen = [this](const MenuScreen& screen, bool showPrompt)
    {
        (void)showPrompt;
        {
            std::lock_guard<std::mutex> lock(stateMutex);
            if (stopRequested) return;
        }
        QMetaObject::invokeMethod(
            this,
            [this, screen]()
            {
                renderMenuScreenOnUi(screen, false, 0, 0, true, false);
            },
            Qt::QueuedConnection
        );
    };

    callbacks.onAskMenuChoice = [this](
        const MenuScreen& screen,
        int minChoice,
        int maxChoice,
        const std::string& invalidMessage,
        bool fromOptionsOnly,
        bool allowDisabled
    ) -> int
    {
        (void)invalidMessage;
        {
            std::unique_lock<std::mutex> lock(stateMutex);
            if (stopRequested)
            {
                throw Console::ExitRequested();
            }
            waitingFor = WaitKind::Choice;
            responseReady = false;
        }

        QMetaObject::invokeMethod(
            this,
            [this, screen, minChoice, maxChoice, fromOptionsOnly, allowDisabled]()
            {
                renderMenuScreenOnUi(screen, true, minChoice, maxChoice, fromOptionsOnly, allowDisabled);
            },
            Qt::QueuedConnection
        );

        std::unique_lock<std::mutex> lock(stateMutex);
        stateCv.wait(lock, [this]() { return responseReady || stopRequested; });
        waitingFor = WaitKind::None;
        if (stopRequested)
        {
            throw Console::ExitRequested();
        }
        return choiceResponse;
    };

    callbacks.onPrintLine = [this](const std::string& text)
    {
        {
            std::lock_guard<std::mutex> lock(stateMutex);
            if (stopRequested) return;
        }
        QMetaObject::invokeMethod(
            this,
            [this, text]()
            {
                appendLogHtmlLine(AnsiRichText::toHtml(text));
            },
            Qt::QueuedConnection
        );
    };

    callbacks.onClear = [this]()
    {
        {
            std::lock_guard<std::mutex> lock(stateMutex);
            if (stopRequested) return;
        }
        QMetaObject::invokeMethod(
            this,
            [this]()
            {
                clearLogArea();
            },
            Qt::QueuedConnection
        );
    };

    callbacks.onWaitForEnter = [this]()
    {
        {
            std::unique_lock<std::mutex> lock(stateMutex);
            if (stopRequested)
            {
                throw Console::ExitRequested();
            }
            waitingFor = WaitKind::Enter;
            responseReady = false;
        }

        QMetaObject::invokeMethod(
            this,
            [this]()
            {
                showContinueControls();
            },
            Qt::QueuedConnection
        );

        std::unique_lock<std::mutex> lock(stateMutex);
        stateCv.wait(lock, [this]() { return responseReady || stopRequested; });
        waitingFor = WaitKind::None;
        if (stopRequested)
        {
            throw Console::ExitRequested();
        }
    };

    callbacks.onReadLine = [this](std::string& outLine) -> bool
    {
        {
            std::unique_lock<std::mutex> lock(stateMutex);
            if (stopRequested)
            {
                throw Console::ExitRequested();
            }
            waitingFor = WaitKind::Line;
            responseReady = false;
        }

        QMetaObject::invokeMethod(
            this,
            [this]()
            {
                const QString placeholder = QString::fromStdString(currentScreen.getInputPlaceholder());
                showTextInputControls(placeholder);
            },
            Qt::QueuedConnection
        );

        std::unique_lock<std::mutex> lock(stateMutex);
        stateCv.wait(lock, [this]() { return responseReady || stopRequested; });
        waitingFor = WaitKind::None;
        if (stopRequested)
        {
            throw Console::ExitRequested();
        }
        outLine = lineResponse;
        return true;
    };

    callbacks.onThemeChanged = [this](bool inCombat)
    {
        {
            std::lock_guard<std::mutex> lock(stateMutex);
            if (stopRequested) return;
        }
        QMetaObject::invokeMethod(
            this,
            [this, inCombat]()
            {
                applyCombatVisualTheme(inCombat);
            },
            Qt::QueuedConnection
        );
    };

    callbacks.onHudUpdated = [this](const UiHudSnapshot& hud)
    {
        {
            std::lock_guard<std::mutex> lock(stateMutex);
            if (stopRequested) return;
        }
        QMetaObject::invokeMethod(
            this,
            [this, hud]()
            {
                applyHudSnapshot(hud);
            },
            Qt::QueuedConnection
        );
    };

    callbacks.onCombatStateUpdated = [this](const GuiCombatStateSnapshot& snapshot)
    {
        {
            std::lock_guard<std::mutex> lock(stateMutex);
            if (stopRequested) return;
        }
        QMetaObject::invokeMethod(
            this,
            [this, snapshot]()
            {
                if (combatTacticalPanel != nullptr)
                {
                    combatTacticalPanel->updateCombatState(snapshot);
                }
            },
            Qt::QueuedConnection
        );
    };

    callbacks.onCombatStateCleared = [this]()
    {
        {
            std::lock_guard<std::mutex> lock(stateMutex);
            if (stopRequested) return;
        }
        QMetaObject::invokeMethod(
            this,
            [this]()
            {
                if (combatTacticalPanel != nullptr)
                {
                    combatTacticalPanel->clearState();
                }
            },
            Qt::QueuedConnection
        );
    };

    callbacks.onCombatInitiativeUpdated = [this](const std::vector<std::string>& order)
    {
        {
            std::lock_guard<std::mutex> lock(stateMutex);
            if (stopRequested) return;
        }
        QMetaObject::invokeMethod(
            this,
            [this, order]()
            {
                if (combatTacticalPanel != nullptr)
                {
                    combatTacticalPanel->updateInitiativeOrder(order);
                }
            },
            Qt::QueuedConnection
        );
    };

    UiBridge::install(std::move(callbacks));

    workerThread = std::thread([this]()
    {
        bool quitRequestedByGame = false;
        try
        {
            Game game;
            quitRequestedByGame = game.runFromGuiSession(accountName, characterName, forceCharacterMenu);
        }
        catch (const Console::ExitRequested&)
        {
        }
        catch (...)
        {
        }

        UiBridge::uninstall();

        QMetaObject::invokeMethod(
            this,
            [this, quitRequestedByGame]()
            {
                emit sessionEnded(quitRequestedByGame);
            },
            Qt::QueuedConnection
        );
    });
}

void GameSessionScreen::applyHudSnapshot(const UiHudSnapshot& hud)
{
    lastHudSnapshot = hud;
    if (!hud.active)
    {
        hudIdentityLabel->setText(
            QString("Compte : %1").arg(QString::fromStdString(hud.accountName.empty() ? accountName : hud.accountName))
        );
        hudHpBar->setVisible(false);
        hudManaBar->setVisible(false);
        hudMetaLabel->setText("Création ou sélection du personnage...");
        return;
    }

    const QString disguiseSuffix = hud.disguiseAlias.empty()
        ? QString()
        : QString("  [Masque : %1]").arg(QString::fromStdString(hud.disguiseAlias));
    hudIdentityLabel->setText(
        QString("%1%2  —  Niv. %3 %4 (%5)")
            .arg(QString::fromStdString(hud.playerName))
            .arg(disguiseSuffix)
            .arg(hud.level)
            .arg(QString::fromStdString(hud.className))
            .arg(QString::fromStdString(hud.raceName))
    );

    hudHpBar->setVisible(true);
    hudHpBar->setRange(0, std::max(1, hud.maxHp));
    hudHpBar->setValue(std::clamp(hud.hp, 0, std::max(1, hud.maxHp)));
    hudHpBar->setFormat(QString("PV : %1/%2").arg(hud.hp).arg(hud.maxHp));
    hudHpBar->setStyleSheet(
        QString("QProgressBar::chunk { background-color: %1; border-radius: 5px; }")
            .arg(AnsiRichText::hpColorHex(hud.hp, hud.maxHp))
    );

    hudManaBar->setVisible(hud.maxMana > 0);
    if (hud.maxMana > 0)
    {
        hudManaBar->setRange(0, hud.maxMana);
        hudManaBar->setValue(std::clamp(hud.mana, 0, hud.maxMana));
        hudManaBar->setFormat(QString("Mana : %1/%2").arg(hud.mana).arg(hud.maxMana));
    }

    QString metaParts;
    if (!hud.walletLine.empty())
    {
        metaParts += "<span style='color:#ffe36e;font-weight:700;'>"
            + QString::fromStdString(hud.walletLine).toHtmlEscaped() + "</span>";
    }
    if (!hud.cityName.empty())
    {
        if (!metaParts.isEmpty()) metaParts += " &nbsp;|&nbsp; ";
        metaParts += "Ville : <b>" + QString::fromStdString(hud.cityName).toHtmlEscaped() + "</b>";
    }
    if (!hud.dayPart.empty())
    {
        if (!metaParts.isEmpty()) metaParts += " &nbsp;|&nbsp; ";
        metaParts += colorizedToHtml(hud.dayPart, TerminalColorContext::General);
    }
    if (!hud.lunarBanner.empty())
    {
        if (!metaParts.isEmpty()) metaParts += " &nbsp;|&nbsp; ";
        const QString moonColor = QString::fromStdString(hud.lunarColorHex.empty() ? "#ffe36e" : hud.lunarColorHex);
        metaParts += "<span style='color:" + moonColor + ";font-weight:700;'>☾ "
            + QString::fromStdString(hud.lunarBanner).toHtmlEscaped() + "</span>";
    }
    hudMetaLabel->setText(metaParts);

    if (hud.inCombat != combatThemeActive)
    {
        applyCombatVisualTheme(hud.inCombat);
    }
    refreshContextualBannerForScreen(currentScreen.getScreenId());
}

void GameSessionScreen::refreshContextualBannerForScreen(const std::string& screenId)
{
    if (contextBannerFrame == nullptr || contextBannerLabel == nullptr) return;
    if (!lastHudSnapshot.active || combatThemeActive)
    {
        contextBannerFrame->setVisible(false);
        return;
    }

    const bool isWorldOrTravelScreen =
        screenId.find("city_travel") != std::string::npos
        || screenId.find("city_hub") != std::string::npos
        || screenId.find("exploration") != std::string::npos;

    const bool isCompanionScreen =
        screenId.find("dinotofu") != std::string::npos
        || screenId.find("companion") != std::string::npos;

    if (isWorldOrTravelScreen && !lastHudSnapshot.unlockedCities.empty())
    {
        QString html = "<span style='color:#ffe36e;font-weight:700;'>CARTE DU MONDE (lieux débloqués uniquement) :</span> &nbsp;";
        for (const UiWorldMapNode& node : lastHudSnapshot.unlockedCities)
        {
            if (node.current)
            {
                html += "<span style='background:#1f3b5c;color:#ffe36e;border:1px solid #ffe36e;padding:2px 6px;border-radius:4px;font-weight:700;'>★ "
                    + QString::fromStdString(node.name).toHtmlEscaped() + " (Ici)</span> &nbsp;";
            }
            else if (node.visited)
            {
                html += "<span style='background:#1d2e42;color:#8ad8ff;padding:2px 6px;border-radius:4px;'>"
                    + QString::fromStdString(node.name).toHtmlEscaped() + "</span> &nbsp;";
            }
            else
            {
                // Règle anti-spoil stricte : filtre gris/brumeux sur les villes débloquées mais jamais encore visitées.
                html += "<span style='background:#2b313a;color:#8e97a4;padding:2px 6px;border-radius:4px;font-style:italic;'>[Brume] "
                    + QString::fromStdString(node.name).toHtmlEscaped() + "</span> &nbsp;";
            }
        }
        contextBannerLabel->setText(html);
        contextBannerFrame->setVisible(true);
        return;
    }

    if (isCompanionScreen)
    {
        contextBannerLabel->setText(
            "<span style='color:#5ef286;font-weight:700;'>[COMPAGNON DINOTOFU]</span> "
            "<span style='color:#e4ebf5;'>« Je garde un œil sur tes quêtes, tes stats et le cycle lunaire — choisis une piste ci-dessous ! »</span>"
        );
        contextBannerFrame->setVisible(true);
        return;
    }

    contextBannerFrame->setVisible(false);
}

void GameSessionScreen::applyCombatVisualTheme(bool combat)
{
    const bool combatLocked = combat || Console::isActiveCombatLocked();
    combatThemeActive = combatLocked;
    if (disembodyButton != nullptr)
    {
        disembodyButton->setEnabled(!combatLocked);
        disembodyButton->setToolTip(
            combatLocked
                ? "Impossible de se désincarner en plein combat."
                : "Revenir à la sélection des personnages du compte."
        );
    }
    mainCard->setObjectName(combat ? "combatCard" : "rpgCard");
    hudFrame->setObjectName(combat ? "hudBarCombat" : "hudBar");
    logView->setObjectName(combat ? "combatLogView" : "richLogView");

    for (QWidget* w : {static_cast<QWidget*>(mainCard), static_cast<QWidget*>(hudFrame), static_cast<QWidget*>(logView)})
    {
        w->style()->unpolish(w);
        w->style()->polish(w);
        w->update();
    }
}

void GameSessionScreen::appendLogHtmlLine(const QString& htmlLine)
{
    // QTextEdit::append() devine si le texte est HTML via Qt::mightBeRichText().
    // Sans balise <...>, une ligne échappée comme "A -&gt; B" serait affichée en texte brut !
    // Envelopper dans <div> garantit un rendu HTML constant sur 100 % des lignes.
    const QString wrapped = htmlLine.startsWith("<div")
        ? htmlLine
        : ("<div>" + (htmlLine.isEmpty() ? QString("&nbsp;") : htmlLine) + "</div>");
    logView->append(wrapped);
    if (QScrollBar* sb = logView->verticalScrollBar())
    {
        sb->setValue(sb->maximum());
    }
}

void GameSessionScreen::clearLogArea()
{
    logView->clear();
    hasUnreadNonInteractiveNotice = false;
}

void GameSessionScreen::hideInteractiveInputs()
{
    optionsScroll->setVisible(false);
    paginationBar->setVisible(false);
    continueBar->setVisible(false);
    inputBar->setVisible(false);
    quickMenuOptionAvailable = false;
    if (quickMenuButton != nullptr)
    {
        quickMenuButton->setEnabled(false);
        quickMenuButton->setToolTip("Disponible hors combat depuis le menu principal ou après un combat (raccourci M).");
    }
}

void GameSessionScreen::renderMenuScreenOnUi(
    const MenuScreen& screen,
    bool interactiveChoice,
    int minChoice,
    int maxChoice,
    bool fromOptionsOnly,
    bool allowDisabled
)
{
    currentScreen = screen;
    currentInteractiveChoice = interactiveChoice;
    currentMinChoice = minChoice;
    currentMaxChoice = maxChoice;
    currentFromOptionsOnly = fromOptionsOnly;
    currentAllowDisabled = allowDisabled;
    currentPage = 0;

    // Conserve l'objet/quête épinglé en comparaison tant qu'on reste sur le même écran
    // (ex: changement de page dans une boutique ou le journal de quêtes), et le nettoie ailleurs.
    const std::string newCompareContext = screen.getScreenId() + "|" + screen.getTitle();
    if (!interactiveChoice || (hasComparePinned && newCompareContext != compareScreenContextKey))
    {
        clearComparePin();
    }

    const bool combatScreen = Console::isActiveCombatLocked() || isCombatScreenId(screen.getScreenId());
    applyCombatVisualTheme(combatScreen);
    refreshContextualBannerForScreen(screen.getScreenId());

    const TerminalColorContext ctx = combatScreen
        ? TerminalColorContext::Combat
        : TerminalColorizer::inferContextForScreenId(screen.getScreenId());

    const QString titleText = QString::fromStdString(UiLocalizationSystem::translate(screen.getTitle()));
    screenTitleLabel->setText(titleText.isEmpty() ? "DINOTOFU" : titleText);

    if (!screen.getSubtitles().empty())
    {
        QStringList subs;
        for (const std::string& sub : screen.getSubtitles())
        {
            subs << QString::fromStdString(UiLocalizationSystem::translate(sub));
        }
        screenSubtitleLabel->setText(subs.join("  •  "));
        screenSubtitleLabel->setVisible(true);
    }
    else
    {
        screenSubtitleLabel->setVisible(false);
    }

    if (!interactiveChoice)
    {
        // Append informational screens/combat messages cleanly so battle history stays readable!
        if (!titleText.isEmpty())
        {
            appendLogHtmlLine(
                "<div style='margin-top:6px;margin-bottom:4px;color:#ffe36e;font-weight:700;'>"
                "━━━ " + titleText.toHtmlEscaped() + " ━━━</div>"
            );
        }
        for (const std::string& line : screen.getLines())
        {
            appendLogHtmlLine(colorizedToHtml(line, ctx));
        }
        for (const std::string& footer : screen.getFooterLines())
        {
            appendLogHtmlLine("<span style='color:#b8c4d4;'>" + colorizedToHtml(footer, ctx) + "</span>");
        }
        if (screen.getOptions().empty())
        {
            detailPanel->setVisible(false);
            optionsScroll->setVisible(false);
            paginationBar->setVisible(false);
        }
        hasUnreadNonInteractiveNotice = true;
        return;
    }

    // Interactive menu choice screen
    if (!combatScreen)
    {
        if (hasUnreadNonInteractiveNotice)
        {
            // Preserve the non-interactive notice just printed before this menu so it never flashes away!
            appendLogHtmlLine("<div style='margin-top:8px;margin-bottom:6px;border-top:1px solid #2b4c7a;'></div>");
            hasUnreadNonInteractiveNotice = false;
        }
        else
        {
            // Outside combat, keep menu screen crisp and focused on current screen's text
            logView->clear();
        }
    }
    else if (!titleText.isEmpty())
    {
        appendLogHtmlLine(
            "<div style='margin-top:6px;margin-bottom:4px;color:#ffae42;font-weight:700;'>"
            "⚔ " + titleText.toHtmlEscaped() + "</div>"
        );
    }

    for (const std::string& line : screen.getLines())
    {
        appendLogHtmlLine(colorizedToHtml(line, ctx));
    }
    for (const std::string& footer : screen.getFooterLines())
    {
        appendLogHtmlLine("<span style='color:#b8c4d4;'>" + colorizedToHtml(footer, ctx) + "</span>");
    }

    hideInteractiveInputs();
    rebuildOptionButtons();
}

int GameSessionScreen::computeOptionColumns() const
{
    const int w = width();
    if (w < 980)
    {
        return 1;
    }
    if (w < 1340)
    {
        return 2;
    }
    return 3;
}

void GameSessionScreen::rebuildOptionButtons()
{
    activeOptionButtons.clear();
    activeButtonOptions.clear();
    selectedButtonIndex = -1;
    inspectedButtonIndex = -1;
    while (QLayoutItem* item = optionsGrid->takeAt(0))
    {
        if (QWidget* w = item->widget())
        {
            w->deleteLater();
        }
        delete item;
    }

    std::vector<MenuOption> regularOptions;
    currentPinnedOptions.clear();
    quickMenuOptionAvailable = false;
    enginePrevPageAvailable = false;
    engineNextPageAvailable = false;
    bool hasAnyDetail = false;

    for (const MenuOption& opt : currentScreen.getOptions())
    {
        if (!currentFromOptionsOnly)
        {
            if (opt.getNumber() < currentMinChoice || opt.getNumber() > currentMaxChoice)
            {
                continue;
            }
        }
        // Sortir "90 : Menu rapide" de la liste pour l'épingler en bouton constant dans le HUD en haut !
        if (opt.getNumber() == 90 && (opt.isEnabled() || currentAllowDisabled))
        {
            quickMenuOptionAvailable = true;
            continue;
        }
        // Sortir les options de pagination moteur (98 / 99) de la grille pour les mettre dans la mini barre fine en bas.
        if (opt.getNumber() == 98 && (opt.isEnabled() || currentAllowDisabled))
        {
            enginePrevPageAvailable = true;
            continue;
        }
        if (opt.getNumber() == 99 && (opt.isEnabled() || currentAllowDisabled))
        {
            engineNextPageAvailable = true;
            continue;
        }
        const ParsedOptionDisplay previewParsed = parseOptionDisplay(opt);
        if (opt.hasStructuredItemData() || !opt.getHint().empty() || !previewParsed.extraSegments.isEmpty())
        {
            hasAnyDetail = true;
        }
        if (isSpecialPinnedOption(opt))
        {
            currentPinnedOptions.push_back(opt);
        }
        else
        {
            regularOptions.push_back(opt);
        }
    }

    if (quickMenuButton != nullptr)
    {
        const bool canQuickMenu = !combatThemeActive
            && !Console::isActiveCombatLocked()
            && (quickMenuOptionAvailable || TerminalInterface::isOutOfCombatQuickMenuAvailable());
        quickMenuButton->setEnabled(canQuickMenu);
        quickMenuButton->setToolTip(
            canQuickMenu
                ? "Ouvrir le Menu rapide : personnage, inventaire, quêtes, monde, paramètres, sauvegarde (raccourci M)."
                : ((combatThemeActive || Console::isActiveCombatLocked())
                    ? "Indisponible pendant un combat."
                    : "Déjà ouvert ou indisponible sur cet écran.")
        );
    }

    // If screen declared no options (raw numeric range), generate range buttons cleanly
    if (regularOptions.empty() && currentPinnedOptions.empty() && !quickMenuOptionAvailable
        && !currentFromOptionsOnly && currentMaxChoice >= currentMinChoice && (currentMaxChoice - currentMinChoice) <= 40)
    {
        for (int n = currentMinChoice; n <= currentMaxChoice; ++n)
        {
            MenuOption opt(n, n == 0 ? "Retour" : ("Choix " + std::to_string(n)));
            if (n == 0) currentPinnedOptions.push_back(opt);
            else regularOptions.push_back(opt);
        }
    }

    totalPages = std::max<std::size_t>(1, (regularOptions.size() + kItemsPerPage - 1) / kItemsPerPage);
    if (currentPage >= totalPages)
    {
        currentPage = totalPages - 1;
    }

    currentPageDisplayedOptions.clear();
    const std::size_t startIdx = currentPage * kItemsPerPage;
    const std::size_t endIdx = std::min(regularOptions.size(), startIdx + kItemsPerPage);
    for (std::size_t i = startIdx; i < endIdx; ++i)
    {
        currentPageDisplayedOptions.push_back(regularOptions[i]);
    }

    // Grille adaptative selon la largeur réelle : étroit = 1, moyen = 2, large = 3 par ligne.
    const int cols = computeOptionColumns();
    lastColumnCount = cols;

    int row = 0;
    int col = 0;

    auto addOptionButton = [&](const MenuOption& opt, int displayHotkey, bool isPinned)
    {
        const ParsedOptionDisplay parsed = parseOptionDisplay(opt);
        const bool isCompareRef = hasComparePinned && isSameOptionForCompare(opt, comparePinnedOption);

        QString prefix;
        if (displayHotkey >= 1 && displayHotkey <= 9 && !isPinned)
        {
            prefix = QString("[%1]  ").arg(displayHotkey);
        }
        else
        {
            prefix = QString("[%1]  ").arg(opt.getNumber());
        }
        if (isCompareRef)
        {
            prefix = "★ " + prefix;
        }

        // Bouton épuré : uniquement Titre + (statut court). Prix et infos détaillées dans le panneau d'inspection !
        QString fullBtnText = prefix + parsed.title;
        if (!parsed.shortStatus.isEmpty())
        {
            fullBtnText += QString(" (%1)").arg(parsed.shortStatus);
        }

        auto* btn = new QPushButton(optionsContainer);
        if (!opt.isEnabled())
        {
            btn->setObjectName("lockedOptionButton");
            btn->setEnabled(currentAllowDisabled);
        }
        else if (isPinned)
        {
            btn->setObjectName("specialOptionButton");
        }
        else if (combatThemeActive)
        {
            btn->setObjectName("combatActionButton");
        }
        else
        {
            btn->setObjectName("optionButton");
        }

        const int listIndex = static_cast<int>(activeOptionButtons.size());
        btn->setFocusPolicy(Qt::NoFocus);
        btn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        btn->setProperty("optionNumber", opt.getNumber());
        btn->setProperty("isPinnedOption", isPinned);
        btn->setProperty("optionListIndex", listIndex);
        btn->setProperty("keyboardSelected", false);
        btn->setProperty("comparePinned", isCompareRef);
        btn->setProperty("fullButtonText", fullBtnText);

        QString tooltipText = parsed.title;
        if (!parsed.shortStatus.isEmpty())
        {
            tooltipText += " (" + parsed.shortStatus + ")";
        }
        if (!parsed.extraSegments.isEmpty())
        {
            tooltipText += "\n" + parsed.extraSegments.join(" | ");
        }
        btn->setToolTip(tooltipText);
        btn->installEventFilter(this);

        const int chosenNumber = opt.getNumber();
        connect(btn, &QPushButton::clicked, this, [this, chosenNumber]()
        {
            submitChoice(chosenNumber);
        });

        optionsGrid->addWidget(btn, row, col);
        activeOptionButtons.push_back(btn);
        activeButtonOptions.push_back(opt);

        ++col;
        if (col >= cols)
        {
            col = 0;
            ++row;
        }
    };

    for (std::size_t i = 0; i < currentPageDisplayedOptions.size(); ++i)
    {
        addOptionButton(currentPageDisplayedOptions[i], static_cast<int>(i + 1), false);
    }

    if (col != 0)
    {
        col = 0;
        ++row;
    }

    for (const MenuOption& pinned : currentPinnedOptions)
    {
        addOptionButton(pinned, pinned.getNumber(), true);
    }

    refreshOptionButtonElisions();

    const int totalRows = (col == 0) ? row : (row + 1);
    const int desiredHeight = std::max(54, totalRows * 48 + 16);
    const int maxAllowedHeight = std::max(160, std::min(360, (height() > 0 ? height() : 720) * 46 / 100));
    optionsScroll->setFixedHeight(std::min(desiredHeight, maxAllowedHeight));
    optionsScroll->setVisible(true);

    if (totalPages > 1)
    {
        prevPageButton->setEnabled(currentPage > 0);
        nextPageButton->setEnabled(currentPage + 1 < totalPages);
        pageIndicatorLabel->setText(QString("Page %1 / %2  (← / →)").arg(currentPage + 1).arg(totalPages));
        paginationBar->setVisible(true);
    }
    else if (enginePrevPageAvailable || engineNextPageAvailable)
    {
        prevPageButton->setEnabled(enginePrevPageAvailable);
        nextPageButton->setEnabled(engineNextPageAvailable);
        pageIndicatorLabel->setText("Navigation pages  (← / →)");
        paginationBar->setVisible(true);
    }
    else
    {
        paginationBar->setVisible(false);
    }

    // Active le panneau d'inspection dès qu'il y a des détails ou au moins 2 choix comparables.
    const bool canCompareHere = (regularOptions.size() >= 2) || hasComparePinned;
    compareBar->setVisible(canCompareHere);
    detailPanel->setVisible(hasAnyDetail || hasComparePinned);
    if (!activeOptionButtons.empty())
    {
        setSelectedOptionIndex(0);
    }

    setFocus();
}

void GameSessionScreen::refreshOptionButtonElisions()
{
    if (activeOptionButtons.empty())
    {
        return;
    }
    const int cols = std::max(1, lastColumnCount);
    const int viewportWidth = (optionsScroll != nullptr && optionsScroll->viewport() != nullptr && optionsScroll->viewport()->width() > 100)
        ? optionsScroll->viewport()->width()
        : std::max(420, (width() > 0 ? width() : 1200) - 90);
    const int spacing = (optionsGrid != nullptr) ? optionsGrid->horizontalSpacing() : 6;
    const int perButtonWidth = std::max(140, (viewportWidth - spacing * (cols - 1) - 18) / cols);
    const int textBudget = std::max(96, perButtonWidth - 28);

    for (QPushButton* btn : activeOptionButtons)
    {
        if (btn == nullptr) continue;
        const QString fullText = btn->property("fullButtonText").toString();
        const QFontMetrics fm(btn->font());
        QString elided = fm.elidedText(fullText, Qt::ElideRight, textBudget);
        // Échappe '&' après élision pour que Qt n'en fasse pas un raccourci mnémonique.
        elided.replace('&', "&&");
        btn->setText(elided);
    }
}

bool GameSessionScreen::isSameOptionForCompare(const MenuOption& a, const MenuOption& b) const
{
    if (!a.getActionId().empty() && !b.getActionId().empty())
    {
        return a.getActionId() == b.getActionId() && a.getNumber() == b.getNumber();
    }
    return a.getNumber() == b.getNumber() && a.getLabel() == b.getLabel();
}

void GameSessionScreen::refreshComparePinnedButtonStyles()
{
    for (std::size_t i = 0; i < activeOptionButtons.size() && i < activeButtonOptions.size(); ++i)
    {
        QPushButton* btn = activeOptionButtons[i];
        if (btn == nullptr) continue;
        const bool isRef = hasComparePinned && isSameOptionForCompare(activeButtonOptions[i], comparePinnedOption);
        btn->setProperty("comparePinned", isRef);
        QString fullText = btn->property("fullButtonText").toString();
        if (isRef && !fullText.startsWith("★ "))
        {
            fullText = "★ " + fullText;
            btn->setProperty("fullButtonText", fullText);
        }
        else if (!isRef && fullText.startsWith("★ "))
        {
            fullText = fullText.mid(2);
            btn->setProperty("fullButtonText", fullText);
        }
        btn->style()->unpolish(btn);
        btn->style()->polish(btn);
    }
    refreshOptionButtonElisions();
}

void GameSessionScreen::toggleComparePinForCurrentOption()
{
    const int targetIdx = (inspectedButtonIndex >= 0 && inspectedButtonIndex < static_cast<int>(activeButtonOptions.size()))
        ? inspectedButtonIndex
        : selectedButtonIndex;
    if (targetIdx < 0 || targetIdx >= static_cast<int>(activeButtonOptions.size()))
    {
        return;
    }

    const MenuOption& chosen = activeButtonOptions[static_cast<std::size_t>(targetIdx)];
    if (hasComparePinned && isSameOptionForCompare(chosen, comparePinnedOption))
    {
        clearComparePin();
        return;
    }

    hasComparePinned = true;
    comparePinnedOption = chosen;
    compareScreenContextKey = currentScreen.getScreenId() + "|" + currentScreen.getTitle();
    detailPanel->setMinimumWidth(460);
    detailPanel->setMaximumWidth(620);
    detailPanel->setVisible(true);
    compareClearButton->setVisible(true);
    refreshComparePinnedButtonStyles();
    updateDetailPanelForOption(&chosen);
}

void GameSessionScreen::clearComparePin()
{
    const bool wasPinned = hasComparePinned;
    hasComparePinned = false;
    compareScreenContextKey.clear();
    if (detailPanel != nullptr)
    {
        detailPanel->setMinimumWidth(280);
        detailPanel->setMaximumWidth(380);
    }
    if (compareClearButton != nullptr)
    {
        compareClearButton->setVisible(false);
    }
    if (wasPinned)
    {
        refreshComparePinnedButtonStyles();
        const int idx = (inspectedButtonIndex >= 0 && inspectedButtonIndex < static_cast<int>(activeButtonOptions.size()))
            ? inspectedButtonIndex
            : selectedButtonIndex;
        if (idx >= 0 && idx < static_cast<int>(activeButtonOptions.size()))
        {
            updateDetailPanelForOption(&activeButtonOptions[static_cast<std::size_t>(idx)]);
        }
    }
}

void GameSessionScreen::setSelectedOptionIndex(int index)
{
    if (activeOptionButtons.empty())
    {
        selectedButtonIndex = -1;
        inspectedButtonIndex = -1;
        return;
    }

    const int count = static_cast<int>(activeOptionButtons.size());
    const int wrapped = ((index % count) + count) % count;

    if (wrapped == selectedButtonIndex)
    {
        inspectedButtonIndex = wrapped;
        if (selectedButtonIndex >= 0 && selectedButtonIndex < static_cast<int>(activeButtonOptions.size()))
        {
            updateDetailPanelForOption(&activeButtonOptions[static_cast<std::size_t>(selectedButtonIndex)]);
        }
        return;
    }

    if (selectedButtonIndex >= 0 && selectedButtonIndex < count)
    {
        QPushButton* prevBtn = activeOptionButtons[static_cast<std::size_t>(selectedButtonIndex)];
        prevBtn->setProperty("keyboardSelected", false);
        prevBtn->style()->unpolish(prevBtn);
        prevBtn->style()->polish(prevBtn);
    }

    selectedButtonIndex = wrapped;
    inspectedButtonIndex = wrapped;
    QPushButton* nextBtn = activeOptionButtons[static_cast<std::size_t>(selectedButtonIndex)];
    nextBtn->setProperty("keyboardSelected", true);
    nextBtn->style()->unpolish(nextBtn);
    nextBtn->style()->polish(nextBtn);
    optionsScroll->ensureWidgetVisible(nextBtn, 16, 16);

    if (selectedButtonIndex >= 0 && selectedButtonIndex < static_cast<int>(activeButtonOptions.size()))
    {
        updateDetailPanelForOption(&activeButtonOptions[static_cast<std::size_t>(selectedButtonIndex)]);
    }
}

void GameSessionScreen::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    if (optionsScroll != nullptr && optionsScroll->isVisible() && currentInteractiveChoice)
    {
        const int desiredCols = computeOptionColumns();
        if (desiredCols != lastColumnCount)
        {
            const int preservedIndex = selectedButtonIndex;
            rebuildOptionButtons();
            if (preservedIndex >= 0 && preservedIndex < static_cast<int>(activeOptionButtons.size()))
            {
                setSelectedOptionIndex(preservedIndex);
            }
        }
        else if (optionsGrid != nullptr)
        {
            const int totalRows = std::max(1, optionsGrid->rowCount());
            const int desiredHeight = std::max(54, totalRows * 48 + 16);
            const int maxAllowedHeight = std::max(160, std::min(360, (height() > 0 ? height() : 720) * 46 / 100));
            optionsScroll->setFixedHeight(std::min(desiredHeight, maxAllowedHeight));
            refreshOptionButtonElisions();
        }
    }
}

void GameSessionScreen::updateDetailPanelForOption(const MenuOption* option)
{
    if (!option)
    {
        detailTitleLabel->setText("INSPECTION");
        detailContentView->clear();
        return;
    }

    const ParsedOptionDisplay curParsed = parseOptionDisplay(*option);

    if (!hasComparePinned)
    {
        detailTitleLabel->setText(curParsed.title);
        if (comparePinButton != nullptr)
        {
            comparePinButton->setText("Épingler pour comparer [C]");
        }
        detailContentView->setHtml(buildOptionDetailsBodyHtml(*option));
        return;
    }

    // Mode comparaison actif : affiche la référence épinglée (A) et l'élément actuellement survolé/sélectionné (B).
    const ParsedOptionDisplay refParsed = parseOptionDisplay(comparePinnedOption);
    const bool sameAsRef = isSameOptionForCompare(*option, comparePinnedOption);

    detailTitleLabel->setText("COMPARAISON  A  vs  B");
    if (comparePinButton != nullptr)
    {
        comparePinButton->setText(sameAsRef ? "Retirer la réf. [C]" : "Remplacer réf. A [C]");
    }

    QString html;
    if (!sameAsRef)
    {
        html += buildComparisonDiffHtml(comparePinnedOption, *option);
    }

    const QString cardA =
        "<table width='100%' cellspacing='0' cellpadding='6' style='background-color:#0f2b44;border:1px solid #59d5ff;font-size:12px;'><tr><td>"
        "<span style='color:#6ef2ff;font-size:11px;font-weight:700;'>★ RÉFÉRENCE (A)</span><br/>"
        "<span style='color:#ffffff;font-size:13px;font-weight:700;'>" + refParsed.title.toHtmlEscaped() + "</span>"
        "<div style='margin-top:5px;'>" + buildOptionDetailsBodyHtml(comparePinnedOption) + "</div>"
        "</td></tr></table>";

    QString cardB;
    if (sameAsRef)
    {
        cardB =
            "<table width='100%' cellspacing='0' cellpadding='6' style='background-color:#142238;border:1px solid #4e6c90;font-size:12px;'><tr><td style='color:#b8cbe0;'>"
            "<b>Sélection (B)</b><br/><br/>"
            "Survole ou navigue avec les flèches sur un autre objet, arme, potion ou quête (même sur une autre page) pour comparer côte à côte."
            "</td></tr></table>";
    }
    else
    {
        cardB =
            "<table width='100%' cellspacing='0' cellpadding='6' style='background-color:#2b2210;border:1px solid #f4c44c;font-size:12px;'><tr><td>"
            "<span style='color:#ffe36e;font-size:11px;font-weight:700;'>SÉLECTION (B)</span><br/>"
            "<span style='color:#ffffff;font-size:13px;font-weight:700;'>" + curParsed.title.toHtmlEscaped() + "</span>"
            "<div style='margin-top:5px;'>" + buildOptionDetailsBodyHtml(*option) + "</div>"
            "</td></tr></table>";
    }

    // Affichage côte à côte A (gauche) / B (droite) pour comparer d'un seul coup d'œil sans scroller !
    html += "<table width='100%' cellspacing='4' cellpadding='0'><tr>"
            "<td width='50%' valign='top'>" + cardA + "</td>"
            "<td width='50%' valign='top'>" + cardB + "</td>"
            "</tr></table>";

    detailContentView->setHtml(html);
}

void GameSessionScreen::showContinueControls()
{
    hideInteractiveInputs();
    continueBar->setVisible(true);
    setFocus();
}

void GameSessionScreen::showTextInputControls(const QString& placeholder)
{
    hideInteractiveInputs();
    textInputEdit->clear();
    textInputEdit->setPlaceholderText(
        placeholder.isEmpty() ? "Saisis ta réponse puis appuie sur Entrée..." : placeholder
    );
    inputBar->setVisible(true);
    textInputEdit->setFocus();
}

void GameSessionScreen::submitChoice(int choice)
{
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        if (waitingFor != WaitKind::Choice) return;
        choiceResponse = choice;
        responseReady = true;
    }
    hideInteractiveInputs();
    stateCv.notify_all();
}

void GameSessionScreen::submitLine(const std::string& text)
{
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        if (waitingFor != WaitKind::Line) return;
        lineResponse = text;
        responseReady = true;
    }
    hideInteractiveInputs();
    stateCv.notify_all();
}

void GameSessionScreen::submitContinue()
{
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        if (waitingFor != WaitKind::Enter) return;
        responseReady = true;
    }
    hideInteractiveInputs();
    stateCv.notify_all();
}

bool GameSessionScreen::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::Enter)
    {
        if (auto* btn = qobject_cast<QPushButton*>(watched))
        {
            const int listIdx = btn->property("optionListIndex").toInt();
            if (listIdx >= 0 && listIdx < static_cast<int>(activeButtonOptions.size()))
            {
                inspectedButtonIndex = listIdx;
                updateDetailPanelForOption(&activeButtonOptions[static_cast<std::size_t>(listIdx)]);
            }
        }
    }
    return QWidget::eventFilter(watched, event);
}

void GameSessionScreen::keyPressEvent(QKeyEvent* event)
{
    if (inputBar->isVisible() && textInputEdit->hasFocus())
    {
        QWidget::keyPressEvent(event);
        return;
    }

    if (continueBar->isVisible())
    {
        if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter || event->key() == Qt::Key_Space)
        {
            submitContinue();
            event->accept();
            return;
        }
    }

    if (optionsScroll->isVisible())
    {
        if (event->key() == Qt::Key_Up && !activeOptionButtons.empty())
        {
            setSelectedOptionIndex(selectedButtonIndex - 1);
            event->accept();
            return;
        }
        if (event->key() == Qt::Key_Down && !activeOptionButtons.empty())
        {
            setSelectedOptionIndex(selectedButtonIndex + 1);
            event->accept();
            return;
        }
        if ((event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter || event->key() == Qt::Key_Space)
            && selectedButtonIndex >= 0
            && selectedButtonIndex < static_cast<int>(activeButtonOptions.size()))
        {
            const MenuOption& opt = activeButtonOptions[static_cast<std::size_t>(selectedButtonIndex)];
            if (opt.isEnabled() || currentAllowDisabled)
            {
                submitChoice(opt.getNumber());
                event->accept();
                return;
            }
        }
        if (event->key() == Qt::Key_C && compareBar != nullptr && compareBar->isVisible())
        {
            toggleComparePinForCurrentOption();
            event->accept();
            return;
        }
        if (event->key() == Qt::Key_X && hasComparePinned)
        {
            clearComparePin();
            event->accept();
            return;
        }
        if (event->key() == Qt::Key_M && !combatThemeActive && !Console::isActiveCombatLocked())
        {
            if (quickMenuOptionAvailable)
            {
                submitChoice(90);
                event->accept();
                return;
            }
            if (TerminalInterface::isOutOfCombatQuickMenuAvailable())
            {
                submitChoice(TerminalInterface::GlobalQuickMenuSentinel);
                event->accept();
                return;
            }
        }
        if (event->key() >= Qt::Key_1 && event->key() <= Qt::Key_9)
        {
            const std::size_t idx = static_cast<std::size_t>(event->key() - Qt::Key_1);
            if (idx < currentPageDisplayedOptions.size())
            {
                const MenuOption& opt = currentPageDisplayedOptions[idx];
                if (opt.isEnabled() || currentAllowDisabled)
                {
                    submitChoice(opt.getNumber());
                    event->accept();
                    return;
                }
            }
        }
        else if (event->key() == Qt::Key_Escape && hasComparePinned)
        {
            clearComparePin();
            event->accept();
            return;
        }
        else if (event->key() == Qt::Key_0 || event->key() == Qt::Key_Escape)
        {
            for (const MenuOption& opt : currentPinnedOptions)
            {
                if (opt.getNumber() == 0 && (opt.isEnabled() || currentAllowDisabled))
                {
                    submitChoice(0);
                    event->accept();
                    return;
                }
            }
        }
        else if (event->key() == Qt::Key_Left)
        {
            if (totalPages > 1 && currentPage > 0)
            {
                --currentPage;
                rebuildOptionButtons();
                event->accept();
                return;
            }
            if (enginePrevPageAvailable)
            {
                submitChoice(98);
                event->accept();
                return;
            }
        }
        else if (event->key() == Qt::Key_Right)
        {
            if (totalPages > 1 && currentPage + 1 < totalPages)
            {
                ++currentPage;
                rebuildOptionButtons();
                event->accept();
                return;
            }
            if (engineNextPageAvailable)
            {
                submitChoice(99);
                event->accept();
                return;
            }
        }
    }

    QWidget::keyPressEvent(event);
}
