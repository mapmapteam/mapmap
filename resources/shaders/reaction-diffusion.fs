/*{
  "ISFVSN": "2",
  "DESCRIPTION": "Spots and mazes that grow and move as on the skin of an animal: two substances react and spread over a grid closed on itself (the model of Gray and Scott). It starts from drops everywhere, and a light rain of drops keeps it moving.",
  "CREDIT": "The model and its regimes after grayscott of jsexp by P. M. Neila (BSD 3-Clause License); the rhythm of the rain after the Poisson mix of Sofian Audry (A Mixed Timing Method for Designing Natural Rhythms in Real-Time Media, mXlab, 2025) and the oscillators of Plaquette (GNU GPL version 3); palette: the OKLab colour space of Björn Ottosson (MIT License); MapMap contributors, GNU GPL version 3 or later. See CREDITS.md.",
  "CATEGORIES": [
    "Generator"
  ],
  "INPUTS": [
    {
      "NAME": "seed",
      "TYPE": "long",
      "LABEL": "Pattern/Seed",
      "MIN": 0,
      "MAX": 999,
      "DEFAULT": 1,
      "DESCRIPTION": "Where the drops fall at the start: each number gives another start, always the same. Changing it starts again."
    },
    {
      "NAME": "style",
      "TYPE": "long",
      "LABEL": "Pattern/Style",
      "VALUES": [
        0,
        1,
        2,
        3,
        4,
        5,
        6,
        7
      ],
      "LABELS": [
        "Spots",
        "Coral",
        "Maze",
        "Worms",
        "Holes",
        "Pulsing Spots",
        "Chaos",
        "Custom"
      ],
      "DEFAULT": 0,
      "DESCRIPTION": "The kind of pattern that grows. The pattern changes into the new one without starting again. Pulsing Spots and Chaos never settle; without rain, the others end up still. Custom takes Feed and Kill of the group Advanced."
    },
    {
      "NAME": "scale",
      "TYPE": "float",
      "LABEL": "Pattern/Scale",
      "MIN": 1.0,
      "MAX": 3.0,
      "DEFAULT": 1.6,
      "STEP": 0.05,
      "DESCRIPTION": "How big the spots look: a zoom into the simulation, at once and without starting again. At 1, the whole simulation fills the image; at 3, a third of it, softer."
    },
    {
      "NAME": "clear",
      "TYPE": "event",
      "LABEL": "Pattern/Clear",
      "DESCRIPTION": "Empties the simulation, without new drops: nothing grows until Add or Reset."
    },
    {
      "NAME": "drop_size",
      "TYPE": "point2D",
      "RANGE": true,
      "LABEL": "Drops/Size",
      "MIN": [
        0.02,
        0.02
      ],
      "MAX": [
        0.1,
        0.1
      ],
      "DEFAULT": [
        0.03,
        0.05
      ],
      "STEP": 0.005,
      "UNIT": "percent",
      "DESCRIPTION": "The smallest and the largest drop, across, in parts of the width of the simulation: each drop takes a size between them by chance. It counts for every drop: those of the start, of Add and of the rain. Drops too small die out in some styles."
    },
    {
      "NAME": "rain",
      "TYPE": "float",
      "LABEL": "Drops/Rain",
      "MIN": 0.0,
      "MAX": 600.0,
      "DEFAULT": 120.0,
      "STEP": 1.0,
      "UNIT": "per_minute",
      "DESCRIPTION": "How many drops fall here and there in a minute, on average, at a speed of 100 %: the pattern takes them in and keeps moving. At 0, none, and most styles end up still."
    },
    {
      "NAME": "irregularity",
      "TYPE": "float",
      "LABEL": "Drops/Irregularity",
      "MIN": 0.0,
      "MAX": 1.0,
      "DEFAULT": 1.0,
      "STEP": 0.01,
      "UNIT": "percent",
      "DESCRIPTION": "How freely the drops fall: at 0, one at a time at even intervals, as a metronome; at 100 %, as a real rain, in bursts and pauses. The number of drops in a minute stays the same.",
      "ACTIVE_IF": {
        "rain": {
          "ABOVE": 0
        }
      }
    },
    {
      "NAME": "add_drops",
      "TYPE": "event",
      "LABEL": "Drops/Add",
      "DESCRIPTION": "Throws new drops here and there, without starting again."
    },
    {
      "NAME": "palette",
      "TYPE": "long",
      "LABEL": "Color/Palette",
      "VALUES": [
        0,
        1,
        2,
        3,
        4,
        5,
        6,
        7
      ],
      "LABELS": [
        "Two Colors",
        "Three Colors",
        "Monochromatic",
        "Analogous",
        "Complementary",
        "Triadic",
        "Spectrum",
        "Grayscale"
      ],
      "DEFAULT": 1,
      "DESCRIPTION": "The colours, from the first to the last: two or three of your choice, or computed from the hue."
    },
    {
      "NAME": "color_a",
      "TYPE": "color",
      "LABEL": "Color/Color A",
      "DEFAULT": [
        0.094,
        0.063,
        0.204,
        1.0
      ],
      "DESCRIPTION": "The first colour.",
      "ACTIVE_IF": {
        "palette": [
          "two_colors",
          "three_colors"
        ]
      }
    },
    {
      "NAME": "color_b",
      "TYPE": "color",
      "LABEL": "Color/Color B",
      "DEFAULT": [
        0.839,
        0.353,
        0.235,
        1.0
      ],
      "DESCRIPTION": "The second colour, the last one with two colours.",
      "ACTIVE_IF": {
        "palette": [
          "two_colors",
          "three_colors"
        ]
      }
    },
    {
      "NAME": "color_c",
      "TYPE": "color",
      "LABEL": "Color/Color C",
      "DEFAULT": [
        0.965,
        0.91,
        0.784,
        1.0
      ],
      "DESCRIPTION": "The third colour.",
      "ACTIVE_IF": {
        "palette": "three_colors"
      }
    },
    {
      "NAME": "transition",
      "TYPE": "long",
      "LABEL": "Color/Transition",
      "VALUES": [
        0,
        1,
        2
      ],
      "LABELS": [
        "Linear",
        "Circular",
        "Reverse Circular"
      ],
      "DEFAULT": 0,
      "DESCRIPTION": "How one colour turns into the next. Linear goes in a straight line in the OKLab colour space, where the lightness changes evenly to the eye: the middle stays soft, greyish between two opposite colours. Circular goes around the colour wheel, always in the order of the rainbow: red, yellow, green, cyan, blue, violet; Reverse Circular always the other way. When a colour changes, the hues between slide smoothly, unless the two colours come to almost the same hue: there, a single colour gives way to a whole turn of the wheel. Black, white and greys have no hue: they take that of the other colour.",
      "ACTIVE_IF": {
        "palette": [
          "two_colors",
          "three_colors"
        ],
        "softness": {
          "ABOVE": 0
        }
      }
    },
    {
      "NAME": "hue",
      "TYPE": "float",
      "LABEL": "Color/Hue",
      "MIN": -180.0,
      "MAX": 180.0,
      "DEFAULT": 0.0,
      "STEP": 1.0,
      "UNIT": "degrees",
      "DESCRIPTION": "Turns every colour around the colour wheel; black, white and greys stay as they are.",
      "ACTIVE_IF": { "palette": ["two_colors", "three_colors", "monochromatic", "analogous", "complementary", "triadic", "spectrum"] }
    },
    {
      "NAME": "reverse_colors",
      "TYPE": "bool",
      "LABEL": "Color/Reverse Order",
      "DEFAULT": false,
      "DESCRIPTION": "Goes from the last colour to the first."
    },
    {
      "NAME": "saturation",
      "TYPE": "float",
      "LABEL": "Color/Saturation",
      "MIN": 0.0,
      "MAX": 1.0,
      "DEFAULT": 1.0,
      "STEP": 0.01,
      "UNIT": "percent",
      "DESCRIPTION": "How vivid the colours are: greys at 0, as they are at 100 %.",
      "ACTIVE_IF": { "palette": ["two_colors", "three_colors", "monochromatic", "analogous", "complementary", "triadic", "spectrum"] }
    },
    {
      "NAME": "brightness",
      "TYPE": "float",
      "LABEL": "Color/Brightness",
      "MIN": -1.0,
      "MAX": 1.0,
      "DEFAULT": 0.0,
      "STEP": 0.01,
      "UNIT": "percent",
      "DESCRIPTION": "Darkens the colours down to black at -100 %, or lightens them up to white at 100 %."
    },
    {
      "NAME": "softness",
      "TYPE": "float",
      "LABEL": "Color/Softness",
      "MIN": 0.0,
      "MAX": 1.0,
      "DEFAULT": 1.0,
      "STEP": 0.01,
      "UNIT": "percent",
      "DESCRIPTION": "0 gives bands of plain colour with sharp edges around the spots; 100 % blends the colours all along."
    },
    {
      "NAME": "feed",
      "TYPE": "float",
      "LABEL": "Advanced/Feed",
      "MIN": 0.0,
      "MAX": 0.1,
      "DEFAULT": 0.037,
      "STEP": 0.0005,
      "DESCRIPTION": "How fast the first substance is fed in, in the Custom style. Small changes matter: outside a narrow range, the pattern dies out.",
      "ACTIVE_IF": {
        "style": "custom"
      }
    },
    {
      "NAME": "kill",
      "TYPE": "float",
      "LABEL": "Advanced/Kill",
      "MIN": 0.03,
      "MAX": 0.08,
      "DEFAULT": 0.06,
      "STEP": 0.0005,
      "DESCRIPTION": "How fast the second substance is taken away, in the Custom style. Small changes matter: outside a narrow range, the pattern dies out.",
      "ACTIVE_IF": {
        "style": "custom"
      }
    },
    {
      "NAME": "neighbors",
      "TYPE": "long",
      "LABEL": "Advanced/Precision",
      "VALUES": [
        4,
        8
      ],
      "LABELS": [
        "Fast",
        "Fine"
      ],
      "DEFAULT": 4,
      "DESCRIPTION": "How many neighbours each cell of the simulation reads: Fast reads the 4 beside it, Fine the 8 around it, diagonals included. The patterns look much the same; Fine may give rounder spots, and costs more on a small computer."
    }
  ],
  "GROUPS": [
    {
      "LABEL": "Advanced",
      "COLLAPSED": true
    }
  ],
  "PASSES": [
    {
      "TARGET": "rain_clock",
      "PERSISTENT": true,
      "FLOAT": true,
      "WIDTH": 1,
      "HEIGHT": 1
    },
    {
      "TARGET": "state",
      "PERSISTENT": true,
      "FLOAT": true,
      "WIDTH": 256,
      "HEIGHT": 256,
      "GL_TEXTURE_WRAP": "REPEAT"
    },
    {}
  ],
  "SIMULATION": {
    "RATE": 360
  }
}*/

// Written in GLSL 1.20, which MapMap compiles on every platform, the Raspberry Pi included.
//
// The model of Gray and Scott: at each cell, a substance U is fed in, and turns into V where
// V already is (U + 2V -> 3V), while V is taken away; both spread to the neighbouring cells,
// U twice as fast.
// The red channel of the kept image holds U, the green one V. The rates, the diffusion and
// the step follow grayscott of jsexp by P. M. Neila (BSD 3-Clause License, see CREDITS.md),
// itself after J. E. Pearson, Complex Patterns in a Simple System, Science, 1993.

// Diffusion of U and of V, measured in cells, and the step of time of a generation.
const float DIFFUSION_U = 0.2097;
const float DIFFUSION_V = 0.105;
const float TIME_STEP = 1.0;

// The weights of the Laplacian over 8 neighbours, isotropic and on the same scale as the one
// over 4, so that the rates of the styles hold for both: sides, corners and centre, over 6.
const float SIDE_WEIGHT = 4.0;
const float CORNER_WEIGHT = 1.0;
const float CENTER_WEIGHT = 20.0;
const float WEIGHT_SCALE = 6.0;

// The value of neighbors, Fast, that reads the 4 sides only, and the number of sides of a cell.
const int FOUR_NEIGHBORS = 4;
const float SIDES = 4.0;

// The drops: one may fall in each square of DROP_CELL cells, with a chance of DROP_CHANCE at
// the start and ADDED_DROP_CHANCE with Add, as a disc where U and V take the values of
// DROP_STATE, its size drawn between those of drop_size. A drop reaches at most DROP_CELL
// cells from its centre, so that the squares around its own hold it. Drops smaller or weaker
// die out in some styles.
const float DROP_CELL = 16.0;
const float DROP_CHANCE = 0.6;
const float ADDED_DROP_CHANCE = 0.25;
const vec2 DROP_STATE = vec2(0.5, 0.5);

// The rain falls after the Poisson mix of Sofian Audry (A Mixed Timing Method for Designing
// Natural Rhythms in Real-Time Media, mXlab, 2025), as the oscillators of Plaquette compute it
// (GNU GPL version 3): the wait for the next drop is the mean wait T times 1 + e (-log U - 1),
// with e the irregularity and U drawn from 0 to 1. At 0, a drop every T; at 1, the waits of a
// Poisson process, in bursts and pauses; the mean stays T. As in Plaquette, -log U is kept
// between 1/POISSON_LIMIT and POISSON_LIMIT, against the rarest waits.
//
// The one pixel of rain_clock keeps the generations since the last drop, as two whole numbers
// that 16-bit floats hold exactly, ones (red) and lots of CLOCK_BASE (green), up to
// CLOCK_MAX; the wait drawn for the next drop, in means (blue); and 1 at the generation
// where a drop falls (alpha).
const float CLOCK_BASE = 256.0;
const float CLOCK_MAX = 524287.0;
const float SECONDS_PER_MINUTE = 60.0;
// U is kept above 0, where its logarithm has no value; a wait is reached at the nearest
// generation.
const float SMALLEST_DRAW = 1.0e-6;
const float POISSON_LIMIT = 32.0;
const float HALF_GENERATION = 0.5;
const float DROP_FALLS = 0.5;

// What the drops of Add and of the rain draw from, besides the seed and the
// generation, whose number is taken modulo SALT_CYCLE to keep the hash precise.
const float ADDED_DROPS_SALT = 101.0;
const float RAIN_SALT = 211.0;
const float SALT_CYCLE = 9973.0;

// The constants of a hash, from a point to a number from 0 to 1. The point and the salt are
// folded first into fractions, with steps of no common measure, so that sin() gets small
// numbers: from large ones, a graphics card of 32-bit floats gives the same result for many.
const vec2 HASH_FOLD = vec2(0.1031, 0.1137);
const float SALT_FOLD = 0.0137;
const vec2 HASH_WEIGHTS = vec2(127.1, 311.7);
const float HASH_SCALE = 43758.5453;
const float SEED_STEP = 7.31;

// Salts that make more numbers of a draw: the place of its drop across and down, its size,
// and the wait before the next drop of the rain.
const float ACROSS_SALT = 1.0;
const float DOWN_SALT = 2.0;
const float SIZE_SALT = 3.0;
const float WAIT_SALT = 4.0;

// The empty state: all U, no V.
const vec2 EMPTY = vec2(1.0, 0.0);

// The value of V shown with the last colour of the palette.
const float V_SHOWN_MAX = 0.4;

// Feed and kill of each style: those of the presets of jsexp, but Maze, the coral of the
// tutorial of Karl Sims (karlsims.com/rd.html).
vec2 rates() {
  if (style == 0) return vec2(0.030, 0.062); // Spots
  if (style == 1) return vec2(0.037, 0.060); // Coral
  if (style == 2) return vec2(0.055, 0.062); // Maze
  if (style == 3) return vec2(0.078, 0.061); // Worms
  if (style == 4) return vec2(0.039, 0.058); // Holes
  if (style == 5) return vec2(0.025, 0.060); // Pulsing Spots
  if (style == 6) return vec2(0.026, 0.051); // Chaos
  return vec2(feed, kill);
}

float hash(vec2 p, float salt) {
  vec2 folded = fract(p * HASH_FOLD + fract(salt * SEED_STEP * SALT_FOLD));
  return fract(sin(dot(folded, HASH_WEIGHTS)) * HASH_SCALE);
}

// True where a drop of the square falls on the cell, if the salt and chance give the square
// a drop. The grid being closed on itself, distances and squares go round its edges.
// The radius of a drop, in cells, from a number drawn from 0 to 1: its size across, between
// the two of drop_size, which another ISF software may give in any order.
float dropRadius(float draw) {
  float across = mix(min(drop_size.x, drop_size.y), max(drop_size.x, drop_size.y), draw);
  return min(0.5 * across * IMG_SIZE(state).x, DROP_CELL);
}

// True where a disc of the radius around the centre covers the cell, round the edges.
bool inDisc(vec2 cell, vec2 center, float radius) {
  vec2 size = IMG_SIZE(state);
  vec2 d = abs(cell - center);
  d = min(d, size - d);
  return dot(d, d) <= radius * radius;
}

bool inDropOf(vec2 square, vec2 cell, float salt, float chance) {
  vec2 squares = IMG_SIZE(state) / DROP_CELL;
  square = mod(square, squares);
  if (hash(square, salt) >= chance)
    return false;
  vec2 center = (square + vec2(hash(square, salt + ACROSS_SALT), hash(square, salt + DOWN_SALT))) * DROP_CELL;
  return inDisc(cell, center, dropRadius(hash(square, salt + SIZE_SALT)));
}

// True where the drop of the rain that falls at this generation falls on the cell: its place
// and its size are drawn once for the whole grid, the same for every cell.
bool inRainDrop(vec2 cell, float salt) {
  vec2 center = floor(vec2(hash(vec2(salt), ACROSS_SALT), hash(vec2(salt), DOWN_SALT)) * IMG_SIZE(state));
  return inDisc(cell, center, dropRadius(hash(vec2(salt), SIZE_SALT)));
}

// The wait before the next drop of the rain, in mean waits (see CLOCK_BASE).
float rainWait(float salt) {
  float draw = max(hash(vec2(salt), WAIT_SALT), SMALLEST_DRAW);
  float poisson = clamp(-log(draw), 1.0 / POISSON_LIMIT, POISSON_LIMIT);
  return 1.0 + clamp(irregularity, 0.0, 1.0) * (poisson - 1.0);
}

// True where a drop falls on the cell. A drop may fall anywhere in its square and reach over
// into the next ones: the cell looks at the drops of its square and of the 8 around it.
bool inDrop(vec2 cell, float salt, float chance) {
  vec2 square = floor(cell / DROP_CELL);
  for (int dx = -1; dx <= 1; dx++)
    for (int dy = -1; dy <= 1; dy++)
      if (inDropOf(square + vec2(float(dx), float(dy)), cell, salt, chance))
        return true;
  return false;
}

vec2 cellAt(vec2 p) {
  return IMG_NORM_PIXEL(state, p).rg;
}

// ---- BEGIN MapMap palette: the same in every shader of MapMap that has one. ----
// The inputs it reads: palette, color_a, color_b, color_c, transition, hue, reverse_colors,
// saturation, brightness and softness. The colours go through OKLab, the perceptual colour space of Björn Ottosson (MIT
// License, see CREDITS.md), where a blend keeps an even lightness.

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

// The values of the input palette.
const int PALETTE_TWO_COLORS = 0;
const int PALETTE_THREE_COLORS = 1;
const int PALETTE_MONOCHROMATIC = 2;
const int PALETTE_ANALOGOUS = 3;
const int PALETTE_COMPLEMENTARY = 4;
const int PALETTE_TRIADIC = 5;
const int PALETTE_SPECTRUM = 6;
const int PALETTE_GRAYSCALE = 7;

// The values of the input transition that go around the colour wheel: in the order of the
// rainbow, as the hue of OKLab grows, and the other way.
const int TRANSITION_CIRCULAR = 1;
const int TRANSITION_REVERSE_CIRCULAR = 2;

// Number of hues of the spectrum, and of shades of the monochromatic and grayscale palettes.
const float PALETTE_SPECTRUM_SIZE = 12.0;
const float PALETTE_SHADES_SIZE = 6.0;

// Saturation and lightness of the hues of the computed palettes; darkest and lightest shades
// of the monochromatic palette.
const float PALETTE_SATURATION = 1.0;
const float PALETTE_LIGHTNESS = 0.5;
const float PALETTE_DARKEST = 0.2;
const float PALETTE_LIGHTEST = 0.8;

// Steps between the hues of the analogous, complementary and triadic palettes, in turns.
const float PALETTE_ANALOGOUS_STEP = 30.0 / 360.0;
const float PALETTE_COMPLEMENTARY_STEP = 0.5;
const float PALETTE_TRIADIC_STEP = 1.0 / 3.0;

// Degrees in a turn of the colour wheel, and the turn in radians.
const float PALETTE_DEGREES = 360.0;
const float PALETTE_TURN = 6.28318530718;

// A chroma below this is a grey, whose hue means nothing.
const float PALETTE_GREY_CHROMA = 0.0001;

// The number of colours of the palette.
float paletteSize() {
  if (palette == PALETTE_TWO_COLORS || palette == PALETTE_COMPLEMENTARY)
    return 2.0;
  if (palette == PALETTE_SPECTRUM)
    return PALETTE_SPECTRUM_SIZE;
  if (palette == PALETTE_MONOCHROMATIC || palette == PALETTE_GRAYSCALE)
    return PALETTE_SHADES_SIZE;
  return 3.0;
}

// A colour from its hue, saturation and lightness, each from 0 to 1.
vec3 paletteFromHsl(vec3 hsl) {
  vec3 rgb = clamp(abs(mod(hsl.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
  return hsl.z + hsl.y * (rgb - 0.5) * (1.0 - abs(2.0 * hsl.z - 1.0));
}

// A colour of full saturation, the hue h in turns from red, turned by the input hue.
vec4 paletteHue(float h) {
  return vec4(paletteFromHsl(vec3(fract(h + hue / PALETTE_DEGREES), PALETTE_SATURATION, PALETTE_LIGHTNESS)), 1.0);
}

// A colour chosen by the user, its hue turned by the input hue; a grey stays grey.
vec4 paletteTurned(vec4 color) {
  if (hue == 0.0)
    return color;
  vec3 lab = oklabFromSrgb(color.rgb);
  float angle = radians(hue);
  float c = cos(angle);
  float s = sin(angle);
  lab.yz = vec2(c * lab.y - s * lab.z, s * lab.y + c * lab.z);
  return vec4(srgbFromOklab(lab), color.a);
}

// The colour i of the palette, i a whole number from 0 to paletteSize() - 1, from the first
// colour to the last: from dark to light for shades.
vec4 paletteEntry(float i) {
  float last = paletteSize() - 1.0;
  if (palette == PALETTE_TWO_COLORS)
    return paletteTurned(i < 0.5 ? color_a : color_b);
  if (palette == PALETTE_THREE_COLORS)
    return paletteTurned(i < 0.5 ? color_a : (i < 1.5 ? color_b : color_c));
  if (palette == PALETTE_MONOCHROMATIC)
    return vec4(paletteFromHsl(vec3(fract(hue / PALETTE_DEGREES), PALETTE_SATURATION,
                                    mix(PALETTE_DARKEST, PALETTE_LIGHTEST, i / last))), 1.0);
  if (palette == PALETTE_ANALOGOUS)
    return paletteHue((i - 1.0) * PALETTE_ANALOGOUS_STEP);
  if (palette == PALETTE_COMPLEMENTARY)
    return paletteHue(i * PALETTE_COMPLEMENTARY_STEP);
  if (palette == PALETTE_TRIADIC)
    return paletteHue(i * PALETTE_TRIADIC_STEP);
  if (palette == PALETTE_SPECTRUM)
    return paletteHue(i / PALETTE_SPECTRUM_SIZE);
  return vec4(vec3(i / last), 1.0);
}

// The saturation and the brightness of the inputs, on a colour in OKLab: the chroma scaled,
// and the lightness moved towards white or black, the chroma fading with it.
vec3 paletteAdjusted(vec3 lab) {
  lab.yz *= saturation * (1.0 - abs(brightness));
  lab.x = brightness > 0.0 ? mix(lab.x, 1.0, brightness) : mix(lab.x, 0.0, -brightness);
  return srgbFromOklab(lab);
}

// From one colour of the palette to the next, at a share from 0 to 1: in a straight line in
// OKLab, or, for the colours chosen by the user, around the colour wheel, always the same way,
// if the input transition says so. A grey takes the hue of the other colour.
vec4 paletteBlend(vec4 first, vec4 second, float share) {
  vec3 labFirst = oklabFromSrgb(first.rgb);
  vec3 labSecond = oklabFromSrgb(second.rgb);
  vec4 alpha = vec4(mix(first.a, second.a, share));
  bool chosen = palette == PALETTE_TWO_COLORS || palette == PALETTE_THREE_COLORS;
  if (!chosen || (transition != TRANSITION_CIRCULAR && transition != TRANSITION_REVERSE_CIRCULAR))
    return vec4(paletteAdjusted(mix(labFirst, labSecond, share)), alpha.a);
  float chromaFirst = length(labFirst.yz);
  float chromaSecond = length(labSecond.yz);
  float hueFirst = chromaFirst > PALETTE_GREY_CHROMA ? atan(labFirst.z, labFirst.y) : 0.0;
  float hueSecond = chromaSecond > PALETTE_GREY_CHROMA ? atan(labSecond.z, labSecond.y) : hueFirst;
  if (chromaFirst <= PALETTE_GREY_CHROMA)
    hueFirst = hueSecond;
  // Always the same way round: from the same hue, no turn.
  float turn = transition == TRANSITION_CIRCULAR ? mod(hueSecond - hueFirst, PALETTE_TURN)
                                                 : -mod(hueFirst - hueSecond, PALETTE_TURN);
  float h = hueFirst + turn * share;
  float chroma = mix(chromaFirst, chromaSecond, share);
  float lightness = mix(labFirst.x, labSecond.x, share);
  return vec4(paletteAdjusted(vec3(lightness, chroma * cos(h), chroma * sin(h))), alpha.a);
}

// The colour of the palette at t, from 0 (its first colour) to 1 (its last). At a softness of
// 0, each colour has an equal band with sharp edges, smoothed over one pixel; at 1, the colours
// blend all along, from the first at 0 to the last at 1. pixel is how much t changes from one
// pixel to the next. blending is set from 0 to 1 where two colours mix, and 0 or 1 elsewhere.
vec4 paletteRamp(float t, float pixel, out float blending) {
  t = clamp(reverse_colors ? 1.0 - t : t, 0.0, 1.0);
  float size = paletteSize();
  float soft = clamp(softness, 0.0, 1.0);
  // Entries crossed from 0 to 1: one less at full softness, where the ends are the colours.
  float span = size - soft;
  float position = t * span - 0.5 * (1.0 - soft);
  float index = floor(position);
  float within = position - index;
  float width = max(soft, min(pixel * span, 1.0));
  blending = clamp((within - 0.5) / width + 0.5, 0.0, 1.0);
  return paletteBlend(paletteEntry(clamp(index, 0.0, size - 1.0)),
                      paletteEntry(clamp(index + 1.0, 0.0, size - 1.0)), blending);
}
// ---- END MapMap palette ----

void main() {
  float seedSalt = float(seed);
  float generationSalt = mod(float(FRAMEINDEX), SALT_CYCLE);
  float rainSalt = seedSalt + RAIN_SALT + generationSalt;

  // The clock of the rain: whether a drop falls at this generation, and when the next one.
  if (PASSINDEX == 0) {
    if (FRAMEINDEX == 0) {
      gl_FragColor = vec4(0.0, 0.0, rainWait(rainSalt), 0.0);
      return;
    }
    vec4 clock = IMG_NORM_PIXEL(rain_clock, vec2(0.5));
    float elapsed = min(clock.g * CLOCK_BASE + clock.r + 1.0, CLOCK_MAX);
    float wait = clock.b;
    float falls = 0.0;
    if (rain <= 0.0 || TIMEDELTA <= 0.0) {
      // No rain: the wait starts again when it comes back.
      elapsed = 0.0;
    } else if (elapsed + HALF_GENERATION >= wait * SECONDS_PER_MINUTE / (rain * TIMEDELTA)) {
      falls = 1.0;
      elapsed = 0.0;
      wait = rainWait(rainSalt);
    }
    float lots = floor(elapsed / CLOCK_BASE);
    gl_FragColor = vec4(elapsed - lots * CLOCK_BASE, lots, wait, falls);
    return;
  }

  if (PASSINDEX == 1) {
    vec2 p = isf_FragNormCoord;
    vec2 cell = floor(p * IMG_SIZE(state));

    // Generation 0: drops everywhere, where the seed says.
    if (FRAMEINDEX == 0) {
      gl_FragColor = vec4(inDrop(cell, seedSalt, DROP_CHANCE) ? DROP_STATE : EMPTY, 0.0, 1.0);
      return;
    }

    vec2 here = clear ? EMPTY : cellAt(p);
    if (!clear) {
      vec2 texel = 1.0 / IMG_SIZE(state);
      vec2 sides = cellAt(p + vec2(texel.x, 0.0)) + cellAt(p - vec2(texel.x, 0.0))
                 + cellAt(p + vec2(0.0, texel.y)) + cellAt(p - vec2(0.0, texel.y));
      vec2 laplacian;
      if (neighbors == FOUR_NEIGHBORS) {
        laplacian = sides - SIDES * here;
      } else {
        vec2 corners = cellAt(p + texel) + cellAt(p - texel)
                     + cellAt(p + vec2(texel.x, -texel.y)) + cellAt(p + vec2(-texel.x, texel.y));
        laplacian = (SIDE_WEIGHT * sides + CORNER_WEIGHT * corners - CENTER_WEIGHT * here) / WEIGHT_SCALE;
      }
      vec2 r = rates();
      float reaction = here.x * here.y * here.y;
      here += TIME_STEP * vec2(DIFFUSION_U * laplacian.x - reaction + r.x * (1.0 - here.x),
                               DIFFUSION_V * laplacian.y + reaction - (r.x + r.y) * here.y);
      here = clamp(here, 0.0, 1.0);
    }
    if (add_drops && inDrop(cell, seedSalt + ADDED_DROPS_SALT + generationSalt, ADDED_DROP_CHANCE))
      here = DROP_STATE;
    bool rainFalls = IMG_NORM_PIXEL(rain_clock, vec2(0.5)).a > DROP_FALLS;
    if (!clear && rainFalls && inRainDrop(cell, rainSalt))
      here = DROP_STATE;
    gl_FragColor = vec4(here, 0.0, 1.0);
    return;
  }

  // The image: a zoom into the middle of the simulation, its cells kept square; the grid
  // being closed on itself, a wide image shows it again at the sides.
  vec2 aspect = RENDERSIZE.x >= RENDERSIZE.y ? vec2(RENDERSIZE.x / RENDERSIZE.y, 1.0)
                                              : vec2(1.0, RENDERSIZE.y / RENDERSIZE.x);
  vec2 p = 0.5 + (isf_FragNormCoord - 0.5) * aspect / max(scale, 1.0);
  float t = clamp(cellAt(p).y / V_SHOWN_MAX, 0.0, 1.0);
  float blending;
  gl_FragColor = paletteRamp(t, fwidth(t), blending);
}
