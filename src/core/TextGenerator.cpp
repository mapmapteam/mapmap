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
#include <QHash>
#include <QOpenGLBuffer>
#include <QOpenGLContext>
#include <QOpenGLContextGroup>
#include <QOpenGLFunctions>
#include <QOpenGLShaderProgram>
#include <QPainter>
#include <QRawFont>
#include <QSet>
#include <QTextBoundaryFinder>
#include <QTextLayout>
#include <QtMath>

#include <algorithm>
#include <cmath>
#include <iterator>

#include "MM.h"
#include "ProjectLabels.h"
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

/// Ids of the settings of the scrolling.
const char* const SCROLL_ID = "scroll";
const char* const SPEED_ID = "speed";
const char* const REVERSE_ID = "reverse";
const char* const POSITION_ID = "position";
const char* const OFFSET_ID = "offset";

/// Ids of the settings of the animation.
const char* const ANIMATION_ID = "animation";
const char* const ANIMATION_UNIT_ID = "animation_unit";
const char* const ANIMATION_DURATION_ID = "animation_duration";
const char* const ANIMATION_STAGGER_ID = "animation_stagger";
const char* const ANIMATION_FADE_ID = "animation_fade";
const char* const ANIMATION_FROM_ID = "animation_from";
const char* const ANIMATION_ROTATION_ID = "animation_rotation";
const char* const ANIMATION_SCALE_ID = "animation_scale";
const char* const ANIMATION_EASING_ID = "animation_easing";
const char* const ANIMATION_HOLD_ID = "animation_hold";
const char* const ANIMATION_EXIT_ID = "animation_exit";
const char* const ANIMATION_REPEAT_ID = "animation_repeat";

/// Id of the button that starts the movement again: the one every source will have.
const char* const REWIND_ID = "rewind";

/// Ids of the groups of the panel.
const char* const STYLE_GROUP = "style";
const char* const LAYOUT_GROUP = "layout";
const char* const SCROLLING_GROUP = "scrolling";
const char* const ANIMATION_GROUP = "animation";
const char* const PLAYBACK_GROUP = "playback";

/// Order of the groups in the panel.
enum GroupOrder { STYLE_ORDER, LAYOUT_ORDER, SCROLLING_ORDER, ANIMATION_ORDER, PLAYBACK_ORDER };

/// Id of the row of the outline: its thickness and its colour.
const char* const OUTLINE_ROW = "outline";

/// Id of the row of the playback: the switch that plays and the button that starts again.
const char* const PLAYBACK_ROW = "playback";

/// The speed of the scrolling of a new text, the end of its slider and the fastest that can
/// be typed, in courses per minute.
const double DEFAULT_SPEED = 6.0;
const double SPEED_SLIDER_MAX = 60.0;
const double MAX_SPEED = 600.0;

/// Seconds in a minute.
const double SECONDS_PER_MINUTE = 60.0;

/// The pace of the animation of a new text, and the ends of the sliders, in seconds.
const double DEFAULT_DURATION = 1.5;
const double DURATION_SLIDER_MAX = 10.0;

/// The stagger of a new text: each part starts when the one before is halfway.
const double DEFAULT_STAGGER = 0.5;

/// The turn of a part when it starts, in degrees: the ends of its slider, and the largest
/// typed.
const double ROTATION_SLIDER_MAX = 180.0;
const double MAX_ROTATION = 720.0;

/// The size of a part when it starts: the end of its slider, and the largest typed.
const double SCALE_SLIDER_MAX = 3.0;
const double MAX_SCALE = 10.0;
const double DEFAULT_HOLD = 5.0;
const double HOLD_SLIDER_MAX = 30.0;

/// The longest duration or hold that can be typed, in seconds: an hour.
const double MAX_SECONDS = 3600.0;

/// The precision of a duration or a hold, in seconds: a hundredth.
const double SECONDS_STEP = 0.01;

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
const char* const NO_SCROLL = "none";
const char* const HORIZONTAL_SCROLL = "horizontal";
const char* const VERTICAL_SCROLL = "vertical";
const char* const NO_ANIMATION = "none";
const char* const CUSTOM_ANIMATION = "custom";
const char* const LETTER_UNIT = "letter";
const char* const WORD_UNIT = "word";
const char* const LINE_UNIT = "line";
const char* const WHOLE_UNIT = "all";
const char* const FROM_NOWHERE = "none";
const char* const FROM_BELOW = "below";
const char* const FROM_ABOVE = "above";
const char* const FROM_LEFT = "left";
const char* const FROM_RIGHT = "right";
const char* const LINEAR_EASING = "linear";
const char* const SMOOTH_EASING = "smooth";
const char* const OVERSHOOT_EASING = "overshoot";
const char* const ELASTIC_EASING = "elastic";
const char* const BOUNCE_EASING = "bounce";
const char* const INSTANT_EASING = "instant";
const char* const REPEAT_ONCE = "once";
const char* const REPEAT_LOOP = "loop";

/// The sides a part comes from, and the easings, by id.
struct SideId
{
  const char* id;
  TextAnimation::Side side;
};
const SideId SIDES[] = {
  { FROM_NOWHERE, TextAnimation::NoSide }, { FROM_BELOW, TextAnimation::Below }, { FROM_ABOVE, TextAnimation::Above },
  { FROM_LEFT, TextAnimation::Left }, { FROM_RIGHT, TextAnimation::Right }
};
struct EasingId
{
  const char* id;
  TextAnimation::Easing easing;
};
const EasingId EASINGS[] = {
  { LINEAR_EASING, TextAnimation::Linear }, { SMOOTH_EASING, TextAnimation::Smooth },
  { OVERSHOOT_EASING, TextAnimation::Overshoot }, { ELASTIC_EASING, TextAnimation::Elastic },
  { BOUNCE_EASING, TextAnimation::Bounce }, { INSTANT_EASING, TextAnimation::Instant }
};

/// The settings that a preset of the animation sets, in the order of AnimationPreset.
const char* const PRESET_SETTINGS[] = {
  ANIMATION_FADE_ID, ANIMATION_FROM_ID, ANIMATION_ROTATION_ID, ANIMATION_SCALE_ID, ANIMATION_EASING_ID
};

/// A shortcut that sets how the parts start and how they come to their place. The values of
/// Bounce come from the preset Bounce In Words of EffectCraft, a part that grows from nothing
/// past its size; Fade and Slide from Fade Up Characters; Appear from Typewriter.
struct AnimationPreset
{
  const char* id;
  bool fade;
  const char* from;
  double rotation;
  double scale;
  const char* easing;
};
const double SPIN_TURN = 180.0;
const AnimationPreset ANIMATION_PRESETS[] = {
  { "appear", true,  FROM_NOWHERE, 0.0,       1.0, INSTANT_EASING },
  { "fade",   true,  FROM_NOWHERE, 0.0,       1.0, SMOOTH_EASING },
  { "slide",  true,  FROM_BELOW,   0.0,       1.0, SMOOTH_EASING },
  { "zoom",   false, FROM_NOWHERE, 0.0,       0.0, SMOOTH_EASING },
  { "spin",   true,  FROM_NOWHERE, SPIN_TURN, 1.0, SMOOTH_EASING },
  { "bounce", true,  FROM_NOWHERE, 0.0,       0.0, OVERSHOOT_EASING },
};

/// Two numbers of a preset closer than this are equal, for matching it.
const double PRESET_TOLERANCE = 1e-6;

/// Groups of the options of the font: a menu draws a line between them.
const char* const SHIPPED_FONTS_GROUP = "shipped";
const char* const COMPUTER_FONTS_GROUP = "computer";

/// Copies the image of the text, which Qt draws from the top row down.
const char* const FRAGMENT_SHADER =
  "void main() {\n"
  "  gl_FragColor = texture2D(textImage, vec2(isf_FragNormCoord.x, 1.0 - isf_FragNormCoord.y));\n"
  "}\n";

/// Places the cells of a text that moves: each vertex has its place, its place in the sheet
/// and the opacity of its unit.
const char* const CELLS_VERTEX_SHADER =
  "#version 120\n"
  "attribute vec2 position;\n"
  "attribute vec2 sheetCoord;\n"
  "attribute float opacity;\n"
  "varying vec2 cellCoord;\n"
  "varying float cellOpacity;\n"
  "void main() {\n"
  "  cellCoord = sheetCoord;\n"
  "  cellOpacity = opacity;\n"
  "  gl_Position = vec4(position, 0.0, 1.0);\n"
  "}\n";

const char* const CELLS_FRAGMENT_SHADER =
  "#version 120\n"
  "uniform sampler2D sheet;\n"
  "varying vec2 cellCoord;\n"
  "varying float cellOpacity;\n"
  "void main() {\n"
  "  vec4 color = texture2D(sheet, cellCoord);\n"
  "  gl_FragColor = vec4(color.rgb, color.a * cellOpacity);\n"
  "}\n";

/// Attribute locations of the vertices of the cells, and the number of values of each.
const int CELL_POSITION_LOCATION = 0;
const int CELL_SHEET_COORD_LOCATION = 1;
const int CELL_OPACITY_LOCATION = 2;
const int CELL_POSITION_SIZE = 2;
const int CELL_SHEET_COORD_SIZE = 2;
const int CELL_OPACITY_SIZE = 1;

/// Number of values of a vertex of a cell, and of vertices of a tile: two triangles.
const int CELL_VERTEX_SIZE = CELL_POSITION_SIZE + CELL_SHEET_COORD_SIZE + CELL_OPACITY_SIZE;
const int VERTICES_PER_TILE = 6;

/// The OpenGL objects that place the cells, for the texts of a group of shared contexts.
struct CellResources
{
  /// Null when the shaders did not build.
  QOpenGLShaderProgram* program = nullptr;
  QOpenGLBuffer* vertices = nullptr;
};

/// Returns the resources of the current context's group, made on first use.
CellResources* currentCellResources()
{
  static QHash<QOpenGLContextGroup*, CellResources> resources;

  QOpenGLContext* context = QOpenGLContext::currentContext();
  if (!context)
    return nullptr;
  QOpenGLContextGroup* group = context->shareGroup();

  auto found = resources.find(group);
  if (found != resources.end())
    return &found.value();

  CellResources& made = resources[group];
  made.program = new QOpenGLShaderProgram;
  made.program->bindAttributeLocation("position", CELL_POSITION_LOCATION);
  made.program->bindAttributeLocation("sheetCoord", CELL_SHEET_COORD_LOCATION);
  made.program->bindAttributeLocation("opacity", CELL_OPACITY_LOCATION);
  if (!made.program->addShaderFromSourceCode(QOpenGLShader::Vertex, CELLS_VERTEX_SHADER) ||
      !made.program->addShaderFromSourceCode(QOpenGLShader::Fragment, CELLS_FRAGMENT_SHADER) ||
      !made.program->link())
  {
    qWarning() << "A text cannot move: its shader does not build:" << made.program->log();
    delete made.program;
    made.program = nullptr;
  }
  made.vertices = new QOpenGLBuffer(QOpenGLBuffer::VertexBuffer);
  made.vertices->setUsagePattern(QOpenGLBuffer::DynamicDraw);
  made.vertices->create();
  QObject::connect(group, &QObject::destroyed, [group]() {
    // The OpenGL objects die with the group; just forget the wrappers.
    resources.remove(group);
  });
  return &made;
}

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

/// Returns the side of an id, and the easing of an id; Smooth for an id that is not one.
TextAnimation::Side sideOf(const QString& id)
{
  for (const SideId& known : SIDES)
    if (id == QLatin1String(known.id))
      return known.side;
  return TextAnimation::NoSide;
}

TextAnimation::Easing easingOf(const QString& id)
{
  for (const EasingId& known : EASINGS)
    if (id == QLatin1String(known.id))
      return known.easing;
  return TextAnimation::Smooth;
}

/// Returns the values of a preset, in the order of PRESET_SETTINGS.
QVariantList valuesOf(const AnimationPreset& preset)
{
  return { preset.fade, QString::fromLatin1(preset.from), preset.rotation, preset.scale,
           QString::fromLatin1(preset.easing) };
}

/// Returns true when two values of a preset setting are the same.
bool sameValue(const QVariant& a, const QVariant& b)
{
  if (a.typeId() == QMetaType::Double || b.typeId() == QMetaType::Double)
    return std::fabs(a.toDouble() - b.toDouble()) < PRESET_TOLERANCE;
  return a == b;
}

/// Returns true for the settings that leave the letters as they are drawn: those that move
/// the text, and those of the source that the image does not show, such as its name. The
/// text is not drawn again when one of them changes.
bool keepsTheLetters(const QString& path)
{
  static const QStringList ids = {
    QLatin1String(ProjectLabels::NAME), QStringLiteral("locked"), QStringLiteral("opacity"),
    QLatin1String(SPEED_ID), QLatin1String(REVERSE_ID), QLatin1String(POSITION_ID), QLatin1String(OFFSET_ID),
    QLatin1String(ANIMATION_DURATION_ID), QLatin1String(ANIMATION_STAGGER_ID), QLatin1String(ANIMATION_HOLD_ID),
    QLatin1String(ANIMATION_FADE_ID), QLatin1String(ANIMATION_FROM_ID), QLatin1String(ANIMATION_ROTATION_ID),
    QLatin1String(ANIMATION_SCALE_ID), QLatin1String(ANIMATION_EASING_ID),
    QLatin1String(ANIMATION_EXIT_ID), QLatin1String(ANIMATION_REPEAT_ID),
    QLatin1String(ProjectLabels::PLAYING), QLatin1String(REWIND_ID)
  };
  return ids.contains(path) || path.startsWith(QLatin1String(ProjectLabels::EFFECT) + QLatin1Char('/'));
}

/// Returns true for the settings that start the animation again when they change: the text,
/// so that it arrives again, and the settings of the animation, so that one sees what they do.
bool restartsAnimation(const QString& path)
{
  static const QStringList ids = {
    QLatin1String(TEXT_ID), QLatin1String(ANIMATION_ID), QLatin1String(ANIMATION_UNIT_ID),
    QLatin1String(ANIMATION_DURATION_ID), QLatin1String(ANIMATION_STAGGER_ID), QLatin1String(ANIMATION_HOLD_ID),
    QLatin1String(ANIMATION_FADE_ID), QLatin1String(ANIMATION_FROM_ID), QLatin1String(ANIMATION_ROTATION_ID),
    QLatin1String(ANIMATION_SCALE_ID), QLatin1String(ANIMATION_EASING_ID),
    QLatin1String(ANIMATION_EXIT_ID), QLatin1String(ANIMATION_REPEAT_ID)
  };
  return ids.contains(path);
}

/// A piece of a text: where it starts in the text, and its number of characters.
struct Piece
{
  int start;
  int length;
};

/// Returns true when every character of a piece of a text is a space.
bool isBlank(const QString& text, int start, int length)
{
  for (int i = start; i < start + length; i++)
    if (!text.at(i).isSpace())
      return false;
  return true;
}

/// Cuts a line of a text into the pieces of a kind, in the order of the text; spaces are no piece.
QList<Piece> piecesOf(const QString& text, int start, int length, TextGenerator::UnitKind kind)
{
  QList<Piece> pieces;
  const int end = start + length;
  if (kind == TextGenerator::WordUnits)
  {
    int i = start;
    while (i < end)
    {
      while (i < end && text.at(i).isSpace())
        i++;
      const int first = i;
      while (i < end && !text.at(i).isSpace())
        i++;
      if (i > first)
        pieces.append({ first, i - first });
    }
  }
  else if (kind == TextGenerator::LetterUnits)
  {
    // A letter and its accents, or the parts of an emoji, are one piece.
    QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme, text);
    finder.setPosition(start);
    int first = start;
    while (first < end)
    {
      int next = finder.toNextBoundary();
      if (next < 0 || next > end)
        next = end;
      if (!isBlank(text, first, next - first))
        pieces.append({ first, next - first });
      first = next;
    }
  }
  else if (!isBlank(text, start, length))
  {
    pieces.append({ start, length });
  }
  return pieces;
}

/// What tells a letter drawn from another: its shape in its font, and its place, in 64ths of a pixel.
typedef QPair<quint32, QPair<qint64, qint64>> PlacedGlyph;
const double GLYPH_PLACE_PRECISION = 64.0;

} // namespace

TextGenerator::TextGenerator(int id)
  : ShaderGenerator(id, DEFAULT_SIZE, RectangularImage),
    _texture(0),
    _sheetTexture(0),
    _cellsLetterSize(DEFAULT_SIZE_PIXELS),
    _cellsRightToLeft(false),
    _stale(true),
    _position(0),
    _advancedAt(0),
    _scrollRateInForce(0),
    _animationStart(0),
    _animationOver(false),
    _applyingPreset(false)
{
  SettingGroup* root = settings();

  root->addSetting(SettingInfo::text(TEXT_ID, tr("Text"))
                   .defaultValue(DEFAULT_TEXT)
                   .multiline()
                   .description(tr("The text, on one or several lines.")));

  // The style: the font, the colours and how the letters are drawn.
  root->describeDisplayGroup(QLatin1String(STYLE_GROUP), tr("Style"), STYLE_ORDER, false);
  root->addSetting(SettingInfo::choice(FONT_ID, tr("Font"), QList<SettingOption>())
                   .optionsProvider(fontOptions)
                   .fontFamilies()
                   .previewWhileBrowsing()
                   .defaultValue(DEFAULT_FONT)
                   .displayGroup(QLatin1String(STYLE_GROUP))
                   .description(tr("The font: those chosen lately first, then those shipped with MapMap, then those "
                                   "of this computer. Type a part of its name to find one. "
                                   "A font missing on another computer is drawn there with %1.").arg(DEFAULT_FONT)));
  root->addSetting(SettingInfo::boolean(BOLD_ID, tr("Bold"))
                   .defaultValue(false)
                   .displayGroup(QLatin1String(STYLE_GROUP))
                   .description(tr("Draws the letters in bold.")));
  root->addSetting(SettingInfo::boolean(ITALIC_ID, tr("Italic"))
                   .defaultValue(false)
                   .displayGroup(QLatin1String(STYLE_GROUP))
                   .description(tr("Draws the letters in italic.")));
  root->addSetting(SettingInfo::boolean(FIT_ID, tr("Fit"))
                   .defaultValue(false)
                   .displayGroup(QLatin1String(STYLE_GROUP))
                   .description(tr("Makes the letters as large as the image allows, with the wrapping chosen.")));
  root->addSetting(SettingInfo::integer(SIZE_ID, tr("Size"))
                   .bounds(1, MAX_SIZE)
                   .sliderRange(1, SIZE_SLIDER_MAX)
                   .defaultValue(DEFAULT_SIZE_PIXELS)
                   .unit(SettingInfo::Pixels)
                   .activeIf({ SettingCondition { QLatin1String(FIT_ID), { false } } })
                   .displayGroup(QLatin1String(STYLE_GROUP))
                   .description(tr("The size of the letters, in pixels of the image of the text.")));
  root->addSetting(SettingInfo::color(COLOR_ID, tr("Color"))
                   .defaultValue(QColor(Qt::white))
                   .editableAlpha()
                   .displayGroup(QLatin1String(STYLE_GROUP))
                   .description(tr("The colour of the letters.")));
  root->addSetting(SettingInfo::color(BACKGROUND_ID, tr("Background"))
                   .defaultValue(QColor(0, 0, 0, TRANSPARENT_ALPHA))
                   .editableAlpha()
                   .displayGroup(QLatin1String(STYLE_GROUP))
                   .description(tr("The colour around the letters, transparent by default.")));
  root->addSetting(SettingInfo::choice(STYLE_ID, tr("Rendering"),
                                       { { FILL_STYLE, tr("Fill") }, { OUTLINE_STYLE, tr("Outline") },
                                         { BOTH_STYLE, tr("Both") } })
                   .defaultValue(QLatin1String(FILL_STYLE))
                   .displayGroup(QLatin1String(STYLE_GROUP))
                   .description(tr("Filled letters, their outline alone, or both: the outline then goes around the letters.")));
  const SettingCondition withOutline { QLatin1String(STYLE_ID), { QLatin1String(OUTLINE_STYLE), QLatin1String(BOTH_STYLE) } };
  root->describeDisplayRow(QLatin1String(OUTLINE_ROW), tr("Outline"));
  root->addSetting(SettingInfo::number(OUTLINE_WIDTH_ID, tr("Outline Width"))
                   .bounds(0.0, MAX_OUTLINE_WIDTH)
                   .sliderRange(0.0, OUTLINE_WIDTH_SLIDER_MAX)
                   .defaultValue(DEFAULT_OUTLINE_WIDTH)
                   .unit(SettingInfo::Percent)
                   .displayScale(PERCENT)
                   .displayGroup(QLatin1String(STYLE_GROUP))
                   .displayRow(QLatin1String(OUTLINE_ROW))
                   .activeIf({ withOutline })
                   .description(tr("The thickness of the outline, as a share of the size of the letters.")));
  root->addSetting(SettingInfo::color(OUTLINE_COLOR_ID, tr("Outline Color"))
                   .defaultValue(QColor(Qt::red))
                   .editableAlpha()
                   .displayGroup(QLatin1String(STYLE_GROUP))
                   .displayRow(QLatin1String(OUTLINE_ROW))
                   .activeIf({ withOutline })
                   .description(tr("The colour of the outline.")));
  root->addSetting(SettingInfo::boolean(SMOOTH_ID, tr("Smooth"))
                   .defaultValue(true)
                   .displayGroup(QLatin1String(STYLE_GROUP))
                   .description(tr("Smooths the edges of the letters; off, they are drawn pixel by pixel.")));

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

  // The scrolling: the whole text goes along a course that loops.
  const SettingCondition scrolling { QLatin1String(SCROLL_ID),
                                     { QLatin1String(HORIZONTAL_SCROLL), QLatin1String(VERTICAL_SCROLL) } };
  SettingCondition stopped;
  stopped.settingId = QLatin1String(SPEED_ID);
  stopped.maximum = 0.0;
  root->describeDisplayGroup(QLatin1String(SCROLLING_GROUP), tr("Scrolling"), SCROLLING_ORDER, false);
  root->addSetting(SettingInfo::choice(SCROLL_ID, tr("Direction"),
                                       { { NO_SCROLL, tr("None") }, { HORIZONTAL_SCROLL, tr("Horizontal") },
                                         { VERTICAL_SCROLL, tr("Vertical") } })
                   .defaultValue(QLatin1String(NO_SCROLL))
                   .displayGroup(QLatin1String(SCROLLING_GROUP))
                   .description(tr("Makes the whole text go across the image or up it: it leaves by one side "
                                   "and comes back by the other.")));
  root->addSetting(SettingInfo::number(SPEED_ID, tr("Speed"))
                   .bounds(0.0, MAX_SPEED)
                   .sliderRange(0.0, SPEED_SLIDER_MAX)
                   .defaultValue(DEFAULT_SPEED)
                   .unit(SettingInfo::PerMinute)
                   .displayGroup(QLatin1String(SCROLLING_GROUP))
                   .activeIf({ scrolling })
                   .description(tr("How many times a minute the text goes through its whole course. "
                                   "At 0, the text stays where Position puts it.")));
  root->addSetting(SettingInfo::boolean(REVERSE_ID, tr("Reverse"))
                   .defaultValue(false)
                   .displayGroup(QLatin1String(SCROLLING_GROUP))
                   .activeIf({ scrolling })
                   .description(tr("Scrolls the other way: off, a text goes against the direction of "
                                   "reading, as a ticker, or up, as credits.")));
  // The speed moves it at every image: it is not kept in the project, and the panel shows it
  // only where the text stopped.
  root->addSetting(SettingInfo::number(POSITION_ID, tr("Position"))
                   .bounds(0.0, 1.0)
                   .defaultValue(0.0)
                   .unit(SettingInfo::Percent)
                   .displayScale(PERCENT)
                   .notStored()
                   .displayGroup(QLatin1String(SCROLLING_GROUP))
                   .activeIf({ scrolling, stopped })
                   .description(tr("Where the text is in its course: at 0 %, just outside the image, on the "
                                   "side it enters by; at 100 %, it has just left by the other side; a centred "
                                   "text is in the middle at 50 %. The speed moves it, and it is set by hand "
                                   "while the speed is 0.")))
      ->bind([this]() { return QVariant(position()); },
             [this](const QVariant& value) { setPosition(value.toDouble()); return true; });
  root->addSetting(SettingInfo::number(OFFSET_ID, tr("Offset"))
                   .bounds(0.0, 1.0)
                   .defaultValue(0.0)
                   .unit(SettingInfo::Percent)
                   .displayScale(PERCENT)
                   .displayGroup(QLatin1String(SCROLLING_GROUP))
                   .activeIf({ scrolling })
                   .description(tr("A shift added to the position, as a share of the course.")));

  // The animation: the text arrives part by part, holds, and may leave. Each part starts from
  // a pose and comes to its place with an easing; a preset sets them.
  QList<SettingOption> presets = { { NO_ANIMATION, tr("None") } };
  const QStringList presetNames = { tr("Appear"), tr("Fade"), tr("Slide"), tr("Zoom"), tr("Spin"), tr("Bounce") };
  QVariantList animatedIds;
  for (int i = 0; i < int(std::size(ANIMATION_PRESETS)); i++)
  {
    presets << SettingOption { QString::fromLatin1(ANIMATION_PRESETS[i].id), presetNames.at(i) };
    animatedIds << QString::fromLatin1(ANIMATION_PRESETS[i].id);
  }
  presets << SettingOption { CUSTOM_ANIMATION, tr("Custom") };
  animatedIds << QLatin1String(CUSTOM_ANIMATION);
  const SettingCondition animated { QLatin1String(ANIMATION_ID), animatedIds };
  // Instant parts show one after the other, evenly along the duration: they cannot overlap,
  // and do not move, so that they have no pose to start from.
  const SettingCondition gradual { QLatin1String(ANIMATION_EASING_ID),
                                   { QLatin1String(LINEAR_EASING), QLatin1String(SMOOTH_EASING),
                                     QLatin1String(OVERSHOOT_EASING), QLatin1String(ELASTIC_EASING),
                                     QLatin1String(BOUNCE_EASING) } };
  root->describeDisplayGroup(QLatin1String(ANIMATION_GROUP), tr("Animation"), ANIMATION_ORDER, false);
  root->addSetting(SettingInfo::choice(ANIMATION_ID, tr("Preset"), presets)
                   .defaultValue(QLatin1String(NO_ANIMATION))
                   .displayGroup(QLatin1String(ANIMATION_GROUP))
                   .description(tr("How the text arrives: a preset sets the settings below; changing one "
                                   "of them makes the animation Custom, and Custom brings back the last "
                                   "animation of your own.")));
  root->addSetting(SettingInfo::choice(ANIMATION_UNIT_ID, tr("By"),
                                       { { LETTER_UNIT, tr("Letter") }, { WORD_UNIT, tr("Word") },
                                         { LINE_UNIT, tr("Line") }, { WHOLE_UNIT, tr("All") } })
                   .defaultValue(QLatin1String(LETTER_UNIT))
                   .displayGroup(QLatin1String(ANIMATION_GROUP))
                   .activeIf({ animated })
                   .description(tr("What arrives one after the other: the letters, the words, the lines, "
                                   "or all the text at once.")));
  root->addSetting(SettingInfo::choice(ANIMATION_EASING_ID, tr("Easing"),
                                       { { INSTANT_EASING, tr("Instant") }, { LINEAR_EASING, tr("Linear") },
                                         { SMOOTH_EASING, tr("Smooth", "An easing, how a part of the text comes to its place") },
                                         { OVERSHOOT_EASING, tr("Overshoot") },
                                         { ELASTIC_EASING, tr("Elastic") }, { BOUNCE_EASING, tr("Bounce") } })
                   .defaultValue(QLatin1String(SMOOTH_EASING))
                   .displayGroup(QLatin1String(ANIMATION_GROUP))
                   .activeIf({ animated })
                   .description(tr("How each part comes to its place: at once, as a typewriter, at a steady "
                                   "pace, gently, going past it and coming back, swinging as a spring, or "
                                   "bouncing as a ball.")));
  root->addSetting(SettingInfo::boolean(ANIMATION_FADE_ID, tr("Fade"))
                   .defaultValue(true)
                   .displayGroup(QLatin1String(ANIMATION_GROUP))
                   .activeIf({ animated, gradual })
                   .description(tr("Makes each part start hidden and show as it arrives.")));
  root->addSetting(SettingInfo::choice(ANIMATION_FROM_ID, tr("From"),
                                       { { FROM_NOWHERE, tr("None") }, { FROM_BELOW, tr("Below") },
                                         { FROM_ABOVE, tr("Above") }, { FROM_LEFT, tr("Left") },
                                         { FROM_RIGHT, tr("Right") } })
                   .defaultValue(QLatin1String(FROM_NOWHERE))
                   .displayGroup(QLatin1String(ANIMATION_GROUP))
                   .activeIf({ animated, gradual })
                   .description(tr("The side each part comes from, one size of the letters away, or none: "
                                   "it then stays at its place.")));
  root->addSetting(SettingInfo::number(ANIMATION_ROTATION_ID, tr("Rotation"))
                   .bounds(-MAX_ROTATION, MAX_ROTATION)
                   .sliderRange(-ROTATION_SLIDER_MAX, ROTATION_SLIDER_MAX)
                   .defaultValue(0.0)
                   .step(1.0)
                   .unit(SettingInfo::Degrees)
                   .displayGroup(QLatin1String(ANIMATION_GROUP))
                   .activeIf({ animated, gradual })
                   .description(tr("How much each part is turned when it starts, clockwise, around its "
                                   "centre; it straightens as it arrives.")));
  root->addSetting(SettingInfo::number(ANIMATION_SCALE_ID, tr("Scale"))
                   .bounds(0.0, MAX_SCALE)
                   .sliderRange(0.0, SCALE_SLIDER_MAX)
                   .defaultValue(1.0)
                   .unit(SettingInfo::Percent)
                   .displayScale(PERCENT)
                   .displayGroup(QLatin1String(ANIMATION_GROUP))
                   .activeIf({ animated, gradual })
                   .description(tr("The size of each part when it starts, around its centre: at 0 %, it "
                                   "grows from nothing; at 100 %, it keeps its size.")));
  root->addSetting(SettingInfo::number(ANIMATION_DURATION_ID, tr("Duration"))
                   .bounds(0.0, MAX_SECONDS)
                   .sliderRange(0.0, DURATION_SLIDER_MAX)
                   .defaultValue(DEFAULT_DURATION)
                   .step(SECONDS_STEP)
                   .unit(SettingInfo::Seconds)
                   .displayGroup(QLatin1String(ANIMATION_GROUP))
                   .activeIf({ animated })
                   .description(tr("The time that the whole text takes to arrive, whatever its length.")));
  root->addSetting(SettingInfo::number(ANIMATION_STAGGER_ID, tr("Stagger"))
                   .bounds(0.0, 1.0)
                   .defaultValue(DEFAULT_STAGGER)
                   .unit(SettingInfo::Percent)
                   .displayScale(PERCENT)
                   .displayGroup(QLatin1String(ANIMATION_GROUP))
                   .activeIf({ animated, gradual })
                   .description(tr("How the letters, words or lines follow one another: at 0 %, they all "
                                   "arrive together; at 100 %, each one once the one before has arrived.")));
  root->addSetting(SettingInfo::number(ANIMATION_HOLD_ID, tr("Hold"))
                   .bounds(0.0, MAX_SECONDS)
                   .sliderRange(0.0, HOLD_SLIDER_MAX)
                   .defaultValue(DEFAULT_HOLD)
                   .step(SECONDS_STEP)
                   .unit(SettingInfo::Seconds)
                   .displayGroup(QLatin1String(ANIMATION_GROUP))
                   .activeIf({ animated })
                   .description(tr("The time that the text stays once it has arrived, before it leaves "
                                   "or starts again.")));
  root->addSetting(SettingInfo::boolean(ANIMATION_EXIT_ID, tr("Exit"))
                   .defaultValue(false)
                   .displayGroup(QLatin1String(ANIMATION_GROUP))
                   .activeIf({ animated })
                   .description(tr("Makes the text leave after the hold, as it came, played backwards.")));
  root->addSetting(SettingInfo::choice(ANIMATION_REPEAT_ID, tr("Repeat"),
                                       { { REPEAT_ONCE, tr("Once") }, { REPEAT_LOOP, tr("Loop") } })
                   .defaultValue(QLatin1String(REPEAT_ONCE))
                   .displayGroup(QLatin1String(ANIMATION_GROUP))
                   .activeIf({ animated })
                   .description(tr("Plays the animation once, or again and again.")));

  // The playback, for the scrolling and the animation together: the last group.
  root->describeDisplayGroup(QLatin1String(PLAYBACK_GROUP), tr("Playback"), PLAYBACK_ORDER, false);
  root->describeDisplayRow(QLatin1String(PLAYBACK_ROW), tr("Play"));
  root->addSetting(SettingInfo::boolean(ProjectLabels::PLAYING, tr("Play"))
                   .defaultValue(true)
                   .notStored()
                   .displayGroup(QLatin1String(PLAYBACK_GROUP))
                   .displayRow(QLatin1String(PLAYBACK_ROW))
                   .description(tr("Plays the scrolling and the animation of this text, or pauses them "
                                   "alone while the other sources play.")))
      ->bind([this]() { return QVariant(isPlayRequested()); },
             [this](const QVariant& value) { setPlayRequested(value.toBool()); return true; });
  root->addSetting(SettingInfo::boolean(REWIND_ID, tr("Restart"))
                   .momentary()
                   .displayGroup(QLatin1String(PLAYBACK_GROUP))
                   .displayRow(QLatin1String(PLAYBACK_ROW))
                   .description(tr("Takes the scrolling back to its start and plays the animation again.")))
      ->bind([]() { return QVariant(false); },
             [this](const QVariant& value) {
               if (value.toBool())
                 rewind();
               return value.toBool();
             });

  connect(this, &Element::settingChanged, this, [this](uid, const QString& path) {
    // A font missing from this computer is said once, when the font changes.
    if (path == QLatin1String(FONT_ID))
      _warnIfFontIsMissing();

    if (!keepsTheLetters(path))
      _stale = true;

    // What the scrolling covered until now was covered at the speed of before.
    if (path == QLatin1String(SCROLL_ID) || path == QLatin1String(SPEED_ID) || path == QLatin1String(REVERSE_ID))
    {
      _advance();
      // A text that stops shows where.
      if (_scrollRateInForce == 0)
        settings()->find(POSITION_ID)->notifyChanged();
    }

    // A preset sets how the parts start and how they arrive; the preset shown follows them,
    // however they were changed, except while a preset is applied.
    if (!_applyingPreset)
    {
      if (path == QLatin1String(ANIMATION_ID))
        _selectPreset(settings()->find(ANIMATION_ID)->value().toString());
      else if (std::find_if(std::begin(PRESET_SETTINGS), std::end(PRESET_SETTINGS),
                            [&path](const char* id) { return path == QLatin1String(id); }) != std::end(PRESET_SETTINGS))
        _followPreset();
    }

    if (restartsAnimation(path))
      _restartAnimation();
  });
}

TextGenerator::~TextGenerator()
{
  // No context is current here: the textures are freed later.
  if (_texture)
    orphanTexture(_texture);
  if (_sheetTexture)
    orphanTexture(_sheetTexture);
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

TextGenerator::Layout TextGenerator::_layout(int pixelSize, UnitKind kind) const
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

  result.rightToLeft = (option.textDirection() == Qt::RightToLeft) ||
                       (option.textDirection() == Qt::LayoutDirectionAuto && shown.isRightToLeft());

  if (kind == WholeText)
  {
    if (!result.path.isEmpty())
      result.units.append({ result.path, text() });
    return result;
  }

  // The letters of each part: a letter drawn belongs to the first part that asks for it, so
  // that two letters drawn as one, such as fi in some fonts, are not drawn twice.
  QSet<PlacedGlyph> placed;
  for (int i = 0; i < layout.lineCount(); i++)
  {
    const QTextLine line = layout.lineAt(i);
    const QList<Piece> pieces = piecesOf(shown, line.textStart(), line.textLength(), kind);
    for (const Piece& piece : pieces)
    {
      TextUnit unit;
      unit.path.setFillRule(Qt::WindingFill);
      unit.text = shown.mid(piece.start, piece.length).remove(QChar::LineSeparator).trimmed();
      const QList<QGlyphRun> pieceRuns = line.glyphRuns(piece.start, piece.length);
      for (const QGlyphRun& run : pieceRuns)
      {
        const QRawFont font = run.rawFont();
        const QList<quint32> glyphs = run.glyphIndexes();
        const QList<QPointF> positions = run.positions();
        for (int g = 0; g < glyphs.size() && g < positions.size(); g++)
        {
          const QPointF position = positions.at(g);
          const PlacedGlyph glyph { glyphs.at(g), { qRound64(position.x() * GLYPH_PLACE_PRECISION),
                                                    qRound64(position.y() * GLYPH_PLACE_PRECISION) } };
          if (placed.contains(glyph))
            continue;
          placed.insert(glyph);
          unit.path.addPath(font.pathForGlyph(glyphs.at(g)).translated(position + QPointF(0, top)));
        }
      }
      if (!unit.path.isEmpty())
        result.units.append(unit);
    }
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

QStringList TextGenerator::laidOutUnits() const
{
  QStringList texts;
  const QList<TextUnit> units = _layout(drawnSize(), _unitKind()).units;
  for (const TextUnit& unit : units)
    texts << unit.text;
  return texts;
}

TextGenerator::UnitKind TextGenerator::_unitKind() const
{
  const QString unit = settings()->find(ANIMATION_UNIT_ID)->value().toString();
  return unit == QLatin1String(WORD_UNIT) ? WordUnits
         : unit == QLatin1String(LINE_UNIT) ? LineUnits
         : unit == QLatin1String(WHOLE_UNIT) ? WholeText : LetterUnits;
}

TextAnimation::Animation TextGenerator::_animation() const
{
  TextAnimation::Animation animation;
  animation.animated = settings()->find(ANIMATION_ID)->value().toString() != QLatin1String(NO_ANIMATION);
  animation.fade = settings()->find(ANIMATION_FADE_ID)->value().toBool();
  animation.from = sideOf(settings()->find(ANIMATION_FROM_ID)->value().toString());
  animation.rotation = settings()->find(ANIMATION_ROTATION_ID)->value().toDouble();
  animation.scale = settings()->find(ANIMATION_SCALE_ID)->value().toDouble();
  animation.easing = easingOf(settings()->find(ANIMATION_EASING_ID)->value().toString());
  animation.duration = settings()->find(ANIMATION_DURATION_ID)->value().toDouble();
  animation.stagger = settings()->find(ANIMATION_STAGGER_ID)->value().toDouble();
  animation.hold = settings()->find(ANIMATION_HOLD_ID)->value().toDouble();
  animation.exit = settings()->find(ANIMATION_EXIT_ID)->value().toBool();
  animation.loop = (settings()->find(ANIMATION_REPEAT_ID)->value().toString() == QLatin1String(REPEAT_LOOP));
  return animation;
}

QString TextGenerator::animationPreset() const
{
  if (settings()->find(ANIMATION_ID)->value().toString() == QLatin1String(NO_ANIMATION))
    return QLatin1String(NO_ANIMATION);
  // Instant parts do not move: whatever their pose, they appear as a typewriter.
  if (settings()->find(ANIMATION_EASING_ID)->value().toString() == QLatin1String(INSTANT_EASING))
    return QString::fromLatin1(ANIMATION_PRESETS[0].id);
  const QVariantList values = _presetValues();
  for (const AnimationPreset& preset : ANIMATION_PRESETS)
  {
    const QVariantList wanted = valuesOf(preset);
    bool same = true;
    for (int i = 0; i < wanted.size() && same; i++)
      same = sameValue(values.at(i), wanted.at(i));
    if (same)
      return QString::fromLatin1(preset.id);
  }
  return QLatin1String(CUSTOM_ANIMATION);
}

QVariantList TextGenerator::_presetValues() const
{
  QVariantList values;
  for (const char* id : PRESET_SETTINGS)
    values << settings()->find(id)->value();
  return values;
}

void TextGenerator::_setPresetValues(const QVariantList& values)
{
  _applyingPreset = true;
  int index = 0;
  for (const char* id : PRESET_SETTINGS)
    settings()->find(id)->setValue(values.value(index++));
  _applyingPreset = false;
}

void TextGenerator::_selectPreset(const QString& id)
{
  if (id == QLatin1String(CUSTOM_ANIMATION))
  {
    // The animation of the user's own, if any; otherwise the current one, to change.
    if (!_customAnimation.isEmpty())
      _setPresetValues(_customAnimation);
    return;
  }
  for (const AnimationPreset& preset : ANIMATION_PRESETS)
    if (id == QLatin1String(preset.id))
      _setPresetValues(valuesOf(preset));
}

void TextGenerator::_followPreset()
{
  const QString id = animationPreset();
  if (id == QLatin1String(CUSTOM_ANIMATION))
    _customAnimation = _presetValues();
  Setting* preset = settings()->find(ANIMATION_ID);
  if (id == preset->value().toString() || id == QLatin1String(NO_ANIMATION))
    return;
  _applyingPreset = true;
  preset->setValue(id);
  _applyingPreset = false;
}

bool TextGenerator::moves() const
{
  return settings()->find(SCROLL_ID)->value().toString() != QLatin1String(NO_SCROLL) ||
         _animation().animated;
}

bool TextGenerator::isAnimated() const
{
  if (_scrollRate() != 0)
    return true;
  return _animation().animated && !_animationOver;
}

double TextGenerator::_scrollRate() const
{
  if (settings()->find(SCROLL_ID)->value().toString() == QLatin1String(NO_SCROLL))
    return 0;
  const double rate = settings()->find(SPEED_ID)->value().toDouble() / SECONDS_PER_MINUTE;
  return settings()->find(REVERSE_ID)->value().toBool() ? -rate : rate;
}

void TextGenerator::_advance()
{
  const double now = time();
  const double covered = _scrollRateInForce * (now - _advancedAt);
  if (covered != 0)
  {
    // The course loops: only the place within one round counts.
    const double place = _position + covered;
    _position = place - std::floor(place);
  }
  _advancedAt = now;
  _scrollRateInForce = _scrollRate();
}

double TextGenerator::position() const
{
  const double covered = _scrollRateInForce * (time() - _advancedAt);
  if (covered == 0)
    return _position;
  const double place = _position + covered;
  return place - std::floor(place);
}

void TextGenerator::setPosition(double position)
{
  _advance();
  _position = qBound(0.0, position, 1.0);
}

bool TextGenerator::_scrollCourse(bool* horizontal, double* start, double* inkLength, double* imageLength) const
{
  const QString scroll = settings()->find(SCROLL_ID)->value().toString();
  *horizontal = (scroll == QLatin1String(HORIZONTAL_SCROLL));
  const QRectF ink = _cells.bounds();
  if ((!*horizontal && scroll != QLatin1String(VERTICAL_SCROLL)) || ink.isEmpty())
    return false;
  // A text goes against the direction of reading, as a ticker, or up, as credits. Its start
  // is the side that enters first: the left of a text read from the right, the right of the
  // others, the top of a text that goes up.
  const bool fromTheLeft = *horizontal && _cellsRightToLeft;
  *start = *horizontal ? (fromTheLeft ? ink.right() : ink.left()) : ink.top();
  *inkLength = *horizontal ? ink.width() : ink.height();
  *imageLength = *horizontal ? getWidth() : getHeight();
  if (fromTheLeft)
  {
    // Counted from the right of the image, leftwards, so that the course is the same.
    *start = *imageLength - *start;
  }
  return true;
}

QPointF TextGenerator::scrollShift() const
{
  bool horizontal = false;
  double start = 0;
  double inkLength = 0;
  double imageLength = 0;
  if (!_scrollCourse(&horizontal, &start, &inkLength, &imageLength))
    return QPointF();

  // The course: at 0, the text is just outside the image, on the side it enters by; at 1, it
  // has just left by the other side. A text laid out in the middle is there at half its course.
  const double place = position() + settings()->find(OFFSET_ID)->value().toDouble();
  const double share = place - std::floor(place);
  const double leading = imageLength - share * (imageLength + inkLength);
  double shift = leading - start;
  if (horizontal && _cellsRightToLeft)
    shift = -shift;
  return horizontal ? QPointF(shift, 0) : QPointF(0, shift);
}

double TextGenerator::restPosition() const
{
  bool horizontal = false;
  double start = 0;
  double inkLength = 0;
  double imageLength = 0;
  if (!_scrollCourse(&horizontal, &start, &inkLength, &imageLength))
    return 0;
  return qBound(0.0, (imageLength - start) / (imageLength + inkLength), 1.0);
}

double TextGenerator::animationTime() const
{
  return qMax(0.0, time() - _animationStart);
}

void TextGenerator::_restartAnimation()
{
  _animationStart = time();
  _animationOver = false;
}

void TextGenerator::rewind()
{
  ShaderGenerator::rewind();
  _position = 0;
  _advancedAt = 0;
  _scrollRateInForce = _scrollRate();
  _animationStart = 0;
  _animationOver = false;
  if (Setting* position = settings()->find(POSITION_ID))
    position->notifyChanged();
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
      painter.fillPath(TextCells::outlineOf(layout.path, thickness), outlineColor);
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
  _advance();
  const bool moving = moves();

  // Qt draws the text again only when a setting changed what it looks like: while it only
  // moves, the graphics card places the same cells elsewhere.
  if (_stale)
  {
    _stale = false;
    // The text at rest: shown as it is while it does not move, and in the list of sources.
    const QImage image = drawnImage();
    if (moving)
      _buildCells();
    else
      _upload(image, &_texture, &_textureSize, false);
    _icon = image.scaled(MM::MAPPING_LIST_ICON_SIZE, MM::MAPPING_LIST_ICON_SIZE,
                         Qt::KeepAspectRatio, Qt::SmoothTransformation);
    emit iconChanged(getId());
  }

  if (moving)
    _renderCells();
  else
    ShaderGenerator::_render();
  QOpenGLContext::currentContext()->functions()->glBindTexture(GL_TEXTURE_2D, 0);
}

void TextGenerator::_upload(const QImage& image, GLuint* texture, QSize* size, bool smooth)
{
  QOpenGLFunctions* gl = QOpenGLContext::currentContext()->functions();
  if (!*texture)
    gl->glGenTextures(1, texture);
  gl->glActiveTexture(GL_TEXTURE0);
  gl->glBindTexture(GL_TEXTURE_2D, *texture);
  // The image of a still text is read at its own size: one pixel of it for each pixel drawn.
  // The cells of a text that moves are read between two pixels.
  const GLint filter = smooth ? GL_LINEAR : GL_NEAREST;
  gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
  gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
  gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  if (image.size() != *size)
  {
    gl->glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, image.width(), image.height(), 0,
                     GL_RGBA, GL_UNSIGNED_BYTE, image.constBits());
    *size = image.size();
  }
  else
  {
    gl->glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, image.width(), image.height(),
                        GL_RGBA, GL_UNSIGNED_BYTE, image.constBits());
  }
}

void TextGenerator::_buildCells()
{
  const int size = drawnSize();
  // Without animation, the whole text moves as one.
  const UnitKind kind = (!_animation().animated) ? WholeText : _unitKind();
  const Layout layout = _layout(size, kind);

  const QString style = settings()->find(STYLE_ID)->value().toString();
  const double outline = settings()->find(OUTLINE_WIDTH_ID)->value().toDouble() * size;
  TextCells::Look look;
  look.fill = drawsFill(style);
  look.color = settings()->find(COLOR_ID)->value().value<QColor>();
  // As in drawnImage(): with the fill, the outline is twice as thick, under the letters.
  look.outline = (drawsOutline(style) && outline > 0) ? (look.fill ? 2 * outline : outline) : 0.0;
  look.outlineColor = settings()->find(OUTLINE_COLOR_ID)->value().value<QColor>();
  look.smooth = settings()->find(SMOOTH_ID)->value().toBool();

  // A sheet as large as the graphics card accepts, and no larger than the largest image.
  GLint maxSide = 0;
  QOpenGLContext::currentContext()->functions()->glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxSide);
  _cells.build(layout.units, look, maxSide > 0 ? qMin(int(maxSide), int(MAX_SIZE)) : int(MAX_SIZE));
  _cellsLetterSize = size;
  _cellsRightToLeft = layout.rightToLeft;
  if (!_cells.sheet().isNull())
    _upload(_cells.sheet(), &_sheetTexture, &_sheetSize, true);
}

void TextGenerator::_renderCells()
{
  QOpenGLFunctions* gl = QOpenGLContext::currentContext()->functions();

  // The background. A transparent one takes the colour of the edges of the letters, as in
  // drawnImage(), so that no dark seam shows around them.
  QColor background = settings()->find(BACKGROUND_ID)->value().value<QColor>();
  if (background.alpha() == TRANSPARENT_ALPHA)
  {
    const QString style = settings()->find(STYLE_ID)->value().toString();
    const bool outlined = drawsOutline(style) && settings()->find(OUTLINE_WIDTH_ID)->value().toDouble() > 0;
    background = settings()->find(outlined ? OUTLINE_COLOR_ID : COLOR_ID)->value().value<QColor>();
    background.setAlpha(TRANSPARENT_ALPHA);
  }
  gl->glClearColor(background.redF(), background.greenF(), background.blueF(), background.alphaF());
  gl->glClear(GL_COLOR_BUFFER_BIT);

  const TextAnimation::Animation animation = _animation();
  const int count = _cells.unitCount();
  const double now = animationTime();
  // Known once this image is drawn: the last one shows the text where it stays.
  _animationOver = TextAnimation::isOver(animation, count, now);

  CellResources* resources = currentCellResources();
  if (!resources || !resources->program || !resources->vertices->isCreated() ||
      _cells.tiles().isEmpty() || !_sheetTexture || _sheetSize.isEmpty())
    return;

  QList<TextAnimation::Pose> poses;
  poses.reserve(count);
  for (int i = 0; i < count; i++)
    poses << TextAnimation::poseAt(animation, i, count, now);

  // Two triangles for each tile, placed where its unit stands now. A place in the image, in
  // pixels and y down, becomes one of the target, from (-1, -1) at the bottom left to (1, 1).
  const QPointF scroll = scrollShift();
  const double width = getWidth();
  const double height = getHeight();
  QList<GLfloat> vertices;
  vertices.reserve(_cells.tiles().size() * VERTICES_PER_TILE * CELL_VERTEX_SIZE);
  for (const TextCells::Tile& tile : _cells.tiles())
  {
    const TextAnimation::Pose& pose = poses.at(tile.unit);
    if (pose.opacity <= 0 || pose.scale <= 0)
      continue;
    const QPointF centre = _cells.centreOf(tile.unit);
    const QPointF move = pose.shift * _cellsLetterSize + scroll;
    const double angle = qDegreesToRadians(pose.rotation);
    const double cosine = std::cos(angle);
    const double sine = std::sin(angle);
    auto addVertex = [&](const QPointF& place, const QPointF& sheet) {
      // Grown and turned around the centre of its unit, then moved.
      const QPointF fromCentre = (place - centre) * pose.scale;
      const QPointF moved(centre.x() + fromCentre.x() * cosine - fromCentre.y() * sine + move.x(),
                          centre.y() + fromCentre.x() * sine + fromCentre.y() * cosine + move.y());
      vertices << GLfloat(2.0 * moved.x() / width - 1.0) << GLfloat(1.0 - 2.0 * moved.y() / height)
               << GLfloat(sheet.x() / _sheetSize.width()) << GLfloat(sheet.y() / _sheetSize.height())
               << GLfloat(pose.opacity);
    };
    addVertex(tile.place.topLeft(), tile.sheet.topLeft());
    addVertex(tile.place.topRight(), tile.sheet.topRight());
    addVertex(tile.place.bottomRight(), tile.sheet.bottomRight());
    addVertex(tile.place.topLeft(), tile.sheet.topLeft());
    addVertex(tile.place.bottomRight(), tile.sheet.bottomRight());
    addVertex(tile.place.bottomLeft(), tile.sheet.bottomLeft());
  }
  if (vertices.isEmpty())
    return;

  // Each tile covers what is under it by its opacity; the image keeps colours that are not
  // premultiplied, and the opacity of all that was placed.
  GLint sourceColor = GL_ONE;
  GLint targetColor = GL_ZERO;
  GLint sourceAlpha = GL_ONE;
  GLint targetAlpha = GL_ZERO;
  gl->glGetIntegerv(GL_BLEND_SRC_RGB, &sourceColor);
  gl->glGetIntegerv(GL_BLEND_DST_RGB, &targetColor);
  gl->glGetIntegerv(GL_BLEND_SRC_ALPHA, &sourceAlpha);
  gl->glGetIntegerv(GL_BLEND_DST_ALPHA, &targetAlpha);
  gl->glEnable(GL_BLEND);
  gl->glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

  QOpenGLShaderProgram* program = resources->program;
  program->bind();
  gl->glActiveTexture(GL_TEXTURE0);
  gl->glBindTexture(GL_TEXTURE_2D, _sheetTexture);
  program->setUniformValue("sheet", 0);

  const int stride = CELL_VERTEX_SIZE * int(sizeof(GLfloat));
  resources->vertices->bind();
  resources->vertices->allocate(vertices.constData(), int(vertices.size() * sizeof(GLfloat)));
  program->enableAttributeArray(CELL_POSITION_LOCATION);
  program->enableAttributeArray(CELL_SHEET_COORD_LOCATION);
  program->enableAttributeArray(CELL_OPACITY_LOCATION);
  program->setAttributeBuffer(CELL_POSITION_LOCATION, GL_FLOAT, 0, CELL_POSITION_SIZE, stride);
  program->setAttributeBuffer(CELL_SHEET_COORD_LOCATION, GL_FLOAT, CELL_POSITION_SIZE * int(sizeof(GLfloat)),
                              CELL_SHEET_COORD_SIZE, stride);
  program->setAttributeBuffer(CELL_OPACITY_LOCATION, GL_FLOAT,
                              (CELL_POSITION_SIZE + CELL_SHEET_COORD_SIZE) * int(sizeof(GLfloat)),
                              CELL_OPACITY_SIZE, stride);
  gl->glDrawArrays(GL_TRIANGLES, 0, int(vertices.size() / CELL_VERTEX_SIZE));
  program->disableAttributeArray(CELL_POSITION_LOCATION);
  program->disableAttributeArray(CELL_SHEET_COORD_LOCATION);
  program->disableAttributeArray(CELL_OPACITY_LOCATION);
  resources->vertices->release();
  program->release();

  gl->glDisable(GL_BLEND);
  gl->glBlendFuncSeparate(GLenum(sourceColor), GLenum(targetColor), GLenum(sourceAlpha), GLenum(targetAlpha));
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
