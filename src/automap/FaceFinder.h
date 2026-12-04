/*
 * FaceFinder.h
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

#ifndef FACE_FINDER_H_
#define FACE_FINDER_H_

#include "Correspondence.h"
#include "PlaneSegmenter.h"

#include <QPolygonF>
#include <QVector>

namespace mmp {

/**
 * Finds the flat faces of a scene from what a scan read, and those of them
 * that a quadrilateral fits.
 *
 * The faces come from PlaneSegmenter and their corners from
 * ContourSimplifier. A face is a quadrilateral when its four corners cover
 * its outline to less than a tenth of its area, and its corners all turn the
 * same way; the others, the gable of a house or a block half hidden behind
 * another, are kept as outlines, to place by hand.
 *
 * The faces come in the order of reading: from left to right, then from top
 * to bottom when they are side by side.
 */
class FaceFinder
{
public:
  /// A face found.
  struct Face {
    QPolygonF outline;     ///< Its outer outline, in pixels of the output.
    QPolygonF quad;        ///< Its four corners, clockwise from the top left; empty when fitsQuad is false.
    bool fitsQuad = false; ///< True when a quadrilateral fits it.
    qreal area = 0;        ///< The area inside its outline, in square pixels of the output.
  };

  struct Options {
    PlaneSegmenter::Options segmenter;
    qreal maximumAreaDifference = 0.10; ///< How much the area of the quadrilateral may differ from that of the face.
  };

  /// Returns the faces of @a correspondence, in the order of reading.
  static QVector<Face> find(const Correspondence& correspondence, const Options& options);

  /// Returns the faces of @a correspondence, in the order of reading, with the options by default.
  static QVector<Face> find(const Correspondence& correspondence);

  /// Returns how many of @a faces fit a quadrilateral.
  static int quadCount(const QVector<Face>& faces);
};

}

#endif /* FACE_FINDER_H_ */
