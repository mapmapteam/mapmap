/*
 * GamepadInterface.h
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

#ifndef GAMEPAD_INTERFACE_H_
#define GAMEPAD_INTERFACE_H_

#include <map>

#include <QHash>
#include <QObject>
#include <QSet>
#include <QStringList>
#include <QTimer>

#include "GamepadEvent.h"

struct _SDL_GameController;

namespace mmp {

/**
 * Receives the game controllers connected to the computer, through SDL 2.
 *
 * MapMap opens every game controller SDL recognizes, plugged in before or after it starts, by
 * cable or wireless: one turns a controller on and it works. Its buttons and axes are known by
 * their standard names ("a", "dpright", "leftx"), whatever its make.
 *
 * SDL is asked for what happened every few milliseconds, on the main thread, where the
 * settings of the project are written. On macOS, SDL only sees a controller while the event
 * loop of the system runs, which Qt does.
 *
 * A controller unplugged or turned off while a button is held or a stick pushed never sends
 * that it was released: everything it held is released when it goes, with the signals, so that
 * nothing keeps moving.
 *
 * The user can describe a controller SDL does not know in the file mappingsFilePath(), in the
 * format of SDL, one line per controller. The file is for the computer, not for a project.
 *
 * Only one interface may exist at a time: SDL is started and stopped with it. On a computer
 * where SDL cannot start, the interface is not available and does nothing, without a warning.
 */
class GamepadInterface : public QObject
{
  Q_OBJECT

public:
  /// How often SDL is asked for what happened, in milliseconds.
  static const int POLLING_INTERVAL_MS = 5;

  /// Starts SDL and reads the mappings of the user; the controllers come at the next polls.
  explicit GamepadInterface(QObject* parent = nullptr);

  /// Closes the controllers and stops SDL, without a signal.
  ~GamepadInterface() override;

  /// Returns true when SDL started.
  bool isAvailable() const { return _available; }

  /// Returns the names of the controllers connected, in the order they came. Two controllers
  /// of the same name are told apart by " (2)", " (3)"...
  QStringList controllers() const;

  /// Returns true when an event was received since MapMap started.
  bool hasLastEvent() const { return _hasLastEvent; }

  /// Returns the last event received.
  GamepadEvent lastEvent() const { return _lastEvent; }

  /// Returns the name of the controller of the last event received.
  QString lastController() const { return _lastController; }

  /// Returns the position of an axis, from -1 to 1, before any dead zone: of the controller
  /// that pushes it furthest, 0 when none does.
  double axisPosition(const QString& element) const;

  /// Returns the path of the file of mappings of the user: gamecontrollerdb.txt in the folder
  /// of the data of MapMap. It may not exist.
  static QString mappingsFilePath();

public slots:
  /// Releases every button held and puts every axis back at rest, with the signals.
  void releaseAll();

signals:
  /// A button was pressed or released, or an axis moved, on a controller.
  void eventReceived(const QString& controller, const mmp::GamepadEvent& event);

  /// A controller was connected or disconnected.
  void controllersChanged();

private:
  /// A controller opened.
  struct Controller {
    /// The controller, opened by SDL.
    _SDL_GameController* handle = nullptr;
    /// Its name, as MapMap shows it.
    QString name;
    /// The buttons held, by standard name.
    QSet<QString> pressedButtons;
    /// The position of each axis away from rest, by standard name.
    QHash<QString, double> axes;
  };

  /// Asks SDL what happened, and gives it.
  void _poll();

  /// Opens a controller, by its index in the list of SDL.
  void _open(int deviceIndex);

  /// Releases what a controller held, closes it and forgets it.
  void _close(int instanceId);

  /// Releases every button a controller holds and puts its axes back at rest, with the signals.
  void _release(Controller& controller);

  /// Notes an event and gives it.
  void _give(const QString& controller, const GamepadEvent& event);

  /// Reads the mappings of the user, when the file exists.
  void _readMappings();

  /// Returns a name for a new controller that no other has.
  QString _uniqueName(const QString& name) const;

  /// True when SDL started.
  bool _available;

  /// The controllers opened, by the number SDL gives them, which grows with each connection.
  std::map<int, Controller> _controllers;

  /// Asks SDL from time to time.
  QTimer _pollTimer;

  bool _hasLastEvent;
  GamepadEvent _lastEvent;
  QString _lastController;
};

} // namespace mmp

#endif /* GAMEPAD_INTERFACE_H_ */
