/*
 * TestGamepad.h
 *
 * Unit tests for what a game controller sends (src/core/GamepadEvent): the names of its
 * elements, the position of an axis, the round dead zone of a stick, its squared response,
 * and when an axis counts as pressed. No controller is needed.
 *
 * (c) 2026 MapMap contributors
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef TEST_GAMEPAD_H_
#define TEST_GAMEPAD_H_

#include <QtTest/QtTest>

class TestGamepad: public QObject
{
  Q_OBJECT

private slots:
  void knowsElements();
  void namesElements();
  void showsEvents();
  void readsRawAxes();
  void ignoresTheDeadZone();
  void squaresTheResponse();
  void keepsTheDiagonalSmooth();
  void respondsOnASingleAxis();
  void countsAnAxisAsPressed();
};

#endif /* TEST_GAMEPAD_H_ */
