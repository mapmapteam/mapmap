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

/// Tests the keys of the editors, the drags with the mouse, the order of the vertices, and the
/// mode of the handle.
class TestEditorKeys: public QObject
{
  Q_OBJECT

private slots:
  void lockedShapeNeverMoves();
  void arrowsMoveVertexOrLayer();
  void altArrowsChooseVertex();
  void tabGoesThroughVertices();
  void altArrowsStickVertex();
  void backspaceRemovesVertexOfFreeShape();
  void onlyEscapeActsDuringDrag();
  void orderKeysMoveNothing();

  void dragFollowsPointer();
  void dragGoesStraight();
  void fineDragDoesNotJump();

  void orderOfMesh();
  void orderOfOtherShapes();
  void nextVertexGoesRound();
  void neighbourVertex();
  void nearestPointInDirection();

  void handleModesGoRound();
};

#endif /* TEST_EDITOR_KEYS_H_ */
