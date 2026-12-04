/*
 * StackChangeCommand.cpp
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

#include "MappingManager.h"
#include "Commands.h"

namespace mmp {

// Apart from Commands.cpp, which needs the main window, so that the tests use it.

StackChangeCommand::StackChangeCommand(MappingManager& manager, const QVector<MappingManager::StackEntry>& before,
                                       const QVector<MappingManager::StackEntry>& after, const QString& text) :
  _manager(manager),
  _before(before),
  _after(after)
{
  setText(text);
}

void StackChangeCommand::undo()
{
  _manager.restoreStack(_before);
}

void StackChangeCommand::redo()
{
  _manager.restoreStack(_after);
}

}
