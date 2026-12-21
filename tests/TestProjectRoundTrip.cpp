/*
 * TestProjectRoundTrip.cpp
 *
 * (c) 2026 Alexandre Quessy
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "TestProjectRoundTrip.h"

#include "Effect.h"

#include <QBuffer>
#include <algorithm>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTemporaryDir>

#include "Ellipse.h"
#include "Path.h"
#include "Generators.h"
#include "MappingManager.h"
#include "MetaObjectRegistry.h"
#include "IsfGenerator.h"
#include "PendingSource.h"
#include "Source.h"
#include "ProjectReader.h"
#include "ProjectWriter.h"
#include "ShaderLibrary.h"
#include "SourceTypes.h"

using namespace mmp;

namespace {

/// Alpha of an opaque colour.
const int OPAQUE_ALPHA = 255;

QString fixturesDir()
{
  return QStringLiteral(MAPMAP_TEST_FIXTURES_DIR);
}

QByteArray readFixture(const QString& path)
{
  QFile file(path);
  if (!file.open(QFile::ReadOnly))
    return QByteArray();
  return file.readAll();
}

bool readProject(MappingManager& manager, const QByteArray& data, QString* errorString = nullptr)
{
  QBuffer buffer;
  buffer.setData(data);
  buffer.open(QIODevice::ReadOnly);
  ProjectReader reader(manager);
  bool ok = reader.readFile(&buffer);
  if (errorString)
    *errorString = reader.errorString();
  return ok;
}

QByteArray writeProject(MappingManager& manager)
{
  QBuffer buffer;
  buffer.open(QIODevice::WriteOnly);
  ProjectWriter writer(manager);
  writer.writeFile(&buffer);
  return buffer.data();
}

/// Returns the JSON text of a value, shortened to keep failure messages readable.
QString jsonText(const QJsonValue& value)
{
  const int maxLength = 80;
  QString text;
  if (value.isObject())
    text = QString::fromUtf8(QJsonDocument(value.toObject()).toJson(QJsonDocument::Compact));
  else if (value.isArray())
    text = QString::fromUtf8(QJsonDocument(value.toArray()).toJson(QJsonDocument::Compact));
  else // Wrap scalars in an array to get their JSON text, then strip the brackets.
    text = QString::fromUtf8(QJsonDocument(QJsonArray{value}).toJson(QJsonDocument::Compact)).mid(1).chopped(1);
  return text.size() > maxLength ? text.left(maxLength) + "..." : text;
}

/// Appends to diffs every value of expected that is missing or different in
/// actual, named by its path (eg. "layers[0].destination.vertices").
/// Keys only present in actual are ignored: new properties with default values
/// are allowed to appear when an older project is saved again.
void collectLostValues(const QJsonValue& expected, const QJsonValue& actual,
                       const QString& path, QStringList& diffs)
{
  if (expected.isObject() && actual.isObject())
  {
    const QJsonObject expectedObj = expected.toObject();
    const QJsonObject actualObj   = actual.toObject();
    for (auto it = expectedObj.constBegin(); it != expectedObj.constEnd(); ++it)
    {
      QString childPath = path.isEmpty() ? it.key() : path + "." + it.key();
      if (!actualObj.contains(it.key()))
        diffs << QString("%1: lost (was %2)").arg(childPath, jsonText(it.value()));
      else
        collectLostValues(it.value(), actualObj.value(it.key()), childPath, diffs);
    }
  }
  else if (expected.isArray() && actual.isArray())
  {
    const QJsonArray expectedArr = expected.toArray();
    const QJsonArray actualArr   = actual.toArray();
    if (expectedArr.size() != actualArr.size())
    {
      diffs << QString("%1: %2 elements instead of %3")
               .arg(path).arg(actualArr.size()).arg(expectedArr.size());
      return;
    }
    for (int i = 0; i < expectedArr.size(); i++)
      collectLostValues(expectedArr[i], actualArr[i], QString("%1[%2]").arg(path).arg(i), diffs);
  }
  else if (expected != actual)
  {
    diffs << QString("%1: %2 instead of %3").arg(path, jsonText(actual), jsonText(expected));
  }
}

/// Converts just the fields stored as strings in the original JSON fixtures.
QJsonObject expectedNativeSettings(QJsonObject object)
{
  for (auto it = object.begin(); it != object.end(); ++it)
  {
    const QJsonValue value = it.value();
    if (value.isObject())
      it.value() = expectedNativeSettings(value.toObject());
    else if (value.isArray() && (it.key() == "layers" || it.key() == "sources"))
    {
      QJsonArray converted;
      for (const QJsonValue& entry : value.toArray())
        converted.append(expectedNativeSettings(entry.toObject()));
      it.value() = converted;
    }
    else if (value.isString())
    {
      static const QStringList numbers = { "opacity", "volume", "rate", "n_rows", "n_columns", "depth" };
      static const QStringList flags = { "locked", "solo", "visible" };
      if (numbers.contains(it.key()))
        it.value() = value.toString().toDouble();
      else if (flags.contains(it.key()))
        it.value() = value.toString() == "true";
    }
  }
  return object;
}

QJsonObject parse(const QByteArray& data)
{
  return QJsonDocument::fromJson(data).object();
}

QJsonValue withCurrentTypes(const QJsonValue& value);

/// Returns the types of the generators whose image has a width and a height (see Generator).
/// The list is made when it is first asked for: the type of Color is a constant of another
/// file, which is not always set yet when the constants of this file are.
const QStringList& rectangularGenerators()
{
  static const QStringList types = {
    ProjectTypes::COLOR_GENERATOR, "mapmap.shaders:checker.fs", "mapmap.shaders:grid.fs"
  };
  return types;
}

/// Returns an element of a project of 1.0.0-beta.2 or earlier, and all it holds, with the type
/// that this version writes: "type" for "className", with the current id. A generator of a
/// rectangular image gives its side as its width and its height.
QJsonObject withCurrentTypes(QJsonObject object)
{
  if (object.contains(ProjectLabels::CLASS_NAME) && !object.contains(ProjectLabels::TYPE))
  {
    const QString written = object.take(ProjectLabels::CLASS_NAME).toString();
    const SourceTypeInfo* sourceType = SourceTypeRegistry::instance().find(written);
    object.insert(ProjectLabels::TYPE, sourceType ? sourceType->id : ProjectTypes::fromFormerName(written));
  }
  if (rectangularGenerators().contains(object.value(ProjectLabels::TYPE).toString())
      && object.contains("resolution") && !object.contains("width"))
  {
    const QJsonValue side = object.take("resolution");
    object.insert("width", side);
    object.insert("height", side);
  }
  for (auto it = object.begin(); it != object.end(); ++it)
    it.value() = withCurrentTypes(it.value());
  return object;
}

QJsonValue withCurrentTypes(const QJsonValue& value)
{
  if (value.isObject())
    return withCurrentTypes(value.toObject());
  if (!value.isArray())
    return value;
  QJsonArray converted;
  for (const QJsonValue& entry : value.toArray())
    converted.append(withCurrentTypes(entry));
  return converted;
}

/// Returns a project file of 1.0.0-beta.2 as this version writes it: the current types, keys
/// and format identifier, in the same order and indentation as ProjectWriter.
QByteArray inThisFormat(const QByteArray& beta2)
{
  QJsonObject project = withCurrentTypes(parse(beta2));
  project[ProjectLabels::VERSION] = QString::fromLatin1(ProjectLabels::FORMAT_VERSION);
  if (project.contains(ProjectLabels::FORMER_OUTPUT_RESOLUTION))
    project[ProjectLabels::OUTPUT_RESOLUTION] = project.take(ProjectLabels::FORMER_OUTPUT_RESOLUTION);
  return QJsonDocument(project).toJson(QJsonDocument::Indented);
}

} // namespace

void TestProjectRoundTrip::initTestCase()
{
  MetaObjectRegistry::instance().addBuiltinTypes();
  // The shipped shaders, from the sources (see MAPMAP_SHADERS_SOURCE_DIR in tests.pro).
  QVERIFY(ShaderLibrary::loadShipped() > 0);

  // Media paths in the fixtures are relative to the fixtures directory.
  _previousDir = QDir::currentPath();
  QVERIFY(QDir::setCurrent(fixturesDir()));
}

void TestProjectRoundTrip::cleanupTestCase()
{
  QDir::setCurrent(_previousDir);
}

void TestProjectRoundTrip::roundTrip_data()
{
  QTest::addColumn<QString>("path");

  QDir dir(fixturesDir());
  const QStringList files = dir.entryList(QStringList() << "*.mmp", QDir::Files, QDir::Name);
  QVERIFY2(!files.isEmpty(), qPrintable("No fixture found in " + dir.absolutePath()));
  for (const QString& file : files)
    QTest::newRow(qPrintable(file)) << dir.filePath(file);
}

void TestProjectRoundTrip::roundTrip()
{
  QFETCH(QString, path);

  const QByteArray original = readFixture(path);
  QVERIFY2(!original.isEmpty(), qPrintable("Cannot read " + path));
  const QJsonObject originalObj = parse(original);

  // First read.
  MappingManager manager;
  QString error;
  QVERIFY2(readProject(manager, original, &error), qPrintable(error));
  QCOMPARE(manager.nSources(), originalObj["sources"].toArray().size());
  QCOMPARE(manager.nLayers(),  originalObj["layers"].toArray().size());

  // First write: everything in the fixture must still be there (except the
  // version number, which becomes the current one).
  const QByteArray firstWrite = writeProject(manager);
  QJsonObject expected = parse(inThisFormat(QJsonDocument(expectedNativeSettings(originalObj)).toJson()));
  expected.remove("version");
  QStringList diffs;
  collectLostValues(expected, parse(firstWrite), QString(), diffs);
  QVERIFY2(diffs.isEmpty(), qPrintable("Lost after one save:\n  " + diffs.join("\n  ")));

  // Second read and write: the two writes must be identical.
  manager.clearAll();
  QVERIFY2(readProject(manager, firstWrite, &error), qPrintable(error));
  const QByteArray secondWrite = writeProject(manager);
  if (firstWrite != secondWrite)
  {
    diffs.clear();
    collectLostValues(parse(firstWrite), parse(secondWrite), QString(), diffs);
    collectLostValues(parse(secondWrite), parse(firstWrite), QString(), diffs);
    QFAIL(qPrintable("Second save differs from the first:\n  " + diffs.join("\n  ")));
  }
}

void TestProjectRoundTrip::writesStableBeta2Project()
{
  // A beta.1 project, a beta.2 project with the colour source of earlier versions, and the
  // beta.2 project they become.
  const QByteArray original = inThisFormat(readFixture(fixturesDir() + "/beta.2/triangle-color.mmp"));
  QVERIFY(!original.isEmpty());
  for (const QString& path : { QString("beta.1/triangle-color.mmp"),
                               QString("legacy-color/triangle-color-beta.2.mmp"),
                               QString("beta.2/triangle-color.mmp") })
  {
    MappingManager manager;
    QVERIFY(readProject(manager, readFixture(fixturesDir() + "/" + path)));
    QCOMPARE(writeProject(manager), original);
    manager.getLayer(0)->setName("Renamed");
    QByteArray expected = original;
    expected.replace("\"name\": \"Triangle\"", "\"name\": \"Renamed\"");
    QVERIFY(expected != original);
    QCOMPARE(writeProject(manager), expected);
  }
}

void TestProjectRoundTrip::convertsColorSources_data()
{
  // Each project of legacy-color/, with the colour sources and colour layers of earlier
  // versions, and the project of the same name it becomes.
  QTest::addColumn<QString>("legacyPath");
  QTest::addColumn<QString>("convertedPath");
  QDir dir(fixturesDir() + "/legacy-color");
  for (const QString& file : dir.entryList(QStringList() << "*.mmp", QDir::Files, QDir::Name))
  {
    const QString converted = file == "triangle-color-beta.2.mmp" ? "beta.2/triangle-color.mmp" : file;
    QTest::newRow(qPrintable(file)) << dir.filePath(file) << fixturesDir() + "/" + converted;
  }
}

void TestProjectRoundTrip::convertsColorSources()
{
  QFETCH(QString, legacyPath);
  QFETCH(QString, convertedPath);
  const QByteArray legacy = readFixture(legacyPath);
  const QJsonObject legacyObj = expectedNativeSettings(parse(legacy));

  MappingManager manager;
  QString error;
  QVERIFY2(readProject(manager, legacy, &error), qPrintable(error));

  // A colour source becomes a colour generator of the same id, name, colour and opacity.
  for (const QJsonValue& value : legacyObj["sources"].toArray())
  {
    const QJsonObject source = value.toObject();
    if (source["className"].toString() != "Color")
      continue;
    Source::ptr read = manager.getSourceById(source["id"].toInt());
    ColorGenerator* generator = qobject_cast<ColorGenerator*>(read.data());
    QVERIFY(generator);
    QCOMPARE(generator->getName(), source["name"].toString());
    // The colour is opaque: those sources did not use its alpha.
    QColor color(source["color"].toString());
    color.setAlpha(OPAQUE_ALPHA);
    QCOMPARE(generator->color(), color);
    QVERIFY(qFuzzyCompare(generator->getOpacity(), float(source["opacity"].toDouble(1))));
  }

  // A colour layer becomes a texture layer with the same output shape, and an input shape
  // that covers the whole image of its generator.
  for (const QJsonValue& value : legacyObj["layers"].toArray())
  {
    const QJsonObject layer = value.toObject();
    if (layer["className"].toString() != "ColorLayer")
      continue;
    Layer::ptr read = manager.getLayerById(layer["id"].toInt());
    QVERIFY(read);
    QVERIFY(qobject_cast<TextureLayer*>(read.data()));
    QCOMPARE(read->getName(), layer["name"].toString());
    QVERIFY(qFuzzyCompare(read->getOpacity(), float(layer["opacity"].toDouble(1))));
    QVector<QPointF> legacyVertices;
    for (const QJsonValue& vertex : layer["destination"].toObject()["vertices"].toArray())
      legacyVertices << QPointF(vertex.toArray()[0].toDouble(), vertex.toArray()[1].toDouble());
    // The same points; a quad, now a mesh, lists them in the order of its grid.
    QVector<QPointF> vertices = read->getShape()->getVertices().mid(0, legacyVertices.size());
    auto byPosition = [](const QPointF& a, const QPointF& b) {
      return a.x() < b.x() || (a.x() == b.x() && a.y() < b.y());
    };
    std::sort(vertices.begin(), vertices.end(), byPosition);
    std::sort(legacyVertices.begin(), legacyVertices.end(), byPosition);
    QCOMPARE(vertices, legacyVertices);
    QSharedPointer<Texture> texture = qSharedPointerCast<Texture>(read->getSource());
    QCOMPARE(QPolygonF(read->getInputShape()->getVertices()).boundingRect(), texture->getRect());
  }

  QCOMPARE(writeProject(manager), inThisFormat(readFixture(convertedPath)));
}

void TestProjectRoundTrip::rejectsLegacyXml()
{
  // Issue 604: projects from MapMap 0.6 and earlier are XML.
  MappingManager manager;
  QString error;
  QVERIFY(!readProject(manager, readFixture(fixturesDir() + "/invalid/legacy-0.6.3.xml.mmp"), &error));
  QVERIFY2(error.contains("XML"), qPrintable(error));
  QVERIFY2(error.contains("0.6.3"), qPrintable(error));
  QCOMPARE(manager.nSources(), 0);
  QCOMPARE(manager.nLayers(), 0);
}

void TestProjectRoundTrip::rejectsNonProjectJson()
{
  MappingManager manager;
  QString error;
  QVERIFY(!readProject(manager, "{\"hello\": \"world\"}", &error));
  QVERIFY(!error.isEmpty());

  QVERIFY(!readProject(manager, "{\"version\": \"0.6\", \"sources\": [], \"layers\": []}", &error));
  QVERIFY2(error.contains("0.6"), qPrintable(error));
}

void TestProjectRoundTrip::readsTheCurvesOfFreeShapes()
{
  {
    MappingManager manager;
    QVERIFY(readProject(manager, readFixture(fixturesDir() + "/path-curves-image.mmp")));
    QCOMPARE(manager.nLayers(), 1);
    const Layer::ptr layer = manager.getLayer(0);
    const Path* output = qobject_cast<const Path*>(layer->getShape().data());
    const Path* input = qobject_cast<const Path*>(layer->getInputShape().data());
    QVERIFY(output && input);
    QCOMPARE(output->handleIn(0), QPointF(64, 0));
    QCOMPARE(output->handleOut(1), QPointF(64, 64));
    QVERIFY(!output->isSmooth(2));
    // The outline in the source keeps its own handles, an image of those of the output.
    QCOMPARE(input->handleOut(0), QPointF(0, 1));
    QCOMPARE(input->handleIn(1), QPointF(-1, -1));
  }

  // Without the list, as in a project of straight free shapes, every vertex is a corner. Each
  // project is read once the other is gone: both have a source of id 1.
  MappingManager straight;
  QVERIFY(readProject(straight, readFixture(fixturesDir() + "/path-image.mmp")));
  QCOMPARE(straight.nLayers(), 1);
  QVERIFY(!qobject_cast<const Path*>(straight.getLayer(0)->getShape().data())->hasCurves());
}

void TestProjectRoundTrip::setsBulkFreeShapeVerticesWithoutMovingSourceForAWholeShapeMove()
{
  MappingManager manager;
  QVERIFY(readProject(manager, readFixture(fixturesDir() + "/path-curves-image.mmp")));
  const Layer::ptr layer = manager.getLayer(0);
  Path* output = qobject_cast<Path*>(layer->getShape().data());
  const Path* input = qobject_cast<const Path*>(layer->getInputShape().data());
  QVERIFY(output && input);
  const PathData before = input->pathData();
  QVector<QPointF> points = output->getVertices();
  const QPointF move(100, 0);
  for (QPointF& point : points)
    point += move;
  output->setVerticesOrTransform(points);
  QCOMPARE(output->getVertices(), points);
  QCOMPARE(input->getVertices(), before.vertices);
  QCOMPARE(input->handlesOut(), before.handlesOut);

  const QPointF handle = output->handleOut(0);
  const QTransform turnAndScale = QTransform().rotate(90).scale(2, 2);
  for (QPointF& point : points)
    point = turnAndScale.map(point);
  output->setVerticesOrTransform(points);
  QCOMPARE(output->getVertices(), points);
  QCOMPARE(output->handleOut(0), turnAndScale.map(handle));
  QCOMPARE(input->getVertices(), before.vertices);
  QCOMPARE(input->handlesOut(), before.handlesOut);

  points[0] += QPointF(0, 64);
  output->setVerticesOrTransform(points);
  QVERIFY(QLineF(input->getVertex(0), before.vertices.at(0) + QPointF(0.5, 0)).length() < 1e-6);
  QVERIFY(QLineF(input->getVertex(1), before.vertices.at(1)).length() < 1e-6);
}

void TestProjectRoundTrip::validatesBeforeReplacingProject()
{
  MappingManager manager;
  QVERIFY(readProject(manager, readFixture(fixturesDir() + "/triangle-color.mmp")));
  ProjectReader reader(manager);
  int replacements = 0;
  for (const QString& key : { QString("sources"), QString("layers") })
  {
    QJsonObject root { { "version", "1.0.0-beta.1" }, { "layers", QJsonArray() }, { "sources", QJsonArray() } };
    for (const QJsonValue& bad : { QJsonValue(QJsonValue::Undefined), QJsonValue(QJsonObject()) })
    {
      root.insert(key, bad);
      QBuffer buffer;
      buffer.setData(QJsonDocument(root).toJson());
      buffer.open(QIODevice::ReadOnly);
      QVERIFY(!reader.readFile(&buffer, [&]() { ++replacements; }));
      QVERIFY(reader.errorString().contains(key));
      QCOMPARE(replacements, 0);
      QCOMPARE(manager.nLayers(), 1);
    }
  }
  QBuffer buffer;
  buffer.setData(R"({"version":"1.0.0-beta.1","sources":[],"layers":[null]})");
  buffer.open(QIODevice::ReadOnly);
  QVERIFY(reader.readFile(&buffer, [&]() { ++replacements; }));
  QCOMPARE(replacements, 1);
  QCOMPARE(manager.nLayers(), 0);
  QCOMPARE(reader.skippedEntries(), QStringList { "layers[0]" });
}

void TestProjectRoundTrip::rejectsInvalidJson()
{
  MappingManager manager;
  QString error;
  QVERIFY(!readProject(manager, "{\"version\": \"1.0.0\", ", &error));
  QVERIFY(!error.isEmpty());
  QVERIFY(!error.contains("XML"));
}

void TestProjectRoundTrip::resolvesProjectMediaPaths()
{
  QTemporaryDir temporary;
  QVERIFY(temporary.isValid());
  QDir parent(temporary.path());
  QVERIFY(parent.mkpath("original/media"));
  QVERIFY(parent.mkdir("copy"));
  const QString relative = "media/tiny.png"; // Also exists in the test working directory.
  QVERIFY(QFile::copy(fixturesDir() + "/" + relative, parent.filePath("original/" + relative)));
  QVERIFY(parent.rename("original", "moved"));
  QDir moved(parent.filePath("moved"));
  QDir copy(parent.filePath("copy"));

  MappingManager manager;
  QBuffer input;
  input.setData(readFixture(fixturesDir() + "/quad-image.mmp"));
  input.open(QIODevice::ReadOnly);
  ProjectReader reader(manager, {}, moved.path());
  QVERIFY(reader.readFile(&input));
  auto image = qSharedPointerCast<Image>(manager.getSource(0));
  QCOMPARE(image->getUri(), moved.filePath(relative));
  QVERIFY(image->getWidth() > 0);
  ProjectWriter writer(manager);
  for (const QDir& destination : { moved, copy })
  {
    QBuffer output;
    output.open(QIODevice::WriteOnly);
    QVERIFY(writer.writeFile(&output, destination.path()));
    const QString stored = parse(output.data())["sources"].toArray().first().toObject()["uri"].toString();
    QCOMPARE(stored, destination.relativeFilePath(moved.filePath(relative)));
  }
}

void TestProjectRoundTrip::keepsMediaUriWhenLocateIsCancelled()
{
  // When a media file is missing, MapMap asks the user to locate it. If the
  // user cancels, the original path must be kept so that saving the project
  // does not lose it.
  const QStringList fixtures = QStringList() << "quad-missing-video.mmp" << "quad-image.mmp";
  for (const QString& fixture : fixtures)
  {
    const QByteArray original = readFixture(fixturesDir() + "/" + fixture);
    const QString uri = parse(original)["sources"].toArray()[0].toObject()["uri"].toString();

    QBuffer buffer;
    buffer.setData(original);
    buffer.open(QIODevice::ReadOnly);
    MappingManager manager;
    int nCalls = 0;
    ProjectReader reader(manager, [&nCalls](const QString&, bool) {
      nCalls++;
      return QString(); // Cancelled.
    });
    QVERIFY2(reader.readFile(&buffer), qPrintable(reader.errorString()));
    QCOMPARE(nCalls, 1);

    const QJsonObject written = parse(writeProject(manager));
    QCOMPARE(written["sources"].toArray()[0].toObject()["uri"].toString(), uri);
  }
}

void TestProjectRoundTrip::skipsLayerWithoutSource()
{
  // A layer whose source is not in the project is dropped; the rest of the project
  // still loads.
  const QByteArray project = R"({
    "version": "1.0.0-alpha.1",
    "sources": [
      { "className": "Color", "id": 1, "name": "red", "color": "#ff0000" },
      { "className": "Color", "id": 2, "name": "green", "color": "#00ff00" }
    ],
    "layers": [
      { "className": "ColorLayer", "id": 1, "name": "kept", "source_id": 1,
        "destination": { "className": "Quad", "vertices": [[0,0],[1,0],[1,1],[0,1]] } },
      { "className": "ColorLayer", "id": 2, "name": "dropped", "source_id": 3,
        "destination": { "className": "Quad", "vertices": [[0,0],[1,0],[1,1],[0,1]] } }
    ]
  })";

  MappingManager manager;
  QString error;
  QVERIFY2(readProject(manager, project, &error), qPrintable(error));
  QCOMPARE(manager.nSources(), 2);
  QCOMPARE(manager.nLayers(), 1);
  QCOMPARE(manager.getLayer(0)->getName(), QString("kept"));
}

void TestProjectRoundTrip::opensBeta2GeneratorsAsShaders()
{
  // The generators of a beta.2 project, named by their classes, open as the shader files
  // that replaced them, with their settings, and are saved under the shaders' identifiers.
  const QByteArray original = readFixture(fixturesDir() + "/beta.2/generators.mmp");
  QVERIFY(!original.isEmpty());
  MappingManager manager;
  QString error;
  QVERIFY2(readProject(manager, original, &error), qPrintable(error));
  QCOMPARE(manager.nSources(), 4);
  QCOMPARE(manager.nLayers(), 4);

  const QJsonArray originalSources = parse(original).value("sources").toArray();
  const QJsonArray writtenSources = parse(writeProject(manager)).value("sources").toArray();
  const QStringList expectedTypes = { "mapmap.shaders:checker.fs", "mapmap.shaders:grid.fs",
                                      "mapmap.shaders:color-wheel.fs" };
  for (int i = 0; i < expectedTypes.size(); i++)
  {
    QCOMPARE(manager.getSource(i)->typeName(), expectedTypes.at(i));
    QVERIFY(qobject_cast<IsfGenerator*>(manager.getSource(i).data()));

    // Every setting read is written back, under the new type, with the hash of the file.
    QJsonObject expected = originalSources.at(i).toObject();
    QJsonObject written = writtenSources.at(i).toObject();
    QCOMPARE(written.value(ProjectLabels::TYPE).toString(), expectedTypes.at(i));
    QVERIFY(!written.contains(ProjectLabels::CLASS_NAME));
    QVERIFY(!written.value("shader_hash").toString().isEmpty());
    expected.remove(ProjectLabels::CLASS_NAME);
    written.remove(ProjectLabels::TYPE);
    written.remove("shader_hash");

    // Checker and Grid have a width and a height, which the side of beta.2 gives.
    if (expected.contains("resolution") && written.contains("width"))
    {
      const QJsonValue side = expected.take("resolution");
      expected.insert("width", side);
      expected.insert("height", side);
    }

    // The geometry of the colour wheel, bands wound by the radial divisions, is a twist.
    if (expected.contains("angular_divisions"))
    {
      const double radial = expected.take("radial_divisions").toDouble();
      expected.insert("segments", expected.take("angular_divisions"));
      expected.insert("rings", 0.0);
      expected.insert("twist", radial / expected.value("segments").toInt());
      expected.remove("grid_blend");
    }

    // The settings added since beta.2 are written with their default values.
    const QJsonObject addedSinceBeta2 { { "flow", 5.0 }, { "flow_inward", false } };
    for (auto it = addedSinceBeta2.constBegin(); it != addedSinceBeta2.constEnd(); ++it)
      if (!expected.contains(it.key()) && written.contains(it.key()))
        QCOMPARE(written.take(it.key()), it.value());
    QCOMPARE(written, expected);
  }
}

void TestProjectRoundTrip::keepsTheSettingsOfThePatterns()
{
  // Two gradients and a noise, each with settings other than their defaults, centres and
  // palettes included: saved, they are written back as they were read.
  const QByteArray original = readFixture(fixturesDir() + "/patterns.mmp");
  QVERIFY(!original.isEmpty());
  MappingManager manager;
  QString error;
  QVERIFY2(readProject(manager, original, &error), qPrintable(error));
  QCOMPARE(manager.nSources(), 3);
  QCOMPARE(manager.nLayers(), 3);

  const QJsonArray originalSources = parse(original).value("sources").toArray();
  const QJsonArray writtenSources = parse(writeProject(manager)).value("sources").toArray();
  QCOMPARE(writtenSources.size(), originalSources.size());
  for (int i = 0; i < originalSources.size(); i++)
  {
    QVERIFY(qobject_cast<IsfGenerator*>(manager.getSource(i).data()));
    QJsonObject written = writtenSources.at(i).toObject();
    QVERIFY(!written.take("shader_hash").toString().isEmpty());
    QCOMPARE(written, originalSources.at(i).toObject());
  }
}

void TestProjectRoundTrip::opensPatternsBeforeThePalette()
{
  // Gradient with Hardness and Three Colors, Stripes and Waves, as development versions saved
  // them, open as the Gradient of now, as close as it can draw them.
  const QByteArray original = readFixture(fixturesDir() + "/legacy-patterns/before-palette.mmp");
  QVERIFY(!original.isEmpty());
  MappingManager manager;
  QString error;
  QVERIFY2(readProject(manager, original, &error), qPrintable(error));
  QCOMPARE(manager.nSources(), 4);
  QCOMPARE(manager.nLayers(), 4);
  const QJsonArray written = parse(writeProject(manager)).value("sources").toArray();
  for (int i = 0; i < 3; i++)
  {
    QCOMPARE(manager.getSource(i)->typeName(), QString("mapmap.shaders:gradient.fs"));
    const QJsonObject source = written.at(i).toObject();
    for (const char* gone : { "hardness", "three_colors", "swap_colors", "blend", "count", "stripe_width", "sharpness" })
      QVERIFY2(!source.contains(gone), gone);
  }
  const double tolerance = 1e-6;

  // The gradient: its centre counted from the middle, its hardness turned into a softness.
  const QJsonObject gradient = written.at(0).toObject();
  QCOMPARE(gradient.value("shape").toString(), QString("conic"));
  QCOMPARE(gradient.value("center").toArray(), QJsonArray({ -0.5, 0.5 }));
  QCOMPARE(gradient.value("softness").toDouble(), 0.5);
  QCOMPARE(gradient.value("palette").toString(), QString("three_colors"));
  QCOMPARE(gradient.value("reverse_colors").toBool(), true);
  QCOMPARE(gradient.value("transition").toString(), QString("hue"));
  QCOMPARE(gradient.value("color_c").toString(), QString("#771155"));
  QCOMPARE(gradient.value("speed").toDouble(), 12.5);

  // The stripes: a linear gradient that does not come back, its pairs repeats, the width of
  // Color A its balance, the softness from pixels to a share of a stripe.
  const QJsonObject stripes = written.at(1).toObject();
  QCOMPARE(stripes.value("shape").toString(), QString("linear"));
  QCOMPARE(stripes.value("mirror").toBool(), false);
  QCOMPARE(stripes.value("repeats").toDouble(), 9.0);
  QCOMPARE(stripes.value("angle").toDouble(), -45.0);
  QCOMPARE(stripes.value("balance").toDouble(), 0.3);
  const double stripeWidth = 1024.0 / (9.0 * 2.0);
  QVERIFY(qAbs(stripes.value("softness").toDouble() - 3.5 / stripeWidth) < tolerance);
  QCOMPARE(stripes.value("palette").toString(), QString("two_colors"));
  QCOMPARE(stripes.value("transition").toString(), QString("hue"));
  QCOMPARE(stripes.value("opacity").toDouble(), 0.75);

  // The waves: rings, mirrored, half a repeat later to start on a crest of Color B.
  const QJsonObject waves = written.at(2).toObject();
  QCOMPARE(waves.value("shape").toString(), QString("radial"));
  QCOMPARE(waves.value("mirror").toBool(), true);
  QCOMPARE(waves.value("offset").toDouble(), 0.5);
  QCOMPARE(waves.value("repeats").toDouble(), 7.5);
  const QJsonArray center = waves.value("center").toArray();
  QVERIFY(qAbs(center.at(0).toDouble() - 0.2) < tolerance && qAbs(center.at(1).toDouble() + 0.2) < tolerance);
  QVERIFY(qAbs(waves.value("softness").toDouble() - 0.2) < tolerance);
  QCOMPARE(waves.value("speed").toDouble(), 30.0);

  // Noise has not changed.
  QCOMPARE(manager.getSource(3)->typeName(), QString("mapmap.shaders:noise.fs"));
}

void TestProjectRoundTrip::keepsSourcesOfUnknownTypes()
{
  // A Syphon source opened where there is no Syphon: kept with its layer, which is not
  // counted as damaged, and written back as it was read.
  const QByteArray original = readFixture(fixturesDir() + "/unknown-source.mmp");
  QVERIFY(!original.isEmpty());

  MappingManager manager;
  QBuffer buffer;
  buffer.setData(original);
  buffer.open(QIODevice::ReadOnly);
  ProjectReader reader(manager);
  QVERIFY2(reader.readFile(&buffer), qPrintable(reader.errorString()));
  QVERIFY(reader.skippedEntries().isEmpty());
  QCOMPARE(reader.pendingTypes(), QStringList({ ProjectTypes::SYPHON }));
  QCOMPARE(manager.nSources(), 1);
  QCOMPARE(manager.nLayers(), 1);

  // The source shows the "missing" image, of the default size.
  QSharedPointer<PendingSource> pending = qSharedPointerDynamicCast<PendingSource>(manager.getSource(0));
  QVERIFY(pending);
  QCOMPARE(pending->getName(), QString("Resolume"));
  QCOMPARE(pending->getWidth(), int(PendingSource::DEFAULT_WIDTH));
  QVERIFY(pending->bitsHaveChanged());
  QVERIFY(pending->getBits() != nullptr);

  // Written back identical but for its type, now with its provider, a later key included.
  const QJsonObject originalSource = withCurrentTypes(parse(original).value("sources").toArray().at(0).toObject());
  const QJsonObject written = parse(writeProject(manager));
  QCOMPARE(written.value("sources").toArray().at(0).toObject(), originalSource);
  QCOMPARE(written.value("layers").toArray().at(0).toObject(),
           withCurrentTypes(parse(original).value("layers").toArray().at(0).toObject()));

  // The settings of every source can still be changed, and are written.
  QVERIFY(pending->settings()->find("name")->setValue("Arena"));
  QJsonObject renamed = originalSource;
  renamed.insert("name", "Arena");
  QCOMPARE(parse(writeProject(manager)).value("sources").toArray().at(0).toObject(), renamed);
}

void TestProjectRoundTrip::formatVersionsCompareInOrder()
{
  const QStringList inOrder { "0.6.2", "1.0.0-beta.1", "1.0.0-beta.2", "1.0.0-beta.2.1",
                              "1.0.0-beta.3", "1.0.0-beta.10", "1.0.0-rc.1", "1.0.0", "1.0.1", "1.10.0" };
  for (int i = 0; i < inOrder.size(); i++)
  {
    QCOMPARE(ProjectLabels::compareFormatVersions(inOrder.at(i), inOrder.at(i)), 0);
    for (int j = i + 1; j < inOrder.size(); j++)
    {
      QVERIFY2(ProjectLabels::compareFormatVersions(inOrder.at(i), inOrder.at(j)) < 0,
               qPrintable(inOrder.at(i) + " < " + inOrder.at(j)));
      QVERIFY2(ProjectLabels::compareFormatVersions(inOrder.at(j), inOrder.at(i)) > 0,
               qPrintable(inOrder.at(j) + " > " + inOrder.at(i)));
    }
  }
}

void TestProjectRoundTrip::tellsProjectsOfNewerFormats()
{
  // A project of a later format opens, and the reader says which format it was, so that
  // MapMap can warn before saving over it.
  const QStringList versions { "0.6.2", "1.0.0-beta.1", ProjectLabels::FORMAT_VERSION, "1.0.0-beta.3", "2.0.0" };
  const QStringList newer { "", "", "", "1.0.0-beta.3", "2.0.0" };
  for (int i = 0; i < versions.size(); i++)
  {
    MappingManager manager;
    QBuffer buffer;
    buffer.setData(QString(R"({ "version": "%1", "sources": [], "layers": [] })").arg(versions.at(i)).toUtf8());
    buffer.open(QIODevice::ReadOnly);
    ProjectReader reader(manager);
    QVERIFY2(reader.readFile(&buffer), qPrintable(reader.errorString()));
    QCOMPARE(reader.newerFormat(), newer.at(i));
  }
}

void TestProjectRoundTrip::readsFormerKeys()
{
  // A project of MapMap 1.0.0-beta.1: "sourceId", "nColumns" and "nRows" became
  // "source_id", "n_columns" and "n_rows".
  const QByteArray project = R"({
    "version": "1.0.0-beta.1",
    "sources": [
      { "className": "Color", "id": 1, "name": "red", "color": "#ff0000" }
    ],
    "layers": [
      { "className": "ColorLayer", "id": 1, "name": "mesh", "sourceId": 1,
        "destination": { "className": "Mesh", "nColumns": "3", "nRows": "2",
                         "vertices": [[0,0],[1,0],[2,0],[0,1],[1,1],[2,1]] } }
    ]
  })";

  MappingManager manager;
  QString error;
  QVERIFY2(readProject(manager, project, &error), qPrintable(error));
  QCOMPARE(manager.nLayers(), 1);
  Layer::ptr layer = manager.getLayer(0);
  QCOMPARE(int(layer->getSourceId()), 1);
  const QSharedPointer<Mesh> mesh = qSharedPointerCast<Mesh>(layer->getShape());
  QCOMPARE(mesh->nColumns(), 3);
  QCOMPARE(mesh->nRows(), 2);
  QCOMPARE(mesh->getVertex2d(2, 1), QPointF(2, 1));

  // The project is written with the new keys only.
  const QJsonObject written = QJsonDocument::fromJson(writeProject(manager)).object();
  const QJsonObject writtenLayer = written.value("layers").toArray().first().toObject();
  QCOMPARE(writtenLayer.value("source_id").toInt(), 1);
  QVERIFY(!writtenLayer.contains("sourceId"));
  const QJsonObject writtenMesh = writtenLayer.value("destination").toObject();
  QCOMPARE(writtenMesh.value("n_columns"), QJsonValue(3));
  QCOMPARE(writtenMesh.value("n_rows"), QJsonValue(2));
  QVERIFY(!writtenMesh.contains("nColumns"));
  QVERIFY(!writtenMesh.contains("nRows"));
}

void TestProjectRoundTrip::prefersNewKeysOverFormerKeys()
{
  // A project that gives a setting under both names: the new one is the one read.
  const QByteArray project = R"({
    "version": "1.0.0-beta.1",
    "sources": [
      { "className": "Color", "id": 1, "name": "red", "color": "#ff0000" },
      { "className": "Color", "id": 2, "name": "blue", "color": "#0000ff" }
    ],
    "layers": [
      { "className": "ColorLayer", "id": 1, "name": "mesh", "sourceId": 1, "source_id": 2,
        "destination": { "className": "Mesh", "nColumns": "2", "nRows": "3",
                         "n_columns": "3", "n_rows": "2",
                         "vertices": [[0,0],[1,0],[2,0],[0,1],[1,1],[2,1]] } }
    ]
  })";

  MappingManager manager;
  QString error;
  QVERIFY2(readProject(manager, project, &error), qPrintable(error));
  QCOMPARE(manager.nLayers(), 1);
  Layer::ptr layer = manager.getLayer(0);
  QCOMPARE(int(layer->getSourceId()), 2);
  const QSharedPointer<Mesh> mesh = qSharedPointerCast<Mesh>(layer->getShape());
  QCOMPARE(mesh->nColumns(), 3);
  QCOMPARE(mesh->nRows(), 2);
  QCOMPARE(mesh->getVertex2d(2, 1), QPointF(2, 1));

  // The former keys are not written back.
  const QJsonObject written = QJsonDocument::fromJson(writeProject(manager)).object();
  const QJsonObject writtenLayer = written.value("layers").toArray().first().toObject();
  QCOMPARE(writtenLayer.value("source_id").toInt(), 2);
  QVERIFY(!writtenLayer.contains("sourceId"));
  const QJsonObject writtenMesh = writtenLayer.value("destination").toObject();
  QCOMPARE(writtenMesh.value("n_columns"), QJsonValue(3));
  QCOMPARE(writtenMesh.value("n_rows"), QJsonValue(2));
  QVERIFY(!writtenMesh.contains("nColumns"));
  QVERIFY(!writtenMesh.contains("nRows"));
}

void TestProjectRoundTrip::skipsUnusableLayers()
{
  // Layers MapMap cannot show are dropped instead of crashing the interface:
  // a texture layer drawn with a plain Quad (MapMap writes Mesh), a shape
  // field naming a class that is not a shape, and mismatched source and
  // destination shapes. A colour layer of an earlier version drawn with a Quad becomes a mesh.
  const QByteArray project = R"({
    "version": "1.0.0-alpha.1",
    "sources": [
      { "className": "Color", "id": 1, "name": "red", "color": "#ff0000" },
      { "className": "Image", "id": 2, "name": "picture", "uri": "/nonexistent.png" }
    ],
    "layers": [
      { "className": "ColorLayer", "id": 1, "name": "color-quad", "source_id": 1,
        "destination": { "className": "Quad", "vertices": [[0,0],[1,0],[1,1],[0,1]] } },
      { "className": "TextureLayer", "id": 2, "name": "texture-quad", "source_id": 2,
        "destination": { "className": "Quad", "vertices": [[0,0],[1,0],[1,1],[0,1]] },
        "source":      { "className": "Quad", "vertices": [[0,0],[1,0],[1,1],[0,1]] } },
      { "className": "TextureLayer", "id": 3, "name": "not-a-shape", "source_id": 2,
        "destination": { "className": "Image", "vertices": [[0,0]] },
        "source":      { "className": "Triangle", "vertices": [[0,0],[1,0],[0,1]] } },
      { "className": "TextureLayer", "id": 4, "name": "mismatched", "source_id": 2,
        "destination": { "className": "Triangle", "vertices": [[0,0],[1,0],[0,1]] },
        "source":      { "className": "Mesh", "n_columns": 2, "n_rows": 2,
                         "vertices": [[0,0],[1,0],[0,1],[1,1]] } },
      { "className": "TextureLayer", "id": 5, "name": "texture-triangle", "source_id": 2,
        "destination": { "className": "Triangle", "vertices": [[0,0],[1,0],[0,1]] },
        "source":      { "className": "Triangle", "vertices": [[0,0],[1,0],[0,1]] } }
    ]
  })";

  MappingManager manager;
  QString error;
  QVERIFY2(readProject(manager, project, &error), qPrintable(error));
  QCOMPARE(manager.nLayers(), 2);
  QStringList names;
  for (int i = 0; i < manager.nLayers(); i++)
    names << manager.getLayer(i)->getName();
  names.sort();
  QCOMPARE(names, QStringList() << "color-quad" << "texture-triangle");
}

void TestProjectRoundTrip::readsFreeShapes()
{
  // A free shape whose two outlines have as many vertices is read as it is; one whose
  // outlines differ gets its input outline drawn again from the output one, in the image;
  // one of two vertices is skipped. A colour layer of an earlier version cannot have one.
  const QByteArray project = R"({
    "version": "1.0.0-beta.2",
    "sources": [
      { "type": "mapmap:color-generator", "id": 1, "name": "red", "color": "#ff0000", "resolution": 256 }
    ],
    "layers": [
      { "type": "mapmap:texture-layer", "id": 1, "name": "matching", "source_id": 1,
        "destination": { "type": "mapmap:path", "vertices": [[0,0],[40,0],[40,40],[0,40],[20,20]] },
        "source":      { "type": "mapmap:path", "vertices": [[0,0],[4,0],[4,4],[0,4],[2,2]] } },
      { "type": "mapmap:texture-layer", "id": 2, "name": "mismatched", "source_id": 1,
        "destination": { "type": "mapmap:path", "vertices": [[0,0],[200,0],[200,100],[0,100]] },
        "source":      { "type": "mapmap:path", "vertices": [[0,0],[4,0],[4,4]] } },
      { "type": "mapmap:texture-layer", "id": 3, "name": "too-few", "source_id": 1,
        "destination": { "type": "mapmap:path", "vertices": [[0,0],[40,0]] },
        "source":      { "type": "mapmap:path", "vertices": [[0,0],[4,0]] } }
    ]
  })";

  MappingManager manager;
  QString error;
  QVERIFY2(readProject(manager, project, &error), qPrintable(error));
  QCOMPARE(manager.nLayers(), 2);

  Layer::ptr matching = manager.getLayerById(1);
  QVERIFY(matching);
  QCOMPARE(matching->getType(), MShape::Path);
  QCOMPARE(matching->getInputShape()->getVertex(4), QPointF(2, 2));

  // The output outline is twice as wide as high: in the image of 256 × 256 pixels, its
  // input outline is 256 wide and 128 high, in the middle.
  Layer::ptr mismatched = manager.getLayerById(2);
  QVERIFY(mismatched);
  QCOMPARE(mismatched->getInputShape()->nVertices(), 4);
  QCOMPARE(mismatched->getInputShape()->getVertex(0), QPointF(0, 64));
  QCOMPARE(mismatched->getInputShape()->getVertex(2), QPointF(256, 192));

  QVERIFY(manager.getLayerById(3).isNull());
}

void TestProjectRoundTrip::derivesEllipseCenter()
{
  // The center control point of an ellipse is derived from its four other
  // vertices: a project may leave it out (as MapMap does now) or give one (as
  // MapMap did for texture layers), even a wrong one. It is not saved.
  const QByteArray project = R"({
    "version": "1.0.0-beta.1",
    "sources": [
      { "className": "Image", "id": 2, "name": "picture", "uri": "/nonexistent.png" }
    ],
    "layers": [
      { "className": "TextureLayer", "id": 1, "name": "without-center", "source_id": 2,
        "destination": { "className": "Ellipse", "vertices": [[6,20],[10,18],[14,20],[10,22]] },
        "source":      { "className": "Ellipse", "vertices": [[6,20],[10,18],[14,20],[10,22]] } },
      { "className": "TextureLayer", "id": 2, "name": "with-wrong-center", "source_id": 2,
        "destination": { "className": "Ellipse", "vertices": [[6,20],[10,18],[14,20],[10,22],[50,50]] },
        "source":      { "className": "Ellipse", "vertices": [[6,20],[10,18],[14,20],[10,22],[10,20]] } }
    ]
  })";
  const QPointF expectedCenter(10, 20);

  MappingManager manager;
  QString error;
  QVERIFY2(readProject(manager, project, &error), qPrintable(error));
  QCOMPARE(manager.nLayers(), 2);

  for (int i = 0; i < manager.nLayers(); i++)
  {
    const Layer::ptr layer = manager.getLayer(i);
    QList<MShape::ptr> shapes;
    shapes << layer->getShape();
    if (layer->hasInputShape())
      shapes << layer->getInputShape();
    for (const MShape::ptr& shape : shapes)
    {
      QCOMPARE(shape->nVertices(), Ellipse::N_DEFINING_VERTICES + 1);
      QCOMPARE(shape->getVertex(Ellipse::CENTER_VERTEX), expectedCenter);
    }
  }

  const QJsonArray layers = parse(writeProject(manager))["layers"].toArray();
  QCOMPARE(layers.size(), 2);
  for (const QJsonValue& value : layers)
  {
    const QJsonObject layer = value.toObject();
    for (const QString& key : { QStringLiteral("destination"), QStringLiteral("source") })
    {
      if (layer.contains(key))
        QCOMPARE(layer[key].toObject()["vertices"].toArray().size(), int(Ellipse::N_DEFINING_VERTICES));
    }
  }
}

void TestProjectRoundTrip::keepsOutputResolution()
{
  const QByteArray project = R"({
    "version": "1.0.0-alpha.1",
    "outputResolution": { "width": 1280, "height": 800 },
    "sources": [],
    "layers": []
  })";

  MappingManager manager;
  QString error;
  QVERIFY2(readProject(manager, project, &error), qPrintable(error));
  QCOMPARE(manager.getOutputResolution(), QSize(1280, 800));

  // Written under its key in snake_case, as every other key.
  const QJsonObject written = parse(writeProject(manager));
  QCOMPARE(written["output_resolution"].toObject()["width"].toInt(), 1280);
  QCOMPARE(written["output_resolution"].toObject()["height"].toInt(), 800);
  QVERIFY(!written.contains("outputResolution"));

  // Read under that key; with both keys, the new one wins.
  QVERIFY2(readProject(manager, R"({"version": "1.0.0-beta.2", "sources": [], "layers": [],
                                    "output_resolution": { "width": 1024, "height": 768 },
                                    "outputResolution": { "width": 640, "height": 480 }})", &error),
           qPrintable(error));
  QCOMPARE(manager.getOutputResolution(), QSize(1024, 768));
  QVERIFY(!parse(writeProject(manager)).contains("outputResolution"));

  // Reading another project forgets the resolution of the previous one.
  QVERIFY2(readProject(manager, R"({"version": "1.0.0-alpha.1", "sources": [], "layers": []})", &error),
           qPrintable(error));
  QVERIFY(!manager.hasOutputResolution());
}

void TestProjectRoundTrip::skipsInvalidOutputResolution()
{
  // A missing, damaged or absurd resolution is ignored: the project still
  // opens, and MapMap picks a resolution itself.
  const QList<QByteArray> values = QList<QByteArray>()
      << "\"1920x1080\"" << "{ \"width\": 0, \"height\": 1080 }"
      << "{ \"width\": 1920 }" << "{ \"width\": -5, \"height\": -5 }"
      << "{ \"width\": 100000, \"height\": 1080 }" << "[1920, 1080]";
  for (const QByteArray& value : values)
  {
    const QByteArray project = "{ \"version\": \"1.0.0-alpha.1\", \"outputResolution\": " + value
        + ", \"sources\": [], \"layers\": [] }";
    MappingManager manager;
    QString error;
    QVERIFY2(readProject(manager, project, &error), qPrintable(value + ": " + error));
    QVERIFY2(!manager.hasOutputResolution(), value.constData());
    QVERIFY2(!parse(writeProject(manager)).contains("output_resolution"), value.constData());
  }
}

void TestProjectRoundTrip::keepsLinks()
{
  const QByteArray original = readFixture(fixturesDir() + "/links-color.mmp");
  QVERIFY(!original.isEmpty());
  MappingManager manager;
  QVERIFY(readProject(manager, original));
  QCOMPARE(manager.links().count(), 2);
  const Link eye = manager.links().links().at(0);
  QCOMPARE(eye.trigger, LinkTrigger::forKey("M"));
  QCOMPARE(eye.target, LinkTarget::of(LinkTarget::LayerElement, 7, "visible"));
  QVERIFY(eye.action == LinkAction::Toggle);
  QVERIFY(manager.links().links().at(1).action == LinkAction::SwitchOff);
  QCOMPARE(writeProject(manager), inThisFormat(original));
}

void TestProjectRoundTrip::keepsLinksItCannotUse()
{
  // Links this version cannot use: a missing layer, a setting that cannot be linked, a missing
  // setting, a MIDI message, an action and a target of a later version, an action its trigger
  // cannot have, and something that is not a link at all. They do nothing, are not reported
  // as skipped entries, and are written back.
  const QByteArray project = R"({
    "version": "1.0.0-beta.2",
    "sources": [ { "className": "Color", "id": 1, "name": "red", "color": "#ff0000" } ],
    "layers": [
      { "className": "ColorLayer", "id": 1, "name": "wall", "source_id": 1,
        "destination": { "className": "Quad", "vertices": [[0,0],[1,0],[1,1],[0,1]] } }
    ],
    "links": [
      { "trigger": { "kind": "key", "key": "M" }, "target": { "element": "layer", "id": 1, "setting": "visible" } },
      { "trigger": { "kind": "key", "key": "N" }, "target": { "element": "layer", "id": 9, "setting": "visible" } },
      { "trigger": { "kind": "key", "key": "O" }, "target": { "element": "layer", "id": 1, "setting": "name" } },
      { "trigger": { "kind": "key", "key": "P" }, "target": { "element": "layer", "id": 1, "setting": "nothing" } },
      { "trigger": { "kind": "midi", "message": "control_change", "channel": 1, "number": 21 },
        "target": { "element": "layer", "id": 1, "setting": "opacity" }, "action": "position" },
      { "trigger": { "kind": "key", "key": "Q" }, "target": { "element": "layer", "id": 1, "setting": "solo" }, "action": "flash" },
      { "trigger": { "kind": "key", "key": "Space" }, "target": { "element": "command", "path": "/mapmap/play" } },
      { "trigger": { "kind": "key", "key": "R" }, "target": { "element": "layer", "id": 1, "setting": "opacity" }, "action": "follow" },
      "not a link"
    ]
  })";
  const QJsonArray readLinks = parse(project)["links"].toArray();

  MappingManager manager;
  QBuffer buffer;
  buffer.setData(project);
  buffer.open(QIODevice::ReadOnly);
  ProjectReader reader(manager);
  QVERIFY2(reader.readFile(&buffer), qPrintable(reader.errorString()));
  QCOMPARE(manager.links().count(), 1);
  QCOMPARE(manager.links().links().first().trigger.key, QString("M"));
  QCOMPARE(manager.unusableLinks().size(), 8);
  QVERIFY2(reader.skippedEntries().isEmpty(), qPrintable(reader.skippedEntries().join(", ")));

  // Every link is written back: the one in use in its full form, with its action, and each
  // of the others as it was read.
  const QByteArray firstWrite = writeProject(manager);
  const QJsonArray written = parse(firstWrite)["links"].toArray();
  QCOMPARE(written.size(), readLinks.size());
  QCOMPARE(written.first().toObject()["trigger"].toObject()["key"].toString(), QString("M"));
  QCOMPARE(written.first().toObject()["action"].toString(), QString("toggle"));
  for (qsizetype i = 1; i < readLinks.size(); ++i)
    QVERIFY2(written.contains(readLinks.at(i)), qPrintable(jsonText(readLinks.at(i))));

  // And again after a second reading.
  manager.clearAll();
  QVERIFY(manager.unusableLinks().isEmpty());
  QVERIFY(readProject(manager, firstWrite));
  QCOMPARE(writeProject(manager), firstWrite);
}

void TestProjectRoundTrip::keepsMidiLinks()
{
  // A knob that follows, a pad that hides and a key, on the same layer.
  const QByteArray project = R"({
    "version": "1.0.0-beta.2",
    "sources": [ { "className": "Color", "id": 1, "name": "red", "color": "#ff0000" } ],
    "layers": [
      { "className": "ColorLayer", "id": 1, "name": "wall", "source_id": 1,
        "destination": { "className": "Quad", "vertices": [[0,0],[1,0],[1,1],[0,1]] } }
    ],
    "links": [
      { "trigger": { "kind": "midi", "message": "control", "channel": 1, "number": 21 },
        "target": { "element": "layer", "id": 1, "setting": "opacity" }, "action": "follow" },
      { "trigger": { "kind": "midi", "message": "note", "channel": 10, "number": 36 },
        "target": { "element": "layer", "id": 1, "setting": "visible" }, "action": "off" },
      { "trigger": { "kind": "key", "key": "M" }, "target": { "element": "layer", "id": 1, "setting": "visible" } },
      { "trigger": { "kind": "key", "key": "L" }, "action": "increase",
        "target": { "element": "layer", "id": 1, "setting": "output/vertices/2", "component": "x" } },
      { "trigger": { "kind": "midi", "message": "control", "channel": 1, "number": 22 }, "action": "relative",
        "target": { "element": "layer", "id": 1, "setting": "output/vertices/2", "component": "y" } },
      { "trigger": { "kind": "key", "key": "K" }, "action": "toggle",
        "target": { "element": "layer", "id": 1, "setting": "output/vertices/2", "component": "x" } }
    ]
  })";
  MappingManager manager;
  QVERIFY(readProject(manager, project));
  // A coordinate only moves by steps: the last link is kept, unused.
  QCOMPARE(manager.links().count(), 5);
  QCOMPARE(manager.unusableLinks().size(), 1);
  QCOMPARE(manager.links().links().at(3).target.component, LinkTarget::XCoordinate);
  QVERIFY(manager.links().links().at(3).action == LinkAction::StepUp);
  QVERIFY(manager.links().links().at(4).action == LinkAction::Relative);
  manager.setUnusableLinks(QJsonArray());
  QVERIFY(manager.unusableLinks().isEmpty());
  const Link knob = manager.links().links().at(0);
  QCOMPARE(knob.trigger, LinkTrigger::forMidi(MidiMessage::ControlChange, 1, 21));
  QVERIFY(knob.action == LinkAction::Follow);
  const Link pad = manager.links().links().at(1);
  QCOMPARE(pad.trigger, LinkTrigger::forMidi(MidiMessage::Note, 10, 36));
  QVERIFY(pad.action == LinkAction::SwitchOff);
  QCOMPARE(manager.links().links().at(2).trigger, LinkTrigger::forKey("M"));

  // Written with every field, then read and written again the same.
  const QByteArray firstWrite = writeProject(manager);
  const QJsonArray written = parse(firstWrite)["links"].toArray();
  QCOMPARE(written.size(), 5);
  QCOMPARE(written.at(3).toObject()["target"].toObject()["component"].toString(), QString("x"));
  QCOMPARE(written.at(4).toObject()["action"].toString(), QString("relative"));
  const QJsonObject trigger = written.at(0).toObject()["trigger"].toObject();
  QCOMPARE(trigger["kind"].toString(), QString("midi"));
  QCOMPARE(trigger["message"].toString(), QString("control"));
  QCOMPARE(trigger["channel"].toInt(), 1);
  QCOMPARE(trigger["number"].toInt(), 21);
  QCOMPARE(written.at(0).toObject()["action"].toString(), QString("follow"));
  manager.clearAll();
  QVERIFY(readProject(manager, firstWrite));
  QCOMPARE(writeProject(manager), firstWrite);
}

void TestProjectRoundTrip::leavesOutLinksOfDeletedLayers()
{
  MappingManager manager;
  QVERIFY(readProject(manager, readFixture(fixturesDir() + "/links-color.mmp")));
  manager.removeLayer(7);
  // The link stays in the table, in case the deletion is undone, but is not written.
  QCOMPARE(manager.links().count(), 2);
  const QJsonArray links = parse(writeProject(manager))["links"].toArray();
  QCOMPARE(links.size(), 1);
  QCOMPARE(links.first().toObject()["target"].toObject()["element"].toString(), QString("source"));

  // Without any link left, the project has no "links" key.
  manager.links().clear();
  QVERIFY(!parse(writeProject(manager)).contains("links"));
}

void TestProjectRoundTrip::keepsUnknownTopKeys()
{
  // A project saved by a later version, with keys this version does not know at the top.
  QJsonObject project = parse(readFixture(fixturesDir() + "/beta.2/triangle-color.mmp"));
  project["scenes"] = QJsonArray{ QJsonObject{ { "name", "Intro" } } };
  project["future"] = QJsonObject{ { "enabled", true } };
  const QByteArray original = QJsonDocument(project).toJson(QJsonDocument::Indented);

  MappingManager manager;
  QVERIFY(readProject(manager, original));
  QCOMPARE(writeProject(manager), inThisFormat(original));

  // A new project, or another one read after it, does not inherit them.
  manager.clearAll();
  QVERIFY(manager.unknownProjectKeys().isEmpty());
  QVERIFY(readProject(manager, readFixture(fixturesDir() + "/beta.2/triangle-color.mmp")));
  QVERIFY(!parse(writeProject(manager)).contains("scenes"));
}

void TestProjectRoundTrip::keepsVideoMuteOnly()
{
  // The sound of a video is kept muted; its position, duration and pause are not written.
  const QByteArray project = R"({
    "version": "1.0.0-beta.2",
    "sources": [
      { "className": "Video", "id": 1, "name": "clip", "uri": "media/does-not-exist.mp4",
        "rate": "1", "volume": "0.5", "muted": "true" }
    ],
    "layers": []
  })";

  // The file is missing: the reader is told it was not located, and keeps the source.
  auto readKeepingMissingMedia = [](MappingManager& manager, const QByteArray& data) {
    QBuffer buffer;
    buffer.setData(data);
    buffer.open(QIODevice::ReadOnly);
    ProjectReader reader(manager, [](const QString&, bool) { return QString(); });
    return reader.readFile(&buffer);
  };

  MappingManager manager;
  QVERIFY(readKeepingMissingMedia(manager, project));
  QCOMPARE(manager.nSources(), 1);
  QSharedPointer<Video> video = qSharedPointerCast<Video>(manager.getSource(0));
  QVERIFY(!video.isNull());
  QVERIFY(video->isMuted());
  QCOMPARE(video->getVolume(), 0.5);

  video->setPlayRequested(false);
  const QJsonObject written = QJsonDocument::fromJson(writeProject(manager)).object();
  const QJsonObject writtenSource = written.value("sources").toArray().first().toObject();
  QCOMPARE(writtenSource.value("muted"), QJsonValue(true));
  QVERIFY(!writtenSource.contains("position"));
  QVERIFY(!writtenSource.contains("duration"));
  QVERIFY(!writtenSource.contains("playing"));

  // A project without the key opens with the sound on.
  MappingManager other;
  QByteArray withoutMute = project;
  withoutMute.replace(", \"muted\": \"true\"", "");
  withoutMute.replace("\"id\": 1", "\"id\": 2"); // Id 1 is still taken by the first video.
  QVERIFY(withoutMute != project);
  QVERIFY(readKeepingMissingMedia(other, withoutMute));
  QCOMPARE(other.nSources(), 1);
  QVERIFY(!qSharedPointerCast<Video>(other.getSource(0))->isMuted());
}

void TestProjectRoundTrip::keepsEffects()
{
  // An effect on the source; on the layer, one turned off and one of an unknown type, which
  // is kept but cannot be drawn.
  const QByteArray original = readFixture(fixturesDir() + "/effects.mmp");
  QVERIFY(!original.isEmpty());
  MappingManager manager;
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Keeping the effect of type example.shaders:glow.fs"));
  QVERIFY(readProject(manager, original));

  const Source::ptr source = manager.getSource(0);
  QCOMPARE(source->effects().size(), 1);
  QCOMPARE(source->activeEffects().size(), 1);
  QCOMPARE(source->settings()->find("effect/1/saturation")->value().toDouble(), 0.25);
  QCOMPARE(source->settings()->find("effect/1/mix")->value().toDouble(), 0.5);
  // Saved before Color Adjustment had levels: they are neutral.
  QCOMPARE(source->settings()->find("effect/1/gamma")->value().toDouble(), 1.0);
  QCOMPARE(source->settings()->find("effect/1/white_point")->value().toDouble(), 1.0);

  const Layer::ptr layer = manager.getLayer(0);
  QCOMPARE(layer->effects().size(), 2);
  QVERIFY(!layer->effects().at(0)->isEnabled());
  QVERIFY(layer->activeEffects().isEmpty());
  QCOMPARE(layer->settings()->find("effect/2/hue")->value().toDouble(), 90.0);
  QCOMPARE(layer->settings()->find("effect/2/gamma")->value().toDouble(), 1.5);
  QCOMPARE(layer->settings()->find("effect/2/red")->value().toDouble(), 0.5);
  QVERIFY(qobject_cast<PendingEffect*>(layer->effects().at(1).data()));

  // Written back as read, the hash of the shipped shader added.
  const QJsonObject written = parse(writeProject(manager));
  const QJsonArray originalLayerEffects = parse(original)["layers"].toArray().at(0).toObject()["effects"].toArray();
  const QJsonArray layerEffects = written["layers"].toArray().at(0).toObject()["effects"].toArray();
  QCOMPARE(layerEffects.size(), 2);
  QCOMPARE(layerEffects.at(1).toObject(), withCurrentTypes(originalLayerEffects.at(1).toObject()));
  QJsonObject adjusted = layerEffects.at(0).toObject();
  QVERIFY(!adjusted.take("shader_hash").toString().isEmpty());
  QCOMPARE(adjusted, withCurrentTypes(originalLayerEffects.at(0).toObject()));
}

void TestProjectRoundTrip::projectWithoutEffectsWritesNone()
{
  const QByteArray original = readFixture(fixturesDir() + "/quad-color.mmp");
  MappingManager manager;
  QVERIFY(readProject(manager, original));
  const QJsonObject written = parse(writeProject(manager));
  QVERIFY(!written["sources"].toArray().at(0).toObject().contains("effects"));
  QVERIFY(!written["layers"].toArray().at(0).toObject().contains("effects"));
  QVERIFY(manager.getSource(0)->settings()->findNode("effect") == nullptr);
}

void TestProjectRoundTrip::keepsGroups()
{
  // Two groups with layers and one without, between them (see roundTrip() for the bytes).
  MappingManager manager;
  QVERIFY(readProject(manager, readFixture(fixturesDir() + "/groups.mmp")));
  QCOMPARE(manager.nGroups(), 3);
  QCOMPARE(manager.nStackEntries(), 4);

  const Group::ptr camion = manager.getGroupByName("Camion");
  const Group::ptr empty = manager.getGroupByName("Vide");
  const Group::ptr arbre = manager.getGroupByName("Arbre");
  QVERIFY(camion && empty && arbre);
  QCOMPARE(manager.getGroups(), QVector<Group::ptr>({ camion, empty, arbre }));
  QCOMPARE(manager.getGroupLayers(camion->getId()).size(), 2);
  QCOMPARE(manager.getGroupLayers(empty->getId()).size(), 0);
  QCOMPARE(manager.getGroupDepth(empty->getId()), 3);
  QCOMPARE(manager.getLayer(2)->getName(), QString("Maison"));
  QCOMPARE(manager.getLayer(2)->getGroupId(), NULL_UID);

  // Their states, and what they do to their layers.
  QVERIFY(!camion->isVisible());
  QVERIFY(camion->isCollapsed());
  QVERIFY(!manager.getGroupByName("Arbre")->isCollapsed());
  QVERIFY(!manager.layerIsVisible(manager.getLayerByName("Camion cabine")));
  QVERIFY(arbre->isLocked());
  QCOMPARE(arbre->getOpacity(), 0.5f);
  const Layer::ptr tronc = manager.getLayerByName("Arbre tronc");
  QCOMPARE(tronc->getComputedOpacity(), 0.25f);
  QVERIFY(tronc->getShape()->isLocked());
  QVERIFY(!tronc->isLocked());

  // The groups are written from the top, each with the number of layers above it.
  const QJsonObject written = parse(writeProject(manager));
  const QJsonArray groups = written["groups"].toArray();
  QCOMPARE(groups.size(), 3);
  QCOMPARE(groups.at(0).toObject()["type"].toString(), QString("mapmap:group"));
  QCOMPARE(groups.at(1).toObject()["depth"].toInt(), 3);
  QCOMPARE(written["layers"].toArray().at(0).toObject()["group_id"].toInt(), int(camion->getId()));
  QVERIFY(!written["layers"].toArray().at(2).toObject().contains("group_id"));
}

void TestProjectRoundTrip::keepsTheEffectsOfGroups()
{
  // A color effect on the group, and one that a group cannot draw, written by hand: kept,
  // written back, and passed over.
  const QByteArray project = R"({
    "version": "1.0.0-beta.2",
    "sources": [ { "type": "mapmap:color-generator", "id": 1, "color": "#ff0000" } ],
    "layers": [
      { "type": "mapmap:texture-layer", "id": 1, "source_id": 1, "group_id": 4,
        "destination": { "type": "mapmap:triangle", "vertices": [[0, 0], [10, 0], [5, 8]] },
        "source": { "type": "mapmap:triangle", "vertices": [[0, 0], [10, 0], [5, 8]] } }
    ],
    "groups": [ { "type": "mapmap:group", "id": 4, "name": "Jouets", "effects": [
      { "type": "mapmap.shaders:colorize.fs", "id": 3, "enabled": true, "mix": 0.5, "tone_from": 1 },
      { "type": "mapmap.shaders:pixelate.fs", "id": 5, "enabled": true, "mix": 1 }
    ] } ]
  })";
  MappingManager manager;
  QVERIFY(readProject(manager, project));
  const Group::ptr group = manager.getGroupById(4);
  QVERIFY(group);
  QCOMPARE(group->effects().size(), 2);
  QCOMPARE(group->activeEffects().size(), 1);
  QCOMPARE(group->settings()->find("effect/3/mix")->value().toDouble(), 0.5);
  QCOMPARE(manager.getLayerById(1)->drawnEffects().size(), 1);

  const QJsonArray effects = parse(writeProject(manager))["groups"].toArray().at(0).toObject()["effects"].toArray();
  QCOMPARE(effects.size(), 2);
  QCOMPARE(effects.at(0).toObject()["type"].toString(), QString("mapmap.shaders:colorize.fs"));
  QCOMPARE(effects.at(0).toObject()["mix"].toDouble(), 0.5);
  QCOMPARE(effects.at(1).toObject()["id"].toInt(), 5);
}

void TestProjectRoundTrip::skipsUnreadableGroups()
{
  // A group without an id, twice the same id, a layer naming a group that does not exist:
  // skipped with a warning, the layers kept, in no group.
  const QByteArray project = R"({
    "version": "1.0.0-beta.2",
    "sources": [ { "type": "mapmap:color-generator", "id": 1, "color": "#ff0000" } ],
    "layers": [
      { "type": "mapmap:texture-layer", "id": 1, "source_id": 1, "group_id": 4,
        "destination": { "type": "mapmap:triangle", "vertices": [[0, 0], [10, 0], [5, 8]] },
        "source": { "type": "mapmap:triangle", "vertices": [[0, 0], [10, 0], [5, 8]] } },
      { "type": "mapmap:texture-layer", "id": 2, "source_id": 1, "group_id": 9,
        "destination": { "type": "mapmap:triangle", "vertices": [[0, 0], [10, 0], [5, 8]] },
        "source": { "type": "mapmap:triangle", "vertices": [[0, 0], [10, 0], [5, 8]] } }
    ],
    "groups": [ { "name": "no id" }, { "id": 4, "name": "Façade" }, { "id": 4, "name": "again" }, 3 ]
  })";
  MappingManager manager;
  QVERIFY(readProject(manager, project));
  QCOMPARE(manager.nLayers(), 2);
  QCOMPARE(manager.nGroups(), 1);
  QCOMPARE(manager.getLayerById(1)->getGroup()->getName(), QString("Façade"));
  QCOMPARE(manager.getLayerById(2)->getGroupId(), NULL_UID);
}

void TestProjectRoundTrip::projectWithoutGroupsWritesNone()
{
  const QByteArray original = readFixture(fixturesDir() + "/quad-color.mmp");
  MappingManager manager;
  QVERIFY(readProject(manager, original));
  const QJsonObject written = parse(writeProject(manager));
  QVERIFY(!written.contains("groups"));
  QVERIFY(!written["layers"].toArray().at(0).toObject().contains("group_id"));
}

void TestProjectRoundTrip::keepsPerformanceMode()
{
  // A project saved in performance mode opens in performance mode, with a key linked to the
  // mode itself, a setting of the project, which has no id.
  const QByteArray project = R"({
    "version": "1.0.0-beta.2",
    "performance": true,
    "sources": [],
    "layers": [],
    "links": [
      { "trigger": { "kind": "key", "key": "F5" }, "target": { "element": "project", "setting": "performance" } }
    ]
  })";
  MappingManager manager;
  QSignalSpy changed(&manager, &MappingManager::performanceModeChanged);
  QVERIFY(readProject(manager, project));
  QVERIFY(manager.isPerformanceMode());
  QCOMPARE(changed.count(), 1);
  QCOMPARE(manager.links().count(), 1);
  QCOMPARE(manager.links().links().first().target,
           LinkTarget::of(LinkTarget::ProjectElement, NULL_UID, "performance"));
  QVERIFY(manager.linkTargetSetting(manager.links().links().first().target));

  const QJsonObject written = parse(writeProject(manager));
  QCOMPARE(written.value("performance"), QJsonValue(true));
  const QJsonObject target = written["links"].toArray().at(0).toObject()["target"].toObject();
  QCOMPARE(target, parse(project)["links"].toArray().at(0).toObject()["target"].toObject());

  // A new project is in edit mode again.
  manager.clearAll();
  QVERIFY(!manager.isPerformanceMode());
}

void TestProjectRoundTrip::projectInEditModeWritesNoMode()
{
  const QByteArray original = readFixture(fixturesDir() + "/quad-color.mmp");
  MappingManager manager;
  QVERIFY(readProject(manager, original));
  QVERIFY(!manager.isPerformanceMode());
  QVERIFY(!parse(writeProject(manager)).contains("performance"));

  // Back in edit mode, the project is written as it was read.
  manager.setPerformanceMode(true);
  QVERIFY(parse(writeProject(manager)).contains("performance"));
  manager.setPerformanceMode(false);
  QCOMPARE(writeProject(manager), inThisFormat(original));
}

void TestProjectRoundTrip::keepsTheGeneralVolumeButNotTheMute()
{
  // The general volume is read and written back. A mute written by hand is not read: a
  // project always opens with its sound, and the key is not written back.
  const QByteArray project = R"({
    "version": "1.0.0-beta.2",
    "volume": 0.5,
    "muted": true,
    "sources": [],
    "layers": [],
    "links": [
      { "trigger": { "kind": "key", "key": "F6" }, "target": { "element": "project", "setting": "muted" } }
    ]
  })";
  MappingManager manager;
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Ignoring unreadable project setting.*muted"));
  QVERIFY(readProject(manager, project));
  QCOMPARE(manager.volume(), 0.5);
  QVERIFY(!manager.isMuted());
  // A key linked to the mute is kept: the link is in the project, the state is not.
  QCOMPARE(manager.links().count(), 1);
  QVERIFY(manager.linkTargetSetting(manager.links().links().first().target));

  manager.setMuted(true);
  const QJsonObject written = parse(writeProject(manager));
  QCOMPARE(written.value("volume"), QJsonValue(0.5));
  QVERIFY(!written.contains("muted"));
  QCOMPARE(written["links"].toArray().count(), 1);

  // A volume that cannot be read leaves the project at full volume.
  MappingManager other;
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Ignoring unreadable project setting.*volume"));
  QVERIFY(readProject(other, R"({ "version": "1.0.0-beta.2", "volume": "loud", "sources": [], "layers": [] })"));
  QCOMPARE(other.volume(), 1.0);
}

void TestProjectRoundTrip::keepsTheGeneralOpacityAndLinkButNotTheBlackOut()
{
  // The general opacity and the link are read and written back; a blackout written by hand is
  // not read: a project always opens with its image.
  const QByteArray project = R"({
    "version": "1.0.0-beta.2",
    "volume": 0.5,
    "output_opacity": 0.8,
    "output_hidden": true,
    "levels_linked": true,
    "sources": [],
    "layers": []
  })";
  MappingManager manager;
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Ignoring unreadable project setting.*output_hidden"));
  QVERIFY(readProject(manager, project));
  QCOMPARE(manager.outputOpacity(), 0.8);
  QVERIFY(!manager.isOutputHidden());
  QVERIFY(manager.areLevelsLinked());
  // The link keeps the proportion of the levels read: the image leads the sound.
  manager.setOutputOpacity(0.4);
  QCOMPARE(manager.volume(), 0.25);
  manager.setOutputOpacity(0.8);

  manager.setOutputHidden(true);
  const QJsonObject written = parse(writeProject(manager));
  QCOMPARE(written.value("output_opacity"), QJsonValue(0.8));
  QCOMPARE(written.value("volume"), QJsonValue(0.5));
  QCOMPARE(written.value("levels_linked"), QJsonValue(true));
  QVERIFY(!written.contains("output_hidden"));

  // A project at full opacity, unlinked, writes neither.
  MappingManager other;
  QVERIFY(readProject(other, R"({ "version": "1.0.0-beta.2", "sources": [], "layers": [] })"));
  const QJsonObject plain = parse(writeProject(other));
  QVERIFY(!plain.contains("output_opacity"));
  QVERIFY(!plain.contains("levels_linked"));
}

void TestProjectRoundTrip::projectAtFullVolumeWritesNoVolume()
{
  const QByteArray original = readFixture(fixturesDir() + "/quad-color.mmp");
  MappingManager manager;
  QVERIFY(readProject(manager, original));
  QCOMPARE(manager.volume(), 1.0);
  QVERIFY(!parse(writeProject(manager)).contains("volume"));

  // Silenced, or back at full volume, the project is written as it was read.
  manager.setMuted(true);
  QCOMPARE(writeProject(manager), inThisFormat(original));
  manager.setVolume(0.5);
  QVERIFY(parse(writeProject(manager)).contains("volume"));
  manager.setVolume(1.0);
  QCOMPARE(writeProject(manager), inThisFormat(original));
}

void TestProjectRoundTrip::keepsBlendModes()
{
  // A mode, Normal written by hand, no key, and a mode of a later version.
  const QByteArray project = R"({
    "version": "1.0.0-beta.2",
    "sources": [ { "type": "mapmap:color-generator", "id": 1, "color": "#ff0000" } ],
    "layers": [
      { "type": "mapmap:texture-layer", "id": 1, "source_id": 1, "blend": "overlay",
        "destination": { "type": "mapmap:triangle", "vertices": [[0, 0], [10, 0], [5, 8]] },
        "source": { "type": "mapmap:triangle", "vertices": [[0, 0], [10, 0], [5, 8]] } },
      { "type": "mapmap:texture-layer", "id": 2, "source_id": 1, "blend": "normal",
        "destination": { "type": "mapmap:triangle", "vertices": [[0, 0], [10, 0], [5, 8]] },
        "source": { "type": "mapmap:triangle", "vertices": [[0, 0], [10, 0], [5, 8]] } },
      { "type": "mapmap:texture-layer", "id": 3, "source_id": 1,
        "destination": { "type": "mapmap:triangle", "vertices": [[0, 0], [10, 0], [5, 8]] },
        "source": { "type": "mapmap:triangle", "vertices": [[0, 0], [10, 0], [5, 8]] } },
      { "type": "mapmap:texture-layer", "id": 4, "source_id": 1, "blend": "hard_light",
        "destination": { "type": "mapmap:triangle", "vertices": [[0, 0], [10, 0], [5, 8]] },
        "source": { "type": "mapmap:triangle", "vertices": [[0, 0], [10, 0], [5, 8]] } }
    ]
  })";
  MappingManager manager;
  QVERIFY(readProject(manager, project));
  QCOMPARE(manager.nLayers(), 4);
  QCOMPARE(manager.getLayerById(1)->getBlendMode(), BlendMode::Overlay);
  QCOMPARE(manager.getLayerById(2)->getBlendMode(), BlendMode::Normal);
  QCOMPARE(manager.getLayerById(3)->getBlendMode(), BlendMode::Normal);
  QCOMPARE(manager.getLayerById(4)->getBlendMode(), BlendMode::Normal);

  // Written only when it is not Normal.
  const QJsonArray layers = parse(writeProject(manager))["layers"].toArray();
  QCOMPARE(layers.size(), 4);
  QCOMPARE(layers.at(0).toObject()["blend"].toString(), QString("overlay"));
  for (int index = 1; index < layers.size(); index++)
    QVERIFY2(!layers.at(index).toObject().contains("blend"), qPrintable(QString::number(index)));

  // The setting: the nine modes in order, Normal by default, a mode it does not know refused.
  Setting* blend = manager.getLayerById(3)->settings()->find("blend");
  QVERIFY(blend);
  QCOMPARE(blend->info().type(), SettingInfo::Choice);
  QStringList ids;
  for (const SettingOption& option : blend->info().options())
  {
    ids << option.id;
    QVERIFY2(!option.description.isEmpty(), qPrintable(option.id));
  }
  QCOMPARE(ids, QStringList({ "normal", "multiply", "screen", "add", "overlay", "soft_light", "color",
                              "luminosity", "difference" }));
  QCOMPARE(blend->info().defaultValue().toString(), QString("normal"));
  QVERIFY(blend->setValue("difference"));
  QCOMPARE(manager.getLayerById(3)->getBlendMode(), BlendMode::Difference);
  QVERIFY(!blend->setValue("hard_light"));
  QCOMPARE(manager.getLayerById(3)->getBlendMode(), BlendMode::Difference);
}

void TestProjectRoundTrip::keepsCuesWithRelativePaths()
{
  // The cues of a file are written under "media", with a path relative to the project, like
  // its sources, and a link reaches the button of a cue.
  QTemporaryDir directory;
  QVERIFY(directory.isValid());
  const QByteArray project = R"({
    "version": "1.0.0-beta.2",
    "sources": [],
    "layers": [],
    "media": [
      { "uri": "videos/loup.mp4", "cues": [
          { "number": 1, "time": 12.48, "name": "Entrée du loup", "color": "#e03030" },
          { "number": 3, "time": 60 } ] },
      { "uri": "videos/vide.mp4", "cues": [ { "number": 9, "time": 1 } ] }
    ]
  })";
  MappingManager manager;
  QBuffer input;
  input.setData(project);
  input.open(QIODevice::ReadOnly);
  ProjectReader reader(manager, {}, directory.path());
  QVERIFY(reader.readFile(&input));
  QCOMPARE(reader.skippedEntries(), QStringList({ "media[1].cues[0]" }));
  const QString wolf = QDir(directory.path()).filePath("videos/loup.mp4");
  QVERIFY(manager.cues().hasCue(wolf, 1));
  QCOMPARE(manager.cues().cue(wolf, 3).time, 60.0);

  QBuffer output;
  output.open(QIODevice::WriteOnly);
  ProjectWriter writer(manager);
  QVERIFY(writer.writeFile(&output, directory.path()));
  const QJsonArray media = parse(output.data()).value("media").toArray();
  QCOMPARE(media.size(), 1);
  QCOMPARE(media.at(0).toObject(), parse(project).value("media").toArray().at(0).toObject());

  // A project without cues has no "media".
  manager.cues().clear();
  QVERIFY(!parse(writeProject(manager)).contains("media"));
}

namespace {

/// A device that takes only half of what is written to it, as a full disk would.
class HalfFullDevice : public QIODevice
{
public:
  HalfFullDevice() { open(QIODevice::WriteOnly); }

protected:
  qint64 readData(char*, qint64) override { return -1; }
  qint64 writeData(const char*, qint64 size) override { return size / 2; }
};

/// The bytes of a project that is not the one written by the tests.
const QByteArray FORMER_PROJECT = "{ \"version\": \"former\" }";

} // namespace

void TestProjectRoundTrip::saveReplacesTheFormerFile()
{
  QTemporaryDir temporary;
  QVERIFY(temporary.isValid());
  const QString fileName = QDir(temporary.path()).filePath("project.mmp");
  QFile former(fileName);
  QVERIFY(former.open(QIODevice::WriteOnly));
  former.write(FORMER_PROJECT);
  former.close();

  MappingManager manager;
  QVERIFY(readProject(manager, readFixture(fixturesDir() + "/quad-color.mmp")));
  ProjectWriter writer(manager);
  QString error;
  QVERIFY2(writer.saveFile(fileName, &error), qPrintable(error));

  QFile saved(fileName);
  QVERIFY(saved.open(QIODevice::ReadOnly));
  QCOMPARE(saved.readAll(), writeProject(manager));
  // Nothing is left next to it.
  QCOMPARE(QDir(temporary.path()).entryList(QDir::Files), QStringList({ "project.mmp" }));
}

void TestProjectRoundTrip::saveKeepsTheFormerFileWhenItFails()
{
#ifdef Q_OS_WIN
  QSKIP("A folder in read-only mode does not refuse new files on Windows.");
#else
  QTemporaryDir temporary;
  QVERIFY(temporary.isValid());
  const QString fileName = QDir(temporary.path()).filePath("project.mmp");
  QFile former(fileName);
  QVERIFY(former.open(QIODevice::WriteOnly));
  former.write(FORMER_PROJECT);
  former.close();

  // A folder where nothing new can be written: the project cannot be written next to the file.
  const QFileDevice::Permissions writable = QFileInfo(temporary.path()).permissions();
  QVERIFY(QFile::setPermissions(temporary.path(), QFileDevice::ReadOwner | QFileDevice::ExeOwner));
  QFile probe(QDir(temporary.path()).filePath("probe"));
  if (probe.open(QIODevice::WriteOnly))
  {
    probe.close();
    probe.remove();
    QFile::setPermissions(temporary.path(), writable);
    QSKIP("This user can write in a read-only folder (root?).");
  }

  MappingManager manager;
  QVERIFY(readProject(manager, readFixture(fixturesDir() + "/quad-color.mmp")));
  ProjectWriter writer(manager);
  QString error;
  const bool saved = writer.saveFile(fileName, &error);
  QFile::setPermissions(temporary.path(), writable);

  QVERIFY(!saved);
  QVERIFY(!error.isEmpty());
  QVERIFY(former.open(QIODevice::ReadOnly));
  QCOMPARE(former.readAll(), FORMER_PROJECT);
#endif
}

void TestProjectRoundTrip::writeReportsAnIncompleteWrite()
{
  MappingManager manager;
  QVERIFY(readProject(manager, readFixture(fixturesDir() + "/quad-color.mmp")));
  ProjectWriter writer(manager);
  HalfFullDevice device;
  QVERIFY(!writer.writeFile(&device));
}
