/*
 * SourceTypes.cpp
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

#include "SourceTypes.h"

#include "Generators.h"
#include "TextGenerator.h"
#include "Source.h"

#include <algorithm>

namespace mmp {

QString SourceTypeInfo::categoryWord(Kind kind)
{
  switch (kind)
  {
    case Video:     return QStringLiteral("video");
    case Image:     return QStringLiteral("image");
    case Live:      return QStringLiteral("live");
    case Generator: return QStringLiteral("generator");
    case Unknown:   break;
  }
  return QStringLiteral("unknown");
}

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
  add(SourceTypeInfo::ofClass<mmp::Video>(ProjectTypes::VIDEO, SourceTypeInfo::Video,
                                          []() { return Source::tr("Video"); }));
  add(SourceTypeInfo::ofClass<Camera>(ProjectTypes::CAMERA, SourceTypeInfo::Video,
                                      []() { return Source::tr("Camera"); }));
  add(SourceTypeInfo::ofClass<mmp::Image>(ProjectTypes::IMAGE, SourceTypeInfo::Image,
                                          []() { return Source::tr("Image"); }));

  // Generators.
  // Checker, Grid and Color Wheel are shader files (see ShaderLibrary): projects of
  // earlier versions name them by their classes.
  addAlias(QStringLiteral("CheckerGenerator"), QStringLiteral("mapmap.shaders:checker.fs"));
  addAlias(QStringLiteral("GridGenerator"), QStringLiteral("mapmap.shaders:grid.fs"));
  addAlias(QStringLiteral("ColorWheelGenerator"), ColorWheelGenerator::SHADER_ID);

  SourceTypeInfo color = SourceTypeInfo::ofClass<ColorGenerator>(
      ProjectTypes::COLOR_GENERATOR, SourceTypeInfo::Generator, []() { return ColorGenerator::tr("Color"); });
  color.menuText = []() { return ColorGenerator::tr("C&olor"); };
  color.toolTip = []() { return ColorGenerator::tr("Add a plain color generator"); };
  color.shortcut = QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_A);
  color.menuOrder = COLOR_MENU_ORDER;
  add(color);

  SourceTypeInfo text = SourceTypeInfo::ofClass<TextGenerator>(
      ProjectTypes::TEXT_GENERATOR, SourceTypeInfo::Generator, []() { return TextGenerator::tr("Text"); });
  text.menuText = []() { return TextGenerator::tr("&Text"); };
  text.toolTip = []() { return TextGenerator::tr("Add a text generator"); };
  text.menuOrder = TEXT_MENU_ORDER;
  add(text);
}

void SourceTypeRegistry::add(const SourceTypeInfo& info)
{
  // A type always names who gives it, so that two providers cannot clash.
  if (!ProjectTypes::isValidId(info.id))
  {
    qWarning() << "Refusing the kind of source" << info.id << ": its type is not \"<provider>:<name>\"";
    return;
  }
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
  const QString current = ProjectTypes::fromFormerName(id);
  const QString actual = _aliases.value(current, current);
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
