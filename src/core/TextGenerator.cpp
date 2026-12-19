/*
 * TextGenerator.cpp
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

#include "TextGenerator.h"

#include <QDebug>
#include <QDir>
#include <QFontDatabase>
#include <QGlyphRun>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QOpenGLShaderProgram>
#include <QPainter>
#include <QPainterPathStroker>
#include <QRawFont>
#include <QTextLayout>

#include "MM.h"
#include "ProjectTypes.h"

namespace mmp {

const QString TextGenerator::DEFAULT_FONT = QStringLiteral("Atkinson Hyperlegible");
const QString TextGenerator::DEFAULT_TEXT = QStringLiteral("Text");

namespace {

/// The folder of the resources that hold the fonts the Text generator offers first, beside
/// the fonts of the interface and of the console.
const char* const SHIPPED_FONTS_FOLDER = ":/text-fonts";
const char* const INTERFACE_FONTS[] = { ":/base-font", ":/console-font" };

/// The ends of the slider of the size of the letters, in pixels; larger sizes can be typed.
const int SIZE_SLIDER_MAX = 512;

/// The default and largest thickness of the outline, as a share of the size of the letters.
const double DEFAULT_OUTLINE_WIDTH = 0.02;
const double OUTLINE_WIDTH_SLIDER_MAX = 0.2;
const double MAX_OUTLINE_WIDTH = 1.0;

/// Factor between a share and the percentage shown.
const double PERCENT = 100.0;

/// The opacity of a colour that hides nothing, and of one that shows nothing.
const int OPAQUE_ALPHA = 255;
const int TRANSPARENT_ALPHA = 0;

/// Ids of the settings, as project files, OSC and MCP name them.
const char* const TEXT_ID = "text";
const char* const FONT_ID = "font";
const char* const BOLD_ID = "bold";
const char* const ITALIC_ID = "italic";
const char* const FIT_ID = "fit";
const char* const SIZE_ID = "size";
const char* const COLOR_ID = "color";
const char* const BACKGROUND_ID = "background";
const char* const H_ALIGN_ID = "h_align";
const char* const V_ALIGN_ID = "v_align";
const char* const WRAP_ID = "wrap";
const char* const DIRECTION_ID = "text_direction";
const char* const STYLE_ID = "style";
const char* const OUTLINE_WIDTH_ID = "outline_width";
const char* const OUTLINE_COLOR_ID = "outline_color";
const char* const SMOOTH_ID = "smooth";

/// Ids of the groups of the panel.
const char* const LAYOUT_GROUP = "layout";
const char* const RENDERING_GROUP = "rendering";

/// Order of the groups in the panel.
enum GroupOrder { LAYOUT_ORDER, RENDERING_ORDER };

/// Id of the row of the outline: its thickness and its colour.
const char* const OUTLINE_ROW = "outline";

/// Ids of the options, as project files, OSC and MCP name them.
const char* const LEFT = "left";
const char* const CENTER = "center";
const char* const RIGHT = "right";
const char* const TOP = "top";
const char* const MIDDLE = "middle";
const char* const BOTTOM = "bottom";
const char* const NO_WRAP = "none";
const char* const WORD_WRAP = "word";
const char* const ANYWHERE_WRAP = "anywhere";
const char* const WORD_OR_ANYWHERE_WRAP = "word_or_anywhere";
const char* const AUTO_DIRECTION = "auto";
const char* const LEFT_TO_RIGHT = "left_to_right";
const char* const RIGHT_TO_LEFT = "right_to_left";
const char* const FILL_STYLE = "fill";
const char* const OUTLINE_STYLE = "outline";
const char* const BOTH_STYLE = "both";

/// Groups of the options of the font: a menu draws a line between them.
const char* const SHIPPED_FONTS_GROUP = "shipped";
const char* const COMPUTER_FONTS_GROUP = "computer";

/// Copies the image of the text, which Qt draws from the top row down.
const char* const FRAGMENT_SHADER =
  "void main() {\n"
  "  gl_FragColor = texture2D(textImage, vec2(isf_FragNormCoord.x, 1.0 - isf_FragNormCoord.y));\n"
  "}\n";

/// Returns the families of the fonts of the computer, without the hidden ones of the system.
QStringList systemFamilies()
{
  QStringList families;
  const QStringList all = QFontDatabase::families();
  for (const QString& family : all)
    if (!QFontDatabase::isPrivateFamily(family))
      families << family;
  return families;
}

/// Returns the options of the menu of the fonts: those shipped with MapMap, then the others.
QList<SettingOption> fontOptions()
{
  QList<SettingOption> options;
  const QStringList shipped = TextGenerator::shippedFamilies();
  for (const QString& family : shipped)
    options.append({ family, family, QString(), QString::fromLatin1(SHIPPED_FONTS_GROUP) });
  const QStringList others = systemFamilies();
  for (const QString& family : others)
    if (!shipped.contains(family))
      options.append({ family, family, QString(), QString::fromLatin1(COMPUTER_FONTS_GROUP) });
  return options;
}

/// Returns the outline of a path, the given thickness across: every point at most half of it
/// away from the edges of the path.
///
/// Each straight piece of the edges is stroked alone, with round ends, and the pieces are
/// filled together. Stroking the whole edge at once would leave a hole in the middle of the
/// holes of a, o or p as soon as the outline is wider than they are: there, the inner side of
/// the stroke turns over.
QPainterPath outlineOf(const QPainterPath& path, double thickness)
{
  QPainterPath pieces;
  const QList<QPolygonF> polygons = path.toSubpathPolygons();
  for (const QPolygonF& polygon : polygons)
    for (int i = 1; i < polygon.size(); i++)
    {
      pieces.moveTo(polygon.at(i - 1));
      pieces.lineTo(polygon.at(i));
    }
  QPainterPathStroker stroker;
  stroker.setWidth(thickness);
  stroker.setCapStyle(Qt::RoundCap);
  stroker.setJoinStyle(Qt::RoundJoin);
  // Each piece turns the same way: filled by winding, they add up.
  QPainterPath outline = stroker.createStroke(pieces);
  outline.setFillRule(Qt::WindingFill);
  return outline;
}

/// Returns true when the style draws the outline of the letters.
bool drawsOutline(const QString& style)
{
  return style == QLatin1String(OUTLINE_STYLE) || style == QLatin1String(BOTH_STYLE);
}

/// Returns true when the style fills the letters.
bool drawsFill(const QString& style)
{
  return style != QLatin1String(OUTLINE_STYLE);
}

} // namespace

TextGenerator::TextGenerator(int id)
  : ShaderGenerator(id, DEFAULT_SIZE, RectangularImage),
    _texture(0)
{
  SettingGroup* root = settings();

  root->addSetting(SettingInfo::text(TEXT_ID, tr("Text"))
                   .defaultValue(DEFAULT_TEXT)
                   .multiline()
                   .description(tr("The text, on one or several lines.")));

  root->addSetting(SettingInfo::choice(FONT_ID, tr("Font"), QList<SettingOption>())
                   .optionsProvider(fontOptions)
                   .fontFamilies()
                   .previewWhileBrowsing()
                   .defaultValue(DEFAULT_FONT)
                   .description(tr("The font: those chosen lately first, then those shipped with MapMap, then those "
                                   "of this computer. Type a part of its name to find one. "
                                   "A font missing on another computer is drawn there with %1.").arg(DEFAULT_FONT)));
  root->addSetting(SettingInfo::boolean(BOLD_ID, tr("Bold"))
                   .defaultValue(false)
                   .description(tr("Draws the letters in bold.")));
  root->addSetting(SettingInfo::boolean(ITALIC_ID, tr("Italic"))
                   .defaultValue(false)
                   .description(tr("Draws the letters in italic.")));
  root->addSetting(SettingInfo::boolean(FIT_ID, tr("Fit"))
                   .defaultValue(false)
                   .description(tr("Makes the letters as large as the image allows, with the wrapping chosen.")));
  root->addSetting(SettingInfo::integer(SIZE_ID, tr("Size"))
                   .bounds(1, MAX_SIZE)
                   .sliderRange(1, SIZE_SLIDER_MAX)
                   .defaultValue(DEFAULT_SIZE_PIXELS)
                   .unit(SettingInfo::Pixels)
                   .activeIf({ SettingCondition { QLatin1String(FIT_ID), { false } } })
                   .description(tr("The size of the letters, in pixels of the image of the text.")));
  root->addSetting(SettingInfo::color(COLOR_ID, tr("Color"))
                   .defaultValue(QColor(Qt::white))
                   .editableAlpha()
                   .description(tr("The colour of the letters.")));
  root->addSetting(SettingInfo::color(BACKGROUND_ID, tr("Background"))
                   .defaultValue(QColor(0, 0, 0, TRANSPARENT_ALPHA))
                   .editableAlpha()
                   .description(tr("The colour around the letters, transparent by default.")));

  root->describeDisplayGroup(QLatin1String(LAYOUT_GROUP), tr("Layout"), LAYOUT_ORDER, false);
  root->addSetting(SettingInfo::choice(H_ALIGN_ID, tr("H Align"),
                                       { { LEFT, tr("Left") }, { CENTER, tr("Center") }, { RIGHT, tr("Right") } })
                   .defaultValue(QLatin1String(CENTER))
                   .displayGroup(QLatin1String(LAYOUT_GROUP))
                   .description(tr("Where each line stands across the image.")));
  root->addSetting(SettingInfo::choice(V_ALIGN_ID, tr("V Align"),
                                       { { TOP, tr("Top") }, { MIDDLE, tr("Middle") }, { BOTTOM, tr("Bottom") } })
                   .defaultValue(QLatin1String(MIDDLE))
                   .displayGroup(QLatin1String(LAYOUT_GROUP))
                   .description(tr("Where the lines stand in the height of the image.")));
  root->addSetting(SettingInfo::choice(WRAP_ID, tr("Wrap"),
                                       { { NO_WRAP, tr("No Wrap") }, { WORD_WRAP, tr("Word") },
                                         { ANYWHERE_WRAP, tr("Anywhere") },
                                         { WORD_OR_ANYWHERE_WRAP, tr("Word or Anywhere") } })
                   .defaultValue(QLatin1String(WORD_WRAP))
                   .displayGroup(QLatin1String(LAYOUT_GROUP))
                   .description(tr("Where a line too long for the image goes on to the next one: nowhere, "
                                   "between two words, anywhere, or between two words when it can.")));
  root->addSetting(SettingInfo::choice(DIRECTION_ID, tr("Direction"),
                                       { { AUTO_DIRECTION, tr("Auto") }, { LEFT_TO_RIGHT, tr("Left to Right") },
                                         { RIGHT_TO_LEFT, tr("Right to Left") } })
                   .defaultValue(QLatin1String(AUTO_DIRECTION))
                   .displayGroup(QLatin1String(LAYOUT_GROUP))
                   .description(tr("The direction of writing. Auto takes it from the text: right to left when it starts with letters written that way, such as Arabic or Hebrew; left to right otherwise.")));

  root->describeDisplayGroup(QLatin1String(RENDERING_GROUP), tr("Rendering"), RENDERING_ORDER, false);
  root->addSetting(SettingInfo::choice(STYLE_ID, tr("Style"),
                                       { { FILL_STYLE, tr("Fill") }, { OUTLINE_STYLE, tr("Outline") },
                                         { BOTH_STYLE, tr("Both") } })
                   .defaultValue(QLatin1String(FILL_STYLE))
                   .displayGroup(QLatin1String(RENDERING_GROUP))
                   .description(tr("Filled letters, their outline alone, or both: the outline then goes around the letters.")));
  const SettingCondition withOutline { QLatin1String(STYLE_ID), { QLatin1String(OUTLINE_STYLE), QLatin1String(BOTH_STYLE) } };
  root->describeDisplayRow(QLatin1String(OUTLINE_ROW), tr("Outline"));
  root->addSetting(SettingInfo::number(OUTLINE_WIDTH_ID, tr("Outline Width"))
                   .bounds(0.0, MAX_OUTLINE_WIDTH)
                   .sliderRange(0.0, OUTLINE_WIDTH_SLIDER_MAX)
                   .defaultValue(DEFAULT_OUTLINE_WIDTH)
                   .unit(SettingInfo::Percent)
                   .displayScale(PERCENT)
                   .displayGroup(QLatin1String(RENDERING_GROUP))
                   .displayRow(QLatin1String(OUTLINE_ROW))
                   .activeIf({ withOutline })
                   .description(tr("The thickness of the outline, as a share of the size of the letters.")));
  root->addSetting(SettingInfo::color(OUTLINE_COLOR_ID, tr("Outline Color"))
                   .defaultValue(QColor(Qt::red))
                   .editableAlpha()
                   .displayGroup(QLatin1String(RENDERING_GROUP))
                   .displayRow(QLatin1String(OUTLINE_ROW))
                   .activeIf({ withOutline })
                   .description(tr("The colour of the outline.")));
  root->addSetting(SettingInfo::boolean(SMOOTH_ID, tr("Smooth"))
                   .defaultValue(true)
                   .displayGroup(QLatin1String(RENDERING_GROUP))
                   .description(tr("Smooths the edges of the letters; off, they are drawn pixel by pixel.")));

  // A font missing from this computer is said once, when the font changes.
  connect(this, &Element::settingChanged, this, [this](uid, const QString& path) {
    if (path == QLatin1String(FONT_ID))
      _warnIfFontIsMissing();
  });
}

TextGenerator::~TextGenerator()
{
  // No context is current here: the texture is freed later.
  if (_texture)
    orphanTexture(_texture);
}

QString TextGenerator::typeName() const
{
  return ProjectTypes::TEXT_GENERATOR;
}

QString TextGenerator::text() const
{
  return settings()->find(TEXT_ID)->value().toString();
}

QStringList TextGenerator::shippedFamilies()
{
  static QStringList families;
  static bool loaded = false;
  if (loaded)
    return families;
  loaded = true;

  QStringList files;
  const QDir folder { QString::fromLatin1(SHIPPED_FONTS_FOLDER) };
  const QStringList names = folder.entryList(QDir::Files, QDir::Name);
  for (const QString& name : names)
    files << folder.filePath(name);
  for (const char* file : INTERFACE_FONTS)
    files << QLatin1String(file);

  for (const QString& file : std::as_const(files))
  {
    const int id = QFontDatabase::addApplicationFont(file);
    if (id < 0)
    {
      qWarning() << "The font" << file << "cannot be loaded.";
      continue;
    }
    const QStringList loaded = QFontDatabase::applicationFontFamilies(id);
    for (const QString& family : loaded)
      if (!families.contains(family))
        families << family;
  }
  families.sort(Qt::CaseInsensitive);
  return families;
}

QString TextGenerator::drawnFamily() const
{
  const QString chosen = settings()->find(FONT_ID)->value().toString();
  if (shippedFamilies().contains(chosen) || QFontDatabase::families().contains(chosen))
    return chosen;
  return DEFAULT_FONT;
}

void TextGenerator::_warnIfFontIsMissing() const
{
  const QString chosen = settings()->find(FONT_ID)->value().toString();
  if (drawnFamily() == chosen || chosen == _warnedFamily)
    return;
  _warnedFamily = chosen;
  qWarning().noquote() << tr("The text \"%1\" uses the font %2, missing on this computer: it is drawn with %3.")
                          .arg(getName(), chosen, DEFAULT_FONT);
}

QFont TextGenerator::_font(int pixelSize) const
{
  QFont font(drawnFamily());
  font.setPixelSize(qMax(1, pixelSize));
  font.setBold(settings()->find(BOLD_ID)->value().toBool());
  font.setItalic(settings()->find(ITALIC_ID)->value().toBool());
  // The outline of each letter is drawn as it is designed, at any size.
  font.setHintingPreference(QFont::PreferNoHinting);
  font.setKerning(true);
  return font;
}

TextGenerator::Layout TextGenerator::_layout(int pixelSize) const
{
  // Qt breaks lines at a line separator, not at a newline.
  QString shown = text();
  shown.replace(QLatin1Char('\n'), QChar::LineSeparator);

  QTextOption option;
  const QString wrap = settings()->find(WRAP_ID)->value().toString();
  if (wrap == QLatin1String(NO_WRAP))
    option.setWrapMode(QTextOption::NoWrap);
  else if (wrap == QLatin1String(ANYWHERE_WRAP))
    option.setWrapMode(QTextOption::WrapAnywhere);
  else if (wrap == QLatin1String(WORD_OR_ANYWHERE_WRAP))
    option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
  else
    option.setWrapMode(QTextOption::WordWrap);

  const QString align = settings()->find(H_ALIGN_ID)->value().toString();
  option.setAlignment(align == QLatin1String(LEFT) ? Qt::AlignLeft
                      : align == QLatin1String(RIGHT) ? Qt::AlignRight : Qt::AlignHCenter);
  const QString direction = settings()->find(DIRECTION_ID)->value().toString();
  option.setTextDirection(direction == QLatin1String(LEFT_TO_RIGHT) ? Qt::LeftToRight
                          : direction == QLatin1String(RIGHT_TO_LEFT) ? Qt::RightToLeft
                          : Qt::LayoutDirectionAuto);

  QTextLayout layout(shown, _font(pixelSize));
  layout.setTextOption(option);
  layout.setCacheEnabled(true);

  Layout result;
  const double width = getWidth();
  double y = 0;
  layout.beginLayout();
  for (QTextLine line = layout.createLine(); line.isValid(); line = layout.createLine())
  {
    line.setLineWidth(width);
    line.setPosition(QPointF(0, y));
    y += line.height();
    result.width = qMax(result.width, line.naturalTextWidth());
    result.lines << shown.mid(line.textStart(), line.textLength()).remove(QChar::LineSeparator).trimmed();
  }
  layout.endLayout();
  result.height = y;

  // The lines, placed in the height of the image.
  const QString vertical = settings()->find(V_ALIGN_ID)->value().toString();
  const double top = vertical == QLatin1String(TOP) ? 0.0
                     : vertical == QLatin1String(BOTTOM) ? getHeight() - result.height
                     : (getHeight() - result.height) / 2.0;

  // The outline of every letter: Qt places them, each run with the font it needs.
  result.path.setFillRule(Qt::WindingFill);
  const QList<QGlyphRun> runs = layout.glyphRuns();
  for (const QGlyphRun& run : runs)
  {
    const QRawFont font = run.rawFont();
    const QList<quint32> glyphs = run.glyphIndexes();
    const QList<QPointF> positions = run.positions();
    for (int i = 0; i < glyphs.size() && i < positions.size(); i++)
      result.path.addPath(font.pathForGlyph(glyphs.at(i)).translated(positions.at(i) + QPointF(0, top)));
  }
  return result;
}

int TextGenerator::drawnSize() const
{
  if (!settings()->find(FIT_ID)->value().toBool())
    return settings()->find(SIZE_ID)->value().toInt();

  // The largest size whose lines fit the image, found by halving the interval.
  auto fits = [this](int size) {
    const Layout layout = _layout(size);
    return layout.height <= getHeight() && layout.width <= getWidth();
  };
  int low = 1;
  int high = MAX_SIZE;
  while (low < high)
  {
    const int middle = (low + high + 1) / 2;
    if (fits(middle))
      low = middle;
    else
      high = middle - 1;
  }
  return low;
}

QStringList TextGenerator::laidOutLines() const
{
  return _layout(drawnSize()).lines;
}

QImage TextGenerator::drawnImage() const
{
  _warnIfFontIsMissing();

  QImage image(getWidth(), getHeight(), QImage::Format_ARGB32_Premultiplied);
  const QColor background = settings()->find(BACKGROUND_ID)->value().value<QColor>();
  image.fill(background);

  const int size = drawnSize();
  const Layout layout = _layout(size);
  const QString style = settings()->find(STYLE_ID)->value().toString();
  const QColor color = settings()->find(COLOR_ID)->value().value<QColor>();
  const QColor outlineColor = settings()->find(OUTLINE_COLOR_ID)->value().value<QColor>();
  const double outline = settings()->find(OUTLINE_WIDTH_ID)->value().toDouble() * size;

  {
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing, settings()->find(SMOOTH_ID)->value().toBool());
    if (drawsOutline(style) && outline > 0)
    {
      // With the fill, the outline is drawn under the letters, twice as thick, so that only
      // its outer half shows and the letters keep their weight.
      const double thickness = drawsFill(style) ? 2 * outline : outline;
      painter.fillPath(outlineOf(layout.path, thickness), outlineColor);
    }
    if (drawsFill(style))
    {
      painter.setPen(Qt::NoPen);
      painter.setBrush(color);
      painter.drawPath(layout.path);
    }
  }

  // MapMap blends colours that are not premultiplied (see ShapeRenderer).
  QImage straight = image.convertToFormat(QImage::Format_RGBA8888);
  if (background.alpha() == TRANSPARENT_ALPHA)
  {
    // Around the letters, the transparent pixels take the colour of the edges of the letters, so
    // that a smoothed or enlarged image shows no dark seam around them.
    const QColor edge = drawsOutline(style) && outline > 0 ? outlineColor : color;
    for (int y = 0; y < straight.height(); y++)
    {
      uchar* pixel = straight.scanLine(y);
      for (int x = 0; x < straight.width(); x++, pixel += 4)
      {
        if (pixel[3] != TRANSPARENT_ALPHA)
          continue;
        pixel[0] = uchar(edge.red());
        pixel[1] = uchar(edge.green());
        pixel[2] = uchar(edge.blue());
      }
    }
  }
  return straight;
}

void TextGenerator::_render()
{
  const QImage image = drawnImage();
  _upload(image);
  _icon = image.scaled(MM::MAPPING_LIST_ICON_SIZE, MM::MAPPING_LIST_ICON_SIZE,
                       Qt::KeepAspectRatio, Qt::SmoothTransformation);
  ShaderGenerator::_render();
  QOpenGLContext::currentContext()->functions()->glBindTexture(GL_TEXTURE_2D, 0);
  emit iconChanged(getId());
}

void TextGenerator::_upload(const QImage& image)
{
  QOpenGLFunctions* gl = QOpenGLContext::currentContext()->functions();
  if (!_texture)
    gl->glGenTextures(1, &_texture);
  gl->glActiveTexture(GL_TEXTURE0);
  gl->glBindTexture(GL_TEXTURE_2D, _texture);
  // The image is read at its own size: one pixel of it for each pixel drawn.
  gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  if (image.size() != _textureSize)
  {
    gl->glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, image.width(), image.height(), 0,
                     GL_RGBA, GL_UNSIGNED_BYTE, image.constBits());
    _textureSize = image.size();
  }
  else
  {
    gl->glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, image.width(), image.height(),
                        GL_RGBA, GL_UNSIGNED_BYTE, image.constBits());
  }
}

QString TextGenerator::_fragmentShader() const
{
  return QLatin1String(FRAGMENT_SHADER);
}

QString TextGenerator::_extraUniforms() const
{
  return QStringLiteral("uniform sampler2D textImage;\n");
}

void TextGenerator::_setExtraUniforms(QOpenGLShaderProgram* program)
{
  QOpenGLFunctions* gl = QOpenGLContext::currentContext()->functions();
  gl->glActiveTexture(GL_TEXTURE0);
  gl->glBindTexture(GL_TEXTURE_2D, _texture);
  program->setUniformValue("textImage", 0);
}

QIcon TextGenerator::getIcon() const
{
  if (_icon.isNull())
  {
    QPixmap empty(MM::MAPPING_LIST_ICON_SIZE, MM::MAPPING_LIST_ICON_SIZE);
    empty.fill(Qt::transparent);
    return QIcon(empty);
  }
  return QIcon(QPixmap::fromImage(_icon));
}

} // namespace mmp
