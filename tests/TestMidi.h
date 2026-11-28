/*
 * TestMidi.h
 *
 * Unit tests for the MIDI messages (src/core/MidiMessage): how the bytes sent by a device are
 * read, how a message is shown, and the names MapMap gives the ports. No device is needed:
 * the reception itself (src/control/MidiInterface) is tried with a virtual port, where the
 * system has one (macOS, Linux with ALSA).
 *
 * (c) 2026 MapMap contributors
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef TEST_MIDI_H_
#define TEST_MIDI_H_

#include <QtTest/QtTest>

class TestMidi: public QObject
{
  Q_OBJECT

private slots:
  void decodesControlChange();
  void decodesNoteOnAndOff();
  void ignoresOtherMessages();
  void namesNotes();
  void showsMessages();
  void keepsPortNamesStable();
  void tellsIdenticalPortsApart();
  void receivesFromVirtualPort();
};

#endif /* TEST_MIDI_H_ */
