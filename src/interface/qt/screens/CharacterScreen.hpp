// EN: CharacterScreen.hpp displays playable character cards inside a scrollable, filterable list in Qt6.
// FR: CharacterScreen.hpp affiche les cartes des personnages jouables dans une liste scrollable et filtrable en Qt6.

#ifndef CHARACTERSCREEN_HPP
#define CHARACTERSCREEN_HPP

#include <QString>
#include <QWidget>

#include <string>

class QLineEdit;
class QVBoxLayout;

class CharacterScreen : public QWidget
{
    Q_OBJECT

public:
    explicit CharacterScreen(const std::string& accountName, QWidget* parent = nullptr);

signals:
    void playCharacterRequested(const QString& accountName, const QString& characterName);
    void createOrManageCharacterRequested(const QString& accountName);
    void titlesRequested(const QString& accountName);
    void switchToTerminalRequested();
    void backRequested();

private:
    void rebuildCharacterList(const QString& filterText = QString());

    std::string accountName;
    QLineEdit* searchEdit = nullptr;
    QVBoxLayout* listLayout = nullptr;
};

#endif
