/*
 * IsfUniforms.cpp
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

#include "IsfUniforms.h"

#include <QColor>
#include <QOpenGLShaderProgram>
#include <QPointF>
#include <QRegularExpression>

namespace mmp {

namespace {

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

/// Returns the value of the uniform of a long input: the value of the option chosen when it
/// has VALUES, the first one for an unknown option.
int longValue(const IsfShader::Input& input, const Setting* setting)
{
  const QVariant value = setting->effectiveValue();
  if (input.values.isEmpty())
    return value.toInt();
  int index = 0;
  const QList<SettingOption> options = setting->info().options();
  for (int i = 0; i < options.size(); i++)
    if (options.at(i).id == value.toString())
      index = i;
  return input.values.value(index);
}

/// Prefixes of the functions that read an image of the passes, followed by its name.
const char* const NORM_PIXEL_FUNCTION = "mm_normPixel_";
const char* const PIXEL_FUNCTION = "mm_pixel_";

/// Returns the name of the uniform of the size of an image, as ISF names it.
QString sizeName(const QString& image)
{
  return QStringLiteral("_%1_imgSize").arg(image);
}

} // namespace

QString IsfUniforms::declarations(const IsfShader& shader)
{
  QString uniforms;
  for (const IsfShader::Input& input : shader.inputs())
    uniforms += QStringLiteral("uniform %1 %2;\n").arg(glslTypeOf(input.type), input.name);
  return uniforms;
}

void IsfUniforms::set(QOpenGLShaderProgram* program, const IsfShader& shader, const SettingGroup* settings,
                      QStringList* firedEvents)
{
  for (const IsfShader::Input& input : shader.inputs())
  {
    const Setting* setting = settings->find(input.name);
    if (!setting)
      continue;
    const QVariant value = setting->effectiveValue();
    const QByteArray name = input.name.toLatin1();
    switch (input.type) {
    case IsfShader::Float:
      program->setUniformValue(name.constData(), GLfloat(value.toDouble()));
      break;
    case IsfShader::Long:
      program->setUniformValue(name.constData(), GLint(longValue(input, setting)));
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
      if (value.toBool() && firedEvents)
        *firedEvents << input.name;
      break;
    }
  }
}

QHash<QString, double> IsfUniforms::numberValues(const IsfShader& shader, const SettingGroup* settings)
{
  QHash<QString, double> values;
  for (const IsfShader::Input& input : shader.inputs())
  {
    const Setting* setting = settings->find(input.name);
    if (!setting)
      continue;
    switch (input.type) {
    case IsfShader::Float: values.insert(input.name, setting->effectiveValue().toDouble()); break;
    case IsfShader::Long:  values.insert(input.name, longValue(input, setting)); break;
    case IsfShader::Bool:  values.insert(input.name, setting->effectiveValue().toBool() ? 1.0 : 0.0); break;
    default: break;
    }
  }
  return values;
}

QString IsfUniforms::imageDeclarations(const IsfShader& shader)
{
  QString declarations;
  for (const IsfShader::Buffer& buffer : shader.buffers())
  {
    const QString& name = buffer.name;
    declarations += QStringLiteral("uniform sampler2D %1;\n"
                                   "uniform vec2 %2;\n"
                                   "vec4 %3%1(vec2 normCoord) { return texture2D(%1, normCoord); }\n"
                                   "vec4 %4%1(vec2 pixelCoord) { return texture2D(%1, pixelCoord / %2); }\n")
                    .arg(name, sizeName(name), QLatin1String(NORM_PIXEL_FUNCTION), QLatin1String(PIXEL_FUNCTION));
  }
  return declarations;
}

QString IsfUniforms::readImages(const QString& code, const IsfShader& shader)
{
  if (shader.buffers().isEmpty())
    return code;
  QStringList names;
  for (const IsfShader::Buffer& buffer : shader.buffers())
    names << buffer.name;

  // The function, its image, and what follows the image: a comma or the closing parenthesis.
  static const QRegularExpression reading(
      QStringLiteral("\\bIMG_(NORM_PIXEL|PIXEL|THIS_PIXEL|THIS_NORM_PIXEL|SIZE)\\s*\\(\\s*([A-Za-z_][A-Za-z0-9_]*)\\s*([,)])"));
  QString result;
  qsizetype last = 0;
  QRegularExpressionMatchIterator it = reading.globalMatch(code);
  while (it.hasNext())
  {
    const QRegularExpressionMatch match = it.next();
    const QString function = match.captured(1);
    const QString image = match.captured(2);
    const bool closed = match.captured(3) == QLatin1String(")");
    // The image of an effect, or a name the shader does not have: left to the compiler.
    if (!names.contains(image))
      continue;

    QString replacement;
    if (function == QLatin1String("SIZE") && closed)
      replacement = sizeName(image);
    else if ((function == QLatin1String("THIS_PIXEL") || function == QLatin1String("THIS_NORM_PIXEL")) && closed)
      replacement = QLatin1String(NORM_PIXEL_FUNCTION) + image + QStringLiteral("(isf_FragNormCoord)");
    else if (function == QLatin1String("NORM_PIXEL") && !closed)
      replacement = QLatin1String(NORM_PIXEL_FUNCTION) + image + QLatin1Char('(');
    else if (function == QLatin1String("PIXEL") && !closed)
      replacement = QLatin1String(PIXEL_FUNCTION) + image + QLatin1Char('(');
    else
      continue;

    result += code.mid(last, match.capturedStart() - last) + replacement;
    last = match.capturedEnd();
  }
  result += code.mid(last);
  return result;
}

} // namespace mmp
