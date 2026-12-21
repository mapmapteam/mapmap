/*
 * SimulationClock.cpp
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

#include "SimulationClock.h"

#include "FrameCounter.h"

#include <algorithm>
#include <cmath>

namespace mmp {

namespace {

/// Frames shown whose time is counted at most at once: beyond, the time is dropped.
const double MAX_CATCH_UP_FRAMES = 2.0;

/// Part of a step below which the reserve counts as a whole step, so that a rate that
/// divides the frame rate gives the same generations at each frame, despite rounding.
const double STEP_ROUNDING = 1e-6;

} // namespace

double SimulationClock::rate() const
{
  return _rate > 0 ? _rate : FrameCounter::framesPerSecond();
}

int SimulationClock::advance(double playedSeconds, double speed)
{
  if (!_started)
  {
    _started = true;
    _lastPlayed = playedSeconds;
    return 0;
  }

  const double maxElapsed = MAX_CATCH_UP_FRAMES / FrameCounter::framesPerSecond();
  const double elapsed = std::clamp(playedSeconds - _lastPlayed, 0.0, maxElapsed);
  _lastPlayed = playedSeconds;
  _reserve += elapsed * std::max(speed, 0.0);

  const double step = this->step();
  const int due = int(std::floor(_reserve / step + STEP_ROUNDING));
  _reserve = std::max(_reserve - due * step, 0.0);
  return due;
}

double SimulationClock::fraction() const
{
  return std::clamp(_reserve / step(), 0.0, 1.0);
}

void SimulationClock::reset()
{
  _reserve = 0;
  _started = false;
}

} // namespace mmp
