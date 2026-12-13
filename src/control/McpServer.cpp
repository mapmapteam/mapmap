/*
 * McpServer.cpp
 *
 * Embedded Model Context Protocol (MCP) server for MapMap.
 *
 * (c) 2026 Alexandre Quessy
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

#include "McpServer.h"
#include "McpAccess.h"

#include <QHttpServer>
#include <QHttpServerRequest>
#include <QHttpServerResponse>
#include <QHostAddress>
#include <QTcpServer>
#include <QJsonDocument>
#include <QMetaObject>
#include <QColor>
#include <QDebug>

#include "MM.h"
#include "Effect.h"
#include "EffectTypes.h"
#include "Element.h"
#include "Source.h"
#include "SourceTypes.h"
#include "Layer.h"
#include "SettingJson.h"
#include "Shape.h"
#include "Path.h"
#include "MappingManager.h"
#include "MainWindow.h"
#include "RemoteSettingWrite.h"

namespace mmp {

namespace {
// Host/Origin values that identify the local machine, used to reject
// DNS-rebinding and cross-origin requests to the control surface.
bool isLoopbackHost(QByteArray host)
{
  host = host.trimmed();
  if (host.startsWith('['))            // IPv6 literal, e.g. [::1]:port
  {
    const int end = host.indexOf(']');
    if (end > 0) host = host.mid(1, end - 1);
  }
  else                                 // host:port
  {
    const int colon = host.indexOf(':');
    if (colon >= 0) host = host.left(colon);
  }
  return host == "localhost" || host == "127.0.0.1" || host == "::1";
}

bool isLoopbackOrigin(QByteArray origin)
{
  const int scheme = origin.indexOf("://");
  if (scheme >= 0) origin = origin.mid(scheme + 3);
  return isLoopbackHost(origin);
}
} // namespace

McpServer::McpServer(MainWindow* mainWindow, QObject* parent)
  : QObject(parent), _mainWindow(mainWindow), _httpServer(nullptr), _port(0), _tokenFromEnvironment(false)
{
  // Per-process shared secret required on every request (see isAuthorized).
  _token = McpAccess::tokenFromEnvironment(&_tokenFromEnvironment);
}

McpServer::~McpServer()
{
  if (!_connectionFile.isEmpty())
    McpAccess::removeConnectionFile(_connectionFile);
  delete _httpServer;
}

quint16 McpServer::start(quint16 port)
{
  // Recreate from scratch so re-binding to a new port is clean.
  delete _httpServer;
  _httpServer = new QHttpServer(this);
  _port = 0;

  _httpServer->route("/mcp", [this](const QHttpServerRequest& request) -> QHttpServerResponse {
    if (request.method() != QHttpServerRequest::Method::Post)
      return QHttpServerResponse("text/plain", QByteArray("Method Not Allowed"),
                                 QHttpServerResponse::StatusCode::MethodNotAllowed);
    if (!isAuthorized(request))
      return QHttpServerResponse("text/plain", QByteArray("Forbidden"),
                                 QHttpServerResponse::StatusCode::Forbidden);
    const QByteArray out = handleRpc(request.body());
    if (out.isEmpty()) // notification: acknowledge with no body
      return QHttpServerResponse(QHttpServerResponse::StatusCode::Accepted);
    return QHttpServerResponse("application/json", out, QHttpServerResponse::StatusCode::Ok);
  });

  // Localhost only — never expose the control surface on all interfaces.
  auto *tcpServer = new QTcpServer(_httpServer);
  if (!tcpServer->listen(QHostAddress::LocalHost, port) || !_httpServer->bind(tcpServer))
  {
    qWarning() << "MCP server failed to bind to port" << port;
    delete _httpServer;
    _httpServer = nullptr;
    return 0;
  }
  _port = tcpServer->serverPort();

  // Tell clients the port and the token through a file only the user can read, not the log.
  const QString path = McpAccess::connectionFilePath();
  _connectionFile = McpAccess::writeConnectionFile(path, _port, _token) ? path : QString();
  return _port;
}

bool McpServer::isListening() const
{
  return _httpServer != nullptr && _port != 0;
}

bool McpServer::isAuthorized(const QHttpServerRequest& request) const
{
  // 1. DNS-rebinding guard: the Host header must name the loopback interface.
  if (!isLoopbackHost(request.value("Host")))
    return false;
  // 2. If a browser sent an Origin, it must be loopback too ("null" is allowed).
  const QByteArray origin = request.value("Origin");
  if (!origin.isEmpty() && origin != "null" && !isLoopbackOrigin(origin))
    return false;
  // 3. Shared-secret bearer token, unless MAPMAP_MCP_TOKEN was set empty to require none.
  if (_token.isEmpty())
    return true;
  return request.value("Authorization") == QByteArray("Bearer ") + _token.toUtf8();
}

QByteArray McpServer::handleRpc(const QByteArray& body)
{
  QJsonParseError parseError;
  const QJsonDocument doc = QJsonDocument::fromJson(body, &parseError);
  if (parseError.error != QJsonParseError::NoError || !doc.isObject())
  {
    const QJsonObject err = makeError(QJsonValue(), -32700, "Parse error");
    return QJsonDocument(err).toJson(QJsonDocument::Compact);
  }

  const QJsonObject request = doc.object();
  // JSON-RPC notifications carry no "id" and expect no response.
  if (!request.contains("id"))
    return QByteArray();

  const QJsonObject response = dispatch(request);
  return QJsonDocument(response).toJson(QJsonDocument::Compact);
}

QJsonObject McpServer::dispatch(const QJsonObject& request)
{
  const QJsonValue id = request.value("id");
  const QString method = request.value("method").toString();
  const QJsonObject params = request.value("params").toObject();

  if (method == "initialize") return makeResult(id, handleInitialize(params));
  if (method == "ping")       return makeResult(id, QJsonObject());
  if (method == "tools/list") return makeResult(id, handleToolsList());
  if (method == "tools/call") return makeResult(id, handleToolsCall(params));

  return makeError(id, -32601, QString("Method not found: %1").arg(method));
}

QJsonObject McpServer::makeResult(const QJsonValue& id, const QJsonValue& result)
{
  QJsonObject o;
  o["jsonrpc"] = "2.0";
  o["id"] = id;
  o["result"] = result;
  return o;
}

QJsonObject McpServer::makeError(const QJsonValue& id, int code, const QString& message)
{
  QJsonObject error;
  error["code"] = code;
  error["message"] = message;
  QJsonObject o;
  o["jsonrpc"] = "2.0";
  o["id"] = id;
  o["error"] = error;
  return o;
}

QJsonObject McpServer::handleInitialize(const QJsonObject& params)
{
  QString protocolVersion = params.value("protocolVersion").toString();
  if (protocolVersion.isEmpty())
    protocolVersion = "2025-06-18";

  QJsonObject capabilities;
  capabilities["tools"] = QJsonObject();

  QJsonObject serverInfo;
  serverInfo["name"] = "MapMap";
  serverInfo["version"] = MM::VERSION;

  QJsonObject result;
  result["protocolVersion"] = protocolVersion;
  result["capabilities"] = capabilities;
  result["serverInfo"] = serverInfo;
  return result;
}

QJsonObject McpServer::handleToolsList() const
{
  QJsonObject result;
  result["tools"] = toolDefinitions();
  return result;
}

// --- Tool dispatch -----------------------------------------------------------

namespace {

/// Reads an array of points, each {"x": x, "y": y} or [x, y]. Returns false when the value is
/// not an array, or when one of its points cannot be read.
bool readPoints(const QJsonValue& value, QVector<QPointF>& points)
{
  if (!value.isArray())
    return false;
  for (const QJsonValue& v : value.toArray())
  {
    if (v.isObject())
    {
      const QJsonObject pt = v.toObject();
      if (!pt.value("x").isDouble() || !pt.value("y").isDouble())
        return false;
      points.append(QPointF(pt.value("x").toDouble(), pt.value("y").toDouble()));
    }
    else if (v.isArray() && v.toArray().size() == 2 && v.toArray().at(0).isDouble() && v.toArray().at(1).isDouble())
      points.append(QPointF(v.toArray().at(0).toDouble(), v.toArray().at(1).toDouble()));
    else
      return false;
  }
  return true;
}

/// The numbers that give the handles of a vertex: in x, in y, out x, out y.
const int HANDLE_NUMBERS = 4;

/// Reads the handles of the vertices of a free shape, each [in x, in y, out x, out y]. Returns
/// false when the value is not an array of such entries, one per vertex.
bool readHandles(const QJsonValue& value, int nVertices, QVector<QPointF>& handlesIn,
                 QVector<QPointF>& handlesOut)
{
  if (!value.isArray() || value.toArray().size() != nVertices)
    return false;
  for (const QJsonValue& v : value.toArray())
  {
    const QJsonArray numbers = v.toArray();
    if (numbers.size() != HANDLE_NUMBERS)
      return false;
    for (const QJsonValue& number : numbers)
      if (!number.isDouble())
        return false;
    handlesIn << QPointF(numbers.at(0).toDouble(), numbers.at(1).toDouble());
    handlesOut << QPointF(numbers.at(2).toDouble(), numbers.at(3).toDouble());
  }
  return true;
}

QJsonObject textResult(const QString& text, bool isError = false)
{
  QJsonObject content;
  content["type"] = "text";
  content["text"] = text;
  QJsonArray contents;
  contents.append(content);
  QJsonObject result;
  result["content"] = contents;
  result["isError"] = isError;
  return result;
}

QJsonObject jsonResult(const QJsonObject& data)
{
  QJsonObject result = textResult(QString::fromUtf8(QJsonDocument(data).toJson(QJsonDocument::Compact)));
  result["structuredContent"] = data;
  return result;
}

} // namespace

QJsonObject McpServer::handleToolsCall(const QJsonObject& params)
{
  const QString name = params.value("name").toString();
  const QJsonObject args = params.value("arguments").toObject();
  MappingManager& mm = _mainWindow->getMappingManager();

  // A tool may change what is displayed: keep the canvases redrawn for a while.
  _mainWindow->notifyActivity();

  // ---- Playback / project ----
  if (name == "play")    { _mainWindow->play();    return textResult("Playback started."); }
  if (name == "pause")   { _mainWindow->pause();   return textResult("Playback paused."); }
  if (name == "rewind")  { _mainWindow->rewind();  return textResult("Rewound to start."); }
  if (name == "quit")
  {
    // Nobody may be there to answer the question to save: never ask it.
    const bool discardChanges = args.value("discard_changes").toBool(false);
    if (!discardChanges && _mainWindow->isWindowModified())
      return textResult("The project has unsaved changes: save it with save_project, "
                        "or call quit with discard_changes set to true to lose them.", true);
    // Defer so we can still send the HTTP response.
    MainWindow* window = _mainWindow;
    QMetaObject::invokeMethod(window, [window, discardChanges]() { window->requestQuit(discardChanges); },
                              Qt::QueuedConnection);
    return textResult(discardChanges ? "Quitting MapMap without saving." : "Quitting MapMap.");
  }
  if (name == "clear_project") { _mainWindow->clearProject(); return textResult("Project cleared."); }
  if (name == "load_project")
  {
    const QString path = args.value("path").toString();
    if (path.isEmpty()) return textResult("Missing required argument 'path'.", true);
    const bool ok = _mainWindow->loadFile(path);
    return textResult(ok ? QString("Loaded project: %1").arg(path)
                         : QString("Failed to load project: %1").arg(path), !ok);
  }
  if (name == "save_project")
  {
    const QString path = args.value("path").toString();
    if (path.isEmpty()) return textResult("Missing required argument 'path'.", true);
    const bool ok = _mainWindow->saveFile(path);
    return textResult(ok ? QString("Saved project: %1").arg(path)
                         : QString("Failed to save project: %1").arg(path), !ok);
  }
  if (name == "set_fps")
  {
    const qreal fps = args.value("fps").toDouble();
    if (fps <= 0) return textResult("'fps' must be greater than 0.", true);
    _mainWindow->setFramesPerSecond(fps);
    return textResult(QString("Frame rate set to %1 fps.").arg(_mainWindow->framesPerSecond()));
  }

  // ---- Sources ----
  if (name == "create_color_source")
  {
    const QColor color(args.value("color").toString());
    if (!color.isValid())
      return textResult("Invalid 'color' (use e.g. \"#ff0000\" or \"red\").", true);
    if (!_mainWindow->addColorSource(color))
      return textResult("Failed to create color source.", true);
    return jsonResult(sourceSummary(_mainWindow->getCurrentSourceId()));
  }
  if (name == "create_media_source")
  {
    const QString uri = args.value("uri").toString();
    if (uri.isEmpty()) return textResult("Missing required argument 'uri'.", true);
    const bool isImage = args.value("is_image").toBool(false);
    if (!_mainWindow->importMediaFile(uri, isImage, false))
      return textResult(QString("Failed to import media: %1").arg(uri), true);
    return jsonResult(sourceSummary(_mainWindow->getCurrentSourceId()));
  }
  if (name == "create_layer")
  {
    const int sourceId = static_cast<int>(args.value("source_id").toInteger(0));
    if (mm.getSourceById(sourceId).isNull())
      return textResult(QString("No source with id %1.").arg(sourceId), true);
    const QString shape = args.value("shape").toString("quad").toLower();

    // Select the source so addTriangle/addMesh/addEllipse use it.
    _mainWindow->setCurrentSource(sourceId);

    if (shape == "triangle")       _mainWindow->addTriangle();
    else if (shape == "quad")      _mainWindow->addMesh();
    else if (shape == "ellipse")   _mainWindow->addEllipse();
    else if (shape == "path")
    {
      PathData data;
      if (!readPoints(args.value("vertices"), data.vertices) || data.vertices.size() < Path::MIN_VERTICES)
        return textResult(QString("A free shape ('path') needs 'vertices': an array of %1 points or more, "
                                  "each {\"x\": x, \"y\": y} or [x, y].").arg(Path::MIN_VERTICES), true);
      if (args.contains("handles")
          && !readHandles(args.value("handles"), data.vertices.size(), data.handlesIn, data.handlesOut))
        return textResult("'handles' needs one entry per vertex, each [in x, in y, out x, out y]: the handles "
                          "coming into the vertex and leaving it, as offsets from it.", true);
      if (!_mainWindow->addFreeShape(data))
        return textResult("Failed to create layer.", true);
    }
    else return textResult(QString("Unknown shape '%1'. Use triangle, quad, ellipse or path.").arg(shape), true);

    const int layerId = static_cast<int>(_mainWindow->getCurrentLayerId());
    if (layerId == 0) return textResult("Failed to create layer.", true);
    return jsonResult(layerSummary(layerId));
  }
  if (name == "delete_source")
  {
    const int id = static_cast<int>(args.value("id").toInteger(0));
    if (mm.getSourceById(id).isNull()) return textResult(QString("No source with id %1.").arg(id), true);
    _mainWindow->deleteSource(id);
    return textResult(QString("Deleted source %1.").arg(id));
  }
  if (name == "skip_source")
  {
    const int id = static_cast<int>(args.value("id").toInteger(0));
    Source::ptr source = mm.getSourceById(id);
    if (source.isNull()) return textResult(QString("No source with id %1.").arg(id), true);
    if (!args.value("seconds").isDouble()) return textResult("Missing required number 'seconds'.", true);
    Video* video = qobject_cast<Video*>(source.data());
    if (!video || video->isCamera())
      return textResult(QString("Source %1 is not a video file: it cannot be sought.").arg(id), true);
    if (!video->skip(args.value("seconds").toDouble()))
      return textResult(QString("Could not skip in source %1.").arg(id), true);
    _mainWindow->updateCanvases();
    return textResult(QString("Source %1 skipped to %2 s.").arg(id).arg(video->position()));
  }

  // ---- Layers ----
  if (name == "delete_layer")
  {
    const int id = static_cast<int>(args.value("id").toInteger(0));
    if (mm.getLayerById(id).isNull()) return textResult(QString("No layer with id %1.").arg(id), true);
    _mainWindow->deleteLayer(id);
    return textResult(QString("Deleted layer %1.").arg(id));
  }
  if (name == "duplicate_layer")
  {
    const int id = static_cast<int>(args.value("id").toInteger(0));
    if (mm.getLayerById(id).isNull()) return textResult(QString("No layer with id %1.").arg(id), true);
    _mainWindow->duplicateLayer(id);
    return textResult(QString("Duplicated layer %1.").arg(id));
  }
  if (name == "move_layer")
  {
    const int id = static_cast<int>(args.value("id").toInteger(0));
    if (mm.getLayerById(id).isNull()) return textResult(QString("No layer with id %1.").arg(id), true);
    const qint64 index = args.value("index").toInteger(-1);
    if (index < 0 || index >= mm.nLayers() || !_mainWindow->moveLayer(id, int(index)))
      return textResult(QString("Expected a layer index between 0 and %1.").arg(mm.nLayers() - 1), true);
    return textResult(QString("Moved layer %1 to index %2.").arg(id).arg(index));
  }
  if (name == "set_layer_visible" || name == "set_layer_solo" || name == "set_layer_locked")
  {
    const int id = static_cast<int>(args.value("id").toInteger(0));
    if (mm.getLayerById(id).isNull()) return textResult(QString("No layer with id %1.").arg(id), true);
    const bool value = args.value("value").toBool();
    if (name == "set_layer_visible")     _mainWindow->setLayerVisible(id, value);
    else if (name == "set_layer_solo")   _mainWindow->setLayerSolo(id, value);
    else                                 _mainWindow->setLayerLocked(id, value);
    return jsonResult(layerSummary(id));
  }

  // ---- Groups ----
  if (name == "list_groups")
  {
    QJsonArray groups;
    for (const Group::ptr& group : mm.getGroups())
      groups.append(groupSummary(group->getId()));
    QJsonObject result;
    result["groups"] = groups;
    return jsonResult(result);
  }
  if (name == "create_group")
  {
    const uid groupId = _mainWindow->createGroup(args.value("name").toString());
    if (groupId == NULL_UID) return textResult("Failed to create the group.", true);
    return jsonResult(groupSummary(groupId));
  }
  if (name == "delete_group")
  {
    const int id = static_cast<int>(args.value("id").toInteger(0));
    if (mm.getGroupById(id).isNull()) return textResult(QString("No group with id %1.").arg(id), true);
    const bool keepLayers = args.value("keep_layers").toBool(false);
    _mainWindow->deleteGroup(id, !keepLayers);
    return textResult(keepLayers ? QString("Deleted group %1; its layers stay.").arg(id)
                                 : QString("Deleted group %1 and its layers.").arg(id));
  }

  if (name == "set_vertices")
  {
    const int id = static_cast<int>(args.value("id").toInteger(0));
    Layer::ptr layer = mm.getLayerById(id);
    if (layer.isNull()) return textResult(QString("No layer with id %1.").arg(id), true);
    QVector<QPointF> points;
    if (!readPoints(args.value("vertices"), points) || points.isEmpty())
      return textResult("Missing or empty 'vertices' array.", true);
    MShape::ptr shape = layer->getShape();
    if (shape.isNull()) return textResult("Layer has no shape.", true);
    if (Path* path = qobject_cast<Path*>(shape.data()))
    {
      if (points.size() < Path::MIN_VERTICES)
        return textResult(QString("A free shape needs %1 vertices or more, got %2.")
                          .arg(Path::MIN_VERTICES).arg(points.size()), true);
      path->setVerticesOrTransform(points);
    }
    else
    {
      if (points.size() != shape->nVertices())
        return textResult(QString("Expected %1 vertices, got %2.").arg(shape->nVertices()).arg(points.size()), true);
      shape->setVertices(points);
    }
    shape->build();
    _mainWindow->updateCanvases();
    return textResult(QString("Set %1 vertices on layer %2.").arg(points.size()).arg(id));
  }

  // ---- Generic property set ----
  if (name == "set_property")
  {
    const QString kind = args.value("kind").toString();
    const int id = static_cast<int>(args.value("id").toInteger(0));
    const QString property = args.value("property").toString();
    const QVariant value = args.value("value").toVariant();

    // The project itself has settings too, such as "performance", and no id.
    const bool project = kind == "project";
    QSharedPointer<Element> element;
    if (kind == "source")     element = mm.getSourceById(id);
    else if (kind == "layer") element = mm.getLayerById(id);
    else if (kind == "group") element = mm.getGroupById(id);
    else if (!project) return textResult("'kind' must be \"source\", \"layer\", \"group\" or \"project\".", true);

    if (!project && element.isNull()) return textResult(QString("No %1 with id %2.").arg(kind).arg(id), true);
    if (property.isEmpty()) return textResult("Missing required argument 'property'.", true);

    const QString owner = project ? kind : QString("%1 %2").arg(kind).arg(id);
    SettingNode* node = (project ? mm.settings() : element->settings())->findNode(property);
    if (!node) return textResult(QString("No setting '%1' on %2.").arg(property, owner), true);
    if (node->kind() != SettingNode::SettingKind)
      return textResult(QString("'%1' is a %2, not a setting: use list_settings to find the settings below it.")
                        .arg(property, node->kind() == SettingNode::GroupKind ? "group" : "list"), true);
    Setting* setting = static_cast<Setting*>(node);
    if (setting->info().isReadOnly())
      return textResult(QString("Setting '%1' is read-only.").arg(property), true);

    // A point or a range is given as an array of two numbers; anything else as one value.
    const QVariantList arguments = (value.typeId() == QMetaType::QVariantList) ? value.toList() : QVariantList { value };

    const bool written = project ? setting->setFromArguments(arguments)
                                 : writeRemoteSetting(*element, setting, arguments, sameMediaSourceAllowed());
    if (!written)
      return textResult(QString("Could not set '%1' on %2: value refused.").arg(property, owner), true);
    _mainWindow->updateCanvases();
    return textResult(QString("Set %1 property '%2'.").arg(owner, property));
  }

  // ---- Effects ----
  if (name == "list_effect_types")
  {
    QJsonArray types;
    for (const EffectTypeInfo* type : EffectTypeRegistry::instance().types())
    {
      QJsonObject o;
      o["type"] = type->id;
      o["name"] = type->name ? type->name() : type->id;
      if (type->description)
        o["description"] = type->description();
      // Its category, as the first of the CATEGORIES of its file names it: its family in the menus.
      if (!type->family.isEmpty())
        o["category"] = type->family;
      types.append(o);
    }
    QJsonObject result;
    result["effect_types"] = types;
    return jsonResult(result);
  }
  if (name == "add_effect" || name == "remove_effect" || name == "move_effect")
  {
    const QString kind = args.value("kind").toString();
    const int id = static_cast<int>(args.value("id").toInteger(0));
    LinkTarget::ElementKind elementKind = LinkTarget::LayerElement;
    QSharedPointer<Element> element;
    if (kind == "source")     { element = mm.getSourceById(id); elementKind = LinkTarget::SourceElement; }
    else if (kind == "layer") element = mm.getLayerById(id);
    else if (kind == "group") { element = mm.getGroupById(id); elementKind = LinkTarget::GroupElement; }
    else return textResult("'kind' must be \"source\", \"layer\" or \"group\".", true);
    if (element.isNull()) return textResult(QString("No %1 with id %2.").arg(kind).arg(id), true);

    if (name == "add_effect")
    {
      const QString type = args.value("type").toString();
      if (!EffectTypeRegistry::instance().find(type))
        return textResult(QString("Unknown effect type '%1': see list_effect_types.").arg(type), true);
      // A group would keep the effect without drawing it: say why instead.
      if (elementKind == LinkTarget::GroupElement)
      {
        if (!EffectTypeRegistry::instance().canDraw(type, *element))
          return textResult(QString("A group takes only the effects that change the color of each pixel, "
                                    "such as Colorize or Invert: '%1' reads other pixels. Put it on a layer "
                                    "or a source.").arg(type), true);
      }
      // At the end by default; a rank outside the list is brought back into it.
      const int index = args.contains("index") ? static_cast<int>(args.value("index").toInteger(0)) : INT_MAX;
      const uid effectId = _mainWindow->addEffect(elementKind, id, type, index);
      if (effectId == NULL_UID) return textResult("Failed to add the effect.", true);
      return jsonResult(effectSummary(element->effectById(effectId).data()));
    }

    const int effectId = static_cast<int>(args.value("effect_id").toInteger(0));
    if (name == "move_effect")
    {
      if (!args.contains("index"))
        return textResult("'index' is required: the rank to move the effect to, from 0 at the top.", true);
      const int index = static_cast<int>(args.value("index").toInteger(0));
      if (!_mainWindow->moveEffect(elementKind, id, effectId, index))
        return textResult(QString("The %1 %2 has no effect with id %3.").arg(kind).arg(id).arg(effectId), true);
      QJsonArray order;
      for (const Effect::ptr& effect : element->effects())
        order.append(static_cast<qint64>(effect->getId()));
      QJsonObject result;
      result["effects"] = order;
      return jsonResult(result);
    }
    if (!_mainWindow->removeEffect(elementKind, id, effectId))
      return textResult(QString("The %1 %2 has no effect with id %3.").arg(kind).arg(id).arg(effectId), true);
    return textResult(QString("Removed effect %1 from %2 %3.").arg(effectId).arg(kind).arg(id));
  }

  // ---- Read-back ----
  if (name == "get_state")
  {
    QJsonObject state;
    state["playing"] = _mainWindow->isPlaying();
    state["fps"] = _mainWindow->framesPerSecond();
    state["nSources"] = mm.nSources();
    state["nLayers"] = mm.nLayers();
    state["nGroups"] = mm.nGroups();
    state["performance"] = mm.isPerformanceMode();
    state["currentSourceId"] = static_cast<qint64>(_mainWindow->getCurrentSourceId());
    state["currentLayerId"] = static_cast<qint64>(_mainWindow->getCurrentLayerId());
    return jsonResult(state);
  }
  if (name == "list_sources")
  {
    QJsonArray sources;
    for (int i = 0; i < mm.nSources(); ++i)
    {
      Source::ptr source = mm.getSource(i);
      if (!source.isNull()) sources.append(sourceSummary(source->getId()));
    }
    QJsonObject result;
    result["sources"] = sources;
    return jsonResult(result);
  }
  if (name == "list_layers")
  {
    QJsonArray layers;
    for (int i = 0; i < mm.nLayers(); ++i)
    {
      Layer::ptr layer = mm.getLayer(i);
      if (!layer.isNull()) layers.append(layerSummary(layer->getId()));
    }
    QJsonObject result;
    result["layers"] = layers;
    return jsonResult(result);
  }
  if (name == "get_source")
  {
    const int id = static_cast<int>(args.value("id").toInteger(0));
    Source::ptr source = mm.getSourceById(id);
    if (source.isNull()) return textResult(QString("No source with id %1.").arg(id), true);
    return jsonResult(elementProperties(source.data()));
  }
  if (name == "list_settings")
  {
    const QString kind = args.value("kind").toString();
    const int id = static_cast<int>(args.value("id").toInteger(0));
    QSharedPointer<Element> element;
    if (kind == "source")     element = mm.getSourceById(id);
    else if (kind == "layer") element = mm.getLayerById(id);
    else if (kind == "group") element = mm.getGroupById(id);
    else if (kind != "project") return textResult("'kind' must be \"source\", \"layer\", \"group\" or \"project\".", true);
    if (kind != "project" && element.isNull()) return textResult(QString("No %1 with id %2.").arg(kind).arg(id), true);
    QJsonObject result;
    result["settings"] = describeSettings(kind == "project" ? mm.settings() : element->settings());
    return jsonResult(result);
  }
  if (name == "get_layer")
  {
    const int id = static_cast<int>(args.value("id").toInteger(0));
    Layer::ptr layer = mm.getLayerById(id);
    if (layer.isNull()) return textResult(QString("No layer with id %1.").arg(id), true);
    QJsonObject properties = elementProperties(layer.data());
    // The effects of its group that act on it, after its own.
    QJsonArray fromGroup;
    if (const Group::ptr group = layer->getGroup())
      for (const Effect* effect : group->activeEffects())
        fromGroup.append(static_cast<qint64>(effect->getId()));
    properties["group_effect_ids"] = fromGroup;
    return jsonResult(properties);
  }

  return textResult(QString("Unknown tool: %1").arg(name), true);
}

// --- Read-back helpers -------------------------------------------------------

QJsonObject McpServer::sourceSummary(int sourceId) const
{
  QJsonObject o;
  Source::ptr source = _mainWindow->getMappingManager().getSourceById(sourceId);
  if (source.isNull()) return o;
  o["id"] = static_cast<qint64>(source->getId());
  o["name"] = source->getName();
  o["opacity"] = source->getOpacity();
  o["locked"] = source->isLocked();
  // Its type, as in project files, and its category, as a menu groups the types.
  const SourceTypeInfo* type = SourceTypeRegistry::instance().typeOf(source.data());
  o["type"] = source->typeName();
  o["category"] = SourceTypeInfo::categoryWord(type ? type->kind : SourceTypeInfo::Unknown);
  return o;
}

QJsonObject McpServer::layerSummary(int layerId) const
{
  QJsonObject o;
  Layer::ptr layer = _mainWindow->getMappingManager().getLayerById(layerId);
  if (layer.isNull()) return o;
  o["id"] = static_cast<qint64>(layer->getId());
  o["name"] = layer->getName();
  o["visible"] = layer->isVisible();
  o["solo"] = layer->isSolo();
  o["locked"] = layer->isLocked();
  o["depth"] = layer->getDepth();
  o["opacity"] = layer->getOpacity();
  o[ProjectLabels::BLEND] = blendModeId(layer->getBlendMode());
  // 0 when the layer is in no group.
  o[ProjectLabels::GROUP_ID] = static_cast<qint64>(layer->getGroupId());
  o[ProjectLabels::SOURCE_ID] = layer->getSource().isNull() ? -1 : static_cast<qint64>(layer->getSourceId());
  return o;
}

QJsonObject McpServer::groupSummary(int groupId) const
{
  QJsonObject o;
  const MappingManager& mm = _mainWindow->getMappingManager();
  Group::ptr group = mm.getGroupById(groupId);
  if (group.isNull()) return o;
  o["id"] = static_cast<qint64>(group->getId());
  o["name"] = group->getName();
  o["visible"] = group->isVisible();
  o["solo"] = group->isSolo();
  o["collapsed"] = group->isCollapsed();
  o["locked"] = group->isLocked();
  o["opacity"] = group->getOpacity();
  o["depth"] = mm.getGroupDepth(group->getId());
  QJsonArray layers;
  for (const Layer::ptr& layer : mm.getGroupLayers(group->getId()))
    layers.append(static_cast<qint64>(layer->getId()));
  o["layer_ids"] = layers;
  // Its effects, as get_layer gives those of a layer: they act on each of its layers.
  QJsonArray effects;
  for (const Effect::ptr& effect : group->effects())
    effects.append(effectSummary(effect.data()));
  o[ProjectLabels::EFFECTS] = effects;
  return o;
}

QJsonObject McpServer::elementProperties(Element* element) const
{
  if (!element)
    return QJsonObject();
  QJsonObject properties = settingValues(element->settings());
  QJsonArray effects;
  for (const Effect::ptr& effect : element->effects())
    effects.append(effectSummary(effect.data()));
  properties[ProjectLabels::EFFECTS] = effects;
  return properties;
}

QJsonObject McpServer::effectSummary(Effect* effect) const
{
  QJsonObject o;
  if (!effect)
    return o;
  o["id"] = static_cast<qint64>(effect->getId());
  o["type"] = effect->typeName();
  o["name"] = effect->effectName();
  o["enabled"] = effect->isEnabled();
  // The settings are reached by set_property at this path, followed by their ids.
  o["path"] = QStringLiteral("%1/%2").arg(QLatin1String(ProjectLabels::EFFECT)).arg(effect->getId());
  o["settings"] = settingValues(effect->settings());
  return o;
}

// --- Tool catalogue ----------------------------------------------------------

QJsonArray McpServer::toolDefinitions() const
{
  auto tool = [](const QString& name, const QString& description, const QJsonObject& properties,
                 const QJsonArray& required) {
    QJsonObject schema;
    schema["type"] = "object";
    schema["properties"] = properties;
    if (!required.isEmpty()) schema["required"] = required;
    QJsonObject t;
    t["name"] = name;
    t["description"] = description;
    t["inputSchema"] = schema;
    return t;
  };
  auto prop = [](const QString& type, const QString& description) {
    QJsonObject p;
    p["type"] = type;
    p["description"] = description;
    return p;
  };

  QJsonArray tools;

  tools.append(tool("play", "Start playback of all sources. To play or pause one video alone, "
                    "set its 'playing' setting with set_property.", QJsonObject(), QJsonArray()));
  tools.append(tool("pause", "Pause playback of all sources. To pause one video alone, "
                    "set its 'playing' setting to false with set_property.", QJsonObject(), QJsonArray()));
  tools.append(tool("rewind", "Rewind all sources to the start. To move one video to a moment, "
                    "set its 'position' setting (in seconds) with set_property.", QJsonObject(), QJsonArray()));
  tools.append(tool("quit",
                    "Quit the MapMap application. Refused when the project has unsaved changes, "
                    "unless discard_changes is true: save it first with save_project.",
                    QJsonObject{
                      {"discard_changes", prop("boolean", "True to quit without saving the changes, "
                                                          "which are lost. False by default.")}
                    },
                    QJsonArray()));
  tools.append(tool("clear_project", "Clear all sources and layers from the project.",
                    QJsonObject(), QJsonArray()));

  tools.append(tool("load_project", "Load a MapMap project from a file path.",
                    QJsonObject{{"path", prop("string", "Absolute path to the .mmp project file.")}},
                    QJsonArray{"path"}));
  tools.append(tool("save_project", "Save the current project to a file path.",
                    QJsonObject{{"path", prop("string", "Absolute path to write the .mmp project file.")}},
                    QJsonArray{"path"}));
  tools.append(tool("set_fps", "Set the playback frame rate.",
                    QJsonObject{{"fps", prop("number", "Frames per second (> 0).")}},
                    QJsonArray{"fps"}));

  tools.append(tool("create_color_source", "Create a colour generator, a source of one plain colour. Returns the new source.",
                    QJsonObject{{"color", prop("string", "Colour as \"#rrggbb\" or a named colour.")}},
                    QJsonArray{"color"}));
  tools.append(tool("create_media_source",
                    "Import an image or video file as a source. Returns the new source.",
                    QJsonObject{
                      {"uri", prop("string", "Absolute path to the media file.")},
                      {"is_image", prop("boolean", "True for an image, false for a video (default false).")}
                    },
                    QJsonArray{"uri"}));
  tools.append(tool("create_layer",
                    "Create a layer with a given shape for a source. Returns the new layer.",
                    QJsonObject{
                      {"source_id", prop("integer", "Source id to use.")},
                      {"shape", prop("string", "Shape type: \"triangle\", \"quad\", \"ellipse\" or \"path\", a free "
                                               "shape through the given vertices (default \"quad\").")},
                      {"vertices", QJsonObject{{"type", "array"}, {"description", "For \"path\" only: its points in the "
                        "output, three or more, each {x, y} or [x, y]. Its sides may cross; everything they surround "
                        "is filled. The part of the image it shows is the same outline, the largest that fits in the image."}}},
                      {"handles", QJsonObject{{"type", "array"}, {"description", "For \"path\" only, optional: one entry "
                        "per vertex, [in x, in y, out x, out y], its handle coming in and its handle leaving, as offsets "
                        "from it. The side from a vertex to the next is the Bézier curve through the handle leaving the "
                        "first and the one coming into the second; [0, 0, 0, 0] makes a corner. Without it, every side "
                        "is straight."}}}
                    },
                    QJsonArray{"source_id", "shape"}));
  tools.append(tool("delete_source", "Delete a source and its associated layers.",
                    QJsonObject{{"id", prop("integer", "Source id.")}}, QJsonArray{"id"}));
  tools.append(tool("skip_source", "Move a video source forward by a number of seconds, or back when "
                    "it is negative. get_source gives its 'position' and 'duration', in seconds.",
                    QJsonObject{
                      {"id", prop("integer", "Source id.")},
                      {"seconds", prop("number", "Seconds to move by; negative to move back.")}
                    },
                    QJsonArray{"id", "seconds"}));

  tools.append(tool("delete_layer", "Delete a layer.",
                    QJsonObject{{"id", prop("integer", "Layer id.")}}, QJsonArray{"id"}));
  tools.append(tool("duplicate_layer", "Duplicate a layer.",
                    QJsonObject{{"id", prop("integer", "Layer id.")}}, QJsonArray{"id"}));
  tools.append(tool("move_layer", "Move a layer to a new stacking index.",
                    QJsonObject{
                      {"id", prop("integer", "Layer id.")},
                      {"index", prop("integer", "Target index (0 = top).")}
                    },
                    QJsonArray{"id", "index"}));
  tools.append(tool("set_layer_visible", "Show or hide a layer. Returns the layer.",
                    QJsonObject{
                      {"id", prop("integer", "Layer id.")},
                      {"value", prop("boolean", "Visible if true.")}
                    },
                    QJsonArray{"id", "value"}));
  tools.append(tool("set_layer_solo", "Set a layer's solo state. Returns the layer.",
                    QJsonObject{
                      {"id", prop("integer", "Layer id.")},
                      {"value", prop("boolean", "Solo if true.")}
                    },
                    QJsonArray{"id", "value"}));
  tools.append(tool("set_layer_locked", "Lock or unlock a layer. Returns the layer.",
                    QJsonObject{
                      {"id", prop("integer", "Layer id.")},
                      {"value", prop("boolean", "Locked if true.")}
                    },
                    QJsonArray{"id", "value"}));

  tools.append(tool("list_groups",
                    "List the groups of layers, from the top of the stack: id, name, visible, solo, locked, "
                    "opacity, depth (the number of layers above the group), layer_ids (its layers, from the top) and "
                    "effects (they act on each of its layers, after the layer's own). "
                    "A layer is shown when its eye and that of its group are open; it is locked when it or its group "
                    "is; its opacity is multiplied by that of its group; a group in solo puts its layers in solo.",
                    QJsonObject(), QJsonArray()));
  tools.append(tool("create_group",
                    "Create a group without layers, on top of the stack. Put a layer in it with set_property: kind "
                    "\"layer\", property \"group_id\", value the id of the group (0 takes it out of its group). "
                    "Its other settings are set with set_property, kind \"group\". Returns the group.",
                    QJsonObject{{"name", prop("string", "Name of the group; \"Group <id>\" when absent.")}},
                    QJsonArray()));
  tools.append(tool("delete_group",
                    "Delete a group and its layers, or only the group, its layers staying where they are.",
                    QJsonObject{
                      {"id", prop("integer", "Group id.")},
                      {"keep_layers", prop("boolean", "Keep the layers of the group, out of any group, if true.")}
                    },
                    QJsonArray{"id"}));

  tools.append(tool("set_vertices",
                    "Set the output vertices of a layer's shape.",
                    QJsonObject{
                      {"id", prop("integer", "Layer id.")},
                      {"vertices", QJsonObject{{"type", "array"}, {"description", "Array of {x, y} points. Count must match shape (3 for triangle, 4 for quad); a free shape (path) takes three or more. Moving, rotating or uniformly scaling the whole free shape keeps its source outline in place. Edits to its outline carry over to the source."}}}
                    },
                    QJsonArray{"id", "vertices"}));
  tools.append(tool("set_property",
                    "Set a setting of a source, a layer, a group or the project itself (e.g. name, opacity, color, uri, group_id, or a path such as output/vertices/0; see list_settings). A point or a range takes an array of two numbers. The project has no id; its setting performance (true or false) puts it in performance mode, where the shapes cannot be moved from the interface, the keys or controllers, but still can be by MCP and OSC.",
                    QJsonObject{
                      {"kind", prop("string", "\"source\", \"layer\", \"group\" or \"project\".")},
                      {"id", prop("integer", "Element id; ignored for the project.")},
                      {"property", prop("string", "Setting name or path.")},
                      {"value", QJsonObject{{"description", "Property value (type depends on the property)."}}}
                    },
                    QJsonArray{"kind", "property", "value"}));

  tools.append(tool("list_effect_types",
                    "List the kinds of effects that can be put on a source, a layer or a group, with the category each is "
                    "shown in: Color, Keying, Geometry, Stylize.",
                    QJsonObject(), QJsonArray()));
  tools.append(tool("add_effect",
                    "Put an effect on a source (all its shapes change), on a layer (only its shape changes) or on a "
                    "group (each of its layers changes, after its own effects; a group takes only the effects "
                    "that change the color of each pixel, the Color category and Luma Key). The effects of an "
                    "element apply one after the other, from the top of their list: each reads the image the "
                    "one above gave. Returns the effect: its settings are set with set_property at its path, "
                    "such as effect/3/saturation.",
                    QJsonObject{
                      {"kind", prop("string", "\"source\", \"layer\" or \"group\".")},
                      {"id", prop("integer", "Element id.")},
                      {"type", prop("string", "Effect type, from list_effect_types.")},
                      {"index", prop("integer", "Rank in the list, from 0 at the top; at the end when left out.")}
                    },
                    QJsonArray{"kind", "id", "type"}));
  tools.append(tool("remove_effect",
                    "Remove an effect from a source, a layer or a group, with the links to its settings.",
                    QJsonObject{
                      {"kind", prop("string", "\"source\", \"layer\" or \"group\".")},
                      {"id", prop("integer", "Element id.")},
                      {"effect_id", prop("integer", "Effect id, from get_source, get_layer or list_groups.")}
                    },
                    QJsonArray{"kind", "id", "effect_id"}));
  tools.append(tool("move_effect",
                    "Move an effect of a source, a layer or a group to another rank of its list; its settings and the "
                    "links to them follow it. Returns the ids of the effects, in their new order.",
                    QJsonObject{
                      {"kind", prop("string", "\"source\", \"layer\" or \"group\".")},
                      {"id", prop("integer", "Element id.")},
                      {"effect_id", prop("integer", "Effect id, from get_source, get_layer or list_groups.")},
                      {"index", prop("integer", "The new rank, from 0 at the top; kept within the list.")}
                    },
                    QJsonArray{"kind", "id", "effect_id", "index"}));

  tools.append(tool("get_state",
                    "Get overall state: playing, fps, counts, current selection, and performance (true in performance mode).",
                    QJsonObject(), QJsonArray()));
  tools.append(tool("list_sources", "List all sources with their summary fields: id, name, opacity, locked, "
                    "type (as in project files, such as \"mapmap:video\" or \"mapmap.shaders:checker.fs\") and "
                    "category (\"video\", \"image\", \"live\", \"generator\" or \"unknown\").",
                    QJsonObject(), QJsonArray()));
  tools.append(tool("list_layers", "List all layers, from the top, with their summary fields, among which "
                    "group_id: the id of its group, or 0.",
                    QJsonObject(), QJsonArray()));
  tools.append(tool("list_settings",
                    "List every setting of a source, a layer, a group or the project itself with its path, type, value, bounds, unit and options. "
                    "Values and bounds are in the stored range, which set_property takes: an opacity goes from 0 to 1. "
                    "displayScale, when given, is the factor to the number shown to the user (100 for a percentage). "
                    "active: false marks a setting that another one makes meaningless for now, such as a third colour "
                    "while only two are used: it can still be set, and counts again once the other setting allows it.",
                    QJsonObject{
                      {"kind", prop("string", "\"source\", \"layer\", \"group\" or \"project\".")},
                      {"id", prop("integer", "Element id; ignored for the project.")}
                    },
                    QJsonArray{"kind"}));
  tools.append(tool("get_source", "Get all properties of a source, and its effects.",
                    QJsonObject{{"id", prop("integer", "Source id.")}}, QJsonArray{"id"}));
  tools.append(tool("get_layer", "Get all properties of a layer, its effects, and group_effect_ids: the effects of "
                    "its group that act on it, after its own.",
                    QJsonObject{{"id", prop("integer", "Layer id.")}}, QJsonArray{"id"}));

  return tools;
}

}
