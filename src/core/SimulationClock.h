/*
 * SimulationClock.h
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

#ifndef SIMULATION_CLOCK_H_
#define SIMULATION_CLOCK_H_

namespace mmp {

/**
 * Counts the generations of a simulation, which advances by steps of a fixed duration
 * whatever the frame rate: a slow frame gives more steps, never a longer one, so the
 * simulation slows down rather than goes wrong.
 *
 * The time played, times the speed, fills a reserve; each whole step of the reserve is a
 * generation. The time counted at once is capped at that of two frames shown: after a
 * very slow frame, or a simulation hidden for a while, the time beyond is dropped rather
 * than caught up.
 */
class SimulationClock
{
public:
  /**
   * Sets the generations per second at a speed of 1. Not above 0: one generation per
   * frame shown, at the frame rate of the preferences. Keeps the reserve.
   */
  void setRate(double generationsPerSecond) { _rate = generationsPerSecond; }

  /// Returns the generations per second at a speed of 1.
  double rate() const;

  /// Returns the duration of a step, in seconds.
  double step() const { return 1.0 / rate(); }

  /**
   * Counts the time played since the last call, at a speed (1 for 100 %), and returns the
   * generations that are due. The first call after reset() only takes the time.
   */
  int advance(double playedSeconds, double speed);

  /// Returns the part of the next step already in the reserve, from 0 to 1.
  double fraction() const;

  /// Empties the reserve and forgets the time played; the next advance() only takes the time.
  void reset();

private:
  double _rate = 0;
  double _reserve = 0;
  double _lastPlayed = 0;
  bool _started = false;
};

} // namespace mmp

#endif /* SIMULATION_CLOCK_H_ */
