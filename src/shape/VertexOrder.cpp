/*
 * VertexOrder.cpp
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

#include "VertexOrder.h"

#include "Mesh.h"

#include <QLineF>

#include <algorithm>
#include <cmath>

namespace mmp {

namespace VertexOrder {

namespace {

/// How far aside a neighbour may be, as a multiple of how far ahead it is.
const qreal MAX_ASIDE = 2;

/// How much a distance aside counts, against the same distance ahead.
const qreal ASIDE_WEIGHT = 2;

/// Points nearer than this, in pixels of the image, are the same point.
const qreal SAME_POINT_DISTANCE = 1e-6;

/// Where going round starts from, behind the vertex, as a multiple of the distance to the
/// farthest vertex: far enough for every vertex of the other side to be ahead.
const qreal FAR_END_FACTOR = 4;

qreal distance(const QPointF& a, const QPointF& b)
{
  return QLineF(a, b).length();
}

}

QVector<int> order(const MShape& shape)
{
  const int count = shape.nVertices();
  QVector<int> indices;
  indices.reserve(count);

  if (shape.getType() == MShape::Mesh)
  {
    // The vertices of a mesh are stored row by row.
    const int columns = static_cast<const Mesh&>(shape).nColumns();
    indices << 0 << columns - 1 << count - 1 << count - columns;
    for (int i = 0; i < count; i++)
    {
      if (!indices.contains(i))
        indices << i;
    }
    return indices;
  }

  for (int i = 0; i < count; i++)
    indices << i;
  // A triangle is stored from its bottom left, counterclockwise.
  if (shape.getType() == MShape::Triangle)
    std::reverse(indices.begin(), indices.end());
  return indices;
}

int next(const MShape& shape, int current, bool forward)
{
  const QVector<int> indices = order(shape);
  if (indices.isEmpty())
    return NONE;
  const int position = indices.indexOf(current);
  if (position < 0)
    return forward ? indices.first() : indices.last();
  const int count = indices.size();
  return indices[(position + (forward ? 1 : count - 1)) % count];
}

int nearestInDirection(const QPointF& from, const QVector<QPointF>& points, const QPointF& direction)
{
  const qreal length = std::hypot(direction.x(), direction.y());
  if (length <= 0)
    return NONE;
  const QPointF ahead = direction / length;

  int best = NONE;
  qreal bestScore = 0;
  for (int i = 0; i < points.size(); i++)
  {
    const QPointF offset = points[i] - from;
    const qreal along = QPointF::dotProduct(offset, ahead);
    const qreal aside = std::fabs(offset.x() * ahead.y() - offset.y() * ahead.x());
    if (distance(from, points[i]) < SAME_POINT_DISTANCE || along <= 0 || aside > MAX_ASIDE * along)
      continue;
    const qreal score = along + ASIDE_WEIGHT * aside;
    if (best == NONE || score < bestScore)
    {
      best = i;
      bestScore = score;
    }
  }
  return best;
}

int neighbour(const MShape& shape, int current, const QPointF& direction)
{
  if (current < 0 || current >= shape.nVertices())
    return NONE;
  const QPointF origin = shape.getVertex(current);
  QVector<QPointF> points;
  points.reserve(shape.nVertices());
  for (int i = 0; i < shape.nVertices(); i++)
    points << shape.getVertex(i);

  const int ahead = nearestInDirection(origin, points, direction);
  if (ahead != NONE)
    return ahead;

  // Going round: from the far end of the other side, the nearest in the direction is the one
  // looked for. The far end is beyond every vertex.
  qreal reach = 0;
  for (const QPointF& point : points)
    reach = std::max(reach, distance(origin, point));
  const qreal length = std::hypot(direction.x(), direction.y());
  if (length <= 0 || reach <= 0)
    return NONE;
  const QPointF farEnd = origin - direction / length * (FAR_END_FACTOR * reach);
  const int round = nearestInDirection(farEnd, points, direction);
  return round == current ? NONE : round;
}

}

}
