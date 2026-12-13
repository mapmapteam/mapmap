/*
 * LegacyPatterns.cpp
 *
 * (c) 2026 Sofian Audry
 *
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "LegacyPatterns.h"
#include "ProjectLabels.h"

#include <QJsonArray>

namespace mmp {

namespace {

const char* const GRADIENT = "mapmap.shaders:gradient.fs";
const char* const STRIPES = "mapmap.shaders:stripes.fs";
const char* const WAVES = "mapmap.shaders:waves.fs";

/// Settings that only the Gradient before the palette had.
const char* const LEGACY_GRADIENT_KEYS[] = { "hardness", "three_colors", "swap_colors", "blend" };

/// The side of the image of a source that does not say it, in pixels.
const double DEFAULT_RESOLUTION = 1024.0;

/// Default number of waves or pairs of stripes, and default width of a stripe of Color A.
const double DEFAULT_COUNT = 4.0;
const double DEFAULT_STRIPE_WIDTH = 0.5;

/// Default softness of the edges of the stripes, in pixels.
const double DEFAULT_STRIPE_SOFTNESS = 1.0;

/// Stripes of a pair: one of each colour.
const double STRIPES_PER_PAIR = 2.0;

/// Waves began with a crest of Color B; Gradient begins with Color A, half a repeat before.
const double HALF_REPEAT = 0.5;

/// Waves in rings, by the id of the choice or, written by hand, by its value.
const char* const WAVES_RINGS = "rings";
const int WAVES_RINGS_VALUE = 1;

/// The shapes of Gradient.
const char* const LINEAR = "linear";
const char* const RADIAL = "radial";

/// Turns a centre counted from the top left, from 0 to 1, into one counted from the middle,
/// from -1 to 1, both downwards.
void centerFromMiddle(QJsonObject* source)
{
  const QJsonArray center = source->value("center").toArray();
  if (center.size() != 2)
    return;
  source->insert("center", QJsonArray({ 2.0 * center.at(0).toDouble() - 1.0,
                                        2.0 * center.at(1).toDouble() - 1.0 }));
}

/// Gives the blend of an earlier pattern to the palette of two colours: RGB becomes a
/// straight line in OKLab, Hue and Rainbow go through the hues the shorter way.
void blendToTransition(QJsonObject* source)
{
  const QString blend = source->take("blend").toString();
  if (!blend.isEmpty())
    source->insert("transition", blend == QLatin1String("rgb") ? "perceptual" : "hue");
}

/// Converts a number setting of a source with a function, or removes it.
template <typename Function>
void convertNumber(QJsonObject* source, const char* from, const char* to, Function convert)
{
  const QJsonValue value = source->take(from);
  if (value.isDouble())
    source->insert(to, convert(value.toDouble()));
}

void convertGradient(QJsonObject* source)
{
  centerFromMiddle(source);
  convertNumber(source, "hardness", "softness", [](double hardness) { return 1.0 - hardness; });
  const bool three = source->take("three_colors").toBool();
  source->insert("palette", three ? "three_colors" : "two_colors");
  const QJsonValue swap = source->take("swap_colors");
  if (swap.isBool())
    source->insert("reverse_colors", swap.toBool());
  blendToTransition(source);
}

void convertStripes(QJsonObject* source)
{
  // Pairs of stripes are repeats of a gradient that does not come back, in two bands.
  const double count = source->value("count").toDouble(DEFAULT_COUNT);
  source->insert("shape", LINEAR);
  source->insert("mirror", false);
  convertNumber(source, "count", "repeats", [](double value) { return value; });
  convertNumber(source, "stripe_width", "balance", [](double value) { return value; });
  if (!source->contains("balance"))
    source->insert("balance", DEFAULT_STRIPE_WIDTH);
  // The softness was in pixels of the image; it is now a share of a band.
  const double resolution = source->value("resolution").toDouble(DEFAULT_RESOLUTION);
  const double band = resolution / (count * STRIPES_PER_PAIR);
  const double pixels = source->value("softness").toDouble(DEFAULT_STRIPE_SOFTNESS);
  source->insert("softness", qBound(0.0, pixels / band, 1.0));
  source->insert("palette", "two_colors");
  blendToTransition(source);
}

void convertWaves(QJsonObject* source)
{
  // A wave is a mirrored repeat, from a crest of Color B.
  const QJsonValue shape = source->take("shape");
  const bool rings = shape.toString() == QLatin1String(WAVES_RINGS) || shape.toInt(-1) == WAVES_RINGS_VALUE;
  source->insert("shape", rings ? RADIAL : LINEAR);
  source->insert("mirror", true);
  source->insert("offset", HALF_REPEAT);
  centerFromMiddle(source);
  convertNumber(source, "count", "repeats", [](double value) { return value; });
  if (!source->contains("repeats"))
    source->insert("repeats", DEFAULT_COUNT);
  convertNumber(source, "sharpness", "softness", [](double sharpness) { return 1.0 - sharpness; });
  source->insert("palette", "two_colors");
  blendToTransition(source);
}

} // namespace

QString convertLegacyPattern(const QString& typeName, QJsonObject* source)
{
  if (typeName == QLatin1String(STRIPES))
    convertStripes(source);
  else if (typeName == QLatin1String(WAVES))
    convertWaves(source);
  else if (typeName == QLatin1String(GRADIENT))
  {
    bool legacy = false;
    for (const char* key : LEGACY_GRADIENT_KEYS)
      legacy = legacy || source->contains(QLatin1String(key));
    if (!legacy)
      return typeName;
    convertGradient(source);
  }
  else
    return typeName;
  source->insert(ProjectLabels::TYPE, QLatin1String(GRADIENT));
  return QLatin1String(GRADIENT);
}

} // namespace mmp
