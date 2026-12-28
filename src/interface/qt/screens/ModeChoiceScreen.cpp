// EN: ModeChoiceScreen.cpp renders the graphical launcher chooser with dinotofu_site_logo_512.png on top and mode cards below.
// FR: ModeChoiceScreen.cpp affiche le choix graphique du mode avec le logo site 512 au-dessus et les boutons de mode en dessous.

#include "ModeChoiceScreen.hpp"

#include "core/VersionInfo.hpp"

#include <QDir>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QVBoxLayout>

ModeChoiceScreen::ModeChoiceScreen(QWidget* parent)
    : QWidget(parent)
{
    auto* outerLayout = new QVBoxLayout(this);
    outerLayout->setContentsMargins(36, 18, 36, 18);
    outerLayout->setSpacing(12);

    // Site logo centered above the mode choice section
    auto* logoLabel = new QLabel(this);
    logoLabel->setAlignment(Qt::AlignCenter);
    const QString root = QDir::currentPath();
    QPixmap logoPixmap(root + "/assets/branding/dinotofu_site_logo_512.png");
    if (!logoPixmap.isNull())
    {
        logoLabel->setPixmap(
            logoPixmap.scaled(188, 188, Qt::KeepAspectRatio, Qt::SmoothTransformation)
        );
    }

    auto* titleLabel = new QLabel("DINOTOFU", this);
    titleLabel->setObjectName("gameTitle");
    titleLabel->setAlignment(Qt::AlignCenter);

    auto* card = new QFrame(this);
    card->setObjectName("rpgCard");
    card->setMinimumWidth(620);
    card->setMaximumWidth(700);

    auto* cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(36, 24, 36, 24);
    cardLayout->setSpacing(12);

    auto* heading = new QLabel("CHOISIS TON MODE DE LANCEMENT", card);
    heading->setObjectName("sectionHeader");
    heading->setAlignment(Qt::AlignCenter);

    auto* desc = new QLabel(
        "Lance l'application graphique Qt6 native ou bascule sur le mode Terminal.\n"
        "Sauvegardes, comptes, titres et options sont 100 % partagés entre les deux modes.",
        card
    );
    desc->setAlignment(Qt::AlignCenter);
    desc->setWordWrap(true);
    desc->setMinimumHeight(56);
    desc->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    desc->setStyleSheet("color: #e2d9c5; font-size: 14px;");

    auto* guiButton = new QPushButton("Interface Graphique Qt6 (Application native)", card);
    auto* terminalButton = new QPushButton("Mode Terminal (Classique)", card);
    terminalButton->setObjectName("secondaryButton");
    auto* quitButton = new QPushButton("Quitter", card);
    quitButton->setObjectName("compactSecondaryButton");

    cardLayout->addWidget(heading);
    cardLayout->addWidget(desc);
    cardLayout->addSpacing(10);
    cardLayout->addWidget(guiButton, 0, Qt::AlignHCenter);
    cardLayout->addWidget(terminalButton, 0, Qt::AlignHCenter);
    cardLayout->addSpacing(8);
    cardLayout->addWidget(quitButton, 0, Qt::AlignHCenter);

    auto* footerRow = new QHBoxLayout();
    auto* versionLabel = new QLabel(
        QString("Dinotofu V%1").arg(QString::fromStdString(VersionInfo::currentVersion())),
        this
    );
    versionLabel->setObjectName("versionBadge");
    footerRow->addStretch();
    footerRow->addWidget(versionLabel);

    outerLayout->addStretch();
    outerLayout->addWidget(logoLabel, 0, Qt::AlignHCenter);
    outerLayout->addWidget(titleLabel, 0, Qt::AlignHCenter);
    outerLayout->addSpacing(8);
    outerLayout->addWidget(card, 0, Qt::AlignHCenter);
    outerLayout->addStretch();
    outerLayout->addLayout(footerRow);

    connect(guiButton, &QPushButton::clicked, this, [this]()
    {
        emit guiModeChosen();
    });
    connect(terminalButton, &QPushButton::clicked, this, [this]()
    {
        emit terminalModeChosen();
    });
    connect(quitButton, &QPushButton::clicked, this, [this]()
    {
        emit quitRequested();
    });
}
