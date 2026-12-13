/*
 * TestSliderGesture.cpp
 *
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "TestSliderGesture.h"

#include "SliderGesture.h"

using namespace mmp;

namespace {

// Positions along the course used by the tests.
const double START = 0.42;
const double DEFAULT_POSITION = 0.75;

// Positions compared with this margin, for the sums of tenths.
const double EPSILON = 1e-9;

bool near(double a, double b)
{
  return std::fabs(a - b) < EPSILON;
}

}

void TestSliderGesture::milestones()
{
  const QList<double> stops = SliderMotion::milestones(START, DEFAULT_POSITION);
  // Both ends, the start, the default, and tenths of the course away from the start.
  const QList<double> expected { 0.0, 0.02, 0.12, 0.22, 0.32, 0.42, 0.52, 0.62, 0.72, 0.75, 0.82, 0.92, 1.0 };
  QCOMPARE(stops.size(), expected.size());
  for (int index = 0; index < expected.size(); index++)
    QVERIFY2(near(stops.at(index), expected.at(index)), qPrintable(QString::number(stops.at(index))));

  // A default on the start, or none, adds nothing.
  QCOMPARE(SliderMotion::milestones(0.5, 0.5).size(), 11);
  QCOMPARE(SliderMotion::milestones(0.5, SliderMotion::NO_DEFAULT).size(), 11);

  QVERIFY(near(SliderMotion::nearestMilestone(0.74, START, DEFAULT_POSITION), 0.75));
  QVERIFY(near(SliderMotion::nearestMilestone(0.70, START, DEFAULT_POSITION), 0.72));
  QVERIFY(near(SliderMotion::nearestMilestone(0.99, START, DEFAULT_POSITION), 1.0));
}

void TestSliderGesture::freeMotionFollowsThePointer()
{
  SliderMotion motion;
  motion.begin(START, DEFAULT_POSITION, START, Qt::NoModifier);
  QVERIFY(near(motion.moveBy(0.1, Qt::NoModifier), 0.52));
  // Past the end, the handle waits there for the pointer to come back.
  QCOMPARE(motion.moveBy(0.7, Qt::NoModifier), 1.0);
  QCOMPARE(motion.moveBy(-0.1, Qt::NoModifier), 1.0);
  QVERIFY(near(motion.moveBy(-0.2, Qt::NoModifier), 0.92));
}

void TestSliderGesture::ctrlIsTenTimesSlower()
{
  SliderMotion motion;
  motion.begin(START, DEFAULT_POSITION, START, Qt::NoModifier);
  QVERIFY(near(motion.moveBy(0.1, Qt::ControlModifier), START + 0.01));
  QVERIFY(near(motion.moveBy(-0.3, Qt::ControlModifier), START - 0.02));
}

void TestSliderGesture::ctrlNeverMakesTheHandleJump()
{
  SliderMotion motion;
  motion.begin(START, DEFAULT_POSITION, START, Qt::NoModifier);
  motion.moveBy(0.2, Qt::ControlModifier);
  const double fine = motion.position();
  // Released: the handle goes on from where it is, at the speed of the pointer.
  QVERIFY(near(motion.moveBy(0.0, Qt::NoModifier), fine));
  QVERIFY(near(motion.moveBy(0.1, Qt::NoModifier), fine + 0.1));
}

void TestSliderGesture::shiftStopsOnMilestones()
{
  SliderMotion motion;
  motion.begin(START, DEFAULT_POSITION, START, Qt::NoModifier);
  QVERIFY(near(motion.moveBy(0.04, Qt::ShiftModifier), START));
  QVERIFY(near(motion.moveBy(0.04, Qt::ShiftModifier), 0.52));
  // Towards the default value, which is a milestone of its own.
  QVERIFY(near(motion.moveBy(0.25, Qt::ShiftModifier), 0.75));
  QCOMPARE(motion.moveBy(0.5, Qt::ShiftModifier), 1.0);
  // Back to the value of the start, then to the minimum.
  QVERIFY(near(motion.moveBy(-0.83, Qt::ShiftModifier), START));
  QCOMPARE(motion.moveBy(-1.0, Qt::ShiftModifier), 0.0);
}

void TestSliderGesture::releasingShiftKeepsTheMilestone()
{
  SliderMotion motion;
  motion.begin(START, DEFAULT_POSITION, START, Qt::NoModifier);
  QVERIFY(near(motion.moveBy(0.13, Qt::ShiftModifier), 0.52));
  // The pointer is at 0.55: released, the handle stays at 0.52 and goes on from there.
  QVERIFY(near(motion.moveBy(0.0, Qt::NoModifier), 0.52));
  QVERIFY(near(motion.moveBy(0.01, Qt::NoModifier), 0.53));
}

void TestSliderGesture::pressOnTheHandleGrabsIt()
{
  SliderGesture gesture;
  QSignalSpy moved(&gesture, &SliderGesture::moved);
  // Pressed a little beside the centre of the handle: it does not move.
  gesture.press(START + 0.02, START, true, DEFAULT_POSITION, Qt::NoModifier);
  QCOMPARE(moved.count(), 0);
  gesture.move(START + 0.12, Qt::NoModifier);
  QCOMPARE(moved.count(), 1);
  QVERIFY(near(moved.last().first().toDouble(), START + 0.1));

  // With Ctrl, a press anywhere grabs it too.
  gesture.release();
  moved.clear();
  gesture.press(0.9, START, false, DEFAULT_POSITION, Qt::ControlModifier);
  QCOMPARE(moved.count(), 0);
}

void TestSliderGesture::pressOnTheTrackJumpsThere()
{
  SliderGesture gesture;
  QSignalSpy moved(&gesture, &SliderGesture::moved);
  gesture.press(0.9, START, false, DEFAULT_POSITION, Qt::NoModifier);
  QCOMPARE(moved.count(), 1);
  QVERIFY(near(moved.first().first().toDouble(), 0.9));
  gesture.move(0.8, Qt::NoModifier);
  QVERIFY(near(moved.last().first().toDouble(), 0.8));
  gesture.release();
  gesture.move(0.5, Qt::NoModifier);
  QCOMPARE(moved.count(), 2);

  // With Shift, the press goes to the milestone nearest to it.
  moved.clear();
  gesture.press(0.9, START, false, DEFAULT_POSITION, Qt::ShiftModifier);
  QVERIFY(near(moved.first().first().toDouble(), 0.92));
}
