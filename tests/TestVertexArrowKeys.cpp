/*
 * TestVertexArrowKeys.cpp
 *
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "TestVertexArrowKeys.h"

#include "VertexArrowKeys.h"

using namespace mmp;

void TestVertexArrowKeys::stepOfModifiers_data()
{
  QTest::addColumn<int>("modifiers");
  QTest::addColumn<qreal>("step");

  QTest::newRow("none") << int(Qt::NoModifier) << VertexArrowKeys::STEP;
  QTest::newRow("shift") << int(Qt::ShiftModifier) << VertexArrowKeys::BIG_STEP;
  // Issue 761: Ctrl moved by the same step as no modifier.
  QTest::newRow("ctrl") << int(Qt::ControlModifier) << VertexArrowKeys::FINE_STEP;
  QTest::newRow("shift wins over ctrl") << int(Qt::ShiftModifier | Qt::ControlModifier)
                                        << VertexArrowKeys::BIG_STEP;
  // macOS gives the arrows the keypad modifier: it changes nothing.
  QTest::newRow("keypad") << int(Qt::KeypadModifier) << VertexArrowKeys::STEP;
  QTest::newRow("keypad and ctrl") << int(Qt::KeypadModifier | Qt::ControlModifier)
                                   << VertexArrowKeys::FINE_STEP;
}

void TestVertexArrowKeys::stepOfModifiers()
{
  QFETCH(int, modifiers);
  QFETCH(qreal, step);
  QCOMPARE(VertexArrowKeys::step(Qt::KeyboardModifiers(modifiers)), step);
}

void TestVertexArrowKeys::fineStepIsOneSample()
{
  // A quarter of a pixel with four samples per pixel.
  QCOMPARE(VertexArrowKeys::FINE_STEP, 0.25);
  QVERIFY(VertexArrowKeys::FINE_STEP < VertexArrowKeys::STEP);
  QVERIFY(VertexArrowKeys::STEP < VertexArrowKeys::BIG_STEP);
}

void TestVertexArrowKeys::offsetOfArrows()
{
  QPointF offset;
  QVERIFY(VertexArrowKeys::offsetOfKey(Qt::Key_Right, Qt::ControlModifier, &offset));
  QCOMPARE(offset, QPointF(VertexArrowKeys::FINE_STEP, 0));
  QVERIFY(VertexArrowKeys::offsetOfKey(Qt::Key_Left, Qt::NoModifier, &offset));
  QCOMPARE(offset, QPointF(-VertexArrowKeys::STEP, 0));
  QVERIFY(VertexArrowKeys::offsetOfKey(Qt::Key_Up, Qt::ShiftModifier, &offset));
  QCOMPARE(offset, QPointF(0, -VertexArrowKeys::BIG_STEP));
  QVERIFY(VertexArrowKeys::offsetOfKey(Qt::Key_Down, Qt::KeypadModifier, &offset));
  QCOMPARE(offset, QPointF(0, VertexArrowKeys::STEP));
}

void TestVertexArrowKeys::otherKeysMoveNothing()
{
  QPointF offset(3, 4);
  QVERIFY(!VertexArrowKeys::offsetOfKey(Qt::Key_Space, Qt::ShiftModifier, &offset));
  QVERIFY(!VertexArrowKeys::offsetOfKey(Qt::Key_Z, Qt::ControlModifier, &offset));
  QCOMPARE(offset, QPointF(3, 4));
}

void TestVertexArrowKeys::altMovesNothing()
{
  QPointF offset(3, 4);
  QVERIFY(!VertexArrowKeys::offsetOfKey(Qt::Key_Right, Qt::AltModifier, &offset));
  QVERIFY(!VertexArrowKeys::offsetOfKey(Qt::Key_Up, Qt::AltModifier | Qt::ControlModifier, &offset));
  QVERIFY(!VertexArrowKeys::offsetOfKey(Qt::Key_Down, Qt::AltModifier | Qt::ShiftModifier, &offset));
  QCOMPARE(offset, QPointF(3, 4));
}
