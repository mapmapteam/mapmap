/*{
  "ISFVSN": "2",
  "DESCRIPTION": "Changes the brightness, the contrast, the saturation and the hue of the image, its levels and the gain of each colour.",
  "CREDIT": "Levels after Romain Dura (ISC License); Channels after RGB EQ by VIDVOX (ISF-Files, MIT License); MapMap contributors, GNU GPL version 3 or later. See CREDITS.md.",
  "CATEGORIES": ["Color Adjustment"],
  "INPUTS": [
    {
      "NAME": "inputImage",
      "TYPE": "image"
    },
    {
      "NAME": "brightness",
      "TYPE": "float",
      "LABEL": "Brightness",
      "MIN": -1.0,
      "MAX": 1.0,
      "DEFAULT": 0.0,
      "UNIT": "percent",
      "DESCRIPTION": "Added to each colour: below 0 darker, above 0 lighter."
    },
    {
      "NAME": "contrast",
      "TYPE": "float",
      "LABEL": "Contrast",
      "MIN": 0.0,
      "MAX": 2.0,
      "DEFAULT": 1.0,
      "UNIT": "percent",
      "DESCRIPTION": "How far the colours are from middle grey: 0 % is all grey, 100 % unchanged."
    },
    {
      "NAME": "saturation",
      "TYPE": "float",
      "LABEL": "Saturation",
      "MIN": 0.0,
      "MAX": 2.0,
      "DEFAULT": 1.0,
      "UNIT": "percent",
      "DESCRIPTION": "How vivid the colours are: 0 % is shades of grey, 100 % unchanged."
    },
    {
      "NAME": "hue",
      "TYPE": "float",
      "LABEL": "Hue",
      "MIN": -180.0,
      "MAX": 180.0,
      "DEFAULT": 0.0,
      "UNIT": "degrees",
      "DESCRIPTION": "Turns the colours around the colour wheel, by this angle."
    },
    {
      "NAME": "black_point",
      "TYPE": "float",
      "LABEL": "Levels/Black Point",
      "MIN": 0.0,
      "MAX": 1.0,
      "DEFAULT": 0.0,
      "UNIT": "percent",
      "DESCRIPTION": "Colours this dark or darker become black."
    },
    {
      "NAME": "white_point",
      "TYPE": "float",
      "LABEL": "Levels/White Point",
      "MIN": 0.0,
      "MAX": 1.0,
      "DEFAULT": 1.0,
      "UNIT": "percent",
      "DESCRIPTION": "Colours this light or lighter become white."
    },
    {
      "NAME": "gamma",
      "TYPE": "float",
      "LABEL": "Levels/Gamma",
      "MIN": 0.1,
      "MAX": 10.0,
      "SLIDER_MAX": 3.0,
      "STEP": 0.01,
      "DEFAULT": 1.0,
      "DESCRIPTION": "Above 1 the middle tones are lighter, below 1 darker; black and white stay."
    },
    {
      "NAME": "output_black",
      "TYPE": "float",
      "LABEL": "Levels/Output Black",
      "MIN": 0.0,
      "MAX": 1.0,
      "DEFAULT": 0.0,
      "UNIT": "percent",
      "DESCRIPTION": "What black becomes: above 0 % it is lifted to a grey."
    },
    {
      "NAME": "output_white",
      "TYPE": "float",
      "LABEL": "Levels/Output White",
      "MIN": 0.0,
      "MAX": 1.0,
      "DEFAULT": 1.0,
      "UNIT": "percent",
      "DESCRIPTION": "What white becomes: below 100 % it is dimmed to a grey."
    },
    {
      "NAME": "red",
      "TYPE": "float",
      "LABEL": "Channels/Red",
      "MIN": 0.0,
      "MAX": 2.0,
      "DEFAULT": 1.0,
      "UNIT": "percent",
      "DESCRIPTION": "Multiplies the red of each pixel: 0 % removes it, 100 % keeps it."
    },
    {
      "NAME": "green",
      "TYPE": "float",
      "LABEL": "Channels/Green",
      "MIN": 0.0,
      "MAX": 2.0,
      "DEFAULT": 1.0,
      "UNIT": "percent",
      "DESCRIPTION": "Multiplies the green of each pixel: 0 % removes it, 100 % keeps it."
    },
    {
      "NAME": "blue",
      "TYPE": "float",
      "LABEL": "Channels/Blue",
      "MIN": 0.0,
      "MAX": 2.0,
      "DEFAULT": 1.0,
      "UNIT": "percent",
      "DESCRIPTION": "Multiplies the blue of each pixel: 0 % removes it, 100 % keeps it."
    }
  ],
  "GROUPS": [
    { "LABEL": "Levels", "COLLAPSED": true },
    { "LABEL": "Channels", "COLLAPSED": true }
  ]
}*/

// An effect: MapMap gives it the image of a source or of a layer (see docs/extensions/isf.md).
// Written in GLSL 1.20, which MapMap compiles on every platform, the Raspberry Pi included.
//
// The levels follow the levels control of Romain Dura, as GPUImage took it:
//
// Copyright (c) 2012, Romain Dura romain@shazbits.com
//
// Permission to use, copy, modify, and/or distribute this software for any
// purpose with or without fee is hereby granted, provided that the above
// copyright notice and this permission notice appear in all copies.
//
// THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
// WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
// MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY
// SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
// WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
// ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF OR
// IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
//
// The gain of each colour follows RGB EQ by VIDVOX (ISF-Files, MIT License, see CREDITS.md).
// The rest is by the MapMap contributors.

// Weights of red, green and blue in the brightness seen by the eye (ITU-R BT.709).
const vec3 LUMA_WEIGHTS = vec3(0.2126, 0.7152, 0.0722);

// The grey axis of the colour cube, of length 1, around which the hue turns.
const vec3 GREY_AXIS = vec3(0.57735027);

// Middle grey, which the contrast keeps.
const float MIDDLE_GREY = 0.5;

const float DEGREES_TO_RADIANS = 0.017453293;

// The smallest gap between the black point and the white point, so as not to divide by 0.
const float MIN_LEVELS_RANGE = 0.001;

// Levels: the colours from the black point to the white point stretched to the whole range,
// bent by the gamma, then brought from the output black to the output white (Romain Dura).
vec3 levels(vec3 rgb) {
  vec3 range = min(max(rgb - black_point, vec3(0.0)) / max(white_point - black_point, MIN_LEVELS_RANGE), vec3(1.0));
  return mix(vec3(output_black), vec3(output_white), pow(range, vec3(1.0 / gamma)));
}

void main() {
  vec4 color = IMG_THIS_PIXEL(inputImage);
  vec3 rgb = levels(color.rgb) * vec3(red, green, blue);
  rgb += brightness;
  rgb = (rgb - MIDDLE_GREY) * contrast + MIDDLE_GREY;
  rgb = mix(vec3(dot(rgb, LUMA_WEIGHTS)), rgb, saturation);

  // Rotation around the grey axis (Rodrigues' formula).
  float angle = hue * DEGREES_TO_RADIANS;
  float c = cos(angle);
  rgb = rgb * c + cross(GREY_AXIS, rgb) * sin(angle) + GREY_AXIS * dot(GREY_AXIS, rgb) * (1.0 - c);

  gl_FragColor = vec4(clamp(rgb, 0.0, 1.0), color.a);
}
