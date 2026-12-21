/*
 * TestGenerators.h
 *
 * Unit tests for the generators (src/core/Generator, Generators), the intermediate
 * image they draw into (src/core/IntermediateImage) and the frame counter.
 *
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef TEST_GENERATORS_H_
#define TEST_GENERATORS_H_

#include <QtTest/QtTest>

class TestGenerators: public QObject
{
  Q_OBJECT

private slots:
  void initTestCase();
  void generatorsDeclareTheirSettings();
  void reactionDiffusionDeclaresItsSettings();
  void reactionDiffusionStaysAlive_data();
  void reactionDiffusionStaysAlive();
  void reactionDiffusionLivesThroughAChangeOfPattern_data();
  void reactionDiffusionLivesThroughAChangeOfPattern();
  void reactionDiffusionResetsItselfWhenEmpty();
  void reactionDiffusionKeepsMovingWithDriftAndFlow();
  void reactionDiffusionAnswersItsButtons();
  void reactionDiffusionDropsCoverTheirDensity();
  void reactionDiffusionDropsKeepTheirSizeInCells();
  void reactionDiffusionLivesOnOtherGrids_data();
  void reactionDiffusionLivesOnOtherGrids();
  void reactionDiffusionGrowsFromAddedDrops_data();
  void reactionDiffusionGrowsFromAddedDrops();
  void reactionDiffusionMidpointMovesTheEdge();
  void reactionDiffusionShowsLargeCellsSmoothly();
  void colorWheelFoldsItsSeldomChangedGroups();
  void frameCounterGrows();
  void sizeStaysWithinBounds();
  void rectangularImageFollowsItsLink();
  void resolutionPresets();
  void widthOfEarlierProjectsIsTheResolution();
  void sizeChangeIsSignalled();
  void colorFillsTheImage();
  void checkerStartsWithFrontColorAtTopLeft();
  void checkerStretchesItsSquaresOnARectangle();
  void gridLinesArePixelExact();
  void stillGeneratorDrawsOnlyWhenChanged();
  void animatedGeneratorDrawsOncePerFrameAcrossContexts();
  void colorWheelTurnsWithTime();
  void colorWheelSpeedChangesDoNotJump();
  void colorWheelRingsFlow();
  void colorWheelFlowKeepsItsSpeed();
  void colorWheelGeometryPresets();
  void isfPresetsSetAndFollowTheirInputs();
  void colorWheelReadsFormerGeometry();
  void colorWheelPalettes();
  void colorWheelPaletteColors_data();
  void colorWheelPaletteColors();
  void colorWheelPaletteClosesTheCircle();
  void colorWheelSavesItsPalette();
  void colorWheelGeometries();
  void colorWheelColors();
  void intermediateImageGivesBackTheFramebuffer();
  void intermediateImagesTakeTurns();
  void floatImagesAreTriedOnce();
  void drawingIsTimedWhenEnabled();
  void isfGeneratorDeclaresItsInputs();
  void isfGeneratorDrawsItsInputs();
  void passesDrawInOrder();
  void aPassReadsAnEmptyImageForTheOneItDraws();
  void keptImagesGrowFromFrameToFrame();
  void lastPassIntoAKeptImageIsShown();
  void passImagesFollowTheirWrap();
  void testShadersAreRead();
  void simulationClockKeepsItsPace();
  void simulationClockDropsWhatItCannotCatchUp();
  void simulationsHaveSpeedResetAndStep();
  void simulationsAdvanceByGenerations();
  void wavesSpreadFromTheDrop();
  void excitableMediumStaysInItsStates();
  void simulationsSaveTheirSpeedOnly();
  void simulationsSleepWhenHidden();
  void isfGeneratorMakesItsIcon();
  void simulationIconWaitsForTheSimulation();
  void isfGeneratorSavesItsSettings();
  void isfTimeBaseDoesNotJumpWhenSpeedChanges();
  void isfAnimatorTurnsWithoutJumps();
  void shaderLibraryRefusesOnlyTheBadFiles();
  void shippedCheckerAndGridDrawAsBefore();
  void patternsDeclareDescribedSettings();
  void patternsGreyWhatTheyDoNotUse();
  void patternsMoveByDefault();
  void gradientDrawsItsShapes();
  void gradientBlendsTwoOrThreeColors();
  void gradientSoftnessGivesPlainBands();
  void gradientMakesStripes();
  void gradientSpeedChangesDoNotJump();
  void gradientOffsetMovesItByHand();
  void paletteContrastSpreadsItsLightness();
  void continuousPalettesAlwaysBlend();
  void midpointEndsGiveOneColor();
  void paletteComputesItsColors();
  void paletteAdjustsSaturationAndBrightness();
  void paletteIsTheSameInEveryShader();
  void noiseIsTheSameAtTheSameMoment();
  void patternsBlendThroughTheHues();
};

#endif /* TEST_GENERATORS_H_ */
