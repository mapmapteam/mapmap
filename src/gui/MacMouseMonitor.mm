/*
 * MacMouseMonitor.mm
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

#include "MacMouseMonitor.h"

#import <AppKit/AppKit.h>

namespace mmp {

void* addMacMouseMonitor(const std::function<void()>& moved)
{
  const std::function<void()> called = moved;
  id monitor = [NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskMouseMoved
                                                     handler:^NSEvent*(NSEvent* event) {
    called();
    return event;
  }];
  return const_cast<void*>(CFBridgingRetain(monitor));
}

void removeMacMouseMonitor(void* monitor)
{
  if (!monitor)
    return;
  [NSEvent removeMonitor:(__bridge id)monitor];
  CFRelease(monitor);
}

}
