// EN: CombatTacticalPanel.hpp renders the native Qt6 tactical combat arena (Ally cards vs Enemy cards, initiative strip, reserve/waiting queues, and pixel-art portraits).
// FR: CombatTacticalPanel.hpp affiche l'arène tactique de combat Qt6 (cartes Camp Allié vs Ligne Ennemie, initiative, réserve/renforts et portraits pixel-art).

#ifndef COMBATTACTICALPANEL_HPP
#define COMBATTACTICALPANEL_HPP

#include "interface/model/CombatStateSnapshot.hpp"

#include <QFrame>

#include <string>
#include <vector>

class QHBoxLayout;
class QLabel;
class QScrollArea;
class QVBoxLayout;
class QWidget;

class CombatTacticalPanel : public QFrame
{
    Q_OBJECT

public:
    explicit CombatTacticalPanel(QWidget* parent = nullptr);

    void updateCombatState(const GuiCombatStateSnapshot& snapshot);
    void updateInitiativeOrder(const std::vector<std::string>& order);
    void clearState();
    bool hasActiveState() const;

private:
    void rebuildView();
    QWidget* createUnitCard(const GuiCombatUnitSnapshot& unit, bool isAllySide, bool isCurrentActor);
    QWidget* createCompactReservePill(const GuiCombatUnitSnapshot& unit, bool isAllySide);

    bool activeState = false;
    GuiCombatStateSnapshot latestSnapshot;
    std::vector<std::string> latestInitiative;

    QVBoxLayout* allyCardsLayout = nullptr;
    QWidget* allyReserveContainer = nullptr;
    QLabel* allyReserveHeader = nullptr;
    QHBoxLayout* allyReserveLayout = nullptr;

    QLabel* turnBadgeLabel = nullptr;
    QVBoxLayout* initiativeLayout = nullptr;

    QVBoxLayout* enemyCardsLayout = nullptr;
    QWidget* enemyWaitingContainer = nullptr;
    QLabel* enemyWaitingHeader = nullptr;
    QHBoxLayout* enemyWaitingLayout = nullptr;
};

#endif
