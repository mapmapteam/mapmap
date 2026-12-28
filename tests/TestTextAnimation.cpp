/*
 * TestTextAnimation.cpp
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

#include "TestTextAnimation.h"

#include "TextAnimation.h"

using namespace mmp;
using namespace mmp::TextAnimation;

namespace {

/// Most difference allowed between a value computed and the one expected.
const double TOLERANCE = 1e-9;

/// Compares two real numbers, within TOLERANCE.
#define COMPARE_REAL(actual, expected) \
  QVERIFY2(qAbs((actual) - (expected)) < TOLERANCE, \
           qPrintable(QStringLiteral("%1 instead of %2").arg(actual).arg(expected)))

/// Returns a range of a shape, from start to end.
Range rangeOf(double start, double end, Shape shape)
{
  Range range;
  range.start = start;
  range.end = end;
  range.shape = shape;
  return range;
}

/// Three units that arrive in two seconds, each starting when the one before is halfway: each
/// takes one second, and they start half a second apart.
const int N_UNITS = 3;
const double ENTRY = 2.0;
const double STAGGER = 0.5;
const double UNIT_LENGTH = 1.0;
const double DELAY = 0.5;
const double HOLD = 3.0;

/// Returns an animation of units that fade in with an easing, at a steady pace by default, so
/// that their opacity tells how far they are.
Animation animationOf(Easing easing = Linear)
{
  Animation animation;
  animation.animated = true;
  animation.easing = easing;
  animation.duration = ENTRY;
  animation.stagger = STAGGER;
  animation.hold = HOLD;
  return animation;
}

/// The easings that take time to bring a unit to its place.
const Easing GRADUAL_EASINGS[] = { Linear, Smooth, Overshoot, Elastic, Bounce };

/// A share of the time, in steps, to follow an easing.
const int EASING_STEPS = 100;

} // namespace

void TestTextAnimation::squareRangeCoversUnitsPartly()
{
  // Four units and a range from 0 to 0.375: the first is whole, the second half, the third out.
  const Range range = rangeOf(0.0, 0.375, Square);
  COMPARE_REAL(rangeValue(range, 0, 4), 1.0);
  COMPARE_REAL(rangeValue(range, 1, 4), 0.5);
  QCOMPARE(rangeValue(range, 2, 4), 0.0);

  // Without smoothness, the edge is hard, at the centre of a unit.
  Range hard = range;
  hard.smoothness = 0.0;
  QCOMPARE(rangeValue(hard, 1, 4), 1.0);
  hard.end = 0.3;
  QCOMPARE(rangeValue(hard, 1, 4), 0.0);

  // A range selects everything by default.
  for (int i = 0; i < 7; i++)
    COMPARE_REAL(rangeValue(Range(), i, 7), 1.0);
}

void TestTextAnimation::shapesHaveTheirProfiles()
{
  const int n = 5;
  double previous = -1.0;
  for (int i = 0; i < n; i++)
  {
    const double up = rangeValue(rangeOf(0.0, 1.0, RampUp), i, n);
    QVERIFY(up > previous);
    previous = up;
  }
  COMPARE_REAL(rangeValue(rangeOf(0.0, 1.0, RampUp), 0, n), 0.1);
  COMPARE_REAL(rangeValue(rangeOf(0.0, 1.0, RampUp), 4, n), 0.9);
  COMPARE_REAL(rangeValue(rangeOf(0.0, 1.0, RampDown), 0, n), 0.9);

  const double triangleEnd = rangeValue(rangeOf(0.0, 1.0, Triangle), 0, n);
  COMPARE_REAL(rangeValue(rangeOf(0.0, 1.0, Triangle), 2, n), 1.0);
  COMPARE_REAL(rangeValue(rangeOf(0.0, 1.0, Triangle), 4, n), triangleEnd);
  QVERIFY(triangleEnd < 0.5);
  // Round bulges above Triangle, SmoothStep eases below it.
  QVERIFY(rangeValue(rangeOf(0.0, 1.0, Round), 0, n) > triangleEnd);
  QVERIFY(rangeValue(rangeOf(0.0, 1.0, SmoothStep), 0, n) < triangleEnd);

  // A ramp up holds after its end, a ramp down before its start; the others select nothing outside.
  QCOMPARE(rangeValue(rangeOf(0.0, 0.2, RampUp), 4, n), 1.0);
  QCOMPARE(rangeValue(rangeOf(0.8, 1.0, RampDown), 0, n), 1.0);
  QCOMPARE(rangeValue(rangeOf(0.0, 0.2, Triangle), 4, n), 0.0);

  // The offset moves the range.
  Range moved = rangeOf(0.0, 0.2, Square);
  moved.offset = 0.6;
  QCOMPARE(rangeValue(moved, 0, n), 0.0);
  COMPARE_REAL(rangeValue(moved, 3, n), 1.0);

  // The amount scales the selection, and may turn it over.
  Range negative;
  negative.amount = -0.5;
  COMPARE_REAL(rangeValue(negative, 2, n), -0.5);
}

void TestTextAnimation::easesBendTheSelection()
{
  QCOMPARE(ease(0.3, 0.0, 0.0), 0.3);
  COMPARE_REAL(ease(0.0, 1.0, 1.0), 0.0);
  COMPARE_REAL(ease(1.0, 1.0, 1.0), 1.0);

  // A full ease low flattens the start, a full ease high the top.
  QVERIFY(ease(0.1, 0.0, 1.0) < 0.1);
  QVERIFY(ease(0.9, 1.0, 0.0) > 0.9);
  // A negative ease makes the change abrupt.
  QVERIFY(ease(0.1, 0.0, -1.0) > 0.1);

  // The selection never goes back.
  const int steps = 20;
  double previous = 0.0;
  for (int i = 0; i <= steps; i++)
  {
    const double value = ease(double(i) / steps, -1.0, 1.0);
    QVERIFY(value >= previous);
    previous = value;
  }
}

void TestTextAnimation::unitsArriveOneAfterTheOther()
{
  const Animation timing = animationOf();
  COMPARE_REAL(entryLength(timing, N_UNITS), ENTRY);
  COMPARE_REAL(unitLength(timing, N_UNITS), UNIT_LENGTH);
  COMPARE_REAL(unitDelay(timing, N_UNITS), DELAY);

  // A quarter of a second in: the first unit is a quarter there, the others have not started.
  COMPARE_REAL(poseAt(timing, 0, N_UNITS, 0.25).opacity, 0.25);
  COMPARE_REAL(poseAt(timing, 1, N_UNITS, 0.25).opacity, 0.0);
  COMPARE_REAL(poseAt(timing, 2, N_UNITS, 0.25).opacity, 0.0);

  // Each unit starts a delay after the one before.
  COMPARE_REAL(poseAt(timing, 0, N_UNITS, 0.75).opacity, 0.75);
  COMPARE_REAL(poseAt(timing, 1, N_UNITS, 0.75).opacity, 0.25);
  COMPARE_REAL(poseAt(timing, 2, N_UNITS, 0.75).opacity, 0.0);

  // The first one is there after its duration, and stays.
  COMPARE_REAL(poseAt(timing, 0, N_UNITS, 1.5).opacity, 1.0);
  COMPARE_REAL(poseAt(timing, 2, N_UNITS, 1.5).opacity, 0.5);
  for (int i = 0; i < N_UNITS; i++)
    QVERIFY(poseAt(timing, i, N_UNITS, ENTRY).isAtRest());
}

void TestTextAnimation::instantUnitsShowOneAfterTheOther()
{
  // The units show evenly along the duration: the first at once, the last at its end.
  const Animation timing = animationOf(Instant);
  COMPARE_REAL(entryLength(timing, N_UNITS), ENTRY);
  COMPARE_REAL(unitDelay(timing, N_UNITS), ENTRY / (N_UNITS - 1));

  QCOMPARE(poseAt(timing, 0, N_UNITS, 0.25).opacity, 1.0);
  QCOMPARE(poseAt(timing, 1, N_UNITS, 0.25).opacity, 0.0);
  QCOMPARE(poseAt(timing, 2, N_UNITS, 0.25).opacity, 0.0);

  QCOMPARE(poseAt(timing, 1, N_UNITS, 1.25).opacity, 1.0);
  QCOMPARE(poseAt(timing, 2, N_UNITS, 1.25).opacity, 0.0);

  QCOMPARE(poseAt(timing, 2, N_UNITS, 1.99).opacity, 0.0);
  QCOMPARE(poseAt(timing, 2, N_UNITS, ENTRY).opacity, 1.0);

  // Their pose does not count: hidden until their turn, even without fading, then at their
  // place.
  Animation posed = timing;
  posed.fade = false;
  posed.from = Above;
  posed.rotation = 30.0;
  posed.scale = 0.0;
  QCOMPARE(poseAt(posed, 1, N_UNITS, 0.25).opacity, 0.0);
  QVERIFY(poseAt(posed, 0, N_UNITS, 0.25).isAtRest());

  // The stagger does not count: the units cannot overlap.
  Animation staggered = timing;
  staggered.stagger = 0.0;
  QCOMPARE(poseAt(staggered, 1, N_UNITS, 0.25).opacity, 0.0);
}

void TestTextAnimation::durationHoldsWhateverTheLength()
{
  // Twice as many units arrive in the same time: each goes faster.
  const Animation timing = animationOf();
  COMPARE_REAL(entryLength(timing, 2 * N_UNITS), ENTRY);
  QVERIFY(unitLength(timing, 2 * N_UNITS) < UNIT_LENGTH);
  for (int i = 0; i < 2 * N_UNITS; i++)
    QVERIFY(poseAt(timing, i, 2 * N_UNITS, ENTRY).isAtRest());
  QVERIFY(poseAt(timing, 2 * N_UNITS - 1, 2 * N_UNITS, ENTRY - 0.1).opacity < 1.0);

  // A stagger of 100 %: each unit once the one before has arrived.
  Animation sequential = animationOf();
  sequential.stagger = 1.0;
  COMPARE_REAL(unitLength(sequential, 4), ENTRY / 4);
  COMPARE_REAL(poseAt(sequential, 0, 4, ENTRY / 4).opacity, 1.0);
  COMPARE_REAL(poseAt(sequential, 1, 4, ENTRY / 4).opacity, 0.0);
}

void TestTextAnimation::everyUnitArrivesTogetherWithoutStagger()
{
  Animation timing = animationOf();
  timing.stagger = 0.0;
  COMPARE_REAL(unitLength(timing, N_UNITS), ENTRY);
  for (int i = 0; i < N_UNITS; i++)
    COMPARE_REAL(poseAt(timing, i, N_UNITS, ENTRY / 2).opacity, 0.5);

  // Without duration, everything is there at once.
  timing.duration = 0.0;
  for (int i = 0; i < N_UNITS; i++)
    QCOMPARE(poseAt(timing, i, N_UNITS, 0.01).opacity, 1.0);
  timing.easing = Instant;
  for (int i = 0; i < N_UNITS; i++)
    QCOMPARE(poseAt(timing, i, N_UNITS, 0.01).opacity, 1.0);
}

void TestTextAnimation::unitsStartFromTheirPoseAndEndAtRest()
{
  for (Easing easing : GRADUAL_EASINGS)
  {
    Animation animation = animationOf(easing);
    animation.from = Left;
    animation.rotation = 30.0;
    animation.scale = 0.5;
    const QString message = QStringLiteral("easing %1").arg(easing);
    const Pose start = poseAt(animation, 0, N_UNITS, 0.0);
    QVERIFY2(start.opacity == 0.0, qPrintable(message));
    QVERIFY2(start.shift == QPointF(-1, 0), qPrintable(message));
    QVERIFY2(qAbs(start.rotation - 30.0) < TOLERANCE, qPrintable(message));
    QVERIFY2(qAbs(start.scale - 0.5) < TOLERANCE, qPrintable(message));
    for (int i = 0; i < N_UNITS; i++)
      QVERIFY2(poseAt(animation, i, N_UNITS, ENTRY).isAtRest(), qPrintable(message));

    // Without fading, it shows from the start.
    animation.fade = false;
    QVERIFY2(poseAt(animation, 0, N_UNITS, 0.0).opacity == 1.0, qPrintable(message));
  }

  // One size of the letters away, on the side chosen, or at its place.
  Animation animation = animationOf();
  QCOMPARE(poseAt(animation, 0, N_UNITS, 0.0).shift, QPointF());
  animation.from = Below;
  QCOMPARE(poseAt(animation, 0, N_UNITS, 0.0).shift, QPointF(0, 1));
  animation.from = Above;
  QCOMPARE(poseAt(animation, 0, N_UNITS, 0.0).shift, QPointF(0, -1));
  animation.from = Right;
  QCOMPARE(poseAt(animation, 0, N_UNITS, 0.0).shift, QPointF(1, 0));

  // Halfway there, along Smooth, it has turned back by half, its eases being the same at both
  // ends.
  animation.easing = Smooth;
  animation.rotation = -30.0;
  COMPARE_REAL(poseAt(animation, 0, N_UNITS, UNIT_LENGTH / 2).rotation, -15.0);
}

void TestTextAnimation::easingsHaveTheirProfiles()
{
  // Every easing starts at 0 and ends at 1.
  for (Easing easing : GRADUAL_EASINGS)
  {
    COMPARE_REAL(easingValue(easing, 0.0), 0.0);
    COMPARE_REAL(easingValue(easing, 1.0), 1.0);
  }
  COMPARE_REAL(easingValue(Linear, 0.3), 0.3);
  COMPARE_REAL(easingValue(Smooth, 0.5), 0.5);
  QVERIFY(easingValue(Smooth, 0.1) < 0.1);
  QCOMPARE(easingValue(Instant, 0.0), 0.0);
  QCOMPARE(easingValue(Instant, 0.01), 1.0);

  // Overshoot goes past its place, about 10 %, once; Elastic swings beyond it; Bounce never
  // goes past it, but touches it, then comes down to three quarters.
  double highest = 0.0;
  for (int i = 0; i <= EASING_STEPS; i++)
  {
    const double x = double(i) / EASING_STEPS;
    highest = qMax(highest, easingValue(Overshoot, x));
    QVERIFY(easingValue(Bounce, x) <= 1.0 + TOLERANCE);
  }
  QVERIFY(highest > 1.09 && highest < 1.11);
  QVERIFY(easingValue(Elastic, 0.1) > 1.2);
  COMPARE_REAL(easingValue(Bounce, 1.0 / 2.75), 1.0);
  COMPARE_REAL(easingValue(Bounce, 1.5 / 2.75), 0.75);
}

void TestTextAnimation::overshootGrowsPastItsSize()
{
  // The preset Bounce: from nothing, past its size, then back to it; it shows in the first half
  // of its time, so that it does not flicker.
  Animation animation = animationOf(Overshoot);
  animation.scale = 0.0;
  animation.duration = 1.0;
  animation.stagger = 0.0;
  double largest = 0.0;
  for (int i = 0; i <= EASING_STEPS; i++)
    largest = qMax(largest, poseAt(animation, 0, 1, double(i) / EASING_STEPS).scale);
  QVERIFY(largest > 1.05);
  COMPARE_REAL(poseAt(animation, 0, 1, 0.25).opacity, 0.5);
  QCOMPARE(poseAt(animation, 0, 1, 0.5).opacity, 1.0);
  QCOMPARE(poseAt(animation, 0, 1, 0.75).opacity, 1.0);
  QVERIFY(poseAt(animation, 0, 1, 1.0).isAtRest());
}

void TestTextAnimation::textHoldsThenLeavesBackwards()
{
  Animation timing = animationOf();
  timing.exit = true;
  const double cycle = 2 * ENTRY + HOLD;
  COMPARE_REAL(cycleLength(timing, N_UNITS), cycle);

  // The text stays whole during the hold.
  for (int i = 0; i < N_UNITS; i++)
    QVERIFY(poseAt(timing, i, N_UNITS, ENTRY + HOLD / 2).isAtRest());
  QVERIFY(!isOver(timing, N_UNITS, ENTRY + HOLD / 2));

  // It leaves as it came, played backwards: the last unit goes first.
  const double leaving = ENTRY + HOLD + 0.25;
  COMPARE_REAL(poseAt(timing, 0, N_UNITS, leaving).opacity, 1.0);
  COMPARE_REAL(poseAt(timing, 2, N_UNITS, leaving).opacity, 0.75);
  COMPARE_REAL(poseAt(timing, 0, N_UNITS, cycle - 0.5).opacity, 0.5);
  COMPARE_REAL(poseAt(timing, 1, N_UNITS, cycle - 0.5).opacity, 0.0);

  // Then it is away, and nothing moves any more.
  QVERIFY(!isGone(timing, N_UNITS, cycle - 0.5));
  QVERIFY(isGone(timing, N_UNITS, cycle));
  QVERIFY(isOver(timing, N_UNITS, cycle));
  for (int i = 0; i < N_UNITS; i++)
    QCOMPARE(poseAt(timing, i, N_UNITS, cycle + 1.0).opacity, 0.0);
}

void TestTextAnimation::onceEndsAndLoopStartsAgain()
{
  // Once, without departure: the text has arrived and stays; the hold does not count.
  Animation timing = animationOf();
  COMPARE_REAL(cycleLength(timing, N_UNITS), ENTRY);
  QVERIFY(!isOver(timing, N_UNITS, ENTRY - 0.1));
  QVERIFY(isOver(timing, N_UNITS, ENTRY));
  QVERIFY(!isGone(timing, N_UNITS, ENTRY + 100.0));
  QVERIFY(poseAt(timing, 0, N_UNITS, ENTRY + 100.0).isAtRest());

  // In a loop, the text arrives again after the hold.
  timing.loop = true;
  const double cycle = ENTRY + HOLD;
  COMPARE_REAL(cycleLength(timing, N_UNITS), cycle);
  QVERIFY(!isOver(timing, N_UNITS, 10 * cycle));
  COMPARE_REAL(poseAt(timing, 0, N_UNITS, cycle + 0.25).opacity, 0.25);
  COMPARE_REAL(poseAt(timing, 1, N_UNITS, 3 * cycle + 0.75).opacity, 0.25);

  // With a departure, it arrives again once it has left.
  timing.exit = true;
  const double longCycle = 2 * ENTRY + HOLD;
  COMPARE_REAL(cycleLength(timing, N_UNITS), longCycle);
  QVERIFY(!isGone(timing, N_UNITS, longCycle));
  COMPARE_REAL(poseAt(timing, 0, N_UNITS, longCycle + 0.25).opacity, 0.25);
}

void TestTextAnimation::noAnimationLeavesTheTextStill()
{
  Animation timing = animationOf();
  timing.animated = false;
  QCOMPARE(entryLength(timing, N_UNITS), 0.0);
  QVERIFY(isOver(timing, N_UNITS, 0.0));
  QVERIFY(!isGone(timing, N_UNITS, 100.0));
  QVERIFY(poseAt(timing, 0, N_UNITS, 0.0).isAtRest());
  QVERIFY(poseAt(timing, 2, N_UNITS, 0.3).isAtRest());

  // A text without unit has nothing to bring.
  QVERIFY(isOver(animationOf(), 0, 0.0));
}
