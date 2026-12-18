/*{
  "DESCRIPTION": "Counts its generations, for the tests of MapMap: red is the number of generations, green those that saw the event poke, blue the number of the last one, each out of 255.",
  "CREDIT": "MapMap contributors, GNU GPL version 3 or later",
  "ISFVSN": "2",
  "INPUTS": [ { "NAME": "poke", "TYPE": "event" } ],
  "PASSES": [ { "TARGET": "state", "PERSISTENT": true, "FLOAT": true, "WIDTH": 1, "HEIGHT": 1 }, { } ],
  "SIMULATION": { "RATE": 60 }
}*/

void main() {
  if (PASSINDEX == 0) {
    // Generation 0 starts from nothing.
    vec4 s = FRAMEINDEX == 0 ? vec4(0.0) : IMG_NORM_PIXEL(state, vec2(0.5));
    gl_FragColor = vec4(s.r + 1.0, s.g + (poke ? 1.0 : 0.0), float(FRAMEINDEX), 1.0);
  } else {
    gl_FragColor = vec4(IMG_NORM_PIXEL(state, vec2(0.5)).rgb, 255.0) / 255.0;
  }
}
