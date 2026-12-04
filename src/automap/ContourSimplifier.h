/*
 * ContourSimplifier.h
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

#ifndef CONTOUR_SIMPLIFIER_H_
#define CONTOUR_SIMPLIFIER_H_

#include "PlaneSegmenter.h"

#include <QPolygonF>

namespace mmp {

/**
 * Turns a face found by PlaneSegmenter into a quadrilateral, when it is one.
 *
 * Its outer outline is followed along the edges of its cells, then reduced to
 * four corners by the method of Douglas and Peucker: the two points farthest
 * apart, then each time the point farthest from the outline kept so far. Each
 * corner is then put where the straight lines fitted on its two sides cross,
 * which is closer to the true corner than any point of the outline.
 *
 * Every polygon is in pixels of the output; a quadrilateral goes clockwise on
 * the screen, from its corner nearest to the top left.
 */
class ContourSimplifier
{
public:
  /// Returns the outer outline of @a region, along the edges of its cells: its holes are ignored.
  static QPolygonF outline(const PlaneRegion& region);

  /**
   * Returns the four corners that best follow @a outline, or an empty polygon
   * when it has fewer than four points.
   */
  static QPolygonF quad(const QPolygonF& outline);

  /// Returns true when @a quad has four corners and turns the same way at each of them.
  static bool isConvex(const QPolygonF& quad);

  /// Returns the area of @a polygon, positive when it goes clockwise on the screen.
  static qreal signedArea(const QPolygonF& polygon);

  /// Returns @a quad with each of its sides moved inwards by @a distance pixels.
  static QPolygonF inset(const QPolygonF& quad, qreal distance);
};

}

#endif /* CONTOUR_SIMPLIFIER_H_ */
