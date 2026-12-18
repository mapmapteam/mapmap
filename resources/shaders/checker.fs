/*{
  "ISFVSN": "2",
  "DESCRIPTION": "A checkerboard of two colours; the square at the top left has the front colour.",
  "CREDIT": "MapMap contributors, GNU GPL version 3 or later",
  "CATEGORIES": ["Generator"],
  "IMAGE_SHAPE": "rectangle",
  "INPUTS": [
    {
      "NAME": "count",
      "TYPE": "long",
      "LABEL": "Count",
      "MIN": 1,
      "SLIDER_MAX": 32,
      "DEFAULT": 4,
      "DESCRIPTION": "The number of squares on each side."
    },
    {
      "NAME": "back_color",
      "TYPE": "color",
      "LABEL": "Back Color",
      "DEFAULT": [0.0, 0.0, 0.0, 1.0],
      "DESCRIPTION": "The colour of every other square."
    },
    {
      "NAME": "front_color",
      "TYPE": "color",
      "LABEL": "Front Color",
      "DEFAULT": [1.0, 1.0, 1.0, 1.0],
      "DESCRIPTION": "The colour of the square at the top left, and of every other square."
    }
  ]
}*/

// Written in GLSL 1.20, which MapMap compiles on every platform, the Raspberry Pi included.

void main() {
  float column = floor(isf_FragNormCoord.x * float(count));
  float row = floor((1.0 - isf_FragNormCoord.y) * float(count));
  gl_FragColor = (mod(column + row, 2.0) < 1.0) ? front_color : back_color;
}
