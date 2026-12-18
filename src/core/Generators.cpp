/*
 * Generators.cpp
 *
 * (c) 2026 Sofian Audry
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

/// The animator that moves the rings, and the rings it moves in a cycle, as the shader
/// file names them.
const char* const FLOW_GENERATOR = "expansion";
const double FLOW_CYCLE_RINGS = 12.0;

/// The setting of the number of rings.
const char* const RINGS = "rings";

/// Two geometry settings closer than this are equal, for matching a preset.
const double PRESET_TOLERANCE = 1e-6;

/// The settings that make the geometry, in the order of the presets.
const char* const GEOMETRY_SETTINGS[] = { "segments", "rings", "twist", "smoothness" };

/// The setting before which the presets are shown.
const char* const FIRST_GEOMETRY_SETTING = "segments";

/// A shortcut that sets the four geometry settings.
struct GeometryPreset
{
  const char* id;
  int segments;
  double rings;
  double twist;
  double smoothness;
};

const GeometryPreset GEOMETRY_PRESETS[] = {
  { "segments",              12, 0.0,  0.0, 0.0 },
  { "continuous_wheel",      12, 0.0,  0.0, 1.0 },
  { "spiral",                 6, 0.0,  0.5, 0.0 },
  { "reverse_spiral",         6, 0.0, -0.5, 0.0 },
  { "concentric_rings",       1, 8.0,  0.0, 0.0 },
  { "checkerboard",          12, 6.0,  0.0, 0.0 },
  { "twisted_checkerboard",  12, 6.0,  0.5, 0.0 },
};

/// The geometry settings of the projects saved before segments, rings and twist, which
/// read the radial divisions as rings or as a twist, and blended bands with cells.
const char* const FORMER_ANGULAR_DIVISIONS = "angular_divisions";
const char* const FORMER_RADIAL_DIVISIONS = "radial_divisions";
const char* const FORMER_GRID_BLEND = "grid_blend";

/// The former default number of angular divisions.
const int FORMER_DEFAULT_ANGULAR_DIVISIONS = 12;

/// From this grid blend, a former geometry showed mostly cells rather than bands.
const double FORMER_CELLS_BLEND = 0.5;

/// Returns obj with its former geometry settings, if any, turned into segments, rings and a
/// twist that draw the same pattern, or the nearest one: bands of several segments were
/// spirals, wound by the radial divisions; without segments, or as cells, the radial
/// divisions were rings. A setting given under its new name is kept.
QJsonObject withCurrentGeometry(QJsonObject obj)
{
  const QString angularKey = QLatin1String(FORMER_ANGULAR_DIVISIONS);
  const QString radialKey = QLatin1String(FORMER_RADIAL_DIVISIONS);
  const QString blendKey = QLatin1String(FORMER_GRID_BLEND);
  if (!obj.contains(angularKey) && !obj.contains(radialKey) && !obj.contains(blendKey))
    return obj;
  const int angular = qMax(0, obj.take(angularKey).toInt(FORMER_DEFAULT_ANGULAR_DIVISIONS));
  const double radial = obj.take(radialKey).toDouble(0.0);
  const double blend = obj.take(blendKey).toDouble(0.0);
  const bool asRings = angular == 0 || blend >= FORMER_CELLS_BLEND;
  if (!obj.contains(QLatin1String("segments")))
    obj.insert(QLatin1String("segments"), qMax(1, angular));
  if (!obj.contains(QLatin1String("rings")))
    obj.insert(QLatin1String("rings"), asRings ? std::fabs(radial) : 0.0);
  if (!obj.contains(QLatin1String("twist")))
    obj.insert(QLatin1String("twist"), asRings ? 0.0 : radial / angular);
  return obj;
}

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
    { QStringLiteral("twisted_checkerboard"), ColorWheelGenerator::tr("Twisted Checkerboard") },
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
  // The speed of the flow, which depends on the rings: the base class could not read it.
  _advanceGenerators();

  connect(this, &Element::settingChanged, this, [this](uid, const QString& path) {
    // The flow keeps the place it reached, and takes the speed of the new number of rings.
    if (path == QLatin1String(RINGS))
      _advanceGenerators();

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

double ColorWheelGenerator::_rateFactor(const QString& generatorName) const
{
  if (generatorName != QLatin1String(FLOW_GENERATOR))
    return 1.0;
  // The flow is given in radii per minute; a cycle moves the rings by FLOW_CYCLE_RINGS
  // rings, each 1 / rings of the radius wide.
  const Setting* rings = settings()->find(QLatin1String(RINGS));
  return rings ? rings->effectiveValue().toDouble() / FLOW_CYCLE_RINGS : 0.0;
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
    if (preset.segments == int(values.at(0)) &&
        std::fabs(preset.rings - values.at(1)) < PRESET_TOLERANCE &&
        std::fabs(preset.twist - values.at(2)) < PRESET_TOLERANCE &&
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
    _setGeometryValues({ double(preset.segments), preset.rings, preset.twist, preset.smoothness });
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
  IsfGenerator::read(withCurrentGeometry(obj));
  // The geometry read is the user's own only when it matches no preset.
  _customGeometry.clear();
  _followGeometry();
}

ColorGenerator::ColorGenerator(int id)
  : ShaderGenerator(id, DEFAULT_COLOR_SIZE, RectangularImage)
{
  settings()->addSetting(SettingInfo::color("color", tr("Color"))
                         .defaultValue(DEFAULT_GENERATOR_COLOR)
                         .editableAlpha()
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
