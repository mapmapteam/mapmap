/*
 * FaceFinder.cpp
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

#include "FaceFinder.h"

#include "ContourSimplifier.h"

#include <QtMath>

#include <algorithm>
#include <cmath>

namespace mmp {

namespace {

// Two faces whose middles are closer than this share of the width of the output are side by side:
// the higher one comes first.
const qreal COLUMN_SHARE = 0.02;

QPolygonF clamped(const QPolygonF& polygon, const QSizeF& size)
{
  QPolygonF result;
  for (const QPointF& p : polygon)
    result.append(QPointF(qBound(0.0, p.x(), size.width()), qBound(0.0, p.y(), size.height())));
  return result;
}

}

QVector<FaceFinder::Face> FaceFinder::find(const Correspondence& correspondence, const Options& options)
{
  QVector<Face> faces;
  const QSizeF outputSize(correspondence.outputSize());
  const QVector<PlaneRegion> regions = PlaneSegmenter::segment(correspondence, options.segmenter);
  for (const PlaneRegion& region : regions)
  {
    Face face;
    face.outline = clamped(ContourSimplifier::outline(region), outputSize);
    face.area = std::fabs(ContourSimplifier::signedArea(face.outline));
    if (face.area <= 0)
      continue;
    const QPolygonF quad = clamped(ContourSimplifier::quad(face.outline), outputSize);
    if (ContourSimplifier::isConvex(quad))
    {
      const qreal quadArea = std::fabs(ContourSimplifier::signedArea(quad));
      if (std::fabs(quadArea - face.area) < options.maximumAreaDifference * face.area)
      {
        face.quad = quad;
        face.fitsQuad = true;
      }
    }
    faces.append(face);
  }

  // From left to right, then from top to bottom.
  const qreal column = qMax(1.0, COLUMN_SHARE * outputSize.width());
  std::stable_sort(faces.begin(), faces.end(), [column](const Face& a, const Face& b) {
    const QPointF ma = a.outline.boundingRect().center();
    const QPointF mb = b.outline.boundingRect().center();
    const int ca = qFloor(ma.x() / column);
    const int cb = qFloor(mb.x() / column);
    if (ca != cb)
      return ca < cb;
    return ma.y() < mb.y();
  });
  return faces;
}

QVector<FaceFinder::Face> FaceFinder::find(const Correspondence& correspondence)
{
  return find(correspondence, Options());
}

int FaceFinder::quadCount(const QVector<Face>& faces)
{
  int count = 0;
  for (const Face& face : faces)
    if (face.fitsQuad)
      count++;
  return count;
}

}
