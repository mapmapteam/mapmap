/*
 * McpAccess.h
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

#pragma once

#include <QString>

namespace mmp {

/**
 * The token every request to the MCP server must carry, and the connection file.
 *
 * The token is drawn at random when MapMap starts, unless the environment variable
 * MAPMAP_MCP_TOKEN gives one; set empty, no token is required. It is never written to the log: the port and the token
 * are written to a connection file that only the user can read, whose path the log gives.
 */
namespace McpAccess {

/// Name of the environment variable that sets the token.
extern const char* const TOKEN_VARIABLE;

/// Name of the connection file, in the data folder of MapMap.
extern const char* const CONNECTION_FILE_NAME;

/// Returns a new random token.
QString randomToken();

/**
 * Returns the value of MAPMAP_MCP_TOKEN when it is set, even empty, otherwise a random token.
 * An empty token means that requests need none; Windows has no empty variables, so there
 * a token is always required. Sets @a fromEnvironment to true when the
 * token comes from the variable.
 */
QString tokenFromEnvironment(bool* fromEnvironment = nullptr);

/// Returns the path of the connection file, in the local data folder of MapMap.
QString connectionFilePath();

/**
 * Writes the address, the port, the token and the process id of the server, in JSON,
 * to @a path, readable and writable by the user only. Creates its folder when needed.
 * Returns false when the file cannot be written.
 */
bool writeConnectionFile(const QString& path, quint16 port, const QString& token);

/// Removes the connection file at @a path when it was written by this process.
void removeConnectionFile(const QString& path);

} // namespace McpAccess

} // namespace mmp
