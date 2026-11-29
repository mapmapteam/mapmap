/*
 * TestOutputScreen.cpp
 *
 * (c) 2026 MapMap contributors
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "TestOutputScreen.h"

#include "OutputScreen.h"

using namespace mmp;

namespace {

ScreenIdentity screen(const QString& name, const QString& model, const QString& serialNumber,
                      const QPoint& position = QPoint())
{
  ScreenIdentity identity;
  identity.name = name;
  identity.manufacturer = model.isEmpty() ? QString() : QStringLiteral("Maker");
  identity.model = model;
  identity.serialNumber = serialNumber;
  identity.position = position;
  return identity;
}

const ScreenIdentity LAPTOP = screen("Built-in Retina Display", "", "", QPoint(0, 0));
const ScreenIdentity PROJECTOR = screen("EPSON PJ", "EB-1781W", "", QPoint(1512, 0));
const ScreenIdentity MONITOR = screen("DELL U2720Q", "U2720Q", "ABC123", QPoint(-2560, 0));

} // namespace

void TestOutputScreen::findsPresentScreen()
{
  const QList<ScreenIdentity> screens = { LAPTOP, PROJECTOR, MONITOR };
  QCOMPARE(findScreen(LAPTOP, screens), 0);
  QCOMPARE(findScreen(PROJECTOR, screens), 1);
  QCOMPARE(findScreen(MONITOR, screens), 2);
}

void TestOutputScreen::doesNotFindAbsentScreen()
{
  QCOMPARE(findScreen(PROJECTOR, { LAPTOP, MONITOR }), -1);
  QCOMPARE(findScreen(PROJECTOR, {}), -1);
}

void TestOutputScreen::findsScreenPluggedInAnotherOrder()
{
  // Plugged in again, the screens moved in the layout and in the list.
  ScreenIdentity projectorMoved = PROJECTOR;
  projectorMoved.position = QPoint(-1280, 0);
  ScreenIdentity monitorMoved = MONITOR;
  monitorMoved.position = QPoint(1512, 0);
  const QList<ScreenIdentity> screens = { monitorMoved, LAPTOP, projectorMoved };

  QCOMPARE(findScreen(PROJECTOR, screens), 2);
  QCOMPARE(findScreen(MONITOR, screens), 0);
  QCOMPARE(findScreen(LAPTOP, screens), 1);
}

void TestOutputScreen::tellsSameModelApartBySerialNumber()
{
  // macOS gives identical monitors the same name.
  const ScreenIdentity left = screen("DELL U2720Q", "U2720Q", "LEFT1", QPoint(-2560, 0));
  const ScreenIdentity right = screen("DELL U2720Q", "U2720Q", "RIGHT2", QPoint(1512, 0));

  // Swapped in the layout: the serial number wins over the position.
  ScreenIdentity leftNowOnTheRight = left;
  leftNowOnTheRight.position = right.position;
  ScreenIdentity rightNowOnTheLeft = right;
  rightNowOnTheLeft.position = left.position;
  const QList<ScreenIdentity> screens = { rightNowOnTheLeft, LAPTOP, leftNowOnTheRight };

  QCOMPARE(findScreen(left, screens), 2);
  QCOMPARE(findScreen(right, screens), 0);
}

void TestOutputScreen::tellsSameModelApartByName()
{
  // Two projectors without serial number, on two connectors (Linux).
  const ScreenIdentity first = screen("HDMI-1", "EB-1781W", "", QPoint(1920, 0));
  const ScreenIdentity second = screen("HDMI-2", "EB-1781W", "", QPoint(3200, 0));
  const QList<ScreenIdentity> screens = { second, first };

  QCOMPARE(findScreen(first, screens), 1);
  QCOMPARE(findScreen(second, screens), 0);
}

void TestOutputScreen::tellsSameModelApartByPosition()
{
  // Two projectors without serial number and with the same name: only their place tells them apart.
  const ScreenIdentity left = screen("EPSON PJ", "EB-1781W", "", QPoint(1512, 0));
  const ScreenIdentity right = screen("EPSON PJ", "EB-1781W", "", QPoint(2792, 0));
  const QList<ScreenIdentity> screens = { LAPTOP, right, left };

  QCOMPARE(findScreen(left, screens), 2);
  QCOMPARE(findScreen(right, screens), 1);
}

void TestOutputScreen::findsScreenOnAnotherConnector()
{
  // Linux names a screen after its connector: plugged in elsewhere, its name changes.
  const ScreenIdentity projector = screen("HDMI-1", "EB-1781W", "", QPoint(1920, 0));
  const ScreenIdentity sameProjectorElsewhere = screen("DP-2", "EB-1781W", "", QPoint(1920, 0));
  const ScreenIdentity otherScreenOnHdmi1 = screen("HDMI-1", "Other", "", QPoint(0, 0));

  QCOMPARE(findScreen(projector, { LAPTOP, sameProjectorElsewhere }), 1);
  // The same connector is still found when the model changed.
  QCOMPARE(findScreen(projector, { otherScreenOnHdmi1 }), 0);
  // The name comes before the model.
  QCOMPARE(findScreen(projector, { sameProjectorElsewhere, otherScreenOnHdmi1 }), 1);
}

void TestOutputScreen::findsNothingForEmptyIdentity()
{
  QVERIFY(ScreenIdentity().isEmpty());
  QCOMPARE(findScreen(ScreenIdentity(), { LAPTOP, PROJECTOR }), -1);
}

void TestOutputScreen::findsScreenByNameOrNumber()
{
  const QList<ScreenIdentity> screens = { LAPTOP, PROJECTOR, MONITOR };
  QCOMPARE(findScreenByNameOrNumber("EPSON PJ", screens), 1);
  QCOMPARE(findScreenByNameOrNumber("  epson pj ", screens), 1);
  QCOMPARE(findScreenByNameOrNumber("1", screens), 0);
  QCOMPARE(findScreenByNameOrNumber("3", screens), 2);
  QCOMPARE(findScreenByNameOrNumber("0", screens), -1);
  QCOMPARE(findScreenByNameOrNumber("4", screens), -1);
  QCOMPARE(findScreenByNameOrNumber("Unknown", screens), -1);
  QCOMPARE(findScreenByNameOrNumber("", screens), -1);

  // A screen named by a number is found by its name first.
  const QList<ScreenIdentity> numbered = { screen("2", "", ""), screen("1", "", "") };
  QCOMPARE(findScreenByNameOrNumber("1", numbered), 1);
  QCOMPARE(findScreenByName("1", numbered), 1);
}

void TestOutputScreen::readsWhatItWrites()
{
  QCOMPARE(ScreenIdentity::fromVariant(MONITOR.toVariant()), MONITOR);
  QCOMPARE(ScreenIdentity::fromVariant(LAPTOP.toVariant()), LAPTOP);
  // A damaged setting gives no screen, so that the default one is used.
  QVERIFY(ScreenIdentity::fromVariant(QVariant(3)).isEmpty());
  QVERIFY(ScreenIdentity::fromVariant(QVariant()).isEmpty());
}

void TestOutputScreen::readsModeNames()
{
  for (OutputMode mode : { OutputMode::Hidden, OutputMode::Window, OutputMode::Screen })
  {
    OutputMode read = OutputMode::Hidden;
    QVERIFY(outputModeFromName(outputModeName(mode), &read));
    QCOMPARE(read, mode);
  }
  OutputMode read = OutputMode::Window;
  QVERIFY(outputModeFromName(" Screen ", &read));
  QCOMPARE(read, OutputMode::Screen);
  QVERIFY(!outputModeFromName("fullscreen", &read));
  QVERIFY(!outputModeFromName("", &read));
}
