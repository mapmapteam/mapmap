/*
 * EditorKeys.cpp
 *
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "EditorKeys.h"

#include "VertexArrowKeys.h"

namespace mmp {

namespace EditorKeys {

namespace {

bool isArrow(int key)
{
  return key == Qt::Key_Up || key == Qt::Key_Down || key == Qt::Key_Left || key == Qt::Key_Right;
}

/// Returns what a key does while something is dragged: only Escape acts.
EditorKeyAction actionDuringDrag(int key)
{
  switch (key)
  {
  case Qt::Key_Escape:
    return { EditorCommand::CancelDrag, QPointF() };
  case Qt::Key_Tab:
  case Qt::Key_Backtab:
  case Qt::Key_Space:
  case Qt::Key_Backspace:
    return { EditorCommand::Nothing, QPointF() };
  default:
    return { isArrow(key) ? EditorCommand::Nothing : EditorCommand::None, QPointF() };
  }
}

}

EditorKeyAction actionOfKey(int key, Qt::KeyboardModifiers modifiers, const EditorState& state)
{
  if (state.isDragging)
    return actionDuringDrag(key);
  if (!state.hasShape)
    return {};

  const bool shift = modifiers & Qt::ShiftModifier;
  const bool ctrl = modifiers & Qt::ControlModifier;
  const bool alt = modifiers & Qt::AltModifier;

  if ((key == Qt::Key_Tab || key == Qt::Key_Backtab) && !ctrl && !alt && state.choosesVertices)
    return { (key == Qt::Key_Backtab || shift) ? EditorCommand::PreviousVertex : EditorCommand::NextVertex, QPointF() };

  if (key == Qt::Key_Space && shift && state.choosesVertices)
    return { EditorCommand::NextVertex, QPointF() };

  if (key == Qt::Key_Backspace && modifiers == Qt::NoModifier && state.hasVertex && state.isFreeShape)
    return { state.isLocked ? EditorCommand::Nothing : EditorCommand::RemoveVertex, QPointF() };

  if (!isArrow(key))
    return {};

  // Ctrl + Shift + Up and Down change the order of the layers: they never move a vertex, even
  // when that command is disabled.
  if (ctrl && shift && (key == Qt::Key_Up || key == Qt::Key_Down))
    return { EditorCommand::Nothing, QPointF() };

  // Alt is the key of the sticky vertices: alone, it sticks the vertex to one on that side; with
  // Shift, it selects the vertex of the shape on that side.
  QPointF offset;
  if (alt)
  {
    VertexArrowKeys::offsetOfKey(key, Qt::NoModifier, &offset);
    if (ctrl || !state.hasVertex)
      return { EditorCommand::Nothing, QPointF() };
    if (shift)
      return { EditorCommand::NeighbourVertex, offset };
    return { state.isLocked ? EditorCommand::Nothing : EditorCommand::StickVertex, offset };
  }
  VertexArrowKeys::offsetOfKey(key, modifiers, &offset);
  if (state.isLocked)
    return { EditorCommand::Nothing, QPointF() };
  return { state.hasVertex ? EditorCommand::MoveVertex : EditorCommand::MoveLayer, offset };
}

bool comesBeforeShortcuts(int key, Qt::KeyboardModifiers modifiers, const EditorState& state)
{
  // Alt held during a drag belongs to the drag: the menu bar would take the keyboard when it is
  // released.
  if (key == Qt::Key_Alt && state.isDragging)
    return true;
  return (key == Qt::Key_Escape || key == Qt::Key_Backspace)
      && actionOfKey(key, modifiers, state).command != EditorCommand::None;
}

}

}
