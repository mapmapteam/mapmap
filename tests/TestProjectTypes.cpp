/*
 * TestProjectTypes.cpp
 *
 * Unit tests for the types written in project files (src/core/ProjectTypes): their form
 * "<provider>:<name>", the names of earlier versions, and the types MapMap registers.
 *
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "TestProjectTypes.h"

#include "Layer.h"
#include "MetaObjectRegistry.h"
#include "ProjectTypes.h"
#include "Shape.h"
#include "SourceTypes.h"

#include <QJsonObject>
#include <QScopedPointer>

using namespace mmp;

namespace {

/// Id given to the layers made by the tests.
const int TEST_LAYER_ID = 9001;

/// Id given to the sources made by the tests.
const int TEST_SOURCE_ID = 9002;

}

void TestProjectTypes::idsHaveAProviderAndAName_data()
{
  QTest::addColumn<QString>("id");
  QTest::addColumn<bool>("valid");
  QTest::newRow("core") << "mapmap:video" << true;
  QTest::newRow("core, two words") << "mapmap:color-generator" << true;
  QTest::newRow("shader") << "mapmap.shaders:checker.fs" << true;
  QTest::newRow("extension, path") << "io.github.exemple.atelier:shaders/vagues.fs" << true;
  QTest::newRow("underscore") << "acme:ondes_radiales" << true;
  QTest::newRow("no provider") << "Video" << false;
  QTest::newRow("dotted, no provider") << "test.dummy" << false;
  QTest::newRow("empty provider") << ":video" << false;
  QTest::newRow("empty name") << "mapmap:" << false;
  QTest::newRow("capital") << "mapmap:Video" << false;
  QTest::newRow("space") << "mapmap:color generator" << false;
  QTest::newRow("two colons") << "acme:ondes:radiales" << false;
  QTest::newRow("empty") << "" << false;
}

void TestProjectTypes::idsHaveAProviderAndAName()
{
  QFETCH(QString, id);
  QFETCH(bool, valid);
  QCOMPARE(ProjectTypes::isValidId(id), valid);
}

void TestProjectTypes::formerNamesLeadToTheirIds_data()
{
  QTest::addColumn<QString>("written");
  QTest::addColumn<QString>("id");
  QTest::newRow("video") << "Video" << ProjectTypes::VIDEO;
  QTest::newRow("camera") << "Camera" << ProjectTypes::CAMERA;
  QTest::newRow("image") << "Image" << ProjectTypes::IMAGE;
  QTest::newRow("syphon") << "Syphon" << ProjectTypes::SYPHON;
  QTest::newRow("colour generator") << "ColorGenerator" << ProjectTypes::COLOR_GENERATOR;
  QTest::newRow("texture layer") << "TextureLayer" << ProjectTypes::TEXTURE_LAYER;
  QTest::newRow("texture mapping") << "TextureMapping" << ProjectTypes::TEXTURE_LAYER;
  QTest::newRow("quad") << "Quad" << ProjectTypes::QUAD;
  QTest::newRow("mesh") << "Mesh" << ProjectTypes::MESH;
  QTest::newRow("triangle") << "Triangle" << ProjectTypes::TRIANGLE;
  QTest::newRow("ellipse") << "Ellipse" << ProjectTypes::ELLIPSE;
  QTest::newRow("current id") << "mapmap:mesh" << ProjectTypes::MESH;
  QTest::newRow("extension") << "acme:ondes" << "acme:ondes";
  QTest::newRow("unknown name") << "Unknown" << "Unknown";
}

void TestProjectTypes::formerNamesLeadToTheirIds()
{
  QFETCH(QString, written);
  QFETCH(QString, id);
  QCOMPARE(ProjectTypes::fromFormerName(written), id);
}

void TestProjectTypes::typeIsReadFromEitherKey()
{
  QCOMPARE(ProjectTypes::typeOf(QJsonObject{ { "type", "mapmap:mesh" } }), ProjectTypes::MESH);
  QCOMPARE(ProjectTypes::typeOf(QJsonObject{ { "className", "Mesh" } }), ProjectTypes::MESH);
  QCOMPARE(ProjectTypes::typeOf(QJsonObject{ { "type", "mapmap:triangle" }, { "className", "Mesh" } }),
           ProjectTypes::TRIANGLE);
  QCOMPARE(ProjectTypes::typeOf(QJsonObject{ { "id", 1 } }), QString());
}

void TestProjectTypes::everySourceTypeHasAProvider()
{
  const SourceTypeRegistry& registry = SourceTypeRegistry::instance();
  for (SourceTypeInfo::Kind kind : { SourceTypeInfo::Video, SourceTypeInfo::Image,
                                     SourceTypeInfo::Live, SourceTypeInfo::Generator })
  {
    for (const SourceTypeInfo* type : registry.types(kind))
    {
      QVERIFY2(ProjectTypes::isValidId(type->id), qPrintable(type->id));
      QScopedPointer<Source> source(type->create ? type->create(TEST_SOURCE_ID) : nullptr);
      if (source)
        QCOMPARE(source->typeName(), type->id);
    }
  }
}

void TestProjectTypes::everyLayerAndShapeTypeHasAProvider()
{
  MetaObjectRegistry::instance().addBuiltinTypes();
  const MetaObjectRegistry& registry = MetaObjectRegistry::instance();
  const QMetaObject* layerClass = registry.getMetaObject(ProjectTypes::TEXTURE_LAYER);
  QVERIFY(layerClass);
  QScopedPointer<QObject> layer(layerClass->newInstance(Q_ARG(int, TEST_LAYER_ID)));
  QCOMPARE(qobject_cast<Layer*>(layer.data())->typeName(), ProjectTypes::TEXTURE_LAYER);

  for (const QString& id : { ProjectTypes::QUAD, ProjectTypes::MESH, ProjectTypes::TRIANGLE,
                             ProjectTypes::ELLIPSE })
  {
    const QMetaObject* shapeClass = registry.getMetaObject(id);
    QVERIFY2(shapeClass, qPrintable(id));
    QScopedPointer<QObject> shape(shapeClass->newInstance());
    QCOMPARE(qobject_cast<MShape*>(shape.data())->typeName(), id);
  }
}

void TestProjectTypes::sourceTypeWithoutProviderIsRefused()
{
  SourceTypeInfo info;
  info.id = QStringLiteral("nodomain");
  info.kind = SourceTypeInfo::Generator;
  info.name = []() { return QStringLiteral("No domain"); };
  SourceTypeRegistry::instance().add(info);
  QVERIFY(!SourceTypeRegistry::instance().find(QStringLiteral("nodomain")));
}
