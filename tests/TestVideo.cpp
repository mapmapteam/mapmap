/*
 * TestVideo.cpp
 *
 * (c) 2026 Alexandre Quessy
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "TestVideo.h"

#include <memory>

#include <QMediaDevices>
#include <QCameraDevice>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QProcess>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QOpenGLFramebufferObject>

#include "FrameStats.h"
#include "MappingManager.h"
#include "Source.h"
#include "ProjectLabels.h"
#include "Setting.h"
#include "MM.h"
#include "VideoPlayerImpl.h"
#include "CameraImpl.h"
#include "Util.h"
#include "YuvTexture.h"
#include "ShapeGeometry.h"
#include "ShapeRenderer.h"

using namespace mmp;

namespace {

// Test clip layout: four solid quadrants.
//   red   | green
//   ------+------
//   blue  | white
const int QUADRANT_SIZE = 64;
const int CLIP_SIZE     = 2 * QUADRANT_SIZE;

// Colour tolerance after the YUV round trip.
const int TOLERANCE = 24;

// Time allowed for media to deliver frames.
const int FRAME_TIMEOUT_MS = 5000;

// Time for the player to take a new speed into account.
const int RATE_SETTLE_MS = 200;

// Time without a new frame that shows a stopped video: several frames of the 15 fps clip.
const int STOPPED_WAIT_MS = 500;

// Length of the clip used to test seeking, and its length in milliseconds.
const int LONG_CLIP_SECONDS = 2;
const qint64 LONG_CLIP_MS = LONG_CLIP_SECONDS * 1000;

// A position reached by a seek, in milliseconds, and how far from it the player may land
// (the nearest frame, and the time it takes to read the position back).
const qint64 SEEK_TARGET_MS = 1000;
const qint64 SEEK_TOLERANCE_MS = 250;

// A volume that is not the default one.
const double TEST_VOLUME = 0.4;

// A gain of the project and a position of the general volume that are not the default ones.
const double TEST_PROJECT_GAIN = 0.5;
const double TEST_GENERAL_VOLUME = 0.5;

// How far a played volume may be from the expected one: the audio output keeps it as a float.
const double VOLUME_TOLERANCE = 1e-6;

// Time allowed for the fade of the general volume, 160 ms, with room for a busy machine.
const int FADE_TIMEOUT_MS = 2000;

// A speed that is not the default one (#369).
const double TEST_RATE = 3.0;

struct Quadrant {
  const char* name;
  int x, y; // centre pixel
  QColor color;
};

const Quadrant QUADRANTS[] = {
  { "top-left (red)",      QUADRANT_SIZE/2,                 QUADRANT_SIZE/2,                 QColor(255,   0,   0) },
  { "top-right (green)",   QUADRANT_SIZE + QUADRANT_SIZE/2, QUADRANT_SIZE/2,                 QColor(  0, 255,   0) },
  { "bottom-left (blue)",  QUADRANT_SIZE/2,                 QUADRANT_SIZE + QUADRANT_SIZE/2, QColor(  0,   0, 255) },
  { "bottom-right (white)",QUADRANT_SIZE + QUADRANT_SIZE/2, QUADRANT_SIZE + QUADRANT_SIZE/2, QColor(255, 255, 255) },
};

bool _colorsClose(const QColor& a, const QColor& b)
{
  return qAbs(a.red()   - b.red())   <= TOLERANCE &&
         qAbs(a.green() - b.green()) <= TOLERANCE &&
         qAbs(a.blue()  - b.blue())  <= TOLERANCE;
}

QString _colorString(const QColor& c)
{
  return QString("(%1, %2, %3)").arg(c.red()).arg(c.green()).arg(c.blue());
}

// Checks the four quadrants given a pixel accessor.
template <typename PixelAt>
void _checkQuadrants(PixelAt pixelAt, const char* where)
{
  for (const Quadrant& q : QUADRANTS)
  {
    QColor got = pixelAt(q.x, q.y);
    QVERIFY2(_colorsClose(got, q.color),
             qPrintable(QString("%1: %2 is %3, expected %4")
                        .arg(where, q.name, _colorString(got), _colorString(q.color))));
  }
}

// Builds a YUV frame of the quadrant pattern in the given layout, encoding
// with the BT.601 matrix in the given range (rows padded to test strides).
QVideoFrame _makeYuvFrame(QVideoFrameFormat::PixelFormat pixelFormat, QVideoFrameFormat::ColorRange range)
{
  QVideoFrameFormat format(QSize(CLIP_SIZE, CLIP_SIZE), pixelFormat);
  format.setColorSpace(QVideoFrameFormat::ColorSpace_BT601);
  format.setColorRange(range);
  QVideoFrame frame(format);
  if (!frame.map(QVideoFrame::WriteOnly))
    return QVideoFrame();

  const bool full = (range == QVideoFrameFormat::ColorRange_Full);
  auto yuvOf = [&](const QColor& c, float& y, float& u, float& v) {
    const float r = c.redF(), g = c.greenF(), b = c.blueF();
    const float yy = 0.299f * r + 0.587f * g + 0.114f * b;
    const float cb = (b - yy) / 1.772f, cr = (r - yy) / 1.402f;
    y = full ? yy * 255 : 16 + yy * 219;
    u = (full ? 255 : 224) * cb + 128;
    v = (full ? 255 : 224) * cr + 128;
  };
  auto toByte = [](float f) { return uchar(qBound(0, qRound(f), 255)); };
  auto colorAt = [](int x, int y) {
    const int q = (y >= QUADRANT_SIZE ? 2 : 0) + (x >= QUADRANT_SIZE ? 1 : 0);
    return QUADRANTS[q].color;
  };

  for (int y = 0; y < CLIP_SIZE; y++)
    for (int x = 0; x < CLIP_SIZE; x++) {
      float yy, u, v;
      yuvOf(colorAt(x, y), yy, u, v);
      frame.bits(0)[y * frame.bytesPerLine(0) + x] = toByte(yy);
      if (x % 2 || y % 2)
        continue;
      const int cx = x / 2, cy = y / 2;
      switch (pixelFormat) {
      case QVideoFrameFormat::Format_NV12:
      case QVideoFrameFormat::Format_NV21: {
        uchar* p = frame.bits(1) + cy * frame.bytesPerLine(1) + cx * 2;
        const bool nv12 = (pixelFormat == QVideoFrameFormat::Format_NV12);
        p[0] = toByte(nv12 ? u : v);
        p[1] = toByte(nv12 ? v : u);
        break;
      }
      default: {
        const bool yv12 = (pixelFormat == QVideoFrameFormat::Format_YV12);
        frame.bits(yv12 ? 2 : 1)[cy * frame.bytesPerLine(1) + cx] = toByte(u);
        frame.bits(yv12 ? 1 : 2)[cy * frame.bytesPerLine(2) + cx] = toByte(v);
        break;
      }
      }
    }
  frame.unmap();
  return frame;
}

// Draws a YuvTexture on a full-size rectangle into an FBO with the shape
// renderer's shaders, over an opaque colour in a blend mode, and returns the result.
QImage _drawYuv(YuvTexture& yuv, BlendMode blend = BlendMode::Normal, const QColor& under = Qt::black)
{
  QOpenGLFramebufferObject fbo(CLIP_SIZE, CLIP_SIZE);
  fbo.bind();
  glViewport(0, 0, CLIP_SIZE, CLIP_SIZE);
  glClearColor(under.redF(), under.greenF(), under.blueF(), 1);
  glClear(GL_COLOR_BUFFER_BIT);

  yuv.bind();
  const QMatrix4x4 matrix = ShapeRenderer::viewMatrix(QTransform(), QSize(CLIP_SIZE, CLIP_SIZE));
  const bool drawn = ShapeRenderer::drawTriangles(ShapeGeometry::rectangle(QRectF(0, 0, CLIP_SIZE, CLIP_SIZE)),
                                                  matrix, 1.0f, &yuv, false, nullptr, blend);
  yuv.release();

  QImage img = drawn ? fbo.toImage() : QImage();
  fbo.release();
  return img;
}

/// Video implementation fed by hand, to test what VideoImpl does with frames.
class FrameFeeder : public VideoImpl
{
public:
  bool isLive() override { return true; }
  void feed(const QVideoFrame& frame) { _setFrame(frame); }

protected:
  bool _doSeek(qint64) override { return false; }
};

// Keep the real decoded frame for RGB conversion, but make the attempted YUV upload fail.
class FailedYuvFrame : public FrameFeeder
{
public:
  QVideoFrame takeVideoFrame() override
  {
    FrameFeeder::takeVideoFrame();
    return {};
  }
};

class TestFrameVideo : public Video
{
public:
  explicit TestFrameVideo(VideoImpl* frames)
  {
    delete _impl;
    _impl = frames;
  }
};

/// Turns FrameStats on for the life of the object.
struct FrameStatsOn
{
  FrameStatsOn() { FrameStats::setEnabled(true); }
  ~FrameStatsOn() { FrameStats::setEnabled(false); }
};

} // namespace

QString TestVideo::_makeClip(const QString& pixelFormat, int seconds)
{
  QString path = _tmpDir.filePath(QString("quadrants-%1-%2s.mp4").arg(pixelFormat).arg(seconds));
  QString src = QString("color=%3:s=%1x%1:d=%2:r=15").arg(QUADRANT_SIZE).arg(seconds);
  QStringList args = {
    "-y", "-hide_banner", "-loglevel", "error",
    "-f", "lavfi", "-i", src.arg("red"),
    "-f", "lavfi", "-i", src.arg("lime"),
    "-f", "lavfi", "-i", src.arg("blue"),
    "-f", "lavfi", "-i", src.arg("white"),
    "-filter_complex", "[0][1]hstack[t];[2][3]hstack[b];[t][b]vstack",
    "-c:v", "libx264", "-pix_fmt", pixelFormat,
    path
  };
  QProcess proc;
  proc.start(_ffmpeg, args);
  if (!proc.waitForFinished(30000) || proc.exitCode() != 0)
  {
    qWarning() << "ffmpeg failed:" << proc.readAllStandardError();
    return QString();
  }
  return path;
}

void TestVideo::initTestCase()
{
  QVERIFY(_tmpDir.isValid());
  _ffmpeg = QStandardPaths::findExecutable("ffmpeg");
  if (_ffmpeg.isEmpty())
    return; // Video tests will skip.

  for (const QString& fmt : { QString("yuv420p"), QString("yuv444p") })
  {
    QString path = _makeClip(fmt);
    if (!path.isEmpty())
      _clips[fmt] = path;
  }
  _longClip = _makeClip("yuv420p", LONG_CLIP_SECONDS);
}

void TestVideo::decodeFrame_data()
{
  QTest::addColumn<QString>("pixelFormat");
  QTest::newRow("yuv420p") << "yuv420p";
  QTest::newRow("yuv444p") << "yuv444p";
}

void TestVideo::decodeFrame()
{
  QFETCH(QString, pixelFormat);
  if (!_clips.contains(pixelFormat))
    QSKIP("ffmpeg (with libx264) not available to generate test clips");

  VideoPlayerImpl player;
  QVERIFY(player.loadMovie(_clips[pixelFormat]));
  QTRY_VERIFY_WITH_TIMEOUT(player.hasBits(), FRAME_TIMEOUT_MS);

  QCOMPARE(player.getWidth(),  CLIP_SIZE);
  QCOMPARE(player.getHeight(), CLIP_SIZE);

  // Opaque video must come out in a directly uploadable opaque format, with
  // no per-pixel conversion pass (Qt gives RGBA8888_Premultiplied for YUV
  // video, which frameToImage() just relabels as RGBX8888).
  QImage frame = player.getFrameImage();
  QVERIFY2(frame.format() == QImage::Format_RGB32 || frame.format() == QImage::Format_RGBX8888,
           qPrintable(QString("unexpected format %1").arg(frame.format())));

  // Upright, correct colours.
  _checkQuadrants([&](int x, int y) { return QColor(frame.pixel(x, y)); }, "decoded frame");
  if (QTest::currentTestFailed())
    return;
}

void TestVideo::videoBitsChangedFlag()
{
  if (!_clips.contains("yuv420p"))
    QSKIP("ffmpeg (with libx264) not available to generate test clips");

  VideoPlayerImpl player;
  QVERIFY(player.loadMovie(_clips["yuv420p"]));
  QTRY_VERIFY_WITH_TIMEOUT(player.hasBits() && player.bitsHaveChanged(), FRAME_TIMEOUT_MS);

  // Reading consumes the frame...
  QVERIFY(player.getBits() != nullptr);
  QVERIFY(!player.bitsHaveChanged());

  // ...but reading the frame image (thumbnail path) does not.
  QTRY_VERIFY_WITH_TIMEOUT(player.bitsHaveChanged(), FRAME_TIMEOUT_MS); // next frame (15 fps)
  QVERIFY(!player.getFrameImage().isNull());
  QVERIFY(player.bitsHaveChanged());
}

void TestVideo::zeroOrNegativeRateStopsFrames()
{
  if (!_clips.contains("yuv420p"))
    QSKIP("ffmpeg (with libx264) not available to generate test clips");

  VideoPlayerImpl player;
  QVERIFY(player.loadMovie(_clips["yuv420p"]));
  QTRY_VERIFY_WITH_TIMEOUT(player.hasBits(), FRAME_TIMEOUT_MS);

  // At a speed of zero the image stops: no new frame comes.
  player.setRate(0.0);
  QTest::qWait(RATE_SETTLE_MS);
  player.getBits();
  QTest::qWait(STOPPED_WAIT_MS);
  QVERIFY(!player.bitsHaveChanged());

  // A positive speed plays again.
  player.setRate(1.0);
  QTRY_VERIFY_WITH_TIMEOUT(player.bitsHaveChanged(), FRAME_TIMEOUT_MS);

  // A negative speed stops the image too, until videos can play backwards, and is kept.
  player.setRate(-1.0);
  QTest::qWait(RATE_SETTLE_MS);
  player.getBits();
  QTest::qWait(STOPPED_WAIT_MS);
  QVERIFY(!player.bitsHaveChanged());
  QCOMPARE(player.getRate(), -1.0);
}

void TestVideo::glUpload_data()
{
  decodeFrame_data();
}

void TestVideo::glUpload()
{
  QFETCH(QString, pixelFormat);
  if (!_clips.contains(pixelFormat))
    QSKIP("ffmpeg (with libx264) not available to generate test clips");

  // Offscreen desktop-GL context.
  QOffscreenSurface surface;
  surface.create();
  QOpenGLContext context;
  if (!context.create() || !context.makeCurrent(&surface))
    QSKIP("No OpenGL context available");
  if (context.isOpenGLES())
    QSKIP("Test needs desktop OpenGL (glGetTexImage)");

  // Decode one frame.
  VideoPlayerImpl player;
  QVERIFY(player.loadMovie(_clips[pixelFormat]));
  QTRY_VERIFY_WITH_TIMEOUT(player.hasBits(), FRAME_TIMEOUT_MS);
  QImage frame = player.getFrameImage().copy(); // detach from the player
  player.setPlayState(false);

  // Make sure the decode wait didn't leave another context current.
  QVERIFY(context.makeCurrent(&surface));

  GLuint tex = 0;
  glGenTextures(1, &tex);
  glBindTexture(GL_TEXTURE_2D, tex);
  glPixelStorei(GL_PACK_ALIGNMENT, 1);

  // Same format/type choice as Video::getBitsFormat()/getBitsType().
  GLenum format, type;
  int allocWidth = 0, allocHeight = 0;

  auto readBack = [&](int w, int h) {
    QByteArray rgba(w * h * 4, 0);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    return rgba;
  };

  // 1. First upload allocates storage.
  Util::glUploadFormat(frame.format(), format, type);
  Util::uploadTextureBits(frame.width(), frame.height(), format, type,
                          frame.constBits(), allocWidth, allocHeight);
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
  QCOMPARE(allocWidth,  CLIP_SIZE);
  QCOMPARE(allocHeight, CLIP_SIZE);

  QByteArray rgba = readBack(CLIP_SIZE, CLIP_SIZE);
  auto texelAt = [&](int x, int y) {
    const uchar* p = reinterpret_cast<const uchar*>(rgba.constData()) + (y * CLIP_SIZE + x) * 4;
    return QColor(p[0], p[1], p[2]);
  };
  _checkQuadrants(texelAt, "uploaded texture");
  if (QTest::currentTestFailed())
    return;

  // 2. Same-size upload updates in place (glTexSubImage2D path).
  QImage green(frame.size(), QImage::Format_RGB32);
  green.fill(QColor(0, 255, 0));
  Util::glUploadFormat(green.format(), format, type); // BGRA path
  Util::uploadTextureBits(green.width(), green.height(), format, type,
                          green.constBits(), allocWidth, allocHeight);
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
  QCOMPARE(allocWidth, CLIP_SIZE);
  rgba = readBack(CLIP_SIZE, CLIP_SIZE);
  QVERIFY2(_colorsClose(texelAt(10, 10), QColor(0, 255, 0)),
           qPrintable("in-place update: got " + _colorString(texelAt(10, 10))));

  // 3. A size change reallocates.
  QImage small(32, 16, QImage::Format_RGBX8888);
  small.fill(QColor(255, 0, 0));
  Util::glUploadFormat(small.format(), format, type); // RGBA path
  Util::uploadTextureBits(small.width(), small.height(), format, type,
                          small.constBits(), allocWidth, allocHeight);
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
  QCOMPARE(allocWidth,  32);
  QCOMPARE(allocHeight, 16);
  GLint texWidth = 0;
  glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &texWidth);
  QCOMPARE(texWidth, 32);
  {
    QByteArray smallRgba(32 * 16 * 4, 0);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, smallRgba.data());
    const uchar* p = reinterpret_cast<const uchar*>(smallRgba.constData());
    QVERIFY2(_colorsClose(QColor(p[0], p[1], p[2]), QColor(255, 0, 0)),
             qPrintable("RGBA path: got " + _colorString(QColor(p[0], p[1], p[2]))));
  }

  glDeleteTextures(1, &tex);
  context.doneCurrent();
}

void TestVideo::yuvShaderDraw_data()
{
  QTest::addColumn<int>("pixelFormat");
  QTest::addColumn<int>("range");
  const int video = QVideoFrameFormat::ColorRange_Video, full = QVideoFrameFormat::ColorRange_Full;
  QTest::newRow("yuv420p video") << int(QVideoFrameFormat::Format_YUV420P) << video;
  QTest::newRow("yuv420p full")  << int(QVideoFrameFormat::Format_YUV420P) << full;
  QTest::newRow("yv12")          << int(QVideoFrameFormat::Format_YV12)    << video;
  QTest::newRow("nv12")          << int(QVideoFrameFormat::Format_NV12)    << video;
  QTest::newRow("nv21")          << int(QVideoFrameFormat::Format_NV21)    << full;
}

void TestVideo::yuvShaderDraw()
{
  QFETCH(int, pixelFormat);
  QFETCH(int, range);

  QOffscreenSurface surface;
  surface.create();
  QOpenGLContext context;
  if (!context.create() || !context.makeCurrent(&surface))
    QSKIP("No OpenGL context available");
  if (context.isOpenGLES())
    QSKIP("The shaders are in GLSL 1.20, for desktop OpenGL");

  QVideoFrame frame = _makeYuvFrame(QVideoFrameFormat::PixelFormat(pixelFormat),
                                    QVideoFrameFormat::ColorRange(range));
  QVERIFY(frame.isValid());
  QVERIFY(YuvTexture::supportsFormat(frame.pixelFormat()));

  YuvTexture yuv;
  QVERIFY(yuv.upload(frame));
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));

  QImage img = _drawYuv(yuv);
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
  _checkQuadrants([&](int x, int y) { return QColor(img.pixel(x, y)); }, "shader output");

  // Re-upload in place.
  QVERIFY(yuv.upload(frame));
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));

  for (GLuint id : yuv.textureIds())
    glDeleteTextures(1, &id);
  context.doneCurrent();
}

void TestVideo::failedYuvUploadUsesCurrentFrame()
{
  QOffscreenSurface surface;
  surface.create();
  QOpenGLContext context;
  if (!context.create() || !context.makeCurrent(&surface) || context.isOpenGLES() || !YuvTexture::isAvailable())
    QSKIP("Needs the desktop OpenGL YUV path");

  auto* frames = new FailedYuvFrame;
  TestFrameVideo video(frames);
  QVideoFrame black(QVideoFrameFormat(QSize(CLIP_SIZE, CLIP_SIZE), QVideoFrameFormat::Format_RGBX8888));
  QVERIFY(black.map(QVideoFrame::WriteOnly));
  memset(black.bits(0), 0, black.mappedBytes(0));
  black.unmap();
  frames->feed(black);
  video.update();
  video.bind();

  frames->feed(_makeYuvFrame(QVideoFrameFormat::Format_NV12, QVideoFrameFormat::ColorRange_Video));
  QVERIFY(frames->hasVideoFrame());
  video.bind();
  QVERIFY(!frames->bitsHaveChanged());
  QVERIFY(!video.boundYuv());
  QImage pixels(CLIP_SIZE, CLIP_SIZE, QImage::Format_RGBA8888);
  glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.bits());
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
  _checkQuadrants([&](int x, int y) { return pixels.pixelColor(x, y); }, "RGB fallback");
}

void TestVideo::decodedYuvShaderDraw()
{
  if (!_clips.contains("yuv420p"))
    QSKIP("ffmpeg (with libx264) not available to generate test clips");

  QOffscreenSurface surface;
  surface.create();
  QOpenGLContext context;
  if (!context.create() || !context.makeCurrent(&surface))
    QSKIP("No OpenGL context available");
  if (context.isOpenGLES())
    QSKIP("The shaders are in GLSL 1.20, for desktop OpenGL");

  // Decoded YUV frames are kept unconverted for the GPU path.
  VideoPlayerImpl player;
  QVERIFY(player.loadMovie(_clips["yuv420p"]));
  QTRY_VERIFY_WITH_TIMEOUT(player.hasBits() && player.bitsHaveChanged(), FRAME_TIMEOUT_MS);
  QVERIFY(player.hasVideoFrame());
  QVideoFrame frame = player.takeVideoFrame();
  QVERIFY(!player.bitsHaveChanged());
  player.setPlayState(false);

  QVERIFY(context.makeCurrent(&surface));
  YuvTexture yuv;
  QVERIFY(yuv.upload(frame));
  QImage img = _drawYuv(yuv);
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
  _checkQuadrants([&](int x, int y) { return QColor(img.pixel(x, y)); }, "decoded frame via shader");

  for (GLuint id : yuv.textureIds())
    glDeleteTextures(1, &id);
  context.doneCurrent();
}

void TestVideo::yuvBlendMode()
{
  QOffscreenSurface surface;
  surface.create();
  QOpenGLContext context;
  if (!context.create() || !context.makeCurrent(&surface) || context.isOpenGLES() || !YuvTexture::isAvailable())
    QSKIP("Needs the desktop OpenGL YUV path");

  // The quadrants of a video in Difference over white: each colour inverted.
  YuvTexture yuv;
  QVERIFY(yuv.upload(_makeYuvFrame(QVideoFrameFormat::Format_NV12, QVideoFrameFormat::ColorRange_Video)));
  const QImage img = _drawYuv(yuv, BlendMode::Difference, Qt::white);
  QVERIFY(!img.isNull());
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
  for (const Quadrant& q : QUADRANTS)
  {
    const QColor inverted(255 - q.color.red(), 255 - q.color.green(), 255 - q.color.blue());
    const QColor got(img.pixel(q.x, q.y));
    QVERIFY2(_colorsClose(got, inverted),
             qPrintable(QString("%1 is %2, expected %3").arg(q.name, _colorString(got), _colorString(inverted))));
  }

  for (GLuint id : yuv.textureIds())
    glDeleteTextures(1, &id);
  context.doneCurrent();
}

void TestVideo::cameraFrames()
{
  const QList<QCameraDevice> cameras = QMediaDevices::videoInputs();
  if (cameras.isEmpty())
    QSKIP("No camera available");

  CameraImpl camera;
  if (!camera.loadMovie(QString::fromUtf8(cameras.first().id())))
    QSKIP("Camera could not be started");

  QTRY_VERIFY_WITH_TIMEOUT(camera.hasBits() && camera.bitsHaveChanged(), FRAME_TIMEOUT_MS);

  // Frame is ready for BGRA upload.
  QImage frame = camera.getFrameImage();
  QVERIFY(!frame.isNull());
  QVERIFY2(frame.format() == QImage::Format_RGB32  || frame.format() == QImage::Format_ARGB32 ||
           frame.format() == QImage::Format_RGBX8888 || frame.format() == QImage::Format_RGBA8888,
           qPrintable(QString("unexpected format %1").arg(frame.format())));
  QCOMPARE(camera.getWidth(),  frame.width());
  QCOMPARE(camera.getHeight(), frame.height());

  // Reading consumes the frame; no re-upload until a new one arrives
  // (this used to always report true).
  QVERIFY(camera.getBits() != nullptr);
  QVERIFY(!camera.bitsHaveChanged());
  QTRY_VERIFY_WITH_TIMEOUT(camera.bitsHaveChanged(), FRAME_TIMEOUT_MS);
}

void TestVideo::preparationIsTimedWhenEnabled()
{
  FrameStatsOn on;
  FrameFeeder feeder;
  feeder.feed(_makeYuvFrame(QVideoFrameFormat::Format_NV12, QVideoFrameFormat::ColorRange_Video));

  const FrameStats::Summary summary = feeder.frameStats()->summary();
  QCOMPARE(summary.stages[FrameStats::PREPARE].count, 1);
  QVERIFY(summary.stages[FrameStats::PREPARE].maxNs > 0);
  // The path says where the colours are converted, and from what.
  if (YuvTexture::isAvailable())
    QCOMPARE(summary.path, QString("converted to RGB on the GPU, NV12"));
  else
    QCOMPARE(summary.path, QString("converted to RGB on the CPU, NV12"));

  // An RGB frame needs no conversion.
  QVideoFrame rgb(QVideoFrameFormat(QSize(CLIP_SIZE, CLIP_SIZE), QVideoFrameFormat::Format_RGBX8888));
  feeder.feed(rgb);
  QCOMPARE(feeder.frameStats()->summary().path, QString("RGB, RGBX8888"));
}

void TestVideo::preparationIsNotTimedWhenDisabled()
{
  FrameFeeder feeder;
  feeder.feed(_makeYuvFrame(QVideoFrameFormat::Format_NV12, QVideoFrameFormat::ColorRange_Video));
  QVERIFY(feeder.frameStats()->summary().isEmpty());
}

void TestVideo::replacedFramesAreDropped()
{
  FrameStatsOn on;
  FrameFeeder feeder;
  const QVideoFrame frame = _makeYuvFrame(QVideoFrameFormat::Format_NV12, QVideoFrameFormat::ColorRange_Video);

  // The first frame is replaced before anyone takes it.
  feeder.feed(frame);
  feeder.feed(frame);
  QCOMPARE(feeder.frameStats()->summary().dropped, 1);

  // Taken before the next one: not dropped.
  feeder.getFrameImage(); // does not take the frame
  feeder.getBits();
  feeder.feed(frame);
  QCOMPARE(feeder.frameStats()->summary().dropped, 1);
}

void TestVideo::forcedCpuConversion()
{
  if (!YuvTexture::isAvailable())
    QSKIP("YUV frames are already converted on the CPU here");

  VideoImpl::setForceCpuConversion(true);
  FrameStatsOn on;
  FrameFeeder feeder;
  feeder.feed(_makeYuvFrame(QVideoFrameFormat::Format_NV12, QVideoFrameFormat::ColorRange_Video));
  VideoImpl::setForceCpuConversion(false);

  QVERIFY(feeder.hasBits());
  QVERIFY(!feeder.hasVideoFrame());
  QCOMPARE(feeder.frameStats()->summary().path, QString("converted to RGB on the CPU, NV12"));
  _checkQuadrants([&](int x, int y) { return QColor(feeder.getFrameImage().pixel(x, y)); },
                  "frame converted on the CPU");
}

void TestVideo::uploadIsTimedWhenEnabled()
{
  if (!_clips.contains("yuv420p"))
    QSKIP("ffmpeg (with libx264) not available to generate test clips");

  QOffscreenSurface surface;
  surface.create();
  QOpenGLContext context;
  if (!context.create() || !context.makeCurrent(&surface))
    QSKIP("No OpenGL context available");
  if (context.isOpenGLES())
    QSKIP("The shaders are in GLSL 1.20, for desktop OpenGL");

  FrameStatsOn on;
  Video video(_clips["yuv420p"], VIDEO_URI, 1.0);
  QTRY_VERIFY_WITH_TIMEOUT(video.bitsHaveChanged(), FRAME_TIMEOUT_MS);
  video.pause();

  QVERIFY(context.makeCurrent(&surface));
  video.update();
  video.bind();
  video.release();
  QCOMPARE(video.frameStats()->summary().stages[FrameStats::UPLOAD].count, 1);

  // No new frame: nothing to upload.
  if (!video.bitsHaveChanged())
  {
    video.bind();
    video.release();
    QCOMPARE(video.frameStats()->summary().stages[FrameStats::UPLOAD].count, 1);
  }
  context.doneCurrent();
}

void TestVideo::cameraKeepsYuvFrames()
{
  if (!YuvTexture::isAvailable())
    QSKIP("YUV frames are converted on the CPU here");

  FrameStatsOn on;
  CameraImpl camera;
  camera.videoSink()->setVideoFrame(
      _makeYuvFrame(QVideoFrameFormat::Format_NV12, QVideoFrameFormat::ColorRange_Video));

  // Kept for the shader, like the frames of a video file.
  QVERIFY(camera.hasBits());
  QVERIFY(camera.bitsHaveChanged());
  QVERIFY(camera.hasVideoFrame());
  QCOMPARE(camera.getWidth(), CLIP_SIZE);
  QCOMPARE(camera.getHeight(), CLIP_SIZE);
  QCOMPARE(camera.frameStats()->summary().path, QString("converted to RGB on the GPU, NV12"));

  // Thumbnails still get an RGB image, upright and with the right colours.
  const QImage image = camera.getFrameImage();
  _checkQuadrants([&](int x, int y) { return QColor(image.pixel(x, y)); }, "camera frame");

  camera.takeVideoFrame();
  QVERIFY(!camera.bitsHaveChanged());
}

void TestVideo::cameraConvertsOtherFrames()
{
  FrameStatsOn on;
  CameraImpl camera;
  // A red RGB frame (built by hand: QVideoFrame(QImage) needs Qt 6.8).
  QVideoFrame frame(QVideoFrameFormat(QSize(CLIP_SIZE, CLIP_SIZE), QVideoFrameFormat::Format_RGBX8888));
  QVERIFY(frame.map(QVideoFrame::WriteOnly));
  for (int y = 0; y < CLIP_SIZE; y++)
    for (int x = 0; x < CLIP_SIZE; x++) {
      uchar* pixel = frame.bits(0) + y * frame.bytesPerLine(0) + x * 4;
      pixel[0] = 255; // R
      pixel[1] = 0;   // G
      pixel[2] = 0;   // B
      pixel[3] = 255; // X
    }
  frame.unmap();
  camera.videoSink()->setVideoFrame(frame);

  QVERIFY(camera.hasBits());
  QVERIFY(!camera.hasVideoFrame());
  QVERIFY(camera.getBits() != nullptr);
  QVERIFY(!camera.bitsHaveChanged());
  QCOMPARE(camera.getWidth(), CLIP_SIZE);
  QVERIFY(_colorsClose(QColor(camera.getFrameImage().pixel(0, 0)), Qt::red));
}

void TestVideo::durationIsRead()
{
  if (_longClip.isEmpty())
    QSKIP("ffmpeg (with libx264) not available to generate test clips");

  VideoPlayerImpl player;
  QCOMPARE(player.duration(), qint64(0));
  QVERIFY(player.loadMovie(_longClip));
  QTRY_VERIFY_WITH_TIMEOUT(player.duration() > 0, FRAME_TIMEOUT_MS);
  QVERIFY(qAbs(player.duration() - LONG_CLIP_MS) < SEEK_TOLERANCE_MS);
}

void TestVideo::seekMovesPosition()
{
  if (_longClip.isEmpty())
    QSKIP("ffmpeg (with libx264) not available to generate test clips");

  VideoPlayerImpl player;
  QVERIFY(player.loadMovie(_longClip));
  QTRY_VERIFY_WITH_TIMEOUT(player.hasBits() && player.duration() > 0, FRAME_TIMEOUT_MS);
  player.setPlayState(false);

  QVERIFY(player.seekTo(SEEK_TARGET_MS));
  QTRY_VERIFY_WITH_TIMEOUT(qAbs(player.position() - SEEK_TARGET_MS) < SEEK_TOLERANCE_MS, FRAME_TIMEOUT_MS);
}

void TestVideo::seekBeforeLoadIsApplied()
{
  if (_longClip.isEmpty())
    QSKIP("ffmpeg (with libx264) not available to generate test clips");

  // A project that opens and gets a seek at once, before the video is loaded.
  VideoPlayerImpl player;
  QVERIFY(player.loadMovie(_longClip));
  player.setPlayState(false);
  QCOMPARE(player.duration(), qint64(0));
  QVERIFY(player.seekTo(SEEK_TARGET_MS));

  QTRY_VERIFY_WITH_TIMEOUT(player.duration() > 0, FRAME_TIMEOUT_MS);
  QTRY_VERIFY_WITH_TIMEOUT(qAbs(player.position() - SEEK_TARGET_MS) < SEEK_TOLERANCE_MS, FRAME_TIMEOUT_MS);
}

void TestVideo::seekIsBounded()
{
  if (_longClip.isEmpty())
    QSKIP("ffmpeg (with libx264) not available to generate test clips");

  VideoPlayerImpl player;
  QVERIFY(player.loadMovie(_longClip));
  QTRY_VERIFY_WITH_TIMEOUT(player.hasBits() && player.duration() > 0, FRAME_TIMEOUT_MS);
  player.setPlayState(false);

  QVERIFY(player.seekTo(SEEK_TARGET_MS));
  QTRY_VERIFY_WITH_TIMEOUT(qAbs(player.position() - SEEK_TARGET_MS) < SEEK_TOLERANCE_MS, FRAME_TIMEOUT_MS);

  // Before the start: the first frame.
  QVERIFY(player.seekTo(-LONG_CLIP_MS));
  QTRY_VERIFY_WITH_TIMEOUT(player.position() < SEEK_TOLERANCE_MS, FRAME_TIMEOUT_MS);

  // After the end: never beyond the duration.
  QVERIFY(player.seekTo(10 * LONG_CLIP_MS));
  QTest::qWait(RATE_SETTLE_MS);
  QVERIFY(player.position() <= player.duration());
}

void TestVideo::muteKeepsVolume()
{
  if (_longClip.isEmpty())
    QSKIP("ffmpeg (with libx264) not available to generate test clips");

  VideoPlayerImpl player;
  QVERIFY(player.loadMovie(_longClip));
  player.setVolume(TEST_VOLUME);
  QVERIFY(!player.isMuted());

  player.setMuted(true);
  QVERIFY(player.isMuted());
  QCOMPARE(player.getVolume(), TEST_VOLUME);

  player.setMuted(false);
  QVERIFY(!player.isMuted());
  QCOMPARE(player.getVolume(), TEST_VOLUME);

  // Kept when the video is loaded again.
  player.setMuted(true);
  QVERIFY(player.loadMovie(_longClip));
  QVERIFY(player.isMuted());
}

void TestVideo::projectGainScalesThePlayedVolume()
{
  if (_longClip.isEmpty())
    QSKIP("ffmpeg (with libx264) not available to generate test clips");

  // Before a video is loaded, nothing plays.
  VideoPlayerImpl player;
  QCOMPARE(player.outputVolume(), 0.0);

  // The audio output plays at the volume of the video times the gain of the project; the
  // volume of the video does not change.
  QVERIFY(player.loadMovie(_longClip));
  player.setVolume(TEST_VOLUME);
  QVERIFY(qAbs(player.outputVolume() - TEST_VOLUME) < VOLUME_TOLERANCE);
  player.setProjectGain(TEST_PROJECT_GAIN);
  QCOMPARE(player.getVolume(), TEST_VOLUME);
  QVERIFY(qAbs(player.outputVolume() - TEST_VOLUME * TEST_PROJECT_GAIN) < VOLUME_TOLERANCE);

  // A change of the volume of the video is scaled too.
  player.setVolume(2 * TEST_VOLUME);
  QVERIFY(qAbs(player.outputVolume() - 2 * TEST_VOLUME * TEST_PROJECT_GAIN) < VOLUME_TOLERANCE);

  // A silent project, then back at the same level; the mute of the video is another matter.
  player.setProjectGain(0.0);
  QCOMPARE(player.outputVolume(), 0.0);
  QVERIFY(!player.isMuted());
  player.setProjectGain(TEST_PROJECT_GAIN);
  QVERIFY(qAbs(player.outputVolume() - 2 * TEST_VOLUME * TEST_PROJECT_GAIN) < VOLUME_TOLERANCE);

  // Kept when the video is loaded again.
  QVERIFY(player.loadMovie(_longClip));
  QVERIFY(qAbs(player.outputVolume() - 2 * TEST_VOLUME * TEST_PROJECT_GAIN) < VOLUME_TOLERANCE);
}

void TestVideo::generalVolumeReachesEveryVideo()
{
  if (_longClip.isEmpty())
    QSKIP("ffmpeg (with libx264) not available to generate test clips");

  MappingManager manager;
  QSharedPointer<Video> first(new Video(_longClip, VIDEO_URI, 1.0));
  first->setVolume(TEST_VOLUME);
  manager.addSource(first);
  QCOMPARE(first->playedVolume(), TEST_VOLUME);

  // The general volume turns every video down, after a short fade; the volume of each one
  // stays what it was.
  manager.setVolume(TEST_GENERAL_VOLUME);
  const double gain = MappingManager::gainForVolume(TEST_GENERAL_VOLUME);
  QTRY_COMPARE_WITH_TIMEOUT(first->playedVolume(), TEST_VOLUME * gain, FADE_TIMEOUT_MS);
  QCOMPARE(first->getVolume(), TEST_VOLUME);
  QCOMPARE(first->settings()->find("volume")->value().toDouble(), TEST_VOLUME);

  // A video added afterwards plays at the general volume too.
  QSharedPointer<Video> second(new Video(_longClip, VIDEO_URI, 1.0));
  manager.addSource(second);
  QCOMPARE(second->playedVolume(), gain);

  // The general mute silences them all, not at once but by a fade, and gives the sound back
  // at the same level.
  manager.setMuted(true);
  QVERIFY(first->playedVolume() > 0.0);
  QTRY_COMPARE_WITH_TIMEOUT(first->playedVolume(), 0.0, FADE_TIMEOUT_MS);
  QCOMPARE(second->playedVolume(), 0.0);
  QVERIFY(!first->isMuted());
  manager.setMuted(false);
  QTRY_COMPARE_WITH_TIMEOUT(first->playedVolume(), TEST_VOLUME * gain, FADE_TIMEOUT_MS);
  QCOMPARE(second->playedVolume(), gain);
}

void TestVideo::rateKeptAfterSeek()
{
  if (_longClip.isEmpty())
    QSKIP("ffmpeg (with libx264) not available to generate test clips");

  VideoPlayerImpl player;
  QVERIFY(player.loadMovie(_longClip));
  QTRY_VERIFY_WITH_TIMEOUT(player.hasBits() && player.duration() > 0, FRAME_TIMEOUT_MS);
  player.setRate(TEST_RATE);
  QVERIFY(player.seekTo(SEEK_TARGET_MS));
  QTest::qWait(RATE_SETTLE_MS);
  QCOMPARE(player.getRate(), TEST_RATE);
  QCOMPARE(player.playbackRate(), TEST_RATE);
}

void TestVideo::pausedSeekDeliversFrame()
{
  if (_longClip.isEmpty())
    QSKIP("ffmpeg (with libx264) not available to generate test clips");

  VideoPlayerImpl player;
  QVERIFY(player.loadMovie(_longClip));
  QTRY_VERIFY_WITH_TIMEOUT(player.hasBits() && player.duration() > 0, FRAME_TIMEOUT_MS);
  player.setPlayState(false);
  QTest::qWait(RATE_SETTLE_MS);
  player.getBits();
  QTest::qWait(STOPPED_WAIT_MS);
  QVERIFY(!player.bitsHaveChanged());

  // A paused video shows the frame it was sent to.
  QVERIFY(player.seekTo(SEEK_TARGET_MS));
  QTRY_VERIFY_WITH_TIMEOUT(player.bitsHaveChanged(), FRAME_TIMEOUT_MS);
}

void TestVideo::videoSettingsSeekAndMute()
{
  if (_longClip.isEmpty())
    QSKIP("ffmpeg (with libx264) not available to generate test clips");

  Video video(_longClip, VIDEO_URI, 1.0);
  Setting* position = video.settings()->find("position");
  Setting* duration = video.settings()->find("duration");
  Setting* muted = video.settings()->find("muted");
  QVERIFY(position && duration && muted);
  QVERIFY(position->info().isHidden());
  QVERIFY(!position->info().isStored());
  QVERIFY(duration->info().isReadOnly());

  // A seek written before the video is loaded is done once it is.
  QVERIFY(position->setValue(double(SEEK_TARGET_MS) / MM::MILLISECONDS_PER_SECOND));
  QTRY_VERIFY_WITH_TIMEOUT(video.duration() > 0, FRAME_TIMEOUT_MS);
  QVERIFY(qAbs(duration->value().toDouble() - LONG_CLIP_SECONDS) < double(SEEK_TOLERANCE_MS) / MM::MILLISECONDS_PER_SECOND);
  QVERIFY(!duration->setValue(0.0));

  // Seeking from the setting, and skipping back.
  video.pause();
  QTRY_VERIFY_WITH_TIMEOUT(qAbs(position->value().toDouble() - 1.0) < 0.25, FRAME_TIMEOUT_MS);
  QVERIFY(video.skip(-0.5));
  QTRY_VERIFY_WITH_TIMEOUT(qAbs(video.position() - 0.5) < 0.25, FRAME_TIMEOUT_MS);

  // Mute keeps the volume.
  video.setVolume(TEST_VOLUME);
  QVERIFY(muted->setValue(true));
  QVERIFY(video.isMuted());
  QCOMPARE(video.getVolume(), TEST_VOLUME);
  QVERIFY(muted->setValue(false));
  QCOMPARE(video.getVolume(), TEST_VOLUME);
}

void TestVideo::deletedVideoChangesNoSetting()
{
  if (_longClip.isEmpty())
    QSKIP("ffmpeg (with libx264) not available to generate test clips");

  // Stopping the player while it is deleted brings it back to "loaded": announcing it
  // reached the main window while it was being deleted, when MapMap was quit.
  std::unique_ptr<Video> video(new Video(_longClip, VIDEO_URI, 1.0));
  video->play();
  QTRY_VERIFY_WITH_TIMEOUT(video->duration() > 0 && video->position() > 0, FRAME_TIMEOUT_MS);
  QSignalSpy changes(video.get(), &Element::settingChanged);
  video.reset();
  QCOMPARE(changes.count(), 0);
}

void TestVideo::cameraHasNoPlaybackSettings()
{
  // No device is opened: the camera is created without a device id.
  Camera camera;
  for (const char* id : { "position", "duration", "muted", "playing" })
    QVERIFY2(!camera.settings()->find(id), id);
  QVERIFY(!camera.seek(1.0));
  QCOMPARE(camera.position(), 0.0);
}

void TestVideo::pausedAloneStaysPaused()
{
  // Without a file: what is tested is the source, not the player.
  Video video;
  Setting* playing = video.settings()->find(ProjectLabels::PLAYING);
  QVERIFY(playing);
  QVERIFY(!playing->info().isStored());
  QCOMPARE(playing->value().toBool(), true);

  video.play();
  QVERIFY(video.isPlaying());
  QVERIFY(playing->setValue(false));
  QVERIFY(!video.isPlayRequested());
  QVERIFY(!video.isPlaying());

  QVERIFY(playing->setValue(true));
  QVERIFY(video.isPlayRequested());
}

void TestVideo::rateKeptAfterLoop()
{
  if (!_clips.contains("yuv420p"))
    QSKIP("ffmpeg (with libx264) not available to generate test clips");

  // #369: a short video played at 300 % keeps its speed after looping twice.
  VideoPlayerImpl player;
  QVERIFY(player.loadMovie(_clips["yuv420p"]));
  QTRY_VERIFY_WITH_TIMEOUT(player.hasBits() && player.duration() > 0, FRAME_TIMEOUT_MS);
  player.setRate(TEST_RATE);

  // A loop is seen when the position goes back.
  int loops = 0;
  qint64 last = player.position();
  QElapsedTimer timer;
  timer.start();
  while (loops < 2 && timer.elapsed() < FRAME_TIMEOUT_MS)
  {
    QTest::qWait(STOPPED_WAIT_MS / 10);
    player.update();
    const qint64 now = player.position();
    if (now < last)
      loops++;
    last = now;
  }
  QCOMPARE(loops, 2);
  QCOMPARE(player.getRate(), TEST_RATE);
  QCOMPARE(player.playbackRate(), TEST_RATE);
}
