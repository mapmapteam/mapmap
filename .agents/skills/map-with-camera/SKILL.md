---
name: map-with-camera
description: Map videos onto real objects (boxes, toys, a stage set) with MapMap, a projector and a webcam that watches the scene - find the objects in a photo, create their shapes through MCP, then check with the camera where the light lands and correct. Use it when someone asks to map what a webcam sees, to fit shapes on objects with a camera, or to check a projection with a camera. Builds on the mapmap-mcp skill, which must be read first.
---

# Map objects with a webcam

Read the `mapmap-mcp` skill first: every change to MapMap goes through its MCP server, not by writing a project file.

## Before starting

- **The camera:** use the one that faces the scene, chosen by its name: `python3 scripts/camera_frame.py --list`, then `--camera <part of its name>`. Never a camera by its number, never the built-in camera of a laptop: they film the room and the people in it. Delete at once any frame where a person can be seen, and never send it anywhere.
- **The projector:** MapMap must show its output on it, full screen (`--output-screen`, `--fullscreen`; see `mapmap-mcp`). Check on a camera frame that the projected image is where the person expects it.
- **Ask what the person wants to see** on each object, and where nothing must be shown. Light that falls beside an object, on the wall or the table, is a defect.

## Do not use structured light with an automatic webcam

Structured light (gray codes, stripes, "auto-calibration") projects a series of patterns and decodes, for each camera pixel, which projector pixel lit it. It needs every frame taken with the same focus and the same exposure. Most webcams change both on their own: the autofocus hunts when the pattern changes, and dark patterns come out blurred and brighter than they are. The decoding is then wrong by many pixels, in patches, and the map is useless.

Use it only with a camera whose focus and exposure can be locked (`v4l2-ctl` on Linux, the camera's own software elsewhere). Otherwise, follow the method below: a few still frames of a lit scene, each taken after the camera has settled, are enough.

## Method

1. **Frame:** project a plain, light colour on the whole output (a colour source and a quad that covers it), take a frame with `camera_frame.py` (it waits 5 seconds for the focus and exposure to settle; more in dim light).
2. **Plane:** find the four corners of the projected image in the frame. With them, compute the homography (perspective transform) from the camera to the output (`cv2.getPerspectiveTransform`, or by hand with 4 points). It is exact for points on the plane of those corners, usually the wall or the table.
3. **Objects:** trace the outline of each object in the frame, as a polygon, and send it through the homography. An object that stands in front of that plane does not sit where the homography says: the projector sees it from another angle than the camera. If the projector lights from the side, the object's shadow on the wall shows where its rays land: measure the offset between the object and its shadow, and shift its outline by that offset.
4. **Shapes:** create one layer per object with `create_layer`, shape `path` and the outline as `vertices`; put them in a group (`create_group`, then `group_id`) and name them after the objects. Hide the other layers.
5. **Check in white:** give every shape a white colour source. Film for a few seconds (`ffmpeg` with `-vf fps=2`, or several frames) while switching the output off and on (`set_property` on the project, `output_hidden`), and compare the frames with and without the light: the difference shows exactly where it lands. Keep only sharp frames.
6. **Correct:** move, widen or shrink the outlines in the frame's pixels, then recreate the layers (create the new one, then `delete_layer` the old; see the pitfalls of `mapmap-mcp`). Check again. Two or three passes are usual.
7. **Media:** set the sources wanted on each shape, crop each source to its shape's proportions (`input/vertices`), and save the project (`save_project`) where the person chooses.

## What this skill does not do

- It does not fix MapMap: a defect found on the way is reported with the person's agreement (a GitHub issue on `mapmapteam/mapmap`).
- It does not decide what goes where: the media on each object, and what stays dark, are the person's choice.
- It cannot map objects too small or too flat to be seen in the frame, nor those whose shadow is hidden: say so and leave them out.
