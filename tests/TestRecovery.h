/*
 * TestRecovery.h
 *
 * Unit tests for the backup copies of the projects: when they are made, which are kept,
 * how they are written and found again.
 *
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef TEST_RECOVERY_H_
#define TEST_RECOVERY_H_

#include <QtTest/QtTest>

class TestRecovery: public QObject
{
  Q_OBJECT

private slots:
  void initTestCase();

  // When a copy is due.
  void dueAfterMaxChanges();
  void dueAfterMaxDelay();
  void waitsForCalm();
  void waitsForGestureEnd();
  void forcedWhenChangesNeverStop();
  void neverDueWhenPaused();
  void resetStartsAgain();

  // Which copies are kept.
  void keepsLatestCopies();
  void keepsAtLeastOneCopy();

  // How copies are written and found again.
  void writesCopy();
  void skipsUnchangedCopy();
  void removesCopiesNotKept();
  void failedWriteKeepsEarlierCopies();
  void copyKeepsMediaPaths();
  void findsCopiesOfProjectFile();
  void liveWitnessIsNotOrphan();
  void stoppedMapMapLeavesOrphan();
  void saveRemovesWitnessKeepsCopies();
  void secondMapMapTakesOtherFolder();
  void untitledFolderRemovedWhenLeft();
  void notesFailedRecovery();
  void listingKeepsEverything();
  void adoptsRecoveredFolder();
  void countsElements();
  void removesOldFolders();
  void removesAllFoldersNotInUse();
  void writesInThread();
};

#endif /* TEST_RECOVERY_H_ */
