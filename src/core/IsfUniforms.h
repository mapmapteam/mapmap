/*
 * IsfUniforms.h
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

#ifndef ISFUNIFORMS_H_
#define ISFUNIFORMS_H_

#include <QHash>
#include <QString>
#include <QStringList>

#include "IsfShader.h"

class QOpenGLShaderProgram;

namespace mmp {

/**
 * The uniforms that the inputs of an ISF shader become, shared by the generators and the
 * effects read from ISF files: a float for a float input, an int for a long input (the
 * value of the option chosen when it has VALUES), a bool for a bool or an event input, a
 * vec4 for a color, a vec2 for a point2D.
 */
namespace IsfUniforms {

/// Returns the declarations of the uniforms of the inputs of a shader, one per line.
QString declarations(const IsfShader& shader);

/**
 * Gives the program, which must be bound, the values of the settings of the inputs, found
 * in settings by the names of the inputs. A missing setting leaves its uniform as it is.
 * An event input is a button, which always reads false: its uniform is true when its name
 * is in pressedEvents.
 */
void set(QOpenGLShaderProgram* program, const IsfShader& shader, const SettingGroup* settings,
         const QStringList& pressedEvents = QStringList());

/**
 * Returns the values of the inputs of numbers (float, long, bool, as their uniforms have
 * them), by name, for the calculations of the sizes of the images of the passes.
 */
QHash<QString, double> numberValues(const IsfShader& shader, const SettingGroup* settings);

/**
 * Returns the declarations of the images of the passes of a generator: for each, a
 * sampler2D of its name and a vec2 _<name>_imgSize, its size in pixels, as ISF names it,
 * then the functions that readImages() puts in place of IMG_NORM_PIXEL and IMG_PIXEL.
 */
QString imageDeclarations(const IsfShader& shader);

/**
 * Returns the code of a generator with each reading of an image of its passes,
 * IMG_NORM_PIXEL(name, coord), IMG_PIXEL(name, coord), IMG_THIS_PIXEL(name),
 * IMG_THIS_NORM_PIXEL(name) and IMG_SIZE(name), replaced by a call to a function of that
 * image: GLSL 1.20 cannot make a name from another in a macro.
 */
QString readImages(const QString& code, const IsfShader& shader);

} // namespace IsfUniforms

} // namespace mmp

#endif /* ISFUNIFORMS_H_ */
