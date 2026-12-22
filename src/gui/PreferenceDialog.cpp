/*
 * PreferenceDialog.cpp
 *
 * (c) 2014-2026 Sofian Audry
 * (c) 2014-2026 Alexandre Quessy
 * (c) 2016-2018 Dame Diongue
 * (c) 2017 edu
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

#include "PreferenceDialog.h"
#include "WheelNavigation.h"
#include "ProjectRecovery.h"
#include "CanvasWindow.h"

#include <cmath>

#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QPushButton>
#include <QTimer>
#include <QUrl>

namespace mmp {

PreferenceDialog::PreferenceDialog(QWidget* parent) :
    QDialog(parent)
{
  // configure size
  resize(PREFERENCES_WINDOW_WIDTH, PREFERENCES_WINDOW_HEIGHT);
  setMinimumSize(PREFERENCES_WINDOW_WIDTH, PREFERENCES_WINDOW_HEIGHT);

  // Create different pages
  createInterfacePage();
  createMappingPage();
  createOutputPage();
  createControlsPage();
  createAdvancedPage();

  // | Cancel || OK |
  _buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok
                                    | QDialogButtonBox::Cancel);

  // Preferences list
  createPreferencesList();

  // Rearrange position
  QGridLayout *mainLayout = new QGridLayout;
  mainLayout->setColumnStretch(0, 1);
  mainLayout->setColumnStretch(1, 3);
  mainLayout->addWidget(_listWidget, 0, 0);
  mainLayout->addWidget(_stackedLayout->parentWidget(), 0, 1);
  mainLayout->addWidget(_buttonBox, 1, 0, 1, 2);
  setLayout(mainLayout);

  connect(_buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
  connect(_buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);

  setWindowTitle(tr("Preferences"));
  _listWidget->setCurrentRow(0);
}

PreferenceDialog::~PreferenceDialog()
{

}

void PreferenceDialog::showDialog()
{
  exec();
}

void PreferenceDialog::closeEvent(QCloseEvent *event)
{
  emit closed();
  event->accept();
}

void PreferenceDialog::accept()
{
  // Save settings
  applySettings();
  // send signal for changes
  emit settingSaved();
  QDialog::accept();
}

void PreferenceDialog::reject()
{
  close();
}

int PreferenceDialog::exec()
{
  // Make sure settings is loaded
  if (!loadSettings())
    return QDialog::Rejected;

  return QDialog::exec();
}

bool PreferenceDialog::loadSettings()
{
  QSettings settings;
  // Listening port
  _listenPortNumber->setValue(settings.value("oscListeningPort", MM::DEFAULT_OSC_PORT).toInt());
  // Sticky vertices enabled
  _stickyVerticesBox->setChecked(settings.value("stickyVertices", MM::STICKY_VERTICES).toBool());
  // Sticky vertices radius
  _stickyRadiusBox->setCurrentText(settings.value("vertexStickRadius", MM::VERTEX_STICK_RADIUS).toString());
  // Show screen resolution on output
  _showResolutionBox->setChecked(settings.value("showResolution", MM::SHOW_OUTPUT_RESOLUTION).toBool());
  // Output resolution of new projects, and of the current one
  _resolutionEditor->setScreenResolution(MainWindow::window()->outputScreenResolution());
  if (settings.value("outputResolutionFollowsScreen", false).toBool())
    _resolutionEditor->setFollowsScreen();
  else
    _resolutionEditor->setResolution(MainWindow::window()->defaultOutputResolution());
  _updateCurrentProjectResolution();
  // Show control on mouse hover
  _showControlOnOverBox->setChecked(settings.value("showControlOnMouseOver", MM::SHOW_OUTPUT_ON_MOUSE_HOVER).toBool());
  const int edgeSmoothing = _edgeSmoothingBox->findData(settings.value("outputEdgeSmoothing", MM::DEFAULT_EDGE_SMOOTHING));
  _edgeSmoothingBox->setCurrentIndex(edgeSmoothing >= 0 ? edgeSmoothing : 0);
  // Set preferred test signal pattern
  _radioGroup.at(settings.value("signalTestCard", MM::DEFAULT_TEST_CARD).toInt())->setChecked(true);
  // Set toolbar icon size
  _toolbarIconSizeBox->setCurrentIndex(_toolbarIconSizeBox->findData(
                                         settings.value("toolbarIconSize", MM::TOOLBAR_ICON_SIZE)));
  // Set language
  _wheelDeviceBox->setCurrentIndex(qMax(0, _wheelDeviceBox->findData(
      settings.value(WheelNavigation::DEVICE_SETTING, int(WheelNavigation::Device::Automatic)).toInt())));

  _languageBox->setCurrentIndex(_languageBox->findData(settings.value("language", MM::DEFAULT_LANGUAGE)));
  // Show the welcome dialog at startup (same key WelcomeDialog reads/writes).
  _showWelcomeBox->setChecked(settings.value("showWelcomeOnStartup", true).toBool());

  // Allow OSC message with same media source
  _oscSameMediaSourceBox->setChecked(settings.value("oscSameMediaSource", MM::OSC_SAME_MEDIA_SOURCE).toBool());
  // Accept OSC from the network (off by default: OSC is unauthenticated)
  _oscAcceptNetworkBox->setChecked(settings.value("oscAcceptNetwork", false).toBool());
  // Allow the OSC quit command (off by default)
  _oscAllowQuitBox->setChecked(settings.value("oscAllowQuit", false).toBool());
  // MIDI ports ignored, and what the devices send now.
  if (MidiInterface* midi = MainWindow::window()->midiInterface())
  {
    _midiIgnoredPorts = midi->ignoredPorts();
    connect(midi, &MidiInterface::portsChanged, this, &PreferenceDialog::_showMidiPorts, Qt::UniqueConnection);
    connect(midi, &MidiInterface::messageReceived, this, &PreferenceDialog::_midiMessageReceived, Qt::UniqueConnection);
  }
  _showMidiPorts();
  _showLastMidiMessage();
#ifdef HAVE_GAMEPAD
  // The game controllers connected, and what they send now.
  if (GamepadInterface* gamepads = MainWindow::window()->gamepadInterface())
  {
    connect(gamepads, &GamepadInterface::controllersChanged, this, &PreferenceDialog::_showGamepads, Qt::UniqueConnection);
    connect(gamepads, &GamepadInterface::eventReceived, this, &PreferenceDialog::_gamepadEventReceived, Qt::UniqueConnection);
  }
  _showGamepads();
  _showLastGamepadEvent();
#endif
#ifdef HAVE_MCP
  // MCP port
  _mcpPortNumber->setValue(settings.value("mcpListeningPort", MM::DEFAULT_MCP_PORT).toInt());
#endif
  // Play in loop
  _playInLoopBox->setChecked(settings.value("playInLoop", MM::PLAY_IN_LOOP).toBool());
  // Frame rate
  selectFrameRate(settings.value("framesPerSecond", MM::DEFAULT_FRAMES_PER_SECOND).toDouble());

  // Backup copies
  _recoveryEnabledBox->setChecked(settings.value(ProjectRecovery::ENABLED_KEY, ProjectRecovery::DEFAULT_ENABLED).toBool());
  _recoveryMinutesBox->setValue(settings.value(ProjectRecovery::MAX_MINUTES_KEY, ProjectRecovery::DEFAULT_MAX_MINUTES).toInt());
  _recoveryChangesBox->setValue(settings.value(ProjectRecovery::MAX_CHANGES_KEY, RecoverySchedule::DEFAULT_MAX_CHANGES).toInt());
  _maxCopiesBox->setValue(settings.value(ProjectRecovery::MAX_COPIES_KEY, RecoveryRetention::DEFAULT_MAX_COPIES).toInt());
  _cleanupBox->setChecked(settings.value(ProjectRecovery::CLEANUP_ENABLED_KEY, ProjectRecovery::DEFAULT_CLEANUP_ENABLED).toBool());
  _cleanupDaysBox->setValue(settings.value(ProjectRecovery::CLEANUP_DAYS_KEY, ProjectRecovery::DEFAULT_CLEANUP_DAYS).toInt());

  return true;
}

void PreferenceDialog::_updateCurrentProjectResolution()
{
  const QSize resolution = MainWindow::window()->getMappingManager().getOutputResolution();
  _currentProjectResolutionLabel->setText(tr("Current project: %1 × %2")
                                          .arg(resolution.width()).arg(resolution.height()));
}

void PreferenceDialog::applySettings()
{
  QSettings settings;
  MainWindow *mainWindow = MainWindow::window();
  // OSC network exposure. Set before setOscPort(), which rebinds the receiver.
  settings.setValue("oscAcceptNetwork", _oscAcceptNetworkBox->isChecked());
  mainWindow->setOscAcceptNetwork(_oscAcceptNetworkBox->isChecked());
  // Whether OSC may quit the application.
  settings.setValue("oscAllowQuit", _oscAllowQuitBox->isChecked());
  mainWindow->setOscAllowQuit(_oscAllowQuitBox->isChecked());
  // Listen port
  settings.setValue("oscListeningPort", _listenPortNumber->value());
  mainWindow->setOscPort(settings.value("oscListeningPort").toInt());
  // Sticky vertices enabled
  settings.setValue("stickyVertices", _stickyVerticesBox->isChecked());
  // Sticky vertices radius
  settings.setValue("vertexStickRadius", _stickyRadiusBox->currentText());
  // Show screen resolution on output
  settings.setValue("showResolution", _showResolutionBox->isChecked());
  // Output resolution of new projects (the current project keeps its own).
  settings.setValue("outputResolutionFollowsScreen", _resolutionEditor->followsScreen());
  if (!_resolutionEditor->followsScreen())
    settings.setValue("outputResolution", _resolutionEditor->resolution());
  // Show control on mouse hover
  settings.setValue("showControlOnMouseOver", _showControlOnOverBox->isChecked());
  // Smoothing of the edges of the shapes on the output
  settings.setValue("outputEdgeSmoothing", _edgeSmoothingBox->currentData());
  if (mainWindow->getOutputWindow())
    mainWindow->getOutputWindow()->getCanvas()->applyEdgeSmoothing();
  settings.setValue("showWelcomeOnStartup", _showWelcomeBox->isChecked());
  // Set preferred test signal pattern
  for (QRadioButton *radio: _radioGroup) {
    if (radio->isChecked()) {
      settings.setValue("signalTestCard", _radioGroup.indexOf(radio));
      break;
    }
  }
  // Set toolbar icon size
  settings.setValue("toolbarIconSize", _toolbarIconSizeBox->currentData());
  // Set language
  settings.setValue("language", _languageBox->currentData());

  settings.setValue(WheelNavigation::DEVICE_SETTING, _wheelDeviceBox->currentData());
  // Allow OSC message with same media source
  settings.setValue("oscSameMediaSource", _oscSameMediaSourceBox->isChecked());

  if (mainWindow->midiInterface())
    mainWindow->setIgnoredMidiPorts(_midiIgnoredPorts);
#ifdef HAVE_MCP
  // MCP port
  settings.setValue("mcpListeningPort", _mcpPortNumber->value());
  mainWindow->setMcpPort(_mcpPortNumber->value());
#endif
  // Play in loop
  settings.setValue("playInLoop", _playInLoopBox->isChecked());
  // Frame rate
  settings.setValue("framesPerSecond", selectedFrameRate());
  mainWindow->setFramesPerSecond(selectedFrameRate());
  // Backup copies, read again by the main window (see MainWindow::updateSettings()).
  settings.setValue(ProjectRecovery::ENABLED_KEY, _recoveryEnabledBox->isChecked());
  settings.setValue(ProjectRecovery::MAX_MINUTES_KEY, _recoveryMinutesBox->value());
  settings.setValue(ProjectRecovery::MAX_CHANGES_KEY, _recoveryChangesBox->value());
  settings.setValue(ProjectRecovery::MAX_COPIES_KEY, _maxCopiesBox->value());
  settings.setValue(ProjectRecovery::CLEANUP_ENABLED_KEY, _cleanupBox->isChecked());
  settings.setValue(ProjectRecovery::CLEANUP_DAYS_KEY, _cleanupDaysBox->value());
}

void PreferenceDialog::selectFrameRate(qreal fps)
{
  for (int i = 0; i < _frameRateBox->count(); i++)
  {
    if (qAbs(_frameRateBox->itemData(i).toDouble() - fps) < FRAME_RATE_TOLERANCE)
    {
      _frameRateBox->setCurrentIndex(i);
      return;
    }
  }
  _frameRateBox->setCurrentIndex(_frameRateBox->findData(CUSTOM_FRAME_RATE));
  _customFrameRateBox->setValue(fps);
}

qreal PreferenceDialog::selectedFrameRate() const
{
  const qreal fps = _frameRateBox->currentData().toDouble();
  return (fps == CUSTOM_FRAME_RATE) ? _customFrameRateBox->value() : fps;
}

void PreferenceDialog::refreshCurrentIP()
{
  for (const QHostAddress &address: QNetworkInterface::allAddresses()) {
    if (address.protocol() == QAbstractSocket::IPv4Protocol
        && address != QHostAddress(QHostAddress::LocalHost)) {
      _machineAddressLabel->setText(address.toString());
      break;
    }
  }
}

void PreferenceDialog::createInterfacePage()
{
  _interfacePage = new QWidget;

  // Create language box
  createLanguageList();

  _toolbarIconSizeBox = new QComboBox;
  _toolbarIconSizeBox->addItem(tr("Large"), 64);
  _toolbarIconSizeBox->addItem(tr("Medium"), 48);
  _toolbarIconSizeBox->addItem(tr("Small"), 32);

  QFormLayout *languageForm = new QFormLayout;
  languageForm->setFieldGrowthPolicy(QFormLayout::FieldsStayAtSizeHint);
  languageForm->addRow(tr("Language (requires restart)"), _languageBox);

  QFormLayout *toolbarIconSizeForm = new QFormLayout;
  toolbarIconSizeForm->setFieldGrowthPolicy(QFormLayout::FieldsStayAtSizeHint);
  toolbarIconSizeForm->addRow(tr("Toolbar icon size (requires restart)"), _toolbarIconSizeBox);

  _wheelDeviceBox = new QComboBox;
  _wheelDeviceBox->addItem(tr("Automatic"), int(WheelNavigation::Device::Automatic));
  _wheelDeviceBox->addItem(tr("Mouse: the wheel zooms"), int(WheelNavigation::Device::Mouse));
  _wheelDeviceBox->addItem(tr("Touchpad: two fingers move the view"), int(WheelNavigation::Device::Touchpad));

  QFormLayout *wheelDeviceForm = new QFormLayout;
  wheelDeviceForm->setFieldGrowthPolicy(QFormLayout::FieldsStayAtSizeHint);
  wheelDeviceForm->addRow(tr("Wheel in the editors"), _wheelDeviceBox);

  _showWelcomeBox = new QCheckBox(tr("Show the welcome dialog at startup"));

  QVBoxLayout *interfaceLayout = new QVBoxLayout;
  interfaceLayout->addLayout(languageForm);
  interfaceLayout->addLayout(toolbarIconSizeForm);
  interfaceLayout->addLayout(wheelDeviceForm);
  interfaceLayout->addWidget(_showWelcomeBox);
  interfaceLayout->addWidget(createRecoveryGroup());
  interfaceLayout->addStretch(1);

  _interfacePage->setLayout(interfaceLayout);
}

void PreferenceDialog::createMappingPage()
{
  _mappingPage = new QWidget;
  QMargins marginLeft(40, 0, 0, 0);

  // Vertex
  _stickyVerticesBox = new QCheckBox(tr("Enable Sticky vertices"));

  _stickyRadiusBox = new QComboBox;
  QStringList stickList;
  for (int i(1); i <= 10; ++i)
    stickList.append(QString::number(i * 10));
  _stickyRadiusBox->addItems(stickList);
  // Enable box only if sticky vertices is enabled
  connect(_stickyVerticesBox, &QCheckBox::toggled, _stickyRadiusBox, &QWidget::setEnabled);

  QFormLayout *stickRadiusForm = new QFormLayout;
  stickRadiusForm->setFieldGrowthPolicy(QFormLayout::FieldsStayAtSizeHint);
  stickRadiusForm->setContentsMargins(marginLeft);
  stickRadiusForm->addRow(tr("Sensitivity"), _stickyRadiusBox);

  QGroupBox *vertexGroupBox = new QGroupBox(tr("Vertices"));

  QVBoxLayout *vertexLayout = new QVBoxLayout;
  vertexLayout->addWidget(_stickyVerticesBox);
  vertexLayout->addLayout(stickRadiusForm);

  vertexGroupBox->setLayout(vertexLayout);

  // // Shape
  // QGroupBox *shapeGroupBox = new QGroupBox(tr("Shapes"));
  //
  // // Mapping
  // QGroupBox *layerGroupBox = new QGroupBox(tr("Layers"));

  QVBoxLayout *pageLayout = new QVBoxLayout;
  pageLayout->addWidget(vertexGroupBox);
  // pageLayout->addWidget(shapeGroupBox);
  // pageLayout->addWidget(layerGroupBox);

  _mappingPage->setLayout(pageLayout);
}

void PreferenceDialog::createOutputPage()
{
  _outputPage = new QWidget;

  _showControlOnOverBox = new QCheckBox(tr("Only show output controls on mouse over"));

  // The first choice is the default (see MM::DEFAULT_EDGE_SMOOTHING).
  _edgeSmoothingBox = new QComboBox;
  _edgeSmoothingBox->addItem(tr("Up to %1 × %2 (recommended)")
                             .arg(CanvasWindow::MAX_SMOOTHED_WIDTH)
                             .arg(CanvasWindow::MAX_SMOOTHED_HEIGHT), MM::SMOOTH_EDGES_UP_TO_LIMIT);
  _edgeSmoothingBox->addItem(tr("Always"), MM::SMOOTH_EDGES_ALWAYS);
  _edgeSmoothingBox->addItem(tr("Never"), MM::SMOOTH_EDGES_NEVER);
  QFormLayout *edgeSmoothingForm = new QFormLayout;
  edgeSmoothingForm->addRow(tr("Smooth the edges of shapes"), _edgeSmoothingBox);
  QLabel *edgeSmoothingHelp = new QLabel(tr("On a larger output, such as a 4K screen, smoothing can slow down "
                                            "a small computer like a Raspberry Pi, and the pixels are fine "
                                            "enough to do without. \"Never\" keeps the edges sharp, pixel by "
                                            "pixel, and the output as fast as it can be."));
  edgeSmoothingHelp->setWordWrap(true);
  // A canvas drawn in a widget always smooths its edges.
  _edgeSmoothingBox->setEnabled(CanvasWindow::isUsed());
  edgeSmoothingHelp->setEnabled(CanvasWindow::isUsed());

  QVBoxLayout *outputLayout = new QVBoxLayout;
  outputLayout->addWidget(_showControlOnOverBox);
  outputLayout->addLayout(edgeSmoothingForm);
  outputLayout->addWidget(edgeSmoothingHelp);

  QGroupBox *outputGroupBox = new QGroupBox(tr("Output Layers"));
  outputGroupBox->setLayout(outputLayout);

  // The output screen is only known once the main window is built (see loadSettings()).
  _resolutionEditor = new OutputResolutionEditor(QSize());
  QLabel *resolutionHelp = new QLabel(tr("Size of the output frame, usually the resolution of the projector. "
                                         "\"Output screen\" follows the screen chosen for the output."));
  resolutionHelp->setWordWrap(true);

  // Each project keeps its own resolution; it is changed with the project.
  _currentProjectResolutionLabel = new QLabel;
  QPushButton *changeProjectResolutionButton = new QPushButton(tr("Change..."));
  connect(changeProjectResolutionButton, &QPushButton::clicked, this, [this] {
    MainWindow::window()->showOutputResolutionDialog();
    _updateCurrentProjectResolution();
  });
  QHBoxLayout *currentProjectLayout = new QHBoxLayout;
  currentProjectLayout->addWidget(_currentProjectResolutionLabel, 1);
  currentProjectLayout->addWidget(changeProjectResolutionButton);

  QVBoxLayout *resolutionLayout = new QVBoxLayout;
  resolutionLayout->addWidget(_resolutionEditor);
  resolutionLayout->addWidget(resolutionHelp);
  resolutionLayout->addLayout(currentProjectLayout);
  QGroupBox *resolutionGroupBox = new QGroupBox(tr("Default Output Resolution for New Projects"));
  resolutionGroupBox->setLayout(resolutionLayout);


  _showResolutionBox = new QCheckBox(tr("Show resolution on output test cards"));

  _classicRadio = new QRadioButton(tr("Classic test card"));
  _palTestRadio = new QRadioButton(tr("PAL test card"));
  _ntscTestRadio = new QRadioButton(tr("NTSC test card"));

  _radioGroup.append(_classicRadio);
  _radioGroup.append(_palTestRadio);
  _radioGroup.append(_ntscTestRadio);

  _classicTestImg = new QLabel;
  _palTestImg = new QLabel;
  _ntscTestImg = new QLabel;

  _classicTestImg->setPixmap(QPixmap(":/classic-test"));
  _palTestImg->setPixmap(QPixmap(":/pal-test"));
  _ntscTestImg->setPixmap(QPixmap(":/ntsc-test"));

  QGridLayout *testLayout = new QGridLayout;
  testLayout->setContentsMargins(0, 0, 0, 0);
  testLayout->addWidget(_classicTestImg, 0, 0);
  testLayout->addWidget(_palTestImg, 0, 1);
  testLayout->addWidget(_ntscTestImg, 0, 2);
  testLayout->addWidget(_classicRadio, 1, 0);
  testLayout->addWidget(_palTestRadio, 1, 1);
  testLayout->addWidget(_ntscTestRadio, 1, 2);

  QVBoxLayout *testCardLayout = new QVBoxLayout;
  testCardLayout->addWidget(_showResolutionBox);
  testCardLayout->addSpacing(30);
  testCardLayout->addLayout(testLayout);
  testCardLayout->addStretch();

  QGroupBox *testCardGroupbox = new QGroupBox(tr("Test Card"));
  testCardGroupbox->setLayout(testCardLayout);

  QVBoxLayout *outputPageLayout = new QVBoxLayout;
  outputPageLayout->addWidget(outputGroupBox);
  outputPageLayout->addWidget(resolutionGroupBox);
  outputPageLayout->addWidget(testCardGroupbox);

  _outputPage->setLayout(outputPageLayout);
}

void PreferenceDialog::createControlsPage()
{
  _controlsPage = new QTabWidget;

  // Osc Tab
  _oscWidget = new QWidget;

  QFont bold;
  bold.setWeight(QFont::Bold);
  // Set IP Address validator
  // QString octet("(?:[0-1]?[0-9]?[0-9]|2[0-4][0-9]|25[0-5])");
  // QRegularExpression rx(octet + "\\." + octet + "\\." + octet + "\\." + octet);
  // QRegularExpressionValidator *ipValidator = new QRegularExpressionValidator(rx);
  QMargins margins(40, 0, 0, 0);

  // _sendMessageBox = new QCheckBox;
  // _sendMessageBox->setFont(bold);
  // _sendMessageBox->setText(tr("Send OSC messages"));
  // _sendMessageBox->setEnabled(false); // Disable until supported
  //
  // _sendAddressEdit = new QLineEdit;
  // _sendAddressEdit->setValidator(ipValidator);
  // _sendAddressEdit->setEnabled(false); // Disable until supported
  //
  // _sendPortNumber = new QSpinBox;
  // _sendPortNumber->setRange(1024, 65534);
  // _sendPortNumber->setFixedWidth(120);
  // _sendPortNumber->setEnabled(false); // Disable until supported
  //
  // QFormLayout *sendMessageForm = new QFormLayout;
  // sendMessageForm->setFieldGrowthPolicy(QFormLayout::FieldsStayAtSizeHint);
  // sendMessageForm->setContentsMargins(margins);
  // sendMessageForm->addRow(tr("to machine"), _sendAddressEdit);
  // sendMessageForm->addRow(tr("at port"), _sendPortNumber);

  _listenMessageBox = new QCheckBox;
  _listenMessageBox->setFont(bold);
  _listenMessageBox->setText(tr("Listen to OSC messages"));
  _listenMessageBox->setChecked(true); // TODO: Give the choice to the user

  _listenPortNumber = new QSpinBox;
  _listenPortNumber->setRange(1024, 65534);
  _listenPortNumber->setFixedWidth(120);

  _oscSameMediaSourceBox = new QCheckBox(tr("Allow message with existing media source"));
  _oscSameMediaSourceBox->setChecked(false);
  _oscSameMediaSourceBox->setToolTip(tr(
      "When off (the default), an OSC message that sets a source's media to the "
      "file it already uses is ignored, so repeated messages don't reload — and "
      "restart — the same video. Turn it on to reload the media anyway, for "
      "example to restart a clip from the beginning over OSC."));

  _oscAcceptNetworkBox = new QCheckBox(tr("Accept OSC from the network (less secure)"));
  _oscAcceptNetworkBox->setChecked(false);
  _oscAcceptNetworkBox->setToolTip(tr("When off, OSC is only reachable from this computer (127.0.0.1). "
                                      "Enable only on a trusted show network — OSC has no authentication."));

  _oscAllowQuitBox = new QCheckBox(tr("Allow OSC to quit the application"));
  _oscAllowQuitBox->setChecked(false);
  _oscAllowQuitBox->setToolTip(tr("When off, the /mapmap/quit OSC command is ignored so a remote "
                                  "sender cannot close the application during a show."));

  QFormLayout *listenPortForm = new QFormLayout;
  listenPortForm->setContentsMargins(margins);
  listenPortForm->addRow(tr("on port"), _listenPortNumber);

  _machineAddressLabel = new QLabel;
  _ipRefreshButton = new QPushButton(tr("Refresh"));
  connect(_ipRefreshButton, &QAbstractButton::clicked, this, &PreferenceDialog::refreshCurrentIP);

  QHBoxLayout *listenAddressLayout = new QHBoxLayout;
  listenAddressLayout->addWidget(_machineAddressLabel);
  listenAddressLayout->addWidget(_ipRefreshButton);

  QFormLayout *listenAddressForm = new QFormLayout;
  listenAddressForm->setFieldGrowthPolicy(QFormLayout::FieldsStayAtSizeHint);
  listenAddressForm->setFormAlignment(Qt::AlignCenter);
  listenAddressForm->addRow(tr("Local IP"), listenAddressLayout);

  QVBoxLayout *oscLayout = new QVBoxLayout;
  // oscLayout->addWidget(_sendMessageBox, 1);
  // oscLayout->addLayout(sendMessageForm, 4);
  oscLayout->addWidget(_listenMessageBox, 1);
  oscLayout->addLayout(listenPortForm, 1);
  oscLayout->addWidget(_oscSameMediaSourceBox, 1);
  oscLayout->addWidget(_oscAcceptNetworkBox, 1);
  oscLayout->addWidget(_oscAllowQuitBox, 1);
  oscLayout->addLayout(listenAddressForm, 3);

  _oscWidget->setLayout(oscLayout);

  _controlsPage->addTab(_oscWidget, tr("OSC Setup"));

  createMidiTab();
  createGamepadTab();

#ifdef HAVE_MCP
  // MCP Tab
  _mcpWidget = new QWidget;

  _mcpPortNumber = new QSpinBox;
  _mcpPortNumber->setRange(0, 65534);
  _mcpPortNumber->setFixedWidth(120);
  _mcpPortNumber->setSpecialValueText(tr("Disabled"));

  QFormLayout *mcpPortForm = new QFormLayout;
  mcpPortForm->setFieldGrowthPolicy(QFormLayout::FieldsStayAtSizeHint);
  mcpPortForm->addRow(tr("MCP port (0 to disable)"), _mcpPortNumber);

  QVBoxLayout *mcpLayout = new QVBoxLayout;
  mcpLayout->addLayout(mcpPortForm);
  mcpLayout->addStretch();

  _mcpWidget->setLayout(mcpLayout);

  _controlsPage->addTab(_mcpWidget, tr("MCP Setup"));
#endif

  refreshCurrentIP();
}

void PreferenceDialog::createMidiTab()
{
  _midiWidget = new QWidget;

  QLabel* intro = new QLabel(tr("MapMap listens to every MIDI device connected to this computer. "
                                "Untick a device to ignore it."));
  intro->setWordWrap(true);

  _midiPortList = new QListWidget;
  connect(_midiPortList, &QListWidget::itemChanged, this, [this](QListWidgetItem* item) {
    const QString port = item->data(Qt::UserRole).toString();
    _midiIgnoredPorts.removeAll(port);
    if (item->checkState() != Qt::Checked)
      _midiIgnoredPorts.append(port);
  });

  _midiLastMessageLabel = new QLabel;
  _midiLastMessageLabel->setWordWrap(true);
  _midiLastMessageLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);

  _midiMessageTimer = new QTimer(this);
  _midiMessageTimer->setSingleShot(true);
  _midiMessageTimer->setInterval(MIDI_MESSAGE_REFRESH_MS);
  connect(_midiMessageTimer, &QTimer::timeout, this, &PreferenceDialog::_showLastMidiMessage);

  QVBoxLayout* midiLayout = new QVBoxLayout;
  midiLayout->addWidget(intro);
  midiLayout->addWidget(new QLabel(tr("Devices:")));
  midiLayout->addWidget(_midiPortList, 1);
  midiLayout->addWidget(_midiLastMessageLabel);
  _midiWidget->setLayout(midiLayout);

  _controlsPage->addTab(_midiWidget, tr("MIDI"));
}

void PreferenceDialog::_showMidiPorts()
{
  MidiInterface* midi = MainWindow::window() ? MainWindow::window()->midiInterface() : nullptr;
  const QSignalBlocker blocker(_midiPortList);
  _midiPortList->clear();
  if (!midi || !midi->isAvailable())
  {
    QListWidgetItem* item = new QListWidgetItem(tr("MIDI is not available on this computer."), _midiPortList);
    item->setFlags(Qt::NoItemFlags);
    return;
  }

  // The ports connected, then those ignored that are not connected now.
  QStringList ports = midi->ports();
  for (const QString& port : _midiIgnoredPorts)
  {
    if (!ports.contains(port))
      ports.append(port);
  }
  if (ports.isEmpty())
  {
    QListWidgetItem* item = new QListWidgetItem(tr("No MIDI device found. Connect one: it appears here."), _midiPortList);
    item->setFlags(Qt::NoItemFlags);
    return;
  }
  for (const QString& port : ports)
  {
    const bool connected = midi->ports().contains(port);
    QListWidgetItem* item = new QListWidgetItem(connected ? port : tr("%1 (not connected)").arg(port), _midiPortList);
    item->setData(Qt::UserRole, port);
    item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
    item->setCheckState(_midiIgnoredPorts.contains(port) ? Qt::Unchecked : Qt::Checked);
  }
}

void PreferenceDialog::_midiMessageReceived()
{
  if (!_midiMessageTimer->isActive())
    _midiMessageTimer->start();
}

void PreferenceDialog::_showLastMidiMessage()
{
  MidiInterface* midi = MainWindow::window() ? MainWindow::window()->midiInterface() : nullptr;
  if (!midi || !midi->isAvailable())
    _midiLastMessageLabel->clear();
  else if (!midi->hasLastMessage())
    _midiLastMessageLabel->setText(tr("Last message received: none yet. Turn a knob or press a pad to see it here."));
  else
    _midiLastMessageLabel->setText(tr("Last message received: %1, from %2")
                                   .arg(midi->lastMessage().text(), midi->lastPort()));
}

void PreferenceDialog::createGamepadTab()
{
  _gamepadWidget = new QWidget;
  QVBoxLayout* gamepadLayout = new QVBoxLayout;

#ifdef HAVE_GAMEPAD
  QLabel* intro = new QLabel(tr("MapMap listens to every game controller connected to this computer, "
                                "by cable or wireless."));
  intro->setWordWrap(true);

  _gamepadList = new QListWidget;

  _gamepadLastEventLabel = new QLabel;
  _gamepadLastEventLabel->setWordWrap(true);
  _gamepadLastEventLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);

  _gamepadEventTimer = new QTimer(this);
  _gamepadEventTimer->setSingleShot(true);
  _gamepadEventTimer->setInterval(GAMEPAD_EVENT_REFRESH_MS);
  connect(_gamepadEventTimer, &QTimer::timeout, this, &PreferenceDialog::_showLastGamepadEvent);

  // The file that describes the controllers MapMap does not know.
  QLabel* mappingsLabel = new QLabel(tr("A controller that is not recognized can be described, in the format "
                                        "of SDL, one line per controller, in this file:"));
  mappingsLabel->setWordWrap(true);
  QLabel* mappingsPathLabel = new QLabel(QDir::toNativeSeparators(GamepadInterface::mappingsFilePath()));
  mappingsPathLabel->setWordWrap(true);
  mappingsPathLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
  QPushButton* openFolderButton = new QPushButton(tr("Open Folder"));
  connect(openFolderButton, &QPushButton::clicked, this, &PreferenceDialog::_openGamepadMappingsFolder);
  QHBoxLayout* mappingsPathLayout = new QHBoxLayout;
  mappingsPathLayout->addWidget(mappingsPathLabel, 1);
  mappingsPathLayout->addWidget(openFolderButton);

  gamepadLayout->addWidget(intro);
  gamepadLayout->addWidget(new QLabel(tr("Controllers:")));
  gamepadLayout->addWidget(_gamepadList, 1);
  gamepadLayout->addWidget(_gamepadLastEventLabel);
  gamepadLayout->addWidget(mappingsLabel);
  gamepadLayout->addLayout(mappingsPathLayout);
#else
  QLabel* unavailable = new QLabel(tr("This version of MapMap was built without game controllers."));
  unavailable->setWordWrap(true);
  gamepadLayout->addWidget(unavailable);
  gamepadLayout->addStretch();
#endif

  _gamepadWidget->setLayout(gamepadLayout);
  _controlsPage->addTab(_gamepadWidget, tr("Game controllers"));
}

void PreferenceDialog::_showGamepads()
{
#ifdef HAVE_GAMEPAD
  GamepadInterface* gamepads = MainWindow::window() ? MainWindow::window()->gamepadInterface() : nullptr;
  _gamepadList->clear();
  if (!gamepads || !gamepads->isAvailable())
  {
    QListWidgetItem* item = new QListWidgetItem(tr("Game controllers are not available on this computer."), _gamepadList);
    item->setFlags(Qt::NoItemFlags);
    return;
  }
  const QStringList controllers = gamepads->controllers();
  if (controllers.isEmpty())
  {
    QListWidgetItem* item = new QListWidgetItem(tr("No game controller found. Connect one or turn it on: it appears here."), _gamepadList);
    item->setFlags(Qt::NoItemFlags);
    return;
  }
  for (const QString& controller : controllers)
  {
    QListWidgetItem* item = new QListWidgetItem(controller, _gamepadList);
    item->setFlags(Qt::ItemIsEnabled);
  }
#endif
}

void PreferenceDialog::_gamepadEventReceived(const QString& controller, const GamepadEvent& event)
{
  // A stick at rest still sends small moves: they are not worth showing.
  if (event.kind == GamepadEvent::Axis && std::fabs(event.value) <= GAMEPAD_DEAD_ZONE)
    return;
  _gamepadLastController = controller;
  _gamepadLastEvent = event;
  if (_gamepadEventTimer && !_gamepadEventTimer->isActive())
    _gamepadEventTimer->start();
}

void PreferenceDialog::_showLastGamepadEvent()
{
  if (!_gamepadLastEventLabel)
    return;
  if (_gamepadLastController.isEmpty())
    _gamepadLastEventLabel->setText(tr("Last button received: none yet. Press a button or push a stick to see it here."));
  else
    _gamepadLastEventLabel->setText(tr("Last button received: %1, from %2")
                                    .arg(_gamepadLastEvent.text(), _gamepadLastController));
}

void PreferenceDialog::_openGamepadMappingsFolder()
{
#ifdef HAVE_GAMEPAD
  const QString folder = QFileInfo(GamepadInterface::mappingsFilePath()).absolutePath();
  if (!QDir().mkpath(folder))
  {
    qWarning() << "Cannot create the folder" << folder;
    return;
  }
  QDesktopServices::openUrl(QUrl::fromLocalFile(folder));
#endif
}

void PreferenceDialog::createAdvancedPage()
{
  _advancedPage = new QTabWidget;

  // Playback tab
  _playbackWidget = new QWidget;

  // Play in loop
  _playInLoopBox = new QCheckBox(tr("Play in loop (requires restart)"));
  _playInLoopBox->setChecked(true); // Loop by default

  // Frame rate: standard rates, or a custom one (issue #249).
  _frameRateBox = new QComboBox;
  const QList<qreal> standardFrameRates = { 23.976, 24, 25, 29.97, 30, 50, 59.94, 60 };
  for (qreal fps : standardFrameRates)
    _frameRateBox->addItem(QString::number(fps), fps);
  _frameRateBox->addItem(tr("Custom..."), CUSTOM_FRAME_RATE);

  _customFrameRateBox = new QDoubleSpinBox;
  _customFrameRateBox->setRange(MM::MIN_FRAMES_PER_SECOND, MM::MAX_FRAMES_PER_SECOND);
  _customFrameRateBox->setDecimals(FRAME_RATE_DECIMALS);
  _customFrameRateBox->setValue(MM::DEFAULT_FRAMES_PER_SECOND);
  _customFrameRateBox->setEnabled(false);

  // The number box is only used for "Custom...".
  connect(_frameRateBox, &QComboBox::currentIndexChanged, this, [this] {
    const bool custom = (_frameRateBox->currentData().toDouble() == CUSTOM_FRAME_RATE);
    _customFrameRateBox->setEnabled(custom);
    if (!custom)
      _customFrameRateBox->setValue(_frameRateBox->currentData().toDouble());
  });

  QHBoxLayout *frameRateFields = new QHBoxLayout;
  frameRateFields->addWidget(_frameRateBox);
  frameRateFields->addWidget(_customFrameRateBox);
  frameRateFields->addStretch();

  QFormLayout *frameRateForm = new QFormLayout;
  frameRateForm->addRow(tr("Frame rate (frames per second)"), frameRateFields);

  QVBoxLayout *playbackLayout = new QVBoxLayout;
  playbackLayout->addLayout(frameRateForm);
  playbackLayout->addWidget(_playInLoopBox, 1, Qt::AlignTop);

  _playbackWidget->setLayout(playbackLayout);

  _advancedPage->addTab(_playbackWidget, tr("Playback"));
}

QGroupBox* PreferenceDialog::createRecoveryGroup()
{
  _recoveryEnabledBox = new QCheckBox(tr("Make backup copies of the projects"));
  _recoveryEnabledBox->setToolTip(tr("MapMap copies the project while you work, in a hidden folder of its own. "
                                     "If it stops before you save, it offers to open the latest copy."));

  _recoveryMinutesBox = new QSpinBox;
  _recoveryMinutesBox->setRange(ProjectRecovery::MIN_MAX_MINUTES, ProjectRecovery::MAX_MAX_MINUTES);
  _recoveryMinutesBox->setSuffix(tr(" min"));
  _recoveryMinutesBox->setToolTip(tr("Only when the project has changed."));
  _recoveryChangesBox = new QSpinBox;
  _recoveryChangesBox->setRange(ProjectRecovery::MIN_MAX_CHANGES, ProjectRecovery::MAX_MAX_CHANGES);

  // Past it, the oldest copy is deleted.
  _maxCopiesBox = new QSpinBox;
  _maxCopiesBox->setRange(ProjectRecovery::MIN_MAX_COPIES, ProjectRecovery::MAX_MAX_COPIES);
  _maxCopiesBox->setToolTip(tr("Past this number, the oldest copy of the project is deleted."));

  // One form, so that the numbers line up; they only matter when copies are made.
  QWidget* numbers = new QWidget;
  QFormLayout* form = new QFormLayout(numbers);
  form->setContentsMargins(0, 0, 0, 0);
  form->setFieldGrowthPolicy(QFormLayout::FieldsStayAtSizeHint);
  form->addRow(tr("At least once every"), _recoveryMinutesBox);
  form->addRow(tr("or after this many changes"), _recoveryChangesBox);
  form->addRow(tr("Copies kept for each project"), _maxCopiesBox);
  numbers->setEnabled(_recoveryEnabledBox->isChecked());
  connect(_recoveryEnabledBox, &QCheckBox::toggled, numbers, &QWidget::setEnabled);

  // The copies of the projects left aside, deleted at launch.
  _cleanupBox = new QCheckBox(tr("Delete the copies of projects unchanged for"));
  _cleanupDaysBox = new QSpinBox;
  _cleanupDaysBox->setRange(ProjectRecovery::MIN_CLEANUP_DAYS, ProjectRecovery::MAX_CLEANUP_DAYS);
  _cleanupDaysBox->setSuffix(tr(" days"));
  _cleanupBox->setToolTip(tr("Checked each time MapMap starts."));
  _cleanupDaysBox->setEnabled(_cleanupBox->isChecked());
  connect(_cleanupBox, &QCheckBox::toggled, _cleanupDaysBox, &QWidget::setEnabled);
  QHBoxLayout* cleanupRow = new QHBoxLayout;
  cleanupRow->addWidget(_cleanupBox);
  cleanupRow->addWidget(_cleanupDaysBox);
  cleanupRow->addStretch(1);

  QPushButton* deleteAllButton = new QPushButton(tr("Delete All Copies Now"));
  deleteAllButton->setToolTip(tr("Delete the backup copies of every project. The project files are kept."));
  connect(deleteAllButton, &QPushButton::clicked, this, &PreferenceDialog::_deleteAllRecoveryCopies);
  QPushButton* openFolderButton = new QPushButton(tr("Open the Folder of the Copies"));
  connect(openFolderButton, &QPushButton::clicked, this, &PreferenceDialog::_openRecoveryFolder);
  QHBoxLayout* buttonRow = new QHBoxLayout;
  buttonRow->addWidget(deleteAllButton);
  buttonRow->addWidget(openFolderButton);
  buttonRow->addStretch(1);

  QVBoxLayout* layout = new QVBoxLayout;
  layout->addWidget(_recoveryEnabledBox);
  layout->addWidget(numbers);
  layout->addLayout(cleanupRow);
  layout->addLayout(buttonRow);

  QGroupBox* group = new QGroupBox(tr("Backup copies"));
  group->setLayout(layout);
  return group;
}

void PreferenceDialog::_deleteAllRecoveryCopies()
{
  QMessageBox question(QMessageBox::Warning, tr("Delete all the backup copies?"),
                       tr("The backup copies of every project will be deleted, those of the open project too. "
                          "The project files are kept."), QMessageBox::NoButton, this);
  QPushButton* deleteButton = question.addButton(tr("Delete All Copies"), QMessageBox::DestructiveRole);
  question.addButton(QMessageBox::Cancel);
  question.setDefaultButton(QMessageBox::Cancel);
  question.exec();
  if (question.clickedButton() != deleteButton)
    return;
  MainWindow* mainWindow = MainWindow::window();
  const int removed = mainWindow->projectRecovery()->deleteAllCopies();
  mainWindow->statusBar()->showMessage(tr("Backup copies of %n project(s) deleted", "", removed),
                                       RECOVERY_MESSAGE_MS);
}

void PreferenceDialog::_openRecoveryFolder()
{
  const QString folder = RecoveryStore::defaultRoot();
  if (!QDir().mkpath(folder))
  {
    qWarning() << "Cannot create the folder" << folder;
    return;
  }
  QDesktopServices::openUrl(QUrl::fromLocalFile(folder));
}

void PreferenceDialog::createPreferencesList()
{
  // Apparence Item
  QListWidgetItem *interfaceItem = new QListWidgetItem(QIcon(":/pref-interface"), tr("Interface"));

  // Mapping & Shape Item
  QListWidgetItem *shapeItem = new QListWidgetItem(QIcon(":/control-points"), tr("Layers"));

  // Output Item
  QListWidgetItem *outputItem = new QListWidgetItem(QIcon(":/output-window"), tr("Output"));

  // Controls Item
  QListWidgetItem *controlsItem = new QListWidgetItem(QIcon(":/pref-controls"), tr("Controls"));

  // Advanced Item
  QListWidgetItem *advancedItem = new QListWidgetItem(QIcon(":/pref-advanced"), tr("Advanced"));

  // Add items in the list
  _listWidget = new QListWidget;
  _listWidget->addItem(interfaceItem);
  _listWidget->addItem(shapeItem);
  _listWidget->addItem(outputItem);
  _listWidget->addItem(controlsItem);
  _listWidget->addItem(advancedItem);

  for (int i = 0; i < _listWidget->count(); i++) {
    QListWidgetItem *item = _listWidget->item(i);
    item->setSizeHint(QSize(item->sizeHint().width(), PreferenceDialog::LIST_ITEM_HEIGHT));
  }

  // Add pages in the stacked layout. The layout belongs to a widget of the
  // dialog: it shows its first page as soon as it gets it, and a page that has
  // no parent yet would open for an instant as a window of its own.
  _stackedLayout = new QStackedLayout(new QWidget(this));
  _stackedLayout->addWidget(_interfacePage);
  _stackedLayout->addWidget(_mappingPage);
  _stackedLayout->addWidget(_outputPage);
  _stackedLayout->addWidget(_controlsPage);
  _stackedLayout->addWidget(_advancedPage);
  // Sync list and pages
  connect(_listWidget, &QListWidget::currentRowChanged, _stackedLayout, &QStackedLayout::setCurrentIndex);
}

void PreferenceDialog::createLanguageList()
{
  _languageBox = new QComboBox;

  // The translations are inside the program (see translations/translation.qrc):
  // list the languages it supports, rather than files next to the program,
  // which a packaged MapMap does not have.
  const QStringList languages = MM::SUPPORTED_LANGUAGES.split(", ");

  // The language of the system, with its country when it matters (zh_CN).
  const QString systemLocale = QLocale::system().name();
  _languageBox->addItem("System default",
                        languages.contains(systemLocale) ? systemLocale : systemLocale.section('_', 0, 0));

  for (const QString& language : languages)
  {
    const QString name = QLocale::languageToString(QLocale(language).language());
    _languageBox->addItem(QString("%1 (%2)").arg(name, language), language);
  }
}


}
