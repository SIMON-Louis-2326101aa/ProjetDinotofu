#ifndef MAINWINDOW_HPP
#define MAINWINDOW_HPP

#include <QMainWindow>
#include <QString>

#include <functional>

class MainWindow : public QMainWindow
{
public:
    explicit MainWindow(QWidget* parent = nullptr);

private:
    void showMainMenu();
    void showAccountScreen();
    void showInDevelopmentScreen(
        const QString& sectionSummary,
        std::function<void()> onBack
    );
};

#endif
