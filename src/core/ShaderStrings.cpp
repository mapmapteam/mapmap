/*
 * ShaderStrings.cpp
 *
 * Written by scripts/extract-shader-strings.py from resources/shaders: do not edit.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "ShaderLibrary.h"

#include <QCoreApplication>

namespace mmp {

QStringList ShaderLibrary::shippedTexts()
{
  // For lupdate: the texts of the shipped shaders, translated by IsfShader::translated().
  return {
    QT_TRANSLATE_NOOP("Shaders", "Checker"),
    QT_TRANSLATE_NOOP("Shaders", "A checkerboard of two colours; the square at the top left has the front colour."),
    QT_TRANSLATE_NOOP("Shaders", "Count"),
    QT_TRANSLATE_NOOP("Shaders", "The number of squares on each side."),
    QT_TRANSLATE_NOOP("Shaders", "Back Color"),
    QT_TRANSLATE_NOOP("Shaders", "The colour of every other square."),
    QT_TRANSLATE_NOOP("Shaders", "Front Color"),
    QT_TRANSLATE_NOOP("Shaders", "The colour of the square at the top left, and of every other square."),
    QT_TRANSLATE_NOOP("Shaders", "Color Adjustment"),
    QT_TRANSLATE_NOOP("Shaders", "Changes the brightness, the contrast, the saturation and the hue of the image, its levels and the gain of each colour."),
    QT_TRANSLATE_NOOP("Shaders", "Brightness"),
    QT_TRANSLATE_NOOP("Shaders", "Added to each colour: below 0 darker, above 0 lighter."),
    QT_TRANSLATE_NOOP("Shaders", "Contrast"),
    QT_TRANSLATE_NOOP("Shaders", "How far the colours are from middle grey: 0 % is all grey, 100 % unchanged."),
    QT_TRANSLATE_NOOP("Shaders", "Saturation"),
    QT_TRANSLATE_NOOP("Shaders", "How vivid the colours are: 0 % is shades of grey, 100 % unchanged."),
    QT_TRANSLATE_NOOP("Shaders", "Hue"),
    QT_TRANSLATE_NOOP("Shaders", "Turns the colours around the colour wheel, by this angle."),
    QT_TRANSLATE_NOOP("Shaders", "Levels"),
    QT_TRANSLATE_NOOP("Shaders", "Black Point"),
    QT_TRANSLATE_NOOP("Shaders", "Colours this dark or darker become black."),
    QT_TRANSLATE_NOOP("Shaders", "White Point"),
    QT_TRANSLATE_NOOP("Shaders", "Colours this light or lighter become white."),
    QT_TRANSLATE_NOOP("Shaders", "Gamma"),
    QT_TRANSLATE_NOOP("Shaders", "Above 1 the middle tones are lighter, below 1 darker; black and white stay."),
    QT_TRANSLATE_NOOP("Shaders", "Output Black"),
    QT_TRANSLATE_NOOP("Shaders", "What black becomes: above 0 % it is lifted to a grey."),
    QT_TRANSLATE_NOOP("Shaders", "Output White"),
    QT_TRANSLATE_NOOP("Shaders", "What white becomes: below 100 % it is dimmed to a grey."),
    QT_TRANSLATE_NOOP("Shaders", "Channels"),
    QT_TRANSLATE_NOOP("Shaders", "Red"),
    QT_TRANSLATE_NOOP("Shaders", "Multiplies the red of each pixel: 0 % removes it, 100 % keeps it."),
    QT_TRANSLATE_NOOP("Shaders", "Green"),
    QT_TRANSLATE_NOOP("Shaders", "Multiplies the green of each pixel: 0 % removes it, 100 % keeps it."),
    QT_TRANSLATE_NOOP("Shaders", "Blue"),
    QT_TRANSLATE_NOOP("Shaders", "Multiplies the blue of each pixel: 0 % removes it, 100 % keeps it."),
    QT_TRANSLATE_NOOP("Shaders", "Color Wheel"),
    QT_TRANSLATE_NOOP("Shaders", "Colour wheels, spirals, concentric rings and polar checkerboards, straight or twisted, from one set of settings."),
    QT_TRANSLATE_NOOP("Shaders", "Geometry"),
    QT_TRANSLATE_NOOP("Shaders", "Segments"),
    QT_TRANSLATE_NOOP("Shaders", "Number of parts around the circle; 1 keeps it whole. With a palette of two colours, an odd number gives the even number below, so that the colours alternate all around."),
    QT_TRANSLATE_NOOP("Shaders", "Rings"),
    QT_TRANSLATE_NOOP("Shaders", "Number of rings from the centre to the edge of the disk; 0 for none."),
    QT_TRANSLATE_NOOP("Shaders", "Twist"),
    QT_TRANSLATE_NOOP("Shaders", "Winds the segments into spirals: the turns they make from the centre to the edge of the disk. Negative values wind the other way."),
    QT_TRANSLATE_NOOP("Shaders", "Smoothness"),
    QT_TRANSLATE_NOOP("Shaders", "Interpolation between neighbouring colours: sharp at 0, continuous at 100%."),
    QT_TRANSLATE_NOOP("Shaders", "Color"),
    QT_TRANSLATE_NOOP("Shaders", "Palette"),
    QT_TRANSLATE_NOOP("Shaders", "The colours of the pattern, in the order of their cycle."),
    QT_TRANSLATE_NOOP("Shaders", "Spectrum"),
    QT_TRANSLATE_NOOP("Shaders", "Monochromatic"),
    QT_TRANSLATE_NOOP("Shaders", "Grayscale"),
    QT_TRANSLATE_NOOP("Shaders", "Black and White"),
    QT_TRANSLATE_NOOP("Shaders", "Complementary"),
    QT_TRANSLATE_NOOP("Shaders", "Analogous"),
    QT_TRANSLATE_NOOP("Shaders", "Triadic"),
    QT_TRANSLATE_NOOP("Shaders", "Hue Shift"),
    QT_TRANSLATE_NOOP("Shaders", "Turns the hue of every colour; greys stay as they are."),
    QT_TRANSLATE_NOOP("Shaders", "Radial Color"),
    QT_TRANSLATE_NOOP("Shaders", "Radial Saturation"),
    QT_TRANSLATE_NOOP("Shaders", "Positive: grey centre; negative: grey circumference. The lightness is kept."),
    QT_TRANSLATE_NOOP("Shaders", "Radial Lightness"),
    QT_TRANSLATE_NOOP("Shaders", "Positive: white centre; negative: black centre."),
    QT_TRANSLATE_NOOP("Shaders", "Radial Falloff"),
    QT_TRANSLATE_NOOP("Shaders", "The curve of both radial gradients: broad below 1, linear at 1, concentrated above 1."),
    QT_TRANSLATE_NOOP("Shaders", "Reverse Radial Gradient"),
    QT_TRANSLATE_NOOP("Shaders", "Swaps the centre and the circumference in both radial gradients."),
    QT_TRANSLATE_NOOP("Shaders", "Animation"),
    QT_TRANSLATE_NOOP("Shaders", "Speed"),
    QT_TRANSLATE_NOOP("Shaders", "How fast the pattern turns; 0 keeps it still."),
    QT_TRANSLATE_NOOP("Shaders", "Reverse"),
    QT_TRANSLATE_NOOP("Shaders", "Turns the pattern the other way."),
    QT_TRANSLATE_NOOP("Shaders", "Flow"),
    QT_TRANSLATE_NOOP("Shaders", "How fast the rings move away from the centre, in radii per minute, whatever their number: at 6, a ring goes from the centre to the edge in 10 seconds; 0 keeps them still."),
    QT_TRANSLATE_NOOP("Shaders", "Flow Inward"),
    QT_TRANSLATE_NOOP("Shaders", "Moves the rings towards the centre."),
    QT_TRANSLATE_NOOP("Shaders", "Colorize"),
    QT_TRANSLATE_NOOP("Shaders", "Colours the image with two colours: one for the dark, one for the light, and the shades between."),
    QT_TRANSLATE_NOOP("Shaders", "Dark Color"),
    QT_TRANSLATE_NOOP("Shaders", "The colour that black becomes."),
    QT_TRANSLATE_NOOP("Shaders", "Light Color"),
    QT_TRANSLATE_NOOP("Shaders", "The colour that white becomes."),
    QT_TRANSLATE_NOOP("Shaders", "Options"),
    QT_TRANSLATE_NOOP("Shaders", "Tone From"),
    QT_TRANSLATE_NOOP("Shaders", "How light a pixel is: as the eye sees it, by its strongest channel, or by the mean of its channels."),
    QT_TRANSLATE_NOOP("Shaders", "Luminance"),
    QT_TRANSLATE_NOOP("Shaders", "Maximum"),
    QT_TRANSLATE_NOOP("Shaders", "Average"),
    QT_TRANSLATE_NOOP("Shaders", "Grid"),
    QT_TRANSLATE_NOOP("Shaders", "Lines of a colour on a background, along the borders and between columns and rows."),
    QT_TRANSLATE_NOOP("Shaders", "Columns"),
    QT_TRANSLATE_NOOP("Shaders", "The number of columns between the lines."),
    QT_TRANSLATE_NOOP("Shaders", "Rows"),
    QT_TRANSLATE_NOOP("Shaders", "The number of rows between the lines."),
    QT_TRANSLATE_NOOP("Shaders", "Thickness"),
    QT_TRANSLATE_NOOP("Shaders", "The thickness of the lines."),
    QT_TRANSLATE_NOOP("Shaders", "The colour between the lines."),
    QT_TRANSLATE_NOOP("Shaders", "Line Color"),
    QT_TRANSLATE_NOOP("Shaders", "The colour of the lines."),
    QT_TRANSLATE_NOOP("Shaders", "Invert"),
    QT_TRANSLATE_NOOP("Shaders", "Inverts the colours of the image, as a photographic negative."),
    QT_TRANSLATE_NOOP("Shaders", "Keep Colors"),
    QT_TRANSLATE_NOOP("Shaders", "Inverts the light and the dark but keeps the colours: red stays red, lighter or darker."),
    QT_TRANSLATE_NOOP("Shaders", "Threshold"),
    QT_TRANSLATE_NOOP("Shaders", "Only what is at least this light is inverted, as a solarized photograph."),
    QT_TRANSLATE_NOOP("Shaders", "Inverts the red, unless the colours are kept."),
    QT_TRANSLATE_NOOP("Shaders", "Inverts the green, unless the colours are kept."),
    QT_TRANSLATE_NOOP("Shaders", "Inverts the blue, unless the colours are kept.")
  };
}

} // namespace mmp
