/*
 * TestIsfShader.h
 *
 * Unit tests for the reader of ISF shaders (src/core/IsfShader).
 *
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef TEST_ISF_SHADER_H_
#define TEST_ISF_SHADER_H_

#include <QtTest/QtTest>

class TestIsfShader : public QObject
{
  Q_OBJECT

private slots:
  void readsInputsAsSettings();
  void readsMapMapKeys();
  void readsGroupsFromLabels();
  void readsFoldedGroups();
  void namesOptionsAfterTheirLabels();
  void readsGenerators();
  void refusesIncompleteHeaders_data();
  void refusesIncompleteHeaders();
  void refusesWhatItDoesNotRead_data();
  void refusesWhatItDoesNotRead();
  void readsPasses();
  void readsPersistentBuffersOfVersion1();
  void warnsAboutWhatPassesIgnore();
  void readsTheSimulationKey();
  void computesSizes_data();
  void computesSizes();
  void refusesUnreadableSizes_data();
  void refusesUnreadableSizes();
  void warnsAboutUnknownKeys();
  void namesGeneratorsAfterTheirFiles();
  void knowsWhenTheImageChangesWithTime();
  void hashesTheWholeText();
  void shippedTextsCanBeTranslated();
  void readsEffects();
  void readsCategories();
  void refusesWhatEffectsDoNotRead_data();
  void refusesWhatEffectsDoNotRead();
  void notesTheReadingOfTheScreenPosition();
  void knowsWhenAnEffectReadsOnlyItsPixel_data();
  void knowsWhenAnEffectReadsOnlyItsPixel();
  void shippedColorEffectsReadOnlyTheirPixel();
  void readsWhatAnEffectReads_data();
  void readsWhatAnEffectReads();
  void readsTheShapeOfTheImage();
  void ignoresUnknownImageKeys();
  void readsActiveConditions();
  void readsActiveConditionsOfGroups();
  void ignoresFaultyActiveConditions_data();
  void ignoresFaultyActiveConditions();
  void readsPresets();
  void ignoresFaultyPresets_data();
  void ignoresFaultyPresets();
};

#endif /* TEST_ISF_SHADER_H_ */
