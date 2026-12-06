/*
 * PathDrawing.h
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

#ifndef PATH_DRAWING_H_
#define PATH_DRAWING_H_

#include <QPointF>
#include <QVector>

namespace mmp {

/**
 * The points of a free shape being drawn, one click at a time, without anything of the
 * editor: where the next point goes, with Shift, and whether a click closes the shape.
 * No point is ever refused: the outline may cross itself.
 */
class PathDrawing
{
public:
  /// With Shift, a new side goes along a multiple of this angle: across, up and down, or at 45°.
  static constexpr qreal ANGLE_STEP_DEGREES = 45;

  /**
   * Returns pointer kept on the nearest line through origin at a multiple of ANGLE_STEP_DEGREES:
   * projected on it, so that it stays as far along as the pointer, beside it.
   */
  static QPointF alongStep(const QPointF& origin, const QPointF& pointer);

  /// The points placed, in order.
  const QVector<QPointF>& points() const { return _points; }

  /// The number of points placed.
  int count() const { return _points.size(); }

  /// The handle that leaves each point, as an offset from it; null for a corner. The handle that
  /// comes into a point is its opposite.
  const QVector<QPointF>& handlesOut() const { return _handlesOut; }

  /// The handle that comes into each point, as an offset from it: the opposite of the one leaving.
  QVector<QPointF> handlesIn() const;

  /// Places a point after the others, where given, as a corner.
  void add(const QPointF& point);

  /**
   * Gives the last point placed a handle leaving it, as an offset from it, and the opposite one
   * coming in: dragging from a point makes it smooth. A null handle makes it a corner again.
   */
  void setLastHandle(const QPointF& handleOut);

  /// Removes the last point placed. Returns false, and changes nothing, without any point.
  bool removeLast();

  /// Returns true when there are enough points to make a free shape.
  bool canFinish() const;

  /**
   * Returns where the next point goes when the pointer is at pointer. With constrained (Shift),
   * the point slides onto the nearest line through the last point at a multiple of
   * ANGLE_STEP_DEGREES; otherwise, and before the first point, it is the pointer itself.
   */
  QPointF nextPoint(const QPointF& pointer, bool constrained) const;

  /**
   * Returns true when a click at point closes the shape: there are enough points to make one,
   * and point is less than radius from the first.
   */
  bool closesAt(const QPointF& point, qreal radius) const;

  /**
   * Returns the angle of the side from the last point to point, in degrees from 0 to 360,
   * counter-clockwise on screen from the right, as drawing software shows it; 0 without a point
   * or when point is on the last one.
   */
  qreal sideAngle(const QPointF& point) const;

private:
  QVector<QPointF> _points;
  QVector<QPointF> _handlesOut;
};

}

#endif /* PATH_DRAWING_H_ */
