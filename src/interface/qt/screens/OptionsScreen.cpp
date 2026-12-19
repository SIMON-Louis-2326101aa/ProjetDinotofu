// EN: OptionsScreen.cpp binds native Qt6 controls directly to Dinotofu's live global settings.
// FR: OptionsScreen.cpp relie les contrôles natifs Qt6 directement aux paramètres globaux réels de Dinotofu.

#include "OptionsScreen.hpp"
#include "../dialogs/MessageDialog.hpp"

#include "core/Console.hpp"
#include "core/UiLocalizationSystem.hpp"
#include "interface/TerminalColorizer.hpp"
#include "interface/TerminalInterface.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

OptionsScreen::OptionsScreen(bool isFullScreenNow, QWidget* parent)
    : QWidget(parent)
{
    UiLocalizationSystem::initializeFromGlobalPreferences();

    auto* outerLayout = new QVBoxLayout(this);
    outerLayout->setContentsMargins(40, 28, 40, 28);

    auto* card = new QFrame(this);
    card->setObjectName("rpgCard");
    card->setMaximumWidth(780);

    auto* cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(36, 28, 36, 28);
    cardLayout->setSpacing(16);

    auto* title = new QLabel("OPTIONS & PARAMÈTRES", card);
    title->setObjectName("screenTitle");
    title->setAlignment(Qt::AlignCenter);

    auto* subtitle = new QLabel(
        "Ces réglages sont partagés avec le moteur Dinotofu (Terminal et Interface Qt6).",
        card
    );
    subtitle->setObjectName("mutedHint");
    subtitle->setAlignment(Qt::AlignCenter);
    subtitle->setWordWrap(true);

    auto* form = new QFormLayout();
    form->setSpacing(14);
    form->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);

    languageCombo = new QComboBox(card);
    const std::string currentLang = UiLocalizationSystem::currentLanguageCode();
    int langIndex = 0;
    const auto languages = UiLocalizationSystem::availableLanguages();
    for (std::size_t i = 0; i < languages.size(); ++i)
    {
        languageCombo->addItem(
            QString::fromStdString(languages[i].displayName),
            QString::fromStdString(languages[i].code)
        );
        if (languages[i].code == currentLang)
        {
            langIndex = static_cast<int>(i);
        }
    }
    languageCombo->setCurrentIndex(langIndex);
    form->addRow("Langue (Language) :", languageCombo);

    playerColorCombo = new QComboBox(card);
    const std::string currentColor = TerminalColorizer::currentPlayerColorId();
    int colorIndex = 0;
    const auto& colors = TerminalColorizer::availablePlayerColors();
    for (std::size_t i = 0; i < colors.size(); ++i)
    {
        playerColorCombo->addItem(
            QString::fromStdString(colors[i].label),
            QString::fromStdString(colors[i].id)
        );
        if (colors[i].id == currentColor)
        {
            colorIndex = static_cast<int>(i);
        }
    }
    playerColorCombo->setCurrentIndex(colorIndex);
    form->addRow("Couleur de ton nom :", playerColorCombo);

    pauseModeCombo = new QComboBox(card);
    pauseModeCombo->addItem("Normal (rythme RPG standard)", static_cast<int>(ConsolePauseMode::Normal));
    pauseModeCombo->addItem("Rapide (pauses réduites)", static_cast<int>(ConsolePauseMode::Fast));
    pauseModeCombo->addItem("Instantané (aucune pause forcée)", static_cast<int>(ConsolePauseMode::Instant));
    const int currentPause = static_cast<int>(Console::getPauseMode());
    for (int i = 0; i < pauseModeCombo->count(); ++i)
    {
        if (pauseModeCombo->itemData(i).toInt() == currentPause)
        {
            pauseModeCombo->setCurrentIndex(i);
            break;
        }
    }
    form->addRow("Rythme des pauses :", pauseModeCombo);

    hintFreqCombo = new QComboBox(card);
    hintFreqCombo->addItem("Nulle (affichage épuré)", "null");
    hintFreqCombo->addItem("Faible (indications essentielles)", "faible");
    hintFreqCombo->addItem("Normale (défaut)", "normal");
    hintFreqCombo->addItem("Forte (conseils détaillés)", "forte");
    const QString activeFreq = QString::fromStdString(TerminalInterface::getActiveHintFrequency());
    const int freqIdx = hintFreqCombo->findData(activeFreq);
    hintFreqCombo->setCurrentIndex(freqIdx >= 0 ? freqIdx : 2);
    form->addRow("Fréquence des aides :", hintFreqCombo);

    conciseCombatCheck = new QCheckBox("Affichage de combat concis (moins de blocs répétitifs)", card);
    conciseCombatCheck->setChecked(TerminalInterface::isConciseCombatDisplay());
    form->addRow("", conciseCombatCheck);

    ansiColorsCheck = new QCheckBox("Couleurs riches activées (dégradé PV, critiques, titres, moments)", card);
    ansiColorsCheck->setChecked(Console::isAnsiColorUserEnabled());
    form->addRow("", ansiColorsCheck);

    fullscreenButton = new QPushButton(
        isFullScreenNow ? "Quitter le plein écran (F11)" : "Passer en plein écran (F11)",
        card
    );
    fullscreenButton->setObjectName("compactSecondaryButton");
    form->addRow("Fenêtre :", fullscreenButton);

    auto* buttonRow = new QHBoxLayout();
    buttonRow->setSpacing(14);
    auto* saveButton = new QPushButton("Enregistrer et retour", card);
    saveButton->setObjectName("compactButton");
    auto* cancelButton = new QPushButton("Retour sans sauvegarder", card);
    cancelButton->setObjectName("compactSecondaryButton");
    buttonRow->addStretch();
    buttonRow->addWidget(cancelButton);
    buttonRow->addWidget(saveButton);
    buttonRow->addStretch();

    cardLayout->addWidget(title);
    cardLayout->addWidget(subtitle);
    cardLayout->addSpacing(8);
    cardLayout->addLayout(form);
    cardLayout->addSpacing(12);
    cardLayout->addLayout(buttonRow);

    outerLayout->addStretch();
    outerLayout->addWidget(card, 0, Qt::AlignHCenter);
    outerLayout->addStretch();

    connect(fullscreenButton, &QPushButton::clicked, this, [this]()
    {
        emit toggleFullscreenRequested();
        const bool nextFs = !window()->isFullScreen();
        fullscreenButton->setText(
            nextFs ? "Quitter le plein écran (F11)" : "Passer en plein écran (F11)"
        );
    });

    connect(saveButton, &QPushButton::clicked, this, [this]()
    {
        applyAndSave();
        emit backRequested();
    });

    connect(cancelButton, &QPushButton::clicked, this, [this]()
    {
        emit backRequested();
    });
}

void OptionsScreen::applyAndSave()
{
    const std::string langCode = languageCombo->currentData().toString().toStdString();
    UiLocalizationSystem::setLanguage(langCode, true, true);

    const std::string colorId = playerColorCombo->currentData().toString().toStdString();
    TerminalColorizer::setPlayerColorId(colorId, true);

    const auto pauseMode = static_cast<ConsolePauseMode>(pauseModeCombo->currentData().toInt());
    Console::setPauseMode(pauseMode);

    const std::string freq = hintFreqCombo->currentData().toString().toStdString();
    TerminalInterface::syncDisplayPreferences(freq, conciseCombatCheck->isChecked());
    Console::setAnsiColorUserEnabled(ansiColorsCheck->isChecked());

    UiLocalizationSystem::saveGlobalPreferences();
}
