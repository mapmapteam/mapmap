/*
 * MacScreen.h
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

#ifndef MAC_SCREEN_H_
#define MAC_SCREEN_H_

#include <QRect>
#include <QString>

namespace mmp {

/**
 * Reads the numbers that macOS gives a display: its vendor, its model and
 * its serial number, written in hexadecimal. Qt leaves them empty on macOS.
 *
 * @param geometry     the geometry of the screen, as Qt gives it.
 * @param manufacturer receives the vendor number.
 * @param model        receives the model number.
 * @param serialNumber receives the serial number, or nothing when the display has none.
 * @return false when no display is at `geometry`.
 */
bool readMacDisplayNumbers(const QRect& geometry, QString* manufacturer, QString* model, QString* serialNumber);

}

#endif /* MAC_SCREEN_H_ */
