/*
 * TestTextGenerator.h
 *
 * Unit tests for the Text generator (src/core/TextGenerator).
 *
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef TEST_TEXT_GENERATOR_H_
#define TEST_TEXT_GENERATOR_H_

#include <QtTest/QtTest>

class TestTextGenerator : public QObject
{
  Q_OBJECT

private slots:
  void declaresItsSettings();
  void isOfferedAmongTheGenerators();
  void shipsItsFonts();
  void savesItsSettings();
  void missingFontIsDrawnWithTheDefaultOne();
  void wrapsAsItsSettingSays();
  void fitMakesTheLettersAsLargeAsTheImage();
  void sizeIsCountedInPixelsOfTheImage();
  void drawsOnATransparentBackground();
  void outlineGoesAroundTheLetters();
  void widerOutlineNeverUncoversTheLetters();
  void sharpEdgesWithoutSmoothing();
  void graphicsCardShowsTheSameImage();
  void stillTextDrawsOnlyWhenChanged();

  void cutsTheTextIntoLettersWordsAndLines();
  void cellsHoldEachUnitOnce();
  void cellsTooLargeAreCutOrMadeSmaller();
  void movingTextAtRestShowsTheSameImage();
  void movingTextAtRestShowsTheSameImage_data();
  void scrollingMovesTheWholeText();
  void scrollingAdvancesWithTime();
  void animationBringsTheTextThenRests();
  void changingTheTextPlaysTheAnimationAgain();
  void restartTakesTheMovementBackToItsStart();
  void presetsSetTheAnimationAndFollowIt();
  void savesItsMovement();
};

#endif /* TEST_TEXT_GENERATOR_H_ */
