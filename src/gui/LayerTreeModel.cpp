/*
 * LayerTreeModel.cpp
 *
 * (c) 2016 Dame Diongue -- baydamd(@)gmail(.)com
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

#include "LayerTreeModel.h"
#include <QIODevice>

namespace mmp {

namespace {

/// Number of columns: the eye, the icon and name, the buttons.
const int COLUMN_COUNT = 3;

/// Internal id of the rows at the top of the tree, the layers. The internal id of a child row
/// is the id of its layer, and the ids of layers start at 1.
const quintptr LAYER_ROW_INTERNAL_ID = 0;

/// Height of a row, in pixels.
const int ROW_HEIGHT = 40;

/// Returns the size of a cell of a column, or nothing for an unknown column.
QVariant rowSizeHint(int column)
{
  if (column == MM::HideColumn)
    return QSize(MM::MAPPING_LIST_HIDE_COLUMN, ROW_HEIGHT);
  if (column == MM::IconAndNameColum)
    return QSize(MM::MAPPING_LIST_NAME_COLUMN, ROW_HEIGHT);
  if (column == MM::GroupButtonColum)
    return QSize(MM::MAPPING_LIST_BUTTONS_COLUMN, ROW_HEIGHT);
  return QVariant();
}

} // namespace

LayerTreeModel::LayerTreeModel(QObject *parent) :
  QAbstractItemModel(parent) {}

QModelIndex LayerTreeModel::index(int row, int column, const QModelIndex &parent) const
{
  if (!hasIndex(row, column, parent))
    return QModelIndex();
  if (!parent.isValid())
    return createIndex(row, column, LAYER_ROW_INTERNAL_ID);
  // Only layers have rows under them.
  return createIndex(row, column, quintptr(layerList.at(parent.row()).id));
}

QModelIndex LayerTreeModel::parent(const QModelIndex &child) const
{
  if (!child.isValid() || child.internalId() == LAYER_ROW_INTERNAL_ID)
    return QModelIndex();
  const int row = getItemRowFromId(uid(child.internalId()));
  return row < 0 ? QModelIndex() : createIndex(row, 0, LAYER_ROW_INTERNAL_ID);
}

int LayerTreeModel::rowCount(const QModelIndex &parent) const
{
  if (!parent.isValid())
    return layerList.size();
  // Rows hang from the first column of a layer; child rows have none under them.
  if (parent.column() != 0 || !_isLayerIndex(parent))
    return 0;
  return layerList.at(parent.row()).children.size();
}

int LayerTreeModel::columnCount(const QModelIndex &parent) const
{
  Q_UNUSED(parent)
  return COLUMN_COUNT;
}

QVariant LayerTreeModel::data(const QModelIndex &index, int role) const
{
  if (!index.isValid())
    return QVariant();

  if (role == RowKindRole)
    return int(rowKind(index));

  if (role == LayerIdRole)
    return QVariant(layerIdOf(index));

  if (const LayerItem* layer = _parentItem(index)) {
    // A child row shows a name and an icon, and a switch when it has a setting to write.
    const ChildRow& child = layer->children.at(index.row());
    switch (role) {
    case Qt::SizeHintRole:
      return rowSizeHint(index.column());
    case Qt::UserRole:
      return QVariant(child.id);
    case SwitchSettingRole:
      return child.switchSetting;
    case Qt::CheckStateRole:
      if (child.switchSetting.isEmpty())
        return QVariant();
      return child.enabled ? Qt::Checked : Qt::Unchecked;
    case Qt::EditRole:
    case Qt::DisplayRole:
      return QVariant(child.label);
    case Qt::DecorationRole:
      return child.icon;
    default:
      return QVariant();
    }
  }

  switch (role) {
  case Qt::CheckStateRole:
    return layerList.at(index.row()).isVisible ? Qt::Checked : Qt::Unchecked;

  case Qt::SizeHintRole:
    return rowSizeHint(index.column());

  case Qt::CheckStateRole + 1:
    return layerList.at(index.row()).isSolo ? Qt::Checked : Qt::Unchecked;

  case Qt::CheckStateRole + 2:
    return layerList.at(index.row()).isLocked ? Qt::Checked : Qt::Unchecked;

  case Qt::UserRole:
    return QVariant(layerList.at(index.row()).id);

  case Qt::EditRole:
    return QVariant(layerList.at(index.row()).label);

  case Qt::DisplayRole:
    return QVariant(layerList.at(index.row()).label);

  case Qt::DecorationRole:
    return layerList.at(index.row()).icon;

  case Qt::ToolTipRole:
    return QString("ID: %1").arg(layerList.at(index.row()).id);

  default:
    return QVariant();
  }

  return QVariant();
}

Qt::ItemFlags LayerTreeModel::flags(const QModelIndex &index) const
{
  if (!index.isValid())
    return Qt::NoItemFlags;

  // A child row can be selected; what else it allows comes with what it stands for.
  if (!_isLayerIndex(index))
    return Qt::ItemIsEnabled | Qt::ItemIsSelectable;

  if (index.column() == MM::IconAndNameColum)
    return Qt::ItemIsEnabled | Qt::ItemIsSelectable |
        Qt::ItemIsEditable | Qt::ItemIsDragEnabled | Qt::ItemIsDropEnabled;

  return Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable |
      Qt::ItemIsDragEnabled | Qt::ItemIsDropEnabled;
}

Qt::DropActions LayerTreeModel::supportedDropActions() const
{
  return Qt::MoveAction;
}

#define MIMETYPE QLatin1String("mapping/model.item.list")

QStringList LayerTreeModel::mimeTypes() const
{
  QStringList types;
  types << MIMETYPE;
  return types;
}

QMimeData *LayerTreeModel::mimeData(const QModelIndexList &indexes) const
{
  QMimeData *mimeData = QAbstractItemModel::mimeData(indexes);
  QByteArray encodeData;
  QDataStream stream(&encodeData, QIODevice::WriteOnly);

  for (QModelIndex index: indexes) {
    if (index.isValid() && _isLayerIndex(index)) {
      if (index.column() == MM::HideColumn) {
        int id = data(index, Qt::UserRole).toInt();
        stream << id;
        break; // Just take a first index and go
      }
    }
  }

  mimeData->setData(MIMETYPE, encodeData);

  return mimeData;
}

bool LayerTreeModel::dropMimeData(const QMimeData *data, Qt::DropAction action, int row, int column, const QModelIndex &parent)
{
  if (!data->hasFormat(MIMETYPE)
      || column > 0)
    return false;

  if (action == Qt::IgnoreAction)
    return true;

  QByteArray encoded = data->data(MIMETYPE);
  QDataStream stream(&encoded, QIODevice::ReadOnly);
  int id;
  stream >> id;
  if (stream.status() != QDataStream::Ok)
    return false;
  const int from = getItemRowFromId(id);
  if (from < 0)
    return false;

  // A drop between rows names the insertion gap before removal of the dragged row.
  // A drop onto a layer names its final row directly.
  int to;
  if (parent.isValid()) {
    to = getItemRowFromId(layerIdOf(parent));
    if (to < 0)
      return false;
  } else {
    const int gap = row < 0 ? int(layerList.size()) : qMin(row, int(layerList.size()));
    to = gap > from ? gap - 1 : gap;
  }
  if (to != from)
    emit layerMoveRequested(id, to);
  return true;
}

bool LayerTreeModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
  if (!index.isValid())
    return false;

  // Child rows are changed by setChildRows() only; their switch asks for a change.
  if (const LayerItem* layer = _parentItem(index)) {
    const ChildRow& child = layer->children.at(index.row());
    if (role != Qt::CheckStateRole || value.typeId() != QMetaType::Bool
        || index.column() != MM::HideColumn || child.switchSetting.isEmpty())
      return false;
    emit childSwitchToggled(layer->id, child.id, value.toBool());
    return true;
  }

  if (role == Qt::CheckStateRole && value.typeId() == QMetaType::Bool) {
    if (layerList[index.row()].isVisible != value.toBool()) {
      layerList[index.row()].isVisible = value.toBool();
      emit dataChanged(index, index);
      return true;
    }
  }

  if (role == Qt::CheckStateRole + 1 && value.typeId() == QMetaType::Bool) {
    if (layerList[index.row()].isSolo != value.toBool()) {
      layerList[index.row()].isSolo = value.toBool();
      emit dataChanged(index, index);
      return true;
    }
  }

  if (role == Qt::CheckStateRole + 2 && value.typeId() == QMetaType::Bool) {
    if (layerList[index.row()].isLocked != value.toBool()) {
      layerList[index.row()].isLocked = value.toBool();
      emit dataChanged(index, index);
      return true;
    }
  }

  // Note: Removed the check for column as this was blocking OSC from changing name.
  if (role == Qt::EditRole /* && index.column() == MM::IconAndNameColum*/) {
    if (layerList[index.row()].label != value.toString()) {
      layerList[index.row()].label = value.toString();
      emit dataChanged(index, index);
      return true;
    }
  }

  return false;
}

void LayerTreeModel::removeItem(int index)
{
  if (index < 0 || index >= layerList.size())
    return;
  // The main window reads the whole model again right after, as it always did.
  beginResetModel();
  layerList.removeAt(index);
  endResetModel();
}

void LayerTreeModel::moveItem(int row, int endRow)
{
  if (beginMoveRows(QModelIndex(), row, row, QModelIndex(), (row < endRow ? endRow+1 : endRow)))
  {
    layerList.move(row, endRow);
    endMoveRows();
  }
}

void LayerTreeModel::addItem(Layer::ptr mapping, const QIcon &icon, const QString &label)
{
  LayerItem item;

  item.id = mapping->getId();
  item.icon = icon;
  item.label = label;
  item.isVisible = mapping->isVisible();
  item.isLocked = mapping->isLocked();
  item.isSolo = mapping->isSolo();
  // The main window reads the whole model again right after, as it always did.
  beginResetModel();
  layerList.insert(0, item);
  endResetModel();
}

void LayerTreeModel::updateModel()
{
  beginResetModel();
  endResetModel();
}

void LayerTreeModel::clear()
{
  beginResetModel();
  layerList.clear();
  endResetModel();
}

QModelIndex LayerTreeModel::getIndexFromRow(int row)
{
  return index(row, MM::IconAndNameColum);
}

int LayerTreeModel::getItemRowFromId(uid id) const
{
  for ( int row = 0; row < layerList.size(); row++) {
    int itemId = layerList.at(row).id;
    if (itemId == id)
      return row;
  }

  return -1;
}

QModelIndex LayerTreeModel::getIndexFromId(uid id) const
{
  return index(getItemRowFromId(id), MM::HideColumn);
}

uid LayerTreeModel::getItemId(const QModelIndex &index) const
{
  return layerIdOf(index);
}

LayerTreeModel::RowKind LayerTreeModel::rowKind(const QModelIndex &index) const
{
  return _isLayerIndex(index) ? RowKind::Layer : RowKind::Child;
}

uid LayerTreeModel::rowId(const QModelIndex &index) const
{
  return data(index, Qt::UserRole).toInt();
}

uid LayerTreeModel::layerIdOf(const QModelIndex &index) const
{
  if (!index.isValid())
    return NULL_UID;
  if (index.internalId() != LAYER_ROW_INTERNAL_ID)
    return uid(index.internalId());
  return layerList.at(index.row()).id;
}

void LayerTreeModel::setChildRows(uid layerId, const QList<ChildRow> &children)
{
  const int row = getItemRowFromId(layerId);
  if (row < 0)
    return;
  const QModelIndex layer = index(row, 0);

  QList<ChildRow>& current = layerList[row].children;

  // The same rows with other values, such as a switch: changed in place, so that a selected
  // row stays selected.
  bool sameRows = !children.isEmpty() && current.size() == children.size();
  for (int i = 0; sameRows && i < children.size(); i++)
    sameRows = current.at(i).id == children.at(i).id;
  if (sameRows) {
    current = children;
    emit dataChanged(index(0, 0, layer), index(children.size() - 1, columnCount(layer) - 1, layer));
    return;
  }

  if (!current.isEmpty()) {
    beginRemoveRows(layer, 0, current.size() - 1);
    current.clear();
    endRemoveRows();
  }
  if (!children.isEmpty()) {
    beginInsertRows(layer, 0, children.size() - 1);
    current = children;
    endInsertRows();
  }
}

QList<LayerTreeModel::ChildRow> LayerTreeModel::childRows(uid layerId) const
{
  const int row = getItemRowFromId(layerId);
  return row < 0 ? QList<ChildRow>() : layerList.at(row).children;
}

bool LayerTreeModel::hasChildRows() const
{
  for (const LayerItem& layer : layerList) {
    if (!layer.children.isEmpty())
      return true;
  }
  return false;
}

bool LayerTreeModel::_isLayerIndex(const QModelIndex &index) const
{
  return index.isValid() && index.internalId() == LAYER_ROW_INTERNAL_ID;
}

const LayerTreeModel::LayerItem* LayerTreeModel::_parentItem(const QModelIndex &index) const
{
  if (!index.isValid() || index.internalId() == LAYER_ROW_INTERNAL_ID)
    return nullptr;
  const int row = getItemRowFromId(uid(index.internalId()));
  return row < 0 ? nullptr : &layerList.at(row);
}

}
