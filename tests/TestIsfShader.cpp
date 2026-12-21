/*
 * TestIsfShader.cpp
 *
 * Unit tests for the reader of ISF shaders (src/core/IsfShader).
 *
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "TestIsfShader.h"

#include "IsfExpression.h"
#include "IsfShader.h"
#include "ShaderLibrary.h"

#include <QDir>

#include <QColor>
#include <QPointF>

using namespace mmp;

namespace {

/// Identifier given to the shaders of the tests.
const char* const TEST_ID = "test.shaders:test.fs";

/// Reads a shader from a header and a body.
IsfShader shaderOf(const QByteArray& header, const QByteArray& body = "void main() { gl_FragColor = vec4(1.0); }\n")
{
  return IsfShader::fromText("/*" + header + "*/\n" + body, TEST_ID, "test.fs");
}

/// Returns the input of a shader named name; fails the test when there is none.
const IsfShader::Input* inputOf(const IsfShader& shader, const QString& name)
{
  for (const IsfShader::Input& input : shader.inputs())
    if (input.name == name)
      return &input;
  return nullptr;
}

} // namespace

void TestIsfShader::readsInputsAsSettings()
{
  const IsfShader shader = shaderOf(R"({
    "DESCRIPTION": "All the inputs",
    "INPUTS": [
      { "NAME": "amount", "TYPE": "float", "LABEL": "Amount", "MIN": 0.0, "MAX": 2.0, "DEFAULT": 0.5 },
      { "NAME": "count", "TYPE": "long", "MIN": 1, "MAX": 10, "DEFAULT": 4 },
      { "NAME": "flip", "TYPE": "bool", "DEFAULT": true },
      { "NAME": "tint", "TYPE": "color", "DEFAULT": [1.0, 0.0, 0.0, 0.5] },
      { "NAME": "center", "TYPE": "point2D", "DEFAULT": [0.25, 0.75], "MIN": [0, 0], "MAX": [1, 1] },
      { "NAME": "flash", "TYPE": "event" }
    ]
  })");
  QVERIFY2(shader.isValid(), qPrintable(shader.error()));
  QCOMPARE(shader.inputs().size(), 6);
  QCOMPARE(shader.description(), QString("All the inputs"));
  QCOMPARE(shader.id(), QString(TEST_ID));

  const SettingInfo& amount = inputOf(shader, "amount")->setting;
  QCOMPARE(amount.type(), SettingInfo::Number);
  QCOMPARE(amount.id(), QString("amount"));
  QCOMPARE(amount.label(), QString("Amount"));
  QCOMPARE(amount.minimum().toDouble(), 0.0);
  QCOMPARE(amount.maximum().toDouble(), 2.0);
  QCOMPARE(amount.defaultValue().toDouble(), 0.5);

  const SettingInfo& count = inputOf(shader, "count")->setting;
  QCOMPARE(count.type(), SettingInfo::Integer);
  QCOMPARE(count.label(), QString("count"));
  QCOMPARE(count.defaultValue().toInt(), 4);
  QCOMPARE(count.maximum().toInt(), 10);

  QCOMPARE(inputOf(shader, "flip")->setting.type(), SettingInfo::Boolean);
  QCOMPARE(inputOf(shader, "flip")->setting.defaultValue().toBool(), true);

  const QColor tint = inputOf(shader, "tint")->setting.defaultValue().value<QColor>();
  QCOMPARE(tint.red(), 255);
  QCOMPARE(tint.green(), 0);
  QCOMPARE(tint.alpha(), 128);

  const SettingInfo& center = inputOf(shader, "center")->setting;
  QCOMPARE(center.type(), SettingInfo::Point);
  QCOMPARE(center.defaultValue().toPointF(), QPointF(0.25, 0.75));
  QCOMPARE(center.maximum().toDouble(), 1.0);

  // An event is a button: true for one frame, nothing to save.
  QCOMPARE(inputOf(shader, "flash")->type, IsfShader::Event);
  QVERIFY(inputOf(shader, "flash")->setting.isMomentary());
  QVERIFY(!inputOf(shader, "flash")->setting.isStored());

  QVERIFY(shader.warnings().isEmpty());
}

void TestIsfShader::readsMapMapKeys()
{
  const IsfShader shader = shaderOf(R"({
    "INPUTS": [
      { "NAME": "blend", "TYPE": "float", "MIN": 0, "MAX": 1, "DEFAULT": 0.25,
        "UNIT": "percent", "STEP": 0.01, "DESCRIPTION": "How much of each." },
      { "NAME": "speed", "TYPE": "float", "MIN": 0, "SLIDER_MAX": 120, "DEFAULT": 5, "UNIT": "rpm" },
      { "NAME": "angle", "TYPE": "float", "UNIT": "degrees" },
      { "NAME": "pace", "TYPE": "float", "UNIT": "per_minute" },
      { "NAME": "drop", "TYPE": "float", "UNIT": "cells" },
      { "NAME": "sizes", "TYPE": "point2D", "RANGE": true, "DEFAULT": [0.5, 0.2],
        "MIN": [0.1, 0.1], "MAX": [0.9, 0.9], "UNIT": "percent" },
      { "NAME": "where", "TYPE": "point2D", "RANGE": "yes", "DEFAULT": [0.5, 0.2] }
    ]
  })");
  QVERIFY2(shader.isValid(), qPrintable(shader.error()));

  const SettingInfo& blend = inputOf(shader, "blend")->setting;
  QCOMPARE(blend.unit(), SettingInfo::Percent);
  QCOMPARE(blend.displayScale(), 100.0);
  QCOMPARE(blend.step(), 0.01);
  QCOMPARE(blend.description(), QString("How much of each."));

  // Without MAX, larger values than the end of the slider can be typed.
  const SettingInfo& speed = inputOf(shader, "speed")->setting;
  QCOMPARE(speed.unit(), SettingInfo::RevolutionsPerMinute);
  QCOMPARE(inputOf(shader, "pace")->setting.unit(), SettingInfo::PerMinute);
  QCOMPARE(inputOf(shader, "drop")->setting.unit(), SettingInfo::Cells);
  QVERIFY(!speed.maximum().isValid());
  QCOMPARE(speed.sliderMinimum().toDouble(), 0.0);
  QCOMPARE(speed.sliderMaximum().toDouble(), 120.0);

  QCOMPARE(inputOf(shader, "angle")->setting.unit(), SettingInfo::Degrees);
  QCOMPARE(inputOf(shader, "angle")->setting.displayScale(), 1.0);

  // A range: still a vec2 for the shader, its low value first, even when the file swaps them.
  const IsfShader::Input* sizes = inputOf(shader, "sizes");
  QCOMPARE(sizes->type, IsfShader::Point2D);
  QCOMPARE(sizes->setting.type(), SettingInfo::Range);
  QCOMPARE(sizes->setting.defaultValue().toPointF(), QPointF(0.2, 0.5));
  QCOMPARE(sizes->setting.minimum().toDouble(), 0.1);
  QCOMPARE(sizes->setting.maximum().toDouble(), 0.9);
  QCOMPARE(sizes->setting.displayScale(), 100.0);

  // A RANGE that is not a boolean leaves a point, with a warning.
  QCOMPARE(inputOf(shader, "where")->setting.type(), SettingInfo::Point);
  QCOMPARE(shader.warnings().size(), 1);
  QVERIFY(shader.warnings().first().contains("RANGE"));
}

void TestIsfShader::readsGroupsFromLabels()
{
  const IsfShader shader = shaderOf(R"({
    "INPUTS": [
      { "NAME": "a", "TYPE": "float", "LABEL": "Geometry/Divisions" },
      { "NAME": "b", "TYPE": "float", "LABEL": "Radial Color/Falloff" },
      { "NAME": "c", "TYPE": "float", "LABEL": "Geometry/Smoothness" },
      { "NAME": "d", "TYPE": "float", "LABEL": "Plain" }
    ]
  })");
  QVERIFY2(shader.isValid(), qPrintable(shader.error()));
  QCOMPARE(shader.groups().size(), 2);
  QCOMPARE(shader.groups().at(0).id, QString("geometry"));
  QCOMPARE(shader.groups().at(0).label, QString("Geometry"));
  QCOMPARE(shader.groups().at(1).id, QString("radial_color"));
  QCOMPARE(shader.groups().at(1).label, QString("Radial Color"));

  QCOMPARE(inputOf(shader, "a")->setting.label(), QString("Divisions"));
  QCOMPARE(inputOf(shader, "a")->setting.displayGroup(), QString("geometry"));
  QCOMPARE(inputOf(shader, "c")->setting.displayGroup(), QString("geometry"));
  QCOMPARE(inputOf(shader, "b")->setting.displayGroup(), QString("radial_color"));
  QVERIFY(inputOf(shader, "d")->setting.displayGroup().isEmpty());
}

void TestIsfShader::readsFoldedGroups()
{
  const IsfShader shader = shaderOf(R"({
    "INPUTS": [
      { "NAME": "a", "TYPE": "float", "LABEL": "Levels/Black Point" },
      { "NAME": "b", "TYPE": "float", "LABEL": "Channels/Red" },
      { "NAME": "c", "TYPE": "float", "LABEL": "Plain" }
    ],
    "GROUPS": [
      { "LABEL": "levels", "COLLAPSED": true },
      { "LABEL": "Channels", "COLLAPSED": false, "COLOR": "red" },
      { "LABEL": "Missing", "COLLAPSED": true }
    ]
  })");
  QVERIFY2(shader.isValid(), qPrintable(shader.error()));
  QCOMPARE(shader.groups().size(), 2);
  QVERIFY(shader.groups().at(0).collapsed);
  QVERIFY(!shader.groups().at(1).collapsed);
  // The unknown key of Channels, and the group that names nothing.
  QCOMPARE(shader.warnings().size(), 2);

  const IsfShader notAList = shaderOf(R"({
    "INPUTS": [ { "NAME": "a", "TYPE": "float", "LABEL": "Levels/Black Point" } ],
    "GROUPS": { "Levels": true }
  })");
  QVERIFY(notAList.isValid());
  QVERIFY(!notAList.groups().at(0).collapsed);
  QCOMPARE(notAList.warnings().size(), 1);
}

void TestIsfShader::namesOptionsAfterTheirLabels()
{
  const IsfShader shader = shaderOf(R"({
    "INPUTS": [
      { "NAME": "palette", "TYPE": "long", "VALUES": [0, 1, 5], "LABELS": ["Spectrum", "Black and White", "Triadic"],
        "DEFAULT": 5 },
      { "NAME": "mode", "TYPE": "long", "VALUES": [2, 3] }
    ]
  })");
  QVERIFY2(shader.isValid(), qPrintable(shader.error()));

  const IsfShader::Input* palette = inputOf(shader, "palette");
  QCOMPARE(palette->setting.type(), SettingInfo::Choice);
  QStringList ids;
  for (const SettingOption& option : palette->setting.options())
    ids << option.id;
  QCOMPARE(ids, QStringList({ "spectrum", "black_and_white", "triadic" }));
  QCOMPARE(palette->setting.options().at(1).label, QString("Black and White"));
  QCOMPARE(palette->values, QList<int>({ 0, 1, 5 }));
  QCOMPARE(palette->setting.defaultValue().toString(), QString("triadic"));

  // Without labels, the options are named after their values.
  const IsfShader::Input* mode = inputOf(shader, "mode");
  QCOMPARE(mode->setting.options().at(0).id, QString("2"));
  QCOMPARE(mode->setting.defaultValue().toString(), QString("2"));
}

void TestIsfShader::readsGenerators()
{
  const IsfShader shader = shaderOf(R"({
    "INPUTS": [
      { "NAME": "speed", "TYPE": "float", "DEFAULT": 1 },
      { "NAME": "backwards", "TYPE": "bool" }
    ],
    "GENERATORS": [
      { "NAME": "turns", "TYPE": "time_base", "PARAMS": { "speed": "speed", "reverse": "backwards" } },
      { "NAME": "steady", "TYPE": "time_base", "PARAMS": { "speed": 0.5, "speed_curve": 2, "bpm": 60 } },
      { "NAME": "wave", "TYPE": "animator", "PARAMS": { "shape": "Smooth", "bpm": "speed" } },
      { "NAME": "slow", "TYPE": "animator", "PARAMS": { "period": 4, "speed": 2 } },
      { "NAME": "ramp", "TYPE": "animator", "FILTERS": { "speed": 0.25 } },
      { "NAME": "noisy", "TYPE": "animator", "PARAMS": { "shape": "Noise" } },
      { "NAME": "smooth", "TYPE": "damper", "PARAMS": { "input": "speed" } }
    ]
  })", "uniform float turns;\nvoid main() { gl_FragColor = vec4(turns); }\n");
  QVERIFY2(shader.isValid(), qPrintable(shader.error()));
  QCOMPARE(shader.generators().size(), 5);

  const IsfShader::Generator& turns = shader.generators().at(0);
  QCOMPARE(turns.name, QString("turns"));
  QCOMPARE(turns.type, IsfShader::TimeBase);
  QCOMPARE(turns.rate.toString(), QString("speed"));
  QCOMPARE(turns.rateUnit, IsfShader::CyclesPerSecond);
  QCOMPARE(turns.reverse.toString(), QString("backwards"));

  // A time base reads speed and reverse only, as MadMapper.
  const IsfShader::Generator& steady = shader.generators().at(1);
  QCOMPARE(steady.rate.toDouble(), 0.5);
  QCOMPARE(steady.reverse.toBool(), false);

  // An animator also reads period and bpm, as Plaquette, and its shape.
  const IsfShader::Generator& wave = shader.generators().at(2);
  QCOMPARE(wave.type, IsfShader::Animator);
  QCOMPARE(wave.rate.toString(), QString("speed"));
  QCOMPARE(wave.rateUnit, IsfShader::CyclesPerMinute);
  QCOMPARE(wave.shape, Phase::Sine);

  // One speed only: the first of speed, period and bpm.
  const IsfShader::Generator& slow = shader.generators().at(3);
  QCOMPARE(slow.rateUnit, IsfShader::CyclesPerSecond);
  QCOMPARE(slow.rate.toDouble(), 2.0);

  // In by default; FILTERS as one example of MadMapper names the parameters.
  const IsfShader::Generator& ramp = shader.generators().at(4);
  QCOMPARE(ramp.shape, Phase::Ramp);
  QCOMPARE(ramp.rate.toDouble(), 0.25);

  // Noise, other generators and other parameters are ignored, with a warning: speed_curve
  // and bpm of a time base, period given after speed, Noise and the damper.
  QCOMPARE(shader.ignoredGenerators(), QStringList({ "noisy", "smooth" }));
  QCOMPARE(shader.warnings().size(), 5);

  // A generator that names an input that does not exist is refused.
  QVERIFY(!shaderOf(R"({ "GENERATORS": [ { "NAME": "t", "TYPE": "time_base", "PARAMS": { "speed": "nothing" } } ] })").isValid());
}

void TestIsfShader::refusesIncompleteHeaders_data()
{
  QTest::addColumn<QByteArray>("text");
  QTest::newRow("no header") << QByteArray("void main() { gl_FragColor = vec4(1.0); }\n");
  QTest::newRow("code before the header") << QByteArray("float x;\n/*{}*/\nvoid main() {}\n");
  QTest::newRow("header not closed") << QByteArray("/*{ \"INPUTS\": [] }\nvoid main() {}\n");
  QTest::newRow("not JSON") << QByteArray("/* a comment */\nvoid main() {}\n");
  QTest::newRow("input without name") << QByteArray("/*{ \"INPUTS\": [ { \"TYPE\": \"float\" } ] }*/\n");
  QTest::newRow("input without type") << QByteArray("/*{ \"INPUTS\": [ { \"NAME\": \"a\" } ] }*/\n");
  QTest::newRow("name not a uniform") << QByteArray("/*{ \"INPUTS\": [ { \"NAME\": \"two words\", \"TYPE\": \"float\" } ] }*/\n");
  QTest::newRow("reserved name") << QByteArray("/*{ \"INPUTS\": [ { \"NAME\": \"TIME\", \"TYPE\": \"float\" } ] }*/\n");
  QTest::newRow("name of the group of effects") << QByteArray("/*{ \"INPUTS\": [ { \"NAME\": \"effect\", \"TYPE\": \"float\" } ] }*/\n");
  QTest::newRow("name of the setting enabled") << QByteArray("/*{ \"INPUTS\": [ { \"NAME\": \"enabled\", \"TYPE\": \"bool\" } ] }*/\n");
  QTest::newRow("key of the type") << QByteArray("/*{ \"INPUTS\": [ { \"NAME\": \"type\", \"TYPE\": \"float\" } ] }*/\n");
  QTest::newRow("former key of the type") << QByteArray("/*{ \"INPUTS\": [ { \"NAME\": \"className\", \"TYPE\": \"float\" } ] }*/\n");
  QTest::newRow("setting of every generator") << QByteArray("/*{ \"INPUTS\": [ { \"NAME\": \"opacity\", \"TYPE\": \"float\" } ] }*/\n");
  QTest::newRow("two inputs of one name") << QByteArray(
      "/*{ \"INPUTS\": [ { \"NAME\": \"a\", \"TYPE\": \"float\" }, { \"NAME\": \"a\", \"TYPE\": \"bool\" } ] }*/\n");
}

void TestIsfShader::refusesIncompleteHeaders()
{
  QFETCH(QByteArray, text);
  const IsfShader shader = IsfShader::fromText(text, TEST_ID, "test.fs");
  QVERIFY(!shader.isValid());
  QVERIFY(shader.error().contains("test.fs"));
}

void TestIsfShader::refusesWhatItDoesNotRead_data()
{
  QTest::addColumn<QByteArray>("header");
  QTest::newRow("passes not a list") << QByteArray(R"({ "PASSES": { "TARGET": "a" } })");
  QTest::newRow("pass not an object") << QByteArray(R"({ "PASSES": [ "a" ] })");
  QTest::newRow("target not a name") << QByteArray(R"({ "PASSES": [ { "TARGET": 3 } ] })");
  QTest::newRow("target not an identifier") << QByteArray(R"({ "PASSES": [ { "TARGET": "two words" } ] })");
  QTest::newRow("target named as a value of MapMap") << QByteArray(R"({ "PASSES": [ { "TARGET": "TIME" } ] })");
  QTest::newRow("target named as an input") << QByteArray(
      R"({ "INPUTS": [ { "NAME": "a", "TYPE": "float" } ], "PASSES": [ { "TARGET": "a" } ] })");
  QTest::newRow("target named as a generator") << QByteArray(
      R"({ "GENERATORS": [ { "NAME": "t", "TYPE": "time_base" } ], "PASSES": [ { "TARGET": "t" } ] })");
  QTest::newRow("size not read") << QByteArray(R"({ "PASSES": [ { "TARGET": "a", "WIDTH": "$SIZE/2.0" } ] })");
  QTest::newRow("size of an input of colour") << QByteArray(
      R"({ "INPUTS": [ { "NAME": "c", "TYPE": "color" } ], "PASSES": [ { "TARGET": "a", "WIDTH": "$c" } ] })");
  QTest::newRow("size neither a number nor a text") << QByteArray(R"({ "PASSES": [ { "TARGET": "a", "HEIGHT": true } ] })");
  QTest::newRow("imported images") << QByteArray(R"({ "IMPORTED": { "a": { "PATH": "a.png" } } })");
  QTest::newRow("image input not named inputImage") << QByteArray(R"({ "INPUTS": [ { "NAME": "other", "TYPE": "image" } ] })");
  QTest::newRow("audio input") << QByteArray(R"({ "INPUTS": [ { "NAME": "sound", "TYPE": "audioFFT" } ] })");
  QTest::newRow("value range of MadMapper") << QByteArray(R"({ "INPUTS": [ { "NAME": "r", "TYPE": "floatRange" } ] })");
}

void TestIsfShader::refusesWhatItDoesNotRead()
{
  QFETCH(QByteArray, header);
  const IsfShader shader = shaderOf(header);
  QVERIFY(!shader.isValid());
  QVERIFY(!shader.error().isEmpty());

  // One pass without a target is a plain generator.
  const IsfShader plain = shaderOf(R"({ "PASSES": [ {} ] })");
  QVERIFY(plain.isValid());
  QCOMPARE(plain.passes().size(), 1);
  QVERIFY(plain.buffers().isEmpty());
  QVERIFY(!plain.keepsState());
}

void TestIsfShader::readsPasses()
{
  // The form of version 2 of ISF: each pass says what its image is.
  // The delimiter json: the calculations end with )".
  const IsfShader shader = shaderOf(R"json({
    "INPUTS": [ { "NAME": "quality", "TYPE": "float", "DEFAULT": 0.5 } ],
    "PASSES": [
      { "TARGET": "state", "PERSISTENT": true, "FLOAT": true, "WIDTH": 256, "HEIGHT": "256" },
      { "TARGET": "blurred", "WIDTH": "floor($WIDTH/4.0)", "HEIGHT": "max(8.0, floor($HEIGHT*$quality))",
        "DESCRIPTION": "a smaller copy" },
      { "TARGET": "state" },
      { }
    ]
  })json");
  QVERIFY2(shader.isValid(), qPrintable(shader.error()));
  QVERIFY2(shader.warnings().isEmpty(), qPrintable(shader.warnings().join('\n')));

  QCOMPARE(shader.passes().size(), 4);
  QCOMPARE(shader.passes().at(0).target, QString("state"));
  QCOMPARE(shader.passes().at(1).target, QString("blurred"));
  QCOMPARE(shader.passes().at(2).target, QString("state"));
  QVERIFY(shader.passes().at(3).target.isEmpty());

  // One image per name, in the order it first appears.
  QCOMPARE(shader.buffers().size(), 2);
  const IsfShader::Buffer& state = shader.buffers().at(0);
  QCOMPARE(state.name, QString("state"));
  QVERIFY(state.persistent);
  QVERIFY(state.isFloat);
  QCOMPARE(state.width.evaluate({}), 256.0);
  QCOMPARE(state.height.evaluate({}), 256.0);
  const IsfShader::Buffer& blurred = shader.buffers().at(1);
  QVERIFY(!blurred.persistent);
  QVERIFY(!blurred.isFloat);
  const QHash<QString, double> values = { { "WIDTH", 1000 }, { "HEIGHT", 600 }, { "quality", 0.01 } };
  QCOMPARE(blurred.width.evaluate(values), 250.0);
  QCOMPARE(blurred.height.evaluate(values), 8.0);
  QCOMPARE(blurred.height.variables(), QStringList({ "HEIGHT", "quality" }));

  QVERIFY(shader.keepsState());
  QVERIFY(shader.needsFloat());

  // Without a size, the image has the size of the image of the generator.
  const IsfShader unsized = shaderOf(R"({ "PASSES": [ { "TARGET": "a", "PERSISTENT": true } ] })");
  QVERIFY2(unsized.isValid(), qPrintable(unsized.error()));
  QVERIFY(unsized.buffers().at(0).width.isEmpty());
  QVERIFY(unsized.buffers().at(0).height.isEmpty());
  QVERIFY(unsized.keepsState());
  QVERIFY(!unsized.needsFloat());
  // The last pass draws into a target: that image is the one shown.
  QCOMPARE(unsized.passes().size(), 1);
}

void TestIsfShader::readsPersistentBuffersOfVersion1()
{
  // A list of names.
  const IsfShader list = shaderOf(R"({
    "PERSISTENT_BUFFERS": [ "trail" ],
    "PASSES": [ { "TARGET": "trail" }, { } ]
  })");
  QVERIFY2(list.isValid(), qPrintable(list.error()));
  QCOMPARE(list.buffers().size(), 1);
  QVERIFY(list.buffers().at(0).persistent);
  QVERIFY(!list.buffers().at(0).isFloat);

  // An object giving the size of each, which the pass may replace.
  const IsfShader object = shaderOf(R"({
    "PERSISTENT_BUFFERS": { "trail": { "WIDTH": 64, "HEIGHT": "$HEIGHT/2.0", "FLOAT": true } },
    "PASSES": [ { "TARGET": "trail", "HEIGHT": 32 }, { } ]
  })");
  QVERIFY2(object.isValid(), qPrintable(object.error()));
  const IsfShader::Buffer& trail = object.buffers().at(0);
  QVERIFY(trail.persistent);
  QVERIFY(trail.isFloat);
  QCOMPARE(trail.width.evaluate({}), 64.0);
  QCOMPARE(trail.height.evaluate({ { "HEIGHT", 100 } }), 32.0);

  // A kept image that no pass draws into is ignored.
  const IsfShader unused = shaderOf(R"({ "PERSISTENT_BUFFERS": [ "a" ] })");
  QVERIFY2(unused.isValid(), qPrintable(unused.error()));
  QVERIFY(unused.buffers().isEmpty());
  QVERIFY(!unused.keepsState());
  QCOMPARE(unused.warnings().size(), 1);
}

void TestIsfShader::warnsAboutWhatPassesIgnore()
{
  const IsfShader shader = shaderOf(R"({
    "PASSES": [
      { "TARGET": "a", "PERSISTENT": "yes", "MAIN": "main" },
      { "TARGET": "a", "FLOAT": true },
      { "WIDTH": 4 }
    ]
  })");
  QVERIFY2(shader.isValid(), qPrintable(shader.error()));
  // PERSISTENT that is not true or false, MAIN, the keys of a second pass into a, the size
  // of a pass without target.
  QCOMPARE(shader.warnings().size(), 4);
  QVERIFY(!shader.buffers().at(0).persistent);
  QVERIFY(!shader.buffers().at(0).isFloat);
}

void TestIsfShader::readsTheSimulationKey()
{
  const QByteArray kept = R"("PASSES": [ { "TARGET": "state", "PERSISTENT": true } ])";

  const IsfShader defaults = shaderOf("{ " + kept + " }");
  QCOMPARE(defaults.simulation().rate, 0.0);
  QCOMPARE(defaults.simulation().warmUp, 0);
  QVERIFY(defaults.simulation().blend);

  const IsfShader given = shaderOf("{ " + kept + R"(, "SIMULATION": { "RATE": 30, "WARM_UP": 200, "BLEND": false } })");
  QVERIFY2(given.isValid(), qPrintable(given.error()));
  QVERIFY(given.warnings().isEmpty());
  QCOMPARE(given.simulation().rate, 30.0);
  QCOMPARE(given.simulation().warmUp, 200);
  QVERIFY(!given.simulation().blend);
  QVERIFY(given.simulation().buttonGroups.isEmpty());

  // The buttons Reset and Step go into groups of the inputs, named by their labels.
  const IsfShader grouped = shaderOf("{ " + kept + R"(, "SIMULATION": { "BUTTON_GROUPS": { "reset": "Do It", "step": "More" } },
    "INPUTS": [ { "NAME": "go", "TYPE": "event", "LABEL": "Do It/Go" },
                { "NAME": "level", "TYPE": "float", "LABEL": "More/Level" } ] })");
  QVERIFY2(grouped.isValid(), qPrintable(grouped.error()));
  QVERIFY(grouped.warnings().isEmpty());
  QCOMPARE(grouped.simulation().buttonGroups.value("reset"), QString("do_it"));
  QCOMPARE(grouped.simulation().buttonGroups.value("step"), QString("more"));

  // Faulty values keep their defaults, with a warning each: a group that no input names, and
  // another button than Reset and Step, too.
  const IsfShader faulty = shaderOf("{ " + kept + R"(, "SIMULATION": { "RATE": 0, "WARM_UP": 2.5, "BLEND": 1, "SPEED": 2,
    "BUTTON_GROUPS": { "reset": "Nowhere", "speed": "Nowhere" } } })");
  QVERIFY2(faulty.isValid(), qPrintable(faulty.error()));
  QCOMPARE(faulty.warnings().size(), 6);
  QVERIFY(faulty.simulation().buttonGroups.isEmpty());
  const IsfShader notAnObject = shaderOf("{ " + kept + R"(, "SIMULATION": { "BUTTON_GROUPS": "Pattern" } })");
  QCOMPARE(notAnObject.warnings().size(), 1);
  QCOMPARE(faulty.simulation().rate, 0.0);
  QCOMPARE(faulty.simulation().warmUp, 0);
  QVERIFY(faulty.simulation().blend);

  // Without a kept image, there is nothing to simulate.
  const IsfShader still = shaderOf(R"({ "SIMULATION": { "RATE": 30 } })");
  QVERIFY2(still.isValid(), qPrintable(still.error()));
  QCOMPARE(still.warnings().size(), 1);
  QCOMPARE(still.simulation().rate, 0.0);
}

void TestIsfShader::computesSizes_data()
{
  QTest::addColumn<QString>("text");
  QTest::addColumn<double>("expected");
  // Sizes found in the files of Vidvox, for an image of 1000 × 600 and an input of 0.5.
  QTest::newRow("number") << "1" << 1.0;
  QTest::newRow("quarter") << "floor($WIDTH/4.0)" << 250.0;
  QTest::newRow("third") << "$HEIGHT/3.0" << 200.0;
  QTest::newRow("spaces") << "max($WIDTH / 27.0, 1.0)" << 1000.0 / 27.0;
  QTest::newRow("nested") << "floor($WIDTH*min((0.8),1.0))" << 800.0;
  QTest::newRow("input") << "max(8.0,floor($WIDTH*$quality))" << 500.0;
  QTest::newRow("at least one") << "max(floor($WIDTH*0.0002),1.0)" << 1.0;
  // The rest of the grammar.
  QTest::newRow("priority") << "1 + 2 * 3 - 4 / 2" << 5.0;
  QTest::newRow("negation") << "-(2 - 5) * -1" << -3.0;
  QTest::newRow("ceil, round, abs") << "ceil(0.2) + round(1.5) + abs(-3)" << 6.0;
  QTest::newRow("exponent") << "1.5e2" << 150.0;
}

void TestIsfShader::computesSizes()
{
  QFETCH(QString, text);
  QFETCH(double, expected);
  QString error;
  const IsfExpression expression = IsfExpression::parse(text, { "WIDTH", "HEIGHT", "quality" }, &error);
  QVERIFY2(error.isEmpty(), qPrintable(error));
  QVERIFY(!expression.isEmpty());
  QCOMPARE(expression.evaluate({ { "WIDTH", 1000 }, { "HEIGHT", 600 }, { "quality", 0.5 } }), expected);
}

void TestIsfShader::refusesUnreadableSizes_data()
{
  QTest::addColumn<QString>("text");
  QTest::newRow("empty") << "";
  QTest::newRow("unknown variable") << "$SIZE";
  QTest::newRow("dollar alone") << "$ * 2";
  QTest::newRow("unknown function") << "sqrt($WIDTH)";
  QTest::newRow("function without parenthesis") << "floor $WIDTH";
  QTest::newRow("too few values") << "max($WIDTH)";
  QTest::newRow("too many values") << "floor($WIDTH, 2)";
  QTest::newRow("parenthesis not closed") << "($WIDTH / 2";
  QTest::newRow("ends too soon") << "$WIDTH /";
  QTest::newRow("left over") << "$WIDTH 2";
  QTest::newRow("two points") << "1.2.3";
  QTest::newRow("too deep") << QString(100, '(') + "1" + QString(100, ')');
}

void TestIsfShader::refusesUnreadableSizes()
{
  QFETCH(QString, text);
  QString error;
  const IsfExpression expression = IsfExpression::parse(text, { "WIDTH", "HEIGHT" }, &error);
  QVERIFY(!error.isEmpty());
  QVERIFY(expression.isEmpty());
}

void TestIsfShader::warnsAboutUnknownKeys()
{
  const IsfShader shader = shaderOf(R"({
    "ISFVSN": "2", "CREDIT": "MapMap", "CATEGORIES": ["Generator"],
    "LATER_KEY": 1,
    "INPUTS": [ { "NAME": "a", "TYPE": "bool", "FLAGS": "button", "UNIT": "furlongs" } ]
  })", "#version 150\nvoid main() { gl_FragColor = vec4(1.0); }\n");
  QVERIFY2(shader.isValid(), qPrintable(shader.error()));
  // LATER_KEY, FLAGS, the unit and the #version line.
  QCOMPARE(shader.warnings().size(), 4);
  QVERIFY(!shader.code().contains("#version"));
}

void TestIsfShader::namesGeneratorsAfterTheirFiles()
{
  QCOMPARE(IsfShader::nameFromFileName("checker.fs"), QString("Checker"));
  QCOMPARE(IsfShader::nameFromFileName("color-wheel.fs"), QString("Color Wheel"));
  QCOMPARE(IsfShader::nameFromFileName("Noise_Field.fs"), QString("Noise Field"));
  QCOMPARE(IsfShader::nameFromFileName("CMYK halftone.fs"), QString("CMYK Halftone"));
  QCOMPARE(IsfShader::nameFromFileName("rgb-shift.fs"), QString("RGB Shift"));
  QCOMPARE(IsfShader::nameFromFileName("hsv-to-rgb.fs"), QString("HSV To RGB"));
}

void TestIsfShader::knowsWhenTheImageChangesWithTime()
{
  QVERIFY(!shaderOf("{}").readsTime());
  QVERIFY(shaderOf("{}", "void main() { gl_FragColor = vec4(fract(TIME)); }\n").readsTime());
  QVERIFY(shaderOf("{}", "void main() { gl_FragColor = vec4(float(FRAMEINDEX)); }\n").readsTime());
  QVERIFY(!shaderOf("{}", "float TIMEOUT = 1.0;\nvoid main() { gl_FragColor = vec4(TIMEOUT); }\n").readsTime());
}

void TestIsfShader::hashesTheWholeText()
{
  const IsfShader a = shaderOf("{}");
  const IsfShader b = shaderOf("{}", "void main() { gl_FragColor = vec4(0.5); }\n");
  QCOMPARE(a.hash().size(), 64);
  QVERIFY(a.hash() != b.hash());
  QCOMPARE(shaderOf("{}").hash(), a.hash());
}

void TestIsfShader::shippedTextsCanBeTranslated()
{
  // Every text of a shipped shader shown to the user is in ShaderStrings.cpp: run
  // scripts/extract-shader-strings.py after changing a shipped shader.
  const QStringList known = ShaderLibrary::shippedTexts();
  const QDir folder(QStringLiteral(MAPMAP_SHADERS_SOURCE_DIR));
  const QStringList files = folder.entryList({ "*.fs" }, QDir::Files);
  QVERIFY(!files.isEmpty());
  for (const QString& file : files)
  {
    const IsfShader shader = IsfShader::fromFile(folder.filePath(file), ShaderLibrary::SHIPPED_ID_PREFIX + file);
    QVERIFY2(shader.isValid(), qPrintable(shader.error()));
    QVERIFY2(shader.warnings().isEmpty(), qPrintable(shader.warnings().join("\n")));
    QStringList texts = { shader.name(), shader.description() };
    if (shader.isEffect() && !shader.categories().isEmpty())
      texts << shader.categories().first();
    for (const IsfShader::Group& group : shader.groups())
      texts << group.label;
    for (const IsfShader::Input& input : shader.inputs())
    {
      texts << input.setting.label() << input.setting.description();
      for (const SettingOption& option : input.setting.options())
        texts << option.label;
    }
    for (const QString& text : std::as_const(texts))
      QVERIFY2(text.isEmpty() || known.contains(text),
               qPrintable(QString("%1: \"%2\" is not in ShaderStrings.cpp").arg(file, text)));
  }
}

void TestIsfShader::readsCategories()
{
  const IsfShader shader = shaderOf(R"({
    "CATEGORIES": [ " Keying ", "", "Color" ],
    "INPUTS": [ { "NAME": "inputImage", "TYPE": "image" } ]
  })");
  QVERIFY2(shader.isValid(), qPrintable(shader.error()));
  QCOMPARE(shader.categories(), QStringList({ "Keying", "Color" }));
  QVERIFY(shaderOf(R"({ "INPUTS": [] })").categories().isEmpty());
}

void TestIsfShader::readsEffects()
{
  const IsfShader shader = shaderOf(R"({
    "INPUTS": [
      { "NAME": "inputImage", "TYPE": "image" },
      { "NAME": "amount", "TYPE": "float", "DEFAULT": 0.5 }
    ]
  })", "void main() { gl_FragColor = IMG_THIS_PIXEL(inputImage) * amount; }\n");
  QVERIFY2(shader.isValid(), qPrintable(shader.error()));
  QVERIFY(shader.isEffect());
  QVERIFY(!shader.readsFragCoord());
  // The image is given by MapMap: it is not a setting.
  QCOMPARE(shader.inputs().size(), 1);
  QCOMPARE(shader.inputs().at(0).name, QString("amount"));

  QVERIFY(!shaderOf(R"({ "INPUTS": [ { "NAME": "amount", "TYPE": "float" } ] })").isEffect());
}

void TestIsfShader::refusesWhatEffectsDoNotRead_data()
{
  QTest::addColumn<QByteArray>("header");
  QTest::addColumn<QByteArray>("body");
  const QByteArray plain = "void main() { gl_FragColor = IMG_THIS_PIXEL(inputImage); }\n";
  const QByteArray image = R"({ "NAME": "inputImage", "TYPE": "image" })";
  QTest::newRow("two images") << QByteArray(R"({ "INPUTS": [ )" + image + R"(, { "NAME": "mask", "TYPE": "image" } ] })") << plain;
  QTest::newRow("two inputImage") << QByteArray(R"({ "INPUTS": [ )" + image + ", " + image + R"( ] })") << plain;
  QTest::newRow("audio input") << QByteArray(R"({ "INPUTS": [ )" + image + R"(, { "NAME": "sound", "TYPE": "audio" } ] })") << plain;
  QTest::newRow("event input") << QByteArray(R"({ "INPUTS": [ )" + image + R"(, { "NAME": "flash", "TYPE": "event" } ] })") << plain;
  QTest::newRow("time") << QByteArray(R"({ "INPUTS": [ )" + image + R"( ] })")
                        << QByteArray("void main() { gl_FragColor = IMG_THIS_PIXEL(inputImage) * fract(TIME); }\n");
  QTest::newRow("frame index") << QByteArray(R"({ "INPUTS": [ )" + image + R"( ] })")
                               << QByteArray("void main() { gl_FragColor = vec4(float(FRAMEINDEX)); }\n");
  QTest::newRow("generators") << QByteArray(R"({ "INPUTS": [ )" + image + R"( ],
                                   "GENERATORS": [ { "NAME": "t", "TYPE": "time_base" } ] })") << plain;
  QTest::newRow("name of MapMap") << QByteArray(R"({ "INPUTS": [ )" + image + R"(, { "NAME": "mm_rect", "TYPE": "float" } ] })") << plain;
  QTest::newRow("several passes") << QByteArray(R"({ "INPUTS": [ )" + image + R"( ], "PASSES": [ { "TARGET": "a" }, {} ] })")
                                  << plain;
  QTest::newRow("kept image") << QByteArray(R"({ "INPUTS": [ )" + image + R"( ], "PERSISTENT_BUFFERS": [ "a" ],
                                   "PASSES": [ { "TARGET": "a" } ] })") << plain;
}

void TestIsfShader::refusesWhatEffectsDoNotRead()
{
  QFETCH(QByteArray, header);
  QFETCH(QByteArray, body);
  const IsfShader shader = shaderOf(header, body);
  QVERIFY(!shader.isValid());
  QVERIFY(!shader.error().isEmpty());
}

void TestIsfShader::notesTheReadingOfTheScreenPosition()
{
  const IsfShader shader = shaderOf(R"({ "INPUTS": [ { "NAME": "inputImage", "TYPE": "image" } ] })",
                                    "void main() { gl_FragColor = vec4(gl_FragCoord.x); }\n");
  QVERIFY2(shader.isValid(), qPrintable(shader.error()));
  QVERIFY(shader.readsFragCoord());
}

void TestIsfShader::knowsWhenAnEffectReadsOnlyItsPixel_data()
{
  QTest::addColumn<QByteArray>("body");
  QTest::addColumn<bool>("onlyItsPixel");
  QTest::newRow("this pixel") << QByteArray("void main() { gl_FragColor = IMG_THIS_PIXEL(inputImage); }\n") << true;
  QTest::newRow("this pixel, spaces")
      << QByteArray("void main() { gl_FragColor = 1.0 - IMG_THIS_PIXEL( inputImage ); }\n") << true;
  QTest::newRow("this normalized pixel")
      << QByteArray("void main() { gl_FragColor = IMG_THIS_NORM_PIXEL(inputImage); }\n") << true;
  QTest::newRow("this pixel and its position")
      << QByteArray("void main() { gl_FragColor = IMG_THIS_PIXEL(inputImage) * isf_FragNormCoord.x; }\n") << true;
  QTest::newRow("no read") << QByteArray("void main() { gl_FragColor = vec4(1.0); }\n") << true;
  QTest::newRow("another pixel")
      << QByteArray("void main() { gl_FragColor = IMG_NORM_PIXEL(inputImage, isf_FragNormCoord * 0.5); }\n") << false;
  QTest::newRow("a pixel in pixels")
      << QByteArray("void main() { gl_FragColor = IMG_PIXEL(inputImage, vec2(1.0)); }\n") << false;
  QTest::newRow("this pixel and another")
      << QByteArray("void main() { gl_FragColor = IMG_THIS_PIXEL(inputImage)"
                    " + IMG_NORM_PIXEL(inputImage, vec2(0.5)); }\n") << false;
  QTest::newRow("its size")
      << QByteArray("void main() { gl_FragColor = IMG_THIS_PIXEL(inputImage) * IMG_SIZE(inputImage).x; }\n") << false;
  QTest::newRow("the screen position")
      << QByteArray("void main() { gl_FragColor = IMG_THIS_PIXEL(inputImage) * gl_FragCoord.x; }\n") << false;
}

void TestIsfShader::knowsWhenAnEffectReadsOnlyItsPixel()
{
  QFETCH(QByteArray, body);
  QFETCH(bool, onlyItsPixel);
  const IsfShader shader = shaderOf(R"({ "INPUTS": [ { "NAME": "inputImage", "TYPE": "image" } ] })", body);
  QVERIFY2(shader.isValid(), qPrintable(shader.error()));
  QCOMPARE(shader.readsOnlyItsPixel(), onlyItsPixel);
}

void TestIsfShader::shippedColorEffectsReadOnlyTheirPixel()
{
  // The effects a group of layers takes: those that give the same image on every layer.
  const QStringList colorEffects = { "color-adjustment.fs", "colorize.fs", "invert.fs",
                                     "luma-key.fs", "posterize.fs", "threshold.fs" };
  const QDir folder(QStringLiteral(MAPMAP_SHADERS_SOURCE_DIR));
  int effects = 0;
  for (const QString& file : folder.entryList({ "*.fs" }, QDir::Files))
  {
    const IsfShader shader = IsfShader::fromFile(folder.filePath(file), ShaderLibrary::SHIPPED_ID_PREFIX + file);
    if (!shader.isEffect())
      continue;
    effects++;
    QVERIFY2(shader.readsOnlyItsPixel() == colorEffects.contains(file), qPrintable(file));
  }
  QCOMPARE(effects, 12);
}

void TestIsfShader::readsWhatAnEffectReads_data()
{
  QTest::addColumn<QByteArray>("keys");
  QTest::addColumn<int>("wrap");
  QTest::addColumn<int>("extent");
  QTest::newRow("no key") << QByteArray() << int(IsfShader::ClampToBorder) << int(IsfShader::PartExtent);
  QTest::newRow("transparent") << QByteArray(R"(, "GL_TEXTURE_WRAP": "CLAMP_TO_BORDER")")
                               << int(IsfShader::ClampToBorder) << int(IsfShader::PartExtent);
  QTest::newRow("edge") << QByteArray(R"(, "GL_TEXTURE_WRAP": "CLAMP_TO_EDGE")")
                        << int(IsfShader::ClampToEdge) << int(IsfShader::PartExtent);
  QTest::newRow("repeat") << QByteArray(R"(, "GL_TEXTURE_WRAP": "REPEAT")")
                          << int(IsfShader::Repeat) << int(IsfShader::PartExtent);
  QTest::newRow("mirrored repeat") << QByteArray(R"(, "GL_TEXTURE_WRAP": "MIRRORED_REPEAT")")
                                   << int(IsfShader::MirroredRepeat) << int(IsfShader::PartExtent);
  QTest::newRow("part") << QByteArray(R"(, "EXTENT": "part")") << int(IsfShader::ClampToBorder)
                        << int(IsfShader::PartExtent);
  QTest::newRow("source and repeat") << QByteArray(R"(, "EXTENT": "source", "GL_TEXTURE_WRAP": "REPEAT")")
                                     << int(IsfShader::Repeat) << int(IsfShader::SourceExtent);
}

void TestIsfShader::readsWhatAnEffectReads()
{
  QFETCH(QByteArray, keys);
  QFETCH(int, wrap);
  QFETCH(int, extent);
  const IsfShader shader = shaderOf(R"({ "INPUTS": [ { "NAME": "inputImage", "TYPE": "image")" + keys + " } ] }",
                                    "void main() { gl_FragColor = IMG_THIS_PIXEL(inputImage); }\n");
  QVERIFY2(shader.isValid(), qPrintable(shader.error()));
  QVERIFY2(shader.warnings().isEmpty(), qPrintable(shader.warnings().join("\n")));
  QCOMPARE(int(shader.textureWrap()), wrap);
  QCOMPARE(int(shader.extent()), extent);
}

void TestIsfShader::readsTheShapeOfTheImage()
{
  const QByteArray code = "void main() { gl_FragColor = vec4(1.0); }\n";

  // Square by default, as a shader of other software expects.
  const IsfShader plain = shaderOf(R"({ "INPUTS": [] })", code);
  QVERIFY2(plain.isValid(), qPrintable(plain.error()));
  QVERIFY(!plain.hasRectangularImage());

  const IsfShader rectangle = shaderOf(R"({ "IMAGE_SHAPE": "rectangle", "INPUTS": [] })", code);
  QVERIFY2(rectangle.warnings().isEmpty(), qPrintable(rectangle.warnings().join("\n")));
  QVERIFY(rectangle.hasRectangularImage());

  const IsfShader square = shaderOf(R"({ "IMAGE_SHAPE": "square", "INPUTS": [] })", code);
  QVERIFY2(square.warnings().isEmpty(), qPrintable(square.warnings().join("\n")));
  QVERIFY(!square.hasRectangularImage());

  // An unknown value or a number: square, with a warning.
  for (const QByteArray& value : { QByteArray("\"Rectangle\""), QByteArray("2") })
  {
    const IsfShader unknown = shaderOf(R"({ "IMAGE_SHAPE": )" + value + R"(, "INPUTS": [] })", code);
    QVERIFY2(unknown.isValid(), qPrintable(unknown.error()));
    QCOMPARE(unknown.warnings().size(), 1);
    QVERIFY(!unknown.hasRectangularImage());
  }
}

void TestIsfShader::ignoresUnknownImageKeys()
{
  // An unknown value, a value of the wrong case, a value that is not a text, an unknown key:
  // each ignored with a warning, and the effect still works as without them.
  const IsfShader shader = shaderOf(R"({ "INPUTS": [ { "NAME": "inputImage", "TYPE": "image",
      "GL_TEXTURE_WRAP": "CLAMP", "EXTENT": "Source", "FILTER": "LINEAR" } ] })",
                                    "void main() { gl_FragColor = IMG_THIS_PIXEL(inputImage); }\n");
  QVERIFY2(shader.isValid(), qPrintable(shader.error()));
  QCOMPARE(shader.warnings().size(), 3);
  QCOMPARE(int(shader.textureWrap()), int(IsfShader::ClampToBorder));
  QCOMPARE(int(shader.extent()), int(IsfShader::PartExtent));
  QVERIFY(shader.warnings().join("\n").contains("FILTER"));
  QVERIFY(shader.warnings().join("\n").contains("CLAMP"));

  const IsfShader number = shaderOf(R"({ "INPUTS": [ { "NAME": "inputImage", "TYPE": "image", "EXTENT": 1 } ] })",
                                    "void main() { gl_FragColor = IMG_THIS_PIXEL(inputImage); }\n");
  QVERIFY2(number.isValid(), qPrintable(number.error()));
  QCOMPARE(number.warnings().size(), 1);
  QCOMPARE(int(number.extent()), int(IsfShader::PartExtent));
}

namespace {

/// Inputs of every kind, which the conditions of the tests read.
const char* const CONDITION_INPUTS = R"(
      { "NAME": "amount", "TYPE": "float", "MIN": 0.0, "MAX": 2.0, "DEFAULT": 0.0 },
      { "NAME": "count", "TYPE": "long", "MIN": 1, "MAX": 10, "DEFAULT": 4 },
      { "NAME": "flag", "TYPE": "bool", "DEFAULT": false },
      { "NAME": "shape", "TYPE": "long", "VALUES": [0, 1, 2], "LABELS": ["Linear", "Radial", "Conic"], "DEFAULT": 0 },
      { "NAME": "tint", "TYPE": "color", "DEFAULT": [1.0, 0.0, 0.0, 1.0] },
      { "NAME": "center", "TYPE": "point2D", "DEFAULT": [0.5, 0.5] },
      { "NAME": "flash", "TYPE": "event" })";

/// Puts the settings of every input of a shader in a group, as a generator does.
void addSettings(const IsfShader& shader, SettingGroup* group)
{
  for (const IsfShader::Input& input : shader.inputs())
    group->addSetting(input.setting);
}

} // namespace

void TestIsfShader::readsActiveConditions()
{
  // The conditions may name inputs declared after them.
  const IsfShader shader = shaderOf(QByteArray(R"({ "INPUTS": [
      { "NAME": "on_flag", "TYPE": "float", "ACTIVE_IF": { "flag": true } },
      { "NAME": "off_flag", "TYPE": "float", "ACTIVE_IF": { "flag": false } },
      { "NAME": "round", "TYPE": "float", "ACTIVE_IF": { "shape": ["radial", "conic"] } },
      { "NAME": "conic", "TYPE": "float", "ACTIVE_IF": { "shape": "conic" } },
      { "NAME": "few", "TYPE": "float", "ACTIVE_IF": { "count": { "MIN": 2, "MAX": 8 } } },
      { "NAME": "moving", "TYPE": "float", "ACTIVE_IF": { "amount": { "ABOVE": 0, "BELOW": 2 } } },
      { "NAME": "both", "TYPE": "float", "ACTIVE_IF": { "flag": true, "amount": { "ABOVE": 0 } } },
    )") + CONDITION_INPUTS + R"( ] })");
  QVERIFY2(shader.isValid(), qPrintable(shader.error()));
  QVERIFY2(shader.warnings().isEmpty(), qPrintable(shader.warnings().join("\n")));

  SettingGroup group;
  addSettings(shader, &group);
  auto active = [&group](const char* name) { return group.find(name)->isActive(); };
  QVERIFY(!active("on_flag"));
  QVERIFY(active("off_flag"));
  QVERIFY(!active("round"));
  QVERIFY(!active("conic"));
  QVERIFY(active("few"));
  QVERIFY(!active("moving"));
  QVERIFY(!active("both"));

  group.find("flag")->setValue(true);
  group.find("shape")->setValue("radial");
  group.find("count")->setValue(9);
  group.find("amount")->setValue(1.0);
  QVERIFY(active("on_flag"));
  QVERIFY(!active("off_flag"));
  QVERIFY(active("round"));
  QVERIFY(!active("conic"));
  QVERIFY(!active("few"));
  QVERIFY(active("moving"));
  QVERIFY(active("both"));

  group.find("amount")->setValue(2.0);
  QVERIFY(!active("moving"));
  QVERIFY(active("both"));
}

void TestIsfShader::readsActiveConditionsOfGroups()
{
  const IsfShader shader = shaderOf(QByteArray(R"({ "INPUTS": [
      { "NAME": "red", "TYPE": "bool", "LABEL": "Channels/Red" },
      { "NAME": "green", "TYPE": "bool", "LABEL": "Channels/Green", "ACTIVE_IF": { "amount": { "ABOVE": 0 } } },
    )") + CONDITION_INPUTS + R"( ],
    "GROUPS": [ { "LABEL": "Channels", "ACTIVE_IF": { "flag": false } } ] })");
  QVERIFY2(shader.isValid(), qPrintable(shader.error()));
  QVERIFY2(shader.warnings().isEmpty(), qPrintable(shader.warnings().join("\n")));

  SettingGroup group;
  addSettings(shader, &group);
  QVERIFY(group.find("red")->isActive());
  QVERIFY(!group.find("green")->isActive());
  // Both the condition of the group and that of the input must hold.
  group.find("amount")->setValue(1.0);
  QVERIFY(group.find("green")->isActive());
  group.find("flag")->setValue(true);
  QVERIFY(!group.find("red")->isActive());
  QVERIFY(!group.find("green")->isActive());
}

void TestIsfShader::ignoresFaultyActiveConditions_data()
{
  QTest::addColumn<QByteArray>("condition");

  QTest::newRow("not an object") << QByteArray("true");
  QTest::newRow("unknown input") << QByteArray(R"({ "nothing": true })");
  QTest::newRow("itself") << QByteArray(R"({ "target": { "MIN": 0 } })");
  QTest::newRow("colour") << QByteArray(R"({ "tint": true })");
  QTest::newRow("point") << QByteArray(R"({ "center": true })");
  QTest::newRow("event") << QByteArray(R"({ "flash": true })");
  QTest::newRow("boolean given a number") << QByteArray(R"({ "flag": 1 })");
  QTest::newRow("boolean given bounds") << QByteArray(R"({ "flag": { "ABOVE": 0 } })");
  QTest::newRow("unknown option") << QByteArray(R"({ "shape": "square" })");
  QTest::newRow("option given a number") << QByteArray(R"({ "shape": [1] })");
  QTest::newRow("choice given bounds") << QByteArray(R"({ "shape": { "MIN": 1 } })");
  QTest::newRow("number given a Boolean") << QByteArray(R"({ "amount": true })");
  QTest::newRow("unknown bound") << QByteArray(R"({ "amount": { "AT_LEAST": 1 } })");
  QTest::newRow("bound not a number") << QByteArray(R"({ "amount": { "MIN": "one" } })");
  QTest::newRow("above the maximum") << QByteArray(R"({ "amount": { "MIN": 3 } })");
  QTest::newRow("at the maximum, excluded") << QByteArray(R"({ "amount": { "ABOVE": 2 } })");
  QTest::newRow("below the minimum") << QByteArray(R"({ "count": { "MAX": 0 } })");
  QTest::newRow("crossed bounds") << QByteArray(R"({ "amount": { "MIN": 1, "BELOW": 1 } })");
  QTest::newRow("one fault among good conditions") << QByteArray(R"({ "flag": true, "nothing": true })");
}

void TestIsfShader::ignoresFaultyActiveConditions()
{
  QFETCH(QByteArray, condition);
  const IsfShader shader = shaderOf(QByteArray(R"({ "INPUTS": [
      { "NAME": "target", "TYPE": "float", "LABEL": "Options/Target", "ACTIVE_IF": )") + condition + R"( },
      { "NAME": "member", "TYPE": "float", "LABEL": "Options/Member" },
    )" + CONDITION_INPUTS + R"( ],
    "GROUPS": [ { "LABEL": "Options", "ACTIVE_IF": )" + condition + R"( } ] })");
  // The shader is read: only the condition is ignored, once for the input, once for the group.
  QVERIFY2(shader.isValid(), qPrintable(shader.error()));
  QCOMPARE(shader.warnings().size(), 2);
  QVERIFY(inputOf(shader, "target")->setting.activeConditions().isEmpty());
  QVERIFY(inputOf(shader, "member")->setting.activeConditions().isEmpty());
}

void TestIsfShader::readsPresets()
{
  const IsfShader shader = shaderOf(QByteArray(R"({ "INPUTS": [
      { "NAME": "look", "TYPE": "long", "VALUES": [0, 1, 2], "LABELS": ["Calm", "Wild", "Custom"],
        "PRESETS": [ { "amount": 0.5, "count": 2, "flag": false, "center": [0.2, 0.8] },
                     { "amount": 2.0, "count": 9, "flag": true, "center": [0.6, 0.1] }, {} ] },
    )") + CONDITION_INPUTS + " ] }");
  QVERIFY2(shader.isValid(), qPrintable(shader.error()));
  QVERIFY2(shader.warnings().isEmpty(), qPrintable(shader.warnings().join("; ")));

  const IsfShader::Input* look = inputOf(shader, "look");
  QCOMPARE(look->presets.size(), 3);
  QCOMPARE(look->presets.at(0).value("amount").toDouble(), 0.5);
  QCOMPARE(look->presets.at(1).value("count").toDouble(), 9.0);
  QCOMPARE(look->presets.at(0).value("flag"), QVariant(false));
  QCOMPARE(look->presets.at(1).value("flag"), QVariant(true));
  QCOMPARE(look->presets.at(0).value("center").toPointF(), QPointF(0.2, 0.8));
  QCOMPARE(look->presets.at(1).value("center").toPointF(), QPointF(0.6, 0.1));
  // The option of the user's own values names no input.
  QVERIFY(look->presets.at(2).isEmpty());
  // The values are saved, not the choice, which follows them.
  QVERIFY(!look->setting.isStored());
  QVERIFY(inputOf(shader, "amount")->setting.isStored());
}

void TestIsfShader::ignoresFaultyPresets_data()
{
  QTest::addColumn<QByteArray>("presets");

  QTest::newRow("not a list") << QByteArray(R"({ "amount": 1.0 })");
  QTest::newRow("too few") << QByteArray(R"([ { "amount": 1.0 }, {} ])");
  QTest::newRow("not objects") << QByteArray(R"([ 1.0, 2.0, {} ])");
  QTest::newRow("unknown input") << QByteArray(R"([ { "nothing": 1.0 }, { "nothing": 2.0 }, {} ])");
  QTest::newRow("itself") << QByteArray(R"([ { "look": 1 }, { "look": 0 }, {} ])");
  QTest::newRow("a choice") << QByteArray(R"([ { "shape": 1 }, { "shape": 0 }, {} ])");
  QTest::newRow("a colour") << QByteArray(R"([ { "tint": 1.0 }, { "tint": 0.0 }, {} ])");
  QTest::newRow("a point given a number") << QByteArray(R"([ { "center": 1.0 }, { "center": 0.0 }, {} ])");
  QTest::newRow("a point given three numbers") << QByteArray(R"([ { "center": [0, 1, 2] }, { "center": [0, 1] }, {} ])");
  QTest::newRow("a point given words") << QByteArray(R"([ { "center": ["a", "b"] }, { "center": [0, 1] }, {} ])");
  QTest::newRow("an event") << QByteArray(R"([ { "flash": true }, { "flash": false }, {} ])");
  QTest::newRow("above the maximum") << QByteArray(R"([ { "amount": 1.0 }, { "amount": 3.0 }, {} ])");
  QTest::newRow("below the minimum") << QByteArray(R"([ { "count": 0 }, { "count": 2 }, {} ])");
  QTest::newRow("number given a switch") << QByteArray(R"([ { "amount": true }, { "amount": 1.0 }, {} ])");
  QTest::newRow("switch given a number") << QByteArray(R"([ { "flag": 1 }, { "flag": 0 }, {} ])");
  QTest::newRow("other inputs") << QByteArray(R"([ { "amount": 1.0 }, { "count": 2 }, {} ])");
  QTest::newRow("no option of one's own") << QByteArray(R"([ { "amount": 0.5 }, { "amount": 1.0 }, { "amount": 2.0 } ])");
  QTest::newRow("two options of one's own") << QByteArray(R"([ { "amount": 0.5 }, {}, {} ])");
  QTest::newRow("no preset") << QByteArray(R"([ {}, {}, {} ])");
}

void TestIsfShader::ignoresFaultyPresets()
{
  QFETCH(QByteArray, presets);
  const IsfShader shader = shaderOf(QByteArray(R"({ "INPUTS": [
      { "NAME": "look", "TYPE": "long", "VALUES": [0, 1, 2], "LABELS": ["Calm", "Wild", "Custom"],
        "PRESETS": )") + presets + " },\n" + CONDITION_INPUTS + " ] }");
  // The shader is read: only the presets are ignored, and the input is a choice as any other.
  QVERIFY2(shader.isValid(), qPrintable(shader.error()));
  QCOMPARE(shader.warnings().size(), 1);
  QVERIFY(inputOf(shader, "look")->presets.isEmpty());
  QVERIFY(inputOf(shader, "look")->setting.isStored());

  // Neither are they read for an effect, nor for an input that is not a choice.
  const IsfShader effect = shaderOf(QByteArray(R"({ "INPUTS": [
      { "NAME": "inputImage", "TYPE": "image" },
      { "NAME": "look", "TYPE": "long", "VALUES": [0, 1], "LABELS": ["Calm", "Custom"], "PRESETS": [ { "amount": 1.0 }, {} ] },
      { "NAME": "amount", "TYPE": "float", "MIN": 0.0, "MAX": 2.0 } ] })"));
  QVERIFY2(effect.isValid(), qPrintable(effect.error()));
  QCOMPARE(effect.warnings().size(), 1);
  QVERIFY(inputOf(effect, "look")->presets.isEmpty());
  const IsfShader number = shaderOf(QByteArray(R"({ "INPUTS": [
      { "NAME": "look", "TYPE": "long", "MIN": 0, "MAX": 1, "PRESETS": [ { "amount": 1.0 }, {} ] },
      { "NAME": "amount", "TYPE": "float", "MIN": 0.0, "MAX": 2.0 } ] })"));
  QVERIFY2(number.isValid(), qPrintable(number.error()));
  QCOMPARE(number.warnings().size(), 1);
  QVERIFY(inputOf(number, "look")->presets.isEmpty());
}
