/*{
  "ISFVSN": "2",
  "DESCRIPTION": "Changes the brightness, the contrast, the saturation and the hue of the image.",
  "CREDIT": "MapMap contributors, GNU GPL version 3 or later",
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
    }
  ]
}*/

// An effect: MapMap gives it the image of a source or of a layer (see docs/extensions/isf.md).
// Written in GLSL 1.20, which MapMap compiles on every platform, the Raspberry Pi included.

// Weights of red, green and blue in the brightness seen by the eye (ITU-R BT.709).
const vec3 LUMA_WEIGHTS = vec3(0.2126, 0.7152, 0.0722);

// The grey axis of the colour cube, of length 1, around which the hue turns.
const vec3 GREY_AXIS = vec3(0.57735027);

// Middle grey, which the contrast keeps.
const float MIDDLE_GREY = 0.5;

const float DEGREES_TO_RADIANS = 0.017453293;

void main() {
  vec4 color = IMG_THIS_PIXEL(inputImage);
  vec3 rgb = color.rgb + brightness;
  rgb = (rgb - MIDDLE_GREY) * contrast + MIDDLE_GREY;
  rgb = mix(vec3(dot(rgb, LUMA_WEIGHTS)), rgb, saturation);

  // Rotation around the grey axis (Rodrigues' formula).
  float angle = hue * DEGREES_TO_RADIANS;
  float c = cos(angle);
  rgb = rgb * c + cross(GREY_AXIS, rgb) * sin(angle) + GREY_AXIS * dot(GREY_AXIS, rgb) * (1.0 - c);

  gl_FragColor = vec4(clamp(rgb, 0.0, 1.0), color.a);
}
