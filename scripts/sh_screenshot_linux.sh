#!/usr/bin/env bash
# sh_screenshot_linux.sh: take screenshots of MapMap on GNU/Linux with no human help,
# for pull requests: windows, menus and tooltips.
#
# How it works
#   1. A headless GNOME Shell (no screen, no input device, private D-Bus,
#      settings in memory) gives a Wayland display that nobody sees.
#   2. A rootful Xwayland runs inside it: a complete X server of its own
#      (1920x1080 by default), with XTest and real OpenGL (Mesa).
#   3. MapMap runs on that X server with QT_QPA_PLATFORM=xcb and a fresh
#      configuration folder: the user's ~/.config/MapMap is never read or written.
#   4. xctl.py (next to this script) moves the pointer, clicks and types with XTest;
#      ImageMagick's "import" captures the root window, so menus and tooltips,
#      which are separate X windows, are in the picture. The pointer is not drawn.
#
# Nothing appears on the user's desktop and the user's mouse and keyboard
# are not used. No package to install beyond what Ubuntu GNOME already has
# (gnome-shell, Xwayland, dbus, imagemagick, python3, libX11, libXtst).
#
# Usage
#   sh_screenshot_linux.sh run PROJECT.mmp STEP...   start, play the steps, stop
#   sh_screenshot_linux.sh start PROJECT.mmp         start and leave running
#   sh_screenshot_linux.sh do STEP...                play steps on the running session
#   sh_screenshot_linux.sh stop                      quit MapMap, stop the display
#   sh_screenshot_linux.sh windows                   list the visible X windows
#
# Steps (coordinates are screen pixels; the main window fills the screen)
#   move X Y           move the pointer
#   click X Y          left click at X,Y
#   rclick X Y         right click at X,Y (context menu)
#   dclick X Y         double click at X,Y
#   hover X Y          move to X,Y by small steps, then wait 2 s (for tooltips)
#   key SPEC           press a key: Escape, Return, Down, ctrl+s, shift+Tab...
#   type TEXT          type plain text
#   wait SECONDS       wait (decimals accepted)
#   shot NAME          capture the whole screen to SHOT_DIR/NAME.png
#   crop NAME GEOM     capture a region, GEOM = WxH+X+Y, to SHOT_DIR/NAME.png
#   window NAME TITLE  capture the screen area of the window whose title
#                      contains TITLE (popups over it are included)
#   focus TITLE        give the keyboard focus to the window whose title contains
#                      TITLE (done for the main window at start; use it again
#                      after closing a dialog if keys stop working)
#
# Environment (all optional)
#   MAPMAP_BIN     MapMap binary (default: ../mapmap, the build of this copy of the sources)
#   SHOT_DIR       where the PNG files go (default: the current folder)
#   SCREEN_SIZE    WxH of the virtual screen (default 1920x1080)
#   WORK_DIR       state, logs and MapMap's fresh settings
#                  (default: $TMPDIR/mapmap-screenshots-<user id>, emptied at each start)
#   TMPDIR         also holds the Wayland socket, whose path must stay under 108
#                  bytes: keep it short (default /tmp)
#
# Example
#   scripts/sh_screenshot_linux.sh run tests/fixtures/effects.mmp \
#       shot main  rclick 1500 145  wait 1  shot menu  key Escape \
#       hover 30 55  shot tooltip

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
MAPMAP_BIN="${MAPMAP_BIN:-$SCRIPT_DIR/../mapmap}"
SHOT_DIR="${SHOT_DIR:-$PWD}"
SCREEN_SIZE="${SCREEN_SIZE:-1920x1080}"
WORK_DIR="${WORK_DIR:-${TMPDIR:-/tmp}/mapmap-screenshots-$(id -u)}"
STATE="$WORK_DIR/state"           # saved PIDs and display number
XCTL="python3 $SCRIPT_DIR/xctl.py"
# Seconds to wait for each part to start before giving up
START_TIMEOUT=30
# Title of the main window: "<project> - MapMap Project"
MAIN_TITLE=" - MapMap"

die() { echo "sh_screenshot_linux: $*" >&2; exit 1; }
log() { echo "sh_screenshot_linux: $*" >&2; }

# Read a saved value from the state folder
state() { cat "$STATE/$1" 2>/dev/null || true; }

# Run xctl.py on the virtual display
xctl() { $XCTL --display ":$(state display)" "$@"; }

# True while the process with this PID exists
alive() { [ -n "${1:-}" ] && kill -0 "$1" 2>/dev/null; }

# Wait until a command succeeds, or fail after START_TIMEOUT seconds
wait_for() {
  local what="$1"; shift
  local i
  for ((i = 0; i < START_TIMEOUT * 4; i++)); do
    if "$@" >/dev/null 2>&1; then return 0; fi
    sleep 0.25
  done
  die "timed out waiting for $what (logs in $WORK_DIR)"
}

# Wait up to 5 s for a process to end
wait_gone() {
  local i
  for ((i = 0; i < 20; i++)); do alive "$1" || return 0; sleep 0.25; done
  return 0
}

# First free X display number from 90 to 99
free_display() {
  local n
  for n in $(seq 90 99); do
    if [ ! -e "/tmp/.X11-unix/X$n" ] && [ ! -e "/tmp/.X$n-lock" ]; then
      echo "$n"; return 0
    fi
  done
  die "no free X display between :90 and :99"
}

start() {
  local project="$1"
  [ -f "$project" ] || die "project not found: $project"
  [ -x "$MAPMAP_BIN" ] || die "MapMap binary not found: $MAPMAP_BIN"
  if alive "$(state shell_pid)"; then die "a session is already running: run '$0 stop' first"; fi
  project="$(cd "$(dirname "$project")" && pwd)/$(basename "$project")"

  rm -rf "$WORK_DIR"
  mkdir -p "$STATE" "$WORK_DIR"/{home,config,data,cache,state} "$WORK_DIR"/mapmap/{home,config/MapMap,data,cache}

  # Wayland sockets need a short path (under 108 bytes): use a small temporary folder.
  local runtime
  runtime="$(mktemp -d "${TMPDIR:-/tmp}/mms.XXXX")"
  chmod 700 "$runtime"
  echo "$runtime" > "$STATE/runtime"

  # Private D-Bus with no service folders: nothing (portals, gvfs...) gets started on demand.
  cat > "$WORK_DIR/bus.conf" <<EOF
<!DOCTYPE busconfig PUBLIC "-//freedesktop//DTD D-Bus Bus Configuration 1.0//EN"
 "http://www.freedesktop.org/standards/dbus/1.0/busconfig.dtd">
<busconfig>
  <type>session</type>
  <listen>unix:dir=$runtime</listen>
  <auth>EXTERNAL</auth>
  <policy context="default">
    <allow send_destination="*" eavesdrop="true"/>
    <allow eavesdrop="true"/>
    <allow own="*"/>
  </policy>
</busconfig>
EOF

  # Environment shared by the three programs: nothing points to the user's folders.
  local base_env=(HOME="$WORK_DIR/home" PATH=/usr/bin:/bin LANG="${LANG:-en_US.UTF-8}"
                  XDG_RUNTIME_DIR="$runtime" XDG_CONFIG_HOME="$WORK_DIR/config"
                  XDG_DATA_HOME="$WORK_DIR/data" XDG_CACHE_HOME="$WORK_DIR/cache"
                  XDG_STATE_HOME="$WORK_DIR/state" GSETTINGS_BACKEND=memory
                  GIO_USE_VFS=local NO_AT_BRIDGE=1)

  # 1. Headless GNOME Shell: a Wayland compositor with a virtual monitor and no screen.
  #    Xwayland is full screen on it (over the shell's top bar): the X screen has exactly this size.
  log "starting the headless compositor"
  env -i "${base_env[@]}" setsid dbus-run-session --config-file="$WORK_DIR/bus.conf" -- \
    gnome-shell --headless --wayland --no-x11 --wayland-display wl \
    --virtual-monitor "$SCREEN_SIZE" > "$WORK_DIR/shell.log" 2>&1 &
  echo $! > "$STATE/shell_pid"
  wait_for "the compositor" test -S "$runtime/wl"

  # 2. Rootful Xwayland: an X server of its own, shown in a window of the headless shell.
  local display
  display="$(free_display)"
  echo "$display" > "$STATE/display"
  log "starting Xwayland on :$display ($SCREEN_SIZE)"
  env -i "${base_env[@]}" WAYLAND_DISPLAY=wl setsid \
    Xwayland ":$display" -geometry "$SCREEN_SIZE" -fullscreen -nolisten tcp -noreset > "$WORK_DIR/xwayland.log" 2>&1 &
  echo $! > "$STATE/xwayland_pid"
  wait_for "Xwayland" xdpyinfo -display ":$display"

  # 3. MapMap, with settings of its own; the welcome window is turned off there.
  printf '[General]\nshowWelcomeOnStartup=false\n' > "$WORK_DIR/mapmap/config/MapMap/MapMap.conf"
  log "starting MapMap with $project"
  env -i -C "$WORK_DIR/mapmap" "${base_env[@]}" \
    HOME="$WORK_DIR/mapmap/home" XDG_CONFIG_HOME="$WORK_DIR/mapmap/config" \
    XDG_DATA_HOME="$WORK_DIR/mapmap/data" XDG_CACHE_HOME="$WORK_DIR/mapmap/cache" \
    DISPLAY=":$display" QT_QPA_PLATFORM=xcb \
    setsid "$MAPMAP_BIN" "$project" -qwindowgeometry "${SCREEN_SIZE}+0+0" \
    > "$WORK_DIR/mapmap.log" 2>&1 &
  # env and setsid replace themselves with MapMap (a script has no job control,
  # so setsid does not fork): $! is MapMap's own PID.
  local pid=$!
  echo "$pid" > "$STATE/mapmap_pid"
  wait_for "the main window of MapMap" bash -c "$XCTL --display :$display find '$MAIN_TITLE' | grep -q ."
  [ "$(cat /proc/$pid/comm 2>/dev/null)" = mapmap ] || die "MapMap is not running (see $WORK_DIR/mapmap.log)"
  # No window manager: give the main window the keyboard focus ourselves, so that
  # keys reach it and Qt treats it as active (tooltips only show in the active window).
  xctl focus "$MAIN_TITLE"
  # Let the canvases draw their first frames.
  sleep 2
  log "ready on :$display (MapMap PID $pid); main window: $(xctl find "$MAIN_TITLE")"
}

stop() {
  local mapmap xwayland shell runtime
  mapmap="$(state mapmap_pid)"; xwayland="$(state xwayland_pid)"
  shell="$(state shell_pid)"; runtime="$(state runtime)"
  # End MapMap with TERM rather than Ctrl+Q: Ctrl+Q may ask whether to save the
  # project, and the project file (often a fixture of the repository) must never be written.
  if alive "$mapmap"; then
    kill "$mapmap" || true
    wait_gone "$mapmap"
    if alive "$mapmap"; then kill -KILL "$mapmap" || true; fi
  fi
  if alive "$xwayland"; then kill "$xwayland" || true; fi
  # Ending gnome-shell ends dbus-run-session and the private bus.
  if alive "$shell"; then
    pkill -TERM -P "$shell" -x gnome-shell 2>/dev/null || true
    wait_gone "$shell"
    if alive "$shell"; then kill "$shell" || true; fi
  fi
  if [ -n "$runtime" ] && [ -d "$runtime" ]; then rm -rf "$runtime"; fi
  rm -f "$STATE"/*_pid
  log "stopped"
}

# Capture the root window, optionally cropped to GEOM (WxH+X+Y)
capture() {
  local name="$1" geom="${2:-}"
  mkdir -p "$SHOT_DIR"
  if [ -n "$geom" ]; then
    import -display ":$(state display)" -window root -crop "$geom" +repage "$SHOT_DIR/$name.png"
  else
    import -display ":$(state display)" -window root "$SHOT_DIR/$name.png"
  fi
  log "saved $SHOT_DIR/$name.png"
}

play() {
  alive "$(state mapmap_pid)" || die "MapMap is not running: run '$0 start PROJECT' first"
  while [ $# -gt 0 ]; do
    local step="$1"; shift
    case "$step" in
      move)   xctl move "$1" "$2"; shift 2 ;;
      click)  xctl move "$1" "$2" click 1; shift 2 ;;
      rclick) xctl move "$1" "$2" click 3; shift 2 ;;
      dclick) xctl move "$1" "$2" click 1 click 1; shift 2 ;;
      hover)
        # Qt shows a tooltip after the pointer rests over a widget: arrive by small moves.
        xctl move $(($1 - 6)) $(($2 - 6)) move $(($1 - 3)) $(($2 - 3)) move "$1" "$2"
        sleep 2; shift 2 ;;
      key)    xctl key "$1"; shift ;;
      focus)  xctl focus "$1"; shift ;;
      type)   xctl type "$1"; shift ;;
      wait)   sleep "$1"; shift ;;
      shot)   capture "$1"; shift ;;
      crop)   capture "$1" "$2"; shift 2 ;;
      window)
        local geom
        geom="$(xctl find "$2" | head -n1 | awk '{print $4 "x" $5 "+" $2 "+" $3}')"
        [ -n "$geom" ] || die "no window whose title contains '$2'"
        capture "$1" "$geom"; shift 2 ;;
      *) die "unknown step '$step'" ;;
    esac
  done
}

command="${1:-}"; shift || true
case "$command" in
  run)
    [ $# -ge 1 ] || die "usage: $0 run PROJECT.mmp STEP..."
    project="$1"; shift
    trap stop EXIT
    start "$project"
    play "$@"
    ;;
  start)   [ $# -eq 1 ] || die "usage: $0 start PROJECT.mmp"; start "$1" ;;
  do)      play "$@" ;;
  stop)    stop ;;
  windows) xctl find "" ;;
  *) sed -n '2,/^set -euo/p' "$0" | sed '$d; s/^# \{0,1\}//'; exit 1 ;;
esac
