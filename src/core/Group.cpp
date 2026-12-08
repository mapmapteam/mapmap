/*
 * Group.cpp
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

#include "Group.h"

#include "Effect.h"
#include "ProjectLabels.h"

namespace mmp {

UidAllocator Group::allocator;

Group::Group(int id)
  : Element(id, &allocator),
    _isVisible(true),
    _isSolo(false),
    _isCollapsed(false)
{
  SettingGroup* root = settings();

  root->addSetting(SettingInfo::boolean(ProjectLabels::SOLO, tr("Solo"))
                   .hidden()
                   .description(tr("Whether this group is in solo: its layers are then in solo too.")))
      ->bind([this]() { return QVariant(isSolo()); },
             [this](const QVariant& value) { setSolo(value.toBool()); return true; });

  root->addSetting(SettingInfo::boolean(ProjectLabels::VISIBLE, tr("Visible"))
                   .defaultValue(true)
                   .hidden()
                   .description(tr("Whether the layers of this group are shown: a layer is shown when "
                                   "its eye and that of its group are open.")))
      ->bind([this]() { return QVariant(isVisible()); },
             [this](const QVariant& value) { setVisible(value.toBool()); return true; });

  // Saved with the project, so that a group folded away stays so when the project is opened.
  root->addSetting(SettingInfo::boolean(ProjectLabels::COLLAPSED, tr("Collapsed"))
                   .hidden()
                   .description(tr("Whether this group is folded in the list of layers, its layers out of sight.")))
      ->bind([this]() { return QVariant(isCollapsed()); },
             [this](const QVariant& value) { setCollapsed(value.toBool()); return true; });
}

Group::~Group()
{
  // A group being destroyed notifies nobody.
  settings()->setListener(nullptr);
}

void Group::setVisible(bool visible)
{
  if (visible != _isVisible)
  {
    _isVisible = visible;
    _emitPropertyChanged(ProjectLabels::VISIBLE);
  }
}

void Group::setSolo(bool solo)
{
  if (solo != _isSolo)
  {
    _isSolo = solo;
    _emitPropertyChanged(ProjectLabels::SOLO);
  }
}

void Group::setCollapsed(bool collapsed)
{
  if (collapsed != _isCollapsed)
  {
    _isCollapsed = collapsed;
    _emitPropertyChanged(ProjectLabels::COLLAPSED);
  }
}

QString Group::nameFor(const QStringList& layerNames)
{
  if (layerNames.isEmpty())
    return QString();

  // The start they all share.
  QString start = layerNames.first();
  for (const QString& name : layerNames)
  {
    int i = 0;
    while (i < start.size() && i < name.size() && start.at(i) == name.at(i))
      i++;
    start.truncate(i);
  }
  // Cut back to the end of a word: "Car" and "Cat" share "Ca", which names neither.
  auto cutsAWord = [&layerNames](const QString& part) {
    if (part.isEmpty() || !part.back().isLetterOrNumber())
      return false;
    for (const QString& name : layerNames)
      if (name.size() > part.size() && name.at(part.size()).isLetter() && part.back().isLetter())
        return true;
    return false;
  };
  while (cutsAWord(start))
    start.chop(1);
  // Without the numbers, spaces and dashes of the end.
  while (!start.isEmpty() && (start.back().isDigit() || start.back().isSpace()
                              || start.back() == QLatin1Char('-') || start.back() == QLatin1Char('_')))
    start.chop(1);
  if (!start.isEmpty())
    return start;

  const int MAXIMUM_LENGTH = 30;
  const QString names = layerNames.join(QStringLiteral(", "));
  if (names.size() <= MAXIMUM_LENGTH)
    return names;
  return names.left(MAXIMUM_LENGTH).trimmed() + QChar(0x2026);
}

QString Group::numberedName(const QStringList& takenNames)
{
  for (int number = 1; ; number++)
  {
    const QString name = tr("Group %1").arg(number);
    if (!takenNames.contains(name))
      return name;
  }
}

bool Group::canDrawEffect(const Effect& effect) const
{
  return effect.canDrawOnGroup();
}

QStringList Group::_reservedKeys() const
{
  return Element::_reservedKeys() << ProjectLabels::DEPTH;
}

}
