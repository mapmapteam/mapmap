/*
 * TestMidiLinks.h
 *
 * Unit tests for the links of MIDI controls and notes (src/core/Link): their triggers, as
 * shown and as written in project files, and what a message does to each kind of setting; the
 * steps that move a number or a coordinate of a point, and how a point is learned.
 *
 * (c) 2026 Alexandre Quessy
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef TEST_MIDI_LINKS_H_
#define TEST_MIDI_LINKS_H_

#include <QtTest/QtTest>

class TestMidiLinks: public QObject
{
  Q_OBJECT

private slots:
  void triggerOfMessage();
  void showsTriggers();
  void writesAndReadsTriggers();
  void refusesInvalidTriggers();
  void followNeedsControl();
  void controlFollowsOnNumber();
  void controlFollowsOnBooleanFrom64();
  void controlFollowsOnChoice();
  void noteActsWhenPressed();
  void controlActsAsButton();
  void keyAndMidiDriveSameSetting();
  void controlDrivesOneSetting();
  void stepsMoveNumber();
  void stepsMovePointCoordinate();
  void coordinateOnlyMovesBySteps();
  void relativeFollowsTurns();
  void knobKeepsAChoiceNearItsLimits();
  void writesAndReadsCoordinates();
  void namesCoordinates();
  void learnsPointStepByStep();
  void buttonIsPressedOnlyByPress();
};

#endif /* TEST_MIDI_LINKS_H_ */
