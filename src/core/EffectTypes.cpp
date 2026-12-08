/*
 * EffectTypes.cpp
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

#include "EffectTypes.h"

#include <algorithm>

#include <QScopedPointer>

#include "Effect.h"
#include "Element.h"

namespace mmp {

const QStringList EffectTypeRegistry::SHIPPED_FAMILIES = { "Color", "Keying", "Geometry", "Stylize" };

namespace {

/// Returns the translated name of a kind of effect, or its type when it has none.
QString nameOf(const EffectTypeInfo* type)
{
  return type->name ? type->name() : type->id;
}

} // namespace

EffectTypeRegistry& EffectTypeRegistry::instance()
{
  static EffectTypeRegistry registry;
  return registry;
}

void EffectTypeRegistry::add(const EffectTypeInfo& info)
{
  for (EffectTypeInfo& type : _types)
  {
    if (type.id == info.id)
    {
      type = info;
      return;
    }
  }
  _types.append(info);
}

void EffectTypeRegistry::remove(const QString& id)
{
  for (int i = 0; i < _types.size(); i++)
  {
    if (_types.at(i).id == id)
    {
      _types.removeAt(i);
      return;
    }
  }
}

const EffectTypeInfo* EffectTypeRegistry::find(const QString& id) const
{
  for (const EffectTypeInfo& type : _types)
    if (type.id == id)
      return &type;
  return nullptr;
}

QList<const EffectTypeInfo*> EffectTypeRegistry::types() const
{
  QList<const EffectTypeInfo*> found;
  for (const EffectTypeInfo& type : _types)
    found.append(&type);
  return found;
}

QList<EffectFamily> EffectTypeRegistry::families() const
{
  QList<EffectFamily> families;
  for (const EffectTypeInfo& type : _types)
  {
    EffectFamily* family = nullptr;
    for (EffectFamily& candidate : families)
      if (candidate.id == type.family)
        family = &candidate;
    if (!family)
    {
      families.append({ type.family, type.familyName ? type.familyName() : type.family, {} });
      family = &families.last();
    }
    family->types.append(&type);
  }

  for (EffectFamily& family : families)
    std::sort(family.types.begin(), family.types.end(), [](const EffectTypeInfo* a, const EffectTypeInfo* b) {
      return QString::localeAwareCompare(nameOf(a), nameOf(b)) < 0;
    });

  // The shipped families in their order, then the others by name, then no family.
  auto rank = [](const EffectFamily& family) {
    if (family.id.isEmpty())
      return int(SHIPPED_FAMILIES.size()) + 1;
    const qsizetype shipped = SHIPPED_FAMILIES.indexOf(family.id);
    return shipped >= 0 ? int(shipped) : int(SHIPPED_FAMILIES.size());
  };
  std::stable_sort(families.begin(), families.end(), [&rank](const EffectFamily& a, const EffectFamily& b) {
    if (rank(a) != rank(b))
      return rank(a) < rank(b);
    return QString::localeAwareCompare(a.name, b.name) < 0;
  });
  return families;
}

Effect* EffectTypeRegistry::create(const QString& id, uid effectId) const
{
  const EffectTypeInfo* type = find(id);
  return (type && type->create) ? type->create(effectId) : nullptr;
}

bool EffectTypeRegistry::canDraw(const QString& id, const Element& element) const
{
  // Made to be asked, then forgotten: its id goes back to the others.
  QScopedPointer<Effect> probe(create(id, NULL_UID));
  return !probe.isNull() && element.canDrawEffect(*probe);
}

} // namespace mmp
