/*
 * GrayCodeDecoder.h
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

#ifndef GRAY_CODE_DECODER_H_
#define GRAY_CODE_DECODER_H_

#include "Correspondence.h"
#include "GrayCodePattern.h"

#include <QImage>
#include <QVector>

namespace mmp {

/**
 * Reads the images that a camera filmed during a scan, one by one, and finds
 * for each point of the camera the point of the output that lights it.
 *
 * The images are given in the order of GrayCodePattern: white, black, then
 * each series of stripes followed by its inverse. Only two images of the
 * camera are kept at a time, besides the white one: the decoding is done as
 * they come.
 *
 * A point of the camera is read when the white image is brighter than the
 * black one by at least minimumLightContrast(): it is lit by the projector.
 * Each bit is then read by comparing the stripes with their inverse, which
 * makes the light of the room cancel out. A point on the edge of a stripe
 * sees them nearly equal: it is still decided by the sign of the difference,
 * since the Gray code then puts it on the neighbouring column, one pixel
 * away. A point is only dropped when the difference is below
 * minimumBitContrast(), which is 0 by default: never.
 */
class GrayCodeDecoder
{
public:
  /// The difference between white and black, in levels of gray from 0 to 255, below which a point is not lit.
  static const int DEFAULT_MINIMUM_LIGHT_CONTRAST = 20;

  /// The difference between stripes and inverse, in levels of gray, below which a bit is undecided: never, by default.
  static const int DEFAULT_MINIMUM_BIT_CONTRAST = 0;

  /// Prepares the decoding of a scan made with @a pattern.
  explicit GrayCodeDecoder(const GrayCodePattern& pattern);

  /// Sets the difference between white and black below which a point is not lit.
  void setMinimumLightContrast(int levels) { _minimumLightContrast = levels; }

  /// Returns the difference between white and black below which a point is not lit.
  int minimumLightContrast() const { return _minimumLightContrast; }

  /// Sets the difference between stripes and inverse below which a bit is undecided, and the point not read.
  void setMinimumBitContrast(int levels) { _minimumBitContrast = levels; }

  /// Returns the difference between stripes and inverse below which a bit is undecided.
  int minimumBitContrast() const { return _minimumBitContrast; }

  /**
   * Reads the image filmed while image number @a stepIndex of the pattern was projected.
   *
   * @return false when the image cannot be read: out of order, or not of the
   *         size of the first image.
   */
  bool addImage(int stepIndex, const QImage& image);

  /// Returns the number of the next image expected.
  int nextStep() const { return _nextStep; }

  /// Returns true when every image of the pattern was read.
  bool isComplete() const { return _nextStep >= _pattern.stepCount(); }

  /// Returns the size of the images of the camera, once the first one was given.
  QSize cameraSize() const { return _cameraSize; }

  /// Returns the image filmed under white light, in colour: the scene as the projector lights it.
  QImage whiteImage() const { return _whiteImage; }

  /// Returns the share of the points of the camera lit by the projector, from 0 to 1, once the black image was read.
  qreal litShare() const;

  /// Returns what was read, once isComplete(); an empty correspondence before.
  Correspondence result() const;

private:
  // The level of gray of each point of an image.
  static QVector<uchar> _grayLevels(const QImage& image);

  GrayCodePattern _pattern;
  int _minimumLightContrast = DEFAULT_MINIMUM_LIGHT_CONTRAST;
  int _minimumBitContrast = DEFAULT_MINIMUM_BIT_CONTRAST;

  int _nextStep = 0;
  QSize _cameraSize;
  QImage _whiteImage;
  QVector<uchar> _white;
  // Whether each point is lit by the projector, once the black image was read.
  QVector<bool> _lit;
  // The image of stripes waiting for its inverse.
  QVector<uchar> _stripes;
  // The bits read so far, as a Gray code, for the columns and the rows.
  QVector<quint32> _columnCodes;
  QVector<quint32> _rowCodes;
  // Whether a bit of each point was undecided.
  QVector<bool> _undecided;
};

}

#endif /* GRAY_CODE_DECODER_H_ */
