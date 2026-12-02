/*
 * GamepadEvent.h
 *
 * (c) 2026 MapMap contributors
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

/**
 * What a game controller sends, and the calculations made on it.
 *
 * A game controller has buttons, a directional pad, sticks and triggers. Each of them is an
 * element, known by its standard name, the one SDL gives whatever the controller: "a",
 * "dpright", "leftx". A controller replaced by another of a different make keeps the same
 * names. Nothing here needs a controller, so that it can be tested.
 */

#ifndef GAMEPAD_EVENT_H_
#define GAMEPAD_EVENT_H_

#include <QMetaType>
#include <QPointF>
#include <QString>

namespace mmp {

/// A button pressed or released, or an axis moved, on a game controller.
struct GamepadEvent {
  /// The kinds of elements of a controller.
  enum Kind {
    /// A button, including the directions of the directional pad: pressed or released.
    Button,
    /// An axis of a stick, from -1 to 1, or a trigger, from 0 to 1.
    Axis
  };

  /// The kind of element.
  Kind kind = Button;

  /// The standard name of the element, such as "a", "dpright" or "leftx".
  QString element;

  /// 1 for a button pressed, 0 for a button released; the position of an axis.
  double value = 0.0;

  /// Returns true for a button pressed.
  bool isPressed() const { return kind == Button && value > 0.0; }

  /// Returns the event as shown to the user, such as "A pressed" or "Left stick x 0.80".
  QString text() const;

  bool operator==(const GamepadEvent& other) const;
  bool operator!=(const GamepadEvent& other) const { return !(*this == other); }
};

/// The part of the travel of a stick, from its centre, that does not count.
extern const double GAMEPAD_DEAD_ZONE;

/// The part of the travel of an axis from which it counts as pressed, like a button.
extern const double GAMEPAD_PRESS_THRESHOLD;

/// Returns true when an element is an axis: a stick or a trigger.
bool isGamepadAxis(const QString& element);

/// Returns true when an element is a trigger, whose axis goes from 0 to 1.
bool isGamepadTrigger(const QString& element);

/// Returns true for a standard name of a button or an axis.
bool isGamepadElement(const QString& element);

/// Returns the other axis of the same stick, "lefty" for "leftx"; empty for anything else.
QString gamepadStickPartner(const QString& element);

/// Returns the translated name of an element, such as "A", "D-pad right" or "Left stick x".
/// An unknown name is returned as it is.
QString gamepadElementText(const QString& element);

/**
 * Returns the position of an axis between -1 and 1, given the value SDL gives, from -32768 to
 * 32767. A trigger, from 0 to 32767, gives a position from 0 to 1.
 */
double gamepadAxisPosition(int rawValue);

/**
 * Returns the position of a stick once its dead zone is taken off, from its two axes.
 *
 * The dead zone is round: it is measured on both axes together, so that a stick pushed in a
 * diagonal does not move by steps. Inside it, the stick is at rest. Beyond it, the response
 * is squared, so that a stick pushed half way moves four times slower than pushed fully. The
 * direction is kept, and the distance from the centre is at most 1.
 */
QPointF gamepadStickResponse(const QPointF& position);

/// Returns the position of a single axis, such as a trigger, once its dead zone is taken off,
/// with the same squared response as a stick.
double gamepadAxisResponse(double position);

/// Returns true when an axis counts as pressed: pushed beyond half of its travel, either way.
bool gamepadAxisCountsAsPressed(double position);

} // namespace mmp

Q_DECLARE_METATYPE(mmp::GamepadEvent)

#endif /* GAMEPAD_EVENT_H_ */
