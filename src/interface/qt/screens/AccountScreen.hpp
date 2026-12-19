// EN: AccountScreen.hpp lists saved accounts inside a scrollable card list with live search.
// FR: AccountScreen.hpp affiche les comptes sauvegardés dans une liste scrollable de cartes avec recherche en direct.

#ifndef ACCOUNTSCREEN_HPP
#define ACCOUNTSCREEN_HPP

#include <QString>
#include <QWidget>

class QLineEdit;
class QVBoxLayout;

class AccountScreen : public QWidget
{
    Q_OBJECT

public:
    explicit AccountScreen(QWidget* parent = nullptr);

signals:
    void backRequested();
    void accountSelected(QWidget* screen);

private:
    void loadAccounts(const QString& filterText = QString());

    QLineEdit* searchEdit = nullptr;
    QVBoxLayout* accountsLayout = nullptr;
};

#endif
