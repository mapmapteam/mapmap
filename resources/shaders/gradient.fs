/*{
  "ISFVSN": "2",
  "DESCRIPTION": "A gradient of two or three colours, linear, radial, conic or in a diamond, repeated, mirrored and moving along its shape.",
  "CREDIT": "Linear and radial after Linear Gradient and Radial Gradient by Carter Rosenberg (ISF-Files, MIT License); MapMap contributors, GNU GPL version 3 or later. See CREDITS.md.",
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
      "DESCRIPTION": "The direction of a linear gradient, clockwise from left to right; where a conic gradient starts; how a diamond is turned. A radial gradient does not use it."
    },
    {
      "NAME": "center",
      "TYPE": "point2D",
      "LABEL": "Geometry/Center",
      "MIN": [0.0, 0.0],
      "MAX": [1.0, 1.0],
      "DEFAULT": [0.5, 0.5],
      "DESCRIPTION": "The centre of a radial, conic or diamond gradient, from the top left corner (0, 0) to the bottom right corner (1, 1). A linear gradient does not use it."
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
      "DESCRIPTION": "The third colour, used with Three Colors."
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
      "DESCRIPTION": "The gradient moves the other way: towards the centre, or anticlockwise."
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
float hardened(float blend) {
  float width = max(1.0 - hardness, SHARPEST_BLEND);
  return clamp((blend - 0.5) / width + 0.5, 0.0, 1.0);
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
  float blend;
  if (three_colors && amount < 0.5) {
    blend = hardened(2.0 * amount);
    color = mix(first, color_b, blend);
  } else if (three_colors) {
    blend = hardened(2.0 * amount - 1.0);
    color = mix(color_b, last, blend);
  } else {
    blend = hardened(amount);
    color = mix(first, last, blend);
  }

  // Only where colours blend: plain bands stay plain.
  if (blend > PLAIN && blend < 1.0 - PLAIN)
    color.rgb += dither(gl_FragCoord.xy) * COLOR_STEP;
  gl_FragColor = color;
}
