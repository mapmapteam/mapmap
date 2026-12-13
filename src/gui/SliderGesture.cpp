/*
 * SliderGesture.cpp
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

#include "SliderGesture.h"

#include <algorithm>
#include <cmath>


namespace mmp {

namespace {

/// The ends of the course.
const double COURSE_START = 0.0;
const double COURSE_END = 1.0;

/// Two milestones closer than this are the same one.
const double SAME_MILESTONE = 1e-9;

}

// ---------------------------------------------------------------------------------------------
// SliderMotion

SliderMotion::SliderMotion()
  : _start(COURSE_START),
    _default(NO_DEFAULT),
    _lead(COURSE_START),
    _position(COURSE_START),
    _onMilestones(false)
{
}

void SliderMotion::begin(double start, double defaultPosition, double position,
                         Qt::KeyboardModifiers modifiers)
{
  _start = qBound(COURSE_START, start, COURSE_END);
  _default = defaultPosition;
  _lead = position;
  _onMilestones = false;
  _place(modifiers);
}

double SliderMotion::moveBy(double delta, Qt::KeyboardModifiers modifiers)
{
  // Shift released: the handle stays on its milestone and goes on from there.
  if (_onMilestones && !(modifiers & Qt::ShiftModifier))
    _lead = _position;
  if (modifiers & Qt::ControlModifier)
    delta *= FINE_FACTOR;
  _lead += delta;
  _place(modifiers);
  return _position;
}

void SliderMotion::_place(Qt::KeyboardModifiers modifiers)
{
  _onMilestones = modifiers & Qt::ShiftModifier;
  const double led = qBound(COURSE_START, _lead, COURSE_END);
  _position = _onMilestones ? nearestMilestone(led, _start, _default) : led;
}

QList<double> SliderMotion::milestones(double start, double defaultPosition)
{
  QList<double> result { COURSE_START, COURSE_END, start };
  if (defaultPosition >= COURSE_START && defaultPosition <= COURSE_END)
    result << defaultPosition;
  for (int step = 1; start - step * MILESTONE_SPACING > COURSE_START; step++)
    result << start - step * MILESTONE_SPACING;
  for (int step = 1; start + step * MILESTONE_SPACING < COURSE_END; step++)
    result << start + step * MILESTONE_SPACING;
  std::sort(result.begin(), result.end());
  // Without the ones that fall on another, such as the default value at the start.
  QList<double> distinct;
  for (double milestone : result) {
    if (distinct.isEmpty() || milestone - distinct.last() > SAME_MILESTONE)
      distinct << milestone;
  }
  return distinct;
}

double SliderMotion::nearestMilestone(double position, double start, double defaultPosition)
{
  double nearest = COURSE_START;
  for (double milestone : milestones(start, defaultPosition)) {
    if (std::fabs(milestone - position) < std::fabs(nearest - position))
      nearest = milestone;
  }
  return nearest;
}

// ---------------------------------------------------------------------------------------------
// SliderGesture

SliderGesture::SliderGesture(QObject* parent)
  : QObject(parent),
    _lastPointer(COURSE_START),
    _pressed(false)
{
}

void SliderGesture::press(double pointer, double handle, bool onHandle, double defaultPosition,
                          Qt::KeyboardModifiers modifiers)
{
  _pressed = true;
  _lastPointer = pointer;
  // Grabbed: the handle goes on from where it is. Elsewhere, it jumps under the pointer.
  const bool grab = onHandle || (modifiers & Qt::ControlModifier);
  _motion.begin(handle, defaultPosition, grab ? handle : pointer, modifiers);
  if (_motion.position() != handle)
    emit moved(_motion.position());
}

void SliderGesture::move(double pointer, Qt::KeyboardModifiers modifiers)
{
  if (!_pressed)
    return;
  const double before = _motion.position();
  const double position = _motion.moveBy(pointer - _lastPointer, modifiers);
  _lastPointer = pointer;
  if (position != before)
    emit moved(position);
}

void SliderGesture::release()
{
  _pressed = false;
}

}
