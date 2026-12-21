# ISF shaders in MapMap

MapMap draws generators and effects from fragment shaders written in the [ISF format](https://isf.video) (Interactive Shader Format): a JSON header in the first comment of the file, which describes the inputs of the shader, then GLSL code. Checker, Grid, Color Wheel, Gradient, Noise and Reaction Diffusion are such generators, shipped with MapMap, and so are the effects listed below. A shipped shader that takes code from other free software names it in its `CREDIT`, and `CREDITS.md`, in the folder `shaders`, gives the licences.

## Where the shipped shaders are

MapMap reads the files `*.fs` of the folder `shaders` installed with it, once, at start-up:

| System | Folder |
|---|---|
| macOS | `MapMap.app/Contents/Resources/shaders` |
| GNU/Linux | `shaders` next to the program, or `share/mapmap/shaders` beside its `bin` folder |
| Windows | `shaders` next to `MapMap.exe` |

A file missing from the folder is read from the copy built into MapMap. Editing a file, a default value for instance, changes the generator at the next start. On macOS, editing a file inside the application breaks its signature: keep a copy of the original.

Each shader becomes a generator in File > Add Generator, named after its file: `color-wheel.fs` gives "Color Wheel", and the names of colour models are written in capitals: `rgb-shift.fs` gives "RGB Shift". Its identifier is `mapmap.shaders:` followed by the file name, as in `mapmap.shaders:checker.fs`. The prefix `mapmap.` is reserved for what is shipped with MapMap. A project writes the identifier as the type of the source, with `shader_hash`, a hash of the file; opening a project saved with another version of the file writes a warning in the log. A project that names a shader MapMap does not have keeps the source as it is, with a "missing" image, and saves it unchanged.

A file that MapMap cannot read is refused with a message in the log (Window > Console) and does not affect the other files.

## The part of ISF that MapMap reads

- Generators of one pass or of several `PASSES`, which may draw into images of their own and keep them from one frame to the next (see [Passes and kept images](#passes-and-kept-images)). A file with `IMPORTED` images is refused.
- Inputs of type `float`, `long`, `bool`, `color`, `point2D` and `event`, each with `NAME`, `TYPE`, `LABEL`, `DEFAULT`, `MIN` and `MAX`, and `VALUES` and `LABELS` for a `long`. One input of type `image` named `inputImage` makes the file an effect (see below). An input of another type (`audio`, `audioFFT`…), or another `image`, makes the file refused.
- Each input becomes a setting of the generator, of the same name, which the panel, OSC, MCP, the links and the project file reach like any other setting. A `long` with `LABELS` becomes a choice, shown as chips or as a menu, whose options are named after their labels, in lowercase with underscores: "Black and White" is `black_and_white`. An `event` is a button, as Go of a cue: the panel shows it as a button, OSC, MCP and the links press it, and it is not saved. Pressed, it is true for one frame, or for one generation of a simulation.
- The shader receives `TIME`, `TIMEDELTA`, `RENDERSIZE`, `FRAMEINDEX`, `DATE` and `isf_FragNormCoord`. A shader that reads the time is drawn at each frame while MapMap plays; the others are drawn only when a setting changes.
- `DESCRIPTION`, `CREDIT`, `CATEGORIES`, `ISFVSN` and `VSN` are read or knowingly ignored. The first of the `CATEGORIES` of an effect is its family in the menu Add Effect: the shipped effects are in Color, Keying, Geometry and Stylize, which come first, in that order; an effect of another family gets a menu of its own, and one without `CATEGORIES` comes after the families. Another key of the header or of an input is ignored, with a warning in the log.

The names `TIME`, `TIMEDELTA`, `RENDERSIZE`, `FRAMEINDEX`, `DATE`, `PASSINDEX` and `isf_FragNormCoord`, and the names of the settings that every generator has (`id`, `name`, `locked`, `opacity`, `resolution`, `resolution_preset`, `width`, `height`, `x`, `y`), cannot be the name of an input.

### The version of GLSL

MapMap compiles shaders in GLSL 1.20, which every platform it runs on accepts, the Raspberry Pi included: write `gl_FragColor`, `texture2D`, `attribute` and `varying`. A `#version` line is removed, with a warning. Shaders written for another version, as the materials of MadMapper (GLSL 1.50), are not read yet.

## Effects

A file with one input of type `image` named `inputImage` is an effect, not a generator: it is not offered in File > Add Generator. MapMap gives it the image of a source or of a layer. The same file serves both places, each with its own settings:

- **On a source**, the effect changes the image of the source, so all the shapes that use it, and the source view. It is drawn over the whole image, into an image of the same size, once per frame at most: when the image of the source may have changed, or when a setting of an effect or their order changed. Several effects are drawn one after the other, one pass each, taking turns between two images, so that the memory does not grow with their number. `isf_FragNormCoord` goes from (0, 0) at the bottom left of the image to (1, 1) at the top right, and `RENDERSIZE` is the size of the image in pixels.
- **On a layer**, the effect changes only the shape of that layer, in the output views, and is drawn with the shape, in the same shader, perspective included. `isf_FragNormCoord` goes from (0, 0) to (1, 1) across the part of the image the layer shows: the rectangle around its input shape. `RENDERSIZE` is the size of that part, in pixels of the source. With several effects, all but the last are first drawn into an image of that part, at its size rounded up to 16 pixels, once per frame at most, as on a source; the last one is drawn with the shape and reads that image. When one of them reads around the part (`EXTENT`, below), that image covers the whole source, at its size, the part at its place. The effects may change the transparency; the opacity and the blend mode of the layer apply after them.

The effect reads its image with the functions of ISF, which MapMap gives it:

| Function | Reads |
|---|---|
| `IMG_THIS_PIXEL(inputImage)`, `IMG_THIS_NORM_PIXEL(inputImage)` | the image at `isf_FragNormCoord` |
| `IMG_NORM_PIXEL(inputImage, coord)` | the image at `coord`, from (0, 0) to (1, 1) as `isf_FragNormCoord` |
| `IMG_PIXEL(inputImage, coord)` | the image at `coord`, in pixels of `RENDERSIZE` |
| `IMG_SIZE(inputImage)` | `RENDERSIZE` |

A reading outside the image the effect is given gives transparent, whatever the source: on a source, outside the source; on a layer, outside the part the layer shows, even where the source goes on. A file can ask for something else, with the keys `GL_TEXTURE_WRAP` and `EXTENT` of its image input (see below). The shipped effects that move the image say what they show beyond its edges themselves, without these keys.

Every effect has two settings that MapMap adds, before those of its file: `enabled`, which turns it on or off, and `mix`, which doses it from 0 % (the image as it is) to 100 % (the effect alone, the default). MapMap mixes the image and what the effect gives as colours multiplied by their alpha, so that an effect that makes the image transparent, as a key, leaves no dark fringe. At 0 % the effect is not drawn.

What is refused, with a message in the log:

- an effect that reads the time (`TIME`, `TIMEDELTA`, `FRAMEINDEX`, `DATE`), declares `GENERATORS` or has an `event` input: effects do not animate yet;
- an effect of several passes, or that draws into images of its own: MapMap reads effects of one pass only;
- an input whose name starts with `mm_`, which names what MapMap adds to the code, or that is named `effect`, `enabled` or `mix`;
- on a layer, an effect that reads `gl_FragCoord`, the position on the screen, which says nothing of the image there: the shape is drawn without it, and it can be put on a source.

### The shipped effects

| Effect | What it does | Code taken from |
|---|---|---|
| Color Adjustment | Brightness, contrast, saturation and hue; levels; a gain per colour | Levels: Romain Dura (ISC License). Channels: RGB EQ by VIDVOX (MIT License) |
| Invert | The negative of the image; or only its light and dark, keeping the colours; or only above a threshold, as a solarized photograph | Channels: RGB Invert by VIDVOX (MIT License) |
| Colorize | Two colours, one for the dark and one for the light, and the shades between; either may be transparent | False Color by zoidberg (MIT License) |
| Threshold | Two colours, for what is darker and what is lighter than a threshold, either of which may be transparent; a soft edge; the luminance, one channel or the strongest compared | Written for MapMap |
| Posterize | A few levels of each colour, in flat bands; soft edges between them; a dithering pattern that suggests the shades between; or only the brightness in levels | Posterize by VIDVOX, Luminance Posterize by zoidberg (MIT License) |
| Luma Key | The dark parts made transparent, or the light ones, fading between two thresholds; the luminance, one channel or the strongest compared. On a source, the shapes that use it are see-through there | Written for MapMap |
| Kaleidoscope | A slice of the image repeated around a centre, each copy beside its mirror image; the slice taken and the whole can be turned, and zoomed. Beyond the edges, the image is read again in a mirror. On a layer, only the part the layer shows is used | Kaleidoscope by VIDVOX (MIT License) |
| Mirror | One half of the image kept and its mirror image in place of the other: left and right, top and bottom, or both, each from either side; the mirrors moved or turned. Beyond the edges, the image is read again in a mirror | Mirror by VIDVOX (MIT License) |
| Transform | The image moved, scaled, turned and stretched around a pivot, and tiled in columns and rows, every other tile in a mirror if wanted, rows slid as bricks or slanted. Beyond the edges, nothing, the edge pixels, the image repeated or the image in a mirror. On a layer, only the part the layer shows is used. It reads with `IMG_NORM_PIXEL_SEAMLESS` | Zoom, Rotate and Quad Tile by VIDVOX (MIT License) |
| Pixelate | The image in blocks of one colour, counted across its width, each showing the colour at its centre: square, round or diamonds, wide or tall, with a gap of a colour, transparent if wanted, between them. The rows that do not fit are cut equally at the top and the bottom. On a layer, only the part the layer shows is used. It reads with `IMG_NORM_PIXEL_SEAMLESS` | Pixellate by VIDVOX (MIT License) |
| RGB Shift | The red, the green and the blue of the image moved apart, along an angle or away from the centre, each by its own share of the distance, which is a share of the height of the image. Beyond the edges, a colour moved in from outside is missing. On a layer, only the part the layer shows is used | Chromatic Aberration by VIDVOX (MIT License) |
| Edges | Lines where the brightness of the image changes, found with the Sobel filter from eight reads, nine when the line or the background shows the image: a strength, a thickness as a share of the height of the image, a threshold against the grain of a video, lines of a colour or of the colours of the image, on black, on the image or on nothing. The edges of the image draw no line. On a layer, only the part the layer shows is used | Edges by VIDVOX (MIT License) |

The files of VIDVOX and of zoidberg come from the collection ISF-Files of VIDVOX (github.com/Vidvox/ISF-Files). `CREDITS.md`, in the folder `shaders`, gives the licences.

The effects of a source or a layer apply one after the other, in the order of their rows, from the top: each reads the image the one above gave, and its `mix` doses it against that image. An effect turned off, at 0 %, or that cannot be drawn at its place is passed over, without cost. An effect shows as a row under its source in the list of sources, and under its layer in the list of layers, with an eye that turns it on or off and a cross that removes it. A right-click on a source or a layer adds an effect, after the one selected last, or at the end; the menu of the row of an effect replaces it in place, moves it up or down (Page Up, Page Down), copies it and removes it (Delete). An effect is dragged among the effects of its source or layer, or onto another source or layer, from one list to the other through their tabs; Ctrl while dragging (Option on macOS) copies it. Copy Effects and Paste Effects (Ctrl+C, Ctrl+V) put effects in the clipboard as text: an object whose array `effects` is written as in a project file, without the ids; pasted effects get new ids and no links. An effect is not dropped or pasted where it cannot be drawn. Selecting that row shows its settings in the inspector. Effects are also put, moved and set through MCP (`list_effect_types`, `add_effect` with a rank `index`, `move_effect`, `remove_effect`, and `set_property` at the path `effect/<id>/<setting>`), by OSC at that path, by links, and in project files (see `docs/project-format.md`). The path names the effect, not its rank: a link follows its effect when the order changes, and when the effect is moved to another source or layer, whose path it then names. A copy has no links.

## Passes and kept images

A generator may draw in several passes, one after the other, as ISF says: each entry of `PASSES` is a pass. A pass with a `TARGET` draws into an image of that name instead of the image of the generator; the passes after it read it as they read an image input, with `IMG_NORM_PIXEL(name, coord)`, `IMG_PIXEL`, `IMG_THIS_PIXEL`, `IMG_THIS_NORM_PIXEL` and `IMG_SIZE`. The shader knows which pass it draws by `PASSINDEX`, from 0. The last pass gives the image of the generator; when it has a `TARGET` too, its image is shown.

The first pass that draws into an image gives its keys; another pass that draws into it again keeps them, and its own keys are ignored, with a warning:

| Key | Meaning |
|---|---|
| `TARGET` | The name of the image: a name of GLSL, which is not that of an input, of a generator, of `inputImage` or of what ISF reserves. |
| `PERSISTENT` | `true` keeps the image from one frame to the next: the shader reads what it drew last. False by default: the pass draws the image anew at each frame, and cannot read it while it draws it. `PERSISTENT_BUFFERS` of ISF version 1, a list of names or an object, says the same. |
| `FLOAT` | `true` keeps the image in floating-point numbers of 16 bits, which may go below 0 and above 1 and keep small differences: a simulation needs them. False by default: 8 bits from 0 to 1, as a colour. A graphics card that cannot draw into such images refuses the file, with a message in the log; MapMap tries it once, at start-up, and says it in the log. |
| `WIDTH`, `HEIGHT` | The size of the image, in pixels: a number, or a calculation of `$WIDTH` and `$HEIGHT`, the size of the image of the generator, and of the inputs of type `float`, `long` and `bool`, with `+`, `-`, `*`, `/`, parentheses, `floor`, `ceil`, `round`, `abs`, `min` and `max`, as `"floor($WIDTH / 2.0)"`. The size of the image of the generator by default. A size is kept between 1 and the largest image the graphics card draws. |
| `GL_TEXTURE_WRAP` | From MadMapper, as for an image input (see [What an effect reads beyond its edges](#what-an-effect-reads-beyond-its-edges-from-madmapper)): what a reading beyond the edges of the image gives. `REPEAT` closes the image on itself, as a simulation on a torus. The colour of the edge by default. |

A pass is drawn over the whole of its image: `RENDERSIZE` is the size of the image it draws into. A pass cannot read the image it draws into, unless it is kept: there, it reads transparent black. A kept image starts transparent; it is made again, empty, when its size changes.

## Simulations, MapMap's own

A generator that keeps an image is a simulation: each step computes the image again from the one before. MapMap advances it by generations of a fixed duration, so that it runs at the same pace whatever the frame rate. A generation is the passes up to the last one that draws into a kept image, drawn as many times as generations are due; the passes after it show the result, once per frame. In the passes of a generation, `TIME` is the time of the simulation, `TIMEDELTA` the duration of a generation, and `FRAMEINDEX` its number: 0 for the first, where the shader lays out its start, as ISF does. An `event` input is true during one generation.

The key `SIMULATION` of the header, which other ISF software ignores, gives its pace:

```json
"SIMULATION": { "RATE": 360 }
```

| Key | Meaning |
|---|---|
| `RATE` | Generations per second at a speed of 100 %. Without it, one generation per frame, at the frame rate of the preferences: an ISF file of another software runs as it would there. |
| `WARM_UP` | Generations computed before the first image is shown. Read, used in a later version. |
| `BLEND` | Whether the image may be shown halfway between two generations, when they are fewer than the frames. True by default; false suits a simulation of distinct states, as cells that are on or off. Read, used in a later version. |
| `BUTTON_GROUPS` | The group of the inputs, by its `LABEL`, where each of the buttons `reset` and `step` goes: `{ "reset": "Pattern", "step": "Advanced" }`. A button goes before the first button of its group, or at its end if the group has none. A button not named goes at the top, after Speed. A group that no input names is ignored, with a warning. |

MapMap adds three settings to a simulation, before those of its file (the buttons where `BUTTON_GROUPS` puts them, if it does), unless the file has inputs of the same names: Speed (`speed`), from 0 to 200 %, saved with the project, and two buttons, Reset (`reset`), which starts again from generation 0, and Step (`step`), which advances by one generation, at 0 % as well. Changing the input named `seed`, rewinding the project, or a change of size of a kept image also start again. A frame computes at most the generations of two frames: after a slow frame, the simulation drops the time it cannot catch up rather than freeze MapMap. A simulation that no shape shows is not drawn, and resumes where it was. Its icon, in the lists, shows it after two seconds of simulation, its first image standing in until then; it waits again after a new start.

Reaction Diffusion is the simulation shipped with MapMap. Three small ones, in `tests/fixtures/shaders` of the sources, show the keys: a counter of generations, waves on water, and an excitable medium of distinct states.

## What MapMap adds to ISF

ISF does not say how a setting is shown, nor how to keep a value from one frame to the next without several passes, nor at what pace a simulation runs. MapMap adds a few keys. Where MadMapper already has one, MapMap takes its name and syntax, from the documentation of the MadMapper materials (`MaterialsDoc.md` in the repository `madmappersoftware/MadMapper-Materials`, Apache License 2.0), so that the files of both stay close. Other ISF software ignores these keys.

### A rectangular image, MapMap's own

A generator draws a square image by default, with one side, the setting Resolution: a shader written for other software draws as it expects. The key `IMAGE_SHAPE` of the header, with the value `"rectangle"`, gives the image a width and a height, linked or not: for a shader that draws patterns with edges, such as a checkerboard or a grid, and reads `RENDERSIZE` to keep its cells as it wants them. `"square"` is the default. In MadMapper, such shaders are "generators", and those that draw a space with no edges, such as a gradient, are "materials"; MapMap draws both into an image.

```json
"IMAGE_SHAPE": "rectangle"
```

An unknown value is ignored, with a warning in the log: the image stays square.

### Groups, from MadMapper

A `LABEL` of the form `"Group/Label"` puts the setting in a group of the panel, as in MadMapper. The groups are shown in the order they first appear.

```json
{ "NAME": "smoothness", "TYPE": "float", "LABEL": "Geometry/Smoothness" }
```

### Folded groups, MapMap's own

A group is shown unfolded. The key `GROUPS` of the header, which MadMapper does not have, lists groups by the `LABEL` they have in the inputs; `"COLLAPSED": true` shows a group folded at first, to keep the settings that are seldom changed out of the way. A group that no input names is ignored, with a warning.

```json
"GROUPS": [ { "LABEL": "Levels", "COLLAPSED": true } ]
```

### Settings that count only sometimes, MapMap's own

A setting that another one makes meaningless, such as a third colour while only two are used, is shown pale in the panel, with a tooltip saying when it counts. It can still be changed, to prepare a value before turning on what uses it, and OSC, MCP and the links set it as any other; MCP says `"active": false`. The key `ACTIVE_IF` of an input, or of an entry of `GROUPS` for all the settings of a group, says when the setting counts: while every input it names holds what it gives.

| Case | Example | Written |
|---|---|---|
| A switch | Color C with Three Colors | `"ACTIVE_IF": { "three_colors": true }` |
| A choice among several | Center for the radial, conic and diamond shapes | `"ACTIVE_IF": { "shape": ["radial", "conic", "diamond"] }` |
| A bound, included | Detail while Count is 8 or less | `"ACTIVE_IF": { "count": { "MAX": 8 } }` |
| A bound, excluded | Reverse while the speed is above 0 | `"ACTIVE_IF": { "speed": { "ABOVE": 0 } }` |
| Several conditions | all of them must hold | `"ACTIVE_IF": { "rings": { "ABOVE": 0 }, "flow": { "ABOVE": 0 } }` |
| A whole group | Channels while the colours are not kept | `"GROUPS": [ { "LABEL": "Channels", "ACTIVE_IF": { "keep_colors": false } } ]` |

A choice is named by the ids of its options, those of project files; one id may be written without brackets. `MIN` and `MAX` include their value, `ABOVE` and `BELOW` exclude it. A setting of a group with an `ACTIVE_IF` counts when both the condition of the group and its own hold. A condition reads values only: it does not depend on whether the setting it names counts, so it names all it needs, as Flow Inward names both Rings and Flow.

Other ISF software ignores the key, and the shader works the same: it already ignores the setting that does not count. An `ACTIVE_IF` that cannot be read is ignored, with a warning in the log, and the setting always counts: one that names an input the file does not have, an option a choice does not have, the input itself or a setting of the group it is on, a colour, a point or an event, a value of the wrong kind (bounds for a switch, `true` for a number), or bounds that the input can never meet.

### Presets, MapMap's own

A choice of a generator can be a list of presets: each option gives values to other inputs, and choosing it sets them. The presets of Reaction Diffusion are such presets of its Structure and Density. The key `PRESETS` of the choice lists, in the order of its options, one object per option, which names the inputs it sets with their values; one option has an empty object, for the values of one's own:

```json
{ "NAME": "preset", "TYPE": "long", "VALUES": [0, 1, 2], "LABELS": ["Spots", "Coral", "Custom"],
  "PRESETS": [ { "structure": 0.405, "density": 0.0 }, { "structure": 0.413, "density": 0.541 }, {} ] }
```

- The choice shows the option whose values the inputs hold, however they were changed: by the panel, OSC, MCP or a link. When they match no preset, it shows the option of one's own values. Choosing that option brings back the last values of one's own.
- The project keeps the values of the inputs, not the choice, which is read again from them.
- Every preset names the same inputs: numbers, whole numbers, switches, or points given as two numbers, within their bounds. Another choice with presets cannot set them, nor can a preset set its own choice.

Other ISF software ignores the key: the choice is then an input that does nothing, and the shader reads the inputs that the presets set. `PRESETS` that cannot be read are ignored, with a warning in the log, and the input is a choice as any other: one that is not a list of one object per option, that names an input the file does not have, a choice, a colour, a range or an event, a value of the wrong kind or outside the bounds, presets that do not all name the same inputs, or no option, or more than one, for the values of one's own. An effect does not read them.

### Reading without seams, MapMap's own

The graphics card keeps smaller, smoothed copies of some images, the generators and the images of the sources that have an effect, and reads the one that the size of the pixels drawn calls for, so that a shrunk image does not shimmer. It measures that size by how far the position read moves from one pixel to its neighbour. An effect whose position jumps from one place of the image to another between two neighbouring pixels, as between two tiles, misleads it: at the jump, it reads the smallest copy, and a grey, half transparent seam shows.

`IMG_NORM_PIXEL_SEAMLESS(image, normCoord, smoothCoord)` reads the image at `normCoord`, as `IMG_NORM_PIXEL`, but chooses the copy as if reading at `smoothCoord`: the same position without its jumps, which moves at the same pace. For tiles, it is the position before each tile is brought back between 0 and 1:

```glsl
vec2 grid = isf_FragNormCoord * vec2(3.0, 2.0);
gl_FragColor = IMG_NORM_PIXEL_SEAMLESS(inputImage, fract(grid), grid);
```

Read close to the edges of the image, where the image is shrunk, a smoothed copy also takes in what is beyond them: keep the position from the edges by as many pixels as the image is shrunk. While an effect reads this way, its image is read without anisotropic filtering, which keeps lines sharp in shapes seen in perspective, but would leave a seam: it reads several points spread along the jump. The images without smaller copies, such as videos, have no seam to fear. Other ISF software does not know this function: an effect that uses it is for MapMap only.

### What an effect reads beyond its edges, from MadMapper

The key `GL_TEXTURE_WRAP` of the image input says what an effect reads beyond the edges of its image. MadMapper gives it, with its first three values, to the textures that its materials import:

| Value | Beyond the edges |
|---|---|
| `CLAMP_TO_EDGE` | the nearest edge, stretched |
| `REPEAT` | the image repeated |
| `MIRRORED_REPEAT` | the image repeated in a mirror |
| `CLAMP_TO_BORDER` | transparent, as without the key; MapMap's own, the name OpenGL gives this case |

```json
{ "NAME": "inputImage", "TYPE": "image", "GL_TEXTURE_WRAP": "MIRRORED_REPEAT" }
```

The edges are those of the image the effect is given: the source on a source, the part the layer shows on a layer. MapMap reads the positions so with its read functions, not with a setting of the texture: the image of an effect can be a part of a texture, or the three planes of a video. The image repeated jumps from one edge to the other between two pixels: MapMap reads it as `IMG_NORM_PIXEL_SEAMLESS` does (below), without seam. An unknown value is ignored, with a warning in the log.

### The whole source around a layer, MapMap's own

On a layer, an effect is given the part the layer shows: what it reads beyond is transparent, or what `GL_TEXTURE_WRAP` says. An effect that needs what is around the part, as one that moves the image and should show the rest of the video at its edges, says so with the key `EXTENT` of its image input:

```json
{ "NAME": "inputImage", "TYPE": "image", "EXTENT": "source" }
```

- Its positions do not change: `isf_FragNormCoord` and `RENDERSIZE` still describe the part the layer shows. Only what it reads beyond the part changes: the source there, and beyond the edges of the source what `GL_TEXTURE_WRAP` says.
- Alone on its layer, it is drawn with the shape and reads the source: it costs no image, as before.
- With other effects on the layer, as soon as one of them, on and above 0 %, asks for it, the image of the effects of the layer covers the whole source, at its size, and not only the part. The effects that do not ask for it leave what is outside the part as it is, and keep finding at the edges of the part what their `GL_TEXTURE_WRAP` says.
- On a source, the key changes nothing: the effect is given the whole source already.

`"part"`, the default, gives the part only. An unknown value is ignored, with a warning in the log. Other ISF software ignores both keys, and a file without them works the same at every rank of a stack: it is the case of the files that come from elsewhere.

### How a setting is shown, MapMap's own

| Key | Meaning |
|---|---|
| `DESCRIPTION` | One sentence saying what the setting does, shown in its tooltip. |
| `UNIT` | `percent` (a value from 0 to 1, shown from 0 to 100), `degrees`, `hertz`, `seconds`, `pixels`, `rpm` (revolutions per minute), `per_minute` (shown "/min": how many times something that does not turn, such as a stripe going by, repeats in a minute) or `cells` (cells of the grid of a simulation, whatever the size of its image in pixels). |
| `STEP` | The increment of the slider and of the arrow keys. |
| `SLIDER_MIN`, `SLIDER_MAX` | The ends of the slider, when they differ from `MIN` and `MAX`. Without `MAX`, larger values can be typed. |
| `RANGE` | On a `point2D`, `true` shows a range, a low and a high value on one slider with two handles, instead of a point: the sizes of drops, for instance. The shader still receives a `vec2`, the low value first: MapMap puts the two back in order when they are swapped. Other ISF software shows a point. |

### Generators, from MadMapper

A shader that multiplies `TIME` by a speed jumps when the speed changes. The key `GENERATORS` of MadMapper solves it: a generator gives the shader a value, under the name given, that MapMap advances at each frame by its speed times the time elapsed. Changing the speed changes how fast the value moves, not the value reached. The value starts at 0, stops while MapMap is paused, and goes back to 0 when MapMap rewinds.

Each parameter is a number or a boolean, or the name of an input.

#### `time_base`: a value that grows

```json
"GENERATORS": [
  { "NAME": "position", "TYPE": "time_base", "PARAMS": { "speed": "speed", "reverse": "reverse" } }
]
```

| Parameter | Meaning |
|---|---|
| `speed` | How much the value grows per second. 1 by default. |
| `reverse` | The value goes down. False by default. |

The value grows without end. The shader receives it as a 32-bit float, whose precision falls as it grows: after hours or days, depending on the speed, a motion drawn from it becomes uneven. For anything that repeats, use an animator.

#### `animator`: a wave over each cycle

```json
"GENERATORS": [
  { "NAME": "rotation", "TYPE": "animator", "PARAMS": { "shape": "In", "bpm": "speed", "reverse": "reverse" } }
]
```

| Parameter | Meaning |
|---|---|
| `shape` | `In`: from 0 to 1 over the cycle, the position in the cycle itself. `Out`: from 1 to 0. `Linear`: from 0 to 1 over half the cycle, then back. `Smooth`: a sinusoid from 0 to 1 and back. `Cut`: 0 over half the cycle, then 1. `In` by default. |
| `speed` | Cycles per second, as MadMapper. 1 by default. |
| `period` | MapMap's own, as the Plaquette library: seconds per cycle, instead of `speed`. A period of 0 stays still. |
| `bpm` | MapMap's own, as the Plaquette library: cycles per minute, instead of `speed`. A speed in revolutions per minute is a number of cycles per minute. |
| `reverse` | The wave goes through its cycle backwards. False by default. |

MapMap keeps the position in the cycle as a 32-bit fraction of a cycle, as the oscillators of Plaquette do: it wraps around by itself and keeps the same precision however long MapMap runs. Color Wheel turns with an animator, and moves its rings with another.

#### What MapMap ignores

The other parameters of MadMapper (`speed_curve`, `strob`, `bpm_sync`…), the shape `Noise` and the other types of generators (`damper`, `adsr`, `pass_thru`…) are ignored, with a warning: such a generator gives 0. A generator given several speeds takes the first of `speed`, `period` and `bpm`.

## The shared palette of the shipped generators

Gradient and Reaction Diffusion take their colours from a palette that other shipped shaders will share. It is not a key of ISF: each shader that has it holds the same inputs (`palette`, `color_a`, `color_b`, `color_c`, `transition`, `hue`, `reverse_colors`, `saturation`, `contrast`, `brightness`) and the same block of GLSL, between the lines `// ---- BEGIN MapMap palette` and `// ---- END MapMap palette ----`, so that the file stays standard ISF and opens in other software. Only the palette chosen by default may differ. The block computes the colours of the palette once a frame, not for each pixel: the shader declares a pass whose `TARGET` is `palette_colors`, 24 pixels wide and 1 high, where it draws `paletteColumn()`, and reads them with `paletteRamp()` in its other passes. The test `paletteIsTheSameInEveryShader` checks it: a change to the block is made in every shader at once.

The block gives `paletteRamp(t, pixel, blending)`, the colour at `t`, from 0 to 1, with a `softness` from bands of plain colour (0) to colours blended all along (1). The colours chosen blend in a straight line in OKLab, or through the hues between them; the computed palettes take their colours from one hue, as Color Wheel does.

## Translating the shipped shaders

The texts of the shipped shaders (their names, labels, groups, descriptions and option labels) are translated in the context "Shaders". After changing a shipped shader, run `python3 scripts/extract-shader-strings.py`: it writes them to `src/core/ShaderStrings.cpp`, where `lupdate` finds them. A test fails until it is run.

## Not yet

Adding shaders of one's own, animated effects, effects of several passes, `IMPORTED` images, the warm-up and the slow-motion blend of simulations, presets, and the materials of MadMapper come with later work.
