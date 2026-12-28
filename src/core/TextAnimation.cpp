/*
 * TextAnimation.cpp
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

#include "TextAnimation.h"

#include <QtGlobal>
#include <cmath>

namespace mmp {

namespace TextAnimation {

namespace {

/// Below this, a width of range, a duration or a delay counts as none.
const double EPSILON = 1e-12;

/// Share of the control points of the Bezier curve of ease(): a third of the way, when the
/// curve is a straight line.
const double BEZIER_THIRD = 1.0 / 3.0;

/// A unit that slides comes from one size of the letters away.
const double SIDE_DISTANCE = 1.0;

/// The eases of the easing Smooth, those of the preset Fade Up Characters of EffectCraft: 50 %
/// high and low.
const double SMOOTH_EASE = 0.5;

/// A unit that goes past its place, swings or bounces is fully shown in the first share of its
/// time, so that it does not flicker while it moves around its place.
const double SPRING_FADE_SHARE = 0.5;

/// The constants of the easing equations of Robert Penner: Back, for Overshoot, goes 10 % past
/// its place; Elastic swings over a third of a turn, its swings fading by a factor of two at
/// each tenth of its time; Bounce falls with a gravity of 7.5625 and bounces three times, each
/// bounce on a share of the time given by 2.75.
const double BACK_OVERSHOOT = 1.70158;
const double ELASTIC_DECAY = 10.0;
const double ELASTIC_FREQUENCY = 10.0;
const double ELASTIC_PHASE = 0.75;
const double ELASTIC_PERIOD = 2.0 * M_PI / 3.0;
const double BOUNCE_GRAVITY = 7.5625;
const double BOUNCE_SPAN = 2.75;
const double BOUNCE_FIRST_END = 1.0;
const double BOUNCE_SECOND_MIDDLE = 1.5;
const double BOUNCE_SECOND_END = 2.0;
const double BOUNCE_THIRD_MIDDLE = 2.25;
const double BOUNCE_THIRD_END = 2.5;
const double BOUNCE_FOURTH_MIDDLE = 2.625;
const double BOUNCE_SECOND_HEIGHT = 0.75;
const double BOUNCE_THIRD_HEIGHT = 0.9375;
const double BOUNCE_FOURTH_HEIGHT = 0.984375;

/// Returns true when an easing goes around the place of a unit before it settles.
bool isSpring(Easing easing)
{
  return easing == Overshoot || easing == Elastic || easing == Bounce;
}

/// Returns the move of a unit that starts on a side.
QPointF shiftOf(Side side)
{
  switch (side) {
  case Below: return QPointF(0, SIDE_DISTANCE);
  case Above: return QPointF(0, -SIDE_DISTANCE);
  case Left:  return QPointF(-SIDE_DISTANCE, 0);
  case Right: return QPointF(SIDE_DISTANCE, 0);
  default:    return QPointF();
  }
}

/// Returns how much the unit at index is still away from its place, from 1 (not started) to 0
/// (arrived), in a straight line, entryTime seconds after the first unit started.
///
/// It is the selection of a range that ramps up and moves across the units: wide of the units
/// that arrive at the same time, the length of a unit over the delay, and moved by one unit at
/// each delay. Instant units have no ramp: the range hides those whose turn has not come.
double selectionAt(const Animation& animation, int index, int count, double entryTime)
{
  const int n = qMax(1, count);
  const double length = unitLength(animation, n);
  const double delay = unitDelay(animation, n);
  if (animation.easing == Instant)
  {
    if (delay <= EPSILON)
      return 0.0;
    Range range;
    range.smoothness = 0.0;
    range.start = (entryTime / delay + 0.5) / n;
    range.end = qMax(1.0, range.start) + 1.0;
    return rangeValue(range, index, n);
  }

  if (delay <= EPSILON)
  {
    // Every unit at once: the ramp is as wide as one wishes.
    if (length <= EPSILON)
      return entryTime > 0 ? 0.0 : 1.0;
    return shapeValue(RampUp, 1.0 - entryTime / length);
  }

  Range range;
  range.shape = RampUp;
  range.start = 0.0;
  range.end = length / (delay * n);
  range.offset = (0.5 - length / delay + entryTime / delay) / n;
  return rangeValue(range, index, n);
}

/// Where a text is in its round.
struct Moment
{
  /// True when the text left and does not come back.
  bool gone = false;
  /// True when every unit is at its place.
  bool atRest = false;
  /// Seconds since the first unit started to arrive; while the text leaves, it counts down.
  double entryTime = 0.0;
};

Moment momentAt(const Animation& animation, int count, double time)
{
  Moment moment;
  const double entry = entryLength(animation, count);
  const double cycle = cycleLength(animation, count);
  if (!animation.animated || count <= 0 || cycle <= EPSILON)
  {
    moment.atRest = true;
    return moment;
  }

  double t = qMax(0.0, time);
  if (animation.loop)
    t = std::fmod(t, cycle);

  if (t < entry)
  {
    moment.entryTime = t;
    return moment;
  }
  const double hold = qMax(0.0, animation.hold);
  if (!animation.exit || t < entry + hold)
  {
    moment.atRest = true;
    return moment;
  }
  if (t < cycle)
  {
    moment.entryTime = cycle - t;
    return moment;
  }
  moment.gone = true;
  return moment;
}

} // namespace

double shapeValue(Shape shape, double f)
{
  const bool inside = (f >= 0.0 && f <= 1.0);
  switch (shape) {
  case Square:
    return inside ? 1.0 : 0.0;
  // The ramps keep the value of their ends outside the range.
  case RampUp:
    return qBound(0.0, f, 1.0);
  case RampDown:
    return 1.0 - qBound(0.0, f, 1.0);
  default:
    break;
  }
  if (!inside)
    return 0.0;

  // From -1 at the start of the range to 1 at its end.
  const double centred = 2.0 * f - 1.0;
  switch (shape) {
  case Triangle:
    return 1.0 - std::abs(centred);
  case Round:
    return std::sqrt(qMax(0.0, 1.0 - centred * centred));
  case SmoothStep:
  {
    const double t = 1.0 - std::abs(centred);
    return t * t * (3.0 - 2.0 * t);
  }
  default:
    return 0.0;
  }
}

double ease(double v, double high, double low)
{
  if (high == 0.0 && low == 0.0)
    return v;
  // A cubic Bezier curve from 0 to 1, whose control points the eases move.
  const double t = qBound(0.0, v, 1.0);
  const double p1 = (1.0 - qBound(-1.0, low, 1.0)) * BEZIER_THIRD;
  const double p2 = 1.0 - (1.0 - qBound(-1.0, high, 1.0)) * BEZIER_THIRD;
  const double u = 1.0 - t;
  return 3.0 * u * u * t * p1 + 3.0 * u * t * t * p2 + t * t * t;
}

double rangeValue(const Range& range, int index, int count)
{
  const double n = qMax(1, count);
  double start = qMin(range.start, range.end) + range.offset;
  double end = qMax(range.start, range.end) + range.offset;
  const double unit = 1.0 / n;
  const double centre = (index + 0.5) * unit;
  const bool empty = (end - start <= EPSILON);

  double value = 0.0;
  if (range.shape == Square)
  {
    // The edge is soft over the width given by the smoothness, around the centre of a unit.
    const double width = qBound(0.0, range.smoothness, 1.0) * unit;
    auto edge = [width](double distance) {
      if (width > EPSILON)
        return qBound(0.0, distance / width + 0.5, 1.0);
      return distance >= 0.0 ? 1.0 : 0.0;
    };
    value = empty ? 0.0 : qMin(edge(centre - start), edge(end - centre));
  }
  else if (empty)
  {
    // A range without width: the ramps step there, the other shapes select nothing.
    if (range.shape == RampUp)
      value = (centre >= start) ? 1.0 : 0.0;
    else if (range.shape == RampDown)
      value = (centre < start) ? 1.0 : 0.0;
  }
  else
  {
    value = ease(shapeValue(range.shape, (centre - start) / (end - start)), range.easeHigh, range.easeLow);
  }
  return value * range.amount;
}

double easingValue(Easing easing, double progress)
{
  const double x = qBound(0.0, progress, 1.0);
  switch (easing) {
  case Smooth:
    return ease(x, SMOOTH_EASE, SMOOTH_EASE);
  case Overshoot:
  {
    const double u = x - 1.0;
    return 1.0 + (BACK_OVERSHOOT + 1.0) * u * u * u + BACK_OVERSHOOT * u * u;
  }
  case Elastic:
    if (x <= 0.0 || x >= 1.0)
      return x;
    return std::pow(2.0, -ELASTIC_DECAY * x) * std::sin((x * ELASTIC_FREQUENCY - ELASTIC_PHASE) * ELASTIC_PERIOD) + 1.0;
  case Bounce:
  {
    // A parabola for the fall, then one for each bounce, each lower and shorter.
    double t = x;
    if (t < BOUNCE_FIRST_END / BOUNCE_SPAN)
      return BOUNCE_GRAVITY * t * t;
    if (t < BOUNCE_SECOND_END / BOUNCE_SPAN)
    {
      t -= BOUNCE_SECOND_MIDDLE / BOUNCE_SPAN;
      return BOUNCE_GRAVITY * t * t + BOUNCE_SECOND_HEIGHT;
    }
    if (t < BOUNCE_THIRD_END / BOUNCE_SPAN)
    {
      t -= BOUNCE_THIRD_MIDDLE / BOUNCE_SPAN;
      return BOUNCE_GRAVITY * t * t + BOUNCE_THIRD_HEIGHT;
    }
    t -= BOUNCE_FOURTH_MIDDLE / BOUNCE_SPAN;
    return BOUNCE_GRAVITY * t * t + BOUNCE_FOURTH_HEIGHT;
  }
  case Instant:
    return x > 0.0 ? 1.0 : 0.0;
  default:
    return x;
  }
}

bool Pose::isAtRest() const
{
  return opacity == 1.0 && shift.isNull() && rotation == 0.0 && scale == 1.0;
}

double entryLength(const Animation& animation, int count)
{
  if (!animation.animated || count <= 0)
    return 0.0;
  return qMax(0.0, animation.duration);
}

double unitLength(const Animation& animation, int count)
{
  if (animation.easing == Instant || count <= 0)
    return 0.0;
  // The duration holds the first unit and, after it, a share of a unit for each other one.
  const double stagger = qBound(0.0, animation.stagger, 1.0);
  return qMax(0.0, animation.duration) / (1.0 + stagger * (count - 1));
}

double unitDelay(const Animation& animation, int count)
{
  if (count <= 1)
    return 0.0;
  if (animation.easing == Instant)
    return qMax(0.0, animation.duration) / (count - 1);
  return qBound(0.0, animation.stagger, 1.0) * unitLength(animation, count);
}

double cycleLength(const Animation& animation, int count)
{
  if (!animation.animated || count <= 0)
    return 0.0;
  const double entry = entryLength(animation, count);
  double cycle = entry;
  if (animation.exit || animation.loop)
    cycle += qMax(0.0, animation.hold);
  if (animation.exit)
    cycle += entry;
  return cycle;
}

bool isOver(const Animation& animation, int count, double time)
{
  const double cycle = cycleLength(animation, count);
  if (!animation.animated || count <= 0 || cycle <= EPSILON)
    return true;
  if (animation.loop)
    return false;
  return time >= cycle;
}

bool isGone(const Animation& animation, int count, double time)
{
  return momentAt(animation, count, time).gone;
}

Pose poseAt(const Animation& animation, int index, int count, double time)
{
  Pose pose;
  const Moment moment = momentAt(animation, count, time);
  if (moment.gone)
  {
    pose.opacity = 0.0;
    return pose;
  }
  if (moment.atRest)
    return pose;

  const double progress = 1.0 - selectionAt(animation, index, count, moment.entryTime);
  // An Instant unit does not move: it is hidden until its turn, then shows at its place.
  if (animation.easing == Instant)
  {
    pose.opacity = progress > 0.0 ? 1.0 : 0.0;
    return pose;
  }
  const double reached = easingValue(animation.easing, progress);
  const double away = 1.0 - reached;
  if (animation.fade)
    pose.opacity = isSpring(animation.easing) ? qMin(1.0, progress / SPRING_FADE_SHARE)
                                             : qBound(0.0, reached, 1.0);
  pose.shift = shiftOf(animation.from) * away;
  pose.rotation = animation.rotation * away;
  pose.scale = animation.scale + (1.0 - animation.scale) * reached;
  return pose;
}

} // namespace TextAnimation

} // namespace mmp
