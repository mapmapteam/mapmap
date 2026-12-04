/*
 * TestAutoMap.h
 *
 * Unit tests for the scan with structured light (src/automap): the stripes
 * projected, their decoding on scenes computed by SyntheticScene, with noise
 * and the light of a room, the image of the scene seen from the projector, and
 * the whole scan with a simulated camera that sends its images late, and the
 * flat faces found from what was read. No camera and no projector are needed.
 *
 * (c) 2026 MapMap contributors
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef TEST_AUTO_MAP_H_
#define TEST_AUTO_MAP_H_

#include <QtTest/QtTest>

class TestAutoMap : public QObject
{
  Q_OBJECT

private slots:
  void grayCodeRoundTrip();
  void neighboursDifferByOneBit();
  void countsImages();
  void drawsStripes();
  void decodesScene();
  void decodesSceneWithSkippedBits();
  void doesNotReadBlackObject();
  void decodesTheSameTwice();
  void refusesImagesOutOfOrder();
  void buildsProjectorView();
  void paintsCoverage();
  void scansWithLateCamera();
  void failsWithoutSteadyImage();
  void failsWhenCameraDoesNotSeeProjection();
  void fitsHomography();
  void followsOutlineOfCells();
  void insetsQuad();
  void findsFacesOfScene();
  void ordersFacesFromLeftToRight();
  void findsTheSameFacesTwice();
  void keepsOutlineOfLShape();
  void matchesFacesThatMoved();
  void givesFacesDistinctColors();
};

#endif /* TEST_AUTO_MAP_H_ */
