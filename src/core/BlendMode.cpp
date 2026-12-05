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

// The formulas of the separable modes, and of Color and Luminosity by the weights 0.3, 0.59
// and 0.11, are those of the compositing of the W3C (https://www.w3.org/TR/compositing-1/).
// b is what is under the layer, s the layer. The numbers of the modes are those of BlendMode.
const char* const BLEND_FUNCTIONS =
  "uniform sampler2D mm_backdrop;\n"
  "uniform vec2 mm_backdropSize;\n"
  "uniform int mm_blendMode;\n"
  "float mm_lum(vec3 c) { return dot(c, vec3(0.3, 0.59, 0.11)); }\n"
  "vec3 mm_clipColor(vec3 c) {\n"
  "  float l = mm_lum(c);\n"
  "  float n = min(min(c.r, c.g), c.b);\n"
  "  float x = max(max(c.r, c.g), c.b);\n"
  "  if (n < 0.0) c = l + (c - l) * l / max(l - n, 1e-5);\n"
  "  if (x > 1.0) c = l + (c - l) * (1.0 - l) / max(x - l, 1e-5);\n"
  "  return c;\n"
  "}\n"
  "vec3 mm_setLum(vec3 c, float l) { return mm_clipColor(c + (l - mm_lum(c))); }\n"
  "float mm_softLight(float b, float s) {\n"
  "  if (s <= 0.5) return b - (1.0 - 2.0 * s) * b * (1.0 - b);\n"
  "  float d = b <= 0.25 ? ((16.0 * b - 12.0) * b + 4.0) * b : sqrt(b);\n"
  "  return b + (2.0 * s - 1.0) * (d - b);\n"
  "}\n"
  "float mm_overlay(float b, float s) {\n"
  "  return b <= 0.5 ? 2.0 * s * b : 1.0 - 2.0 * (1.0 - s) * (1.0 - b);\n"
  "}\n"
  "vec4 mm_blend(vec4 layer) {\n"
  "  vec3 b = texture2D(mm_backdrop, gl_FragCoord.xy / mm_backdropSize).rgb;\n"
  "  vec3 s = layer.rgb;\n"
  "  vec3 r = s;\n"
  "  if (mm_blendMode == 1) r = b * s;\n"
  "  else if (mm_blendMode == 2) r = b + s - b * s;\n"
  "  else if (mm_blendMode == 3) r = b + s;\n"
  "  else if (mm_blendMode == 4) r = vec3(mm_overlay(b.r, s.r), mm_overlay(b.g, s.g), mm_overlay(b.b, s.b));\n"
  "  else if (mm_blendMode == 5) r = vec3(mm_softLight(b.r, s.r), mm_softLight(b.g, s.g), mm_softLight(b.b, s.b));\n"
  "  else if (mm_blendMode == 6) r = mm_setLum(s, mm_lum(b));\n"
  "  else if (mm_blendMode == 7) r = mm_setLum(b, mm_lum(s));\n"
  "  else if (mm_blendMode == 8) r = abs(b - s);\n"
  "  return vec4(clamp(r, 0.0, 1.0), layer.a);\n"
  "}\n";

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

const char* blendShaderFunctions()
{
  return BLEND_FUNCTIONS;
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
