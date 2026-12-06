/*
 * Path.cpp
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

#include "Path.h"

#include <QJsonArray>
#include <QtDebug>

#include "ShapeGeometry.h"

namespace mmp {

namespace {
/// The numbers that give the handles of a vertex in a project: in x, in y, out x, out y.
const int HANDLE_NUMBERS = 4;
}

bool Path::includesPoint(const QPointF& p)
{
  return toPolygon().containsPoint(p, Qt::WindingFill);
}

void Path::setVertex(int i, const QPointF& v)
{
  MShape::setVertex(i, v);
}

bool Path::insertVertex(int index, const QPointF& vertex, const QPointF& handleIn, const QPointF& handleOut)
{
  if (index < 0 || index > nVertices())
    return false;
  _fitHandles();
  _handlesIn.insert(index, handleIn);
  _handlesOut.insert(index, handleOut);
  vertices.insert(index, vertex);
  build();
  _verticesChanged();
  return true;
}

bool Path::removeVertex(int index)
{
  if (index < 0 || index >= nVertices() || nVertices() <= MIN_VERTICES)
    return false;
  _fitHandles();
  _handlesIn.remove(index);
  _handlesOut.remove(index);
  vertices.remove(index);
  build();
  _verticesChanged();
  return true;
}

PathData Path::fitInRect(const PathData& data, const QRectF& frame)
{
  const QPolygonF outline = ShapeGeometry::flattenPath(data.vertices, data.handlesIn, data.handlesOut);
  const QTransform fit = ShapeGeometry::fitAffine(outline, ShapeGeometry::fitOutlineInRect(outline, frame));
  const QTransform scale(fit.m11(), fit.m12(), fit.m21(), fit.m22(), 0, 0);
  PathData fitted;
  for (int i = 0; i < data.vertices.size(); i++)
  {
    fitted.vertices << fit.map(data.vertices.at(i));
    fitted.handlesIn << scale.map(data.handlesIn.value(i));
    fitted.handlesOut << scale.map(data.handlesOut.value(i));
  }
  return fitted;
}

QPolygonF Path::toPolygon() const
{
  return ShapeGeometry::flattenPath(vertices, _handlesIn, _handlesOut);
}

QPainterPath Path::toPainterPath() const
{
  QPainterPath path;
  path.setFillRule(Qt::WindingFill);
  if (vertices.isEmpty())
    return path;
  path.moveTo(vertices.first());
  for (int i = 0; i < nVertices(); i++)
  {
    const ShapeGeometry::PathSide side = ShapeGeometry::pathSide(vertices, _handlesIn, _handlesOut, i);
    if (side.isStraight())
      path.lineTo(side.end);
    else
      path.cubicTo(side.control1, side.control2, side.end);
  }
  path.closeSubpath();
  return path;
}

QRectF Path::getBoundingRect() const
{
  return toPolygon().boundingRect();
}

void Path::applyTransform(const QTransform& transform)
{
  // A handle is an offset: it turns, scales and flips, but does not move.
  const QTransform linear(transform.m11(), transform.m12(), transform.m21(), transform.m22(), 0, 0);
  for (QPointF& handle : _handlesIn)
    handle = linear.map(handle);
  for (QPointF& handle : _handlesOut)
    handle = linear.map(handle);
  MShape::applyTransform(transform);
}

void Path::copyFrom(const MShape& shape)
{
  const Path* path = qobject_cast<const Path*>(&shape);
  if (path)
    setPath(path->getVertices(), path->handlesIn(), path->handlesOut());
  else
    setVertices(shape.getVertices());
}

void Path::setVertices(const QVector<QPointF>& vertices_)
{
  if (vertices_.size() != nVertices())
  {
    _handlesIn.clear();
    _handlesOut.clear();
  }
  MShape::setVertices(vertices_);
}

void Path::setPath(const QVector<QPointF>& vertices_, const QVector<QPointF>& handlesIn,
                   const QVector<QPointF>& handlesOut)
{
  // The handles first: the vertices notify the change, and the outline must be whole by then.
  _handlesIn = handlesIn;
  _handlesOut = handlesOut;
  _handlesIn.resize(vertices_.size());
  _handlesOut.resize(vertices_.size());
  MShape::setVertices(vertices_);
  emit handlesChanged();
}

void Path::setHandles(int i, const QPointF& in, const QPointF& out)
{
  if (i < 0 || i >= nVertices())
    return;
  _fitHandles();
  if (_handlesIn.at(i) == in && _handlesOut.at(i) == out)
    return;
  _handlesIn[i] = in;
  _handlesOut[i] = out;
  emit handlesChanged();
}

bool Path::hasCurves() const
{
  for (int i = 0; i < nVertices(); i++)
    if (isSmooth(i))
      return true;
  return false;
}

void Path::read(const QJsonObject& obj)
{
  MShape::read(obj);
  if (!obj.contains("handles"))
    return;

  // Without a list of the right length, every vertex is a corner.
  const QJsonArray handles = obj["handles"].toArray();
  if (handles.size() != nVertices())
  {
    qWarning() << "Free shape: the list of handles does not match the vertices; every vertex is a corner.";
    return;
  }
  QVector<QPointF> in, out;
  for (const QJsonValue& value : handles)
  {
    const QJsonArray numbers = value.toArray();
    if (numbers.size() < HANDLE_NUMBERS)
    {
      qWarning() << "Free shape: skipping malformed handles (expected [in x, in y, out x, out y]).";
      in << QPointF();
      out << QPointF();
      continue;
    }
    in << QPointF(numbers.at(0).toDouble(), numbers.at(1).toDouble());
    out << QPointF(numbers.at(2).toDouble(), numbers.at(3).toDouble());
  }
  setPath(getVertices(), in, out);
}

void Path::write(QJsonObject& obj)
{
  MShape::write(obj);
  // A shape with straight sides only is written as before curves existed.
  if (!hasCurves())
    return;
  QJsonArray handles;
  for (int i = 0; i < nVertices(); i++)
    handles.append(QJsonArray { handleIn(i).x(), handleIn(i).y(), handleOut(i).x(), handleOut(i).y() });
  obj["handles"] = handles;
}

void Path::_fitHandles()
{
  _handlesIn.resize(nVertices());
  _handlesOut.resize(nVertices());
}

bool Path::_isVertexShownInPanel(int index) const
{
  Q_UNUSED(index);
  return nVertices() <= MAX_VERTICES_IN_PANEL;
}

}
