/*
 * ShapeRenderer.h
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

#ifndef SHAPE_RENDERER_H_
#define SHAPE_RENDERER_H_

#include <QMatrix4x4>
#include <QRect>
#include <QRectF>
#include <QSizeF>
#include <QSize>
#include <QTransform>
#include <QVector>

#include "BlendMode.h"
#include "ShapeGeometry.h"

namespace mmp {

class Effect;
class YuvTexture;

/**
 * The effect of a layer, drawn with its shape (see EffectRenderer).
 */
struct LayerEffectDrawing
{
  /// The effect; nothing is added when null.
  const Effect* effect = nullptr;

  /// The part of the image the layer shows, the rectangle around its input shape, in
  /// texture coordinates from (0, 0) at the top left of the image to (1, 1) at the bottom
  /// right (see EffectRenderer::layerPart()).
  QRectF part;

  /// The size of that part, in pixels of the source: RENDERSIZE for the effect.
  QSizeF size;
};

/**
 * Draws textured shapes with shaders.
 *
 * The shaders are in GLSL 1.20, with attributes and parameters only: no
 * ftransform(), gl_Color or matrix stack, so that they move to OpenGL 3.3 and
 * OpenGL ES by changing their header. The programs and the vertex buffer are
 * made once per group of shared OpenGL contexts (all MapMap contexts share one
 * group, see Qt::AA_ShareOpenGLContexts in main.cpp).
 *
 * All calls but viewMatrix() need a current OpenGL context.
 */
class ShapeRenderer
{
public:
  /**
   * Draws triangles (three vertices each) with the texture that Texture::bind()
   * bound, blended over what is drawn by the alpha of the texture times the opacity.
   * Blending stays on afterwards.
   *
   * @param vertices the triangles, in the coordinates that @a matrix transforms
   * @param matrix from those coordinates to OpenGL's clip coordinates (see viewMatrix())
   * @param opacity multiplies the alpha of the texture
   * @param yuv the planes of a video bound on units 0 to 2, or null for an RGBA texture on unit 0
   * @param bottomUp true when the first row of the texture is the bottom of the image
   * @param effect the effect of the layer, or null; one that cannot be drawn on a layer, or
   *        whose shader does not build, is left out, with a warning the first time
   * @param blend how the triangles mix with what is drawn under them. In Normal, nothing more
   *        is done. In another mode, the part of the framebuffer they cover is first copied
   *        (see copyBackdrop()), and the shader mixes with it after the effect and the
   *        opacity; nothing is drawn when the opacity is zero or the triangles are outside the
   *        viewport. When the copy cannot be made, the triangles are drawn in Normal, with a
   *        warning the first time.
   * @return false if the shaders could not be built (the reason is in the log)
   */
  static bool drawTriangles(const QVector<TexturedVertex>& vertices, const QMatrix4x4& matrix,
                            float opacity, const YuvTexture* yuv, bool bottomUp = false,
                            const LayerEffectDrawing* effect = nullptr,
                            BlendMode blend = BlendMode::Normal);

  /**
   * Returns the rectangle of the viewport that triangles cover, in pixels of the framebuffer
   * from its bottom left, as OpenGL counts them, with one pixel more on each side for the
   * smoothed edges, within the viewport. Empty when they are outside it. Only the corners of
   * the box of the vertices go through the matrix: under a rotation, the rectangle may be a
   * little larger than the triangles, never smaller.
   *
   * @param viewport the viewport, as glGetIntegerv(GL_VIEWPORT) gives it
   */
  static QRect coveredPixels(const QVector<TexturedVertex>& vertices, const QMatrix4x4& matrix,
                             const QRect& viewport);

  /**
   * Copies a rectangle of the framebuffer being drawn into, in the current context, into the
   * image of what is under a layer, bound to BLEND_BACKDROP_UNIT, at the same place. The image
   * has the size of the framebuffer up to the far corner of the viewport, one per context. A
   * framebuffer with several samples per pixel is copied with glBlitFramebuffer, which
   * averages them. The bindings of the framebuffer and the active texture unit are restored.
   *
   * @param pixels the rectangle, in pixels of the framebuffer from its bottom left
   * @param viewport the viewport, as glGetIntegerv(GL_VIEWPORT) gives it
   * @return false when it cannot be copied in this context (the reason is in the log)
   */
  static bool copyBackdrop(const QRect& pixels, const QRect& viewport);

  /// Returns how many times copyBackdrop() copied what is under a layer since MapMap
  /// started, for the tests and the measures.
  static int backdropCopies();

  /// Returns the current OpenGL viewport, in pixels of the framebuffer from its bottom left.
  static QRect currentViewport();

  /**
   * Returns the matrix from the logical coordinates of a painter to OpenGL's clip
   * coordinates, the same as the one QPainter's OpenGL engine uses.
   *
   * @param deviceTransform the painter's device transform (QPainter::deviceTransform())
   * @param viewportSize the size of the OpenGL viewport, in pixels of the device
   */
  static QMatrix4x4 viewMatrix(const QTransform& deviceTransform, const QSize& viewportSize);

  /// Whether the shaders, YUV included, build in the current OpenGL context.
  static bool isAvailable();

  /// Returns the size of the current OpenGL viewport, in pixels of the device.
  static QSize currentViewportSize();
};

} // namespace mmp

#endif /* SHAPE_RENDERER_H_ */
