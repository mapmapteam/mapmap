/*
 * Correspondence.h
 *
 * (c) 2026 MapMap contributors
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

#ifndef CORRESPONDENCE_H_
#define CORRESPONDENCE_H_

#include <QColor>
#include <QImage>
#include <QPointF>
#include <QSize>
#include <QVector>

namespace mmp {

/**
 * What a scan with structured light found: for each point of the camera, the
 * point of the output that lights it, or nothing.
 *
 * Points of the output are in pixels of the output, as the shapes of the
 * output editor: (0, 0) is the top left corner of the output, and the middle
 * of its first pixel is (0.5, 0.5).
 */
class Correspondence
{
public:
  /// An empty correspondence: nothing was read.
  Correspondence() = default;

  /// A correspondence of the given sizes, where nothing is read yet.
  Correspondence(const QSize& cameraSize, const QSize& outputSize);

  /// Returns the size of the images of the camera.
  QSize cameraSize() const { return _cameraSize; }

  /// Returns the size of the output.
  QSize outputSize() const { return _outputSize; }

  /// Returns true when nothing can be read in it.
  bool isEmpty() const { return _points.isEmpty(); }

  /// Records that point (x, y) of the camera is lit by @a outputPoint.
  void set(int x, int y, const QPointF& outputPoint);

  /// Returns true when the output point that lights point (x, y) of the camera is known.
  bool isRead(int x, int y) const;

  /// Returns the output point that lights point (x, y) of the camera, if isRead().
  QPointF outputPoint(int x, int y) const;

  /// Returns how many points of the camera are read.
  int readCount() const;

  /**
   * Returns the scene seen from the projector: for each pixel of the output,
   * the colour the camera saw there.
   *
   * Each point of the camera that was read gives its colour to the pixel of
   * the output that lights it. A camera usually has fewer points than the part
   * of the output it sees: small holes are left, which are filled from their
   * neighbours, @a holeFillPasses times.
   *
   * @param cameraImage    an image of the camera, of cameraSize(): usually the scene under white light.
   * @param holeFillPasses how many times to fill the holes from their neighbours.
   * @return an image of outputSize(), transparent where nothing was read.
   */
  QImage projectorView(const QImage& cameraImage, int holeFillPasses) const;

  /// Returns the share of the pixels of @a projectorView that were read (not transparent), from 0 to 1.
  static qreal readShare(const QImage& projectorView);

  /**
   * Returns @a projectorView with the pixels that were not read painted with
   * @a unreadColor: where the camera did not see the projection.
   */
  static QImage withCoverage(const QImage& projectorView, const QColor& unreadColor);

private:
  int _index(int x, int y) const { return y * _cameraSize.width() + x; }

  QSize _cameraSize;
  QSize _outputSize;
  // One point per point of the camera; x is negative when it is not read.
  QVector<QPointF> _points;
};

}

#endif /* CORRESPONDENCE_H_ */
