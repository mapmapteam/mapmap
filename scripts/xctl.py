#!/usr/bin/env python3
"""Minimal xdotool replacement: drives an X display through XTest with ctypes.

Uses only the system libraries libX11 and libXtst (no Python package needed).

Commands (several can follow each other on one command line):
  move X Y            move the pointer to X,Y (root coordinates)
  click [BUTTON]      press and release a button (1 left, 2 middle, 3 right)
  down BUTTON / up BUTTON
  key KEYSPEC         press and release a key, e.g. Escape, Return, ctrl+s, shift+Tab
  type TEXT           type a string of plain characters
  find NAME           print "id x y w h title" of mapped top-level windows whose
                      title contains NAME (case-insensitive)
  focus NAME          raise the first window whose title contains NAME and give it
                      the keyboard focus (there is no window manager to do it;
                      Qt needs an active window for keys and tooltips)
  pointer             print the pointer position
"""

import argparse
import ctypes
import ctypes.util
import sys
import time

xlib = ctypes.CDLL(ctypes.util.find_library("X11") or "libX11.so.6")
xtst = ctypes.CDLL(ctypes.util.find_library("Xtst") or "libXtst.so.6")

Window = ctypes.c_ulong
xlib.XOpenDisplay.restype = ctypes.c_void_p
xlib.XOpenDisplay.argtypes = [ctypes.c_char_p]
xlib.XDefaultRootWindow.restype = Window
xlib.XDefaultRootWindow.argtypes = [ctypes.c_void_p]
xlib.XFlush.argtypes = [ctypes.c_void_p]
xlib.XSync.argtypes = [ctypes.c_void_p, ctypes.c_int]
xlib.XStringToKeysym.restype = ctypes.c_ulong
xlib.XStringToKeysym.argtypes = [ctypes.c_char_p]
xlib.XKeysymToKeycode.restype = ctypes.c_ubyte
xlib.XKeysymToKeycode.argtypes = [ctypes.c_void_p, ctypes.c_ulong]
xtst.XTestFakeMotionEvent.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_ulong]
xtst.XTestFakeButtonEvent.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_int, ctypes.c_ulong]
xtst.XTestFakeKeyEvent.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_int, ctypes.c_ulong]
xlib.XQueryTree.argtypes = [ctypes.c_void_p, Window, ctypes.POINTER(Window), ctypes.POINTER(Window),
                            ctypes.POINTER(ctypes.POINTER(Window)), ctypes.POINTER(ctypes.c_uint)]
xlib.XFree.argtypes = [ctypes.c_void_p]
xlib.XFetchName.argtypes = [ctypes.c_void_p, Window, ctypes.POINTER(ctypes.c_char_p)]
xlib.XQueryPointer.argtypes = [ctypes.c_void_p, Window, ctypes.POINTER(Window), ctypes.POINTER(Window),
                               ctypes.POINTER(ctypes.c_int), ctypes.POINTER(ctypes.c_int),
                               ctypes.POINTER(ctypes.c_int), ctypes.POINTER(ctypes.c_int),
                               ctypes.POINTER(ctypes.c_uint)]


class XWindowAttributes(ctypes.Structure):
    _fields_ = [("x", ctypes.c_int), ("y", ctypes.c_int), ("width", ctypes.c_int), ("height", ctypes.c_int),
                ("border_width", ctypes.c_int), ("depth", ctypes.c_int), ("visual", ctypes.c_void_p),
                ("root", Window), ("c_class", ctypes.c_int), ("bit_gravity", ctypes.c_int),
                ("win_gravity", ctypes.c_int), ("backing_store", ctypes.c_int),
                ("backing_planes", ctypes.c_ulong), ("backing_pixel", ctypes.c_ulong),
                ("save_under", ctypes.c_int), ("colormap", ctypes.c_ulong),
                ("map_installed", ctypes.c_int), ("map_state", ctypes.c_int),
                ("all_event_masks", ctypes.c_long), ("your_event_mask", ctypes.c_long),
                ("do_not_propagate_mask", ctypes.c_long), ("override_redirect", ctypes.c_int),
                ("screen", ctypes.c_void_p)]


xlib.XGetWindowAttributes.argtypes = [ctypes.c_void_p, Window, ctypes.POINTER(XWindowAttributes)]
xlib.XRaiseWindow.argtypes = [ctypes.c_void_p, Window]
xlib.XSetInputFocus.argtypes = [ctypes.c_void_p, Window, ctypes.c_int, ctypes.c_ulong]

REVERT_TO_PARENT = 2
CURRENT_TIME = 0

IS_VIEWABLE = 2
# Delay between press and release, and after each command, in seconds
EVENT_DELAY = 0.05

# Modifier names accepted in "key" specs, mapped to X keysym names
MODIFIERS = {"ctrl": "Control_L", "control": "Control_L", "shift": "Shift_L",
             "alt": "Alt_L", "super": "Super_L", "meta": "Meta_L"}


def keycode(dpy, name):
    """Return the keycode of a keysym name (or a single character)."""
    sym = xlib.XStringToKeysym(name.encode())
    if sym == 0 and len(name) == 1:
        sym = ord(name)
    code = xlib.XKeysymToKeycode(dpy, sym)
    if code == 0:
        sys.exit(f"xctl: unknown key '{name}'")
    return code


def press_key(dpy, spec):
    """Press and release a key spec like 'ctrl+shift+s'."""
    parts = spec.split("+")
    mods = [keycode(dpy, MODIFIERS.get(p.lower(), p)) for p in parts[:-1]]
    main = keycode(dpy, parts[-1])
    for m in mods:
        xtst.XTestFakeKeyEvent(dpy, m, True, 0)
    xtst.XTestFakeKeyEvent(dpy, main, True, 0)
    xlib.XFlush(dpy)
    time.sleep(EVENT_DELAY)
    xtst.XTestFakeKeyEvent(dpy, main, False, 0)
    for m in reversed(mods):
        xtst.XTestFakeKeyEvent(dpy, m, False, 0)
    xlib.XFlush(dpy)


def type_text(dpy, text):
    """Type plain characters (letters, digits, space, basic punctuation)."""
    for ch in text:
        name = {" ": "space", ".": "period", "-": "minus", "_": "underscore", "/": "slash"}.get(ch, ch)
        needs_shift = ch.isupper() or ch == "_"
        spec = ("shift+" if needs_shift else "") + (name.lower() if ch.isupper() else name)
        press_key(dpy, spec)


def find_windows(dpy, pattern, quiet=False):
    """Print viewable top-level windows whose title contains pattern; return their ids."""
    root = xlib.XDefaultRootWindow(dpy)
    root_ret, parent_ret = Window(), Window()
    children = ctypes.POINTER(Window)()
    n = ctypes.c_uint()
    found = []
    xlib.XQueryTree(dpy, root, ctypes.byref(root_ret), ctypes.byref(parent_ret), ctypes.byref(children), ctypes.byref(n))
    for i in range(n.value):
        w = children[i]
        attrs = XWindowAttributes()
        xlib.XGetWindowAttributes(dpy, w, ctypes.byref(attrs))
        if attrs.map_state != IS_VIEWABLE:
            continue
        name = ctypes.c_char_p()
        xlib.XFetchName(dpy, w, ctypes.byref(name))
        title = name.value.decode(errors="replace") if name.value else ""
        if pattern.lower() in title.lower():
            found.append(w)
            if not quiet:
                print(f"{w} {attrs.x} {attrs.y} {attrs.width} {attrs.height} {title}")
    if children:
        xlib.XFree(children)
    return found


def main():
    parser = argparse.ArgumentParser(description="Drive an X display through XTest.",
                                     formatter_class=argparse.ArgumentDefaultsHelpFormatter)
    parser.add_argument("--display", default=None, help="X display, e.g. :90 (default: $DISPLAY)")
    parser.add_argument("commands", nargs="+", help="commands and their arguments, see the module docstring")
    args = parser.parse_args()

    dpy = xlib.XOpenDisplay(args.display.encode() if args.display else None)
    if not dpy:
        sys.exit("xctl: cannot open display")
    root = xlib.XDefaultRootWindow(dpy)

    words = list(args.commands)
    while words:
        cmd = words.pop(0)
        if cmd == "move":
            x, y = int(words.pop(0)), int(words.pop(0))
            xtst.XTestFakeMotionEvent(dpy, -1, x, y, 0)
        elif cmd == "click":
            button = int(words.pop(0)) if words and words[0].isdigit() else 1
            xtst.XTestFakeButtonEvent(dpy, button, True, 0)
            xlib.XFlush(dpy)
            time.sleep(EVENT_DELAY)
            xtst.XTestFakeButtonEvent(dpy, button, False, 0)
        elif cmd in ("down", "up"):
            xtst.XTestFakeButtonEvent(dpy, int(words.pop(0)), cmd == "down", 0)
        elif cmd == "key":
            press_key(dpy, words.pop(0))
        elif cmd == "type":
            type_text(dpy, words.pop(0))
        elif cmd == "find":
            find_windows(dpy, words.pop(0))
        elif cmd == "focus":
            name = words.pop(0)
            found = find_windows(dpy, name, quiet=True)
            if not found:
                sys.exit(f"xctl: no window whose title contains '{name}'")
            xlib.XRaiseWindow(dpy, found[0])
            xlib.XSetInputFocus(dpy, found[0], REVERT_TO_PARENT, CURRENT_TIME)
        elif cmd == "pointer":
            r, c = Window(), Window()
            rx, ry, wx, wy, mask = (ctypes.c_int(), ctypes.c_int(), ctypes.c_int(), ctypes.c_int(), ctypes.c_uint())
            xlib.XQueryPointer(dpy, root, ctypes.byref(r), ctypes.byref(c), ctypes.byref(rx), ctypes.byref(ry),
                               ctypes.byref(wx), ctypes.byref(wy), ctypes.byref(mask))
            print(rx.value, ry.value)
        else:
            sys.exit(f"xctl: unknown command '{cmd}'")
        xlib.XSync(dpy, False)
        time.sleep(EVENT_DELAY)


if __name__ == "__main__":
    main()
