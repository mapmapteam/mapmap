/*{
  "ISFVSN": "2",
  "DESCRIPTION": "A gradient, stripes, waves or rings: the colours of a palette, linear, radial, conic or in a diamond, repeated, from sharp to soft, moving along its shape.",
  "CREDIT": "Linear and radial after Linear Gradient and Radial Gradient by Carter Rosenberg (ISF-Files, MIT License); the OKLab colour space of Björn Ottosson (MIT License); MapMap contributors, GNU GPL version 3 or later. See CREDITS.md.",
  "CATEGORIES": ["Generator"],
  "GENERATORS": [
    { "NAME": "phase", "TYPE": "animator", "PARAMS": { "shape": "In", "bpm": "speed", "reverse": "reverse" } }
  ],
  "PASSES": [
    { "TARGET": "palette_colors", "WIDTH": 24, "HEIGHT": 1 },
    {}
  ],
  "INPUTS": [
    {
      "NAME": "shape",
      "TYPE": "long",
      "LABEL": "Geometry/Shape",
      "VALUES": [0, 1, 2, 3],
      "LABELS": ["Linear", "Radial", "Conic", "Diamond"],
      "DEFAULT": 0,
      "DESCRIPTION": "Linear goes across the image; radial goes out from the centre in circles; conic goes around the centre; diamond goes out from the centre in squares on their corners."
    },
    {
      "NAME": "angle",
      "TYPE": "float",
      "LABEL": "Geometry/Angle",
      "MIN": -180.0,
      "MAX": 180.0,
      "DEFAULT": 0.0,
      "STEP": 1.0,
      "UNIT": "degrees",
      "DESCRIPTION": "The direction of a linear gradient, clockwise from left to right; where a conic gradient starts; how a diamond is turned.",
      "ACTIVE_IF": { "shape": ["linear", "conic", "diamond"] }
    },
    {
      "NAME": "center",
      "TYPE": "point2D",
      "LABEL": "Geometry/Center",
      "MIN": [-1.0, -1.0],
      "MAX": [1.0, 1.0],
      "DEFAULT": [0.0, 0.0],
      "DESCRIPTION": "The centre of a radial, conic or diamond gradient: (0, 0) in the middle of the image, (-1, -1) at the top left corner, (1, 1) at the bottom right one.",
      "ACTIVE_IF": { "shape": ["radial", "conic", "diamond"] }
    },
    {
      "NAME": "repeats",
      "TYPE": "float",
      "LABEL": "Geometry/Repeats",
      "MIN": 1.0,
      "MAX": 64.0,
      "SLIDER_MAX": 32.0,
      "DEFAULT": 1.0,
      "STEP": 0.5,
      "DESCRIPTION": "How many times the colours repeat across the image, from the centre to the edge, or around the centre, where it is rounded to a whole number."
    },
    {
      "NAME": "mirror",
      "TYPE": "bool",
      "LABEL": "Geometry/Mirror",
      "DEFAULT": true,
      "DESCRIPTION": "Each repeat goes from the first colour to the last and back, with no edge between repeats."
    },
    {
      "NAME": "midpoint",
      "TYPE": "float",
      "LABEL": "Geometry/Midpoint",
      "MIN": 0.0,
      "MAX": 1.0,
      "DEFAULT": 0.5,
      "STEP": 0.01,
      "UNIT": "percent",
      "DESCRIPTION": "Where the middle of the colours falls in each repeat: below 50 %, the first colours take less room; above, more. With two sharp colours, the share of the first."
    },
    {
      "NAME": "softness",
      "TYPE": "float",
      "LABEL": "Geometry/Softness",
      "MIN": 0.0,
      "MAX": 1.0,
      "DEFAULT": 1.0,
      "STEP": 0.01,
      "UNIT": "percent",
      "DESCRIPTION": "0 gives bands of plain colour with sharp edges; 100 % blends the colours all along.",
      "ACTIVE_IF": { "palette": ["two_colors", "three_colors", "analogous", "complementary", "triadic"] }
    },
    {
      "NAME": "palette",
      "TYPE": "long",
      "LABEL": "Color/Palette",
      "VALUES": [
        0,
        1,
        2,
        3,
        4,
        5,
        6,
        7
      ],
      "LABELS": [
        "Two Colors",
        "Three Colors",
        "Monochromatic",
        "Analogous",
        "Complementary",
        "Triadic",
        "Spectrum",
        "Grayscale"
      ],
      "DEFAULT": 0,
      "DESCRIPTION": "The colours, from the first to the last: two or three of your choice, or computed from the hue."
    },
    {
      "NAME": "color_a",
      "TYPE": "color",
      "LABEL": "Color/Color A",
      "DEFAULT": [
        0.0,
        0.0,
        0.0,
        1.0
      ],
      "DESCRIPTION": "The first colour, where the gradient starts: on the left of a linear gradient at 0°, at the centre of a radial or diamond one, at the start of a conic one.",
      "ACTIVE_IF": {
        "palette": [
          "two_colors",
          "three_colors"
        ]
      }
    },
    {
      "NAME": "color_b",
      "TYPE": "color",
      "LABEL": "Color/Color B",
      "DEFAULT": [
        1.0,
        1.0,
        1.0,
        1.0
      ],
      "DESCRIPTION": "The second colour: at the end of the gradient with two colours, in its middle with three.",
      "ACTIVE_IF": {
        "palette": [
          "two_colors",
          "three_colors"
        ]
      }
    },
    {
      "NAME": "color_c",
      "TYPE": "color",
      "LABEL": "Color/Color C",
      "DEFAULT": [
        0.5,
        0.5,
        0.5,
        1.0
      ],
      "DESCRIPTION": "The third colour, at the end of the gradient, after Color B.",
      "ACTIVE_IF": {
        "palette": "three_colors"
      }
    },
    {
      "NAME": "transition",
      "TYPE": "long",
      "LABEL": "Color/Transition",
      "VALUES": [
        0,
        1,
        2
      ],
      "LABELS": [
        "Linear",
        "Circular",
        "Reverse Circular"
      ],
      "DEFAULT": 0,
      "DESCRIPTION": "How one colour turns into the next. Linear goes in a straight line in the OKLab colour space, where the lightness changes evenly to the eye: the middle stays soft, greyish between two opposite colours. Circular goes around the colour wheel, always in the order of the rainbow: red, yellow, green, cyan, blue, violet; Reverse Circular always the other way. When a colour changes, the hues between slide smoothly, unless the two colours come to almost the same hue: there, a single colour gives way to a whole turn of the wheel. Black, white and greys have no hue: they take that of the other colour.",
      "ACTIVE_IF": {
        "palette": [
          "two_colors",
          "three_colors"
        ],
        "softness": {
          "ABOVE": 0
        }
      }
    },
    {
      "NAME": "hue",
      "TYPE": "float",
      "LABEL": "Color/Hue",
      "MIN": -180.0,
      "MAX": 180.0,
      "DEFAULT": 0.0,
      "STEP": 1.0,
      "UNIT": "degrees",
      "DESCRIPTION": "Turns every colour around the colour wheel; black, white and greys stay as they are.",
      "ACTIVE_IF": { "palette": ["two_colors", "three_colors", "monochromatic", "analogous", "complementary", "triadic", "spectrum"] }
    },
    {
      "NAME": "reverse_colors",
      "TYPE": "bool",
      "LABEL": "Color/Reverse Order",
      "DEFAULT": false,
      "DESCRIPTION": "Goes from the last colour to the first."
    },
    {
      "NAME": "saturation",
      "TYPE": "float",
      "LABEL": "Color/Saturation",
      "MIN": 0.0,
      "MAX": 1.0,
      "DEFAULT": 1.0,
      "STEP": 0.01,
      "UNIT": "percent",
      "DESCRIPTION": "How vivid the colours are: greys at 0, as they are at 100 %.",
      "ACTIVE_IF": { "palette": ["two_colors", "three_colors", "monochromatic", "analogous", "complementary", "triadic", "spectrum"] }
    },
    {
      "NAME": "contrast",
      "TYPE": "float",
      "LABEL": "Color/Contrast",
      "MIN": 0.0,
      "MAX": 2.0,
      "DEFAULT": 1.0,
      "STEP": 0.01,
      "UNIT": "percent",
      "DESCRIPTION": "Spreads apart or draws together the lightness of the colours of the palette, around their middle: at 0 %, they all take the same lightness."
    },
    {
      "NAME": "brightness",
      "TYPE": "float",
      "LABEL": "Color/Brightness",
      "MIN": -1.0,
      "MAX": 1.0,
      "DEFAULT": 0.0,
      "STEP": 0.01,
      "UNIT": "percent",
      "DESCRIPTION": "Darkens the colours down to black at -100 %, or lightens them up to white at 100 %."
    },
    {
      "NAME": "offset",
      "TYPE": "float",
      "LABEL": "Animation/Offset",
      "MIN": 0.0,
      "MAX": 1.0,
      "DEFAULT": 0.0,
      "STEP": 0.01,
      "UNIT": "percent",
      "DESCRIPTION": "Moves the colours along their shape, in parts of a repeat: 100 % comes back to 0. With the speed at 0, a fader or an OSC message moves them by hand."
    },
    {
      "NAME": "speed",
      "TYPE": "float",
      "LABEL": "Animation/Speed",
      "MIN": 0.0,
      "MAX": 120.0,
      "SLIDER_MAX": 60.0,
      "DEFAULT": 6.0,
      "STEP": 0.5,
      "UNIT": "per_minute",
      "DESCRIPTION": "How many repeats go by in a minute: at 6, the colours move by one repeat every 10 seconds; 0 keeps them still."
    },
    {
      "NAME": "reverse",
      "TYPE": "bool",
      "LABEL": "Animation/Reverse",
      "DEFAULT": false,
      "DESCRIPTION": "The colours move the other way: towards the centre, or anticlockwise.",
      "ACTIVE_IF": { "speed": { "ABOVE": 0 } }
    }
  ]
}*/

// Written in GLSL 1.20, which MapMap compiles on every platform, the Raspberry Pi included.
// The motion comes from an animator, a fraction of a cycle that wraps around by itself: it
// keeps its precision however long MapMap runs, unlike a time that grows.

const float TWO_PI = 6.28318530718;

// A distance from the centre below which the angle of a conic gradient means nothing.
const float CENTER_EPSILON = 0.000001;

// A blend closer than this to 0 or 1 is a plain colour.
const float PLAIN = 0.0001;

// One step of a colour of 8 bits.
const float COLOR_STEP = 1.0 / 255.0;

// The constants of interleaved gradient noise (Jorge Jimenez, "Next Generation Post
// Processing in Call of Duty: Advanced Warfare", 2014).
const vec2 DITHER_WEIGHTS = vec2(0.06711056, 0.00583715);
const float DITHER_SCALE = 52.9829189;

// Interleaved gradient noise: a fixed pattern of small values, from -0.5 to 0.5, that hides
// the steps of a gradient of 8-bit colours, the same at each frame.
float dither(vec2 pixel) {
  return fract(DITHER_SCALE * fract(dot(pixel, DITHER_WEIGHTS))) - 0.5;
}

// Turns a point by an angle in radians, clockwise on the image.
vec2 turned(vec2 point, float turn) {
  float c = cos(turn);
  float s = sin(turn);
  return vec2(c * point.x - s * point.y, s * point.x + c * point.y);
}

// ---- BEGIN MapMap palette: the same in every shader of MapMap that has one. ----
// The inputs it reads: palette, color_a, color_b, color_c, transition, hue, reverse_colors,
// saturation, contrast, brightness and softness. The colours go through OKLab, the perceptual colour space of Björn Ottosson (MIT
// License, see CREDITS.md), where a blend keeps an even lightness. They are computed once a
// frame, in a pass of their own: the shader declares a pass whose TARGET is palette_colors,
// PALETTE_COLUMNS pixels wide and 1 high, draws paletteColumn() there, and its other passes
// read them with paletteRamp(). A shader with a Midpoint gives it to paletteMidpointed().

// The transfer function of sRGB, the colours of the screen.
const float SRGB_KNEE = 0.04045;
const float SRGB_LINEAR_KNEE = 0.0031308;
const float SRGB_SLOPE = 12.92;
const float SRGB_OFFSET = 0.055;
const float SRGB_GAMMA = 2.4;

// The matrices of OKLab, row by row: from linear sRGB to the cone responses LMS, from their
// cube roots to OKLab, and back.
const vec3 LMS_FROM_RGB_0 = vec3(0.4122214708, 0.5363325363, 0.0514459929);
const vec3 LMS_FROM_RGB_1 = vec3(0.2119034982, 0.6806995451, 0.1073969566);
const vec3 LMS_FROM_RGB_2 = vec3(0.0883024619, 0.2817188376, 0.6299787005);
const vec3 LAB_FROM_LMS_0 = vec3(0.2104542553, 0.7936177850, -0.0040720468);
const vec3 LAB_FROM_LMS_1 = vec3(1.9779984951, -2.4285922050, 0.4505937099);
const vec3 LAB_FROM_LMS_2 = vec3(0.0259040371, 0.7827717662, -0.8086757660);
const vec3 LMS_FROM_LAB_0 = vec3(1.0, 0.3963377774, 0.2158037573);
const vec3 LMS_FROM_LAB_1 = vec3(1.0, -0.1055613458, -0.0638541728);
const vec3 LMS_FROM_LAB_2 = vec3(1.0, -0.0894841775, -1.2914855480);
const vec3 RGB_FROM_LMS_0 = vec3(4.0767416621, -3.3077115913, 0.2309699292);
const vec3 RGB_FROM_LMS_1 = vec3(-1.2684380046, 2.6097574011, -0.3413193965);
const vec3 RGB_FROM_LMS_2 = vec3(-0.0041960863, -0.7034186147, 1.7076147010);

vec3 linearFromSrgb(vec3 c) {
  return mix(c / SRGB_SLOPE, pow((c + SRGB_OFFSET) / (1.0 + SRGB_OFFSET), vec3(SRGB_GAMMA)), step(SRGB_KNEE, c));
}

vec3 srgbFromLinear(vec3 c) {
  c = clamp(c, 0.0, 1.0);
  return mix(c * SRGB_SLOPE, (1.0 + SRGB_OFFSET) * pow(c, vec3(1.0 / SRGB_GAMMA)) - SRGB_OFFSET, step(SRGB_LINEAR_KNEE, c));
}

vec3 oklabFromSrgb(vec3 c) {
  vec3 l = linearFromSrgb(c);
  vec3 lms = vec3(dot(LMS_FROM_RGB_0, l), dot(LMS_FROM_RGB_1, l), dot(LMS_FROM_RGB_2, l));
  lms = sign(lms) * pow(abs(lms), vec3(1.0 / 3.0));
  return vec3(dot(LAB_FROM_LMS_0, lms), dot(LAB_FROM_LMS_1, lms), dot(LAB_FROM_LMS_2, lms));
}

vec3 srgbFromOklab(vec3 lab) {
  vec3 lms = vec3(dot(LMS_FROM_LAB_0, lab), dot(LMS_FROM_LAB_1, lab), dot(LMS_FROM_LAB_2, lab));
  lms = lms * lms * lms;
  return srgbFromLinear(vec3(dot(RGB_FROM_LMS_0, lms), dot(RGB_FROM_LMS_1, lms), dot(RGB_FROM_LMS_2, lms)));
}

// The values of the input palette.
const int PALETTE_TWO_COLORS = 0;
const int PALETTE_THREE_COLORS = 1;
const int PALETTE_MONOCHROMATIC = 2;
const int PALETTE_ANALOGOUS = 3;
const int PALETTE_COMPLEMENTARY = 4;
const int PALETTE_TRIADIC = 5;
const int PALETTE_SPECTRUM = 6;
const int PALETTE_GRAYSCALE = 7;

// The values of the input transition that go around the colour wheel: in the order of the
// rainbow, as the hue of OKLab grows, and the other way.
const int TRANSITION_CIRCULAR = 1;
const int TRANSITION_REVERSE_CIRCULAR = 2;

// Number of hues of the spectrum, and of shades of the monochromatic and grayscale palettes.
const float PALETTE_SPECTRUM_SIZE = 12.0;
const float PALETTE_SHADES_SIZE = 6.0;

// Saturation and lightness of the hues of the computed palettes; darkest and lightest shades
// of the monochromatic palette.
const float PALETTE_SATURATION = 1.0;
const float PALETTE_LIGHTNESS = 0.5;
const float PALETTE_DARKEST = 0.2;
const float PALETTE_LIGHTEST = 0.8;

// Steps between the hues of the analogous, complementary and triadic palettes, in turns.
const float PALETTE_ANALOGOUS_STEP = 30.0 / 360.0;
const float PALETTE_COMPLEMENTARY_STEP = 0.5;
const float PALETTE_TRIADIC_STEP = 1.0 / 3.0;

// Degrees in a turn of the colour wheel, and the turn in radians.
const float PALETTE_DEGREES = 360.0;
const float PALETTE_TURN = 6.28318530718;

// A chroma below this is a grey, whose hue means nothing.
const float PALETTE_GREY_CHROMA = 0.0001;

// The narrowest blend between two colours, in bands: sharp, it still divides by it.
const float PALETTE_LEAST_WIDTH = 0.0001;

// The number of colours of the palette.
float paletteSize() {
  if (palette == PALETTE_TWO_COLORS || palette == PALETTE_COMPLEMENTARY)
    return 2.0;
  if (palette == PALETTE_SPECTRUM)
    return PALETTE_SPECTRUM_SIZE;
  if (palette == PALETTE_MONOCHROMATIC || palette == PALETTE_GRAYSCALE)
    return PALETTE_SHADES_SIZE;
  return 3.0;
}

// A colour from its hue, saturation and lightness, each from 0 to 1.
vec3 paletteFromHsl(vec3 hsl) {
  vec3 rgb = clamp(abs(mod(hsl.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
  return hsl.z + hsl.y * (rgb - 0.5) * (1.0 - abs(2.0 * hsl.z - 1.0));
}

// A colour of full saturation, the hue h in turns from red, turned by the input hue.
vec4 paletteHue(float h) {
  return vec4(paletteFromHsl(vec3(fract(h + hue / PALETTE_DEGREES), PALETTE_SATURATION, PALETTE_LIGHTNESS)), 1.0);
}

// True for the palettes of colours of one's choice.
bool paletteIsChosen() {
  return palette == PALETTE_TWO_COLORS || palette == PALETTE_THREE_COLORS;
}

// True for the palettes whose colours are steps along one scale, of lightness or of hue: they
// always blend, whatever the softness, which would show their steps.
bool paletteIsContinuous() {
  return palette == PALETTE_MONOCHROMATIC || palette == PALETTE_SPECTRUM || palette == PALETTE_GRAYSCALE;
}

// The colour i of the palette, i a whole number from 0 to paletteSize() - 1, from the first
// colour to the last: from dark to light for shades. The colours of one's choice are not
// turned yet.
vec4 paletteEntry(float i) {
  float last = paletteSize() - 1.0;
  if (palette == PALETTE_TWO_COLORS)
    return i < 0.5 ? color_a : color_b;
  if (palette == PALETTE_THREE_COLORS)
    return i < 0.5 ? color_a : (i < 1.5 ? color_b : color_c);
  if (palette == PALETTE_MONOCHROMATIC)
    return vec4(paletteFromHsl(vec3(fract(hue / PALETTE_DEGREES), PALETTE_SATURATION,
                                    mix(PALETTE_DARKEST, PALETTE_LIGHTEST, i / last))), 1.0);
  if (palette == PALETTE_ANALOGOUS)
    return paletteHue((i - 1.0) * PALETTE_ANALOGOUS_STEP);
  if (palette == PALETTE_COMPLEMENTARY)
    return paletteHue(i * PALETTE_COMPLEMENTARY_STEP);
  if (palette == PALETTE_TRIADIC)
    return paletteHue(i * PALETTE_TRIADIC_STEP);
  if (palette == PALETTE_SPECTRUM)
    return paletteHue(i / PALETTE_SPECTRUM_SIZE);
  return vec4(vec3(i / last), 1.0);
}

// A colour of the palette in OKLab: a colour of one's choice has its hue turned by the input
// hue, a grey staying grey, then is brought back among the colours of the screen; the
// computed ones took it already.
vec3 paletteLabOf(vec4 color) {
  vec3 lab = oklabFromSrgb(color.rgb);
  if (paletteIsChosen() && hue != 0.0) {
    float angle = radians(hue);
    lab.yz = vec2(cos(angle) * lab.y - sin(angle) * lab.z, sin(angle) * lab.y + cos(angle) * lab.z);
    lab = oklabFromSrgb(srgbFromOklab(lab));
  }
  return lab;
}

// The middle of the lightness of the colours of the palette, between the darkest and the
// lightest, around which the contrast spreads them.
float paletteMiddleLightness() {
  float darkest = 1.0;
  float lightest = 0.0;
  for (int i = 0; i < int(PALETTE_SPECTRUM_SIZE); i++) {
    if (float(i) >= paletteSize())
      break;
    float lightness = paletteLabOf(paletteEntry(float(i))).x;
    darkest = min(darkest, lightness);
    lightest = max(lightest, lightness);
  }
  return 0.5 * (darkest + lightest);
}

// The saturation, the contrast and the brightness of the inputs, on a colour in OKLab: the
// chroma scaled; the lightness spread from the middle of that of the palette, or drawn towards
// it; then moved towards white or black, the chroma fading with it. They change a blend of two
// colours as they change the two colours, so that the colours of the palette take them before
// they blend.
vec3 paletteAdjusted(vec3 lab, float middle) {
  lab.yz *= saturation * (1.0 - abs(brightness));
  lab.x = middle + (lab.x - middle) * contrast;
  lab.x = brightness > 0.0 ? mix(lab.x, 1.0, brightness) : mix(lab.x, 0.0, -brightness);
  return lab;
}

// The image palette_colors: two pixels of 8 bits for each colour of the palette, adjusted, in
// OKLab, up to the PALETTE_SPECTRUM_SIZE colours of the spectrum. The first pixel keeps L and a,
// the second b and the opacity; each number takes two channels, its 255ths and what remains,
// 16 bits on any graphics card. a and b, from about -0.5 to 0.5, are kept from 0 to 1.
const float PALETTE_COLUMNS = 24.0;
const float PALETTE_LEVELS = 255.0;
const float PALETTE_AB_SHIFT = 0.5;

// A number from 0 to 1 over two channels of 8 bits.
vec2 paletteKept(float value) {
  float scaled = clamp(value, 0.0, 1.0) * PALETTE_LEVELS;
  return vec2(floor(scaled) / PALETTE_LEVELS, fract(scaled));
}

// The pixel of palette_colors where the pass of the palette draws.
vec4 paletteColumn() {
  float column = floor(gl_FragCoord.x);
  vec4 color = paletteEntry(min(floor(column / 2.0), paletteSize() - 1.0));
  vec3 lab = paletteAdjusted(paletteLabOf(color), paletteMiddleLightness());
  lab.yz += PALETTE_AB_SHIFT;
  if (mod(column, 2.0) < 1.0)
    return vec4(paletteKept(lab.x), paletteKept(lab.y));
  return vec4(paletteKept(lab.z), color.a, 1.0);
}

// The colour i of the palette, adjusted, in OKLab, and its opacity, read from palette_colors.
vec4 paletteRead(float i) {
  vec4 first = IMG_NORM_PIXEL(palette_colors, vec2((2.0 * i + 0.5) / PALETTE_COLUMNS, 0.5));
  vec4 second = IMG_NORM_PIXEL(palette_colors, vec2((2.0 * i + 1.5) / PALETTE_COLUMNS, 0.5));
  vec3 lab = vec3(first.r + first.g / PALETTE_LEVELS, first.b + first.a / PALETTE_LEVELS,
                  second.r + second.g / PALETTE_LEVELS);
  lab.yz -= PALETTE_AB_SHIFT;
  return vec4(lab, second.b);
}

// From one colour of the palette to the next, each in OKLab with its opacity, at a share from
// 0 to 1: in a straight line in OKLab, or, for the colours chosen by the user, around the
// colour wheel, always the same way, if the input transition says so. A grey takes the hue of
// the other colour.
vec4 paletteBlend(vec4 first, vec4 second, float share) {
  float alpha = mix(first.a, second.a, share);
  if (!paletteIsChosen() || (transition != TRANSITION_CIRCULAR && transition != TRANSITION_REVERSE_CIRCULAR))
    return vec4(srgbFromOklab(mix(first.xyz, second.xyz, share)), alpha);
  float chromaFirst = length(first.yz);
  float chromaSecond = length(second.yz);
  float hueFirst = chromaFirst > PALETTE_GREY_CHROMA ? atan(first.z, first.y) : 0.0;
  float hueSecond = chromaSecond > PALETTE_GREY_CHROMA ? atan(second.z, second.y) : hueFirst;
  if (chromaFirst <= PALETTE_GREY_CHROMA)
    hueFirst = hueSecond;
  // Always the same way round: from the same hue, no turn.
  float turn = transition == TRANSITION_CIRCULAR ? mod(hueSecond - hueFirst, PALETTE_TURN)
                                                 : -mod(hueFirst - hueSecond, PALETTE_TURN);
  float h = hueFirst + turn * share;
  float chroma = mix(chromaFirst, chromaSecond, share);
  float lightness = mix(first.x, second.x, share);
  return vec4(srgbFromOklab(vec3(lightness, chroma * cos(h), chroma * sin(h))), alpha);
}

// Midpoint is kept this far from 0 and 1, where a colour would take no room. Over the last
// PALETTE_MIDPOINT_FADE of each end, the colours fade to one: the last at 0, the first at 1,
// whatever the softness, so that the ends give a plain colour; 3 %, about four steps of a MIDI
// fader of 128, so that a fader moved to its end slides there instead of jumping.
const float PALETTE_MIDPOINT_LIMIT = 0.0001;
const float PALETTE_MIDPOINT_FADE = 0.03;

// The place t, from 0 to 1, after Midpoint, from 0 to 1, moved the middle of the colours to its
// value: below it, the first half of the colours, squeezed or stretched; above it, the other.
// pixel, how much t changes from one pixel to the next, changes with it.
float paletteMidpointed(float t, float midpoint, inout float pixel) {
  float middle = clamp(midpoint, PALETTE_MIDPOINT_LIMIT, 1.0 - PALETTE_MIDPOINT_LIMIT);
  if (t < middle) {
    pixel *= 0.5 / middle;
    t = 0.5 * t / middle;
  } else {
    pixel *= 0.5 / (1.0 - middle);
    t = 0.5 + 0.5 * (t - middle) / (1.0 - middle);
  }
  float toLast = 1.0 - clamp(midpoint / PALETTE_MIDPOINT_FADE, 0.0, 1.0);
  float toFirst = 1.0 - clamp((1.0 - midpoint) / PALETTE_MIDPOINT_FADE, 0.0, 1.0);
  pixel *= (1.0 - toLast) * (1.0 - toFirst);
  return mix(t, 1.0, toLast) * (1.0 - toFirst);
}

// The colour of the palette at t, from 0 (its first colour) to 1 (its last). At a softness of
// 0, each colour has an equal band with sharp edges, smoothed over one pixel; at 1, the colours
// blend all along, from the first at 0 to the last at 1, as those of a continuous palette
// always do. pixel is how much t changes from one
// pixel to the next. blending is set from 0 to 1 where two colours mix, and 0 or 1 elsewhere.
vec4 paletteRamp(float t, float pixel, out float blending) {
  t = clamp(reverse_colors ? 1.0 - t : t, 0.0, 1.0);
  float size = paletteSize();
  float soft = paletteIsContinuous() ? 1.0 : clamp(softness, 0.0, 1.0);
  // Entries crossed from 0 to 1: one less at full softness, where the ends are the colours.
  float span = size - soft;
  float position = t * span - 0.5 * (1.0 - soft);
  float index = floor(position);
  float within = position - index;
  float width = max(max(soft, min(pixel * span, 1.0)), PALETTE_LEAST_WIDTH);
  blending = clamp((within - 0.5) / width + 0.5, 0.0, 1.0);
  return paletteBlend(paletteRead(clamp(index, 0.0, size - 1.0)),
                      paletteRead(clamp(index + 1.0, 0.0, size - 1.0)), blending);
}
// ---- END MapMap palette ----


void main() {
  // The colours of the palette, once a frame.
  if (PASSINDEX == 0) {
    gl_FragColor = paletteColumn();
    return;
  }

  // From the middle of the image, -1 at the left and top edges, 1 at the right and bottom ones.
  vec2 point = vec2(2.0 * isf_FragNormCoord.x - 1.0, 1.0 - 2.0 * isf_FragNormCoord.y);
  float turn = radians(angle);
  vec2 fromCenter = point - center;

  // Position along the shape, in repeats from the start; and how much it changes from one
  // pixel to the next, measured before the angle of a conic gradient jumps at its start.
  float along;
  float pixel;
  if (shape == 1) {
    along = length(fromCenter) * repeats;
    pixel = fwidth(along);
  } else if (shape == 2) {
    float count = max(1.0, floor(repeats + 0.5));
    vec2 local = turned(fromCenter, -turn);
    float radius = length(local);
    along = radius > CENTER_EPSILON ? fract(atan(local.y, local.x) / TWO_PI) * count : 0.0;
    pixel = count * length(fwidth(point)) / (TWO_PI * max(radius, CENTER_EPSILON));
  } else if (shape == 3) {
    vec2 local = turned(fromCenter, -turn);
    along = (abs(local.x) + abs(local.y)) * repeats;
    pixel = fwidth(along);
  } else {
    along = (0.5 * dot(point, vec2(cos(turn), sin(turn))) + 0.5) * repeats;
    pixel = fwidth(along);
  }

  // Where in its repeat, from 0 to 1, going and coming back with the mirror.
  float t = fract(along - phase - offset);
  if (mirror) {
    t = 1.0 - abs(2.0 * t - 1.0);
    pixel *= 2.0;
  }

  t = paletteMidpointed(t, midpoint, pixel);

  float blending;
  vec4 color = paletteRamp(t, pixel, blending);
  // Only where colours blend: plain bands stay plain.
  if (blending > PLAIN && blending < 1.0 - PLAIN)
    color.rgb += dither(gl_FragCoord.xy) * COLOR_STEP;
  gl_FragColor = color;
}
