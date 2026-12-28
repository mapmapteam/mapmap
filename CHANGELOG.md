# Release notes for MapMap

## 1.0.0-beta.2 - unreleased

New:

- Make backup copies of the project while it changes: after 20 changes or 2 minutes, never in the middle of a gesture, when MapMap goes to the background and on entering performance mode, then none until leaving it. They are kept in a hidden folder of MapMap, never next to the project: the 10 latest of each project by default. Preferences > Interface sets when copies are made, how many are kept, and deletes the copies of projects unchanged for 30 days, or all of them at once. When MapMap stopped before the changes of a project were saved, opening it again, or launching MapMap, offers to open its latest copy, with its videos paused; File > Recover a Backup Copy… goes back to an earlier one. Launched with `--performance` or `--fullscreen`, MapMap opens the project as it was saved and says in its log that a copy waits. Open Recent now asks to save the changes first, as Open does.
- Add generators, sources drawn by the graphics card: Checker, Grid and Color, to fit shapes to surfaces, then Color Wheel, in File > Add Generator or with the generator button of the toolbar, which replaces the color button. Each has its own settings. Its resolution is chosen among square presets, from 256 × 256 to 4096 × 4096, or typed; a graphics card that cannot draw that large draws the largest it can. The image of Checker, Grid and Color has a width and a height, linked by a chain that keeps their proportions; on a rectangle, the cells of Checker and Grid stretch with it, as in MadMapper, and the lines of Grid keep their thickness in pixels. That of Gradient, Noise and Color Wheel stays square. A shader says that its image may be rectangular with the key `IMAGE_SHAPE`, MapMap's own. The image is drawn once per frame, whatever the number of views that show it.
- Text, a generator of a text of one or several lines on a transparent background, in File > Add Generator. Its letters have a size in pixels of its image, or are made as large as the image allows (Fit); bold, italic, a colour that may be transparent, a background, an outline under or instead of the letters, and smooth or sharp edges. The lines are aligned across and in the height of the image, go on to the next one between two words, anywhere, or not at all, and are written left to right, right to left, or as the letters say. Eight fonts are shipped with MapMap, Atkinson Hyperlegible first, under free licences listed in `resources/fonts/CREDITS.md`; the fonts of the computer come after them. In the menu of the fonts, each name is written in its font, the fonts chosen lately come first, a part of a name typed in the field lists the fonts that hold it, and each font reached with the arrows shows on the text at once; Escape gives back the font it had. A font missing on another computer is drawn there with Atkinson Hyperlegible, says the log, and comes back once installed. The text is typed on several lines: Enter starts a line, Ctrl+Enter or leaving the field shows it, Escape gives back the text shown. The image is drawn again only when a setting changes. `examples/text.mmp` shows three texts, one in a missing font.
- Color Wheel draws colour wheels, spirals, concentric rings and polar checkerboards, straight or twisted, over its whole image, from one set of settings, without modes: segments around the circle, rings along the radius, a twist that winds the segments into spirals, a smoothness, a palette chosen among presets, a hue shift, radial saturation and lightness, a rotation in revolutions per minute that never jumps when its speed changes, and a flow that moves the rings away from the centre or towards it, in radii per minute, at the same speed whatever their number. Presets set the geometry. The radial colour and the animation are folded at first.
- Gradient, a generator of the colours of a palette, linear, radial, conic or in a diamond, repeated and mirrored: a gradient, stripes, waves or rings, with a centre and an angle. Midpoint sets how much room the first colours take, down to one colour over the whole image at its ends, 0 or 100 %, whatever the softness; Softness goes from bands of plain colour with sharp edges, smoothed over a pixel, to colours blended all along. It moves along its shape as soon as it is added, at a speed in repeats per minute that never jumps when it changes; Offset moves it by hand, so that a fader or an OSC message drives it at a speed of 0. A slight dithering hides the steps between colours on a large projection. Its linear and radial forms start from the ISF files of Carter Rosenberg (MIT License), credited in `resources/shaders/CREDITS.md`.
- Noise, a generator of noise between two colours: smooth clouds, cells around points that wander, or a plasma, with a scale, a number of layers of detail and a seed that changes the pattern. It moves as soon as it is added and comes back to where it started a given number of times per minute, without ever sliding or jumping. Smooth and Cells start from the ISF files of VIDVOX and the simplex noise of Ashima Arts and Stefan Gustavson (MIT License).
- Gradient takes its colours from a palette: two or three colours of one's choice, blended in a straight line in OKLab, the colour space of Björn Ottosson (MIT License), where the lightness changes evenly to the eye (Linear), or around the colour wheel, always in the order of the rainbow (Circular) or always the other way (Reverse Circular), so that the hues slide smoothly when a colour changes; or colours computed from one hue: monochromatic, analogous, complementary, triadic, the whole spectrum, or greys. A single Hue slider turns them all, for a fader; Saturation and Brightness adjust them, and Contrast spreads their lightness apart around its middle, or draws it together. Softness counts for the palettes of two or three colours; the monochromatic one, the spectrum and the greys, steps along one scale, always blend. The palette is the same block of GLSL in every shader that has one, so that the file stays standard ISF; its colours are computed once a frame, in a small pass of their own, not for each pixel.
- Noise blends its colours as Blend says: in a straight line (RGB), through the hues the shorter way round the colour wheel (Hue), or the longer way round (Rainbow), which goes through all the hues when both colours have the same. The hues go through OKLab, the colour space of Björn Ottosson (MIT License), so that the lightness stays even.
- The inspector shows pale a setting that another one makes meaningless for now, such as Color C of Gradient with a palette of two colours, its Hue and Saturation with the greys, its Center for a linear gradient, Reverse at a speed of 0, the Detail of cells in Noise, or the Channels of Invert while the colours are kept; its tooltip says when it counts. It can still be changed, to prepare a value. A shader says it with the key `ACTIVE_IF` of an input or a group, MapMap's own, which other ISF software ignores. MCP says `"active": false` for such a setting. See `docs/extensions/isf.md`.
- A choice of an ISF generator can set other inputs, numbers, switches or points, with the key `PRESETS`, MapMap's own: it shows the option that their values match, and the project keeps the values.
- Reaction Diffusion, a generator of spots and mazes that grow and move as on the skin of an animal (the model of Gray and Scott). Two sliders choose the pattern among all those that live: Structure, its form, from soft blobs and spots to stripes, branches and veins, and Density, from sparse to filled. Whatever their values, the pattern lives: the edges of the region where patterns live are measured. Its fourteen presets, Embers, Reef, Cinders, Magma, Spots, Coral, Holes, Sprinkles, Brain, Mold, Noodles, Twigs, Veining and Pebbles, are places of Structure and Density, chosen above them: moving one makes the preset Custom, and Custom brings back one's own. A change of preset, of Structure or of Density, turns the pattern into the new one without starting again, in one to three seconds. Beside them, Reset starts again, Clear empties it and Add Drop throws one drop, from which the pattern grows again on an empty image; Step is in Advanced. In the group Motion, Flow carries the pattern along a current that swirls, and Drift lets the pattern stray from place to place along that current, so that neighbouring presets share the image; Variation, from 0 to 100 %, says how much the current changes with time, smoothly, from still to a renewal about every 5 seconds. It starts from drops, with its Seed, as large as Drop Size says, in cells of the simulation, and exactly so many that their surfaces cover the share of the image of Coverage: the larger, the fewer. The drops are uneven ellipses, stretched along any direction, which grow faster than round and even drops in every preset, and die out in none; Auto Reset, a safety on at first, sows them again by itself when the image stays empty or plain. In the group View, Position, Scale and Rotation frame it at once, without starting again, as the effect Transform frames an image; the simulation being closed on itself, the pattern goes out on one side and comes back on the other. Precision, in Advanced, reads 8 neighbours instead of 4, for rounder spots at a higher cost. Grid Size, in Advanced, gives the simulation 128 to 1024 cells along the shorter side of the image, 256 at first, and along the other as many more as the image is longer, or a cell to each pixel with Follow Resolution: a larger grid shows more patterns, finer, at a higher cost, and finer drops with them. Its image may be a rectangle, a square at first, its width and its height linked: its cells stay square and its swirls round. Its colours come from the palette of Gradient, from black to white at first, as Gradient, so as not to suggest colours; Midpoint, as in Gradient, moves the middle of the colours along the values of the pattern: with two sharp colours, the pattern looks thicker or thinner, down to one colour at its ends. Seen from close, at more than 4 pixels to a cell, the cells are read through a cubic B-spline, so that the edges of the spots stay round instead of showing facets. It starts from grayscott of jsexp by P. M. Neila (BSD 3-Clause License), credited in `resources/shaders/CREDITS.md`.
- Generators can keep their image from one frame to the next: ISF shaders of several passes, which draw into images of their own, kept or not, in floating-point numbers if they ask. Such a simulation advances by generations of a fixed duration, at the same pace whatever the frame rate, at the rate given by the key `SIMULATION`, MapMap's own; it gets three settings, Speed, and the buttons Reset and Step, reached by OSC, MCP and the links, which the file may put into its groups with the key `BUTTON_GROUPS`. A simulation that no shape shows is not computed; its icon shows it after two seconds of simulation. At start-up, MapMap tries whether the graphics card draws into images of floating-point numbers, and says it in the log; if not, the shaders that need them are refused. See `docs/extensions/isf.md`.
- The `event` inputs of ISF shaders are buttons, as Go of a cue, instead of switches. A button bears its name, without a label beside it, and buttons that follow one another share a row.
- A `point2D` input of an ISF shader with the key `RANGE`, MapMap's own, is a range: a low and a high value on one slider with two handles. Other ISF software shows a point.
- A color is now a generator: its layers have an input shape, like those of an image, and its image is 256 × 256 by default. Projects with the color sources of earlier versions open with color generators and look the same: the alpha of their color, which was not drawn, is dropped. The MCP tool `create_color_source` creates a color generator.
- Checker, Grid and Color Wheel are shader files in the ISF format, shipped in the folder `shaders` of MapMap: editing one changes the generator at the next start. MapMap reads ISF generators of one pass, adds a few keys of its own and of MadMapper to say how their settings are shown, and the time bases and animators of MadMapper to keep their animations from jumping, and lists each shipped shader in File > Add Generator. Projects with the generators of earlier versions open as before. See `docs/extensions/isf.md`.
- A source that this version cannot open, such as a Syphon source on GNU/Linux or Windows, is kept with its layers: it shows a "missing" image and is saved as it was read, so that it comes back on a computer that can open it.
- The MCP tools that describe a source give its type, as in project files (`type`: `mapmap:video`, `mapmap.shaders:checker.fs`…), and its category (`category`: `video`, `image`, `live` for Syphon, `generator`, or `unknown`). `type` named the family before.
- The log of `--frame-stats` gives the time spent drawing the image of each generator, as the step `render`, and for a simulation the generations it computed per frame, on average and at most.
- Project files give the type of each source, layer, shape and effect under the key `type`, written `<provider>:<name>` so that an extension can never take the name of another type: `mapmap:video`, `mapmap:texture-layer`, `mapmap:mesh`, `mapmap.shaders:checker.fs`. Projects of earlier versions, which wrote `className`, open as before; a project saved with this version opens empty in 1.0.0-beta.1. The output resolution is written `output_resolution`, in snake_case like the other keys. See `docs/project-format.md`.
- Opening a project saved by a later version of MapMap says so, and saving over it asks first: this version keeps what it does not know, but the later version may not open the project as it was.
- Save numeric and boolean settings using native JSON types. Saving upgrades a beta.1 project to beta.2. To migrate a separate copy using Python, run `python3 scripts/convert-beta1-project.py show.mmp`.
- Resolve relative image and video paths from the project directory so a show can move with its media. Save As keeps the same media targets.
- Check the structure of a project before replacing the open one and report entries skipped during loading.

- Convert the colors of camera sources on the graphics card when the camera gives YUV images, like videos.
- Measure the time of each step of the image path with the option `--frame-stats`: one line per second in the log. `--frame-stats-sync` waits for the graphics card to give the real cost of each step, and `--force-cpu-conversion` converts the colors of videos on the processor, to compare.
- Give each project an output resolution, chosen in View > Output Resolution among common projector resolutions, or set by hand. The output window scales it to fill the output screen. New projects take the resolution set in the preferences, which can follow the output screen; older projects take the size of the output screen.
- Rotate and scale the selected layer with a single handle, on the right of its image. Press R to only rotate, S to only scale, T for both, or click the handle to switch; Shift for steps of 15° or 10 %, Ctrl (Cmd on macOS) for fine motion. The handle shows which way the image is set in the layer, and replaces the thick first edge.
- Adjust sources and layers in a new inspector, made from their settings: a Surface tab for the layer and its shapes, a Media tab for its source, folding groups, and a control made for each kind of setting (slider with field and unit, switch, chips that wrap onto up to three lines or else a menu, XY pad, two-handle slider, colour picker with recent colours, and a bar of opacity for the colours that may be transparent, such as that of a Color generator, whose code then has eight digits, #80FF8800 for half transparent, as in project files and OSC). Double-click a row for the default value, drag a label to adjust it (Shift for fine steps), use the arrow keys in a field (Shift for ten steps). Numbers are written in the language of the interface. The Media tab says when the source is shared by several layers.
- Link a key of the computer keyboard to a setting: choose Edit > Keyboard Learn, click a control outlined in blue (the eye, the solo or the lock of a layer, a row of the inspector), then press a key; a blue banner shows while keys are being learned. The key switches a switch, chooses the next option of a menu, or sends a slider from one end to the other. MapMap refuses the keys it already uses. The tooltips name the key, Window > Links lists the links, and the project keeps them. In Window > Links, the row of a link lights up when its key is pressed, and a key can also always turn its setting on or off, so that one key shows a layer and another hides it. Edit > Learned Keys Active turns them all off while typing for something else, and the status bar says whether they act, and how many act when a project opens.
- Receive MIDI devices: MapMap listens to every MIDI input, and sees a device plugged in after it starts. The MIDI tab of Preferences > Controls lists the devices, with a box to ignore each, and shows the last message received. MapMap includes RtMidi 6.1.0; on Linux, it needs the package `libasound2-dev` to be built.
- Link a MIDI control to a setting: choose Edit > MIDI Learn, click a control outlined in blue, then move a knob or a fader, or press a pad. A knob or a fader follows: the setting goes to its position; a switch turns on from the middle. A pad or a key of a MIDI keyboard acts when pressed, like a key of the computer keyboard. A right-click on a row of the inspector learns a MIDI control for it. The tooltips, the inspector and Window > Links show the MIDI controls, and the project keeps them, whatever the port of the device.
- Move a vertex with keys or MIDI controls, to set a corner of a shape from in front of the surface: while learning, click a vertex in an editor, then press a key or a pad for each direction, right, left, up and down, or turn a knob for each coordinate. Each press moves the vertex a pixel, a key held down keeps moving it, and a knob moves it as much as it turns. A key, a pad or a knob linked to a slider can also increase or decrease it by steps, chosen in Window > Links.
- Receive game controllers, by cable or wireless, through SDL 2 (optional at build time; not yet on Windows): Preferences > Controls > Game controllers lists those connected and shows the last button pressed or stick pushed, and `--list-gamepads` writes them in the terminal, without a window, to check a controller before a show. A controller that SDL does not know can be described in `gamecontrollerdb.txt`, in the folder of the data of MapMap. Linking their buttons and sticks to settings comes in a later version.
- Control the playback of a video file alone: go to a moment with `/mapmap/source/seek ,if <id> <seconds>`, move forward or back with `/mapmap/source/skip`, by id or by name pattern; mute it without losing its volume (`muted`, saved in the project); pause it alone with the Play switch of the inspector, which a key or a MIDI pad can learn, or with its setting `playing`. A paused video shows the image at the moment it was sent to, and a seek received before the video is loaded is done once it is. The inspector shows the duration of a video; the MCP tool `get_source` gives its `position` and `duration` in seconds, `set_property` seeks, and the new tool `skip_source` moves forward or back (#457, #512).
- A source paused alone by OSC (`/mapmap/source/pause`) stays paused when the whole project plays again or a layer is shown.
- Place up to eight cues in a video file and jump to them with a key or a MIDI pad: the Cues tab of the bottom section shows the cues of the video chosen as a list, one row per cue with its colour, its name, its moment, and the buttons Go, Set and Clear, which a key or a pad can learn, and as a grid of eight pads, which a click plays and a right click renames, colours, sets or clears; the cue reached stands out in both, and a cue is gray until it is coloured. Go jumps to the exact image of the cue and plays the video, even when paused; on an empty cue, it places the cue where the video plays. A bar shows the cues and where the video plays, and the status bar says which cue was reached or placed. The cues belong to the file: every source reading it has the same, and the project keeps them under `media`. OSC and MCP reach them at `cues/<number>/go`, `set`, `clear`, `time`, `name` and `color`.
- Put an effect on a source, which changes all its shapes, or on a layer, which changes only its shape. The first effect, Color Adjustment, sets the brightness, the contrast, the saturation and the hue. Effects are ISF shaders that read an image; the same file serves both places. An effect shows as a row under its source or its layer, with an eye to turn it on or off and a cross to remove it; a right-click on a source or a layer adds or replaces its effect, Delete removes the selected one, and selecting it shows its settings in the inspector. The eye of an effect and the rows of its page can be linked to a key or a MIDI control, like the other settings. Effects are also put and set through the MCP tools `list_effect_types`, `add_effect` and `remove_effect`, by OSC and links at the path `effect/<id>/<setting>`, and kept in the project. See `docs/extensions/isf.md`.
- A hidden layer or group, or an effect turned off, shows a crossed-out eye in grey in the lists, easy to tell from an open eye, and still shows where to click to turn it on again.
- Dose every effect with its setting Mix, from 0 % (the image as it is) to 100 % (the effect alone), on its page of the inspector, by OSC, MCP and links at `effect/<id>/mix`, and in the project.
- A shader file can show groups of its settings folded at first, with the key `GROUPS` of its header (see `docs/extensions/isf.md`).
- An effect can read its image with `IMG_NORM_PIXEL_SEAMLESS`, which leaves no grey seam where its position jumps from one place of the image to another, as between two tiles, on a generator or a source with an effect (see `docs/extensions/isf.md`).
- Color Adjustment sets the levels of the image, black point, white point, gamma, output black and output white, and the gain of red, green and blue, in two groups folded at first. A project saved before looks the same. The levels follow those of Romain Dura, and the gains RGB EQ by VIDVOX: `CREDITS.md`, in the folder `shaders`, gives their licences.
- Add the effect Invert: the negative of the image, or only its light and dark while the colours stay, or only what is above a threshold, as a solarized photograph; each of red, green and blue can be left as it is.
- Add the effect Colorize: two colours, one for the dark and one for the light, and the shades between, from the luminance, the strongest channel or the mean of the channels.
- Add the effect Threshold: two colours, for what is darker and what is lighter than a threshold, with a soft edge if wanted; either side can be made transparent, to cut out the image.
- Add the effect Posterize: a few levels of each colour, in flat bands, with soft edges or a dithering pattern if wanted, or only the brightness in levels.
- Add the effect Luma Key: the dark parts of the image become transparent, or the light ones, fading between a low and a high threshold, to show what is behind; on a source, every shape that uses it.
- Add the effect Kaleidoscope: a slice of the image repeated around a centre, each copy beside its mirror image, from 2 to 32 copies; the slice taken, the whole and the zoom can be turned or changed. On a layer, it uses only the part of the image the layer shows. It starts from Kaleidoscope of VIDVOX (MIT License).
- Add the effect Mirror: one half of the image kept and its mirror image in place of the other, left and right, top and bottom, or both, each from either side, with four switches that a key or a pad can turn on and off; the mirrors can be moved and turned. It starts from Mirror of VIDVOX (MIT License).
- Add the effect Transform: the image moved, scaled and turned, and in a group folded at first, tiled in columns and rows, every other tile in a mirror, rows slid as bricks or slanted, without a seam between the tiles; another folded group stretches the image, sets the point it turns around and what shows beyond its edges. As it is added, it changes nothing. On a layer, it uses only the part of the image the layer shows. It starts from Zoom, Rotate and Quad Tile of VIDVOX (MIT License).
- Add the effect Pixelate: the image in blocks of one colour, 32 across its width at first, a number that a single slider changes; in a group folded at first, round blocks or diamonds, wide or tall blocks, and a gap between them, of a colour that can be transparent. On a layer, it uses only the part of the image the layer shows. It starts from Pixellate of VIDVOX (MIT License).
- Add the effect RGB Shift: the red, the green and the blue of the image moved apart, leaving coloured fringes along its edges, by 1 % of its height at first; the slider goes to 5 %, and a typed value, OSC or MCP to 50 %. The colours move along an angle or away from the centre, as through a lens; in a group folded at first, each moves by its own share of the distance, either way. On a layer, it uses only the part of the image the layer shows. It starts from Chromatic Aberration of VIDVOX (MIT License).
- Add the effect Edges: white lines on black where the brightness of the image changes, about 3 pixels thick on an image of 1080 lines, with a strength; in a group folded at first, the thickness, a threshold that hides the grain of a video, the colour of the lines or the colours of the image, and black, the image or nothing between them. On a layer, it uses only the part of the image the layer shows. It starts from Edges of VIDVOX (MIT License).
- The menu Add Effect shows the effects by family, Color and Keying for now, from the first of the `CATEGORIES` of their file; `list_effect_types` of MCP gives the category of each (`category`).
- Every effect of a source or a layer acts, one after the other, from the top of its rows: each reads the image the one above gave, and its Mix doses it against that image; on a layer, the opacity and the blend mode come after. An effect turned off or at 0 % costs nothing, and the memory does not grow with the number of effects. The MCP tool `add_effect` takes a rank (`index`), and `move_effect` moves an effect; its settings and the links to them follow it. Projects that had several effects, of which only the first acted, show them all. On a layer, an effect now reads transparent beyond the part of the image the layer shows, where it read the source before; no shipped effect relied on it.
- Arrange the effects from the lists: Add Effect puts the new effect after the one selected; in the menu of the row of an effect, Replace Effect keeps its place, and Move Up and Move Down (Page Up, Page Down) move it. An effect is dragged among the effects of its source or layer, or onto another source or layer, from one list to the other through their tabs; the links to its settings follow it. Ctrl while dragging (Option on macOS) copies it, without its links, as Copy Effect and Paste Effects do (Ctrl+C, Ctrl+V; on the row of a source or a layer, Copy Effects copies all its effects). The clipboard holds them as text, as in a project file. An effect is not dropped or pasted where it cannot be drawn.
- An effect file can say what the effect reads beyond the edges of its image, with the key `GL_TEXTURE_WRAP` of its image input, as in MadMapper: the edge stretched (`CLAMP_TO_EDGE`), the image repeated (`REPEAT`) or repeated in a mirror (`MIRRORED_REPEAT`), or transparent (`CLAMP_TO_BORDER`, the default). On a layer, the key `EXTENT`, MapMap's own, with the value `source`, gives the effect the source around the part the layer shows, at the same positions; the image of the effects of the layer then covers the whole source. A file without these keys works as before. See `docs/extensions/isf.md`.
- Ctrl while dragging a layer (Option on macOS) duplicates it at the place of the drop, with its effects, as Duplicate does; the layer stays where it was.
- Put an effect on a group of layers: it acts on each layer of the group, after the effects of the layer, with the same settings for all. A group takes the effects that change the colour of each pixel, those of the family Color and Luma Key; Add Effect on the row of a group offers only those, and the others are not dropped or pasted there. The effects of a group are under a row Effects, which folds, just under the group and before its layers, each with an eye and a cross; dragging the row of an effect from a layer onto the group moves it there, Ctrl copies it. The tooltip of a layer names the effects of its group that act on it. Their settings are reached by OSC and links at `/mapmap/group/<id>/effect/<id>/<setting>`; the MCP tools `add_effect`, `remove_effect` and `move_effect` take `kind` `group`, `list_groups` gives the effects of each group and `get_layer` those its group adds (`group_effect_ids`). The project keeps them under the key `effects` of the group.
- In the list of layers, the rows of effects are lower than those of layers, and a dotted line links the effects of a stack, which act from the top. Under a layer, an effect has a smaller icon; under the row Effects of a group, which shows it once, none. The names of groups and effects run on into the room that layers give to their blend mode, and each level is indented less.
- Control every setting of a source or a layer by OSC at an address that follows its path: `/mapmap/layer/<id>/<path>`, for example `/mapmap/layer/3/output/vertices/5`. The new MCP tool `list_settings` gives the settings of a source or a layer with their type, bounds and options, and `set_property` takes a path.
- Show the output in an ordinary window, to work without a projector or keep an eye on the output: View > Output > Output in a Window (Ctrl+Shift+F), which can be moved and resized; the image keeps its proportions. Output Fills a Screen (Ctrl+F) covers exactly the chosen screen with a window without a frame. On macOS, it is no longer the full screen of the system: no animation, no desktop of its own, and the window covers the menu bar and the Dock. Ctrl+F and Escape go back to the window or to hidden; Escape does not close the window. The output button of the toolbar has a menu with the same commands and the list of screens, which replaces View > Output screen (#209).
- MapMap retains the output screen from one launch to the next, by its model, its serial number and its name, even when the screens are plugged in another order. When the output screen is unplugged during a show, the output hides instead of landing on the screen of MapMap, the status bar says so, and the menu shows the screen as disconnected; plugged in again, the output comes back on it.
- Covering the screen of the main window, the only one with a single screen, asks first, with a box to not ask again. `--fullscreen` and OSC do not ask, so that an installation with a single screen starts on its own.
- The test signal shows in the current mode of the output; when the output is hidden, it opens it over the chosen screen, and hides it again.
- Choose the output screen at launch with `--output-screen <name>`, by its name or its number in the list that `--list-screens` writes, then quits.
- Control the output window by OSC: `/mapmap/output/mode` (`hidden`, `window` or `screen`), `/mapmap/output/screen` (a name, or a number from 1) and `/mapmap/output/window` (`x y width height`).
- Translate MapMap into Arabic, laid out from right to left with numbers written with the digits 0 to 9, into Hindi and into Russian: choose them in Preferences > Interface > Language, or with `--lang ar`, `hi` or `ru`. No speaker of these languages has read them yet.
- See the scene from the projector, with a camera placed next to it: Tools > Auto-Mapping covers the screen of the projector with the output, projects a countdown, then black and white stripes that the camera films, about 15 seconds in all. The scene seen from the projector then shows under the shapes of the output editor, with in red what the camera did not see, to place the shapes on it by hand. Tools > Show Auto-Mapping Image hides it, Tools > Clear Auto-Mapping Image forgets it; it is never saved, and goes with the project. No image of the camera is written to the disk, unless asked with `--auto-mapping-save-images <folder>`. `--auto-mapping-simulation` films a computed scene instead, to try it without a camera or a projector. Placing shapes on the flat faces found comes in a later version.
- Put layers in groups, which fold in the list of layers and show, hide, lock, put in solo or fade their layers together. Edit > Group (Ctrl+G, Cmd+G on macOS) puts the selected layers in a new group named after them, Ungroup (Ctrl+Shift+G) takes them out, and New Group adds an empty one. Drag a layer onto a group to put it in, or between two rows to place it there; drag a group to move it with its layers. The eye, solo, lock and opacity of a group add to those of its layers, and can be linked to a key or a MIDI control. Deleting a group asks first, then deletes its layers. Each of these is one step to undo. The project keeps the groups and their fold; a project without groups is written as before. OSC reaches groups at `/mapmap/group/...` and puts a layer in one with `/mapmap/layer/group`; the MCP tools `list_groups`, `create_group` and `delete_group` manage them.
- Play a show without moving its shapes by mistake: View > Performance Mode (Ctrl+Shift+L, Cmd+Shift+L on macOS), the red button of the toolbar, or a key, a pad or a button learned on it, switch between edit mode and performance mode, without asking. In performance mode, a red banner, the status bar and the title of the window say so; the vertices are drawn small and red, as on a locked layer, and the shapes cannot be moved, turned or reshaped with the mouse, the keyboard or MIDI controls; adding and deleting layers and sources, dropping media, Create Shapes of the automatic mapping, the output resolution, Undo and Redo are greyed, and their tooltip says why. Showing, hiding, solo, opacity, playback, cues, effects and saving still work, and OSC and MCP can still change everything. The project keeps its mode (the key `performance`, see `docs/project-format.md`); `--performance` starts in performance mode whatever the project says. OSC sets it at `/mapmap/project/performance`, MCP with the kind `project`.
- Mute all the sound of a project, or turn it down, without touching the volume of each video: the loudspeaker button and the slider of the toolbar, before Play, or View > Mute All Sound; no shortcut is set, so that each person learns the key of their choice on the button. The sound fades out and back in a sixth of a second, so as not to click in the loudspeakers. Muted, the button turns grey, the slider pale and "Sound muted" shows in the status bar: a click on it gives the sound back, at the level the button's tooltip says. The slider follows the scale of a mixing desk, its middle about 16 decibels under the top; its tooltip gives the percent and the decibels. A double click puts it back at the top. It never takes the arrow keys nor the wheel. Moving it while muted sets the level the sound comes back at. A key, a MIDI pad or a fader learned on the button or the slider drives them; OSC sets them at `/mapmap/project/muted` and `/mapmap/project/volume`, MCP with the kind `project`. The project keeps its general volume (the key `volume`, see `docs/project-format.md`), never the mute: it always opens with its sound. Performance mode leaves them free.
- Darken or black out the whole output during a show, without touching the editor: the control zone of the toolbar, before Play, has two rows, the image above, the sound below. The eye blacks out the output, or View > Black Out the Output; the slider beside it sets the general opacity. The output fades in a sixth of a second, as the sound. Blacked out, the output shows nothing, not even the shapes under the mouse; the eye is crossed out and grey, and "Output blacked out" shows in the status bar: a click on it shows the output again. The test signal is never darkened. The link on the right, with its brace, makes the image lead the sound, for a fade to black of both: the opacity moves the volume in proportion, both reach 0 together and each comes back to its own level. The volume still moves alone, and Shift with a drag of the opacity moves the image alone. Linked, the eye silences the sound too; a mute of its own stays when the image comes back. Everything in the zone is white, and grey when cut off. A key, a MIDI pad or a fader learned on the zone drives it; OSC sets `/mapmap/project/output_opacity`, `output_hidden` and `levels_linked`. The project keeps the general opacity and the link, never the blackout.
- Mix a layer with the layers under it in a blend mode: Normal, Multiply, Screen, Add, Overlay, Soft Light, Color, Luminosity or Difference, in the inspector, under the opacity on the Surface tab, or in the narrow list of its row in the list of layers. Each mode shows in the output as soon as the mouse or the arrows reach it in a menu; closing the menu without a choice, or Escape on the chips, puts back the mode it had. A tooltip says what each mode does, and what it gives over black. The opacity of the layer doses its mode. A key or a MIDI pad learned on the mode goes to the next one; a knob goes through them, Normal at the bottom, and keeps its mode while it trembles at a limit. OSC and MCP set it at `blend`, by its name (`overlay`) or its number from 0 (`,i 4`). Duplicating a layer keeps its mode, and the project keeps it under `blend`; a layer in Normal is written as before. The output editor shows the mode as the output does; the input editor shows the source as it is. Performance mode leaves it free, to change during the show (#282).
- Every option of a menu of the inspector can carry a sentence, shown as its tooltip.
- Show a video on a free shape, an outline of as many vertices as needed with straight or curved sides, which cuts the image without distorting it: everything the outline surrounds is filled, even where its sides cross. Its layer is named "Free Shape". The outline in the source is the same drawing: moving, adding or removing a vertex in the output does not make the image slide, and in the source the outline moves, turns and scales only as a whole. Draw it with Add Free Shape (Ctrl+B), after Add Ellipse in the toolbar: click its points in the output editor, or in the output window, full screen, Shift for sides across, up and down or at 45°, with their angle shown; from the third point the shape is filled with its source, in the editor and on the wall. Backspace or Undo removes the last point; Return, Escape, a double click or a click on the first point keeps it, and Undo takes it away whole. A double click on a side adds a point, a right click on a point removes it, as does Backspace for the selected point. Dragging while placing a point makes it smooth, and its sides curve, as in drawing software; the handles of the selected point and its neighbours show in the output editor: dragging one changes the curve, Alt or Ctrl moves it alone to make a cusp, Shift holds it at 45°, and a double click on a point makes a corner smooth or a smooth point a corner. By MCP, `create_layer` with the shape `path`, its vertices and, if wanted, their handles makes one, and `set_vertices` gives it any number of vertices. Projects write it with the type `mapmap:path` (see `docs/project-format.md`).

Improvements:

- The editors and the output are each drawn straight to the screen, in a window of their own: the whole main window is no longer put together again at every frame of a video, which slowed MapMap down on a Raspberry Pi (#734). The option `--widget-canvases` draws them as before, to compare.
- The solo button of the list of layers shows an "S", as on a mixing desk.
- Two quick clicks on the eye, the solo or the lock of a layer switch it twice: the second click was lost, taken for a double click.
- The settings panel shows values in pixels without their unit, and numbers without thousands separators: 1024, not 1,024 px.
- A bottom section under the editor, hidden at first, holds tabs; Window > Editor, Bottom Section, and Editor and Bottom Section (Ctrl+Alt+1, 2 and 3; Cmd+Option on macOS), two buttons beside its tabs and the OSC address `/mapmap/view/panels` show one, the other or both, and MapMap remembers the choice.
- The frames per second in the status bar keep the same width as they change: the other boxes of the status bar no longer move each second.
- Turning the mouse wheel over a menu of the settings panel scrolls the panel instead of changing the value.
- A new shape opens the settings panel on the Media tab, the settings of its source.
- A menu of the settings panel takes the width of its row: a long option no longer makes the panel scroll sideways.
- The side panel opens 400 pixels wide instead of about 290, and is at least 360 pixels wide: the settings panel shows its rows whole. A width chosen earlier is kept when it is larger.
- Draw the shapes with shaders instead of the legacy OpenGL calls. A mesh is drawn in a single call: a heavily distorted mesh in fullscreen takes about half the time to draw.
- Check the values sent by OSC or MCP against the bounds and the type of the setting: an opacity above 1 stops at 1, and an unknown property name, an invalid color, or a text other than true, false, 1 or 0 for a boolean is refused with a warning. A boolean takes any finite number other than 0 as true; a number that is not finite is refused.
- Keep the unknown keys of a project file when the project is saved again, at the top of the file as inside a source or a layer.
- In the settings panel of a layer, "Mesh Subdivisions" is now Columns and Rows.
- At 100% zoom, the input editor shows the whole image of the selected source and the output editor the whole output frame. "Actual pixels (1:1)" shows one image pixel per screen pixel. New shapes are placed inside the output frame.
- A new layer starts in the middle of the output frame, at half its size, whatever its source: all its controls are in view.
- The editors leave more room around the image and the output frame at 100% zoom, for the handle of a shape that covers them.
- Selecting a vertex in one editor marks the vertex that goes with it in the other editor with a dot.
- The ellipse of a color layer has a center point, like the ellipse of an image or a video.
- Only show the scroll bars of the editors when the image, the output frame or a shape does not fit in the view.
- Projects converted with the option `--output-size` of `scripts/convert-xml-project.py` take that size as their output resolution.
- Only show the mapping in the fullscreen output when the mouse has not moved over it for three seconds: the mouse cursor, the crosshair, and the outlines and vertices of the shapes are hidden. They come back when the mouse moves.
- Translate every text of the interface into German, Spanish, French, Portuguese and Chinese, and fix older translations: Spanish message boxes that showed another text, Simplified characters and mainland words in Traditional Chinese, the sentence about the website in the About box, which ended in English.
- Rewrite the page of the OSC commands, in Help > About MapMap > OSC Commands: a table per kind of element, an example for each command, the two ways to give the id of an element side by side, and what to check when a message does nothing.

Changes:

- The lock of a layer now also keeps its shapes from the keys and MIDI controls linked to its vertices, and from the arrow keys, which moved the selected vertex of a locked layer. OSC and MCP still move them.
- Clicking again on the selected layer no longer switches to scaling or rotating, and the M key does nothing. Use the handle of the layer instead: R, S and T choose what it does.
- The two meshes of a layer always keep the same grid.
- Dragging the center point of an ellipse in perspective moves it inside the outline, which stays in place: the image tilts and the four other points slide along the outline. It no longer moves the whole ellipse; drag the inside of the ellipse for that. Without perspective, the center point still moves the ellipse.
- The center point of an ellipse is no longer saved in the project: it follows from its four other points. Projects that have one still open.
- The names of settings are written in lowercase with underscores, in OSC addresses, in MCP and in project files: `n_columns`, `n_rows`, `source_id`. Projects saved with the former names (`nColumns`, `nRows`, `sourceId`) still open; they are saved with the new names, which MapMap 1.0.0-beta.1 does not read.
- The settings panel shows the four corners of a mesh only. Its other points are moved on the canvas, or by OSC and MCP at their path.
- A mesh has at most 32 columns and 32 rows, by OSC, MCP or the settings panel. A larger mesh of an existing project is reduced to 32 columns or rows when the project is opened: evenly spaced columns and rows are kept, its outline included.
- `get_source` and `get_layer` of the MCP server no longer return `objectName`, which was always empty.
- A mesh of four corners shows its image in perspective, as a flat surface shows the image of a projector: what is straight in the source stays straight, and the far side of a surface seen at an angle is narrower. It is exact at every pixel, without splitting the quad. A mesh with more corners still spreads its image evenly between them, and so does a mesh of four corners while one of its corners crosses the others. A quad of an earlier project that is far from a rectangle shows its image differently.
- The MCP server no longer writes its token to the log, which people copy into bug reports: it writes its address, port and token to `mcp.json`, in the data folder of MapMap, readable by the user only, and the log gives the path of that file. The environment variable `MAPMAP_MCP_TOKEN` sets the token, so that a client set up once still connects after MapMap restarts; set empty, no token is required, except on Windows, where a variable cannot be empty; without it, the token is drawn at random at each start, as before (#748).

Fix:

- Fix Undo acting on a project just opened, or cleared through MCP, with the actions of the former project: it could remove a layer of the new project or bring back one of the former. Opening a project now empties the history.
- Fix a crash when drawing a layer whose two meshes have different grids.
- Fix the text of drop-down lists, such as the zoom of the editors, which was invisible with dark system themes.
- Fix a crash on macOS when importing a media file or adding a color.
- Fix a video racing through its frames at a speed of zero or below: it now stops. A negative speed is kept in the project, for when videos can play backwards again.
- Fix a vertex staying selected in one editor after selecting a vertex in the other.
- Fix the desktop showing through the editors under Wayland, where a translucent image is drawn, when a dialog opens.
- Fix MapMap asking to save on quit when the project had not changed (#605).
- Fix `/mapmap/layer/depth` and the MCP tool `set_property` on `depth`, which changed the number of a layer without moving it in the stack.
- Fix a layer dragged to another row of the list of layers, which could not be undone.
- Fix the MCP tool `quit` and `/mapmap/quit` leaving MapMap open on its question to save: with unsaved changes, they are now refused, unless `discard_changes` is true for MCP, or the argument is 1 for OSC (#661).
- Fix a crash when pressing a key in an editor after deleting the layer whose vertex was selected.
- Fix a source vanishing from the Library when dragged onto an editor, and the crash that followed on Undo.
- Fix the MCP tool `quit` and `/mapmap/quit` leaving MapMap open when they come in the first seconds, while MapMap starts: the window, not yet shown, was closed, then shown. The quit now waits until the window is shown (#750).
- Fix Keyboard Learn and MIDI Learn doing nothing on the settings of an effect put on a group of layers (#757).

## 1.0.0-beta.1 - 2026-11-23

First pre-release of MapMap 1.0. MapMap is developed again, with the support of Art Plus Code.

Not compatible with MapMap 0.6:

- Projects are now saved as JSON files. To open a project of MapMap 0.4 to 0.6, saved as XML, convert it first with the Python script `scripts/convert-xml-project.py`. Projects of MapMap 0.3 and earlier cannot be converted.
- The point (0, 0) is now the top left corner of the output screen. It was near its middle, so the shapes of older projects are not at the same place anymore. To move them, convert the project with the option `--output-size` of `scripts/convert-xml-project.py`, followed by the size of the screen: `--output-size 1920x1080`.
- OSC messages now say "source" and "layer", like the interface. Replace `/mapmap/paint/...` with `/mapmap/source/...`; `/mapmap/mapping/...` still works.
- OSC messages are only accepted from the same computer. To control MapMap from another one, enable "Accept OSC from the network" in the preferences.
- The OSC `/mapmap/quit` message is ignored unless it is allowed in the preferences.
- On macOS, the preferences of MapMap 0.6 are not kept.

New:

- Move to Qt 6. There is no need to install GStreamer anymore.
- Add Syphon sources on macOS, to show the output of another application.
- Add camera sources on macOS.
- Flip and rotate layers, or only the image inside a layer, with the menus, the keyboard or OSC.
- Show the frame of the output screen, with its size, in the output editor. All of it is visible when MapMap starts.
- Raise and lower layers with the menus or the keyboard.
- Set the frame rate in the preferences (#249).
- Control more with OSC: play and pause a single source, move a layer or one of its vertices. See the `OSC` file.
- Add an MCP (Model Context Protocol) server, off by default, so an AI assistant can build and edit a project.
- Add a welcome dialog, and a keyboard shortcuts window in the Help menu.
- Translate the interface to German, Portuguese and Spanish, and complete the French and Chinese translations.

Improvements:

- Convert the colors of videos on the graphics card. On a Raspberry Pi 4, 720p videos now play without dropping frames.
- Fix MapMap keeping a processor core busy when nothing plays (#555).
- Import videos without blocking the interface.

Fix:

- Fix projects with a camera that could not be reopened (#542).
- Fix the frame rate, which stayed below the requested value, and its display, which always showed 0.00.
- Fix new shapes, which could be outside of the output screen: they are now in the middle of it, and not larger.
- Fix the position of the mouse in the status bar, which is now in pixels of the output screen (#264).
- Fix zooming and moving the view, which could jump to another place.
- Fix the crosshair of the fullscreen output, which was below the point that a click reaches on a Mac with a notch.
- Fix the center of ellipses, which was not correct in perspective (#177).
- Fix the path of a missing media file being lost when locating it is cancelled.
- Fix zooming with Ctrl + scroll on macOS, and with small trackpad scrolls.
- A damaged project file does not crash MapMap: what cannot be read is skipped.

## 0.6.2 - 2018-07-24

- Remove an assert that might crash MapMap
- Fix parsing of MapMap version in the project file (critical bug fixed)
- Add qt5opengl in deps in INSTALL.md
- Also create a zip archive in scripts/build.sh

## 0.6.1 - 2018-04-09

- Add .url link file to GStreamer on macOS and packaged it in the DMG.
- Fix: crash because undoStack was uninitialized (closes #413).
- Windows environnement variable fix

## 0.6.0 - 2018-04-08

- Add macOS Application Icon
- Fix video rate bug (Closes #369)
- Change the default test card
- Add preference to show controls only on mouse over
- Add simplified and traditional chinese translations
- Add Spanish translation
- Rename "Mesh subdivisions" to "Subdivisions"
- Rename width/height to horizontal/vertical for mesh subdivision naming
- Rename GUI elements: paint, mapping, source, destination, dimension #376
- Fix: Cursor no longer displays in fullscreen without controls (closes #387)
- Allow to change source of the current layer in context menu. Request #377
- Implement scale/rotate icons and minor fix
- Replace CTRL-click for free-hand transforms with re-click
- Prevent adding camera action in OSX and WINDOWS where it is not created (closes #366).
- Fixed linker problem on Ubuntu 17.10 (closes #382)
- Transition to the Mardown syntax for the README file
- Prevent changing paint for mapping if not compatible.
- Allow the change of paint id on mapping using OSC (closes #302).
- Added paintId as property + preserved backwards compatibility for files.
- Allows possibility of changing paint of a mapping from the interface (related to #302).
- Remove infinite recursion in VideoImpl (closes #351).
- Add item ID as part of properties.
- Simplified property browser interface by removing useless top-item property.
- Added tooltips specifying the ID of each element.
- Bugfix: let mappings names adjust size (closes #365).
- Fix problem with OSC messages (unset names in mappings were left empty).
- Integrate transform function
- Improve some icons, zoom, solo mode, prefs, test signal
- Fix the play/pause button when adding media or color paints
- Enabled paint context menu
- Implemented basic rotation/scaling of polygons.
- Fix error in the Mesh::toPolygon() (wrong number of vertices).
- Fit all shapes to view canvas instead current shape
- Add a .travis.yml file for automated builds on travis-ci.org
- Reduce the size of the zoom tool bars
- Add drag and drop feature for media file and project
- Reorganize source code files
- Mouse wheel: press control to zoom.
- Always show scroll bars in mapping canvas
- Boundary checks - fix #319 crash when receiving osc messages
- Fix crash when DEL is pressed while no mappings to delete - fixes #315
- Proper management of mappings related to a paint in undo/redo (relates to #315).
- Only show camera input button on GNU/Linux, since it doesn't work on the other platforms

## 0.5.0 - 2017-01-01

- Fix bug: it was impossible to get out of test signal mode by pressing ESC.
- Reorganize _updateToPreferredScreen().
- Rewrite constraining of screen no in setPreferredScreen(int).
- Bug fix: force fullscreen on output window if test signal is activated (closes #304).
- Added a _setFullScreen() method + renamed _is_fullscreen to _isFullScreen (camelCase).
- Put some order in the view menu.
- Remove toolbars sub-menu.
- Fix all french language files for 0.5 (closes #219).
- Thread-safe access OSC server to prevent crashes (not fully tested) (closes #307).
- Prevent property browsers from disappearing by making splitters' children non-collapsible.
- Fix #305 merge menus
- Fix #274: Document OSC within the software
- Comment-out unused elements in preferences.
- Remove playback menu and reorganize items in View menu.
- Fix #310: Document how to generate doc with markdown + delete CHANGELOG.md that was a duplicate
- Minor reorganization of sub-menu declarations.
- Rename outputsMenu for outputScreenMenu (more appropriate).
- Fix bug: outputs menu was empty when only one screen.
- Integrate outputs menu into view menu.
- Fix #303: Update list of contributors by hand
- Fix icons for test signal.
- Change vertices background to make them visible on white layers
- Stylesheet improvements
- Changed play/pause key sequence from spacebar to CTRL-SHIFT-P (closes #292)
- update translation files (closes #278).
- Fix potential bug: translators were declared out of scope.
- Fix bug: duplicating a mesh resulted in crash (closes #298).
- Implement support for animated GIFs (closes #291, closes #189).
- Update install instructions on ArchLinux (closes #269) and Ubuntu
- Add support for webm file type.
- Increase pull-away parameter cause it was still possible to bring vertex outside of opposite corners in quads.
- Update INSTALL information to allow detection of cameras on Ubuntu
- Fix bug: it was possible to cross through an opposing vertex in a quad. - Used constants instead of magic numbers to control the vertex constraining procedure.
- Fix bug: moving quad vertices around glued vertices in impractical ways to the edges.
- Fix bug: duplicating a color mapping resulted in segfault.
- Bug fix: audio was not stopping when opening dialog (eg. save as, open, import media, etc.)
- Fixed bug: in some cases the video was blank because of bad audio connection.
- Fix problems with video files without audio codec not working properly (closes #280) - Cleanup and refactoring
- Test cards pattern improvements
- Change crosshair style for more visibility on light mapping
- Add toolbar title for  source and destination canvas
- Change "perspective" word to "layout" and their shortcut to avoid conflicts with some OS
- Cosmetic changes
- Trying to fix translation but still not working
- Fixed style problem: on Ubuntu, text was white-on-white in property browser
- Fixed typo in translations
- Added mention of 15.04 in INSTALL
- Comment checkbox and radio (for later still not working)
- Look n feel improvements
- Add librairies to about dialog
- About Dialog Improvements
- Add about projection mapping resource
- Make release notes accesible for users
- Make a script to generate contributors from the git logs
- Add Gui class forwarding file
- Change mapmap resource file name and add new documentation resource file
- Remove old useless code from ancient OSC-support system.
- Fix bug: Hiding a solo-ed mapping was stopping playback.
- Reintegrate audio support (works on Linux).
- Fix bug: New paints were automatically started (play()) when added, thus invalidating the feature that non-visible paints do not play.
- Add "Send feedback" to help menu
- Update "Undo stack" to "Undo history"
- Improve vertices movement shortcuts
- Always align mapping layers buttons on the right side
- Cosmetic changes in duplicate mapping function
- Bug Fix: Clicking the zoom toolbars button of the output panel while there is no mesh present will crash the software.
- Bug Fix: Crash when try to duplicate color mapping
- Fix some bugs about Windows release
- Improve preferences dialog
- Changes for Windows packaging
- Implement camera on user interface
- Bug fix: when loading project solo/visible/locked were not activated in the mapping list widgets.
- Bug fix: when moving layers around video would pause.
- Cleanup in code related to display of paint icons in list widgets.
- Adjustments in paint icons (make sure they are always square with the right dimensions).
- Fixed bug: main pause button was not working anymore.
- New feature: Paints that are currently not visible are shown in interface with a red bar on them.
- Small fix: Switch between vertex with Shift+Space keys
- Fix bug: OSC messages that change solo, visible, locked status of mappings were not changed in the GUI.
- Small fix: path is valid for regexp if at least one element was valid
- Allow OSC message addressing of paints and mappings by names through regular expressions.
- encode4mmp: more doc + fix shebang syntax
- Add support for OSC message: rewind individual paint.
- Fix problem with OSC port being overriden by default settings even after changing it in preferences.
- Integrate true FPS in the status bar.
- Fix bug: vertices were not sticking correctly on source.
- Cleanup in main.cpp options.
- Some cleanup related to OSC.
- Frame rate is now an option that can be specified on the commandline.
- Pause paints that are not visible anyway.
- Create meshes instead of quads for color mappings (closes #150).
- Write log to file
- Fixed bug introduced by paint control option (segfaulted with color paints).
- Increased the sticky radius a bit.
- Fixed bug introduced by paint control option (segfaulted with color paints).
- Refactor videoimpl
- Enable display of controls of mappings related to current paint (closes #142).
- Improved look of locked color.
- Added script to automatically convert videos to PhotoJPEG (a good format for MapMap).
- Disable right click on context menu actions
- more decklink prototypes
- Don't need screen actions on single screen mode
- Merge MapperGLCanvas.cpp
- Allow to finely choose on which display to output
- improving the menu and adding some useful link
- Make the duplication of mapping undoable and redoable.

## 0.4.0 - 2016-04-19

- Add zoom toolbar
- Add console window
- Fix #179: Paints and mappings renamings are now saved in file
- Fix #162: Zooming in the destination canvas changes the size of controls in output window.
- Fix #154: Problem with some video files: shape is size of single point
- Can rename paints and mappings via OSC
- Can rename paints and mappings with double click
- Fix #156: White rectangle around the fullscreen window
- Fix #152: The software frozen when we load a project and the video files are not found
- Abled to locate the video files if is not found when load a project
- Fix #149: Deleting a mapping actually deletes a paint when the paint tab is chosen
- Improve Test signal
- Enhancement #117: Ellipse conical projection
- Performance improvements
- OSC general bug fixes
- OSC support on OSX
- Done #174: Be able to rename a Paint
- Done #72: Be able to name paints and mappings - for OSC controls
- Center the test signal #97 (must use all the space available)
- Fix #159: Program just freezes when importing corrupted video file
- Done #145: The user doesn't need to see the undo stack
- Done #40: Ctrl-Q should quit the application
- Done #183: Display logging output in a console and be able to turn it on and off
- Done #203: The toolbar can be shown or hidden at will by the user
- Done #147: Be able to delete a mapping with the delete key #147 (tested on Ubuntu)
- Done #184: Make sure names support UTF-8 characters
- Done #201 UX Design document: implement main toolbar improvements
- Add solo/lock/mute/delete/duplicate mapping icons
- Hide cursor when canvas controls are not shown
- Can undo or redo Add/Remove paint
- Implement #240 Allow easy switch between destination+source, destination-only and source-only views
- Automatically move output screen to secondary screen
- Fix bug: ESC key would not work properly to exit full screen.
- Remove implicit shortcuts for menus (they were conflicting with other ALT+ based shortcuts).
- Fix: It should be possible to have an output window when using a single screen (closes #209
- Add LICENSE
- Can reorder mapping by drag & drop
- Fix: Flickering video images when loading from the commandline (closes #218).
- Introduction of namespace
- Add OSC support for play, pause, and rewind.
- Fix: On Ubuntu 15.10 : window geometry not preserved after quit (closes #227).
- Add option on the commandline to force language.
- Fix error in mapmap.pro related to translations.
- Fix blocking bug on OSX: program was freezing when move was loaded
- Implemented new feature: holding the shift key while moving a vertex temporarily inverts stick

## 0.3.1 - 2015-10-30

- Fix #138: splash screen does not show when installed
- Fix #139: Stylesheet is not applied when the app is installed on Linux
- Fix #135: Video playback is broken
- Fix #103: OSC not working on OS X

## 0.3.0 - 2015-07-17

- Add zoom and scroll/drag in editor windows
- Add transparency support for both paint and mapping
- Use native color dialog
- Undo/redo move and add actions
- Fix perspective-correct textures in quads

## 0.2.0 - 2014-12-28

- Add --file option.
- Add --osc-port option.
- Add --reset-settings option.
- Add crosshair cursor in fullscreen mode.
- Add logo title in about dialog.
- Can change OSC port via the new preference dialog.
- Control mapping visibility from OSC (ticket #43)
- File chooser now remembers last used directory.
- Port to Qt5.
- Recent files and videos menu items.
- Select a shape with a click.
- Select individual vertex and move it with the arrow keys.
- Speed rate for playback.
- Test signal image.
- Videos plays by default at startup.
- Fix: Add missing MM.h
- Fix: Check for a valid OSC port number.
- Fix: Fix fullscreen on GNOME
- Fix: Fix main splitter proportions
- Fix: Fix memory leak with the GStreamer pipeline manager.
- Fix: Hide cursor in output window.
- Fix: Press escape to toggle fullscreen.
- Fix: Save fullscreen setting.
- Fix: Save visibility of mappings.

## 0.1.1 - 2014-07-07

- Fix packaging on OS X 10.9.3.
- Fix: all media share same OpenGL texture
- Fix: Avoid segfault when right-click with no existing output shape.
- Fix: fix error in ordering of mesh vertices.
- Use GStreamer 1.x
- New icons. Nicer looking control points.
- Play/pause/rewind buttons
- Change URI of media with double-click.
- Play movies when we load a project.
- Append file extension if none is provided.

## 0.1.0 - 2014-04-30

- Initial release.
- Qt user interface.
- Video mapping with GStreamer.
- Quad, meshes, triangles, circles.
- Color paint.
- Fullscreen output window.
- MMP project XML file format version 0.1.

