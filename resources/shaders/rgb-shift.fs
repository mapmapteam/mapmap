/*{
  "ISFVSN": "2",
  "DESCRIPTION": "Moves the red, green and blue of the image apart, leaving coloured fringes along its edges.",
  "CREDIT": "Based on Chromatic Aberration by VIDVOX (ISF-Files, MIT License); MapMap contributors, GNU GPL version 3 or later. See CREDITS.md.",
  "CATEGORIES": ["Stylize"],
  "INPUTS": [
    {
      "NAME": "inputImage",
      "TYPE": "image"
    },
    {
      "NAME": "distance",
      "TYPE": "float",
      "LABEL": "Distance",
      "MIN": 0.0,
      "MAX": 0.5,
      "SLIDER_MAX": 0.05,
      "DEFAULT": 0.01,
      "UNIT": "percent",
      "DESCRIPTION": "How far the colours move apart, as a share of the height of the image."
    },
    {
      "NAME": "angle",
      "TYPE": "float",
      "LABEL": "Angle",
      "MIN": -180.0,
      "MAX": 180.0,
      "DEFAULT": 0.0,
      "STEP": 1.0,
      "UNIT": "degrees",
      "DESCRIPTION": "The direction in which the colours move: 0° to the right, turning clockwise."
    },
    {
      "NAME": "radial",
      "TYPE": "bool",
      "LABEL": "Radial",
      "DEFAULT": false,
      "DESCRIPTION": "Moves the colours away from the centre instead, more towards the edges, as through a lens; the angle is then left aside."
    },
    {
      "NAME": "red",
      "TYPE": "float",
      "LABEL": "Channels/Red",
      "MIN": -1.0,
      "MAX": 1.0,
      "DEFAULT": 1.0,
      "UNIT": "percent",
      "DESCRIPTION": "How far the red moves, as a share of the distance; below zero, the other way."
    },
    {
      "NAME": "green",
      "TYPE": "float",
      "LABEL": "Channels/Green",
      "MIN": -1.0,
      "MAX": 1.0,
      "DEFAULT": 0.0,
      "UNIT": "percent",
      "DESCRIPTION": "How far the green moves, as a share of the distance; below zero, the other way."
    },
    {
      "NAME": "blue",
      "TYPE": "float",
      "LABEL": "Channels/Blue",
      "MIN": -1.0,
      "MAX": 1.0,
      "DEFAULT": -1.0,
      "UNIT": "percent",
      "DESCRIPTION": "How far the blue moves, as a share of the distance; below zero, the other way."
    }
  ],
  "GROUPS": [
    { "LABEL": "Channels", "COLLAPSED": true }
  ]
}*/

// An effect: MapMap gives it the image of a source or of a layer (see docs/extensions/isf.md).
// Written in GLSL 1.20, which MapMap compiles on every platform, the Raspberry Pi included.
//
// Based on Chromatic Aberration by VIDVOX (ISF-Files, MIT License, see CREDITS.md), which reads
// the red, the green and the blue of the image at three places, moved apart from the centre. The
// move along an angle, the share of each channel and the choice of the radial move are by the
// MapMap contributors. On a layer, everything stays inside the part of the image the layer shows.

// In the radial move, how many times the distance a colour moves at the middle of the top edge,
// half the height of the image away from the centre: once.
const float RADIAL_SCALE = 2.0;

// The centre of the image, around which the radial move goes.
const vec2 CENTER = vec2(0.5, 0.5);

// The colour of the image at a position counted from the top left; transparent beyond its
// edges, so that a layer reads nothing outside the part it shows.
vec4 colorAt(vec2 position) {
  if (position.x < 0.0 || position.y < 0.0 || position.x > 1.0 || position.y > 1.0)
    return vec4(0.0);
  return IMG_NORM_PIXEL(inputImage, vec2(position.x, 1.0 - position.y));
}

void main() {
  // The position drawn, counted from the top left.
  vec2 point = vec2(isf_FragNormCoord.x, 1.0 - isf_FragNormCoord.y);

  // The move of a whole channel, as a position: along the angle, in pixels of the height so
  // that it keeps its length whatever the proportions of the image, or away from the centre.
  vec2 move = vec2(cos(radians(angle)), sin(radians(angle))) * distance * RENDERSIZE.y / RENDERSIZE;
  if (radial)
    move = (point - CENTER) * RADIAL_SCALE * distance;

  // A channel moved by a share of the move shows what was that far behind it.
  vec4 redColor = colorAt(point - red * move);
  vec4 greenColor = colorAt(point - green * move);
  vec4 blueColor = colorAt(point - blue * move);
  float alpha = max(redColor.a, max(greenColor.a, blueColor.a));
  gl_FragColor = vec4(redColor.r, greenColor.g, blueColor.b, alpha);
}
