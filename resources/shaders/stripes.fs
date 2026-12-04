/*{
  "ISFVSN": "2",
  "DESCRIPTION": "Stripes of two colours, at any angle and width, going by.",
  "CREDIT": "After Stripes by VIDVOX (ISF-Files, MIT License); MapMap contributors, GNU GPL version 3 or later. See CREDITS.md.",
  "CATEGORIES": ["Generator"],
  "INPUTS": [
    {
      "NAME": "count",
      "TYPE": "float",
      "LABEL": "Geometry/Count",
      "MIN": 1.0,
      "MAX": 64.0,
      "SLIDER_MAX": 32.0,
      "DEFAULT": 4.0,
      "STEP": 1.0,
      "DESCRIPTION": "How many pairs of stripes, one of each colour, cross the image."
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
      "DESCRIPTION": "The direction across the stripes, clockwise from left to right: at 0°, the stripes stand upright."
    },
    {
      "NAME": "stripe_width",
      "TYPE": "float",
      "LABEL": "Geometry/Width",
      "MIN": 0.0,
      "MAX": 1.0,
      "DEFAULT": 0.5,
      "STEP": 0.01,
      "UNIT": "percent",
      "DESCRIPTION": "The share of each pair taken by the stripe of Color A."
    },
    {
      "NAME": "softness",
      "TYPE": "float",
      "LABEL": "Geometry/Softness",
      "MIN": 0.0,
      "MAX": 256.0,
      "SLIDER_MAX": 64.0,
      "DEFAULT": 1.0,
      "STEP": 0.5,
      "UNIT": "pixels",
      "DESCRIPTION": "How wide the blend between two stripes is, in pixels of the image: 0 gives sharp edges."
    },
    {
      "NAME": "color_a",
      "TYPE": "color",
      "LABEL": "Color/Color A",
      "DEFAULT": [0.0, 0.0, 0.0, 1.0],
      "DESCRIPTION": "The colour of every other stripe."
    },
    {
      "NAME": "color_b",
      "TYPE": "color",
      "LABEL": "Color/Color B",
      "DEFAULT": [1.0, 1.0, 1.0, 1.0],
      "DESCRIPTION": "The colour of the stripes between."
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
      "DESCRIPTION": "How many pairs of stripes go by in a minute: at 6, the stripes move by one pair every 10 seconds; 0 keeps them still."
    },
    {
      "NAME": "reverse",
      "TYPE": "bool",
      "LABEL": "Animation/Reverse",
      "DEFAULT": false,
      "DESCRIPTION": "The stripes go by the other way."
    }
  ],
  "GENERATORS": [
    { "NAME": "phase", "TYPE": "animator", "PARAMS": { "shape": "In", "bpm": "speed", "reverse": "reverse" } }
  ]
}*/

// Written in GLSL 1.20, which MapMap compiles on every platform, the Raspberry Pi included.
// The motion comes from an animator, a fraction of a cycle that wraps around by itself: it
// keeps its precision however long MapMap runs, unlike a time that grows.

void main() {
  // Counted from the top left, as the angle.
  vec2 point = vec2(isf_FragNormCoord.x, 1.0 - isf_FragNormCoord.y);
  float turn = radians(angle);
  vec2 across = vec2(cos(turn), sin(turn));

  // Position across the stripes, in pairs, through the middle of the image.
  float position = (dot(point - vec2(0.5), across) + 0.5) * count - phase;
  float inPair = fract(position);

  // Distance to the nearest edge, in pairs: positive in a stripe of Color A, negative in
  // one of Color B.
  float edge = inPair < stripe_width ? min(inPair, stripe_width - inPair) : -min(inPair - stripe_width, 1.0 - inPair);

  // The softness, from pixels of the image to pairs.
  float halfBlend = 0.5 * softness * count / RENDERSIZE.x;
  float amountA = halfBlend > 0.0 ? smoothstep(-halfBlend, halfBlend, edge) : step(0.0, edge);
  if (stripe_width <= 0.0)
    amountA = 0.0;
  else if (stripe_width >= 1.0)
    amountA = 1.0;
  gl_FragColor = mix(color_b, color_a, amountA);
}
