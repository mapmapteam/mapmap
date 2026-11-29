/*{
  "ISFVSN": "2",
  "DESCRIPTION": "Colour wheels, spirals, concentric rings and polar checkerboards, from one set of settings.",
  "CREDIT": "MapMap contributors, GNU GPL version 3 or later",
  "CATEGORIES": ["Generator"],
  "INPUTS": [
    {
      "NAME": "angular_divisions",
      "TYPE": "long",
      "LABEL": "Geometry/Angular Divisions",
      "MIN": 0,
      "MAX": 64,
      "DEFAULT": 12,
      "DESCRIPTION": "Number of subdivisions around the circumference."
    },
    {
      "NAME": "radial_divisions",
      "TYPE": "float",
      "LABEL": "Geometry/Radial Divisions",
      "MIN": -32.0,
      "MAX": 32.0,
      "DEFAULT": 0.0,
      "STEP": 0.1,
      "DESCRIPTION": "Controls concentric subdivisions and spiral curvature. Negative values reverse the spiral orientation."
    },
    {
      "NAME": "grid_blend",
      "TYPE": "float",
      "LABEL": "Geometry/Grid Blend",
      "MIN": 0.0,
      "MAX": 1.0,
      "DEFAULT": 0.0,
      "STEP": 0.01,
      "UNIT": "percent",
      "DESCRIPTION": "Blends continuous bands with independently subdivided angular and radial cells."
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
      "DESCRIPTION": "Turns the pattern the other way."
    }
  ],
  "GENERATORS": [
    {
      "NAME": "rotation",
      "TYPE": "animator",
      "PARAMS": { "shape": "In", "bpm": "speed", "reverse": "reverse" }
    }
  ]
}*/

// Written in GLSL 1.20, which MapMap compiles on every platform, the Raspberry Pi included.
// The output is not premultiplied: MapMap blends with the alpha.
//
// The animator "rotation" is the angle the pattern has turned, from 0 to 1 turn: one cycle
// per revolution, at the speed in revolutions per minute ("bpm", cycles per minute). MapMap
// advances it, so that changing the speed or the direction never makes the pattern jump.

const float TAU = 6.28318530718;

// Below this distance to the centre, the angle is undefined: it is taken as 0.
const float CENTER_EPSILON = 0.000001;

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

// The position of shade i among count shades that go from dark to light and back, so that
// the cycle of the palette closes without a jump: 0 for the darkest, 1 for the lightest.
float shade(float i, float count)
{
  return 1.0 - abs(2.0 * i / count - 1.0);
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

// The palette entries to advance at each angular division, so that the palette closes
// around the circle: it goes round a whole number of times, at least one entry per
// division, so that two neighbours never have the same colour (but two colours on an odd
// number of divisions). Without angular divisions, one entry per band.
float paletteScale()
{
  float size = paletteSize();
  float divisions = float(angular_divisions);
  if (divisions <= 0.0)
    return 1.0;
  float cycles = max(1.0, ceil(divisions / size));
  return size * cycles / divisions;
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

  float angularDivisions = float(angular_divisions);
  float u = a * angularDivisions;
  float v = r * radial_divisions;

  // Antialiasing widths, in bands, from the size of a pixel. The angle jumps from 1 to 0
  // at the seam: its derivative is computed from the position instead.
  float pixel = length(fwidth(p));
  float du = min(angularDivisions * pixel / (TAU * max(r, CENTER_EPSILON)), 1.0);
  float dv = min(abs(radial_divisions) * fwidth(r), 1.0);

  // 4. Bands: segments, spirals or rings, from the sum of both coordinates.
  float band = u + v;
  float k = floor(band);
  vec4 bands = mix(samplePalette(k * scale + INDEX_EPSILON), samplePalette((k + 1.0) * scale + INDEX_EPSILON),
                   transition(band - k, max(smoothness, min(du + dv, 1.0))));

  // 5. Cells: both coordinates divided on their own, interpolated along each axis.
  float i = floor(u);
  float j = floor(v);
  float tu = transition(u - i, max(smoothness, du));
  float tv = transition(v - j, max(smoothness, dv));
  vec4 cells = mix(mix(samplePalette(i * scale + j + INDEX_EPSILON), samplePalette((i + 1.0) * scale + j + INDEX_EPSILON), tu),
                   mix(samplePalette(i * scale + j + 1.0 + INDEX_EPSILON), samplePalette((i + 1.0) * scale + j + 1.0 + INDEX_EPSILON), tu), tv);

  // 7. Blend of the two organisations.
  vec4 mixed = mix(bands, cells, grid_blend);

  // 8. Hue rotation; greys have no hue and stay as they are.
  vec3 hsl = rgbToHsl(mixed.rgb);
  hsl.x = fract(hsl.x + hue_shift / 360.0);

  // 9. Radial saturation and lightness, by the distance to the centre.
  float radius = clamp(r, 0.0, 1.0);
  float w = radial_reverse ? radius : 1.0 - radius;
  float lightnessWeight = pow(w, radial_falloff);
  float saturationWeight = pow(radial_saturation < 0.0 ? 1.0 - w : w, radial_falloff);
  hsl.y *= 1.0 - abs(radial_saturation) * saturationWeight;
  hsl.z = mix(hsl.z, step(0.0, radial_lightness), abs(radial_lightness) * lightnessWeight);
  vec3 color = hslToRgb(hsl);

  // 10. The pattern covers the whole image, corners included; the radial gradients stop at
  // the edge of the disk.
  gl_FragColor = vec4(color, mixed.a);
}
