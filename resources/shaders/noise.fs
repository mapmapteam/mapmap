/*{
  "ISFVSN": "2",
  "DESCRIPTION": "Noise that moves slowly: smooth clouds, cells or a plasma, between two colours.",
  "CREDIT": "Smooth after Simplex Noise by VIDVOX, with the simplex noise of Ashima Arts and Stefan Gustavson (MIT License); Cells after Worley Cells by VIDVOX (ISF-Files, MIT License); the OKLab colour space of Björn Ottosson (MIT License); MapMap contributors, GNU GPL version 3 or later. See CREDITS.md.",
  "CATEGORIES": ["Generator"],
  "INPUTS": [
    {
      "NAME": "kind",
      "TYPE": "long",
      "LABEL": "Geometry/Kind",
      "VALUES": [0, 1, 2],
      "LABELS": ["Smooth", "Cells", "Plasma"],
      "DEFAULT": 0,
      "DESCRIPTION": "Smooth gives soft clouds; Cells, cells around points that wander; Plasma, waves that cross each other."
    },
    {
      "NAME": "scale",
      "TYPE": "float",
      "LABEL": "Geometry/Scale",
      "MIN": 0.5,
      "MAX": 64.0,
      "SLIDER_MAX": 16.0,
      "DEFAULT": 4.0,
      "STEP": 0.1,
      "DESCRIPTION": "How many clouds, cells or waves cross the image."
    },
    {
      "NAME": "detail",
      "TYPE": "long",
      "LABEL": "Geometry/Detail",
      "MIN": 1,
      "MAX": 6,
      "DEFAULT": 3,
      "DESCRIPTION": "How many layers of finer and finer noise, or of waves for the plasma, are added together. Each layer costs time to draw; cells have a single layer.",
      "ACTIVE_IF": { "kind": ["smooth", "plasma"] }
    },
    {
      "NAME": "seed",
      "TYPE": "long",
      "LABEL": "Geometry/Seed",
      "MIN": 0,
      "MAX": 999,
      "DEFAULT": 1,
      "DESCRIPTION": "Changes the pattern: each number gives another one, always the same."
    },
    {
      "NAME": "color_a",
      "TYPE": "color",
      "LABEL": "Color/Color A",
      "DEFAULT": [0.0, 0.0, 0.0, 1.0],
      "DESCRIPTION": "The colour of the low values."
    },
    {
      "NAME": "color_b",
      "TYPE": "color",
      "LABEL": "Color/Color B",
      "DEFAULT": [1.0, 1.0, 1.0, 1.0],
      "DESCRIPTION": "The colour of the high values."
    },
    {
      "NAME": "blend",
      "TYPE": "long",
      "LABEL": "Color/Blend",
      "VALUES": [0, 1, 2],
      "LABELS": ["RGB", "Hue", "Rainbow"],
      "DEFAULT": 0,
      "DESCRIPTION": "How one colour turns into the next: RGB in a straight line; Hue through the hues, the shorter way round the colour wheel; Rainbow the longer way round, all the hues when both colours have the same. A grey takes the hue of the other colour."
    },
    {
      "NAME": "speed",
      "TYPE": "float",
      "LABEL": "Animation/Speed",
      "MIN": 0.0,
      "MAX": 120.0,
      "DEFAULT": 6.0,
      "STEP": 0.1,
      "UNIT": "per_minute",
      "DESCRIPTION": "How many times a minute the noise goes through its motion and comes back to where it started: at 6, every 10 seconds; 0 keeps it still."
    },
    {
      "NAME": "reverse",
      "TYPE": "bool",
      "LABEL": "Animation/Reverse",
      "DEFAULT": false,
      "DESCRIPTION": "The noise goes through its motion the other way.",
      "ACTIVE_IF": { "speed": { "ABOVE": 0 } }
    }
  ],
  "GENERATORS": [
    { "NAME": "phase", "TYPE": "animator", "PARAMS": { "shape": "In", "bpm": "speed", "reverse": "reverse" } }
  ]
}*/

// Written in GLSL 1.20, which MapMap compiles on every platform, the Raspberry Pi included.
// The motion comes from an animator, a fraction of a cycle that wraps around by itself: each
// part of the noise goes round a circle once per cycle, so the noise comes back to where it
// started, and keeps its precision however long MapMap runs. The image depends on the
// position, the settings and that fraction only: the same at the same moment.

const float TWO_PI = 6.28318530718;

// The golden ratio, to spread the directions of the layers.
const float GOLDEN = 1.61803398875;

// Most layers drawn: the bound of Detail.
const int MAX_LAYERS = 6;

// Each layer of smooth noise is finer than the last by this much, and counts this much less.
const float LACUNARITY = 2.0;
const float PERSISTENCE = 0.5;

// How far each layer of smooth noise goes round its circle, in features of that layer.
const float SMOOTH_ORBIT = 0.6;

// How far each point of the cells wanders from its place, in cells, and how much of a cell
// its place may be moved by.
const float CELL_ORBIT = 0.3;
const float CELL_JITTER = 0.7;

// The distance from a point of a cell at which Cells reaches Color B, in cells.
const float CELL_REACH = 0.9;

// Each wave of the plasma is finer than the last by this much.
const float PLASMA_FREQUENCY_STEP = 0.5;

// How far the centre of the round waves of the plasma drifts, in units of the scale, and how
// much faster it drifts across than down.
const float PLASMA_DRIFT = 0.5;
const float PLASMA_DRIFT_RATIO = 2.0;

// Seeds are spread over this many units of noise, to keep its coordinates small and precise.
const float SEED_SPREAD = 97.0;

// ---- Smooth: 2D simplex noise, output roughly from -1 to 1. ----
// The Ashima Arts and Stefan Gustavson implementation (github.com/ashima/webgl-noise, MIT
// License), as Simplex Noise by VIDVOX gives it.
vec3 permute(vec3 x) {
  return mod(((x * 34.0) + 1.0) * x, 289.0);
}

float simplex(vec2 v) {
  const vec4 C = vec4(0.211324865405187, 0.366025403784439, -0.577350269189626, 0.024390243902439);
  vec2 i = floor(v + dot(v, C.yy));
  vec2 x0 = v - i + dot(i, C.xx);
  vec2 i1 = (x0.x > x0.y) ? vec2(1.0, 0.0) : vec2(0.0, 1.0);
  vec4 x12 = x0.xyxy + C.xxzz;
  x12.xy -= i1;
  i = mod(i, 289.0);
  vec3 p = permute(permute(i.y + vec3(0.0, i1.y, 1.0)) + i.x + vec3(0.0, i1.x, 1.0));
  vec3 m = max(0.5 - vec3(dot(x0, x0), dot(x12.xy, x12.xy), dot(x12.zw, x12.zw)), 0.0);
  m = m * m;
  m = m * m;
  vec3 x = 2.0 * fract(p * C.www) - 1.0;
  vec3 h = abs(x) - 0.5;
  vec3 ox = floor(x + 0.5);
  vec3 a0 = x - ox;
  m *= 1.79284291400159 - 0.85373472095314 * (a0 * a0 + h * h);
  vec3 g;
  g.x = a0.x * x0.x + h.x * x0.y;
  g.yz = a0.yz * x12.xz + h.yz * x12.yw;
  return 130.0 * dot(m, g);
}

// Layers of simplex noise, each finer than the last, each going round its own circle, so
// that the noise boils rather than slides; from 0 to 1.
float smoothNoise(vec2 position, vec2 seedOffset, float turn) {
  float total = 0.0;
  float amplitude = 1.0;
  float frequency = 1.0;
  float sum = 0.0;
  for (int layer = 0; layer < MAX_LAYERS; layer++) {
    if (layer >= detail)
      break;
    float start = float(layer) * GOLDEN * TWO_PI;
    vec2 orbit = SMOOTH_ORBIT * vec2(cos(turn + start), sin(turn + start));
    total += simplex(position * frequency + seedOffset + orbit) * amplitude;
    sum += amplitude;
    amplitude *= PERSISTENCE;
    frequency *= LACUNARITY;
  }
  return clamp(0.5 + 0.5 * total / sum, 0.0, 1.0);
}

// ---- Cells: Worley noise, after Worley Cells by VIDVOX. ----
// Two values from 0 to 1 for each cell.
vec2 cellHash(vec2 cell) {
  vec2 p = vec2(dot(cell, vec2(127.1, 311.7)), dot(cell, vec2(269.5, 183.3)));
  return fract(sin(p) * 43758.5453);
}

// The distance to the nearest point, each point wandering round a circle in its cell; from 0
// at a point to 1 far from all.
float cellNoise(vec2 position, vec2 seedOffset, float turn) {
  vec2 shifted = position + seedOffset;
  vec2 cell = floor(shifted);
  float nearest = 2.0;
  for (int dy = -1; dy <= 1; dy++) {
    for (int dx = -1; dx <= 1; dx++) {
      vec2 neighbour = cell + vec2(float(dx), float(dy));
      vec2 h = cellHash(neighbour);
      vec2 place = vec2(0.5) + (h - 0.5) * CELL_JITTER;
      vec2 wander = CELL_ORBIT * vec2(sin(turn + h.x * TWO_PI), cos(turn + h.y * TWO_PI));
      nearest = min(nearest, distance(shifted, neighbour + place + wander));
    }
  }
  return clamp(nearest / CELL_REACH, 0.0, 1.0);
}

// ---- Plasma: waves that cross each other, each turning a whole number of times per cycle. ----
float plasma(vec2 position, vec2 seedOffset, float turn) {
  float total = 0.0;
  for (int layer = 0; layer < MAX_LAYERS; layer++) {
    if (layer >= detail)
      break;
    float index = float(layer);
    float direction = index * GOLDEN * TWO_PI + seedOffset.x;
    vec2 across = vec2(cos(direction), sin(direction));
    float frequency = 1.0 + PLASMA_FREQUENCY_STEP * index;
    // Straight waves, then waves in circles around a point that drifts.
    vec2 middle = PLASMA_DRIFT * vec2(sin(turn + direction), cos(turn + PLASMA_DRIFT_RATIO * direction));
    if (mod(index, 2.0) < 1.0)
      total += sin(TWO_PI * dot(position + seedOffset, across) * frequency + turn * (index + 1.0));
    else
      total += sin(TWO_PI * length(position - middle * frequency) * frequency + turn * (index + 1.0));
  }
  return 0.5 + 0.5 * total / float(detail);
}

// ---- Blend: from one colour to the next in a straight line, or through the hues. ----
// The colours go through OKLab, the perceptual colour space of Björn Ottosson (MIT License,
// see CREDITS.md), where a blend keeps an even lightness; its polar form gives the hue.

// The transfer function of sRGB, the colours of the screen.
const float SRGB_KNEE = 0.04045;
const float SRGB_LINEAR_KNEE = 0.0031308;
const float SRGB_SLOPE = 12.92;
const float SRGB_OFFSET = 0.055;
const float SRGB_GAMMA = 2.4;

// The matrices of OKLab, row by row: from linear sRGB to the cone responses LMS, from their
// cube roots to OKLab, and back.
const vec3 LMS_FROM_RGB_0 = vec3(0.4122214708, 0.5363325363, 0.0514459929);
const vec3 LMS_FROM_RGB_1 = vec3(0.2119034982, 0.6806995451, 0.1073969566);
const vec3 LMS_FROM_RGB_2 = vec3(0.0883024619, 0.2817188376, 0.6299787005);
const vec3 LAB_FROM_LMS_0 = vec3(0.2104542553, 0.7936177850, -0.0040720468);
const vec3 LAB_FROM_LMS_1 = vec3(1.9779984951, -2.4285922050, 0.4505937099);
const vec3 LAB_FROM_LMS_2 = vec3(0.0259040371, 0.7827717662, -0.8086757660);
const vec3 LMS_FROM_LAB_0 = vec3(1.0, 0.3963377774, 0.2158037573);
const vec3 LMS_FROM_LAB_1 = vec3(1.0, -0.1055613458, -0.0638541728);
const vec3 LMS_FROM_LAB_2 = vec3(1.0, -0.0894841775, -1.2914855480);
const vec3 RGB_FROM_LMS_0 = vec3(4.0767416621, -3.3077115913, 0.2309699292);
const vec3 RGB_FROM_LMS_1 = vec3(-1.2684380046, 2.6097574011, -0.3413193965);
const vec3 RGB_FROM_LMS_2 = vec3(-0.0041960863, -0.7034186147, 1.7076147010);

// A chroma below this is a grey, whose hue means nothing.
const float GREY_CHROMA = 0.0001;

// A turn of the colour wheel, and half of it, in radians.
const float HUE_TURN = 6.28318530718;
const float HALF_HUE_TURN = 3.14159265359;

// The values of the input blend.
const int BLEND_RGB = 0;
const int BLEND_RAINBOW = 2;

vec3 linearFromSrgb(vec3 c) {
  return mix(c / SRGB_SLOPE, pow((c + SRGB_OFFSET) / (1.0 + SRGB_OFFSET), vec3(SRGB_GAMMA)), step(SRGB_KNEE, c));
}

vec3 srgbFromLinear(vec3 c) {
  c = clamp(c, 0.0, 1.0);
  return mix(c * SRGB_SLOPE, (1.0 + SRGB_OFFSET) * pow(c, vec3(1.0 / SRGB_GAMMA)) - SRGB_OFFSET, step(SRGB_LINEAR_KNEE, c));
}

vec3 oklabFromSrgb(vec3 c) {
  vec3 l = linearFromSrgb(c);
  vec3 lms = vec3(dot(LMS_FROM_RGB_0, l), dot(LMS_FROM_RGB_1, l), dot(LMS_FROM_RGB_2, l));
  lms = sign(lms) * pow(abs(lms), vec3(1.0 / 3.0));
  return vec3(dot(LAB_FROM_LMS_0, lms), dot(LAB_FROM_LMS_1, lms), dot(LAB_FROM_LMS_2, lms));
}

vec3 srgbFromOklab(vec3 lab) {
  vec3 lms = vec3(dot(LMS_FROM_LAB_0, lab), dot(LMS_FROM_LAB_1, lab), dot(LMS_FROM_LAB_2, lab));
  lms = lms * lms * lms;
  return srgbFromLinear(vec3(dot(RGB_FROM_LMS_0, lms), dot(RGB_FROM_LMS_1, lms), dot(RGB_FROM_LMS_2, lms)));
}

// The colour at a share from 0 (first) to 1 (second), as the input blend says: in a
// straight line, or through the hues the shorter or the longer way round. A grey takes the
// hue of the other colour; the longer way between two colours of the same hue is a full turn.
vec4 blendColors(vec4 first, vec4 second, float share) {
  if (blend == BLEND_RGB)
    return mix(first, second, share);
  vec3 labFirst = oklabFromSrgb(first.rgb);
  vec3 labSecond = oklabFromSrgb(second.rgb);
  float chromaFirst = length(labFirst.yz);
  float chromaSecond = length(labSecond.yz);
  float hueFirst = chromaFirst > GREY_CHROMA ? atan(labFirst.z, labFirst.y) : 0.0;
  float hueSecond = chromaSecond > GREY_CHROMA ? atan(labSecond.z, labSecond.y) : hueFirst;
  if (chromaFirst <= GREY_CHROMA)
    hueFirst = hueSecond;
  // The shorter way, from minus half a turn to half a turn; the longer way goes round the other side.
  float turn = mod(hueSecond - hueFirst + HALF_HUE_TURN, HUE_TURN) - HALF_HUE_TURN;
  if (blend == BLEND_RAINBOW)
    turn = turn > 0.0 ? turn - HUE_TURN : turn + HUE_TURN;
  float hue = hueFirst + turn * share;
  float chroma = mix(chromaFirst, chromaSecond, share);
  float lightness = mix(labFirst.x, labSecond.x, share);
  vec3 rgb = srgbFromOklab(vec3(lightness, chroma * cos(hue), chroma * sin(hue)));
  return vec4(rgb, mix(first.a, second.a, share));
}

void main() {
  // Counted from the top left; the image is square, as every generator.
  vec2 position = vec2(isf_FragNormCoord.x, 1.0 - isf_FragNormCoord.y) * scale;
  float turn = TWO_PI * phase;
  float spread = fract(float(seed) * GOLDEN) * SEED_SPREAD;
  vec2 seedOffset = vec2(spread, fract(spread * GOLDEN) * SEED_SPREAD);

  float value;
  if (kind == 1)
    value = cellNoise(position, seedOffset, turn);
  else if (kind == 2)
    value = plasma(position, seedOffset, turn);
  else
    value = smoothNoise(position, seedOffset, turn);

  gl_FragColor = blendColors(color_a, color_b, value);
}
