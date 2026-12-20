/*
 * TextAnimation.h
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

#ifndef TEXT_ANIMATION_H_
#define TEXT_ANIMATION_H_

#include <QPointF>

namespace mmp {

/**
 * The calculation of the animation of a text: what each letter, word or line receives of an
 * animation at a moment. It draws nothing and knows nothing of fonts: the Text generator gives
 * it a number of units and a time, and places its letters as it answers.
 *
 * Each unit starts from a pose of its own, hidden or not, moved to a side, turned, smaller or
 * larger, and comes to its place with an easing. A text arrives in a duration, whatever its
 * length: its units come one after the other, and the stagger says how much: at 0, they all
 * come together, each taking the whole duration; at 1, each comes once the one before has
 * arrived. Once all are there, the text holds, then may leave the same way played backwards,
 * and the whole may loop.
 *
 * The selection of the units (rangeValue(), shapeValue() and ease()) and the easing Smooth are
 * rewritten from EffectCraft (https://github.com/storytold/effectcraft, (c) 2026 ArtCraft Team
 * and the EffectCraft contributors, MIT or Apache 2.0 licence): its file
 * crates/text/src/selectors.rs and its preset Fade Up Characters. Like it, the selection
 * follows the range selector of After Effects. The easings Overshoot, Elastic and Bounce are
 * the easing equations of Robert Penner (Back, Elastic and Bounce, easing out; (c) 2001 Robert
 * Penner, MIT licence).
 */
namespace TextAnimation {

/// How the selection varies across a range of units.
enum Shape {
  /// Every unit of the range, with an edge more or less soft.
  Square,
  /// From nothing at the start of the range to everything at its end, and beyond.
  RampUp,
  /// From everything at the start of the range, and before, to nothing at its end.
  RampDown,
  /// Everything in the middle of the range, nothing at its ends, in straight lines.
  Triangle,
  /// As Triangle, along half a circle.
  Round,
  /// As Triangle, along a smooth step.
  SmoothStep
};

/// A range of units and how it selects them. The start, the end and the offset are shares of
/// the number of units: 0 before the first one, 1 after the last one.
struct Range
{
  double start = 0.0;
  double end = 1.0;
  /// Added to the start and to the end: animating it moves the range across the units.
  double offset = 0.0;
  /// What a unit fully selected receives, from -1 to 1.
  double amount = 1.0;
  Shape shape = Square;
  /// Width of the soft edge of a Square range, in units, from 0 (hard) to 1.
  double smoothness = 1.0;
  /// From -1 to 1: positive values slow the change near a full selection (high) or near
  /// none (low); negative values make it more abrupt.
  double easeHigh = 0.0;
  double easeLow = 0.0;
};

/// Returns the selection of a shape at f, which is 0 at the start of a range and 1 at its end.
double shapeValue(Shape shape, double f);

/// Returns the selection v, from 0 to 1, bent by the eases high and low (see Range).
double ease(double v, double high, double low);

/// Returns the selection of the unit at index, among count units, by a range: 1 when fully
/// selected, 0 when not at all.
double rangeValue(const Range& range, int index, int count);

/// How a unit comes to its place.
enum Easing {
  /// At a steady pace.
  Linear,
  /// Gently at its start and at its end, as Fade Up Characters of EffectCraft.
  Smooth,
  /// Goes past its place, then comes back.
  Overshoot,
  /// Swings around its place a few times, as a spring.
  Elastic,
  /// Bounces on its place, as a ball that falls and settles.
  Bounce,
  /// At once: the units show one after the other, evenly along the duration, as a typewriter.
  /// They do not move: the pose they would start from does not count, and they are hidden
  /// until their turn.
  Instant
};

/// Returns where a unit stands with an easing when it has gone through a share of its time,
/// from 0 to 1: 0 at its start, 1 at its place. Overshoot and Elastic go beyond 1 on the way.
double easingValue(Easing easing, double progress);

/// The side a unit comes from, one size of the letters away from its place, if any.
enum Side { NoSide, Below, Above, Left, Right };

/// Where a unit stands and how it shows at a moment, compared with its place in the text.
struct Pose
{
  /// From 0, hidden, to 1, as drawn.
  double opacity = 1.0;
  /// Move from its place, in sizes of the letters: x to the right, y down.
  QPointF shift;
  /// Turn around its centre, in degrees, clockwise.
  double rotation = 0.0;
  /// Size around its centre: 1 is its own.
  double scale = 1.0;

  /// Returns true when the unit is at its place, as drawn.
  bool isAtRest() const;
};

/// What the person sets: the pose each unit starts from, how it comes to its place, the pace
/// and what follows the arrival.
struct Animation
{
  /// False when the text is still.
  bool animated = false;
  /// True when each unit starts hidden.
  bool fade = true;
  /// The side each unit starts on, how much it is turned then, in degrees, clockwise, and its
  /// size then: 0 grows it from nothing.
  Side from = NoSide;
  double rotation = 0.0;
  double scale = 1.0;
  Easing easing = Smooth;
  /// Seconds that the whole text takes to arrive.
  double duration = 1.5;
  /// From 0, every unit at once, to 1, each unit once the one before has arrived. Instant
  /// units cannot overlap: the stagger does not count for them.
  double stagger = 0.5;
  /// Seconds that the text stays once all its units are there.
  double hold = 5.0;
  /// True when the text leaves after the hold, the same way played backwards.
  bool exit = false;
  /// True when the whole starts again at its end.
  bool loop = false;
};

/// Returns the seconds that count units take to arrive: the duration, or none when still.
double entryLength(const Animation& animation, int count);

/// Returns the seconds that one unit among count takes to arrive, and the seconds between the
/// start of a unit and that of the next one. An Instant unit takes no time: the units show
/// evenly along the duration, the first at once and the last at its end.
double unitLength(const Animation& animation, int count);
double unitDelay(const Animation& animation, int count);

/// Returns the seconds of one round: the arrival, the hold when something follows it, and
/// the departure when the text leaves.
double cycleLength(const Animation& animation, int count);

/// Returns true once nothing moves any more at the given time, in seconds since the start: a
/// text that plays once has arrived, or has left. A text that loops never ends; a still one
/// ends at once.
bool isOver(const Animation& animation, int count, double time);

/// Returns true while the text is away at the given time: it left, and does not loop.
bool isGone(const Animation& animation, int count, double time);

/// Returns the pose of the unit at index, among count units, at the given time, in seconds
/// since the start.
Pose poseAt(const Animation& animation, int index, int count, double time);

} // namespace TextAnimation

} // namespace mmp

#endif /* TEXT_ANIMATION_H_ */
