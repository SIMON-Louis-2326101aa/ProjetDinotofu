// EN: CombatTacticalPanel.cpp implements the native Qt6 combat arena cards with pixel-art portrait lookup, HP/Mana bars, status pills, initiative strip, and waiting/reserve mini-rows.
// FR: CombatTacticalPanel.cpp implémente les cartes de combat Qt6 avec chargement de portraits pixel-art, barres PV/Mana, badges de statuts, file d'initiative et mini-lignes de réserve/renforts.

#include "CombatTacticalPanel.hpp"

#include "core/UiLocalizationSystem.hpp"

#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHash>
#include <QLabel>
#include <QPainter>
#include <QPixmap>
#include <QProgressBar>
#include <QScrollArea>
#include <QSizePolicy>
#include <QVBoxLayout>

#include <algorithm>

namespace
{
    QString normalizeKey(const std::string& raw)
    {
        QString s = QString::fromStdString(raw).toLower().trimmed();
        s.replace("é", "e");
        s.replace("è", "e");
        s.replace("ê", "e");
        s.replace("ë", "e");
        s.replace("à", "a");
        s.replace("â", "a");
        s.replace("ä", "a");
        s.replace("î", "i");
        s.replace("ï", "i");
        s.replace("ô", "o");
        s.replace("ö", "o");
        s.replace("ù", "u");
        s.replace("û", "u");
        s.replace("ü", "u");
        s.replace("ç", "c");
        s.replace("œ", "oe");
        return s;
    }

    QPixmap loadCachedPortrait(const QString& key)
    {
        static QHash<QString, QPixmap> cache;
        auto it = cache.find(key);
        if (it != cache.end())
        {
            return it.value();
        }

        const QString path = QDir::currentPath() + "/assets/portraits/" + key + ".png";
        QPixmap pix;
        if (QFileInfo::exists(path))
        {
            pix.load(path);
        }
        cache.insert(key, pix);
        return pix;
    }

    QString portraitKeyForUnit(const GuiCombatUnitSnapshot& unit)
    {
        if (unit.statsHidden)
        {
            return "mystery";
        }
        if (unit.boss)
        {
            const QString specific = QString("boss_%1").arg(unit.bossId);
            if (!loadCachedPortrait(specific).isNull())
            {
                return specific;
            }
            return "boss_generic";
        }
        if (unit.kind == "Invocation")
        {
            return "summon";
        }

        const QString hay = normalizeKey(unit.name + " " + unit.type + " " + unit.raceName);

        if (unit.side == "Allié")
        {
            if (hay.contains("dinotofu")) return "dinotofu";
            if (hay.contains("elfe noir") || hay.contains("drow")) return "race_dark_elf";
            if (hay.contains("elfe")) return "race_elf";
            if (hay.contains("nain")) return "race_dwarf";
            if (hay.contains("gnome") || hay.contains("halfelin")) return "race_gnome";
            if (hay.contains("demi-dragon") || hay.contains("dracon")) return "race_half_dragon";
            if (hay.contains("tieff") || hay.contains("demon")) return "race_tiefling";
            if (hay.contains("aasimar")) return "race_aasimar";
            if (hay.contains("vampire")) return "race_vampire";
            if (hay.contains("kitsune") || hay.contains("renard")) return "race_kitsune";
            if (hay.contains("semi-loup") || hay.contains("semi-chat") || hay.contains("semi-chien") || hay.contains("loup")) return "race_beastkin";
            if (hay.contains("fee")) return "race_fairy";
            if (hay.contains("automate")) return "race_automaton";
            if (hay.contains("slime")) return "race_slime";
            if (hay.contains("squelette")) return "race_skeleton";
            if (hay.contains("orc")) return "race_orc";
            return "race_human";
        }

        // Ennemi : sélection par famille de créature
        if (hay.contains("loup") || hay.contains("ours") || hay.contains("sanglier") || hay.contains("renard") || hay.contains("chien") || hay.contains("lion") || hay.contains("tigre")) return "enemy_wolf";
        if (hay.contains("gobelin") || hay.contains("kobold")) return "enemy_goblin";
        if (hay.contains("brigand") || hay.contains("voleur") || hay.contains("bandit") || hay.contains("mercenaire") || hay.contains("garde") || hay.contains("assassin") || hay.contains("humain")) return "enemy_bandit";
        if (hay.contains("slime") || hay.contains("gelee") || hay.contains("vase")) return "enemy_slime";
        if (hay.contains("araignee") || hay.contains("scarabee") || hay.contains("scorpion") || hay.contains("guepe") || hay.contains("insecte")) return "enemy_spider";
        if (hay.contains("squelette") || hay.contains("zombie") || hay.contains("mort-vivant") || hay.contains("liche") || hay.contains("goule")) return "enemy_skeleton";
        if (hay.contains("spectre") || hay.contains("esprit") || hay.contains("fantome") || hay.contains("ombre") || hay.contains("ame")) return "enemy_ghost";
        if (hay.contains("orc") || hay.contains("ogre") || hay.contains("troll") || hay.contains("brute") || hay.contains("geant")) return "enemy_orc";
        if (hay.contains("golem") || hay.contains("automate") || hay.contains("statue") || hay.contains("armure") || hay.contains("construct")) return "enemy_golem";
        if (hay.contains("harpie") || hay.contains("corbeau") || hay.contains("oiseau") || hay.contains("chauve") || hay.contains("griffon") || hay.contains("hibou") || hay.contains("aile")) return "enemy_harpy";
        if (hay.contains("serpent") || hay.contains("lezard") || hay.contains("vipere") || hay.contains("basilic") || hay.contains("reptile")) return "enemy_serpent";
        if (hay.contains("champignon") || hay.contains("plante") || hay.contains("ronce") || hay.contains("liane") || hay.contains("treant") || hay.contains("spore")) return "enemy_plant";
        if (hay.contains("dragon") || hay.contains("wyverne") || hay.contains("drake")) return "enemy_drake";
        if (hay.contains("elementaire") || hay.contains("braise") || hay.contains("mephaite") || hay.contains("flamme") || hay.contains("givre") || hay.contains("foudre")) return "enemy_elemental";
        if (hay.contains("cultiste") || hay.contains("mage") || hay.contains("sorcier") || hay.contains("chaman") || hay.contains("necromancien")) return "enemy_cultist";
        return "enemy_wolf";
    }

    QPixmap buildFallbackMedallion(const GuiCombatUnitSnapshot& unit, bool isAllySide)
    {
        QPixmap pix(46, 46);
        pix.fill(Qt::transparent);
        QPainter p(&pix);
        p.setRenderHint(QPainter::Antialiasing, true);

        const QColor bg = unit.statsHidden
            ? QColor("#242a38")
            : (isAllySide ? QColor("#18375a") : QColor("#4d1722"));
        const QColor border = unit.statsHidden
            ? QColor("#7b8aa1")
            : (isAllySide ? QColor("#6ef2ff") : QColor("#ff6b7d"));

        p.setBrush(bg);
        p.setPen(QPen(border, 2));
        p.drawRoundedRect(2, 2, 42, 42, 7, 7);

        QString glyph = "?";
        if (!unit.statsHidden && !unit.name.empty())
        {
            glyph = QString::fromStdString(unit.name).trimmed().left(1).toUpper();
        }
        p.setPen(QColor("#ffe36e"));
        QFont f = p.font();
        f.setBold(true);
        f.setPixelSize(20);
        p.setFont(f);
        p.drawText(pix.rect(), Qt::AlignCenter, glyph);
        return pix;
    }

    QString hpChunkColorForPercent(int pct)
    {
        if (pct >= 60) return "#36c96c";
        if (pct >= 30) return "#f39c12";
        return "#e74c3c";
    }

    void clearLayoutWidgets(QLayout* layout)
    {
        if (layout == nullptr) return;
        while (QLayoutItem* item = layout->takeAt(0))
        {
            if (QWidget* w = item->widget())
            {
                w->deleteLater();
            }
            delete item;
        }
    }
}

CombatTacticalPanel::CombatTacticalPanel(QWidget* parent)
    : QFrame(parent)
{
    setObjectName("combatTacticalPanel");
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
    setMaximumHeight(265);

    auto* rootLayout = new QHBoxLayout(this);
    rootLayout->setContentsMargins(10, 8, 10, 8);
    rootLayout->setSpacing(10);

    // =========================================================
    // 1. LEFT SIDE : CAMP ALLIÉ
    // =========================================================
    auto* allyColumn = new QFrame(this);
    allyColumn->setObjectName("combatSideAlly");
    auto* allyColLayout = new QVBoxLayout(allyColumn);
    allyColLayout->setContentsMargins(10, 7, 10, 7);
    allyColLayout->setSpacing(6);

    auto* allyHeader = new QLabel("CAMP ALLIÉ", allyColumn);
    allyHeader->setStyleSheet("color: #7cd6ff; font-size: 11px; font-weight: bold; letter-spacing: 1px;");

    auto* allyScroll = new QScrollArea(allyColumn);
    allyScroll->setWidgetResizable(true);
    allyScroll->setFrameShape(QFrame::NoFrame);
    allyScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    allyScroll->setMaximumHeight(185);
    auto* allyCardsHost = new QWidget(allyScroll);
    allyCardsLayout = new QVBoxLayout(allyCardsHost);
    allyCardsLayout->setContentsMargins(0, 0, 2, 0);
    allyCardsLayout->setSpacing(5);
    allyScroll->setWidget(allyCardsHost);

    allyReserveContainer = new QWidget(allyColumn);
    auto* allyResWrap = new QVBoxLayout(allyReserveContainer);
    allyResWrap->setContentsMargins(0, 2, 0, 0);
    allyResWrap->setSpacing(3);
    allyReserveHeader = new QLabel("Invocations / Réserve", allyReserveContainer);
    allyReserveHeader->setStyleSheet("color: #9fb8d4; font-size: 10px; font-weight: bold;");
    allyReserveLayout = new QHBoxLayout();
    allyReserveLayout->setContentsMargins(0, 0, 0, 0);
    allyReserveLayout->setSpacing(5);
    allyResWrap->addWidget(allyReserveHeader);
    allyResWrap->addLayout(allyReserveLayout);
    allyReserveContainer->setVisible(false);

    allyColLayout->addWidget(allyHeader);
    allyColLayout->addWidget(allyScroll, 1);
    allyColLayout->addWidget(allyReserveContainer);

    // =========================================================
    // 2. CENTER : VS + INITIATIVE STRIP
    // =========================================================
    auto* centerColumn = new QFrame(this);
    centerColumn->setObjectName("combatCenterStrip");
    centerColumn->setMinimumWidth(148);
    centerColumn->setMaximumWidth(182);
    auto* centerLayout = new QVBoxLayout(centerColumn);
    centerLayout->setContentsMargins(6, 6, 6, 6);
    centerLayout->setSpacing(4);

    auto* vsBadge = new QLabel("VS", centerColumn);
    vsBadge->setAlignment(Qt::AlignCenter);
    vsBadge->setStyleSheet(
        "background-color: rgba(244, 196, 76, 42); color: #ffe36e; "
        "border: 1px solid #f4c44c; border-radius: 6px; padding: 2px 8px; "
        "font-size: 12px; font-weight: bold;"
    );

    turnBadgeLabel = new QLabel("Tour 1", centerColumn);
    turnBadgeLabel->setAlignment(Qt::AlignCenter);
    turnBadgeLabel->setStyleSheet("color: #d6deea; font-size: 10px; font-weight: bold;");

    auto* initTitle = new QLabel("INITIATIVE", centerColumn);
    initTitle->setAlignment(Qt::AlignCenter);
    initTitle->setStyleSheet("color: #9fb2c9; font-size: 9px; font-weight: bold; letter-spacing: 1px;");

    auto* initHost = new QWidget(centerColumn);
    initiativeLayout = new QVBoxLayout(initHost);
    initiativeLayout->setContentsMargins(0, 0, 0, 0);
    initiativeLayout->setSpacing(3);

    centerLayout->addWidget(vsBadge, 0, Qt::AlignHCenter);
    centerLayout->addWidget(turnBadgeLabel);
    centerLayout->addSpacing(2);
    centerLayout->addWidget(initTitle);
    centerLayout->addWidget(initHost);
    centerLayout->addStretch();

    // =========================================================
    // 3. RIGHT SIDE : LIGNE ENNEMIE
    // =========================================================
    auto* enemyColumn = new QFrame(this);
    enemyColumn->setObjectName("combatSideEnemy");
    auto* enemyColLayout = new QVBoxLayout(enemyColumn);
    enemyColLayout->setContentsMargins(10, 7, 10, 7);
    enemyColLayout->setSpacing(6);

    auto* enemyHeader = new QLabel("LIGNE ENNEMIE", enemyColumn);
    enemyHeader->setStyleSheet("color: #ff8090; font-size: 11px; font-weight: bold; letter-spacing: 1px;");

    auto* enemyScroll = new QScrollArea(enemyColumn);
    enemyScroll->setWidgetResizable(true);
    enemyScroll->setFrameShape(QFrame::NoFrame);
    enemyScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    enemyScroll->setMaximumHeight(185);
    auto* enemyCardsHost = new QWidget(enemyScroll);
    enemyCardsLayout = new QVBoxLayout(enemyCardsHost);
    enemyCardsLayout->setContentsMargins(0, 0, 2, 0);
    enemyCardsLayout->setSpacing(5);
    enemyScroll->setWidget(enemyCardsHost);

    enemyWaitingContainer = new QWidget(enemyColumn);
    auto* enemyWaitWrap = new QVBoxLayout(enemyWaitingContainer);
    enemyWaitWrap->setContentsMargins(0, 2, 0, 0);
    enemyWaitWrap->setSpacing(3);
    enemyWaitingHeader = new QLabel("Renforts en attente", enemyWaitingContainer);
    enemyWaitingHeader->setStyleSheet("color: #e3a8b0; font-size: 10px; font-weight: bold;");
    enemyWaitingLayout = new QHBoxLayout();
    enemyWaitingLayout->setContentsMargins(0, 0, 0, 0);
    enemyWaitingLayout->setSpacing(5);
    enemyWaitWrap->addWidget(enemyWaitingHeader);
    enemyWaitWrap->addLayout(enemyWaitingLayout);
    enemyWaitingContainer->setVisible(false);

    enemyColLayout->addWidget(enemyHeader);
    enemyColLayout->addWidget(enemyScroll, 1);
    enemyColLayout->addWidget(enemyWaitingContainer);

    rootLayout->addWidget(allyColumn, 1);
    rootLayout->addWidget(centerColumn, 0);
    rootLayout->addWidget(enemyColumn, 1);

    setVisible(false);
}

void CombatTacticalPanel::updateCombatState(const GuiCombatStateSnapshot& snapshot)
{
    latestSnapshot = snapshot;
    activeState = !snapshot.playerUnits.empty() || !snapshot.enemyUnits.empty();
    rebuildView();
    setVisible(activeState);
}

void CombatTacticalPanel::updateInitiativeOrder(const std::vector<std::string>& order)
{
    latestInitiative = order;
    if (activeState)
    {
        rebuildView();
    }
}

void CombatTacticalPanel::clearState()
{
    activeState = false;
    latestSnapshot = GuiCombatStateSnapshot{};
    latestInitiative.clear();
    clearLayoutWidgets(allyCardsLayout);
    clearLayoutWidgets(allyReserveLayout);
    clearLayoutWidgets(enemyCardsLayout);
    clearLayoutWidgets(enemyWaitingLayout);
    clearLayoutWidgets(initiativeLayout);
    setVisible(false);
}

bool CombatTacticalPanel::hasActiveState() const
{
    return activeState;
}

QWidget* CombatTacticalPanel::createUnitCard(
    const GuiCombatUnitSnapshot& unit,
    bool isAllySide,
    bool isCurrentActor
)
{
    auto* card = new QFrame();
    if (unit.dead)
    {
        card->setObjectName("combatUnitCardDead");
    }
    else if (isCurrentActor)
    {
        card->setObjectName("combatUnitCardActive");
    }
    else
    {
        card->setObjectName(isAllySide ? "combatUnitCardAlly" : "combatUnitCardEnemy");
    }
    card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    auto* row = new QHBoxLayout(card);
    row->setContentsMargins(8, 6, 8, 6);
    row->setSpacing(8);

    // 1) Portrait 46x46 (pixel-art PNG si disponible, sinon médaillon propre)
    auto* portraitLabel = new QLabel(card);
    portraitLabel->setFixedSize(46, 46);
    portraitLabel->setAlignment(Qt::AlignCenter);
    portraitLabel->setStyleSheet(
        isAllySide
            ? "border: 1px solid #4d88c4; border-radius: 6px; background-color: #0b1a2e;"
            : "border: 1px solid #a83b4c; border-radius: 6px; background-color: #260b11;"
    );

    const QString key = portraitKeyForUnit(unit);
    QPixmap pix = loadCachedPortrait(key);
    if (!pix.isNull())
    {
        portraitLabel->setPixmap(pix.scaled(44, 44, Qt::KeepAspectRatio, Qt::FastTransformation));
    }
    else
    {
        portraitLabel->setPixmap(buildFallbackMedallion(unit, isAllySide));
    }

    // 2) Bloc infos (nom/niveau + barre PV/Mana + statuts)
    auto* infoCol = new QVBoxLayout();
    infoCol->setContentsMargins(0, 0, 0, 0);
    infoCol->setSpacing(4);

    auto* topLine = new QHBoxLayout();
    topLine->setContentsMargins(0, 0, 0, 0);
    topLine->setSpacing(6);

    QString displayName = QString::fromStdString(UiLocalizationSystem::translate(unit.name));
    if (unit.elite && !unit.statsHidden)
    {
        displayName += " [Élite]";
    }
    else if (unit.boss && !unit.statsHidden)
    {
        displayName += " [Boss]";
    }

    auto* nameLabel = new QLabel(displayName, card);
    nameLabel->setStyleSheet(
        unit.dead
            ? "color: #8b95a5; font-size: 13px; font-weight: bold; text-decoration: line-through;"
            : (isAllySide
                ? "color: #eef7ff; font-size: 13px; font-weight: bold;"
                : "color: #ffdfe4; font-size: 13px; font-weight: bold;")
    );

    QString rightMeta;
    if (unit.statsHidden)
    {
        rightMeta = "Niv. ?";
    }
    else if (unit.level > 0)
    {
        rightMeta = QString("Niv. %1").arg(unit.level);
        if (!unit.type.empty() && unit.type != unit.name)
        {
            rightMeta += " · " + QString::fromStdString(UiLocalizationSystem::translate(unit.type));
        }
    }
    auto* metaLabel = new QLabel(rightMeta, card);
    metaLabel->setStyleSheet("color: #aebcd0; font-size: 11px;");
    metaLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    topLine->addWidget(nameLabel, 1);
    topLine->addWidget(metaLabel, 0);
    infoCol->addLayout(topLine);

    // Barres PV (+ Mana si applicable)
    auto* barsRow = new QHBoxLayout();
    barsRow->setContentsMargins(0, 0, 0, 0);
    barsRow->setSpacing(6);

    auto* hpBar = new QProgressBar(card);
    hpBar->setFixedHeight(16);
    if (unit.statsHidden)
    {
        hpBar->setRange(0, 100);
        hpBar->setValue(100);
        hpBar->setFormat("PV : ???");
        hpBar->setStyleSheet("QProgressBar::chunk { background-color: #4b586e; border-radius: 4px; }");
    }
    else
    {
        const int safeMax = std::max(1, unit.maxHp);
        const int safeHp = std::clamp(unit.hp, 0, safeMax);
        const int pct = safeHp * 100 / safeMax;
        hpBar->setRange(0, safeMax);
        hpBar->setValue(safeHp);
        hpBar->setFormat(QString("%1/%2 (%3%)").arg(safeHp).arg(safeMax).arg(pct));
        hpBar->setStyleSheet(
            QString("QProgressBar::chunk { background-color: %1; border-radius: 4px; }")
                .arg(hpChunkColorForPercent(pct))
        );
    }
    barsRow->addWidget(hpBar, 3);

    if (unit.maxMana > 0 && !unit.statsHidden)
    {
        auto* manaBar = new QProgressBar(card);
        manaBar->setFixedHeight(16);
        manaBar->setMinimumWidth(74);
        manaBar->setMaximumWidth(112);
        manaBar->setRange(0, unit.maxMana);
        manaBar->setValue(std::clamp(unit.mana, 0, unit.maxMana));
        manaBar->setFormat(QString("%1/%2 MP").arg(unit.mana).arg(unit.maxMana));
        manaBar->setStyleSheet("QProgressBar::chunk { background-color: #7b61ff; border-radius: 4px; }");
        barsRow->addWidget(manaBar, 1);
    }
    infoCol->addLayout(barsRow);

    // Badges de statuts / posture / compétence préparée
    QStringList pills;
    if (unit.dead)
    {
        pills << "KO";
    }
    else
    {
        if (!unit.preparedActionLabel.empty())
        {
            pills << ("Prépare : " + QString::fromStdString(unit.preparedActionLabel));
        }
        if (unit.defensePostureActive)
        {
            pills << (unit.defensePostureLabel.empty()
                ? QString("Garde")
                : QString::fromStdString(unit.defensePostureLabel));
        }
        if (unit.provoking)
        {
            pills << "Provocation";
        }
        for (const std::string& st : unit.statusLabels)
        {
            if (st == "Élite" || st == "Hors première ligne") continue;
            pills << QString::fromStdString(UiLocalizationSystem::translate(st));
            if (pills.size() >= 4) break;
        }
    }

    if (!pills.isEmpty())
    {
        QStringList rendered;
        for (const QString& pText : pills)
        {
            QString color = "#8fd4ff";
            QString bg = "rgba(32, 68, 108, 180)";
            const QString low = pText.toLower();
            if (low.startsWith("prépare") || low.startsWith("prepare"))
            {
                color = "#ffe36e";
                bg = "rgba(130, 82, 12, 220)";
            }
            else if (low == "ko" || low.contains("saign") || low.contains("empois") || low.contains("brul") || low.contains("brûl") || low.contains("affaibl"))
            {
                color = "#ff9ea9";
                bg = "rgba(112, 24, 38, 210)";
            }
            else if (low.contains("vulnér") || low.contains("vulner"))
            {
                color = "#6ef2ff";
                bg = "rgba(16, 76, 98, 210)";
            }
            rendered << QString("<span style='background-color:%1;color:%2;padding:1px 5px;border-radius:3px;'>[%3]</span>")
                .arg(bg, color, pText.toHtmlEscaped());
        }
        auto* statusLabel = new QLabel(rendered.join(" "), card);
        statusLabel->setTextFormat(Qt::RichText);
        statusLabel->setWordWrap(true);
        statusLabel->setStyleSheet("font-size: 10px; font-weight: bold;");
        infoCol->addWidget(statusLabel);
    }

    row->addWidget(portraitLabel, 0, Qt::AlignTop);
    row->addLayout(infoCol, 1);
    return card;
}

QWidget* CombatTacticalPanel::createCompactReservePill(const GuiCombatUnitSnapshot& unit, bool isAllySide)
{
    QString text = QString::fromStdString(UiLocalizationSystem::translate(unit.name));
    if (unit.kind == "Invocation")
    {
        text += QString(" (Invoc. %1/%2)").arg(unit.hp).arg(std::max(1, unit.maxHp));
    }
    else if (unit.statsHidden)
    {
        text += " (En attente)";
    }
    else
    {
        text += QString(" (%1/%2)").arg(unit.hp).arg(std::max(1, unit.maxHp));
    }

    auto* pill = new QLabel(text);
    pill->setStyleSheet(
        isAllySide
            ? "background-color: rgba(18, 38, 66, 210); color: #cde6ff; border: 1px solid #355a8a; border-radius: 5px; padding: 2px 7px; font-size: 10px;"
            : "background-color: rgba(54, 18, 26, 210); color: #f2c4cb; border: 1px solid #7d313f; border-radius: 5px; padding: 2px 7px; font-size: 10px;"
    );
    return pill;
}

void CombatTacticalPanel::rebuildView()
{
    clearLayoutWidgets(allyCardsLayout);
    clearLayoutWidgets(allyReserveLayout);
    clearLayoutWidgets(enemyCardsLayout);
    clearLayoutWidgets(enemyWaitingLayout);
    clearLayoutWidgets(initiativeLayout);

    if (!activeState)
    {
        return;
    }

    const int turnNum = std::max(1, latestSnapshot.turnNumber);
    turnBadgeLabel->setText(QString("Tour %1").arg(turnNum));

    // 1) Camp Allié : combattants actifs vs invocations/réserve
    int allyReserveCount = 0;
    for (const GuiCombatUnitSnapshot& unit : latestSnapshot.playerUnits)
    {
        const bool isReserveOrSummon = (unit.kind == "Invocation" || unit.kind == "Réserve");
        if (isReserveOrSummon)
        {
            if (allyReserveCount < 4)
            {
                allyReserveLayout->addWidget(createCompactReservePill(unit, true));
            }
            ++allyReserveCount;
        }
        else
        {
            const bool isActor = !latestSnapshot.currentActorName.empty()
                && latestSnapshot.currentActorName == unit.name;
            allyCardsLayout->addWidget(createUnitCard(unit, true, isActor));
        }
    }
    allyCardsLayout->addStretch();
    if (allyReserveCount > 0)
    {
        allyReserveHeader->setText(QString("Invocations / Réserve (%1)").arg(allyReserveCount));
        allyReserveLayout->addStretch();
        allyReserveContainer->setVisible(true);
    }
    else
    {
        allyReserveContainer->setVisible(false);
    }

    // 2) Ligne Ennemie : actifs vs renforts en attente
    int enemyWaitingCount = 0;
    for (const GuiCombatUnitSnapshot& unit : latestSnapshot.enemyUnits)
    {
        const bool isWaiting = (unit.kind == "En attente");
        if (isWaiting)
        {
            if (enemyWaitingCount < 4)
            {
                enemyWaitingLayout->addWidget(createCompactReservePill(unit, false));
            }
            ++enemyWaitingCount;
        }
        else
        {
            const bool isActor = !latestSnapshot.currentActorName.empty()
                && latestSnapshot.currentActorName == unit.name;
            enemyCardsLayout->addWidget(createUnitCard(unit, false, isActor));
        }
    }
    enemyCardsLayout->addStretch();
    if (enemyWaitingCount > 0)
    {
        enemyWaitingHeader->setText(QString("Renforts en attente (%1)").arg(enemyWaitingCount));
        enemyWaitingLayout->addStretch();
        enemyWaitingContainer->setVisible(true);
    }
    else
    {
        enemyWaitingContainer->setVisible(false);
    }

    // 3) Bande verticale d'initiative (connue)
    std::vector<std::string> initEntries = latestInitiative;
    if (initEntries.empty())
    {
        for (const GuiCombatUnitSnapshot& u : latestSnapshot.playerUnits)
        {
            if (!u.dead && u.kind != "Réserve") initEntries.push_back(u.name);
        }
        for (const GuiCombatUnitSnapshot& u : latestSnapshot.enemyUnits)
        {
            if (!u.dead && u.kind != "En attente") initEntries.push_back(u.name);
        }
    }

    const int maxShownInit = 5;
    for (std::size_t i = 0; i < initEntries.size() && static_cast<int>(i) < maxShownInit; ++i)
    {
        QString rawName = QString::fromStdString(UiLocalizationSystem::translate(initEntries[i]));
        if (rawName.size() > 20)
        {
            rawName = rawName.left(19) + "…";
        }
        const QString labelText = QString("%1. %2")
            .arg(static_cast<int>(i + 1))
            .arg(rawName);
        const bool highlight = !latestSnapshot.currentActorName.empty()
            && initEntries[i].find(latestSnapshot.currentActorName) != std::string::npos;

        auto* entryLbl = new QLabel(labelText);
        entryLbl->setAlignment(Qt::AlignCenter);
        entryLbl->setStyleSheet(
            highlight
                ? "background-color: rgba(244, 196, 76, 55); color: #ffe36e; border: 1px solid #f4c44c; border-radius: 5px; padding: 2px 5px; font-size: 10px; font-weight: bold;"
                : "background-color: rgba(16, 30, 50, 210); color: #d6deea; border: 1px solid #2b4a73; border-radius: 5px; padding: 2px 5px; font-size: 10px;"
        );
        initiativeLayout->addWidget(entryLbl);
    }
    if (static_cast<int>(initEntries.size()) > maxShownInit)
    {
        auto* moreLbl = new QLabel(QString("+%1 autre(s)").arg(static_cast<int>(initEntries.size()) - maxShownInit));
        moreLbl->setAlignment(Qt::AlignCenter);
        moreLbl->setStyleSheet("color: #9fb2c9; font-size: 9px;");
        initiativeLayout->addWidget(moreLbl);
    }
}
