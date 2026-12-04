/*
 * PlaneSegmenter.h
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

#ifndef PLANE_SEGMENTER_H_
#define PLANE_SEGMENTER_H_

#include "Correspondence.h"

#include <QPointF>
#include <QSize>
#include <QVector>

namespace mmp {

/**
 * A perspective transform: the rule that takes the points of the camera that
 * see a flat face to the points of the output that light it.
 */
class Homography
{
public:
  /// The identity.
  Homography();

  /// Maps @a point; returns false when it goes to infinity.
  bool map(const QPointF& point, QPointF* mapped) const;

  /**
   * Returns the transform that takes each of @a from to the point of @a to at
   * the same index, in the sense of least squares when there are more than
   * four points. Returns false when the points do not define one (fewer than
   * four, or three of them on a line).
   */
  static bool fit(const QVector<QPointF>& from, const QVector<QPointF>& to, Homography* result);

  /// Its nine terms, row by row; the last one is 1.
  double m[9];
};

/**
 * A flat face found on the output: the cells of a grid laid over the output
 * that belong to it.
 */
struct PlaneRegion {
  int cellSize = 1;      ///< The side of a cell, in pixels of the output.
  QSize gridSize;        ///< How many cells across and down.
  QVector<bool> cells;   ///< One per cell, row by row: true when the cell belongs to the face.
  int cellCount = 0;     ///< How many cells belong to it.

  /// Returns true when cell (x, y) belongs to the face; false outside the grid.
  bool contains(int x, int y) const
  {
    return x >= 0 && y >= 0 && x < gridSize.width() && y < gridSize.height() && cells.at(y * gridSize.width() + x);
  }

  /// Returns its area, in square pixels of the output.
  qreal area() const { return qreal(cellCount) * cellSize * cellSize; }
};

/**
 * Finds the flat faces of a scene from what a scan read (a Correspondence).
 *
 * Each point of a flat face goes from the camera to the output by the same
 * perspective transform. The segmenter draws four nearby points at random,
 * computes the transform they define, and counts the points that follow it to
 * a pixel and a half; after a few hundred draws it keeps the best transform,
 * fits it again on all of its points, and keeps the largest piece of the
 * output that follows it in one block. That piece is a face: it is taken out,
 * and the search starts again, until only pieces smaller than a share of the
 * output are left.
 *
 * The draws come from a generator with a fixed seed: the same scan always
 * gives the same faces.
 */
class PlaneSegmenter
{
public:
  struct Options {
    qreal tolerance = 1.5;           ///< How far from the transform a point may be, in pixels of the output.
    qreal minimumAreaShare = 0.005;  ///< The smallest face, as a share of the area of the output.
    int draws = 400;                 ///< How many transforms are tried for each face.
    quint32 seed = 1;                ///< The seed of the draws.
    qreal fitMargin = 2;             ///< The band left out along the edges of a face when fitting its transform, in pixels.
    int maximumFaces = 64;           ///< The search stops after this many faces.
  };

  /// Returns the faces of @a correspondence, the largest first.
  static QVector<PlaneRegion> segment(const Correspondence& correspondence, const Options& options);

  /// Returns the side of the cells used for @a correspondence: about one point of the camera per cell.
  static int cellSizeFor(const Correspondence& correspondence);
};

}

#endif /* PLANE_SEGMENTER_H_ */
