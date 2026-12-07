/*
 * TestShape.h
 *
 * Unit tests for the shape geometry in src/shape (MShape / Polygon).
 *
 * (c) 2026 Alexandre Quessy
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef TEST_SHAPE_H_
#define TEST_SHAPE_H_

#include <QtTest/QtTest>

class TestShape: public QObject
{
  Q_OBJECT

private slots:
  void nextModeCycles();
  void shiftRoundsOnlyWhatTheModeChanges();
  void frozenValueKeepsShownValue();
  void singleHandleAnchors();
  void mirroredShapesAreDetected();
  void freeDragKeepsHandleUnderPointer();
  void freeDragSteps();
  void switchingModeMidDragDoesNotJump();
  void rotateDragQuarterTurn();
  void rotateDragSteps();
  void rotateDragFine();
  void fineToggleMidDragDoesNotJump();
  void rotationAccumulatesPastHalfTurn();
  void dragThroughCenterIsIgnored();
  void scaleDrag();
  void scaleDragSteps();
  void scaleDragFine();
  void scaleNeverBelowMinimum();
  void degenerateShapeHasFallbackDirection();
  void verticesAccessors();
  void getCenter();
  void includesPoint();
  void translate();
  void applyTransform();
  void polygonRoundTrip();
  void ellipseAffineCenter();
  void ellipseAxisModeConstrainsVertices();
  void ellipsePerspectiveVerticesAreFree();
  void ellipsePerspectiveContour();
  void ellipseRejectsInvalidPerspective();
  void ellipseCenterDragTranslates();
  void ellipseCenterDragTiltsInPerspective();
  void ellipseCenterStaysInsideContour();
  void ellipseCenterDragFromGrabbedShapeIsPathIndependent();
  void ellipseResetsOffCenterControl();
  void flipTwiceRestoresShape();
  void rotateShapeTurnsOutline();
  void rotateFullTurnRestoresShape();
  void imageFlipKeepsOutline();
  void imageRotateKeepsOutline();
  void imageOrientationsAreAllDistinct();
  void pathKeepsCrossingVertices();
  void pathIncludesEveryFilledPart();
  void pathInsertsAndRemovesVertices();
  void pathHandleIsNeverMirrored();
  void pathHandleSitsOnTheCurve();
  void pathHandleKeepsItsSide();
  void pathHandlePointsOutOfTheShape();
  void pathHandlesFollowTheVertices();
  void pathHandlesTurnWithTheShape();
  void pathCurveCountsInBoundsAndClicks();
  void pathHandlesAreReadAndWritten();
  void drawingAddsAndRemovesPoints();
  void drawingKeepsSidesAtSteps_data();
  void drawingKeepsSidesAtSteps();
  void drawingClosesOnTheFirstPoint();
  void drawingDragMakesASmoothPoint();
  void drawingGivesTheAngleOfTheSide_data();
  void drawingGivesTheAngleOfTheSide();
};

#endif /* TEST_SHAPE_H_ */
