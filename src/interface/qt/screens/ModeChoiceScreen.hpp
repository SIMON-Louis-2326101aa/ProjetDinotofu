// EN: ModeChoiceScreen.hpp displays the desktop launch mode selector with the site logo above and no banner background.
// FR: ModeChoiceScreen.hpp affiche le sélecteur graphique de mode de lancement avec le logo du site au-dessus et sans bannière en fond.

#ifndef MODECHOICESCREEN_HPP
#define MODECHOICESCREEN_HPP

#include <QWidget>

class ModeChoiceScreen : public QWidget
{
    Q_OBJECT

public:
    explicit ModeChoiceScreen(QWidget* parent = nullptr);

signals:
    void guiModeChosen();
    void terminalModeChosen();
    void quitRequested();
};

#endif
