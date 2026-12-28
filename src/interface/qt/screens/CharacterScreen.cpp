// EN: CharacterScreen.cpp renders playable character cards in a clean scrollable, filterable list with zero overlap.
// FR: CharacterScreen.cpp affiche les cartes des personnages dans une liste scrollable et filtrable sans chevauchement.

#include "CharacterScreen.hpp"

#include "combat/CombatResumeSystem.hpp"
#include "core/VersionInfo.hpp"
#include "economy/Money.hpp"
#include "save/SaveManager.hpp"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSizePolicy>
#include <QVBoxLayout>

#include <algorithm>
#include <vector>

namespace
{
    QString difficultyLabel(DifficultyMode mode)
    {
        switch (mode)
        {
            case DifficultyMode::Easy: return "Facile";
            case DifficultyMode::Normal: return "Normal";
            case DifficultyMode::Hard: return "Difficile";
            case DifficultyMode::Nightmare: return "Cauchemar";
            case DifficultyMode::Lethal: return "Léthal";
            default: return "Normal";
        }
    }

    QString formatPlayTime(long long seconds)
    {
        if (seconds <= 0) return "0 min";
        const long long hours = seconds / 3600;
        const long long minutes = (seconds % 3600) / 60;
        if (hours > 0)
        {
            return QString("%1h %2m").arg(hours).arg(minutes, 2, 10, QLatin1Char('0'));
        }
        return QString("%1 min").arg(std::max<long long>(1, minutes));
    }
}

CharacterScreen::CharacterScreen(const std::string& accountName, QWidget* parent)
    : QWidget(parent),
      accountName(accountName)
{
    auto* outerLayout = new QVBoxLayout(this);
    outerLayout->setContentsMargins(36, 22, 36, 22);

    auto* card = new QFrame(this);
    card->setObjectName("rpgCard");
    card->setMaximumWidth(980);

    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(28, 22, 28, 22);
    layout->setSpacing(12);

    auto* title = new QLabel(
        QString("PERSONNAGES — %1").arg(QString::fromStdString(accountName)),
        card
    );
    title->setObjectName("screenTitle");
    title->setAlignment(Qt::AlignCenter);

    auto* subtitle = new QLabel(
        "Choisis un personnage pour lancer l'aventure directement dans l'application Qt6, ou crée un nouveau héros.",
        card
    );
    subtitle->setObjectName("mutedHint");
    subtitle->setAlignment(Qt::AlignCenter);
    subtitle->setWordWrap(true);

    searchEdit = new QLineEdit(card);
    searchEdit->setPlaceholderText("Rechercher un personnage par nom, classe ou race...");

    auto* scrollArea = new QScrollArea(card);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    auto* listContainer = new QWidget(scrollArea);
    listLayout = new QVBoxLayout(listContainer);
    listLayout->setContentsMargins(4, 4, 10, 4);
    listLayout->setSpacing(10);
    scrollArea->setWidget(listContainer);

    auto* actionRow = new QHBoxLayout();
    actionRow->setSpacing(12);

    auto* newCharButton = new QPushButton("Nouveau personnage / Menu complet", card);
    newCharButton->setObjectName("compactButton");
    auto* titlesButton = new QPushButton("Titres du compte", card);
    titlesButton->setObjectName("compactSecondaryButton");
    auto* terminalButton = new QPushButton("Mode Terminal", card);
    terminalButton->setObjectName("compactSecondaryButton");
    auto* backButton = new QPushButton("Retour", card);
    backButton->setObjectName("compactSecondaryButton");

    actionRow->addWidget(backButton);
    actionRow->addStretch();
    actionRow->addWidget(titlesButton);
    actionRow->addWidget(terminalButton);
    actionRow->addWidget(newCharButton);

    layout->addWidget(title);
    layout->addWidget(subtitle);
    layout->addWidget(searchEdit);
    layout->addWidget(scrollArea, 1);
    layout->addLayout(actionRow);

    outerLayout->addWidget(card, 1, Qt::AlignHCenter);

    rebuildCharacterList();

    connect(searchEdit, &QLineEdit::textChanged, this, [this](const QString& text)
    {
        rebuildCharacterList(text);
    });
    connect(newCharButton, &QPushButton::clicked, this, [this]()
    {
        emit createOrManageCharacterRequested(QString::fromStdString(this->accountName));
    });
    connect(titlesButton, &QPushButton::clicked, this, [this]()
    {
        emit titlesRequested(QString::fromStdString(this->accountName));
    });
    connect(terminalButton, &QPushButton::clicked, this, [this]()
    {
        emit switchToTerminalRequested();
    });
    connect(backButton, &QPushButton::clicked, this, [this]()
    {
        emit backRequested();
    });
}

void CharacterScreen::rebuildCharacterList(const QString& filterText)
{
    const QString needle = filterText.trimmed().toLower();
    const std::vector<CharacterSaveSummary> characters = SaveManager::listPlayableCharacters(accountName);

    while (QLayoutItem* item = listLayout->takeAt(0))
    {
        if (QWidget* w = item->widget())
        {
            w->deleteLater();
        }
        delete item;
    }

    int shownCount = 0;
    for (const CharacterSaveSummary& summary : characters)
    {
        const QString hay = QString::fromStdString(
            summary.characterName + " " + summary.className + " " + summary.raceName
        ).toLower();
        if (!needle.isEmpty() && !hay.contains(needle))
        {
            continue;
        }
        ++shownCount;

        auto* charCard = new QFrame();
        charCard->setObjectName("characterCard");
        charCard->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

        auto* rowLayout = new QHBoxLayout(charCard);
        rowLayout->setContentsMargins(18, 12, 18, 12);
        rowLayout->setSpacing(14);

        auto* infoCol = new QVBoxLayout();
        infoCol->setSpacing(4);

        auto* nameLabel = new QLabel(
            QString("%1   —   Niv. %2 %3 (%4)")
                .arg(QString::fromStdString(summary.characterName))
                .arg(summary.level)
                .arg(QString::fromStdString(summary.className))
                .arg(QString::fromStdString(summary.raceName)),
            charCard
        );
        nameLabel->setStyleSheet("color: #ffe36e; font-size: 17px; font-weight: bold;");

        const bool isDefinitive = (summary.deathRule == DeathRuleMode::Definitive);
        const QString deathBadge = isDefinitive
            ? "<span style='color:#ff6b7d;font-weight:700;'>Mort définitive</span>"
            : "<span style='color:#7fd4ff;'>Mort non définitive</span>";

        const QString metaHtml = QString(
            "Difficulté : <b>%1</b> &nbsp;|&nbsp; %2 &nbsp;|&nbsp; Temps : %3 &nbsp;|&nbsp; Version : V%4"
        )
            .arg(difficultyLabel(summary.difficulty))
            .arg(deathBadge)
            .arg(formatPlayTime(summary.realPlayTimeSeconds))
            .arg(QString::fromStdString(summary.lastAdaptedVersion.empty() ? summary.gameVersion : summary.lastAdaptedVersion));

        auto* metaLabel = new QLabel(metaHtml, charCard);
        metaLabel->setTextFormat(Qt::RichText);
        metaLabel->setStyleSheet("color: #d6deea; font-size: 13px;");

        infoCol->addWidget(nameLabel);
        infoCol->addWidget(metaLabel);

        if (summary.altered)
        {
            auto* alteredBadge = new QLabel(
                "[ALTÉRÉ] Codes de triche activés — hors palmarès / trophées de compte",
                charCard
            );
            alteredBadge->setStyleSheet("color: #ff9f43; font-size: 12px; font-weight: bold;");
            infoCol->addWidget(alteredBadge);
        }

        if (summary.tournamentCharacter)
        {
            const QString tName = summary.tournamentName.empty()
                ? QString("Tournoi")
                : QString::fromStdString(summary.tournamentName);
            const QString tDates = (!summary.tournamentStartDate.empty() && !summary.tournamentEndDate.empty())
                ? QString(" (du %1 au %2)")
                      .arg(QString::fromStdString(summary.tournamentStartDate))
                      .arg(QString::fromStdString(summary.tournamentEndDate))
                : QString();
            auto* tournamentBadge = new QLabel(
                QString("TOURNOI : %1%2 — Sans triche, sans bypass, trophées séparés").arg(tName).arg(tDates),
                charCard
            );
            tournamentBadge->setStyleSheet("color: #6ef2ff; font-size: 12px; font-weight: bold;");
            infoCol->addWidget(tournamentBadge);
        }

        const bool hasPending = CombatResumeSystem::hasPendingCombat(accountName, summary.characterName);
        if (hasPending)
        {
            auto* resumeBadge = new QLabel(
                "COMBAT INTERROMPU — Reprise forcée au lancement",
                charCard
            );
            resumeBadge->setStyleSheet("color: #ffae42; font-size: 13px; font-weight: bold;");
            infoCol->addWidget(resumeBadge);
        }

        if (VersionInfo::requiresImportantSaveUpdate(summary.lastAdaptedVersion))
        {
            auto* checkpointBadge = new QLabel(
                QString("Transition importante V%1 requise (backup automatique inclus)")
                    .arg(QString::fromStdString(VersionInfo::importantSaveUpdateVersion())),
                charCard
            );
            checkpointBadge->setStyleSheet("color: #6ef2ff; font-size: 12px; font-weight: bold;");
            infoCol->addWidget(checkpointBadge);
        }

        auto* playButton = new QPushButton(hasPending ? "Reprendre le combat" : "Jouer", charCard);
        playButton->setObjectName("compactButton");

        const std::string charName = summary.characterName;
        connect(playButton, &QPushButton::clicked, this, [this, charName]()
        {
            emit playCharacterRequested(
                QString::fromStdString(this->accountName),
                QString::fromStdString(charName)
            );
        });

        rowLayout->addLayout(infoCol, 1);
        rowLayout->addWidget(playButton, 0, Qt::AlignVCenter);
        listLayout->addWidget(charCard);
    }

    if (shownCount == 0)
    {
        auto* emptyLabel = new QLabel(
            characters.empty()
                ? "Aucun personnage jouable sur ce compte pour le moment.\nClique sur « Nouveau personnage » pour commencer ton aventure !"
                : "Aucun personnage ne correspond à ta recherche."
        );
        emptyLabel->setAlignment(Qt::AlignCenter);
        emptyLabel->setStyleSheet("color: #d7ccb5; font-size: 15px; padding: 32px;");
        listLayout->addWidget(emptyLabel);
    }

    listLayout->addStretch();
}
