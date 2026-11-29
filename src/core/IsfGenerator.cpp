/*
 * IsfGenerator.cpp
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

#include "IsfGenerator.h"

#include <QDateTime>
#include <QJsonArray>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QOpenGLShaderProgram>
#include <QPixmap>
#include <QVector4D>

#include <cmath>
#include <cstring>

namespace mmp {

namespace {

/// Key of the hash of the shader file in project files.
const char* const SHADER_HASH_KEY = "shader_hash";

/// Smallest side of the copy of the image made for the icon, in pixels: twice the icon,
/// for screens of high density.
const int ICON_SOURCE_SIDE = 2 * MM::MAPPING_LIST_ICON_SIZE;

/// Seconds in a minute, in an hour.
const int SECONDS_PER_MINUTE = 60;
const int SECONDS_PER_HOUR = 3600;

/// Milliseconds in a second.
const double MS_PER_SECOND = 1000.0;

/// The values ISF gives every shader, besides TIME and RENDERSIZE (see ShaderGenerator).
const char* const ISF_UNIFORMS =
  "uniform float TIMEDELTA;\n"
  "uniform int FRAMEINDEX;\n"
  "uniform vec4 DATE;\n";

/// Returns the GLSL type of the uniform of an input.
QString glslTypeOf(IsfShader::InputType type)
{
  switch (type) {
  case IsfShader::Float:   return QStringLiteral("float");
  case IsfShader::Long:    return QStringLiteral("int");
  case IsfShader::Bool:    return QStringLiteral("bool");
  case IsfShader::Color:   return QStringLiteral("vec4");
  case IsfShader::Point2D: return QStringLiteral("vec2");
  case IsfShader::Event:   return QStringLiteral("bool");
  }
  return QString();
}

} // namespace

IsfGenerator::IsfGenerator(const ShaderPtr& shader, uid id, const InputHook& beforeInput)
  : ShaderGenerator(id),
    _shader(shader),
    _lastRenderTime(0),
    _iconDue(true)
{
  SettingGroup* root = settings();
  int order = 0;
  for (const IsfShader::Group& group : _shader->groups())
    root->describeDisplayGroup(group.id, group.label, order++, false);
  for (const IsfShader::Input& input : _shader->inputs())
  {
    // Points have no text form: this class reads and writes them (see read()).
    if (beforeInput)
      beforeInput(root, input.name);
    SettingInfo info = input.setting;
    if (input.type == IsfShader::Point2D)
      info.notStored();
    root->addSetting(info);
  }

  _generators.resize(int(_shader->generators().size()));
  for (int i = 0; i < _generators.size(); i++)
    _generators[i].rate = _rateOf(_shader->generators().at(i));

  connect(this, &Element::settingChanged, this, [this](uid, const QString& path) {
    _iconDue = true;
    // A generator keeps the value it reached when its speed or direction changes.
    for (int i = 0; i < _generators.size(); i++)
    {
      const IsfShader::Generator& generator = _shader->generators().at(i);
      if (generator.rate.toString() == path || generator.reverse.toString() == path)
        _advanceGenerator(i);
    }
  });
}

bool IsfGenerator::isAnimated() const
{
  if (_shader->readsTime())
    return true;
  for (const IsfShader::Generator& generator : _shader->generators())
    if (_rateOf(generator) != 0)
      return true;
  return false;
}

double IsfGenerator::_rateOf(const IsfShader::Generator& generator) const
{
  // A parameter is a value, or the name of an input.
  auto valueOf = [this](const QVariant& parameter) -> QVariant {
    if (parameter.typeId() == QMetaType::QString)
    {
      const Setting* setting = settings()->find(parameter.toString());
      return setting ? setting->effectiveValue() : QVariant();
    }
    return parameter;
  };
  const double given = valueOf(generator.rate).toDouble();
  double rate = given;
  switch (generator.rateUnit) {
  case IsfShader::CyclesPerSecond: rate = given; break;
  // A period of 0 would be infinitely fast: it stops instead.
  case IsfShader::SecondsPerCycle: rate = given > 0 ? 1.0 / given : 0.0; break;
  case IsfShader::CyclesPerMinute: rate = given / SECONDS_PER_MINUTE; break;
  }
  return valueOf(generator.reverse).toBool() ? -rate : rate;
}

void IsfGenerator::_advanceGenerator(int index)
{
  GeneratorState& state = _generators[index];
  const double now = time();
  const double advance = (now - state.time) * state.rate;
  if (_shader->generators().at(index).type == IsfShader::Animator)
    state.phase.advance(advance);
  else
    state.value += advance;
  state.time = now;
  state.rate = _rateOf(_shader->generators().at(index));
}

double IsfGenerator::_valueOf(int index) const
{
  const GeneratorState& state = _generators.at(index);
  const IsfShader::Generator& generator = _shader->generators().at(index);
  return generator.type == IsfShader::Animator ? state.phase.wave(generator.shape) : state.value;
}

double IsfGenerator::generatorValue(const QString& name) const
{
  for (int i = 0; i < _generators.size(); i++)
    if (_shader->generators().at(i).name == name)
      return _valueOf(i);
  return 0;
}

void IsfGenerator::rewind()
{
  ShaderGenerator::rewind();
  _lastRenderTime = 0;
  for (int i = 0; i < _generators.size(); i++)
  {
    _generators[i] = GeneratorState();
    _generators[i].rate = _rateOf(_shader->generators().at(i));
  }
}

QString IsfGenerator::_programKey() const
{
  // Two versions of a file, such as one edited while MapMap runs, are two programs.
  return _shader->id() + QLatin1Char('#') + _shader->hash();
}

QString IsfGenerator::_fragmentShader() const
{
  return _shader->code();
}

QString IsfGenerator::_extraUniforms() const
{
  QString uniforms = QString::fromLatin1(ISF_UNIFORMS);
  for (const IsfShader::Input& input : _shader->inputs())
    uniforms += QStringLiteral("uniform %1 %2;\n").arg(glslTypeOf(input.type), input.name);
  for (const IsfShader::Generator& generator : _shader->generators())
    uniforms += QStringLiteral("uniform float %1;\n").arg(generator.name);
  // Generators of other types stay at 0.
  for (const QString& name : _shader->ignoredGenerators())
    uniforms += QStringLiteral("const float %1 = 0.0;\n").arg(name);
  return uniforms;
}

void IsfGenerator::_setExtraUniforms(QOpenGLShaderProgram* program)
{
  const double now = time();
  program->setUniformValue("TIMEDELTA", GLfloat(now - _lastRenderTime));
  program->setUniformValue("FRAMEINDEX", GLint(renderCount()));
  _lastRenderTime = now;

  // Year, month, day, and seconds since midnight, as ISF says.
  const QDateTime date = QDateTime::currentDateTime();
  const QTime clock = date.time();
  program->setUniformValue("DATE", QVector4D(float(date.date().year()), float(date.date().month()),
                                             float(date.date().day()),
                                             float(clock.hour() * SECONDS_PER_HOUR + clock.minute() * SECONDS_PER_MINUTE
                                                   + clock.second() + clock.msec() / MS_PER_SECOND)));

  QStringList firedEvents;
  for (const IsfShader::Input& input : _shader->inputs())
  {
    const Setting* setting = settings()->find(input.name);
    if (!setting)
      continue;
    const QVariant value = setting->effectiveValue();
    const QByteArray name = input.name.toLatin1();
    switch (input.type) {
    case IsfShader::Float:
      program->setUniformValue(name.constData(), GLfloat(value.toDouble()));
      break;
    case IsfShader::Long:
      if (input.values.isEmpty())
        program->setUniformValue(name.constData(), GLint(value.toInt()));
      else
      {
        // The value of the option chosen; the first one for an unknown option.
        int index = 0;
        const QList<SettingOption> options = setting->info().options();
        for (int i = 0; i < options.size(); i++)
          if (options.at(i).id == value.toString())
            index = i;
        program->setUniformValue(name.constData(), GLint(input.values.value(index)));
      }
      break;
    case IsfShader::Bool:
      program->setUniformValue(name.constData(), GLint(value.toBool()));
      break;
    case IsfShader::Color:
      program->setUniformValue(name.constData(), value.value<QColor>());
      break;
    case IsfShader::Point2D:
      program->setUniformValue(name.constData(), value.toPointF());
      break;
    case IsfShader::Event:
      program->setUniformValue(name.constData(), GLint(value.toBool()));
      if (value.toBool())
        firedEvents << input.name;
      break;
    }
  }

  for (int i = 0; i < _generators.size(); i++)
  {
    _advanceGenerator(i);
    program->setUniformValue(_shader->generators().at(i).name.toLatin1().constData(), GLfloat(_valueOf(i)));
  }

  // An event is true for one frame.
  for (const QString& name : std::as_const(firedEvents))
    settings()->find(name)->setValue(false);
}

void IsfGenerator::update()
{
  ShaderGenerator::update();
  // A small mipmap level, read once the image is drawn after a change of setting.
  if (_iconDue && renderCount() > 0)
    _captureIcon();
}

void IsfGenerator::_captureIcon()
{
  _iconDue = false;

  // The smallest mipmap level that is still at least ICON_SOURCE_SIDE wide.
  int level = 0;
  for (int side = resolution(); side / 2 >= ICON_SOURCE_SIDE; side /= 2)
    level++;

  bind();
  GLint width = 0;
  GLint height = 0;
  glGetTexLevelParameteriv(GL_TEXTURE_2D, level, GL_TEXTURE_WIDTH, &width);
  glGetTexLevelParameteriv(GL_TEXTURE_2D, level, GL_TEXTURE_HEIGHT, &height);
  if (width > 0 && height > 0)
  {
    QImage bottomUp(width, height, QImage::Format_RGBA8888);
    glGetTexImage(GL_TEXTURE_2D, level, GL_RGBA, GL_UNSIGNED_BYTE, bottomUp.bits());
    // OpenGL gives the bottom row first. Copied row by row: QImage::mirrored() is deprecated
    // by recent versions of Qt, and flipped() is missing from older ones.
    _icon = QImage(bottomUp.size(), bottomUp.format());
    for (int y = 0; y < height; y++)
      memcpy(_icon.scanLine(y), bottomUp.constScanLine(height - 1 - y), size_t(_icon.bytesPerLine()));
  }
  release();
  emit iconChanged(getId());
}

QIcon IsfGenerator::getIcon() const
{
  if (_icon.isNull())
  {
    QPixmap empty(MM::MAPPING_LIST_ICON_SIZE, MM::MAPPING_LIST_ICON_SIZE);
    empty.fill(Qt::transparent);
    return QIcon(empty);
  }
  return QIcon(QPixmap::fromImage(_icon));
}

QStringList IsfGenerator::_reservedKeys() const
{
  QStringList keys = ShaderGenerator::_reservedKeys() << QLatin1String(SHADER_HASH_KEY);
  for (const IsfShader::Input& input : _shader->inputs())
    if (input.type == IsfShader::Point2D)
      keys << input.name;
  return keys;
}

void IsfGenerator::read(const QJsonObject& obj)
{
  ShaderGenerator::read(obj);

  // Points have no text form: they are written as [x, y].
  for (const IsfShader::Input& input : _shader->inputs())
  {
    if (input.type != IsfShader::Point2D)
      continue;
    const QJsonArray point = obj.value(input.name).toArray();
    if (point.size() == 2 && point.at(0).isDouble() && point.at(1).isDouble())
      settings()->find(input.name)->setValue(QPointF(point.at(0).toDouble(), point.at(1).toDouble()));
    else if (obj.contains(input.name))
      qWarning() << generatorName() << "setting" << input.name << "cannot be read from"
                 << obj.value(input.name) << ": skipped";
  }

  const QString savedHash = obj.value(QLatin1String(SHADER_HASH_KEY)).toString();
  if (!savedHash.isEmpty() && savedHash != _shader->hash())
    qWarning().noquote() << QStringLiteral("The shader %1 of the source %2 changed since the project was saved.")
                            .arg(_shader->id(), getName());
}

void IsfGenerator::write(QJsonObject& obj)
{
  ShaderGenerator::write(obj);
  for (const IsfShader::Input& input : _shader->inputs())
  {
    if (input.type != IsfShader::Point2D)
      continue;
    const QPointF point = settings()->find(input.name)->value().toPointF();
    obj[input.name] = QJsonArray({ point.x(), point.y() });
  }
  obj[QLatin1String(SHADER_HASH_KEY)] = _shader->hash();
}

} // namespace mmp
