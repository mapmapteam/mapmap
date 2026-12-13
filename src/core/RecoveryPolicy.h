/*
 * RecoveryPolicy.h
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

#ifndef RECOVERY_POLICY_H_
#define RECOVERY_POLICY_H_

#include <QDateTime>
#include <QList>
#include <QtGlobal>

namespace mmp {

/**
 * Says when a backup copy of the project is due, from the changes made since the last one.
 *
 * A copy is due at the first of two limits: a number of changes, or a delay after the first
 * change not yet copied. It then waits for the end of a gesture (a vertex being dragged) and
 * a short calm, so that the copy never catches a gesture in the middle; changes that never
 * stop (a key held down, a MIDI fader) are copied anyway after twice the delay. A paused
 * schedule (in performance mode) never makes a copy due.
 *
 * Times are given by the caller, in milliseconds of a monotonic clock, so that the rule can
 * be tested without waiting.
 */
class RecoverySchedule
{
public:
  /// Number of changes after which a copy is due, by default.
  static const int DEFAULT_MAX_CHANGES = 20;
  /// Delay after the first change not yet copied after which a copy is due, by default.
  static const qint64 DEFAULT_MAX_DELAY_MS = 2 * 60 * 1000;
  /// Time without any change that a due copy waits for.
  static const qint64 QUIET_MS = 2000;
  /// Past this many times the delay, a copy no longer waits for the calm.
  static const int FORCE_DELAY_FACTOR = 2;

  RecoverySchedule();

  /// Sets the number of changes after which a copy is due (at least 1).
  void setMaxChanges(int changes);
  int maxChanges() const { return _maxChanges; }

  /// Sets the delay after the first change not yet copied after which a copy is due.
  void setMaxDelay(qint64 delayMs);
  qint64 maxDelay() const { return _maxDelayMs; }

  /// Counts one change of the project, made at @a nowMs.
  void addChange(qint64 nowMs);

  /// Says whether a gesture is going on (a mouse button held down); its end counts as a change.
  void setGestureActive(bool active, qint64 nowMs);
  bool isGestureActive() const { return _gestureActive; }

  /// Pauses the copies, or starts them again; the changes keep being counted.
  void setPaused(bool paused);
  bool isPaused() const { return _paused; }

  /// Returns true when changes were made since the last copy or save.
  bool hasPendingChanges() const { return _pendingChanges > 0; }

  /// Returns the number of changes made since the last copy or save.
  int pendingChanges() const { return _pendingChanges; }

  /// Returns true when a copy should be made at @a nowMs.
  bool isDue(qint64 nowMs) const;

  /// Starts counting again from nothing: after a copy, a save, or another project.
  void reset();

private:
  int _maxChanges;
  qint64 _maxDelayMs;
  int _pendingChanges;
  qint64 _firstChangeMs;
  qint64 _lastChangeMs;
  bool _gestureActive;
  bool _paused;
};

/**
 * Says which backup copies of a project to keep: the latest ones, up to a number; past it,
 * the oldest go. The latest copy is always kept: it is the one a crash needs.
 */
class RecoveryRetention
{
public:
  /// Copies kept for each project, by default.
  static const int DEFAULT_MAX_COPIES = 10;

  RecoveryRetention();
  explicit RecoveryRetention(int maxCopies);

  /// Returns the most copies kept for one project (at least 1).
  int maxCopies() const { return _maxCopies; }

  /// Returns the copies, given by their times, to keep, the latest first.
  QList<QDateTime> toKeep(const QList<QDateTime>& copies) const;

private:
  int _maxCopies;
};

} // namespace mmp

#endif /* RECOVERY_POLICY_H_ */
