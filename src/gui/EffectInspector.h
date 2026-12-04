/*
 * EffectInspector.h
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

#ifndef EFFECTINSPECTOR_H
#define EFFECTINSPECTOR_H

#include <QPointer>

#include "Element.h"
#include "Inspector.h"
#include "Link.h"

namespace mmp {

/**
 * The inspector of the effect of a source or a layer: one page made of the settings of the
 * effect, rooted at the settings of its owner so that its rows have the paths of OSC, links
 * and projects ("effect/<id>/<setting>"). It follows the values and the structure of those
 * settings, and empties itself when the effect is taken from its owner or the owner goes.
 */
class EffectInspector : public Inspector
{
  Q_OBJECT

public:
  /// Creates an inspector that shows no effect.
  explicit EffectInspector(QWidget* parent = nullptr);

  /**
   * Shows the effect effectId of owner, of the given kind, with notice above its rows (such as
   * the number of layers that a source touches), or nothing when owner has no such effect.
   */
  void showEffect(Element* owner, LinkTarget::ElementKind kind, uid effectId, const QString& notice);

  /// Shows no effect.
  void clearEffect();

  /// Returns whether an effect is shown.
  bool hasEffect() const { return effectPage() != nullptr; }

  /// Returns the kind of the owner of the effect shown.
  LinkTarget::ElementKind elementKind() const { return _kind; }

  /// Returns the id of the owner of the effect shown, or NULL_UID.
  uid elementId() const { return _ownerId; }

  /// Returns the id of the effect shown, or NULL_UID.
  uid effectId() const { return _effectId; }

  /// Returns the page of the effect shown, or nullptr.
  InspectorPage* effectPage() const { return pageCount() > 0 ? page(0) : nullptr; }

private:
  QPointer<Element> _owner;
  LinkTarget::ElementKind _kind;
  uid _ownerId;
  uid _effectId;
  QList<QMetaObject::Connection> _connections;
};

}

#endif // EFFECTINSPECTOR_H
