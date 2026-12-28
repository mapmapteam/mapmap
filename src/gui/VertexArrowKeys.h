/*
 * VertexArrowKeys.h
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

#ifndef VERTEX_ARROW_KEYS_H_
#define VERTEX_ARROW_KEYS_H_

#include <QPointF>
#include <Qt>

namespace mmp {

/**
 * The steps of the arrow keys that move the selected vertex of an editor. They
 * are in pixels of the image the editor shows (the output or the source),
 * whatever the zoom: the arrows alone move by STEP, with Shift by BIG_STEP,
 * with Ctrl (Cmd on macOS) by FINE_STEP. Shift wins over Ctrl. With Alt
 * (Option on macOS), the arrows do not move the vertex.
 */
namespace VertexArrowKeys {

/// The step of an arrow alone, in pixels of the image.
constexpr qreal STEP = 1;

/// The step of an arrow with Shift, in pixels of the image.
constexpr qreal BIG_STEP = 10;

/// The step of an arrow with Ctrl (Cmd on macOS), in pixels of the image: the
/// smallest move that changes how an edge is drawn, one sample of a pixel of a
/// canvas (CanvasWindow::SAMPLES).
extern const qreal FINE_STEP;

/// Returns the step of an arrow pressed with modifiers, in pixels of the image.
qreal step(Qt::KeyboardModifiers modifiers);

/// Returns true iff key is an arrow that moves the vertex with modifiers (not
/// with Alt), and then puts in offset how far, in pixels of the image (y goes
/// down).
bool offsetOfKey(int key, Qt::KeyboardModifiers modifiers, QPointF* offset);

}

}

#endif /* VERTEX_ARROW_KEYS_H_ */
