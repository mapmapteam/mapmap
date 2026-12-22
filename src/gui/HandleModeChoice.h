/*
 * HandleModeChoice.h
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

#ifndef HANDLE_MODE_CHOICE_H_
#define HANDLE_MODE_CHOICE_H_

#include <QObject>

#include "ShapeHandles.h"

namespace mmp {

/**
 * Holds the mode of the handle of the current shape, shared by the editors and
 * the output window. A click on the handle and the commands of the menus
 * change it.
 */
class HandleModeChoice : public QObject
{
  Q_OBJECT

public:
  /// Starts in free mode.
  explicit HandleModeChoice(QObject* parent = nullptr);

  /// The current mode.
  HandleMode mode() const { return _mode; }

  /// Changes the mode.
  void setMode(HandleMode mode);

  /// Goes to the next mode (see nextHandleMode()).
  void goToNext();

signals:
  /// The mode changed: the handle must be drawn again.
  void modeChanged();

private:
  HandleMode _mode = HandleMode::Free;
};

}

#endif /* HANDLE_MODE_CHOICE_H_ */
