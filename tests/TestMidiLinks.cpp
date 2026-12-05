/*
 * TestMidiLinks.cpp
 *
 * (c) 2026 Alexandre Quessy
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "TestMidiLinks.h"

#include "LearnMode.h"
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

void TestMidiLinks::stepsMoveNumber()
{
  SettingGroup root;
  Setting* opacity = root.addSetting(SettingInfo::number("opacity", "Opacity").bounds(0.0, 1.0).defaultValue(0.5));
  // A hundredth of the range.
  QVERIFY(applyLinkAction(opacity, LinkAction::StepUp));
  QCOMPARE(opacity->value().toDouble(), 0.51);
  QVERIFY(applyLinkAction(opacity, LinkAction::StepDown));
  QVERIFY(applyLinkAction(opacity, LinkAction::StepDown));
  QCOMPARE(opacity->value().toDouble(), 0.49);
  // Kept within the bounds.
  opacity->setValue(1.0);
  applyLinkAction(opacity, LinkAction::StepUp);
  QCOMPARE(opacity->value().toDouble(), 1.0);

  // A whole number with few values moves by one.
  Setting* count = root.addSetting(SettingInfo::integer("count", "Count").bounds(0, 3).defaultValue(1));
  QVERIFY(applyLinkAction(count, LinkAction::StepUp));
  QCOMPARE(count->value().toInt(), 2);

  // A switch or a menu does not move by steps.
  Setting* visible = root.addSetting(SettingInfo::boolean("visible", "Visible"));
  QVERIFY(!canTargetAction(visible, LinkTarget::WholeValue, LinkAction::StepUp));
  QVERIFY(!applyLinkAction(visible, LinkAction::StepUp));
}

void TestMidiLinks::stepsMovePointCoordinate()
{
  SettingGroup root;
  Setting* vertex = root.addSetting(SettingInfo::point("vertex", "Point").defaultValue(QPointF(10, 20)));
  QVERIFY(applyLinkAction(vertex, LinkAction::StepUp, LinkTarget::XCoordinate));
  QCOMPARE(vertex->value().toPointF(), QPointF(11, 20));
  QVERIFY(applyLinkAction(vertex, LinkAction::StepDown, LinkTarget::YCoordinate));
  QCOMPARE(vertex->value().toPointF(), QPointF(11, 19));
  // A note pressed moves it a pixel, released does nothing.
  QVERIFY(applyMidiLink(vertex, LinkAction::StepDown, note(36, 100), LinkTarget::XCoordinate));
  QVERIFY(!applyMidiLink(vertex, LinkAction::StepDown, note(36, 0), LinkTarget::XCoordinate));
  QCOMPARE(vertex->value().toPointF(), QPointF(10, 19));
}

void TestMidiLinks::coordinateOnlyMovesBySteps()
{
  SettingGroup root;
  Setting* vertex = root.addSetting(SettingInfo::point("vertex", "Point"));
  Setting* fixed = root.addSetting(SettingInfo::point("fixed", "Fixed").readOnly());
  // A point has no position between 0 and 1: only its coordinates are linked.
  QVERIFY(!canBeLinked(vertex));
  QVERIFY(!canLinkComponent(vertex, LinkTarget::WholeValue));
  QVERIFY(canLinkComponent(vertex, LinkTarget::XCoordinate));
  QVERIFY(canLinkComponent(vertex, LinkTarget::YCoordinate));
  QVERIFY(!canLinkComponent(fixed, LinkTarget::XCoordinate));
  for (LinkAction action : { LinkAction::Toggle, LinkAction::SwitchOn, LinkAction::SwitchOff, LinkAction::Follow })
    QVERIFY(!canTargetAction(vertex, LinkTarget::XCoordinate, action));
  for (LinkAction action : { LinkAction::StepUp, LinkAction::StepDown, LinkAction::Relative })
    QVERIFY(canTargetAction(vertex, LinkTarget::YCoordinate, action));
  QVERIFY(!applyLinkAction(vertex, LinkAction::Toggle, LinkTarget::XCoordinate));

  // A number has no coordinates.
  Setting* opacity = root.addSetting(SettingInfo::number("opacity", "Opacity").bounds(0.0, 1.0));
  QVERIFY(!canLinkComponent(opacity, LinkTarget::XCoordinate));

  // Relative, like Follow, needs a MIDI control.
  QVERIFY(canTriggerAction(LinkTrigger::forMidi(MidiMessage::ControlChange, 1, 21), LinkAction::Relative));
  QVERIFY(!canTriggerAction(LinkTrigger::forMidi(MidiMessage::Note, 1, 36), LinkAction::Relative));
  QVERIFY(!canTriggerAction(LinkTrigger::forKey("L"), LinkAction::Relative));
  QVERIFY(canTriggerAction(LinkTrigger::forKey("L"), LinkAction::StepUp));
}

void TestMidiLinks::relativeFollowsTurns()
{
  SettingGroup root;
  Setting* vertex = root.addSetting(SettingInfo::point("vertex", "Point").defaultValue(QPointF(100, 100)));
  // The first message of a control gives no turn.
  QVERIFY(!applyMidiLink(vertex, LinkAction::Relative, control(21, 60), LinkTarget::XCoordinate, -1));
  QCOMPARE(vertex->value().toPointF(), QPointF(100, 100));
  // Turned three steps up, then five down, wherever the knob is.
  QVERIFY(applyMidiLink(vertex, LinkAction::Relative, control(21, 63), LinkTarget::XCoordinate, 60));
  QCOMPARE(vertex->value().toPointF(), QPointF(103, 100));
  QVERIFY(applyMidiLink(vertex, LinkAction::Relative, control(21, 58), LinkTarget::XCoordinate, 63));
  QCOMPARE(vertex->value().toPointF(), QPointF(98, 100));
  // The same value: nothing moves.
  QVERIFY(!applyMidiLink(vertex, LinkAction::Relative, control(21, 58), LinkTarget::XCoordinate, 58));
  // A note has no turns.
  QVERIFY(!applyMidiLink(vertex, LinkAction::Relative, note(21, 100), LinkTarget::XCoordinate, 50));
  // A control turned up moves the vertex up, though y grows downward on the screen, as the
  // knob is learned for "Move up".
  QVERIFY(applyMidiLink(vertex, LinkAction::Relative, control(22, 64), LinkTarget::YCoordinate, 60));
  QCOMPARE(vertex->value().toPointF(), QPointF(98, 96));
  QVERIFY(applyMidiLink(vertex, LinkAction::Relative, control(22, 62), LinkTarget::YCoordinate, 64));
  QCOMPARE(vertex->value().toPointF(), QPointF(98, 98));

  // On a number, a step is a hundredth of its range.
  Setting* opacity = root.addSetting(SettingInfo::number("opacity", "Opacity").bounds(0.0, 1.0).defaultValue(0.5));
  QVERIFY(applyMidiLink(opacity, LinkAction::Relative, control(7, 74), LinkTarget::WholeValue, 64));
  QCOMPARE(opacity->value().toDouble(), 0.6);
}

void TestMidiLinks::writesAndReadsCoordinates()
{
  const LinkTarget x = LinkTarget::of(LinkTarget::LayerElement, 3, "output/vertices/2", LinkTarget::XCoordinate);
  QCOMPARE(x.toJson()["component"].toString(), QString("x"));
  QCOMPARE(LinkTarget::fromJson(x.toJson()), x);
  const LinkTarget y = x.withComponent(LinkTarget::YCoordinate);
  QCOMPARE(y.toJson()["component"].toString(), QString("y"));
  QCOMPARE(LinkTarget::fromJson(y.toJson()), y);
  QVERIFY(x != y);
  // The whole value is written without a component, as before.
  QVERIFY(!x.withComponent(LinkTarget::WholeValue).toJson().contains("component"));
  // An unknown component: the target cannot be read.
  QJsonObject z = x.toJson();
  z["component"] = "z";
  QVERIFY(!LinkTarget::fromJson(z).isValid());
  QCOMPARE(x.describe(), QString("layer 3, output/vertices/2, x"));

  // The actions of steps.
  for (LinkAction action : { LinkAction::StepUp, LinkAction::StepDown, LinkAction::Relative }) {
    LinkAction read;
    QVERIFY(linkActionFromName(linkActionName(action), &read));
    QVERIFY(read == action);
  }
  QCOMPARE(linkActionName(LinkAction::StepUp), QString("increase"));
  QCOMPARE(linkActionName(LinkAction::StepDown), QString("decrease"));
  QCOMPARE(linkActionName(LinkAction::Relative), QString("relative"));
}

void TestMidiLinks::namesCoordinates()
{
  SettingGroup root;
  Setting* vertex = root.addSetting(SettingInfo::point("vertex", "Point"));
  const LinkTarget x = LinkTarget::of(LinkTarget::LayerElement, 3, "output/vertices/2", LinkTarget::XCoordinate);
  QCOMPARE(linkSettingLabel(x, vertex), QString("Point 3, x"));
  QCOMPARE(linkSettingLabel(x.withComponent(LinkTarget::YCoordinate), vertex), QString("Point 3, y"));
  QCOMPARE(linkActionText(LinkAction::StepUp, vertex, LinkTarget::XCoordinate), QString("Move right"));
  QCOMPARE(linkActionText(LinkAction::StepDown, vertex, LinkTarget::XCoordinate), QString("Move left"));
  QCOMPARE(linkActionText(LinkAction::StepDown, vertex, LinkTarget::YCoordinate), QString("Move up"));
  QCOMPARE(linkActionText(LinkAction::StepUp, vertex, LinkTarget::YCoordinate), QString("Move down"));
  QCOMPARE(linkActionText(LinkAction::Relative, vertex, LinkTarget::XCoordinate), QString("Follow the turns"));
  QCOMPARE(linkActionText(LinkAction::StepUp, nullptr), QString("Increase"));
}

void TestMidiLinks::learnsPointStepByStep()
{
  LearnMode learn;
  const LinkTarget point = LinkTarget::of(LinkTarget::LayerElement, 3, "output/vertices/2");
  const LinkTarget x = point.withComponent(LinkTarget::XCoordinate);
  const LinkTarget y = point.withComponent(LinkTarget::YCoordinate);

  // With keys: right, left, up, down, then nothing chosen.
  learn.startPoint(point, LinkTrigger::Key);
  QVERIFY(learn.isLearning(LinkTrigger::Key));
  QVERIFY(learn.hasAction());
  QCOMPARE(learn.target(), x);
  QVERIFY(learn.action() == LinkAction::StepUp);
  learn.learned();
  QCOMPARE(learn.target(), x);
  QVERIFY(learn.action() == LinkAction::StepDown);
  learn.learned();
  QCOMPARE(learn.target(), y);
  QVERIFY(learn.action() == LinkAction::StepDown);
  learn.learned();
  QCOMPARE(learn.target(), y);
  QVERIFY(learn.action() == LinkAction::StepUp);
  learn.learned();
  QVERIFY(!learn.hasTarget());
  QVERIFY(!learn.hasAction());
  QVERIFY(learn.isActive());

  // With MIDI: a knob takes the whole coordinate, so two knobs are enough.
  learn.startPoint(point, LinkTrigger::Midi);
  QVERIFY(learn.isLearning(LinkTrigger::Midi));
  learn.learned(true);
  QCOMPARE(learn.target(), y);
  learn.learned(true);
  QVERIFY(!learn.hasTarget());

  // Another setting chosen forgets the steps.
  learn.startPoint(point, LinkTrigger::Key);
  learn.choose(LinkTarget::of(LinkTarget::LayerElement, 3, "opacity"));
  QVERIFY(!learn.hasAction());
  learn.learned();
  QVERIFY(!learn.hasTarget());
}

void TestMidiLinks::buttonIsPressedOnlyByPress()
{
  SettingGroup root;
  int presses = 0;
  Setting* go = root.addSetting(SettingInfo::boolean("go", "Go").momentary());
  go->bind([]() { return QVariant(false); },
           [&presses](const QVariant& value) { presses += value.toBool() ? 1 : 0; return true; });
  // A pad: pressed, then released (a note with no velocity).
  QVERIFY(applyMidiLink(go, LinkAction::Toggle, note(36, 100)));
  QVERIFY(!applyMidiLink(go, LinkAction::Toggle, note(36, 0)));
  QCOMPARE(presses, 1);
  // A button sending a control: 127 when pressed, 0 when released.
  QVERIFY(applyMidiLink(go, LinkAction::Toggle, control(64, 127)));
  QVERIFY(!applyMidiLink(go, LinkAction::Toggle, control(64, 0)));
  QCOMPARE(presses, 2);
}

void TestMidiLinks::knobKeepsAChoiceNearItsLimits()
{
  // Nine options, as the blend modes: each takes about 14 of the 128 values of a knob.
  QList<SettingOption> options;
  for (int index = 0; index < 9; index++)
    options << SettingOption{ QString::number(index), QString::number(index) };
  SettingGroup root;
  Setting* mode = root.addSetting(SettingInfo::choice("mode", "Mode", options).defaultValue("0"));

  // At the bottom, the first; at the top, the last.
  QVERIFY(applyMidiLink(mode, LinkAction::Follow, control(21, 127)));
  QCOMPARE(mode->value().toString(), QString("8"));
  QVERIFY(applyMidiLink(mode, LinkAction::Follow, control(21, 0)));
  QCOMPARE(mode->value().toString(), QString("0"));

  // The limit between the first two is at 127 / 9 = 14.1: one step past it keeps the first,
  // three steps give the second.
  QVERIFY(applyMidiLink(mode, LinkAction::Follow, control(21, 15)));
  QCOMPARE(mode->value().toString(), QString("0"));
  QVERIFY(applyMidiLink(mode, LinkAction::Follow, control(21, 17)));
  QCOMPARE(mode->value().toString(), QString("1"));

  // Trembling back by one step keeps the second; going well back gives the first.
  QVERIFY(applyMidiLink(mode, LinkAction::Follow, control(21, 14)));
  QCOMPARE(mode->value().toString(), QString("1"));
  QVERIFY(applyMidiLink(mode, LinkAction::Follow, control(21, 10)));
  QCOMPARE(mode->value().toString(), QString("0"));

  // Far from the current option, the knob jumps there at once.
  QVERIFY(applyMidiLink(mode, LinkAction::Follow, control(21, 64)));
  QCOMPARE(mode->value().toString(), QString("4"));
}
