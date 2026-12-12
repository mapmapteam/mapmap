/*
 * MidiInterface.h
 *
 * (c) 2026 Alexandre Quessy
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

#ifndef MIDI_INTERFACE_H_
#define MIDI_INTERFACE_H_

#include <atomic>
#include <memory>
#include <vector>

#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVector>

#include "ConcurrentQueue.h"
#include "MidiMessage.h"

// RtMidi 6.1 declares its classes in rt::midi.
namespace rt { namespace midi { class RtMidiIn; } }

namespace mmp {

/**
 * Receives the MIDI messages of every input port of the computer, through RtMidi.
 *
 * MapMap listens to every port, except those the user chose to ignore: one plugs a device and
 * it works. The list of ports is looked at again every two seconds, so that a device plugged
 * in or turned on after MapMap starts is heard. A port is known by its name, which stays the
 * same when the device is plugged in again.
 *
 * RtMidi gives the messages on threads of its own. They wait in a queue and are given, in the
 * order they came, by messageReceived() on the thread of this object, the main thread: the
 * settings of the project are only written from there.
 *
 * On a computer without MIDI (no ALSA sequencer, for instance), the interface is not available
 * and does nothing, without a warning.
 */
class MidiInterface : public QObject
{
  Q_OBJECT

public:
  /// How often the list of ports is looked at again, in milliseconds.
  static const int PORT_SCAN_INTERVAL_MS = 2000;

  /// Creates the interface, and opens the ports at once.
  explicit MidiInterface(QObject* parent = nullptr);

  /// Closes the ports.
  ~MidiInterface() override;

  /// Returns true when the system gives MIDI.
  bool isAvailable() const { return _probe != nullptr; }

  /// Returns the names of the input ports connected now, in the order of the system.
  QStringList ports() const { return _ports; }

  /// Returns the names of the ports ignored, connected or not.
  QStringList ignoredPorts() const { return _ignoredPorts; }

  /// Sets the ports ignored, by name; they are closed, and the others opened.
  void setIgnoredPorts(const QStringList& ports);

  /// Returns true when a message was received since MapMap started.
  bool hasLastMessage() const { return _hasLastMessage; }

  /// Returns the last message received.
  MidiMessage lastMessage() const { return _lastMessage; }

  /// Returns the name of the port of the last message received.
  QString lastPort() const { return _lastPort; }

public slots:
  /// Looks at the list of ports again: opens the new ones, closes those gone.
  void scanPorts();

signals:
  /// A control change or a note was received from a port listened to.
  void messageReceived(const QString& port, const mmp::MidiMessage& message);

  /// The list of ports connected changed, or the ports ignored.
  void portsChanged();

private:
  /// A port opened.
  struct Input {
    /// The interface, which receives the messages.
    MidiInterface* owner = nullptr;
    /// The name of the port, as MapMap knows it.
    QString name;
    /// The port, opened by RtMidi.
    std::unique_ptr<rt::midi::RtMidiIn> midi;
  };

  /// A message waiting for the main thread, with its port.
  struct Received {
    QString port;
    QVector<unsigned char> bytes;
  };

  /// Called by RtMidi, on a thread of its own, for each message.
  static void _receive(double deltaTime, std::vector<unsigned char>* bytes, void* userData);

  /// Gives the messages waiting, on the main thread.
  void _giveReceived();

  /// Opens a port, by its index in the list of the system; returns nullptr when it cannot.
  std::unique_ptr<Input> _open(unsigned int index, const QString& name);

  /// Closes the ports ignored or gone, and opens those connected and not ignored.
  void _updateInputs();

  /// Reads the names of the ports connected, as MapMap knows them, from a client of RtMidi.
  static QStringList _readPorts(rt::midi::RtMidiIn* midi);

  /// Lists the ports; nullptr when the system gives no MIDI.
  std::unique_ptr<rt::midi::RtMidiIn> _probe;

  /// The ports opened.
  std::vector<std::unique_ptr<Input>> _inputs;

  /// The names of the ports connected.
  QStringList _ports;

  /// The names of the ports ignored.
  QStringList _ignoredPorts;

  /// The messages waiting for the main thread.
  ConcurrentQueue<Received> _queue;

  /// True when the main thread was already asked to give the messages waiting.
  std::atomic<bool> _givingAsked;

  /// Looks at the ports again from time to time.
  QTimer _scanTimer;

  bool _hasLastMessage;
  MidiMessage _lastMessage;
  QString _lastPort;
};

} // namespace mmp

#endif /* MIDI_INTERFACE_H_ */
