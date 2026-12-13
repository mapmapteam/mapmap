/*
 * TestShapeRenderer.cpp
 *
 * Unit tests for the drawing of shapes with shaders (src/core/ShapeRenderer).
 *
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "TestShapeRenderer.h"
#include "ShapeRenderer.h"

#include <QImage>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QOpenGLFunctions>
#include <QVector3D>
#include <cmath>
#include <memory>

using namespace mmp;

namespace {

/// Side of the image drawn into, in pixels.
const int SIZE = 64;

/// Largest difference allowed on a color channel, out of 255.
const int TOLERANCE = 2;

/// Largest difference allowed on a coordinate.
const float EPSILON = 1e-5f;

/// Alpha of an opaque pixel.
const int OPAQUE_ALPHA = 255;

/// The colors of the 2 × 2 texture, and where their middle lands in the drawn image.
struct Texel
{
  const char* name;
  int x;
  int y;
  QColor color;
};
const Texel TEXELS[] = {
  { "top-left (red)",       SIZE / 4,     SIZE / 4,     QColor(255, 0, 0) },
  { "top-right (green)",    3 * SIZE / 4, SIZE / 4,     QColor(0, 255, 0) },
  { "bottom-left (blue)",   SIZE / 4,     3 * SIZE / 4, QColor(0, 0, 255) },
  { "bottom-right (white)", 3 * SIZE / 4, 3 * SIZE / 4, QColor(255, 255, 255) },
};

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
  for (const Texel& texel : TEXELS)
    image.setPixelColor(texel.x * 2 / SIZE, texel.y * 2 / SIZE, texel.color);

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

/// Draws @a vertices over opaque black, blended as the renderer blends, and returns the image
/// with the values of the framebuffer (premultiplied), or a null image if nothing was drawn.
QImage draw(const QVector<TexturedVertex>& vertices, float opacity)
{
  QOpenGLFramebufferObject fbo(SIZE, SIZE);
  fbo.bind();
  glViewport(0, 0, SIZE, SIZE);
  glClearColor(0, 0, 0, 1);
  glClear(GL_COLOR_BUFFER_BIT);

  GLuint texture = makeTexture();
  const QMatrix4x4 matrix = ShapeRenderer::viewMatrix(QTransform(), QSize(SIZE, SIZE));
  const bool drawn = ShapeRenderer::drawTriangles(vertices, matrix, opacity, nullptr);
  glDeleteTextures(1, &texture);
  glDisable(GL_BLEND);

  QImage image = drawn ? fbo.toImage().convertToFormat(QImage::Format_ARGB32_Premultiplied) : QImage();
  fbo.release();
  return image;
}

bool closeChannel(int a, int b)
{
  return qAbs(a - b) <= TOLERANCE;
}

/// Checks that each texel shows at its place, scaled by @a factor (opacity over black).
void checkTexels(const QImage& image, float factor)
{
  QVERIFY2(!image.isNull(), "The shaders do not build");
  for (const Texel& texel : TEXELS)
  {
    const QRgb got = image.pixel(texel.x, texel.y);
    const QColor expected(qRound(texel.color.red() * factor), qRound(texel.color.green() * factor),
                          qRound(texel.color.blue() * factor));
    QVERIFY2(closeChannel(qRed(got), expected.red()) && closeChannel(qGreen(got), expected.green()) &&
             closeChannel(qBlue(got), expected.blue()),
             qPrintable(QString("%1 is (%2, %3, %4), expected (%5, %6, %7)")
                        .arg(texel.name).arg(qRed(got)).arg(qGreen(got)).arg(qBlue(got))
                        .arg(expected.red()).arg(expected.green()).arg(expected.blue())));
  }
}

/// Maps a point with a 4 × 4 matrix and returns its normalized device coordinates.
QPointF toNdc(const QMatrix4x4& matrix, const QPointF& point)
{
  const QVector4D clip = matrix * QVector4D(point.x(), point.y(), 0, 1);
  return QPointF(clip.x() / clip.w(), clip.y() / clip.w());
}

bool near(const QPointF& a, const QPointF& b)
{
  return qAbs(a.x() - b.x()) < EPSILON && qAbs(a.y() - b.y()) < EPSILON;
}

/// Samples per pixel of the views of MapMap (see CanvasWindow).
const int VIEW_SAMPLES = 4;

/// Weights of red, green and blue in the brightness of Color and Luminosity.
const QVector3D LUMINANCE_WEIGHTS(0.3f, 0.59f, 0.11f);

/// Largest value of a channel, in bytes.
const float CHANNEL_MAX = 255.0f;

QVector3D toVector(const QColor& color)
{
  return QVector3D(color.redF(), color.greenF(), color.blueF());
}

float lum(const QVector3D& c)
{
  return QVector3D::dotProduct(c, LUMINANCE_WEIGHTS);
}

QVector3D setLum(const QVector3D& color, float l)
{
  QVector3D c = color + QVector3D(1, 1, 1) * (l - lum(color));
  const float mid = lum(c);
  const float low = qMin(qMin(c.x(), c.y()), c.z());
  const float high = qMax(qMax(c.x(), c.y()), c.z());
  if (low < 0)
    c = QVector3D(1, 1, 1) * mid + (c - QVector3D(1, 1, 1) * mid) * mid / (mid - low);
  if (high > 1)
    c = QVector3D(1, 1, 1) * mid + (c - QVector3D(1, 1, 1) * mid) * (1 - mid) / (high - mid);
  return c;
}

float softLight(float b, float s)
{
  if (s <= 0.5f)
    return b - (1 - 2 * s) * b * (1 - b);
  const float d = b <= 0.25f ? ((16 * b - 12) * b + 4) * b : std::sqrt(b);
  return b + (2 * s - 1) * (d - b);
}

float overlay(float b, float s)
{
  return b <= 0.5f ? 2 * s * b : 1 - 2 * (1 - s) * (1 - b);
}

/// The colour a mode gives for a layer @a s over @a b, by the formulas of the compositing of
/// the W3C, kept between 0 and 1.
QVector3D blended(BlendMode mode, const QVector3D& b, const QVector3D& s)
{
  QVector3D r = s;
  switch (mode)
  {
  case BlendMode::Normal: r = s; break;
  case BlendMode::Multiply: r = b * s; break;
  case BlendMode::Screen: r = b + s - b * s; break;
  case BlendMode::Add: r = b + s; break;
  case BlendMode::Overlay: r = QVector3D(overlay(b.x(), s.x()), overlay(b.y(), s.y()), overlay(b.z(), s.z())); break;
  case BlendMode::SoftLight:
    r = QVector3D(softLight(b.x(), s.x()), softLight(b.y(), s.y()), softLight(b.z(), s.z()));
    break;
  case BlendMode::Color: r = setLum(s, lum(b)); break;
  case BlendMode::Luminosity: r = setLum(b, lum(s)); break;
  case BlendMode::Difference: r = QVector3D(qAbs(b.x() - s.x()), qAbs(b.y() - s.y()), qAbs(b.z() - s.z())); break;
  }
  return QVector3D(qBound(0.0f, r.x(), 1.0f), qBound(0.0f, r.y(), 1.0f), qBound(0.0f, r.z(), 1.0f));
}

QColor toColor(const QVector3D& c)
{
  return QColor(qRound(c.x() * CHANNEL_MAX), qRound(c.y() * CHANNEL_MAX), qRound(c.z() * CHANNEL_MAX));
}

/// Uploads a 1 × 1 texture of one colour to texture unit 0 and returns its id.
GLuint makeSolidTexture(const QColor& color)
{
  QImage image(1, 1, QImage::Format_RGBA8888);
  image.setPixelColor(0, 0, color);
  GLuint id = 0;
  glGenTextures(1, &id);
  glBindTexture(GL_TEXTURE_2D, id);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, image.constBits());
  return id;
}

/// A layer to draw: its colour, its mode, its opacity and its rectangle, in the coordinates of
/// the view.
struct SolidLayer
{
  QColor color;
  BlendMode mode;
  float opacity;
  QRectF rect;
};

/**
 * Draws layers, from the bottom, over @a under, into an image of SIZE × SIZE logical pixels
 * with @a samples per pixel and @a scale device pixels per logical pixel, and returns it, or
 * a null image if the shaders do not build. @a pixels is the format of its pixels in OpenGL.
 */
QImage drawLayers(const QColor& under, const QVector<SolidLayer>& layers, int samples = 0, int scale = 1,
                  GLenum pixels = GL_RGBA8)
{
  QOpenGLFramebufferObjectFormat format;
  format.setSamples(samples);
  format.setInternalTextureFormat(pixels);
  const QSize size(SIZE * scale, SIZE * scale);
  QOpenGLFramebufferObject fbo(size, format);
  fbo.bind();
  glViewport(0, 0, size.width(), size.height());
  glClearColor(under.redF(), under.greenF(), under.blueF(), 1);
  glClear(GL_COLOR_BUFFER_BIT);

  const QMatrix4x4 matrix = ShapeRenderer::viewMatrix(QTransform::fromScale(scale, scale), size);
  bool drawn = true;
  for (const SolidLayer& layer : layers)
  {
    GLuint texture = makeSolidTexture(layer.color);
    drawn = drawn && ShapeRenderer::drawTriangles(ShapeGeometry::rectangle(layer.rect), matrix, layer.opacity,
                                                  nullptr, false, nullptr, layer.mode);
    glDeleteTextures(1, &texture);
  }
  glDisable(GL_BLEND);

  QImage image = drawn ? fbo.toImage().convertToFormat(QImage::Format_ARGB32) : QImage();
  fbo.release();
  return image;
}

/// Draws one layer over the whole image.
QImage drawOver(const QColor& under, const QColor& layer, BlendMode mode, float opacity = 1.0f, int samples = 0,
                GLenum pixels = GL_RGBA8)
{
  return drawLayers(under, { { layer, mode, opacity, QRectF(0, 0, SIZE, SIZE) } }, samples, 1, pixels);
}

/// Checks a pixel against a colour, within TOLERANCE, and that it is opaque.
void checkPixel(const QImage& image, const QPoint& point, const QColor& expected, const char* what)
{
  QVERIFY2(!image.isNull(), "The shaders do not build");
  const QRgb got = image.pixel(point);
  QVERIFY2(closeChannel(qRed(got), expected.red()) && closeChannel(qGreen(got), expected.green()) &&
           closeChannel(qBlue(got), expected.blue()),
           qPrintable(QString("%1: (%2, %3, %4), expected (%5, %6, %7)")
                      .arg(what).arg(qRed(got)).arg(qGreen(got)).arg(qBlue(got))
                      .arg(expected.red()).arg(expected.green()).arg(expected.blue())));
  QCOMPARE(qAlpha(got), OPAQUE_ALPHA);
}

/// The middle of the image.
const QPoint MIDDLE(SIZE / 2, SIZE / 2);

/// The eight modes, without Normal.
QList<BlendMode> blendModes()
{
  QList<BlendMode> modes;
  for (int index = int(BlendMode::Multiply); index < BLEND_MODE_COUNT; index++)
    modes << BlendMode(index);
  return modes;
}

} // namespace

void TestShapeRenderer::viewMatrixMapsViewportCorners()
{
  const QMatrix4x4 matrix = ShapeRenderer::viewMatrix(QTransform(), QSize(800, 600));
  // y goes down in the viewport and up in OpenGL.
  QVERIFY(near(toNdc(matrix, QPointF(0, 0)), QPointF(-1, 1)));
  QVERIFY(near(toNdc(matrix, QPointF(800, 600)), QPointF(1, -1)));
  QVERIFY(near(toNdc(matrix, QPointF(400, 300)), QPointF(0, 0)));
}

void TestShapeRenderer::viewMatrixAppliesDeviceTransform()
{
  // A view zoomed twice and scrolled by (100, 50).
  QTransform transform;
  transform.translate(-100, -50);
  transform.scale(2, 2);
  const QMatrix4x4 matrix = ShapeRenderer::viewMatrix(transform, QSize(800, 600));
  QVERIFY(near(toNdc(matrix, QPointF(50, 25)), QPointF(-1, 1)));
  QVERIFY(near(toNdc(matrix, QPointF(450, 325)), QPointF(1, -1)));
}

void TestShapeRenderer::drawingNeedsAContext()
{
  if (QOpenGLContext::currentContext())
    QSKIP("A context is current");
  QVERIFY(!ShapeRenderer::drawTriangles(ShapeGeometry::rectangle(QRectF(0, 0, SIZE, SIZE)), QMatrix4x4(),
                                        1.0f, nullptr));
}

void TestShapeRenderer::drawsRgbaTexture()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  checkTexels(draw(ShapeGeometry::rectangle(QRectF(0, 0, SIZE, SIZE)), 1.0f), 1.0f);
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
}

void TestShapeRenderer::opacityScalesAlpha()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  const float opacity = 0.5f;
  checkTexels(draw(ShapeGeometry::rectangle(QRectF(0, 0, SIZE, SIZE)), opacity), opacity);
}

void TestShapeRenderer::opaqueViewStaysOpaque()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  // A half transparent image over an opaque view: the view stays opaque, so that no
  // compositor shows the desktop through the window.
  const float opacity = 0.5f;
  const QImage image = draw(ShapeGeometry::rectangle(QRectF(0, 0, SIZE, SIZE)), opacity);
  QVERIFY2(!image.isNull(), "The shaders do not build");
  for (const Texel& texel : TEXELS)
    QCOMPARE(qAlpha(image.pixel(texel.x, texel.y)), OPAQUE_ALPHA);
}

void TestShapeRenderer::textureCoordinateIsDividedByQ()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  // The same rectangle with every texture coordinate multiplied by q: (s/q, t/q) is unchanged.
  const float q = 2.0f;
  QVector<TexturedVertex> vertices = ShapeGeometry::rectangle(QRectF(0, 0, SIZE, SIZE));
  for (TexturedVertex& v : vertices)
  {
    v.s *= q;
    v.t *= q;
    v.q *= q;
  }
  checkTexels(draw(vertices, 1.0f), 1.0f);
}

void TestShapeRenderer::coveredPixelsAreThoseOfTheShape()
{
  // y goes down in the view and up in the framebuffer; a pixel more on each side.
  const QRect viewport(0, 0, SIZE, SIZE);
  const QMatrix4x4 matrix = ShapeRenderer::viewMatrix(QTransform(), viewport.size());
  const QRect covered = ShapeRenderer::coveredPixels(ShapeGeometry::rectangle(QRectF(10, 10, 10, 20)), matrix,
                                                     viewport);
  QCOMPARE(covered, QRect(QPoint(9, SIZE - 31), QPoint(20, SIZE - 10)));

  // Within the viewport; nothing when outside it.
  QCOMPARE(ShapeRenderer::coveredPixels(ShapeGeometry::rectangle(QRectF(-10, -10, 2 * SIZE, 2 * SIZE)), matrix,
                                        viewport), viewport);
  QVERIFY(ShapeRenderer::coveredPixels(ShapeGeometry::rectangle(QRectF(2 * SIZE, 0, 10, 10)), matrix,
                                       viewport).isEmpty());

  // In device pixels, at twice the density.
  const QRect doubled(0, 0, 2 * SIZE, 2 * SIZE);
  const QMatrix4x4 scaled = ShapeRenderer::viewMatrix(QTransform::fromScale(2, 2), doubled.size());
  QCOMPARE(ShapeRenderer::coveredPixels(ShapeGeometry::rectangle(QRectF(SIZE / 2, 0, SIZE / 2, SIZE)), scaled,
                                        doubled), QRect(QPoint(SIZE - 1, 0), QPoint(2 * SIZE - 1, 2 * SIZE - 1)));

  // Under a rotation of the view, every vertex is still inside.
  const qreal ROTATION_DEGREES = 30;
  const qreal CENTER = SIZE / 2;
  const QTransform rotation = QTransform().translate(CENTER, CENTER).rotate(ROTATION_DEGREES)
                                          .translate(-CENTER, -CENTER);
  const QMatrix4x4 rotated = ShapeRenderer::viewMatrix(rotation, viewport.size());
  const QVector<TexturedVertex> triangles = ShapeGeometry::rectangle(QRectF(20, 15, 20, 10));
  const QRect around = ShapeRenderer::coveredPixels(triangles, rotated, viewport);
  for (const TexturedVertex& vertex : triangles)
  {
    // y goes down in the view and up in the framebuffer.
    const QPointF pixel = rotation.map(QPointF(vertex.x, vertex.y));
    QVERIFY2(around.contains(QPoint(int(pixel.x()), int(SIZE - pixel.y()))),
             qPrintable(QString("(%1, %2)").arg(pixel.x()).arg(pixel.y())));
  }
}

void TestShapeRenderer::blendModesGiveTheirFormulas_data()
{
  QTest::addColumn<int>("mode");
  QTest::addColumn<QColor>("under");
  QTest::addColumn<QColor>("layer");
  const QList<QPair<QColor, QColor>> pairs = {
    { QColor(51, 128, 204), QColor(230, 102, 26) },
    { QColor(200, 60, 120), QColor(40, 180, 250) },
    { QColor(255, 255, 255), QColor(128, 64, 32) },
  };
  for (BlendMode mode : blendModes())
    for (int index = 0; index < pairs.size(); index++)
      QTest::addRow("%s %d", qPrintable(blendModeId(mode)), index) << int(mode) << pairs.at(index).first
                                                                   << pairs.at(index).second;
}

void TestShapeRenderer::blendModesGiveTheirFormulas()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  QFETCH(int, mode);
  QFETCH(QColor, under);
  QFETCH(QColor, layer);
  const QImage image = drawOver(under, layer, BlendMode(mode));
  checkPixel(image, MIDDLE, toColor(blended(BlendMode(mode), toVector(under), toVector(layer))), "mixed");
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
}

void TestShapeRenderer::blendModesOverBlack_data()
{
  // What the tooltip of each mode says: over black, the layer as it is, black, or grey.
  const QColor layer(230, 102, 26);
  const QColor black(0, 0, 0);
  const int grey = qRound(lum(toVector(layer)) * CHANNEL_MAX);
  QTest::addColumn<int>("mode");
  QTest::addColumn<QColor>("expected");
  QTest::newRow("normal") << int(BlendMode::Normal) << layer;
  QTest::newRow("multiply") << int(BlendMode::Multiply) << black;
  QTest::newRow("screen") << int(BlendMode::Screen) << layer;
  QTest::newRow("add") << int(BlendMode::Add) << layer;
  QTest::newRow("overlay") << int(BlendMode::Overlay) << black;
  QTest::newRow("soft_light") << int(BlendMode::SoftLight) << black;
  QTest::newRow("color") << int(BlendMode::Color) << black;
  QTest::newRow("luminosity") << int(BlendMode::Luminosity) << QColor(grey, grey, grey);
  QTest::newRow("difference") << int(BlendMode::Difference) << layer;
}

void TestShapeRenderer::blendModesOverBlack()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  QFETCH(int, mode);
  QFETCH(QColor, expected);
  checkPixel(drawOver(Qt::black, QColor(230, 102, 26), BlendMode(mode)), MIDDLE, expected, "over black");
}

void TestShapeRenderer::blendModeIsDosedByOpacity()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  const QColor under(51, 128, 204);
  const QColor layer(230, 102, 26);

  // Half way between what is under and the mix.
  const float half = 0.5f;
  const QVector3D mixed = blended(BlendMode::Overlay, toVector(under), toVector(layer));
  checkPixel(drawOver(under, layer, BlendMode::Overlay, half), MIDDLE,
             toColor(toVector(under) + (mixed - toVector(under)) * half), "at half opacity");

  // At zero, nothing is drawn, and nothing is copied.
  const int copies = ShapeRenderer::backdropCopies();
  checkPixel(drawOver(under, layer, BlendMode::Overlay, 0.0f), MIDDLE, under, "at zero opacity");
  QCOMPARE(ShapeRenderer::backdropCopies(), copies);
}

void TestShapeRenderer::normalCopiesNothing()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  const int copies = ShapeRenderer::backdropCopies();
  checkPixel(drawOver(QColor(51, 128, 204), QColor(230, 102, 26), BlendMode::Normal), MIDDLE,
             QColor(230, 102, 26), "normal");
  QCOMPARE(ShapeRenderer::backdropCopies(), copies);

  // Outside the view, a mode copies nothing either.
  drawLayers(Qt::black, { { Qt::white, BlendMode::Difference, 1.0f, QRectF(2 * SIZE, 0, SIZE, SIZE) } });
  QCOMPARE(ShapeRenderer::backdropCopies(), copies);

  // In a mode, one copy for the layer.
  drawOver(QColor(51, 128, 204), QColor(230, 102, 26), BlendMode::Multiply);
  QCOMPARE(ShapeRenderer::backdropCopies(), copies + 1);
}

void TestShapeRenderer::blendModeReadsTheLayersBelow()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  // A red layer on the left half, then a white one in Difference over all: white inverts red
  // into cyan, and black into white.
  const QImage image = drawLayers(Qt::black, {
    { Qt::red, BlendMode::Normal, 1.0f, QRectF(0, 0, SIZE / 2, SIZE) },
    { Qt::white, BlendMode::Difference, 1.0f, QRectF(0, 0, SIZE, SIZE) },
  });
  checkPixel(image, QPoint(SIZE / 4, SIZE / 2), Qt::cyan, "over the red layer");
  checkPixel(image, QPoint(3 * SIZE / 4, SIZE / 2), Qt::white, "over black");
}

void TestShapeRenderer::blendModesReadSeveralSamples()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  // As in the views of MapMap, whose framebuffer has several samples per pixel.
  const QColor under(51, 128, 204);
  const QColor layer(230, 102, 26);
  for (BlendMode mode : blendModes())
  {
    const QImage image = drawOver(under, layer, mode, 1.0f, VIEW_SAMPLES);
    checkPixel(image, MIDDLE, toColor(blended(mode, toVector(under), toVector(layer))), qPrintable(blendModeId(mode)));
  }
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
}

void TestShapeRenderer::blendModesReadAViewWithoutAlpha()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  // As in the windows of the views (see CanvasWindow), which often have no alpha: OpenGL may
  // refuse to copy one to an image that has some. Once with each format in the same context.
  const QColor under(51, 128, 204);
  const QColor layer(230, 102, 26);
  const QColor expected = toColor(blended(BlendMode::Multiply, toVector(under), toVector(layer)));
  for (int samples : { 0, VIEW_SAMPLES })
  {
    for (GLenum pixels : { GL_RGB8, GL_RGBA8 })
    {
      checkPixel(drawOver(under, layer, BlendMode::Multiply, 1.0f, samples, pixels), MIDDLE, expected,
                 qPrintable(QString("%1 samples, format %2").arg(samples).arg(pixels)));
      QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
    }
  }
}

void TestShapeRenderer::blendModesAtDoubleDensity()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  // As on a Retina screen: two pixels of the framebuffer for one of the view. A red layer on
  // the right half, then a white one in Difference over all, with several samples per pixel.
  const int scale = 2;
  const QImage image = drawLayers(Qt::black, {
    { Qt::red, BlendMode::Normal, 1.0f, QRectF(SIZE / 2, 0, SIZE / 2, SIZE) },
    { Qt::white, BlendMode::Difference, 1.0f, QRectF(0, 0, SIZE, SIZE) },
  }, VIEW_SAMPLES, scale);
  QCOMPARE(image.size(), QSize(scale * SIZE, scale * SIZE));
  for (int y : { SIZE / 4, 3 * SIZE / 4 })
  {
    checkPixel(image, QPoint(scale * SIZE / 4, scale * y), Qt::white, "left, over black");
    checkPixel(image, QPoint(scale * 3 * SIZE / 4, scale * y), Qt::cyan, "right, over red");
  }
}
