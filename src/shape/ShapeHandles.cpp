/*
 * ShapeHandles.cpp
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

#include "ShapeHandles.h"

#include <QLineF>
#include <QPainterPath>
#include <QPolygonF>
#include <QtMath>

#include <algorithm>
#include <cmath>

#include "Mesh.h"
#include "Path.h"
#include "ShapeGeometry.h"

namespace mmp {

namespace {

/// The handle points to the right when the shape gives no direction...
const QPointF FALLBACK_OUTWARD(1, 0);
/// ...and the image is then taken as upright: its side goes down.
const QPointF FALLBACK_ALONG(0, 1);

/// The direction of a curved side at its middle: from a little before it to a little after.
const qreal TANGENT_STEP = 1e-3;
/// Under this length, that direction is lost: the chord gives it instead.
const qreal MIN_TANGENT_LENGTH = 1e-9;
/// How far from a side a point is taken to tell which side of it the shape fills, as a part
/// of the size of the shape.
const qreal FILL_PROBE_RATIO = 1e-3;

/// Returns v scaled to a length of 1, or fallback when v has no length.
QPointF _normalized(const QPointF& v, const QPointF& fallback)
{
  const qreal length = QLineF(QPointF(), v).length();
  return (length > 0) ? v / length : fallback;
}

/**
 * Returns the point halfway along a polyline, with the direction
 * perpendicular to the segment that holds it, on the side away from center.
 */
HandleAnchor _polylineMiddle(const QPolygonF& polyline, const QPointF& center, const QPointF& fallback)
{
  HandleAnchor anchor { polyline.isEmpty() ? center : polyline.first(), fallback, FALLBACK_ALONG };
  if (polyline.size() < 2)
    return anchor;

  qreal totalLength = 0;
  for (int i = 1; i < polyline.size(); i++)
    totalLength += QLineF(polyline.at(i - 1), polyline.at(i)).length();

  // Walk the polyline until half of its length.
  qreal remaining = totalLength / 2;
  QLineF segment(polyline.at(0), polyline.at(1));
  for (int i = 1; i < polyline.size(); i++)
  {
    segment = QLineF(polyline.at(i - 1), polyline.at(i));
    if (remaining <= segment.length() || i == polyline.size() - 1)
      break;
    remaining -= segment.length();
  }
  anchor.point = (segment.length() > 0) ? segment.pointAt(remaining / segment.length()) : segment.p1();

  // Perpendicular to the segment, turned away from the center.
  QPointF normal(segment.dy(), -segment.dx());
  if (QPointF::dotProduct(normal, anchor.point - center) < 0)
    normal = -normal;
  if (normal.isNull())
    normal = anchor.point - center;
  anchor.outward = _normalized(normal, fallback);
  anchor.along = _normalized(segment.p2() - segment.p1(), FALLBACK_ALONG);
  return anchor;
}

}

HandleAnchor handleAnchor(const MShape& shape)
{
  const QPointF center = shape.getCenter();

  // The right side of the image, from its top to its bottom.
  QPolygonF polyline;
  switch (shape.getType())
  {
  case MShape::Quad:
    if (shape.nVertices() >= 3)
      polyline << shape.getVertex(1) << shape.getVertex(2);
    break;

  case MShape::Triangle:
    if (shape.nVertices() >= 3)
      polyline << shape.getVertex(2) << shape.getVertex(1);
    break;

  case MShape::Mesh:
  {
    const Mesh& mesh = static_cast<const Mesh&>(shape);
    for (int row = 0; row < mesh.nRows(); row++)
      polyline << mesh.getVertex2d(mesh.nColumns() - 1, row);
    break;
  }

  case MShape::Ellipse:
    if (shape.nVertices() >= 4)
    {
      const QPointF point = shape.getVertex(2);
      const QPointF bottom = shape.getVertex(3);
      return HandleAnchor { point, _normalized(point - center, FALLBACK_OUTWARD),
                            _normalized(bottom - center, FALLBACK_ALONG) };
    }
    break;

  case MShape::Path:
  {
    const Path& path = static_cast<const Path&>(shape);
    if (path.nVertices() <= PATH_HANDLE_SIDE)
      break;
    // On the curve itself, across it: the handle stays attached to the outline. Always the
    // same side: chosen by where it is on screen, it would change while the shape turns.
    const ShapeGeometry::PathSide curve = ShapeGeometry::pathSide(path.getVertices(), path.handlesIn(), path.handlesOut(),
                                                                  PATH_HANDLE_SIDE);
    const QPointF point = curve.at(0.5);
    QPointF tangent = curve.at(0.5 + TANGENT_STEP) - curve.at(0.5 - TANGENT_STEP);
    if (QLineF(QPointF(), tangent).length() < MIN_TANGENT_LENGTH)
      tangent = curve.end - curve.start;
    QPointF normal = _normalized(QPointF(tangent.y(), -tangent.x()), QPointF());
    if (normal.isNull())
      normal = _normalized(point - center, FALLBACK_OUTWARD);

    // Out of what the shape fills: a side in a hollow of the shape faces its middle. When both
    // sides of the outline are filled, or neither, away from the middle.
    const QPainterPath outline = path.toPainterPath();
    const QRectF bounds = outline.boundingRect();
    const qreal probe = FILL_PROBE_RATIO * std::max(bounds.width(), bounds.height());
    const bool filledAhead = outline.contains(point + probe * normal);
    const bool filledBehind = outline.contains(point - probe * normal);
    if (filledAhead != filledBehind ? filledAhead : QPointF::dotProduct(normal, point - center) < 0)
      normal = -normal;
    HandleAnchor anchor { point, normal, FALLBACK_ALONG };
    // The order of the vertices of a free shape says nothing of its image: the handle never
    // shows it in mirror.
    anchor.along = QPointF(-anchor.outward.y(), anchor.outward.x());
    return anchor;
  }
  }

  return _polylineMiddle(polyline, center, FALLBACK_OUTWARD);
}

bool HandleAnchor::isMirrored() const
{
  // The bottom of the image, when it is not seen in mirror: outward after a
  // quarter turn clockwise.
  const QPointF down(-outward.y(), outward.x());
  return QPointF::dotProduct(down, along) < 0;
}

QPointF handlePosition(const MShape& shape, qreal distance)
{
  const HandleAnchor anchor = handleAnchor(shape);
  return anchor.point + distance * anchor.outward;
}

HandleMode nextHandleMode(HandleMode mode)
{
  switch (mode)
  {
  case HandleMode::Free:   return HandleMode::Rotate;
  case HandleMode::Rotate: return HandleMode::Scale;
  case HandleMode::Scale:  return HandleMode::Free;
  }
  return HandleMode::Free;
}

HandleDrag::HandleDrag(const QPointF& center, const QPointF& pressPoint, HandleMode mode)
  : _center(center),
    _lastPoint(pressPoint),
    _rotation(0),
    _scale(1),
    _mode(mode),
    _stepped(false)
{}

void HandleDrag::setMode(HandleMode mode)
{
  // Freeze what the new mode no longer changes at the value shown.
  if (mode == HandleMode::Scale)
    _rotation = rotation();
  if (mode == HandleMode::Rotate)
    _scale = scale();
  _mode = mode;
}

void HandleDrag::setStepped(bool stepped)
{
  _stepped = stepped;
}

void HandleDrag::moveTo(const QPointF& point, bool fine)
{
  const QPointF previous = _lastPoint - _center;
  const QPointF current = point - _center;
  // Directions and ratios are undefined at the center: ignore such points.
  if (previous.isNull() || current.isNull())
    return;

  const qreal part = fine ? FINE_FACTOR : 1;
  if (_mode != HandleMode::Scale)
  {
    // Signed angle from previous to current; positive is clockwise on screen (y points down).
    const qreal cross = previous.x() * current.y() - previous.y() * current.x();
    const qreal dot = QPointF::dotProduct(previous, current);
    _rotation += part * qRadiansToDegrees(std::atan2(cross, dot));
  }
  if (_mode != HandleMode::Rotate)
  {
    const qreal ratio = QLineF(QPointF(), current).length() / QLineF(QPointF(), previous).length();
    _scale *= std::pow(ratio, part);
  }
  _lastPoint = point;
}

qreal HandleDrag::rotation() const
{
  const bool rounded = _stepped && _mode != HandleMode::Scale;
  return rounded ? qRound(_rotation / ROTATION_STEP_DEGREES) * ROTATION_STEP_DEGREES : _rotation;
}

qreal HandleDrag::scale() const
{
  const bool rounded = _stepped && _mode != HandleMode::Rotate;
  const qreal scale = rounded ? 1 + qRound((_scale - 1) / SCALE_STEP) * SCALE_STEP : _scale;
  return std::max(scale, MIN_SCALE);
}

QTransform HandleDrag::transform() const
{
  QTransform transform;
  transform.translate(_center.x(), _center.y());
  transform.rotate(rotation());
  transform.scale(scale(), scale());
  transform.translate(-_center.x(), -_center.y());
  return transform;
}

}
