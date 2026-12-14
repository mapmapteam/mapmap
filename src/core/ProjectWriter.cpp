/*
 * ProjecWriter.cpp
 *
 * (c) 2013-2026 Sofian Audry
 * (c) 2013-2026 Alexandre Quessy
 * (c) 2013 Vasilis Liaskovitis
 * (c) 2016 Dame Diongue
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
#include "ProjectWriter.h"
#include <QDir>
#include <QFileInfo>
#include <QSaveFile>

namespace mmp {

ProjectWriter::ProjectWriter(MappingManager& manager) :
    _manager(manager)
{
}

bool ProjectWriter::writeFile(QIODevice* device, const QString& projectDirectory)
{
  MappingManager& manager = _manager;
  // What a later version added at the top of the file comes first: the keys of this version
  // replace any of the same name.
  QJsonObject project = manager.unknownProjectKeys();
  project[ProjectLabels::VERSION] = ProjectLabels::FORMAT_VERSION;

  if (manager.hasOutputResolution())
  {
    QJsonObject resolution;
    resolution[ProjectLabels::WIDTH]  = manager.getOutputResolution().width();
    resolution[ProjectLabels::HEIGHT] = manager.getOutputResolution().height();
    project[ProjectLabels::OUTPUT_RESOLUTION] = resolution;
  }

  // The settings of the project itself, only when they differ from their default value, so
  // that a project that does not use them keeps its bytes.
  for (const SettingNode* node : manager.settings()->children())
  {
    if (node->kind() != SettingNode::SettingKind)
      continue;
    const Setting* setting = static_cast<const Setting*>(node);
    if (setting->info().isStored() && setting->value() != setting->info().defaultValue())
      project[setting->id()] = QJsonValue::fromVariant(setting->value());
  }

  // Sources (formerly paints).
  QJsonArray sources;
  for (int i=0; i<manager.nSources(); i++)
  {
    QJsonObject source;
    const Source::ptr entry = manager.getSource(i);
    entry->write(source);
    const Video* video = qobject_cast<const Video*>(entry.data());
    const Texture* media = qobject_cast<const Image*>(entry.data());
    if (video && !video->isCamera())
      media = video;
    QString path = source.value(ProjectLabels::URI).toString();
    if (media && !projectDirectory.isEmpty() && !path.isEmpty())
    {
      if (Texture::isRelativeMediaPath(path))
        path = QFileInfo(path).absoluteFilePath();
      // Preserve absolute paths belonging to a different operating system.
      if (QDir::isAbsolutePath(path))
      {
        const QString relative = QDir(projectDirectory).relativeFilePath(path);
        source[ProjectLabels::URI] = media->prefersRelativeMediaPath() || !relative.startsWith("../")
            ? relative : path;
      }
    }
    sources.append(source);
  }
  project[ProjectLabels::SOURCES] = sources;

  // Layers (formerly mappings).
  QJsonArray layers;
  for (int i=0; i<manager.nLayers(); i++)
  {
    QJsonObject layer;
    manager.getLayer(i)->write(layer);
    layers.append(layer);
  }
  project[ProjectLabels::LAYERS] = layers;

  // Groups, from the top, only when there are some, so that a project without groups is
  // written as before. Each layer names its group; a group says how many layers are above
  // it, for a group without layers.
  if (manager.nGroups() > 0)
  {
    QJsonArray groups;
    for (const Group::ptr& group : manager.getGroups())
    {
      QJsonObject groupObj;
      group->write(groupObj);
      groupObj[ProjectLabels::DEPTH] = manager.getGroupDepth(group->getId());
      groups.append(groupObj);
    }
    project[ProjectLabels::GROUPS] = groups;
  }

  // Links, only when there are some, so that a project without links is written as before.
  // A link to an element deleted since it was made is left out of the file. The links this
  // version could not use when the project was read follow, as they were read.
  QJsonArray links;
  for (const Link& link : manager.links().links())
  {
    if (manager.linkTargetSetting(link.target))
      links.append(link.toJson());
  }
  for (const QJsonValue& link : manager.unusableLinks())
    links.append(link);
  if (!links.isEmpty())
    project[ProjectLabels::LINKS] = links;

  // The cues of the video files, only when there are some, with their paths written as
  // those of the sources.
  const QJsonArray media = manager.cues().toJson([&projectDirectory](const QString& file, bool preferRelative) {
    if (projectDirectory.isEmpty())
      return file;
    const QString relative = QDir(projectDirectory).relativeFilePath(file);
    return preferRelative || !relative.startsWith("../") ? relative : file;
  });
  if (!media.isEmpty())
    project[ProjectLabels::MEDIA] = media;

  // A device that takes fewer bytes than given (a full disk) did not get the whole project.
  const QByteArray bytes = QJsonDocument(project).toJson(QJsonDocument::Indented);
  return device->write(bytes) == bytes.size();
}

bool ProjectWriter::saveFile(const QString& fileName, QString* errorMessage)
{
  // QSaveFile writes next to the file and only replaces it once everything is written:
  // a failure at any point leaves the former file as it was.
  QSaveFile file(fileName);
  if (!file.open(QIODevice::WriteOnly))
  {
    if (errorMessage)
      *errorMessage = file.errorString();
    return false;
  }
  if (!writeFile(&file, QFileInfo(fileName).absolutePath()))
  {
    if (errorMessage)
      *errorMessage = file.errorString().isEmpty() ? QStringLiteral("incomplete write") : file.errorString();
    file.cancelWriting();
    return false;
  }
  if (!file.commit())
  {
    if (errorMessage)
      *errorMessage = file.errorString();
    return false;
  }
  return true;
}

}