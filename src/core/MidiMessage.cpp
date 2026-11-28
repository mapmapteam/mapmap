/*
 * MidiMessage.cpp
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

#include "MidiMessage.h"

#include <QObject>
#include <QRegularExpression>

namespace mmp {

namespace {

/// The bits of the status byte that give the kind of message.
const unsigned char STATUS_KIND_MASK = 0xF0;

/// The bits of the status byte that give the channel, from 0.
const unsigned char STATUS_CHANNEL_MASK = 0x0F;

/// The kinds of messages, in the status byte.
const unsigned char NOTE_OFF_STATUS = 0x80;
const unsigned char NOTE_ON_STATUS = 0x90;
const unsigned char CONTROL_CHANGE_STATUS = 0xB0;

/// The bits of a data byte; the highest bit is only set in a status byte.
const unsigned char DATA_MASK = 0x7F;

/// The number of bytes of a note or a control change: the status and two data bytes.
const int CHANNEL_MESSAGE_SIZE = 3;

/// The number of notes in an octave.
const int NOTES_PER_OCTAVE = 12;

/// The octave of note 0: note 60, middle C, is C4.
const int FIRST_OCTAVE = -1;

/// The names of the notes of an octave, from C.
const char* const NOTE_NAMES[NOTES_PER_OCTAVE] = {
  "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
};

/// The numbers of client and port that ALSA adds at the end of the name of a port.
const QRegularExpression ALSA_PORT_NUMBERS(QStringLiteral("\\s+\\d+:\\d+$"));

/// The first copy number given to a port whose name is already in the list.
const int FIRST_COPY_NUMBER = 2;

} // namespace

QString stableMidiPortName(const QString& systemName)
{
  QString name = systemName.trimmed();
  name.remove(ALSA_PORT_NUMBERS);
  return name;
}

QStringList uniqueMidiPortNames(const QStringList& names)
{
  QStringList unique;
  for (const QString& name : names) {
    QString candidate = name;
    for (int copy = FIRST_COPY_NUMBER; unique.contains(candidate); ++copy)
      candidate = QStringLiteral("%1 (%2)").arg(name).arg(copy);
    unique << candidate;
  }
  return unique;
}

QString midiNoteName(int number)
{
  if (number < 0 || number > MidiMessage::MAXIMUM_DATA)
    return QString();
  return QStringLiteral("%1%2").arg(QLatin1String(NOTE_NAMES[number % NOTES_PER_OCTAVE]))
      .arg(number / NOTES_PER_OCTAVE + FIRST_OCTAVE);
}

QString midiSourceText(MidiMessage::Kind kind, int channel, int number)
{
  if (kind == MidiMessage::Note)
    return QObject::tr("Note %1 (%2), channel %3").arg(midiNoteName(number)).arg(number).arg(channel);
  return QObject::tr("Control %1, channel %2").arg(number).arg(channel);
}

QString MidiMessage::text() const
{
  if (kind == Note)
    return QObject::tr("%1, velocity %2").arg(midiSourceText(kind, channel, number)).arg(value);
  return QObject::tr("%1, value %2").arg(midiSourceText(kind, channel, number)).arg(value);
}

bool MidiMessage::operator==(const MidiMessage& other) const
{
  return kind == other.kind && channel == other.channel && number == other.number
      && value == other.value;
}

bool decodeMidiMessage(const QVector<unsigned char>& bytes, MidiMessage* message)
{
  if (bytes.size() != CHANNEL_MESSAGE_SIZE)
    return false;
  // A data byte never has its highest bit set: such a message is damaged.
  if ((bytes.at(1) & ~DATA_MASK) || (bytes.at(2) & ~DATA_MASK))
    return false;

  MidiMessage read;
  const unsigned char status = bytes.at(0);
  read.channel = (status & STATUS_CHANNEL_MASK) + MidiMessage::FIRST_CHANNEL;
  read.number = bytes.at(1);
  read.value = bytes.at(2);
  switch (status & STATUS_KIND_MASK) {
  case CONTROL_CHANGE_STATUS:
    read.kind = MidiMessage::ControlChange;
    break;
  case NOTE_ON_STATUS:
    read.kind = MidiMessage::Note;
    break;
  case NOTE_OFF_STATUS:
    // Released, whatever the velocity of the release.
    read.kind = MidiMessage::Note;
    read.value = 0;
    break;
  default:
    return false;
  }
  *message = read;
  return true;
}

} // namespace mmp
