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

#include <memory>

using namespace mmp;

namespace {

/// A small image, quick to draw, and the size of letters that fits it.
const int WIDTH = 256;
const int HEIGHT = 64;
const int LETTERS = 32;

/// The families of the fonts shipped with MapMap for the Text generator.
const QStringList SHIPPED_FAMILIES = {
  "Atkinson Hyperlegible", "Barlow Condensed", "Droid Sans", "Fraunces 72pt", "Hack", "Inter",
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
    "h_align", "v_align", "wrap", "text_direction", "style", "outline_width", "outline_color", "smooth" }));
  for (SettingNode* node : text.settings()->children())
    if (node->kind() == SettingNode::SettingKind)
      QVERIFY2(!static_cast<Setting*>(node)->info().description().isEmpty(), qPrintable(node->id()));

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
  set(text, "font", "Fraunces 72pt");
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
