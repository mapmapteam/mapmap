/*
 * TestOsc.cpp
 *
 * (c) 2026 Alexandre Quessy
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "TestOsc.h"

#include "OscAction.h"
#include "RemoteSettingWrite.h"
#include "Source.h"
#include "Effect.h"
#include "Generators.h"
#include "IsfGenerator.h"
#include "MappingManager.h"
#include "Shapes.h"

using namespace mmp;

namespace {
// Shorthand: the type of a parsed action, as an int (for nice QCOMPARE output).
int typeOf(const OscAction& a) { return static_cast<int>(a.type); }
}

void TestOsc::rejectsNonMapMapAddress()
{
  QCOMPARE(typeOf(parseOscAction("/foo/play", {})), int(OscAction::Invalid));
  QCOMPARE(typeOf(parseOscAction("", {})),          int(OscAction::Invalid));
  QCOMPARE(typeOf(parseOscAction("/mapmap", {})),   int(OscAction::Invalid));
}

void TestOsc::parsesGlobalTransport()
{
  QCOMPARE(typeOf(parseOscAction("/mapmap/play",   {})), int(OscAction::PlayAll));
  QCOMPARE(typeOf(parseOscAction("/mapmap/pause",  {})), int(OscAction::PauseAll));
  QCOMPARE(typeOf(parseOscAction("/mapmap/rewind", {})), int(OscAction::RewindAll));
  QCOMPARE(typeOf(parseOscAction("/mapmap/quit",   {})), int(OscAction::Quit));
}

void TestOsc::parsesQuitWithoutSaving()
{
  // Without an argument, quit keeps the changes: MapMap ignores it when there are some.
  QVERIFY(!parseOscAction("/mapmap/quit", {}).value.toBool());

  // An argument says whether to quit without saving, as a boolean setting reads it.
  const OscAction discard = parseOscAction("/mapmap/quit", { 1 });
  QCOMPARE(typeOf(discard), int(OscAction::Quit));
  QVERIFY(discard.value.toBool());
  QVERIFY(parseOscAction("/mapmap/quit", { 127 }).value.toBool());
  QVERIFY(parseOscAction("/mapmap/quit", { QString("true") }).value.toBool());

  const OscAction keep = parseOscAction("/mapmap/quit", { 0 });
  QCOMPARE(typeOf(keep), int(OscAction::Quit));
  QVERIFY(!keep.value.toBool());

  // Anything else is refused rather than read as a choice.
  QCOMPARE(typeOf(parseOscAction("/mapmap/quit", { QString("maybe") })), int(OscAction::Invalid));
  QCOMPARE(typeOf(parseOscAction("/mapmap/quit", { 1, 1 })), int(OscAction::Invalid));
}

void TestOsc::parsesSourceTransport()
{
  OscAction play = parseOscAction("/mapmap/source/play", { 3 });
  QCOMPARE(typeOf(play), int(OscAction::SourcePlay));
  QVERIFY(!play.selectByName);
  QCOMPARE(play.id, 3);

  QCOMPARE(typeOf(parseOscAction("/mapmap/source/pause",  { 3 })), int(OscAction::SourcePause));
  QCOMPARE(typeOf(parseOscAction("/mapmap/source/rewind", { 3 })), int(OscAction::SourceRewind));
}

void TestOsc::parsesSourceProperty()
{
  OscAction a = parseOscAction("/mapmap/source/opacity", { 2, 0.5 });
  QCOMPARE(typeOf(a), int(OscAction::SourceProperty));
  QVERIFY(!a.selectByName);
  QCOMPARE(a.id, 2);
  QCOMPARE(a.property, QString("opacity"));
  QCOMPARE(a.value.toDouble(), 0.5);
}

void TestOsc::parsesSourceByNamePattern()
{
  OscAction a = parseOscAction("/mapmap/source/opacity", { QString("clip*"), 0.25 });
  QCOMPARE(typeOf(a), int(OscAction::SourceProperty));
  QVERIFY(a.selectByName);
  QCOMPARE(a.name, QString("clip*"));
  QCOMPARE(a.value.toDouble(), 0.25);
}

void TestOsc::parsesSourceSeekAndSkip()
{
  OscAction seek = parseOscAction("/mapmap/source/seek", { 2, 30 });
  QCOMPARE(typeOf(seek), int(OscAction::SourceSeek));
  QVERIFY(!seek.selectByName);
  QCOMPARE(seek.id, 2);
  QCOMPARE(seek.value.toDouble(), 30.0);

  OscAction skip = parseOscAction("/mapmap/source/skip", { QString("*.mov"), -5.0f });
  QCOMPARE(typeOf(skip), int(OscAction::SourceSkip));
  QVERIFY(skip.selectByName);
  QCOMPARE(skip.name, QString("*.mov"));
  QCOMPARE(skip.value.toDouble(), -5.0);
}

void TestOsc::rejectsMalformedSeekAndSkip()
{
  // No target, no seconds, or seconds that are not a number.
  QCOMPARE(typeOf(parseOscAction("/mapmap/source/seek", {})), int(OscAction::Invalid));
  QCOMPARE(typeOf(parseOscAction("/mapmap/source/seek", { 2 })), int(OscAction::Invalid));
  QCOMPARE(typeOf(parseOscAction("/mapmap/source/skip", { 2 })), int(OscAction::Invalid));
  QCOMPARE(typeOf(parseOscAction("/mapmap/source/seek", { 2, QString("30") })), int(OscAction::Invalid));
  QCOMPARE(typeOf(parseOscAction("/mapmap/source/skip", { 2, QString("ten") })), int(OscAction::Invalid));
}

void TestOsc::parsesLayerProperty()
{
  OscAction a = parseOscAction("/mapmap/layer/visible", { 7, true });
  QCOMPARE(typeOf(a), int(OscAction::LayerProperty));
  QCOMPARE(a.id, 7);
  QCOMPARE(a.property, QString("visible"));
  QCOMPARE(a.value.toBool(), true);
}

void TestOsc::acceptsMappingAlias()
{
  // "mapping" is an accepted alias for "layer".
  OscAction a = parseOscAction("/mapmap/mapping/solo", { 1, false });
  QCOMPARE(typeOf(a), int(OscAction::LayerProperty));
  QCOMPARE(a.property, QString("solo"));
}

void TestOsc::parsesLayerMoveAndTranslate()
{
  OscAction move = parseOscAction("/mapmap/layer/move/xy", { 4, 0.5, 0.25 });
  QCOMPARE(typeOf(move), int(OscAction::LayerMove));
  QCOMPARE(move.id, 4);
  QCOMPARE(move.x, 0.5);
  QCOMPARE(move.y, 0.25);

  OscAction tr = parseOscAction("/mapmap/layer/translate/xy", { 4, -0.1, 0.2 });
  QCOMPARE(typeOf(tr), int(OscAction::LayerTranslate));
  QCOMPARE(tr.x, -0.1);
  QCOMPARE(tr.y, 0.2);
}

void TestOsc::parsesLayerVertex()
{
  OscAction src = parseOscAction("/mapmap/layer/vertex/source/xy", { 5, 2, 0.1, 0.9 });
  QCOMPARE(typeOf(src), int(OscAction::LayerVertex));
  QCOMPARE(int(src.shapeRole), int(OscAction::InputShape));
  QCOMPARE(src.vertexIndex, 2);
  QCOMPARE(src.x, 0.1);
  QCOMPARE(src.y, 0.9);

  OscAction dst = parseOscAction("/mapmap/layer/vertex/destination/xy", { 5, 0, 1.0, 1.0 });
  QCOMPARE(typeOf(dst), int(OscAction::LayerVertex));
  QCOMPARE(int(dst.shapeRole), int(OscAction::OutputShape));
  QCOMPARE(dst.vertexIndex, 0);

  // Without source/destination, the output shape is the default.
  OscAction bare = parseOscAction("/mapmap/layer/vertex/xy", { 5, 1, 0.3, 0.3 });
  QCOMPARE(typeOf(bare), int(OscAction::LayerVertex));
  QCOMPARE(int(bare.shapeRole), int(OscAction::OutputShape));
  QCOMPARE(bare.vertexIndex, 1);
}

void TestOsc::rejectsMissingTarget()
{
  // No selector argument at all.
  QCOMPARE(typeOf(parseOscAction("/mapmap/source/play",    {})), int(OscAction::Invalid));
  QCOMPARE(typeOf(parseOscAction("/mapmap/source/opacity", {})), int(OscAction::Invalid));
  QCOMPARE(typeOf(parseOscAction("/mapmap/layer/visible",  {})), int(OscAction::Invalid));
}

void TestOsc::rejectsMissingValue()
{
  // Selector present but no value to set.
  QCOMPARE(typeOf(parseOscAction("/mapmap/source/opacity", { 1 })), int(OscAction::Invalid));
  QCOMPARE(typeOf(parseOscAction("/mapmap/layer/visible",  { 1 })), int(OscAction::Invalid));
}

void TestOsc::rejectsMalformedVertex()
{
  // move/xy needs x and y; here only x is provided.
  QCOMPARE(typeOf(parseOscAction("/mapmap/layer/move/xy", { 1, 0.5 })), int(OscAction::Invalid));
  // vertex needs index + x + y.
  QCOMPARE(typeOf(parseOscAction("/mapmap/layer/vertex/source/xy", { 1, 2 })), int(OscAction::Invalid));
  // Unknown vertex role.
  QCOMPARE(typeOf(parseOscAction("/mapmap/layer/vertex/middle/xy", { 1, 2, 0.0, 0.0 })), int(OscAction::Invalid));
}

void TestOsc::ignoresLeadingAndDoubleSlashes()
{
  // Leading slash, no slash, and accidental double slashes all tokenize the same.
  QCOMPARE(typeOf(parseOscAction("mapmap/play", {})),    int(OscAction::PlayAll));
  QCOMPARE(typeOf(parseOscAction("//mapmap//play", {})), int(OscAction::PlayAll));
}

void TestOsc::parsesLayerFlip()
{
  OscAction h = parseOscAction("/mapmap/layer/flip/horizontal", { 3 });
  QCOMPARE(typeOf(h), int(OscAction::LayerFlip));
  QCOMPARE(h.id, 3);
  QCOMPARE(int(h.flipDirection), int(OscAction::FlipHorizontal));
  // Without source/destination, the output shape is flipped.
  QCOMPARE(int(h.shapeRole), int(OscAction::OutputShape));

  OscAction v = parseOscAction("/mapmap/layer/flip/destination/vertical", { 3 });
  QCOMPARE(typeOf(v), int(OscAction::LayerFlip));
  QCOMPARE(int(v.flipDirection), int(OscAction::FlipVertical));
  QCOMPARE(int(v.shapeRole), int(OscAction::OutputShape));

  // "source" flips the image inside the layer.
  OscAction img = parseOscAction("/mapmap/mapping/flip/source/horizontal", { QString("toy-*") });
  QCOMPARE(typeOf(img), int(OscAction::LayerFlip));
  QVERIFY(img.selectByName);
  QCOMPARE(img.name, QString("toy-*"));
  QCOMPARE(int(img.shapeRole), int(OscAction::InputShape));
}

void TestOsc::parsesLayerRotate()
{
  OscAction cw = parseOscAction("/mapmap/layer/rotate/cw", { 2 });
  QCOMPARE(typeOf(cw), int(OscAction::LayerRotate));
  QCOMPARE(cw.id, 2);
  QCOMPARE(int(cw.turn), int(OscAction::Turn90CW));
  QCOMPARE(int(cw.shapeRole), int(OscAction::OutputShape));

  OscAction ccw = parseOscAction("/mapmap/layer/rotate/source/ccw", { 2 });
  QCOMPARE(typeOf(ccw), int(OscAction::LayerRotate));
  QCOMPARE(int(ccw.turn), int(OscAction::Turn90CCW));
  QCOMPARE(int(ccw.shapeRole), int(OscAction::InputShape));

  OscAction half = parseOscAction("/mapmap/layer/rotate/180", { 2 });
  QCOMPARE(typeOf(half), int(OscAction::LayerRotate));
  QCOMPARE(int(half.turn), int(OscAction::Turn180));
}

void TestOsc::rejectsMalformedFlipAndRotate()
{
  // Missing target.
  QCOMPARE(typeOf(parseOscAction("/mapmap/layer/flip/horizontal", {})), int(OscAction::Invalid));
  // Unknown direction or amount.
  QCOMPARE(typeOf(parseOscAction("/mapmap/layer/flip/diagonal", { 1 })), int(OscAction::Invalid));
  QCOMPARE(typeOf(parseOscAction("/mapmap/layer/rotate/45", { 1 })), int(OscAction::Invalid));
  // Unknown shape role.
  QCOMPARE(typeOf(parseOscAction("/mapmap/layer/flip/middle/horizontal", { 1 })), int(OscAction::Invalid));
  // No direction at all.
  QCOMPARE(typeOf(parseOscAction("/mapmap/layer/rotate", { 1 })), int(OscAction::Invalid));
}

void TestOsc::parsesLayerSettingPath()
{
  OscAction a = parseOscAction("/mapmap/layer/3/opacity", { 0.5 });
  QCOMPARE(typeOf(a), int(OscAction::LayerSetting));
  QVERIFY(!a.selectByName);
  QCOMPARE(a.id, 3);
  QCOMPARE(a.path, QString("opacity"));
  QCOMPARE(a.values, (QVariantList { QVariant(0.5) }));

  // "mapping" is an alias of "layer" here too.
  OscAction alias = parseOscAction("/mapmap/mapping/3/opacity", { 0.5 });
  QCOMPARE(typeOf(alias), int(OscAction::LayerSetting));
  QCOMPARE(alias.id, 3);
}

void TestOsc::parsesNestedSettingPath()
{
  OscAction a = parseOscAction("/mapmap/layer/3/output/vertices/5", { 10.0, 20.0 });
  QCOMPARE(typeOf(a), int(OscAction::LayerSetting));
  QCOMPARE(a.id, 3);
  QCOMPARE(a.path, QString("output/vertices/5"));
  QCOMPARE(a.values, (QVariantList { QVariant(10.0), QVariant(20.0) }));
}

void TestOsc::parsesSourceSettingPath()
{
  OscAction a = parseOscAction("/mapmap/source/2/color", { QString("#ff0000") });
  QCOMPARE(typeOf(a), int(OscAction::SourceSetting));
  QVERIFY(!a.selectByName);
  QCOMPARE(a.id, 2);
  QCOMPARE(a.path, QString("color"));
  QCOMPARE(a.values, (QVariantList { QVariant(QString("#ff0000")) }));
}

void TestOsc::rejectsSettingPathWithoutValue()
{
  // A path with no value to write.
  QCOMPARE(typeOf(parseOscAction("/mapmap/layer/3/opacity", {})), int(OscAction::Invalid));
  QCOMPARE(typeOf(parseOscAction("/mapmap/source/2/color", {})), int(OscAction::Invalid));
  // An id with no path; with two arguments, the old form would read "3" as a property.
  QCOMPARE(typeOf(parseOscAction("/mapmap/layer/3", { 0.5 })), int(OscAction::Invalid));
  QCOMPARE(typeOf(parseOscAction("/mapmap/layer/3", { 3, 0.5 })), int(OscAction::Invalid));
  QCOMPARE(typeOf(parseOscAction("/mapmap/source/2", { 2, 0.5 })), int(OscAction::Invalid));
  QCOMPARE(typeOf(parseOscAction("/mapmap/source/2", { 0.5 })), int(OscAction::Invalid));
  // An id too large for an int.
  QCOMPARE(typeOf(parseOscAction("/mapmap/layer/99999999999/opacity", { 0.5 })), int(OscAction::Invalid));
}

void TestOsc::legacyPropertyFormStillParses()
{
  OscAction a = parseOscAction("/mapmap/layer/opacity", { 3, 0.5 });
  QCOMPARE(typeOf(a), int(OscAction::LayerProperty));
  QVERIFY(!a.selectByName);
  QCOMPARE(a.id, 3);
  QCOMPARE(a.property, QString("opacity"));
  QCOMPARE(a.value.toDouble(), 0.5);

  // A segment that is not only digits is still a property name.
  OscAction signedId = parseOscAction("/mapmap/layer/-3", { 3, 0.5 });
  QCOMPARE(typeOf(signedId), int(OscAction::LayerProperty));
  QCOMPARE(signedId.property, QString("-3"));
}

void TestOsc::unchangedVideoFileIsAccepted()
{
  Video video;
  Setting* uri = video.settings()->find("uri");
  QVERIFY(uri);

  // Without the preference "Allow message with existing media source", the file the video
  // already plays is an unchanged value: accepted, as for any setting.
  QVERIFY(writeRemoteSetting(video, uri, { video.getUri() }, false));
  QCOMPARE(video.getUri(), QString());

  // Any other setting goes through its arguments.
  Setting* rate = video.settings()->find("rate");
  QVERIFY(writeRemoteSetting(video, rate, { 0.5 }, false));
  QCOMPARE(video.getRate(), 0.5);
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("refused the arguments"));
  QVERIFY(!writeRemoteSetting(video, rate, { QString("fast") }, false));
  QCOMPARE(video.getRate(), 0.5);
}

void TestOsc::pressesTheButtonsOfASimulation()
{
  // Speed, Reset and Step of a simulation are reached at their paths, as the cues are.
  IsfGenerator simulation(IsfGenerator::ShaderPtr(new IsfShader(IsfShader::fromFile(
      QStringLiteral(MAPMAP_TEST_FIXTURES_DIR "/shaders/generation-counter.fs"), "test.osc:counter.fs"))));
  auto send = [&simulation](const QString& path, const QVariantList& values) {
    const OscAction action = parseOscAction(QStringLiteral("/mapmap/source/%1/%2").arg(simulation.getId()).arg(path), values);
    if (action.type != OscAction::SourceSetting || action.id != simulation.getId())
      return false;
    Setting* setting = simulation.settings()->find(action.path);
    return setting && writeRemoteSetting(simulation, setting, action.values, false);
  };

  QVERIFY(send("speed", { 0.5 }));
  QCOMPARE(simulation.settings()->find("speed")->value().toDouble(), 0.5);
  // A press, then a release; a button always reads false.
  for (const char* button : { "reset", "step", "poke" })
  {
    QVERIFY2(send(button, { 1 }), button);
    QVERIFY2(send(button, { 0 }), button);
    QVERIFY(!simulation.settings()->find(button)->value().toBool());
  }
}

void TestOsc::writesEffectSetting()
{
  // The settings of an effect are reached at their path, without any OSC command of their own.
  ColorGenerator source{QColor(Qt::red)};
  const QByteArray text = "/*{ \"INPUTS\": [ { \"NAME\": \"inputImage\", \"TYPE\": \"image\" },"
                          " { \"NAME\": \"amount\", \"TYPE\": \"float\", \"MIN\": 0.0, \"MAX\": 1.0 } ] }*/\n"
                          "void main() { gl_FragColor = IMG_THIS_PIXEL(inputImage) * amount; }\n";
  Effect::ptr effect(new IsfEffect(IsfEffect::ShaderPtr(new IsfShader(IsfShader::fromText(text, "test.osc:effect.fs", "effect.fs")))));
  source.insertEffect(0, effect);

  const QString address = QString("/mapmap/source/%1/effect/%2/amount").arg(source.getId()).arg(effect->getId());
  OscAction a = parseOscAction(address, { 0.75 });
  QCOMPARE(typeOf(a), int(OscAction::SourceSetting));
  QCOMPARE(a.path, QString("effect/%1/amount").arg(effect->getId()));

  Setting* amount = source.settings()->find(a.path);
  QVERIFY(amount);
  QVERIFY(writeRemoteSetting(source, amount, a.values, false));
  QCOMPARE(effect->settings()->find("amount")->value().toDouble(), 0.75);

  // Turned off the same way.
  OscAction off = parseOscAction(QString("/mapmap/source/%1/effect/%2/enabled").arg(source.getId()).arg(effect->getId()), { 0 });
  QVERIFY(writeRemoteSetting(source, source.settings()->find(off.path), off.values, false));
  QVERIFY(!effect->isEnabled());
}

void TestOsc::writesEffectSettingOfGroup()
{
  // The effects of a group are reached at the path of the group, as those of a source.
  Group group;
  const QByteArray text = "/*{ \"INPUTS\": [ { \"NAME\": \"inputImage\", \"TYPE\": \"image\" } ] }*/\n"
                          "void main() { gl_FragColor = 1.0 - IMG_THIS_PIXEL(inputImage); }\n";
  Effect::ptr effect(new IsfEffect(IsfEffect::ShaderPtr(new IsfShader(IsfShader::fromText(text, "test.osc:invert.fs", "invert.fs")))));
  group.insertEffect(0, effect);

  const OscAction mix = parseOscAction(QString("/mapmap/group/%1/effect/%2/mix").arg(group.getId()).arg(effect->getId()), { 0.5 });
  QCOMPARE(typeOf(mix), int(OscAction::GroupSetting));
  QCOMPARE(mix.path, QString("effect/%1/mix").arg(effect->getId()));
  QVERIFY(writeRemoteSetting(group, group.settings()->find(mix.path), mix.values, false));
  QCOMPARE(effect->mix(), 0.5);

  const OscAction off = parseOscAction(QString("/mapmap/group/%1/effect/%2/enabled").arg(group.getId()).arg(effect->getId()), { 0 });
  QVERIFY(writeRemoteSetting(group, group.settings()->find(off.path), off.values, false));
  QVERIFY(!effect->isEnabled());
}

void TestOsc::parsesOutputMode()
{
  const OscAction hidden = parseOscAction("/mapmap/output/mode", { QString("hidden") });
  QCOMPARE(typeOf(hidden), int(OscAction::OutputSetMode));
  QCOMPARE(hidden.outputMode, OutputMode::Hidden);
  QCOMPARE(parseOscAction("/mapmap/output/mode", { QString("window") }).outputMode, OutputMode::Window);
  QCOMPARE(parseOscAction("/mapmap/output/mode", { QString("screen") }).outputMode, OutputMode::Screen);
}

void TestOsc::parsesViewPanels()
{
  const OscAction editor = parseOscAction("/mapmap/view/panels", { QString("editor") });
  QCOMPARE(typeOf(editor), int(OscAction::ViewSetPanels));
  QCOMPARE(int(editor.panelsShown), int(PanelsShown::Editor));
  QCOMPARE(int(parseOscAction("/mapmap/view/panels", { QString("bottom") }).panelsShown), int(PanelsShown::Bottom));
  QCOMPARE(int(parseOscAction("/mapmap/view/panels", { QString("both") }).panelsShown), int(PanelsShown::Both));
  QCOMPARE(typeOf(parseOscAction("/mapmap/view/panels", {})), int(OscAction::Invalid));
  QCOMPARE(typeOf(parseOscAction("/mapmap/view/panels", { QString("top") })), int(OscAction::Invalid));
  QCOMPARE(typeOf(parseOscAction("/mapmap/view/other", { QString("both") })), int(OscAction::Invalid));
}

void TestOsc::parsesOutputScreen()
{
  const OscAction byName = parseOscAction("/mapmap/output/screen", { QString("HDMI-1") });
  QCOMPARE(typeOf(byName), int(OscAction::OutputSetScreen));
  QVERIFY(byName.selectByName);
  QCOMPARE(byName.name, QString("HDMI-1"));

  const OscAction byNumber = parseOscAction("/mapmap/output/screen", { 2 });
  QCOMPARE(typeOf(byNumber), int(OscAction::OutputSetScreen));
  QVERIFY(!byNumber.selectByName);
  QCOMPARE(byNumber.id, 2);
}

void TestOsc::parsesOutputWindow()
{
  const OscAction a = parseOscAction("/mapmap/output/window", { 100, 50, 800, 450 });
  QCOMPARE(typeOf(a), int(OscAction::OutputSetWindow));
  QCOMPARE(a.windowGeometry, QRect(100, 50, 800, 450));
  // A window may start left of or above the main screen.
  QCOMPARE(parseOscAction("/mapmap/output/window", { -1280, 0, 640, 360 }).windowGeometry,
           QRect(-1280, 0, 640, 360));
}

void TestOsc::rejectsMalformedOutput()
{
  QCOMPARE(typeOf(parseOscAction("/mapmap/output/mode", {})), int(OscAction::Invalid));
  QCOMPARE(typeOf(parseOscAction("/mapmap/output/mode", { QString("fullscreen") })), int(OscAction::Invalid));
  QCOMPARE(typeOf(parseOscAction("/mapmap/output/screen", {})), int(OscAction::Invalid));
  QCOMPARE(typeOf(parseOscAction("/mapmap/output/window", { 0, 0, 800 })), int(OscAction::Invalid));
  QCOMPARE(typeOf(parseOscAction("/mapmap/output/window", { 0, 0, 0, 450 })), int(OscAction::Invalid));
  QCOMPARE(typeOf(parseOscAction("/mapmap/output/size", { 1 })), int(OscAction::Invalid));
  QCOMPARE(typeOf(parseOscAction("/mapmap/output", {})), int(OscAction::Invalid));
  QCOMPARE(typeOf(parseOscAction("/mapmap/output/mode/screen", { QString("screen") })), int(OscAction::Invalid));
}

void TestOsc::parsesGroupCommands()
{
  // The settings of a group, by its id or by a name pattern, as those of a layer.
  const OscAction visible = parseOscAction("/mapmap/group/visible", { 4, false });
  QCOMPARE(typeOf(visible), int(OscAction::GroupProperty));
  QCOMPARE(visible.id, 4);
  QCOMPARE(visible.property, QString("visible"));
  QCOMPARE(visible.value.toBool(), false);

  const OscAction byName = parseOscAction("/mapmap/group/opacity", { QString("Jouet*"), 0.5 });
  QCOMPARE(typeOf(byName), int(OscAction::GroupProperty));
  QVERIFY(byName.selectByName);
  QCOMPARE(byName.name, QString("Jouet*"));

  // The path form.
  const OscAction path = parseOscAction("/mapmap/group/4/solo", { 1 });
  QCOMPARE(typeOf(path), int(OscAction::GroupSetting));
  QCOMPARE(path.id, 4);
  QCOMPARE(path.path, QString("solo"));

  QCOMPARE(typeOf(parseOscAction("/mapmap/group/visible", { 4 })), int(OscAction::Invalid));
  QCOMPARE(typeOf(parseOscAction("/mapmap/group/visible", {})), int(OscAction::Invalid));
  QCOMPARE(typeOf(parseOscAction("/mapmap/group/eye/open", { 4, 1 })), int(OscAction::Invalid));

  // "group" puts a layer in a group: the setting "group_id".
  const OscAction layerGroup = parseOscAction("/mapmap/layer/group", { 3, 4 });
  QCOMPARE(typeOf(layerGroup), int(OscAction::LayerProperty));
  QCOMPARE(layerGroup.property, QString("group_id"));
  QCOMPARE(layerGroup.value.toInt(), 4);
}

void TestOsc::writesGroupOfLayer()
{
  // Written by OSC, the group of a layer moves it next to the other layers of the group.
  MappingManager manager;
  Source::ptr color(new ColorGenerator(QColor(Qt::red)));
  manager.addSource(color);
  QVector<Layer::ptr> layers;
  for (int i = 0; i < 3; i++)
  {
    MShape::ptr shape(new Triangle(QPointF(0, 0), QPointF(10, 0), QPointF(5, 8)));
    layers.append(Layer::ptr(new TextureLayer(color, shape, MShape::ptr(shape->clone()))));
    manager.addLayer(layers.last());
  }
  Group::ptr group(new Group);
  manager.addGroup(group);
  manager.setLayerGroup(layers.at(2)->getId(), group->getId());

  const OscAction a = parseOscAction("/mapmap/layer/group", { int(layers.at(0)->getId()), int(group->getId()) });
  QVERIFY(writeRemoteSetting(*layers.at(0), layers.at(0)->settings()->find(a.property), { a.value }, false));
  QCOMPARE(manager.getGroupLayers(group->getId()), QVector<Layer::ptr>({ layers.at(0), layers.at(2) }));

  // A group the project does not have is refused; 0 takes the layer out of its group.
  QVERIFY(!writeRemoteSetting(*layers.at(1), layers.at(1)->settings()->find("group_id"), { 42 }, false));
  QCOMPARE(layers.at(1)->getGroupId(), NULL_UID);
  QVERIFY(writeRemoteSetting(*layers.at(0), layers.at(0)->settings()->find("group_id"), { 0 }, false));
  QCOMPARE(layers.at(0)->getGroupId(), NULL_UID);

  // The path form reaches the settings of the group.
  const OscAction hide = parseOscAction(QString("/mapmap/group/%1/visible").arg(group->getId()), { 0 });
  QVERIFY(writeRemoteSetting(*group, group->settings()->find(hide.path), hide.values, false));
  QVERIFY(!manager.layerIsVisible(layers.at(2)));
}

void TestOsc::writesProjectSetting()
{
  // The settings of the project have no id: /mapmap/project/<path> <value>.
  const OscAction on = parseOscAction("/mapmap/project/performance", { 1 });
  QCOMPARE(typeOf(on), int(OscAction::ProjectSetting));
  QCOMPARE(on.path, QString("performance"));

  MappingManager manager;
  Setting* mode = manager.settings()->find(on.path);
  QVERIFY(mode);
  QVERIFY(mode->setFromArguments(on.values));
  QVERIFY(manager.isPerformanceMode());
  QVERIFY(mode->setFromArguments(parseOscAction("/mapmap/project/performance", { 0 }).values));
  QVERIFY(!manager.isPerformanceMode());

  QCOMPARE(typeOf(parseOscAction("/mapmap/project", { 1 })), int(OscAction::Invalid));
  QCOMPARE(typeOf(parseOscAction("/mapmap/project/performance", {})), int(OscAction::Invalid));
  QVERIFY(!manager.settings()->find(parseOscAction("/mapmap/project/nothing", { 1 }).path));
}

void TestOsc::writesGeneralVolumeAndMute()
{
  // The sound of the whole project: /mapmap/project/volume and /mapmap/project/muted.
  const double QUARTER = 0.25;
  MappingManager manager;
  const OscAction turnDown = parseOscAction("/mapmap/project/volume", { QUARTER });
  QCOMPARE(typeOf(turnDown), int(OscAction::ProjectSetting));
  Setting* volume = manager.settings()->find(turnDown.path);
  QVERIFY(volume);
  QVERIFY(volume->setFromArguments(turnDown.values));
  QCOMPARE(manager.volume(), QUARTER);

  // A volume beyond the course of the slider is brought back to its end.
  QVERIFY(volume->setFromArguments(parseOscAction("/mapmap/project/volume", { 3.0 }).values));
  QCOMPARE(manager.volume(), 1.0);

  const OscAction silence = parseOscAction("/mapmap/project/muted", { 1 });
  QCOMPARE(typeOf(silence), int(OscAction::ProjectSetting));
  Setting* muted = manager.settings()->find(silence.path);
  QVERIFY(muted);
  QVERIFY(muted->setFromArguments(silence.values));
  QVERIFY(manager.isMuted());
  QCOMPARE(manager.gain(), 0.0);
  QVERIFY(muted->setFromArguments(parseOscAction("/mapmap/project/muted", { 0 }).values));
  QVERIFY(!manager.isMuted());
}

void TestOsc::writesGeneralOpacityBlackOutAndLink()
{
  // The image of the whole project: /mapmap/project/output_opacity, output_hidden and levels_linked.
  const double QUARTER = 0.25;
  MappingManager manager;
  const OscAction darken = parseOscAction("/mapmap/project/output_opacity", { QUARTER });
  QCOMPARE(typeOf(darken), int(OscAction::ProjectSetting));
  Setting* opacity = manager.settings()->find(darken.path);
  QVERIFY(opacity);
  QVERIFY(opacity->setFromArguments(darken.values));
  QCOMPARE(manager.outputOpacity(), QUARTER);

  const OscAction blackOut = parseOscAction("/mapmap/project/output_hidden", { 1 });
  Setting* hidden = manager.settings()->find(blackOut.path);
  QVERIFY(hidden);
  QVERIFY(hidden->setFromArguments(blackOut.values));
  QVERIFY(manager.isOutputHidden());
  QVERIFY(hidden->setFromArguments(parseOscAction("/mapmap/project/output_hidden", { 0 }).values));
  QVERIFY(!manager.isOutputHidden());

  const OscAction link = parseOscAction("/mapmap/project/levels_linked", { 1 });
  Setting* linked = manager.settings()->find(link.path);
  QVERIFY(linked);
  QVERIFY(linked->setFromArguments(link.values));
  QVERIFY(manager.areLevelsLinked());
}

void TestOsc::writesBlendModeOfLayer()
{
  Source::ptr color(new ColorGenerator(QColor(Qt::red)));
  MShape::ptr shape(new Triangle(QPointF(0, 0), QPointF(10, 0), QPointF(5, 8)));
  TextureLayer layer(color, shape, MShape::ptr(shape->clone()));

  // By its id, as written in projects.
  const OscAction byId = parseOscAction(QString("/mapmap/layer/%1/blend").arg(layer.getId()), { QString("multiply") });
  QCOMPARE(typeOf(byId), int(OscAction::LayerSetting));
  QVERIFY(writeRemoteSetting(layer, layer.settings()->find(byId.path), byId.values, false));
  QCOMPARE(layer.getBlendMode(), BlendMode::Multiply);

  // By its number, from 0 in the order of the menu, as controllers send it: 4 is Overlay.
  const OscAction byNumber = parseOscAction(QString("/mapmap/layer/%1/blend").arg(layer.getId()), { 4 });
  QVERIFY(writeRemoteSetting(layer, layer.settings()->find(byNumber.path), byNumber.values, false));
  QCOMPARE(layer.getBlendMode(), BlendMode::Overlay);

  // A mode it does not know, or a number past the last, is refused.
  QVERIFY(!writeRemoteSetting(layer, layer.settings()->find("blend"), { QString("hard_light") }, false));
  QVERIFY(!writeRemoteSetting(layer, layer.settings()->find("blend"), { BLEND_MODE_COUNT }, false));
  QVERIFY(!writeRemoteSetting(layer, layer.settings()->find("blend"), { 1.5 }, false));
  QCOMPARE(layer.getBlendMode(), BlendMode::Overlay);
}
