/*
 * ShapeControlPainter.cpp
 *
 * (c) 2013-2026 Sofian Audry
 * (c) 2013-2026 Alexandre Quessy
 * (c) 2016-2018 Dame Diongue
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

#include "ShapeControlPainter.h"

#include "MainWindow.h"
#include "VertexOrder.h"

#include <cmath>

#include <QtMath>

namespace mmp {

namespace {

// Pictograms of the handle, in fractions of its radius.
const qreal GLYPH_HALF_LENGTH = 0.65;
const qreal ARROW_HEAD_LENGTH = 0.25;
const qreal ARROW_HEAD_HALF_WIDTH = 0.18;
const qreal ROTATE_GLYPH_RADIUS = 0.5;

// Arc of the rotation pictogram, in degrees counterclockwise from the right.
const qreal ROTATE_GLYPH_START_DEGREES = 60;
const qreal ROTATE_GLYPH_SPAN_DEGREES = 270;

// QPainter::drawArc() counts angles in sixteenths of a degree.
const int QT_ANGLE_UNITS_PER_DEGREE = 16;

/// Draws the two sides of an arrow head whose tip points along direction (of length 1), in radii.
void _drawArrowHead(QPainter* painter, const QPointF& tip, const QPointF& direction)
{
  const QPointF back = tip - ARROW_HEAD_LENGTH * direction;
  const QPointF side = ARROW_HEAD_HALF_WIDTH * QPointF(-direction.y(), direction.x());
  painter->drawLine(tip, back + side);
  painter->drawLine(tip, back - side);
}

// Number of a vertex, in screen pixels: its size, and how far its center is from the vertex.
const int   NUMBER_FONT_SIZE = 13;
const qreal NUMBER_DISTANCE = 20;
const qreal NUMBER_RADIUS = 10;

// Pictogram of the free mode: half a turn on the side of the shape, and an
// arrow leaving the center toward the top right of the image.
const qreal FREE_GLYPH_ARC_RADIUS = 0.5;
const qreal FREE_GLYPH_ARC_START_DEGREES = 135;
const qreal FREE_GLYPH_ARC_SPAN_DEGREES = 180;
const QPointF FREE_GLYPH_ARROW_TAIL(-0.04, 0.04);
const QPointF FREE_GLYPH_ARROW_TIP(0.46, -0.46);

/// Returns the point of a circle of the given radius at an angle counted
/// counterclockwise on screen (y points down), with the direction it moves to
/// when the angle grows.
QPointF _pointOnCircle(qreal radius, qreal degrees, QPointF* direction)
{
  const qreal angle = qDegreesToRadians(degrees);
  *direction = QPointF(-std::sin(angle), -std::cos(angle));
  return radius * QPointF(std::cos(angle), -std::sin(angle));
}

/// Draws an arc of a circle centered on the origin, with an arrow head at its end.
void _drawArcArrow(QPainter* painter, qreal radius, qreal startDegrees, qreal spanDegrees)
{
  const QRectF bounds(-radius, -radius, 2 * radius, 2 * radius);
  painter->drawArc(bounds, qRound(startDegrees * QT_ANGLE_UNITS_PER_DEGREE),
                   qRound(spanDegrees * QT_ANGLE_UNITS_PER_DEGREE));
  QPointF direction;
  const QPointF tip = _pointOnCircle(radius, startDegrees + spanDegrees, &direction);
  _drawArrowHead(painter, tip, direction);
}

}


ShapeControlPainter::ShapeControlPainter(ShapeGraphicsItem* shapeItem)
  : _shapeItem(shapeItem)
{}

MShape::ptr ShapeControlPainter::getShape() const { return _shapeItem->getShape(); }

void ShapeControlPainter::paint(QPainter *painter, MapperGLCanvas* canvas, const QList<int>& selectedVertices,
                                int linkedVertex)
{
  paintShape(painter, canvas);
  // Handles first, so that their lines pass under the vertices.
  _paintHandles(painter, canvas);
  _paintVertices(painter, canvas, selectedVertices, linkedVertex);
  if (MainWindow::window()->displaysVertexNumbers())
    _paintVertexNumbers(painter, canvas);
}

void ShapeControlPainter::_paintHandles(QPainter *painter, MapperGLCanvas* canvas)
{
  const MShape::ptr shape = getShape();
  if (MapperGLCanvas::isShapeLocked(shape.data()))
    return;

  const qreal zoomFactor = canvas->getZoomFactor();
  const qreal radius = MM::HANDLE_RADIUS / zoomFactor;
  const HandleAnchor anchor = handleAnchor(*shape);
  const QPointF center = handlePosition(*shape, MM::HANDLE_DISTANCE / zoomFactor);

  painter->save();

  // A thin line from the shape to the icon.
  painter->setPen(QPen(MM::CONTROL_COLOR, MM::SHAPE_STROKE_WIDTH / zoomFactor));
  painter->setBrush(Qt::NoBrush);
  painter->drawLine(anchor.point, center - radius * anchor.outward);

  // A disc...
  painter->setPen(Qt::NoPen);
  painter->setBrush(MM::CONTROL_COLOR);
  painter->drawEllipse(center, radius, radius);

  // ...with the pictogram of the mode, drawn in the frame of the image so that
  // it turns over when the image is seen in mirror: x to the right of the
  // image, away from the shape, y to its bottom, in radii of the icon.
  const QPointF right = anchor.outward;
  QPointF down(-right.y(), right.x());
  if (anchor.isMirrored())
    down = -down;
  painter->setTransform(QTransform(right.x() * radius, right.y() * radius,
                                   down.x() * radius, down.y() * radius,
                                   center.x(), center.y()), true);
  painter->setPen(QPen(MM::HANDLE_GLYPH_COLOR, MM::HANDLE_GLYPH_STROKE_WIDTH / MM::HANDLE_RADIUS,
                       Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
  painter->setBrush(Qt::NoBrush);
  switch (MainWindow::window()->handleModeChoice()->mode())
  {
  case HandleMode::Rotate: _drawRotateGlyph(painter); break;
  case HandleMode::Scale:  _drawScaleGlyph(painter);  break;
  case HandleMode::Free:   _drawFreeGlyph(painter);   break;
  }

  painter->restore();
}

void ShapeControlPainter::_paintVertices(QPainter *painter, MapperGLCanvas* canvas, const QList<int>& selectedVertices,
                                         int linkedVertex)
{
  qreal zoomFactor = canvas->getZoomFactor();
  qreal selectRadius = (MapperGLCanvas::isShapeLocked(getShape().data()) ? MM::VERTEX_LOCKED_RADIUS : MM::VERTEX_SELECT_RADIUS) / zoomFactor;
  qreal strokeWidth  = MM::VERTEX_SELECT_STROKE_WIDTH / zoomFactor;

  const int hoveredVertex = canvas->hoveredVertex();

  for (int i=0; i<getShape()->nVertices(); i++)
  {
    const Util::VertexMark mark = selectedVertices.contains(i) ? Util::VertexMark::Selected
                                : (i == hoveredVertex)         ? Util::VertexMark::Hovered
                                : (i == linkedVertex)          ? Util::VertexMark::Linked
                                                               : Util::VertexMark::None;
    Util::drawControlsVertex(painter, getShape()->getVertex(i), mark, MapperGLCanvas::isShapeLocked(getShape().data()), selectRadius, strokeWidth);
  }
}

void ShapeControlPainter::_paintVertexNumbers(QPainter* painter, MapperGLCanvas* canvas)
{
  const MShape::ptr shape = getShape();
  const QTransform toScreen = canvas->viewportTransform();
  const QPointF center = toScreen.map(shape->getCenter());

  // In screen pixels, upright and of the same size at any zoom.
  painter->save();
  painter->resetTransform();
  QFont font = painter->font();
  font.setPixelSize(NUMBER_FONT_SIZE);
  font.setBold(true);
  painter->setFont(font);

  const QVector<int> order = VertexOrder::order(*shape);
  for (int i = 0; i < order.size(); i++)
  {
    // Toward the center of the shape, so that the numbers of a layer that fills the view show;
    // below the vertex that is the center.
    const QPointF vertex = toScreen.map(shape->getVertex(order[i]));
    const QPointF inward = center - vertex;
    const qreal length = QLineF(vertex, center).length();
    const QPointF direction = length > NUMBER_DISTANCE ? inward / length : QPointF(0, 1);
    const QPointF middle = vertex + NUMBER_DISTANCE * direction;
    painter->setPen(Qt::NoPen);
    painter->setBrush(MM::OUTLINE_SHADOW_COLOR);
    painter->drawEllipse(middle, NUMBER_RADIUS, NUMBER_RADIUS);
    painter->setPen(MM::CONTROL_COLOR);
    painter->drawText(QRectF(middle - QPointF(NUMBER_RADIUS, NUMBER_RADIUS),
                             QSizeF(2 * NUMBER_RADIUS, 2 * NUMBER_RADIUS)),
                      Qt::AlignCenter, QString::number(i + 1));
  }
  painter->restore();
}

QPen ShapeControlPainter::getRescaledShapeStroke(MapperGLCanvas* canvas, bool selected, bool innerStroke)
{
  const QBrush& brush =
  (selected ?
                          (MapperGLCanvas::isShapeLocked(getShape().data()) ? QBrush(MM::CONTROL_LOCKED_COLOR) : QBrush(MM::CONTROL_COLOR)) :
                          QBrush(MM::CONTROL_COLOR_NON_SELECTED));
  return QPen(brush,
              (innerStroke ? MM::SHAPE_INNER_STROKE_WIDTH : MM::SHAPE_STROKE_WIDTH) / canvas->getZoomFactor());
}

void PolygonControlPainter::paintShape(QPainter *painter, MapperGLCanvas* canvas, bool selected)
{
  Polygon* poly = static_cast<Polygon*>(getShape().data());
  Q_ASSERT(poly);

  // Init colors and stroke.
  painter->setPen(getRescaledShapeStroke(canvas, selected));
  painter->setBrush(Qt::NoBrush);

  // Draw inner quads.
  painter->drawPolygon(poly->toPolygon());
}


QList<int> PathControlPainter::verticesWithShownHandles(int nVertices, int selectedVertex)
{
  QList<int> vertices;
  if (selectedVertex < 0 || selectedVertex >= nVertices)
    return vertices;
  for (int offset : { -1, 0, 1 })
  {
    const int vertex = (selectedVertex + offset + nVertices) % nVertices;
    if (!vertices.contains(vertex))
      vertices << vertex;
  }
  return vertices;
}

void PathControlPainter::paintShape(QPainter *painter, MapperGLCanvas* canvas, bool selected)
{
  const Path* path = static_cast<const Path*>(getShape().data());
  // In the source, dashed: the outline follows the output, it is not drawn here.
  QPen pen = getRescaledShapeStroke(canvas, selected);
  if (!canvas->isOutput())
    pen.setStyle(Qt::DashLine);
  painter->setPen(pen);
  painter->setBrush(Qt::NoBrush);
  painter->drawPath(path->toPainterPath());
}

void PathControlPainter::_paintVertices(QPainter *painter, MapperGLCanvas* canvas, const QList<int>& selectedVertices,
                                        int linkedVertex)
{
  if (canvas->isOutput())
  {
    // The handles first, so that their lines pass under the vertices.
    Path* path = static_cast<Path*>(getShape().data());
    if (!MapperGLCanvas::isShapeLocked(path) && !selectedVertices.isEmpty())
    {
      const qreal zoomFactor = canvas->getZoomFactor();
      const qreal radius = CURVE_HANDLE_RADIUS / zoomFactor;
      QColor lineColor = MM::CONTROL_COLOR;
      lineColor.setAlpha(CURVE_HANDLE_LINE_ALPHA);
      painter->save();
      for (int vertex : verticesWithShownHandles(path->nVertices(), selectedVertices.first()))
      {
        for (const QPointF& handle : { path->handleIn(vertex), path->handleOut(vertex) })
        {
          if (handle.isNull())
            continue;
          const QPointF end = path->getVertex(vertex) + handle;
          painter->setPen(QPen(lineColor, CURVE_HANDLE_LINE_WIDTH / zoomFactor));
          painter->setBrush(Qt::NoBrush);
          painter->drawLine(path->getVertex(vertex), end);
          painter->setPen(Qt::NoPen);
          painter->setBrush(MM::CONTROL_COLOR);
          painter->drawEllipse(end, radius, radius);
        }
      }
      painter->restore();
    }
    PolygonControlPainter::_paintVertices(painter, canvas, selectedVertices, linkedVertex);
    return;
  }
  // In the source, small rings: unlike the vertices of the other shapes, they cannot be grabbed.
  const qreal zoomFactor = canvas->getZoomFactor();
  const qreal radius = SOURCE_DOT_RADIUS / zoomFactor;
  painter->save();
  painter->setPen(QPen(MapperGLCanvas::isShapeLocked(getShape().data()) ? MM::CONTROL_LOCKED_COLOR : MM::CONTROL_COLOR,
                       SOURCE_RING_WIDTH / zoomFactor));
  painter->setBrush(Qt::NoBrush);
  for (const QPointF& vertex : getShape()->getVertices())
    painter->drawEllipse(vertex, radius, radius);
  painter->restore();
}

void EllipseControlPainter::paintShape(QPainter *painter, MapperGLCanvas* canvas, bool selected)
{
  Ellipse* ellipse = static_cast<Ellipse*>(getShape().data());
  Q_ASSERT(ellipse);

  painter->setBrush(Qt::NoBrush);

  // Draw the two axes, thinner: each one joins two opposite vertices and passes
  // through the center, also in perspective.
  painter->setPen(getRescaledShapeStroke(canvas, selected, true));
  painter->drawLine(ellipse->getVertex(0), ellipse->getVertex(2));
  painter->drawLine(ellipse->getVertex(1), ellipse->getVertex(3));

  // Draw ellipse contour.
  painter->setPen(getRescaledShapeStroke(canvas, selected));
  painter->drawPolygon(ellipse->toPolygon());
}

void MeshControlPainter::paintShape(QPainter *painter, MapperGLCanvas* canvas, bool selected)
{
  Mesh* mesh = static_cast<Mesh*>(getShape().data());
  Q_ASSERT(mesh);

  // Init colors and stroke.
  painter->setPen(getRescaledShapeStroke(canvas, selected, true));
  painter->setBrush(Qt::NoBrush);

  // Draw inner quads.
  QVector<Quad::ptr> quads = mesh->getQuads();
  for (QVector<Quad::ptr>::const_iterator it = quads.begin(); it != quads.end(); ++it)
  {
    painter->drawPolygon((*it)->toPolygon());
  }

  // Draw outer quad.
  painter->setPen(getRescaledShapeStroke(canvas, selected));
  painter->drawPolygon(_shapeItem->mapFromScene(mesh->toPolygon()));
}

void ShapeControlPainter::_drawScaleGlyph(QPainter* painter)
{
  // Four arrows in a cross, along the diagonals.
  for (const QPointF& diagonal : { QPointF(1, 1), QPointF(1, -1) })
  {
    const QPointF direction = diagonal / M_SQRT2;
    const QPointF tip = GLYPH_HALF_LENGTH * direction;
    painter->drawLine(-tip, tip);
    _drawArrowHead(painter, tip, direction);
    _drawArrowHead(painter, -tip, -direction);
  }
}

void ShapeControlPainter::_drawRotateGlyph(QPainter* painter)
{
  // Three quarters of a circle, with an arrow head at its end.
  _drawArcArrow(painter, ROTATE_GLYPH_RADIUS, ROTATE_GLYPH_START_DEGREES, ROTATE_GLYPH_SPAN_DEGREES);
}

void ShapeControlPainter::_drawFreeGlyph(QPainter* painter)
{
  _drawArcArrow(painter, FREE_GLYPH_ARC_RADIUS, FREE_GLYPH_ARC_START_DEGREES, FREE_GLYPH_ARC_SPAN_DEGREES);
  painter->drawLine(FREE_GLYPH_ARROW_TAIL, FREE_GLYPH_ARROW_TIP);
  const QPointF direction = FREE_GLYPH_ARROW_TIP - FREE_GLYPH_ARROW_TAIL;
  _drawArrowHead(painter, FREE_GLYPH_ARROW_TIP, direction / QLineF(QPointF(), direction).length());
}

}
