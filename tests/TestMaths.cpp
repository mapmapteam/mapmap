/*
 * TestMaths.cpp
 *
 * (c) 2026 Alexandre Quessy
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "TestMaths.h"

#include "Phase.h"

#include <cmath>

#include "Maths.h"

using namespace mmp;

void TestMaths::degreesRadiansRoundTrip()
{
  QVERIFY(qFuzzyCompare(degreesToRadians(180.0), M_PI));
  QVERIFY(qFuzzyCompare(radiansToDegrees(M_PI), 180.0));
  QVERIFY(qFuzzyCompare(radiansToDegrees(degreesToRadians(57.3)), 57.3));
}

void TestMaths::wrapAroundInt()
{
  // Example taken from the documentation in Maths.h.
  QCOMPARE(wrapAround(-1, 3), 2);
  QCOMPARE(wrapAround(0, 3), 0);
  QCOMPARE(wrapAround(3, 3), 0);
  QCOMPARE(wrapAround(5, 3), 2);
  QCOMPARE(wrapAround(-4, 3), 2);
}

void TestMaths::wrapAroundReal()
{
  QVERIFY(qFuzzyCompare(wrapAround(qreal(-0.5), qreal(1.0)), qreal(0.5)));
  QVERIFY(qFuzzyCompare(wrapAround(qreal(1.5), qreal(1.0)), qreal(0.5)));
  QVERIFY(qFuzzyCompare(wrapAround(qreal(0.25), qreal(1.0)), qreal(0.25)));
}

void TestMaths::squareAndDistance()
{
  QVERIFY(qFuzzyCompare(sq(3.0), 9.0));

  QPointF a(0, 0);
  QPointF b(3, 4);
  QVERIFY(qFuzzyCompare(distSq(a, b), 25.0));
  QVERIFY(qFuzzyCompare(dist(a, b), 5.0));
}

void TestMaths::distanceInside()
{
  QPointF a(0, 0);
  QPointF b(3, 4); // distance 5
  QVERIFY(distIsInside(a, b, 6.0));
  QVERIFY(!distIsInside(a, b, 5.0)); // strictly inside: equal is outside
  QVERIFY(!distIsInside(a, b, 4.0));
}

void TestMaths::booleanXor()
{
  QCOMPARE(xOr(true, false), true);
  QCOMPARE(xOr(false, true), true);
  QCOMPARE(xOr(true, true), false);
  QCOMPARE(xOr(false, false), false);
}

void TestMaths::phaseWrapsAround()
{
  // Forward past the end of the cycle, and backward past its start.
  Phase phase;
  QCOMPARE(phase.value(), 0.0);
  phase.advance(0.75);
  QCOMPARE(phase.value(), 0.75);
  phase.advance(0.5);
  QCOMPARE(phase.value(), 0.25);
  phase.advance(-0.5);
  QCOMPARE(phase.value(), 0.75);
  phase.advance(3.0);
  QCOMPARE(phase.value(), 0.75);
  phase.reset();
  QCOMPARE(phase.value(), 0.0);

  // Ten tenths make a whole cycle, within a few 2^32ths.
  for (int i = 0; i < 10; i++)
    phase.advance(0.1);
  QVERIFY(qMin(phase.value(), 1.0 - phase.value()) < 1e-8);
}

void TestMaths::phaseKeepsItsPrecision()
{
  // A year of turning at two cycles per second, then a quarter: the phase is a quarter,
  // as precisely as at the start.
  const double secondsInAYear = 365.0 * 24 * 3600;
  Phase phase;
  phase.advance(2.0 * secondsInAYear + 0.25);
  QCOMPARE(phase.value(), 0.25);

  // Steps of a 60th of a second at that speed, a million of them (more than four hours).
  Phase stepped;
  const int nSteps = 1000000;
  const double step = 2.0 / 60.0;
  for (int i = 0; i < nSteps; i++)
    stepped.advance(step);
  const double expected = nSteps * step - std::floor(nSteps * step);
  QVERIFY2(qAbs(stepped.value() - expected) < 1e-3, qPrintable(QString::number(stepped.value())));
}

void TestMaths::phaseWaves()
{
  Phase phase;
  phase.advance(0.25);
  QCOMPARE(phase.wave(Phase::Ramp), 0.25);
  QCOMPARE(phase.wave(Phase::ReverseRamp), 0.75);
  QCOMPARE(phase.wave(Phase::Triangle), 0.5);
  QVERIFY(qAbs(phase.wave(Phase::Sine) - 0.5) < 1e-9);
  QCOMPARE(phase.wave(Phase::Square), 0.0);
  phase.advance(0.5);
  QCOMPARE(phase.wave(Phase::Triangle), 0.5);
  QCOMPARE(phase.wave(Phase::Square), 1.0);
  phase.advance(-0.25);
  QCOMPARE(phase.wave(Phase::Sine), 1.0);
  QCOMPARE(phase.wave(Phase::Triangle), 1.0);
}
