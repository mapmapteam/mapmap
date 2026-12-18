/*
 * TestSettings.cpp
 *
 * (c) 2026 Alexandre Quessy
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "TestSettings.h"

#include <limits>

#include <QColor>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointF>
#include <QSignalSpy>
#include <QVector>

#include "Generators.h"
#include "Layer.h"
#include "Mesh.h"
#include "Path.h"
#include "MetaObjectRegistry.h"
#include "Setting.h"
#include "SettingJson.h"
#include "Source.h"

using namespace mmp;

void TestSettings::opacityIsClamped()
{
  ColorGenerator source { QColor(Qt::red) };
  source.setOpacity(5.0f);
  QCOMPARE(source.getOpacity(), 1.0f);
  source.setOpacity(-2.0f);
  QCOMPARE(source.getOpacity(), 0.0f);
}

namespace {

/// Records the notifications a settings tree sends to its listener.
class RecordingListener : public SettingListener
{
public:
  void settingValueChanged(const QString& path, const QVariant& value) override
  {
    paths.append(path);
    values.append(value);
  }

  void settingStructureChanged() override
  {
    structureChanges++;
  }

  QStringList paths;
  QVariantList values;
  int structureChanges = 0;
};

/// Adds a list of points stored in a vector to a group.
SettingList* addPointList(SettingGroup& root, QVector<QPointF>& points)
{
  return root.addList("vertices", SettingInfo::point("vertex", "Vertex"),
                      [&points]() { return int(points.size()); },
                      [&points](int index) { return QVariant(points.at(index)); },
                      [&points](int index, const QVariant& value) {
                        points[index] = value.toPointF();
                        return true;
                      });
}

} // namespace

void TestSettings::settingClampsToBounds()
{
  SettingGroup root;
  Setting* setting = root.addSetting(SettingInfo::number("opacity", "Opacity").bounds(0.0, 1.0));
  QVERIFY(setting);
  QVERIFY(setting->setValue(5.0));
  QCOMPARE(setting->value().toDouble(), 1.0);
  QVERIFY(setting->setValue(-1));
  QCOMPARE(setting->value().toDouble(), 0.0);
  QCOMPARE(setting->value().typeId(), int(QMetaType::Double));
}

void TestSettings::rejectsNonFinite()
{
  SettingGroup root;
  Setting* setting = root.addSetting(SettingInfo::number("rate", "Rate"));
  QVERIFY(setting->setValue(0.5));
  QVERIFY(!setting->setValue(qQNaN()));
  QCOMPARE(setting->value().toDouble(), 0.5);
  QVERIFY(!setting->setValue(qInf()));
  QCOMPARE(setting->value().toDouble(), 0.5);
  QVERIFY(!setting->setValue(QString("abc")));
  QCOMPARE(setting->value().toDouble(), 0.5);

  bool ok = true;
  setting->sanitized(qQNaN(), &ok);
  QVERIFY(!ok);
}

void TestSettings::stepIsNotStrictByDefault()
{
  SettingGroup root;
  Setting* loose = root.addSetting(SettingInfo::number("loose", "Loose").bounds(0.0, 1.0).step(0.1));
  QVERIFY(loose->setValue(0.333));
  QCOMPARE(loose->value().toDouble(), 0.333);
  QVERIFY(!loose->info().isStrictStep());

  Setting* strict = root.addSetting(SettingInfo::number("strict", "Strict").bounds(0.0, 1.0).step(0.1, true));
  QVERIFY(strict->setValue(0.333));
  QCOMPARE(strict->value().toDouble(), 0.3);
  QVERIFY(strict->info().isStrictStep());
}

void TestSettings::integerIsRounded()
{
  SettingGroup root;
  Setting* setting = root.addSetting(SettingInfo::integer("n_columns", "Columns"));
  QVERIFY(setting->setValue(2.6));
  QCOMPARE(setting->value().toInt(), 3);
  QCOMPARE(setting->value().typeId(), int(QMetaType::Int));
}

void TestSettings::integerOutsideIntRangeIsRefused()
{
  SettingGroup root;
  Setting* setting = root.addSetting(SettingInfo::integer("depth", "Depth").defaultValue(7));
  const double farAbove = 1e12;
  const double justAbove = double(std::numeric_limits<int>::max()) + 1;
  QVERIFY(!setting->setValue(farAbove));
  QVERIFY(!setting->setValue(-farAbove));
  QVERIFY(!setting->setValue(justAbove));
  QCOMPARE(setting->value().toInt(), 7);
  QVERIFY(setting->setValue(std::numeric_limits<int>::max()));
  QCOMPARE(setting->value().toInt(), std::numeric_limits<int>::max());
}

void TestSettings::rangeNeverCrosses()
{
  SettingGroup root;
  Setting* setting = root.addSetting(SettingInfo::range("window", "Window").bounds(0.0, 10.0));
  QVERIFY(setting->setValue(QPointF(8, 3)));
  QCOMPARE(setting->value().toPointF(), QPointF(3, 8));
  QVERIFY(setting->setValue(QPointF(20, -5)));
  QCOMPARE(setting->value().toPointF(), QPointF(0, 10));
}

void TestSettings::choiceKeepsMissingId()
{
  SettingGroup root;
  QList<SettingOption> options = { { "a", "A" }, { "b", "B" } };
  Setting* setting = root.addSetting(SettingInfo::choice("mode", "Mode", options));
  QCOMPARE(setting->info().options().size(), 2);
  QVERIFY(setting->setValue(QString("gone")));
  QCOMPARE(setting->value().toString(), QString("gone"));
}

void TestSettings::readOnlyRefusesWrites()
{
  SettingGroup root;
  Setting* setting = root.addSetting(SettingInfo::number("id", "ID").defaultValue(0.5).readOnly());
  QCOMPARE(setting->value().toDouble(), 0.5);
  QVERIFY(!setting->setValue(0.7));
  QCOMPARE(setting->value().toDouble(), 0.5);
}

void TestSettings::resetRestoresDefault()
{
  SettingGroup root;
  Setting* setting = root.addSetting(SettingInfo::number("gain", "Gain").bounds(0.0, 1.0).defaultValue(0.25));
  QCOMPARE(setting->value().toDouble(), 0.25);
  QVERIFY(setting->setValue(0.8));
  QCOMPARE(setting->value().toDouble(), 0.8);
  setting->reset();
  QCOMPARE(setting->value().toDouble(), 0.25);
}

void TestSettings::boundSettingUsesOwnerStorage()
{
  double storage = 0.4;
  bool accepts = true;
  SettingGroup root;
  Setting* setting = root.addSetting(SettingInfo::number("volume", "Volume").bounds(0.0, 1.0));
  setting->bind([&storage]() { return QVariant(storage); },
                [&storage, &accepts](const QVariant& value) {
                  if (!accepts)
                    return false;
                  storage = value.toDouble();
                  return true;
                });
  QCOMPARE(setting->value().toDouble(), 0.4);

  QVERIFY(setting->setValue(0.6));
  QCOMPARE(storage, 0.6);

  storage = 0.2;
  QCOMPARE(setting->value().toDouble(), 0.2);

  accepts = false;
  QVERIFY(!setting->setValue(0.9));
  QCOMPARE(storage, 0.2);
  QCOMPARE(setting->value().toDouble(), 0.2);

  // An owner whose write function notifies by itself is not notified twice.
  RecordingListener listener;
  root.setListener(&listener);
  setting->bind([&storage]() { return QVariant(storage); },
                [&storage, setting](const QVariant& value) {
                  storage = value.toDouble();
                  setting->notifyChanged();
                  return true;
                });
  QVERIFY(setting->setValue(0.7));
  QCOMPARE(listener.paths, QStringList() << "volume");
  QCOMPARE(listener.values, QVariantList() << 0.7);
}

void TestSettings::pathFollowsStructure()
{
  SettingGroup root;
  SettingGroup* output = root.addGroup("output");
  Setting* locked = output->addSetting(SettingInfo::boolean("locked", "Locked"));
  QCOMPARE(root.path(), QString());
  QCOMPARE(output->path(), QString("output"));
  QCOMPARE(locked->path(), QString("output/locked"));
  QCOMPARE(locked->id(), QString("locked"));
  QCOMPARE(locked->parent(), output);
  QCOMPARE(output->parent(), &root);
  QCOMPARE(root.find("output/locked"), locked);
  QCOMPARE(root.findNode("output"), static_cast<SettingNode*>(output));
  QCOMPARE(root.children().size(), 1);
}

void TestSettings::notifiesTopmostListener()
{
  SettingGroup root;
  RecordingListener listener;
  root.setListener(&listener);
  SettingGroup* output = root.addGroup("output");
  Setting* locked = output->addSetting(SettingInfo::boolean("locked", "Locked"));
  QCOMPARE(listener.structureChanges, 2);

  QVERIFY(locked->setValue(true));
  QCOMPARE(listener.paths, QStringList() << "output/locked");
  QCOMPARE(listener.values, QVariantList() << true);

  QVERIFY(locked->setValue(true));
  QCOMPARE(listener.paths.size(), 1);

  locked->setAvailable(false);
  QVERIFY(!locked->isAvailable());
  QCOMPARE(listener.structureChanges, 3);
  locked->setAvailable(false);
  QCOMPARE(listener.structureChanges, 3);
}

void TestSettings::listFollowsCount()
{
  QVector<QPointF> points = { QPointF(0, 0), QPointF(1, 1) };
  SettingGroup root;
  SettingList* list = addPointList(root, points);
  RecordingListener listener;
  root.setListener(&listener);

  QCOMPARE(list->count(), 2);
  QVERIFY(list->at(1)->setValue(QPointF(5, 6)));
  QCOMPARE(points.at(1), QPointF(5, 6));
  QCOMPARE(list->at(1)->path(), QString("vertices/1"));
  QCOMPARE(list->at(1)->parent(), &root);
  QCOMPARE(listener.paths, QStringList() << "vertices/1");

  points.append(QPointF(7, 8));
  list->sync();
  QCOMPARE(list->count(), 3);
  QCOMPARE(listener.structureChanges, 1);
  QVERIFY(list->at(2));
  QVERIFY(!list->at(3));
  QCOMPARE(root.find("vertices/2")->value().toPointF(), QPointF(7, 8));

  list->notifyChanged();
  QCOMPARE(listener.paths.last(), QString("vertices"));
  QCOMPARE(listener.values.last().toList().size(), 3);
}

void TestSettings::findRejectsBadListIndex()
{
  QVector<QPointF> points = { QPointF(0, 0), QPointF(1, 1) };
  SettingGroup root;
  SettingList* list = addPointList(root, points);
  QVERIFY(root.find("vertices/1"));
  QVERIFY(!root.find("vertices/99"));
  QVERIFY(!root.find("vertices/-1"));
  QVERIFY(!root.find("vertices/x"));
  QVERIFY(!root.find("vertices/1/x"));
  QVERIFY(!root.find("nope"));
  QVERIFY(!root.find("vertices"));
  QCOMPARE(root.findNode("vertices"), static_cast<SettingNode*>(list));
}

void TestSettings::mountedGroupIsNotOwned()
{
  SettingGroup shape;
  Setting* locked = shape.addSetting(SettingInfo::boolean("locked", "Locked"));
  {
    SettingGroup layer;
    RecordingListener listener;
    layer.setListener(&listener);
    layer.mount("output", &shape);
    QCOMPARE(locked->path(), QString("output/locked"));

    QVERIFY(layer.find("output/locked"));
    QVERIFY(layer.find("output/locked")->setValue(true));
    QCOMPARE(locked->value().toBool(), true);
    QCOMPARE(listener.paths, QStringList() << "output/locked");

    layer.unmount("output");
    QVERIFY(!layer.find("output/locked"));
    QVERIFY(!shape.parent());
    QCOMPARE(locked->path(), QString("locked"));

    // Destroying the group it is mounted on leaves it alive.
    layer.mount("output", &shape);
  }
  QVERIFY(!shape.parent());
  QCOMPARE(shape.find("locked"), locked);
  QCOMPARE(locked->value().toBool(), true);

  // Destroying a mounted group detaches it from the group it is mounted on.
  SettingGroup layer;
  SettingGroup* input = new SettingGroup;
  layer.mount("input", input);
  QVERIFY(layer.findNode("input"));
  delete input;
  QVERIFY(!layer.findNode("input"));
  QVERIFY(layer.children().isEmpty());
}

void TestSettings::destroyedMountedGroupDetachesSilently()
{
  SettingGroup layer;
  RecordingListener listener;
  layer.setListener(&listener);
  SettingGroup* input = new SettingGroup;
  layer.mount("input", input);
  const int structureChanges = listener.structureChanges;

  // The owner should unmount first; a group destroyed while mounted leaves without a word.
  delete input;
  QVERIFY(!layer.findNode("input"));
  QCOMPARE(listener.structureChanges, structureChanges);
}

void TestSettings::booleanRefusesOtherText()
{
  SettingGroup root;
  Setting* setting = root.addSetting(SettingInfo::boolean("locked", "Locked"));
  QVERIFY(!setting->setValue(QString("abc")));
  QCOMPARE(setting->value().toBool(), false);
  QVERIFY(!setting->setValue(QString()));
  QVERIFY(!setting->setValue(QString("2")));
  QCOMPARE(setting->value().toBool(), false);

  // Any finite number other than 0 is true, as the 127 a controller sends for "on".
  const int controllerOn = 127;
  QVERIFY(setting->setFromArguments({ controllerOn }));
  QCOMPARE(setting->value().toBool(), true);
  QVERIFY(setting->setValue(0.0));
  QCOMPARE(setting->value().toBool(), false);
  QVERIFY(setting->setValue(-0.5));
  QCOMPARE(setting->value().toBool(), true);
  QVERIFY(setting->setValue(0));
  QVERIFY(!setting->setValue(qQNaN()));
  QVERIFY(!setting->setValue(qInf()));
  QCOMPARE(setting->value().toBool(), false);

  QVERIFY(setting->setValue(QString("TRUE")));
  QCOMPARE(setting->value().toBool(), true);
  QVERIFY(setting->setValue(QString("0")));
  QCOMPARE(setting->value().toBool(), false);
  QVERIFY(setting->setValue(QString("1")));
  QCOMPARE(setting->value().toBool(), true);
  QVERIFY(setting->setValue(QString("False")));
  QCOMPARE(setting->value().toBool(), false);
  QVERIFY(setting->setValue(1.0));
  QCOMPARE(setting->value().toBool(), true);
  QVERIFY(setting->setValue(false));
  QCOMPARE(setting->value().typeId(), int(QMetaType::Bool));

  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("refused the arguments"));
  QVERIFY(!setting->setFromArguments({ QString("abc") }));
  QCOMPARE(setting->value().toBool(), false);
}

void TestSettings::bindRefusesHalfPair()
{
  double storage = 0.4;
  SettingGroup root;
  Setting* setting = root.addSetting(SettingInfo::number("volume", "Volume").bounds(0.0, 1.0));

  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Cannot bind setting"));
  setting->bind([&storage]() { return QVariant(storage); }, nullptr);
  QCOMPARE(setting->value().toDouble(), 0.0);

  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Cannot bind setting"));
  setting->bind(nullptr, [&storage](const QVariant& value) {
    storage = value.toDouble();
    return true;
  });
  QVERIFY(setting->setValue(0.6));
  QCOMPARE(storage, 0.4);
  QCOMPARE(setting->value().toDouble(), 0.6);

  QVector<QPointF> points = { QPointF(0, 0) };
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Cannot add settings list"));
  QVERIFY(!root.addList("vertices", SettingInfo::point("vertex", "Vertex"),
                        [&points]() { return int(points.size()); },
                        [&points](int index) { return QVariant(points.at(index)); },
                        nullptr));
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Cannot add settings list"));
  QVERIFY(!root.addList("vertices", SettingInfo::point("vertex", "Vertex"),
                        nullptr,
                        [&points](int index) { return QVariant(points.at(index)); },
                        [](int, const QVariant&) { return true; }));
  QVERIFY(!root.findNode("vertices"));
}

void TestSettings::warnsOnBadDefault()
{
  SettingGroup root;
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Default value .* cannot be sanitized"));
  QVERIFY(root.addSetting(SettingInfo::number("rate", "Rate").defaultValue(QString("abc"))));
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Default value .* cannot be sanitized"));
  QVERIFY(root.addSetting(SettingInfo::boolean("locked", "Locked").defaultValue(QString("yes"))));
}

void TestSettings::normalizedMapsBounds()
{
  SettingGroup root;
  Setting* angle = root.addSetting(SettingInfo::number("angle", "Angle").bounds(-180.0, 180.0));
  QVERIFY(angle->hasNormalized());
  QVERIFY(angle->setValue(90));
  QCOMPARE(angle->normalized(), 0.75);
  QVERIFY(angle->setNormalized(0.25));
  QCOMPARE(angle->value().toDouble(), -90.0);
  QVERIFY(angle->setNormalized(2.0));
  QCOMPARE(angle->value().toDouble(), 180.0);
  QVERIFY(!angle->setNormalized(qQNaN()));
  QCOMPARE(angle->value().toDouble(), 180.0);

  Setting* count = root.addSetting(SettingInfo::integer("count", "Count").bounds(0, 10));
  QVERIFY(count->hasNormalized());
  QVERIFY(count->setNormalized(0.26));
  QCOMPARE(count->value().toInt(), 3);
  QCOMPARE(count->normalized(), 0.3);
}

void TestSettings::normalizedBooleanAndChoice()
{
  SettingGroup root;
  Setting* locked = root.addSetting(SettingInfo::boolean("locked", "Locked"));
  QVERIFY(locked->hasNormalized());
  QVERIFY(locked->setNormalized(0.49));
  QCOMPARE(locked->value().toBool(), false);
  QCOMPARE(locked->normalized(), 0.0);
  QVERIFY(locked->setNormalized(0.5));
  QCOMPARE(locked->value().toBool(), true);
  QCOMPARE(locked->normalized(), 1.0);

  QList<SettingOption> options = { { "a", "A" }, { "b", "B" }, { "c", "C" }, { "d", "D" } };
  Setting* mode = root.addSetting(SettingInfo::choice("mode", "Mode", options));
  QVERIFY(mode->hasNormalized());
  QVERIFY(mode->setNormalized(0.6));
  QCOMPARE(mode->value().toString(), QString("c"));
  QVERIFY(mode->setNormalized(mode->normalized()));
  QCOMPARE(mode->value().toString(), QString("c"));
  QVERIFY(mode->setNormalized(0.0));
  QCOMPARE(mode->value().toString(), QString("a"));
  QCOMPARE(mode->normalized(), 0.0);
  QVERIFY(mode->setNormalized(1.0));
  QCOMPARE(mode->value().toString(), QString("d"));
  QCOMPARE(mode->normalized(), 1.0);
}

void TestSettings::unboundedHasNoNormalized()
{
  SettingGroup root;
  Setting* name = root.addSetting(SettingInfo::text("name", "Name").defaultValue(QString("layer")));
  QVERIFY(!name->hasNormalized());
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("has no normalized position"));
  QVERIFY(!name->setNormalized(0.5));
  QCOMPARE(name->value().toString(), QString("layer"));

  Setting* rate = root.addSetting(SettingInfo::number("rate", "Rate").defaultValue(1.0));
  QVERIFY(!rate->hasNormalized());
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("has no normalized position"));
  QVERIFY(!rate->setNormalized(0.5));
  QCOMPARE(rate->value().toDouble(), 1.0);

  Setting* gain = root.addSetting(SettingInfo::number("gain", "Gain").bounds(0.0, QVariant()));
  QVERIFY(!gain->hasNormalized());
  Setting* vertex = root.addSetting(SettingInfo::point("vertex", "Vertex").bounds(0.0, 1.0));
  QVERIFY(!vertex->hasNormalized());
  Setting* empty = root.addSetting(SettingInfo::choice("empty", "Empty", QList<SettingOption>()));
  QVERIFY(!empty->hasNormalized());
}

void TestSettings::displayScaleConverts()
{
  SettingGroup root;
  Setting* opacity = root.addSetting(SettingInfo::number("opacity", "Opacity")
                                     .bounds(0.0, 1.0).displayScale(100.0).valueType(QMetaType::Float));
  QVERIFY(opacity->setValue(0.75));
  QCOMPARE(opacity->displayValue().toDouble(), 75.0);
  QVERIFY(opacity->setDisplayValue(500));
  QCOMPARE(opacity->value().toDouble(), 1.0);
  QVERIFY(opacity->setDisplayValue(25));
  QCOMPARE(opacity->value().toDouble(), 0.25);
  QVERIFY(!opacity->setDisplayValue(QString("abc")));
  QCOMPARE(opacity->value().toDouble(), 0.25);

  Setting* name = root.addSetting(SettingInfo::text("name", "Name"));
  QVERIFY(name->setDisplayValue(QString("front")));
  QCOMPARE(name->displayValue(), QVariant(QString("front")));
}

void TestSettings::textMatchesProjectFormat()
{
  SettingGroup root;
  Setting* opacity = root.addSetting(SettingInfo::number("opacity", "Opacity")
                                     .bounds(0.0, 1.0).valueType(QMetaType::Float));
  QVERIFY(opacity->setValue(0.75f));
  QCOMPARE(opacity->toText(), QString("0.75"));

  // A float is written as the project writer always did: converted to double, with all its digits.
  QVERIFY(opacity->setValue(0.3f));
  QCOMPARE(opacity->toText(), QString("0.30000001192092896"));

  Setting* copy = root.addSetting(SettingInfo::number("copy", "Copy").valueType(QMetaType::Float));
  QVERIFY(copy->setFromText(opacity->toText()));
  QCOMPARE(copy->value(), opacity->value());
  QVERIFY(!copy->setFromText("abc"));
  QCOMPARE(copy->value(), opacity->value());

  // A value read from the owner is written as its value type, here a float property.
  double storage = 0.1;
  Setting* bound = root.addSetting(SettingInfo::number("bound", "Bound").valueType(QMetaType::Float));
  bound->bind([&storage]() { return QVariant(storage); },
              [&storage](const QVariant& value) {
                storage = value.toDouble();
                return true;
              });
  QCOMPARE(bound->toText(), QVariant(0.1f).toString());
  QVERIFY(bound->toText() != QVariant(0.1).toString());

  Setting* locked = root.addSetting(SettingInfo::boolean("locked", "Locked"));
  QCOMPARE(locked->toText(), QString("false"));
  QVERIFY(locked->setValue(true));
  QCOMPARE(locked->toText(), QString("true"));
  QVERIFY(locked->setFromText("false"));
  QCOMPARE(locked->value().toBool(), false);
  QVERIFY(!locked->setFromText("yes"));

  Setting* color = root.addSetting(SettingInfo::color("color", "Color"));
  QVERIFY(color->setValue(QColor("#ffaa00")));
  QCOMPARE(color->toText(), QString("#ffaa00"));

  // A colour with alpha keeps it through the text.
  const QColor translucent(255, 170, 0, 128);
  QVERIFY(color->setValue(translucent));
  QCOMPARE(color->toText(), QString("#80ffaa00"));
  const QString text = color->toText();
  QVERIFY(color->setValue(QColor(Qt::black)));
  QVERIFY(color->setFromText(text));
  QCOMPARE(color->value().value<QColor>(), translucent);

  Setting* count = root.addSetting(SettingInfo::integer("count", "Count"));
  QVERIFY(count->setFromText("3"));
  QCOMPARE(count->toText(), QString("3"));
  QCOMPARE(count->value().typeId(), int(QMetaType::Int));
}

void TestSettings::argumentsByType()
{
  SettingGroup root;
  Setting* rate = root.addSetting(SettingInfo::number("rate", "Rate"));
  QVERIFY(rate->setFromArguments({ 0.5 }));
  QCOMPARE(rate->value().toDouble(), 0.5);

  Setting* color = root.addSetting(SettingInfo::color("color", "Color"));
  QVERIFY(color->setFromArguments({ QString("#ff0000") }));
  QCOMPARE(color->value().value<QColor>(), QColor(Qt::red));
  QVERIFY(color->setFromArguments({ QString("blue") }));
  QCOMPARE(color->value().value<QColor>(), QColor(Qt::blue));

  Setting* vertex = root.addSetting(SettingInfo::point("vertex", "Vertex"));
  QVERIFY(vertex->setFromArguments({ 10.0, 20.0 }));
  QCOMPARE(vertex->value().toPointF(), QPointF(10, 20));

  Setting* window = root.addSetting(SettingInfo::range("window", "Window"));
  QVERIFY(window->setFromArguments({ 8.0, 3.0 }));
  QCOMPARE(window->value().toPointF(), QPointF(3, 8));

  Setting* locked = root.addSetting(SettingInfo::boolean("locked", "Locked"));
  QVERIFY(locked->setFromArguments({ 1 }));
  QCOMPARE(locked->value().toBool(), true);
  QVERIFY(locked->setFromArguments({ 0 }));
  QCOMPARE(locked->value().toBool(), false);

  Setting* name = root.addSetting(SettingInfo::text("name", "Name"));
  QVERIFY(name->setFromArguments({ QString("front") }));
  QCOMPARE(name->value().toString(), QString("front"));

  // A choice takes the id of an option, or its place from 0; a number that is an id stays it.
  Setting* mode = root.addSetting(SettingInfo::choice("mode", "Mode", { { "a", "A" }, { "b", "B" }, { "c", "C" } }));
  QVERIFY(mode->setFromArguments({ QString("b") }));
  QCOMPARE(mode->value().toString(), QString("b"));
  QVERIFY(mode->setFromArguments({ 2 }));
  QCOMPARE(mode->value().toString(), QString("c"));
  QVERIFY(mode->setFromArguments({ 0.0 }));
  QCOMPARE(mode->value().toString(), QString("a"));
  Setting* side = root.addSetting(SettingInfo::choice("side", "Side", { { "256", "256" }, { "512", "512" } }));
  QVERIFY(side->setFromArguments({ 512 }));
  QCOMPARE(side->value().toString(), QString("512"));
  QVERIFY(side->setFromArguments({ 0 }));
  QCOMPARE(side->value().toString(), QString("256"));
}

void TestSettings::rejectsWrongType()
{
  SettingGroup root;
  Setting* rate = root.addSetting(SettingInfo::number("rate", "Rate").defaultValue(0.5));
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("refused the arguments"));
  QVERIFY(!rate->setFromArguments({ QString("abc") }));
  QCOMPARE(rate->value().toDouble(), 0.5);
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("expects 1 argument"));
  QVERIFY(!rate->setFromArguments({}));
  QCOMPARE(rate->value().toDouble(), 0.5);
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("expects 1 argument"));
  QVERIFY(!rate->setFromArguments({ 0.1, 0.2 }));
  QCOMPARE(rate->value().toDouble(), 0.5);

  Setting* vertex = root.addSetting(SettingInfo::point("vertex", "Vertex").defaultValue(QPointF(1, 2)));
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("expects 2 arguments"));
  QVERIFY(!vertex->setFromArguments({ 1.0, 2.0, 3.0 }));
  QCOMPARE(vertex->value().toPointF(), QPointF(1, 2));
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("refused the arguments"));
  QVERIFY(!vertex->setFromArguments({ QString("x"), 2.0 }));
  QCOMPARE(vertex->value().toPointF(), QPointF(1, 2));
}

namespace {

/// Number of columns and rows of the mesh used by the tests of the element settings.
const int MESH_SIZE = 4;

/// Distance between two neighbouring vertices of that mesh, in pixels.
const qreal MESH_SPACING = 100;

/// Returns a mesh of MESH_SIZE x MESH_SIZE vertices, MESH_SPACING apart, starting at origin.
MShape::ptr makeMesh(const QPointF& origin = QPointF())
{
  QVector<QPointF> points;
  for (int row = 0; row < MESH_SIZE; row++)
    for (int column = 0; column < MESH_SIZE; column++)
      points.append(origin + QPointF(column * MESH_SPACING, row * MESH_SPACING));
  return MShape::ptr(new Mesh(points, MESH_SIZE, MESH_SIZE));
}

/// Appends the paths of the settings under node, in declaration order.
void collectLeafPaths(SettingNode* node, QStringList* paths)
{
  switch (node->kind()) {
  case SettingNode::SettingKind:
    paths->append(node->path());
    break;
  case SettingNode::GroupKind:
    for (SettingNode* child : static_cast<SettingGroup*>(node)->children())
      collectLeafPaths(child, paths);
    break;
  case SettingNode::ListKind: {
    SettingList* list = static_cast<SettingList*>(node);
    for (int index = 0; index < list->count(); index++)
      collectLeafPaths(list->at(index), paths);
    break;
  }
  }
}

/// Returns the paths of the settings of an object, in declaration order.
QStringList leafPaths(const Serializable& object)
{
  QStringList paths;
  collectLeafPaths(object.settings(), &paths);
  return paths;
}

/// Returns the paths of the settings of an object that have no description.
QStringList undescribedPaths(const Serializable& object)
{
  QStringList undescribed;
  for (const QString& path : leafPaths(object)) {
    if (object.settings()->find(path)->info().description().isEmpty())
      undescribed.append(path);
  }
  return undescribed;
}

/// Returns the paths "prefix/0" to "prefix/(count - 1)".
QStringList numberedPaths(const QString& prefix, int count)
{
  QStringList paths;
  for (int index = 0; index < count; index++)
    paths.append(prefix + "/" + QString::number(index));
  return paths;
}

/// Installs the functions layers use to find their sources, and removes them when destroyed.
class SourceLookup
{
public:
  explicit SourceLookup(const QList<Source::ptr>& sources)
  {
    Layer::setSourceResolver([sources](uid id) {
      for (const Source::ptr& source : sources) {
        if (source->getId() == id)
          return source;
      }
      return Source::ptr();
    });
    Layer::setSourceLister([sources]() { return QVector<Source::ptr>(sources.begin(), sources.end()); });
  }

  ~SourceLookup()
  {
    Layer::setSourceResolver(Layer::SourceResolver());
    Layer::setSourceLister(Layer::SourceLister());
  }
};

} // namespace

void TestSettings::elementsDeclareTheirSettings()
{
  const QStringList element = { "id", "name", "locked", "opacity" };
  const QStringList texture = element + QStringList { "x", "y" };

  ColorGenerator color;
  const QStringList colorPaths = texture + QStringList { "width", "resolution_linked", "height",
                                                          "resolution_preset", "color" };
  QCOMPARE(leafPaths(color), colorPaths);
  QCOMPARE(undescribedPaths(color), QStringList());

  Image image;
  const QStringList imagePaths = texture + QStringList { "uri", "rate" };
  QCOMPARE(leafPaths(image), imagePaths);
  QCOMPARE(undescribedPaths(image), QStringList());

  Video video;
  QStringList videoPaths = texture + QStringList { "uri", "rate", "volume", "muted", "playing", "position", "duration" };
  // The cues of its file, from 1 to 8.
  for (int number = 1; number <= 8; ++number) {
    for (const char* id : { "color", "name", "time", "go", "set", "clear" })
      videoPaths << QStringLiteral("cues/%1/%2").arg(number).arg(QLatin1String(id));
  }
  QCOMPARE(leafPaths(video), videoPaths);
  QCOMPARE(undescribedPaths(video), QStringList());

  // A camera cannot be sought, has no length and no sound to silence.
  Camera camera;
  const QStringList cameraPaths = texture + QStringList { "uri", "rate", "volume" };
  QCOMPARE(leafPaths(camera), cameraPaths);

  Source::ptr red(new ColorGenerator(QColor(Qt::red)));
  TextureLayer layer(red, makeMesh(), makeMesh());
  // The output shape comes before the input shape.
  const QStringList layerPaths = element
      + QStringList { "blend", "solo", "visible", "depth", "has_input_shape", "source_id", "group_id", "output/locked" }
      + numberedPaths("output/vertices", MESH_SIZE * MESH_SIZE)
      + QStringList { "output/n_columns", "output/n_rows", "input/locked" }
      + numberedPaths("input/vertices", MESH_SIZE * MESH_SIZE)
      + QStringList { "input/n_columns", "input/n_rows" };
  QCOMPARE(leafPaths(layer), layerPaths);
  QCOMPARE(undescribedPaths(layer), QStringList());
}

void TestSettings::shapeBuildsItsTreeWhenAsked()
{
  // The quads of a mesh are built at every frame: nobody asks for their settings.
  MShape::ptr shape = makeMesh();
  Mesh* mesh = static_cast<Mesh*>(shape.data());
  mesh->addColumn();
  mesh->setVertex(0, QPointF(10, 5));
  mesh->setLocked(true);
  QScopedPointer<MShape> copy(mesh->clone());
  const QVector<QVector<Quad::ptr>> quads = mesh->getQuads2d();
  QVERIFY(!quads.isEmpty() && !quads.first().isEmpty());
  QVERIFY(!quads.first().first()->hasSettingsTree());
  QVERIFY(!copy->hasSettingsTree());
  QVERIFY(!mesh->hasSettingsTree());

  // Asked for, the tree is the one a shape declares, with the values it has now.
  const QStringList paths = QStringList { "locked" }
      + numberedPaths("vertices", (MESH_SIZE + 1) * MESH_SIZE)
      + QStringList { "n_columns", "n_rows" };
  QCOMPARE(leafPaths(*mesh), paths);
  QVERIFY(mesh->hasSettingsTree());
  QCOMPARE(mesh->settings()->find("n_columns")->value().toInt(), MESH_SIZE + 1);
  QCOMPARE(mesh->settings()->find("locked")->value().toBool(), true);
  QCOMPARE(mesh->settings()->find("vertices/0")->value().toPointF(), QPointF(10, 5));
  QCOMPARE(leafPaths(*copy), paths);
}

void TestSettings::treeWritesReachTheModel()
{
  Source::ptr red(new ColorGenerator(QColor(Qt::red)));
  TextureLayer layer(red, makeMesh(), makeMesh());

  QVERIFY(layer.settings()->find("opacity")->setValue(0.5f));
  QCOMPARE(layer.getOpacity(), 0.5f);

  // Within the quad of the corner: the mesh keeps it as it is.
  const QPointF corner(10, 5);
  QVERIFY(layer.settings()->find("output/vertices/0")->setValue(corner));
  QCOMPARE(layer.getShape()->getVertex(0), corner);
}

void TestSettings::modelWritesNotifyTheTree()
{
  Source::ptr red(new ColorGenerator(QColor(Qt::red)));
  TextureLayer layer(red, makeMesh(), makeMesh());

  QSignalSpy layerSpy(&layer, &Element::settingChanged);
  layer.setOpacity(0.25f);
  QCOMPARE(layerSpy.count(), 1);
  QCOMPARE(layerSpy.at(0).at(0).toInt(), layer.getId());
  QCOMPARE(layerSpy.at(0).at(1).toString(), QString("opacity"));
  QCOMPARE(layerSpy.at(0).at(2).toFloat(), 0.25f);

  // A colour is kept by its setting only: the setting is its model.
  Setting* color = red->settings()->find("color");
  QSignalSpy colorSpy(red.data(), &Element::settingChanged);
  QVERIFY(color->setValue(QColor(Qt::blue)));
  QCOMPARE(colorSpy.count(), 1);
  QCOMPARE(colorSpy.at(0).at(0).toInt(), red->getId());
  QCOMPARE(colorSpy.at(0).at(1).toString(), QString("color"));
  QCOMPARE(colorSpy.at(0).at(2).value<QColor>(), QColor(Qt::blue));
  QCOMPARE(static_cast<ColorGenerator*>(red.data())->color(), QColor(Qt::blue));

  // Writing the same colour again says nothing.
  QVERIFY(color->setValue(QColor(Qt::blue)));
  QCOMPARE(colorSpy.count(), 1);

  // One vertex moved: one notification, for that vertex only.
  layerSpy.clear();
  const QPointF moved(MESH_SPACING + 10, 5);
  layer.getShape()->setVertex(1, moved);
  QCOMPARE(layerSpy.count(), 1);
  QCOMPARE(layerSpy.at(0).at(1).toString(), QString("output/vertices/1"));
  QCOMPARE(layerSpy.at(0).at(2).toPointF(), moved);

  // The same through the tree.
  layerSpy.clear();
  QVERIFY(layer.settings()->find("output/vertices/1")->setValue(QPointF(MESH_SPACING, 10)));
  QCOMPARE(layerSpy.count(), 1);
  QCOMPARE(layerSpy.at(0).at(1).toString(), QString("output/vertices/1"));
}

void TestSettings::opacityOverOscRangeIsClamped()
{
  Source::ptr red(new ColorGenerator(QColor(Qt::red)));
  TextureLayer layer(red, makeMesh(), makeMesh());

  QVERIFY(layer.settings()->find("opacity")->setFromArguments({ 5.0 }));
  QCOMPARE(layer.getOpacity(), 1.0f);
}

void TestSettings::listShrinksWithMesh()
{
  Source::ptr red(new ColorGenerator(QColor(Qt::red)));
  TextureLayer layer(red, makeMesh(), makeMesh());
  QVERIFY(layer.settings()->find("output/vertices/15"));

  QSignalSpy structureSpy(&layer, &Element::settingsStructureChanged);
  Mesh* mesh = static_cast<Mesh*>(layer.getShape().data());
  mesh->setNColumns(2);

  QCOMPARE(mesh->nVertices(), 2 * MESH_SIZE);
  QVERIFY(!layer.settings()->find("output/vertices/15"));
  QVERIFY(layer.settings()->find("output/vertices/7"));
  // The input mesh follows: one structure change per mesh, for its shorter list of points.
  QVERIFY(!layer.settings()->find("input/vertices/15"));
  QVERIFY(layer.settings()->find("input/vertices/7"));
  QCOMPARE(structureSpy.count(), 2);
  QCOMPARE(structureSpy.at(0).at(0).toInt(), layer.getId());
  QCOMPARE(structureSpy.at(1).at(0).toInt(), layer.getId());

  // The fewest divisions of a mesh is kept in one place: the setting.
  mesh->setNColumns(1);
  QCOMPARE(mesh->nColumns(), 2);
  QVERIFY(layer.settings()->find("output/n_rows")->setValue(0));
  QCOMPARE(mesh->nRows(), 2);
}

void TestSettings::meshGridHasAMaximum()
{
  Source::ptr red(new ColorGenerator(QColor(Qt::red)));
  TextureLayer layer(red, makeMesh(), makeMesh());
  Mesh* mesh = static_cast<Mesh*>(layer.getShape().data());
  Setting* columns = layer.settings()->find("output/n_columns");
  Setting* rows = layer.settings()->find("output/n_rows");
  QCOMPARE(columns->info().maximum().toInt(), int(Mesh::MAX_MESH_DIVISIONS));
  QCOMPARE(rows->info().maximum().toInt(), int(Mesh::MAX_MESH_DIVISIONS));

  // As sent by OSC: the grid stops at the maximum instead of freezing the application.
  const int tooMany = 100000;
  QVERIFY(columns->setFromArguments({ tooMany }));
  QCOMPARE(mesh->nColumns(), int(Mesh::MAX_MESH_DIVISIONS));
  QCOMPARE(mesh->nVertices(), Mesh::MAX_MESH_DIVISIONS * MESH_SIZE);
  mesh->setNRows(tooMany);
  QCOMPARE(mesh->nRows(), int(Mesh::MAX_MESH_DIVISIONS));
}

namespace {

/// Columns of the oversized mesh of the reading tests: more than a mesh can have.
const int OVERSIZED_COLUMNS = 150;

/// Distance between two columns of that mesh, in pixels.
const qreal OVERSIZED_COLUMN_SPACING = 10;

/// Returns the JSON of a mesh as a project file gives it, with vertices given column by
/// column, row by row, MESH_SPACING apart vertically and columnSpacing apart horizontally.
/// vertexCount, when not -1, gives a number of vertices that does not match the grid.
QJsonObject meshJson(int columns, int rows, qreal columnSpacing, int vertexCount = -1)
{
  const int count = (vertexCount < 0 ? columns * rows : vertexCount);
  QJsonArray vertices;
  for (int index = 0; index < count; index++) {
    const int column = index % columns;
    const int row = index / columns;
    vertices.append(QJsonArray { column * columnSpacing, row * MESH_SPACING });
  }
  return QJsonObject {
    { "className", "Mesh" },
    { "locked", "false" },
    { "n_columns", QString::number(columns) },
    { "n_rows", QString::number(rows) },
    { "vertices", vertices }
  };
}

/// Checks that a mesh is consistent: as many vertices as its grid has, all reachable.
void verifyConsistentMesh(Mesh& mesh)
{
  QCOMPARE(mesh.nVertices(), mesh.nColumns() * mesh.nRows());
  QVERIFY(mesh.settings()->find("vertices/" + QString::number(mesh.nVertices() - 1)));
  QVERIFY(!mesh.settings()->find("vertices/" + QString::number(mesh.nVertices())));
  const QPointF last = mesh.getVertex2d(mesh.nColumns() - 1, mesh.nRows() - 1);
  mesh.setVertex(mesh.nVertices() - 1, last + QPointF(1, 1));
  QCOMPARE(mesh.getVertex(mesh.nVertices() - 1), last + QPointF(1, 1));
}

} // namespace

void TestSettings::oversizedMeshIsReducedOnRead()
{
  // A mesh made before meshes had a maximum.
  const int rows = 2;
  const QJsonObject obj = meshJson(OVERSIZED_COLUMNS, rows, OVERSIZED_COLUMN_SPACING);
  const qreal right = (OVERSIZED_COLUMNS - 1) * OVERSIZED_COLUMN_SPACING;

  Mesh mesh;
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("150 x 2.*reduced to 32 x 2"));
  mesh.read(obj);
  QCOMPARE(mesh.nColumns(), int(Mesh::MAX_MESH_DIVISIONS));
  QCOMPARE(mesh.nRows(), rows);
  QCOMPARE(mesh.nVertices(), Mesh::MAX_MESH_DIVISIONS * rows);

  // Its outline stays where it was.
  QCOMPARE(mesh.getVertex2d(0, 0), QPointF(0, 0));
  QCOMPARE(mesh.getVertex2d(mesh.nColumns() - 1, 0), QPointF(right, 0));
  QCOMPARE(mesh.getVertex2d(0, rows - 1), QPointF(0, MESH_SPACING));
  QCOMPARE(mesh.getVertex2d(mesh.nColumns() - 1, rows - 1), QPointF(right, MESH_SPACING));

  // What is written agrees with itself.
  QJsonObject written;
  mesh.write(written);
  QCOMPARE(written.value("n_columns"), QJsonValue(int(Mesh::MAX_MESH_DIVISIONS)));
  QCOMPARE(written.value("vertices").toArray().size(), Mesh::MAX_MESH_DIVISIONS * rows);

  verifyConsistentMesh(mesh);
}

void TestSettings::mismatchedMeshIsMadeConsistentOnRead()
{
  const int columns = 3;
  const int rows = 2;
  const int tooMany = columns * rows + 1;
  const int tooFew = columns * rows - 2;
  for (int count : { tooMany, tooFew }) {
    const QJsonObject obj = meshJson(columns, rows, MESH_SPACING, count);
    QPolygonF fileVertices;
    for (const QJsonValue& vertex : obj.value("vertices").toArray())
      fileVertices.append(QPointF(vertex.toArray().at(0).toDouble(), vertex.toArray().at(1).toDouble()));

    Mesh mesh;
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression("vertices for a grid of 3 x 2"));
    mesh.read(obj);
    QCOMPARE(mesh.nColumns(), columns);
    QCOMPARE(mesh.nRows(), rows);
    // Spread again over its grid, within the bounds of the vertices it had.
    QCOMPARE(mesh.getBoundingRect(), fileVertices.boundingRect());
    verifyConsistentMesh(mesh);
  }
}

void TestSettings::oversizedMeshesOfTextureLayerKeepEqualGrids()
{
  MetaObjectRegistry::instance().addBuiltinTypes();
  Source::ptr image(new Image);
  TextureLayer first(image, makeMesh(), makeMesh());
  QJsonObject obj;
  first.write(obj);
  const int rows = 2;
  obj["destination"] = meshJson(OVERSIZED_COLUMNS, rows, OVERSIZED_COLUMN_SPACING);
  obj["source"] = meshJson(OVERSIZED_COLUMNS, rows, OVERSIZED_COLUMN_SPACING);

  TextureLayer second;
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("reduced to 32 x 2"));
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("reduced to 32 x 2"));
  second.read(obj);
  Mesh* output = static_cast<Mesh*>(second.getShape().data());
  Mesh* input  = static_cast<Mesh*>(second.getInputShape().data());
  QCOMPARE(output->nColumns(), int(Mesh::MAX_MESH_DIVISIONS));
  QCOMPARE(input->nColumns(), int(Mesh::MAX_MESH_DIVISIONS));
  QCOMPARE(output->nRows(), rows);
  QCOMPARE(input->nRows(), rows);
  verifyConsistentMesh(*output);
  verifyConsistentMesh(*input);
}

void TestSettings::meshGridsOfTextureLayerFollowEachOther()
{
  Source::ptr image(new Image);
  TextureLayer layer(image, makeMesh(), makeMesh());
  Mesh* output = static_cast<Mesh*>(layer.getShape().data());
  Mesh* input  = static_cast<Mesh*>(layer.getInputShape().data());
  QSignalSpy structureSpy(&layer, &Element::settingsStructureChanged);

  // Five columns: one structure change per mesh, for its longer list of points.
  const int columns = MESH_SIZE + 1;
  QVERIFY(layer.settings()->find("output/n_columns")->setValue(columns));
  QCOMPARE(output->nColumns(), columns);
  QCOMPARE(input->nColumns(), columns);
  QCOMPARE(input->nVertices(), columns * MESH_SIZE);
  QVERIFY(layer.settings()->find("input/vertices/19"));
  QCOMPARE(structureSpy.count(), 2);

  // The other way: rows written on the input mesh.
  const int rows = MESH_SIZE - 1;
  QVERIFY(layer.settings()->find("input/n_rows")->setValue(rows));
  QCOMPARE(input->nRows(), rows);
  QCOMPARE(output->nRows(), rows);
  QCOMPARE(output->nColumns(), columns);
  QCOMPARE(structureSpy.count(), 4);
}

void TestSettings::readingKeepsDifferentMeshGrids()
{
  MetaObjectRegistry::instance().addBuiltinTypes();
  Source::ptr image(new Image);
  const QVector<QPointF> corners = { QPointF(0, 0), QPointF(1, 0), QPointF(0, 1), QPointF(1, 1) };
  const int fewest = 2;
  TextureLayer first(image, makeMesh(), MShape::ptr(new Mesh(corners, fewest, fewest)));
  QJsonObject obj;
  first.write(obj);

  // A file whose meshes differ is read as it is: nothing is resized, so nothing is rewritten.
  TextureLayer second;
  second.read(obj);
  QCOMPARE(static_cast<Mesh*>(second.getShape().data())->nColumns(), MESH_SIZE);
  QCOMPARE(static_cast<Mesh*>(second.getInputShape().data())->nColumns(), fewest);
}

void TestSettings::rejectsUnknownSource()
{
  Source::ptr red(new ColorGenerator(QColor(Qt::red)));
  red->setName("red");
  Source::ptr blue(new ColorGenerator(QColor(Qt::blue)));
  blue->setName("blue");
  Source::ptr picture(new Image());
  picture->setName("picture");
  SourceLookup lookup({ red, blue, picture });

  TextureLayer layer(red, makeMesh(), makeMesh());
  Setting* sourceId = layer.settings()->find("source_id");
  QVERIFY(sourceId);
  QCOMPARE(sourceId->value().toInt(), red->getId());

  const int unknownId = 9999;
  QVERIFY(!sourceId->setValue(unknownId));
  QCOMPARE(layer.getSourceId(), red->getId());

  QVERIFY(sourceId->setValue(blue->getId()));
  QCOMPARE(layer.getSource(), blue);

  // Colours and images are all textures: an image can fill the same layer.
  QVERIFY(sourceId->setValue(picture->getId()));
  QCOMPARE(layer.getSource(), picture);

  // The options are the compatible sources: their id as text, their name.
  const QList<SettingOption> options = sourceId->info().options();
  QCOMPARE(options.size(), 3);
  QCOMPARE(options.at(0).id, QString::number(red->getId()));
  QCOMPARE(options.at(0).label, QString("red"));
  QCOMPARE(options.at(1).id, QString::number(blue->getId()));
  QCOMPARE(options.at(1).label, QString("blue"));
  QCOMPARE(options.at(2).id, QString::number(picture->getId()));
  QCOMPARE(options.at(2).label, QString("picture"));
}

void TestSettings::replacingShapeRemountsTree()
{
  Source::ptr red(new ColorGenerator(QColor(Qt::red)));
  MShape::ptr first = makeMesh();
  QScopedPointer<TextureLayer> layer(new TextureLayer(red, first, makeMesh()));

  const QPointF origin(1000, 2000);
  MShape::ptr second = makeMesh(origin);
  layer->setShape(second);

  QCOMPARE(layer->settings()->find("output/vertices/0")->value().toPointF(), origin);
  QVERIFY(!first->settings()->parent());

  // The first shape can be given to another layer.
  TextureLayer other(red, first, makeMesh());
  QCOMPARE(other.settings()->find("output/vertices/0")->value().toPointF(), QPointF());

  // A destroyed layer lets go of its shape.
  layer.reset();
  QVERIFY(!second->settings()->parent());
}

namespace {

/// Returns the compact JSON text of an object, for readable comparisons.
QByteArray jsonText(const QJsonObject& obj)
{
  return QJsonDocument(obj).toJson(QJsonDocument::Compact);
}

} // namespace

void TestSettings::writesNativeScalarSettings()
{
  ColorGenerator source { QColor(Qt::red) };
  source.setOpacity(0.75f);
  source.setName("a");

  QJsonObject written;
  source.write(written);

  const QJsonObject expected {
    { "type", ProjectTypes::COLOR_GENERATOR },
    { "color", "#ff0000" },
    { "id", source.getId() },
    { "locked", false },
    { "name", "a" },
    { "opacity", 0.75 },
    { "width", ColorGenerator::DEFAULT_COLOR_SIZE },
    { "height", ColorGenerator::DEFAULT_COLOR_SIZE },
    { "x", 0 },
    { "y", 0 }
  };
  QCOMPARE(jsonText(written), jsonText(expected));
}

void TestSettings::readToleratesNonTextValues()
{
  ColorGenerator source { QColor(Qt::red) };
  const QJsonObject base { { "className", "ColorGenerator" }, { "id", source.getId() } };

  // A JSON number or boolean is taken as an argument.
  QJsonObject obj = base;
  obj["opacity"] = 0.5;
  obj["locked"] = true;
  source.read(obj);
  QCOMPARE(source.getOpacity(), 0.5f);
  QVERIFY(source.isLocked());

  // Any other JSON value is skipped, with a warning.
  obj = base;
  obj["opacity"] = QJsonObject();
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("opacity.*cannot be read"));
  source.read(obj);
  QCOMPARE(source.getOpacity(), 0.5f);

  // So is a text that is not a value of the setting.
  obj["opacity"] = "abc";
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("opacity.*cannot be read"));
  source.read(obj);
  QCOMPARE(source.getOpacity(), 0.5f);

  // A number the setting refuses is reported by the setting.
  obj = base;
  obj["color"] = 2;
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("color.*refused the arguments"));
  source.read(obj);
  QCOMPARE(source.color(), QColor(Qt::red));
}

void TestSettings::unknownKeysSurviveRoundTrip()
{
  ColorGenerator source { QColor(Qt::red) };
  const QJsonObject nested { { "a", 1 } };
  const QJsonObject obj {
    { "className", "ColorGenerator" },
    { "id", source.getId() },
    { "opacity", "0.5" },
    { "futureKey", "7" },
    { "nested", nested }
  };
  source.read(obj);

  QJsonObject written;
  source.write(written);
  QCOMPARE(written.value("futureKey"), QJsonValue("7"));
  QCOMPARE(written.value("nested"), QJsonValue(nested));
  QCOMPARE(written.value("opacity"), QJsonValue(0.5));
  QCOMPARE(written.value("type"), QJsonValue(ProjectTypes::COLOR_GENERATOR));
  QVERIFY(!written.contains("className"));
}

void TestSettings::runtimeSettingIsSavedAndRestored()
{
  QJsonObject saved;
  {
    ColorGenerator first { QColor(Qt::red) };
    Setting* gain = first.settings()->addSetting(SettingInfo::number("gain", "Gain"));
    QVERIFY(gain->setValue(0.3));
    first.write(saved);
  }
  QCOMPARE(saved.value("gain"), QJsonValue(0.3));

  ColorGenerator second { QColor(Qt::red) };
  saved["id"] = second.getId();
  second.read(saved);
  QVERIFY(!second.settings()->find("gain"));

  // The setting added later takes the value kept for it.
  Setting* gain = second.settings()->addSetting(SettingInfo::number("gain", "Gain"));
  QVERIFY(gain);
  QCOMPARE(gain->value().toDouble(), 0.3);

  // The kept value is gone: what is written now comes from the setting.
  QVERIFY(gain->setValue(0.6));
  QVERIFY(second.settings()->remove("gain"));
  QJsonObject written;
  second.write(written);
  QVERIFY(!written.contains("gain"));
}

void TestSettings::pendingValueReachesSettingBoundLater()
{
  ColorGenerator source { QColor(Qt::red) };
  const QJsonObject obj {
    { "className", "ColorGenerator" },
    { "id", source.getId() },
    { "gain", "0.3" }
  };
  source.read(obj);

  // Declared after the project was read, then bound to its owner's storage.
  double gain = 0;
  Setting* setting = source.settings()->addSetting(SettingInfo::number("gain", "Gain"));
  QVERIFY(setting);
  setting->bind([&gain]() { return QVariant(gain); },
                [&gain](const QVariant& value) { gain = value.toDouble(); return true; });
  QCOMPARE(gain, 0.3);
  QCOMPARE(setting->value().toDouble(), 0.3);

  QJsonObject written;
  source.write(written);
  QCOMPARE(written.value("gain"), QJsonValue(0.3));
}

void TestSettings::formerKeyIsReadThenWrittenUnderTheId()
{
  ColorGenerator source { QColor(Qt::red) };
  Setting* gain = source.settings()->addSetting(
      SettingInfo::number("gain", "Gain").formerId("oldGain").formerId("olderGain"));
  source.read(QJsonObject {
    { "className", "ColorGenerator" },
    { "id", source.getId() },
    { "olderGain", "0.3" }
  });
  QCOMPARE(gain->value().toDouble(), 0.3);

  // The former key is converted: only the id is written.
  QJsonObject written;
  source.write(written);
  QCOMPARE(written.value("gain"), QJsonValue(0.3));
  QVERIFY(!written.contains("oldGain"));
  QVERIFY(!written.contains("olderGain"));
}

void TestSettings::idWinsOverFormerKey()
{
  ColorGenerator source { QColor(Qt::red) };
  Setting* gain = source.settings()->addSetting(
      SettingInfo::number("gain", "Gain").formerId("oldGain"));
  source.read(QJsonObject {
    { "className", "ColorGenerator" },
    { "id", source.getId() },
    { "oldGain", "0.3" },
    { "gain", "0.6" }
  });
  QCOMPARE(gain->value().toDouble(), 0.6);

  QJsonObject written;
  source.write(written);
  QCOMPARE(written.value("gain"), QJsonValue(0.6));
  QVERIFY(!written.contains("oldGain"));
}

void TestSettings::formerKeyReachesSettingAddedLater()
{
  // A setting declared after the project was read, as the settings of an extension.
  ColorGenerator formerOnly { QColor(Qt::red) };
  formerOnly.read(QJsonObject {
    { "className", "ColorGenerator" },
    { "id", formerOnly.getId() },
    { "oldGain", "0.3" }
  });
  Setting* gain = formerOnly.settings()->addSetting(
      SettingInfo::number("gain", "Gain").formerId("oldGain"));
  QCOMPARE(gain->value().toDouble(), 0.3);

  QJsonObject written;
  formerOnly.write(written);
  QCOMPARE(written.value("gain"), QJsonValue(0.3));
  QVERIFY(!written.contains("oldGain"));

  // With both keys, the id wins and the former key is dropped.
  ColorGenerator both { QColor(Qt::red) };
  both.read(QJsonObject {
    { "className", "ColorGenerator" },
    { "id", both.getId() },
    { "oldGain", "0.3" },
    { "gain", "0.6" }
  });
  gain = both.settings()->addSetting(SettingInfo::number("gain", "Gain").formerId("oldGain"));
  QCOMPARE(gain->value().toDouble(), 0.6);

  written = QJsonObject();
  both.write(written);
  QCOMPARE(written.value("gain"), QJsonValue(0.6));
  QVERIFY(!written.contains("oldGain"));
}

void TestSettings::keysOfUnreadSettingsStayPending()
{
  ColorGenerator source { QColor(Qt::red) };
  Setting* monitor = source.settings()->addSetting(SettingInfo::number("monitor", "Monitor").notStored());
  const QJsonObject obj {
    { "className", "ColorGenerator" },
    { "id", source.getId() },
    { "monitor", "0.2" },
    { "liveGain", "0.4" },
    { "meter", "0.8" }
  };
  source.read(obj);
  QCOMPARE(monitor->value().toDouble(), 0.0);

  // Neither read from a project file: their keys stay for the next save.
  Setting* liveGain = source.settings()->addSetting(SettingInfo::number("liveGain", "Live gain").notStored());
  Setting* meter = source.settings()->addSetting(SettingInfo::number("meter", "Meter").readOnly().notStored());
  QCOMPARE(liveGain->value().toDouble(), 0.0);
  QCOMPARE(meter->value().toDouble(), 0.0);

  QJsonObject written;
  source.write(written);
  QCOMPARE(written.value("monitor"), QJsonValue("0.2"));
  QCOMPARE(written.value("liveGain"), QJsonValue("0.4"));
  QCOMPARE(written.value("meter"), QJsonValue("0.8"));
}

void TestSettings::reservedKeysAreNotKept()
{
  MetaObjectRegistry::instance().addBuiltinTypes();
  Source::ptr red(new ColorGenerator(QColor(Qt::red)));

  TextureLayer first(red, makeMesh(), makeMesh());
  QJsonObject obj;
  first.write(obj);
  QVERIFY(obj.contains("destination"));
  QVERIFY(obj.contains("source"));

  // The shapes are read by the layer itself: their keys are not kept as they are in the file.
  QJsonObject shape = obj.value("destination").toObject();
  shape["futureShapeKey"] = "1";
  obj["destination"] = shape;
  obj["source"] = shape;

  TextureLayer second(red, makeMesh(), makeMesh());
  obj["id"] = second.getId();
  second.read(obj);

  // Moved after reading: what is written comes from the input shape, not from the file.
  const QPointF moved(10, 5);
  second.getInputShape()->setVertex(0, moved);

  QJsonObject written;
  second.write(written);
  QCOMPARE(written.value("id"), QJsonValue(second.getId()));
  QCOMPARE(written.value("source_id"), QJsonValue(red->getId()));
  QVERIFY(written.value("source").toObject().value("vertices") != shape.value("vertices"));

  // The shapes keep the keys they do not know.
  const QJsonObject writtenShape = written.value("destination").toObject();
  QCOMPARE(writtenShape.value("futureShapeKey"), QJsonValue("1"));
  QCOMPARE(writtenShape.value("vertices"), shape.value("vertices"));
  QCOMPARE(written.value("source").toObject().value("futureShapeKey"), QJsonValue("1"));
}

void TestSettings::pointSettingIsNotWritten()
{
  ColorGenerator source { QColor(Qt::red) };
  source.settings()->addSetting(SettingInfo::point("spot", "Spot"));

  QJsonObject written;
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("spot.*no text form"));
  source.write(written);
  QVERIFY(!written.contains("spot"));
  QVERIFY(written.contains("opacity"));
}

namespace {

/// Returns the description of the setting at path in a list made by describeSettings(), or an empty object.
QJsonObject describedAt(const QJsonArray& settings, const QString& path)
{
  for (const QJsonValue& entry : settings) {
    if (entry.toObject().value("path").toString() == path)
      return entry.toObject();
  }
  return QJsonObject();
}

} // namespace

void TestSettings::describesBoundsAndUnits()
{
  ColorGenerator source { QColor(Qt::red) };
  const QJsonArray settings = describeSettings(source.settings());

  const QJsonObject opacity = describedAt(settings, "opacity");
  QCOMPARE(opacity.value("type").toString(), QString("number"));
  QCOMPARE(opacity.value("minimum").toDouble(), 0.0);
  QCOMPARE(opacity.value("maximum").toDouble(), 1.0);
  QCOMPARE(opacity.value("default").toDouble(), 1.0);
  QCOMPARE(opacity.value("unit").toString(), QString("percent"));
  QCOMPARE(opacity.value("displayScale").toDouble(), 100.0);
  // Opacity accepts modulation; a setting does not unless it is declared so.
  QVERIFY(source.settings()->find("opacity")->info().isModulable());
  QVERIFY(!source.settings()->find("name")->info().isModulable());
  QCOMPARE(opacity.value("value").toDouble(), 1.0);
  QVERIFY(!opacity.value("description").toString().isEmpty());
  QVERIFY(!opacity.value("label").toString().isEmpty());

  // A setting without a bound or a unit leaves the keys out.
  const QJsonObject name = describedAt(settings, "name");
  QCOMPARE(name.value("type").toString(), QString("text"));
  QVERIFY(!name.contains("minimum"));
  QVERIFY(!name.contains("unit"));
  QVERIFY(!name.contains("displayScale"));

  // Declaration order: the id comes first.
  QCOMPARE(settings.first().toObject().value("path").toString(), QString("id"));
}

void TestSettings::describesNestedPaths()
{
  Source::ptr red(new ColorGenerator(QColor(Qt::red)));
  SourceLookup lookup({ red });
  TextureLayer layer(red, makeMesh(), makeMesh());
  const QJsonArray settings = describeSettings(layer.settings());

  const QJsonObject vertex = describedAt(settings, "output/vertices/0");
  QCOMPARE(vertex.value("type").toString(), QString("point"));
  QCOMPARE(vertex.value("value").toArray().size(), 2);
  QVERIFY(!describedAt(settings, "output/vertices/" + QString::number(MESH_SIZE * MESH_SIZE - 1)).isEmpty());
  QVERIFY(describedAt(settings, "output/vertices/" + QString::number(MESH_SIZE * MESH_SIZE)).isEmpty());

  const QJsonObject sourceId = describedAt(settings, "source_id");
  QVERIFY(!sourceId.value("options").toArray().isEmpty());
  const QJsonObject option = sourceId.value("options").toArray().first().toObject();
  QVERIFY(option.contains("id"));
  QVERIFY(option.contains("label"));

  // Every leaf of the tree is described, once.
  QCOMPARE(settings.size(), leafPaths(layer).size());
}

void TestSettings::valuesKeepLegacyKeys()
{
  ColorGenerator source { QColor(Qt::red) };
  const QJsonObject values = settingValues(source.settings());
  QStringList keys = values.keys();
  keys.sort();
  QCOMPARE(keys, QStringList({ "color", "height", "id", "locked", "name", "opacity", "resolution_linked",
                                "resolution_preset", "width", "x", "y" }));
  QCOMPARE(values.value("color").toString(), QString("#ff0000"));
  QCOMPARE(values.value("locked").toBool(true), false);
  QCOMPARE(values.value("id").toInt(), static_cast<int>(source.getId()));

  // A colour with an alpha keeps it.
  QVERIFY(source.settings()->find("color")->setValue(QColor(255, 0, 0, 128)));
  QCOMPARE(settingValues(source.settings()).value("color").toString(), QString("#80ff0000"));

  // Only the settings directly under the group: not those of a nested group or a list.
  Source::ptr red(new ColorGenerator(QColor(Qt::red)));
  SourceLookup lookup({ red });
  TextureLayer layer(red, makeMesh(), makeMesh());
  const QJsonObject layerValues = settingValues(layer.settings());
  QVERIFY(layerValues.contains("source_id"));
  QVERIFY(layerValues.contains("visible"));
  QVERIFY(!layerValues.contains("output"));
  QVERIFY(!layerValues.contains("vertices"));
}

void TestSettings::describesFlagsAndForms()
{
  SettingGroup group;
  group.addSetting(SettingInfo::boolean("flag", "Flag").defaultValue(true));
  group.addSetting(SettingInfo::range("span", "Span").bounds(0, 10).defaultValue(QPointF(1, 2)));
  group.addSetting(SettingInfo::point("spot", "Spot").bounds(-5, 20));
  group.addSetting(SettingInfo::number("fixed", "Fixed").readOnly().unit(SettingInfo::Degrees).step(0.5));
  group.addSetting(SettingInfo::choice("mode", "Mode", { { "a", "A" }, { "b", "B", "Does B." } }));
  Setting* hidden = group.addSetting(SettingInfo::color("tint", "Tint").hidden().defaultValue(QColor(1, 2, 3, 4)));
  hidden->setAvailable(false);

  const QJsonArray settings = describeSettings(&group);
  QCOMPARE(describedAt(settings, "flag").value("value"), QJsonValue(true));
  QCOMPARE(describedAt(settings, "span").value("default").toArray(), QJsonArray({ 1.0, 2.0 }));
  // The bounds of a range or a point are plain numbers, applying to each coordinate.
  const QJsonObject span = describedAt(settings, "span");
  QVERIFY(span.value("minimum").isDouble());
  QVERIFY(span.value("maximum").isDouble());
  QCOMPARE(span.value("minimum").toDouble(), 0.0);
  QCOMPARE(span.value("maximum").toDouble(), 10.0);
  const QJsonObject spot = describedAt(settings, "spot");
  QVERIFY(spot.value("minimum").isDouble());
  QVERIFY(spot.value("maximum").isDouble());
  QCOMPARE(spot.value("minimum").toDouble(), -5.0);
  QCOMPARE(spot.value("maximum").toDouble(), 20.0);
  QCOMPARE(describedAt(settings, "fixed").value("readOnly"), QJsonValue(true));
  QCOMPARE(describedAt(settings, "fixed").value("unit").toString(), QString("degrees"));
  QCOMPARE(describedAt(settings, "fixed").value("step").toDouble(), 0.5);
  const QJsonArray modeOptions = describedAt(settings, "mode").value("options").toArray();
  QCOMPARE(modeOptions.size(), 2);
  // The sentence of an option is given only when it has one.
  QVERIFY(!modeOptions.at(0).toObject().contains("description"));
  QCOMPARE(modeOptions.at(1).toObject().value("description").toString(), QString("Does B."));
  QVERIFY(!describedAt(settings, "flag").contains("readOnly"));
  QVERIFY(!describedAt(settings, "flag").contains("available"));

  // Hidden only concerns the panel: the setting is listed, with its alpha.
  QCOMPARE(describedAt(settings, "tint").value("available"), QJsonValue(false));
  QCOMPARE(describedAt(settings, "tint").value("default").toString(), QString("#04010203"));
  QVERIFY(!describedAt(settings, "flag").contains("active"));
}

void TestSettings::describesInactiveSettings()
{
  SettingGroup group;
  Setting* threeColors = group.addSetting(SettingInfo::boolean("three_colors", "Three Colors"));
  SettingCondition whileOn;
  whileOn.settingId = "three_colors";
  whileOn.values = { true };
  group.addSetting(SettingInfo::color("color_c", "Color C").activeIf({ whileOn }));
  QCOMPARE(describedAt(describeSettings(&group), "color_c").value("active"), QJsonValue(false));
  // A setting that counts says nothing.
  threeColors->setValue(true);
  QVERIFY(!describedAt(describeSettings(&group), "color_c").contains("active"));
}

namespace {

/// Appends the writable settings under node. The elements of a list are left out: they share
/// one description, so no single default value fits them all.
void collectResettable(SettingNode* node, QList<Setting*>* settings)
{
  if (node->kind() == SettingNode::SettingKind) {
    Setting* setting = static_cast<Setting*>(node);
    if (!setting->info().isReadOnly())
      settings->append(setting);
  }
  else if (node->kind() == SettingNode::GroupKind) {
    for (SettingNode* child : static_cast<SettingGroup*>(node)->children())
      collectResettable(child, settings);
  }
}

/// Returns the value of every setting of an object, by path.
QVariantMap settingValuesByPath(const Serializable& object)
{
  QVariantMap values;
  for (const QString& path : leafPaths(object))
    values.insert(path, object.settings()->find(path)->value());
  return values;
}

/// Returns the paths of the writable settings of an element that reset() changes or notifies.
QStringList settingsChangedByReset(Element& element)
{
  QStringList changed;
  QList<Setting*> settings;
  collectResettable(element.settings(), &settings);
  for (Setting* setting : settings) {
    const QVariantMap before = settingValuesByPath(element);
    QSignalSpy spy(&element, &Element::settingChanged);
    setting->reset();
    if (settingValuesByPath(element) != before || spy.count() != 0)
      changed.append(setting->path());
  }
  return changed;
}

/// Returns a mesh of two columns and two rows, as a new layer gets.
MShape::ptr makeFreshMesh()
{
  return MShape::ptr(new Mesh(QPointF(0, 0), QPointF(MESH_SPACING, 0),
                              QPointF(MESH_SPACING, MESH_SPACING), QPointF(0, MESH_SPACING)));
}

} // namespace

void TestSettings::resetKeepsFreshElements()
{
  // The default value of a setting is the value of a new element.
  ColorGenerator color;
  QCOMPARE(settingsChangedByReset(color), QStringList());
  Image image;
  QCOMPARE(settingsChangedByReset(image), QStringList());
  Video video;
  QCOMPARE(settingsChangedByReset(video), QStringList());

  Source::ptr red(new ColorGenerator(QColor(Qt::red)));
  Source::ptr picture(new Image);
  SourceLookup lookup({ red, picture });
  TextureLayer colorLayer(red, makeFreshMesh(), makeFreshMesh());
  QCOMPARE(settingsChangedByReset(colorLayer), QStringList());
  TextureLayer imageLayer(picture, makeFreshMesh(), makeFreshMesh());
  QCOMPARE(settingsChangedByReset(imageLayer), QStringList());

  // As listed through the MCP server.
  QCOMPARE(describedAt(describeSettings(video.settings()), "rate").value("default").toDouble(), 1.0);
  QCOMPARE(describedAt(describeSettings(video.settings()), "volume").value("default").toDouble(), 1.0);
}

void TestSettings::buttonDoesItsActionOnTrue()
{
  SettingGroup root;
  int presses = 0;
  Setting* go = root.addSetting(SettingInfo::boolean("go", "Go").momentary());
  go->bind([]() { return QVariant(true); },
           [&presses](const QVariant& value) { presses += value.toBool() ? 1 : 0; return true; });
  QVERIFY(go->info().isMomentary());
  QVERIFY(!go->info().isStored());
  // Whatever its owner reads, a button is never on.
  QCOMPARE(go->value().toBool(), false);
  QVERIFY(go->setValue(true));
  QVERIFY(go->setValue(true));
  QCOMPARE(presses, 2);
  QCOMPARE(go->value().toBool(), false);
  // Releasing does nothing.
  QVERIFY(go->setValue(false));
  QCOMPARE(presses, 2);
  // Nor does going back to the default value.
  go->reset();
  QCOMPARE(presses, 2);
}

void TestSettings::onlyBooleanCanBeButton()
{
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Only a Boolean setting can be a button"));
  const SettingInfo info = SettingInfo::number("go", "Go").momentary();
  QVERIFY(!info.isMomentary());
  QVERIFY(info.isStored());
}

namespace {

/// Returns a condition that holds while the setting id holds one of the values.
SettingCondition oneOf(const QString& id, const QVariantList& values)
{
  SettingCondition condition;
  condition.settingId = id;
  condition.values = values;
  return condition;
}

/// Returns a condition on the bounds of the setting id; an invalid QVariant leaves a side open.
SettingCondition bounded(const QString& id, const QVariant& minimum, const QVariant& maximum,
                         const QVariant& above = QVariant(), const QVariant& below = QVariant())
{
  SettingCondition condition;
  condition.settingId = id;
  condition.minimum = minimum;
  condition.maximum = maximum;
  condition.above = above;
  condition.below = below;
  return condition;
}

} // namespace

void TestSettings::activeFollowsBoolean()
{
  SettingGroup root;
  Setting* threeColors = root.addSetting(SettingInfo::boolean("three_colors", "Three Colors"));
  Setting* colorC = root.addSetting(SettingInfo::color("color_c", "Color C")
                                    .activeIf({ oneOf("three_colors", { true }) }));
  QVERIFY(!colorC->isActive());
  QVERIFY(threeColors->setValue(true));
  QVERIFY(colorC->isActive());
  // A setting without a condition always counts.
  QVERIFY(threeColors->isActive());
}

void TestSettings::activeFollowsChoice()
{
  SettingGroup root;
  Setting* shape = root.addSetting(SettingInfo::choice("shape", "Shape",
      { { "linear", "Linear" }, { "radial", "Radial" }, { "conic", "Conic" } })
      .defaultValue("linear"));
  Setting* center = root.addSetting(SettingInfo::point("center", "Center")
                                    .activeIf({ oneOf("shape", { "radial", "conic" }) }));
  QVERIFY(!center->isActive());
  QVERIFY(shape->setValue("conic"));
  QVERIFY(center->isActive());
  QVERIFY(shape->setValue("radial"));
  QVERIFY(center->isActive());
}

void TestSettings::activeFollowsInclusiveBounds()
{
  SettingGroup root;
  Setting* count = root.addSetting(SettingInfo::integer("count", "Count").bounds(1, 64).defaultValue(4));
  Setting* detail = root.addSetting(SettingInfo::number("detail", "Detail")
                                    .activeIf({ bounded("count", 2, 8) }));
  QVERIFY(detail->isActive());
  QVERIFY(count->setValue(8));
  QVERIFY(detail->isActive());
  QVERIFY(count->setValue(9));
  QVERIFY(!detail->isActive());
  QVERIFY(count->setValue(2));
  QVERIFY(detail->isActive());
  QVERIFY(count->setValue(1));
  QVERIFY(!detail->isActive());
}

void TestSettings::activeFollowsExclusiveBounds()
{
  SettingGroup root;
  Setting* speed = root.addSetting(SettingInfo::number("speed", "Speed").bounds(0.0, 120.0).defaultValue(0.0));
  Setting* reverse = root.addSetting(SettingInfo::boolean("reverse", "Reverse")
                                     .activeIf({ bounded("speed", QVariant(), QVariant(), 0.0, 60.0) }));
  QVERIFY(!reverse->isActive());
  QVERIFY(speed->setValue(0.5));
  QVERIFY(reverse->isActive());
  QVERIFY(speed->setValue(60.0));
  QVERIFY(!reverse->isActive());
  QVERIFY(speed->setValue(59.5));
  QVERIFY(reverse->isActive());
}

void TestSettings::activeNeedsEveryCondition()
{
  SettingGroup root;
  Setting* rings = root.addSetting(SettingInfo::number("rings", "Rings").bounds(0.0, 32.0).defaultValue(0.0));
  Setting* flow = root.addSetting(SettingInfo::number("flow", "Flow").bounds(0.0, 120.0).defaultValue(0.0));
  Setting* inward = root.addSetting(SettingInfo::boolean("flow_inward", "Flow Inward")
      .activeIf({ bounded("rings", QVariant(), QVariant(), 0.0), bounded("flow", QVariant(), QVariant(), 0.0) }));
  QVERIFY(!inward->isActive());
  QVERIFY(rings->setValue(0.5));
  QVERIFY(!inward->isActive());
  QVERIFY(flow->setValue(5.0));
  QVERIFY(inward->isActive());
  QVERIFY(rings->setValue(0.0));
  QVERIFY(!inward->isActive());
}

void TestSettings::activeIgnoresMissingSetting()
{
  SettingGroup root;
  Setting* colorC = root.addSetting(SettingInfo::color("color_c", "Color C")
                                    .activeIf({ oneOf("three_colors", { true }) }));
  QVERIFY(colorC->isActive());
}

void TestSettings::inactiveSettingStaysWritable()
{
  SettingGroup root;
  RecordingListener listener;
  root.setListener(&listener);
  Setting* threeColors = root.addSetting(SettingInfo::boolean("three_colors", "Three Colors"));
  Setting* colorC = root.addSetting(SettingInfo::color("color_c", "Color C")
                                    .activeIf({ oneOf("three_colors", { true }) }));
  listener.structureChanges = 0;
  QVERIFY(!colorC->isActive());
  QVERIFY(colorC->setValue(QColor(Qt::red)));
  QCOMPARE(colorC->value().value<QColor>(), QColor(Qt::red));
  // Turning a setting on or off is not a change of structure: the panel is not rebuilt.
  QVERIFY(threeColors->setValue(true));
  QVERIFY(colorC->isActive());
  QCOMPARE(listener.structureChanges, 0);
  QVERIFY(colorC->isAvailable());
}

namespace {

/// The outline of an L, in the output.
QVector<QPointF> lOutputOutline()
{
  return { QPointF(100, 100), QPointF(100, 400), QPointF(300, 400),
           QPointF(300, 300), QPointF(200, 300), QPointF(200, 100) };
}

/// The input outline of the L: the output one halved and moved, as a layer shows it.
QTransform lOutputToInput()
{
  QTransform transform;
  transform.translate(10, 20);
  transform.scale(0.5, 0.5);
  return transform;
}

/// Returns a texture layer of free shapes in the form of an L.
QSharedPointer<TextureLayer> makePathLayer()
{
  const QVector<QPointF> output = lOutputOutline();
  QVector<QPointF> input;
  for (const QPointF& vertex : output)
    input << lOutputToInput().map(vertex);
  Source::ptr image(new Image);
  return QSharedPointer<TextureLayer>(new TextureLayer(image, MShape::ptr(new Path(output)),
                                                       MShape::ptr(new Path(input))));
}

/// Whether every vertex of the input outline is the image of the output one.
bool inputIsImageOfOutput(const Layer& layer, const QTransform& outputToInput, qreal tolerance = 1e-6)
{
  const MShape::ptr output = layer.getShape();
  const MShape::ptr input = layer.getInputShape();
  if (output->nVertices() != input->nVertices())
    return false;
  for (int i = 0; i < output->nVertices(); i++)
  {
    if (QLineF(outputToInput.map(output->getVertex(i)), input->getVertex(i)).length() > tolerance)
      return false;
  }
  return true;
}

} // namespace

void TestSettings::inputPathFollowsOutputPath()
{
  QSharedPointer<TextureLayer> layer = makePathLayer();
  Path* output = static_cast<Path*>(layer->getShape().data());

  // A vertex moved by its setting, as OSC moves it.
  QVERIFY(layer->settings()->find("output/vertices/2")->setValue(QPointF(350, 450)));
  QCOMPARE(layer->getInputShape()->getVertex(2), lOutputToInput().map(QPointF(350, 450)));
  QVERIFY(inputIsImageOfOutput(*layer, lOutputToInput()));

  // A vertex added, then removed: the input outline has as many vertices.
  QVERIFY(output->insertVertex(1, QPointF(50, 250)));
  QCOMPARE(layer->getInputShape()->nVertices(), 7);
  QVERIFY(inputIsImageOfOutput(*layer, lOutputToInput()));
  QVERIFY(output->removeVertex(4));
  QCOMPARE(layer->getInputShape()->nVertices(), 6);
  QVERIFY(inputIsImageOfOutput(*layer, lOutputToInput()));

  // Moving the entire output carries the same part of the image and keeps the source outline.
  output->setHandles(0, QPointF(20, 10), QPointF(5, 15));
  const auto input = qSharedPointerCast<Path>(layer->getInputShape());
  const PathData before = input->pathData();
  const QScopedPointer<Path> original(static_cast<Path*>(output->clone()));
  const QTransform transform = QTransform().translate(10000, -20).rotate(30).scale(2, 2);
  const QTransform outputToInput = transform.inverted() * lOutputToInput();

  output->applyTransform(transform);
  QCOMPARE(input->getVertices(), before.vertices);
  QCOMPARE(input->handlesIn(), before.handlesIn);
  QCOMPARE(input->handlesOut(), before.handlesOut);
  QVERIFY(inputIsImageOfOutput(*layer, outputToInput));

  // Undo restores the snapshot. Drag and redo transform from that same snapshot.
  output->transformFrom(*original);
  QCOMPARE(output->getVertices(), original->getVertices());
  QCOMPARE(output->handlesOut(), original->handlesOut());
  output->transformFrom(*original, transform);
  QCOMPARE(input->getVertices(), before.vertices);
  QCOMPARE(input->handlesOut(), before.handlesOut);

  // Point edits still propagate with the updated mapping.
  output->setVertex(0, output->getVertex(0) + QPointF(0, 64));
  QVERIFY(inputIsImageOfOutput(*layer, outputToInput));
}

void TestSettings::inputPathMovesOnlyAsAWhole()
{
  QSharedPointer<TextureLayer> layer = makePathLayer();
  MShape::ptr input = layer->getInputShape();
  const QVector<QPointF> before = input->getVertices();

  // A vertex of the input outline does not move alone.
  QVERIFY(layer->settings()->find("input/vertices/0")->setValue(QPointF(0, 0)));
  QCOMPARE(input->getVertices(), before);
  input->setVertex(3, QPointF(999, 999));
  QCOMPARE(input->getVertices(), before);

  // The whole input outline moved and turned: the output stays, and the input follows it
  // from then on by the new transform.
  QTransform move;
  move.translate(5, -3);
  move.rotate(90);
  input->applyTransform(move);
  const QTransform outputToInput = lOutputToInput() * move;
  QCOMPARE(layer->getShape()->getVertices(), lOutputOutline());
  QVERIFY(inputIsImageOfOutput(*layer, outputToInput));
  QVERIFY(layer->settings()->find("output/vertices/1")->setValue(QPointF(80, 420)));
  QVERIFY(inputIsImageOfOutput(*layer, outputToInput));
}

void TestSettings::inputPathDoesNotDriftAfterManyEdits()
{
  QSharedPointer<TextureLayer> layer = makePathLayer();
  MShape::ptr output = layer->getShape();

  // A hundred moves of the output vertices, each one back and forth.
  const int nEdits = 100;
  for (int i = 0; i < nEdits; i++)
  {
    const int index = i % output->nVertices();
    const QPointF vertex = output->getVertex(index);
    output->setVertex(index, vertex + QPointF(i % 7 + 0.3, -(i % 5) - 0.7));
    output->setVertex(index, vertex);
  }
  QCOMPARE(output->getVertices(), lOutputOutline());
  QVERIFY(inputIsImageOfOutput(*layer, lOutputToInput(), 1e-9));
}
