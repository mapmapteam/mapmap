/*
 * PanelsShown.h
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

#ifndef PANELS_SHOWN_H_
#define PANELS_SHOWN_H_

#include <initializer_list>

#include <QString>

namespace mmp {

/// What the left of the main window shows: the editor (the input and output views), the
/// bottom section, or both, one above the other.
enum class PanelsShown {
  Editor, ///< The editor alone; the bottom section is hidden.
  Bottom, ///< The bottom section alone; the editor is hidden.
  Both    ///< The editor, and the bottom section under it.
};

/// Returns the name of a choice in OSC and in the preferences: "editor", "bottom" or "both".
inline QString panelsShownName(PanelsShown shown)
{
  switch (shown) {
  case PanelsShown::Editor: return QStringLiteral("editor");
  case PanelsShown::Bottom: return QStringLiteral("bottom");
  case PanelsShown::Both:   return QStringLiteral("both");
  }
  return QStringLiteral("editor");
}

/// Reads a name given by panelsShownName() into shown; returns false, leaving shown as it is,
/// for any other text.
inline bool panelsShownFromName(const QString& name, PanelsShown* shown)
{
  for (PanelsShown candidate : { PanelsShown::Editor, PanelsShown::Bottom, PanelsShown::Both }) {
    if (name == panelsShownName(candidate)) {
      *shown = candidate;
      return true;
    }
  }
  return false;
}

} // namespace mmp

#endif /* PANELS_SHOWN_H_ */
