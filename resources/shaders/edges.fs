/*{
  "ISFVSN": "2",
  "DESCRIPTION": "Draws the outlines of the image: lines where its brightness changes.",
  "CREDIT": "Based on Edges by VIDVOX (ISF-Files, MIT License); MapMap contributors, GNU GPL version 3 or later. See CREDITS.md.",
  "CATEGORIES": ["Stylize"],
  "INPUTS": [
    {
      "NAME": "inputImage",
      "TYPE": "image"
    },
    {
      "NAME": "strength",
      "TYPE": "float",
      "LABEL": "Strength",
      "MIN": 0.0,
      "MAX": 10.0,
      "SLIDER_MAX": 4.0,
      "DEFAULT": 1.0,
      "UNIT": "percent",
      "DESCRIPTION": "How bright the lines are: above 100 %, faint outlines show too."
    },
    {
      "NAME": "thickness",
      "TYPE": "float",
      "LABEL": "Options/Thickness",
      "MIN": 0.0,
      "MAX": 0.05,
      "SLIDER_MAX": 0.01,
      "DEFAULT": 0.0025,
      "UNIT": "percent",
      "DESCRIPTION": "The thickness of the lines, as a share of the height of the image; never thinner than a pixel."
    },
    {
      "NAME": "threshold",
      "TYPE": "float",
      "LABEL": "Options/Threshold",
      "MIN": 0.0,
      "MAX": 0.9,
      "DEFAULT": 0.05,
      "UNIT": "percent",
      "DESCRIPTION": "The changes of brightness below this one draw no line, which hides the grain of a video."
    },
    {
      "NAME": "line_from",
      "TYPE": "long",
      "LABEL": "Options/Line From",
      "VALUES": [0, 1],
      "LABELS": ["Color", "Image"],
      "DEFAULT": 0,
      "DESCRIPTION": "The colour of the lines: the line colour, or the colour of the image under them."
    },
    {
      "NAME": "line_color",
      "TYPE": "color",
      "LABEL": "Options/Line Color",
      "DEFAULT": [1.0, 1.0, 1.0, 1.0],
      "DESCRIPTION": "The colour of the lines, when they take it from the line colour."
    },
    {
      "NAME": "background",
      "TYPE": "long",
      "LABEL": "Options/Background",
      "VALUES": [0, 1, 2],
      "LABELS": ["Black", "Image", "Transparent"],
      "DEFAULT": 0,
      "DESCRIPTION": "What is seen between the lines: black, the image, or nothing, which lets what is behind show."
    }
  ],
  "GROUPS": [
    { "LABEL": "Options", "COLLAPSED": true }
  ]
}*/

// An effect: MapMap gives it the image of a source or of a layer (see docs/extensions/isf.md).
// Written in GLSL 1.20, which MapMap compiles on every platform, the Raspberry Pi included.
//
// Based on Edges by VIDVOX (ISF-Files, MIT License, see CREDITS.md), which finds the changes of
// brightness with the Sobel filter, from the eight pixels around each pixel. Reading them at the
// thickness asked, without a vertex shader, the threshold that keeps the full brightness of the
// lines, the colour of the lines and the background are by the MapMap contributors. On a layer,
// everything stays inside the part of the image the layer shows.

// Values of line_from and of background.
const int LINE_FROM_IMAGE = 1;
const int BACKGROUND_IMAGE = 1;
const int BACKGROUND_TRANSPARENT = 2;

// The share of red, green and blue in the brightness (Rec. 709).
const vec3 LUMINANCE = vec3(0.2126, 0.7152, 0.0722);

// The largest result of the Sobel filter along one direction, from black to white: 1 + 2 + 1.
const float SOBEL_SCALE = 4.0;

// The weight of the neighbour straight across in the Sobel filter; those in a corner weigh 1.
const float SOBEL_SIDE = 2.0;

// The thinnest line, in pixels of the image.
const float MIN_THICKNESS = 1.0;

// Below this alpha, a colour mixed from the line and the background is taken as transparent.
const float MIN_ALPHA = 1e-4;

// The distance from the edge at which the image is read, in pixels of the copy of the image the
// graphics card reads: one pixel, because it mixes that copy with the next smaller one, whose
// pixels are twice as large, and half of one of them must stay inside the edge.
const float EDGE_MARGIN = 1.0;

// By how many pixels of the image a position moves from one pixel drawn to the next, at least
// one: where the image is shrunk, the graphics card reads a smaller, smoothed copy of it.
float shrinkOf(vec2 position) {
  vec2 pixels = position * RENDERSIZE;
  return max(1.0, max(length(dFdx(pixels)), length(dFdy(pixels))));
}

// The brightness of the image at a position counted from the top left, kept inside the image so
// that its edges draw no line; a transparent part counts as dark.
float brightnessAt(vec2 position, vec2 margin) {
  vec2 inside = clamp(position, margin, 1.0 - margin);
  vec4 color = IMG_NORM_PIXEL(inputImage, vec2(inside.x, 1.0 - inside.y));
  return dot(color.rgb, LUMINANCE) * color.a;
}

void main() {
  // The position drawn, counted from the top left, and the distance to the neighbours read.
  vec2 point = vec2(isf_FragNormCoord.x, 1.0 - isf_FragNormCoord.y);
  vec2 reach = vec2(max(MIN_THICKNESS, thickness * RENDERSIZE.y)) / RENDERSIZE;
  vec2 margin = EDGE_MARGIN * shrinkOf(point) / RENDERSIZE;

  // The Sobel filter: how the brightness changes across and down.
  float topLeft = brightnessAt(point + vec2(-reach.x, -reach.y), margin);
  float top = brightnessAt(point + vec2(0.0, -reach.y), margin);
  float topRight = brightnessAt(point + vec2(reach.x, -reach.y), margin);
  float left = brightnessAt(point + vec2(-reach.x, 0.0), margin);
  float right = brightnessAt(point + vec2(reach.x, 0.0), margin);
  float bottomLeft = brightnessAt(point + vec2(-reach.x, reach.y), margin);
  float bottom = brightnessAt(point + vec2(0.0, reach.y), margin);
  float bottomRight = brightnessAt(point + vec2(reach.x, reach.y), margin);
  float across = (topRight + SOBEL_SIDE * right + bottomRight) - (topLeft + SOBEL_SIDE * left + bottomLeft);
  float down = (bottomLeft + SOBEL_SIDE * bottom + bottomRight) - (topLeft + SOBEL_SIDE * top + topRight);
  float change = length(vec2(across, down)) / SOBEL_SCALE;

  // Above the threshold, the line grows to its full brightness at the largest change.
  float line = clamp(strength * (change - threshold) / (1.0 - threshold), 0.0, 1.0);

  // The image under the pixel is read only when the line or the background shows it.
  vec4 under = vec4(0.0);
  if (line_from == LINE_FROM_IMAGE || background == BACKGROUND_IMAGE)
    under = IMG_NORM_PIXEL(inputImage, vec2(point.x, 1.0 - point.y));
  vec4 lineColor = line_from == LINE_FROM_IMAGE ? under : line_color;
  vec4 behind = vec4(0.0, 0.0, 0.0, 1.0);
  if (background == BACKGROUND_IMAGE)
    behind = under;
  else if (background == BACKGROUND_TRANSPARENT)
    behind = vec4(0.0);

  // The line over the background, each colour weighed by its alpha.
  float alpha = mix(behind.a, lineColor.a, line);
  vec3 weighed = mix(behind.rgb * behind.a, lineColor.rgb * lineColor.a, line);
  gl_FragColor = alpha > MIN_ALPHA ? vec4(weighed / alpha, alpha) : vec4(0.0);
}
