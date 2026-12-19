/*
 * VertexArrowKeys.cpp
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

#include "VertexArrowKeys.h"

#include "CanvasWindow.h"

namespace mmp {

namespace VertexArrowKeys {

const qreal FINE_STEP = 1.0 / CanvasWindow::SAMPLES;

qreal step(Qt::KeyboardModifiers modifiers)
{
  // On macOS, Qt reports the Command key as ControlModifier and the physical
  // Control key as MetaModifier: accept both, as for zooming with the wheel.
  Qt::KeyboardModifiers fine = Qt::ControlModifier;
#ifdef Q_OS_MAC
  fine |= Qt::MetaModifier;
#endif
  if (modifiers & Qt::ShiftModifier)
    return BIG_STEP;
  if (modifiers & fine)
    return FINE_STEP;
  return STEP;
}

bool offsetOfKey(int key, Qt::KeyboardModifiers modifiers, QPointF* offset)
{
  if (modifiers & Qt::AltModifier)
    return false;
  const qreal distance = step(modifiers);
  switch (key)
  {
  case Qt::Key_Up:    *offset = QPointF(0, -distance); return true;
  case Qt::Key_Down:  *offset = QPointF(0, distance);  return true;
  case Qt::Key_Left:  *offset = QPointF(-distance, 0); return true;
  case Qt::Key_Right: *offset = QPointF(distance, 0);  return true;
  default:            return false;
  }
}

}

}
