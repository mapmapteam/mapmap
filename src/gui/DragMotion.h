/*
 * DragMotion.h
 *
 * (c) 2026 Sofian Audry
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

#ifndef DRAG_MOTION_H_
#define DRAG_MOTION_H_

#include <QPointF>

namespace mmp {

/**
 * How far a vertex or a shape dragged with the mouse has gone since it was
 * pressed. With Ctrl, the moves of the pointer count for a part of themselves;
 * with Shift, the drag goes straight, across or up and down.
 *
 * Each move is added to the previous ones, as for the handle of a shape (see
 * HandleDrag), so that pressing or releasing Ctrl does not make what is
 * dragged jump.
 */
class DragMotion
{
public:
  /// Starts a drag where the pointer was pressed, in pixels of the image.
  explicit DragMotion(const QPointF& pressPoint = QPointF());

  /// Feeds a new position of the pointer; when fine is true, this move counts for
  /// HandleDrag::FINE_FACTOR of itself.
  void moveTo(const QPointF& pointer, bool fine);

  /// Returns the distance gone; when straight is true, only along the axis it went farther on.
  QPointF offset(bool straight) const;

  /// Returns true iff a straight drag goes across, and not up and down.
  bool goesAcross() const;

private:
  QPointF _lastPointer;
  QPointF _offset;
};

}

#endif /* DRAG_MOTION_H_ */
