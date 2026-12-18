/*
 * FloatImages.h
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


#ifndef FLOAT_IMAGES_H_
#define FLOAT_IMAGES_H_

#include <QString>
#include <QtGui/qopengl.h>

namespace mmp {

/**
 * Tells whether the graphics card draws into images of 16-bit floating-point numbers.
 *
 * A simulation keeps its state in such images: an ordinary image has 256 levels per
 * colour, from 0 to 1, and a change smaller than a level is lost. The graphics card
 * is tried once, in an OpenGL context made for it: a shader writes values that an
 * ordinary image cannot hold (negative, above 1, finer than a level), another shader
 * reads them back and says whether they are all there. The result is written to the
 * log, and kept until MapMap quits.
 */
class FloatImages
{
public:
  /// The internal format of the images, for glTexImage2D: four 16-bit floating-point numbers.
  static const GLint INTERNAL_FORMAT;

  /**
   * Returns true when the graphics card draws into images of 16-bit floating-point
   * numbers and reads them back in a shader with their values unchanged. Tried at the
   * first call, then remembered. The context current before the call is current again
   * after it.
   */
  static bool isSupported();

  /// Returns why the images cannot be drawn into, empty when they can or before the first try.
  static QString reason();

private:
  /// Tries in a context of its own; returns an empty text on success, else the reason.
  static QString _tryInOwnContext();

  /// Tries in the current context; returns an empty text on success, else the reason.
  static QString _tryInCurrentContext();
};

} // namespace mmp

#endif /* FLOAT_IMAGES_H_ */
