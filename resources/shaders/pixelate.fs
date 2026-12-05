/*{
  "ISFVSN": "2",
  "DESCRIPTION": "Turns the image into large blocks of one colour each.",
  "CREDIT": "Based on Pixellate by VIDVOX (ISF-Files, MIT License); MapMap contributors, GNU GPL version 3 or later. See CREDITS.md.",
  "CATEGORIES": ["Stylize"],
  "INPUTS": [
    {
      "NAME": "inputImage",
      "TYPE": "image"
    },
    {
      "NAME": "columns",
      "TYPE": "long",
      "LABEL": "Columns",
      "MIN": 1,
      "MAX": 512,
      "SLIDER_MAX": 128,
      "DEFAULT": 32,
      "DESCRIPTION": "The number of blocks across the width of the image: fewer, larger blocks."
    },
    {
      "NAME": "block_shape",
      "TYPE": "long",
      "LABEL": "Options/Shape",
      "VALUES": [0, 1, 2],
      "LABELS": ["Square", "Round", "Diamond"],
      "DEFAULT": 0,
      "DESCRIPTION": "The shape of each block; around a round block or a diamond, the gap colour shows."
    },
    {
      "NAME": "block_aspect",
      "TYPE": "float",
      "LABEL": "Options/Block Width",
      "MIN": 0.1,
      "MAX": 10.0,
      "SLIDER_MIN": 0.25,
      "SLIDER_MAX": 4.0,
      "DEFAULT": 1.0,
      "UNIT": "percent",
      "DESCRIPTION": "The width of a block as a share of its height: 100 % for squares, more for wide blocks, less for tall ones."
    },
    {
      "NAME": "gap",
      "TYPE": "float",
      "LABEL": "Options/Gap",
      "MIN": 0.0,
      "MAX": 1.0,
      "DEFAULT": 0.0,
      "UNIT": "percent",
      "DESCRIPTION": "The space between the blocks, as a share of a block."
    },
    {
      "NAME": "gap_color",
      "TYPE": "color",
      "LABEL": "Options/Gap Color",
      "DEFAULT": [0.0, 0.0, 0.0, 1.0],
      "DESCRIPTION": "The colour between the blocks; transparent lets what is behind show."
    }
  ],
  "GROUPS": [
    { "LABEL": "Options", "COLLAPSED": true }
  ]
}*/

// An effect: MapMap gives it the image of a source or of a layer (see docs/extensions/isf.md).
// Written in GLSL 1.20, which MapMap compiles on every platform, the Raspberry Pi included.
//
// Based on Pixellate by VIDVOX (ISF-Files, MIT License, see CREDITS.md), which gives each block
// one colour of the image. The count of blocks across the width, the single read at the centre
// of the block, the shapes, the gap and the vertical centring of the blocks are by the MapMap
// contributors. On a layer, everything stays inside the part of the image the layer shows.

// Values of block_shape.
const int SHAPE_ROUND = 1;
const int SHAPE_DIAMOND = 2;

// How far from a whole number of rows the rows that fit in the height may be, and still count as
// that whole number: the division that gives them is not exact.
const float ROW_TOLERANCE = 0.001;

// The distance from the edge at which the image is read, in pixels of the copy of the image the
// graphics card reads: one pixel, because it mixes that copy with the next smaller one, whose
// pixels are twice as large, and half of one of them must stay inside the edge.
const float EDGE_MARGIN = 1.0;

// The smallest change of the distance to the centre from one pixel drawn to the next, so that
// the smoothing of the edge never divides by zero.
const float MIN_CHANGE = 1e-6;

// Where the edge of a shape crosses a pixel drawn, half of the pixel is covered.
const float HALF_COVERED = 0.5;

// By how many pixels of the image a position moves from one pixel drawn to the next, at least
// one: where the image is shrunk, the graphics card reads a smaller, smoothed copy of it.
float shrinkOf(vec2 position) {
  vec2 pixels = position * RENDERSIZE;
  return max(1.0, max(length(dFdx(pixels)), length(dFdy(pixels))));
}

void main() {
  // The position drawn, counted from the top left.
  vec2 point = vec2(isf_FragNormCoord.x, 1.0 - isf_FragNormCoord.y);

  // The blocks, in pixels: as many as asked across the width; the rows that do not fit exactly
  // in the height are cut equally at the top and at the bottom.
  float blockWidth = RENDERSIZE.x / float(columns);
  vec2 block = vec2(blockWidth, blockWidth / block_aspect);
  float rows = RENDERSIZE.y / block.y;
  vec2 shift = vec2(0.0, 0.5 * (ceil(rows - ROW_TOLERANCE) - rows));
  vec2 grid = point * RENDERSIZE / block + shift;
  vec2 cell = floor(grid);

  // The colour of the block, read at its centre, kept inside the image.
  vec2 center = (cell + 0.5 - shift) * block / RENDERSIZE;
  vec2 margin = EDGE_MARGIN * shrinkOf(point) / RENDERSIZE;
  center = clamp(center, margin, 1.0 - margin);
  vec4 color = IMG_NORM_PIXEL_SEAMLESS(inputImage, vec2(center.x, 1.0 - center.y), isf_FragNormCoord);

  // How far the pixel is from the centre of its block, 1 on the edge of its shape when there is
  // no gap; the edge of the shape is smoothed over one pixel drawn.
  vec2 local = 2.0 * (grid - cell) - 1.0;
  float distanceToCenter = max(abs(local.x), abs(local.y));
  if (block_shape == SHAPE_ROUND)
    distanceToCenter = length(local);
  else if (block_shape == SHAPE_DIAMOND)
    distanceToCenter = abs(local.x) + abs(local.y);
  float edge = 1.0 - gap;
  float covered = clamp((edge - distanceToCenter) / max(fwidth(distanceToCenter), MIN_CHANGE) + HALF_COVERED, 0.0, 1.0);
  // Square blocks without a gap touch each other: nothing shows between them.
  if (block_shape != SHAPE_ROUND && block_shape != SHAPE_DIAMOND && gap <= 0.0)
    covered = 1.0;
  gl_FragColor = mix(gap_color, color, covered);
}
