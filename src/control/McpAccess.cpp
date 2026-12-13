/*
 * McpAccess.cpp
 *
 * The token of the MCP server, and the file that tells clients how to reach it.
 *
 * (c) 2026 Alexandre Quessy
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

#include "McpAccess.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QUuid>

namespace mmp {

namespace McpAccess {

const char* const TOKEN_VARIABLE = "MAPMAP_MCP_TOKEN";
const char* const CONNECTION_FILE_NAME = "mcp.json";

namespace {
const QFileDevice::Permissions OWNER_ONLY = QFileDevice::ReadOwner | QFileDevice::WriteOwner;
} // namespace

QString randomToken()
{
  return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

QString tokenFromEnvironment(bool* fromEnvironment)
{
  const bool isSet = qEnvironmentVariableIsSet(TOKEN_VARIABLE);
  if (fromEnvironment)
    *fromEnvironment = isSet;
  return isSet ? qEnvironmentVariable(TOKEN_VARIABLE) : randomToken();
}

QString connectionFilePath()
{
  return QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation))
      .filePath(CONNECTION_FILE_NAME);
}

bool writeConnectionFile(const QString& path, quint16 port, const QString& token)
{
  if (!QDir().mkpath(QFileInfo(path).absolutePath()))
    return false;
  // Created anew, so that it is never readable by others, even for a moment.
  QFile::remove(path);
  QFile file(path);
  if (!file.open(QIODevice::WriteOnly, OWNER_ONLY))
    return false;
  const QJsonObject connection{
    {"url", QString("http://localhost:%1/mcp").arg(port)},
    {"port", port},
    {"token", token},
    {"pid", QCoreApplication::applicationPid()},
  };
  const QByteArray json = QJsonDocument(connection).toJson();
  const bool written = file.write(json) == json.size();
  file.close();
  if (!written || !file.setPermissions(OWNER_ONLY))
  {
    QFile::remove(path);
    return false;
  }
  return true;
}

void removeConnectionFile(const QString& path)
{
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly))
    return;
  const QJsonObject connection = QJsonDocument::fromJson(file.readAll()).object();
  file.close();
  if (connection.value("pid").toInteger() == QCoreApplication::applicationPid())
    QFile::remove(path);
}

} // namespace McpAccess

} // namespace mmp
