/*
 * TestEditorKeys.h
 *
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef TEST_EDITOR_KEYS_H_
#define TEST_EDITOR_KEYS_H_

#include <QtTest/QtTest>

/// Tests the drags with the mouse and the mode of the handle.
class TestEditorKeys: public QObject
{
  Q_OBJECT

private slots:
  void dragFollowsPointer();
  void dragGoesStraight();
  void fineDragDoesNotJump();

  void handleModesGoRound();
};

#endif /* TEST_EDITOR_KEYS_H_ */
