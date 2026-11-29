/*
 * Phase.cpp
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

#include "Phase.h"

#include <cmath>

namespace mmp {

namespace {

/// One cycle, as a 32-bit fraction: 2^32.
const double ONE_CYCLE = 4294967296.0;

/// A turn, in radians.
const double TAU = 6.283185307179586;

/// The middle of the cycle.
const double HALF_CYCLE = 0.5;

} // namespace

void Phase::advance(double cycles)
{
  if (!std::isfinite(cycles))
    return;
  // Moving back by a quarter is moving forward by three quarters: the fractional part,
  // from 0 to 1, as a 32-bit fraction; one whole cycle becomes 0 as it wraps.
  const double fraction = cycles - std::floor(cycles);
  _phase += quint32(quint64(std::llround(fraction * ONE_CYCLE)));
}

double Phase::value() const
{
  return _phase / ONE_CYCLE;
}

double Phase::wave(Wave shape) const
{
  const double phase = value();
  switch (shape) {
  case Ramp:        return phase;
  case ReverseRamp: return 1.0 - phase;
  case Triangle:    return phase < HALF_CYCLE ? 2.0 * phase : 2.0 - 2.0 * phase;
  case Sine:        return HALF_CYCLE - HALF_CYCLE * std::cos(TAU * phase);
  case Square:      return phase < HALF_CYCLE ? 0.0 : 1.0;
  }
  return phase;
}

} // namespace mmp
