/*
 * TestLayerTree.cpp
 *
 * Unit tests for src/gui/LayerTreeModel and the list of sources, which are trees.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "TestLayerTree.h"

#include <QAbstractItemModelTester>
#include <QHeaderView>
#include <QSignalSpy>
#include <QTreeView>
#include <QTreeWidget>

#include "Generators.h"
#include "LayerItemDelegate.h"
#include "LayerTreeModel.h"
#include "LearnMode.h"
#include "Shapes.h"
#include "SourceListItem.h"

using namespace mmp;

namespace {

Layer::ptr makeLayer(const QString& name)
{
  Source::ptr color(new ColorGenerator());
  MShape::ptr quad(new Quad(QPointF(0, 0), QPointF(1, 0), QPointF(1, 1), QPointF(0, 1)));
  MShape::ptr inputQuad(quad->clone());
  Layer::ptr layer(new TextureLayer(color, quad, inputQuad));
  layer->setName(name);
  return layer;
}

/// The names of the layers, from the top of the list.
QStringList layerNames(const LayerTreeModel& model)
{
  QStringList names;
  for (int row = 0; row < model.rowCount(); ++row)
    names << model.index(row, MM::IconAndNameColum).data(Qt::DisplayRole).toString();
  return names;
}

/// A model of three layers, added like the main window does: the last added is at the top.
struct ThreeLayers {
  ThreeLayers()
    : tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest)
  {
    for (const QString& name : { QString("Layer 1"), QString("Layer 2"), QString("Layer 3") }) {
      Layer::ptr layer = makeLayer(name);
      layers << layer;
      model.addItem(layer, QIcon(), name);
      model.updateModel();
    }
  }
  uid id(int i) const { return layers.at(i)->getId(); }

  LayerTreeModel model;
  QAbstractItemModelTester tester;
  QList<Layer::ptr> layers;
};

/// Moves a layer by drag and drop, onto a row (parent invalid) or onto a layer.
bool dragLayer(LayerTreeModel& model, int fromRow, int toRow, const QModelIndex& onto = QModelIndex())
{
  QMimeData* data = model.mimeData({ model.index(fromRow, MM::HideColumn) });
  const bool dropped = model.dropMimeData(data, Qt::MoveAction, onto.isValid() ? -1 : toRow, -1, onto);
  delete data;
  return dropped;
}

} // namespace

void TestLayerTree::rowsFollowStackOrder()
{
  ThreeLayers t;
  QCOMPARE(layerNames(t.model), QStringList({ "Layer 3", "Layer 2", "Layer 1" }));
  QCOMPARE(t.model.rowKind(t.model.index(0, 0)), LayerTreeModel::RowKind::Layer);
  QCOMPARE(t.model.rowId(t.model.index(0, 0)), t.id(2));
  QCOMPARE(t.model.getItemRowFromId(t.id(0)), 2);
  QVERIFY(!t.model.hasChildRows());
}

void TestLayerTree::dragChangesOrder()
{
  ThreeLayers t;
  QSignalSpy moved(&t.model, &QAbstractItemModel::rowsMoved);
  // Drag the bottom layer to the top of the list.
  QVERIFY(dragLayer(t.model, 2, 0));
  QCOMPARE(layerNames(t.model), QStringList({ "Layer 1", "Layer 3", "Layer 2" }));
  QCOMPARE(moved.count(), 1);
}

void TestLayerTree::dropOnLayerMovesToItsRow()
{
  ThreeLayers t;
  // Dropped onto a layer, not between two, a layer takes its row, as with the old table.
  QVERIFY(dragLayer(t.model, 0, -1, t.model.index(2, MM::IconAndNameColum)));
  QCOMPARE(layerNames(t.model), QStringList({ "Layer 2", "Layer 1", "Layer 3" }));
  QCOMPARE(t.model.rowCount(t.model.index(0, 0)), 0);
}

void TestLayerTree::childRowIsUnderItsLayer()
{
  ThreeLayers t;
  t.model.setChildRows(t.id(1), { { 42, QIcon(), "Color Adjustment" } });

  QVERIFY(t.model.hasChildRows());
  QCOMPARE(t.model.rowCount(), 3);
  const QModelIndex layer = t.model.index(1, 0);
  QCOMPARE(t.model.rowCount(layer), 1);
  const QModelIndex child = t.model.index(0, MM::IconAndNameColum, layer);
  QCOMPARE(child.data(Qt::DisplayRole).toString(), QString("Color Adjustment"));
  QCOMPARE(t.model.rowKind(child), LayerTreeModel::RowKind::Child);
  QCOMPARE(t.model.rowId(child), 42);
  QCOMPARE(t.model.parent(child), t.model.index(1, 0));
  // The other layers have no row under them.
  QCOMPARE(t.model.rowCount(t.model.index(0, 0)), 0);
  QCOMPARE(t.model.rowCount(t.model.index(2, 0)), 0);
}

void TestLayerTree::childRowFollowsMovedLayer()
{
  ThreeLayers t;
  t.model.setChildRows(t.id(0), { { 7, QIcon(), "Blur" }, { 8, QIcon(), "Mask" } });
  QPersistentModelIndex child = t.model.index(1, MM::IconAndNameColum, t.model.index(2, 0));

  // Drag "Layer 1", at the bottom, to the top.
  QVERIFY(dragLayer(t.model, 2, 0));
  QCOMPARE(layerNames(t.model), QStringList({ "Layer 1", "Layer 3", "Layer 2" }));
  const QModelIndex layer = t.model.index(0, 0);
  QCOMPARE(t.model.rowCount(layer), 2);
  QCOMPARE(t.model.index(1, MM::IconAndNameColum, layer).data().toString(), QString("Mask"));
  QVERIFY(child.isValid());
  QCOMPARE(child.parent(), layer);
  QCOMPARE(t.model.layerIdOf(child), t.id(0));

  // The same, with the function the main window calls for the commands Raise and Lower.
  t.model.moveItem(0, 2);
  QCOMPARE(t.model.rowCount(t.model.index(2, 0)), 2);
  QCOMPARE(t.model.rowCount(t.model.index(0, 0)), 0);
}

void TestLayerTree::removingLayerRemovesChildren()
{
  ThreeLayers t;
  t.model.setChildRows(t.id(1), { { 42, QIcon(), "Color Adjustment" } });
  t.model.removeItem(t.model.getItemRowFromId(t.id(1)));
  QCOMPARE(layerNames(t.model), QStringList({ "Layer 3", "Layer 1" }));
  QVERIFY(!t.model.hasChildRows());
  QVERIFY(t.model.childRows(t.id(1)).isEmpty());

  // Rows attached to an unknown layer are not kept.
  t.model.setChildRows(t.id(1), { { 42, QIcon(), "Color Adjustment" } });
  QVERIFY(!t.model.hasChildRows());

  // An empty list removes the rows of a layer.
  t.model.setChildRows(t.id(0), { { 1, QIcon(), "Blur" } });
  QVERIFY(t.model.hasChildRows());
  t.model.setChildRows(t.id(0), {});
  QVERIFY(!t.model.hasChildRows());
}

void TestLayerTree::childRowsSurviveReset()
{
  ThreeLayers t;
  t.model.setChildRows(t.id(2), { { 42, QIcon(), "Color Adjustment" } });
  // The main window resets the model after every change of a layer.
  t.model.updateModel();
  QCOMPARE(t.model.rowCount(t.model.index(0, 0)), 1);
  // Adding a layer keeps the rows of the others.
  Layer::ptr layer = makeLayer("Layer 4");
  t.layers << layer;
  t.model.addItem(layer, QIcon(), "Layer 4");
  QCOMPARE(t.model.rowCount(t.model.index(1, 0)), 1);
}

void TestLayerTree::layerIdOfChildIsItsLayer()
{
  ThreeLayers t;
  t.model.setChildRows(t.id(1), { { 42, QIcon(), "Color Adjustment" } });
  const QModelIndex layer = t.model.index(1, MM::IconAndNameColum);
  const QModelIndex child = t.model.index(0, MM::HideColumn, t.model.index(1, 0));
  QCOMPARE(t.model.layerIdOf(layer), t.id(1));
  QCOMPARE(t.model.layerIdOf(child), t.id(1));
  QCOMPARE(t.model.getItemId(child), t.id(1));
  QCOMPARE(t.model.getItemId(layer), t.id(1));
  // A child row is not a layer: it has no eye, no solo and no lock.
  QVERIFY(!child.data(Qt::CheckStateRole).isValid());
  QVERIFY(!child.data(Qt::CheckStateRole + 1).isValid());
}

void TestLayerTree::childRowsAreNotEditable()
{
  ThreeLayers t;
  t.model.setChildRows(t.id(1), { { 42, QIcon(), "Color Adjustment" } });
  const QModelIndex child = t.model.index(0, MM::IconAndNameColum, t.model.index(1, 0));
  QSignalSpy changed(&t.model, &QAbstractItemModel::dataChanged);
  QVERIFY(!t.model.setData(child, "Other", Qt::EditRole));
  QVERIFY(!t.model.setData(child, false, Qt::CheckStateRole));
  QCOMPARE(changed.count(), 0);
  QVERIFY(!(t.model.flags(child) & Qt::ItemIsEditable));
  QVERIFY(!(t.model.flags(child) & Qt::ItemIsDropEnabled));
  QVERIFY(t.model.flags(child) & Qt::ItemIsSelectable);
}

void TestLayerTree::delegateIgnoresButtonsOnChildRows()
{
  ThreeLayers t;
  t.model.setChildRows(t.id(2), { { 42, QIcon(), "Color Adjustment" } });

  LayerItemDelegate delegate;
  QSignalSpy removed(&delegate, &LayerItemDelegate::itemRemoved);
  QSignalSpy duplicated(&delegate, &LayerItemDelegate::itemDuplicated);
  QTreeView view;
  view.setModel(&t.model);
  view.setItemDelegate(&delegate);
  view.header()->hide();
  view.header()->setStretchLastSection(false);
  view.header()->resizeSection(MM::HideColumn, MM::MAPPING_LIST_HIDE_COLUMN);
  view.header()->resizeSection(MM::IconAndNameColum, MM::MAPPING_LIST_NAME_COLUMN);
  view.header()->resizeSection(MM::GroupButtonColum, MM::MAPPING_LIST_BUTTONS_COLUMN);
  view.expandAll();
  view.show();
  QVERIFY(QTest::qWaitForWindowExposed(&view));

  const QModelIndex layer = t.model.index(0, 0);
  const QModelIndex childButtons = t.model.index(0, MM::GroupButtonColum, layer);
  QVERIFY(view.visualRect(childButtons).isValid());
  QTest::mouseClick(view.viewport(), Qt::LeftButton, Qt::NoModifier,
                    layerRowButtonRect(LayerRowButton::Delete, view.visualRect(childButtons)).center());
  QTest::mouseClick(view.viewport(), Qt::LeftButton, Qt::NoModifier,
                    layerRowButtonRect(LayerRowButton::Duplicate, view.visualRect(childButtons)).center());
  QCOMPARE(removed.count(), 0);
  QCOMPARE(duplicated.count(), 0);

  // While learning, a click where the eye would be chooses nothing.
  LearnMode learn;
  learn.makeCurrent();
  learn.start();
  const QModelIndex childEye = t.model.index(0, MM::HideColumn, layer);
  QTest::mouseClick(view.viewport(), Qt::LeftButton, Qt::NoModifier,
                    layerRowButtonRect(LayerRowButton::Hide, view.visualRect(childEye)).center());
  QVERIFY(!learn.hasTarget());

  // The buttons of the layer itself still work.
  const QModelIndex layerButtons = t.model.index(0, MM::GroupButtonColum);
  learn.stop();
  QTest::mouseClick(view.viewport(), Qt::LeftButton, Qt::NoModifier,
                    layerRowButtonRect(LayerRowButton::Duplicate, view.visualRect(layerButtons)).center());
  QCOMPARE(duplicated.count(), 1);
  QCOMPARE(duplicated.at(0).at(0).toInt(), t.id(2));
}

void TestLayerTree::sourceItemsRefuseDropsOnThem()
{
  QTreeWidget list;
  list.setDragDropMode(QAbstractItemView::InternalMove);
  QTreeWidgetItem* first = makeSourceListItem(3, QIcon(), "Video");
  QTreeWidgetItem* second = makeSourceListItem(5, QIcon(), "Color");
  list.addTopLevelItem(first);
  list.addTopLevelItem(second);

  QCOMPARE(sourceListItemId(*first), 3);
  QCOMPARE(first->text(0), QString("Video"));
  QCOMPARE(first->toolTip(0), QString("ID: 3"));
  // A source can be dragged between two others, never onto one.
  QVERIFY(first->flags() & Qt::ItemIsDragEnabled);
  QVERIFY(first->flags() & Qt::ItemIsSelectable);
  QVERIFY(!(first->flags() & Qt::ItemIsDropEnabled));
  QVERIFY(!(list.model()->flags(list.model()->index(0, 0)) & Qt::ItemIsDropEnabled));
  // Between two sources, the list itself takes the drop.
  QVERIFY(list.model()->flags(QModelIndex()) & Qt::ItemIsDropEnabled);
}
