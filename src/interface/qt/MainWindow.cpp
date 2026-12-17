// EN: Implementation of MainWindow with cross-platform background rendering and screen routing.
// FR: Implémentation de MainWindow avec rendu multi-OS du fond d'écran et routage des écrans.

#include "MainWindow.hpp"
#include "TerminalHandoff.hpp"
#include "screens/AccountActionScreen.hpp"
#include "screens/AccountScreen.hpp"
#include "screens/InDevelopmentScreen.hpp"

#include <QDir>
#include <QLabel>
#include <QPaintEvent>
#include <QPainter>
#include <QPushButton>
#include <QVBoxLayout>
#include <QWidget>

#include <functional>
#include <utility>

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    setWindowTitle("Dinotofu");
    setAttribute(Qt::WA_StyledBackground, true);
    resize(1468, 825);

    const QString root = QDir::currentPath();
    if (!backgroundPixmap.load(root + "/assets/logo/ecran_jeu.png"))
    {
        backgroundPixmap.load(root + "/assets/branding/dinotofu_banner.png");
    }

    showMainMenu();
}

void MainWindow::paintEvent(QPaintEvent* event)
{
    if (!backgroundPixmap.isNull())
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
        const QPixmap scaled = backgroundPixmap.scaled(
            size(),
            Qt::KeepAspectRatioByExpanding,
            Qt::SmoothTransformation
        );
        const int x = (width() - scaled.width()) / 2;
        const int y = (height() - scaled.height()) / 2;
        painter.drawPixmap(x, y, scaled);
        return;
    }

    QMainWindow::paintEvent(event);
}

void MainWindow::showMainMenu()
{
    auto* centralWidget = new QWidget(this);
    auto* layout = new QVBoxLayout(centralWidget);

    auto* title = new QLabel("DINOTOFU", centralWidget);
    title->setAlignment(Qt::AlignCenter);
    title->setObjectName("MainTitle");

    auto* account = new QPushButton("Se connecter / Créer un compte", centralWidget);
    auto* optionsButton = new QPushButton("Options", centralWidget);
    auto* terminalButton = new QPushButton("Passer à la version terminale", centralWidget);
    terminalButton->setObjectName("secondaryButton");
    auto* quitButton = new QPushButton("Quitter", centralWidget);

    layout->addStretch();

    layout->addWidget(title);
    layout->addSpacing(30);

    layout->addWidget(account, 0, Qt::AlignHCenter);
    layout->addWidget(optionsButton, 0, Qt::AlignHCenter);
    layout->addWidget(terminalButton, 0, Qt::AlignHCenter);
    layout->addWidget(quitButton, 0, Qt::AlignHCenter);

    layout->addStretch();

    setCentralWidget(centralWidget);

    connect(account, &QPushButton::clicked, this, [this]()
    {
        showAccountScreen();
    });

    connect(optionsButton, &QPushButton::clicked, this, [this]()
    {
        showInDevelopmentScreen(
            "Le menu Options de la nouvelle interface Qt6 est encore en cours de développement.",
            [this]()
            {
                showMainMenu();
            }
        );
    });

    connect(terminalButton, &QPushButton::clicked, this, []()
    {
        TerminalHandoff::requestSwitchToTerminal();
    });

    connect(quitButton, &QPushButton::clicked, this, [this]()
    {
        close();
    });
}

void MainWindow::showAccountScreen()
{
    auto* accountScreen = new AccountScreen(this);

    setCentralWidget(accountScreen);

    connect(accountScreen, &AccountScreen::backRequested,
            this, [this]()
            {
                showMainMenu();
            });

    connect(accountScreen, &AccountScreen::accountSelected,
            this, [this](QWidget* screen)
            {
                setCentralWidget(screen);

                auto* actionScreen =
                    qobject_cast<AccountActionScreen*>(screen);

                if (actionScreen == nullptr)
                {
                    return;
                }

                connect(actionScreen, &AccountActionScreen::backRequested,
                        this, [this]()
                        {
                            showAccountScreen();
                        });

                connect(actionScreen, &AccountActionScreen::loginSucceeded,
                        this, [this](const QString& accountName)
                        {
                            showInDevelopmentScreen(
                                QString(
                                    "Le compte \"%1\" est bien enregistré et actif.\n\n"
                                    "La suite de l'interface graphique (sélection et création de personnage, "
                                    "menus de ville, exploration, quêtes et combats) est encore en cours de développement."
                                ).arg(accountName),
                                [this]()
                                {
                                    showAccountScreen();
                                }
                            );
                        });
            });
}

void MainWindow::showInDevelopmentScreen(
    const QString& sectionSummary,
    std::function<void()> onBack
)
{
    auto* inDevScreen = new InDevelopmentScreen(sectionSummary, this);
    setCentralWidget(inDevScreen);

    connect(inDevScreen, &InDevelopmentScreen::backRequested,
            this, [callback = std::move(onBack)]()
            {
                if (callback)
                {
                    callback();
                }
            });
}
