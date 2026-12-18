/*{
  "ISFVSN": "2",
  "DESCRIPTION": "Lines of a colour on a background, along the borders and between columns and rows.",
  "CREDIT": "MapMap contributors, GNU GPL version 3 or later",
  "CATEGORIES": ["Generator"],
  "IMAGE_SHAPE": "rectangle",
  "INPUTS": [
    {
      "NAME": "columns",
      "TYPE": "long",
      "LABEL": "Columns",
      "MIN": 1,
      "SLIDER_MAX": 32,
      "DEFAULT": 4,
      "DESCRIPTION": "The number of columns between the lines."
    },
    {
      "NAME": "rows",
      "TYPE": "long",
      "LABEL": "Rows",
      "MIN": 1,
      "SLIDER_MAX": 32,
      "DEFAULT": 4,
      "DESCRIPTION": "The number of rows between the lines."
    },
    {
      "NAME": "thickness",
      "TYPE": "float",
      "LABEL": "Thickness",
      "MIN": 0.0,
      "SLIDER_MAX": 20.0,
      "DEFAULT": 1.0,
      "UNIT": "pixels",
      "DESCRIPTION": "The thickness of the lines."
    },
    {
      "NAME": "back_color",
      "TYPE": "color",
      "LABEL": "Back Color",
      "DEFAULT": [0.0, 0.0, 0.0, 1.0],
      "DESCRIPTION": "The colour between the lines."
    },
    {
      "NAME": "line_color",
      "TYPE": "color",
      "LABEL": "Line Color",
      "DEFAULT": [1.0, 1.0, 1.0, 1.0],
      "DESCRIPTION": "The colour of the lines."
    }
  ]
}*/

// Written in GLSL 1.20, which MapMap compiles on every platform, the Raspberry Pi included.

// Positions are counted from the top left. A line covers the pixels whose centre is within
// half a thickness of it, the lower edge excluded, so that a line one pixel thick covers
// exactly one pixel, the one after it. The lines of the borders are moved inside, to be
// seen whole.
bool onLine(float position, float cell, float size, float halfThickness, float count) {
  float nearest = clamp(floor(position / cell + 0.5), 0.0, count);
  float line = clamp(nearest * cell, halfThickness, size - halfThickness);
  float offset = position - line;
  return offset > -halfThickness && offset <= halfThickness;
}

void main() {
  vec2 position = vec2(isf_FragNormCoord.x, 1.0 - isf_FragNormCoord.y) * RENDERSIZE;
  vec2 cell = RENDERSIZE / vec2(float(columns), float(rows));
  float halfThickness = thickness * 0.5;
  bool line = onLine(position.x, cell.x, RENDERSIZE.x, halfThickness, float(columns)) ||
              onLine(position.y, cell.y, RENDERSIZE.y, halfThickness, float(rows));
  gl_FragColor = line ? line_color : back_color;
}
