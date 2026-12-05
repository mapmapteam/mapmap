/*{
  "ISFVSN": "2",
  "DESCRIPTION": "Inverts the colours of the image, as a photographic negative.",
  "CREDIT": "Channels after RGB Invert by VIDVOX (ISF-Files, MIT License); MapMap contributors, GNU GPL version 3 or later. See CREDITS.md.",
  "CATEGORIES": ["Color"],
  "INPUTS": [
    {
      "NAME": "inputImage",
      "TYPE": "image"
    },
    {
      "NAME": "keep_colors",
      "TYPE": "bool",
      "LABEL": "Options/Keep Colors",
      "DEFAULT": false,
      "DESCRIPTION": "Inverts the light and the dark but keeps the colours: red stays red, lighter or darker."
    },
    {
      "NAME": "threshold",
      "TYPE": "float",
      "LABEL": "Options/Threshold",
      "MIN": 0.0,
      "MAX": 1.0,
      "DEFAULT": 0.0,
      "UNIT": "percent",
      "DESCRIPTION": "Only what is at least this light is inverted, as a solarized photograph."
    },
    {
      "NAME": "red",
      "TYPE": "bool",
      "LABEL": "Channels/Red",
      "DEFAULT": true,
      "DESCRIPTION": "Inverts the red, unless the colours are kept."
    },
    {
      "NAME": "green",
      "TYPE": "bool",
      "LABEL": "Channels/Green",
      "DEFAULT": true,
      "DESCRIPTION": "Inverts the green, unless the colours are kept."
    },
    {
      "NAME": "blue",
      "TYPE": "bool",
      "LABEL": "Channels/Blue",
      "DEFAULT": true,
      "DESCRIPTION": "Inverts the blue, unless the colours are kept."
    }
  ],
  "GROUPS": [
    { "LABEL": "Options", "COLLAPSED": true },
    { "LABEL": "Channels", "COLLAPSED": true, "ACTIVE_IF": { "keep_colors": false } }
  ]
}*/

// An effect: MapMap gives it the image of a source or of a layer (see docs/extensions/isf.md).
// Written in GLSL 1.20, which MapMap compiles on every platform, the Raspberry Pi included.
//
// The choice of the channels follows RGB Invert by VIDVOX (ISF-Files, MIT License, see
// CREDITS.md). The rest is by the MapMap contributors.

// Weights of red, green and blue in the brightness seen by the eye (ITU-R BT.709).
const vec3 LUMA_WEIGHTS = vec3(0.2126, 0.7152, 0.0722);

void main() {
  vec4 color = IMG_THIS_PIXEL(inputImage);
  vec3 rgb = color.rgb;
  if (keep_colors) {
    // The same shift on the three channels turns the brightness around: the colour stays.
    float luma = dot(rgb, LUMA_WEIGHTS);
    if (luma >= threshold)
      rgb = clamp(rgb + (1.0 - 2.0 * luma), 0.0, 1.0);
  } else {
    vec3 chosen = vec3(float(red), float(green), float(blue)) * step(vec3(threshold), rgb);
    rgb = mix(rgb, 1.0 - rgb, chosen);
  }
  gl_FragColor = vec4(rgb, color.a);
}
