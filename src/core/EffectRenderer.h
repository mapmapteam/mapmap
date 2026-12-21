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
#include <QMatrix4x4>
#include <QRectF>
#include <QSizeF>
#include <QString>
#include <QVector>
#include <QtGui/qopengl.h>
#include <functional>

#include "IntermediateImage.h"
#include "ShapeGeometry.h"

class QOpenGLShaderProgram;

namespace mmp {

class Effect;
class IsfShader;
class Layer;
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
 * - on a layer, the last effect is drawn with the shape, in the same shader (see
 *   ShapeRenderer), and the others before it into an image of the part (see
 *   drawLayerTriangles()): the position of each goes from 0 to 1 across the part of the image
 *   the layer shows, the rectangle around its input shape, and RENDERSIZE is the size of that
 *   part in pixels. When an effect of the layer reads around the part (EXTENT "source", see
 *   IsfShader::extent()), that image covers the whole source instead, the part at its place.
 *
 * Reading outside the image an effect is given gives what its GL_TEXTURE_WRAP says (see
 * IsfShader::textureWrap()), transparent by default, at every rank of a stack: outside the part
 * of a layer, and on a source outside the source. Outside the source, a layer reads transparent.
 * The preamble names what it adds with the prefix "mm_" (see IsfShader::RESERVED_PREFIX).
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

/**
 * Returns the triangles of a shape with their texture coordinates moved from the whole image
 * to a part of it, which then goes from (0, 0) to (1, 1): for a shape that reads an image of
 * that part only, as the image of the effects of a layer. The perspective is kept.
 *
 * @param part the part, in texture coordinates from (0, 0) at the top left of the image
 */
QVector<TexturedVertex> verticesInPart(const QVector<TexturedVertex>& vertices, const QRectF& part);

/**
 * Draws triangles of a layer in an output view, with the effects and the blend mode of the
 * layer (see ShapeRenderer::drawTriangles()). The last effect that acts is drawn with the
 * shape; the others, if any, first into the image of the effects of the layer (see
 * Layer::updateEffectImage()), which it reads. A layer without input shape is drawn without
 * effects.
 *
 * @param source the source of the layer, whose image (Texture::bindShown()) is bound; it is
 *        bound again afterwards
 * @return false if the shaders could not be built (the reason is in the log)
 */
bool drawLayerTriangles(Layer& layer, Texture& source, const QVector<TexturedVertex>& vertices,
                        const QMatrix4x4& matrix, float opacity);

/// Returns true when a shader reads its image with jumps that the read functions make seamless:
/// with IMG_NORM_PIXEL_SEAMLESS, or repeated by its GL_TEXTURE_WRAP.
bool readsSeamless(const IsfShader& shader);

/**
 * Turns off, for its life, the anisotropic filtering of the image bound to RGBA_UNIT, when an
 * effect reads it seamlessly (see readsSeamless()), then gives it back. That filtering reads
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
 * What the first effect of a stack reads: an image bound to the units of the effects, and the
 * part of it that is read.
 */
struct EffectInput
{
  /// Binds the image (see Texture::bind()); release undoes it.
  std::function<void()> bind;
  std::function<void()> release;

  /// Returns the planes of a video that bind bound, or null for an RGBA image on unit 0.
  std::function<const YuvTexture*()> yuv;

  /// True when the first row of the image is the bottom.
  bool bottomUp = false;

  /// The part read, in texture coordinates from (0, 0) at the top left to (1, 1) at the
  /// bottom right.
  QRectF part = QRectF(0, 0, 1, 1);

  /// The whole image of a source, as it is (Texture::bind()).
  static EffectInput of(Texture& source);

  /// A part of the image that the shapes of a source show (Texture::bindShown()).
  static EffectInput shown(Texture& source, const QRectF& part);
};

/**
 * An image drawn by a stack of effects: on a source, the image of the source with its effects,
 * drawn by the first view that paints a frame (see Texture::updateShown()); on a layer, the
 * part the layer shows with all its effects but the last one (see Layer::updateEffectImage()).
 *
 * Each effect is one pass over the whole image. The first one reads the input, each next one
 * the image of the previous pass, and the last one draws into the image that is read
 * afterwards. The passes in between take turns between the two textures of a single working
 * image, so that the memory does not grow with the number of effects.
 */
class EffectStackImage
{
public:
  EffectStackImage();

  /**
   * Draws the effects over input, in order, into this image, in the current context. An
   * effect whose shader does not build is left out, with a warning.
   *
   * @param size the size of this image, in pixels
   * @param renderSize the size of the part read, in pixels: RENDERSIZE for every effect
   * @param wholeImage false for an image of the part read only; true for an image of the whole
   *        image of the input, where the part keeps its place and its positions: outside it, an
   *        effect leaves the image as it is, unless it reads around the part (see
   *        Effect::readsAroundThePart())
   * @return false when no effect can be drawn: the image is then not changed
   */
  bool render(const EffectInput& input, const QList<Effect*>& effects, const QSize& size, const QSizeF& renderSize,
              bool wholeImage = false);

  /// Binds the last image drawn to texture unit 0 (see IntermediateImage::bind()).
  void bind(IntermediateImage::Filtering filtering = IntermediateImage::Smooth) { _image.bind(filtering); }

  /// Returns the size of the last image drawn.
  QSize size() const { return _image.size(); }

  /// Returns how many times the image was drawn.
  int renderCount() const { return _renderCount; }

  /// Returns how many passes were drawn, one per effect each time the image was drawn.
  int passCount() const { return _passCount; }

  /// Returns the textures made so far, so that their owner can free them.
  QVector<GLuint> textureIds() const { return _image.textureIds() + _work.textureIds(); }

private:
  /// The image read afterwards: the result of the last pass.
  IntermediateImage _image;

  /// The results of the passes before the last one.
  IntermediateImage _work;

  int _renderCount;
  int _passCount;
};

} // namespace mmp

#endif /* EFFECTRENDERER_H_ */
