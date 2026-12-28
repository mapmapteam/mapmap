/*
 * TestEffects.cpp
 *
 * Unit tests for the effects put on sources and layers (src/core/Effect, EffectTypes,
 * EffectRenderer, and their use by Element, Texture and ShapeRenderer).
 *
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "TestEffects.h"

#include "Effect.h"
#include "EffectRenderer.h"
#include "EffectTypes.h"
#include "FrameCounter.h"
#include "Generators.h"
#include "IsfGenerator.h"
#include "Layer.h"
#include "Link.h"
#include "MappingManager.h"
#include "Mesh.h"
#include "MidiMessage.h"
#include "ShaderLibrary.h"
#include "ShapeGeometry.h"
#include "ShapeRenderer.h"
#include "SourceTypes.h"

#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QOpenGLFunctions>
#include <QOpenGLShaderProgram>
#include <QTemporaryDir>
#include <QtMath>

#include <cstring>

using namespace mmp;

namespace {

/// Side of the images drawn into, and of the generators, in pixels.
const int SIZE = 64;

/// Largest difference allowed on a colour channel, out of 255.
const int TOLERANCE = 6;

/// Value of a full colour channel.
const int FULL = 255;

/// The shipped effects.
const char* const COLOR_ADJUSTMENT = "mapmap.shaders:color-adjustment.fs";
const char* const INVERT = "mapmap.shaders:invert.fs";
const char* const COLORIZE = "mapmap.shaders:colorize.fs";
const char* const THRESHOLD = "mapmap.shaders:threshold.fs";
const char* const POSTERIZE = "mapmap.shaders:posterize.fs";
const char* const LUMA_KEY = "mapmap.shaders:luma-key.fs";
const char* const KALEIDOSCOPE = "mapmap.shaders:kaleidoscope.fs";
const char* const MIRROR = "mapmap.shaders:mirror.fs";
const char* const TRANSFORM = "mapmap.shaders:transform.fs";
const char* const PIXELATE = "mapmap.shaders:pixelate.fs";
const char* const RGB_SHIFT = "mapmap.shaders:rgb-shift.fs";
const char* const EDGES = "mapmap.shaders:edges.fs";

/// Grey of pure red with no saturation: its weight in the brightness seen by the eye (BT.709).
const int RED_LUMA = 54;

/// Identifier of the effects written by the tests.
const char* const TEST_ID = "test.effects:effect.fs";

/// An effect that writes its position as red and green.
const char* const POSITION_BODY = "void main() { gl_FragColor = vec4(isf_FragNormCoord, 0.0, 1.0); }\n";

/// An effect that shows its image as it is.
const char* const IDENTITY_BODY = "void main() { gl_FragColor = IMG_THIS_PIXEL(inputImage); }\n";

/// An effect that inverts the colours of its image.
const char* const INVERT_BODY =
  "void main() { vec4 c = IMG_THIS_PIXEL(inputImage); gl_FragColor = vec4(1.0 - c.rgb, c.a); }\n";

/// Moves the colours one channel along: red becomes blue, green red, blue green.
const char* const ROTATE_BODY = "void main() { gl_FragColor = IMG_THIS_PIXEL(inputImage).gbra; }\n";

/// Keeps only the red of the image.
const char* const KEEP_RED_BODY =
  "void main() { vec4 c = IMG_THIS_PIXEL(inputImage); gl_FragColor = vec4(c.r, 0.0, 0.0, c.a); }\n";

/// Reads the image mirrored from left to right.
const char* const FLIP_X_BODY =
  "void main() { gl_FragColor = IMG_NORM_PIXEL(inputImage, vec2(1.0 - isf_FragNormCoord.x, isf_FragNormCoord.y)); }\n";

/// Reads the image one whole width to the left, outside what it is given.
const char* const LEFT_BODY =
  "void main() { gl_FragColor = IMG_NORM_PIXEL(inputImage, isf_FragNormCoord - vec2(1.0, 0.0)); }\n";

/// Reads the image half a width to the left.
const char* const HALF_LEFT_BODY =
  "void main() { gl_FragColor = IMG_NORM_PIXEL(inputImage, isf_FragNormCoord - vec2(0.5, 0.0)); }\n";

/// A vertex shader as that of the shapes (see ShapeRenderer), for the programs of effects on
/// layers.
const char* const LAYER_VERTEX_SHADER =
  "#version 120\n"
  "attribute vec2 position;\n"
  "attribute vec3 texCoord;\n"
  "uniform mat4 matrix;\n"
  "varying vec3 vTexCoord;\n"
  "void main() {\n"
  "  gl_Position = matrix * vec4(position, 0.0, 1.0);\n"
  "  vTexCoord = texCoord;\n"
  "}\n";

/// The values of GL_TEXTURE_WRAP, in the order of IsfShader::TextureWrap.
const char* const WRAP_NAMES[] = { "CLAMP_TO_BORDER", "CLAMP_TO_EDGE", "REPEAT", "MIRRORED_REPEAT" };

/// Half of a colour of eight bits, as a mix of 0.5 gives it.
const int HALF = 127;

/// The colours of the 2 × 2 texture, from the top left, row by row.
const QColor TEXELS[] = { QColor(255, 0, 0), QColor(0, 255, 0), QColor(0, 0, 255), QColor(255, 255, 255) };

/// Returns the shader of an effect with an inputImage, the extra inputs given as JSON objects.
IsfEffect::ShaderPtr effectShader(const QByteArray& body, const QByteArray& extraInputs = QByteArray())
{
  const QByteArray text = "/*{ \"INPUTS\": [ { \"NAME\": \"inputImage\", \"TYPE\": \"image\" }" + extraInputs +
                          " ] }*/\n" + body;
  return IsfEffect::ShaderPtr(new IsfShader(IsfShader::fromText(text, TEST_ID, "effect.fs")));
}

/// Returns the shader of an effect whose image input has more keys, given as JSON members
/// that each start with a comma.
IsfEffect::ShaderPtr imageKeysShader(const QByteArray& body, const QByteArray& imageKeys)
{
  const QByteArray text = "/*{ \"INPUTS\": [ { \"NAME\": \"inputImage\", \"TYPE\": \"image\"" + imageKeys +
                          " } ] }*/\n" + body;
  return IsfEffect::ShaderPtr(new IsfShader(IsfShader::fromText(text, TEST_ID, "effect.fs")));
}

/// Returns where a position from 0 to 1 of an image is read, as GL_TEXTURE_WRAP says, or -1
/// where it reads transparent. Half a pixel is left aside: within the tolerance of the tests.
double wrappedPosition(double position, IsfShader::TextureWrap wrap)
{
  switch (wrap)
  {
  case IsfShader::ClampToBorder:
    return (position < 0 || position > 1) ? -1 : position;
  case IsfShader::ClampToEdge:
    return qBound(0.0, position, 1.0);
  case IsfShader::Repeat:
    return position - std::floor(position);
  case IsfShader::MirroredRepeat:
  {
    const double inTwo = position - 2 * std::floor(position / 2);
    return 1 - qAbs(inTwo - 1);
  }
  }
  return -1;
}

/// An effect with two settings, a number and a point.
IsfEffect::ShaderPtr settingsShader()
{
  return effectShader(IDENTITY_BODY,
                      R"(, { "NAME": "amount", "TYPE": "float", "MIN": 0.0, "MAX": 1.0, "DEFAULT": 0.25 },
                         { "NAME": "spot", "TYPE": "point2D", "DEFAULT": [0.5, 0.5] })");
}

/// Returns the paths of the settings below a group, in declaration order.
QStringList leafPaths(SettingNode* node)
{
  QStringList paths;
  if (node->kind() == SettingNode::SettingKind)
    return { node->path() };
  if (node->kind() == SettingNode::GroupKind)
    for (SettingNode* child : static_cast<SettingGroup*>(node)->children())
      paths << leafPaths(child);
  return paths;
}

/// Returns a mesh of four corners covering a square of side SIZE.
MShape::ptr makeQuad()
{
  return MShape::ptr(new Mesh(QPointF(0, 0), QPointF(SIZE, 0), QPointF(SIZE, SIZE), QPointF(0, SIZE)));
}

/// An OpenGL context made current on an offscreen surface for the life of the object.
struct OffscreenContext
{
  QOffscreenSurface surface;
  QOpenGLContext context;
  bool ok = false;

  OffscreenContext()
  {
    surface.create();
    ok = context.create() && context.makeCurrent(&surface) && !context.isOpenGLES();
  }
  ~OffscreenContext() { context.doneCurrent(); }
};

/// Uploads the 2 × 2 texture of TEXELS to texture unit 0 and returns its id.
GLuint makeTexture()
{
  QImage image(2, 2, QImage::Format_RGBA8888);
  for (int i = 0; i < 4; i++)
    image.setPixelColor(i % 2, i / 2, TEXELS[i]);

  GLuint id = 0;
  glGenTextures(1, &id);
  glBindTexture(GL_TEXTURE_2D, id);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, image.width(), image.height(), 0, GL_RGBA, GL_UNSIGNED_BYTE,
               image.constBits());
  return id;
}

/// Returns the two triangles over the whole image drawn into that read the bottom right
/// quarter of the texture, each texture coordinate multiplied by q.
QVector<TexturedVertex> quarterVertices(float q = 1.0f)
{
  QVector<TexturedVertex> vertices = ShapeGeometry::rectangle(QRectF(0, 0, SIZE, SIZE));
  for (TexturedVertex& v : vertices)
  {
    v.s = (0.5f + 0.5f * v.s) * q;
    v.t = (0.5f + 0.5f * v.t) * q;
    v.q = q;
  }
  return vertices;
}

/// Draws vertices with the 2 × 2 texture, or with the image that source shows when it is
/// given, over an opaque colour, black unless given, in a blend mode, and returns the image,
/// top row first.
QImage draw(const QVector<TexturedVertex>& vertices, const LayerEffectDrawing* effect, float opacity = 1.0f,
            Texture* source = nullptr, BlendMode blend = BlendMode::Normal, const QColor& under = Qt::black)
{
  QOpenGLFramebufferObject fbo(SIZE, SIZE);
  fbo.bind();
  glViewport(0, 0, SIZE, SIZE);
  glClearColor(under.redF(), under.greenF(), under.blueF(), 1);
  glClear(GL_COLOR_BUFFER_BIT);

  // Bound once the framebuffer is made: making it binds its own texture.
  const GLuint texture = source ? 0 : makeTexture();
  if (source)
    source->bindShown();
  const QMatrix4x4 matrix = ShapeRenderer::viewMatrix(QTransform(), QSize(SIZE, SIZE));
  const bool drawn = ShapeRenderer::drawTriangles(vertices, matrix, opacity, source ? source->shownYuv() : nullptr,
                                                  source ? source->shownIsBottomUp() : false, effect, blend);
  if (texture)
    glDeleteTextures(1, &texture);
  if (source)
    source->releaseShown();
  glDisable(GL_BLEND);

  QImage image = drawn ? fbo.toImage().convertToFormat(QImage::Format_ARGB32) : QImage();
  fbo.release();
  return image;
}

/// Draws the triangles of a layer of a source as an output view does, with the effects and the
/// blend mode of the layer (see EffectRenderer::drawLayerTriangles()), over an opaque colour,
/// and returns the image, top row first.
QImage drawLayer(Layer& layer, Texture& source, const QVector<TexturedVertex>& vertices, float opacity = 1.0f,
                 const QColor& under = Qt::black)
{
  QOpenGLFramebufferObject fbo(SIZE, SIZE);
  fbo.bind();
  glViewport(0, 0, SIZE, SIZE);
  glClearColor(under.redF(), under.greenF(), under.blueF(), 1);
  glClear(GL_COLOR_BUFFER_BIT);
  source.updateShown();
  source.bindShown();
  const QMatrix4x4 matrix = ShapeRenderer::viewMatrix(QTransform(), QSize(SIZE, SIZE));
  const bool drawn = EffectRenderer::drawLayerTriangles(layer, source, vertices, matrix, opacity);
  source.releaseShown();
  glDisable(GL_BLEND);
  QImage image = drawn ? fbo.toImage().convertToFormat(QImage::Format_ARGB32) : QImage();
  fbo.release();
  return image;
}

/// Returns a mesh of four corners around a rectangle.
MShape::ptr makeQuad(const QRectF& rect)
{
  return MShape::ptr(new Mesh(rect.topLeft(), rect.topRight(), rect.bottomRight(), rect.bottomLeft()));
}

/// Returns the image the shapes of a texture show (Texture::bindShown()), top row first.
QImage shownImage(Texture& texture)
{
  texture.bindShown();
  GLint width = 0;
  GLint height = 0;
  glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &width);
  glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &height);
  QImage raw(width, height, QImage::Format_RGBA8888);
  glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, raw.bits());
  texture.releaseShown();
  if (!texture.shownIsBottomUp())
    return raw;
  QImage image(raw.size(), raw.format());
  for (int y = 0; y < height; y++)
    memcpy(image.scanLine(y), raw.constScanLine(height - 1 - y), size_t(image.bytesPerLine()));
  return image;
}

bool closeColors(const QColor& a, const QColor& b)
{
  return qAbs(a.red() - b.red()) <= TOLERANCE && qAbs(a.green() - b.green()) <= TOLERANCE &&
         qAbs(a.blue() - b.blue()) <= TOLERANCE;
}

QString colorText(const QColor& c)
{
  return QString("(%1, %2, %3, %4)").arg(c.red()).arg(c.green()).arg(c.blue()).arg(c.alpha());
}

/// Checks the colour of a pixel of an image, alpha left aside.
#define CHECK_PIXEL(image, x, y, expected) \
  QVERIFY2(closeColors((image).pixelColor((x), (y)), (expected)), \
           qPrintable(QString("pixel (%1, %2) is %3, expected %4").arg(x).arg(y) \
                      .arg(colorText((image).pixelColor((x), (y))), colorText(expected))))

/// Checks a colour, alpha left aside.
#define CHECK_COLOR(actual, expected) \
  QVERIFY2(closeColors((actual), (expected)), \
           qPrintable(QString("colour is %1, expected %2").arg(colorText(actual), colorText(expected))))

/// The colour at the centre of a source with a shipped effect: drawn on the source, then on a
/// layer of the source.
struct EffectColors
{
  QColor onSource;
  QColor onLayer;
};

/// Returns the shipped effect of that type with those settings; null, with a warning, for an
/// unknown type or setting.
Effect::ptr shippedEffect(const char* type, const QVariantMap& settings)
{
  Effect::ptr effect(EffectTypeRegistry::instance().create(type, NULL_UID));
  if (!effect)
  {
    qWarning("No effect of type %s", type);
    return Effect::ptr();
  }
  for (auto it = settings.constBegin(); it != settings.constEnd(); ++it)
  {
    Setting* setting = effect->settings()->find(it.key());
    if (!setting || !setting->setValue(it.value()))
    {
      qWarning("Cannot set %s of %s", qPrintable(it.key()), type);
      return Effect::ptr();
    }
  }
  return effect;
}

/// Draws the shipped effect of that type, with those settings and that mix, on a source of that
/// colour, then on a layer of that source, and returns the colours at the centre. An unknown
/// type or setting gives invalid colours, with a warning.
EffectColors shippedEffectColors(const char* type, const QColor& color, const QVariantMap& settings,
                                 double mix = 1.0)
{
  EffectColors colors;
  Effect::ptr effect = shippedEffect(type, settings);
  if (!effect)
    return colors;
  effect->setMix(mix);

  ColorGenerator source{color};
  source.setResolution(SIZE);
  source.insertEffect(0, effect);
  FrameCounter::advance();
  source.updateShown();
  colors.onSource = shownImage(source).pixelColor(SIZE / 2, SIZE / 2);

  // The same effect on a layer of the source, which then has none.
  source.takeEffect(effect->getId());
  FrameCounter::advance();
  source.updateShown();
  LayerEffectDrawing drawing;
  drawing.effect = effect.data();
  drawing.part = QRectF(0, 0, 1, 1);
  drawing.size = QSizeF(SIZE, SIZE);
  const QImage image = draw(ShapeGeometry::rectangle(QRectF(0, 0, SIZE, SIZE)), &drawing, 1.0f, &source);
  if (!image.isNull())
    colors.onLayer = image.pixelColor(SIZE / 2, SIZE / 2);
  return colors;
}

/// Checks that a shipped effect gives the colour expected, on a source and on a layer.
#define CHECK_SHIPPED_EFFECT(type, color, settings, expected) \
  do { \
    const EffectColors colors = shippedEffectColors((type), (color), (settings)); \
    CHECK_COLOR(colors.onSource, (expected)); \
    CHECK_COLOR(colors.onLayer, (expected)); \
  } while (false)

/// Adds a row per shipped effect: its type, its name and its settings after enabled and mix.
void addShippedEffectRows()
{
  QTest::addColumn<QString>("type");
  QTest::addColumn<QString>("name");
  QTest::addColumn<QStringList>("settings");
  QTest::newRow("color adjustment")
      << QString(COLOR_ADJUSTMENT) << QString("Color Adjustment")
      << QStringList({ "brightness", "contrast", "saturation", "hue", "black_point", "white_point", "gamma",
                       "output_black", "output_white", "red", "green", "blue" });
  QTest::newRow("invert") << QString(INVERT) << QString("Invert")
                          << QStringList({ "keep_colors", "threshold", "red", "green", "blue" });
  QTest::newRow("colorize") << QString(COLORIZE) << QString("Colorize")
                            << QStringList({ "dark_color", "light_color", "tone_from" });
  QTest::newRow("threshold")
      << QString(THRESHOLD) << QString("Threshold")
      << QStringList({ "threshold", "softness", "channel", "dark_color", "light_color", "transparent" });
  QTest::newRow("posterize") << QString(POSTERIZE) << QString("Posterize")
                             << QStringList({ "levels", "softness", "dithering", "brightness_only" });
  QTest::newRow("luma key") << QString(LUMA_KEY) << QString("Luma Key")
                            << QStringList({ "low_threshold", "high_threshold", "invert", "channel" });
  QTest::newRow("kaleidoscope")
      << QString(KALEIDOSCOPE) << QString("Kaleidoscope")
      << QStringList({ "segments", "center", "sample_rotation", "rotation", "zoom" });
  QTest::newRow("mirror") << QString(MIRROR) << QString("Mirror")
                          << QStringList({ "horizontal", "from_right", "vertical", "from_bottom", "center", "angle" });
  QTest::newRow("transform")
      << QString(TRANSFORM) << QString("Transform")
      << QStringList({ "position", "scale", "rotation", "columns", "rows", "mirror_tiles", "row_offset", "skew",
                       "pivot", "stretch_x", "stretch_y", "outside" });
  QTest::newRow("pixelate") << QString(PIXELATE) << QString("Pixelate")
                            << QStringList({ "columns", "block_shape", "block_aspect", "gap", "gap_color" });
  QTest::newRow("rgb shift") << QString(RGB_SHIFT) << QString("RGB Shift")
                             << QStringList({ "distance", "angle", "radial", "red", "green", "blue" });
  QTest::newRow("edges") << QString(EDGES) << QString("Edges")
                         << QStringList({ "strength", "thickness", "threshold", "line_from", "line_color", "background" });
}

/// The effect of a layer showing the bottom right quarter of the 2 × 2 texture.
LayerEffectDrawing quarterEffect(const Effect* effect)
{
  LayerEffectDrawing drawing;
  drawing.effect = effect;
  drawing.part = QRectF(0.5, 0.5, 0.5, 0.5);
  drawing.size = QSizeF(1, 1);
  return drawing;
}

/// A generator whose colour gives its position: red from its left edge (0) to its right edge
/// (1), green from its top edge (0) to its bottom edge (1). Under a geometry effect, the colour
/// of a pixel says where the effect read the image.
const char* const POSITION_GENERATOR =
  "/*{ \"INPUTS\": [] }*/\n"
  "void main() { gl_FragColor = vec4(isf_FragNormCoord.x, 1.0 - isf_FragNormCoord.y, 0.0, 1.0); }\n";

/// POSITION_GENERATOR with its blue from its right edge (0) to its left edge (1), so that each
/// of the three channels says where it was read.
const char* const POSITION_IN_EACH_CHANNEL_GENERATOR =
  "/*{ \"INPUTS\": [] }*/\n"
  "void main() { gl_FragColor = vec4(isf_FragNormCoord.x, 1.0 - isf_FragNormCoord.y, 1.0 - isf_FragNormCoord.x, 1.0); }\n";

/// Largest difference allowed on a position read from the colours of POSITION_GENERATOR: a few
/// steps of a colour of eight bits.
const double POSITION_TOLERANCE = 0.03;

/// The images of an effect over POSITION_GENERATOR, top row first: drawn on the source, then
/// on a layer of the source. A null image when the effect cannot be made or drawn.
struct EffectImages
{
  QImage onSource;
  QImage onLayer;
};

/// Returns the two triangles over the whole image drawn into that read a part of the texture,
/// given from (0, 0) at its top left to (1, 1) at its bottom right.
QVector<TexturedVertex> partVertices(const QRectF& part)
{
  QVector<TexturedVertex> vertices = ShapeGeometry::rectangle(QRectF(0, 0, SIZE, SIZE));
  for (TexturedVertex& v : vertices)
  {
    v.s = float(part.x() + part.width() * v.s);
    v.t = float(part.y() + part.height() * v.t);
  }
  return vertices;
}

/// Draws an effect on POSITION_GENERATOR, then on a layer of it that shows that part,
/// stretched over the whole image drawn into. The generator, whose image has smaller copies
/// (see IntermediateImage), is read as the graphics card reads a shrunk image. Another generator
/// can be given.
EffectImages positionImages(const Effect::ptr& effect, const QRectF& part = QRectF(0, 0, 1, 1),
                            const char* generator = POSITION_GENERATOR)
{
  EffectImages images;
  if (!effect)
    return images;

  IsfGenerator source(IsfGenerator::ShaderPtr(
      new IsfShader(IsfShader::fromText(generator, "test.effects:position.fs", "position.fs"))));
  source.setResolution(SIZE);
  source.insertEffect(0, effect);
  FrameCounter::advance();
  source.updateShown();
  images.onSource = shownImage(source).convertToFormat(QImage::Format_ARGB32);

  // The same effect on a layer of the source, which then has none.
  source.takeEffect(effect->getId());
  FrameCounter::advance();
  source.updateShown();
  LayerEffectDrawing drawing;
  drawing.effect = effect.data();
  drawing.part = part;
  drawing.size = QSizeF(part.width() * SIZE, part.height() * SIZE);
  images.onLayer = draw(partVertices(part), &drawing, 1.0f, &source);
  return images;
}

/// Draws the shipped effect of that type, with those settings, as positionImages() above.
EffectImages positionImages(const char* type, const QVariantMap& settings,
                            const QRectF& part = QRectF(0, 0, 1, 1))
{
  return positionImages(shippedEffect(type, settings), part);
}

/// Checks that no pixel of an image is transparent, as where the smallest copy of an image
/// is read at a seam.
#define CHECK_OPAQUE(image) \
  do { \
    for (int row = 0; row < (image).height(); row++) \
      for (int column = 0; column < (image).width(); column++) \
        QVERIFY2((image).pixelColor(column, row).alpha() >= FULL - TOLERANCE, \
                 qPrintable(QString("pixel (%1, %2) is %3").arg(column).arg(row) \
                            .arg(colorText((image).pixelColor(column, row))))); \
  } while (false)

/// Returns the position of POSITION_GENERATOR that a pixel shows, from its colour.
QPointF readPoint(const QImage& image, int x, int y)
{
  const QColor color = image.pixelColor(x, y);
  return QPointF(color.redF(), color.greenF());
}

/// Checks the position of POSITION_GENERATOR that a pixel of an image shows.
#define CHECK_POINT(image, column, row, expected) \
  do { \
    const QPointF read = readPoint((image), (column), (row)); \
    const QPointF wanted = (expected); \
    QVERIFY2(qAbs(read.x() - wanted.x()) <= POSITION_TOLERANCE && \
                 qAbs(read.y() - wanted.y()) <= POSITION_TOLERANCE, \
             qPrintable(QString("pixel (%1, %2) shows (%3, %4), expected (%5, %6)") \
                        .arg(column).arg(row).arg(read.x()).arg(read.y()).arg(wanted.x()).arg(wanted.y()))); \
  } while (false)

/// Checks that two pixels of an image have the same colour, alpha left aside.
#define CHECK_SAME_PIXELS(image, x1, y1, x2, y2) \
  QVERIFY2(closeColors((image).pixelColor((x1), (y1)), (image).pixelColor((x2), (y2))), \
           qPrintable(QString("pixel (%1, %2) is %3, pixel (%4, %5) is %6").arg(x1).arg(y1) \
                      .arg(colorText((image).pixelColor((x1), (y1)))).arg(x2).arg(y2) \
                      .arg(colorText((image).pixelColor((x2), (y2))))))

} // namespace

void TestEffects::initTestCase()
{
  // The shipped shaders, from the sources (see MAPMAP_SHADERS_SOURCE_DIR in tests.pro).
  QVERIFY(ShaderLibrary::loadShipped() >= 2);
}

void TestEffects::effectDeclaresItsInputs()
{
  const IsfEffect::ShaderPtr shader = settingsShader();
  QVERIFY2(shader->isValid(), qPrintable(shader->error()));
  IsfEffect effect(shader);
  QCOMPARE(effect.typeName(), QString(TEST_ID));
  QCOMPARE(effect.effectName(), QString("Effect"));
  QCOMPARE(leafPaths(effect.settings()), QStringList({ "enabled", "mix", "amount", "spot" }));
  QVERIFY(effect.isEnabled());
  QVERIFY(effect.canDrawOnSource());
  QVERIFY(effect.canDrawOnLayer());
  QCOMPARE(effect.settings()->find("amount")->value().toDouble(), 0.25);
}

void TestEffects::effectFoldsTheGroupsOfItsFile()
{
  const QByteArray text = R"(/*{
    "INPUTS": [
      { "NAME": "inputImage", "TYPE": "image" },
      { "NAME": "gain", "TYPE": "float", "LABEL": "Channels/Gain" },
      { "NAME": "gamma", "TYPE": "float", "LABEL": "Levels/Gamma" }
    ],
    "GROUPS": [ { "LABEL": "Levels", "COLLAPSED": true } ]
  }*/
)" + QByteArray(IDENTITY_BODY);
  const IsfEffect::ShaderPtr shader(new IsfShader(IsfShader::fromText(text, TEST_ID, "effect.fs")));
  QVERIFY2(shader->isValid(), qPrintable(shader->error()));
  IsfEffect effect(shader);
  const QList<SettingDisplayGroup> groups = effect.settings()->displayGroups();
  QCOMPARE(groups.size(), 2);
  QCOMPARE(groups.at(0).id, QString("channels"));
  QVERIFY(!groups.at(0).collapsedByDefault);
  QCOMPARE(groups.at(1).id, QString("levels"));
  QVERIFY(groups.at(1).collapsedByDefault);
}

void TestEffects::effectIdsAreUnique()
{
  const IsfEffect::ShaderPtr shader = settingsShader();
  IsfEffect first(shader);
  IsfEffect second(shader);
  QVERIFY(first.getId() != second.getId());
  QVERIFY(Effect::getUidAllocator().exists(first.getId()));
}

void TestEffects::cloneHasNewIdAndSameSettings()
{
  IsfEffect effect(settingsShader());
  QVERIFY(effect.settings()->find("amount")->setValue(0.75));
  QVERIFY(effect.settings()->find("spot")->setValue(QPointF(0.1, 0.9)));
  effect.setEnabled(false);
  effect.setMix(0.5);

  QScopedPointer<Effect> copy(effect.clone());
  QVERIFY(copy->getId() != effect.getId());
  QCOMPARE(copy->typeName(), effect.typeName());
  QCOMPARE(copy->settings()->find("amount")->value().toDouble(), 0.75);
  QCOMPARE(copy->settings()->find("spot")->value().toPointF(), QPointF(0.1, 0.9));
  QVERIFY(!copy->isEnabled());
  QCOMPARE(copy->mix(), 0.5);
}

void TestEffects::shaderLibraryRegistersEffects()
{
  QTemporaryDir folder;
  QVERIFY(folder.isValid());
  auto writeFile = [&folder](const QString& name, const QByteArray& text) {
    QFile file(folder.filePath(name));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(text);
  };
  writeFile("plain.fs", "/*{ \"INPUTS\": [] }*/\nvoid main() { gl_FragColor = vec4(1.0); }\n");
  writeFile("tint.fs", "/*{ \"INPUTS\": [ { \"NAME\": \"inputImage\", \"TYPE\": \"image\" } ] }*/\n"
                       "void main() { gl_FragColor = IMG_THIS_PIXEL(inputImage); }\n");

  QCOMPARE(ShaderLibrary::loadFolder(folder.path(), "test.library:"), 2);
  QVERIFY(SourceTypeRegistry::instance().find("test.library:plain.fs"));
  QVERIFY(!EffectTypeRegistry::instance().find("test.library:plain.fs"));
  QVERIFY(!SourceTypeRegistry::instance().find("test.library:tint.fs"));
  const EffectTypeInfo* tint = EffectTypeRegistry::instance().find("test.library:tint.fs");
  QVERIFY(tint);
  QCOMPARE(tint->name(), QString("Tint"));

  QScopedPointer<Effect> effect(EffectTypeRegistry::instance().create("test.library:tint.fs", NULL_UID));
  QVERIFY(effect);
  QCOMPARE(effect->typeName(), QString("test.library:tint.fs"));

  SourceTypeRegistry::instance().remove("test.library:plain.fs");
  EffectTypeRegistry::instance().remove("test.library:tint.fs");
}

void TestEffects::shippedEffectsAreDescribed_data()
{
  addShippedEffectRows();
}

void TestEffects::shippedEffectsAreDescribed()
{
  QFETCH(QString, type);
  QFETCH(QString, name);
  QFETCH(QStringList, settings);
  const EffectTypeInfo* info = EffectTypeRegistry::instance().find(type);
  QVERIFY(info);
  QCOMPARE(info->name(), name);
  QVERIFY(!info->description().isEmpty());
  QScopedPointer<Effect> effect(EffectTypeRegistry::instance().create(type, NULL_UID));
  QCOMPARE(leafPaths(effect->settings()), QStringList({ "enabled", "mix" }) + settings);
  // The groups hold options, seldom changed: folded at first.
  for (const SettingDisplayGroup& group : effect->settings()->displayGroups())
    QVERIFY2(group.collapsedByDefault, qPrintable(group.id));
  // Each setting says what it does.
  for (const QString& path : leafPaths(effect->settings()))
    QVERIFY2(!effect->settings()->find(path)->info().description().isEmpty(), qPrintable(path));
}

void TestEffects::invertGreysItsChannelsWhenKeepingColors()
{
  Effect::ptr invert = shippedEffect(INVERT, {});
  QVERIFY(invert);
  QVERIFY(invert->settings()->find("red")->isActive());
  invert->settings()->find("keep_colors")->setValue(true);
  // The whole group Channels.
  for (const char* channel : { "red", "green", "blue" })
    QVERIFY2(!invert->settings()->find(channel)->isActive(), channel);
  QVERIFY(invert->settings()->find("threshold")->isActive());
}

void TestEffects::pendingEffectWritesBackWhatItRead()
{
  const QJsonObject saved {
    { "type", "test.missing:glow.fs" }, { "id", 9001 }, { "radius", 3 }, { "enabled", true }
  };
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Keeping the effect of type test.missing:glow.fs"));
  QScopedPointer<Effect> effect(Effect::fromJson(saved));
  QVERIFY(effect);
  QVERIFY(qobject_cast<PendingEffect*>(effect.data()));
  QCOMPARE(effect->getId(), uid(9001));
  QVERIFY(!effect->canDrawOnSource());
  QVERIFY(!effect->canDrawOnLayer());

  QJsonObject written;
  effect->write(written);
  QCOMPARE(written, saved);

  effect->setEnabled(false);
  effect->write(written);
  QCOMPARE(written.value("enabled").toBool(true), false);
  QCOMPARE(written.value("radius").toInt(), 3);
  // The mix is written once changed.
  QVERIFY(!written.contains("mix"));
  effect->setMix(0.25);
  effect->write(written);
  QCOMPARE(written.value("mix").toDouble(), 0.25);
}

void TestEffects::effectSettingsHaveTheirPath()
{
  ColorGenerator source{QColor(Qt::red)};
  const int childrenBefore = int(source.settings()->children().size());
  Effect::ptr effect(new IsfEffect(settingsShader()));
  QSignalSpy structure(&source, &Element::effectsChanged);
  source.insertEffect(0, effect);
  QCOMPARE(structure.count(), 1);

  const QString path = QString("effect/%1/amount").arg(effect->getId());
  Setting* amount = source.settings()->find(path);
  QVERIFY(amount);
  QVERIFY(source.settings()->findNode("effect")->kind() == SettingNode::GroupKind);
  QVERIFY(static_cast<SettingGroup*>(source.settings()->findNode("effect"))->isHiddenFromPanel());

  QSignalSpy changes(&source, &Element::settingChanged);
  QVERIFY(amount->setValue(0.5));
  QCOMPARE(changes.count(), 1);
  QCOMPARE(changes.at(0).at(1).toString(), path);

  // Taken out, the tree is as before.
  QCOMPARE(source.takeEffect(effect->getId()), effect);
  QVERIFY(!source.settings()->findNode("effect"));
  QCOMPARE(int(source.settings()->children().size()), childrenBefore);
  QCOMPARE(effect->settings()->find("amount")->value().toDouble(), 0.5);
}

void TestEffects::mixDosesEveryEffect()
{
  ColorGenerator source{QColor(Qt::red)};
  Effect::ptr effect(new IsfEffect(settingsShader()));
  source.insertEffect(0, effect);

  // All of the effect by default; a percentage at its path, kept from 0 to 1.
  Setting* mix = source.settings()->find(QString("effect/%1/mix").arg(effect->getId()));
  QVERIFY(mix);
  QCOMPARE(mix->value().toDouble(), 1.0);
  QCOMPARE(mix->info().unit(), SettingInfo::Percent);
  QVERIFY(!mix->info().description().isEmpty());
  QVERIFY(mix->setValue(0.3));
  QCOMPARE(effect->mix(), 0.3);
  effect->setMix(2.0);
  QCOMPARE(effect->mix(), 1.0);

  // At no mix the image is the same: the effect does not act.
  QCOMPARE(source.activeEffects(), QList<Effect*>{effect.data()});
  effect->setMix(0.0);
  QVERIFY(source.activeEffects().isEmpty());
}

void TestEffects::mixIsAReservedName()
{
  const IsfEffect::ShaderPtr shader = effectShader(IDENTITY_BODY, R"(, { "NAME": "mix", "TYPE": "float" })");
  QVERIFY(!shader->isValid());
  QVERIFY2(shader->error().contains("reserved"), qPrintable(shader->error()));
}

void TestEffects::takeAndInsertKeepTheId()
{
  ColorGenerator source{QColor(Qt::red)};
  Effect::ptr first(new IsfEffect(settingsShader()));
  Effect::ptr second(new IsfEffect(settingsShader()));
  source.insertEffect(0, first);
  source.insertEffect(1, second);

  int index = -1;
  const uid id = first->getId();
  Effect::ptr taken = source.takeEffect(id, &index);
  QCOMPARE(index, 0);
  QCOMPARE(taken->getId(), id);
  QVERIFY(Effect::getUidAllocator().exists(id));
  QVERIFY(source.effectById(id).isNull());

  source.insertEffect(index, taken);
  QCOMPARE(source.effects().first()->getId(), id);
  QVERIFY(source.settings()->find(QString("effect/%1/amount").arg(id)));

  // An effect already there, or none, is not added.
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("null or already there"));
  source.insertEffect(0, taken);
  QCOMPARE(source.effects().size(), 2);
  QVERIFY(source.takeEffect(NULL_UID).isNull());
}

void TestEffects::moveKeepsTheIdSettingsAndLinks()
{
  MappingManager manager;
  Source::ptr source(new ColorGenerator(QColor(Qt::red)));
  manager.addSource(source);
  Effect::ptr first(new IsfEffect(settingsShader()));
  Effect::ptr second(new IsfEffect(settingsShader()));
  Effect::ptr third(new IsfEffect(settingsShader()));
  source->insertEffect(0, first);
  source->insertEffect(1, second);
  source->insertEffect(2, third);
  QVERIFY(first->settings()->find("amount")->setValue(0.25));

  // A key on a setting of the first effect: its path names the effect, not its rank.
  Link link;
  link.trigger = LinkTrigger::forKey("M");
  link.target = LinkTarget::of(LinkTarget::SourceElement, source->getId(),
                               QString("effect/%1/amount").arg(first->getId()));
  QVERIFY(manager.links().add(link));

  QSignalSpy changes(source.data(), &Element::effectsChanged);
  QVERIFY(source->moveEffect(first->getId(), 2));
  QCOMPARE(changes.count(), 1);
  QCOMPARE(source->effects(), (QList<Effect::ptr>{second, third, first}));
  QCOMPARE(source->settings()->find(QString("effect/%1/amount").arg(first->getId()))->value().toDouble(), 0.25);
  QCOMPARE(manager.linkTargetSetting(link.target), first->settings()->find("amount"));

  // A rank beyond the list is brought back into it.
  QVERIFY(source->moveEffect(first->getId(), -5));
  QCOMPARE(source->effects(), (QList<Effect::ptr>{first, second, third}));
  QVERIFY(source->moveEffect(first->getId(), 99));
  QCOMPARE(source->effects().last(), first);

  // Already there, or not in the list: nothing changes.
  changes.clear();
  QVERIFY(!source->moveEffect(first->getId(), 2));
  QVERIFY(!source->moveEffect(NULL_UID, 0));
  QCOMPARE(changes.count(), 0);
}

void TestEffects::effectMovedToAnotherElementKeepsItsLinks()
{
  MappingManager manager;
  Source::ptr source(new ColorGenerator(QColor(Qt::red)));
  manager.addSource(source);
  MShape::ptr quad(new Quad(QPointF(0, 0), QPointF(1, 0), QPointF(1, 1), QPointF(0, 1)));
  Layer::ptr layer(new TextureLayer(source, quad, MShape::ptr(quad->clone())));
  manager.addLayer(layer);
  Effect::ptr moved(new IsfEffect(settingsShader()));
  Effect::ptr staying(new IsfEffect(settingsShader()));
  Effect::ptr onLayer(new IsfEffect(settingsShader()));
  source->insertEffect(0, moved);
  source->insertEffect(1, staying);
  layer->insertEffect(0, onLayer);
  QVERIFY(moved->settings()->find("amount")->setValue(0.25));

  // A key on a setting of the moved effect, another on the one that stays.
  const QString movedPath = QString("effect/%1/amount").arg(moved->getId());
  Link movedLink;
  movedLink.trigger = LinkTrigger::forKey("M");
  movedLink.target = LinkTarget::of(LinkTarget::SourceElement, source->getId(), movedPath);
  QVERIFY(manager.links().add(movedLink));
  Link stayingLink;
  stayingLink.trigger = LinkTrigger::forKey("N");
  stayingLink.target = LinkTarget::of(LinkTarget::SourceElement, source->getId(),
                                      QString("effect/%1/amount").arg(staying->getId()));
  QVERIFY(manager.links().add(stayingLink));

  // To the layer, after its effect: same id, same settings, the link follows.
  int fromIndex = -1;
  QVERIFY(manager.moveEffectTo(LinkTarget::SourceElement, source->getId(), moved->getId(),
                               LinkTarget::LayerElement, layer->getId(), 1, &fromIndex));
  QCOMPARE(fromIndex, 0);
  QCOMPARE(source->effects(), (QList<Effect::ptr>{staying}));
  QCOMPARE(layer->effects(), (QList<Effect::ptr>{onLayer, moved}));
  QVERIFY(!source->settings()->find(movedPath));
  QCOMPARE(layer->settings()->find(movedPath)->value().toDouble(), 0.25);
  const LinkTarget followed = LinkTarget::of(LinkTarget::LayerElement, layer->getId(), movedPath);
  QCOMPARE(manager.links().count(), 2);
  QCOMPARE(manager.links().indexOf(followed, LinkTrigger::Key) >= 0, true);
  QCOMPARE(manager.linkTargetSetting(followed), moved->settings()->find("amount"));
  QCOMPARE(manager.links().indexOf(stayingLink.target, LinkTrigger::Key) >= 0, true);

  // And back, at its rank: what undoing it does.
  QVERIFY(manager.moveEffectTo(LinkTarget::LayerElement, layer->getId(), moved->getId(),
                               LinkTarget::SourceElement, source->getId(), fromIndex));
  QCOMPARE(source->effects(), (QList<Effect::ptr>{moved, staying}));
  QCOMPARE(layer->effects(), (QList<Effect::ptr>{onLayer}));
  QCOMPARE(manager.linkTargetSetting(movedLink.target), moved->settings()->find("amount"));

  // Within the same element, a move in its list; unknown effect or element: nothing.
  QVERIFY(manager.moveEffectTo(LinkTarget::SourceElement, source->getId(), moved->getId(),
                               LinkTarget::SourceElement, source->getId(), 1));
  QCOMPARE(source->effects(), (QList<Effect::ptr>{staying, moved}));
  QVERIFY(!manager.moveEffectTo(LinkTarget::SourceElement, source->getId(), onLayer->getId(),
                                LinkTarget::LayerElement, layer->getId(), 0));
  QVERIFY(!manager.moveEffectTo(LinkTarget::SourceElement, source->getId(), moved->getId(),
                                LinkTarget::LayerElement, layer->getId() + 1000, 0));
  QCOMPARE(source->effects(), (QList<Effect::ptr>{staying, moved}));
}

void TestEffects::copiedEffectsArePastedWithNewIds()
{
  Effect::ptr invert(EffectTypeRegistry::instance().create(INVERT, NULL_UID));
  Effect::ptr colorize(EffectTypeRegistry::instance().create(COLORIZE, NULL_UID));
  QVERIFY(!invert.isNull() && !colorize.isNull());
  QVERIFY(invert->settings()->find("threshold")->setValue(0.3));
  invert->setMix(0.5);
  colorize->setEnabled(false);

  // The text names no id: a pasted effect is a new one.
  const QString text = Effect::effectsToText({ invert, colorize });
  QVERIFY(!text.contains(QString("\"%1\"").arg(QLatin1String(ProjectLabels::ID))));
  QString reason;
  const QList<Effect::ptr> pasted = Effect::effectsFromText(text, &reason);
  QCOMPARE(pasted.size(), 2);
  QVERIFY(reason.isEmpty());
  QCOMPARE(pasted.at(0)->typeName(), QString(INVERT));
  QVERIFY(pasted.at(0)->getId() != invert->getId());
  QCOMPARE(pasted.at(0)->settings()->find("threshold")->value().toDouble(), 0.3);
  QCOMPARE(pasted.at(0)->mix(), 0.5);
  QCOMPARE(pasted.at(1)->typeName(), QString(COLORIZE));
  QVERIFY(!pasted.at(1)->isEnabled());
  // Pasted twice: new ids again.
  const QList<Effect::ptr> again = Effect::effectsFromText(text, &reason);
  QCOMPARE(again.size(), 2);
  QVERIFY(again.at(0)->getId() != pasted.at(0)->getId());

  // Any other text: nothing, with the reason.
  QVERIFY(Effect::effectsFromText("some words", &reason).isEmpty());
  QVERIFY(!reason.isEmpty());
  reason.clear();
  QVERIFY(Effect::effectsFromText("{\"effects\": 3}", &reason).isEmpty());
  QVERIFY(!reason.isEmpty());
  // An entry that cannot be read, or of a type unknown here, is skipped; an id is not kept.
  reason.clear();
  const QString mixed = QString("{\"effects\": [7, {\"type\": \"other:nothing\"}, "
                                "{\"type\": \"%1\", \"id\": %2}]}").arg(INVERT).arg(invert->getId());
  const QList<Effect::ptr> kept = Effect::effectsFromText(mixed, &reason);
  QCOMPARE(kept.size(), 1);
  QVERIFY(kept.first()->getId() != invert->getId());
  QVERIFY(reason.isEmpty());
  QVERIFY(Effect::effectsFromText("{\"effects\": [{\"type\": \"other:nothing\"}]}", &reason).isEmpty());
  QVERIFY(!reason.isEmpty());
}

void TestEffects::newEffectGoesAfterTheSelectedOne()
{
  Source::ptr source(new ColorGenerator(QColor(Qt::red)));
  QCOMPARE(source->effectRankAfter(NULL_UID), 0);
  Effect::ptr first(new IsfEffect(settingsShader()));
  Effect::ptr second(new IsfEffect(settingsShader()));
  source->insertEffect(0, first);
  source->insertEffect(1, second);

  QCOMPARE(source->effectRankAfter(first->getId()), 1);
  QCOMPARE(source->effectRankAfter(second->getId()), 2);
  // An effect that is not in the list, or none: at the end.
  QCOMPARE(source->effectRankAfter(NULL_UID), 2);
  QCOMPARE(source->effectRankAfter(second->getId() + 1000), 2);

  Effect::ptr added(new IsfEffect(settingsShader()));
  source->insertEffect(source->effectRankAfter(first->getId()), added);
  QCOMPARE(source->effects(), (QList<Effect::ptr>{first, added, second}));
}

void TestEffects::everyEnabledEffectActsInOrder()
{
  ColorGenerator source{QColor(Qt::red)};
  QVERIFY(source.activeEffects().isEmpty());
  Effect::ptr first(new IsfEffect(settingsShader()));
  Effect::ptr second(new IsfEffect(settingsShader()));
  Effect::ptr third(new IsfEffect(settingsShader()));
  source.insertEffect(0, first);
  source.insertEffect(1, second);
  source.insertEffect(2, third);
  QCOMPARE(source.activeEffects(), (QList<Effect*>{first.data(), second.data(), third.data()}));

  // Turned off or at no mix, an effect is left out; the others keep their order.
  QVERIFY(source.settings()->find(QString("effect/%1/enabled").arg(second->getId()))->setValue(false));
  QCOMPARE(source.activeEffects(), (QList<Effect*>{first.data(), third.data()}));
  first->setMix(0.0);
  QCOMPARE(source.activeEffects(), QList<Effect*>{third.data()});

  // Moved, they act in their new order.
  first->setMix(1.0);
  QVERIFY(source.moveEffect(third->getId(), 0));
  QCOMPARE(source.activeEffects(), (QList<Effect*>{third.data(), first.data()}));

  // An effect of a type this version does not know cannot be drawn.
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Keeping the effect"));
  Effect::ptr pending(Effect::fromJson(QJsonObject { { "className", "test.missing:blur.fs" } }));
  source.insertEffect(0, pending);
  QCOMPARE(source.activeEffects().size(), 2);
}

void TestEffects::cloneOfLayerCopiesItsEffect()
{
  Source::ptr source(new ColorGenerator(QColor(Qt::red)));
  TextureLayer layer(source, makeQuad(), makeQuad());
  Effect::ptr effect(new IsfEffect(settingsShader()));
  QVERIFY(effect->settings()->find("amount")->setValue(0.5));
  layer.insertEffect(0, effect);

  QScopedPointer<Layer> copy(layer.clone());
  QCOMPARE(copy->effects().size(), 1);
  const Effect::ptr copied = copy->effects().first();
  QVERIFY(copied->getId() != effect->getId());
  QCOMPARE(copied->settings()->find("amount")->value().toDouble(), 0.5);
  QVERIFY(copy->settings()->find(QString("effect/%1/amount").arg(copied->getId())));
}

void TestEffects::effectLinksAreTakenWithTheirEffect()
{
  MappingManager manager;
  Source::ptr source(new ColorGenerator(QColor(Qt::red)));
  manager.addSource(source);
  Effect::ptr effect(EffectTypeRegistry::instance().create(COLOR_ADJUSTMENT, NULL_UID));
  source->insertEffect(0, effect);

  // A MIDI control on the saturation of the effect, a key on the opacity of the source.
  const QString path = QString("effect/%1/saturation").arg(effect->getId());
  Link toEffect;
  toEffect.trigger = LinkTrigger::forMidi(MidiMessage::ControlChange, 1, 7);
  toEffect.target = LinkTarget::of(LinkTarget::SourceElement, source->getId(), path);
  toEffect.action = LinkAction::Follow;
  Link toSource;
  toSource.trigger = LinkTrigger::forKey("M");
  toSource.target = LinkTarget::of(LinkTarget::SourceElement, source->getId(), "opacity");
  QVERIFY(manager.links().add(toEffect));
  QVERIFY(manager.links().add(toSource));

  // The link reaches the setting of the effect, which a control moves.
  Setting* saturation = manager.linkTargetSetting(toEffect.target);
  QVERIFY(saturation);
  QVERIFY(canLinkComponent(saturation, LinkTarget::WholeValue));
  MidiMessage message;
  message.kind = MidiMessage::ControlChange;
  message.channel = 1;
  message.number = 7;
  message.value = 0;
  QVERIFY(applyMidiLink(saturation, LinkAction::Follow, message));
  QCOMPARE(effect->settings()->find("saturation")->value().toDouble(), 0.0);
  QVERIFY(applyLinkAction(manager.linkTargetSetting(toSource.target), LinkAction::Toggle));

  const QList<Link> taken = manager.takeEffectLinks(LinkTarget::SourceElement, source->getId(), effect->getId());
  QCOMPARE(taken.size(), 1);
  QCOMPARE(taken.first().target.path, path);
  QCOMPARE(manager.links().count(), 1);
  QCOMPARE(manager.links().links().first().target.path, QString("opacity"));
}

void TestEffects::elementWithoutEffectWritesNoEffects()
{
  ColorGenerator source{QColor(Qt::red)};
  QJsonObject obj;
  source.write(obj);
  QVERIFY(!obj.contains("effects"));
}

void TestEffects::effectsAreWrittenAndReadBack()
{
  ColorGenerator source{QColor(Qt::red)};
  Effect::ptr effect(EffectTypeRegistry::instance().create(COLOR_ADJUSTMENT, NULL_UID));
  QVERIFY(effect->settings()->find("hue")->setValue(90.0));
  effect->setEnabled(false);
  effect->setMix(0.4);
  source.insertEffect(0, effect);

  QJsonObject obj;
  source.write(obj);
  const QJsonArray effects = obj.value("effects").toArray();
  QCOMPARE(effects.size(), 1);
  const QJsonObject written = effects.first().toObject();
  QCOMPARE(written.value("type").toString(), QString(COLOR_ADJUSTMENT));
  QVERIFY(!written.contains("className"));
  QCOMPARE(written.value("id").toInt(), int(effect->getId()));
  QCOMPARE(written.value("enabled").toBool(true), false);
  QCOMPARE(written.value("hue").toDouble(), 90.0);
  QVERIFY(!written.value("shader_hash").toString().isEmpty());
  QCOMPARE(written.value("mix").toDouble(), 0.4);

  // Read by another source, once the first one is gone with its effect.
  const QJsonObject copy = obj;
  source.takeEffect(effect->getId());
  effect.reset();
  ColorGenerator other{QColor(Qt::blue)};
  QJsonObject otherObj = copy;
  otherObj["id"] = int(other.getId());
  other.read(otherObj);
  QCOMPARE(other.effects().size(), 1);
  const Effect::ptr read = other.effects().first();
  QCOMPARE(read->getId(), uid(written.value("id").toInt()));
  QCOMPARE(read->settings()->find("hue")->value().toDouble(), 90.0);
  QVERIFY(!read->isEnabled());
  QCOMPARE(read->mix(), 0.4);

  QJsonObject again;
  other.write(again);
  QCOMPARE(again.value("effects"), copy.value("effects"));
}

void TestEffects::damagedEffectsAreSkipped_data()
{
  QTest::addColumn<QJsonValue>("effects");
  QTest::addColumn<int>("kept");
  QTest::addColumn<QString>("warning");
  QTest::newRow("not an array") << QJsonValue("glow") << 0 << "not an array";
  QTest::newRow("not an object") << QJsonValue(QJsonArray { 3 }) << 0 << "not an object";
  QTest::newRow("no type") << QJsonValue(QJsonArray { QJsonObject { { "id", 5 } } }) << 0 << "without a type";
  QTest::newRow("no id") << QJsonValue(QJsonArray { QJsonObject { { "className", COLOR_ADJUSTMENT } } })
                         << 1 << "given a new one";
}

void TestEffects::damagedEffectsAreSkipped()
{
  QFETCH(QJsonValue, effects);
  QFETCH(int, kept);
  QFETCH(QString, warning);

  ColorGenerator source{QColor(Qt::red)};
  QJsonObject obj;
  source.write(obj);
  obj["effects"] = effects;
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression(warning));
  source.read(obj);
  QCOMPARE(source.effects().size(), kept);
}

void TestEffects::fragmentShaderRenamesTheMainOfTheEffect()
{
  const IsfEffect::ShaderPtr shader = effectShader("void main () { gl_FragColor = IMG_THIS_PIXEL(inputImage); }\n"
                                                   "// no other main( here\n",
                                                   R"(, { "NAME": "amount", "TYPE": "float" })");
  QVERIFY2(shader->isValid(), qPrintable(shader->error()));
  for (EffectRenderer::Place place : { EffectRenderer::OnSource, EffectRenderer::OnLayer })
  {
    for (bool yuv : { false, true })
    {
      const QString text = EffectRenderer::fragmentShader(*shader, place, yuv);
      QVERIFY(text.startsWith("#version 120\n"));
      QVERIFY(text.contains("void mm_effectMain ()"));
      QCOMPARE(text.count(QRegularExpression("\\bvoid main\\(\\)")), 1);
      QVERIFY(text.contains("uniform float amount;"));
      QCOMPARE(text.contains("mm_texY"), yuv);
      QCOMPARE(text.contains("vTexCoord"), place == EffectRenderer::OnLayer);
    }
  }
  QVERIFY(EffectRenderer::programKey(*shader, EffectRenderer::OnSource, false) !=
          EffectRenderer::programKey(*shader, EffectRenderer::OnLayer, false));
}

void TestEffects::layerPartIsTheBoundsOfTheInputShape()
{
  // A texture of 200 × 100 placed at (10, 20); the input shape covers its right half.
  const QRectF part = EffectRenderer::layerPart(QRectF(110, 20, 100, 100), QRectF(10, 20, 200, 100));
  QCOMPARE(part, QRectF(0.5, 0.0, 0.5, 1.0));

  // Vertices on a line: a tiny but finite part.
  const QRectF line = EffectRenderer::layerPart(QRectF(10, 20, 0, 100), QRectF(10, 20, 200, 100));
  QVERIFY(line.width() > 0);
}

void TestEffects::layerEffectPositionCoversThePart()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  IsfEffect effect(effectShader(POSITION_BODY));
  const LayerEffectDrawing drawing = quarterEffect(&effect);

  // From (0, 1) at the top left to (1, 0) at the bottom right of the part, as ISF says.
  const QImage image = draw(quarterVertices(), &drawing);
  QVERIFY2(!image.isNull(), "The shaders do not build");
  CHECK_PIXEL(image, 0, 0, QColor(0, FULL, 0));
  CHECK_PIXEL(image, SIZE - 1, 0, QColor(FULL, FULL, 0));
  CHECK_PIXEL(image, 0, SIZE - 1, QColor(0, 0, 0));
  CHECK_PIXEL(image, SIZE - 1, SIZE - 1, QColor(FULL, 0, 0));
  CHECK_PIXEL(image, SIZE / 2, SIZE / 2, QColor(FULL / 2, FULL / 2, 0));

  // A triangle: the corners of the part keep their positions.
  const QPointF input[3] = { QPointF(1, 1), QPointF(2, 1), QPointF(1, 2) };
  const QPointF output[3] = { QPointF(0, 0), QPointF(SIZE, 0), QPointF(0, SIZE) };
  const QImage triangle = draw(ShapeGeometry::triangle(QRectF(0, 0, 2, 2), input, output), &drawing);
  CHECK_PIXEL(triangle, 0, 0, QColor(0, FULL, 0));
  CHECK_PIXEL(triangle, SIZE / 2, 1, QColor(FULL / 2, FULL, 0));
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
}

void TestEffects::layerEffectFollowsThePerspective()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  IsfEffect effect(effectShader(POSITION_BODY));
  const LayerEffectDrawing drawing = quarterEffect(&effect);

  // The texture coordinate is divided for each pixel, as for the shapes: the same image
  // with every coordinate multiplied by q.
  const QImage image = draw(quarterVertices(2.0f), &drawing);
  CHECK_PIXEL(image, 0, 0, QColor(0, FULL, 0));
  CHECK_PIXEL(image, SIZE - 1, SIZE - 1, QColor(FULL, 0, 0));
  CHECK_PIXEL(image, SIZE / 2, SIZE / 2, QColor(FULL / 2, FULL / 2, 0));
}

void TestEffects::layerEffectReadsTransparentBeyondItsPart()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  // The part is the bottom right texel: white.
  IsfEffect identity(effectShader(IDENTITY_BODY));
  LayerEffectDrawing drawing = quarterEffect(&identity);
  CHECK_PIXEL(draw(quarterVertices(), &drawing), SIZE / 2, SIZE / 2, TEXELS[3]);

  // In pixels, the same texel.
  IsfEffect here(effectShader("void main() { gl_FragColor = IMG_PIXEL(inputImage, isf_FragNormCoord * IMG_SIZE(inputImage)); }\n"));
  drawing.effect = &here;
  CHECK_PIXEL(draw(quarterVertices(), &drawing), SIZE / 2, SIZE / 2, TEXELS[3]);

  // To its left, outside the part but inside the source: transparent, the black below shows.
  IsfEffect left(effectShader(LEFT_BODY));
  drawing.effect = &left;
  CHECK_PIXEL(draw(quarterVertices(), &drawing), SIZE / 2, SIZE / 2, QColor(0, 0, 0));

  // One pixel up, in pixels: transparent too.
  IsfEffect up(effectShader("void main() { gl_FragColor = IMG_PIXEL(inputImage, isf_FragNormCoord * IMG_SIZE(inputImage) + vec2(0.0, 1.0)); }\n"));
  drawing.effect = &up;
  CHECK_PIXEL(draw(quarterVertices(), &drawing), SIZE / 2, SIZE / 2, QColor(0, 0, 0));

  // To its right, outside the source: transparent.
  IsfEffect right(effectShader("void main() { gl_FragColor = IMG_NORM_PIXEL(inputImage, isf_FragNormCoord + vec2(1.0, 0.0)); }\n"));
  drawing.effect = &right;
  CHECK_PIXEL(draw(quarterVertices(), &drawing), SIZE / 2, SIZE / 2, QColor(0, 0, 0));
}

void TestEffects::layerEffectsReadTransparentBeyondThePartAtEveryRank()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  // A red source, of which the layer shows the middle.
  QSharedPointer<ColorGenerator> red(new ColorGenerator(QColor(Qt::red)));
  red->setResolution(SIZE);
  const QRectF bounds(SIZE / 4, SIZE / 4, SIZE / 2, SIZE / 2);
  TextureLayer layer(red, makeQuad(), makeQuad(bounds));
  Effect::ptr left(new IsfEffect(effectShader(LEFT_BODY)));
  Effect::ptr identity(new IsfEffect(effectShader(IDENTITY_BODY)));
  layer.insertEffect(0, left);
  layer.insertEffect(1, identity);
  FrameCounter::advance();
  red->updateShown();
  const QVector<TexturedVertex> vertices = partVertices(EffectRenderer::layerPart(bounds, red->getRect()));

  // First, in the image of the effects: the red around the part is not read.
  CHECK_PIXEL(drawLayer(layer, *red, vertices), SIZE / 2, SIZE / 2, QColor(0, 0, 0));
  QCOMPARE(layer.effectRenderCount(), 1);

  // Last, drawn with the shape: the same.
  QVERIFY(layer.moveEffect(left->getId(), 1));
  CHECK_PIXEL(drawLayer(layer, *red, vertices), SIZE / 2, SIZE / 2, QColor(0, 0, 0));

  // Both inside: red.
  layer.takeEffect(left->getId());
  layer.insertEffect(1, Effect::ptr(new IsfEffect(effectShader(IDENTITY_BODY))));
  CHECK_PIXEL(drawLayer(layer, *red, vertices), SIZE / 2, SIZE / 2, QColor(FULL, 0, 0));
}

void TestEffects::effectReadsBeyondItsEdgesAsItsWrapSays()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  // A quarter of the image drawn into from the left, and its middle row.
  const int column = SIZE / 4;
  const int row = SIZE / 2;
  const double x = (column + 0.5) / SIZE;
  const double y = (row + 0.5) / SIZE;
  // The layer shows the right half of the source.
  const QRectF part(0.5, 0, 0.5, 1);

  for (int wrap = IsfShader::ClampToBorder; wrap <= IsfShader::MirroredRepeat; wrap++)
  {
    const QByteArray keys = QByteArray(R"(, "GL_TEXTURE_WRAP": ")") + WRAP_NAMES[wrap] + "\"";
    // Half a width and a whole width to the left: the four values read differently.
    for (const auto& reading : { qMakePair(HALF_LEFT_BODY, 0.5), qMakePair(LEFT_BODY, 1.0) })
    {
      const QString where = QString("%1, %2 to the left").arg(WRAP_NAMES[wrap]).arg(reading.second);
      const EffectImages images = positionImages(Effect::ptr(new IsfEffect(imageKeysShader(reading.first, keys))), part);
      QVERIFY2(!images.onSource.isNull() && !images.onLayer.isNull(), qPrintable(where));
      // Not named read: CHECK_POINT names its own variable so.
      const double position = wrappedPosition(x - reading.second, IsfShader::TextureWrap(wrap));
      if (position < 0)
      {
        // Transparent: nothing on the source, the black below on the layer.
        QVERIFY2(images.onSource.pixelColor(column, row).alpha() <= TOLERANCE, qPrintable(where));
        CHECK_PIXEL(images.onLayer, column, row, QColor(0, 0, 0));
      }
      else
      {
        CHECK_POINT(images.onSource, column, row, QPointF(position, y));
        // On the layer, within its part: never the left half of the source.
        CHECK_POINT(images.onLayer, column, row, QPointF(part.x() + part.width() * position, y));
      }
    }
  }

  // The image repeated jumps from its right edge to its left edge between the pixels 32 and 33,
  // which the graphics card draws together. Read plainly, the jump would read the smallest copy
  // of the image of the generator there: a grey, half transparent seam.
  const int lastBeforeJump = 32;
  const EffectImages repeated = positionImages(Effect::ptr(new IsfEffect(imageKeysShader(
      "void main() { gl_FragColor = IMG_NORM_PIXEL(inputImage, isf_FragNormCoord - vec2(33.0 / 64.0, 0.0)); }\n",
      R"(, "GL_TEXTURE_WRAP": "REPEAT")"))));
  QCOMPARE(SIZE, 64);
  CHECK_OPAQUE(repeated.onSource);
  CHECK_POINT(repeated.onSource, lastBeforeJump, row, QPointF(1.0 - 0.5 / SIZE, y));
  CHECK_POINT(repeated.onSource, lastBeforeJump + 1, row, QPointF(0.5 / SIZE, y));
}

namespace {

/// Returns POSITION_GENERATOR as a source of the side of the images drawn into.
QSharedPointer<IsfGenerator> positionGenerator()
{
  QSharedPointer<IsfGenerator> source(new IsfGenerator(IsfGenerator::ShaderPtr(
      new IsfShader(IsfShader::fromText(POSITION_GENERATOR, "test.effects:position.fs", "position.fs")))));
  source->setResolution(SIZE);
  return source;
}

/// The keys of an effect that reads around the part of its layer.
const char* const AROUND_KEYS = R"(, "EXTENT": "source")";

/// The rectangle around the input shape of the layers of the tests of EXTENT: the middle of
/// the source, a quarter of it.
const QRectF MIDDLE(SIZE / 4, SIZE / 4, SIZE / 2, SIZE / 2);

/// A column of the image drawn into, three quarters of the way from the left; one a quarter of
/// the way; and the middle row.
const int RIGHT_COLUMN = 3 * SIZE / 4;
const int LEFT_COLUMN = SIZE / 4;
const int MIDDLE_ROW = SIZE / 2;

/// Returns the position of the source that a layer showing MIDDLE reads at a pixel of the image
/// drawn into, for an effect that reads its position moved by shift.
QPointF readAroundMiddle(int column, int row, double shift)
{
  const QRectF part(0.25, 0.25, 0.5, 0.5);
  return QPointF(part.x() + part.width() * ((column + 0.5) / SIZE - shift),
                 part.y() + part.height() * ((row + 0.5) / SIZE));
}

} // namespace

void TestEffects::layerEffectReadsTheSourceAroundItsPart()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  QSharedPointer<IsfGenerator> source = positionGenerator();
  TextureLayer layer(source, makeQuad(), makeQuad(MIDDLE));
  const QVector<TexturedVertex> vertices = partVertices(EffectRenderer::layerPart(MIDDLE, source->getRect()));
  FrameCounter::advance();

  // A whole width of the part to the left, without the key: transparent, the black below.
  Effect::ptr plain(new IsfEffect(imageKeysShader(LEFT_BODY, QByteArray())));
  layer.insertEffect(0, plain);
  CHECK_PIXEL(drawLayer(layer, *source, vertices), RIGHT_COLUMN, MIDDLE_ROW, QColor(0, 0, 0));

  // With the key: the source there, at the positions of the part. Alone on its layer, it
  // reads the source with the shape: no image.
  layer.takeEffect(plain->getId());
  Effect::ptr around(new IsfEffect(imageKeysShader(LEFT_BODY, AROUND_KEYS)));
  layer.insertEffect(0, around);
  QImage image = drawLayer(layer, *source, vertices);
  CHECK_POINT(image, RIGHT_COLUMN, MIDDLE_ROW, readAroundMiddle(RIGHT_COLUMN, MIDDLE_ROW, 1.0));
  QCOMPARE(layer.effectRenderCount(), 0);
  // Beyond the source, transparent...
  QVERIFY(readAroundMiddle(LEFT_COLUMN, MIDDLE_ROW, 1.0).x() < 0);
  CHECK_PIXEL(image, LEFT_COLUMN, MIDDLE_ROW, QColor(0, 0, 0));

  // ...or what GL_TEXTURE_WRAP says, beyond the edges of the source.
  layer.takeEffect(around->getId());
  layer.insertEffect(0, Effect::ptr(new IsfEffect(
      imageKeysShader(LEFT_BODY, QByteArray(AROUND_KEYS) + R"(, "GL_TEXTURE_WRAP": "CLAMP_TO_EDGE")"))));
  image = drawLayer(layer, *source, vertices);
  CHECK_POINT(image, LEFT_COLUMN, MIDDLE_ROW, QPointF(0, readAroundMiddle(LEFT_COLUMN, MIDDLE_ROW, 1.0).y()));
}

void TestEffects::layerEffectsReadTheSourceAroundThePartAtEveryRank()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  QSharedPointer<IsfGenerator> source = positionGenerator();
  TextureLayer layer(source, makeQuad(), makeQuad(MIDDLE));
  const QVector<TexturedVertex> vertices = partVertices(EffectRenderer::layerPart(MIDDLE, source->getRect()));
  Effect::ptr around(new IsfEffect(imageKeysShader(LEFT_BODY, AROUND_KEYS)));
  layer.insertEffect(0, Effect::ptr(new IsfEffect(effectShader(IDENTITY_BODY))));
  layer.insertEffect(1, around);
  FrameCounter::advance();

  // Last, drawn with the shape: it reads the image of the first effect, which covers the whole
  // source, at its size.
  QImage image = drawLayer(layer, *source, vertices);
  CHECK_POINT(image, RIGHT_COLUMN, MIDDLE_ROW, readAroundMiddle(RIGHT_COLUMN, MIDDLE_ROW, 1.0));
  CHECK_PIXEL(image, LEFT_COLUMN, MIDDLE_ROW, QColor(0, 0, 0));
  QCOMPARE(layer.effectRenderCount(), 1);
  QCOMPARE(layer.effectImageSize(), QSize(SIZE, SIZE));

  // First, in the image of the effects: the same.
  QVERIFY(layer.moveEffect(around->getId(), 0));
  image = drawLayer(layer, *source, vertices);
  CHECK_POINT(image, RIGHT_COLUMN, MIDDLE_ROW, readAroundMiddle(RIGHT_COLUMN, MIDDLE_ROW, 1.0));
  CHECK_PIXEL(image, LEFT_COLUMN, MIDDLE_ROW, QColor(0, 0, 0));
  QCOMPARE(layer.effectImageSize(), QSize(SIZE, SIZE));
}

void TestEffects::othersLeaveTheSourceAroundThePartAsItIs()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  QSharedPointer<IsfGenerator> source = positionGenerator();
  TextureLayer layer(source, makeQuad(), makeQuad(MIDDLE));
  const QVector<TexturedVertex> vertices = partVertices(EffectRenderer::layerPart(MIDDLE, source->getRect()));
  Effect::ptr invert(new IsfEffect(effectShader(INVERT_BODY)));
  Effect::ptr around(new IsfEffect(imageKeysShader(HALF_LEFT_BODY, AROUND_KEYS)));
  layer.insertEffect(0, invert);
  layer.insertEffect(1, around);
  FrameCounter::advance();

  // Half a width of the part to the left: from the right, inside the part, inverted; from the
  // left, outside it, as it is.
  QImage image = drawLayer(layer, *source, vertices);
  const QPointF inside = readAroundMiddle(RIGHT_COLUMN, MIDDLE_ROW, 0.5);
  QVERIFY(inside.x() > 0.25);
  CHECK_PIXEL(image, RIGHT_COLUMN, MIDDLE_ROW,
              QColor::fromRgbF(float(1.0 - inside.x()), float(1.0 - inside.y()), 1.0f));
  const QPointF outside = readAroundMiddle(LEFT_COLUMN, MIDDLE_ROW, 0.5);
  QVERIFY(outside.x() < 0.25);
  CHECK_POINT(image, LEFT_COLUMN, MIDDLE_ROW, outside);

  // The other way round, all that the layer shows is inverted.
  QVERIFY(layer.moveEffect(around->getId(), 0));
  image = drawLayer(layer, *source, vertices);
  CHECK_PIXEL(image, LEFT_COLUMN, MIDDLE_ROW,
              QColor::fromRgbF(float(1.0 - outside.x()), float(1.0 - outside.y()), 1.0f));

  // Without an effect that reads around the part, the image is that of the part only.
  layer.takeEffect(around->getId());
  layer.insertEffect(1, Effect::ptr(new IsfEffect(effectShader(IDENTITY_BODY))));
  drawLayer(layer, *source, vertices);
  QCOMPARE(layer.effectImageSize(), QSize(SIZE / 2, SIZE / 2));
}

void TestEffects::extentChangesNothingOnASource()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  const QImage plain =
      positionImages(Effect::ptr(new IsfEffect(imageKeysShader(HALF_LEFT_BODY, QByteArray())))).onSource;
  const QImage around =
      positionImages(Effect::ptr(new IsfEffect(imageKeysShader(HALF_LEFT_BODY, AROUND_KEYS)))).onSource;
  for (int column : { LEFT_COLUMN, RIGHT_COLUMN })
    QCOMPARE(around.pixelColor(column, MIDDLE_ROW), plain.pixelColor(column, MIDDLE_ROW));
}

void TestEffects::everyWrapBuilds()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  for (int wrap = IsfShader::ClampToBorder; wrap <= IsfShader::MirroredRepeat; wrap++)
  {
    const IsfEffect::ShaderPtr shader =
        imageKeysShader(HALF_LEFT_BODY, QByteArray(R"(, "GL_TEXTURE_WRAP": ")") + WRAP_NAMES[wrap] + "\"");
    QVERIFY2(shader->isValid(), qPrintable(shader->error()));
    // On a source and on a layer, of an RGBA image and of the planes of a video: each a program
    // of its own.
    QSet<QString> keys;
    for (EffectRenderer::Place place : { EffectRenderer::OnSource, EffectRenderer::OnLayer })
      for (bool yuv : { false, true })
      {
        const QString vertex = place == EffectRenderer::OnSource ? EffectRenderer::sourceVertexShader()
                                                                 : QString::fromLatin1(LAYER_VERTEX_SHADER);
        QScopedPointer<QOpenGLShaderProgram> program(
            EffectRenderer::buildProgram(vertex, EffectRenderer::fragmentShader(*shader, place, yuv), "wrap"));
        QVERIFY2(program, WRAP_NAMES[wrap]);
        keys.insert(EffectRenderer::programKey(*shader, place, yuv));
      }
    QCOMPARE(keys.size(), 4);
  }
  const IsfEffect::ShaderPtr border = imageKeysShader(HALF_LEFT_BODY, QByteArray());
  const IsfEffect::ShaderPtr repeat = imageKeysShader(HALF_LEFT_BODY, R"(, "GL_TEXTURE_WRAP": "REPEAT")");
  QVERIFY(EffectRenderer::programKey(*border, EffectRenderer::OnSource, false) !=
          EffectRenderer::programKey(*repeat, EffectRenderer::OnSource, false));
}

void TestEffects::layerEffectAlphaThenOpacity()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  IsfEffect half(effectShader("void main() { gl_FragColor = vec4(1.0, 1.0, 1.0, 0.5); }\n"));
  const LayerEffectDrawing drawing = quarterEffect(&half);

  // Half transparent, then half opaque: a quarter of white over black.
  const int quarter = qRound(FULL * 0.25);
  CHECK_PIXEL(draw(quarterVertices(), &drawing, 0.5f), SIZE / 2, SIZE / 2, QColor(quarter, quarter, quarter));
}

void TestEffects::layerEffectThenBlendMode()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  // The effect gives (0.8, 0.4, 0.2), half transparent; in Multiply over grey, the layer is
  // multiplied with the grey, then dosed by its transparency.
  IsfEffect tint(effectShader("void main() { gl_FragColor = vec4(0.8, 0.4, 0.2, 0.5); }\n"));
  const LayerEffectDrawing drawing = quarterEffect(&tint);
  const QColor grey(128, 128, 128);
  const double g = grey.redF();
  const double alpha = 0.5;
  auto channel = [&](double layer) { return qRound(FULL * (g + (g * layer - g) * alpha)); };
  CHECK_PIXEL(draw(quarterVertices(), &drawing, 1.0f, nullptr, BlendMode::Multiply, grey), SIZE / 2, SIZE / 2,
              QColor(channel(0.8), channel(0.4), channel(0.2)));
}

void TestEffects::layerEffectMixesWithTheImage()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  IsfEffect invert(effectShader(INVERT_BODY));
  const LayerEffectDrawing drawing = quarterEffect(&invert);

  // The white texel: inverted at full mix, as it is at no mix, grey half way.
  CHECK_PIXEL(draw(quarterVertices(), &drawing), SIZE / 2, SIZE / 2, QColor(0, 0, 0));
  invert.setMix(0.0);
  CHECK_PIXEL(draw(quarterVertices(), &drawing), SIZE / 2, SIZE / 2, TEXELS[3]);
  invert.setMix(0.5);
  const int half = qRound(FULL * 0.5);
  CHECK_PIXEL(draw(quarterVertices(), &drawing), SIZE / 2, SIZE / 2, QColor(half, half, half));
}

void TestEffects::mixLeavesNoDarkFringe()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  // An effect that makes everything transparent, as a key would.
  IsfEffect clear(effectShader("void main() { gl_FragColor = vec4(0.0); }\n"));
  clear.setMix(0.5);
  const LayerEffectDrawing drawing = quarterEffect(&clear);

  // Half way: white, half transparent, over black. Mixing the colours without their alpha
  // would also darken the white and give a quarter.
  const int half = qRound(FULL * 0.5);
  CHECK_PIXEL(draw(quarterVertices(), &drawing), SIZE / 2, SIZE / 2, QColor(half, half, half));
}

void TestEffects::layerEffectWithScreenPositionIsLeftOut()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  IsfEffect screen(effectShader("void main() { gl_FragColor = vec4(gl_FragCoord.xy, 0.0, 1.0); }\n"));
  QVERIFY(screen.canDrawOnSource());
  QVERIFY(!screen.canDrawOnLayer());
  const LayerEffectDrawing drawing = quarterEffect(&screen);

  // Drawn as without the effect.
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("cannot be drawn on a layer"));
  CHECK_PIXEL(draw(quarterVertices(), &drawing), SIZE / 2, SIZE / 2, TEXELS[3]);
}

void TestEffects::brokenLayerEffectIsLeftOut()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  const QByteArray body = "void main() { gl_FragColor = no_such_thing; }\n";
  IsfEffect broken(IsfEffect::ShaderPtr(new IsfShader(IsfShader::fromText(
      "/*{ \"INPUTS\": [ { \"NAME\": \"inputImage\", \"TYPE\": \"image\" } ] }*/\n" + body,
      "test.effects:broken.fs", "broken.fs"))));
  const LayerEffectDrawing drawing = quarterEffect(&broken);

  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("cannot be drawn: its shader does not build"));
  CHECK_PIXEL(draw(quarterVertices(), &drawing), SIZE / 2, SIZE / 2, TEXELS[3]);
  // Once: the failure is remembered.
  CHECK_PIXEL(draw(quarterVertices(), &drawing), SIZE / 2, SIZE / 2, TEXELS[3]);
}

void TestEffects::sourceEffectIsDrawnOncePerFrame()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  ColorGenerator red{QColor(Qt::red)};
  red.setResolution(SIZE);
  red.play();
  Effect::ptr effect(EffectTypeRegistry::instance().create(COLOR_ADJUSTMENT, NULL_UID));
  red.insertEffect(0, effect);

  // Three shapes in one frame: one drawing of the effect.
  FrameCounter::advance();
  for (int shape = 0; shape < 3; shape++)
    red.updateShown();
  QCOMPARE(red.effectRenderCount(), 1);
  QVERIFY(red.shownIsBottomUp());
  QVERIFY(!red.shownYuv());
  CHECK_PIXEL(shownImage(red), SIZE / 2, SIZE / 2, QColor(FULL, 0, 0));

  // A setting of the effect draws it again, in the same frame.
  QVERIFY(red.settings()->find(QString("effect/%1/saturation").arg(effect->getId()))->setValue(0.0));
  red.updateShown();
  red.updateShown();
  QCOMPARE(red.effectRenderCount(), 2);
  CHECK_PIXEL(shownImage(red), SIZE / 2, SIZE / 2, QColor(RED_LUMA, RED_LUMA, RED_LUMA));
  // The generator itself was not drawn again.
  QCOMPARE(red.renderCount(), 1);

  // A still source in a new frame: nothing to draw.
  FrameCounter::advance();
  red.updateShown();
  QCOMPARE(red.effectRenderCount(), 2);

  // Its colour changes: the next frame draws both.
  QVERIFY(red.settings()->find("color")->setValue(QColor(Qt::green)));
  FrameCounter::advance();
  red.updateShown();
  QCOMPARE(red.effectRenderCount(), 3);
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
}

void TestEffects::sourceEffectOffShowsTheSource()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  ColorGenerator red{QColor(Qt::red)};
  red.setResolution(SIZE);
  Effect::ptr effect(EffectTypeRegistry::instance().create(COLOR_ADJUSTMENT, NULL_UID));
  QVERIFY(effect->settings()->find("saturation")->setValue(0.0));
  red.insertEffect(0, effect);
  FrameCounter::advance();
  red.updateShown();
  QCOMPARE(red.effectRenderCount(), 1);

  // Off: the image of the source, without drawing the effect.
  effect->setEnabled(false);
  red.updateShown();
  QCOMPARE(red.effectRenderCount(), 1);
  CHECK_PIXEL(shownImage(red), SIZE / 2, SIZE / 2, QColor(FULL, 0, 0));

  // An effect of a type this version does not know is not drawn either.
  red.takeEffect(effect->getId());
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Keeping the effect"));
  Effect::ptr pending(Effect::fromJson(QJsonObject { { "className", "test.missing:blur.fs" } }));
  red.insertEffect(0, pending);
  red.updateShown();
  CHECK_PIXEL(shownImage(red), SIZE / 2, SIZE / 2, QColor(FULL, 0, 0));
}

void TestEffects::sourceEffectAtNoMixIsNotDrawn()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  ColorGenerator red{QColor(Qt::red)};
  red.setResolution(SIZE);
  Effect::ptr effect(EffectTypeRegistry::instance().create(COLOR_ADJUSTMENT, NULL_UID));
  QVERIFY(effect->settings()->find("saturation")->setValue(0.0));
  red.insertEffect(0, effect);

  // Half way: between red and its grey.
  effect->setMix(0.5);
  FrameCounter::advance();
  red.updateShown();
  QCOMPARE(red.effectRenderCount(), 1);
  CHECK_PIXEL(shownImage(red), SIZE / 2, SIZE / 2, QColor((FULL + RED_LUMA) / 2, RED_LUMA / 2, RED_LUMA / 2));

  // No mix: the image of the source, without drawing the effect.
  effect->setMix(0.0);
  red.updateShown();
  QCOMPARE(red.effectRenderCount(), 1);
  CHECK_PIXEL(shownImage(red), SIZE / 2, SIZE / 2, QColor(FULL, 0, 0));
}

void TestEffects::sourceEffectsApplyInOrder()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  // Red moved along gives blue, of which no red is kept: black. The other way, red stays red,
  // then becomes blue.
  ColorGenerator red{QColor(Qt::red)};
  red.setResolution(SIZE);
  Effect::ptr rotate(new IsfEffect(effectShader(ROTATE_BODY)));
  Effect::ptr keepRed(new IsfEffect(effectShader(KEEP_RED_BODY)));
  red.insertEffect(0, rotate);
  red.insertEffect(1, keepRed);
  FrameCounter::advance();
  red.updateShown();
  QCOMPARE(red.effectRenderCount(), 1);
  QCOMPARE(red.effectPassCount(), 2);
  CHECK_PIXEL(shownImage(red), SIZE / 2, SIZE / 2, QColor(0, 0, 0));

  // Moved: drawn again in the same frame, in the new order.
  QVERIFY(red.moveEffect(keepRed->getId(), 0));
  red.updateShown();
  QCOMPARE(red.effectRenderCount(), 2);
  CHECK_PIXEL(shownImage(red), SIZE / 2, SIZE / 2, QColor(0, 0, FULL));

  // The mix of the second mixes with what the first gave, not with the source: half of blue.
  QVERIFY(red.moveEffect(keepRed->getId(), 1));
  keepRed->setMix(0.5);
  red.updateShown();
  CHECK_PIXEL(shownImage(red), SIZE / 2, SIZE / 2, QColor(0, 0, HALF));
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
}

void TestEffects::sourceEffectsKeepTheImageUpright()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  IsfGenerator source(IsfGenerator::ShaderPtr(
      new IsfShader(IsfShader::fromText(POSITION_GENERATOR, "test.effects:position.fs", "position.fs"))));
  source.setResolution(SIZE);
  Effect::ptr flip(new IsfEffect(effectShader(FLIP_X_BODY)));
  Effect::ptr identity(new IsfEffect(effectShader(IDENTITY_BODY)));
  source.insertEffect(0, flip);
  source.insertEffect(1, identity);
  FrameCounter::advance();
  source.updateShown();

  // Mirrored from left to right once, through the working image, and not upside down.
  const QImage image = shownImage(source).convertToFormat(QImage::Format_ARGB32);
  const double pixel = 1.0 / SIZE;
  CHECK_POINT(image, 0, 0, QPointF(1.0 - pixel / 2, pixel / 2));
  CHECK_POINT(image, SIZE - 1, SIZE - 1, QPointF(pixel / 2, 1.0 - pixel / 2));

  // Twice: as it was.
  Effect::ptr again(new IsfEffect(effectShader(FLIP_X_BODY)));
  source.insertEffect(2, again);
  source.updateShown();
  const QImage twice = shownImage(source).convertToFormat(QImage::Format_ARGB32);
  CHECK_POINT(twice, 0, 0, QPointF(pixel / 2, pixel / 2));
  CHECK_POINT(twice, SIZE - 1, SIZE - 1, QPointF(1.0 - pixel / 2, 1.0 - pixel / 2));
}

void TestEffects::sourceEffectOffInTheStackDrawsNoPass()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  ColorGenerator red{QColor(Qt::red)};
  red.setResolution(SIZE);
  Effect::ptr rotate(new IsfEffect(effectShader(ROTATE_BODY)));
  Effect::ptr keepRed(new IsfEffect(effectShader(KEEP_RED_BODY)));
  Effect::ptr again(new IsfEffect(effectShader(ROTATE_BODY)));
  red.insertEffect(0, rotate);
  red.insertEffect(1, keepRed);
  red.insertEffect(2, again);

  // The one in the middle off, then at no mix: two passes, red moved along twice gives green.
  keepRed->setEnabled(false);
  FrameCounter::advance();
  red.updateShown();
  QCOMPARE(red.effectPassCount(), 2);
  CHECK_PIXEL(shownImage(red), SIZE / 2, SIZE / 2, QColor(0, FULL, 0));
  keepRed->setEnabled(true);
  keepRed->setMix(0.0);
  red.updateShown();
  QCOMPARE(red.effectPassCount(), 4);
  CHECK_PIXEL(shownImage(red), SIZE / 2, SIZE / 2, QColor(0, FULL, 0));

  // A shader that does not build is left out too, with a warning.
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("cannot be drawn: its shader does not build"));
  Effect::ptr broken(new IsfEffect(effectShader("void main() { gl_FragColor = nothing; }\n")));
  red.insertEffect(1, broken);
  red.updateShown();
  QCOMPARE(red.effectPassCount(), 6);
  CHECK_PIXEL(shownImage(red), SIZE / 2, SIZE / 2, QColor(0, FULL, 0));
}

void TestEffects::sourceStackDoesNotGrowItsMemory()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  ColorGenerator red{QColor(Qt::red)};
  red.setResolution(SIZE);
  for (int i = 0; i < 2; i++)
    red.insertEffect(i, Effect::ptr(new IsfEffect(effectShader(ROTATE_BODY))));
  // A few frames of a changing colour, so that every texture that takes turns is drawn into.
  const int frames = 3;
  int step = 0;
  for (int frame = 0; frame < frames; frame++, step++)
  {
    QVERIFY(red.settings()->find("color")->setValue(step % 2 ? QColor(Qt::red) : QColor(Qt::green)));
    FrameCounter::advance();
    red.updateShown();
  }
  const int withTwo = red.effectTextureCount();
  QVERIFY(withTwo > 0);

  for (int i = 2; i < 4; i++)
    red.insertEffect(i, Effect::ptr(new IsfEffect(effectShader(ROTATE_BODY))));
  for (int frame = 0; frame < frames; frame++, step++)
  {
    QVERIFY(red.settings()->find("color")->setValue(step % 2 ? QColor(Qt::red) : QColor(Qt::green)));
    FrameCounter::advance();
    red.updateShown();
  }
  QCOMPARE(red.effectTextureCount(), withTwo);
  QCOMPARE(red.effectRenderCount(), 2 * frames);
}

void TestEffects::colorAdjustmentSetsLevelsAndChannels()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  // 80 %, 40 % and 20 %.
  const QColor color(204, 102, 51);

  // At its defaults, the image as it is: a project of an earlier version looks the same.
  CHECK_SHIPPED_EFFECT(COLOR_ADJUSTMENT, color, QVariantMap(), color);

  // From 20 % to 60 %, stretched to the whole range.
  const QVariantMap points { { "black_point", 0.2 }, { "white_point", 0.6 } };
  CHECK_SHIPPED_EFFECT(COLOR_ADJUSTMENT, color, points, QColor(FULL, 128, 0));

  // Then brought from 20 % to 60 %.
  QVariantMap output = points;
  output.insert("output_black", 0.2);
  output.insert("output_white", 0.6);
  CHECK_SHIPPED_EFFECT(COLOR_ADJUSTMENT, color, output, QColor(153, 102, 51));

  // A gamma of 2: the square root, which lightens the middle tones.
  CHECK_SHIPPED_EFFECT(COLOR_ADJUSTMENT, color, QVariantMap({ { "gamma", 2.0 } }),
                       QColor(qRound(FULL * qSqrt(0.8)), qRound(FULL * qSqrt(0.4)), qRound(FULL * qSqrt(0.2))));

  // The black point on the white point: no division by 0, everything above it is white.
  CHECK_SHIPPED_EFFECT(COLOR_ADJUSTMENT, color, QVariantMap({ { "black_point", 0.5 }, { "white_point", 0.5 } }),
                       QColor(FULL, 0, 0));

  // Half the red, twice the green, no blue.
  CHECK_SHIPPED_EFFECT(COLOR_ADJUSTMENT, color, QVariantMap({ { "red", 0.5 }, { "green", 2.0 }, { "blue", 0.0 } }),
                       QColor(102, 204, 0));
}

void TestEffects::effectsAreSortedByFamily()
{
  // Kinds of effects of a family of no shipped effect, of a shipped family and of none.
  auto addType = [](const QString& id, const QString& name, const QString& family) {
    EffectTypeInfo info;
    info.id = id;
    info.name = [name]() { return name; };
    info.family = family;
    EffectTypeRegistry::instance().add(info);
  };
  addType("test.family:zebra.fs", "Zebra", "Animals");
  addType("test.family:aardvark.fs", "Aardvark", "Animals");
  addType("test.family:spin.fs", "Spin", "Geometry");
  addType("test.family:loose.fs", "Loose", QString());

  QStringList families;
  QStringList color;
  QStringList animals;
  for (const EffectFamily& family : EffectTypeRegistry::instance().families())
  {
    families << family.id;
    for (const EffectTypeInfo* type : family.types)
    {
      if (family.id == "Color")
        color << type->name();
      if (family.id == "Animals")
        animals << type->name();
    }
  }
  EffectTypeRegistry::instance().remove("test.family:zebra.fs");
  EffectTypeRegistry::instance().remove("test.family:aardvark.fs");
  EffectTypeRegistry::instance().remove("test.family:spin.fs");
  EffectTypeRegistry::instance().remove("test.family:loose.fs");

  // The shipped families in their order, then the others, then the effects without family.
  QCOMPARE(families, QStringList({ "Color", "Keying", "Geometry", "Stylize", "Animals", QString() }));
  QCOMPARE(color, QStringList({ "Color Adjustment", "Colorize", "Invert", "Posterize", "Threshold" }));
  QCOMPARE(animals, QStringList({ "Aardvark", "Zebra" }));
}

void TestEffects::shippedEffectsAtNoMixShowTheImage_data()
{
  addShippedEffectRows();
}

void TestEffects::shippedEffectsAtNoMixShowTheImage()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  QFETCH(QString, type);
  const QColor color(204, 102, 51);
  const EffectColors colors = shippedEffectColors(qPrintable(type), color, QVariantMap(), 0.0);
  CHECK_COLOR(colors.onSource, color);
  CHECK_COLOR(colors.onLayer, color);
}

void TestEffects::invertInvertsTheColors()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  // 80 %, 40 % and 20 %.
  const QColor color(204, 102, 51);
  CHECK_SHIPPED_EFFECT(INVERT, color, QVariantMap(), QColor(51, 153, 204));

  // Only what is at least half light: the red.
  CHECK_SHIPPED_EFFECT(INVERT, color, QVariantMap({ { "threshold", 0.5 } }), QColor(51, 102, 51));

  // Only the blue.
  CHECK_SHIPPED_EFFECT(INVERT, color, QVariantMap({ { "red", false }, { "green", false } }), QColor(204, 102, 204));

  // The colours kept: the same shift on each channel turns the brightness around.
  const double luma = 0.2126 * 0.8 + 0.7152 * 0.4 + 0.0722 * 0.2;
  const double shift = 1.0 - 2.0 * luma;
  CHECK_SHIPPED_EFFECT(INVERT, color, QVariantMap({ { "keep_colors", true } }),
                       QColor(qRound(FULL * (0.8 + shift)), qRound(FULL * (0.4 + shift)), qRound(FULL * (0.2 + shift))));
  // Darker than the threshold: as it is.
  CHECK_SHIPPED_EFFECT(INVERT, color, QVariantMap({ { "keep_colors", true }, { "threshold", 0.5 } }), color);
}

void TestEffects::colorWithEffectIsReadAtItsNearestPixel()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  // The image of the effect of a colour keeps its sharp edges, as the colour does.
  ColorGenerator source{QColor(Qt::red)};
  source.insertEffect(0, shippedEffect(INVERT, QVariantMap()));
  FrameCounter::advance();
  source.updateShown();
  source.bindShown();
  GLint magnifying = 0;
  glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, &magnifying);
  source.releaseShown();
  QCOMPARE(magnifying, GLint(GL_NEAREST));
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
}

void TestEffects::colorizeMixesTwoColors()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  // Black and white take the two colours, by default a dark red and a warm white.
  CHECK_SHIPPED_EFFECT(COLORIZE, QColor(Qt::black), QVariantMap(), QColor(77, 0, 0));
  CHECK_SHIPPED_EFFECT(COLORIZE, QColor(Qt::white), QVariantMap(), QColor(FULL, 230, 204));

  // 80 %, 40 % and 20 %: between the two by its luminance, its maximum or its mean.
  const QColor color(204, 102, 51);
  const QVariantMap blackToWhite { { "dark_color", QColor(Qt::black) }, { "light_color", QColor(Qt::white) } };
  const int luma = qRound(FULL * (0.2126 * 0.8 + 0.7152 * 0.4 + 0.0722 * 0.2));
  CHECK_SHIPPED_EFFECT(COLORIZE, color, blackToWhite, QColor(luma, luma, luma));
  QVariantMap maximum = blackToWhite;
  maximum.insert("tone_from", "maximum");
  CHECK_SHIPPED_EFFECT(COLORIZE, color, maximum, QColor(204, 204, 204));
  QVariantMap average = blackToWhite;
  average.insert("tone_from", "average");
  CHECK_SHIPPED_EFFECT(COLORIZE, color, average, QColor(119, 119, 119));

  // A transparent dark colour: black disappears, on the source as on the layer over black.
  const QVariantMap clearDark { { "dark_color", QColor(0, 0, 0, 0) }, { "light_color", QColor(Qt::white) } };
  const EffectColors cleared = shippedEffectColors(COLORIZE, QColor(Qt::black), clearDark);
  QCOMPARE(cleared.onSource.alpha(), 0);
  CHECK_COLOR(cleared.onLayer, QColor(Qt::black));
  // Half way, the white is half transparent but stays white: no grey fringe.
  const EffectColors half = shippedEffectColors(COLORIZE, QColor(128, 128, 128), clearDark);
  QVERIFY(qAbs(half.onSource.alpha() - 128) <= TOLERANCE);
  CHECK_COLOR(half.onSource, QColor(Qt::white));
}

void TestEffects::thresholdSplitsTheImage()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  // 80 %, 40 % and 20 %: its luminance, 47 %, is below the threshold of 50 %; its red above.
  const QColor color(204, 102, 51);
  CHECK_SHIPPED_EFFECT(THRESHOLD, color, QVariantMap(), QColor(Qt::black));
  CHECK_SHIPPED_EFFECT(THRESHOLD, QColor(140, 140, 140), QVariantMap(), QColor(Qt::white));
  CHECK_SHIPPED_EFFECT(THRESHOLD, color, QVariantMap({ { "channel", "red" } }), QColor(Qt::white));
  CHECK_SHIPPED_EFFECT(THRESHOLD, color, QVariantMap({ { "channel", "maximum" } }), QColor(Qt::white));
  CHECK_SHIPPED_EFFECT(THRESHOLD, color, QVariantMap({ { "channel", "green" } }), QColor(Qt::black));

  // Its own colours.
  CHECK_SHIPPED_EFFECT(THRESHOLD, color,
                       QVariantMap({ { "dark_color", QColor(Qt::red) }, { "light_color", QColor(Qt::blue) } }),
                       QColor(Qt::red));

  // Soft: middle grey on the threshold is half way.
  CHECK_SHIPPED_EFFECT(THRESHOLD, QColor(128, 128, 128), QVariantMap({ { "softness", 0.4 } }),
                       QColor(128, 128, 128));

  // A transparent side: on the source the image is see-through there, on a layer over black,
  // black shows.
  const EffectColors dark = shippedEffectColors(THRESHOLD, color, QVariantMap({ { "transparent", "dark" } }));
  QCOMPARE(dark.onSource.alpha(), 0);
  CHECK_COLOR(dark.onLayer, QColor(Qt::black));
  const EffectColors light = shippedEffectColors(THRESHOLD, QColor(Qt::white),
                                                 QVariantMap({ { "transparent", "light" } }));
  QCOMPARE(light.onSource.alpha(), 0);
  const EffectColors kept = shippedEffectColors(THRESHOLD, QColor(Qt::white), QVariantMap({ { "transparent", "dark" } }));
  QCOMPARE(kept.onSource.alpha(), FULL);
  CHECK_COLOR(kept.onSource, QColor(Qt::white));
}

void TestEffects::posterizeMakesBands()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  // 80 %, 40 % and 20 %, in four bands of the same width: the fourth, the second and the first,
  // whose levels are 100 %, 33 % and 0 %.
  const QColor color(204, 102, 51);
  CHECK_SHIPPED_EFFECT(POSTERIZE, color, QVariantMap(), QColor(FULL, 85, 0));
  CHECK_SHIPPED_EFFECT(POSTERIZE, color, QVariantMap({ { "levels", 2 } }), QColor(FULL, 0, 0));
  CHECK_SHIPPED_EFFECT(POSTERIZE, QColor(Qt::white), QVariantMap(), QColor(Qt::white));
  CHECK_SHIPPED_EFFECT(POSTERIZE, QColor(Qt::black), QVariantMap(), QColor(Qt::black));

  // Only the brightness: 80 % goes up to 100 %, the colour stays.
  CHECK_SHIPPED_EFFECT(POSTERIZE, color, QVariantMap({ { "levels", 2 }, { "brightness_only", true } }),
                       QColor(FULL, 128, 64));

  // Fully soft: no bands, middle grey stays near middle grey.
  CHECK_SHIPPED_EFFECT(POSTERIZE, QColor(128, 128, 128), QVariantMap({ { "levels", 2 }, { "softness", 1.0 } }),
                       QColor(128, 128, 128));

  // Dithered: middle grey in two levels is a pattern of black and white, half of each.
  ColorGenerator grey{QColor(128, 128, 128)};
  grey.setResolution(SIZE);
  Effect::ptr effect(EffectTypeRegistry::instance().create(POSTERIZE, NULL_UID));
  QVERIFY(effect->settings()->find("levels")->setValue(2));
  QVERIFY(effect->settings()->find("dithering")->setValue(1.0));
  grey.insertEffect(0, effect);
  FrameCounter::advance();
  grey.updateShown();
  const QImage image = shownImage(grey);
  const int side = 4;
  int whites = 0;
  for (int y = 0; y < side; y++)
    for (int x = 0; x < side; x++)
    {
      const int red = image.pixelColor(x, y).red();
      QVERIFY2(red == 0 || red == FULL, qPrintable(QString::number(red)));
      if (red == FULL)
        whites++;
    }
  QCOMPARE(whites, side * side / 2);
}

void TestEffects::lumaKeyMakesTheDarkTransparent()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  // Black disappears: on the source it is see-through, on a layer over black, black shows.
  const EffectColors black = shippedEffectColors(LUMA_KEY, QColor(Qt::black), QVariantMap());
  QCOMPARE(black.onSource.alpha(), 0);
  CHECK_COLOR(black.onLayer, QColor(Qt::black));
  // White stays.
  const EffectColors white = shippedEffectColors(LUMA_KEY, QColor(Qt::white), QVariantMap());
  QCOMPARE(white.onSource.alpha(), FULL);
  CHECK_COLOR(white.onLayer, QColor(Qt::white));

  // A grey of 20 %, half way between the thresholds of 10 % and 30 %: half transparent, its
  // colour kept.
  const EffectColors grey = shippedEffectColors(LUMA_KEY, QColor(51, 51, 51), QVariantMap());
  QVERIFY2(qAbs(grey.onSource.alpha() - 128) <= TOLERANCE, qPrintable(colorText(grey.onSource)));
  CHECK_COLOR(grey.onSource, QColor(51, 51, 51));
  CHECK_COLOR(grey.onLayer, QColor(26, 26, 26));

  // Inverted: the light disappears.
  QCOMPARE(shippedEffectColors(LUMA_KEY, QColor(Qt::white), QVariantMap({ { "invert", true } })).onSource.alpha(), 0);
  QCOMPARE(shippedEffectColors(LUMA_KEY, QColor(Qt::black), QVariantMap({ { "invert", true } })).onSource.alpha(),
           FULL);

  // Pure blue is dark to the eye, but full in its own channel.
  QCOMPARE(shippedEffectColors(LUMA_KEY, QColor(Qt::blue), QVariantMap()).onSource.alpha(), 0);
  QCOMPARE(shippedEffectColors(LUMA_KEY, QColor(Qt::blue), QVariantMap({ { "channel", "blue" } })).onSource.alpha(),
           FULL);

  // Thresholds that cross: a sharp edge at the low one.
  const QVariantMap crossed { { "low_threshold", 0.5 }, { "high_threshold", 0.2 } };
  QCOMPARE(shippedEffectColors(LUMA_KEY, QColor(115, 115, 115), crossed).onSource.alpha(), 0);
  QCOMPARE(shippedEffectColors(LUMA_KEY, QColor(140, 140, 140), crossed).onSource.alpha(), FULL);
}

void TestEffects::kaleidoscopeRepeatsASlice()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  // The centre of the image falls between the pixels 31 and 32. The pixel (44, 39) is 12.5
  // pixels right of it and 7.5 down, about 30° clockwise from the right; (50, 20) is above it.
  const int x = 44;
  const int y = 39;
  const int highX = 50;
  const int highY = 20;
  const double distance = qSqrt(12.5 * 12.5 + 7.5 * 7.5) / SIZE;

  const EffectImages six = positionImages(KALEIDOSCOPE, QVariantMap());
  QVERIFY2(!six.onSource.isNull() && !six.onLayer.isNull(), "The effect is not drawn");
  for (const QImage& image : { six.onSource, six.onLayer })
  {
    // In the middle of a segment of six, the image is read straight right of the centre.
    CHECK_POINT(image, x, y, QPointF(0.5 + distance, 0.5));
    // Each slice beside its mirror image: the same above and below the line through the centre.
    CHECK_SAME_PIXELS(image, x, y, x, SIZE - 1 - y);
    CHECK_SAME_PIXELS(image, highX, highY, highX, SIZE - 1 - highY);
  }

  // Four segments: the same a quarter turn away.
  const EffectImages four = positionImages(KALEIDOSCOPE, QVariantMap({ { "segments", 4 } }));
  for (const QImage& image : { four.onSource, four.onLayer })
  {
    CHECK_SAME_PIXELS(image, x, y, SIZE - 1 - y, x);
    CHECK_SAME_PIXELS(image, highX, highY, SIZE - 1 - highY, highX);
  }

  // Turned by a twelfth of a turn, the pixel that was at the edge of a segment is now in its
  // middle: 30° clockwise of the right is moved to 60°.
  const EffectImages turned = positionImages(KALEIDOSCOPE, QVariantMap({ { "rotation", 30.0 } }));
  const int turnedX = 38;
  const int turnedY = 43;
  const double turnedDistance = qSqrt(6.5 * 6.5 + 11.5 * 11.5) / SIZE;
  CHECK_POINT(turned.onSource, turnedX, turnedY, QPointF(0.5 + turnedDistance, 0.5));

  // On a layer that shows the right half of the source, made small enough to read beyond its
  // edges: only that half is read, in a mirror beyond its edges, even where the image is shrunk
  // and the graphics card reads a smoothed copy of it.
  const QImage half = positionImages(KALEIDOSCOPE, QVariantMap({ { "zoom", 0.25 } }), QRectF(0.5, 0, 0.5, 1)).onLayer;
  QVERIFY(!half.isNull());
  const int step = 4;
  for (int row = 0; row < SIZE; row += step)
    for (int column = 0; column < SIZE; column += step)
      QVERIFY2(readPoint(half, column, row).x() >= 0.5 - POSITION_TOLERANCE,
               qPrintable(QString("pixel (%1, %2) shows the left half: %3").arg(column).arg(row)
                          .arg(colorText(half.pixelColor(column, row)))));

  // Read beyond its edges, the image stays opaque: nothing transparent from outside it is
  // smoothed into the pixels along the folds.
  const QImage small = positionImages(KALEIDOSCOPE, QVariantMap({ { "zoom", 0.5 } })).onSource;
  CHECK_OPAQUE(small);
}

void TestEffects::mirrorKeepsOneHalf()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  // The position of the centre of a pixel, from 0 to 1.
  auto at = [](double pixel) { return (pixel + 0.5) / SIZE; };
  const int left = 10;
  const int right = SIZE - 1 - left;
  const int top = 20;
  const int bottom = SIZE - 1 - top;

  // Left and right: the left half stays, the right half shows it in a mirror.
  const EffectImages horizontal = positionImages(MIRROR, QVariantMap());
  QVERIFY2(!horizontal.onSource.isNull() && !horizontal.onLayer.isNull(), "The effect is not drawn");
  for (const QImage& image : { horizontal.onSource, horizontal.onLayer })
  {
    CHECK_POINT(image, left, top, QPointF(at(left), at(top)));
    CHECK_POINT(image, right, top, QPointF(at(left), at(top)));
    CHECK_POINT(image, right, bottom, QPointF(at(left), at(bottom)));
  }

  // Top and bottom only: the top half stays.
  const EffectImages vertical = positionImages(MIRROR, QVariantMap({ { "horizontal", false }, { "vertical", true } }));
  for (const QImage& image : { vertical.onSource, vertical.onLayer })
  {
    CHECK_POINT(image, right, top, QPointF(at(right), at(top)));
    CHECK_POINT(image, right, bottom, QPointF(at(right), at(top)));
  }

  // From the right: the right half stays, the left half shows it in a mirror.
  const EffectImages fromRight = positionImages(MIRROR, QVariantMap({ { "from_right", true } }));
  for (const QImage& image : { fromRight.onSource, fromRight.onLayer })
  {
    CHECK_POINT(image, left, top, QPointF(at(right), at(top)));
    CHECK_POINT(image, right, top, QPointF(at(right), at(top)));
  }

  // Both, each from its own side: from the right and from the top, the top right quarter is
  // seen four times; from the left and from the bottom, the bottom left one.
  const EffectImages topRight = positionImages(MIRROR, QVariantMap({ { "vertical", true }, { "from_right", true } }));
  const EffectImages bottomLeft = positionImages(MIRROR, QVariantMap({ { "vertical", true }, { "from_bottom", true } }));
  for (const QImage& image : { topRight.onSource, topRight.onLayer })
  {
    CHECK_POINT(image, left, bottom, QPointF(at(right), at(top)));
    CHECK_POINT(image, right, top, QPointF(at(right), at(top)));
  }
  for (const QImage& image : { bottomLeft.onSource, bottomLeft.onLayer })
  {
    CHECK_POINT(image, right, top, QPointF(at(left), at(bottom)));
    CHECK_POINT(image, left, bottom, QPointF(at(left), at(bottom)));
  }

  // From the bottom alone does nothing while Vertical is off.
  const EffectImages bottomOnly = positionImages(MIRROR, QVariantMap({ { "horizontal", false }, { "from_bottom", true } }));
  CHECK_POINT(bottomOnly.onSource, right, top, QPointF(at(right), at(top)));

  // The mirror moved to a quarter of the width, at 16 pixels: what is right of it shows what is
  // left of it, and what falls beyond the left edge is read again in a mirror.
  const EffectImages moved = positionImages(MIRROR, QVariantMap({ { "center", QPointF(0.25, 0.5) } }));
  const double axis = 0.25 * SIZE;
  CHECK_POINT(moved.onSource, 20, top, QPointF((2.0 * axis - 20.5) / SIZE, at(top)));
  CHECK_POINT(moved.onSource, 60, top, QPointF(-(2.0 * axis - 60.5) / SIZE, at(top)));

  // Turned a quarter turn, the mirror between left and right lies between top and bottom.
  const EffectImages turned = positionImages(MIRROR, QVariantMap({ { "angle", 90.0 } }));
  CHECK_POINT(turned.onSource, right, bottom, QPointF(at(right), at(top)));
  CHECK_POINT(turned.onSource, right, top, QPointF(at(right), at(top)));

  // On a layer that shows the right half of the source, the mirror is in the middle of that
  // half: the right of the drawing shows the left of the part, never the left of the source.
  const QImage half = positionImages(MIRROR, QVariantMap(), QRectF(0.5, 0, 0.5, 1)).onLayer;
  CHECK_POINT(half, right, top, QPointF(0.5 + 0.5 * at(left), at(top)));
  CHECK_POINT(half, left, top, QPointF(0.5 + 0.5 * at(left), at(top)));
}

void TestEffects::seamlessReadLeavesNoSeam()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  // Three tiles across: the first border falls at 21.3 pixels, between the pixels 20 and 21,
  // which the graphics card draws together. Read plainly, the jump from the right edge of the
  // image to its left edge would read its smallest copy there, a grey, half transparent seam.
  // Each tile is read a few pixels from the edges of the image, which the copy read where the
  // image is shrunk three times calls for.
  const Effect::ptr tiles(new IsfEffect(effectShader(
      "void main() {\n"
      "  vec2 grid = isf_FragNormCoord * vec2(3.0, 1.0);\n"
      "  gl_FragColor = IMG_NORM_PIXEL_SEAMLESS(inputImage, clamp(fract(grid), 0.05, 0.95), grid);\n"
      "}\n")));
  const EffectImages images = positionImages(tiles);
  QVERIFY2(!images.onSource.isNull() && !images.onLayer.isNull(), "The effect is not drawn");
  CHECK_OPAQUE(images.onSource);
  // On each side of the seam, a tile ends with the right of the image, the next one begins
  // with its left.
  const int lastOfTile = 20;
  const double side = 0.1;
  for (const QImage& image : { images.onSource, images.onLayer })
  {
    QVERIFY2(readPoint(image, lastOfTile, SIZE / 2).x() > 1.0 - side,
             qPrintable(colorText(image.pixelColor(lastOfTile, SIZE / 2))));
    QVERIFY2(readPoint(image, lastOfTile + 1, SIZE / 2).x() < side,
             qPrintable(colorText(image.pixelColor(lastOfTile + 1, SIZE / 2))));
  }
}

void TestEffects::transformMovesScalesAndTiles()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  // The position of the centre of a pixel, from 0 to 1.
  auto at = [](double pixel) { return (pixel + 0.5) / SIZE; };
  // Pixels, from the top left.
  const int near = 10;
  const int far = 40;
  const int high = 20;
  const int corner = 2;

  // As it is, the image is not changed.
  const EffectImages same = positionImages(TRANSFORM, QVariantMap());
  QVERIFY2(!same.onSource.isNull() && !same.onLayer.isNull(), "The effect is not drawn");
  for (const QImage& image : { same.onSource, same.onLayer })
    CHECK_POINT(image, far, high, QPointF(at(far), at(high)));

  // Moved a quarter of the width to the right.
  const EffectImages moved = positionImages(TRANSFORM, QVariantMap({ { "position", QPointF(0.75, 0.5) } }));
  for (const QImage& image : { moved.onSource, moved.onLayer })
    CHECK_POINT(image, far, high, QPointF(at(far) - 0.25, at(high)));

  // Half as large around its centre: twice as far from the centre is read; nothing is seen
  // beyond its edges, until the image is repeated there.
  const QVariantMap half { { "scale", 0.5 } };
  const EffectImages smaller = positionImages(TRANSFORM, half);
  auto halved = [&](double pixel) { return 0.5 + 2.0 * (at(pixel) - 0.5); };
  for (const QImage& image : { smaller.onSource, smaller.onLayer })
    CHECK_POINT(image, far, high, QPointF(halved(far), halved(high)));
  QCOMPARE(smaller.onSource.pixelColor(corner, corner).alpha(), 0);
  CHECK_PIXEL(smaller.onLayer, corner, corner, QColor(0, 0, 0));
  QVariantMap repeated = half;
  repeated["outside"] = "repeat";
  const double wrapped = halved(corner) + 1.0;
  CHECK_POINT(positionImages(TRANSFORM, repeated).onSource, corner, corner, QPointF(wrapped, wrapped));

  // Half as wide only.
  const EffectImages narrower = positionImages(TRANSFORM, QVariantMap({ { "stretch_x", 0.5 } }));
  CHECK_POINT(narrower.onSource, far, high, QPointF(halved(far), at(high)));

  // Half as large around its top left corner, put at the top left: the top left quarter shows
  // the whole image.
  const EffectImages pivoted = positionImages(TRANSFORM, QVariantMap({ { "scale", 0.5 },
      { "pivot", QPointF(0, 0) }, { "position", QPointF(0, 0) } }));
  CHECK_POINT(pivoted.onSource, near, near, QPointF(2.0 * at(near), 2.0 * at(near)));

  // A quarter turn clockwise: up right of the centre shows what was up left of it.
  const EffectImages turned = positionImages(TRANSFORM, QVariantMap({ { "rotation", 90.0 } }));
  CHECK_POINT(turned.onSource, 50, high, QPointF((SIZE / 2 - 11.5) / SIZE, (SIZE / 2 - 18.5) / SIZE));

  // Three tiles across and two down, opaque along their seams.
  const QVariantMap grid { { "columns", 3 }, { "rows", 2 } };
  const EffectImages tiles = positionImages(TRANSFORM, grid);
  for (const QImage& image : { tiles.onSource, tiles.onLayer })
  {
    CHECK_POINT(image, near, near, QPointF(3.0 * at(near), 2.0 * at(near)));
    CHECK_POINT(image, 50, far, QPointF(3.0 * at(50) - 2.0, 2.0 * at(far) - 1.0));
  }
  CHECK_OPAQUE(tiles.onSource);

  // Every other tile in a mirror: the second column is read from right to left.
  QVariantMap mirrored = grid;
  mirrored["mirror_tiles"] = true;
  CHECK_POINT(positionImages(TRANSFORM, mirrored).onSource, 30, near,
              QPointF(2.0 - 3.0 * at(30), 2.0 * at(near)));

  // The second row slid by half a tile, as bricks.
  const EffectImages bricks = positionImages(TRANSFORM, QVariantMap({ { "columns", 2 }, { "rows", 2 },
      { "row_offset", 0.5 } }));
  CHECK_POINT(bricks.onSource, near, far, QPointF(2.0 * at(near) + 0.5, 2.0 * at(far) - 1.0));
  CHECK_OPAQUE(bricks.onSource);

  // Slanted by half a tile: half way down, the image is read a quarter further right.
  const EffectImages slanted = positionImages(TRANSFORM, QVariantMap({ { "skew", 0.5 } }));
  CHECK_POINT(slanted.onSource, near, far, QPointF(at(near) + 0.5 * at(far), at(far)));

  // On a layer that shows the right half of the source, made half as large: only that half
  // is shown, in the middle, and nothing around it.
  const QImage part = positionImages(TRANSFORM, half, QRectF(0.5, 0, 0.5, 1)).onLayer;
  CHECK_POINT(part, SIZE / 2, SIZE / 2, QPointF(0.75, at(SIZE / 2)));
  CHECK_PIXEL(part, corner, corner, QColor(0, 0, 0));
}

void TestEffects::pixelateMakesBlocks()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  // Eight blocks of 8 pixels across, eight down: every pixel of a block shows its centre.
  const QVariantMap eight { { "columns", 8 } };
  const EffectImages blocks = positionImages(PIXELATE, eight);
  QVERIFY2(!blocks.onSource.isNull() && !blocks.onLayer.isNull(), "The effect is not drawn");
  const QPointF blockCenter(12.0 / SIZE, 20.0 / SIZE);
  for (const QImage& image : { blocks.onSource, blocks.onLayer })
  {
    CHECK_POINT(image, 9, 17, blockCenter);
    CHECK_POINT(image, 14, 22, blockCenter);
    CHECK_POINT(image, 30, 50, QPointF(28.0 / SIZE, 52.0 / SIZE));
  }

  // Blocks twice as wide as tall: sixteen rows of 4 pixels.
  QVariantMap wide = eight;
  wide["block_aspect"] = 2.0;
  CHECK_POINT(positionImages(PIXELATE, wide).onSource, 10, 21, QPointF(12.0 / SIZE, 22.0 / SIZE));

  // Blocks taller than the rows that fit: 64 / 24 is 2.67 rows, cut equally at the top and the
  // bottom, so that a block is centred on the middle of the height.
  QVariantMap tall { { "columns", 2 } };
  tall["block_aspect"] = 32.0 / 24.0;
  CHECK_POINT(positionImages(PIXELATE, tall).onSource, 10, 30, QPointF(16.0 / SIZE, 32.0 / SIZE));

  // A gap of half a block, in red: the corners of a block are red, its centre shows the image.
  const QColor red(Qt::red);
  QVariantMap gapped = eight;
  gapped["gap"] = 0.5;
  gapped["gap_color"] = red;
  const QImage spaced = positionImages(PIXELATE, gapped).onSource;
  CHECK_PIXEL(spaced, 8, 16, red);
  CHECK_POINT(spaced, 12, 20, blockCenter);

  // Round blocks and diamonds touch the middle of the sides of their block: its corners are in
  // the gap colour, even without a gap; its centre shows the image.
  for (int shape : { 1, 2 })
  {
    QVariantMap shaped = eight;
    shaped["block_shape"] = shape == 1 ? "round" : "diamond";
    shaped["gap_color"] = red;
    const QImage image = positionImages(PIXELATE, shaped).onSource;
    CHECK_PIXEL(image, 8, 16, red);
    CHECK_POINT(image, 12, 20, blockCenter);
  }

  // A transparent gap lets what is behind show.
  QVariantMap clear = gapped;
  clear["gap_color"] = QColor(0, 0, 0, 0);
  QCOMPARE(positionImages(PIXELATE, clear).onSource.pixelColor(8, 16).alpha(), 0);

  // Three blocks across, whose borders fall between two pixels drawn together: no seam.
  const QImage thirds = positionImages(PIXELATE, QVariantMap({ { "columns", 3 } })).onSource;
  CHECK_OPAQUE(thirds);
  const double firstCenter = 1.0 / 6.0;
  CHECK_POINT(thirds, 20, 10, QPointF(firstCenter, firstCenter));
  CHECK_POINT(thirds, 21, 10, QPointF(0.5, firstCenter));

  // On a layer that shows the right half of the source, in four blocks across: each shows a
  // point of that half.
  const QImage part = positionImages(PIXELATE, QVariantMap({ { "columns", 4 } }), QRectF(0.5, 0, 0.5, 1)).onLayer;
  CHECK_POINT(part, 2, 2, QPointF(0.5 + 4.0 / SIZE, 4.0 / SIZE));
  CHECK_POINT(part, SIZE - 2, SIZE - 2, QPointF(1.0 - 4.0 / SIZE, 1.0 - 4.0 / SIZE));
}

void TestEffects::rgbShiftMovesTheChannels()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  // The position each channel was read at, from the colour of a pixel: red and blue the
  // horizontal one, green the vertical one.
  auto redX = [](const QImage& image, int x, int y) { return image.pixelColor(x, y).redF(); };
  auto greenY = [](const QImage& image, int x, int y) { return image.pixelColor(x, y).greenF(); };
  auto blueX = [](const QImage& image, int x, int y) { return 1.0 - image.pixelColor(x, y).blueF(); };
  auto at = [](double pixel) { return (pixel + 0.5) / SIZE; };
  const int middle = SIZE / 2;
  const double distance = 0.125;
  auto shifted = [&](const QVariantMap& settings, const QRectF& part = QRectF(0, 0, 1, 1)) {
    QVariantMap all = settings;
    all["distance"] = distance;
    Effect::ptr effect = shippedEffect(RGB_SHIFT, all);
    return positionImages(effect, part, POSITION_IN_EACH_CHANNEL_GENERATOR);
  };
#define CHECK_READ(actual, expected) \
  QVERIFY2(qAbs((actual) - (expected)) <= POSITION_TOLERANCE, \
           qPrintable(QString("read at %1, expected %2").arg(actual).arg(expected)))

  // As it is: the red moved to the right, the blue to the left, the green where it was.
  const EffectImages apart = shifted(QVariantMap());
  QVERIFY2(!apart.onSource.isNull() && !apart.onLayer.isNull(), "The effect is not drawn");
  for (const QImage& image : { apart.onSource, apart.onLayer })
  {
    CHECK_READ(redX(image, middle, middle), at(middle) - distance);
    CHECK_READ(blueX(image, middle, middle), at(middle) + distance);
    CHECK_READ(greenY(image, middle, middle), at(middle));
    QCOMPARE(image.pixelColor(middle, middle).alpha(), FULL);
  }

  // A quarter turn clockwise: the green moved down by half the distance, the others stay.
  const QImage down = shifted(QVariantMap({ { "angle", 90.0 }, { "green", 0.5 } })).onSource;
  CHECK_READ(greenY(down, middle, middle), at(middle) - 0.5 * distance);
  CHECK_READ(redX(down, middle, middle), at(middle));

  // Away from the centre: a quarter of the height to the right of it, the red moves by half
  // the distance.
  const int right = middle + SIZE / 4;
  const QImage lens = shifted(QVariantMap({ { "radial", true } })).onSource;
  CHECK_READ(redX(lens, right, middle), at(right) - 2.0 * distance * (at(right) - 0.5));
  CHECK_READ(redX(lens, middle, middle), at(middle));

  // Along the left edge, the red comes from beyond the image: nothing; the blue is still there.
  const QColor edge = apart.onSource.pixelColor(2, middle);
  QCOMPARE(edge.red(), 0);
  QVERIFY2(edge.blue() > 0 && edge.alpha() == FULL, qPrintable(colorText(edge)));

  // On a layer that shows the right half of the source: along its left edge too, the red comes
  // from beyond the part, which it does not read.
  const QImage part = shifted(QVariantMap(), QRectF(0.5, 0, 0.5, 1)).onLayer;
  QCOMPARE(part.pixelColor(2, middle).red(), 0);
  CHECK_READ(redX(part, middle, middle), 0.75 - distance);
#undef CHECK_READ
}

void TestEffects::edgesDrawTheOutlines()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  // A generator black on its left half, of a brightness on its right half: one outline, down
  // its middle, between the pixels 31 and 32.
  auto halves = [](double brightness) {
    return QString("/*{ \"INPUTS\": [] }*/\n"
                   "void main() { gl_FragColor = vec4(vec3(%1 * step(0.5, isf_FragNormCoord.x)), 1.0); }\n")
        .arg(brightness, 0, 'f', 2).toLatin1();
  };
  const QByteArray blackAndWhite = halves(1.0);
  auto edges = [&](const QVariantMap& settings, const QByteArray& generator, const QRectF& part = QRectF(0, 0, 1, 1)) {
    return positionImages(shippedEffect(EDGES, settings), part, generator.constData());
  };
  const int middle = SIZE / 2;
  const int dark = 10;
  const int light = 50;
  const QColor black(Qt::black);
  const QColor white(Qt::white);

  // As it is: a white line on black, on both sides of the outline; nothing along the edges of
  // the image.
  const EffectImages lines = edges(QVariantMap(), blackAndWhite);
  QVERIFY2(!lines.onSource.isNull() && !lines.onLayer.isNull(), "The effect is not drawn");
  for (const QImage& image : { lines.onSource, lines.onLayer })
  {
    CHECK_PIXEL(image, middle - 1, middle, white);
    CHECK_PIXEL(image, middle, middle, white);
    CHECK_PIXEL(image, dark, middle, black);
    CHECK_PIXEL(image, light, middle, black);
    CHECK_PIXEL(image, SIZE - 1, middle, black);
    CHECK_PIXEL(image, light, 0, black);
    QCOMPARE(image.pixelColor(dark, middle).alpha(), FULL);
  }

  // Half as strong: a grey line.
  CHECK_PIXEL(edges(QVariantMap({ { "strength", 0.5 } }), blackAndWhite).onSource, middle, middle,
              QColor(128, 128, 128));

  // Thicker: the line covers the pixels a few pixels away from the outline.
  const QImage thick = edges(QVariantMap({ { "thickness", 4.0 / SIZE } }), blackAndWhite).onSource;
  CHECK_PIXEL(thick, middle + 2, middle, white);
  CHECK_PIXEL(thick, middle + 5, middle, black);

  // A faint outline, from black to 20 % grey: drawn with no threshold, hidden by a threshold
  // above it.
  const QByteArray faint = halves(0.2);
  QVERIFY(edges(QVariantMap({ { "threshold", 0.0 } }), faint).onSource.pixelColor(middle, middle).red() > 0);
  CHECK_PIXEL(edges(QVariantMap({ { "threshold", 0.3 } }), faint).onSource, middle, middle, black);

  // A red line on the image.
  const QColor red(Qt::red);
  const QImage onImage = edges(QVariantMap({ { "line_color", red }, { "background", "image" } }), blackAndWhite).onSource;
  CHECK_PIXEL(onImage, middle, middle, red);
  CHECK_PIXEL(onImage, dark, middle, black);
  CHECK_PIXEL(onImage, light, middle, white);

  // Lines of the colours of the image, with nothing around them: white on the light side, black
  // on the dark side, transparent elsewhere.
  const QImage alone = edges(QVariantMap({ { "line_from", "image" }, { "background", "transparent" } }),
                             blackAndWhite).onSource;
  CHECK_PIXEL(alone, middle, middle, white);
  CHECK_PIXEL(alone, middle - 1, middle, black);
  QCOMPARE(alone.pixelColor(middle - 1, middle).alpha(), FULL);
  QCOMPARE(alone.pixelColor(dark, middle).alpha(), 0);
  QCOMPARE(alone.pixelColor(light, middle).alpha(), 0);

  // On a layer that shows only the white half: no line along the edge of the part, where the
  // black half of the source is not read.
  const QImage part = edges(QVariantMap(), blackAndWhite, QRectF(0.5, 0, 0.5, 1)).onLayer;
  CHECK_PIXEL(part, 0, middle, black);
  CHECK_PIXEL(part, 1, middle, black);
}

void TestEffects::groupTakesOnlyColorEffects_data()
{
  QTest::addColumn<QString>("type");
  QTest::addColumn<bool>("taken");
  for (const char* type : { COLOR_ADJUSTMENT, INVERT, COLORIZE, THRESHOLD, POSTERIZE, LUMA_KEY })
    QTest::newRow(type) << QString(type) << true;
  for (const char* type : { KALEIDOSCOPE, MIRROR, TRANSFORM, PIXELATE, RGB_SHIFT, EDGES })
    QTest::newRow(type) << QString(type) << false;
}

void TestEffects::groupTakesOnlyColorEffects()
{
  QFETCH(QString, type);
  QFETCH(bool, taken);
  Effect::ptr effect(EffectTypeRegistry::instance().create(type, NULL_UID));
  QVERIFY(effect);
  QVERIFY(effect->canDrawOnLayer());

  // A group gives the same image on each of its layers: only a change of color does.
  Group group;
  QCOMPARE(group.canDrawEffect(*effect), taken);
  group.insertEffect(0, effect);
  QCOMPARE(group.activeEffects().size(), taken ? 1 : 0);

  // The menus and MCP ask the registry, before the effect exists.
  QCOMPARE(EffectTypeRegistry::instance().canDraw(type, group), taken);
  ColorGenerator source;
  QVERIFY(EffectTypeRegistry::instance().canDraw(type, source));
  QVERIFY(!EffectTypeRegistry::instance().canDraw(QStringLiteral("nowhere:unknown"), source));
}

void TestEffects::groupEffectsApplyAfterThoseOfTheLayer()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  MappingManager manager;
  QSharedPointer<ColorGenerator> red(new ColorGenerator(QColor(Qt::red)));
  red->setResolution(SIZE);
  manager.addSource(red);
  Layer::ptr layer(new TextureLayer(red, makeQuad(), makeQuad()));
  manager.addLayer(layer);
  Group::ptr group(new Group);
  manager.addGroup(group);
  const QVector<TexturedVertex> whole = partVertices(QRectF(0, 0, 1, 1));
  FrameCounter::advance();

  // The layer moves red along to blue.
  layer->insertEffect(0, Effect::ptr(new IsfEffect(effectShader(ROTATE_BODY))));
  Effect::ptr keepRed(new IsfEffect(effectShader(KEEP_RED_BODY)));
  group->insertEffect(0, keepRed);
  // Out of the group, the effect of the group does not count.
  CHECK_PIXEL(drawLayer(*layer, *red, whole), SIZE / 2, SIZE / 2, QColor(0, 0, FULL));

  // In the group: blue, then only its red kept, black. The other way would give blue.
  QVERIFY(manager.setLayerGroup(layer->getId(), group->getId()));
  CHECK_PIXEL(drawLayer(*layer, *red, whole), SIZE / 2, SIZE / 2, QColor(0, 0, 0));

  // An effect of the group turned off counts no more.
  keepRed->setEnabled(false);
  CHECK_PIXEL(drawLayer(*layer, *red, whole), SIZE / 2, SIZE / 2, QColor(0, 0, FULL));
  keepRed->setEnabled(true);
  CHECK_PIXEL(drawLayer(*layer, *red, whole), SIZE / 2, SIZE / 2, QColor(0, 0, 0));

  // Out of the group again: blue.
  QVERIFY(manager.setLayerGroup(layer->getId(), NULL_UID));
  CHECK_PIXEL(drawLayer(*layer, *red, whole), SIZE / 2, SIZE / 2, QColor(0, 0, FULL));
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
}

void TestEffects::groupWithoutEffectsDrawsNoImage()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  MappingManager manager;
  QSharedPointer<ColorGenerator> red(new ColorGenerator(QColor(Qt::red)));
  red->setResolution(SIZE);
  manager.addSource(red);
  Layer::ptr layer(new TextureLayer(red, makeQuad(), makeQuad()));
  manager.addLayer(layer);
  Group::ptr group(new Group);
  manager.addGroup(group);
  QVERIFY(manager.setLayerGroup(layer->getId(), group->getId()));
  const QVector<TexturedVertex> whole = partVertices(QRectF(0, 0, 1, 1));
  FrameCounter::advance();

  // Without effect, nor with one effect of the group alone: drawn with the shape, no image.
  CHECK_PIXEL(drawLayer(*layer, *red, whole), SIZE / 2, SIZE / 2, QColor(FULL, 0, 0));
  QCOMPARE(layer->effectTextureCount(), 0);
  group->insertEffect(0, Effect::ptr(new IsfEffect(effectShader(ROTATE_BODY))));
  CHECK_PIXEL(drawLayer(*layer, *red, whole), SIZE / 2, SIZE / 2, QColor(0, 0, FULL));
  QCOMPARE(layer->effectTextureCount(), 0);
}

void TestEffects::layerImageFollowsTheEffectsOfItsGroup()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  MappingManager manager;
  QSharedPointer<ColorGenerator> red(new ColorGenerator(QColor(Qt::red)));
  red->setResolution(SIZE);
  manager.addSource(red);
  Layer::ptr layer(new TextureLayer(red, makeQuad(), makeQuad()));
  manager.addLayer(layer);
  Group::ptr group(new Group);
  manager.addGroup(group);
  QVERIFY(manager.setLayerGroup(layer->getId(), group->getId()));
  const QVector<TexturedVertex> whole = partVertices(QRectF(0, 0, 1, 1));
  FrameCounter::advance();

  // Red moved along to blue by the layer, then only its red kept by the group: black. The
  // last effect, drawn with the shape, leaves the image as it is, so that the effect of the
  // group that keeps the red is in the image of the layer.
  layer->insertEffect(0, Effect::ptr(new IsfEffect(effectShader(ROTATE_BODY))));
  Effect::ptr keepRed(new IsfEffect(effectShader(KEEP_RED_BODY)));
  group->insertEffect(0, keepRed);
  group->insertEffect(1, Effect::ptr(new IsfEffect(effectShader(IDENTITY_BODY))));
  CHECK_PIXEL(drawLayer(*layer, *red, whole), SIZE / 2, SIZE / 2, QColor(0, 0, 0));
  const int renders = layer->effectRenderCount();

  // A setting of an effect of the group draws the image again.
  keepRed->setMix(0.5);
  CHECK_PIXEL(drawLayer(*layer, *red, whole), SIZE / 2, SIZE / 2, QColor(0, 0, HALF));
  QCOMPARE(layer->effectRenderCount(), renders + 1);

  // So does a change of the list of the group.
  group->takeEffect(keepRed->getId());
  CHECK_PIXEL(drawLayer(*layer, *red, whole), SIZE / 2, SIZE / 2, QColor(0, 0, FULL));
  QCOMPARE(layer->effectRenderCount(), renders + 2);
}

void TestEffects::layersOfAGroupShareItsActiveEffects()
{
  MappingManager manager;
  Source::ptr source(new ColorGenerator(QColor(Qt::red)));
  manager.addSource(source);
  Layer::ptr first(new TextureLayer(source, makeQuad(), makeQuad()));
  Layer::ptr second(new TextureLayer(source, makeQuad(), makeQuad()));
  manager.addLayer(first);
  manager.addLayer(second);
  Group::ptr group(new Group);
  manager.addGroup(group);
  QVERIFY(manager.setLayerGroup(first->getId(), group->getId()));
  QVERIFY(manager.setLayerGroup(second->getId(), group->getId()));
  Effect::ptr own(new IsfEffect(effectShader(ROTATE_BODY)));
  Effect::ptr shared(new IsfEffect(effectShader(KEEP_RED_BODY)));
  first->insertEffect(0, own);
  group->insertEffect(0, shared);

  // Each layer draws its own effects, then the same effect of the group, with its settings.
  QCOMPARE(first->drawnEffects(), (QList<Effect*>{ own.data(), shared.data() }));
  QCOMPARE(second->drawnEffects(), (QList<Effect*>{ shared.data() }));

  // Dosed at zero, or turned off, it costs no pass on any of them.
  shared->setMix(0.0);
  QCOMPARE(first->drawnEffects(), (QList<Effect*>{ own.data() }));
  QVERIFY(second->drawnEffects().isEmpty());
  shared->setMix(1.0);
  shared->setEnabled(false);
  QVERIFY(second->drawnEffects().isEmpty());
}

void TestEffects::linksFollowTheEffectsOfGroups()
{
  MappingManager manager;
  Source::ptr source(new ColorGenerator(QColor(Qt::red)));
  manager.addSource(source);
  Layer::ptr layer(new TextureLayer(source, makeQuad(), makeQuad()));
  manager.addLayer(layer);
  Group::ptr group(new Group);
  manager.addGroup(group);
  Effect::ptr first(new IsfEffect(settingsShader()));
  Effect::ptr second(new IsfEffect(settingsShader()));
  group->insertEffect(0, first);
  group->insertEffect(1, second);

  // A key on a setting of an effect of the group reaches it.
  const QString path = QString("effect/%1/amount").arg(second->getId());
  Link link;
  link.trigger = LinkTrigger::forKey("M");
  link.target = LinkTarget::of(LinkTarget::GroupElement, group->getId(), path);
  QVERIFY(manager.links().add(link));
  QCOMPARE(manager.linkTargetSetting(link.target), second->settings()->find("amount"));

  // Moved up in the list of the group, the effect keeps its path: the link still reaches it.
  QVERIFY(group->moveEffect(second->getId(), 0));
  QCOMPARE(manager.linkTargetSetting(link.target), second->settings()->find("amount"));

  // Moved to the layer, the link follows it; back to the group, it comes back.
  int fromIndex = -1;
  QVERIFY(manager.moveEffectTo(LinkTarget::GroupElement, group->getId(), second->getId(),
                               LinkTarget::LayerElement, layer->getId(), 0, &fromIndex));
  const LinkTarget onLayer = LinkTarget::of(LinkTarget::LayerElement, layer->getId(), path);
  QVERIFY(manager.links().indexOf(onLayer, LinkTrigger::Key) >= 0);
  QVERIFY(manager.moveEffectTo(LinkTarget::LayerElement, layer->getId(), second->getId(),
                               LinkTarget::GroupElement, group->getId(), fromIndex));
  QVERIFY(manager.links().indexOf(link.target, LinkTrigger::Key) >= 0);

  // Removed, it takes its links away.
  group->takeEffect(second->getId());
  QCOMPARE(manager.takeEffectLinks(LinkTarget::GroupElement, group->getId(), second->getId()).size(), 1);
  QCOMPARE(manager.links().count(), 0);
}

void TestEffects::layerEffectsApplyInOrder()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  QSharedPointer<ColorGenerator> red(new ColorGenerator(QColor(Qt::red)));
  red->setResolution(SIZE);
  TextureLayer layer(red, makeQuad(), makeQuad());
  const QVector<TexturedVertex> whole = partVertices(QRectF(0, 0, 1, 1));

  // One effect is drawn with the shape: no image.
  Effect::ptr rotate(new IsfEffect(effectShader(ROTATE_BODY)));
  layer.insertEffect(0, rotate);
  FrameCounter::advance();
  CHECK_PIXEL(drawLayer(layer, *red, whole), SIZE / 2, SIZE / 2, QColor(0, 0, FULL));
  QCOMPARE(layer.effectTextureCount(), 0);

  // Two: red moved along gives blue, of which no red is kept.
  Effect::ptr keepRed(new IsfEffect(effectShader(KEEP_RED_BODY)));
  layer.insertEffect(1, keepRed);
  CHECK_PIXEL(drawLayer(layer, *red, whole), SIZE / 2, SIZE / 2, QColor(0, 0, 0));
  QCOMPARE(layer.effectRenderCount(), 1);

  // The other way: red is kept, then moved along.
  QVERIFY(layer.moveEffect(keepRed->getId(), 0));
  CHECK_PIXEL(drawLayer(layer, *red, whole), SIZE / 2, SIZE / 2, QColor(0, 0, FULL));
  QCOMPARE(layer.effectRenderCount(), 2);

  // The mix of the last one mixes with what the one before gave: half of blue.
  QVERIFY(layer.moveEffect(keepRed->getId(), 1));
  keepRed->setMix(0.5);
  CHECK_PIXEL(drawLayer(layer, *red, whole), SIZE / 2, SIZE / 2, QColor(0, 0, HALF));

  // Three: the image holds the first two. Red moved along twice, nothing of its red kept: black.
  keepRed->setMix(1.0);
  layer.insertEffect(0, Effect::ptr(new IsfEffect(effectShader(ROTATE_BODY))));
  CHECK_PIXEL(drawLayer(layer, *red, whole), SIZE / 2, SIZE / 2, QColor(0, 0, 0));
  // Red kept, then moved along twice: green.
  QVERIFY(layer.moveEffect(keepRed->getId(), 0));
  CHECK_PIXEL(drawLayer(layer, *red, whole), SIZE / 2, SIZE / 2, QColor(0, FULL, 0));
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
}

void TestEffects::layerEffectImageIsDrawnOncePerFrame()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  QSharedPointer<ColorGenerator> red(new ColorGenerator(QColor(Qt::red)));
  red->setResolution(SIZE);
  red->play();
  TextureLayer layer(red, makeQuad(), makeQuad());
  layer.insertEffect(0, Effect::ptr(new IsfEffect(effectShader(KEEP_RED_BODY))));
  layer.insertEffect(1, Effect::ptr(new IsfEffect(effectShader(ROTATE_BODY))));
  const QVector<TexturedVertex> whole = partVertices(QRectF(0, 0, 1, 1));

  // Two output views in one frame: one drawing of the image.
  FrameCounter::advance();
  drawLayer(layer, *red, whole);
  CHECK_PIXEL(drawLayer(layer, *red, whole), SIZE / 2, SIZE / 2, QColor(0, 0, FULL));
  QCOMPARE(layer.effectRenderCount(), 1);

  // A still source in a new frame: nothing to draw.
  FrameCounter::advance();
  drawLayer(layer, *red, whole);
  QCOMPARE(layer.effectRenderCount(), 1);

  // Its colour changes: drawn again, from the new colour.
  QVERIFY(red->settings()->find("color")->setValue(QColor(Qt::green)));
  FrameCounter::advance();
  CHECK_PIXEL(drawLayer(layer, *red, whole), SIZE / 2, SIZE / 2, QColor(0, 0, 0));
  QCOMPARE(layer.effectRenderCount(), 2);

  // An effect of the source draws the image of the layer again, in the same frame.
  red->insertEffect(0, Effect::ptr(new IsfEffect(effectShader("void main() { gl_FragColor = vec4(1.0); }\n"))));
  CHECK_PIXEL(drawLayer(layer, *red, whole), SIZE / 2, SIZE / 2, QColor(0, 0, FULL));
  QCOMPARE(layer.effectRenderCount(), 3);
}

void TestEffects::layerEffectImageHasTheSizeOfItsPart()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  QSharedPointer<ColorGenerator> red(new ColorGenerator(QColor(Qt::red)));
  red->setResolution(SIZE);
  // The input shape shows 30 × 12 pixels of the source.
  const QRectF bounds(8, 8, 30, 12);
  TextureLayer layer(red, makeQuad(), makeQuad(bounds));
  layer.insertEffect(0, Effect::ptr(new IsfEffect(effectShader(IDENTITY_BODY))));
  layer.insertEffect(1, Effect::ptr(new IsfEffect(effectShader(IDENTITY_BODY))));
  FrameCounter::advance();
  red->updateShown();
  const QRectF part = EffectRenderer::layerPart(bounds, red->getRect());
  CHECK_PIXEL(drawLayer(layer, *red, partVertices(part)), SIZE / 2, SIZE / 2, QColor(FULL, 0, 0));
  // Rounded up by steps of 16 pixels.
  QCOMPARE(layer.effectImageSize(), QSize(32, 16));
  QCOMPARE(layer.effectRenderCount(), 1);

  // The right side of the input shape moves a pixel: drawn again, at the same size.
  MShape::ptr input = layer.getInputShape();
  input->setVertex(1, input->getVertex(1) + QPointF(1, 0));
  input->setVertex(2, input->getVertex(2) + QPointF(1, 0));
  drawLayer(layer, *red, partVertices(EffectRenderer::layerPart(input->getBoundingRect(), red->getRect())));
  QCOMPARE(layer.effectRenderCount(), 2);
  QCOMPARE(layer.effectImageSize(), QSize(32, 16));

  // A larger part: a larger image.
  input->setVertex(1, input->getVertex(1) + QPointF(10, 0));
  input->setVertex(2, input->getVertex(2) + QPointF(10, 0));
  drawLayer(layer, *red, partVertices(EffectRenderer::layerPart(input->getBoundingRect(), red->getRect())));
  QCOMPARE(layer.effectImageSize(), QSize(48, 16));
}

void TestEffects::layerEffectsKeepThePerspective()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  QSharedPointer<IsfGenerator> source(new IsfGenerator(IsfGenerator::ShaderPtr(
      new IsfShader(IsfShader::fromText(POSITION_GENERATOR, "test.effects:position.fs", "position.fs")))));
  source->setResolution(SIZE);
  // The layer shows the middle of the source.
  const QRectF bounds(SIZE / 4, SIZE / 4, SIZE / 2, SIZE / 2);
  TextureLayer layer(source, makeQuad(), makeQuad(bounds));
  const QRectF part = EffectRenderer::layerPart(bounds, source->getRect());

  // The right side seen from closer: its texture coordinates are multiplied by 3.
  QVector<TexturedVertex> vertices = partVertices(part);
  const float closer = 3.0f;
  for (TexturedVertex& v : vertices)
  {
    if (v.s > part.center().x())
    {
      v.s *= closer;
      v.t *= closer;
      v.q *= closer;
    }
  }
  FrameCounter::advance();
  const QImage plain = drawLayer(layer, *source, vertices);

  // Through the image of the effects, the same positions.
  layer.insertEffect(0, Effect::ptr(new IsfEffect(effectShader(IDENTITY_BODY))));
  layer.insertEffect(1, Effect::ptr(new IsfEffect(effectShader(IDENTITY_BODY))));
  const QImage stacked = drawLayer(layer, *source, vertices);
  QCOMPARE(layer.effectRenderCount(), 1);
  const int quarter = SIZE / 4;
  for (int x : { quarter, SIZE / 2, SIZE - quarter })
    for (int y : { quarter, SIZE - quarter })
      CHECK_POINT(stacked, x, y, readPoint(plain, x, y));
}

void TestEffects::layerEffectsThenOpacityThenBlendMode()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  QSharedPointer<ColorGenerator> red(new ColorGenerator(QColor(Qt::red)));
  red->setResolution(SIZE);
  TextureLayer layer(red, makeQuad(), makeQuad());
  layer.insertEffect(0, Effect::ptr(new IsfEffect(effectShader(KEEP_RED_BODY))));
  layer.insertEffect(1, Effect::ptr(new IsfEffect(effectShader(ROTATE_BODY))));
  const QVector<TexturedVertex> whole = partVertices(QRectF(0, 0, 1, 1));

  // Blue, at half opacity over black.
  FrameCounter::advance();
  CHECK_PIXEL(drawLayer(layer, *red, whole, 0.5f), SIZE / 2, SIZE / 2, QColor(0, 0, HALF));

  // Blue multiplied with grey.
  layer.setBlendMode(BlendMode::Multiply);
  const QColor grey(128, 128, 128);
  CHECK_PIXEL(drawLayer(layer, *red, whole, 1.0f, grey), SIZE / 2, SIZE / 2, QColor(0, 0, grey.blue()));
}

void TestEffects::sourceAndLayerEffectsCompose()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  // The source in grey, the layer inverts it.
  ColorGenerator red{QColor(Qt::red)};
  red.setResolution(SIZE);
  Effect::ptr grey(EffectTypeRegistry::instance().create(COLOR_ADJUSTMENT, NULL_UID));
  QVERIFY(grey->settings()->find("saturation")->setValue(0.0));
  red.insertEffect(0, grey);
  IsfEffect invert(effectShader(INVERT_BODY));
  LayerEffectDrawing drawing;
  drawing.effect = &invert;
  drawing.part = QRectF(0, 0, 1, 1);
  drawing.size = QSizeF(SIZE, SIZE);

  FrameCounter::advance();
  red.updateShown();
  const QImage image = draw(ShapeGeometry::rectangle(QRectF(0, 0, SIZE, SIZE)), &drawing, 1.0f, &red);
  CHECK_PIXEL(image, SIZE / 2, SIZE / 2, QColor(FULL - RED_LUMA, FULL - RED_LUMA, FULL - RED_LUMA));
}
