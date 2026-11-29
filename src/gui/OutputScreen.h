/*
 * OutputScreen.h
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

#ifndef OUTPUT_SCREEN_H_
#define OUTPUT_SCREEN_H_

#include <QList>
#include <QPoint>
#include <QString>
#include <QStringList>
#include <QVariant>

class QScreen;

namespace mmp {

/// How the output window is shown.
enum class OutputMode {
  Hidden, ///< Not shown.
  Window, ///< An ordinary window, that can be moved and resized.
  Screen  ///< A window without a frame that covers exactly the chosen screen.
};

/// Returns the name of a mode in OSC and in the settings: "hidden", "window" or "screen".
QString outputModeName(OutputMode mode);

/**
 * Reads the name of a mode, as outputModeName() writes it.
 *
 * @return true when `name` is the name of a mode, which is then written to `mode`.
 */
bool outputModeFromName(const QString& name, OutputMode* mode);

/**
 * What tells a screen apart from the others: enough to find it again after it
 * was unplugged, or after the screens were plugged in another order.
 *
 * It is kept in the settings of the computer, not in the project.
 */
struct ScreenIdentity {
  QString name;         ///< As the system calls it (QScreen::name()), shown in the menu.
  QString manufacturer; ///< May be empty.
  QString model;        ///< May be empty.
  QString serialNumber; ///< Often empty, for projectors especially.
  QPoint position;      ///< Top left corner in the layout of the screens: tells identical screens apart.

  /// Returns true when nothing describes a screen: no screen was chosen.
  bool isEmpty() const { return name.isEmpty() && model.isEmpty() && serialNumber.isEmpty(); }

  /// Returns the identity of a connected screen.
  static ScreenIdentity fromScreen(const QScreen* screen);

  /// Returns the identity as a map, for the settings.
  QVariantMap toVariant() const;

  /// Reads an identity written by toVariant(). Anything else gives an empty identity.
  static ScreenIdentity fromVariant(const QVariant& value);

  bool operator==(const ScreenIdentity& other) const;
  bool operator!=(const ScreenIdentity& other) const { return !(*this == other); }
};

/**
 * Finds a screen among those connected.
 *
 * In this order: the same model with the same serial number; else the same
 * name; else the same model. When several screens match equally, the one at
 * the same position in the layout of the screens wins, then the first one.
 *
 * @param wanted  the screen to find.
 * @param screens the connected screens, in the order of the system.
 * @return the index of the screen in `screens`, or -1 when none matches.
 */
int findScreen(const ScreenIdentity& wanted, const QList<ScreenIdentity>& screens);

/**
 * Finds a screen by the name the menu and --list-screens show, ignoring case
 * and the spaces around it.
 *
 * @return the index of the screen in `screens`, or -1.
 */
int findScreenByName(const QString& name, const QList<ScreenIdentity>& screens);

/**
 * Finds a screen by its name or by its number in the list, as --list-screens
 * writes them. The first screen is number 1.
 *
 * @return the index of the screen in `screens` (from 0), or -1.
 */
int findScreenByNameOrNumber(const QString& text, const QList<ScreenIdentity>& screens);

/// Returns the identities of the connected screens, in the order of the system.
QList<ScreenIdentity> connectedScreenIdentities();

/**
 * Returns one line per connected screen, numbered from 1, with its name, its
 * size and its position: what --list-screens writes.
 */
QStringList describeConnectedScreens();

}

#endif /* OUTPUT_SCREEN_H_ */
