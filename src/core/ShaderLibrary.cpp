/*
 * ShaderLibrary.cpp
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

#include "ShaderLibrary.h"

#include "Effect.h"
#include "EffectTypes.h"
#include "FloatImages.h"
#include "Generators.h"
#include "SourceTypes.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFileInfo>

namespace mmp {

// Written out rather than made from IsfShader::SHIPPED_PREFIX: the order in which the
// constants of two files are initialized is not defined (MinGW does it the other way round
// from GCC on Linux), and this one would then be made from an empty text.
const QString ShaderLibrary::SHIPPED_ID_PREFIX = QStringLiteral("mapmap.shaders:");
const QString ShaderLibrary::BUILT_IN_FOLDER = QStringLiteral(":/shaders");

namespace {

/// Extension of the files of fragment shaders.
const char* const SHADER_FILTER = "*.fs";

/// Ranks of the shipped shaders in the Add Generator menu, by file name.
struct MenuRank
{
  const char* fileName;
  int order;
};
const MenuRank SHIPPED_RANKS[] = {
  { "checker.fs",     CHECKER_MENU_ORDER },
  { "grid.fs",        GRID_MENU_ORDER },
  { "color-wheel.fs", COLOR_WHEEL_MENU_ORDER },
  { "gradient.fs",    GRADIENT_MENU_ORDER },
  { "noise.fs",       NOISE_MENU_ORDER },
};

/// Returns the rank of a shader in the Add Generator menu.
int menuOrderOf(const QString& fileName)
{
  for (const MenuRank& rank : SHIPPED_RANKS)
    if (fileName == QLatin1String(rank.fileName))
      return rank.order;
  return OTHER_GENERATORS_MENU_ORDER;
}

} // namespace

QHash<QString, ShaderLibrary::Factory>& ShaderLibrary::_factories()
{
  static QHash<QString, Factory> factories;
  return factories;
}

void ShaderLibrary::setFactory(const QString& id, Factory factory)
{
  _factories().insert(id, factory);
}

QStringList ShaderLibrary::shippedFolders()
{
  const QString program = QCoreApplication::applicationDirPath();
  QStringList folders = {
    program + QStringLiteral("/shaders"),
    program + QStringLiteral("/../Resources/shaders"),
    program + QStringLiteral("/../share/mapmap/shaders"),
    program + QStringLiteral("/resources/shaders"),
  };
#ifdef MAPMAP_SHADERS_SOURCE_DIR
  folders << QStringLiteral(MAPMAP_SHADERS_SOURCE_DIR);
#endif
  return folders;
}

int ShaderLibrary::loadShipped()
{
  // The shipped shaders that need more than their file.
  setFactory(ColorWheelGenerator::SHADER_ID, [](const IsfGenerator::ShaderPtr& shader, uid id) -> IsfGenerator* {
    return new ColorWheelGenerator(shader, id);
  });

  // The installed files, which the user may edit, then the built-in copy of the others.
  int count = 0;
  QStringList loaded;
  for (const QString& folder : shippedFolders())
  {
    if (!QFileInfo(folder).isDir())
      continue;
    const QDir dir(folder);
    count += loadFolder(dir.absolutePath(), SHIPPED_ID_PREFIX);
    for (const QString& fileName : dir.entryList({ QString::fromLatin1(SHADER_FILTER) }, QDir::Files, QDir::Name))
      loaded << SHIPPED_ID_PREFIX + fileName;
    qDebug().noquote() << "Shipped shaders read from" << dir.absolutePath();
    break;
  }
  count += loadFolder(BUILT_IN_FOLDER, SHIPPED_ID_PREFIX, loaded);
  return count;
}

int ShaderLibrary::loadFolder(const QString& folder, const QString& prefix, const QStringList& skipped)
{
  int count = 0;
  const QDir dir(folder);
  for (const QString& fileName : dir.entryList({ QString::fromLatin1(SHADER_FILTER) }, QDir::Files, QDir::Name))
  {
    const QString id = prefix + fileName;
    if (!skipped.contains(id) && load(dir.filePath(fileName), id))
      count++;
  }
  return count;
}

bool ShaderLibrary::load(const QString& path, const QString& id)
{
  const IsfGenerator::ShaderPtr shader(new IsfShader(IsfShader::fromFile(path, id)));
  for (const QString& warning : shader->warnings())
    qWarning().noquote() << warning;
  if (!shader->isValid())
  {
    qWarning().noquote() << QCoreApplication::translate("ShaderLibrary", "Shader refused: %1").arg(shader->error());
    return false;
  }

  // The images of floating-point numbers that the file asks for: the graphics card was
  // tried once (see FloatImages).
  if (shader->needsFloat() && !FloatImages::isSupported())
  {
    qWarning().noquote() << QCoreApplication::translate("ShaderLibrary", "Shader refused: %1 asks for images of "
                                                        "floating-point numbers, which this graphics card does not "
                                                        "draw into (%2).")
                            .arg(QFileInfo(path).fileName(), FloatImages::reason());
    return false;
  }

  // Read, but not drawn yet.
  if (shader->passes().size() > 1 || !shader->buffers().isEmpty())
  {
    qWarning().noquote() << QCoreApplication::translate("ShaderLibrary", "Shader refused: %1 draws into images "
                                                        "of its own: MapMap does not draw such shaders yet.")
                            .arg(QFileInfo(path).fileName());
    return false;
  }

  // A shader that reads an image is an effect, not a generator.
  if (shader->isEffect())
  {
    EffectTypeInfo info;
    info.id = id;
    info.name = [shader]() { return shader->name(); };
    info.description = [shader]() { return shader->description(); };
    if (!shader->categories().isEmpty())
    {
      info.family = shader->categories().first();
      const QString family = info.family;
      info.familyName = [family]() { return IsfShader::translated(family); };
    }
    info.create = [shader](uid effectId) -> Effect* { return new IsfEffect(shader, effectId); };
    EffectTypeRegistry::instance().add(info);
    return true;
  }

  const Factory factory = _factories().value(id, [](const IsfGenerator::ShaderPtr& s, uid sourceId) {
    return new IsfGenerator(s, sourceId);
  });

  SourceTypeInfo info;
  info.id = id;
  info.kind = SourceTypeInfo::Generator;
  info.name = [shader]() { return shader->name(); };
  info.toolTip = [shader]() { return shader->description(); };
  info.menuOrder = menuOrderOf(QFileInfo(path).fileName());
  info.create = [shader, factory](uid sourceId) -> Source* { return factory(shader, sourceId); };
  SourceTypeRegistry::instance().add(info);
  return true;
}

} // namespace mmp
