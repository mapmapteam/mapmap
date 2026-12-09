/*
 * TestVolumeSlider.cpp
 *
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "TestVolumeSlider.h"

#include <QStyle>
#include <QStyleOptionSlider>
#include <QWheelEvent>

#include "VolumeSlider.h"

using namespace mmp;

namespace {

// Positions of the slider, from 0 to 1, that are not its default one.
const double HALF = 0.5;
const double QUARTER = 0.25;

// How far, in steps, a click may land from the place aimed at: the handle has a width.
const int CLICK_TOLERANCE = 3;

// Returns the point of the groove of the slider for a value, from its left end.
QPoint pointFor(const VolumeSlider& slider, int value)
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

void TestVolumeSlider::showsAVolumeWithoutNotifying()
{
  VolumeSlider slider;
  QSignalSpy moved(&slider, &VolumeSlider::volumeMoved);
  QCOMPARE(slider.volume(), 1.0);

  // What a link, OSC or MCP did is shown: nothing is written back.
  slider.showVolume(HALF);
  QCOMPARE(slider.volume(), HALF);
  QCOMPARE(moved.count(), 0);

  // The person moving it is told.
  slider.setValue(slider.minimum());
  QCOMPARE(moved.count(), 1);
  QCOMPARE(moved.first().first().toDouble(), 0.0);
}

void TestVolumeSlider::clickGoesWhereItIs()
{
  VolumeSlider slider;
  slider.resize(slider.width(), slider.sizeHint().height());
  slider.showVolume(1.0);

  // A click at a quarter of the groove takes the handle there, not one step towards it.
  const int target = qRound(QUARTER * slider.maximum());
  QTest::mouseClick(&slider, Qt::LeftButton, Qt::NoModifier, pointFor(slider, target));
  QVERIFY2(qAbs(slider.value() - target) <= CLICK_TOLERANCE, qPrintable(QString::number(slider.value())));
}

void TestVolumeSlider::doubleClickGoesBackToTheTop()
{
  VolumeSlider slider;
  slider.resize(slider.width(), slider.sizeHint().height());
  slider.showVolume(QUARTER);
  QSignalSpy moved(&slider, &VolumeSlider::volumeMoved);

  QTest::mouseDClick(&slider, Qt::LeftButton, Qt::NoModifier, pointFor(slider, slider.value()));
  QCOMPARE(slider.volume(), 1.0);
  QVERIFY(!moved.isEmpty());
  QCOMPARE(moved.last().first().toDouble(), 1.0);
}

void TestVolumeSlider::neverTakesTheFocusNorTheWheel()
{
  VolumeSlider slider;
  slider.showVolume(HALF);
  // The arrow keys keep moving the vertices.
  QCOMPARE(slider.focusPolicy(), Qt::NoFocus);

  // The wheel over the toolbar changes nothing.
  const QPointF centre(slider.width() / 2.0, slider.height() / 2.0);
  const int WHEEL_STEP = 120;
  QWheelEvent wheel(centre, slider.mapToGlobal(centre), QPoint(), QPoint(0, WHEEL_STEP),
                    Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
  QApplication::sendEvent(&slider, &wheel);
  QCOMPARE(slider.volume(), HALF);
  QVERIFY(!wheel.isAccepted());
}

void TestVolumeSlider::clickWhileChoosingMovesNothing()
{
  VolumeSlider slider;
  slider.resize(slider.width(), slider.sizeHint().height());
  slider.showVolume(HALF);
  QSignalSpy chosen(&slider, &VolumeSlider::chosen);
  QSignalSpy moved(&slider, &VolumeSlider::volumeMoved);

  slider.showLearning(true, false);
  QTest::mouseClick(&slider, Qt::LeftButton, Qt::NoModifier, pointFor(slider, slider.minimum()));
  QCOMPARE(chosen.count(), 1);
  QCOMPARE(moved.count(), 0);
  QCOMPARE(slider.volume(), HALF);

  slider.showLearning(false, false);
  QTest::mouseClick(&slider, Qt::LeftButton, Qt::NoModifier, pointFor(slider, slider.minimum()));
  QCOMPARE(chosen.count(), 1);
  QVERIFY(slider.volume() < HALF);
}
