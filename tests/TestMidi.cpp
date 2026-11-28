/*
 * TestMidi.cpp
 *
 * (c) 2026 MapMap contributors
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "TestMidi.h"

#include <QSignalSpy>

#include "MidiInterface.h"
#include "MidiMessage.h"
#include "RtMidi.h"

using namespace mmp;

namespace {

/// Decodes bytes; warns when they cannot be read.
MidiMessage decoded(const QVector<unsigned char>& bytes)
{
  MidiMessage message;
  if (!decodeMidiMessage(bytes, &message))
    qWarning() << "TestMidi: cannot decode" << bytes;
  return message;
}

} // namespace

void TestMidi::decodesControlChange()
{
  // Control 21 at 64, on channel 1, then control 7 at 127 on channel 16.
  MidiMessage message;
  QVERIFY(decodeMidiMessage({ 0xB0, 21, 64 }, &message));
  QCOMPARE(message.kind, MidiMessage::ControlChange);
  QCOMPARE(message.channel, 1);
  QCOMPARE(message.number, 21);
  QCOMPARE(message.value, 64);

  QVERIFY(decodeMidiMessage({ 0xBF, 7, 127 }, &message));
  QCOMPARE(message.channel, 16);
  QCOMPARE(message.number, 7);
  QCOMPARE(message.value, 127);
  QCOMPARE(message.position(), 1.0);
  QCOMPARE(decoded({ 0xB0, 1, 0 }).position(), 0.0);
}

void TestMidi::decodesNoteOnAndOff()
{
  const MidiMessage pressed = decoded({ 0x92, 60, 100 });
  QCOMPARE(pressed.kind, MidiMessage::Note);
  QCOMPARE(pressed.channel, 3);
  QCOMPARE(pressed.number, 60);
  QCOMPARE(pressed.value, 100);
  QVERIFY(pressed.isNoteOn());

  // A note on with no velocity is a release, as is a note off, whatever its velocity.
  QVERIFY(!decoded({ 0x92, 60, 0 }).isNoteOn());
  const MidiMessage released = decoded({ 0x82, 60, 64 });
  QCOMPARE(released.kind, MidiMessage::Note);
  QCOMPARE(released.value, 0);
  QVERIFY(!released.isNoteOn());

  // A control change is never a note on, even at 127.
  QVERIFY(!decoded({ 0xB0, 60, 127 }).isNoteOn());
}

void TestMidi::ignoresOtherMessages()
{
  MidiMessage message;
  message.number = 99;
  // Pitch bend, program change, clock, a system exclusive message.
  QVERIFY(!decodeMidiMessage({ 0xE0, 0, 64 }, &message));
  QVERIFY(!decodeMidiMessage({ 0xC0, 5 }, &message));
  QVERIFY(!decodeMidiMessage({ 0xF8 }, &message));
  QVERIFY(!decodeMidiMessage({ 0xF0, 0x7E, 0x7F, 0xF7 }, &message));
  // Damaged: too short, or a data byte with its highest bit set.
  QVERIFY(!decodeMidiMessage({}, &message));
  QVERIFY(!decodeMidiMessage({ 0xB0, 21 }, &message));
  QVERIFY(!decodeMidiMessage({ 0xB0, 0x95, 64 }, &message));
  QVERIFY(!decodeMidiMessage({ 0x90, 60, 0x80 }, &message));
  // The message is left as it was.
  QCOMPARE(message.number, 99);
}

void TestMidi::namesNotes()
{
  QCOMPARE(midiNoteName(60), QStringLiteral("C4"));
  QCOMPARE(midiNoteName(0), QStringLiteral("C-1"));
  QCOMPARE(midiNoteName(42), QStringLiteral("F#2"));
  QCOMPARE(midiNoteName(127), QStringLiteral("G9"));
  QVERIFY(midiNoteName(128).isEmpty());
  QVERIFY(midiNoteName(-1).isEmpty());
}

void TestMidi::showsMessages()
{
  QCOMPARE(decoded({ 0xB0, 21, 64 }).text(), QStringLiteral("Control 21, channel 1, value 64"));
  QCOMPARE(decoded({ 0x90, 60, 100 }).text(), QStringLiteral("Note C4 (60), channel 1, velocity 100"));
  QCOMPARE(midiSourceText(MidiMessage::ControlChange, 10, 7), QStringLiteral("Control 7, channel 10"));
  QCOMPARE(midiSourceText(MidiMessage::Note, 1, 36), QStringLiteral("Note C2 (36), channel 1"));
}

void TestMidi::keepsPortNamesStable()
{
  // ALSA adds the numbers of its client and port, which change when the device comes back.
  QCOMPARE(stableMidiPortName(QStringLiteral("APC MINI:APC MINI MIDI 1 20:0")),
           QStringLiteral("APC MINI:APC MINI MIDI 1"));
  QCOMPARE(stableMidiPortName(QStringLiteral("APC MINI:APC MINI MIDI 1 24:0")),
           QStringLiteral("APC MINI:APC MINI MIDI 1"));
  // CoreMIDI and Windows give names without numbers: kept as they are, trimmed.
  QCOMPARE(stableMidiPortName(QStringLiteral("nanoKONTROL2 SLIDER/KNOB ")),
           QStringLiteral("nanoKONTROL2 SLIDER/KNOB"));
  QCOMPARE(stableMidiPortName(QStringLiteral("Launchpad 2")), QStringLiteral("Launchpad 2"));
}

void TestMidi::tellsIdenticalPortsApart()
{
  const QStringList names = { QStringLiteral("APC mini"), QStringLiteral("Keys"),
                              QStringLiteral("APC mini"), QStringLiteral("APC mini") };
  const QStringList expected = { QStringLiteral("APC mini"), QStringLiteral("Keys"),
                                 QStringLiteral("APC mini (2)"), QStringLiteral("APC mini (3)") };
  QCOMPARE(uniqueMidiPortNames(names), expected);
  QVERIFY(uniqueMidiPortNames({}).isEmpty());
}

void TestMidi::receivesFromVirtualPort()
{
  // A virtual port, as a device would be, seen by the interface when it looks at the ports.
  const QString portName = QStringLiteral("MapMap Test Device");
  // Some systems (Windows) cannot make a virtual port: RtMidi says so by an error, or only by
  // a warning, given to this callback.
  QString problem;
  auto noteProblem = [](RtMidiError::Type, const std::string& text, void* userData) {
    *static_cast<QString*>(userData) = QString::fromStdString(text);
  };
  std::unique_ptr<RtMidiOut> device;
  try {
    device.reset(new RtMidiOut(RtMidi::UNSPECIFIED, "MapMap Test"));
    device->setErrorCallback(noteProblem, &problem);
    device->openVirtualPort(portName.toStdString());
  } catch (const RtMidiError& error) {
    problem = QString::fromStdString(error.getMessage());
  }
  if (!problem.isEmpty())
    QSKIP(qPrintable(QStringLiteral("No virtual MIDI port here: %1").arg(problem)));

  MidiInterface midi;
  if (!midi.isAvailable())
    QSKIP("No MIDI on this computer");
  QSignalSpy received(&midi, &MidiInterface::messageReceived);
  midi.scanPorts();
  QString port;
  for (const QString& candidate : midi.ports()) {
    if (candidate.contains(portName))
      port = candidate;
  }
  QVERIFY2(!port.isEmpty(), qPrintable(midi.ports().join(QStringLiteral(", "))));

  // Control 21 at 64, then a note, then a pitch bend, which is not read.
  std::vector<unsigned char> control = { 0xB0, 21, 64 };
  std::vector<unsigned char> note = { 0x90, 60, 100 };
  std::vector<unsigned char> bend = { 0xE0, 0, 64 };
  device->sendMessage(&control);
  device->sendMessage(&bend);
  device->sendMessage(&note);
  QTRY_COMPARE(received.count(), 2);
  QCOMPARE(received.at(0).at(0).toString(), port);
  QCOMPARE(received.at(0).at(1).value<MidiMessage>().number, 21);
  QCOMPARE(received.at(1).at(1).value<MidiMessage>().kind, MidiMessage::Note);
  QVERIFY(midi.hasLastMessage());
  QCOMPARE(midi.lastPort(), port);
  QCOMPARE(midi.lastMessage().number, 60);

  // An ignored port is heard no more.
  QSignalSpy portsChanged(&midi, &MidiInterface::portsChanged);
  midi.setIgnoredPorts({ port });
  QCOMPARE(portsChanged.count(), 1);
  device->sendMessage(&control);
  QTest::qWait(200);
  QCOMPARE(received.count(), 2);

  // Listened to again.
  midi.setIgnoredPorts({});
  device->sendMessage(&control);
  QTRY_COMPARE(received.count(), 3);

  // The device gone, its port leaves the list when the interface looks at the ports again.
  device.reset();
  QTRY_VERIFY_WITH_TIMEOUT(!midi.ports().contains(port), 3 * MidiInterface::PORT_SCAN_INTERVAL_MS);
}
