/*
 * TestMcpAccess.cpp
 *
 * Unit tests for src/control/McpAccess: the token of the MCP server and its connection file.
 *
 * (c) 2026 Alexandre Quessy
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "TestMcpAccess.h"
#include "McpAccess.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

using namespace mmp;

namespace {
// A pid that no test process has: the connection file it names belongs to another MapMap.
constexpr qint64 OTHER_PROCESS_ID = -1;
constexpr quint16 PORT = 49452;
const QString VALID_TOKEN = "0123456789abcdef-token";
}

void TestMcpAccess::randomTokensDiffer()
{
  const QString first = McpAccess::randomToken();
  QVERIFY(!first.isEmpty());
  QVERIFY(first != McpAccess::randomToken());
}

void TestMcpAccess::tokenFromEnvironment()
{
  const QByteArray saved = qgetenv(McpAccess::TOKEN_VARIABLE);
  const bool wasSet = qEnvironmentVariableIsSet(McpAccess::TOKEN_VARIABLE);

  bool fromEnvironment = true;
  qunsetenv(McpAccess::TOKEN_VARIABLE);
  QVERIFY(!McpAccess::tokenFromEnvironment(&fromEnvironment).isEmpty());
  QVERIFY(!fromEnvironment);

  // Any value is kept, short or with spaces.
  for (const QByteArray& value : {VALID_TOKEN.toUtf8(), QByteArray("1234"), QByteArray("mot de passe")})
  {
    qputenv(McpAccess::TOKEN_VARIABLE, value);
    QCOMPARE(McpAccess::tokenFromEnvironment(&fromEnvironment), QString::fromUtf8(value));
    QVERIFY(fromEnvironment);
  }

#ifndef Q_OS_WIN
  // Set empty: no token is required. Windows has no empty variables: setting one empty removes it.
  qputenv(McpAccess::TOKEN_VARIABLE, "");
  QVERIFY(McpAccess::tokenFromEnvironment(&fromEnvironment).isEmpty());
  QVERIFY(fromEnvironment);
#endif

  if (wasSet)
    qputenv(McpAccess::TOKEN_VARIABLE, saved);
  else
    qunsetenv(McpAccess::TOKEN_VARIABLE);
}

void TestMcpAccess::connectionFileIsPrivate()
{
  QTemporaryDir folder;
  QVERIFY(folder.isValid());
  const QString path = folder.filePath("sub/mcp.json");
  QVERIFY(McpAccess::writeConnectionFile(path, PORT, VALID_TOKEN));

  QFile file(path);
  QVERIFY(file.open(QIODevice::ReadOnly));
  const QJsonObject connection = QJsonDocument::fromJson(file.readAll()).object();
  file.close();
  QCOMPARE(connection.value("port").toInt(), int(PORT));
  QCOMPARE(connection.value("token").toString(), VALID_TOKEN);
  QCOMPARE(connection.value("url").toString(), QString("http://localhost:%1/mcp").arg(PORT));
  QCOMPARE(connection.value("pid").toInteger(), QCoreApplication::applicationPid());
#ifndef Q_OS_WIN
  // Windows keeps the rights of a file in its ACL, which these bits do not show.
  const QFileDevice::Permissions others = QFileDevice::ReadGroup | QFileDevice::WriteGroup
      | QFileDevice::ReadOther | QFileDevice::WriteOther;
  QVERIFY(!(file.permissions() & others));
#endif

  McpAccess::removeConnectionFile(path);
  QVERIFY(!QFile::exists(path));
}

void TestMcpAccess::connectionFileOfAnotherProcessStays()
{
  QTemporaryDir folder;
  QVERIFY(folder.isValid());
  const QString path = folder.filePath("mcp.json");
  QFile file(path);
  QVERIFY(file.open(QIODevice::WriteOnly));
  file.write(QJsonDocument(QJsonObject{{"pid", OTHER_PROCESS_ID}, {"token", VALID_TOKEN}}).toJson());
  file.close();

  McpAccess::removeConnectionFile(path);
  QVERIFY(QFile::exists(path));
}
