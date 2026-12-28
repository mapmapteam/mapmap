/*
 * PassImages.h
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

#ifndef PASS_IMAGES_H_
#define PASS_IMAGES_H_

#include <QSize>
#include <QVector>
#include <QtGui/qopengl.h>

#include "IsfShader.h"

namespace mmp {

/**
 * The images that the passes of a generator draw into and read (see IsfShader::Buffer),
 * apart from the image of the generator that the shapes read.
 *
 * An image kept from one frame to the next is a pair of textures: the shader reads the
 * one drawn last while it draws the other, then they swap. Another image is one texture.
 * They are drawn by the generator only, in the context that draws it; the views never
 * read them, so they need neither fences nor mipmaps. They are read with smoothing: read
 * at the centre of a pixel, they give its exact value.
 *
 * The textures are shared by the contexts of MapMap; the framebuffer that draws into them
 * is given by the caller, since framebuffers are not shared.
 */
class PassImages
{
public:
  /// What an image is made of.
  struct Format
  {
    QSize size;
    bool isFloat = false;
    bool persistent = false;
    IsfShader::TextureWrap wrap = IsfShader::ClampToEdge;
  };

  /**
   * Makes the images of these formats, in order. An image whose size, precision or keeping
   * changed is made again and cleared to transparent black: what it held is lost. The
   * framebuffer given, bound to GL_FRAMEBUFFER, clears them; it is left bound.
   * Returns false, with a warning, when an image cannot be made or drawn into.
   *
   * @param remadeKept set to true when a kept image was made, or made again, or null
   */
  bool prepare(const QVector<Format>& formats, GLuint framebuffer, bool* remadeKept = nullptr);

  /// Returns the number of images.
  int count() const { return int(_images.size()); }

  /// Returns the size of an image.
  QSize size(int index) const { return _images.at(index).format.size; }

  /// Binds the texture of an image to read, the one drawn last, to the active texture unit,
  /// with what is read beyond its edges and smoothing.
  void bindForReading(int index) const;

  /// Binds an empty image, one pixel of transparent black, to the active texture unit: what a
  /// pass reads of the image it draws into, which it cannot read at the same time. A unit left
  /// without a texture would be read as opaque black, and macOS reports it.
  void bindEmptyForReading() const;

  /// Attaches the texture of an image to draw into to the framebuffer bound. Returns false when
  /// it cannot be drawn into.
  bool attachForDrawing(int index) const;

  /// Called once an image is drawn: for a kept image, the texture drawn becomes the one read.
  void finishDrawing(int index);

  /// Clears every image to transparent black, with the framebuffer given, left bound.
  void clear(GLuint framebuffer);

  /// Returns the textures made so far, so that their owner can free them. Those made again
  /// are freed here, in the context that draws.
  QVector<GLuint> textureIds() const;

private:
  /// Number of textures of a kept image.
  static const int N_KEPT_TEXTURES = 2;

  struct Image
  {
    Format format;
    GLuint textures[N_KEPT_TEXTURES] = { 0, 0 };
    /// The texture drawn last, read by the passes.
    int front = 0;

    /// Returns the texture drawn into: the other one for a kept image, the only one otherwise.
    int back() const { return format.persistent ? 1 - front : 0; }
  };

  /// Makes the textures of an image, cleared; false when they cannot be drawn into.
  bool _make(Image& image, GLuint framebuffer);

  /// Frees the textures of an image.
  void _free(Image& image);

  /// Makes the empty image read by a pass for the one it draws into, once.
  void _makeEmpty();

  QVector<Image> _images;
  /// The empty image, or 0 before the first images are made.
  GLuint _emptyTexture = 0;
};

} // namespace mmp

#endif /* PASS_IMAGES_H_ */
