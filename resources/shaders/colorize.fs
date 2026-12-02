/*{
  "ISFVSN": "2",
  "DESCRIPTION": "Colours the image with two colours: one for the dark, one for the light, and the shades between.",
  "CREDIT": "Based on False Color by zoidberg (ISF-Files, MIT License); MapMap contributors, GNU GPL version 3 or later. See CREDITS.md.",
  "CATEGORIES": ["Color"],
  "INPUTS": [
    {
      "NAME": "inputImage",
      "TYPE": "image"
    },
    {
      "NAME": "dark_color",
      "TYPE": "color",
      "LABEL": "Dark Color",
      "DEFAULT": [0.3, 0.0, 0.0, 1.0],
      "DESCRIPTION": "The colour that black becomes."
    },
    {
      "NAME": "light_color",
      "TYPE": "color",
      "LABEL": "Light Color",
      "DEFAULT": [1.0, 0.9, 0.8, 1.0],
      "DESCRIPTION": "The colour that white becomes."
    },
    {
      "NAME": "tone_from",
      "TYPE": "long",
      "LABEL": "Options/Tone From",
      "VALUES": [0, 1, 2],
      "LABELS": ["Luminance", "Maximum", "Average"],
      "DEFAULT": 0,
      "DESCRIPTION": "How light a pixel is: as the eye sees it, by its strongest channel, or by the mean of its channels."
    }
  ],
  "GROUPS": [
    { "LABEL": "Options", "COLLAPSED": true }
  ]
}*/

// An effect: MapMap gives it the image of a source or of a layer (see docs/extensions/isf.md).
// Written in GLSL 1.20, which MapMap compiles on every platform, the Raspberry Pi included.
//
// Based on False Color by zoidberg (ISF-Files, MIT License, see CREDITS.md): the mix of two
// colours by the luminance. The other tones and the transparency are by the MapMap contributors.

// Weights of red, green and blue in the brightness seen by the eye (ITU-R BT.709).
const vec3 LUMA_WEIGHTS = vec3(0.2126, 0.7152, 0.0722);

const vec3 MEAN_WEIGHTS = vec3(1.0 / 3.0);

// Values of tone_from.
const int TONE_MAXIMUM = 1;
const int TONE_AVERAGE = 2;

float toneOf(vec3 rgb) {
  if (tone_from == TONE_MAXIMUM)
    return max(rgb.r, max(rgb.g, rgb.b));
  if (tone_from == TONE_AVERAGE)
    return dot(rgb, MEAN_WEIGHTS);
  return dot(rgb, LUMA_WEIGHTS);
}

void main() {
  vec4 color = IMG_THIS_PIXEL(inputImage);
  // Mixed with their transparency, so that a transparent colour leaves no dark fringe.
  vec4 dark = vec4(dark_color.rgb * dark_color.a, dark_color.a);
  vec4 light = vec4(light_color.rgb * light_color.a, light_color.a);
  vec4 tinted = mix(dark, light, toneOf(color.rgb));
  vec3 rgb = tinted.a > 0.0 ? tinted.rgb / tinted.a : vec3(0.0);
  gl_FragColor = vec4(rgb, tinted.a * color.a);
}
