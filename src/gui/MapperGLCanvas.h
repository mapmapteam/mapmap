/*
 * MapperGLCanvas.h
 *
 * (c) 2013-2026 Sofian Audry
 * (c) 2013-2026 Alexandre Quessy
 * (c) 2013 Vasilis Liaskovitis
 * (c) 2014-2018 Dame Diongue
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

#ifndef MAPPERGLCANVAS_H_
#define MAPPERGLCANVAS_H_

#include <QGraphicsView>
#include <QGraphicsScene>
#include <QKeyEvent>
#include <QPaintEvent>
#include <QPointer>
#include <QUndoStack>

#include <QtMath>

#include <functional>
#include <iostream>
#include <optional>

#include "MM.h"
#include "FrameStats.h"
#include "UidAllocator.h"
#include "Shape.h"
#include "ShapeHandles.h"
#include "DragMotion.h"
#include "EditorKeys.h"
#include "WheelNavigation.h"

#include "CanvasWindow.h"
#include "LayerGui.h"

namespace mmp {

class MainWindow;
class ShapeGraphicsItem;

/**
 * Mother class for OpenGL canvases that allow the display and controls of shapes and vertices.
 * Provides common functionality to both main sublasses: SourceGLCanvas and DestinationGLCanvas.
 *
 * The view gets the mouse and the keyboard, zooms and scrolls. Its image is drawn in a window of
 * its own, over its viewport (see CanvasWindow), or in a QOpenGLWidget where there is none: to
 * draw it again, call redraw(), not viewport()->update().
 */
class MapperGLCanvas: public QGraphicsView
{
  Q_OBJECT
public:
  /// Constructor.
  MapperGLCanvas(MainWindow* mainWindow, bool isOutput, QWidget* parent = 0, QGraphicsScene* scene = 0);
  virtual ~MapperGLCanvas() {}

  /// Returns shape associated with mapping id.
  virtual bool isOutput() const { return _isOutput; }

  MShape::ptr getShapeFromMapping(Layer::ptr mapping);
  MShape::ptr getCurrentShape();
  QSharedPointer<ShapeGraphicsItem> getShapeGraphicsItemFromMapping(Layer::ptr mapping);
  QSharedPointer<ShapeGraphicsItem> getCurrentShapeGraphicsItem();

//  QSize sizeHint() const;
//  QSize minimumSizeHint() const;

  // Draws foreground (displays crosshair if needed).
  void drawForeground(QPainter *painter , const QRectF &rect) override;

  /**
   * Stick vertex p of Shape orig to another Shape's vertex, if the 2 vertices are
   * close enough. The distance per coordinate is currently set in dist_stick
   * variable.
   */
  /// Returns pointer to main window.
  MainWindow* getMainWindow() const { return _mainWindow; }

  /// Returns true iff one of the vertices is currently active.
  bool hasActiveVertex() const { return _activeVertex != NO_VERTEX; }

  /// Returns true when the interface may not change a shape: its layer is locked, or the
  /// project is in performance mode (see MappingManager::canChangeGeometry()). Its vertices
  /// are then drawn small and red.
  static bool isShapeLocked(const MShape* shape);

  /// Returns the currently active (ie. selected) vertex, or NO_VERTEX if none is currently active.
  int getActiveVertexIndex() const { return _activeVertex; }

  /// Returns the vertex under the pointer, which a click would select, or NO_VERTEX.
  int hoveredVertex();

  /// Selects the next vertex of the current shape, or the previous one, going round.
  void chooseNextVertex(bool forward);

  /// What stickVertexTowards() did.
  enum class StickResult { Moved, NoVertexSelected, NothingToStickTo, Locked };

  /**
   * Moves the selected vertex exactly onto the nearest vertex of another layer in a direction
   * (its length does not matter), however far, in one step to undo. Called again, it goes on to
   * the next one on that side. Vertices that the shape cannot reach without folding are skipped.
   * It does not depend on the Sticky Vertices option, which acts during a drag.
   */
  StickResult stickVertexTowards(const QPointF& direction);

  /// Set the currently active vertex
  void setActiveVertexIndex(int activeVertex) { _activeVertex = activeVertex; }

  bool shapeGrabbed() const { return _shapeGrabbed; }

  /// The vertex of a free shape the last right click fell on, for its menu, or a negative number.
  int contextVertex() const { return _contextVertex; }
  bool vertexGrabbed() const { return _vertexGrabbed; }

  /**
   * Returns the scale from scene coordinates to screen pixels, used to draw
   * the controls at a constant size on screen.
   */
  virtual qreal getZoomFactor() const { return _fitScale() * _zoom; }

  /**
   * Returns the zoom shown to the user: 1 when the content rectangle (see
   * setContentRect()) fills the view.
   */
  qreal getRelativeZoom() const { return _zoom; }

  /**
   * Sets the rectangle that this canvas frames at 100% zoom: the image of the
   * current source in the input editor, the output frame in the output editor.
   * The view is centered on it when it changes.
   */
  void setContentRect(const QRectF& rect);

  /// Returns the rectangle framed at 100% zoom.
  QRectF getContentRect() const { return _contentRect; }

  /// Sets the name shown above the outline of the content rectangle.
  void setContentLabel(const QString& label);

  /**
   * Sets an image drawn under the shapes, stretched over the content
   * rectangle: in the output editor, the scene seen from the projector after
   * an automatic mapping. A null image removes it.
   */
  void setBackgroundImage(const QImage& image);

  /// Returns the image drawn under the shapes, or a null image.
  QImage backgroundImage() const { return _backgroundImage; }

  /// An outline drawn over the shapes, to guide: a face found by the automatic mapping.
  struct Outline {
    QPolygonF polygon; ///< In the coordinates of the scene: pixels of the output, in the output editor.
    QString label;     ///< Written in its middle, in a small disc; none when empty.
    bool dashed = false; ///< Dashed and yellow, for a face to place by hand; else plain and white.
  };

  /// Sets the outlines drawn over the shapes; none removes them.
  void setOutlines(const QVector<Outline>& outlines);

  /// Returns the outlines drawn over the shapes.
  QVector<Outline> outlines() const { return _outlines; }

  // Apply zoom to view
  void applyZoomToView();

protected:
//  void initializeGL();
//  void resizeGL(int width, int height);
//  void paintGL();
//
//  void keyPressEvent(QKeyEvent* event);
//  void mousePressEvent(QMouseEvent* event);
//  void mouseMoveEvent(QMouseEvent* event);
//  void mouseReleaseEvent(QMouseEvent* event);
//  void paintEvent(QPaintEvent* event);
  void dragEnterEvent(QDragEnterEvent *event) override;
  void dragMoveEvent(QDragMoveEvent *event) override;
  void dragLeaveEvent(QDragLeaveEvent *event) override;
  void dropEvent(QDropEvent *event) override;

  void resizeEvent(QResizeEvent* event) override;
  void leaveEvent(QEvent* event) override;

  /// Draws the outline of the content rectangle under everything else.
  void drawBackground(QPainter* painter, const QRectF& rect) override;

protected:
//  /**
//   * Draws the shapes and controls over the canvas. This method calls:
//   * <code>
//   * enterDraw(painter);
//   * doDraw(painter);
//   * exitDraw(painter);
//   * </code>
//   */
//  void draw(QPainter* painter);
//
//  /// Performs initalizations before drawing.
//  void enterDraw(QPainter* painter);
//
//  /// Performs the drawing (implemented by subclasses).
//  virtual void doDraw(QPainter* painter) = 0;
//
//  /// Performs last drawing actions before exiting draw(QPainter*).
//  void exitDraw(QPainter* painter);

private:
  // Pointer to main window.
  MainWindow* _mainWindow;

  // Is this a destination (output) or source (input) canvas.
  bool _isOutput;

  // Last point pressed (in mouse/window coordinates).
  QPoint _mousePressedPosition;

  // Last position of the mouse (in mouse/window coordinates).
  QPoint _lastMousePosition;

  // Where the grabbed vertex was when it was pressed (in scene coordinates).
  QPointF _grabbedVertexStart;

  // The shape as it was when the drag started.
  MShape::ptr _grabbedShapeCopy;

  // The shape being dragged, or one of whose vertices or handles is.
  QWeakPointer<MShape> _draggedShape;

  // How far the pointer took the grabbed vertex or shape.
  DragMotion _dragMotion;

  // Where the grabbed vertex was last put, and how far the grabbed shape was moved.
  QPointF _draggedVertexPosition;
  QPointF _draggedShapeOffset;

  // True from the key that cancels a drag to the release of the button.
  bool _dragCancelled = false;

  // True while the status bar shows the keys of the drag in progress.
  bool _dragKeysShown = false;

  // The vertex under the pointer, and its shape.
  int _hoveredVertex = NO_VERTEX;
  QWeakPointer<MShape> _hoveredShape;


  // Mouse currently pressed inside a vertex.
  bool _vertexGrabbed;
  
  // If current vertex has been moved.
  bool _vertexMoved;

  // Index of currently active vertex.
  int _activeVertex;

  // True iff current shape is grabbed.
  bool _shapeGrabbed;
  // If current shape has been moved.
  bool _shapeMoved;

  // Zoom relative to the content rectangle filling the view (1 = 100%).
  qreal _zoom;

  // Rectangle framed at 100% zoom (see setContentRect()).
  QRectF _contentRect;

  // Name shown above the outline of the content rectangle.
  QString _contentLabel;

  // Drawn under the shapes, over the content rectangle (see setBackgroundImage()).
  QImage _backgroundImage;

  // Drawn over the shapes (see setOutlines()).
  QVector<Outline> _outlines;
  void _drawOutlines(QPainter* painter);

  // Drag in progress on a scale or rotation handle of the current shape.
  std::optional<HandleDrag> _handleDrag;
  // The mode when the handle drag started, which names the undo step.
  HandleMode _pressMode;
  // If the current handle drag has moved the shape.
  bool _handleMoved;

  // Turns the wheel into zoom steps and scrolling; see wheelEvent().
  WheelNavigation _wheelNavigation{WheelNavigation::systemGivesPixels()};

  // True while the middle button drags the view.
  bool _viewDragged = false;

  // Pointer to MainWindow UndoStack
  QUndoStack *undoStack;

signals:
  void imageChanged();
  void shapeContextMenuRequested(const QPoint &pos);
  void zoomFactorChanged(qreal value);

public slots:
  /// Draws the view again, soon.
  void redraw();
  void updateCanvas();
  void deselectVertices();
  void deselectAll();

  void wheelEvent(QWheelEvent *event) override;
  void mousePressEvent(QMouseEvent *event) override;
  void mouseDoubleClickEvent(QMouseEvent *event) override;
  void mouseReleaseEvent(QMouseEvent *event) override;
  void mouseMoveEvent(QMouseEvent *event) override;
  void keyPressEvent(QKeyEvent* event) override;
  void keyReleaseEvent(QKeyEvent* event) override;
  void focusOutEvent(QFocusEvent* event) override;

  // Event Filter
  bool eventFilter(QObject *target, QEvent *event) override;

  // Zoom
  void increaseZoomLevel(int steps=1);
  void decreaseZoomLevel(int steps=1);
  /// Shows one pixel of the content per screen pixel.
  void resetZoomLevel();
  /// Makes the content rectangle fill the view (100%).
  void fitShapeToView();
  // Set zoom factor with drowmenu data
  void setZoomFromMenu(const QString& text);

protected:
  /// Paints the view, when it is drawn in a QOpenGLWidget.
  void paintEvent(QPaintEvent* event) override;

  /// Zooms when two fingers move apart or together on a touchpad.
  bool viewportEvent(QEvent* event) override;

  /// Returns true iff a touchpad gesture may zoom this view.
  virtual bool _zoomsWithGestures() const { return true; }

  /// Draws the view again in its new place.
  void scrollContentsBy(int dx, int dy) override;

  /// Returns the window the view is drawn in, or null when it is drawn in a QOpenGLWidget.
  CanvasWindow* canvasWindow() const { return _window; }

  // Paints the view on the device of its window.
  void _paintOn(QPaintDevice* device);

  // Calls paint, timing it when FrameStats is on.
  void _timePainting(const std::function<void()>& paint);

  // The window the view is drawn in, if any.
  QPointer<CanvasWindow> _window;

  /// Timing of the paintings of this view (see FrameStats).
  FrameStats _frameStats;
  /// Start of the previous painting (FrameStats::now()), 0 if none.
  qint64 _lastPaintStartNs;

  /// Takes Tab, which goes through the vertices of the current shape.
  bool focusNextPrevChild(bool next) override;

  /// Takes some keys before the shortcuts of the window (see EditorKeys::comesBeforeShortcuts()).
  bool event(QEvent* event) override;

  /// Called when a key or a command changed a vertex, the choice of a vertex, or a layer.
  virtual void _editedWithKeys() {}

  // TODO: Perhaps the sticky-sensitivity should be configurable through GUI
  void _snapVertex(QPointF* p);

  /// Returns the vertices a vertex of the current shape can stick to: those of the other layers
  /// this editor shows. They are the visible layers, in the input editor of the same source only.
  QVector<QPointF> _stickyPoints();

  // Draws the outline of the content rectangle.
  void _drawContentOutline(QPainter* painter);

  // Makes the scene rectangle cover the content rectangle and all shapes,
  // so that the scroll bars reach all of them, at the given view scale.
  virtual void _updateSceneRect(qreal scale);

  // Returns true while a free shape is drawn in this editor: the output editor, or the output window.
  bool _isDrawingHere() const;

  // Places a point of the free shape being drawn at the pointer, kept at a multiple of 45
  // degrees from the last point with constrained (Shift), or finishes the shape on its first point.
  void _placeDrawnPoint(const QPointF& pointer, bool constrained);

  // Draws what the layer of the free shape being drawn does not: its points under three, the
  // first point, marked, the sides to come in dashes and, with Shift, the angle of the next side.
  void _drawFreeShapeDrawing(QPainter* painter);

  // Where the pointer is over this editor while a free shape is drawn.
  std::optional<QPointF> _drawingPointer;

  // While the button stays down after placing a point of the free shape being drawn: the point,
  // whose handles follow the pointer once it goes farther than the drag distance.
  std::optional<QPointF> _drawnPointDrag;
  bool _drawnPointDragged = false;

  // The vertex of a free shape the last right click fell on, or -1.
  int _contextVertex = -1;

  // How long the status bar says where the points of a free shape are moved, in milliseconds.
  static constexpr int FREE_SHAPE_HINT_MS = 5000;

  // Returns the current shape when it is a free shape that can be changed here, in the output.
  MShape::ptr _editableFreeShape();

  // Finds the end of a shown handle of the editable free shape under the pointer: returns its
  // vertex, or -1, and tells whether it is the handle that leaves the vertex.
  int _curveHandleAt(const QPoint& viewPosition, bool* isOut);

  // Moves the grabbed handle to the pointer: with keepAlone (Alt or Ctrl), or when the vertex is a cusp,
  // the opposite handle stays; otherwise it stays opposite, keeping its length. With constrained
  // (Shift), the handle goes along a multiple of 45 degrees.
  void _dragCurveHandle(const QPointF& pointer, bool keepAlone, bool constrained, bool lastOfDrag);

  // How far from opposite two handles may be, as the sine of their angle, and still be opposite.
  static constexpr qreal CUSP_TOLERANCE = 1e-3;

  // The vertex of the handle being dragged, or -1, which of its two handles, and whether it moved.
  int _curveHandleVertex = -1;
  bool _curveHandleIsOut = false;
  bool _curveHandleMoved = false;
  // Whether the vertex was a cusp when its handle was grabbed: its handles are not opposite.
  bool _curveHandleCusp = false;
  // The length of the opposite handle when the handle was grabbed.
  qreal _oppositeHandleLength = 0;

  // The label of the angle of the next side, in screen pixels.
  static constexpr int   ANGLE_LABEL_FONT_SIZE = 11;
  static constexpr qreal ANGLE_LABEL_OFFSET = 14;
  static constexpr qreal ANGLE_LABEL_PADDING = 3;

  // Content outline and its label, in screen pixels.
  static constexpr qreal CONTENT_OUTLINE_WIDTH  = 2;
  static constexpr qreal CONTENT_OUTLINE_GAP    = 3;
  static constexpr qreal CONTENT_OUTLINE_RADIUS = 8;
  static constexpr int   CONTENT_LABEL_FONT_SIZE = 11;
  static constexpr qreal CONTENT_LABEL_SPACING  = 3;

  // Outlines over the shapes (see setOutlines()), in screen pixels: a dark line under a light one,
  // so that they show on any image.
  static constexpr qreal OUTLINE_WIDTH = 1.5;
  static constexpr qreal OUTLINE_SHADOW_WIDTH = 3.5;
  static constexpr qreal OUTLINE_DASH = 4;
  static constexpr qreal OUTLINE_LABEL_RADIUS = 9;
  static constexpr int   OUTLINE_LABEL_FONT_SIZE = 11;

  // Space left at 100% zoom between the view and the handle of a shape that
  // covers all the content, in screen pixels.
  static constexpr qreal FIT_MARGIN_SPACING = 4;

private:
  // Scale at which the content rectangle fills the view (1 without content).
  qreal _fitScale() const;
  // The same for a view of the given size, in screen pixels.
  qreal _fitScale(const QSizeF& viewSize) const;
  // Shows the scroll bars when they have something to scroll, or hides them.
  void _setScrollBarsShown(bool shown);

  // Sets the zoom, bounded, and applies it keeping the scene point under
  // viewAnchor (in viewport coordinates) in place.
  void _setZoom(qreal zoom, const QPointF& viewAnchor);

  // Returns the viewport position of the mouse if it is over the view, or
  // the center of the view.
  QPointF _zoomAnchor() const;

  // Moves the view like a hand, from the last position of the mouse to the pointer.
  void _dragView(const QPoint& pointer);
  // Ends a drag of the view, if there is one.
  void _endViewDrag();

  // Scrolls the view (in pixels).
  void _scrollBy(const QPoint& distance);

  /// Returns true iff a point of the view is on the handle of the current shape
  /// (never when the shape is locked or controls are hidden).
  bool _isOnHandle(const QPoint& viewPosition);

  /// Returns the index of the vertex of the current shape nearest to a position of the view,
  /// within MM::VERTEX_SELECT_RADIUS, or -1.
  int _vertexAt(const QPoint& viewPosition);

  /// Returns true when the keys held make a dragged handle of a curve move alone: a cusp.
  static bool _movesHandleAlone(Qt::KeyboardModifiers modifiers);

  /// Returns true iff the shape being dragged is still the current, unlocked
  /// shape (a shortcut, OSC or MCP may change it during the drag).
  bool _draggedShapeIsCurrent();

  /// Returns true iff a vertex, a shape, its handle or the handle of a curve is grabbed.
  bool _isDragging() const;

  /// Moves the grabbed vertex or shape to where the drag is: straight with
  /// straight (Shift), and onto a near vertex when sticks is true.
  void _updateDrag(bool straight, bool sticks);

  /// Returns true iff a dragged vertex sticks to a near one: when Sticky Vertices is on and the
  /// motion is not fine (Ctrl); otherState (Alt) takes the other state for the time it is held.
  bool _dragSticks(bool fine, bool otherState) const;

  /// Returns true iff the key changes a drag of a vertex or of a shape while held: Shift or Alt.
  static bool _isDragKey(int key);

  /// Returns true iff key, Shift or Alt, is held after the event of a key that was pressed
  /// (pressed is true) or released.
  static bool _dragKeyHeld(const QKeyEvent* event, Qt::Key key, bool pressed);

  /// Ends the drag of a vertex or a shape; if it moved, makes it a single undo step.
  void _endDrag();

  /// Ends the drag in progress, whatever is dragged, and puts everything back.
  void _cancelDrag();

  /// The kinds of drags, whose keys differ.
  enum class DragKind { Vertex, Shape, Handle, CurveHandle };

  /// Shows in the status bar the keys that change the drag in progress.
  void _showDragKeys(DragKind kind);
  void _hideDragKeys();

  /// Returns true iff the vertices of the current shape can be selected here: in the source, a
  /// free shape moves only as a whole.
  bool _choosesVertices();

  /// Returns what EditorKeys needs to know of this editor.
  EditorState _editorState();

  /// Does what a key does in the editor; returns false when it is not a key of the editor.
  bool _runKeyAction(const EditorKeyAction& action);

  /// Selects a vertex of the current shape.
  void _selectVertex(int vertex);

  /// Finds the vertex under the pointer, to light it up.
  void _updateHoveredVertex(const QPoint& viewPosition);

  /// Applies the handle drag to its shape, with steps when stepped is true.
  void _updateHandleDrag(bool stepped);

  /// Ends the handle drag; when commit is true and the shape moved, makes the
  /// drag a single undo step.
  void _endHandleDrag(bool commit);
  // The editors of the other side: the output ones for the input editor, and
  // the other way round.
  QList<MapperGLCanvas*> _otherSideCanvases() const;
  // Deselects the vertex selected on the other side, when one gets selected here.
  void _deselectVerticesOnOtherSide();
  // Redraws the other side, which shows the vertex selected here.
  void _updateOtherSide();
  // Returns the vertex selected on the other side, or NO_VERTEX: the one of
  // this side that goes with it is marked.
  int _linkedVertex() const;

public:
  static const int NO_VERTEX = -1;
};

}

#endif /* MAPPERGLCANVAS_H_ */
