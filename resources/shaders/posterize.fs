/*{
  "ISFVSN": "2",
  "DESCRIPTION": "Reduces the image to a few levels of each colour, in flat bands, as a poster.",
  "CREDIT": "Based on Posterize by VIDVOX and Luminance Posterize by zoidberg (ISF-Files, MIT License); MapMap contributors, GNU GPL version 3 or later. See CREDITS.md.",
  "CATEGORIES": ["Color"],
  "INPUTS": [
    {
      "NAME": "inputImage",
      "TYPE": "image"
    },
    {
      "NAME": "levels",
      "TYPE": "long",
      "LABEL": "Levels",
      "MIN": 2,
      "MAX": 64,
      "SLIDER_MAX": 16,
      "DEFAULT": 4,
      "DESCRIPTION": "The number of levels of each colour, black and full included."
    },
    {
      "NAME": "softness",
      "TYPE": "float",
      "LABEL": "Options/Softness",
      "MIN": 0.0,
      "MAX": 1.0,
      "DEFAULT": 0.0,
      "UNIT": "percent",
      "DESCRIPTION": "Shades between the bands: 0 % gives sharp edges, 100 % no bands."
    },
    {
      "NAME": "dithering",
      "TYPE": "float",
      "LABEL": "Options/Dithering",
      "MIN": 0.0,
      "MAX": 1.0,
      "DEFAULT": 0.0,
      "UNIT": "percent",
      "DESCRIPTION": "Mixes the pixels of two neighbouring levels in a fine pattern, to suggest the shades between."
    },
    {
      "NAME": "brightness_only",
      "TYPE": "bool",
      "LABEL": "Options/Brightness Only",
      "DEFAULT": false,
      "DESCRIPTION": "Keeps the colours and reduces only their brightness to levels."
    }
  ],
  "GROUPS": [
    { "LABEL": "Options", "COLLAPSED": true }
  ]
}*/

// An effect: MapMap gives it the image of a source or of a layer (see docs/extensions/isf.md).
// Written in GLSL 1.20, which MapMap compiles on every platform, the Raspberry Pi included.
//
// Based on Posterize by VIDVOX, which cuts each channel into bands of the same width, and on
// Luminance Posterize by zoidberg, which reaches white and does the same on the brightness of
// the colour (ISF-Files, MIT License, see CREDITS.md). rgb2hsv() and hsv2rgb() are as
// Luminance Posterize gives them; they are Sam Hocevar's. The softness and the dithering are by
// the MapMap contributors.

// The side of the pattern of the dithering, in pixels: an ordered (Bayer) matrix of 4 × 4.
const float DITHER_CELLS = 16.0;

vec3 rgb2hsv(vec3 c) {
  vec4 K = vec4(0.0, -1.0 / 3.0, 2.0 / 3.0, -1.0);
  vec4 p = c.g < c.b ? vec4(c.bg, K.wz) : vec4(c.gb, K.xy);
  vec4 q = c.r < p.x ? vec4(p.xyw, c.r) : vec4(c.r, p.yzx);

  float d = q.x - min(q.w, q.y);
  float e = 1.0e-10;
  return vec3(abs(q.z + (q.w - q.y) / (6.0 * d + e)), d / (q.x + e), q.x);
}

vec3 hsv2rgb(vec3 c) {
  vec4 K = vec4(1.0, 2.0 / 3.0, 1.0 / 3.0, 3.0);
  vec3 p = abs(fract(c.xxx + K.xyz) * 6.0 - K.www);
  return c.z * mix(K.xxx, clamp(p - K.xxx, 0.0, 1.0), c.y);
}

// The ordered matrix of 2 × 2, (0 2 / 3 1), at a cell whose coordinates are 0 or 1.
float bayer2(vec2 cell) {
  return mod(2.0 * cell.x + 3.0 * cell.y, 4.0);
}

// The ordered matrix of 4 × 4, from 0 to 1 excluded, at a pixel: each cell of the matrix of
// 2 × 2 holds the matrix of 2 × 2 again.
float bayer4(vec2 pixel) {
  vec2 inner = mod(pixel, 2.0);
  vec2 outer = mod(floor(pixel / 2.0), 2.0);
  return (4.0 * bayer2(inner) + bayer2(outer) + 0.5) / DITHER_CELLS;
}

// The level of a value from 0 to 1, as a value from 0 to 1. The bands have the same width;
// a value passes to the next band where its fraction crosses the threshold, which is the middle
// of the band, or the dithering pattern.
vec3 posterize(vec3 value, float threshold) {
  float count = float(levels);
  vec3 position = value * count - 0.5;
  vec3 band = floor(position);
  vec3 fraction = position - band;
  vec3 rise = softness > 0.0
    ? smoothstep(vec3(threshold - 0.5 * softness), vec3(threshold + 0.5 * softness), fraction)
    : step(vec3(threshold), fraction);
  return clamp(band + rise, 0.0, count - 1.0) / (count - 1.0);
}

void main() {
  vec4 color = IMG_THIS_PIXEL(inputImage);
  vec2 pixel = floor(isf_FragNormCoord * RENDERSIZE);
  float threshold = mix(0.5, bayer4(pixel), dithering);
  if (brightness_only) {
    vec3 hsv = rgb2hsv(color.rgb);
    hsv.z = posterize(vec3(hsv.z), threshold).x;
    gl_FragColor = vec4(hsv2rgb(hsv), color.a);
  } else {
    gl_FragColor = vec4(posterize(color.rgb, threshold), color.a);
  }
}
