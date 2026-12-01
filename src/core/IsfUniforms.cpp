/*
 * IsfUniforms.cpp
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

#include "IsfUniforms.h"

#include <QColor>
#include <QOpenGLShaderProgram>
#include <QPointF>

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
      if (value.toBool() && firedEvents)
        *firedEvents << input.name;
      break;
    }
  }
}

} // namespace mmp
