/*
 * Path.h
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

#ifndef PATH_H_
#define PATH_H_

#include "Polygon.h"
#include "ProjectTypes.h"

namespace mmp {

/**
 * A free shape: a closed outline of any number of vertices, three or more, with straight
 * sides. It is always filled, and its sides may cross: everything the outline surrounds is
 * filled, by the non-zero winding rule (Qt::WindingFill), as in drawing software.
 *
 * Unlike the other polygons, it never holds a vertex back when it moves. It is called a
 * path, and "Free Shape" in the interface, because Polygon is its base class and because
 * curved sides will be added to the same shape.
 */
class Path : public Polygon
{
  Q_OBJECT
public:
  /// The fewest vertices of a free shape.
  static const int MIN_VERTICES = 3;

  /// The settings panel lists the vertices of a free shape up to this number, and none
  /// beyond it; each vertex keeps its setting.
  static const int MAX_VERTICES_IN_PANEL = 12;

  Q_INVOKABLE Path() {}

  /// Creates a free shape through the given vertices, in order.
  explicit Path(const QVector<QPointF>& vertices_) : Polygon(vertices_) {}

  virtual ~Path() {}

  /// Returns its type in project files.
  QString typeName() const override { return ProjectTypes::PATH; }

  ShapeType getType() const override { return ShapeType::Path; }

  /// Returns true when the point is in a filled part of the outline, by the non-zero rule.
  bool includesPoint(const QPointF& p) override;

  /// Moves vertex i where asked: a free shape never holds a vertex back.
  void setVertex(int i, const QPointF& v) override;

  /**
   * Inserts a vertex before the vertex at index; an index equal to the number of vertices
   * adds it after the last one. Returns false, and changes nothing, for an index out of range.
   */
  bool insertVertex(int index, const QPointF& vertex);

  /**
   * Removes the vertex at index. Returns false, and changes nothing, for an index out of
   * range or when the shape would have fewer than MIN_VERTICES vertices.
   */
  bool removeVertex(int index);

protected:
  /// Returns a new MShape (using default constructor).
  MShape* _create() const override { return new Path(); }

  /// Lists every vertex up to MAX_VERTICES_IN_PANEL vertices, and none beyond.
  bool _isVertexShownInPanel(int index) const override;
};

}

#endif /* PATH_H_ */
