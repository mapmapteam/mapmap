/*
 * ProjectRecovery.cpp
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

#include "ProjectRecovery.h"

#include <QDebug>
#include <QGuiApplication>
#include <QLocale>
#include <QSettings>

#include <algorithm>

namespace mmp {

const char* const ProjectRecovery::ENABLED_KEY = "recoveryEnabled";
const char* const ProjectRecovery::MAX_MINUTES_KEY = "recoveryMaxMinutes";
const char* const ProjectRecovery::MAX_CHANGES_KEY = "recoveryMaxChanges";
const char* const ProjectRecovery::MAX_COPIES_KEY = "recoveryMaxCopies";
const char* const ProjectRecovery::CLEANUP_ENABLED_KEY = "recoveryCleanupEnabled";
const char* const ProjectRecovery::CLEANUP_DAYS_KEY = "recoveryCleanupDays";

namespace {

/// How often the window asks whether a copy is due, in milliseconds.
const int TICK_MS = 1000;
/// How long quitting waits for the copy being written, in milliseconds.
const int RELEASE_WAIT_MS = 5000;
/// Seconds in a minute and minutes in an hour, for the line of the status bar.
const qint64 SECONDS_PER_MINUTE = 60;
const qint64 MINUTES_PER_HOUR = 60;

/// Reads a number of the preferences, kept between @a low and @a high.
int readBounded(const QSettings& settings, const char* key, int defaultValue, int low, int high)
{
  return std::clamp(settings.value(key, defaultValue).toInt(), low, high);
}

} // namespace

ProjectRecovery::ProjectRecovery(Snapshot snapshot, QObject* parent) :
  QObject(parent),
  _snapshot(std::move(snapshot)),
  _store(RecoveryStore::defaultRoot()),
  _session(_store),
  _writer(new RecoveryWriter(this)),
  _enabled(DEFAULT_ENABLED),
  _recovering(false),
  _lastCopyFailed(false)
{
  _clock.start();
  connect(_writer, &RecoveryWriter::finished, this, &ProjectRecovery::handleCopyFinished);
  connect(&_timer, &QTimer::timeout, this, &ProjectRecovery::tick);
  readSettings();
  // At launch: the copies of the projects left aside for long are of no more use.
  cleanUp();
  _timer.start(TICK_MS);
}

ProjectRecovery::~ProjectRecovery()
{
  release();
}

void ProjectRecovery::readSettings()
{
  const QSettings settings;
  const bool enabled = settings.value(ENABLED_KEY, DEFAULT_ENABLED).toBool();
  _schedule.setMaxDelay(readBounded(settings, MAX_MINUTES_KEY, DEFAULT_MAX_MINUTES,
                                    MIN_MAX_MINUTES, MAX_MAX_MINUTES) * MS_PER_MINUTE);
  _schedule.setMaxChanges(readBounded(settings, MAX_CHANGES_KEY, RecoverySchedule::DEFAULT_MAX_CHANGES,
                                      MIN_MAX_CHANGES, MAX_MAX_CHANGES));
  _retention = RecoveryRetention(readBounded(settings, MAX_COPIES_KEY, RecoveryRetention::DEFAULT_MAX_COPIES,
                                             MIN_MAX_COPIES, MAX_MAX_COPIES));

  // Turned off: no witness either, so that nothing is asked after a crash.
  if (_enabled && !enabled)
  {
    _session.markSaved();
    _schedule.reset();
  }
  _enabled = enabled;
  updateStatus();
}

void ProjectRecovery::setProjectFile(const QString& projectFile)
{
  // The copy being recovered opens as its project, in the folder it comes from.
  if (_recovering)
  {
    _schedule.reset();
    return;
  }
  if (projectFile.isEmpty() || projectFile != _session.projectFile())
    _lastCopy = QDateTime();
  _lastCopyFailed = false;
  _session.setProjectFile(projectFile);
  _session.markSaved();
  _schedule.reset();
  updateStatus();
}

void ProjectRecovery::noteChange()
{
  if (!_enabled)
    return;
  _schedule.addChange(now());
  if (!_session.markUnsaved())
    qWarning() << "Cannot make the folder of the backup copies in" << _store.root();
}

void ProjectRecovery::copyNow()
{
  if (_enabled && !_schedule.isPaused() && _schedule.hasPendingChanges())
    makeCopy();
}

void ProjectRecovery::setPaused(bool paused)
{
  _schedule.setPaused(paused);
  updateStatus();
}

void ProjectRecovery::beginRecovery(const RecoveryFolder& folder)
{
  if (!_session.adopt(folder))
    qWarning() << "Cannot go on with the backup copies of" << folder.path();
  _recovering = true;
  _schedule.reset();
  const QList<RecoveryCopyInfo> copies = folder.copies();
  _lastCopy = copies.isEmpty() ? QDateTime() : copies.first().time;
  _lastCopyFailed = false;
  updateStatus();
}

void ProjectRecovery::endRecovery(bool opened)
{
  _recovering = false;
  if (!opened)
  {
    // The project shown is still the one before: a folder is taken again at its next change.
    _session.unlock();
    _lastCopy = QDateTime();
  }
  updateStatus();
}

void ProjectRecovery::release()
{
  if (!_writer->waitForFinished(RELEASE_WAIT_MS))
    qWarning() << "A backup copy was still being written when MapMap quit";
  _session.release();
}

int ProjectRecovery::cleanUp()
{
  const QSettings settings;
  if (!settings.value(CLEANUP_ENABLED_KEY, DEFAULT_CLEANUP_ENABLED).toBool())
    return 0;
  const int days = readBounded(settings, CLEANUP_DAYS_KEY, DEFAULT_CLEANUP_DAYS, MIN_CLEANUP_DAYS, MAX_CLEANUP_DAYS);
  const int removed = _store.removeOlderThan(QDateTime::currentDateTime().addDays(-days));
  if (removed > 0)
    qInfo().noquote() << QStringLiteral("Deleted the backup copies of %1 project(s) left unchanged for %2 days")
                         .arg(removed).arg(days);
  return removed;
}

int ProjectRecovery::deleteAllCopies()
{
  // The folder of the open project is let go first, so that it goes too; the next change
  // takes a new one.
  _writer->waitForFinished(RELEASE_WAIT_MS);
  _session.release();
  const int removed = _store.removeAll();
  _lastCopy = QDateTime();
  _lastCopyFailed = false;
  updateStatus();
  qInfo().noquote() << QStringLiteral("Deleted the backup copies of %1 project(s)").arg(removed);
  return removed;
}

void ProjectRecovery::tick()
{
  if (!_enabled)
    return;
  // A mouse button held down: a vertex or a slider is being dragged.
  _schedule.setGestureActive(QGuiApplication::mouseButtons() != Qt::NoButton, now());
  if (_schedule.isDue(now()))
    makeCopy();
  updateStatus();
}

void ProjectRecovery::makeCopy()
{
  if (!_session.markUnsaved())
  {
    qWarning() << "Cannot make the folder of the backup copies in" << _store.root();
    _schedule.reset();
    return;
  }
  // The project in memory, at once; the disk is left to the other thread.
  _writer->write(_session.folder(), _snapshot(), _session.projectFile(), QDateTime::currentDateTime(), _retention);
  _schedule.reset();
  updateStatus();
}

void ProjectRecovery::handleCopyFinished(const QString& folderPath, int result, const QDateTime& time,
                                         const QString& error)
{
  // A copy of the project shown before: nothing to say of it.
  if (folderPath != _session.folder().path())
  {
    updateStatus();
    return;
  }
  if (result == RecoveryFolder::Failed)
  {
    qWarning().noquote() << "Cannot write a backup copy in" << folderPath << ":" << error;
    _lastCopyFailed = true;
  }
  else
  {
    _lastCopy = time;
    _lastCopyFailed = false;
  }
  updateStatus();
}

QString ProjectRecovery::statusText() const
{
  if (!_enabled)
    return QString();
  if (_writer->isBusy())
    return tr("Writing a backup copy…");
  if (_schedule.isPaused())
    return tr("Backup copies paused");
  if (_lastCopyFailed)
    return tr("Backup copy failed: see the console");
  if (!_lastCopy.isValid())
    return QString();
  const qint64 minutes = _lastCopy.secsTo(QDateTime::currentDateTime()) / SECONDS_PER_MINUTE;
  if (minutes < 1)
    return tr("Backup copy a few seconds ago");
  if (minutes < MINUTES_PER_HOUR)
    return tr("Backup copy %n min ago", "", int(minutes));
  return tr("Backup copy at %1").arg(QLocale().toString(_lastCopy.time(), QLocale::ShortFormat));
}

void ProjectRecovery::updateStatus()
{
  const QString text = statusText();
  if (text == _statusText)
    return;
  _statusText = text;
  emit statusChanged();
}

} // namespace mmp
