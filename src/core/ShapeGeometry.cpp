/*
 * ShapeGeometry.cpp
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

#include "ShapeGeometry.h"

#include <QLineF>
#include <QtMath>
#include <algorithm>
#include <cmath>

namespace mmp {

namespace ShapeGeometry {

namespace {

/// A split cuts a quad in this many quads.
const int N_SUB_QUADS = 4;

/// Each split divides the area of a quad by four.
const float SPLIT_AREA_FACTOR = 0.25f;

/// Weight of each end of a segment in its middle.
const qreal HALF = 0.5;

/// Number of vertices of a triangle.
const int N_TRIANGLE_VERTICES = 3;

/// Vertex at @a position reading the texture at (s/q, t/q).
TexturedVertex makeVertex(const QPointF& position, qreal s, qreal t, qreal q)
{
  return { float(position.x()), float(position.y()), float(s), float(t), float(q) };
}

/// Vertex at @a position reading the texture at the source point @a input.
TexturedVertex makeVertex(const QRectF& textureRect, const QPointF& input, const QPointF& position)
{
  return makeVertex(position,
                    (input.x() - textureRect.x()) / textureRect.width(),
                    (input.y() - textureRect.y()) / textureRect.height(),
                    1);
}

/**
 * Vertex at @a position reading the texture at the image of @a outputPoint by the homography
 * @a outputToInput. Its homogeneous input coordinates (a, b, q) give the input point (a/q, b/q):
 * since (a, b, q) varies linearly across each triangle, dividing by q per pixel gives an exact
 * perspective.
 */
TexturedVertex projectiveVertex(const QRectF& textureRect, const QTransform& outputToInput,
                                const QPointF& outputPoint, const QPointF& position)
{
  const qreal x = outputPoint.x();
  const qreal y = outputPoint.y();
  const qreal a = outputToInput.m11()*x + outputToInput.m21()*y + outputToInput.m31();
  const qreal b = outputToInput.m12()*x + outputToInput.m22()*y + outputToInput.m32();
  const qreal q = outputToInput.m13()*x + outputToInput.m23()*y + outputToInput.m33();
  return makeVertex(position,
                    (a - textureRect.x()*q) / textureRect.width(),
                    (b - textureRect.y()*q) / textureRect.height(),
                    q);
}

/// The middle of the quad a, b, c, d is this part of a - b + c - d away from the middle of its diagonal a, c.
const qreal TRIANGLES_GAP_FACTOR = 0.25;

/**
 * Largest distance between the points of the quad a, b, c, d and those of its two triangles,
 * a, b, c and a, c, d: zero for a parallelogram. It is reached in the middle of the quad.
 */
qreal trianglesError(const QPointF corners[QuadCorners::N_CORNERS])
{
  const QPointF gap = corners[0] - corners[1] + corners[2] - corners[3];
  return std::hypot(gap.x(), gap.y()) * TRIANGLES_GAP_FACTOR;
}

/// Splits the corners a, b, c, d of a quad in four quads, each given by its four corners.
void splitCorners(const QPointF corners[QuadCorners::N_CORNERS], QPointF sub[N_SUB_QUADS][QuadCorners::N_CORNERS])
{
  const QPointF& a = corners[0];
  const QPointF& b = corners[1];
  const QPointF& c = corners[2];
  const QPointF& d = corners[3];

  const QPointF ab = (a + b) * HALF;
  const QPointF bc = (b + c) * HALF;
  const QPointF cd = (c + d) * HALF;
  const QPointF ad = (a + d) * HALF;
  const QPointF abcd = (ab + cd) * HALF;

  const QPointF quads[N_SUB_QUADS][QuadCorners::N_CORNERS] = {
    { a,    ab, abcd, ad },
    { ab,   b,  bc,   abcd },
    { abcd, bc, c,    cd },
    { ad, abcd, cd,   d },
  };
  for (int i = 0; i < N_SUB_QUADS; i++)
    for (int j = 0; j < QuadCorners::N_CORNERS; j++)
      sub[i][j] = quads[i][j];
}

/// Below this height, a band of fillTriangles() holds nothing worth drawing.
const qreal MIN_BAND_HEIGHT = 1e-9;

/// Below this area, a triangle of fillTriangles() is left out.
const qreal MIN_TRIANGLE_AREA = 1e-9;

/// Below this determinant, the points given to fitAffine() are taken as aligned.
const qreal MIN_FIT_DETERMINANT = 1e-9;

/// A side of an outline that is not horizontal, from its upper end to its lower end.
struct BandSide
{
  QPointF top;
  QPointF bottom;
  /// +1 when the outline goes down along this side, -1 when it goes up.
  int winding;

  /// Returns the abscissa of the side at height y.
  qreal xAt(qreal y) const
  {
    return top.x() + (y - top.y()) * (bottom.x() - top.x()) / (bottom.y() - top.y());
  }
};

/// Twice the signed area of the triangle a, b, c.
qreal doubleArea(const QPointF& a, const QPointF& b, const QPointF& c)
{
  return (b.x() - a.x()) * (c.y() - a.y()) - (c.x() - a.x()) * (b.y() - a.y());
}

/// Appends the triangle a, b, c unless it has no area.
void appendTriangle(const QPointF& a, const QPointF& b, const QPointF& c, QVector<QPointF>& triangles)
{
  if (std::fabs(doubleArea(a, b, c)) / 2 < MIN_TRIANGLE_AREA)
    return;
  triangles << a << b << c;
}

} // namespace

QVector<TexturedVertex> rectangle(const QRectF& rect)
{
  const TexturedVertex topLeft     = makeVertex(rect.topLeft(),     0, 0, 1);
  const TexturedVertex topRight    = makeVertex(rect.topRight(),    1, 0, 1);
  const TexturedVertex bottomRight = makeVertex(rect.bottomRight(), 1, 1, 1);
  const TexturedVertex bottomLeft  = makeVertex(rect.bottomLeft(),  0, 1, 1);
  return { topLeft, topRight, bottomRight, topLeft, bottomRight, bottomLeft };
}

QVector<TexturedVertex> triangle(const QRectF& textureRect, const QPointF input[3], const QPointF output[3])
{
  QVector<TexturedVertex> vertices;
  vertices.reserve(N_TRIANGLE_VERTICES);
  for (int i = 0; i < N_TRIANGLE_VERTICES; i++)
    vertices.append(makeVertex(textureRect, input[i], output[i]));
  return vertices;
}

void subdivideQuad(const QuadCorners& quad, float outputArea, int minArea, int maxDepth,
                   QVector<QuadCorners>& subQuads)
{
  const bool stop =
    maxDepth == 0 ||
    outputArea < minArea ||
    (trianglesError(quad.output) <= MAX_OUTPUT_ERROR && trianglesError(quad.input) <= MAX_INPUT_ERROR);
  if (stop)
  {
    subQuads.append(quad);
    return;
  }

  QPointF inputs[N_SUB_QUADS][QuadCorners::N_CORNERS];
  QPointF outputs[N_SUB_QUADS][QuadCorners::N_CORNERS];
  splitCorners(quad.input, inputs);
  splitCorners(quad.output, outputs);
  const int subDepth = (maxDepth == UNLIMITED_DEPTH ? UNLIMITED_DEPTH : maxDepth - 1);
  for (int i = 0; i < N_SUB_QUADS; i++)
  {
    QuadCorners sub;
    for (int j = 0; j < QuadCorners::N_CORNERS; j++)
    {
      sub.input[j]  = inputs[i][j];
      sub.output[j] = outputs[i][j];
    }
    subdivideQuad(sub, outputArea * SPLIT_AREA_FACTOR, minArea, subDepth, subQuads);
  }
}

void appendQuad(const QRectF& textureRect, const QuadCorners& quad, QVector<TexturedVertex>& vertices)
{
  static const int TRIANGLE_CORNERS[] = { 0, 1, 2, 0, 2, 3 };
  for (int corner : TRIANGLE_CORNERS)
    vertices.append(makeVertex(textureRect, quad.input[corner], quad.output[corner]));
}

bool isConvexQuad(const QPointF corners[QuadCorners::N_CORNERS])
{
  // Every corner turns the same way, and none is flat.
  int sign = 0;
  for (int i = 0; i < QuadCorners::N_CORNERS; i++)
  {
    const qreal turn = doubleArea(corners[i],
                                  corners[(i + 1) % QuadCorners::N_CORNERS],
                                  corners[(i + 2) % QuadCorners::N_CORNERS]);
    if (std::fabs(turn) / 2 < MIN_TRIANGLE_AREA)
      return false;
    const int turnSign = (turn > 0 ? 1 : -1);
    if (sign != 0 && turnSign != sign)
      return false;
    sign = turnSign;
  }
  return true;
}

bool appendPerspectiveQuad(const QRectF& textureRect, const QuadCorners& quad, QVector<TexturedVertex>& vertices)
{
  if (!isConvexQuad(quad.input) || !isConvexQuad(quad.output))
    return false;

  QPolygonF output;
  QPolygonF input;
  for (int i = 0; i < QuadCorners::N_CORNERS; i++)
  {
    output << quad.output[i];
    input << quad.input[i];
  }
  QTransform outputToInput;
  if (!QTransform::quadToQuad(output, input, outputToInput))
    return false;

  static const int TRIANGLE_CORNERS[] = { 0, 1, 2, 0, 2, 3 };
  for (int corner : TRIANGLE_CORNERS)
    vertices.append(projectiveVertex(textureRect, outputToInput, quad.output[corner], quad.output[corner]));
  return true;
}

QVector<TexturedVertex> ellipse(const QRectF& textureRect, const QTransform& outputToInput,
                                const QTransform& fromUnitCircle, const QPointF& center,
                                const QTransform& sceneToItem, int nTriangles)
{
  auto ellipseVertex = [&](const QPointF& outputPoint) {
    return projectiveVertex(textureRect, outputToInput, outputPoint, sceneToItem.map(outputPoint));
  };

  QVector<TexturedVertex> vertices;
  if (nTriangles <= 0)
    return vertices;
  vertices.reserve(N_TRIANGLE_VERTICES * nTriangles);

  const TexturedVertex centerVertex = ellipseVertex(center);
  TexturedVertex previous = ellipseVertex(fromUnitCircle.map(QPointF(1, 0)));
  for (int i = 1; i <= nTriangles; i++)
  {
    const qreal angle = 2 * M_PI * i / nTriangles;
    const TexturedVertex next = ellipseVertex(fromUnitCircle.map(QPointF(std::cos(angle), std::sin(angle))));
    vertices.append(centerVertex);
    vertices.append(previous);
    vertices.append(next);
    previous = next;
  }
  return vertices;
}

QVector<QPointF> fillTriangles(const QPolygonF& outline)
{
  QVector<QPointF> triangles;
  const int n = outline.size();
  if (n < N_TRIANGLE_VERTICES)
    return triangles;

  // The sides that are not horizontal: a horizontal side never changes the winding number.
  QVector<BandSide> sides;
  QVector<QLineF> lines;
  QVector<qreal> heights;
  for (int i = 0; i < n; i++)
  {
    const QPointF& p = outline.at(i);
    const QPointF& q = outline.at((i + 1) % n);
    heights << p.y();
    if (p.y() == q.y())
      continue;
    sides << (p.y() < q.y() ? BandSide { p, q, 1 } : BandSide { q, p, -1 });
    lines << QLineF(p, q);
  }

  // Sides only cross at the edges of the bands.
  for (int i = 0; i < lines.size(); i++)
  {
    for (int j = i + 1; j < lines.size(); j++)
    {
      QPointF crossing;
      if (lines.at(i).intersects(lines.at(j), &crossing) == QLineF::BoundedIntersection)
        heights << crossing.y();
    }
  }
  std::sort(heights.begin(), heights.end());
  heights.erase(std::unique(heights.begin(), heights.end()), heights.end());

  // In each band, the sides that cross it, from left to right: the parts where the winding
  // number is not zero are filled.
  struct Crossing { qreal top; qreal bottom; qreal middle; int winding; };
  QVector<Crossing> crossings;
  for (int band = 0; band + 1 < heights.size(); band++)
  {
    const qreal y0 = heights.at(band);
    const qreal y1 = heights.at(band + 1);
    if (y1 - y0 < MIN_BAND_HEIGHT)
      continue;
    const qreal middle = (y0 + y1) / 2;

    crossings.clear();
    for (const BandSide& side : sides)
    {
      if (side.top.y() <= middle && side.bottom.y() >= middle)
        crossings << Crossing { side.xAt(y0), side.xAt(y1), side.xAt(middle), side.winding };
    }
    std::sort(crossings.begin(), crossings.end(),
              [](const Crossing& a, const Crossing& b) { return a.middle < b.middle; });

    int winding = 0;
    const Crossing* left = nullptr;
    for (const Crossing& crossing : crossings)
    {
      const bool wasFilled = (winding != 0);
      winding += crossing.winding;
      if (!wasFilled && winding != 0)
        left = &crossing;
      else if (wasFilled && winding == 0 && left)
      {
        const QPointF a(left->top, y0);
        const QPointF b(crossing.top, y0);
        const QPointF c(crossing.bottom, y1);
        const QPointF d(left->bottom, y1);
        appendTriangle(a, b, c, triangles);
        appendTriangle(a, c, d, triangles);
      }
    }
  }
  return triangles;
}

QTransform fitAffine(const QVector<QPointF>& from, const QVector<QPointF>& to)
{
  const int n = qMin(from.size(), to.size());
  if (n == 0)
    return QTransform();

  QPointF fromCenter, toCenter;
  for (int i = 0; i < n; ++i)
  {
    fromCenter += from.at(i);
    toCenter += to.at(i);
  }
  fromCenter /= n;
  toCenter /= n;

  // Solve for the linear part around the centres, so moving a shape away from the
  // origin does not make its points appear nearly aligned.
  qreal sxx = 0, sxy = 0, syy = 0;
  QPointF sxTarget, syTarget;
  for (int i = 0; i < n; i++)
  {
    const QPointF p = from.at(i) - fromCenter;
    const QPointF target = to.at(i) - toCenter;
    sxx += p.x() * p.x();
    sxy += p.x() * p.y();
    syy += p.y() * p.y();
    sxTarget += p.x() * target;
    syTarget += p.y() * target;
  }

  const qreal determinant = sxx * syy - sxy * sxy;
  const qreal scale = sxx + syy;
  if (n < N_TRIANGLE_VERTICES || !(determinant > MIN_FIT_DETERMINANT * scale * scale))
  {
    const QPointF offset = toCenter - fromCenter;
    return QTransform::fromTranslate(offset.x(), offset.y());
  }

  const QPointF xAxis = (syy * sxTarget - sxy * syTarget) / determinant;
  const QPointF yAxis = (sxx * syTarget - sxy * sxTarget) / determinant;
  const QPointF offset = toCenter - fromCenter.x() * xAxis - fromCenter.y() * yAxis;
  return QTransform(xAxis.x(), xAxis.y(), yAxis.x(), yAxis.y(), offset.x(), offset.y());
}

namespace {
/// Points of each side tried when looking for the one nearest to the pointer.
const int NEAREST_SAMPLES = 64;
/// A smooth vertex gets handles of this part of the distance between its neighbours.
const qreal SMOOTH_HANDLE_PART = 1.0 / 6;
/// The shortest segment a curve is cut in, whatever is asked.
const qreal MIN_SEGMENT_LENGTH = 1e-3;

QPointF lerp(const QPointF& a, const QPointF& b, qreal t)
{
  return a + t * (b - a);
}

QPointF handleAt(const QVector<QPointF>& handles, int i)
{
  return (i < handles.size()) ? handles.at(i) : QPointF();
}
}

QPointF PathSide::at(qreal t) const
{
  const qreal u = 1 - t;
  return u * u * u * start + 3 * u * u * t * control1 + 3 * u * t * t * control2 + t * t * t * end;
}

PathSide pathSide(const QVector<QPointF>& vertices, const QVector<QPointF>& handlesIn,
                  const QVector<QPointF>& handlesOut, int i)
{
  const int n = vertices.size();
  const int next = (i + 1) % n;
  return PathSide { vertices.at(i), vertices.at(i) + handleAt(handlesOut, i),
                    vertices.at(next) + handleAt(handlesIn, next), vertices.at(next) };
}

QPolygonF flattenPath(const QVector<QPointF>& vertices, const QVector<QPointF>& handlesIn,
                      const QVector<QPointF>& handlesOut, qreal maxSegmentLength)
{
  QPolygonF outline;
  const int n = vertices.size();
  for (int i = 0; i < n; i++)
  {
    outline << vertices.at(i);
    const PathSide side = pathSide(vertices, handlesIn, handlesOut, i);
    if (side.isStraight() || n < 2)
      continue;
    // The curve is never longer than the lines through its control points.
    const qreal length = QLineF(side.start, side.control1).length() + QLineF(side.control1, side.control2).length()
                         + QLineF(side.control2, side.end).length();
    const int segments = std::clamp(int(std::ceil(length / qMax(maxSegmentLength, MIN_SEGMENT_LENGTH))),
                                    1, MAX_SIDE_SEGMENTS);
    for (int k = 1; k < segments; k++)
      outline << side.at(qreal(k) / segments);
  }
  return outline;
}

PathSplit splitPathSide(const QVector<QPointF>& vertices, const QVector<QPointF>& handlesIn,
                        const QVector<QPointF>& handlesOut, int i, qreal t)
{
  const int next = (i + 1) % vertices.size();
  const PathSide side = pathSide(vertices, handlesIn, handlesOut, i);
  if (side.isStraight())
    return PathSplit { lerp(side.start, side.end, t), QPointF(), QPointF(),
                       handleAt(handlesOut, i), handleAt(handlesIn, next) };

  // De Casteljau: the two halves of the curve, each a curve of its own.
  const QPointF a = lerp(side.start, side.control1, t);
  const QPointF b = lerp(side.control1, side.control2, t);
  const QPointF c = lerp(side.control2, side.end, t);
  const QPointF ab = lerp(a, b, t);
  const QPointF bc = lerp(b, c, t);
  const QPointF point = lerp(ab, bc, t);
  return PathSplit { point, ab - point, bc - point, a - side.start, c - side.end };
}

int nearestPathSide(const QVector<QPointF>& vertices, const QVector<QPointF>& handlesIn,
                    const QVector<QPointF>& handlesOut, const QPointF& point, qreal radius,
                    qreal* t, QPointF* foot)
{
  int nearest = -1;
  qreal nearestDistance = radius;
  const int n = vertices.size();
  for (int i = 0; i < n && n >= 2; i++)
  {
    const PathSide side = pathSide(vertices, handlesIn, handlesOut, i);
    // Each piece of the side between two samples, as a straight line.
    const int samples = side.isStraight() ? 1 : NEAREST_SAMPLES;
    QPointF previous = side.start;
    for (int k = 1; k <= samples; k++)
    {
      const QPointF current = side.at(qreal(k) / samples);
      const QPointF piece = current - previous;
      const qreal lengthSquared = QPointF::dotProduct(piece, piece);
      const qreal along = (lengthSquared > 0)
                          ? std::clamp(QPointF::dotProduct(point - previous, piece) / lengthSquared, qreal(0), qreal(1))
                          : 0;
      const QPointF onPiece = previous + along * piece;
      const qreal distance = QLineF(point, onPiece).length();
      if (distance < nearestDistance)
      {
        nearest = i;
        nearestDistance = distance;
        if (t)
          *t = (k - 1 + along) / samples;
        if (foot)
          *foot = onPiece;
      }
      previous = current;
    }
  }
  return nearest;
}

QPointF smoothHandle(const QPointF& previous, const QPointF& next)
{
  return SMOOTH_HANDLE_PART * (next - previous);
}

QVector<QPointF> fitOutlineInRect(const QVector<QPointF>& outline, const QRectF& frame)
{
  const QRectF bounds = QPolygonF(outline).boundingRect();
  qreal scale = 1;
  if (bounds.width() > 0 && bounds.height() > 0)
    scale = qMin(frame.width() / bounds.width(), frame.height() / bounds.height());

  QTransform transform;
  transform.translate(frame.center().x(), frame.center().y());
  transform.scale(scale, scale);
  transform.translate(-bounds.center().x(), -bounds.center().y());

  QVector<QPointF> fitted;
  fitted.reserve(outline.size());
  for (const QPointF& point : outline)
    fitted << transform.map(point);
  return fitted;
}

QVector<TexturedVertex> path(const QRectF& textureRect, const QVector<QPointF>& triangles,
                             const QTransform& outputToInput, const QTransform& sceneToItem)
{
  QVector<TexturedVertex> vertices;
  vertices.reserve(triangles.size());
  for (const QPointF& point : triangles)
    vertices.append(makeVertex(textureRect, outputToInput.map(point), sceneToItem.map(point)));
  return vertices;
}

} // namespace ShapeGeometry

} // namespace mmp
