/*
 * TestGamepad.cpp
 *
 * (c) 2026 MapMap contributors
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "TestGamepad.h"

#include <cmath>

#include "GamepadEvent.h"

using namespace mmp;

namespace {

/// The tolerance of the comparisons of positions.
const double EPSILON = 1e-9;

/// Returns true when two numbers are equal, give or take EPSILON.
bool near(double a, double b)
{
  return std::fabs(a - b) < EPSILON;
}

} // namespace

void TestGamepad::knowsElements()
{
  QVERIFY(isGamepadElement("a"));
  QVERIFY(isGamepadElement("dpright"));
  QVERIFY(isGamepadElement("leftx"));
  QVERIFY(isGamepadElement("righttrigger"));
  QVERIFY(!isGamepadElement("z"));
  QVERIFY(!isGamepadElement(""));

  QVERIFY(isGamepadAxis("lefty"));
  QVERIFY(isGamepadAxis("lefttrigger"));
  QVERIFY(!isGamepadAxis("leftstick"));
  QVERIFY(!isGamepadAxis("dpup"));

  QVERIFY(isGamepadTrigger("lefttrigger"));
  QVERIFY(!isGamepadTrigger("leftx"));

  QCOMPARE(gamepadStickPartner("leftx"), QString("lefty"));
  QCOMPARE(gamepadStickPartner("righty"), QString("rightx"));
  QVERIFY(gamepadStickPartner("lefttrigger").isEmpty());
  QVERIFY(gamepadStickPartner("a").isEmpty());
}

void TestGamepad::namesElements()
{
  QCOMPARE(gamepadElementText("a"), QString("A"));
  QCOMPARE(gamepadElementText("dpright"), QString("D-pad right"));
  QCOMPARE(gamepadElementText("leftx"), QString("Left stick x"));
  QCOMPARE(gamepadElementText("leftshoulder"), QString("Left shoulder"));
  // An unknown name is shown as it is.
  QCOMPARE(gamepadElementText("button17"), QString("button17"));
}

void TestGamepad::showsEvents()
{
  GamepadEvent pressed;
  pressed.kind = GamepadEvent::Button;
  pressed.element = "a";
  pressed.value = 1.0;
  QVERIFY(pressed.isPressed());
  QCOMPARE(pressed.text(), QString("A pressed"));

  GamepadEvent released = pressed;
  released.value = 0.0;
  QVERIFY(!released.isPressed());
  QCOMPARE(released.text(), QString("A released"));
  QVERIFY(released != pressed);

  GamepadEvent axis;
  axis.kind = GamepadEvent::Axis;
  axis.element = "leftx";
  axis.value = 0.8;
  QVERIFY(!axis.isPressed());
  // The number is written in the language of the interface.
  const QLocale previousLocale;
  QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
  QCOMPARE(axis.text(), QString("Left stick x 0.80"));
  QLocale::setDefault(QLocale(QLocale::French, QLocale::Canada));
  QCOMPARE(axis.text(), QString("Left stick x 0,80"));
  QLocale::setDefault(previousLocale);
}

void TestGamepad::readsRawAxes()
{
  QCOMPARE(gamepadAxisPosition(0), 0.0);
  QCOMPARE(gamepadAxisPosition(32767), 1.0);
  // The lowest value is one further from 0 than the highest: still -1.
  QCOMPARE(gamepadAxisPosition(-32768), -1.0);
  QVERIFY(near(gamepadAxisPosition(16384), 16384.0 / 32767.0));
}

void TestGamepad::ignoresTheDeadZone()
{
  QCOMPARE(gamepadStickResponse(QPointF(0.0, 0.0)), QPointF(0.0, 0.0));
  QCOMPARE(gamepadStickResponse(QPointF(0.1, 0.0)), QPointF(0.0, 0.0));
  QCOMPARE(gamepadStickResponse(QPointF(0.0, -GAMEPAD_DEAD_ZONE)), QPointF(0.0, 0.0));
  // Each axis inside the dead zone, but both together beyond it: the stick moves.
  const QPointF diagonal = gamepadStickResponse(QPointF(0.12, 0.12));
  QVERIFY(diagonal.x() > 0.0);
  QVERIFY(diagonal.y() > 0.0);
}

void TestGamepad::squaresTheResponse()
{
  // Pushed fully: 1, in the same direction.
  QVERIFY(near(gamepadStickResponse(QPointF(1.0, 0.0)).x(), 1.0));
  QVERIFY(near(gamepadStickResponse(QPointF(0.0, -1.0)).y(), -1.0));

  // Half way beyond the dead zone: a quarter of the speed.
  const double halfWay = GAMEPAD_DEAD_ZONE + (1.0 - GAMEPAD_DEAD_ZONE) / 2.0;
  QVERIFY(near(gamepadStickResponse(QPointF(halfWay, 0.0)).x(), 0.25));
  QVERIFY(near(gamepadStickResponse(QPointF(-halfWay, 0.0)).x(), -0.25));

  // A stick that goes beyond the circle in a corner stays at 1.
  const QPointF corner = gamepadStickResponse(QPointF(1.0, 1.0));
  QVERIFY(near(std::hypot(corner.x(), corner.y()), 1.0));
}

void TestGamepad::keepsTheDiagonalSmooth()
{
  // The same distance from the centre, in any direction, gives the same speed.
  const double distance = 0.6;
  const QPointF straight = gamepadStickResponse(QPointF(distance, 0.0));
  const double component = distance / std::sqrt(2.0);
  const QPointF diagonal = gamepadStickResponse(QPointF(component, component));
  QVERIFY(near(std::hypot(diagonal.x(), diagonal.y()), straight.x()));
  QVERIFY(near(diagonal.x(), diagonal.y()));
}

void TestGamepad::respondsOnASingleAxis()
{
  QCOMPARE(gamepadAxisResponse(0.0), 0.0);
  QCOMPARE(gamepadAxisResponse(0.1), 0.0);
  QVERIFY(near(gamepadAxisResponse(1.0), 1.0));
  QVERIFY(near(gamepadAxisResponse(-1.0), -1.0));
  const double halfWay = GAMEPAD_DEAD_ZONE + (1.0 - GAMEPAD_DEAD_ZONE) / 2.0;
  QVERIFY(near(gamepadAxisResponse(halfWay), 0.25));
}

void TestGamepad::countsAnAxisAsPressed()
{
  QVERIFY(!gamepadAxisCountsAsPressed(0.0));
  QVERIFY(!gamepadAxisCountsAsPressed(0.49));
  QVERIFY(gamepadAxisCountsAsPressed(GAMEPAD_PRESS_THRESHOLD));
  QVERIFY(gamepadAxisCountsAsPressed(-0.7));
  // A trigger, which only goes from 0 to 1.
  QVERIFY(gamepadAxisCountsAsPressed(1.0));
}
