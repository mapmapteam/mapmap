/*
 * TestTextGenerator.cpp
 *
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "TestTextGenerator.h"

#include "FrameCounter.h"
#include "ProjectTypes.h"
#include "SourceTypes.h"
#include "TextGenerator.h"

#include <QJsonObject>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFunctions>

#include <cstring>
#include <memory>

using namespace mmp;

namespace {

/// A small image, quick to draw, and the size of letters that fits it.
const int WIDTH = 256;
const int HEIGHT = 64;
const int LETTERS = 32;

/// The families of the fonts shipped with MapMap for the Text generator.
const QStringList SHIPPED_FAMILIES = {
  "Atkinson Hyperlegible", "Barlow Condensed", "Droid Sans", "Fraunces", "Hack", "Inter",
  "Overpass", "Space Grotesk"
};

/// The size of outlined letters, and the widest outline tried, in percent of that size.
const int OUTLINED_SIZE = 320;
const int MAX_OUTLINE_PERCENT = 20;

/// A font that no computer has.
const char* const MISSING_FONT = "No Such Font For MapMap";

/// Most difference allowed between two colours, per component, after rounding.
const int TOLERANCE = 2;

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

/// Writes a setting, and checks that it was accepted.
void set(TextGenerator& text, const char* id, const QVariant& value)
{
  QVERIFY2(text.settings()->find(id)->setValue(value), id);
}

/// A text of WIDTH × HEIGHT, its letters of LETTERS pixels.
void makeSmall(TextGenerator& text)
{
  text.setSizeLinked(false);
  text.setImageSize(WIDTH, HEIGHT);
  set(text, "size", LETTERS);
}

/// Counts the pixels of an image close to a colour, opacity included.
int countPixels(const QImage& image, const QColor& color)
{
  int count = 0;
  for (int y = 0; y < image.height(); y++)
    for (int x = 0; x < image.width(); x++)
    {
      const QColor pixel = image.pixelColor(x, y);
      if (qAbs(pixel.red() - color.red()) <= TOLERANCE && qAbs(pixel.green() - color.green()) <= TOLERANCE &&
          qAbs(pixel.blue() - color.blue()) <= TOLERANCE && qAbs(pixel.alpha() - color.alpha()) <= TOLERANCE)
        count++;
    }
  return count;
}

/// Counts the pixels neither transparent nor opaque: the smoothed edges.
int countHalfTransparentPixels(const QImage& image)
{
  int count = 0;
  for (int y = 0; y < image.height(); y++)
    for (int x = 0; x < image.width(); x++)
    {
      const int alpha = image.pixelColor(x, y).alpha();
      if (alpha > 0 && alpha < 255)
        count++;
    }
  return count;
}

/// Returns the image that the graphics card shows for a text, the top row first, after
/// drawing it if it is due.
QImage shownImage(TextGenerator& text)
{
  text.update();
  text.bind();
  QImage bottomUp(text.getWidth(), text.getHeight(), QImage::Format_RGBA8888);
  glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, bottomUp.bits());
  text.release();
  QImage topDown(bottomUp.size(), bottomUp.format());
  for (int y = 0; y < bottomUp.height(); y++)
    memcpy(topDown.scanLine(y), bottomUp.constScanLine(bottomUp.height() - 1 - y), size_t(bottomUp.bytesPerLine()));
  return topDown;
}

/// Returns the rectangle that holds every pixel of an image that is not transparent.
QRect inkOf(const QImage& image)
{
  QRect ink;
  for (int y = 0; y < image.height(); y++)
    for (int x = 0; x < image.width(); x++)
      if (image.pixelColor(x, y).alpha() > 0)
        ink |= QRect(x, y, 1, 1);
  return ink;
}

/// Counts the pixels of two images of the same size that differ by more than TOLERANCE.
int countDifferentPixels(const QImage& a, const QImage& b)
{
  int count = 0;
  for (int y = 0; y < a.height(); y++)
    for (int x = 0; x < a.width(); x++)
    {
      const QColor first = a.pixelColor(x, y);
      const QColor second = b.pixelColor(x, y);
      // The colour of a transparent pixel does not show.
      const bool sameColor = (first.alpha() == 0 && second.alpha() == 0) ||
                             (qAbs(first.red() - second.red()) <= TOLERANCE &&
                              qAbs(first.green() - second.green()) <= TOLERANCE &&
                              qAbs(first.blue() - second.blue()) <= TOLERANCE);
      if (!sameColor || qAbs(first.alpha() - second.alpha()) > TOLERANCE)
        count++;
    }
  return count;
}

/// Lets time go by, then counts a new frame.
void waitForNextFrame(int milliseconds)
{
  QTest::qWait(milliseconds);
  FrameCounter::advance();
}

/// A rectangle as the letters of a unit.
TextUnit unitOf(const QRectF& rect)
{
  TextUnit unit;
  unit.path.addRect(rect);
  return unit;
}

/// Returns the paths of the settings of a generator, in declaration order.
QStringList settingIds(const TextGenerator& text)
{
  QStringList ids;
  for (SettingNode* node : text.settings()->children())
    ids << node->id();
  return ids;
}

} // namespace

void TestTextGenerator::declaresItsSettings()
{
  TextGenerator text;
  QCOMPARE(settingIds(text), QStringList({
    "id", "name", "locked", "opacity", "x", "y", "width", "resolution_linked", "height", "resolution_preset",
    "text", "font", "bold", "italic", "fit", "size", "color", "background",
    "style", "outline_width", "outline_color", "smooth",
    "h_align", "v_align", "wrap", "text_direction",
    "scroll", "speed", "reverse", "position", "offset",
    "animation", "animation_unit", "animation_easing", "animation_fade", "animation_from",
    "animation_rotation", "animation_scale", "animation_duration", "animation_stagger", "animation_hold",
    "animation_exit", "animation_repeat", "playing", "rewind" }));
  for (SettingNode* node : text.settings()->children())
    if (node->kind() == SettingNode::SettingKind)
      QVERIFY2(!static_cast<Setting*>(node)->info().description().isEmpty(), qPrintable(node->id()));

  // The text alone above the groups; the font, the colours and the drawing of the letters in Style.
  QVERIFY(text.settings()->find("text")->info().displayGroup().isEmpty());
  for (const char* id : { "font", "bold", "italic", "fit", "size", "color", "background", "style", "outline_width",
                          "outline_color", "smooth" })
    QCOMPARE(text.settings()->find(id)->info().displayGroup(), QString("style"));

  // A text of 1024 × 1024, "Text" in white, in the default font, centred, on a transparent background.
  QCOMPARE(text.getRect(), QRectF(0, 0, 1024, 1024));
  QCOMPARE(text.text(), QString("Text"));
  QCOMPARE(text.settings()->find("font")->value().toString(), TextGenerator::DEFAULT_FONT);
  QCOMPARE(text.settings()->find("size")->value().toInt(), int(TextGenerator::DEFAULT_SIZE_PIXELS));
  QCOMPARE(text.settings()->find("background")->value().value<QColor>().alpha(), 0);
  // An outline seen on a black output as on white letters.
  QCOMPARE(text.settings()->find("outline_color")->value().value<QColor>(), QColor(Qt::red));
  QVERIFY(text.settings()->find("text")->info().isMultiline());
  QVERIFY(text.settings()->find("color")->info().isAlphaEditable());
  QVERIFY(!text.isAnimated());

  // Size counts while Fit is off; the outline while it is drawn.
  QVERIFY(text.settings()->find("size")->isActive());
  set(text, "fit", true);
  QVERIFY(!text.settings()->find("size")->isActive());
  QVERIFY(!text.settings()->find("outline_width")->isActive());
  set(text, "style", "both");
  QVERIFY(text.settings()->find("outline_width")->isActive());
}

void TestTextGenerator::isOfferedAmongTheGenerators()
{
  const SourceTypeInfo* type = SourceTypeRegistry::instance().find(ProjectTypes::TEXT_GENERATOR);
  QVERIFY(type);
  QCOMPARE(type->kind, SourceTypeInfo::Generator);
  std::unique_ptr<Source> made(SourceTypeRegistry::instance().create(ProjectTypes::TEXT_GENERATOR, NULL_UID));
  QVERIFY(qobject_cast<TextGenerator*>(made.get()));
  QCOMPARE(made->typeName(), QString("mapmap:text"));
}

void TestTextGenerator::shipsItsFonts()
{
  QCOMPARE(TextGenerator::shippedFamilies(), SHIPPED_FAMILIES);

  // The menu gives the shipped fonts first, in a group of their own: a line parts them from
  // the fonts of the computer.
  TextGenerator text;
  const SettingInfo& font = text.settings()->find("font")->info();
  const QList<SettingOption> options = font.options();
  QVERIFY(options.size() >= SHIPPED_FAMILIES.size());
  for (int i = 0; i < SHIPPED_FAMILIES.size(); i++) {
    QCOMPARE(options.at(i).id, SHIPPED_FAMILIES.at(i));
    QCOMPARE(options.at(i).group, options.first().group);
  }
  for (int i = SHIPPED_FAMILIES.size(); i < options.size(); i++)
    QVERIFY(options.at(i).group != options.first().group);

  // Its menu is one of fonts, which shows each font on the text as the user goes through it.
  QVERIFY(font.hasFontFamilies());
  QVERIFY(font.previewsWhileBrowsing());
}

void TestTextGenerator::savesItsSettings()
{
  TextGenerator text;
  text.setSizeLinked(false);
  text.setImageSize(2048, 512);
  set(text, "text", "Bienvenue\nà Sutton");
  set(text, "font", "Fraunces");
  set(text, "bold", true);
  set(text, "size", 96);
  set(text, "color", QColor(255, 200, 0, 200));
  set(text, "background", QColor(0, 0, 40, 128));
  set(text, "h_align", "left");
  set(text, "v_align", "bottom");
  set(text, "wrap", "anywhere");
  set(text, "text_direction", "right_to_left");
  set(text, "style", "both");
  set(text, "outline_width", 0.05);
  set(text, "smooth", false);

  QJsonObject obj;
  text.write(obj);
  QCOMPARE(obj.value("type").toString(), QString("mapmap:text"));
  QCOMPARE(obj.value("text").toString(), QString("Bienvenue\nà Sutton"));
  QCOMPARE(obj.value("width").toInt(), 2048);
  QCOMPARE(obj.value("height").toInt(), 512);

  TextGenerator read;
  read.read(obj);
  QJsonObject again;
  read.write(again);
  again.insert("id", obj.value("id"));
  QCOMPARE(again, obj);
  QCOMPARE(read.getRect(), QRectF(0, 0, 2048, 512));
}

void TestTextGenerator::missingFontIsDrawnWithTheDefaultOne()
{
  TextGenerator text;
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression(MISSING_FONT));
  text.read(QJsonObject { { "type", "mapmap:text" }, { "font", MISSING_FONT } });
  QCOMPARE(text.drawnFamily(), TextGenerator::DEFAULT_FONT);

  // The project keeps the font asked for, so that it comes back once installed.
  QJsonObject written;
  text.write(written);
  QCOMPARE(written.value("font").toString(), QString(MISSING_FONT));

  // Said once, not at each drawing.
  makeSmall(text);
  text.drawnImage();
  text.drawnImage();
}

void TestTextGenerator::wrapsAsItsSettingSays()
{
  TextGenerator text;
  makeSmall(text);
  set(text, "font", "Hack");
  set(text, "text", "one two three four five six seven");

  // Between two words, at the edge of the image.
  const QStringList words = text.laidOutLines();
  QVERIFY2(words.size() > 1, qPrintable(words.join(" | ")));
  QCOMPARE(words.join(" "), QString("one two three four five six seven"));

  // Not at all: one line.
  set(text, "wrap", "none");
  QCOMPARE(text.laidOutLines(), QStringList({ "one two three four five six seven" }));

  // A line break of the text is always one.
  set(text, "text", "one\ntwo");
  QCOMPARE(text.laidOutLines(), QStringList({ "one", "two" }));

  // Anywhere: a word may be cut.
  set(text, "wrap", "anywhere");
  set(text, "text", "abcdefghijklmnopqrstuvwxyz");
  const QStringList cut = text.laidOutLines();
  QVERIFY2(cut.size() > 1, qPrintable(cut.join(" | ")));
  QCOMPARE(cut.join(""), QString("abcdefghijklmnopqrstuvwxyz"));
}

void TestTextGenerator::fitMakesTheLettersAsLargeAsTheImage()
{
  TextGenerator text;
  set(text, "fit", true);

  // A word on a square grows larger than the default size; on a band, it stays smaller.
  const int square = text.drawnSize();
  QVERIFY2(square > TextGenerator::DEFAULT_SIZE_PIXELS, qPrintable(QString::number(square)));
  text.setSizeLinked(false);
  text.setImageSize(1024, 128);
  const int band = text.drawnSize();
  QVERIFY2(band < square && band > 1, qPrintable(QString::number(band)));

  // Fit does not change the setting Size, which comes back when Fit is off.
  QCOMPARE(text.settings()->find("size")->value().toInt(), int(TextGenerator::DEFAULT_SIZE_PIXELS));
  set(text, "fit", false);
  QCOMPARE(text.drawnSize(), int(TextGenerator::DEFAULT_SIZE_PIXELS));
}

void TestTextGenerator::sizeIsCountedInPixelsOfTheImage()
{
  // The same letters on a larger image take the same number of pixels.
  TextGenerator small;
  makeSmall(small);
  set(small, "text", "H");
  TextGenerator large;
  large.setSizeLinked(false);
  large.setImageSize(2 * WIDTH, 2 * HEIGHT);
  set(large, "size", LETTERS);
  set(large, "text", "H");
  const int smallPixels = countPixels(small.drawnImage(), Qt::white);
  const int largePixels = countPixels(large.drawnImage(), Qt::white);
  QVERIFY(smallPixels > 0);
  QVERIFY2(qAbs(smallPixels - largePixels) <= smallPixels / 10,
           qPrintable(QString("%1 and %2").arg(smallPixels).arg(largePixels)));
}

void TestTextGenerator::drawsOnATransparentBackground()
{
  TextGenerator text;
  makeSmall(text);
  const QImage image = text.drawnImage();
  QCOMPARE(image.size(), QSize(WIDTH, HEIGHT));

  // Around the letters, transparent; the transparent pixels have the colour of the letters,
  // so that no dark seam shows when the image is smoothed.
  const QColor corner = image.pixelColor(0, 0);
  QCOMPARE(corner.alpha(), 0);
  QCOMPARE(corner.rgb(), QColor(Qt::white).rgb());
  QVERIFY(countPixels(image, Qt::white) > 0);

  // A background of its own shows through.
  set(text, "background", QColor(0, 0, 255, 128));
  QCOMPARE(text.drawnImage().pixelColor(0, 0), QColor(0, 0, 255, 128));
}

void TestTextGenerator::outlineGoesAroundTheLetters()
{
  TextGenerator text;
  makeSmall(text);
  set(text, "text", "O");
  set(text, "outline_color", QColor(255, 0, 0));
  set(text, "outline_width", 0.1);

  const int filled = countPixels(text.drawnImage(), Qt::white);
  set(text, "style", "outline");
  const QImage outline = text.drawnImage();
  QCOMPARE(countPixels(outline, Qt::white), 0);
  QVERIFY(countPixels(outline, Qt::red) > 0);

  // Both: the outline is under the letters, which keep their weight.
  set(text, "style", "both");
  const QImage both = text.drawnImage();
  QVERIFY(countPixels(both, Qt::red) > 0);
  QVERIFY2(qAbs(countPixels(both, Qt::white) - filled) <= filled / 10,
           qPrintable(QString("%1 and %2").arg(countPixels(both, Qt::white)).arg(filled)));
}

void TestTextGenerator::widerOutlineNeverUncoversTheLetters()
{
  // The holes of a and p, filled by the outline as it widens, stay filled when it widens more:
  // every pixel covered stays covered.
  TextGenerator text;
  set(text, "size", OUTLINED_SIZE);
  set(text, "font", "Barlow Condensed");
  set(text, "bold", true);
  set(text, "text", "MapMap");
  for (const char* style : { "both", "outline" })
  {
    set(text, "style", style);
    QImage before;
    for (int percent = 1; percent <= MAX_OUTLINE_PERCENT; percent++)
    {
      set(text, "outline_width", percent / 100.0);
      const QImage now = text.drawnImage();
      for (int y = 0; !before.isNull() && y < now.height(); y++)
        for (int x = 0; x < now.width(); x++)
          if (before.pixelColor(x, y).alpha() == 255 && now.pixelColor(x, y).alpha() != 255)
            QFAIL(qPrintable(QString("%1 at %2 %: pixel (%3, %4) uncovered").arg(style).arg(percent).arg(x).arg(y)));
      before = now;
    }
  }
}

void TestTextGenerator::sharpEdgesWithoutSmoothing()
{
  TextGenerator text;
  makeSmall(text);
  QVERIFY(countHalfTransparentPixels(text.drawnImage()) > 0);
  set(text, "smooth", false);
  QCOMPARE(countHalfTransparentPixels(text.drawnImage()), 0);
}

void TestTextGenerator::graphicsCardShowsTheSameImage()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  TextGenerator text;
  makeSmall(text);
  set(text, "background", QColor(0, 0, 255, 128));
  text.update();
  text.bind();
  QImage bottomUp(WIDTH, HEIGHT, QImage::Format_RGBA8888);
  glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, bottomUp.bits());
  text.release();
  const QImage expected = text.drawnImage();
  for (int y = 0; y < HEIGHT; y++)
    for (int x = 0; x < WIDTH; x++)
    {
      const QColor shown = bottomUp.pixelColor(x, HEIGHT - 1 - y);
      const QColor drawn = expected.pixelColor(x, y);
      QVERIFY2(qAbs(shown.alpha() - drawn.alpha()) <= TOLERANCE && qAbs(shown.blue() - drawn.blue()) <= TOLERANCE,
               qPrintable(QString("pixel (%1, %2)").arg(x).arg(y)));
    }
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
}

void TestTextGenerator::stillTextDrawsOnlyWhenChanged()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  TextGenerator text;
  makeSmall(text);
  text.update();
  QCOMPARE(text.renderCount(), 1);

  // Frames go by: nothing to draw again.
  FrameCounter::advance();
  text.update();
  FrameCounter::advance();
  text.update();
  QCOMPARE(text.renderCount(), 1);

  set(text, "text", "Other");
  FrameCounter::advance();
  text.update();
  QCOMPARE(text.renderCount(), 2);
}

void TestTextGenerator::cutsTheTextIntoLettersWordsAndLines()
{
  TextGenerator text;
  set(text, "text", "Ab cd\nef");
  set(text, "wrap", "none");

  // Spaces are no part: they arrive with nothing.
  set(text, "animation_unit", "letter");
  QCOMPARE(text.laidOutUnits(), QStringList({ "A", "b", "c", "d", "e", "f" }));
  set(text, "animation_unit", "word");
  QCOMPARE(text.laidOutUnits(), QStringList({ "Ab", "cd", "ef" }));
  set(text, "animation_unit", "line");
  QCOMPARE(text.laidOutUnits(), QStringList({ "Ab cd", "ef" }));
  set(text, "animation_unit", "all");
  QCOMPARE(text.laidOutUnits(), QStringList({ "Ab cd\nef" }));

  // A letter and its accent written apart are one letter.
  set(text, "animation_unit", "letter");
  set(text, "text", QString::fromUtf8("e\xCC\x81t\xC3\xA9"));
  QCOMPARE(text.laidOutUnits(), QStringList({ QString::fromUtf8("e\xCC\x81"), "t", QString::fromUtf8("\xC3\xA9") }));

  // The lines are those of the wrapping.
  makeSmall(text);
  set(text, "wrap", "word");
  set(text, "text", "One two three four five six");
  set(text, "animation_unit", "line");
  QCOMPARE(text.laidOutUnits(), text.laidOutLines());
  QVERIFY(text.laidOutUnits().size() > 1);
}

void TestTextGenerator::cellsHoldEachUnitOnce()
{
  const QRectF first(10, 10, 100, 40);
  const QRectF second(120, 10, 30, 40);
  TextCells::Look look;
  look.color = QColor(Qt::white);
  TextCells cells;
  cells.build({ unitOf(first), unitOf(second) }, look, Generator::MAX_SIZE);

  // One tile for each unit, with a pixel around for the smoothed edge, at their own size.
  QCOMPARE(cells.unitCount(), 2);
  QCOMPARE(cells.tiles().size(), 2);
  QCOMPARE(cells.scale(), 1.0);
  QCOMPARE(cells.tiles().at(0).place, first.adjusted(-1, -1, 1, 1));
  QCOMPARE(cells.tiles().at(1).place, second.adjusted(-1, -1, 1, 1));
  QCOMPARE(cells.tiles().at(0).sheet.size(), cells.tiles().at(0).place.size());
  QCOMPARE(cells.bounds(), first.united(second).adjusted(-1, -1, 1, 1));
  QCOMPARE(cells.centreOf(1), second.center());

  // The tiles do not overlap in the sheet, and each holds its unit.
  QVERIFY(!cells.tiles().at(0).sheet.intersects(cells.tiles().at(1).sheet));
  for (const TextCells::Tile& tile : cells.tiles())
  {
    QCOMPARE(cells.sheet().pixelColor(tile.sheet.center().toPoint()), QColor(Qt::white));
    // Around the letters, a transparent pixel of their colour.
    const QColor corner = cells.sheet().pixelColor(tile.sheet.topLeft().toPoint());
    QCOMPARE(corner.alpha(), 0);
    QCOMPARE(corner.red(), 255);
  }

  // With an outline, the outlines come first, then the letters.
  look.outline = 8;
  look.outlineColor = QColor(Qt::red);
  cells.build({ unitOf(first), unitOf(second) }, look, Generator::MAX_SIZE);
  QCOMPARE(cells.tiles().size(), 4);
  QCOMPARE(cells.tiles().at(0).unit, 0);
  QCOMPARE(cells.tiles().at(1).unit, 1);
  QCOMPARE(cells.tiles().at(2).unit, 0);
  QVERIFY(cells.tiles().at(0).place.contains(cells.tiles().at(2).place));
  // The outline follows the edges of the letters: here, the middle of the left one.
  const QRectF outlined = cells.tiles().at(0).sheet;
  const QPoint onTheEdge(int(outlined.left() + first.left() - cells.tiles().at(0).place.left()), int(outlined.center().y()));
  QCOMPARE(cells.sheet().pixelColor(onTheEdge), QColor(Qt::red));
  QCOMPARE(cells.sheet().pixelColor(outlined.center().toPoint()).alpha(), 0);
  QCOMPARE(cells.sheet().pixelColor(cells.tiles().at(2).sheet.center().toPoint()), QColor(Qt::white));

  // The outline alone: no cell for the letters.
  look.fill = false;
  cells.build({ unitOf(first), unitOf(second) }, look, Generator::MAX_SIZE);
  QCOMPARE(cells.tiles().size(), 2);
}

void TestTextGenerator::cellsTooLargeAreCutOrMadeSmaller()
{
  const int maxSide = 128;
  TextCells::Look look;
  look.color = QColor(Qt::white);
  TextCells cells;

  // A unit wider than the sheet is cut into tiles that stand side by side.
  const QRectF wide(0, 0, 300, 20);
  cells.build({ unitOf(wide) }, look, maxSide);
  QCOMPARE(cells.scale(), 1.0);
  QCOMPARE(cells.tiles().size(), 3);
  QVERIFY(cells.sheet().width() <= maxSide && cells.sheet().height() <= maxSide);
  QRectF covered;
  for (int i = 0; i < cells.tiles().size(); i++)
  {
    const TextCells::Tile& tile = cells.tiles().at(i);
    QCOMPARE(tile.unit, 0);
    if (i > 0)
      QCOMPARE(tile.place.left(), cells.tiles().at(i - 1).place.right());
    covered |= tile.place;
  }
  QCOMPARE(covered, wide.adjusted(-1, -1, 1, 1));

  // Units that the sheet cannot hold at their size are kept smaller, and still whole.
  const QRectF huge(0, 0, 2000, 2000);
  cells.build({ unitOf(huge) }, look, maxSide);
  QVERIFY(cells.scale() < 1.0);
  QVERIFY(!cells.tiles().isEmpty());
  QVERIFY(cells.sheet().width() <= maxSide && cells.sheet().height() <= maxSide);
  covered = QRectF();
  for (const TextCells::Tile& tile : cells.tiles())
    covered |= tile.place;
  QCOMPARE(covered, huge.adjusted(-1, -1, 1, 1));

  // No unit, no sheet.
  cells.build({}, look, maxSide);
  QVERIFY(cells.tiles().isEmpty());
  QVERIFY(cells.sheet().isNull());
}

void TestTextGenerator::movingTextAtRestShowsTheSameImage_data()
{
  QTest::addColumn<QString>("unit");
  QTest::addColumn<QString>("style");
  QTest::addColumn<QColor>("background");

  const QColor transparent(0, 0, 0, 0);
  QTest::newRow("letters") << "letter" << "fill" << transparent;
  QTest::newRow("words") << "word" << "fill" << transparent;
  QTest::newRow("lines") << "line" << "fill" << transparent;
  QTest::newRow("whole text") << "all" << "fill" << transparent;
  QTest::newRow("on a colour") << "letter" << "fill" << QColor(0, 0, 255);
  QTest::newRow("outlined") << "all" << "both" << transparent;
  QTest::newRow("outline alone") << "all" << "outline" << transparent;
}

void TestTextGenerator::movingTextAtRestShowsTheSameImage()
{
  QFETCH(QString, unit);
  QFETCH(QString, style);
  QFETCH(QColor, background);

  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  TextGenerator text;
  makeSmall(text);
  set(text, "text", "Two lines\nof text");
  set(text, "size", LETTERS / 2);
  set(text, "style", style);
  set(text, "outline_width", 0.1);
  set(text, "background", background);

  // An animation that takes no time: the text is drawn from its cells, each at its place.
  set(text, "animation", "fade");
  set(text, "animation_unit", unit);
  set(text, "animation_duration", 0.0);
  set(text, "animation_stagger", 0.0);
  QVERIFY(text.moves());
  QCOMPARE(countDifferentPixels(shownImage(text), text.drawnImage()), 0);

  // So is a text that scrolls, at the place of its course where it is laid out.
  set(text, "animation", "none");
  set(text, "scroll", "horizontal");
  set(text, "speed", 0.0);
  QVERIFY(text.moves());
  text.update();
  set(text, "position", text.restPosition());
  QCOMPARE(countDifferentPixels(shownImage(text), text.drawnImage()), 0);
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
}

void TestTextGenerator::scrollingMovesTheWholeText()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  TextGenerator text;
  makeSmall(text);
  set(text, "scroll", "horizontal");
  set(text, "speed", 0.0);
  const QRect atRest = inkOf(text.drawnImage());
  QVERIFY(!atRest.isEmpty());

  // At the start of its course, the text is just outside the image, on the right: a text read
  // from the left goes to the left, as a ticker.
  QVERIFY(inkOf(shownImage(text)).isEmpty());
  QVERIFY(text.scrollShift().x() >= WIDTH - atRest.left() - 2);
  QCOMPARE(text.scrollShift().y(), 0.0);

  // A centred text is where it is laid out at half its course.
  QVERIFY(qAbs(text.restPosition() - 0.5) < 0.01);
  set(text, "position", text.restPosition());
  QVERIFY(qAbs(text.scrollShift().x()) < 1e-6);
  QCOMPARE(inkOf(shownImage(text)), atRest);

  // The course: the width of the image and that of the text.
  const double course = WIDTH + atRest.width();
  set(text, "position", text.restPosition() + 20.0 / course);
  QVERIFY(qAbs(text.scrollShift().x() + 20.0) < 1.0);
  QVERIFY(qAbs(inkOf(shownImage(text)).left() - (atRest.left() - 20)) <= 1);
  QCOMPARE(inkOf(shownImage(text)).top(), atRest.top());

  // The offset is added to the position.
  set(text, "offset", 10.0 / course);
  QVERIFY(qAbs(inkOf(shownImage(text)).left() - (atRest.left() - 30)) <= 1);
  set(text, "offset", 0.0);

  // It enters by the right, its start first...
  set(text, "position", 30.0 / course);
  QVERIFY(inkOf(shownImage(text)).right() >= WIDTH - 2);
  QVERIFY(inkOf(shownImage(text)).left() > WIDTH - 40);
  // ... and leaves by the left: near the end of its course, only its end is still there.
  set(text, "position", 1.0 - 5.0 / course);
  QCOMPARE(inkOf(shownImage(text)).left(), 0);
  QVERIFY(inkOf(shownImage(text)).right() <= 8);
  set(text, "position", 1.0);
  QVERIFY(inkOf(shownImage(text)).isEmpty());

  // Vertically, it goes up, as credits: it enters by the bottom.
  set(text, "scroll", "vertical");
  set(text, "position", 0.0);
  QVERIFY(inkOf(shownImage(text)).isEmpty());
  set(text, "position", text.restPosition());
  QCOMPARE(inkOf(shownImage(text)), atRest);
  set(text, "position", text.restPosition() + 5.0 / (HEIGHT + atRest.height()));
  QVERIFY(qAbs(inkOf(shownImage(text)).top() - (atRest.top() - 5)) <= 1);
  QCOMPARE(inkOf(shownImage(text)).left(), atRest.left());

  // A text read from the right enters by the left and goes to the right.
  set(text, "scroll", "horizontal");
  set(text, "text_direction", "right_to_left");
  set(text, "position", 30.0 / course);
  const QRect entering = inkOf(shownImage(text));
  QCOMPARE(entering.left(), 0);
  QVERIFY(entering.right() < 40);
  set(text, "position", text.restPosition() + 20.0 / course);
  QVERIFY(qAbs(text.scrollShift().x() - 20.0) < 1.0);
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
}

void TestTextGenerator::scrollingAdvancesWithTime()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  TextGenerator text;
  makeSmall(text);
  text.play();

  // A still text is not animated, whatever its speed.
  QVERIFY(!text.isAnimated());
  set(text, "scroll", "horizontal");
  // One course a second.
  set(text, "speed", 60.0);
  QVERIFY(text.isAnimated());
  QVERIFY(text.needsRedraw());
  text.update();
  const int drawn = text.renderCount();
  const double before = text.position();

  waitForNextFrame(100);
  text.update();
  QCOMPARE(text.renderCount(), drawn + 1);
  // A slow computer may take longer than asked, but not a whole course.
  const double covered = text.position() - before;
  QVERIFY2(covered > 0.05 && covered < 0.95, qPrintable(QString::number(covered)));

  // Reversed, it goes back.
  set(text, "reverse", true);
  const double turned = text.position();
  waitForNextFrame(50);
  text.update();
  QVERIFY(text.position() < turned);

  // At speed 0, it stops where it is, says where, and costs nothing.
  QSignalSpy changes(&text, &Element::settingChanged);
  set(text, "speed", 0.0);
  QVERIFY(!text.isAnimated());
  bool positionNotified = false;
  for (const QList<QVariant>& change : changes)
    positionNotified |= (change.at(1).toString() == "position");
  QVERIFY(positionNotified);
  const double stopped = text.position();
  QCOMPARE(text.settings()->find("position")->value().toDouble(), stopped);
  text.update();
  const int afterStop = text.renderCount();
  waitForNextFrame(30);
  text.update();
  QCOMPARE(text.renderCount(), afterStop);
  QCOMPARE(text.position(), stopped);

  // Paused, it does not move either.
  set(text, "speed", 60.0);
  set(text, "playing", false);
  QVERIFY(!text.isPlaying());
  const double paused = text.position();
  waitForNextFrame(30);
  text.update();
  QCOMPARE(text.position(), paused);
}

void TestTextGenerator::animationBringsTheTextThenRests()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  TextGenerator text;
  makeSmall(text);
  text.play();
  set(text, "animation", "fade");
  set(text, "animation_unit", "letter");
  set(text, "animation_duration", 0.25);
  set(text, "animation_stagger", 0.5);
  QVERIFY(text.isAnimated());

  // At the start, nothing has arrived yet.
  const QImage start = shownImage(text);
  const QImage whole = text.drawnImage();
  QVERIFY(countPixels(start, QColor(255, 255, 255, 255)) < countPixels(whole, QColor(255, 255, 255, 255)) / 2);

  // "Text": four letters, the last one arrived after 0.25 second.
  waitForNextFrame(400);
  QCOMPARE(countDifferentPixels(shownImage(text), whole), 0);
  QVERIFY(!text.isAnimated());
  QVERIFY(!text.needsRedraw());

  // Arrived, the text is not drawn any more.
  const int drawn = text.renderCount();
  waitForNextFrame(30);
  text.update();
  waitForNextFrame(30);
  text.update();
  QCOMPARE(text.renderCount(), drawn);

  // With a departure and no loop, it leaves and the image stays empty.
  set(text, "animation_hold", 0.05);
  set(text, "animation_exit", true);
  QVERIFY(text.isAnimated());
  waitForNextFrame(800);
  QVERIFY(inkOf(shownImage(text)).isEmpty());
  QVERIFY(!text.isAnimated());

  // In a loop, it never rests.
  set(text, "animation_repeat", "loop");
  waitForNextFrame(800);
  text.update();
  QVERIFY(text.isAnimated());
  QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
}

void TestTextGenerator::changingTheTextPlaysTheAnimationAgain()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  TextGenerator text;
  makeSmall(text);
  text.play();
  set(text, "animation", "appear");
  set(text, "animation_unit", "all");
  set(text, "animation_duration", 0.0);
  waitForNextFrame(30);
  text.update();
  QVERIFY(!text.isAnimated());
  QVERIFY(text.animationTime() > 0.0);

  set(text, "text", "Other");
  QVERIFY(text.isAnimated());
  QVERIFY(text.animationTime() < 0.02);

  // A colour does not: the text is drawn again, where it is.
  waitForNextFrame(30);
  text.update();
  QVERIFY(!text.isAnimated());
  set(text, "color", QColor(Qt::yellow));
  QVERIFY(!text.isAnimated());
}

void TestTextGenerator::restartTakesTheMovementBackToItsStart()
{
  OffscreenContext gl;
  if (!gl.ok)
    QSKIP("No desktop OpenGL context available");

  TextGenerator text;
  makeSmall(text);
  text.play();
  set(text, "scroll", "vertical");
  set(text, "speed", 60.0);
  set(text, "animation", "appear");
  set(text, "animation_unit", "all");
  set(text, "animation_duration", 0.0);
  text.update();
  waitForNextFrame(50);
  text.update();
  QVERIFY(text.position() > 0.0);
  QVERIFY(text.animationTime() > 0.02);

  // The button reads false and acts when it is pressed.
  Setting* restart = text.settings()->find("rewind");
  QVERIFY(restart->info().isMomentary());
  QCOMPARE(restart->value().toBool(), false);
  QVERIFY(restart->setValue(true));
  QVERIFY(text.position() < 0.02);
  QVERIFY(text.animationTime() < 0.02);
  QVERIFY(text.isAnimated());

  // So does the rewinding of every source, from the toolbar or by OSC.
  waitForNextFrame(50);
  text.update();
  QVERIFY(text.position() > 0.02);
  text.rewind();
  QVERIFY(text.position() < 0.02);
}

void TestTextGenerator::presetsSetTheAnimationAndFollowIt()
{
  TextGenerator text;
  QCOMPARE(text.animationPreset(), QString("none"));

  // A preset sets how the parts start and how they arrive.
  set(text, "animation", "slide");
  QCOMPARE(text.settings()->find("animation_from")->value().toString(), QString("below"));
  QCOMPARE(text.settings()->find("animation_easing")->value().toString(), QString("smooth"));
  set(text, "animation", "zoom");
  QCOMPARE(text.settings()->find("animation_from")->value().toString(), QString("none"));
  QCOMPARE(text.settings()->find("animation_scale")->value().toDouble(), 0.0);
  QCOMPARE(text.settings()->find("animation_fade")->value().toBool(), false);
  QCOMPARE(text.animationPreset(), QString("zoom"));

  // Changing one of them makes it one's own; Custom brings it back after a preset.
  set(text, "animation_rotation", 45.0);
  QCOMPARE(text.settings()->find("animation")->value().toString(), QString("custom"));
  set(text, "animation", "fade");
  QCOMPARE(text.settings()->find("animation_rotation")->value().toDouble(), 0.0);
  set(text, "animation", "custom");
  QCOMPARE(text.settings()->find("animation_rotation")->value().toDouble(), 45.0);
  QCOMPARE(text.settings()->find("animation_scale")->value().toDouble(), 0.0);

  // The preset shown follows the settings, however they were changed.
  set(text, "animation_rotation", 180.0);
  set(text, "animation_scale", 1.0);
  set(text, "animation_fade", true);
  QCOMPARE(text.settings()->find("animation")->value().toString(), QString("spin"));

  // Instant parts do not move: they appear, whatever their pose.
  set(text, "animation_easing", "instant");
  QCOMPARE(text.settings()->find("animation")->value().toString(), QString("appear"));
  set(text, "animation_easing", "smooth");

  // Without animation, the settings may change: the text stays still.
  set(text, "animation", "none");
  set(text, "animation_easing", "linear");
  QCOMPARE(text.settings()->find("animation")->value().toString(), QString("none"));
  QVERIFY(!text.moves());

  // A file read gives its settings; those it lacks come from its preset.
  TextGenerator slide;
  slide.read(QJsonObject { { "type", "mapmap:text" }, { "animation", "slide" } });
  QCOMPARE(slide.settings()->find("animation_from")->value().toString(), QString("below"));
  QCOMPARE(slide.animationPreset(), QString("slide"));
  TextGenerator own;
  own.read(QJsonObject { { "type", "mapmap:text" }, { "animation", "fade" }, { "animation_scale", 0.5 } });
  QCOMPARE(own.settings()->find("animation_scale")->value().toDouble(), 0.5);
  QCOMPARE(own.settings()->find("animation")->value().toString(), QString("custom"));
}

void TestTextGenerator::savesItsMovement()
{
  TextGenerator text;
  set(text, "scroll", "vertical");
  set(text, "speed", 12.0);
  set(text, "reverse", true);
  set(text, "offset", 0.25);
  set(text, "animation", "bounce");
  set(text, "animation_unit", "word");
  set(text, "animation_duration", 0.8);
  set(text, "animation_stagger", 0.25);
  set(text, "animation_from", "left");
  set(text, "animation_rotation", -20.0);
  set(text, "animation_hold", 3.0);
  set(text, "animation_exit", true);
  set(text, "animation_repeat", "loop");
  set(text, "position", 0.5);
  set(text, "playing", false);

  QJsonObject obj;
  text.write(obj);
  QCOMPARE(obj.value("scroll").toString(), QString("vertical"));
  QCOMPARE(obj.value("speed").toDouble(), 12.0);
  // Bounce, come from the left and turned: an animation of one's own.
  QCOMPARE(obj.value("animation").toString(), QString("custom"));
  QCOMPARE(obj.value("animation_scale").toDouble(), 0.0);
  QCOMPARE(obj.value("animation_easing").toString(), QString("overshoot"));
  QCOMPARE(obj.value("animation_unit").toString(), QString("word"));
  // Where the text is in its course, and whether it plays, are not kept: a project opens
  // playing, from the start.
  QVERIFY(!obj.contains("position"));
  QVERIFY(!obj.contains("playing"));
  QVERIFY(!obj.contains("rewind"));

  TextGenerator read;
  read.read(obj);
  QJsonObject again;
  read.write(again);
  again.insert("id", obj.value("id"));
  QCOMPARE(again, obj);
  QCOMPARE(read.position(), 0.0);
  QVERIFY(read.isPlayRequested());

  // A text written before it could move stays still.
  TextGenerator old;
  old.read(QJsonObject { { "type", "mapmap:text" }, { "text", "Still" } });
  QVERIFY(!old.moves());
  QVERIFY(!old.isAnimated());
}
