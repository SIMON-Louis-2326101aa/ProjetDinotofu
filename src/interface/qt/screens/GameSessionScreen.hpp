// EN: GameSessionScreen.hpp runs the full Dinotofu engine natively inside Qt6 with a live HUD, rich ANSI colors, combat grid, 2-column inspector, and generic MenuScreen rendering.
// FR: GameSessionScreen.hpp exécute le moteur complet Dinotofu nativement dans Qt6 avec HUD temps réel, couleurs ANSI riches, grille de combat, inspecteur 2 colonnes et rendu générique MenuScreen.

#ifndef GAMESESSIONSCREEN_HPP
#define GAMESESSIONSCREEN_HPP

#include "interface/UiBridge.hpp"
#include "interface/model/MenuScreen.hpp"

#include <QWidget>

#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

class CombatTacticalPanel;
class QFrame;
class QGridLayout;
class QHBoxLayout;
class QKeyEvent;
class QLabel;
class QLineEdit;
class QProgressBar;
class QPushButton;
class QResizeEvent;
class QScrollArea;
class QTextBrowser;
class QVBoxLayout;

class GameSessionScreen : public QWidget
{
    Q_OBJECT

public:
    explicit GameSessionScreen(
        const std::string& accountName,
        const std::string& characterName = "",
        bool forceCharacterMenu = false,
        QWidget* parent = nullptr
    );
    ~GameSessionScreen() override;

    void requestStop();

signals:
    void sessionEnded(bool quitApplication);

protected:
    void keyPressEvent(QKeyEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    enum class WaitKind
    {
        None,
        Choice,
        Line,
        Enter
    };

    void startEngineThread();
    void applyHudSnapshot(const UiHudSnapshot& hud);
    void refreshContextualBannerForScreen(const std::string& screenId);
    void applyCombatVisualTheme(bool combat);
    void appendLogHtmlLine(const QString& htmlLine);
    void clearLogArea();
    void renderMenuScreenOnUi(const MenuScreen& screen, bool interactiveChoice, int minChoice, int maxChoice, bool fromOptionsOnly, bool allowDisabled);
    int computeOptionColumns() const;
    void rebuildOptionButtons();
    void refreshOptionButtonElisions();
    void setSelectedOptionIndex(int index);
    void updateDetailPanelForOption(const MenuOption* option);
    void toggleComparePinForCurrentOption();
    void clearComparePin();
    void refreshComparePinnedButtonStyles();
    bool isSameOptionForCompare(const MenuOption& a, const MenuOption& b) const;
    void showContinueControls();
    void showTextInputControls(const QString& placeholder);
    void hideInteractiveInputs();

    void submitChoice(int choice);
    void submitLine(const std::string& text);
    void submitContinue();

    std::string accountName;
    std::string characterName;
    bool forceCharacterMenu = false;

    std::mutex stateMutex;
    std::condition_variable stateCv;
    bool stopRequested = false;
    WaitKind waitingFor = WaitKind::None;
    bool responseReady = false;
    int choiceResponse = 0;
    std::string lineResponse;
    std::thread workerThread;

    // Live UI state (Qt main thread only)
    bool combatThemeActive = false;
    MenuScreen currentScreen;
    bool currentInteractiveChoice = false;
    int currentMinChoice = 0;
    int currentMaxChoice = 0;
    bool currentFromOptionsOnly = true;
    bool currentAllowDisabled = false;
    std::size_t currentPage = 0;
    std::size_t totalPages = 1;
    int lastColumnCount = 2;
    int selectedButtonIndex = -1;
    int inspectedButtonIndex = -1;
    bool quickMenuOptionAvailable = false;
    bool enginePrevPageAvailable = false;
    bool engineNextPageAvailable = false;
    bool hasUnreadNonInteractiveNotice = false;
    bool hasComparePinned = false;
    MenuOption comparePinnedOption{0, ""};
    std::string compareScreenContextKey;
    std::vector<MenuOption> currentPageDisplayedOptions;
    std::vector<MenuOption> currentPinnedOptions;
    std::vector<MenuOption> activeButtonOptions;
    std::vector<QPushButton*> activeOptionButtons;

    // HUD widgets
    QFrame* hudFrame = nullptr;
    QLabel* hudIdentityLabel = nullptr;
    QProgressBar* hudHpBar = nullptr;
    QProgressBar* hudManaBar = nullptr;
    QLabel* hudMetaLabel = nullptr;
    QPushButton* quickMenuButton = nullptr;
    QPushButton* disembodyButton = nullptr;

    // Main content widgets
    QFrame* mainCard = nullptr;
    QLabel* screenTitleLabel = nullptr;
    QLabel* screenSubtitleLabel = nullptr;
    UiHudSnapshot lastHudSnapshot;
    CombatTacticalPanel* combatTacticalPanel = nullptr;
    QFrame* contextBannerFrame = nullptr;
    QLabel* contextBannerLabel = nullptr;
    QTextBrowser* logView = nullptr;
    QFrame* detailPanel = nullptr;
    QLabel* detailTitleLabel = nullptr;
    QWidget* compareBar = nullptr;
    QPushButton* comparePinButton = nullptr;
    QPushButton* compareClearButton = nullptr;
    QTextBrowser* detailContentView = nullptr;

    // Interactive footer widgets
    QWidget* optionsContainer = nullptr;
    QGridLayout* optionsGrid = nullptr;
    QScrollArea* optionsScroll = nullptr;
    QWidget* paginationBar = nullptr;
    QPushButton* prevPageButton = nullptr;
    QLabel* pageIndicatorLabel = nullptr;
    QPushButton* nextPageButton = nullptr;

    QWidget* continueBar = nullptr;
    QPushButton* continueButton = nullptr;

    QWidget* inputBar = nullptr;
    QLineEdit* textInputEdit = nullptr;
    QPushButton* textSubmitButton = nullptr;
};

#endif
