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
#include <QList>
#include <QIcon>
#include <QDebug>
#include <QMimeData>

#include "MM.h"
#include "Layer.h"

namespace mmp {

typedef int uid;

/**
 * The list of layers, as a tree with three columns: the eye, the icon and name, and the
 * buttons. Each layer is a row at the top of the tree, the first one being the layer drawn
 * last. Rows can be attached under a layer: they follow it when it moves and go with it when
 * it is removed.
 */
class LayerTreeModel : public QAbstractItemModel
{
  Q_OBJECT

public:
  /// What a row of the tree stands for.
  enum class RowKind {
    Layer, ///< A layer of the stack, at the top of the tree.
    Child  ///< A row attached under a layer (later: an effect, the layers of a group).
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

  /// A row attached under a layer.
  struct ChildRow {
    uid id;        ///< Id of what the row stands for.
    QIcon icon;    ///< Icon shown before the name.
    QString label; ///< Name shown in the row.
    bool enabled = true;   ///< Whether the switch of the row is on.
    QString switchSetting; ///< Setting of the layer the switch writes; empty: no switch, no buttons.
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
  bool dropMimeData(const QMimeData *data, Qt::DropAction action,
                        int row, int column, const QModelIndex &parent) override;

  bool setData(const QModelIndex &index, const QVariant &value, int role) override;

  /// Removes the layer at a row, with the rows attached under it.
  void removeItem(int index);
  /// Adds a layer at the top of the list.
  void addItem(Layer::ptr mapping, const QIcon &icon, const QString &label);
  /// Moves the layer at a row to another row.
  void moveItem(int row, int endRow);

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

  /// Returns what a row stands for.
  RowKind rowKind(const QModelIndex &index) const;
  /// Returns the id of what a row stands for: a layer, or what a child row shows.
  uid rowId(const QModelIndex &index) const;
  /// Returns the id of the layer of a row: the layer itself, or the layer a child row is under.
  uid layerIdOf(const QModelIndex &index) const;

  /// Replaces the rows attached under a layer; rows with the same ids, in the same order, are
  /// changed in place. Does nothing for an unknown layer.
  void setChildRows(uid layerId, const QList<ChildRow> &children);
  /// Returns the rows attached under a layer.
  QList<ChildRow> childRows(uid layerId) const;
  /// Returns whether at least one layer has a row under it.
  bool hasChildRows() const;

signals:
  /// Requests a new project row for the single layer dragged by the view.
  void layerMoveRequested(uid layerId, int to);

  /**
   * Tells that the switch of a child row was clicked: on is the value asked for. The row does
   * not change by itself; it follows the setting through setChildRows().
   */
  void childSwitchToggled(uid layerId, uid childId, bool on);

private:
  struct LayerItem {
    int id;
    QIcon icon;
    QString label;
    bool isLocked;
    bool isVisible;
    bool isSolo;
    QList<ChildRow> children;
  };

  /// Returns whether an index is a row at the top of the tree, that is a layer.
  bool _isLayerIndex(const QModelIndex &index) const;

  /// Returns the layer of a child index, or nullptr.
  const LayerItem* _parentItem(const QModelIndex &index) const;

  QList<LayerItem> layerList;
};

}

#endif // LAYERTREEMODEL_H
