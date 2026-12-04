/*
 * FaceMatcher.cpp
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

#include "FaceMatcher.h"

#include "ContourSimplifier.h"

#include <algorithm>
#include <cmath>

namespace mmp {

namespace {

// The hue turns by the golden angle from one face to the next: two faces close in number are never
// close in colour, however many there are.
const qreal GOLDEN_ANGLE_DEGREES = 137.508;
const qreal FULL_TURN_DEGREES = 360;
const qreal FACE_SATURATION = 0.7;
const qreal FACE_LIGHTNESS = 0.55;

/// A pair of faces that overlap, to be matched from the one that overlaps the most.
struct Pair {
  qreal overlap;
  int previous;
  int found;
};

qreal area(const QPolygonF& polygon)
{
  return std::fabs(ContourSimplifier::signedArea(polygon));
}

}

qreal FaceMatcher::overlap(const QPolygonF& a, const QPolygonF& b)
{
  if (!a.boundingRect().intersects(b.boundingRect()))
    return 0;
  const qreal shared = area(a.intersected(b));
  const qreal together = area(a) + area(b) - shared;
  return together > 0 ? shared / together : 0;
}

FaceMatcher::Match FaceMatcher::match(const QVector<QPolygonF>& previous, const QVector<QPolygonF>& found,
                                      qreal minimumOverlap)
{
  QVector<Pair> pairs;
  for (int p = 0; p < previous.size(); p++)
  {
    for (int f = 0; f < found.size(); f++)
    {
      const qreal shared = overlap(previous.at(p), found.at(f));
      if (shared >= minimumOverlap)
        pairs.append({ shared, p, f });
    }
  }
  std::stable_sort(pairs.begin(), pairs.end(), [](const Pair& a, const Pair& b) { return a.overlap > b.overlap; });

  Match result;
  result.previousOfFound.fill(-1, found.size());
  QVector<bool> taken(previous.size(), false);
  for (const Pair& pair : pairs)
  {
    if (taken.at(pair.previous) || result.previousOfFound.at(pair.found) >= 0)
      continue;
    taken[pair.previous] = true;
    result.previousOfFound[pair.found] = pair.previous;
  }
  for (int p = 0; p < previous.size(); p++)
    if (!taken.at(p))
      result.lost.append(p);
  return result;
}

QColor FaceMatcher::colorOf(int number)
{
  const qreal hue = std::fmod(number * GOLDEN_ANGLE_DEGREES, FULL_TURN_DEGREES) / FULL_TURN_DEGREES;
  return QColor::fromHslF(float(hue), float(FACE_SATURATION), float(FACE_LIGHTNESS));
}

}
