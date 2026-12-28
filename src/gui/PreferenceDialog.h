/*
 * PreferenceDialog.h
 *
 * (c) 2014-2026 Sofian Audry
 * (c) 2014-2026 Alexandre Quessy
 * (c) 2016-2018 Dame Diongue
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef PREFERENCEDIALOG_H_
#define PREFERENCEDIALOG_H_

#include <QDialog>
#include <QNetworkInterface>

#include "GamepadEvent.h"
#include "MainWindow.h"
#include "OutputResolutionEditor.h"

namespace mmp {

class PreferenceDialog : public QDialog
{
  Q_OBJECT

public:
  PreferenceDialog(QWidget* parent = 0);

  ~PreferenceDialog();

  void showDialog();
  void saveSettings() { applySettings(); }

protected:
  void closeEvent(QCloseEvent* event);
  bool loadSettings();

signals:
  void closed();
  void settingSaved();

private slots:
  void accept();
  void reject();
  int exec();

  void applySettings();

  // Shows the output resolution of the current project.
  void _updateCurrentProjectResolution();
  void refreshCurrentIP();

  // Shows the MIDI ports seen, with a box to listen to each.
  void _showMidiPorts();
  // Shows the last MIDI message received, soon.
  void _midiMessageReceived();
  // Shows the last MIDI message received, at most ten times per second.
  void _showLastMidiMessage();

  // Shows the game controllers connected.
  void _showGamepads();
  // Shows the last button or axis of a game controller, soon; an axis at rest is not shown.
  void _gamepadEventReceived(const QString& controller, const mmp::GamepadEvent& event);
  // Shows the last button or axis of a game controller, at most ten times per second.
  void _showLastGamepadEvent();
  // Opens the folder of the file of mappings of the game controllers, creating it if needed.
  void _openGamepadMappingsFolder();

  // Deletes every backup copy, after asking.
  void _deleteAllRecoveryCopies();
  // Opens the folder of the backup copies, creating it if needed.
  void _openRecoveryFolder();

private:
  // Reset port number
  void updatePortNumber();
  // Create categories pages
  void createInterfacePage();
  void createMappingPage();
  void createOutputPage();
  void createControlsPage();
  void createMidiTab();
  void createGamepadTab();
  /// Returns the group of the backup copies, shown at the bottom of the Interface page.
  QGroupBox* createRecoveryGroup();
  void createAdvancedPage();

  // Create List
  void createPreferencesList();

  // Create pages widgets
  QWidget *_interfacePage;
  QWidget *_mappingPage;
  QWidget *_outputPage;
  QTabWidget *_controlsPage;
  QTabWidget *_advancedPage;

  // Interface widgets
  QComboBox *_languageBox;
  void createLanguageList();
  QComboBox *_toolbarIconSizeBox;
  // What the wheel does in the editors (see WheelNavigation::Device).
  QComboBox *_wheelDeviceBox;

  // Shape widgets
  // Sticky vertices
  QCheckBox *_stickyVerticesBox;
  QComboBox *_stickyRadiusBox;

  // Output widgets
  QCheckBox *_showResolutionBox;
  OutputResolutionEditor *_resolutionEditor;
  QLabel *_currentProjectResolutionLabel;
  QRadioButton *_classicRadio;
  QRadioButton *_palTestRadio;
  QRadioButton *_ntscTestRadio;
  QList<QRadioButton *> _radioGroup;
  QLabel *_classicTestImg;
  QLabel *_palTestImg;
  QLabel *_ntscTestImg;
  QCheckBox *_showControlOnOverBox;
  QComboBox *_edgeSmoothingBox;
  QCheckBox *_showWelcomeBox;

  // Controls widgets
  // OSC
  QWidget *_oscWidget;
//  QCheckBox *_sendMessageBox;
  QCheckBox *_listenMessageBox;
  QLineEdit *_sendAddressEdit;
  QSpinBox *_sendPortNumber;
  QLabel *_machineAddressLabel;
  QSpinBox *_listenPortNumber;
  QPushButton *_ipRefreshButton;
  QCheckBox *_oscSameMediaSourceBox;
  QCheckBox *_oscAcceptNetworkBox;
  QCheckBox *_oscAllowQuitBox;
  // MIDI
  QWidget *_midiWidget;
  QListWidget *_midiPortList;
  QLabel *_midiLastMessageLabel;
  // Delays the showing of the last message, so that a knob turned fast does not slow MapMap.
  QTimer *_midiMessageTimer;
  // The ports ignored, as ticked in the list; applied with OK.
  QStringList _midiIgnoredPorts;
  // Game controllers
  QWidget *_gamepadWidget;
  QListWidget *_gamepadList = nullptr;
  QLabel *_gamepadLastEventLabel = nullptr;
  // Delays the showing of the last button or axis, so that a stick pushed does not slow MapMap.
  QTimer *_gamepadEventTimer = nullptr;
  // The last button or axis to show, and its controller; empty before the first.
  QString _gamepadLastController;
  GamepadEvent _gamepadLastEvent;
#ifdef HAVE_MCP
  // MCP
  QWidget *_mcpWidget;
  QSpinBox *_mcpPortNumber;
#endif

  // Advanced widgets
  // Playback
  QWidget *_playbackWidget;
  QCheckBox *_playInLoopBox;
  QComboBox *_frameRateBox;
  QDoubleSpinBox *_customFrameRateBox;

  // Backup copies
  QCheckBox *_recoveryEnabledBox;
  QSpinBox *_recoveryMinutesBox;
  QSpinBox *_recoveryChangesBox;
  QSpinBox *_maxCopiesBox;
  QCheckBox *_cleanupBox;
  QSpinBox *_cleanupDaysBox;

  /// Selects fps in the frame rate list, or "Custom..." with fps in the number box.
  void selectFrameRate(qreal fps);
  /// Returns the frame rate chosen in the list, or in the number box for "Custom...".
  qreal selectedFrameRate() const;


  // Common widgets
  QListWidget *_listWidget;
  QStackedLayout *_stackedLayout;
  QDialogButtonBox* _buttonBox;

  // Constantes
  static const int PREFERENCES_WINDOW_WIDTH = 720;
  /// How long the status bar says how many backup copies were deleted, in milliseconds.
  static const int RECOVERY_MESSAGE_MS = 5000;
  static const int PREFERENCES_WINDOW_HEIGHT = 540;
  static const int LIST_ITEM_HEIGHT = 36;
  // Delay between two showings of the last MIDI message, in milliseconds.
  static const int MIDI_MESSAGE_REFRESH_MS = 100;
  // Delay between two showings of the last button or axis of a game controller, in milliseconds.
  static const int GAMEPAD_EVENT_REFRESH_MS = 100;
  // Item data of the "Custom..." frame rate entry.
  static constexpr qreal CUSTOM_FRAME_RATE = -1;
  // Two frame rates closer than this are the same list entry.
  static constexpr qreal FRAME_RATE_TOLERANCE = 0.001;
  static const int FRAME_RATE_DECIMALS = 3;
};

}

#endif /* PREFERENCESDIALOG_H_ */
