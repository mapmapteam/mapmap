/*
 * ProjectReader.cpp
 *
 * (c) 2013-2026 Sofian Audry
 * (c) 2013-2026 Alexandre Quessy
 * (c) 2014 Vasilis Liaskovitis
 * (c) 2016-2019 Dame Diongue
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
#include "ProjectReader.h"
#include "Generators.h"
#include "LegacyPatterns.h"
#include "PendingSource.h"
#include "SourceTypes.h"
#include "Shapes.h"
#include "ShapeGeometry.h"
#include "Util.h"
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>

namespace mmp {

namespace {

/// Class names, as written in project files, of the colour sources and colour layers of
/// earlier versions: they are read as colour generators and texture layers.
const char* const LEGACY_COLOR_CLASS = "Color";
const char* const LEGACY_COLOR_LAYER_CLASSES[] = { "ColorLayer", "ColorMapping" };

/// Key of the colour of a colour source, and the alpha of an opaque colour.
const char* const LEGACY_COLOR_KEY = "color";
const int OPAQUE_ALPHA = 255;
/// Side of the image of a colour source of an earlier version, in pixels: the size its
/// generator had when such projects were first converted, so that they open as before.
const int LEGACY_COLOR_SIZE = 256;

/// Number of corners of a quad.
const int QUAD_CORNERS = 4;

} // namespace

ProjectReader::ProjectReader(MappingManager& manager, MediaLocator mediaLocator, const QString& projectDirectory)
  : _projectDirectory(projectDirectory), _manager(manager), _mediaLocator(mediaLocator)
{
}

bool ProjectReader::isValidVersion(const QString& versionString)
{
    QRegularExpression re(MM::SUPPORTED_FILE_VERSIONS);
    QRegularExpressionMatch match = re.match(versionString);
    return match.hasMatch();
}

bool ProjectReader::readFile(QIODevice* device, std::function<void()> beforeReplace)
{
  _errorString.clear();
  _newerFormat.clear();
  _skippedEntries.clear();
  _pendingTypes.clear();
  QByteArray data = device->readAll();
  QJsonParseError parseError;
  QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
  if (doc.isNull()) {
    // Projects saved by MapMap 0.6 and earlier are XML: they cannot be
    // opened anymore, so say so plainly instead of reporting a parse error.
    if (data.trimmed().startsWith('<')) {
      QRegularExpressionMatch match =
          QRegularExpression("<project[^>]*\\sversion=\"([^\"]*)\"").match(QString::fromUtf8(data));
      QString oldVersion = match.hasMatch() ? match.captured(1) : QObject::tr("unknown");
      _errorString = QObject::tr("This project was saved in the old XML format by MapMap %1. "
                                 "This version of MapMap (%2) only opens JSON projects.")
          .arg(oldVersion, MM::VERSION);
      return false;
    }
    _errorString = QObject::tr("Parse error at offset %1: %2")
        .arg(parseError.offset).arg(parseError.errorString());
    return false;
  }

  QJsonObject root = doc.object();
  QString projectVersion = root["version"].toString();

  if (projectVersion.isEmpty()) {
    _errorString = QObject::tr("The contents of this file does not look like a MapMap project.");
    return false;
  } else if (!isValidVersion(projectVersion)) {
    _errorString = QObject::tr("The version of MapMap %1 used to save this file is not readable by this MapMap version %2.")
        .arg(projectVersion, MM::VERSION);
    return false;
  }
  if (ProjectLabels::compareFormatVersions(projectVersion, ProjectLabels::FORMAT_VERSION) > 0)
  {
    _newerFormat = projectVersion;
    qWarning().noquote() << "Opening a project of the later format" << projectVersion
                         << "with a version of MapMap that writes" << ProjectLabels::FORMAT_VERSION;
  }

  for (const char* key : { ProjectLabels::SOURCES, ProjectLabels::LAYERS })
  {
    if (!root.value(key).isArray())
    {
      _errorString = QObject::tr("The project field '%1' must be an array.").arg(key);
      return false;
    }
  }
  if (beforeReplace)
    beforeReplace();
  parseProject(root);
  return true;
}

void ProjectReader::parseOutputResolution(const QJsonObject& project)
{
  // Older projects have none: MapMap then picks one (see MainWindow).
  const char* key = project.contains(ProjectLabels::OUTPUT_RESOLUTION) ? ProjectLabels::OUTPUT_RESOLUTION
                                                                       : ProjectLabels::FORMER_OUTPUT_RESOLUTION;
  if (!project.contains(key))
    return;

  const QJsonObject resolution = project[key].toObject();
  const QSize size(resolution[ProjectLabels::WIDTH].toInt(), resolution[ProjectLabels::HEIGHT].toInt());
  if (MappingManager::isValidOutputResolution(size))
    _manager.setOutputResolution(size);
  else
    qWarning() << "Ignoring unreadable output resolution in project:"
               << project[key];
}

void ProjectReader::parseProjectSettings(const QJsonObject& project)
{
  // Each setting of the project is at the top of the file, under its id, only when it differs
  // from its default value.
  for (SettingNode* node : _manager.settings()->children())
  {
    if (node->kind() != SettingNode::SettingKind || !project.contains(node->id()))
      continue;
    Setting* setting = static_cast<Setting*>(node);
    if (!setting->info().isStored() || !setting->setValue(project.value(node->id()).toVariant()))
      qWarning() << "Ignoring unreadable project setting" << node->id() << project.value(node->id());
  }
}

QString ProjectReader::errorString() const
{
  return _errorString;
}

void ProjectReader::parseProject(const QJsonObject& project)
{
  MappingManager& manager = _manager;
  manager.clearAll();

  parseOutputResolution(project);
  parseProjectSettings(project);

  QJsonArray sources = project[ProjectLabels::SOURCES].toArray();
  QJsonArray layers  = project[ProjectLabels::LAYERS].toArray();

  // Before this format, a relative media path was relative to the current folder.
  const bool legacyPaths = ProjectLabels::compareFormatVersions(project.value(ProjectLabels::VERSION).toString(),
                                                                ProjectLabels::FIRST_PROJECT_RELATIVE_FORMAT) < 0;
  for (qsizetype i = 0; i < sources.size(); ++i)
  {
    Source::ptr source = parseSource(sources.at(i).toObject(), legacyPaths);

    if (source.isNull())
    {
      _skippedEntries << QStringLiteral("sources[%1]").arg(i);
      qWarning() << "Skipping" << _skippedEntries.last();
    }
    else
    {
      manager.addSource(source);
    }
  }

  if (!_pendingTypes.isEmpty())
    qWarning().noquote() << "Keeping the sources of types this version cannot open, with their layers:"
                         << _pendingTypes.join(", ");

  // Parse layers (formerly mappings).
  QVector<Layer::ptr> allLayers;
  QHash<uid, uid> layerGroups;
  for (qsizetype i = 0; i < layers.size(); ++i)
  {
    const QJsonObject layerObj = layers.at(i).toObject();
    Layer::ptr layer = parseLayer(layerObj);
    if (layer.isNull())
    {
      _skippedEntries << QStringLiteral("layers[%1]").arg(i);
      qWarning() << "Skipping" << _skippedEntries.last();
    }
    else
    {
      allLayers.push_back(layer);
      const int groupId = layerObj.value(ProjectLabels::GROUP_ID).toInt(NULL_UID);
      if (groupId != NULL_UID)
        layerGroups.insert(layer->getId(), groupId);
    }
  }

  // Add all mappings in reverse order.
  for (QVector<Layer::ptr>::const_reverse_iterator it = allLayers.rbegin();
          it != allLayers.rend(); ++it)
  {
    manager.addLayer(*it);
  }

  parseGroups(project, layerGroups);

  parseMedia(project);
  parseLinks(project);

  // What a later version added at the top of the file is written back as it is.
  QJsonObject unknown;
  for (auto it = project.constBegin(); it != project.constEnd(); ++it)
  {
    if (!ProjectLabels::isProjectKey(it.key()))
      unknown.insert(it.key(), it.value());
  }
  manager.setUnknownProjectKeys(unknown);
}

void ProjectReader::parseGroups(const QJsonObject& project, const QHash<uid, uid>& layerGroups)
{
  QVector<QPair<Group::ptr, int>> groups;
  if (project.contains(ProjectLabels::GROUPS))
  {
    const QJsonValue value = project.value(ProjectLabels::GROUPS);
    if (!value.isArray())
    {
      _skippedEntries << QString::fromLatin1(ProjectLabels::GROUPS);
      qWarning() << "Skipping the groups, which are not an array";
    }
    const QJsonArray entries = value.toArray();
    for (qsizetype i = 0; i < entries.size(); ++i)
    {
      const QJsonObject obj = entries.at(i).toObject();
      const int id = obj.value(ProjectLabels::ID).toInt(NULL_UID);
      if (!entries.at(i).isObject() || id <= NULL_UID || Group::getUidAllocator().exists(id))
      {
        _skippedEntries << QStringLiteral("groups[%1]").arg(i);
        qWarning() << "Skipping" << _skippedEntries.last();
        continue;
      }
      Group::ptr group(new Group(id));
      group->read(obj);
      groups.append({ group, obj.value(ProjectLabels::DEPTH).toInt(0) });
    }
  }

  // A layer that names a group the project does not have stays out of any group.
  QSet<uid> known;
  for (const QPair<Group::ptr, int>& group : std::as_const(groups))
    known.insert(group.first->getId());
  for (auto it = layerGroups.constBegin(); it != layerGroups.constEnd(); ++it)
    if (!known.contains(it.value()))
      qWarning() << "Layer" << it.key() << "names the group" << it.value()
                 << "that the project does not have: it is put in no group";

  if (!groups.isEmpty())
    _manager.arrangeGroups(groups, layerGroups);
}

void ProjectReader::parseMedia(const QJsonObject& project)
{
  QStringList skipped;
  _manager.cues().fromJson(project.value(ProjectLabels::MEDIA).toArray(), [this](const QString& path) {
    QString file = path;
    if (QDir::isRelativePath(file) && !_projectDirectory.isEmpty())
      file = QDir(_projectDirectory).absoluteFilePath(file);
    file = MediaCues::fileKey(file);
    return _locatedMedia.value(file, file);
  }, &skipped);
  for (const QString& entry : skipped)
  {
    _skippedEntries << entry;
    qWarning() << "Skipping" << entry;
  }
}

void ProjectReader::parseLinks(const QJsonObject& project)
{
  if (!project.contains(ProjectLabels::LINKS))
    return;

  // A link this version cannot use does nothing, but it is not lost: a later version, or the
  // project after a missing element comes back, may use it.
  QJsonArray unusable;
  const QJsonArray links = project.value(ProjectLabels::LINKS).toArray();
  for (qsizetype i = 0; i < links.size(); ++i)
  {
    Link link;
    QString reason;
    if (Link::fromJson(links.at(i).toObject(), &link, &reason))
    {
      const Setting* setting = _manager.linkTargetSetting(link.target);
      if (!setting)
        reason = QStringLiteral("the project has no setting %1").arg(link.target.describe());
      else if (!canLinkComponent(setting, link.target.component))
        reason = QStringLiteral("the setting %1 cannot be linked").arg(link.target.describe());
      else if (!canTargetAction(setting, link.target.component, link.action))
        reason = QStringLiteral("the setting %1 cannot have the action %2")
            .arg(link.target.describe(), linkActionName(link.action));
      else
      {
        _manager.links().add(link);
        continue;
      }
    }
    qWarning().noquote() << QStringLiteral("Keeping links[%1] unused: %2").arg(i).arg(reason);
    unusable.append(links.at(i));
  }
  _manager.setUnusableLinks(unusable);
}

Source::ptr ProjectReader::parseSource(QJsonObject obj, bool legacyPaths)
{
  QString typeName = ProjectTypes::typeOf(obj);
  int id            = obj[ProjectLabels::ID].toInt(NULL_UID);

  if (id <= NULL_UID || Source::getUidAllocator().exists(id))
    return Source::ptr();

  qDebug() << "Found source of type: " << typeName << Qt::endl;

  // A colour source of an earlier version is a colour generator: same id, name, colour and
  // opacity, and an image that its layers read through an input shape.
  if (typeName == QLatin1String(LEGACY_COLOR_CLASS))
  {
    typeName = ProjectTypes::COLOR_GENERATOR;
    // Those sources drew their colour opaque, at the opacity of the source and the layer:
    // the alpha of the colour was not used. It is dropped, so that the project looks the same.
    QColor color(obj.value(LEGACY_COLOR_KEY).toString());
    if (color.isValid())
    {
      color.setAlpha(OPAQUE_ALPHA);
      obj.insert(LEGACY_COLOR_KEY, color.name(QColor::HexRgb));
    }
    obj.insert(QLatin1String(ProjectLabels::WIDTH), LEGACY_COLOR_SIZE);
    obj.insert(QLatin1String(ProjectLabels::HEIGHT), LEGACY_COLOR_SIZE);
  }

  // Stripes and Waves, and the Gradient before the palette, open as the Gradient of now.
  typeName = convertLegacyPattern(typeName, &obj);

  // Projects saved before the Camera class existed recorded a camera as a
  // plain Video whose URI is a capture device ID: reopen those as cameras.
  if (typeName == ProjectTypes::VIDEO
      && Camera::isCaptureDeviceId(obj[ProjectLabels::URI].toString()))
  {
    typeName = ProjectTypes::CAMERA;
  }

  const SourceTypeRegistry& registry = SourceTypeRegistry::instance();
  if (registry.find(typeName))
  {
    Source::ptr source(registry.create(typeName, id));

    if (source.isNull())
    {
      // Registered type that could not be instantiated (malformed or
      // incompatible entry). Bail out instead of dereferencing a null source.
      qWarning() << "Could not instantiate source of type" << typeName;
      return Source::ptr();
    }

    qDebug() << "Created new instance with id: " << source->getId();
    const bool isImage = qobject_cast<Image*>(source.data()) != nullptr;
    const bool isVideoFile = qobject_cast<Video*>(source.data()) && !qobject_cast<Camera*>(source.data());
    QString path = obj.value(ProjectLabels::URI).toString();
    if ((isImage || isVideoFile) && !path.isEmpty())
    {
      const bool relative = Texture::isRelativeMediaPath(path);
      if (relative && !_projectDirectory.isEmpty())
      {
        const QString fromProject = QDir::cleanPath(QDir(_projectDirectory).absoluteFilePath(path));
        path = legacyPaths && !QFileInfo(fromProject).isFile() && QFileInfo(path).isFile()
            ? QFileInfo(path).absoluteFilePath() : fromProject;
      }
      if (_mediaLocator)
      {
        const QString replacement = _mediaLocator(path, isImage);
        if (!replacement.isEmpty())
        {
          _locatedMedia.insert(MediaCues::fileKey(path), MediaCues::fileKey(replacement));
          path = replacement;
        }
      }
      static_cast<Texture*>(source.data())->setPrefersRelativeMediaPath(relative);
      obj.insert(ProjectLabels::URI, path);
    }
    source->read(obj);
    return source;
  }
  else if (!typeName.isEmpty())
  {
    // A type this version cannot open, as a Syphon source on another platform or a shader
    // that is not installed: kept as it was read, with its layers, to be written back.
    if (!_pendingTypes.contains(typeName))
      _pendingTypes << typeName;
    Source::ptr source(new PendingSource(obj, id));
    source->read(obj);
    return source;
  }
  else
  {
    qWarning() << "Skipping a source without a type";
    return Source::ptr();
  }
}

QString ProjectReader::unusableLayerReason(const Layer::ptr& layer)
{
  // The interface has an editor for these shapes only (see
  // MainWindow::addLayerItem): a triangle, a mesh, an ellipse or a free shape.
  auto isSupported = [](const MShape::ptr& shape) {
    return shape->getType() == MShape::Triangle
        || shape->getType() == MShape::Mesh
        || shape->getType() == MShape::Ellipse
        || shape->getType() == MShape::Path;
  };

  if (layer->getSource().isNull())
    return "its source is missing";

  const MShape::ptr output = layer->getShape();
  if (output.isNull())
    return "its destination shape is missing or of an unknown type";
  if (!isSupported(output))
    return QString("its destination shape is of an unsupported type (%1)").arg(output->metaObject()->className());
  if (output->getType() == MShape::Path && output->nVertices() < Path::MIN_VERTICES)
    return QString("its free shape has %1 vertices, fewer than %2").arg(output->nVertices()).arg(Path::MIN_VERTICES);

  if (layer->hasInputShape())
  {
    const MShape::ptr input = layer->getInputShape();
    if (input.isNull())
      return "its source shape is missing or of an unknown type";
    if (input->getType() != output->getType())
      return QString("its source shape (%1) does not match its destination shape (%2)")
          .arg(input->metaObject()->className(), output->metaObject()->className());
  }

  return QString();
}

void ProjectReader::giveInputShapeToColorLayer(const Layer::ptr& layer)
{
  MShape::ptr output = layer->getShape();
  QSharedPointer<Texture> texture = qSharedPointerDynamicCast<Texture>(layer->getSource());
  if (output.isNull() || texture.isNull())
    return; // unusableLayerReason() says why.

  // Texture layers have no plain quad: a quad is a mesh of four corners.
  if (output->getType() == MShape::Quad)
  {
    const QVector<QPointF> corners = output->getVertices();
    if (corners.size() != QUAD_CORNERS)
      return;
    MShape::ptr mesh(new Mesh(corners.at(0), corners.at(1), corners.at(2), corners.at(3)));
    mesh->setLocked(output->isLocked());
    layer->setShape(mesh);
    output = mesh;
  }

  // The input shape covers the whole image, as for a new layer, so that it looks the same.
  const QRectF frame = texture->getRect();
  MShape::ptr input;
  switch (output->getType())
  {
  case MShape::Mesh:
  {
    QSharedPointer<Mesh> outputMesh = qSharedPointerCast<Mesh>(output);
    Mesh* inputMesh = Util::createMeshForRect(frame);
    inputMesh->resize(outputMesh->nColumns(), outputMesh->nRows());
    input.reset(inputMesh);
    break;
  }
  case MShape::Triangle:
    input.reset(Util::createTriangleForRect(frame));
    break;
  case MShape::Ellipse:
    input.reset(Util::createEllipseForRect(frame));
    break;
  case MShape::Path:
    input.reset(new Path(ShapeGeometry::fitOutlineInRect(output->getVertices(), frame)));
    break;
  default:
    return; // unusableLayerReason() says why.
  }
  layer->setInputShape(input);
}

void ProjectReader::matchInputPath(const Layer::ptr& layer)
{
  const MShape::ptr output = layer->getShape();
  const MShape::ptr input = layer->getInputShape();
  QSharedPointer<Texture> texture = qSharedPointerDynamicCast<Texture>(layer->getSource());
  if (output.isNull() || input.isNull() || texture.isNull() ||
      output->getType() != MShape::Path || input->getType() != MShape::Path ||
      input->nVertices() == output->nVertices())
    return;

  qWarning() << "Layer" << layer->getId() << "has a free shape of" << output->nVertices()
             << "vertices in the output and" << input->nVertices()
             << "in its source: the outline in its source is drawn again from the one in the output.";
  MShape::ptr matched(new Path(ShapeGeometry::fitOutlineInRect(output->getVertices(), texture->getRect())));
  matched->setLocked(input->isLocked());
  layer->setInputShape(matched);
}

Layer::ptr ProjectReader::parseLayer(const QJsonObject& obj)
{
  const QString className = ProjectTypes::typeOf(obj);
  int id            = obj[ProjectLabels::ID].toInt(NULL_UID);

  if (id <= NULL_UID || Layer::getUidAllocator().exists(id))
    return Layer::ptr();

  const QMetaObject* metaObject = MetaObjectRegistry::instance().getMetaObject(className);

  // A colour layer of an earlier version is a texture layer: its source is now a colour
  // generator. It is given an input shape below.
  bool legacyColorLayer = false;
  for (const char* legacyClass : LEGACY_COLOR_LAYER_CLASSES)
    legacyColorLayer = legacyColorLayer
        || className == QLatin1String(legacyClass);
  if (legacyColorLayer)
    metaObject = &TextureLayer::staticMetaObject;

  if (metaObject && metaObject->inherits(&Layer::staticMetaObject))
  {
    Layer::ptr layer(qobject_cast<Layer*>(metaObject->newInstance(Q_ARG(int, id))));
    if (layer.isNull())
    {
      // Registered type that could not be instantiated. Report and bail out
      // instead of dereferencing a null layer.
      qWarning() << "Unable to create layer of type" << className;
      return Layer::ptr();
    }

    // Resolve the source first: reading the shapes may depend on it.
    // The setting knows the key of its value, also in the projects of earlier versions.
    const Setting* sourceSetting = layer->settings()->find(ProjectLabels::SOURCE_ID);
    uid sourceId = obj[Serializable::projectKey(obj, sourceSetting)].toInt(NULL_UID);
    layer->setSource(_manager.getSourceById(sourceId));
    if (layer->getSource().isNull())
    {
      // Missing or incompatible source (eg. a macOS-only Syphon source that
      // was skipped on another platform). Skip the layer rather than keep a
      // layer without a source, which cannot be drawn nor saved.
      qWarning() << "Skipping layer" << id << "of type" << className
                 << ": no compatible source with id" << sourceId;
      return Layer::ptr();
    }

    layer->read(obj);
    if (legacyColorLayer)
      giveInputShapeToColorLayer(layer);
    matchInputPath(layer);

    // A hand-written or damaged file can describe a layer MapMap cannot show.
    // Skip it with a warning, like an unsupported source, rather than crash
    // later when the interface builds its editor.
    const QString problem = unusableLayerReason(layer);
    if (!problem.isEmpty())
    {
      qWarning() << "Skipping layer" << id << ":" << problem;
      return Layer::ptr();
    }
    return layer;
  }
  else
  {
    qWarning() << "Unable to create layer of type" << className;
    return Layer::ptr();
  }
}

}
