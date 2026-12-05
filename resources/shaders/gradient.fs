/*{
  "ISFVSN": "2",
  "DESCRIPTION": "A gradient of two or three colours, linear, radial, conic or in a diamond, repeated, mirrored and moving along its shape.",
  "CREDIT": "Linear and radial after Linear Gradient and Radial Gradient by Carter Rosenberg (ISF-Files, MIT License); the OKLab colour space of Björn Ottosson (MIT License); MapMap contributors, GNU GPL version 3 or later. See CREDITS.md.",
  "CATEGORIES": ["Generator"],
  "INPUTS": [
    {
      "NAME": "shape",
      "TYPE": "long",
      "LABEL": "Geometry/Shape",
      "VALUES": [0, 1, 2, 3],
      "LABELS": ["Linear", "Radial", "Conic", "Diamond"],
      "DEFAULT": 0,
      "DESCRIPTION": "Linear goes across the image; radial goes out from the centre in circles; conic goes around the centre; diamond goes out from the centre in squares on their corners."
    },
    {
      "NAME": "angle",
      "TYPE": "float",
      "LABEL": "Geometry/Angle",
      "MIN": -180.0,
      "MAX": 180.0,
      "DEFAULT": 0.0,
      "STEP": 1.0,
      "UNIT": "degrees",
      "DESCRIPTION": "The direction of a linear gradient, clockwise from left to right; where a conic gradient starts; how a diamond is turned. A radial gradient does not use it.",
      "ACTIVE_IF": { "shape": ["linear", "conic", "diamond"] }
    },
    {
      "NAME": "center",
      "TYPE": "point2D",
      "LABEL": "Geometry/Center",
      "MIN": [0.0, 0.0],
      "MAX": [1.0, 1.0],
      "DEFAULT": [0.5, 0.5],
      "DESCRIPTION": "The centre of a radial, conic or diamond gradient, from the top left corner (0, 0) to the bottom right corner (1, 1). A linear gradient does not use it.",
      "ACTIVE_IF": { "shape": ["radial", "conic", "diamond"] }
    },
    {
      "NAME": "repeats",
      "TYPE": "float",
      "LABEL": "Geometry/Repeats",
      "MIN": 1.0,
      "MAX": 32.0,
      "SLIDER_MAX": 16.0,
      "DEFAULT": 1.0,
      "STEP": 0.1,
      "DESCRIPTION": "How many times the gradient repeats across the image, from the centre to the edge, or around the centre, where it is rounded to a whole number."
    },
    {
      "NAME": "mirror",
      "TYPE": "bool",
      "LABEL": "Geometry/Mirror",
      "DEFAULT": true,
      "DESCRIPTION": "Each repeat goes from the first colour to the last and back, with no edge between repeats."
    },
    {
      "NAME": "hardness",
      "TYPE": "float",
      "LABEL": "Geometry/Hardness",
      "MIN": 0.0,
      "MAX": 1.0,
      "DEFAULT": 0.0,
      "STEP": 0.01,
      "UNIT": "percent",
      "DESCRIPTION": "0 blends the colours smoothly; 100 % gives bands of plain colour with sharp edges."
    },
    {
      "NAME": "color_a",
      "TYPE": "color",
      "LABEL": "Color/Color A",
      "DEFAULT": [0.0, 0.0, 0.0, 1.0],
      "DESCRIPTION": "The first colour."
    },
    {
      "NAME": "color_b",
      "TYPE": "color",
      "LABEL": "Color/Color B",
      "DEFAULT": [1.0, 1.0, 1.0, 1.0],
      "DESCRIPTION": "The second colour, the last one with two colours."
    },
    {
      "NAME": "color_c",
      "TYPE": "color",
      "LABEL": "Color/Color C",
      "DEFAULT": [0.5, 0.5, 0.5, 1.0],
      "DESCRIPTION": "The third colour, used with Three Colors.",
      "ACTIVE_IF": { "three_colors": true }
    },
    {
      "NAME": "three_colors",
      "TYPE": "bool",
      "LABEL": "Color/Three Colors",
      "DEFAULT": false,
      "DESCRIPTION": "Goes from Color A to Color B, then to Color C."
    },
    {
      "NAME": "swap_colors",
      "TYPE": "bool",
      "LABEL": "Color/Swap Colors",
      "DEFAULT": false,
      "DESCRIPTION": "Swaps the first and the last colour."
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
      "DESCRIPTION": "How many repeats go by in a minute: at 6, the gradient moves by one repeat every 10 seconds; 0 keeps it still."
    },
    {
      "NAME": "reverse",
      "TYPE": "bool",
      "LABEL": "Animation/Reverse",
      "DEFAULT": false,
      "DESCRIPTION": "The gradient moves the other way: towards the centre, or anticlockwise.",
      "ACTIVE_IF": { "speed": { "ABOVE": 0 } }
    }
  ],
  "GENERATORS": [
    { "NAME": "phase", "TYPE": "animator", "PARAMS": { "shape": "In", "bpm": "speed", "reverse": "reverse" } }
  ]
}*/

// Written in GLSL 1.20, which MapMap compiles on every platform, the Raspberry Pi included.
// The motion comes from an animator, a fraction of a cycle that wraps around by itself: it
// keeps its precision however long MapMap runs, unlike a time that grows.

const float PI = 3.14159265359;
const float TWO_PI = 6.28318530718;

// Distance from the centre at which a radial or diamond gradient has gone through one repeat:
// the middle of each edge of the image when the centre is in the middle.
const float EDGE_DISTANCE = 0.5;

// A hardness of 1 still blends over this much of a repeat, to keep the bands from flickering
// at their edges.
const float SHARPEST_BLEND = 0.0001;

// A blend closer than this to 0 or 1 is a plain colour.
const float PLAIN = 0.0001;

// One step of a colour of 8 bits.
const float COLOR_STEP = 1.0 / 255.0;

// Turns a point by an angle in radians, clockwise on the image.
vec2 turned(vec2 point, float turn) {
  float c = cos(turn);
  float s = sin(turn);
  return vec2(c * point.x - s * point.y, s * point.x + c * point.y);
}

// Returns the position of a point along the gradient, 0 at its start and 1 after one repeat.
float positionAlong(vec2 point, vec2 middle, float turn) {
  if (shape == 1)
    return distance(point, middle) / EDGE_DISTANCE;
  if (shape == 2) {
    vec2 offset = turned(point - middle, -turn);
    // The angle of the centre itself is undefined: take the start.
    if (offset == vec2(0.0))
      return 0.0;
    return fract(atan(offset.y, offset.x) / TWO_PI);
  }
  if (shape == 3) {
    vec2 offset = turned(point - middle, -turn);
    return (abs(offset.x) + abs(offset.y)) / EDGE_DISTANCE;
  }
  // Linear: from the left edge to the right edge at 0°, through the middle of the image.
  vec2 direction = vec2(cos(turn), sin(turn));
  return dot(point - vec2(0.5), direction) + 0.5;
}

// The constants of interleaved gradient noise (Jorge Jimenez, "Next Generation Post
// Processing in Call of Duty: Advanced Warfare", 2014).
const vec2 DITHER_WEIGHTS = vec2(0.06711056, 0.00583715);
const float DITHER_SCALE = 52.9829189;

// Interleaved gradient noise: a fixed pattern of small values, from -0.5 to 0.5, that hides
// the steps of a gradient of 8-bit colours, the same at each frame.
float dither(vec2 pixel) {
  return fract(DITHER_SCALE * fract(dot(pixel, DITHER_WEIGHTS))) - 0.5;
}

// Narrows a blend from 0 to 1 around its middle as the hardness grows: plain colours on
// both sides, and a sharp edge at a hardness of 1.
float hardened(float share) {
  float width = max(1.0 - hardness, SHARPEST_BLEND);
  return clamp((share - 0.5) / width + 0.5, 0.0, 1.0);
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
  // Counted from the top left, as the center and the angle.
  vec2 point = vec2(isf_FragNormCoord.x, 1.0 - isf_FragNormCoord.y);
  float turn = radians(angle);

  // A conic gradient repeats a whole number of times, to meet itself around the centre.
  float repeatCount = shape == 2 ? max(1.0, floor(repeats + 0.5)) : repeats;
  float along = positionAlong(point, center, turn) * repeatCount;
  float amount = fract(along - phase);
  if (mirror)
    amount = 1.0 - abs(2.0 * amount - 1.0);

  // The hardness narrows each blend between two colours around its middle: with three
  // colours, each half, so that Color B keeps its band.
  vec4 first = swap_colors ? (three_colors ? color_c : color_b) : color_a;
  vec4 last = swap_colors ? color_a : (three_colors ? color_c : color_b);
  vec4 color;
  float share;
  if (three_colors && amount < 0.5) {
    share = hardened(2.0 * amount);
    color = blendColors(first, color_b, share);
  } else if (three_colors) {
    share = hardened(2.0 * amount - 1.0);
    color = blendColors(color_b, last, share);
  } else {
    share = hardened(amount);
    color = blendColors(first, last, share);
  }

  // Only where colours blend: plain bands stay plain.
  if (share > PLAIN && share < 1.0 - PLAIN)
    color.rgb += dither(gl_FragCoord.xy) * COLOR_STEP;
  gl_FragColor = color;
}
