/*
 * Group.h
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

#ifndef GROUP_H_
#define GROUP_H_

#include "Element.h"
#include "ProjectTypes.h"
#include "UidAllocator.h"

namespace mmp {

/**
 * A group of layers: layers that follow one another in the stack, shown, hidden, locked and
 * isolated together.
 *
 * A group is an element, like a layer: a name, an eye ("visible"), a solo, a lock and an
 * opacity, declared as settings, so that the inspector, OSC, MCP and links reach them as
 * those of a layer. Its state does not replace that of its layers: it adds to it (see
 * MappingManager::layerIsVisible() and Layer::getComputedOpacity()).
 *
 * The group does not hold its layers: the MappingManager keeps them, in the stack, and gives
 * each layer its group (see Layer::getGroup()). Groups do not contain groups.
 *
 * Its ids come from an allocator of their own, as those of the sources and of the layers.
 */
class Group : public Element
{
  Q_OBJECT

public:
  typedef QSharedPointer<Group> ptr;

  /// Makes a group with this id, or with a new one when it is NULL_UID.
  Q_INVOKABLE explicit Group(int id = NULL_UID);
  ~Group() override;

  /// Returns the allocator of the ids of the groups.
  static const UidAllocator& getUidAllocator() { return allocator; }

  /// Returns its type in project files.
  QString typeName() const override { return ProjectTypes::GROUP; }

  /// Returns true when the eye of the group is open.
  bool isVisible() const { return _isVisible; }
  /// Opens or closes the eye of the group.
  void setVisible(bool visible);
  void toggleVisible() { setVisible(!isVisible()); }

  /// Returns true when the group is in solo: as if each of its layers were.
  bool isSolo() const { return _isSolo; }
  /// Puts the group in solo, or out of it.
  void setSolo(bool solo);
  void toggleSolo() { setSolo(!isSolo()); }

  /**
   * A group draws the effects that change only the color of a pixel (see
   * Effect::canDrawOnGroup()): each of its layers draws them after its own effects.
   */
  bool canDrawEffect(const Effect& effect) const override;

  /// Returns true when the group is folded in the list of layers.
  bool isCollapsed() const { return _isCollapsed; }
  /// Folds the group in the list of layers, or unfolds it. Saved with the project.
  void setCollapsed(bool collapsed);

  /**
   * Returns a name for a group of layers with these names: the start they share, ending
   * between two words, without the numbers and spaces at its end ("Truck 1", "Truck 2":
   * "Truck"). Without such a start, the names, separated by commas, cut near 30 characters.
   * Empty for no names.
   */
  static QString nameFor(const QStringList& layerNames);

  /// Returns "Group 1", or the first such name, with a greater number, that is not taken.
  static QString numberedName(const QStringList& takenNames);

protected:
  /// Its place in the stack is written by ProjectWriter, from the stack.
  QStringList _reservedKeys() const override;

private:
  static UidAllocator allocator;

  bool _isVisible;
  bool _isSolo;
  bool _isCollapsed;
};

}

#endif /* GROUP_H_ */
