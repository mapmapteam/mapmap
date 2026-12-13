/*
 * McpServer.h
 *
 * Embedded Model Context Protocol (MCP) server for MapMap.
 *
 * Exposes MapMap's control surface (sources, layers, playback, project I/O)
 * to MCP clients over a local HTTP endpoint speaking JSON-RPC 2.0. Runs on the
 * GUI thread's event loop, so tool handlers call into MainWindow directly.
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

#pragma once

#include <QObject>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonValue>

QT_BEGIN_NAMESPACE
class QHttpServer;
class QHttpServerRequest;
QT_END_NAMESPACE

namespace mmp {

class Effect;

class MainWindow;

/**
 * Embedded MCP server exposing MapMap over local HTTP (JSON-RPC 2.0).
 * The endpoint is POST http://localhost:<port>/mcp.
 */
class McpServer : public QObject {
  Q_OBJECT

public:
  explicit McpServer(MainWindow* mainWindow, QObject* parent = nullptr);
  ~McpServer();

  /// Starts listening on localhost:<port>. Returns the bound port, or 0 on failure.
  quint16 start(quint16 port);

  /// True when the HTTP server is bound and listening.
  bool isListening() const;

  /// Currently bound port (0 if not listening).
  quint16 port() const { return _port; }

  /// Bearer token that every request must present in its Authorization header; empty when none is required.
  QString token() const { return _token; }

  /// True when the token comes from the environment variable MAPMAP_MCP_TOKEN.
  bool isTokenFromEnvironment() const { return _tokenFromEnvironment; }

  /// Path of the connection file written by start(), or an empty string when it could not be written.
  QString connectionFile() const { return _connectionFile; }

private:
  // --- JSON-RPC plumbing ---
  // Returns the response body, or an empty array for notifications (no reply).
  QByteArray handleRpc(const QByteArray& body);
  QJsonObject dispatch(const QJsonObject& request);

  // Rejects requests that are non-loopback (DNS-rebinding), cross-origin, or
  // missing the bearer token.
  bool isAuthorized(const QHttpServerRequest& request) const;

  static QJsonObject makeResult(const QJsonValue& id, const QJsonValue& result);
  static QJsonObject makeError(const QJsonValue& id, int code, const QString& message);

  // --- MCP methods ---
  QJsonObject handleInitialize(const QJsonObject& params);
  QJsonObject handleToolsList() const;
  // Routes a tools/call by name; sets isError on failure. Returns MCP result object.
  QJsonObject handleToolsCall(const QJsonObject& params);

  // --- Tool definitions (for tools/list) ---
  QJsonArray toolDefinitions() const;

  // --- Read-back helpers ---
  QJsonObject sourceSummary(int sourceId) const;
  QJsonObject layerSummary(int layerId) const;
  /// Returns the fields of a group, with the ids of its layers, from the top.
  QJsonObject groupSummary(int groupId) const;
  // Current values of the settings directly under the root of an Element (Source or Layer),
  // and its effects.
  QJsonObject elementProperties(class Element* element) const;
  /// Returns the id, type, name, state, path and settings of an effect.
  QJsonObject effectSummary(Effect* effect) const;

  MainWindow* _mainWindow;
  QHttpServer* _httpServer;
  quint16 _port;
  QString _token;
  bool _tokenFromEnvironment;
  QString _connectionFile;
};

}
