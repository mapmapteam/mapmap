/*
 * TestGenerators.cpp
 *
 * Unit tests for the generators (src/core/Generator, Generators), the intermediate
 * image they draw into (src/core/IntermediateImage) and the frame counter.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "TestGenerators.h"

#include "FrameCounter.h"
#include "Generators.h"
#include "IntermediateImage.h"
#include "IsfGenerator.h"
#include "ShaderLibrary.h"
#include "SourceTypes.h"
#include "Palette.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QTemporaryDir>

#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QSignalSpy>
#include <cmath>
#include <memory>

using namespace mmp;

namespace {

/// Side of the images drawn by the tests, in pixels.
const int SIZE = 64;

/// Largest difference allowed on a colour channel, out of 255.
const int TOLERANCE = 2;

/// Time the colour wheel plays between two drawings, in milliseconds.
const int PLAY_MS = 200;

/// Speed of a polar pattern in the tests: one turn per second.
const double ONE_TURN_PER_SECOND_RPM = 60.0;

/// Largest difference allowed on the angle turned, in turns, for the timers of the tests.
const double PHASE_TOLERANCE = 0.05;

/// Largest difference allowed on a colour channel at the centre pixel, which is half a
/// pixel from the centre of the disk.
const int CENTRE_TOLERANCE = 10;

/// Largest saturation, out of 255, of a colour that counts as nearly grey.
const int NEARLY_GREY_SATURATION = 32;

/// Positions in a SIZE × SIZE image: the centre, a point in the upper right, one in the
/// lower right, one in the middle of the top half, and a point at three tenths of the radius.
const int CENTRE = SIZE / 2;
const int QUARTER = SIZE / 4;
const int THREE_QUARTERS = 3 * SIZE / 4;
const int THREE_TENTHS_RADIUS = CENTRE + 3 * CENTRE / 10;

/// Added to palette positions by the colour wheel shader, against rounding.
const double PALETTE_INDEX_EPSILON = 0.0001;

/// Default number of squares of a checker, and of columns and rows of a grid.
const int DEFAULT_COUNT = 4;

/// A generator owned by a test.
typedef std::unique_ptr<Generator> GeneratorPtr;

/// Returns a new generator of a shader shipped with MapMap, such as "checker.fs".
GeneratorPtr shipped(const char* fileName)
{
  const QString id = ShaderLibrary::SHIPPED_ID_PREFIX + QString::fromLatin1(fileName);
  return GeneratorPtr(qobject_cast<Generator*>(SourceTypeRegistry::instance().create(id, NULL_UID)));
}

/// Appends the paths of the settings under node, in declaration order.
void collectLeafPaths(SettingNode* node, QStringList* paths)
{
  if (node->kind() == SettingNode::SettingKind)
    paths->append(node->path());
  else if (node->kind() == SettingNode::GroupKind)
    for (SettingNode* child : static_cast<SettingGroup*>(node)->children())
      collectLeafPaths(child, paths);
  else if (node->kind() == SettingNode::ListKind)
  {
    SettingList* list = static_cast<SettingList*>(node);
    for (int index = 0; index < list->count(); index++)
      collectLeafPaths(list->at(index), paths);
  }
}

/// A colour wheel of size SIZE with the black and white palette.
void makeBlackAndWhite(ColorWheelGenerator& pattern)
{
  pattern.setResolution(SIZE);
  QVERIFY(pattern.settings()->find("palette")->setValue("black_and_white"));
}

/// Sets a setting of a generator.
void set(Generator& generator, const char* id, const QVariant& value)
{
  QVERIFY2(generator.settings()->find(id)->setValue(value), id);
}

/// Returns the paths of the settings of an object, in declaration order.
QStringList leafPaths(const Serializable& object)
{
  QStringList paths;
  collectLeafPaths(object.settings(), &paths);
  return paths;
}

/// Returns the paths of the settings of an object that have no description.
QStringList undescribedPaths(const Serializable& object)
{
  QStringList undescribed;
  for (const QString& path : leafPaths(object))
    if (object.settings()->find(path)->info().description().isEmpty())
      undescribed.append(path);
  return undescribed;
}

/// An OpenGL context made current on an offscreen surface for the life of the object.
struct OffscreenContext
{
  QOffscreenSurface surface;
  QOpenGLContext context;
  bool ok = false;

  explicit OffscreenContext(QOpenGLContext* shareContext = nullptr)
  {
    surface.create();
    context.setShareContext(shareContext);
    ok = context.create() && makeCurrent() && !context.isOpenGLES();
  }
  ~OffscreenContext() { context.doneCurrent(); }

  bool makeCurrent() { return context.makeCurrent(&surface); }
};

/// Draws the generator if due, and returns its image with the top row first.
QImage drawnImage(Generator& generator)
{
  generator.update();
  generator.bind();
  QImage bottomUp(generator.getWidth(), generator.getHeight(), QImage::Format_RGBA8888);
  glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, bottomUp.bits());
  generator.release();

  // OpenGL gives the bottom row first.
  QImage image(bottomUp.size(), bottomUp.format());
  for (int y = 0; y < image.height(); y++)
    memcpy(image.scanLine(y), bottomUp.constScanLine(image.height() - 1 - y), size_t(image.bytesPerLine()));
  return image;
}

bool closeColors(const QColor& a, const QColor& b, int tolerance = TOLERANCE)
{
  return qAbs(a.red() - b.red()) <= tolerance && qAbs(a.green() - b.green()) <= tolerance &&
         qAbs(a.blue() - b.blue()) <= tolerance && qAbs(a.alpha() - b.alpha()) <= tolerance;
}

/// Returns the distance between two angles, in turns, the short way round.
double turnDistance(double a, double b)
{
  const double difference = std::fabs(a - b);
  return std::fmin(difference - std::floor(difference), 1.0 - (difference - std::floor(difference)));
}

QString colorText(const QColor& c)
{
  return QString("(%1, %2, %3, %4)").arg(c.red()).arg(c.green()).arg(c.blue()).arg(c.alpha());
}

/// Checks the colour of a pixel of an image.
#define CHECK_PIXEL(image, x, y, expected) \
  QVERIFY2(closeColors((image).pixelColor((x), (y)), (expected)), \
           qPrintable(QString("pixel (%1, %2) is %3, expected %4").arg(x).arg(y) \
                      .arg(colorText((image).pixelColor((x), (y))), colorText(expected))))

} // namespace

void TestGenerators::initTestCase()
{
  // The shipped shaders, from the sources (see MAPMAP_SHADERS_SOURCE_DIR in tests.pro).
  QVERIFY(ShaderLibrary::loadShipped() >= 2);
}

void TestGenerators::generatorsDeclareTheirSettings()
{
  const QStringList generator = { "id", "name", "locked", "opacity", "x", "y", "resolution_preset", "resolution" };

  GeneratorPtr checkerOwner = shipped("checker.fs");
  Generator& checker = *checkerOwner;
  const QStringList checkerPaths = generator + QStringList { "count", "back_color", "front_color" };
  QCOMPARE(leafPaths(checker), checkerPaths);
  QCOMPARE(undescribedPaths(checker), QStringList());

  GeneratorPtr gridOwner = shipped("grid.fs");
  Generator& grid = *gridOwner;
  const QStringList gridPaths = generator + QStringList { "columns", "rows", "thickness", "back_color", "line_color" };
  QCOMPARE(leafPaths(grid), gridPaths);
  QCOMPARE(undescribedPaths(grid), QStringList());

  ColorWheelGenerator wheel;
  const QStringList wheelPaths = generator
      + QStringList { "geometry", "angular_divisions", "radial_divisions", "grid_blend", "smoothness",
                      "palette", "hue_shift", "radial_saturation", "radial_lightness",
                      "radial_falloff", "radial_reverse", "speed", "reverse" };
  QCOMPARE(leafPaths(wheel), wheelPaths);
  QCOMPARE(undescribedPaths(wheel), QStringList());

  ColorGenerator color;
  const QStringList colorPaths = generator + QStringList { "color" };
  QCOMPARE(leafPaths(color), colorPaths);
  QCOMPARE(undescribedPaths(color), QStringList());

  // Only the polar pattern changes with time.
  QVERIFY(wheel.isAnimated());
  QVERIFY(!checker.isAnimated() && !grid.isAnimated() && !color.isAnimated());
}

void TestGenerators::frameCounterGrows()
{
  const quint64 before = FrameCounter::current();
  FrameCounter::advance();
  QCOMPARE(FrameCounter::current(), before + 1);
}

void TestGenerators::sizeStaysWithinBounds()
{
  GeneratorPtr checkerOwner = shipped("checker.fs");
  Generator& checker = *checkerOwner;
  QCOMPARE(checker.getWidth(), int(Generator::DEFAULT_SIZE));
  QCOMPARE(checker.getHeight(), int(Generator::DEFAULT_SIZE));

  // A plain colour has a smaller image, by default and in its settings.
  ColorGenerator color;
  QCOMPARE(color.getWidth(), int(ColorGenerator::DEFAULT_COLOR_SIZE));
  QCOMPARE(color.settings()->find("resolution")->value().toInt(), int(ColorGenerator::DEFAULT_COLOR_SIZE));
  QCOMPARE(color.settings()->find("resolution")->info().defaultValue().toInt(), int(ColorGenerator::DEFAULT_COLOR_SIZE));

  checker.setResolution(0);
  QCOMPARE(checker.resolution(), 1);
  checker.setResolution(Generator::MAX_SIZE + 1);
  QCOMPARE(checker.getWidth(), int(Generator::MAX_SIZE));
  QCOMPARE(checker.getHeight(), int(Generator::MAX_SIZE));

  // Through the settings, as the inspector, OSC and project files write them. The image
  // stays square.
  QVERIFY(checker.settings()->find("resolution")->setValue(640));
  QCOMPARE(checker.getRect(), QRectF(0, 0, 640, 640));
}

void TestGenerators::resolutionPresets()
{
  GeneratorPtr gridOwner = shipped("grid.fs");
  Generator& grid = *gridOwner;
  Setting* preset = grid.settings()->find("resolution_preset");
  QCOMPARE(preset->value().toString(), QString::number(Generator::DEFAULT_SIZE));

  // A preset sets the side; a side typed by hand shows Custom.
  QVERIFY(preset->setValue("512"));
  QCOMPARE(grid.resolution(), 512);
  set(grid, "resolution", 700);
  QCOMPARE(preset->value().toString(), Generator::CUSTOM_RESOLUTION);
  set(grid, "resolution", 2048);
  QCOMPARE(preset->value().toString(), QString("2048"));

  // Custom brings back the last side typed; without one, it keeps the side, to change.
  QVERIFY(preset->setValue(Generator::CUSTOM_RESOLUTION));
  QCOMPARE(grid.resolution(), 700);
  GeneratorPtr freshOwner = shipped("checker.fs");
  Generator& fresh = *freshOwner;
  QVERIFY(fresh.settings()->find("resolution_preset")->setValue(Generator::CUSTOM_RESOLUTION));
  QCOMPARE(fresh.resolution(), int(Generator::DEFAULT_SIZE));
  QCOMPARE(fresh.settings()->find("resolution_preset")->value().toString(), Generator::CUSTOM_RESOLUTION);

  // The preset is not saved, only the side.
  QJsonObject obj;
  grid.write(obj);
  QCOMPARE(obj.value("resolution").toInt(), 700);
  QVERIFY(!obj.contains("resolution_preset"));
}

void TestGenerators::widthOfEarlierProjectsIsTheResolution()
{
  // Projects written before the image was square give a width and a height: the width is
  // the side, and the height is not written back.
  GeneratorPtr checkerOwner = shipped("checker.fs");
  Generator& checker = *checkerOwner;
  checker.read(QJsonObject { { "className", "CheckerGenerator" }, { "width", 800 }, { "height", 600 } });
  QCOMPARE(checker.resolution(), 800);
  QJsonObject written;
  checker.write(written);
  QCOMPARE(written.value("resolution").toInt(), 800);
  QVERIFY(!written.contains("width"));
  QVERIFY(!written.contains("height"));
}

void TestGenerators::sizeChangeIsSignalled()
{
  GeneratorPtr gridOwner = shipped("grid.fs");
  Generator& grid = *gridOwner;
  QSignalSpy spy(&grid, &Generator::sizeChanged);
  grid.setResolution(800);
  QCOMPARE(spy.count(), 1);
  const QList<QVariant> arguments = spy.takeFirst();
  QCOMPARE(arguments.at(1).toInt(), int(Generator::DEFAULT_SIZE));
  QCOMPARE(arguments.at(2).toInt(), int(Generator::DEFAULT_SIZE));
  QCOMPARE(arguments.at(3).toInt(), 800);
  QCOMPARE(arguments.at(4).toInt(), 800);

  // The same size again changes nothing.
  grid.setResolution(800);
  QCOMPARE(spy.count(), 0);
}

void TestGenerators::colorFillsTheImage()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  const QColor color(10, 200, 30, 128);
  ColorGenerator generator(color);
  generator.setResolution(SIZE);
  const QImage image = drawnImage(generator);
  QCOMPARE(generator.renderCount(), 1);
  CHECK_PIXEL(image, 0, 0, color);
  CHECK_PIXEL(image, SIZE - 1, SIZE - 1, color);
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
}

void TestGenerators::checkerStartsWithFrontColorAtTopLeft()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  GeneratorPtr checkerOwner = shipped("checker.fs");
  Generator& checker = *checkerOwner;
  checker.setResolution(SIZE);
  const QImage image = drawnImage(checker);
  const int square = SIZE / DEFAULT_COUNT;
  const QColor front(Qt::white), back(Qt::black);
  CHECK_PIXEL(image, 0, 0, front);
  CHECK_PIXEL(image, square, 0, back);
  CHECK_PIXEL(image, 0, square, back);
  CHECK_PIXEL(image, square, square, front);
  CHECK_PIXEL(image, SIZE - 1, SIZE - 1, front);

  // Colours and count follow the settings.
  QVERIFY(checker.settings()->find("count")->setValue(2));
  QVERIFY(checker.settings()->find("front_color")->setValue(QColor(Qt::red)));
  const QImage changed = drawnImage(checker);
  CHECK_PIXEL(changed, square, square, QColor(Qt::red));
  CHECK_PIXEL(changed, SIZE / 2, 0, back);
}

void TestGenerators::gridLinesArePixelExact()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  GeneratorPtr gridOwner = shipped("grid.fs");
  Generator& grid = *gridOwner;
  grid.setResolution(SIZE);
  const QImage image = drawnImage(grid);
  const int cell = SIZE / DEFAULT_COUNT;
  const QColor line(Qt::white), back(Qt::black);
  const int middle = cell / 2;

  // A line of one pixel along each border and between the cells.
  CHECK_PIXEL(image, 0, middle, line);
  CHECK_PIXEL(image, 1, middle, back);
  CHECK_PIXEL(image, cell - 1, middle, back);
  CHECK_PIXEL(image, cell, middle, line);
  CHECK_PIXEL(image, cell + 1, middle, back);
  CHECK_PIXEL(image, SIZE - 1, middle, line);
  CHECK_PIXEL(image, SIZE - 2, middle, back);
  CHECK_PIXEL(image, middle, 0, line);
  CHECK_PIXEL(image, middle, SIZE - 1, line);
  CHECK_PIXEL(image, middle, middle, back);

  // Thicker lines grow on both sides of an inner line.
  QVERIFY(grid.settings()->find("thickness")->setValue(3.0));
  const QImage thick = drawnImage(grid);
  CHECK_PIXEL(thick, cell - 2, middle, back);
  CHECK_PIXEL(thick, cell - 1, middle, line);
  CHECK_PIXEL(thick, cell + 1, middle, line);
  CHECK_PIXEL(thick, cell + 2, middle, back);
  CHECK_PIXEL(thick, 2, middle, line);
  CHECK_PIXEL(thick, 3, middle, back);
}

void TestGenerators::stillGeneratorDrawsOnlyWhenChanged()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  GeneratorPtr checkerOwner = shipped("checker.fs");
  Generator& checker = *checkerOwner;
  checker.setResolution(SIZE);
  checker.play();
  checker.update();
  QCOMPARE(checker.renderCount(), 1);
  QVERIFY(!checker.needsRedraw());

  // A new frame does not change a still image.
  FrameCounter::advance();
  checker.update();
  QCOMPARE(checker.renderCount(), 1);

  // A setting does.
  QVERIFY(checker.settings()->find("count")->setValue(8));
  QVERIFY(checker.needsRedraw());
  checker.update();
  QCOMPARE(checker.renderCount(), 2);
  QVERIFY(!checker.needsRedraw());
}

void TestGenerators::animatedGeneratorDrawsOncePerFrameAcrossContexts()
{
  // Two contexts sharing their textures, like the views of MapMap.
  OffscreenContext first;
  if (!first.ok)
    QSKIP("No desktop OpenGL context available");
  OffscreenContext second(&first.context);
  if (!second.ok)
    QSKIP("No second shared OpenGL context available");

  ColorWheelGenerator wheel;
  wheel.setResolution(SIZE);
  wheel.play();
  QVERIFY(wheel.needsRedraw());

  // The first view of a frame draws it, the other only reads it.
  FrameCounter::advance();
  QVERIFY(first.makeCurrent());
  wheel.update();
  QCOMPARE(wheel.renderCount(), 1);
  QVERIFY(second.makeCurrent());
  wheel.update();
  QCOMPARE(wheel.renderCount(), 1);
  QVERIFY(first.makeCurrent());
  wheel.update();
  QCOMPARE(wheel.renderCount(), 1);

  // The next frame draws it again, whichever view paints first.
  FrameCounter::advance();
  QVERIFY(second.makeCurrent());
  wheel.update();
  QCOMPARE(wheel.renderCount(), 2);

  // The other context reads what the first one drew.
  QVERIFY(first.makeCurrent());
  const QImage image = drawnImage(wheel);
  QCOMPARE(wheel.renderCount(), 2);
  QVERIFY(image.pixelColor(SIZE / 2, 0).saturation() > 0);

  // Paused, it is not drawn again.
  wheel.pause();
  QVERIFY(!wheel.needsRedraw());
  FrameCounter::advance();
  wheel.update();
  QCOMPARE(wheel.renderCount(), 2);
}

void TestGenerators::colorWheelTurnsWithTime()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  ColorWheelGenerator wheel;
  wheel.setResolution(SIZE);
  set(wheel, "speed", ONE_TURN_PER_SECOND_RPM);
  const QImage before = drawnImage(wheel);

  wheel.play();
  QTest::qWait(PLAY_MS);
  FrameCounter::advance();
  const QImage after = drawnImage(wheel);

  // The segment at the top shows another colour.
  const int topHueBefore = before.pixelColor(CENTRE, QUARTER).hue();
  const int topHueAfter = after.pixelColor(CENTRE, QUARTER).hue();
  QVERIFY2(topHueBefore != topHueAfter, qPrintable(QString("hue %1 did not change").arg(topHueBefore)));

  // Rewinding goes back to the first image.
  wheel.pause();
  wheel.rewind();
  const QImage rewound = drawnImage(wheel);
  CHECK_PIXEL(rewound, CENTRE, QUARTER, before.pixelColor(CENTRE, QUARTER));
}

void TestGenerators::colorWheelSpeedChangesDoNotJump()
{
  // The angles are compared with the time the generator played, not with the time waited:
  // a busy computer may wait longer than asked.
  ColorWheelGenerator wheel;
  set(wheel, "speed", ONE_TURN_PER_SECOND_RPM);
  wheel.play();
  QTest::qWait(PLAY_MS);

  // Stopping keeps the angle turned so far, and the pattern is then still.
  set(wheel, "speed", 0.0);
  const double stopTime = wheel.time();
  const double stopped = wheel.phase();
  QVERIFY2(turnDistance(stopped, stopTime) < PHASE_TOLERANCE,
           qPrintable(QString("%1 after %2 s").arg(stopped).arg(stopTime)));
  QVERIFY(!wheel.isAnimated());
  QTest::qWait(PLAY_MS);

  // Starting again, in reverse, goes on from there.
  set(wheel, "reverse", true);
  set(wheel, "speed", ONE_TURN_PER_SECOND_RPM);
  const double restartTime = wheel.time();
  QVERIFY(turnDistance(wheel.phase(), stopped) < PHASE_TOLERANCE);
  QVERIFY(wheel.isAnimated());
  QTest::qWait(PLAY_MS);
  set(wheel, "speed", 0.0);
  const double turned = wheel.time() - restartTime;
  QVERIFY2(turnDistance(wheel.phase(), stopped - turned) < PHASE_TOLERANCE,
           qPrintable(QString("%1 after turning back for %2 s").arg(wheel.phase()).arg(turned)));
}

void TestGenerators::colorWheelGeometryPresets()
{
  ColorWheelGenerator pattern;
  QCOMPARE(pattern.geometryPreset(), QString("segments"));
  QCOMPARE(pattern.settings()->find("geometry")->value().toString(), QString("segments"));

  // A preset sets the four geometry settings, and nothing else.
  set(pattern, "hue_shift", 30.0);
  set(pattern, "geometry", "spiral");
  QCOMPARE(pattern.settings()->find("angular_divisions")->value().toInt(), 6);
  QCOMPARE(pattern.settings()->find("radial_divisions")->value().toDouble(), 4.0);
  QCOMPARE(pattern.settings()->find("hue_shift")->value().toDouble(), 30.0);

  // The preset shown follows the settings.
  QSignalSpy spy(&pattern, &Element::settingChanged);
  set(pattern, "radial_divisions", 3.5);
  QCOMPARE(pattern.geometryPreset(), ColorWheelGenerator::CUSTOM_GEOMETRY);
  bool geometryNotified = false;
  for (const QList<QVariant>& arguments : spy)
    geometryNotified = geometryNotified || arguments.at(1).toString() == "geometry";
  QVERIFY(geometryNotified);
  set(pattern, "radial_divisions", -4.0);
  QCOMPARE(pattern.geometryPreset(), QString("reverse_spiral"));

  set(pattern, "geometry", "checkerboard");
  QCOMPARE(pattern.settings()->find("grid_blend")->value().toDouble(), 1.0);
  QCOMPARE(pattern.settings()->find("angular_divisions")->value().toInt(), 12);
  QCOMPARE(pattern.settings()->find("radial_divisions")->value().toDouble(), 6.0);

  // Custom brings back the last geometry of the user's own.
  set(pattern, "geometry", ColorWheelGenerator::CUSTOM_GEOMETRY);
  QCOMPARE(pattern.settings()->find("geometry")->value().toString(), ColorWheelGenerator::CUSTOM_GEOMETRY);
  QCOMPARE(pattern.settings()->find("angular_divisions")->value().toInt(), 6);
  QCOMPARE(pattern.settings()->find("radial_divisions")->value().toDouble(), 3.5);
  QCOMPARE(pattern.settings()->find("grid_blend")->value().toDouble(), 0.0);

  // Without one, Custom keeps the geometry, to change.
  ColorWheelGenerator fresh;
  set(fresh, "geometry", ColorWheelGenerator::CUSTOM_GEOMETRY);
  QCOMPARE(fresh.settings()->find("geometry")->value().toString(), ColorWheelGenerator::CUSTOM_GEOMETRY);
  QCOMPARE(fresh.settings()->find("angular_divisions")->value().toInt(), ColorWheelGenerator::DEFAULT_ANGULAR_DIVISIONS);

  // A custom geometry read from a project is the one Custom brings back.
  QJsonObject obj;
  pattern.write(obj);
  ColorWheelGenerator reread;
  reread.read(obj);
  set(reread, "geometry", "segments");
  set(reread, "geometry", ColorWheelGenerator::CUSTOM_GEOMETRY);
  QCOMPARE(reread.settings()->find("radial_divisions")->value().toDouble(), 3.5);
}

void TestGenerators::colorWheelPalettes()
{
  ColorWheelGenerator pattern;
  QCOMPARE(pattern.paletteColors().size(), 12);
  QCOMPARE(pattern.paletteColors().first(), QColor(Qt::red));

  // A preset replaces the colours.
  set(pattern, "palette", "triadic");
  QCOMPARE(pattern.paletteColors().size(), 3);
  QCOMPARE(pattern.paletteColors(), Palette::presetColors("triadic"));

  // Every preset has colours, within the size a shader receives.
  for (const SettingOption& option : Palette::presetOptions())
  {
    const QVector<QColor> colors = Palette::presetColors(option.id);
    QVERIFY2(!colors.isEmpty(), qPrintable(option.id));
    QVERIFY(colors.size() <= Palette::MAX_SIZE);
  }
}

void TestGenerators::colorWheelPaletteClosesTheCircle()
{
  // One colour per segment, two alternating colours, every other colour, none at all.
  QCOMPARE(ColorWheelGenerator::paletteScale(12, 12), 1.0);
  QCOMPARE(ColorWheelGenerator::paletteScale(12, 2), 1.0);
  QCOMPARE(ColorWheelGenerator::paletteScale(6, 12), 2.0);
  QCOMPARE(ColorWheelGenerator::paletteScale(0, 5), 1.0);

  // Three colours on 25 divisions: a whole number of cycles, skipping two entries.
  QCOMPARE(ColorWheelGenerator::paletteScale(25, 3), 27.0 / 25.0);

  for (int divisions = 1; divisions <= 64; divisions++)
    for (int size = 1; size <= Palette::MAX_SIZE; size++)
    {
      // Around the circle, the palette always goes round a whole number of times.
      const double scale = ColorWheelGenerator::paletteScale(divisions, size);
      const double turns = scale * divisions / size;
      QVERIFY(qAbs(turns - qRound(turns)) < 1e-9 && qRound(turns) >= 1);

      // Neighbours never have the same colour, but with two colours on an odd number of
      // divisions, or with one colour.
      if (size == 1 || (size == 2 && divisions % 2 == 1) || divisions == 1)
        continue;
      for (int k = 0; k < divisions; k++)
      {
        const int entry = int(std::floor(k * scale + PALETTE_INDEX_EPSILON)) % size;
        const int next = int(std::floor((k + 1) * scale + PALETTE_INDEX_EPSILON)) % size;
        QVERIFY2(entry != next, qPrintable(QString("%1 divisions, %2 colours, division %3")
                                           .arg(divisions).arg(size).arg(k)));
      }
    }
}

void TestGenerators::colorWheelSavesItsPalette()
{
  ColorWheelGenerator pattern;
  set(pattern, "palette", "complementary");
  QJsonObject obj;
  pattern.write(obj);
  QCOMPARE(obj.value("palette").toString(), QString("complementary"));
  QVERIFY(!obj.contains("colors"));
  QVERIFY(!obj.contains("geometry"));

  // The colours come from the preset.
  ColorWheelGenerator reread;
  reread.read(obj);
  QCOMPARE(reread.paletteColors(), Palette::presetColors("complementary"));
}

void TestGenerators::colorWheelGeometries()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  const QColor white(Qt::white), black(Qt::black), grey(128, 128, 128);

  // Two segments: white above, black below, up to the corners of the image.
  ColorWheelGenerator pattern;
  makeBlackAndWhite(pattern);
  set(pattern, "angular_divisions", 2);
  QImage image = drawnImage(pattern);
  CHECK_PIXEL(image, THREE_QUARTERS, QUARTER, white);
  CHECK_PIXEL(image, THREE_QUARTERS, THREE_QUARTERS, black);
  CHECK_PIXEL(image, 0, 0, white);
  CHECK_PIXEL(image, SIZE - 1, SIZE - 1, black);

  // Full smoothness: the middle of a segment is half way to the next colour.
  set(pattern, "smoothness", 1.0);
  image = drawnImage(pattern);
  CHECK_PIXEL(image, CENTRE, QUARTER, grey);
  set(pattern, "smoothness", 0.0);

  // Concentric rings: white at the centre, black from the second ring.
  set(pattern, "angular_divisions", 0);
  set(pattern, "radial_divisions", 4.0);
  image = drawnImage(pattern);
  CHECK_PIXEL(image, CENTRE, CENTRE, white);
  CHECK_PIXEL(image, THREE_TENTHS_RADIUS, CENTRE, black);

  // A polar checkerboard: the colours alternate along both the angle and the radius.
  set(pattern, "angular_divisions", 2);
  set(pattern, "grid_blend", 1.0);
  image = drawnImage(pattern);
  const int upper = CENTRE - 2;
  const int lower = CENTRE + 2;
  CHECK_PIXEL(image, CENTRE + 1, upper, white);
  CHECK_PIXEL(image, CENTRE + 1, lower, black);
  CHECK_PIXEL(image, THREE_TENTHS_RADIUS, upper, black);
  CHECK_PIXEL(image, THREE_TENTHS_RADIUS, lower, white);
}

void TestGenerators::colorWheelColors()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  // A monochromatic pattern turned to green; greys keep their colour.
  ColorWheelGenerator pattern;
  pattern.setResolution(SIZE);
  set(pattern, "angular_divisions", 0);
  set(pattern, "palette", "monochromatic");
  set(pattern, "hue_shift", 120.0);
  QImage image = drawnImage(pattern);
  const QColor centre = image.pixelColor(CENTRE, CENTRE);
  QVERIFY2(centre.green() > centre.red() && centre.green() > centre.blue(), qPrintable(colorText(centre)));
  set(pattern, "palette", "grayscale");
  image = drawnImage(pattern);
  const QColor grey = image.pixelColor(CENTRE, CENTRE);
  QVERIFY(qAbs(grey.red() - grey.green()) <= TOLERANCE && qAbs(grey.green() - grey.blue()) <= TOLERANCE);

  // Radial lightness: a white or a black centre.
  set(pattern, "palette", "spectrum");
  set(pattern, "hue_shift", 0.0);
  set(pattern, "radial_lightness", 1.0);
  QVERIFY(closeColors(drawnImage(pattern).pixelColor(CENTRE, CENTRE), QColor(Qt::white), CENTRE_TOLERANCE));
  set(pattern, "radial_lightness", -1.0);
  QVERIFY(closeColors(drawnImage(pattern).pixelColor(CENTRE, CENTRE), QColor(Qt::black), CENTRE_TOLERANCE));
  set(pattern, "radial_lightness", 0.0);

  // Radial saturation: a grey centre, of the lightness of the colour (red, half light).
  set(pattern, "radial_saturation", 1.0);
  QVERIFY(closeColors(drawnImage(pattern).pixelColor(CENTRE, CENTRE), QColor(128, 128, 128), CENTRE_TOLERANCE));

  // Reversed, the circumference is grey and the centre keeps its colour.
  set(pattern, "radial_reverse", true);
  image = drawnImage(pattern);
  QVERIFY(closeColors(image.pixelColor(CENTRE, CENTRE), QColor(Qt::red), CENTRE_TOLERANCE));
  const QColor edge = image.pixelColor(CENTRE, 1);
  QVERIFY2(edge.saturation() < NEARLY_GREY_SATURATION, qPrintable(colorText(edge)));
}

void TestGenerators::intermediateImageGivesBackTheFramebuffer()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  QOpenGLFunctions* f = gl.context.functions();

  // The caller draws into its own framebuffer, with blending and a viewport of its own.
  GLuint callerFramebuffer = 0, callerTexture = 0;
  glGenTextures(1, &callerTexture);
  glBindTexture(GL_TEXTURE_2D, callerTexture);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, SIZE, SIZE, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
  f->glGenFramebuffers(1, &callerFramebuffer);
  f->glBindFramebuffer(GL_FRAMEBUFFER, callerFramebuffer);
  f->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, callerTexture, 0);
  glViewport(1, 2, 3, 4);
  glEnable(GL_BLEND);

  IntermediateImage image;
  bool blendWhileDrawing = true;
  QVERIFY(image.render(QSize(SIZE, SIZE), [&]() { blendWhileDrawing = glIsEnabled(GL_BLEND); }));
  QVERIFY(!blendWhileDrawing);
  QCOMPARE(image.size(), QSize(SIZE, SIZE));

  GLint framebuffer = 0, viewport[4] = { 0, 0, 0, 0 };
  glGetIntegerv(GL_FRAMEBUFFER_BINDING, &framebuffer);
  glGetIntegerv(GL_VIEWPORT, viewport);
  QCOMPARE(GLuint(framebuffer), callerFramebuffer);
  QCOMPARE(viewport[0], 1);
  QCOMPARE(viewport[1], 2);
  QCOMPARE(viewport[2], 3);
  QCOMPARE(viewport[3], 4);
  QVERIFY(glIsEnabled(GL_BLEND));

  // Nothing to draw into.
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("cannot be drawn without"));
  QVERIFY(!image.render(QSize(), []() {}));

  f->glBindFramebuffer(GL_FRAMEBUFFER, 0);
  f->glDeleteFramebuffers(1, &callerFramebuffer);
  glDeleteTextures(1, &callerTexture);
  for (GLuint id : image.textureIds())
    glDeleteTextures(1, &id);
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
}

void TestGenerators::intermediateImagesTakeTurns()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  IntermediateImage image;
  QCOMPARE(image.texture(), GLuint(0));

  // Each drawing goes to the texture the views are not reading.
  QVERIFY(image.render(QSize(SIZE, SIZE), []() {}));
  const GLuint first = image.texture();
  QVERIFY(image.render(QSize(SIZE, SIZE), []() {}));
  const GLuint second = image.texture();
  QVERIFY(first != 0 && second != 0 && first != second);
  QVERIFY(image.render(QSize(SIZE, SIZE), []() {}));
  QCOMPARE(image.texture(), first);
  QCOMPARE(image.textureIds().size(), 2);

  // The image has mipmaps, for when it is shown smaller.
  image.bind();
  GLint halfWidth = 0, minFilter = 0;
  glGetTexLevelParameteriv(GL_TEXTURE_2D, 1, GL_TEXTURE_WIDTH, &halfWidth);
  glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, &minFilter);
  QCOMPARE(halfWidth, SIZE / 2);
  QCOMPARE(minFilter, GLint(GL_LINEAR_MIPMAP_LINEAR));

  for (GLuint id : image.textureIds())
    glDeleteTextures(1, &id);
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
}

void TestGenerators::drawingIsTimedWhenEnabled()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  FrameStats::setEnabled(true);
  GeneratorPtr checkerOwner = shipped("checker.fs");
  Generator& checker = *checkerOwner;
  checker.setName("timed checker");
  checker.setResolution(SIZE);
  checker.update();
  const FrameStats::Summary summary = checker.frameStats()->summary();
  FrameStats::setEnabled(false);

  QCOMPARE(summary.stages[FrameStats::RENDER].count, 1);
  QCOMPARE(summary.name, QString("timed checker"));
  QVERIFY(summary.path.contains("Checker"));
  QVERIFY(FrameStats::summaryLine(summary).contains("render"));
}

namespace {

/// A shader of every kind of input: the colour of each pixel says their values.
const char* const ALL_INPUTS_SHADER = R"(/*{
  "INPUTS": [
    { "NAME": "tint", "TYPE": "color", "LABEL": "Look/Tint", "DEFAULT": [1.0, 0.0, 0.0, 1.0] },
    { "NAME": "level", "TYPE": "float", "MIN": 0, "MAX": 1, "DEFAULT": 0.5 },
    { "NAME": "mode", "TYPE": "long", "VALUES": [0, 2, 4], "LABELS": ["None", "Some", "Most"], "DEFAULT": 2 },
    { "NAME": "show", "TYPE": "bool", "DEFAULT": true },
    { "NAME": "spot", "TYPE": "point2D", "DEFAULT": [0.25, 0.5] },
    { "NAME": "flash", "TYPE": "event" }
  ]
}*/
void main() {
  if (flash)
    gl_FragColor = vec4(1.0);
  else if (!show)
    gl_FragColor = vec4(0.0, 0.0, 0.0, 1.0);
  else
    gl_FragColor = vec4(tint.r, level, float(mode) / 4.0, spot.x);
}
)";

/// A shader whose blue is the fraction of a time base, advanced by the input speed.
const char* const TIME_BASE_SHADER = R"(/*{
  "INPUTS": [
    { "NAME": "speed", "TYPE": "float", "MIN": 0, "DEFAULT": 0 },
    { "NAME": "backwards", "TYPE": "bool", "DEFAULT": false }
  ],
  "GENERATORS": [
    { "NAME": "position", "TYPE": "time_base", "PARAMS": { "speed": "speed", "reverse": "backwards" } }
  ]
}*/
void main() {
  gl_FragColor = vec4(0.0, 0.0, fract(position), 1.0);
}
)";

/// Speed of the time base in the tests, and the faster speed it changes to.
const double SLOW_SPEED = 1.0;
const double FAST_SPEED = 10.0;

/// Largest difference allowed on a time base, for the timers of the tests.
const double TIME_BASE_TOLERANCE = 0.08;

/// Returns a shader read from a text, as shared by the generators of a kind.
IsfGenerator::ShaderPtr shaderOf(const char* text, const QString& fileName = QStringLiteral("test.fs"))
{
  return IsfGenerator::ShaderPtr(new IsfShader(IsfShader::fromText(text, "test.shaders:" + fileName, fileName)));
}

/// Writes a file in a folder.
void writeFile(const QString& path, const QByteArray& text)
{
  QFile file(path);
  QVERIFY(file.open(QIODevice::WriteOnly));
  file.write(text);
}

} // namespace

void TestGenerators::isfGeneratorDeclaresItsInputs()
{
  const IsfGenerator::ShaderPtr shader = shaderOf(ALL_INPUTS_SHADER, "all-inputs.fs");
  QVERIFY2(shader->isValid(), qPrintable(shader->error()));
  IsfGenerator generator(shader);
  QCOMPARE(generator.typeName(), QString("test.shaders:all-inputs.fs"));
  QCOMPARE(generator.generatorName(), QString("All Inputs"));

  const QStringList common = { "id", "name", "locked", "opacity", "x", "y", "resolution_preset", "resolution" };
  QCOMPARE(leafPaths(generator), common + QStringList({ "tint", "level", "mode", "show", "spot", "flash" }));
  QCOMPARE(generator.settings()->find("tint")->info().displayGroup(), QString("look"));
  QCOMPARE(generator.settings()->displayGroups().size(), 1);
  QCOMPARE(generator.settings()->find("mode")->value().toString(), QString("some"));

  // Without TIME nor a time base, the image changes only with its settings.
  QVERIFY(!generator.isAnimated());
}

void TestGenerators::isfGeneratorDrawsItsInputs()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  IsfGenerator generator(shaderOf(ALL_INPUTS_SHADER));
  generator.setResolution(SIZE);
  CHECK_PIXEL(drawnImage(generator), 0, 0, QColor(255, 128, 128, 64));

  set(generator, "tint", QColor(0, 0, 0));
  set(generator, "level", 1.0);
  set(generator, "mode", "most");
  set(generator, "spot", QPointF(1.0, 0.0));
  CHECK_PIXEL(drawnImage(generator), 0, 0, QColor(0, 255, 255, 255));

  set(generator, "show", false);
  CHECK_PIXEL(drawnImage(generator), SIZE - 1, SIZE - 1, QColor(0, 0, 0, 255));

  // An event is true for one frame, then false again.
  set(generator, "show", true);
  set(generator, "flash", true);
  CHECK_PIXEL(drawnImage(generator), 0, 0, QColor(255, 255, 255, 255));
  QCOMPARE(generator.settings()->find("flash")->value().toBool(), false);
  CHECK_PIXEL(drawnImage(generator), 0, 0, QColor(0, 255, 255, 255));
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
}

void TestGenerators::isfGeneratorMakesItsIcon()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  IsfGenerator generator(shaderOf(ALL_INPUTS_SHADER));
  QSignalSpy iconChanged(&generator, &Source::iconChanged);
  QVERIFY(generator.needsRedraw());
  drawnImage(generator);
  QCOMPARE(iconChanged.count(), 1);
  QVERIFY(!generator.needsRedraw());
  const QImage icon = generator.getIcon().pixmap(MM::MAPPING_LIST_ICON_SIZE).toImage();
  QVERIFY(!icon.isNull());
  QVERIFY(closeColors(icon.pixelColor(0, 0), QColor(255, 128, 128, 64)));
}

void TestGenerators::isfGeneratorSavesItsSettings()
{
  const IsfGenerator::ShaderPtr shader = shaderOf(ALL_INPUTS_SHADER);
  IsfGenerator generator(shader);
  set(generator, "spot", QPointF(0.75, 0.125));
  set(generator, "mode", "most");
  QJsonObject saved;
  generator.write(saved);
  QCOMPARE(saved.value(ProjectLabels::CLASS_NAME).toString(), QString("test.shaders:test.fs"));
  QCOMPARE(saved.value("shader_hash").toString(), shader->hash());
  QCOMPARE(saved.value("spot").toArray(), QJsonArray({ 0.75, 0.125 }));
  QCOMPARE(saved.value("mode").toString(), QString("most"));
  QVERIFY(!saved.contains("flash"));

  IsfGenerator read(shader);
  read.read(saved);
  QCOMPARE(read.settings()->find("spot")->value().toPointF(), QPointF(0.75, 0.125));
  QCOMPARE(read.settings()->find("mode")->value().toString(), QString("most"));
  QJsonObject again;
  read.write(again);
  again.remove(ProjectLabels::ID);
  saved.remove(ProjectLabels::ID);
  QCOMPARE(again, saved);

  // A project saved with another version of the file says so.
  saved.insert("shader_hash", "0000");
  IsfGenerator changed(shader);
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("changed since the project was saved"));
  changed.read(saved);
}

void TestGenerators::isfTimeBaseDoesNotJumpWhenSpeedChanges()
{
  IsfGenerator generator(shaderOf(TIME_BASE_SHADER));
  QVERIFY(!generator.isAnimated());
  set(generator, "speed", SLOW_SPEED);
  QVERIFY(generator.isAnimated());

  generator.play();
  QTest::qWait(PLAY_MS);
  const double slowTime = generator.time();

  // Ten times faster: the value reached so far is kept, it does not become ten times larger.
  set(generator, "speed", FAST_SPEED);
  QVERIFY(qAbs(generator.timeBaseValue("position") - slowTime * SLOW_SPEED) < TIME_BASE_TOLERANCE);

  QTest::qWait(PLAY_MS);
  const double fastTime = generator.time();
  set(generator, "backwards", true);
  const double expected = slowTime * SLOW_SPEED + (fastTime - slowTime) * FAST_SPEED;
  QVERIFY2(qAbs(generator.timeBaseValue("position") - expected) < FAST_SPEED * TIME_BASE_TOLERANCE,
           qPrintable(QString("%1, expected %2").arg(generator.timeBaseValue("position")).arg(expected)));

  // Backwards, it goes down; rewound, it starts again from 0.
  QTest::qWait(PLAY_MS);
  set(generator, "speed", 0.0);
  QVERIFY(generator.timeBaseValue("position") < expected);
  generator.rewind();
  QCOMPARE(generator.timeBaseValue("position"), 0.0);
}

void TestGenerators::shaderLibraryRefusesOnlyTheBadFiles()
{
  // The identifiers of the shipped shaders, whatever the order the constants are made in.
  QCOMPARE(ShaderLibrary::SHIPPED_ID_PREFIX, QString("mapmap.shaders:"));
  QVERIFY(ShaderLibrary::SHIPPED_ID_PREFIX.startsWith(IsfShader::SHIPPED_PREFIX));

  QTemporaryDir folder;
  QVERIFY(folder.isValid());
  writeFile(folder.filePath("good.fs"), ALL_INPUTS_SHADER);
  writeFile(folder.filePath("two-passes.fs"), R"(/*{ "PASSES": [ { "TARGET": "a" }, {} ] }*/ void main() {})");
  writeFile(folder.filePath("no-header.fs"), "void main() { gl_FragColor = vec4(1.0); }");
  writeFile(folder.filePath("ignored.txt"), ALL_INPUTS_SHADER);

  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Shader refused: two-passes.fs has 2 passes"));
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Shader refused: no-header.fs"));
  QCOMPARE(ShaderLibrary::loadFolder(folder.path(), "test.library:"), 1);

  SourceTypeRegistry& registry = SourceTypeRegistry::instance();
  QVERIFY(registry.find("test.library:good.fs"));
  QVERIFY(!registry.find("test.library:two-passes.fs"));
  QVERIFY(!registry.find("test.library:no-header.fs"));
  QScopedPointer<Source> source(registry.create("test.library:good.fs", NULL_UID));
  QVERIFY(qobject_cast<IsfGenerator*>(source.data()));
  QCOMPARE(registry.nameOf(source.data()), QString("Good"));
  registry.remove("test.library:good.fs");
}

namespace {

/// The checker and the grid as they were written in C++, before they became shader files.
const char* const REFERENCE_CHECKER =
  "void main() {\n"
  "  float column = floor(isf_FragNormCoord.x * float(count));\n"
  "  float row = floor((1.0 - isf_FragNormCoord.y) * float(count));\n"
  "  gl_FragColor = (mod(column + row, 2.0) < 1.0) ? front_color : back_color;\n"
  "}\n";

const char* const REFERENCE_GRID =
  "bool onLine(float position, float cell, float size, float halfThickness, float count) {\n"
  "  float nearest = clamp(floor(position / cell + 0.5), 0.0, count);\n"
  "  float line = clamp(nearest * cell, halfThickness, size - halfThickness);\n"
  "  float offset = position - line;\n"
  "  return offset > -halfThickness && offset <= halfThickness;\n"
  "}\n"
  "void main() {\n"
  "  vec2 position = vec2(isf_FragNormCoord.x, 1.0 - isf_FragNormCoord.y) * RENDERSIZE;\n"
  "  vec2 cell = RENDERSIZE / vec2(float(columns), float(rows));\n"
  "  float halfThickness = thickness * 0.5;\n"
  "  bool line = onLine(position.x, cell.x, RENDERSIZE.x, halfThickness, float(columns)) ||\n"
  "              onLine(position.y, cell.y, RENDERSIZE.y, halfThickness, float(rows));\n"
  "  gl_FragColor = line ? line_color : back_color;\n"
  "}\n";

/// A generator drawing one of the reference shaders, with the settings of the shader file.
class ReferenceGenerator : public ShaderGenerator
{
public:
  ReferenceGenerator(const char* code, const Generator& model)
    : ShaderGenerator(NULL_UID), _code(code)
  {
    for (SettingNode* node : model.settings()->children())
    {
      const Setting* setting = static_cast<const Setting*>(node);
      if (settings()->find(setting->id()))
        continue;
      settings()->addSetting(setting->info())->setValue(setting->value());
      _addShaderInput(setting->id());
    }
    setResolution(model.resolution());
  }
  QString generatorName() const override { return QStringLiteral("Reference"); }

protected:
  QString _fragmentShader() const override { return QString::fromLatin1(_code); }
  QString _programKey() const override { return QStringLiteral("reference:") + QString::number(qHash(QByteArray(_code))); }

private:
  const char* _code;
};

} // namespace

void TestGenerators::shippedCheckerAndGridDrawAsBefore()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  // Odd sizes and thick lines, where rounding would show.
  const int oddSize = 97;
  GeneratorPtr checker = shipped("checker.fs");
  checker->setResolution(oddSize);
  set(*checker, "count", 7);
  set(*checker, "back_color", QColor(20, 40, 60, 200));
  ReferenceGenerator checkerBefore(REFERENCE_CHECKER, *checker);
  QCOMPARE(drawnImage(*checker), drawnImage(checkerBefore));

  GeneratorPtr grid = shipped("grid.fs");
  grid->setResolution(oddSize);
  set(*grid, "columns", 5);
  set(*grid, "rows", 3);
  set(*grid, "thickness", 2.5);
  set(*grid, "line_color", QColor(0, 255, 0));
  ReferenceGenerator gridBefore(REFERENCE_GRID, *grid);
  QCOMPARE(drawnImage(*grid), drawnImage(gridBefore));
}
