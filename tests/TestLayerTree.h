/*
 * TestLayerTree.h
 *
 * Unit tests for src/gui/LayerTreeModel and the list of sources, which are trees.
 *
 * (c) 2026 Alexandre Quessy
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef TEST_LAYER_TREE_H_
#define TEST_LAYER_TREE_H_

#include <QtTest/QtTest>

class TestLayerTree: public QObject
{
  Q_OBJECT

private slots:
  void rowsFollowStackOrder();
  void layerSwitchRolesAreIndependent();
  void dragChangesOrder();
  void dropOnLayerMovesToItsRow();
  void childRowIsUnderItsLayer();
  void childRowFollowsMovedLayer();
  void removingLayerRemovesChildren();
  void childRowsSurviveReset();
  void layerIdOfChildIsItsLayer();
  void childRowsAreNotEditable();
  void delegateIgnoresButtonsOnChildRows();
  void childSwitchIsInTheEyeColumn();
  void togglingChildSwitchEmitsWithoutChangingTheRow();
  void delegateClicksOnChildButtons();
  void sameChildRowsAreUpdatedInPlace();
  void sourceItemsRefuseDropsOnThem();
  void effectItemKeepsItsIds();
  void sourceDelegateClicksOnEffectButtons();
  void groupHoldsItsLayers();
  void foldedGroupCountsItsLayers();
  void groupRowSwitches();
  void effectRowUnderLayerOfGroup();
  void groupEffectRowsComeBeforeItsLayers();
  void removingLayerOfGroupKeepsTheGroup();
  void dragCountsTheLayersOfGroups();
  void dragMovesGroups();
  void copyDropAsksForCopies();
  void copyDropRefusesGroups();
  void effectRowDragsItsEffect();
  void effectDropGoesToALayer();
  void effectDropGoesToAGroup();
  void sourceListTakesDraggedEffects();
  void damagedEffectDragIsRefused();
  void delegateClicksOnGroupButtons();
  void delegateClicksOnGroupEffectButtons();
  void effectRowsAreLowerThanLayerRows();
  void longEffectNamesUseTheRoomOfTheBlendList();
  void layerOfGroupWithEffectsIsNotMarked();
  void effectIconShowsUnderALayerOnly();
  void soloOfLayerTurnsOffAtFirstClick();
  void layerRowShowsItsBlendMode();
  void blendMenuListsTheModes();
  void blendListPreviewsEachMode();
};

#endif /* TEST_LAYER_TREE_H_ */
