// EN: AccountScreen.cpp renders saved accounts in a clean scrollable card list with live filtering and zero overflow.
// FR: AccountScreen.cpp affiche les comptes dans une liste scrollable de cartes propre avec filtre en direct et zéro chevauchement.

#include "AccountScreen.hpp"
#include "core/AppPaths.hpp"
#include "../dialogs/AccountNameDialog.hpp"
#include "../dialogs/MessageDialog.hpp"
#include "../screens/AccountActionScreen.hpp"

#include "save/SaveManager.hpp"

#include <QFileDialog>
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
    QString formatAccountDuration(long long seconds)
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

AccountScreen::AccountScreen(QWidget* parent)
    : QWidget(parent)
{
    auto* outerLayout = new QVBoxLayout(this);
    outerLayout->setContentsMargins(36, 22, 36, 22);

    auto* card = new QFrame(this);
    card->setObjectName("rpgCard");
    card->setMaximumWidth(960);

    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(28, 22, 28, 22);
    layout->setSpacing(12);

    auto* title = new QLabel("COMPTES LOCAUX", card);
    title->setObjectName("screenTitle");
    title->setAlignment(Qt::AlignCenter);

    auto* subtitle = new QLabel(
        "Choisis un compte existant, crée-en un nouveau ou importe un dossier portable.",
        card
    );
    subtitle->setObjectName("mutedHint");
    subtitle->setAlignment(Qt::AlignCenter);
    subtitle->setWordWrap(true);

    searchEdit = new QLineEdit(card);
    searchEdit->setPlaceholderText("Rechercher un compte...");

    auto* scrollArea = new QScrollArea(card);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    auto* listContainer = new QWidget(scrollArea);
    accountsLayout = new QVBoxLayout(listContainer);
    accountsLayout->setContentsMargins(4, 4, 10, 4);
    accountsLayout->setSpacing(10);
    scrollArea->setWidget(listContainer);

    auto* bottomRow = new QHBoxLayout();
    bottomRow->setSpacing(12);

    auto* backButton = new QPushButton("Retour", card);
    backButton->setObjectName("compactSecondaryButton");
    auto* importButton = new QPushButton("Importer un compte", card);
    importButton->setObjectName("compactSecondaryButton");
    auto* newAccountButton = new QPushButton("Créer / utiliser un compte", card);
    newAccountButton->setObjectName("compactButton");

    bottomRow->addWidget(backButton);
    bottomRow->addStretch();
    bottomRow->addWidget(importButton);
    bottomRow->addWidget(newAccountButton);

    layout->addWidget(title);
    layout->addWidget(subtitle);
    layout->addWidget(searchEdit);
    layout->addWidget(scrollArea, 1);
    layout->addLayout(bottomRow);

    outerLayout->addWidget(card, 1, Qt::AlignHCenter);

    loadAccounts();

    connect(searchEdit, &QLineEdit::textChanged, this, [this](const QString& text)
    {
        loadAccounts(text);
    });

    connect(newAccountButton, &QPushButton::clicked, this, [this]()
    {
        AccountNameDialog dialog(this);

        if (dialog.exec() != QDialog::Accepted)
        {
            return;
        }

        std::string name = dialog.accountName().toStdString();
        if (name.empty())
        {
            name = "local";
        }

        if (!SaveManager::saveAccountSnapshot(name))
        {
            MessageDialog::showMessage(
                this,
                "Erreur",
                "Impossible de créer le compte."
            );
            return;
        }

        loadAccounts(searchEdit->text());
    });

    connect(importButton, &QPushButton::clicked, this, [this]()
    {
        QString packagePath = QFileDialog::getExistingDirectory(
            this,
            "Sélectionner le compte extrait",
            QString::fromStdString(AppPaths::savesRoot()),
            QFileDialog::ShowDirsOnly
        );

        if (packagePath.isEmpty())
        {
            return;
        }

        std::string importedAccountName;
        if (SaveManager::importAccountPackage(packagePath.toStdString(), importedAccountName))
        {
            MessageDialog::showMessage(
                this,
                "Compte importé",
                QString("Le compte \"%1\" a été importé avec succès.")
                    .arg(QString::fromStdString(importedAccountName))
            );
            loadAccounts(searchEdit->text());
        }
        else
        {
            MessageDialog::showMessage(
                this,
                "Import impossible",
                "Impossible d'importer ce compte.\n\n"
                "Vérifie que tu as sélectionné un dossier de compte correctement extrait."
            );
        }
    });

    connect(backButton, &QPushButton::clicked, this, [this]()
    {
        emit backRequested();
    });
}

void AccountScreen::loadAccounts(const QString& filterText)
{
    const QString needle = filterText.trimmed().toLower();
    const std::vector<AccountSaveSummary> accounts = SaveManager::listAccounts();

    while (QLayoutItem* item = accountsLayout->takeAt(0))
    {
        if (QWidget* widget = item->widget())
        {
            widget->deleteLater();
        }
        delete item;
    }

    int shownCount = 0;
    for (const AccountSaveSummary& account : accounts)
    {
        const QString nameQt = QString::fromStdString(account.accountName);
        if (!needle.isEmpty() && !nameQt.toLower().contains(needle))
        {
            continue;
        }
        ++shownCount;

        auto* itemCard = new QFrame();
        itemCard->setObjectName("characterCard");
        itemCard->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

        auto* rowLayout = new QHBoxLayout(itemCard);
        rowLayout->setContentsMargins(18, 12, 18, 12);
        rowLayout->setSpacing(14);

        auto* infoCol = new QVBoxLayout();
        infoCol->setSpacing(4);

        auto* nameLabel = new QLabel(nameQt, itemCard);
        nameLabel->setStyleSheet("color: #ffe36e; font-size: 18px; font-weight: bold;");

        const QString metaText = QString(
            "Personnages : %1   |   Titres : %2   |   Temps : %3   |   Version : V%4"
        )
            .arg(account.playableCharacterCount)
            .arg(account.unlockedTitleCount)
            .arg(formatAccountDuration(account.totalRealPlayTimeSeconds))
            .arg(QString::fromStdString(account.savedForVersion.empty() ? "?" : account.savedForVersion));

        auto* metaLabel = new QLabel(metaText, itemCard);
        metaLabel->setStyleSheet("color: #d6deea; font-size: 13px;");
        metaLabel->setWordWrap(true);

        infoCol->addWidget(nameLabel);
        infoCol->addWidget(metaLabel);

        if (!account.lastActivityText.empty())
        {
            auto* activityLabel = new QLabel(
                QString("Dernière activité : %1").arg(QString::fromStdString(account.lastActivityText)),
                itemCard
            );
            activityLabel->setStyleSheet("color: #aeb8c9; font-size: 12px;");
            infoCol->addWidget(activityLabel);
        }

        auto* openButton = new QPushButton("Ouvrir", itemCard);
        openButton->setObjectName("compactButton");

        connect(openButton, &QPushButton::clicked, this, [this, account]()
        {
            auto* actionScreen = new AccountActionScreen(account, this);
            emit accountSelected(actionScreen);
        });

        rowLayout->addLayout(infoCol, 1);
        rowLayout->addWidget(openButton, 0, Qt::AlignVCenter);
        accountsLayout->addWidget(itemCard);
    }

    if (shownCount == 0)
    {
        auto* emptyLabel = new QLabel(
            accounts.empty()
                ? "Aucun compte local trouvé. Clique sur « Créer / utiliser un compte » pour commencer !"
                : "Aucun compte ne correspond à ta recherche."
        );
        emptyLabel->setAlignment(Qt::AlignCenter);
        emptyLabel->setStyleSheet("color: #d7ccb5; font-size: 15px; padding: 32px;");
        accountsLayout->addWidget(emptyLabel);
    }

    accountsLayout->addStretch();
}
