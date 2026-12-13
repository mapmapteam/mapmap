#!/usr/bin/env python3
"""Call the MCP server of a running MapMap, from the command line or from Python.

When its MCP server starts, MapMap writes its address and the token every
request must carry to ``mcp.json``, in its data folder, readable by the user
only. This script reads them there, so that the token never has to be copied or
shown; versions of MapMap before #748 wrote them to ``mapmap.log`` instead, which
the script reads when there is no ``mcp.json``. It needs Python 3.6 or later,
and nothing else.

Examples::

    python3 mapmap_mcp.py tools                  # the tools, with their arguments
    python3 mapmap_mcp.py call get_state
    python3 mapmap_mcp.py call create_color_source '{"color": "#ff0000"}'
    python3 mapmap_mcp.py call set_vertices '{"id": 3, "vertices": [[0, 0], [512, 0], [0, 384], [512, 384]]}'

From Python, next to this file::

    import mapmap_mcp
    source = mapmap_mcp.call("create_color_source", color="#ffffff")

``--connection`` reads another connection file, ``--log`` another log file. The
result of a call is printed as JSON; a tool error exits with status 1, a
connection problem with status 2.
"""

import argparse
import json
import os
import re
import sys
import tempfile
import urllib.error
import urllib.request

LOG_NAME = "mapmap.log"
LISTENING_LINE = "MCP server listening"
CONNECTION_NAME = "mcp.json"
APPLICATION_FOLDER = os.path.join("MapMap", "MapMap")   # organization, then application
TIMEOUT_SECONDS = 30
PROTOCOL_VERSION = "2025-06-18"


def default_connection_path():
    """Return where MapMap writes mcp.json: its local data folder, as Qt gives it."""
    if sys.platform == "darwin":
        base = os.path.expanduser("~/Library/Application Support")
    elif sys.platform == "win32":
        base = os.environ.get("LOCALAPPDATA", os.path.expanduser("~/AppData/Local"))
    else:
        base = os.environ.get("XDG_DATA_HOME") or os.path.expanduser("~/.local/share")
    return os.path.join(base, APPLICATION_FOLDER, CONNECTION_NAME)


_connection_path = default_connection_path()
_log_path = os.path.join(tempfile.gettempdir(), LOG_NAME)
_next_id = 0


class McpError(RuntimeError):
    """A tool answered with an error."""


def is_running(pid):
    """Return False when no process has that id; True when it runs, or when it cannot be told."""
    if os.name == "nt" or not isinstance(pid, int) or pid <= 0:
        return True
    try:
        os.kill(pid, 0)
    except ProcessLookupError:
        return False
    except OSError:
        pass
    return True


def endpoint(log_path=None):
    """Return (url, token): from mcp.json, or else from the last start recorded in the log."""
    try:
        with open(_connection_path, encoding="utf-8") as connection:
            data = json.load(connection)
        # A MapMap that was killed leaves its file behind.
        if is_running(data.get("pid")):
            return "http://127.0.0.1:%d/mcp" % data["port"], data["token"]
    except (OSError, ValueError, KeyError, TypeError, AttributeError):
        pass
    path = log_path or _log_path
    try:
        with open(path, encoding="utf-8", errors="replace") as log:
            lines = [line for line in log if LISTENING_LINE in line]
    except OSError:
        raise ConnectionError("No MapMap log at %s: is MapMap running?" % path)
    if not lines:
        raise ConnectionError("No %s and no MCP line in the log: start MapMap with --mcp-port <port>, "
                              "or set a port in its preferences." % _connection_path)
    port = re.search(r"localhost:\s*(\d+)", lines[-1])
    token = re.search(r"Bearer\s+([0-9a-fA-F-]+)", lines[-1])
    if not port or not token:
        raise ConnectionError("Unreadable MCP line in %s." % path)
    return "http://127.0.0.1:%s/mcp" % port.group(1), token.group(1)


def rpc(method, params=None, log_path=None):
    """Send one JSON-RPC request and return its decoded answer."""
    global _next_id
    _next_id += 1
    url, token = endpoint(log_path)
    body = json.dumps({"jsonrpc": "2.0", "id": _next_id, "method": method,
                       "params": params or {}}).encode("utf-8")
    headers = {"Content-Type": "application/json"}
    if token:  # an empty token: MapMap requires none
        headers["Authorization"] = "Bearer " + token
    request = urllib.request.Request(url, body, headers)
    try:
        with urllib.request.urlopen(request, timeout=TIMEOUT_SECONDS) as answer:
            return json.load(answer)
    except urllib.error.HTTPError as error:
        raise ConnectionError("MapMap answered %s: a token from an older start of MapMap?" % error.code)
    except OSError as error:
        raise ConnectionError("No answer from MapMap (%s). A dialog may be waiting "
                              "in its window." % error)


def call(_tool, **arguments):
    """Call a tool; return its result, decoded from JSON when it is JSON."""
    answer = rpc("tools/call", {"name": _tool, "arguments": arguments})
    if "error" in answer:
        raise McpError(answer["error"].get("message", answer["error"]))
    result = answer.get("result", {})
    text = "".join(part.get("text", "") for part in result.get("content", []))
    if result.get("isError"):
        raise McpError(text)
    try:
        return json.loads(text)
    except ValueError:
        return result.get("structuredContent", text)


def tools():
    """Return the list of tools, with their descriptions and arguments."""
    return rpc("tools/list").get("result", {}).get("tools", [])


def main():
    global _connection_path, _log_path
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--connection", help="connection file to read the address and token from")
    parser.add_argument("--log", help="MapMap log file to read them from, for versions of MapMap before #748")
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("tools", help="list the tools and their arguments")
    one = commands.add_parser("call", help="call one tool")
    one.add_argument("tool")
    one.add_argument("arguments", nargs="?", default="{}", help="arguments as a JSON object")
    options = parser.parse_args()
    if options.connection:
        _connection_path = options.connection
    if options.log:
        _log_path = options.log
    try:
        rpc("initialize", {"protocolVersion": PROTOCOL_VERSION, "capabilities": {},
                           "clientInfo": {"name": "mapmap_mcp.py", "version": "1"}})
        if options.command == "tools":
            for tool in tools():
                schema = tool.get("inputSchema", {})
                required = set(schema.get("required") or [])
                names = ["%s%s" % (name, "" if name in required else "?")
                         for name in schema.get("properties", {})]
                print("%s(%s)\n    %s" % (tool["name"], ", ".join(names), tool.get("description", "")))
            return 0
        result = call(options.tool, **json.loads(options.arguments))
        print(json.dumps(result, indent=2, ensure_ascii=False))
        return 0
    except McpError as error:
        print("Error: %s" % error, file=sys.stderr)
        return 1
    except ConnectionError as error:
        print(error, file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
