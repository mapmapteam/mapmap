/*
 * MapperGLCanvas.cpp
 *
 * (c) 2013-2026 Sofian Audry
 * (c) 2013-2026 Alexandre Quessy
 * (c) 2013 Sylvain Cormier
 * (c) 2013-2014 Vasilis Liaskovitis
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

#include "ShapeGraphicsItem.h"
#include "MapperGLCanvas.h"

#include "CanvasOverlay.h"
#include "MainWindow.h"
#include "Commands.h"
#include "ShapeGeometry.h"
#include "ShapeControlPainter.h"
#include "PathDrawing.h"
#include "VertexOrder.h"

#include <QApplication>
#include <QScopeGuard>
#include <QStatusBar>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QOpenGLWidget>
#include <QResizeEvent>
#include <QStyleOptionGraphicsItem>
#include <QCursor>
#include <QNativeGestureEvent>
#include <QSurfaceFormat>

namespace mmp {

MapperGLCanvas::MapperGLCanvas(MainWindow* mainWindow,
                               bool isOutput, QWidget* parent, QGraphicsScene* scene)
  : QGraphicsView(parent),
    _mainWindow(mainWindow),
    _isOutput(isOutput),
    _vertexGrabbed(false),
    _vertexMoved(false),
    _activeVertex(NO_VERTEX),
    _shapeGrabbed(false), // comment out?
    _shapeMoved(false),
    _zoom(1.0),
    _pressMode(HandleMode::Free),
    _handleMoved(false),
    _frameStats(isOutput ? "output editor" : "input editor"),
    _lastPaintStartNs(0)
{
  // For now clicking on the window doesn't do anything.
  setDragMode(QGraphicsView::NoDrag);

  setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing |
                 QPainter::SmoothPixmapTransform);
  // Dont need to always see scroll bar
  setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
  setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);

  this->horizontalScrollBar()->setRange(0, 1000);
  this->verticalScrollBar()->setRange(0, 1000);

  setResizeAnchor(AnchorViewCenter);
  setInteractive(true);

  //setFrameStyle(Sunken | StyledPanel);
  // TODO: check this
  // setOptimizationFlags(QGraphicsView::DontSavePainterState);
  //setViewportUpdateMode(QGraphicsView::FullViewportUpdate);
  // The point under the mouse is kept in place by _setZoom().
  setTransformationAnchor(QGraphicsView::NoAnchor);

  resetTransform();
  // setAcceptDrops(true);

  // Render with OpenGL.
  if (CanvasWindow::isUsed())
  {
    _window = new CanvasWindow([this](QPaintDevice* device) { _paintOn(device); });
    new CanvasOverlay(_window, this);
    setViewportUpdateMode(QGraphicsView::NoViewportUpdate);
  }
  else
  {
    QOpenGLWidget* glw = new QOpenGLWidget(this);
    QSurfaceFormat fmt;
    fmt.setSamples(CanvasWindow::SAMPLES); // replaces QGL::SampleBuffers
    glw->setFormat(fmt);
    // The viewport covers its whole area with the scene: without these, every
    // update of the viewport repaints the widgets under it first.
    glw->setAttribute(Qt::WA_OpaquePaintEvent);
    glw->setAttribute(Qt::WA_NoSystemBackground);
    setViewport(glw);
    setViewportUpdateMode(QGraphicsView::FullViewportUpdate);
  }

  // Light up the vertex under the pointer, and show the position of the mouse in the output, even
  // when no button is pressed.
  viewport()->setMouseTracking(true);

  // Draw the handle again when its mode changes.
  // During a drag, the new mode applies from the state reached.
  connect(_mainWindow->handleModeChoice(), &HandleModeChoice::modeChanged, this, [this]() {
    if (_handleDrag)
      _handleDrag->setMode(_mainWindow->handleModeChoice()->mode());
    redraw();
  });

  // TODO: do we need to delete scene (or call new QGraphicsScene(this)?)
  setScene(scene ? scene : new QGraphicsScene);

  if (_window)
    connect(this->scene(), &QGraphicsScene::changed, this, &MapperGLCanvas::redraw);

  // Black background.
  this->scene()->setBackgroundBrush(Qt::black);

  // Enable dragndrop
  setAcceptDrops(true);

  // Prepare to store commands
  undoStack = mainWindow->getUndoStack();
}

MShape::ptr MapperGLCanvas::getShapeFromMapping(Layer::ptr mapping)
{
  if (mapping.isNull())
  {
    return MShape::ptr();
  }
  else
  {
    return (isOutput() ? mapping->getShape() : mapping->getInputShape());
  }
}

MShape::ptr MapperGLCanvas::getCurrentShape()
{
  return getShapeFromMapping(MainWindow::window()->getCurrentLayer());
}

QSharedPointer<ShapeGraphicsItem> MapperGLCanvas::getShapeGraphicsItemFromMapping(Layer::ptr mapping)
{
  if (mapping.isNull())
  {
    return QSharedPointer<ShapeGraphicsItem>();
  }
  else
  {
    LayerGui::ptr layerGui = MainWindow::window()->getLayerGuiByLayerId(mapping->getId());
    return (isOutput() ? layerGui->getGraphicsItem() : layerGui->getInputGraphicsItem());
  }
}

QSharedPointer<ShapeGraphicsItem> MapperGLCanvas::getCurrentShapeGraphicsItem()
{
  return getShapeGraphicsItemFromMapping(_mainWindow->getCurrentLayer());
}

void MapperGLCanvas::redraw()
{
  if (_window)
    _window->redraw();
  else
    viewport()->update();
}

void MapperGLCanvas::scrollContentsBy(int dx, int dy)
{
  QGraphicsView::scrollContentsBy(dx, dy);
  if (_window)
    redraw();
}

void MapperGLCanvas::paintEvent(QPaintEvent* event)
{
  if (!_window)
    _timePainting([this, event]() { QGraphicsView::paintEvent(event); });
}

void MapperGLCanvas::_paintOn(QPaintDevice* device)
{
  _timePainting([this, device]() {
    // As QGraphicsView::paintEvent() does, on another device than the viewport.
    const QTransform view = viewportTransform();
    const QRectF exposed = mapToScene(viewport()->rect()).boundingRect();
    QPainter painter(device);
    painter.setRenderHints(renderHints());
    painter.setWorldTransform(view);

    painter.save();
    drawBackground(&painter, exposed);
    painter.restore();

    // Drawing an item may change the order of the scene: this list does not change.
    const QList<QGraphicsItem*> items = scene()->items(Qt::AscendingOrder);
    QStyleOptionGraphicsItem option;
    for (QGraphicsItem* item : items)
    {
      // Wider by a pixel of the scene, since a flat shape covers no area.
      if (!item->isVisible() || !item->sceneBoundingRect().adjusted(-1, -1, 1, 1).intersects(exposed))
        continue;
      painter.save();
      painter.setWorldTransform(item->sceneTransform() * view);
      item->paint(&painter, &option, viewport());
      painter.restore();
    }

    drawForeground(&painter, exposed);
  });
}

void MapperGLCanvas::_timePainting(const std::function<void()>& paint)
{
  if (!FrameStats::isEnabled())
  {
    paint();
    return;
  }

  const qint64 startNs = FrameStats::now();
  if (_lastPaintStartNs > 0)
    _frameStats.record(FrameStats::INTERVAL, startNs - _lastPaintStartNs, startNs);
  _lastPaintStartNs = startNs;

  paint();

  // OpenGL works asynchronously: without glFinish() this only times the
  // sending of the commands. The context of the view is still current.
  QOpenGLContext* context = QOpenGLContext::currentContext();
  if (FrameStats::isSynchronous() && context)
    context->functions()->glFinish();
  const qint64 endNs = FrameStats::now();
  _frameStats.record(FrameStats::DRAW, endNs - startNs, endNs);
}

// Draws foreground (displays crosshair if needed).
void MapperGLCanvas::drawForeground(QPainter *painter , const QRectF &rect)
{
  Q_UNUSED(rect);
  // Under the controls of the shapes, so that they can still be grabbed.
  _drawOutlines(painter);

  if (MainWindow::window()->displayControls())
  {
    uid mid = MainWindow::window()->getCurrentLayerId();
    if (mid != NULL_UID)
    {

      // Display other controls.
      if (_mainWindow->displaySourceControls())
      {
        QMap<uid, Layer::ptr> sourceLayers = _mainWindow->getMappingManager().getSourceLayers( _mainWindow->getCurrentSource() );
        for (QMap<uid, Layer::ptr>::const_iterator it = sourceLayers.constBegin();
             it != sourceLayers.constEnd(); ++it)
        {
          if (it.key() != mid)
          {
            ShapeGraphicsItem::ptr sourceLayerItem = getShapeGraphicsItemFromMapping(it.value());
            if (sourceLayerItem)
              sourceLayerItem->getControlPainter()->paintShape(painter, this, false);
          }
        }
      }

      // Use current shape graphics item to draw controls.
      ShapeGraphicsItem::ptr item = getCurrentShapeGraphicsItem();
      if (item)
      {
        QList<int> selected;
        if (hasActiveVertex())
        {
          selected.push_back(getActiveVertexIndex());
        }
        // With the vertex that goes with the one selected on the other side.
        item->getControlPainter()->paint(painter, this, selected, _linkedVertex());
      }

    }
  }

  // Above the controls of the layer being drawn.
  if (_isDrawingHere())
    _drawFreeShapeDrawing(painter);
}

bool MapperGLCanvas::_isDrawingHere() const
{
  // The output editor, and the output window, where the real surface shows.
  return _mainWindow->freeShapeTool() && _mainWindow->freeShapeTool()->isActive() && isOutput();
}

void MapperGLCanvas::_placeDrawnPoint(const QPointF& pointer, bool constrained)
{
  FreeShapeTool* tool = _mainWindow->freeShapeTool();
  if (tool->drawing().closesAt(pointer, MM::VERTEX_SELECT_RADIUS / getZoomFactor()))
  {
    tool->finish();
    return;
  }
  // Shift keeps the side straight: the point is not stuck to another one meanwhile.
  QPointF point = tool->drawing().nextPoint(pointer, constrained);
  if (!constrained && _mainWindow->isStickyVertices())
    _snapVertex(&point);
  tool->addPoint(point);
}

void MapperGLCanvas::_drawFreeShapeDrawing(QPainter* painter)
{
  const PathDrawing& drawing = _mainWindow->freeShapeTool()->drawing();
  if (drawing.count() == 0)
    return;

  const QVector<QPointF>& points = drawing.points();
  const qreal zoomFactor = getZoomFactor();
  const qreal radius = MM::VERTEX_SELECT_RADIUS / zoomFactor;
  const qreal strokeWidth = MM::VERTEX_SELECT_STROKE_WIDTH / zoomFactor;
  QPen pen(MM::CONTROL_COLOR, MM::SHAPE_STROKE_WIDTH / zoomFactor);

  painter->save();
  painter->setRenderHint(QPainter::Antialiasing);
  painter->setBrush(Qt::NoBrush);

  const QVector<QPointF>& handlesOut = drawing.handlesOut();
  const QPointF last = points.last();
  // A side from a point to another, curved by the handle leaving the first and the one coming into
  // the second.
  auto side = [](QPainterPath& path, const QPointF& from, const QPointF& handleOut,
                 const QPointF& to, const QPointF& handleIn) {
    if (handleOut.isNull() && handleIn.isNull())
      path.lineTo(to);
    else
      path.cubicTo(from + handleOut, to + handleIn, to);
  };

  // Under three points there is no layer yet to draw the sides placed.
  if (!drawing.canFinish())
  {
    QPainterPath placed(points.first());
    for (int i = 1; i < points.size(); i++)
      side(placed, points.at(i - 1), handlesOut.at(i - 1), points.at(i), -handlesOut.at(i));
    painter->setPen(pen);
    painter->drawPath(placed);
  }

  // The sides to come, in dashes: to the next point, and back from it to the first. While the
  // handles of the last point are dragged, only the side back to the first.
  const bool constrained = QApplication::keyboardModifiers() & Qt::ShiftModifier;
  const bool draggingHandles = _drawnPointDragged;
  QPointF next;
  pen.setStyle(Qt::DashLine);
  painter->setPen(pen);
  if (_drawingPointer && !draggingHandles)
  {
    next = drawing.nextPoint(*_drawingPointer, constrained);
    QPainterPath coming(last);
    side(coming, last, handlesOut.last(), next, QPointF());
    if (drawing.count() >= 2)
      side(coming, next, QPointF(), points.first(), -handlesOut.first());
    painter->drawPath(coming);
  }
  else if (draggingHandles && drawing.count() >= 2 && !drawing.canFinish())
  {
    QPainterPath closing(last);
    side(closing, last, handlesOut.last(), points.first(), -handlesOut.first());
    painter->drawPath(closing);
  }

  // The handles of the last point, while they are dragged.
  if (!handlesOut.last().isNull())
  {
    const qreal handleRadius = PathControlPainter::CURVE_HANDLE_RADIUS / zoomFactor;
    QColor lineColor = MM::CONTROL_COLOR;
    lineColor.setAlpha(PathControlPainter::CURVE_HANDLE_LINE_ALPHA);
    for (const QPointF& end : { last + handlesOut.last(), last - handlesOut.last() })
    {
      painter->setPen(QPen(lineColor, PathControlPainter::CURVE_HANDLE_LINE_WIDTH / zoomFactor));
      painter->drawLine(last, end);
      painter->setPen(Qt::NoPen);
      painter->setBrush(MM::CONTROL_COLOR);
      painter->drawEllipse(end, handleRadius, handleRadius);
    }
    painter->setBrush(Qt::NoBrush);
  }

  // The points, under three; the layer shows its own above. The first one is marked: a click
  // on it finishes the shape.
  if (!drawing.canFinish())
    for (int i = 1; i < points.size(); i++)
      Util::drawControlsVertex(painter, points.at(i), Util::VertexMark::None, false, radius, strokeWidth);
  Util::drawControlsVertex(painter, points.first(), Util::VertexMark::Linked, false, radius, strokeWidth);

  // With Shift, the angle of the next side beside the pointer, in screen pixels.
  if (_drawingPointer && constrained && !draggingHandles)
  {
    const QString label = tr("%1°").arg(qRound(drawing.sideAngle(next)));
    painter->resetTransform();
    QFont font = painter->font();
    font.setPixelSize(ANGLE_LABEL_FONT_SIZE);
    painter->setFont(font);
    const QFontMetricsF metrics(font);
    QRectF box = metrics.boundingRect(label).adjusted(-ANGLE_LABEL_PADDING, -ANGLE_LABEL_PADDING,
                                                      ANGLE_LABEL_PADDING, ANGLE_LABEL_PADDING);
    box.moveTopLeft(mapFromScene(next) + QPointF(ANGLE_LABEL_OFFSET, ANGLE_LABEL_OFFSET));
    painter->setPen(Qt::NoPen);
    painter->setBrush(MM::OUTLINE_SHADOW_COLOR);
    painter->drawRoundedRect(box, ANGLE_LABEL_PADDING, ANGLE_LABEL_PADDING);
    painter->setPen(MM::CONTROL_COLOR);
    painter->drawText(box, Qt::AlignCenter, label);
  }

  painter->restore();
}

void MapperGLCanvas::applyZoomToView()
{
  _setZoom(_zoom, _zoomAnchor());
}

void MapperGLCanvas::setContentRect(const QRectF& rect)
{
  if (rect == _contentRect)
    return;
  _contentRect = rect;

  // Frame the new content at the current zoom.
  _setZoom(_zoom, viewport()->rect().center());
  if (!_contentRect.isEmpty())
    centerOn(_contentRect.center());
}

qreal MapperGLCanvas::_fitScale() const
{
  return _fitScale(viewport()->size());
}

qreal MapperGLCanvas::_fitScale(const QSizeF& viewSize) const
{
  // Leave room around the content for the label above its outline, for the
  // controls of vertices placed on its edges and, most of all, for the handle
  // of a shape that covers it all.
  const qreal margin = MM::HANDLE_DISTANCE + MM::HANDLE_RADIUS + FIT_MARGIN_SPACING;
  const QSizeF area = viewSize - QSizeF(2 * margin, 2 * margin);
  return Util::fitScale(_contentRect.size(), area.isEmpty() ? viewSize : area);
}

QPointF MapperGLCanvas::_zoomAnchor() const
{
  const QPoint mouse = viewport()->mapFromGlobal(QCursor::pos());
  return viewport()->rect().contains(mouse) ? QPointF(mouse) : QPointF(viewport()->rect().center());
}

void MapperGLCanvas::_setZoom(qreal zoom, const QPointF& viewAnchor)
{
  // Zoom out to ZOOM_MIN and in to ZOOM_MAX, both relative to the content
  // and in screen pixels, so that 100% and 1:1 are always reachable.
  const qreal fit = _fitScale();
  const qreal minZoom = qMin(MM::ZOOM_MIN, MM::ZOOM_MIN / fit);
  const qreal maxZoom = qMax(MM::ZOOM_MAX, MM::ZOOM_MAX / fit);
  _zoom = qBound(minZoom, zoom, maxZoom);

  // Keep the scene point under the anchor in place.
  const QPointF sceneAnchor = mapToScene(viewAnchor.toPoint());
  _updateSceneRect(fit * _zoom);
  // Showing or hiding the scroll bars just changed the size of the view.
  const qreal scale = _fitScale() * _zoom;
  resetTransform();
  this->scale(scale, scale);
  const QPointF viewCenter = QRectF(viewport()->rect()).center();
  centerOn(sceneAnchor + (viewCenter - viewAnchor) / scale);

  redraw();
  emit zoomFactorChanged(_zoom);
}

void MapperGLCanvas::_updateSceneRect(qreal scale)
{
  QRectF rect = _contentRect | scene()->itemsBoundingRect();
  if (rect.isEmpty())
  {
    // Nothing to show: no need to scroll.
    setSceneRect(QRectF(QPointF(0, 0), QSizeF(viewport()->size()) / scale));
    _setScrollBarsShown(false);
    return;
  }

  // The scroll bars are only shown when the content and the shapes do not all
  // fit in the view. The view can still be moved without them. This is
  // measured on the view without its scroll bars: showing or hiding them
  // changes the size of the view, and must not change the answer.
  const QSizeF fullView = maximumViewportSize();
  const QSizeF needed = rect.size() * (_fitScale(fullView) * _zoom);
  _setScrollBarsShown(needed.width() > fullView.width() || needed.height() > fullView.height());

  // Half a view of margin on each side, so that any point of the content or
  // shapes can be brought to the middle of the view.
  const QSizeF halfView = QSizeF(viewport()->size()) / (2 * scale);
  setSceneRect(rect.adjusted(-halfView.width(), -halfView.height(), halfView.width(), halfView.height()));
}

void MapperGLCanvas::_setScrollBarsShown(bool shown)
{
  const Qt::ScrollBarPolicy policy = shown ? Qt::ScrollBarAsNeeded : Qt::ScrollBarAlwaysOff;
  setHorizontalScrollBarPolicy(policy);
  setVerticalScrollBarPolicy(policy);
}

void MapperGLCanvas::resizeEvent(QResizeEvent* event)
{
  // Keep the same scene point in the middle, at the same relative zoom.
  const QPointF sceneCenter = mapToScene(QRect(QPoint(0, 0), event->oldSize()).center());
  QGraphicsView::resizeEvent(event);
  if (event->oldSize().isValid())
  {
    _setZoom(_zoom, viewport()->rect().center());
    centerOn(sceneCenter);
  }
  else
    fitShapeToView();
}

void MapperGLCanvas::drawBackground(QPainter* painter, const QRectF& rect)
{
  QGraphicsView::drawBackground(painter, rect);
  if (!_backgroundImage.isNull() && !_contentRect.isEmpty())
  {
    painter->save();
    painter->setRenderHint(QPainter::SmoothPixmapTransform);
    painter->drawImage(_contentRect, _backgroundImage);
    painter->restore();
  }
  // Under the shapes and their controls, so that it never hides them.
  _drawContentOutline(painter);
}

void MapperGLCanvas::setBackgroundImage(const QImage& image)
{
  _backgroundImage = image;
  redraw();
}

void MapperGLCanvas::setOutlines(const QVector<Outline>& outlines)
{
  _outlines = outlines;
  redraw();
}

void MapperGLCanvas::_drawOutlines(QPainter* painter)
{
  if (_outlines.isEmpty())
    return;

  // Drawn in screen pixels, so that they look the same at any zoom.
  const QTransform toScreen = viewportTransform();
  painter->save();
  painter->resetTransform();
  painter->setRenderHint(QPainter::Antialiasing);
  painter->setBrush(Qt::NoBrush);

  for (const Outline& outline : _outlines)
  {
    const QPolygonF polygon = toScreen.map(outline.polygon);
    QPen shadow(MM::OUTLINE_SHADOW_COLOR, OUTLINE_SHADOW_WIDTH);
    shadow.setJoinStyle(Qt::RoundJoin);
    painter->setPen(shadow);
    painter->drawPolygon(polygon);

    QPen line(outline.dashed ? MM::GUIDE_OUTLINE_COLOR : MM::FOUND_OUTLINE_COLOR, OUTLINE_WIDTH);
    line.setJoinStyle(Qt::RoundJoin);
    if (outline.dashed)
      line.setDashPattern({ OUTLINE_DASH, OUTLINE_DASH / 2 });
    painter->setPen(line);
    painter->drawPolygon(polygon);
  }

  // The numbers over all the outlines.
  QFont font = painter->font();
  font.setPixelSize(OUTLINE_LABEL_FONT_SIZE);
  painter->setFont(font);
  for (const Outline& outline : _outlines)
  {
    if (outline.label.isEmpty())
      continue;
    const QPointF middle = toScreen.map(outline.polygon.boundingRect().center());
    const QRectF disc(middle - QPointF(OUTLINE_LABEL_RADIUS, OUTLINE_LABEL_RADIUS),
                      QSizeF(2 * OUTLINE_LABEL_RADIUS, 2 * OUTLINE_LABEL_RADIUS));
    painter->setPen(Qt::NoPen);
    painter->setBrush(MM::OUTLINE_SHADOW_COLOR);
    painter->drawEllipse(disc);
    painter->setPen(MM::FOUND_OUTLINE_COLOR);
    painter->drawText(disc, Qt::AlignCenter, outline.label);
  }
  painter->restore();
}

void MapperGLCanvas::setContentLabel(const QString& label)
{
  _contentLabel = label;
  redraw();
}

void MapperGLCanvas::_drawContentOutline(QPainter* painter)
{
  if (_contentRect.isEmpty())
    return;

  // Drawn in screen pixels, so that it looks the same at any zoom.
  const QRectF frame = viewportTransform().mapRect(_contentRect);
  painter->save();
  painter->resetTransform();
  painter->setRenderHint(QPainter::Antialiasing);

  // A rounded outline around the frame, a little away from it so that it
  // does not hide the corners of the image.
  QPen pen(MM::CONTENT_OUTLINE_COLOR, CONTENT_OUTLINE_WIDTH);
  painter->setPen(pen);
  painter->setBrush(Qt::NoBrush);
  const qreal gap = CONTENT_OUTLINE_GAP + CONTENT_OUTLINE_WIDTH / 2;
  painter->drawRoundedRect(frame.adjusted(-gap, -gap, gap, gap),
                           CONTENT_OUTLINE_RADIUS, CONTENT_OUTLINE_RADIUS);

  // Its name above it: plain text, which reads as a caption rather than as
  // something to click or drag.
  if (!_contentLabel.isEmpty())
  {
    QFont font = painter->font();
    font.setPixelSize(CONTENT_LABEL_FONT_SIZE);
    painter->setFont(font);
    const QFontMetricsF metrics(font);
    const QPointF baseline(frame.left() - gap + CONTENT_OUTLINE_RADIUS,
                           frame.top() - gap - CONTENT_LABEL_SPACING - metrics.descent());
    painter->setPen(MM::CONTENT_LABEL_COLOR);
    painter->drawText(baseline, _contentLabel);
  }

  painter->restore();
}

void MapperGLCanvas::dragEnterEvent(QDragEnterEvent *event)
{
  const QMimeData *mimeData = event->mimeData();
  bool allowDrag = true;

  if (mimeData->hasUrls()) {
    foreach (QUrl url, mimeData->urls()) {
      QString fileName = url.toLocalFile();
      // Don't allow drag if file is not supported
      if (!MainWindow::window()->fileSupported(fileName, MM::FILE_EXTENSION) &&
          !MainWindow::window()->fileSupported(fileName, MM::IMAGE_FILES_FILTER) &&
          !MainWindow::window()->fileSupported(fileName, MM::VIDEO_FILES_FILTER)) {
        allowDrag = false;
      }
    }
  }

  if (allowDrag)
    event->acceptProposedAction();
}

void MapperGLCanvas::dragMoveEvent(QDragMoveEvent *event)
{
  event->acceptProposedAction();
}

void MapperGLCanvas::dragLeaveEvent(QDragLeaveEvent *event)
{
  event->accept();
}

void MapperGLCanvas::dropEvent(QDropEvent *event)
{
  const QMimeData *mimeData = event->mimeData();
  if (MainWindow::window()->dropsMediaInPerformanceMode(mimeData))
    return;

  if (mimeData->hasUrls()) {
    // In case that dragged many files
    foreach (QUrl url, mimeData->urls()) {
      QString fileName = url.toLocalFile();

      if (!fileName.isEmpty()) {
        // Test if is mmp file and exit loop
        if (MainWindow::window()->fileSupported(fileName, MM::FILE_EXTENSION)) {
          MainWindow::window()->loadFile(fileName);
          // Exit for prevent drag to many project files
          break;
        }
        // Allow to drag too many videos or images
        else {
          // Check if file is image or not
          // according to file extension
          if (MainWindow::window()->fileSupported(fileName, MM::IMAGE_FILES_FILTER))
            MainWindow::window()->importMediaFile(fileName, true);
          else
            MainWindow::window()->importMediaFile(fileName, false);
        }
      }
    }
  }
  event->acceptProposedAction();
}


bool MapperGLCanvas::_movesHandleAlone(Qt::KeyboardModifiers modifiers)
{
  // Alt, or Ctrl (Command on macOS) where the desktop keeps Alt and a drag for itself.
  return modifiers & (Qt::AltModifier | Qt::ControlModifier);
}

int MapperGLCanvas::_vertexAt(const QPoint& viewPosition)
{
  MShape::ptr shape = getCurrentShape();
  if (!shape)
    return -1;
  // Squared distances, as for choosing a vertex with the mouse.
  int minDistance = sq(MM::VERTEX_SELECT_RADIUS);
  int nearest = -1;
  for (int i = 0; i < shape->nVertices(); i++)
  {
    const int dist = distSq(viewPosition, mapFromScene(shape->getVertex(i)));
    if (dist < minDistance)
    {
      nearest = i;
      minDistance = dist;
    }
  }
  return nearest;
}

//
void MapperGLCanvas::mousePressEvent(QMouseEvent* event)
{
  // The other side shows which vertex is selected here.
  const auto updateOtherSide = qScopeGuard([this] { _updateOtherSide(); });

  // The middle button only moves the view (see mouseMoveEvent()): it selects
  // and deselects nothing, and leaves a drag of the left button as it is.
  if (event->button() == Qt::MiddleButton)
  {
    if (event->buttons() == Qt::MiddleButton)
      _lastMousePosition = event->pos();
    return;
  }

  bool mousePressedOnSomething = false;

  _mousePressedPosition = event->pos();
  _lastMousePosition = event->pos();
  QPointF pos = mapToScene(event->pos());

  // While a free shape is drawn, a click places a point, and nothing else is chosen.
  if (_isDrawingHere())
  {
    if (event->button() == Qt::LeftButton)
    {
      FreeShapeTool* tool = _mainWindow->freeShapeTool();
      const int before = tool->drawing().count();
      _placeDrawnPoint(pos, event->modifiers() & Qt::ShiftModifier);
      // A point placed, and not the click that finished: dragging from it makes it smooth.
      _drawnPointDragged = false;
      if (tool->isActive() && tool->drawing().count() > before)
        _drawnPointDrag = tool->drawing().points().last();
      else
        _drawnPointDrag.reset();
    }
    return;
  }

  // Other buttons do nothing during a drag. A left press during a drag means
  // its release was lost: end that drag, then handle the press as usual.
  if (_isDragging())
  {
    if (event->button() != Qt::LeftButton)
      return;
    if (_handleDrag)
      _endHandleDrag(true);
    _curveHandleVertex = -1;
    _endDrag();
  }
  if (event->button() == Qt::LeftButton)
    _dragCancelled = false;

  // In the input editor, a right click is on the source: its menu opens, and the selection stays.
  if (event->button() == Qt::RightButton && !isOutput())
  {
    _contextVertex = -1;
    emit shapeContextMenuRequested(event->pos());
    return;
  }

  // While learning, a click on a vertex of the current shape chooses it, to learn the
  // triggers that move it; it is selected, to show which one, but not dragged.
  if (event->button() == Qt::LeftButton && _mainWindow->learnMode()
      && _mainWindow->learnMode()->isActive())
  {
    const int vertex = _vertexAt(event->pos());
    if (vertex >= 0 && _mainWindow->learnVertex(isOutput(), vertex))
    {
      _activeVertex = vertex;
      _deselectVerticesOnOtherSide();
      redraw();
      return;
    }
  }

  // The handles of the current shape come before its vertices and the other
  // shapes, which they may cover.
  if (event->button() == Qt::LeftButton)
  {
    if (_isOnHandle(event->pos()))
    {
      MShape::ptr shape = getCurrentShape();
      _grabbedShapeCopy.reset(shape->clone());
      _handleDrag.emplace(shape->getCenter(), pos, _mainWindow->handleModeChoice()->mode());
      _pressMode = _mainWindow->handleModeChoice()->mode();
      _draggedShape = shape;
      _handleMoved = false;
      _handleDrag->setStepped(event->modifiers() & Qt::ShiftModifier);
      return;
    }
  }

  // The handles of the curves of a free shape come before its vertices.
  if (event->button() == Qt::LeftButton)
  {
    bool isOut = false;
    const int vertex = _curveHandleAt(event->pos(), &isOut);
    if (vertex >= 0)
    {
      Path* path = static_cast<Path*>(getCurrentShape().data());
      const QPointF grabbed = isOut ? path->handleOut(vertex) : path->handleIn(vertex);
      const QPointF opposite = isOut ? path->handleIn(vertex) : path->handleOut(vertex);
      _curveHandleVertex = vertex;
      _curveHandleIsOut = isOut;
      _curveHandleMoved = false;
      _oppositeHandleLength = QLineF(QPointF(), opposite).length();
      // Opposite handles have a null cross product and a negative dot product.
      const qreal cross = grabbed.x() * opposite.y() - grabbed.y() * opposite.x();
      _curveHandleCusp = std::fabs(cross) > CUSP_TOLERANCE * QLineF(QPointF(), grabbed).length() * _oppositeHandleLength
                         || QPointF::dotProduct(grabbed, opposite) > 0;
      _activeVertex = vertex;
      _deselectVerticesOnOtherSide();
      redraw();
      return;
    }
  }

  // Check for shape selection.
  if (event->buttons() & (Qt::LeftButton | Qt::RightButton))
  {
    MShape::ptr selectedShape = getCurrentShape();

    // A right click on a vertex of a free shape offers to remove it.
    _contextVertex = (event->button() == Qt::RightButton && _editableFreeShape()) ? _vertexAt(event->pos()) : -1;
    if (_contextVertex >= 0)
    {
      _activeVertex = _contextVertex;
      _deselectVerticesOnOtherSide();
      redraw();
      emit shapeContextMenuRequested(event->pos());
      return;
    }

    // Check for vertex selection first. In the source, a free shape moves only as a whole.
    const bool wholeOnly = selectedShape && !_choosesVertices();
    // Say so when a point is pressed: it is what one tries first.
    if (wholeOnly && (event->buttons() & Qt::LeftButton) && _vertexAt(event->pos()) >= 0)
      _mainWindow->statusBar()->showMessage(
            tr("The points of a free shape are moved in the output editor. Here, the whole shape moves."),
            FREE_SHAPE_HINT_MS);
    if ((event->buttons() & Qt::LeftButton) && !wholeOnly)
    {
      if (selectedShape)
      {
        // Note: we compare with the square value for fastest computation of the distance
        int minDistance = sq(MM::VERTEX_SELECT_RADIUS);

        _grabbedShapeCopy.reset(selectedShape->clone());
        _draggedShape = selectedShape;
        _dragMotion = DragMotion(pos);

        // Find the ID of the nearest vertex (from currently selected shape)
        for (int i = 0; i < selectedShape->nVertices(); i++)
        {
          int dist = distSq(_mousePressedPosition, mapFromScene(selectedShape->getVertex(i))); // squared distance
          if (dist < minDistance)
          {
            _activeVertex = i;
            minDistance = dist;

            // Vertex can be grabbed only if the mapping is not locked
            _vertexGrabbed = !isShapeLocked(selectedShape.data());
            _vertexMoved = false; // Active vertex may not moved
            mousePressedOnSomething = true;

            _grabbedVertexStart = selectedShape->getVertex(i);
            _draggedVertexPosition = _grabbedVertexStart;
          }
        }

        // One vertex is selected at a time: the one the arrow keys move.
        if (mousePressedOnSomething)
          _deselectVerticesOnOtherSide();
      }
    }

    // Possibility of changing shape in output by clicking on it.
    const MappingManager& manager = getMainWindow()->getMappingManager();
    QVector<Layer::ptr> mappings = manager.getVisibleLayers();
    for (QVector<Layer::ptr>::const_iterator it = mappings.begin();
         it != mappings.end(); ++it)
    {
      MShape::ptr shape = getShapeFromMapping(*it);

      // Check if mouse was pressed on that shape.
      if (shape && !_vertexGrabbed && shape->includesPoint(pos))
      {
        mousePressedOnSomething = true;

        // Deselect vertices.
        deselectVertices();

        // Change mapping (only available in destination).
        if (isOutput() && shape != selectedShape)
        {
          // Change current mapping.
          getMainWindow()->setCurrentLayer((*it)->getId());

          // Reset selected shape to new one.
          selectedShape = getCurrentShape();
        }

        break; // Exit loop
      }
    }

    if (selectedShape && !_vertexGrabbed && selectedShape->includesPoint(pos)) {
      if (event->buttons() & Qt::LeftButton) {
        // Shape can be grabbed only if it is not locked
        _shapeGrabbed = !isShapeLocked(selectedShape.data());
        _shapeMoved = false;
        _draggedShape = selectedShape;
        _dragMotion = DragMotion(pos);
        _draggedShapeOffset = QPointF();
      }

      // Add Right click for context menu
      if (event->buttons() & Qt::RightButton) {
        emit shapeContextMenuRequested(event->pos()); // Show the shape/mapping context menu
      }
    }
  }

  if (mousePressedOnSomething)
  {
    return;
  }

  // Deactivate.
  deselectAll();
}

void MapperGLCanvas::mouseDoubleClickEvent(QMouseEvent* event)
{
  // The second of two quick drags of the view.
  if (event->button() == Qt::MiddleButton)
  {
    mousePressEvent(event);
    return;
  }

  // The first click of the two placed a point; the second finishes the free shape.
  if (_isDrawingHere())
  {
    if (event->button() == Qt::LeftButton)
      _mainWindow->freeShapeTool()->finish();
    return;
  }

  // Qt turns the second of two quick presses into a double click: on the
  // handle, it is a press like any other (a second click goes to the next
  // mode, a press followed by a move drags).
  if (event->button() == Qt::LeftButton && (_handleDrag || _isOnHandle(event->pos())))
  {
    mousePressEvent(event);
    return;
  }

  // A double click on a vertex of a free shape makes a corner smooth, and a smooth vertex a corner;
  // on a side, it adds a point there.
  MShape::ptr shape = _editableFreeShape();
  const int vertex = shape ? _vertexAt(event->pos()) : -1;
  if (event->button() == Qt::LeftButton && vertex >= 0)
  {
    _vertexGrabbed = false;
    _mainWindow->toggleFreeShapePoint(_mainWindow->getCurrentLayerId(), vertex);
    _activeVertex = vertex;
    _deselectVerticesOnOtherSide();
    redraw();
    return;
  }
  if (event->button() == Qt::LeftButton && shape)
  {
    Path* path = static_cast<Path*>(shape.data());
    qreal t = 0;
    const int side = ShapeGeometry::nearestPathSide(path->getVertices(), path->handlesIn(), path->handlesOut(),
                                                    mapToScene(event->pos()),
                                                    MM::VERTEX_SELECT_RADIUS / getZoomFactor(), &t);
    if (side >= 0)
    {
      _mainWindow->insertFreeShapePoint(_mainWindow->getCurrentLayerId(), side, t);
      _shapeGrabbed = false;
      _activeVertex = side + 1;
      _deselectVerticesOnOtherSide();
      redraw();
      return;
    }
  }
  QGraphicsView::mouseDoubleClickEvent(event);
}

int MapperGLCanvas::_curveHandleAt(const QPoint& viewPosition, bool* isOut)
{
  MShape::ptr shape = _editableFreeShape();
  if (!shape || !hasActiveVertex())
    return -1;
  Path* path = static_cast<Path*>(shape.data());
  qreal nearestDistance = PathControlPainter::CURVE_HANDLE_GRAB_RADIUS;
  int nearest = -1;
  for (int vertex : PathControlPainter::verticesWithShownHandles(path->nVertices(), _activeVertex))
  {
    for (bool out : { false, true })
    {
      const QPointF handle = out ? path->handleOut(vertex) : path->handleIn(vertex);
      if (handle.isNull())
        continue;
      const qreal distance = QLineF(viewPosition, mapFromScene(path->getVertex(vertex) + handle)).length();
      if (distance < nearestDistance)
      {
        nearest = vertex;
        nearestDistance = distance;
        *isOut = out;
      }
    }
  }
  return nearest;
}

void MapperGLCanvas::_dragCurveHandle(const QPointF& pointer, bool keepAlone, bool constrained, bool lastOfDrag)
{
  MShape::ptr shape = _editableFreeShape();
  if (!shape || _curveHandleVertex >= shape->nVertices())
    return;
  Path* path = static_cast<Path*>(shape.data());
  const int vertex = _curveHandleVertex;
  const QPointF origin = path->getVertex(vertex);
  const QPointF handle = (constrained ? PathDrawing::alongStep(origin, pointer) : pointer) - origin;

  QPointF in = path->handleIn(vertex);
  QPointF out = path->handleOut(vertex);
  QPointF& moved = _curveHandleIsOut ? out : in;
  QPointF& opposite = _curveHandleIsOut ? in : out;
  moved = handle;
  const qreal length = QLineF(QPointF(), handle).length();
  if (!keepAlone && !_curveHandleCusp && length > 0)
    opposite = -handle * (_oppositeHandleLength / length);
  _curveHandleMoved = true;
  _mainWindow->setFreeShapeHandles(_mainWindow->getCurrentLayerId(), vertex, in, out, lastOfDrag);
}

MShape::ptr MapperGLCanvas::_editableFreeShape()
{
  MShape::ptr shape = getCurrentShape();
  if (!isOutput() || !shape || shape->getType() != MShape::Path || isShapeLocked(shape.data()))
    return MShape::ptr();
  return shape;
}

void MapperGLCanvas::mouseReleaseEvent(QMouseEvent* event)
{
  // The middle button only moved the view: a drag of the left button goes on.
  if (event->button() == Qt::MiddleButton)
  {
    _endViewDrag();
    return;
  }
  // Only the left button drags.
  if (event->button() != Qt::LeftButton)
    return;

  _drawnPointDrag.reset();
  _drawnPointDragged = false;

  // The drag was cancelled before the button was released.
  if (_dragCancelled)
  {
    _dragCancelled = false;
    return;
  }

  if (_curveHandleVertex >= 0)
  {
    // The last step of the drag closes it in the undo history.
    if (_curveHandleMoved)
      _dragCurveHandle(mapToScene(event->pos()), _movesHandleAlone(event->modifiers()),
                       event->modifiers() & Qt::ShiftModifier, true);
    _curveHandleVertex = -1;
    _hideDragKeys();
    return;
  }

  if (_handleDrag)
  {
    // A click without a drag goes to the next mode.
    const bool clicked = !_handleMoved;
    _endHandleDrag(true);
    if (clicked)
      _mainWindow->handleModeChoice()->goToNext();
    return;
  }

  _endDrag();
}

void MapperGLCanvas::mouseMoveEvent(QMouseEvent* event)
{
  QPointF scenePos = mapToScene(event->pos());

  // The release of the middle button was lost (to a dialog, for instance).
  if (_viewDragged && !(event->buttons() & Qt::MiddleButton))
    _endViewDrag();

  // After a drag was cancelled, nothing moves until the button is released.
  if (_dragCancelled)
  {
    if (event->buttons() & Qt::LeftButton)
    {
      _lastMousePosition = event->pos();
      return;
    }
    _dragCancelled = false;
  }

  if (event->buttons() == Qt::NoButton)
    _updateHoveredVertex(event->pos());

  // While a free shape is drawn, the next side follows the pointer; only the middle button
  // scrolls, since Shift keeps the side straight.
  if (_isDrawingHere())
  {
    _drawingPointer = scenePos;
    // Dragging from the point just placed gives it handles, opposite, the one leaving it under the
    // pointer; Shift holds them at 45 degrees.
    if (_drawnPointDrag && (event->buttons() & Qt::LeftButton)
        && (_drawnPointDragged
            || (event->pos() - _mousePressedPosition).manhattanLength() >= QApplication::startDragDistance()))
    {
      const QPointF pointer = (event->modifiers() & Qt::ShiftModifier)
                              ? PathDrawing::alongStep(*_drawnPointDrag, scenePos) : scenePos;
      _drawnPointDragged = true;
      _mainWindow->freeShapeTool()->setLastHandle(pointer - *_drawnPointDrag);
    }
    if (event->buttons() & Qt::MiddleButton)
      _dragView(event->pos());
    _lastMousePosition = event->pos();
    redraw();
    _mainWindow->updateMouseCoordinates();
    return;
  }

  // A handle of a curve: Alt or Ctrl moves it alone, Shift holds it at 45 degrees.
  if (_curveHandleVertex >= 0)
  {
    if (!(event->buttons() & Qt::LeftButton))
    {
      _curveHandleVertex = -1;
      _hideDragKeys();
    }
    else if (_curveHandleMoved
             || (event->pos() - _mousePressedPosition).manhattanLength() >= QApplication::startDragDistance())
    {
      _dragCurveHandle(scenePos, _movesHandleAlone(event->modifiers()), event->modifiers() & Qt::ShiftModifier, false);
      _showDragKeys(DragKind::CurveHandle);
    }
    _lastMousePosition = event->pos();
    _mainWindow->updateMouseCoordinates();
    return;
  }

  // Handle drag: Ctrl for fine motion, Shift for steps.
  if (_handleDrag)
  {
    // The release was lost (to a menu, for instance): end the drag here.
    if (!(event->buttons() & Qt::LeftButton))
      _endHandleDrag(true);
    // Until the pointer goes farther than the drag distance, it is a click:
    // nothing moves (the first move then starts from the press point).
    else if (_handleMoved
             || (event->pos() - _mousePressedPosition).manhattanLength() >= QApplication::startDragDistance())
    {
      _handleDrag->moveTo(scenePos, event->modifiers() & Qt::ControlModifier);
      _handleMoved = true;
      _showDragKeys(DragKind::Handle);
      _updateHandleDrag(event->modifiers() & Qt::ShiftModifier);
    }
  }

  // A vertex or the whole shape: Ctrl for fine motion, Shift to go straight, Alt for the other
  // state of the sticky vertices.
  else if (_vertexGrabbed || _shapeGrabbed)
  {
    // The release was lost (to a menu, for instance): end the drag here.
    if (!(event->buttons() & Qt::LeftButton))
      _endDrag();
    else
    {
      const bool fine = event->modifiers() & Qt::ControlModifier;
      _dragMotion.moveTo(scenePos, fine);
      _updateDrag(event->modifiers() & Qt::ShiftModifier, _dragSticks(fine, event->modifiers() & Qt::AltModifier));
    }
  }

  // Window translation action
  else if (event->buttons() & Qt::MiddleButton)
  {
    _dragView(event->pos());
  }
  else if ((event->modifiers() & Qt::ShiftModifier) && (event->buttons() & Qt::LeftButton))
  {
    _scrollBy(_lastMousePosition - event->pos());
  }

  // Reset last mouse position.
  _lastMousePosition = event->pos();

  if (isOutput())
    _mainWindow->updateMouseCoordinates();
}

bool MapperGLCanvas::isShapeLocked(const MShape* shape)
{
  const MainWindow* window = MainWindow::window();
  if (!window)
    return shape && shape->isLocked();
  return !window->getMappingManager().canChangeGeometry(shape, MappingManager::ChangeOrigin::Interface);
}

bool MapperGLCanvas::_isOnHandle(const QPoint& viewPosition)
{
  MShape::ptr shape = getCurrentShape();
  if (!shape || isShapeLocked(shape.data()) || !MainWindow::window()->displayControls())
    return false;

  const QPointF handleInView = mapFromScene(handlePosition(*shape, MM::HANDLE_DISTANCE / getZoomFactor()));
  return distSq(QPointF(viewPosition), handleInView) < sq(MM::VERTEX_SELECT_RADIUS);
}

bool MapperGLCanvas::_draggedShapeIsCurrent()
{
  MShape::ptr shape = _draggedShape.toStrongRef();
  return shape && shape == getCurrentShape() && !isShapeLocked(shape.data());
}

void MapperGLCanvas::_updateHandleDrag(bool stepped)
{
  if (!_draggedShapeIsCurrent())
  {
    _endHandleDrag(false);
    return;
  }
  _handleDrag->setStepped(stepped);
  undoStack->push(new ScaleRotateShapeCommand(this, TransformShapeCommand::FREE, _pressMode, _grabbedShapeCopy,
                                              _handleDrag->transform()));
}

void MapperGLCanvas::_endHandleDrag(bool commit)
{
  // Commit what is shown: the steps of the last update, not the keys held now.
  if (commit && _handleMoved && _draggedShapeIsCurrent())
    undoStack->push(new ScaleRotateShapeCommand(this, TransformShapeCommand::RELEASE, _pressMode, _grabbedShapeCopy,
                                                _handleDrag->transform()));
  _handleDrag.reset();
  _draggedShape.clear();
  _hideDragKeys();
  _handleMoved = false;
}

bool MapperGLCanvas::_isDragKey(int key)
{
  return key == Qt::Key_Shift || key == Qt::Key_Alt;
}

bool MapperGLCanvas::_dragKeyHeld(const QKeyEvent* event, Qt::Key key, bool pressed)
{
  // The modifiers of a modifier key's own event differ between systems: the event itself tells.
  if (event->key() == key)
    return pressed;
  return event->modifiers() & (key == Qt::Key_Shift ? Qt::ShiftModifier : Qt::AltModifier);
}

bool MapperGLCanvas::_isDragging() const
{
  return _vertexGrabbed || _shapeGrabbed || _handleDrag || _curveHandleVertex >= 0;
}

bool MapperGLCanvas::_dragSticks(bool fine, bool otherState) const
{
  return (_mainWindow->isStickyVertices() && !fine) != otherState;
}

void MapperGLCanvas::_updateDrag(bool straight, bool sticks)
{
  // The layer may be locked, deleted or left during the drag.
  if (!_draggedShapeIsCurrent())
  {
    _endDrag();
    return;
  }

  const QPointF offset = _dragMotion.offset(straight);
  if (_vertexGrabbed)
  {
    QPointF position = _grabbedVertexStart + offset;
    if (sticks)
    {
      _snapVertex(&position);
      // A straight drag stays on its line: it stops level with the other vertex.
      if (straight && _dragMotion.goesAcross())
        position.setY(_grabbedVertexStart.y());
      else if (straight)
        position.setX(_grabbedVertexStart.x());
    }
    if (position == _draggedVertexPosition)
      return;
    _vertexMoved = true;
    _draggedVertexPosition = position;
    undoStack->push(new MoveVertexCommand(this, TransformShapeCommand::FREE, _activeVertex, position,
                                          _grabbedShapeCopy));
    _showDragKeys(DragKind::Vertex);
  }
  else
  {
    if (offset == _draggedShapeOffset)
      return;
    _shapeMoved = true;
    undoStack->push(new TranslateShapeCommand(this, TransformShapeCommand::FREE, offset - _draggedShapeOffset));
    _draggedShapeOffset = offset;
    _showDragKeys(DragKind::Shape);
  }
}

void MapperGLCanvas::_endDrag()
{
  // Commit what is shown, not the keys held now.
  if (_vertexGrabbed && _vertexMoved && _draggedShapeIsCurrent())
    undoStack->push(new MoveVertexCommand(this, TransformShapeCommand::RELEASE, _activeVertex,
                                          _draggedVertexPosition, _grabbedShapeCopy));
  else if (_shapeGrabbed && _shapeMoved && _draggedShapeIsCurrent())
    undoStack->push(new TranslateShapeCommand(this, TransformShapeCommand::RELEASE, QPointF()));

  _vertexGrabbed = false;
  _vertexMoved = false;
  _shapeGrabbed = false;
  _shapeMoved = false;
  _draggedShape.clear();
  _hideDragKeys();

  // Shapes may have moved past the scroll bars' reach.
  _updateSceneRect(getZoomFactor());
}

void MapperGLCanvas::_cancelDrag()
{
  // Take back what the drag did, if it moved something, then forget it.
  if (_curveHandleVertex >= 0)
  {
    if (_curveHandleMoved)
      undoStack->push(new CancelDragCommand(EditFreeShapeCommand::DRAG_HANDLE_ID));
    _curveHandleVertex = -1;
    _curveHandleMoved = false;
  }
  else if (_draggedShapeIsCurrent())
  {
    if (_handleDrag && _handleMoved)
      undoStack->push(new CancelDragCommand(CMD_MOUSE_SCALE_ROTATE_SHAPE));
    else if (_vertexGrabbed && _vertexMoved)
      undoStack->push(new CancelDragCommand(CMD_MOUSE_MOVE_VERTEX));
    else if (_shapeGrabbed && _shapeMoved)
      undoStack->push(new CancelDragCommand(CMD_MOUSE_TRANSLATE_SHAPE));
  }
  _handleMoved = false;
  _vertexMoved = false;
  _shapeMoved = false;
  if (_handleDrag)
    _endHandleDrag(false);
  _endDrag();
  _dragCancelled = true;
  redraw();
}

void MapperGLCanvas::_showDragKeys(DragKind kind)
{
  // While learning, the status bar says what to do.
  if (_dragKeysShown || (_mainWindow->learnMode() && _mainWindow->learnMode()->isActive()))
    return;
#ifdef Q_OS_MACOS
  const QString fine = QStringLiteral("Cmd");
#else
  const QString fine = QStringLiteral("Ctrl");
#endif
  QString keys;
  switch (kind)
  {
  case DragKind::Vertex:
    keys = _mainWindow->isStickyVertices()
           ? tr("Shift: straight. %1: fine motion, without sticking. Alt: without sticking to the other vertices. Escape: cancel.").arg(fine)
           : tr("Shift: straight. %1: fine motion. Alt: stick to the other vertices. Escape: cancel.").arg(fine);
    break;
  case DragKind::Shape:
    keys = tr("Shift: straight. %1: fine motion. Escape: cancel.").arg(fine);
    break;
  case DragKind::Handle:
    keys = tr("Shift: steps of 15° or 10 %. %1: fine motion. Escape: cancel.").arg(fine);
    break;
  case DragKind::CurveHandle:
    keys = tr("Shift: across, up and down or at 45°. Alt or %1: this handle alone. Escape: cancel.").arg(fine);
    break;
  }
  _mainWindow->statusBar()->showMessage(keys);
  _dragKeysShown = true;
}

void MapperGLCanvas::_hideDragKeys()
{
  if (!_dragKeysShown)
    return;
  _dragKeysShown = false;
  _mainWindow->statusBar()->clearMessage();
}

int MapperGLCanvas::hoveredVertex()
{
  const MShape::ptr shape = _hoveredShape.toStrongRef();
  return shape && shape == getCurrentShape() ? _hoveredVertex : NO_VERTEX;
}

void MapperGLCanvas::_updateHoveredVertex(const QPoint& viewPosition)
{
  const MShape::ptr shape = getCurrentShape();
  int vertex = NO_VERTEX;
  if (shape && _choosesVertices() && !isShapeLocked(shape.data()) && _mainWindow->displayControls()
      && !_isDrawingHere())
    vertex = _vertexAt(viewPosition);
  if (vertex == hoveredVertex())
    return;
  _hoveredVertex = vertex;
  _hoveredShape = shape;
  redraw();
}

void MapperGLCanvas::leaveEvent(QEvent* event)
{
  QGraphicsView::leaveEvent(event);
  if (hoveredVertex() != NO_VERTEX)
  {
    _hoveredVertex = NO_VERTEX;
    redraw();
  }
  // The side to come follows the pointer only over the editor.
  if (_drawingPointer)
  {
    _drawingPointer.reset();
    redraw();
  }
  if (isOutput())
    _mainWindow->updateMouseCoordinates();
}

void MapperGLCanvas::_dragView(const QPoint& pointer)
{
  if (!_viewDragged)
  {
    _viewDragged = true;
    viewport()->setCursor(Qt::ClosedHandCursor);
  }
  _scrollBy(_lastMousePosition - pointer);
}

void MapperGLCanvas::_endViewDrag()
{
  if (!_viewDragged)
    return;
  _viewDragged = false;
  viewport()->unsetCursor();
}

void MapperGLCanvas::_scrollBy(const QPoint& distance)
{
  horizontalScrollBar()->setValue(horizontalScrollBar()->value() + distance.x());
  verticalScrollBar()->setValue(verticalScrollBar()->value() + distance.y());
}


void MapperGLCanvas::focusOutEvent(QFocusEvent* event)
{
  // A drag cannot go on without the focus (a dialog or another window opened).
  if (_handleDrag)
    _endHandleDrag(true);
  QGraphicsView::focusOutEvent(event);
}

void MapperGLCanvas::keyReleaseEvent(QKeyEvent* event)
{
  // Releasing Shift or Alt during a drag shows at once.
  if (event->key() == Qt::Key_Shift && _handleDrag && _handleMoved)
    _updateHandleDrag(false);
  else if (_isDragKey(event->key()) && (_vertexMoved || _shapeMoved))
    _updateDrag(_dragKeyHeld(event, Qt::Key_Shift, false),
                _dragSticks(event->modifiers() & Qt::ControlModifier, _dragKeyHeld(event, Qt::Key_Alt, false)));
  // While a free shape is drawn, the next side is no longer kept straight.
  if (_isDrawingHere() && event->key() == Qt::Key_Shift)
    redraw();
  QGraphicsView::keyReleaseEvent(event);
}

void MapperGLCanvas::keyPressEvent(QKeyEvent* event)
{
  // The other side shows which vertex is selected here.
  const auto updateOtherSide = qScopeGuard([this] { _updateOtherSide(); });

  // Pressing Shift during a handle drag shows the steps at once.
  if (_handleDrag && _handleMoved && event->key() == Qt::Key_Shift)
  {
    // (The modifiers of a modifier key's own event differ between systems.)
    _updateHandleDrag(true);
    return;
  }
  if ((_vertexGrabbed || _shapeGrabbed) && _isDragKey(event->key()))
  {
    if (_vertexMoved || _shapeMoved)
      _updateDrag(_dragKeyHeld(event, Qt::Key_Shift, true),
                  _dragSticks(event->modifiers() & Qt::ControlModifier, _dragKeyHeld(event, Qt::Key_Alt, true)));
    return;
  }

  // While a free shape is drawn, Shift keeps the next side straight at once.
  if (_isDrawingHere() && event->key() == Qt::Key_Shift)
  {
    redraw();
    return;
  }

  // A vertex stays selected when its shape goes away (its layer was deleted, no
  // layer is selected anymore) or loses vertices: it is not selected anymore.
  const MShape::ptr shape = getCurrentShape();
  if (hasActiveVertex() && (!shape || _activeVertex >= shape->nVertices()))
    deselectVertices();

  if (_runKeyAction(EditorKeys::actionOfKey(event->key(), event->modifiers(), _editorState())))
    return;

  // Checks if the key has been handled by this function or needs to be deferred to superclass.
  bool handledKey = true;

  if (event->matches(QKeySequence::Undo))
  {
    undoStack->undo();
  }
  else if (event->matches(QKeySequence::Redo))
  {
    undoStack->redo();
  }
  // Case 1: zoom in with CTRL++
  else if (event->matches(QKeySequence::ZoomIn))
  {
    increaseZoomLevel();
  }
  else if (event->matches(QKeySequence::ZoomOut))
  {
    decreaseZoomLevel();
  }
  else if (event->modifiers() & Qt::ControlModifier)
  {
    if (event->key() == Qt::Key_0)
    {
      fitShapeToView();
    }
    // Case 2: zoom in with CTRL+=
    else if (event->key() == Qt::Key_Equal ||
             // Case 3: zoom in with CTRL+SHIFT++
             ((event->modifiers() & Qt::ShiftModifier) && event->key() == Qt::Key_Plus))
    {
      increaseZoomLevel();
    }
    else
    {
      handledKey = false;
    }
  }
  // Without a layer to move, the arrows move the view.
  else if (event->key() == Qt::Key_Up)
  {
    _scrollBy(QPoint(0, -WheelNavigation::SCROLL_STEP));
  }
  else if (event->key() == Qt::Key_Down)
  {
    _scrollBy(QPoint(0, WheelNavigation::SCROLL_STEP));
  }
  else if (event->key() == Qt::Key_Right)
  {
    _scrollBy(QPoint(WheelNavigation::SCROLL_STEP, 0));
  }
  else if (event->key() == Qt::Key_Left)
  {
    _scrollBy(QPoint(-WheelNavigation::SCROLL_STEP, 0));
  }
  else
  {
    handledKey = false;
  }

  // Defer unhandled keys to parent.
  if (! handledKey)
  {
    QWidget::keyPressEvent(event);
  }
}

bool MapperGLCanvas::_choosesVertices()
{
  const MShape::ptr shape = getCurrentShape();
  return shape && (isOutput() || shape->getType() != MShape::Path);
}

EditorState MapperGLCanvas::_editorState()
{
  EditorState state;
  state.isDragging = _isDragging();
  // While a free shape is drawn, the keys are those of the drawing.
  const MShape::ptr shape = getCurrentShape();
  if (!shape || _isDrawingHere())
    return state;
  state.hasShape = true;
  state.choosesVertices = _choosesVertices();
  state.hasVertex = state.choosesVertices && hasActiveVertex() && _activeVertex < shape->nVertices();
  state.isFreeShape = isOutput() && shape->getType() == MShape::Path;
  state.isLocked = isShapeLocked(shape.data());
  return state;
}

bool MapperGLCanvas::_runKeyAction(const EditorKeyAction& action)
{
  const MShape::ptr shape = getCurrentShape();
  switch (action.command)
  {
  case EditorCommand::None:
    return false;
  case EditorCommand::Nothing:
    return true;
  case EditorCommand::CancelDrag:
    _cancelDrag();
    return true;
  case EditorCommand::MoveVertex:
    // Enable to Undo and Redo when arrow keys move the position of vertices. The steps are in
    // pixels of the image, whatever the zoom, and keep the fractions of the position.
    undoStack->push(new MoveVertexCommand(this, TransformShapeCommand::STEP, _activeVertex,
                                          shape->getVertex(_activeVertex) + action.offset));
    break;
  case EditorCommand::MoveLayer:
    undoStack->push(new TranslateShapeCommand(this, TransformShapeCommand::STEP, action.offset));
    break;
  case EditorCommand::NextVertex:
    chooseNextVertex(true);
    return true;
  case EditorCommand::PreviousVertex:
    chooseNextVertex(false);
    return true;
  case EditorCommand::NeighbourVertex:
  {
    const int vertex = VertexOrder::neighbour(*shape, _activeVertex, action.offset);
    if (vertex != VertexOrder::NONE)
      _selectVertex(vertex);
    return true;
  }
  case EditorCommand::StickVertex:
    _mainWindow->stickVertexTowards(this, action.offset);
    return true;
  case EditorCommand::RemoveVertex:
    if (_mainWindow->removeFreeShapePoint(_mainWindow->getCurrentLayerId(), _activeVertex))
      _activeVertex = NO_VERTEX;
    break;
  }
  _editedWithKeys();
  return true;
}

void MapperGLCanvas::_selectVertex(int vertex)
{
  _activeVertex = vertex;
  _deselectVerticesOnOtherSide();
  _updateOtherSide();
  redraw();
  _editedWithKeys();
}

void MapperGLCanvas::chooseNextVertex(bool forward)
{
  if (!_choosesVertices() || _isDragging() || _isDrawingHere())
    return;
  const int vertex = VertexOrder::next(*getCurrentShape(), _activeVertex, forward);
  if (vertex != VertexOrder::NONE)
    _selectVertex(vertex);
}

MapperGLCanvas::StickResult MapperGLCanvas::stickVertexTowards(const QPointF& direction)
{
  const EditorState state = _editorState();
  if (!state.hasVertex || state.isDragging)
    return StickResult::NoVertexSelected;
  if (state.isLocked)
    return StickResult::Locked;

  const MShape::ptr shape = getCurrentShape();
  const QPointF position = shape->getVertex(_activeVertex);
  QVector<QPointF> points = _stickyPoints();
  while (!points.isEmpty())
  {
    const int index = VertexOrder::nearestInDirection(position, points, direction);
    if (index == VertexOrder::NONE)
      break;
    // A mesh keeps its vertices from crossing its sides, and would leave this one on the way:
    // the next point on that side is tried.
    const QPointF target = points[index];
    const MShape::ptr moved(shape->clone());
    moved->setVertex(_activeVertex, target);
    if (moved->getVertex(_activeVertex) != target)
    {
      points.remove(index);
      continue;
    }
    undoStack->push(new MoveVertexCommand(this, TransformShapeCommand::SINGLE, _activeVertex, target));
    _editedWithKeys();
    return StickResult::Moved;
  }
  return StickResult::NothingToStickTo;
}

bool MapperGLCanvas::focusNextPrevChild(bool next)
{
  const int key = next ? Qt::Key_Tab : Qt::Key_Backtab;
  if (_runKeyAction(EditorKeys::actionOfKey(key, Qt::NoModifier, _editorState())))
    return true;
  return QGraphicsView::focusNextPrevChild(next);
}

bool MapperGLCanvas::event(QEvent* event)
{
  if (event->type() == QEvent::ShortcutOverride)
  {
    const QKeyEvent* keyEvent = static_cast<QKeyEvent*>(event);
    if (EditorKeys::comesBeforeShortcuts(keyEvent->key(), keyEvent->modifiers(), _editorState()))
    {
      event->accept();
      return true;
    }
  }
  return QGraphicsView::event(event);
}

void MapperGLCanvas::updateCanvas()
{
  redraw();
  scene()->update();
}

void MapperGLCanvas::deselectVertices()
{
  _activeVertex = NO_VERTEX;
  _vertexGrabbed = false;
  _vertexMoved = false;
}

QList<MapperGLCanvas*> MapperGLCanvas::_otherSideCanvases() const
{
  // The output window shows the same shapes as the output editor: they are on
  // the same side.
  QList<MapperGLCanvas*> others;
  const QList<MapperGLCanvas*> canvases = { _mainWindow->getSourceCanvas(), _mainWindow->getDestinationCanvas(),
                                            _mainWindow->getOutputWindow()->getCanvas() };
  for (MapperGLCanvas* canvas : canvases)
  {
    if (canvas && canvas->isOutput() != isOutput())
      others << canvas;
  }
  return others;
}

void MapperGLCanvas::_deselectVerticesOnOtherSide()
{
  for (MapperGLCanvas* canvas : _otherSideCanvases())
    canvas->deselectVertices();
}

void MapperGLCanvas::_updateOtherSide()
{
  for (MapperGLCanvas* canvas : _otherSideCanvases())
    canvas->redraw();
}

int MapperGLCanvas::_linkedVertex() const
{
  for (MapperGLCanvas* canvas : _otherSideCanvases())
  {
    if (canvas->hasActiveVertex())
      return canvas->getActiveVertexIndex();
  }
  return NO_VERTEX;
}

void MapperGLCanvas::deselectAll()
{
  deselectVertices();
  _shapeGrabbed = false;
  _shapeMoved = false;
}

void MapperGLCanvas::wheelEvent(QWheelEvent *event)
{
  _wheelNavigation.setDevice(WheelNavigation::Device(
        QSettings().value(WheelNavigation::DEVICE_SETTING, int(WheelNavigation::Device::Automatic)).toInt()));
  const WheelAction action = _wheelNavigation.handle(event->angleDelta(), event->pixelDelta(), event->modifiers(),
                                                     event->timestamp());
  if (action.zoomSteps > 0)
    increaseZoomLevel(action.zoomSteps);
  else if (action.zoomSteps < 0)
    decreaseZoomLevel(-action.zoomSteps);
  if (!action.scroll.isNull())
    _scrollBy(action.scroll);
  event->accept();
}

bool MapperGLCanvas::viewportEvent(QEvent* event)
{
  // Two fingers moving apart or together on a touchpad zoom in or out, around
  // the point between them.
  if (event->type() == QEvent::NativeGesture && _zoomsWithGestures())
  {
    const QNativeGestureEvent* gesture = static_cast<QNativeGestureEvent*>(event);
    if (gesture->gestureType() == Qt::ZoomNativeGesture)
    {
      // The value is the part of the current zoom to add or to take away.
      _setZoom(_zoom * (1 + gesture->value()), gesture->position());
      event->accept();
      return true;
    }
  }
  return QGraphicsView::viewportEvent(event);
}

bool MapperGLCanvas::eventFilter(QObject *target, QEvent *event)
{
  if (event->type() == QEvent::KeyPress)
  {
    QKeyEvent *keyEvent = static_cast<QKeyEvent *>(event);
    // A key the output window gets itself, before a click in it, acts on the vertex selected there,
    // and may choose another one.
    MapperGLCanvas* output = getMainWindow()->getOutputWindow()->getCanvas();
    setActiveVertexIndex(output->getActiveVertexIndex());
    MapperGLCanvas::keyPressEvent(keyEvent);
    output->setActiveVertexIndex(getActiveVertexIndex());
    output->redraw();
    return true;
  }
  else
  {
    return QObject::eventFilter(target, event);
  }
}

void MapperGLCanvas::increaseZoomLevel(int steps)
{
  _setZoom(_zoom * qPow(MM::ZOOM_FACTOR, steps), _zoomAnchor());
}

void MapperGLCanvas::decreaseZoomLevel(int steps)
{
  _setZoom(_zoom / qPow(MM::ZOOM_FACTOR, steps), _zoomAnchor());
}

void MapperGLCanvas::resetZoomLevel()
{
  _setZoom(1.0 / _fitScale(), _zoomAnchor());
}

void MapperGLCanvas::fitShapeToView()
{
  _setZoom(1.0, viewport()->rect().center());
  if (!_contentRect.isEmpty())
    centerOn(_contentRect.center());
}

void MapperGLCanvas::setZoomFromMenu(const QString &text)
{
  // Get text choosen by user and convert it to a factor ("50%" -> 0.5).
  bool ok;
  const qreal percent = QString(text).remove(QChar('%')).trimmed().toDouble(&ok);
  if (ok && percent > 0)
    _setZoom(percent / 100, viewport()->rect().center());
}

QVector<QPointF> MapperGLCanvas::_stickyPoints()
{
  const MappingManager& manager = _mainWindow->getMappingManager();
  const Layer::ptr current = manager.getLayerById(_mainWindow->getCurrentLayerId());
  const MShape::ptr currentShape = getCurrentShape();
  QVector<QPointF> points;
  for (const Layer::ptr& layer : manager.getVisibleLayers())
  {
    const MShape::ptr shape = getShapeFromMapping(layer);
    if (!shape || shape == currentShape || (!isOutput() && current && layer->getSource() != current->getSource()))
      continue;
    for (int i = 0; i < shape->nVertices(); i++)
      points << shape->getVertex(i);
  }
  return points;
}

void MapperGLCanvas::_snapVertex(QPointF* p)
{
  QSettings settings;
  int vertexStickRadius = settings.value("vertexStickRadius", MM::VERTEX_STICK_RADIUS).toInt();
  const MappingManager& manager = MainWindow::window()->getMappingManager();
  MShape::ptr currentShape = getCurrentShape();
  for (int i = 0; i < manager.nLayers(); i++)
  {
    MShape::ptr shape = getShapeFromMapping(manager.getLayer(i));
    if (shape && shape != currentShape)
    {
      for (int vertex = 0; vertex < shape->nVertices(); vertex++)
      {
        const QPointF& v = shape->getVertex(vertex);
        if (distIsInside(v, *p, vertexStickRadius))
        {
          p->setX(v.x());
          p->setY(v.y());
        }
      }
    }
  }
}

}
