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
#include "EditorKeys.h"
#include "HandleModeChoice.h"
#include "ShapeHandles.h"
#include "Shapes.h"
#include "Util.h"
#include "VertexArrowKeys.h"
#include "VertexOrder.h"

using namespace mmp;

namespace {

const QRectF RECT(0, 0, 200, 100);

/// The state of an editor with a layer selected, and a vertex if wanted.
EditorState stateWith(bool vertex)
{
  EditorState state;
  state.hasShape = true;
  state.choosesVertices = true;
  state.hasVertex = vertex;
  return state;
}

EditorCommand commandOf(int key, Qt::KeyboardModifiers modifiers, const EditorState& state)
{
  return EditorKeys::actionOfKey(key, modifiers, state).command;
}

}

void TestEditorKeys::lockedShapeNeverMoves()
{
  // Every key, with every modifier, on a locked layer or in performance mode.
  const QList<Qt::KeyboardModifiers> held = {
    Qt::NoModifier, Qt::ShiftModifier, Qt::ControlModifier, Qt::AltModifier,
    Qt::ShiftModifier | Qt::ControlModifier, Qt::ShiftModifier | Qt::AltModifier,
    Qt::ControlModifier | Qt::AltModifier
  };
  QList<int> keys;
  for (int key = Qt::Key_Space; key <= Qt::Key_AsciiTilde; key++)
    keys << key;
  for (int key = Qt::Key_Escape; key <= Qt::Key_PageDown; key++)
    keys << key;

  for (bool vertex : { false, true })
  {
    for (bool freeShape : { false, true })
    {
      EditorState state = stateWith(vertex);
      state.isFreeShape = freeShape;
      state.isLocked = true;
      for (int key : keys)
      {
        for (Qt::KeyboardModifiers modifiers : held)
        {
          const EditorCommand command = commandOf(key, modifiers, state);
          QVERIFY(command != EditorCommand::MoveVertex);
          QVERIFY(command != EditorCommand::MoveLayer);
          QVERIFY(command != EditorCommand::RemoveVertex);
          QVERIFY(command != EditorCommand::StickVertex);
        }
      }
    }
  }
}

void TestEditorKeys::arrowsMoveVertexOrLayer()
{
  EditorKeyAction action = EditorKeys::actionOfKey(Qt::Key_Left, Qt::ShiftModifier, stateWith(true));
  QCOMPARE(action.command, EditorCommand::MoveVertex);
  QCOMPARE(action.offset, QPointF(-VertexArrowKeys::BIG_STEP, 0));

  action = EditorKeys::actionOfKey(Qt::Key_Down, Qt::ControlModifier, stateWith(false));
  QCOMPARE(action.command, EditorCommand::MoveLayer);
  QCOMPARE(action.offset, QPointF(0, VertexArrowKeys::FINE_STEP));

  // Without a layer, the arrows are not taken: they scroll the view.
  QCOMPARE(commandOf(Qt::Key_Left, Qt::NoModifier, EditorState()), EditorCommand::None);
}

void TestEditorKeys::altArrowsChooseVertex()
{
  const Qt::KeyboardModifiers held = Qt::ShiftModifier | Qt::AltModifier;
  const EditorKeyAction action = EditorKeys::actionOfKey(Qt::Key_Up, held, stateWith(true));
  QCOMPARE(action.command, EditorCommand::NeighbourVertex);
  QVERIFY(action.offset.y() < 0);
  QCOMPARE(action.offset.x(), 0.0);
  QCOMPARE(commandOf(Qt::Key_Up, held, stateWith(false)), EditorCommand::Nothing);

  // Choosing moves nothing: it works on a locked layer too.
  EditorState locked = stateWith(true);
  locked.isLocked = true;
  QCOMPARE(commandOf(Qt::Key_Up, held, locked), EditorCommand::NeighbourVertex);
}

void TestEditorKeys::tabGoesThroughVertices()
{
  const EditorState state = stateWith(false);
  QCOMPARE(commandOf(Qt::Key_Tab, Qt::NoModifier, state), EditorCommand::NextVertex);
  QCOMPARE(commandOf(Qt::Key_Backtab, Qt::ShiftModifier, state), EditorCommand::PreviousVertex);
  QCOMPARE(commandOf(Qt::Key_Tab, Qt::ShiftModifier, state), EditorCommand::PreviousVertex);
  QCOMPARE(commandOf(Qt::Key_Space, Qt::ShiftModifier, state), EditorCommand::NextVertex);
  QCOMPARE(commandOf(Qt::Key_Space, Qt::NoModifier, state), EditorCommand::None);
  QCOMPARE(commandOf(Qt::Key_Tab, Qt::ControlModifier, state), EditorCommand::None);

  // Where no vertex can be chosen, Tab goes to the next widget, as elsewhere.
  EditorState whole = state;
  whole.choosesVertices = false;
  QCOMPARE(commandOf(Qt::Key_Tab, Qt::NoModifier, whole), EditorCommand::None);
  QCOMPARE(commandOf(Qt::Key_Tab, Qt::NoModifier, EditorState()), EditorCommand::None);
}

void TestEditorKeys::altArrowsStickVertex()
{
  const EditorKeyAction action = EditorKeys::actionOfKey(Qt::Key_Left, Qt::AltModifier, stateWith(true));
  QCOMPARE(action.command, EditorCommand::StickVertex);
  QVERIFY(action.offset.x() < 0);
  QCOMPARE(action.offset.y(), 0.0);
  // Without a selected vertex, the layer does not move either.
  QCOMPARE(commandOf(Qt::Key_Left, Qt::AltModifier, stateWith(false)), EditorCommand::Nothing);
  // Ctrl + Alt + arrows belong to some desktops.
  QCOMPARE(commandOf(Qt::Key_Left, Qt::ControlModifier | Qt::AltModifier, stateWith(true)), EditorCommand::Nothing);
  // Enter is not a key of the editor.
  QCOMPARE(commandOf(Qt::Key_Return, Qt::NoModifier, stateWith(true)), EditorCommand::None);
}

void TestEditorKeys::backspaceRemovesVertexOfFreeShape()
{
  EditorState state = stateWith(true);
  // Elsewhere, Backspace is the shortcut that deletes the layer.
  QCOMPARE(commandOf(Qt::Key_Backspace, Qt::NoModifier, state), EditorCommand::None);
  QVERIFY(!EditorKeys::comesBeforeShortcuts(Qt::Key_Backspace, Qt::NoModifier, state));

  state.isFreeShape = true;
  QCOMPARE(commandOf(Qt::Key_Backspace, Qt::NoModifier, state), EditorCommand::RemoveVertex);
  QVERIFY(EditorKeys::comesBeforeShortcuts(Qt::Key_Backspace, Qt::NoModifier, state));

  // Locked, the vertex stays, and the layer is not deleted in its place.
  state.isLocked = true;
  QCOMPARE(commandOf(Qt::Key_Backspace, Qt::NoModifier, state), EditorCommand::Nothing);
  QVERIFY(EditorKeys::comesBeforeShortcuts(Qt::Key_Backspace, Qt::NoModifier, state));
}

void TestEditorKeys::onlyEscapeActsDuringDrag()
{
  EditorState state = stateWith(true);
  QVERIFY(!EditorKeys::comesBeforeShortcuts(Qt::Key_Escape, Qt::NoModifier, state));
  state.isDragging = true;
  QCOMPARE(commandOf(Qt::Key_Escape, Qt::NoModifier, state), EditorCommand::CancelDrag);
  // Shift or Ctrl may be held, for a straight or fine drag.
  QCOMPARE(commandOf(Qt::Key_Escape, Qt::ShiftModifier, state), EditorCommand::CancelDrag);
  QVERIFY(EditorKeys::comesBeforeShortcuts(Qt::Key_Escape, Qt::ControlModifier, state));
  // Alt, held for the other state of the sticky vertices, does not go to the menu bar.
  QVERIFY(EditorKeys::comesBeforeShortcuts(Qt::Key_Alt, Qt::AltModifier, state));
  QVERIFY(!EditorKeys::comesBeforeShortcuts(Qt::Key_Alt, Qt::AltModifier, stateWith(true)));
  for (int key : { Qt::Key_Left, Qt::Key_Tab, Qt::Key_Backspace })
    QCOMPARE(commandOf(key, Qt::NoModifier, state), EditorCommand::Nothing);
}

void TestEditorKeys::orderKeysMoveNothing()
{
  const Qt::KeyboardModifiers held = Qt::ControlModifier | Qt::ShiftModifier;
  QCOMPARE(commandOf(Qt::Key_Up, held, stateWith(true)), EditorCommand::Nothing);
  QCOMPARE(commandOf(Qt::Key_Down, held, stateWith(false)), EditorCommand::Nothing);
  QVERIFY(!EditorKeys::comesBeforeShortcuts(Qt::Key_Up, held, stateWith(true)));
}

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

void TestEditorKeys::orderOfMesh()
{
  QScopedPointer<Mesh> mesh(Util::createMeshForRect(RECT));
  QVector<int> order = VertexOrder::order(*mesh);
  QCOMPARE(order.size(), 4);
  QCOMPARE(mesh->getVertex(order[0]), RECT.topLeft());
  QCOMPARE(mesh->getVertex(order[1]), RECT.topRight());
  QCOMPARE(mesh->getVertex(order[2]), RECT.bottomRight());
  QCOMPARE(mesh->getVertex(order[3]), RECT.bottomLeft());

  // With more columns and rows, the corners stay the first four, and every vertex is there once.
  mesh->resize(4, 3);
  order = VertexOrder::order(*mesh);
  QCOMPARE(order.size(), 12);
  QCOMPARE(mesh->getVertex(order[0]), RECT.topLeft());
  QCOMPARE(mesh->getVertex(order[1]), RECT.topRight());
  QCOMPARE(mesh->getVertex(order[2]), RECT.bottomRight());
  QCOMPARE(mesh->getVertex(order[3]), RECT.bottomLeft());
  QVector<int> sorted = order;
  std::sort(sorted.begin(), sorted.end());
  for (int i = 0; i < sorted.size(); i++)
    QCOMPARE(sorted[i], i);
}

void TestEditorKeys::orderOfOtherShapes()
{
  QScopedPointer<Triangle> triangle(Util::createTriangleForRect(RECT));
  QVector<int> order = VertexOrder::order(*triangle);
  QCOMPARE(order.size(), 3);
  QCOMPARE(triangle->getVertex(order[0]), QPointF(100, 0));
  QCOMPARE(triangle->getVertex(order[1]), RECT.bottomRight());
  QCOMPARE(triangle->getVertex(order[2]), RECT.bottomLeft());

  // The center of an ellipse comes last: Ctrl + 5.
  QScopedPointer<Ellipse> ellipse(Util::createEllipseForRect(RECT));
  order = VertexOrder::order(*ellipse);
  QCOMPARE(order.size(), 5);
  QCOMPARE(ellipse->getVertex(order[0]), QPointF(0, 50));
  QCOMPARE(ellipse->getVertex(order[1]), QPointF(100, 0));
  QCOMPARE(ellipse->getVertex(order[4]), RECT.center());
}

void TestEditorKeys::nextVertexGoesRound()
{
  QScopedPointer<Mesh> mesh(Util::createMeshForRect(RECT));
  const QVector<int> order = VertexOrder::order(*mesh);
  QCOMPARE(VertexOrder::next(*mesh, VertexOrder::NONE, true), order.first());
  QCOMPARE(VertexOrder::next(*mesh, VertexOrder::NONE, false), order.last());
  QCOMPARE(VertexOrder::next(*mesh, order[1], true), order[2]);
  QCOMPARE(VertexOrder::next(*mesh, order[3], true), order[0]);
  QCOMPARE(VertexOrder::next(*mesh, order[0], false), order[3]);
}

void TestEditorKeys::neighbourVertex()
{
  QScopedPointer<Mesh> mesh(Util::createMeshForRect(RECT));
  mesh->resize(3, 3);
  const auto at = [&mesh](int index) { return mesh->getVertex(index); };
  const int corner = VertexOrder::order(*mesh).first();
  const int right = VertexOrder::neighbour(*mesh, corner, QPointF(1, 0));
  QVERIFY(right != VertexOrder::NONE);
  QCOMPARE(at(right), QPointF(100, 0));
  const int below = VertexOrder::neighbour(*mesh, right, QPointF(0, 1));
  QVERIFY(below != VertexOrder::NONE);
  QCOMPARE(at(below), QPointF(100, 50));
  // Past the edge, it goes round: to the far end of the same row, or of the same column.
  QCOMPARE(at(VertexOrder::neighbour(*mesh, corner, QPointF(-1, 0))), QPointF(200, 0));
  QCOMPARE(at(VertexOrder::neighbour(*mesh, corner, QPointF(0, -1))), QPointF(0, 100));
  QCOMPARE(at(VertexOrder::neighbour(*mesh, below, QPointF(0, 1))), QPointF(100, 100));
  QCOMPARE(at(VertexOrder::neighbour(*mesh, below, QPointF(1, 0))), QPointF(200, 50));
}

void TestEditorKeys::nearestPointInDirection()
{
  const QPointF from(0, 0);
  const QVector<QPointF> points = { QPointF(300, 0), QPointF(0, 0), QPointF(40, 10), QPointF(-20, 0), QPointF(5, 60) };
  // The nearest on that side, however far; a point at the start does not count.
  QCOMPARE(VertexOrder::nearestInDirection(from, points, QPointF(1, 0)), 2);
  QCOMPARE(VertexOrder::nearestInDirection(points[2], points, QPointF(1, 0)), 0);
  QCOMPARE(VertexOrder::nearestInDirection(from, points, QPointF(-1, 0)), 3);
  QCOMPARE(VertexOrder::nearestInDirection(from, points, QPointF(0, 1)), 4);
  // Nothing on that side: it does not go round.
  QCOMPARE(VertexOrder::nearestInDirection(from, points, QPointF(0, -1)), VertexOrder::NONE);
  QCOMPARE(VertexOrder::nearestInDirection(points[0], points, QPointF(1, 0)), VertexOrder::NONE);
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
