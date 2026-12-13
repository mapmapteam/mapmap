/*
 * RecoveryStore.h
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

#ifndef RECOVERY_STORE_H_
#define RECOVERY_STORE_H_

#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QObject>
#include <QString>

#include <memory>

#include "RecoveryPolicy.h"

class QLockFile;
class QThread;

namespace mmp {

/// What is known of one backup copy of a project.
struct RecoveryCopyInfo
{
  /// The absolute path of the copy.
  QString filePath;
  /// When it was made.
  QDateTime time;
  /// True when MapMap stopped while it was opening this copy.
  bool failedRecovery = false;
};

/**
 * The folder of the backup copies of one project, as one MapMap made them.
 *
 * It holds the copies, named by their date and time, an index of their contents, the witness
 * ("a MapMap has changes of this project not yet saved"), the lock of the MapMap that works in
 * it, the note of a copy being recovered, and the log of the last session. A folder whose
 * witness is there while no running MapMap holds its lock is orphan: its MapMap stopped
 * before saving.
 */
class RecoveryFolder
{
public:
  /// Name of the file that says a MapMap has changes not yet saved.
  static const char* const WITNESS_FILE;
  /// Name of the lock held by the MapMap that works in the folder.
  static const char* const LOCK_FILE;
  /// Name of the index of the copies.
  static const char* const INDEX_FILE;
  /// Name of the note of a copy being recovered.
  static const char* const RECOVERING_FILE;
  /// Name of the log of the last session.
  static const char* const LOG_FILE;
  /// Extension of the copies, that of the projects.
  static const char* const COPY_SUFFIX;
  /// Format of the names of the copies, without their extension.
  static const char* const COPY_NAME_FORMAT;

  /// What writing a copy did.
  enum WriteResult
  {
    Written,    ///< The copy was written.
    Unchanged,  ///< The project was the same as in the latest copy: nothing was written.
    Failed      ///< The copy could not be written; the earlier ones are intact.
  };

  RecoveryFolder() = default;
  explicit RecoveryFolder(const QString& path);

  /// Returns the absolute path of the folder.
  QString path() const { return _path; }

  /// Returns true when the folder exists.
  bool exists() const;

  /// Returns the project file the copies come from, or an empty string for an untitled project.
  QString projectFile() const;

  /// Returns the copies, the latest first.
  QList<RecoveryCopyInfo> copies() const;

  /// Returns true when a MapMap had changes not yet saved in it.
  bool hasWitness() const;

  /// Returns true when a running MapMap, this one included, works in this folder.
  bool isInUse() const;

  /// Returns true when the MapMap that worked in it stopped before its changes were saved.
  bool isOrphan() const;

  /// Removes the witness, keeping the copies.
  void removeWitness() const;

  /// Notes that @a copyFile is being opened; noteRecovered() removes the note.
  void noteRecovering(const QString& copyFile) const;
  /// Removes the note written by noteRecovering().
  void noteRecovered() const;

  /// Removes the folder and everything in it.
  bool remove() const;

  /// Returns the path of the log of the last session kept with the copies.
  QString logFilePath() const;

  /**
   * Writes a copy of a project, made of @a bytes, at @a time, then removes the copies the
   * @a retention does not keep. The copy is first written to a temporary file, which only
   * takes its name once complete. Nothing is written when @a bytes are those of the latest
   * copy. Safe to call from another thread than the one that made the folder.
   */
  WriteResult writeCopy(const QByteArray& bytes, const QString& projectFile, const QDateTime& time,
                        const RecoveryRetention& retention, QString* error = nullptr) const;

private:
  QString filePath(const char* name) const;

  QString _path;
};

/**
 * The backup copies of every project, one folder each, under a root folder: by default
 * "recovery" in the local data folder of MapMap, which the systems hide.
 */
class RecoveryStore
{
public:
  /// Name of the folder of the copies in the local data folder of MapMap.
  static const char* const ROOT_FOLDER;

  /// Returns the folder of the copies in the local data folder of MapMap.
  static QString defaultRoot();

  explicit RecoveryStore(const QString& root = defaultRoot());

  /// Returns the absolute path of the root folder.
  QString root() const { return _root; }

  /// Returns the name of the first folder of the copies of @a projectFile.
  static QString folderName(const QString& projectFile);

  /// Returns the folders of the copies of @a projectFile: several when several MapMap worked on it.
  QList<RecoveryFolder> foldersOf(const QString& projectFile) const;

  /// Returns the copies of @a projectFile from all its folders, the latest first.
  QList<RecoveryCopyInfo> copiesOf(const QString& projectFile) const;

  /// Returns the orphan folders of @a projectFile.
  QList<RecoveryFolder> orphansOf(const QString& projectFile) const;

  /// Returns every orphan folder that has copies, the one of the latest copy first.
  QList<RecoveryFolder> orphans() const;

  /// Returns when the latest copy of @a folder was made, or when the folder changed without copies.
  static QDateTime lastChange(const RecoveryFolder& folder);

  /**
   * Removes the folders whose latest copy is older than @a limit, unless a running MapMap
   * works in them; returns how many were removed.
   */
  int removeOlderThan(const QDateTime& limit) const;

  /// Removes every folder that no running MapMap works in; returns how many were removed.
  int removeAll() const;

  /// Returns the folder that holds @a copyFile.
  static RecoveryFolder folderOf(const QString& copyFile);

  /**
   * Reads the numbers of layers and sources of the project file @a fileName, without opening
   * the project; returns false when it cannot be read.
   */
  static bool countElements(const QString& fileName, int* layers, int* sources);

private:
  QList<RecoveryFolder> folders() const;

  QString _root;
};

/**
 * The folder in which one running MapMap makes the backup copies of its open project.
 *
 * The session takes a folder at the first change not yet saved, and holds its lock as long as
 * it works in it: another MapMap on the same project file takes another folder. It sets the
 * witness at each first change not yet saved, removes it when the project is saved, and keeps
 * the copies. Leaving an untitled project removes its folder: nothing could open its copies.
 */
class RecoverySession
{
public:
  /// Most folders of one project file, for as many MapMap working on it at once.
  static const int MAX_FOLDERS_PER_PROJECT = 16;

  explicit RecoverySession(const RecoveryStore& store);
  ~RecoverySession();

  /// Works on @a projectFile from now on (an empty string for an untitled project).
  void setProjectFile(const QString& projectFile);
  /// Returns the project file worked on.
  QString projectFile() const { return _projectFile; }

  /**
   * Notes that the project has changes not yet saved: takes a folder if needed and sets the
   * witness. Returns false when no folder could be taken.
   */
  bool markUnsaved();

  /// Notes that the project was saved: removes the witness and keeps the copies.
  void markSaved();

  /// Goes on working in @a folder, after one of its copies was recovered; keeps its witness.
  bool adopt(const RecoveryFolder& folder);

  /// Leaves the folder, as when MapMap quits normally.
  void release();

  /// Lets the folder go, leaving everything in it as it is: its copies could not be opened.
  void unlock();

  /// Returns the folder worked in, or an invalid folder when none was taken.
  RecoveryFolder folder() const { return RecoveryFolder(_folderPath); }
  /// Returns true when a folder was taken.
  bool hasFolder() const { return !_folderPath.isEmpty(); }

private:
  bool lockFolder(const QString& path);

  RecoveryStore _store;
  QString _projectFile;
  QString _folderPath;
  std::unique_ptr<QLockFile> _lock;
  bool _unsaved;
};

/**
 * Writes the backup copies in a thread of its own, so that the image goes on while the disk
 * works. The copies are written one after the other, in the order they are given.
 */
class RecoveryWriter : public QObject
{
  Q_OBJECT

public:
  explicit RecoveryWriter(QObject* parent = nullptr);
  ~RecoveryWriter() override;

  /// Writes a copy made of @a bytes in @a folder; finished() tells how it went.
  void write(const RecoveryFolder& folder, const QByteArray& bytes, const QString& projectFile,
             const QDateTime& time, const RecoveryRetention& retention);

  /// Returns true while copies are being written.
  bool isBusy() const { return _pending > 0; }

  /// Waits for the copies being written; returns false after @a timeoutMs.
  bool waitForFinished(int timeoutMs);

signals:
  /// A copy made at @a time was handled; @a result is a RecoveryFolder::WriteResult.
  void finished(const QString& folderPath, int result, const QDateTime& time, const QString& error);

private:
  QThread* _thread;
  QObject* _worker;
  int _pending;
};

} // namespace mmp

#endif /* RECOVERY_STORE_H_ */
