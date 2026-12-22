/*
 * TestEditorKeys.cpp
 *
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "TestEditorKeys.h"

#include <QScopedPointer>
#include <QSignalSpy>

#include "DragMotion.h"
#include "HandleModeChoice.h"
#include "ShapeHandles.h"

using namespace mmp;

void TestEditorKeys::dragFollowsPointer()
{
  DragMotion motion(QPointF(10, 10));
  motion.moveTo(QPointF(15, 7), false);
  motion.moveTo(QPointF(30, 0), false);
  QCOMPARE(motion.offset(false), QPointF(20, -10));
}

void TestEditorKeys::dragGoesStraight()
{
  DragMotion motion(QPointF(0, 0));
  motion.moveTo(QPointF(20, 5), false);
  QVERIFY(motion.goesAcross());
  QCOMPARE(motion.offset(true), QPointF(20, 0));
  motion.moveTo(QPointF(20, -30), false);
  QVERIFY(!motion.goesAcross());
  QCOMPARE(motion.offset(true), QPointF(0, -30));
  // Without Shift again, the drag is where the pointer is.
  QCOMPARE(motion.offset(false), QPointF(20, -30));
}

void TestEditorKeys::fineDragDoesNotJump()
{
  DragMotion motion(QPointF(0, 0));
  motion.moveTo(QPointF(100, 0), false);
  motion.moveTo(QPointF(110, 0), true);
  QCOMPARE(motion.offset(false), QPointF(100 + 10 * HandleDrag::FINE_FACTOR, 0));
  // Releasing Ctrl keeps what was gained: only the next moves count whole.
  motion.moveTo(QPointF(111, 0), false);
  QCOMPARE(motion.offset(false), QPointF(101 + 10 * HandleDrag::FINE_FACTOR, 0));
}

void TestEditorKeys::handleModesGoRound()
{
  HandleModeChoice choice;
  QSignalSpy changed(&choice, &HandleModeChoice::modeChanged);
  QCOMPARE(choice.mode(), HandleMode::Free);
  choice.setMode(HandleMode::Free);
  QCOMPARE(changed.count(), 0);
  choice.goToNext();
  QCOMPARE(choice.mode(), HandleMode::Rotate);
  choice.goToNext();
  QCOMPARE(choice.mode(), HandleMode::Scale);
  choice.goToNext();
  QCOMPARE(choice.mode(), HandleMode::Free);
  QCOMPARE(changed.count(), 3);
}
