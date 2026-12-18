/*
 * IsfGenerator.h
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

#ifndef ISFGENERATOR_H_
#define ISFGENERATOR_H_

#include <functional>

#include <QImage>
#include <QSharedPointer>
#include <QVector>

#include "Generator.h"
#include "IsfShader.h"
#include "PassImages.h"

namespace mmp {

/**
 * A generator drawn by a shader read from an ISF file (see IsfShader).
 *
 * Its type in project files is the identifier of the shader, as
 * "mapmap.shaders:checker.fs", written with a hash of the file, so that a project opened
 * with another version of the file says so. Each input of the shader is a setting; the
 * shader also receives TIME, TIMEDELTA, RENDERSIZE, FRAMEINDEX and DATE, and the value
 * of each of its time bases and animators, which MapMap advances at each frame.
 *
 * A shader of several passes draws them in order, at each frame, with PASSINDEX the
 * number of the pass and RENDERSIZE the size of the image it draws; each pass reads the
 * images of the others by their names (see PassImages). When the last pass draws into one
 * of them, that image is the image of the generator.
 *
 * A class that needs more than the file can say, such as presets that set several
 * settings at once, derives from this one and adds its settings in C++.
 */
class IsfGenerator : public ShaderGenerator
{
  Q_OBJECT

public:
  /// The shader shared by the generators of a kind.
  typedef QSharedPointer<const IsfShader> ShaderPtr;

  /// Called with the settings and the name of each input before its setting is declared,
  /// so that a derived class can declare its own settings before it.
  typedef std::function<void(SettingGroup* root, const QString& inputName)> InputHook;

  /// Makes a generator of a shader that IsfShader::isValid().
  IsfGenerator(const ShaderPtr& shader, uid id = NULL_UID, const InputHook& beforeInput = InputHook());

  ~IsfGenerator() override;

  /// Returns the identifier of the shader.
  QString typeName() const override { return _shader->id(); }

  QString generatorName() const override { return _shader->name(); }

  /// Animated while the shader reads the time or keeps images, or a time base or an
  /// animator has a speed.
  bool isAnimated() const override;

  /// Returns a small copy of the image, made after a setting changed.
  QIcon getIcon() const override;

  /// Draws the image if due, then copies it for the icon when a setting changed.
  void update() override;

  /// Sets the time, the time bases and the animators back to 0.
  void rewind() override;

  /// Reads the settings, the points included; warns when the project was saved with
  /// another version of the shader file.
  void read(const QJsonObject& obj) override;

  /// Writes the settings, the points included, and the hash of the shader file.
  void write(QJsonObject& obj) override;

  /// Returns the shader.
  const IsfShader& shader() const { return *_shader; }

  /// Returns the value that the generator of the given name gives the shader, or 0 when
  /// there is none.
  double generatorValue(const QString& name) const;

protected:
  /// Returns the factor by which the speed of the generator of the given name is
  /// multiplied: 1, unless a derived class makes the speed depend on other settings. It
  /// then calls _advanceGenerators() when they change.
  virtual double _rateFactor(const QString& generatorName) const { return 1.0; }

  /// Advances every generator to now at the speed it had, then gives it the speed of now,
  /// so that a change of speed never makes it jump.
  void _advanceGenerators();

  QStringList _reservedKeys() const override;
  QString _programKey() const override;
  QString _fragmentShader() const override;
  QString _extraUniforms() const override;
  void _setExtraUniforms(QOpenGLShaderProgram* program) override;

  /// Draws the passes, or the single pass as any shader generator.
  void _render() override;

private:
  /// The state of a generator: the value of a time base or the phase of an animator, when
  /// it was last advanced, and its rate since, in units or cycles per second.
  struct GeneratorState
  {
    double value = 0;
    Phase phase;
    double time = 0;
    double rate = 0;
  };

  /// Returns the rate of a generator now, in units or cycles per second, reversed if it
  /// says so.
  double _rateOf(const IsfShader::Generator& generator) const;

  /// Advances a generator to now at the rate it had, and takes the rate of now.
  void _advanceGenerator(int index);

  /// Returns the value of a generator for the shader.
  double _valueOf(int index) const;

  /// Copies a small mipmap level of the image for the icon.
  void _captureIcon();

  /// Returns the formats of the images of the passes now, for an image of the generator of
  /// the size given.
  QVector<PassImages::Format> _passFormats(const QSize& imageSize) const;

  /// Draws the passes into their images, the image of the generator being the target bound.
  void _renderPasses();

  ShaderPtr _shader;
  QVector<GeneratorState> _generators;

  /// The images the passes draw into and read.
  PassImages _passImages;

  /// True once a failure to draw the passes was written to the log.
  bool _warnedAboutPasses;

  /// The time of the last drawing, for TIMEDELTA.
  double _lastRenderTime;

  /// True when a setting changed since the icon was made.
  bool _iconDue;
  QImage _icon;
};

} // namespace mmp

#endif /* ISFGENERATOR_H_ */
