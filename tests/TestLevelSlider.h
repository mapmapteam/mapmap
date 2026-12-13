/*
 * TestLevelSlider.h
 *
 * Unit tests for the slider of the general volume (src/gui/LevelSlider), with mouse and
 * wheel events simulated offscreen.
 *
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef TEST_VOLUME_SLIDER_H_
#define TEST_VOLUME_SLIDER_H_

#include <QtTest/QtTest>

class TestLevelSlider: public QObject
{
  Q_OBJECT

private slots:
  void showsALevelWithoutNotifying();
  void clickGoesWhereItIs();
  void ctrlDragIsFine();
  void doubleClickGoesBackToTheTop();
  void neverTakesTheFocusNorTheWheel();
  void clickWhileChoosingMovesNothing();
};

#endif /* TEST_VOLUME_SLIDER_H_ */
