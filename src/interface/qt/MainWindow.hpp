// EN: Main Qt6 window managing navigation between menus, accounts and the in-development screen.
// FR: Fenêtre principale Qt6 gérant la navigation entre menus, comptes et écran en production.

#ifndef MAINWINDOW_HPP
#define MAINWINDOW_HPP

#include <QMainWindow>
#include <QPixmap>
#include <QString>

#include <functional>

class QPaintEvent;

class MainWindow : public QMainWindow
{
public:
    explicit MainWindow(QWidget* parent = nullptr);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    void showMainMenu();
    void showAccountScreen();
    void showInDevelopmentScreen(
        const QString& sectionSummary,
        std::function<void()> onBack
    );

    QPixmap backgroundPixmap;
};

#endif
