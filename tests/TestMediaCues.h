/*
 * TestMediaCues.h
 *
 * (c) 2026 MapMap contributors
 *
 * Unit tests for the cues of video files: the set of a project, and the settings of a video.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef TEST_MEDIA_CUES_H_
#define TEST_MEDIA_CUES_H_

#include <QTemporaryDir>
#include <QtTest/QtTest>

class TestMediaCues: public QObject
{
  Q_OBJECT

private slots:
  void initTestCase();

  void placesRenamesColoursAndClears();
  void refusesInvalidCues();
  void namesAndColoursByNumber();
  void readsAndWritesProjectEntries();
  void videoHasEightCues();
  void cueIsNamedWithItsNumberInLinks();
  void emptyCueOfUnloadedVideoIsNotPlaced();
  void sourcesOfOneFileShareItsCues();
  void goJumpsAndPlays();
  void anotherFileHasItsOwnCues();
  void barShowsCuesOfVideosOnly();
  void cuesAreNotInTheInspector();
  void panelShowsTheCuesOfTheVideoChosen();
  void reachedCueIsTheLatestBeforeThePosition();
  void padJumpsAndMarksTheCueReached();
  void padMenuPlacesAndClears();
  void narrowPanelKeepsNumberAndName();
  void narrowPanelFitsWithWideStyle();
  void listOrGridStaysShown();
  void panelsShownHaveNames();
  void oscPlacesJumpsToAndClearsCues();

private:
  /// Makes a clip of a solid colour with ffmpeg; returns an empty path when it cannot.
  QString _makeClip(const QString& color, int seconds);

  QTemporaryDir _tmpDir;
  QString _ffmpeg;
  QString _clip;
  QString _otherClip;
};

#endif /* TEST_MEDIA_CUES_H_ */
