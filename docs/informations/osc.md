# Controlling MapMap with OSC

MapMap listens to Open Sound Control (OSC) messages. Another software, a script or a control surface can then play the videos, move the shapes and change the settings of a project during a show.

## In short

- MapMap receives OSC over UDP, on port **12345**. Change the port in *Preferences > OSC Setup*, or start MapMap with `--osc-port <port>`.
- Only the computer MapMap runs on can send messages, unless you allow the network (see *Security*).
- Every address starts with `/mapmap`.
- MapMap only receives: it sends no answer.

Three messages to try from a terminal, with `oscsend` of the liblo tools:

```
oscsend localhost 12345 /mapmap/pause
oscsend localhost 12345 /mapmap/play
oscsend localhost 12345 /mapmap/layer/3/opacity f 0.5
```

The last one makes the layer of id 3 half transparent.

## How to read this page

A message is written as its address, the types of its arguments after a comma, then its arguments:

`/mapmap/layer/3/opacity ,f 0.5`

| Type | What it is | Example |
|---|---|---|
| `i` | A whole number | `3` |
| `f` | A real number | `0.5` |
| `s` | A text | `"movie.mov"` |

Most software finds the types by itself from the arguments you give: you only type the address and the arguments.

Words between `<` and `>` are to be replaced: `<id>` by the id of an element, `<name>` by a name.

## The id of an element

Each source, layer, group and effect of a project has an id: a whole number that it keeps for as long as it exists, saved with the project. A source and a layer can have the same id: the address says which one is meant.

To find an id:

- Select the source, the layer or the group: its settings show its **ID**.
- Or ask the MCP server, with the tools `list_sources`, `list_layers` and `list_groups`. `get_source` and `get_layer` give the ids of the effects.

## Two ways to write a message

There are two ways to say which element a message is for. Both work, and they can be mixed freely.

| | Id in the address | Id as the first argument |
|---|---|---|
| Written | `/mapmap/layer/<id>/<setting> <value>` | `/mapmap/layer/<setting> <id> <value>` |
| Example | `/mapmap/layer/3/opacity ,f 0.5` | `/mapmap/layer/opacity ,if 3 0.5` |
| Chooses | One element, by its id | One element by its id, or several by their name |
| Reaches | Every setting, also those of shapes, effects and cues | The settings of the element itself, and the commands |
| Good for | A fader or a button: one address, one value | A script, or several elements at once |

MapMap tells them apart by what follows `source`, `layer` or `group`: a number is an id, a word is a setting or a command.

Use the **id in the address**, unless you need a name pattern or one of the commands marked *first argument only* below.

The same thing done both ways:

| Id in the address | Id as the first argument |
|---|---|
| `/mapmap/source/2/opacity ,f 0.5` | `/mapmap/source/opacity ,if 2 0.5` |
| `/mapmap/source/2/color ,s "#ff0000"` | `/mapmap/source/color ,is 2 "#ff0000"` |
| `/mapmap/source/2/position ,f 12.5` | `/mapmap/source/seek ,if 2 12.5` |
| `/mapmap/source/2/playing ,i 0` | `/mapmap/source/pause ,i 2` |
| `/mapmap/layer/3/visible ,i 0` | `/mapmap/layer/visible ,ii 3 0` |
| `/mapmap/layer/3/group_id ,i 4` | `/mapmap/layer/group ,ii 3 4` |
| `/mapmap/layer/3/output/vertices/5 ,ff 10 20` | `/mapmap/layer/vertex/xy ,iiff 3 5 10 20` |
| `/mapmap/group/4/solo ,i 1` | `/mapmap/group/solo ,ii 4 1` |

### Several elements at once, by name

With the id as the first argument, a text in place of the id chooses every element whose name matches it. The text is a pattern, as for file names. It is case-sensitive.

| In the pattern | Matches |
|---|---|
| `*` | Any characters, or none |
| `?` | One character |
| `[0-9]` | One of the characters listed, here a digit |

| To do this | Send this |
|---|---|
| Set the opacity of the source named "movie.mov" to 10% | `/mapmap/source/opacity ,sf "movie.mov" 0.1` |
| Set the opacity of every source whose name starts with "movie-" to 50% | `/mapmap/source/opacity ,sf "movie-*" 0.5` |
| Rewind every source whose name ends with ".mov" | `/mapmap/source/rewind ,s "*.mov"` |
| Move these sources back by 5 seconds | `/mapmap/source/skip ,sf "*.mov" -5` |
| Put the layers "mesh-0" to "mesh-9" in solo | `/mapmap/layer/solo ,si "mesh-[0-9]" 1` |
| Hide every group whose name starts with "wall" | `/mapmap/group/visible ,si "wall*" 0` |

## The whole project

| To do this | Send this |
|---|---|
| Play | `/mapmap/play` |
| Pause | `/mapmap/pause` |
| Go back to the start | `/mapmap/rewind` |
| Go into performance mode | `/mapmap/project/performance ,i 1` |
| Go back to edit mode | `/mapmap/project/performance ,i 0` |
| Mute all the sound | `/mapmap/project/muted ,i 1` |
| Give the sound back | `/mapmap/project/muted ,i 0` |
| Set the general volume, from 0, silent, to 1 | `/mapmap/project/volume ,f 0.5` |
| Black out the output | `/mapmap/project/output_hidden ,i 1` |
| Show the output again | `/mapmap/project/output_hidden ,i 0` |
| Set the general opacity of the output, from 0, black, to 1 | `/mapmap/project/output_opacity ,f 0.5` |
| Link the general opacity and the general volume | `/mapmap/project/levels_linked ,i 1` |
| Quit | `/mapmap/quit` |
| Quit without saving | `/mapmap/quit ,i 1` |

In performance mode, the shapes of the layers cannot be moved or changed from the interface, the keys or controllers, and nothing can be added or deleted. OSC and MCP still move the shapes, so that a control desk or a script keeps its hand during a show.

The general volume turns the sound of all the videos down without changing the volume of each one. It is the position of a slider, on the scale of a mixing desk: at 0.5 the sound is about 16 decibels lower. Moving it while the sound is muted does not give the sound back: it sets the level the sound comes back at.

The general opacity darkens the output window only: the editor keeps showing the whole image, and the test signal is never darkened. Blacked out, the output shows nothing, not even the shapes under the mouse. Linked, the image leads the sound: the general opacity moves the general volume in proportion, so that both reach 0 together and each comes back to its own level. The general volume still moves alone, and the image leads it from its new level. Blacking out the output then silences the sound too, without muting it: the sound comes back with the image, and a mute of its own stays.

The settings of the project itself have no id: `/mapmap/project/<setting> <value>`.

`/mapmap/quit` is ignored unless you allow it (see *Security*), and when the project has unsaved changes.

## Sources

The tables give each setting with the id in the address. With the id as the first argument, move the id: `/mapmap/source/2/opacity ,f 0.5` becomes `/mapmap/source/opacity ,if 2 0.5`.

### Every source

| Setting | Send this | Value |
|---|---|---|
| Name | `/mapmap/source/<id>/name ,s <name>` | A text |
| Opacity | `/mapmap/source/<id>/opacity ,f <opacity>` | From 0, transparent, to 1, opaque |
| Lock | `/mapmap/source/<id>/locked ,i <locked>` | 1 locked, 0 unlocked |

### Playing a source alone

These commands exist with the id as the *first argument only*.

| To do this | Send this |
|---|---|
| Play | `/mapmap/source/play ,i <id>` |
| Pause | `/mapmap/source/pause ,i <id>` |
| Go back to the start | `/mapmap/source/rewind ,i <id>` |
| Go to a moment of a video file, in seconds | `/mapmap/source/seek ,if <id> <seconds>` |
| Move forward in a video file by some seconds, or back when negative | `/mapmap/source/skip ,if <id> <seconds>` |

A source paused alone stays paused when the whole project plays again, until it is played alone.

### A color

| Setting | Send this | Value |
|---|---|---|
| Color | `/mapmap/source/<id>/color ,s <color>` | A color, such as `"#ff0000"` |

### An image

| Setting | Send this | Value |
|---|---|---|
| File | `/mapmap/source/<id>/uri ,s <file>` | The path of the file, such as `"/path/to/image.png"` |
| Speed of an animated image | `/mapmap/source/<id>/rate ,f <rate>` | 1 is the speed of the file, 0.5 half of it, 2 twice. A negative speed plays backwards |

### A video file

| Setting | Send this | Value |
|---|---|---|
| File | `/mapmap/source/<id>/uri ,s <file>` | The path of the file, such as `"/path/to/clip.mov"` |
| Speed | `/mapmap/source/<id>/rate ,f <rate>` | 1 is the speed of the file, 0.5 half of it, 2 twice, 0 stopped |
| Volume | `/mapmap/source/<id>/volume ,f <volume>` | From 0, silent, to 1 |
| Mute | `/mapmap/source/<id>/muted ,i <muted>` | 1 silent, 0 back to the volume |
| Play alone | `/mapmap/source/<id>/playing ,i <playing>` | 1 plays this video, 0 pauses it alone |
| Position | `/mapmap/source/<id>/position ,f <seconds>` | A moment of the video, in seconds |

A video cannot play backwards yet: a negative speed stops it.

A position is kept between the start and the end of the video. One received before the video is loaded is done once it is. A paused video shows the image at the new moment. A camera cannot be sought.

The duration of a video is its setting `duration`, in seconds. It can only be read: the MCP tool `get_source` gives it, with the `position`.

A file sent again to the video that already plays it does nothing, so that a repeated message does not start the video again. To load the file again each time, turn on *Allow message with existing media source* in *Preferences > OSC Setup*.

### The cues of a video file

A video file has eight cues, numbered from 1 to 8, kept with the file: every source reading it has the same ones. They exist with the id *in the address only*.

| To do this | Send this |
|---|---|
| Jump to cue 3 and play from there | `/mapmap/source/<id>/cues/3/go ,i 1` |
| Place or move cue 3 where the video plays | `/mapmap/source/<id>/cues/3/set ,i 1` |
| Place or move cue 3 at a moment, in seconds | `/mapmap/source/<id>/cues/3/time ,f <seconds>` |
| Name cue 3 | `/mapmap/source/<id>/cues/3/name ,s <name>` |
| Color cue 3 | `/mapmap/source/<id>/cues/3/color ,s "#e03030"` |
| Remove cue 3 | `/mapmap/source/<id>/cues/3/clear ,i 1` |

`go`, `set` and `clear` are buttons: each message with a value other than 0 presses them once, and 0, the release of a pad, does nothing. `go` on an empty cue places it where the video plays.

### A generator

A generator, such as Checker, Grid or Color Wheel, draws its image with a shader. Each setting of its panel has an address, named as in the shader file.

| To do this | Send this |
|---|---|
| Draw the image of a Gradient, a Noise or a Color Wheel 1024 pixels wide and high | `/mapmap/source/<id>/resolution ,i 1024` |
| Draw the image of a Checker, a Grid or a Color 2048 pixels wide | `/mapmap/source/<id>/width ,i 2048` |
| Unlink its width and its height, then make it 512 pixels high | `/mapmap/source/<id>/resolution_linked ,i 0` then `/mapmap/source/<id>/height ,i 512` |
| Give a Checker 8 squares on each side | `/mapmap/source/<id>/count ,i 8` |
| Color the lines of a Grid in green | `/mapmap/source/<id>/line_color ,s "#00ff00"` |
| Give a Color Wheel 6 segments | `/mapmap/source/<id>/segments ,i 6` |
| Write two lines with a Text | `/mapmap/source/<id>/text ,s "Bienvenue\nà Sutton"`, where `\n` is the character of a new line |
| Make the letters of a Text as large as its image allows | `/mapmap/source/<id>/fit ,i 1` |
| Make a Text scroll across its image, twice a minute | `/mapmap/source/<id>/scroll ,s "horizontal"` then `/mapmap/source/<id>/speed ,f 2` |
| Stop a Text that scrolls, then put it in the middle of the image, where a centred text stands at half its course | `/mapmap/source/<id>/speed ,f 0` then `/mapmap/source/<id>/position ,f 0.5` |
| Make a Text arrive letter by letter, as a typewriter | `/mapmap/source/<id>/animation ,s "appear"` then `/mapmap/source/<id>/animation_unit ,s "letter"` |
| Play the scrolling and the animation of a Text again from their start | `/mapmap/source/<id>/rewind ,i 1` |

The MCP tool `list_settings` gives the settings of a source, with their bounds and their options.

## Layers

The tables give each setting with the id in the address. With the id as the first argument, move the id: `/mapmap/layer/3/opacity ,f 0.5` becomes `/mapmap/layer/opacity ,if 3 0.5`.

"mapping" is still accepted in place of "layer". The former "paint" addresses are now "source" addresses.

### The layer itself

| Setting | Send this | Value |
|---|---|---|
| Name | `/mapmap/layer/<id>/name ,s <name>` | A text |
| Opacity | `/mapmap/layer/<id>/opacity ,f <opacity>` | From 0, transparent, to 1, opaque |
| Visible | `/mapmap/layer/<id>/visible ,i <visible>` | 1 shown, 0 hidden |
| Solo | `/mapmap/layer/<id>/solo ,i <solo>` | 1 in solo, 0 not |
| Lock | `/mapmap/layer/<id>/locked ,i <locked>` | 1 locked, 0 unlocked |
| Blend mode | `/mapmap/layer/<id>/blend ,s <mode>` | One of the modes below, or its place in the list from 0 |
| Place in the stack | `/mapmap/layer/<id>/depth ,i <depth>` | A row, from 0 at the top; past the bottom, the bottom |
| Source | `/mapmap/layer/<id>/source_id ,i <source id>` | The id of the source to show |
| Group | `/mapmap/layer/<id>/group_id ,i <group id>` | The id of a group, or 0 for no group |

The blend modes, in order: `normal`, `multiply`, `screen`, `add`, `overlay`, `soft_light`, `color`, `luminosity`, `difference`.

| To do this | Send this |
|---|---|
| Put layer 3 in Overlay | `/mapmap/layer/3/blend ,s "overlay"` |
| The same, by its place in the list | `/mapmap/layer/3/blend ,i 4` |
| Put layer 3 back in Normal | `/mapmap/layer/3/blend ,i 0` |

With the id as the first argument, the group of a layer is written `group`, not `group_id`: `/mapmap/layer/group ,ii <id> <group id>`.

A layer put in a group moves next to the other layers of the group, on top of them. Taken out of its group, it goes just above the group. Moving a layer of a group, by its depth or with the MCP tool `move_layer`, keeps it in its group; a layer in no group moves over a whole group, never into it.

### The shapes of a layer

A layer has an output shape, drawn in the output, and for most sources an input shape, which picks the part of the source it shows. Their settings are under `output` and `input`, with the id *in the address only*. Points are numbered from 0; positions are in pixels.

| To do this | Send this |
|---|---|
| Move point 5 of the output shape to (10, 20) | `/mapmap/layer/<id>/output/vertices/5 ,ff 10 20` |
| Move point 0 of the input shape to (0, 0) | `/mapmap/layer/<id>/input/vertices/0 ,ff 0 0` |
| Give a mesh four columns of points | `/mapmap/layer/<id>/output/n_columns ,i 4` |
| Give a mesh three rows of points | `/mapmap/layer/<id>/output/n_rows ,i 3` |
| Lock the points of the output shape | `/mapmap/layer/<id>/output/locked ,i 1` |

A mesh has from 2 to 32 columns and rows of points.

The points of a free shape move by the same addresses, whatever their number. Its outline in the source moves only as a whole: moving one of its points by itself puts it back, and moving the shape, flipping it or rotating it moves the whole outline. Moving a point of its output shape never makes the image slide in it. The handles that curve its sides have no address: a point moved by OSC takes its handles along.

### Moving, flipping and turning a layer

These commands exist with the id as the *first argument only*.

| To do this | Send this |
|---|---|
| Move the layer so that its center is at (x, y) | `/mapmap/layer/move/xy ,iff <id> <x> <y>` |
| Move the layer by (dx, dy) | `/mapmap/layer/translate/xy ,iff <id> <dx> <dy>` |
| Move a point of the output shape | `/mapmap/layer/vertex/xy ,iiff <id> <point> <x> <y>` |
| Move a point of the input shape | `/mapmap/layer/vertex/source/xy ,iiff <id> <point> <x> <y>` |
| Flip the shape from left to right | `/mapmap/layer/flip/horizontal ,i <id>` |
| Flip the shape from top to bottom | `/mapmap/layer/flip/vertical ,i <id>` |
| Turn the shape a quarter turn clockwise | `/mapmap/layer/rotate/cw ,i <id>` |
| Turn the shape a quarter turn the other way | `/mapmap/layer/rotate/ccw ,i <id>` |
| Turn the shape a half turn | `/mapmap/layer/rotate/180 ,i <id>` |

To flip or turn the image inside the shape, without moving the shape, add `source` after `flip` or `rotate`: `/mapmap/layer/flip/source/horizontal ,i <id>`, `/mapmap/layer/rotate/source/cw ,i <id>`.

## Groups

A group gathers layers that follow one another in the stack. Its state adds to that of each of its layers: a layer is shown when its eye and that of its group are open; a group in solo puts its layers in solo; a locked group locks its layers; the opacity of a layer is multiplied by that of its group.

| Setting | Send this | Value |
|---|---|---|
| Name | `/mapmap/group/<id>/name ,s <name>` | A text |
| Opacity | `/mapmap/group/<id>/opacity ,f <opacity>` | From 0, transparent, to 1, opaque |
| Visible | `/mapmap/group/<id>/visible ,i <visible>` | 1 shown, 0 hidden |
| Solo | `/mapmap/group/<id>/solo ,i <solo>` | 1 in solo, 0 not |
| Lock | `/mapmap/group/<id>/locked ,i <locked>` | 1 locked, 0 unlocked |
| Folded in the list | `/mapmap/group/<id>/collapsed ,i <collapsed>` | 1 folded, 0 unfolded |

With the id as the first argument: `/mapmap/group/opacity ,if <id> <opacity>`.

Groups are created and deleted with the MCP tools `create_group` and `delete_group`.

## Effects

The settings of an effect put on a source, a layer or a group are under `effect/<id of the effect>`, with the id *in the address only*. The address names the effect, not its rank: it stays the same when the effects are moved.

| To do this | Send this |
|---|---|
| Turn off effect 7 of layer 3 | `/mapmap/layer/3/effect/7/enabled ,i 0` |
| Dose effect 7 of layer 3 at half | `/mapmap/layer/3/effect/7/mix ,f 0.5` |
| Lower the saturation of effect 4 of source 2, a Color Adjustment | `/mapmap/source/2/effect/4/saturation ,f 0.2` |
| Move the center of effect 5 of source 2, a Kaleidoscope | `/mapmap/source/2/effect/5/center ,ff 0.25 0.25` |
| Dose effect 9 of group 4, a Colorize, at half: every layer of the group changes | `/mapmap/group/4/effect/9/mix ,f 0.5` |

Every effect has `enabled` and `mix`. Its other settings are those of its panel, named as in its shader file: the MCP tool `list_settings` gives them.

Adding, removing or moving an effect by OSC is not possible yet: use the interface, or MCP.

## The output window

| To do this | Send this |
|---|---|
| Hide the output | `/mapmap/output/mode ,s "hidden"` |
| Show the output in a window | `/mapmap/output/mode ,s "window"` |
| Cover the output screen | `/mapmap/output/mode ,s "screen"` |
| Choose the output screen for this session, by its name | `/mapmap/output/screen ,s <name>` |
| The same, by its number, from 1 | `/mapmap/output/screen ,i <number>` |
| Place the output window | `/mapmap/output/window ,iiii <x> <y> <width> <height>` |

The names and numbers of the screens are those that `mapmap --list-screens` writes. Covering the screen of MapMap does not ask first, so that an installation with a single screen starts on its own. The place of the window is in the coordinates of the desktop: it applies at once when the output is in a window, else the next time it is.

## The main window

| To do this | Send this |
|---|---|
| Show the editor alone | `/mapmap/view/panels ,s "editor"` |
| Show the bottom section alone, such as the cues of a video | `/mapmap/view/panels ,s "bottom"` |
| Show both | `/mapmap/view/panels ,s "both"` |

## How values are read

| Kind of setting | Send | Notes |
|---|---|---|
| Number | `f` or `i` | A value outside the range of the setting is brought back into it: an opacity of 1.5 becomes 1 |
| Whole number | `i` | |
| On or off | `i` | 1 is on, 0 is off. Any other number is on, like the 127 that controllers send. The texts "true" and "false" are accepted too |
| Text | `s` | |
| Color | `s` | `"#rrggbb"`, such as `"#ff0000"` for red; or `"#aarrggbb"`, with the opacity first |
| Choice | `s` or `i` | The id of an option, or its place in the list from 0 |
| Point | `ff` | Its x, then its y |

With the id in the address, every argument is part of the value. With the id as the first argument, the value is the one argument that follows the id.

## When nothing happens

MapMap leaves aside a message it cannot use, and goes on.

- A value of the wrong kind, such as a color that cannot be read, is refused with a warning. So is a setting that the element does not have.
- Warnings go to the console window of MapMap and to the file `mapmap.log` of the temporary folder of the system, not to the terminal.
- Start MapMap with `--verbose` to see each message it receives, and why one was not used.

What to check first:

| Check | Why |
|---|---|
| The port | 12345, unless it was changed in the preferences or with `--osc-port` |
| The computer | From another computer, the network must be allowed (see *Security*) |
| The id | Is it the id of a source, or that of a layer? |
| The number of arguments | A point takes two numbers. With the id in the address, the id is not an argument |
| The kind of element | `position` is for a video file, `n_columns` for a mesh |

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
