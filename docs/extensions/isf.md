# ISF shaders in MapMap

MapMap draws generators from fragment shaders written in the [ISF format](https://isf.video) (Interactive Shader Format): a JSON header in the first comment of the file, which describes the inputs of the shader, then GLSL code. Checker, Grid and Color Wheel are such files, shipped with MapMap.

## Where the shipped shaders are

MapMap reads the files `*.fs` of the folder `shaders` installed with it, once, at start-up:

| System | Folder |
|---|---|
| macOS | `MapMap.app/Contents/Resources/shaders` |
| GNU/Linux | `shaders` next to the program, or `share/mapmap/shaders` beside its `bin` folder |
| Windows | `shaders` next to `MapMap.exe` |

A file missing from the folder is read from the copy built into MapMap. Editing a file, a default value for instance, changes the generator at the next start. On macOS, editing a file inside the application breaks its signature: keep a copy of the original.

Each shader becomes a generator in File > Add Generator, named after its file: `color-wheel.fs` gives "Color Wheel". Its identifier is `mapmap.shaders:` followed by the file name, as in `mapmap.shaders:checker.fs`. The prefix `mapmap.` is reserved for what is shipped with MapMap. A project writes the identifier as the type of the source, with `shader_hash`, a hash of the file; opening a project saved with another version of the file writes a warning in the log. A project that names a shader MapMap does not have keeps the source as it is, with a "missing" image, and saves it unchanged.

A file that MapMap cannot read is refused with a message in the log (Window > Console) and does not affect the other files.

## The part of ISF that MapMap reads

- Generators of one pass. A file with several `PASSES`, a pass with a `TARGET`, `PERSISTENT_BUFFERS` or `IMPORTED` images is refused.
- Inputs of type `float`, `long`, `bool`, `color`, `point2D` and `event`, each with `NAME`, `TYPE`, `LABEL`, `DEFAULT`, `MIN` and `MAX`, and `VALUES` and `LABELS` for a `long`. An input of another type (`image`, `audio`, `audioFFT`…) makes the file refused.
- Each input becomes a setting of the generator, of the same name, which the panel, OSC, MCP, the links and the project file reach like any other setting. A `long` with `LABELS` becomes a menu whose options are named after their labels, in lowercase with underscores: "Black and White" is `black_and_white`. An `event` is true for one frame, and is not saved.
- The shader receives `TIME`, `TIMEDELTA`, `RENDERSIZE`, `FRAMEINDEX`, `DATE` and `isf_FragNormCoord`. A shader that reads the time is drawn at each frame while MapMap plays; the others are drawn only when a setting changes.
- `DESCRIPTION`, `CREDIT`, `CATEGORIES`, `ISFVSN` and `VSN` are read or knowingly ignored. Another key of the header or of an input is ignored, with a warning in the log.

The names `TIME`, `TIMEDELTA`, `RENDERSIZE`, `FRAMEINDEX`, `DATE`, `PASSINDEX` and `isf_FragNormCoord`, and the names of the settings that every generator has (`id`, `name`, `locked`, `opacity`, `resolution`, `resolution_preset`, `width`, `height`, `x`, `y`), cannot be the name of an input.

### The version of GLSL

MapMap compiles shaders in GLSL 1.20, which every platform it runs on accepts, the Raspberry Pi included: write `gl_FragColor`, `texture2D`, `attribute` and `varying`. A `#version` line is removed, with a warning. Shaders written for another version, as the materials of MadMapper (GLSL 1.50), are not read yet.

## What MapMap adds to ISF

ISF does not say how a setting is shown, nor how to keep a value from one frame to the next without several passes. MapMap adds a few keys. Where MadMapper already has one, MapMap takes its name and syntax, from the documentation of the MadMapper materials (`MaterialsDoc.md` in the repository `madmappersoftware/MadMapper-Materials`, Apache License 2.0), so that the files of both stay close. Other ISF software ignores these keys.

### Groups, from MadMapper

A `LABEL` of the form `"Group/Label"` puts the setting in a group of the panel, as in MadMapper. The groups are shown in the order they first appear.

```json
{ "NAME": "smoothness", "TYPE": "float", "LABEL": "Geometry/Smoothness" }
```

### How a setting is shown, MapMap's own

| Key | Meaning |
|---|---|
| `DESCRIPTION` | One sentence saying what the setting does, shown in its tooltip. |
| `UNIT` | `percent` (a value from 0 to 1, shown from 0 to 100), `degrees`, `hertz`, `seconds`, `pixels` or `rpm` (revolutions per minute). |
| `STEP` | The increment of the slider and of the arrow keys. |
| `SLIDER_MIN`, `SLIDER_MAX` | The ends of the slider, when they differ from `MIN` and `MAX`. Without `MAX`, larger values can be typed. |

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

MapMap keeps the position in the cycle as a 32-bit fraction of a cycle, as the oscillators of Plaquette do: it wraps around by itself and keeps the same precision however long MapMap runs. Color Wheel turns with an animator.

#### What MapMap ignores

The other parameters of MadMapper (`speed_curve`, `strob`, `bpm_sync`…), the shape `Noise` and the other types of generators (`damper`, `adsr`, `pass_thru`…) are ignored, with a warning: such a generator gives 0. A generator given several speeds takes the first of `speed`, `period` and `bpm`.

## Translating the shipped shaders

The texts of the shipped shaders (their names, labels, groups, descriptions and option labels) are translated in the context "Shaders". After changing a shipped shader, run `python3 scripts/extract-shader-strings.py`: it writes them to `src/core/ShaderStrings.cpp`, where `lupdate` finds them. A test fails until it is run.

## Not yet

Adding shaders of one's own, effects that change an image, several passes, presets, settings that show or hide others, and the materials of MadMapper come with later work.
