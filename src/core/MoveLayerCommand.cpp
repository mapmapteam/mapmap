/*
 * MoveLayerCommand.cpp
 *
 * (c) 2014 Sofian Audry -- info(@)sofianaudry(.)com
 * (c) 2014 Alexandre Quessy -- alexandre(@)quessy(.)net
 * (c) 2014 Dame Diongue -- baydamd(@)gmail(.)com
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

MoveLayerCommand::MoveLayerCommand(MappingManager& manager, uid layerId, MM::MoveElement moveType)
  : _manager(manager), _layer(manager.getLayerById(layerId)), _moveType(moveType)
{
  switch (_moveType) {
    case MM::Raise:  setText(QObject::tr("Raise layer")); break;
    case MM::Lower:  setText(QObject::tr("Lower layer")); break;
    case MM::Top:    setText(QObject::tr("Raise layer to top")); break;
    case MM::Bottom: setText(QObject::tr("Lower layer to bottom")); break;
  }
}

void MoveLayerCommand::undo()
{
  if (!_manager.moveLayer(_layer->getId(), _fromIdx))
    setObsolete(true);
}

void MoveLayerCommand::redo()
{
  _fromIdx = _manager.getLayerIndex(_layer);
  if (_fromIdx < 0) {
    setObsolete(true);
    return;
  }
  const int last = _manager.nLayers() - 1;
  int to = _fromIdx;
  switch (_moveType) {
    case MM::Raise:  to = qMax(_fromIdx - 1, 0); break;
    case MM::Lower:  to = qMin(_fromIdx + 1, last); break;
    case MM::Top:    to = 0; break;
    case MM::Bottom: to = last; break;
  }
  if (to == _fromIdx || !_manager.moveLayer(_layer->getId(), to))
    setObsolete(true);
}

} // namespace mmp
