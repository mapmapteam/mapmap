/*
 * TestEffects.cpp
 *
 * Unit tests for the effects put on sources and layers (src/core/Effect, EffectTypes,
 * EffectRenderer, and their use by Element, Texture and ShapeRenderer).
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "TestEffects.h"

#include "Effect.h"
#include "EffectTypes.h"
#include "Generators.h"
#include "Layer.h"
#include "Mesh.h"
#include "ShaderLibrary.h"
#include "SourceTypes.h"

#include <QTemporaryDir>


using namespace mmp;

namespace {

/// Side of the images drawn into, and of the generators, in pixels.
const int SIZE = 64;

/// The shipped effect.
const char* const COLOR_ADJUSTMENT = "mapmap.shaders:color-adjustment.fs";

/// Identifier of the effects written by the tests.
const char* const TEST_ID = "test.effects:effect.fs";

/// An effect that shows its image as it is.
const char* const IDENTITY_BODY = "void main() { gl_FragColor = IMG_THIS_PIXEL(inputImage); }\n";

/// Returns the shader of an effect with an inputImage, the extra inputs given as JSON objects.
IsfEffect::ShaderPtr effectShader(const QByteArray& body, const QByteArray& extraInputs = QByteArray())
{
  const QByteArray text = "/*{ \"INPUTS\": [ { \"NAME\": \"inputImage\", \"TYPE\": \"image\" }" + extraInputs +
                          " ] }*/\n" + body;
  return IsfEffect::ShaderPtr(new IsfShader(IsfShader::fromText(text, TEST_ID, "effect.fs")));
}

/// An effect with two settings, a number and a point.
IsfEffect::ShaderPtr settingsShader()
{
  return effectShader(IDENTITY_BODY,
                      R"(, { "NAME": "amount", "TYPE": "float", "MIN": 0.0, "MAX": 1.0, "DEFAULT": 0.25 },
                         { "NAME": "spot", "TYPE": "point2D", "DEFAULT": [0.5, 0.5] })");
}

/// Returns the paths of the settings below a group, in declaration order.
QStringList leafPaths(SettingNode* node)
{
  QStringList paths;
  if (node->kind() == SettingNode::SettingKind)
    return { node->path() };
  if (node->kind() == SettingNode::GroupKind)
    for (SettingNode* child : static_cast<SettingGroup*>(node)->children())
      paths << leafPaths(child);
  return paths;
}

/// Returns a mesh of four corners covering a square of side SIZE.
MShape::ptr makeQuad()
{
  return MShape::ptr(new Mesh(QPointF(0, 0), QPointF(SIZE, 0), QPointF(SIZE, SIZE), QPointF(0, SIZE)));
}

} // namespace

void TestEffects::initTestCase()
{
  // The shipped shaders, from the sources (see MAPMAP_SHADERS_SOURCE_DIR in tests.pro).
  QVERIFY(ShaderLibrary::loadShipped() >= 2);
}

void TestEffects::effectDeclaresItsInputs()
{
  const IsfEffect::ShaderPtr shader = settingsShader();
  QVERIFY2(shader->isValid(), qPrintable(shader->error()));
  IsfEffect effect(shader);
  QCOMPARE(effect.typeName(), QString(TEST_ID));
  QCOMPARE(effect.effectName(), QString("Effect"));
  QCOMPARE(leafPaths(effect.settings()), QStringList({ "enabled", "amount", "spot" }));
  QVERIFY(effect.isEnabled());
  QVERIFY(effect.canDrawOnSource());
  QVERIFY(effect.canDrawOnLayer());
  QCOMPARE(effect.settings()->find("amount")->value().toDouble(), 0.25);
}

void TestEffects::effectIdsAreUnique()
{
  const IsfEffect::ShaderPtr shader = settingsShader();
  IsfEffect first(shader);
  IsfEffect second(shader);
  QVERIFY(first.getId() != second.getId());
  QVERIFY(Effect::getUidAllocator().exists(first.getId()));
}

void TestEffects::cloneHasNewIdAndSameSettings()
{
  IsfEffect effect(settingsShader());
  QVERIFY(effect.settings()->find("amount")->setValue(0.75));
  QVERIFY(effect.settings()->find("spot")->setValue(QPointF(0.1, 0.9)));
  effect.setEnabled(false);

  QScopedPointer<Effect> copy(effect.clone());
  QVERIFY(copy->getId() != effect.getId());
  QCOMPARE(copy->typeName(), effect.typeName());
  QCOMPARE(copy->settings()->find("amount")->value().toDouble(), 0.75);
  QCOMPARE(copy->settings()->find("spot")->value().toPointF(), QPointF(0.1, 0.9));
  QVERIFY(!copy->isEnabled());
}

void TestEffects::shaderLibraryRegistersEffects()
{
  QTemporaryDir folder;
  QVERIFY(folder.isValid());
  auto writeFile = [&folder](const QString& name, const QByteArray& text) {
    QFile file(folder.filePath(name));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(text);
  };
  writeFile("plain.fs", "/*{ \"INPUTS\": [] }*/\nvoid main() { gl_FragColor = vec4(1.0); }\n");
  writeFile("tint.fs", "/*{ \"INPUTS\": [ { \"NAME\": \"inputImage\", \"TYPE\": \"image\" } ] }*/\n"
                       "void main() { gl_FragColor = IMG_THIS_PIXEL(inputImage); }\n");

  QCOMPARE(ShaderLibrary::loadFolder(folder.path(), "test.library:"), 2);
  QVERIFY(SourceTypeRegistry::instance().find("test.library:plain.fs"));
  QVERIFY(!EffectTypeRegistry::instance().find("test.library:plain.fs"));
  QVERIFY(!SourceTypeRegistry::instance().find("test.library:tint.fs"));
  const EffectTypeInfo* tint = EffectTypeRegistry::instance().find("test.library:tint.fs");
  QVERIFY(tint);
  QCOMPARE(tint->name(), QString("Tint"));

  QScopedPointer<Effect> effect(EffectTypeRegistry::instance().create("test.library:tint.fs", NULL_UID));
  QVERIFY(effect);
  QCOMPARE(effect->typeName(), QString("test.library:tint.fs"));

  SourceTypeRegistry::instance().remove("test.library:plain.fs");
  EffectTypeRegistry::instance().remove("test.library:tint.fs");
}

void TestEffects::colorAdjustmentIsShipped()
{
  const EffectTypeInfo* type = EffectTypeRegistry::instance().find(COLOR_ADJUSTMENT);
  QVERIFY(type);
  QCOMPARE(type->name(), QString("Color Adjustment"));
  QScopedPointer<Effect> effect(EffectTypeRegistry::instance().create(COLOR_ADJUSTMENT, NULL_UID));
  QCOMPARE(leafPaths(effect->settings()), QStringList({ "enabled", "brightness", "contrast", "saturation", "hue" }));
  // Each setting says what it does.
  for (const QString& path : leafPaths(effect->settings()))
    QVERIFY2(!effect->settings()->find(path)->info().description().isEmpty(), qPrintable(path));
}

void TestEffects::pendingEffectWritesBackWhatItRead()
{
  const QJsonObject saved {
    { "className", "test.missing:glow.fs" }, { "id", 9001 }, { "radius", 3 }, { "enabled", true }
  };
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Keeping the effect of type test.missing:glow.fs"));
  QScopedPointer<Effect> effect(Effect::fromJson(saved));
  QVERIFY(effect);
  QVERIFY(qobject_cast<PendingEffect*>(effect.data()));
  QCOMPARE(effect->getId(), uid(9001));
  QVERIFY(!effect->canDrawOnSource());
  QVERIFY(!effect->canDrawOnLayer());

  QJsonObject written;
  effect->write(written);
  QCOMPARE(written, saved);

  effect->setEnabled(false);
  effect->write(written);
  QCOMPARE(written.value("enabled").toBool(true), false);
  QCOMPARE(written.value("radius").toInt(), 3);
}

void TestEffects::effectSettingsHaveTheirPath()
{
  ColorGenerator source{QColor(Qt::red)};
  const int childrenBefore = int(source.settings()->children().size());
  Effect::ptr effect(new IsfEffect(settingsShader()));
  QSignalSpy structure(&source, &Element::effectsChanged);
  source.insertEffect(0, effect);
  QCOMPARE(structure.count(), 1);

  const QString path = QString("effect/%1/amount").arg(effect->getId());
  Setting* amount = source.settings()->find(path);
  QVERIFY(amount);
  QVERIFY(source.settings()->findNode("effect")->kind() == SettingNode::GroupKind);
  QVERIFY(static_cast<SettingGroup*>(source.settings()->findNode("effect"))->isHiddenFromPanel());

  QSignalSpy changes(&source, &Element::settingChanged);
  QVERIFY(amount->setValue(0.5));
  QCOMPARE(changes.count(), 1);
  QCOMPARE(changes.at(0).at(1).toString(), path);

  // Taken out, the tree is as before.
  QCOMPARE(source.takeEffect(effect->getId()), effect);
  QVERIFY(!source.settings()->findNode("effect"));
  QCOMPARE(int(source.settings()->children().size()), childrenBefore);
  QCOMPARE(effect->settings()->find("amount")->value().toDouble(), 0.5);
}

void TestEffects::takeAndInsertKeepTheId()
{
  ColorGenerator source{QColor(Qt::red)};
  Effect::ptr first(new IsfEffect(settingsShader()));
  Effect::ptr second(new IsfEffect(settingsShader()));
  source.insertEffect(0, first);
  source.insertEffect(1, second);

  int index = -1;
  const uid id = first->getId();
  Effect::ptr taken = source.takeEffect(id, &index);
  QCOMPARE(index, 0);
  QCOMPARE(taken->getId(), id);
  QVERIFY(Effect::getUidAllocator().exists(id));
  QVERIFY(source.effectById(id).isNull());

  source.insertEffect(index, taken);
  QCOMPARE(source.effects().first()->getId(), id);
  QVERIFY(source.settings()->find(QString("effect/%1/amount").arg(id)));

  // An effect already there, or none, is not added.
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("null or already there"));
  source.insertEffect(0, taken);
  QCOMPARE(source.effects().size(), 2);
  QVERIFY(source.takeEffect(NULL_UID).isNull());
}

void TestEffects::onlyTheFirstEnabledEffectActs()
{
  ColorGenerator source{QColor(Qt::red)};
  QVERIFY(!source.activeEffect());
  Effect::ptr first(new IsfEffect(settingsShader()));
  Effect::ptr second(new IsfEffect(settingsShader()));
  source.insertEffect(0, first);
  source.insertEffect(1, second);
  QCOMPARE(source.activeEffect(), first.data());

  // Turned off, it leaves the image as it is; the second one still does nothing.
  QVERIFY(source.settings()->find(QString("effect/%1/enabled").arg(first->getId()))->setValue(false));
  QVERIFY(!first->isEnabled());
  QVERIFY(!source.activeEffect());
}

void TestEffects::cloneOfLayerCopiesItsEffect()
{
  Source::ptr source(new ColorGenerator(QColor(Qt::red)));
  TextureLayer layer(source, makeQuad(), makeQuad());
  Effect::ptr effect(new IsfEffect(settingsShader()));
  QVERIFY(effect->settings()->find("amount")->setValue(0.5));
  layer.insertEffect(0, effect);

  QScopedPointer<Layer> copy(layer.clone());
  QCOMPARE(copy->effects().size(), 1);
  const Effect::ptr copied = copy->effects().first();
  QVERIFY(copied->getId() != effect->getId());
  QCOMPARE(copied->settings()->find("amount")->value().toDouble(), 0.5);
  QVERIFY(copy->settings()->find(QString("effect/%1/amount").arg(copied->getId())));
}


void TestEffects::elementWithoutEffectWritesNoEffects()
{
  ColorGenerator source{QColor(Qt::red)};
  QJsonObject obj;
  source.write(obj);
  QVERIFY(!obj.contains("effects"));
}

void TestEffects::effectsAreWrittenAndReadBack()
{
  ColorGenerator source{QColor(Qt::red)};
  Effect::ptr effect(EffectTypeRegistry::instance().create(COLOR_ADJUSTMENT, NULL_UID));
  QVERIFY(effect->settings()->find("hue")->setValue(90.0));
  effect->setEnabled(false);
  source.insertEffect(0, effect);

  QJsonObject obj;
  source.write(obj);
  const QJsonArray effects = obj.value("effects").toArray();
  QCOMPARE(effects.size(), 1);
  const QJsonObject written = effects.first().toObject();
  QCOMPARE(written.value("className").toString(), QString(COLOR_ADJUSTMENT));
  QCOMPARE(written.value("id").toInt(), int(effect->getId()));
  QCOMPARE(written.value("enabled").toBool(true), false);
  QCOMPARE(written.value("hue").toDouble(), 90.0);
  QVERIFY(!written.value("shader_hash").toString().isEmpty());

  // Read by another source, once the first one is gone with its effect.
  const QJsonObject copy = obj;
  source.takeEffect(effect->getId());
  effect.reset();
  ColorGenerator other{QColor(Qt::blue)};
  QJsonObject otherObj = copy;
  otherObj["id"] = int(other.getId());
  other.read(otherObj);
  QCOMPARE(other.effects().size(), 1);
  const Effect::ptr read = other.effects().first();
  QCOMPARE(read->getId(), uid(written.value("id").toInt()));
  QCOMPARE(read->settings()->find("hue")->value().toDouble(), 90.0);
  QVERIFY(!read->isEnabled());

  QJsonObject again;
  other.write(again);
  QCOMPARE(again.value("effects"), copy.value("effects"));
}

void TestEffects::damagedEffectsAreSkipped_data()
{
  QTest::addColumn<QJsonValue>("effects");
  QTest::addColumn<int>("kept");
  QTest::addColumn<QString>("warning");
  QTest::newRow("not an array") << QJsonValue("glow") << 0 << "not an array";
  QTest::newRow("not an object") << QJsonValue(QJsonArray { 3 }) << 0 << "not an object";
  QTest::newRow("no type") << QJsonValue(QJsonArray { QJsonObject { { "id", 5 } } }) << 0 << "without a type";
  QTest::newRow("no id") << QJsonValue(QJsonArray { QJsonObject { { "className", COLOR_ADJUSTMENT } } })
                         << 1 << "given a new one";
  QTest::newRow("second effect")
      << QJsonValue(QJsonArray { QJsonObject { { "className", COLOR_ADJUSTMENT } },
                                 QJsonObject { { "className", COLOR_ADJUSTMENT } } })
      << 2 << "does nothing";
}

void TestEffects::damagedEffectsAreSkipped()
{
  QFETCH(QJsonValue, effects);
  QFETCH(int, kept);
  QFETCH(QString, warning);

  ColorGenerator source{QColor(Qt::red)};
  QJsonObject obj;
  source.write(obj);
  obj["effects"] = effects;
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression(warning));
  source.read(obj);
  QCOMPARE(source.effects().size(), kept);
}











