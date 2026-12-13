/*
 * TestSliderGesture.h
 *
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef TEST_SLIDER_GESTURE_H_
#define TEST_SLIDER_GESTURE_H_

#include <QtTest/QtTest>

class TestSliderGesture : public QObject
{
  Q_OBJECT

private slots:
  void milestones();
  void freeMotionFollowsThePointer();
  void ctrlIsTenTimesSlower();
  void ctrlNeverMakesTheHandleJump();
  void shiftStopsOnMilestones();
  void releasingShiftKeepsTheMilestone();
  void pressOnTheHandleGrabsIt();
  void pressOnTheTrackJumpsThere();
};

#endif /* TEST_SLIDER_GESTURE_H_ */
