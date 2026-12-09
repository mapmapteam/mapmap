/*
 * TestMappingManager.h
 *
 * Unit tests for MappingManager: adding, removing and finding sources and
 * layers by id and by name pattern (the lookup used by OSC control).
 *
 * (c) 2026 Alexandre Quessy
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef TEST_MAPPING_MANAGER_H_
#define TEST_MAPPING_MANAGER_H_

#include <QtTest/QtTest>

class TestMappingManager : public QObject
{
  Q_OBJECT

private slots:
  void addAndFindSources();
  void addAndFindLayers();
  void newLayersGoOnTop();
  void moveWithinStack();
  void undoMoveWithoutWindow();
  void reorderIsAtomic();
  void findByNamePattern();
  void removeLayer();
  void layerPutBackHasItsDepth();
  void removeSourceRemovesItsLayers();
  void unknownIdsReturnNull();
  void clearAll();
  void outputResolutionPresets();
  void groupKeepsItsLayersTogether();
  void moveKeepsGroupsTogether();
  void depthMovesTheLayer();
  void groupStateAddsToItsLayers();
  void arrangesGroupsReadFromFile();
  void placesLayersInAndOutOfGroups();
  void movesGroupWithItsLayers();
  void restoresTheStack();
  void undoesStackChanges();
  void performanceModeKeepsUndoHistory();
  void generalVolumeFollowsAMixingDesk();
  void generalMuteKeepsTheGeneralVolume();
  void generalSoundFadesInsteadOfJumping();
  void blackOutKeepsTheGeneralOpacity();
  void linkedLevelsKeepTheirProportion();
  void namesGroupsAfterTheirLayers();
  void geometryGateByModeLockAndOrigin_data();
  void geometryGateByModeLockAndOrigin();
  void linksDoNotMoveLockedShapes();
  void duplicateKeepsTheBlendMode();
};

#endif /* TEST_MAPPING_MANAGER_H_ */
