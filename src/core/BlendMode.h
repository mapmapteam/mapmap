/*
 * BlendMode.h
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

#ifndef BLEND_MODE_H_
#define BLEND_MODE_H_

#include <QList>
#include <QString>

#include "Setting.h"

namespace mmp {

/**
 * How the image of a layer mixes with what is already drawn under it.
 *
 * The value of each mode is the number the shaders know it by (see ShapeRenderer), and its
 * place in the menus: add a mode at the end. Normal covers what is under the layer as its
 * transparency says; every other mode reads what is under it first.
 */
enum class BlendMode {
  Normal = 0,
  Multiply,
  Screen,
  Add,
  Overlay,
  SoftLight,
  Color,
  Luminosity,
  Difference
};

/// The number of blend modes, Normal included.
const int BLEND_MODE_COUNT = int(BlendMode::Difference) + 1;

/// Returns the id of a mode, as written in projects and sent by OSC: "normal", "soft_light"…
QString blendModeId(BlendMode mode);

/**
 * Returns the mode of an id, or Normal when the id names none.
 *
 * @param ok set to whether the id names a mode, when not null
 */
BlendMode blendModeFromId(const QString& id, bool* ok = nullptr);

/// Returns the options of the setting of a layer, translated, in the order of BlendMode:
/// the name of each mode, and a sentence saying what it does and what it gives over black.
QList<SettingOption> blendModeOptions();

}

#endif /* BLEND_MODE_H_ */
