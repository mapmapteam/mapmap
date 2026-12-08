/*
 * EffectDrag.h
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

#ifndef EFFECTDRAG_H
#define EFFECTDRAG_H

#include <functional>

#include <QMimeData>
#include <QString>

#include "Link.h"

namespace mmp {

/**
 * The row of an effect dragged in the list of layers or in the list of sources: the element
 * that has the effect, and the effect. Both lists take it, so that an effect goes from a layer
 * to a source and back.
 */
struct EffectDrag {
  /// The kind of the element that has the effect: a source, a layer or a group.
  LinkTarget::ElementKind element = LinkTarget::LayerElement;

  /// The id of that element.
  uid elementId = NULL_UID;

  /// The id of the effect.
  uid effectId = NULL_UID;

  /// The type of the data of a dragged effect.
  static const QString MIME_TYPE;

  /// Returns new data that carries this effect, for a drag.
  QMimeData* toMimeData() const;

  /// Reads the effect carried by the data of a drag; returns false when there is none.
  static bool fromMimeData(const QMimeData* data, EffectDrag* drag);
};

/**
 * Tells whether a dragged effect may be dropped on a source, a layer or a group: given by the main
 * window, which knows the effects and where they can be drawn.
 */
typedef std::function<bool(const EffectDrag& drag, LinkTarget::ElementKind element, uid elementId)>
    EffectDropFilter;

}

Q_DECLARE_METATYPE(mmp::EffectDrag)

#endif // EFFECTDRAG_H
