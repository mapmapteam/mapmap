/*
 * RecoveryPolicy.cpp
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

#include "RecoveryPolicy.h"

#include <algorithm>
#include <functional>

namespace mmp {

RecoverySchedule::RecoverySchedule() :
  _maxChanges(DEFAULT_MAX_CHANGES),
  _maxDelayMs(DEFAULT_MAX_DELAY_MS),
  _pendingChanges(0),
  _firstChangeMs(0),
  _lastChangeMs(0),
  _gestureActive(false),
  _paused(false)
{
}

void RecoverySchedule::setMaxChanges(int changes)
{
  _maxChanges = std::max(1, changes);
}

void RecoverySchedule::setMaxDelay(qint64 delayMs)
{
  _maxDelayMs = std::max<qint64>(0, delayMs);
}

void RecoverySchedule::addChange(qint64 nowMs)
{
  if (_pendingChanges == 0)
    _firstChangeMs = nowMs;
  _pendingChanges++;
  _lastChangeMs = nowMs;
}

void RecoverySchedule::setGestureActive(bool active, qint64 nowMs)
{
  // The end of a gesture starts the calm again: the change it made may come just after.
  if (_gestureActive && !active)
    _lastChangeMs = nowMs;
  _gestureActive = active;
}

void RecoverySchedule::setPaused(bool paused)
{
  _paused = paused;
}

bool RecoverySchedule::isDue(qint64 nowMs) const
{
  if (_paused || _gestureActive || _pendingChanges == 0)
    return false;

  const qint64 sinceFirst = nowMs - _firstChangeMs;
  if (_pendingChanges < _maxChanges && sinceFirst < _maxDelayMs)
    return false;

  const bool quiet = nowMs - _lastChangeMs >= QUIET_MS;
  const bool forced = sinceFirst >= FORCE_DELAY_FACTOR * _maxDelayMs;
  return quiet || forced;
}

void RecoverySchedule::reset()
{
  _pendingChanges = 0;
  _firstChangeMs = 0;
  _lastChangeMs = 0;
}

RecoveryRetention::RecoveryRetention() :
  RecoveryRetention(DEFAULT_MAX_COPIES)
{
}

RecoveryRetention::RecoveryRetention(int maxCopies) :
  _maxCopies(std::max(1, maxCopies))
{
}

QList<QDateTime> RecoveryRetention::toKeep(const QList<QDateTime>& copies) const
{
  QList<QDateTime> sorted = copies;
  std::sort(sorted.begin(), sorted.end(), std::greater<QDateTime>());
  return sorted.mid(0, _maxCopies);
}

} // namespace mmp
