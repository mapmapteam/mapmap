/*
 * MacMouseMonitor.h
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

#ifndef MACMOUSEMONITOR_H_
#define MACMOUSEMONITOR_H_

#include <functional>

namespace mmp {

/**
 * Calls @a moved each time the mouse moves over MapMap without a button pressed, before Qt
 * knows (macOS only). Returns the monitor, for removeMacMouseMonitor().
 */
void* addMacMouseMonitor(const std::function<void()>& moved);

/// Stops a monitor.
void removeMacMouseMonitor(void* monitor);

}

#endif /* MACMOUSEMONITOR_H_ */
