/*
 * MainWindow.h
 *
 * (c) 2013-2026 Sofian Audry
 * (c) 2013-2026 Alexandre Quessy
 * (c) 2014-2020 Dame Diongue
 * (c) 2014-2016 Vasilis Liaskovitis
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

#ifndef MAIN_WINDOW_H_
#define MAIN_WINDOW_H_

#include <QtGui>
#include <QtWidgets>
#include <QMediaDevices>
#include <QCameraDevice>
#include <QTimer>
#include <QElapsedTimer>
#include <QVariant>
#include <QMap>
#include <QMessageLogger>

#include "MM.h"

#include "MapperGLCanvas.h"
#include "MapperGLCanvasToolbar.h"
#include "MidiInterface.h"
#include "OscInterface.h"
#ifdef HAVE_GAMEPAD
#include "GamepadInterface.h"
#endif
#ifdef HAVE_MCP
#include "McpServer.h"
#endif

#include "OutputGLWindow.h"
#include "OutputScreen.h"
#include "PanelsShown.h"
#include "ConsoleWindow.h"

#include "MappingManager.h"
#include "Generators.h"
#include "LayerItemDelegate.h"
#include "LayerTreeModel.h"
#include "SourceTreeWidget.h"
#include "SourceListItem.h"
#include "SourceItemDelegate.h"
#include "EffectInspector.h"

#include "SourceGui.h"
#include "FreeShapeTool.h"
#include "HandleModeChoice.h"
#include "LearnMode.h"
#include "LinkKeys.h"
#include "LinksWindow.h"

namespace mmp {

class BottomPanel;
class CuePanel;
class PreferenceDialog;
class ProjectRecovery;
class RecoveryFolder;
struct EffectTypeInfo;
class AboutDialog;
class ShortcutWindow;
class LevelSlider;
class ControlZone;

/**
 * This is the main window of MapMap. It acts as both a view and a controller interface.
 */
class MainWindow: public QMainWindow
{
Q_OBJECT

public:
  // Constructor.
  MainWindow();

  // Destructor.
  ~MainWindow();

  // XXX Unused.
  //void applyOscCommand(const QVariantList& command);

protected:
  // Events ///////////////////////////////////////////////////////////////////////////////////////////////////
  void closeEvent(QCloseEvent *event);
  void showEvent(QShowEvent *event) override;
  void keyPressEvent(QKeyEvent *event);
  bool eventFilter(QObject *object, QEvent *event);

  void dragEnterEvent(QDragEnterEvent *event);
  void dragMoveEvent(QDragMoveEvent *event);
  void dragLeaveEvent(QDragLeaveEvent *event);
  void dropEvent(QDropEvent *event);

  // Slots ////////////////////////////////////////////////////////////////////////////////////////////////////
private slots:

  // Menus slots.
  // File menu.
  void newFile();
  void open();
  bool save();
  bool saveAs();
  void importMedia();
  void openCameraDevice();
  /// Adds a source of a type of the SourceTypeRegistry, with its default settings.
  uid addSourceOfType(const QString& typeId);
  void addSyphon();
  void about();
  void updateStatusBar();
  void showMenuBar(bool shown);
  void openRecentFile();
  /// Lists the backup copies of the open project, from the File menu, and opens the one chosen.
  void recoverBackupCopy();
  void clearRecentFileList();
  void openRecentVideo();
  void quitMapMap();
  // Edit menu.
  void deleteItem();
  // Context menu for mappings.
  void duplicateLayerItem();
  void deleteLayerItem();
  void renameLayerItem();
  void setLayerItemLocked(bool locked);
  void setLayerItemHide(bool hide);
  void setLayerItemSolo(bool solo);
  void loadLayerMedia();
  void transformActionLayerItem();
  void reorderLayerItem();
  // Context menu for sources
  void deleteSourceItem();
  void renameSourceItem();
  void sourceListEditEnd(QWidget* editor);

  // Widget callbacks.
  void handleSourceItemSelectionChanged();
//  void handleItemDoubleClicked(QListWidgetItem* item);
  void handleLayerItemSelectionChanged(const QModelIndex &index);
  void handleLayerItemChanged(const QModelIndex &index);
  /// Mirrors a project move in the tree, selection and canvases.
  void showLayerMove(uid layerId, int from, int to);
  /// Follows a change of the groups of the project: puts the rows of the layers in the order
  /// of the stack, follows the settings of each group, and redraws.
  void showStackChange();
  /// Redraws when a group is shown, hidden, isolated, locked or faded.
  void groupPropertyChanged(uid id, QString propertyName, QVariant value);
  /// Shows the triangle and the indentation of the list of layers only when a row is under a
  /// layer or a group, and folds each group as it was left.
  void updateLayerTreeDecoration();
  /// Puts the rows of the list of layers in the order of the stack, under their groups, and
  /// selects again the row of the current layer or group.
  void syncLayerList();
  /// Follows the folding of a row of the list of layers: a group keeps it in the project, the
  /// row of the effects of a group for the time of the session.
  void followLayerRowFold(const QModelIndex& index, bool collapsed);
  /// Unfolds a row under a group in the list of layers, unless it is the row of the effects of
  /// the group and was left folded.
  void unfoldLayerRow(const QModelIndex& index);
  void selectLayerRow(const QModelIndex& index);
  /// Shows the triangle and the indentation of the list of sources only when a source has an effect.
  void updateSourceTreeDecoration();
  /// Makes the rows of the effects of the source, layer or group that sent it again.
  void handleElementEffectsChanged(uid elementId);
  /// Marks the project modified when a setting it saves changed, and makes the rows of the
  /// effects of the sender again when the switch of one changed.
  void handleElementSettingChanged(uid elementId, const QString& path, const QVariant& value);
  void handleSourceItemSelected(QTreeWidgetItem* item);
  void handleSourceChanged(Source::ptr source);

  // Fits a Syphon source's input shapes to its real resolution once known.
  void autoFitSyphonInputShapes(int sourceId, int width, int height);

  // Fits a Video/Camera source's input shapes to its real resolution once known.
  void autoFitVideoInputShapes(int sourceId, int width, int height);

  // Fits the input shapes of a generator to the new size of its image.
  void autoFitGeneratorInputShapes(int sourceId, int oldWidth, int oldHeight, int newWidth, int newHeight);

  // Called with the path of a setting that changed (the property name for a top-level setting).
  void layerPropertyChanged(uid id, QString propertyName, QVariant value);
  void sourcePropertyChanged(uid id, QString propertyName, QVariant value);

  // Shows the new icon of a source in the list of sources.
  void sourceIconChanged(uid id);


  // Other.
  void pollOscInterface();
  /// Escape: leaves the screen covered by the output, and turns the test signal off.
  void exitFullScreen();

  /// The button, the command or the shortcut of the performance mode: switches it, or, while
  /// learning, chooses it to receive the next trigger.
  void triggerPerformanceMode(bool checked);

  /// The button, the command or the shortcut that silences all the sound: switches it, or,
  /// while learning, chooses it to receive the next trigger.
  void triggerMuteAllSound(bool checked);
  void triggerBlackOut(bool checked);
  void triggerLinkLevels(bool checked);

  /// Shows the mode of the project: the button and the command, the banner, the label of the
  /// status bar, the title, the disabled commands and the locked shapes.
  void showPerformanceMode(bool performance);

  /// The duplicate and delete buttons of the list of layers, refused in performance mode.
  void duplicateLayerFromList(uid layerId);
  void deleteLayerFromList(uid layerId);

  /// Ctrl+F: covers the chosen screen with the output, or goes back to how it was shown before.
  void toggleOutputFillsScreen();
  /// Rebuilds the list of screens and follows the chosen screen when screens are plugged or unplugged.
  void updateOutputScreens();
  /// Shows the test signal, and opens the output when it is hidden.
  void setDisplayTestSignal(bool display);

  // Some help links
  void documentation() {
      QDesktopServices::openUrl(QUrl(MM::WEBSITE_URL));
  }
  // Send us feedback
  void sendFeedback() {
      QDesktopServices::openUrl(QUrl("mailto:mapmap@artpluscode.com"));
  }
  // Professional services and custom development by Art Plus Code, the company
  // that sponsors MapMap (video mapping installations, custom features,
  // integration, training and paid support).
  void professionalServices() {
      QDesktopServices::openUrl(QUrl(MM::SERVICES_URL));
  }
  // Support the project with a donation (consolidated on Open Collective).
  void donate() {
      QDesktopServices::openUrl(QUrl(MM::DONATE_URL));
  }
  // Report an issues
  void reportBug() {
      QDesktopServices::openUrl(QUrl("https://github.com/mapmapteam/mapmap/issues/new"));
  }

  void openShortcutWindow();

  /// Shows the first-run / onboarding welcome dialog.
  void showWelcomeDialog();

  void updateSettings();

public slots:

  // Layer creation.
  void addMesh();
  void addTriangle();
  void addEllipse();

  /**
   * Adds a layer of free shapes on the current source: its output outline goes through the
   * given vertices, curved by their handles, and its input outline is the same drawing, the
   * largest that fits in the image of the source, in its middle. Returns false, and adds nothing,
   * without a current source or with fewer than three vertices.
   */
  bool addFreeShape(const PathData& data);

  /// Shows the Media tab of a layer the user just made.
  void showNewLayerMedia(uid layerId);

  /**
   * Adds a vertex to the free shape of the layer on its side from vertex side to the next one, at
   * t, from 0 at its start to 1 at its end, without changing its curve, as a step of the undo
   * history. Returns false for a layer that is not a free shape.
   */
  bool insertFreeShapePoint(uid layerId, int side, qreal t);

  /**
   * Makes a corner of the free shape of the layer smooth, and a smooth vertex a corner, as a step
   * of the undo history. Returns false for a layer that is not a free shape.
   */
  bool toggleFreeShapePoint(uid layerId, int index);

  /**
   * Gives a vertex of the free shape of the layer other handles, as offsets from it, as a step of
   * the undo history. The steps of one drag merge, until the one given as its last.
   */
  bool setFreeShapeHandles(uid layerId, int index, const QPointF& handleIn, const QPointF& handleOut,
                           bool lastOfDrag);

  /**
   * Removes a vertex of the free shape of the layer, as a step of the undo history. Returns false,
   * and changes nothing, for a layer that is not a free shape or one of three vertices.
   */
  bool removeFreeShapePoint(uid layerId, int index);

  // CRUD.

  /// Clears all mappings and sources, and the history of what can be undone.
  bool clearProject();

  /// Closes MapMap without asking to save the changes of the project, which are lost.
  void closeDiscardingChanges();

  /**
   * Closes MapMap for a remote control (MCP, OSC), without asking to save when
   * @a discardChanges is true. Asked before this window is first shown, while MapMap
   * starts, the close waits until it is: closing a window not shown yet would not quit,
   * and the window would then be shown.
   */
  void requestQuit(bool discardChanges);

  /// Marks the project as modified (eg. by an undoable command).
  void windowModified();

  /// Asks the user for the output resolution of the project.
  void showOutputResolutionDialog();

  /**
   * Sets the output resolution of the project (see
   * MappingManager::getOutputResolution()) and updates the views. An invalid
   * size gives the default resolution.
   */
  void setOutputResolution(const QSize& resolution);

  /**
   * Returns the output resolution of new projects, set in the preferences:
   * a fixed size, or the resolution of the output screen.
   */
  QSize defaultOutputResolution() const;

  /**
   * Returns the resolution, in physical pixels, of the screen chosen for the
   * output window, or an invalid size if there is none.
   */
  QSize outputScreenResolution() const;

  /// Makes the input editor frame the image of the current source.
  void updateSourceCanvasContent();

  /// Returns the output frame: the rectangle shown by the output window.
  QRectF getOutputFrame() const;

  /**
   * Returns where a new shape goes in the output frame: in its middle, at a
   * fraction of its size, with the proportions of an image of the given size
   * (any proportions for an empty size: color sources).
   */
  QRectF newShapeOutputRect(const QSizeF& contentSize) const;

  /**
   * Moves the shapes of a source placed while its frame size was unknown
   * (defaultSize was assumed) to where they belong with the real frame size.
   * Shapes the user has moved since are left alone.
   */
  void fitDefaultShapesToFrameSize(Source::ptr source, const QSizeF& defaultSize, const QSizeF& frameSize);

  /// Create or replace a media source (or image).
  uid createMediaSource(uid sourceId, QString uri, float x, float y, bool isImage, VideoType type, double rate=1.0);

  /// Create a Syphon source pointing at the given server (macOS only).
  uid createSyphonSource(uid sourceId, const QString& serverUUID,
                         const QString& serverName, const QString& appName);

  // TODO: Remove all these unsed fonctions below

  /*======= Start of Unsed fonctions =======*/
  /// Creates a textured mesh.
  uid createMeshTextureLayer(uid mappingId,
                               uid sourceId,
                               int nColumns, int nRows,
                               const QVector<QPointF> &src, const QVector<QPointF> &dst);

  /// Creates a textured triangle.
  uid createTriangleTextureLayer(uid mappingId,
                                   uid sourceId,
                                   const QVector<QPointF> &src, const QVector<QPointF> &dst);


  /// Creates a textured ellipse.
  uid createEllipseTextureLayer(uid mappingId,
                                  uid sourceId,
                                  const QVector<QPointF> &src, const QVector<QPointF> &dst);

  /*======= End of Unsed fonctions =======*/

  /// Sets visibility of mapping.
  void setLayerVisible(uid mappingId, bool visible);

  /// Sets solo status of mapping.
  void setLayerSolo(uid mappingId, bool solo);

  /// Sets locked attribute of mapping.
  void setLayerLocked(uid mappingId, bool locked);

  /// Deletes/removes a mapping.
  void deleteLayer(uid mappingId);

  /// Moves an existing layer to a valid row and reports success.
  bool moveLayer(uid mappingId, int idx);

  /**
   * Adds a group without layers on top of the stack, named name, or "Group <id>" when name
   * is empty. Returns its id.
   */
  uid createGroup(const QString& name = QString());

  /**
   * Deletes a group. With its layers, they are deleted too; otherwise they stay where they
   * are, out of any group. Returns false for an unknown group.
   */
  bool deleteGroup(uid groupId, bool withLayers);

  /// Clone/duplicate a mapping; returns the id of the copy.
  uid duplicateLayer(uid mappingId);

  /// Deletes/removes a source and all associated mappigns.
  void deleteSource(uid sourceId, bool replace = false);

  /**
   * Puts an effect of a type at index in the effects of a source or a layer, at the end by
   * default and kept within the list, as a command that can be undone. Returns the id of the
   * effect, or NULL_UID when the element does not exist or the type is unknown.
   */
  uid addEffect(LinkTarget::ElementKind element, uid elementId, const QString& typeId, int index = INT_MAX);

  /// Removes an effect from a source or a layer, with the links to its settings, as a
  /// command that can be undone. Returns false when there is no such effect.
  bool removeEffect(LinkTarget::ElementKind element, uid elementId, uid effectId);

  /**
   * Moves an effect of a source or a layer to index in its list, kept within the list, as a
   * command that can be undone; nothing is done when it is already there. Returns false when
   * there is no such effect.
   */
  bool moveEffect(LinkTarget::ElementKind element, uid elementId, uid effectId, int index);

  /// Turns an effect of a source or a layer on or off, as its switch in the inspector does.
  void setEffectEnabled(LinkTarget::ElementKind element, uid elementId, uid effectId, bool on);

  /**
   * Puts an effect of a type in place of an effect of a source or a layer, at its rank, as one
   * command that can be undone. Returns the id of the new effect, or NULL_UID when there is no
   * such effect or the type is unknown.
   */
  uid replaceEffect(LinkTarget::ElementKind element, uid elementId, uid effectId, const QString& typeId);

  /// Removes the effect whose row is selected in the list shown.
  void removeSelectedEffect();

  /// Moves the effect whose row is selected one rank up, so that it applies earlier; its row
  /// stays selected.
  void moveSelectedEffectUp();
  /// Puts in the clipboard the selected effect, or the effects of the selected source or layer.
  void copySelectedEffects();
  /// Adds the effects of the clipboard to the selected source or layer, as one step to undo.
  void pasteEffects();

  /// Moves the effect whose row is selected one rank down, so that it applies later; its row
  /// stays selected.
  void moveSelectedEffectDown();

  /// Updates all canvases.
  void updateCanvases();

	/// Update all mapping guis.
	void updateMappers();

  /**
   * This function is triggered framesPerSeconds() times per second. It makes sure
   * the image is refreshed (updateCanvases()) and performs other necessary operations.
   * The canvases are left alone when nothing can have changed (see canvasesNeedRedraw()).
   */
  void processFrame();

  /// Arms the frame timer for the next frame's deadline on the frame clock.
  void scheduleNextFrame();
  /// Restarts the frame clock from now (eg. after a frame rate change) and
  /// schedules the next frame.
  void restartFrameClock();

  /**
   * Tells the window that something which may change what is displayed just
   * happened (user input, OSC or MCP command): the canvases are then redrawn
   * at every tick for MM::REDRAW_GRACE_PERIOD_AFTER_ACTIVITY milliseconds.
   */
  void notifyActivity();

  /**
   * Returns true if the canvases have to be redrawn at this tick: there was
   * recent activity (see notifyActivity()), or a source shown by a visible
   * layer has a new image (Source::needsRedraw()).
   */
  bool canvasesNeedRedraw() const;

  /**
   * Performs operations related to the playing state, such as making sure to play only sources
   * that are visible.
   */
  void updatePlayingState();

  // Editing toggles.
  /// Sets the frame rate, clamped between MM::MIN_FRAMES_PER_SECOND and
  /// MM::MAX_FRAMES_PER_SECOND. Not saved: see the preferences for that.
  void setFramesPerSecond(qreal fps);
  void enableDisplayControls(bool display);
  void enableDisplaySourceControls(bool display);
  void enableStickyVertices(bool display);
  void displayUndoHistory(bool display);

  // Show Mapping Context Menu
  void showLayerContextMenu(const QPoint &point);
  // Show Source Context Menu
  void showSourceContextMenu(const QPoint &point);

  /// Start playback.
  void play(bool updatePlayPauseActions=true);

  /// Pause playback.
  void pause(bool updatePlayPauseActions=true);

  /// Reset playback.
  void rewind();

private:
  // Internal methods. //////////////////////////////////////////////////////////////////////////////////////

  /// Shows the output window as _outputMode says, on the chosen screen.
  void _applyOutputMode();
  /// Checks the actions of the current mode and of the chosen screen.
  void _updateOutputActions();
  /// Chooses the output screen; kept in the settings when `save` is true.
  void _setOutputScreen(const ScreenIdentity& screen, bool save);
  /// Returns the index of the chosen screen in QGuiApplication::screens(), or -1.
  int _outputScreenIndex() const;
  /// Returns the name of the chosen screen for messages.
  QString _outputScreenName() const;
  /**
   * When `screen` is the screen of this window, asks before covering it, unless
   * the user said not to ask again.
   *
   * @return true when the output may cover `screen`.
   */
  bool _confirmCoveringScreen(QScreen* screen);
  /// Reads how the output was shown when MapMap quit, once this window is shown.
  void _restoreOutputMode();

  // Creation of view elements.
  void createLayout();
  void createActions();
  void createMenus();
  void createLayerContextMenu();
  void createSourceContextMenu();
  void createToolBars();
  void createStatusBar();
  void updateRecentFileActions();
  void updateRecentVideoActions();
  void updateMediaListActions();
  void updateLayerActions();

  // Settings.
  void readSettings();
  void writeSettings();

  // OSC.
  void startOscReceiver();

#ifdef HAVE_MCP
  // MCP server.
  void startMcpServer();
#endif

  // Actions-related.
  bool okToContinue();

  /**
   * Opens the project file @a fileName as the project @a projectFile: its media are found
   * from the folder of @a projectFile, and the window shows its name. A backup copy is opened
   * so, as its project; an empty @a projectFile opens it untitled.
   */
  bool loadProjectFile(const QString& fileName, const QString& projectFile);
  /// Opens the backup copy @a copyFile of @a projectFile, its videos paused, as a modified project.
  bool recoverCopy(const QString& copyFile, const QString& projectFile);
  /**
   * Shows the backup copies of @a projectFile and does what the person chooses. Returns
   * false when nothing was opened: the person chose "Later" or "Cancel".
   */
  bool askRecovery(int mode, const QString& projectFile, const QList<RecoveryFolder>& orphans);
  /// Deletes the backup copies of @a projectFile that no other running MapMap works on.
  void deleteCopiesOf(const QString& projectFile);
  /// Returns the project as it would be saved, for a backup copy.
  QByteArray projectSnapshot() const;

public:
  bool loadFile(const QString &fileName);
  /**
   * Opens a project from the interface: when its MapMap stopped before its changes were
   * saved, first offers to open one of its backup copies instead. The MCP uses loadFile().
   */
  bool openProjectFile(const QString& fileName);
  /**
   * Writes in the log that backup copies wait for @a fileName, or for any project when it is
   * empty, when MapMap does not ask (launched with --performance or --fullscreen).
   */
  void logWaitingRecovery(const QString& fileName) const;
  /// Returns what makes the backup copies of the open project.
  ProjectRecovery* projectRecovery() const { return _recovery; }

  /**
   * At a launch without a project file: for each project whose MapMap stopped before its
   * changes were saved, the latest first, offers to open its latest backup copy.
   */
  void offerRecoveryAtLaunch();
  bool saveFile(const QString &fileName);
  /// Asks before saving over a project of a later format, which may lose what that version
  /// added; returns true to save. Does not ask for any other file.
  bool confirmSaveOverNewerFormat(const QString& fileName);
  void setCurrentFile(const QString &fileName);
  void setCurrentVideo(const QString &filename);
  bool importMediaFile(const QString &fileName, bool isImage = false, bool isCamera = false);
  /// Adds a colour generator of the given colour, as a command that can be undone; false if the colour is invalid.
  bool addColorSource(const QColor& color);

  /// Adds a new source to the project, named after its kind when it has no name, as a
  /// command that can be undone; takes ownership.
  uid addNewSource(Source* source);
  void addLayerItem(uid mappingId);
  void removeLayerItem(uid mappingId);
  void addSourceItem(uid sourceId, const QIcon& icon, const QString& name);
  void updateSourceItem(uid sourceId, const QIcon& icon, const QString& name);

  /**
   * Shows the icon and name of a source in the list, as updateSourceItem() does, without
   * marking the project modified: for a change that is not saved, such as playing or pausing.
   * Returns false when the list has no item for the source.
   */
  bool showSourceItem(uid sourceId, const QIcon& icon, const QString& name);
  void removeSourceItem(uid sourceId);
  void renameLayer(uid mappingId, const QString& name);
  void renameSource(uid sourceId, const QString& name);
  void clearWindow();
  // Check if the file exists
  bool fileExists(const QString& file);
  // Check if the file is supported
  bool fileSupported(const QString& file, bool isImage);
  bool fileSupported(const QString &file, const QString &extension);
  // Locate the file not found
  QString locateMediaFile(const QString& uri, bool isImage);

  static MainWindow* window();

  /// Whether the handle of the current shape rotates, scales, or both.
  HandleModeChoice* handleModeChoice() const { return _handleModeChoice; }

  /// Draws free shapes in the output editor, one click per point (owned by the window).
  FreeShapeTool* freeShapeTool() const { return _freeShapeTool; }

  /// What learning shows and which setting is chosen (owned by the window).
  LearnMode* learnMode() const { return _learnMode; }

  /// While learning, chooses a vertex of the current layer, in the output editor or in the
  /// input editor, to learn the triggers that move it; returns false when not learning.
  bool learnVertex(bool output, int vertexIndex);

  /// Receives the MIDI devices (owned by the window).
  MidiInterface* midiInterface() const { return _midiInterface; }

  /// Ignores the MIDI ports named, and listens to the others; remembered in the settings.
  void setIgnoredMidiPorts(const QStringList& ports);

#ifdef HAVE_GAMEPAD
  /// Receives the game controllers (owned by the window).
  GamepadInterface* gamepadInterface() const { return _gamepadInterface; }
#endif

private:
  // The mode of the handles of the shapes (owned by the window).
  HandleModeChoice* _handleModeChoice = nullptr;

  // Draws free shapes (owned by the window).
  FreeShapeTool* _freeShapeTool = nullptr;

  // Shows that a free shape is being drawn, or that it no longer is: the button, the banner and
  // the cursor of the output editor.
  void showFreeShapeDrawing(bool drawing);

  // Undoes the last command of the history, or, while a free shape is drawn, its last point.
  void undo();

  // Gives Undo and Redo the state of the history, or that of the free shape being drawn.
  void updateUndoActions();

  // Starts drawing a free shape when checked, and finishes it when unchecked.
  void triggerFreeShapeDrawing(bool checked);

  // The state of learning, which the inspectors and the list of layers show.
  LearnMode* _learnMode = nullptr;

  // Listens to the learned keys, and to the keys offered while learning.
  KeyLinkFilter* _keyLinkFilter = nullptr;

  // Starts and stops learning keys.
  QAction* keyboardLearnAction = nullptr;

  // Starts and stops learning MIDI controls and notes.
  QAction* midiLearnAction = nullptr;

  // The banner across the top of the window while learning, so that one sees that keys are
  // being learned rather than acting.
  QWidget* learnBanner = nullptr;

  // The text of the banner: what to do next.
  QLabel* learnBannerText = nullptr;

  // The banner across the top of the window while a free shape is drawn: the gestures, and a
  // button to finish.
  QWidget* drawBanner = nullptr;

  // Goes into performance mode and back (see MappingManager::isPerformanceMode()).
  QAction* performanceModeAction = nullptr;

  // The commands that add, delete, or change the shape of a layer: disabled together in
  // performance mode.
  QActionGroup* editCommandsGroup = nullptr;

  // The red banner across the top of the window in performance mode, and its text.
  QWidget* performanceBanner = nullptr;
  QLabel* performanceBannerText = nullptr;

  // "Performance Mode" in the status bar, in that mode.
  QLabel* performanceLabel = nullptr;

  /// Shows the button of the performance mode: red when on, outlined in blue while learning.
  void showPerformanceButton();

  // Silences the sound of the whole project and gives it back (see MappingManager::isMuted()).
  QAction* muteAllSoundAction = nullptr;

  // Blacks out the whole output and shows it again (see MappingManager::isOutputHidden()).
  QAction* blackOutAction = nullptr;

  // Links the general opacity and the general volume (see MappingManager::areLevelsLinked()).
  QAction* linkLevelsAction = nullptr;

  // The control zone of the toolbar, before Play: the image and the sound of the whole project.
  ControlZone* controlZone = nullptr;

  // "Sound muted" and "Output blacked out" in the status bar: a click gives them back.
  QLabel* soundMutedLabel = nullptr;
  QLabel* outputBlackLabel = nullptr;

  /// Shows the image and the sound of the project: the buttons of the control zone, white, or
  /// grey when cut off, its sliders, pale then, the labels of the status bar, and their
  /// tooltips; outlined in blue while learning.
  void showSound();

  /// Gives the output window the opacity the output is drawn at, and whether it is blacked out.
  void showOutputLevel();

  /// Writes the title of the window: the project, and "Performance" in that mode.
  void updateWindowTitle();

  // Turns the learned keys on and off, so that typing for something else does not change
  // the show.
  QAction* learnedKeysActiveAction = nullptr;

  // Says in the status bar whether the learned keys act, when the project has some.
  QLabel* learnedKeysLabel = nullptr;

  /// Turns the learned keys on or off.
  void setLearnedKeysActive(bool active);

  /// Shows whether the learned keys act.
  void showLearnedKeysState();

  // Lists the links of the project.
  LinksWindow* _linksWindow = nullptr;

  // Opens the list of the links.
  QAction* openLinksAction = nullptr;

  // The automatic mapping with a camera: its window, and the scene seen from the projector.
  QAction* autoMappingAction = nullptr;
  QAction* showAutoMappingImageAction = nullptr;
  QAction* clearAutoMappingImageAction = nullptr;
  // The scene seen from the projector, from the last automatic mapping, and its faces; never saved.
  QImage _autoMappingImage;
  QVector<MapperGLCanvas::Outline> _autoMappingOutlines;
  // The layers made by the automatic mapping since the project was opened (see autoMappingLayers()).
  QVector<uid> _autoMappingLayers;
  // Enables the actions on the scene seen from the projector when there is one, or outlines.
  void _updateAutoMappingActions();
  // How the output was shown before an automatic mapping took it (see beginAutoMappingOutput()).
  bool _autoMappingOutputActive = false;
  OutputMode _outputModeBeforeAutoMapping = OutputMode::Hidden;
  OutputMode _outputModeBeforeScreenBeforeAutoMapping = OutputMode::Hidden;
  ScreenIdentity _outputScreenBeforeAutoMapping;
  bool _outputScreenSavedBeforeAutoMapping = true;

  /// Shows the links again when the window listing them is open.
  void refreshLinksWindow();

  /// Starts or stops learning keys, from the command of the menu.
  void setKeyboardLearning(bool learning);

  /// Starts or stops learning MIDI controls and notes, from the command of the menu.
  void setMidiLearning(bool learning);

  /// Learns a MIDI message for the setting chosen while learning MIDI, or applies it to the
  /// setting of its link.
  void handleMidiMessage(const QString& port, const mmp::MidiMessage& message);

  /// Returns true when a key is the shortcut of a command that starts or stops learning, and
  /// does what the command does.
  bool doLearnShortcut(const QString& key);

  /// Returns the action named in the banner while learning the steps of a point, or an empty
  /// text when the setting chosen has no action of its own.
  QString learnStepText() const;

  // The last value of each MIDI control, by channel and number, for the links that follow its
  // turns (LinkAction::Relative).
  QHash<int, int> _midiControlValues;

  /// Shows the state of learning: the command, the outlines and the status bar.
  void showLearnMode();

  /// Links a key offered while learning to the setting chosen, unless MapMap uses it.
  void learnKey(const QString& key);

  /// Removes the key of the setting chosen while learning.
  void removeLearnedKey();

  /// Applies the link at index of the links of the project.
  void applyLink(int index);

  /// Returns the element and the setting of a target as shown to the user, such as
  /// "Facade: Visible".
  QString linkTargetLabel(const LinkTarget& target) const;

  // The singleton, published as soon as construction starts so that anything
  // triggered from inside the constructor (e.g. restoring the output window in
  // fullscreen repaints OutputGLCanvas, which asks for the main window) gets
  // this instance instead of constructing a second one recursively.
  static MainWindow* _instance;

public:

  // Returns a short version of filename.
  static QString strippedName(const QString &fullFileName);

  // Returns the source icon depending on play/pause state.
  static const QIcon getSourceIcon(Source::ptr source);

private:
  // Connects/disconnects project-specific widgets (sources and mappings).
  void connectProjectWidgets();
  void disconnectProjectWidgets();

  /// Makes the rows of the effects of a source or a layer again, in its list, from its effects.
  void updateEffectRows(LinkTarget::ElementKind element, uid elementId);

  /// Makes the rows of the effects of a source or a layer follow its effects and their switches.
  void followEffects(Element* element);

  /**
   * Shows, in the panel under the list of its kind, the page of an effect of a source or a
   * layer; with effectId NULL_UID, the page of the source or the layer itself.
   */
  void showEffectPage(LinkTarget::ElementKind element, uid elementId, uid effectId);

  /// Gives the effect whose row is selected in the list shown; false when none is.
  bool selectedEffect(LinkTarget::ElementKind* element, uid* elementId, uid* effectId) const;

  /// Gives the Delete, Page Up and Page Down keys to the actions on an effect while the row of
  /// an effect is selected, to those on a layer otherwise, and remembers the effect selected
  /// (see effectInsertRank()).
  void updateEffectActions();

  /// Moves the effect whose row is selected by offset ranks, and selects its row again.
  void moveSelectedEffect(int offset);

  /**
   * Gives the source or the layer whose row, or the row of one of its effects, is selected
   * in the list shown; false when none is.
   */
  bool selectedEffectOwner(LinkTarget::ElementKind* element, uid* elementId) const;

  /**
   * Puts a dragged effect at rank in the effects of a source or a layer, rank counted before
   * the effect leaves its row; with copy, puts a copy there, without links. Refused where the
   * effect cannot be drawn. Selects the effect at its new place.
   */
  void dropEffect(const EffectDrag& drag, LinkTarget::ElementKind element, uid elementId, int rank, bool copy);

  /// Returns true when a dragged effect can be drawn by a source or a layer.
  bool canDropEffect(const EffectDrag& drag, LinkTarget::ElementKind element, uid elementId) const;

  /**
   * Returns the rank where Add Effect puts a new effect in a source or a layer: just after its
   * effect selected last, while that effect or its element stays selected; at the end otherwise.
   */
  int effectInsertRank(LinkTarget::ElementKind element, uid elementId) const;

  /// Selects the row of an effect, which shows its page.
  void selectEffectRow(LinkTarget::ElementKind element, uid elementId, uid effectId);

  /**
   * Fills a menu with the types of effects, to add one to a source or a layer (see
   * effectInsertRank()), or, when replacedEffectId is given, to replace that effect; its title
   * says which.
   */
  void fillEffectTypesMenu(QMenu* menu, LinkTarget::ElementKind element, uid elementId,
                           uid replacedEffectId = NULL_UID);

  /// Adds to a menu the action that adds an effect of a type, or puts it in place of the effect
  /// replacedEffectId when it is given.
  void addEffectTypeAction(QMenu* menu, const EffectTypeInfo* type, LinkTarget::ElementKind element, uid elementId,
                           uid replacedEffectId);

  /// Returns the source or the layer that an effect page or a row stands for, or null.
  Element::ptr effectOwner(LinkTarget::ElementKind element, uid elementId) const;

  // Get/set id from list item. The row of an effect stands for its source.
  static uid getItemId(const QTreeWidgetItem& item);
  static void setItemId(QTreeWidgetItem& item, uid id);
  static QTreeWidgetItem* getItemFromId(const QTreeWidget& list, uid id);
  static int getItemRowFromId(const QTreeWidget& list, uid id);
  uid currentLayerItemId() const;

  static QIcon createColorIcon(const QColor& color);
  static QIcon createFileIcon(const QString& filename);
  static QIcon createImageIcon(const QString& filename);

  // GUI elements. ////////////////////////////////////////////////////////////////////////////////////////

  // Menu actions.
  QMenu *fileMenu;
  QMenu *editMenu;
  QMenu *toolsMenu;
  QMenu *viewMenu;
  QMenu *windowMenu;
  QMenu *helpMenu;

  // Sub-menus.
  QMenu *outputMenu = nullptr;
  QMenu *recentFileMenu;
  QMenu *addGeneratorMenu;
  QMenu *recentVideoMenu;
  QMenu *layerContextMenu;
  QMenu *sourceContextMenu;

  // Some menus when need to be separated
  QMenu *sourceMenu;
  QMenu *destinationMenu;

  QMenu *_changeLayerMediaMenu;
  /// "Add Effect": the types of effects.
  QMenu *_layerEffectTypesMenu;
  QMenu *_sourceEffectTypesMenu;
  // The flips and rotations of the image, in the menu of the source, in the input editor.
  QMenu* _sourceImageMenu = nullptr;
  /// The menu of the row of an effect.
  QMenu *_effectRowMenu;
  QMenu *_effectRowTypesMenu;
  /// The effect whose row was selected last, kept while the row of its element is selected;
  /// elementId is NULL_UID when there is none.
  struct {
    LinkTarget::ElementKind element;
    uid elementId;
    uid effectId;
  } _lastSelectedEffect = { LinkTarget::LayerElement, NULL_UID, NULL_UID };
  QAction *_importLayerMediaAction;

  // Toolbar.
  QToolBar *mainToolBar = nullptr;

  // Actions.
  QAction *separatorAction;
  QAction *newAction;
  QAction *openAction;
  QAction *importMediaAction;
  QAction *AddCameraAction;
  QAction *addGeneratorAction;
  QAction *addSyphonAction;
  QAction *saveAction;
  QAction *saveAsAction;
  QAction *exitAction;
  QAction *undoAction;
  QAction *redoAction;
  // Mappings context menu actions
  QAction *duplicateLayerAction;
  QAction *deleteLayerAction;
  /// Removes the effect whose row is selected; takes the Delete key from deleteLayerAction meanwhile.
  QAction *removeEffectAction;
  /// Move the effect whose row is selected up or down; take Page Up and Page Down from
  /// layerRaiseAction and layerLowerAction meanwhile.
  QAction *moveEffectUpAction;
  QAction *moveEffectDownAction;
  /// Copies the selected effect, or the effects of the selected source or layer.
  QAction *copyEffectsAction;
  /// Pastes the effects of the clipboard where Add Effect puts an effect.
  QAction *pasteEffectsAction;
  QAction *renameLayerAction;
  QAction *layerSoloAction;
  QAction *layerLockedAction;
  QAction *layerHideAction;
  // Transform.
  QAction *layerRotate90CWAction;
  QAction *layerRotate90CCWAction;
  QAction *layerRotate180Action;
  QAction *layerHorizontalFlipAction;
  QAction *layerVerticalFlipAction;
  // The modes of the handle, in the order of HandleMode, and the command that goes to the next.
  QMenu *handleModeMenu;
  QList<QAction*> handleModeActions;
  QAction *nextHandleModeAction;
  // Choosing a vertex.
  QMenu *verticesMenu;
  QAction *nextVertexAction;
  QAction *previousVertexAction;
  // Layer reordering.
  QAction *layerRaiseAction;
  QAction *layerLowerAction;
  QAction *layerRaiseToTopAction;
  QAction *layerLowerToBottomAction;

  // Sources context menu action
  QAction *deleteSourceAction;
  QAction *renameSourceAction;
  QAction *preferencesAction;
  QAction *aboutAction;
  QAction *clearRecentFileActions;
  QAction *emptyRecentVideos;

  QAction *addMeshAction;
  QAction *addTriangleAction;
  QAction *addEllipseAction;
  // Checked while a free shape is drawn.
  QAction *addFreeShapeAction;
  // In the menu of a vertex of a free shape: removes it.
  QAction *removePointAction;
  // The separator under it.
  QAction *removePointSeparator;

  QAction *playAction;
  QAction *pauseAction;
  QAction *rewindAction;

  // The three modes of the output window, and the button of the toolbar with their menu.
  QAction *outputHiddenAction;
  QAction *outputWindowAction;
  QAction *outputFillsScreenAction;
  QAction *outputButtonAction;
  QActionGroup *outputModeGroup;
  QAction *displayControlsAction;
  QAction *displaySourceControlsAction;
  QAction *displayTestSignalAction;
  QAction *publishSyphonOutputAction;
  QAction *stickyVerticesAction;
  QAction *displayVertexNumbersAction;
  QAction *displayUndoHistoryAction;
  QAction *displayZoomToolAction;
  QAction *openConsoleAction;
  QAction *showMenuBarAction;
  QAction *showToolBarAction;

  QActionGroup *perspectiveActionGroup;
  QAction *mainViewAction;
  QAction *sourceViewAction;
  QAction *destViewAction;

  // What the left of the window shows: the editor, the bottom section, or both.
  QActionGroup *panelsActionGroup;
  QAction *panelsEditorAction;
  QAction *panelsBottomAction;
  QAction *panelsBothAction;

  enum { MaxRecentFiles = 10 };
  enum { MaxRecentVideo = 5 };
  QAction *recentFileActions[MaxRecentFiles];
  QAction *recentVideoActions[MaxRecentVideo];

  // help actions
  QAction *bugReportAction;
  QAction *servicesAction;
  QAction *donateAction;
  QAction *docAction;
  QAction *feedbackAction;
  QAction *shortcutAction;
  QAction *welcomeAction;

  // One action per screen in the output menu, and the chosen screen when it is disconnected.
  QList<QAction *> screenActions;
  QActionGroup *screenActionGroup = nullptr;

  // Canvas zoom actions
  QAction *zoomInAction;
  QAction *zoomOutAction;
  QAction *resetZoomAction;
  QAction *fitToViewAction;
  QAction *outputResolutionAction;

  // Widgets and layout.
  QTabWidget* contentTab;

  QSplitter* sourceSplitter;
  SourceTreeWidget* sourceList;
  QStackedWidget* sourcePropertyPanel;

  QSplitter* layerSplitter;
  QTreeView* layerList;
  QStackedWidget* layerPropertyPanel;

  QUndoView* undoView = nullptr;

  MapperGLCanvas* sourceCanvas;
  MapperGLCanvasToolbar* sourceCanvasToolbar;
  QWidget* sourcePanel;
  MapperGLCanvas* destinationCanvas;
  MapperGLCanvasToolbar* destinationCanvasToolbar;
  QWidget* destinationPanel;

  OutputGLWindow* outputWindow = nullptr;
  ConsoleWindow* consoleWindow;

  QSplitter* mainSplitter;
  QSplitter* canvasSplitter;
  // The editor (canvasSplitter) above, the bottom section under it.
  QSplitter* editorSplitter;
  BottomPanel* bottomPanel;
  CuePanel* cuePanel;
  PanelsShown _panelsShown = PanelsShown::Editor;
  // The heights of the editor and of the bottom section, the last time both were shown.
  QList<int> _bothPanelsSizes;
  // Follows the source of the layer whose cues are shown.
  QMetaObject::Connection _cueLayerConnection;

  // Internal variables. ///////////////////////////////////////////////////////////////////////////////////

  // Recent files
  QStringList recentFiles;
  QStringList recentVideos;

  // Current filename.
  QString curFile;

  /// The backup copies of the open project.
  ProjectRecovery* _recovery = nullptr;
  /// "Recover a Backup Copy…", in the File menu.
  QAction* recoverAction = nullptr;
  /// The line of the backup copies, in the status bar.
  QLabel* recoveryLabel = nullptr;

  /// The project file last opened when it was saved in a later format than this version
  /// writes; empty otherwise, or once saved over.
  QString _newerFormatFile;
  /// The format of that file, such as "1.0.0-beta.3".
  QString _newerFormat;

  // Current video name
  QString curVideo;

  // Settings
  QSettings settings;

  // Model.
  MappingManager* mappingManager;
  LayerTreeModel *layerListModel;
  LayerItemDelegate *layerItemDelegate;
  SourceItemDelegate *sourceItemDelegate;

  /// The pages of the effect of a layer and of a source, in the panels under their lists.
  EffectInspector* _layerEffectInspector;

  /// The pages of the settings of the groups, in the panel of the layers, by id of the group.
  QHash<uid, Inspector*> _groupInspectors;

  /// The group whose row is selected in the list of layers, or NULL_UID.
  uid _currentGroupId = NULL_UID;

  /// Returns what the row of a group shows in the list of layers.
  LayerTreeModel::GroupRow groupRowOf(const Group::ptr& group) const;

  /// Returns the page of the settings of a group, made the first time it is asked for.
  Inspector* groupInspector(uid groupId);

  /// Shows the page of a group, whose row is selected; no layer is current then.
  void setCurrentGroup(uid groupId);

  /// Removes the pages of the groups the project no longer has, or of all of them.
  void removeGroupInspectors(bool all);

  /// Enables or disables the actions on the current layer, which a group does not have.
  void setLayerActionsEnabled(bool enabled);

  /// Puts the layers selected in the list in a new group, named after them (Group).
  void groupSelectedLayers();
  /// Takes the layers of the current group, or of the group of the current layer, out of it.
  void ungroupLayers();
  /// Adds a group without layers, above the current row (New Group).
  void addEmptyGroup();
  /// Deletes a group and its layers, after asking, when it has layers.
  void askToDeleteGroup(uid groupId);
  /// Does what a drop in the list asks, as one step to undo.
  void placeDroppedLayers(const QVector<uid>& layerIds, uid groupId, int index);
  /// Duplicates the layers dropped with the copy key, and puts the copies at the place of the
  /// drop (see LayerTreeModel::layersCopyRequested()), as one step to undo.
  void copyDroppedLayers(const QVector<uid>& layerIds, uid groupId, int index);
  /// Moves an effect dropped onto a layer or a group, or copies it with the copy key, as one
  /// step to undo.
  void dropEffectInLayerList(const mmp::EffectDrag& drag, mmp::LinkTarget::ElementKind element, uid elementId,
                             int rank, bool copy);
  /// Moves an effect dropped onto a source, or copies it with the copy key, as one step to undo.
  void dropEffectOnSource(const mmp::EffectDrag& drag, uid sourceId, int rank, bool copy);
  void moveDroppedGroup(uid groupId, int index);
  void moveDroppedLayer(uid layerId, int row);
  /// Changes the stack as one step to undo, named text. Returns false when nothing changed.
  bool changeStack(const QString& text, const std::function<bool()>& change);
  /// Returns the layers selected in the list, from the top, or else the current layer.
  QVector<uid> selectedLayerIds() const;
  /// Returns the group to ungroup: the current one, or that of the current layer.
  uid groupToUngroup() const;
  /// Returns the place, at the top level of the stack, of the current row.
  int currentStackIndex() const;
  /// Enables Group and Ungroup for what is selected.
  void updateGroupActions();
  /// Selects the row of a group, which shows its page.
  void selectGroupRow(uid groupId);

  QAction* groupLayersAction = nullptr;
  QAction* ungroupLayersAction = nullptr;
  QAction* newGroupAction = nullptr;
  EffectInspector* _sourceEffectInspector;

  // OSC.
  OscInterface::ptr osc_interface;
  int oscListeningPort;
  // When false (default), OSC binds to loopback only; true widens it to all
  // network interfaces. OSC is unauthenticated, so network access is opt-in.
  bool oscAcceptNetwork;
  // When false (default), the OSC /mapmap/quit command is ignored so a remote
  // sender cannot close the application mid-show.
  bool oscAllowQuit;
  QTimer *osc_timer = nullptr;

  // MIDI: every input port, except those ignored in the preferences.
  MidiInterface* _midiInterface = nullptr;

#ifdef HAVE_GAMEPAD
  // Game controllers: every one SDL recognizes.
  GamepadInterface* _gamepadInterface = nullptr;
#endif

#ifdef HAVE_MCP
  // MCP server.
  QScopedPointer<McpServer> mcp_server;
  int mcpListeningPort;
#endif

  // View.

  // The view counterpart of Mappings.
  QMap<uid, LayerGui::ptr> layerGuis;
  QMap<uid, SourceGui::ptr> sourceGuis;

  // Current selected source/mapping.
  uid currentSourceId;
  uid currentLayerId;
  bool _hasCurrentLayer;
  bool _hasCurrentSource;

  // Number of frames per second.
  qreal _framesPerSecond;

  // How the output is shown: in OutputMode::Screen, it may wait for its screen to come back.
  OutputMode _outputMode = OutputMode::Hidden;
  // Where Ctrl+F and Escape go back to from OutputMode::Screen.
  OutputMode _outputModeBeforeScreen = OutputMode::Hidden;
  // The chosen output screen. Empty: the last screen of the list, as before it was retained.
  ScreenIdentity _outputScreenIdentity;
  // False when the screen was chosen for this session only (--output-screen, OSC).
  bool _outputScreenIsSaved = true;
  // True when the output waits for its screen to come back.
  bool _outputScreenIsMissing = false;
  // True when the test signal opened the output, which hides again with it.
  bool _testSignalOpenedOutput = false;
  // True when the command line said how to show the output: the settings do not.
  bool _outputModeGivenAtLaunch = false;
  // True while closing without asking to save the changes (closeDiscardingChanges()).
  bool _closingDiscardingChanges = false;
  // True once the mode of the output was read from the settings, when this window was first shown.
  bool _outputModeRestored = false;
  // True once this window was shown: a remote quit asked before waits for it (see requestQuit()).
  bool _shownOnce = false;
  // A remote quit asked before this window was first shown, done when it is.
  enum class PendingQuit { None, Close, CloseDiscardingChanges };
  PendingQuit _pendingQuit = PendingQuit::None;

  // True iff the play button is currently pressed.
  bool _isPlaying;

  // True iff we are displaying the controls.
  bool _displayControls;

  // True iff we are displaying the borders of all controls of all shapes related to a source.
  bool _displaySourceControls;

  // True iff we want vertices to stick to each other.
  bool _stickyVertices;

  // True iff the vertices of the current layer show their numbers.
  bool _displayVertexNumbers = false;

  bool _displayUndoStack;

  // True iff the input (source) view is the last view the user worked in.
  // Flip and rotate commands then turn the image inside the layer instead of
  // moving the shape in the output.
  bool _transformInInputView;

  // Creates the commands of the handle and of the vertices, and their menus.
  void createShapeActions();

  // Returns the commands that act on a vertex of the current layer.
  QList<QAction*> vertexActions() const;

  // Editor whose vertices the commands choose: the output window when it has the
  // focus, or the last editor the user worked in.
  MapperGLCanvas* editedCanvas() const;

  // Chooses a vertex with a command, then gives the keyboard to its editor.
  void chooseVertexWith(const std::function<void(MapperGLCanvas*)>& choose);

  // Canvas that flip and rotate commands act on (see _transformInInputView).
  MapperGLCanvas* transformTargetCanvas() const;

  // Keeps _transformInInputView in sync with keyboard focus.
  void updateTransformTarget(QWidget* now);

  // Menu bar hidden state
  bool _showMenuBar;

  // Keeps track of the current selected item, wether it's a source or mapping.
  QTreeWidgetItem* currentSelectedItem;
  QModelIndex currentSelectedIndex;
  QTimer *videoTimer;
  // Time since the frame schedule started, and frames scheduled since then.
  QElapsedTimer _frameClock;
  qint64 _frameCount;
  QElapsedTimer *systemTimer;
  // Time elapsed since the last call to notifyActivity().
  QElapsedTimer _activityTimer;
  // Preference dialog
  PreferenceDialog* _preferenceDialog;
  // About dialog
  AboutDialog *_aboutDialog;
  // Shortcut Windows
  ShortcutWindow *_shortcutWindow;

  // UndoStack
  QUndoStack *undoStack;

  // Labels for status bar
  QLabel *destinationZoomLabel;
  QLabel *sourceZoomLabel;
  QLabel *lastActionLabel;
  QLabel *currentMessageLabel;
  QLabel *mousePosLabel;
  QLabel *trueFramesPerSecondsLabel;

  typedef MShape::ShapeType ShapeType ;

public:
  // Accessor/mutators for the view. ///////////////////////////////////////////////////////////////////
  MappingManager& getMappingManager() const { return *mappingManager; }

  /// Returns the target of the links that switch the performance mode.
  static LinkTarget performanceModeTarget();

  /// Returns the targets of the links that silence all the sound and set the general volume.
  static LinkTarget muteAllSoundTarget();
  static LinkTarget generalVolumeTarget();

  /// Returns the targets of the links that black out the output, set the general opacity and
  /// link the two levels.
  static LinkTarget blackOutTarget();
  static LinkTarget generalOpacityTarget();
  static LinkTarget linkLevelsTarget();

  /// Returns true, saying why in the status bar, when the project is in performance mode, for
  /// the commands of the interface that add, delete or change a shape and are not in the
  /// group of the edit commands (such as a drop or a button of a list).
  bool refuseInPerformanceMode();

  /// Returns true, saying why, when the files dropped are media to add and the project is in
  /// performance mode; a project file can still be dropped.
  bool dropsMediaInPerformanceMode(const QMimeData* mimeData);

  LayerGui::ptr getLayerGuiByLayerId(uint id) const { return layerGuis[id]; }
  SourceGui::ptr getSourceGuiBySourceId(uint id) const { return sourceGuis[id]; }

  uid getCurrentSourceId() const { return currentSourceId; }
  uid getCurrentLayerId() const { return currentLayerId; }

  Layer::ptr getCurrentLayer() const { return mappingManager->getLayerById(currentLayerId); }
  Source::ptr getCurrentSource() const { return mappingManager->getSourceById(currentSourceId); }

  bool hasCurrentSource() const { return _hasCurrentSource; }
  bool hasCurrentLayer() const { return _hasCurrentLayer; }
  void setCurrentSource(int uid);
  void setCurrentLayer(int uid);
  void removeCurrentSource();
  void removeCurrentLayer();

  OutputGLWindow* getOutputWindow() const { return outputWindow; }
  /// Shows the position of the mouse in the output, when it is over it.
  void updateMouseCoordinates();
  MapperGLCanvas* getSourceCanvas() const { return sourceCanvas; }
  MapperGLCanvas* getDestinationCanvas() const { return destinationCanvas; }

  /**
   * Shows the output in `mode`.
   *
   * @param mode              how to show it.
   * @param askBeforeCovering when the output would cover the screen of this window, ask first
   *                          (from the menus and the keyboard; not from the command line or OSC).
   */
  void setOutputMode(OutputMode mode, bool askBeforeCovering = false);

  /**
   * Shows the output over the whole of @a screen for an automatic mapping,
   * for this session only, until endAutoMappingOutput(). Asks first when it
   * would cover this window.
   *
   * @return false when the output could not be shown there.
   */
  bool beginAutoMappingOutput(QScreen* screen);

  /// Shows the output as it was before beginAutoMappingOutput().
  void endAutoMappingOutput();

  /// Shows @a image over the whole output, in place of the shapes; a null image shows them again.
  void showAutoMappingPattern(const QImage& image);

  /**
   * Shows the scene seen from the projector, from an automatic mapping, under
   * the shapes of the output editor. It is kept until the project is closed,
   * and never saved.
   */
  void setAutoMappingImage(const QImage& image);

  /// Shows or hides the scene seen from the projector, under the shapes of the output editor.
  void setAutoMappingImageShown(bool shown);

  /// Forgets the scene seen from the projector, and the outlines of its faces.
  void clearAutoMappingImage();

  /**
   * Draws the faces found by an automatic mapping over the output editor:
   * plain and numbered for those a quadrilateral fits, dashed for those to
   * place by hand. They come and go with the scene seen from the projector
   * (Tools > Show Auto-Mapping Image), and are never saved.
   */
  void setAutoMappingOutlines(const QVector<MapperGLCanvas::Outline>& outlines);

  /// What an automatic mapping changes in the layers, in one step of Undo (see applyAutoMapping()).
  struct AutoMappingChange {
    QVector<QPair<uid, QPolygonF>> moved; ///< Layers of a previous mapping, and the new corners of their face.
    QVector<QPair<int, QPolygonF>> added; ///< Faces to add: their number, and their corners.
    QVector<uid> removed;                 ///< Layers of a previous mapping to remove.
  };

  /**
   * Returns the layers made by the automatic mapping since the project was
   * opened, that are still in it. They are not saved: once the project is
   * opened again, the automatic mapping adds new layers.
   */
  QVector<uid> autoMappingLayers() const;

  /**
   * Returns the four corners of the output shape of layer @a layerId,
   * clockwise from the top left, or an empty polygon when its shape is not a
   * quadrilateral or a mesh.
   */
  QPolygonF outputCorners(uid layerId) const;

  /// Returns the number of a layer named "Face <number>" by the automatic mapping, or 0 for another name.
  static int faceNumber(const QString& layerName);

  /// Returns the highest number of the layers named "Face <number>", or 0.
  int highestFaceNumber() const;

  /**
   * Makes @a change as one step of Undo, "Auto-Mapping": removes, moves the
   * corners of, and adds layers. Each face added gets a colour of its own,
   * and is named after its number; the largest is put under the others. The
   * first face added, or moved, is selected.
   */
  void applyAutoMapping(const AutoMappingChange& change);

  /// Opens the window of the automatic mapping.
  void openAutoMapping();

  /// Shows the editor (the input and output views), the bottom section, or both.
  void setPanelsShown(PanelsShown shown);

  /// Returns what the left of the window shows.
  PanelsShown panelsShown() const { return _panelsShown; }

  /// Shows in the bottom section the cues of the video chosen: the source of the layer chosen
  /// when the Layers are shown, the source chosen when the Library is.
  void updateCuePanel();

  /// Returns how the output is shown, or would be when its screen is disconnected.
  OutputMode outputMode() const { return _outputMode; }

  /// Returns the chosen output screen, or nullptr when it is disconnected.
  QScreen* outputScreen() const;

  /**
   * Chooses the output screen for this session only, by its name or by its
   * number from 1, as --list-screens writes them.
   *
   * @return false when no connected screen has that name or number.
   */
  bool setOutputScreenByNameOrNumber(const QString& nameOrNumber);
  /// Chooses the output screen for this session only, by its name. Returns false if none has it.
  bool setOutputScreenByName(const QString& name);
  /// Chooses the output screen for this session only, by its number from 1. Returns false if none has it.
  bool setOutputScreenByNumber(int number);

  /// Places the ordinary output window, in the coordinates of the desktop.
  void setOutputWindowGeometry(const QRect& geometry);

  /// Returns the number of frames per second.
  qreal framesPerSecond() const { return _framesPerSecond; }

  /// Returns true iff MapMap is currently playing (ie. not in pause).
  bool isPlaying() const { return _isPlaying; }

  /// Returns true iff we should display the controls.
  bool displayControls() const { return _displayControls; }

  /// Returns true iff we should display all of the shapes related to a source.
  bool displaySourceControls() const { return _displaySourceControls; }

  /// Moves the vertex selected in an editor onto the nearest one of another layer in a direction,
  /// or says in the status bar why it cannot.
  void stickVertexTowards(MapperGLCanvas* canvas, const QPointF& direction);

  /// Returns true iff the vertices show their numbers: never in performance mode.
  bool displaysVertexNumbers() const;

  /// Returns true iff we want vertices to stick to each other.
  bool isStickyVertices() const { return _stickyVertices; }

  // Use the same undoStack for whole program
  QUndoStack* getUndoStack() const { return undoStack; }

  /// Covers the chosen screen with the output, without asking: the --fullscreen option.
  void startFullScreen();
  bool setOscPort(QString portNumber);
  bool setOscPort(int portNumber);
  // Stores whether OSC accepts datagrams from the network. Takes effect the
  // next time startOscReceiver() runs (setOscPort triggers it on Apply).
  void setOscAcceptNetwork(bool accept) { oscAcceptNetwork = accept; }
  // Whether the OSC /mapmap/quit command may close the application.
  bool isOscQuitAllowed() const { return oscAllowQuit; }
  void setOscAllowQuit(bool allow) { oscAllowQuit = allow; }
  int getOscPort() const;
  void setVerbose(bool verbose);
#ifdef HAVE_MCP
  bool setMcpPort(QString portNumber);
  bool setMcpPort(int portNumber);
  int getMcpPort() const;
#endif

public:
  // Constants. ///////////////////////////////////////////////////////////////////////////////////////
  static const int DEFAULT_WIDTH = 1360;
  static const int DEFAULT_HEIGHT = 768;
  static const int SHAPE_LIST_ITEM_HEIGHT = 40;
  static const int PAINT_LIST_MINIMUM_HEIGHT = 290;
  static const int MAPPING_LIST_MINIMUM_HEIGHT = 290;
  // Narrowest the column of the names of the list of layers may get, in pixels.
  static const int MAPPING_LIST_NAME_MINIMUM_WIDTH = 80;
  static const int PAINT_PROPERTY_PANEL_MINIMUM_HEIGHT = 290;
  static const int MAPPING_PROPERTY_PANEL_MINIMUM_HEIGHT = 290;
  static const int CANVAS_MINIMUM_WIDTH  = 480;
  /// Least width of the side panel (library, layers and their settings): the width at
  /// which the settings panel shows every row without scrolling sideways.
  static const int SIDE_PANEL_MINIMUM_WIDTH = 360;
  /// Width of the side panel when MapMap is first opened.
  static const int SIDE_PANEL_DEFAULT_WIDTH = 400;
  static const int CANVAS_MINIMUM_HEIGHT = 270;
  /// Height of the bottom section the first time it is shown with the editor, in pixels.
  static const int BOTTOM_PANEL_DEFAULT_HEIGHT = 360;
  // How long the status bar says that the learned keys were turned on or off, in milliseconds.
  static const int LEARNED_KEYS_MESSAGE_MS = 3000;
  // Margin around the text of the banner shown while learning, in pixels.
  static const int LEARN_BANNER_MARGIN = 8;
  // Width of the outline of the button that stops learning, in pixels.
  static const int LEARN_BANNER_BUTTON_BORDER = 1;
  // How long the status bar gives the links of a project just opened, in milliseconds.
  static const int LOADED_LINKS_MESSAGE_MS = 8000;
  // Size of the area a new shape is placed in, relative to the output frame.
  static constexpr qreal NEW_SHAPE_OUTPUT_SCALE = 0.5;

  // How far (in pixels) a shape may be from where it was placed and still
  // count as untouched (see fitDefaultShapesToFrameSize()).
  static constexpr qreal UNTOUCHED_SHAPE_TOLERANCE = 1.0;

  /// How long a message of the status bar stays, in milliseconds.
  static constexpr int STATUS_MESSAGE_MS = 2000;

  /// Returns the text of the frames per second in the status bar: those measured, then those
  /// wanted, with two decimals.
  static QString framesPerSecondText(qreal measured, qreal wanted);

  /// Decimals of the moment of a cue in the status bar: hundredths of a second.
  static constexpr int CUE_TIME_DECIMALS = 2;

  static const int OUTPUT_WINDOW_MINIMUM_WIDTH = 480;
  static const int OUTPUT_WINDOW_MINIMUM_HEIGHT = 270;
};

}

#endif /* MAIN_WINDOW_H_ */
