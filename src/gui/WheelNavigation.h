/*
 * WheelNavigation.h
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

#ifndef WHEEL_NAVIGATION_H_
#define WHEEL_NAVIGATION_H_

#include <QPoint>
#include <Qt>

#include <optional>

namespace mmp {

/// What a turn of the wheel, or a move of two fingers on a touchpad, asks of an editor.
struct WheelAction
{
  /// Zoom steps: more than zero zooms in, less than zero zooms out.
  int zoomSteps = 0;
  /// Distance to move the scroll bars by, in screen pixels.
  QPoint scroll;
};

/**
 * Turns wheel events into moves of an editor: a mouse wheel zooms, and two fingers on a
 * touchpad move the view in every direction, by the distance the fingers move. With Ctrl
 * (Cmd or Ctrl on macOS), both zoom: Windows sends a pinch on a touchpad that way.
 *
 * Touchpads and high-resolution wheels send many events smaller than a notch of a wheel:
 * what one event leaves unused is kept for the next one.
 */
class WheelNavigation
{
public:
  /// What sends the events.
  enum class Device {
    /// Found from the events: see isTouchpad().
    Automatic,
    /// A mouse: the wheel always zooms.
    Mouse,
    /// A touchpad, or a wheel used like one: it always moves the view.
    Touchpad
  };

  /// What a mouse wheel sends for one notch (see QWheelEvent::angleDelta()).
  static constexpr int ANGLE_UNITS_PER_NOTCH = 120;
  /// Distance scrolled for the angle of one notch, in screen pixels.
  static constexpr int SCROLL_STEP = 50;
  /// How long after an event of a touchpad the next ones are still taken for its own, in milliseconds.
  static constexpr quint64 TOUCHPAD_HOLD_MS = 400;
  /// The key of the device in the settings of the user.
  static constexpr const char* DEVICE_SETTING = "wheelDevice";

  /**
   * Creates the navigation, with nothing kept from earlier events.
   * @param givesPixels true on a system that gives a distance in pixels for every touchpad, and
   *                    for no wheel (macOS, Wayland): the device is then known, not guessed
   */
  explicit WheelNavigation(bool givesPixels = false) : _givesPixels(givesPixels) {}

  /// Returns true iff the system of this program gives a distance in pixels for touchpads only.
  static bool systemGivesPixels();

  /// Sets what sends the events.
  void setDevice(Device device) { _device = device; }

  /**
   * Returns what the event asks for.
   * @param angleDelta the turn of the wheel (QWheelEvent::angleDelta())
   * @param pixelDelta the distance in pixels (QWheelEvent::pixelDelta()), used only where the
   *                   system gives it for touchpads only
   * @param modifiers the keys held during the event
   * @param timestamp the time of the event, in milliseconds (QWheelEvent::timestamp())
   */
  WheelAction handle(const QPoint& angleDelta, const QPoint& pixelDelta, Qt::KeyboardModifiers modifiers,
                     quint64 timestamp);

  /// Returns true iff these keys make every device zoom.
  static bool zooms(Qt::KeyboardModifiers modifiers);

private:
  // Returns true iff the event is taken for one of a touchpad. Where the system does not tell,
  // a touchpad is known by its moves sideways or smaller than a notch.
  bool _isTouchpad(const QPoint& angleDelta, const QPoint& pixelDelta, quint64 timestamp);

  // Whether the system gives pixels for touchpads only.
  bool _givesPixels;
  // What sends the events.
  Device _device = Device::Automatic;
  // The time of the last event guessed to be of a touchpad, if any.
  std::optional<quint64> _lastTouchpadTime;
  // Wheel movement not yet turned into a zoom step, in angle units.
  int _zoomRemainder = 0;
  // Wheel movement not yet turned into pixels, in angle units times SCROLL_STEP.
  QPoint _scrollRemainder;
};

}

#endif /* WHEEL_NAVIGATION_H_ */
