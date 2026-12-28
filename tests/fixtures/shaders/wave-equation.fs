/*{
  "DESCRIPTION": "A drop falls in the middle of still water and its waves spread, for the tests of MapMap: the height is kept in red, the height of the generation before in green.",
  "CREDIT": "MapMap contributors, GNU GPL version 3 or later",
  "ISFVSN": "2",
  "PASSES": [ { "TARGET": "water", "PERSISTENT": true, "FLOAT": true, "WIDTH": 128, "HEIGHT": 128 }, { } ],
  "SIMULATION": { "RATE": 60 }
}*/

// The square of the speed of the waves, in pixels per generation: below 0.5, the
// calculation stays stable.
const float SPEED_SQUARED = 0.25;
// The part of the motion kept at each generation.
const float DAMPING = 0.998;
// Height and width of the drop.
const float DROP_HEIGHT = 0.5;
const float DROP_RADIUS = 0.05;

void main() {
  if (PASSINDEX == 0) {
    vec2 p = isf_FragNormCoord;
    if (FRAMEINDEX == 0) {
      float h = DROP_HEIGHT * exp(-dot(p - 0.5, p - 0.5) / (DROP_RADIUS * DROP_RADIUS));
      gl_FragColor = vec4(h, h, 0.0, 1.0);
      return;
    }
    vec2 pixel = 1.0 / IMG_SIZE(water);
    vec2 here = IMG_NORM_PIXEL(water, p).rg;
    float around = IMG_NORM_PIXEL(water, p + vec2(pixel.x, 0.0)).r + IMG_NORM_PIXEL(water, p - vec2(pixel.x, 0.0)).r
                 + IMG_NORM_PIXEL(water, p + vec2(0.0, pixel.y)).r + IMG_NORM_PIXEL(water, p - vec2(0.0, pixel.y)).r;
    float next = (2.0 * here.r - here.g + SPEED_SQUARED * (around - 4.0 * here.r)) * DAMPING;
    gl_FragColor = vec4(next, here.r, 0.0, 1.0);
  } else {
    // Still water is grey; a crest lighter, a trough darker: a height of 1 would be white.
    float h = IMG_NORM_PIXEL(water, isf_FragNormCoord).r;
    gl_FragColor = vec4(vec3(0.5 + 0.5 * h), 1.0);
  }
}
