/*
 * MidiInterface.cpp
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

#include "MidiInterface.h"

#include <QDebug>

#include "RtMidi.h"

namespace mmp {

namespace {

/// The name of MapMap among the MIDI clients of the system.
const char* const CLIENT_NAME = "MapMap";

/// The name of the ports MapMap opens.
const char* const INPUT_PORT_NAME = "MapMap Input";

/// The number of messages RtMidi keeps when the main thread is late; MapMap reads them by a
/// callback, so this only bounds RtMidi's own queue.
const unsigned int RTMIDI_QUEUE_SIZE = 1024;

/// Writes the warnings and errors of RtMidi to the log, instead of the terminal.
void logRtMidiError(RtMidiError::Type type, const std::string& text, void*)
{
  if (type == RtMidiError::WARNING || type == RtMidiError::DEBUG_WARNING)
    qInfo() << "MIDI:" << QString::fromStdString(text);
  else
    qWarning() << "MIDI:" << QString::fromStdString(text);
}

} // namespace

MidiInterface::MidiInterface(QObject* parent)
  : QObject(parent),
    _givingAsked(false),
    _hasLastMessage(false)
{
  try {
    _probe.reset(new RtMidiIn(RtMidi::UNSPECIFIED, CLIENT_NAME, RTMIDI_QUEUE_SIZE));
    _probe->setErrorCallback(&logRtMidiError);
  } catch (const RtMidiError& error) {
    // No MIDI on this computer: MapMap works as before.
    qInfo() << "MIDI is not available:" << QString::fromStdString(error.getMessage());
    _probe.reset();
    return;
  }

  connect(&_scanTimer, &QTimer::timeout, this, &MidiInterface::scanPorts);
  _scanTimer.start(PORT_SCAN_INTERVAL_MS);
  scanPorts();
}

MidiInterface::~MidiInterface()
{
  _scanTimer.stop();
  // RtMidi stops calling back before its port is destroyed.
  for (std::unique_ptr<Input>& input : _inputs)
    input->midi.reset();
  _inputs.clear();
}

void MidiInterface::setIgnoredPorts(const QStringList& ports)
{
  if (ports == _ignoredPorts)
    return;
  _ignoredPorts = ports;
  _updateInputs();
  emit portsChanged();
}

QStringList MidiInterface::_readPorts(RtMidiIn* midi)
{
  QStringList names;
  if (!midi)
    return names;
  try {
    const unsigned int count = midi->getPortCount();
    for (unsigned int i = 0; i < count; ++i)
      names << stableMidiPortName(QString::fromStdString(midi->getPortName(i)));
  } catch (const RtMidiError& error) {
    qWarning() << "MIDI: cannot list the ports:" << QString::fromStdString(error.getMessage());
  }
  return uniqueMidiPortNames(names);
}

void MidiInterface::scanPorts()
{
  if (!_probe)
    return;
  const QStringList ports = _readPorts(_probe.get());
  if (ports == _ports)
    return;
  _ports = ports;
  _updateInputs();
  emit portsChanged();
}

std::unique_ptr<MidiInterface::Input> MidiInterface::_open(unsigned int index, const QString& name)
{
  std::unique_ptr<Input> input(new Input);
  input->owner = this;
  input->name = name;
  try {
    input->midi.reset(new RtMidiIn(RtMidi::UNSPECIFIED, CLIENT_NAME, RTMIDI_QUEUE_SIZE));
    input->midi->setErrorCallback(&logRtMidiError);
    // The list of a new client is the list of the probe, unless a device came or went since.
    const QStringList ports = _readPorts(input->midi.get());
    if (int(index) >= ports.size() || ports.at(int(index)) != name)
      return nullptr;
    // Clock, active sensing and system exclusive messages are not read.
    input->midi->ignoreTypes(true, true, true);
    input->midi->setCallback(&MidiInterface::_receive, input.get());
    input->midi->openPort(index, INPUT_PORT_NAME);
    if (!input->midi->isPortOpen())
      return nullptr;
  } catch (const RtMidiError& error) {
    qWarning() << "MIDI: cannot open" << name << ":" << QString::fromStdString(error.getMessage());
    return nullptr;
  }
  qInfo() << "MIDI: listening to" << name;
  return input;
}

void MidiInterface::_updateInputs()
{
  // Close the ports gone or ignored.
  for (auto it = _inputs.begin(); it != _inputs.end();) {
    const QString& name = (*it)->name;
    if (_ports.contains(name) && !_ignoredPorts.contains(name)) {
      ++it;
      continue;
    }
    qInfo() << "MIDI: no longer listening to" << name;
    (*it)->midi.reset();
    it = _inputs.erase(it);
  }

  // Open the others. The list of the probe gives each port its index; a name with a copy
  // number is the port at that rank among those of the same name.
  for (int i = 0; i < _ports.size(); ++i) {
    const QString& name = _ports.at(i);
    if (_ignoredPorts.contains(name))
      continue;
    bool opened = false;
    for (const std::unique_ptr<Input>& input : _inputs)
      opened = opened || input->name == name;
    if (opened)
      continue;
    std::unique_ptr<Input> input = _open(unsigned(i), name);
    if (input)
      _inputs.push_back(std::move(input));
  }
}

void MidiInterface::_receive(double, std::vector<unsigned char>* bytes, void* userData)
{
  // On a thread of RtMidi: only the queue is touched.
  const Input* input = static_cast<const Input*>(userData);
  if (!input || !bytes)
    return;
  Received received;
  received.port = input->name;
  received.bytes = QVector<unsigned char>(bytes->begin(), bytes->end());
  MidiInterface* owner = input->owner;
  owner->_queue.push(received);
  // One call is enough for every message that comes before the main thread takes them.
  if (!owner->_givingAsked.exchange(true))
    QMetaObject::invokeMethod(owner, &MidiInterface::_giveReceived, Qt::QueuedConnection);
}

void MidiInterface::_giveReceived()
{
  // Asked again by any message pushed from now on.
  _givingAsked = false;
  Received received;
  while (_queue.try_pop(received)) {
    MidiMessage message;
    if (!decodeMidiMessage(received.bytes, &message))
      continue;
    // A port ignored or closed meanwhile is heard no more.
    if (_ignoredPorts.contains(received.port))
      continue;
    _hasLastMessage = true;
    _lastMessage = message;
    _lastPort = received.port;
    emit messageReceived(received.port, message);
  }
}

} // namespace mmp
