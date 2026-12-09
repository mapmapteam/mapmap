/*
 * TestMappingManager.cpp
 *
 * (c) 2026 Alexandre Quessy
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "TestMappingManager.h"

#include "Generators.h"
#include "MappingManager.h"
#include "Commands.h"
#include <QSignalSpy>
#include <QUndoStack>
#include "Shapes.h"
#include "Link.h"
#include "MidiMessage.h"

using namespace mmp;

namespace {

Source::ptr makeColor(const QString& name)
{
  Source::ptr color(new ColorGenerator());
  color->setName(name);
  return color;
}

Layer::ptr makeColorLayer(Source::ptr source, const QString& name)
{
  MShape::ptr quad(new Quad(QPointF(0, 0), QPointF(1, 0), QPointF(1, 1), QPointF(0, 1)));
  MShape::ptr inputQuad(quad->clone());
  Layer::ptr layer(new TextureLayer(source, quad, inputQuad));
  layer->setName(name);
  return layer;
}

} // namespace

void TestMappingManager::addAndFindSources()
{
  MappingManager manager;
  Source::ptr red  = makeColor("red");
  Source::ptr blue = makeColor("blue");

  QCOMPARE(manager.addSource(red),  red->getId());
  QCOMPARE(manager.addSource(blue), blue->getId());

  QCOMPARE(manager.nSources(), 2);
  QCOMPARE(manager.getSource(0), red);
  QCOMPARE(manager.getSource(1), blue);
  QCOMPARE(manager.getSourceById(blue->getId()), blue);
  QCOMPARE(manager.getSourceByName("red"), red);
  QCOMPARE(manager.getSourceIndex(blue), 1);
}

void TestMappingManager::addAndFindLayers()
{
  MappingManager manager;
  Source::ptr red = makeColor("red");
  manager.addSource(red);
  Layer::ptr layer = makeColorLayer(red, "wall");

  QCOMPARE(manager.addLayer(layer), layer->getId());
  QCOMPARE(manager.nLayers(), 1);
  QCOMPARE(manager.getLayerById(layer->getId()), layer);
  QCOMPARE(manager.getLayerByName("wall"), layer);
  QCOMPARE(manager.getSourceLayers(red).size(), 1);
}

void TestMappingManager::newLayersGoOnTop()
{
  MappingManager manager;
  Source::ptr red = makeColor("red");
  manager.addSource(red);
  Layer::ptr first  = makeColorLayer(red, "first");
  Layer::ptr second = makeColorLayer(red, "second");
  manager.addLayer(first);
  manager.addLayer(second);

  // ProjectReader relies on this: it adds layers in reverse file order.
  QCOMPARE(manager.getLayer(0), second);
  QCOMPARE(manager.getLayer(1), first);
}

void TestMappingManager::moveWithinStack()
{
  MappingManager manager;
  const Source::ptr source = makeColor("red");
  manager.addSource(source);
  const uid first = manager.addLayer(makeColorLayer(source, "first"));
  const uid second = manager.addLayer(makeColorLayer(source, "second"));
  QVERIFY(manager.moveLayer(first, 0));
  QVERIFY(!manager.moveLayer(first, -1));
  QVERIFY(!manager.moveLayer(first, manager.nLayers()));
  QCOMPARE(manager.getLayerIndex(first), 0);
  QCOMPARE(manager.getLayerIndex(second), 1);
  QVERIFY(manager.moveLayer(first, 1));
  QCOMPARE(manager.getLayerIndex(first), 1);
}

void TestMappingManager::undoMoveWithoutWindow()
{
  MappingManager manager;
  const Source::ptr source = makeColor("red");
  manager.addSource(source);
  const uid first = manager.addLayer(makeColorLayer(source, "first"));
  const uid middle = manager.addLayer(makeColorLayer(source, "middle"));
  const uid last = manager.addLayer(makeColorLayer(source, "last"));
  QUndoStack stack;
  stack.push(new MoveLayerCommand(manager, middle, MM::Top));
  QCOMPARE(manager.getLayer(0)->getId(), middle);
  stack.undo();
  QCOMPARE(manager.getLayer(0)->getId(), last);
  QCOMPARE(manager.getLayer(1)->getId(), middle);
  QCOMPARE(manager.getLayer(2)->getId(), first);
  stack.redo();
  QCOMPARE(manager.getLayer(0)->getId(), middle);
  QCOMPARE(manager.getLayer(1)->getId(), last);
}

void TestMappingManager::reorderIsAtomic()
{
  MappingManager manager;
  const Source::ptr source = makeColor("red");
  manager.addSource(source);
  const uid first = manager.addLayer(makeColorLayer(source, "first"));
  const uid second = manager.addLayer(makeColorLayer(source, "second"));
  QVERIFY(manager.reorderLayers({ first, second }));
  const QList<QVector<uid>> invalidOrders = { { second }, { second, second }, { second, NULL_UID } };
  for (const QVector<uid>& order : invalidOrders) {
    QVERIFY(!manager.reorderLayers(order));
    QCOMPARE(manager.getLayer(0)->getId(), first);
    QCOMPARE(manager.getLayer(1)->getId(), second);
    QCOMPARE(manager.getLayer(0)->getDepth(), 0);
    QCOMPARE(manager.getLayer(1)->getDepth(), 1);
  }
}

void TestMappingManager::findByNamePattern()
{
  MappingManager manager;
  Source::ptr red   = makeColor("red");
  Source::ptr green = makeColor("green");
  Source::ptr dark  = makeColor("dark red");
  manager.addSource(red);
  manager.addSource(green);
  manager.addSource(dark);

  // Wildcard patterns, as sent by OSC (eg. /mapmap/source/name/opacity).
  QCOMPARE(manager.getSourcesByNameRegExp("red").size(), 1);
  QCOMPARE(manager.getSourcesByNameRegExp("*red").size(), 2);
  QCOMPARE(manager.getSourcesByNameRegExp("*").size(), 3);
  QCOMPARE(manager.getSourcesByNameRegExp("blue").size(), 0);

  manager.addLayer(makeColorLayer(red, "wall left"));
  manager.addLayer(makeColorLayer(red, "wall right"));
  manager.addLayer(makeColorLayer(green, "floor"));
  QCOMPARE(manager.getLayersByNameRegExp("wall*").size(), 2);
  QCOMPARE(manager.getLayersByNameRegExp("floor").size(), 1);
  QCOMPARE(manager.getLayersByNameRegExp("ceiling").size(), 0);
}

void TestMappingManager::removeLayer()
{
  MappingManager manager;
  Source::ptr red = makeColor("red");
  manager.addSource(red);
  Layer::ptr layer = makeColorLayer(red, "wall");
  manager.addLayer(layer);

  QVERIFY(manager.removeLayer(layer->getId()));
  QCOMPARE(manager.nLayers(), 0);
  QVERIFY(manager.getLayerById(layer->getId()).isNull());
  QCOMPARE(manager.nSources(), 1);

  QVERIFY(!manager.removeLayer(layer->getId()));
}

void TestMappingManager::layerPutBackHasItsDepth()
{
  MappingManager manager;
  Source::ptr red = makeColor("red");
  manager.addSource(red);
  Layer::ptr wall = makeColorLayer(red, "wall");
  Layer::ptr floor = makeColorLayer(red, "floor");
  Layer::ptr ceiling = makeColorLayer(red, "ceiling");
  manager.addLayer(wall);
  manager.addLayer(floor);
  manager.addLayer(ceiling);

  // As Undo then Redo of "Add layer" do.
  manager.removeLayer(floor->getId());
  manager.putLayerBack(floor);

  for (int i = 0; i < manager.nLayers(); i++)
    QCOMPARE(manager.getLayer(i)->getDepth(), i);
}

void TestMappingManager::removeSourceRemovesItsLayers()
{
  MappingManager manager;
  Source::ptr red   = makeColor("red");
  Source::ptr green = makeColor("green");
  manager.addSource(red);
  manager.addSource(green);
  manager.addLayer(makeColorLayer(red, "a"));
  manager.addLayer(makeColorLayer(red, "b"));
  Layer::ptr kept = makeColorLayer(green, "c");
  manager.addLayer(kept);

  QVERIFY(manager.removeSource(red->getId()));
  QCOMPARE(manager.nSources(), 1);
  QCOMPARE(manager.nLayers(), 1);
  QCOMPARE(manager.getLayer(0), kept);
  QVERIFY(manager.getSourceById(red->getId()).isNull());

  QVERIFY(!manager.removeSource(red->getId()));
}

void TestMappingManager::unknownIdsReturnNull()
{
  MappingManager manager;
  QVERIFY(manager.getSourceById(12345).isNull());
  QVERIFY(manager.getLayerById(12345).isNull());
  // Looking up an unknown id must not create an entry.
  QVERIFY(manager.getSourceById(12345).isNull());
  QCOMPARE(manager.nSources(), 0);
}

void TestMappingManager::clearAll()
{
  MappingManager manager;
  Source::ptr red = makeColor("red");
  manager.addSource(red);
  manager.addLayer(makeColorLayer(red, "wall"));

  manager.clearAll();
  QCOMPARE(manager.nSources(), 0);
  QCOMPARE(manager.nLayers(), 0);
  QVERIFY(manager.getSourceById(red->getId()).isNull());
}

void TestMappingManager::outputResolutionPresets()
{
  // Every preset is usable, named, and listed once; the default is one of them.
  const QVector<MappingManager::OutputResolutionPreset>& presets = MappingManager::outputResolutionPresets();
  QVERIFY(presets.size() > 1);
  QSet<QPair<int, int>> sizes;
  for (const MappingManager::OutputResolutionPreset& preset : presets)
  {
    QVERIFY2(MappingManager::isValidOutputResolution(preset.size), qPrintable(preset.name));
    QVERIFY(!preset.name.isEmpty());
    sizes.insert(qMakePair(preset.size.width(), preset.size.height()));
  }
  QCOMPARE(sizes.size(), presets.size());

  // The common ones come first, starting with the default.
  QCOMPARE(presets.first().size, QSize(MM::DEFAULT_OUTPUT_WIDTH, MM::DEFAULT_OUTPUT_HEIGHT));
  bool seenUncommon = false;
  for (const MappingManager::OutputResolutionPreset& preset : presets)
  {
    QVERIFY2(!(preset.common && seenUncommon), qPrintable(preset.name));
    seenUncommon |= !preset.common;
  }
  QVERIFY(sizes.contains(qMakePair(int(MM::DEFAULT_OUTPUT_WIDTH), int(MM::DEFAULT_OUTPUT_HEIGHT))));

  // Sizes the reader must refuse.
  QVERIFY(!MappingManager::isValidOutputResolution(QSize()));
  QVERIFY(!MappingManager::isValidOutputResolution(QSize(0, 1080)));
  QVERIFY(!MappingManager::isValidOutputResolution(QSize(MM::OUTPUT_RESOLUTION_MAX + 1, 1080)));
}

namespace {

/// Returns the names of the layers of a project, from the top.
QStringList layerNames(const MappingManager& manager)
{
  QStringList names;
  for (int i = 0; i < manager.nLayers(); i++)
    names << manager.getLayer(i)->getName();
  return names;
}

/// A project of four layers, from the top: a, b, c, d.
struct FourLayers
{
  MappingManager manager;
  Source::ptr red = makeColor("red");
  Layer::ptr a, b, c, d;

  FourLayers()
  {
    manager.addSource(red);
    d = makeColorLayer(red, "d");
    c = makeColorLayer(red, "c");
    b = makeColorLayer(red, "b");
    a = makeColorLayer(red, "a");
    for (const Layer::ptr& layer : { d, c, b, a })
      manager.addLayer(layer);
  }
};

} // namespace

void TestMappingManager::groupKeepsItsLayersTogether()
{
  FourLayers p;
  Group::ptr group(new Group);
  group->setName("Camion");
  QSignalSpy stackChanged(&p.manager, &MappingManager::stackChanged);

  // A new group goes on top, without layers.
  QCOMPARE(p.manager.addGroup(group), group->getId());
  QCOMPARE(p.manager.nGroups(), 1);
  QCOMPARE(p.manager.nStackEntries(), 5);
  QCOMPARE(p.manager.getGroupDepth(group->getId()), 0);
  QCOMPARE(p.manager.getGroupByName("Camion"), group);

  // Putting b, then d, in it brings them together, at the place of the group; d goes on top.
  QVERIFY(p.manager.setLayerGroup(p.b->getId(), group->getId()));
  QVERIFY(p.manager.setLayerGroup(p.d->getId(), group->getId()));
  QCOMPARE(layerNames(p.manager), QStringList({ "d", "b", "a", "c" }));
  QCOMPARE(p.manager.getGroupLayers(group->getId()), QVector<Layer::ptr>({ p.d, p.b }));
  QCOMPARE(p.d->getGroup(), group);
  QCOMPARE(p.a->getGroupId(), NULL_UID);
  QCOMPARE(stackChanged.count(), 3);
  // The depths follow the rows.
  QCOMPARE(p.a->getDepth(), 2);

  // The setting "group_id" goes through the manager, and refuses an unknown group.
  QVERIFY(p.a->settings()->find("group_id")->setFromArguments({ int(group->getId()) }));
  QCOMPARE(layerNames(p.manager), QStringList({ "a", "d", "b", "c" }));
  QVERIFY(!p.c->settings()->find("group_id")->setFromArguments({ 999 }));
  QCOMPARE(p.c->getGroupId(), NULL_UID);

  // Taken out of its group, a layer goes just above it.
  QVERIFY(p.manager.setLayerGroup(p.b->getId(), NULL_UID));
  QCOMPARE(layerNames(p.manager), QStringList({ "b", "a", "d", "c" }));
  QCOMPARE(p.b->getGroupId(), NULL_UID);

  // Removing the group leaves its layers where they are.
  QVERIFY(p.manager.removeGroup(group->getId()));
  QCOMPARE(layerNames(p.manager), QStringList({ "b", "a", "d", "c" }));
  QCOMPARE(p.a->getGroup(), Group::ptr());
  QCOMPARE(p.manager.nGroups(), 0);
  QVERIFY(!p.manager.removeGroup(group->getId()));
}

void TestMappingManager::moveKeepsGroupsTogether()
{
  FourLayers p;
  Group::ptr group(new Group);
  p.manager.addGroup(group, 2);
  p.manager.setLayerGroup(p.b->getId(), group->getId(), -1);
  p.manager.setLayerGroup(p.c->getId(), group->getId(), -1);
  QCOMPARE(layerNames(p.manager), QStringList({ "a", "b", "c", "d" }));

  // A layer of a group moves among its layers only.
  QVERIFY(p.manager.moveLayer(p.b->getId(), 3));
  QCOMPARE(layerNames(p.manager), QStringList({ "a", "c", "b", "d" }));
  QVERIFY(p.manager.moveLayer(p.b->getId(), 0));
  QCOMPARE(layerNames(p.manager), QStringList({ "a", "b", "c", "d" }));
  QCOMPARE(p.b->getGroup(), group);

  // A layer in no group goes over the whole group, never into it.
  QSignalSpy moved(&p.manager, &MappingManager::layerMoved);
  QVERIFY(p.manager.moveLayer(p.a->getId(), 1));
  QCOMPARE(layerNames(p.manager), QStringList({ "b", "c", "a", "d" }));
  QCOMPARE(moved.count(), 1);
  QCOMPARE(moved.at(0).at(2).toInt(), 2);
  QVERIFY(p.manager.moveLayer(p.d->getId(), 2));
  QCOMPARE(layerNames(p.manager), QStringList({ "b", "c", "d", "a" }));
  QVERIFY(p.manager.moveLayer(p.d->getId(), 1));
  QCOMPARE(layerNames(p.manager), QStringList({ "d", "b", "c", "a" }));
  QCOMPARE(p.a->getGroupId(), NULL_UID);

  // A new order gathers the layers of a group at the place of the first one.
  QVERIFY(p.manager.reorderLayers({ p.b->getId(), p.a->getId(), p.c->getId(), p.d->getId() }));
  QCOMPARE(layerNames(p.manager), QStringList({ "b", "c", "a", "d" }));

  // Deleted, a layer keeps its group; added back, it goes on top of it.
  QVERIFY(p.manager.removeLayer(p.c->getId()));
  QCOMPARE(p.manager.getGroupLayers(group->getId()), QVector<Layer::ptr>({ p.b }));
  p.manager.addLayer(p.c);
  QCOMPARE(layerNames(p.manager), QStringList({ "c", "b", "a", "d" }));
  QCOMPARE(p.c->getGroup(), group);
}

void TestMappingManager::depthMovesTheLayer()
{
  // The setting "depth", written by OSC or MCP, moves the layer to that row, from 0 at the top.
  FourLayers p;
  Group::ptr group(new Group);
  p.manager.addGroup(group);
  QVERIFY(p.manager.setLayerGroup(p.b->getId(), group->getId()));
  QVERIFY(p.manager.setLayerGroup(p.c->getId(), group->getId()));
  // A new group is on top of the stack: so are the layers put in it.
  QCOMPARE(layerNames(p.manager), QStringList({ "c", "b", "a", "d" }));
  QSignalSpy moved(&p.manager, &MappingManager::layerMoved);

  QVERIFY(p.d->settings()->find("depth")->setValue(0));
  QCOMPARE(layerNames(p.manager), QStringList({ "d", "c", "b", "a" }));
  QCOMPARE(p.d->getDepth(), 0);
  QCOMPARE(p.a->getDepth(), 3);
  QCOMPARE(moved.count(), 1);

  // A layer of a group stays in its group: c goes to its bottom.
  QVERIFY(p.c->settings()->find("depth")->setValue(3));
  QCOMPARE(layerNames(p.manager), QStringList({ "d", "b", "c", "a" }));
  QCOMPARE(p.c->getGroup(), group);

  // Past the bottom, the layer goes to the bottom; a layer in no group passes over a group.
  QVERIFY(p.d->settings()->find("depth")->setValue(99));
  QCOMPARE(layerNames(p.manager), QStringList({ "b", "c", "a", "d" }));
  QCOMPARE(p.d->getDepth(), 3);

  // A layer that is not in a project only keeps its number.
  Layer::ptr alone = makeColorLayer(p.red, "alone");
  QVERIFY(alone->settings()->find("depth")->setValue(5));
  QCOMPARE(alone->getDepth(), 5);
  QCOMPARE(p.manager.nLayers(), 4);
}

void TestMappingManager::groupStateAddsToItsLayers()
{
  FourLayers p;
  Group::ptr group(new Group);
  p.manager.addGroup(group);
  p.manager.setLayerGroup(p.a->getId(), group->getId());
  p.manager.setLayerGroup(p.b->getId(), group->getId());
  p.b->setVisible(false);

  // The eye of the group hides its layers; opened again, each layer has its own state back.
  group->setVisible(false);
  QVERIFY(!p.manager.layerIsVisible(p.a));
  QVERIFY(!p.manager.layerIsVisible(p.b));
  QVERIFY(p.manager.layerIsVisible(p.c));
  QCOMPARE(p.manager.getVisibleLayers(), QVector<Layer::ptr>({ p.c, p.d }));
  group->setVisible(true);
  QVERIFY(p.manager.layerIsVisible(p.a));
  QVERIFY(!p.manager.layerIsVisible(p.b));

  // A group in solo: only its layers are shown, as if each were in solo. b, put in the group
  // after a, went on top of it.
  group->setSolo(true);
  QVERIFY(p.manager.layerIsVisible(p.a));
  QVERIFY(p.manager.layerIsVisible(p.b));
  QVERIFY(!p.manager.layerIsVisible(p.c));
  QCOMPARE(p.manager.getVisibleLayers(), QVector<Layer::ptr>({ p.b, p.a }));
  group->setSolo(false);

  // An empty group in solo isolates nothing.
  Group::ptr empty(new Group);
  p.manager.addGroup(empty);
  empty->setSolo(true);
  QVERIFY(p.manager.layerIsVisible(p.c));

  // The opacities multiply: 50 % times 50 % is 25 %.
  group->setOpacity(0.5f);
  p.a->setOpacity(0.5f);
  QCOMPARE(p.a->getComputedOpacity(), 0.25f);
  QCOMPARE(p.c->getComputedOpacity(), 1.0f);

  // The lock of the group locks the shapes of its layers, whatever their own lock.
  group->setLocked(true);
  QVERIFY(p.a->isLockedByGroup());
  QVERIFY(!p.a->isLocked());
  QVERIFY(p.a->getShape()->isLocked());
  QVERIFY(p.a->getInputShape()->isLocked());
  p.a->setLocked(false);
  QVERIFY(p.a->getShape()->isLocked());
  group->setLocked(false);
  QVERIFY(!p.a->getShape()->isLocked());
  p.b->setLocked(true);
  QVERIFY(p.b->getShape()->isLocked());

  // Out of a locked group, a layer has its own lock back.
  group->setLocked(true);
  p.manager.setLayerGroup(p.a->getId(), NULL_UID);
  QVERIFY(!p.a->getShape()->isLocked());
  QVERIFY(!p.a->isLockedByGroup());
}

void TestMappingManager::arrangesGroupsReadFromFile()
{
  FourLayers p;
  Group::ptr top(new Group), empty(new Group), bottom(new Group);
  // The layers name their groups; a group without layers says how many layers are above it.
  p.manager.arrangeGroups({ { top, 0 }, { empty, 2 }, { bottom, 2 } },
                          { { p.a->getId(), top->getId() }, { p.d->getId(), bottom->getId() },
                            { p.b->getId(), 999 } });
  QCOMPARE(layerNames(p.manager), QStringList({ "a", "b", "c", "d" }));
  QCOMPARE(p.manager.getGroups(), QVector<Group::ptr>({ top, empty, bottom }));
  QCOMPARE(p.manager.nStackEntries(), 5);
  // Two layers above the empty group: a, then b; c is below it.
  QCOMPARE(p.manager.stackEntry(2).group, empty);
  QCOMPARE(p.manager.getGroupDepth(empty->getId()), 2);
  QCOMPARE(p.manager.getGroupDepth(bottom->getId()), 3);
  QCOMPARE(p.b->getGroup(), Group::ptr());
  QCOMPARE(p.d->getGroup(), bottom);

  // Cleared, the project has no group any more.
  p.manager.clearAll();
  QCOMPARE(p.manager.nGroups(), 0);
  QCOMPARE(p.manager.nStackEntries(), 0);
}

void TestMappingManager::placesLayersInAndOutOfGroups()
{
  FourLayers p;
  Group::ptr group(new Group);
  // From the top: a, the group, b, c, d.
  p.manager.addGroup(group, 1);
  QSignalSpy stackChanged(&p.manager, &MappingManager::stackChanged);

  // c and a, in the order given, at the top of the group.
  QVERIFY(p.manager.placeLayers({ p.c->getId(), p.a->getId() }, group->getId(), 0));
  QCOMPARE(layerNames(p.manager), QStringList({ "c", "a", "b", "d" }));
  QCOMPARE(p.manager.getGroupLayers(group->getId()), QVector<Layer::ptr>({ p.c, p.a }));
  QCOMPARE(p.a->getGroup(), group);
  QCOMPARE(p.a->getDepth(), 1);
  QCOMPARE(stackChanged.count(), 1);

  // d between c and a; a row past the bottom of the group is its bottom.
  QVERIFY(p.manager.placeLayers({ p.d->getId() }, group->getId(), 1));
  QCOMPARE(p.manager.getGroupLayers(group->getId()), QVector<Layer::ptr>({ p.c, p.d, p.a }));
  // Within the group, the row is counted before c leaves its own: below a.
  QVERIFY(p.manager.placeLayers({ p.c->getId() }, group->getId(), 99));
  QCOMPARE(p.manager.getGroupLayers(group->getId()), QVector<Layer::ptr>({ p.d, p.a, p.c }));

  // Out of the group, at a place of the top level: the group, then b, are the places 0 and 1.
  QVERIFY(p.manager.placeLayers({ p.a->getId() }, NULL_UID, 2));
  QCOMPARE(layerNames(p.manager), QStringList({ "d", "c", "b", "a" }));
  QCOMPARE(p.a->getGroup(), Group::ptr());
  QCOMPARE(p.manager.nStackEntries(), 3);
  // At the top level, b leaving its place above a counts too: a stays below b.
  QVERIFY(p.manager.placeLayers({ p.b->getId() }, NULL_UID, 3));
  QCOMPARE(layerNames(p.manager), QStringList({ "d", "c", "a", "b" }));

  // Unknown layers or groups change nothing.
  QVERIFY(!p.manager.placeLayers({ p.b->getId(), 999 }, group->getId(), 0));
  QVERIFY(!p.manager.placeLayers({ p.b->getId() }, 999, 0));
  QCOMPARE(layerNames(p.manager), QStringList({ "d", "c", "a", "b" }));
  QCOMPARE(p.b->getGroup(), Group::ptr());
}

void TestMappingManager::movesGroupWithItsLayers()
{
  FourLayers p;
  Group::ptr group(new Group);
  p.manager.addGroup(group, 0);
  p.manager.placeLayers({ p.a->getId(), p.b->getId() }, group->getId(), 0);
  // From the top: the group (a, b), c, d.
  QCOMPARE(p.manager.nStackEntries(), 3);

  // Below d: the places are counted before the group leaves its own.
  QVERIFY(p.manager.moveGroup(group->getId(), 3));
  QCOMPARE(layerNames(p.manager), QStringList({ "c", "d", "a", "b" }));
  QCOMPARE(p.a->getDepth(), 2);
  QCOMPARE(p.manager.getGroupDepth(group->getId()), 2);
  QVERIFY(p.manager.moveGroup(group->getId(), 1));
  QCOMPARE(layerNames(p.manager), QStringList({ "c", "a", "b", "d" }));
  QVERIFY(!p.manager.moveGroup(999, 0));
}

void TestMappingManager::restoresTheStack()
{
  FourLayers p;
  const QVector<MappingManager::StackEntry> flat = p.manager.stack();
  Group::ptr group(new Group);
  p.manager.addGroup(group, 2);
  p.manager.placeLayers({ p.d->getId(), p.a->getId() }, group->getId(), 0);
  const QVector<MappingManager::StackEntry> grouped = p.manager.stack();
  QCOMPARE(layerNames(p.manager), QStringList({ "b", "d", "a", "c" }));

  // Back to the start: the group goes, its layers take their rows again.
  QSignalSpy stackChanged(&p.manager, &MappingManager::stackChanged);
  QVERIFY(p.manager.restoreStack(flat));
  QCOMPARE(layerNames(p.manager), QStringList({ "a", "b", "c", "d" }));
  QCOMPARE(p.manager.nGroups(), 0);
  QCOMPARE(p.a->getGroup(), Group::ptr());
  QCOMPARE(p.d->getDepth(), 3);
  QCOMPARE(stackChanged.count(), 1);
  // The same again changes nothing.
  QVERIFY(p.manager.restoreStack(flat));
  QCOMPARE(stackChanged.count(), 1);

  // And forth: the same group, with its layers.
  QVERIFY(p.manager.restoreStack(grouped));
  QCOMPARE(p.manager.getGroupById(group->getId()), group);
  QCOMPARE(p.d->getGroup(), group);
  QCOMPARE(layerNames(p.manager), QStringList({ "b", "d", "a", "c" }));

  // Places whose layers are not those of the project are refused.
  QVector<MappingManager::StackEntry> missing = flat;
  missing.removeLast();
  QVERIFY(!p.manager.restoreStack(missing));
  QVector<MappingManager::StackEntry> twice = flat;
  twice.append(flat.first());
  QVERIFY(!p.manager.restoreStack(twice));
  QCOMPARE(layerNames(p.manager), QStringList({ "b", "d", "a", "c" }));
}

void TestMappingManager::undoesStackChanges()
{
  FourLayers p;
  QUndoStack undo;
  const QVector<MappingManager::StackEntry> before = p.manager.stack();
  Group::ptr group(new Group);
  p.manager.addGroup(group, 1);
  p.manager.placeLayers({ p.b->getId(), p.c->getId() }, group->getId(), 0);
  undo.push(new StackChangeCommand(p.manager, before, p.manager.stack(), "Group layers"));
  QCOMPARE(p.manager.nGroups(), 1);

  undo.undo();
  QCOMPARE(p.manager.nGroups(), 0);
  QCOMPARE(layerNames(p.manager), QStringList({ "a", "b", "c", "d" }));
  QCOMPARE(p.b->getGroup(), Group::ptr());
  undo.redo();
  QCOMPARE(p.manager.getGroupLayers(group->getId()), QVector<Layer::ptr>({ p.b, p.c }));
  QCOMPARE(p.c->getGroup(), group);

  // A layer in no group, dragged to another row, as the main window keeps it.
  const QVector<MappingManager::StackEntry> beforeMove = p.manager.stack();
  QVERIFY(p.manager.moveLayer(p.d->getId(), 0));
  QCOMPARE(layerNames(p.manager), QStringList({ "d", "a", "b", "c" }));
  undo.push(new StackChangeCommand(p.manager, beforeMove, p.manager.stack(), "Move layer"));
  undo.undo();
  QCOMPARE(layerNames(p.manager), QStringList({ "a", "b", "c", "d" }));
  QCOMPARE(p.d->getDepth(), 3);
  undo.redo();
  QCOMPARE(layerNames(p.manager), QStringList({ "d", "a", "b", "c" }));
}

void TestMappingManager::namesGroupsAfterTheirLayers()
{
  QCOMPARE(Group::nameFor({ "Camion 1", "Camion 2", "Camion 3" }), QString("Camion"));
  QCOMPARE(Group::nameFor({ "Camion cabine", "Camion roue" }), QString("Camion"));
  QCOMPARE(Group::nameFor({ "Arbre1", "Arbre2" }), QString("Arbre"));
  QCOMPARE(Group::nameFor({ "tree-left", "tree-right" }), QString("tree"));
  QCOMPARE(Group::nameFor({ "Maison" }), QString("Maison"));
  // A start that cuts a word names neither: the names instead.
  QCOMPARE(Group::nameFor({ "Car", "Cat" }), QString("Car, Cat"));
  QCOMPARE(Group::nameFor({ "Lune", "Soleil" }), QString("Lune, Soleil"));
  // Cut near 30 characters.
  const QString longNames = Group::nameFor({ "Fenêtre du haut", "Porte d'entrée", "Toit" });
  QCOMPARE(longNames, QString("Fenêtre du haut, Porte d'entré") + QChar(0x2026));
  QVERIFY(Group::nameFor({}).isEmpty());

  QCOMPARE(Group::numberedName({}), QString("Group 1"));
  QCOMPARE(Group::numberedName({ "Group 1", "Group 3" }), QString("Group 2"));
}

void TestMappingManager::performanceModeKeepsUndoHistory()
{
  // Switching to performance mode and back is not a step of the history, and keeps it:
  // what was done before can still be undone and redone afterwards.
  FourLayers p;
  QUndoStack undo;
  const QVector<MappingManager::StackEntry> before = p.manager.stack();
  QVERIFY(p.manager.moveLayer(p.d->getId(), 0));
  undo.push(new StackChangeCommand(p.manager, before, p.manager.stack(), "Move layer"));
  undo.setClean();

  p.manager.setPerformanceMode(true);
  QCOMPARE(undo.count(), 1);
  QCOMPARE(undo.index(), 1);
  p.manager.setPerformanceMode(false);
  QCOMPARE(undo.count(), 1);
  QCOMPARE(undo.index(), 1);
  QVERIFY(undo.isClean());

  undo.undo();
  QCOMPARE(layerNames(p.manager), QStringList({ "a", "b", "c", "d" }));
  undo.redo();
  QCOMPARE(layerNames(p.manager), QStringList({ "d", "a", "b", "c" }));
}

void TestMappingManager::generalVolumeFollowsAMixingDesk()
{
  // The two ends are exact, and what is beyond them is brought back to them.
  QCOMPARE(MappingManager::gainForVolume(0.0), 0.0);
  QCOMPARE(MappingManager::gainForVolume(1.0), 1.0);
  QCOMPARE(MappingManager::gainForVolume(-1.0), 0.0);
  QCOMPARE(MappingManager::gainForVolume(2.0), 1.0);

  // The middle of the slider is far under half the gain: about 16 decibels under the top,
  // where a straight scale would give 6.
  const double MIDDLE = 0.5;
  const double MIDDLE_DECIBELS = -16.0;
  const double DECIBELS_TOLERANCE = 1.0;
  const double middleGain = MappingManager::gainForVolume(MIDDLE);
  QVERIFY(middleGain < MIDDLE / 2);
  QVERIFY(qAbs(MappingManager::gainInDecibels(middleGain) - MIDDLE_DECIBELS) < DECIBELS_TOLERANCE);
  QCOMPARE(MappingManager::gainInDecibels(1.0), 0.0);

  // The gain rises all along the course of the slider.
  const int STEPS = 20;
  double previous = 0.0;
  for (int i = 1; i <= STEPS; i++)
  {
    const double gain = MappingManager::gainForVolume(double(i) / STEPS);
    QVERIFY2(gain > previous, qPrintable(QString("step %1").arg(i)));
    previous = gain;
  }
}

void TestMappingManager::generalMuteKeepsTheGeneralVolume()
{
  const double HALF = 0.5;
  const double QUARTER = 0.25;
  MappingManager manager;
  QSignalSpy volumeChanged(&manager, &MappingManager::volumeChanged);
  QSignalSpy mutedChanged(&manager, &MappingManager::mutedChanged);
  Setting* volume = manager.settings()->find(ProjectLabels::VOLUME);
  Setting* muted = manager.settings()->find(ProjectLabels::MUTED);
  QVERIFY(volume && muted);

  // A new project plays at full volume: its videos play as they are.
  QCOMPARE(manager.volume(), 1.0);
  QVERIFY(!manager.isMuted());
  QCOMPARE(manager.gain(), 1.0);

  // The settings and the manager say the same thing, and notify once per change.
  QVERIFY(volume->setValue(HALF));
  QCOMPARE(manager.volume(), HALF);
  QCOMPARE(manager.gain(), MappingManager::gainForVolume(HALF));
  QCOMPARE(volumeChanged.count(), 1);
  manager.setVolume(HALF);
  QCOMPARE(volumeChanged.count(), 1);

  // Silenced, the project has no gain, and its volume is still there.
  QVERIFY(muted->setValue(true));
  QVERIFY(manager.isMuted());
  QCOMPARE(manager.gain(), 0.0);
  QCOMPARE(manager.volume(), HALF);
  QCOMPARE(mutedChanged.count(), 1);

  // Moving the volume while silenced does not give the sound back: it sets the level the
  // sound comes back at.
  manager.setVolume(QUARTER);
  QVERIFY(manager.isMuted());
  QCOMPARE(manager.gain(), 0.0);
  manager.setMuted(false);
  QCOMPARE(manager.gain(), MappingManager::gainForVolume(QUARTER));
  QCOMPARE(volume->value().toDouble(), QUARTER);

  // The volume stays within its bounds.
  manager.setVolume(2.0);
  QCOMPARE(manager.volume(), 1.0);
  manager.setVolume(-1.0);
  QCOMPARE(manager.volume(), 0.0);

  // The volume is kept in project files, the mute is not.
  QVERIFY(volume->info().isStored());
  QVERIFY(!muted->info().isStored());

  // A new project has its sound back, at full volume.
  manager.setMuted(true);
  manager.clearAll();
  QVERIFY(!manager.isMuted());
  QCOMPARE(manager.volume(), 1.0);
}

void TestMappingManager::generalSoundFadesInsteadOfJumping()
{
  // A fade goes by equal steps and ends exactly on its target, up or down.
  const QVector<double> down = MappingManager::fadeSteps(1.0, 0.0);
  QVERIFY(down.size() > 1);
  QCOMPARE(down.last(), 0.0);
  for (int i = 1; i < down.size(); i++)
    QVERIFY(down.at(i) < down.at(i - 1));
  const QVector<double> up = MappingManager::fadeSteps(0.25, 0.75);
  QCOMPARE(up.last(), 0.75);
  QVERIFY(up.first() > 0.25);
  QCOMPARE(MappingManager::fadeSteps(0.5, 0.5).last(), 0.5);

  // Muting takes the played gain down by the fade, not at once; a change during the fade goes
  // on from where the sound is.
  const int FADE_TIMEOUT_MS = 2000;
  MappingManager manager;
  QCOMPARE(manager.playedGain(), 1.0);
  manager.setMuted(true);
  QCOMPARE(manager.gain(), 0.0);
  QCOMPARE(manager.playedGain(), 1.0);
  QTRY_VERIFY_WITH_TIMEOUT(manager.playedGain() < 1.0 && manager.playedGain() > 0.0, FADE_TIMEOUT_MS);
  manager.setMuted(false);
  QTRY_COMPARE_WITH_TIMEOUT(manager.playedGain(), 1.0, FADE_TIMEOUT_MS);
  manager.setMuted(true);
  QTRY_COMPARE_WITH_TIMEOUT(manager.playedGain(), 0.0, FADE_TIMEOUT_MS);
}

void TestMappingManager::blackOutKeepsTheGeneralOpacity()
{
  const double FORTY_PERCENT = 0.4;
  const int FADE_TIMEOUT_MS = 2000;
  MappingManager manager;
  QCOMPARE(manager.outputOpacity(), 1.0);
  QCOMPARE(manager.opacity(), 1.0);
  QSignalSpy opacityChanged(&manager, &MappingManager::outputOpacityChanged);
  manager.setOutputOpacity(FORTY_PERCENT);
  QCOMPARE(manager.outputOpacity(), FORTY_PERCENT);
  QCOMPARE(opacityChanged.count(), 1);
  // The output follows by a fade, not at once.
  QCOMPARE(manager.playedOpacity(), 1.0);
  QTRY_COMPARE_WITH_TIMEOUT(manager.playedOpacity(), FORTY_PERCENT, FADE_TIMEOUT_MS);

  // Blacked out, the output goes to black; the general opacity does not change, and the output
  // comes back to it.
  QSignalSpy hiddenChanged(&manager, &MappingManager::outputHiddenChanged);
  manager.setOutputHidden(true);
  QCOMPARE(hiddenChanged.count(), 1);
  QCOMPARE(manager.opacity(), 0.0);
  QCOMPARE(manager.outputOpacity(), FORTY_PERCENT);
  QTRY_COMPARE_WITH_TIMEOUT(manager.playedOpacity(), 0.0, FADE_TIMEOUT_MS);
  manager.setOutputHidden(false);
  QTRY_COMPARE_WITH_TIMEOUT(manager.playedOpacity(), FORTY_PERCENT, FADE_TIMEOUT_MS);

  // Kept within 0 and 1.
  manager.setOutputOpacity(-1.0);
  QCOMPARE(manager.outputOpacity(), 0.0);
  manager.setOutputOpacity(2.0);
  QCOMPARE(manager.outputOpacity(), 1.0);
}

void TestMappingManager::linkedLevelsKeepTheirProportion()
{
  // The other level moves in proportion to the levels when they were linked, within 0 and 1.
  QCOMPARE(MappingManager::linkedLevel(0.5, 1.0, 0.8), 0.4);
  QCOMPARE(MappingManager::linkedLevel(0.0, 0.8, 0.5), 0.0);
  QCOMPARE(MappingManager::linkedLevel(1.0, 0.5, 0.8), 1.0);
  // Nothing to keep the proportion of: the other follows.
  QCOMPARE(MappingManager::linkedLevel(0.3, 0.0, 0.7), 0.3);

  // Linked at 100 % of image and 50 % of sound, the image leads: the two reach 0 together,
  // and come back to their own levels.
  MappingManager manager;
  manager.setVolume(0.5);
  manager.setLevelsLinked(true);
  QVERIFY(manager.areLevelsLinked());
  manager.setOutputOpacity(0.5);
  QCOMPARE(manager.volume(), 0.25);
  manager.setOutputOpacity(0.0);
  QCOMPARE(manager.volume(), 0.0);
  manager.setOutputOpacity(1.0);
  QCOMPARE(manager.volume(), 0.5);

  // The sound moves alone; the image then leads it from its new level.
  manager.setVolume(0.8);
  QCOMPARE(manager.outputOpacity(), 1.0);
  manager.setOutputOpacity(0.5);
  QCOMPARE(manager.volume(), 0.4);

  // The image alone (Shift) leaves the sound, then leads it from the new proportion.
  manager.setOutputOpacityAlone(1.0);
  QCOMPARE(manager.volume(), 0.4);
  manager.setOutputOpacity(0.5);
  QCOMPARE(manager.volume(), 0.2);

  // Linked, the eye silences the sound too, without muting it: the sound comes back with the
  // image. A mute of its own stays when the image comes back.
  manager.setOutputHidden(true);
  QVERIFY(!manager.isMuted());
  QCOMPARE(manager.gain(), 0.0);
  manager.setOutputHidden(false);
  QVERIFY(manager.gain() > 0.0);
  manager.setMuted(true);
  manager.setOutputHidden(true);
  manager.setOutputHidden(false);
  QVERIFY(manager.isMuted());
  QCOMPARE(manager.gain(), 0.0);
  manager.setMuted(false);

  // Unlinked, each moves alone, and the eye leaves the sound.
  manager.setLevelsLinked(false);
  manager.setOutputOpacity(0.2);
  QCOMPARE(manager.volume(), 0.2);
  manager.setOutputHidden(true);
  QVERIFY(manager.gain() > 0.0);
  manager.setOutputHidden(false);

  // A new project starts unlinked, at full levels.
  manager.clearAll();
  QVERIFY(!manager.areLevelsLinked());
  QCOMPARE(manager.outputOpacity(), 1.0);
  QCOMPARE(manager.volume(), 1.0);
}

void TestMappingManager::geometryGateByModeLockAndOrigin_data()
{
  QTest::addColumn<bool>("performance");
  QTest::addColumn<bool>("locked");
  QTest::addColumn<int>("origin");
  QTest::addColumn<bool>("allowed");

  const QList<QPair<const char*, MappingManager::ChangeOrigin>> origins = {
    { "interface", MappingManager::ChangeOrigin::Interface },
    { "link",      MappingManager::ChangeOrigin::Link },
    { "osc",       MappingManager::ChangeOrigin::Osc },
    { "mcp",       MappingManager::ChangeOrigin::Mcp },
  };
  for (const auto& origin : origins)
  {
    const bool remote = origin.second == MappingManager::ChangeOrigin::Osc
                     || origin.second == MappingManager::ChangeOrigin::Mcp;
    for (bool performance : { false, true })
      for (bool locked : { false, true })
        QTest::addRow("%s, %s, %s", origin.first, performance ? "performance" : "edit", locked ? "locked" : "free")
            << performance << locked << int(origin.second) << (remote || (!performance && !locked));
  }
}

void TestMappingManager::geometryGateByModeLockAndOrigin()
{
  QFETCH(bool, performance);
  QFETCH(bool, locked);
  QFETCH(int, origin);
  QFETCH(bool, allowed);

  MappingManager manager;
  Source::ptr red = makeColor("red");
  manager.addSource(red);
  Layer::ptr layer = makeColorLayer(red, "wall");
  manager.addLayer(layer);
  manager.setPerformanceMode(performance);
  layer->setLocked(locked);

  const auto from = MappingManager::ChangeOrigin(origin);
  QCOMPARE(manager.canChangeGeometry(layer.data(), from), allowed);
  QCOMPARE(manager.canChangeGeometry(layer->getShape().data(), from), allowed);
  QCOMPARE(manager.canChangeGeometry(layer->getInputShape().data(), from), allowed);
}

void TestMappingManager::linksDoNotMoveLockedShapes()
{
  // A key or a MIDI knob linked to a vertex moves it in edit mode only, and only while its
  // layer is not locked; the links to anything else still act.
  MappingManager manager;
  Source::ptr red = makeColor("red");
  manager.addSource(red);
  // Large enough for a step of a pixel to keep it a quad.
  MShape::ptr quad(new Quad(QPointF(0, 0), QPointF(100, 0), QPointF(100, 100), QPointF(0, 100)));
  Layer::ptr layer(new TextureLayer(red, quad, MShape::ptr(quad->clone())));
  manager.addLayer(layer);

  const LinkTarget vertexX = LinkTarget::of(LinkTarget::LayerElement, layer->getId(),
                                            "output/vertices/0", LinkTarget::XCoordinate);
  const LinkTarget visible = LinkTarget::of(LinkTarget::LayerElement, layer->getId(), "visible");
  const LinkTarget vertex = LinkTarget::of(LinkTarget::LayerElement, layer->getId(), "output/vertices/0");
  QVERIFY(manager.linkTargetSetting(vertexX));
  QVERIFY(manager.linkTargetSetting(vertex)->info().isGeometry());
  QVERIFY(!manager.linkTargetSetting(visible)->info().isGeometry());

  MidiMessage knob;
  knob.kind = MidiMessage::ControlChange;
  knob.channel = MidiMessage::FIRST_CHANNEL;
  knob.number = 21;
  knob.value = 70;

  auto moveByKey = [&]() {
    return applyLinkAction(manager.linkWritableSetting(vertexX), LinkAction::StepUp, LinkTarget::XCoordinate);
  };
  auto moveByKnob = [&]() {
    return applyMidiLink(manager.linkWritableSetting(vertexX), LinkAction::Relative, knob,
                         LinkTarget::XCoordinate, 64);
  };
  const QPointF start = layer->getShape()->getVertex(0);

  // Edit mode, not locked: both move it.
  QVERIFY(moveByKey());
  QVERIFY(moveByKnob());
  QVERIFY(layer->getShape()->getVertex(0).x() > start.x());

  // Performance mode: neither moves it; the eye still answers.
  const QPointF moved = layer->getShape()->getVertex(0);
  manager.setPerformanceMode(true);
  QVERIFY(!manager.linkWritableSetting(vertexX));
  QVERIFY(!moveByKey());
  QVERIFY(!moveByKnob());
  QCOMPARE(layer->getShape()->getVertex(0), moved);
  QVERIFY(applyLinkAction(manager.linkWritableSetting(visible), LinkAction::Toggle));
  QVERIFY(!layer->isVisible());

  // A link to the performance mode, a setting of the project, switches it back.
  const LinkTarget mode = LinkTarget::of(LinkTarget::ProjectElement, NULL_UID, "performance");
  QVERIFY(applyLinkAction(manager.linkWritableSetting(mode), LinkAction::Toggle));
  QVERIFY(!manager.isPerformanceMode());

  // Edit mode, locked layer: still blocked.
  layer->setLocked(true);
  QVERIFY(!moveByKey());
  QVERIFY(!moveByKnob());
  QCOMPARE(layer->getShape()->getVertex(0), moved);

  // OSC and MCP do not go through links: the setting itself still takes the value.
  QVERIFY(manager.linkTargetSetting(vertexX)->setValue(QPointF(5, 5)));
  QCOMPARE(layer->getShape()->getVertex(0), QPointF(5, 5));
}

void TestMappingManager::duplicateKeepsTheBlendMode()
{
  // As Duplicate Layer does: the copy mixes with what is under it as the original does.
  Layer::ptr layer = makeColorLayer(makeColor("Couleur"), "Façade");
  layer->setBlendMode(BlendMode::Overlay);
  QScopedPointer<Layer> copy(layer->clone());
  QCOMPARE(copy->getBlendMode(), BlendMode::Overlay);
}
