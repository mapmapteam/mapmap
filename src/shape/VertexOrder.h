/*
 * VertexOrder.h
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

#ifndef VERTEX_ORDER_H_
#define VERTEX_ORDER_H_

#include <QPointF>
#include <QVector>

#include "Shape.h"

namespace mmp {

/**
 * The order in which the user goes through the vertices of a shape, with the
 * keyboard, and the numbers shown next to them. It is not the order of the
 * vertices in project files, OSC and MCP, which stays as it is.
 *
 * The order follows the image and not the screen, so that a number names the
 * same corner in both editors, however the shape is turned or flipped.
 */
namespace VertexOrder {

/// The value for "no vertex".
constexpr int NONE = -1;

/**
 * Returns the indices of the vertices of a shape in the order of the user: a mesh starts with its
 * four corners, clockwise from the top left of the image, then goes on row by row; a triangle goes
 * clockwise from its top; an ellipse goes clockwise from its left and ends with its center; a free
 * shape follows its outline.
 */
QVector<int> order(const MShape& shape);

/**
 * Returns the vertex after current in the order of the user, or before it when forward is false,
 * going round. Without a current vertex, returns the first one, or the last one. Returns NONE
 * when the shape has no vertices.
 */
int next(const MShape& shape, int current, bool forward);

/**
 * Returns the index of the point nearest to from in a direction (its length does not matter), or
 * NONE when there is nothing on that side. What is straight ahead comes before what is aside. A
 * point at from does not count.
 */
int nearestInDirection(const QPointF& from, const QVector<QPointF>& points, const QPointF& direction);

/**
 * Returns the vertex nearest to current in a direction (its length does not matter). When there
 * is nothing on that side, goes round: returns the farthest vertex on the other side. Returns
 * NONE when there is nothing on either side.
 */
int neighbour(const MShape& shape, int current, const QPointF& direction);

}

}

#endif /* VERTEX_ORDER_H_ */
