/*{
  "ISFVSN": "2",
  "DESCRIPTION": "Stripes of two colours, at any angle and width, going by.",
  "CREDIT": "After Stripes by VIDVOX (ISF-Files, MIT License); the OKLab colour space of Björn Ottosson (MIT License); MapMap contributors, GNU GPL version 3 or later. See CREDITS.md.",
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
      "DESCRIPTION": "How many pairs of stripes go by in a minute: at 6, the stripes move by one pair every 10 seconds; 0 keeps them still."
    },
    {
      "NAME": "reverse",
      "TYPE": "bool",
      "LABEL": "Animation/Reverse",
      "DEFAULT": false,
      "DESCRIPTION": "The stripes go by the other way.",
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
  gl_FragColor = blendColors(color_a, color_b, 1.0 - amountA);
}
