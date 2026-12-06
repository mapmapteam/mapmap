# Currently supported commands

General rules:

 - Every address starts with `/mapmap`.
 - The first argument selects the source, the layer or the group: its id (an integer), or a pattern matched against names (a string).
 - On/off properties such as *solo*, *visible* and *locked* are set using 1 (on) or 0 (off).
 - *opacity* and *volume* are real values in the [0, 1] range.
 - "mapping" is still accepted in place of "layer". The former "paint" addresses are now "source" addresses.

## Sources

Rename: `/mapmap/source/name ,is <id> <name>`  
Adjust opacity: `/mapmap/source/opacity ,if <id> <opacity>`  
Play: `/mapmap/source/play ,i <id>`  
Pause: `/mapmap/source/pause ,i <id>`  
Rewind: `/mapmap/source/rewind ,i <id>`

A source paused alone stays paused when the whole project plays again, until it is played alone.

### Color generator

Adjust color (eg. "#ff0000"): `/mapmap/source/color ,is <id> <color>`

### Image/Video source

Change file (eg. "/path/to/clip.mov"): `/mapmap/source/uri ,is <id> <uri>`  
Change rate (speed) (*): `/mapmap/source/rate ,if <id> <rate>`  
Adjust audio volume: `/mapmap/source/volume ,if <id> <volume>`

(*) 1 = same speed, 0.5 = half speed, 2 = double speed, 0 = stopped. A negative speed plays an animated image backwards; a video cannot play backwards yet and stops.

### Video file

Go to a moment, in seconds: `/mapmap/source/seek ,if <id> <seconds>`  
Move forward, or back when negative, by some seconds: `/mapmap/source/skip ,if <id> <seconds>`  
Mute or unmute, keeping the volume: `/mapmap/source/<id>/muted ,i <muted>`  
Play or pause this video alone: `/mapmap/source/<id>/playing ,i <playing>`  
Go to a moment, in seconds: `/mapmap/source/<id>/position ,f <seconds>`

A seek is kept between the start and the end of the video; one received before the video is loaded is done once it is. A paused video shows the image at the new moment. A camera cannot be sought. The duration of a video is its read-only setting `duration`, in seconds, given by the MCP tool `get_source` with its `position`.

A video file has eight cues, numbered from 1 to 8, kept with the file: every source reading it has the same ones.

Jump to cue 3 and play this video, or place it where the video plays when it is empty: `/mapmap/source/<id>/cues/3/go ,i 1`  
Place or move cue 3 where the video plays: `/mapmap/source/<id>/cues/3/set ,i 1`  
Place or move cue 3 at a moment, in seconds: `/mapmap/source/<id>/cues/3/time ,f <seconds>`  
Name cue 3: `/mapmap/source/<id>/cues/3/name ,s <name>`  
Colour cue 3: `/mapmap/source/<id>/cues/3/color ,s "#e03030"`  
Remove cue 3: `/mapmap/source/<id>/cues/3/clear ,i 1`

`go`, `set` and `clear` are buttons: each message with a value other than 0 presses them once, and 0, the release of a pad, does nothing.

## Layers

Rename: `/mapmap/layer/name ,is <id> <name>`  
Adjust opacity: `/mapmap/layer/opacity ,if <id> <opacity>`  
Set visibility status: `/mapmap/layer/visible ,ii <id> <visible>`  
Set solo status: `/mapmap/layer/solo ,ii <id> <solo>`  
Set lock status: `/mapmap/layer/locked ,ii <id> <locked>`  
Move to a row of the stack, from 0 at the top (past the bottom, to the bottom): `/mapmap/layer/depth ,ii <id> <depth>`  
Move so the centre of the layer is at (x, y): `/mapmap/layer/move/xy ,iff <id> <x> <y>`  
Move by (dx, dy): `/mapmap/layer/translate/xy ,iff <id> <dx> <dy>`  
Move a vertex of the output shape: `/mapmap/layer/vertex/xy ,iiff <id> <index> <x> <y>`  
Move a vertex of the input shape: `/mapmap/layer/vertex/source/xy ,iiff <id> <index> <x> <y>`  
Flip the shape: `/mapmap/layer/flip/horizontal ,i <id>` (or `/vertical`)  
Rotate the shape by a quarter or half turn: `/mapmap/layer/rotate/cw ,i <id>` (or `/ccw`, `/180`)  
Flip the image inside the shape, without moving it: `/mapmap/layer/flip/source/horizontal ,i <id>` (or `/vertical`)  
Rotate the image inside the shape, without moving it: `/mapmap/layer/rotate/source/cw ,i <id>` (or `/ccw`, `/180`)  
Put a layer in a group, or take it out of its group with 0: `/mapmap/layer/group ,ii <id> <group id>`

The points of a free shape move by the same addresses, whatever their number. Its outline in the source moves only as a whole: moving one of its points by itself puts it back, and moving the shape, flipping it or rotating it moves the whole outline. Moving a point of its output shape never makes the image slide in it. The handles that curve its sides have no address: a point moved by OSC takes its handles along.

A layer put in a group moves next to the other layers of the group, on top of them. Taken out of its group, it goes just above the group. Moving a layer of a group, by its depth or with the MCP tool `move_layer`, keeps it in its group; a layer in no group moves over a whole group, never into it.

## Groups

A group gathers layers that follow one another in the stack. Its state adds to that of each of its layers: a layer is shown when its eye and that of its group are open; a group in solo puts its layers in solo; a locked group locks its layers; the opacity of a layer is multiplied by that of its group.

Rename: `/mapmap/group/name ,is <id> <name>`  
Adjust opacity: `/mapmap/group/opacity ,if <id> <opacity>`  
Set visibility status: `/mapmap/group/visible ,ii <id> <visible>`  
Set solo status: `/mapmap/group/solo ,ii <id> <solo>`  
Set lock status: `/mapmap/group/locked ,ii <id> <locked>`

Groups are created and deleted with the MCP tools `create_group` and `delete_group`; `list_groups` gives their ids and the ids of their layers.

## Settings by path

Every setting of a source, a layer or a group can also be written at an address that follows its path: `/mapmap/source/<id>/<path>`, `/mapmap/layer/<id>/<path>` or `/mapmap/group/<id>/<path>`. The element is given by its id, in the address; every argument is part of the value. A value outside the range of the setting is clamped to it: an opacity of 1.5 becomes 1. A value of the wrong type, such as an invalid color, or a text other than true, false, 1 or 0 for a boolean, is refused with a warning. A boolean takes any finite number: 0 is false, any other number true, like the 127 that controllers send for "on"; a number that is not finite is refused.

Adjust the opacity of layer 3: `/mapmap/layer/3/opacity ,f 0.5`  
Adjust the color of source 2: `/mapmap/source/2/color ,s "#ff0000"`  
Move point 5 of the output shape of layer 3 to (10, 20): `/mapmap/layer/3/output/vertices/5 ,ff 10 20`  
Give the mesh of layer 3 four columns of points: `/mapmap/layer/3/output/n_columns ,i 4`

A setting that is a choice, such as the blend mode of a layer, takes the id of one of its options, or its place in the list from 0, as a whole number. The MCP tool `list_settings` gives the options of each setting, in order.

Put layer 3 in Overlay: `/mapmap/layer/3/blend ,s "overlay"`, or by its place in the list: `/mapmap/layer/3/blend ,i 4`
Put layer 3 back in Normal: `/mapmap/layer/3/blend ,i 0`

The blend modes of a layer, in order: `normal`, `multiply`, `screen`, `add`, `overlay`, `soft_light`, `color`, `luminosity`, `difference`.

The shapes of a layer are under `output` and `input`; their points are numbered from 0.

The settings of an effect put on a source or a layer are under `effect/<id of the effect>`; the MCP tools `get_source` and `get_layer` give the ids of the effects, in the order they apply. The address of a setting names the effect, not its rank: it stays the same when the effects are moved. Adding, removing or moving an effect by OSC is not possible yet.

Lower the saturation of effect 4 of source 2: `/mapmap/source/2/effect/4/saturation ,f 0.2`  
Turn off effect 7 of layer 3: `/mapmap/layer/3/effect/7/enabled ,i 0`

## Name patterns

Ids are hard to remember and manipulate. Alternatively, one can give a string pattern matched against the names of sources or layers. The pattern follows a simple "file globbing" / wildcard syntax (`*`, `?`, `[0-9]`). It is case-sensitive.

### Examples

Change opacity of the source named "movie.mov" to 0.1 (10%):  
`/mapmap/source/opacity ,sf "movie.mov" 0.1`

Change opacity of all sources whose name begins by "movie-" to 0.5 (50%):  
`/mapmap/source/opacity ,sf "movie-*" 0.5`

Rewind all .mov sources:  
`/mapmap/source/rewind ,s "*.mov"`

Move all .mov sources back by 5 seconds:  
`/mapmap/source/skip ,sf "*.mov" -5`

Set all layers that begin with "mesh-" followed by a single digit to solo mode:  
`/mapmap/layer/solo ,si "mesh-[0-9]" 1`

## Playback

Pause: `/mapmap/pause`  
Play: `/mapmap/play`  
Rewind/reset: `/mapmap/rewind`  
Quit: `/mapmap/quit`, ignored when the project has unsaved changes
Quit without saving: `/mapmap/quit ,i 1`

## Project

The settings of the project itself have no id: `/mapmap/project/<path> <value>`.

Go into performance mode, where the shapes of the layers cannot be moved or changed from the interface, the keys or controllers, and nothing can be added or deleted: `/mapmap/project/performance ,i 1`  
Back to edit mode: `/mapmap/project/performance ,i 0`

OSC and MCP still move the shapes in performance mode, so that a control desk or a script keeps its hand during a show.

## Output window

Hide the output, show it in a window, or cover the output screen: `/mapmap/output/mode ,s <hidden|window|screen>`  
Choose the output screen for this session, by its name: `/mapmap/output/screen ,s <name>`  
Or by its number, from 1: `/mapmap/output/screen ,i <number>`  
Place the output window: `/mapmap/output/window ,iiii <x> <y> <width> <height>`

The names and numbers of the screens are those that `mapmap --list-screens` writes. Covering the screen of MapMap does not ask first, so that an installation with a single screen starts on its own. The place of the window is in the coordinates of the desktop: it applies at once when the output is in a window, else the next time it is.

## Main window

Show the editor alone, the bottom section alone (such as the cues of a video), or both: `/mapmap/view/panels ,s <editor|bottom|both>`

## Security

OSC has no authentication. By default MapMap listens on the loopback
interface only (`127.0.0.1`), so OSC is reachable solely from the same
computer. To control MapMap from another device, enable **Accept OSC from
the network** in *Preferences > OSC Setup* — only on a trusted show network.

The `/mapmap/quit` command is ignored unless **Allow OSC to quit the
application** is enabled in the same panel, so a remote sender cannot close
the app during a show. MapMap never asks to save when OSC quits it: with
unsaved changes, `/mapmap/quit` is ignored, with a warning in the log, and
`/mapmap/quit ,i 1` quits and loses them.
