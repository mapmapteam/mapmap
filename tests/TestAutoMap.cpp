/*
 * TestAutoMap.cpp
 *
 * (c) 2026 MapMap contributors
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "TestAutoMap.h"

#include "AutoMapFrameSource.h"
#include "AutoMapScan.h"
#include "Correspondence.h"
#include "GrayCodeDecoder.h"
#include "GrayCodePattern.h"
#include "SyntheticScene.h"

#include <QtMath>

using namespace mmp;

namespace {

// A camera with more points than the output, as a 1080p webcam close to a small scene.
const QSize CAMERA_SIZE(1280, 960);
const QSize OUTPUT_SIZE(640, 360);

// A small camera and output, for the scans that run with the event loop.
const QSize SMALL_CAMERA_SIZE(320, 240);
const QSize SMALL_OUTPUT_SIZE(320, 180);

// What the criteria of the slice ask: more than 99 % of the lit points read, half a pixel of error.
const qreal MINIMUM_READ_SHARE = 0.99;
const qreal MAXIMUM_MEAN_ERROR = 0.5;

// With the two finest series skipped, a point is only known to a square of four pixels by four: a point
// of a square of side 4 is on average 1.53 pixels from its middle (0.3826 times the side).
const int SKIPPED_BITS = 2;
const qreal MAXIMUM_MEAN_ERROR_SKIPPED = 1.6;

// A face lighter than this sends back enough light to be read.
const qreal READABLE_REFLECTANCE = 0.5;

// How far from the middle of a point of the camera its corners are checked.
const qreal POINT_HALF_SIZE = 0.45;

// How long a scan with the event loop may take.
const int SCAN_TIMEOUT_MS = 60000;

/// Films every image of @a pattern in @a scene and decodes them.
GrayCodeDecoder decodeScene(const SyntheticScene& scene, const GrayCodePattern& pattern)
{
  GrayCodeDecoder decoder(pattern);
  for (int i = 0; i < pattern.stepCount(); i++)
    decoder.addImage(i, scene.film(pattern.image(i), i));
  return decoder;
}

/// The scene of the demonstration, filmed by the large camera.
const SyntheticScene& largeScene()
{
  static const SyntheticScene scene = SyntheticScene::blocksOnTable(CAMERA_SIZE, OUTPUT_SIZE);
  return scene;
}

/// The decoding of the large scene with every bit, made once for all the tests that read it.
const GrayCodeDecoder& largeSceneDecoder()
{
  static const GrayCodeDecoder decoder = decodeScene(largeScene(), GrayCodePattern(OUTPUT_SIZE));
  return decoder;
}

/// What a decoding gives on the points of the camera that can be read.
struct Measure {
  int readable = 0; // Points of the camera wholly on a light face, inside the output.
  int read = 0;     // Those of them that were read.
  qreal meanError = 0; // The mean distance to the true point of the output, in pixels of the output.
};

/// Compares @a correspondence with the truth of @a scene.
Measure measure(const SyntheticScene& scene, const Correspondence& correspondence)
{
  Measure result;
  qreal errorSum = 0;
  for (int y = 0; y < scene.cameraSize().height(); y++)
  {
    for (int x = 0; x < scene.cameraSize().width(); x++)
    {
      const QPointF middle(x + 0.5, y + 0.5);
      const int face = scene.faceAt(middle);
      if (face < 0 || scene.faces().at(face).reflectance < READABLE_REFLECTANCE)
        continue;
      // Points across the edge of a face, or of the output, mix two places.
      bool whole = true;
      for (qreal dy : {-POINT_HALF_SIZE, POINT_HALF_SIZE})
        for (qreal dx : {-POINT_HALF_SIZE, POINT_HALF_SIZE})
          if (scene.faceAt(middle + QPointF(dx, dy)) != face || !scene.outputPointAt(middle + QPointF(dx, dy), nullptr))
            whole = false;
      if (!whole)
        continue;

      result.readable++;
      if (!correspondence.isRead(x, y))
        continue;
      result.read++;
      QPointF truth;
      scene.outputPointAt(middle, &truth);
      errorSum += QLineF(truth, correspondence.outputPoint(x, y)).length();
    }
  }
  if (result.read > 0)
    result.meanError = errorSum / result.read;
  return result;
}

/// A camera that never sends an image.
class SilentFrameSource : public AutoMapFrameSource
{
public:
  bool start(QString*) override { return true; }
  void stop() override {}
};

/// The options of a quick scan with the event loop.
AutoMapScan::Options quickOptions(const QSize& outputSize)
{
  AutoMapScan::Options options;
  options.outputSize = outputSize;
  options.countdownSeconds = 1;
  options.countdownStepMs = 10;
  return options;
}

}

void TestAutoMap::grayCodeRoundTrip()
{
  for (quint32 value = 0; value < 4096; value++)
    QCOMPARE(GrayCodePattern::fromGray(GrayCodePattern::toGray(value)), value);
}

void TestAutoMap::neighboursDifferByOneBit()
{
  for (quint32 value = 0; value < 4095; value++)
  {
    const quint32 changed = GrayCodePattern::toGray(value) ^ GrayCodePattern::toGray(value + 1);
    QCOMPARE(qPopulationCount(changed), 1);
  }
}

void TestAutoMap::countsImages()
{
  // As the slice says: 11 bits for 1920 columns and for 1080 rows, two images each, plus white and black.
  const GrayCodePattern full(QSize(1920, 1080));
  QCOMPARE(full.columnBits(), 11);
  QCOMPARE(full.rowBits(), 11);
  QCOMPARE(full.stepCount(), 46);

  const GrayCodePattern skipped(QSize(1920, 1080), SKIPPED_BITS);
  QCOMPARE(skipped.stepCount(), 38);
  QCOMPARE(skipped.step(skipped.stepCount() - 1).bit, SKIPPED_BITS);

  QCOMPARE(full.step(0).kind, PatternStep::White);
  QCOMPARE(full.step(1).kind, PatternStep::Black);
  QCOMPARE(full.step(2).direction, StripeDirection::Columns);
  QCOMPARE(full.step(2).bit, 10);
  QVERIFY(!full.step(2).inverted);
  QVERIFY(full.step(3).inverted);
  QCOMPARE(full.step(24).direction, StripeDirection::Rows);
  QCOMPARE(full.step(24).bit, 10);
  QCOMPARE(full.step(3).name(), QStringLiteral("columns-10-inverse"));

  // Never fewer than one series of stripes in each direction.
  QCOMPARE(GrayCodePattern(QSize(4, 4), 10).stepCount(), 6);
}

void TestAutoMap::drawsStripes()
{
  const GrayCodePattern pattern(QSize(16, 8));
  const QImage white = pattern.image(0);
  QCOMPARE(white.size(), QSize(16, 8));
  QCOMPARE(white.pixelColor(5, 5), QColor(Qt::white));
  QCOMPARE(pattern.image(1).pixelColor(5, 5), QColor(Qt::black));

  // Image 2: the widest vertical stripes, bit 3 of the Gray code: the right half is white.
  const QImage stripes = pattern.image(2);
  QCOMPARE(stripes.pixelColor(7, 3), QColor(Qt::black));
  QCOMPARE(stripes.pixelColor(8, 3), QColor(Qt::white));
  const QImage inverse = pattern.image(3);
  QCOMPARE(inverse.pixelColor(7, 3), QColor(Qt::white));
  QCOMPARE(inverse.pixelColor(8, 3), QColor(Qt::black));

  // Each column is white where its Gray code says so, on every row.
  const QImage finest = pattern.image(2 + 2 * 3);
  for (int x = 0; x < 16; x++)
    for (int y = 0; y < 8; y++)
      QCOMPARE(finest.pixelColor(x, y) == QColor(Qt::white), GrayCodePattern::isWhite(x, 0));
}

void TestAutoMap::decodesScene()
{
  const SyntheticScene& scene = largeScene();
  const GrayCodeDecoder& decoder = largeSceneDecoder();
  QVERIFY(decoder.isComplete());

  const Measure m = measure(scene, decoder.result());
  QVERIFY(m.readable > 100000);
  const qreal readShare = qreal(m.read) / m.readable;
  QVERIFY2(readShare > MINIMUM_READ_SHARE, qPrintable(QString::number(readShare)));
  QVERIFY2(m.meanError < MAXIMUM_MEAN_ERROR, qPrintable(QString::number(m.meanError)));
}

void TestAutoMap::decodesSceneWithSkippedBits()
{
  const SyntheticScene& scene = largeScene();
  const GrayCodePattern pattern(OUTPUT_SIZE, SKIPPED_BITS);
  const Measure m = measure(scene, decodeScene(scene, pattern).result());
  const qreal readShare = qreal(m.read) / m.readable;
  QVERIFY2(readShare > MINIMUM_READ_SHARE, qPrintable(QString::number(readShare)));
  QVERIFY2(m.meanError < MAXIMUM_MEAN_ERROR_SKIPPED, qPrintable(QString::number(m.meanError)));
}

void TestAutoMap::doesNotReadBlackObject()
{
  const SyntheticScene& scene = largeScene();
  const Correspondence correspondence = largeSceneDecoder().result();

  // The black object is the last face; its middle, and the dark wall around the table.
  const QPolygonF black = scene.faces().last().cameraQuad;
  const QPointF middle = black.boundingRect().center();
  QVERIFY(!correspondence.isRead(int(middle.x()), int(middle.y())));
  QVERIFY(!correspondence.isRead(2, 2));
}

void TestAutoMap::decodesTheSameTwice()
{
  const SyntheticScene scene = SyntheticScene::blocksOnTable(SMALL_CAMERA_SIZE, SMALL_OUTPUT_SIZE);
  const GrayCodePattern pattern(SMALL_OUTPUT_SIZE);
  const Correspondence first = decodeScene(scene, pattern).result();
  const Correspondence second = decodeScene(scene, pattern).result();
  QCOMPARE(first.readCount(), second.readCount());
  for (int y = 0; y < SMALL_CAMERA_SIZE.height(); y++)
    for (int x = 0; x < SMALL_CAMERA_SIZE.width(); x++)
      QCOMPARE(first.outputPoint(x, y), second.outputPoint(x, y));
}

void TestAutoMap::refusesImagesOutOfOrder()
{
  const GrayCodePattern pattern(SMALL_OUTPUT_SIZE);
  GrayCodeDecoder decoder(pattern);
  QImage image(SMALL_CAMERA_SIZE, QImage::Format_RGB32);
  image.fill(Qt::gray);
  QVERIFY(!decoder.addImage(1, image));
  QVERIFY(decoder.addImage(0, image));
  QVERIFY(!decoder.addImage(1, image.scaled(10, 10)));
  QCOMPARE(decoder.nextStep(), 1);
  QVERIFY(decoder.result().isEmpty());
}

void TestAutoMap::buildsProjectorView()
{
  const SyntheticScene& scene = largeScene();
  const GrayCodeDecoder& decoder = largeSceneDecoder();
  const QImage view = decoder.result().projectorView(decoder.whiteImage(), AutoMapScan::holeFillPasses(0));
  QCOMPARE(view.size(), OUTPUT_SIZE);

  // Most of the output is seen; the black object and what the blocks hide from the camera are not.
  const qreal share = Correspondence::readShare(view);
  QVERIFY2(share > 0.8 && share < 0.99, qPrintable(QString::number(share)));

  // The middle of the top of block C has its colour under the white light of the projector.
  const QColor blockC = view.pixelColor(qRound(0.51 * OUTPUT_SIZE.width()), qRound(0.70 * OUTPUT_SIZE.height()));
  QCOMPARE(blockC.alpha(), 255);
  const SyntheticScene::Face& faceC = scene.faces().at(4);
  const qreal light = (25 + 200) * faceC.reflectance;
  QVERIFY(qAbs(blockC.red() - light * faceC.color.redF()) < 15);
  QVERIFY(qAbs(blockC.green() - light * faceC.color.greenF()) < 15);
  QVERIFY(qAbs(blockC.blue() - light * faceC.color.blueF()) < 15);

  // The middle of the black object is not read.
  QCOMPARE(view.pixelColor(qRound(0.81 * OUTPUT_SIZE.width()), qRound(0.72 * OUTPUT_SIZE.height())).alpha(), 0);
}

void TestAutoMap::paintsCoverage()
{
  QImage view(4, 2, QImage::Format_ARGB32);
  view.fill(Qt::transparent);
  view.setPixelColor(1, 1, QColor(10, 20, 30));
  QCOMPARE(Correspondence::readShare(view), 1.0 / 8);

  const QColor unread(255, 0, 0, 128);
  const QImage covered = Correspondence::withCoverage(view, unread);
  QCOMPARE(covered.pixelColor(0, 0), unread);
  QCOMPARE(covered.pixelColor(1, 1), QColor(10, 20, 30));
}

void TestAutoMap::scansWithLateCamera()
{
  const SyntheticScene scene = SyntheticScene::blocksOnTable(SMALL_CAMERA_SIZE, SMALL_OUTPUT_SIZE);
  // Three images late, as a webcam: without throwing the first images away, each one would be read as the one before.
  SimulatedFrameSource source(scene, 1, SimulatedFrameSource::DEFAULT_LATENCY_FRAMES);
  int shown = 0;
  AutoMapScan scan(&source, [&shown](const QImage& image) { if (!image.isNull()) shown++; },
                   quickOptions(SMALL_OUTPUT_SIZE));
  QSignalSpy finished(&scan, &AutoMapScan::finished);
  QSignalSpy failed(&scan, &AutoMapScan::failed);
  scan.start();
  QVERIFY(scan.isRunning());
  QTRY_VERIFY_WITH_TIMEOUT(finished.count() + failed.count() > 0, SCAN_TIMEOUT_MS);
  QCOMPARE(failed.count(), 0);
  QVERIFY(!scan.isRunning());
  QCOMPARE(shown, 1 + scan.patternCount());

  const Measure m = measure(scene, scan.correspondence());
  const qreal readShare = qreal(m.read) / m.readable;
  QVERIFY2(readShare > 0.95, qPrintable(QString::number(readShare)));
  QVERIFY2(m.meanError < 1.0, qPrintable(QString::number(m.meanError)));
  QCOMPARE(scan.projectorView().size(), SMALL_OUTPUT_SIZE);
}

void TestAutoMap::failsWithoutSteadyImage()
{
  SilentFrameSource source;
  bool cleared = false;
  AutoMapScan::Options options = quickOptions(SMALL_OUTPUT_SIZE);
  options.patternTimeoutMs = 50;
  AutoMapScan scan(&source, [&cleared](const QImage& image) { cleared = image.isNull(); }, options);
  QSignalSpy failed(&scan, &AutoMapScan::failed);
  scan.start();
  QTRY_COMPARE_WITH_TIMEOUT(failed.count(), 1, SCAN_TIMEOUT_MS);
  QVERIFY(!scan.isRunning());
  // The projection stops with the scan.
  QVERIFY(cleared);
}

void TestAutoMap::failsWhenCameraDoesNotSeeProjection()
{
  SyntheticScene scene = SyntheticScene::blocksOnTable(SMALL_CAMERA_SIZE, SMALL_OUTPUT_SIZE);
  scene.setProjectorLight(0);
  SimulatedFrameSource source(scene, 1, 0);
  AutoMapScan scan(&source, [](const QImage&) {}, quickOptions(SMALL_OUTPUT_SIZE));
  QSignalSpy finished(&scan, &AutoMapScan::finished);
  QSignalSpy failed(&scan, &AutoMapScan::failed);
  scan.start();
  QTRY_COMPARE_WITH_TIMEOUT(failed.count(), 1, SCAN_TIMEOUT_MS);
  QCOMPARE(finished.count(), 0);
}
