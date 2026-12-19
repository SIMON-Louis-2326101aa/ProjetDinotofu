#ifndef ACCOUNTACTIONSCREEN_HPP
#define ACCOUNTACTIONSCREEN_HPP

#include <QString>
#include <QWidget>

#include "save/SaveManager.hpp"

class AccountActionScreen : public QWidget
{
    Q_OBJECT

public:
    explicit AccountActionScreen(
        const AccountSaveSummary& account,
        QWidget* parent = nullptr
    );

signals:
    void backRequested();
    void loginSucceeded(const QString& accountName);
    void titlesRequested(const QString& accountName);

private:
    AccountSaveSummary account;
};

#endif
