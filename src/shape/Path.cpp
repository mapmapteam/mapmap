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

namespace mmp {

bool Path::includesPoint(const QPointF& p)
{
  return toPolygon().containsPoint(p, Qt::WindingFill);
}

void Path::setVertex(int i, const QPointF& v)
{
  MShape::setVertex(i, v);
}

bool Path::insertVertex(int index, const QPointF& vertex)
{
  if (index < 0 || index > nVertices())
    return false;
  vertices.insert(index, vertex);
  build();
  _verticesChanged();
  return true;
}

bool Path::removeVertex(int index)
{
  if (index < 0 || index >= nVertices() || nVertices() <= MIN_VERTICES)
    return false;
  vertices.remove(index);
  build();
  _verticesChanged();
  return true;
}

bool Path::_isVertexShownInPanel(int index) const
{
  Q_UNUSED(index);
  return nVertices() <= MAX_VERTICES_IN_PANEL;
}

}
