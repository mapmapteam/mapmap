/*
 * OscAction.cpp
 *
 * (c) 2026 Alexandre Quessy
 * (c) 2026 Sofian Audry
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

#include "OscAction.h"
#include "Setting.h"

#include <QStringList>

namespace mmp {

namespace {

OscAction invalid(const QString& reason)
{
  OscAction a;
  a.type = OscAction::Invalid;
  a.error = reason;
  return a;
}

// Fills in the target selector of `a` from the first OSC argument.
// A string argument selects element(s) by (wildcard) name; any other type
// selects a single element by integer id.
void parseSelector(OscAction& a, const QVariant& selector)
{
  if (selector.typeId() == QMetaType::QString)
  {
    a.selectByName = true;
    a.name = selector.toString();
  }
  else
  {
    a.selectByName = false;
    a.id = selector.toInt();
  }
}

// Returns true when text is not empty and made of the digits 0 to 9 only.
bool isDigitsOnly(const QString& text)
{
  if (text.isEmpty())
    return false;
  for (const QChar c : text)
  {
    if (c < QLatin1Char('0') || c > QLatin1Char('9'))
      return false;
  }
  return true;
}

// Parses the path form, /mapmap/<kind>/<id>/<path>: sub is <id>/<path>, and
// every argument is part of the value written to the setting.
OscAction parseSettingPath(OscAction::Type type, const QString& kind,
                           const QStringList& sub, const QVariantList& args)
{
  bool isId = false;
  const int id = sub.first().toInt(&isId);
  if (!isId)
    return invalid(kind + " id is out of range: " + sub.first());

  if (sub.size() < 2)
    return invalid(kind + " " + sub.first() + " is missing the path of a setting");

  const QString path = sub.mid(1).join('/');
  if (args.isEmpty())
    return invalid("setting '" + path + "' of " + kind + " " + sub.first() + " is missing its value");

  OscAction a;
  a.type = type;
  a.selectByName = false;
  a.id = id;
  a.path = path;
  a.values = args;
  return a;
}

OscAction parseSource(const QStringList& sub, const QVariantList& args)
{
  // Every per-source command needs at least the target selector.
  if (args.isEmpty())
    return invalid("source command is missing its target (id or name)");

  if (sub.isEmpty())
    return invalid("source command is missing a subcommand");

  OscAction a;
  parseSelector(a, args.at(0));

  if (sub.size() == 1 && sub.at(0) == QLatin1String("play"))
  {
    a.type = OscAction::SourcePlay;
    return a;
  }
  if (sub.size() == 1 && sub.at(0) == QLatin1String("pause"))
  {
    a.type = OscAction::SourcePause;
    return a;
  }
  if (sub.size() == 1 && sub.at(0) == QLatin1String("rewind"))
  {
    a.type = OscAction::SourceRewind;
    return a;
  }
  if (sub.size() == 1 && (sub.at(0) == QLatin1String("seek") || sub.at(0) == QLatin1String("skip")))
  {
    if (args.size() < 2)
      return invalid("source " + sub.at(0) + " needs <selector> <seconds>");
    bool isNumber = false;
    const double seconds = args.at(1).toDouble(&isNumber);
    if (!isNumber || args.at(1).typeId() == QMetaType::QString || !qIsFinite(seconds))
      return invalid("source " + sub.at(0) + " needs a number of seconds");
    a.type = (sub.at(0) == QLatin1String("seek")) ? OscAction::SourceSeek : OscAction::SourceSkip;
    a.value = seconds;
    return a;
  }

  // Otherwise a single token is treated as a property name to set.
  if (sub.size() == 1)
  {
    if (args.size() < 2)
      return invalid("source property '" + sub.at(0) + "' is missing its value");
    a.type = OscAction::SourceProperty;
    a.property = sub.at(0);
    a.value = args.at(1);
    return a;
  }

  return invalid("unknown source subcommand: " + sub.join('/'));
}

OscAction parseLayer(const QStringList& sub, const QVariantList& args)
{
  if (args.isEmpty())
    return invalid("layer command is missing its target (id or name)");

  if (sub.isEmpty())
    return invalid("layer command is missing a subcommand");

  OscAction a;
  parseSelector(a, args.at(0));

  // Absolute move: /mapmap/layer/move/xy <sel> <x> <y>
  if (sub.size() == 2 && sub.at(0) == QLatin1String("move") && sub.at(1) == QLatin1String("xy"))
  {
    if (args.size() < 3)
      return invalid("layer move/xy needs <selector> <x> <y>");
    a.type = OscAction::LayerMove;
    a.x = args.at(1).toDouble();
    a.y = args.at(2).toDouble();
    return a;
  }

  // Relative translate: /mapmap/layer/translate/xy <sel> <dx> <dy>
  if (sub.size() == 2 && sub.at(0) == QLatin1String("translate") && sub.at(1) == QLatin1String("xy"))
  {
    if (args.size() < 3)
      return invalid("layer translate/xy needs <selector> <dx> <dy>");
    a.type = OscAction::LayerTranslate;
    a.x = args.at(1).toDouble();
    a.y = args.at(2).toDouble();
    return a;
  }

  // Vertex edit: /mapmap/layer/vertex[/source|/destination]/xy <sel> <index> <x> <y>
  if (sub.first() == QLatin1String("vertex") && sub.last() == QLatin1String("xy"))
  {
    a.shapeRole = OscAction::OutputShape;
    bool roleOk = true;
    if (sub.size() == 2) // vertex/xy
      a.shapeRole = OscAction::OutputShape;
    else if (sub.size() == 3 && sub.at(1) == QLatin1String("destination"))
      a.shapeRole = OscAction::OutputShape;
    else if (sub.size() == 3 && sub.at(1) == QLatin1String("source"))
      a.shapeRole = OscAction::InputShape;
    else
      roleOk = false;

    if (!roleOk)
      return invalid("unknown layer vertex subcommand: " + sub.join('/'));

    if (args.size() < 4)
      return invalid("layer vertex/xy needs <selector> <index> <x> <y>");
    a.type = OscAction::LayerVertex;
    a.vertexIndex = args.at(1).toInt();
    a.x = args.at(2).toDouble();
    a.y = args.at(3).toDouble();
    return a;
  }

  // Flip / rotate: /mapmap/layer/flip[/source|/destination]/<horizontal|vertical> <sel>
  //                /mapmap/layer/rotate[/source|/destination]/<cw|ccw|180> <sel>
  // "source" turns the image inside the layer; the default turns the shape.
  if ((sub.first() == QLatin1String("flip") || sub.first() == QLatin1String("rotate"))
      && (sub.size() == 2 || sub.size() == 3))
  {
    a.shapeRole = OscAction::OutputShape;
    if (sub.size() == 3)
    {
      if (sub.at(1) == QLatin1String("source"))
        a.shapeRole = OscAction::InputShape;
      else if (sub.at(1) != QLatin1String("destination"))
        return invalid("unknown layer " + sub.first() + " subcommand: " + sub.join('/'));
    }

    const QString& what = sub.last();
    if (sub.first() == QLatin1String("flip"))
    {
      if (what == QLatin1String("horizontal"))
        a.flipDirection = OscAction::FlipHorizontal;
      else if (what == QLatin1String("vertical"))
        a.flipDirection = OscAction::FlipVertical;
      else
        return invalid("layer flip needs horizontal or vertical, not: " + what);
      a.type = OscAction::LayerFlip;
      return a;
    }

    if (what == QLatin1String("cw"))
      a.turn = OscAction::Turn90CW;
    else if (what == QLatin1String("ccw"))
      a.turn = OscAction::Turn90CCW;
    else if (what == QLatin1String("180"))
      a.turn = OscAction::Turn180;
    else
      return invalid("layer rotate needs cw, ccw or 180, not: " + what);
    a.type = OscAction::LayerRotate;
    return a;
  }

  // Otherwise a single token is treated as a property name to set. "group" is the setting
  // "group_id": /mapmap/layer/group <layer> <group id, or 0 for none>.
  if (sub.size() == 1)
  {
    if (args.size() < 2)
      return invalid("layer property '" + sub.at(0) + "' is missing its value");
    a.type = OscAction::LayerProperty;
    a.property = (sub.at(0) == QLatin1String("group")) ? QStringLiteral("group_id") : sub.at(0);
    a.value = args.at(1);
    return a;
  }

  return invalid("unknown layer subcommand: " + sub.join('/'));
}

OscAction parseGroup(const QStringList& sub, const QVariantList& args)
{
  if (args.isEmpty())
    return invalid("group command is missing its target (id or name)");

  if (sub.size() != 1)
    return invalid("unknown group subcommand: " + sub.join('/'));

  if (args.size() < 2)
    return invalid("group property '" + sub.at(0) + "' is missing its value");

  OscAction a;
  parseSelector(a, args.at(0));
  a.type = OscAction::GroupProperty;
  a.property = sub.at(0);
  a.value = args.at(1);
  return a;
}

// Parses /mapmap/output/<mode|screen|window>: sub is what follows "output".
OscAction parseOutput(const QStringList& sub, const QVariantList& args)
{
  if (sub.size() != 1)
    return invalid("unknown output command: " + sub.join('/'));

  const QString& what = sub.first();
  OscAction a;
  if (what == QLatin1String("mode"))
  {
    if (args.isEmpty())
      return invalid("output mode needs hidden, window or screen");
    if (!outputModeFromName(args.at(0).toString(), &a.outputMode))
      return invalid("output mode needs hidden, window or screen, not: " + args.at(0).toString());
    a.type = OscAction::OutputSetMode;
    return a;
  }

  if (what == QLatin1String("screen"))
  {
    if (args.isEmpty())
      return invalid("output screen needs the name or the number of a screen");
    parseSelector(a, args.at(0));
    a.type = OscAction::OutputSetScreen;
    return a;
  }

  if (what == QLatin1String("window"))
  {
    if (args.size() < 4)
      return invalid("output window needs <x> <y> <width> <height>");
    a.windowGeometry = QRect(args.at(0).toInt(), args.at(1).toInt(), args.at(2).toInt(), args.at(3).toInt());
    if (a.windowGeometry.width() <= 0 || a.windowGeometry.height() <= 0)
      return invalid("output window needs a width and a height above 0");
    a.type = OscAction::OutputSetWindow;
    return a;
  }

  return invalid("unknown output command: " + sub.join('/'));
}

// Parses /mapmap/view/panels: sub is what follows "view".
OscAction parseView(const QStringList& sub, const QVariantList& args)
{
  if (sub.size() != 1 || sub.first() != QLatin1String("panels"))
    return invalid("unknown view command: " + sub.join('/'));
  OscAction a;
  if (args.isEmpty())
    return invalid("view panels needs editor, bottom or both");
  if (!panelsShownFromName(args.at(0).toString(), &a.panelsShown))
    return invalid("view panels needs editor, bottom or both, not: " + args.at(0).toString());
  a.type = OscAction::ViewSetPanels;
  return a;
}

} // namespace

OscAction parseOscAction(const QString& address, const QVariantList& args)
{
  // Tokenize the address, dropping empty tokens (leading '/', double '//').
  const QStringList tokens = address.split('/', Qt::SkipEmptyParts);

  if (tokens.isEmpty() || tokens.first() != QLatin1String("mapmap"))
    return invalid("address does not start with /mapmap");

  const QStringList rest = tokens.mid(1);
  if (rest.isEmpty())
    return invalid("address has no command after /mapmap");

  const QString& head = rest.first();

  // Global transport (no target).
  if (rest.size() == 1)
  {
    if (head == QLatin1String("play"))   { OscAction a; a.type = OscAction::PlayAll;   return a; }
    if (head == QLatin1String("pause"))  { OscAction a; a.type = OscAction::PauseAll;  return a; }
    if (head == QLatin1String("rewind")) { OscAction a; a.type = OscAction::RewindAll; return a; }
  }

  // Quit, with an optional argument: true to quit without saving the changes.
  if (rest.size() == 1 && head == QLatin1String("quit"))
  {
    bool discardChanges = false;
    if (args.size() > 1)
      return invalid("quit takes at most one argument, true to quit without saving");
    if (args.size() == 1 && !parseBoolean(args.at(0), &discardChanges))
      return invalid("quit takes true or false, not: " + args.at(0).toString());
    OscAction a;
    a.type = OscAction::Quit;
    a.value = discardChanges;
    return a;
  }

  // A segment of digits after "source", "layer" or "group" is an id: the path form.
  const bool isPathForm = (rest.size() >= 2 && isDigitsOnly(rest.at(1)));

  if (head == QLatin1String("source"))
  {
    if (isPathForm)
      return parseSettingPath(OscAction::SourceSetting, head, rest.mid(1), args);
    return parseSource(rest.mid(1), args);
  }

  // "mapping" is accepted as an alias of "layer".
  if (head == QLatin1String("layer") || head == QLatin1String("mapping"))
  {
    if (isPathForm)
      return parseSettingPath(OscAction::LayerSetting, head, rest.mid(1), args);
    return parseLayer(rest.mid(1), args);
  }

  if (head == QLatin1String("group"))
  {
    if (isPathForm)
      return parseSettingPath(OscAction::GroupSetting, head, rest.mid(1), args);
    return parseGroup(rest.mid(1), args);
  }

  // The settings of the project itself: /mapmap/project/<path> <value>.
  if (head == QLatin1String("project"))
  {
    if (rest.size() < 2)
      return invalid("project command is missing the path of a setting");
    const QString path = rest.mid(1).join('/');
    if (args.isEmpty())
      return invalid("setting '" + path + "' of the project is missing its value");
    OscAction a;
    a.type = OscAction::ProjectSetting;
    a.path = path;
    a.values = args;
    return a;
  }

  if (head == QLatin1String("output"))
    return parseOutput(rest.mid(1), args);

  if (head == QLatin1String("view"))
    return parseView(rest.mid(1), args);

  return invalid("unknown command: " + address);
}

} // namespace mmp
