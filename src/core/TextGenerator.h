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
  /// colours not premultiplied by their opacity.
  QImage drawnImage() const;

protected:
  /// Lays the text out, draws it, sends it to the graphics card and copies it into the image
  /// of the generator.
  void _render() override;

  /// Copies the texture of the text.
  QString _fragmentShader() const override;
  QString _extraUniforms() const override;
  void _setExtraUniforms(QOpenGLShaderProgram* program) override;

private:
  /// A text laid out at a size: its outline, and the text of each line.
  struct Layout
  {
    QPainterPath path;
    QStringList lines;
    /// Height of all the lines, and width of the widest, in pixels.
    double height = 0;
    double width = 0;
  };

  /// Returns the font drawn, at a size in pixels.
  QFont _font(int pixelSize) const;

  /// Lays the text out at a size, within the width of the image, and places it in its height.
  Layout _layout(int pixelSize) const;

  /// Copies an image into the texture of the text, made on first use.
  void _upload(const QImage& image);

  /// Warns once in the console when the font chosen is missing.
  void _warnIfFontIsMissing() const;

  /// The texture holding the image drawn by Qt, and its size.
  GLuint _texture;
  QSize _textureSize;

  QImage _icon;

  /// The missing family warned about last, so as to warn once.
  mutable QString _warnedFamily;
};

} // namespace mmp

#endif /* TEXT_GENERATOR_H_ */
