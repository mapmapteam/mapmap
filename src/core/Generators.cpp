/*
 * Generators.cpp
 *
 * (c) 2026 MapMap contributors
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


#include "Generators.h"

#include <QPixmap>
#include <cmath>
#include <iterator>

namespace mmp {

namespace {

/// Default colour of a colour generator: a mid grey.
const QColor DEFAULT_GENERATOR_COLOR(128, 128, 128);

/// Returns an empty icon-sized pixmap and a painter on it.
QPixmap iconPixmap(const QColor& fill)
{
  QPixmap pixmap(MM::MAPPING_LIST_ICON_SIZE, MM::MAPPING_LIST_ICON_SIZE);
  pixmap.fill(fill);
  return pixmap;
}

/// Returns the colour value of a setting of a source.
QColor colorSetting(const Source* source, const QString& id)
{
  const Setting* setting = source->settings()->find(id);
  return setting ? setting->value().value<QColor>() : QColor();
}

} // namespace

const QString ColorWheelGenerator::SHADER_ID = QStringLiteral("mapmap.shaders:color-wheel.fs");
const QString ColorWheelGenerator::CUSTOM_GEOMETRY = QStringLiteral("custom");

namespace {

/// Two geometry settings closer than this are equal, for matching a preset.
const double PRESET_TOLERANCE = 1e-6;

/// The settings that make the geometry, in the order of the presets.
const char* const GEOMETRY_SETTINGS[] = { "angular_divisions", "radial_divisions", "grid_blend", "smoothness" };

/// The setting before which the presets are shown.
const char* const FIRST_GEOMETRY_SETTING = "angular_divisions";

/// A shortcut that sets the four geometry settings.
struct GeometryPreset
{
  const char* id;
  int angularDivisions;
  double radialDivisions;
  double gridBlend;
  double smoothness;
};

const GeometryPreset GEOMETRY_PRESETS[] = {
  { "segments",         12,  0.0, 0.0, 0.0 },
  { "continuous_wheel", 12,  0.0, 0.0, 1.0 },
  { "spiral",            6,  4.0, 0.0, 0.0 },
  { "reverse_spiral",    6, -4.0, 0.0, 0.0 },
  { "concentric_rings",  0,  8.0, 0.0, 0.0 },
  { "checkerboard",     12,  6.0, 1.0, 0.0 },
};

/// Returns the geometry presets, custom included, as the options of a Choice setting.
QList<SettingOption> geometryOptions()
{
  return {
    { QStringLiteral("segments"),         ColorWheelGenerator::tr("Segments") },
    { QStringLiteral("continuous_wheel"), ColorWheelGenerator::tr("Continuous Wheel") },
    { QStringLiteral("spiral"),           ColorWheelGenerator::tr("Spiral") },
    { QStringLiteral("reverse_spiral"),   ColorWheelGenerator::tr("Reverse Spiral") },
    { QStringLiteral("concentric_rings"), ColorWheelGenerator::tr("Concentric Rings") },
    { QStringLiteral("checkerboard"),     ColorWheelGenerator::tr("Checkerboard") },
    { ColorWheelGenerator::CUSTOM_GEOMETRY, ColorWheelGenerator::tr("Custom") },
  };
}

} // namespace

ColorWheelGenerator::ColorWheelGenerator(const ShaderPtr& shader, uid id)
  : IsfGenerator(shader, id, [this](SettingGroup* root, const QString& inputName) {
      _declarePreset(this, root, inputName);
    }),
    _applyingGeometry(false)
{
  _followGeometry();

  connect(this, &Element::settingChanged, this, [this](uid, const QString& path) {
    // The preset shown follows the geometry, however it was changed, except while a
    // preset or the custom geometry is applied.
    for (const char* id : GEOMETRY_SETTINGS)
      if (path == QLatin1String(id) && !_applyingGeometry)
      {
        _followGeometry();
        if (Setting* preset = settings()->find("geometry"))
          preset->notifyChanged();
      }
  });
}

void ColorWheelGenerator::_declarePreset(ColorWheelGenerator* self, SettingGroup* root, const QString& inputName)
{
  if (inputName != QLatin1String(FIRST_GEOMETRY_SETTING))
    return;
  // In the group of the geometry settings, as the file names it.
  QString group;
  for (const IsfShader::Input& input : self->shader().inputs())
    if (input.name == inputName)
      group = input.setting.displayGroup();
  // Called while IsfGenerator is constructed: the functions only keep self, for later.
  root->addSetting(SettingInfo::choice("geometry", tr("Preset"), geometryOptions())
                   .notStored()
                   .displayGroup(group)
                   .description(tr("Sets the four geometry settings to a usual pattern; Custom brings back the last ones of your own.")))
      ->bind([self]() { return QVariant(self->_geometryId); },
             [self](const QVariant& value) { self->_selectGeometry(value.toString()); return true; });
}

QString ColorWheelGenerator::geometryPreset() const
{
  const QVector<double> values = _geometryValues();
  if (values.size() != int(std::size(GEOMETRY_SETTINGS)))
    return CUSTOM_GEOMETRY;
  for (const GeometryPreset& preset : GEOMETRY_PRESETS)
    if (preset.angularDivisions == int(values.at(0)) &&
        std::fabs(preset.radialDivisions - values.at(1)) < PRESET_TOLERANCE &&
        std::fabs(preset.gridBlend - values.at(2)) < PRESET_TOLERANCE &&
        std::fabs(preset.smoothness - values.at(3)) < PRESET_TOLERANCE)
      return QString::fromLatin1(preset.id);
  return CUSTOM_GEOMETRY;
}

QVector<double> ColorWheelGenerator::_geometryValues() const
{
  // An edited file may lack a geometry setting: then no preset matches.
  QVector<double> values;
  for (const char* id : GEOMETRY_SETTINGS)
    if (const Setting* setting = settings()->find(id))
      values.append(setting->value().toDouble());
  return values;
}

void ColorWheelGenerator::_setGeometryValues(const QVector<double>& values)
{
  _applyingGeometry = true;
  int index = 0;
  for (const char* id : GEOMETRY_SETTINGS)
  {
    if (Setting* setting = settings()->find(id))
      setting->setValue(values.value(index));
    index++;
  }
  _applyingGeometry = false;
}

void ColorWheelGenerator::_selectGeometry(const QString& id)
{
  if (id == CUSTOM_GEOMETRY)
  {
    // The geometry of the user's own, if any; otherwise the current one, to change.
    if (!_customGeometry.isEmpty())
      _setGeometryValues(_customGeometry);
    _geometryId = CUSTOM_GEOMETRY;
    return;
  }
  for (const GeometryPreset& preset : GEOMETRY_PRESETS)
  {
    if (id != QLatin1String(preset.id))
      continue;
    _setGeometryValues({ double(preset.angularDivisions), preset.radialDivisions,
                         preset.gridBlend, preset.smoothness });
    _geometryId = id;
    return;
  }
}

void ColorWheelGenerator::_followGeometry()
{
  _geometryId = geometryPreset();
  if (_geometryId == CUSTOM_GEOMETRY)
    _customGeometry = _geometryValues();
}

void ColorWheelGenerator::read(const QJsonObject& obj)
{
  IsfGenerator::read(obj);
  // The geometry read is the user's own only when it matches no preset.
  _customGeometry.clear();
  _followGeometry();
}

ColorGenerator::ColorGenerator(int id)
  : ShaderGenerator(id, DEFAULT_COLOR_SIZE)
{
  settings()->addSetting(SettingInfo::color("color", tr("Color"))
                         .defaultValue(DEFAULT_GENERATOR_COLOR)
                         .description(tr("The colour of the whole image, transparency included.")));
  _addShaderInput("color");
}

ColorGenerator::ColorGenerator(const QColor& color, uid id)
  : ColorGenerator(int(id))
{
  settings()->find("color")->setValue(color);
}

QColor ColorGenerator::color() const
{
  return colorSetting(this, "color");
}

QString ColorGenerator::_fragmentShader() const
{
  return QStringLiteral(
    "void main() {\n"
    "  gl_FragColor = color;\n"
    "}\n");
}

QIcon ColorGenerator::getIcon() const
{
  return QIcon(iconPixmap(color()));
}

} // namespace mmp
