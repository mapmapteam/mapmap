/*
 * TestOsc.h
 *
 * Unit tests for src/control/OscAction (the pure OSC command parser).
 *
 * (c) 2026 Alexandre Quessy
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef TEST_OSC_H_
#define TEST_OSC_H_

#include <QtTest/QtTest>

class TestOsc: public QObject
{
  Q_OBJECT

private slots:
  void rejectsNonMapMapAddress();
  void parsesGlobalTransport();
  void parsesQuitWithoutSaving();
  void parsesSourceTransport();
  void parsesSourceProperty();
  void parsesSourceByNamePattern();
  void parsesSourceSeekAndSkip();
  void rejectsMalformedSeekAndSkip();
  void parsesLayerProperty();
  void acceptsMappingAlias();
  void parsesLayerMoveAndTranslate();
  void parsesLayerVertex();
  void rejectsMissingTarget();
  void rejectsMissingValue();
  void rejectsMalformedVertex();
  void ignoresLeadingAndDoubleSlashes();
  void parsesLayerFlip();
  void parsesLayerRotate();
  void rejectsMalformedFlipAndRotate();
  void parsesLayerSettingPath();
  void parsesNestedSettingPath();
  void parsesSourceSettingPath();
  void rejectsSettingPathWithoutValue();
  void legacyPropertyFormStillParses();
  void unchangedVideoFileIsAccepted();
  void pressesTheButtonsOfASimulation();
  void writesEffectSetting();
  void writesEffectSettingOfGroup();
  void parsesOutputMode();
  void parsesViewPanels();
  void parsesOutputScreen();
  void parsesOutputWindow();
  void rejectsMalformedOutput();
  void parsesGroupCommands();
  void writesGroupOfLayer();
  void writesProjectSetting();
  void writesGeneralVolumeAndMute();
  void writesGeneralOpacityBlackOutAndLink();
  void writesBlendModeOfLayer();
};

#endif /* TEST_OSC_H_ */
