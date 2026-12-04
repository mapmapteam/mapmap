/*
 * GrayCodePattern.h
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

#ifndef GRAY_CODE_PATTERN_H_
#define GRAY_CODE_PATTERN_H_

#include <QImage>
#include <QSize>
#include <QString>

namespace mmp {

/// Whether a series of stripes tells the columns or the rows of the output apart.
enum class StripeDirection {
  Columns, ///< Vertical stripes: they give the column of each point.
  Rows     ///< Horizontal stripes: they give the row of each point.
};

/// One image of the scan: what the projector shows.
struct PatternStep {
  /// What the image is.
  enum Kind {
    White,  ///< The whole output lit: the brightest each point gets.
    Black,  ///< The whole output dark: the light of the room alone.
    Stripes ///< Black and white stripes, for one bit of the Gray code.
  };

  Kind kind = White;
  StripeDirection direction = StripeDirection::Columns; ///< For Stripes only.
  int bit = 0;           ///< For Stripes only: the bit of the Gray code, 0 for the finest stripes.
  bool inverted = false; ///< For Stripes only: black and white swapped.

  /// Returns a short name, in English, for file names and the log: "white", "columns-10-inverse"…
  QString name() const;
};

/**
 * The images projected during a scan with structured light.
 *
 * First a white image and a black one, then, for the columns and then for the
 * rows, one image of stripes per bit of the Gray code of the coordinate, from
 * the widest stripes to the finest, each one followed by its inverse. A point
 * of the scene lit by column c is white in the stripes of bit b when bit b of
 * the Gray code of c is 1.
 *
 * The Gray code is used rather than plain binary because two neighbouring
 * columns differ by one bit only: a point on the edge of a stripe, read
 * wrongly, lands on the neighbouring column, not far away.
 *
 * The finest stripes can be skipped: a webcam often sees them blurred. The
 * position of a point is then only known to 2^skipped pixels.
 */
class GrayCodePattern
{
public:
  /**
   * @param outputSize      the size of the output, in pixels: the size of the images.
   * @param skippedFineBits how many of the finest series of stripes to skip, in each direction.
   */
  explicit GrayCodePattern(const QSize& outputSize, int skippedFineBits = 0);

  /// Returns the size of the output, which is also the size of the images.
  QSize outputSize() const { return _outputSize; }

  /// Returns the number of bits of the Gray code of a column (all of them, skipped or not).
  int columnBits() const { return _columnBits; }

  /// Returns the number of bits of the Gray code of a row (all of them, skipped or not).
  int rowBits() const { return _rowBits; }

  /// Returns how many of the finest bits are skipped, in each direction.
  int skippedFineBits() const { return _skippedFineBits; }

  /// Returns the number of images of the scan.
  int stepCount() const;

  /// Returns what image number @a index shows (from 0).
  PatternStep step(int index) const;

  /// Returns image number @a index, in shades of gray, of the size of the output.
  QImage image(int index) const;

  /// Returns the number of bits needed to number @a length positions (at least 1).
  static int bitsFor(int length);

  /// Returns the Gray code of @a value.
  static quint32 toGray(quint32 value);

  /// Returns the value whose Gray code is @a gray.
  static quint32 fromGray(quint32 gray);

  /// Returns true when the stripes of bit @a bit are white at @a coordinate.
  static bool isWhite(int coordinate, int bit) { return (toGray(quint32(coordinate)) >> bit) & 1u; }

private:
  // The number of bits used in each direction: those not skipped.
  int _usedColumnBits() const { return _columnBits - _skippedFineBits; }
  int _usedRowBits() const { return _rowBits - _skippedFineBits; }

  QSize _outputSize;
  int _columnBits;
  int _rowBits;
  int _skippedFineBits;
};

}

#endif /* GRAY_CODE_PATTERN_H_ */
