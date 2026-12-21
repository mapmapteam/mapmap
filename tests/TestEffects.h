/*
 * TestEffects.h
 *
 * Unit tests for the effects put on sources and layers (src/core/Effect, EffectTypes,
 * EffectRenderer, and their use by Element, Texture and ShapeRenderer).
 *
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef TEST_EFFECTS_H_
#define TEST_EFFECTS_H_

#include <QtTest/QtTest>

class TestEffects : public QObject
{
  Q_OBJECT

private slots:
  void initTestCase();

  // The model.
  void effectDeclaresItsInputs();
  void effectIdsAreUnique();
  void effectFoldsTheGroupsOfItsFile();
  void cloneHasNewIdAndSameSettings();
  void shaderLibraryRegistersEffects();
  void shippedEffectsAreDescribed_data();
  void shippedEffectsAreDescribed();
  void invertGreysItsChannelsWhenKeepingColors();
  void effectsAreSortedByFamily();
  void pendingEffectWritesBackWhatItRead();
  void effectSettingsHaveTheirPath();
  void mixDosesEveryEffect();
  void mixIsAReservedName();
  void takeAndInsertKeepTheId();
  void moveKeepsTheIdSettingsAndLinks();
  void newEffectGoesAfterTheSelectedOne();
  void effectMovedToAnotherElementKeepsItsLinks();
  void copiedEffectsArePastedWithNewIds();
  void everyEnabledEffectActsInOrder();
  void cloneOfLayerCopiesItsEffect();
  void effectLinksAreTakenWithTheirEffect();

  // The project file.
  void elementWithoutEffectWritesNoEffects();
  void effectsAreWrittenAndReadBack();
  void damagedEffectsAreSkipped_data();
  void damagedEffectsAreSkipped();

  // The drawing.
  void fragmentShaderRenamesTheMainOfTheEffect();
  void layerPartIsTheBoundsOfTheInputShape();
  void layerEffectPositionCoversThePart();
  void layerEffectFollowsThePerspective();
  void layerEffectReadsTransparentBeyondItsPart();
  void layerEffectsReadTransparentBeyondThePartAtEveryRank();
  void effectReadsBeyondItsEdgesAsItsWrapSays();
  void everyWrapBuilds();
  void layerEffectReadsTheSourceAroundItsPart();
  void layerEffectsReadTheSourceAroundThePartAtEveryRank();
  void othersLeaveTheSourceAroundThePartAsItIs();
  void extentChangesNothingOnASource();
  void layerEffectAlphaThenOpacity();
  void layerEffectThenBlendMode();
  void layerEffectMixesWithTheImage();
  void mixLeavesNoDarkFringe();
  void layerEffectWithScreenPositionIsLeftOut();
  void brokenLayerEffectIsLeftOut();
  void sourceEffectIsDrawnOncePerFrame();
  void sourceEffectOffShowsTheSource();
  void sourceEffectAtNoMixIsNotDrawn();
  void sourceEffectsApplyInOrder();
  void sourceEffectsKeepTheImageUpright();
  void sourceEffectOffInTheStackDrawsNoPass();
  void sourceStackDoesNotGrowItsMemory();
  void colorAdjustmentSetsLevelsAndChannels();
  void shippedEffectsAtNoMixShowTheImage_data();
  void shippedEffectsAtNoMixShowTheImage();
  void invertInvertsTheColors();
  void colorWithEffectIsReadAtItsNearestPixel();
  void colorizeMixesTwoColors();
  void thresholdSplitsTheImage();
  void posterizeMakesBands();
  void lumaKeyMakesTheDarkTransparent();
  void kaleidoscopeRepeatsASlice();
  void mirrorKeepsOneHalf();
  void seamlessReadLeavesNoSeam();
  void transformMovesScalesAndTiles();
  void pixelateMakesBlocks();
  void rgbShiftMovesTheChannels();
  void edgesDrawTheOutlines();
  void layerEffectsApplyInOrder();
  void groupTakesOnlyColorEffects_data();
  void groupTakesOnlyColorEffects();
  void groupEffectsApplyAfterThoseOfTheLayer();
  void groupWithoutEffectsDrawsNoImage();
  void layerImageFollowsTheEffectsOfItsGroup();
  void layersOfAGroupShareItsActiveEffects();
  void linksFollowTheEffectsOfGroups();
  void layerEffectImageIsDrawnOncePerFrame();
  void layerEffectImageHasTheSizeOfItsPart();
  void layerEffectsKeepThePerspective();
  void layerEffectsThenOpacityThenBlendMode();
  void sourceAndLayerEffectsCompose();
};

#endif /* TEST_EFFECTS_H_ */
