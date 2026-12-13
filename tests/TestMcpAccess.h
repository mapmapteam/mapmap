/*
 * TestMcpAccess.h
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

#ifndef TEST_MCP_ACCESS_H_
#define TEST_MCP_ACCESS_H_

#include <QtTest/QtTest>

class TestMcpAccess: public QObject
{
  Q_OBJECT

private slots:
  void randomTokensDiffer();
  void tokenFromEnvironment();
  void connectionFileIsPrivate();
  void connectionFileOfAnotherProcessStays();
};

#endif /* TEST_MCP_ACCESS_H_ */
