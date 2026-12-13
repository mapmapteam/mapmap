/*
 * ProjectRecovery.h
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

#ifndef PROJECT_RECOVERY_H_
#define PROJECT_RECOVERY_H_

#include <QDateTime>
#include <QElapsedTimer>
#include <QObject>
#include <QTimer>

#include <functional>

#include "RecoveryPolicy.h"
#include "RecoveryStore.h"

namespace mmp {

/**
 * Makes the backup copies of the project open in the main window.
 *
 * The window tells it each change, each save and each other project; it asks, once a second,
 * whether a copy is due (see RecoverySchedule), and then takes the project in memory, as it
 * would be saved, and gives it to a thread that writes it (see RecoveryWriter). It reads its
 * numbers from the preferences.
 */
class ProjectRecovery : public QObject
{
  Q_OBJECT

public:
  /// Keys of the preferences.
  static const char* const ENABLED_KEY;
  static const char* const MAX_MINUTES_KEY;
  static const char* const MAX_CHANGES_KEY;
  static const char* const MAX_COPIES_KEY;
  static const char* const CLEANUP_ENABLED_KEY;
  static const char* const CLEANUP_DAYS_KEY;

  /// Whether copies are made, by default.
  static const bool DEFAULT_ENABLED = true;
  /// Milliseconds in a minute, to read the preferences.
  static const qint64 MS_PER_MINUTE = 60 * 1000;
  /// Longest time between two copies, in minutes, by default.
  static const int DEFAULT_MAX_MINUTES = int(RecoverySchedule::DEFAULT_MAX_DELAY_MS / MS_PER_MINUTE);
  /// Bounds of the longest time between two copies, in minutes.
  static const int MIN_MAX_MINUTES = 1;
  static const int MAX_MAX_MINUTES = 10;
  /// Bounds of the number of changes that makes a copy due.
  static const int MIN_MAX_CHANGES = 5;
  static const int MAX_MAX_CHANGES = 100;
  /// Bounds of the number of copies kept for each project.
  static const int MIN_MAX_COPIES = 1;
  static const int MAX_MAX_COPIES = 99;
  /// Whether the copies of the projects left unchanged for a while are deleted at launch, by default.
  static const bool DEFAULT_CLEANUP_ENABLED = true;
  /// Days without change after which the copies of a project are deleted, by default.
  static const int DEFAULT_CLEANUP_DAYS = 30;
  /// Bounds of those days.
  static const int MIN_CLEANUP_DAYS = 1;
  static const int MAX_CLEANUP_DAYS = 365;

  /// Returns the project as it would be saved.
  using Snapshot = std::function<QByteArray()>;

  explicit ProjectRecovery(Snapshot snapshot, QObject* parent = nullptr);
  ~ProjectRecovery() override;

  /// Reads the numbers of the preferences again.
  void readSettings();

  /// Returns true when copies are made.
  bool isEnabled() const { return _enabled; }

  /// Returns the folders of all the copies.
  const RecoveryStore& store() const { return _store; }

  /// Returns the retention set in the preferences.
  RecoveryRetention retention() const { return _retention; }

  /// The window shows @a projectFile, just opened or saved: it has no change to copy.
  void setProjectFile(const QString& projectFile);

  /// The project changed.
  void noteChange();

  /// Copies the project now, when it has changes not yet copied.
  void copyNow();

  /// Pauses the copies (in performance mode), or starts them again.
  void setPaused(bool paused);

  /**
   * Goes on in @a folder, whose copy is about to be opened: until endRecovery(), the project
   * shown changing does not let the folder go.
   */
  void beginRecovery(const RecoveryFolder& folder);
  /// The copy was opened, or not: then the folder is let go as it is.
  void endRecovery(bool opened);

  /// Returns the folder of the copies of the project, invalid before its first change.
  RecoveryFolder folder() const { return _session.folder(); }

  /// Leaves the folder of the project, as when MapMap quits normally; waits for the copy being written.
  void release();

  /**
   * Deletes the copies of the projects left unchanged for the days set in the preferences,
   * when that is turned on; returns how many projects lost their copies.
   */
  int cleanUp();

  /**
   * Deletes the copies of every project, those of the open project included, but not those
   * another running MapMap works on; returns how many projects lost their copies.
   */
  int deleteAllCopies();

  /// Returns the line of the status bar, empty when there is nothing to say.
  QString statusText() const;

signals:
  /// The line of the status bar changed.
  void statusChanged();

private slots:
  void tick();
  void handleCopyFinished(const QString& folderPath, int result, const QDateTime& time, const QString& error);

private:
  void makeCopy();
  qint64 now() const { return _clock.elapsed(); }
  void updateStatus();

  Snapshot _snapshot;
  RecoveryStore _store;
  RecoverySession _session;
  RecoverySchedule _schedule;
  RecoveryRetention _retention;
  RecoveryWriter* _writer;
  QTimer _timer;
  QElapsedTimer _clock;
  bool _enabled;
  bool _recovering;
  QDateTime _lastCopy;
  bool _lastCopyFailed;
  QString _statusText;
};

} // namespace mmp

#endif /* PROJECT_RECOVERY_H_ */
