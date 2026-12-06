/*
 * TestSettings.h
 *
 * Unit tests for the settings of the model: their bounds, and the registry
 * that lists them.
 *
 * (c) 2026 Alexandre Quessy
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef TEST_SETTINGS_H_
#define TEST_SETTINGS_H_

#include <QtTest/QtTest>

class TestSettings: public QObject
{
  Q_OBJECT

private slots:
  void opacityIsClamped();
  void settingClampsToBounds();
  void rejectsNonFinite();
  void stepIsNotStrictByDefault();
  void integerIsRounded();
  void integerOutsideIntRangeIsRefused();
  void rangeNeverCrosses();
  void choiceKeepsMissingId();
  void readOnlyRefusesWrites();
  void resetRestoresDefault();
  void boundSettingUsesOwnerStorage();
  void pathFollowsStructure();
  void notifiesTopmostListener();
  void listFollowsCount();
  void findRejectsBadListIndex();
  void mountedGroupIsNotOwned();
  void destroyedMountedGroupDetachesSilently();
  void booleanRefusesOtherText();
  void bindRefusesHalfPair();
  void warnsOnBadDefault();
  void normalizedMapsBounds();
  void normalizedBooleanAndChoice();
  void unboundedHasNoNormalized();
  void displayScaleConverts();
  void textMatchesProjectFormat();
  void argumentsByType();
  void rejectsWrongType();
  void elementsDeclareTheirSettings();
  void shapeBuildsItsTreeWhenAsked();
  void treeWritesReachTheModel();
  void modelWritesNotifyTheTree();
  void opacityOverOscRangeIsClamped();
  void listShrinksWithMesh();
  void meshGridHasAMaximum();
  void oversizedMeshIsReducedOnRead();
  void mismatchedMeshIsMadeConsistentOnRead();
  void oversizedMeshesOfTextureLayerKeepEqualGrids();
  void rejectsUnknownSource();
  void replacingShapeRemountsTree();
  void meshGridsOfTextureLayerFollowEachOther();
  void readingKeepsDifferentMeshGrids();
  void inputPathFollowsOutputPath();
  void inputPathMovesOnlyAsAWhole();
  void inputPathDoesNotDriftAfterManyEdits();
  void writesNativeScalarSettings();
  void readToleratesNonTextValues();
  void unknownKeysSurviveRoundTrip();
  void runtimeSettingIsSavedAndRestored();
  void pendingValueReachesSettingBoundLater();
  void formerKeyIsReadThenWrittenUnderTheId();
  void idWinsOverFormerKey();
  void formerKeyReachesSettingAddedLater();
  void keysOfUnreadSettingsStayPending();
  void reservedKeysAreNotKept();
  void pointSettingIsNotWritten();
  void describesBoundsAndUnits();
  void describesNestedPaths();
  void valuesKeepLegacyKeys();
  void describesFlagsAndForms();
  void resetKeepsFreshElements();
  void buttonDoesItsActionOnTrue();
  void onlyBooleanCanBeButton();
  void activeFollowsBoolean();
  void activeFollowsChoice();
  void activeFollowsInclusiveBounds();
  void activeFollowsExclusiveBounds();
  void activeNeedsEveryCondition();
  void activeIgnoresMissingSetting();
  void inactiveSettingStaysWritable();
  void describesInactiveSettings();
};

#endif /* TEST_SETTINGS_H_ */
