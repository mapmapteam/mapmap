/*
 * TestShape.cpp
 *
 * (c) 2026 Alexandre Quessy
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "TestShape.h"

#include "Quad.h"
#include "Triangle.h"
#include "Ellipse.h"
#include "Mesh.h"
#include "Path.h"
#include "ShapeHandles.h"
#include "PathDrawing.h"

#include <algorithm>
#include <cmath>

using namespace mmp;

namespace {
// A unit-ish axis-aligned square from (0,0) to (2,2).
Quad makeSquare()
{
  return Quad(QPointF(0, 0), QPointF(2, 0), QPointF(2, 2), QPointF(0, 2));
}

bool fuzzyPoint(const QPointF& a, const QPointF& b)
{
  return qFuzzyCompare(a.x(), b.x()) && qFuzzyCompare(a.y(), b.y());
}

bool nearPoint(const QPointF& a, const QPointF& b, qreal eps=1e-6)
{
  return QLineF(a, b).length() < eps;
}

// Axis-aligned ellipse centered at (10,20) with radii 4 and 2, with center control.
Ellipse makeEllipse()
{
  return Ellipse(QPointF(6, 20), QPointF(10, 18), QPointF(14, 20), QPointF(10, 22));
}

// Intersection of lines (a,b) and (c,d).
QPointF intersect(const QPointF& a, const QPointF& b, const QPointF& c, const QPointF& d)
{
  QPointF p;
  QLineF(a, b).intersects(QLineF(c, d), &p);
  return p;
}

// A non-square rectangle from (0,0) to (4,2), corners in drawing order:
// top-left, top-right, bottom-right, bottom-left.
Quad makeRectangle()
{
  return Quad(QPointF(0, 0), QPointF(4, 0), QPointF(4, 2), QPointF(0, 2));
}

bool sameVertices(const MShape& shape, const QVector<QPointF>& expected)
{
  if (shape.nVertices() != expected.size())
    return false;
  for (int i = 0; i < expected.size(); ++i)
    if (!nearPoint(shape.getVertex(i), expected.at(i)))
      return false;
  return true;
}
}

void TestShape::verticesAccessors()
{
  // Triangle has 3 vertices and (size <= 3) so setVertex does not constrain.
  Triangle tri(QPointF(0, 0), QPointF(4, 0), QPointF(0, 3));
  QCOMPARE(tri.nVertices(), 3);
  QVERIFY(fuzzyPoint(tri.getVertex(1), QPointF(4, 0)));

  tri.setVertex(0, QPointF(1, 1));
  QVERIFY(fuzzyPoint(tri.getVertex(0), QPointF(1, 1)));

  // setVertices replaces the whole set (deep copy).
  QVector<QPointF> newVerts{ QPointF(5, 5), QPointF(6, 6), QPointF(7, 7) };
  tri.setVertices(newVerts);
  QCOMPARE(tri.nVertices(), 3);
  QVERIFY(fuzzyPoint(tri.getVertex(2), QPointF(7, 7)));
}

void TestShape::getCenter()
{
  Quad square = makeSquare();
  QVERIFY(fuzzyPoint(square.getCenter(), QPointF(1, 1)));
}

void TestShape::includesPoint()
{
  Quad square = makeSquare();
  QVERIFY(square.includesPoint(QPointF(1, 1)));
  QVERIFY(square.includesPoint(QPointF(0.5, 1.5)));
  QVERIFY(!square.includesPoint(QPointF(3, 3)));
  QVERIFY(!square.includesPoint(QPointF(-1, -1)));
}

void TestShape::translate()
{
  Quad square = makeSquare();
  square.translate(QPointF(1, 1));

  QVERIFY(fuzzyPoint(square.getVertex(0), QPointF(1, 1)));
  QVERIFY(fuzzyPoint(square.getVertex(2), QPointF(3, 3)));
  QVERIFY(fuzzyPoint(square.getCenter(), QPointF(2, 2)));
}

void TestShape::applyTransform()
{
  Quad square = makeSquare();

  QTransform t;
  t.translate(5, 0);
  square.applyTransform(t);

  QVERIFY(fuzzyPoint(square.getVertex(0), QPointF(5, 0)));
  QVERIFY(fuzzyPoint(square.getVertex(1), QPointF(7, 0)));
}

void TestShape::polygonRoundTrip()
{
  Quad square = makeSquare();

  QPolygonF poly = square.toPolygon();
  QCOMPARE(poly.size(), 4);
  QVERIFY(fuzzyPoint(poly.at(2), QPointF(2, 2)));

  // Shift every point and feed it back; the shape must reflect the change.
  QPolygonF shifted = poly.translated(10, 10);
  square.fromPolygon(shifted);
  QVERIFY(fuzzyPoint(square.getVertex(0), QPointF(10, 10)));
  QVERIFY(fuzzyPoint(square.getCenter(), QPointF(11, 11)));
}

void TestShape::ellipseAffineCenter()
{
  Ellipse ellipse = makeEllipse();
  QVERIFY(ellipse.isValid());
  QVERIFY(nearPoint(ellipse.getCenter(), QPointF(10, 20)));
  QVERIFY(nearPoint(ellipse.getVertex(4), QPointF(10, 20)));

  // Quarter points of the unit circle map onto vertices 0-3.
  QTransform t = ellipse.fromUnitCircle();
  QVERIFY(nearPoint(t.map(QPointF(-1, 0)), ellipse.getVertex(0)));
  QVERIFY(nearPoint(t.map(QPointF(0, -1)), ellipse.getVertex(1)));
  QVERIFY(nearPoint(t.map(QPointF(1, 0)),  ellipse.getVertex(2)));
  QVERIFY(nearPoint(t.map(QPointF(0, 1)),  ellipse.getVertex(3)));

  QVERIFY(ellipse.includesPoint(10, 20));
  QVERIFY(ellipse.includesPoint(13, 20));
  QVERIFY(!ellipse.includesPoint(10, 23));
}

void TestShape::ellipseAxisModeConstrainsVertices()
{
  Ellipse ellipse = makeEllipse();
  ellipse.setPerspective(false);

  // Vertex 1 gets projected back onto the vertical axis; vertex 3 mirrors it.
  ellipse.setVertex(1, QPointF(12, 17));
  QVERIFY(nearPoint(ellipse.getVertex(1), QPointF(10, 17)));
  QVERIFY(nearPoint(ellipse.getVertex(3), QPointF(10, 23)));
  QVERIFY(nearPoint(ellipse.getVertex(4), QPointF(10, 20)));
}

void TestShape::ellipsePerspectiveVerticesAreFree()
{
  Ellipse ellipse = makeEllipse();
  QVERIFY(ellipse.isPerspective());

  // Squash the top half: vertex 1 moves closer to the horizontal axis and sideways.
  ellipse.setVertex(1, QPointF(11, 19));
  QVERIFY(nearPoint(ellipse.getVertex(1), QPointF(11, 19)));
  QVERIFY(nearPoint(ellipse.getVertex(3), QPointF(10, 22)));
  QVERIFY(ellipse.isValid());

  // Perspective center lies at the intersection of chords 0-2 and 1-3.
  QPointF expected = intersect(ellipse.getVertex(0), ellipse.getVertex(2),
                               ellipse.getVertex(1), ellipse.getVertex(3));
  QVERIFY(nearPoint(ellipse.getCenter(), expected));
  QVERIFY(nearPoint(ellipse.getVertex(4), expected));

  // Switching off perspective brings back an axis-aligned ellipse.
  ellipse.setPerspective(false);
  QVERIFY(nearPoint(ellipse.getVertex(1), QPointF(10, 19)));
  QVERIFY(nearPoint(ellipse.getVertex(3), QPointF(10, 21)));
}

void TestShape::ellipsePerspectiveContour()
{
  Ellipse ellipse = makeEllipse();
  ellipse.setVertex(0, QPointF(7, 21));
  ellipse.setVertex(1, QPointF(11, 19));
  QVERIFY(ellipse.isValid());

  // Contour passes through all four control points...
  QPolygonF contour = ellipse.toPolygon(4);
  QCOMPARE(contour.size(), 4);
  QVERIFY(nearPoint(contour.at(0), ellipse.getVertex(2)));
  QVERIFY(nearPoint(contour.at(1), ellipse.getVertex(3)));
  QVERIFY(nearPoint(contour.at(2), ellipse.getVertex(0)));
  QVERIFY(nearPoint(contour.at(3), ellipse.getVertex(1)));

  // ... and every contour point satisfies a single conic equation (fit on 5 points, check others).
  QPolygonF points = ellipse.toPolygon(64);
  QTransform toUnit = ellipse.toUnitCircle();
  for (const QPointF& p : points)
    QVERIFY(qAbs(QVector2D(toUnit.map(p)).length() - 1) < 1e-6);

  QVERIFY(ellipse.includesPoint(ellipse.getCenter()));
}

void TestShape::ellipseRejectsInvalidPerspective()
{
  Ellipse ellipse = makeEllipse();

  // Pulling vertex 3 very far would turn the circle's image into a hyperbola.
  ellipse.setVertex(3, QPointF(10, 1000));
  QVERIFY(ellipse.isValid());
  QVERIFY(ellipse.getVertex(3).y() > 22);
  QVERIFY(ellipse.getVertex(3).y() < 1000);

  // Crossing vertices (wrong cyclic order) is not allowed either.
  Ellipse other = makeEllipse();
  other.setVertex(1, QPointF(10, 30));
  QVERIFY(other.isValid());
  QVERIFY(other.getVertex(1).y() < 22);
}

void TestShape::ellipseCenterDragTranslates()
{
  // Without perspective the center stays in the middle: dragging it moves the whole shape.
  Ellipse ellipse = makeEllipse();
  ellipse.setPerspective(false);
  QPointF center = ellipse.getCenter();
  QVector<QPointF> before = ellipse.getVertices();

  ellipse.setVertex(4, center + QPointF(3, -2));
  for (int i=0; i<5; i++)
    QVERIFY(nearPoint(ellipse.getVertex(i), before[i] + QPointF(3, -2)));
}

void TestShape::ellipseCenterDragTiltsInPerspective()
{
  Ellipse ellipse = makeEllipse();
  ellipse.setVertex(1, QPointF(11, 19));
  const QTransform toUnitBefore = ellipse.toUnitCircle();
  const QPointF target = ellipse.getCenter() + QPointF(1.5, 0.5);

  ellipse.setVertex(4, target);
  QVERIFY(ellipse.isValid());

  // The center goes where it is asked to...
  QVERIFY(nearPoint(ellipse.getCenter(), target));
  QVERIFY(nearPoint(ellipse.getVertex(4), target));

  // ... the contour stays where it was...
  for (const QPointF& p : ellipse.toPolygon(64))
    QVERIFY(qAbs(QVector2D(toUnitBefore.map(p)).length() - 1) < 1e-6);

  // ... and the axes still cross at the center.
  QVERIFY(nearPoint(intersect(ellipse.getVertex(0), ellipse.getVertex(2),
                              ellipse.getVertex(1), ellipse.getVertex(3)), target));

  // Dragging the center straight back brings the vertices back.
  Ellipse reference = makeEllipse();
  reference.setVertex(1, QPointF(11, 19));
  ellipse.setVertex(4, reference.getCenter());
  for (int i=0; i<5; i++)
    QVERIFY(nearPoint(ellipse.getVertex(i), reference.getVertex(i)));
}

void TestShape::ellipseCenterStaysInsideContour()
{
  Ellipse ellipse = makeEllipse();
  const QTransform toUnitBefore = ellipse.toUnitCircle();

  // Far outside the ellipse: the center stops before the contour.
  ellipse.setVertex(4, QPointF(1000, 20));
  QVERIFY(ellipse.isValid());
  QVERIFY(ellipse.getCenter().x() > 10);
  QVERIFY(ellipse.getCenter().x() < 14);
  QVERIFY(nearPoint(ellipse.getCenter(), QPointF(ellipse.getCenter().x(), 20)));
  for (const QPointF& p : ellipse.toPolygon(64))
    QVERIFY(qAbs(QVector2D(toUnitBefore.map(p)).length() - 1) < 1e-6);
}

namespace {
// A drag of the center of an ellipse with the mouse, as the canvas does it: every
// position of the pointer is applied to the shape as it was when the drag started.
void dragCenterFrom(const Ellipse& grabbed, Ellipse& ellipse, const QVector<QPointF>& path)
{
  for (const QPointF& p : path)
  {
    ellipse.copyFrom(grabbed);
    ellipse.setVertex(4, p);
  }
}

// Points on a circle around a center, starting and ending at center + (radius, 0).
QVector<QPointF> circlePath(const QPointF& center, qreal radius, int nSteps)
{
  QVector<QPointF> path;
  for (int k=1; k<=nSteps; k++)
  {
    const qreal angle = 2 * M_PI * k / nSteps;
    path.append(center + radius * QPointF(std::cos(angle), std::sin(angle)));
  }
  return path;
}
}

void TestShape::ellipseCenterDragFromGrabbedShapeIsPathIndependent()
{
  const qreal radius = 1.5;
  const int nSteps = 64;

  Ellipse grabbed = makeEllipse();
  grabbed.setVertex(1, QPointF(11, 19));
  const QPointF start = grabbed.getCenter() + QPointF(radius, 0);
  grabbed.setVertex(4, start);
  QVERIFY(grabbed.isValid());

  // Going round in a circle and back to where the drag started gives back the
  // same points: they do not turn around the contour.
  Ellipse ellipse;
  ellipse.copyFrom(grabbed);
  dragCenterFrom(grabbed, ellipse, circlePath(grabbed.getCenter() - QPointF(radius, 0), radius, nSteps));
  QVERIFY(nearPoint(ellipse.getCenter(), start));
  for (int i=0; i<5; i++)
    QVERIFY(nearPoint(ellipse.getVertex(i), grabbed.getVertex(i)));

  // Two different paths to the same point give the same shape.
  const QPointF target = start + QPointF(-2, 0.5);
  Ellipse direct;
  direct.copyFrom(grabbed);
  dragCenterFrom(grabbed, direct, { target });
  Ellipse roundabout;
  roundabout.copyFrom(grabbed);
  QVector<QPointF> path = circlePath(start - QPointF(radius, 0), radius, nSteps);
  path.append(target);
  dragCenterFrom(grabbed, roundabout, path);
  for (int i=0; i<5; i++)
    QVERIFY(nearPoint(roundabout.getVertex(i), direct.getVertex(i)));

}

void TestShape::ellipseResetsOffCenterControl()
{
  // Old projects stored a free center control point: it now gets recomputed.
  Ellipse ellipse(QPointF(6, 20), QPointF(10, 18), QPointF(14, 20), QPointF(10, 22), QPointF(12, 21));
  QVERIFY(nearPoint(ellipse.getVertex(4), QPointF(10, 20)));
}

void TestShape::flipTwiceRestoresShape()
{
  const Quad original = makeRectangle();
  for (MShape::FlipDirection d : { MShape::Horizontal, MShape::Vertical })
  {
    Quad shape = makeRectangle();
    shape.applyTransform(shape.flipTransform(d));
    QVERIFY(!sameVertices(shape, original.getVertices()));
    shape.applyTransform(shape.flipTransform(d));
    QVERIFY(sameVertices(shape, original.getVertices()));

    Quad image = makeRectangle();
    image.applyTransform(image.imageFlipTransform(d));
    image.applyTransform(image.imageFlipTransform(d));
    QVERIFY(sameVertices(image, original.getVertices()));
  }
}

void TestShape::rotateShapeTurnsOutline()
{
  // In the output view, a quarter turn turns the outline itself:
  // a 4 x 2 rectangle becomes 2 x 4, around the same center.
  Quad shape = makeRectangle();
  shape.applyTransform(shape.rotateTransform(MShape::Rotate90CW));

  const QRectF bounds = shape.getBoundingRect();
  QVERIFY(qAbs(bounds.width() - 2) < 1e-9);
  QVERIFY(qAbs(bounds.height() - 4) < 1e-9);
  QVERIFY(nearPoint(bounds.center(), QPointF(2, 1)));
  // Clockwise on screen (y down): the top-left corner goes to the top-right.
  QVERIFY(nearPoint(shape.getVertex(0), QPointF(3, -1)));
}

void TestShape::rotateFullTurnRestoresShape()
{
  const Quad original = makeRectangle();

  Quad shape = makeRectangle();
  for (int i = 0; i < 4; ++i)
    shape.applyTransform(shape.rotateTransform(MShape::Rotate90CW));
  QVERIFY(sameVertices(shape, original.getVertices()));

  Quad image = makeRectangle();
  for (int i = 0; i < 4; ++i)
    image.applyTransform(image.imageRotateTransform(MShape::Rotate90CW));
  QVERIFY(sameVertices(image, original.getVertices()));

  Quad back = makeRectangle();
  back.applyTransform(back.imageRotateTransform(MShape::Rotate90CW));
  back.applyTransform(back.imageRotateTransform(MShape::Rotate90CCW));
  QVERIFY(sameVertices(back, original.getVertices()));

  Quad half = makeRectangle();
  half.applyTransform(half.imageRotateTransform(MShape::Rotate180));
  half.applyTransform(half.imageRotateTransform(MShape::Rotate180));
  QVERIFY(sameVertices(half, original.getVertices()));
}

void TestShape::imageFlipKeepsOutline()
{
  // Flipping the picked region swaps which corner of the image each output
  // corner shows; the outline in the input view does not move.
  Quad image = makeRectangle();
  image.applyTransform(image.imageFlipTransform(MShape::Horizontal));
  QVERIFY(sameVertices(image, { QPointF(4, 0), QPointF(0, 0), QPointF(0, 2), QPointF(4, 2) }));

  Quad vertical = makeRectangle();
  vertical.applyTransform(vertical.imageFlipTransform(MShape::Vertical));
  QVERIFY(sameVertices(vertical, { QPointF(0, 2), QPointF(4, 2), QPointF(4, 0), QPointF(0, 0) }));
}

void TestShape::imageRotateKeepsOutline()
{
  // Turning the image clockwise: the output's top-left corner must now show
  // the image's bottom-left corner, and so on around. The input outline stays
  // the same 4 x 2 rectangle (it is not squashed into 2 x 4).
  Quad cw = makeRectangle();
  cw.applyTransform(cw.imageRotateTransform(MShape::Rotate90CW));
  QVERIFY(sameVertices(cw, { QPointF(0, 2), QPointF(0, 0), QPointF(4, 0), QPointF(4, 2) }));

  Quad ccw = makeRectangle();
  ccw.applyTransform(ccw.imageRotateTransform(MShape::Rotate90CCW));
  QVERIFY(sameVertices(ccw, { QPointF(4, 0), QPointF(4, 2), QPointF(0, 2), QPointF(0, 0) }));

  Quad half = makeRectangle();
  half.applyTransform(half.imageRotateTransform(MShape::Rotate180));
  QVERIFY(sameVertices(half, { QPointF(4, 2), QPointF(0, 2), QPointF(0, 0), QPointF(4, 0) }));
}

void TestShape::imageOrientationsAreAllDistinct()
{
  // The eight orientations of an image (four quarter turns, each with or
  // without a mirror) must each keep the outline and be different from one
  // another: no two combinations of commands may collapse to the same result
  // unless they really are the same orientation.
  const QVector<QPointF> corners = makeRectangle().getVertices();
  QList<QVector<QPointF>> seen;

  for (bool mirrored : { false, true })
  {
    for (int quarterTurns = 0; quarterTurns < 4; ++quarterTurns)
    {
      Quad image = makeRectangle();
      if (mirrored)
        image.applyTransform(image.imageFlipTransform(MShape::Horizontal));
      for (int i = 0; i < quarterTurns; ++i)
        image.applyTransform(image.imageRotateTransform(MShape::Rotate90CW));

      // Outline kept: every vertex is still one of the four corners.
      for (const QPointF& v : image.getVertices())
      {
        bool isCorner = false;
        for (const QPointF& c : corners)
          isCorner |= nearPoint(v, c);
        QVERIFY2(isCorner, "image orientation moved the input outline");
      }

      for (const QVector<QPointF>& other : seen)
      {
        Quad tmp(other.at(0), other.at(1), other.at(2), other.at(3));
        QVERIFY2(!sameVertices(tmp, image.getVertices()), "two orientations collapsed into one");
      }
      seen.append(image.getVertices());
    }
  }
  QCOMPARE(seen.size(), 8);

  // Flipping both ways is the same as a half turn.
  Quad both = makeRectangle();
  both.applyTransform(both.imageFlipTransform(MShape::Horizontal));
  both.applyTransform(both.imageFlipTransform(MShape::Vertical));
  Quad half = makeRectangle();
  half.applyTransform(half.imageRotateTransform(MShape::Rotate180));
  QVERIFY(sameVertices(both, half.getVertices()));
}

void TestShape::degenerateShapeHasFallbackDirection()
{
  Quad point(QPointF(5, 5), QPointF(5, 5), QPointF(5, 5), QPointF(5, 5));
  QVERIFY(nearPoint(handleAnchor(point).outward, QPointF(1, 0)));
  QVERIFY(nearPoint(handleAnchor(point).along, QPointF(0, 1)));
  QVERIFY(nearPoint(handlePosition(point, 28), QPointF(33, 5)));
}

namespace {
// A point at distance 10 from the origin, at the given angle (clockwise on screen).
QPointF pointAtDegrees(qreal degrees)
{
  return QPointF(10 * std::cos(qDegreesToRadians(degrees)), 10 * std::sin(qDegreesToRadians(degrees)));
}
}

void TestShape::rotateDragQuarterTurn()
{
  HandleDrag drag(QPointF(0, 0), QPointF(10, 0), HandleMode::Rotate);
  drag.moveTo(QPointF(0, 10), false);
  QCOMPARE(drag.rotation(), 90.0);
  QVERIFY(nearPoint(drag.transform().map(QPointF(10, 0)), QPointF(0, 10)));
}

void TestShape::rotateDragSteps()
{
  HandleDrag drag(QPointF(0, 0), QPointF(10, 0), HandleMode::Rotate);
  drag.setStepped(true);
  drag.moveTo(pointAtDegrees(20), false);
  QCOMPARE(drag.rotation(), 15.0);
  drag.moveTo(pointAtDegrees(25), false);
  QCOMPARE(drag.rotation(), 30.0);
}

void TestShape::rotateDragFine()
{
  HandleDrag drag(QPointF(0, 0), QPointF(10, 0), HandleMode::Rotate);
  drag.moveTo(QPointF(0, 10), true);
  QCOMPARE(drag.rotation(), 9.0);
}

void TestShape::fineToggleMidDragDoesNotJump()
{
  HandleDrag drag(QPointF(0, 0), QPointF(10, 0), HandleMode::Rotate);
  drag.moveTo(QPointF(10, 10), false); // 45 degrees
  drag.moveTo(QPointF(10, 10), true);  // Ctrl pressed, pointer still
  QCOMPARE(drag.rotation(), 45.0);
  drag.moveTo(QPointF(0, 10), true);   // 45 degrees more, at a tenth
  QCOMPARE(drag.rotation(), 49.5);
}

void TestShape::rotationAccumulatesPastHalfTurn()
{
  HandleDrag drag(QPointF(0, 0), QPointF(10, 0), HandleMode::Rotate);
  for (const QPointF& p : { QPointF(0, 10), QPointF(-10, 0), QPointF(0, -10), QPointF(10, 0) })
    drag.moveTo(p, false);
  QCOMPARE(drag.rotation(), 360.0);
}

void TestShape::dragThroughCenterIsIgnored()
{
  HandleDrag drag(QPointF(0, 0), QPointF(10, 0), HandleMode::Scale);
  drag.moveTo(QPointF(0, 0), false);
  QCOMPARE(drag.scale(), 1.0);
  drag.moveTo(QPointF(20, 0), false);
  QCOMPARE(drag.scale(), 2.0);
}

void TestShape::scaleDrag()
{
  HandleDrag drag(QPointF(0, 0), QPointF(10, 0), HandleMode::Scale);
  drag.moveTo(QPointF(20, 0), false);
  QCOMPARE(drag.scale(), 2.0);
  QVERIFY(nearPoint(drag.transform().map(QPointF(10, 0)), QPointF(20, 0)));
  drag.moveTo(QPointF(0, 15), false); // only the distance to the center counts
  QCOMPARE(drag.scale(), 1.5);
  QCOMPARE(drag.rotation(), 0.0);
}

void TestShape::scaleDragSteps()
{
  HandleDrag drag(QPointF(0, 0), QPointF(10, 0), HandleMode::Scale);
  drag.setStepped(true);
  drag.moveTo(QPointF(12.3, 0), false);
  QCOMPARE(drag.scale(), 1.2);
  drag.moveTo(QPointF(12.7, 0), false);
  QCOMPARE(drag.scale(), 1.3);
}

void TestShape::scaleDragFine()
{
  HandleDrag drag(QPointF(0, 0), QPointF(10, 0), HandleMode::Scale);
  drag.moveTo(QPointF(20, 0), true);
  QVERIFY(qFuzzyCompare(drag.scale(), std::pow(2.0, 0.1)));
}

void TestShape::scaleNeverBelowMinimum()
{
  HandleDrag drag(QPointF(0, 0), QPointF(10, 0), HandleMode::Scale);
  drag.moveTo(QPointF(0.01, 0), false);
  QCOMPARE(drag.scale(), HandleDrag::MIN_SCALE);
  drag.setStepped(true);
  QCOMPARE(drag.scale(), HandleDrag::MIN_SCALE);
}

void TestShape::freeDragKeepsHandleUnderPointer()
{
  HandleDrag drag(QPointF(0, 0), QPointF(10, 0), HandleMode::Free);
  drag.moveTo(QPointF(0, 20), false);
  QCOMPARE(drag.rotation(), 90.0);
  QCOMPARE(drag.scale(), 2.0);
  QVERIFY(nearPoint(drag.transform().map(QPointF(10, 0)), QPointF(0, 20)));
}

void TestShape::freeDragSteps()
{
  HandleDrag drag(QPointF(0, 0), QPointF(10, 0), HandleMode::Free);
  drag.setStepped(true);
  drag.moveTo(12.3 * pointAtDegrees(20) / 10, false);
  QCOMPARE(drag.rotation(), 15.0);
  QCOMPARE(drag.scale(), 1.2);
}

void TestShape::switchingModeMidDragDoesNotJump()
{
  HandleDrag drag(QPointF(0, 0), QPointF(10, 0), HandleMode::Free);
  drag.moveTo(QPointF(0, 20), false);   // 90 degrees, x2
  drag.setMode(HandleMode::Rotate);
  drag.moveTo(QPointF(-20, 0), false);  // turns on, size kept
  QCOMPARE(drag.rotation(), 180.0);
  QCOMPARE(drag.scale(), 2.0);
  drag.setMode(HandleMode::Scale);
  drag.moveTo(QPointF(-30, 0), false);  // grows, angle kept
  QCOMPARE(drag.rotation(), 180.0);
  QCOMPARE(drag.scale(), 3.0);
}

void TestShape::nextModeCycles()
{
  QCOMPARE(nextHandleMode(HandleMode::Free), HandleMode::Rotate);
  QCOMPARE(nextHandleMode(HandleMode::Rotate), HandleMode::Scale);
  QCOMPARE(nextHandleMode(HandleMode::Scale), HandleMode::Free);
}

void TestShape::shiftRoundsOnlyWhatTheModeChanges()
{
  HandleDrag drag(QPointF(0, 0), QPointF(10, 0), HandleMode::Free);
  drag.moveTo(QPointF(12.34, 0), false); // scale 1.234
  drag.setMode(HandleMode::Rotate);
  drag.setStepped(true);
  drag.moveTo(12.34 * pointAtDegrees(20) / 10, false);
  QCOMPARE(drag.rotation(), 15.0);
  QCOMPARE(drag.scale(), 1.234);
}

void TestShape::frozenValueKeepsShownValue()
{
  HandleDrag drag(QPointF(0, 0), QPointF(10, 0), HandleMode::Free);
  drag.setStepped(true);
  drag.moveTo(12.3 * pointAtDegrees(20) / 10, false); // shown: 15 degrees, x1.2
  drag.setMode(HandleMode::Rotate);                    // the size freezes at 1.2
  drag.setStepped(false);
  QCOMPARE(drag.scale(), 1.2);
}

void TestShape::singleHandleAnchors()
{
  Quad rect(QPointF(0, 0), QPointF(40, 0), QPointF(40, 20), QPointF(0, 20));
  QVERIFY(nearPoint(handleAnchor(rect).point, QPointF(40, 10)));
  QVERIFY(nearPoint(handleAnchor(rect).outward, QPointF(1, 0)));
  QVERIFY(nearPoint(handleAnchor(rect).along, QPointF(0, 1)));
  QVERIFY(!handleAnchor(rect).isMirrored());

  Triangle tri(QPointF(0, 30), QPointF(40, 30), QPointF(20, 0));
  const qreal a = 30 / std::hypot(30.0, 20.0);
  const qreal b = 20 / std::hypot(30.0, 20.0);
  QVERIFY(nearPoint(handleAnchor(tri).point, QPointF(30, 15)));
  QVERIFY(nearPoint(handleAnchor(tri).outward, QPointF(a, -b)));
  QVERIFY(nearPoint(handleAnchor(tri).along, QPointF(b, a)));
  QVERIFY(!handleAnchor(tri).isMirrored());

  Mesh mesh(QPointF(0, 0), QPointF(40, 0), QPointF(40, 20), QPointF(0, 20));
  mesh.resize(3, 2);
  QVERIFY(nearPoint(handleAnchor(mesh).point, QPointF(40, 10)));
  QVERIFY(!handleAnchor(mesh).isMirrored());

  Ellipse ellipse(QPointF(0, 10), QPointF(20, 0), QPointF(40, 10), QPointF(20, 20));
  QVERIFY(nearPoint(handleAnchor(ellipse).point, QPointF(40, 10)));
  QVERIFY(nearPoint(handleAnchor(ellipse).along, QPointF(0, 1)));
  QVERIFY(!handleAnchor(ellipse).isMirrored());

  QVERIFY(nearPoint(handlePosition(rect, 28), QPointF(68, 10)));
}

void TestShape::mirroredShapesAreDetected()
{
  Quad mirrored(QPointF(40, 0), QPointF(0, 0), QPointF(0, 20), QPointF(40, 20));
  QVERIFY(handleAnchor(mirrored).isMirrored());
  Triangle tri(QPointF(40, 30), QPointF(0, 30), QPointF(20, 0));
  QVERIFY(handleAnchor(tri).isMirrored());
  Ellipse ellipse(QPointF(40, 10), QPointF(20, 0), QPointF(0, 10), QPointF(20, 20));
  QVERIFY(handleAnchor(ellipse).isMirrored());

  // Upside down is a mirror too.
  Quad flipped(QPointF(0, 20), QPointF(40, 20), QPointF(40, 0), QPointF(0, 0));
  QVERIFY(handleAnchor(flipped).isMirrored());
}

// A free shape in the form of an L, six vertices, counter-clockwise on screen.
static Path makeLShape()
{
  return Path({ QPointF(0, 0), QPointF(0, 30), QPointF(20, 30),
                QPointF(20, 20), QPointF(10, 20), QPointF(10, 0) });
}

void TestShape::pathKeepsCrossingVertices()
{
  // A square whose first vertex is dragged across the opposite side: a polygon would hold
  // it back, a free shape lets the sides cross.
  Path path({ QPointF(0, 0), QPointF(10, 0), QPointF(10, 10), QPointF(0, 10) });
  QCOMPARE(path.getType(), MShape::Path);
  path.setVertex(0, QPointF(20, 20));
  QCOMPARE(path.getVertex(0), QPointF(20, 20));
}

void TestShape::pathIncludesEveryFilledPart()
{
  Path l = makeLShape();
  QVERIFY(l.includesPoint(QPointF(5, 5)));
  QVERIFY(l.includesPoint(QPointF(15, 25)));
  QVERIFY(!l.includesPoint(QPointF(15, 5)));

  // A bow tie: the outline crosses itself once, and both loops are filled.
  Path bowTie({ QPointF(0, 0), QPointF(20, 20), QPointF(20, 0), QPointF(0, 20) });
  QVERIFY(bowTie.includesPoint(QPointF(2, 10)));
  QVERIFY(bowTie.includesPoint(QPointF(18, 10)));
  QVERIFY(!bowTie.includesPoint(QPointF(10, 2)));

  // A loop drawn twice in the same direction stays filled (non-zero rule).
  Path twice({ QPointF(0, 0), QPointF(10, 0), QPointF(10, 10), QPointF(0, 10),
               QPointF(0, 0), QPointF(10, 0), QPointF(10, 10), QPointF(0, 10) });
  QVERIFY(twice.includesPoint(QPointF(5, 5)));
}

void TestShape::pathInsertsAndRemovesVertices()
{
  Path path({ QPointF(0, 0), QPointF(10, 0), QPointF(10, 10) });
  QVERIFY(path.insertVertex(3, QPointF(0, 10)));
  QCOMPARE(path.nVertices(), 4);
  QCOMPARE(path.getVertex(3), QPointF(0, 10));
  QVERIFY(path.insertVertex(1, QPointF(5, -5)));
  QCOMPARE(path.getVertex(1), QPointF(5, -5));
  QCOMPARE(path.getVertex(2), QPointF(10, 0));
  QVERIFY(!path.insertVertex(-1, QPointF()));
  QVERIFY(!path.insertVertex(6, QPointF()));

  QVERIFY(path.removeVertex(1));
  QCOMPARE(path.getVertex(1), QPointF(10, 0));
  QVERIFY(!path.removeVertex(4));
  QVERIFY(path.removeVertex(3));
  // Three vertices are the fewest.
  QVERIFY(!path.removeVertex(0));
  QCOMPARE(path.nVertices(), Path::MIN_VERTICES);
}

void TestShape::pathHandleIsNeverMirrored()
{
  Path l = makeLShape();
  // Its side from the second vertex to the third: from (0, 30) to (20, 30), at the bottom.
  QVERIFY(nearPoint(handleAnchor(l).point, QPointF(10, 30)));
  QVERIFY(nearPoint(handleAnchor(l).outward, QPointF(0, 1)));
  QVERIFY(!handleAnchor(l).isMirrored());

  // The same outline given in the other direction: the handle is on another side, and is not
  // in mirror either.
  QVector<QPointF> reversed = l.getVertices();
  std::reverse(reversed.begin(), reversed.end());
  Path other(reversed);
  QVERIFY(nearPoint(handleAnchor(other).point, QPointF(15, 20)));
  QVERIFY(!handleAnchor(other).isMirrored());
}

void TestShape::pathHandleSitsOnTheCurve()
{
  // A square whose right side, from the second vertex to the third, bulges out to x = 130 at
  // its middle.
  Path path({ QPointF(0, 0), QPointF(100, 0), QPointF(100, 100), QPointF(0, 100) });
  path.setHandles(1, QPointF(), QPointF(40, 30));
  path.setHandles(2, QPointF(40, -30), QPointF());
  QVERIFY(nearPoint(handleAnchor(path).point, QPointF(130, 50)));
  QVERIFY(nearPoint(handleAnchor(path).outward, QPointF(1, 0)));
  QVERIFY(nearPoint(handlePosition(path, 20), QPointF(150, 50)));
}

void TestShape::pathHandleKeepsItsSide()
{
  Path path({ QPointF(0, 0), QPointF(100, 0), QPointF(100, 100), QPointF(0, 100) });
  path.setHandles(1, QPointF(), QPointF(40, 30));
  path.setHandles(2, QPointF(40, -30), QPointF());

  // Turned, the bulge is no longer on the right: it still carries the handle, in the editor
  // where the shape is turned and in the other one, which only follows.
  const QTransform turn = QTransform().translate(50, 50).rotate(100).translate(-50, -50);
  path.applyTransform(turn);
  QVERIFY(nearPoint(handleAnchor(path).point, turn.map(QPointF(130, 50))));
  QVERIFY(nearPoint(handleAnchor(path).outward, QTransform().rotate(100).map(QPointF(1, 0))));

  // Turned back and made twice as large.
  path.applyTransform(turn.inverted());
  path.applyTransform(QTransform::fromScale(2, 2));
  QVERIFY(nearPoint(handleAnchor(path).point, QPointF(260, 100)));

  // A vertex of another side dragged far to the right does not take the handle.
  path.setVertex(3, QPointF(900, 200));
  QVERIFY(nearPoint(handleAnchor(path).point, QPointF(260, 100)));
}

void TestShape::pathHandlePointsOutOfTheShape()
{
  // The L given clockwise: its side from the second vertex to the third, from (10, 20) to
  // (20, 20), is in its hollow, and the middle of the shape is above it. The handle goes
  // up, into the hollow, not down across the foot of the L.
  QVector<QPointF> reversed = makeLShape().getVertices();
  std::reverse(reversed.begin(), reversed.end());
  Path l(reversed);
  QVERIFY(l.getCenter().y() < 20);
  QVERIFY(nearPoint(handleAnchor(l).point, QPointF(15, 20)));
  QVERIFY(nearPoint(handleAnchor(l).outward, QPointF(0, -1)));
}

/// Makes a square of side 100 at the origin, whose top side bulges up by its first two vertices.
static void makeBulgingSquare(Path& path)
{
  path.setVertices({ QPointF(0, 0), QPointF(100, 0), QPointF(100, 100), QPointF(0, 100) });
  path.setHandles(0, QPointF(), QPointF(30, -40));
  path.setHandles(1, QPointF(-30, -40), QPointF());
}

void TestShape::pathHandlesFollowTheVertices()
{
  Path path;
  makeBulgingSquare(path);
  QVERIFY(path.hasCurves());
  QVERIFY(path.isSmooth(0));
  QVERIFY(!path.isSmooth(2));

  // A vertex inserted or removed takes its handles along; the others keep theirs.
  QVERIFY(path.insertVertex(1, QPointF(50, -30), QPointF(-20, 0), QPointF(20, 0)));
  QCOMPARE(path.handleOut(0), QPointF(30, -40));
  QCOMPARE(path.handleIn(1), QPointF(-20, 0));
  QCOMPARE(path.handleIn(2), QPointF(-30, -40));
  QVERIFY(path.removeVertex(1));
  QCOMPARE(path.handleIn(1), QPointF(-30, -40));

  // Another number of vertices makes every vertex a corner; the same number keeps the handles.
  path.setVertices({ QPointF(0, 0), QPointF(100, 0), QPointF(100, 100), QPointF(0, 100) });
  QVERIFY(path.hasCurves());
  path.setVertices({ QPointF(0, 0), QPointF(100, 0), QPointF(100, 100) });
  QVERIFY(!path.hasCurves());

  // A copy keeps the curves.
  Path original;
  makeBulgingSquare(original);
  QScopedPointer<MShape> copy(original.clone());
  QCOMPARE(static_cast<Path*>(copy.data())->handleOut(0), QPointF(30, -40));
}

void TestShape::pathHandlesTurnWithTheShape()
{
  Path path;
  makeBulgingSquare(path);
  QTransform turn;
  turn.translate(500, 0);
  turn.rotate(90);
  path.applyTransform(turn);
  // The handles turn, and do not move with the shape.
  QVERIFY(QLineF(path.handleOut(0), turn.map(QPointF(30, -40)) - turn.map(QPointF())).length() < 1e-9);

  Path flipped;
  makeBulgingSquare(flipped);
  flipped.applyTransform(flipped.flipTransform(MShape::Vertical));
  QVERIFY(QLineF(flipped.handleOut(0), QPointF(30, 40)).length() < 1e-9);
}

void TestShape::pathCurveCountsInBoundsAndClicks()
{
  Path path;
  makeBulgingSquare(path);
  // The bulge rises 30 above the top side: three quarters of the handles' 40.
  const QRectF bounds = path.getBoundingRect();
  QVERIFY(std::fabs(bounds.top() + 30) < 0.5);
  QCOMPARE(bounds.bottom(), qreal(100));
  QVERIFY(path.includesPoint(QPointF(50, -20)));
  QVERIFY(!path.includesPoint(QPointF(50, -40)));
  QVERIFY(path.toPainterPath().contains(QPointF(50, -20)));
}

void TestShape::pathHandlesAreReadAndWritten()
{
  Path path;
  makeBulgingSquare(path);
  QJsonObject obj;
  path.write(obj);
  QCOMPARE(obj["handles"].toArray().size(), 4);
  Path read;
  read.read(obj);
  QCOMPARE(read.handleOut(0), QPointF(30, -40));
  QCOMPARE(read.handleIn(1), QPointF(-30, -40));
  QVERIFY(!read.isSmooth(3));

  // A shape with straight sides has no list of handles, as before curves.
  Path square({ QPointF(0, 0), QPointF(100, 0), QPointF(100, 100) });
  QJsonObject straight;
  square.write(straight);
  QVERIFY(!straight.contains("handles"));
}

void TestShape::drawingAddsAndRemovesPoints()
{
  PathDrawing drawing;
  QVERIFY(!drawing.removeLast());
  drawing.add(QPointF(0, 0));
  drawing.add(QPointF(10, 0));
  QVERIFY(!drawing.canFinish());
  drawing.add(QPointF(10, 10));
  QVERIFY(drawing.canFinish());
  QCOMPARE(drawing.points(), (QVector<QPointF>{ {0, 0}, {10, 0}, {10, 10} }));

  QVERIFY(drawing.removeLast());
  QCOMPARE(drawing.count(), 2);
  QVERIFY(!drawing.canFinish());

  // No point is refused, even on another one or across a side.
  drawing.add(QPointF(10, 0));
  drawing.add(QPointF(5, -5));
  QCOMPARE(drawing.count(), 4);
}

void TestShape::drawingKeepsSidesAtSteps_data()
{
  QTest::addColumn<QPointF>("pointer");
  QTest::addColumn<QPointF>("expected");

  // From a last point at (100, 100).
  QTest::newRow("nearly across") << QPointF(200, 110) << QPointF(200, 100);
  QTest::newRow("nearly down") << QPointF(95, 160) << QPointF(100, 160);
  QTest::newRow("nearly up") << QPointF(104, 20) << QPointF(100, 20);
  QTest::newRow("nearly to the left") << QPointF(30, 97) << QPointF(30, 100);
  QTest::newRow("near 45 degrees") << QPointF(150, 60) << QPointF(145, 55);
  QTest::newRow("on the last point") << QPointF(100, 100) << QPointF(100, 100);
}

void TestShape::drawingKeepsSidesAtSteps()
{
  QFETCH(QPointF, pointer);
  QFETCH(QPointF, expected);

  PathDrawing drawing;
  // Before any point, the pointer is the point, held or not.
  QCOMPARE(drawing.nextPoint(pointer, true), pointer);

  drawing.add(QPointF(100, 100));
  QCOMPARE(drawing.nextPoint(pointer, false), pointer);
  const QPointF point = drawing.nextPoint(pointer, true);
  QVERIFY2(QLineF(point, expected).length() < 1e-9,
           qPrintable(QString("(%1, %2)").arg(point.x()).arg(point.y())));
}

void TestShape::drawingDragMakesASmoothPoint()
{
  PathDrawing drawing;
  drawing.add(QPointF(0, 0));
  drawing.add(QPointF(100, 0));
  QCOMPARE(drawing.handlesOut(), QVector<QPointF>({ QPointF(), QPointF() }));

  // Dragging from the last point gives it two opposite handles.
  drawing.setLastHandle(QPointF(20, 30));
  QCOMPARE(drawing.handlesOut().last(), QPointF(20, 30));
  QCOMPARE(drawing.handlesIn().last(), QPointF(-20, -30));
  QCOMPARE(drawing.handlesOut().first(), QPointF());

  // A point removed takes its handles along.
  QVERIFY(drawing.removeLast());
  QCOMPARE(drawing.handlesOut().size(), 1);

  // With Shift, a handle holds at 45 degrees.
  QCOMPARE(PathDrawing::alongStep(QPointF(10, 10), QPointF(30, 12)), QPointF(30, 10));
}

void TestShape::drawingClosesOnTheFirstPoint()
{
  const qreal radius = 5;
  PathDrawing drawing;
  QVERIFY(!drawing.closesAt(QPointF(0, 0), radius));
  drawing.add(QPointF(0, 0));
  drawing.add(QPointF(100, 0));
  // Two points make no shape: a click on the first one is a point like any other.
  QVERIFY(!drawing.closesAt(QPointF(1, 1), radius));
  drawing.add(QPointF(100, 100));
  QVERIFY(drawing.closesAt(QPointF(1, 1), radius));
  QVERIFY(!drawing.closesAt(QPointF(6, 0), radius));
  // Only the first point closes.
  QVERIFY(!drawing.closesAt(QPointF(100, 1), radius));
}

void TestShape::drawingGivesTheAngleOfTheSide_data()
{
  QTest::addColumn<QPointF>("point");
  QTest::addColumn<qreal>("angle");

  // From a last point at (0, 0); the y of the screen goes down.
  QTest::newRow("right") << QPointF(10, 0) << qreal(0);
  QTest::newRow("up") << QPointF(0, -10) << qreal(90);
  QTest::newRow("up and right") << QPointF(10, -10) << qreal(45);
  QTest::newRow("left") << QPointF(-10, 0) << qreal(180);
  QTest::newRow("down") << QPointF(0, 10) << qreal(270);
  QTest::newRow("on the point") << QPointF(0, 0) << qreal(0);
}

void TestShape::drawingGivesTheAngleOfTheSide()
{
  QFETCH(QPointF, point);
  QFETCH(qreal, angle);

  PathDrawing drawing;
  QCOMPARE(drawing.sideAngle(point), qreal(0));
  drawing.add(QPointF(0, 0));
  QVERIFY(qAbs(drawing.sideAngle(point) - angle) < 1e-9);
}
