/*
 * MacScreen.mm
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

#include "MacScreen.h"

#import <CoreGraphics/CoreGraphics.h>

#include <vector>

namespace mmp {

namespace {

// The most displays asked to the system at once.
const uint32_t MAX_DISPLAYS = 32;
// What CoreGraphics answers for a number it does not know.
const uint32_t UNKNOWN_NUMBER = 0xFFFFFFFF;
const int HEXADECIMAL = 16;

QString hexadecimal(uint32_t number)
{
  return (number == UNKNOWN_NUMBER) ? QString() : QString::number(number, HEXADECIMAL);
}

} // namespace

bool readMacDisplayNumbers(const QRect& geometry, QString* manufacturer, QString* model, QString* serialNumber)
{
  std::vector<CGDirectDisplayID> displays(MAX_DISPLAYS);
  uint32_t count = 0;
  if (CGGetActiveDisplayList(MAX_DISPLAYS, displays.data(), &count) != kCGErrorSuccess)
    return false;

  // Qt and CoreGraphics place the screens the same way: from the top left of the main display, in points.
  for (uint32_t i = 0; i < count; i++)
  {
    const CGRect bounds = CGDisplayBounds(displays[i]);
    const QRect displayGeometry(int(bounds.origin.x), int(bounds.origin.y),
                                int(bounds.size.width), int(bounds.size.height));
    if (displayGeometry != geometry)
      continue;

    *manufacturer = hexadecimal(CGDisplayVendorNumber(displays[i]));
    *model = hexadecimal(CGDisplayModelNumber(displays[i]));
    const uint32_t serial = CGDisplaySerialNumber(displays[i]);
    // Zero: the display gives no serial number.
    *serialNumber = (serial == 0) ? QString() : hexadecimal(serial);
    return true;
  }
  return false;
}

}
