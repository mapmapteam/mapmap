/*
 * AddSourceActions.cpp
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

#include "AddSourceActions.h"

#include <QAction>
#include <QWidget>

namespace mmp {

QList<QAction*> makeAddSourceActions(SourceTypeInfo::Kind kind, QWidget* window,
                                     std::function<void(const QString&)> add)
{
  QList<QAction*> actions;
  for (const SourceTypeInfo* type : SourceTypeRegistry::instance().types(kind))
  {
    QAction* action = new QAction(type->menuText ? type->menuText() : type->name(), window);
    if (type->toolTip)
      action->setToolTip(type->toolTip());
    if (!type->shortcut.isEmpty())
    {
      action->setShortcut(type->shortcut);
      action->setShortcutContext(Qt::ApplicationShortcut);
      window->addAction(action);
    }
    // The id, not the description: the registry may move its descriptions in memory.
    const QString typeId = type->id;
    QObject::connect(action, &QAction::triggered, window, [add, typeId]() { add(typeId); });
    actions.append(action);
  }
  return actions;
}

} // namespace mmp
