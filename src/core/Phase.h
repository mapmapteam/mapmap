/*
 * Phase.h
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

#ifndef PHASE_H_
#define PHASE_H_

#include <QtGlobal>

namespace mmp {

/**
 * A position within a cycle, from 0 to 1, kept as a 32-bit fraction of a cycle, as the
 * oscillators of the Plaquette library do.
 *
 * Going past the end of the cycle wraps around by itself, as the integer overflows: the
 * phase never grows, so that it has the same precision, a 2^32th of a cycle, after a
 * second or after a year. Going backwards wraps around the other way.
 */
class Phase
{
public:
  /// The shapes of a wave made from the phase, each from 0 to 1.
  enum Wave {
    /// Rises from 0 to 1 over the cycle: the phase itself.
    Ramp,
    /// Falls from 1 to 0 over the cycle.
    ReverseRamp,
    /// Rises from 0 to 1 over the first half of the cycle, falls back over the second.
    Triangle,
    /// A sinusoid, at 0 at the start of the cycle and at 1 in its middle.
    Sine,
    /// 0 over the first half of the cycle, 1 over the second.
    Square
  };

  /// Starts at the beginning of a cycle.
  Phase() : _phase(0) {}

  /// Moves by cycles, a number of cycles, forward when positive, backward when negative;
  /// only its fractional part changes the phase.
  void advance(double cycles);

  /// Goes back to the beginning of the cycle.
  void reset() { _phase = 0; }

  /// Returns the position within the cycle, from 0 included to 1 excluded.
  double value() const;

  /// Returns a wave made from the phase.
  double wave(Wave shape) const;

private:
  quint32 _phase;
};

} // namespace mmp

#endif /* PHASE_H_ */
