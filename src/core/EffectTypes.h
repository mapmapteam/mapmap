/*
 * EffectTypes.h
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

#ifndef EFFECTTYPES_H_
#define EFFECTTYPES_H_

#include <functional>

#include <QList>
#include <QString>

#include "UidAllocator.h"

namespace mmp {

class Effect;
class Element;

/**
 * Describes a kind of effect once: its type in project files, its name, and how it is made.
 * One kind serves both places, a source and a layer.
 */
struct EffectTypeInfo
{
  /// The type of the effect in project files, such as "mapmap.shaders:color-adjustment.fs".
  QString id;

  /// Returns the translated name of the kind of effect, such as "Color Adjustment".
  std::function<QString()> name;

  /// Returns one translated sentence saying what the effect does; none when unset.
  std::function<QString()> description;

  /// The family of the effect in the menus, as its file names it, such as "Color"; empty when
  /// it has none.
  QString family;

  /// Returns the translated name of the family; the family itself when unset.
  std::function<QString()> familyName;

  /// Makes an effect of this kind with the given id, or returns nullptr when it cannot.
  std::function<Effect*(uid)> create;
};

/// The kinds of effects of one family, as the menus show them.
struct EffectFamily
{
  /// The family as the files name it, such as "Color"; empty for the effects that have none.
  QString id;

  /// The translated name of the family.
  QString name;

  /// The kinds of effects of the family, by name.
  QList<const EffectTypeInfo*> types;
};

/**
 * The kinds of effects MapMap can draw, by the type they have in project files. The shaders
 * shipped with MapMap that read an image are registered here by ShaderLibrary.
 */
class EffectTypeRegistry
{
public:
  /// Returns the registry.
  static EffectTypeRegistry& instance();

  /// Adds a kind of effect, or replaces the one that has the same id.
  void add(const EffectTypeInfo& info);

  /// Removes the kind of effect of the given id.
  void remove(const QString& id);

  /// Returns the kind of effect of the given type, or nullptr.
  const EffectTypeInfo* find(const QString& id) const;

  /// Returns the kinds of effects, in the order they were registered.
  QList<const EffectTypeInfo*> types() const;

  /// Returns the kinds of effects by family: the families of the shipped effects first, in the
  /// order of SHIPPED_FAMILIES, then the others by name, then the effects that have no family.
  /// The effects of a family are sorted by name.
  QList<EffectFamily> families() const;

  /// The families of the shipped effects, in the order of the menus.
  static const QStringList SHIPPED_FAMILIES;

  /// Makes an effect of the given type, or returns nullptr when the type is unknown or the
  /// effect cannot be made.
  Effect* create(const QString& id, uid effectId) const;

  /// Returns whether an effect of the given type, once made, would be drawn by an element:
  /// false when the type is unknown, or when the element would keep it without drawing it,
  /// as a group does with an effect that reads other pixels than its own.
  bool canDraw(const QString& id, const Element& element) const;

private:
  EffectTypeRegistry() {}

  QList<EffectTypeInfo> _types;
};

} // namespace mmp

#endif /* EFFECTTYPES_H_ */
