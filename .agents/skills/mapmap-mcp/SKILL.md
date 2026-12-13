---
name: mapmap-mcp
description: Control a running MapMap through its embedded MCP server - create and change sources, layers, groups and effects, place shapes, control playback, load and save projects. Use it whenever someone asks to drive, inspect or script the MapMap application that is open on this computer. For mapping objects seen by a webcam, see the map-with-camera skill, which builds on this one.
---

# Control MapMap through MCP

MapMap embeds an MCP server: JSON-RPC 2.0 over HTTP, on the local machine only. It is off by default.

## Start MapMap with the server

- Start it with `--mcp-port <port>` (`-m`), for example `--mcp-port 49452`, or set the port in its preferences. Port 0 turns the server off.
- The output screen cannot be chosen through MCP. To show the output on a projector, start MapMap with `--output-screen <name or number> --fullscreen`; `--list-screens` gives the names and numbers.
- A project can be opened at start with `--file <path.mmp>`.
- Never start it with `--reset-settings`: the settings belong to the person. MapMap writes them when it quits.
- If MapMap is already running, use it: ask before quitting it.

## Connect

- Endpoint: `POST http://localhost:<port>/mcp`. The `Host` header must be `localhost` or `127.0.0.1`; a browser `Origin` must be local too.
- Every request carries `Authorization: Bearer <token>`. The token is drawn at random each time MapMap starts, unless the environment variable `MAPMAP_MCP_TOKEN` gives one. Set empty, no token is required (not on Windows, where setting a variable empty removes it: there, a token is always required, even of one character): any program of the computer can then control MapMap (pages of a browser are still refused).
- MapMap writes `{"url", "port", "token", "pid"}` to `mcp.json`, readable by the user only, in its data folder: `~/Library/Application Support/MapMap/MapMap/` on macOS, `~/.local/share/MapMap/MapMap/` on Linux (or under `$XDG_DATA_HOME`), `%LOCALAPPDATA%\MapMap\MapMap\` on Windows. The log, `mapmap.log` in the system's temporary folder, gives the path of that file, never the token. The file is removed when MapMap quits; with two MapMaps, it is that of the last one started.
- Versions before #748 (1.0.0-beta.1 and earlier builds) have no `mcp.json` and no `MAPMAP_MCP_TOKEN`: they write the port and token on the line `MCP server listening on http://localhost:<port>/mcp (Authorization: Bearer <token>)` of `mapmap.log`, in the system's temporary folder: `$TMPDIR` on macOS; `$TMPDIR`, or `/tmp` when it is not set, on Linux; `%TEMP%` on Windows.
- A client set up once, in a configuration file, uses `MAPMAP_MCP_TOKEN`: set it in the environment of MapMap and of the client, and write the header as the client's configuration allows (for example `"Authorization": "Bearer ${MAPMAP_MCP_TOKEN}"`), never the token itself.
- Never print the token, nor put it in a file, a commit or a message. Read it from `mcp.json` at each call: a random one changes when MapMap restarts.
- `scripts/mapmap_mcp.py` does all of this, for every version: `python3 scripts/mapmap_mcp.py tools` lists the tools, `python3 scripts/mapmap_mcp.py call <tool> '<json arguments>'` calls one. Import it from Python to chain many calls.
- Send `initialize` first. A request without `id` is a notification: no answer.

## The tools

`tools/list` is the reference: each tool describes its arguments, units and rules, and it is always up to date with the running version. Read it at the start of a session rather than relying on a list written here.

What it does not say:

- **Shapes and their vertices** (output coordinates, in pixels, (0, 0) at the top left):
  - `quad` creates a 2 × 2 mesh, named "Mesh N". Its 4 vertices go row by row: top left, top right, bottom left, bottom right.
  - `triangle`: bottom left, bottom right, top.
  - `ellipse`: left, top, right, bottom; a fifth point, the centre, is derived.
  - `path`: a free shape of 3 or more vertices, in order around the outline, with optional Bézier handles.
- A new shape appears in the middle of the output. Its input shape covers the whole source; change it with `set_property` on `input/vertices/<n>`, for example to crop a video to the proportions of its shape.
- `list_settings` with `kind: "layer"` gives the current vertices, at `output/vertices/<n>` and `input/vertices/<n>`. `get_layer` does not.
- The output resolution is not a setting: read it from `output_resolution` in a saved project, or from the default quad, which is centred in the output.
- `set_property` with `kind: "project"` and `output_hidden: true` blacks out the whole output, for a moment where nothing must show.
- `quit` refuses while the project has unsaved changes: `save_project` first, or `discard_changes: true` with the person's agreement.
- MCP calls are not written to `mapmap.log`.

## Pitfalls

- `delete_source` opens a confirmation dialog in MapMap and the call waits until someone answers it; every later call waits too (issue #742). Hide the layer, or delete the layers with `delete_layer`, which asks nothing. If a call times out, look at the MapMap window for a dialog.
- After `set_vertices` on a free shape (`path`) with a new outline that is not a plain move, turn or scale of the old one, only the overlap of the old and new outlines may be drawn (issue #743). Create a new layer with `create_layer` and the new `vertices`, then `delete_layer` the old one.
- A tool error comes back as a result with `isError: true` and a text that explains it: read it, it usually names the right argument.

## A typical session

1. `initialize`, `tools/list`, `get_state`.
2. A source: `create_media_source` (absolute path) or `create_color_source`.
3. A layer for it: `create_layer`, then `set_vertices` to place it.
4. Settings: `list_settings` to find the path, then `set_property`.
5. `save_project` to an absolute path the person chose.

To see the result on the output screen, without a camera, a screenshot of that screen shows what MapMap sends to it.
