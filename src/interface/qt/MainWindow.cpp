// EN: Implementation of MainWindow with QStackedWidget routing, full native Qt6 gameplay sessions, Options, Account Titles, and Character Hub.
// FR: Implémentation de MainWindow avec routage QStackedWidget, sessions complètes natives Qt6, Options, Titres du compte et écran Personnages.

#include "MainWindow.hpp"
#include "TerminalHandoff.hpp"
#include "screens/AccountActionScreen.hpp"
#include "screens/AccountScreen.hpp"
#include "screens/AccountTitlesScreen.hpp"
#include "screens/CharacterScreen.hpp"
#include "screens/GameSessionScreen.hpp"
#include "screens/ModeChoiceScreen.hpp"
#include "screens/OptionsScreen.hpp"

#include "core/UiLocalizationSystem.hpp"
#include "core/VersionInfo.hpp"

#include <QCloseEvent>
#include <QDir>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLinearGradient>
#include <QPaintEvent>
#include <QPainter>
#include <QPushButton>
#include <QSettings>
#include <QStackedWidget>
#include <QVBoxLayout>
#include <QWidget>

#include <utility>

MainWindow::MainWindow(bool startOnModeChoice, QWidget* parent)
    : QMainWindow(parent)
{
    UiLocalizationSystem::initializeFromGlobalPreferences();

    setWindowTitle(QString("Dinotofu — V%1").arg(QString::fromStdString(VersionInfo::currentVersion())));
    setAttribute(Qt::WA_StyledBackground, true);
    setMinimumSize(980, 640);
    resize(1380, 820);

    QSettings settings("Dinotofu", "DinotofuGUI");
    if (settings.contains("window/geometry"))
    {
        restoreGeometry(settings.value("window/geometry").toByteArray());
    }

    const QString root = QDir::currentPath();
    if (!backgroundPixmap.load(root + "/assets/logo/ecran_jeu.png"))
    {
        backgroundPixmap.load(root + "/assets/branding/dinotofu_banner.png");
    }

    screenStack = new QStackedWidget(this);
    screenStack->setAttribute(Qt::WA_TranslucentBackground, true);
    screenStack->setStyleSheet("QStackedWidget { background: transparent; }");
    setCentralWidget(screenStack);

    if (startOnModeChoice)
    {
        showModeChoiceScreen();
    }
    else
    {
        showMainMenu();
    }
}

MainWindow::~MainWindow()
{
    if (activeSession != nullptr)
    {
        activeSession->requestStop();
        activeSession = nullptr;
    }
}

void MainWindow::paintEvent(QPaintEvent* event)
{
    QPainter painter(this);
    if (!useBannerBackground)
    {
        QLinearGradient gradient(0, 0, 0, height());
        gradient.setColorAt(0.0, QColor("#050c19"));
        gradient.setColorAt(0.5, QColor("#09182e"));
        gradient.setColorAt(1.0, QColor("#050d1a"));
        painter.fillRect(rect(), gradient);
        return;
    }

    if (!backgroundPixmap.isNull())
    {
        painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
        const QPixmap scaled = backgroundPixmap.scaled(
            size(),
            Qt::KeepAspectRatioByExpanding,
            Qt::SmoothTransformation
        );
        const int x = (width() - scaled.width()) / 2;
        const int y = (height() - scaled.height()) / 2;
        painter.drawPixmap(x, y, scaled);
        // Subtle dark veil so foreground gold titles and cards stay crisp even over bright banner areas.
        painter.fillRect(rect(), QColor(4, 12, 24, 92));
        return;
    }

    QMainWindow::paintEvent(event);
}

void MainWindow::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_F11)
    {
        toggleFullscreen();
        event->accept();
        return;
    }

    if (event->key() == Qt::Key_Escape && activeSession == nullptr && currentBackAction)
    {
        auto back = currentBackAction;
        back();
        event->accept();
        return;
    }

    QMainWindow::keyPressEvent(event);
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    QSettings settings("Dinotofu", "DinotofuGUI");
    settings.setValue("window/geometry", saveGeometry());

    if (activeSession != nullptr)
    {
        activeSession->requestStop();
    }

    QMainWindow::closeEvent(event);
}

void MainWindow::toggleFullscreen()
{
    if (isFullScreen())
    {
        showNormal();
    }
    else
    {
        showFullScreen();
    }
}

void MainWindow::setScreen(QWidget* screen, std::function<void()> onEscapeBack, bool showBannerBackground)
{
    currentBackAction = std::move(onEscapeBack);
    if (useBannerBackground != showBannerBackground)
    {
        useBannerBackground = showBannerBackground;
        update();
    }

    if (activeSession != nullptr && activeSession != screen)
    {
        activeSession->requestStop();
        activeSession = nullptr;
    }

    QWidget* previous = screenStack->currentWidget();
    screenStack->addWidget(screen);
    screenStack->setCurrentWidget(screen);

    if (previous != nullptr && previous != screen)
    {
        screenStack->removeWidget(previous);
        previous->deleteLater();
    }
}

void MainWindow::showModeChoiceScreen()
{
    auto* choiceScreen = new ModeChoiceScreen(this);
    setScreen(choiceScreen, nullptr, false);

    connect(choiceScreen, &ModeChoiceScreen::guiModeChosen, this, [this]()
    {
        showMainMenu();
    });
    connect(choiceScreen, &ModeChoiceScreen::terminalModeChosen, this, []()
    {
        TerminalHandoff::requestSwitchToTerminal();
    });
    connect(choiceScreen, &ModeChoiceScreen::quitRequested, this, [this]()
    {
        close();
    });
}

void MainWindow::showMainMenu()
{
    auto* menuWidget = new QWidget(this);
    auto* layout = new QVBoxLayout(menuWidget);
    layout->setContentsMargins(24, 18, 24, 18);

    auto* heroCard = new QFrame(menuWidget);
    heroCard->setObjectName("heroCard");
    heroCard->setMaximumWidth(660);

    auto* heroLayout = new QVBoxLayout(heroCard);
    heroLayout->setContentsMargins(42, 32, 42, 34);
    heroLayout->setSpacing(12);

    auto* title = new QLabel("DINOTOFU", heroCard);
    title->setAlignment(Qt::AlignCenter);
    title->setObjectName("MainTitle");

    auto* subtitle = new QLabel("RPG & Arène — Application native Qt6", heroCard);
    subtitle->setAlignment(Qt::AlignCenter);
    subtitle->setStyleSheet("color: #f3e4bc; font-size: 17px; font-weight: bold;");

    auto* accountButton = new QPushButton("Jouer — Comptes & Personnages", heroCard);
    auto* optionsButton = new QPushButton("Options & Paramètres", heroCard);
    optionsButton->setObjectName("secondaryButton");
    auto* terminalButton = new QPushButton("Passer à la version terminale", heroCard);
    terminalButton->setObjectName("secondaryButton");
    auto* quitButton = new QPushButton("Quitter", heroCard);
    quitButton->setObjectName("secondaryButton");

    heroLayout->addWidget(title);
    heroLayout->addWidget(subtitle);
    heroLayout->addSpacing(18);
    heroLayout->addWidget(accountButton, 0, Qt::AlignHCenter);
    heroLayout->addWidget(optionsButton, 0, Qt::AlignHCenter);
    heroLayout->addWidget(terminalButton, 0, Qt::AlignHCenter);
    heroLayout->addWidget(quitButton, 0, Qt::AlignHCenter);

    layout->addStretch();
    layout->addWidget(heroCard, 0, Qt::AlignHCenter);
    layout->addStretch();

    auto* footerRow = new QHBoxLayout();
    auto* shortcutHint = new QLabel("F11 : Plein écran   •   Échap : Retour", menuWidget);
    shortcutHint->setObjectName("versionBadge");
    auto* versionLabel = new QLabel(
        QString("Dinotofu V%1").arg(QString::fromStdString(VersionInfo::currentVersion())),
        menuWidget
    );
    versionLabel->setObjectName("versionBadge");
    footerRow->addWidget(shortcutHint);
    footerRow->addStretch();
    footerRow->addWidget(versionLabel);
    layout->addLayout(footerRow);

    setScreen(menuWidget);

    connect(accountButton, &QPushButton::clicked, this, [this]()
    {
        showAccountScreen();
    });

    connect(optionsButton, &QPushButton::clicked, this, [this]()
    {
        showOptionsScreen();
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

void MainWindow::showOptionsScreen()
{
    auto* optionsScreen = new OptionsScreen(isFullScreen(), this);
    setScreen(optionsScreen, [this]() { showMainMenu(); });

    connect(optionsScreen, &OptionsScreen::backRequested, this, [this]()
    {
        showMainMenu();
    });

    connect(optionsScreen, &OptionsScreen::toggleFullscreenRequested, this, [this]()
    {
        toggleFullscreen();
    });
}

void MainWindow::showAccountScreen()
{
    auto* accountScreen = new AccountScreen(this);
    setScreen(accountScreen, [this]() { showMainMenu(); });

    connect(accountScreen, &AccountScreen::backRequested, this, [this]()
    {
        showMainMenu();
    });

    connect(accountScreen, &AccountScreen::accountSelected, this, [this](QWidget* screen)
    {
        setScreen(screen, [this]() { showAccountScreen(); });

        auto* actionScreen = qobject_cast<AccountActionScreen*>(screen);
        if (actionScreen == nullptr)
        {
            return;
        }

        connect(actionScreen, &AccountActionScreen::backRequested, this, [this]()
        {
            showAccountScreen();
        });

        connect(actionScreen, &AccountActionScreen::titlesRequested, this, [this](const QString& accountName)
        {
            showAccountTitlesScreen(accountName, [this]() { showAccountScreen(); });
        });

        connect(actionScreen, &AccountActionScreen::loginSucceeded, this, [this](const QString& accountName)
        {
            showCharacterScreen(accountName);
        });
    });
}

void MainWindow::showAccountTitlesScreen(const QString& accountName, std::function<void()> onBack)
{
    auto* titlesScreen = new AccountTitlesScreen(accountName.toStdString(), this);
    setScreen(titlesScreen, onBack);

    connect(titlesScreen, &AccountTitlesScreen::backRequested, this, [cb = std::move(onBack)]()
    {
        if (cb) cb();
    });
}

void MainWindow::showCharacterScreen(const QString& accountName)
{
    auto* charScreen = new CharacterScreen(accountName.toStdString(), this);
    setScreen(charScreen, [this]() { showAccountScreen(); });

    connect(charScreen, &CharacterScreen::playCharacterRequested,
            this, [this](const QString& acct, const QString& charName)
            {
                showGameSession(acct, charName, false);
            });

    connect(charScreen, &CharacterScreen::createOrManageCharacterRequested,
            this, [this](const QString& acct)
            {
                showGameSession(acct, "", true);
            });

    connect(charScreen, &CharacterScreen::titlesRequested,
            this, [this, accountName](const QString& acct)
            {
                showAccountTitlesScreen(acct, [this, accountName]() { showCharacterScreen(accountName); });
            });

    connect(charScreen, &CharacterScreen::switchToTerminalRequested, this, []()
    {
        TerminalHandoff::requestSwitchToTerminal();
    });

    connect(charScreen, &CharacterScreen::backRequested, this, [this]()
    {
        showAccountScreen();
    });
}

void MainWindow::showGameSession(
    const QString& accountName,
    const QString& characterName,
    bool forceCharacterMenu
)
{
    auto* sessionScreen = new GameSessionScreen(
        accountName.toStdString(),
        characterName.toStdString(),
        forceCharacterMenu,
        this
    );
    activeSession = sessionScreen;
    setScreen(sessionScreen);

    connect(sessionScreen, &GameSessionScreen::sessionEnded, this, [this, accountName, sessionScreen](bool quitApplication)
    {
        if (activeSession == sessionScreen)
        {
            activeSession = nullptr;
        }
        if (quitApplication)
        {
            close();
            return;
        }
        showCharacterScreen(accountName);
    });
}
