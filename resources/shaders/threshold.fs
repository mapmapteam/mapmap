/*{
  "ISFVSN": "2",
  "DESCRIPTION": "Turns the image into two colours: what is darker than the threshold, and what is lighter.",
  "CREDIT": "MapMap contributors, GNU GPL version 3 or later",
  "CATEGORIES": ["Color"],
  "INPUTS": [
    {
      "NAME": "inputImage",
      "TYPE": "image"
    },
    {
      "NAME": "threshold",
      "TYPE": "float",
      "LABEL": "Threshold",
      "MIN": 0.0,
      "MAX": 1.0,
      "DEFAULT": 0.5,
      "UNIT": "percent",
      "DESCRIPTION": "Below it a pixel takes the dark colour, above it the light colour."
    },
    {
      "NAME": "softness",
      "TYPE": "float",
      "LABEL": "Options/Softness",
      "MIN": 0.0,
      "MAX": 1.0,
      "DEFAULT": 0.0,
      "UNIT": "percent",
      "DESCRIPTION": "The width of the shades between the two colours, around the threshold: 0 % gives a sharp edge."
    },
    {
      "NAME": "channel",
      "TYPE": "long",
      "LABEL": "Options/Channel",
      "VALUES": [0, 1, 2, 3, 4],
      "LABELS": ["Luminance", "Red", "Green", "Blue", "Maximum"],
      "DEFAULT": 0,
      "DESCRIPTION": "What is compared with the threshold: the brightness seen by the eye, one channel, or the strongest of the three."
    },
    {
      "NAME": "dark_color",
      "TYPE": "color",
      "LABEL": "Colors/Dark Color",
      "DEFAULT": [0.0, 0.0, 0.0, 1.0],
      "DESCRIPTION": "The colour of what is below the threshold."
    },
    {
      "NAME": "light_color",
      "TYPE": "color",
      "LABEL": "Colors/Light Color",
      "DEFAULT": [1.0, 1.0, 1.0, 1.0],
      "DESCRIPTION": "The colour of what is above the threshold."
    },
    {
      "NAME": "transparent",
      "TYPE": "long",
      "LABEL": "Colors/Transparent",
      "VALUES": [0, 1, 2],
      "LABELS": ["None", "Dark", "Light"],
      "DEFAULT": 0,
      "DESCRIPTION": "Which side lets what is behind show through instead of its colour."
    }
  ],
  "GROUPS": [
    { "LABEL": "Options", "COLLAPSED": true },
    { "LABEL": "Colors", "COLLAPSED": true }
  ]
}*/

// An effect: MapMap gives it the image of a source or of a layer (see docs/extensions/isf.md).
// Written in GLSL 1.20, which MapMap compiles on every platform, the Raspberry Pi included.

// Weights of red, green and blue in the brightness seen by the eye (ITU-R BT.709).
const vec3 LUMA_WEIGHTS = vec3(0.2126, 0.7152, 0.0722);

// Values of channel.
const int CHANNEL_RED = 1;
const int CHANNEL_GREEN = 2;
const int CHANNEL_BLUE = 3;
const int CHANNEL_MAXIMUM = 4;

// Values of transparent.
const int TRANSPARENT_DARK = 1;
const int TRANSPARENT_LIGHT = 2;

float channelOf(vec3 rgb) {
  if (channel == CHANNEL_RED)
    return rgb.r;
  if (channel == CHANNEL_GREEN)
    return rgb.g;
  if (channel == CHANNEL_BLUE)
    return rgb.b;
  if (channel == CHANNEL_MAXIMUM)
    return max(rgb.r, max(rgb.g, rgb.b));
  return dot(rgb, LUMA_WEIGHTS);
}

// 0 below the threshold, 1 above, shades over the softness around it.
float side(float value) {
  if (softness <= 0.0)
    return step(threshold, value);
  return smoothstep(threshold - 0.5 * softness, threshold + 0.5 * softness, value);
}

void main() {
  vec4 color = IMG_THIS_PIXEL(inputImage);
  vec4 dark = dark_color;
  vec4 light = light_color;
  if (transparent == TRANSPARENT_DARK)
    dark.a = 0.0;
  if (transparent == TRANSPARENT_LIGHT)
    light.a = 0.0;

  // Mixed with their transparency, so that a transparent side leaves no fringe of its colour.
  vec4 mixed = mix(vec4(dark.rgb * dark.a, dark.a), vec4(light.rgb * light.a, light.a), side(channelOf(color.rgb)));
  vec3 rgb = mixed.a > 0.0 ? mixed.rgb / mixed.a : vec3(0.0);
  gl_FragColor = vec4(rgb, mixed.a * color.a);
}
