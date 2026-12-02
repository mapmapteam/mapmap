/*{
  "ISFVSN": "2",
  "DESCRIPTION": "Makes the dark parts of the image transparent, or the light ones, to show what is behind.",
  "CREDIT": "MapMap contributors, GNU GPL version 3 or later",
  "CATEGORIES": ["Keying"],
  "INPUTS": [
    {
      "NAME": "inputImage",
      "TYPE": "image"
    },
    {
      "NAME": "low_threshold",
      "TYPE": "float",
      "LABEL": "Low Threshold",
      "MIN": 0.0,
      "MAX": 1.0,
      "DEFAULT": 0.1,
      "UNIT": "percent",
      "DESCRIPTION": "Darker than this, a pixel is transparent; lighter when inverted, it is opaque."
    },
    {
      "NAME": "high_threshold",
      "TYPE": "float",
      "LABEL": "High Threshold",
      "MIN": 0.0,
      "MAX": 1.0,
      "DEFAULT": 0.3,
      "UNIT": "percent",
      "DESCRIPTION": "Lighter than this, a pixel is opaque; transparent when inverted. Between the two, it fades."
    },
    {
      "NAME": "invert",
      "TYPE": "bool",
      "LABEL": "Options/Invert",
      "DEFAULT": false,
      "DESCRIPTION": "Removes the light parts instead of the dark ones."
    },
    {
      "NAME": "channel",
      "TYPE": "long",
      "LABEL": "Options/Channel",
      "VALUES": [0, 1, 2, 3, 4],
      "LABELS": ["Luminance", "Red", "Green", "Blue", "Maximum"],
      "DEFAULT": 0,
      "DESCRIPTION": "What is compared with the thresholds: the brightness seen by the eye, one channel, or the strongest of the three."
    }
  ],
  "GROUPS": [
    { "LABEL": "Options", "COLLAPSED": true }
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

void main() {
  vec4 color = IMG_THIS_PIXEL(inputImage);
  float value = channelOf(color.rgb);
  // A high threshold at or below the low one gives a sharp edge at the low one.
  float kept = high_threshold > low_threshold ? smoothstep(low_threshold, high_threshold, value)
                                              : step(low_threshold, value);
  if (invert)
    kept = 1.0 - kept;
  gl_FragColor = vec4(color.rgb, color.a * kept);
}
