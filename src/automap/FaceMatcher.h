/*
 * FaceMatcher.h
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

#ifndef FACE_MATCHER_H_
#define FACE_MATCHER_H_

#include <QColor>
#include <QPolygonF>
#include <QVector>

namespace mmp {

/**
 * Finds, when an automatic mapping is made again, which face found now is
 * which face of the previous one, so that its layer follows it with its
 * source and its effects; and gives each face its colour.
 *
 * Two faces are the same when they cover mostly the same part of the output:
 * after a projector was knocked, its faces have moved a little.
 */
class FaceMatcher
{
public:
  /// What became of the previous faces.
  struct Match {
    QVector<int> previousOfFound; ///< For each face found, the index of the same previous face, or -1 when it is new.
    QVector<int> lost;            ///< The previous faces that were not found again.
  };

  /// Two faces are the same when they share at least this share of the area they cover together.
  static constexpr qreal MINIMUM_OVERLAP = 0.25;

  /// Matches each of @a found with one of @a previous, the faces that overlap the most first.
  static Match match(const QVector<QPolygonF>& previous, const QVector<QPolygonF>& found,
                     qreal minimumOverlap = MINIMUM_OVERLAP);

  /// Returns the area that @a a and @a b share, divided by the area they cover together, from 0 to 1.
  static qreal overlap(const QPolygonF& a, const QPolygonF& b);

  /// Returns the colour of face @a number: each one far from the previous ones, even with many faces.
  static QColor colorOf(int number);
};

}

#endif /* FACE_MATCHER_H_ */
