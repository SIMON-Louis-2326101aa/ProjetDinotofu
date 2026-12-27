// EN: GameSessionScreen.cpp implements the native Qt6 generic MenuScreen engine, live HUD, combat grid, and 2-column item inspector.
// FR: GameSessionScreen.cpp implémente le moteur Qt6 générique MenuScreen, le HUD live, la grille de combat et l'inspecteur 2 colonnes.

#include "GameSessionScreen.hpp"
#include "../AnsiRichText.hpp"

#include "core/Console.hpp"
#include "core/Game.hpp"
#include "core/UiLocalizationSystem.hpp"
#include "interface/TerminalColorizer.hpp"
#include "interface/TerminalInterface.hpp"

#include <QEvent>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMetaObject>
#include <QProgressBar>
#include <QPushButton>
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
    // 1. PERMANENT TOP HUD BAR
    // =========================================================
    hudFrame = new QFrame(this);
    hudFrame->setObjectName("hudBar");
    auto* hudLayout = new QHBoxLayout(hudFrame);
    hudLayout->setContentsMargins(14, 8, 14, 8);
    hudLayout->setSpacing(14);

    hudIdentityLabel = new QLabel(
        QString("Compte : %1").arg(QString::fromStdString(accountName)),
        hudFrame
    );
    hudIdentityLabel->setStyleSheet("color: #ffe36e; font-size: 15px; font-weight: bold;");

    hudHpBar = new QProgressBar(hudFrame);
    hudHpBar->setRange(0, 100);
    hudHpBar->setValue(100);
    hudHpBar->setFixedWidth(180);
    hudHpBar->setFormat("PV : --/--");

    hudManaBar = new QProgressBar(hudFrame);
    hudManaBar->setRange(0, 100);
    hudManaBar->setValue(100);
    hudManaBar->setFixedWidth(150);
    hudManaBar->setFormat("Mana : --/--");
    hudManaBar->setStyleSheet(
        "QProgressBar::chunk { background-color: #7b61ff; border-radius: 5px; }"
    );

    hudMetaLabel = new QLabel("En attente du personnage...", hudFrame);
    hudMetaLabel->setTextFormat(Qt::RichText);
    hudMetaLabel->setStyleSheet("color: #d6deea; font-size: 13px;");

    quickMenuButton = new QPushButton("Menu rapide", hudFrame);
    quickMenuButton->setObjectName("compactButton");
    quickMenuButton->setFocusPolicy(Qt::NoFocus);
    quickMenuButton->setEnabled(false);
    quickMenuButton->setToolTip("Ouvrir le Menu rapide hors combat (raccourci M).");

    disembodyButton = new QPushButton("Se désincarner", hudFrame);
    disembodyButton->setObjectName("compactSecondaryButton");
    disembodyButton->setToolTip("Revenir à la sélection des personnages du compte.");

    hudLayout->addWidget(hudIdentityLabel);
    hudLayout->addWidget(hudHpBar);
    hudLayout->addWidget(hudManaBar);
    hudLayout->addWidget(hudMetaLabel, 1);
    hudLayout->addWidget(quickMenuButton);
    hudLayout->addWidget(disembodyButton);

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
    detailTitleLabel->setStyleSheet("color: #ffe36e; font-size: 16px; font-weight: bold;");
    detailTitleLabel->setWordWrap(true);

    detailContentView = new QTextBrowser(detailPanel);
    detailContentView->setObjectName("richLogView");
    detailContentView->setStyleSheet("border: none; background: transparent; padding: 0px;");

    detailLayout->addWidget(detailTitleLabel);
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

    hudIdentityLabel->setText(
        QString("%1  —  Niv. %2 %3 (%4)")
            .arg(QString::fromStdString(hud.playerName))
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
    hudMetaLabel->setText(metaParts);

    if (hud.inCombat != combatThemeActive)
    {
        applyCombatVisualTheme(hud.inCombat);
    }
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

    const bool combatScreen = combatThemeActive || Console::isActiveCombatLocked() || isCombatScreenId(screen.getScreenId());
    applyCombatVisualTheme(combatScreen);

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
        if (opt.hasStructuredItemData() || !opt.getHint().empty())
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
        const QString cleanLabel = AnsiRichText::stripAnsi(UiLocalizationSystem::translate(opt.getLabel()));
        QString btnText;
        if (displayHotkey >= 1 && displayHotkey <= 9 && !isPinned)
        {
            btnText = QString("[%1]  %2").arg(displayHotkey).arg(cleanLabel);
        }
        else
        {
            btnText = QString("[%1]  %2").arg(opt.getNumber()).arg(cleanLabel);
        }
        if (!opt.isEnabled())
        {
            btnText += "  [Verrouillé]";
        }
        else if (opt.hasStructuredItemData() && !opt.getItemData().price.empty())
        {
            btnText += QString("  •  %1").arg(QString::fromStdString(opt.getItemData().price));
        }

        auto* btn = new QPushButton(btnText, optionsContainer);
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
        btn->setProperty("optionNumber", opt.getNumber());
        btn->setProperty("isPinnedOption", isPinned);
        btn->setProperty("optionListIndex", listIndex);
        btn->setProperty("keyboardSelected", false);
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

    const int totalRows = (col == 0) ? row : (row + 1);
    const int desiredHeight = std::max(44, totalRows * 38 + 10);
    const int maxAllowedHeight = std::max(140, std::min(320, (height() > 0 ? height() : 720) * 42 / 100));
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

    detailPanel->setVisible(hasAnyDetail);
    if (!activeOptionButtons.empty())
    {
        setSelectedOptionIndex(0);
    }

    setFocus();
}

void GameSessionScreen::setSelectedOptionIndex(int index)
{
    if (activeOptionButtons.empty())
    {
        selectedButtonIndex = -1;
        return;
    }

    const int count = static_cast<int>(activeOptionButtons.size());
    const int wrapped = ((index % count) + count) % count;

    if (wrapped == selectedButtonIndex)
    {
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
            const int desiredHeight = std::max(44, totalRows * 38 + 10);
            const int maxAllowedHeight = std::max(140, std::min(320, (height() > 0 ? height() : 720) * 42 / 100));
            optionsScroll->setFixedHeight(std::min(desiredHeight, maxAllowedHeight));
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

    const QString title = AnsiRichText::stripAnsi(UiLocalizationSystem::translate(option->getLabel()));
    detailTitleLabel->setText(title);

    QString html;
    if (option->hasStructuredItemData())
    {
        const MenuOptionItemData& d = option->getItemData();
        auto addField = [&](const QString& label, const std::string& val, const QString& color = "#f0e6d2")
        {
            if (val.empty()) return;
            html += QString("<div style='margin-bottom:6px;'><span style='color:#9fb2c9;font-weight:700;'>%1 :</span> "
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
        addField("Récompense", d.reward, "#ffe36e");
        addField("Progression", d.progress, "#7ab4ff");
        addField("Propriétaire", d.owner, "#d6deea");
        addField("Détails", d.detail, "#f0e6d2");
    }

    if (!option->getHint().empty())
    {
        html += "<div style='margin-top:8px;color:#c8d2e0;'>"
            + colorizedToHtml(option->getHint(), TerminalColorContext::General)
            + "</div>";
    }

    if (!option->isEnabled())
    {
        html += "<div style='margin-top:10px;color:#ff6b7d;font-weight:700;'>Option actuellement verrouillée.</div>";
    }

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
