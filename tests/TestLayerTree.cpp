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
#include <QApplication>
#include <QMenu>
#include <QTimer>
#include <memory>
#include <QHeaderView>
#include <QApplication>
#include <QLineEdit>
#include <QMouseEvent>
#include <QSignalSpy>
#include <QStyleHints>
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
#include "SourceTreeWidget.h"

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

/// Side of the icon given to the row of an effect, in pixels.
const int EFFECT_ICON_SIDE = 16;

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

void TestLayerTree::soloOfLayerTurnsOffAtFirstClick()
{
  // As in the main window: a click writes the row to its layer, and the layer writes its
  // settings back to the row.
  ThreeLayers t;
  LayerView v(t.model);
  QVERIFY(QTest::qWaitForWindowExposed(&v.view));
  QObject::connect(&t.model, &LayerTreeModel::dataChanged, &t.model, [&t](const QModelIndex& index) {
    if (t.model.rowKind(index) != LayerTreeModel::RowKind::Layer)
      return;
    Layer::ptr layer = t.manager.getLayerById(t.model.getItemId(index));
    layer->setVisible(index.data(Qt::CheckStateRole).toBool());
    layer->setSolo(index.data(LayerTreeModel::SoloRole).toBool());
    layer->setLocked(index.data(LayerTreeModel::LockedRole).toBool());
    t.model.updateModel();
  });
  const QModelIndex row = t.model.index(1, MM::HideColumn);
  const Layer::ptr layer = t.manager.getLayerById(t.model.getItemId(row));

  v.click(LayerRowButton::Solo, row);
  QVERIFY(layer->isSolo());
  QTest::qWait(QGuiApplication::styleHints()->mouseDoubleClickInterval() + 50);
  v.click(LayerRowButton::Solo, t.model.index(1, MM::HideColumn));
  QVERIFY(!layer->isSolo());

  // Two quick clicks come to a widget as a press, a release, then a double click without a
  // press: the double click switches it back, and does not open the name of the layer.
  QTest::qWait(QGuiApplication::styleHints()->mouseDoubleClickInterval() + 50);
  const QModelIndex cell = row.siblingAtColumn(layerRowButtonColumn(LayerRowButton::Solo));
  const QPoint at = layerRowButtonRect(LayerRowButton::Solo, v.view.visualRect(cell)).center();
  QTest::mouseClick(v.view.viewport(), Qt::LeftButton, Qt::NoModifier, at);
  QVERIFY(layer->isSolo());
  QMouseEvent doubleClick(QEvent::MouseButtonDblClick, at, v.view.viewport()->mapToGlobal(at),
                          Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
  QApplication::sendEvent(v.view.viewport(), &doubleClick);
  QVERIFY(!layer->isSolo());
  const QLineEdit* editor = v.view.findChild<QLineEdit*>();
  QVERIFY(!editor || !editor->isVisible());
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
  QCOMPARE(toggled.at(0).at(0).value<LinkTarget::ElementKind>(), LinkTarget::LayerElement);
  QCOMPARE(toggled.at(0).at(1).toInt(), t.id(1));
  QCOMPARE(toggled.at(0).at(2).toInt(), 42);
  QCOMPARE(toggled.at(0).at(3).toBool(), true);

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
  QCOMPARE(toggled.at(0).at(3).toBool(), false);
  v.click(LayerRowButton::Delete, child);
  QCOMPARE(childRemoved.count(), 1);
  QCOMPARE(childRemoved.at(0).at(0).value<LinkTarget::ElementKind>(), LinkTarget::LayerElement);
  QCOMPARE(childRemoved.at(0).at(1).toInt(), t.id(2));
  QCOMPARE(childRemoved.at(0).at(2).toInt(), 42);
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
  // An effect is dragged, but nothing is dropped onto it: above or below it.
  QVERIFY(effect->flags() & Qt::ItemIsSelectable);
  QVERIFY(effect->flags() & Qt::ItemIsDragEnabled);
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

namespace {

/// Id of the group of groupTwo().
const uid TOYS = 7;

/// Puts the two lowest of three layers in a group named "Toys", below the top layer, as the
/// main window does from the stack.
void groupTwo(ThreeLayers& t, bool collapsed = false)
{
  LayerTreeModel::GroupRow group;
  group.id = TOYS;
  group.label = "Toys";
  group.collapsed = collapsed;
  t.model.setGroupRow(group);
  t.model.setStack({ { NULL_UID, { t.id(2) } }, { TOYS, { t.id(1), t.id(0) } } });
}

} // namespace

void TestLayerTree::groupHoldsItsLayers()
{
  ThreeLayers t;
  groupTwo(t);
  QCOMPARE(t.model.rowCount(), 2);
  const QModelIndex group = t.model.index(1, MM::IconAndNameColum);
  QCOMPARE(t.model.rowKind(group), LayerTreeModel::RowKind::Group);
  QCOMPARE(t.model.rowId(group), TOYS);
  QCOMPARE(t.model.layerIdOf(group), NULL_UID);
  QCOMPARE(t.model.groupIdOf(group), TOYS);
  QCOMPARE(group.data(Qt::DisplayRole).toString(), QString("Toys"));
  QCOMPARE(t.model.groupIndex(TOYS, 0), group.siblingAtColumn(0));
  QCOMPARE(t.model.rowCount(group.siblingAtColumn(0)), 2);
  QVERIFY(t.model.hasChildRows());

  // A layer of the group is a row under it.
  const QModelIndex inGroup = t.model.layerIndex(t.id(0), MM::IconAndNameColum);
  QCOMPARE(inGroup.parent(), group.siblingAtColumn(0));
  QCOMPARE(inGroup.row(), 1);
  QCOMPARE(t.model.getItemRowFromId(t.id(0)), 1);
  QCOMPARE(t.model.rowKind(inGroup), LayerTreeModel::RowKind::Layer);
  QCOMPARE(t.model.layerIdOf(inGroup), t.id(0));
  QCOMPARE(t.model.groupIdOf(inGroup), TOYS);
  QCOMPARE(t.model.groupIdOf(t.model.layerIndex(t.id(2))), NULL_UID);

  // The same order again: nothing is read again, so that the selection and the folds stay.
  QSignalSpy reset(&t.model, &QAbstractItemModel::modelReset);
  t.model.setStack({ { NULL_UID, { t.id(2) } }, { TOYS, { t.id(1), t.id(0) } } });
  QCOMPARE(reset.count(), 0);

  // Taken out of the group, the layers are rows at the top again; the empty group stays.
  t.model.setStack({ { NULL_UID, { t.id(2), t.id(1), t.id(0) } }, { TOYS, {} } });
  QCOMPARE(reset.count(), 1);
  QCOMPARE(t.model.rowCount(), 4);
  QCOMPARE(layerNames(t.model), QStringList({ "Layer 3", "Layer 2", "Layer 1", "Toys" }));
  QCOMPARE(t.model.rowCount(t.model.groupIndex(TOYS, 0)), 0);
}

void TestLayerTree::foldedGroupCountsItsLayers()
{
  ThreeLayers t;
  groupTwo(t, true);
  const QModelIndex group = t.model.groupIndex(TOYS, MM::IconAndNameColum);
  QCOMPARE(group.data(Qt::DisplayRole).toString(), QString("Toys (2)"));
  QCOMPARE(group.data(Qt::EditRole).toString(), QString("Toys"));
  QVERIFY(group.data(LayerTreeModel::CollapsedRole).toBool());

  // Unfolded, as the view tells, it shows its name alone.
  QSignalSpy changed(&t.model, &QAbstractItemModel::dataChanged);
  QVERIFY(t.model.setData(group, false, LayerTreeModel::CollapsedRole));
  QCOMPARE(changed.count(), 1);
  QVERIFY(!t.model.setData(group, false, LayerTreeModel::CollapsedRole));
  QCOMPARE(changed.count(), 1);
  QCOMPARE(group.data(Qt::DisplayRole).toString(), QString("Toys"));
}

void TestLayerTree::groupRowSwitches()
{
  ThreeLayers t;
  groupTwo(t);
  const QModelIndex group = t.model.groupIndex(TOYS);
  QSignalSpy changed(&t.model, &QAbstractItemModel::dataChanged);
  QVERIFY(t.model.setData(group, false, Qt::CheckStateRole));
  QVERIFY(t.model.setData(group, true, LayerTreeModel::SoloRole));
  QVERIFY(t.model.setData(group, true, LayerTreeModel::LockedRole));
  QVERIFY(t.model.setData(group, QString("Truck"), Qt::EditRole));
  QCOMPARE(changed.count(), 4);
  // The whole row is drawn again: the eye, the name and the buttons.
  QCOMPARE(changed.at(0).at(0).value<QModelIndex>().column(), int(MM::HideColumn));
  QCOMPARE(changed.at(0).at(1).value<QModelIndex>().column(), int(MM::GroupButtonColum));

  const LayerTreeModel::GroupRow row = t.model.groupRow(TOYS);
  QVERIFY(!row.visible);
  QVERIFY(row.solo);
  QVERIFY(row.locked);
  QCOMPARE(row.label, QString("Truck"));
  // Its layers keep their own switches.
  QVERIFY(t.model.layerIndex(t.id(0)).data(Qt::CheckStateRole).toBool());

  // The same row given back by the main window draws nothing again.
  t.model.setGroupRow(row);
  QCOMPARE(changed.count(), 4);

  // A group is dragged, and takes drops: the view frames it. A layer takes none, so that
  // the view draws a line above or below it.
  QVERIFY(t.model.flags(group) & Qt::ItemIsDragEnabled);
  QVERIFY(t.model.flags(group) & Qt::ItemIsDropEnabled);
  QVERIFY(t.model.flags(t.model.layerIndex(t.id(2))) & Qt::ItemIsDragEnabled);
  QVERIFY(!(t.model.flags(t.model.layerIndex(t.id(2))) & Qt::ItemIsDropEnabled));
  QVERIFY(t.model.flags(QModelIndex()) & Qt::ItemIsDropEnabled);
}

void TestLayerTree::effectRowUnderLayerOfGroup()
{
  ThreeLayers t;
  groupTwo(t);
  t.model.setChildRows(t.id(0), { { 42, QIcon(), "Color Adjustment", true, EFFECT_SWITCH } });
  const QModelIndex layer = t.model.layerIndex(t.id(0), 0);
  QCOMPARE(t.model.rowCount(layer), 1);
  const QModelIndex child = t.model.index(0, 0, layer);
  QCOMPARE(child.parent(), layer);
  QCOMPARE(t.model.rowKind(child), LayerTreeModel::RowKind::Child);
  QCOMPARE(t.model.layerIdOf(child), t.id(0));
  QCOMPARE(t.model.groupIdOf(child), TOYS);

  // The effect follows its layer out of the group.
  t.model.setStack({ { NULL_UID, { t.id(0), t.id(2), t.id(1) } } });
  QCOMPARE(t.model.childRows(t.id(0)).size(), 1);
  QCOMPARE(t.model.index(0, 0, t.model.layerIndex(t.id(0), 0)).data(Qt::UserRole).toInt(), 42);

  // Removed, a layer goes with its rows.
  t.model.removeLayer(t.id(0));
  QVERIFY(!t.model.layerIndex(t.id(0)).isValid());
  QCOMPARE(t.model.rowCount(), 2);
}

void TestLayerTree::groupEffectRowsComeBeforeItsLayers()
{
  ThreeLayers t;
  groupTwo(t);
  t.model.setGroupChildRows(TOYS, { { 42, QIcon(), "Colorize", true, EFFECT_SWITCH } });
  const QModelIndex group = t.model.groupIndex(TOYS, 0);
  QCOMPARE(t.model.rowCount(group), 3);
  QCOMPARE(t.model.groupChildRows(TOYS).size(), 1);

  // The first row under the group holds its effects: they belong to the group, not to a layer.
  const QModelIndex effects = t.model.index(0, MM::IconAndNameColum, group);
  QCOMPARE(effects.parent(), group);
  QCOMPARE(t.model.rowKind(effects), LayerTreeModel::RowKind::GroupEffects);
  QCOMPARE(effects.data(Qt::DisplayRole).toString(), QString("Effects"));
  QCOMPARE(t.model.layerIdOf(effects), NULL_UID);
  QCOMPARE(t.model.groupIdOf(effects), TOYS);
  QCOMPARE(t.model.rowCount(effects.siblingAtColumn(0)), 1);
  QCOMPARE(t.model.rowCount(effects), 0);
  // It is not selected, edited nor dragged: it only holds the rows of the effects.
  QVERIFY(t.model.flags(effects) & Qt::ItemIsEnabled);
  QVERIFY(!(t.model.flags(effects) & Qt::ItemIsSelectable));
  QVERIFY(!(t.model.flags(effects) & Qt::ItemIsEditable));
  QVERIFY(!(t.model.flags(effects) & Qt::ItemIsDragEnabled));
  QVERIFY(!effects.siblingAtColumn(MM::HideColumn).data(Qt::CheckStateRole).isValid());

  const QModelIndex effect = t.model.index(0, MM::IconAndNameColum, effects.siblingAtColumn(0));
  QCOMPARE(effect.parent(), effects.siblingAtColumn(0));
  QCOMPARE(t.model.rowKind(effect), LayerTreeModel::RowKind::Child);
  QCOMPARE(t.model.rowId(effect), uid(42));
  QCOMPARE(effect.data(Qt::DisplayRole).toString(), QString("Colorize"));
  QCOMPARE(t.model.layerIdOf(effect), NULL_UID);
  QCOMPARE(t.model.groupIdOf(effect), TOYS);
  QCOMPARE(effect.data(LayerTreeModel::OwnerKindRole).value<LinkTarget::ElementKind>(), LinkTarget::GroupElement);
  // Its tooltip says when it acts, since its row comes before the layers it acts after.
  QVERIFY(effect.data(Qt::ToolTipRole).toString().contains("after"));
  LinkTarget::ElementKind kind;
  uid id;
  QVERIFY(t.model.effectOwnerOf(effect, &kind, &id));
  QCOMPARE(kind, LinkTarget::GroupElement);
  QCOMPARE(id, TOYS);
  QVERIFY(t.model.effectOwnerOf(effects, &kind, &id));
  QCOMPARE(kind, LinkTarget::GroupElement);
  QCOMPARE(id, TOYS);
  QVERIFY(t.model.effectOwnerOf(group, &kind, &id));
  QCOMPARE(kind, LinkTarget::GroupElement);
  QVERIFY(t.model.effectOwnerOf(t.model.layerIndex(t.id(0)), &kind, &id));
  QCOMPARE(kind, LinkTarget::LayerElement);
  QCOMPARE(id, t.id(0));

  // Its layers follow it.
  QCOMPARE(t.model.layerIndex(t.id(1), 0), t.model.index(1, 0, group));
  QCOMPARE(t.model.layerIndex(t.id(0), 0), t.model.index(2, 0, group));
  QCOMPARE(t.model.rowKind(t.model.index(2, 0, group)), LayerTreeModel::RowKind::Layer);
  QCOMPARE(t.model.layerIdOf(t.model.index(2, 0, group)), t.id(0));

  // The effects of a layer of the group are under that layer.
  t.model.setChildRows(t.id(0), { { 7, QIcon(), "Blur", true, "effect/7/enabled" } });
  const QModelIndex layerEffect = t.model.index(0, 0, t.model.layerIndex(t.id(0), 0));
  QCOMPARE(layerEffect.parent(), t.model.index(2, 0, group));
  QCOMPARE(t.model.layerIdOf(layerEffect), t.id(0));
  QCOMPARE(layerEffect.data(LayerTreeModel::OwnerKindRole).value<LinkTarget::ElementKind>(), LinkTarget::LayerElement);

  // Its switch asks for a change of the effect of the group.
  QSignalSpy toggled(&t.model, &LayerTreeModel::childSwitchToggled);
  QVERIFY(t.model.setData(effect.siblingAtColumn(MM::HideColumn), false, Qt::CheckStateRole));
  QCOMPARE(toggled.count(), 1);
  QCOMPARE(toggled.at(0).at(0).value<LinkTarget::ElementKind>(), LinkTarget::GroupElement);
  QCOMPARE(toggled.at(0).at(1).toInt(), TOYS);
  QCOMPARE(toggled.at(0).at(2).toInt(), 42);

  // Its layers tell that it acts on them, in their tooltip; the layer out of the group does not.
  const QModelIndex inGroup = t.model.layerIndex(t.id(0), MM::IconAndNameColum);
  QVERIFY(inGroup.data(Qt::ToolTipRole).toString().contains("Then, from group Toys: Colorize"));
  QVERIFY(!t.model.layerIndex(t.id(2)).data(Qt::ToolTipRole).toString().contains("Then"));

  // Turned off, or kept without being drawn, an effect acts on none; the layers are drawn again.
  QSignalSpy changed(&t.model, &QAbstractItemModel::dataChanged);
  t.model.setGroupChildRows(TOYS, { { 42, QIcon(), "Colorize", false, EFFECT_SWITCH },
                                    { 43, QIcon(), "Invert", true, "effect/43/enabled" },
                                    { 44, QIcon(), "Pixelate", true, "effect/44/enabled", false } });
  QVERIFY(t.model.layerIndex(t.id(0)).data(Qt::ToolTipRole).toString().endsWith("Then, from group Toys: Invert"));
  bool layerRowsChanged = false;
  for (const QList<QVariant>& args : std::as_const(changed))
    layerRowsChanged |= args.at(0).value<QModelIndex>().parent() == group
                        && args.at(1).value<QModelIndex>().row() == t.model.rowCount(group) - 1;
  QVERIFY(layerRowsChanged);
  t.model.setGroupChildRows(TOYS, { { 42, QIcon(), "Colorize", true, EFFECT_SWITCH } });

  // More effects: still one row above the layers, which holds them all.
  t.model.setGroupChildRows(TOYS, { { 42, QIcon(), "Colorize", true, EFFECT_SWITCH },
                                    { 43, QIcon(), "Invert", true, "effect/43/enabled" } });
  QCOMPARE(t.model.rowCount(group), 3);
  QCOMPARE(t.model.rowCount(t.model.index(0, 0, group)), 2);
  QCOMPARE(t.model.layerIndex(t.id(1), 0).row(), 1);

  // Folded, as the view tells, the row counts the effects; the fold stays with the rows.
  const QModelIndex folded = t.model.index(0, MM::IconAndNameColum, group);
  QVERIFY(t.model.setData(folded, true, LayerTreeModel::CollapsedRole));
  QVERIFY(!t.model.setData(folded, true, LayerTreeModel::CollapsedRole));
  QVERIFY(folded.data(LayerTreeModel::CollapsedRole).toBool());
  QCOMPARE(folded.data(Qt::DisplayRole).toString(), QString("Effects (2)"));
  t.model.setGroupChildRows(TOYS, { { 42, QIcon(), "Colorize", true, EFFECT_SWITCH } });
  QCOMPARE(t.model.index(0, MM::IconAndNameColum, group).data(Qt::DisplayRole).toString(), QString("Effects (1)"));

  // The rows stay when the stack is given again, and go when the effects do.
  t.model.setStack({ { NULL_UID, { t.id(2) } }, { TOYS, { t.id(1), t.id(0) } } });
  QCOMPARE(t.model.rowCount(t.model.groupIndex(TOYS, 0)), 3);
  QVERIFY(t.model.index(0, 0, t.model.groupIndex(TOYS, 0)).data(LayerTreeModel::CollapsedRole).toBool());
  t.model.setGroupChildRows(TOYS, {});
  QCOMPARE(t.model.rowCount(t.model.groupIndex(TOYS, 0)), 2);
  QCOMPARE(t.model.layerIndex(t.id(1), 0).row(), 0);
}

void TestLayerTree::removingLayerOfGroupKeepsTheGroup()
{
  ThreeLayers t;
  groupTwo(t);
  t.model.removeLayer(t.id(1));
  QCOMPARE(t.model.rowCount(), 2);
  QCOMPARE(t.model.rowCount(t.model.groupIndex(TOYS, 0)), 1);
  QCOMPARE(t.model.getItemRowFromId(t.id(0)), 0);
  QVERIFY(!t.model.layerIndex(t.id(1)).isValid());
  t.model.removeLayer(t.id(0));
  QCOMPARE(t.model.rowCount(t.model.groupIndex(TOYS, 0)), 0);
}

void TestLayerTree::dragCountsTheLayersOfGroups()
{
  // The rows are asked to move among all the layers, as the stack counts them.
  ThreeLayers t;
  QObject::disconnect(&t.model, nullptr, &t.manager, nullptr);
  QObject::disconnect(&t.manager, nullptr, &t.model, nullptr);
  groupTwo(t);
  QSignalSpy requested(&t.model, &LayerTreeModel::layerMoveRequested);

  // The top layer, dropped below the group: under its two layers.
  QVERIFY(dragLayer(t.model, 0, t.model.rowCount()));
  QCOMPARE(requested.count(), 1);
  QCOMPARE(requested.at(0).at(0).toInt(), t.id(2));
  QCOMPARE(requested.at(0).at(1).toInt(), 2);

  // The other drops ask for a place: in a group, or out of any.
  QSignalSpy placed(&t.model, &LayerTreeModel::layersPlaceRequested);
  auto drop = [&t](const QModelIndexList& rows, int row, const QModelIndex& parent) {
    QMimeData* data = t.model.mimeData(rows);
    const bool dropped = t.model.dropMimeData(data, Qt::MoveAction, row, -1, parent);
    delete data;
    return dropped;
  };

  // A layer of the group, dropped onto the top layer: at its row, out of the group.
  QVERIFY(drop({ t.model.layerIndex(t.id(0)) }, -1, t.model.layerIndex(t.id(2))));
  QCOMPARE(placed.count(), 1);
  QCOMPARE(placed.at(0).at(0).value<QVector<uid>>(), QVector<uid>({ t.id(0) }));
  QCOMPARE(placed.at(0).at(1).toInt(), NULL_UID);
  QCOMPARE(placed.at(0).at(2).toInt(), 0);

  // The top layer, dropped onto the group, which the view frames: at the top of its layers.
  QVERIFY(dragLayer(t.model, 0, -1, t.model.groupIndex(TOYS)));
  QCOMPARE(placed.count(), 2);
  QCOMPARE(placed.at(1).at(0).value<QVector<uid>>(), QVector<uid>({ t.id(2) }));
  QCOMPARE(placed.at(1).at(1).toInt(), TOYS);
  QCOMPARE(placed.at(1).at(2).toInt(), 0);

  // Between the two layers of the group, both rows given at once: from the top, wherever
  // the selection started.
  QVERIFY(drop({ t.model.layerIndex(t.id(0)), t.model.layerIndex(t.id(2), MM::IconAndNameColum),
                 t.model.layerIndex(t.id(2)) }, 1, t.model.groupIndex(TOYS, 0)));
  QCOMPARE(placed.count(), 3);
  QCOMPARE(placed.at(2).at(0).value<QVector<uid>>(), QVector<uid>({ t.id(2), t.id(0) }));
  QCOMPARE(placed.at(2).at(1).toInt(), TOYS);
  QCOMPARE(placed.at(2).at(2).toInt(), 1);

  // Among the effects of a layer: refused.
  t.model.setChildRows(t.id(2), { { 42, QIcon(), "Color Adjustment", true, EFFECT_SWITCH } });
  QVERIFY(!drop({ t.model.layerIndex(t.id(0)) }, 0, t.model.layerIndex(t.id(2), 0)));
  QCOMPARE(placed.count(), 3);
  QCOMPARE(requested.count(), 1);
}

void TestLayerTree::dragMovesGroups()
{
  ThreeLayers t;
  QObject::disconnect(&t.model, nullptr, &t.manager, nullptr);
  QObject::disconnect(&t.manager, nullptr, &t.model, nullptr);
  groupTwo(t);
  QSignalSpy moved(&t.model, &LayerTreeModel::groupMoveRequested);
  QSignalSpy placed(&t.model, &LayerTreeModel::layersPlaceRequested);
  auto drop = [&t](const QModelIndexList& rows, int row, const QModelIndex& parent) {
    QMimeData* data = t.model.mimeData(rows);
    const bool dropped = t.model.dropMimeData(data, Qt::MoveAction, row, -1, parent);
    delete data;
    return dropped;
  };
  const QModelIndex group = t.model.groupIndex(TOYS);

  // To the top: the place counted before it leaves its own.
  QVERIFY(drop({ group }, 0, QModelIndex()));
  QCOMPARE(moved.count(), 1);
  QCOMPARE(moved.at(0).at(0).toInt(), TOYS);
  QCOMPARE(moved.at(0).at(1).toInt(), 0);
  // Just above or below itself: it stays, and asks nothing.
  QVERIFY(drop({ group }, 1, QModelIndex()));
  QVERIFY(drop({ group }, 2, QModelIndex()));
  QCOMPARE(moved.count(), 1);

  // A group holds no group, and goes alone.
  QVERIFY(!drop({ group }, -1, group));
  QVERIFY(!drop({ group }, 0, group.siblingAtColumn(0)));
  QVERIFY(!drop({ group, t.model.layerIndex(t.id(2)) }, 0, QModelIndex()));
  QCOMPARE(moved.count(), 1);
  QCOMPARE(placed.count(), 0);
}

void TestLayerTree::copyDropAsksForCopies()
{
  ThreeLayers t;
  QSignalSpy copied(&t.model, &LayerTreeModel::layersCopyRequested);
  QSignalSpy moved(&t.model, &LayerTreeModel::layerMoveRequested);
  QSignalSpy placed(&t.model, &LayerTreeModel::layersPlaceRequested);
  QVERIFY(t.model.supportedDropActions() & Qt::CopyAction);
  auto drop = [&t](const QModelIndexList& rows, int row, const QModelIndex& parent) {
    QMimeData* data = t.model.mimeData(rows);
    const bool dropped = t.model.dropMimeData(data, Qt::CopyAction, row, -1, parent);
    delete data;
    return dropped;
  };

  // The top layer copied to the bottom: the place among the rows as they are; nothing moves.
  QVERIFY(drop({ t.model.index(0, MM::IconAndNameColum) }, 3, QModelIndex()));
  QCOMPARE(copied.count(), 1);
  QCOMPARE(copied.at(0).at(0).value<QVector<uid>>(), QVector<uid>({ t.id(2) }));
  QCOMPARE(copied.at(0).at(1).toInt(), NULL_UID);
  QCOMPARE(copied.at(0).at(2).toInt(), 3);
  QCOMPARE(moved.count(), 0);
  QCOMPARE(placed.count(), 0);
  QCOMPARE(layerNames(t.model), QStringList({ "Layer 3", "Layer 2", "Layer 1" }));

  // Where the main window puts the copy: each copy first goes to the top of the stack, which
  // moves the places below by one.
  Layer::ptr copy(t.layers.at(2)->clone());
  t.manager.addLayer(copy);
  QVERIFY(t.manager.placeLayers({ copy->getId() }, NULL_UID, 3 + 1));
  // Index 0 is the top of the stack: the copy is at the bottom, the original at the top.
  QCOMPARE(t.manager.getLayerIndex(copy->getId()), 3);
  QCOMPARE(t.manager.getLayerIndex(t.id(2)), 0);
}

void TestLayerTree::copyDropRefusesGroups()
{
  ThreeLayers t;
  QObject::disconnect(&t.model, nullptr, &t.manager, nullptr);
  QObject::disconnect(&t.manager, nullptr, &t.model, nullptr);
  groupTwo(t);
  QSignalSpy copied(&t.model, &LayerTreeModel::layersCopyRequested);
  QSignalSpy moved(&t.model, &LayerTreeModel::groupMoveRequested);
  const QModelIndex group = t.model.groupIndex(TOYS);
  QMimeData* data = t.model.mimeData({ group });
  QVERIFY(!t.model.dropMimeData(data, Qt::CopyAction, 0, -1, QModelIndex()));
  delete data;
  QCOMPARE(copied.count(), 0);
  QCOMPARE(moved.count(), 0);

  // A layer copied into the group: at its place among the layers of the group.
  data = t.model.mimeData({ t.model.layerIndex(t.id(2), MM::IconAndNameColum) });
  QVERIFY(t.model.dropMimeData(data, Qt::CopyAction, 1, -1, group));
  delete data;
  QCOMPARE(copied.count(), 1);
  QCOMPARE(copied.at(0).at(1).toInt(), TOYS);
  QCOMPARE(copied.at(0).at(2).toInt(), 1);
}

void TestLayerTree::effectRowDragsItsEffect()
{
  ThreeLayers t;
  t.model.setChildRows(t.id(1), { { 42, QIcon(), "Blur", true, EFFECT_SWITCH } });
  const QModelIndex layer = t.model.layerIndex(t.id(1), 0);
  const QModelIndex effect = t.model.index(0, MM::IconAndNameColum, layer);
  QVERIFY(t.model.flags(effect) & Qt::ItemIsDragEnabled);
  QVERIFY(t.model.mimeTypes().contains(EffectDrag::MIME_TYPE));

  // Its row, in every column: the effect and its layer.
  std::unique_ptr<QMimeData> data(t.model.mimeData({ effect.siblingAtColumn(0), effect }));
  EffectDrag drag;
  QVERIFY(EffectDrag::fromMimeData(data.get(), &drag));
  QCOMPARE(drag.element, LinkTarget::LayerElement);
  QCOMPARE(drag.elementId, t.id(1));
  QCOMPARE(drag.effectId, 42);

  // Two effects selected: the effect of the row pressed.
  t.model.setChildRows(t.id(1), { { 42, QIcon(), "Blur", true, EFFECT_SWITCH },
                                  { 43, QIcon(), "Mask", true, EFFECT_SWITCH } });
  const QModelIndex second = t.model.index(1, MM::IconAndNameColum, layer);
  t.model.setPressedRow(second.siblingAtColumn(MM::HideColumn));
  data.reset(t.model.mimeData({ t.model.index(0, MM::IconAndNameColum, layer), second }));
  QVERIFY(EffectDrag::fromMimeData(data.get(), &drag));
  QCOMPARE(drag.effectId, 43);
  const QModelIndex effect2 = t.model.index(0, MM::IconAndNameColum, layer);
  t.model.setPressedRow(QModelIndex());
  data.reset(t.model.mimeData({ effect2, second }));
  QVERIFY(EffectDrag::fromMimeData(data.get(), &drag));
  QCOMPARE(drag.effectId, 42);

  // With a layer, the layers only.
  data.reset(t.model.mimeData({ effect, t.model.layerIndex(t.id(0), MM::IconAndNameColum) }));
  QVERIFY(!EffectDrag::fromMimeData(data.get(), &drag));
  QVERIFY(data->hasFormat("mapping/model.item.list"));
}

void TestLayerTree::effectDropGoesToALayer()
{
  ThreeLayers t;
  QObject::disconnect(&t.model, nullptr, &t.manager, nullptr);
  QObject::disconnect(&t.manager, nullptr, &t.model, nullptr);
  groupTwo(t);
  t.model.setChildRows(t.id(0), { { 7, QIcon(), "Blur", true, EFFECT_SWITCH },
                                  { 8, QIcon(), "Mask", true, EFFECT_SWITCH } });
  QSignalSpy dropped(&t.model, &LayerTreeModel::effectDropRequested);
  QSignalSpy placed(&t.model, &LayerTreeModel::layersPlaceRequested);
  EffectDrag drag;
  drag.element = LinkTarget::SourceElement;
  drag.elementId = 5;
  drag.effectId = 9;
  std::unique_ptr<QMimeData> data(drag.toMimeData());
  const QModelIndex layer = t.model.layerIndex(t.id(0), MM::IconAndNameColum);
  const QModelIndex group = t.model.groupIndex(TOYS);

  // During the drag of an effect, a layer takes it onto its row, as a group does (see
  // effectDropGoesToAGroup()); nothing goes between the rows of the top.
  t.model.setEffectDragged(true);
  QVERIFY(t.model.flags(layer) & Qt::ItemIsDropEnabled);
  QVERIFY(!(t.model.flags(QModelIndex()) & Qt::ItemIsDropEnabled));

  // Between its effects, at that rank; onto it, after them; copied with the copy key.
  QVERIFY(t.model.canDropMimeData(data.get(), Qt::MoveAction, 1, 0, layer));
  QVERIFY(t.model.dropMimeData(data.get(), Qt::MoveAction, 1, 0, layer));
  QVERIFY(t.model.dropMimeData(data.get(), Qt::CopyAction, -1, -1, layer));
  QCOMPARE(dropped.count(), 2);
  QCOMPARE(dropped.at(0).at(0).value<EffectDrag>().effectId, 9);
  QCOMPARE(dropped.at(0).at(0).value<EffectDrag>().elementId, 5);
  QCOMPARE(dropped.at(0).at(1).value<LinkTarget::ElementKind>(), LinkTarget::LayerElement);
  QCOMPARE(dropped.at(0).at(2).toInt(), t.id(0));
  QCOMPARE(dropped.at(0).at(3).toInt(), 1);
  QCOMPARE(dropped.at(0).at(4).toBool(), false);
  QCOMPARE(dropped.at(1).at(3).toInt(), 2);
  QCOMPARE(dropped.at(1).at(4).toBool(), true);

  // Between the layers, onto an effect: nowhere.
  QVERIFY(!t.model.canDropMimeData(data.get(), Qt::MoveAction, 1, 0, QModelIndex()));
  QVERIFY(!t.model.dropMimeData(data.get(), Qt::MoveAction, 1, 0, QModelIndex()));
  QVERIFY(!t.model.dropMimeData(data.get(), Qt::MoveAction, -1, -1, t.model.index(0, 0, layer.siblingAtColumn(0))));

  // Where it cannot be drawn: refused.
  t.model.setEffectDropFilter([&t](const EffectDrag&, LinkTarget::ElementKind element, uid id) {
    return element == LinkTarget::LayerElement && id != t.id(0);
  });
  QVERIFY(!t.model.canDropMimeData(data.get(), Qt::MoveAction, 0, 0, layer));
  QVERIFY(!t.model.dropMimeData(data.get(), Qt::MoveAction, 0, 0, layer));
  QVERIFY(t.model.dropMimeData(data.get(), Qt::MoveAction, -1, -1, t.model.layerIndex(t.id(1), 0)));
  QVERIFY(!t.model.dropMimeData(data.get(), Qt::MoveAction, -1, -1, group));
  QCOMPARE(dropped.count(), 3);
  QCOMPARE(placed.count(), 0);

  // The drag of a layer: layers go between the rows and into groups again.
  t.model.setEffectDragged(false);
  QVERIFY(!(t.model.flags(layer) & Qt::ItemIsDropEnabled));
  QVERIFY(t.model.flags(group) & Qt::ItemIsDropEnabled);
  QVERIFY(t.model.flags(QModelIndex()) & Qt::ItemIsDropEnabled);
}

void TestLayerTree::effectDropGoesToAGroup()
{
  ThreeLayers t;
  QObject::disconnect(&t.model, nullptr, &t.manager, nullptr);
  QObject::disconnect(&t.manager, nullptr, &t.model, nullptr);
  groupTwo(t);
  t.model.setGroupChildRows(TOYS, { { 7, QIcon(), "Colorize", true, "effect/7/enabled" },
                                    { 8, QIcon(), "Invert", true, "effect/8/enabled" } });
  const QModelIndex group = t.model.groupIndex(TOYS);

  const QModelIndex effects = t.model.index(0, 0, group.siblingAtColumn(0));

  // The row of an effect of the group drags it from the group.
  std::unique_ptr<QMimeData> own(t.model.mimeData({ t.model.index(1, MM::IconAndNameColum, effects) }));
  EffectDrag ownDrag;
  QVERIFY(EffectDrag::fromMimeData(own.get(), &ownDrag));
  QCOMPARE(ownDrag.element, LinkTarget::GroupElement);
  QCOMPARE(ownDrag.elementId, TOYS);
  QCOMPARE(ownDrag.effectId, 8);

  QSignalSpy dropped(&t.model, &LayerTreeModel::effectDropRequested);
  EffectDrag drag;
  drag.element = LinkTarget::LayerElement;
  drag.elementId = t.id(2);
  drag.effectId = 9;
  std::unique_ptr<QMimeData> data(drag.toMimeData());

  // Onto the group or onto its row of effects, after its effects; between them, at that rank;
  // copied with the copy key. Just under the group, first; just above its layers, last.
  t.model.setEffectDragged(true);
  QVERIFY(t.model.flags(group) & Qt::ItemIsDropEnabled);
  QVERIFY(t.model.flags(effects) & Qt::ItemIsDropEnabled);
  QVERIFY(t.model.dropMimeData(data.get(), Qt::MoveAction, -1, -1, group));
  QVERIFY(t.model.dropMimeData(data.get(), Qt::CopyAction, 1, 0, effects));
  QVERIFY(t.model.dropMimeData(data.get(), Qt::MoveAction, -1, -1, effects));
  QVERIFY(t.model.dropMimeData(data.get(), Qt::MoveAction, 0, 0, group));
  QVERIFY(t.model.dropMimeData(data.get(), Qt::MoveAction, 1, 0, group));
  QCOMPARE(dropped.count(), 5);
  QCOMPARE(dropped.at(0).at(1).value<LinkTarget::ElementKind>(), LinkTarget::GroupElement);
  QCOMPARE(dropped.at(0).at(2).toInt(), TOYS);
  QCOMPARE(dropped.at(0).at(3).toInt(), 2);
  QCOMPARE(dropped.at(0).at(4).toBool(), false);
  QCOMPARE(dropped.at(1).at(1).value<LinkTarget::ElementKind>(), LinkTarget::GroupElement);
  QCOMPARE(dropped.at(1).at(3).toInt(), 1);
  QCOMPARE(dropped.at(1).at(4).toBool(), true);
  QCOMPARE(dropped.at(2).at(3).toInt(), 2);
  QCOMPARE(dropped.at(3).at(3).toInt(), 0);
  QCOMPARE(dropped.at(4).at(3).toInt(), 2);

  // Between the layers of the group: nowhere.
  QVERIFY(!t.model.canDropMimeData(data.get(), Qt::MoveAction, 2, 0, group));
  QVERIFY(!t.model.dropMimeData(data.get(), Qt::MoveAction, 2, 0, group));

  // Where the group cannot draw it: refused.
  t.model.setEffectDropFilter([](const EffectDrag&, LinkTarget::ElementKind element, uid) {
    return element != LinkTarget::GroupElement;
  });
  QVERIFY(!t.model.canDropMimeData(data.get(), Qt::MoveAction, -1, -1, group));
  QVERIFY(!t.model.canDropMimeData(data.get(), Qt::MoveAction, -1, -1, effects));
  QCOMPARE(dropped.count(), 5);

  // A layer dropped among the layers of the group: its rank among them, after the row of the
  // effects. Never among the effects.
  t.model.setEffectDragged(false);
  QSignalSpy placed(&t.model, &LayerTreeModel::layersPlaceRequested);
  std::unique_ptr<QMimeData> layerData(t.model.mimeData({ t.model.layerIndex(t.id(2)) }));
  QVERIFY(!(t.model.flags(effects) & Qt::ItemIsDropEnabled));
  QVERIFY(!t.model.dropMimeData(layerData.get(), Qt::MoveAction, 0, 0, effects));
  QVERIFY(t.model.dropMimeData(layerData.get(), Qt::MoveAction, 2, 0, group));
  QVERIFY(t.model.dropMimeData(layerData.get(), Qt::MoveAction, 1, 0, group));
  QCOMPARE(placed.count(), 2);
  QCOMPARE(placed.at(0).at(1).toInt(), TOYS);
  QCOMPARE(placed.at(0).at(2).toInt(), 1);
  QCOMPARE(placed.at(1).at(2).toInt(), 0);
}

void TestLayerTree::sourceListTakesDraggedEffects()
{
  SourceTreeWidget list;
  QTreeWidgetItem* video = makeSourceListItem(3, QIcon(), "Video");
  QTreeWidgetItem* image = makeSourceListItem(4, QIcon(), "Image");
  list.addTopLevelItem(video);
  list.addTopLevelItem(image);
  QTreeWidgetItem* effect = makeEffectListItem(42, QIcon(), "Blur", true, EFFECT_SWITCH);
  video->addChild(effect);
  QSignalSpy dropped(&list, &SourceTreeWidget::effectDropRequested);
  QVERIFY(list.mimeTypes().contains(EffectDrag::MIME_TYPE));

  // An effect row drags its effect and its source; a source row, the rows of the tree.
  std::unique_ptr<QMimeData> data(list.mimeData({ effect }));
  EffectDrag drag;
  QVERIFY(EffectDrag::fromMimeData(data.get(), &drag));
  QCOMPARE(drag.element, LinkTarget::SourceElement);
  QCOMPARE(drag.elementId, 3);
  QCOMPARE(drag.effectId, 42);
  std::unique_ptr<QMimeData> sourceData(list.mimeData({ image }));
  QVERIFY(!EffectDrag::fromMimeData(sourceData.get(), &drag));

  // During the drag of an effect, a source takes it, onto its row or between its effects;
  // nothing goes between the sources.
  list.setEffectDragged(true);
  QVERIFY(image->flags() & Qt::ItemIsDropEnabled);
  QVERIFY(!(effect->flags() & Qt::ItemIsDropEnabled));
  QVERIFY(!(list.invisibleRootItem()->flags() & Qt::ItemIsDropEnabled));
  QVERIFY(list.dropMimeData(image, 0, data.get(), Qt::CopyAction));
  QVERIFY(list.dropMimeData(video, 1, data.get(), Qt::MoveAction));
  QVERIFY(!list.dropMimeData(nullptr, 1, data.get(), Qt::MoveAction));
  QVERIFY(!list.dropMimeData(effect, 0, data.get(), Qt::MoveAction));
  // A source is never dropped through here, nor where the filter refuses an effect.
  QVERIFY(!list.dropMimeData(nullptr, 0, sourceData.get(), Qt::MoveAction));
  list.setEffectDropFilter([](const EffectDrag&, LinkTarget::ElementKind, uid id) { return id != 4; });
  QVERIFY(!list.dropMimeData(image, 0, data.get(), Qt::MoveAction));
  QCOMPARE(dropped.count(), 2);
  QCOMPARE(dropped.at(0).at(1).toInt(), 4);
  QCOMPARE(dropped.at(0).at(2).toInt(), 0);
  QCOMPARE(dropped.at(0).at(3).toBool(), true);
  QCOMPARE(dropped.at(1).at(1).toInt(), 3);
  QCOMPARE(dropped.at(1).at(2).toInt(), 1);
  QCOMPARE(dropped.at(1).at(3).toBool(), false);

  // The drag of a source: between the sources only.
  list.setEffectDragged(false);
  QVERIFY(!(image->flags() & Qt::ItemIsDropEnabled));
  QVERIFY(list.invisibleRootItem()->flags() & Qt::ItemIsDropEnabled);
}

void TestLayerTree::damagedEffectDragIsRefused()
{
  QMimeData data;
  EffectDrag drag;
  QVERIFY(!EffectDrag::fromMimeData(nullptr, &drag));
  QVERIFY(!EffectDrag::fromMimeData(&data, &drag));
  data.setData(EffectDrag::MIME_TYPE, QByteArray("xy"));
  QVERIFY(!EffectDrag::fromMimeData(&data, &drag));
  // A project, which has no effects, is not an element that has one.
  EffectDrag project;
  project.element = LinkTarget::ProjectElement;
  project.elementId = 1;
  project.effectId = 2;
  std::unique_ptr<QMimeData> written(project.toMimeData());
  QVERIFY(!EffectDrag::fromMimeData(written.get(), &drag));
}

void TestLayerTree::delegateClicksOnGroupButtons()
{
  ThreeLayers t;
  groupTwo(t);
  LayerView v(t.model);
  QVERIFY(QTest::qWaitForWindowExposed(&v.view));
  QSignalSpy removed(&v.delegate, &LayerItemDelegate::itemRemoved);
  QSignalSpy duplicated(&v.delegate, &LayerItemDelegate::itemDuplicated);
  const QModelIndex group = t.model.groupIndex(TOYS);

  v.click(LayerRowButton::Hide, group);
  QVERIFY(!t.model.groupRow(TOYS).visible);
  v.click(LayerRowButton::Solo, group);
  QVERIFY(t.model.groupRow(TOYS).solo);

  // Folded, the lock still acts at the first click.
  v.view.collapse(group);
  v.click(LayerRowButton::Lock, group);
  QVERIFY(t.model.groupRow(TOYS).locked);

  // Duplicate is greyed on a group. Its cross asks to delete it: the main window asks first.
  QSignalSpy groupRemoved(&v.delegate, &LayerItemDelegate::groupRemoved);
  v.click(LayerRowButton::Duplicate, group);
  v.click(LayerRowButton::Delete, group);
  QCOMPARE(removed.count(), 0);
  QCOMPARE(duplicated.count(), 0);
  QCOMPARE(groupRemoved.count(), 1);
  QCOMPARE(groupRemoved.at(0).at(0).toInt(), TOYS);
  QCOMPARE(t.model.rowCount(), 2);

  // While learning, the eye of a group chooses the eye of the group, to link it to a key.
  LearnMode learn;
  learn.makeCurrent();
  learn.start();
  v.click(LayerRowButton::Hide, group);
  QVERIFY(learn.target() == LinkTarget::of(LinkTarget::GroupElement, TOYS, "visible"));
  QVERIFY(!t.model.groupRow(TOYS).visible);
  learn.stop();
}

void TestLayerTree::delegateClicksOnGroupEffectButtons()
{
  ThreeLayers t;
  groupTwo(t);
  t.model.setGroupChildRows(TOYS, { { 42, QIcon(), "Colorize", true, EFFECT_SWITCH } });
  LayerView v(t.model);
  QVERIFY(QTest::qWaitForWindowExposed(&v.view));
  QSignalSpy toggled(&t.model, &LayerTreeModel::childSwitchToggled);
  QSignalSpy childRemoved(&v.delegate, &LayerItemDelegate::childRemoved);
  const QModelIndex effects = t.model.index(0, 0, t.model.groupIndex(TOYS, 0));
  v.view.expand(effects);
  const QModelIndex effect = t.model.index(0, 0, effects);

  // The row of the effects has no buttons.
  v.click(LayerRowButton::Hide, effects);
  v.click(LayerRowButton::Delete, effects);
  QCOMPARE(toggled.count(), 0);
  QCOMPARE(childRemoved.count(), 0);

  // The eye switches the effect of the group; the cross removes it from the group.
  v.click(LayerRowButton::Hide, effect);
  QCOMPARE(toggled.count(), 1);
  QCOMPARE(toggled.at(0).at(0).value<LinkTarget::ElementKind>(), LinkTarget::GroupElement);
  v.click(LayerRowButton::Delete, effect);
  QCOMPARE(childRemoved.count(), 1);
  QCOMPARE(childRemoved.at(0).at(0).value<LinkTarget::ElementKind>(), LinkTarget::GroupElement);
  QCOMPARE(childRemoved.at(0).at(1).toInt(), TOYS);
  QCOMPARE(childRemoved.at(0).at(2).toInt(), 42);

  // While learning, the eye chooses the setting of the effect, on its group.
  LearnMode learn;
  learn.makeCurrent();
  learn.start();
  v.click(LayerRowButton::Hide, effect);
  QVERIFY(learn.target() == LinkTarget::of(LinkTarget::GroupElement, TOYS, EFFECT_SWITCH));
  learn.stop();
}

namespace {

/// Paints the name cell of a row with a delegate, on a black image of the size of the cell.
QImage paintNameCell(const LayerItemDelegate& delegate, const QModelIndex& row)
{
  QStyleOptionViewItem option;
  option.rect = QRect(0, 0, MM::MAPPING_LIST_NAME_COLUMN, MM::MAPPING_LIST_HIDE_COLUMN);
  QImage image(option.rect.size(), QImage::Format_ARGB32);
  image.fill(Qt::black);
  QPainter painter(&image);
  delegate.paint(&painter, option, row.siblingAtColumn(MM::IconAndNameColum));
  return image;
}

}

void TestLayerTree::effectRowsAreLowerThanLayerRows()
{
  ThreeLayers t;
  groupTwo(t);
  t.model.setGroupChildRows(TOYS, { { 42, QIcon(), "Colorize", true, EFFECT_SWITCH } });
  t.model.setChildRows(t.id(0), { { 7, QIcon(), "Blur", true, "effect/7/enabled" } });
  const QModelIndex group = t.model.groupIndex(TOYS, 0);
  const QModelIndex effects = t.model.index(0, 0, group);
  const int layerHeight = t.model.layerIndex(t.id(0)).data(Qt::SizeHintRole).toSize().height();
  const int groupHeight = group.data(Qt::SizeHintRole).toSize().height();
  QCOMPARE(groupHeight, layerHeight);

  // The rows of effects, of a layer or of a group, and the row that holds those of a group, are
  // lower: they do not look like layers.
  for (const QModelIndex& row : { effects, t.model.index(0, 0, effects),
                                  t.model.index(0, 0, t.model.layerIndex(t.id(0), 0)) }) {
    for (int column = 0; column < t.model.columnCount(); column++) {
      const QSize size = row.siblingAtColumn(column).data(Qt::SizeHintRole).toSize();
      QVERIFY(size.isValid());
      QVERIFY(size.height() < layerHeight);
      QCOMPARE(size.width(), t.model.layerIndex(t.id(0), column).data(Qt::SizeHintRole).toSize().width());
    }
  }
}

namespace {

/// Paints the cell of the buttons of a row as the view shows it, on a black image of its size.
QImage paintButtonsCell(LayerView& v, const QModelIndex& row)
{
  QStyleOptionViewItem option;
  option.widget = &v.view;
  option.rect = v.view.visualRect(row.siblingAtColumn(MM::GroupButtonColum));
  QImage image(option.rect.size(), QImage::Format_ARGB32);
  image.fill(Qt::black);
  QPainter painter(&image);
  painter.translate(-option.rect.topLeft());
  v.delegate.paint(&painter, option, row.siblingAtColumn(MM::GroupButtonColum));
  return image;
}

}

void TestLayerTree::longEffectNamesUseTheRoomOfTheBlendList()
{
  ThreeLayers t;
  t.model.setChildRows(t.id(0), { { 7, QIcon(), "B", true, "effect/7/enabled" } });
  LayerView v(t.model);
  QVERIFY(QTest::qWaitForWindowExposed(&v.view));
  const QModelIndex effect = t.model.index(0, 0, t.model.layerIndex(t.id(0), 0));
  const QImage shortName = paintButtonsCell(v, effect);

  // An effect has no blend list: a long name goes on into its room, up to the solo button.
  t.model.setChildRows(t.id(0), { { 7, QIcon(), "Color Adjustment Color Adjustment", true, "effect/7/enabled" } });
  const QImage longName = paintButtonsCell(v, t.model.index(0, 0, t.model.layerIndex(t.id(0), 0)));
  QVERIFY(longName != shortName);

  // Not on the solo button and the others.
  const QRect cell = v.view.visualRect(effect.siblingAtColumn(MM::GroupButtonColum));
  const int solo = layerRowButtonRect(LayerRowButton::Solo, cell).left() - cell.left();
  QCOMPARE(longName.copy(solo, 0, longName.width() - solo, longName.height()),
           shortName.copy(solo, 0, shortName.width() - solo, shortName.height()));
}

void TestLayerTree::layerOfGroupWithEffectsIsNotMarked()
{
  ThreeLayers t;
  groupTwo(t);
  LayerItemDelegate delegate;
  const QImage plain = paintNameCell(delegate, t.model.layerIndex(t.id(0)));

  // An effect turned on in the group: the row Effects, just above, shows it; the name of its
  // layers has no mark after it.
  t.model.setGroupChildRows(TOYS, { { 42, QIcon(), "Colorize", true, EFFECT_SWITCH } });
  QCOMPARE(paintNameCell(delegate, t.model.layerIndex(t.id(0))), plain);
}

void TestLayerTree::effectIconShowsUnderALayerOnly()
{
  ThreeLayers t;
  groupTwo(t);
  LayerItemDelegate delegate;
  QPixmap white(EFFECT_ICON_SIDE, EFFECT_ICON_SIDE);
  white.fill(Qt::white);
  const QIcon icon(white);

  // Under a layer, the row of an effect shows its icon.
  t.model.setChildRows(t.id(0), { { 7, QIcon(), "Blur", true, "effect/7/enabled" } });
  const QImage withoutIcon = paintNameCell(delegate, t.model.index(0, 0, t.model.layerIndex(t.id(0), 0)));
  t.model.setChildRows(t.id(0), { { 7, icon, "Blur", true, "effect/7/enabled" } });
  QVERIFY(paintNameCell(delegate, t.model.index(0, 0, t.model.layerIndex(t.id(0), 0))) != withoutIcon);

  // Under the row Effects of a group, which shows it once, it does not.
  t.model.setGroupChildRows(TOYS, { { 42, QIcon(), "Colorize", true, EFFECT_SWITCH } });
  const QModelIndex effects = t.model.groupEffectsIndex(TOYS, 0);
  const QImage groupWithoutIcon = paintNameCell(delegate, t.model.index(0, 0, effects));
  t.model.setGroupChildRows(TOYS, { { 42, icon, "Colorize", true, EFFECT_SWITCH } });
  QCOMPARE(paintNameCell(delegate, t.model.index(0, 0, effects)), groupWithoutIcon);
}

void TestLayerTree::layerRowShowsItsBlendMode()
{
  ThreeLayers t;
  const QModelIndex top = t.model.index(0, MM::GroupButtonColum);
  QCOMPARE(top.data(LayerTreeModel::BlendRole).toString(), QString("normal"));

  // Changed elsewhere, as by the inspector: the main window writes it into the row.
  QSignalSpy changed(&t.model, &LayerTreeModel::dataChanged);
  QVERIFY(t.model.setData(top, QString("overlay"), LayerTreeModel::BlendRole));
  QCOMPARE(top.data(LayerTreeModel::BlendRole).toString(), QString("overlay"));
  QCOMPARE(changed.count(), 1);
  QVERIFY(!t.model.setData(top, QString("overlay"), LayerTreeModel::BlendRole));

  // A layer added in a mode shows it.
  Layer::ptr screen = makeLayer("Screen");
  screen->setBlendMode(BlendMode::Screen);
  t.model.addItem(screen, QIcon(), "Screen");
  QCOMPARE(t.model.index(0, MM::GroupButtonColum).data(LayerTreeModel::BlendRole).toString(), QString("screen"));

  // The row of a group has no blend mode.
  groupTwo(t);
  QVERIFY(!t.model.groupIndex(TOYS).data(LayerTreeModel::BlendRole).isValid());
}

void TestLayerTree::blendMenuListsTheModes()
{
  std::unique_ptr<QMenu> menu(makeBlendModeMenu("overlay", nullptr));
  QStringList ids;
  QStringList checked;
  for (QAction* action : menu->actions())
  {
    ids << action->data().toString();
    if (action->isChecked())
      checked << action->data().toString();
    QVERIFY2(!action->toolTip().isEmpty(), qPrintable(action->data().toString()));
  }
  QCOMPARE(ids, QStringList({ "normal", "multiply", "screen", "add", "overlay", "soft_light", "color",
                              "luminosity", "difference" }));
  QCOMPARE(checked, QStringList({ "overlay" }));
  QVERIFY(menu->toolTipsVisible());
}

void TestLayerTree::blendListPreviewsEachMode()
{
  ThreeLayers t;
  LayerView v(t.model);
  QVERIFY(QTest::qWaitForWindowExposed(&v.view));
  const uid topId = t.id(2);
  auto blendOfTop = [&]() { return t.model.getIndexFromId(topId).data(LayerTreeModel::BlendRole).toString(); };

  // Each mode reached shows at once; closed without a choice, the menu puts back Normal.
  QStringList seen;
  QTimer::singleShot(0, [&]() {
    QMenu* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
    QVERIFY(menu);
    emit menu->hovered(menu->actions().at(2));
    seen << blendOfTop();
    emit menu->hovered(menu->actions().at(8));
    seen << blendOfTop();
    menu->close();
  });
  v.click(LayerRowButton::Blend, t.model.getIndexFromId(topId));
  QCOMPARE(seen, QStringList({ "screen", "difference" }));
  QCOMPARE(blendOfTop(), QString("normal"));

  // A mode chosen stays.
  QTimer::singleShot(0, [&]() {
    QMenu* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
    QVERIFY(menu);
    menu->setActiveAction(menu->actions().at(4));
    QTest::keyClick(menu, Qt::Key_Return);
  });
  v.click(LayerRowButton::Blend, t.model.getIndexFromId(topId));
  QCOMPARE(blendOfTop(), QString("overlay"));

  // While learning, the list chooses the blend mode of the layer, to link it to a key; the
  // list of a group row does nothing.
  LearnMode learn;
  learn.makeCurrent();
  learn.start();
  v.click(LayerRowButton::Blend, t.model.getIndexFromId(topId));
  QVERIFY(learn.target() == LinkTarget::of(LinkTarget::LayerElement, topId, "blend"));
  learn.stop();
}
