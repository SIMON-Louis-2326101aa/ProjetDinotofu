// EN: AccountTitlesScreen.cpp renders account-wide titles with gold headers, silver-gray details, spacing, and primary category totals.
// FR: AccountTitlesScreen.cpp affiche les titres du compte avec noms dorés, détails gris argenté, espacements et totaux par catégorie principale.

#include "AccountTitlesScreen.hpp"

#include "progression/TitleCatalog.hpp"
#include "save/SaveManager.hpp"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QTabWidget>
#include <QTextBrowser>
#include <QVBoxLayout>

#include <algorithm>
#include <map>
#include <set>
#include <vector>

namespace
{
    QString htmlEscape(const std::string& text)
    {
        return QString::fromStdString(text).toHtmlEscaped();
    }
}

AccountTitlesScreen::AccountTitlesScreen(const std::string& accountName, QWidget* parent)
    : QWidget(parent),
      accountName(accountName)
{
    const std::vector<AccountUnlockedTitleInfo> unlockedDetails =
        SaveManager::getAccountUnlockedTitleDetails(accountName);
    const std::vector<AccountTournamentTitleInfo> tournamentDetails =
        SaveManager::getAccountTournamentTitleDetails(accountName);
    std::set<std::string> unlockedSet;
    for (const auto& info : unlockedDetails)
    {
        unlockedSet.insert(info.name);
    }

    int absoluteTotal = 0;
    int absoluteOwned = 0;
    int visibleRemaining = 0;
    int hiddenRemaining = 0;
    for (const TitleCatalog::TitleDefinition& def : TitleCatalog::availableTitleDefinitions())
    {
        if (TitleCatalog::isRequiredForAccountUltimateOfUltimates(def))
        {
            ++absoluteTotal;
            if (unlockedSet.count(def.name) > 0) ++absoluteOwned;
        }
        if (unlockedSet.count(def.name) == 0)
        {
            if (def.visibleBeforeUnlock) ++visibleRemaining;
            else ++hiddenRemaining;
        }
    }

    auto* outerLayout = new QVBoxLayout(this);
    outerLayout->setContentsMargins(36, 22, 36, 22);

    auto* card = new QFrame(this);
    card->setObjectName("rpgCard");

    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(28, 22, 28, 22);
    layout->setSpacing(12);

    auto* title = new QLabel(
        QString("TITRES DU COMPTE — %1").arg(QString::fromStdString(accountName)),
        card
    );
    title->setObjectName("screenTitle");
    title->setAlignment(Qt::AlignCenter);

    auto* summaryLabel = new QLabel(
        QString("Compte de base : %1 débloqué(s)   |   Tournois (séparés) : %2   |   Restants : %3 (%4 visibles + %5 cachés)   |   %6")
            .arg(static_cast<int>(unlockedDetails.size()))
            .arg(static_cast<int>(tournamentDetails.size()))
            .arg(visibleRemaining + hiddenRemaining)
            .arg(visibleRemaining)
            .arg(hiddenRemaining)
            .arg(QString::fromStdString(TitleCatalog::catalogVersion())),
        card
    );
    summaryLabel->setAlignment(Qt::AlignCenter);
    summaryLabel->setObjectName("mutedHint");

    auto* ultimateBar = new QProgressBar(card);
    ultimateBar->setRange(0, std::max(1, absoluteTotal));
    ultimateBar->setValue(absoluteOwned);
    ultimateBar->setFormat(
        QString("Ultime de l'Ultime (« %1 ») : %2 / %3 (%p%)")
            .arg(QString::fromStdString(TitleCatalog::accountUltimateOfUltimatesTitleName()))
            .arg(absoluteOwned)
            .arg(absoluteTotal)
    );

    searchEdit = new QLineEdit(card);
    searchEdit->setPlaceholderText("Filtrer les titres par nom, description ou catégorie...");

    auto* tabs = new QTabWidget(card);
    unlockedView = new QTextBrowser(card);
    unlockedView->setObjectName("richLogView");
    tournamentView = new QTextBrowser(card);
    tournamentView->setObjectName("richLogView");
    visibleRemainingView = new QTextBrowser(card);
    visibleRemainingView->setObjectName("richLogView");
    hiddenCategoriesView = new QTextBrowser(card);
    hiddenCategoriesView->setObjectName("richLogView");

    tabs->addTab(unlockedView, QString("Débloqués (%1)").arg(static_cast<int>(unlockedDetails.size())));
    tabs->addTab(tournamentView, QString("Tournois (%1)").arg(static_cast<int>(tournamentDetails.size())));
    tabs->addTab(visibleRemainingView, QString("Visibles à obtenir (%1)").arg(visibleRemaining));
    tabs->addTab(hiddenCategoriesView, QString("Cachés par catégorie (%1)").arg(hiddenRemaining));

    auto* bottomRow = new QHBoxLayout();
    auto* backButton = new QPushButton("Retour au compte", card);
    backButton->setObjectName("compactSecondaryButton");
    bottomRow->addStretch();
    bottomRow->addWidget(backButton);
    bottomRow->addStretch();

    layout->addWidget(title);
    layout->addWidget(summaryLabel);
    layout->addWidget(ultimateBar);
    layout->addWidget(searchEdit);
    layout->addWidget(tabs, 1);
    layout->addLayout(bottomRow);

    outerLayout->addWidget(card, 1);

    rebuildViews(QString());

    connect(searchEdit, &QLineEdit::textChanged, this, [this](const QString& text)
    {
        rebuildViews(text);
    });
    connect(backButton, &QPushButton::clicked, this, [this]()
    {
        emit backRequested();
    });
}

void AccountTitlesScreen::rebuildViews(const QString& filterText)
{
    const QString needle = filterText.trimmed().toLower();
    const std::vector<AccountUnlockedTitleInfo> unlockedDetails =
        SaveManager::getAccountUnlockedTitleDetails(accountName);
    const std::vector<AccountTournamentTitleInfo> tournamentDetails =
        SaveManager::getAccountTournamentTitleDetails(accountName);
    std::set<std::string> unlockedSet;
    for (const auto& info : unlockedDetails) unlockedSet.insert(info.name);

    QString unlockedHtml;
    int shownUnlocked = 0;
    for (const auto& info : unlockedDetails)
    {
        const std::string hint = TitleCatalog::unlockHintFor(info.name);
        const std::string effect = TitleCatalog::effectFor(info.name);
        const QString hay = QString::fromStdString(info.name + " " + hint + " " + effect + " " + info.characterName).toLower();
        if (!needle.isEmpty() && !hay.contains(needle)) continue;
        ++shownUnlocked;
        const std::string date = info.unlockedAt.empty() ? "date inconnue" : info.unlockedAt;
        const std::string ch = info.characterName.empty() ? "personnage historique" : info.characterName;
        const auto rarity = TitleCatalog::rarityFor(info.name);
        const auto diff = TitleCatalog::difficultyFor(info.name);
        unlockedHtml +=
            "<div style='margin-bottom:14px;'>"
            "<span style='color:#5ef286;font-weight:700;'>[obtenu]</span> "
            "<span style='color:#ffe36e;font-weight:700;font-size:15px;'>" + htmlEscape(info.name) + "</span>"
            " <span style='color:" + htmlEscape(TitleCatalog::rarityColorHex(rarity)) + ";font-weight:700;'>[" + htmlEscape(TitleCatalog::rarityLabel(rarity)) + "]</span>"
            " <span style='color:" + htmlEscape(TitleCatalog::difficultyColorHex(diff)) + ";font-weight:700;'>[" + htmlEscape(TitleCatalog::difficultyLabel(diff)) + "]</span>"
            " <span style='color:#b8c2d2;'>| " + htmlEscape(date) + " | avec " + htmlEscape(ch) + "</span><br/>"
            "<span style='color:#c2cbd8;'>&nbsp;&nbsp;Description : " + htmlEscape(hint) + "</span><br/>"
            "<span style='color:#c2cbd8;'>&nbsp;&nbsp;Effet : " + htmlEscape(effect) + "</span>"
            "</div>";
    }
    if (shownUnlocked == 0)
    {
        unlockedHtml = "<p style='color:#bcc6d6;'>Aucun titre débloqué correspondant pour l'instant.</p>";
    }
    unlockedView->setHtml(unlockedHtml);

    QString visibleHtml;
    int visibleCount = 0;
    int hiddenTotal = 0;
    std::map<std::string, int> hiddenByCategory;
    for (const TitleCatalog::TitleDefinition& def : TitleCatalog::availableTitleDefinitions())
    {
        if (unlockedSet.count(def.name) > 0) continue;
        if (def.visibleBeforeUnlock)
        {
            const QString hay = QString::fromStdString(def.name + " " + def.unlockHint + " " + def.effect + " " + def.category).toLower();
            if (!needle.isEmpty() && !hay.contains(needle)) continue;
            ++visibleCount;
            const auto rarity = TitleCatalog::rarityFor(def.name);
            const auto diff = TitleCatalog::difficultyFor(def.name);
            visibleHtml +=
                "<div style='margin-bottom:14px;'>"
                "<span style='color:#b8c2d2;'>[à obtenir]</span> "
                "<span style='color:#ffe36e;font-weight:700;font-size:15px;'>" + htmlEscape(def.name) + "</span>"
                " <span style='color:" + htmlEscape(TitleCatalog::rarityColorHex(rarity)) + ";font-weight:700;'>[" + htmlEscape(TitleCatalog::rarityLabel(rarity)) + "]</span>"
                " <span style='color:" + htmlEscape(TitleCatalog::difficultyColorHex(diff)) + ";font-weight:700;'>[" + htmlEscape(TitleCatalog::difficultyLabel(diff)) + "]</span><br/>"
                "<span style='color:#c2cbd8;'>&nbsp;&nbsp;Description : " + htmlEscape(def.unlockHint) + "</span>";
            if (!def.effect.empty())
            {
                visibleHtml += "<br/><span style='color:#c2cbd8;'>&nbsp;&nbsp;Effet : " + htmlEscape(def.effect) + "</span>";
            }
            visibleHtml += "</div>";
        }
        else
        {
            ++hiddenTotal;
            ++hiddenByCategory[TitleCatalog::primaryCategoryName(def.category)];
        }
    }
    if (visibleCount == 0)
    {
        visibleHtml = "<p style='color:#bcc6d6;'>Aucun titre visible restant correspondant.</p>";
    }
    visibleRemainingView->setHtml(visibleHtml);

    QString hiddenHtml =
        "<div style='margin-bottom:16px;padding:10px;border:1px solid #355888;border-radius:8px;background-color:rgba(20,36,58,180);'>"
        "<span style='color:#ffe36e;font-weight:700;font-size:16px;'>Total des titres cachés restants à débloquer : "
        + QString::number(hiddenTotal) + "</span>"
        "</div>";
    for (const auto& [category, count] : hiddenByCategory)
    {
        if (!needle.isEmpty() && !QString::fromStdString(category).toLower().contains(needle)) continue;
        hiddenHtml +=
            "<div style='margin-bottom:6px;'>"
            "<span style='color:#6ef2ff;font-weight:700;'>" + htmlEscape(category) + "</span>"
            " : <span style='color:#ffe36e;font-weight:700;'>" + QString::number(count) + "</span>"
            "</div>";
    }
    hiddenCategoriesView->setHtml(hiddenHtml);

    QString tournamentHtml;
    if (tournamentDetails.empty())
    {
        tournamentHtml =
            "<p style='color:#bcc6d6;'>Aucun titre de tournoi enregistré sur ce compte.<br/>"
            "Les titres obtenus avec un personnage inscrit à un tournoi (dates configurées dans <code>assets/config/TournamentDate.txt</code>) "
            "s'affichent ici, strictement séparés des trophées du compte de base.</p>";
    }
    else
    {
        std::map<std::string, std::vector<AccountTournamentTitleInfo>> byTournament;
        for (const AccountTournamentTitleInfo& info : tournamentDetails)
        {
            const std::string key =
                (info.tournamentName.empty() ? "Tournoi" : info.tournamentName)
                + " — du " + (info.tournamentStartDate.empty() ? "?" : info.tournamentStartDate)
                + " au " + (info.tournamentEndDate.empty() ? "?" : info.tournamentEndDate);
            byTournament[key].push_back(info);
        }

        int shownTournament = 0;
        for (const auto& [groupHeader, items] : byTournament)
        {
            QString groupBody;
            int groupCount = 0;
            for (const AccountTournamentTitleInfo& info : items)
            {
                const std::string hint = TitleCatalog::unlockHintFor(info.name);
                const std::string effect = TitleCatalog::effectFor(info.name);
                const QString hay = QString::fromStdString(
                    info.name + " " + hint + " " + effect + " " + info.characterName + " "
                    + info.tournamentName + " " + info.tournamentStartDate + " " + info.tournamentEndDate
                ).toLower();
                if (!needle.isEmpty() && !hay.contains(needle)) continue;
                ++groupCount;
                ++shownTournament;
                const std::string date = info.unlockedAt.empty() ? "date inconnue" : info.unlockedAt;
                const std::string ch = info.characterName.empty() ? "personnage tournoi" : info.characterName;
                groupBody +=
                    "<div style='margin-bottom:12px;'>"
                    "<span style='color:#6ef2ff;font-weight:700;'>[tournoi]</span> "
                    "<span style='color:#ffe36e;font-weight:700;font-size:15px;'>" + htmlEscape(info.name) + "</span>"
                    " <span style='color:#b8c2d2;'>| " + htmlEscape(date) + " | avec " + htmlEscape(ch) + "</span><br/>"
                    "<span style='color:#c2cbd8;'>&nbsp;&nbsp;Description : " + htmlEscape(hint) + "</span>"
                    "</div>";
            }
            if (groupCount > 0)
            {
                tournamentHtml +=
                    "<div style='margin-top:8px;margin-bottom:10px;padding:8px 10px;border:1px solid #355888;border-radius:8px;background-color:rgba(16,32,54,195);'>"
                    "<span style='color:#6ef2ff;font-weight:700;font-size:15px;'>" + htmlEscape(groupHeader) + "</span>"
                    " <span style='color:#ffe36e;'>(" + QString::number(groupCount) + " titre(s))</span>"
                    "</div>" + groupBody;
            }
        }
        if (shownTournament == 0)
        {
            tournamentHtml = "<p style='color:#bcc6d6;'>Aucun titre de tournoi ne correspond à ce filtre.</p>";
        }
    }
    tournamentView->setHtml(tournamentHtml);
}
