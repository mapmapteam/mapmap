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

#include <QJsonArray>

namespace mmp {

namespace {

const char* const GRADIENT = "mapmap.shaders:gradient.fs";

/// Settings that only the Gradient before the palette had.
const char* const LEGACY_GRADIENT_KEYS[] = { "hardness", "three_colors", "swap_colors", "blend" };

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

} // namespace

QString convertLegacyPattern(const QString& typeName, QJsonObject* source)
{
  if (typeName != QLatin1String(GRADIENT))
    return typeName;
  bool legacy = false;
  for (const char* key : LEGACY_GRADIENT_KEYS)
    legacy = legacy || source->contains(QLatin1String(key));
  if (legacy)
    convertGradient(source);
  return typeName;
}

} // namespace mmp
