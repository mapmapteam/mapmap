/*
 * GamepadEvent.cpp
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

#include "GamepadEvent.h"

#include <algorithm>
#include <cmath>

#include <QCoreApplication>
#include <QLocale>

namespace mmp {

const double GAMEPAD_DEAD_ZONE = 0.15;
const double GAMEPAD_PRESS_THRESHOLD = 0.5;

namespace {

/// The context of the translated names.
const char* const TRANSLATION_CONTEXT = "GamepadEvent";

/// The highest value SDL gives for an axis; the lowest is one more away from 0.
const double MAXIMUM_RAW_AXIS = 32767.0;

/// The decimals of the position of an axis, as shown to the user.
const int AXIS_TEXT_DECIMALS = 2;

/// A standard name, and its name as shown to the user, to be translated.
struct ElementName {
  const char* element;
  const char* text;
};

/// The buttons, by their standard name in SDL, in the order of SDL.
const ElementName BUTTONS[] = {
  { "a", QT_TRANSLATE_NOOP("GamepadEvent", "A") },
  { "b", QT_TRANSLATE_NOOP("GamepadEvent", "B") },
  { "x", QT_TRANSLATE_NOOP("GamepadEvent", "X") },
  { "y", QT_TRANSLATE_NOOP("GamepadEvent", "Y") },
  { "back", QT_TRANSLATE_NOOP("GamepadEvent", "Back") },
  { "guide", QT_TRANSLATE_NOOP("GamepadEvent", "Guide") },
  { "start", QT_TRANSLATE_NOOP("GamepadEvent", "Start") },
  { "leftstick", QT_TRANSLATE_NOOP("GamepadEvent", "Left stick button") },
  { "rightstick", QT_TRANSLATE_NOOP("GamepadEvent", "Right stick button") },
  { "leftshoulder", QT_TRANSLATE_NOOP("GamepadEvent", "Left shoulder") },
  { "rightshoulder", QT_TRANSLATE_NOOP("GamepadEvent", "Right shoulder") },
  { "dpup", QT_TRANSLATE_NOOP("GamepadEvent", "D-pad up") },
  { "dpdown", QT_TRANSLATE_NOOP("GamepadEvent", "D-pad down") },
  { "dpleft", QT_TRANSLATE_NOOP("GamepadEvent", "D-pad left") },
  { "dpright", QT_TRANSLATE_NOOP("GamepadEvent", "D-pad right") },
  { "misc1", QT_TRANSLATE_NOOP("GamepadEvent", "Misc") },
  { "paddle1", QT_TRANSLATE_NOOP("GamepadEvent", "Paddle 1") },
  { "paddle2", QT_TRANSLATE_NOOP("GamepadEvent", "Paddle 2") },
  { "paddle3", QT_TRANSLATE_NOOP("GamepadEvent", "Paddle 3") },
  { "paddle4", QT_TRANSLATE_NOOP("GamepadEvent", "Paddle 4") },
  { "touchpad", QT_TRANSLATE_NOOP("GamepadEvent", "Touchpad") },
};

/// The axes, by their standard name in SDL, in the order of SDL.
const ElementName AXES[] = {
  { "leftx", QT_TRANSLATE_NOOP("GamepadEvent", "Left stick x") },
  { "lefty", QT_TRANSLATE_NOOP("GamepadEvent", "Left stick y") },
  { "rightx", QT_TRANSLATE_NOOP("GamepadEvent", "Right stick x") },
  { "righty", QT_TRANSLATE_NOOP("GamepadEvent", "Right stick y") },
  { "lefttrigger", QT_TRANSLATE_NOOP("GamepadEvent", "Left trigger") },
  { "righttrigger", QT_TRANSLATE_NOOP("GamepadEvent", "Right trigger") },
};

/// Returns the entry of an element in a table, or nullptr.
template <size_t N>
const ElementName* findElement(const ElementName (&table)[N], const QString& element)
{
  for (const ElementName& entry : table) {
    if (element == QLatin1String(entry.element))
      return &entry;
  }
  return nullptr;
}

/// Returns the response of a distance from the centre, from 0 to 1: nothing inside the dead
/// zone, then squared up to 1.
double distanceResponse(double distance)
{
  if (distance <= GAMEPAD_DEAD_ZONE)
    return 0.0;
  const double beyond = std::min(1.0, (distance - GAMEPAD_DEAD_ZONE) / (1.0 - GAMEPAD_DEAD_ZONE));
  return beyond * beyond;
}

} // namespace

QString GamepadEvent::text() const
{
  const QString name = gamepadElementText(element);
  // The context is written out, not taken from TRANSLATION_CONTEXT:
  // lupdate only finds texts whose context is a literal.
  if (kind == Axis)
    return QCoreApplication::translate("GamepadEvent", "%1 %2")
        .arg(name, QLocale().toString(value, 'f', AXIS_TEXT_DECIMALS));
  if (isPressed())
    return QCoreApplication::translate("GamepadEvent", "%1 pressed").arg(name);
  return QCoreApplication::translate("GamepadEvent", "%1 released").arg(name);
}

bool GamepadEvent::operator==(const GamepadEvent& other) const
{
  return kind == other.kind && element == other.element && value == other.value;
}

bool isGamepadAxis(const QString& element)
{
  return findElement(AXES, element) != nullptr;
}

bool isGamepadTrigger(const QString& element)
{
  return element == QLatin1String("lefttrigger") || element == QLatin1String("righttrigger");
}

bool isGamepadElement(const QString& element)
{
  return findElement(BUTTONS, element) != nullptr || isGamepadAxis(element);
}

QString gamepadStickPartner(const QString& element)
{
  if (element == QLatin1String("leftx"))
    return QStringLiteral("lefty");
  if (element == QLatin1String("lefty"))
    return QStringLiteral("leftx");
  if (element == QLatin1String("rightx"))
    return QStringLiteral("righty");
  if (element == QLatin1String("righty"))
    return QStringLiteral("rightx");
  return QString();
}

QString gamepadElementText(const QString& element)
{
  const ElementName* entry = findElement(BUTTONS, element);
  if (!entry)
    entry = findElement(AXES, element);
  if (!entry)
    return element;
  return QCoreApplication::translate(TRANSLATION_CONTEXT, entry->text);
}

double gamepadAxisPosition(int rawValue)
{
  return std::max(-1.0, std::min(1.0, rawValue / MAXIMUM_RAW_AXIS));
}

QPointF gamepadStickResponse(const QPointF& position)
{
  const double distance = std::hypot(position.x(), position.y());
  const double response = distanceResponse(distance);
  if (response == 0.0)
    return QPointF(0.0, 0.0);
  return position * (response / distance);
}

double gamepadAxisResponse(double position)
{
  const double response = distanceResponse(std::fabs(position));
  return position < 0.0 ? -response : response;
}

bool gamepadAxisCountsAsPressed(double position)
{
  return std::fabs(position) >= GAMEPAD_PRESS_THRESHOLD;
}

} // namespace mmp
