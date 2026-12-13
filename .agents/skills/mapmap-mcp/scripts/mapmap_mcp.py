#!/usr/bin/env python3
"""Call the MCP server of a running MapMap, from the command line or from Python.

MapMap writes the address of its MCP server, with the token every request must
carry, to ``mapmap.log`` in the system's temporary folder when it starts. This
script reads them there, so that the token never has to be copied or shown. It
needs Python 3.6 or later, and nothing else.

Examples::

    python3 mapmap_mcp.py tools                  # the tools, with their arguments
    python3 mapmap_mcp.py call get_state
    python3 mapmap_mcp.py call create_color_source '{"color": "#ff0000"}'
    python3 mapmap_mcp.py call set_vertices '{"id": 3, "vertices": [[0, 0], [512, 0], [0, 384], [512, 384]]}'

From Python, next to this file::

    import mapmap_mcp
    source = mapmap_mcp.call("create_color_source", color="#ffffff")

``--log`` reads another log file. The result of a call is printed as JSON; a
tool error exits with status 1, a connection problem with status 2.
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
TIMEOUT_SECONDS = 30
PROTOCOL_VERSION = "2025-06-18"

_log_path = os.path.join(tempfile.gettempdir(), LOG_NAME)
_next_id = 0


class McpError(RuntimeError):
    """A tool answered with an error."""


def endpoint(log_path=None):
    """Return (url, token) from the last start of MapMap recorded in its log."""
    path = log_path or _log_path
    try:
        with open(path, encoding="utf-8", errors="replace") as log:
            lines = [line for line in log if LISTENING_LINE in line]
    except OSError:
        raise ConnectionError("No MapMap log at %s: is MapMap running?" % path)
    if not lines:
        raise ConnectionError("The MCP server is off: start MapMap with --mcp-port <port>, "
                              "or set a port in its preferences.")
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
    request = urllib.request.Request(url, body, {
        "Content-Type": "application/json",
        "Authorization": "Bearer " + token,
    })
    try:
        with urllib.request.urlopen(request, timeout=TIMEOUT_SECONDS) as answer:
            return json.load(answer)
    except urllib.error.HTTPError as error:
        raise ConnectionError("MapMap answered %s: an old token? Restart the script "
                              "after MapMap restarts." % error.code)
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
    global _log_path
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--log", help="MapMap log file to read the address and token from")
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("tools", help="list the tools and their arguments")
    one = commands.add_parser("call", help="call one tool")
    one.add_argument("tool")
    one.add_argument("arguments", nargs="?", default="{}", help="arguments as a JSON object")
    options = parser.parse_args()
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
