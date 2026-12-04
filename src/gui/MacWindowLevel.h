/*
 * MacWindowLevel.h
 *
 * (c) 2013-2026 Sofian Audry
 * (c) 2014-2026 Alexandre Quessy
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

#ifndef MAC_WINDOW_LEVEL_H_
#define MAC_WINDOW_LEVEL_H_

class QWidget;

namespace mmp {

/**
 * Puts a window above the menu bar and the Dock of macOS, or back among the
 * other windows. Qt has no way to do it: a window without a frame that
 * covers a screen would stay below the menu bar of that screen. Above the
 * menu bar, the window has no shadow, which would draw a light outline
 * around the screen.
 *
 * @param window a window that is shown.
 * @param above  true to put it above the menu bar and the Dock.
 */
void setMacWindowAboveMenuBar(QWidget* window, bool above);

}

#endif /* MAC_WINDOW_LEVEL_H_ */
