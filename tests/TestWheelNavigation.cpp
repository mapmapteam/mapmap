/*
 * TestWheelNavigation.cpp
 *
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "TestWheelNavigation.h"

#include "WheelNavigation.h"

using namespace mmp;

namespace {

const int NOTCH = WheelNavigation::ANGLE_UNITS_PER_NOTCH;
const int STEP = WheelNavigation::SCROLL_STEP;
/// The time between two events of a gesture, and one long enough to end it, in milliseconds.
const quint64 SOON = 10;
const quint64 LATER = 10 * WheelNavigation::TOUCHPAD_HOLD_MS;

}

void TestWheelNavigation::wheelZooms_data()
{
  QTest::addColumn<bool>("givesPixels");
  QTest::newRow("the system tells touchpads") << true;
  QTest::newRow("the system does not tell") << false;
}

void TestWheelNavigation::wheelZooms()
{
  QFETCH(bool, givesPixels);
  WheelNavigation navigation(givesPixels);

  // Away from oneself: closer.
  WheelAction action = navigation.handle(QPoint(0, NOTCH), QPoint(), Qt::NoModifier, 0);
  QCOMPARE(action.zoomSteps, 1);
  QCOMPARE(action.scroll, QPoint());

  action = navigation.handle(QPoint(0, -2 * NOTCH), QPoint(), Qt::NoModifier, SOON);
  QCOMPARE(action.zoomSteps, -2);
  QCOMPARE(action.scroll, QPoint());
}

void TestWheelNavigation::touchpadMovesByPixels()
{
  WheelNavigation navigation(true);
  // The pixels count, not the angle sent along with them, even of a whole notch.
  const WheelAction action = navigation.handle(QPoint(0, -NOTCH), QPoint(3, -7), Qt::NoModifier, 0);
  QCOMPARE(action.scroll, QPoint(-3, 7));
  QCOMPARE(action.zoomSteps, 0);
}

void TestWheelNavigation::touchpadIsGuessed()
{
  WheelNavigation navigation(false);

  // A quarter of a notch, four times: one step in all, whose pixels are not relied on.
  QPoint total;
  quint64 time = 0;
  for (int i = 0; i < 4; i++, time += SOON) {
    const WheelAction action = navigation.handle(QPoint(0, -NOTCH / 4), QPoint(0, -1), Qt::NoModifier, time);
    QCOMPARE(action.zoomSteps, 0);
    total += action.scroll;
  }
  QCOMPARE(total, QPoint(0, STEP));

  // A fast move, of a whole notch, belongs to the same gesture.
  QCOMPARE(navigation.handle(QPoint(0, NOTCH), QPoint(), Qt::NoModifier, time).scroll, QPoint(0, -STEP));
  // Sideways too.
  QCOMPARE(navigation.handle(QPoint(NOTCH, 0), QPoint(), Qt::NoModifier, time).scroll, QPoint(-STEP, 0));

  // Later, a whole notch comes from a wheel.
  QCOMPARE(navigation.handle(QPoint(0, NOTCH), QPoint(), Qt::NoModifier, time + LATER).zoomSteps, 1);
}

void TestWheelNavigation::controlZooms()
{
  WheelNavigation navigation(true);
  WheelAction action = navigation.handle(QPoint(0, -3 * NOTCH), QPoint(0, -30), Qt::ControlModifier, 0);
  QCOMPARE(action.zoomSteps, -3);
  QCOMPARE(action.scroll, QPoint());

  // Small events add up.
  int steps = 0;
  for (int i = 0; i < 3; i++)
    steps += navigation.handle(QPoint(0, NOTCH / 4), QPoint(0, 5), Qt::ControlModifier, 0).zoomSteps;
  QCOMPARE(steps, 0);
  steps += navigation.handle(QPoint(0, NOTCH / 4), QPoint(0, 5), Qt::ControlModifier, 0).zoomSteps;
  QCOMPARE(steps, 1);
}

void TestWheelNavigation::deviceIsChosen()
{
  WheelNavigation navigation(false);
  // A wheel that turns by less than a notch.
  navigation.setDevice(WheelNavigation::Device::Mouse);
  int steps = 0;
  for (int i = 0; i < 4; i++)
    steps += navigation.handle(QPoint(0, NOTCH / 4), QPoint(), Qt::NoModifier, 0).zoomSteps;
  QCOMPARE(steps, 1);

  navigation.setDevice(WheelNavigation::Device::Touchpad);
  QCOMPARE(navigation.handle(QPoint(0, NOTCH), QPoint(), Qt::NoModifier, 0).scroll, QPoint(0, -STEP));
}

void TestWheelNavigation::endOfGestureDoesNothing()
{
  WheelNavigation navigation(true);
  const WheelAction action = navigation.handle(QPoint(), QPoint(), Qt::NoModifier, 0);
  QCOMPARE(action.zoomSteps, 0);
  QCOMPARE(action.scroll, QPoint());
}
