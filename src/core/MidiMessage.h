/*
 * MidiMessage.h
 *
 * (c) 2026 MapMap contributors
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

/**
 * The MIDI messages MapMap understands, and how they are read from the bytes a device sends.
 *
 * MapMap reads two kinds of messages: a control change, sent by a knob, a fader or some
 * buttons, and a note, sent by a key of a piano keyboard or a pad. Every other message
 * (pitch bend, program change, clock, system exclusive) is ignored. Decoding needs no device,
 * so that it can be tested.
 */

#ifndef MIDI_MESSAGE_H_
#define MIDI_MESSAGE_H_

#include <QMetaType>
#include <QString>
#include <QStringList>
#include <QVector>

namespace mmp {

/// A control change or a note received from a MIDI device.
struct MidiMessage {
  /// The kinds of messages MapMap reads.
  enum Kind {
    /// A knob, a fader or a button: a control number and its value.
    ControlChange,
    /// A key or a pad: a note number and its velocity, 0 when it is released.
    Note
  };

  /// The lowest channel, as shown to the user.
  static const int FIRST_CHANNEL = 1;

  /// The highest channel, as shown to the user.
  static const int LAST_CHANNEL = 16;

  /// The highest control number, note number or value.
  static const int MAXIMUM_DATA = 127;

  /// The value from which a control change counts as on, and a note as pressed.
  static const int ON_THRESHOLD = 64;

  /// The kind of message.
  Kind kind = ControlChange;

  /// The channel, from 1 to 16.
  int channel = FIRST_CHANNEL;

  /// The control or note number, from 0 to 127.
  int number = 0;

  /// The value of a control, or the velocity of a note (0 when released), from 0 to 127.
  int value = 0;

  /// Returns true for a note pressed: a note with a velocity above 0.
  bool isNoteOn() const { return kind == Note && value > 0; }

  /// Returns the value as a position between 0 and 1.
  double position() const { return double(value) / MAXIMUM_DATA; }

  /// Returns the message as shown to the user, such as "Control 21, channel 1, value 64" or
  /// "Note C4 (60), channel 1, velocity 100".
  QString text() const;

  bool operator==(const MidiMessage& other) const;
  bool operator!=(const MidiMessage& other) const { return !(*this == other); }
};

/// Returns the name of a note number, such as "C4" for 60 (middle C) or "F#2" for 42.
QString midiNoteName(int number);

/// Returns the translated name of a control or a note, without its value, such as
/// "Control 21, channel 1" or "Note C4 (60), channel 1".
QString midiSourceText(MidiMessage::Kind kind, int channel, int number);

/**
 * Returns the name by which MapMap knows a MIDI port, given the name the system gives: ALSA
 * ends it with the numbers of its client and port, such as "APC MINI:APC MINI MIDI 1 20:0",
 * which change from one connection to the next; they are dropped. The text is trimmed.
 */
QString stableMidiPortName(const QString& systemName);

/// Returns names for a list of ports, adding " (2)", " (3)"... to a name already in the
/// list, so that two identical devices are told apart.
QStringList uniqueMidiPortNames(const QStringList& names);

/**
 * Reads the bytes of one MIDI message, as a device sends them. Returns false, leaving message
 * as it was, for anything but a control change, a note on or a note off. A note off, or a note
 * on with a velocity of 0, gives a note with a value of 0.
 */
bool decodeMidiMessage(const QVector<unsigned char>& bytes, MidiMessage* message);

} // namespace mmp

Q_DECLARE_METATYPE(mmp::MidiMessage)

#endif /* MIDI_MESSAGE_H_ */
