/*
 * LayerTreeModel.h
 *
 * (c) 2016 Dame Diongue
 * (c) 2026 Alexandre Quessy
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

#ifndef LAYERTREEMODEL_H
#define LAYERTREEMODEL_H

#include <QAbstractItemModel>
#include <QHash>
#include <QList>
#include <QSet>
#include <QVector>
#include <QIcon>
#include <QDebug>
#include <QMimeData>

#include "MM.h"
#include "Layer.h"
#include "EffectDrag.h"

namespace mmp {

typedef int uid;

/**
 * The list of layers, as a tree with three columns: the eye, the icon and name, and the
 * buttons. The top of the tree follows the top of the stack of layers, the first row being
 * drawn last: a layer in no group, or a group, with its layers in rows under it. Rows can be
 * attached under a layer: they follow it when it moves and go with it when it is removed.
 * Rows attached under a group, its effects, come before its layers.
 *
 * The rows of a layer and of a group keep what the main window gives them (name, icon, eye,
 * solo, lock); setStack() puts them in the order of the stack.
 */
class LayerTreeModel : public QAbstractItemModel
{
  Q_OBJECT

public:
  /// What a row of the tree stands for.
  enum class RowKind {
    Layer, ///< A layer of the stack: at the top of the tree, or under its group.
    Child, ///< A row attached under a layer, such as an effect, or under the effects of a group.
    Group, ///< A group of layers, at the top of the tree, with its layers under it.
    GroupEffects ///< The first row under a group that has effects: the rows of its effects are under it.
  };

  /// The role that gives the kind of a row, as an int (see RowKind).
  static const int RowKindRole = Qt::UserRole + 1;

  /// The role that gives the path of the setting that the switch of a child row writes, in
  /// the settings of its layer (such as "effect/3/enabled"), or an empty text.
  static const int SwitchSettingRole = Qt::UserRole + 2;

  /// The role that gives the id of the layer of a row: the layer itself, or the one a child
  /// row is under.
  static const int LayerIdRole = Qt::UserRole + 3;

  /// The check state of the solo button on a layer row.
  static const int SoloRole = Qt::UserRole + 4;

  /// The check state of the lock button on a layer row.
  static const int LockedRole = Qt::UserRole + 5;

  /// The role that gives the id of the group of a row: the group itself, the group of a layer,
  /// or that of the layer a child row is under; NULL_UID for none.
  static const int GroupIdRole = Qt::UserRole + 6;

  /// Whether the row of a group is folded, its layers out of sight; or the row of the effects of
  /// a group, its effects out of sight.
  static const int CollapsedRole = Qt::UserRole + 7;

  /// The id of the blend mode of a layer row, such as "overlay" (see BlendMode.h); nothing on
  /// the other rows.
  static const int BlendRole = Qt::UserRole + 8;

  /// The kind of the element a child row is under, as a LinkTarget::ElementKind: a layer, or a
  /// group for the effects of a group; nothing on the other rows.
  static const int OwnerKindRole = Qt::UserRole + 9;

  /// What the row of a group shows.
  struct GroupRow {
    uid id = NULL_UID;     ///< Id of the group.
    QString label;         ///< Its name.
    QIcon icon;            ///< Icon shown before the name.
    bool visible = true;   ///< Whether its eye is open.
    bool solo = false;     ///< Whether it is in solo.
    bool locked = false;   ///< Whether it is locked.
    bool collapsed = false; ///< Whether it is folded.
  };

  /// One place at the top of the list: a layer in no group (groupId is NULL_UID, one layer),
  /// or a group and its layers, from the top.
  struct StackRow {
    uid groupId = NULL_UID;
    QVector<uid> layerIds;
  };

  /// A row attached under a layer or a group.
  struct ChildRow {
    uid id;        ///< Id of what the row stands for.
    QIcon icon;    ///< Icon shown before the name.
    QString label; ///< Name shown in the row.
    bool enabled = true;   ///< Whether the switch of the row is on.
    QString switchSetting; ///< Setting of the layer the switch writes; empty: no switch, no buttons.
    bool drawn = true;     ///< Whether its element draws it: not an effect kept from a project
                           ///< that the element cannot draw.
  };

  LayerTreeModel(QObject *parent = nullptr);
  ~LayerTreeModel() override {}

  QModelIndex index(int row, int column, const QModelIndex &parent = QModelIndex()) const override;
  QModelIndex parent(const QModelIndex &child) const override;
  int rowCount(const QModelIndex & parent = QModelIndex()) const override;
  int columnCount(const QModelIndex & parent = QModelIndex()) const override;
  QVariant data(const QModelIndex &index, int role) const override;

  Qt::ItemFlags flags(const QModelIndex &index) const override;
  Qt::DropActions supportedDropActions() const override;

  QStringList mimeTypes() const override;
  QMimeData *mimeData(const QModelIndexList &indexes) const override;
  bool canDropMimeData(const QMimeData *data, Qt::DropAction action,
                       int row, int column, const QModelIndex &parent) const override;
  bool dropMimeData(const QMimeData *data, Qt::DropAction action,
                        int row, int column, const QModelIndex &parent) override;

  /// Sets what tells whether a dragged effect may go to a layer; without one, it may.
  void setEffectDropFilter(const EffectDropFilter &filter) { _effectDropFilter = filter; }

  /**
   * Sets which rows take a drop: during the drag of an effect, a layer or a group takes it
   * onto its row or between its effects, and nothing goes between the layers; else, layers go
   * between the rows and into groups. Called when a drag enters a view of the model (see eventFilter()).
   */
  void setEffectDragged(bool dragged) { _effectDragged = dragged; }

  /**
   * Sets the row pressed last in a view of the model. When several effect rows are selected,
   * as when the copy key, which also adds to the selection, is held from the press, the drag
   * carries the effect of the row pressed.
   */
  void setPressedRow(const QModelIndex &index) { _pressedRow = index; }

  /**
   * Installed on the viewport of a view of the model, tells the model what a drag that enters
   * the view carries, before the view asks where it can go (see setEffectDragged()), and
   * which row was pressed last (see setPressedRow()).
   */
  bool eventFilter(QObject *watched, QEvent *event) override;

  bool setData(const QModelIndex &index, const QVariant &value, int role) override;

  /// Removes the layer at a row of the top of the list, with the rows attached under it.
  void removeItem(int index);
  /// Removes a layer, wherever it is, with the rows attached under it.
  void removeLayer(uid layerId);
  /// Adds a layer at the top of the list; setStack() then puts it at its place.
  void addItem(Layer::ptr mapping, const QIcon &icon, const QString &label);
  /// Moves the row at the top of the list at a row to another row.
  void moveItem(int row, int endRow);

  /**
   * Puts the rows of the layers in the order of the stack, under their groups. A layer the
   * list does not have is left out, as is a layer the stack does not have. Reads the model
   * again only when the order changed.
   */
  void setStack(const QList<StackRow> &stack);

  /// Sets what the row of a group shows; the row is drawn again when it is in the list.
  void setGroupRow(const GroupRow &group);
  /// Returns what the row of a group shows, or a GroupRow without id.
  GroupRow groupRow(uid groupId) const;

  /// Tells the views to read the whole model again.
  void updateModel();
  /// Removes every row.
  void clear();

  /// Returns the index of the name of the layer at a row.
  QModelIndex getIndexFromRow(int row);
  /// Returns the row of a layer, or -1.
  int getItemRowFromId(uid id) const;
  /// Returns the id of the layer of a row (see layerIdOf()).
  uid getItemId(const QModelIndex &index) const;
  /// Returns the index of the eye of a layer.
  QModelIndex getIndexFromId(uid id) const;
  /// Returns the index of a column of the row of a layer, wherever it is, or an invalid index.
  QModelIndex layerIndex(uid layerId, int column = MM::HideColumn) const;
  /// Returns the index of a column of the row of a group, or an invalid index.
  QModelIndex groupIndex(uid groupId, int column = MM::HideColumn) const;
  /// Returns the index of a column of the row that holds the effects of a group, or an invalid
  /// index when the group has no effects.
  QModelIndex groupEffectsIndex(uid groupId, int column = MM::HideColumn) const;

  /// Returns what a row stands for.
  RowKind rowKind(const QModelIndex &index) const;
  /// Returns the id of what a row stands for: a layer, or what a child row shows.
  uid rowId(const QModelIndex &index) const;
  /// Returns the id of the layer of a row: the layer itself, or the layer a child row is
  /// under; NULL_UID for a group.
  uid layerIdOf(const QModelIndex &index) const;
  /// Returns the id of the group of a row (see GroupIdRole).
  uid groupIdOf(const QModelIndex &index) const;

  /// Replaces the rows attached under a layer; rows with the same ids, in the same order, are
  /// changed in place. Does nothing for an unknown layer.
  void setChildRows(uid layerId, const QList<ChildRow> &children);
  /// Returns the rows attached under a layer.
  QList<ChildRow> childRows(uid layerId) const;
  /// Returns whether at least one row has rows under it: a layer with an effect, or a group.
  bool hasChildRows() const;

  /// Replaces the rows of the effects of a group, under a row that comes before its layers
  /// (see RowKind::GroupEffects), as setChildRows() does for a layer. That row comes with the
  /// first effect and goes with the last. Kept for a group the list does not show yet.
  void setGroupChildRows(uid groupId, const QList<ChildRow> &children);
  /// Returns the rows attached under a group.
  QList<ChildRow> groupChildRows(uid groupId) const;

  /**
   * Returns, in element and elementId, the element whose effects a row shows or holds: a
   * layer or a group for their own rows, the element a child row is under for that row.
   * Returns false for an invalid index.
   */
  bool effectOwnerOf(const QModelIndex &index, LinkTarget::ElementKind *element, uid *elementId) const;

signals:
  /// Requests a new project row for the single layer, in no group, dragged by the view
  /// between two rows of the top level.
  void layerMoveRequested(uid layerId, int to);

  /**
   * Requests to put the layers dragged by the view, in this order, in a group from index among
   * its layers, or, when groupId is NULL_UID, out of any group from index among the rows of
   * the top level: see MappingManager::placeLayers().
   */
  void layersPlaceRequested(const QVector<uid>& layerIds, uid groupId, int index);

  /**
   * Requests copies of the layers dragged by the view with the copy action (Ctrl, or Option on
   * macOS), put in this order where layersPlaceRequested() would put the layers themselves;
   * index counts the rows as they are before the copies are made.
   */
  void layersCopyRequested(const QVector<uid>& layerIds, uid groupId, int index);

  /**
   * Asks to put a dragged effect at rank in the effects of a layer or a group; rank counts the
   * rows as they are before the effect leaves its own. With copy (the copy key), a copy goes
   * there and the effect stays where it is.
   */
  void effectDropRequested(const mmp::EffectDrag& drag, mmp::LinkTarget::ElementKind element, uid elementId,
                           int rank, bool copy);

  /// Requests to move the group dragged by the view to a row of the top level, counted before
  /// it leaves its own: see MappingManager::moveGroup().
  void groupMoveRequested(uid groupId, int index);

  /**
   * Tells that the switch of a child row was clicked, under a layer or a group: on is the
   * value asked for. The row does not change by itself; it follows the setting through
   * setChildRows() or setGroupChildRows().
   */
  void childSwitchToggled(mmp::LinkTarget::ElementKind element, uid elementId, uid childId, bool on);

private:
  struct LayerItem {
    int id;
    QIcon icon;
    QString label;
    bool isLocked;
    bool isVisible;
    bool isSolo;
    QString blend;
    QList<ChildRow> children;
  };

  /// A row at the top of the tree: a layer in no group, or a group and its layers.
  struct TopRow {
    uid groupId = NULL_UID;   ///< The group, or NULL_UID for a layer in no group.
    QList<LayerItem> layers;  ///< The layer, or the layers of the group, from the top.
  };

  /// Returns the layer of the row of an index, or nullptr when it is not the row of a layer.
  const LayerItem* _layerAt(const QModelIndex &index) const;
  LayerItem* _layerAt(const QModelIndex &index);

  /// Returns the top row of the row of a group, or nullptr when it is not the row of a group.
  const TopRow* _groupAt(const QModelIndex &index) const;

  /// Returns the layer a child row is under, or nullptr.
  const LayerItem* _parentItem(const QModelIndex &index) const;

  /// Returns whether an index is the row that holds the effects of a group; groupId, if given,
  /// receives the group.
  bool _isGroupEffectsRow(const QModelIndex &index, uid *groupId = nullptr) const;

  /// Returns the row of an effect of a group, or nullptr when the index is not one; groupId, if
  /// given, receives the group.
  const ChildRow* _groupChildAt(const QModelIndex &index, uid *groupId = nullptr) const;

  /// Returns a row attached under a layer or a group, or nullptr.
  const ChildRow* _childAt(const QModelIndex &index) const;

  /// Returns the number of effects of a group.
  int _groupChildCount(uid groupId) const;

  /// Returns the number of rows under a group before its layers: 1, the row of its effects,
  /// when it has some, else 0.
  int _groupHeadRows(uid groupId) const;

  /// Returns the names of the effects of a group that act on its layers, turned on and drawn,
  /// in their order (see the tooltip of a layer).
  QStringList _groupEffectNames(uid groupId) const;

  /// Tells the views that the rows of the layers of a group changed, as their mark does when
  /// the effects of the group change.
  void _groupLayersChanged(uid groupId);

  /// Returns, in element, elementId and rank, where an effect dropped at row under parent
  /// goes; false when it goes nowhere.
  bool _effectDropPlace(int row, const QModelIndex &parent, LinkTarget::ElementKind *element,
                        uid *elementId, int *rank) const;

  /// Finds a layer: its top row, and its row in its group or -1. Returns false when unknown.
  bool _locate(uid layerId, int* topRow, int* groupRow) const;

  /// Returns the top row of a group, or -1.
  int _topRowOfGroup(uid groupId) const;

  /// Returns the place of a layer among all the layers, from the top, or -1.
  int _flatRow(uid layerId) const;

  /// Emits dataChanged for all the columns of a row.
  void _rowChanged(const QModelIndex &index);

  QList<TopRow> _rows;

  /// Whether the drag in a view of the model carries an effect.
  bool _effectDragged = false;

  /// The row pressed last in a view of the model.
  QPersistentModelIndex _pressedRow;

  /// Tells whether a dragged effect may go to a layer.
  EffectDropFilter _effectDropFilter;
  QHash<uid, GroupRow> _groupRows;

  /// The rows of the effects of each group, by the id of the group.
  QHash<uid, QList<ChildRow>> _groupChildren;

  /// The groups whose row of effects is folded, as the view told; for the time of the session.
  QSet<uid> _foldedGroupEffects;
};

}

#endif // LAYERTREEMODEL_H
