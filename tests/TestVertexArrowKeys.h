/*
 * TestVertexArrowKeys.h
 *
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef TEST_VERTEX_ARROW_KEYS_H_
#define TEST_VERTEX_ARROW_KEYS_H_

#include <QtTest/QtTest>

/// Tests the steps of the arrow keys that move the selected vertex.
class TestVertexArrowKeys: public QObject
{
  Q_OBJECT

private slots:
  void stepOfModifiers_data();
  void stepOfModifiers();
  void fineStepIsOneSample();
  void offsetOfArrows();
  void otherKeysMoveNothing();
  void altMovesNothing();
};

#endif /* TEST_VERTEX_ARROW_KEYS_H_ */
