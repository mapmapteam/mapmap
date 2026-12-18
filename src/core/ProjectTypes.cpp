/*
 * ProjectTypes.cpp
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

#include "ProjectTypes.h"

#include "ProjectLabels.h"

#include <QHash>
#include <QRegularExpression>

namespace mmp {

const QString ProjectTypes::CORE_PROVIDER   = QStringLiteral("mapmap");
const QString ProjectTypes::COLOR_GENERATOR = QStringLiteral("mapmap:color-generator");
const QString ProjectTypes::TEXT_GENERATOR  = QStringLiteral("mapmap:text");
const QString ProjectTypes::IMAGE           = QStringLiteral("mapmap:image");
const QString ProjectTypes::VIDEO           = QStringLiteral("mapmap:video");
const QString ProjectTypes::CAMERA          = QStringLiteral("mapmap:camera");
const QString ProjectTypes::SYPHON          = QStringLiteral("mapmap:syphon");
const QString ProjectTypes::TEXTURE_LAYER   = QStringLiteral("mapmap:texture-layer");
const QString ProjectTypes::GROUP           = QStringLiteral("mapmap:group");
const QString ProjectTypes::QUAD            = QStringLiteral("mapmap:quad");
const QString ProjectTypes::MESH            = QStringLiteral("mapmap:mesh");
const QString ProjectTypes::TRIANGLE        = QStringLiteral("mapmap:triangle");
const QString ProjectTypes::ELLIPSE         = QStringLiteral("mapmap:ellipse");
const QString ProjectTypes::PATH            = QStringLiteral("mapmap:path");

bool ProjectTypes::isValidId(const QString& id)
{
  static const QRegularExpression form(QStringLiteral("^[a-z0-9._-]+:[a-z0-9._/-]+$"));
  return form.match(id).hasMatch();
}

QString ProjectTypes::fromFormerName(const QString& written)
{
  // The names of the classes that wrote the types of the core, up to 1.0.0-beta.2. Other
  // names of earlier versions, such as the colour sources and layers, are read where they
  // need more than a new name (see ProjectReader and SourceTypeRegistry).
  static const QHash<QString, QString> formerNames {
    { QStringLiteral("ColorGenerator"), COLOR_GENERATOR },
    { QStringLiteral("Image"),          IMAGE },
    { QStringLiteral("Video"),          VIDEO },
    { QStringLiteral("Camera"),         CAMERA },
    { QStringLiteral("Syphon"),         SYPHON },
    { QStringLiteral("TextureLayer"),   TEXTURE_LAYER },
    { QStringLiteral("TextureMapping"), TEXTURE_LAYER },
    { QStringLiteral("Quad"),           QUAD },
    { QStringLiteral("Mesh"),           MESH },
    { QStringLiteral("Triangle"),       TRIANGLE },
    { QStringLiteral("Ellipse"),        ELLIPSE },
  };
  return formerNames.value(written, written);
}

QString ProjectTypes::typeOf(const QJsonObject& obj)
{
  const QJsonValue type = obj.contains(ProjectLabels::TYPE) ? obj.value(ProjectLabels::TYPE)
                                                            : obj.value(ProjectLabels::CLASS_NAME);
  return fromFormerName(type.toString());
}

}
