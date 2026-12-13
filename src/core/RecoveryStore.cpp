/*
 * RecoveryStore.cpp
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

#include "RecoveryStore.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QSaveFile>
#include <QStandardPaths>
#include <QThread>

#include <algorithm>

#include "ProjectLabels.h"

namespace mmp {

const char* const RecoveryFolder::WITNESS_FILE = "unsaved";
const char* const RecoveryFolder::LOCK_FILE = "session.lock";
const char* const RecoveryFolder::INDEX_FILE = "index.json";
const char* const RecoveryFolder::RECOVERING_FILE = "recovering";
const char* const RecoveryFolder::LOG_FILE = "mapmap.log";
const char* const RecoveryFolder::COPY_SUFFIX = ".mmp";
const char* const RecoveryFolder::COPY_NAME_FORMAT = "yyyy-MM-dd_HH-mm-ss";

const char* const RecoveryStore::ROOT_FOLDER = "recovery";

namespace {

/// Keys of the index of the copies.
const char* const INDEX_PROJECT = "project";
const char* const INDEX_COPIES = "copies";
const char* const INDEX_FILE_NAME = "file";
const char* const INDEX_TIME = "time";
const char* const INDEX_HASH = "hash";

/// Hexadecimal digits of the fingerprint of a project path kept in the name of its folder.
const int FOLDER_HASH_DIGITS = 16;
/// Prefix of the folders of untitled projects.
const char* const UNTITLED_PREFIX = "untitled-";
/// Format of the time in the name of the folder of an untitled project.
const char* const UNTITLED_TIME_FORMAT = "yyyyMMdd-HHmmss-zzz";
/// Most copies with the same name, when several are made in the same second.
const int MAX_SAME_NAME = 100;
/// Pause between two looks at the copies being written, in milliseconds.
const int WAIT_STEP_MS = 10;

/// Reads the index of the copies of a folder; an index missing or damaged reads as empty.
QJsonObject readIndex(const QString& path)
{
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly))
    return {};
  return QJsonDocument::fromJson(file.readAll()).object();
}

/// Writes the index of the copies of a folder, whole or not at all.
bool writeIndex(const QString& path, const QJsonObject& index)
{
  QSaveFile file(path);
  if (!file.open(QIODevice::WriteOnly))
    return false;
  const QByteArray bytes = QJsonDocument(index).toJson(QJsonDocument::Indented);
  return file.write(bytes) == bytes.size() && file.commit();
}

/// Returns the fingerprint of the contents of a copy.
QString contentHash(const QByteArray& bytes)
{
  return QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
}

/// Returns the path of a project file as it names its folder.
QString normalizedProjectPath(const QString& projectFile)
{
  QString path = QDir::cleanPath(QFileInfo(projectFile).absoluteFilePath());
#ifdef Q_OS_WIN
  // The same file, whatever the case of its name.
  path = path.toLower();
#endif
  return path;
}

/// Returns true when two project files are the same, an empty name being an untitled project.
bool sameProject(const QString& a, const QString& b)
{
  if (a.isEmpty() || b.isEmpty())
    return a.isEmpty() && b.isEmpty();
  return normalizedProjectPath(a) == normalizedProjectPath(b);
}

/// Returns a lock for the folder @a path, which a dead MapMap leaves free whatever its age.
std::unique_ptr<QLockFile> folderLock(const QString& path)
{
  auto lock = std::make_unique<QLockFile>(QDir(path).filePath(RecoveryFolder::LOCK_FILE));
  // Never free a lock for its age: only when the MapMap that took it is no longer running.
  lock->setStaleLockTime(0);
  return lock;
}

/// Returns the copies, the latest first.
void sortLatestFirst(QList<RecoveryCopyInfo>& copies)
{
  std::sort(copies.begin(), copies.end(), [](const RecoveryCopyInfo& a, const RecoveryCopyInfo& b) {
    return a.time > b.time;
  });
}

} // namespace

RecoveryFolder::RecoveryFolder(const QString& path) :
  _path(path.isEmpty() ? QString() : QDir(path).absolutePath())
{
}

QString RecoveryFolder::filePath(const char* name) const
{
  return QDir(_path).filePath(QString::fromLatin1(name));
}

bool RecoveryFolder::exists() const
{
  return !_path.isEmpty() && QDir(_path).exists();
}

QString RecoveryFolder::projectFile() const
{
  return readIndex(filePath(INDEX_FILE)).value(INDEX_PROJECT).toString();
}

QList<RecoveryCopyInfo> RecoveryFolder::copies() const
{
  QList<RecoveryCopyInfo> result;
  if (!exists())
    return result;

  QFile note(filePath(RECOVERING_FILE));
  const QString recovering = note.open(QIODevice::ReadOnly) ? QString::fromUtf8(note.readAll()).trimmed() : QString();

  // The copies of the index, then those it does not know, dated by their name.
  QStringList known;
  const QJsonArray entries = readIndex(filePath(INDEX_FILE)).value(INDEX_COPIES).toArray();
  for (const QJsonValue& value : entries)
  {
    const QJsonObject entry = value.toObject();
    const QString name = entry.value(INDEX_FILE_NAME).toString();
    const QString path = QDir(_path).filePath(name);
    if (name.isEmpty() || !QFileInfo::exists(path))
      continue;
    known << name;
    RecoveryCopyInfo info;
    info.filePath = path;
    info.time = QDateTime::fromString(entry.value(INDEX_TIME).toString(), Qt::ISODateWithMs);
    info.failedRecovery = (name == recovering);
    result.append(info);
  }
  const QStringList files = QDir(_path).entryList({ QString("*") + COPY_SUFFIX }, QDir::Files);
  for (const QString& name : files)
  {
    if (known.contains(name))
      continue;
    const QString stem = name.left(name.size() - int(qstrlen(COPY_SUFFIX)));
    QDateTime time = QDateTime::fromString(stem.left(int(qstrlen(COPY_NAME_FORMAT))), COPY_NAME_FORMAT);
    if (!time.isValid())
      time = QFileInfo(QDir(_path).filePath(name)).lastModified();
    RecoveryCopyInfo info;
    info.filePath = QDir(_path).filePath(name);
    info.time = time;
    info.failedRecovery = (name == recovering);
    result.append(info);
  }
  sortLatestFirst(result);
  return result;
}

bool RecoveryFolder::hasWitness() const
{
  return exists() && QFileInfo::exists(filePath(WITNESS_FILE));
}

bool RecoveryFolder::isInUse() const
{
  if (!exists())
    return false;
  std::unique_ptr<QLockFile> lock = folderLock(_path);
  if (lock->tryLock(0))
  {
    // Free, or left by a MapMap that no longer runs: let it go again.
    lock->unlock();
    return false;
  }
  return lock->error() == QLockFile::LockFailedError;
}

bool RecoveryFolder::isOrphan() const
{
  return hasWitness() && !isInUse();
}

void RecoveryFolder::removeWitness() const
{
  if (exists())
    QFile::remove(filePath(WITNESS_FILE));
}

void RecoveryFolder::noteRecovering(const QString& copyFile) const
{
  QSaveFile note(filePath(RECOVERING_FILE));
  if (note.open(QIODevice::WriteOnly))
  {
    note.write(QFileInfo(copyFile).fileName().toUtf8());
    note.commit();
  }
}

void RecoveryFolder::noteRecovered() const
{
  QFile::remove(filePath(RECOVERING_FILE));
}

bool RecoveryFolder::remove() const
{
  return exists() && QDir(_path).removeRecursively();
}

QString RecoveryFolder::logFilePath() const
{
  return _path.isEmpty() ? QString() : filePath(LOG_FILE);
}

RecoveryFolder::WriteResult RecoveryFolder::writeCopy(const QByteArray& bytes, const QString& projectFile,
                                                      const QDateTime& time, const RecoveryRetention& retention,
                                                      QString* error) const
{
  auto fail = [error](const QString& message) {
    if (error)
      *error = message;
    return Failed;
  };
  if (!exists())
    return fail(QStringLiteral("The folder of the backup copies is missing."));

  const QString indexPath = filePath(INDEX_FILE);
  QJsonObject index = readIndex(indexPath);
  QJsonArray entries = index.value(INDEX_COPIES).toArray();
  const QString hash = contentHash(bytes);

  // The same project as in the latest copy: nothing to write.
  QDateTime latestTime;
  QString latestHash;
  for (const QJsonValue& value : entries)
  {
    const QJsonObject entry = value.toObject();
    const QDateTime entryTime = QDateTime::fromString(entry.value(INDEX_TIME).toString(), Qt::ISODateWithMs);
    if (!QFileInfo::exists(QDir(_path).filePath(entry.value(INDEX_FILE_NAME).toString())))
      continue;
    if (!latestTime.isValid() || entryTime > latestTime)
    {
      latestTime = entryTime;
      latestHash = entry.value(INDEX_HASH).toString();
    }
  }
  if (latestHash == hash)
    return Unchanged;

  // A name of its own, even for two copies of the same second.
  const QString stem = time.toLocalTime().toString(COPY_NAME_FORMAT);
  QString name = stem + COPY_SUFFIX;
  for (int i = 2; QFileInfo::exists(QDir(_path).filePath(name)); i++)
  {
    if (i > MAX_SAME_NAME)
      return fail(QStringLiteral("Too many backup copies in the same second."));
    name = QString("%1_%2%3").arg(stem).arg(i).arg(COPY_SUFFIX);
  }

  // Written whole, or not at all: QSaveFile only gives the copy its name once complete.
  QSaveFile file(QDir(_path).filePath(name));
  if (!file.open(QIODevice::WriteOnly))
    return fail(file.errorString());
  if (file.write(bytes) != bytes.size())
  {
    const QString message = file.errorString();
    file.cancelWriting();
    return fail(message);
  }
  if (!file.commit())
    return fail(file.errorString());

  QJsonObject entry;
  entry[INDEX_FILE_NAME] = name;
  entry[INDEX_TIME] = time.toUTC().toString(Qt::ISODateWithMs);
  entry[INDEX_HASH] = hash;
  entries.append(entry);

  // Only the copies the retention keeps stay; the others are removed with their entry.
  QList<QDateTime> times;
  for (const QJsonValue& value : entries)
    times.append(QDateTime::fromString(value.toObject().value(INDEX_TIME).toString(), Qt::ISODateWithMs));
  const QList<QDateTime> kept = retention.toKeep(times);
  QJsonArray keptEntries;
  for (const QJsonValue& value : entries)
  {
    const QJsonObject keptEntry = value.toObject();
    const QString entryFile = QDir(_path).filePath(keptEntry.value(INDEX_FILE_NAME).toString());
    if (!QFileInfo::exists(entryFile))
      continue;
    if (kept.contains(QDateTime::fromString(keptEntry.value(INDEX_TIME).toString(), Qt::ISODateWithMs)))
      keptEntries.append(keptEntry);
    else
      QFile::remove(entryFile);
  }

  index[INDEX_PROJECT] = projectFile.isEmpty() ? QString() : QFileInfo(projectFile).absoluteFilePath();
  index[INDEX_COPIES] = keptEntries;
  if (!writeIndex(indexPath, index))
    return fail(QStringLiteral("Cannot write the index of the backup copies."));
  return Written;
}

QString RecoveryStore::defaultRoot()
{
  return QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)).filePath(ROOT_FOLDER);
}

RecoveryStore::RecoveryStore(const QString& root) :
  _root(QDir(root).absolutePath())
{
}

QString RecoveryStore::folderName(const QString& projectFile)
{
  if (projectFile.isEmpty())
    return {};
  const QByteArray hash = QCryptographicHash::hash(normalizedProjectPath(projectFile).toUtf8(),
                                                   QCryptographicHash::Sha256).toHex();
  return QString::fromLatin1(hash.left(FOLDER_HASH_DIGITS));
}

QList<RecoveryFolder> RecoveryStore::folders() const
{
  QList<RecoveryFolder> result;
  const QDir root(_root);
  for (const QString& name : root.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
    result.append(RecoveryFolder(root.filePath(name)));
  return result;
}

QList<RecoveryFolder> RecoveryStore::foldersOf(const QString& projectFile) const
{
  QList<RecoveryFolder> result;
  const QString base = folderName(projectFile);
  if (base.isEmpty())
    return result;
  for (const RecoveryFolder& folder : folders())
  {
    const QString name = QFileInfo(folder.path()).fileName();
    if (name == base || name.startsWith(base + "-"))
      result.append(folder);
  }
  return result;
}

QList<RecoveryCopyInfo> RecoveryStore::copiesOf(const QString& projectFile) const
{
  QList<RecoveryCopyInfo> result;
  for (const RecoveryFolder& folder : foldersOf(projectFile))
    result.append(folder.copies());
  sortLatestFirst(result);
  return result;
}

QList<RecoveryFolder> RecoveryStore::orphansOf(const QString& projectFile) const
{
  QList<RecoveryFolder> result;
  for (const RecoveryFolder& folder : foldersOf(projectFile))
    if (folder.isOrphan() && !folder.copies().isEmpty())
      result.append(folder);
  return result;
}

QList<RecoveryFolder> RecoveryStore::orphans() const
{
  QList<QPair<QDateTime, RecoveryFolder>> found;
  for (const RecoveryFolder& folder : folders())
  {
    if (!folder.isOrphan())
      continue;
    const QList<RecoveryCopyInfo> copies = folder.copies();
    if (!copies.isEmpty())
      found.append({ copies.first().time, folder });
  }
  std::sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
  QList<RecoveryFolder> result;
  for (const auto& entry : found)
    result.append(entry.second);
  return result;
}

QDateTime RecoveryStore::lastChange(const RecoveryFolder& folder)
{
  const QList<RecoveryCopyInfo> copies = folder.copies();
  return copies.isEmpty() ? QFileInfo(folder.path()).lastModified() : copies.first().time;
}

int RecoveryStore::removeOlderThan(const QDateTime& limit) const
{
  int removed = 0;
  for (const RecoveryFolder& folder : folders())
    if (lastChange(folder) < limit && !folder.isInUse() && folder.remove())
      removed++;
  return removed;
}

int RecoveryStore::removeAll() const
{
  int removed = 0;
  for (const RecoveryFolder& folder : folders())
    if (!folder.isInUse() && folder.remove())
      removed++;
  return removed;
}

RecoveryFolder RecoveryStore::folderOf(const QString& copyFile)
{
  return RecoveryFolder(QFileInfo(copyFile).absolutePath());
}

bool RecoveryStore::countElements(const QString& fileName, int* layers, int* sources)
{
  QFile file(fileName);
  if (!file.open(QIODevice::ReadOnly))
    return false;
  const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
  if (!document.isObject())
    return false;
  const QJsonObject project = document.object();
  if (layers)
    *layers = int(project.value(ProjectLabels::LAYERS).toArray().size());
  if (sources)
    *sources = int(project.value(ProjectLabels::SOURCES).toArray().size());
  return true;
}

RecoverySession::RecoverySession(const RecoveryStore& store) :
  _store(store),
  _unsaved(false)
{
}

RecoverySession::~RecoverySession()
{
  release();
}

void RecoverySession::setProjectFile(const QString& projectFile)
{
  // The same file, saved again: the same folder. An untitled project is always a new one.
  if (!projectFile.isEmpty() && sameProject(projectFile, _projectFile))
    return;
  release();
  _projectFile = projectFile;
}

bool RecoverySession::lockFolder(const QString& path)
{
  if (!QDir().mkpath(path))
    return false;
  std::unique_ptr<QLockFile> lock = folderLock(path);
  if (!lock->tryLock(0))
    return false;
  _lock = std::move(lock);
  _folderPath = QDir(path).absolutePath();
  return true;
}

bool RecoverySession::markUnsaved()
{
  if (_folderPath.isEmpty())
  {
    const QDir root(_store.root());
    if (_projectFile.isEmpty())
    {
      const QString name = QString("%1%2-%3").arg(UNTITLED_PREFIX)
          .arg(QDateTime::currentDateTime().toString(UNTITLED_TIME_FORMAT))
          .arg(QCoreApplication::applicationPid());
      lockFolder(root.filePath(name));
    }
    else
    {
      // A folder that no other running MapMap works in.
      const QString base = RecoveryStore::folderName(_projectFile);
      for (int i = 1; i <= MAX_FOLDERS_PER_PROJECT && _folderPath.isEmpty(); i++)
        lockFolder(root.filePath(i == 1 ? base : QString("%1-%2").arg(base).arg(i)));
    }
    if (_folderPath.isEmpty())
      return false;
  }

  if (!_unsaved)
  {
    QSaveFile witness(QDir(_folderPath).filePath(RecoveryFolder::WITNESS_FILE));
    if (witness.open(QIODevice::WriteOnly))
    {
      witness.write(QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs).toUtf8());
      witness.commit();
    }
    _unsaved = true;
  }
  return true;
}

void RecoverySession::markSaved()
{
  if (!_folderPath.isEmpty())
    RecoveryFolder(_folderPath).removeWitness();
  _unsaved = false;
}

bool RecoverySession::adopt(const RecoveryFolder& folder)
{
  // A copy of the folder worked in: the same folder, with its copies.
  if (_folderPath.isEmpty() || QDir(folder.path()) != QDir(_folderPath))
  {
    release();
    _projectFile = folder.projectFile();
    if (!lockFolder(folder.path()))
      return false;
  }
  // The recovered project is not saved.
  _unsaved = false;
  return markUnsaved();
}

void RecoverySession::unlock()
{
  _lock.reset();
  _folderPath.clear();
  _unsaved = false;
}

void RecoverySession::release()
{
  if (_folderPath.isEmpty())
    return;
  const RecoveryFolder folder(_folderPath);
  _lock.reset();
  // Nothing could open the copies of an untitled project left normally.
  if (_projectFile.isEmpty())
    folder.remove();
  else
    folder.removeWitness();
  _folderPath.clear();
  _unsaved = false;
}

RecoveryWriter::RecoveryWriter(QObject* parent) :
  QObject(parent),
  _thread(new QThread),
  _worker(new QObject),
  _pending(0)
{
  _thread->setObjectName("RecoveryWriter");
  _worker->moveToThread(_thread);
  _thread->start(QThread::LowPriority);
}

RecoveryWriter::~RecoveryWriter()
{
  // The copies already given are written before the thread stops.
  QThread* thread = _thread;
  QMetaObject::invokeMethod(_worker, [thread]() { thread->quit(); }, Qt::QueuedConnection);
  _thread->wait();
  delete _worker;
  delete _thread;
}

void RecoveryWriter::write(const RecoveryFolder& folder, const QByteArray& bytes, const QString& projectFile,
                           const QDateTime& time, const RecoveryRetention& retention)
{
  _pending++;
  QMetaObject::invokeMethod(_worker, [this, folder, bytes, projectFile, time, retention]() {
    QString error;
    const RecoveryFolder::WriteResult result = folder.writeCopy(bytes, projectFile, time, retention, &error);
    QMetaObject::invokeMethod(this, [this, folder, result, time, error]() {
      _pending--;
      emit finished(folder.path(), int(result), time, error);
    }, Qt::QueuedConnection);
  }, Qt::QueuedConnection);
}

bool RecoveryWriter::waitForFinished(int timeoutMs)
{
  QElapsedTimer timer;
  timer.start();
  while (_pending > 0)
  {
    if (timer.elapsed() > timeoutMs)
      return false;
    QCoreApplication::processEvents(QEventLoop::AllEvents, WAIT_STEP_MS);
    QThread::msleep(1);
  }
  return true;
}

} // namespace mmp
