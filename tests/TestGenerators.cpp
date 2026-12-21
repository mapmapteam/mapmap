/*
 * TestGenerators.cpp
 *
 * Unit tests for the generators (src/core/Generator, Generators), the intermediate
 * image they draw into (src/core/IntermediateImage) and the frame counter.
 *
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "TestGenerators.h"

#include "FloatImages.h"
#include "FrameCounter.h"
#include "FrameStats.h"
#include "Generators.h"
#include "IntermediateImage.h"
#include "IsfGenerator.h"
#include "ShaderLibrary.h"
#include "SimulationClock.h"
#include "SourceTypes.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>
#include <QJsonObject>
#include <QTemporaryDir>

#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QSignalSpy>
#include <climits>
#include <cmath>
#include <QtMath>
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

/// Rings of the colour wheel whose flow is tested.
const double RING_COUNT = 8.0;

/// Flow of the colour wheel, in radii per minute: a radius a second.
const double FLOW_RADII_PER_MINUTE = 60.0;

/// Rings a cycle of the flow of the colour wheel moves, as its shader file says.
const double FLOW_CYCLE_RINGS = 12.0;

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


/// Default number of squares of a checker, and of columns and rows of a grid.
const int DEFAULT_COUNT = 4;

/// Odd side of the images of the patterns, where rounding would show, its middle pixel, and
/// a quarter of its side.
const int ODD_SIZE = 97;
const int ODD_MIDDLE = ODD_SIZE / 2;
const int ODD_QUARTER = ODD_SIZE / 4;

/// Largest difference allowed on a colour channel near the end of a smooth gradient, half a
/// pixel from where it has exactly its colour: in OKLab, a channel at 0 rises fast at first.
const int GRADIENT_TOLERANCE = 16;

/// The patterns shipped with MapMap, after the tools to fit shapes.
const char* const PATTERN_FILES[] = { "gradient.fs", "noise.fs" };

/// Default speed of the patterns: one repeat every 10 seconds.
const double DEFAULT_PATTERN_SPEED = 6.0;

/// Seconds in a minute, to give speeds per minute.
const double SECONDS_PER_MINUTE = 60.0;

/// Two colours far from black, white and from each other, to tell them apart.
const QColor ORANGE(240, 120, 0);
const QColor TEAL(0, 128, 160);
const QColor PLUM(120, 30, 90);

/// A generator owned by a test.
typedef std::unique_ptr<Generator> GeneratorPtr;

/// Returns a new generator of a shader shipped with MapMap, such as "checker.fs".
GeneratorPtr shipped(const char* fileName)
{
  const QString id = ShaderLibrary::SHIPPED_ID_PREFIX + QString::fromLatin1(fileName);
  return GeneratorPtr(qobject_cast<Generator*>(SourceTypeRegistry::instance().create(id, NULL_UID)));
}

/// Default number of segments of a colour wheel.
const int DEFAULT_SEGMENTS = 12;

/// A colour wheel owned by a test.
typedef std::unique_ptr<ColorWheelGenerator> WheelPtr;

/// Returns a new colour wheel, read from the shipped shader file.
WheelPtr shippedWheel()
{
  return WheelPtr(qobject_cast<ColorWheelGenerator*>(
      SourceTypeRegistry::instance().create(ColorWheelGenerator::SHADER_ID, NULL_UID)));
}

/// Returns the angle a colour wheel has turned, in turns, between 0 and 1.
double phaseOf(const ColorWheelGenerator& wheel)
{
  return wheel.generatorValue("rotation");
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
  // A square image has one side; a rectangular one a width, a height and their link.
  const QStringList generator = { "id", "name", "locked", "opacity", "x", "y", "resolution_preset", "resolution" };
  const QStringList rectangular = { "id", "name", "locked", "opacity", "x", "y",
                                    "width", "resolution_linked", "height", "resolution_preset" };

  GeneratorPtr checkerOwner = shipped("checker.fs");
  Generator& checker = *checkerOwner;
  const QStringList checkerPaths = rectangular + QStringList { "count", "back_color", "front_color" };
  QCOMPARE(leafPaths(checker), checkerPaths);
  QCOMPARE(undescribedPaths(checker), QStringList());

  GeneratorPtr gridOwner = shipped("grid.fs");
  Generator& grid = *gridOwner;
  const QStringList gridPaths = rectangular + QStringList { "columns", "rows", "thickness", "back_color", "line_color" };
  QCOMPARE(leafPaths(grid), gridPaths);
  QCOMPARE(undescribedPaths(grid), QStringList());

  WheelPtr wheelOwner = shippedWheel();
  ColorWheelGenerator& wheel = *wheelOwner;
  const QStringList wheelPaths = generator
      + QStringList { "geometry", "segments", "rings", "twist", "smoothness",
                      "palette", "hue_shift", "radial_saturation", "radial_lightness",
                      "radial_falloff", "radial_reverse", "speed", "reverse", "flow", "flow_inward" };
  QCOMPARE(leafPaths(wheel), wheelPaths);
  QCOMPARE(undescribedPaths(wheel), QStringList());
  // It turns in revolutions per minute; its rings go by so many times a minute.
  QCOMPARE(wheel.settings()->find("speed")->info().unit(), SettingInfo::RevolutionsPerMinute);
  QCOMPARE(wheel.settings()->find("flow")->info().unit(), SettingInfo::PerMinute);

  ColorGenerator color;
  const QStringList colorPaths = rectangular + QStringList { "color" };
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
  QCOMPARE(color.settings()->find("width")->value().toInt(), int(ColorGenerator::DEFAULT_COLOR_SIZE));
  QCOMPARE(color.settings()->find("height")->info().defaultValue().toInt(), int(ColorGenerator::DEFAULT_COLOR_SIZE));

  checker.setResolution(0);
  QCOMPARE(checker.resolution(), 1);
  checker.setResolution(Generator::MAX_SIZE + 1);
  QCOMPARE(checker.getWidth(), int(Generator::MAX_SIZE));
  QCOMPARE(checker.getHeight(), int(Generator::MAX_SIZE));

  // Through the settings, as the inspector, OSC and project files write them.
  QVERIFY(checker.settings()->find("width")->setValue(640));
  QCOMPARE(checker.getRect(), QRectF(0, 0, 640, 640));
  QVERIFY(checker.settings()->find("height")->setValue(0));
  QCOMPARE(checker.getHeight(), 1);

  // A square image keeps one side.
  GeneratorPtr gradientOwner = shipped("gradient.fs");
  Generator& gradient = *gradientOwner;
  QCOMPARE(gradient.imageShape(), Generator::SquareImage);
  QVERIFY(!gradient.settings()->find("width") && !gradient.settings()->find("height"));
  gradient.setImageSize(800, 300);
  QCOMPARE(gradient.getRect(), QRectF(0, 0, 800, 800));
}

void TestGenerators::rectangularImageFollowsItsLink()
{
  GeneratorPtr checkerOwner = shipped("checker.fs");
  Generator& checker = *checkerOwner;
  QCOMPARE(checker.imageShape(), Generator::RectangularImage);
  QVERIFY(checker.isSizeLinked());

  // Linked, the height follows the width, and the other way round.
  set(checker, "width", 512);
  QCOMPARE(checker.getRect(), QRectF(0, 0, 512, 512));
  set(checker, "height", 300);
  QCOMPARE(checker.getRect(), QRectF(0, 0, 300, 300));

  // Unlinked, each one changes alone.
  set(checker, "resolution_linked", false);
  set(checker, "width", 2048);
  QCOMPARE(checker.getRect(), QRectF(0, 0, 2048, 300));
  QCOMPARE(checker.resolutionPreset(), Generator::CUSTOM_RESOLUTION);

  // Linked again, the proportions of now are kept.
  set(checker, "height", 512);
  set(checker, "resolution_linked", true);
  set(checker, "width", 1024);
  QCOMPARE(checker.getRect(), QRectF(0, 0, 1024, 256));

  // A preset is a square, and the link then keeps a square.
  QVERIFY(checker.settings()->find("resolution_preset")->setValue("512"));
  QCOMPARE(checker.getRect(), QRectF(0, 0, 512, 512));
  set(checker, "width", 600);
  QCOMPARE(checker.getRect(), QRectF(0, 0, 600, 600));

  // The size is saved, not the link; a rectangle opens unlinked, a square linked.
  set(checker, "resolution_linked", false);
  set(checker, "height", 150);
  QJsonObject obj;
  checker.write(obj);
  QCOMPARE(obj.value("width").toInt(), 600);
  QCOMPARE(obj.value("height").toInt(), 150);
  QVERIFY(!obj.contains("resolution_linked"));
  QVERIFY(!obj.contains("resolution"));

  GeneratorPtr readOwner = shipped("checker.fs");
  Generator& read = *readOwner;
  read.read(obj);
  QCOMPARE(read.getRect(), QRectF(0, 0, 600, 150));
  QVERIFY(!read.isSizeLinked());
  QCOMPARE(read.settings()->find("resolution_linked")->value().toBool(), false);
  read.read(QJsonObject { { "width", 700 }, { "height", 700 } });
  QVERIFY(read.isSizeLinked());

  // A project of one side gives it to both.
  read.read(QJsonObject { { "resolution", 333 } });
  QCOMPARE(read.getRect(), QRectF(0, 0, 333, 333));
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
  set(grid, "width", 700);
  QCOMPARE(preset->value().toString(), Generator::CUSTOM_RESOLUTION);
  set(grid, "width", 2048);
  QCOMPARE(preset->value().toString(), QString("2048"));

  // Custom brings back the last side typed; without one, it keeps the side, to change.
  QVERIFY(preset->setValue(Generator::CUSTOM_RESOLUTION));
  QCOMPARE(grid.resolution(), 700);
  GeneratorPtr freshOwner = shipped("checker.fs");
  Generator& fresh = *freshOwner;
  QVERIFY(fresh.settings()->find("resolution_preset")->setValue(Generator::CUSTOM_RESOLUTION));
  QCOMPARE(fresh.resolution(), int(Generator::DEFAULT_SIZE));
  QCOMPARE(fresh.settings()->find("resolution_preset")->value().toString(), Generator::CUSTOM_RESOLUTION);

  // The preset is not saved, only the size.
  QJsonObject obj;
  grid.write(obj);
  QCOMPARE(obj.value("width").toInt(), 700);
  QCOMPARE(obj.value("height").toInt(), 700);
  QVERIFY(!obj.contains("resolution_preset"));

  // A rectangle matches no preset, and Custom brings it back.
  set(grid, "resolution_linked", false);
  set(grid, "height", 300);
  QCOMPARE(preset->value().toString(), Generator::CUSTOM_RESOLUTION);
  QVERIFY(preset->setValue("256"));
  QCOMPARE(grid.getRect(), QRectF(0, 0, 256, 256));
  QVERIFY(preset->setValue(Generator::CUSTOM_RESOLUTION));
  QCOMPARE(grid.getRect(), QRectF(0, 0, 700, 300));
}

void TestGenerators::widthOfEarlierProjectsIsTheResolution()
{
  // Projects written before the image was square give a width and a height. A square
  // image takes the width as its side, and the height is not written back.
  GeneratorPtr gradientOwner = shipped("gradient.fs");
  Generator& gradient = *gradientOwner;
  gradient.read(QJsonObject { { "width", 800 }, { "height", 600 } });
  QCOMPARE(gradient.resolution(), 800);
  QJsonObject written;
  gradient.write(written);
  QCOMPARE(written.value("resolution").toInt(), 800);
  QVERIFY(!written.contains("width"));
  QVERIFY(!written.contains("height"));

  // A rectangular image takes both.
  GeneratorPtr checkerOwner = shipped("checker.fs");
  Generator& checker = *checkerOwner;
  checker.read(QJsonObject { { "className", "CheckerGenerator" }, { "width", 800 }, { "height", 600 } });
  QCOMPARE(checker.getRect(), QRectF(0, 0, 800, 600));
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

void TestGenerators::checkerStretchesItsSquaresOnARectangle()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  // As many cells along the width as along the height, as in MadMapper: four times wider than
  // high on an image four times wider than high, drawn at the size of the image.
  GeneratorPtr checkerOwner = shipped("checker.fs");
  Generator& checker = *checkerOwner;
  checker.setSizeLinked(false);
  checker.setImageSize(4 * SIZE, SIZE);
  const QImage image = drawnImage(checker);
  QCOMPARE(image.size(), QSize(4 * SIZE, SIZE));
  const int cellWidth = 4 * SIZE / DEFAULT_COUNT;
  const int cellHeight = SIZE / DEFAULT_COUNT;
  const QColor front(Qt::white), back(Qt::black);
  CHECK_PIXEL(image, 0, 0, front);
  CHECK_PIXEL(image, cellWidth - 1, cellHeight - 1, front);
  CHECK_PIXEL(image, cellWidth, 0, back);
  CHECK_PIXEL(image, 0, cellHeight, back);
  CHECK_PIXEL(image, cellWidth, cellHeight, front);
  CHECK_PIXEL(image, 4 * SIZE - 1, SIZE - 1, front);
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

  WheelPtr wheelOwner = shippedWheel();
  ColorWheelGenerator& wheel = *wheelOwner;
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

  WheelPtr wheelOwner = shippedWheel();
  ColorWheelGenerator& wheel = *wheelOwner;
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
  WheelPtr wheelOwner = shippedWheel();
  ColorWheelGenerator& wheel = *wheelOwner;
  set(wheel, "speed", ONE_TURN_PER_SECOND_RPM);
  wheel.play();
  QTest::qWait(PLAY_MS);

  // Stopping keeps the angle turned so far, and the pattern is then still.
  set(wheel, "speed", 0.0);
  const double stopTime = wheel.time();
  const double stopped = phaseOf(wheel);
  QVERIFY2(turnDistance(stopped, stopTime) < PHASE_TOLERANCE,
           qPrintable(QString("%1 after %2 s").arg(stopped).arg(stopTime)));
  QVERIFY(!wheel.isAnimated());
  QTest::qWait(PLAY_MS);

  // Starting again, in reverse, goes on from there.
  set(wheel, "reverse", true);
  set(wheel, "speed", ONE_TURN_PER_SECOND_RPM);
  const double restartTime = wheel.time();
  QVERIFY(turnDistance(phaseOf(wheel), stopped) < PHASE_TOLERANCE);
  QVERIFY(wheel.isAnimated());
  QTest::qWait(PLAY_MS);
  set(wheel, "speed", 0.0);
  const double turned = wheel.time() - restartTime;
  QVERIFY2(turnDistance(phaseOf(wheel), stopped - turned) < PHASE_TOLERANCE,
           qPrintable(QString("%1 after turning back for %2 s").arg(phaseOf(wheel)).arg(turned)));
}

void TestGenerators::colorWheelRingsFlow()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  // Concentric rings, which the rotation leaves as they are.
  WheelPtr wheelOwner = shippedWheel();
  ColorWheelGenerator& wheel = *wheelOwner;
  wheel.setResolution(SIZE);
  set(wheel, "segments", 1);
  set(wheel, "rings", RING_COUNT);
  set(wheel, "speed", 0.0);
  set(wheel, "flow", 0.0);
  QVERIFY(!wheel.isAnimated());
  const QImage before = drawnImage(wheel);

  // The flow alone animates the wheel and moves the rings.
  set(wheel, "flow", FLOW_RADII_PER_MINUTE);
  QVERIFY(wheel.isAnimated());
  wheel.play();
  QTest::qWait(PLAY_MS);
  FrameCounter::advance();
  const QImage after = drawnImage(wheel);
  QVERIFY(wheel.generatorValue("expansion") > 0.0);
  QVERIFY(after != before);

  // Rewinding goes back to the first image.
  wheel.pause();
  wheel.rewind();
  QVERIFY(drawnImage(wheel) == before);
}

void TestGenerators::colorWheelFlowKeepsItsSpeed()
{
  // The flow moves the rings by a radius a second, whatever their number: a cycle of
  // FLOW_CYCLE_RINGS rings goes by faster when there are more of them. The cycles are
  // compared with the time the generator played, not with the time waited.
  WheelPtr wheelOwner = shippedWheel();
  ColorWheelGenerator& wheel = *wheelOwner;
  set(wheel, "speed", 0.0);
  set(wheel, "flow", FLOW_RADII_PER_MINUTE);

  // Without rings, nothing flows.
  set(wheel, "rings", 0.0);
  QVERIFY(!wheel.isAnimated());

  // Twelve rings: a cycle a second.
  set(wheel, "rings", FLOW_CYCLE_RINGS);
  QVERIFY(wheel.isAnimated());
  wheel.play();
  QTest::qWait(PLAY_MS);
  set(wheel, "rings", FLOW_CYCLE_RINGS / 2);
  const double changeTime = wheel.time();
  const double reached = wheel.generatorValue("expansion");
  QVERIFY2(turnDistance(reached, changeTime) < PHASE_TOLERANCE,
           qPrintable(QString("%1 after %2 s").arg(reached).arg(changeTime)));

  // Half as many rings, each twice as wide: half a cycle a second, from where it was.
  QTest::qWait(PLAY_MS);
  set(wheel, "flow", 0.0);
  const double played = wheel.time() - changeTime;
  const double now = wheel.generatorValue("expansion");
  QVERIFY2(turnDistance(now, reached + played / 2) < PHASE_TOLERANCE,
           qPrintable(QString("%1 after %2 s more").arg(now).arg(played)));
}

void TestGenerators::colorWheelGeometryPresets()
{
  WheelPtr patternOwner = shippedWheel();
  ColorWheelGenerator& pattern = *patternOwner;
  QCOMPARE(pattern.geometryPreset(), QString("segments"));
  QCOMPARE(pattern.settings()->find("geometry")->value().toString(), QString("segments"));

  // A preset sets the four geometry settings, and nothing else.
  set(pattern, "hue_shift", 30.0);
  set(pattern, "geometry", "spiral");
  QCOMPARE(pattern.settings()->find("segments")->value().toInt(), 6);
  QCOMPARE(pattern.settings()->find("twist")->value().toDouble(), 0.5);
  QCOMPARE(pattern.settings()->find("hue_shift")->value().toDouble(), 30.0);

  // The preset shown follows the settings.
  QSignalSpy spy(&pattern, &Element::settingChanged);
  set(pattern, "twist", 0.25);
  QCOMPARE(pattern.geometryPreset(), ColorWheelGenerator::CUSTOM_GEOMETRY);
  bool geometryNotified = false;
  for (const QList<QVariant>& arguments : spy)
    geometryNotified = geometryNotified || arguments.at(1).toString() == "geometry";
  QVERIFY(geometryNotified);
  set(pattern, "twist", -0.5);
  QCOMPARE(pattern.geometryPreset(), QString("reverse_spiral"));

  set(pattern, "geometry", "checkerboard");
  QCOMPARE(pattern.settings()->find("segments")->value().toInt(), 12);
  QCOMPARE(pattern.settings()->find("rings")->value().toDouble(), 6.0);
  QCOMPARE(pattern.settings()->find("twist")->value().toDouble(), 0.0);

  // Custom brings back the last geometry of the user's own.
  set(pattern, "geometry", ColorWheelGenerator::CUSTOM_GEOMETRY);
  QCOMPARE(pattern.settings()->find("geometry")->value().toString(), ColorWheelGenerator::CUSTOM_GEOMETRY);
  QCOMPARE(pattern.settings()->find("segments")->value().toInt(), 6);
  QCOMPARE(pattern.settings()->find("rings")->value().toDouble(), 0.0);
  QCOMPARE(pattern.settings()->find("twist")->value().toDouble(), 0.25);

  // Without one, Custom keeps the geometry, to change.
  WheelPtr freshOwner = shippedWheel();
  ColorWheelGenerator& fresh = *freshOwner;
  set(fresh, "geometry", ColorWheelGenerator::CUSTOM_GEOMETRY);
  QCOMPARE(fresh.settings()->find("geometry")->value().toString(), ColorWheelGenerator::CUSTOM_GEOMETRY);
  QCOMPARE(fresh.settings()->find("segments")->value().toInt(), DEFAULT_SEGMENTS);

  // A custom geometry read from a project is the one Custom brings back.
  QJsonObject obj;
  pattern.write(obj);
  WheelPtr rereadOwner = shippedWheel();
  ColorWheelGenerator& reread = *rereadOwner;
  reread.read(obj);
  set(reread, "geometry", "segments");
  set(reread, "geometry", ColorWheelGenerator::CUSTOM_GEOMETRY);
  QCOMPARE(reread.settings()->find("twist")->value().toDouble(), 0.25);
}

void TestGenerators::colorWheelReadsFormerGeometry()
{
  // Bands of several segments were spirals, wound by the radial divisions.
  WheelPtr spiral = shippedWheel();
  spiral->read(QJsonObject { { "angular_divisions", 6 }, { "radial_divisions", -2.5 }, { "grid_blend", 0.25 } });
  QCOMPARE(spiral->settings()->find("segments")->value().toInt(), 6);
  QCOMPARE(spiral->settings()->find("rings")->value().toDouble(), 0.0);
  QCOMPARE(spiral->settings()->find("twist")->value().toDouble(), -2.5 / 6);

  // Without segments, the radial divisions were rings.
  WheelPtr rings = shippedWheel();
  rings->read(QJsonObject { { "angular_divisions", 0 }, { "radial_divisions", 8.0 } });
  QCOMPARE(rings->geometryPreset(), QString("concentric_rings"));

  // As cells, they were rings too.
  WheelPtr cells = shippedWheel();
  cells->read(QJsonObject { { "angular_divisions", 12 }, { "radial_divisions", 6.0 }, { "grid_blend", 1.0 } });
  QCOMPARE(cells->geometryPreset(), QString("checkerboard"));

  // A setting given under its new name is kept, and only the new names are written.
  WheelPtr both = shippedWheel();
  both->read(QJsonObject { { "angular_divisions", 6 }, { "segments", 3 } });
  QCOMPARE(both->settings()->find("segments")->value().toInt(), 3);
  QJsonObject written;
  both->write(written);
  QVERIFY(!written.contains("angular_divisions"));
  QVERIFY(!written.contains("radial_divisions"));
  QVERIFY(!written.contains("grid_blend"));
}

void TestGenerators::colorWheelPalettes()
{
  // The palettes of the projects of beta.2, by the same ids.
  WheelPtr pattern = shippedWheel();
  QStringList ids;
  for (const SettingOption& option : pattern->settings()->find("palette")->info().options())
    ids << option.id;
  QCOMPARE(ids, QStringList({ "spectrum", "monochromatic", "grayscale", "black_and_white",
                              "complementary", "analogous", "triadic" }));
  QCOMPARE(pattern->settings()->find("palette")->value().toString(), QString("spectrum"));
}

void TestGenerators::colorWheelPaletteColors_data()
{
  // Each palette on as many segments as it has colours: one colour per segment.
  QTest::addColumn<QString>("palette");
  QTest::addColumn<QList<QColor>>("colors");
  auto hue = [](double degrees) { return QColor::fromHslF(float(degrees / 360.0), 1.0f, 0.5f).toRgb(); };
  auto light = [](double lightness) { return QColor::fromHslF(0.0f, 1.0f, float(lightness)).toRgb(); };
  auto grey = [](double level) { return QColor::fromRgbF(float(level), float(level), float(level)); };
  QList<QColor> spectrum;
  for (int i = 0; i < 12; i++)
    spectrum << hue(30.0 * i);
  QTest::newRow("spectrum") << "spectrum" << spectrum;
  QTest::newRow("monochromatic") << "monochromatic"
      << QList<QColor>({ light(0.2), light(0.44), light(0.68), light(0.8), light(0.56), light(0.32) });
  QTest::newRow("grayscale") << "grayscale"
      << QList<QColor>({ grey(0.0), grey(0.4), grey(0.8), grey(1.0), grey(0.6), grey(0.2) });
  QTest::newRow("black and white") << "black_and_white" << QList<QColor>({ Qt::white, Qt::black });
  QTest::newRow("complementary") << "complementary" << QList<QColor>({ hue(0), hue(180) });
  QTest::newRow("analogous") << "analogous" << QList<QColor>({ hue(330), hue(0), hue(30) });
  QTest::newRow("triadic") << "triadic" << QList<QColor>({ hue(0), hue(120), hue(240) });
}

void TestGenerators::colorWheelPaletteColors()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  QFETCH(QString, palette);
  QFETCH(QList<QColor>, colors);

  WheelPtr pattern = shippedWheel();
  pattern->setResolution(SIZE);
  set(*pattern, "speed", 0.0);
  set(*pattern, "palette", palette);
  set(*pattern, "segments", int(colors.size()));
  const QImage image = drawnImage(*pattern);
  for (int k = 0; k < colors.size(); k++)
  {
    // The middle of segment k, counted counterclockwise from the right.
    const double angle = 2 * M_PI * (k + 0.5) / colors.size();
    const int x = CENTRE + int(std::lround(0.6 * CENTRE * std::cos(angle)));
    const int y = CENTRE - int(std::lround(0.6 * CENTRE * std::sin(angle)));
    CHECK_PIXEL(image, x, y, colors.at(k));
  }
}

void TestGenerators::colorWheelPaletteClosesTheCircle()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  // Around the circle, the palette goes round a whole number of times, and neighbours never
  // have the same colour: three colours on 25 segments skip two entries, spread evenly.
  WheelPtr pattern = shippedWheel();
  pattern->setResolution(SIZE * 4);
  set(*pattern, "speed", 0.0);
  // The shades of the grayscale palette go up and down without repeating one: nine segments
  // skip some, and still never give two neighbours the same.
  const QList<QPair<QString, int>> cases = {
    { "triadic", 4 }, { "triadic", 5 }, { "triadic", 7 }, { "triadic", 25 },
    { "grayscale", 5 }, { "grayscale", 7 }, { "grayscale", 9 }, { "grayscale", 25 },
  };
  for (const auto& paletteCase : cases)
  {
    const int divisions = paletteCase.second;
    set(*pattern, "palette", paletteCase.first);
    set(*pattern, "segments", divisions);
    const QImage image = drawnImage(*pattern);
    const int centre = image.width() / 2;
    QColor previous;
    for (int k = 0; k <= divisions; k++)
    {
      const double angle = 2 * M_PI * (k % divisions + 0.5) / divisions;
      const QColor color = image.pixelColor(centre + int(std::lround(0.8 * centre * std::cos(angle))),
                                            centre - int(std::lround(0.8 * centre * std::sin(angle))));
      if (k > 0)
        QVERIFY2(!closeColors(color, previous),
                 qPrintable(QString("%1 on %2 segments, segment %3").arg(paletteCase.first).arg(divisions).arg(k)));
      previous = color;
    }
  }

  // Two colours cannot alternate around an odd number of segments: they are drawn on the
  // even number below.
  for (const char* palette : { "black_and_white", "complementary" })
  {
    set(*pattern, "palette", palette);
    set(*pattern, "segments", 10);
    const QImage even = drawnImage(*pattern);
    set(*pattern, "segments", 11);
    QVERIFY2(drawnImage(*pattern) == even, palette);

    // A single segment stays whole: one colour all around.
    set(*pattern, "segments", 1);
    const QImage whole = drawnImage(*pattern);
    const int centre = whole.width() / 2;
    CHECK_PIXEL(whole, centre / 2, centre / 2, whole.pixelColor(centre + centre / 2, centre + centre / 2));
  }

  // Six segments of the twelve hues of the spectrum take every other one.
  set(*pattern, "palette", "spectrum");
  set(*pattern, "segments", 6);
  const QImage image = drawnImage(*pattern);
  const int centre = image.width() / 2;
  const double angle = 2 * M_PI * 1.5 / 6;
  const QColor second = image.pixelColor(centre + int(std::lround(0.6 * centre * std::cos(angle))),
                                         centre - int(std::lround(0.6 * centre * std::sin(angle))));
  QVERIFY2(qAbs(second.hue() - 60) <= 2, qPrintable(colorText(second)));
}

void TestGenerators::colorWheelSavesItsPalette()
{
  WheelPtr pattern = shippedWheel();
  set(*pattern, "palette", "complementary");
  QJsonObject obj;
  pattern->write(obj);
  QCOMPARE(obj.value(ProjectLabels::TYPE).toString(), ColorWheelGenerator::SHADER_ID);
  QCOMPARE(obj.value("palette").toString(), QString("complementary"));
  QVERIFY(!obj.contains("colors"));
  QVERIFY(!obj.contains("geometry"));

  WheelPtr reread = shippedWheel();
  reread->read(obj);
  QCOMPARE(reread->settings()->find("palette")->value().toString(), QString("complementary"));
}

void TestGenerators::colorWheelGeometries()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  const QColor white(Qt::white), black(Qt::black), grey(128, 128, 128);

  // Two segments: white above, black below, up to the corners of the image.
  WheelPtr patternOwner = shippedWheel();
  ColorWheelGenerator& pattern = *patternOwner;
  makeBlackAndWhite(pattern);
  set(pattern, "segments", 2);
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

  // A twist of half a turn winds the segments: half way to the corner, the upper left
  // quarter is in the black segment.
  image = drawnImage(pattern);
  CHECK_PIXEL(image, QUARTER, QUARTER, white);
  set(pattern, "twist", 0.5);
  image = drawnImage(pattern);
  CHECK_PIXEL(image, QUARTER, QUARTER, black);
  set(pattern, "twist", 0.0);

  // Concentric rings: white at the centre, black from the second ring.
  set(pattern, "segments", 1);
  set(pattern, "rings", 4.0);
  image = drawnImage(pattern);
  CHECK_PIXEL(image, CENTRE, CENTRE, white);
  CHECK_PIXEL(image, THREE_TENTHS_RADIUS, CENTRE, black);

  // A polar checkerboard: the colours alternate along both the angle and the radius.
  set(pattern, "segments", 2);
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
  WheelPtr patternOwner = shippedWheel();
  ColorWheelGenerator& pattern = *patternOwner;
  pattern.setResolution(SIZE);
  set(pattern, "segments", 1);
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

void TestGenerators::floatImagesAreTriedOnce()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  // Tried in a context of its own: the caller's is current again after.
  const bool supported = FloatImages::isSupported();
  QCOMPARE(QOpenGLContext::currentContext(), &gl.context);
  QCOMPARE(FloatImages::reason().isEmpty(), supported);

  // Remembered: the same answer, without a second try.
  QCOMPARE(FloatImages::isSupported(), supported);
  QCOMPARE(QOpenGLContext::currentContext(), &gl.context);

  // Each machine of the automated builds says what its graphics card does.
  if (supported)
    qInfo("Images of floating-point numbers are drawn into on this machine.");
  else
    qInfo("Images of floating-point numbers are not drawn into on this machine: %s",
          qPrintable(FloatImages::reason()));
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

/// A shader whose blue is an animator at the speed of the input bpm, in cycles per minute.
const char* const ANIMATOR_SHADER = R"(/*{
  "INPUTS": [
    { "NAME": "bpm", "TYPE": "float", "MIN": 0, "DEFAULT": 0 },
    { "NAME": "backwards", "TYPE": "bool", "DEFAULT": false }
  ],
  "GENERATORS": [
    { "NAME": "cycle", "TYPE": "animator", "PARAMS": { "shape": "In", "bpm": "bpm", "reverse": "backwards" } },
    { "NAME": "pulse", "TYPE": "animator", "PARAMS": { "shape": "Cut", "period": 0.0 } }
  ]
}*/
void main() {
  gl_FragColor = vec4(pulse, 0.0, cycle, 1.0);
}
)";

/// One cycle per second, in cycles per minute.
const double ONE_CYCLE_PER_SECOND_BPM = 60.0;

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

namespace {

/// Two passes: the first into an image half as wide and one pixel high, the second reading it.
const char* const TWO_PASSES_SHADER = R"(/*{
  "PASSES": [ { "TARGET": "first", "WIDTH": "$WIDTH/2.0", "HEIGHT": 1 }, { } ]
}*/
void main() {
  if (PASSINDEX == 0)
    gl_FragColor = vec4(0.25, 0.5, 0.75, 1.0);
  else
    gl_FragColor = vec4(IMG_NORM_PIXEL(first, isf_FragNormCoord).rg, IMG_SIZE(first).x / RENDERSIZE.x,
                        IMG_PIXEL(first, vec2(0.5)).b);
}
)";

/// A pass that reads the image it draws into, which is not kept: it reads an empty image.
const char* const SELF_READING_SHADER = R"(/*{
  "PASSES": [ { "TARGET": "first" }, { } ]
}*/
void main() {
  if (PASSINDEX == 0)
    gl_FragColor = IMG_NORM_PIXEL(first, isf_FragNormCoord) + vec4(0.25);
  else
    gl_FragColor = IMG_NORM_PIXEL(first, isf_FragNormCoord);
}
)";

/// A kept image of floating-point numbers that grows by a tenth at each frame, shown divided by 4.
const char* const GROWING_SHADER = R"(/*{
  "PASSES": [ { "TARGET": "state", "PERSISTENT": true, "FLOAT": true }, { } ]
}*/
void main() {
  if (PASSINDEX == 0)
    gl_FragColor = IMG_THIS_PIXEL(state) + vec4(0.1);
  else
    gl_FragColor = IMG_THIS_NORM_PIXEL(state) / 4.0;
}
)";

/// One pass into a kept image, which is then the image shown, as in Life of Vidvox.
const char* const SHOWN_STATE_SHADER = R"(/*{
  "PASSES": [ { "TARGET": "state", "PERSISTENT": true } ]
}*/
void main() { gl_FragColor = IMG_THIS_PIXEL(state) + vec4(0.25); }
)";

/// An image of two pixels, red then green, read a quarter beyond its left edge.
const char* const WRAPPED_SHADER = R"(/*{
  "PASSES": [ { "TARGET": "pair", "WIDTH": 2, "HEIGHT": 1, "GL_TEXTURE_WRAP": "%1" }, { } ]
}*/
void main() {
  if (PASSINDEX == 0)
    gl_FragColor = isf_FragNormCoord.x < 0.5 ? vec4(1.0, 0.0, 0.0, 1.0) : vec4(0.0, 1.0, 0.0, 1.0);
  else
    gl_FragColor = IMG_NORM_PIXEL(pair, vec2(-0.25, 0.5));
}
)";

/// Number of frames a kept image grows in the tests, and by how much at each.
const int GROWING_FRAMES = 12;
const double GROWTH = 0.1;
const double SHOWN_FRACTION = 0.25;

/// Advances the frame and draws the generator, as a view does at each frame.
void drawNextFrame(Generator& generator)
{
  FrameCounter::advance();
  generator.update();
}

} // namespace

void TestGenerators::passesDrawInOrder()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  IsfGenerator generator(shaderOf(TWO_PASSES_SHADER));
  generator.setResolution(SIZE);
  // The second pass reads what the first drew, and the size of its image.
  const QImage image = drawnImage(generator);
  CHECK_PIXEL(image, 0, 0, QColor(64, 128, 128, 191));
  CHECK_PIXEL(image, SIZE - 1, SIZE - 1, QColor(64, 128, 128, 191));
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
}

void TestGenerators::aPassReadsAnEmptyImageForTheOneItDraws()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  // The image a pass draws into cannot be read while it is drawn: the pass reads an empty
  // image of transparent black in its place, not a unit without a texture, which some drivers
  // read as opaque black and macOS reports.
  IsfGenerator generator(shaderOf(SELF_READING_SHADER));
  generator.setResolution(SIZE);
  const QImage image = drawnImage(generator);
  CHECK_PIXEL(image, 0, 0, QColor(64, 64, 64, 64));
  CHECK_PIXEL(image, SIZE - 1, SIZE - 1, QColor(64, 64, 64, 64));
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
}

void TestGenerators::keptImagesGrowFromFrameToFrame()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  if (!FloatImages::isSupported())
    QSKIP("No images of floating-point numbers on this machine");

  IsfGenerator generator(shaderOf(GROWING_SHADER));
  generator.setResolution(SIZE);
  // An image kept from one frame to the next changes at each frame.
  QVERIFY(generator.isAnimated());
  // One generation per frame: the first one, then one per Step.
  set(generator, "speed", 0.0);
  generator.play();
  drawNextFrame(generator);
  for (int i = 1; i < GROWING_FRAMES; i++)
  {
    QVERIFY(generator.settings()->find("step")->setValue(true));
    drawNextFrame(generator);
  }

  // Above 1: an image of 8-bit levels would stop at 1, shown as 64.
  const int shown = qRound(GROWING_FRAMES * GROWTH * SHOWN_FRACTION * 255);
  CHECK_PIXEL(drawnImage(generator), SIZE / 2, SIZE / 2, QColor(shown, shown, shown, shown));
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
}

void TestGenerators::lastPassIntoAKeptImageIsShown()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  IsfGenerator generator(shaderOf(SHOWN_STATE_SHADER));
  generator.setResolution(SIZE);
  set(generator, "speed", 0.0);
  generator.play();
  drawNextFrame(generator);
  CHECK_PIXEL(drawnImage(generator), 0, 0, QColor(64, 64, 64, 64));
  QVERIFY(generator.settings()->find("step")->setValue(true));
  drawNextFrame(generator);
  CHECK_PIXEL(drawnImage(generator), SIZE - 1, 0, QColor(128, 128, 128, 128));
  QCOMPARE(generator.generationCount(), 2);

  // Its image has the size of the image of the generator: another resolution starts again.
  generator.setResolution(2 * SIZE);
  CHECK_PIXEL(drawnImage(generator), 0, 0, QColor(64, 64, 64, 64));
  QCOMPARE(generator.generationCount(), 1);
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
}

void TestGenerators::passImagesFollowTheirWrap()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  // Repeated, a quarter beyond the left edge is the right pixel; otherwise, the left one.
  IsfGenerator repeated(shaderOf(qPrintable(QString::fromLatin1(WRAPPED_SHADER).arg("REPEAT"))));
  repeated.setResolution(SIZE);
  CHECK_PIXEL(drawnImage(repeated), 0, 0, QColor(0, 255, 0));
  IsfGenerator clamped(shaderOf(qPrintable(QString::fromLatin1(WRAPPED_SHADER).arg("CLAMP_TO_EDGE"))));
  clamped.setResolution(SIZE);
  CHECK_PIXEL(drawnImage(clamped), 0, 0, QColor(255, 0, 0));
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
}

namespace {

/// Returns a shader of the folder of the test shaders, tests/fixtures/shaders.
IsfGenerator::ShaderPtr testShader(const char* fileName)
{
  const QString path = QStringLiteral(MAPMAP_TEST_FIXTURES_DIR "/shaders/") + QLatin1String(fileName);
  IsfGenerator::ShaderPtr shader(new IsfShader(IsfShader::fromFile(path, QStringLiteral("test.shaders:") + fileName)));
  if (!shader->isValid())
    qWarning() << shader->error();
  return shader;
}

/// The test shaders: a counter of generations (red: generations, green: those that saw the
/// event poke, blue: the number of the last one), waves on water, an excitable medium.
const char* const COUNTER_FILE = "generation-counter.fs";
const char* const WAVE_FILE = "wave-equation.fs";
const char* const EXCITABLE_FILE = "excitable-medium.fs";

/// Generations per second of the counter, and two frame rates of the preferences.
const double COUNTER_RATE = 60.0;
const double SLOW_FRAME_RATE = 30.0;
const double FAST_FRAME_RATE = 60.0;

/// Seconds played in the tests of the clock.
const double PLAYED_SECONDS = 2.0;

/// Pause of the test of a slow frame, in milliseconds, far longer than two frames.
const int SLOW_FRAME_MS = 300;

/// Frames a simulation stays hidden in the test of its sleep.
const int HIDDEN_FRAMES = 100;

/// Still water as shown, out of 255; a difference that is a wave, in levels; how far from
/// the drop, in pixels of the image shown, the test looks; and the generations it waits.
const int STILL_WATER = 128;
const int WAVE_MARGIN = 3;
const int WAVE_REACH = 12;
const int WAVE_GENERATIONS = 40;

/// Generations of the excitable medium before the test looks at it.
const int EXCITABLE_GENERATIONS = 50;

/// Generations of the counter in the two seconds an icon waits.
const int ICON_WAIT_GENERATIONS = 120;

/// Plays seconds at frames per second through a clock, and returns the generations due.
int playClock(SimulationClock& clock, double seconds, double fps, double speed = 1.0)
{
  FrameCounter::setFramesPerSecond(fps);
  int generations = clock.advance(0.0, speed);
  const int frames = qRound(seconds * fps);
  for (int frame = 1; frame <= frames; frame++)
    generations += clock.advance(frame / fps, speed);
  FrameCounter::setFramesPerSecond(MM::DEFAULT_FRAMES_PER_SECOND);
  return generations;
}

/// Presses a button of a generator.
void press(Generator& generator, const char* id)
{
  QVERIFY2(generator.settings()->find(id)->setValue(true), id);
}

/// Advances a stopped simulation by generations, and returns its image.
QImage advanced(IsfGenerator& simulation, int generations)
{
  for (int i = 0; i < generations; i++)
    simulation.settings()->find("step")->setValue(true);
  return drawnImage(simulation);
}

} // namespace

void TestGenerators::testShadersAreRead()
{
  const IsfGenerator::ShaderPtr counter = testShader(COUNTER_FILE);
  QVERIFY2(counter->isValid(), qPrintable(counter->error()));
  QVERIFY(counter->keepsState());
  QVERIFY(counter->needsFloat());
  QVERIFY(counter->warnings().isEmpty());

  const IsfGenerator::ShaderPtr wave = testShader(WAVE_FILE);
  QVERIFY2(wave->isValid(), qPrintable(wave->error()));
  QVERIFY(wave->needsFloat());
  QCOMPARE(wave->simulation().rate, COUNTER_RATE);
  QVERIFY(wave->warnings().isEmpty());

  // Its states are distinct: kept in an image of 8 bits, shown without a crossfade.
  const IsfGenerator::ShaderPtr excitable = testShader(EXCITABLE_FILE);
  QVERIFY2(excitable->isValid(), qPrintable(excitable->error()));
  QVERIFY(excitable->keepsState());
  QVERIFY(!excitable->needsFloat());
  QVERIFY(!excitable->simulation().blend);
  QCOMPARE(excitable->buffers().first().textureWrap, IsfShader::Repeat);
  QVERIFY(excitable->warnings().isEmpty());
}

void TestGenerators::simulationClockKeepsItsPace()
{
  // The same generations whatever the frame rate.
  SimulationClock clock;
  clock.setRate(COUNTER_RATE);
  QCOMPARE(playClock(clock, PLAYED_SECONDS, SLOW_FRAME_RATE), int(PLAYED_SECONDS * COUNTER_RATE));
  clock.reset();
  QCOMPARE(playClock(clock, PLAYED_SECONDS, FAST_FRAME_RATE), int(PLAYED_SECONDS * COUNTER_RATE));

  // Half as many at half the speed; none at 0.
  clock.reset();
  QCOMPARE(playClock(clock, PLAYED_SECONDS, FAST_FRAME_RATE, 0.5), int(PLAYED_SECONDS * COUNTER_RATE / 2));
  clock.reset();
  QCOMPARE(playClock(clock, PLAYED_SECONDS, FAST_FRAME_RATE, 0.0), 0);

  // Without a rate, one generation per frame at the frame rate of the preferences.
  SimulationClock perFrame;
  QCOMPARE(playClock(perFrame, PLAYED_SECONDS, SLOW_FRAME_RATE), int(PLAYED_SECONDS * SLOW_FRAME_RATE));
}

void TestGenerators::simulationClockDropsWhatItCannotCatchUp()
{
  FrameCounter::setFramesPerSecond(SLOW_FRAME_RATE);
  SimulationClock clock;
  clock.setRate(COUNTER_RATE);
  QCOMPARE(clock.advance(0.0, 1.0), 0);

  // Ten seconds in one frame count as two frames.
  const int twoFrames = int(2 * COUNTER_RATE / SLOW_FRAME_RATE);
  QCOMPARE(clock.advance(10.0, 1.0), twoFrames);

  // Time going back, after a rewind, counts as none; after reset(), the time is only taken.
  QCOMPARE(clock.advance(5.0, 1.0), 0);
  clock.reset();
  QCOMPARE(clock.advance(100.0, 1.0), 0);
  QCOMPARE(clock.fraction(), 0.0);
  FrameCounter::setFramesPerSecond(MM::DEFAULT_FRAMES_PER_SECOND);
}

void TestGenerators::simulationsHaveSpeedResetAndStep()
{
  IsfGenerator simulation(testShader(COUNTER_FILE));
  const QStringList paths = leafPaths(simulation);
  // Before the inputs of the file.
  QVERIFY(paths.indexOf("speed") >= 0);
  QVERIFY(paths.indexOf("speed") < paths.indexOf("reset"));
  QVERIFY(paths.indexOf("reset") < paths.indexOf("step"));
  QVERIFY(paths.indexOf("step") < paths.indexOf("poke"));
  const SettingInfo speed = simulation.settings()->find("speed")->info();
  QCOMPARE(speed.defaultValue().toDouble(), 1.0);
  QCOMPARE(speed.maximum().toDouble(), 2.0);
  QVERIFY(speed.isStored());
  QVERIFY(simulation.settings()->find("reset")->info().isMomentary());
  QVERIFY(simulation.settings()->find("step")->info().isMomentary());

  // Only a shader that keeps an image is a simulation.
  IsfGenerator still(shaderOf(TWO_PASSES_SHADER));
  QVERIFY(!still.settings()->find("speed"));
  QVERIFY(!still.settings()->find("reset"));

  // A file that has its own speed keeps it.
  IsfGenerator own(shaderOf(R"(/*{
    "INPUTS": [ { "NAME": "speed", "TYPE": "float", "DEFAULT": 3.0 } ],
    "PASSES": [ { "TARGET": "state", "PERSISTENT": true } ]
  }*/ void main() { gl_FragColor = vec4(1.0); })"));
  QCOMPARE(own.settings()->find("speed")->info().defaultValue().toDouble(), 3.0);
  QVERIFY(own.settings()->find("step"));

  // A file may put Reset and Step into its groups: before the first button of the group, or
  // at its end.
  IsfGenerator placed(shaderOf(R"(/*{
    "INPUTS": [ { "NAME": "size", "TYPE": "float", "LABEL": "Run/Size" },
                { "NAME": "go", "TYPE": "event", "LABEL": "Run/Go" },
                { "NAME": "level", "TYPE": "float", "LABEL": "More/Level" } ],
    "PASSES": [ { "TARGET": "state", "PERSISTENT": true } ],
    "SIMULATION": { "BUTTON_GROUPS": { "reset": "Run", "step": "More" } }
  }*/ void main() { gl_FragColor = vec4(1.0); })"));
  const QStringList placedPaths = leafPaths(placed);
  QCOMPARE(placedPaths.mid(placedPaths.indexOf("speed")), QStringList({ "speed", "size", "reset", "go", "level", "step" }));
  QCOMPARE(placed.settings()->find("reset")->info().displayGroup(), QString("run"));
  QCOMPARE(placed.settings()->find("step")->info().displayGroup(), QString("more"));
  QVERIFY(placed.settings()->find("step")->info().isMomentary());
}

void TestGenerators::simulationsAdvanceByGenerations()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  if (!FloatImages::isSupported())
    QSKIP("No images of floating-point numbers on this machine");

  IsfGenerator simulation(testShader(COUNTER_FILE));
  simulation.setResolution(SIZE);
  set(simulation, "speed", 0.0);
  simulation.play();

  // Generation 0 is drawn at once, whatever the speed.
  drawNextFrame(simulation);
  QCOMPARE(simulation.generationCount(), 1);
  CHECK_PIXEL(drawnImage(simulation), 0, 0, QColor(1, 0, 0, 255));

  // At 0 %, none; each Step, one.
  for (int i = 0; i < 3; i++)
    drawNextFrame(simulation);
  QCOMPARE(simulation.generationCount(), 1);
  press(simulation, "step");
  press(simulation, "step");
  drawNextFrame(simulation);
  QCOMPARE(simulation.generationCount(), 3);
  CHECK_PIXEL(drawnImage(simulation), 0, 0, QColor(3, 0, 2, 255));

  // An event waits for a generation, and is true during one only.
  press(simulation, "poke");
  drawNextFrame(simulation);
  QCOMPARE(simulation.generationCount(), 3);
  press(simulation, "step");
  press(simulation, "step");
  drawNextFrame(simulation);
  CHECK_PIXEL(drawnImage(simulation), 0, 0, QColor(5, 1, 4, 255));
  // A button always reads false.
  QVERIFY(!simulation.settings()->find("poke")->value().toBool());

  // Reset starts again from generation 0, even at 0 %.
  press(simulation, "reset");
  drawNextFrame(simulation);
  QCOMPARE(simulation.generationCount(), 1);
  CHECK_PIXEL(drawnImage(simulation), 0, 0, QColor(1, 0, 0, 255));

  // With --frame-stats, the log gives the generations of each frame.
  FrameStats::setEnabled(true);
  press(simulation, "step");
  drawNextFrame(simulation);
  FrameStats::setEnabled(false);
  QCOMPARE(simulation.frameStats()->summary().maxGenerations, 1);
  QCOMPARE(simulation.generationCount(), 2);

  // Rewinding the project starts again too.
  simulation.rewind();
  drawNextFrame(simulation);
  QCOMPARE(simulation.generationCount(), 1);

  // And so does another seed.
  IsfGenerator seeded(shaderOf(R"(/*{
    "INPUTS": [ { "NAME": "seed", "TYPE": "float", "DEFAULT": 0.0 } ],
    "PASSES": [ { "TARGET": "state", "PERSISTENT": true, "WIDTH": 1, "HEIGHT": 1 } ]
  }*/ void main() { gl_FragColor = vec4(seed); })"));
  seeded.setResolution(SIZE);
  set(seeded, "speed", 0.0);
  seeded.play();
  drawNextFrame(seeded);
  press(seeded, "step");
  drawNextFrame(seeded);
  QCOMPARE(seeded.generationCount(), 2);
  set(seeded, "seed", 1.0);
  drawNextFrame(seeded);
  QCOMPARE(seeded.generationCount(), 1);
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
}

void TestGenerators::wavesSpreadFromTheDrop()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  if (!FloatImages::isSupported())
    QSKIP("No images of floating-point numbers on this machine");

  IsfGenerator wave(testShader(WAVE_FILE));
  wave.setResolution(SIZE);
  set(wave, "speed", 0.0);
  wave.play();

  // The drop, in the middle of still water.
  const QImage start = drawnImage(wave);
  const int middle = SIZE / 2;
  const int far = SIZE / 2 - WAVE_REACH;
  QVERIFY(start.pixelColor(middle, middle).red() > STILL_WATER + WAVE_MARGIN);
  QVERIFY(qAbs(start.pixelColor(far, middle).red() - STILL_WATER) <= 1);

  // Its waves reach further, the same in every direction.
  for (int i = 0; i < WAVE_GENERATIONS; i++)
    press(wave, "step");
  const QImage later = drawnImage(wave);
  QCOMPARE(wave.generationCount(), WAVE_GENERATIONS + 1);
  QVERIFY(qAbs(later.pixelColor(far, middle).red() - STILL_WATER) > WAVE_MARGIN);
  QVERIFY(qAbs(later.pixelColor(far, middle).red() - later.pixelColor(middle, far).red()) <= WAVE_MARGIN);
  QVERIFY(later.pixelColor(middle, middle).red() < start.pixelColor(middle, middle).red());
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
}

void TestGenerators::excitableMediumStaysInItsStates()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  IsfGenerator medium(testShader(EXCITABLE_FILE));
  medium.setResolution(SIZE);
  set(medium, "speed", 0.0);
  medium.play();
  drawnImage(medium);
  for (int i = 0; i < EXCITABLE_GENERATIONS; i++)
    press(medium, "step");
  const QImage image = drawnImage(medium);
  QCOMPARE(medium.generationCount(), EXCITABLE_GENERATIONS + 1);

  // Every cell in one of its four states, black, white or one of two reds; and the front lives on.
  const QList<QColor> states({ QColor(0, 0, 0), QColor(255, 255, 255), QColor(170, 0, 0), QColor(85, 0, 0) });
  int excited = 0;
  for (int y = 0; y < image.height(); y++)
    for (int x = 0; x < image.width(); x++)
    {
      const QColor color = image.pixelColor(x, y);
      bool known = false;
      for (const QColor& state : states)
        known |= closeColors(color, state);
      QVERIFY2(known, qPrintable(QString("pixel (%1, %2) is %3").arg(x).arg(y).arg(color.name())));
      if (closeColors(color, QColor(255, 255, 255)))
        excited++;
    }
  QVERIFY(excited > 0);
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
}

void TestGenerators::simulationsSaveTheirSpeedOnly()
{
  IsfGenerator simulation(testShader(COUNTER_FILE));
  set(simulation, "speed", 0.5);
  QJsonObject saved;
  simulation.write(saved);
  QCOMPARE(saved.value("speed").toDouble(), 0.5);
  QVERIFY(!saved.contains("reset"));
  QVERIFY(!saved.contains("step"));
  QVERIFY(!saved.contains("poke"));

  IsfGenerator read(testShader(COUNTER_FILE));
  read.read(saved);
  QCOMPARE(read.settings()->find("speed")->value().toDouble(), 0.5);
}

void TestGenerators::simulationsSleepWhenHidden()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  if (!FloatImages::isSupported())
    QSKIP("No images of floating-point numbers on this machine");

  IsfGenerator simulation(testShader(COUNTER_FILE));
  simulation.setResolution(SIZE);
  simulation.play();
  drawNextFrame(simulation);
  const int twoFrames = int(std::ceil(2 * COUNTER_RATE / FrameCounter::framesPerSecond()));

  // A slow frame: the time beyond two frames is dropped.
  QTest::qWait(SLOW_FRAME_MS);
  int before = simulation.generationCount();
  drawNextFrame(simulation);
  QVERIFY(simulation.generationCount() > before);
  QVERIFY(simulation.generationCount() - before <= twoFrames);

  // Hidden, no view draws it: frames pass, and nothing is computed.
  before = simulation.generationCount();
  for (int i = 0; i < HIDDEN_FRAMES; i++)
    FrameCounter::advance();
  QTest::qWait(SLOW_FRAME_MS);
  QCOMPARE(simulation.generationCount(), before);
  // Shown again, it resumes where it was, without catching up.
  drawNextFrame(simulation);
  QVERIFY(simulation.generationCount() - before <= twoFrames);

  // Paused with the project, it stops.
  simulation.pause();
  before = simulation.generationCount();
  QTest::qWait(SLOW_FRAME_MS);
  drawNextFrame(simulation);
  QCOMPARE(simulation.generationCount(), before);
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

void TestGenerators::simulationIconWaitsForTheSimulation()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  if (!FloatImages::isSupported())
    QSKIP("No images of floating-point numbers on this machine");

  // The counter makes 60 generations a second: its icon is taken after 120.
  IsfGenerator simulation(testShader(COUNTER_FILE));
  simulation.setResolution(SIZE);
  set(simulation, "speed", 0.0);
  simulation.play();
  QSignalSpy iconChanged(&simulation, &Source::iconChanged);

  // The first image stands in.
  drawnImage(simulation);
  QCOMPARE(iconChanged.count(), 1);
  advanced(simulation, ICON_WAIT_GENERATIONS / 2);
  QCOMPARE(iconChanged.count(), 1);

  // Two seconds of simulation later, the icon shows what it became, once.
  advanced(simulation, ICON_WAIT_GENERATIONS);
  QCOMPARE(iconChanged.count(), 2);
  const QImage icon = simulation.getIcon().pixmap(MM::MAPPING_LIST_ICON_SIZE).toImage();
  QVERIFY(icon.pixelColor(0, 0).red() > ICON_WAIT_GENERATIONS / 2);
  advanced(simulation, 1);
  QCOMPARE(iconChanged.count(), 2);

  // Reset waits again.
  QVERIFY(simulation.settings()->find("reset")->setValue(true));
  drawnImage(simulation);
  advanced(simulation, ICON_WAIT_GENERATIONS / 2);
  QCOMPARE(iconChanged.count(), 2);
  advanced(simulation, ICON_WAIT_GENERATIONS);
  QCOMPARE(iconChanged.count(), 3);
}

void TestGenerators::isfGeneratorSavesItsSettings()
{
  const IsfGenerator::ShaderPtr shader = shaderOf(ALL_INPUTS_SHADER);
  IsfGenerator generator(shader);
  set(generator, "spot", QPointF(0.75, 0.125));
  set(generator, "mode", "most");
  QJsonObject saved;
  generator.write(saved);
  QCOMPARE(saved.value(ProjectLabels::TYPE).toString(), QString("test.shaders:test.fs"));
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

/// A shader whose choice Look sets two of its inputs, and leaves the third alone.
const char* const PRESETS_SHADER = R"(/*{
  "INPUTS": [
    { "NAME": "look", "TYPE": "long", "VALUES": [0, 1, 2], "LABELS": ["Calm", "Wild", "Custom"],
      "PRESETS": [ { "amount": 0.25, "lively": false }, { "amount": 2.0, "lively": true }, {} ] },
    { "NAME": "amount", "TYPE": "float", "MIN": 0.0, "MAX": 4.0, "DEFAULT": 0.25 },
    { "NAME": "lively", "TYPE": "bool", "DEFAULT": false },
    { "NAME": "other", "TYPE": "float", "MIN": 0.0, "MAX": 1.0, "DEFAULT": 0.5 }
  ]
}*/
void main() { gl_FragColor = vec4(amount, lively ? 1.0 : 0.0, other, 1.0); }
)";

void TestGenerators::isfPresetsSetAndFollowTheirInputs()
{
  const IsfGenerator::ShaderPtr shader = shaderOf(PRESETS_SHADER);
  QVERIFY2(shader->isValid(), qPrintable(shader->error()));
  IsfGenerator generator(shader);
  SettingGroup* settings = generator.settings();
  auto look = [settings]() { return settings->find("look")->value().toString(); };

  // The choice shows what the defaults of its inputs match.
  QCOMPARE(look(), QString("calm"));
  QCOMPARE(generator.matchingPreset("look"), QString("calm"));
  QCOMPARE(generator.matchingPreset("other"), QString());

  // An option sets its inputs, and nothing else.
  set(generator, "other", 0.75);
  set(generator, "look", "wild");
  QCOMPARE(settings->find("amount")->value().toDouble(), 2.0);
  QCOMPARE(settings->find("lively")->value().toBool(), true);
  QCOMPARE(settings->find("other")->value().toDouble(), 0.75);
  QCOMPARE(look(), QString("wild"));

  // The choice follows its inputs, however they are changed, and says so.
  QSignalSpy spy(&generator, &Element::settingChanged);
  set(generator, "amount", 1.5);
  QCOMPARE(look(), QString("custom"));
  bool lookNotified = false;
  for (const QList<QVariant>& arguments : spy)
    lookNotified = lookNotified || arguments.at(1).toString() == "look";
  QVERIFY(lookNotified);
  set(generator, "amount", 0.25);
  QCOMPARE(look(), QString("custom"));
  set(generator, "lively", false);
  QCOMPARE(look(), QString("calm"));
  // An input that no preset sets changes nothing to it.
  set(generator, "other", 0.1);
  QCOMPARE(look(), QString("calm"));

  // The option of one's own values brings back the last of them.
  set(generator, "amount", 3.0);
  set(generator, "lively", true);
  set(generator, "look", "calm");
  QCOMPARE(settings->find("amount")->value().toDouble(), 0.25);
  set(generator, "look", "custom");
  QCOMPARE(settings->find("amount")->value().toDouble(), 3.0);
  QCOMPARE(settings->find("lively")->value().toBool(), true);
  QCOMPARE(look(), QString("custom"));

  // The values are saved, not the choice.
  QJsonObject saved;
  generator.write(saved);
  QVERIFY(!saved.contains("look"));
  QCOMPARE(saved.value("amount").toDouble(), 3.0);
  IsfGenerator read(shader);
  read.read(saved);
  QCOMPARE(read.settings()->find("look")->value().toString(), QString("custom"));
  QCOMPARE(read.settings()->find("amount")->value().toDouble(), 3.0);

  // Values read that match a preset show it; a project that names the choice changes nothing.
  saved.insert("amount", 2.0);
  saved.insert("look", "calm");
  IsfGenerator wild(shader);
  wild.read(saved);
  QCOMPARE(wild.settings()->find("look")->value().toString(), QString("wild"));
  QCOMPARE(wild.settings()->find("amount")->value().toDouble(), 2.0);
  // They are not the user's own: with none, the option of one's own keeps the current values.
  set(wild, "look", "custom");
  QCOMPARE(wild.settings()->find("amount")->value().toDouble(), 2.0);
  QCOMPARE(wild.settings()->find("look")->value().toString(), QString("custom"));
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
  QVERIFY(qAbs(generator.generatorValue("position") - slowTime * SLOW_SPEED) < TIME_BASE_TOLERANCE);

  QTest::qWait(PLAY_MS);
  const double fastTime = generator.time();
  set(generator, "backwards", true);
  const double expected = slowTime * SLOW_SPEED + (fastTime - slowTime) * FAST_SPEED;
  QVERIFY2(qAbs(generator.generatorValue("position") - expected) < FAST_SPEED * TIME_BASE_TOLERANCE,
           qPrintable(QString("%1, expected %2").arg(generator.generatorValue("position")).arg(expected)));

  // Backwards, it goes down; rewound, it starts again from 0.
  QTest::qWait(PLAY_MS);
  set(generator, "speed", 0.0);
  QVERIFY(generator.generatorValue("position") < expected);
  generator.rewind();
  QCOMPARE(generator.generatorValue("position"), 0.0);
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
  writeFile(folder.filePath("imported.fs"), R"(/*{ "IMPORTED": { "a": { "PATH": "a.png" } } }*/ void main() {})");
  writeFile(folder.filePath("no-header.fs"), "void main() { gl_FragColor = vec4(1.0); }");
  writeFile(folder.filePath("ignored.txt"), ALL_INPUTS_SHADER);

  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Shader refused: imported.fs imports images"));
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Shader refused: no-header.fs"));
  QCOMPARE(ShaderLibrary::loadFolder(folder.path(), "test.library:"), 2);

  SourceTypeRegistry& registry = SourceTypeRegistry::instance();
  QVERIFY(registry.find("test.library:good.fs"));
  QVERIFY(registry.find("test.library:two-passes.fs"));
  QVERIFY(!registry.find("test.library:imported.fs"));
  QVERIFY(!registry.find("test.library:no-header.fs"));
  QScopedPointer<Source> source(registry.create("test.library:good.fs", NULL_UID));
  QVERIFY(qobject_cast<IsfGenerator*>(source.data()));
  QCOMPARE(registry.nameOf(source.data()), QString("Good"));
  registry.remove("test.library:good.fs");
  registry.remove("test.library:two-passes.fs");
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

void TestGenerators::isfAnimatorTurnsWithoutJumps()
{
  IsfGenerator generator(shaderOf(ANIMATOR_SHADER));
  // A period of 0 would be infinitely fast: it stays still.
  QVERIFY(!generator.isAnimated());
  set(generator, "bpm", ONE_CYCLE_PER_SECOND_BPM);
  QVERIFY(generator.isAnimated());

  generator.play();
  QTest::qWait(PLAY_MS);
  set(generator, "bpm", 0.0);
  const double played = generator.time();
  const double reached = generator.generatorValue("cycle");
  QVERIFY2(turnDistance(reached, played) < PHASE_TOLERANCE,
           qPrintable(QString("%1 after %2 s").arg(reached).arg(played)));
  QVERIFY(!generator.isAnimated());

  // Stopped, then backwards: it goes on from where it stopped, the other way, wrapping
  // below 0.
  QTest::qWait(PLAY_MS);
  QCOMPARE(generator.generatorValue("cycle"), reached);
  set(generator, "backwards", true);
  set(generator, "bpm", ONE_CYCLE_PER_SECOND_BPM);
  const double restart = generator.time();
  QTest::qWait(2 * PLAY_MS);
  set(generator, "bpm", 0.0);
  const double turnedBack = generator.time() - restart;
  QVERIFY2(turnDistance(generator.generatorValue("cycle"), reached - turnedBack) < PHASE_TOLERANCE,
           qPrintable(QString("%1 after turning back for %2 s").arg(generator.generatorValue("cycle")).arg(turnedBack)));

  generator.rewind();
  QCOMPARE(generator.generatorValue("cycle"), 0.0);
  QCOMPARE(generator.generatorValue("pulse"), 0.0);
}

namespace {

/// Returns the number of different colours of an image.
int colorCount(const QImage& image)
{
  QSet<QRgb> colors;
  for (int y = 0; y < image.height(); y++)
    for (int x = 0; x < image.width(); x++)
      colors.insert(image.pixel(x, y));
  return colors.size();
}

/// Returns a new gradient of size ODD_SIZE, still, between ORANGE and TEAL.
GeneratorPtr stillGradient()
{
  GeneratorPtr gradient = shipped("gradient.fs");
  gradient->setResolution(ODD_SIZE);
  set(*gradient, "speed", 0.0);
  set(*gradient, "color_a", ORANGE);
  set(*gradient, "color_b", TEAL);
  return gradient;
}

/// Returns true when every pixel of an image is of the colour, to a level of 8 bits.
bool isPlain(const QImage& image, const QColor& color)
{
  for (int y = 0; y < image.height(); y++)
    for (int x = 0; x < image.width(); x++)
      if (!closeColors(image.pixelColor(x, y), color, 1))
        return false;
  return true;
}

/// Returns the number of runs of one colour along a row of an image, or along a column.
int runCount(const QImage& image, int index, bool alongRow)
{
  int runs = 1;
  const int length = alongRow ? image.width() : image.height();
  for (int i = 1; i < length; i++)
  {
    const QRgb before = alongRow ? image.pixel(i - 1, index) : image.pixel(index, i - 1);
    const QRgb here = alongRow ? image.pixel(i, index) : image.pixel(index, i);
    if (here != before)
      runs++;
  }
  return runs;
}

/// Returns the number of pixels of a row of an image that have a colour.
int pixelsOfColor(const QImage& image, int row, const QColor& color)
{
  int count = 0;
  for (int x = 0; x < image.width(); x++)
    if (closeColors(image.pixelColor(x, row), color))
      count++;
  return count;
}

/// Returns the index of the colour of colors nearest to c.
int nearestColor(const QColor& c, const QList<QColor>& colors)
{
  int nearest = 0;
  int best = INT_MAX;
  for (int i = 0; i < colors.size(); i++)
  {
    const int d = qAbs(c.red() - colors.at(i).red()) + qAbs(c.green() - colors.at(i).green()) +
                  qAbs(c.blue() - colors.at(i).blue());
    if (d < best)
    {
      best = d;
      nearest = i;
    }
  }
  return nearest;
}

/// Returns the number of runs along a row of an image, or along a column, each pixel counted
/// as the nearest of colors: the pixels smoothed at an edge do not count as runs.
int nearestRunCount(const QImage& image, int index, const QList<QColor>& colors, bool alongRow = true)
{
  int runs = 1;
  const int length = alongRow ? image.width() : image.height();
  int before = nearestColor(alongRow ? image.pixelColor(0, index) : image.pixelColor(index, 0), colors);
  for (int i = 1; i < length; i++)
  {
    const int here = nearestColor(alongRow ? image.pixelColor(i, index) : image.pixelColor(index, i), colors);
    if (here != before)
      runs++;
    before = here;
  }
  return runs;
}

/// Returns the number of pixels along a row of an image, or along a column, that are none of
/// colors: those where they blend.
int blendedPixels(const QImage& image, int index, const QList<QColor>& colors, bool alongRow = true)
{
  int count = 0;
  const int length = alongRow ? image.width() : image.height();
  for (int i = 0; i < length; i++)
  {
    const QColor c = alongRow ? image.pixelColor(i, index) : image.pixelColor(index, i);
    bool plain = false;
    for (const QColor& color : colors)
      plain = plain || closeColors(c, color);
    if (!plain)
      count++;
  }
  return count;
}

/// The marks around the palette block of the shaders, and the inputs it reads.
const QString PALETTE_BEGIN = QStringLiteral("// ---- BEGIN MapMap palette");
const QString PALETTE_END = QStringLiteral("// ---- END MapMap palette ----");

/// The pass that computes the colours of the palette, and its width: two pixels for each of the
/// twelve colours of the spectrum.
const QString PALETTE_PASS = QStringLiteral("palette_colors");

/// The test of Contrast: two greys, the largest contrast, and how far it spreads them at least,
/// in levels of red.
const QColor CONTRAST_DARK(70, 70, 70);
const QColor CONTRAST_LIGHT(150, 150, 150);
const double MOST_CONTRAST = 2.0;
const int CONTRAST_SPREAD = 20;
const int PALETTE_PASS_WIDTH = 24;
const QStringList PALETTE_INPUTS = { "palette", "color_a", "color_b", "color_c", "transition", "hue",
                                     "reverse_colors", "saturation", "contrast", "brightness" };

/// The colours of the palette, whose descriptions say where each goes in its shader.
const QStringList PALETTE_COLORS = { "color_a", "color_b", "color_c" };

} // namespace

void TestGenerators::patternsDeclareDescribedSettings()
{
  for (const char* fileName : PATTERN_FILES)
  {
    GeneratorPtr pattern = shipped(fileName);
    QVERIFY2(pattern, fileName);
    const IsfGenerator* isf = qobject_cast<IsfGenerator*>(pattern.get());
    QVERIFY2(isf, fileName);
    QVERIFY2(isf->shader().warnings().isEmpty(), qPrintable(isf->shader().warnings().join("\n")));
    QCOMPARE(undescribedPaths(*pattern), QStringList());
  }
}

void TestGenerators::patternsGreyWhatTheyDoNotUse()
{
  GeneratorPtr gradient = shipped("gradient.fs");
  QVERIFY(gradient);
  SettingGroup* settings = gradient->settings();
  // Linear, two colours, moving.
  QVERIFY(!settings->find("color_c")->isActive());
  QVERIFY(!settings->find("center")->isActive());
  QVERIFY(settings->find("angle")->isActive());
  QVERIFY(settings->find("reverse")->isActive());
  settings->find("palette")->setValue("three_colors");
  settings->find("shape")->setValue("radial");
  settings->find("speed")->setValue(0.0);
  QVERIFY(settings->find("color_c")->isActive());
  QVERIFY(settings->find("center")->isActive());
  QVERIFY(!settings->find("angle")->isActive());
  QVERIFY(!settings->find("reverse")->isActive());

  GeneratorPtr wheel = shipped("color-wheel.fs");
  QVERIFY(wheel);
  QVERIFY(!wheel->settings()->find("flow")->isActive());
  wheel->settings()->find("rings")->setValue(0.5);
  QVERIFY(wheel->settings()->find("flow")->isActive());
  QVERIFY(wheel->settings()->find("flow_inward")->isActive());

  GeneratorPtr noise = shipped("noise.fs");
  QVERIFY(noise);
  QVERIFY(noise->settings()->find("detail")->isActive());
  noise->settings()->find("kind")->setValue("cells");
  QVERIFY(!noise->settings()->find("detail")->isActive());
}

void TestGenerators::patternsMoveByDefault()
{
  for (const char* fileName : PATTERN_FILES)
  {
    GeneratorPtr pattern = shipped(fileName);
    QVERIFY2(pattern, fileName);
    QCOMPARE(pattern->settings()->find("speed")->value().toDouble(), DEFAULT_PATTERN_SPEED);
    QCOMPARE(pattern->settings()->find("speed")->info().unit(), SettingInfo::PerMinute);
    QVERIFY2(pattern->isAnimated(), fileName);
    set(*pattern, "speed", 0.0);
    QVERIFY2(!pattern->isAnimated(), fileName);
  }
}

void TestGenerators::gradientDrawsItsShapes()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  // Linear at 0°, mirrored: the first colour on the left and right edges, the second in the
  // middle.
  GeneratorPtr gradient = stillGradient();
  QImage image = drawnImage(*gradient);
  QVERIFY(closeColors(image.pixelColor(0, ODD_MIDDLE), ORANGE, GRADIENT_TOLERANCE));
  CHECK_PIXEL(image, ODD_MIDDLE, ODD_MIDDLE, TEAL);
  QVERIFY(closeColors(image.pixelColor(ODD_SIZE - 1, ODD_MIDDLE), ORANGE, GRADIENT_TOLERANCE));
  // The same colour down each column, but for the dithering.
  CHECK_PIXEL(image, ODD_QUARTER, 0, image.pixelColor(ODD_QUARTER, ODD_SIZE - 1));

  // Not mirrored: from the first colour on the left to the second on the right.
  set(*gradient, "mirror", false);
  image = drawnImage(*gradient);
  QVERIFY2(closeColors(image.pixelColor(0, ODD_MIDDLE), ORANGE, GRADIENT_TOLERANCE),
           qPrintable(colorText(image.pixelColor(0, ODD_MIDDLE))));
  QVERIFY2(closeColors(image.pixelColor(ODD_SIZE - 1, ODD_MIDDLE), TEAL, GRADIENT_TOLERANCE),
           qPrintable(colorText(image.pixelColor(ODD_SIZE - 1, ODD_MIDDLE))));

  // At 90°, from the top to the bottom.
  set(*gradient, "angle", 90.0);
  image = drawnImage(*gradient);
  QVERIFY(closeColors(image.pixelColor(ODD_MIDDLE, 0), ORANGE, GRADIENT_TOLERANCE));
  QVERIFY(closeColors(image.pixelColor(ODD_MIDDLE, ODD_SIZE - 1), TEAL, GRADIENT_TOLERANCE));

  // Radial: the first colour at the centre, the same colour at the same distance from it.
  set(*gradient, "mirror", true);
  set(*gradient, "shape", "radial");
  image = drawnImage(*gradient);
  CHECK_PIXEL(image, ODD_MIDDLE, ODD_MIDDLE, ORANGE);
  CHECK_PIXEL(image, ODD_MIDDLE + ODD_QUARTER, ODD_MIDDLE, image.pixelColor(ODD_MIDDLE, ODD_MIDDLE - ODD_QUARTER));
  QVERIFY(closeColors(image.pixelColor(ODD_MIDDLE + ODD_QUARTER, ODD_MIDDLE), TEAL, GRADIENT_TOLERANCE));

  // Moved centre, counted from the middle of the image: the first colour follows it.
  set(*gradient, "center", QPointF(-0.5, 0.5));
  image = drawnImage(*gradient);
  QVERIFY(closeColors(image.pixelColor(ODD_QUARTER, ODD_SIZE - 1 - ODD_QUARTER), ORANGE, GRADIENT_TOLERANCE));
  set(*gradient, "center", QPointF(0.0, 0.0));

  // Conic: the same colour along each ray from the centre, another colour on another ray.
  set(*gradient, "shape", "conic");
  image = drawnImage(*gradient);
  CHECK_PIXEL(image, ODD_MIDDLE + ODD_QUARTER, ODD_MIDDLE - 2, image.pixelColor(ODD_SIZE - 2, ODD_MIDDLE - 4));
  QVERIFY(!closeColors(image.pixelColor(ODD_MIDDLE + ODD_QUARTER, ODD_MIDDLE - 2),
                       image.pixelColor(ODD_MIDDLE - 2, ODD_MIDDLE + ODD_QUARTER), GRADIENT_TOLERANCE));

  // Diamond: the same colour along each side of a square on its corner.
  set(*gradient, "shape", "diamond");
  image = drawnImage(*gradient);
  CHECK_PIXEL(image, ODD_MIDDLE + ODD_QUARTER, ODD_MIDDLE, image.pixelColor(ODD_MIDDLE, ODD_MIDDLE + ODD_QUARTER));
  CHECK_PIXEL(image, ODD_MIDDLE + ODD_QUARTER / 2, ODD_MIDDLE + ODD_QUARTER / 2,
              image.pixelColor(ODD_MIDDLE + ODD_QUARTER, ODD_MIDDLE));
  CHECK_PIXEL(image, ODD_MIDDLE, ODD_MIDDLE, ORANGE);
}

void TestGenerators::gradientBlendsTwoOrThreeColors()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  // Three colours, not mirrored: the first on the left, the second in the middle, the third
  // on the right.
  GeneratorPtr gradient = stillGradient();
  set(*gradient, "mirror", false);
  set(*gradient, "palette", "three_colors");
  set(*gradient, "color_c", PLUM);
  QImage image = drawnImage(*gradient);
  QVERIFY(closeColors(image.pixelColor(0, ODD_MIDDLE), ORANGE, GRADIENT_TOLERANCE));
  CHECK_PIXEL(image, ODD_MIDDLE, ODD_MIDDLE, TEAL);
  QVERIFY(closeColors(image.pixelColor(ODD_SIZE - 1, ODD_MIDDLE), PLUM, GRADIENT_TOLERANCE));

  // Reversed: the last colour comes first.
  set(*gradient, "reverse_colors", true);
  image = drawnImage(*gradient);
  QVERIFY(closeColors(image.pixelColor(0, ODD_MIDDLE), PLUM, GRADIENT_TOLERANCE));
  QVERIFY(closeColors(image.pixelColor(ODD_SIZE - 1, ODD_MIDDLE), ORANGE, GRADIENT_TOLERANCE));

  // Two colours, reversed.
  set(*gradient, "palette", "two_colors");
  image = drawnImage(*gradient);
  QVERIFY(closeColors(image.pixelColor(0, ODD_MIDDLE), TEAL, GRADIENT_TOLERANCE));
  QVERIFY(closeColors(image.pixelColor(ODD_SIZE - 1, ODD_MIDDLE), ORANGE, GRADIENT_TOLERANCE));

  // Repeated four times, mirrored, sharp: the second colour in the middle of each repeat.
  set(*gradient, "reverse_colors", false);
  set(*gradient, "mirror", true);
  set(*gradient, "softness", 0.0);
  set(*gradient, "repeats", 4.0);
  image = drawnImage(*gradient);
  const int repeatWidth = ODD_SIZE / 4;
  for (int repeat = 0; repeat < 4; repeat++)
    CHECK_PIXEL(image, repeat * repeatWidth + repeatWidth / 2, ODD_MIDDLE, TEAL);
}

void TestGenerators::gradientSoftnessGivesPlainBands()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  GeneratorPtr gradient = stillGradient();
  set(*gradient, "shape", "radial");
  set(*gradient, "repeats", 3.0);
  QVERIFY(blendedPixels(drawnImage(*gradient), ODD_MIDDLE, { ORANGE, TEAL }) > ODD_MIDDLE);

  // Sharp: the two colours, and at most one pixel between them at each edge.
  set(*gradient, "softness", 0.0);
  const QImage image = drawnImage(*gradient);
  CHECK_PIXEL(image, ODD_MIDDLE, ODD_MIDDLE, ORANGE);
  QVERIFY(blendedPixels(image, ODD_MIDDLE, { ORANGE, TEAL }) <= nearestRunCount(image, ODD_MIDDLE, { ORANGE, TEAL }));

  // Three colours, sharp: three bands, Color B between the two others.
  set(*gradient, "shape", "linear");
  set(*gradient, "repeats", 1.0);
  set(*gradient, "palette", "three_colors");
  set(*gradient, "color_c", PLUM);
  const QImage threeBands = drawnImage(*gradient);
  QCOMPARE(nearestRunCount(threeBands, ODD_MIDDLE, { ORANGE, TEAL, PLUM }), 5);
  CHECK_PIXEL(threeBands, 0, ODD_MIDDLE, ORANGE);
  CHECK_PIXEL(threeBands, ODD_QUARTER, ODD_MIDDLE, TEAL);
  CHECK_PIXEL(threeBands, ODD_MIDDLE, ODD_MIDDLE, PLUM);
}

void TestGenerators::gradientMakesStripes()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  // Four repeats at 0°, not mirrored, sharp: eight upright stripes, the first of Color A.
  GeneratorPtr stripes = stillGradient();
  set(*stripes, "repeats", 4.0);
  set(*stripes, "mirror", false);
  set(*stripes, "softness", 0.0);
  QImage image = drawnImage(*stripes);
  QCOMPARE(nearestRunCount(image, ODD_MIDDLE, { ORANGE, TEAL }), 8);
  // A column inside a stripe.
  const int insideStripe = ODD_MIDDLE - ODD_SIZE / 16;
  QCOMPARE(runCount(image, insideStripe, false), 1);
  CHECK_PIXEL(image, 0, ODD_MIDDLE, ORANGE);

  // The share of Color A follows the midpoint, to a pixel per edge.
  set(*stripes, "midpoint", 0.25);
  image = drawnImage(*stripes);
  const int expected = ODD_SIZE / 4;
  const int edges = 8;
  QVERIFY2(qAbs(pixelsOfColor(image, ODD_MIDDLE, ORANGE) - expected) <= edges,
           qPrintable(QString("%1 pixels of Color A").arg(pixelsOfColor(image, ODD_MIDDLE, ORANGE))));

  // At 90°, the stripes lie down.
  set(*stripes, "midpoint", 0.5);
  set(*stripes, "angle", 90.0);
  image = drawnImage(*stripes);
  QCOMPARE(nearestRunCount(image, ODD_MIDDLE, { ORANGE, TEAL }, false), 8);
  QCOMPARE(runCount(image, insideStripe, true), 1);

  // Soft edges blend the two colours over more than a pixel.
  set(*stripes, "softness", 0.5);
  QVERIFY(blendedPixels(drawnImage(*stripes), ODD_MIDDLE, { ORANGE, TEAL }, false) > 2 * edges);
}

void TestGenerators::gradientSpeedChangesDoNotJump()
{
  // The gradient moves by as many repeats as the time played times the speed; changing the
  // speed goes on from where it is.
  GeneratorPtr gradientOwner = shipped("gradient.fs");
  IsfGenerator* gradient = qobject_cast<IsfGenerator*>(gradientOwner.get());
  QVERIFY(gradient);
  const double repeatsPerSecond = 1.0;
  set(*gradient, "speed", repeatsPerSecond * SECONDS_PER_MINUTE);
  gradient->play();
  QTest::qWait(PLAY_MS);
  set(*gradient, "speed", 0.0);
  const double stopTime = gradient->time();
  const double stopped = gradient->generatorValue("phase");
  QVERIFY2(turnDistance(stopped, stopTime * repeatsPerSecond) < PHASE_TOLERANCE,
           qPrintable(QString("%1 after %2 s").arg(stopped).arg(stopTime)));
  QTest::qWait(PLAY_MS);
  QCOMPARE(gradient->generatorValue("phase"), stopped);

  set(*gradient, "speed", repeatsPerSecond * SECONDS_PER_MINUTE);
  QVERIFY(turnDistance(gradient->generatorValue("phase"), stopped) < PHASE_TOLERANCE);
}

void TestGenerators::gradientOffsetMovesItByHand()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  // Not mirrored: the offset moves the colours along; a whole repeat comes back to the start.
  GeneratorPtr gradient = stillGradient();
  set(*gradient, "mirror", false);
  set(*gradient, "softness", 0.0);
  const QImage start = drawnImage(*gradient);
  CHECK_PIXEL(start, ODD_QUARTER, ODD_MIDDLE, ORANGE);
  set(*gradient, "offset", 0.5);
  const QImage half = drawnImage(*gradient);
  CHECK_PIXEL(half, ODD_QUARTER, ODD_MIDDLE, TEAL);
  set(*gradient, "offset", 1.0);
  const QImage whole = drawnImage(*gradient);
  for (int x = 1; x < ODD_SIZE - 1; x++)
    CHECK_PIXEL(whole, x, ODD_MIDDLE, start.pixelColor(x, ODD_MIDDLE));
}

void TestGenerators::paletteComputesItsColors()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  // Complementary, sharp, not mirrored: red on the left, cyan on the right.
  GeneratorPtr gradient = stillGradient();
  set(*gradient, "mirror", false);
  set(*gradient, "softness", 0.0);
  set(*gradient, "palette", "complementary");
  QImage image = drawnImage(*gradient);
  CHECK_PIXEL(image, 0, ODD_MIDDLE, QColor(255, 0, 0));
  CHECK_PIXEL(image, ODD_SIZE - 1, ODD_MIDDLE, QColor(0, 255, 255));

  // The hue turns them: green and magenta a third of a turn later.
  set(*gradient, "hue", 120.0);
  image = drawnImage(*gradient);
  CHECK_PIXEL(image, 0, ODD_MIDDLE, QColor(0, 255, 0));
  CHECK_PIXEL(image, ODD_SIZE - 1, ODD_MIDDLE, QColor(255, 0, 255));

  // Grayscale: six greys from black to white, in bands.
  set(*gradient, "palette", "grayscale");
  image = drawnImage(*gradient);
  QCOMPARE(nearestRunCount(image, ODD_MIDDLE, { QColor(0, 0, 0), QColor(51, 51, 51), QColor(102, 102, 102),
                                                QColor(153, 153, 153), QColor(204, 204, 204), QColor(255, 255, 255) }), 6);
  CHECK_PIXEL(image, 0, ODD_MIDDLE, QColor(0, 0, 0));
  CHECK_PIXEL(image, ODD_SIZE - 1, ODD_MIDDLE, QColor(255, 255, 255));

  // The colours chosen are not used by a computed palette, and are pale.
  QVERIFY(!gradient->settings()->find("color_a")->isActive());
  QVERIFY(!gradient->settings()->find("transition")->isActive());
}

void TestGenerators::paletteAdjustsSaturationAndBrightness()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  GeneratorPtr gradient = stillGradient();
  set(*gradient, "mirror", false);
  set(*gradient, "softness", 0.0);

  // No saturation: greys, lighter for the lighter colour.
  set(*gradient, "saturation", 0.0);
  QImage image = drawnImage(*gradient);
  const QColor orangeGrey = image.pixelColor(0, ODD_MIDDLE);
  QVERIFY2(orangeGrey.hsvSaturation() <= NEARLY_GREY_SATURATION, qPrintable(colorText(orangeGrey)));
  QVERIFY(orangeGrey.lightness() > image.pixelColor(ODD_SIZE - 1, ODD_MIDDLE).lightness());

  // The brightness goes to white, then to black.
  set(*gradient, "saturation", 1.0);
  set(*gradient, "brightness", 1.0);
  CHECK_PIXEL(drawnImage(*gradient), 0, ODD_MIDDLE, QColor(255, 255, 255));
  set(*gradient, "brightness", -1.0);
  CHECK_PIXEL(drawnImage(*gradient), 0, ODD_MIDDLE, QColor(0, 0, 0));
}

void TestGenerators::paletteContrastSpreadsItsLightness()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  // Two greys, the darker on the left: Contrast spreads them apart around their middle, or
  // draws them together, down to one grey at 0.
  GeneratorPtr gradient = stillGradient();
  set(*gradient, "mirror", false);
  set(*gradient, "color_a", CONTRAST_DARK);
  set(*gradient, "color_b", CONTRAST_LIGHT);
  QImage image = drawnImage(*gradient);
  QVERIFY(closeColors(image.pixelColor(0, ODD_MIDDLE), CONTRAST_DARK, GRADIENT_TOLERANCE));
  QVERIFY(closeColors(image.pixelColor(ODD_SIZE - 1, ODD_MIDDLE), CONTRAST_LIGHT, GRADIENT_TOLERANCE));

  set(*gradient, "contrast", MOST_CONTRAST);
  image = drawnImage(*gradient);
  QVERIFY(image.pixelColor(0, ODD_MIDDLE).red() < CONTRAST_DARK.red() - CONTRAST_SPREAD);
  QVERIFY(image.pixelColor(ODD_SIZE - 1, ODD_MIDDLE).red() > CONTRAST_LIGHT.red() + CONTRAST_SPREAD);

  set(*gradient, "contrast", 0.0);
  image = drawnImage(*gradient);
  QVERIFY(closeColors(image.pixelColor(0, ODD_MIDDLE), image.pixelColor(ODD_SIZE - 1, ODD_MIDDLE), 1));
  QVERIFY(image.pixelColor(0, ODD_MIDDLE).red() > CONTRAST_DARK.red());
  QVERIFY(image.pixelColor(0, ODD_MIDDLE).red() < CONTRAST_LIGHT.red());
}

void TestGenerators::continuousPalettesAlwaysBlend()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  // Softness counts for the palettes of two or three colours; the others, steps along one
  // scale, always blend: sharp, they are drawn as blended.
  GeneratorPtr gradient = stillGradient();
  for (const char* palette : { "two_colors", "three_colors", "analogous", "complementary", "triadic" })
  {
    set(*gradient, "palette", palette);
    QVERIFY2(gradient->settings()->find("softness")->isActive(), palette);
  }
  for (const char* palette : { "monochromatic", "spectrum", "grayscale" })
  {
    set(*gradient, "palette", palette);
    QVERIFY2(!gradient->settings()->find("softness")->isActive(), palette);
    set(*gradient, "softness", 1.0);
    const QImage blended = drawnImage(*gradient);
    set(*gradient, "softness", 0.0);
    const QImage sharp = drawnImage(*gradient);
    QCOMPARE(sharp, blended);
  }
}

void TestGenerators::midpointEndsGiveOneColor()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  // At 0, the last colour everywhere; at 1, the first; swapped with the colours reversed;
  // sharp or blended.
  GeneratorPtr gradient = stillGradient();
  for (const bool reversed : { false, true })
    for (const double softness : { 0.0, 1.0 })
    {
      set(*gradient, "reverse_colors", reversed);
      set(*gradient, "softness", softness);
      set(*gradient, "midpoint", 0.0);
      QVERIFY(isPlain(drawnImage(*gradient), reversed ? ORANGE : TEAL));
      set(*gradient, "midpoint", 1.0);
      QVERIFY(isPlain(drawnImage(*gradient), reversed ? TEAL : ORANGE));
    }
}

void TestGenerators::paletteIsTheSameInEveryShader()
{
  // The shipped shaders that have a palette have the same block of GLSL and the same inputs,
  // but for the palette chosen by default and the descriptions of the colours, which say where
  // each goes in its shader; and the pass that computes its colours, as wide as the block
  // says.
  QString firstBlock;
  QJsonArray firstInputs;
  int withPalette = 0;
  const QDir folder(QStringLiteral(MAPMAP_SHADERS_SOURCE_DIR));
  for (const QString& fileName : folder.entryList({ "*.fs" }))
  {
    QFile file(folder.filePath(fileName));
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QString text = QString::fromUtf8(file.readAll());
    const int begin = text.indexOf(PALETTE_BEGIN);
    if (begin < 0)
      continue;
    const int end = text.indexOf(PALETTE_END, begin);
    QVERIFY2(end > begin, qPrintable(fileName));
    const QString block = text.mid(begin, end - begin);

    const int headerStart = text.indexOf("/*") + 2;
    const QJsonObject header = QJsonDocument::fromJson(text.mid(headerStart, text.indexOf("*/") - headerStart).toUtf8()).object();
    QJsonArray inputs;
    for (const QJsonValue& value : header.value("INPUTS").toArray())
    {
      QJsonObject input = value.toObject();
      if (PALETTE_INPUTS.contains(input.value("NAME").toString()))
      {
        input.remove("DEFAULT");
        if (PALETTE_COLORS.contains(input.value("NAME").toString()))
          input.remove("DESCRIPTION");
        inputs.append(input);
      }
    }
    QCOMPARE(inputs.size(), PALETTE_INPUTS.size());
    int palettePasses = 0;
    for (const QJsonValue& value : header.value("PASSES").toArray())
    {
      const QJsonObject pass = value.toObject();
      if (pass.value("TARGET").toString() != PALETTE_PASS)
        continue;
      QCOMPARE(pass.value("WIDTH").toInt(), PALETTE_PASS_WIDTH);
      QCOMPARE(pass.value("HEIGHT").toInt(), 1);
      palettePasses++;
    }
    QVERIFY2(palettePasses == 1, qPrintable(fileName + " has no pass for the colours of its palette"));
    QVERIFY(block.contains(QString("const float PALETTE_COLUMNS = %1.0;").arg(PALETTE_PASS_WIDTH)));
    if (withPalette == 0)
    {
      firstBlock = block;
      firstInputs = inputs;
    }
    QVERIFY2(block == firstBlock, qPrintable(fileName + " has another palette block"));
    QVERIFY2(inputs == firstInputs, qPrintable(fileName + " has other palette inputs"));
    withPalette++;
  }
  QVERIFY(withPalette >= 1);
}

void TestGenerators::noiseIsTheSameAtTheSameMoment()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  GeneratorPtr noise = shipped("noise.fs");
  noise->setResolution(ODD_SIZE);
  set(*noise, "speed", 0.0);
  // A noise has many shades, not a flat colour.
  const int fewestShades = 16;
  QList<QImage> kinds;
  for (const char* kind : { "smooth", "cells", "plasma" })
  {
    set(*noise, "kind", kind);
    const QImage image = drawnImage(*noise);
    QVERIFY2(colorCount(image) > fewestShades, kind);

    // Another seed, another pattern; back to the first seed, the same image again.
    set(*noise, "seed", 2);
    QVERIFY2(drawnImage(*noise) != image, kind);
    set(*noise, "seed", 1);
    QCOMPARE(drawnImage(*noise), image);
    kinds.append(image);
  }
  QVERIFY(kinds.at(0) != kinds.at(1) && kinds.at(1) != kinds.at(2) && kinds.at(0) != kinds.at(2));

  // Black and white by default.
  QCOMPARE(QColor(kinds.at(2).pixel(ODD_MIDDLE, ODD_MIDDLE)).saturation(), 0);
}

namespace {

/// The presets of Reaction Diffusion, and the seeds its test of life tries.
const QStringList REACTION_DIFFUSION_STYLES = { "embers", "reef", "cinders", "magma", "spots", "coral", "holes",
                                                "sprinkles", "brain", "mold", "noodles", "twigs", "veining", "pebbles" };
const QList<int> LIFE_SEEDS = { 1, 2, 3, 42, 999 };

/// Generations after which a preset must still live, and a while of three seconds.
const int LIFE_GENERATIONS = 5000;
const int MOVING_GENERATIONS = 1080;

/// A change of preset: the generations a pattern is left to settle before it, those it is
/// followed after it, and between two looks at the image, fewer than the watch waits before
/// it sows drops again, so that an image that became empty is seen empty.
const int SETTLING_GENERATIONS = 9000;
const int CHANGE_GENERATIONS = 4500;
const int LOOK_GENERATIONS = 300;

/// The style keeps the pattern alive: a copy of the shader whose feeds are all so low that every
/// pattern dies out, the generations it is given to do so, and those within which the drops
/// sown again show.
const char* const LIVING_FEED = "const float FEED_LEFT = 0.015;";
const char* const DEAD_FEED = "const float FEED_LEFT = 0.0001;";
const char* const LIVING_FEED_RIGHT = "const float FEED_RIGHT = 0.0975;";
const char* const DEAD_FEED_RIGHT = "const float FEED_RIGHT = 0.0001;";
const int DYING_GENERATIONS = 3000;
const int SOWN_AGAIN_GENERATIONS = 3000;
const int SOWN_AGAIN_LOOK_GENERATIONS = 90;

/// The test of the motions: a preset that ends up still, the generations it is left to
/// settle, and those over which Drift and Flow keep it changing, looked at every so many.
const char* const STILL_STYLE = "holes";
const int MOTION_SETTLING_GENERATIONS = 9000;
const int MOTION_GENERATIONS = 7200;
const int MOTION_LOOK_GENERATIONS = 360;

/// The test of Add Drop on an empty image: the generations after which its drop must still be
/// seen, a second and then ten seconds, and the preset whose pattern does not grow from it;
/// Twigs keeps one spot.
const int ADDED_SHORT_LIFE = 360;
const int ADDED_LONG_LIFE = 3600;
const char* const ADDED_DROP_KEEPS_ONE_SPOT = "twigs";

/// The test of Midpoint: the generations the pattern grows for, and the midpoints tried, from
/// the thickest pattern to the thinnest.
const int MIDPOINT_GENERATIONS = 1800;
const double TRIED_MIDPOINTS[] = { 0.2, 0.5, 0.8 };

/// The test of the smoothed reading: a grid of 128 cells shown on an image of 1024 pixels, 8
/// pixels to a cell; the columns of pixels that fall on the middles of the cells, where the
/// straight blend between four cells bends; the generations the pattern grows for; and how much
/// more the shade may bend there than elsewhere, on average.
const int SMOOTH_GRID = 128;
const int SMOOTH_IMAGE = 1024;
const int SMOOTH_PIXELS_PER_CELL = SMOOTH_IMAGE / SMOOTH_GRID;
const int SMOOTH_GENERATIONS = 1800;
const double MOST_BEND_RATIO = 1.5;

/// The largest drop, in cells, which the samples of the image see.
const double LARGEST_DROP = 26.0;

/// Densities of the drops of the start, below and above the 20 % of the file.
const double FEW_START_DROPS = 0.02;
const double MANY_START_DROPS = 0.6;

/// The test of Drop Density: the densities and the sizes of drops it is tried with, the
/// grid sizes, 0 for Follow Resolution, the image it follows then, and the bounds of the share
/// of the image the drops cover, times the density: below it, as drops overlap, and a little
/// above it, as the samples of the image are few. Each grid is drawn at its own size, a pixel
/// for a cell, so that the drawing does not spread the drops.
const double TRIED_DENSITIES[] = { 0.1, 0.3 };
const double TRIED_DROP_SIZES[] = { 4.0, 26.0 };
const int TRIED_GRID_SIZES[] = { 128, 256, 512, 1024, 0 };
const int FOLLOWED_RESOLUTION = 128;
const double LEAST_COVER = 0.6;
const double MOST_COVER = 1.15;

/// A rectangular image, twice as wide as high, drawn a pixel for a cell at a Grid Size of its
/// height, and the density tried on it.
const int WIDE_WIDTH = 512;
const int WIDE_HEIGHT = 256;
const double WIDE_DENSITY = 0.3;

/// The test of Drop Size on grids of every size: the grid of the file, the other grids, how far
/// the cells a drop covers may differ from those on the first, as its place falls otherwise
/// between the cells, and the presets whose drops of the start died out on those grids when
/// Drop Size counted in parts of the grid, left the generations of ten seconds.
const int REFERENCE_GRID_SIZE = 256;
const int OTHER_GRID_SIZES[] = { 128, 1024 };
const double SAME_DROP_TOLERANCE = 0.1;
const char* const FRAGILE_PRESETS[] = { "spots", "cinders", "sprinkles" };
const int OTHER_GRID_LIFE = 3600;

/// A difference of red, out of 255, that is a change; and the least spread of red, between
/// the darkest and the lightest pixel, of an image that is not plain.
const int CHANGE_LEVEL = 8;
const int PLAIN_SPREAD = 32;

/// One pixel in so many, across and down, is compared.
const int SAMPLE_STEP = 4;

/// Returns how many pixels of an image are lighter than black, the colour of an empty image.
int coveredPixels(const QImage& image)
{
  int covered = 0;
  for (int y = 0; y < image.height(); y++)
    for (int x = 0; x < image.width(); x++)
      if (image.pixelColor(x, y).red() > CHANGE_LEVEL)
        covered++;
  return covered;
}

/// Returns a new Reaction Diffusion, drawn at the size of the tests and stopped: its
/// generations go by Step only.
std::unique_ptr<IsfGenerator> stoppedReactionDiffusion()
{
  std::unique_ptr<IsfGenerator> rd(qobject_cast<IsfGenerator*>(shipped("reaction-diffusion.fs").release()));
  if (rd)
  {
    rd->setResolution(SIZE);
    rd->settings()->find("speed")->setValue(0.0);
    rd->play();
  }
  return rd;
}

/// Returns the spread of red of an image, between its darkest and its lightest pixel.
int redSpread(const QImage& image)
{
  int low = 255;
  int high = 0;
  for (int y = 0; y < image.height(); y += SAMPLE_STEP)
    for (int x = 0; x < image.width(); x += SAMPLE_STEP)
    {
      low = qMin(low, image.pixelColor(x, y).red());
      high = qMax(high, image.pixelColor(x, y).red());
    }
  return high - low;
}

/// Returns how many pixels changed from one image to the other.
int changedPixels(const QImage& before, const QImage& after)
{
  int changed = 0;
  for (int y = 0; y < before.height(); y += SAMPLE_STEP)
    for (int x = 0; x < before.width(); x += SAMPLE_STEP)
      if (qAbs(before.pixelColor(x, y).red() - after.pixelColor(x, y).red()) > CHANGE_LEVEL)
        changed++;
  return changed;
}

/// Returns a new generator of a shader shipped with MapMap, read from its file and not from
/// the registry: what the file declares is checked also on a machine whose graphics card
/// refuses the shader (see FloatImages). Null when the file is not found or not valid.
GeneratorPtr shippedFromItsFile(const char* fileName)
{
  QStringList folders = ShaderLibrary::shippedFolders();
  folders << ShaderLibrary::BUILT_IN_FOLDER;
  for (const QString& folder : folders)
  {
    const QString path = QDir(folder).filePath(QLatin1String(fileName));
    if (!QFile::exists(path))
      continue;
    const IsfGenerator::ShaderPtr shader(
        new IsfShader(IsfShader::fromFile(path, ShaderLibrary::SHIPPED_ID_PREFIX + QLatin1String(fileName))));
    if (!shader->isValid())
    {
      qWarning() << shader->error();
      return GeneratorPtr();
    }
    return GeneratorPtr(new IsfGenerator(shader));
  }
  return GeneratorPtr();
}

} // namespace

void TestGenerators::reactionDiffusionDeclaresItsSettings()
{
  GeneratorPtr rd = shippedFromItsFile("reaction-diffusion.fs");
  QVERIFY(rd);
  const QStringList paths = leafPaths(*rd);
  // Speed of every simulation; the pattern, with Reset beside the buttons of the file; the
  // colours, the motions, the start, the view, and Advanced, with Step.
  QStringList expected = { "speed", "preset", "structure", "density", "reset", "clear", "add_drop" };
  QCOMPARE(paths.mid(paths.indexOf("speed"), expected.size()), expected);
  QVERIFY(paths.indexOf("midpoint") == paths.indexOf("softness") + 1);
  expected = { "drift", "flow", "variation", "seed", "coverage", "drop_size", "auto_reset",
               "position", "scale", "rotation", "neighbors", "grid_size", "step" };
  QCOMPARE(paths.mid(paths.indexOf("drift")), expected);
  QVERIFY(paths.indexOf("palette") > paths.indexOf("add_drop") && paths.indexOf("palette") < paths.indexOf("drift"));
  QCOMPARE(rd->settings()->find("structure")->info().unit(), SettingInfo::Percent);
  QCOMPARE(rd->settings()->find("density")->info().unit(), SettingInfo::Percent);
  QCOMPARE(rd->settings()->find("position")->info().type(), SettingInfo::Point);
  QCOMPARE(rd->settings()->find("rotation")->info().unit(), SettingInfo::Degrees);
  QCOMPARE(rd->settings()->find("drift")->value().toDouble(), 0.0);
  QCOMPARE(rd->settings()->find("flow")->value().toDouble(), 0.0);
  QCOMPARE(rd->settings()->find("variation")->info().unit(), SettingInfo::Percent);
  QCOMPARE(rd->settings()->find("auto_reset")->value().toBool(), true);
  QCOMPARE(rd->settings()->find("coverage")->info().unit(), SettingInfo::Percent);
  QCOMPARE(rd->settings()->find("grid_size")->value().toString(), QString("256"));
  QCOMPARE(rd->settings()->find("drop_size")->info().type(), SettingInfo::Range);
  QCOMPARE(rd->settings()->find("drop_size")->info().unit(), SettingInfo::Cells);
  QCOMPARE(rd->imageShape(), Generator::RectangularImage);
  QVERIFY(rd->settings()->find("add_drop")->info().isMomentary());
  QVERIFY(rd->settings()->find("clear")->info().isMomentary());
  QCOMPARE(rd->settings()->find("neighbors")->value().toString(), QString("fast"));

  // The groups, in their order; Reset in Pattern and Step in Advanced, as the file says;
  // Advanced is folded.
  QStringList groups;
  for (const SettingDisplayGroup& group : rd->settings()->displayGroups())
  {
    groups << group.id;
    QCOMPARE(group.collapsedByDefault, group.id == "advanced");
  }
  QCOMPARE(groups, QStringList({ "pattern", "color", "motion", "drops", "view", "advanced" }));
  QCOMPARE(rd->settings()->find("reset")->info().displayGroup(), QString("pattern"));
  QCOMPARE(rd->settings()->find("step")->info().displayGroup(), QString("advanced"));
  // From black to white by default, as Gradient, so as not to suggest colours.
  QCOMPARE(rd->settings()->find("palette")->value().toString(), QString("two_colors"));
  QCOMPARE(rd->settings()->find("color_a")->value().value<QColor>(), QColor(Qt::black));
  QCOMPARE(rd->settings()->find("color_b")->value().value<QColor>(), QColor(Qt::white));
  QCOMPARE(rd->settings()->find("speed")->info().displayGroup(), QString());

  // The presets are places of Structure and Density, which are beside them: a preset sets
  // them, and moving one makes the preset Custom. The project keeps Structure and Density.
  Setting* preset = rd->settings()->find("preset");
  Setting* structure = rd->settings()->find("structure");
  Setting* density = rd->settings()->find("density");
  QCOMPARE(preset->value().toString(), QString("spots"));
  QVERIFY(!preset->info().isStored());
  QVERIFY(preset->setValue("noodles"));
  QCOMPARE(structure->value().toDouble(), 0.881);
  QCOMPARE(density->value().toDouble(), 0.406);
  QVERIFY(density->setValue(0.5));
  QCOMPARE(preset->value().toString(), QString("custom"));
  QVERIFY(density->setValue(0.406));
  QCOMPARE(preset->value().toString(), QString("noodles"));
  QVERIFY(structure->setValue(0.8));
  QCOMPARE(preset->value().toString(), QString("custom"));
  QVERIFY(structure->setValue(0.881));
  QCOMPARE(preset->value().toString(), QString("noodles"));
  for (const QString& named : REACTION_DIFFUSION_STYLES)
  {
    QVERIFY(preset->setValue(named));
    QCOMPARE(preset->value().toString(), named);
  }
}

void TestGenerators::reactionDiffusionStaysAlive_data()
{
  QTest::addColumn<QString>("style");
  QTest::addColumn<int>("seed");
  for (const QString& style : REACTION_DIFFUSION_STYLES)
    for (int seed : LIFE_SEEDS)
      QTest::newRow(qPrintable(QString("%1, seed %2").arg(style).arg(seed))) << style << seed;
}

void TestGenerators::reactionDiffusionStaysAlive()
{
  QFETCH(QString, style);
  QFETCH(int, seed);
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  if (!FloatImages::isSupported())
    QSKIP("No images of floating-point numbers on this machine");

  std::unique_ptr<IsfGenerator> rd = stoppedReactionDiffusion();
  QVERIFY(rd);
  QVERIFY(rd->settings()->find("preset")->setValue(style));
  QVERIFY(rd->settings()->find("seed")->setValue(seed));
  // The whole grid, where every drop shows.
  QVERIFY(rd->settings()->find("scale")->setValue(1.0));
  drawnImage(*rd);

  // After 5000 generations, 5000 more and 5000 more, a pattern: it may end up still, but it does not
  // die out.
  QVERIFY2(redSpread(advanced(*rd, LIFE_GENERATIONS)) > PLAIN_SPREAD, "the pattern died out");
  QVERIFY2(redSpread(advanced(*rd, LIFE_GENERATIONS)) > PLAIN_SPREAD, "the pattern died out later");

  QVERIFY2(redSpread(advanced(*rd, LIFE_GENERATIONS)) > PLAIN_SPREAD, "the pattern died out at last");
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
}

void TestGenerators::reactionDiffusionLivesThroughAChangeOfPattern_data()
{
  QTest::addColumn<QString>("from");
  QTest::addColumn<QString>("to");
  // Changes that empty the image when feed and kill jump at once.
  QTest::newRow("coral to spots") << "coral" << "spots";
  QTest::newRow("holes to brain") << "holes" << "brain";
  QTest::newRow("noodles to cinders") << "noodles" << "cinders";
  QTest::newRow("veining to embers") << "veining" << "embers";
}

void TestGenerators::reactionDiffusionLivesThroughAChangeOfPattern()
{
  QFETCH(QString, from);
  QFETCH(QString, to);
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  if (!FloatImages::isSupported())
    QSKIP("No images of floating-point numbers on this machine");

  std::unique_ptr<IsfGenerator> rd = stoppedReactionDiffusion();
  QVERIFY(rd);
  QVERIFY(rd->settings()->find("preset")->setValue(from));
  QVERIFY(rd->settings()->find("scale")->setValue(1.0));
  drawnImage(*rd);
  QVERIFY(redSpread(advanced(*rd, SETTLING_GENERATIONS)) > PLAIN_SPREAD);

  // The style glides to that of the new preset: the pattern turns into the new one, and the image
  // is never empty on the way.
  QVERIFY(rd->settings()->find("preset")->setValue(to));
  for (int generation = 0; generation < CHANGE_GENERATIONS; generation += LOOK_GENERATIONS)
    QVERIFY2(redSpread(advanced(*rd, LOOK_GENERATIONS)) > PLAIN_SPREAD,
             qPrintable(QString("the image became empty %1 generations after the change").arg(generation)));
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
}

void TestGenerators::reactionDiffusionResetsItselfWhenEmpty()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  if (!FloatImages::isSupported())
    QSKIP("No images of floating-point numbers on this machine");

  // The style keeps every pattern alive: a copy of the shader where nothing lives.
  QFile file(QDir(QStringLiteral(MAPMAP_SHADERS_SOURCE_DIR)).filePath(QStringLiteral("reaction-diffusion.fs")));
  QVERIFY(file.open(QIODevice::ReadOnly));
  QByteArray text = file.readAll();
  QVERIFY(text.contains(LIVING_FEED) && text.contains(LIVING_FEED_RIGHT));
  text.replace(LIVING_FEED, DEAD_FEED).replace(LIVING_FEED_RIGHT, DEAD_FEED_RIGHT);
  IsfGenerator rd(IsfGenerator::ShaderPtr(new IsfShader(
    IsfShader::fromText(text, QStringLiteral("test.shaders:dead.fs"), QStringLiteral("dead.fs")))));
  rd.setResolution(SIZE);
  rd.settings()->find("speed")->setValue(0.0);
  rd.play();
  QVERIFY(rd.settings()->find("scale")->setValue(1.0));
  QVERIFY(rd.settings()->find("auto_reset")->setValue(false));
  drawnImage(rd);

  // The pattern dies out; Auto Reset off, the image stays empty.
  int dying = 0;
  while (redSpread(advanced(rd, LOOK_GENERATIONS)) > 1 && dying < DYING_GENERATIONS)
    dying += LOOK_GENERATIONS;
  QVERIFY2(dying < DYING_GENERATIONS, "the pattern did not die out");
  QVERIFY2(redSpread(advanced(rd, SOWN_AGAIN_GENERATIONS)) <= 1, "drops were sown with Auto Reset off");

  // On: nobody adds a drop, yet drops come back, those of the start sown again; here, they die
  // out again.
  QVERIFY(rd.settings()->find("auto_reset")->setValue(true));
  bool sown = false;
  for (int generation = 0; generation < SOWN_AGAIN_GENERATIONS && !sown; generation += SOWN_AGAIN_LOOK_GENERATIONS)
    sown = redSpread(advanced(rd, SOWN_AGAIN_LOOK_GENERATIONS)) > PLAIN_SPREAD;
  QVERIFY2(sown, "no drops were sown again");
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
}

void TestGenerators::reactionDiffusionKeepsMovingWithDriftAndFlow()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  if (!FloatImages::isSupported())
    QSKIP("No images of floating-point numbers on this machine");

  std::unique_ptr<IsfGenerator> rd = stoppedReactionDiffusion();
  QVERIFY(rd);
  QVERIFY(rd->settings()->find("preset")->setValue(STILL_STYLE));
  QVERIFY(rd->settings()->find("scale")->setValue(1.0));
  drawnImage(*rd);
  advanced(*rd, MOTION_SETTLING_GENERATIONS);

  // At full Drift and Flow, a pattern that would end up still keeps changing, and lives.
  QVERIFY(rd->settings()->find("drift")->setValue(1.0));
  QVERIFY(rd->settings()->find("flow")->setValue(1.0));
  QImage before = advanced(*rd, MOTION_LOOK_GENERATIONS);
  for (int generation = 0; generation < MOTION_GENERATIONS; generation += MOTION_LOOK_GENERATIONS)
  {
    const QImage after = advanced(*rd, MOTION_LOOK_GENERATIONS);
    QVERIFY2(redSpread(after) > PLAIN_SPREAD, qPrintable(QString("the pattern died out after %1 generations").arg(generation)));
    QVERIFY2(changedPixels(before, after) > 0, qPrintable(QString("the pattern stopped after %1 generations").arg(generation)));
    before = after;
  }
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
}

void TestGenerators::reactionDiffusionAnswersItsButtons()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  if (!FloatImages::isSupported())
    QSKIP("No images of floating-point numbers on this machine");

  std::unique_ptr<IsfGenerator> rd = stoppedReactionDiffusion();
  QVERIFY(rd);
  const QImage start = drawnImage(*rd);
  QVERIFY2(redSpread(start) > PLAIN_SPREAD, "no drops at the start");
  const QImage grown = advanced(*rd, MOVING_GENERATIONS);
  const int generations = rd->generationCount();

  // Scale zooms at once, without a generation.
  QVERIFY(rd->settings()->find("scale")->setValue(3.0));
  QVERIFY(changedPixels(grown, drawnImage(*rd)) > 0);
  QCOMPARE(rd->generationCount(), generations);

  // Another style goes on from the pattern there is.
  QVERIFY(rd->settings()->find("preset")->setValue("brain"));
  advanced(*rd, 1);
  QCOMPARE(rd->generationCount(), generations + 1);

  // Clear empties it: the first colour everywhere, and nothing grows.
  QVERIFY(rd->settings()->find("clear")->setValue(true));
  const QImage cleared = advanced(*rd, 1);
  QVERIFY(redSpread(cleared) <= 1);
  QVERIFY(redSpread(advanced(*rd, MOVING_GENERATIONS)) <= 1);

  // Add Drop throws a few drops, of a Drop Size, without starting again: the whole grid is
  // looked at, with a drop large enough to be seen.
  QVERIFY(rd->settings()->find("scale")->setValue(1.0));
  QVERIFY(rd->settings()->find("drop_size")->setValue(QPointF(LARGEST_DROP, LARGEST_DROP)));
  const int beforeDrop = rd->generationCount();
  QVERIFY(rd->settings()->find("add_drop")->setValue(true));
  const QImage oneDrop = advanced(*rd, 1);
  QVERIFY(redSpread(oneDrop) > PLAIN_SPREAD);
  QCOMPARE(rd->generationCount(), beforeDrop + 1);
  // A few drops of 26 cells at most, a tenth of the grid of 256, cover less than a twentieth
  // of the image.
  const int samples = (SIZE / SAMPLE_STEP) * (SIZE / SAMPLE_STEP);
  const int covered = changedPixels(cleared, oneDrop);
  QVERIFY2(covered > 0 && covered <= samples / 20, qPrintable(QString("%1 samples of %2 changed").arg(covered).arg(samples)));
  QVERIFY(rd->settings()->find("drop_size")->setValue(rd->settings()->find("drop_size")->info().defaultValue()));

  // Reset starts again from the drops of the seed.
  QVERIFY(rd->settings()->find("reset")->setValue(true));
  QVERIFY(rd->settings()->find("scale")->setValue(rd->settings()->find("scale")->info().defaultValue()));
  QCOMPARE(changedPixels(start, drawnImage(*rd)), 0);
  QCOMPARE(rd->generationCount(), 1);

  // Drop Density and Drop Size change the next start, not the simulation there is: the
  // whole grid is looked at, after Reset, with fewer and smaller drops, then more and larger.
  QVERIFY(rd->settings()->find("scale")->setValue(1.0));
  QVERIFY(rd->settings()->find("reset")->setValue(true));
  const int usual = changedPixels(cleared, drawnImage(*rd));
  const int afterReset = rd->generationCount();
  QVERIFY(rd->settings()->find("coverage")->setValue(FEW_START_DROPS));
  QCOMPARE(rd->generationCount(), afterReset);
  QVERIFY(rd->settings()->find("reset")->setValue(true));
  const int few = changedPixels(cleared, drawnImage(*rd));
  QVERIFY2(few > 0 && few < usual, qPrintable(QString("%1 samples covered with few drops, %2 usually").arg(few).arg(usual)));
  QVERIFY(rd->settings()->find("coverage")->setValue(MANY_START_DROPS));
  QVERIFY(rd->settings()->find("drop_size")->setValue(QPointF(LARGEST_DROP, LARGEST_DROP)));
  QVERIFY(rd->settings()->find("reset")->setValue(true));
  const int many = changedPixels(cleared, drawnImage(*rd));
  QVERIFY2(many > usual, qPrintable(QString("%1 samples covered with many large drops, %2 usually").arg(many).arg(usual)));
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
}

void TestGenerators::reactionDiffusionDropsCoverTheirDensity()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  if (!FloatImages::isSupported())
    QSKIP("No images of floating-point numbers on this machine");

  // The drops of the start cover about the share of the image that Drop Density says, small
  // or large, on a grid of any size: the larger the drops, the fewer. Empty is black.
  std::unique_ptr<IsfGenerator> rd = stoppedReactionDiffusion();
  QVERIFY(rd);
  for (const int grid : TRIED_GRID_SIZES)
  {
    const int side = grid ? grid : FOLLOWED_RESOLUTION;
    rd->setResolution(side);
    const int samples = (side / SAMPLE_STEP) * (side / SAMPLE_STEP);
    QVERIFY(rd->settings()->find("grid_size")->setValue(grid ? QString::number(grid) : QString("follow_resolution")));
    for (const double size : TRIED_DROP_SIZES)
      for (const double density : TRIED_DENSITIES)
      {
        QVERIFY(rd->settings()->find("drop_size")->setValue(QPointF(size, size)));
        QVERIFY(rd->settings()->find("coverage")->setValue(density));
        QVERIFY(rd->settings()->find("reset")->setValue(true));
        const QImage start = drawnImage(*rd);
        QCOMPARE(rd->generationCount(), 1);
        int covered = 0;
        for (int y = 0; y < start.height(); y += SAMPLE_STEP)
          for (int x = 0; x < start.width(); x += SAMPLE_STEP)
            if (start.pixelColor(x, y).red() > CHANGE_LEVEL)
              covered++;
        const double share = double(covered) / samples;
        QVERIFY2(share >= LEAST_COVER * density && share <= MOST_COVER * density,
                 qPrintable(QString("grid %1, drops of %2: %3 of the image covered for a density of %4")
                              .arg(grid).arg(size).arg(share).arg(density)));
      }
  }

  // On a rectangular image, the grid takes its proportions, Grid Size cells along the shorter
  // side, and the drops cover the same share of it.
  rd->setImageSize(WIDE_WIDTH, WIDE_HEIGHT);
  QVERIFY(rd->settings()->find("grid_size")->setValue(QString::number(WIDE_HEIGHT)));
  QVERIFY(rd->settings()->find("drop_size")->setValue(rd->settings()->find("drop_size")->info().defaultValue()));
  QVERIFY(rd->settings()->find("coverage")->setValue(WIDE_DENSITY));
  QVERIFY(rd->settings()->find("reset")->setValue(true));
  const QImage wide = drawnImage(*rd);
  QCOMPARE(wide.size(), QSize(WIDE_WIDTH, WIDE_HEIGHT));
  const double wideShare = double(coveredPixels(wide)) / (WIDE_WIDTH * WIDE_HEIGHT);
  QVERIFY2(wideShare >= LEAST_COVER * WIDE_DENSITY && wideShare <= MOST_COVER * WIDE_DENSITY,
           qPrintable(QString("%1 of a wide image covered for a density of %2").arg(wideShare).arg(WIDE_DENSITY)));
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
}

void TestGenerators::reactionDiffusionDropsKeepTheirSizeInCells()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  if (!FloatImages::isSupported())
    QSKIP("No images of floating-point numbers on this machine");

  // Drop Size counts on a grid of 256 cells, whatever Grid Size: Add Drop covers as many cells
  // on a smaller grid or a larger one, each drawn a pixel for a cell.
  std::unique_ptr<IsfGenerator> rd = stoppedReactionDiffusion();
  QVERIFY(rd);
  QVERIFY(rd->settings()->find("auto_reset")->setValue(false));
  const auto thrownOn = [&rd](int grid) {
    rd->setResolution(grid);
    // Each grid starts again, so that Add Drop falls at the same generation and draws the
    // same drops, then Clear empties it.
    rd->settings()->find("grid_size")->setValue(QString::number(grid));
    rd->settings()->find("reset")->setValue(true);
    advanced(*rd, 1);
    rd->settings()->find("clear")->setValue(true);
    advanced(*rd, 1);
    rd->settings()->find("add_drop")->setValue(true);
    return coveredPixels(advanced(*rd, 1));
  };
  const int reference = thrownOn(REFERENCE_GRID_SIZE);
  QVERIFY(reference > 0);
  for (const int grid : OTHER_GRID_SIZES)
  {
    const int thrown = thrownOn(grid);
    QVERIFY2(qAbs(thrown - reference) <= SAME_DROP_TOLERANCE * reference,
             qPrintable(QString("%1 cells thrown on a grid of %2, %3 on one of %4").arg(thrown).arg(grid).arg(reference).arg(REFERENCE_GRID_SIZE)));
  }
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
}

void TestGenerators::reactionDiffusionLivesOnOtherGrids_data()
{
  QTest::addColumn<QString>("style");
  QTest::addColumn<int>("grid");
  for (const int grid : OTHER_GRID_SIZES)
    for (const char* const style : FRAGILE_PRESETS)
      QTest::newRow(qPrintable(QString("%1 %2").arg(style).arg(grid))) << QString(style) << grid;
}

void TestGenerators::reactionDiffusionLivesOnOtherGrids()
{
  QFETCH(QString, style);
  QFETCH(int, grid);
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  if (!FloatImages::isSupported())
    QSKIP("No images of floating-point numbers on this machine");

  // On a smaller grid or a larger one, the drops of the start still live after ten seconds,
  // Auto Reset off, in the presets that are the first to die out.
  std::unique_ptr<IsfGenerator> rd = stoppedReactionDiffusion();
  QVERIFY(rd);
  rd->setResolution(grid);
  QVERIFY(rd->settings()->find("auto_reset")->setValue(false));
  QVERIFY(rd->settings()->find("grid_size")->setValue(QString::number(grid)));
  QVERIFY(rd->settings()->find("preset")->setValue(style));
  QVERIFY(rd->settings()->find("reset")->setValue(true));
  QVERIFY2(coveredPixels(advanced(*rd, OTHER_GRID_LIFE)) > 0, "the drops of the start died out within ten seconds");
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
}

void TestGenerators::reactionDiffusionGrowsFromAddedDrops_data()
{
  QTest::addColumn<QString>("style");
  for (const QString& style : REACTION_DIFFUSION_STYLES)
    QTest::newRow(qPrintable(style)) << style;
}

void TestGenerators::reactionDiffusionGrowsFromAddedDrops()
{
  QFETCH(QString, style);
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  if (!FloatImages::isSupported())
    QSKIP("No images of floating-point numbers on this machine");

  // After Clear, the drop of Add Drop is seen to live in every preset, Auto Reset off: the
  // pattern grows from it, but in Twigs, which keeps one spot.
  std::unique_ptr<IsfGenerator> rd = stoppedReactionDiffusion();
  QVERIFY(rd);
  QVERIFY(rd->settings()->find("auto_reset")->setValue(false));
  QVERIFY(rd->settings()->find("preset")->setValue(style));
  advanced(*rd, 1);
  QVERIFY(rd->settings()->find("clear")->setValue(true));
  QCOMPARE(coveredPixels(advanced(*rd, 1)), 0);
  QVERIFY(rd->settings()->find("add_drop")->setValue(true));
  const int thrown = coveredPixels(advanced(*rd, 1));
  QVERIFY(thrown > 0);
  const int afterASecond = coveredPixels(advanced(*rd, ADDED_SHORT_LIFE));
  QVERIFY2(afterASecond > 0, "the drop died out within a second");
  const int afterTenSeconds = coveredPixels(advanced(*rd, ADDED_LONG_LIFE - ADDED_SHORT_LIFE));
  QVERIFY2(afterTenSeconds > 0, "the drop died out within ten seconds");
  if (style != QLatin1String(ADDED_DROP_KEEPS_ONE_SPOT))
    QVERIFY2(afterTenSeconds > thrown, qPrintable(QString("%1 pixels thrown, %2 after ten seconds").arg(thrown).arg(afterTenSeconds)));
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
}

void TestGenerators::reactionDiffusionMidpointMovesTheEdge()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  if (!FloatImages::isSupported())
    QSKIP("No images of floating-point numbers on this machine");

  // Sharp black and white: the lower the midpoint, the more of the pattern is white, the
  // simulation unchanged.
  std::unique_ptr<IsfGenerator> rd = stoppedReactionDiffusion();
  QVERIFY(rd);
  QVERIFY(rd->settings()->find("softness")->setValue(0.0));
  advanced(*rd, MIDPOINT_GENERATIONS);
  int previous = SIZE * SIZE + 1;
  for (const double midpoint : TRIED_MIDPOINTS)
  {
    QVERIFY(rd->settings()->find("midpoint")->setValue(midpoint));
    const int white = coveredPixels(drawnImage(*rd));
    QVERIFY2(white < previous, qPrintable(QString("%1 pixels lit at a midpoint of %2, %3 before").arg(white).arg(midpoint).arg(previous)));
    previous = white;
  }

  // At the ends, one colour, the empty cells included: white at 0, black at 1.
  QVERIFY(rd->settings()->find("midpoint")->setValue(0.0));
  QCOMPARE(coveredPixels(drawnImage(*rd)), SIZE * SIZE);
  QVERIFY(rd->settings()->find("midpoint")->setValue(1.0));
  QCOMPARE(coveredPixels(drawnImage(*rd)), 0);
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
}

void TestGenerators::reactionDiffusionShowsLargeCellsSmoothly()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");
  if (!FloatImages::isSupported())
    QSKIP("No images of floating-point numbers on this machine");

  // Blended, on cells of 8 pixels: the shade bends as much on the middles of the cells as
  // between them. A straight blend between four cells would bend there only.
  std::unique_ptr<IsfGenerator> rd = stoppedReactionDiffusion();
  QVERIFY(rd);
  rd->setResolution(SMOOTH_IMAGE);
  QVERIFY(rd->settings()->find("grid_size")->setValue(QString::number(SMOOTH_GRID)));
  QVERIFY(rd->settings()->find("reset")->setValue(true));
  const QImage image = advanced(*rd, SMOOTH_GENERATIONS);
  double onMiddles = 0.0;
  double elsewhere = 0.0;
  int middles = 0;
  int others = 0;
  for (int y = 0; y < image.height(); y++)
    for (int x = 1; x + 1 < image.width(); x++)
    {
      const int bend = std::abs(image.pixelColor(x - 1, y).red() - 2 * image.pixelColor(x, y).red()
                                + image.pixelColor(x + 1, y).red());
      const int column = x % SMOOTH_PIXELS_PER_CELL;
      if (column == SMOOTH_PIXELS_PER_CELL / 2 - 1 || column == SMOOTH_PIXELS_PER_CELL / 2)
      {
        onMiddles += bend;
        middles++;
      }
      else
      {
        elsewhere += bend;
        others++;
      }
    }
  const double ratio = (onMiddles / middles) / (elsewhere / others);
  QVERIFY2(ratio < MOST_BEND_RATIO, qPrintable(QString("the shade bends %1 times more on the middles of the cells").arg(ratio)));
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
}

void TestGenerators::colorWheelFoldsItsSeldomChangedGroups()
{
  // The geometry and the colours are what one changes; the radial colour and the animation
  // are folded at first, out of the way.
  GeneratorPtr wheel = shipped("color-wheel.fs");
  QStringList folded;
  QStringList unfolded;
  for (const SettingDisplayGroup& group : wheel->settings()->displayGroups())
    (group.collapsedByDefault ? folded : unfolded).append(group.id);
  QCOMPARE(unfolded, QStringList({ "geometry", "color" }));
  QCOMPARE(folded, QStringList({ "radial_color", "animation" }));
}

namespace {

/// Pure red and pure green, whose blends are told apart by the path they take.
const QColor PURE_RED(255, 0, 0);
const QColor PURE_GREEN(0, 255, 0);

/// Bounds of an orange, between red and green on the shorter way round the hues, which a
/// straight blend never makes: it darkens the red as it adds green.
const int ORANGE_MIN_RED = 200;
const int ORANGE_MIN_GREEN = 100;
const int ORANGE_MAX_BLUE = 60;

/// Bounds of a vivid orange, with all its red, which the shorter way round the hues goes
/// through from red to green; a straight line in OKLab loses red sooner, below 245.
const int VIVID_ORANGE_MIN_RED = 250;
const int VIVID_ORANGE_MIN_GREEN = 90;
const int VIVID_ORANGE_MAX_GREEN = 160;

/// Bounds of a blue, on the longer way round: much more blue than red or green.
const int BLUE_MIN_BLUE = 200;
const int BLUE_LEAD = 50;

/// Whether a pixel of the image is orange, and whether one is blue.
struct HuesFound
{
  bool orange = false;
  bool vividOrange = false;
  bool blue = false;
};

HuesFound huesIn(const QImage& image)
{
  HuesFound found;
  for (int y = 0; y < image.height(); y++)
    for (int x = 0; x < image.width(); x++)
    {
      const QColor c = image.pixelColor(x, y);
      if (c.red() > ORANGE_MIN_RED && c.green() > ORANGE_MIN_GREEN && c.blue() < ORANGE_MAX_BLUE)
        found.orange = true;
      if (c.red() >= VIVID_ORANGE_MIN_RED && c.green() >= VIVID_ORANGE_MIN_GREEN &&
          c.green() <= VIVID_ORANGE_MAX_GREEN && c.blue() < ORANGE_MAX_BLUE)
        found.vividOrange = true;
      if (c.blue() > BLUE_MIN_BLUE && c.blue() > c.red() + BLUE_LEAD && c.blue() > c.green() + BLUE_LEAD)
        found.blue = true;
    }
  return found;
}

} // namespace

void TestGenerators::patternsBlendThroughTheHues()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  // Gradient: Linear, a straight line in OKLab, from red to green through orange, losing red
  // as it gains green; Circular, round the hues in the order of the rainbow, keeps all the red
  // longer; Reverse Circular goes the other way, through violet and blue.
  GeneratorPtr gradient = shipped("gradient.fs");
  gradient->setResolution(ODD_SIZE);
  set(*gradient, "speed", 0.0);
  set(*gradient, "color_a", PURE_RED);
  set(*gradient, "color_b", PURE_GREEN);
  HuesFound found = huesIn(drawnImage(*gradient));
  QVERIFY(found.orange && !found.vividOrange && !found.blue);
  set(*gradient, "transition", "circular");
  found = huesIn(drawnImage(*gradient));
  QVERIFY(found.orange && found.vividOrange && !found.blue);
  set(*gradient, "transition", "reverse_circular");
  found = huesIn(drawnImage(*gradient));
  QVERIFY(!found.orange && found.blue);

  // Noise: as Blend says, the longer way round too.
  GeneratorPtr noise = shipped("noise.fs");
  noise->setResolution(ODD_SIZE);
  set(*noise, "speed", 0.0);
  set(*noise, "color_a", PURE_RED);
  set(*noise, "color_b", PURE_GREEN);
  found = huesIn(drawnImage(*noise));
  QVERIFY(!found.orange && !found.blue);
  set(*noise, "blend", "hue");
  found = huesIn(drawnImage(*noise));
  QVERIFY(found.orange && !found.blue);
  set(*noise, "blend", "rainbow");
  found = huesIn(drawnImage(*noise));
  QVERIFY(found.blue);
}
