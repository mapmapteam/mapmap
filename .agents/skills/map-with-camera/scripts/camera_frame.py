#!/usr/bin/env python3
"""Take a still from a webcam, chosen by name, once its focus and exposure have settled.

Webcams adjust their focus and exposure on their own for a few seconds after
they start, and again when the light changes: the first frames are blurred or
too dark. This script films for a moment and keeps a frame taken after that
delay. It needs ffmpeg, and Python 3.6 or later.

Examples::

    python3 camera_frame.py --list                       # the cameras, by name
    python3 camera_frame.py --camera "USB" out.png       # the one camera whose name contains "USB"
    python3 camera_frame.py --camera "USB" --settle 8 --size 1920x1080 out.png

A camera is always chosen by its name: the numbers of the cameras change when
one is plugged in or out, and a wrong number may film the room or a person
instead of the scene.
"""

import argparse
import platform
import re
import subprocess
import sys

DEFAULT_SETTLE_SECONDS = 5
DEFAULT_SIZE = "1280x720"
DEFAULT_FRAME_RATE = 30


def list_cameras():
    """Return the names of the video capture devices that ffmpeg sees."""
    system = platform.system()
    if system == "Darwin":
        command = ["ffmpeg", "-hide_banner", "-f", "avfoundation", "-list_devices", "true", "-i", ""]
    elif system == "Windows":
        command = ["ffmpeg", "-hide_banner", "-list_devices", "true", "-f", "dshow", "-i", "dummy"]
    else:
        command = ["v4l2-ctl", "--list-devices"]
    output = subprocess.run(command, capture_output=True, text=True)
    text = output.stdout + output.stderr
    if system == "Darwin":
        video = text.split("audio devices")[0]
        names = [re.sub(r"\s*\[uid:[^\]]*\]\s*$", "", name).strip()
                 for name in re.findall(r"\[\d+\] (.+)", video)]
        return [name for name in names if not name.startswith("Capture screen")]
    if system == "Windows":
        return re.findall(r'"(.+?)" \(video\)', text)
    return [line.strip() for line in text.splitlines() if line.strip().startswith("/dev/video")]


def input_options(name, size, rate):
    """Return the ffmpeg input options for the camera of that name."""
    system = platform.system()
    if system == "Darwin":
        return ["-f", "avfoundation", "-framerate", str(rate), "-video_size", size,
                "-pixel_format", "uyvy422", "-i", name + ":none"]
    if system == "Windows":
        return ["-f", "dshow", "-framerate", str(rate), "-video_size", size, "-i", "video=" + name]
    return ["-f", "v4l2", "-framerate", str(rate), "-video_size", size, "-i", name]


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--list", action="store_true", help="list the cameras and quit")
    parser.add_argument("--camera", help="part of the camera's name (on Linux, its /dev/video path)")
    parser.add_argument("--settle", type=float, default=DEFAULT_SETTLE_SECONDS,
                        help="seconds to film before keeping a frame (default %(default)s)")
    parser.add_argument("--size", default=DEFAULT_SIZE, help="width x height (default %(default)s)")
    parser.add_argument("output", nargs="?", help="image file to write")
    options = parser.parse_args()

    cameras = list_cameras()
    if options.list:
        print("\n".join(cameras) or "No camera found.")
        return 0
    if not options.camera or not options.output:
        parser.error("give --camera and an output file, or --list")
    matches = [name for name in cameras if options.camera.lower() in name.lower()]
    if len(matches) != 1:
        print("%s camera(s) match %r among: %s" % (len(matches), options.camera, ", ".join(cameras)),
              file=sys.stderr)
        return 2
    command = (["ffmpeg", "-hide_banner", "-v", "error", "-y"]
               + input_options(matches[0], options.size, DEFAULT_FRAME_RATE)
               + ["-ss", str(options.settle), "-frames:v", "1", options.output])
    return subprocess.run(command).returncode


if __name__ == "__main__":
    sys.exit(main())
