/*
 * ShapeControlPainter.h
 *
 * (c) 2013-2026 Sofian Audry
 * (c) 2013-2026 Alexandre Quessy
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

#ifndef SHAPE_CONTROL_PAINTER_H_
#define SHAPE_CONTROL_PAINTER_H_

#include <QtGlobal>

#include "MM.h"
#include "ShapeHandles.h"
#include "MapperGLCanvas.h"
#include "ShapeGraphicsItem.h"

namespace mmp {

class ShapeGraphicsItem;
class MapperGLCanvas;

/**
 * An object responsible to paint control points for a specific ShapeGraphicsItem.
 */
class ShapeControlPainter
{
public:
  typedef QSharedPointer<ShapeControlPainter> ptr;

  ShapeControlPainter(ShapeGraphicsItem* shapeItem);
  virtual ~ShapeControlPainter() {}

  MShape::ptr getShape() const;

  // Just paints the shape (selected=false is for painting shapes in the "background" when the option to display all controls is chosen).
  virtual void paintShape(QPainter *painter, MapperGLCanvas* canvas, bool selected=true) = 0;
  /**
   * Paints the shape and its controls. linkedVertex is the vertex that goes
   * with the one selected in the editor of the other side (input or output),
   * or a negative number.
   */
  virtual void paint(QPainter *painter, MapperGLCanvas* canvas, const QList<int>& selectedVertices = QList<int>(),
                     int linkedVertex = -1);

protected:
  virtual void _paintVertices(QPainter *painter, MapperGLCanvas* canvas, const QList<int>& selectedVertices = QList<int>(),
                              int linkedVertex = -1);

  /**
   * Draws the handle of the shape, unless it is locked: a disc outside the
   * right of the image with the pictogram of the current mode (free, rotate or
   * scale), drawn the way the image is set in the shape.
   */
  void _paintHandles(QPainter *painter, MapperGLCanvas* canvas);

  /// Draws next to each vertex its number, as Ctrl + 1 to 5 and Tab count them (see VertexOrder).
  void _paintVertexNumbers(QPainter* painter, MapperGLCanvas* canvas);

  /// Pictograms of the handle, drawn around the origin in radii of the icon
  /// (x to the right of the image, y to its bottom).
  static void _drawScaleGlyph(QPainter* painter);  ///< Four arrows in a cross.
  static void _drawRotateGlyph(QPainter* painter); ///< A circular arrow.
  static void _drawFreeGlyph(QPainter* painter);   ///< Half a turn and an arrow leaving the center.

  QPen getRescaledShapeStroke(MapperGLCanvas* canvas, bool selected=true, bool innerStroke=false);

  ShapeGraphicsItem* _shapeItem;
};

/// Control painter for polygons.
class PolygonControlPainter : public ShapeControlPainter
{
public:
  PolygonControlPainter(ShapeGraphicsItem* shapeItem) : ShapeControlPainter(shapeItem) {}
  virtual ~PolygonControlPainter() {}

  virtual void paintShape(QPainter *painter, MapperGLCanvas* canvas, bool selected=true);
};

/**
 * Control painter for free shapes: the outline with its curves and, in the output, the handles of
 * the selected vertex and of its two neighbours. In the source, the outline moves only as a whole:
 * its vertices are small dots, which cannot be grabbed one at a time.
 */
class PathControlPainter : public PolygonControlPainter
{
public:
  PathControlPainter(ShapeGraphicsItem* shapeItem) : PolygonControlPainter(shapeItem) {}
  virtual ~PathControlPainter() {}

  /// The radius of the rings of the outline in the source, and their width, in screen pixels.
  static constexpr qreal SOURCE_DOT_RADIUS = 3;
  static constexpr qreal SOURCE_RING_WIDTH = 1;

  /// The radius of the disc at the end of a handle, in screen pixels.
  static constexpr qreal CURVE_HANDLE_RADIUS = 4.5;

  /// How far from the end of a handle a press grabs it, in screen pixels.
  static constexpr qreal CURVE_HANDLE_GRAB_RADIUS = 8;

  /// The line from a vertex to the end of its handle: its width in screen pixels, its opacity.
  static constexpr qreal CURVE_HANDLE_LINE_WIDTH = 1;
  static constexpr int   CURVE_HANDLE_LINE_ALPHA = 178;

  /**
   * Returns the vertices whose handles show: the selected one and its two neighbours, none
   * without a selected vertex.
   */
  static QList<int> verticesWithShownHandles(int nVertices, int selectedVertex);

  void paintShape(QPainter *painter, MapperGLCanvas* canvas, bool selected=true) override;

protected:
  void _paintVertices(QPainter *painter, MapperGLCanvas* canvas, const QList<int>& selectedVertices = QList<int>(),
                      int linkedVertex = -1) override;
};

/// Control painter for ellipses.
class EllipseControlPainter : public ShapeControlPainter
{
public:
  EllipseControlPainter(ShapeGraphicsItem* shapeItem) : ShapeControlPainter(shapeItem) {}
  virtual ~EllipseControlPainter() {}

  virtual void paintShape(QPainter *painter, MapperGLCanvas* canvas, bool selected=true);
};

/// Control painter for meshes.
class MeshControlPainter : public ShapeControlPainter
{
public:
  MeshControlPainter(ShapeGraphicsItem* shapeItem) : ShapeControlPainter(shapeItem) {}
  virtual ~MeshControlPainter() {}

  virtual void paintShape(QPainter *painter, MapperGLCanvas* canvas, bool selected=true);
};

}

#endif
