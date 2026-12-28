/*
 * TestProjectRoundTrip.h
 *
 * Reads every project in tests/fixtures/, writes it, reads it back and writes
 * it again. Nothing in the fixture may be lost or changed along the way, and
 * the two writes must be identical. To cover a new case, drop a new .mmp file
 * in tests/fixtures/: no code to add.
 *
 * (c) 2026 Alexandre Quessy
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef TEST_PROJECT_ROUND_TRIP_H_
#define TEST_PROJECT_ROUND_TRIP_H_

#include <QtTest/QtTest>

class TestProjectRoundTrip : public QObject
{
  Q_OBJECT

private slots:
  void initTestCase();
  void cleanupTestCase();

  void roundTrip_data();
  void roundTrip();

  void writesStableBeta2Project();
  void readsTheCurvesOfFreeShapes();
  void setsBulkFreeShapeVerticesWithoutMovingSourceForAWholeShapeMove();
  void convertsColorSources_data();
  void convertsColorSources();
  void rejectsLegacyXml();
  void rejectsNonProjectJson();
  void rejectsInvalidJson();
  void validatesBeforeReplacingProject();
  void keepsMediaUriWhenLocateIsCancelled();
  void resolvesProjectMediaPaths();
  void skipsLayerWithoutSource();
  void opensBeta2GeneratorsAsShaders();
  void keepsTheSettingsOfThePatterns();
  void opensPatternsBeforeThePalette();
  void keepsSourcesOfUnknownTypes();
  void formatVersionsCompareInOrder();
  void tellsProjectsOfNewerFormats();
  void readsFormerKeys();
  void prefersNewKeysOverFormerKeys();
  void skipsUnusableLayers();
  void derivesEllipseCenter();
  void readsFreeShapes();
  void keepsOutputResolution();
  void skipsInvalidOutputResolution();
  void keepsLinks();
  void keepsCuesWithRelativePaths();
  void keepsLinksItCannotUse();
  void keepsMidiLinks();
  void leavesOutLinksOfDeletedLayers();
  void keepsUnknownTopKeys();
  void keepsVideoMuteOnly();
  void keepsEffects();
  void projectWithoutEffectsWritesNone();
  void keepsGroups();
  void keepsTheEffectsOfGroups();
  void skipsUnreadableGroups();
  void projectWithoutGroupsWritesNone();
  void keepsPerformanceMode();
  void projectInEditModeWritesNoMode();
  void keepsTheGeneralVolumeButNotTheMute();
  void keepsTheGeneralOpacityAndLinkButNotTheBlackOut();
  void projectAtFullVolumeWritesNoVolume();
  void keepsBlendModes();
  void saveReplacesTheFormerFile();
  void saveKeepsTheFormerFileWhenItFails();
  void writeReportsAnIncompleteWrite();

private:
  QString _previousDir;
};

#endif /* TEST_PROJECT_ROUND_TRIP_H_ */
