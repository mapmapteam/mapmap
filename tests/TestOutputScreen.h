/*
 * TestOutputScreen.h
 *
 * Unit tests for finding the output screen again (src/gui/OutputScreen): a
 * screen present, absent, plugged in again in another order, two screens of
 * the same model. No screen is needed: the screens are described by hand.
 *
 * (c) 2026 MapMap contributors
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef TEST_OUTPUT_SCREEN_H_
#define TEST_OUTPUT_SCREEN_H_

#include <QtTest/QtTest>

class TestOutputScreen : public QObject
{
  Q_OBJECT

private slots:
  void findsPresentScreen();
  void doesNotFindAbsentScreen();
  void findsScreenPluggedInAnotherOrder();
  void tellsSameModelApartBySerialNumber();
  void tellsSameModelApartByName();
  void tellsSameModelApartByPosition();
  void findsScreenOnAnotherConnector();
  void findsNothingForEmptyIdentity();
  void findsScreenByNameOrNumber();
  void readsWhatItWrites();
  void readsModeNames();
};

#endif /* TEST_OUTPUT_SCREEN_H_ */
