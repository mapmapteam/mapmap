/*
 * BlendMode.cpp
 *
 * (c) 2026 Alexandre Quessy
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

#include "BlendMode.h"

#include <QCoreApplication>

namespace mmp {

namespace {

/// What the program knows of a mode: its id, its name, and what it does.
struct BlendModeText
{
  const char* id;
  const char* label;
  const char* description;
};

/// The context of the translations.
const char* const CONTEXT = "BlendMode";

// In the order of BlendMode. The second sentence says what the mode gives over black, as on a
// projector where nothing is drawn: a layer that disappears there is not a fault.
const BlendModeText MODES[BLEND_MODE_COUNT] = {
  { "normal", QT_TRANSLATE_NOOP("BlendMode", "Normal"),
    QT_TRANSLATE_NOOP("BlendMode", "The layer covers what is under it, as its transparency says. "
                                   "Over black: the layer as it is.") },
  { "multiply", QT_TRANSLATE_NOOP("BlendMode", "Multiply"),
    QT_TRANSLATE_NOOP("BlendMode", "Darkens what is under the layer; white in the layer changes nothing. "
                                   "Over black, or with nothing under it: black, the layer disappears.") },
  { "screen", QT_TRANSLATE_NOOP("BlendMode", "Screen"),
    QT_TRANSLATE_NOOP("BlendMode", "Lightens what is under the layer; black in the layer changes nothing. "
                                   "Over black: the layer as it is.") },
  { "add", QT_TRANSLATE_NOOP("BlendMode", "Add"),
    QT_TRANSLATE_NOOP("BlendMode", "Adds the light of the layer to the light under it, and quickly reaches white. "
                                   "Over black: the layer as it is.") },
  { "overlay", QT_TRANSLATE_NOOP("BlendMode", "Overlay"),
    QT_TRANSLATE_NOOP("BlendMode", "Strengthens the contrast: darkens the dark parts under the layer and lightens "
                                   "the light ones. Over black: black, the layer disappears.") },
  { "soft_light", QT_TRANSLATE_NOOP("BlendMode", "Soft Light"),
    QT_TRANSLATE_NOOP("BlendMode", "Like Overlay, more gently. Over black: black, the layer disappears.") },
  { "color", QT_TRANSLATE_NOOP("BlendMode", "Color"),
    QT_TRANSLATE_NOOP("BlendMode", "The hue and the saturation of the layer, on the brightness of what is under it. "
                                   "Over black: black, the layer disappears.") },
  { "luminosity", QT_TRANSLATE_NOOP("BlendMode", "Luminosity"),
    QT_TRANSLATE_NOOP("BlendMode", "The brightness of the layer, with the colours of what is under it. "
                                   "Over black: the layer in grey.") },
  { "difference", QT_TRANSLATE_NOOP("BlendMode", "Difference"),
    QT_TRANSLATE_NOOP("BlendMode", "The gap between the layer and what is under it; white in the layer inverts it. "
                                   "Over black: the layer as it is.") },
};

}

QString blendModeId(BlendMode mode)
{
  const int index = int(mode);
  if (index < 0 || index >= BLEND_MODE_COUNT)
    return QString::fromLatin1(MODES[int(BlendMode::Normal)].id);
  return QString::fromLatin1(MODES[index].id);
}

BlendMode blendModeFromId(const QString& id, bool* ok)
{
  for (int index = 0; index < BLEND_MODE_COUNT; index++)
  {
    if (id == QLatin1String(MODES[index].id))
    {
      if (ok)
        *ok = true;
      return BlendMode(index);
    }
  }
  if (ok)
    *ok = false;
  return BlendMode::Normal;
}

QList<SettingOption> blendModeOptions()
{
  QList<SettingOption> options;
  for (const BlendModeText& mode : MODES)
    options << SettingOption{ QString::fromLatin1(mode.id),
                              QCoreApplication::translate(CONTEXT, mode.label),
                              QCoreApplication::translate(CONTEXT, mode.description) };
  return options;
}

}
