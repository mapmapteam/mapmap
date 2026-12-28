/*
 * Generator.h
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


#ifndef GENERATOR_H_
#define GENERATOR_H_

#include <QElapsedTimer>
#include <QStringList>

#include "FrameStats.h"
#include "IntermediateImage.h"
#include "Source.h"

class QOpenGLShaderProgram;

namespace mmp {

/**
 * A source that computes its image on the graphics card, in an intermediate image,
 * instead of reading a file.
 *
 * The image is drawn by the first view that paints a frame and only read by the
 * others (see FrameCounter): when a setting changes, and once per frame while an
 * animated generator plays.
 *
 * Its size is chosen among square presets or typed. The image of a generator that draws
 * patterns, such as a checkerboard or a text, has a width and a height, linked to keep their
 * proportions or not (RectangularImage). That of one that draws a space with no edges of its
 * own, such as a gradient or a noise, stays square, with one side: the setting resolution
 * (SquareImage). In MadMapper, the first are "generators" and the second "materials".
 */
class Generator : public Texture
{
  Q_OBJECT

public:
  /// Side of a new generator's image, in pixels.
  static const int DEFAULT_SIZE = 1024;

  /// Largest side of the image, in pixels: about 180 MB of graphics memory with its second
  /// image and its mipmaps. A graphics card that accepts less draws a smaller image.
  static const int MAX_SIZE = 4096;

  /// Id of the resolution that matches no preset.
  static const QString CUSTOM_RESOLUTION;

  /// Whether the image may have a width and a height of its own.
  enum ImageShape {
    /// One side, the setting resolution.
    SquareImage,
    /// A width and a height, the settings width and height, and the link between them.
    RectangularImage
  };

  /// Frees the textures of the image once a context is current (see orphanTexture()).
  virtual ~Generator();

  /// Returns the translated name of the kind of generator, such as "Checker".
  virtual QString generatorName() const = 0;

  /// Whether the image changes with time; a still generator draws only when a setting changes.
  virtual bool isAnimated() const { return false; }

  virtual int getWidth() const { return _width; }
  virtual int getHeight() const { return _height; }

  /// Returns whether the image may be rectangular.
  ImageShape imageShape() const { return _shape; }

  /// Returns the width of the image, in pixels: its side when it is square.
  int resolution() const { return _width; }

  /// Makes the image a square of the given side, kept within 1 and MAX_SIZE.
  void setResolution(int size);

  /// Sets the width and the height of the image, each kept within 1 and MAX_SIZE; a square
  /// image takes the width for both. Changes the size whether they are linked or not.
  void setImageSize(int width, int height);

  /// Returns true while the width and the height keep their proportions when one changes.
  bool isSizeLinked() const { return _linked; }

  /// Links or unlinks the width and the height; linked, they keep the proportions of now.
  void setSizeLinked(bool linked);

  /// Returns the id of the preset that the size matches, or CUSTOM_RESOLUTION.
  QString resolutionPreset() const;

  /// Reads the settings; a size read that matches no preset is the one Custom brings back.
  /// The width and the height are linked when they are equal.
  virtual void read(const QJsonObject& obj);

  /// A generator has no image on the processor.
  virtual const uchar* getBits() { return nullptr; }
  virtual bool bitsHaveChanged() const { return false; }

  /// The image is drawn by OpenGL, from the bottom row up.
  virtual bool isBottomUp() const { return true; }

  /// True when the image must be drawn again: a setting changed, or it is animated and plays.
  virtual bool needsRedraw() const { return _changed || (isAnimated() && isPlaying()); }

  /// Draws the image, if it is due, in the current OpenGL context.
  virtual void update();

  /// Binds the last image drawn (see IntermediateImage::bind()).
  virtual void bind();

  /// Sets the time back to 0.
  virtual void rewind();

  /// Returns the time the generator has played, in seconds.
  double time() const;

  /// Returns how many times the image was drawn.
  int renderCount() const { return _renderCount; }

  /// Returns the timing of the drawings of the image (see FrameStats).
  FrameStats* frameStats() { return &_frameStats; }

signals:
  /// Emitted when the size of the image changed, so that shapes fitting the old size can follow.
  void sizeChanged(int sourceId, int oldWidth, int oldHeight, int newWidth, int newHeight);

protected:
  /// Declares the settings of the size, a square of defaultSize by default, and its presets.
  Generator(uid id, int defaultSize = DEFAULT_SIZE, ImageShape shape = SquareImage);

  /// The height of projects written before the image of a square generator had one side is
  /// not kept.
  QStringList _reservedKeys() const override;

  /// Draws the image, with the intermediate image as the target (see IntermediateImage::render()).
  virtual void _render() = 0;

  /// Has the image drawn again at the next frame, even while the generator is paused.
  void _requestRedraw() { _changed = true; }

  virtual void _doPlay();
  virtual void _doPause();

private:
  /// Declares the settings width, height and resolution_linked of a rectangular image.
  void _declareRectangularSize(SettingGroup* root);

  /// Declares the menu of the usual sizes, on a row of the panel.
  void _declarePreset(SettingGroup* root, ImageShape shape, const QString& rowId);

  /// Applies a preset; CUSTOM_RESOLUTION brings back the last size of the user's own,
  /// or keeps the current one when there is none.
  void _selectResolution(const QString& id);

  /// Shows the preset that the size matches, and remembers it when it is custom.
  void _followResolution();

  /// Sets the width, or the height, typed: while linked, the other follows the proportions.
  void _setWidth(int width);
  void _setHeight(int height);

  ImageShape _shape;
  int _width;
  int _height;

  /// True while the width and the height keep their proportions, height / width.
  bool _linked;
  double _linkedRatio;

  /// True while a project is read: the link does not apply to the values read.
  bool _reading;

  /// The preset shown, and the last size of the user's own (0 when none).
  QString _resolutionId;
  QSize _customSize;
  bool _applyingPreset;

  /// True when a setting changed since the image was drawn.
  bool _changed;

  /// The frame in which the image was drawn last.
  quint64 _renderedFrame;
  int _renderCount;

  IntermediateImage _image;
  FrameStats _frameStats;

  /// The time played before the last pause, and the time since the last play.
  double _playedSeconds;
  QElapsedTimer _playTimer;
};

/**
 * A generator drawn by a fragment shader written as in the ISF format: the shader reads
 * isf_FragNormCoord (from (0, 0) at the bottom left to (1, 1) at the top right), TIME
 * (seconds) and RENDERSIZE (pixels), and each setting named as a shader input as a
 * uniform of the same name: a float for a Number, an int for an Integer, a bool for a
 * Boolean, a vec4 for a Color. A shader written this way becomes an ISF file by giving
 * it the ISF header that describes its inputs.
 */
class ShaderGenerator : public Generator
{
  Q_OBJECT

protected:
  /// Creates a generator whose image is a square of defaultSize by default.
  ShaderGenerator(uid id, int defaultSize = DEFAULT_SIZE, ImageShape shape = SquareImage);

  /// Returns the body of the fragment shader, in GLSL 1.20, without the uniforms of its inputs.
  virtual QString _fragmentShader() const = 0;

  /// Makes the setting at id an input of the shader; call once the setting is declared.
  void _addShaderInput(const QString& id);

  /// Sets uniforms of the shader other than its inputs; called before each drawing.
  virtual void _setExtraUniforms(QOpenGLShaderProgram* program) { Q_UNUSED(program); }

  /// Returns the declarations of uniforms other than its inputs, added to the shader.
  virtual QString _extraUniforms() const { return QString(); }

  /// Returns what identifies the program of this kind of generator among the programs
  /// built: the class name, by default. Generators of one class that draw different
  /// shaders return different keys.
  virtual QString _programKey() const;

  /// Draws the image: binds the program, sets its uniforms and covers the target.
  virtual void _render();

  /// Returns the program of this kind of generator for the current context, built on first
  /// use; null when its shader does not build.
  QOpenGLShaderProgram* _program();

  /// Sets TIME, RENDERSIZE as the size of the image, the inputs and the other uniforms
  /// (see _setExtraUniforms()) of the program bound.
  void _setUniforms(QOpenGLShaderProgram* program);

  /// Covers the target bound with two triangles drawn by the program bound.
  void _drawFullTarget(QOpenGLShaderProgram* program);

  /// Covers the target bound with the texture bound to unit 0, as it is.
  void _drawCopy();

private:
  QStringList _shaderInputs;
};

} // namespace mmp

#endif /* GENERATOR_H_ */
