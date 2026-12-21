/*
 * TestSettingFormat.cpp
 *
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

#include "TestSettingFormat.h"

#include <QtTest>

#include "SettingFormat.h"

using namespace mmp;

namespace {

/// The no-break space written before most units.
const QString NBSP = QString(QChar(0x00A0));

const QLocale FRENCH(QLocale::French, QLocale::Canada);
const QLocale ENGLISH(QLocale::English, QLocale::UnitedStates);

/// An opacity as declared by Element: 0..1 shown in %, no step.
SettingInfo opacity()
{
  return SettingInfo::number("opacity", "Opacity").bounds(0.0, 1.0)
      .unit(SettingInfo::Percent).displayScale(100.0);
}

} // namespace

void TestSettingFormat::decimalsFollowStep()
{
  QCOMPARE(SettingFormat::decimals(opacity()), 0);
  QCOMPARE(SettingFormat::decimals(SettingInfo::number("f", "F").step(0.1)), 1);
  QCOMPARE(SettingFormat::decimals(SettingInfo::number("f", "F").step(0.01)), 2);
  QCOMPARE(SettingFormat::decimals(SettingInfo::number("f", "F").step(5)), 0);
  QCOMPARE(SettingFormat::decimals(SettingInfo::integer("n", "N").step(0.5)), 0);
  // Finer steps show what they need, up to four decimals.
  QCOMPARE(SettingFormat::decimals(SettingInfo::number("f", "F").step(0.001)), 3);
  QCOMPARE(SettingFormat::decimals(SettingInfo::number("f", "F").step(0.25)), 2);
  QCOMPARE(SettingFormat::decimals(SettingInfo::number("f", "F").step(0.0005)), 4);
  QCOMPARE(SettingFormat::decimals(SettingInfo::number("f", "F").step(0.00001)), 4);
  QCOMPARE(SettingFormat::formatNumber(0.037, SettingInfo::number("f", "F").step(0.001), ENGLISH), QString("0.037"));
  // A 0..1 value shown in % with a step of 0.001 shows one decimal: 0.1 %.
  QCOMPARE(SettingFormat::decimals(opacity().step(0.001)), 1);
  // An open number without a unit shows tenths.
  QCOMPARE(SettingFormat::decimals(SettingInfo::number("x", "X")), 1);
}

void TestSettingFormat::unitsInFrenchAndEnglish()
{
  QCOMPARE(SettingFormat::formatNumber(70, opacity(), FRENCH), QString("70") + NBSP + "%");
  QCOMPARE(SettingFormat::formatNumber(70, opacity(), ENGLISH), QString("70%"));

  const SettingInfo angle = SettingInfo::number("a", "A").step(1).unit(SettingInfo::Degrees);
  QCOMPARE(SettingFormat::formatNumber(12, angle, FRENCH), QString("12") + QChar(0x00B0));
  QCOMPARE(SettingFormat::formatNumber(12, angle, ENGLISH), QString("12") + QChar(0x00B0));

  const SettingInfo frequency = SettingInfo::number("f", "F").step(0.1).unit(SettingInfo::Hertz);
  QCOMPARE(SettingFormat::formatNumber(2.4, frequency, FRENCH), QString("2,4") + NBSP + "Hz");
  QCOMPARE(SettingFormat::formatNumber(2.4, frequency, ENGLISH), QString("2.4") + NBSP + "Hz");

  const SettingInfo rotation = SettingInfo::number("r", "R").step(0.1).unit(SettingInfo::RevolutionsPerMinute);
  QCOMPARE(SettingFormat::formatNumber(5, rotation, ENGLISH), QString("5.0") + NBSP + "rpm");
  double parsed = 0;
  QVERIFY(SettingFormat::parseNumber("12 rpm", rotation, &parsed, ENGLISH));
  QCOMPARE(parsed, 12.0);

  // Something that repeats, such as stripes going by, without turning.
  const SettingInfo pace = SettingInfo::number("p", "P").step(0.1).unit(SettingInfo::PerMinute);
  QCOMPARE(SettingFormat::formatNumber(6, pace, ENGLISH), QString("6.0") + NBSP + "/min");
  QCOMPARE(SettingFormat::formatNumber(6, pace, FRENCH), QString("6,0") + NBSP + "/min");
  QVERIFY(SettingFormat::parseNumber("7.5 /min", pace, &parsed, ENGLISH));
  QCOMPARE(parsed, 7.5);

  // Cells, of the grid of a simulation, are a word, after a space.
  const SettingInfo cells = SettingInfo::integer("c", "C").unit(SettingInfo::Cells);
  QCOMPARE(SettingFormat::formatNumber(12, cells, ENGLISH), QString("12") + NBSP + "cells");
  QVERIFY(SettingFormat::parseNumber("9 cells", cells, &parsed, ENGLISH));
  QCOMPARE(parsed, 9.0);

  // Pixels are shown without their unit.
  const SettingInfo pixels = SettingInfo::point("p", "P").unit(SettingInfo::Pixels);
  QCOMPARE(SettingFormat::formatNumber(120, pixels, ENGLISH), QString("120"));
}

void TestSettingFormat::noThousandsSeparator()
{
  const SettingInfo size = SettingInfo::integer("w", "W").unit(SettingInfo::Pixels);
  QCOMPARE(SettingFormat::formatNumber(1024, size, ENGLISH), QString("1024"));
  QCOMPARE(SettingFormat::formatNumber(1024, size, FRENCH), QString("1024"));
  const SettingInfo plain = SettingInfo::number("n", "N").step(0.1);
  QCOMPARE(SettingFormat::formatNumber(1000000.5, plain, ENGLISH), QString("1000000.5"));
  QCOMPARE(SettingFormat::formatNumber(1000000.5, plain, FRENCH), QString("1000000,5"));

  // What is shown is read back.
  double value = 0;
  QVERIFY(SettingFormat::parseNumber(SettingFormat::formatNumber(1024, size, ENGLISH), size, &value, ENGLISH));
  QCOMPARE(value, 1024.0);
}

void TestSettingFormat::durationsInMinutesAndSeconds()
{
  const SettingInfo whole = SettingInfo::number("t", "T").step(1).unit(SettingInfo::Seconds);
  QCOMPARE(SettingFormat::formatNumber(65, whole, FRENCH), QString("01:05"));
  QCOMPARE(SettingFormat::formatNumber(4, whole, FRENCH), QString("00:04"));

  const SettingInfo tenths = SettingInfo::number("t", "T").step(0.1).unit(SettingInfo::Seconds);
  QCOMPARE(SettingFormat::formatNumber(3.2, tenths, FRENCH), QString("00:03,2"));
  QCOMPARE(SettingFormat::formatNumber(3.2, tenths, ENGLISH), QString("00:03.2"));
}

void TestSettingFormat::noNegativeZero()
{
  const SettingInfo angle = SettingInfo::number("a", "A").step(1).unit(SettingInfo::Degrees);
  QCOMPARE(SettingFormat::formatNumber(-0.2, angle, ENGLISH), QString("0") + QChar(0x00B0));
}

void TestSettingFormat::parsesCommaAndPoint()
{
  double value = 0;
  QVERIFY(SettingFormat::parseNumber("33,5", opacity(), &value, FRENCH));
  QCOMPARE(value, 33.5);
  QVERIFY(SettingFormat::parseNumber("33.5", opacity(), &value, FRENCH));
  QCOMPARE(value, 33.5);
  QVERIFY(SettingFormat::parseNumber("33,5", opacity(), &value, ENGLISH));
  QCOMPARE(value, 33.5);
  QVERIFY(SettingFormat::parseNumber("-12", opacity(), &value, ENGLISH));
  QCOMPARE(value, -12.0);
}

void TestSettingFormat::parsesWithOrWithoutUnit()
{
  double value = 0;
  QVERIFY(SettingFormat::parseNumber("70 %", opacity(), &value, FRENCH));
  QCOMPARE(value, 70.0);
  QVERIFY(SettingFormat::parseNumber(QString("70") + NBSP + "%", opacity(), &value, FRENCH));
  QCOMPARE(value, 70.0);
  QVERIFY(SettingFormat::parseNumber("70%", opacity(), &value, ENGLISH));
  QCOMPARE(value, 70.0);

  const SettingInfo frequency = SettingInfo::number("f", "F").step(0.1).unit(SettingInfo::Hertz);
  QVERIFY(SettingFormat::parseNumber("2,4 hz", frequency, &value, FRENCH));
  QCOMPARE(value, 2.4);
}

void TestSettingFormat::parsesDurations()
{
  const SettingInfo time = SettingInfo::number("t", "T").step(1).unit(SettingInfo::Seconds);
  double value = 0;
  QVERIFY(SettingFormat::parseNumber("1:05", time, &value, FRENCH));
  QCOMPARE(value, 65.0);
  QVERIFY(SettingFormat::parseNumber("90", time, &value, FRENCH));
  QCOMPARE(value, 90.0);
  QVERIFY(SettingFormat::parseNumber("00:03,5", time, &value, FRENCH));
  QCOMPARE(value, 3.5);
  QVERIFY(!SettingFormat::parseNumber("1:2:3", time, &value, FRENCH));
}

void TestSettingFormat::refusesText()
{
  double value = 42;
  QVERIFY(!SettingFormat::parseNumber("", opacity(), &value, FRENCH));
  QVERIFY(!SettingFormat::parseNumber("abc", opacity(), &value, FRENCH));
  QVERIFY(!SettingFormat::parseNumber("12abc", opacity(), &value, FRENCH));
  QCOMPARE(value, 42.0);
}

namespace {

/// Returns a condition on the values of the setting id.
SettingCondition oneOf(const QString& id, const QVariantList& values)
{
  SettingCondition condition;
  condition.settingId = id;
  condition.values = values;
  return condition;
}

} // namespace

void TestSettingFormat::inactiveReasonNamesBoolean()
{
  SettingGroup root;
  root.addSetting(SettingInfo::boolean("three_colors", "Three Colors"));
  root.addSetting(SettingInfo::boolean("keep", "Keep").defaultValue(true));
  Setting* colorC = root.addSetting(SettingInfo::color("color_c", "Color C")
                                    .activeIf({ oneOf("three_colors", { true }) }));
  Setting* red = root.addSetting(SettingInfo::boolean("red", "Red").activeIf({ oneOf("keep", { false }) }));
  QCOMPARE(SettingFormat::inactiveReasons(colorC, ENGLISH), QStringList { "Used when Three Colors is on." });
  QCOMPARE(SettingFormat::inactiveReasons(red, ENGLISH), QStringList { "Used when Keep is off." });
}

void TestSettingFormat::inactiveReasonListsOptions()
{
  SettingGroup root;
  root.addSetting(SettingInfo::choice("shape", "Shape",
      { { "linear", "Linear" }, { "radial", "Radial" }, { "conic", "Conic" }, { "diamond", "Diamond" } })
      .defaultValue("linear"));
  Setting* one = root.addSetting(SettingInfo::number("one", "One").activeIf({ oneOf("shape", { "conic" }) }));
  Setting* two = root.addSetting(SettingInfo::number("two", "Two").activeIf({ oneOf("shape", { "radial", "conic" }) }));
  Setting* three = root.addSetting(SettingInfo::number("three", "Three")
                                   .activeIf({ oneOf("shape", { "radial", "conic", "diamond" }) }));
  // The labels of the options, in the order of the condition.
  QCOMPARE(SettingFormat::inactiveReasons(one, ENGLISH), QStringList { "Used when Shape is Conic." });
  QCOMPARE(SettingFormat::inactiveReasons(two, ENGLISH), QStringList { "Used when Shape is Radial or Conic." });
  QCOMPARE(SettingFormat::inactiveReasons(three, ENGLISH),
           QStringList { "Used when Shape is Radial, Conic or Diamond." });
}

void TestSettingFormat::inactiveReasonGivesBounds()
{
  SettingGroup root;
  root.addSetting(SettingInfo::number("speed", "Speed").bounds(0.0, 120.0).step(1.0).defaultValue(0.0));
  root.addSetting(opacity().defaultValue(0.0));
  root.addSetting(SettingInfo::integer("count", "Count").bounds(1, 64).defaultValue(20));
  SettingCondition moving;
  moving.settingId = "speed";
  moving.above = 0.0;
  SettingCondition visible;
  visible.settingId = "opacity";
  visible.minimum = 0.5;
  visible.below = 1.0;
  SettingCondition few;
  few.settingId = "count";
  few.maximum = 8;
  Setting* reverse = root.addSetting(SettingInfo::boolean("reverse", "Reverse").activeIf({ moving }));
  Setting* glow = root.addSetting(SettingInfo::number("glow", "Glow").activeIf({ visible }));
  Setting* detail = root.addSetting(SettingInfo::number("detail", "Detail").activeIf({ few }));
  QCOMPARE(SettingFormat::inactiveReasons(reverse, ENGLISH), QStringList { "Used when Speed is above 0." });
  // Shown as the inspector shows the value: in percent.
  QCOMPARE(SettingFormat::inactiveReasons(glow, ENGLISH),
           QStringList { "Used when Opacity is at least 50% and below 100%." });
  QCOMPARE(SettingFormat::inactiveReasons(detail, ENGLISH), QStringList { "Used when Count is at most 8." });
}

void TestSettingFormat::inactiveReasonOnlyForUnmetConditions()
{
  SettingGroup root;
  Setting* rings = root.addSetting(SettingInfo::number("rings", "Rings").bounds(0.0, 32.0).step(1.0).defaultValue(2.0));
  root.addSetting(SettingInfo::number("flow", "Flow").bounds(0.0, 120.0).step(1.0).defaultValue(0.0));
  SettingCondition hasRings;
  hasRings.settingId = "rings";
  hasRings.above = 0.0;
  SettingCondition flows;
  flows.settingId = "flow";
  flows.above = 0.0;
  Setting* inward = root.addSetting(SettingInfo::boolean("flow_inward", "Flow Inward").activeIf({ hasRings, flows }));
  QCOMPARE(SettingFormat::inactiveReasons(inward, ENGLISH), QStringList { "Used when Flow is above 0." });
  rings->setValue(0.0);
  QCOMPARE(SettingFormat::inactiveReasons(inward, ENGLISH),
           QStringList({ "Used when Rings is above 0.", "Used when Flow is above 0." }));
  // A setting that counts has no reason.
  QCOMPARE(SettingFormat::inactiveReasons(rings, ENGLISH), QStringList());
}
