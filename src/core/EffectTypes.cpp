/*
 * EffectTypes.cpp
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

#include "EffectTypes.h"

namespace mmp {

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

Effect* EffectTypeRegistry::create(const QString& id, uid effectId) const
{
  const EffectTypeInfo* type = find(id);
  return (type && type->create) ? type->create(effectId) : nullptr;
}

} // namespace mmp
