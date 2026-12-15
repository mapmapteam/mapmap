/*
 * SliderGesture.h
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

#ifndef SLIDER_GESTURE_H_
#define SLIDER_GESTURE_H_

#include <QList>
#include <QObject>

namespace mmp {

/**
 * How a handle follows the pointer along a course from 0 to 1, the same for every slider:
 * freely, ten times slower with Ctrl (Cmd on macOS), or stopping only on milestones with Shift.
 *
 * The motion is relative: pressing or releasing Ctrl, or releasing Shift, never makes the handle
 * jump. The milestones are both ends, the default value, the value at the start of the gesture,
 * and steps of a tenth of the course away from that start.
 */
class SliderMotion {
public:
  /// Part of a move of the pointer that counts with Ctrl, as on the handle of a shape.
  static constexpr double FINE_FACTOR = 0.1;

  /// Distance between two milestones counted from the start of the gesture, as a part of the course.
  static constexpr double MILESTONE_SPACING = 0.1;

  /// No default value to stop on.
  static constexpr double NO_DEFAULT = -1.0;

  /// Creates a motion at rest at 0.
  SliderMotion();

  /**
   * Starts a gesture: the value was at start, its default value is at defaultPosition (or
   * NO_DEFAULT), and the handle goes to position, which is start unless a click took it
   * elsewhere. With Shift, the handle goes to the milestone nearest to position.
   */
  void begin(double start, double defaultPosition, double position, Qt::KeyboardModifiers modifiers);

  /// Moves the pointer by delta, along the course; returns the new position of the handle.
  double moveBy(double delta, Qt::KeyboardModifiers modifiers);

  /// Returns the position of the handle.
  double position() const { return _position; }

  /// Returns the position of the value when the gesture started.
  double start() const { return _start; }

  /// Returns the milestones of a gesture started at start, sorted, each once.
  static QList<double> milestones(double start, double defaultPosition);

  /// Returns the milestone nearest to position.
  static double nearestMilestone(double position, double start, double defaultPosition);

private:
  /// Places the handle where the pointer leads, on a milestone with Shift.
  void _place(Qt::KeyboardModifiers modifiers);

  double _start;
  double _default;
  /// Where the pointer leads the handle, beyond the ends of the course if it goes past them.
  double _lead;
  double _position;
  /// True while the handle stops on milestones.
  bool _onMilestones;
};

/**
 * The mouse gesture of one handle of a slider: a SliderMotion fed with the positions of the
 * pointer. A press on the handle grabs it where it is; a press elsewhere on the track takes the
 * handle there at once, unless Ctrl is held, which grabs it wherever the press is.
 */
class SliderGesture : public QObject {
  Q_OBJECT

public:
  /// Creates a gesture at rest.
  explicit SliderGesture(QObject* parent = nullptr);

  /**
   * The left button went down with the pointer at pointer, along the course; the value is at
   * handle and its default at defaultPosition (or SliderMotion::NO_DEFAULT). onHandle tells
   * whether the pointer is on the handle.
   */
  void press(double pointer, double handle, bool onHandle, double defaultPosition,
             Qt::KeyboardModifiers modifiers);

  /// The pointer moved to pointer, along the course, with the button down.
  void move(double pointer, Qt::KeyboardModifiers modifiers);

  /// The button went up.
  void release();

  /// Returns true from the press to the release.
  bool isPressed() const { return _pressed; }

signals:
  /// The person moved the handle to position, between 0 and 1.
  void moved(double position);

private:
  SliderMotion _motion;
  double _lastPointer;
  bool _pressed;
};

}

#endif // SLIDER_GESTURE_H_
