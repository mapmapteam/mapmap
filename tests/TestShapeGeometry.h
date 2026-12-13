/*
 * TestShapeGeometry.h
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

#ifndef TEST_SHAPE_GEOMETRY_H_
#define TEST_SHAPE_GEOMETRY_H_

#include <QtTest/QtTest>

class TestShapeGeometry: public QObject
{
  Q_OBJECT

private slots:
  void rectangleShowsWholeTexture();
  void triangleMapsSourceToDestination();
  void parallelogramIsNotSplit();
  void trapezoidIsSplitDownToMinimumArea();
  void depthLimitsSplits();
  void slightlyBentQuadIsSplitAFewTimes();
  void trianglesStayCloseToTheQuad();
  void subQuadsCoverTheQuad();
  void quadIsTwoTriangles();
  void perspectiveQuadShowsTheMiddleWhereTheDiagonalsCross();
  void perspectiveQuadKeepsLinesStraight();
  void perspectiveQuadRefusesConcaveOrCrossedQuads();
  void ellipseIsAFanOfTriangles();
  void ellipseOnItselfShowsTextureAsItIs();
  void ellipseFollowsPerspective();
  void fillTrianglesCoverTheOutline_data();
  void fillTrianglesCoverTheOutline();
  void fillTrianglesStayInsideTheOutline();
  void fillTrianglesOfNothing();
  void fitAffineIsExactOnAnAffineImage();
  void fitAffineOfAlignedPointsTranslates();
  void pathReadsTheImageOfEachPoint();
  void outlineFitsInTheMiddleOfAFrame();
  void nearestSideIsFoundWithinTheRadius();
  void roundPathHasTheAreaOfADisc();
  void straightSideAddsNoPoint();
  void splitKeepsTheCurve();
  void nearestPathSideFollowsTheCurve();
  void smoothHandleIsParallelToTheNeighbours();
};

#endif /* TEST_SHAPE_GEOMETRY_H_ */
