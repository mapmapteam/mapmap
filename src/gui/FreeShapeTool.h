/*
 * FreeShapeTool.h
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

#ifndef FREE_SHAPE_TOOL_H_
#define FREE_SHAPE_TOOL_H_

#include <QObject>
#include <QPointF>

#include "MM.h"
#include "UidAllocator.h"
#include "PathDrawing.h"

class QKeyEvent;

namespace mmp {

class MainWindow;

/**
 * Draws a free shape in the output editor, one click per point, on the current source.
 *
 * From the third point, the shape is a real layer, filled with its source in the editor and in
 * the output, and every new point completes it; its outline in the source is the same drawing,
 * the largest that fits in the image, in its middle. Finishing puts the whole shape in the undo
 * history as one step; with fewer than three points, nothing is made.
 *
 * While drawing, Return, Enter and Escape finish and Backspace removes the last point: they are
 * taken before the shortcuts, so that Escape does not bring the output back from full screen.
 */
class FreeShapeTool : public QObject
{
  Q_OBJECT
public:
  explicit FreeShapeTool(MainWindow* window);

  /// Returns true while a shape is being drawn.
  bool isActive() const { return _active; }

  /// The points placed so far.
  const PathDrawing& drawing() const { return _drawing; }

  /// The layer of the shape being drawn, or NULL_UID under three points.
  uid layerId() const { return _layerId; }

  /// Starts drawing on the current source. Returns false, and does nothing, without one.
  bool start();

  /// Places a point, in the coordinates of the output.
  void addPoint(const QPointF& point);

  /**
   * Gives the last point placed a handle leaving it, as an offset from it, and the opposite one
   * coming in: it becomes smooth, and its two sides curve.
   */
  void setLastHandle(const QPointF& handleOut);

  /// Removes the last point placed; under three points, the layer goes too.
  void removeLastPoint();

  /// Ends the drawing and keeps the shape, if it has three points or more.
  void finish();

signals:
  /// Drawing started or ended.
  void activeChanged(bool active);

  /// A point was placed or removed.
  void pointsChanged();

protected:
  bool eventFilter(QObject* watched, QEvent* event) override;

private:
  /// Makes the layer match the points: made at three, changed above, removed below.
  void _updateLayer();

  /// Returns true when the key event belongs to a field being typed in, or to a dialog.
  static bool _isForAnotherWidget();

  /// Returns true when this press was handled already, on an earlier passage.
  bool _isHandledAlready(const QKeyEvent* event);

  MainWindow* _window;
  PathDrawing _drawing;
  bool _active;
  uid _sourceId;
  uid _layerId;
  // The last key press handled, to act on it once.
  ulong _lastTimestamp;
  int _lastKey;
};

}

#endif /* FREE_SHAPE_TOOL_H_ */
