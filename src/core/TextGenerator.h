/*
 * TextGenerator.h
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

#ifndef TEXT_GENERATOR_H_
#define TEXT_GENERATOR_H_

#include <QFont>
#include <QImage>
#include <QPainterPath>
#include <QStringList>

#include "Generator.h"
#include "TextAnimation.h"
#include "TextCells.h"

namespace mmp {

/**
 * A text of one or several lines, drawn on a transparent background: its font, its size, its
 * layout and its rendering are settings.
 *
 * Qt lays the text out and draws it in an image on the processor, once each time a setting
 * changes; the graphics card then copies it into the image of the generator, with a shader. The size of the
 * letters is counted in pixels of that image, as in MadMapper: an input shape may show a part
 * of it, and a larger resolution keeps the letters sharp on a large shape.
 *
 * The fonts shipped with MapMap come first in the menu, then those of the computer. A font that
 * the computer does not have is drawn with DEFAULT_FONT, and its name is kept in the project, so
 * that the text comes back as it was once the font is installed.
 *
 * A text may move in two ways, together or not. Scrolling takes the whole text along a course
 * that loops: it leaves the image by one side and comes back by the other. An animation brings
 * the text letter by letter, word by word, line by line or at once (see TextAnimation), holds
 * it, and may take it away. A text that moves is still drawn only when a setting changes: its
 * letters are kept in cells (see TextCells) that the graphics card places again at each frame.
 * Once it has arrived and does not scroll, nothing is drawn any more.
 */
class TextGenerator : public ShaderGenerator
{
  Q_OBJECT

public:
  /// The font of a new text, shipped with MapMap, and the one drawn when a font is missing.
  static const QString DEFAULT_FONT;

  /// The text of a new generator.
  static const QString DEFAULT_TEXT;

  /// The size of the letters of a new text, in pixels of its image.
  static const int DEFAULT_SIZE_PIXELS = 128;

  /// The parts of a text that an animation brings one after the other.
  enum UnitKind {
    /// What a reader sees as one letter, its accents included.
    LetterUnits,
    /// What stands between two spaces.
    WordUnits,
    /// The lines, after the wrapping.
    LineUnits,
    /// All the text at once.
    WholeText
  };

  Q_INVOKABLE TextGenerator(int id = NULL_UID);
  ~TextGenerator() override;

  /// Returns its type in project files.
  QString typeName() const override;

  QString generatorName() const override { return tr("Text"); }

  /// Returns a small copy of the image, made each time it is drawn.
  QIcon getIcon() const override;

  /// Returns the text, as typed.
  QString text() const;

  /// Returns the families of the fonts shipped with MapMap, loaded at the first call.
  static QStringList shippedFamilies();

  /// Returns the family drawn: the one chosen, or DEFAULT_FONT when the computer lacks it.
  QString drawnFamily() const;

  /// Returns the size of the letters drawn, in pixels of the image: the setting size, or the
  /// largest that fits the image while Fit is on.
  int drawnSize() const;

  /// Returns the text of each line once laid out, after the line breaks of the text and those
  /// that the wrapping adds, in order.
  QStringList laidOutLines() const;

  /// Draws the text in an image of the size of the generator, as the graphics card will show it:
  /// colours not premultiplied by their opacity. A text that moves is drawn at rest: where it
  /// stands before it scrolls, all its letters arrived.
  QImage drawnImage() const;

  /// Returns the characters of each part that the animation brings, in the order they come:
  /// letters, words or lines, as the setting animation_unit says. Spaces are no part.
  QStringList laidOutUnits() const;

  /// Returns true when the text scrolls or has an animation: it is then drawn from cells.
  bool moves() const;

  /// True while the text scrolls by itself or its animation is not over.
  bool isAnimated() const override;

  /// Returns the place of the text in its scrolling course, from 0, just outside the image on
  /// the side it enters by, to 1, when it has just left by the other side. It counts what the
  /// scrolling covered until now, even when no frame was drawn since.
  double position() const;

  /// Moves the text to a place of its course; it goes on from there when it scrolls.
  void setPosition(double position);

  /// Returns how far the scrolling moves the text from where it is laid out, in pixels of the
  /// image, y down: the position and the offset, along the direction of the scrolling. Known
  /// once the text has been drawn.
  QPointF scrollShift() const;

  /// Returns the position at which the scrolling leaves the text where it is laid out: 0.5 for
  /// a centred text. Known once the text has been drawn; 0 while it does not scroll.
  double restPosition() const;

  /// Returns the seconds played since the animation started.
  double animationTime() const;

  /// Returns the id of the preset that the settings of the animation match: none when the text
  /// does not move, custom when they match no preset.
  QString animationPreset() const;

  /// Takes the scrolling back to its start and starts the animation again.
  void rewind() override;

protected:
  /// Lays the text out, draws it, sends it to the graphics card and copies it into the image
  /// of the generator.
  void _render() override;

  /// Copies the texture of the text.
  QString _fragmentShader() const override;
  QString _extraUniforms() const override;
  void _setExtraUniforms(QOpenGLShaderProgram* program) override;

private:
  /// A text laid out at a size: its outline, the text of each line, and its parts.
  struct Layout
  {
    QPainterPath path;
    QStringList lines;
    /// Height of all the lines, and width of the widest, in pixels.
    double height = 0;
    double width = 0;
    /// The parts asked for, in the order they are read.
    QList<TextUnit> units;
    /// True when the text is read from the right.
    bool rightToLeft = false;
  };

  /// Returns the font drawn, at a size in pixels.
  QFont _font(int pixelSize) const;

  /// Lays the text out at a size, within the width of the image, places it in its height and
  /// cuts it into parts of a kind.
  Layout _layout(int pixelSize, UnitKind kind = WholeText) const;

  /// Returns the parts that the animation brings, as the setting animation_unit says.
  UnitKind _unitKind() const;

  /// Returns the animation, as the settings say.
  TextAnimation::Animation _animation() const;

  /// Returns, and sets, the settings that a preset of the animation sets.
  QVariantList _presetValues() const;
  void _setPresetValues(const QVariantList& values);

  /// Applies a preset of the animation. The custom one brings back the last animation of the
  /// user's own.
  void _selectPreset(const QString& id);

  /// Shows the preset that the settings of the animation match, and remembers them when they
  /// are custom.
  void _followPreset();

  /// Returns the speed of the scrolling as the settings say, in courses per second: negative
  /// when reversed, 0 when the text does not scroll.
  double _scrollRate() const;

  /// Gives the course of the scrolling along its axis, counted in the direction it goes: where
  /// the side of the text that enters first stands at rest, the length of the text and that of
  /// the image. Returns false when the text does not scroll.
  bool _scrollCourse(bool* horizontal, double* start, double* inkLength, double* imageLength) const;

  /// Moves the position by what the scrolling covered since the last call.
  void _advance();

  /// Starts the animation again from now.
  void _restartAnimation();

  /// Copies an image into a texture, made on first use; smooth tells whether the graphics
  /// card may read between two pixels of it.
  void _upload(const QImage& image, GLuint* texture, QSize* size, bool smooth);

  /// Cuts the text into cells and sends their sheet to the graphics card.
  void _buildCells();

  /// Clears the image to the background and places each cell where its unit stands now.
  void _renderCells();

  /// Warns once in the console when the font chosen is missing.
  void _warnIfFontIsMissing() const;

  /// The texture holding the image drawn by Qt, and its size.
  GLuint _texture;
  QSize _textureSize;

  /// The cells of a text that moves, and the texture holding their sheet.
  TextCells _cells;
  GLuint _sheetTexture;
  QSize _sheetSize;
  /// The size of the letters of the cells, in pixels, and their direction of reading.
  int _cellsLetterSize;
  bool _cellsRightToLeft;

  /// True when a setting changed what the text looks like since it was drawn by Qt.
  bool _stale;

  /// The place in the scrolling course, from 0 to 1, the time it was moved last, and the
  /// speed in force since then, in courses per second.
  double _position;
  double _advancedAt;
  double _scrollRateInForce;

  /// The time at which the animation started, and whether a frame was drawn after its end.
  double _animationStart;
  bool _animationOver;

  /// Set while a preset is applied, and the last animation of the user's own (empty when none).
  bool _applyingPreset;
  QVariantList _customAnimation;

  QImage _icon;

  /// The missing family warned about last, so as to warn once.
  mutable QString _warnedFamily;
};

} // namespace mmp

#endif /* TEXT_GENERATOR_H_ */
