/*
 * FreeShapeTool.cpp
 *
 * (c) 2026 MapMap contributors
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

#include "FreeShapeTool.h"

#include <QAbstractSpinBox>
#include <QApplication>
#include <QKeyEvent>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QTextEdit>

#include "Commands.h"
#include "MainWindow.h"
#include "Path.h"
#include "ShapeGeometry.h"

namespace mmp {

FreeShapeTool::FreeShapeTool(MainWindow* window)
  : QObject(window),
    _window(window),
    _active(false),
    _sourceId(NULL_UID),
    _layerId(NULL_UID),
    _lastTimestamp(0),
    _lastKey(0)
{
  qApp->installEventFilter(this);
}

bool FreeShapeTool::start()
{
  if (_active)
    return true;
  if (_window->getCurrentSourceId() == NULL_UID)
    return false;
  _sourceId = _window->getCurrentSourceId();
  _drawing = PathDrawing();
  _layerId = NULL_UID;
  _active = true;
  emit activeChanged(true);
  return true;
}

void FreeShapeTool::addPoint(const QPointF& point)
{
  if (!_active)
    return;
  _drawing.add(point);
  _updateLayer();
  emit pointsChanged();
}

void FreeShapeTool::setLastHandle(const QPointF& handleOut)
{
  if (!_active || _drawing.count() == 0)
    return;
  _drawing.setLastHandle(handleOut);
  _updateLayer();
  emit pointsChanged();
}

void FreeShapeTool::removeLastPoint()
{
  if (!_active || !_drawing.removeLast())
    return;
  _updateLayer();
  emit pointsChanged();
}

void FreeShapeTool::finish()
{
  if (!_active)
    return;
  _active = false;

  // The layer is already shown: the undo history only learns that it was added.
  if (_layerId != NULL_UID && !_window->getMappingManager().getLayerById(_layerId).isNull())
    _window->getUndoStack()->push(new AddLayerCommand(_window, _layerId, true));

  _drawing = PathDrawing();
  _layerId = NULL_UID;
  _sourceId = NULL_UID;
  emit activeChanged(false);
}

void FreeShapeTool::_updateLayer()
{
  MappingManager& manager = _window->getMappingManager();
  Layer::ptr layer = (_layerId == NULL_UID) ? Layer::ptr() : manager.getLayerById(_layerId);

  // The source or the layer may have gone meanwhile, by Undo for instance.
  Source::ptr source = manager.getSourceById(_sourceId);
  QSharedPointer<Texture> texture = qSharedPointerDynamicCast<Texture>(source);
  if (texture.isNull())
  {
    finish();
    return;
  }

  if (!_drawing.canFinish())
  {
    if (!layer.isNull())
      _window->deleteLayer(_layerId);
    _layerId = NULL_UID;
    return;
  }

  // The outline in the source: the same drawing, the largest that fits in the image.
  const PathData output { _drawing.points(), _drawing.handlesIn(), _drawing.handlesOut() };
  const PathData input = Path::fitInRect(output, texture->getRect());

  if (layer.isNull())
  {
    Path* outputPath = new Path();
    outputPath->setPathData(output);
    Path* inputPath = new Path();
    inputPath->setPathData(input);
    Layer::ptr newLayer(new TextureLayer(source, MShape::ptr(outputPath), MShape::ptr(inputPath)));
    _layerId = manager.addLayer(newLayer);
    _window->addLayerItem(_layerId);
    _window->showNewLayerMedia(_layerId);
    return;
  }

  // The output first: the outline in the source then follows, and is set as wanted after.
  Path* outputPath = qobject_cast<Path*>(layer->getShape().data());
  Path* inputPath = qobject_cast<Path*>(layer->getInputShape().data());
  if (!outputPath || !inputPath)
    return;
  outputPath->setPathData(output);
  outputPath->build();
  inputPath->setPathData(input);
  inputPath->build();
  _window->updateCanvases();
}

bool FreeShapeTool::_isForAnotherWidget()
{
  if (QApplication::activeModalWidget() || QApplication::activePopupWidget())
    return true;
  QWidget* focus = QApplication::focusWidget();
  return focus && (qobject_cast<QLineEdit*>(focus) || qobject_cast<QTextEdit*>(focus)
                   || qobject_cast<QPlainTextEdit*>(focus) || qobject_cast<QAbstractSpinBox*>(focus));
}

bool FreeShapeTool::_isHandledAlready(const QKeyEvent* event)
{
  // A press without a time cannot be told from another one: it is never taken for a repeat.
  if (event->timestamp() == 0)
    return false;
  if (event->timestamp() == _lastTimestamp && event->key() == _lastKey)
    return true;
  _lastTimestamp = event->timestamp();
  _lastKey = event->key();
  return false;
}

bool FreeShapeTool::eventFilter(QObject* watched, QEvent* event)
{
  if (!_active || (event->type() != QEvent::KeyPress && event->type() != QEvent::ShortcutOverride))
    return QObject::eventFilter(watched, event);

  QKeyEvent* keyEvent = static_cast<QKeyEvent*>(event);
  const int key = keyEvent->key();
  const bool taken = (key == Qt::Key_Escape || key == Qt::Key_Return || key == Qt::Key_Enter
                      || key == Qt::Key_Backspace) && keyEvent->modifiers() == Qt::NoModifier;
  if (!taken || _isForAnotherWidget())
    return QObject::eventFilter(watched, event);

  // Taken before the shortcuts: Escape ends the drawing, not the full screen.
  event->accept();
  if (event->type() == QEvent::ShortcutOverride)
    return true;

  // Act on the first passage of the press, wherever it is: the window gets it before the
  // widget with the focus, and taking it there stops it. A press the system sends again,
  // another way, has the same time.
  if (_isHandledAlready(keyEvent))
    return true;
  if (key == Qt::Key_Backspace)
    removeLastPoint();
  else if (!keyEvent->isAutoRepeat())
    finish();
  return true;
}

}
