/*
 * TestLayerTree.cpp
 *
 * Unit tests for src/gui/LayerTreeModel and the list of sources, which are trees.
 *
 * (c) 2026 Alexandre Quessy
 * (c) 2026 Sofian Audry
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
#include "MappingManager.h"
#include "LearnMode.h"
#include "Shapes.h"
#include "SourceItemDelegate.h"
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
    QObject::connect(&model, &LayerTreeModel::layerMoveRequested, &manager, &MappingManager::moveLayer);
    QObject::connect(&manager, &MappingManager::layerMoved, &model, [this](uid, int from, int to) {
      model.moveItem(from, to);
    });
    for (const QString& name : { QString("Layer 1"), QString("Layer 2"), QString("Layer 3") }) {
      Layer::ptr layer = makeLayer(name);
      manager.addSource(layer->getSource());
      manager.addLayer(layer);
      layers << layer;
      model.addItem(layer, QIcon(), name);
      model.updateModel();
    }
  }
  uid id(int i) const { return layers.at(i)->getId(); }

  MappingManager manager;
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

void TestLayerTree::layerSwitchRolesAreIndependent()
{
  ThreeLayers t;
  const QModelIndex layer = t.model.index(0, MM::HideColumn);
  QVERIFY(t.model.setData(layer, true, LayerTreeModel::SoloRole));
  QVERIFY(layer.data(LayerTreeModel::SoloRole).toBool());
  QVERIFY(!layer.data(LayerTreeModel::LockedRole).toBool());
  QVERIFY(t.model.setData(layer, true, LayerTreeModel::LockedRole));
  QVERIFY(t.model.setData(layer, false, LayerTreeModel::SoloRole));
  QVERIFY(layer.data(LayerTreeModel::LockedRole).toBool());
  QVERIFY(layer.data(Qt::CheckStateRole).toBool());
  QVERIFY(!layer.data(Qt::AccessibleTextRole).isValid());
  QVERIFY(!layer.data(Qt::AccessibleDescriptionRole).isValid());
}

void TestLayerTree::dragChangesOrder()
{
  ThreeLayers t;
  QSignalSpy moved(&t.model, &QAbstractItemModel::rowsMoved);
  QSignalSpy reset(&t.model, &QAbstractItemModel::modelReset);
  QItemSelectionModel selection(&t.model);
  selection.setCurrentIndex(t.model.index(2, 0), QItemSelectionModel::ClearAndSelect);
  // Drag the bottom layer to the top of the list.
  QVERIFY(dragLayer(t.model, 2, 0));
  QCOMPARE(layerNames(t.model), QStringList({ "Layer 1", "Layer 3", "Layer 2" }));
  QCOMPARE(moved.count(), 1);
  QCOMPARE(reset.count(), 0);
  QCOMPARE(selection.currentIndex().row(), 0);
  QCOMPARE(t.model.layerIdOf(selection.currentIndex()), t.id(0));
  QCOMPARE(t.manager.getLayerIndex(t.id(0)), 0);
  QVERIFY(dragLayer(t.model, 0, t.model.rowCount()));
  QCOMPARE(t.manager.getLayerIndex(t.id(0)), 2);
  QCOMPARE(layerNames(t.model), QStringList({ "Layer 3", "Layer 2", "Layer 1" }));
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
  QVERIFY(!child.data(LayerTreeModel::SoloRole).isValid());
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

namespace {

/// Room left beside the columns of a test view, in pixels.
const int VIEW_MARGIN = 40;

/// Height of a test view, in pixels: enough for three layers and a row under one.
const int VIEW_HEIGHT = 300;

/// Shows a model in a tree view with the columns of the list of layers, all rows open.
struct LayerView {
  explicit LayerView(LayerTreeModel& model)
  {
    view.setModel(&model);
    view.setItemDelegate(&delegate);
    // As in the main window: the eye keeps its column, the name is indented.
    view.setTreePosition(MM::IconAndNameColum);
    view.header()->hide();
    view.header()->setStretchLastSection(false);
    view.header()->resizeSection(MM::HideColumn, MM::MAPPING_LIST_HIDE_COLUMN);
    view.header()->resizeSection(MM::IconAndNameColum, MM::MAPPING_LIST_NAME_COLUMN);
    view.header()->resizeSection(MM::GroupButtonColum, MM::MAPPING_LIST_BUTTONS_COLUMN);
    view.expandAll();
    // Wide enough for the three columns, so that every button can be clicked.
    view.resize(MM::MAPPING_LIST_HIDE_COLUMN + MM::MAPPING_LIST_NAME_COLUMN
                + MM::MAPPING_LIST_BUTTONS_COLUMN + VIEW_MARGIN, VIEW_HEIGHT);
    view.show();
  }

  /// Clicks a button of the row of an index.
  void click(LayerRowButton button, const QModelIndex& rowIndex)
  {
    const QModelIndex cell = rowIndex.siblingAtColumn(layerRowButtonColumn(button));
    QTest::mouseClick(view.viewport(), Qt::LeftButton, Qt::NoModifier,
                      layerRowButtonRect(button, view.visualRect(cell)).center());
  }

  LayerItemDelegate delegate;
  QTreeView view;
};

/// The switch setting of the effect row of the tests.
const char* const EFFECT_SWITCH = "effect/42/enabled";

}

void TestLayerTree::delegateIgnoresButtonsOnChildRows()
{
  ThreeLayers t;
  t.model.setChildRows(t.id(2), { { 42, QIcon(), "Color Adjustment" } });
  LayerView v(t.model);
  QVERIFY(QTest::qWaitForWindowExposed(&v.view));
  QSignalSpy removed(&v.delegate, &LayerItemDelegate::itemRemoved);
  QSignalSpy childRemoved(&v.delegate, &LayerItemDelegate::childRemoved);
  QSignalSpy duplicated(&v.delegate, &LayerItemDelegate::itemDuplicated);

  // A row without a switch setting has no buttons.
  const QModelIndex layer = t.model.index(0, 0);
  const QModelIndex child = t.model.index(0, 0, layer);
  v.click(LayerRowButton::Delete, child);
  v.click(LayerRowButton::Duplicate, child);
  QCOMPARE(removed.count(), 0);
  QCOMPARE(childRemoved.count(), 0);
  QCOMPARE(duplicated.count(), 0);

  // While learning, a click where the eye would be chooses nothing.
  LearnMode learn;
  learn.makeCurrent();
  learn.start();
  v.click(LayerRowButton::Hide, child);
  QVERIFY(!learn.hasTarget());

  // The buttons of the layer itself still work.
  learn.stop();
  v.click(LayerRowButton::Duplicate, layer);
  QCOMPARE(duplicated.count(), 1);
  QCOMPARE(duplicated.at(0).at(0).toInt(), t.id(2));
}


void TestLayerTree::childSwitchIsInTheEyeColumn()
{
  ThreeLayers t;
  t.model.setChildRows(t.id(1), { { 42, QIcon(), "Color Adjustment", false, EFFECT_SWITCH },
                                  { 43, QIcon(), "No switch" } });
  const QModelIndex layer = t.model.index(1, 0);
  const QModelIndex eye = t.model.index(0, MM::HideColumn, layer);
  QCOMPARE(eye.data(Qt::CheckStateRole).toInt(), int(Qt::Unchecked));
  QCOMPARE(eye.data(LayerTreeModel::SwitchSettingRole).toString(), QString(EFFECT_SWITCH));
  QCOMPARE(eye.data(LayerTreeModel::LayerIdRole).toInt(), t.id(1));
  QCOMPARE(eye.data(Qt::UserRole).toInt(), 42);

  // A row without a switch setting has no switch.
  const QModelIndex other = t.model.index(1, MM::HideColumn, layer);
  QVERIFY(!other.data(Qt::CheckStateRole).isValid());
  QVERIFY(other.data(LayerTreeModel::SwitchSettingRole).toString().isEmpty());

  // A layer row gives its own id as its layer.
  QCOMPARE(layer.data(LayerTreeModel::LayerIdRole).toInt(), t.id(1));
}

void TestLayerTree::togglingChildSwitchEmitsWithoutChangingTheRow()
{
  ThreeLayers t;
  t.model.setChildRows(t.id(1), { { 42, QIcon(), "Color Adjustment", false, EFFECT_SWITCH } });
  const QModelIndex eye = t.model.index(0, MM::HideColumn, t.model.index(1, 0));
  QSignalSpy toggled(&t.model, &LayerTreeModel::childSwitchToggled);
  QSignalSpy changed(&t.model, &QAbstractItemModel::dataChanged);
  QVERIFY(t.model.setData(eye, true, Qt::CheckStateRole));
  QCOMPARE(toggled.count(), 1);
  QCOMPARE(toggled.at(0).at(0).toInt(), t.id(1));
  QCOMPARE(toggled.at(0).at(1).toInt(), 42);
  QCOMPARE(toggled.at(0).at(2).toBool(), true);

  // The row shows the setting, which setChildRows() gives back once it has changed.
  QCOMPARE(changed.count(), 0);
  QCOMPARE(eye.data(Qt::CheckStateRole).toInt(), int(Qt::Unchecked));
}

void TestLayerTree::delegateClicksOnChildButtons()
{
  ThreeLayers t;
  t.model.setChildRows(t.id(2), { { 42, QIcon(), "Color Adjustment", true, EFFECT_SWITCH } });
  LayerView v(t.model);
  QVERIFY(QTest::qWaitForWindowExposed(&v.view));
  QSignalSpy toggled(&t.model, &LayerTreeModel::childSwitchToggled);
  QSignalSpy childRemoved(&v.delegate, &LayerItemDelegate::childRemoved);
  QSignalSpy removed(&v.delegate, &LayerItemDelegate::itemRemoved);
  QSignalSpy duplicated(&v.delegate, &LayerItemDelegate::itemDuplicated);
  const QModelIndex child = t.model.index(0, 0, t.model.index(0, 0));

  // The eye switches the effect; the cross removes it.
  v.click(LayerRowButton::Hide, child);
  QCOMPARE(toggled.count(), 1);
  QCOMPARE(toggled.at(0).at(2).toBool(), false);
  v.click(LayerRowButton::Delete, child);
  QCOMPARE(childRemoved.count(), 1);
  QCOMPARE(childRemoved.at(0).at(0).toInt(), t.id(2));
  QCOMPARE(childRemoved.at(0).at(1).toInt(), 42);
  QCOMPARE(removed.count(), 0);

  // Solo, lock and duplicate are shown, greyed: they come with several effects.
  v.click(LayerRowButton::Solo, child);
  v.click(LayerRowButton::Lock, child);
  v.click(LayerRowButton::Duplicate, child);
  QCOMPARE(toggled.count(), 1);
  QCOMPARE(duplicated.count(), 0);

  // While learning, the eye chooses the setting of the effect, on its layer.
  LearnMode learn;
  learn.makeCurrent();
  learn.start();
  v.click(LayerRowButton::Hide, child);
  QVERIFY(learn.target() == LinkTarget::of(LinkTarget::LayerElement, t.id(2), EFFECT_SWITCH));
  QCOMPARE(toggled.count(), 1);
  learn.stop();
}

void TestLayerTree::sameChildRowsAreUpdatedInPlace()
{
  // Switching an effect gives the same rows with another value: the row stays, and so does
  // its selection.
  ThreeLayers t;
  t.model.setChildRows(t.id(1), { { 42, QIcon(), "Color Adjustment", true, EFFECT_SWITCH } });
  QSignalSpy removed(&t.model, &QAbstractItemModel::rowsRemoved);
  QSignalSpy inserted(&t.model, &QAbstractItemModel::rowsInserted);
  QSignalSpy changed(&t.model, &QAbstractItemModel::dataChanged);
  t.model.setChildRows(t.id(1), { { 42, QIcon(), "Color Adjustment", false, EFFECT_SWITCH } });
  QCOMPARE(removed.count(), 0);
  QCOMPARE(inserted.count(), 0);
  QCOMPARE(changed.count(), 1);
  const QModelIndex eye = t.model.index(0, MM::HideColumn, t.model.index(1, 0));
  QCOMPARE(eye.data(Qt::CheckStateRole).toInt(), int(Qt::Unchecked));

  // Another effect makes the rows again.
  t.model.setChildRows(t.id(1), { { 43, QIcon(), "Other", true, "effect/43/enabled" } });
  QCOMPARE(removed.count(), 1);
  QCOMPARE(inserted.count(), 1);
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

void TestLayerTree::effectItemKeepsItsIds()
{
  QTreeWidget list;
  QTreeWidgetItem* source = makeSourceListItem(3, QIcon(), "Video");
  list.addTopLevelItem(source);
  QTreeWidgetItem* effect = makeEffectListItem(42, QIcon(), "Color Adjustment", false, EFFECT_SWITCH);
  source->addChild(effect);

  QVERIFY(isEffectListItem(*effect));
  QVERIFY(!isEffectListItem(*source));
  QCOMPARE(effectListItemId(*effect), 42);
  QCOMPARE(effect->text(0), QString("Color Adjustment"));
  QCOMPARE(effect->data(0, SourceEffectSwitchRole).toString(), QString(EFFECT_SWITCH));
  QCOMPARE(effect->data(0, SourceEffectEnabledRole).toBool(), false);
  // An effect stays under its source: it is not dragged, and nothing is dropped onto it.
  QVERIFY(effect->flags() & Qt::ItemIsSelectable);
  QVERIFY(!(effect->flags() & Qt::ItemIsDragEnabled));
  QVERIFY(!(effect->flags() & Qt::ItemIsDropEnabled));
  // Its switch is painted by the delegate, not as a check box.
  QVERIFY(!effect->data(0, Qt::CheckStateRole).isValid());
}

void TestLayerTree::sourceDelegateClicksOnEffectButtons()
{
  QTreeWidget list;
  list.header()->hide();
  SourceItemDelegate delegate;
  list.setItemDelegate(&delegate);
  QTreeWidgetItem* source = makeSourceListItem(3, QIcon(), "Video");
  list.addTopLevelItem(source);
  QTreeWidgetItem* effect = makeEffectListItem(42, QIcon(), "Color Adjustment", true, EFFECT_SWITCH);
  source->addChild(effect);
  list.expandAll();
  list.resize(MM::MAPPING_LIST_HIDE_COLUMN + MM::MAPPING_LIST_NAME_COLUMN
              + MM::MAPPING_LIST_BUTTONS_COLUMN + VIEW_MARGIN, VIEW_HEIGHT);
  list.show();
  QVERIFY(QTest::qWaitForWindowExposed(&list));
  QSignalSpy toggled(&delegate, &SourceItemDelegate::effectSwitchToggled);
  QSignalSpy removed(&delegate, &SourceItemDelegate::effectRemoved);
  const QRect cell = list.visualItemRect(effect);
  auto click = [&](SourceEffectButton button, const QRect& row) {
    QTest::mouseClick(list.viewport(), Qt::LeftButton, Qt::NoModifier, sourceEffectButtonRect(button, row).center());
  };

  click(SourceEffectButton::Switch, cell);
  QCOMPARE(toggled.count(), 1);
  QCOMPARE(toggled.at(0).at(0).toInt(), 3);
  QCOMPARE(toggled.at(0).at(1).toInt(), 42);
  QCOMPARE(toggled.at(0).at(2).toBool(), false);
  click(SourceEffectButton::Remove, cell);
  QCOMPARE(removed.count(), 1);
  QCOMPARE(removed.at(0).at(0).toInt(), 3);
  QCOMPARE(removed.at(0).at(1).toInt(), 42);

  // The row of the source has no buttons.
  click(SourceEffectButton::Remove, list.visualItemRect(source));
  QCOMPARE(removed.count(), 1);

  // While learning, the eye chooses the setting of the effect, on its source.
  LearnMode learn;
  learn.makeCurrent();
  learn.start();
  click(SourceEffectButton::Switch, cell);
  QVERIFY(learn.target() == LinkTarget::of(LinkTarget::SourceElement, 3, EFFECT_SWITCH));
  QCOMPARE(toggled.count(), 1);
  learn.stop();
}
