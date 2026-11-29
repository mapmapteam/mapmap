/*
 * Link.cpp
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

#include "Link.h"

#include <QKeySequence>

#include "Setting.h"

namespace mmp {

namespace {

// Keys of the links in project files.
const QString TRIGGER_KEY = QStringLiteral("trigger");
const QString TARGET_KEY = QStringLiteral("target");
const QString ACTION_KEY = QStringLiteral("action");
const QString KIND_KEY = QStringLiteral("kind");
const QString KEY_KEY = QStringLiteral("key");
const QString ELEMENT_KEY = QStringLiteral("element");
const QString ID_KEY = QStringLiteral("id");
const QString SETTING_KEY = QStringLiteral("setting");
const QString MESSAGE_KEY = QStringLiteral("message");
const QString CHANNEL_KEY = QStringLiteral("channel");
const QString NUMBER_KEY = QStringLiteral("number");

// Values of the links in project files.
const QString KEY_KIND = QStringLiteral("key");
const QString MIDI_KIND = QStringLiteral("midi");
const QString CONTROL_MESSAGE = QStringLiteral("control");
const QString NOTE_MESSAGE = QStringLiteral("note");
const QString SOURCE_ELEMENT = QStringLiteral("source");
const QString LAYER_ELEMENT = QStringLiteral("layer");
const QString TOGGLE_ACTION = QStringLiteral("toggle");
const QString ON_ACTION = QStringLiteral("on");
const QString OFF_ACTION = QStringLiteral("off");
const QString FOLLOW_ACTION = QStringLiteral("follow");

/// Position of the minimum of a setting, between 0 and 1.
const double MINIMUM_POSITION = 0.0;

/// Position of the maximum of a setting, between 0 and 1.
const double MAXIMUM_POSITION = 1.0;

/// Position from which Toggle sends a number back to its minimum.
const double MIDDLE_POSITION = 0.5;

/// Returns the key in the portable text of QKeySequence, as kept by LinkTrigger.
QString portableKey(const QString& key)
{
  return QKeySequence::fromString(key, QKeySequence::PortableText).toString(QKeySequence::PortableText);
}

} // namespace

// ---------------------------------------------------------------------------------------------
// LinkTrigger

LinkTrigger LinkTrigger::forKey(const QString& key)
{
  LinkTrigger trigger;
  trigger.kind = Key;
  trigger.key = portableKey(key);
  return trigger;
}

LinkTrigger LinkTrigger::forMidi(MidiMessage::Kind midiKind, int channel, int number)
{
  LinkTrigger trigger;
  trigger.kind = Midi;
  trigger.midiKind = midiKind;
  trigger.channel = channel;
  trigger.number = number;
  return trigger;
}

LinkTrigger LinkTrigger::forMidiMessage(const MidiMessage& message)
{
  return forMidi(message.kind, message.channel, message.number);
}

bool LinkTrigger::isValid() const
{
  switch (kind) {
  case Key:
    return !key.isEmpty() && QKeySequence::fromString(key, QKeySequence::PortableText).count() == 1;
  case Midi:
    return channel >= MidiMessage::FIRST_CHANNEL && channel <= MidiMessage::LAST_CHANNEL
        && number >= 0 && number <= MidiMessage::MAXIMUM_DATA;
  }
  return false;
}

QString LinkTrigger::text() const
{
  switch (kind) {
  case Key:
    return QKeySequence::fromString(key, QKeySequence::PortableText).toString(QKeySequence::NativeText);
  case Midi:
    return midiSourceText(midiKind, channel, number);
  }
  return QString();
}

QString LinkTrigger::shortText() const
{
  if (kind != Midi)
    return text();
  const QString name = midiKind == MidiMessage::Note ? midiNoteName(number)
                                                     : QObject::tr("CC %1").arg(number);
  if (channel == MidiMessage::FIRST_CHANNEL)
    return name;
  return QObject::tr("%1 ch %2").arg(name).arg(channel);
}

QString LinkTrigger::kindText() const
{
  switch (kind) {
  case Key:
    return QObject::tr("Keyboard");
  case Midi:
    return QObject::tr("MIDI");
  }
  return QString();
}

QJsonObject LinkTrigger::toJson() const
{
  QJsonObject object;
  switch (kind) {
  case Key:
    object[KIND_KEY] = KEY_KIND;
    object[KEY_KEY] = key;
    break;
  case Midi:
    object[KIND_KEY] = MIDI_KIND;
    object[MESSAGE_KEY] = midiKind == MidiMessage::Note ? NOTE_MESSAGE : CONTROL_MESSAGE;
    object[CHANNEL_KEY] = channel;
    object[NUMBER_KEY] = number;
    break;
  }
  return object;
}

LinkTrigger LinkTrigger::fromJson(const QJsonObject& object)
{
  LinkTrigger trigger;
  const QString kind = object.value(KIND_KEY).toString();
  if (kind == KEY_KIND)
    return forKey(object.value(KEY_KEY).toString());
  if (kind == MIDI_KIND) {
    const QString message = object.value(MESSAGE_KEY).toString();
    // A channel or a number that is not a whole number gives an invalid trigger.
    const int channel = object.value(CHANNEL_KEY).isDouble() ? object.value(CHANNEL_KEY).toInt(-1) : -1;
    const int number = object.value(NUMBER_KEY).isDouble() ? object.value(NUMBER_KEY).toInt(-1) : -1;
    if (message == CONTROL_MESSAGE)
      return forMidi(MidiMessage::ControlChange, channel, number);
    if (message == NOTE_MESSAGE)
      return forMidi(MidiMessage::Note, channel, number);
    trigger.kind = Midi;
    return trigger;
  }
  trigger.key.clear();
  return trigger;
}

bool LinkTrigger::operator==(const LinkTrigger& other) const
{
  if (kind != other.kind)
    return false;
  switch (kind) {
  case Key:
    return key == other.key;
  case Midi:
    return midiKind == other.midiKind && channel == other.channel && number == other.number;
  }
  return false;
}

// ---------------------------------------------------------------------------------------------
// LinkTarget

LinkTarget LinkTarget::of(ElementKind element, uid id, const QString& path)
{
  LinkTarget target;
  target.element = element;
  target.id = id;
  target.path = path;
  return target;
}

bool LinkTarget::isValid() const
{
  return id > NULL_UID && !path.isEmpty();
}

QJsonObject LinkTarget::toJson() const
{
  QJsonObject object;
  object[ELEMENT_KEY] = element == SourceElement ? SOURCE_ELEMENT : LAYER_ELEMENT;
  object[ID_KEY] = id;
  object[SETTING_KEY] = path;
  return object;
}

LinkTarget LinkTarget::fromJson(const QJsonObject& object)
{
  LinkTarget target;
  const QString element = object.value(ELEMENT_KEY).toString();
  if (element == SOURCE_ELEMENT)
    target.element = SourceElement;
  else if (element == LAYER_ELEMENT)
    target.element = LayerElement;
  else
    return LinkTarget();
  target.id = object.value(ID_KEY).toInt(NULL_UID);
  target.path = object.value(SETTING_KEY).toString();
  return target;
}

QString LinkTarget::describe() const
{
  return QStringLiteral("%1 %2, %3")
      .arg(element == SourceElement ? SOURCE_ELEMENT : LAYER_ELEMENT)
      .arg(id)
      .arg(path);
}

bool LinkTarget::operator==(const LinkTarget& other) const
{
  return element == other.element && id == other.id && path == other.path;
}

// ---------------------------------------------------------------------------------------------
// Actions

QString linkActionName(LinkAction action)
{
  switch (action) {
  case LinkAction::Toggle:    return TOGGLE_ACTION;
  case LinkAction::SwitchOn:  return ON_ACTION;
  case LinkAction::SwitchOff: return OFF_ACTION;
  case LinkAction::Follow:    return FOLLOW_ACTION;
  }
  return TOGGLE_ACTION;
}

bool linkActionFromName(const QString& name, LinkAction* action)
{
  if (name == TOGGLE_ACTION)
    *action = LinkAction::Toggle;
  else if (name == ON_ACTION)
    *action = LinkAction::SwitchOn;
  else if (name == OFF_ACTION)
    *action = LinkAction::SwitchOff;
  else if (name == FOLLOW_ACTION)
    *action = LinkAction::Follow;
  else
    return false;
  return true;
}

QString linkActionText(LinkAction action, const Setting* setting)
{
  if (action == LinkAction::Follow)
    return QObject::tr("Follow the control");
  const SettingInfo::Type type = setting ? setting->info().type() : SettingInfo::Boolean;
  switch (type) {
  case SettingInfo::Boolean:
    switch (action) {
    case LinkAction::Toggle:    return QObject::tr("Toggle");
    case LinkAction::SwitchOn:  return QObject::tr("Turn on");
    case LinkAction::SwitchOff: return QObject::tr("Turn off");
    case LinkAction::Follow:    break;
    }
    break;
  case SettingInfo::Choice:
    switch (action) {
    case LinkAction::Toggle:    return QObject::tr("Next option");
    case LinkAction::SwitchOn:  return QObject::tr("Last option");
    case LinkAction::SwitchOff: return QObject::tr("First option");
    case LinkAction::Follow:    break;
    }
    break;
  default:
    switch (action) {
    case LinkAction::Toggle:    return QObject::tr("Minimum or maximum");
    case LinkAction::SwitchOn:  return QObject::tr("Set to maximum");
    case LinkAction::SwitchOff: return QObject::tr("Set to minimum");
    case LinkAction::Follow:    break;
    }
    break;
  }
  return QString();
}

bool canBeLinked(const Setting* setting)
{
  return setting && setting->hasNormalized() && !setting->info().isReadOnly();
}

bool canTriggerAction(const LinkTrigger& trigger, LinkAction action)
{
  return action != LinkAction::Follow || trigger.isMidiControl();
}

LinkAction defaultLinkAction(const LinkTrigger& trigger)
{
  return trigger.isMidiControl() ? LinkAction::Follow : LinkAction::Toggle;
}

bool applyLinkAction(Setting* setting, LinkAction action)
{
  if (!canBeLinked(setting))
    return false;

  switch (action) {
  case LinkAction::SwitchOn:
    return setting->setNormalized(MAXIMUM_POSITION);
  case LinkAction::SwitchOff:
    return setting->setNormalized(MINIMUM_POSITION);
  case LinkAction::Follow:
    return false;
  case LinkAction::Toggle:
    break;
  }

  const SettingInfo& info = setting->info();
  if (info.type() == SettingInfo::Boolean)
    return setting->setValue(!setting->value().toBool());

  if (info.type() == SettingInfo::Choice) {
    // The next option, back to the first after the last; an unknown id goes to the first.
    const QList<SettingOption> options = info.options();
    const QString current = setting->value().toString();
    int index = -1;
    for (int i = 0; i < options.size(); ++i) {
      if (options.at(i).id == current)
        index = i;
    }
    return setting->setValue(options.at((index + 1) % options.size()).id);
  }

  // A number goes to the other end.
  return setting->setNormalized(setting->normalized() < MIDDLE_POSITION ? MAXIMUM_POSITION
                                                                         : MINIMUM_POSITION);
}

bool applyMidiLink(Setting* setting, LinkAction action, const MidiMessage& message)
{
  if (!canBeLinked(setting))
    return false;
  if (action == LinkAction::Follow) {
    if (message.kind != MidiMessage::ControlChange)
      return false;
    // A Boolean is on from position 0.5, which is 64 of 127.
    return setting->setNormalized(message.position());
  }
  const bool pressed = message.kind == MidiMessage::Note ? message.isNoteOn()
                                                          : message.value >= MidiMessage::ON_THRESHOLD;
  if (!pressed)
    return false;
  return applyLinkAction(setting, action);
}

// ---------------------------------------------------------------------------------------------
// Link

QJsonObject Link::toJson() const
{
  QJsonObject object;
  object[TRIGGER_KEY] = trigger.toJson();
  object[TARGET_KEY] = target.toJson();
  object[ACTION_KEY] = linkActionName(action);
  return object;
}

bool Link::fromJson(const QJsonObject& object, Link* link, QString* reason)
{
  Link read;
  read.trigger = LinkTrigger::fromJson(object.value(TRIGGER_KEY).toObject());
  if (!read.trigger.isValid()) {
    *reason = QStringLiteral("its trigger cannot be read");
    return false;
  }
  read.target = LinkTarget::fromJson(object.value(TARGET_KEY).toObject());
  if (!read.target.isValid()) {
    *reason = QStringLiteral("its target cannot be read");
    return false;
  }
  // Without an action, a link toggles.
  if (object.contains(ACTION_KEY) && !linkActionFromName(object.value(ACTION_KEY).toString(), &read.action)) {
    *reason = QStringLiteral("its action %1 is unknown").arg(object.value(ACTION_KEY).toString());
    return false;
  }
  if (!canTriggerAction(read.trigger, read.action)) {
    *reason = QStringLiteral("its action %1 needs a MIDI control").arg(linkActionName(read.action));
    return false;
  }
  *link = read;
  return true;
}

// ---------------------------------------------------------------------------------------------
// LinkTable

LinkTable::LinkTable(QObject* parent)
  : QObject(parent)
{
}

bool LinkTable::_contradicts(const Link& one, const Link& other)
{
  // A trigger drives one setting, and a setting has one trigger of each kind for each action.
  return one.trigger == other.trigger
      || (one.target == other.target && one.trigger.kind == other.trigger.kind && one.action == other.action);
}

void LinkTable::_removeContradicted(const Link& link, int kept)
{
  for (int i = _links.size() - 1; i >= 0; --i) {
    if (i != kept && _contradicts(_links.at(i), link))
      _links.removeAt(i);
  }
}

bool LinkTable::add(const Link& link)
{
  if (!link.trigger.isValid() || !link.target.isValid() || !canTriggerAction(link.trigger, link.action))
    return false;
  _removeContradicted(link);
  _links.append(link);
  emit changed();
  return true;
}

bool LinkTable::removeAt(int index)
{
  if (index < 0 || index >= _links.size())
    return false;
  _links.removeAt(index);
  emit changed();
  return true;
}

bool LinkTable::remove(const LinkTarget& target, LinkTrigger::Kind kind)
{
  bool removed = false;
  for (int i = _links.size() - 1; i >= 0; --i) {
    if (_links.at(i).target == target && _links.at(i).trigger.kind == kind) {
      _links.removeAt(i);
      removed = true;
    }
  }
  if (removed)
    emit changed();
  return removed;
}

bool LinkTable::setAction(int index, LinkAction action)
{
  if (index < 0 || index >= _links.size() || !canTriggerAction(_links.at(index).trigger, action))
    return false;
  if (_links.at(index).action != action) {
    Link changedLink = _links.at(index);
    changedLink.action = action;
    _links[index] = changedLink;
    _removeContradicted(changedLink, index);
    emit changed();
  }
  return true;
}

void LinkTable::clear()
{
  if (_links.isEmpty())
    return;
  _links.clear();
  emit changed();
}

int LinkTable::indexOf(const LinkTrigger& trigger) const
{
  for (int i = 0; i < _links.size(); ++i) {
    if (_links.at(i).trigger == trigger)
      return i;
  }
  return -1;
}

int LinkTable::indexOf(const LinkTarget& target, LinkTrigger::Kind kind) const
{
  for (int i = 0; i < _links.size(); ++i) {
    if (_links.at(i).target == target && _links.at(i).trigger.kind == kind)
      return i;
  }
  return -1;
}

QList<int> LinkTable::indexesOf(const LinkTarget& target) const
{
  QList<int> indexes;
  for (int i = 0; i < _links.size(); ++i) {
    if (_links.at(i).target == target)
      indexes << i;
  }
  return indexes;
}

QJsonArray LinkTable::toJson() const
{
  QJsonArray array;
  for (const Link& link : _links)
    array.append(link.toJson());
  return array;
}

void LinkTable::fromJson(const QJsonArray& array, QStringList* skipped)
{
  _links.clear();
  for (qsizetype i = 0; i < array.size(); ++i) {
    Link link;
    QString reason;
    if (!Link::fromJson(array.at(i).toObject(), &link, &reason)) {
      skipped->append(QStringLiteral("links[%1]: %2").arg(i).arg(reason));
      continue;
    }
    // A later link contradicting an earlier one replaces it, as when learning.
    _removeContradicted(link);
    _links.append(link);
  }
  emit changed();
}

} // namespace mmp
