/*{
  "ISFVSN": "2",
  "DESCRIPTION": "Repeats a slice of the image around a centre, each copy beside its mirror image, as in a kaleidoscope.",
  "CREDIT": "Based on Kaleidoscope by VIDVOX (ISF-Files, MIT License); MapMap contributors, GNU GPL version 3 or later. See CREDITS.md.",
  "CATEGORIES": ["Geometry"],
  "INPUTS": [
    {
      "NAME": "inputImage",
      "TYPE": "image"
    },
    {
      "NAME": "segments",
      "TYPE": "long",
      "LABEL": "Segments",
      "MIN": 2,
      "MAX": 32,
      "SLIDER_MAX": 16,
      "DEFAULT": 6,
      "DESCRIPTION": "The number of copies around the centre. Each is a slice of the image beside its mirror image, so that they meet without a seam."
    },
    {
      "NAME": "center",
      "TYPE": "point2D",
      "LABEL": "Center",
      "MIN": [0.0, 0.0],
      "MAX": [1.0, 1.0],
      "DEFAULT": [0.5, 0.5],
      "DESCRIPTION": "The centre of the kaleidoscope, from the top left corner (0, 0) to the bottom right corner (1, 1)."
    },
    {
      "NAME": "sample_rotation",
      "TYPE": "float",
      "LABEL": "Options/Sample Rotation",
      "MIN": -180.0,
      "MAX": 180.0,
      "DEFAULT": 0.0,
      "STEP": 1.0,
      "UNIT": "degrees",
      "DESCRIPTION": "Turns the slice taken from the image around the centre, clockwise, to show another part of it."
    },
    {
      "NAME": "rotation",
      "TYPE": "float",
      "LABEL": "Options/Rotation",
      "MIN": -180.0,
      "MAX": 180.0,
      "DEFAULT": 0.0,
      "STEP": 1.0,
      "UNIT": "degrees",
      "DESCRIPTION": "Turns the whole kaleidoscope around its centre, clockwise."
    },
    {
      "NAME": "zoom",
      "TYPE": "float",
      "LABEL": "Options/Zoom",
      "MIN": 0.1,
      "MAX": 10.0,
      "SLIDER_MAX": 4.0,
      "DEFAULT": 1.0,
      "UNIT": "percent",
      "DESCRIPTION": "Enlarges the slices above 100 %, or makes them smaller below. Beyond the edges, the image is read again in a mirror."
    }
  ],
  "GROUPS": [
    { "LABEL": "Options", "COLLAPSED": true }
  ]
}*/

// An effect: MapMap gives it the image of a source or of a layer (see docs/extensions/isf.md).
// Written in GLSL 1.20, which MapMap compiles on every platform, the Raspberry Pi included.
//
// Based on Kaleidoscope by VIDVOX (ISF-Files, MIT License, see CREDITS.md): the angle around
// the centre is folded into one segment, then into one half of it by a mirror, so that any
// number of segments meets without a seam. The centre counted from the top left, the turns of
// the result, the zoom and the mirrored reading beyond the edges are by the MapMap contributors.
// On a layer, everything stays inside the part of the image the layer shows.

const float TWO_PI = 6.28318530718;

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
// from the edges by EDGE_MARGIN pixels of the copy of the image the graphics card reads there. Where
// the image is shrunk, it reads a smaller, smoothed copy, whose pixels are larger: by how many
// pixels of the image the position moves from one pixel drawn to the next, measured before the
// fold, which would hide it where two neighbouring pixels fall on either side of the mirror.
vec2 foldedInside(vec2 position) {
  vec2 folded = 1.0 - abs(1.0 - mod(position, 2.0));
  vec2 pixels = position * RENDERSIZE;
  float shrink = max(1.0, max(length(dFdx(pixels)), length(dFdy(pixels))));
  vec2 margin = EDGE_MARGIN * shrink / RENDERSIZE;
  return clamp(folded, margin, 1.0 - margin);
}

void main() {
  // In pixels from the centre, counted from the top left, so that the slices are not
  // stretched when the image is not square.
  vec2 point = vec2(isf_FragNormCoord.x, 1.0 - isf_FragNormCoord.y);
  vec2 offset = turned((point - center) * RENDERSIZE, -radians(rotation)) / zoom;

  // The angle folded into one segment, then into its first half.
  float segment = TWO_PI / float(segments);
  float angle = atan(offset.y, offset.x);
  angle = abs(mod(angle, segment) - 0.5 * segment);
  angle += radians(sample_rotation);

  vec2 read = center + length(offset) * vec2(cos(angle), sin(angle)) / RENDERSIZE;
  read = foldedInside(read);
  gl_FragColor = IMG_NORM_PIXEL(inputImage, vec2(read.x, 1.0 - read.y));
}
