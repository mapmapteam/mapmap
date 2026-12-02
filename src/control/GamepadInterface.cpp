/*
 * GamepadInterface.cpp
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

#include "GamepadInterface.h"

#include <cmath>

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QStandardPaths>

// MapMap has its own main(): SDL must not replace it.
#define SDL_MAIN_HANDLED
#include <SDL.h>

namespace mmp {

namespace {

/// The name of the file of mappings of the user, in the format of SDL.
const char* const MAPPINGS_FILE_NAME = "gamecontrollerdb.txt";

/// The field of a mapping that names the system it is for, such as "platform:Linux,".
const char* const PLATFORM_FIELD = "platform:";

/// The character that starts a comment in the file of mappings.
const QChar COMMENT_START = QLatin1Char('#');

/// The first copy number given to a controller whose name is already taken.
const int FIRST_COPY_NUMBER = 2;

/// Returns true when a line of the file of mappings is for another system than this one.
bool isForAnotherPlatform(const QString& line)
{
  const int start = line.indexOf(QLatin1String(PLATFORM_FIELD));
  if (start < 0)
    return false;
  const int nameStart = start + int(qstrlen(PLATFORM_FIELD));
  const int end = line.indexOf(QLatin1Char(','), nameStart);
  const QString platform = line.mid(nameStart, end < 0 ? -1 : end - nameStart);
  return platform != QString::fromUtf8(SDL_GetPlatform());
}

} // namespace

GamepadInterface::GamepadInterface(QObject* parent)
  : QObject(parent),
    _available(false),
    _hasLastEvent(false)
{
  // The controller acts even when MapMap is not the application in front.
  SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
  // Ctrl+C stays with MapMap.
  SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
  SDL_SetMainReady();
  if (SDL_Init(SDL_INIT_GAMECONTROLLER) != 0) {
    // No game controllers on this computer: MapMap works as before.
    qInfo() << "Game controllers are not available:" << SDL_GetError();
    return;
  }
  _available = true;
  _readMappings();

  // The controllers connected now come as events, like those connected later.
  connect(&_pollTimer, &QTimer::timeout, this, &GamepadInterface::_poll);
  _pollTimer.start(POLLING_INTERVAL_MS);
}

GamepadInterface::~GamepadInterface()
{
  _pollTimer.stop();
  // The objects that listen may already be gone: no signal from now on.
  blockSignals(true);
  for (auto& entry : _controllers)
    SDL_GameControllerClose(entry.second.handle);
  _controllers.clear();
  if (_available)
    SDL_Quit();
}

QString GamepadInterface::mappingsFilePath()
{
  return QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
      .filePath(QLatin1String(MAPPINGS_FILE_NAME));
}

void GamepadInterface::_readMappings()
{
  QFile file(mappingsFilePath());
  if (!file.exists())
    return;
  if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
    qWarning() << "Game controllers: cannot read" << file.fileName();
    return;
  }
  int lineNumber = 0;
  int added = 0;
  while (!file.atEnd()) {
    ++lineNumber;
    const QString line = QString::fromUtf8(file.readLine()).trimmed();
    if (line.isEmpty() || line.startsWith(COMMENT_START) || isForAnotherPlatform(line))
      continue;
    if (SDL_GameControllerAddMapping(line.toUtf8().constData()) < 0) {
      qWarning().noquote() << QString("Game controllers: line %1 of %2 cannot be read: %3")
                              .arg(lineNumber).arg(file.fileName(), QString::fromUtf8(SDL_GetError()));
      continue;
    }
    ++added;
  }
  qInfo().noquote() << QString("Game controllers: %1 mappings read from %2").arg(added).arg(file.fileName());
}

QStringList GamepadInterface::controllers() const
{
  QStringList names;
  for (const auto& entry : _controllers)
    names << entry.second.name;
  return names;
}

double GamepadInterface::axisPosition(const QString& element) const
{
  double position = 0.0;
  for (const auto& entry : _controllers) {
    const double value = entry.second.axes.value(element, 0.0);
    if (std::fabs(value) > std::fabs(position))
      position = value;
  }
  return position;
}

QString GamepadInterface::_uniqueName(const QString& name) const
{
  const QStringList taken = controllers();
  QString candidate = name;
  for (int copy = FIRST_COPY_NUMBER; taken.contains(candidate); ++copy)
    candidate = QStringLiteral("%1 (%2)").arg(name).arg(copy);
  return candidate;
}

void GamepadInterface::_open(int deviceIndex)
{
  SDL_GameController* handle = SDL_GameControllerOpen(deviceIndex);
  if (!handle) {
    qWarning() << "Game controllers: cannot open a controller:" << SDL_GetError();
    return;
  }
  const int instanceId = SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(handle));
  if (_controllers.count(instanceId)) {
    // Already open: SDL gives the same controller once more.
    SDL_GameControllerClose(handle);
    return;
  }
  const char* sdlName = SDL_GameControllerName(handle);
  Controller controller;
  controller.handle = handle;
  controller.name = _uniqueName(sdlName ? QString::fromUtf8(sdlName) : tr("Game controller"));
  qInfo() << "Game controllers: connected" << controller.name;
  _controllers[instanceId] = controller;
  emit controllersChanged();
}

void GamepadInterface::_close(int instanceId)
{
  auto found = _controllers.find(instanceId);
  if (found == _controllers.end())
    return;
  _release(found->second);
  qInfo() << "Game controllers: disconnected" << found->second.name;
  SDL_GameControllerClose(found->second.handle);
  _controllers.erase(found);
  emit controllersChanged();
}

void GamepadInterface::_release(Controller& controller)
{
  // Copies: giving an event may not change what is walked through.
  const QSet<QString> pressed = controller.pressedButtons;
  controller.pressedButtons.clear();
  for (const QString& element : pressed) {
    GamepadEvent event;
    event.kind = GamepadEvent::Button;
    event.element = element;
    event.value = 0.0;
    _give(controller.name, event);
  }
  const QStringList axes = controller.axes.keys();
  controller.axes.clear();
  for (const QString& element : axes) {
    GamepadEvent event;
    event.kind = GamepadEvent::Axis;
    event.element = element;
    event.value = 0.0;
    _give(controller.name, event);
  }
}

void GamepadInterface::releaseAll()
{
  for (auto& entry : _controllers)
    _release(entry.second);
}

void GamepadInterface::_give(const QString& controller, const GamepadEvent& event)
{
  _hasLastEvent = true;
  _lastEvent = event;
  _lastController = controller;
  emit eventReceived(controller, event);
}

void GamepadInterface::_poll()
{
  SDL_Event sdlEvent;
  while (SDL_PollEvent(&sdlEvent)) {
    switch (sdlEvent.type) {
    case SDL_CONTROLLERDEVICEADDED:
      _open(sdlEvent.cdevice.which);
      break;
    case SDL_CONTROLLERDEVICEREMOVED:
      _close(sdlEvent.cdevice.which);
      break;
    case SDL_CONTROLLERBUTTONDOWN:
    case SDL_CONTROLLERBUTTONUP: {
      auto found = _controllers.find(sdlEvent.cbutton.which);
      const char* name = SDL_GameControllerGetStringForButton(
            static_cast<SDL_GameControllerButton>(sdlEvent.cbutton.button));
      if (found == _controllers.end() || !name)
        break;
      GamepadEvent event;
      event.kind = GamepadEvent::Button;
      event.element = QString::fromUtf8(name);
      event.value = sdlEvent.type == SDL_CONTROLLERBUTTONDOWN ? 1.0 : 0.0;
      if (event.isPressed())
        found->second.pressedButtons.insert(event.element);
      else
        found->second.pressedButtons.remove(event.element);
      _give(found->second.name, event);
      break;
    }
    case SDL_CONTROLLERAXISMOTION: {
      auto found = _controllers.find(sdlEvent.caxis.which);
      const char* name = SDL_GameControllerGetStringForAxis(
            static_cast<SDL_GameControllerAxis>(sdlEvent.caxis.axis));
      if (found == _controllers.end() || !name)
        break;
      GamepadEvent event;
      event.kind = GamepadEvent::Axis;
      event.element = QString::fromUtf8(name);
      event.value = gamepadAxisPosition(sdlEvent.caxis.value);
      if (event.value == 0.0)
        found->second.axes.remove(event.element);
      else
        found->second.axes.insert(event.element, event.value);
      _give(found->second.name, event);
      break;
    }
    default:
      break;
    }
  }
}

} // namespace mmp
