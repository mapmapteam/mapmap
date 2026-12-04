/*
 * SourceTypes.h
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

#ifndef SOURCETYPES_H_
#define SOURCETYPES_H_

#include <functional>

#include <QHash>
#include <QKeySequence>
#include <QList>
#include <QString>

#include "MM.h"
#include "UidAllocator.h"

namespace mmp {

class Source;

/// Ranks of the shipped generators in the Add Generator menu; the others come after them.
/// The tools to fit shapes to surfaces come first, then the patterns to show.
const int CHECKER_MENU_ORDER = 10;
const int GRID_MENU_ORDER = 20;
const int COLOR_MENU_ORDER = 30;
const int COLOR_WHEEL_MENU_ORDER = 40;
const int GRADIENT_MENU_ORDER = 50;
const int STRIPES_MENU_ORDER = 60;
const int WAVES_MENU_ORDER = 70;
const int NOISE_MENU_ORDER = 80;
const int OTHER_GENERATORS_MENU_ORDER = 100;

/**
 * Describes a kind of source once: how it is named, where it is offered, and how it is
 * made. Reading a project, adding a source from a menu and naming a source in the
 * interface or over MCP all read these descriptions instead of a closed list of kinds.
 */
struct SourceTypeInfo
{
  /// Where a kind of source is offered, and the category MCP gives it (see categoryWord()).
  enum Kind {
    /// A video file, or a camera: MCP names it "video".
    Video,
    /// A still image file: MCP names it "image".
    Image,
    /// An image received from another application, such as Syphon: MCP names it "live".
    Live,
    /// An image computed by MapMap, listed in the Add Generator menu: MCP names it "generator".
    Generator,
    /// A source that this version of MapMap cannot open (see PendingSource): MCP names it
    /// "unknown".
    Unknown
  };

  /// Returns the category of sources of this kind over MCP, the same in every language.
  static QString categoryWord(Kind kind);

  /// The type of the source in project files, such as "mapmap:video" or
  /// "mapmap.shaders:checker.fs" (see ProjectTypes).
  QString id;

  Kind kind = Unknown;

  /// Returns the translated name of the kind of source, such as "Checker".
  std::function<QString()> name;

  /// Returns the translated text of its menu item, with its mnemonic; the name when unset.
  std::function<QString()> menuText;

  /// Returns the translated tooltip of its menu item; none when unset.
  std::function<QString()> toolTip;

  /// The shortcut of its menu item; none when empty.
  QKeySequence shortcut;

  /// Rank of its menu item among the kinds of its kind: lower first; equal ranks keep the
  /// order of registration.
  int menuOrder = 0;

  /// Makes a source of this kind with the given id, or returns nullptr when it cannot.
  std::function<Source*(uid)> create;

  /// Returns a description for a class T with a constructor taking an id.
  template<class T>
  static SourceTypeInfo ofClass(const QString& id, Kind kind, std::function<QString()> name)
  {
    SourceTypeInfo info;
    info.id = id;
    info.kind = kind;
    info.name = name;
    info.create = [](uid sourceId) -> Source* { return new T(int(sourceId)); };
    return info;
  }
};

/**
 * The kinds of sources MapMap can open, by the type they have in project files.
 *
 * The kinds that every platform has are registered on first use; others, such as Syphon
 * on macOS or the shaders read from files, are registered by the application at start-up.
 */
class SourceTypeRegistry
{
public:
  /// Returns the registry, with the kinds that every platform has.
  static SourceTypeRegistry& instance();

  /// Adds a kind of source, or replaces the one that has the same id; refuses, with a
  /// warning, an id that is not "<provider>:<name>" (see ProjectTypes::isValidId()).
  void add(const SourceTypeInfo& info);

  /// Removes the kind of source of the given id, aliases to it included.
  void remove(const QString& id);

  /// Makes formerId, the type of a kind of source in earlier project files, read as id.
  void addAlias(const QString& formerId, const QString& id);

  /// Returns the kind of source of the given type, names of earlier versions and aliases
  /// followed, or nullptr.
  const SourceTypeInfo* find(const QString& id) const;

  /// Returns the kind of a source, or nullptr when it is not registered.
  const SourceTypeInfo* typeOf(const Source* source) const;

  /// Returns the kinds of sources of a kind, by menuOrder, then in the order they were
  /// registered.
  QList<const SourceTypeInfo*> types(SourceTypeInfo::Kind kind) const;

  /// Returns the translated name of the kind of a source, or an empty text when unknown.
  QString nameOf(const Source* source) const;

  /// Makes a source of the given type, or returns nullptr when the type is unknown or
  /// the source cannot be made.
  Source* create(const QString& id, uid sourceId) const;

private:
  SourceTypeRegistry();

  /// Registers the kinds of sources that every platform has.
  void _addBuiltinTypes();

  QList<SourceTypeInfo> _types;
  QHash<QString, QString> _aliases;
};

} // namespace mmp

#endif /* SOURCETYPES_H_ */
