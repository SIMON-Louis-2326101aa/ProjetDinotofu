// EN: Main Qt6 window managing QStackedWidget navigation, window geometry persistence, shortcuts, and live Dinotofu sessions.
// FR: Fenêtre principale Qt6 gérant la navigation QStackedWidget, la persistance de fenêtre, les raccourcis et les sessions Dinotofu complètes.

#ifndef MAINWINDOW_HPP
#define MAINWINDOW_HPP

#include <QMainWindow>
#include <QPixmap>
#include <QString>

#include <functional>

class GameSessionScreen;
class QCloseEvent;
class QKeyEvent;
class QPaintEvent;
class QStackedWidget;

class MainWindow : public QMainWindow
{
public:
    explicit MainWindow(bool startOnModeChoice = false, QWidget* parent = nullptr);
    ~MainWindow() override;

protected:
    void paintEvent(QPaintEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void closeEvent(QCloseEvent* event) override;

private:
    void setScreen(QWidget* screen, std::function<void()> onEscapeBack = nullptr, bool showBannerBackground = true);
    void toggleFullscreen();

    void showModeChoiceScreen();
    void showMainMenu();
    void showOptionsScreen();
    void showAccountScreen();
    void showAccountTitlesScreen(const QString& accountName, std::function<void()> onBack);
    void showCharacterScreen(const QString& accountName);
    void showGameSession(const QString& accountName, const QString& characterName, bool forceCharacterMenu);

    QPixmap backgroundPixmap;
    bool useBannerBackground = true;
    QStackedWidget* screenStack = nullptr;
    GameSessionScreen* activeSession = nullptr;
    std::function<void()> currentBackAction;
};

#endif
