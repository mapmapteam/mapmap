/*
 * ShapeRenderer.cpp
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

#include "ShapeRenderer.h"

#include "Effect.h"
#include "EffectRenderer.h"
#include "BlendMode.h"
#include "YuvTexture.h"

#include <QDebug>
#include <QHash>
#include <QOpenGLBuffer>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QOpenGLShaderProgram>
#include <QPair>
#include <QSet>
#include <QSurfaceFormat>
#include <QVector4D>
#include <algorithm>
#include <cmath>
#include <cstddef>

namespace mmp {

namespace {

/// Attribute locations, fixed before linking so that both programs share them.
const int POSITION_LOCATION  = 0;
const int TEX_COORD_LOCATION = 1;

/// Number of components of a position (x, y) and of a texture coordinate (s, t, q).
const int POSITION_SIZE  = 2;
const int TEX_COORD_SIZE = 3;

/// Texture units of the planes of a video (see YuvTexture::bind()).
const int Y_UNIT = 0;
const int U_UNIT = 1;
const int V_UNIT = 2;

/// Texture unit of an RGBA texture (see Texture::bind()).
const int RGBA_UNIT = 0;

/// Near and far planes of the orthographic projection: shapes are flat, at depth 0.
const float NEAR_PLANE = -1.0f;
const float FAR_PLANE  = 1.0f;

/// Pixels added on each side of the rectangle a layer covers, for the smoothed edges.
const int COVERED_MARGIN = 1;

/// The first version of OpenGL, and of OpenGL ES, with glBlitFramebuffer.
const QPair<int, int> BLIT_VERSION(3, 0);

// Names of OpenGL 3.0 and of GL_EXT_framebuffer_blit, which OpenGL 2.1 lacks; same values.
#ifndef GL_READ_FRAMEBUFFER
#define GL_READ_FRAMEBUFFER 0x8CA8
#endif
#ifndef GL_DRAW_FRAMEBUFFER
#define GL_DRAW_FRAMEBUFFER 0x8CA9
#endif
#ifndef GL_READ_FRAMEBUFFER_BINDING
#define GL_READ_FRAMEBUFFER_BINDING 0x8CAA
#endif
#ifndef GL_DRAW_FRAMEBUFFER_BINDING
#define GL_DRAW_FRAMEBUFFER_BINDING 0x8CA6
#endif

/// The number of copies of what is under a layer (see ShapeRenderer::backdropCopies()).
int copies = 0;

/// Marks where the text that mixes with what is under a layer goes, in the shaders below.
const char* const BLEND_FUNCTIONS_PLACE = "//BLEND_FUNCTIONS\n";
const char* const BLEND_CALL_PLACE = "//BLEND_CALL\n";
const char* const BLEND_CALL = "  gl_FragColor = mm_blend(gl_FragColor);\n";

const char* VERTEX_SHADER =
  "#version 120\n"
  "attribute vec2 position;\n"
  "attribute vec3 texCoord;\n"
  "uniform mat4 matrix;\n"
  "varying vec3 vTexCoord;\n"
  "void main() {\n"
  "  gl_Position = matrix * vec4(position, 0.0, 1.0);\n"
  "  vTexCoord = texCoord;\n"
  "}\n";

// The texture is read at (s/q, t/q): dividing per pixel gives an exact perspective.
const char* RGBA_FRAGMENT_SHADER =
  "#version 120\n"
  "//BLEND_FUNCTIONS\n"
  "uniform sampler2D tex;\n"
  "uniform float opacity;\n"
  "uniform bool bottomUp;\n"
  "varying vec3 vTexCoord;\n"
  "void main() {\n"
  "  vec2 tc = vTexCoord.xy / vTexCoord.z;\n"
  "  if (bottomUp) tc.y = 1.0 - tc.y;\n"
  "  vec4 color = texture2D(tex, tc);\n"
  "  gl_FragColor = vec4(color.rgb, color.a * opacity);\n"
  "//BLEND_CALL\n"
  "}\n";

// Single-channel planes are GL_LUMINANCE (value in .r); interleaved chroma is
// GL_LUMINANCE_ALPHA (first byte in .r, second in .a). See YuvTexture.
const char* YUV_FRAGMENT_SHADER =
  "#version 120\n"
  "//BLEND_FUNCTIONS\n"
  "uniform sampler2D texY;\n"
  "uniform sampler2D texU;\n"
  "uniform sampler2D texV;\n"
  "uniform int chromaLayout;\n"
  "uniform mat4 colorMatrix;\n"
  "uniform float opacity;\n"
  "varying vec3 vTexCoord;\n"
  "void main() {\n"
  "  vec2 tc = vTexCoord.xy / vTexCoord.z;\n"
  "  float y = texture2D(texY, tc).r;\n"
  "  vec2 uv;\n"
  "  if (chromaLayout == 0) {\n"
  "    uv = vec2(texture2D(texU, tc).r, texture2D(texV, tc).r);\n"
  "  } else {\n"
  "    vec4 c = texture2D(texU, tc);\n"
  "    uv = (chromaLayout == 1) ? c.ra : c.ar;\n"
  "  }\n"
  "  vec3 rgb = (colorMatrix * vec4(y, uv, 1.0)).rgb;\n"
  "  gl_FragColor = vec4(clamp(rgb, 0.0, 1.0), opacity);\n"
  "//BLEND_CALL\n"
  "}\n";

/// The OpenGL objects of a group of shared contexts.
struct GroupResources
{
  QOpenGLShaderProgram* rgba = nullptr;
  QOpenGLShaderProgram* yuv = nullptr;
  /// The same, mixed with what is under the layer; built on first use, null when they do not
  /// build.
  QOpenGLShaderProgram* rgbaBlended = nullptr;
  QOpenGLShaderProgram* yuvBlended = nullptr;
  bool blendedBuilt = false;
  QOpenGLBuffer* vertexBuffer = nullptr;
  bool failed = false;
  /// Programs of the effects of layers, by key (see EffectRenderer::programKey()); null
  /// when the shader did not build.
  QHash<QString, QOpenGLShaderProgram*> effects;
};

/// Returns the text of a fragment shader above, mixed with what is under the layer or not.
QString fragmentText(const char* shader, bool blend)
{
  QString text = QString::fromLatin1(shader);
  text.replace(QLatin1String(BLEND_FUNCTIONS_PLACE), blend ? QLatin1String(blendShaderFunctions()) : QLatin1String(""));
  text.replace(QLatin1String(BLEND_CALL_PLACE), blend ? QLatin1String(BLEND_CALL) : QLatin1String(""));
  return text;
}

/// Builds a program from the vertex shader and @a fragmentShader, or returns null.
QOpenGLShaderProgram* buildProgram(const QString& fragmentShader, const char* name)
{
  QOpenGLShaderProgram* program = new QOpenGLShaderProgram;
  program->bindAttributeLocation("position", POSITION_LOCATION);
  program->bindAttributeLocation("texCoord", TEX_COORD_LOCATION);
  if (!program->addShaderFromSourceCode(QOpenGLShader::Vertex, VERTEX_SHADER) ||
      !program->addShaderFromSourceCode(QOpenGLShader::Fragment, fragmentShader) ||
      !program->link())
  {
    qWarning() << "Shapes cannot be drawn: the" << name << "shader does not build:" << program->log();
    delete program;
    return nullptr;
  }
  return program;
}

/// Returns the resources of the current context's group, made on first use, or null.
GroupResources* currentResources()
{
  static QHash<QOpenGLContextGroup*, GroupResources> resources;

  QOpenGLContext* context = QOpenGLContext::currentContext();
  if (!context)
    return nullptr;
  QOpenGLContextGroup* group = context->shareGroup();

  auto found = resources.find(group);
  if (found != resources.end())
    return found->failed ? nullptr : &found.value();

  GroupResources made;
  made.rgba = buildProgram(fragmentText(RGBA_FRAGMENT_SHADER, false), "RGBA");
  made.yuv  = buildProgram(fragmentText(YUV_FRAGMENT_SHADER, false), "YUV");
  made.vertexBuffer = new QOpenGLBuffer(QOpenGLBuffer::VertexBuffer);
  made.vertexBuffer->setUsagePattern(QOpenGLBuffer::StreamDraw);
  made.failed = !made.rgba || !made.yuv || !made.vertexBuffer->create();

  if (!made.failed)
  {
    made.rgba->bind();
    made.rgba->setUniformValue("tex", RGBA_UNIT);
    made.yuv->bind();
    made.yuv->setUniformValue("texY", Y_UNIT);
    made.yuv->setUniformValue("texU", U_UNIT);
    made.yuv->setUniformValue("texV", V_UNIT);
    made.yuv->release();
  }

  resources.insert(group, made);
  QObject::connect(group, &QObject::destroyed, [group]() {
    // The OpenGL objects die with the group; just forget the wrappers.
    resources.remove(group);
  });
  return made.failed ? nullptr : &resources[group];
}

/// Gives a program its texture units: the image or the planes of a video, and, mixed with what
/// is under the layer, that image.
void setTextureUnits(QOpenGLShaderProgram* program, bool yuv, bool blend)
{
  program->bind();
  if (yuv)
  {
    program->setUniformValue("texY", Y_UNIT);
    program->setUniformValue("texU", U_UNIT);
    program->setUniformValue("texV", V_UNIT);
  }
  else
    program->setUniformValue("tex", RGBA_UNIT);
  if (blend)
    program->setUniformValue("mm_backdrop", BLEND_BACKDROP_UNIT);
  program->release();
}

/// Returns the program of a shape without effect, mixed with what is under it or not, or null
/// when it does not build.
QOpenGLShaderProgram* plainProgram(GroupResources* resources, bool yuv, bool blend)
{
  if (!blend)
    return yuv ? resources->yuv : resources->rgba;
  if (!resources->blendedBuilt)
  {
    resources->blendedBuilt = true;
    resources->rgbaBlended = buildProgram(fragmentText(RGBA_FRAGMENT_SHADER, true), "blended RGBA");
    resources->yuvBlended = buildProgram(fragmentText(YUV_FRAGMENT_SHADER, true), "blended YUV");
    if (resources->rgbaBlended)
      setTextureUnits(resources->rgbaBlended, false, true);
    if (resources->yuvBlended)
      setTextureUnits(resources->yuvBlended, true, true);
  }
  return yuv ? resources->yuvBlended : resources->rgbaBlended;
}

/// The function of OpenGL 3.0 or of GL_EXT_framebuffer_blit.
typedef void (QOPENGLF_APIENTRYP BlitFunction)(GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint,
                                                GLbitfield, GLenum);

/// What a context keeps to copy what is under a layer: the image, its framebuffer, and the
/// function that copies a framebuffer with several samples per pixel.
struct Backdrop
{
  GLuint texture = 0;
  GLuint framebuffer = 0;
  QSize size;
  GLenum format = GL_RGBA;
  BlitFunction blit = nullptr;
  bool blitResolved = false;
};

/// Returns what the current context keeps to copy what is under a layer.
Backdrop& currentBackdrop()
{
  static QHash<QOpenGLContext*, Backdrop> backdrops;
  QOpenGLContext* context = QOpenGLContext::currentContext();
  auto found = backdrops.find(context);
  if (found != backdrops.end())
    return found.value();
  QObject::connect(context, &QOpenGLContext::aboutToBeDestroyed, [context]() {
    // A framebuffer belongs to its context; the image is shared with the others of the group.
    const Backdrop backdrop = backdrops.take(context);
    if (QOpenGLContext::currentContext() == context)
    {
      QOpenGLFunctions* gl = context->functions();
      gl->glDeleteFramebuffers(1, &backdrop.framebuffer);
      gl->glDeleteTextures(1, &backdrop.texture);
    }
  });
  return backdrops[context];
}

/// Returns glBlitFramebuffer, or its extension, in the current context, or null.
BlitFunction resolveBlit(QOpenGLContext* context)
{
  const QSurfaceFormat format = context->format();
  BlitFunction blit = nullptr;
  if (format.version() >= BLIT_VERSION || context->hasExtension("GL_ARB_framebuffer_object"))
    blit = reinterpret_cast<BlitFunction>(context->getProcAddress("glBlitFramebuffer"));
  if (!blit && context->hasExtension("GL_EXT_framebuffer_blit"))
    blit = reinterpret_cast<BlitFunction>(context->getProcAddress("glBlitFramebufferEXT"));
  return blit;
}

/// Returns the program that draws a shape with the effect of its layer, built on first use,
/// or null, with a warning the first time, when the effect cannot be drawn on a layer.
QOpenGLShaderProgram* effectProgram(GroupResources* resources, const Effect& effect, bool yuv, bool blend)
{
  const IsfShader* shader = effect.shader();
  if (!shader)
    return nullptr;
  if (!effect.canDrawOnLayer())
  {
    static QSet<QString> warned;
    if (!warned.contains(shader->id()))
    {
      warned.insert(shader->id());
      qWarning().noquote() << QStringLiteral("The effect %1 cannot be drawn on a layer: it reads gl_FragCoord, "
                                             "the position on the screen. Put it on a source.").arg(effect.effectName());
    }
    return nullptr;
  }

  const QString key = EffectRenderer::programKey(*shader, EffectRenderer::OnLayer, yuv, blend);
  auto found = resources->effects.constFind(key);
  if (found != resources->effects.constEnd())
    return found.value();
  QOpenGLShaderProgram* program =
      EffectRenderer::buildProgram(QString::fromLatin1(VERTEX_SHADER),
                                   EffectRenderer::fragmentShader(*shader, EffectRenderer::OnLayer, yuv, blend),
                                   effect.effectName());
  if (program && blend)
  {
    program->bind();
    program->setUniformValue("mm_backdrop", BLEND_BACKDROP_UNIT);
    program->release();
  }
  resources->effects.insert(key, program);
  return program;
}

/// Warns, the first time only, that the layers are drawn in Normal in this context.
void warnBlendUnavailable(const QString& reason)
{
  static bool warned = false;
  if (warned)
    return;
  warned = true;
  qWarning().noquote() << QStringLiteral("Blend modes cannot be drawn: %1. The layers are drawn in Normal.").arg(reason);
}

} // namespace

bool ShapeRenderer::drawTriangles(const QVector<TexturedVertex>& vertices, const QMatrix4x4& matrix,
                                  float opacity, const YuvTexture* yuv, bool bottomUp,
                                  const LayerEffectDrawing* effect, BlendMode blend)
{
  GroupResources* resources = currentResources();
  if (!resources)
    return false;
  if (vertices.isEmpty())
    return true;

  QOpenGLFunctions* gl = QOpenGLContext::currentContext()->functions();

  // Another mode reads what is under the triangles: copy it first, unless nothing would show.
  QSize backdropSize;
  if (blend != BlendMode::Normal)
  {
    if (opacity <= 0.0f)
      return true;
    const QRect viewport = currentViewport();
    const QRect covered = coveredPixels(vertices, matrix, viewport);
    if (covered.isEmpty())
      return true;
    if (copyBackdrop(covered, viewport))
      backdropSize = currentBackdrop().size;
    else
      blend = BlendMode::Normal;
  }
  const bool blends = blend != BlendMode::Normal;
  // The colours are mixed by the alpha of the image; the alpha of the view only grows, so
  // that an opaque view stays opaque. With glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA),
  // a half transparent image would leave the view at 75 % alpha, and a compositor that
  // honours it, as under Wayland, would show the desktop through the window.
  gl->glEnable(GL_BLEND);
  gl->glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

  QOpenGLShaderProgram* withEffect =
      (effect && effect->effect) ? effectProgram(resources, *effect->effect, yuv, blends) : nullptr;
  QOpenGLShaderProgram* program = withEffect ? withEffect : plainProgram(resources, yuv, blends);
  if (!program)
  {
    // The blended shaders do not build here: Normal still does.
    warnBlendUnavailable(QStringLiteral("their shaders do not build"));
    program = yuv ? resources->yuv : resources->rgba;
  }
  program->bind();
  program->setUniformValue("matrix", matrix);
  if (blends)
  {
    program->setUniformValue("mm_blendMode", GLint(blend));
    program->setUniformValue("mm_backdropSize", QSizeF(backdropSize));
  }
  if (withEffect)
    EffectRenderer::setUniforms(program, *effect->effect, yuv, bottomUp, effect->part, effect->size, opacity);
  else
  {
    program->setUniformValue("opacity", opacity);
    if (!yuv)
      program->setUniformValue("bottomUp", GLint(bottomUp));
    if (yuv)
    {
      program->setUniformValue("chromaLayout", yuv->chromaLayout());
      program->setUniformValue("colorMatrix", yuv->conversionMatrix());
    }
  }

  QOpenGLBuffer* buffer = resources->vertexBuffer;
  buffer->bind();
  buffer->allocate(vertices.constData(), int(vertices.size() * sizeof(TexturedVertex)));

  program->enableAttributeArray(POSITION_LOCATION);
  program->enableAttributeArray(TEX_COORD_LOCATION);
  program->setAttributeBuffer(POSITION_LOCATION, GL_FLOAT, offsetof(TexturedVertex, x),
                              POSITION_SIZE, sizeof(TexturedVertex));
  program->setAttributeBuffer(TEX_COORD_LOCATION, GL_FLOAT, offsetof(TexturedVertex, s),
                              TEX_COORD_SIZE, sizeof(TexturedVertex));

  {
    const EffectRenderer::SeamlessReading seamless(withEffect ? effect->effect : nullptr, yuv);
    gl->glDrawArrays(GL_TRIANGLES, 0, GLsizei(vertices.size()));
  }

  program->disableAttributeArray(TEX_COORD_LOCATION);
  program->disableAttributeArray(POSITION_LOCATION);
  buffer->release();
  program->release();
  return true;
}

QRect ShapeRenderer::coveredPixels(const QVector<TexturedVertex>& vertices, const QMatrix4x4& matrix,
                                   const QRect& viewport)
{
  if (vertices.isEmpty() || viewport.isEmpty())
    return QRect();

  // The box of the vertices, in the coordinates of the shape. A mesh has tens of thousands of
  // vertices, and this runs at every image: only the four corners of the box go through the
  // matrix. What is inside the box stays inside the image of its corners, as w, which varies
  // linearly, stays positive between corners where it is positive.
  float minX = INFINITY;
  float maxX = -INFINITY;
  float minY = INFINITY;
  float maxY = -INFINITY;
  for (const TexturedVertex& vertex : vertices)
  {
    minX = std::min(minX, vertex.x);
    maxX = std::max(maxX, vertex.x);
    minY = std::min(minY, vertex.y);
    maxY = std::max(maxY, vertex.y);
  }
  const QVector4D corners[] = {
    QVector4D(minX, minY, 0.0f, 1.0f), QVector4D(maxX, minY, 0.0f, 1.0f),
    QVector4D(maxX, maxY, 0.0f, 1.0f), QVector4D(minX, maxY, 0.0f, 1.0f)
  };

  float left = INFINITY;
  float right = -INFINITY;
  float bottom = INFINITY;
  float top = -INFINITY;
  for (const QVector4D& corner : corners)
  {
    // Clip coordinates, then pixels of the framebuffer, from its bottom left.
    const QVector4D clip = matrix * corner;
    if (clip.w() <= 0.0f)
      return viewport;
    const float x = viewport.x() + (clip.x() / clip.w() + 1.0f) * 0.5f * viewport.width();
    const float y = viewport.y() + (clip.y() / clip.w() + 1.0f) * 0.5f * viewport.height();
    left = qMin(left, x);
    right = qMax(right, x);
    bottom = qMin(bottom, y);
    top = qMax(top, y);
  }
  const QRect pixels(QPoint(int(std::floor(left)) - COVERED_MARGIN, int(std::floor(bottom)) - COVERED_MARGIN),
                     QPoint(int(std::ceil(right)) + COVERED_MARGIN - 1, int(std::ceil(top)) + COVERED_MARGIN - 1));
  return pixels.intersected(viewport);
}

bool ShapeRenderer::copyBackdrop(const QRect& pixels, const QRect& viewport)
{
  QOpenGLContext* context = QOpenGLContext::currentContext();
  if (!context || pixels.isEmpty())
    return false;
  QOpenGLFunctions* gl = context->functions();
  Backdrop& backdrop = currentBackdrop();

  // The framebuffer drawn into: that of the view (QOpenGLWidget draws into one of its own),
  // or of an image.
  GLint drawn = 0;
  GLint samples = 0;
  GLint alphaBits = 1; // As it stays where it cannot be asked.
  gl->glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawn);
  gl->glGetIntegerv(GL_SAMPLES, &samples);
  gl->glGetIntegerv(GL_ALPHA_BITS, &alphaBits);
  // A window may have no alpha, and OpenGL only copies it to an image that has none either.
  const GLenum format = alphaBits > 0 ? GL_RGBA : GL_RGB;
  if (samples > 0 && !backdrop.blitResolved)
  {
    backdrop.blitResolved = true;
    backdrop.blit = resolveBlit(context);
  }
  if (samples > 0 && !backdrop.blit)
  {
    warnBlendUnavailable(QStringLiteral("this OpenGL cannot copy a view with several samples per pixel"));
    return false;
  }

  // The image covers the framebuffer up to the far corner of the viewport, so that a pixel
  // has the same coordinates in both: a copy of several samples cannot move them.
  const QSize size(viewport.x() + viewport.width(), viewport.y() + viewport.height());
  gl->glActiveTexture(GL_TEXTURE0 + BLEND_BACKDROP_UNIT);
  if (!backdrop.texture)
    gl->glGenTextures(1, &backdrop.texture);
  gl->glBindTexture(GL_TEXTURE_2D, backdrop.texture);
  if (backdrop.size != size || backdrop.format != format)
  {
    gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    gl->glTexImage2D(GL_TEXTURE_2D, 0, GLint(format), size.width(), size.height(), 0, format, GL_UNSIGNED_BYTE, nullptr);
    backdrop.size = size;
    backdrop.format = format;
    if (backdrop.framebuffer)
    {
      gl->glDeleteFramebuffers(1, &backdrop.framebuffer);
      backdrop.framebuffer = 0;
    }
  }

  bool copied = true;
  if (samples == 0)
  {
    // One sample per pixel: copied straight into the image.
    gl->glCopyTexSubImage2D(GL_TEXTURE_2D, 0, pixels.x(), pixels.y(), pixels.x(), pixels.y(),
                            pixels.width(), pixels.height());
  }
  else
  {
    if (!backdrop.framebuffer)
    {
      gl->glGenFramebuffers(1, &backdrop.framebuffer);
      gl->glBindFramebuffer(GL_FRAMEBUFFER, backdrop.framebuffer);
      gl->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, backdrop.texture, 0);
      copied = gl->glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    }
    // Without glBlitFramebuffer, there is no separate binding to read from.
    GLint read = drawn;
    gl->glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read);
    if (copied)
    {
      // The scissor of QPainter would cut the copy.
      const bool scissor = gl->glIsEnabled(GL_SCISSOR_TEST);
      gl->glDisable(GL_SCISSOR_TEST);
      gl->glBindFramebuffer(GL_READ_FRAMEBUFFER, GLuint(drawn));
      gl->glBindFramebuffer(GL_DRAW_FRAMEBUFFER, backdrop.framebuffer);
      const int right = pixels.x() + pixels.width();
      const int top = pixels.y() + pixels.height();
      backdrop.blit(pixels.x(), pixels.y(), right, top, pixels.x(), pixels.y(), right, top,
                    GL_COLOR_BUFFER_BIT, GL_NEAREST);
      if (scissor)
        gl->glEnable(GL_SCISSOR_TEST);
    }
    else
      warnBlendUnavailable(QStringLiteral("the image of what is under a layer cannot be drawn into"));
    gl->glBindFramebuffer(GL_READ_FRAMEBUFFER, GLuint(read));
    gl->glBindFramebuffer(GL_DRAW_FRAMEBUFFER, GLuint(drawn));
  }
  gl->glActiveTexture(GL_TEXTURE0);
  if (copied)
    copies++;
  return copied;
}

int ShapeRenderer::backdropCopies()
{
  return copies;
}

QRect ShapeRenderer::currentViewport()
{
  // x, y, width, height.
  GLint viewport[4] = { 0, 0, 0, 0 };
  QOpenGLContext* context = QOpenGLContext::currentContext();
  if (context)
    context->functions()->glGetIntegerv(GL_VIEWPORT, viewport);
  return QRect(viewport[0], viewport[1], viewport[2], viewport[3]);
}

bool ShapeRenderer::isAvailable()
{
  return currentResources() != nullptr;
}

QMatrix4x4 ShapeRenderer::viewMatrix(const QTransform& deviceTransform, const QSize& viewportSize)
{
  // Device pixels, y down, to clip coordinates.
  QMatrix4x4 matrix;
  matrix.ortho(0, viewportSize.width(), viewportSize.height(), 0, NEAR_PLANE, FAR_PLANE);
  return matrix * QMatrix4x4(deviceTransform);
}

QSize ShapeRenderer::currentViewportSize()
{
  // x, y, width, height.
  GLint viewport[4] = { 0, 0, 0, 0 };
  QOpenGLContext* context = QOpenGLContext::currentContext();
  if (context)
    context->functions()->glGetIntegerv(GL_VIEWPORT, viewport);
  return QSize(viewport[2], viewport[3]);
}

} // namespace mmp
