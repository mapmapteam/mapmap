/*
 * OutputGLCanvas.cpp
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

#include "OutputGLCanvas.h"
#include "MainWindow.h"

#ifdef Q_OS_MACOS
#include "MacCursor.h"
#endif

#include <QApplication>
#include <QCursor>
#include <QPainterPath>

#include "Util.h"

namespace mmp {

OutputGLCanvas::OutputGLCanvas(MainWindow* mainWindow, QWidget* parent, QGraphicsScene* scene)
: MapperGLCanvas(mainWindow, true, parent, scene),
  _displayCrosshair(false),
  _displayTestSignal(false),
  _windowIsHovered(false),
  _editingIsVisible(true),
  _outputOpacity(1.0),
  _outputHidden(false)
{
  // Disable scrollbars.
  setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

  // No frame around the view: it would shift the output by its width.
  setFrameShape(QFrame::NoFrame);

  // Scaling must keep the output frame centered, not follow the mouse.
  setTransformationAnchor(QGraphicsView::AnchorViewCenter);

  _frameStats.setName("output");

  if (canvasWindow())
  {
    // The image must never be torn, in front of an audience.
    canvasWindow()->setWaitsForScreen(true);
    applyEdgeSmoothing();
  }

  // Only show the mapping when the mouse is idle.
  _idleTimer.setSingleShot(true);
  _idleTimer.setInterval(EDITING_HIDE_DELAY);
  connect(&_idleTimer, &QTimer::timeout, this, &OutputGLCanvas::_hideEditing);
}

void OutputGLCanvas::applyEdgeSmoothing()
{
  if (!canvasWindow())
    return;
  const QString smoothing = QSettings().value("outputEdgeSmoothing", MM::DEFAULT_EDGE_SMOOTHING).toString();
  if (smoothing == MM::SMOOTH_EDGES_ALWAYS)
    canvasWindow()->smoothEdgesUpTo(CanvasWindow::ANY_SIZE);
  else if (smoothing == MM::SMOOTH_EDGES_NEVER)
    canvasWindow()->smoothEdgesUpTo(0);
  else
    canvasWindow()->smoothEdgesUpTo(CanvasWindow::MAX_SMOOTHED_PIXELS);
}

void OutputGLCanvas::setOutputFrame(const QRectF& frame)
{
  _outputFrame = frame;
  setSceneRect(frame);
  _fitOutputFrame();
}

void OutputGLCanvas::_fitOutputFrame()
{
  if (_outputFrame.isEmpty())
    return;
  const qreal scale = Util::fitScale(_outputFrame.size(), viewport()->size());
  resetTransform();
  this->scale(scale, scale);
  centerOn(_outputFrame.center());
  redraw();
}

void OutputGLCanvas::_maskOutsideOutputFrame(QPainter* painter, const QRectF& rect)
{
  if (_outputFrame.isEmpty() || _outputFrame.contains(rect))
    return;
  QPainterPath outside;
  outside.addRect(rect);
  QPainterPath frame;
  frame.addRect(_outputFrame);
  painter->fillPath(outside.subtracted(frame), Qt::black);
}

void OutputGLCanvas::setOutputLevel(double opacity, bool hidden)
{
  const qreal level = qBound(0.0, opacity, 1.0);
  if (level == _outputOpacity && hidden == _outputHidden)
    return;
  _outputOpacity = level;
  _outputHidden = hidden;
  redraw();
}

void OutputGLCanvas::_darkenOutputFrame(QPainter* painter)
{
  if (_outputOpacity >= 1.0)
    return;
  QColor veil(Qt::black);
  veil.setAlphaF(1.0 - _outputOpacity);
  painter->fillRect(_outputFrame, veil);
}

void OutputGLCanvas::resizeEvent(QResizeEvent* event)
{
  QGraphicsView::resizeEvent(event);
  _fitOutputFrame();
}


void OutputGLCanvas::setSyphonOutputEnabled(bool on)
{
#ifdef HAVE_SYPHON
  _syphonOutput.setEnabled(on);
  // Repaint so the server starts/stops publishing promptly.
  redraw();
#else
  Q_UNUSED(on);
#endif
}

bool OutputGLCanvas::isSyphonOutputEnabled() const
{
#ifdef HAVE_SYPHON
  return _syphonOutput.isEnabled();
#else
  return false;
#endif
}

void OutputGLCanvas::setSyphonServerName(const QString& name)
{
#ifdef HAVE_SYPHON
  _syphonOutput.setServerName(name);
#else
  Q_UNUSED(name);
#endif
}

void OutputGLCanvas::setPatternImage(const QImage& image)
{
  const bool wasShown = !_patternImage.isNull();
  _patternImage = image;
  if (!image.isNull())
    _hidePointerOverPattern();
  else if (wasShown)
  {
    // As before the images: the cursor of the window, unless the mouse is idle.
    if (_editingIsVisible)
    {
      viewport()->unsetCursor();
#ifdef Q_OS_MACOS
      setMacCursorHiddenUntilMouseMoves(false);
#endif
    }
    else
      viewport()->setCursor(Qt::BlankCursor);
  }
  redraw();
}

void OutputGLCanvas::_hidePointerOverPattern()
{
  // The camera would film the pointer over the images.
  viewport()->setCursor(Qt::BlankCursor);
#ifdef Q_OS_MACOS
  // A blank cursor is not enough when the window came under a still mouse:
  // hide it again at each image, as long as it is over the output.
  const QPoint pointer = QCursor::pos();
  if (window()->frameGeometry().contains(pointer))
    setMacCursorHiddenUntilMouseMoves(true);
#endif
}

void OutputGLCanvas::_drawPatternImage(QPainter* painter)
{
  // In window pixels, over black, without smoothing: the edges of the finest
  // stripes must stay sharp.
  painter->save();
  painter->resetTransform();
  painter->fillRect(viewport()->rect(), Qt::black);
  painter->setRenderHint(QPainter::SmoothPixmapTransform, false);
  painter->drawImage(viewportTransform().mapRect(_outputFrame), _patternImage);
  painter->restore();
}

void OutputGLCanvas::drawForeground(QPainter *painter , const QRectF &rect)
{
#if defined(HAVE_SYPHON) && defined(SYPHON_OUTPUT_EXPERIMENTAL)
  // Publish the clean composition (background + mappings, no editing overlays or
  // test signal) to Syphon before the foreground is drawn. drawForeground runs
  // after the background and all items, so the framebuffer holds the full frame.
  // DISABLED — see the SYPHON_OUTPUT_EXPERIMENTAL note in src/src.pri.
  if (_syphonOutput.isEnabled())
  {
    painter->beginNativePainting();
    _syphonOutput.publishCurrentFramebuffer();
    painter->endNativePainting();
  }
#endif

  QSettings settings;
  bool controlOnMouseOver = settings.value("showControlOnMouseOver", MM::SHOW_OUTPUT_ON_MOUSE_HOVER).toBool();

  // Shapes reaching outside the output frame must not show around it.
  _maskOutsideOutputFrame(painter, rect);
  // The general opacity darkens the shapes, not the tools drawn over them below.
  _darkenOutputFrame(painter);

  if (!_patternImage.isNull())
  {
    _drawPatternImage(painter);
  }
  else if (_displayTestSignal)
  {
    // Draw the preferred signal test card, in window pixels.
    int testCard = settings.value("signalTestCard", MM::DEFAULT_TEST_CARD).toInt();
    painter->resetTransform();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->save();
    switch (testCard) {
    case MM::Classic:
      _drawClassicTestSignal(painter);
      break;
    case MM::PAL:
      _drawPALTestCard(painter);
      break;
    case MM::NTSC:
      _drawNTSCTestCard(painter);
      break;
    default: // Do nothing;
      break;
    }
    painter->restore();
  }
  else if (_editingIsVisible && !_outputHidden
           && (!controlOnMouseOver || (MainWindow::window()->displayControls() && _windowIsHovered)))
  {
    MapperGLCanvas::drawForeground(painter, rect);

    // Display crosshair cursor.
    if (_displayCrosshair)
    {
      // Where a click would be received, so that the crosshair shows it.
      const QPointF cursorPosition = mapToScene(viewport()->mapFromGlobal(QCursor::pos()));
      if (rect.contains(cursorPosition))
      {
//        painter->setPen(MM::CONTROL_COLOR);
//        painter->drawLine(cursorPosition.x(), rect.y(), cursorPosition.x(), rect.height());
//        painter->drawLine(rect.x(), cursorPosition.y(), rect.width(), cursorPosition.y());
        // Draw crosshair line
        // Sizes are in window pixels, whatever the scale of the output frame.
        const qreal lineWidth   = CROSSHAIR_LINE_WIDTH / getZoomFactor();
        const qreal pointerSize = CROSSHAIR_POINTER_SIZE / getZoomFactor();
        QPen pen(MM::CROSSHAIR_STROKE);
        pen.setCosmetic(true);
        painter->setPen(pen);
        painter->setBrush(MM::CONTROL_COLOR);
        painter->drawRect(QRectF(cursorPosition.x() - lineWidth / 2, rect.y(), lineWidth, rect.height()));
        painter->drawRect(QRectF(rect.x(), cursorPosition.y() - lineWidth / 2, rect.width(), lineWidth));
        // Draw crosshair pointer
        pen.setColor(MM::CONTROL_COLOR);
        painter->setPen(pen);
        painter->setBrush(MM::CROSSHAIR_STROKE);
        painter->drawRect(QRectF(cursorPosition.x() - pointerSize / 2, cursorPosition.y() - pointerSize / 2,
                                 pointerSize, pointerSize));
      }
    }
  }

}

void OutputGLCanvas::enterEvent(QEnterEvent *event)
{
  _windowIsHovered = true;
  _showEditing();
  QGraphicsView::enterEvent(event);
}

void OutputGLCanvas::leaveEvent(QEvent *event)
{
  _windowIsHovered = false;
  // The user may be editing in the main window.
  _showEditing();
  MapperGLCanvas::leaveEvent(event);
}

bool OutputGLCanvas::viewportEvent(QEvent *event)
{
  switch (event->type())
  {
  case QEvent::MouseMove:
  {
    // Some systems send a move when the cursor changes, even if the mouse is still.
    const QPoint position = static_cast<QMouseEvent*>(event)->globalPosition().toPoint();
    if (position != _lastPointerPosition)
    {
      _lastPointerPosition = position;
      _showEditing();
    }
    break;
  }
  case QEvent::MouseButtonPress:
  case QEvent::MouseButtonRelease:
  case QEvent::MouseButtonDblClick:
  case QEvent::Wheel:
    _showEditing();
    break;
  default:
    break;
  }
  return MapperGLCanvas::viewportEvent(event);
}

void OutputGLCanvas::showEvent(QShowEvent *event)
{
  MapperGLCanvas::showEvent(event);
  _showEditing();
}

void OutputGLCanvas::keyPressEvent(QKeyEvent *event)
{
  if (hasActiveVertex())
  {
    switch (event->key())
    {
    case Qt::Key_Up:
    case Qt::Key_Down:
    case Qt::Key_Left:
    case Qt::Key_Right:
    case Qt::Key_Space: // with Shift: next vertex
      _showEditing();
      break;
    default:
      break;
    }
  }
  MapperGLCanvas::keyPressEvent(event);
}

void OutputGLCanvas::_showEditing()
{
  _idleTimer.start();
  if (_editingIsVisible)
    return;

  _editingIsVisible = true;
  // Use the cursor of the window again, or the cross where the next point of a free shape goes.
  if (_isDrawingHere())
    viewport()->setCursor(Qt::CrossCursor);
  else
    viewport()->unsetCursor();
#ifdef Q_OS_MACOS
  setMacCursorHiddenUntilMouseMoves(false);
#endif
  redraw();
}

void OutputGLCanvas::showFreeShapeDrawing(bool drawing)
{
  if (drawing)
  {
    _editingIsVisible = false;
    _showEditing();
    return;
  }
  if (_editingIsVisible)
    viewport()->unsetCursor();
  _idleTimer.start();
  redraw();
}

void OutputGLCanvas::_hideEditing()
{
  // The user may be holding a vertex or a shape still, or thinking where the next point goes.
  if (QApplication::mouseButtons() != Qt::NoButton || _isDrawingHere())
  {
    _idleTimer.start();
    return;
  }

  // The mouse may be over another window, or a menu.
  const bool isUnderMouse = (QApplication::widgetAt(QCursor::pos()) == viewport());
  if (!isUnderMouse && !_windowIsHovered)
    return;

  _editingIsVisible = false;
  viewport()->setCursor(Qt::BlankCursor);
#ifdef Q_OS_MACOS
  // This hides the cursor everywhere on the screens.
  if (isUnderMouse)
    setMacCursorHiddenUntilMouseMoves(true);
#endif
  // Nothing else may be redrawn: erase what is for editing now.
  redraw();
}

void OutputGLCanvas::_drawClassicTestSignal(QPainter* painter)
{
  const QRect& geo = geometry();
  int width = geo.width();
  int height = geo.height();
  int rectSize = 10;
  QColor darkerGray(191, 191, 191);
  QColor darkGray(Qt::darkGray);

  painter->setPen(Qt::NoPen);

  // Draw checkerboard pattern.
  for (int x = geo.x(); x < width; x += rectSize)
  {
    for (int y = geo.y(); y < height; y += rectSize)
    {
      if (((x + y) % 20) == 0)
      {
        painter->setBrush(darkerGray);
      } else {
        painter->setBrush(darkGray);
      }
      painter->drawRect(x, y, rectSize, rectSize);
    }
  }

  // Create responsive image
  _classicTestCard = QImage(":/test-signal").scaled(height, height, Qt::KeepAspectRatio, Qt::SmoothTransformation);
  int imageX = (width - _classicTestCard.width()) / 2;
  int imageY = (height - _classicTestCard.height()) / 2;

  // Draw the image.
  painter->drawImage(imageX, imageY, _classicTestCard);
}

void OutputGLCanvas::_drawPALTestCard(QPainter* painter)
{
  const QRect& geo = geometry();
  int width = geo.width();
  int height = geo.height();
  int rectSize = 85;
  int marginX = (rectSize - width % rectSize) / 2;
  int marginY = (rectSize - height % rectSize) / 2;
  QColor black(Qt::black);
  QColor white(Qt::white);
  QColor darkGray(Qt::darkGray);

  // Draw checkerboard pattern.
  for (int x = geo.x(); x < width; x += rectSize)
  {
    for (int y = geo.y(); y < height; y += rectSize)
    {
      painter->setPen(Qt::NoPen);
      if (((x + y) % (rectSize * 2)) == 0)
      {
        painter->setBrush(QBrush(white));
      } else {
        painter->setBrush(QBrush(black));
      }

      if ((x > 0 && x <= (width - rectSize)) && (y > 0 && y <= (height - rectSize))) {
        painter->setBrush(QBrush(darkGray));
        painter->setPen(QPen(QBrush(white), 3));
      }

      painter->drawRect(x - marginX, y - marginY, rectSize, rectSize);
    }
  }

  // Create responsive image
  _palTestCard = QImage(":/pal-test-card").scaled(height - (rectSize * 2), height - (rectSize * 2),
                                           Qt::KeepAspectRatio, Qt::SmoothTransformation);
  // Draw image
  int imageX = (width - _palTestCard.width()) / 2;
  int imageY = (height - _palTestCard.height()) / 2;
  int imageHeight = _palTestCard.height();
  painter->drawImage(imageX, imageY, _palTestCard);

  // Draw text for screen resolution
  int fontSize = imageHeight / 18;
  QRect textRect((width / 2) - (fontSize * 3), imageY + (imageHeight / 19), fontSize * 6, fontSize);
  _drawResolutionText(painter, textRect, fontSize);
}

void OutputGLCanvas::_drawNTSCTestCard(QPainter* painter)
{
  const QRect& geo = geometry();
  int width = geo.width();
  int height = geo.height();

  // Create image
  _ntscTestCard = QImage(":/ntsc-test-card").scaled(width, height);

  // Draw backgroung image
  painter->drawImage(geo.x(), geo.y(), _ntscTestCard);
  // Draw logo
  QImage mapmapLogo = QImage(":/mapmap-logo-with-border").scaled(width, height / 15, Qt::KeepAspectRatio, Qt::SmoothTransformation);
  painter->drawImage((width - mapmapLogo.width()) / 2, height / 4, mapmapLogo);


  // Draw text for screen resolution
  int fontSize = height / 21;
  QRect textRect((width / 2) - (fontSize * 3), height / 3, fontSize * 6, fontSize);
  _drawResolutionText(painter, textRect, fontSize);
}

void OutputGLCanvas::_drawResolutionText(QPainter *painter, const QRect &rect, int fontSize)
{
  QSettings settings;

  if (settings.value("showResolution").toBool())
  {
    painter->fillRect(rect, Qt::black);
    QFont font = painter->font();
    font.setPixelSize(fontSize);
    font.setBold(true);
    painter->setFont(font);
    painter->setPen(Qt::white);
    painter->drawText(rect, Qt::AlignCenter,
                      QString::number(geometry().width()) +
                      " x " + QString::number(geometry().height()));
  }
}

void OutputGLCanvas::wheelEvent(QWheelEvent *event)
{
  event->ignore();
}

void OutputGLCanvas::mouseMoveEvent(QMouseEvent *event)
{
  // Click-and-drag translate view.
  if (event->buttons() & Qt::MiddleButton)
  {
    event->ignore();
  }
  else
  {
    MapperGLCanvas::mouseMoveEvent(event);
  }
}

}
