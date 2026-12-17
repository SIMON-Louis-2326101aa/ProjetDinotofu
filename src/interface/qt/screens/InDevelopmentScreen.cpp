// EN: InDevelopmentScreen.cpp presents the Qt GUI work-in-progress screen and offers a direct handoff to the Terminal version.
// FR: InDevelopmentScreen.cpp présente l'écran en cours de développement de l'interface Qt et propose le passage direct vers le Terminal.

#include "InDevelopmentScreen.hpp"
#include "../TerminalHandoff.hpp"
#include "core/AppPaths.hpp"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QVBoxLayout>

InDevelopmentScreen::InDevelopmentScreen(
    const QString& sectionSummary,
    QWidget* parent
)
    : QWidget(parent)
{
    auto* outerLayout = new QVBoxLayout(this);
    outerLayout->setContentsMargins(48, 36, 48, 36);

    auto* card = new QFrame(this);
    card->setObjectName("inDevCard");
    card->setMaximumWidth(760);

    auto* cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(36, 32, 36, 32);
    cardLayout->setSpacing(16);

    auto* logoLabel = new QLabel(card);
    logoLabel->setAlignment(Qt::AlignCenter);
    QPixmap logo(QString::fromStdString((AppPaths::projectRoot() / "assets/branding/dinotofu_site_logo_512.png").string()));
    if (!logo.isNull())
    {
        logoLabel->setPixmap(
            logo.scaled(128, 128, Qt::KeepAspectRatio, Qt::SmoothTransformation)
        );
        cardLayout->addWidget(logoLabel);
    }

    auto* title = new QLabel("Interface graphique en production", card);
    title->setObjectName("inDevTitle");
    title->setAlignment(Qt::AlignCenter);
    title->setWordWrap(true);

    auto* message = new QLabel(sectionSummary, card);
    message->setObjectName("inDevMessage");
    message->setAlignment(Qt::AlignCenter);
    message->setWordWrap(true);

    auto* hint = new QLabel(
        "Aucun moteur de partie n'est lancé en arrière-plan tant que tu restes ici.\n"
        "L'aventure complète (personnages, exploration, quêtes, combats, QG et histoire) "
        "est jouable dès maintenant dans la version terminale.",
        card
    );
    hint->setObjectName("inDevHint");
    hint->setAlignment(Qt::AlignCenter);
    hint->setWordWrap(true);

    auto* terminalButton = new QPushButton(
        "Arrêter et passer à la version terminale",
        card
    );
    terminalButton->setObjectName("terminalSwitchButton");

    auto* backButton = new QPushButton("Retour", card);
    backButton->setObjectName("secondaryButton");

    auto* buttonsLayout = new QVBoxLayout();
    buttonsLayout->setSpacing(12);
    buttonsLayout->addWidget(terminalButton, 0, Qt::AlignHCenter);
    buttonsLayout->addWidget(backButton, 0, Qt::AlignHCenter);

    cardLayout->addWidget(title);
    cardLayout->addWidget(message);
    cardLayout->addWidget(hint);
    cardLayout->addSpacing(12);
    cardLayout->addLayout(buttonsLayout);

    outerLayout->addStretch();
    outerLayout->addWidget(card, 0, Qt::AlignHCenter);
    outerLayout->addStretch();

    connect(terminalButton, &QPushButton::clicked, this, []()
    {
        TerminalHandoff::requestSwitchToTerminal();
    });

    connect(backButton, &QPushButton::clicked, this, [this]()
    {
        emit backRequested();
    });
}
