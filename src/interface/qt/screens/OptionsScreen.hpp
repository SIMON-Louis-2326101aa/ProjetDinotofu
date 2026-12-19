// EN: OptionsScreen.hpp implements the native Qt6 global settings screen.
// FR: OptionsScreen.hpp implémente l'écran natif Qt6 des paramètres globaux.

#ifndef OPTIONSSCREEN_HPP
#define OPTIONSSCREEN_HPP

#include <QWidget>

class QCheckBox;
class QComboBox;
class QPushButton;

class OptionsScreen : public QWidget
{
    Q_OBJECT

public:
    explicit OptionsScreen(bool isFullScreenNow, QWidget* parent = nullptr);

signals:
    void backRequested();
    void toggleFullscreenRequested();

private:
    void applyAndSave();

    QComboBox* languageCombo = nullptr;
    QComboBox* playerColorCombo = nullptr;
    QComboBox* pauseModeCombo = nullptr;
    QComboBox* hintFreqCombo = nullptr;
    QCheckBox* conciseCombatCheck = nullptr;
    QCheckBox* ansiColorsCheck = nullptr;
    QPushButton* fullscreenButton = nullptr;
};

#endif
