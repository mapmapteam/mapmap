/*
 * TestLevelSlider.cpp
 *
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "TestLevelSlider.h"

#include <QStyle>
#include <QStyleOptionSlider>
#include <QWheelEvent>

#include "LevelSlider.h"

using namespace mmp;

namespace {

// Positions of the slider, from 0 to 1, that are not its default one.
const double HALF = 0.5;
const double QUARTER = 0.25;

// How far, in steps, a click may land from the place aimed at: the handle has a width.
const int CLICK_TOLERANCE = 3;

// Returns the point of the groove of the slider for a value, from its left end.
QPoint pointFor(const LevelSlider& slider, int value)
{
  for (int x = 0; x < slider.width(); x++)
  {
    const QPoint point(x, slider.height() / 2);
    if (slider.valueAt(point) >= value)
      return point;
  }
  return QPoint(slider.width() - 1, slider.height() / 2);
}

}

void TestLevelSlider::showsALevelWithoutNotifying()
{
  LevelSlider slider;
  QSignalSpy moved(&slider, &LevelSlider::levelMoved);
  QCOMPARE(slider.level(), 1.0);

  // What a link, OSC or MCP did is shown: nothing is written back.
  slider.showLevel(HALF);
  QCOMPARE(slider.level(), HALF);
  QCOMPARE(moved.count(), 0);

  // The person moving it is told.
  slider.setValue(slider.minimum());
  QCOMPARE(moved.count(), 1);
  QCOMPARE(moved.first().first().toDouble(), 0.0);
}

void TestLevelSlider::clickGoesWhereItIs()
{
  LevelSlider slider;
  slider.resize(slider.width(), slider.sizeHint().height());
  slider.showLevel(1.0);

  // A click at a quarter of the groove takes the handle there, not one step towards it.
  const int target = qRound(QUARTER * slider.maximum());
  QTest::mouseClick(&slider, Qt::LeftButton, Qt::NoModifier, pointFor(slider, target));
  // Once the time of a double click has passed: the first click of one leaves no trace.
  QTRY_VERIFY2(qAbs(slider.value() - target) <= CLICK_TOLERANCE, qPrintable(QString::number(slider.value())));
}

void TestLevelSlider::ctrlDragIsFine()
{
  LevelSlider slider;
  slider.resize(slider.width(), slider.sizeHint().height());
  slider.showLevel(HALF);
  const QPoint from = pointFor(slider, slider.value());
  const QPoint to = from + QPoint(slider.width() / 2, 0);
  const double course = slider.courseAt(to) - slider.courseAt(from);

  QMouseEvent press(QEvent::MouseButtonPress, QPointF(from), QPointF(slider.mapToGlobal(from)),
                    Qt::LeftButton, Qt::LeftButton, Qt::ControlModifier);
  QApplication::sendEvent(&slider, &press);
  QMouseEvent move(QEvent::MouseMove, QPointF(to), QPointF(slider.mapToGlobal(to)),
                   Qt::NoButton, Qt::LeftButton, Qt::ControlModifier);
  QApplication::sendEvent(&slider, &move);
  // A tenth of the way the pointer went.
  const int expected = qRound((HALF + course * SliderMotion::FINE_FACTOR) * slider.maximum());
  QVERIFY2(qAbs(slider.value() - expected) <= 1, qPrintable(QString::number(slider.value())));
  QVERIFY(slider.value() < qRound((HALF + course) * slider.maximum()));
}

void TestLevelSlider::doubleClickGoesBackToTheTop()
{
  LevelSlider slider;
  slider.resize(slider.width(), slider.sizeHint().height());
  slider.showLevel(QUARTER);
  QSignalSpy moved(&slider, &LevelSlider::levelMoved);

  QTest::mouseDClick(&slider, Qt::LeftButton, Qt::NoModifier, pointFor(slider, slider.value()));
  QCOMPARE(slider.level(), 1.0);
  QVERIFY(!moved.isEmpty());
  QCOMPARE(moved.last().first().toDouble(), 1.0);
}

void TestLevelSlider::neverTakesTheFocusNorTheWheel()
{
  LevelSlider slider;
  slider.showLevel(HALF);
  // The arrow keys keep moving the vertices.
  QCOMPARE(slider.focusPolicy(), Qt::NoFocus);

  // The wheel over the toolbar changes nothing.
  const QPointF centre(slider.width() / 2.0, slider.height() / 2.0);
  const int WHEEL_STEP = 120;
  QWheelEvent wheel(centre, slider.mapToGlobal(centre), QPoint(), QPoint(0, WHEEL_STEP),
                    Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
  QApplication::sendEvent(&slider, &wheel);
  QCOMPARE(slider.level(), HALF);
  QVERIFY(!wheel.isAccepted());
}

void TestLevelSlider::clickWhileChoosingMovesNothing()
{
  LevelSlider slider;
  slider.resize(slider.width(), slider.sizeHint().height());
  slider.showLevel(HALF);
  QSignalSpy chosen(&slider, &LevelSlider::chosen);
  QSignalSpy moved(&slider, &LevelSlider::levelMoved);

  slider.showLearning(true, false);
  QTest::mouseClick(&slider, Qt::LeftButton, Qt::NoModifier, pointFor(slider, slider.minimum()));
  QCOMPARE(chosen.count(), 1);
  QCOMPARE(moved.count(), 0);
  QCOMPARE(slider.level(), HALF);

  slider.showLearning(false, false);
  QTest::mouseClick(&slider, Qt::LeftButton, Qt::NoModifier, pointFor(slider, slider.minimum()));
  QCOMPARE(chosen.count(), 1);
  QTRY_VERIFY(slider.level() < HALF);
}
