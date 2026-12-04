/*{
  "ISFVSN": "2",
  "DESCRIPTION": "Waves of two colours, in straight lines or in rings around a centre, from soft to sharp, going forward.",
  "CREDIT": "MapMap contributors, GNU GPL version 3 or later",
  "CATEGORIES": ["Generator"],
  "INPUTS": [
    {
      "NAME": "shape",
      "TYPE": "long",
      "LABEL": "Geometry/Shape",
      "VALUES": [0, 1],
      "LABELS": ["Lines", "Rings"],
      "DEFAULT": 0,
      "DESCRIPTION": "Lines are straight waves across the image; rings go out from the centre."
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
      "DESCRIPTION": "The direction in which straight waves go, clockwise from left to right. Rings do not use it."
    },
    {
      "NAME": "center",
      "TYPE": "point2D",
      "LABEL": "Geometry/Center",
      "MIN": [0.0, 0.0],
      "MAX": [1.0, 1.0],
      "DEFAULT": [0.5, 0.5],
      "DESCRIPTION": "The centre of the rings, from the top left corner (0, 0) to the bottom right corner (1, 1). Straight waves do not use it."
    },
    {
      "NAME": "count",
      "TYPE": "float",
      "LABEL": "Geometry/Count",
      "MIN": 1.0,
      "MAX": 64.0,
      "SLIDER_MAX": 32.0,
      "DEFAULT": 4.0,
      "STEP": 0.5,
      "DESCRIPTION": "How many waves cross the image, or go from the centre to the edge."
    },
    {
      "NAME": "sharpness",
      "TYPE": "float",
      "LABEL": "Geometry/Sharpness",
      "MIN": 0.0,
      "MAX": 1.0,
      "DEFAULT": 0.0,
      "STEP": 0.01,
      "UNIT": "percent",
      "DESCRIPTION": "0 gives soft waves, a sine; 100 % gives bands of plain colour with sharp edges."
    },
    {
      "NAME": "color_a",
      "TYPE": "color",
      "LABEL": "Color/Color A",
      "DEFAULT": [0.0, 0.0, 0.0, 1.0],
      "DESCRIPTION": "The colour of the troughs."
    },
    {
      "NAME": "color_b",
      "TYPE": "color",
      "LABEL": "Color/Color B",
      "DEFAULT": [1.0, 1.0, 1.0, 1.0],
      "DESCRIPTION": "The colour of the crests."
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
      "DESCRIPTION": "How many waves go by in a minute: at 6, the waves move by one wave every 10 seconds; 0 keeps them still."
    },
    {
      "NAME": "reverse",
      "TYPE": "bool",
      "LABEL": "Animation/Reverse",
      "DEFAULT": false,
      "DESCRIPTION": "The waves go the other way: rings come towards the centre."
    }
  ],
  "GENERATORS": [
    { "NAME": "phase", "TYPE": "animator", "PARAMS": { "shape": "In", "bpm": "speed", "reverse": "reverse" } }
  ]
}*/

// Written in GLSL 1.20, which MapMap compiles on every platform, the Raspberry Pi included.
// The motion comes from an animator, a fraction of a cycle that wraps around by itself: it
// keeps its precision however long MapMap runs, unlike a time that grows.

const float TWO_PI = 6.28318530718;

// Distance from the centre at which rings have gone through Count waves: the middle of each
// edge of the image when the centre is in the middle.
const float EDGE_DISTANCE = 0.5;

// A sharpness of 1 still blends over this much of a wave, to keep the bands from flickering
// at their edges.
const float SHARPEST_BLEND = 0.0001;

// A value closer than this to 0 or 1 is a plain colour.
const float PLAIN = 0.0001;

// One step of a colour of 8 bits.
const float COLOR_STEP = 1.0 / 255.0;

// The constants of interleaved gradient noise (Jorge Jimenez, "Next Generation Post
// Processing in Call of Duty: Advanced Warfare", 2014).
const vec2 DITHER_WEIGHTS = vec2(0.06711056, 0.00583715);
const float DITHER_SCALE = 52.9829189;

// Interleaved gradient noise: a fixed pattern of small values, from -0.5 to 0.5, that hides
// the steps of a gradient of 8-bit colours, the same at each frame.
float dither(vec2 pixel) {
  return fract(DITHER_SCALE * fract(dot(pixel, DITHER_WEIGHTS))) - 0.5;
}

void main() {
  // Counted from the top left, as the center and the angle.
  vec2 point = vec2(isf_FragNormCoord.x, 1.0 - isf_FragNormCoord.y);

  // Position along the waves, in waves, at the start of the cycle of the animator.
  float along;
  if (shape == 1) {
    along = distance(point, center) / EDGE_DISTANCE;
  } else {
    float turn = radians(angle);
    along = dot(point - vec2(0.5), vec2(cos(turn), sin(turn))) + 0.5;
  }
  float position = along * count - phase;

  // A sine, squeezed towards a square wave as the sharpness grows.
  float wave = cos(TWO_PI * position);
  float squeezed = clamp(wave / max(1.0 - sharpness, SHARPEST_BLEND), -1.0, 1.0);
  float amount = 0.5 + 0.5 * squeezed;

  vec4 color = mix(color_a, color_b, amount);
  // Only where colours blend: plain bands stay plain.
  if (amount > PLAIN && amount < 1.0 - PLAIN)
    color.rgb += dither(gl_FragCoord.xy) * COLOR_STEP;
  gl_FragColor = color;
}
