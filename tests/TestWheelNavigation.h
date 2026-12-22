/*
 * TestWheelNavigation.h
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

#ifndef TEST_WHEEL_NAVIGATION_H_
#define TEST_WHEEL_NAVIGATION_H_

#include <QtTest/QtTest>

/// Tests what the wheel and the touchpad ask of an editor (WheelNavigation).
class TestWheelNavigation : public QObject
{
  Q_OBJECT

private slots:
  /// A notch of a mouse wheel zooms, and does not scroll.
  void wheelZooms_data();
  void wheelZooms();
  /// Two fingers on a touchpad move the view by the distance they move, in both directions.
  void touchpadMovesByPixels();
  /// Where the system does not tell them from a wheel, touchpads are known by their small moves.
  void touchpadIsGuessed();
  /// With Ctrl, every device zooms, small events adding up.
  void controlZooms();
  /// The device chosen in the preferences prevails over the guess.
  void deviceIsChosen();
  /// The event that ends a gesture changes nothing.
  void endOfGestureDoesNothing();
};

#endif /* TEST_WHEEL_NAVIGATION_H_ */
