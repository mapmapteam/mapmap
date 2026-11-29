/*
 * IsfGenerator.h
 *
 * (c) 2026 MapMap contributors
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

#include <QImage>
#include <QSharedPointer>
#include <QVector>

#include "Generator.h"
#include "IsfShader.h"

namespace mmp {

/**
 * A generator drawn by a shader read from an ISF file (see IsfShader).
 *
 * Its type in project files is the identifier of the shader, as
 * "mapmap.shaders:checker.fs", written with a hash of the file, so that a project opened
 * with another version of the file says so. Each input of the shader is a setting; the
 * shader also receives TIME, TIMEDELTA, RENDERSIZE, FRAMEINDEX and DATE, and the value
 * of each time_base generator, which MapMap advances at each frame.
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

  /// Makes a generator of a shader that IsfShader::isValid().
  IsfGenerator(const ShaderPtr& shader, uid id = NULL_UID);

  /// Returns the identifier of the shader.
  QString typeName() const override { return _shader->id(); }

  QString generatorName() const override { return _shader->name(); }

  /// Animated while the shader reads the time, or a time base has a speed.
  bool isAnimated() const override;

  /// Returns a small copy of the image, made after a setting changed.
  QIcon getIcon() const override;

  /// Draws the image if due, then copies it for the icon when a setting changed.
  void update() override;

  /// Sets the time and the time bases back to 0.
  void rewind() override;

  /// Reads the settings, the points included; warns when the project was saved with
  /// another version of the shader file.
  void read(const QJsonObject& obj) override;

  /// Writes the settings, the points included, and the hash of the shader file.
  void write(QJsonObject& obj) override;

  /// Returns the shader.
  const IsfShader& shader() const { return *_shader; }

  /// Returns the value of the time base of the given name, or 0 when there is none.
  double timeBaseValue(const QString& name) const;

protected:
  QStringList _reservedKeys() const override;
  QString _programKey() const override;
  QString _fragmentShader() const override;
  QString _extraUniforms() const override;
  void _setExtraUniforms(QOpenGLShaderProgram* program) override;

private:
  /// The state of a time base: its value, when it was last advanced, and its rate since.
  struct TimeBaseState
  {
    double value = 0;
    double time = 0;
    double rate = 0;
  };

  /// Returns the speed of a time base now, reversed if it says so.
  double _timeBaseRate(const IsfShader::TimeBase& timeBase) const;

  /// Advances a time base to now at the rate it had, and takes the rate of now.
  void _advanceTimeBase(int index);

  /// Copies a small mipmap level of the image for the icon.
  void _captureIcon();

  ShaderPtr _shader;
  QVector<TimeBaseState> _timeBases;

  /// The time of the last drawing, for TIMEDELTA.
  double _lastRenderTime;

  /// True when a setting changed since the icon was made.
  bool _iconDue;
  QImage _icon;
};

} // namespace mmp

#endif /* ISFGENERATOR_H_ */
