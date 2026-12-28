/*
 * Generators.h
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


#ifndef GENERATORS_H_
#define GENERATORS_H_

#include "Generator.h"
#include "IsfGenerator.h"

namespace mmp {

/**
 * Colour wheels, spirals, concentric rings and polar checkerboards: the shader file
 * color-wheel.fs, shipped with MapMap, and presets of its geometry.
 *
 * The shader does everything but the presets, which set its four geometry settings at
 * once: ISF has no way to say them yet. Its rotation comes from a time base, so that a
 * change of speed or direction never makes it jump.
 */
class ColorWheelGenerator : public IsfGenerator
{
  Q_OBJECT

public:
  /// Identifier of the shader file.
  static const QString SHADER_ID;

  /// Id of the geometry that matches no preset.
  static const QString CUSTOM_GEOMETRY;

  /// Makes a colour wheel of the shader read from color-wheel.fs.
  ColorWheelGenerator(const ShaderPtr& shader, uid id = NULL_UID);

  /// Returns the id of the geometry preset that the geometry settings match, or
  /// CUSTOM_GEOMETRY. The Preset setting may show Custom while they match a preset, after
  /// Custom was chosen.
  QString geometryPreset() const;

  /// Reads the settings; the angular and radial divisions and the grid blend of former
  /// projects become segments, rings and a twist. The geometry read is remembered as the
  /// custom one when it matches no preset.
  void read(const QJsonObject& obj) override;

protected:
  /// The flow moves the rings at the same speed whatever their number: its cycles, of
  /// FLOW_CYCLE_RINGS rings each, go by faster when there are more rings.
  double _rateFactor(const QString& generatorName) const override;

private:
  /// Declares the setting of the presets of self, before its first geometry setting.
  static void _declarePreset(ColorWheelGenerator* self, SettingGroup* root, const QString& inputName);

  /// Applies a geometry preset. CUSTOM_GEOMETRY brings back the last geometry of the
  /// user's own, or keeps the current one when there is none. Nothing for an unknown id.
  void _selectGeometry(const QString& id);

  /// Shows the preset that the geometry matches, and remembers it when it is custom.
  void _followGeometry();

  /// Returns, and sets, the four geometry settings, in the order of GEOMETRY_SETTINGS.
  QVector<double> _geometryValues() const;
  void _setGeometryValues(const QVector<double>& values);

  /// The preset shown, and the last geometry of the user's own (empty when none).
  QString _geometryId;
  QVector<double> _customGeometry;

  /// Set while a preset or the custom geometry is applied.
  bool _applyingGeometry;
};

/// A plain colour, alpha included, that shapes read as an image.
class ColorGenerator : public ShaderGenerator
{
  Q_OBJECT

public:
  /// Size of a colour's image, in pixels: a plain colour looks the same at any size, read at
  /// its nearest pixel, so that its edges stay sharp.
  static const int DEFAULT_COLOR_SIZE = 4;

  Q_INVOKABLE ColorGenerator(int id = NULL_UID);
  /// Returns its type in project files.
  QString typeName() const override { return ProjectTypes::COLOR_GENERATOR; }

  /// Creates a colour generator of the given colour.
  ColorGenerator(const QColor& color, uid id = NULL_UID);

  virtual QString generatorName() const { return tr("Color"); }
  virtual QIcon getIcon() const;

  /// Returns the colour.
  QColor color() const;

protected:
  virtual QString _fragmentShader() const;

  /// Read at the nearest pixel: blending the pixels of a small image with the transparent
  /// around it would blur its edges.
  bool _readsNearestPixel() const override { return true; }
};

} // namespace mmp

#endif /* GENERATORS_H_ */
