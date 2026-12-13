/*
 * ShapeGeometry.h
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

#ifndef SHAPE_GEOMETRY_H_
#define SHAPE_GEOMETRY_H_

#include <QPointF>
#include <QPolygonF>
#include <QRectF>
#include <QTransform>
#include <QVector>

namespace mmp {

/**
 * A vertex of a textured shape, as sent to the graphics card.
 *
 * The position is in the coordinates of the graphics item that draws the shape.
 * The texture coordinate is homogeneous: the point read in the texture is
 * (s/q, t/q), where (0, 0) and (1, 1) are two opposite corners of the texture.
 * Dividing per pixel, rather than per vertex, gives an exact perspective.
 */
struct TexturedVertex
{
  float x;
  float y;
  float s;
  float t;
  float q;
};

/// The four corners of a quad, in order around it, on the source and on the destination.
struct QuadCorners
{
  /// Number of corners of a quad.
  static const int N_CORNERS = 4;

  QPointF input[N_CORNERS];
  QPointF output[N_CORNERS];
};

/**
 * Computes the vertices that draw shapes, without OpenGL, so that they can be tested.
 *
 * Every function returns triangles: three vertices per triangle, to be drawn with
 * GL_TRIANGLES, which exists in every version of OpenGL and OpenGL ES.
 */
namespace ShapeGeometry {

/// Largest gap, in pixels of the source, between a quad of a mesh and its two triangles on the source.
const float MAX_INPUT_ERROR = 0.25f;

/// Largest gap, in pixels of the output, between a quad of a mesh and its two triangles on the destination.
const float MAX_OUTPUT_ERROR = 0.25f;

/// No limit to the number of times a quad is split in four.
const int UNLIMITED_DEPTH = -1;

/**
 * Returns the two triangles that show the whole texture on a rectangle.
 * Used by the source view, which shows the texture as it is.
 */
QVector<TexturedVertex> rectangle(const QRectF& rect);

/**
 * Returns the triangle that maps the source triangle @a input of the texture
 * onto the destination triangle @a output.
 *
 * @param textureRect the place of the texture in the source view
 * @param input three points in the source view
 * @param output three points in the coordinates of the graphics item
 */
QVector<TexturedVertex> triangle(const QRectF& textureRect, const QPointF input[3], const QPointF output[3]);

/**
 * Splits a quad of a mesh in smaller quads until its two triangles show it without visible distortion.
 *
 * A quad of a mesh joins its source and its destination point by point: the point at (u, v) of
 * the source, between 0 and 1 along each pair of sides, shows at (u, v) of the destination. Two
 * triangles bend this along their diagonal, by at most a quarter of a - b + c - d, for corners
 * a, b, c, d. Each split divides this gap by four, until it is below MAX_INPUT_ERROR on the source
 * and MAX_OUTPUT_ERROR on the destination.
 *
 * @param quad the corners of the quad; its output corners are in the coordinates of the graphics item
 * @param outputArea the area of the bounding box of the output corners
 * @param minArea a quad whose output area is below this is not split
 * @param maxDepth how many times a quad may be split, or UNLIMITED_DEPTH
 * @param subQuads receives the quads to draw
 */
void subdivideQuad(const QuadCorners& quad, float outputArea, int minArea, int maxDepth,
                   QVector<QuadCorners>& subQuads);

/**
 * Appends the two triangles that show a quad: corners 0, 1, 2 and corners 0, 2, 3.
 *
 * @param textureRect the place of the texture in the source view
 * @param quad the corners of the quad; its output corners are in the coordinates of the graphics item
 * @param vertices receives the six vertices
 */
void appendQuad(const QRectF& textureRect, const QuadCorners& quad, QVector<TexturedVertex>& vertices);

/// Whether a quad is convex, its corners given in order around it: no corner is flat or turns back.
bool isConvexQuad(const QPointF corners[QuadCorners::N_CORNERS]);

/**
 * Appends the two triangles that show a quad in perspective, as a flat surface shows the image
 * of a projector: what is straight on the source stays straight on the destination, and the middle
 * of the source shows where the diagonals of the destination cross. Homogeneous texture coordinates
 * make it exact at every pixel, without splitting the quad.
 *
 * @param textureRect the place of the texture in the source view
 * @param quad the corners of the quad; its output corners are in the coordinates of the graphics item
 * @param vertices receives the six vertices, corners 0, 1, 2 and corners 0, 2, 3
 * @return false, and nothing appended, when the quad is not convex on the source or on the destination:
 *         a perspective would then send a part of the image to infinity
 */
bool appendPerspectiveQuad(const QRectF& textureRect, const QuadCorners& quad, QVector<TexturedVertex>& vertices);

/**
 * Returns a fan of triangles around the center of an ellipse, with homogeneous
 * texture coordinates that give an exact perspective.
 *
 * @param textureRect the place of the texture in the source view
 * @param outputToInput homography from the destination ellipse to the source ellipse
 * @param fromUnitCircle homography from the unit circle to the destination ellipse
 * @param center the perspective center of the destination ellipse
 * @param sceneToItem from scene coordinates to the coordinates of the graphics item
 * @param nTriangles the number of triangles of the fan
 */
QVector<TexturedVertex> ellipse(const QRectF& textureRect, const QTransform& outputToInput,
                                const QTransform& fromUnitCircle, const QPointF& center,
                                const QTransform& sceneToItem, int nTriangles);

/**
 * Returns triangles that fill a closed outline, three points per triangle, in the
 * coordinates of the outline. Everything the outline surrounds is filled by the non-zero
 * winding rule (Qt::WindingFill): its sides may cross, and a loop drawn twice in the same
 * direction stays filled, while a loop drawn back in the other direction makes a hole.
 *
 * The outline is cut in horizontal bands at the height of each vertex and of each crossing
 * of two sides; in each band, the filled parts are trapezoids, cut in two triangles. Aligned
 * or repeated vertices are allowed. An outline of fewer than three vertices, or without
 * area, gives no triangle.
 */
QVector<QPointF> fillTriangles(const QPolygonF& outline);

/**
 * Returns the affine transform that brings the points @a from closest to the points
 * @a to, by least squares: exact when the two lists are an affine image of each other.
 * Only the first points of the longer list are used. When @a from has fewer than three
 * points, or all on a line, the transform is the translation between their centres.
 */
QTransform fitAffine(const QVector<QPointF>& from, const QVector<QPointF>& to);

/**
 * Returns the outline moved and scaled, without changing its proportions, to be the
 * largest that fits in @a frame, in its centre. An outline without width or height keeps
 * its size and only goes to the centre.
 */
QVector<QPointF> fitOutlineInRect(const QVector<QPointF>& outline, const QRectF& frame);

/**
 * A side of a free shape, from one vertex to the next: a cubic Bézier curve, or a straight line
 * when both of its inner control points are on its ends.
 */
struct PathSide
{
  QPointF start;   ///< The vertex where the side starts.
  QPointF control1; ///< The end of the handle that leaves the start.
  QPointF control2; ///< The end of the handle that comes into the end.
  QPointF end;     ///< The next vertex.

  /// Returns true when the side is a straight line: neither vertex has a handle along it.
  bool isStraight() const { return control1 == start && control2 == end; }

  /// Returns the point of the side at t, from 0 at its start to 1 at its end.
  QPointF at(qreal t) const;
};

/**
 * Returns side i of a free shape, from vertex i to the next one, the last to the first.
 * handlesIn and handlesOut give, for each vertex, the handles that come into it and leave it, as
 * offsets from it; an empty list, or a shorter one, counts as no handles.
 */
PathSide pathSide(const QVector<QPointF>& vertices, const QVector<QPointF>& handlesIn,
                  const QVector<QPointF>& handlesOut, int i);

/// A curved side is cut in straight segments no longer than this, in output pixels...
const qreal PATH_SEGMENT_LENGTH = 4;
/// ...and in no more than this number of segments.
const int MAX_SIDE_SEGMENTS = 64;

/**
 * Returns the outline of a free shape as straight segments: each vertex, and between two of
 * them, if the side is curved, points of the curve no more than maxSegmentLength apart. A straight
 * side adds no point.
 */
QPolygonF flattenPath(const QVector<QPointF>& vertices, const QVector<QPointF>& handlesIn,
                      const QVector<QPointF>& handlesOut, qreal maxSegmentLength = PATH_SEGMENT_LENGTH);

/// A side cut in two without changing the curve (see splitPathSide()).
struct PathSplit
{
  QPointF point;     ///< The new vertex.
  QPointF handleIn;  ///< Its handle coming in, as an offset from it.
  QPointF handleOut; ///< Its handle leaving, as an offset from it.
  QPointF startOut;  ///< The new handle that leaves the start of the side.
  QPointF endIn;     ///< The new handle that comes into the end of the side.
};

/**
 * Cuts side i at t, from 0 at its start to 1 at its end, without changing its curve. On a
 * straight side, the new vertex is a corner and the ends keep their handles.
 */
PathSplit splitPathSide(const QVector<QPointF>& vertices, const QVector<QPointF>& handlesIn,
                        const QVector<QPointF>& handlesOut, int i, qreal t);

/**
 * Returns the side of a free shape nearest to point, if it is less than radius away, or -1.
 * When t is given, it receives where on that side, from 0 to 1; when foot is given, the point of
 * the side nearest to point.
 */
int nearestPathSide(const QVector<QPointF>& vertices, const QVector<QPointF>& handlesIn,
                    const QVector<QPointF>& handlesOut, const QPointF& point, qreal radius,
                    qreal* t = nullptr, QPointF* foot = nullptr);

/**
 * Returns the handle that leaves a vertex made smooth between two neighbours: parallel to the line
 * from the previous neighbour to the next one, a sixth of its length. The handle coming in is its
 * opposite.
 */
QPointF smoothHandle(const QPointF& previous, const QPointF& next);

/**
 * Returns the vertices that show a free shape: the triangles of its outline, each point
 * reading the texture at its image by @a outputToInput.
 *
 * @param textureRect the place of the texture in the source view
 * @param triangles the triangles of the output outline, as fillTriangles() gives them, in scene coordinates
 * @param outputToInput from the output outline to the input outline (see fitAffine())
 * @param sceneToItem from scene coordinates to the coordinates of the graphics item
 */
QVector<TexturedVertex> path(const QRectF& textureRect, const QVector<QPointF>& triangles,
                             const QTransform& outputToInput, const QTransform& sceneToItem);

} // namespace ShapeGeometry

} // namespace mmp

#endif /* SHAPE_GEOMETRY_H_ */
