/*
 * Link.h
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

/**
 * Links: what a trigger, such as a key of the computer keyboard or a knob of a MIDI device,
 * does to a setting.
 *
 * A link joins a trigger to a target, the setting of a source, of a layer, of a group or of the
 * project itself, and says what
 * the trigger does to it (its action). The links of a project are kept in a LinkTable, saved
 * with the project. A trigger drives one setting only, and a setting has at most one trigger
 * of each kind for each action: one key that toggles it, one that turns it on, one that turns
 * it off. The kind of a trigger lets other devices (game controllers) be added without
 * changing the table.
 */

#ifndef LINK_H_
#define LINK_H_

#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

#include "MidiMessage.h"
#include "UidAllocator.h"

namespace mmp {

class Setting;

/// What sets a link off.
struct LinkTrigger {
  /// The devices a trigger comes from.
  enum Kind {
    /// A key of the computer keyboard, with its modifiers.
    Key,
    /// A control (knob, fader, button) or a note (key, pad) of a MIDI device, on a channel.
    Midi
  };

  /// The device.
  Kind kind = Key;

  /// For a key: its name and modifiers in the portable text of QKeySequence, such as "M"
  /// or "Shift+M", which does not depend on the language of the system.
  QString key;

  /// For MIDI: a control or a note.
  MidiMessage::Kind midiKind = MidiMessage::ControlChange;

  /// For MIDI: the channel, from 1 to 16. Whatever the port: a device plugged into another
  /// port, or replaced by another one, keeps its links.
  int channel = MidiMessage::FIRST_CHANNEL;

  /// For MIDI: the number of the control or of the note, from 0 to 127.
  int number = -1;

  /// Returns a trigger for a key, given in the portable text of QKeySequence.
  static LinkTrigger forKey(const QString& key);

  /// Returns a trigger for a control or a note of a MIDI device.
  static LinkTrigger forMidi(MidiMessage::Kind midiKind, int channel, int number);

  /// Returns the trigger of a MIDI message: its control or its note, whatever its value.
  static LinkTrigger forMidiMessage(const MidiMessage& message);

  /// Returns true for a control of a MIDI device, which gives a position, not a press.
  bool isMidiControl() const { return kind == Midi && midiKind == MidiMessage::ControlChange; }

  /// Returns true when the trigger names something: a key with a name, or a control or a note
  /// with a channel and a number in range.
  bool isValid() const;

  /// Returns the trigger as shown to the user, such as "M", "Shift+M" (translated keys) or
  /// "Control 21, channel 1".
  QString text() const;

  /// Returns the trigger in a few letters, for the outlines shown while learning: the key, or
  /// "CC 21" for a control and "C4" for a note, followed by the channel when it is not 1.
  QString shortText() const;

  /// Returns the translated name of the kind, such as "Keyboard" or "MIDI".
  QString kindText() const;

  /// Returns the trigger as written in project files.
  QJsonObject toJson() const;

  /// Reads a trigger written by toJson(); returns an invalid trigger when it cannot.
  static LinkTrigger fromJson(const QJsonObject& object);

  bool operator==(const LinkTrigger& other) const;
  bool operator!=(const LinkTrigger& other) const { return !(*this == other); }
};

/// The setting a link drives, or one coordinate of a point.
struct LinkTarget {
  /// The kinds of elements whose settings can be linked. The project is one, without an id.
  enum ElementKind { SourceElement, LayerElement, GroupElement, ProjectElement };

  /// What part of the value a link drives: all of it, or one coordinate of a point, such as
  /// a vertex of a shape, which has no position between 0 and 1.
  enum Component { WholeValue, XCoordinate, YCoordinate };

  /// The kind of the element.
  ElementKind element = LayerElement;

  /// The id of the element; NULL_UID for the project.
  uid id = NULL_UID;

  /// The path of the setting in the tree of the element, such as "visible", "opacity" or
  /// "output/vertices/2".
  QString path;

  /// The part of the value: all of it, or the x or the y of a point.
  Component component = WholeValue;

  /// Returns a target.
  static LinkTarget of(ElementKind element, uid id, const QString& path,
                       Component component = WholeValue);

  /// Returns the same setting, with another component.
  LinkTarget withComponent(Component other) const;

  /// Returns true when the target names an element and a setting: an id, except for the
  /// project, which has none.
  bool isValid() const;

  /// Returns the word of a kind of element in project files: "source", "layer", "group" or
  /// "project".
  static QString elementWord(ElementKind element);

  /// Returns the target as written in project files; the project has no "id".
  QJsonObject toJson() const;

  /// Reads a target written by toJson(); returns an invalid target when it cannot.
  static LinkTarget fromJson(const QJsonObject& object);

  /// Returns the target as text for warnings, such as "layer 3, visible",
  /// "layer 3, output/vertices/2, x" or "project, performance".
  QString describe() const;

  bool operator==(const LinkTarget& other) const;
  bool operator!=(const LinkTarget& other) const { return !(*this == other); }
};

/// What a trigger does to its setting. A key, a MIDI note and a MIDI control used as a button
/// act on each press; a MIDI control that follows gives its position.
enum class LinkAction {
  /// Switches a Boolean, goes to the next option of a Choice, sends a number from one end of
  /// its range to the other (to its maximum from below the middle, else to its minimum).
  Toggle,
  /// Turns a Boolean on, or sends a number or a Choice to its maximum (its last option).
  SwitchOn,
  /// Turns a Boolean off, or sends a number or a Choice to its minimum (its first option).
  SwitchOff,
  /// Sets the setting at the position of a MIDI control: 0 is the minimum, 127 the maximum; a
  /// Boolean is on from 64. Only for a MIDI control.
  Follow,
  /// Moves a number, or a coordinate of a point, one step up: a hundredth of the range of a
  /// number, a pixel for a point. A key held down repeats it.
  StepUp,
  /// Moves a number, or a coordinate of a point, one step down.
  StepDown,
  /// Moves a number, or a coordinate of a point, as many steps as a MIDI control turned since
  /// its last message: turning a knob nudges the value, wherever the knob was. Only for a MIDI
  /// control.
  Relative
};

/// The size of a step of a coordinate of a point, in pixels.
extern const double POINT_STEP;

/// The number of steps across the range of a number.
extern const int STEPS_PER_RANGE;

/// Returns the action as written in project files: "toggle", "on", "off", "follow",
/// "increase", "decrease" or "relative".
QString linkActionName(LinkAction action);

/// Reads an action written by linkActionName(); returns false when the name is unknown.
bool linkActionFromName(const QString& name, LinkAction* action);

/// Returns the translated name of an action for a setting of the type of setting, such as
/// "Toggle", "Turn on", "Set to maximum" or, for the x of a point, "Move right".
QString linkActionText(LinkAction action, const Setting* setting,
                       LinkTarget::Component component = LinkTarget::WholeValue);

/// Returns the name of the setting of a target, as shown to the user: its label, after the
/// label of its display row when it has one ("Cue 3: Go"), followed by its number when it is
/// an item of a list, from 1 ("Point 3"), and by its coordinate ("Point 3, x").
QString linkSettingLabel(const LinkTarget& target, const Setting* setting);

/// Returns true for the actions that move a value by steps: StepUp, StepDown and Relative.
bool isStepAction(LinkAction action);

/// Returns true when a trigger can drive the setting: it has a position between 0 and 1
/// (see Setting::hasNormalized()) and accepts writes.
bool canBeLinked(const Setting* setting);

/// Returns true when a coordinate of a setting can be driven: a point that accepts writes.
/// For the whole value, as canBeLinked().
bool canLinkComponent(const Setting* setting, LinkTarget::Component component);

/// Returns true when a trigger can have an action: Follow and Relative need a MIDI control.
bool canTriggerAction(const LinkTrigger& trigger, LinkAction action);

/// Returns true when a setting, or a coordinate of it, can have an action: a coordinate only
/// moves by steps; steps need a number (Number or Integer with bounds); a button (see
/// SettingInfo::momentary()) is only pressed, by Toggle or Switch On.
bool canTargetAction(const Setting* setting, LinkTarget::Component component, LinkAction action);

/// Moves a number, or a coordinate of a point, by steps (negative to go down); returns false,
/// writing nothing, when it cannot.
bool stepLinkedValue(Setting* setting, LinkTarget::Component component, int steps);

/// Returns the action a trigger gets when it is learned: Follow for a MIDI control, which
/// gives a position, Toggle for the others.
LinkAction defaultLinkAction(const LinkTrigger& trigger);

/// Returns the action a trigger gets when it is learned for a setting: Toggle for a button
/// (see SettingInfo::momentary()), which a MIDI control presses, as defaultLinkAction() otherwise.
LinkAction defaultLinkAction(const LinkTrigger& trigger, const Setting* setting);

/// Applies an action to a setting, or to a coordinate of it, for a press. Returns false,
/// writing nothing, when it cannot have the action. Follow and Relative, which need a MIDI
/// control, do nothing here.
bool applyLinkAction(Setting* setting, LinkAction action,
                     LinkTarget::Component component = LinkTarget::WholeValue);

/**
 * Applies a MIDI message to the setting of its link, or to a coordinate of it. Follow sets the
 * position of a control change. Relative moves the value by the difference between the value
 * of the control and previousValue, its value in its previous message (nothing when it is
 * unknown, -1); on the y of a point, a control turned up moves it up, toward smaller y.
 * The other actions act on a press: a note pressed, or a control change from 64
 * (a button that sends 127 when pressed and 0 when released). Returns true when the setting
 * was written.
 */
bool applyMidiLink(Setting* setting, LinkAction action, const MidiMessage& message,
                   LinkTarget::Component component = LinkTarget::WholeValue, int previousValue = -1);

/// A trigger, the setting it drives, and what it does to it.
struct Link {
  LinkTrigger trigger;
  LinkTarget target;
  LinkAction action = LinkAction::Toggle;

  /// Returns the link as written in project files.
  QJsonObject toJson() const;

  /// Reads a link written by toJson(); returns false, with a reason, when it cannot.
  static bool fromJson(const QJsonObject& object, Link* link, QString* reason);
};

/**
 * The links of a project.
 *
 * A trigger drives one setting only, and a setting has at most one trigger of each kind for
 * each action: adding a link removes the links it would contradict. Links are not checked against the
 * project: a link whose element does not exist, or no longer exists, is kept and does
 * nothing until the element comes back (an undone deletion).
 */
class LinkTable : public QObject
{
  Q_OBJECT

public:
  /// Creates an empty table.
  explicit LinkTable(QObject* parent = nullptr);

  /// Returns the links, in the order they were added.
  const QList<Link>& links() const { return _links; }

  /// Returns the number of links.
  int count() const { return _links.size(); }

  /// Returns true when there is no link.
  bool isEmpty() const { return _links.isEmpty(); }

  /// Adds a link, first removing the link of the same trigger and the link of the same kind
  /// of trigger to the same target with the same action. Refused, returning false, when the
  /// trigger or the target is invalid, or the trigger cannot have the action.
  bool add(const Link& link);

  /// Removes the link at index; returns false when out of range.
  bool removeAt(int index);

  /// Removes the links of a kind of trigger to a target; returns false when there is none.
  bool remove(const LinkTarget& target, LinkTrigger::Kind kind);

  /// Changes the action of the link at index, removing the link of the same kind of trigger
  /// to the same target that already had this action; returns false when out of range or
  /// when its trigger cannot have the action.
  bool setAction(int index, LinkAction action);

  /// Removes every link.
  void clear();

  /// Returns the index of the link of a trigger, or -1.
  int indexOf(const LinkTrigger& trigger) const;

  /// Returns the index of the first link of a kind of trigger to a target, or -1.
  int indexOf(const LinkTarget& target, LinkTrigger::Kind kind) const;

  /// Returns the indexes of the links to a target, of any kind.
  QList<int> indexesOf(const LinkTarget& target) const;

  /// Returns the links as written in project files.
  QJsonArray toJson() const;

  /// Replaces the links by those of a project file. A link that cannot be read is skipped,
  /// and its reason, with its position, is appended to skipped.
  void fromJson(const QJsonArray& array, QStringList* skipped);

signals:
  /// A link was added, removed or changed.
  void changed();

private:
  /// Returns true when two links cannot be in the table together.
  static bool _contradicts(const Link& one, const Link& other);

  /// Removes the links that link contradicts, except the one at index kept.
  void _removeContradicted(const Link& link, int kept = -1);

  QList<Link> _links;
};

} // namespace mmp

#endif /* LINK_H_ */
