/*
 * TestRecovery.cpp
 *
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "TestRecovery.h"

#include <QBuffer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QSignalSpy>
#include <QSysInfo>
#include <QTemporaryDir>

#include <algorithm>

#include "MappingManager.h"
#include "MetaObjectRegistry.h"
#include "ProjectReader.h"
#include "ProjectWriter.h"
#include "RecoveryPolicy.h"
#include "RecoveryStore.h"
#include "Source.h"

using namespace mmp;

namespace {

/// A moment used by the tests: a Sunday afternoon.
const QDate TEST_DAY(2026, 12, 13);
const QTime TEST_TIME(15, 0);
/// Days without change after which the folders of a test are old.
const int OLD_DAYS = 30;
/// Milliseconds in a second and seconds in a minute, to write the times of the schedule.
const qint64 MS_PER_SECOND = 1000;
const qint64 SECONDS_PER_MINUTE = 60;
/// A process number that no running program has, on any system.
const qint64 DEAD_PID = 4194303;
/// How long the tests wait for the thread that writes the copies.
const int WRITE_TIMEOUT_MS = 5000;

QDateTime testNow()
{
  return QDateTime(TEST_DAY, TEST_TIME);
}

/// Returns the bytes of a small project, different for each @a number.
QByteArray projectBytes(int number)
{
  QJsonObject project;
  project["version"] = "1.0.0";
  project["sources"] = QJsonArray();
  QJsonArray layers;
  for (int i = 0; i < number; i++)
    layers.append(QJsonObject{ { "id", i } });
  project["layers"] = layers;
  return QJsonDocument(project).toJson();
}

/// Makes a folder look like that of a MapMap stopped before saving: a copy, the witness, no lock.
RecoveryFolder makeStoppedFolder(const QString& root, const QString& name, const QString& projectFile)
{
  RecoveryFolder folder(QDir(root).filePath(name));
  QDir().mkpath(folder.path());
  folder.writeCopy(projectBytes(1), projectFile, QDateTime::currentDateTime(), RecoveryRetention());
  QFile witness(QDir(folder.path()).filePath(RecoveryFolder::WITNESS_FILE));
  if (witness.open(QIODevice::WriteOnly))
    witness.close();
  return folder;
}

} // namespace

void TestRecovery::initTestCase()
{
  // The types of the layers and sources read by copyKeepsMediaPaths().
  MetaObjectRegistry::instance().addBuiltinTypes();
}

void TestRecovery::dueAfterMaxChanges()
{
  RecoverySchedule schedule;
  for (int i = 0; i < RecoverySchedule::DEFAULT_MAX_CHANGES - 1; i++)
    schedule.addChange(i);
  QVERIFY(!schedule.isDue(10 * MS_PER_SECOND));
  schedule.addChange(RecoverySchedule::DEFAULT_MAX_CHANGES);
  QCOMPARE(schedule.pendingChanges(), RecoverySchedule::DEFAULT_MAX_CHANGES);
  QVERIFY(schedule.isDue(RecoverySchedule::DEFAULT_MAX_CHANGES + RecoverySchedule::QUIET_MS));
}

void TestRecovery::dueAfterMaxDelay()
{
  RecoverySchedule schedule;
  QVERIFY(!schedule.isDue(10 * SECONDS_PER_MINUTE * MS_PER_SECOND));
  schedule.addChange(0);
  QVERIFY(!schedule.isDue(RecoverySchedule::DEFAULT_MAX_DELAY_MS - 1));
  QVERIFY(schedule.isDue(RecoverySchedule::DEFAULT_MAX_DELAY_MS));

  schedule.reset();
  schedule.setMaxDelay(SECONDS_PER_MINUTE * MS_PER_SECOND);
  schedule.addChange(0);
  QVERIFY(schedule.isDue(SECONDS_PER_MINUTE * MS_PER_SECOND));
}

void TestRecovery::waitsForCalm()
{
  RecoverySchedule schedule;
  schedule.setMaxChanges(3);
  const qint64 last = 3 * MS_PER_SECOND;
  for (qint64 t = MS_PER_SECOND; t <= last; t += MS_PER_SECOND)
    schedule.addChange(t);
  QVERIFY(!schedule.isDue(last + RecoverySchedule::QUIET_MS - 1));
  QVERIFY(schedule.isDue(last + RecoverySchedule::QUIET_MS));
}

void TestRecovery::waitsForGestureEnd()
{
  RecoverySchedule schedule;
  schedule.setMaxChanges(1);
  schedule.addChange(0);
  schedule.setGestureActive(true, MS_PER_SECOND);
  QVERIFY(!schedule.isDue(10 * MS_PER_SECOND));
  const qint64 end = 20 * MS_PER_SECOND;
  schedule.setGestureActive(false, end);
  QVERIFY(!schedule.isDue(end + RecoverySchedule::QUIET_MS - 1));
  QVERIFY(schedule.isDue(end + RecoverySchedule::QUIET_MS));
}

void TestRecovery::forcedWhenChangesNeverStop()
{
  RecoverySchedule schedule;
  const qint64 forced = RecoverySchedule::FORCE_DELAY_FACTOR * RecoverySchedule::DEFAULT_MAX_DELAY_MS;
  // A change every half second, as a fader moved by MIDI would make.
  qint64 t = 0;
  for (; t < forced; t += MS_PER_SECOND / 2)
  {
    schedule.addChange(t);
    QVERIFY(!schedule.isDue(t));
  }
  schedule.addChange(t);
  QVERIFY(schedule.isDue(t));
}

void TestRecovery::neverDueWhenPaused()
{
  RecoverySchedule schedule;
  schedule.addChange(0);
  schedule.setPaused(true);
  QVERIFY(!schedule.isDue(RecoverySchedule::DEFAULT_MAX_DELAY_MS * 10));
  schedule.addChange(MS_PER_SECOND);
  QCOMPARE(schedule.pendingChanges(), 2);
  schedule.setPaused(false);
  QVERIFY(schedule.isDue(RecoverySchedule::DEFAULT_MAX_DELAY_MS * 10));
}

void TestRecovery::resetStartsAgain()
{
  RecoverySchedule schedule;
  schedule.addChange(0);
  schedule.reset();
  QVERIFY(!schedule.hasPendingChanges());
  QVERIFY(!schedule.isDue(RecoverySchedule::DEFAULT_MAX_DELAY_MS * 10));
  // The delay counts from the first change after the reset.
  const qint64 start = RecoverySchedule::DEFAULT_MAX_DELAY_MS * 10;
  schedule.addChange(start);
  QVERIFY(!schedule.isDue(start + RecoverySchedule::DEFAULT_MAX_DELAY_MS - 1));
  QVERIFY(schedule.isDue(start + RecoverySchedule::DEFAULT_MAX_DELAY_MS));
}

void TestRecovery::keepsLatestCopies()
{
  const QDateTime now = testNow();
  QList<QDateTime> copies;
  for (int i = 0; i < 15; i++)
    copies << now.addSecs(-i * SECONDS_PER_MINUTE);
  // In any order: the latest first.
  QList<QDateTime> shuffled = copies;
  std::reverse(shuffled.begin(), shuffled.end());
  QCOMPARE(RecoveryRetention().toKeep(shuffled), copies.mid(0, RecoveryRetention::DEFAULT_MAX_COPIES));
  QCOMPARE(RecoveryRetention(3).toKeep(copies), copies.mid(0, 3));
  QCOMPARE(RecoveryRetention(20).toKeep(copies), copies);
  QVERIFY(RecoveryRetention().toKeep({}).isEmpty());
}

void TestRecovery::keepsAtLeastOneCopy()
{
  const QList<QDateTime> copies = { testNow(), testNow().addSecs(-SECONDS_PER_MINUTE) };
  QCOMPARE(RecoveryRetention(0).maxCopies(), 1);
  QCOMPARE(RecoveryRetention(-5).toKeep(copies), QList<QDateTime>{ testNow() });
}

void TestRecovery::writesCopy()
{
  QTemporaryDir root;
  RecoveryFolder folder(QDir(root.path()).filePath("project"));
  QVERIFY(QDir().mkpath(folder.path()));
  const QString projectFile = QDir(root.path()).filePath("show.mmp");
  const QDateTime time = testNow();
  QCOMPARE(folder.writeCopy(projectBytes(2), projectFile, time, RecoveryRetention()), RecoveryFolder::Written);

  const QList<RecoveryCopyInfo> copies = folder.copies();
  QCOMPARE(copies.size(), 1);
  QCOMPARE(QFileInfo(copies.first().filePath).fileName(), QString("2026-12-13_15-00-00.mmp"));
  QCOMPARE(copies.first().time, time);
  QVERIFY(!copies.first().failedRecovery);
  QCOMPARE(folder.projectFile(), projectFile);
  QFile copy(copies.first().filePath);
  QVERIFY(copy.open(QIODevice::ReadOnly));
  QCOMPARE(copy.readAll(), projectBytes(2));

  // A second copy in the same second gets a name of its own.
  QCOMPARE(folder.writeCopy(projectBytes(3), projectFile, time, RecoveryRetention()), RecoveryFolder::Written);
  QCOMPARE(folder.copies().size(), 2);
}

void TestRecovery::skipsUnchangedCopy()
{
  QTemporaryDir root;
  RecoveryFolder folder(root.path());
  const QDateTime time = testNow();
  QCOMPARE(folder.writeCopy(projectBytes(1), {}, time, RecoveryRetention()), RecoveryFolder::Written);
  QCOMPARE(folder.writeCopy(projectBytes(1), {}, time.addSecs(SECONDS_PER_MINUTE), RecoveryRetention()),
           RecoveryFolder::Unchanged);
  QCOMPARE(folder.copies().size(), 1);
  // Undone then redone to another state: copied again.
  QCOMPARE(folder.writeCopy(projectBytes(2), {}, time.addSecs(2 * SECONDS_PER_MINUTE), RecoveryRetention()),
           RecoveryFolder::Written);
  QCOMPARE(folder.copies().size(), 2);
}

void TestRecovery::removesCopiesNotKept()
{
  QTemporaryDir root;
  RecoveryFolder folder(root.path());
  const RecoveryRetention retention(2);
  for (int i = 0; i < 4; i++)
    QCOMPARE(folder.writeCopy(projectBytes(i), {}, testNow().addSecs(i * SECONDS_PER_MINUTE), retention),
             RecoveryFolder::Written);
  const QList<RecoveryCopyInfo> copies = folder.copies();
  QCOMPARE(copies.size(), 2);
  QCOMPARE(copies.at(0).time, testNow().addSecs(3 * SECONDS_PER_MINUTE));
  QCOMPARE(copies.at(1).time, testNow().addSecs(2 * SECONDS_PER_MINUTE));
  QCOMPARE(QDir(root.path()).entryList({ "*.mmp" }, QDir::Files).size(), 2);
}

void TestRecovery::failedWriteKeepsEarlierCopies()
{
#ifdef Q_OS_WIN
  QSKIP("A folder cannot be made read-only for its owner on Windows.");
#else
  QTemporaryDir root;
  RecoveryFolder folder(root.path());
  QCOMPARE(folder.writeCopy(projectBytes(1), {}, testNow(), RecoveryRetention()), RecoveryFolder::Written);
  const QString earlier = folder.copies().first().filePath;

  // A full or failing disk: the folder refuses new files.
  const QFile::Permissions permissions = QFile::permissions(root.path());
  QVERIFY(QFile::setPermissions(root.path(), QFile::ReadOwner | QFile::ExeOwner));
  if (QFileInfo(root.path()).isWritable())
  {
    QFile::setPermissions(root.path(), permissions);
    QSKIP("Run with the rights to write anywhere.");
  }
  QString error;
  const RecoveryFolder::WriteResult result = folder.writeCopy(projectBytes(2), {}, testNow().addSecs(SECONDS_PER_MINUTE),
                                                              RecoveryRetention(), &error);
  QFile::setPermissions(root.path(), permissions);
  QCOMPARE(result, RecoveryFolder::Failed);
  QVERIFY(!error.isEmpty());
  QCOMPARE(folder.copies().size(), 1);
  QFile copy(earlier);
  QVERIFY(copy.open(QIODevice::ReadOnly));
  QCOMPARE(copy.readAll(), projectBytes(1));
  QCOMPARE(QDir(root.path()).entryList(QDir::Files | QDir::Hidden).filter(".mmp").size(), 1);
#endif
}

void TestRecovery::copyKeepsMediaPaths()
{
  QTemporaryDir temporary;
  QDir parent(temporary.path());
  QVERIFY(parent.mkpath("show/media"));
  QVERIFY(parent.mkpath("recovery/show"));
  const QString projectDir = parent.filePath("show");
  const QString media = parent.filePath("show/media/tiny.png");
  QVERIFY(QFile::copy(QStringLiteral(MAPMAP_TEST_FIXTURES_DIR) + "/media/tiny.png", media));

  // Written with the folder of the project, as MainWindow does, and kept elsewhere.
  RecoveryFolder folder(parent.filePath("recovery/show"));
  {
    MappingManager manager;
    QFile fixture(QStringLiteral(MAPMAP_TEST_FIXTURES_DIR) + "/quad-image.mmp");
    QVERIFY(fixture.open(QIODevice::ReadOnly));
    ProjectReader reader(manager, {}, projectDir);
    QVERIFY(reader.readFile(&fixture));
    QCOMPARE(manager.nSources(), 1);
    QCOMPARE(qSharedPointerCast<Image>(manager.getSource(0))->getUri(), media);

    QBuffer buffer;
    buffer.open(QIODevice::WriteOnly);
    QVERIFY(ProjectWriter(manager).writeFile(&buffer, projectDir));
    QCOMPARE(folder.writeCopy(buffer.data(), parent.filePath("show/show.mmp"), testNow(), RecoveryRetention()),
             RecoveryFolder::Written);
  }

  // Read again with the folder of the project, once the first one is closed: the media are
  // where they were.
  MappingManager recovered;
  QFile copy(folder.copies().first().filePath);
  QVERIFY(copy.open(QIODevice::ReadOnly));
  ProjectReader copyReader(recovered, {}, projectDir);
  QVERIFY(copyReader.readFile(&copy));
  QCOMPARE(recovered.nSources(), 1);
  QCOMPARE(qSharedPointerCast<Image>(recovered.getSource(0))->getUri(), media);
}

void TestRecovery::findsCopiesOfProjectFile()
{
  QTemporaryDir root;
  RecoveryStore store(root.path());
  const QString projectFile = QDir(root.path()).filePath("projects/show.mmp");
  RecoverySession session(store);
  session.setProjectFile(projectFile);
  QVERIFY(!session.hasFolder());
  QVERIFY(session.markUnsaved());
  QCOMPARE(QFileInfo(session.folder().path()).fileName(), RecoveryStore::folderName(projectFile));
  QCOMPARE(session.folder().writeCopy(projectBytes(1), projectFile, testNow(), RecoveryRetention()),
           RecoveryFolder::Written);

  // Found by the path of the project, written in another way.
  const QString samePath = QDir(root.path()).filePath("projects/../projects/./show.mmp");
  QCOMPARE(store.copiesOf(samePath).size(), 1);
  QVERIFY(store.copiesOf(QDir(root.path()).filePath("other.mmp")).isEmpty());
  QVERIFY(store.copiesOf({}).isEmpty());
}

void TestRecovery::liveWitnessIsNotOrphan()
{
  QTemporaryDir root;
  RecoveryStore store(root.path());
  RecoverySession session(store);
  const QString projectFile = QDir(root.path()).filePath("show.mmp");
  session.setProjectFile(projectFile);
  QVERIFY(session.markUnsaved());
  session.folder().writeCopy(projectBytes(1), projectFile, testNow(), RecoveryRetention());

  const RecoveryFolder folder = session.folder();
  QVERIFY(folder.hasWitness());
  QVERIFY(folder.isInUse());
  QVERIFY(!folder.isOrphan());
  QVERIFY(store.orphans().isEmpty());
  QVERIFY(store.orphansOf(projectFile).isEmpty());
  // Looking does not free the lock.
  QVERIFY(folder.isInUse());
}

void TestRecovery::stoppedMapMapLeavesOrphan()
{
  QTemporaryDir root;
  RecoveryStore store(root.path());
  const QString projectFile = QDir(root.path()).filePath("show.mmp");

  // No lock at all.
  const RecoveryFolder first = makeStoppedFolder(root.path(), RecoveryStore::folderName(projectFile), projectFile);
  QVERIFY(first.isOrphan());

  // A lock left by a MapMap that no longer runs, whatever its age.
  const RecoveryFolder second = makeStoppedFolder(root.path(), RecoveryStore::folderName(projectFile) + "-2",
                                                  projectFile);
  QFile lock(QDir(second.path()).filePath(RecoveryFolder::LOCK_FILE));
  QVERIFY(lock.open(QIODevice::WriteOnly));
  lock.write(QByteArray::number(DEAD_PID) + "\nmapmap\n" + QSysInfo::machineHostName().toUtf8() + "\n");
  lock.close();
  QVERIFY(second.isOrphan());

  QCOMPARE(store.orphansOf(projectFile).size(), 2);
  QCOMPARE(store.orphans().size(), 2);

  // A folder whose MapMap saved before stopping is not orphan.
  first.removeWitness();
  QCOMPARE(store.orphans().size(), 1);
}

void TestRecovery::saveRemovesWitnessKeepsCopies()
{
  QTemporaryDir root;
  RecoveryStore store(root.path());
  RecoverySession session(store);
  const QString projectFile = QDir(root.path()).filePath("show.mmp");
  session.setProjectFile(projectFile);
  QVERIFY(session.markUnsaved());
  session.folder().writeCopy(projectBytes(1), projectFile, testNow(), RecoveryRetention());
  session.markSaved();
  QVERIFY(!session.folder().hasWitness());
  QCOMPARE(store.copiesOf(projectFile).size(), 1);

  // The next change sets it again; leaving the project normally removes it, not the copies.
  QVERIFY(session.markUnsaved());
  QVERIFY(session.folder().hasWitness());
  const RecoveryFolder folder = session.folder();
  session.release();
  QVERIFY(!folder.hasWitness());
  QVERIFY(!folder.isInUse());
  QCOMPARE(store.copiesOf(projectFile).size(), 1);
}

void TestRecovery::secondMapMapTakesOtherFolder()
{
  QTemporaryDir root;
  RecoveryStore store(root.path());
  const QString projectFile = QDir(root.path()).filePath("show.mmp");
  RecoverySession first(store);
  RecoverySession second(store);
  first.setProjectFile(projectFile);
  second.setProjectFile(projectFile);
  QVERIFY(first.markUnsaved());
  QVERIFY(second.markUnsaved());
  QVERIFY(first.folder().path() != second.folder().path());
  QCOMPARE(store.foldersOf(projectFile).size(), 2);
  QVERIFY(store.orphansOf(projectFile).isEmpty());
}

void TestRecovery::untitledFolderRemovedWhenLeft()
{
  QTemporaryDir root;
  RecoveryStore store(root.path());
  RecoverySession session(store);
  session.setProjectFile({});
  QVERIFY(session.markUnsaved());
  const RecoveryFolder folder = session.folder();
  QVERIFY(folder.exists());
  QVERIFY(folder.writeCopy(projectBytes(1), {}, testNow(), RecoveryRetention()) == RecoveryFolder::Written);
  QVERIFY(folder.projectFile().isEmpty());

  // A new untitled project is another project.
  session.setProjectFile({});
  QVERIFY(!folder.exists());
}

void TestRecovery::notesFailedRecovery()
{
  QTemporaryDir root;
  const RecoveryFolder folder = makeStoppedFolder(root.path(), "project", {});
  folder.writeCopy(projectBytes(2), {}, QDateTime::currentDateTime().addSecs(SECONDS_PER_MINUTE), RecoveryRetention());
  const QString latest = folder.copies().first().filePath;

  folder.noteRecovering(latest);
  QVERIFY(folder.copies().first().failedRecovery);
  QVERIFY(!folder.copies().last().failedRecovery);
  folder.noteRecovered();
  QVERIFY(!folder.copies().first().failedRecovery);
}

void TestRecovery::listingKeepsEverything()
{
  QTemporaryDir root;
  RecoveryStore store(root.path());
  const QString projectFile = QDir(root.path()).filePath("show.mmp");
  const RecoveryFolder folder = makeStoppedFolder(root.path(), RecoveryStore::folderName(projectFile), projectFile);
  // Asked, then "Later": the next launch asks again.
  for (int i = 0; i < 2; i++)
  {
    QCOMPARE(store.orphansOf(projectFile).size(), 1);
    QCOMPARE(store.copiesOf(projectFile).size(), 1);
  }
  QVERIFY(folder.hasWitness());
  QVERIFY(!QFileInfo::exists(QDir(folder.path()).filePath(RecoveryFolder::LOCK_FILE)));
}

void TestRecovery::adoptsRecoveredFolder()
{
  QTemporaryDir root;
  RecoveryStore store(root.path());
  const RecoveryFolder stopped = makeStoppedFolder(root.path(), "untitled-stopped", {});
  RecoverySession session(store);
  QVERIFY(session.adopt(stopped));
  QCOMPARE(session.folder().path(), stopped.path());
  QVERIFY(stopped.hasWitness());
  QVERIFY(stopped.isInUse());
  QVERIFY(store.orphans().isEmpty());
}

void TestRecovery::countsElements()
{
  QTemporaryDir root;
  RecoveryFolder folder(root.path());
  folder.writeCopy(projectBytes(3), {}, testNow(), RecoveryRetention());
  int layers = -1;
  int sources = -1;
  QVERIFY(RecoveryStore::countElements(folder.copies().first().filePath, &layers, &sources));
  QCOMPARE(layers, 3);
  QCOMPARE(sources, 0);
  QVERIFY(!RecoveryStore::countElements(QDir(root.path()).filePath("missing.mmp"), &layers, &sources));
}

void TestRecovery::removesOldFolders()
{
  QTemporaryDir root;
  RecoveryStore store(root.path());
  const QDateTime now = QDateTime::currentDateTime();
  RecoveryFolder old(QDir(root.path()).filePath("old"));
  RecoveryFolder recent(QDir(root.path()).filePath("recent"));
  QVERIFY(QDir().mkpath(old.path()));
  QVERIFY(QDir().mkpath(recent.path()));
  old.writeCopy(projectBytes(1), {}, now.addDays(-OLD_DAYS - 1), RecoveryRetention());
  recent.writeCopy(projectBytes(1), {}, now.addDays(-OLD_DAYS + 1), RecoveryRetention());

  // An old folder that a running MapMap works in stays.
  RecoverySession session(store);
  QVERIFY(session.adopt(old));
  QCOMPARE(store.removeOlderThan(now.addDays(-OLD_DAYS)), 0);
  session.unlock();

  QCOMPARE(store.removeOlderThan(now.addDays(-OLD_DAYS)), 1);
  QVERIFY(!old.exists());
  QVERIFY(recent.exists());
}

void TestRecovery::removesAllFoldersNotInUse()
{
  QTemporaryDir root;
  RecoveryStore store(root.path());
  makeStoppedFolder(root.path(), "stopped", {});
  RecoverySession session(store);
  session.setProjectFile(QDir(root.path()).filePath("show.mmp"));
  QVERIFY(session.markUnsaved());
  QCOMPARE(store.removeAll(), 1);
  QVERIFY(session.folder().exists());
  session.release();
  QCOMPARE(store.removeAll(), 1);
  QVERIFY(QDir(root.path()).entryList(QDir::Dirs | QDir::NoDotAndDotDot).isEmpty());
}

void TestRecovery::writesInThread()
{
  QTemporaryDir root;
  RecoveryFolder folder(root.path());
  RecoveryWriter writer;
  QSignalSpy finished(&writer, &RecoveryWriter::finished);
  writer.write(folder, projectBytes(1), {}, testNow(), RecoveryRetention());
  writer.write(folder, projectBytes(1), {}, testNow().addSecs(SECONDS_PER_MINUTE), RecoveryRetention());
  QVERIFY(writer.isBusy());
  QVERIFY(writer.waitForFinished(WRITE_TIMEOUT_MS));
  QCOMPARE(finished.size(), 2);
  QCOMPARE(finished.at(0).at(1).toInt(), int(RecoveryFolder::Written));
  QCOMPARE(finished.at(1).at(1).toInt(), int(RecoveryFolder::Unchanged));
  QCOMPARE(folder.copies().size(), 1);
}
