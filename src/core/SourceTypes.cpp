/*
 * SourceTypes.cpp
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

#include "SourceTypes.h"

#include "Generators.h"
#include "Source.h"

#include <algorithm>

namespace mmp {

SourceTypeRegistry& SourceTypeRegistry::instance()
{
  static SourceTypeRegistry registry;
  return registry;
}

SourceTypeRegistry::SourceTypeRegistry()
{
  _addBuiltinTypes();
}

void SourceTypeRegistry::_addBuiltinTypes()
{
  add(SourceTypeInfo::ofClass<mmp::Video>(QStringLiteral("Video"), SourceTypeInfo::Video,
                                          []() { return Source::tr("Video"); }));
  add(SourceTypeInfo::ofClass<Camera>(QStringLiteral("Camera"), SourceTypeInfo::Video,
                                      []() { return Source::tr("Camera"); }));
  add(SourceTypeInfo::ofClass<mmp::Image>(QStringLiteral("Image"), SourceTypeInfo::Image,
                                          []() { return Source::tr("Image"); }));

  // Generators, in the order of the Add Generator menu.
  SourceTypeInfo checker = SourceTypeInfo::ofClass<CheckerGenerator>(
      QStringLiteral("CheckerGenerator"), SourceTypeInfo::Generator, []() { return CheckerGenerator::tr("Checker"); });
  checker.menuText = []() { return CheckerGenerator::tr("&Checker"); };
  checker.toolTip = []() { return CheckerGenerator::tr("Add a checkerboard generator"); };
  checker.menuOrder = CHECKER_MENU_ORDER;
  add(checker);

  SourceTypeInfo grid = SourceTypeInfo::ofClass<GridGenerator>(
      QStringLiteral("GridGenerator"), SourceTypeInfo::Generator, []() { return GridGenerator::tr("Grid"); });
  grid.menuText = []() { return GridGenerator::tr("&Grid"); };
  grid.toolTip = []() { return GridGenerator::tr("Add a grid generator"); };
  grid.menuOrder = GRID_MENU_ORDER;
  add(grid);

  SourceTypeInfo wheel = SourceTypeInfo::ofClass<ColorWheelGenerator>(
      QStringLiteral("ColorWheelGenerator"), SourceTypeInfo::Generator, []() { return ColorWheelGenerator::tr("Color Wheel"); });
  wheel.menuText = []() { return ColorWheelGenerator::tr("Color &Wheel"); };
  wheel.toolTip = []() { return ColorWheelGenerator::tr("Add a generator of colour wheels, spirals, rings and polar checkerboards"); };
  wheel.menuOrder = COLOR_WHEEL_MENU_ORDER;
  add(wheel);

  SourceTypeInfo color = SourceTypeInfo::ofClass<ColorGenerator>(
      QStringLiteral("ColorGenerator"), SourceTypeInfo::Generator, []() { return ColorGenerator::tr("Color"); });
  color.menuText = []() { return ColorGenerator::tr("C&olor"); };
  color.toolTip = []() { return ColorGenerator::tr("Add a plain color generator"); };
  color.shortcut = QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_A);
  color.menuOrder = COLOR_MENU_ORDER;
  add(color);
}

void SourceTypeRegistry::add(const SourceTypeInfo& info)
{
  for (SourceTypeInfo& type : _types)
  {
    if (type.id == info.id)
    {
      type = info;
      return;
    }
  }
  _types.append(info);
}

void SourceTypeRegistry::remove(const QString& id)
{
  for (int i = 0; i < _types.size(); i++)
  {
    if (_types.at(i).id == id)
    {
      _types.removeAt(i);
      break;
    }
  }
  for (auto it = _aliases.begin(); it != _aliases.end();)
    it = (it.value() == id) ? _aliases.erase(it) : std::next(it);
}

void SourceTypeRegistry::addAlias(const QString& formerId, const QString& id)
{
  _aliases.insert(formerId, id);
}

const SourceTypeInfo* SourceTypeRegistry::find(const QString& id) const
{
  const QString actual = _aliases.value(id, id);
  for (const SourceTypeInfo& type : _types)
    if (type.id == actual)
      return &type;
  return nullptr;
}

const SourceTypeInfo* SourceTypeRegistry::typeOf(const Source* source) const
{
  return source ? find(source->typeName()) : nullptr;
}

QList<const SourceTypeInfo*> SourceTypeRegistry::types(SourceTypeInfo::Kind kind) const
{
  QList<const SourceTypeInfo*> found;
  for (const SourceTypeInfo& type : _types)
    if (type.kind == kind)
      found.append(&type);
  std::stable_sort(found.begin(), found.end(), [](const SourceTypeInfo* a, const SourceTypeInfo* b) {
    return a->menuOrder < b->menuOrder;
  });
  return found;
}

QString SourceTypeRegistry::nameOf(const Source* source) const
{
  const SourceTypeInfo* type = typeOf(source);
  return (type && type->name) ? type->name() : QString();
}

Source* SourceTypeRegistry::create(const QString& id, uid sourceId) const
{
  const SourceTypeInfo* type = find(id);
  return (type && type->create) ? type->create(sourceId) : nullptr;
}

} // namespace mmp
