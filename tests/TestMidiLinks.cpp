/*
 * TestMidiLinks.cpp
 *
 * (c) 2026 MapMap contributors
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "TestMidiLinks.h"

#include "Link.h"
#include "Setting.h"

using namespace mmp;

namespace {

/// Returns a control change.
MidiMessage control(int number, int value, int channel = MidiMessage::FIRST_CHANNEL)
{
  MidiMessage message;
  message.kind = MidiMessage::ControlChange;
  message.channel = channel;
  message.number = number;
  message.value = value;
  return message;
}

/// Returns a note, pressed with a velocity, or released with 0.
MidiMessage note(int number, int velocity, int channel = MidiMessage::FIRST_CHANNEL)
{
  MidiMessage message = control(number, velocity, channel);
  message.kind = MidiMessage::Note;
  return message;
}

/// Returns a link of a trigger to a setting of layer 1.
Link linkOf(const LinkTrigger& trigger, const QString& path, LinkAction action)
{
  Link link;
  link.trigger = trigger;
  link.target = LinkTarget::of(LinkTarget::LayerElement, 1, path);
  link.action = action;
  return link;
}

} // namespace

void TestMidiLinks::triggerOfMessage()
{
  // The value does not matter: every position of a knob is the same trigger.
  QCOMPARE(LinkTrigger::forMidiMessage(control(21, 0)), LinkTrigger::forMidiMessage(control(21, 127)));
  QCOMPARE(LinkTrigger::forMidiMessage(note(60, 100)), LinkTrigger::forMidiMessage(note(60, 0)));
  // The kind, the channel and the number do.
  QVERIFY(LinkTrigger::forMidiMessage(control(21, 0)) != LinkTrigger::forMidiMessage(note(21, 0)));
  QVERIFY(LinkTrigger::forMidiMessage(control(21, 0)) != LinkTrigger::forMidiMessage(control(21, 0, 2)));
  QVERIFY(LinkTrigger::forMidiMessage(control(21, 0)) != LinkTrigger::forMidiMessage(control(22, 0)));
  // Never a key.
  QVERIFY(LinkTrigger::forMidiMessage(control(21, 0)) != LinkTrigger::forKey("M"));

  QVERIFY(LinkTrigger::forMidiMessage(control(21, 0)).isMidiControl());
  QVERIFY(!LinkTrigger::forMidiMessage(note(60, 100)).isMidiControl());
  QVERIFY(!LinkTrigger::forKey("M").isMidiControl());
}

void TestMidiLinks::showsTriggers()
{
  const LinkTrigger knob = LinkTrigger::forMidi(MidiMessage::ControlChange, 1, 21);
  QCOMPARE(knob.text(), QString("Control 21, channel 1"));
  QCOMPARE(knob.shortText(), QString("CC 21"));
  QCOMPARE(knob.kindText(), QString("MIDI"));
  const LinkTrigger pad = LinkTrigger::forMidi(MidiMessage::Note, 10, 36);
  QCOMPARE(pad.text(), QString("Note C2 (36), channel 10"));
  QCOMPARE(pad.shortText(), QString("C2 ch 10"));
  QCOMPARE(LinkTrigger::forKey("M").shortText(), QString("M"));
}

void TestMidiLinks::writesAndReadsTriggers()
{
  const LinkTrigger knob = LinkTrigger::forMidi(MidiMessage::ControlChange, 2, 7);
  const QJsonObject json = knob.toJson();
  QCOMPARE(json["kind"].toString(), QString("midi"));
  QCOMPARE(json["message"].toString(), QString("control"));
  QCOMPARE(json["channel"].toInt(), 2);
  QCOMPARE(json["number"].toInt(), 7);
  QCOMPARE(LinkTrigger::fromJson(json), knob);

  const LinkTrigger pad = LinkTrigger::forMidi(MidiMessage::Note, 1, 60);
  QCOMPARE(pad.toJson()["message"].toString(), QString("note"));
  QCOMPARE(LinkTrigger::fromJson(pad.toJson()), pad);

  // A link of a control keeps its action, Follow.
  const Link link = linkOf(knob, "opacity", LinkAction::Follow);
  QCOMPARE(link.toJson()["action"].toString(), QString("follow"));
  Link read;
  QString reason;
  QVERIFY2(Link::fromJson(link.toJson(), &read, &reason), qPrintable(reason));
  QCOMPARE(read.trigger, knob);
  QVERIFY(read.action == LinkAction::Follow);
}

void TestMidiLinks::refusesInvalidTriggers()
{
  QVERIFY(LinkTrigger::forMidi(MidiMessage::ControlChange, 1, 0).isValid());
  QVERIFY(LinkTrigger::forMidi(MidiMessage::Note, 16, 127).isValid());
  QVERIFY(!LinkTrigger::forMidi(MidiMessage::ControlChange, 0, 21).isValid());
  QVERIFY(!LinkTrigger::forMidi(MidiMessage::ControlChange, 17, 21).isValid());
  QVERIFY(!LinkTrigger::forMidi(MidiMessage::Note, 1, 128).isValid());
  QVERIFY(!LinkTrigger::forMidi(MidiMessage::Note, 1, -1).isValid());

  // Written by hand or by a later version: an unknown message, a number given as text, a
  // missing channel.
  const QList<QJsonObject> objects = {
    QJsonObject{ { "kind", "midi" }, { "message", "pitch_bend" }, { "channel", 1 }, { "number", 0 } },
    QJsonObject{ { "kind", "midi" }, { "message", "control" }, { "channel", 1 }, { "number", "21" } },
    QJsonObject{ { "kind", "midi" }, { "message", "note" }, { "number", 60 } },
  };
  for (const QJsonObject& object : objects)
    QVERIFY2(!LinkTrigger::fromJson(object).isValid(), qPrintable(QJsonDocument(object).toJson()));
}

void TestMidiLinks::followNeedsControl()
{
  const LinkTrigger knob = LinkTrigger::forMidi(MidiMessage::ControlChange, 1, 21);
  const LinkTrigger pad = LinkTrigger::forMidi(MidiMessage::Note, 1, 36);
  const LinkTrigger key = LinkTrigger::forKey("M");
  QVERIFY(canTriggerAction(knob, LinkAction::Follow));
  QVERIFY(!canTriggerAction(pad, LinkAction::Follow));
  QVERIFY(!canTriggerAction(key, LinkAction::Follow));
  for (const LinkTrigger& trigger : { knob, pad, key }) {
    for (LinkAction action : { LinkAction::Toggle, LinkAction::SwitchOn, LinkAction::SwitchOff })
      QVERIFY(canTriggerAction(trigger, action));
  }

  // A control learned follows; a note or a key toggles.
  QVERIFY(defaultLinkAction(knob) == LinkAction::Follow);
  QVERIFY(defaultLinkAction(pad) == LinkAction::Toggle);
  QVERIFY(defaultLinkAction(key) == LinkAction::Toggle);

  // The table refuses Follow for a key, when added or changed.
  LinkTable table;
  QVERIFY(!table.add(linkOf(key, "opacity", LinkAction::Follow)));
  QVERIFY(table.add(linkOf(pad, "opacity", LinkAction::Toggle)));
  QVERIFY(!table.setAction(0, LinkAction::Follow));
  QVERIFY(table.links().first().action == LinkAction::Toggle);

  // A file that gives Follow to a key: the link cannot be read.
  Link read;
  QString reason;
  QVERIFY(!Link::fromJson(linkOf(key, "opacity", LinkAction::Follow).toJson(), &read, &reason));
  QVERIFY(reason.contains("follow"));
}

void TestMidiLinks::controlFollowsOnNumber()
{
  SettingGroup root;
  Setting* opacity = root.addSetting(SettingInfo::number("opacity", "Opacity").bounds(0.0, 1.0).defaultValue(0.3));
  QVERIFY(applyMidiLink(opacity, LinkAction::Follow, control(21, 127)));
  QCOMPARE(opacity->value().toDouble(), 1.0);
  QVERIFY(applyMidiLink(opacity, LinkAction::Follow, control(21, 0)));
  QCOMPARE(opacity->value().toDouble(), 0.0);
  QVERIFY(applyMidiLink(opacity, LinkAction::Follow, control(21, 64)));
  QCOMPARE(opacity->value().toDouble(), 64.0 / 127.0);

  // Bounds other than 0 and 1.
  Setting* angle = root.addSetting(SettingInfo::number("angle", "Angle").bounds(-180.0, 180.0));
  QVERIFY(applyMidiLink(angle, LinkAction::Follow, control(1, 127)));
  QCOMPARE(angle->value().toDouble(), 180.0);
  QVERIFY(applyMidiLink(angle, LinkAction::Follow, control(1, 0)));
  QCOMPARE(angle->value().toDouble(), -180.0);

  // A note gives no position: Follow does nothing with it.
  QVERIFY(!applyMidiLink(opacity, LinkAction::Follow, note(60, 127)));
  QCOMPARE(opacity->value().toDouble(), 64.0 / 127.0);

  // A setting without a position between 0 and 1 is not written.
  Setting* rate = root.addSetting(SettingInfo::number("rate", "Rate"));
  QVERIFY(!applyMidiLink(rate, LinkAction::Follow, control(21, 64)));
  QVERIFY(!applyMidiLink(nullptr, LinkAction::Follow, control(21, 64)));
}

void TestMidiLinks::controlFollowsOnBooleanFrom64()
{
  SettingGroup root;
  Setting* visible = root.addSetting(SettingInfo::boolean("visible", "Visible").defaultValue(true));
  applyMidiLink(visible, LinkAction::Follow, control(21, 63));
  QCOMPARE(visible->value().toBool(), false);
  applyMidiLink(visible, LinkAction::Follow, control(21, 64));
  QCOMPARE(visible->value().toBool(), true);
  applyMidiLink(visible, LinkAction::Follow, control(21, 0));
  QCOMPARE(visible->value().toBool(), false);
  applyMidiLink(visible, LinkAction::Follow, control(21, 127));
  QCOMPARE(visible->value().toBool(), true);
}

void TestMidiLinks::controlFollowsOnChoice()
{
  SettingGroup root;
  Setting* mode = root.addSetting(SettingInfo::choice("mode", "Mode",
                                  { { "a", "A" }, { "b", "B" }, { "c", "C" } }).defaultValue("b"));
  applyMidiLink(mode, LinkAction::Follow, control(21, 0));
  QCOMPARE(mode->value().toString(), QString("a"));
  applyMidiLink(mode, LinkAction::Follow, control(21, 64));
  QCOMPARE(mode->value().toString(), QString("b"));
  applyMidiLink(mode, LinkAction::Follow, control(21, 127));
  QCOMPARE(mode->value().toString(), QString("c"));
}

void TestMidiLinks::noteActsWhenPressed()
{
  SettingGroup root;
  Setting* visible = root.addSetting(SettingInfo::boolean("visible", "Visible").defaultValue(true));
  // Pressed: toggles. Released: nothing.
  QVERIFY(applyMidiLink(visible, LinkAction::Toggle, note(36, 100)));
  QCOMPARE(visible->value().toBool(), false);
  QVERIFY(!applyMidiLink(visible, LinkAction::Toggle, note(36, 0)));
  QCOMPARE(visible->value().toBool(), false);
  QVERIFY(applyMidiLink(visible, LinkAction::Toggle, note(36, 1)));
  QCOMPARE(visible->value().toBool(), true);

  // A pad that only hides keeps hiding.
  for (int i = 0; i < 2; ++i) {
    applyMidiLink(visible, LinkAction::SwitchOff, note(37, 100));
    QCOMPARE(visible->value().toBool(), false);
  }
  applyMidiLink(visible, LinkAction::SwitchOn, note(38, 100));
  QCOMPARE(visible->value().toBool(), true);

  // On a menu, the next option.
  Setting* mode = root.addSetting(SettingInfo::choice("mode", "Mode",
                                  { { "a", "A" }, { "b", "B" } }).defaultValue("a"));
  applyMidiLink(mode, LinkAction::Toggle, note(36, 100));
  QCOMPARE(mode->value().toString(), QString("b"));
}

void TestMidiLinks::controlActsAsButton()
{
  // A button that sends a control change, 127 pressed and 0 released, with the action Toggle.
  SettingGroup root;
  Setting* visible = root.addSetting(SettingInfo::boolean("visible", "Visible").defaultValue(true));
  QVERIFY(applyMidiLink(visible, LinkAction::Toggle, control(64, 127)));
  QCOMPARE(visible->value().toBool(), false);
  QVERIFY(!applyMidiLink(visible, LinkAction::Toggle, control(64, 0)));
  QCOMPARE(visible->value().toBool(), false);
  QVERIFY(applyMidiLink(visible, LinkAction::Toggle, control(64, 127)));
  QCOMPARE(visible->value().toBool(), true);
  // From 64.
  QVERIFY(!applyMidiLink(visible, LinkAction::SwitchOff, control(64, 63)));
  QCOMPARE(visible->value().toBool(), true);
  QVERIFY(applyMidiLink(visible, LinkAction::SwitchOff, control(64, 64)));
  QCOMPARE(visible->value().toBool(), false);
}

void TestMidiLinks::keyAndMidiDriveSameSetting()
{
  LinkTable table;
  const LinkTrigger knob = LinkTrigger::forMidi(MidiMessage::ControlChange, 1, 21);
  const LinkTrigger pad = LinkTrigger::forMidi(MidiMessage::Note, 1, 36);
  QVERIFY(table.add(linkOf(LinkTrigger::forKey("M"), "opacity", LinkAction::Toggle)));
  QVERIFY(table.add(linkOf(knob, "opacity", LinkAction::Follow)));
  QVERIFY(table.add(linkOf(pad, "opacity", LinkAction::Toggle)));
  QCOMPARE(table.count(), 3);
  const LinkTarget opacity = LinkTarget::of(LinkTarget::LayerElement, 1, "opacity");
  QCOMPARE(table.indexesOf(opacity).size(), 3);

  // A second pad that toggles replaces the first one: one MIDI trigger per action.
  QVERIFY(table.add(linkOf(LinkTrigger::forMidi(MidiMessage::Note, 1, 37), "opacity", LinkAction::Toggle)));
  QCOMPARE(table.count(), 3);
  QCOMPARE(table.indexOf(pad), -1);

  // Removing the MIDI links keeps the key.
  QVERIFY(table.remove(opacity, LinkTrigger::Midi));
  QCOMPARE(table.count(), 1);
  QCOMPARE(table.links().first().trigger, LinkTrigger::forKey("M"));
}

void TestMidiLinks::controlDrivesOneSetting()
{
  // Learning a knob for another setting moves it there.
  LinkTable table;
  const LinkTrigger knob = LinkTrigger::forMidi(MidiMessage::ControlChange, 1, 21);
  QVERIFY(table.add(linkOf(knob, "opacity", LinkAction::Follow)));
  QVERIFY(table.add(linkOf(knob, "visible", LinkAction::Follow)));
  QCOMPARE(table.count(), 1);
  QCOMPARE(table.links().first().target.path, QString("visible"));
  // The same number on another channel is another knob.
  QVERIFY(table.add(linkOf(LinkTrigger::forMidi(MidiMessage::ControlChange, 2, 21), "opacity", LinkAction::Follow)));
  QCOMPARE(table.count(), 2);
}
