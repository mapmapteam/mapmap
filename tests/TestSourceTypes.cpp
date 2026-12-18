/*
 * TestSourceTypes.cpp
 *
 * Unit tests for the registry of the kinds of sources (src/core/SourceTypes) and the
 * menu actions made from it (src/gui/AddSourceActions).
 *
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "TestSourceTypes.h"

#include "AddSourceActions.h"
#include "FloatImages.h"
#include "Generators.h"
#include "MappingManager.h"
#include "MetaObjectRegistry.h"
#include "ProjectReader.h"
#include "ProjectWriter.h"
#include "ShaderLibrary.h"
#include "SourceTypes.h"

#include <QAction>
#include <QBuffer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QWidget>

using namespace mmp;

namespace {

/// Type of the kind of source that the tests add, as written in project files.
const char* const DUMMY_TYPE = "test:dummy";

/// A kind of source that MainWindow does not know: a colour of its own type.
class DummySource : public ColorGenerator
{
public:
  explicit DummySource(int id) : ColorGenerator(id) {}
  QString typeName() const override { return QString::fromLatin1(DUMMY_TYPE); }
};

/// Registers the dummy kind of source, as a generator.
void addDummyType()
{
  SourceTypeInfo info;
  info.id = QString::fromLatin1(DUMMY_TYPE);
  info.kind = SourceTypeInfo::Generator;
  info.name = []() { return QStringLiteral("Dummy"); };
  info.menuText = []() { return QStringLiteral("&Dummy"); };
  info.create = [](uid id) -> Source* { return new DummySource(int(id)); };
  SourceTypeRegistry::instance().add(info);
}

} // namespace

void TestSourceTypes::initTestCase()
{
  MetaObjectRegistry::instance().addBuiltinTypes();
  ShaderLibrary::loadShipped();
}

void TestSourceTypes::cleanup()
{
  SourceTypeRegistry::instance().remove(QString::fromLatin1(DUMMY_TYPE));
}

void TestSourceTypes::builtinTypesAreRegistered()
{
  const SourceTypeRegistry& registry = SourceTypeRegistry::instance();
  for (const QString& id : { ProjectTypes::VIDEO, ProjectTypes::CAMERA, ProjectTypes::IMAGE })
    QVERIFY2(registry.find(id), qPrintable(id));
  // Under the names of earlier versions too.
  QCOMPARE(registry.find("Video")->kind, SourceTypeInfo::Video);
  QCOMPARE(registry.find("Camera")->kind, SourceTypeInfo::Video);
  QCOMPARE(registry.find("Image")->kind, SourceTypeInfo::Image);

  // The generators, in the order of their menu: the tools to fit shapes, then the patterns.
  QStringList generators;
  for (const SourceTypeInfo* type : registry.types(SourceTypeInfo::Generator))
    generators << type->id;
  QStringList expected = { "mapmap.shaders:checker.fs", "mapmap.shaders:grid.fs",
                           ProjectTypes::COLOR_GENERATOR, "mapmap.shaders:color-wheel.fs",
                           "mapmap.shaders:gradient.fs", "mapmap.shaders:noise.fs",
                           ProjectTypes::TEXT_GENERATOR };
  // Reaction Diffusion keeps its state in images of floating-point numbers: it is offered
  // only where the graphics card draws into them (see FloatImages).
  if (FloatImages::isSupported())
    expected << "mapmap.shaders:reaction-diffusion.fs";
  QCOMPARE(generators, expected);

  // The colour keeps its shortcut.
  QCOMPARE(registry.find("ColorGenerator")->shortcut, QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_A));
}

void TestSourceTypes::categoriesHaveAWordForMcp()
{
  QCOMPARE(SourceTypeInfo::categoryWord(SourceTypeInfo::Video), QString("video"));
  QCOMPARE(SourceTypeInfo::categoryWord(SourceTypeInfo::Image), QString("image"));
  QCOMPARE(SourceTypeInfo::categoryWord(SourceTypeInfo::Live), QString("live"));
  QCOMPARE(SourceTypeInfo::categoryWord(SourceTypeInfo::Generator), QString("generator"));
  QCOMPARE(SourceTypeInfo::categoryWord(SourceTypeInfo::Unknown), QString("unknown"));
}

void TestSourceTypes::sourcesNameTheirKind()
{
  const SourceTypeRegistry& registry = SourceTypeRegistry::instance();
  Camera camera;
  QCOMPARE(registry.nameOf(&camera), QString("Camera"));
  QScopedPointer<Source> checker(registry.create("CheckerGenerator", NULL_UID));
  QCOMPARE(checker->typeName(), QString("mapmap.shaders:checker.fs"));
  QCOMPARE(registry.nameOf(checker.data()), QString("Checker"));
  QCOMPARE(registry.typeOf(checker.data())->kind, SourceTypeInfo::Generator);
}

void TestSourceTypes::newTypeIsOfferedInTheAddMenu()
{
  addDummyType();

  QWidget window;
  QString added;
  const QList<QAction*> actions = makeAddSourceActions(
      SourceTypeInfo::Generator, &window, [&added](const QString& typeId) { added = typeId; });

  QAction* dummy = nullptr;
  for (QAction* action : actions)
    if (action->text() == QLatin1String("&Dummy"))
      dummy = action;
  QVERIFY(dummy);
  dummy->trigger();
  QCOMPARE(added, QString::fromLatin1(DUMMY_TYPE));

  // The new source is made from the registry, with its own type.
  QScopedPointer<Source> source(SourceTypeRegistry::instance().create(added, NULL_UID));
  QVERIFY(source);
  QCOMPARE(source->typeName(), QString::fromLatin1(DUMMY_TYPE));
  QCOMPARE(SourceTypeRegistry::instance().nameOf(source.data()), QString("Dummy"));

  // A shortcut works with the menu closed: the action is also on the window.
  for (QAction* action : actions)
    QCOMPARE(window.actions().contains(action), !action->shortcut().isEmpty());
}

void TestSourceTypes::newTypeIsReadFromProjects()
{
  addDummyType();

  const QByteArray project = R"({
    "version": "1.0.0-beta.2",
    "sources": [ { "className": "test:dummy", "id": 1, "name": "mine", "color": "#ff0000ff" } ],
    "layers": []
  })";

  MappingManager manager;
  QBuffer input;
  input.setData(project);
  input.open(QIODevice::ReadOnly);
  ProjectReader reader(manager);
  QVERIFY2(reader.readFile(&input), qPrintable(reader.errorString()));
  QCOMPARE(manager.nSources(), 1);
  QCOMPARE(manager.getSource(0)->typeName(), QString::fromLatin1(DUMMY_TYPE));
  QCOMPARE(manager.getSource(0)->getName(), QString("mine"));

  // And written back under its type.
  QBuffer output;
  output.open(QIODevice::WriteOnly);
  ProjectWriter writer(manager);
  writer.writeFile(&output);
  const QJsonObject saved = QJsonDocument::fromJson(output.data()).object();
  const QJsonObject source = saved.value("sources").toArray().at(0).toObject();
  QCOMPARE(source.value(ProjectLabels::TYPE).toString(), QString::fromLatin1(DUMMY_TYPE));
}

void TestSourceTypes::formerTypesAreFollowed()
{
  addDummyType();
  SourceTypeRegistry& registry = SourceTypeRegistry::instance();
  registry.addAlias("test.former_dummy", DUMMY_TYPE);
  QVERIFY(registry.find("test.former_dummy"));
  QCOMPARE(registry.find("test.former_dummy")->id, QString::fromLatin1(DUMMY_TYPE));

  // Removing a type removes the aliases to it.
  registry.remove(DUMMY_TYPE);
  QVERIFY(!registry.find("test.former_dummy"));
}

void TestSourceTypes::unknownTypeMakesNoSource()
{
  QVERIFY(!SourceTypeRegistry::instance().find("test.unknown"));
  QVERIFY(!SourceTypeRegistry::instance().create("test.unknown", NULL_UID));
}
