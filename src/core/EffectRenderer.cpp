/*
 * EffectRenderer.cpp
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

#include "EffectRenderer.h"

#include "BlendMode.h"
#include "Effect.h"
#include "IsfShader.h"
#include "IsfUniforms.h"
#include "Layer.h"
#include "ShapeRenderer.h"
#include "Source.h"
#include "YuvTexture.h"

#include <QDebug>
#include <QHash>
#include <QOpenGLBuffer>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QOpenGLShaderProgram>
#include <QRegularExpression>

// From GL_EXT_texture_filter_anisotropic, which the headers of some systems lack.
#ifndef GL_TEXTURE_MAX_ANISOTROPY_EXT
#define GL_TEXTURE_MAX_ANISOTROPY_EXT 0x84FE
#endif

namespace mmp {

namespace {

/// The anisotropy of an image read without anisotropic filtering.
const GLfloat NO_ANISOTROPY = 1.0f;

/// The name of the seamless read in the code of an effect.
const char* const SEAMLESS_READ = "IMG_NORM_PIXEL_SEAMLESS";

/// Smallest side of the part of a layer, in texture coordinates: an input shape whose
/// vertices are on a line still gives finite positions.
const qreal MIN_PART_SIDE = 1e-6;

/// Number of components of a position (x, y).
const int POSITION_SIZE = 2;

/// Two triangles covering the whole target, in clip coordinates.
const GLfloat FULL_TARGET[] = {
  -1, -1,   1, -1,   1, 1,
  -1, -1,   1,  1,  -1, 1,
};

/// Number of vertices of FULL_TARGET.
const int N_FULL_TARGET_VERTICES = int(sizeof(FULL_TARGET) / (POSITION_SIZE * sizeof(GLfloat)));

/// The name the main() of an effect takes, so that the preamble's main() calls it.
const char* const EFFECT_MAIN = "mm_effectMain";

const char* const SOURCE_VERTEX_SHADER =
  "#version 120\n"
  "attribute vec2 position;\n"
  "varying vec2 mm_normCoord;\n"
  "void main() {\n"
  "  mm_normCoord = position * 0.5 + 0.5;\n"
  "  gl_Position = vec4(position, 0.0, 1.0);\n"
  "}\n";

// What every effect is given. mm_rect is the part read, in texture coordinates from the top
// left; isf_FragNormCoord goes from the bottom left, as in ISF.
const char* const COMMON_HEADER =
  "#version 120\n"
  "uniform vec2 RENDERSIZE;\n"
  "uniform vec4 mm_rect;\n"
  "uniform bool mm_bottomUp;\n"
  "uniform float mm_opacity;\n"
  "uniform float mm_mix;\n"
  "vec2 isf_FragNormCoord;\n";

// mm_sample(tc, bias) reads a smaller, smoother copy of the image (a level of its mipmap) when
// bias is above 0, a larger, sharper one below, than the graphics card would choose.
const char* const RGBA_SAMPLER =
  "uniform sampler2D mm_tex;\n"
  "vec4 mm_sample(vec2 tc) { return texture2D(mm_tex, tc); }\n"
  "vec4 mm_sample(vec2 tc, float bias) { return texture2D(mm_tex, tc, bias); }\n";

// As the YUV shader of ShapeRenderer: one plane per unit, or interleaved chroma.
const char* const YUV_SAMPLER =
  "uniform sampler2D mm_texY;\n"
  "uniform sampler2D mm_texU;\n"
  "uniform sampler2D mm_texV;\n"
  "uniform int mm_chromaLayout;\n"
  "uniform mat4 mm_colorMatrix;\n"
  "vec4 mm_sample(vec2 tc, float bias) {\n"
  "  float y = texture2D(mm_texY, tc, bias).r;\n"
  "  vec2 uv;\n"
  "  if (mm_chromaLayout == 0) {\n"
  "    uv = vec2(texture2D(mm_texU, tc, bias).r, texture2D(mm_texV, tc, bias).r);\n"
  "  } else {\n"
  "    vec4 c = texture2D(mm_texU, tc, bias);\n"
  "    uv = (mm_chromaLayout == 1) ? c.ra : c.ar;\n"
  "  }\n"
  "  return vec4(clamp((mm_colorMatrix * vec4(y, uv, 1.0)).rgb, 0.0, 1.0), 1.0);\n"
  "}\n"
  "vec4 mm_sample(vec2 tc) { return mm_sample(tc, 0.0); }\n";

// Beyond the edges of the image the effect is given, what its GL_TEXTURE_WRAP says (MM_WRAP, the
// value of IsfShader::TextureWrap, defined before): transparent by default, at every rank of a
// stack, outside the part a layer shows (normCoord outside 0 to 1). Outside the source, whatever
// it is, transparent, since the planes of a video repeat their border. With EXTENT "source"
// (MM_EXTENT_SOURCE), the image is the whole source, or the whole image of a stack drawn over
// it: beyond the part, the effect reads the image there, and GL_TEXTURE_WRAP acts beyond the
// edges of the source. On a source, the part is the whole image: it changes nothing.
//
// mm_wrap() brings a position back inside the image, from 0 to 1, or returns false where the
// effect reads transparent. A position brought back stays half a pixel inside, so that the
// graphics card mixes in nothing beyond the edge: on a layer, the image around the part.
//
// mm_readSeamless() reads at normCoord, but chooses the copy of the image as if reading at
// smoothCoord, the same position without its jumps. Where an effect jumps from one place of
// the image to another between two neighbouring pixels, as between two tiles, the graphics card
// takes the jump for a very shrunk image and reads its smallest copy: a grey seam. The bias
// gives back the copy that the size of the pixels on smoothCoord calls for. It only ever makes
// the copy sharper. The image repeated by REPEAT jumps at its edges: mm_read() reads it in the
// same way, with normCoord as the position without jumps.
const char* const READ_FUNCTIONS =
  "vec2 mm_texCoord(vec2 normCoord) {\n"
  "  return mm_rect.xy + vec2(normCoord.x, 1.0 - normCoord.y) * mm_rect.zw;\n"
  "}\n"
  "bool mm_outside(vec2 tc) {\n"
  "  return tc.x < 0.0 || tc.y < 0.0 || tc.x > 1.0 || tc.y > 1.0;\n"
  "}\n"
  "bool mm_wrap(inout vec2 p, vec2 halfPixel) {\n"
  "#if MM_WRAP == 0\n"
  "  return !mm_outside(p);\n"
  "#else\n"
  "#if MM_WRAP == 2\n"
  "  p = fract(p);\n"
  "#elif MM_WRAP == 3\n"
  "  p = 1.0 - abs(mod(p, 2.0) - 1.0);\n"
  "#endif\n"
  "  p = clamp(p, halfPixel, 1.0 - halfPixel);\n"
  "  return true;\n"
  "#endif\n"
  "}\n"
  // tc: where the effect reads in the image bound; p: the same place in positions of the part,
  // for mm_bias().
  "bool mm_locate(vec2 normCoord, out vec2 p, out vec2 tc) {\n"
  "#if MM_EXTENT_SOURCE\n"
  "  tc = mm_texCoord(normCoord);\n"
  "  bool inside = mm_wrap(tc, 0.5 * mm_rect.zw / RENDERSIZE);\n"
  "  p = (tc - mm_rect.xy) / mm_rect.zw;\n"
  "  if (!inside) return false;\n"
  "#else\n"
  "  p = normCoord;\n"
  "  tc = vec2(0.0);\n"
  "  if (!mm_wrap(p, 0.5 / RENDERSIZE)) return false;\n"
  "  tc = mm_texCoord(p);\n"
  "  if (mm_outside(tc)) return false;\n"
  "#endif\n"
  "  if (mm_bottomUp) tc.y = 1.0 - tc.y;\n"
  "  return true;\n"
  "}\n"
  "float mm_pixelSize(vec2 normCoord) {\n"
  "  vec2 pixels = normCoord * RENDERSIZE;\n"
  "  return max(max(length(dFdx(pixels)), length(dFdy(pixels))), 1e-6);\n"
  "}\n"
  "float mm_bias(vec2 smoothCoord, vec2 p) {\n"
  "  return min(0.0, log2(mm_pixelSize(smoothCoord) / mm_pixelSize(p)));\n"
  "}\n"
  "vec4 mm_read(vec2 normCoord) {\n"
  "  vec2 p;\n"
  "  vec2 tc;\n"
  "  bool inside = mm_locate(normCoord, p, tc);\n"
  "#if MM_WRAP == 2\n"
  "  float bias = mm_bias(normCoord, p);\n"
  "  return inside ? mm_sample(tc, bias) : vec4(0.0);\n"
  "#else\n"
  "  return inside ? mm_sample(tc) : vec4(0.0);\n"
  "#endif\n"
  "}\n"
  "vec4 mm_readSeamless(vec2 normCoord, vec2 smoothCoord) {\n"
  "  vec2 p;\n"
  "  vec2 tc;\n"
  "  bool inside = mm_locate(normCoord, p, tc);\n"
  "  float bias = mm_bias(smoothCoord, p);\n"
  "  return inside ? mm_sample(tc, bias) : vec4(0.0);\n"
  "}\n"
  "#define IMG_NORM_PIXEL(image, normCoord) mm_read(normCoord)\n"
  "#define IMG_NORM_PIXEL_SEAMLESS(image, normCoord, smoothCoord) mm_readSeamless(normCoord, smoothCoord)\n"
  "#define IMG_PIXEL(image, pixelCoord) mm_read((pixelCoord) / RENDERSIZE)\n"
  "#define IMG_THIS_NORM_PIXEL(image) mm_read(isf_FragNormCoord)\n"
  "#define IMG_THIS_PIXEL(image) mm_read(isf_FragNormCoord)\n"
  "#define IMG_SIZE(image) RENDERSIZE\n";

// Mixes the image at a point with what the effect gave, as colours multiplied by their
// alpha, so that a transparent result leaves no dark fringe. At full mix the image is not
// read again.
const char* const MIX_FUNCTION =
  "void mm_applyMix(vec2 normCoord) {\n"
  "  if (mm_mix >= 1.0) return;\n"
  "  vec4 image = mm_read(normCoord);\n"
  "  vec4 mixed = mix(vec4(image.rgb * image.a, image.a),\n"
  "                   vec4(gl_FragColor.rgb * gl_FragColor.a, gl_FragColor.a), mm_mix);\n"
  "  gl_FragColor = mixed.a > 0.0 ? vec4(mixed.rgb / mixed.a, mixed.a) : vec4(0.0);\n"
  "}\n";

// mm_target is the part of the image read that the image drawn covers, in texture coordinates
// from the top left; mm_targetIsPart is true when it is mm_rect, the part.
const char* const SOURCE_VARYINGS =
  "varying vec2 mm_normCoord;\n"
  "uniform vec4 mm_target;\n"
  "uniform bool mm_targetIsPart;\n";
const char* const LAYER_VARYINGS = "varying vec3 vTexCoord;\n";

// Over an image that covers more than the part (the image of the effects of a layer around which
// an effect reads the source, see EffectStackImage::render()), the position is still that of
// the part. Outside the part, an effect without EXTENT "source" leaves the image as it is: it
// is read before the branch, so that the graphics card chooses its copy everywhere alike.
const char* const SOURCE_MAIN =
  "void main() {\n"
  "  if (mm_targetIsPart) {\n"
  "    isf_FragNormCoord = mm_normCoord;\n"
  "  } else {\n"
  "    vec2 tc = mm_target.xy + vec2(mm_normCoord.x, 1.0 - mm_normCoord.y) * mm_target.zw;\n"
  "    vec2 local = (tc - mm_rect.xy) / mm_rect.zw;\n"
  "    isf_FragNormCoord = vec2(local.x, 1.0 - local.y);\n"
  "#if !MM_EXTENT_SOURCE\n"
  "    if (mm_bottomUp) tc.y = 1.0 - tc.y;\n"
  "    vec4 around = mm_sample(tc);\n"
  "    if (mm_outside(isf_FragNormCoord)) {\n"
  "      gl_FragColor = vec4(around.rgb, around.a * mm_opacity);\n"
  "      return;\n"
  "    }\n"
  "#endif\n"
  "  }\n"
  "  vec2 mm_here = isf_FragNormCoord;\n"
  "  mm_effectMain();\n"
  "  mm_applyMix(mm_here);\n"
  "  gl_FragColor.a *= mm_opacity;\n"
  "}\n";

// The texture coordinate divided per pixel, as for the shapes, gives the perspective.
const char* const LAYER_MAIN =
  "void main() {\n"
  "  vec2 tc = vTexCoord.xy / vTexCoord.z;\n"
  "  vec2 local = (tc - mm_rect.xy) / mm_rect.zw;\n"
  "  isf_FragNormCoord = vec2(local.x, 1.0 - local.y);\n"
  "  vec2 mm_here = isf_FragNormCoord;\n"
  "  mm_effectMain();\n"
  "  mm_applyMix(mm_here);\n"
  "  gl_FragColor.a *= mm_opacity;\n"
  "}\n";

// The same, mixed with what is under the layer once the opacity is applied (see BlendMode.h).
const char* const LAYER_MAIN_BLENDED =
  "void main() {\n"
  "  vec2 tc = vTexCoord.xy / vTexCoord.z;\n"
  "  vec2 local = (tc - mm_rect.xy) / mm_rect.zw;\n"
  "  isf_FragNormCoord = vec2(local.x, 1.0 - local.y);\n"
  "  vec2 mm_here = isf_FragNormCoord;\n"
  "  mm_effectMain();\n"
  "  mm_applyMix(mm_here);\n"
  "  gl_FragColor.a *= mm_opacity;\n"
  "  gl_FragColor = mm_blend(gl_FragColor);\n"
  "}\n";

/// The OpenGL objects of the effects on sources in a group of shared contexts.
struct GroupResources
{
  /// Programs by key; null when the shader did not build.
  QHash<QString, QOpenGLShaderProgram*> programs;
  QOpenGLBuffer* fullTarget = nullptr;
};

/// Returns the resources of the current context's group, made on first use.
GroupResources* currentResources()
{
  static QHash<QOpenGLContextGroup*, GroupResources> resources;

  QOpenGLContext* context = QOpenGLContext::currentContext();
  if (!context)
    return nullptr;
  QOpenGLContextGroup* group = context->shareGroup();

  auto found = resources.find(group);
  if (found != resources.end())
    return &found.value();

  GroupResources& made = resources[group];
  made.fullTarget = new QOpenGLBuffer(QOpenGLBuffer::VertexBuffer);
  if (made.fullTarget->create())
  {
    made.fullTarget->bind();
    made.fullTarget->allocate(FULL_TARGET, int(sizeof(FULL_TARGET)));
    made.fullTarget->release();
  }
  QObject::connect(group, &QObject::destroyed, [group]() {
    // The OpenGL objects die with the group; just forget the wrappers.
    resources.remove(group);
  });
  return &made;
}

} // namespace

QString EffectRenderer::sourceVertexShader()
{
  return QString::fromLatin1(SOURCE_VERTEX_SHADER);
}

QString EffectRenderer::fragmentShader(const IsfShader& shader, Place place, bool yuv, bool blend)
{
  // The effect's main() becomes a function that the preamble's main() calls.
  static const QRegularExpression mainFunction(QStringLiteral("\\bmain(?=\\s*\\()"));
  QString code = shader.code();
  code.replace(mainFunction, QLatin1String(EFFECT_MAIN));

  QString text = QString::fromLatin1(COMMON_HEADER);
  text += QStringLiteral("#define MM_WRAP %1\n").arg(int(shader.textureWrap()));
  text += QStringLiteral("#define MM_EXTENT_SOURCE %1\n").arg(shader.extent() == IsfShader::SourceExtent ? 1 : 0);
  text += QLatin1String(place == OnSource ? SOURCE_VARYINGS : LAYER_VARYINGS);
  text += QLatin1String(yuv ? YUV_SAMPLER : RGBA_SAMPLER);
  text += QLatin1String(READ_FUNCTIONS);
  text += QLatin1String(MIX_FUNCTION);
  const bool blends = blend && place == OnLayer;
  if (blends)
    text += QLatin1String(blendShaderFunctions());
  text += IsfUniforms::declarations(shader);
  text += code;
  text += QLatin1Char('\n');
  text += QLatin1String(place == OnSource ? SOURCE_MAIN : (blends ? LAYER_MAIN_BLENDED : LAYER_MAIN));
  return text;
}

QString EffectRenderer::programKey(const IsfShader& shader, Place place, bool yuv, bool blend)
{
  // Two versions of a file, such as one edited while MapMap runs, are two programs.
  return QStringLiteral("%1#%2#%3#%4#wrap%5#extent%6%7").arg(shader.id(), shader.hash())
      .arg(place == OnSource ? QStringLiteral("source") : QStringLiteral("layer"))
      .arg(yuv ? QStringLiteral("yuv") : QStringLiteral("rgba"))
      .arg(int(shader.textureWrap()))
      .arg(int(shader.extent()))
      .arg(blend && place == OnLayer ? QStringLiteral("#blend") : QString());
}

QOpenGLShaderProgram* EffectRenderer::buildProgram(const QString& vertexShader, const QString& fragmentShader,
                                                   const QString& effectName)
{
  QOpenGLShaderProgram* program = new QOpenGLShaderProgram;
  program->bindAttributeLocation("position", POSITION_LOCATION);
  program->bindAttributeLocation("texCoord", TEX_COORD_LOCATION);
  if (!program->addShaderFromSourceCode(QOpenGLShader::Vertex, vertexShader) ||
      !program->addShaderFromSourceCode(QOpenGLShader::Fragment, fragmentShader) ||
      !program->link())
  {
    qWarning().noquote() << QStringLiteral("The effect %1 cannot be drawn: its shader does not build: %2")
                            .arg(effectName, program->log());
    delete program;
    return nullptr;
  }
  return program;
}

void EffectRenderer::setUniforms(QOpenGLShaderProgram* program, const Effect& effect, const YuvTexture* yuv,
                                 bool bottomUp, const QRectF& part, const QSizeF& renderSize, float opacity)
{
  if (yuv)
  {
    program->setUniformValue("mm_texY", Y_UNIT);
    program->setUniformValue("mm_texU", U_UNIT);
    program->setUniformValue("mm_texV", V_UNIT);
    program->setUniformValue("mm_chromaLayout", yuv->chromaLayout());
    program->setUniformValue("mm_colorMatrix", yuv->conversionMatrix());
  }
  else
    program->setUniformValue("mm_tex", RGBA_UNIT);
  program->setUniformValue("mm_bottomUp", GLint(bottomUp));
  program->setUniformValue("mm_rect", GLfloat(part.x()), GLfloat(part.y()), GLfloat(part.width()), GLfloat(part.height()));
  program->setUniformValue("RENDERSIZE", renderSize);
  program->setUniformValue("mm_opacity", GLfloat(opacity));
  program->setUniformValue("mm_mix", GLfloat(effect.mix()));
  if (effect.shader())
    IsfUniforms::set(program, *effect.shader(), effect.settings());
}

QRectF EffectRenderer::layerPart(const QRectF& inputBounds, const QRectF& textureRect)
{
  if (textureRect.width() <= 0 || textureRect.height() <= 0)
    return QRectF(0, 0, 1, 1);
  return QRectF((inputBounds.x() - textureRect.x()) / textureRect.width(),
                (inputBounds.y() - textureRect.y()) / textureRect.height(),
                qMax(MIN_PART_SIDE, inputBounds.width() / textureRect.width()),
                qMax(MIN_PART_SIDE, inputBounds.height() / textureRect.height()));
}

QVector<TexturedVertex> EffectRenderer::verticesInPart(const QVector<TexturedVertex>& vertices, const QRectF& part)
{
  QVector<TexturedVertex> moved = vertices;
  for (TexturedVertex& vertex : moved)
  {
    // Homogeneous coordinates: the offset is multiplied by q, so that the division by q per
    // pixel gives the same perspective.
    vertex.s = float((vertex.s - part.x() * vertex.q) / part.width());
    vertex.t = float((vertex.t - part.y() * vertex.q) / part.height());
  }
  return moved;
}

bool EffectRenderer::drawLayerTriangles(Layer& layer, Texture& source, const QVector<TexturedVertex>& vertices,
                                        const QMatrix4x4& matrix, float opacity)
{
  LayerEffectDrawing effect;
  QList<Effect*> effects;
  if (MShape::ptr inputShape = layer.getInputShape())
  {
    effects = layer.activeEffects();
    const QRectF bounds = inputShape->getBoundingRect();
    effect.part = layerPart(bounds, source.getRect());
    effect.size = bounds.size();
  }
  const BlendMode blend = layer.getBlendMode();

  if (effects.size() > 1)
  {
    bool wholeSource = false;
    for (const Effect* each : std::as_const(effects))
      wholeSource = wholeSource || each->readsAroundThePart();
    if (layer.updateEffectImage(source, effects.mid(0, effects.size() - 1), effect.part, effect.size, wholeSource))
    {
      layer.bindEffectImage();
      effect.effect = effects.last();
      if (wholeSource)
      {
        // An image drawn by OpenGL, of the whole source: the part keeps its place in it.
        const bool drawn = ShapeRenderer::drawTriangles(vertices, matrix, opacity, nullptr, true, &effect, blend);
        source.bindShown();
        return drawn;
      }
      const QRectF part = effect.part;
      effect.part = QRectF(0, 0, 1, 1);
      // An image drawn by OpenGL, of the part only.
      const bool drawn = ShapeRenderer::drawTriangles(verticesInPart(vertices, part), matrix, opacity,
                                                      nullptr, true, &effect, blend);
      source.bindShown();
      return drawn;
    }
    // None of the others can be drawn: the last one alone, on the image of the source.
    source.bindShown();
  }
  effect.effect = effects.isEmpty() ? nullptr : effects.last();
  return ShapeRenderer::drawTriangles(vertices, matrix, opacity, source.shownYuv(), source.shownIsBottomUp(),
                                      effect.effect ? &effect : nullptr, blend);
}

bool EffectRenderer::readsSeamless(const IsfShader& shader)
{
  return shader.code().contains(QLatin1String(SEAMLESS_READ)) || shader.textureWrap() == IsfShader::Repeat;
}

EffectRenderer::SeamlessReading::SeamlessReading(const Effect* effect, const YuvTexture* yuv)
  : _anisotropy(0)
{
  QOpenGLContext* context = QOpenGLContext::currentContext();
  if (yuv || !effect || !effect->shader() || !context || !readsSeamless(*effect->shader()))
    return;
  if (!context->hasExtension(QByteArrayLiteral("GL_EXT_texture_filter_anisotropic")) &&
      !context->hasExtension(QByteArrayLiteral("GL_ARB_texture_filter_anisotropic")))
    return;
  QOpenGLFunctions* gl = context->functions();
  gl->glActiveTexture(GL_TEXTURE0 + RGBA_UNIT);
  GLfloat anisotropy = NO_ANISOTROPY;
  gl->glGetTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, &anisotropy);
  if (anisotropy <= NO_ANISOTROPY)
    return;
  _anisotropy = anisotropy;
  gl->glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, NO_ANISOTROPY);
}

EffectRenderer::SeamlessReading::~SeamlessReading()
{
  QOpenGLContext* context = QOpenGLContext::currentContext();
  if (_anisotropy <= 0 || !context)
    return;
  QOpenGLFunctions* gl = context->functions();
  gl->glActiveTexture(GL_TEXTURE0 + RGBA_UNIT);
  gl->glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, _anisotropy);
}

namespace {

/// Returns the program of an effect on a source, built on first use; null when its shader
/// does not build.
QOpenGLShaderProgram* sourceProgram(GroupResources* resources, const Effect& effect, bool yuv)
{
  const IsfShader* shader = effect.shader();
  if (!shader)
    return nullptr;
  const QString key = EffectRenderer::programKey(*shader, EffectRenderer::OnSource, yuv);
  auto found = resources->programs.constFind(key);
  if (found != resources->programs.constEnd())
    return found.value();
  QOpenGLShaderProgram* program =
      EffectRenderer::buildProgram(EffectRenderer::sourceVertexShader(),
                                   EffectRenderer::fragmentShader(*shader, EffectRenderer::OnSource, yuv),
                                   effect.effectName());
  resources->programs.insert(key, program);
  return program;
}

/// Draws one effect over the whole target, reading a part of the image bound to its units. The
/// target covers the rectangle target of that image, in texture coordinates: the part, or more.
void drawPass(GroupResources* resources, QOpenGLShaderProgram* program, const Effect& effect,
              const YuvTexture* yuv, bool bottomUp, const QRectF& part, const QRectF& target,
              const QSizeF& renderSize)
{
  const EffectRenderer::SeamlessReading seamless(&effect, yuv);
  program->bind();
  EffectRenderer::setUniforms(program, effect, yuv, bottomUp, part, renderSize, 1.0f);
  program->setUniformValue("mm_target", GLfloat(target.x()), GLfloat(target.y()), GLfloat(target.width()),
                           GLfloat(target.height()));
  program->setUniformValue("mm_targetIsPart", GLint(target == part));
  resources->fullTarget->bind();
  program->enableAttributeArray(EffectRenderer::POSITION_LOCATION);
  program->setAttributeBuffer(EffectRenderer::POSITION_LOCATION, GL_FLOAT, 0, POSITION_SIZE);
  QOpenGLContext::currentContext()->functions()->glDrawArrays(GL_TRIANGLES, 0, N_FULL_TARGET_VERTICES);
  program->disableAttributeArray(EffectRenderer::POSITION_LOCATION);
  resources->fullTarget->release();
  program->release();
}

} // namespace

EffectInput EffectInput::of(Texture& source)
{
  EffectInput input;
  input.bind = [&source]() { source.bind(); };
  input.release = [&source]() { source.release(); };
  input.yuv = [&source]() { return source.boundYuv(); };
  input.bottomUp = source.isBottomUp();
  return input;
}

EffectInput EffectInput::shown(Texture& source, const QRectF& part)
{
  EffectInput input;
  input.bind = [&source]() { source.bindShown(); };
  input.release = [&source]() { source.releaseShown(); };
  input.yuv = [&source]() { return source.shownYuv(); };
  input.bottomUp = source.shownIsBottomUp();
  input.part = part;
  return input;
}

EffectStackImage::EffectStackImage()
  : _renderCount(0),
    _passCount(0)
{
}

bool EffectStackImage::render(const EffectInput& input, const QList<Effect*>& effects, const QSize& size,
                              const QSizeF& renderSize, bool wholeImage)
{
  GroupResources* resources = currentResources();
  if (effects.isEmpty() || !resources || !resources->fullTarget->isCreated() || size.isEmpty())
    return false;

  // Uploads a new frame if there is one: the first pass reads the planes of a video, the
  // others an image drawn by OpenGL.
  input.bind();
  const bool inputIsYuv = input.yuv() != nullptr;
  input.release();

  // The effects whose shader builds, each with the program of its pass.
  QList<QPair<const Effect*, QOpenGLShaderProgram*>> passes;
  for (const Effect* effect : effects)
    if (QOpenGLShaderProgram* program = sourceProgram(resources, *effect, passes.isEmpty() && inputIsYuv))
      passes.append(qMakePair(effect, program));
  if (passes.isEmpty())
    return false;

  // What the image covers: the part, or the whole image of the input; the part keeps its place.
  const QRectF whole(0, 0, 1, 1);
  const QRectF covered = wholeImage ? whole : input.part;
  // Where the part is in the image of a pass, which the next one reads.
  const QRectF partInImage = wholeImage ? input.part : whole;
  for (int i = 0; i < passes.size(); i++)
  {
    const Effect& effect = *passes.at(i).first;
    QOpenGLShaderProgram* program = passes.at(i).second;
    // Each pass reads the front texture of the working image and draws into the other one,
    // or, for the last pass, into the image read afterwards.
    IntermediateImage& target = (i == passes.size() - 1) ? _image : _work;
    const bool rendered = target.render(size, [&]() {
      if (i == 0)
      {
        input.bind();
        drawPass(resources, program, effect, input.yuv(), input.bottomUp, input.part, covered, renderSize);
        input.release();
      }
      else
      {
        _work.bind();
        // An image drawn by OpenGL, which covers the target: its first row is the bottom.
        drawPass(resources, program, effect, nullptr, true, partInImage, whole, renderSize);
      }
    });
    if (!rendered)
      return false;
    _passCount++;
  }
  _renderCount++;
  return true;
}

} // namespace mmp
