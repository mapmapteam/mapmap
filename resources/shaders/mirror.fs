/*{
  "ISFVSN": "2",
  "DESCRIPTION": "Keeps one half of the image and shows its mirror image in place of the other, left and right, top and bottom, or both.",
  "CREDIT": "Based on Mirror by VIDVOX (ISF-Files, MIT License); MapMap contributors, GNU GPL version 3 or later. See CREDITS.md.",
  "CATEGORIES": ["Geometry"],
  "INPUTS": [
    {
      "NAME": "inputImage",
      "TYPE": "image"
    },
    {
      "NAME": "horizontal",
      "TYPE": "bool",
      "LABEL": "Horizontal",
      "DEFAULT": true,
      "DESCRIPTION": "Keeps the left half and shows its mirror image on the right, or the other way with From the Right."
    },
    {
      "NAME": "from_right",
      "TYPE": "bool",
      "LABEL": "From the Right",
      "DEFAULT": false,
      "DESCRIPTION": "Keeps the right half instead, and shows its mirror image on the left."
    },
    {
      "NAME": "vertical",
      "TYPE": "bool",
      "LABEL": "Vertical",
      "DEFAULT": false,
      "DESCRIPTION": "Keeps the top half and shows its mirror image at the bottom, or the other way with From the Bottom."
    },
    {
      "NAME": "from_bottom",
      "TYPE": "bool",
      "LABEL": "From the Bottom",
      "DEFAULT": false,
      "DESCRIPTION": "Keeps the bottom half instead, and shows its mirror image at the top."
    },
    {
      "NAME": "center",
      "TYPE": "point2D",
      "LABEL": "Center",
      "MIN": [0.0, 0.0],
      "MAX": [1.0, 1.0],
      "DEFAULT": [0.5, 0.5],
      "DESCRIPTION": "Where the mirrors cross, from the top left corner (0, 0) to the bottom right corner (1, 1)."
    },
    {
      "NAME": "angle",
      "TYPE": "float",
      "LABEL": "Options/Angle",
      "MIN": -180.0,
      "MAX": 180.0,
      "DEFAULT": 0.0,
      "STEP": 1.0,
      "UNIT": "degrees",
      "DESCRIPTION": "Turns the mirrors around their centre, clockwise."
    }
  ],
  "GROUPS": [
    { "LABEL": "Options", "COLLAPSED": true }
  ]
}*/

// An effect: MapMap gives it the image of a source or of a layer (see docs/extensions/isf.md).
// Written in GLSL 1.20, which MapMap compiles on every platform, the Raspberry Pi included.
//
// Based on Mirror by VIDVOX (ISF-Files, MIT License, see CREDITS.md), which folds the right half
// onto the left and the bottom half onto the top. The centre counted from the top left, the
// halves kept, the angle of the mirrors and the mirrored reading beyond the edges are by the
// MapMap contributors. On a layer, everything stays inside the part of the image the layer shows.

// The distance from the edge at which the image is read, in pixels of the copy of the image the
// graphics card reads: one pixel, because it mixes that copy with the next smaller one, whose
// pixels are twice as large, and half of one of them must stay inside the edge.
const float EDGE_MARGIN = 1.0;

// A point turned by an angle, clockwise when y goes down.
vec2 turned(vec2 point, float turn) {
  float c = cos(turn);
  float s = sin(turn);
  return vec2(c * point.x - s * point.y, s * point.x + c * point.y);
}

// A position from (0, 0) to (1, 1), folded back as in a mirror when it goes beyond, and kept
// from the edges by EDGE_MARGIN pixels of the copy of the image the graphics card reads there.
// Where the image is shrunk, it reads a smaller, smoothed copy, whose pixels are larger: by how
// many pixels of the image the position moves from one pixel drawn to the next, measured before
// the fold, which would hide it where two neighbouring pixels fall on either side of the mirror.
vec2 foldedInside(vec2 position) {
  vec2 folded = 1.0 - abs(1.0 - mod(position, 2.0));
  vec2 pixels = position * RENDERSIZE;
  float shrink = max(1.0, max(length(dFdx(pixels)), length(dFdy(pixels))));
  vec2 margin = EDGE_MARGIN * shrink / RENDERSIZE;
  return clamp(folded, margin, 1.0 - margin);
}

void main() {
  // In pixels from the centre, counted from the top left, in the directions of the mirrors, so
  // that turned mirrors do not stretch the image when it is not square.
  vec2 point = vec2(isf_FragNormCoord.x, 1.0 - isf_FragNormCoord.y);
  float turn = radians(angle);
  vec2 local = turned((point - center) * RENDERSIZE, -turn);

  // The side kept: left or top, where the coordinates are negative, or the other.
  if (horizontal)
    local.x = (from_right ? 1.0 : -1.0) * abs(local.x);
  if (vertical)
    local.y = (from_bottom ? 1.0 : -1.0) * abs(local.y);

  vec2 read = foldedInside(center + turned(local, turn) / RENDERSIZE);
  gl_FragColor = IMG_NORM_PIXEL(inputImage, vec2(read.x, 1.0 - read.y));
}
