/*{
  "ISFVSN": "2",
  "DESCRIPTION": "Colour wheels, spirals, concentric rings and polar checkerboards, straight or twisted, from one set of settings.",
  "CREDIT": "MapMap contributors, GNU GPL version 3 or later",
  "CATEGORIES": ["Generator"],
  "INPUTS": [
    {
      "NAME": "segments",
      "TYPE": "long",
      "LABEL": "Geometry/Segments",
      "MIN": 1,
      "MAX": 64,
      "DEFAULT": 12,
      "DESCRIPTION": "Number of parts around the circle; 1 keeps it whole. With a palette of two colours, an odd number gives the even number below, so that the colours alternate all around."
    },
    {
      "NAME": "rings",
      "TYPE": "float",
      "LABEL": "Geometry/Rings",
      "MIN": 0.0,
      "MAX": 32.0,
      "DEFAULT": 0.0,
      "STEP": 0.1,
      "DESCRIPTION": "Number of rings from the centre to the edge of the disk; 0 for none."
    },
    {
      "NAME": "twist",
      "TYPE": "float",
      "LABEL": "Geometry/Twist",
      "MIN": -8.0,
      "MAX": 8.0,
      "DEFAULT": 0.0,
      "STEP": 0.01,
      "DESCRIPTION": "Winds the segments into spirals: the turns they make from the centre to the edge of the disk. Negative values wind the other way."
    },
    {
      "NAME": "smoothness",
      "TYPE": "float",
      "LABEL": "Geometry/Smoothness",
      "MIN": 0.0,
      "MAX": 1.0,
      "DEFAULT": 0.0,
      "STEP": 0.01,
      "UNIT": "percent",
      "DESCRIPTION": "Interpolation between neighbouring colours: sharp at 0, continuous at 100%."
    },
    {
      "NAME": "palette",
      "TYPE": "long",
      "LABEL": "Color/Palette",
      "VALUES": [0, 1, 2, 3, 4, 5, 6],
      "LABELS": ["Spectrum", "Monochromatic", "Grayscale", "Black and White", "Complementary", "Analogous", "Triadic"],
      "DEFAULT": 0,
      "DESCRIPTION": "The colours of the pattern, in the order of their cycle."
    },
    {
      "NAME": "hue_shift",
      "TYPE": "float",
      "LABEL": "Color/Hue Shift",
      "MIN": -180.0,
      "MAX": 180.0,
      "DEFAULT": 0.0,
      "STEP": 1.0,
      "UNIT": "degrees",
      "DESCRIPTION": "Turns the hue of every colour; greys stay as they are."
    },
    {
      "NAME": "radial_saturation",
      "TYPE": "float",
      "LABEL": "Radial Color/Radial Saturation",
      "MIN": -1.0,
      "MAX": 1.0,
      "DEFAULT": 0.0,
      "STEP": 0.01,
      "UNIT": "percent",
      "DESCRIPTION": "Positive: grey centre; negative: grey circumference. The lightness is kept."
    },
    {
      "NAME": "radial_lightness",
      "TYPE": "float",
      "LABEL": "Radial Color/Radial Lightness",
      "MIN": -1.0,
      "MAX": 1.0,
      "DEFAULT": 0.0,
      "STEP": 0.01,
      "UNIT": "percent",
      "DESCRIPTION": "Positive: white centre; negative: black centre."
    },
    {
      "NAME": "radial_falloff",
      "TYPE": "float",
      "LABEL": "Radial Color/Radial Falloff",
      "MIN": 0.1,
      "MAX": 5.0,
      "DEFAULT": 1.0,
      "STEP": 0.01,
      "DESCRIPTION": "The curve of both radial gradients: broad below 1, linear at 1, concentrated above 1."
    },
    {
      "NAME": "radial_reverse",
      "TYPE": "bool",
      "LABEL": "Radial Color/Reverse Radial Gradient",
      "DEFAULT": false,
      "DESCRIPTION": "Swaps the centre and the circumference in both radial gradients."
    },
    {
      "NAME": "speed",
      "TYPE": "float",
      "LABEL": "Animation/Speed",
      "MIN": 0.0,
      "MAX": 120.0,
      "DEFAULT": 5.0,
      "STEP": 0.1,
      "UNIT": "rpm",
      "DESCRIPTION": "How fast the pattern turns; 0 keeps it still."
    },
    {
      "NAME": "reverse",
      "TYPE": "bool",
      "LABEL": "Animation/Reverse",
      "DEFAULT": false,
      "DESCRIPTION": "Turns the pattern the other way.",
      "ACTIVE_IF": { "speed": { "ABOVE": 0 } }
    },
    {
      "NAME": "flow",
      "TYPE": "float",
      "LABEL": "Animation/Flow",
      "MIN": 0.0,
      "MAX": 120.0,
      "DEFAULT": 5.0,
      "STEP": 0.1,
      "UNIT": "per_minute",
      "DESCRIPTION": "How fast the rings move away from the centre, in radii per minute, whatever their number: at 6, a ring goes from the centre to the edge in 10 seconds; 0 keeps them still.",
      "ACTIVE_IF": { "rings": { "ABOVE": 0 } }
    },
    {
      "NAME": "flow_inward",
      "TYPE": "bool",
      "LABEL": "Animation/Flow Inward",
      "DEFAULT": false,
      "DESCRIPTION": "Moves the rings towards the centre.",
      "ACTIVE_IF": { "rings": { "ABOVE": 0 }, "flow": { "ABOVE": 0 } }
    }
  ],
  "GENERATORS": [
    {
      "NAME": "rotation",
      "TYPE": "animator",
      "PARAMS": { "shape": "In", "bpm": "speed", "reverse": "reverse" }
    },
    {
      "NAME": "expansion",
      "TYPE": "animator",
      "PARAMS": { "shape": "In", "bpm": "flow", "reverse": "flow_inward" }
    }
  ],
  "GROUPS": [
    { "LABEL": "Radial Color", "COLLAPSED": true },
    { "LABEL": "Animation", "COLLAPSED": true }
  ]
}*/

// Written in GLSL 1.20, which MapMap compiles on every platform, the Raspberry Pi included.
// The output is not premultiplied: MapMap blends with the alpha.
//
// The animator "rotation" is the angle the pattern has turned, from 0 to 1 turn: one cycle
// per revolution, at the speed in revolutions per minute ("bpm", cycles per minute). MapMap
// advances it, so that changing the speed or the direction never makes the pattern jump.
//
// The animator "expansion" moves the rings outwards, from 0 to 1 cycle. A cycle moves them
// by FLOW_CYCLE_RINGS: a whole number of turns of every palette, so that the last image of a
// cycle is the first one and the rings never jump when the cycle starts again. Its speed is
// the flow, in radii per minute, which MapMap turns into cycles from the number of rings,
// so that the rings move at the same speed whatever their number.

const float TAU = 6.28318530718;

// Below this distance to the centre, the angle is undefined: it is taken as 0.
const float CENTER_EPSILON = 0.000001;

// The rings a cycle of the animator "expansion" moves: a multiple of the size of every
// palette (12, 6, 3 and 2 colours).
const float FLOW_CYCLE_RINGS = 12.0;

// Added to palette positions, so that a position that should be a whole index is not
// rounded down to the previous one.
const float INDEX_EPSILON = 0.0001;

// ---- Colour spaces ---------------------------------------------------------

vec3 rgbToHsl(vec3 c)
{
  float maxC = max(max(c.r, c.g), c.b);
  float minC = min(min(c.r, c.g), c.b);
  float lightness = (maxC + minC) * 0.5;
  float delta = maxC - minC;
  if (delta <= 0.0)
    return vec3(0.0, 0.0, lightness);
  float saturation = delta / (1.0 - abs(2.0 * lightness - 1.0));
  float hue;
  if (maxC == c.r)
    hue = mod((c.g - c.b) / delta, 6.0);
  else if (maxC == c.g)
    hue = (c.b - c.r) / delta + 2.0;
  else
    hue = (c.r - c.g) / delta + 4.0;
  return vec3(hue / 6.0, clamp(saturation, 0.0, 1.0), lightness);
}

vec3 hslToRgb(vec3 hsl)
{
  vec3 rgb = clamp(abs(mod(hsl.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
  return hsl.z + hsl.y * (rgb - 0.5) * (1.0 - abs(2.0 * hsl.z - 1.0));
}

// ---- Palettes --------------------------------------------------------------

// The palettes, in the order of the input "palette".
const int SPECTRUM = 0;
const int MONOCHROMATIC = 1;
const int GRAYSCALE = 2;
const int BLACK_AND_WHITE = 3;
const int COMPLEMENTARY = 4;
const int ANALOGOUS = 5;

// Number of hues of the spectrum, of shades of the monochromatic and grayscale palettes.
const float SPECTRUM_SIZE = 12.0;
const float SHADES_SIZE = 6.0;

// Saturation and lightness of the hues; darkest and lightest monochromatic shades.
const float FULL_SATURATION = 1.0;
const float HUE_LIGHTNESS = 0.5;
const float DARKEST_SHADE = 0.2;
const float LIGHTEST_SHADE = 0.8;

// Steps between the hues of the analogous and triadic palettes, in turns.
const float ANALOGOUS_STEP = 30.0 / 360.0;
const float TRIADIC_STEP = 120.0 / 360.0;

// The number of colours of the palette.
float paletteSize()
{
  if (palette == SPECTRUM)
    return SPECTRUM_SIZE;
  if (palette == MONOCHROMATIC || palette == GRAYSCALE)
    return SHADES_SIZE;
  if (palette == BLACK_AND_WHITE || palette == COMPLEMENTARY)
    return 2.0;
  return 3.0;
}

// The position of shade i among count shades, count even, from 0 for the darkest to 1 for
// the lightest: up by every other shade, then down by the shades in between, so that the
// cycle of the palette closes without a jump and no two shades are the same. For 6 shades:
// 0, 0.4, 0.8, 1, 0.6, 0.2.
float shade(float i, float count)
{
  float last = count - 1.0;
  if (i < count * 0.5)
    return 2.0 * i / last;
  return (2.0 * (last - i) + 1.0) / last;
}

// A colour of full saturation of the hue h, in turns.
vec4 hue(float h)
{
  return vec4(hslToRgb(vec3(h, FULL_SATURATION, HUE_LIGHTNESS)), 1.0);
}

// The colour i of the palette, from 0 to paletteSize() - 1.
vec4 presetColor(float i)
{
  if (palette == SPECTRUM)
    return hue(i / SPECTRUM_SIZE);
  if (palette == MONOCHROMATIC)
    return vec4(hslToRgb(vec3(0.0, FULL_SATURATION, mix(DARKEST_SHADE, LIGHTEST_SHADE, shade(i, SHADES_SIZE)))), 1.0);
  if (palette == GRAYSCALE)
    return vec4(vec3(shade(i, SHADES_SIZE)), 1.0);
  if (palette == BLACK_AND_WHITE)
    return i < 0.5 ? vec4(1.0) : vec4(0.0, 0.0, 0.0, 1.0);
  if (palette == COMPLEMENTARY)
    return hue(i * 0.5);
  if (palette == ANALOGOUS)
    return hue((i - 1.0) * ANALOGOUS_STEP);
  return hue(i * TRIADIC_STEP);
}

// The number of segments drawn. Two colours cannot alternate around an odd number of
// segments: two neighbours would have the same one. With a palette of two colours, an odd
// number gives the even number below; a single segment stays whole.
float segmentCount()
{
  float count = float(segments);
  if (paletteSize() == 2.0 && count > 1.0 && mod(count, 2.0) == 1.0)
    return count - 1.0;
  return count;
}

// The palette entries to advance at each segment, so that the palette closes around the
// circle: it goes round a whole number of times, at least one entry per segment, so that two
// neighbours never have the same colour (but two colours on an odd number of segments). A
// single segment goes round the palette once: the rings alone change colour.
float paletteScale()
{
  float size = paletteSize();
  float count = segmentCount();
  float cycles = max(1.0, ceil(count / size));
  return size * cycles / count;
}

// The colour at a whole palette index, cycling through the palette, negative indices included.
vec4 paletteColor(float index)
{
  float size = paletteSize();
  float wrapped = index - size * floor(index / size);
  return presetColor(clamp(floor(wrapped + 0.5), 0.0, size - 1.0));
}

// Weight of the next colour at the fractional position f within a band or cell: 0 until
// the last `width` of it, then rising to 1 at its end. A width of 0 keeps hard edges.
float transition(float f, float width)
{
  if (width <= 0.0)
    return 0.0;
  return clamp((f - 1.0 + width) / width, 0.0, 1.0);
}

// The palette sampled at a position in palette entries: interpolated with the smoothness.
vec4 samplePalette(float position)
{
  float index = floor(position);
  return mix(paletteColor(index), paletteColor(index + 1.0), transition(position - index, smoothness));
}

// ---- Main ------------------------------------------------------------------

void main()
{
  float scale = paletteScale();

  // 1. Centred coordinates, the disk inscribed in the image and kept round.
  vec2 p = (isf_FragNormCoord - 0.5) * 2.0;
  p *= RENDERSIZE / min(RENDERSIZE.x, RENDERSIZE.y);

  // 2-3. Polar coordinates, turned by the rotation. The angle is undefined at the centre.
  float r = length(p);
  float a = 0.0;
  if (r > CENTER_EPSILON)
    a = fract(atan(p.y, p.x) / TAU - rotation);

  // 4. Cell coordinates: u around the circle, wound by the twist, and v along the radius,
  // moved by the flow. The angle wraps around at the seam; a palette that closes around the
  // circle hides it.
  float count = segmentCount();
  float u = fract(a + twist * r) * count;
  float v = r * rings;
  if (rings > 0.0)
    v -= expansion * FLOW_CYCLE_RINGS;

  // Antialiasing widths, in cells, from the size of a pixel. The angle jumps from 1 to 0
  // at the seam: its derivative is computed from the position instead.
  float pixel = length(fwidth(p));
  float du = min(count * (pixel / (TAU * max(r, CENTER_EPSILON)) + abs(twist) * fwidth(r)), 1.0);
  float dv = min(rings * fwidth(r), 1.0);

  // 5. Cells: a colour per segment and per ring, interpolated along each axis.
  float i = floor(u);
  float j = floor(v);
  float tu = transition(u - i, max(smoothness, du));
  float tv = transition(v - j, max(smoothness, dv));
  vec4 mixed = mix(mix(samplePalette(i * scale + j + INDEX_EPSILON), samplePalette((i + 1.0) * scale + j + INDEX_EPSILON), tu),
                   mix(samplePalette(i * scale + j + 1.0 + INDEX_EPSILON), samplePalette((i + 1.0) * scale + j + 1.0 + INDEX_EPSILON), tu), tv);

  // 6. Hue rotation; greys have no hue and stay as they are.
  vec3 hsl = rgbToHsl(mixed.rgb);
  hsl.x = fract(hsl.x + hue_shift / 360.0);

  // 7. Radial saturation and lightness, by the distance to the centre.
  float radius = clamp(r, 0.0, 1.0);
  float w = radial_reverse ? radius : 1.0 - radius;
  float lightnessWeight = pow(w, radial_falloff);
  float saturationWeight = pow(radial_saturation < 0.0 ? 1.0 - w : w, radial_falloff);
  hsl.y *= 1.0 - abs(radial_saturation) * saturationWeight;
  hsl.z = mix(hsl.z, step(0.0, radial_lightness), abs(radial_lightness) * lightnessWeight);
  vec3 color = hslToRgb(hsl);

  // 8. The pattern covers the whole image, corners included; the radial gradients stop at
  // the edge of the disk.
  gl_FragColor = vec4(color, mixed.a);
}
