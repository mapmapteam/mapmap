/*
 * ShaderLibrary.h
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

#ifndef SHADERLIBRARY_H_
#define SHADERLIBRARY_H_

#include <functional>

#include <QHash>
#include <QString>
#include <QStringList>

#include "IsfGenerator.h"

namespace mmp {

/**
 * Reads the ISF shaders shipped with MapMap and registers each one as a kind of generator
 * in the SourceTypeRegistry, under the identifier "mapmap.shaders:<file name>", or, when it
 * reads an image (see IsfShader::isEffect()), as a kind of effect in the EffectTypeRegistry.
 *
 * The shaders are read from the folder "shaders" installed with MapMap (see
 * shippedFolders()); a file missing from it is read from the copy built into MapMap. A
 * shader that is refused is said in the log and does not affect the others.
 */
class ShaderLibrary
{
public:
  /// Prefix of the identifiers of the shipped shaders.
  static const QString SHIPPED_ID_PREFIX;

  /// Folder of the copy of the shipped shaders built into MapMap.
  static const QString BUILT_IN_FOLDER;

  /// Makes a generator of a shader: an IsfGenerator, or a class derived from it.
  typedef std::function<IsfGenerator*(const IsfGenerator::ShaderPtr&, uid)> Factory;

  /// Returns the folders where the shipped shaders may be installed, in the order they are
  /// searched: next to the program, in the bundle on macOS, in share/mapmap on GNU/Linux,
  /// and in the sources for a program built there.
  static QStringList shippedFolders();

  /// Reads the shipped shaders and registers them; returns how many were registered.
  static int loadShipped();

  /// Reads the shaders of a folder, ".fs" files, identified as prefix followed by the file
  /// name, and registers them; returns how many were registered. A file whose identifier
  /// is in skipped is not read.
  static int loadFolder(const QString& folder, const QString& prefix, const QStringList& skipped = QStringList());

  /// Reads one shader file and registers it under id; false, with a message, when refused.
  static bool load(const QString& path, const QString& id);

  /// Makes the generators of the shader id with factory instead of a plain IsfGenerator;
  /// call before the shader is loaded.
  static void setFactory(const QString& id, Factory factory);

  /// Returns the texts of the shipped shaders shown to the user, as lupdate finds them in
  /// ShaderStrings.cpp, written by scripts/extract-shader-strings.py.
  static QStringList shippedTexts();

private:
  static QHash<QString, Factory>& _factories();
};

} // namespace mmp

#endif /* SHADERLIBRARY_H_ */
