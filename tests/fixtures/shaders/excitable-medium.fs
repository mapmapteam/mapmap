/*{
  "DESCRIPTION": "An excitable medium of Greenberg and Hastings, for the tests of MapMap: a cell at rest is excited by an excited neighbour, then rests for a while before it can be excited again. A broken front at the start turns into a spiral. Its states are distinct: they are shown without a crossfade.",
  "CREDIT": "MapMap contributors, GNU GPL version 3 or later; after J. M. Greenberg and S. P. Hastings, Spatial patterns for discrete models of diffusion in excitable media, SIAM Journal on Applied Mathematics, 1978",
  "ISFVSN": "2",
  "PASSES": [ { "TARGET": "cells", "PERSISTENT": true, "WIDTH": 64, "HEIGHT": 64, "GL_TEXTURE_WRAP": "REPEAT" }, { } ],
  "SIMULATION": { "RATE": 15, "BLEND": false }
}*/

// The states: 0 at rest, 1 excited, then refractory up to STATES - 1.
const float STATES = 4.0;

float stateAt(vec2 p) {
  return floor(IMG_NORM_PIXEL(cells, p).r * STATES + 0.5);
}

void main() {
  vec2 p = isf_FragNormCoord;
  if (PASSINDEX == 0) {
    float state;
    if (FRAMEINDEX == 0) {
      // A front from the middle to the top, refractory on its left: it can only turn.
      vec2 cell = floor(p * IMG_SIZE(cells));
      float middle = floor(IMG_SIZE(cells).x / 2.0);
      state = cell.y >= middle && cell.x == middle ? 1.0 : (cell.y >= middle && cell.x == middle - 1.0 ? 2.0 : 0.0);
    } else {
      vec2 pixel = 1.0 / IMG_SIZE(cells);
      state = stateAt(p);
      if (state > 0.0)
        state = mod(state + 1.0, STATES);
      else {
        bool excitedNeighbour = false;
        for (int dx = -1; dx <= 1; dx++)
          for (int dy = -1; dy <= 1; dy++)
            if ((dx != 0 || dy != 0) && stateAt(p + vec2(float(dx), float(dy)) * pixel) == 1.0)
              excitedNeighbour = true;
        state = excitedNeighbour ? 1.0 : 0.0;
      }
    }
    gl_FragColor = vec4(state / STATES, 0.0, 0.0, 1.0);
  } else {
    // Rest black, excited white, refractory in shades of red.
    float state = stateAt(p);
    if (state == 0.0)
      gl_FragColor = vec4(0.0, 0.0, 0.0, 1.0);
    else if (state == 1.0)
      gl_FragColor = vec4(1.0);
    else
      gl_FragColor = vec4((STATES - state) / (STATES - 1.0), 0.0, 0.0, 1.0);
  }
}
