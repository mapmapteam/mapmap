/*
 * MainWindow.cpp
 *
 * (c) 2013-2026 Sofian Audry
 * (c) 2013-2026 Alexandre Quessy
 * (c) 2014-2020 Dame Diongue
 * (c) 2014-2016 Vasilis Liaskovitis
 * (c) 2017 ferhoyo
 * (c) 2018 IMRC112-4
 * (c) 2018 Jonathan Roman Bland
 * (c) 2026 Jose Alvarez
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

#include "MainWindow.h"
#include "ControlZone.h"
#include "LevelSlider.h"
#include "AutoMappingDialog.h"
#include "BottomPanel.h"
#include "ContourSimplifier.h"
#include "CuePanel.h"
#include "EffectTypes.h"
#include "FaceMatcher.h"
#include "MediaCues.h"
#include "SettingFormat.h"
#include "AddSourceActions.h"
#include "SourceTypes.h"
#include "Path.h"
#include "ShapeGeometry.h"
#ifdef HAVE_MCP
#include "McpAccess.h"
#endif

#include <algorithm>

#include "PreferenceDialog.h"
#include "OutputResolutionEditor.h"
#include "AboutDialog.h"
#include "WelcomeDialog.h"
#include "ProjectRecovery.h"
#include "RecoveryDialog.h"
#include "ShortcutWindow.h"
#include "Commands.h"
#include "ProjectWriter.h"
#include "ProjectLabels.h"
#include "ProjectReader.h"
#include "FrameCounter.h"
#ifdef Q_OS_MAC
#include "Syphon.h"
#include "SyphonServerDialog.h"
#endif
#include <sstream>
#include <string>
#include <QClipboard>
#include <QGuiApplication>
#include <QScreen>
#include <QDialogButtonBox>
#include <QDir>

namespace mmp {

MainWindow* MainWindow::_instance = nullptr;

namespace {

// Cursor shown while a source is created. Not Qt::WaitCursor: on macOS, Qt 6.11
// makes its image with a color space that it has already freed, which can crash.
// macOS itself provides this one.
const Qt::CursorShape BUSY_CURSOR = Qt::BusyCursor;

// A position from 0 to 1, such as the general volume, is said in percent.
const int PERCENT = 100;

/**
 * Application-wide event filter that tells the main window whenever the user
 * touches the mouse, the keyboard or a tablet, in any window. It never
 * consumes an event.
 */
class UserActivityFilter : public QObject
{
public:
  /// Creates the filter; it reports to (and is owned by) the given window.
  explicit UserActivityFilter(MainWindow* window) : QObject(window), _window(window) {}

protected:
  bool eventFilter(QObject* watched, QEvent* event) override
  {
    switch (event->type())
    {
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonRelease:
    case QEvent::MouseButtonDblClick:
    case QEvent::MouseMove:
    case QEvent::HoverMove:
    case QEvent::Enter:
    case QEvent::Leave:
    case QEvent::Wheel:
    case QEvent::KeyPress:
    case QEvent::KeyRelease:
    case QEvent::Shortcut:
    case QEvent::TabletPress:
    case QEvent::TabletMove:
    case QEvent::TabletRelease:
    case QEvent::TouchBegin:
    case QEvent::TouchUpdate:
    case QEvent::TouchEnd:
    case QEvent::DragEnter:
    case QEvent::DragMove:
    case QEvent::Drop:
    case QEvent::ContextMenu:
      _window->notifyActivity();
      break;
    default:
      break;
    }
    return QObject::eventFilter(watched, event);
  }

private:
  MainWindow* _window;
};

}

namespace {

/// The keys that delete the selected layer or effect: laptops may lack Delete.
QList<QKeySequence> deleteKeys()
{
  return { QKeySequence(Qt::Key_Delete), QKeySequence(Qt::Key_Backspace) };
}

/// The keys that move the selected layer or effect up: laptops may lack Page Up.
QList<QKeySequence> raiseKeys()
{
  return { QKeySequence(Qt::Key_PageUp), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Up) };
}

/// The keys that move the selected layer or effect down.
QList<QKeySequence> lowerKeys()
{
  return { QKeySequence(Qt::Key_PageDown), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Down) };
}

/// Icon of the rows of effects in the lists.
const char* const EFFECT_ICON = ":/effect";

/// Returns the path of the switch of an effect in the settings of its owner.
QString effectSwitchPath(uid effectId)
{
  return QString("%1/%2/%3").arg(ProjectLabels::EFFECT).arg(effectId).arg(ProjectLabels::EFFECT_ENABLED);
}

/// Returns whether a path in the settings of an element is the switch of one of its effects.
bool isEffectSwitchPath(const QString& path)
{
  const QStringList parts = path.split(QChar('/'));
  return parts.size() == 3 && parts.first() == QLatin1String(ProjectLabels::EFFECT)
      && parts.last() == QLatin1String(ProjectLabels::EFFECT_ENABLED);
}

} // namespace

MainWindow::MainWindow()
{
  _instance = this;

  // Before the canvases, which draw the mode of the handle.
  _handleModeChoice = new HandleModeChoice(this);

  // Create model.
#if QT_VERSION >= 0x050500
  QMessageLogger(__FILE__, __LINE__, nullptr).info() << "Video support: " <<
      (Video::hasVideoSupport() ? "yes" : "no");
#else
  QMessageLogger(__FILE__, __LINE__, 0).debug() << "Video support: " <<
      (Video::hasVideoSupport() ? "yes" : "no");
#endif

  mappingManager = new MappingManager;
  connect(mappingManager, &MappingManager::layerMoved, this, &MainWindow::showLayerMove);
  connect(mappingManager, &MappingManager::stackChanged, this, &MainWindow::showStackChange);
  connect(mappingManager, &MappingManager::performanceModeChanged, this, &MainWindow::showPerformanceMode);
  // The sound of the project, changed by the toolbar, a link, OSC or MCP.
  connect(mappingManager, &MappingManager::volumeChanged, this, [this] { showSound(); });
  connect(mappingManager, &MappingManager::mutedChanged, this, [this](bool muted) {
    showSound();
    statusBar()->showMessage(muted ? tr("All the sound is muted") : tr("The sound is back"), STATUS_MESSAGE_MS);
  });
  // The image of the project, changed the same ways; the output window follows its fade.
  connect(mappingManager, &MappingManager::outputOpacityChanged, this, [this] { showSound(); });
  connect(mappingManager, &MappingManager::levelsLinkedChanged, this, [this] { showSound(); });
  connect(mappingManager, &MappingManager::outputHiddenChanged, this, [this](bool hidden) {
    showSound();
    showOutputLevel();
    statusBar()->showMessage(hidden ? tr("The output is blacked out") : tr("The output is back"),
                             STATUS_MESSAGE_MS);
  });
  connect(mappingManager, &MappingManager::playedOpacityChanged, this, [this] { showOutputLevel(); });

  // A cue reached or placed, by a key, a pad, OSC or the inspector, is said in the status bar:
  // during a show, one sees which cue went.
  connect(&mappingManager->cues(), &MediaCues::jumped, this, [this](const QString& file, int number) {
    const Cue cue = mappingManager->cues().cue(file, number);
    statusBar()->showMessage(cue.name.isEmpty() ? tr("Cue %1").arg(number)
                                                : tr("Cue %1 — %2").arg(number).arg(cue.name),
                             STATUS_MESSAGE_MS);
  });
  connect(&mappingManager->cues(), &MediaCues::placed, this, [this](const QString& file, int number) {
    const Cue cue = mappingManager->cues().cue(file, number);
    statusBar()->showMessage(tr("%1 set at %2").arg(MediaCues::displayName(cue, number),
                                                   SettingFormat::formatTime(cue.time, CUE_TIME_DECIMALS)),
                             STATUS_MESSAGE_MS);
  });

  // Lets layers find their source when "source_id" is set (OSC, MCP).
  Layer::setSourceResolver([this](uid sourceId) {
    return mappingManager->getSourceById(sourceId);
  });

  // The Media tab of a layer says when its source is shared by other layers.
  LayerGui::setSourceUseCounter([this](const Source::ptr& source) {
    return int(mappingManager->getSourceLayers(source).size());
  });

  // Learning: the inspectors and the list of layers ask it what to outline.
  _learnMode = new LearnMode(this);
  _learnMode->makeCurrent();
  _learnMode->setLinks(&mappingManager->links());
  _learnMode->setElementFinder([this](const SettingGroup* root, LinkTarget::ElementKind* element, uid* id) {
    for (int i = 0; i < mappingManager->nLayers(); i++) {
      if (mappingManager->getLayer(i)->settings() == root) {
        *element = LinkTarget::LayerElement;
        *id = mappingManager->getLayer(i)->getId();
        return true;
      }
    }
    for (int i = 0; i < mappingManager->nSources(); i++) {
      if (mappingManager->getSource(i)->settings() == root) {
        *element = LinkTarget::SourceElement;
        *id = mappingManager->getSource(i)->getId();
        return true;
      }
    }
    return false;
  });
  connect(_learnMode, &LearnMode::changed, this, &MainWindow::showLearnMode);

  // The settings that change the shape of a layer, such as its vertices, are greyed in the
  // inspector while the layer is locked or the project in performance mode.
  Inspector::setLockReason([this](const Setting* setting) -> QString {
    if (!setting->info().isGeometry())
      return QString();
    const SettingNode* root = setting;
    while (root->parent())
      root = root->parent();
    for (int i = 0; i < mappingManager->nLayers(); i++) {
      const Layer::ptr layer = mappingManager->getLayer(i);
      if (layer->settings() != root)
        continue;
      if (mappingManager->canChangeGeometry(layer.data(), MappingManager::ChangeOrigin::Interface))
        return QString();
      return mappingManager->isPerformanceMode() ? tr("Locked in performance mode") : tr("Locked with the layer");
    }
    return QString();
  });

  // The learned keys, listened to in the whole application.
  _keyLinkFilter = new KeyLinkFilter(&mappingManager->links(), this);
  qApp->installEventFilter(_keyLinkFilter);
  connect(_keyLinkFilter, &KeyLinkFilter::linkTriggered, this, &MainWindow::applyLink);
  connect(_keyLinkFilter, &KeyLinkFilter::keyOffered, this, &MainWindow::learnKey);
  connect(_keyLinkFilter, &KeyLinkFilter::removeRequested, this, &MainWindow::removeLearnedKey);
  connect(_keyLinkFilter, &KeyLinkFilter::learningCancelled, _learnMode, &LearnMode::stop);

  // Installed after the learned keys, so that it sees the keys first while a shape is drawn.
  _freeShapeTool = new FreeShapeTool(this);
  connect(_freeShapeTool, &FreeShapeTool::activeChanged, this, &MainWindow::showFreeShapeDrawing);
  connect(_freeShapeTool, &FreeShapeTool::pointsChanged, this, &MainWindow::updateCanvases);
  connect(_freeShapeTool, &FreeShapeTool::pointsChanged, this, &MainWindow::updateUndoActions);

  // The list of the links, opened from the Window menu.
  _linksWindow = new LinksWindow(mappingManager, this);

  // Gives the "source_id" setting of layers the sources to choose from.
  Layer::setSourceLister([this]() {
    QVector<Source::ptr> sources;
    for (int i = 0; i < mappingManager->nSources(); i++)
      sources.append(mappingManager->getSource(i));
    return sources;
  });


  // Initialize internal variables.
  currentSourceId = NULL_UID;
  currentLayerId = NULL_UID;
  // TODO: not sure we need this anymore since we have NULL_UID
  _hasCurrentSource = false;
  _hasCurrentLayer = false;
  currentSelectedItem = nullptr;

  // Frames per second.
  _framesPerSecond = (-1);

  // Play state.
  _isPlaying = false;

  // Editing toggles.
  _displayControls = true;
  _displaySourceControls = true;
  _stickyVertices = true;
  _displayUndoStack = false;
  _transformInInputView = false;
  _showMenuBar = true; // Show menubar by default

  // UndoStack
  undoStack = new QUndoStack(this);

  // The backup copies: each command done, undone or redone is a change.
  _recovery = new ProjectRecovery([this] { return projectSnapshot(); }, this);
  connect(undoStack, &QUndoStack::indexChanged, _recovery, &ProjectRecovery::noteChange);
  // Going to another program: what was not copied yet is copied, in case it never comes back.
  connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
    if (state != Qt::ApplicationActive)
      _recovery->copyNow();
  });

  // Create everything.
  createLayout();
  createActions();
  createMenus();
  createLayerContextMenu();
  createSourceContextMenu();
  createToolBars();
  createStatusBar();
  updateRecentFileActions();
  updateRecentVideoActions();

  // Load settings.
  readSettings();
  updateOutputScreens();

  // Start osc.
  startOscReceiver();

  // Listen to the MIDI devices.
  _midiInterface = new MidiInterface(this);
  _midiInterface->setIgnoredPorts(settings.value("midiIgnoredPorts").toStringList());
  connect(_midiInterface, &MidiInterface::messageReceived, this, &MainWindow::handleMidiMessage);

#ifdef HAVE_GAMEPAD
  // Listen to the game controllers.
  _gamepadInterface = new GamepadInterface(this);
#endif

#ifdef HAVE_MCP
  // Start MCP server.
  startMcpServer();
#endif

  // Defaults.
  setWindowIcon(QIcon(":/mapmap-logo"));
  setCurrentFile("");
  setOutputResolution(defaultOutputResolution());

  // Allow drag n drop
  setAcceptDrops(true);

  // Create and start timer. It is re-armed after each frame towards the next
  // frame's deadline (see scheduleNextFrame()): a repeating timer would only
  // tick at a whole number of milliseconds, eg. 42 ms (23.81 fps) for 24 fps.
  videoTimer = new QTimer(this);
  videoTimer->setSingleShot(true);
  videoTimer->setTimerType(Qt::PreciseTimer);
  connect(videoTimer, &QTimer::timeout, this, &MainWindow::processFrame);
  setFramesPerSecond(QSettings().value("framesPerSecond", MM::DEFAULT_FRAMES_PER_SECOND).toDouble());

  // Create elapsed timer.
  systemTimer = new QElapsedTimer;
  systemTimer->start();

  // Redraw the canvases at every tick only while something is happening.
  notifyActivity();
  qApp->installEventFilter(new UserActivityFilter(this));

  // Start playing by default.
  play();

  // Greet the user on first launch (until they opt out from the dialog).
  if (WelcomeDialog::showOnStartup())
    QTimer::singleShot(0, this, &MainWindow::showWelcomeDialog);
}

MainWindow::~MainWindow()
{
  delete mappingManager;
  //  delete _facade;
  delete osc_timer;
  delete systemTimer;
}

void MainWindow::handleSourceItemSelectionChanged()
{
  // Set current source.
  QTreeWidgetItem* item = sourceList->currentItem();
  currentSelectedItem = item;

  // Is a source item selected?
  bool sourceItemSelected = (item ? true : false);

  if (sourceItemSelected)
  {
    // Set current source; the row of an effect stands for its source.
    uid sourceId = getItemId(*item);
    // Unselect current mapping.
    if (currentSourceId != sourceId)
      removeCurrentLayer();
    // Set current source.
    setCurrentSource(sourceId);
    // The row of an effect shows the page of the effect.
    showEffectPage(LinkTarget::SourceElement, sourceId,
                   isEffectListItem(*item) ? effectListItemId(*item) : NULL_UID);
  }
  else
    removeCurrentSource();
  updateEffectActions();

  // Enable/disable creation of mappings depending on whether a source is selected.
  addMeshAction->setEnabled(sourceItemSelected);
  addTriangleAction->setEnabled(sourceItemSelected);
  addEllipseAction->setEnabled(sourceItemSelected);
  addFreeShapeAction->setEnabled(sourceItemSelected);
  deleteSourceAction->setEnabled(sourceItemSelected);
  renameSourceAction->setEnabled(sourceItemSelected);

  // Update canvases.
  updateCanvases();
}

void MainWindow::handleLayerItemSelectionChanged(const QModelIndex &index)
{
  // The row of a group shows the page of the group; no layer is current then. The row of an
  // effect of the group shows the page of that effect, the group being current.
  LinkTarget::ElementKind owner;
  uid ownerId;
  const bool groupEffect = layerListModel->rowKind(index) == LayerTreeModel::RowKind::Child
                           && layerListModel->effectOwnerOf(index, &owner, &ownerId)
                           && owner == LinkTarget::GroupElement;
  if (layerListModel->rowKind(index) == LayerTreeModel::RowKind::Group || groupEffect)
  {
    setCurrentGroup(layerListModel->groupIdOf(index));
    if (groupEffect)
      showEffectPage(LinkTarget::GroupElement, ownerId, layerListModel->rowId(index));
    return;
  }

  // Set current source and mappings. A row under a layer stands for its layer.
  uid layerId = layerListModel->layerIdOf(index);
  Layer::ptr layer = mappingManager->getLayerById(layerId);
  if (layer.isNull())
    return;
  uid sourceId = layer->getSource()->getId();
  // Set current mapping and source
  setCurrentLayer(layerId);
  setCurrentSource(sourceId);
  // A row under a layer shows the page of its effect; the layer stays current, with its
  // handles in the editors.
  showEffectPage(LinkTarget::LayerElement, layerId,
                 layerListModel->rowKind(index) == LayerTreeModel::RowKind::Child
                 ? layerListModel->rowId(index) : NULL_UID);
  updateEffectActions();
  // A group selected before had turned them off.
  setLayerActionsEnabled(true);
  // Enable destination zoom toolbar buttons and avoid loop
  if (!destinationCanvasToolbar->buttonsAreEnable()) {
    // Enable destination toolbar
   destinationCanvasToolbar->enableZoomToolBar(true);
   // Enable source toolbar
   sourceCanvasToolbar->enableZoomToolBar(true);
   // Enable source and mapping edit action
   duplicateLayerAction->setEnabled(true);
   deleteLayerAction->setEnabled(true);
   renameLayerAction->setEnabled(true);
   layerLockedAction->setEnabled(true);
   layerHideAction->setEnabled(true);
   layerSoloAction->setEnabled(true);
   layerRotate90CWAction->setEnabled(true);
   layerRotate90CCWAction->setEnabled(true);
   layerRotate180Action->setEnabled(true);
   layerHorizontalFlipAction->setEnabled(true);
   layerVerticalFlipAction->setEnabled(true);
   layerRaiseAction->setEnabled(true);
   layerLowerAction->setEnabled(true);
   layerRaiseToTopAction->setEnabled(true);
   layerLowerToBottomAction->setEnabled(true);
   for (QAction* action : vertexActions())
     action->setEnabled(true);
   // Enable zoom action
   zoomInAction->setEnabled(true);
   zoomOutAction->setEnabled(true);
   resetZoomAction->setEnabled(true);
   fitToViewAction->setEnabled(true);
  }

  // Update canvases.
  updateCanvases();
}

void MainWindow::handleLayerItemChanged(const QModelIndex &index)
{
  // The row of a group: its eye, solo, lock, name and fold go to the group, which tells the
  // rest of the window (see groupPropertyChanged()).
  if (layerListModel->rowKind(index) == LayerTreeModel::RowKind::Group)
  {
    const Group::ptr group = mappingManager->getGroupById(layerListModel->groupIdOf(index));
    if (group.isNull())
      return;
    group->setName(index.data(Qt::EditRole).toString());
    group->setVisible(index.data(Qt::CheckStateRole).toBool());
    group->setSolo(index.data(LayerTreeModel::SoloRole).toBool());
    group->setLocked(index.data(LayerTreeModel::LockedRole).toBool());
    group->setCollapsed(index.data(LayerTreeModel::CollapsedRole).toBool());
    return;
  }

  // Only the rows of layers carry their settings.
  if (layerListModel->rowKind(index) != LayerTreeModel::RowKind::Layer)
    return;

  // Get item.
  uid layerId = layerListModel->getItemId(index);

  // Sync name.
  Layer::ptr layer = mappingManager->getLayerById(layerId);
  Q_CHECK_PTR(layer);

  // Change properties.
  layer->setName(index.data(Qt::EditRole).toString());
  layer->setVisible(index.data(Qt::CheckStateRole).toBool());
  layer->setSolo(index.data(LayerTreeModel::SoloRole).toBool());
  layer->setLocked(index.data(LayerTreeModel::LockedRole).toBool());
  bool knownBlend = false;
  const BlendMode blend = blendModeFromId(index.data(LayerTreeModel::BlendRole).toString(), &knownBlend);
  if (knownBlend)
    layer->setBlendMode(blend);

  // Update model (important to make sure icons get updated in the interface).
  layerListModel->updateModel();

  updatePlayingState();
  windowModified();
 }

namespace {

/// Indentation of a row of the list of layers under the row that holds it, in pixels: less than
/// the usual width of the style, so that the names of rows two levels deep, such as the effects
/// of a group, keep their room; enough for the arrow that folds a row.
const int LAYER_TREE_INDENTATION = 14;

}

void MainWindow::updateLayerTreeDecoration()
{
  const bool hasChildRows = layerListModel->hasChildRows();
  layerList->setRootIsDecorated(hasChildRows);
  // A row under a layer or a group is indented (see LAYER_TREE_INDENTATION).
  layerList->setIndentation(hasChildRows ? LAYER_TREE_INDENTATION : 0);
  // Rows under a layer are shown unfolded, also after the model is read again; a group is
  // folded as it was left.
  if (!hasChildRows)
    return;
  for (int row = 0; row < layerListModel->rowCount(); row++)
  {
    const QModelIndex top = layerListModel->index(row, 0);
    if (layerListModel->rowKind(top) != LayerTreeModel::RowKind::Group)
    {
      layerList->setExpanded(top, true);
      continue;
    }
    layerList->setExpanded(top, !top.data(LayerTreeModel::CollapsedRole).toBool());
    for (int i = 0; i < layerListModel->rowCount(top); i++)
      unfoldLayerRow(layerListModel->index(i, 0, top));
  }
}

void MainWindow::unfoldLayerRow(const QModelIndex& index)
{
  // The row of the effects of a group stays folded as it was left.
  const bool folded = layerListModel->rowKind(index) == LayerTreeModel::RowKind::GroupEffects
                      && index.data(LayerTreeModel::CollapsedRole).toBool();
  layerList->setExpanded(index, !folded);
}

void MainWindow::followLayerRowFold(const QModelIndex& index, bool collapsed)
{
  if (layerListModel->rowKind(index) == LayerTreeModel::RowKind::Group
      || layerListModel->rowKind(index) == LayerTreeModel::RowKind::GroupEffects)
    layerListModel->setData(index.siblingAtColumn(0), collapsed, LayerTreeModel::CollapsedRole);
}

void MainWindow::syncLayerList()
{
  QList<LayerTreeModel::StackRow> rows;
  for (int i = 0; i < mappingManager->nStackEntries(); i++)
  {
    const MappingManager::StackEntry& entry = mappingManager->stackEntry(i);
    LayerTreeModel::StackRow row;
    if (!entry.group.isNull())
    {
      row.groupId = entry.group->getId();
      layerListModel->setGroupRow(groupRowOf(entry.group));
      // Its effects, rows before its layers.
      followEffects(entry.group.data());
      updateEffectRows(LinkTarget::GroupElement, row.groupId);
    }
    for (const Layer::ptr& layer : entry.layers)
      row.layerIds << layer->getId();
    rows << row;
  }
  layerListModel->setStack(rows);

  // The row of the current group, or of the current layer or one of its effects, stays selected.
  const QModelIndex current = layerList->currentIndex();
  if (_currentGroupId != NULL_UID)
  {
    const QModelIndex group = layerListModel->groupIndex(_currentGroupId, MM::IconAndNameColum);
    if (group.isValid() && layerListModel->rowKind(current) != LayerTreeModel::RowKind::Group)
      layerList->setCurrentIndex(group);
  }
  else if (currentLayerId != NULL_UID)
  {
    currentSelectedIndex = layerListModel->layerIndex(currentLayerId, MM::IconAndNameColum);
    if (layerListModel->layerIdOf(current) != currentLayerId)
      selectLayerRow(currentSelectedIndex);
  }
}

void MainWindow::selectLayerRow(const QModelIndex& index)
{
  // Selected, a row in a folded group would unfold it (the view shows the current row): the
  // layer stays current, out of sight, so that the fold saved in the project stays.
  const uid group = layerListModel->groupIdOf(index);
  if (!index.isValid() || (group != NULL_UID && layerListModel->groupRow(group).collapsed))
    return;
  layerList->selectionModel()->select(index, QItemSelectionModel::Select);
  layerList->setCurrentIndex(index);
}

LayerTreeModel::GroupRow MainWindow::groupRowOf(const Group::ptr& group) const
{
  // One icon for every group: the row is drawn again only when what it shows changes.
  static const QIcon folder = QApplication::style()->standardIcon(QStyle::SP_DirIcon);
  LayerTreeModel::GroupRow row;
  row.id = group->getId();
  row.label = group->getName();
  row.icon = folder;
  row.visible = group->isVisible();
  row.solo = group->isSolo();
  row.locked = group->isLocked();
  row.collapsed = group->isCollapsed();
  return row;
}

Inspector* MainWindow::groupInspector(uid groupId)
{
  if (Inspector* inspector = _groupInspectors.value(groupId))
    return inspector;
  const Group::ptr group = mappingManager->getGroupById(groupId);
  if (group.isNull())
    return nullptr;

  // Made from the settings of the group, and following them, as the page of a layer.
  Inspector* inspector = new Inspector;
  inspector->setHeader(group->getName(), tr("Group"));
  InspectorPage* page = inspector->addPage(tr("Group"), group->settings(), QStringLiteral("group"));
  connect(group.data(), &Group::settingChanged, page, [inspector, page](uid, const QString& path, const QVariant& value) {
    page->refresh(path);
    if (path == QLatin1String("name"))
      inspector->setHeader(value.toString(), tr("Group"));
  });
  layerPropertyPanel->addWidget(inspector);
  _groupInspectors.insert(groupId, inspector);
  return inspector;
}

void MainWindow::setCurrentGroup(uid groupId)
{
  Inspector* inspector = groupInspector(groupId);
  if (!inspector)
    return;
  _currentGroupId = groupId;
  // No layer is current: the actions on a layer, its handles and its effect page are off.
  _hasCurrentLayer = false;
  currentLayerId = NULL_UID;
  currentSelectedIndex = QModelIndex();
  setLayerActionsEnabled(false);
  // Delete deletes the group, after asking.
  deleteLayerAction->setEnabled(true);
  layerPropertyPanel->setCurrentWidget(inspector);
  layerPropertyPanel->setEnabled(true);
  updateEffectActions();
  updateCuePanel();
  updateCanvases();
}

void MainWindow::removeGroupInspectors(bool all)
{
  for (auto it = _groupInspectors.begin(); it != _groupInspectors.end();)
  {
    if (all || mappingManager->getGroupById(it.key()).isNull())
    {
      layerPropertyPanel->removeWidget(it.value());
      it.value()->deleteLater();
      it = _groupInspectors.erase(it);
    }
    else
      ++it;
  }
  if (all || mappingManager->getGroupById(_currentGroupId).isNull())
    _currentGroupId = NULL_UID;
}

bool MainWindow::changeStack(const QString& text, const std::function<bool()>& change)
{
  const QVector<MappingManager::StackEntry> before = mappingManager->stack();
  if (!change())
    return false;
  const QVector<MappingManager::StackEntry> after = mappingManager->stack();
  if (after == before)
    return false;
  undoStack->push(new StackChangeCommand(*mappingManager, before, after, text));
  return true;
}

QVector<uid> MainWindow::selectedLayerIds() const
{
  QVector<uid> ids;
  for (const QModelIndex& index : layerList->selectionModel()->selectedRows(0))
    if (layerListModel->rowKind(index) == LayerTreeModel::RowKind::Layer)
      ids << layerListModel->layerIdOf(index);
  if (ids.isEmpty() && hasCurrentLayer())
    ids << currentLayerId;
  std::sort(ids.begin(), ids.end(), [this](uid a, uid b) {
    return mappingManager->getLayerIndex(a) < mappingManager->getLayerIndex(b);
  });
  return ids;
}

uid MainWindow::groupToUngroup() const
{
  if (_currentGroupId != NULL_UID)
    return _currentGroupId;
  if (hasCurrentLayer())
  {
    const Layer::ptr layer = mappingManager->getLayerById(currentLayerId);
    if (!layer.isNull() && !layer->getGroup().isNull())
      return layer->getGroup()->getId();
  }
  return NULL_UID;
}

int MainWindow::currentStackIndex() const
{
  const QVector<MappingManager::StackEntry> stack = mappingManager->stack();
  for (int i = 0; i < stack.size(); i++)
  {
    const MappingManager::StackEntry& entry = stack.at(i);
    if (_currentGroupId != NULL_UID && !entry.group.isNull() && entry.group->getId() == _currentGroupId)
      return i;
    if (hasCurrentLayer())
      for (const Layer::ptr& layer : entry.layers)
        if (layer->getId() == currentLayerId)
          return i;
  }
  return 0;
}

void MainWindow::updateGroupActions()
{
  if (!groupLayersAction)
    return;
  // Grouping a group would put a group in a group.
  bool hasGroup = false;
  for (const QModelIndex& index : layerList->selectionModel()->selectedRows(0))
    if (layerListModel->rowKind(index) == LayerTreeModel::RowKind::Group)
      hasGroup = true;
  groupLayersAction->setEnabled(!hasGroup && !selectedLayerIds().isEmpty());
  ungroupLayersAction->setEnabled(groupToUngroup() != NULL_UID);
}

void MainWindow::selectGroupRow(uid groupId)
{
  const QModelIndex index = layerListModel->groupIndex(groupId, MM::IconAndNameColum);
  if (index.isValid())
    layerList->setCurrentIndex(index);
}

void MainWindow::groupSelectedLayers()
{
  if (!groupLayersAction->isEnabled())
    return;
  const QVector<uid> ids = selectedLayerIds();
  QStringList names;
  for (uid id : ids)
    names << mappingManager->getLayerById(id)->getName();

  // The group takes the place of the topmost layer, named after its layers.
  Group::ptr group(new Group);
  group->setName(Group::nameFor(names));
  const bool grouped = changeStack(tr("Group layers"), [this, &ids, &group]() {
    int at = 0;
    const QVector<MappingManager::StackEntry> stack = mappingManager->stack();
    for (int i = 0; i < stack.size(); i++)
      for (const Layer::ptr& layer : stack.at(i).layers)
        if (layer->getId() == ids.first() && at == 0)
          at = i;
    return mappingManager->addGroup(group, at) != NULL_UID
        && mappingManager->placeLayers(ids, group->getId(), 0);
  });
  if (grouped)
    selectGroupRow(group->getId());
}

void MainWindow::ungroupLayers()
{
  const uid groupId = groupToUngroup();
  if (groupId == NULL_UID)
    return;
  changeStack(tr("Ungroup layers"), [this, groupId]() { return mappingManager->removeGroup(groupId); });
}

void MainWindow::addEmptyGroup()
{
  QStringList taken;
  for (const Group::ptr& group : mappingManager->getGroups())
    taken << group->getName();
  Group::ptr group(new Group);
  group->setName(Group::numberedName(taken));
  const int at = currentStackIndex();
  if (changeStack(tr("New group"), [this, &group, at]() { return mappingManager->addGroup(group, at) != NULL_UID; }))
    selectGroupRow(group->getId());
}

void MainWindow::askToDeleteGroup(uid groupId)
{
  if (refuseInPerformanceMode())
    return;
  const Group::ptr group = mappingManager->getGroupById(groupId);
  if (group.isNull())
    return;
  // Its layers go with it: ask first. Undo puts them back.
  const int count = int(mappingManager->getGroupLayers(groupId).size());
  if (count > 0 && QMessageBox::question(this, tr("Delete group"),
        tr("Delete the group \"%1\" and its %n layer(s)?", nullptr, count).arg(group->getName()),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
    return;
  undoStack->push(new DeleteGroupCommand(this, groupId));
}

void MainWindow::placeDroppedLayers(const QVector<uid>& layerIds, uid groupId, int index)
{
  changeStack(layerIds.size() == 1 ? tr("Move layer") : tr("Move layers"), [this, &layerIds, groupId, index]() {
    return mappingManager->placeLayers(layerIds, groupId, index);
  });
}

void MainWindow::copyDroppedLayers(const QVector<uid>& layerIds, uid groupId, int index)
{
  if (layerIds.isEmpty() || refuseInPerformanceMode())
    return;
  undoStack->beginMacro(layerIds.size() == 1 ? tr("Duplicate layer") : tr("Duplicate layers"));
  QVector<uid> copies;
  for (uid layerId : layerIds)
    if (!mappingManager->getLayerById(layerId).isNull())
      copies << duplicateLayer(layerId);
  // Each copy is a new place at the top of the stack, which moves the places below.
  const int place = groupId == NULL_UID ? index + int(copies.size()) : index;
  changeStack(tr("Move layer"), [this, &copies, groupId, place]() {
    return mappingManager->placeLayers(copies, groupId, place);
  });
  undoStack->endMacro();
}

void MainWindow::dropEffectInLayerList(const EffectDrag& drag, LinkTarget::ElementKind element, uid elementId,
                                       int rank, bool copy)
{
  dropEffect(drag, element, elementId, rank, copy);
}

void MainWindow::dropEffectOnSource(const EffectDrag& drag, uid sourceId, int rank, bool copy)
{
  dropEffect(drag, LinkTarget::SourceElement, sourceId, rank, copy);
}

bool MainWindow::canDropEffect(const EffectDrag& drag, LinkTarget::ElementKind element, uid elementId) const
{
  const Element::ptr from = effectOwner(drag.element, drag.elementId);
  const Element::ptr to = effectOwner(element, elementId);
  if (from.isNull() || to.isNull())
    return false;
  const Effect::ptr effect = from->effectById(drag.effectId);
  return !effect.isNull() && to->canDrawEffect(*effect);
}

void MainWindow::dropEffect(const EffectDrag& drag, LinkTarget::ElementKind element, uid elementId, int rank, bool copy)
{
  if (!canDropEffect(drag, element, elementId))
    return;
  const Element::ptr from = effectOwner(drag.element, drag.elementId);
  const Element::ptr to = effectOwner(element, elementId);
  const Effect::ptr effect = from->effectById(drag.effectId);
  uid placedId = effect->getId();
  if (copy) {
    // A copy has its own id, the same settings, and no links.
    Effect::ptr clone(effect->clone());
    placedId = clone->getId();
    QUndoCommand* command = new AddEffectCommand(this, element, elementId, clone, rank);
    command->setText(tr("Copy effect %1").arg(effect->effectName()));
    undoStack->push(command);
  }
  else if (from == to) {
    // Just above or below itself, it stays; further down, its own row no longer counts.
    const int fromRank = int(from->effects().indexOf(effect));
    if (rank == fromRank || rank == fromRank + 1)
      return;
    moveEffect(element, elementId, placedId, rank > fromRank ? rank - 1 : rank);
  }
  else {
    undoStack->push(new MoveEffectToCommand(this, drag.element, drag.elementId, effect, element, elementId, rank));
  }
  selectEffectRow(element, elementId, placedId);
  updateEffectActions();
}

void MainWindow::moveDroppedLayer(uid layerId, int row)
{
  // As Raise and Lower, a layer dragged to another row is one step to undo.
  changeStack(tr("Move layer"), [this, layerId, row]() { return mappingManager->moveLayer(layerId, row); });
}

void MainWindow::moveDroppedGroup(uid groupId, int index)
{
  changeStack(tr("Move group"), [this, groupId, index]() { return mappingManager->moveGroup(groupId, index); });
}

void MainWindow::setLayerActionsEnabled(bool enabled)
{
  for (QAction* action : { duplicateLayerAction, deleteLayerAction, renameLayerAction,
                           layerLockedAction, layerHideAction, layerSoloAction,
                           layerRotate90CWAction, layerRotate90CCWAction, layerRotate180Action,
                           layerHorizontalFlipAction, layerVerticalFlipAction,
                           layerRaiseAction, layerLowerAction, layerRaiseToTopAction,
                           layerLowerToBottomAction })
    action->setEnabled(enabled);
  for (QAction* action : vertexActions())
    action->setEnabled(enabled);
}

void MainWindow::updateSourceTreeDecoration()
{
  bool hasEffects = false;
  for (int i = 0; i < sourceList->topLevelItemCount() && !hasEffects; i++)
    hasEffects = sourceList->topLevelItem(i)->childCount() > 0;
  sourceList->setRootIsDecorated(hasEffects);
  if (hasEffects) {
    sourceList->resetIndentation();
    sourceList->expandAll();
  }
  else {
    sourceList->setIndentation(0);
  }
}

Element::ptr MainWindow::effectOwner(LinkTarget::ElementKind element, uid elementId) const
{
  return mappingManager->linkTargetElement(LinkTarget::of(element, elementId, QString()));
}

void MainWindow::updateEffectRows(LinkTarget::ElementKind element, uid elementId)
{
  const Element::ptr owner = effectOwner(element, elementId);
  if (owner.isNull())
    return;
  const QList<Effect::ptr> effects = owner->effects();

  if (element == LinkTarget::LayerElement || element == LinkTarget::GroupElement) {
    QList<LayerTreeModel::ChildRow> rows;
    for (const Effect::ptr& effect : effects)
      rows << LayerTreeModel::ChildRow{ effect->getId(), QIcon(EFFECT_ICON), effect->effectName(),
                                        effect->isEnabled(), effectSwitchPath(effect->getId()),
                                        owner->canDrawEffect(*effect) };
    if (element == LinkTarget::GroupElement) {
      layerListModel->setGroupChildRows(elementId, rows);
      // The row that holds them may have just come: it shows them, unless it was folded.
      const QModelIndex effectsRow = layerListModel->groupEffectsIndex(elementId, 0);
      if (effectsRow.isValid())
        unfoldLayerRow(effectsRow);
    }
    else
      layerListModel->setChildRows(elementId, rows);
    return;
  }

  QTreeWidgetItem* sourceItem = getItemFromId(*sourceList, elementId);
  if (!sourceItem)
    return;
  // The same effects: changed in place, so that a selected row stays selected.
  bool sameRows = sourceItem->childCount() == effects.size();
  for (int i = 0; sameRows && i < effects.size(); i++)
    sameRows = effectListItemId(*sourceItem->child(i)) == effects.at(i)->getId();
  if (sameRows) {
    for (int i = 0; i < effects.size(); i++) {
      sourceItem->child(i)->setText(0, effects.at(i)->effectName());
      sourceItem->child(i)->setData(0, SourceEffectEnabledRole, effects.at(i)->isEnabled());
    }
    return;
  }
  qDeleteAll(sourceItem->takeChildren());
  for (const Effect::ptr& effect : effects)
    sourceItem->addChild(makeEffectListItem(effect->getId(), QIcon(EFFECT_ICON), effect->effectName(),
                                            effect->isEnabled(), effectSwitchPath(effect->getId())));
  updateSourceTreeDecoration();
}

void MainWindow::followEffects(Element* element)
{
  // Member slots, so that adding the same element again (an undo) makes no second connection.
  connect(element, &Element::effectsChanged, this, &MainWindow::handleElementEffectsChanged, Qt::UniqueConnection);
  connect(element, &Element::settingChanged, this, &MainWindow::handleElementSettingChanged, Qt::UniqueConnection);
}

void MainWindow::handleElementEffectsChanged(uid elementId)
{
  LinkTarget::ElementKind element = LinkTarget::SourceElement;
  if (dynamic_cast<Layer*>(sender()))
    element = LinkTarget::LayerElement;
  else if (dynamic_cast<Group*>(sender()))
    element = LinkTarget::GroupElement;
  updateEffectRows(element, elementId);
  // An undo or MCP may have taken the selected effect away.
  updateEffectActions();
}

void MainWindow::handleElementSettingChanged(uid elementId, const QString& path, const QVariant& value)
{
  Q_UNUSED(value);

  // Whatever changed it (the panel, an editor, a key, MIDI, OSC or MCP), a setting the project
  // file keeps makes the project modified, so that quitting asks to save it. Opening a project
  // sets it back to unmodified once it is read (see setCurrentFile()).
  // Each change of such a setting counts for the backup copies (see ProjectRecovery).
  const Element* element = qobject_cast<const Element*>(sender());
  const Setting* setting = element ? element->settings()->find(path) : nullptr;
  if (setting && setting->info().isStored())
  {
    if (isWindowModified())
      _recovery->noteChange();
    else
      windowModified();
  }

  if (isEffectSwitchPath(path))
    handleElementEffectsChanged(elementId);
}

void MainWindow::showEffectPage(LinkTarget::ElementKind element, uid elementId, uid effectId)
{
  // The effects of a layer and of a group are shown in the panel of the layers.
  const bool onLayer = element == LinkTarget::LayerElement || element == LinkTarget::GroupElement;
  EffectInspector* inspector = onLayer ? _layerEffectInspector : _sourceEffectInspector;
  QStackedWidget* panel = onLayer ? layerPropertyPanel : sourcePropertyPanel;
  const Element::ptr owner = effectOwner(element, elementId);

  if (effectId == NULL_UID || owner.isNull() || owner->effectById(effectId).isNull()) {
    inspector->clearEffect();
    QWidget* ownPage = nullptr;
    if (element == LinkTarget::GroupElement)
      ownPage = groupInspector(elementId);
    else if (onLayer && layerGuis.contains(elementId))
      ownPage = layerGuis[elementId]->getPropertiesEditor();
    else if (!onLayer && sourceGuis.contains(elementId))
      ownPage = sourceGuis[elementId]->getPropertiesEditor();
    if (ownPage && panel->indexOf(ownPage) >= 0)
      panel->setCurrentWidget(ownPage);
    return;
  }

  // The effect of a shared source changes all its layers, as the Media tab says.
  QString notice;
  if (Source::ptr source = qSharedPointerDynamicCast<Source>(owner)) {
    const int users = int(mappingManager->getSourceLayers(source).size());
    if (users > 1)
      notice = tr("Used by %1 layers: changing it changes them all.").arg(users);
  }
  // That of a group changes each of its layers, after the effects of the layer.
  if (element == LinkTarget::GroupElement) {
    const int layers = int(mappingManager->getGroupLayers(elementId).size());
    if (layers == 1)
      notice = tr("Changes the layer of the group, after its own effects.");
    else if (layers > 1)
      notice = tr("Changes the %1 layers of the group, after the effects of each.").arg(layers);
  }
  inspector->showEffect(owner.data(), element, effectId, notice);
  if (panel->indexOf(inspector) < 0)
    panel->addWidget(inspector);
  panel->setCurrentWidget(inspector);
  panel->setEnabled(true);
}

uid MainWindow::replaceEffect(LinkTarget::ElementKind element, uid elementId, uid effectId, const QString& typeId)
{
  const Element::ptr owner = effectOwner(element, elementId);
  if (owner.isNull() || !EffectTypeRegistry::instance().find(typeId))
    return NULL_UID;
  const Effect::ptr replaced = owner->effectById(effectId);
  if (replaced.isNull())
    return NULL_UID;
  const int rank = int(owner->effects().indexOf(replaced));
  // One step of the history: undoing it gives the former effect back, at its rank.
  undoStack->beginMacro(tr("Replace effect"));
  removeEffect(element, elementId, effectId);
  const uid newEffectId = addEffect(element, elementId, typeId, rank);
  undoStack->endMacro();
  return newEffectId;
}

bool MainWindow::selectedEffect(LinkTarget::ElementKind* element, uid* elementId, uid* effectId) const
{
  if (contentTab->currentWidget() == layerSplitter) {
    const QModelIndex index = layerList->currentIndex();
    if (layerListModel->rowKind(index) != LayerTreeModel::RowKind::Child
        || !layerListModel->effectOwnerOf(index, element, elementId))
      return false;
    *effectId = layerListModel->rowId(index);
    return true;
  }
  if (contentTab->currentWidget() == sourceSplitter) {
    const QTreeWidgetItem* item = sourceList->currentItem();
    if (!item || !isEffectListItem(*item))
      return false;
    *element = LinkTarget::SourceElement;
    *elementId = getItemId(*item);
    *effectId = effectListItemId(*item);
    return true;
  }
  return false;
}

void MainWindow::updateEffectActions()
{
  LinkTarget::ElementKind element;
  uid elementId, effectId;
  const bool hasEffect = selectedEffect(&element, &elementId, &effectId);
  // Two actions with the same key would both be refused: only one has it.
  removeEffectAction->setEnabled(hasEffect);
  removeEffectAction->setShortcuts(hasEffect ? deleteKeys() : QList<QKeySequence>());
  deleteLayerAction->setShortcuts(hasEffect ? QList<QKeySequence>() : deleteKeys());
  // Enabled at the top and the bottom of the list too, where they do nothing, as Raise and
  // Lower for a layer: a disabled action would let the key reach the list, which would select
  // another row.
  moveEffectUpAction->setEnabled(hasEffect);
  moveEffectDownAction->setEnabled(hasEffect);
  moveEffectUpAction->setShortcuts(hasEffect ? raiseKeys() : QList<QKeySequence>());
  moveEffectDownAction->setShortcuts(hasEffect ? lowerKeys() : QList<QKeySequence>());
  layerRaiseAction->setShortcuts(hasEffect ? QList<QKeySequence>() : raiseKeys());
  layerLowerAction->setShortcuts(hasEffect ? QList<QKeySequence>() : lowerKeys());

  // Copy one effect from its row, all of them from the row of their element.
  LinkTarget::ElementKind ownerKind;
  uid ownerId;
  const bool hasOwner = selectedEffectOwner(&ownerKind, &ownerId);
  const Element::ptr owner = hasOwner ? effectOwner(ownerKind, ownerId) : Element::ptr();
  copyEffectsAction->setText(hasEffect ? tr("Copy Effect") : tr("Copy Effects"));
  copyEffectsAction->setEnabled(hasEffect || (!owner.isNull() && !owner->effects().isEmpty()));
  pasteEffectsAction->setEnabled(!owner.isNull());

  // The effect selected last is kept while the row of its element is selected, as a right
  // click on that row selects it before the menu opens.
  if (hasEffect) {
    _lastSelectedEffect = { element, elementId, effectId };
    return;
  }
  bool ownerSelected = false;
  if ((_lastSelectedEffect.element == LinkTarget::LayerElement || _lastSelectedEffect.element == LinkTarget::GroupElement)
      && contentTab->currentWidget() == layerSplitter) {
    const QModelIndex index = layerList->currentIndex();
    LinkTarget::ElementKind kind;
    uid id;
    ownerSelected = layerListModel->rowKind(index) != LayerTreeModel::RowKind::Child
                    && layerListModel->effectOwnerOf(index, &kind, &id)
                    && kind == _lastSelectedEffect.element && id == _lastSelectedEffect.elementId;
  }
  else if (_lastSelectedEffect.element == LinkTarget::SourceElement && contentTab->currentWidget() == sourceSplitter) {
    const QTreeWidgetItem* item = sourceList->currentItem();
    ownerSelected = item && !isEffectListItem(*item) && getItemId(*item) == _lastSelectedEffect.elementId;
  }
  if (!ownerSelected)
    _lastSelectedEffect.elementId = NULL_UID;
}

bool MainWindow::selectedEffectOwner(LinkTarget::ElementKind* element, uid* elementId) const
{
  if (contentTab->currentWidget() == layerSplitter) {
    // A layer, a group, or the element of the row of an effect.
    return layerListModel->effectOwnerOf(layerList->currentIndex(), element, elementId);
  }
  if (contentTab->currentWidget() == sourceSplitter) {
    const QTreeWidgetItem* item = sourceList->currentItem();
    if (!item)
      return false;
    *element = LinkTarget::SourceElement;
    *elementId = getItemId(*item);
    return true;
  }
  return false;
}

void MainWindow::copySelectedEffects()
{
  LinkTarget::ElementKind element;
  uid elementId, effectId;
  QList<Effect::ptr> effects;
  if (selectedEffect(&element, &elementId, &effectId)) {
    const Element::ptr owner = effectOwner(element, elementId);
    if (!owner.isNull() && !owner->effectById(effectId).isNull())
      effects << owner->effectById(effectId);
  }
  else if (selectedEffectOwner(&element, &elementId)) {
    const Element::ptr owner = effectOwner(element, elementId);
    if (!owner.isNull())
      effects = owner->effects();
  }
  if (effects.isEmpty())
    return;
  QGuiApplication::clipboard()->setText(Effect::effectsToText(effects));
}

void MainWindow::pasteEffects()
{
  LinkTarget::ElementKind element;
  uid elementId;
  if (!selectedEffectOwner(&element, &elementId))
    return;
  const Element::ptr owner = effectOwner(element, elementId);
  if (owner.isNull())
    return;
  QString reason;
  QList<Effect::ptr> effects = Effect::effectsFromText(QGuiApplication::clipboard()->text(), &reason);
  // Those the element cannot draw stay out, as when they are dragged.
  for (int i = int(effects.size()) - 1; i >= 0; i--) {
    if (!owner->canDrawEffect(*effects.at(i))) {
      qWarning().noquote() << QStringLiteral("Pasting: the effect %1 cannot be drawn there, and is left out").arg(effects.at(i)->effectName());
      effects.removeAt(i);
      if (effects.isEmpty())
        reason = tr("The copied effects cannot be drawn there.");
    }
  }
  if (effects.isEmpty()) {
    qWarning().noquote() << reason;
    statusBar()->showMessage(reason, STATUS_MESSAGE_MS);
    return;
  }
  const int rank = effectInsertRank(element, elementId);
  undoStack->beginMacro(effects.size() == 1 ? tr("Paste effect %1").arg(effects.first()->effectName())
                                            : tr("Paste effects"));
  for (int i = 0; i < effects.size(); i++)
    undoStack->push(new AddEffectCommand(this, element, elementId, effects.at(i),
                                         rank == INT_MAX ? INT_MAX : rank + i));
  undoStack->endMacro();
  selectEffectRow(element, elementId, effects.last()->getId());
  updateEffectActions();
}

int MainWindow::effectInsertRank(LinkTarget::ElementKind element, uid elementId) const
{
  const Element::ptr owner = effectOwner(element, elementId);
  if (owner.isNull())
    return INT_MAX;
  if (_lastSelectedEffect.elementId == elementId && _lastSelectedEffect.element == element)
    return owner->effectRankAfter(_lastSelectedEffect.effectId);
  return int(owner->effects().size());
}

void MainWindow::removeSelectedEffect()
{
  LinkTarget::ElementKind element;
  uid elementId, effectId;
  if (selectedEffect(&element, &elementId, &effectId))
    removeEffect(element, elementId, effectId);
}

void MainWindow::moveSelectedEffectUp()
{
  moveSelectedEffect(-1);
}

void MainWindow::moveSelectedEffectDown()
{
  moveSelectedEffect(1);
}

void MainWindow::moveSelectedEffect(int offset)
{
  LinkTarget::ElementKind element;
  uid elementId, effectId;
  if (!selectedEffect(&element, &elementId, &effectId))
    return;
  const Element::ptr owner = effectOwner(element, elementId);
  if (owner.isNull())
    return;
  const int rank = int(owner->effects().indexOf(owner->effectById(effectId)));
  if (rank < 0 || !moveEffect(element, elementId, effectId, rank + offset))
    return;
  // The rows were made again: the moved one is selected, wherever it is now.
  selectEffectRow(element, elementId, effectId);
  updateEffectActions();
}

void MainWindow::selectEffectRow(LinkTarget::ElementKind element, uid elementId, uid effectId)
{
  if (element == LinkTarget::LayerElement || element == LinkTarget::GroupElement) {
    // The effects of a group are under the first row under the group.
    const QModelIndex owner = element == LinkTarget::GroupElement ? layerListModel->groupEffectsIndex(elementId, 0)
                                                                  : layerListModel->layerIndex(elementId, 0);
    if (!owner.isValid())
      return;
    for (int i = 0; i < layerListModel->rowCount(owner); i++) {
      const QModelIndex child = layerListModel->index(i, MM::IconAndNameColum, owner);
      if (layerListModel->rowKind(child) == LayerTreeModel::RowKind::Child && layerListModel->rowId(child) == effectId) {
        contentTab->setCurrentWidget(layerSplitter);
        layerList->setCurrentIndex(child);
        return;
      }
    }
    return;
  }
  QTreeWidgetItem* sourceItem = getItemFromId(*sourceList, elementId);
  for (int i = 0; sourceItem && i < sourceItem->childCount(); i++) {
    if (effectListItemId(*sourceItem->child(i)) == effectId) {
      contentTab->setCurrentWidget(sourceSplitter);
      sourceList->setCurrentItem(sourceItem->child(i));
      return;
    }
  }
}

void MainWindow::fillEffectTypesMenu(QMenu* menu, LinkTarget::ElementKind element, uid elementId,
                                     uid replacedEffectId)
{
  const bool replace = replacedEffectId != NULL_UID;
  menu->clear();
  // The menus of the families, made again each time.
  qDeleteAll(menu->findChildren<QMenu*>(QString(), Qt::FindDirectChildrenOnly));
  const Element::ptr owner = effectOwner(element, elementId);
  menu->setTitle(replace ? tr("Replace Effect") : tr("Add Effect"));
  const QList<EffectFamily> families = EffectTypeRegistry::instance().families();
  menu->setEnabled(owner && !families.isEmpty());
  for (const EffectFamily& family : families) {
    // A menu per family, once there are several; the effects without family after them.
    QMenu* target = menu;
    if (families.size() > 1 && !family.id.isEmpty()) {
      target = new QMenu(family.name, menu);
      target->setToolTipsVisible(true);
      menu->addMenu(target);
    }
    for (const EffectTypeInfo* type : family.types)
      if (owner && EffectTypeRegistry::instance().canDraw(type->id, *owner))
        addEffectTypeAction(target, type, element, elementId, replacedEffectId);
    // A family without any effect the element draws is left out.
    if (target != menu && target->isEmpty())
      delete target;
  }
  menu->setToolTipsVisible(true);
}

void MainWindow::addEffectTypeAction(QMenu* menu, const EffectTypeInfo* type, LinkTarget::ElementKind element,
                                     uid elementId, uid replacedEffectId)
{
  QAction* action = menu->addAction(type->name());
  if (type->description)
    action->setToolTip(type->description());
  const QString typeId = type->id;
  connect(action, &QAction::triggered, this, [this, element, elementId, typeId, replacedEffectId]() {
    const uid effectId = replacedEffectId != NULL_UID
        ? replaceEffect(element, elementId, replacedEffectId, typeId)
        : addEffect(element, elementId, typeId, effectInsertRank(element, elementId));
    // The new effect is selected, with its page.
    if (effectId != NULL_UID)
      selectEffectRow(element, elementId, effectId);
  });
}

void MainWindow::setEffectEnabled(LinkTarget::ElementKind element, uid elementId, uid effectId, bool on)
{
  const Element::ptr owner = effectOwner(element, elementId);
  if (owner.isNull())
    return;
  if (Setting* setting = owner->settings()->find(effectSwitchPath(effectId))) {
    if (setting->setValue(on))
      windowModified();
  }
}

void MainWindow::handleSourceItemSelected(QTreeWidgetItem* item)
{
  Q_UNUSED(item);
  // Change currently selected item.
  currentSelectedItem = item;
}

void MainWindow::handleSourceChanged(Source::ptr source)
{
  // Change currently selected item.
  uid curLayerId = getCurrentLayerId();
  removeCurrentLayer();
  removeCurrentSource();

  uid sourceId = mappingManager->getSourceId(source);

//  QSharedPointer<Texture> texture;

  if (qobject_cast<Video*>(source.data()))
  {
    QSharedPointer<Video> media = qSharedPointerCast<Video>(source);
    Q_CHECK_PTR(media);
    updateSourceItem(sourceId, getSourceIcon(source), strippedName(media->getUri()));
    //    QString fileName = QFileDialog::getOpenFileName(this,
    //        tr("Import media source file"), ".");
    //    // Restart video playback. XXX Hack
    //    if (!fileName.isEmpty())
    //      importMediaFile(fileName, source, false);
  }
  if (qobject_cast<Image*>(source.data()))
  {
    QSharedPointer<Image> image = qSharedPointerCast<Image>(source);
    Q_CHECK_PTR(image);
    updateSourceItem(sourceId, getSourceIcon(source), strippedName(image->getUri()));
    //    QString fileName = QFileDialog::getOpenFileName(this,
    //        tr("Import media source file"), ".");
    //    // Restart video playback. XXX Hack
    //    if (!fileName.isEmpty())
    //      importMediaFile(fileName, source, true);
  }
#ifdef Q_OS_MAC
  else if (qobject_cast<Syphon*>(source.data()))
  {
    // Keep the list item label/icon in sync (e.g. after re-pointing the server).
    updateSourceItem(sourceId, getSourceIcon(source), source->getName());
  }
#endif
  else if (qobject_cast<Generator*>(source.data()))
    updateSourceItem(sourceId, getSourceIcon(source), source->getName());

  if (curLayerId != NULL_UID)
  {
    setCurrentLayer(curLayerId);
  }

//  updatePlayingState();
}

void MainWindow::layerPropertyChanged(uid id, QString propertyName, QVariant value)
{
  // Retrieve mapping.
  Layer::ptr layer = mappingManager->getLayerById(id);
  Q_CHECK_PTR(layer);

  // The panel of the layer follows its settings by itself (see LayerGui).

  // Send to actions.
  if (layer == getCurrentLayer())
  {
    if (propertyName == "visible")
    {
      layerHideAction->setChecked(!value.toBool());
      updatePlayingState();
    }
    else if (propertyName == "solo")
    {
      layerSoloAction->setChecked(value.toBool());
      updatePlayingState();
    }
    else if (propertyName == "locked")
    {
      layerLockedAction->setChecked(value.toBool());
    }
  }
  // The settings of its shape are greyed in the inspector while it is locked.
  if (propertyName == "locked")
    Inspector::refreshEditable();

  // A layer's new source may have to start or stop playing, whichever layer it is.
  if (propertyName == ProjectLabels::SOURCE_ID)
    updatePlayingState();

  // Send to list items.
  const QModelIndex& index = layerListModel->getIndexFromId(layer->getId());
  if (propertyName == "name")
  {
    layerListModel->setData(index, layer->getName(), Qt::EditRole);
    refreshLinksWindow();
  }
  else if (propertyName == "visible")
  {
    layerListModel->setData(index, layer->isVisible(), Qt::CheckStateRole);
  }
  else if (propertyName == "solo")
  {
    layerListModel->setData(index, layer->isSolo(), LayerTreeModel::SoloRole);
  }
  else if (propertyName == "locked")
  {
    layerListModel->setData(index, layer->isLocked(), LayerTreeModel::LockedRole);
  }
  else if (propertyName == ProjectLabels::BLEND)
  {
    layerListModel->setData(index, blendModeId(layer->getBlendMode()), LayerTreeModel::BlendRole);
  }
}

void MainWindow::sourcePropertyChanged(uid id, QString propertyName, QVariant value)
{
  // Retrieve source.
  Source::ptr source = mappingManager->getSourceById(id);
  Q_CHECK_PTR(source);

  // The panel of the source follows its settings by itself (see SourceGui).

  // Send to list items.
  QTreeWidgetItem* sourceItem = getItemFromId(*sourceList, id);
  if (propertyName == "name")
  {
    sourceItem->setText(0, source->getName());
    refreshLinksWindow();

    // The source menus of the layers show the new name.
    updateMappers();
  }
  else if (propertyName == "uri"
           && (qobject_cast<Image*>(source.data()) || qobject_cast<Video*>(source.data())))
  {
    // The list shows the file name of a media source, however it was changed.
    updateSourceItem(id, getSourceIcon(source), strippedName(value.toString()));
  }
  else if (propertyName == ProjectLabels::PLAYING)
  {
    // Plays or pauses this source alone, and strikes its icon through when paused.
    updatePlayingState();
  }
  else if (qobject_cast<Generator*>(source.data()))
  {
    // The icon of a generator shows its colours and divisions.
    updateSourceItem(id, getSourceIcon(source), source->getName());
  }
}

void MainWindow::sourceIconChanged(uid id)
{
  // A thumbnail may arrive after its source was removed.
  Source::ptr source = mappingManager->getSourceById(id);
  QTreeWidgetItem* sourceItem = getItemFromId(*sourceList, id);
  if (!source.isNull() && sourceItem)
    sourceItem->setIcon(0, source->getIcon());
}

void MainWindow::closeDiscardingChanges()
{
  _closingDiscardingChanges = true;
  if (!close())
    _closingDiscardingChanges = false;
}

void MainWindow::requestQuit(bool discardChanges)
{
  if (!_shownOnce)
  {
    _pendingQuit = discardChanges ? PendingQuit::CloseDiscardingChanges : PendingQuit::Close;
    return;
  }
  if (discardChanges)
    closeDiscardingChanges();
  else
    close();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
  // Stop video playback to avoid lags. XXX Hack
  pause(false);

  // Popup dialog allowing the user to save before closing, unless the changes are dropped.
  if (_closingDiscardingChanges || okToContinue())
  {
    // Quitting normally: nothing to recover next time, the copies stay.
    _recovery->release();
    // Save settings
    writeSettings();
//    _preferenceDialog->saveSettings();
    // Close all top level widgets
    for (QWidget *widget: QApplication::topLevelWidgets()) {
      if (widget != this) { // Avoid recursion
        widget->close();
      }
    }
    event->accept();
  }
  else
  {
    event->ignore();
  }

  // Restart video playback. XXX Hack
  play(false);
}

void MainWindow::keyPressEvent(QKeyEvent *event)
{
#ifdef Q_OS_MACOS // On Mac OS X
  Q_UNUSED(event);
  // Do nothing
#endif

#ifdef Q_OS_LINUX // On Linux
  if (event->modifiers() & Qt::AltModifier) {
    QString currentDesktop = QString(getenv("XDG_CURRENT_DESKTOP")).toLower();
    if (currentDesktop != "unity" && !_showMenuBar) {
      menuBar()->setHidden(!menuBar()->isHidden());
      menuBar()->setFocus(Qt::MenuBarFocusReason);
    }
  }
#endif
#ifdef Q_OS_WIN32
  if (event->modifiers() & Qt::AltModifier) {
    if (!_showMenuBar) {
      menuBar()->setHidden(!menuBar()->isHidden());
      menuBar()->setFocus(Qt::MenuBarFocusReason);
    }
  }
#endif
}

bool MainWindow::eventFilter(QObject *object, QEvent *event)
{
  // A click on "Sound muted" gives the sound back, on "Output blacked out" the image.
  if ((object == soundMutedLabel || object == outputBlackLabel) && event->type() == QEvent::MouseButtonRelease
      && static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton)
  {
    if (object == soundMutedLabel)
      mappingManager->setMuted(false);
    else
      mappingManager->setOutputHidden(false);
    return true;
  }

  QMenu *menu = static_cast<QMenu*>(object);

  if (menu && (event->type() == QEvent::MouseButtonPress
      || event->type() == QEvent::MouseButtonDblClick))
  {
    QMouseEvent *mouseEvent = static_cast<QMouseEvent*>(event);
    // Disable right click on context menu actions
    if (mouseEvent->buttons() & Qt::RightButton) {
      mouseEvent->ignore();
      return true;
    }
    return false;
  }

  return QMainWindow::eventFilter(object, event);
}

void MainWindow::dragEnterEvent(QDragEnterEvent *event)
{
  const QMimeData *mimeData = event->mimeData();
  bool allowDrag = true;

  if (mimeData->hasUrls()) {
    for (const QUrl& url : mimeData->urls()) {
      QString fileName = url.toLocalFile();
      // Don't allow drag if file is not supported
      if (!fileSupported(fileName, MM::FILE_EXTENSION) &&
          !fileSupported(fileName, MM::IMAGE_FILES_FILTER) &&
          !fileSupported(fileName, MM::VIDEO_FILES_FILTER)) {
        allowDrag = false;
      }
    }
  }

  if (allowDrag)
    event->acceptProposedAction();
}

void MainWindow::dragMoveEvent(QDragMoveEvent *event)
{
  event->acceptProposedAction();
}

void MainWindow::dragLeaveEvent(QDragLeaveEvent *event)
{
  event->accept();
}

void MainWindow::dropEvent(QDropEvent *event)
{
  const QMimeData *mimeData = event->mimeData();
  if (dropsMediaInPerformanceMode(mimeData))
    return;

  if (mimeData->hasUrls()) {
    // In case that dragged many files
    for (const QUrl& url : mimeData->urls()) {
      QString fileName = url.toLocalFile();

      if (!fileName.isEmpty()) {
        // Test if is mmp file and exit loop
        if (fileSupported(fileName, MM::FILE_EXTENSION)) {
          if (okToContinue()) {
            openProjectFile(fileName);
          }
          // Exit for prevent drag to many project files
          break;
        }
        // Allow to drag too many videos or images
        else {
          // Check if file is image or not
          // according to file extension
          if (fileSupported(fileName, MM::IMAGE_FILES_FILTER))
            importMediaFile(fileName, true);
          else
            importMediaFile(fileName, false);
        }
      }
    }
  }
  event->acceptProposedAction();
}

void MainWindow::newFile()
{
  // Stop video playback to avoid lags. XXX Hack
  pause(false);

  // Popup dialog allowing the user to save before creating a new file.
  if (okToContinue())
  {
    clearWindow();
    setCurrentFile("");
  }

  // Restart video playback. XXX Hack
  play(false);
}

void MainWindow::open()
{
  // Stop video playback to avoid lags. XXX Hack
  pause(false);

  // Popup dialog allowing the user to save before opening a new file.
  if (okToContinue())
  {
// Temporary fix of QFileDialog on GTK
#ifdef Q_OS_LINUX
    QString fileName = QFileDialog::getOpenFileName(this,
                                                    tr("Open project"),
                                                    settings.value("defaultProjectDir").toString(),
                                                    tr("MapMap files (*.%1)").arg(MM::FILE_EXTENSION),
                                                    nullptr, QFileDialog::DontUseNativeDialog);
#else
    QString fileName = QFileDialog::getOpenFileName(this,
                                                    tr("Open project"),
                                                    settings.value("defaultProjectDir").toString(),
                                                    tr("MapMap files (*.%1)").arg(MM::FILE_EXTENSION));
#endif

    if (! fileName.isEmpty())
      openProjectFile(fileName);
  }

  // Restart video playback. XXX Hack
  play(false);
}

bool MainWindow::save()
{
  // Popup save-as dialog if file has never been saved.
  if (curFile.isEmpty())
  {
    return saveAs();
  }
  else
  {
    return confirmSaveOverNewerFormat(curFile) && saveFile(curFile);
  }
}

bool MainWindow::confirmSaveOverNewerFormat(const QString& fileName)
{
  if (_newerFormatFile.isEmpty() || QFileInfo(fileName) != QFileInfo(_newerFormatFile))
    return true;
  return QMessageBox::question(this, tr("Save over a project of a later version?"),
                               tr("%1 was saved by a later version of MapMap, in the format %2. This "
                                  "version keeps what it does not know, but the later version may not "
                                  "open the project as it was.\nSave over it anyway?")
                               .arg(strippedName(fileName), _newerFormat),
                               QMessageBox::Save | QMessageBox::Cancel, QMessageBox::Cancel)
      == QMessageBox::Save;
}

bool MainWindow::saveAs()
{
  // Stop video playback to avoid lags. XXX Hack
  pause(false);

#ifdef Q_OS_LINUX
  QString fileName = QFileDialog::getSaveFileName(this,
                                                  tr("Save project"), settings.value("defaultProjectDir").toString(),
                                                  tr("MapMap files (*.%1)").arg(MM::FILE_EXTENSION),
                                                  nullptr, QFileDialog::DontUseNativeDialog);
#else
  // Popul file dialog to choose filename.
  QString fileName = QFileDialog::getSaveFileName(this,
                                                  tr("Save project"), settings.value("defaultProjectDir").toString(),
                                                  tr("MapMap files (*.%1)").arg(MM::FILE_EXTENSION));
#endif

  // Restart video playback. XXX Hack
  play(false);

  if (fileName.isEmpty())
    return false;

  if (! fileName.endsWith(MM::FILE_EXTENSION))
  {
    std::cout << "filename doesn't end with expected extension: " <<
                 fileName.toStdString() << std::endl;
    fileName.append(".");
    fileName.append(MM::FILE_EXTENSION);
  }

  // Save to filename.
  return confirmSaveOverNewerFormat(fileName) && saveFile(fileName);
}

void MainWindow::importMedia()
{
  // Stop video playback, if it is playing, to avoid lags. XXX Hack
  pause(!pauseAction->isVisible());

  // Pop-up file-choosing dialog to choose media file.
  // TODO: restrict the type of files that can be imported
#ifdef Q_OS_LINUX
  QString fileName = QFileDialog::getOpenFileName(this,
                                                  tr("Import media source file"),
                                                  settings.value("defaultVideoDir").toString(),
                                                  tr("Media files (%1 %2);;All files (*)")
                                                  .arg(MM::VIDEO_FILES_FILTER)
                                                  .arg(MM::IMAGE_FILES_FILTER),
                                                  nullptr, QFileDialog::DontUseNativeDialog);
#else
  QString fileName = QFileDialog::getOpenFileName(this,
                                                  tr("Import media source file"),
                                                  settings.value("defaultVideoDir").toString(),
                                                  tr("Media files (%1 %2);;All files (*)")
                                                  .arg(MM::VIDEO_FILES_FILTER)
                                                  .arg(MM::IMAGE_FILES_FILTER));
#endif
  // Restart video playback if it was previously playing. XXX Hack
  play(!pauseAction->isVisible());

  // Check if file is image or not
  // according to file extension
  if (!fileName.isEmpty()) {
    if (!QFileInfo(fileName).suffix().isEmpty() && MM::IMAGE_FILES_FILTER.contains(QFileInfo(fileName).suffix(), Qt::CaseInsensitive))
      importMediaFile(fileName, true);
    else
      importMediaFile(fileName, false);
  }
}

void MainWindow::openCameraDevice()
{
#if QT_VERSION >= 0x050300
  // Stop video playback, if it is playing, to avoid lags. XXX Hack
  pause(!pauseAction->isVisible());

  QString device;
  QList<QCameraDevice> cameras = QMediaDevices::videoInputs();

  if (cameras.count() > 1)
  {
    QStringList devicesList;
    QMap<QString, QString> devices;

    for (const QCameraDevice &cameraInfo: cameras)
    {
      devicesList << cameraInfo.description();
      devices.insert(cameraInfo.description(), QString::fromUtf8(cameraInfo.id()));
    }

    bool ok;
    QString deviceName = QInputDialog::getItem(this, tr("Camera device"),
                                               tr("Select camera"), devicesList, 0, false, &ok);

    if (ok && !deviceName.isEmpty())
    {
      if (devices.contains(deviceName))
        device = devices.value(deviceName);
    }

  }

  else
  {
    if (QMediaDevices::defaultVideoInput().isNull())
    {
      QMessageBox::warning(this, tr("No camera available"), tr("You can not use this feature!\nNo camera available in your system"));

    }
    else
    {
      device = QString::fromUtf8(QMediaDevices::defaultVideoInput().id());
    }
  }

  // Restart video playback if it was previously playing. XXX Hack
  play(!pauseAction->isVisible());

  if (!device.isEmpty())
    importMediaFile(device, false, true);
#else
    QMessageBox::warning(this, tr("No camera available"), tr("You can not use this feature!\nNo camera available in your system"));
#endif
}

uid MainWindow::addSourceOfType(const QString& typeId)
{
  Source* source = SourceTypeRegistry::instance().create(typeId, NULL_UID);
  if (!source)
  {
    qWarning() << "Cannot make a source of type" << typeId;
    return NULL_UID;
  }
  return addNewSource(source);
}

void MainWindow::addSyphon()
{
#ifdef Q_OS_MAC
  // Stop video playback, if it is playing, to avoid lags. XXX Hack
  if (pauseAction->isVisible())
    pause(false);

  SyphonServerDialog dialog(this);
  if (dialog.exec() == QDialog::Accepted)
  {
    if (dialog.hasSelection())
    {
      const SyphonServerDescription server = dialog.selectedServer();
      createSyphonSource(NULL_UID, server.uuid, server.name, server.appName);
    }
    else
    {
      // Create an unbound source; the user can pick a server later.
      createSyphonSource(NULL_UID, QString(), QString(), QString());
    }
    statusBar()->showMessage(tr("Syphon source added"), 2000);
  }

  // Restart video playback if it was previously playing. XXX Hack
  if (pauseAction->isVisible())
    play(false);
#endif
}

void MainWindow::autoFitSyphonInputShapes(int sourceId, int width, int height)
{
#ifdef HAVE_SYPHON
  Source::ptr source = mappingManager->getSourceById(sourceId);
  if (source.isNull() || !qobject_cast<Syphon*>(source.data()))
    return;
  fitDefaultShapesToFrameSize(source, QSizeF(Syphon::DEFAULT_WIDTH, Syphon::DEFAULT_HEIGHT), QSizeF(width, height));
#else
  Q_UNUSED(sourceId); Q_UNUSED(width); Q_UNUSED(height);
#endif
}

void MainWindow::autoFitVideoInputShapes(int sourceId, int width, int height)
{
  Source::ptr source = mappingManager->getSourceById(sourceId);
  if (source.isNull() || !qobject_cast<Video*>(source.data()))
    return;
  fitDefaultShapesToFrameSize(source, QSizeF(Video::DEFAULT_WIDTH, Video::DEFAULT_HEIGHT), QSizeF(width, height));
}

void MainWindow::autoFitGeneratorInputShapes(int sourceId, int oldWidth, int oldHeight, int newWidth, int newHeight)
{
  Source::ptr source = mappingManager->getSourceById(sourceId);
  if (source.isNull() || !qobject_cast<Generator*>(source.data()))
    return;
  fitDefaultShapesToFrameSize(source, QSizeF(oldWidth, oldHeight), QSizeF(newWidth, newHeight));
}

void MainWindow::fitDefaultShapesToFrameSize(Source::ptr source, const QSizeF& defaultSize, const QSizeF& frameSize)
{
  QSharedPointer<Texture> texture = qSharedPointerDynamicCast<Texture>(source);
  if (texture.isNull() || frameSize.isEmpty())
    return;

  // Where shapes were placed while the frame size was not known, and where
  // they would have been placed knowing it.
  const QPointF origin(texture->getX(), texture->getY());
  const QRectF oldInput(origin, defaultSize), newInput(origin, frameSize);
  const QRectF oldOutput = newShapeOutputRect(defaultSize), newOutput = newShapeOutputRect(frameSize);

  // Only move shapes still where they were placed, so we never clobber a
  // shape the user has already adjusted.
  auto refit = [](MShape::ptr shape, const QRectF& from, const QRectF& to) {
    if (shape.isNull() || shape->nVertices() == 0)
      return false;
    const QVector<QPointF> vertices = shape->getVertices();
    const QRectF bounds = QPolygonF(vertices).boundingRect();
    if ((bounds.topLeft() - from.topLeft()).manhattanLength() > UNTOUCHED_SHAPE_TOLERANCE ||
        (bounds.bottomRight() - from.bottomRight()).manhattanLength() > UNTOUCHED_SHAPE_TOLERANCE)
      return false;
    shape->setVertices(Util::mapRectToRect(vertices, from, to));
    shape->build();
    return true;
  };

  bool changed = false;
  const QMap<uid, Layer::ptr> layers = mappingManager->getSourceLayers(source);
  for (const Layer::ptr& layer : layers)
  {
    if (layer.isNull() || !layer->hasInputShape())
      continue;
    changed |= refit(layer->getInputShape(), oldInput, newInput);
    changed |= refit(layer->getShape(), oldOutput, newOutput);
  }

  // The input editor frames the image at its real size.
  if (source == getCurrentSource())
    updateSourceCanvasContent();

  if (changed)
  {
    updateMappers();
    updateCanvases();
  }
}

QRectF MainWindow::getOutputFrame() const
{
  return QRectF(QPointF(0, 0), mappingManager->getOutputResolution());
}

QRectF MainWindow::newShapeOutputRect(const QSizeF& contentSize) const
{
  // The middle of the frame: the shape and its controls are all in view, with
  // room to move it.
  const QRectF frame = getOutputFrame();
  QRectF middle(QPointF(0, 0), frame.size() * NEW_SHAPE_OUTPUT_SCALE);
  middle.moveCenter(frame.center());

  // No image (color source): all of the middle.
  return contentSize.isEmpty() ? middle : Util::fitRect(contentSize, middle);
}

void MainWindow::showNewLayerMedia(uid layerId)
{
  // A shape is made to show its source: its settings come first.
  LayerGui::ptr layerGui = layerGuis.value(layerId);
  if (layerGui)
    layerGui->showMediaPage();
}

void MainWindow::addMesh()
{
  // A source must be selected to add a mapping.
  if (getCurrentSourceId() == NULL_UID)
    return;

  // Retrieve current source.
  Source::ptr source = getMappingManager().getSourceById(getCurrentSourceId());
  Q_CHECK_PTR(source);

  // Create input and output quads.
  // Every source is an image, read through the input shape.
  QSharedPointer<Texture> texture = qSharedPointerDynamicCast<Texture>(source);
  if (texture.isNull())
    return;
  MShape::ptr outputQuad(Util::createMeshForRect(newShapeOutputRect(texture->getRect().size())));
  MShape::ptr inputQuad(Util::createMeshForRect(texture->getRect()));

  // Create texture mapping.
  Layer::ptr layer(new TextureLayer(source, outputQuad, inputQuad));
  uint layerId = mappingManager->addLayer(layer);

  // Lets the undo-stack handle Undo/Redo the adding of mapping item.
  undoStack->push(new AddLayerCommand(this, layerId));
  showNewLayerMedia(layerId);
}

void MainWindow::addTriangle()
{
  // A source must be selected to add a mapping.
  if (getCurrentSourceId() == NULL_UID)
    return;

  // Retrieve current source.
  Source::ptr source = getMappingManager().getSourceById(getCurrentSourceId());
  Q_CHECK_PTR(source);

  // Create input and output triangles.
  // Every source is an image, read through the input shape.
  QSharedPointer<Texture> texture = qSharedPointerDynamicCast<Texture>(source);
  if (texture.isNull())
    return;
  MShape::ptr outputTriangle(Util::createTriangleForRect(newShapeOutputRect(texture->getRect().size())));
  MShape::ptr inputTriangle(Util::createTriangleForRect(texture->getRect()));

  // Create mapping.
  Layer::ptr layer(new TextureLayer(source, outputTriangle, inputTriangle));
  uint layerId = mappingManager->addLayer(layer);

  // Lets undo-stack handle Undo/Redo the adding of mapping item.
  undoStack->push(new AddLayerCommand(this, layerId));
  showNewLayerMedia(layerId);
}

void MainWindow::addEllipse()
{
  // A source must be selected to add a mapping.
  if (getCurrentSourceId() == NULL_UID)
    return;

  // Retrieve current source.
  Source::ptr source = getMappingManager().getSourceById(getCurrentSourceId());
  Q_CHECK_PTR(source);

  // Create input and output ellipses.
  // Every source is an image, read through the input shape.
  QSharedPointer<Texture> texture = qSharedPointerDynamicCast<Texture>(source);
  if (texture.isNull())
    return;
  MShape::ptr outputEllipse(Util::createEllipseForRect(newShapeOutputRect(texture->getRect().size())));
  MShape::ptr inputEllipse(Util::createEllipseForRect(texture->getRect()));

  // Create mapping.
  Layer::ptr layer(new TextureLayer(source, outputEllipse, inputEllipse));
  uint layerId = mappingManager->addLayer(layer);

  // Lets undo-stack handle Undo/Redo the adding of mapping item.
  undoStack->push(new AddLayerCommand(this, layerId));
  showNewLayerMedia(layerId);
}

namespace {
/// Returns the free shape of the layer, or null.
Path* freeShapeOf(const Layer::ptr& layer)
{
  return layer.isNull() ? nullptr : qobject_cast<Path*>(layer->getShape().data());
}
}

bool MainWindow::insertFreeShapePoint(uid layerId, int side, qreal t)
{
  Path* path = freeShapeOf(mappingManager->getLayerById(layerId));
  if (!path || side < 0 || side >= path->nVertices())
    return false;
  PathData data = path->pathData();
  const int next = (side + 1) % data.vertices.size();
  const ShapeGeometry::PathSplit split = ShapeGeometry::splitPathSide(data.vertices, data.handlesIn,
                                                                      data.handlesOut, side, t);
  data.handlesOut[side] = split.startOut;
  data.handlesIn[next] = split.endIn;
  data.vertices.insert(side + 1, split.point);
  data.handlesIn.insert(side + 1, split.handleIn);
  data.handlesOut.insert(side + 1, split.handleOut);
  undoStack->push(new EditFreeShapeCommand(this, layerId, data, tr("Add point")));
  return true;
}

bool MainWindow::removeFreeShapePoint(uid layerId, int index)
{
  Path* path = freeShapeOf(mappingManager->getLayerById(layerId));
  if (!path || index < 0 || index >= path->nVertices() || path->nVertices() <= Path::MIN_VERTICES)
    return false;
  PathData data = path->pathData();
  data.vertices.remove(index);
  data.handlesIn.remove(index);
  data.handlesOut.remove(index);
  undoStack->push(new EditFreeShapeCommand(this, layerId, data, tr("Remove point")));
  return true;
}

bool MainWindow::toggleFreeShapePoint(uid layerId, int index)
{
  Path* path = freeShapeOf(mappingManager->getLayerById(layerId));
  if (!path || index < 0 || index >= path->nVertices())
    return false;
  PathData data = path->pathData();
  const int n = data.vertices.size();
  if (path->isSmooth(index))
  {
    data.handlesIn[index] = QPointF();
    data.handlesOut[index] = QPointF();
    undoStack->push(new EditFreeShapeCommand(this, layerId, data, tr("Make corner")));
  }
  else
  {
    const QPointF handle = ShapeGeometry::smoothHandle(data.vertices.at((index + n - 1) % n),
                                                       data.vertices.at((index + 1) % n));
    data.handlesIn[index] = -handle;
    data.handlesOut[index] = handle;
    undoStack->push(new EditFreeShapeCommand(this, layerId, data, tr("Make smooth")));
  }
  return true;
}

bool MainWindow::setFreeShapeHandles(uid layerId, int index, const QPointF& handleIn,
                                     const QPointF& handleOut, bool lastOfDrag)
{
  Path* path = freeShapeOf(mappingManager->getLayerById(layerId));
  if (!path || index < 0 || index >= path->nVertices())
    return false;
  PathData data = path->pathData();
  data.handlesIn[index] = handleIn;
  data.handlesOut[index] = handleOut;
  undoStack->push(new EditFreeShapeCommand(this, layerId, data, tr("Move handle"),
                                           EditFreeShapeCommand::DRAG_HANDLE_ID, lastOfDrag));
  return true;
}

void MainWindow::triggerFreeShapeDrawing(bool checked)
{
  if (!checked)
    _freeShapeTool->finish();
  else if (!_freeShapeTool->start())
    showFreeShapeDrawing(false);
}

void MainWindow::showFreeShapeDrawing(bool drawing)
{
  {
    QSignalBlocker blocker(addFreeShapeAction);
    addFreeShapeAction->setChecked(drawing);
  }
  drawBanner->setVisible(drawing);
  updateUndoActions();
  // A cross shows where the next point goes.
  if (drawing)
  {
    destinationCanvas->viewport()->setCursor(Qt::CrossCursor);
    destinationCanvas->setFocus();
  }
  else
    destinationCanvas->viewport()->unsetCursor();
  // It may be drawn on the output window too, full screen, where the real surface shows.
  if (outputWindow)
    outputWindow->getCanvas()->showFreeShapeDrawing(drawing);
  updateCanvases();
}

void MainWindow::undo()
{
  if (_freeShapeTool && _freeShapeTool->isActive())
    _freeShapeTool->removeLastPoint();
  else
    undoStack->undo();
}

void MainWindow::updateUndoActions()
{
  // The drawing enters the history only once finished: until then, Undo takes back a point,
  // and Redo has nothing to give back.
  if (_freeShapeTool && _freeShapeTool->isActive())
  {
    undoAction->setEnabled(_freeShapeTool->drawing().count() > 0);
    undoAction->setText(tr("&Undo") + ' ' + tr("Add point"));
    redoAction->setEnabled(false);
    return;
  }
  // As the history writes them.
  undoAction->setEnabled(undoStack->canUndo());
  undoAction->setText(undoStack->canUndo() ? tr("&Undo") + ' ' + undoStack->undoText() : tr("&Undo"));
  redoAction->setEnabled(undoStack->canRedo());
  redoAction->setText(undoStack->canRedo() ? tr("&Redo") + ' ' + undoStack->redoText() : tr("&Redo"));
}

bool MainWindow::addFreeShape(const PathData& data)
{
  if (getCurrentSourceId() == NULL_UID || data.vertices.size() < Path::MIN_VERTICES)
    return false;

  Source::ptr source = getMappingManager().getSourceById(getCurrentSourceId());
  QSharedPointer<Texture> texture = qSharedPointerDynamicCast<Texture>(source);
  if (texture.isNull())
    return false;

  Path* output = new Path();
  output->setPathData(data);
  Path* input = new Path();
  input->setPathData(Path::fitInRect(output->pathData(), texture->getRect()));
  Layer::ptr layer(new TextureLayer(source, MShape::ptr(output), MShape::ptr(input)));
  uint layerId = mappingManager->addLayer(layer);

  undoStack->push(new AddLayerCommand(this, layerId));
  showNewLayerMedia(layerId);
  return true;
}

void MainWindow::about()
{
  // Stop video playback to avoid lags. XXX Hack
  pause(false);
  _aboutDialog = new AboutDialog(this);
  _aboutDialog->setAttribute(Qt::WA_DeleteOnClose); // Important for ressource management
  _aboutDialog->show();

  // Restart video playback. XXX Hack
  play(false);
}

void MainWindow::setKeyboardLearning(bool learning)
{
  if (learning)
    _learnMode->start(LinkTrigger::Key);
  else if (_learnMode->isLearning(LinkTrigger::Key))
    _learnMode->stop();
}

void MainWindow::setMidiLearning(bool learning)
{
  if (learning)
    _learnMode->start(LinkTrigger::Midi);
  else if (_learnMode->isLearning(LinkTrigger::Midi))
    _learnMode->stop();
}

void MainWindow::showLearnMode()
{
  const bool learning = _learnMode->isActive();
  const bool midi = _learnMode->kind() == LinkTrigger::Midi;
  {
    QSignalBlocker keyboardBlocker(keyboardLearnAction);
    keyboardLearnAction->setChecked(learning && !midi);
    QSignalBlocker midiBlocker(midiLearnAction);
    midiLearnAction->setChecked(learning && midi);
  }
  // While learning MIDI too, Escape stops learning and Delete removes.
  _keyLinkFilter->setLearning(learning);
  layerList->viewport()->update();
  sourceList->viewport()->update();

  learnBanner->setVisible(learning);
  showPerformanceButton();
  showSound();
  const QString target = _learnMode->hasTarget() ? linkTargetLabel(_learnMode->target()) : QString();
  const QString step = learnStepText();
  if (!step.isEmpty() && midi)
    learnBannerText->setText(tr("Learning MIDI for %1: press a pad for \"%2\", or turn a knob to move it both ways. "
                                "Escape stops, Delete removes the MIDI controls of the point.").arg(target, step));
  else if (!step.isEmpty())
    learnBannerText->setText(tr("Learning keys for %1: press a key for \"%2\". "
                                "Escape stops, Delete removes the keys of the point.").arg(target, step));
  else if (midi && _learnMode->hasTarget())
    learnBannerText->setText(tr("Learning MIDI: move a control or press a pad for %1. Delete removes its MIDI control.")
                             .arg(target));
  else if (midi)
    learnBannerText->setText(tr("Learning MIDI: click a control outlined in blue, then move a control of the MIDI device. "
                                "The MIDI controls already learned act."));
  else if (_learnMode->hasTarget())
    learnBannerText->setText(tr("Learning keys: press a key for %1. Delete removes its key.").arg(target));
  else
    learnBannerText->setText(tr("Learning keys: click a control outlined in blue, then press a key. "
                                "Learned keys do not act until learning stops (Escape)."));

  if (!learning)
    statusBar()->clearMessage();
  else if (!step.isEmpty())
    statusBar()->showMessage(tr("%1: %2").arg(target, step));
  else if (midi && _learnMode->hasTarget())
    statusBar()->showMessage(tr("Move a MIDI control for %1. Delete removes its MIDI control, Escape stops learning.")
                             .arg(target));
  else if (midi)
    statusBar()->showMessage(tr("MIDI learn: click a control outlined in blue, then move a control of the MIDI device. "
                                "Escape stops learning."));
  else if (_learnMode->hasTarget())
    statusBar()->showMessage(tr("Press a key for %1. Delete removes its key, Escape stops learning.").arg(target));
  else
    statusBar()->showMessage(tr("Keyboard learn: click a control outlined in blue, then press a key. "
                                "Escape stops learning."));
}

QString MainWindow::learnStepText() const
{
  if (!_learnMode->hasTarget() || !_learnMode->hasAction())
    return QString();
  const LinkTarget target = _learnMode->target();
  return linkActionText(_learnMode->action(), mappingManager->linkTargetSetting(target), target.component);
}

bool MainWindow::learnVertex(bool output, int vertexIndex)
{
  if (!_learnMode->isActive() || !_hasCurrentLayer)
    return false;
  const LinkTarget point = LinkTarget::of(LinkTarget::LayerElement, currentLayerId,
                                          QStringLiteral("%1/vertices/%2")
                                          .arg(output ? QStringLiteral("output") : QStringLiteral("input"))
                                          .arg(vertexIndex));
  if (!canLinkComponent(mappingManager->linkTargetSetting(point), LinkTarget::XCoordinate))
    return false;
  _learnMode->startPoint(point, _learnMode->kind());
  return true;
}

bool MainWindow::doLearnShortcut(const QString& key)
{
  // While learning, every key is taken: the shortcuts of the learning commands do what the
  // commands do, from one kind of learning to the other, or to stop.
  const QKeySequence sequence = QKeySequence::fromString(key, QKeySequence::PortableText);
  if (keyboardLearnAction->shortcut().matches(sequence) == QKeySequence::ExactMatch)
  {
    setKeyboardLearning(!_learnMode->isLearning(LinkTrigger::Key));
    return true;
  }
  if (midiLearnAction->shortcut().matches(sequence) == QKeySequence::ExactMatch)
  {
    setMidiLearning(!_learnMode->isLearning(LinkTrigger::Midi));
    return true;
  }
  return false;
}

void MainWindow::learnKey(const QString& key)
{
  if (doLearnShortcut(key))
    return;

  const LinkTrigger trigger = LinkTrigger::forKey(key);
  if (_learnMode->kind() == LinkTrigger::Midi)
  {
    // Learning MIDI: a key is not learned.
    statusBar()->showMessage(tr("Learning MIDI: move a control of the MIDI device, not a key. "
                                "Edit > Keyboard Learn learns keys."));
    return;
  }
  if (!_learnMode->hasTarget())
  {
    // While learning, a learned key does not act: say so, rather than seem broken.
    const int index = mappingManager->links().indexOf(trigger);
    if (index >= 0)
      statusBar()->showMessage(tr("%1 drives %2. Press Escape to stop learning: %1 then acts.")
                               .arg(trigger.text(), linkTargetLabel(mappingManager->links().links().at(index).target)));
    else
      statusBar()->showMessage(tr("Click a control outlined in blue first, then press %1.").arg(trigger.text()));
    return;
  }

  // A key MapMap uses keeps doing what it does.
  const QString command = commandOfKey(key, findChildren<QAction*>());
  if (!command.isEmpty())
  {
    statusBar()->showMessage(tr("%1 is already the shortcut of %2: choose another key.")
                             .arg(trigger.text(), command));
    return;
  }

  Link link;
  link.trigger = trigger;
  link.target = _learnMode->target();
  link.action = _learnMode->hasAction() ? _learnMode->action()
                                        : defaultLinkAction(trigger, mappingManager->linkTargetSetting(link.target));
  mappingManager->links().add(link);
  const QString label = linkTargetLabel(link.target);
  const QString step = learnStepText();
  _learnMode->learned();
  // Shown after learned(), which shows the next step of a point.
  statusBar()->showMessage(step.isEmpty() ? tr("%1 → %2").arg(trigger.text(), label)
                                          : tr("%1 → %2: %3").arg(trigger.text(), label, step));
}

void MainWindow::removeLearnedKey()
{
  if (!_learnMode->hasTarget())
    return;
  const LinkTarget target = _learnMode->target();
  const LinkTrigger::Kind kind = _learnMode->kind();
  bool removed = false;
  if (target.component == LinkTarget::WholeValue)
    removed = mappingManager->links().remove(target, kind);
  else
  {
    // The triggers of both coordinates of the point.
    const bool x = mappingManager->links().remove(target.withComponent(LinkTarget::XCoordinate), kind);
    const bool y = mappingManager->links().remove(target.withComponent(LinkTarget::YCoordinate), kind);
    removed = x || y;
  }
  _learnMode->clearTarget();
  if (removed)
    statusBar()->showMessage(kind == LinkTrigger::Midi ? tr("MIDI control removed from %1").arg(linkTargetLabel(target))
                                                       : tr("Key removed from %1").arg(linkTargetLabel(target)));
}

void MainWindow::handleMidiMessage(const QString& port, const MidiMessage& message)
{
  Q_UNUSED(port);
  // A control, or a note pressed: a released note learns nothing.
  const bool offered = message.kind == MidiMessage::ControlChange || message.isNoteOn();
  const LinkTrigger trigger = LinkTrigger::forMidiMessage(message);
  LinkTable& links = mappingManager->links();

  // The value before this message, for the links that follow the turns of a control.
  const int controlKey = message.channel * (MidiMessage::MAXIMUM_DATA + 1) + message.number;
  int previousValue = -1;
  if (message.kind == MidiMessage::ControlChange)
  {
    previousValue = _midiControlValues.value(controlKey, -1);
    _midiControlValues.insert(controlKey, message.value);
  }

  if (_learnMode->isLearning(LinkTrigger::Midi) && _learnMode->hasTarget())
  {
    if (!offered)
      return;
    Link link;
    link.trigger = trigger;
    link.target = _learnMode->target();
    link.action = defaultLinkAction(trigger, mappingManager->linkTargetSetting(link.target));
    // The steps of a point: a pad moves one way, a knob both ways, by its turns.
    bool axisTaken = false;
    if (_learnMode->hasAction())
    {
      axisTaken = trigger.isMidiControl();
      link.action = axisTaken ? LinkAction::Relative : _learnMode->action();
    }
    links.add(link);
    const QString label = linkTargetLabel(link.target);
    _learnMode->learned(axisTaken);
    statusBar()->showMessage(tr("%1 → %2").arg(trigger.text(), label));
    // A control gives its position at once: the setting follows from the first message.
    if (link.action == LinkAction::Follow)
      applyMidiLink(mappingManager->linkWritableSetting(link.target), link.action, message);
    return;
  }

  // While learning keys, nothing acts.
  if (_learnMode->isLearning(LinkTrigger::Key))
    return;

  const int index = links.indexOf(trigger);
  if (index < 0)
  {
    if (_learnMode->isActive() && offered)
      statusBar()->showMessage(tr("Click a control outlined in blue first, then move %1.").arg(trigger.text()));
    return;
  }
  // A link to a deleted element does nothing, until the deletion is undone, nor a link to a
  // shape that is locked or in performance mode.
  const Link& link = links.links().at(index);
  if (applyMidiLink(mappingManager->linkWritableSetting(link.target), link.action, message,
                    link.target.component, previousValue)
      && _linksWindow->isVisible())
    _linksWindow->flash(index);
}

void MainWindow::applyLink(int index)
{
  const LinkTable& links = mappingManager->links();
  if (index < 0 || index >= links.count())
    return;
  // A link to a deleted element does nothing, until the deletion is undone, nor a link to a
  // shape that is locked or in performance mode.
  const Link& link = links.links().at(index);
  if (!applyLinkAction(mappingManager->linkWritableSetting(link.target), link.action, link.target.component))
    return;
  // The list of the links shows which one acted.
  if (_linksWindow->isVisible())
    _linksWindow->flash(index);
}

void MainWindow::refreshLinksWindow()
{
  if (_linksWindow && _linksWindow->isVisible())
    _linksWindow->refresh();
}

QString MainWindow::linkTargetLabel(const LinkTarget& target) const
{
  const Element::ptr element = mappingManager->linkTargetElement(target);
  const Setting* setting = mappingManager->linkTargetSetting(target);
  // A setting of the project, such as the performance mode, is named alone.
  if (target.element == LinkTarget::ProjectElement && setting)
    return linkSettingLabel(target, setting);
  if (!element || !setting)
    return target.describe();
  return tr("%1: %2").arg(element->getName(), linkSettingLabel(target, setting));
}

void MainWindow::updateStatusBar()
{
  updateMouseCoordinates();
  currentMessageLabel->setText(statusBar()->currentMessage());
  sourceZoomLabel->setText(tr("Input Editor: %1%").arg(qRound(sourceCanvas->getRelativeZoom() * 100)));
  destinationZoomLabel->setText(tr("Output Editor: %1%").arg(qRound(destinationCanvas->getRelativeZoom() * 100)));
  lastActionLabel->setText(undoStack->text(undoStack->count() - 1));
}

void MainWindow::updateMouseCoordinates()
{
  // Position of the mouse in the output: pixels from its top left corner.
  // The output covers everything else when it is displayed.
  const QList<MapperGLCanvas*> canvases = { outputWindow->getCanvas(), destinationCanvas };
  for (const MapperGLCanvas* canvas : canvases)
  {
    const QPoint position = canvas->viewport()->mapFromGlobal(QCursor::pos());
    if (canvas->isVisible() && canvas->viewport()->rect().contains(position))
    {
      const QPoint outputPosition = canvas->mapToScene(position).toPoint();
      mousePosLabel->setText(QString("Mouse coordinate:   X %1   Y %2").arg(outputPosition.x()).arg(outputPosition.y()));
      return;
    }
  }
  mousePosLabel->setText(""); // The mouse is elsewhere.
}

void MainWindow::showMenuBar(bool shown)
{
  _showMenuBar = shown;

#ifdef Q_OS_MACOS // On Mac OS X
  // Do nothing
#endif
#ifdef Q_OS_LINUX // On Linux
  QString currentDesktop = QString(getenv("XDG_CURRENT_DESKTOP")).toLower();
  if (currentDesktop != "unity")
    menuBar()->setVisible(shown);
#endif
#ifdef Q_OS_WIN32 // On Windows
    menuBar()->setVisible(shown);
#endif
}

/**
 * Called when the user wants to delete an item.
 *
 * Deletes either a Source or a Mapping.
 */
void MainWindow::deleteItem()
{
  bool isLayerTabSelected = (layerSplitter == contentTab->currentWidget());
  bool isSourceTabSelected = (sourceSplitter == contentTab->currentWidget());

  if (currentSelectedItem)
  {
    if (isLayerTabSelected) //currentSelectedItem->listWidget() == layerList)
    {
      // Delete mapping.
      undoStack->push(new DeleteLayerCommand(this, getCurrentLayerId()));
      //currentSelectedItem = NULL;
    }
    else if (isSourceTabSelected) //currentSelectedItem->listWidget() == sourceList)
    {
      // Delete source.
      undoStack->push(new RemoveSourceCommand(this, getItemId(*sourceList->currentItem())));
      //currentSelectedItem = NULL;
    }
    else
    {
      qCritical() << "Selected item neither a mapping nor a source." << Qt::endl;
    }
  }
}

void MainWindow::duplicateLayerItem()
{
  if (currentSelectedIndex.isValid())
  {
    duplicateLayer(currentLayerItemId());
  }
  else
  {
    qCritical() << "No selected mapping" << Qt::endl;
  }
}

void MainWindow::deleteLayerItem()
{
  if (_currentGroupId != NULL_UID)
    askToDeleteGroup(_currentGroupId);
  else if (hasCurrentLayer())
  {
    undoStack->push(new DeleteLayerCommand(this, getCurrentLayerId()));
  }
  else
  {
    qCritical() << "No selected mapping" << Qt::endl;
  }
}

void MainWindow::renameLayerItem()
{
  // Set current item editable and rename it
  QModelIndex index = layerList->currentIndex();
  // Used by context menu
  layerList->edit(index);
  // Switch to mapping tab.
  contentTab->setCurrentWidget(layerSplitter);
}

void MainWindow::setLayerItemLocked(bool locked)
{
  setLayerLocked(currentLayerItemId(), locked);
}

void MainWindow::setLayerItemHide(bool hide)
{
  setLayerVisible(currentLayerItemId(), !hide);
}

void MainWindow::setLayerItemSolo(bool solo)
{
  setLayerSolo(currentLayerItemId(), solo);
}

void MainWindow::loadLayerMedia()
{
  QAction *action = qobject_cast<QAction *>(sender());
  Source::ptr media;
  uid currentLayerId = getCurrentLayer()->getId();

  if (action) {
    if (action->data().toString() == "import-new-media") {
      // Due to the fact that we can't assign a media/source without adding a mesh
      importMedia();
      addMesh(); // Creating a temporary mesh
      media = mappingManager->getSourceById(currentSourceId); // The last imported video is current ID
      deleteLayer(getCurrentLayer()->getId()); // Delete the temporary mesh
      setCurrentLayer(currentLayerId); // Set the previous selected layer as the current
    } else {
      media = mappingManager->getSourceById(action->data().toInt());
    }

    if (media && media != getCurrentLayer()->getSource() &&
        getCurrentLayer()->sourceIsCompatible(media)) {
      // Change layer source
      getCurrentLayer()->setSource(media);
    }
  }
}

MapperGLCanvas* MainWindow::transformTargetCanvas() const
{
  return _transformInInputView ? sourceCanvas : destinationCanvas;
}

MapperGLCanvas* MainWindow::editedCanvas() const
{
  MapperGLCanvas* output = outputWindow->getCanvas();
  return output->hasFocus() ? output : transformTargetCanvas();
}

void MainWindow::chooseVertexWith(const std::function<void(MapperGLCanvas*)>& choose)
{
  MapperGLCanvas* canvas = editedCanvas();
  choose(canvas);
  // The arrows then move the vertex chosen.
  if (canvas->hasActiveVertex())
    canvas->setFocus(Qt::ShortcutFocusReason);
}

void MainWindow::stickVertexTowards(MapperGLCanvas* canvas, const QPointF& direction)
{
  switch (canvas->stickVertexTowards(direction))
  {
  case MapperGLCanvas::StickResult::Moved:
  case MapperGLCanvas::StickResult::NoVertexSelected:
    break;
  case MapperGLCanvas::StickResult::NothingToStickTo:
    statusBar()->showMessage(tr("No visible layer has a vertex on that side this one can stick to."), STATUS_MESSAGE_MS);
    break;
  case MapperGLCanvas::StickResult::Locked:
    statusBar()->showMessage(tr("The layer is locked: its vertices do not move."), STATUS_MESSAGE_MS);
    break;
  }
}

bool MainWindow::displaysVertexNumbers() const
{
  return _displayVertexNumbers && !mappingManager->isPerformanceMode();
}

QList<QAction*> MainWindow::vertexActions() const
{
  return QList<QAction*>{ nextVertexAction, previousVertexAction };
}

void MainWindow::createShapeActions()
{
  // The modes of the handle. A click on the handle goes to the next one too.
  handleModeMenu = new QMenu(tr("Handle"), this);
  QActionGroup* modes = new QActionGroup(this);
  const QList<QPair<HandleMode, QString>> names = {
    { HandleMode::Free, tr("Rotate and Scale") },
    { HandleMode::Rotate, tr("Rotate Only") },
    { HandleMode::Scale, tr("Scale Only") }
  };
  for (const auto& [mode, name] : names)
  {
    QAction* action = modes->addAction(name);
    action->setCheckable(true);
    action->setChecked(mode == _handleModeChoice->mode());
    connect(action, &QAction::triggered, this, [this, mode = mode]() { _handleModeChoice->setMode(mode); });
    connect(_handleModeChoice, &HandleModeChoice::modeChanged, action, [this, action, mode = mode]() {
      action->setChecked(_handleModeChoice->mode() == mode);
    });
    handleModeActions << action;
    handleModeMenu->addAction(action);
  }
  nextHandleModeAction = new QAction(tr("Next Handle Mode"), this);
  nextHandleModeAction->setShortcut(Qt::CTRL | Qt::SHIFT | Qt::Key_T);
  nextHandleModeAction->setShortcutContext(Qt::ApplicationShortcut);
  nextHandleModeAction->setToolTip(tr("Go to the next mode of the handle of the selected layer, as a click on it does"));
  addAction(nextHandleModeAction);
  connect(nextHandleModeAction, &QAction::triggered, _handleModeChoice, &HandleModeChoice::goToNext);
  handleModeMenu->addSeparator();
  handleModeMenu->addAction(nextHandleModeAction);

  // Choosing a vertex. Tab is a key of the editors, not a shortcut, which would take it from the
  // whole window: the menu only shows it.
  verticesMenu = new QMenu(tr("Vertices"), this);
  const QString tab = QKeySequence(Qt::Key_Tab).toString(QKeySequence::NativeText);
  const QString shiftTab = QKeySequence(Qt::SHIFT | Qt::Key_Tab).toString(QKeySequence::NativeText);
  nextVertexAction = new QAction(tr("Next Vertex") + QLatin1Char('\t') + tab, this);
  connect(nextVertexAction, &QAction::triggered, this, [this]() {
    chooseVertexWith([](MapperGLCanvas* canvas) { canvas->chooseNextVertex(true); });
  });
  previousVertexAction = new QAction(tr("Previous Vertex") + QLatin1Char('\t') + shiftTab, this);
  connect(previousVertexAction, &QAction::triggered, this, [this]() {
    chooseVertexWith([](MapperGLCanvas* canvas) { canvas->chooseNextVertex(false); });
  });
  verticesMenu->addAction(nextVertexAction);
  verticesMenu->addAction(previousVertexAction);

  for (QAction* action : vertexActions())
    action->setEnabled(false);
}

void MainWindow::updateTransformTarget(QWidget* now)
{
  // Ignore focus moving to nowhere or into a menu: the command that follows
  // still belongs to the view the user was working in.
  if (now == nullptr || qobject_cast<QMenu*>(now) != nullptr
      || (now->window()->windowFlags() & Qt::Popup) == Qt::Popup)
    return;

  // Walk up from the focused widget rather than dereferencing sourceCanvas:
  // focus also moves while the window's children are being destroyed.
  bool inInputView = false;
  for (QWidget* widget = now; widget != nullptr; widget = widget->parentWidget())
  {
    if (widget == sourceCanvas)
    {
      inInputView = true;
      break;
    }
  }
  _transformInInputView = inInputView;
}

void MainWindow::transformActionLayerItem()
{
  QAction *actionSender = qobject_cast<QAction *>(sender());

  // In the output view the commands move the shape; in the input view they
  // turn the image inside the shape (see FlipShapeCommand).
  MapperGLCanvas* canvas = transformTargetCanvas();
  if (canvas->getCurrentShape().isNull())
    return; // e.g. a color layer has no input shape.

  if (actionSender == layerRotate90CWAction) {
    undoStack->push(new RotateShapeCommand(canvas, MShape::Rotate90CW));
  }
  else if (actionSender == layerRotate90CCWAction) {
    undoStack->push(new RotateShapeCommand(canvas, MShape::Rotate90CCW));
  }
  else if (actionSender == layerRotate180Action) {
    undoStack->push(new RotateShapeCommand(canvas, MShape::Rotate180));
  }
  else if (actionSender == layerHorizontalFlipAction) {
    undoStack->push(new FlipShapeCommand(canvas, MShape::Horizontal));
  }
  else if (actionSender == layerVerticalFlipAction) {
    undoStack->push(new FlipShapeCommand(canvas, MShape::Vertical));
  }
}

void MainWindow::reorderLayerItem()
{
  QAction *actionSender = qobject_cast<QAction *>(sender());

  if (actionSender == layerRaiseAction) {
    undoStack->push(new MoveLayerCommand(*mappingManager, getCurrentLayerId(), MM::Raise));
  }
  else if (actionSender == layerLowerAction) {
    undoStack->push(new MoveLayerCommand(*mappingManager, getCurrentLayerId(), MM::Lower));
  }
  else if (actionSender == layerRaiseToTopAction) {
    undoStack->push(new MoveLayerCommand(*mappingManager, getCurrentLayerId(), MM::Top));
  }
  else if (actionSender == layerLowerToBottomAction) {
    undoStack->push(new MoveLayerCommand(*mappingManager, getCurrentLayerId(), MM::Bottom));
  }
}

void MainWindow::renameLayer(uid layerId, const QString &name)
{
  Layer::ptr layer = mappingManager->getLayerById(layerId);
  Q_CHECK_PTR(layer);

  if (!layer.isNull()) {
    QModelIndex index = layerListModel->getIndexFromId(layerId);
    layerListModel->setData(index, name, Qt::EditRole);
    layer->setName(name);
  }
}

//void MainWindow::layerListEditEnd(QWidget *editor)
//{
//  QString name = reinterpret_cast<QLineEdit*>(editor)->text();
//  renameMapping(getItemId(*layerList->currentItem()), name);
//}

void MainWindow::deleteSourceItem()
{
  if(hasCurrentSource())
  {
    undoStack->push(new RemoveSourceCommand(this, getCurrentSourceId()));
  }
  else
  {
    qCritical() << "No selected source" << Qt::endl;
  }
}

void MainWindow::renameSourceItem()
{
  // Set current item editable and rename it
  QTreeWidgetItem* item = sourceList->currentItem();
  if (!item)
    return;
  item->setFlags(item->flags() | Qt::ItemIsEditable);
  // Used by context menu
  sourceList->editItem(item, 0);
  // Switch to source tab
  contentTab->setCurrentWidget(sourceSplitter);
}

void MainWindow::renameSource(uid sourceId, const QString &name)
{
  Source::ptr source = mappingManager->getSourceById(sourceId);
  Q_CHECK_PTR(source);
  if (!source.isNull()) {
    source->setName(name);
  }
}

void MainWindow::sourceListEditEnd(QWidget *editor)
{
  QString name = reinterpret_cast<QLineEdit*>(editor)->text();
  renameSource(getItemId(*sourceList->currentItem()), name);
}

void MainWindow::openRecentFile()
{
  QAction *action = qobject_cast<QAction *>(sender());
  // Offer to save the changes first, as open() does.
  if (action && okToContinue())
    openProjectFile(action->data().toString());
}

void MainWindow::openRecentVideo()
{
  QAction *action = qobject_cast<QAction *>(sender());
  if (action)
    importMediaFile(action->data().toString(), false);
}

bool MainWindow::clearProject()
{
  // The settings chosen for learning belong to the project.
  _learnMode->stop();

  // So does the history: undoing after an opening would act on the new project
  // with the commands of the former one.
  undoStack->clear();

  // Disconnect signals to avoid problems when clearning layerList and sourceList.
  disconnectProjectWidgets();

  // Clear current source / mapping.
  removeCurrentSource();
  removeCurrentLayer();

  // Empty list widgets.
  layerListModel->clear();
  removeGroupInspectors(true);
  sourceList->clear();

  // Clear property panel.
  _layerEffectInspector->clearEffect();
  _sourceEffectInspector->clearEffect();
  for (int i=layerPropertyPanel->count()-1; i>=0; i--)
    layerPropertyPanel->removeWidget(layerPropertyPanel->widget(i));

  // Disable property panel.
  layerPropertyPanel->setDisabled(true);

  // Clear list of layerGuis.
  layerGuis.clear();

  // Clear list of source guis.
  sourceGuis.clear();

  // Clear model.
  mappingManager->clearAll();
  setOutputResolution(defaultOutputResolution());

  // The scene seen from the projector, and the faces found in it, belong to the room of this project.
  clearAutoMappingImage();
  _autoMappingLayers.clear();

  // Refresh GL canvases to clear them out.
  sourceCanvas->redraw();
  destinationCanvas->redraw();

  // Reconnect everything.
  connectProjectWidgets();

  // Window was modified.
  windowModified();

  return true;
}

uid MainWindow::createMediaSource(uid sourceId, QString uri, float x, float y,
                                 bool isImage, VideoType type, double rate)
{
  // Cannot create image with already existing id.
  if (Source::getUidAllocator().exists(sourceId))
    return NULL_UID;

  else
  {
    Texture* tex = nullptr;
    if (isImage)
      tex = new Image(uri, sourceId);
    else if (type == VIDEO_WEBCAM)
      tex = new Camera(uri, rate, sourceId);
    else
      tex = new Video(uri, type, rate, sourceId);

    // Create new image with corresponding ID.
    tex->setPosition(x, y);

    // Add it to the manager.
    Source::ptr source(tex);

    if (type == VIDEO_WEBCAM) {
      source->setName(tex->getCameraNameFromUri(uri));
    } else {
      source->setName(strippedName(uri));
    }

    // Add source to model and return its uid.
    uid id = mappingManager->addSource(source);

    // Add source widget item.
    undoStack->push(new AddSourceCommand(this, id, source->getIcon(), source->getName()));
    return id;
  }
}

uid MainWindow::createSyphonSource(uid sourceId, const QString& serverUUID,
                                   const QString& serverName, const QString& appName)
{
#ifdef Q_OS_MAC
  // Cannot create a source with an already existing id.
  if (Source::getUidAllocator().exists(sourceId))
    return NULL_UID;

  Syphon* syph = new Syphon(sourceId);
  syph->connectToServer(serverUUID, serverName, appName);

  Source::ptr source(syph);

  // Default name: the server's description, falling back to a numbered
  // "Syphon N" when created unbound or when the name is already taken.
  SyphonServerDescription desc;
  desc.uuid = serverUUID;
  desc.name = serverName;
  desc.appName = appName;
  const QString base = desc.isEmpty() ? QString("Syphon") : desc.displayName();
  source->setName(mappingManager->generateUniqueSourceName(base));

  // Add source to model and return its uid.
  uid id = mappingManager->addSource(source);

  // Add source widget item.
  undoStack->push(new AddSourceCommand(this, id, source->getIcon(), source->getName()));

  return id;
#else
  Q_UNUSED(sourceId); Q_UNUSED(serverUUID); Q_UNUSED(serverName); Q_UNUSED(appName);
  return NULL_UID;
#endif
}

uid MainWindow::createMeshTextureLayer(uid layerId,
                                         uid sourceId,
                                         int nColumns, int nRows,
                                         const QVector<QPointF> &src, const QVector<QPointF> &dst)
{
  // Cannot create element with already existing id or element for which no source exists.
  if (Layer::getUidAllocator().exists(layerId) ||
      !Source::getUidAllocator().exists(sourceId) ||
      sourceId == NULL_UID)
    return NULL_UID;

  else
  {
    Source::ptr source = mappingManager->getSourceById(sourceId);
    int nVertices = nColumns * nRows;
    qDebug() << nVertices << " vs " << nColumns << "x" << nRows << " vs " << src.size() << " " << dst.size() << Qt::endl;
    Q_ASSERT(src.size() == nVertices && dst.size() == nVertices);

    MShape::ptr inputMesh( new Mesh(src, nColumns, nRows));
    MShape::ptr outputMesh(new Mesh(dst, nColumns, nRows));

    // Add it to the manager.
    Layer::ptr layer(new TextureLayer(source, outputMesh, inputMesh, layerId));
    uid id = mappingManager->addLayer(layer);

    // Add it to the GUI.
    addLayerItem(layerId);

    // Return the id.
    return id;
  }
}

uid MainWindow::createTriangleTextureLayer(uid layerId,
                                             uid sourceId,
                                             const QVector<QPointF> &src, const QVector<QPointF> &dst)
{
  // Cannot create element with already existing id or element for which no source exists.
  if (Layer::getUidAllocator().exists(layerId) ||
      !Source::getUidAllocator().exists(sourceId) ||
      sourceId == NULL_UID)
    return NULL_UID;

  else
  {
    Source::ptr source = mappingManager->getSourceById(sourceId);
    Q_ASSERT(src.size() == 3 && dst.size() == 3);

    MShape::ptr inputTriangle( new Triangle(src[0], src[1], src[2]));
    MShape::ptr outputTriangle(new Triangle(dst[0], dst[1], dst[2]));

    // Add it to the manager.
    Layer::ptr layer(new TextureLayer(source, outputTriangle, inputTriangle, layerId));
    uid id = mappingManager->addLayer(layer);

    // Add it to the GUI.
    addLayerItem(layerId);

    // Return the id.
    return id;
  }
}

uid MainWindow::createEllipseTextureLayer(uid layerId,
                                            uid sourceId,
                                            const QVector<QPointF> &src, const QVector<QPointF> &dst)
{
  // Cannot create element with already existing id or element for which no source exists.
  if (Layer::getUidAllocator().exists(layerId) ||
      !Source::getUidAllocator().exists(sourceId) ||
      sourceId == NULL_UID)
    return NULL_UID;

  else
  {
    Source::ptr source = mappingManager->getSourceById(sourceId);
    Q_ASSERT(src.size() == 5 && dst.size() == 5);

    MShape::ptr inputEllipse( new Ellipse(src[0], src[1], src[2], src[3], src[4]));
    MShape::ptr outputEllipse(new Ellipse(dst[0], dst[1], dst[2], dst[3], dst[4]));

    // Add it to the manager.
    Layer::ptr layer(new TextureLayer(source, outputEllipse, inputEllipse, layerId));
    uid id = mappingManager->addLayer(layer);

    // Add it to the GUI.
    addLayerItem(layerId);

    // Return the id.
    return id;
  }
}

void MainWindow::setLayerVisible(uid layerId, bool visible)
{
  // Set mapping visibility
  Layer::ptr layer = mappingManager->getLayerById(layerId);

  if (layer.isNull())
  {
    qDebug() << "No such mapping id" << Qt::endl;
  }
  else
  {
    layer->setVisible(visible);
    // Change list item check state
    QModelIndex index = layerListModel->getIndexFromId(layerId);
    layerListModel->setData(index, visible, Qt::CheckStateRole);
    // Update canvases.
    updateCanvases();
  }
}

void MainWindow::setLayerSolo(uid layerId, bool solo)
{
  Layer::ptr layer = mappingManager->getLayerById(layerId);
  if (!layer.isNull()) {
    // Turn this mapping into solo mode
    layer->setSolo(solo);
    // Change list item check state
    QModelIndex index = layerListModel->getIndexFromId(layerId);
    layerListModel->setData(index, solo, LayerTreeModel::SoloRole);
    // Update canvases
    updateCanvases();
  }
}

void MainWindow::setLayerLocked(uid layerId, bool locked)
{
  Layer::ptr layer = mappingManager->getLayerById(layerId);

  if (!layer.isNull()) {
    // Locks the shapes too, unless the group keeps them locked.
    layer->setLocked(locked);
    // Change list item check state
    QModelIndex index = layerListModel->getIndexFromId(layerId);
    layerListModel->setData(index, locked, LayerTreeModel::LockedRole);
    // Update canvases
    updateCanvases();
  }
}

void MainWindow::deleteLayer(uid layerId)
{
  // Cannot delete unexisting mapping.
  if (Layer::getUidAllocator().exists(layerId))
  {
    removeLayerItem(layerId);
  }
}

uid MainWindow::duplicateLayer(uid layerId)
{
  // Clone current Mapping.
  Layer::ptr clonedMappingPtr(mappingManager->getLayerById(layerId)->clone());

  // Get duplicated mapping id
  uid cloneId = mappingManager->addLayer(clonedMappingPtr);

  // Lets the undo-stack handle Undo/Redo the duplication of mapping item.
  undoStack->push(new DuplicateLayerCommand(this, cloneId));
  return cloneId;
}

uid MainWindow::addEffect(LinkTarget::ElementKind element, uid elementId, const QString& typeId, int index)
{
  Element::ptr owner = mappingManager->linkTargetElement(LinkTarget::of(element, elementId, QString()));
  if (owner.isNull())
    return NULL_UID;
  Effect::ptr effect(EffectTypeRegistry::instance().create(typeId, NULL_UID));
  if (effect.isNull())
    return NULL_UID;
  undoStack->push(new AddEffectCommand(this, element, elementId, effect, index));
  return effect->getId();
}

bool MainWindow::removeEffect(LinkTarget::ElementKind element, uid elementId, uid effectId)
{
  Element::ptr owner = mappingManager->linkTargetElement(LinkTarget::of(element, elementId, QString()));
  if (owner.isNull())
    return false;
  const Effect::ptr effect = owner->effectById(effectId);
  if (effect.isNull())
    return false;
  undoStack->push(new RemoveEffectCommand(this, element, elementId, effect, int(owner->effects().indexOf(effect))));
  return true;
}

bool MainWindow::moveEffect(LinkTarget::ElementKind element, uid elementId, uid effectId, int index)
{
  Element::ptr owner = mappingManager->linkTargetElement(LinkTarget::of(element, elementId, QString()));
  if (owner.isNull())
    return false;
  const Effect::ptr effect = owner->effectById(effectId);
  if (effect.isNull())
    return false;
  const int from = int(owner->effects().indexOf(effect));
  const int to = qBound(0, index, int(owner->effects().size()) - 1);
  if (to != from)
    undoStack->push(new MoveEffectCommand(this, element, elementId, effect, to));
  return true;
}

/// Deletes/removes a source and all associated mappigns.
void MainWindow::deleteSource(uid sourceId, bool replace)
{
  // Cannot delete unexisting source.
  if (Source::getUidAllocator().exists(sourceId))
  {
    if (replace == false) {
      int r = QMessageBox::warning(this, tr("MapMap"),
                                   tr("Remove this source and all its associated layers?"),
                                   QMessageBox::Ok | QMessageBox::Cancel);
      if (r == QMessageBox::Ok)
      {
        removeSourceItem(sourceId);
      }
    }
    else
      removeSourceItem(sourceId);
  }
}

void MainWindow::windowModified()
{
  setWindowModified(true);
  _recovery->noteChange();
  updateStatusBar();
  updateLayerActions();
}

void MainWindow::createLayout()
{
  // Create source list: a tree whose rows have no child yet, which looks like a plain list.
  sourceList = new SourceTreeWidget;
  // Named for the stylesheet, which gives it the look of the other lists.
  sourceList->setObjectName(QStringLiteral("sourceList"));
  sourceList->setColumnCount(1);
  sourceList->header()->hide();
  sourceList->setRootIsDecorated(false);
  sourceList->setIndentation(0);
  sourceList->setExpandsOnDoubleClick(false);
  // The icons keep the size they had in a list.
  const int sourceIconSize = sourceList->style()->pixelMetric(QStyle::PM_ListViewIconSize, nullptr, sourceList);
  sourceList->setIconSize(QSize(sourceIconSize, sourceIconSize));
  sourceList->setSelectionMode(QAbstractItemView::SingleSelection);
  sourceList->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
  sourceList->setEffectDropFilter([this](const EffectDrag& drag, LinkTarget::ElementKind element, uid elementId) {
    return canDropEffect(drag, element, elementId);
  });
  sourceList->setMinimumWidth(PAINT_LIST_MINIMUM_HEIGHT);
  // Paints the eye and the cross of the rows of effects.
  sourceItemDelegate = new SourceItemDelegate(sourceList);
  sourceList->setItemDelegate(sourceItemDelegate);

  // Create source panel.
  sourcePropertyPanel = new QStackedWidget;
  sourcePropertyPanel->setDisabled(true);
  sourcePropertyPanel->setMinimumHeight(PAINT_PROPERTY_PANEL_MINIMUM_HEIGHT);

  // The pages of effects, put in the panels when first shown (clearing a project empties them).
  _sourceEffectInspector = new EffectInspector(this);
  _layerEffectInspector = new EffectInspector(this);
  for (EffectInspector* inspector : { _sourceEffectInspector, _layerEffectInspector })
    connect(inspector, &Inspector::edited, this, &MainWindow::windowModified);

  // Create mapping list: a tree, whose rows are the layers.
  layerList = new QTreeView;
  // Named for the stylesheet, which gives it the look of the other lists.
  layerList->setObjectName(QStringLiteral("layerList"));
  // Several layers are selected, with Shift or Ctrl, to be grouped.
  layerList->setSelectionMode(QAbstractItemView::ExtendedSelection);
  layerList->setSelectionBehavior(QAbstractItemView::SelectRows);
  layerList->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
  layerList->setDragEnabled(true);
  layerList->setAcceptDrops(true);
  layerList->setDropIndicatorShown(true);
  // A drag moves; the copy key (Ctrl, or Option on macOS) copies.
  layerList->setDefaultDropAction(Qt::MoveAction);
  layerList->setEditTriggers(QAbstractItemView::DoubleClicked);
  layerList->setMinimumHeight(MAPPING_LIST_MINIMUM_HEIGHT);
  layerList->setContentsMargins(0, 0, 0, 0);
  // Set view delegate
  layerListModel = new LayerTreeModel;
  layerItemDelegate = new LayerItemDelegate;
  layerList->setModel(layerListModel);
  // The model learns what a drag carries before the view asks it where it may go.
  layerList->viewport()->installEventFilter(layerListModel);
  layerListModel->setEffectDropFilter([this](const EffectDrag& drag, LinkTarget::ElementKind element, uid elementId) {
    return canDropEffect(drag, element, elementId);
  });
  layerList->setItemDelegate(layerItemDelegate);
  // The eye and the cross of the rows of effects, in both lists.
  connect(layerListModel, &LayerTreeModel::childSwitchToggled, this,
          [this](LinkTarget::ElementKind element, uid elementId, uid effectId, bool on) {
    setEffectEnabled(element, elementId, effectId, on);
  });
  connect(layerItemDelegate, &LayerItemDelegate::childRemoved, this,
          [this](LinkTarget::ElementKind element, uid elementId, uid effectId) {
    removeEffect(element, elementId, effectId);
  });
  connect(sourceItemDelegate, &SourceItemDelegate::effectSwitchToggled, this, [this](uid sourceId, uid effectId, bool on) {
    setEffectEnabled(LinkTarget::SourceElement, sourceId, effectId, on);
  });
  connect(sourceItemDelegate, &SourceItemDelegate::effectRemoved, this, [this](uid sourceId, uid effectId) {
    removeEffect(LinkTarget::SourceElement, sourceId, effectId);
  });
  // Pimp Mapping table widget
  layerList->header()->hide();
  // The rows of effects are lower than those of layers (see LayerTreeModel).
  layerList->setUniformRowHeights(false);
  layerList->setAllColumnsShowFocus(true);
  // A double click renames a layer; it never folds it.
  layerList->setExpandsOnDoubleClick(false);
  // A group keeps its fold in the project.
  connect(layerList, &QTreeView::expanded, this, [this](const QModelIndex& index) { followLayerRowFold(index, false); });
  connect(layerList, &QTreeView::collapsed, this, [this](const QModelIndex& index) { followLayerRowFold(index, true); });
  // The rows under a layer indent the name, not the eye: their eye stays under that of the layer.
  layerList->setTreePosition(MM::IconAndNameColum);
  layerList->setMouseTracking(true);// Important
  // The eye and the buttons keep their width; the name takes the rest, so that the eye and
  // the buttons stay in view whatever the width of the panel.
  layerList->header()->setStretchLastSection(false);
  layerList->setColumnWidth(MM::HideColumn, MM::MAPPING_LIST_HIDE_COLUMN);
  layerList->setColumnWidth(MM::GroupButtonColum, MM::MAPPING_LIST_BUTTONS_COLUMN);
  layerList->header()->setSectionResizeMode(MM::HideColumn, QHeaderView::Fixed);
  layerList->header()->setSectionResizeMode(MM::IconAndNameColum, QHeaderView::Stretch);
  layerList->header()->setSectionResizeMode(MM::GroupButtonColum, QHeaderView::Fixed);
  // No triangle and no indentation while no row is under a layer: the list looks flat.
  updateLayerTreeDecoration();
  layerList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  layerList->setMinimumWidth(MM::MAPPING_LIST_HIDE_COLUMN + MAPPING_LIST_NAME_MINIMUM_WIDTH
                             + MM::MAPPING_LIST_BUTTONS_COLUMN);

  // Create property panel.
  layerPropertyPanel = new QStackedWidget;
  layerPropertyPanel->setDisabled(true);
  layerPropertyPanel->setMinimumHeight(MAPPING_PROPERTY_PANEL_MINIMUM_HEIGHT);

  // Create canvases.
  sourceCanvas = new MapperGLCanvas(this, false);
  sourceCanvas->setFocusPolicy(Qt::ClickFocus);
  sourceCanvas->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  sourceCanvas->setMinimumSize(CANVAS_MINIMUM_WIDTH, CANVAS_MINIMUM_HEIGHT);

  sourceCanvasToolbar = new MapperGLCanvasToolbar(sourceCanvas);
  sourceCanvasToolbar->setToolbarTitle(tr("Input Editor"));
  QVBoxLayout* sourceLayout = new QVBoxLayout;
  sourceLayout->setContentsMargins(0, 0, 0, 0);
  sourceLayout->setSpacing(0);
  sourcePanel = new QWidget(this);

  sourceLayout->addWidget(sourceCanvas);
  sourceLayout->addWidget(sourceCanvasToolbar, 0, Qt::AlignRight);
  sourcePanel->setLayout(sourceLayout);

  destinationCanvas = new MapperGLCanvas(this, true);
  destinationCanvas->setFocusPolicy(Qt::ClickFocus);
  destinationCanvas->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  destinationCanvas->setMinimumSize(CANVAS_MINIMUM_WIDTH, CANVAS_MINIMUM_HEIGHT);

  destinationCanvasToolbar = new MapperGLCanvasToolbar(destinationCanvas);
  destinationCanvasToolbar->setToolbarTitle(tr("Output Editor"));
  QVBoxLayout* destinationLayout = new QVBoxLayout;
  destinationLayout->setContentsMargins(0, 0, 0, 0);
  destinationLayout->setSpacing(0);
  destinationPanel = new QWidget(this);

  destinationLayout->addWidget(destinationCanvas);
  destinationLayout->addWidget(destinationCanvasToolbar, 0, Qt::AlignRight);
  destinationPanel->setLayout(destinationLayout);

  // Preferences dialog
  _preferenceDialog = new PreferenceDialog(this);

  outputWindow = new OutputGLWindow(this, destinationCanvas);
  // The learned keys act in the output window too, full screen on the projector.
  outputWindow->setProperty(ACCEPTS_LEARNED_KEYS_PROPERTY, true);
  outputWindow->installEventFilter(destinationCanvas);

  // Source scene changed -> change destination.
  connect(sourceCanvas->scene(), &QGraphicsScene::changed, destinationCanvas, &MapperGLCanvas::redraw);

  // Destination scene changed -> change output window.
  connect(destinationCanvas->scene(), &QGraphicsScene::changed, outputWindow->getCanvas(), &MapperGLCanvas::redraw);

  // Output changed -> change destinatioin
  // XXX si je decommente cette ligne alors quand je clique sur ajouter media ca gele...
  //  connect(outputWindow->getCanvas()->scene(), SIGNAL(changed(const QList<QRectF>&)),
  //          destinationCanvas,                  SLOT(updateCanvas()));

  // Create console logging output
  consoleWindow = ConsoleWindow::console();
  consoleWindow->setVisible(false);
  // Create shortcut window
  _shortcutWindow = new ShortcutWindow;
  _shortcutWindow->setVisible(false);

  // Create layout.
  sourceSplitter = new QSplitter(Qt::Vertical);
  sourceSplitter->setChildrenCollapsible(false);
  sourceSplitter->addWidget(sourceList);
  sourceSplitter->addWidget(sourcePropertyPanel);

  layerSplitter = new QSplitter(Qt::Vertical);
  layerSplitter->setChildrenCollapsible(false);
  layerSplitter->addWidget(layerList);
  layerSplitter->addWidget(layerPropertyPanel);

  // Content tab.
  contentTab = new QTabWidget;
  // An effect dragged over the tab of the other list opens it, to be dropped there.
  contentTab->tabBar()->setChangeCurrentOnDrag(true);
  contentTab->tabBar()->setAcceptDrops(true);
  contentTab->addTab(sourceSplitter, QIcon(":/add-video"), tr("Library"));
  contentTab->addTab(layerSplitter, QIcon(":/add-mesh"), tr("Layers"));
  // Delete acts on the selected row of the list shown.
  connect(contentTab, &QTabWidget::currentChanged, this, &MainWindow::updateEffectActions);

  canvasSplitter = new QSplitter(Qt::Vertical);
  canvasSplitter->addWidget(sourcePanel);
  canvasSplitter->addWidget(destinationPanel);

  // Under the editor, a section with tabs, hidden until asked for; the first tab shows the
  // cues of the video chosen.
  bottomPanel = new BottomPanel;
  cuePanel = new CuePanel;
  bottomPanel->addPage(tr("Cues"), cuePanel);
  connect(bottomPanel, &BottomPanel::editorHiddenRequested, this, [this](bool hidden) {
    setPanelsShown(hidden ? PanelsShown::Bottom : PanelsShown::Both);
  });
  connect(bottomPanel, &BottomPanel::hideRequested, this, [this]() { setPanelsShown(PanelsShown::Editor); });
  connect(contentTab, &QTabWidget::currentChanged, this, &MainWindow::updateCuePanel);

  editorSplitter = new QSplitter(Qt::Vertical);
  editorSplitter->setChildrenCollapsible(false);
  editorSplitter->addWidget(canvasSplitter);
  editorSplitter->addWidget(bottomPanel);
  editorSplitter->setStretchFactor(0, 1);
  bottomPanel->hide();

  mainSplitter = new QSplitter(Qt::Horizontal);
  mainSplitter->addWidget(editorSplitter);
  mainSplitter->addWidget(contentTab);

  // The side panel starts at its default width and the canvases take the rest. The splitter
  // has no size yet: it is given the default size of the window, so that the widths below
  // are kept as they are. A width the user chose is restored later, by readSettings().
  contentTab->setMinimumWidth(SIDE_PANEL_MINIMUM_WIDTH);
  mainSplitter->resize(DEFAULT_WIDTH, DEFAULT_HEIGHT);
  mainSplitter->setSizes({ DEFAULT_WIDTH - SIDE_PANEL_DEFAULT_WIDTH, SIDE_PANEL_DEFAULT_WIDTH });

  // Upon resizing window, give some extra stretch expansion to canvasSplitter.
  mainSplitter->setStretchFactor(0, 1);

  // While learning, a banner across the top says so, with a button to stop.
  learnBanner = new QWidget;
  learnBanner->setObjectName(QStringLiteral("learnBanner"));
  learnBanner->setAttribute(Qt::WA_StyledBackground);
  // The button is outlined on the banner, without the dark background of the other tool
  // buttons, on which its dark text could not be read.
  learnBanner->setStyleSheet(QStringLiteral("#learnBanner { background-color: %1; } "
                                            "#learnBanner QLabel, #learnBanner QToolButton { color: %2; font-weight: bold; } "
                                            "#learnBanner QToolButton { background-color: transparent; "
                                            "border: %3px solid %2; border-radius: %4px; padding: %4px %5px; } "
                                            "#learnBanner QToolButton:hover { background-color: %2; color: %1; }")
                             .arg(MM::LEARN_COLOR.name(), MM::DARK_GRAY.name())
                             .arg(LEARN_BANNER_BUTTON_BORDER)
                             .arg(LEARN_BANNER_MARGIN / 2)
                             .arg(LEARN_BANNER_MARGIN));
  QHBoxLayout* bannerLayout = new QHBoxLayout(learnBanner);
  bannerLayout->setContentsMargins(LEARN_BANNER_MARGIN, LEARN_BANNER_MARGIN / 2,
                                   LEARN_BANNER_MARGIN, LEARN_BANNER_MARGIN / 2);
  learnBannerText = new QLabel(learnBanner);
  learnBannerText->setWordWrap(true);
  bannerLayout->addWidget(learnBannerText, 1);
  QToolButton* stopLearning = new QToolButton(learnBanner);
  stopLearning->setText(tr("Stop Learning"));
  stopLearning->setToolTip(tr("Stop learning (Escape)"));
  connect(stopLearning, &QToolButton::clicked, _learnMode, &LearnMode::stop);
  bannerLayout->addWidget(stopLearning);
  learnBanner->setVisible(false);

  // While a free shape is drawn, a banner of the same look says so and gives the gestures.
  drawBanner = new QWidget;
  drawBanner->setObjectName(QStringLiteral("drawBanner"));
  drawBanner->setAttribute(Qt::WA_StyledBackground);
  drawBanner->setStyleSheet(learnBanner->styleSheet().replace(QStringLiteral("#learnBanner"),
                                                              QStringLiteral("#drawBanner")));
  QHBoxLayout* drawBannerLayout = new QHBoxLayout(drawBanner);
  drawBannerLayout->setContentsMargins(LEARN_BANNER_MARGIN, LEARN_BANNER_MARGIN / 2,
                                       LEARN_BANNER_MARGIN, LEARN_BANNER_MARGIN / 2);
  QLabel* drawBannerText = new QLabel(tr("Drawing a free shape in the output editor: click for a corner, drag for a "
                                         "curve, Shift for steps of 45°. Backspace removes the last point; "
                                         "Return, Escape, a double click or a click on the first point finishes."),
                                      drawBanner);
  drawBannerText->setWordWrap(true);
  drawBannerLayout->addWidget(drawBannerText, 1);
  QToolButton* finishDrawing = new QToolButton(drawBanner);
  finishDrawing->setText(tr("Finish"));
  finishDrawing->setToolTip(tr("Finish the shape (Return or Escape)"));
  connect(finishDrawing, &QToolButton::clicked, _freeShapeTool, &FreeShapeTool::finish);
  drawBannerLayout->addWidget(finishDrawing);
  drawBanner->setVisible(false);

  // The banner across the top of the window in performance mode, red whatever the theme.
  performanceBanner = new QWidget;
  performanceBanner->setObjectName(QStringLiteral("performanceBanner"));
  performanceBanner->setAttribute(Qt::WA_StyledBackground);
  performanceBanner->setStyleSheet(QStringLiteral("#performanceBanner { background-color: %1; } "
                                                  "#performanceBanner QLabel { color: %2; font-weight: bold; }")
                                   .arg(MM::PERFORMANCE_COLOR.name(), MM::WHITE.name()));
  QHBoxLayout* performanceLayout = new QHBoxLayout(performanceBanner);
  performanceLayout->setContentsMargins(LEARN_BANNER_MARGIN, LEARN_BANNER_MARGIN / 2,
                                        LEARN_BANNER_MARGIN, LEARN_BANNER_MARGIN / 2);
  performanceBannerText = new QLabel(performanceBanner);
  performanceBannerText->setWordWrap(true);
  performanceLayout->addWidget(performanceBannerText, 1);
  performanceBanner->setVisible(false);

  QWidget* central = new QWidget;
  QVBoxLayout* centralLayout = new QVBoxLayout(central);
  centralLayout->setContentsMargins(0, 0, 0, 0);
  centralLayout->setSpacing(0);
  centralLayout->addWidget(performanceBanner);
  centralLayout->addWidget(learnBanner);
  centralLayout->addWidget(drawBanner);
  centralLayout->addWidget(mainSplitter, 1);

  // Final setups.
  setWindowTitle(tr("MapMap"));
  resize(DEFAULT_WIDTH, DEFAULT_HEIGHT);
  setCentralWidget(central);

  // Connect mapping and source lists signals and slots.
  connectProjectWidgets();

  // Reset focus on main window.
  setFocus();
}

void MainWindow::showWelcomeDialog()
{
  WelcomeDialog dialog(this);
  connect(&dialog, &WelcomeDialog::importMediaRequested, this, &MainWindow::importMedia);
  dialog.exec();
}

void MainWindow::createActions()
{
  // New.
  newAction = new QAction(tr("&New"), this);
  newAction->setIcon(QIcon(":/new"));
  newAction->setShortcut(QKeySequence::New);
  newAction->setToolTip(tr("Create a new project"));
  newAction->setIconVisibleInMenu(false);
  newAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(newAction);
  connect(newAction, &QAction::triggered, this, &MainWindow::newFile);

  // Open.
  openAction = new QAction(tr("&Open…"), this);
  openAction->setIcon(QIcon(":/open"));
  openAction->setShortcut(QKeySequence::Open);
  openAction->setToolTip(tr("Open an existing project"));
  openAction->setIconVisibleInMenu(false);
  openAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(openAction);
  connect(openAction, &QAction::triggered, this, &MainWindow::open);

  // Save.
  saveAction = new QAction(tr("&Save"), this);
  saveAction->setIcon(QIcon(":/save"));
  saveAction->setShortcut(QKeySequence::Save);
  saveAction->setToolTip(tr("Save the project"));
  saveAction->setIconVisibleInMenu(false);
  saveAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(saveAction);
  connect(saveAction, &QAction::triggered, this, &MainWindow::save);

  // Save as.
  saveAsAction = new QAction(tr("Save &As…"), this);
  saveAsAction->setIcon(QIcon(":/save-as"));
  saveAsAction->setShortcut(QKeySequence::SaveAs);
  saveAsAction->setToolTip(tr("Save the project as…"));
  saveAsAction->setIconVisibleInMenu(false);
  saveAsAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(saveAsAction);
  connect(saveAsAction, &QAction::triggered, this, &MainWindow::saveAs);

  // Recents file
  for (int i = 0; i < MaxRecentFiles; i++)
  {
    recentFileActions[i] = new QAction(this);
    recentFileActions[i]->setVisible(false);
    connect(recentFileActions[i], &QAction::triggered, this, &MainWindow::openRecentFile);
  }

  // Recent video
  for (int i = 0; i < MaxRecentVideo; i++)
  {
    recentVideoActions[i] = new QAction(this);
    recentVideoActions[i]->setVisible(false);
    connect(recentVideoActions[i], &QAction::triggered, this, &MainWindow::openRecentVideo);
  }

  // The backup copies of the open project.
  recoverAction = new QAction(tr("Recover a Backup Copy…"), this);
  recoverAction->setToolTip(tr("Open one of the backup copies MapMap made of this project"));
  connect(recoverAction, &QAction::triggered, this, &MainWindow::recoverBackupCopy);

  // Clear recent video list action
  clearRecentFileActions = new QAction(this);
  clearRecentFileActions->setVisible(true);
  connect(clearRecentFileActions, &QAction::triggered, this, &MainWindow::clearRecentFileList);

  // Empty list of recent video action
  emptyRecentVideos = new QAction(tr("No Recents Videos"), this);
  emptyRecentVideos->setEnabled(false);


  // Import Media.
  importMediaAction = new QAction(tr("&Import Media File…"), this);
  importMediaAction->setShortcut(Qt::CTRL | Qt::Key_I);
  importMediaAction->setIcon(QIcon(":/add-video"));
  importMediaAction->setToolTip(tr("Import a video or image file…"));
  importMediaAction->setIconVisibleInMenu(false);
  importMediaAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(importMediaAction);
  connect(importMediaAction, &QAction::triggered, this, &MainWindow::importMedia);

  // Open camera.
  AddCameraAction = new QAction(tr("Open &Camera Device…"), this);
  AddCameraAction->setShortcut(Qt::CTRL | Qt::SHIFT | Qt::Key_C);
  AddCameraAction->setIcon(QIcon(":/add-camera"));
  AddCameraAction->setIconVisibleInMenu(false);
  AddCameraAction->setToolTip(tr("Choose your camera device…"));
  AddCameraAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(AddCameraAction);
  connect(AddCameraAction, &QAction::triggered, this, &MainWindow::openCameraDevice);

  // Add color.
  // Generators, chosen in a menu: in the toolbar, on the File menu.
  addGeneratorAction = new QAction(tr("Add &Generator"), this);
  addGeneratorAction->setIcon(QIcon(":/add-generator"));
  addGeneratorAction->setToolTip(tr("Add a generator"));
  addGeneratorAction->setIconVisibleInMenu(false);

#ifdef Q_OS_MAC
  // Add Syphon source (macOS only).
  addSyphonAction = new QAction(tr("Add &Syphon Source…"), this);
  addSyphonAction->setShortcut(Qt::CTRL | Qt::SHIFT | Qt::Key_Y);
  addSyphonAction->setIcon(QIcon(":/add-syphon"));
  addSyphonAction->setToolTip(tr("Receive live video from another application via Syphon…"));
  addSyphonAction->setIconVisibleInMenu(false);
  addSyphonAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(addSyphonAction);
  connect(addSyphonAction, &QAction::triggered, this, &MainWindow::addSyphon);
#endif

  // Exit/quit.
  exitAction = new QAction(tr("E&xit"), this);
  exitAction->setShortcut(QKeySequence::Quit);
  exitAction->setToolTip(tr("Exit the application"));
  exitAction->setIconVisibleInMenu(false);
  exitAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(exitAction);
  connect(exitAction, &QAction::triggered, this, &QWidget::close);

  // Undo action
  undoAction = undoStack->createUndoAction(this, tr("&Undo"));
  undoAction->setShortcut(QKeySequence::Undo);
  undoAction->setIconVisibleInMenu(false);
  undoAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(undoAction);
  // While a free shape is drawn, Undo removes its last point.
  disconnect(undoAction, &QAction::triggered, undoStack, &QUndoStack::undo);
  connect(undoAction, &QAction::triggered, this, &MainWindow::undo);

  //Redo action
  redoAction = undoStack->createRedoAction(this, tr("&Redo"));
  redoAction->setShortcut(QKeySequence::Redo);
  redoAction->setIconVisibleInMenu(false);
  redoAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(redoAction);

  // About.
  aboutAction = new QAction(tr("&About MapMap"), this);
  aboutAction->setToolTip(tr("Show the application's About box"));
  aboutAction->setIconVisibleInMenu(false);
  aboutAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(aboutAction);
  connect(aboutAction, &QAction::triggered, this, &MainWindow::about);

  // Duplicate.
  duplicateLayerAction = new QAction(tr("Duplicate Layer"), this);
  duplicateLayerAction->setShortcut(Qt::CTRL | Qt::Key_D);
  duplicateLayerAction->setToolTip(tr("Duplicate layer item"));
  duplicateLayerAction->setIconVisibleInMenu(false);
  duplicateLayerAction->setEnabled(false);
  duplicateLayerAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(duplicateLayerAction);
  connect(duplicateLayerAction, &QAction::triggered, this, &MainWindow::duplicateLayerItem);

  // Delete mapping.
  deleteLayerAction = new QAction(tr("Delete Layer"), this);
  deleteLayerAction->setShortcuts(deleteKeys());
  deleteLayerAction->setToolTip(tr("Delete layer item"));
  deleteLayerAction->setIconVisibleInMenu(false);
  deleteLayerAction->setEnabled(false);
  deleteLayerAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(deleteLayerAction);
  connect(deleteLayerAction, &QAction::triggered, this, &MainWindow::deleteLayerItem);

  // Remove the effect whose row is selected; it has the Delete key only meanwhile.
  removeEffectAction = new QAction(tr("Remove Effect"), this);
  removeEffectAction->setToolTip(tr("Remove the selected effect"));
  removeEffectAction->setIconVisibleInMenu(false);
  removeEffectAction->setEnabled(false);
  removeEffectAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(removeEffectAction);
  connect(removeEffectAction, &QAction::triggered, this, &MainWindow::removeSelectedEffect);

  // Move the effect whose row is selected; they have Page Up and Page Down only meanwhile.
  moveEffectUpAction = new QAction(tr("Move Up"), this);
  moveEffectUpAction->setToolTip(tr("Move the selected effect up: it applies earlier"));
  moveEffectUpAction->setIconVisibleInMenu(false);
  moveEffectUpAction->setEnabled(false);
  addAction(moveEffectUpAction);
  connect(moveEffectUpAction, &QAction::triggered, this, &MainWindow::moveSelectedEffectUp);

  // Copy and paste effects, as text in the clipboard.
  copyEffectsAction = new QAction(tr("Copy Effects"), this);
  copyEffectsAction->setToolTip(tr("Copy the selected effect, or the effects of the selected source or layer"));
  copyEffectsAction->setShortcut(QKeySequence::Copy);
  copyEffectsAction->setIconVisibleInMenu(false);
  copyEffectsAction->setEnabled(false);
  addAction(copyEffectsAction);
  connect(copyEffectsAction, &QAction::triggered, this, &MainWindow::copySelectedEffects);

  pasteEffectsAction = new QAction(tr("Paste Effects"), this);
  pasteEffectsAction->setToolTip(tr("Add the copied effects to the selected source or layer"));
  pasteEffectsAction->setShortcut(QKeySequence::Paste);
  pasteEffectsAction->setIconVisibleInMenu(false);
  pasteEffectsAction->setEnabled(false);
  addAction(pasteEffectsAction);
  connect(pasteEffectsAction, &QAction::triggered, this, &MainWindow::pasteEffects);

  moveEffectDownAction = new QAction(tr("Move Down"), this);
  moveEffectDownAction->setToolTip(tr("Move the selected effect down: it applies later"));
  moveEffectDownAction->setIconVisibleInMenu(false);
  moveEffectDownAction->setEnabled(false);
  addAction(moveEffectDownAction);
  connect(moveEffectDownAction, &QAction::triggered, this, &MainWindow::moveSelectedEffectDown);

  // Rename mapping.
  renameLayerAction = new QAction(tr("Rename Layer"), this);
  renameLayerAction->setShortcut(Qt::Key_F2);
  renameLayerAction->setToolTip(tr("Rename layer item"));
  renameLayerAction->setIconVisibleInMenu(false);
  renameLayerAction->setEnabled(false);
  renameLayerAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(renameLayerAction);
  connect(renameLayerAction, &QAction::triggered, this, &MainWindow::renameLayerItem);

  // Lock mapping.
  layerLockedAction = new QAction(tr("Lock Layer"), this);
  layerLockedAction->setToolTip(tr("Lock layer item"));
  layerLockedAction->setIconVisibleInMenu(false);
  layerLockedAction->setCheckable(true);
  layerLockedAction->setChecked(false);
  layerLockedAction->setEnabled(false);
  layerLockedAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(layerLockedAction);
  connect(layerLockedAction, &QAction::triggered, this, &MainWindow::setLayerItemLocked);

  // Hide mapping.
  layerHideAction = new QAction(tr("Hide Layer"), this);
  layerHideAction->setToolTip(tr("Hide layer item"));
  layerHideAction->setIconVisibleInMenu(false);
  layerHideAction->setCheckable(true);
  layerHideAction->setChecked(false);
  layerHideAction->setEnabled(false);
  layerHideAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(layerHideAction);
  connect(layerHideAction, &QAction::triggered, this, &MainWindow::setLayerItemHide);

  // Solo mapping.
  layerSoloAction = new QAction(tr("Solo Layer"), this);
  layerSoloAction->setToolTip(tr("Solo layer item"));
  layerSoloAction->setIconVisibleInMenu(false);
  layerSoloAction->setCheckable(true);
  layerSoloAction->setChecked(false);
  layerSoloAction->setEnabled(false);
  layerSoloAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(layerSoloAction);
  connect(layerSoloAction, &QAction::triggered, this, &MainWindow::setLayerItemSolo);

  // Rotate 90 degrees CW action.
  layerRotate90CWAction = new QAction(tr("Rotate 90° CW"), this);
  layerRotate90CWAction->setShortcut(Qt::CTRL | Qt::SHIFT | Qt::Key_R);
  layerRotate90CWAction->setToolTip(tr("Rotate 90° clockwise. In the input view, rotates the image inside the layer."));
  layerRotate90CWAction->setIconVisibleInMenu(true);
  layerRotate90CWAction->setEnabled(false);
  addAction(layerRotate90CWAction);
  connect(layerRotate90CWAction, &QAction::triggered, this, &MainWindow::transformActionLayerItem);

  // Rotate 90 degrees CCW action.
  layerRotate90CCWAction = new QAction(tr("Rotate 90° CCW"), this);
  layerRotate90CCWAction->setToolTip(tr("Rotate 90° counterclockwise. In the input view, rotates the image inside the layer."));
  layerRotate90CCWAction->setIconVisibleInMenu(true);
  layerRotate90CCWAction->setEnabled(false);
  addAction(layerRotate90CCWAction);
  connect(layerRotate90CCWAction, &QAction::triggered, this, &MainWindow::transformActionLayerItem);

  // Rotate 180 degrees action.
  layerRotate180Action = new QAction(tr("Rotate 180°"), this);
  layerRotate180Action->setToolTip(tr("Rotate 180°. In the input view, rotates the image inside the layer."));
  layerRotate180Action->setIconVisibleInMenu(true);
  layerRotate180Action->setEnabled(false);
  addAction(layerRotate180Action);
  connect(layerRotate180Action, &QAction::triggered, this, &MainWindow::transformActionLayerItem);

  // Horizontal Flip Action
  layerHorizontalFlipAction = new QAction(tr("Flip Horizontally"), this);
  layerHorizontalFlipAction->setShortcut(Qt::CTRL | Qt::SHIFT | Qt::Key_H);
  layerHorizontalFlipAction->setToolTip(tr("Flip horizontally. In the input view, flips the image inside the layer."));
  layerHorizontalFlipAction->setIconVisibleInMenu(true);
  layerHorizontalFlipAction->setEnabled(false);
  addAction(layerHorizontalFlipAction);
  connect(layerHorizontalFlipAction, &QAction::triggered, this, &MainWindow::transformActionLayerItem);

  // Vertical Flip Action
  layerVerticalFlipAction = new QAction(tr("Flip Vertically"), this);
  layerVerticalFlipAction->setShortcut(Qt::CTRL | Qt::SHIFT | Qt::Key_V);
  layerVerticalFlipAction->setToolTip(tr("Flip vertically. In the input view, flips the image inside the layer."));
  layerVerticalFlipAction->setIconVisibleInMenu(true);
  layerVerticalFlipAction->setEnabled(false);
  addAction(layerVerticalFlipAction);
  connect(layerVerticalFlipAction, &QAction::triggered, this, &MainWindow::transformActionLayerItem);

  layerRaiseAction = new QAction(tr("Raise"), this);
  layerRaiseAction->setShortcuts(raiseKeys());
  layerRaiseAction->setToolTip(tr("Raise"));
  layerRaiseAction->setIconVisibleInMenu(true);
  layerRaiseAction->setEnabled(false);
  addAction(layerRaiseAction);
  connect(layerRaiseAction, &QAction::triggered, this, &MainWindow::reorderLayerItem);

  layerLowerAction = new QAction(tr("Lower"), this);
  layerLowerAction->setShortcuts(lowerKeys());
  layerLowerAction->setToolTip(tr("Lower"));
  layerLowerAction->setIconVisibleInMenu(true);
  layerLowerAction->setEnabled(false);
  addAction(layerLowerAction);
  connect(layerLowerAction, &QAction::triggered, this, &MainWindow::reorderLayerItem);

  layerRaiseToTopAction = new QAction(tr("Raise to Top"), this);
  layerRaiseToTopAction->setShortcut(Qt::Key_Home); // bottom = end
  layerRaiseToTopAction->setToolTip(tr("Raise to top"));
  layerRaiseToTopAction->setIconVisibleInMenu(true);
  layerRaiseToTopAction->setEnabled(false);
  addAction(layerRaiseToTopAction);
  connect(layerRaiseToTopAction, &QAction::triggered, this, &MainWindow::reorderLayerItem);

  layerLowerToBottomAction = new QAction(tr("Lower to Bottom"), this);
  layerLowerToBottomAction->setShortcut(Qt::Key_End);
  layerLowerToBottomAction->setToolTip(tr("Lower to bottom"));
  layerLowerToBottomAction->setIconVisibleInMenu(true);
  layerLowerToBottomAction->setEnabled(false);
  addAction(layerLowerToBottomAction);
  connect(layerLowerToBottomAction, &QAction::triggered, this, &MainWindow::reorderLayerItem);

  // Groups.
  groupLayersAction = new QAction(tr("Group", "The command: put the selected layers in a group"), this);
  groupLayersAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_G));
  groupLayersAction->setToolTip(tr("Put the selected layers in a new group"));
  groupLayersAction->setEnabled(false);
  addAction(groupLayersAction);
  connect(groupLayersAction, &QAction::triggered, this, &MainWindow::groupSelectedLayers);

  ungroupLayersAction = new QAction(tr("Ungroup"), this);
  ungroupLayersAction->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_G));
  ungroupLayersAction->setToolTip(tr("Take the layers out of the group, and remove the group"));
  ungroupLayersAction->setEnabled(false);
  addAction(ungroupLayersAction);
  connect(ungroupLayersAction, &QAction::triggered, this, &MainWindow::ungroupLayers);

  newGroupAction = new QAction(tr("New Group"), this);
  newGroupAction->setToolTip(tr("Add a group without layers, to drag layers into"));
  addAction(newGroupAction);
  connect(newGroupAction, &QAction::triggered, this, &MainWindow::addEmptyGroup);

  // Delete source.
  deleteSourceAction = new QAction(tr("Delete Source"), this);
  //deleteSourceAction->setShortcut(tr("CTRL+DEL"));
  deleteSourceAction->setToolTip(tr("Delete source item"));
  deleteSourceAction->setIconVisibleInMenu(false);
  deleteSourceAction->setEnabled(false);
  deleteSourceAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(deleteSourceAction);
  connect(deleteSourceAction, &QAction::triggered, this, &MainWindow::deleteSourceItem);

  // Rename source.
  renameSourceAction = new QAction(tr("Rename Source"), this);
  //renameSourceAction->setShortcut(Qt::Key_F2);
  renameSourceAction->setToolTip(tr("Rename source item"));
  renameSourceAction->setIconVisibleInMenu(false);
  renameSourceAction->setEnabled(false);
  renameSourceAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(renameSourceAction);
  connect(renameSourceAction, &QAction::triggered, this, &MainWindow::renameSourceItem);

  // Import a new media for current layer
  _importLayerMediaAction = new QAction(tr("Import New Media"), this);
  _importLayerMediaAction->setToolTip(tr("Import new media file if not exists on the list"));
  _importLayerMediaAction->setIconVisibleInMenu(false);
  _importLayerMediaAction->setData("import-new-media"); // Important
  connect(_importLayerMediaAction, &QAction::triggered, this, &MainWindow::loadLayerMedia);

  // Preferences...
  preferencesAction = new QAction(tr("&Preferences…"), this);
  //preferencesAction->setIcon(QIcon(":/preferences"));
  preferencesAction->setShortcut(Qt::CTRL | Qt::Key_Comma);
  preferencesAction->setToolTip(tr("Configure preferences…"));
  //preferencesAction->setIconVisibleInMenu(false);
  preferencesAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(preferencesAction);
  // exec() is a private custom override of PreferenceDialog, reachable only via
  // the string-based connection.
  connect(preferencesAction, SIGNAL(triggered()), _preferenceDialog, SLOT(exec()));

  // Add mesh.
  addMeshAction = new QAction(tr("Add &Mesh Layer"), this);
  addMeshAction->setShortcut(Qt::CTRL | Qt::Key_M);
  addMeshAction->setIcon(QIcon(":/add-mesh"));
  addMeshAction->setToolTip(tr("Add mesh layer"));
  addMeshAction->setIconVisibleInMenu(false);
  addMeshAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(addMeshAction);
  connect(addMeshAction, &QAction::triggered, this, &MainWindow::addMesh);
  addMeshAction->setEnabled(false);

  // Add triangle.
  addTriangleAction = new QAction(tr("Add &Triangle Layer"), this);
  addTriangleAction->setShortcut(Qt::CTRL | Qt::Key_T);
  addTriangleAction->setIcon(QIcon(":/add-triangle"));
  addTriangleAction->setToolTip(tr("Add triangle layer"));
  addTriangleAction->setIconVisibleInMenu(false);
  addTriangleAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(addTriangleAction);
  connect(addTriangleAction, &QAction::triggered, this, &MainWindow::addTriangle);
  addTriangleAction->setEnabled(false);

  // Add ellipse.
  addEllipseAction = new QAction(tr("Add &Ellipse Layer"), this);
  addEllipseAction->setShortcut(Qt::CTRL | Qt::Key_E);
  addEllipseAction->setIcon(QIcon(":/add-ellipse"));
  addEllipseAction->setToolTip(tr("Add ellipse layer"));
  addEllipseAction->setIconVisibleInMenu(false);
  addEllipseAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(addEllipseAction);
  connect(addEllipseAction, &QAction::triggered, this, &MainWindow::addEllipse);
  addEllipseAction->setEnabled(false);

  // Add free shape: stays pressed while the shape is drawn, one click per point.
  addFreeShapeAction = new QAction(tr("Add &Free Shape Layer"), this);
  addFreeShapeAction->setIcon(QIcon(":/add-path"));
  addFreeShapeAction->setToolTip(tr("Add free shape layer: click its points in the output editor or the output window"));
  addFreeShapeAction->setIconVisibleInMenu(false);
  addFreeShapeAction->setCheckable(true);
  addFreeShapeAction->setShortcut(Qt::CTRL | Qt::Key_B);
  // Also from the output window, full screen.
  addFreeShapeAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(addFreeShapeAction);
  connect(addFreeShapeAction, &QAction::toggled, this, &MainWindow::triggerFreeShapeDrawing);
  addFreeShapeAction->setEnabled(false);

  // Play.
  const QKeySequence PLAY_PAUSE_KEY_SEQUENCE = Qt::CTRL | Qt::SHIFT | Qt::Key_P;
  playAction = new QAction(tr("Play"), this);
  playAction->setShortcut(PLAY_PAUSE_KEY_SEQUENCE);
  playAction->setIcon(QIcon(":/play"));
  playAction->setToolTip(tr("Play"));
  playAction->setIconVisibleInMenu(false);
  playAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(playAction);
  // Lambdas: triggered(bool) would pass false as updatePlayPauseActions.
  connect(playAction, &QAction::triggered, this, [this] { play(); });
  playAction->setVisible(true);

  // Pause.
  pauseAction = new QAction(tr("Pause"), this);
  pauseAction->setShortcut(PLAY_PAUSE_KEY_SEQUENCE);
  pauseAction->setIcon(QIcon(":/pause"));
  pauseAction->setToolTip(tr("Pause"));
  pauseAction->setIconVisibleInMenu(false);
  pauseAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(pauseAction);
  connect(pauseAction, &QAction::triggered, this, [this] { pause(); });
  pauseAction->setVisible(false);

  // Rewind.
  rewindAction = new QAction(tr("Restart"), this);
  rewindAction->setShortcut(Qt::CTRL | Qt::Key_R);
  rewindAction->setIcon(QIcon(":/rewind"));
  rewindAction->setToolTip(tr("Restart"));
  rewindAction->setIconVisibleInMenu(false);
  rewindAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(rewindAction);
  connect(rewindAction, &QAction::triggered, this, &MainWindow::rewind);

  // Silences all the sound of the project. No shortcut: people learn their own key on the button.
  muteAllSoundAction = new QAction(tr("Mute All Sound"), this);
  muteAllSoundAction->setIcon(QIcon(":/sound"));
  muteAllSoundAction->setIconVisibleInMenu(false);
  muteAllSoundAction->setCheckable(true);
  connect(muteAllSoundAction, &QAction::triggered, this, &MainWindow::triggerMuteAllSound);

  // Blacks out the whole output. No shortcut: people learn their own key on the eye of the zone.
  blackOutAction = new QAction(tr("Black Out the Output"), this);
  blackOutAction->setIcon(QIcon(":/visible-mapping"));
  blackOutAction->setIconVisibleInMenu(false);
  blackOutAction->setCheckable(true);
  connect(blackOutAction, &QAction::triggered, this, &MainWindow::triggerBlackOut);

  // Moves the general opacity and the general volume together.
  linkLevelsAction = new QAction(tr("Link Opacity and Volume"), this);
  linkLevelsAction->setIcon(QIcon(":/link-levels"));
  linkLevelsAction->setIconVisibleInMenu(false);
  linkLevelsAction->setCheckable(true);
  connect(linkLevelsAction, &QAction::triggered, this, &MainWindow::triggerLinkLevels);

  // How the output window is shown: hidden, in a window, or covering a screen.
  outputHiddenAction = new QAction(tr("&Hide Output"), this);
  outputHiddenAction->setCheckable(true);
  connect(outputHiddenAction, &QAction::triggered, this, [this]() { setOutputMode(OutputMode::Hidden); });

  outputWindowAction = new QAction(tr("Output in a &Window"), this);
  outputWindowAction->setShortcut(Qt::CTRL | Qt::SHIFT | Qt::Key_F);
  outputWindowAction->setCheckable(true);
  outputWindowAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(outputWindowAction);
  connect(outputWindowAction, &QAction::triggered, this, [this]() { setOutputMode(OutputMode::Window); });

  outputFillsScreenAction = new QAction(tr("Output &Fills a Screen"), this);
  outputFillsScreenAction->setShortcut(Qt::CTRL | Qt::Key_F);
  outputFillsScreenAction->setCheckable(true);
  outputFillsScreenAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(outputFillsScreenAction);
  connect(outputFillsScreenAction, &QAction::triggered, this, &MainWindow::toggleOutputFillsScreen);

  outputModeGroup = new QActionGroup(this);
  outputModeGroup->addAction(outputHiddenAction);
  outputModeGroup->addAction(outputWindowAction);
  outputModeGroup->addAction(outputFillsScreenAction);
  outputHiddenAction->setChecked(true);

  // The button of the toolbar does what Ctrl+F does; its arrow opens the output menu.
  outputButtonAction = new QAction(tr("Output"), this);
  outputButtonAction->setIcon(QIcon(":/fullscreen"));
  outputButtonAction->setToolTip(tr("Output Fills a Screen (%1). The arrow chooses how and where the output is shown.")
                                 .arg(outputFillsScreenAction->shortcut().toString(QKeySequence::NativeText)));
  outputButtonAction->setCheckable(true);
  connect(outputButtonAction, &QAction::triggered, this, &MainWindow::toggleOutputFillsScreen);

  // The window closed by its button is hidden.
  connect(outputWindow, &OutputGLWindow::closed, this, [this]() { setOutputMode(OutputMode::Hidden); });

  // Follow the screens plugged and unplugged, once Qt has updated its list.
  connect(qApp, &QGuiApplication::screenAdded, this, [this](QScreen* screen) {
    connect(screen, &QScreen::geometryChanged, this, &MainWindow::updateOutputScreens, Qt::UniqueConnection);
    QTimer::singleShot(0, this, &MainWindow::updateOutputScreens);
  });
  connect(qApp, &QGuiApplication::screenRemoved, this, [this](QScreen*) {
    QTimer::singleShot(0, this, &MainWindow::updateOutputScreens);
  });
  for (QScreen* screen : QGuiApplication::screens())
    connect(screen, &QScreen::geometryChanged, this, &MainWindow::updateOutputScreens, Qt::UniqueConnection);
  // Create hiden action for closing output window
  QAction *closeOutput = new QAction(this);
  closeOutput->setShortcut(Qt::Key_Escape);
  closeOutput->setShortcutContext(Qt::ApplicationShortcut);
  addAction(closeOutput);
  connect(closeOutput, &QAction::triggered, this, &MainWindow::exitFullScreen);

  // Toggle display of canvas controls.
  displayControlsAction = new QAction(tr("&Display Controls"), this);
  displayControlsAction->setShortcut(Qt::ALT | Qt::Key_C);
  displayControlsAction->setIcon(QIcon(":/control-points"));
  displayControlsAction->setToolTip(tr("Display canvas controls"));
  displayControlsAction->setIconVisibleInMenu(false);
  displayControlsAction->setCheckable(true);
  displayControlsAction->setChecked(_displayControls);
  displayControlsAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(displayControlsAction);
  // Manage show/hide of canvas controls.
  connect(displayControlsAction, &QAction::toggled, this, &MainWindow::enableDisplayControls);
  connect(displayControlsAction, &QAction::toggled, outputWindow, &OutputGLWindow::setCanvasDisplayCrosshair);

  // Toggle display of canvas controls.
  displaySourceControlsAction = new QAction(tr("&Display Controls of Layers of a Source"), this);
  //displaySourceControlsAction->setShortcut(Qt::ALT | Qt::Key_C);
  displaySourceControlsAction->setIcon(QIcon(":/control-points"));
  displaySourceControlsAction->setToolTip(tr("Display all canvas controls related to current source"));
  displaySourceControlsAction->setIconVisibleInMenu(false);
  displaySourceControlsAction->setCheckable(true);
  displaySourceControlsAction->setChecked(_displaySourceControls);
  displaySourceControlsAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(displaySourceControlsAction);
  // Manage show/hide of canvas controls.
  connect(displaySourceControlsAction, &QAction::toggled, this, &MainWindow::enableDisplaySourceControls);
//  connect(displaySourceControlsAction, SIGNAL(toggled(bool)), outputWindow, SLOT(setDisplayCrosshair(bool)));
  connect(displayControlsAction, &QAction::toggled, displaySourceControlsAction, &QAction::setEnabled);

  // The numbers of the vertices, as Ctrl + 1 to 5 count them.
  displayVertexNumbersAction = new QAction(tr("Vertex &Numbers"), this);
  displayVertexNumbersAction->setToolTip(tr("Show the number of each vertex of the selected layer, in the editors and "
                                            "on the output"));
  displayVertexNumbersAction->setCheckable(true);
  displayVertexNumbersAction->setChecked(_displayVertexNumbers);
  addAction(displayVertexNumbersAction);
  connect(displayVertexNumbersAction, &QAction::toggled, this, [this](bool display) {
    _displayVertexNumbers = display;
    updateCanvases();
  });

  createShapeActions();

  // Toggle sticky vertices
  stickyVerticesAction = new QAction(tr("&Sticky Vertices"), this);
  stickyVerticesAction->setShortcut(Qt::ALT | Qt::Key_S);
  stickyVerticesAction->setIcon(QIcon(":/control-points"));
  stickyVerticesAction->setToolTip(tr("Enable sticky vertices"));
  stickyVerticesAction->setIconVisibleInMenu(false);
  stickyVerticesAction->setCheckable(true);
  stickyVerticesAction->setChecked(_stickyVertices);
  stickyVerticesAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(stickyVerticesAction);
  // Manage sticky vertices
  connect(stickyVerticesAction, &QAction::toggled, this, &MainWindow::enableStickyVertices);

  keyboardLearnAction = new QAction(tr("&Keyboard Learn"), this);
  keyboardLearnAction->setShortcut(Qt::CTRL | Qt::SHIFT | Qt::Key_K);
  keyboardLearnAction->setToolTip(tr("Link keys of the keyboard to settings: click a control, then press a key"));
  keyboardLearnAction->setCheckable(true);
  keyboardLearnAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(keyboardLearnAction);
  connect(keyboardLearnAction, &QAction::toggled, this, &MainWindow::setKeyboardLearning);

  midiLearnAction = new QAction(tr("&MIDI Learn"), this);
  midiLearnAction->setShortcut(Qt::CTRL | Qt::SHIFT | Qt::Key_M);
  midiLearnAction->setToolTip(tr("Link controls and notes of a MIDI device to settings: click a control, then move a MIDI control"));
  midiLearnAction->setCheckable(true);
  midiLearnAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(midiLearnAction);
  connect(midiLearnAction, &QAction::toggled, this, &MainWindow::setMidiLearning);

  learnedKeysActiveAction = new QAction(tr("Learned K&eys Active"), this);
  learnedKeysActiveAction->setShortcut(Qt::CTRL | Qt::ALT | Qt::Key_K);
  learnedKeysActiveAction->setToolTip(tr("Turn the learned keys off while typing for something else, and on again"));
  learnedKeysActiveAction->setCheckable(true);
  learnedKeysActiveAction->setChecked(true);
  learnedKeysActiveAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(learnedKeysActiveAction);
  connect(learnedKeysActiveAction, &QAction::toggled, this, &MainWindow::setLearnedKeysActive);

  displayTestSignalAction = new QAction(tr("Show &Test Signal"), this);
  displayTestSignalAction->setShortcut(Qt::ALT | Qt::Key_T);
  displayTestSignalAction->setIcon(QIcon(":/toggle-test-signal"));
  displayTestSignalAction->setToolTip(tr("Show Test signal"));
  displayTestSignalAction->setIconVisibleInMenu(false);
  displayTestSignalAction->setCheckable(true);
  displayTestSignalAction->setChecked(false);
  displayTestSignalAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(displayTestSignalAction);
  // Manage show/hide of test signal
  connect(displayTestSignalAction, &QAction::toggled, this, &MainWindow::setDisplayTestSignal);
//  connect(displayTestSignalAction, SIGNAL(toggled(bool)), this, SLOT(update()));

#if defined(HAVE_SYPHON) && defined(SYPHON_OUTPUT_EXPERIMENTAL)
  // Publish the output as a Syphon server (opt-in, macOS only).
  // EXPERIMENTAL / DISABLED — see the SYPHON_OUTPUT_EXPERIMENTAL note in src/src.pri.
  publishSyphonOutputAction = new QAction(tr("&Publish Syphon Output"), this);
  publishSyphonOutputAction->setToolTip(tr("Publish the output composition as a Syphon server other apps can receive"));
  publishSyphonOutputAction->setIconVisibleInMenu(false);
  publishSyphonOutputAction->setCheckable(true);
  publishSyphonOutputAction->setChecked(false);
  publishSyphonOutputAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(publishSyphonOutputAction);
  connect(publishSyphonOutputAction, &QAction::toggled, outputWindow, &OutputGLWindow::setSyphonOutputEnabled);
  connect(publishSyphonOutputAction, &QAction::toggled, this, [](bool on) {
    QSettings s; s.setValue("publishSyphonOutput", on);
  });
  // Restore the persisted state (this fires the connections above).
  publishSyphonOutputAction->setChecked(settings.value("publishSyphonOutput", false).toBool());
#endif

  // Toggle display of Undo History
  displayUndoHistoryAction = new QAction(tr("Display &Undo History"), this);
  displayUndoHistoryAction->setShortcut(Qt::ALT | Qt::Key_U);
  displayUndoHistoryAction->setCheckable(true);
  displayUndoHistoryAction->setChecked(_displayUndoStack);
  displayUndoHistoryAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(displayUndoHistoryAction);
  // Manage show/hide of Undo History
  connect(displayUndoHistoryAction, &QAction::toggled, this, &MainWindow::displayUndoHistory);

  // Toggle display of Console output
  openConsoleAction = new QAction(tr("Open Conso&le"), this);
  openConsoleAction->setShortcut(Qt::ALT | Qt::Key_L);
  openConsoleAction->setCheckable(true);
  openConsoleAction->setChecked(false);
  openConsoleAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(openConsoleAction);
  connect(openConsoleAction, &QAction::toggled, consoleWindow, &ConsoleWindow::setVisible);
  // uncheck action when window is closed
  connect(consoleWindow, &ConsoleWindow::windowClosed, openConsoleAction, &QAction::toggle);

  // The list of the links of the project.
  openLinksAction = new QAction(tr("&Links"), this);
  openLinksAction->setToolTip(tr("List the keys linked to settings"));
  addAction(openLinksAction);
  connect(openLinksAction, &QAction::triggered, this, [this]() {
    _linksWindow->show();
    _linksWindow->raise();
    _linksWindow->activateWindow();
  });

  // The automatic mapping with a camera.
  autoMappingAction = new QAction(tr("&Auto-Mapping…"), this);
  autoMappingAction->setToolTip(tr("Film stripes projected on the scene, to see it from the projector"));
  addAction(autoMappingAction);
  connect(autoMappingAction, &QAction::triggered, this, &MainWindow::openAutoMapping);

  showAutoMappingImageAction = new QAction(tr("&Show Auto-Mapping Image"), this);
  showAutoMappingImageAction->setToolTip(tr("Show the scene seen from the projector under the shapes of the output"));
  showAutoMappingImageAction->setCheckable(true);
  showAutoMappingImageAction->setChecked(true);
  showAutoMappingImageAction->setEnabled(false);
  addAction(showAutoMappingImageAction);
  connect(showAutoMappingImageAction, &QAction::toggled, this, &MainWindow::setAutoMappingImageShown);

  clearAutoMappingImageAction = new QAction(tr("&Clear Auto-Mapping Image"), this);
  clearAutoMappingImageAction->setToolTip(tr("Forget the scene seen from the projector"));
  clearAutoMappingImageAction->setEnabled(false);
  addAction(clearAutoMappingImageAction);
  connect(clearAutoMappingImageAction, &QAction::triggered, this, &MainWindow::clearAutoMappingImage);

  // Toggle display of zoom tool buttons
  displayZoomToolAction = new QAction(tr("Display &Zoom Toolbar"), this);
  displayZoomToolAction->setShortcut(Qt::ALT | Qt::Key_Z);
  displayZoomToolAction->setCheckable(true);
  displayZoomToolAction->setChecked(true);
  displayZoomToolAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(displayZoomToolAction);
  connect(displayZoomToolAction, &QAction::toggled, sourceCanvasToolbar, &MapperGLCanvasToolbar::showZoomToolBar);
  connect(displayZoomToolAction, &QAction::toggled, destinationCanvasToolbar, &MapperGLCanvasToolbar::showZoomToolBar);

  // Toggle show/hide menuBar
  showMenuBarAction = new QAction(tr("&Menu Bar"), this);
  showMenuBarAction->setCheckable(true);
  showMenuBarAction->setChecked(_showMenuBar);
  connect(showMenuBarAction, &QAction::toggled, this, &MainWindow::showMenuBar);

  // Perspectives
  // Main perspective (Source + destination)
  mainViewAction = new QAction(tr("Main Layout"), this);
  mainViewAction->setCheckable(true);
  mainViewAction->setChecked(true);
  mainViewAction->setShortcut(Qt::CTRL | Qt::Key_1);
  mainViewAction->setToolTip(tr("Switch to the Main layout."));
  connect(mainViewAction, &QAction::triggered, canvasSplitter->widget(0), &QWidget::setVisible);
  connect(mainViewAction, &QAction::triggered, canvasSplitter->widget(1), &QWidget::setVisible);
  // Source Only
  sourceViewAction = new QAction(tr("Input editor Layout"), this);
  sourceViewAction->setCheckable(true);
  sourceViewAction->setShortcut(Qt::CTRL | Qt::Key_2);
  sourceViewAction->setToolTip(tr("Switch to the Input editor Layout."));
  connect(sourceViewAction, &QAction::triggered, canvasSplitter->widget(0), &QWidget::setVisible);
  connect(sourceViewAction, &QAction::triggered, canvasSplitter->widget(1), &QWidget::setHidden);
  // Destination Only
  destViewAction = new QAction(tr("Output Editor Layout"), this);
  destViewAction->setCheckable(true);
  destViewAction->setShortcut(Qt::CTRL | Qt::Key_3);
  destViewAction->setToolTip(tr("Switch to the Output Editors Layout."));
  connect(destViewAction, &QAction::triggered, canvasSplitter->widget(0), &QWidget::setHidden);
  connect(destViewAction, &QAction::triggered, canvasSplitter->widget(1), &QWidget::setVisible);
  // Groups all actions
  perspectiveActionGroup = new QActionGroup(this);
  perspectiveActionGroup->addAction(mainViewAction);
  perspectiveActionGroup->addAction(sourceViewAction);
  perspectiveActionGroup->addAction(destViewAction);

  // The editor, the bottom section, or both.
  panelsEditorAction = new QAction(tr("Editor"), this);
  panelsEditorAction->setShortcut(Qt::CTRL | Qt::ALT | Qt::Key_1);
  panelsEditorAction->setToolTip(tr("Show the editor and hide the bottom section"));
  panelsBottomAction = new QAction(tr("Bottom Section"), this);
  panelsBottomAction->setShortcut(Qt::CTRL | Qt::ALT | Qt::Key_2);
  panelsBottomAction->setToolTip(tr("Show the bottom section, such as the cues, and hide the editor"));
  panelsBothAction = new QAction(tr("Editor and Bottom Section"), this);
  panelsBothAction->setShortcut(Qt::CTRL | Qt::ALT | Qt::Key_3);
  panelsBothAction->setToolTip(tr("Show the editor, and the bottom section under it"));
  panelsActionGroup = new QActionGroup(this);
  for (QAction* action : { panelsEditorAction, panelsBottomAction, panelsBothAction }) {
    action->setCheckable(true);
    panelsActionGroup->addAction(action);
  }
  panelsEditorAction->setChecked(true);
  connect(panelsEditorAction, &QAction::triggered, this, [this]() { setPanelsShown(PanelsShown::Editor); });
  connect(panelsBottomAction, &QAction::triggered, this, [this]() { setPanelsShown(PanelsShown::Bottom); });
  connect(panelsBothAction, &QAction::triggered, this, [this]() { setPanelsShown(PanelsShown::Both); });

  //Zoom toolbar
  // Zoom In
  zoomInAction = new QAction(tr("Zoom In"), this);
  zoomInAction->setShortcut(QKeySequence::ZoomIn);
  zoomInAction->setToolTip(tr("Zoom In"));
  zoomInAction->setEnabled(false);
  // Lambdas: triggered(bool) would pass false (0) as the number of zoom steps.
  connect(zoomInAction, &QAction::triggered, sourceCanvas, [this] { sourceCanvas->increaseZoomLevel(); });
  connect(zoomInAction, &QAction::triggered, destinationCanvas, [this] { destinationCanvas->increaseZoomLevel(); });
  // Zoom Out
  zoomOutAction = new QAction(tr("Zoom Out"), this);
  zoomOutAction->setShortcut(QKeySequence::ZoomOut);
  zoomOutAction->setToolTip(tr("Zoom Out"));
  zoomOutAction->setEnabled(false);
  connect(zoomOutAction, &QAction::triggered, sourceCanvas, [this] { sourceCanvas->decreaseZoomLevel(); });
  connect(zoomOutAction, &QAction::triggered, destinationCanvas, [this] { destinationCanvas->decreaseZoomLevel(); });
  // Reset zoom
  resetZoomAction = new QAction(tr("Actual Pixels (1:1)"), this);
  resetZoomAction->setToolTip(tr("Show one image pixel per screen pixel"));
  resetZoomAction->setEnabled(false);
  connect(resetZoomAction, &QAction::triggered, sourceCanvas, &MapperGLCanvas::resetZoomLevel);
  connect(resetZoomAction, &QAction::triggered, destinationCanvas, &MapperGLCanvas::resetZoomLevel);
  // Fit to view
  fitToViewAction = new QAction(tr("Fit To View (100%)"), this);
  fitToViewAction->setShortcut(Qt::CTRL | Qt::Key_0);
  fitToViewAction->setToolTip(tr("Show the whole image or output frame"));
  fitToViewAction->setEnabled(false);
  connect(fitToViewAction, &QAction::triggered, sourceCanvas, &MapperGLCanvas::fitShapeToView);
  connect(fitToViewAction, &QAction::triggered, destinationCanvas, &MapperGLCanvas::fitShapeToView);
  // Output resolution
  outputResolutionAction = new QAction(tr("Output &Resolution..."), this);
  outputResolutionAction->setToolTip(tr("Choose the size of the output frame"));
  connect(outputResolutionAction, &QAction::triggered, this, &MainWindow::showOutputResolutionDialog);

  // Helps
  // Bug report
  bugReportAction = new QAction(tr("Report an issue"), this);
  connect(bugReportAction, &QAction::triggered, this, &MainWindow::reportBug);
  // Professional services & custom development by Art Plus Code (sponsor).
  servicesAction = new QAction(tr("Professional services && custom development…"), this);
  servicesAction->setToolTip(tr("Hire Art Plus Code for video mapping installations, custom features, integration and training"));
  connect(servicesAction, &QAction::triggered, this, &MainWindow::professionalServices);
  // Support the project (donations, consolidated on Open Collective).
  donateAction = new QAction(tr("Support the project (donate)…"), this);
  donateAction->setToolTip(tr("Help fund MapMap's ongoing development"));
  connect(donateAction, &QAction::triggered, this, &MainWindow::donate);
  // Documentation
  docAction = new QAction(tr("Documentation"), this);
  connect(docAction, &QAction::triggered, this, &MainWindow::documentation);
  // Send us feedback
  feedbackAction = new QAction(tr("Submit feedback via email"), this);
  connect(feedbackAction, &QAction::triggered, this, &MainWindow::sendFeedback);
  // Keyboard shortcuts
  shortcutAction = new QAction(tr("&Keyboard shortcuts"), this);
  shortcutAction->setShortcut(Qt::CTRL | Qt::Key_K);
  connect(shortcutAction, &QAction::triggered, this, &MainWindow::openShortcutWindow);
  // Welcome / onboarding dialog
  welcomeAction = new QAction(tr("Welcome to %1…").arg(MM::APPLICATION_NAME), this);
  connect(welcomeAction, &QAction::triggered, this, &MainWindow::showWelcomeDialog);

  // Performance mode: one switch, without confirmation (see showPerformanceMode()).
  performanceModeAction = new QAction(tr("&Performance Mode"), this);
  performanceModeAction->setIcon(QIcon(":/performance"));
  performanceModeAction->setIconVisibleInMenu(false);
  performanceModeAction->setShortcut(Qt::CTRL | Qt::SHIFT | Qt::Key_L);
  performanceModeAction->setShortcutContext(Qt::ApplicationShortcut);
  performanceModeAction->setToolTip(tr("Performance Mode (%1): play the show, with the shapes locked and nothing "
                                       "to add or delete")
                                    .arg(performanceModeAction->shortcut().toString(QKeySequence::NativeText)));
  performanceModeAction->setCheckable(true);
  addAction(performanceModeAction);
  connect(performanceModeAction, &QAction::triggered, this, &MainWindow::triggerPerformanceMode);

  // The commands that add, delete, or change the shape of a layer, disabled together in
  // performance mode. In a disabled group, an action stays disabled whatever enables it, and
  // gets its own state back when the group is enabled again: a command added to the window
  // later is kept from the show by being put here, and nowhere else.
  editCommandsGroup = new QActionGroup(this);
  editCommandsGroup->setExclusionPolicy(QActionGroup::ExclusionPolicy::None);
  for (QAction* action : { importMediaAction, AddCameraAction, addGeneratorAction,
                           _importLayerMediaAction, addMeshAction, addTriangleAction, addEllipseAction, addFreeShapeAction,
                           duplicateLayerAction, deleteLayerAction, deleteSourceAction,
                           layerRotate90CWAction, layerRotate90CCWAction, layerRotate180Action,
                           layerHorizontalFlipAction, layerVerticalFlipAction, outputResolutionAction,
                           undoAction, redoAction })
    editCommandsGroup->addAction(action);
  for (QAction* action : vertexActions())
    editCommandsGroup->addAction(action);
#ifdef Q_OS_MAC
  editCommandsGroup->addAction(addSyphonAction);
#endif
  for (QAction* action : recentVideoActions)
    editCommandsGroup->addAction(action);
}

void MainWindow::startFullScreen()
{
  // Remove canvas controls.
  displayControlsAction->setChecked(false);
  // An installation with a single screen starts on its own: nothing to confirm.
  _outputModeGivenAtLaunch = true;
  setOutputMode(OutputMode::Screen);
}

void MainWindow::createMenus()
{
  QMenuBar *menuBar = nullptr;

#ifdef __MACOSX_CORE__
  menuBar = new QMenuBar(0);
  //this->setMenuBar(menuBar);
#else
  menuBar = this->menuBar();
#endif

  // File
  fileMenu = menuBar->addMenu(tr("&File"));
  fileMenu->addAction(newAction);
  fileMenu->addAction(openAction);
  fileMenu->addAction(saveAction);
  fileMenu->addAction(saveAsAction);
  fileMenu->addSeparator();
  fileMenu->addAction(importMediaAction);
  fileMenu->addAction(AddCameraAction);
  // The same menu opens from the generator button of the toolbar.
  addGeneratorMenu = new QMenu(tr("Add &Generator"), this);
  // One item per kind of generator in the registry, in the order they were registered.
  addGeneratorMenu->addActions(makeAddSourceActions(SourceTypeInfo::Generator, this,
                                                    [this](const QString& typeId) { addSourceOfType(typeId); }));
  addGeneratorAction->setMenu(addGeneratorMenu);
  fileMenu->addAction(addGeneratorAction);
#ifdef Q_OS_MAC
  fileMenu->addAction(addSyphonAction);
#endif

  // Recent file separator
  separatorAction = fileMenu->addSeparator();
  recentFileMenu = fileMenu->addMenu(tr("Open Recents Projects"));
  for (int i = 0; i < MaxRecentFiles; ++i) {
    recentFileMenu->addAction(recentFileActions[i]);
  }
  recentFileMenu->addAction(clearRecentFileActions);
  fileMenu->addAction(recoverAction);

  // Recent import video
  recentVideoMenu = fileMenu->addMenu(tr("Open Recents Videos"));
  recentVideoMenu->addAction(emptyRecentVideos);
  for (int i = 0; i < MaxRecentVideo; ++i) {
    recentVideoMenu->addAction(recentVideoActions[i]);
  }

  // Exit
  fileMenu->addSeparator();
  fileMenu->addAction(exitAction);

  // Edit.
  editMenu = menuBar->addMenu(tr("&Edit"));
  // Undo & Redo menu
  editMenu->addAction(undoAction);
  editMenu->addAction(redoAction);
  editMenu->addSeparator();
  // Source canvas menu
  editMenu->addAction(deleteSourceAction);
  editMenu->addAction(renameSourceAction);
  editMenu->addSeparator();
  // Destination canvas menu
  editMenu->addAction(duplicateLayerAction);
  editMenu->addAction(deleteLayerAction);
  editMenu->addAction(renameLayerAction);
  editMenu->addAction(removeEffectAction);
  editMenu->addAction(copyEffectsAction);
  editMenu->addAction(pasteEffectsAction);
  editMenu->addSeparator();
  editMenu->addAction(layerRaiseAction);
  editMenu->addAction(layerLowerAction);
  editMenu->addAction(layerRaiseToTopAction);
  editMenu->addAction(layerLowerToBottomAction);
  editMenu->addSeparator();
  editMenu->addAction(groupLayersAction);
  editMenu->addAction(ungroupLayersAction);
  editMenu->addAction(newGroupAction);
  editMenu->addSeparator();
  editMenu->addAction(layerRotate90CWAction);
  editMenu->addAction(layerRotate90CCWAction);
  editMenu->addAction(layerRotate180Action);
  editMenu->addSeparator();
  editMenu->addAction(layerHorizontalFlipAction);
  editMenu->addAction(layerVerticalFlipAction);
  editMenu->addMenu(handleModeMenu);
  editMenu->addSeparator();

  editMenu->addAction(layerLockedAction);
  editMenu->addAction(layerHideAction);
  editMenu->addAction(layerSoloAction);
  editMenu->addSeparator();

  // Vertices
  editMenu->addMenu(verticesMenu);
  editMenu->addAction(stickyVerticesAction);
  editMenu->addSeparator();
  editMenu->addAction(keyboardLearnAction);
  editMenu->addAction(midiLearnAction);
  editMenu->addAction(learnedKeysActiveAction);
  editMenu->addSeparator();
  // Preferences
  editMenu->addAction(preferencesAction);

  // View.
  viewMenu = menuBar->addMenu(tr("&View"));

  viewMenu->addAction(zoomInAction);
  viewMenu->addAction(zoomOutAction);
  viewMenu->addAction(resetZoomAction);
  viewMenu->addAction(fitToViewAction);
  viewMenu->addSeparator();
  viewMenu->addAction(performanceModeAction);
  viewMenu->addSeparator();
  outputMenu = viewMenu->addMenu(tr("&Output"));
  outputMenu->addAction(outputHiddenAction);
  outputMenu->addAction(outputWindowAction);
  outputMenu->addAction(outputFillsScreenAction);
  outputMenu->addSeparator();
  // The screens are added by updateOutputScreens().
  outputButtonAction->setMenu(outputMenu);
  viewMenu->addAction(displayTestSignalAction);
#if defined(HAVE_SYPHON) && defined(SYPHON_OUTPUT_EXPERIMENTAL)
  viewMenu->addAction(publishSyphonOutputAction);
#endif
  viewMenu->addAction(displayControlsAction);
  viewMenu->addAction(displaySourceControlsAction);
  viewMenu->addAction(displayVertexNumbersAction);
  viewMenu->addAction(outputResolutionAction);
  viewMenu->addSeparator();
  // Playback.
  viewMenu->addAction(playAction);
  viewMenu->addAction(pauseAction);
  viewMenu->addAction(rewindAction);
  viewMenu->addAction(muteAllSoundAction);
  viewMenu->addAction(blackOutAction);
  viewMenu->addAction(linkLevelsAction);

  // Tools
  toolsMenu = menuBar->addMenu(tr("&Tools"));
  toolsMenu->addAction(autoMappingAction);
  toolsMenu->addAction(showAutoMappingImageAction);
  toolsMenu->addAction(clearAutoMappingImageAction);

  // Window
  windowMenu = menuBar->addMenu(tr("&Window"));

  // Perspectives
  windowMenu->addAction(mainViewAction);
  windowMenu->addAction(sourceViewAction);
  windowMenu->addAction(destViewAction);
  windowMenu->addSeparator();
  windowMenu->addAction(panelsEditorAction);
  windowMenu->addAction(panelsBottomAction);
  windowMenu->addAction(panelsBothAction);
  windowMenu->addSeparator();

  // Tools.
  windowMenu->addAction(displayUndoHistoryAction);
  windowMenu->addAction(openConsoleAction);
  windowMenu->addAction(openLinksAction);
  windowMenu->addSeparator();

  // Menus/toolbars.
  windowMenu->addAction(displayZoomToolAction);
#ifdef Q_OS_LINUX
  if (QString(getenv("XDG_CURRENT_DESKTOP")).toLower() != "unity")
    windowMenu->addAction(showMenuBarAction);
#endif
#ifdef Q_OS_WIN32
  windowMenu->addAction(showMenuBarAction);
#endif

  // Help.
  helpMenu = menuBar->addMenu(tr("&Help"));
  helpMenu->addAction(welcomeAction);
  helpMenu->addAction(docAction);
  helpMenu->addAction(shortcutAction);
  helpMenu->addSeparator();
  helpMenu->addAction(bugReportAction);
  helpMenu->addAction(feedbackAction);
  helpMenu->addSeparator();
  helpMenu->addAction(servicesAction);
  helpMenu->addAction(donateAction);
  helpMenu->addSeparator();
  helpMenu->addAction(aboutAction);

  //  helpMenu->addAction(aboutQtAction);
}

void MainWindow::createLayerContextMenu()
{
  // Context menu.
  layerContextMenu = new QMenu(this);
  layerContextMenu->installEventFilter(this);

  // First in the menu of a vertex of a free shape; hidden elsewhere.
  removePointAction = layerContextMenu->addAction(tr("Remove Point"));
  removePointAction->setToolTip(tr("Remove this point of the free shape; it keeps three at least"));
  removePointSeparator = layerContextMenu->addSeparator();

  // Add different Action
  layerContextMenu->addAction(duplicateLayerAction);
  layerContextMenu->addAction(deleteLayerAction);
  layerContextMenu->addAction(renameLayerAction);
  // Add a little separator
  layerContextMenu->addSeparator();
  _layerEffectTypesMenu = layerContextMenu->addMenu(tr("Add Effect"));
  layerContextMenu->addAction(copyEffectsAction);
  layerContextMenu->addAction(pasteEffectsAction);
  layerContextMenu->addSeparator();

  // The menu of the row of an effect, in both lists.
  _effectRowMenu = new QMenu(this);
  _effectRowTypesMenu = _effectRowMenu->addMenu(tr("Replace Effect"));
  _effectRowMenu->addAction(moveEffectUpAction);
  _effectRowMenu->addAction(moveEffectDownAction);
  _effectRowMenu->addSeparator();
  _effectRowMenu->addAction(copyEffectsAction);
  _effectRowMenu->addAction(pasteEffectsAction);
  _effectRowMenu->addSeparator();
  _effectRowMenu->addAction(removeEffectAction);

  // Create menu for source list
  _changeLayerMediaMenu = layerContextMenu->addMenu(tr("Change Layer Source"));

  // Add another separator
  layerContextMenu->addSeparator();
  layerContextMenu->addAction(layerRaiseAction);
  layerContextMenu->addAction(layerLowerAction);
  layerContextMenu->addAction(layerRaiseToTopAction);
  layerContextMenu->addAction(layerLowerToBottomAction);
  layerContextMenu->addSeparator();
  layerContextMenu->addAction(groupLayersAction);
  layerContextMenu->addAction(ungroupLayersAction);
  layerContextMenu->addAction(newGroupAction);
  layerContextMenu->addSeparator();
  layerContextMenu->addAction(layerRotate90CWAction);
  layerContextMenu->addAction(layerRotate90CCWAction);
  layerContextMenu->addAction(layerRotate180Action);
  layerContextMenu->addSeparator();
  layerContextMenu->addAction(layerHorizontalFlipAction);
  layerContextMenu->addAction(layerVerticalFlipAction);
  layerContextMenu->addMenu(handleModeMenu);

  layerContextMenu->addSeparator();
  layerContextMenu->addAction(layerLockedAction);
  layerContextMenu->addAction(layerHideAction);
  layerContextMenu->addAction(layerSoloAction);

  // Set context menu policy
  layerList->setContextMenuPolicy(Qt::CustomContextMenu);
  destinationCanvas->setContextMenuPolicy(Qt::CustomContextMenu);
  outputWindow->setContextMenuPolicy(Qt::CustomContextMenu);

  // Context Menu Connexions
  connect(layerItemDelegate, &LayerItemDelegate::itemContextMenuRequested, this, &MainWindow::showLayerContextMenu, Qt::QueuedConnection);
  connect(destinationCanvas, &MapperGLCanvas::shapeContextMenuRequested, this, &MainWindow::showLayerContextMenu);
  connect(qApp, &QApplication::focusChanged, this, [this](QWidget*, QWidget* now) { updateTransformTarget(now); });
  connect(outputWindow->getCanvas(), &MapperGLCanvas::shapeContextMenuRequested, this, &MainWindow::showLayerContextMenu);
}

void MainWindow::createSourceContextMenu()
{
  // Source Context Menu
  sourceContextMenu = new QMenu(this);
  sourceContextMenu->installEventFilter(this);

  // Add Actions
  sourceContextMenu->addAction(deleteSourceAction);
  sourceContextMenu->addAction(renameSourceAction);
  sourceContextMenu->addSeparator();
  _sourceEffectTypesMenu = sourceContextMenu->addMenu(tr("Add Effect"));
  sourceContextMenu->addAction(copyEffectsAction);
  sourceContextMenu->addAction(pasteEffectsAction);
  // In the input editor only: the image is turned inside the layer.
  _sourceImageMenu = sourceContextMenu->addMenu(tr("Image in the Layer"));
  for (QAction* action : { layerRotate90CWAction, layerRotate90CCWAction, layerRotate180Action })
    _sourceImageMenu->addAction(action);
  _sourceImageMenu->addSeparator();
  for (QAction* action : { layerHorizontalFlipAction, layerVerticalFlipAction })
    _sourceImageMenu->addAction(action);

  // Define Context policy
  sourceList->setContextMenuPolicy(Qt::CustomContextMenu);
  sourceCanvas->setContextMenuPolicy(Qt::CustomContextMenu);

  // Connexions
  connect(sourceList, &QTreeWidget::customContextMenuRequested, this, &MainWindow::showSourceContextMenu);
  connect(sourceCanvas, &MapperGLCanvas::shapeContextMenuRequested, this, &MainWindow::showSourceContextMenu);
}

void MainWindow::createToolBars()
{
  mainToolBar = addToolBar(tr("&Toolbar"));
  mainToolBar->setMovable(false);
  mainToolBar->addAction(importMediaAction);
  mainToolBar->addAction(AddCameraAction);
  mainToolBar->addAction(addGeneratorAction);
  // A click opens the menu of generators at once.
  if (QToolButton* generatorButton = qobject_cast<QToolButton*>(mainToolBar->widgetForAction(addGeneratorAction)))
    generatorButton->setPopupMode(QToolButton::InstantPopup);
#ifdef Q_OS_MAC
  mainToolBar->addAction(addSyphonAction);
#endif

  mainToolBar->addSeparator();

  mainToolBar->addAction(addMeshAction);
  mainToolBar->addAction(addTriangleAction);
  mainToolBar->addAction(addEllipseAction);
  mainToolBar->addAction(addFreeShapeAction);
  mainToolBar->addSeparator();

  // Highlighted in red in performance mode, outlined while learning (see showPerformanceButton()).
  mainToolBar->addAction(performanceModeAction);
  if (QWidget* performanceButton = mainToolBar->widgetForAction(performanceModeAction))
    performanceButton->setObjectName(QStringLiteral("performanceButton"));
  showPerformanceButton();
  mainToolBar->addSeparator();

  mainToolBar->addAction(outputButtonAction);
  // A click covers the screen; the arrow opens the output menu.
  if (QToolButton* outputButton = qobject_cast<QToolButton*>(mainToolBar->widgetForAction(outputButtonAction)))
    outputButton->setPopupMode(QToolButton::MenuButtonPopup);
  mainToolBar->addAction(displayTestSignalAction);

  // XXX: style hack: dummy expanding widget allows the placement of toolbar at the top right
  // From: http://www.qtcentre.org/threads/9102-QToolbar-setContentsMargins
  QWidget* spacer = new QWidget(mainToolBar);
  spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  mainToolBar->addWidget(spacer);

  // The image and the sound of the whole project, before the playback (see showSound()).
  controlZone = new ControlZone(mainToolBar);
  controlZone->setActions(blackOutAction, muteAllSoundAction, linkLevelsAction);
  // Linked, the image leads the sound; with Shift, it moves alone.
  connect(controlZone->imageSlider(), &LevelSlider::levelMoved, this, [this](double opacity) {
    if (QGuiApplication::keyboardModifiers() & Qt::ShiftModifier)
      mappingManager->setOutputOpacityAlone(opacity);
    else
      mappingManager->setOutputOpacity(opacity);
  });
  connect(controlZone->imageSlider(), &LevelSlider::chosen, this,
          [this] { _learnMode->choose(generalOpacityTarget()); });
  connect(controlZone->soundSlider(), &LevelSlider::levelMoved, this,
          [this](double volume) { mappingManager->setVolume(volume); });
  connect(controlZone->soundSlider(), &LevelSlider::chosen, this,
          [this] { _learnMode->choose(generalVolumeTarget()); });
  mainToolBar->addWidget(controlZone);
  mainToolBar->addSeparator();
  showSound();

  mainToolBar->addAction(playAction);
  mainToolBar->addAction(pauseAction);
  mainToolBar->addAction(rewindAction);

  // Disable toolbar context menu
  mainToolBar->setContextMenuPolicy(Qt::PreventContextMenu);

  // Toggle show/hide of toolbar
  showToolBarAction = mainToolBar->toggleViewAction();
  windowMenu->addAction(showToolBarAction);

  // Add toolbars.
  addToolBar(Qt::TopToolBarArea, mainToolBar);

  // XXX: style hack
  mainToolBar->setStyleSheet("border-bottom: solid 5px #272a36;");
}

QString MainWindow::framesPerSecondText(qreal measured, qreal wanted)
{
  return QStringLiteral("FPS: %1 / %2").arg(measured, 0, 'f', 2).arg(wanted, 0, 'f', 2);
}

void MainWindow::createStatusBar()
{
  // Create canvases zoom level statut
  destinationZoomLabel = new QLabel(statusBar());
  destinationZoomLabel->setFrameStyle(QFrame::Panel | QFrame::Sunken);
  destinationZoomLabel->setContentsMargins(2, 0, 0, 0);
  sourceZoomLabel = new QLabel(statusBar());
  sourceZoomLabel->setFrameStyle(QFrame::Panel | QFrame::Sunken);
  sourceZoomLabel->setContentsMargins(2, 0, 0, 0);
  // last action taking statut
  lastActionLabel = new QLabel(statusBar());
  lastActionLabel->setFrameStyle(QFrame::Panel | QFrame::Sunken);
  lastActionLabel->setContentsMargins(2, 0, 0, 0);
  // Standard message
  currentMessageLabel = new QLabel(statusBar());
  currentMessageLabel->setFrameStyle(QFrame::Panel | QFrame::Sunken);
  currentMessageLabel->setContentsMargins(0, 0, 0, 0);
  // Current location of the mouse
  mousePosLabel = new QLabel(statusBar());
  mousePosLabel->setFrameStyle(QFrame::Panel | QFrame::Sunken);
  mousePosLabel->setContentsMargins(2, 0, 0, 0);
  // FPS. Its text changes each second: its figures all have the same width, and so does the
  // label, the one of its widest text, so that the status bar does not move.
  trueFramesPerSecondsLabel = new QLabel(statusBar());
  trueFramesPerSecondsLabel->setFrameStyle(QFrame::Panel | QFrame::Sunken);
  trueFramesPerSecondsLabel->setContentsMargins(2, 0, 2, 0);
  trueFramesPerSecondsLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
  trueFramesPerSecondsLabel->ensurePolished();
  QFont framesPerSecondFont = trueFramesPerSecondsLabel->font();
#if QT_VERSION >= QT_VERSION_CHECK(6, 7, 0)
  framesPerSecondFont.setFeature(QFont::Tag("tnum"), 1);
#endif
  trueFramesPerSecondsLabel->setFont(framesPerSecondFont);
  {
    const QMargins margins = trueFramesPerSecondsLabel->contentsMargins();
    trueFramesPerSecondsLabel->setFixedWidth(
        QFontMetrics(framesPerSecondFont).horizontalAdvance(framesPerSecondText(888.88, 888.88))
        + margins.left() + margins.right() + 2 * trueFramesPerSecondsLabel->frameWidth());
  }

  // Whether the learned keys act, shown when the project has some.
  learnedKeysLabel = new QLabel(statusBar());
  learnedKeysLabel->setFrameStyle(QFrame::Panel | QFrame::Sunken);
  learnedKeysLabel->setContentsMargins(2, 0, 2, 0);
  connect(&mappingManager->links(), &LinkTable::changed, this, &MainWindow::showLearnedKeysState);

  // "Performance Mode", shown in that mode.
  performanceLabel = new QLabel(tr("Performance Mode"), statusBar());
  performanceLabel->setObjectName(QStringLiteral("performanceLabel"));
  performanceLabel->setStyleSheet(QStringLiteral("#performanceLabel { background-color: %1; color: %2; "
                                                 "font-weight: bold; padding: 0px 6px; }")
                                  .arg(MM::PERFORMANCE_COLOR.name(), MM::WHITE.name()));
  performanceLabel->setVisible(false);
  statusBar()->addPermanentWidget(performanceLabel);

  // "Output blacked out" and "Sound muted", shown while the image or the sound is cut off, in
  // grey: a click gives it back.
  outputBlackLabel = new QLabel(tr("Output blacked out"), statusBar());
  soundMutedLabel = new QLabel(tr("Sound muted"), statusBar());
  for (QLabel* label : { outputBlackLabel, soundMutedLabel })
  {
    label->setObjectName(QStringLiteral("cutOffLabel"));
    label->setStyleSheet(QStringLiteral("#cutOffLabel { background-color: %1; color: %2; "
                                        "font-weight: bold; padding: 0px 6px; }")
                         .arg(MM::SOUND_MUTED_COLOR.name(), MM::WHITE.name()));
    label->setCursor(Qt::PointingHandCursor);
    label->setVisible(false);
    label->installEventFilter(this);
    statusBar()->addPermanentWidget(label);
  }
  showSound();

  // When the latest backup copy was made, or that they are paused.
  recoveryLabel = new QLabel(statusBar());
  recoveryLabel->setFrameStyle(QFrame::Panel | QFrame::Sunken);
  recoveryLabel->setContentsMargins(2, 0, 2, 0);
  recoveryLabel->setVisible(false);
  connect(_recovery, &ProjectRecovery::statusChanged, this, [this] {
    const QString text = _recovery->statusText();
    recoveryLabel->setText(text);
    recoveryLabel->setVisible(!text.isEmpty());
  });

  // Add permanently into the statut bar
  statusBar()->addPermanentWidget(recoveryLabel);
  statusBar()->addPermanentWidget(learnedKeysLabel);
  statusBar()->addPermanentWidget(currentMessageLabel, 5);
  statusBar()->addPermanentWidget(lastActionLabel, 4);
  statusBar()->addPermanentWidget(mousePosLabel, 3);
  statusBar()->addPermanentWidget(sourceZoomLabel, 1);
  statusBar()->addPermanentWidget(destinationZoomLabel, 1);
  statusBar()->addPermanentWidget(trueFramesPerSecondsLabel, 1);

  // Update the status bar
  updateStatusBar();
  showLearnedKeysState();
}

void MainWindow::setLearnedKeysActive(bool active)
{
  _keyLinkFilter->setLinksActive(active);
  showLearnedKeysState();
  statusBar()->showMessage(active ? tr("The learned keys act again.")
                                  : tr("The learned keys are off: they do nothing until turned on again."),
                           LEARNED_KEYS_MESSAGE_MS);
}

void MainWindow::showLearnedKeysState()
{
  const bool active = _keyLinkFilter->linksActive();
  // The MIDI controls always act: only the keys are turned off, for typing.
  bool hasKeys = false;
  for (const Link& link : mappingManager->links().links())
    hasKeys = hasKeys || link.trigger.kind == LinkTrigger::Key;
  learnedKeysLabel->setVisible(hasKeys);
  learnedKeysLabel->setText(active ? tr("Learned keys: on") : tr("Learned keys: off"));
  learnedKeysLabel->setToolTip(tr("Edit > Learned Keys Active (%1) turns them on and off.")
                               .arg(learnedKeysActiveAction->shortcut().toString(QKeySequence::NativeText)));
  // Off, the indicator stands out: a key pressed during the show would do nothing.
  learnedKeysLabel->setStyleSheet(active ? QString() : QStringLiteral("color: %1;").arg(MM::LEARNED_KEYS_OFF_COLOR.name()));
}

void MainWindow::readSettings()
{
  // FIXME: for each setting that is new since the first release in the major version number branch,
  // make sure it exists before reading its value.
  QSettings settings;

  // settings present since 0.1.0:
  restoreGeometry(settings.value("geometry").toByteArray());
  restoreState(settings.value("windowState").toByteArray());

  mainSplitter->restoreState(settings.value("mainSplitter").toByteArray());
  sourceSplitter->restoreState(settings.value("sourceSplitter").toByteArray());
  layerSplitter->restoreState(settings.value("layerSplitter").toByteArray());
  canvasSplitter->restoreState(settings.value("canvasSplitter").toByteArray());
  _bothPanelsSizes.clear();
  for (const QVariant& size : settings.value("bothPanelsSizes").toList())
    _bothPanelsSizes << size.toInt();
  PanelsShown shown = PanelsShown::Editor;
  panelsShownFromName(settings.value("panelsShown").toString(), &shown);
  setPanelsShown(shown);

  // new in 1.0.0: the output window, and the screen it covers (see _restoreOutputMode()).
  outputWindow->setWindowGeometry(settings.value("outputWindowGeometry").toRect());
  _outputScreenIdentity = ScreenIdentity::fromVariant(settings.value("outputScreen"));

  // new in 0.1.2:
  displayControlsAction->setChecked(settings.value("displayControls", MM::DISPLAY_CONTROLS).toBool());
  outputWindow->setCanvasDisplayCrosshair(settings.value("displayControls", MM::DISPLAY_CONTROLS).toBool());
  displayVertexNumbersAction->setChecked(settings.value("displayVertexNumbers", MM::DISPLAY_VERTEX_NUMBERS).toBool());
  oscListeningPort = settings.value("oscListeningPort", MM::DEFAULT_OSC_PORT).toInt();
  oscAcceptNetwork = settings.value("oscAcceptNetwork", false).toBool();
  oscAllowQuit = settings.value("oscAllowQuit", false).toBool();
#ifdef HAVE_MCP
  mcpListeningPort = settings.value("mcpListeningPort", MM::DEFAULT_MCP_PORT).toInt();
#endif

  // Update Recent files and video
  updateRecentFileActions();
  updateRecentVideoActions();

  // new in 0.3.2
  displayUndoHistoryAction->setChecked(settings.value("displayUndoStack", MM::DISPLAY_UNDO_HISTORY).toBool());
  displayZoomToolAction->setChecked(settings.value("zoomToolBar", MM::DISPLAY_ZOOM_TOOLBAR).toBool());
  showMenuBarAction->setChecked(settings.value("showMenuBar", MM::DISPLAY_MENU_BAR).toBool());

  // New in 0.4.1
   displaySourceControlsAction->setChecked(settings.value("displayAllControls", MM::DISPLAY_ALL_CONTROLS).toBool());
   stickyVerticesAction->setChecked(settings.value("stickyVertices", MM::STICKY_VERTICES).toBool());
   // Set toolbar icon size
   int toolBarIconSize = settings.value("toolbarIconSize", MM::TOOLBAR_ICON_SIZE).toInt();
   mainToolBar->setIconSize(QSize(toolBarIconSize, toolBarIconSize));
}

void MainWindow::writeSettings()
{
  QSettings settings;
  settings.setValue("geometry", saveGeometry());
  settings.setValue("windowState", saveState());
  settings.setValue("mainSplitter", mainSplitter->saveState());
  settings.setValue("sourceSplitter", sourceSplitter->saveState());
  settings.setValue("layerSplitter", layerSplitter->saveState());
  settings.setValue("canvasSplitter", canvasSplitter->saveState());
  if (_panelsShown == PanelsShown::Both)
    _bothPanelsSizes = editorSplitter->sizes();
  QVariantList bothPanelsSizes;
  for (int size : _bothPanelsSizes)
    bothPanelsSizes << size;
  settings.setValue("bothPanelsSizes", bothPanelsSizes);
  settings.setValue("panelsShown", panelsShownName(_panelsShown));
  if (outputWindow->windowGeometry().isValid())
    settings.setValue("outputWindowGeometry", outputWindow->windowGeometry());
  // Opened by the test signal, the output was hidden.
  // Taken by an automatic mapping, or opened by the test signal, the output was shown otherwise.
  OutputMode savedOutputMode = _testSignalOpenedOutput ? _outputModeBeforeScreen : _outputMode;
  if (_autoMappingOutputActive)
    savedOutputMode = _outputModeBeforeAutoMapping;
  settings.setValue("outputMode", outputModeName(savedOutputMode));
  // A screen chosen for this session only leaves the retained one.
  if (_autoMappingOutputActive)
  {
    if (_outputScreenSavedBeforeAutoMapping && !_outputScreenBeforeAutoMapping.isEmpty())
      settings.setValue("outputScreen", _outputScreenBeforeAutoMapping.toVariant());
  }
  else if (_outputScreenIsSaved && !_outputScreenIdentity.isEmpty())
    settings.setValue("outputScreen", _outputScreenIdentity.toVariant());
  settings.setValue("displayTestSignal", displayTestSignalAction->isChecked());
  settings.setValue("displayControls", displayControlsAction->isChecked());
  settings.setValue("displayVertexNumbers", displayVertexNumbersAction->isChecked());
  settings.setValue("displayAllControls", displaySourceControlsAction->isChecked());
  settings.setValue("oscListeningPort", oscListeningPort);
  settings.setValue("oscAcceptNetwork", oscAcceptNetwork);
  settings.setValue("oscAllowQuit", oscAllowQuit);
#ifdef HAVE_MCP
  settings.setValue("mcpListeningPort", mcpListeningPort);
#endif
  settings.setValue("displayUndoStack", displayUndoHistoryAction->isChecked());
  settings.setValue("zoomToolBar", displayZoomToolAction->isChecked());
  settings.setValue("showMenuBar", showMenuBarAction->isChecked());
  settings.setValue("stickyVertices", stickyVerticesAction->isChecked());
}

bool MainWindow::okToContinue()
{
  if (isWindowModified())
  {
    int r = QMessageBox::warning(this, tr("MapMap"),
                                 tr("The document has been modified.\n"
                                    "Do you want to save your changes?"),
                                 QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel);
    if (r == QMessageBox::Yes)
    {
      return save();
    }
    else if (r == QMessageBox::Cancel)
    {
      return false;
    }
  }
  return true;
}

bool MainWindow::loadFile(const QString &fileName)
{
  return loadProjectFile(fileName, fileName);
}

bool MainWindow::loadProjectFile(const QString& fileName, const QString& projectFile)
{
  QFile file(fileName);
  QDir currentDir;

  if (! file.open(QFile::ReadOnly | QFile::Text))
  {
    QMessageBox::warning(this, tr("Error reading mapping project file"),
                         tr("Cannot read file %1:\n%2.")
                         .arg(fileName)
                         .arg(file.errorString()));
    return false;
  }

  // Keep the current project until the file structure has been checked.
  ProjectReader reader(*mappingManager, [this](const QString& uri, bool isImage) {
    return fileExists(uri) ? uri : locateMediaFile(uri, isImage);
  }, projectFile.isEmpty() ? QString() : QFileInfo(projectFile).absolutePath());
  if (!reader.readFile(&file, [this]() { clearProject(); }))
  {
    QMessageBox::warning(this, tr("Error reading mapping project file"),
                         tr("Cannot read %1:\n%2").arg(fileName, reader.errorString()));
    return false;
  }

  // Projects saved before MapMap had output resolutions were drawn in pixels
  // of the output screen, as Qt counts them (scaled on high-density screens).
  if (!mappingManager->hasOutputResolution())
    mappingManager->setOutputResolution(outputScreen() ? outputScreen()->geometry().size()
                                                       : defaultOutputResolution());
  setOutputResolution(mappingManager->getOutputResolution());

  // Create the list items of what was read (even partially). Layers are
  // added bottom first, in the same order the reader added them to the
  // manager (which inserts each new layer at index 0).
  for (int i = 0; i < mappingManager->nSources(); i++)
  {
    Source::ptr source = mappingManager->getSource(i);
    addSourceItem(source->getId(), source->getIcon(), source->getName());
  }
  for (int i = mappingManager->nLayers() - 1; i >= 0; i--)
    addLayerItem(mappingManager->getLayer(i)->getId());

  // A later version may have written what this one does not know: say so now, and ask again
  // before saving over the file (see confirmSaveOverNewerFormat()).
  _newerFormat = reader.newerFormat();
  _newerFormatFile = _newerFormat.isEmpty() || projectFile.isEmpty() ? QString() : QFileInfo(projectFile).absoluteFilePath();
  if (!_newerFormat.isEmpty())
    QMessageBox::information(this, tr("Project of a later version"),
                             tr("This project was saved by a later version of MapMap, in the format %1; "
                                "this version writes %2. What this version does not know is kept, but "
                                "may not work as the later version intended.")
                             .arg(_newerFormat, QString::fromLatin1(ProjectLabels::FORMAT_VERSION)));
  if (!reader.skippedEntries().isEmpty())
    QMessageBox::warning(this, tr("Project opened with missing entries"),
                         tr("MapMap skipped these project entries:\n%1")
                         .arg(reader.skippedEntries().join(", ")));
  // Not an error of the file: those sources come back where their type is known.
  if (!reader.pendingTypes().isEmpty())
    QMessageBox::information(this, tr("Sources this version cannot open"),
                             tr("This project has sources of types this version of MapMap cannot open: %1.\n"
                                "They are kept with their layers, which show a \"missing\" image, "
                                "and saved as they are.")
                             .arg(reader.pendingTypes().join(", ")));
  if (!projectFile.isEmpty())
    settings.setValue("defaultProjectDir", currentDir.absoluteFilePath(projectFile));

  // Before the show, say how many links act and how many this version cannot use (their
  // element or setting is missing, or they come from a later version), rather than finding
  // out during it. Those are kept in the file.
  const int unusableLinks = int(mappingManager->unusableLinks().size());
  const int links = mappingManager->links().count();
  if (links == 0 && unusableLinks == 0)
    statusBar()->showMessage(tr("File loaded"), 2000);
  else if (unusableLinks == 0)
    statusBar()->showMessage(tr("File loaded: %n link(s) active", "", links), LOADED_LINKS_MESSAGE_MS);
  else
    statusBar()->showMessage(tr("File loaded: %n link(s) active", "", links)
                             + tr(", %n kept but not usable here", "", unusableLinks),
                             LOADED_LINKS_MESSAGE_MS);
  setCurrentFile(projectFile);

  return true;
}

bool MainWindow::openProjectFile(const QString& fileName)
{
  if (!_recovery->isEnabled())
    return loadFile(fileName);
  const QList<RecoveryFolder> orphans = _recovery->store().orphansOf(fileName);
  if (orphans.isEmpty())
    return loadFile(fileName);
  // "Later", or the copies deleted: the saved project.
  if (askRecovery(RecoveryDialog::AfterStop, fileName, orphans))
    return true;
  return loadFile(fileName);
}

void MainWindow::offerRecoveryAtLaunch()
{
  if (!_recovery->isEnabled())
    return;
  // One question per project, the latest first; the window opens one project.
  QStringList asked;
  for (const RecoveryFolder& folder : _recovery->store().orphans())
  {
    const QString projectFile = folder.projectFile();
    if (!projectFile.isEmpty())
    {
      const QString key = RecoveryStore::folderName(projectFile);
      if (asked.contains(key))
        continue;
      asked << key;
    }
    const QList<RecoveryFolder> orphans = projectFile.isEmpty() ? QList<RecoveryFolder>{ folder }
                                                                : _recovery->store().orphansOf(projectFile);
    if (!orphans.isEmpty() && askRecovery(RecoveryDialog::AfterStop, projectFile, orphans))
      return;
  }
}

void MainWindow::recoverBackupCopy()
{
  if (!okToContinue())
    return;
  if (!askRecovery(RecoveryDialog::FromMenu, curFile, {}))
    statusBar()->showMessage(tr("No backup copy opened"), STATUS_MESSAGE_MS);
}

bool MainWindow::askRecovery(int mode, const QString& projectFile, const QList<RecoveryFolder>& orphans)
{
  // The copies of the project, from all its folders; those of an untitled project are in one.
  QList<RecoveryFolder> folders = orphans;
  if (!projectFile.isEmpty())
    folders = _recovery->store().foldersOf(projectFile);
  else if (mode == RecoveryDialog::FromMenu && _recovery->folder().exists())
    folders = { _recovery->folder() };
  QList<RecoveryCopyInfo> copies;
  for (const RecoveryFolder& folder : folders)
    copies.append(folder.copies());
  std::sort(copies.begin(), copies.end(), [](const RecoveryCopyInfo& a, const RecoveryCopyInfo& b) {
    return a.time > b.time;
  });
  if (copies.isEmpty())
  {
    if (mode == RecoveryDialog::FromMenu)
      QMessageBox::information(this, tr("Recover a Backup Copy"),
                               tr("MapMap has not made a backup copy of this project yet."));
    return false;
  }

  // Before the window is shown, at launch, the question stands on its own.
  RecoveryDialog dialog(RecoveryDialog::Mode(mode), projectFile, copies, isVisible() ? this : nullptr);
  dialog.exec();
  switch (dialog.choice())
  {
  case RecoveryDialog::OpenChoice:
  {
    const QString copy = dialog.chosenCopy();
    // Chosen: the other folders of MapMap that stopped are not asked about again; their
    // copies stay in the history.
    for (const RecoveryFolder& folder : orphans)
      if (copy.isEmpty() || QDir(folder.path()) != QDir(RecoveryStore::folderOf(copy).path()))
        folder.removeWitness();
    if (copy.isEmpty())
      return !projectFile.isEmpty() && loadFile(projectFile);
    return recoverCopy(copy, projectFile);
  }
  case RecoveryDialog::DeleteChoice:
    deleteCopiesOf(projectFile);
    // Those of an untitled project, which no project file names.
    for (const RecoveryFolder& folder : folders)
      if (!folder.isInUse())
        folder.remove();
    return false;
  case RecoveryDialog::LaterChoice:
    break;
  }
  return false;
}

void MainWindow::deleteCopiesOf(const QString& projectFile)
{
  // The folder this window works in is let go first, so that it can be deleted too.
  const RecoveryFolder own = _recovery->folder();
  const bool ownProject = (projectFile.isEmpty() && curFile.isEmpty())
      || (!projectFile.isEmpty() && RecoveryStore::folderName(projectFile) == RecoveryStore::folderName(curFile));
  if (ownProject && own.exists())
  {
    _recovery->release();
    own.remove();
  }
  for (const RecoveryFolder& folder : _recovery->store().foldersOf(projectFile))
    if (!folder.isInUse())
      folder.remove();
  statusBar()->showMessage(tr("Backup copies deleted"), STATUS_MESSAGE_MS);
}

bool MainWindow::recoverCopy(const QString& copyFile, const QString& projectFile)
{
  const RecoveryFolder folder = RecoveryStore::folderOf(copyFile);
  // Noted until the copy is open: if MapMap stops while opening it, the next question says so.
  folder.noteRecovering(copyFile);

  // Checked calmly before projecting what may have made MapMap stop: videos paused, output
  // out of full screen.
  pause();
  if (_outputMode == OutputMode::Screen)
    exitFullScreen();

  _recovery->beginRecovery(folder);
  const bool opened = loadProjectFile(copyFile, projectFile);
  _recovery->endRecovery(opened);
  folder.noteRecovered();
  if (!opened)
    return false;

  // Not saved: the project file only changes when the person saves.
  windowModified();
  QDateTime time = QFileInfo(copyFile).lastModified();
  for (const RecoveryCopyInfo& copy : folder.copies())
    if (QFileInfo(copy.filePath) == QFileInfo(copyFile))
      time = copy.time;
  statusBar()->showMessage(tr("Backup copy of %1 opened, videos paused: save to keep it")
                           .arg(RecoveryDialog::describeTime(time)), LOADED_LINKS_MESSAGE_MS);
  qInfo().noquote() << "Opened the backup copy" << copyFile << "of"
                    << (projectFile.isEmpty() ? QStringLiteral("an untitled project") : projectFile);
  return true;
}

void MainWindow::logWaitingRecovery(const QString& fileName) const
{
  const QList<RecoveryFolder> orphans = fileName.isEmpty() ? _recovery->store().orphans()
                                                           : _recovery->store().orphansOf(fileName);
  for (const RecoveryFolder& folder : orphans)
  {
    const QList<RecoveryCopyInfo> copies = folder.copies();
    const QString project = folder.projectFile().isEmpty() ? QStringLiteral("an untitled project") : folder.projectFile();
    qInfo().noquote() << QStringLiteral("MapMap stopped before the changes of %1 were saved: its backup copy of %2 "
                                        "waits in %3. Launch MapMap without --performance or --fullscreen to recover it.")
                         .arg(project, copies.first().time.toLocalTime().toString(Qt::ISODate), folder.path());
  }
}

QByteArray MainWindow::projectSnapshot() const
{
  // Written as the project file would be, its media paths relative to the folder of the project.
  QBuffer buffer;
  buffer.open(QIODevice::WriteOnly);
  ProjectWriter writer(*mappingManager);
  writer.writeFile(&buffer, curFile.isEmpty() ? QString() : QFileInfo(curFile).absolutePath());
  return buffer.data();
}

bool MainWindow::saveFile(const QString &fileName)
{
  // Write to a temporary file first, then rename for atomic save.
  QString tmpFileName = fileName + ".tmp";
  QFile file(tmpFileName);
  if (! file.open(QFile::WriteOnly))
  {
    QMessageBox::warning(this, tr("Error saving mapping project"),
                         tr("Cannot write file %1:\n%2.")
                         .arg(fileName)
                         .arg(file.errorString()));
    return false;
  }

  ProjectWriter writer(*mappingManager);
  if (writer.writeFile(&file, QFileInfo(fileName).absolutePath()))
  {
    file.close();
    // Remove original and rename temp file over it.
    QFile::remove(fileName);
    if (!QFile::rename(tmpFileName, fileName))
    {
      QMessageBox::warning(this, tr("Error saving mapping project"),
                           tr("Cannot rename temporary file to %1.")
                           .arg(fileName));
      return false;
    }
    setCurrentFile(fileName);
    if (!_newerFormatFile.isEmpty() && QFileInfo(fileName) == QFileInfo(_newerFormatFile))
      _newerFormatFile.clear();
    statusBar()->showMessage(tr("File saved"), 2000);
    return true;
  }
  else
  {
    file.close();
    QFile::remove(tmpFileName);
    return false;
  }
}

void MainWindow::setCurrentFile(const QString &fileName)
{
  curFile = fileName;
  setWindowModified(false);
  _recovery->setProjectFile(curFile);

  QString shownName = tr("Untitled");
  if (!curFile.isEmpty())
  {
    shownName = strippedName(curFile);
    recentFiles = settings.value("recentFiles").toStringList();
    recentFiles.removeAll(curFile);
    recentFiles.prepend(curFile);
    while (recentFiles.size() > MaxRecentFiles)
    {
      recentFiles.removeLast();
    }
    settings.setValue("recentFiles", recentFiles);
    updateRecentFileActions();
  }

  updateWindowTitle();
}

void MainWindow::updateWindowTitle()
{
  const QString shownName = curFile.isEmpty() ? tr("Untitled") : strippedName(curFile);
  QString title = tr("%1[*] - %2").arg(shownName).arg(tr("MapMap Project"));
  // Seen even with the window in the Dock or in the list of windows.
  if (mappingManager->isPerformanceMode())
    title = tr("%1 — Performance").arg(title);
  setWindowTitle(title);
}

void MainWindow::setCurrentVideo(const QString &fileName)
{
  curVideo = fileName;

  recentVideos = settings.value("recentVideos").toStringList();
  recentVideos.removeAll(curVideo);
  recentVideos.prepend(curVideo);
  while (recentVideos.size() > MaxRecentVideo)
    recentVideos.removeLast();
  settings.setValue("recentVideos", recentVideos);
  updateRecentVideoActions();
}

void MainWindow::updateRecentFileActions()
{
  recentFiles = settings.value("recentFiles").toStringList();
  int numRecentFiles = qMin(recentFiles.size(), int(MaxRecentFiles));

  for (int j = 0; j < numRecentFiles; ++j)
  {
    QString text = tr("&%1 %2")
        .arg(j + 1)
        .arg(strippedName(recentFiles[j]));
    recentFileActions[j]->setText(text);
    recentFileActions[j]->setData(recentFiles[j]);
    recentFileActions[j]->setVisible(true);
    clearRecentFileActions->setVisible(true);
  }

  for (int i = numRecentFiles; i < MaxRecentFiles; ++i)
  {
    recentFileActions[i]->setVisible(false);
  }

  if (numRecentFiles > 0)
  {
    separatorAction->setVisible(true);
    clearRecentFileActions->setText(tr("Clear List"));
    clearRecentFileActions->setEnabled(true);
  } else {
    clearRecentFileActions->setText(tr("No Recents Projects"));
    clearRecentFileActions->setEnabled(false);
  }
}

void MainWindow::updateRecentVideoActions()
{
  recentVideos = settings.value("recentVideos").toStringList();
  int numRecentVideos = qMin(recentVideos.size(), int(MaxRecentVideo));

  for (int i = 0; i < numRecentVideos; ++i)
  {
    QString text = tr("&%1 %2")
        .arg(i + 1)
        .arg(strippedName(recentVideos[i]));
    recentVideoActions[i]->setText(text);
    recentVideoActions[i]->setData(recentVideos[i]);
    recentVideoActions[i]->setVisible(true);
  }

  for (int j = numRecentVideos; j < MaxRecentVideo; ++j)
    recentVideoActions[j]->setVisible(false);

  if (numRecentVideos >  0)
  {
    emptyRecentVideos->setVisible(false);
  }
}

void MainWindow::updateMediaListActions()
{
  // Clear media list menu
  _changeLayerMediaMenu->clear();

  if (sourceList->topLevelItemCount() > 1) { // No need to load the same video
    for (auto i = 0; i < sourceList->topLevelItemCount(); i++) {
      QAction *mediaAction = new QAction(this);
      mediaAction->setText(tr("&%1 %2").arg(i + 1).arg(mappingManager->getSource(i)->getName()));
      mediaAction->setData(mappingManager->getSource(i)->getId());
      mediaAction->setVisible(true);
      connect(mediaAction, &QAction::triggered, this, &MainWindow::loadLayerMedia);
      // Add new media on action list
      _changeLayerMediaMenu->addAction(mediaAction);
    }
  }
  // Add new media source in case no exists on the list
  _changeLayerMediaMenu->addAction(_importLayerMediaAction);
}

void MainWindow::updateLayerActions()
{
  if (layerListModel->rowCount() < 1) {
    duplicateLayerAction->setEnabled(false);
    deleteLayerAction->setEnabled(false);
    renameLayerAction->setEnabled(false);
    layerLockedAction->setEnabled(false);
    layerHideAction->setEnabled(false);
    layerSoloAction->setEnabled(false);
    layerRotate90CWAction->setEnabled(false);
    layerRotate90CCWAction->setEnabled(false);
    layerRotate180Action->setEnabled(false);
    layerHorizontalFlipAction->setEnabled(false);
    layerVerticalFlipAction->setEnabled(false);
    layerRaiseAction->setEnabled(false);
    layerLowerAction->setEnabled(false);
    layerRaiseToTopAction->setEnabled(false);
    layerLowerToBottomAction->setEnabled(false);
    for (QAction* action : vertexActions())
      action->setEnabled(false);
    //Disable zoom menus
    zoomInAction->setEnabled(false);
    zoomOutAction->setEnabled(false);
    resetZoomAction->setEnabled(false);
    fitToViewAction->setEnabled(false);
    // Also disable toobars
    destinationCanvasToolbar->enableZoomToolBar(false);
    sourceCanvasToolbar->enableZoomToolBar(false);
  }
}

void MainWindow::clearRecentFileList()
{
  recentFiles = settings.value("recentFiles").toStringList();

  while (recentFiles.size() > 0)
    recentFiles.clear();

  settings.setValue("recentFiles", recentFiles);
  updateRecentFileActions();
}

// TODO
// bool MainWindow::updateMediaFile(const QString &source_name, const QString &fileName)
// {
// }

bool MainWindow::importMediaFile(const QString &fileName, bool isImage, bool isCamera)
{
  QFile file(fileName);
  QDir currentDir;
  VideoType type = VIDEO_URI;

  if (!fileSupported(fileName, isImage))
    return false;

  if (isCamera) {
    type = VIDEO_WEBCAM;
  }

  if (!isCamera && !file.open(QIODevice::ReadOnly)) {
    QMessageBox::warning(this, tr("MapMap Project"),
                         tr("Cannot read file %1:\n%2.")
                         .arg(file.fileName())
                         .arg(file.errorString()));
    return false;
  }

  QApplication::setOverrideCursor(BUSY_CURSOR);

  // Add media file to model.
  uint mediaId = createMediaSource(NULL_UID, fileName, 0, 0, isImage, type);

  // Initialize position (center).
  QSharedPointer<Video> media = qSharedPointerCast<Video>(mappingManager->getSourceById(mediaId));
  Q_CHECK_PTR(media);

  // The image starts at the origin of the input editor, which frames it.
  media->setPosition(0, 0);

  QApplication::restoreOverrideCursor();

  if (!isCamera) { // Do not add camera to recents files
    if (!isImage)
    {
      settings.setValue("defaultVideoDir", currentDir.absoluteFilePath(fileName));
      setCurrentVideo(fileName);
    }
    else
    {
      settings.setValue("defaultImageDir", currentDir.absoluteFilePath(fileName));
    }
  }

  statusBar()->showMessage(tr("File imported"), 2000);

  // Update media list
  updateMediaListActions();

  return true;
}

bool MainWindow::addColorSource(const QColor& color)
{
  if (!color.isValid())
    return false;
  // A colour is a generator: its layers have an input shape, like those of an image.
  ColorGenerator* generator = new ColorGenerator(color);
  generator->setName(strippedName(color.name()));
  return addNewSource(generator) != NULL_UID;
}

uid MainWindow::addNewSource(Source* newSource)
{
  Source::ptr source(newSource);
  const QString kind = SourceTypeRegistry::instance().nameOf(newSource);
  if (source->getName().isEmpty())
    source->setName(kind);
  const uid id = mappingManager->addSource(source);
  undoStack->push(new AddSourceCommand(this, id, source->getIcon(), source->getName()));
  statusBar()->showMessage(tr("%1 added").arg(kind), STATUS_MESSAGE_MS);
  return id;
}

void MainWindow::addSourceItem(uid sourceId, const QIcon& icon, const QString& name)
{
  Source::ptr source = mappingManager->getSourceById(sourceId);
  Q_CHECK_PTR(source);

  // Create source gui.
  SourceGui::ptr sourceGui = SourceGui::create(source);

  // Add to list of source guis..
  sourceGuis[sourceId] = sourceGui;
  QWidget* sourceEditor = sourceGui->getPropertiesEditor();
  sourcePropertyPanel->addWidget(sourceEditor);
  sourcePropertyPanel->setCurrentWidget(sourceEditor);
  sourcePropertyPanel->setEnabled(true);

  // When source value is changed, update canvases.
  //  connect(sourceGui.get(), SIGNAL(valueChanged()),
  //          this,           SLOT(updateCanvases()));

  connect(sourceGui.data(), &SourceGui::valueChanged, this, &MainWindow::handleSourceChanged);

  connect(source.data(), &Source::settingChanged, this, &MainWindow::sourcePropertyChanged);

  connect(source.data(), &Source::iconChanged, this, &MainWindow::sourceIconChanged);

  // TODO: attention: if mapping is invisible canvases will be updated for no reason
  connect(source.data(), &Source::settingChanged, this, &MainWindow::updateCanvases);

#ifdef HAVE_SYPHON
  // Fit input shapes once a Syphon source's real resolution becomes known.
  // Queued so the shapes are not mutated mid-paint (the signal fires while
  // rendering the source).
  if (qobject_cast<Syphon*>(source.data()))
    connect(qSharedPointerCast<Syphon>(source).data(), &Syphon::frameSizeKnown, this, &MainWindow::autoFitSyphonInputShapes, Qt::QueuedConnection);
#endif

  // Fit input shapes once a Video/Camera source's real resolution becomes
  // known (it may still be the DEFAULT_WIDTH/HEIGHT placeholder if a shape
  // gets added before the first frame has arrived).
  if (qobject_cast<Video*>(source.data()))
    connect(qSharedPointerCast<Video>(source).data(),
            SIGNAL(frameSizeKnown(int, int, int)),
            this, SLOT(autoFitVideoInputShapes(int, int, int)),
            Qt::QueuedConnection);

  // Fit input shapes to the new size of a generator's image. Queued, like the above.
  if (qobject_cast<Generator*>(source.data()))
    connect(qSharedPointerCast<Generator>(source).data(), &Generator::sizeChanged,
            this, &MainWindow::autoFitGeneratorInputShapes, Qt::QueuedConnection);

  // Add source item to sourceList widget, with its id and tooltip.
  QTreeWidgetItem* item = makeSourceListItem(sourceId, icon, name);

  // Switch to source tab.
  contentTab->setCurrentWidget(sourceSplitter);

  // Add item to source list.
  sourceList->addTopLevelItem(item);
  sourceList->setCurrentItem(item);

  // The rows of its effects, under it.
  followEffects(source.data());
  updateEffectRows(LinkTarget::SourceElement, sourceId);

  // Update mapping guis.
  updateMappers();

  // Window was modified.
  windowModified();

  // Update playing state.
  updatePlayingState();
}

void MainWindow::updateSourceItem(uid sourceId, const QIcon& icon, const QString& name) {
  if (showSourceItem(sourceId, icon, name))
    windowModified();
}

bool MainWindow::showSourceItem(uid sourceId, const QIcon& icon, const QString& name) {
  QTreeWidgetItem* item = getItemFromId(*sourceList, sourceId);
  if (item == nullptr) {
    // FIXME there was an assert that seemed to make MapMap crash, here.
    return false;
  }

  // Update item info.
  item->setIcon(0, icon);
  item->setText(0, name);

  // Update mapping guis.
  updateMappers();
  return true;
}

void MainWindow::addLayerItem(uid layerId)
{
  Layer::ptr layer = mappingManager->getLayerById(layerId);
  Q_CHECK_PTR(layer);

  QString defaultName;
  QIcon icon;

  ShapeType shapeType = layer->getShape()->getType();

  // Add mapper. Every source is an image, drawn by a texture layer.
  QSharedPointer<TextureLayer> textureLayer = qSharedPointerDynamicCast<TextureLayer>(layer);

  LayerGui::ptr mapper;

  if (textureLayer.isNull())
    qWarning() << "Layer" << layerId << "is not a texture layer";
  else if (shapeType == ShapeType::Triangle)
  {
    defaultName = QString("Triangle %1").arg(layerId);
    icon = QIcon(":/shape-triangle");
    mapper = LayerGui::ptr(new TriangleTextureLayerGui(textureLayer));
  }
  else if (shapeType == ShapeType::Mesh)
  {
    defaultName = QString("Mesh %1").arg(layerId);
    icon = QIcon(":/shape-mesh");
    mapper = LayerGui::ptr(new MeshTextureLayerGui(textureLayer));
  }
  else if (shapeType == ShapeType::Ellipse)
  {
    defaultName = QString("Ellipse %1").arg(layerId);
    icon = QIcon(":/shape-ellipse");
    mapper = LayerGui::ptr(new EllipseTextureLayerGui(textureLayer));
  }
  else if (shapeType == ShapeType::Path)
  {
    defaultName = QString("Free Shape %1").arg(layerId);
    icon = QIcon(":/shape-path");
    mapper = LayerGui::ptr(new PathTextureLayerGui(textureLayer));
  }
  // There is no editor for other shapes: ProjectReader refuses such layers.

  if (mapper.isNull())
  {
    // Never dereference a missing editor (this used to crash).
    qWarning() << "No editor for layer" << layerId << "of shape type" << int(shapeType);
    return;
  }

  // Label is only going to be applied if no name is present.
  if (layer->getName().isEmpty())
    layer->setName(defaultName);

  // Add to list of layerGuis.
  layerGuis[layerId] = mapper;
  QWidget* mapperEditor = mapper->getPropertiesEditor();
  layerPropertyPanel->addWidget(mapperEditor);
  layerPropertyPanel->setCurrentWidget(mapperEditor);
  layerPropertyPanel->setEnabled(true);

  // The panel follows the settings of the layer, and of its shapes, by itself; a change made
  // through it reaches the canvases and the playing state through the signals below.
  connect(layer.data(), &Layer::settingChanged, this, &MainWindow::layerPropertyChanged);

  // TODO: attention: if mapping is invisible canvases will be updated for no reason
  connect(layer.data(), &Layer::settingChanged, this, &MainWindow::updateCanvases);

  // Switch to mapping tab.
  contentTab->setCurrentWidget(layerSplitter);

  // Add item to layerList widget.
  layerListModel->addItem(layer, icon, layer->getName());
  // Its row goes to its place in the stack: into its group, when Undo puts it back.
  syncLayerList();
  setCurrentLayer(layerId);

  // The rows of its effects, under it.
  followEffects(layer.data());
  updateEffectRows(LinkTarget::LayerElement, layerId);

  // Add items to scenes.
  if (mapper->getInputGraphicsItem())
    sourceCanvas->scene()->addItem(mapper->getInputGraphicsItem().data());
  if (mapper->getGraphicsItem())
    destinationCanvas->scene()->addItem(mapper->getGraphicsItem().data());

  // Window was modified.
  windowModified();

  // Update playing state.
  updatePlayingState();

  // A link to an element added or removed comes back to life or stops acting.
  refreshLinksWindow();
}

void MainWindow::removeLayerItem(uid layerId)
{
  Layer::ptr layer = mappingManager->getLayerById(layerId);
  Q_CHECK_PTR(layer);

  // The layer that takes its place in the stack is selected after it.
  const int stackRow = mappingManager->getLayerIndex(layerId);

  // Remove mapping from model.
  mappingManager->removeLayer(layerId);

  // Remove associated mapper, and the page of its effect.
  layerPropertyPanel->removeWidget(layerGuis[layerId]->getPropertiesEditor());
  layerGuis.remove(layerId);
  if (_layerEffectInspector->elementId() == layerId)
    _layerEffectInspector->clearEffect();

  // Remove widget from layerList.
  Q_ASSERT( layerListModel->getItemRowFromId(layerId) >= 0 );
  layerListModel->removeLayer(layerId);

  // Update list.
  layerListModel->updateModel();

  if (mappingManager->nLayers() == 0)
    removeCurrentLayer();
  else
  {
    const int nextRow = qBound(0, stackRow, mappingManager->nLayers() - 1);
    selectLayerRow(layerListModel->layerIndex(mappingManager->getLayer(nextRow)->getId(), MM::IconAndNameColum));
  }

  // Update everything.
  updateCanvases();

  // Window was modified.
  windowModified();

  // Update playing state.
  updatePlayingState();

  // A link to an element added or removed comes back to life or stops acting.
  refreshLinksWindow();
}

bool MainWindow::moveLayer(uid layerId, int idx)
{
  return mappingManager->moveLayer(layerId, idx);
}

void MainWindow::showLayerMove(uid layerId, int from, int idx)
{
  // Without groups, the row moves, and the selection with it; otherwise the rows follow the
  // stack (see syncLayerList()).
  if (mappingManager->nGroups() == 0 && layerListModel->getItemRowFromId(layerId) == from)
    layerListModel->moveItem(from, idx);
  syncLayerList();
  selectLayerRow(layerListModel->layerIndex(layerId, MM::IconAndNameColum));

  // Update everything.
  updateCanvases();

  // Window was modified.
  windowModified();

  // Update playing state.
  updatePlayingState();
}

void MainWindow::showStackChange()
{
  // The page of a group deleted goes with it.
  removeGroupInspectors(false);

  // The rows follow the stack: a layer put in a group joins the other layers of the group.
  syncLayerList();
  updateGroupActions();

  for (const Group::ptr& group : mappingManager->getGroups())
  {
    connect(group.data(), &Group::settingChanged, this, &MainWindow::groupPropertyChanged, Qt::UniqueConnection);
    connect(group.data(), &Group::settingChanged, this, &MainWindow::handleElementSettingChanged, Qt::UniqueConnection);
  }

  updateCanvases();
  updatePlayingState();
  windowModified();

  // A link to a group added or removed comes back to life or stops acting.
  refreshLinksWindow();
}

void MainWindow::groupPropertyChanged(uid id, QString propertyName, QVariant value)
{
  Q_UNUSED(value);
  // Its row shows its name, eye, solo, lock and fold.
  if (const Group::ptr group = mappingManager->getGroupById(id))
    layerListModel->setGroupRow(groupRowOf(group));
  // The layers of the group may have to start or stop playing.
  if (propertyName == ProjectLabels::VISIBLE || propertyName == ProjectLabels::SOLO)
    updatePlayingState();
  if (propertyName == ProjectLabels::NAME)
    refreshLinksWindow();
  updateCanvases();
  windowModified();
}

uid MainWindow::createGroup(const QString& name)
{
  Group::ptr group(new Group);
  group->setName(name.isEmpty() ? tr("Group %1").arg(group->getId()) : name);
  return mappingManager->addGroup(group);
}

bool MainWindow::deleteGroup(uid groupId, bool withLayers)
{
  if (mappingManager->getGroupById(groupId).isNull())
    return false;
  if (withLayers)
    for (const Layer::ptr& layer : mappingManager->getGroupLayers(groupId))
      deleteLayer(layer->getId());
  return mappingManager->removeGroup(groupId);
}

void MainWindow::removeSourceItem(uid sourceId)
{
  Source::ptr source = mappingManager->getSourceById(sourceId);
  Q_CHECK_PTR(source);

  // Remove all mappings associated with source.
  QMap<uid, Layer::ptr> sourceLayers = mappingManager->getSourceLayers(source);
  for (QMap<uid, Layer::ptr>::const_iterator it = sourceLayers.constBegin();
       it != sourceLayers.constEnd(); ++it) {
    removeLayerItem(it.key());
  }
  // Remove source from model. Call unconditionally (not inside Q_ASSERT, which
  // is compiled out in release builds and would skip the removal + the source's
  // resource release).
  bool sourceRemoved = mappingManager->removeSource(sourceId);
  Q_ASSERT(sourceRemoved);
  Q_UNUSED(sourceRemoved);

  // Remove associated mapper, and the page of its effect.
  sourcePropertyPanel->removeWidget(sourceGuis[sourceId]->getPropertiesEditor());
  sourceGuis.remove(sourceId);
  if (_sourceEffectInspector->elementId() == sourceId)
    _sourceEffectInspector->clearEffect();

  updateMappers();

  // Remove widget from sourceList.
  int row = getItemRowFromId(*sourceList, sourceId);
  Q_ASSERT( row >= 0 );
  QTreeWidgetItem* item = sourceList->takeTopLevelItem(row);
  if (item == currentSelectedItem)
    currentSelectedItem = nullptr;
  delete item;

  // Update list.
  sourceList->update();

  // Reset current source.
  removeCurrentSource();

  // Update everything.
  updateCanvases();

  // Window was modified.
  windowModified();
  // Build mapping!
  // FIXME: layer->build(); // I removed this 2014-04-25

  // Update playing state.
  updatePlayingState();

  // A link to an element added or removed comes back to life or stops acting.
  refreshLinksWindow();
}

void MainWindow::setOutputResolution(const QSize& resolution)
{
  mappingManager->setOutputResolution(resolution);
  if (!mappingManager->hasOutputResolution())
    mappingManager->setOutputResolution(QSize(MM::DEFAULT_OUTPUT_WIDTH, MM::DEFAULT_OUTPUT_HEIGHT));

  const QRectF frame = getOutputFrame();
  outputWindow->getCanvas()->setOutputFrame(frame);
  destinationCanvas->setContentRect(frame);
  destinationCanvas->setContentLabel(tr("Output %1 × %2").arg(frame.width()).arg(frame.height()));
  destinationCanvasToolbar->setToolbarTitle(tr("Output Editor (%1 × %2)")
                                            .arg(mappingManager->getOutputResolution().width())
                                            .arg(mappingManager->getOutputResolution().height()));
  updateCanvases();
}

void MainWindow::showOutputResolutionDialog()
{
  QDialog dialog(this);
  dialog.setWindowTitle(tr("Output Resolution"));

  QLabel* explanation = new QLabel(tr("Size of the output frame, usually the resolution of the projector. "
                                      "The output window scales it to fill the output screen."));
  explanation->setWordWrap(true);
  OutputResolutionEditor* editor = new OutputResolutionEditor(outputScreenResolution());
  editor->setResolution(mappingManager->getOutputResolution());
  QCheckBox* scaleShapesBox = new QCheckBox(tr("Scale the shapes to keep them in place in the frame"));
  scaleShapesBox->setChecked(true);
  QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

  QVBoxLayout* layout = new QVBoxLayout;
  layout->addWidget(explanation);
  layout->addWidget(editor);
  layout->addWidget(scaleShapesBox);
  layout->addWidget(buttons);
  dialog.setLayout(layout);

  if (dialog.exec() != QDialog::Accepted || editor->resolution() == mappingManager->getOutputResolution())
    return;
  undoStack->push(new SetOutputResolutionCommand(this, editor->resolution(), scaleShapesBox->isChecked()));
}

void MainWindow::updateSourceCanvasContent()
{
  // A color source has no image: nothing to frame.
  QSharedPointer<Texture> texture = qSharedPointerDynamicCast<Texture>(getCurrentSource());
  sourceCanvas->setContentRect(texture.isNull() ? QRectF() : texture->getRect());
  sourceCanvas->setContentLabel(texture.isNull() ? QString()
                                                 : tr("%1 %2 × %3").arg(texture->getName())
                                                   .arg(texture->getWidth()).arg(texture->getHeight()));
}

QSize MainWindow::defaultOutputResolution() const
{
  QSettings settings;
  if (settings.value("outputResolutionFollowsScreen", false).toBool() &&
      MappingManager::isValidOutputResolution(outputScreenResolution()))
    return outputScreenResolution();

  const QSize resolution = settings.value("outputResolution").toSize();
  return MappingManager::isValidOutputResolution(resolution)
      ? resolution
      : QSize(MM::DEFAULT_OUTPUT_WIDTH, MM::DEFAULT_OUTPUT_HEIGHT);
}

QScreen* MainWindow::outputScreen() const
{
  const QList<QScreen*> screens = QGuiApplication::screens();
  const int index = _outputScreenIndex();
  return (index >= 0 && index < screens.size()) ? screens.at(index) : nullptr;
}

int MainWindow::_outputScreenIndex() const
{
  // Until one is chosen, the last screen of the list, as in earlier versions.
  if (_outputScreenIdentity.isEmpty())
    return int(QGuiApplication::screens().size()) - 1;
  return findScreen(_outputScreenIdentity, connectedScreenIdentities());
}

QString MainWindow::_outputScreenName() const
{
  if (QScreen* screen = outputScreen())
    return screen->name();
  return _outputScreenIdentity.name;
}

void MainWindow::setOutputMode(OutputMode mode, bool askBeforeCovering)
{
  _testSignalOpenedOutput = false;
  if (mode == OutputMode::Screen && _outputMode != OutputMode::Screen)
  {
    if (askBeforeCovering && !_confirmCoveringScreen(outputScreen()))
    {
      _updateOutputActions();
      return;
    }
    _outputModeBeforeScreen = _outputMode;
  }
  _outputMode = mode;
  _applyOutputMode();
}

bool MainWindow::beginAutoMappingOutput(QScreen* screen)
{
  if (_autoMappingOutputActive)
    return true;

  _outputModeBeforeAutoMapping = _outputMode;
  _outputModeBeforeScreenBeforeAutoMapping = _outputModeBeforeScreen;
  _outputScreenBeforeAutoMapping = _outputScreenIdentity;
  _outputScreenSavedBeforeAutoMapping = _outputScreenIsSaved;
  // Not the test signal: it would be hidden, and it would hide the output when turned off.
  _testSignalOpenedOutput = false;
  if (displayTestSignalAction->isChecked())
  {
    QSignalBlocker blocker(displayTestSignalAction);
    displayTestSignalAction->setChecked(false);
    outputWindow->setDisplayTestSignal(false);
  }

  // For this session only: the screen retained in the settings stays.
  if (screen)
  {
    _outputScreenIdentity = ScreenIdentity::fromScreen(screen);
    _outputScreenIsSaved = false;
  }
  if (_outputMode == OutputMode::Screen)
    updateOutputScreens();
  else
  {
    updateOutputScreens();
    setOutputMode(OutputMode::Screen, true);
  }

  if (_outputMode != OutputMode::Screen || !outputScreen())
  {
    _outputScreenIdentity = _outputScreenBeforeAutoMapping;
    _outputScreenIsSaved = _outputScreenSavedBeforeAutoMapping;
    _outputMode = _outputModeBeforeAutoMapping;
    _outputModeBeforeScreen = _outputModeBeforeScreenBeforeAutoMapping;
    updateOutputScreens();
    return false;
  }
  _autoMappingOutputActive = true;
  return true;
}

void MainWindow::endAutoMappingOutput()
{
  showAutoMappingPattern(QImage());
  if (!_autoMappingOutputActive)
    return;
  _autoMappingOutputActive = false;
  _outputScreenIdentity = _outputScreenBeforeAutoMapping;
  _outputScreenIsSaved = _outputScreenSavedBeforeAutoMapping;
  _outputMode = _outputModeBeforeAutoMapping;
  _outputModeBeforeScreen = _outputModeBeforeScreenBeforeAutoMapping;
  // Rebuilds the list of the screens, then shows the output as it was.
  updateOutputScreens();
}

void MainWindow::showAutoMappingPattern(const QImage& image)
{
  outputWindow->getCanvas()->setPatternImage(image);
}

void MainWindow::setAutoMappingImage(const QImage& image)
{
  _autoMappingImage = image;
  _updateAutoMappingActions();
  if (destinationCanvas)
  {
    destinationCanvas->setBackgroundImage(image);
    destinationCanvas->setOutlines(_autoMappingOutlines);
  }
}

void MainWindow::setAutoMappingOutlines(const QVector<MapperGLCanvas::Outline>& outlines)
{
  _autoMappingOutlines = outlines;
  _updateAutoMappingActions();
  if (destinationCanvas)
  {
    destinationCanvas->setBackgroundImage(_autoMappingImage);
    destinationCanvas->setOutlines(outlines);
  }
}

void MainWindow::_updateAutoMappingActions()
{
  // A project may be cleared before the actions are made.
  if (!showAutoMappingImageAction)
    return;
  const bool hasSomething = !_autoMappingImage.isNull() || !_autoMappingOutlines.isEmpty();
  showAutoMappingImageAction->setEnabled(hasSomething);
  clearAutoMappingImageAction->setEnabled(hasSomething);
  // What was just set is shown.
  QSignalBlocker blocker(showAutoMappingImageAction);
  showAutoMappingImageAction->setChecked(true);
}

void MainWindow::setAutoMappingImageShown(bool shown)
{
  destinationCanvas->setBackgroundImage(shown ? _autoMappingImage : QImage());
  destinationCanvas->setOutlines(shown ? _autoMappingOutlines : QVector<MapperGLCanvas::Outline>());
}

void MainWindow::clearAutoMappingImage()
{
  _autoMappingOutlines.clear();
  setAutoMappingImage(QImage());
}

QVector<uid> MainWindow::autoMappingLayers() const
{
  QVector<uid> layers;
  for (uid id : _autoMappingLayers)
    if (mappingManager->getLayerById(id))
      layers.append(id);
  return layers;
}

QPolygonF MainWindow::outputCorners(uid layerId) const
{
  Layer::ptr layer = mappingManager->getLayerById(layerId);
  if (!layer)
    return QPolygonF();
  QSharedPointer<Mesh> mesh = qSharedPointerDynamicCast<Mesh>(layer->getShape());
  if (mesh.isNull() || mesh->nColumns() < 2 || mesh->nRows() < 2)
    return QPolygonF();
  const int lastColumn = mesh->nColumns() - 1;
  const int lastRow = mesh->nRows() - 1;
  return QPolygonF() << mesh->getVertex2d(0, 0) << mesh->getVertex2d(lastColumn, 0)
                     << mesh->getVertex2d(lastColumn, lastRow) << mesh->getVertex2d(0, lastRow);
}

int MainWindow::faceNumber(const QString& layerName)
{
  // The name is translated: what comes before and after the number in "Face %1".
  const QStringList parts = tr("Face %1").split(QStringLiteral("%1"));
  if (parts.size() != 2)
    return 0;
  const QRegularExpression pattern(QStringLiteral("^%1(\\d+)%2$").arg(QRegularExpression::escape(parts.at(0)),
                                                                     QRegularExpression::escape(parts.at(1))));
  const QRegularExpressionMatch match = pattern.match(layerName);
  return match.hasMatch() ? match.captured(1).toInt() : 0;
}

int MainWindow::highestFaceNumber() const
{
  int highest = 0;
  for (int i = 0; i < mappingManager->nLayers(); i++)
    highest = qMax(highest, faceNumber(mappingManager->getLayer(i)->getName()));
  return highest;
}

void MainWindow::applyAutoMapping(const AutoMappingChange& change)
{
  if (change.moved.isEmpty() && change.added.isEmpty() && change.removed.isEmpty())
    return;

  undoStack->beginMacro(tr("Auto-Mapping"));

  for (uid id : change.removed)
    if (mappingManager->getLayerById(id))
      undoStack->push(new DeleteLayerCommand(this, id));

  // Each vertex of a moved layer goes where the perspective from its old corners to the new ones takes it:
  // the inner vertices of a mesh keep their place on the face.
  QVector<uid> layers;
  uid selected = NULL_UID;
  for (const QPair<uid, QPolygonF>& move : change.moved)
  {
    Layer::ptr layer = mappingManager->getLayerById(move.first);
    const QPolygonF before = outputCorners(move.first);
    QTransform transform;
    if (!layer || before.size() != 4 || move.second.size() != 4 ||
        !QTransform::quadToQuad(before, move.second, transform))
      continue;
    QVector<QPointF> vertices;
    for (const QPointF& vertex : layer->getShape()->getVertices())
      vertices.append(transform.map(vertex));
    undoStack->push(new SetOutputVerticesCommand(this, move.first, vertices));
    layers.append(move.first);
    if (selected == NULL_UID)
      selected = move.first;
  }

  // The largest face first, under the others: the table under the blocks.
  QVector<QPair<int, QPolygonF>> added = change.added;
  const auto area = [](const QPolygonF& quad) { return qAbs(ContourSimplifier::signedArea(quad)); };
  std::stable_sort(added.begin(), added.end(), [&area](const QPair<int, QPolygonF>& a, const QPair<int, QPolygonF>& b) {
    return area(a.second) > area(b.second);
  });
  int selectedNumber = INT_MAX;
  for (const QPair<int, QPolygonF>& face : added)
  {
    if (face.second.size() != 4)
      continue;
    const QColor color = FaceMatcher::colorOf(face.first);
    ColorGenerator* generator = new ColorGenerator(color);
    generator->setName(strippedName(color.name()));
    Source::ptr source(generator);
    const uid sourceId = mappingManager->addSource(source);
    undoStack->push(new AddSourceCommand(this, sourceId, source->getIcon(), source->getName()));

    const QPolygonF& quad = face.second;
    MShape::ptr outputShape(new Mesh(quad.at(0), quad.at(1), quad.at(2), quad.at(3)));
    MShape::ptr inputShape(Util::createMeshForRect(generator->getRect()));
    Layer::ptr layer(new TextureLayer(source, outputShape, inputShape));
    layer->setName(tr("Face %1").arg(face.first));
    const uid layerId = mappingManager->addLayer(layer);
    undoStack->push(new AddLayerCommand(this, layerId));
    layers.append(layerId);
    if (face.first < selectedNumber)
    {
      selectedNumber = face.first;
      selected = layerId;
    }
  }

  undoStack->endMacro();

  // The layers of earlier mappings that were kept, then those of this one.
  QVector<uid> remembered;
  for (uid id : autoMappingLayers())
    if (!change.removed.contains(id) && !layers.contains(id))
      remembered.append(id);
  _autoMappingLayers = remembered + layers;

  if (selected != NULL_UID && mappingManager->getLayerById(selected))
    setCurrentLayer(selected);
}

void MainWindow::openAutoMapping()
{
  AutoMappingDialog dialog(this);
  dialog.exec();
}

void MainWindow::toggleOutputFillsScreen()
{
  if (_outputMode == OutputMode::Screen)
    setOutputMode(_outputModeBeforeScreen);
  else
    setOutputMode(OutputMode::Screen, true);
}

void MainWindow::_applyOutputMode()
{
  QScreen* screen = outputScreen();
  const bool isMissing = (_outputMode == OutputMode::Screen && !screen);
  if (isMissing && !_outputScreenIsMissing)
    statusBar()->showMessage(tr("The output screen %1 is disconnected: the output is hidden until it comes back.")
                             .arg(_outputScreenName()));
  else if (!isMissing && _outputScreenIsMissing && _outputMode == OutputMode::Screen)
    statusBar()->showMessage(tr("The output screen %1 is back.").arg(_outputScreenName()), STATUS_MESSAGE_MS);
  else if (!isMissing && _outputScreenIsMissing)
    statusBar()->clearMessage();
  _outputScreenIsMissing = isMissing;

  outputWindow->setMode(_outputMode, screen);
  _updateOutputActions();
}

void MainWindow::_updateOutputActions()
{
  switch (_outputMode)
  {
  case OutputMode::Hidden: outputHiddenAction->setChecked(true); break;
  case OutputMode::Window: outputWindowAction->setChecked(true); break;
  case OutputMode::Screen: outputFillsScreenAction->setChecked(true); break;
  }
  outputButtonAction->setChecked(_outputMode == OutputMode::Screen);
}

void MainWindow::updateOutputScreens()
{
  if (!outputMenu)
    return;

  // Rebuild the list of screens: their order may have changed.
  for (QAction* action : screenActions)
  {
    outputMenu->removeAction(action);
    action->deleteLater();
  }
  screenActions.clear();
  if (screenActionGroup)
    screenActionGroup->deleteLater();
  screenActionGroup = new QActionGroup(this);

  const QList<QScreen*> screens = QGuiApplication::screens();
  const int chosen = _outputScreenIndex();
  for (int i = 0; i < screens.size(); i++)
  {
    QScreen* screen = screens.at(i);
    QString label = tr("%1 - %2x%3")
        .arg(screen->name())
        .arg(QString::number(screen->size().width()))
        .arg(QString::number(screen->size().height()));
    if (screen == QGuiApplication::primaryScreen())
      label.append(tr(" - Primary"));
    QAction* action = new QAction(label, this);
    action->setCheckable(true);
    action->setChecked(i == chosen);
    // Described when chosen: the screens may have moved since the menu was made.
    QPointer<QScreen> pointer(screen);
    connect(action, &QAction::triggered, this, [this, pointer]() {
      if (pointer)
        _setOutputScreen(ScreenIdentity::fromScreen(pointer), true);
    });
    screenActionGroup->addAction(action);
    screenActions.append(action);
  }

  // The retained screen stays in the menu while it is unplugged.
  if (chosen < 0 && !_outputScreenIdentity.isEmpty())
  {
    QAction* action = new QAction(tr("%1 - disconnected").arg(_outputScreenIdentity.name), this);
    action->setCheckable(true);
    action->setChecked(true);
    action->setEnabled(false);
    screenActionGroup->addAction(action);
    screenActions.append(action);
  }
  outputMenu->addActions(screenActions);

  // Follow the chosen screen: hide while it is unplugged, come back with it.
  _applyOutputMode();
}

void MainWindow::_setOutputScreen(const ScreenIdentity& screen, bool save)
{
  QScreen* previous = outputScreen();
  _outputScreenIdentity = screen;
  _outputScreenIsSaved = save;

  // Chosen from the menu while the output covers a screen: it may now cover this window.
  if (save && _outputMode == OutputMode::Screen && outputScreen() != previous
      && !_confirmCoveringScreen(outputScreen()))
  {
    _outputMode = _outputModeBeforeScreen;
  }
  updateOutputScreens();
}

bool MainWindow::setOutputScreenByNameOrNumber(const QString& nameOrNumber)
{
  const int index = findScreenByNameOrNumber(nameOrNumber, connectedScreenIdentities());
  if (index < 0)
    return false;
  _setOutputScreen(ScreenIdentity::fromScreen(QGuiApplication::screens().at(index)), false);
  return true;
}

bool MainWindow::setOutputScreenByName(const QString& name)
{
  const int index = findScreenByName(name, connectedScreenIdentities());
  if (index < 0)
    return false;
  _setOutputScreen(ScreenIdentity::fromScreen(QGuiApplication::screens().at(index)), false);
  return true;
}

bool MainWindow::setOutputScreenByNumber(int number)
{
  const QList<QScreen*> screens = QGuiApplication::screens();
  if (number < 1 || number > screens.size())
    return false;
  _setOutputScreen(ScreenIdentity::fromScreen(screens.at(number - 1)), false);
  return true;
}

void MainWindow::setOutputWindowGeometry(const QRect& geometry)
{
  outputWindow->setWindowGeometry(geometry);
}

bool MainWindow::_confirmCoveringScreen(QScreen* screen)
{
  if (!screen || screen != this->screen())
    return true;

  QSettings settings;
  if (!settings.value("askBeforeCoveringScreen", true).toBool())
    return true;

  QMessageBox box(QMessageBox::Warning, tr("Output Fills a Screen"),
                  tr("The output will cover this screen. Press Esc to bring MapMap back."),
                  QMessageBox::Ok | QMessageBox::Cancel, this);
  box.button(QMessageBox::Ok)->setText(tr("Cover the Screen"));
  box.setDefaultButton(QMessageBox::Ok);
  QCheckBox* dontAskAgain = new QCheckBox(tr("Don't ask again"), &box);
  box.setCheckBox(dontAskAgain);
  if (box.exec() != QMessageBox::Ok)
    return false;
  if (dontAskAgain->isChecked())
    settings.setValue("askBeforeCoveringScreen", false);
  return true;
}

void MainWindow::setDisplayTestSignal(bool display)
{
  outputWindow->setDisplayTestSignal(display);
  if (display)
  {
    // Hidden, the output opens on the chosen screen, and hides again with the test signal.
    if (_outputMode != OutputMode::Hidden)
      return;
    setOutputMode(OutputMode::Screen, true);
    if (_outputMode == OutputMode::Hidden)
    {
      QSignalBlocker blocker(displayTestSignalAction);
      displayTestSignalAction->setChecked(false);
      outputWindow->setDisplayTestSignal(false);
      return;
    }
    _testSignalOpenedOutput = true;
  }
  else if (_testSignalOpenedOutput)
  {
    _testSignalOpenedOutput = false;
    if (_outputMode == OutputMode::Screen)
      setOutputMode(_outputModeBeforeScreen);
  }
}

void MainWindow::showEvent(QShowEvent* event)
{
  QMainWindow::showEvent(event);
  if (!_shownOnce)
  {
    _shownOnce = true;
    // A remote quit asked while MapMap started, once the event loop runs.
    if (_pendingQuit != PendingQuit::None)
    {
      const bool discardChanges = _pendingQuit == PendingQuit::CloseDiscardingChanges;
      _pendingQuit = PendingQuit::None;
      QTimer::singleShot(0, this, [this, discardChanges]() { requestQuit(discardChanges); });
    }
  }
  // After the command line options, and with this window on its screen to ask before covering it.
  if (!_outputModeRestored)
  {
    _outputModeRestored = true;
    QTimer::singleShot(0, this, &MainWindow::_restoreOutputMode);
  }
}

void MainWindow::_restoreOutputMode()
{
  QSettings settings;
  if (!_outputModeGivenAtLaunch)
  {
    OutputMode mode = OutputMode::Hidden;
    if (settings.contains("outputMode"))
      outputModeFromName(settings.value("outputMode").toString(), &mode);
    // Before 1.0.0, the output was hidden or full screen.
    else if (settings.value("displayOutputWindow", MM::DISPLAY_OUTPUT_WINDOW).toBool())
      mode = OutputMode::Screen;
    setOutputMode(mode, true);
  }
  displayTestSignalAction->setChecked(settings.value("displayTestSignal", MM::DISPLAY_TEST_SIGNAL).toBool());
}

QSize MainWindow::outputScreenResolution() const
{
  // In physical pixels: what the projector or screen calls its resolution.
  QScreen* screen = outputScreen();
  if (!screen)
    return QSize();
  return (QSizeF(screen->geometry().size()) * screen->devicePixelRatio()).toSize();
}

void MainWindow::clearWindow()
{
  clearProject();
}

bool MainWindow::fileExists(const QString &file)
{
  QFileInfo checkFile(file);

  if (checkFile.exists() && checkFile.isFile())
    return true;

  return false;
}

bool MainWindow::fileSupported(const QString &file, bool isImage)
{
  QFileInfo fileInfo(file);
  QString fileExtension = fileInfo.suffix();

  if (isImage) {
    if (MM::IMAGE_FILES_FILTER.contains(fileExtension, Qt::CaseInsensitive) &&
        QImageReader(file).canRead()) // extra check: makes sure format is readable
      return true;
  } else {
    if (MM::VIDEO_FILES_FILTER.contains(fileExtension, Qt::CaseInsensitive))
      return true;
  }

  QMessageBox::warning(this, tr("Warning"),
                       tr("The following file is not supported: %1")
                       .arg(fileInfo.fileName()));
  return false;
}

bool MainWindow::fileSupported(const QString &file, const QString &extension)
{
  if (!QFileInfo(file).suffix().isEmpty() &&
      extension.contains(QFileInfo(file).suffix(), Qt::CaseInsensitive)) {
    return true;
  } else {
    return false;
  }
}

QString MainWindow::locateMediaFile(const QString &uri, bool isImage)
{
  // Get more info about url
  QFileInfo file(uri);
  // The name of the file
  QString filename = file.fileName();
  // Handle the case where it is video or image
  QString mediaFilter = isImage ? MM::IMAGE_FILES_FILTER : MM::VIDEO_FILES_FILTER;
  QString mediaType = isImage ? "Images" : "Videos";

  // Show a warning and offer to locate the file
  QMessageBox::warning(this,
                       tr("Cannot load movie"),
                       tr("Unable to use file %1.\n"
                          "The original file is not found. Please locate.")
                       .arg(filename));

  // Set the new uri
#ifdef Q_OS_LINUX
 QString newUri = QFileDialog::getOpenFileName(this,
                                               tr("Locate file %1").arg(filename),
                                               file.absolutePath(),
                                               tr("%1 files (%2)")
                                               .arg(mediaType)
                                               .arg(mediaFilter),
                                               nullptr, QFileDialog::DontUseNativeDialog);
#else
  QString newUri = QFileDialog::getOpenFileName(this,
                                                tr("Locate file %1").arg(filename),
                                                file.absolutePath(),
                                                tr("%1 files (%2)")
                                                .arg(mediaType)
                                                .arg(mediaFilter));
#endif

  return newUri;

}

MainWindow* MainWindow::window() {
  if (!_instance) {
    new MainWindow; // sets _instance first thing
  }
  return _instance;
}

void MainWindow::updateCanvases()
{
  // Update scenes.
  sourceCanvas->scene()->update();
  destinationCanvas->scene()->update();

  // Redraw only the images of the canvases. Updating the whole QGraphicsView
  // instead would also repaint, at every frame, the backgrounds of every widget
  // under it (main window, splitters...): much slower on a Raspberry Pi.
  sourceCanvas->redraw();
  destinationCanvas->redraw();
  outputWindow->getCanvas()->redraw();

  // Update statut bar
  updateStatusBar();
}

void MainWindow::updateMappers() {
  // Update mapping guis.
  for (QMap<uid, LayerGui::ptr>::iterator it = layerGuis.begin();
       it != layerGuis.end(); ++it) {
    it.value()->updateSources();
  }
}

void MainWindow::processFrame()
{
  // Number of frames processed (restarted every second).
  static unsigned int nFrames = 0;

  // A new frame: what is drawn once per frame is drawn again by the first view.
  FrameCounter::advance();

  // Update canvases, unless nothing can have changed since the last tick.
  if (canvasesNeedRedraw())
    updateCanvases();

  // Update true FPS.
  nFrames++;
  if (nFrames > framesPerSecond())
  {
    // Frames counted over the real time elapsed since the last update. Divide
    // as floating point: an integer division of frames by milliseconds is 0.
    const qint64 elapsedNs = systemTimer->nsecsElapsed();
    systemTimer->restart();
    const qreal trueFramesPerSecond = (elapsedNs > 0)
        ? nFrames * qreal(MM::NANOSECONDS_PER_SECOND) / elapsedNs
        : 0;
    trueFramesPerSecondsLabel->setText(framesPerSecondText(trueFramesPerSecond, framesPerSecond()));
    nFrames = 0;
  }

  scheduleNextFrame();
}

void MainWindow::scheduleNextFrame()
{
  // Frame k is due k frame periods after the start of the frame clock, so the
  // rounding of each timer interval to whole milliseconds does not add up.
  _frameCount++;
  const qint64 deadlineNs = qRound64(_frameCount * MM::NANOSECONDS_PER_SECOND / _framesPerSecond);
  const qint64 remainingNs = deadlineNs - _frameClock.nsecsElapsed();

  // Too late by more than a frame (eg. a slow frame or a stall): start over
  // from now rather than rushing through the missed frames.
  if (remainingNs < -qRound64(MM::NANOSECONDS_PER_SECOND / _framesPerSecond))
  {
    restartFrameClock();
    return;
  }

  videoTimer->start(int(qMax<qint64>(0, qRound64(qreal(remainingNs) / MM::NANOSECONDS_PER_MILLISECOND))));
}

void MainWindow::restartFrameClock()
{
  _frameClock.start();
  _frameCount = 0;
  scheduleNextFrame();
}

void MainWindow::notifyActivity()
{
  _activityTimer.start();
}

bool MainWindow::canvasesNeedRedraw() const
{
  if (_activityTimer.isValid()
      && !_activityTimer.hasExpired(MM::REDRAW_GRACE_PERIOD_AFTER_ACTIVITY))
    return true;

  const QVector<Source::ptr> visibleSources = mappingManager->getVisibleSources();
  for (const Source::ptr& source : visibleSources)
  {
    if (source->needsRedraw())
      return true;
  }
  return false;
}

void MainWindow::updatePlayingState()
{
  // Pause all sources that are not visible.
  if (isPlaying())
  {
    QVector<Source::ptr> visibleSources = mappingManager->getVisibleSources();
    for (int i=0; i<mappingManager->nSources(); i++)
    {
      Source::ptr source = mappingManager->getSource(i);
      // A source paused alone stays paused (see Source::setPlayRequested()).
      if (visibleSources.contains(source) && source->isPlayRequested())
      {
        source->play();
      }
      else
      {
        source->pause();
      }
    }
  }

  // Pause everyone.
  else
  {
    for (int i=0; i<mappingManager->nSources(); i++)
    {
      mappingManager->getSource(i)->pause();
    }
  }

  // Update all source items with correct icon according to playing state. Playing or
  // pausing does not change the project: quitting, which pauses, must not ask to save it.
  for (int i=0; i<mappingManager->nSources(); i++)
  {
    Source::ptr source = mappingManager->getSource(i);
    showSourceItem(source->getId(), getSourceIcon(source), source->getName());
  }

}

void MainWindow::enableDisplayControls(bool display)
{
  _displayControls = display;
  updateCanvases();
}

void MainWindow::setFramesPerSecond(qreal fps)
{
  // Clamp, which also guards the divisions in scheduleNextFrame() against zero.
  _framesPerSecond = qBound(MM::MIN_FRAMES_PER_SECOND, fps, MM::MAX_FRAMES_PER_SECOND);
  restartFrameClock();
}

void MainWindow::enableDisplaySourceControls(bool display)
{
  _displaySourceControls = display;
  updateCanvases();
}

void MainWindow::displayUndoHistory(bool display)
{
  _displayUndoStack = display;

  // Create undo view.
  undoView = new QUndoView(getUndoStack(), this);

  if (display) {
    contentTab->addTab(undoView, tr("Undo history"));
  } else {
    contentTab->removeTab(2);
  }
}

void MainWindow::enableStickyVertices(bool value)
{
  _stickyVertices = value;
  settings.setValue("stickyVertices", _stickyVertices);
}

void MainWindow::showLayerContextMenu(const QPoint &point)
{
  QWidget *objectSender = static_cast<QWidget*>(sender());
  uid layerId = currentLayerItemId();

  // Flip and rotate from this menu move the shape in the output.
  _transformInInputView = false;
  Layer::ptr layer = mappingManager->getLayerById(layerId);

  // The row of a group has no layer: the menu opens with the actions of a layer greyed, as
  // setCurrentGroup() left them, and keeps those that act on a group.
  const bool hasLayer = !layer.isNull();

  // Switch to right action check state
  layerLockedAction->setChecked(hasLayer && layer->isLocked());
  layerHideAction->setChecked(hasLayer && !layer->isVisible());
  layerSoloAction->setChecked(hasLayer && layer->isSolo());
  _changeLayerMediaMenu->setEnabled(hasLayer);

  // A right click on a vertex of a free shape offers to remove it.
  MapperGLCanvas* canvas = qobject_cast<MapperGLCanvas*>(sender());
  const int vertex = canvas ? canvas->contextVertex() : -1;
  const bool onVertex = hasLayer && vertex >= 0 && layer->getShape()->getType() == MShape::Path;
  removePointAction->setVisible(onVertex);
  removePointSeparator->setVisible(onVertex);
  removePointAction->setEnabled(onVertex && layer->getShape()->nVertices() > Path::MIN_VERTICES
                                && !mappingManager->isPerformanceMode());
  removePointAction->disconnect();
  if (onVertex)
    connect(removePointAction, &QAction::triggered, this, [this, layerId, vertex] {
      removeFreeShapePoint(layerId, vertex);
    });

  // The row of an effect has its own menu; that of a layer or a group adds an effect.
  LinkTarget::ElementKind effectsOf = LinkTarget::LayerElement;
  uid effectsOfId = layerId;
  if (sender() == layerItemDelegate) {
    const QModelIndex index = layerList->indexAt(point);
    LinkTarget::ElementKind owner;
    uid ownerId;
    if (layerListModel->rowKind(index) == LayerTreeModel::RowKind::Child
        && layerListModel->effectOwnerOf(index, &owner, &ownerId)) {
      fillEffectTypesMenu(_effectRowTypesMenu, owner, ownerId, layerListModel->rowId(index));
      _effectRowMenu->exec(layerList->viewport()->mapToGlobal(point));
      return;
    }
    // The row that holds the effects of a group is not selected: the menu of the layers would
    // act on another row. It offers the effects to add to the group, alone.
    if (layerListModel->rowKind(index) == LayerTreeModel::RowKind::GroupEffects) {
      fillEffectTypesMenu(_layerEffectTypesMenu, LinkTarget::GroupElement, layerListModel->groupIdOf(index));
      _layerEffectTypesMenu->exec(layerList->viewport()->mapToGlobal(point));
      return;
    }
    if (layerListModel->rowKind(index) == LayerTreeModel::RowKind::Group) {
      effectsOf = LinkTarget::GroupElement;
      effectsOfId = layerListModel->groupIdOf(index);
    }
  }
  fillEffectTypesMenu(_layerEffectTypesMenu, effectsOf, effectsOfId);

  if (objectSender != nullptr) {
    if (sender() == layerItemDelegate) // XXX: The item delegate is not a widget
      layerContextMenu->exec(layerList->mapToGlobal(point));
    else
      layerContextMenu->exec(objectSender->mapToGlobal(point));
  }
}

void MainWindow::showSourceContextMenu(const QPoint &point)
{
  QWidget *objectSender = dynamic_cast<QWidget*>(sender());
  if (objectSender == nullptr || sourceList->topLevelItemCount() == 0)
    return;

  // The row of an effect has its own menu; that of a source adds an effect.
  // In the input editor, the source is the one shown, wherever the click is.
  const bool inEditor = sender() == sourceCanvas;
  QTreeWidgetItem* item = inEditor ? getItemFromId(*sourceList, currentSourceId) : sourceList->itemAt(point);
  if (inEditor)
    _transformInInputView = true;
  _sourceImageMenu->menuAction()->setVisible(inEditor && !sourceCanvas->getCurrentShape().isNull());
  if (!inEditor && item && isEffectListItem(*item)) {
    fillEffectTypesMenu(_effectRowTypesMenu, LinkTarget::SourceElement, getItemId(*item), effectListItemId(*item));
    _effectRowMenu->exec(sourceList->viewport()->mapToGlobal(point));
    return;
  }
  if (!item && !inEditor)
    item = sourceList->currentItem();
  _sourceEffectTypesMenu->menuAction()->setVisible(item != nullptr);
  if (item)
    fillEffectTypesMenu(_sourceEffectTypesMenu, LinkTarget::SourceElement, getItemId(*item));
  sourceContextMenu->exec(objectSender->mapToGlobal(point));
}

void MainWindow::play(bool updatePlayPauseActions)
{
  // Update buttons.
  if (updatePlayPauseActions)
  {
    playAction->setVisible(false);
    pauseAction->setVisible(true);
  }

  _isPlaying = true;

  updatePlayingState();
}

void MainWindow::pause(bool updatePlayPauseActions)
{
  // Update buttons.
  if (updatePlayPauseActions)
  {
    playAction->setVisible(true);
    pauseAction->setVisible(false);
  }
  _isPlaying = false;

  updatePlayingState();
}

void MainWindow::rewind()
{
  // Rewind all paints.
  for (int i=0; i<mappingManager->nSources(); i++)
    mappingManager->getSource(i)->rewind();
}

QString MainWindow::strippedName(const QString &fullFileName)
{
  return QFileInfo(fullFileName).fileName();
}

const QIcon MainWindow::getSourceIcon(Source::ptr source)
{
  if (source->isPlaying())
    return source->getIcon();
  else
  {
    QPixmap pixmap = source->getIcon().pixmap(MM::MAPPING_LIST_ICON_SIZE, MM::MAPPING_LIST_ICON_SIZE);
    QPainter painter(&pixmap);
    painter.setPen(QPen(QColor(255, 0, 0, 128), 4));
    painter.drawLine(0, 0, pixmap.width(), pixmap.height());
    return QIcon(pixmap);
  }
}

void MainWindow::connectProjectWidgets()
{
  connect(sourceList, &QTreeWidget::itemSelectionChanged, this, &MainWindow::handleSourceItemSelectionChanged);

  connect(sourceList, &QTreeWidget::itemPressed, this, &MainWindow::handleSourceItemSelected);

  connect(sourceList, &QTreeWidget::itemActivated, this, &MainWindow::handleSourceItemSelected);
  // Rename Source with double click
  connect(sourceList, &QTreeWidget::itemDoubleClicked, this, &MainWindow::renameSourceItem);
  // When finish to edit mapping item
  connect(sourceList->itemDelegate(), &QAbstractItemDelegate::commitData, this, &MainWindow::sourceListEditEnd);

  connect(layerList->selectionModel(), &QItemSelectionModel::currentRowChanged, this, &MainWindow::handleLayerItemSelectionChanged);

  connect(layerListModel, &LayerTreeModel::dataChanged, this, &MainWindow::handleLayerItemChanged);

  connect(layerListModel, &LayerTreeModel::layerMoveRequested, this, &MainWindow::moveDroppedLayer);

  connect(layerListModel, &LayerTreeModel::modelReset, this, &MainWindow::updateLayerTreeDecoration);
  connect(layerListModel, &LayerTreeModel::rowsInserted, this, &MainWindow::updateLayerTreeDecoration);
  connect(layerListModel, &LayerTreeModel::rowsRemoved, this, &MainWindow::updateLayerTreeDecoration);

  connect(layerItemDelegate, &LayerItemDelegate::itemDuplicated, this, &MainWindow::duplicateLayerFromList);

  connect(layerItemDelegate, &LayerItemDelegate::itemRemoved, this, &MainWindow::deleteLayerFromList);
  connect(layerItemDelegate, &LayerItemDelegate::groupRemoved, this, &MainWindow::askToDeleteGroup);
  connect(layerListModel, &LayerTreeModel::layersPlaceRequested, this, &MainWindow::placeDroppedLayers);
  connect(layerListModel, &LayerTreeModel::layersCopyRequested, this, &MainWindow::copyDroppedLayers);
  // Queued: the rows are made again once the drop is over.
  connect(layerListModel, &LayerTreeModel::effectDropRequested, this, &MainWindow::dropEffectInLayerList, Qt::QueuedConnection);
  connect(sourceList, &SourceTreeWidget::effectDropRequested, this, &MainWindow::dropEffectOnSource, Qt::QueuedConnection);
  connect(layerListModel, &LayerTreeModel::groupMoveRequested, this, &MainWindow::moveDroppedGroup);
  connect(layerList->selectionModel(), &QItemSelectionModel::selectionChanged, this, &MainWindow::updateGroupActions);

  connect(_preferenceDialog, &PreferenceDialog::settingSaved, this, &MainWindow::updateSettings);
}

void MainWindow::disconnectProjectWidgets()
{
  disconnect(sourceList, &QTreeWidget::itemSelectionChanged, this, &MainWindow::handleSourceItemSelectionChanged);

  disconnect(sourceList, &QTreeWidget::itemPressed, this, &MainWindow::handleSourceItemSelected);

  disconnect(sourceList, &QTreeWidget::itemActivated, this, &MainWindow::handleSourceItemSelected);

  disconnect(layerList->selectionModel(), &QItemSelectionModel::currentRowChanged, this, &MainWindow::handleLayerItemSelectionChanged);

  disconnect(layerListModel, &LayerTreeModel::dataChanged, this, &MainWindow::handleLayerItemChanged);

  disconnect(layerListModel, &LayerTreeModel::layerMoveRequested, this, &MainWindow::moveDroppedLayer);

  disconnect(layerListModel, &LayerTreeModel::modelReset, this, &MainWindow::updateLayerTreeDecoration);
  disconnect(layerListModel, &LayerTreeModel::rowsInserted, this, &MainWindow::updateLayerTreeDecoration);
  disconnect(layerListModel, &LayerTreeModel::rowsRemoved, this, &MainWindow::updateLayerTreeDecoration);

  disconnect(layerItemDelegate, &LayerItemDelegate::itemDuplicated, this, &MainWindow::duplicateLayerFromList);

  disconnect(layerItemDelegate, &LayerItemDelegate::itemRemoved, this, &MainWindow::deleteLayerFromList);
  disconnect(layerItemDelegate, &LayerItemDelegate::groupRemoved, this, &MainWindow::askToDeleteGroup);
  disconnect(layerListModel, &LayerTreeModel::layersPlaceRequested, this, &MainWindow::placeDroppedLayers);
  disconnect(layerListModel, &LayerTreeModel::layersCopyRequested, this, &MainWindow::copyDroppedLayers);
  disconnect(layerListModel, &LayerTreeModel::effectDropRequested, this, &MainWindow::dropEffectInLayerList);
  disconnect(sourceList, &SourceTreeWidget::effectDropRequested, this, &MainWindow::dropEffectOnSource);
  disconnect(layerListModel, &LayerTreeModel::groupMoveRequested, this, &MainWindow::moveDroppedGroup);
  disconnect(layerList->selectionModel(), &QItemSelectionModel::selectionChanged, this, &MainWindow::updateGroupActions);

  disconnect(_preferenceDialog, &PreferenceDialog::settingSaved, this, &MainWindow::updateSettings);
}

uid MainWindow::getItemId(const QTreeWidgetItem& item)
{
  if (isEffectListItem(item) && item.parent())
    return sourceListItemId(*item.parent());
  return sourceListItemId(item);
}

void MainWindow::setItemId(QTreeWidgetItem& item, uid id)
{
  setSourceListItemId(item, id);
}

QTreeWidgetItem* MainWindow::getItemFromId(const QTreeWidget& list, uid id) {
  int row = getItemRowFromId(list, id);
  if (row >= 0)
    return list.topLevelItem( row );
  else
    return nullptr;
}

int MainWindow::getItemRowFromId(const QTreeWidget& list, uid id)
{
  for (int row=0; row<list.topLevelItemCount(); row++)
  {
    QTreeWidgetItem* item = list.topLevelItem(row);
    if (getItemId(*item) == id)
      return row;
  }

  return (-1);
}

uid MainWindow::currentLayerItemId() const
{
  return layerListModel->getItemId(currentSelectedIndex);
}

QIcon MainWindow::createColorIcon(const QColor &color) {
  QPixmap pixmap(100,100);
  pixmap.fill(color);
  return QIcon(pixmap);
}

QIcon MainWindow::createFileIcon(const QString& filename) {
  static QFileIconProvider provider;
  return provider.icon(QFileInfo(filename));
}

QIcon MainWindow::createImageIcon(const QString& filename) {
  return QIcon(filename);
}


void MainWindow::setCurrentSource(int uid)
{
  // A free shape is drawn on one source: choosing another one ends it.
  if (_freeShapeTool->isActive() && uid != currentSourceId)
    _freeShapeTool->finish();
  if (uid == NULL_UID)
    removeCurrentSource();
  else {
    if (currentSourceId != uid) {
      currentSourceId = uid;
      // A row of an effect of the source stays selected.
      if (!sourceList->currentItem() || getItemId(*sourceList->currentItem()) != uid)
        sourceList->setCurrentItem( getItemFromId(*sourceList, uid) );
      sourcePropertyPanel->setCurrentWidget(sourceGuis[uid]->getPropertiesEditor());
    }
    _hasCurrentSource = true;
  }
  updateSourceCanvasContent();
  updateCuePanel();
}

void MainWindow::setCurrentLayer(int uid)
{
  if (uid == NULL_UID)
    removeCurrentLayer();
  else {
    _currentGroupId = NULL_UID;
    if (currentLayerId != uid) {
      currentLayerId = uid;
      currentSelectedIndex = layerListModel->layerIndex(uid, MM::IconAndNameColum);
      // A row under the layer, such as its effect, stays selected.
      if (layerListModel->layerIdOf(layerList->currentIndex()) != uid)
        selectLayerRow(currentSelectedIndex);
      layerPropertyPanel->setCurrentWidget(layerGuis[uid]->getPropertiesEditor());
    }
    _hasCurrentLayer = true;
  }
  updateCuePanel();
}

void MainWindow::removeCurrentSource() {
  _freeShapeTool->finish();
  _hasCurrentSource = false;
  currentSourceId = NULL_UID;
  sourceList->clearSelection();
  updateSourceCanvasContent();
  updateCuePanel();
}

void MainWindow::removeCurrentLayer() {
  _hasCurrentLayer = false;
  currentLayerId = NULL_UID;
  layerList->clearSelection();
  updateCuePanel();
}

void MainWindow::setPanelsShown(PanelsShown shown)
{
  // Keep the heights chosen while both were shown, to give them back.
  if (_panelsShown == PanelsShown::Both && bottomPanel->isVisibleTo(this))
    _bothPanelsSizes = editorSplitter->sizes();
  _panelsShown = shown;

  canvasSplitter->setVisible(shown != PanelsShown::Bottom);
  bottomPanel->setVisible(shown != PanelsShown::Editor);
  bottomPanel->setEditorShown(shown != PanelsShown::Bottom);
  if (shown == PanelsShown::Both) {
    QList<int> sizes = _bothPanelsSizes;
    if (sizes.size() != 2 || sizes.at(0) <= 0 || sizes.at(1) <= 0) {
      const int height = qMax(editorSplitter->height(), int(DEFAULT_HEIGHT));
      sizes = { height - BOTTOM_PANEL_DEFAULT_HEIGHT, BOTTOM_PANEL_DEFAULT_HEIGHT };
    }
    editorSplitter->setSizes(sizes);
  }

  QAction* checked = shown == PanelsShown::Editor ? panelsEditorAction
                   : shown == PanelsShown::Bottom ? panelsBottomAction
                                                  : panelsBothAction;
  checked->setChecked(true);
}

void MainWindow::updateCuePanel()
{
  disconnect(_cueLayerConnection);
  Source::ptr source;
  if (contentTab->currentWidget() == layerSplitter) {
    if (Layer::ptr layer = getCurrentLayer()) {
      source = layer->getSource();
      // A layer can be given another source: show the cues of the new one.
      _cueLayerConnection = connect(layer.data(), &Layer::settingChanged, this,
                                    [this](uid, const QString& path, const QVariant&) {
                                      if (path == QLatin1String(ProjectLabels::SOURCE_ID))
                                        updateCuePanel();
                                    });
    }
  }
  else if (_hasCurrentSource) {
    source = getCurrentSource();
  }
  cuePanel->setSource(source.data());
}

void MainWindow::startOscReceiver()
{
  std::ostringstream os;
  os << oscListeningPort;
#if QT_VERSION >= 0x050500
  QMessageLogger(__FILE__, __LINE__, 0).info() << "OSC port: " << oscListeningPort;
#else
  QMessageLogger(__FILE__, __LINE__, 0).debug() << "OSC port: " << oscListeningPort;
#endif
  osc_interface.reset(new OscInterface(oscListeningPort, oscAcceptNetwork));
  if (oscListeningPort != 0)
  {
    osc_interface->start();
  }
  // Empty the queue of received messages at a fixed pace. A timer without an
  // interval fires as fast as the event loop turns and keeps a processor core
  // busy even when nothing happens (issue #555). The timer is created once and
  // reused when the receiver is restarted, e.g. after a change of port.
  if (!osc_timer)
  {
    osc_timer = new QTimer(this);
    connect(osc_timer, &QTimer::timeout, this, &MainWindow::pollOscInterface);
  }
  osc_timer->start(MM::OSC_POLLING_INTERVAL);
}

void MainWindow::setIgnoredMidiPorts(const QStringList& ports)
{
  settings.setValue("midiIgnoredPorts", ports);
  _midiInterface->setIgnoredPorts(ports);
}

bool MainWindow::setOscPort(int port)
{
  if (port <= 1023 || port > 65535)
  {
    qWarning() << "OSC port is out of range: " << port << Qt::endl;
    return false;
  }
  oscListeningPort = port;
  startOscReceiver();
  return true;
}

int MainWindow::getOscPort() const
{
  return oscListeningPort;
}

void MainWindow::setVerbose(bool verbose)
{
  if (osc_interface)
    osc_interface->setVerbose(verbose);
}

bool MainWindow::setOscPort(QString portNumber)
{
  bool ok;
  int port = portNumber.toInt(&ok);
  if (ok)
  {
    return setOscPort(port);
  }
  else
  {
    qWarning() << "OSC port is not a number: " << portNumber << Qt::endl;
    return false;
  }
  return true;
}

#ifdef HAVE_MCP
void MainWindow::startMcpServer()
{
  if (mcpListeningPort == 0)
  {
    // Disabled (the default): tear down any running server so that setting the
    // port to 0 at runtime actually stops listening.
    mcp_server.reset();
    QMessageLogger(__FILE__, __LINE__, 0).info() << "MCP server disabled (port 0).";
    return;
  }

  if (mcp_server.isNull())
    mcp_server.reset(new McpServer(this));

  quint16 boundPort = mcp_server->start(static_cast<quint16>(mcpListeningPort));
  if (boundPort != 0)
  {
    // The token is never written to the log: clients read it from the connection file.
    QString origin;
    if (mcp_server->isTokenFromEnvironment())
      origin = mcp_server->token().isEmpty()
          ? QString(" It requires no token: %1 is empty.").arg(McpAccess::TOKEN_VARIABLE)
          : QString(" Its token is that of %1.").arg(McpAccess::TOKEN_VARIABLE);
    if (mcp_server->connectionFile().isEmpty())
      qWarning().noquote() << QString("MCP server listening on http://localhost:%1/mcp, but its connection file "
                                      "could not be written to %2.%3")
                                .arg(boundPort).arg(QDir::toNativeSeparators(McpAccess::connectionFilePath()), origin);
    else
      QMessageLogger(__FILE__, __LINE__, 0).info().noquote()
        << QString("MCP server listening on http://localhost:%1/mcp. Its port and token are in %2.%3")
             .arg(boundPort).arg(QDir::toNativeSeparators(mcp_server->connectionFile()), origin);
  }
  else
    qWarning() << "MCP server could not start on port" << mcpListeningPort;
}

bool MainWindow::setMcpPort(int port)
{
  if (port != 0 && (port <= 1023 || port > 65535))
  {
    qWarning() << "MCP port is out of range: " << port << Qt::endl;
    return false;
  }
  mcpListeningPort = port;
  startMcpServer();
  return true;
}

int MainWindow::getMcpPort() const
{
  return mcpListeningPort;
}

bool MainWindow::setMcpPort(QString portNumber)
{
  bool ok;
  int port = portNumber.toInt(&ok);
  if (ok)
  {
    return setMcpPort(port);
  }
  else
  {
    qWarning() << "MCP port is not a number: " << portNumber << Qt::endl;
    return false;
  }
}
#endif // HAVE_MCP

void MainWindow::pollOscInterface()
{
    // FIXME: we should now use its QObject signals instead of polling it
  osc_interface->consume_commands(*this);
}

LinkTarget MainWindow::performanceModeTarget()
{
  return LinkTarget::of(LinkTarget::ProjectElement, NULL_UID, ProjectLabels::PERFORMANCE);
}

LinkTarget MainWindow::muteAllSoundTarget()
{
  return LinkTarget::of(LinkTarget::ProjectElement, NULL_UID, ProjectLabels::MUTED);
}

LinkTarget MainWindow::generalVolumeTarget()
{
  return LinkTarget::of(LinkTarget::ProjectElement, NULL_UID, ProjectLabels::VOLUME);
}

LinkTarget MainWindow::blackOutTarget()
{
  return LinkTarget::of(LinkTarget::ProjectElement, NULL_UID, ProjectLabels::OUTPUT_HIDDEN);
}

LinkTarget MainWindow::generalOpacityTarget()
{
  return LinkTarget::of(LinkTarget::ProjectElement, NULL_UID, ProjectLabels::OUTPUT_OPACITY);
}

LinkTarget MainWindow::linkLevelsTarget()
{
  return LinkTarget::of(LinkTarget::ProjectElement, NULL_UID, ProjectLabels::LEVELS_LINKED);
}

void MainWindow::triggerBlackOut(bool checked)
{
  // While learning, a click chooses the blackout to receive the next trigger, instead of switching it.
  if (_learnMode->isActive())
  {
    QSignalBlocker blocker(blackOutAction);
    blackOutAction->setChecked(mappingManager->isOutputHidden());
    _learnMode->choose(blackOutTarget());
    return;
  }
  mappingManager->setOutputHidden(checked);
}

void MainWindow::triggerLinkLevels(bool checked)
{
  if (_learnMode->isActive())
  {
    QSignalBlocker blocker(linkLevelsAction);
    linkLevelsAction->setChecked(mappingManager->areLevelsLinked());
    _learnMode->choose(linkLevelsTarget());
    return;
  }
  mappingManager->setLevelsLinked(checked);
}

void MainWindow::showOutputLevel()
{
  if (mappingManager && outputWindow)
    outputWindow->getCanvas()->setOutputLevel(mappingManager->playedOpacity(), mappingManager->isOutputHidden());
}

void MainWindow::triggerMuteAllSound(bool checked)
{
  // While learning, a click chooses the mute to receive the next trigger, instead of switching it.
  if (_learnMode->isActive())
  {
    QSignalBlocker blocker(muteAllSoundAction);
    muteAllSoundAction->setChecked(mappingManager->isMuted());
    _learnMode->choose(muteAllSoundTarget());
    return;
  }
  mappingManager->setMuted(checked);
}

void MainWindow::showSound()
{
  if (!mappingManager)
    return;
  const bool muted = mappingManager->isMuted();
  const double volume = mappingManager->volume();
  const bool hidden = mappingManager->isOutputHidden();
  const double opacity = mappingManager->outputOpacity();
  const bool linked = mappingManager->areLevelsLinked();
  const bool learning = _learnMode && _learnMode->isActive();

  // The level as a percent of the course of the slider, and in decibels for a sound engineer.
  const double gain = MappingManager::gainForVolume(volume);
  const int percent = qRound(volume * PERCENT);
  const QString level = gain > 0.0
      ? tr("%1% (%2 dB)").arg(percent).arg(qRound(MappingManager::gainInDecibels(gain)))
      : tr("%1% (silent)").arg(percent);
  const QString brightness = tr("%1%").arg(qRound(opacity * PERCENT));

  // A button of the zone: its icon white, or grey when cut off or off, its tooltip, its outline.
  const auto showButton = [this, learning](QAction* action, QToolButton* button, const QIcon& icon, bool on,
                                           bool grey, const QString& tip, const LinkTarget& target,
                                           bool darkWhenChecked = false) {
    QSignalBlocker blocker(action);
    action->setChecked(on);
    action->setIcon(grey ? ControlZone::greyIcon(icon) : icon);
    action->setToolTip(tip);
    if (!button)
      return;
    ControlZone::showButtonLearning(button, learning, learning && _learnMode->isChosen(target), darkWhenChecked);
    QStringList lines { tip };
    if (_learnMode)
      lines << _learnMode->triggerLines(target);
    button->setToolTip(lines.join(QChar('\n')));
  };

  if (muteAllSoundAction)
    // The level the sound comes back at, so that it never comes back louder than expected.
    showButton(muteAllSoundAction, controlZone ? controlZone->soundButton() : nullptr,
               QIcon(muted ? ":/sound-muted" : ":/sound"), muted, muted,
               muted ? tr("Unmute All Sound: back at %1").arg(level) : tr("Mute All Sound"),
               muteAllSoundTarget());
  if (blackOutAction)
    showButton(blackOutAction, controlZone ? controlZone->imageButton() : nullptr,
               QIcon(hidden ? ":/hidden-mapping" : ":/visible-mapping"), hidden, hidden,
               hidden ? tr("Show the Output Again: back at %1").arg(brightness) : tr("Black Out the Output"),
               blackOutTarget());
  if (linkLevelsAction)
    // Linked: the chain on a dark background. Unlinked: the chain crossed out. White in both, so
    // that it reads as a button; the brace beside it is grey while unlinked.
    showButton(linkLevelsAction, controlZone ? controlZone->linkButton() : nullptr,
               QIcon(linked ? ":/link-levels" : ":/unlink-levels"), linked, false,
               linked ? tr("Unlink Opacity and Volume")
                      : tr("Link Opacity and Volume: the opacity leads the volume"),
               linkLevelsTarget(), true);

  if (controlZone)
  {
    controlZone->showLinked(linked);
    const auto showSlider = [this, learning](LevelSlider* slider, double value, bool pale, const QString& tip,
                                             const LinkTarget& target) {
      slider->showLevel(value);
      slider->showPale(pale);
      slider->showLearning(learning, learning && _learnMode->isChosen(target));
      QStringList lines { tip };
      if (_learnMode)
        lines << _learnMode->triggerLines(target);
      slider->setToolTip(lines.join(QChar('\n')));
    };
    QString opacityTip = hidden ? tr("General opacity: %1, once the output is back").arg(brightness)
                                : tr("General opacity: %1").arg(brightness);
    if (linked)
      opacityTip += QChar('\n') + tr("Moves the volume too; Shift and drag to move the image alone");
    showSlider(controlZone->imageSlider(), opacity, hidden, opacityTip, generalOpacityTarget());
    // Linked and blacked out, the sound is silenced with the image: its slider is pale too.
    showSlider(controlZone->soundSlider(), volume, muted || (linked && hidden),
               muted ? tr("General volume: %1, once the sound is back").arg(level)
                     : tr("General volume: %1").arg(level),
               generalVolumeTarget());
  }

  if (soundMutedLabel)
  {
    soundMutedLabel->setVisible(muted);
    soundMutedLabel->setToolTip(tr("Click to give the sound back, at %1").arg(level));
  }
  if (outputBlackLabel)
  {
    outputBlackLabel->setVisible(hidden);
    outputBlackLabel->setToolTip(tr("Click to show the output again, at %1").arg(brightness));
  }
}

void MainWindow::triggerPerformanceMode(bool checked)
{
  // While learning, a click chooses the mode to receive the next trigger, as for the eye of
  // a layer, instead of switching it.
  if (_learnMode->isActive())
  {
    QSignalBlocker blocker(performanceModeAction);
    performanceModeAction->setChecked(mappingManager->isPerformanceMode());
    _learnMode->choose(performanceModeTarget());
    return;
  }
  mappingManager->setPerformanceMode(checked);
}

void MainWindow::showPerformanceMode(bool performance)
{
  // A copy on entering, then none: a write to the disk at the wrong time skips frames.
  if (performance)
    _recovery->copyNow();
  _recovery->setPaused(performance);

  // Nothing is drawn in performance mode: the shape drawn so far is kept.
  if (performance)
    _freeShapeTool->finish();
  {
    QSignalBlocker blocker(performanceModeAction);
    performanceModeAction->setChecked(performance);
  }
  showPerformanceButton();

  // The commands that add, delete or change a shape, with the reason in their tooltip.
  const QString shortcut = performanceModeAction->shortcut().toString(QKeySequence::NativeText);
  for (QAction* action : editCommandsGroup->actions())
  {
    if (performance)
    {
      action->setProperty("editToolTip", action->toolTip());
      action->setToolTip(tr("%1\nLocked in performance mode: %2 goes back to edit mode.")
                         .arg(action->toolTip(), shortcut));
    }
    else if (action->property("editToolTip").isValid())
    {
      action->setToolTip(action->property("editToolTip").toString());
      action->setProperty("editToolTip", QVariant());
    }
  }
  editCommandsGroup->setEnabled(!performance);
  // A click in the undo history would go back as Undo does: the history stays in sight, greyed.
  if (undoView)
  {
    undoView->setEnabled(!performance);
    undoView->setToolTip(performance ? tr("Locked in performance mode") : QString());
  }
  LayerItemDelegate::setPerformanceMode(performance);
  layerList->viewport()->update();

  performanceBannerText->setText(tr("Performance mode: shapes are locked. %1 goes back to edit mode.").arg(shortcut));
  performanceBanner->setVisible(performance);
  performanceLabel->setVisible(performance);
  updateWindowTitle();
  statusBar()->showMessage(performance ? tr("Performance mode: shapes are locked")
                                       : tr("Edit mode: shapes can be changed"), STATUS_MESSAGE_MS);

  // The vertices drawn as locked, and the settings of the shapes greyed in the inspector.
  Inspector::refreshEditable();
  updateCanvases();
}

void MainWindow::showPerformanceButton()
{
  QWidget* button = mainToolBar ? mainToolBar->widgetForAction(performanceModeAction) : nullptr;
  if (!button)
    return;
  // Red when on; while learning, outlined in blue like every control one can link, filled when chosen.
  const bool learning = _learnMode && _learnMode->isActive();
  const bool chosen = learning && _learnMode->isChosen(performanceModeTarget());
  QString style = QStringLiteral("#performanceButton:checked { background-color: %1; border-radius: 3px; }")
      .arg(MM::PERFORMANCE_COLOR.name());
  if (learning)
    style += QStringLiteral(" #performanceButton { border: 2px solid %1; border-radius: 3px; %2 }")
        .arg(MM::LEARN_COLOR.name(),
             chosen ? QStringLiteral("background-color: %1;").arg(MM::LEARN_COLOR.name()) : QString());
  button->setStyleSheet(style);

  // The triggers linked to it, as on the other controls one can link.
  QStringList lines { performanceModeAction->toolTip() };
  if (_learnMode)
    lines << _learnMode->triggerLines(performanceModeTarget());
  button->setToolTip(lines.join(QChar('\n')));
}

bool MainWindow::refuseInPerformanceMode()
{
  if (!mappingManager->isPerformanceMode())
    return false;
  statusBar()->showMessage(tr("Locked in performance mode: %1 goes back to edit mode.")
                           .arg(performanceModeAction->shortcut().toString(QKeySequence::NativeText)),
                           STATUS_MESSAGE_MS);
  return true;
}

bool MainWindow::dropsMediaInPerformanceMode(const QMimeData* mimeData)
{
  if (!mimeData || !mimeData->hasUrls() || !mappingManager->isPerformanceMode())
    return false;
  for (const QUrl& url : mimeData->urls())
  {
    const QString fileName = url.toLocalFile();
    if (!fileName.isEmpty() && !fileSupported(fileName, MM::FILE_EXTENSION))
      return refuseInPerformanceMode();
  }
  return false;
}

void MainWindow::duplicateLayerFromList(uid layerId)
{
  if (!refuseInPerformanceMode())
    duplicateLayer(layerId);
}

void MainWindow::deleteLayerFromList(uid layerId)
{
  if (!refuseInPerformanceMode())
    deleteLayer(layerId);
}

void MainWindow::exitFullScreen()
{
  // Opened by the test signal, the output hides with it.
  displayTestSignalAction->setChecked(false);
  // An ordinary window stays: Escape only brings MapMap back from a covered screen.
  if (_outputMode == OutputMode::Screen)
    setOutputMode(_outputModeBeforeScreen);
}

void MainWindow::openShortcutWindow()
{
  _shortcutWindow->reload(); // Important for speed
  _shortcutWindow->setVisible(true);
}

void MainWindow::updateSettings()
{
  stickyVerticesAction->setChecked(settings.value("stickyVertices").toBool());
  _recovery->readSettings();
}

// void MainWindow::applyOscCommand(const QVariantList& command)
// {
//   bool VERBOSE = true;
//   if (VERBOSE)
//   {
//     std::cout << "Receive OSC: ";
//     for (int i = 0; i < command.size(); ++i)
//     {
//       if (command.at(i).type()  == QVariant::Int)
//       {
//         std::cout << command.at(i).toInt() << " ";
//       }
//       else if (command.at(i).type()  == QVariant::Double)
//       {
//         std::cout << command.at(i).toDouble() << " ";
//       }
//       else if (command.at(i).type()  == QVariant::String)
//       {
//         std::cout << command.at(i).toString().toStdString() << " ";
//       }
//       else
//       {
//         std::cout << "??? ";
//       }
//     }
//     std::cout << std::endl;
//     std::cout.flush();
//   }
//
//   if (command.size() < 2)
//       return;
//   if (command.at(0).type() != QVariant::String)
//       return;
//   if (command.at(1).type() != QVariant::String)
//       return;
//   std::string path = command.at(0).toString().toStdString();
//   std::string typetags = command.at(1).toString().toStdString();
//
//   // Handle all OSC messages here
//   if (path == "/image/uri" && typetags == "s")
//   {
//       std::string image_uri = command.at(2).toString().toStdString();
//       std::cout << "TODO load /image/uri " << image_uri << std::endl;
//   }
//   else if (path == "/add/quad")
//       addMesh();
//   else if (path == "/add/triangle")
//       addTriangle();
//   else if (path == "/add/ellipse")
//       addEllipse();
//   else if (path == "/project/save")
//       save();
//   else if (path == "/project/open")
//       open();
// }

void MainWindow::quitMapMap()
{
  close();
}

}
