/*
 * DragMotion.cpp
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

#include "DragMotion.h"

#include "ShapeHandles.h"

#include <cmath>

namespace mmp {

DragMotion::DragMotion(const QPointF& pressPoint)
  : _lastPointer(pressPoint)
{}

void DragMotion::moveTo(const QPointF& pointer, bool fine)
{
  _offset += (pointer - _lastPointer) * (fine ? HandleDrag::FINE_FACTOR : 1);
  _lastPointer = pointer;
}

QPointF DragMotion::offset(bool straight) const
{
  if (!straight)
    return _offset;
  return goesAcross() ? QPointF(_offset.x(), 0) : QPointF(0, _offset.y());
}

bool DragMotion::goesAcross() const
{
  return std::fabs(_offset.x()) >= std::fabs(_offset.y());
}

}
