/*
 * EffectRenderer.h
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

#ifndef EFFECTRENDERER_H_
#define EFFECTRENDERER_H_

#include <QList>
#include <QRectF>
#include <QSizeF>
#include <QString>
#include <QVector>
#include <QtGui/qopengl.h>

#include "IntermediateImage.h"

class QOpenGLShaderProgram;

namespace mmp {

class Effect;
class IsfShader;
class Texture;
class YuvTexture;

/**
 * Draws effects (see Effect) written as ISF shaders with an "inputImage".
 *
 * The text of an effect is assembled with a preamble that gives it what ISF promises: the
 * functions that read the image (IMG_NORM_PIXEL, IMG_PIXEL, IMG_THIS_PIXEL,
 * IMG_THIS_NORM_PIXEL, IMG_SIZE), its position isf_FragNormCoord, from (0, 0) at the bottom
 * left to (1, 1) at the top right, and RENDERSIZE. It adds IMG_NORM_PIXEL_SEAMLESS, for the
 * effects whose position jumps from one place of the image to another between two
 * neighbouring pixels (see docs/extensions/isf.md). Two places:
 *
 * - on a source, the effect is drawn over the whole image of the source, in an image of the
 *   same size (see SourceEffectImage);
 * - on a layer, it is drawn with the shape, in the same shader (see ShapeRenderer): its
 *   position goes from 0 to 1 across the part of the image the layer shows, the rectangle
 *   around its input shape, and RENDERSIZE is the size of that part in pixels.
 *
 * Reading outside the source gives transparent, whatever the source; reading outside the
 * part of a layer gives the image of the source there. The preamble names what it adds
 * with the prefix "mm_" (see IsfShader::RESERVED_PREFIX).
 */
namespace EffectRenderer {

/// Where an effect is drawn.
enum Place { OnSource, OnLayer };

/// Attribute locations of the programs of effects: the position of a vertex, and on a
/// layer its homogeneous texture coordinate (see TexturedVertex).
const int POSITION_LOCATION = 0;
const int TEX_COORD_LOCATION = 1;

/// Texture units of an RGBA image and of the planes of a video (see Texture::bind()).
const int RGBA_UNIT = 0;
const int Y_UNIT = 0;
const int U_UNIT = 1;
const int V_UNIT = 2;

/// Returns the vertex shader of an effect on a source: two triangles over the target,
/// given as positions from -1 to 1, with the attribute "position".
QString sourceVertexShader();

/**
 * Returns the fragment shader of an effect, in GLSL 1.20.
 *
 * @param shader the effect; its main() is renamed and called by the main() of the preamble
 * @param place on a source (the varying mm_normCoord gives the position) or on a layer (the
 *        varying vTexCoord gives the homogeneous texture coordinate, as for the shapes)
 * @param yuv true to read the planes of a video, false an RGBA image
 * @param blend on a layer, true to mix the result with what is under the layer, after the
 *        opacity (see blendShaderFunctions())
 */
QString fragmentShader(const IsfShader& shader, Place place, bool yuv, bool blend = false);

/// Returns what identifies the program of an effect among those built.
QString programKey(const IsfShader& shader, Place place, bool yuv, bool blend = false);

/**
 * Builds a program in the current context, or returns nullptr with a warning naming the
 * effect. The attributes "position" and "texCoord" are bound to their locations.
 */
QOpenGLShaderProgram* buildProgram(const QString& vertexShader, const QString& fragmentShader,
                                   const QString& effectName);

/**
 * Gives the bound program of an effect its values: the texture units, the conversion of a
 * video, the part of the image, RENDERSIZE, the opacity, the mix and the settings of the
 * effect.
 *
 * @param part the part of the image read, in texture coordinates from (0, 0) at the top left
 *        of the image to (1, 1) at the bottom right
 * @param renderSize the size of that part, in pixels
 * @param opacity multiplies the alpha the effect gives
 */
void setUniforms(QOpenGLShaderProgram* program, const Effect& effect, const YuvTexture* yuv, bool bottomUp,
                 const QRectF& part, const QSizeF& renderSize, float opacity);

/**
 * Returns the part of the image that a layer shows, in texture coordinates, from the
 * rectangle around its input shape and the place of the texture, both in the coordinates of
 * the source view. Its sides are kept above a tiny size, so that an input shape whose
 * vertices are on a line gives finite positions.
 */
QRectF layerPart(const QRectF& inputBounds, const QRectF& textureRect);

/// Returns true when the code of a shader reads with IMG_NORM_PIXEL_SEAMLESS.
bool readsSeamless(const IsfShader& shader);

/**
 * Turns off, for its life, the anisotropic filtering of the image bound to RGBA_UNIT, when an
 * effect reads it with IMG_NORM_PIXEL_SEAMLESS, then gives it back. That filtering reads
 * several points spread along the jump of the position between two neighbouring pixels, which
 * the bias of the seamless read cannot shorten: a seam would remain. The images that have it
 * are those with smaller copies (see IntermediateImage::bind()); the planes of a video have
 * none.
 */
class SeamlessReading
{
public:
  /// In the current context, with the image bound; effect may be null.
  SeamlessReading(const Effect* effect, const YuvTexture* yuv);
  ~SeamlessReading();

  SeamlessReading(const SeamlessReading&) = delete;
  SeamlessReading& operator=(const SeamlessReading&) = delete;

private:
  /// The anisotropy given back; 0 when nothing was changed.
  GLfloat _anisotropy;
};

} // namespace EffectRenderer

/**
 * The image of a source with its effects: an intermediate image of the size of the source,
 * drawn by the first view that paints a frame (see Texture::updateShown()).
 *
 * Each effect is one pass over the whole image. The first one reads the source, each next
 * one the image of the previous pass, and the last one draws into the image the shapes read.
 * The passes in between take turns between the two textures of a single working image, so
 * that the memory does not grow with the number of effects.
 */
class SourceEffectImage
{
public:
  SourceEffectImage();

  /**
   * Binds the image of source (Texture::bind()) and draws the effects over it, in order,
   * into this image, in the current context. An effect whose shader does not build is left
   * out, with a warning. Returns false when no effect can be drawn: the shapes then read the
   * source as it is.
   */
  bool render(Texture& source, const QList<Effect*>& effects);

  /// Binds the last image drawn to texture unit 0 (see IntermediateImage::bind()).
  void bind() { _image.bind(); }

  /// Returns how many times the image was drawn.
  int renderCount() const { return _renderCount; }

  /// Returns how many passes were drawn, one per effect each time the image was drawn.
  int passCount() const { return _passCount; }

  /// Returns the textures made so far, so that their owner can free them.
  QVector<GLuint> textureIds() const { return _image.textureIds() + _work.textureIds(); }

private:
  /// The image the shapes read: the result of the last pass.
  IntermediateImage _image;

  /// The results of the passes before the last one.
  IntermediateImage _work;

  int _renderCount;
  int _passCount;
};

} // namespace mmp

#endif /* EFFECTRENDERER_H_ */
