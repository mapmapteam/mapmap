/*
 * PathDrawing.cpp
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

#include "PathDrawing.h"

#include <QLineF>
#include <QtMath>

#include <cmath>

#include "Path.h"

namespace mmp {

namespace {
/// A full turn, in degrees.
const qreal FULL_TURN_DEGREES = 360;
}

QVector<QPointF> PathDrawing::handlesIn() const
{
  QVector<QPointF> handles;
  handles.reserve(_handlesOut.size());
  for (const QPointF& handle : _handlesOut)
    handles << -handle;
  return handles;
}

void PathDrawing::add(const QPointF& point)
{
  _points.append(point);
  _handlesOut.append(QPointF());
}

void PathDrawing::setLastHandle(const QPointF& handleOut)
{
  if (!_handlesOut.isEmpty())
    _handlesOut.last() = handleOut;
}

bool PathDrawing::removeLast()
{
  if (_points.isEmpty())
    return false;
  _points.removeLast();
  _handlesOut.removeLast();
  return true;
}

bool PathDrawing::canFinish() const
{
  return count() >= Path::MIN_VERTICES;
}

QPointF PathDrawing::nextPoint(const QPointF& pointer, bool constrained) const
{
  if (!constrained || _points.isEmpty())
    return pointer;
  return alongStep(_points.last(), pointer);
}

QPointF PathDrawing::alongStep(const QPointF& origin, const QPointF& pointer)
{
  const QPointF side = pointer - origin;
  if (side.isNull())
    return pointer;

  // The nearest allowed direction, then the pointer projected on it.
  const qreal step = qDegreesToRadians(ANGLE_STEP_DEGREES);
  const qreal angle = std::round(std::atan2(side.y(), side.x()) / step) * step;
  const QPointF direction(std::cos(angle), std::sin(angle));
  return origin + QPointF::dotProduct(side, direction) * direction;
}

bool PathDrawing::closesAt(const QPointF& point, qreal radius) const
{
  return canFinish() && QLineF(_points.first(), point).length() < radius;
}

qreal PathDrawing::sideAngle(const QPointF& point) const
{
  if (_points.isEmpty() || point == _points.last())
    return 0;
  // The y of the screen goes down: up is a positive angle.
  const QPointF side = point - _points.last();
  qreal angle = qRadiansToDegrees(std::atan2(-side.y(), side.x()));
  if (angle < 0)
    angle += FULL_TURN_DEGREES;
  // Rounding may give a full turn for a side just below the right.
  return (angle >= FULL_TURN_DEGREES) ? 0 : angle;
}

}
