/*
 * OutputScreen.cpp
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

#include "OutputScreen.h"

#ifdef Q_OS_MACOS
#include "MacScreen.h"
#endif

#include <QGuiApplication>
#include <QScreen>

#include <functional>

namespace mmp {

namespace {

const char* const HIDDEN_NAME = "hidden";
const char* const WINDOW_NAME = "window";
const char* const SCREEN_NAME = "screen";

const char* const NAME_KEY = "name";
const char* const MANUFACTURER_KEY = "manufacturer";
const char* const MODEL_KEY = "model";
const char* const SERIAL_NUMBER_KEY = "serialNumber";
const char* const POSITION_KEY = "position";

// The indexes of `screens` for which `matches` is true.
QList<int> matching(const QList<ScreenIdentity>& screens,
                    const std::function<bool(const ScreenIdentity&)>& matches)
{
  QList<int> result;
  for (int i = 0; i < screens.size(); i++)
  {
    if (matches(screens.at(i)))
      result.append(i);
  }
  return result;
}

// Among screens that match equally, the one at the same position, else the first.
int pick(const ScreenIdentity& wanted, const QList<ScreenIdentity>& screens, const QList<int>& candidates)
{
  if (candidates.isEmpty())
    return -1;
  for (int i : candidates)
  {
    if (screens.at(i).position == wanted.position)
      return i;
  }
  return candidates.first();
}

} // namespace

QString outputModeName(OutputMode mode)
{
  switch (mode)
  {
  case OutputMode::Hidden: return QLatin1String(HIDDEN_NAME);
  case OutputMode::Window: return QLatin1String(WINDOW_NAME);
  case OutputMode::Screen: return QLatin1String(SCREEN_NAME);
  }
  return QLatin1String(HIDDEN_NAME);
}

bool outputModeFromName(const QString& name, OutputMode* mode)
{
  const QString text = name.trimmed().toLower();
  OutputMode result;
  if (text == QLatin1String(HIDDEN_NAME))
    result = OutputMode::Hidden;
  else if (text == QLatin1String(WINDOW_NAME))
    result = OutputMode::Window;
  else if (text == QLatin1String(SCREEN_NAME))
    result = OutputMode::Screen;
  else
    return false;
  if (mode)
    *mode = result;
  return true;
}

ScreenIdentity ScreenIdentity::fromScreen(const QScreen* screen)
{
  ScreenIdentity identity;
  if (!screen)
    return identity;
  identity.name = screen->name();
  identity.manufacturer = screen->manufacturer();
  identity.model = screen->model();
  identity.serialNumber = screen->serialNumber();
  identity.position = screen->geometry().topLeft();
#ifdef Q_OS_MACOS
  // Qt gives no manufacturer, model or serial number on macOS: ask the system.
  if (identity.model.isEmpty() && identity.serialNumber.isEmpty())
    readMacDisplayNumbers(screen->geometry(), &identity.manufacturer, &identity.model, &identity.serialNumber);
#endif
  return identity;
}

QVariantMap ScreenIdentity::toVariant() const
{
  QVariantMap map;
  map.insert(NAME_KEY, name);
  map.insert(MANUFACTURER_KEY, manufacturer);
  map.insert(MODEL_KEY, model);
  map.insert(SERIAL_NUMBER_KEY, serialNumber);
  map.insert(POSITION_KEY, position);
  return map;
}

ScreenIdentity ScreenIdentity::fromVariant(const QVariant& value)
{
  ScreenIdentity identity;
  if (value.typeId() != QMetaType::QVariantMap)
    return identity;
  const QVariantMap map = value.toMap();
  identity.name = map.value(NAME_KEY).toString();
  identity.manufacturer = map.value(MANUFACTURER_KEY).toString();
  identity.model = map.value(MODEL_KEY).toString();
  identity.serialNumber = map.value(SERIAL_NUMBER_KEY).toString();
  identity.position = map.value(POSITION_KEY).toPoint();
  return identity;
}

bool ScreenIdentity::operator==(const ScreenIdentity& other) const
{
  return name == other.name && manufacturer == other.manufacturer && model == other.model
      && serialNumber == other.serialNumber && position == other.position;
}

int findScreen(const ScreenIdentity& wanted, const QList<ScreenIdentity>& screens)
{
  if (wanted.isEmpty())
    return -1;

  const auto sameModel = [&wanted](const ScreenIdentity& screen) {
    return !wanted.model.isEmpty() && screen.model == wanted.model
        && screen.manufacturer == wanted.manufacturer;
  };

  // The same device: its serial number says so.
  if (!wanted.serialNumber.isEmpty())
  {
    const QList<int> candidates = matching(screens, [&](const ScreenIdentity& screen) {
      return sameModel(screen) && screen.serialNumber == wanted.serialNumber;
    });
    if (!candidates.isEmpty())
      return pick(wanted, screens, candidates);
  }

  // The same name: on Linux, the same connector; on macOS, the same model.
  if (!wanted.name.isEmpty())
  {
    QList<int> candidates = matching(screens, [&](const ScreenIdentity& screen) {
      return screen.name == wanted.name;
    });
    // Two connectors may share a name with other models.
    const QList<int> sameModelCandidates = matching(screens, [&](const ScreenIdentity& screen) {
      return screen.name == wanted.name && sameModel(screen);
    });
    if (!sameModelCandidates.isEmpty())
      candidates = sameModelCandidates;
    if (!candidates.isEmpty())
      return pick(wanted, screens, candidates);
  }

  // The same model on another connector.
  return pick(wanted, screens, matching(screens, sameModel));
}

int findScreenByName(const QString& name, const QList<ScreenIdentity>& screens)
{
  const QString wanted = name.trimmed();
  if (wanted.isEmpty())
    return -1;
  for (int i = 0; i < screens.size(); i++)
  {
    if (screens.at(i).name.trimmed().compare(wanted, Qt::CaseInsensitive) == 0)
      return i;
  }
  return -1;
}

int findScreenByNameOrNumber(const QString& text, const QList<ScreenIdentity>& screens)
{
  // A screen may be called by a number, on some systems: the name wins.
  const int byName = findScreenByName(text, screens);
  if (byName >= 0)
    return byName;

  bool isNumber = false;
  const int number = text.trimmed().toInt(&isNumber);
  if (isNumber && number >= 1 && number <= screens.size())
    return number - 1;
  return -1;
}

QList<ScreenIdentity> connectedScreenIdentities()
{
  QList<ScreenIdentity> identities;
  for (const QScreen* screen : QGuiApplication::screens())
    identities.append(ScreenIdentity::fromScreen(screen));
  return identities;
}

QStringList describeConnectedScreens()
{
  QStringList lines;
  const QList<QScreen*> screens = QGuiApplication::screens();
  for (int i = 0; i < screens.size(); i++)
  {
    const QScreen* screen = screens.at(i);
    const QRect geometry = screen->geometry();
    QString line = QString("%1  %2  %3x%4 at %5,%6")
        .arg(i + 1)
        .arg(screen->name())
        .arg(geometry.width())
        .arg(geometry.height())
        .arg(geometry.x())
        .arg(geometry.y());
    if (screen == QGuiApplication::primaryScreen())
      line += QLatin1String("  primary");
    const QString model = QStringList({ screen->manufacturer(), screen->model() }).join(' ').trimmed();
    if (!model.isEmpty() && model != screen->name())
      line += QString("  (%1)").arg(model);
    lines.append(line);
  }
  return lines;
}

}
