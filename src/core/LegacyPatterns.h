/*
 * LegacyPatterns.h
 *
 * (c) 2026 Sofian Audry
 *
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

#ifndef LEGACYPATTERNS_H_
#define LEGACYPATTERNS_H_

#include <QJsonObject>
#include <QString>

namespace mmp {

/**
 * Converts the patterns of the development versions before the shared palette (Stripes,
 * Waves, and Gradient with Hardness and Three Colors) into the Gradient that replaced them,
 * so that their projects look as close as they can to what they were.
 *
 * Gives the type to create, and changes the settings of the source in place; a source of
 * another type, or a Gradient already of the new kind, is left as it is.
 */
QString convertLegacyPattern(const QString& typeName, QJsonObject* source);

} // namespace mmp

#endif /* LEGACYPATTERNS_H_ */
