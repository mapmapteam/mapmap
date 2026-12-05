/*{
  "ISFVSN": "2",
  "DESCRIPTION": "Moves, scales and turns the image, and repeats it in tiles.",
  "CREDIT": "Based on Zoom, Rotate and Quad Tile by VIDVOX (ISF-Files, MIT License); MapMap contributors, GNU GPL version 3 or later. See CREDITS.md.",
  "CATEGORIES": ["Geometry"],
  "INPUTS": [
    {
      "NAME": "inputImage",
      "TYPE": "image"
    },
    {
      "NAME": "position",
      "TYPE": "point2D",
      "LABEL": "Position",
      "MIN": [0.0, 0.0],
      "MAX": [1.0, 1.0],
      "DEFAULT": [0.5, 0.5],
      "DESCRIPTION": "Where the pivot of the image goes, from the top left corner (0, 0) to the bottom right corner (1, 1)."
    },
    {
      "NAME": "scale",
      "TYPE": "float",
      "LABEL": "Scale",
      "MIN": 0.01,
      "MAX": 10.0,
      "SLIDER_MAX": 4.0,
      "DEFAULT": 1.0,
      "UNIT": "percent",
      "DESCRIPTION": "The size of the image: 100 % as it is, smaller below, larger above."
    },
    {
      "NAME": "rotation",
      "TYPE": "float",
      "LABEL": "Rotation",
      "MIN": -180.0,
      "MAX": 180.0,
      "DEFAULT": 0.0,
      "STEP": 1.0,
      "UNIT": "degrees",
      "DESCRIPTION": "Turns the image around its pivot, clockwise."
    },
    {
      "NAME": "columns",
      "TYPE": "long",
      "LABEL": "Tiling/Columns",
      "MIN": 1,
      "MAX": 64,
      "SLIDER_MAX": 16,
      "DEFAULT": 1,
      "DESCRIPTION": "The number of copies of the image side by side, each narrower."
    },
    {
      "NAME": "rows",
      "TYPE": "long",
      "LABEL": "Tiling/Rows",
      "MIN": 1,
      "MAX": 64,
      "SLIDER_MAX": 16,
      "DEFAULT": 1,
      "DESCRIPTION": "The number of copies of the image one above the other, each lower."
    },
    {
      "NAME": "mirror_tiles",
      "TYPE": "bool",
      "LABEL": "Tiling/Mirror Tiles",
      "DEFAULT": false,
      "DESCRIPTION": "Shows every other tile in a mirror, so that the tiles meet without a seam."
    },
    {
      "NAME": "row_offset",
      "TYPE": "float",
      "LABEL": "Tiling/Row Offset",
      "MIN": 0.0,
      "MAX": 1.0,
      "DEFAULT": 0.0,
      "UNIT": "percent",
      "DESCRIPTION": "Slides every other row sideways by this share of a tile, as bricks in a wall."
    },
    {
      "NAME": "skew",
      "TYPE": "float",
      "LABEL": "Tiling/Skew",
      "MIN": -1.0,
      "MAX": 1.0,
      "DEFAULT": 0.0,
      "UNIT": "percent",
      "DESCRIPTION": "Slants the tiles: one tile lower, they are slid sideways by this share of a tile."
    },
    {
      "NAME": "pivot",
      "TYPE": "point2D",
      "LABEL": "Options/Pivot",
      "MIN": [0.0, 0.0],
      "MAX": [1.0, 1.0],
      "DEFAULT": [0.5, 0.5],
      "DESCRIPTION": "The point of the image that stays at its position and around which it turns and scales, from its top left corner (0, 0) to its bottom right corner (1, 1)."
    },
    {
      "NAME": "stretch_x",
      "TYPE": "float",
      "LABEL": "Options/Width",
      "MIN": 0.01,
      "MAX": 10.0,
      "SLIDER_MAX": 4.0,
      "DEFAULT": 1.0,
      "UNIT": "percent",
      "DESCRIPTION": "Stretches the image across, after the scale: 100 % keeps its proportions."
    },
    {
      "NAME": "stretch_y",
      "TYPE": "float",
      "LABEL": "Options/Height",
      "MIN": 0.01,
      "MAX": 10.0,
      "SLIDER_MAX": 4.0,
      "DEFAULT": 1.0,
      "UNIT": "percent",
      "DESCRIPTION": "Stretches the image up and down, after the scale: 100 % keeps its proportions."
    },
    {
      "NAME": "outside",
      "TYPE": "long",
      "LABEL": "Options/Outside",
      "VALUES": [0, 1, 2, 3],
      "LABELS": ["Nothing", "Edge", "Repeat", "Mirror"],
      "DEFAULT": 0,
      "DESCRIPTION": "What is seen beyond the edges of the image: nothing, which lets what is behind show, its edge drawn out, the image repeated, or repeated in a mirror."
    }
  ],
  "GROUPS": [
    { "LABEL": "Tiling", "COLLAPSED": true },
    { "LABEL": "Options", "COLLAPSED": true }
  ]
}*/

// An effect: MapMap gives it the image of a source or of a layer (see docs/extensions/isf.md).
// Written in GLSL 1.20, which MapMap compiles on every platform, the Raspberry Pi included.
//
// Based on Zoom and Rotate by VIDVOX, which scale and turn the image around a point, and on
// Quad Tile by VIDVOX, which repeats it in tiles, every other one in a mirror (ISF-Files, MIT
// License, see CREDITS.md). The order of the steps, the pivot, the stretch, the row offset, the
// skew and the choice of what is seen beyond the edges are by the MapMap contributors. On a
// layer, everything stays inside the part of the image the layer shows.

// Values of outside.
const int OUTSIDE_EDGE = 1;
const int OUTSIDE_REPEAT = 2;
const int OUTSIDE_MIRROR = 3;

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

// By how many pixels of the image a position moves from one pixel drawn to the next, at least
// one: where the image is shrunk, the graphics card reads a smaller, smoothed copy of it.
float shrinkOf(vec2 position) {
  vec2 pixels = position * RENDERSIZE;
  return max(1.0, max(length(dFdx(pixels)), length(dFdy(pixels))));
}

void main() {
  // From the position drawn, counted from the top left, back to the position in the tiled
  // image: the steps undone in the reverse order, in pixels so that a turn does not stretch an
  // image that is not square.
  vec2 point = vec2(isf_FragNormCoord.x, 1.0 - isf_FragNormCoord.y);
  vec2 offset = turned((point - position) * RENDERSIZE, -radians(rotation));
  vec2 unfolded = pivot + offset / (scale * vec2(stretch_x, stretch_y)) / RENDERSIZE;

  // Beyond the edges of the tiled image.
  vec2 tiled = unfolded;
  bool inside = true;
  if (outside == OUTSIDE_EDGE)
    tiled = clamp(tiled, 0.0, 1.0);
  else if (outside == OUTSIDE_REPEAT)
    tiled = fract(tiled);
  else if (outside == OUTSIDE_MIRROR)
    tiled = 1.0 - abs(1.0 - mod(tiled, 2.0));
  else
    inside = tiled.x >= 0.0 && tiled.y >= 0.0 && tiled.x <= 1.0 && tiled.y <= 1.0;

  // The tiles, counted from the top left: slanted by the skew, every other row slid, every
  // other tile in a mirror.
  vec2 tileCount = vec2(float(columns), float(rows));
  vec2 grid = tiled * tileCount;
  float row = floor(grid.y);
  grid.x += skew * grid.y + row_offset * mod(row, 2.0);
  vec2 cell = floor(grid);
  vec2 inTile = grid - cell;
  if (mirror_tiles)
    inTile = mix(inTile, 1.0 - inTile, mod(cell, 2.0));

  // The same position in the tiles, without the jumps from one tile to the next or beyond the
  // edges: it says how large the pixels drawn are on the image, so that the graphics card reads
  // the copy of the image they call for even where the position jumps, without a seam.
  vec2 continuous = unfolded * tileCount;
  continuous.x += skew * continuous.y;

  // Kept from the edges of the image by the copy the graphics card reads there. Read on every
  // pixel, outside included, so that each pixel can compare its position with its neighbours'.
  vec2 margin = EDGE_MARGIN * shrinkOf(continuous) / RENDERSIZE;
  vec2 read = clamp(inTile, margin, 1.0 - margin);
  vec4 color = IMG_NORM_PIXEL_SEAMLESS(inputImage, vec2(read.x, 1.0 - read.y), vec2(continuous.x, -continuous.y));
  gl_FragColor = inside ? color : vec4(0.0);
}
