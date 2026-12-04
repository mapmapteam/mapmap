/*
 * MacWindowLevel.mm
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

#include "MacWindowLevel.h"

#include <QWidget>

#import <AppKit/AppKit.h>

namespace mmp {

void setMacWindowAboveMenuBar(QWidget* window, bool above)
{
  if (!window)
    return;
  NSView* view = reinterpret_cast<NSView*>(window->winId());
  NSWindow* nsWindow = [view window];
  if (!nsWindow)
    return;

  // The menu bar is at NSMainMenuWindowLevel, the Dock just below it.
  [nsWindow setLevel:(above ? NSMainMenuWindowLevel + 1 : NSNormalWindowLevel)];
  // Stay on the screen it covers, without a desktop of its own.
  NSWindowCollectionBehavior behavior = [nsWindow collectionBehavior];
  if (above)
    behavior |= NSWindowCollectionBehaviorFullScreenAuxiliary;
  else
    behavior &= ~NSWindowCollectionBehaviorFullScreenAuxiliary;
  [nsWindow setCollectionBehavior:behavior];
  // The shadow of a window draws a thin light outline around it: around the
  // whole screen, on a projector.
  [nsWindow setHasShadow:(above ? NO : YES)];
}

}
