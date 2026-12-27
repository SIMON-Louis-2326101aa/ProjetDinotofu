// EN: AccountTitlesScreen.hpp displays the permanent account title archive in Qt6 with search, tabs, and primary categories.
// FR: AccountTitlesScreen.hpp affiche l'archive permanente des titres du compte en Qt6 avec recherche, onglets et catégories principales.

#ifndef ACCOUNTTITLESSCREEN_HPP
#define ACCOUNTTITLESSCREEN_HPP

#include <QString>
#include <QWidget>

#include <string>

class QLineEdit;
class QTextBrowser;

class AccountTitlesScreen : public QWidget
{
    Q_OBJECT

public:
    explicit AccountTitlesScreen(const std::string& accountName, QWidget* parent = nullptr);

signals:
    void backRequested();

private:
    void rebuildViews(const QString& filterText);

    std::string accountName;
    QLineEdit* searchEdit = nullptr;
    QTextBrowser* unlockedView = nullptr;
    QTextBrowser* tournamentView = nullptr;
    QTextBrowser* visibleRemainingView = nullptr;
    QTextBrowser* hiddenCategoriesView = nullptr;
};

#endif
