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

#include <QPainterPath>

#include "Polygon.h"
#include "ProjectTypes.h"

namespace mmp {

/// The vertices of a free shape and their handles, as one value (see Path::pathData()).
struct PathData
{
  QVector<QPointF> vertices;
  QVector<QPointF> handlesIn;
  QVector<QPointF> handlesOut;
};

/**
 * A free shape: a closed outline of any number of vertices, three or more. It is always filled,
 * and its sides may cross: everything the outline surrounds is filled, by the non-zero winding
 * rule (Qt::WindingFill), as in drawing software.
 *
 * Each vertex may carry two handles, given as offsets from it: the one that comes into it and the
 * one that leaves it. A side is a cubic Bézier curve through the handle that leaves its start and
 * the one that comes into its end, and a straight line when both are null. A vertex without
 * handles is a corner. The handles are not settings: only the vertices are, for the inspector,
 * OSC and the links.
 *
 * Unlike the other polygons, it never holds a vertex back when it moves. It is called a
 * path, and "Free Shape" in the interface, because Polygon is its base class.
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

  /// Returns the outline as it is drawn: each curved side cut in short segments.
  QPolygonF toPolygon() const override;

  /// Returns the outline as a painter path, with its curves.
  QPainterPath toPainterPath() const;

  /// Returns the rectangle around the outline, curves included.
  QRectF getBoundingRect() const override;

  /// Moves, turns, scales or flips the vertices and their handles.
  void applyTransform(const QTransform& transform) override;

  /// Replaces the whole outline with the transformed original, including its handles.
  void transformFrom(const Path& original, const QTransform& transform = QTransform());

  /// Whether the current geometry notification comes from a whole-shape transform.
  bool isTransforming() const { return _transforming; }

  /// Copies the vertices of the shape, and its handles if it is a free shape too.
  void copyFrom(const MShape& shape) override;

  /**
   * Sets the vertices. With another number of vertices than before, every vertex becomes a
   * corner; to keep curves, use setPath().
   */
  void setVertices(const QVector<QPointF>& vertices_) override;

  /// Sets bulk coordinates, treating a common translation, rotation and scale as a transform.
  void setVerticesOrTransform(const QVector<QPointF>& points);

  /**
   * Sets the vertices and their handles at once. A list of handles shorter than the vertices
   * gives no handles to the vertices it lacks.
   */
  void setPath(const QVector<QPointF>& vertices_, const QVector<QPointF>& handlesIn,
               const QVector<QPointF>& handlesOut);

  /**
   * Returns the outline moved and scaled, without changing its proportions, curves included, to
   * be the largest that fits in frame, in its centre: the handles, offsets, only scale.
   */
  static PathData fitInRect(const PathData& data, const QRectF& frame);

  /// Returns the vertices and their handles.
  PathData pathData() const { return PathData { getVertices(), _handlesIn, _handlesOut }; }

  /// Sets the vertices and their handles.
  void setPathData(const PathData& data) { setPath(data.vertices, data.handlesIn, data.handlesOut); }

  /// The handles that come into each vertex, as offsets from it.
  const QVector<QPointF>& handlesIn() const { return _handlesIn; }

  /// The handles that leave each vertex, as offsets from it.
  const QVector<QPointF>& handlesOut() const { return _handlesOut; }

  /// Returns the handle that comes into vertex i, as an offset from it.
  QPointF handleIn(int i) const { return _handlesIn.value(i); }

  /// Returns the handle that leaves vertex i, as an offset from it.
  QPointF handleOut(int i) const { return _handlesOut.value(i); }

  /// Sets both handles of vertex i, as offsets from it.
  void setHandles(int i, const QPointF& in, const QPointF& out);

  /// Returns true when vertex i has a handle: it is not a corner.
  bool isSmooth(int i) const { return !handleIn(i).isNull() || !handleOut(i).isNull(); }

  /// Returns true when a side of the shape is curved.
  bool hasCurves() const;

  /// Reads the vertices, and the handles if the project has them.
  void read(const QJsonObject& obj) override;

  /// Writes the vertices, and the handles when a vertex has one.
  void write(QJsonObject& obj) override;

  /// Moves vertex i where asked: a free shape never holds a vertex back.
  void setVertex(int i, const QPointF& v) override;

  /**
   * Inserts a vertex before the vertex at index; an index equal to the number of vertices
   * adds it after the last one. Returns false, and changes nothing, for an index out of range.
   */
  bool insertVertex(int index, const QPointF& vertex, const QPointF& handleIn = QPointF(),
                    const QPointF& handleOut = QPointF());

  /**
   * Removes the vertex at index. Returns false, and changes nothing, for an index out of
   * range or when the shape would have fewer than MIN_VERTICES vertices.
   */
  bool removeVertex(int index);

signals:
  /// The handles were set: their change is not a change of a setting, unlike the vertices.
  void handlesChanged();

protected:
  /// Returns a new MShape (using default constructor).
  MShape* _create() const override { return new Path(); }

  /// Lists every vertex up to MAX_VERTICES_IN_PANEL vertices, and none beyond.
  bool _isVertexShownInPanel(int index) const override;

private:
  /// Sets transformed points and maps the original handle offsets by the linear part.
  void _setTransformedOutline(const QVector<QPointF>& points, const Path& original, const QTransform& transform);

  /// Gives the lists of handles one entry per vertex: null for the vertices they lack.
  void _fitHandles();

  QVector<QPointF> _handlesIn;
  QVector<QPointF> _handlesOut;
  bool _transforming = false;
};

}

#endif /* PATH_H_ */
