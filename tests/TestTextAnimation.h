/*
 * TestTextAnimation.h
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

#ifndef TEST_TEXT_ANIMATION_H_
#define TEST_TEXT_ANIMATION_H_

#include <QtTest/QtTest>

/**
 * Tests of the calculation of the animation of a text: the selection of the units, compared
 * with the values of the tests of EffectCraft, then the arrival, the hold and the departure.
 */
class TestTextAnimation : public QObject
{
  Q_OBJECT

private slots:
  // The values of the tests of EffectCraft (crates/text/src/selectors.rs).
  void squareRangeCoversUnitsPartly();
  void shapesHaveTheirProfiles();
  void easesBendTheSelection();

  void unitsArriveOneAfterTheOther();
  void instantUnitsShowOneAfterTheOther();
  void durationHoldsWhateverTheLength();
  void everyUnitArrivesTogetherWithoutStagger();
  void unitsStartFromTheirPoseAndEndAtRest();
  void easingsHaveTheirProfiles();
  void overshootGrowsPastItsSize();
  void textHoldsThenLeavesBackwards();
  void onceEndsAndLoopStartsAgain();
  void noAnimationLeavesTheTextStill();
};

#endif /* TEST_TEXT_ANIMATION_H_ */
