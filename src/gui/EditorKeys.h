/*
 * EditorKeys.h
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

#ifndef EDITOR_KEYS_H_
#define EDITOR_KEYS_H_

#include <QPointF>
#include <Qt>

namespace mmp {

/// What a key does in an editor.
enum class EditorCommand {
  None,            ///< Not a key of the editor: it goes on to the window.
  Nothing,         ///< A key of the editor that does nothing now.
  CancelDrag,      ///< Puts back what is being dragged.
  MoveVertex,      ///< Moves the selected vertex.
  MoveLayer,       ///< Moves the current layer.
  NextVertex,      ///< Selects the next vertex.
  PreviousVertex,  ///< Selects the previous vertex.
  NeighbourVertex, ///< Selects the vertex on one side of the selected one.
  StickVertex,     ///< Moves the selected vertex onto the nearest one of another layer, on one side.
  RemoveVertex     ///< Removes the selected vertex of a free shape.
};

/// What an editor shows when a key is pressed.
struct EditorState {
  bool hasShape = false;        ///< A layer is selected, and has a shape in this editor.
  bool choosesVertices = false; ///< The vertices of the shape can be selected here.
  bool hasVertex = false;       ///< A vertex is selected.
  bool isFreeShape = false;     ///< The shape is a free shape, whose vertices can be removed here.
  bool isLocked = false;        ///< The layer is locked, or the project is in performance mode.
  bool isDragging = false;      ///< Something is being dragged with the mouse.
};

/// The command of a key, with how far it moves or which way it looks for a vertex.
struct EditorKeyAction {
  EditorCommand command = EditorCommand::None;
  QPointF offset;
};

/// The keys of the editors that are not commands of the menus. Nothing here moves or removes
/// anything when the shape is locked.
namespace EditorKeys {

/// Returns what a key does in an editor.
EditorKeyAction actionOfKey(int key, Qt::KeyboardModifiers modifiers, const EditorState& state);

/// Returns true iff the editor takes a key before the shortcuts of the window: Escape, which
/// would hide the output, and Alt, which would give the keyboard to the menu bar, during a drag;
/// Backspace, which would delete the layer, when a vertex of a free shape is selected.
bool comesBeforeShortcuts(int key, Qt::KeyboardModifiers modifiers, const EditorState& state);

}

}

#endif /* EDITOR_KEYS_H_ */
