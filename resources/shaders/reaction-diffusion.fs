/*{
  "ISFVSN": "2",
  "DESCRIPTION": "Spots and mazes that grow and move as on the skin of an animal: two substances react and spread over a grid closed on itself (the model of Gray and Scott). It starts from drops everywhere, and sows them again if the image ever becomes empty.",
  "CREDIT": "The model and its regimes after grayscott of jsexp by P. M. Neila (BSD 3-Clause License); palette: the OKLab colour space of Björn Ottosson (MIT License); MapMap contributors, GNU GPL version 3 or later. See CREDITS.md.",
  "CATEGORIES": [
    "Generator"
  ],
  "IMAGE_SHAPE": "rectangle",
  "INPUTS": [
    {
      "NAME": "preset",
      "TYPE": "long",
      "LABEL": "Pattern/Preset",
      "VALUES": [
        0,
        1,
        2,
        3,
        4,
        5,
        6,
        7,
        8,
        9,
        10,
        11,
        12,
        13,
        14
      ],
      "LABELS": [
        "Embers",
        "Reef",
        "Cinders",
        "Magma",
        "Spots",
        "Coral",
        "Holes",
        "Sprinkles",
        "Brain",
        "Mold",
        "Noodles",
        "Twigs",
        "Veining",
        "Pebbles",
        "Custom"
      ],
      "DEFAULT": 4,
      "DESCRIPTION": "Named patterns, from the softest to the finest. Changing it turns the pattern into the new one in a few seconds.",
      "PRESETS": [
        {
          "structure": 0.082,
          "density": 0.269
        },
        {
          "structure": 0.205,
          "density": 0.62
        },
        {
          "structure": 0.273,
          "density": 0.123
        },
        {
          "structure": 0.294,
          "density": 0.873
        },
        {
          "structure": 0.405,
          "density": 0.0
        },
        {
          "structure": 0.413,
          "density": 0.541
        },
        {
          "structure": 0.537,
          "density": 1.0
        },
        {
          "structure": 0.599,
          "density": 0.108
        },
        {
          "structure": 0.669,
          "density": 0.567
        },
        {
          "structure": 0.758,
          "density": 1.0
        },
        {
          "structure": 0.881,
          "density": 0.406
        },
        {
          "structure": 0.957,
          "density": 0.0
        },
        {
          "structure": 0.957,
          "density": 1.0
        },
        {
          "structure": 0.986,
          "density": 0.612
        },
        {}
      ]
    },
    {
      "NAME": "structure",
      "TYPE": "float",
      "LABEL": "Pattern/Structure",
      "MIN": 0.0,
      "MAX": 1.0,
      "DEFAULT": 0.405,
      "STEP": 0.001,
      "UNIT": "percent",
      "DESCRIPTION": "The form of the pattern: from round spots to stripes, branches and veins."
    },
    {
      "NAME": "density",
      "TYPE": "float",
      "LABEL": "Pattern/Density",
      "MIN": 0.0,
      "MAX": 1.0,
      "DEFAULT": 0.0,
      "STEP": 0.001,
      "UNIT": "percent",
      "DESCRIPTION": "How much of the image the pattern fills: from sparse to filled."
    },
    {
      "NAME": "clear",
      "TYPE": "event",
      "LABEL": "Pattern/Clear",
      "DESCRIPTION": "Empties the simulation, without new drops: nothing grows until Add Drop or Reset."
    },
    {
      "NAME": "add_drop",
      "TYPE": "event",
      "LABEL": "Pattern/Add Drop",
      "DESCRIPTION": "Throws a drop somewhere, without starting again."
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
      "DESCRIPTION": "The first colour.",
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
      "DESCRIPTION": "The second colour, the last one with two colours.",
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
      "DESCRIPTION": "The third colour.",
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
      "ACTIVE_IF": {
        "palette": [
          "two_colors",
          "three_colors",
          "monochromatic",
          "analogous",
          "complementary",
          "triadic",
          "spectrum"
        ]
      }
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
      "ACTIVE_IF": {
        "palette": [
          "two_colors",
          "three_colors",
          "monochromatic",
          "analogous",
          "complementary",
          "triadic",
          "spectrum"
        ]
      }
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
      "NAME": "softness",
      "TYPE": "float",
      "LABEL": "Color/Softness",
      "MIN": 0.0,
      "MAX": 1.0,
      "DEFAULT": 1.0,
      "STEP": 0.01,
      "UNIT": "percent",
      "DESCRIPTION": "0 gives bands of plain colour with sharp edges around the spots; 100 % blends the colours all along.",
      "ACTIVE_IF": {
        "palette": [
          "two_colors",
          "three_colors",
          "analogous",
          "complementary",
          "triadic"
        ]
      }
    },
    {
      "NAME": "midpoint",
      "TYPE": "float",
      "LABEL": "Color/Midpoint",
      "MIN": 0.0,
      "MAX": 1.0,
      "DEFAULT": 0.5,
      "STEP": 0.01,
      "UNIT": "percent",
      "DESCRIPTION": "Where the middle of the colours falls: below 50 %, the first colours take less room and the pattern looks thicker; above, thinner. At 0 % or 100 %, one colour."
    },
    {
      "NAME": "drift",
      "TYPE": "float",
      "LABEL": "Motion/Drift",
      "MIN": 0.0,
      "MAX": 1.0,
      "DEFAULT": 0.0,
      "STEP": 0.01,
      "UNIT": "percent",
      "DESCRIPTION": "How far the pattern strays toward the neighbouring presets, in patches carried by the current. At 0 %, the same pattern everywhere."
    },
    {
      "NAME": "flow",
      "TYPE": "float",
      "LABEL": "Motion/Flow",
      "MIN": 0.0,
      "MAX": 1.0,
      "DEFAULT": 0.0,
      "STEP": 0.01,
      "UNIT": "percent",
      "DESCRIPTION": "How fast a slow current carries the pattern, in swirls: nothing piles up anywhere. At 0, the pattern stays in place."
    },
    {
      "NAME": "variation",
      "TYPE": "float",
      "LABEL": "Motion/Variation",
      "MIN": 0.0,
      "MAX": 1.0,
      "DEFAULT": 0.41,
      "STEP": 0.01,
      "UNIT": "percent",
      "DESCRIPTION": "How fast the current and the patches change. At 0 %, they stay as they are; at 100 %, they are renewed about every 5 seconds."
    },
    {
      "NAME": "seed",
      "TYPE": "long",
      "LABEL": "Drops/Seed",
      "MIN": 0,
      "MAX": 999,
      "DEFAULT": 1,
      "DESCRIPTION": "Where the drops of the start fall: each number gives another start, always the same. Changing it starts again."
    },
    {
      "NAME": "coverage",
      "TYPE": "float",
      "LABEL": "Drops/Coverage",
      "MIN": 0.01,
      "MAX": 1.0,
      "DEFAULT": 0.2,
      "STEP": 0.01,
      "UNIT": "percent",
      "DESCRIPTION": "The share of the image the drops cover at the start: the larger they are, the fewer."
    },
    {
      "NAME": "drop_size",
      "TYPE": "point2D",
      "RANGE": true,
      "LABEL": "Drops/Drop Size",
      "MIN": [
        4.0,
        4.0
      ],
      "MAX": [
        26.0,
        26.0
      ],
      "DEFAULT": [
        8.0,
        12.0
      ],
      "STEP": 1.0,
      "UNIT": "cells",
      "DESCRIPTION": "The size of the drops, in cells of the simulation: each takes a size between the two by chance."
    },
    {
      "NAME": "auto_reset",
      "TYPE": "bool",
      "LABEL": "Drops/Auto Reset",
      "DEFAULT": true,
      "DESCRIPTION": "A safety: when the image stays empty or all one colour, new drops fall so that the pattern grows back."
    },
    {
      "NAME": "position",
      "TYPE": "point2D",
      "LABEL": "View/Position",
      "MIN": [
        0.0,
        0.0
      ],
      "MAX": [
        1.0,
        1.0
      ],
      "DEFAULT": [
        0.5,
        0.5
      ],
      "STEP": 0.001,
      "DESCRIPTION": "Where the middle of the simulation goes, from the top left corner (0, 0) to the bottom right corner (1, 1), at once and without starting again. The simulation being closed on itself, the pattern goes out on one side and comes back on the other."
    },
    {
      "NAME": "scale",
      "TYPE": "float",
      "LABEL": "View/Scale",
      "MIN": 1.0,
      "MAX": 3.0,
      "DEFAULT": 1.0,
      "STEP": 0.05,
      "DESCRIPTION": "How big the pattern looks: a zoom into the simulation, at once and without starting again. At 100 %, the whole simulation fills the image; at 300 %, a third of it, softer.",
      "UNIT": "percent"
    },
    {
      "NAME": "rotation",
      "TYPE": "float",
      "LABEL": "View/Rotation",
      "MIN": -180.0,
      "MAX": 180.0,
      "DEFAULT": 0.0,
      "STEP": 1.0,
      "UNIT": "degrees",
      "DESCRIPTION": "Turns the image of the simulation around its middle, clockwise, at once and without starting again."
    },
    {
      "NAME": "neighbors",
      "TYPE": "long",
      "LABEL": "Advanced/Precision",
      "VALUES": [
        4,
        8
      ],
      "LABELS": [
        "Fast",
        "Fine"
      ],
      "DEFAULT": 4,
      "DESCRIPTION": "Fine reads 8 neighbours instead of 4: rounder spots, at a higher cost."
    },
    {
      "NAME": "grid_size",
      "TYPE": "long",
      "LABEL": "Advanced/Grid Size",
      "VALUES": [
        128,
        256,
        512,
        1024,
        0
      ],
      "LABELS": [
        "128",
        "256",
        "512",
        "1024",
        "Follow Resolution"
      ],
      "DEFAULT": 256,
      "DESCRIPTION": "The number of cells along the shorter side. Larger: more patterns, finer, and much heavier for the computer. Follow Resolution: a cell per pixel. Changing it starts again."
    }
  ],
  "GROUPS": [
    {
      "LABEL": "Advanced",
      "COLLAPSED": true
    }
  ],
  "PASSES": [
    {
      "TARGET": "control",
      "PERSISTENT": true,
      "FLOAT": true,
      "WIDTH": 4,
      "HEIGHT": 1
    },
    {
      "TARGET": "band",
      "FLOAT": true,
      "WIDTH": 256,
      "HEIGHT": 1
    },
    {
      "TARGET": "currents",
      "FLOAT": true,
      "WIDTH": 32,
      "HEIGHT": 32,
      "GL_TEXTURE_WRAP": "REPEAT"
    },
    {
      "TARGET": "state",
      "PERSISTENT": true,
      "FLOAT": true,
      "WIDTH": "$grid_size * $WIDTH / min($WIDTH, $HEIGHT) + (1.0 - min($grid_size, 1.0)) * $WIDTH",
      "HEIGHT": "$grid_size * $HEIGHT / min($WIDTH, $HEIGHT) + (1.0 - min($grid_size, 1.0)) * $HEIGHT",
      "GL_TEXTURE_WRAP": "REPEAT"
    },
    {
      "TARGET": "palette_colors",
      "WIDTH": 24,
      "HEIGHT": 1
    },
    {}
  ],
  "SIMULATION": {
    "RATE": 360,
    "BUTTON_GROUPS": {
      "reset": "Pattern",
      "step": "Advanced"
    }
  }
}*/

// Written in GLSL 1.20, which MapMap compiles on every platform, the Raspberry Pi included.
//
// The model of Gray and Scott: at each cell, a substance U is fed in, and turns into V where
// V already is (U + 2V -> 3V), while V is taken away; both spread to the neighbouring cells,
// U twice as fast.
// The red channel of the kept image holds U, the green one V. The rates, the diffusion and
// the step follow grayscott of jsexp by P. M. Neila (BSD 3-Clause License, see CREDITS.md),
// itself after J. E. Pearson, Complex Patterns in a Simple System, Science, 1993.

// Diffusion of U and of V, measured in cells, and the step of time of a generation.
const float DIFFUSION_U = 0.2097;
const float DIFFUSION_V = 0.105;
const float TIME_STEP = 1.0;

// The weights of the Laplacian over 8 neighbours, isotropic and on the same scale as the one
// over 4, so that the rates of the styles hold for both: sides, corners and centre, over 6.
const float SIDE_WEIGHT = 4.0;
const float CORNER_WEIGHT = 1.0;
const float CENTER_WEIGHT = 20.0;
const float WEIGHT_SCALE = 6.0;

// The value of neighbors, Fast, that reads the 4 sides only, and the number of sides of a cell.
const int FOUR_NEIGHBORS = 4;
const float SIDES = 4.0;

// The drops of the start: as many as cover Coverage of the grid, their areas added. Each is
// an ellipse of the area of a disc of a size drawn between those of drop_size, in cells,
// stretched by chance up to MOST_STRETCH times as long as wide, along an angle drawn by chance;
// in it, U is DROP_U and V is drawn from 0 to 1 in each cell. Among the starts measured, a
// square of a uniform state as Pearson's, rectangles, lines and noise all over the image, these
// noisy ellipses grow fastest in every preset and none dies: the noise breaks the symmetry of a
// drop, which a round and even drop keeps until it dies out alone in the sparser presets, and
// the stretch gives them ends, from which worms grow and spots divide. The grid is cut in
// squares at least as wide as the radius of the largest drop, and at least MIN_SQUARE cells,
// one drop at most in each: the salt shuffles the squares, in SHUFFLE_ROUNDS, and the first ones
// in that order have a drop, so that the number of drops is exactly the one asked and they fall
// evenly. A drop reaches at most DROP_REACH squares beyond its own, its half length being at
// most the square root of MOST_STRETCH times its radius. For a radius drawn evenly between two,
// the mean of its square is the sum of their squares and of their product, over
// MEAN_SQUARE_TERMS.
const float DROP_U = 0.5;
const float MOST_STRETCH = 4.0;
const int DROP_REACH = 2;
const float STRETCH_SALT = 17.0;
const float ANGLE_SALT = 19.0;
const float GRAIN_SALT = 13.0;
const float MIN_SQUARE = 2.0;
const int SHUFFLE_ROUNDS = 2;
const float SHUFFLE_SALT = 5.0;
const float MEAN_SQUARE_TERMS = 3.0;
const float ROUNDING = 0.5;

// The one row of control keeps, from one generation to the next, what the simulation needs
// besides its grid, a pixel each: the style now, the watch, the strengths of the motions now,
// and the clock of the map of the motions.
const float CONTROL_PIXELS = 4.0;
const float STYLE_PIXEL = 0.0;
const float WATCH_PIXEL = 1.0;
const float MOTION_PIXEL = 2.0;
const float MAP_CLOCK_PIXEL = 3.0;

// The style, a point from 0 to 1 on both sides, (Structure, 1 - Density), counted from the top
// as a point of MapMap, gives Feed and Kill. Across, Feed grows from
// FEED_LEFT to FEED_RIGHT by even steps of its logarithm, so that the crowded small feeds get
// room. Up, Kill goes from the upper edge of the band where patterns live (sparse) to its
// lower edge (filled). The edges are measured: for each of the RUNGS feeds, the lowest and
// the highest kill where the drops of the start and a single drop both still live after 60
// seconds, on a model of the simulation; below 0.0165, where a bulge of the band meets it, its
// upper piece. Between two feeds, the edges are read in a straight line.
const float FEED_LEFT = 0.015;
const float FEED_RIGHT = 0.0975;
const int RUNGS = 38;
const float RUNG_FEEDS[RUNGS] = float[RUNGS](0.0150, 0.0155, 0.0160, 0.0165, 0.0170, 0.0175, 0.0200, 0.0225, 0.0250, 0.0275, 0.0300, 0.0325, 0.0350, 0.0375, 0.0400, 0.0425, 0.0450, 0.0475, 0.0500, 0.0525, 0.0550, 0.0575, 0.0600, 0.0625, 0.0650, 0.0675, 0.0700, 0.0725, 0.0750, 0.0775, 0.0800, 0.0825, 0.0850, 0.0875, 0.0900, 0.0925, 0.0950, 0.0975);
const float RUNG_LOWS[RUNGS] = float[RUNGS](0.0490, 0.0485, 0.0475, 0.0415, 0.0420, 0.0425, 0.0455, 0.0475, 0.0495, 0.0520, 0.0535, 0.0550, 0.0565, 0.0575, 0.0585, 0.0590, 0.0595, 0.0600, 0.0605, 0.0605, 0.0610, 0.0610, 0.0610, 0.0610, 0.0610, 0.0610, 0.0605, 0.0605, 0.0600, 0.0595, 0.0590, 0.0590, 0.0585, 0.0580, 0.0570, 0.0565, 0.0560, 0.0555);
const float RUNG_HIGHS[RUNGS] = float[RUNGS](0.0550, 0.0555, 0.0555, 0.0560, 0.0565, 0.0565, 0.0580, 0.0595, 0.0605, 0.0615, 0.0625, 0.0630, 0.0635, 0.0640, 0.0645, 0.0650, 0.0650, 0.0655, 0.0655, 0.0655, 0.0655, 0.0655, 0.0650, 0.0645, 0.0645, 0.0640, 0.0635, 0.0630, 0.0625, 0.0620, 0.0615, 0.0610, 0.0600, 0.0595, 0.0590, 0.0580, 0.0575, 0.0565);

// The band pass keeps both edges for BAND_SAMPLES places of the style across, read in between in a
// straight line.
const float BAND_SAMPLES = 256.0;

// The middle of the band is squeezed so that its edges, where the patterns differ most, get
// more room up the style: 0 would be even, 1 a sine.
const float BAND_STRETCH = 0.9;
const float QUARTER_TURN = 1.57079632679;

// The style now moves to the one asked in a straight line, which stays where patterns live: at
// most STYLE_PER_SECOND, then slower near the end, coming within a third of the way left in
// END_SECONDS, as a pattern lives through a change it would not survive at once. Between two
// presets, from about 1 to 3 seconds of the simulation. The style is kept times STYLE_SCALE, as its
// whole part and its fraction, in two channels: a 16-bit float is too coarse to keep a
// value that moves so little at each generation.
const float STYLE_PER_SECOND = 0.4;
const float END_SECONDS = 0.7;
const float STYLE_SCALE = 1024.0;

// The watch: when the image has been uniform, empty or full, for WATCH_GENERATIONS, the drops
// of the start fall again, if Auto Reset is on, unless Clear emptied it. The image is read
// at WATCH_SIDE times WATCH_SIDE places, others at each generation; it is uniform when V
// differs by less than UNIFORM_SPREAD between them. A flag of the watch is on above IS_ON.
const int WATCH_SIDE = 16;
const float WATCH_GENERATIONS = 360.0;
const float UNIFORM_SPREAD = 0.02;
const float SOWN_AGAIN_SALT = 307.0;
const float WATCH_SALT = 401.0;
const float IS_ON = 0.5;

// Drift and Flow read one map, a current: the slope of a sum of waves, turned a quarter, so
// that nothing piles up anywhere. Each wave is a whole number of turns across the grid, so
// that the map closes on itself, in the directions up to WAVE_REACH turns, with a phase and a
// speed drawn for each, and weighs 1/n squared for n turns. The speeds are whole numbers of
// eighths of the clock, WAVE_SLOWEST and the WAVE_SPEEDS - 1 after it, one way or the other, so
// that the clock can wrap without a jump. On a grid longer one way, the turns of a wave count
// along each side, and n along the shorter one, so that the swirls stay round: along a side up
// to WIDEST_TURNS / WAVE_TURNS times the shorter one.
const float TURN = 6.28318530718;
const int WAVE_TURNS = 3;
const int WIDEST_TURNS = 12;
const float WAVE_REACH = 3.2;
const float WAVE_SLOWEST = 4.0;
const float WAVE_SPEEDS = 9.0;
const float WAVE_EIGHTHS = 8.0;
const float PHASE_SALT = 503.0;
const float SPEED_SALT = 601.0;
const float WAY_SALT = 701.0;
const float MAP_SALT = 37.0;

// Flow: the pattern is carried by up to about FLOW_SPEED cells per generation at full Flow,
// along the current scaled by FLOW_SCALE to a mean speed of 0.4546. Drift: the current, scaled
// by DRIFT_SPREAD to a spread of 0.45 on each side and kept from -1 to 1, moves the style by up to
// DRIFT_REACH at full Drift, across (form) and up (density): the patches of presets go with the
// current. At Drift 0.5 and Flow 0.5, the image changes about as much, measured on a model of
// the simulation.
const float FLOW_SPEED = 0.02;
const float FLOW_SCALE = 0.044991;
const float DRIFT_SPREAD = 1.39990;
const float DRIFT_REACH = 1.0;

// The clock of the map turns VARIATION_FASTEST times a minute at a Variation of 100 %, as the
// square of Variation, so that the slow changes, below one a minute, take more of the slider:
// 41 % turns it about twice a minute. It turns times the speed of the simulation, and changing
// Variation does not make the map jump. It keeps its turns, up to CLOCK_TURNS,
// a whole number of eighths, its CLOCK_STEPS of a turn and the fraction of a step, in three
// channels, for the 16-bit floats.
const float CLOCK_TURNS = 1024.0;
const float CLOCK_STEPS = 1024.0;
const float SECONDS_PER_MINUTE = 60.0;
const float VARIATION_FASTEST = 12.0;

// The strengths of the drift and of the flow now move to those Drift and Flow ask, by at most
// DRIFT_PER_SECOND and FLOW_PER_SECOND of the simulation: the drift comes in over ten seconds,
// so that the image does not change everywhere at once, the flow over two. Each is kept times
// MOTION_SCALE, as its whole part and its fraction, in two channels, for the same reason as
// the style.
const vec2 MOTION_PER_SECOND = vec2(0.1, 0.5);
const float MOTION_SCALE = 1024.0;

// What the drop of Add Drop draws from, besides the seed and the generation, whose number is
// taken modulo SALT_CYCLE to keep the hash precise. It is one noisy ellipse, as those of the
// start: measured after Clear, on 5 seeds, the pattern grows from it in every preset, as from
// three drops close together, but in Twigs, which keeps one spot, and once in Pebbles. A round
// and even drop alone died out in Spots, Cinders and Embers.
const float ADDED_DROP_SALT = 101.0;
const float SALT_CYCLE = 9973.0;

// The constants of a hash, from a point to a number from 0 to 1. The point and the salt are
// folded first into fractions, with steps of no common measure, so that sin() gets small
// numbers: from large ones, a graphics card of 32-bit floats gives the same result for many.
const vec2 HASH_FOLD = vec2(0.1031, 0.1137);
const float SALT_FOLD = 0.0137;
const vec2 HASH_WEIGHTS = vec2(127.1, 311.7);
const float HASH_SCALE = 43758.5453;
const float SEED_STEP = 7.31;

// Salts that make more numbers of a draw: the place of its drop across and down, and its size.
const float ACROSS_SALT = 1.0;
const float DOWN_SALT = 2.0;
const float SIZE_SALT = 3.0;

// The empty state: all U, no V.
const vec2 EMPTY = vec2(1.0, 0.0);

// The value of V shown with the last colour of the palette.
const float V_SHOWN_MAX = 0.4;

// From so many pixels to a cell, the image reads the simulation through a cubic B-spline
// instead of between four cells: there, the straight blend between four cells shows as facets
// on the edges of the spots. The weights of the B-spline divide by 6.
const float SMOOTH_FROM_PIXELS_PER_CELL = 4.0;
const float B_SPLINE_DIVISOR = 6.0;

// Half a turn, in degrees and in radians, for Rotation.
const float HALF_TURN_DEGREES = 180.0;
const float HALF_TURN = 3.14159265359;

// The places of the presets, their Structure and Density, are in the header (PRESETS); each is near the feed and
// kill of a pattern of the literature: Pearson's Greek letters, the presets of jsexp, Munafo's
// xmorphia. The shader reads Structure and Density only; another ISF software shows Preset as a choice that
// does nothing.

// A pixel of control.
vec4 controlAt(float pixel) {
  return IMG_NORM_PIXEL(control, vec2((pixel + 0.5) / CONTROL_PIXELS, 0.5));
}

// The style now, from its pixel, and the pixel that keeps it.
vec2 styleOf(vec4 kept) {
  return (kept.rb + kept.ga) / STYLE_SCALE;
}

vec4 keptStyle(vec2 style) {
  vec2 scaled = clamp(style, 0.0, 1.0) * STYLE_SCALE;
  return vec4(floor(scaled.x), fract(scaled.x), floor(scaled.y), fract(scaled.y));
}

// The strengths of the drift and of the flow now, from 0 to 1, from their pixel, and the
// pixel that keeps them.
vec2 motionsOf(vec4 kept) {
  return (kept.rb + kept.ga) / MOTION_SCALE;
}

vec4 keptMotions(vec2 motions) {
  vec2 scaled = clamp(motions, 0.0, 1.0) * MOTION_SCALE;
  return vec4(floor(scaled.x), fract(scaled.x), floor(scaled.y), fract(scaled.y));
}

// A clock, its turns, steps and fraction (see CLOCK_TURNS), advanced by some turns.
vec4 advancedClock(vec4 clock, float turns) {
  float steps = clock.g + clock.b + turns * CLOCK_STEPS;
  float carry = floor(steps / CLOCK_STEPS);
  steps -= carry * CLOCK_STEPS;
  float whole = floor(steps);
  return vec4(mod(clock.r + carry, CLOCK_TURNS), whole, steps - whole, 0.0);
}

float hash(vec2 p, float salt) {
  vec2 folded = fract(p * HASH_FOLD + fract(salt * SEED_STEP * SALT_FOLD));
  return fract(sin(dot(folded, HASH_WEIGHTS)) * HASH_SCALE);
}

// The radius of a drop, in cells, from a number drawn from 0 to 1: half its size across,
// between the two of sizes, in cells, which another ISF software may give in any order. The
// patterns keep their size in cells, whatever the grid, and a drop keeps its size beside them.
float dropRadius(float draw, vec2 sizes) {
  return 0.5 * mix(min(sizes.x, sizes.y), max(sizes.x, sizes.y), draw);
}

// The state of a cell in a drop of the salt: U is DROP_U, V is drawn for the cell.
vec2 dropState(vec2 cell, float salt) {
  return vec2(DROP_U, hash(cell, salt + GRAIN_SALT));
}

// True where an ellipse around the centre covers the cell, round the edges: of the area of a
// disc of the radius, as many times as long as wide as the stretch, along the angle, in turns.
bool inEllipse(vec2 cell, vec2 center, float radius, float stretch, float angle) {
  vec2 size = IMG_SIZE(state);
  vec2 d = cell - center;
  d -= size * floor(d / size + 0.5);
  vec2 along = vec2(cos(TURN * angle), sin(TURN * angle));
  vec2 axes = radius * vec2(sqrt(stretch), 1.0 / sqrt(stretch));
  vec2 q = vec2(dot(d, along), dot(d, vec2(-along.y, along.x))) / axes;
  return dot(q, q) <= 1.0;
}

// True where the drop drawn from the point and the salt covers the cell, of the radius around
// the centre, its stretch and its angle drawn by chance.
bool inDropShape(vec2 cell, vec2 center, float radius, vec2 drawn, float salt) {
  float stretch = mix(1.0, MOST_STRETCH, hash(drawn, salt + STRETCH_SALT));
  return inEllipse(cell, center, radius, stretch, hash(drawn, salt + ANGLE_SALT));
}

// The number of squares of the drops of the start, across and down.
vec2 dropSquares() {
  float side = max(dropRadius(1.0, drop_size), MIN_SQUARE);
  return max(floor(IMG_SIZE(state) / side), vec2(1.0));
}

// The number of drops of the start: as many as cover Coverage of the grid at the mean area
// of a drop; one at least, and one a square at most.
float dropCount(vec2 squares) {
  float small = dropRadius(0.0, drop_size);
  float large = dropRadius(1.0, drop_size);
  float meanArea = HALF_TURN * (small * small + small * large + large * large) / MEAN_SQUARE_TERMS;
  vec2 size = IMG_SIZE(state);
  return clamp(floor(coverage * size.x * size.y / meanArea + ROUNDING), 1.0, squares.x * squares.y);
}

// The place of the square in the order the salt shuffles the squares in: each round slides
// every row by a distance that the row draws, then every column by one that the column draws,
// which keeps one square in each place.
float rankOf(vec2 square, vec2 squares, float salt) {
  for (int turn = 0; turn < SHUFFLE_ROUNDS; turn++) {
    float turnSalt = salt + SHUFFLE_SALT + float(turn);
    square.x = mod(square.x + floor(hash(vec2(square.y, 0.0), turnSalt + ACROSS_SALT) * squares.x), squares.x);
    square.y = mod(square.y + floor(hash(vec2(square.x, 0.0), turnSalt + DOWN_SALT) * squares.y), squares.y);
  }
  return square.y * squares.x + square.x;
}

// True where a drop of the start in the square falls on the cell, if the square is among the
// first count of the order of the salt. The grid being closed on itself, distances and squares
// go round its edges.
bool inDropOf(vec2 square, vec2 cell, vec2 squares, float count, float salt) {
  square = mod(square, squares);
  if (rankOf(square, squares, salt) >= count)
    return false;
  vec2 side = IMG_SIZE(state) / squares;
  vec2 center = (square + vec2(hash(square, salt + ACROSS_SALT), hash(square, salt + DOWN_SALT))) * side;
  return inDropShape(cell, center, dropRadius(hash(square, salt + SIZE_SALT), drop_size), square, salt);
}

// True where the drop of the salt, of Add Drop, falls on the cell: its place, its size, between
// those of Drop Size, and its shape are drawn once for the whole grid, the same for every cell.
bool inAddedDrop(vec2 cell, float salt) {
  vec2 drawn = vec2(salt);
  vec2 center = floor(vec2(hash(drawn, ACROSS_SALT), hash(drawn, DOWN_SALT)) * IMG_SIZE(state));
  return inDropShape(cell, center, dropRadius(hash(drawn, SIZE_SALT), drop_size), drawn, salt);
}

// True where a drop of the start falls on the cell. A drop may fall anywhere in its square
// and reach over into the next ones: the cell looks at the drops of its square and of those
// around it, up to DROP_REACH squares away.
bool inDrop(vec2 cell, float salt) {
  vec2 squares = dropSquares();
  float count = dropCount(squares);
  vec2 square = floor(cell / (IMG_SIZE(state) / squares));
  for (int dx = -DROP_REACH; dx <= DROP_REACH; dx++)
    for (int dy = -DROP_REACH; dy <= DROP_REACH; dy++)
      if (inDropOf(square + vec2(float(dx), float(dy)), cell, squares, count, salt))
        return true;
  return false;
}

vec2 cellAt(vec2 p) {
  return IMG_NORM_PIXEL(state, p).rg;
}

// The state at p through a cubic B-spline over the 4 × 4 cells around it, smooth across the
// cells, read in four blends of the graphics card between four cells instead of sixteen
// reads (Sigg and Hadwiger, "Fast Third-Order Texture Filtering", GPU Gems 2, chapter 20).
vec2 cellSmoothAt(vec2 p) {
  vec2 size = IMG_SIZE(state);
  vec2 x = p * size - 0.5;
  vec2 i = floor(x);
  vec2 f = x - i;
  vec2 w0 = (1.0 - f) * (1.0 - f) * (1.0 - f) / B_SPLINE_DIVISOR;
  vec2 w1 = (3.0 * f * f * f - 6.0 * f * f + 4.0) / B_SPLINE_DIVISOR;
  vec2 w2 = (-3.0 * f * f * f + 3.0 * f * f + 3.0 * f + 1.0) / B_SPLINE_DIVISOR;
  vec2 w3 = f * f * f / B_SPLINE_DIVISOR;
  vec2 g0 = w0 + w1;
  vec2 g1 = w2 + w3;
  vec2 h0 = (i - 0.5 + w1 / g0) / size;
  vec2 h1 = (i + 1.5 + w3 / g1) / size;
  return g0.y * (g0.x * cellAt(h0) + g1.x * cellAt(vec2(h1.x, h0.y)))
       + g1.y * (g0.x * cellAt(vec2(h0.x, h1.y)) + g1.x * cellAt(h1));
}

// The feed at a place of the style across.
float feedOf(float across) {
  return FEED_LEFT * pow(FEED_RIGHT / FEED_LEFT, clamp(across, 0.0, 1.0));
}

// The lower and the upper edge of the band, in kill, at a feed, from the measured rungs.
vec2 measuredEdges(float feed) {
  vec2 edges = vec2(RUNG_LOWS[0], RUNG_HIGHS[0]);
  for (int i = 1; i < RUNGS; i++)
    if (feed > RUNG_FEEDS[i - 1]) {
      float share = clamp((feed - RUNG_FEEDS[i - 1]) / (RUNG_FEEDS[i] - RUNG_FEEDS[i - 1]), 0.0, 1.0);
      edges = mix(vec2(RUNG_LOWS[i - 1], RUNG_HIGHS[i - 1]), vec2(RUNG_LOWS[i], RUNG_HIGHS[i]), share);
    }
  return edges;
}

// The feed and the kill of a point of the style, the edges read from the band pass.
vec2 ratesAt(vec2 place) {
  place = clamp(place, 0.0, 1.0);
  vec2 edges = IMG_NORM_PIXEL(band, vec2((place.x * (BAND_SAMPLES - 1.0) + 0.5) / BAND_SAMPLES, 0.5)).rg;
  // The style counts from the top, as every point of MapMap: filled at the top, at 0.
  float t = 1.0 - 2.0 * place.y;
  float filled = 0.5 + 0.5 * ((1.0 - BAND_STRETCH) * t + BAND_STRETCH * sin(QUARTER_TURN * t));
  return vec2(feedOf(place.x), mix(edges.y, edges.x, filled));
}

// The current at a place of the grid, at the time of a clock (see CLOCK_TURNS): the slope of
// the sum of waves, turned a quarter (see WAVE_REACH), scaled by FLOW_SCALE. The slope is
// measured in cells, on the scale of the shorter side, so that nothing piles up on a grid of
// any proportions; a longer grid holds more waves, and the root of its area, in squares of the
// shorter side, keeps the current as fast.
vec2 currentAt(vec2 p, vec4 clock) {
  vec2 grid = IMG_SIZE(state);
  vec2 stretch = grid / min(grid.x, grid.y);
  vec2 slope = vec2(0.0);
  for (int a = -WIDEST_TURNS; a <= WIDEST_TURNS; a++)
    for (int b = 0; b <= WIDEST_TURNS; b++) {
      vec2 k = vec2(float(a), float(b));
      float n = length(k / stretch);
      if ((b == 0 && a <= 0) || n < 1.0 || n > WAVE_REACH)
        continue;
      float eighths = WAVE_SLOWEST + floor(WAVE_SPEEDS * hash(k, MAP_SALT + SPEED_SALT));
      float speed = (hash(k, MAP_SALT + WAY_SALT) < 0.5 ? -eighths : eighths) / WAVE_EIGHTHS;
      // The whole turns of the clock times a whole number of eighths, exact, then the rest.
      float turns = fract(speed * clock.r) + speed * (clock.g + clock.b) / CLOCK_STEPS;
      float angle = TURN * (dot(k, p) + hash(k, MAP_SALT + PHASE_SALT) + turns);
      slope += TURN * k * cos(angle) / (n * n);
    }
  return FLOW_SCALE * vec2(slope.y / stretch.y, -slope.x / stretch.x) / sqrt(stretch.x * stretch.y);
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
  float seedSalt = float(seed);
  float generationSalt = mod(float(FRAMEINDEX), SALT_CYCLE);

  if (PASSINDEX == 0) {
    float pixel = floor(isf_FragNormCoord.x * CONTROL_PIXELS);

    // The strengths of the motions now: they move to those Drift and Flow ask, the drift
    // from 0 at the start, so that it comes in slowly.
    if (pixel == MOTION_PIXEL) {
      vec2 target = clamp(vec2(drift, flow), 0.0, 1.0);
      vec2 now = FRAMEINDEX == 0 ? vec2(0.0, target.y) : motionsOf(controlAt(MOTION_PIXEL));
      vec2 stride = MOTION_PER_SECOND * TIMEDELTA;
      gl_FragColor = keptMotions(now + clamp(target - now, -stride, stride));
      return;
    }

    // The clock of the map.
    if (pixel == MAP_CLOCK_PIXEL) {
      gl_FragColor = FRAMEINDEX == 0 ? vec4(0.0)
                                     : advancedClock(controlAt(pixel), VARIATION_FASTEST * max(variation, 0.0) * max(variation, 0.0) * TIMEDELTA / SECONDS_PER_MINUTE);
      return;
    }

    // The style now: it moves to the one asked.
    if (pixel == STYLE_PIXEL) {
      vec2 target = clamp(vec2(structure, 1.0 - density), 0.0, 1.0);
      vec2 now = FRAMEINDEX == 0 ? target : styleOf(controlAt(STYLE_PIXEL));
      float left = length(target - now);
      float stride = min(STYLE_PER_SECOND * TIMEDELTA, left * clamp(TIMEDELTA / END_SECONDS, 0.0, 1.0));
      gl_FragColor = keptStyle(left <= stride ? target : now + (target - now) * (stride / left));
      return;
    }

    // The watch: generations of uniform image (red), 1 at the generation where the drops of
    // the start are sown again (green), 1 while Clear keeps the image empty (blue).
    if (FRAMEINDEX == 0) {
      gl_FragColor = vec4(0.0);
      return;
    }
    vec4 watch = controlAt(WATCH_PIXEL);
    float cleared = clear ? 1.0 : (add_drop ? 0.0 : watch.b);
    float low = 1.0;
    float high = 0.0;
    for (int i = 0; i < WATCH_SIDE; i++)
      for (int j = 0; j < WATCH_SIDE; j++) {
        vec2 place = vec2(float(i), float(j));
        vec2 shift = vec2(hash(place, WATCH_SALT + generationSalt + ACROSS_SALT),
                          hash(place, WATCH_SALT + generationSalt + DOWN_SALT));
        float v = cellAt((place + shift) / float(WATCH_SIDE)).y;
        low = min(low, v);
        high = max(high, v);
      }
    // A drop that falls now gets its time to grow.
    float uniformFor = (high - low < UNIFORM_SPREAD && !add_drop) ? min(watch.r + 1.0, WATCH_GENERATIONS) : 0.0;
    bool sown = auto_reset && uniformFor >= WATCH_GENERATIONS && cleared < IS_ON;
    gl_FragColor = vec4(sown ? 0.0 : uniformFor, sown ? 1.0 : 0.0, cleared, 0.0);
    return;
  }

  // The edges of the band where patterns live, at BAND_SAMPLES places of the style across.
  if (PASSINDEX == 1) {
    float across = floor(isf_FragNormCoord.x * BAND_SAMPLES) / (BAND_SAMPLES - 1.0);
    gl_FragColor = vec4(measuredEdges(feedOf(across)), 0.0, 1.0);
    return;
  }

  // The map of the motions, the current (red and green); nothing while both are still.
  if (PASSINDEX == 2) {
    vec2 motions = motionsOf(controlAt(MOTION_PIXEL));
    gl_FragColor = vec4(motions.x > 0.0 || motions.y > 0.0 ? currentAt(isf_FragNormCoord, controlAt(MAP_CLOCK_PIXEL))
                                                           : vec2(0.0),
                        0.0, 1.0);
    return;
  }

  if (PASSINDEX == 3) {
    vec2 p = isf_FragNormCoord;
    vec2 cell = floor(p * IMG_SIZE(state));

    // Generation 0: drops everywhere, where the seed says.
    if (FRAMEINDEX == 0) {
      gl_FragColor = vec4(inDrop(cell, seedSalt) ? dropState(cell, seedSalt) : EMPTY, 0.0, 1.0);
      return;
    }

    // The image stayed uniform: the drops of the start again, elsewhere.
    if (controlAt(WATCH_PIXEL).g > IS_ON) {
      float sownSalt = seedSalt + SOWN_AGAIN_SALT + generationSalt;
      gl_FragColor = vec4(inDrop(cell, sownSalt) ? dropState(cell, sownSalt) : EMPTY, 0.0, 1.0);
      return;
    }

    vec2 texel = 1.0 / IMG_SIZE(state);
    // The flow: each cell takes what the current brings, read a little upstream.
    vec2 motions = motionsOf(controlAt(MOTION_PIXEL));
    vec2 current = IMG_NORM_PIXEL(currents, p).rg;
    if (motions.y > 0.0)
      p -= current * texel * FLOW_SPEED * motions.y;
    vec2 here = clear ? EMPTY : cellAt(p);
    if (!clear) {
      vec2 sides = cellAt(p + vec2(texel.x, 0.0)) + cellAt(p - vec2(texel.x, 0.0))
                 + cellAt(p + vec2(0.0, texel.y)) + cellAt(p - vec2(0.0, texel.y));
      vec2 laplacian;
      if (neighbors == FOUR_NEIGHBORS) {
        laplacian = sides - SIDES * here;
      } else {
        vec2 corners = cellAt(p + texel) + cellAt(p - texel)
                     + cellAt(p + vec2(texel.x, -texel.y)) + cellAt(p + vec2(-texel.x, texel.y));
        laplacian = (SIDE_WEIGHT * sides + CORNER_WEIGHT * corners - CENTER_WEIGHT * here) / WEIGHT_SCALE;
      }
      // The drift: the style strays here from the one of the whole image, along the current.
      vec2 stray = clamp(DRIFT_SPREAD * current, -1.0, 1.0);
      vec2 r = ratesAt(styleOf(controlAt(STYLE_PIXEL)) + DRIFT_REACH * motions.x * stray);
      float reaction = here.x * here.y * here.y;
      here += TIME_STEP * vec2(DIFFUSION_U * laplacian.x - reaction + r.x * (1.0 - here.x),
                               DIFFUSION_V * laplacian.y + reaction - (r.x + r.y) * here.y);
      here = clamp(here, 0.0, 1.0);
    }
    float addedSalt = seedSalt + ADDED_DROP_SALT + generationSalt;
    if (add_drop && inAddedDrop(cell, addedSalt))
      here = dropState(cell, addedSalt);
    gl_FragColor = vec4(here, 0.0, 1.0);
    return;
  }

  // The colours of the palette, once a frame.
  if (PASSINDEX == 4) {
    gl_FragColor = paletteColumn();
    return;
  }

  // The image: a view of the simulation, its cells kept square, zoomed by Scale, turned by
  // Rotation around its middle, and moved by Position, as the effect Transform moves an image:
  // the pattern follows the point. The grid being closed on itself, a wide or turned image
  // shows it again at the sides.
  // At a Scale of 100 %, the grid fills the image along the side where it has the fewest cells
  // for a pixel; q counts in cells.
  vec2 grid = IMG_SIZE(state);
  float cellsPerPixel = max(grid.x / RENDERSIZE.x, grid.y / RENDERSIZE.y) / max(scale, 1.0);
  vec2 q = (isf_FragNormCoord - 0.5) * RENDERSIZE * cellsPerPixel;
  // The image turns clockwise: the place read, counter-clockwise. Position counts from the top
  // left, as in Transform, the simulation from the bottom left.
  float angle = rotation / HALF_TURN_DEGREES * HALF_TURN;
  q = vec2(cos(angle) * q.x - sin(angle) * q.y, sin(angle) * q.x + cos(angle) * q.y);
  vec2 p = vec2(1.0 - position.x, position.y) + q / grid;
  vec2 here = cellsPerPixel * SMOOTH_FROM_PIXELS_PER_CELL < 1.0 ? cellSmoothAt(p) : cellAt(p);
  float t = clamp(here.y / V_SHOWN_MAX, 0.0, 1.0);
  float pixel = fwidth(t);
  t = paletteMidpointed(t, midpoint, pixel);
  float blending;
  gl_FragColor = paletteRamp(t, pixel, blending);
}
