/*
 * ProjectTypes.h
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

#ifndef PROJECTTYPES_H_
#define PROJECTTYPES_H_

#include <QJsonObject>
#include <QString>

namespace mmp {

/**
 * The types of the elements of a project, as project files write them under the key "type":
 * "<provider>:<name>", such as "mapmap:video" or "mapmap.shaders:checker.fs". The provider
 * is who gives the type: "mapmap" for the core, "mapmap.shaders" for the shaders given with
 * MapMap, a reversed domain name for an extension. A type names an entry of a registry, not
 * a class, and never changes once released (see docs/project-format.md).
 */
class ProjectTypes {
public:
  /// The provider of the types of the core of MapMap.
  static const QString CORE_PROVIDER;

  /// A plain colour, drawn by MapMap.
  static const QString COLOR_GENERATOR;
  /// A text, drawn by MapMap.
  static const QString TEXT_GENERATOR;
  /// A still image file.
  static const QString IMAGE;
  /// A video file.
  static const QString VIDEO;
  /// A camera.
  static const QString CAMERA;
  /// The image of another application, received through Syphon (macOS).
  static const QString SYPHON;
  /// A layer that shows a source on a shape.
  static const QString TEXTURE_LAYER;
  /// A group of layers.
  static const QString GROUP;
  /// A shape of four vertices.
  static const QString QUAD;
  /// A shape of a grid of vertices.
  static const QString MESH;
  /// A shape of three vertices.
  static const QString TRIANGLE;
  /// An ellipse.
  static const QString ELLIPSE;
  /// A free shape: a closed outline of any number of vertices.
  static const QString PATH;

  /**
   * Returns true for "<provider>:<name>": a provider and a name, neither empty, of lower-case
   * letters, digits, ".", "_" and "-"; the name may also hold "/" when it gives a path.
   */
  static bool isValidId(const QString& id);

  /**
   * Returns the id of a type written in a project file: a name of an earlier version, such as
   * "Mesh" or "TextureMapping", gives its current id; any other text is returned as it is.
   */
  static QString fromFormerName(const QString& written);

  /// Returns the type of an element of a project: its "type", else its "className" (earlier
  /// versions), as fromFormerName() reads it; an empty text when it has neither.
  static QString typeOf(const QJsonObject& obj);
};

}

#endif /* PROJECTTYPES_H_ */
