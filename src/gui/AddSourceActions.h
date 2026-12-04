/*
 * AddSourceActions.h
 *
 * (c) 2013-2026 Sofian Audry
 * (c) 2014-2026 Alexandre Quessy
 * (c) 2016 Dame Diongue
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

#ifndef ADDSOURCEACTIONS_H_
#define ADDSOURCEACTIONS_H_

#include <functional>

#include <QList>
#include <QString>

#include "SourceTypes.h"

class QAction;
class QWidget;

namespace mmp {

/**
 * Makes one menu action per kind of source of the given kind in the SourceTypeRegistry,
 * in the order they were registered, with their text, tooltip and shortcut. An action
 * with a shortcut is also added to window, so that the shortcut works with the menu
 * closed. Triggering an action calls add with the type of its kind of source.
 */
QList<QAction*> makeAddSourceActions(SourceTypeInfo::Kind kind, QWidget* window,
                                     std::function<void(const QString&)> add);

} // namespace mmp

#endif /* ADDSOURCEACTIONS_H_ */
