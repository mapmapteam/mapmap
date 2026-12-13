/*
 * TestShapeGeometry.cpp
 *
 * Unit tests for the vertices that draw shapes (src/core/ShapeGeometry).
 *
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "TestShapeGeometry.h"
#include "ShapeGeometry.h"
#include "Ellipse.h"
#include <QPolygonF>
#include <QLineF>
#include <algorithm>
#include <cmath>

using namespace mmp;

namespace {

/// Tolerance on positions and texture coordinates, which are floats.
const float EPSILON = 1e-4f;

/// A texture placed at (100, 50) in the source view, 400 × 200 pixels.
const QRectF TEXTURE_RECT(100, 50, 400, 200);

/// Smallest area of a quad that is split, as MM::MESH_SUBDIVISION_MIN_AREA.
const int MIN_AREA = 400;

/// Number of triangles of the fan of an ellipse in these tests.
const int N_ELLIPSE_TRIANGLES = 32;

/// The point read in the texture, (s/q, t/q).
QPointF texturePoint(const TexturedVertex& v)
{
  return QPointF(v.s / v.q, v.t / v.q);
}

/// The position of a vertex.
QPointF position(const TexturedVertex& v)
{
  return QPointF(v.x, v.y);
}

bool near(const QPointF& a, const QPointF& b, qreal epsilon = EPSILON)
{
  return std::fabs(a.x() - b.x()) < epsilon && std::fabs(a.y() - b.y()) < epsilon;
}

/// The texture point of a point of the source view.
QPointF normalized(const QPointF& input)
{
  return QPointF((input.x() - TEXTURE_RECT.x()) / TEXTURE_RECT.width(),
                 (input.y() - TEXTURE_RECT.y()) / TEXTURE_RECT.height());
}

/// A quad whose source is the texture and whose destination is @a output.
QuadCorners quadOnTexture(const QPointF output[QuadCorners::N_CORNERS])
{
  QuadCorners quad;
  quad.input[0] = TEXTURE_RECT.topLeft();
  quad.input[1] = TEXTURE_RECT.topRight();
  quad.input[2] = TEXTURE_RECT.bottomRight();
  quad.input[3] = TEXTURE_RECT.bottomLeft();
  for (int i = 0; i < QuadCorners::N_CORNERS; i++)
    quad.output[i] = output[i];
  return quad;
}

/// Area of the bounding box of the output corners, as MeshTextureGraphicsItem gives it.
float outputArea(const QuadCorners& quad)
{
  QPolygonF polygon;
  for (const QPointF& p : quad.output)
    polygon << p;
  const QRectF box = polygon.boundingRect();
  return box.width() * box.height();
}

/// Area of a convex quad (shoelace formula).
qreal quadArea(const QPointF corners[QuadCorners::N_CORNERS])
{
  qreal twiceArea = 0;
  for (int i = 0; i < QuadCorners::N_CORNERS; i++)
  {
    const QPointF& a = corners[i];
    const QPointF& b = corners[(i + 1) % QuadCorners::N_CORNERS];
    twiceArea += a.x() * b.y() - b.x() * a.y();
  }
  return std::fabs(twiceArea) / 2;
}

/// The point at (u, v) of a quad, between 0 and 1 along each pair of its sides.
QPointF bilinear(const QPointF corners[QuadCorners::N_CORNERS], qreal u, qreal v)
{
  return (1 - u) * (1 - v) * corners[0] + u * (1 - v) * corners[1] +
         u * v * corners[2] + (1 - u) * v * corners[3];
}

/// The point at (u, v) of the two triangles of a quad, corners 0, 1, 2 and corners 0, 2, 3.
QPointF onTriangles(const QPointF corners[QuadCorners::N_CORNERS], qreal u, qreal v)
{
  if (v <= u)
    return corners[0] + u * (corners[1] - corners[0]) + v * (corners[2] - corners[1]);
  return corners[0] + v * (corners[3] - corners[0]) + u * (corners[2] - corners[3]);
}

/// The largest distance between a quad and its two triangles, over a grid of points.
qreal largestTrianglesError(const QPointF corners[QuadCorners::N_CORNERS])
{
  static const int N_STEPS = 8;
  qreal largest = 0;
  for (int i = 0; i <= N_STEPS; i++)
    for (int j = 0; j <= N_STEPS; j++)
    {
      const qreal u = qreal(i) / N_STEPS;
      const qreal v = qreal(j) / N_STEPS;
      largest = std::max(largest, QLineF(bilinear(corners, u, v), onTriangles(corners, u, v)).length());
    }
  return largest;
}

/// A trapezoid narrower at the top: none of its sub-quads is a parallelogram.
const QPointF TRAPEZOID[QuadCorners::N_CORNERS] = {
  QPointF(300, 0), QPointF(500, 0), QPointF(800, 400), QPointF(0, 400)
};

} // namespace

void TestShapeGeometry::rectangleShowsWholeTexture()
{
  const QVector<TexturedVertex> vertices = ShapeGeometry::rectangle(TEXTURE_RECT);
  QCOMPARE(vertices.size(), 6);
  for (const TexturedVertex& v : vertices)
  {
    QCOMPARE(v.q, 1.0f);
    // Each corner of the rectangle reads the matching corner of the texture.
    QVERIFY(near(texturePoint(v), normalized(position(v))));
  }
}

void TestShapeGeometry::triangleMapsSourceToDestination()
{
  const QPointF input[3]  = { QPointF(100, 50), QPointF(500, 50), QPointF(300, 250) };
  const QPointF output[3] = { QPointF(10, 20), QPointF(70, 25), QPointF(40, 90) };
  const QVector<TexturedVertex> vertices = ShapeGeometry::triangle(TEXTURE_RECT, input, output);
  QCOMPARE(vertices.size(), 3);
  for (int i = 0; i < 3; i++)
  {
    QVERIFY(near(position(vertices[i]), output[i]));
    QVERIFY(near(texturePoint(vertices[i]), normalized(input[i])));
  }
  QVERIFY(near(texturePoint(vertices[2]), QPointF(0.5, 1)));
}

void TestShapeGeometry::parallelogramIsNotSplit()
{
  const QPointF output[QuadCorners::N_CORNERS] = {
    QPointF(100, 100), QPointF(500, 150), QPointF(600, 450), QPointF(200, 400)
  };
  const QuadCorners quad = quadOnTexture(output);
  QVector<QuadCorners> subQuads;
  ShapeGeometry::subdivideQuad(quad, outputArea(quad), MIN_AREA, ShapeGeometry::UNLIMITED_DEPTH, subQuads);
  QCOMPARE(subQuads.size(), 1);
}

void TestShapeGeometry::trapezoidIsSplitDownToMinimumArea()
{
  // Large enough to stop the splits before the triangles come close to the quad.
  static const int LARGE_MIN_AREA = 20000;
  const QuadCorners quad = quadOnTexture(TRAPEZOID);
  const float area = outputArea(quad);
  QVector<QuadCorners> subQuads;
  ShapeGeometry::subdivideQuad(quad, area, LARGE_MIN_AREA, ShapeGeometry::UNLIMITED_DEPTH, subQuads);

  // Every split divides the area by four, until it is below the minimum.
  int depth = 0;
  for (float a = area; a >= LARGE_MIN_AREA; a /= 4)
    depth++;
  QCOMPARE(subQuads.size(), int(std::pow(4, depth)));
}

void TestShapeGeometry::depthLimitsSplits()
{
  const QuadCorners quad = quadOnTexture(TRAPEZOID);
  for (int maxDepth = 0; maxDepth <= 3; maxDepth++)
  {
    QVector<QuadCorners> subQuads;
    ShapeGeometry::subdivideQuad(quad, outputArea(quad), MIN_AREA, maxDepth, subQuads);
    QCOMPARE(subQuads.size(), int(std::pow(4, maxDepth)));
  }
}

void TestShapeGeometry::slightlyBentQuadIsSplitAFewTimes()
{
  // A square of 1024 pixels on an output of 1600 x 1200, with its corners moved by hand: the
  // middle of its triangles is 10 pixels away from that of the quad. Three splits bring it
  // to 10 / 64 pixels, below MAX_OUTPUT_ERROR; two would leave 10 / 16 pixels.
  static const int N_EXPECTED_SUB_QUADS = 64;
  QuadCorners quad;
  quad.input[0] = QPointF(0, 0);
  quad.input[1] = QPointF(1024, 0);
  quad.input[2] = QPointF(1024, 1024);
  quad.input[3] = QPointF(0, 1024);
  quad.output[0] = QPointF(-3.39, -4.71);
  quad.output[1] = QPointF(1585.43, -7.95);
  quad.output[2] = QPointF(1617.22, 1192.05);
  quad.output[3] = QPointF(-7.95, 1215.89);
  QVector<QuadCorners> subQuads;
  ShapeGeometry::subdivideQuad(quad, outputArea(quad), MIN_AREA, ShapeGeometry::UNLIMITED_DEPTH, subQuads);
  QCOMPARE(subQuads.size(), N_EXPECTED_SUB_QUADS);
}

void TestShapeGeometry::trianglesStayCloseToTheQuad()
{
  // Bent on the source too, and split without a minimum area.
  QuadCorners quad = quadOnTexture(TRAPEZOID);
  quad.input[2] += QPointF(30, 20);
  QVector<QuadCorners> subQuads;
  ShapeGeometry::subdivideQuad(quad, outputArea(quad), 0, ShapeGeometry::UNLIMITED_DEPTH, subQuads);
  QVERIFY(subQuads.size() > 1);

  // Each sub-quad is a part of the quad: drawn as two triangles, it stays within the tolerances.
  for (const QuadCorners& sub : subQuads)
  {
    QVERIFY(largestTrianglesError(sub.output) <= ShapeGeometry::MAX_OUTPUT_ERROR + EPSILON);
    QVERIFY(largestTrianglesError(sub.input) <= ShapeGeometry::MAX_INPUT_ERROR + EPSILON);
  }
}

void TestShapeGeometry::subQuadsCoverTheQuad()
{
  const QuadCorners quad = quadOnTexture(TRAPEZOID);
  QVector<QuadCorners> subQuads;
  ShapeGeometry::subdivideQuad(quad, outputArea(quad), MIN_AREA, 3, subQuads);

  qreal inputArea = 0;
  qreal outputAreaSum = 0;
  for (const QuadCorners& sub : subQuads)
  {
    inputArea += quadArea(sub.input);
    outputAreaSum += quadArea(sub.output);
  }
  QVERIFY(std::fabs(inputArea - quadArea(quad.input)) < EPSILON * inputArea);
  QVERIFY(std::fabs(outputAreaSum - quadArea(quad.output)) < EPSILON * outputAreaSum);

  // The first sub-quad keeps the first corner, on the source and on the destination.
  QCOMPARE(subQuads.first().input[0], quad.input[0]);
  QCOMPARE(subQuads.first().output[0], quad.output[0]);
}

void TestShapeGeometry::quadIsTwoTriangles()
{
  const QuadCorners quad = quadOnTexture(TRAPEZOID);
  QVector<TexturedVertex> vertices;
  ShapeGeometry::appendQuad(TEXTURE_RECT, quad, vertices);
  QCOMPARE(vertices.size(), 6);

  const int corners[] = { 0, 1, 2, 0, 2, 3 };
  for (int i = 0; i < 6; i++)
  {
    QVERIFY(near(position(vertices[i]), quad.output[corners[i]]));
    QVERIFY(near(texturePoint(vertices[i]), normalized(quad.input[corners[i]])));
  }

  // Appending adds to what is there.
  ShapeGeometry::appendQuad(TEXTURE_RECT, quad, vertices);
  QCOMPARE(vertices.size(), 12);
}

namespace {

/// The texture point read at @a point of the triangle @a a, @a b, @a c, as the graphics card reads it:
/// (s, t, q) interpolated linearly, then divided by q.
QPointF readAt(const QPointF& point, const TexturedVertex& a, const TexturedVertex& b, const TexturedVertex& c)
{
  const QPointF pa = position(a);
  const QPointF pb = position(b);
  const QPointF pc = position(c);
  const qreal area = (pb.x() - pa.x()) * (pc.y() - pa.y()) - (pc.x() - pa.x()) * (pb.y() - pa.y());
  const qreal wb = ((point.x() - pa.x()) * (pc.y() - pa.y()) - (pc.x() - pa.x()) * (point.y() - pa.y())) / area;
  const qreal wc = ((pb.x() - pa.x()) * (point.y() - pa.y()) - (point.x() - pa.x()) * (pb.y() - pa.y())) / area;
  const qreal wa = 1 - wb - wc;
  const qreal s = wa * a.s + wb * b.s + wc * c.s;
  const qreal t = wa * a.t + wb * b.t + wc * c.t;
  const qreal q = wa * a.q + wb * b.q + wc * c.q;
  return QPointF(s / q, t / q);
}

/// The texture point read at @a point of the quad drawn by @a vertices: corners 0, 1, 2, then 0, 2, 3.
QPointF readInQuad(const QPointF& point, const QVector<TexturedVertex>& vertices)
{
  // The first triangle is on the side of the diagonal 0, 2 where corner 1 is.
  const QLineF diagonal(position(vertices[0]), position(vertices[2]));
  auto side = [&](const QPointF& p) {
    const QPointF along = diagonal.p2() - diagonal.p1();
    const QPointF towards = p - diagonal.p1();
    return along.x() * towards.y() - along.y() * towards.x();
  };
  if (side(point) * side(position(vertices[1])) >= 0)
    return readAt(point, vertices[0], vertices[1], vertices[2]);
  return readAt(point, vertices[3], vertices[4], vertices[5]);
}

/// Where the lines a, b and c, d cross.
QPointF crossing(const QPointF& a, const QPointF& b, const QPointF& c, const QPointF& d)
{
  QPointF point;
  QLineF(a, b).intersects(QLineF(c, d), &point);
  return point;
}

} // namespace

void TestShapeGeometry::perspectiveQuadShowsTheMiddleWhereTheDiagonalsCross()
{
  const QuadCorners quad = quadOnTexture(TRAPEZOID);
  QVector<TexturedVertex> vertices;
  QVERIFY(ShapeGeometry::appendPerspectiveQuad(TEXTURE_RECT, quad, vertices));
  QCOMPARE(vertices.size(), 6);

  // Each corner reads the matching corner of the texture.
  const int corners[] = { 0, 1, 2, 0, 2, 3 };
  for (int i = 0; i < 6; i++)
  {
    QVERIFY(near(position(vertices[i]), quad.output[corners[i]]));
    QVERIFY(near(texturePoint(vertices[i]), normalized(quad.input[corners[i]])));
  }

  // The middle of a flat surface shows where its diagonals cross, not halfway between its sides.
  const QPointF middle = crossing(TRAPEZOID[0], TRAPEZOID[2], TRAPEZOID[1], TRAPEZOID[3]);
  QVERIFY(near(readInQuad(middle, vertices), QPointF(0.5, 0.5)));

  // On each side of the diagonal 0, 2, the points just off it read the same place.
  const QPointF onDiagonal = (TRAPEZOID[0] + 3 * TRAPEZOID[2]) / 4;
  const QPointF across(1e-3, 0);
  QVERIFY(near(readAt(onDiagonal - across, vertices[0], vertices[1], vertices[2]),
               readAt(onDiagonal + across, vertices[3], vertices[4], vertices[5]), 1e-3));
}

void TestShapeGeometry::perspectiveQuadKeepsLinesStraight()
{
  const QuadCorners quad = quadOnTexture(TRAPEZOID);
  QVector<TexturedVertex> vertices;
  QVERIFY(ShapeGeometry::appendPerspectiveQuad(TEXTURE_RECT, quad, vertices));

  // The diagonal of the texture from its top right to its bottom left is a straight line of
  // the destination: every point of the diagonal 1, 3 of the destination reads a point on it.
  static const int N_STEPS = 10;
  for (int i = 1; i < N_STEPS; i++)
  {
    const QPointF point = TRAPEZOID[1] + (TRAPEZOID[3] - TRAPEZOID[1]) * (qreal(i) / N_STEPS);
    const QPointF read = readInQuad(point, vertices);
    QVERIFY2(std::fabs(read.x() + read.y() - 1) < EPSILON,
             qPrintable(QString("(%1, %2)").arg(read.x()).arg(read.y())));
  }
}

void TestShapeGeometry::perspectiveQuadRefusesConcaveOrCrossedQuads()
{
  const QPointF concave[QuadCorners::N_CORNERS] = {
    QPointF(0, 0), QPointF(400, 0), QPointF(100, 100), QPointF(0, 400)
  };
  const QPointF crossed[QuadCorners::N_CORNERS] = {
    QPointF(0, 0), QPointF(400, 0), QPointF(0, 400), QPointF(400, 400)
  };
  for (const QPointF* output : { concave, crossed })
  {
    QVERIFY(!ShapeGeometry::isConvexQuad(output));
    QVector<TexturedVertex> vertices;
    QVERIFY(!ShapeGeometry::appendPerspectiveQuad(TEXTURE_RECT, quadOnTexture(output), vertices));
    QVERIFY(vertices.isEmpty());
  }
  QVERIFY(ShapeGeometry::isConvexQuad(TRAPEZOID));
}

void TestShapeGeometry::ellipseIsAFanOfTriangles()
{
  const Ellipse output(QPointF(0, 50), QPointF(100, 0), QPointF(200, 50), QPointF(100, 100));
  const QVector<TexturedVertex> vertices = ShapeGeometry::ellipse(
    TEXTURE_RECT, QTransform(), output.fromUnitCircle(), output.getCenter(), QTransform(),
    N_ELLIPSE_TRIANGLES);
  QCOMPARE(vertices.size(), 3 * N_ELLIPSE_TRIANGLES);

  const QTransform toUnitCircle = output.toUnitCircle();
  for (int i = 0; i < N_ELLIPSE_TRIANGLES; i++)
  {
    // Every triangle starts at the center, and its two other vertices are on the ellipse.
    QVERIFY(near(position(vertices[3*i]), output.getCenter()));
    QVERIFY(std::fabs(QLineF(QPointF(), toUnitCircle.map(position(vertices[3*i + 1]))).length() - 1) < EPSILON);
    // Each triangle starts where the previous one ended.
    if (i > 0)
      QVERIFY(near(position(vertices[3*i + 1]), position(vertices[3*i - 1])));
  }
  // The fan closes.
  QVERIFY(near(position(vertices.last()), position(vertices[1])));

  QVERIFY(ShapeGeometry::ellipse(TEXTURE_RECT, QTransform(), output.fromUnitCircle(), output.getCenter(),
                                 QTransform(), 0).isEmpty());
}

void TestShapeGeometry::ellipseOnItselfShowsTextureAsItIs()
{
  // Same ellipse on the source and on the destination, moved by the item's transform.
  const Ellipse ellipse(QPointF(100, 150), QPointF(300, 50), QPointF(500, 150), QPointF(300, 250));
  const QTransform outputToInput = ellipse.toUnitCircle() * ellipse.fromUnitCircle();
  const QTransform sceneToItem = QTransform::fromTranslate(-10, 20);
  const QVector<TexturedVertex> vertices = ShapeGeometry::ellipse(
    TEXTURE_RECT, outputToInput, ellipse.fromUnitCircle(), ellipse.getCenter(), sceneToItem,
    N_ELLIPSE_TRIANGLES);

  for (const TexturedVertex& v : vertices)
  {
    const QPointF scenePoint = sceneToItem.inverted().map(position(v));
    QVERIFY(near(texturePoint(v), normalized(scenePoint)));
  }
}

void TestShapeGeometry::ellipseFollowsPerspective()
{
  // A circle on the source, an ellipse in perspective (off-center control point) on the destination.
  const Ellipse input(QPointF(200, 150), QPointF(300, 50), QPointF(400, 150), QPointF(300, 250));
  Ellipse output(QPointF(0, 50), QPointF(100, 0), QPointF(200, 50), QPointF(100, 100));
  output.setVertex(0, QPointF(10, 60));
  output.setVertex(1, QPointF(110, 10));
  QVERIFY(output.isValid());

  const QTransform outputToInput = output.toUnitCircle() * input.fromUnitCircle();
  const QVector<TexturedVertex> vertices = ShapeGeometry::ellipse(
    TEXTURE_RECT, outputToInput, output.fromUnitCircle(), output.getCenter(), QTransform(),
    N_ELLIPSE_TRIANGLES);

  // Every vertex reads the point of the source that the homography gives,
  // and the perspective center reads the center of the source circle.
  for (const TexturedVertex& v : vertices)
    QVERIFY(near(texturePoint(v), normalized(outputToInput.map(position(v)))));
  QVERIFY(near(texturePoint(vertices[0]), normalized(input.getCenter())));
}

namespace {

/// Sum of the areas of triangles given three points each.
qreal totalArea(const QVector<QPointF>& triangles)
{
  qreal area = 0;
  for (int i = 0; i + 2 < triangles.size(); i += 3)
  {
    const QPointF& a = triangles.at(i);
    const QPointF& b = triangles.at(i + 1);
    const QPointF& c = triangles.at(i + 2);
    area += std::fabs((b.x() - a.x()) * (c.y() - a.y()) - (c.x() - a.x()) * (b.y() - a.y())) / 2;
  }
  return area;
}

/// The outline of an L, six vertices.
QPolygonF lOutline()
{
  return QPolygonF({ QPointF(0, 0), QPointF(0, 30), QPointF(20, 30),
                     QPointF(20, 20), QPointF(10, 20), QPointF(10, 0) });
}

/// Returns the outline with its vertices in the other order.
QPolygonF reversed(const QPolygonF& outline)
{
  QPolygonF result(outline);
  std::reverse(result.begin(), result.end());
  return result;
}

} // namespace

void TestShapeGeometry::fillTrianglesCoverTheOutline_data()
{
  QTest::addColumn<QPolygonF>("outline");
  QTest::addColumn<qreal>("area");

  const QPolygonF square({ QPointF(0, 0), QPointF(10, 0), QPointF(10, 10), QPointF(0, 10) });
  QTest::newRow("square") << square << qreal(100);
  QTest::newRow("square, other direction") << reversed(square) << qreal(100);
  QTest::newRow("triangle") << QPolygonF({ QPointF(0, 0), QPointF(10, 0), QPointF(0, 10) }) << qreal(50);
  QTest::newRow("concave L") << lOutline() << qreal(400);
  QTest::newRow("concave L, other direction") << reversed(lOutline()) << qreal(400);
  // The outline crosses itself once, making two triangles that meet at (10, 10).
  QTest::newRow("bow tie") << QPolygonF({ QPointF(0, 0), QPointF(20, 20), QPointF(20, 0), QPointF(0, 20) })
                           << qreal(200);
  // A square drawn twice in the same direction: filled once.
  QTest::newRow("loop drawn twice")
      << QPolygonF({ QPointF(0, 0), QPointF(10, 0), QPointF(10, 10), QPointF(0, 10),
                     QPointF(0, 0), QPointF(10, 0), QPointF(10, 10), QPointF(0, 10) })
      << qreal(100);
  // Around a 30 × 30 square, then back around a 10 × 10 square in the other direction,
  // along the same bridge: a hole by the non-zero rule.
  QTest::newRow("hole")
      << QPolygonF({ QPointF(0, 0), QPointF(30, 0), QPointF(30, 30), QPointF(0, 30), QPointF(0, 0),
                     QPointF(10, 10), QPointF(10, 20), QPointF(20, 20), QPointF(20, 10), QPointF(10, 10) })
      << qreal(800);
  // Aligned and repeated vertices, as snapping makes them.
  QTest::newRow("aligned and repeated vertices")
      << QPolygonF({ QPointF(0, 0), QPointF(5, 0), QPointF(5, 0), QPointF(10, 0),
                     QPointF(10, 10), QPointF(10, 10), QPointF(0, 10) })
      << qreal(100);
  // An L drawn in another order: its last side crosses the others.
  QTest::newRow("L in another order")
      << QPolygonF({ QPointF(0, 0), QPointF(10, 0), QPointF(10, 20), QPointF(20, 20),
                     QPointF(20, 30), QPointF(0, 30) })
      << qreal(400);
  // A star of five points, each side crossing two others: the non-zero rule fills its
  // centre too, as Illustrator does.
  QPolygonF star;
  const qreal radius = 100;
  const int nPoints = 5;
  for (int i = 0; i < nPoints; i++)
  {
    const qreal angle = -M_PI / 2 + i * 4 * M_PI / nPoints;
    star << QPointF(radius * std::cos(angle), radius * std::sin(angle));
  }
  // The area of a regular pentagram, filled entirely: the pentagon of its centre and the
  // five triangles of its points.
  const qreal innerRadius = radius * std::cos(2 * M_PI / nPoints) / std::cos(M_PI / nPoints);
  const qreal starArea = nPoints * radius * innerRadius * std::sin(M_PI / nPoints);
  QTest::newRow("star") << star << starArea;
}

void TestShapeGeometry::fillTrianglesCoverTheOutline()
{
  QFETCH(QPolygonF, outline);
  QFETCH(qreal, area);

  const QVector<QPointF> triangles = ShapeGeometry::fillTriangles(outline);
  QCOMPARE(triangles.size() % 3, 0);
  QVERIFY2(std::fabs(totalArea(triangles) - area) < 1e-6 * qMax<qreal>(1, area),
           qPrintable(QString("area %1 instead of %2").arg(totalArea(triangles)).arg(area)));
}

void TestShapeGeometry::fillTrianglesStayInsideTheOutline()
{
  // The centre of each triangle is in the filled part, never in the notch of the L.
  const QPolygonF outline = lOutline();
  const QVector<QPointF> triangles = ShapeGeometry::fillTriangles(outline);
  QVERIFY(!triangles.isEmpty());
  for (int i = 0; i < triangles.size(); i += 3)
  {
    const QPointF centre = (triangles.at(i) + triangles.at(i + 1) + triangles.at(i + 2)) / 3;
    QVERIFY(outline.containsPoint(centre, Qt::WindingFill));
  }
}

void TestShapeGeometry::fillTrianglesOfNothing()
{
  QVERIFY(ShapeGeometry::fillTriangles(QPolygonF()).isEmpty());
  QVERIFY(ShapeGeometry::fillTriangles(QPolygonF({ QPointF(0, 0), QPointF(1, 1) })).isEmpty());
  // Three points on a line, and a loop that goes back along itself.
  QVERIFY(ShapeGeometry::fillTriangles(QPolygonF({ QPointF(0, 0), QPointF(5, 5), QPointF(10, 10) })).isEmpty());
  QCOMPARE(totalArea(ShapeGeometry::fillTriangles(
             QPolygonF({ QPointF(0, 0), QPointF(10, 0), QPointF(10, 10), QPointF(10, 0) }))), qreal(0));
}

void TestShapeGeometry::fitAffineIsExactOnAnAffineImage()
{
  QTransform transform;
  transform.translate(40, -7);
  transform.rotate(30);
  transform.scale(2.5, -0.5);
  const QVector<QPointF> from = lOutline();
  QVector<QPointF> to;
  for (const QPointF& p : from)
    to << transform.map(p);

  const QTransform fitted = ShapeGeometry::fitAffine(from, to);
  for (const QPointF& p : from)
    QVERIFY(QLineF(fitted.map(p), transform.map(p)).length() < 1e-6);
  // Away from the points too.
  QVERIFY(QLineF(fitted.map(QPointF(500, -300)), transform.map(QPointF(500, -300))).length() < 1e-6);
}

void TestShapeGeometry::fitAffineOfAlignedPointsTranslates()
{
  const QVector<QPointF> from { QPointF(0, 0), QPointF(5, 5), QPointF(10, 10) };
  const QVector<QPointF> to { QPointF(3, 1), QPointF(8, 6), QPointF(13, 11) };
  const QTransform fitted = ShapeGeometry::fitAffine(from, to);
  QCOMPARE(fitted.map(QPointF(5, 5)), QPointF(8, 6));
  QVERIFY(ShapeGeometry::fitAffine({}, {}).isIdentity());
}

void TestShapeGeometry::pathReadsTheImageOfEachPoint()
{
  // The input outline is the output outline moved and halved: every point reads the
  // texture at its image.
  QTransform outputToInput;
  outputToInput.translate(200, 100);
  outputToInput.scale(0.5, 0.5);
  QTransform sceneToItem = QTransform::fromTranslate(-10, -20);
  const QVector<QPointF> triangles = ShapeGeometry::fillTriangles(lOutline());

  const QVector<TexturedVertex> vertices = ShapeGeometry::path(TEXTURE_RECT, triangles, outputToInput, sceneToItem);
  QCOMPARE(vertices.size(), triangles.size());
  for (int i = 0; i < vertices.size(); i++)
  {
    const QPointF item = sceneToItem.map(triangles.at(i));
    QVERIFY(std::fabs(vertices.at(i).x - item.x()) < EPSILON);
    QVERIFY(std::fabs(vertices.at(i).y - item.y()) < EPSILON);
    const QPointF input = outputToInput.map(triangles.at(i));
    const QPointF expected((input.x() - TEXTURE_RECT.x()) / TEXTURE_RECT.width(),
                           (input.y() - TEXTURE_RECT.y()) / TEXTURE_RECT.height());
    QVERIFY(QLineF(texturePoint(vertices.at(i)), expected).length() < EPSILON);
  }
}

void TestShapeGeometry::outlineFitsInTheMiddleOfAFrame()
{
  // The L is 20 wide and 30 high: in a frame of 400 × 200, it is 200 high, in the middle.
  const QVector<QPointF> fitted = ShapeGeometry::fitOutlineInRect(lOutline(), TEXTURE_RECT);
  const QRectF bounds = QPolygonF(fitted).boundingRect();
  QVERIFY(QLineF(bounds.center(), TEXTURE_RECT.center()).length() < EPSILON);
  QVERIFY(std::fabs(bounds.height() - TEXTURE_RECT.height()) < EPSILON);
  QVERIFY(std::fabs(bounds.width() - TEXTURE_RECT.height() * 20 / 30) < EPSILON);

  // An outline without height only goes to the middle.
  const QVector<QPointF> flat { QPointF(0, 0), QPointF(10, 0), QPointF(20, 0) };
  const QVector<QPointF> centred = ShapeGeometry::fitOutlineInRect(flat, TEXTURE_RECT);
  QVERIFY(QLineF(centred.at(1), TEXTURE_RECT.center()).length() < EPSILON);
  QVERIFY(std::fabs(centred.at(2).x() - centred.at(0).x() - 20) < EPSILON);
}

void TestShapeGeometry::nearestSideIsFoundWithinTheRadius()
{
  // A square of 100, its last side going up the left.
  const QVector<QPointF> square { {0, 0}, {100, 0}, {100, 100}, {0, 100} };
  const qreal radius = 5;
  QPointF foot;

  QCOMPARE(ShapeGeometry::nearestPathSide(square, {}, {}, QPointF(50, 3), radius, nullptr, &foot), 0);
  QCOMPARE(foot, QPointF(50, 0));
  QCOMPARE(ShapeGeometry::nearestPathSide(square, {}, {}, QPointF(102, 40), radius, nullptr, &foot), 1);
  QCOMPARE(foot, QPointF(100, 40));
  // The side that closes the outline counts.
  QCOMPARE(ShapeGeometry::nearestPathSide(square, {}, {}, QPointF(-4, 70), radius, nullptr, &foot), 3);
  QCOMPARE(foot, QPointF(0, 70));
  // In the middle, and beyond the end of a side, nothing.
  QCOMPARE(ShapeGeometry::nearestPathSide(square, {}, {}, QPointF(50, 50), radius), -1);
  QCOMPARE(ShapeGeometry::nearestPathSide(square, {}, {}, QPointF(110, -4), radius), -1);
  // Near a corner, the nearer of its two sides.
  QCOMPARE(ShapeGeometry::nearestPathSide(square, {}, {}, QPointF(98, 1), radius), 0);
  QCOMPARE(ShapeGeometry::nearestPathSide(QVector<QPointF>(), {}, {}, QPointF(0, 0), radius), -1);
}

namespace {
/// The length of the handles of four curves that draw a circle, as a part of its radius.
const qreal CIRCLE_HANDLE = 0.5522847498;

/// A circle of the given radius around the origin, by four smooth vertices.
void circlePath(qreal radius, QVector<QPointF>& vertices, QVector<QPointF>& handlesIn, QVector<QPointF>& handlesOut)
{
  const qreal k = CIRCLE_HANDLE * radius;
  vertices = { {radius, 0}, {0, radius}, {-radius, 0}, {0, -radius} };
  handlesOut = { {0, k}, {-k, 0}, {0, -k}, {k, 0} };
  handlesIn = { {0, -k}, {k, 0}, {0, k}, {-k, 0} };
}

qreal polygonArea(const QPolygonF& polygon)
{
  qreal twice = 0;
  for (int i = 0; i < polygon.size(); i++)
  {
    const QPointF& a = polygon.at(i);
    const QPointF& b = polygon.at((i + 1) % polygon.size());
    twice += a.x() * b.y() - b.x() * a.y();
  }
  return std::fabs(twice) / 2;
}
}

void TestShapeGeometry::roundPathHasTheAreaOfADisc()
{
  const qreal radius = 300;
  QVector<QPointF> vertices, handlesIn, handlesOut;
  circlePath(radius, vertices, handlesIn, handlesOut);

  const QPolygonF outline = ShapeGeometry::flattenPath(vertices, handlesIn, handlesOut);
  const qreal disc = M_PI * radius * radius;
  QVERIFY2(std::fabs(polygonArea(outline) - disc) < 0.005 * disc,
           qPrintable(QString("area %1 for %2").arg(polygonArea(outline)).arg(disc)));
  // The segments never leave the circle by more than a tenth of a pixel, at their ends or in their
  // middle.
  for (int i = 0; i < outline.size(); i++)
  {
    const QPointF a = outline.at(i);
    const QPointF middle = (a + outline.at((i + 1) % outline.size())) / 2;
    QVERIFY(std::fabs(QLineF(QPointF(), a).length() - radius) < 0.1);
    QVERIFY(std::fabs(QLineF(QPointF(), middle).length() - radius) < 0.1);
  }

  // Its triangles fill the same area.
  qreal filled = 0;
  const QVector<QPointF> triangles = ShapeGeometry::fillTriangles(outline);
  for (int i = 0; i + 2 < triangles.size(); i += 3)
    filled += polygonArea(QPolygonF({ triangles.at(i), triangles.at(i + 1), triangles.at(i + 2) }));
  QVERIFY(std::fabs(filled - polygonArea(outline)) < 1e-6 * disc);
}

void TestShapeGeometry::straightSideAddsNoPoint()
{
  // A square whose top side only is curved: the outline keeps its three other corners only.
  const QVector<QPointF> square { {0, 0}, {100, 0}, {100, 100}, {0, 100} };
  QCOMPARE(ShapeGeometry::flattenPath(square, {}, {}), QPolygonF(square));

  const QVector<QPointF> handlesOut { {30, -30}, {}, {}, {} };
  const QPolygonF outline = ShapeGeometry::flattenPath(square, {}, handlesOut);
  QVERIFY(outline.size() > square.size());
  QCOMPARE(outline.at(0), square.at(0));
  QCOMPARE(outline.at(outline.size() - 3), square.at(1));
  QCOMPARE(outline.at(outline.size() - 2), square.at(2));
  QCOMPARE(outline.at(outline.size() - 1), square.at(3));
}

void TestShapeGeometry::splitKeepsTheCurve()
{
  QVector<QPointF> vertices, handlesIn, handlesOut;
  circlePath(100, vertices, handlesIn, handlesOut);

  const qreal t = 0.3;
  const ShapeGeometry::PathSide before = ShapeGeometry::pathSide(vertices, handlesIn, handlesOut, 0);
  const ShapeGeometry::PathSplit split = ShapeGeometry::splitPathSide(vertices, handlesIn, handlesOut, 0, t);
  QVERIFY(QLineF(split.point, before.at(t)).length() < 1e-9);

  // The two halves draw the same curve as the side.
  vertices.insert(1, split.point);
  handlesIn.insert(1, split.handleIn);
  handlesOut.insert(1, split.handleOut);
  handlesOut[0] = split.startOut;
  handlesIn[2] = split.endIn;
  const ShapeGeometry::PathSide first = ShapeGeometry::pathSide(vertices, handlesIn, handlesOut, 0);
  const ShapeGeometry::PathSide second = ShapeGeometry::pathSide(vertices, handlesIn, handlesOut, 1);
  for (qreal u : { 0.1, 0.5, 0.9 })
  {
    QVERIFY(QLineF(first.at(u), before.at(u * t)).length() < 1e-9);
    QVERIFY(QLineF(second.at(u), before.at(t + u * (1 - t))).length() < 1e-9);
  }

  // A straight side gets a corner, its ends keep their handles.
  const QVector<QPointF> square { {0, 0}, {100, 0}, {100, 100}, {0, 100} };
  const ShapeGeometry::PathSplit straight = ShapeGeometry::splitPathSide(square, {}, {}, 1, 0.25);
  QCOMPARE(straight.point, QPointF(100, 25));
  QCOMPARE(straight.handleIn, QPointF());
  QCOMPARE(straight.handleOut, QPointF());
}

void TestShapeGeometry::nearestPathSideFollowsTheCurve()
{
  QVector<QPointF> vertices, handlesIn, handlesOut;
  circlePath(100, vertices, handlesIn, handlesOut);

  // On the bulge of the first quarter, far from the straight line between its ends.
  const QPointF onCurve(100 * std::cos(M_PI / 4), 100 * std::sin(M_PI / 4));
  qreal t = -1;
  QPointF foot;
  QCOMPARE(ShapeGeometry::nearestPathSide(vertices, handlesIn, handlesOut, onCurve + QPointF(2, 2), 5, &t, &foot), 0);
  QVERIFY(std::fabs(t - 0.5) < 0.02);
  QVERIFY(QLineF(foot, onCurve).length() < 0.5);
  // The middle of the straight line between the ends is far from the curve.
  QCOMPARE(ShapeGeometry::nearestPathSide(vertices, handlesIn, handlesOut, QPointF(50, 50), 5), -1);
}

void TestShapeGeometry::smoothHandleIsParallelToTheNeighbours()
{
  QCOMPARE(ShapeGeometry::smoothHandle(QPointF(0, 0), QPointF(60, 0)), QPointF(10, 0));
  QCOMPARE(ShapeGeometry::smoothHandle(QPointF(0, 60), QPointF(0, 0)), QPointF(0, -10));
}
