/*
 * LayerTreeModel.cpp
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

#include "LayerTreeModel.h"
#include <QIODevice>

namespace mmp {

namespace {

/// Number of columns: the eye, the icon and name, the buttons.
const int COLUMN_COUNT = 3;

/// Internal id of the rows at the top of the tree: the layers in no group and the groups.
const quintptr TOP_ROW_INTERNAL_ID = 0;

/// Mark of the internal id of the rows under a group: the id of the group, with this bit. The
/// internal id of a row under a layer is the id of its layer; the ids of layers and of groups
/// start at 1 and stay below it.
const quintptr UNDER_GROUP_MARK = quintptr(1) << 30;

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

bool isUnderGroup(quintptr internalId)
{
  return internalId != TOP_ROW_INTERNAL_ID && (internalId & UNDER_GROUP_MARK);
}

uid groupOfInternalId(quintptr internalId)
{
  return uid(internalId & ~UNDER_GROUP_MARK);
}

bool sameGroupRow(const LayerTreeModel::GroupRow& a, const LayerTreeModel::GroupRow& b)
{
  return a.id == b.id && a.label == b.label && a.icon.cacheKey() == b.icon.cacheKey()
      && a.visible == b.visible && a.solo == b.solo && a.locked == b.locked
      && a.collapsed == b.collapsed;
}

} // namespace

LayerTreeModel::LayerTreeModel(QObject *parent) :
  QAbstractItemModel(parent) {}

QModelIndex LayerTreeModel::index(int row, int column, const QModelIndex &parent) const
{
  if (!hasIndex(row, column, parent))
    return QModelIndex();
  if (!parent.isValid())
    return createIndex(row, column, TOP_ROW_INTERNAL_ID);
  if (const TopRow* group = _groupAt(parent))
    return createIndex(row, column, UNDER_GROUP_MARK | quintptr(group->groupId));
  if (const LayerItem* layer = _layerAt(parent))
    return createIndex(row, column, quintptr(layer->id));
  return QModelIndex();
}

QModelIndex LayerTreeModel::parent(const QModelIndex &child) const
{
  if (!child.isValid() || child.internalId() == TOP_ROW_INTERNAL_ID)
    return QModelIndex();
  if (isUnderGroup(child.internalId())) {
    const int row = _topRowOfGroup(groupOfInternalId(child.internalId()));
    return row < 0 ? QModelIndex() : createIndex(row, 0, TOP_ROW_INTERNAL_ID);
  }
  // A row under a layer, which is at the top or under its group.
  int topRow, groupRow;
  if (!_locate(uid(child.internalId()), &topRow, &groupRow))
    return QModelIndex();
  if (groupRow < 0)
    return createIndex(topRow, 0, TOP_ROW_INTERNAL_ID);
  return createIndex(groupRow, 0, UNDER_GROUP_MARK | quintptr(_rows.at(topRow).groupId));
}

int LayerTreeModel::rowCount(const QModelIndex &parent) const
{
  if (!parent.isValid())
    return _rows.size();
  // Rows hang from the first column; child rows have none under them.
  if (parent.column() != 0)
    return 0;
  if (const TopRow* group = _groupAt(parent))
    return group->layers.size();
  if (const LayerItem* layer = _layerAt(parent))
    return layer->children.size();
  return 0;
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

  if (role == GroupIdRole)
    return QVariant(groupIdOf(index));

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

  if (const TopRow* top = _groupAt(index)) {
    const GroupRow group = groupRow(top->groupId);
    switch (role) {
    case Qt::SizeHintRole:
      return rowSizeHint(index.column());
    case Qt::CheckStateRole:
      return group.visible ? Qt::Checked : Qt::Unchecked;
    case SoloRole:
      return group.solo ? Qt::Checked : Qt::Unchecked;
    case LockedRole:
      return group.locked ? Qt::Checked : Qt::Unchecked;
    case CollapsedRole:
      return group.collapsed;
    case Qt::UserRole:
      return QVariant(top->groupId);
    case Qt::EditRole:
      return group.label;
    case Qt::DisplayRole:
      // Folded, a group tells how many layers it hides.
      if (group.collapsed)
        return QString("%1 (%2)").arg(group.label).arg(top->layers.size());
      return group.label;
    case Qt::DecorationRole:
      return group.icon;
    case Qt::ToolTipRole:
      return QString("ID: %1").arg(top->groupId);
    default:
      return QVariant();
    }
  }

  const LayerItem* layer = _layerAt(index);
  if (!layer)
    return QVariant();

  switch (role) {
  case Qt::CheckStateRole:
    return layer->isVisible ? Qt::Checked : Qt::Unchecked;

  case Qt::SizeHintRole:
    return rowSizeHint(index.column());

  case SoloRole:
    return layer->isSolo ? Qt::Checked : Qt::Unchecked;

  case LockedRole:
    return layer->isLocked ? Qt::Checked : Qt::Unchecked;

  case Qt::UserRole:
    return QVariant(layer->id);

  case Qt::EditRole:
  case Qt::DisplayRole:
    return QVariant(layer->label);

  case Qt::DecorationRole:
    return layer->icon;

  case Qt::ToolTipRole:
    return QString("ID: %1").arg(layer->id);

  default:
    return QVariant();
  }
}

Qt::ItemFlags LayerTreeModel::flags(const QModelIndex &index) const
{
  if (!index.isValid())
    return Qt::NoItemFlags;

  // A child row can be selected; what else it allows comes with what it stands for.
  if (rowKind(index) == RowKind::Child)
    return Qt::ItemIsEnabled | Qt::ItemIsSelectable;

  // A group is renamed and switched as a layer; it is not dragged yet, and takes no drop.
  if (rowKind(index) == RowKind::Group) {
    if (index.column() == MM::IconAndNameColum)
      return Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsEditable;
    return Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable;
  }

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
    if (index.isValid() && rowKind(index) == RowKind::Layer) {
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
  // Rows are counted among all the layers, as the stack counts them.
  const int from = _flatRow(id);
  if (from < 0)
    return false;

  // A drop between rows names the insertion gap before removal of the dragged row.
  // A drop onto a layer names its final row directly. A group takes no drop yet.
  int to;
  if (parent.isValid()) {
    if (rowKind(parent) == RowKind::Group)
      return false;
    to = _flatRow(layerIdOf(parent));
    if (to < 0)
      return false;
  } else {
    const int gap = row < 0 ? int(_rows.size()) : qMin(row, int(_rows.size()));
    int layersAbove = 0;
    for (int i = 0; i < gap; i++)
      layersAbove += _rows.at(i).layers.size();
    to = layersAbove > from ? layersAbove - 1 : layersAbove;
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

  // The row of a group: what it shows changes, and the main window writes it to the group.
  if (const TopRow* top = _groupAt(index)) {
    GroupRow& group = _groupRows[top->groupId];
    group.id = top->groupId;
    bool* flag = nullptr;
    if (role == Qt::CheckStateRole)
      flag = &group.visible;
    else if (role == SoloRole)
      flag = &group.solo;
    else if (role == LockedRole)
      flag = &group.locked;
    else if (role == CollapsedRole)
      flag = &group.collapsed;
    if (flag && value.typeId() == QMetaType::Bool) {
      if (*flag == value.toBool())
        return false;
      *flag = value.toBool();
      _rowChanged(index);
      return true;
    }
    if (role == Qt::EditRole && group.label != value.toString()) {
      group.label = value.toString();
      _rowChanged(index);
      return true;
    }
    return false;
  }

  LayerItem* layer = _layerAt(index);
  if (!layer)
    return false;

  if (role == Qt::CheckStateRole && value.typeId() == QMetaType::Bool) {
    if (layer->isVisible != value.toBool()) {
      layer->isVisible = value.toBool();
      emit dataChanged(index, index);
      return true;
    }
  }

  if (role == SoloRole && value.typeId() == QMetaType::Bool) {
    if (layer->isSolo != value.toBool()) {
      layer->isSolo = value.toBool();
      emit dataChanged(index, index);
      return true;
    }
  }

  if (role == LockedRole && value.typeId() == QMetaType::Bool) {
    if (layer->isLocked != value.toBool()) {
      layer->isLocked = value.toBool();
      emit dataChanged(index, index);
      return true;
    }
  }

  // Note: Removed the check for column as this was blocking OSC from changing name.
  if (role == Qt::EditRole /* && index.column() == MM::IconAndNameColum*/) {
    if (layer->label != value.toString()) {
      layer->label = value.toString();
      emit dataChanged(index, index);
      return true;
    }
  }

  return false;
}

void LayerTreeModel::removeItem(int index)
{
  if (index < 0 || index >= _rows.size() || _rows.at(index).groupId != NULL_UID)
    return;
  removeLayer(_rows.at(index).layers.first().id);
}

void LayerTreeModel::removeLayer(uid layerId)
{
  int topRow, groupRow;
  if (!_locate(layerId, &topRow, &groupRow))
    return;
  // The main window reads the whole model again right after, as it always did.
  beginResetModel();
  if (groupRow < 0)
    _rows.removeAt(topRow);
  else
    _rows[topRow].layers.removeAt(groupRow);
  endResetModel();
}

void LayerTreeModel::moveItem(int row, int endRow)
{
  if (beginMoveRows(QModelIndex(), row, row, QModelIndex(), (row < endRow ? endRow+1 : endRow)))
  {
    _rows.move(row, endRow);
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
  TopRow top;
  top.layers << item;
  // The main window reads the whole model again right after, as it always did.
  beginResetModel();
  _rows.insert(0, top);
  endResetModel();
}

void LayerTreeModel::setStack(const QList<StackRow> &stack)
{
  // The rows of the layers, with what they show, by id.
  QHash<uid, LayerItem> items;
  for (const TopRow& top : std::as_const(_rows))
    for (const LayerItem& layer : top.layers)
      items.insert(layer.id, layer);

  QList<TopRow> rows;
  for (const StackRow& entry : stack) {
    if (entry.groupId == NULL_UID) {
      // Layers in no group: a row each.
      for (uid id : entry.layerIds)
        if (items.contains(id)) {
          TopRow top;
          top.layers << items.take(id);
          rows << top;
        }
      continue;
    }
    TopRow top;
    top.groupId = entry.groupId;
    for (uid id : entry.layerIds)
      if (items.contains(id))
        top.layers << items.take(id);
    rows << top;
    if (!_groupRows.contains(entry.groupId)) {
      GroupRow group;
      group.id = entry.groupId;
      _groupRows.insert(entry.groupId, group);
    }
  }

  // The same order: nothing to read again, so that the selection and the folds stay.
  bool same = rows.size() == _rows.size();
  for (int i = 0; same && i < rows.size(); i++) {
    same = rows.at(i).groupId == _rows.at(i).groupId
        && rows.at(i).layers.size() == _rows.at(i).layers.size();
    for (int j = 0; same && j < rows.at(i).layers.size(); j++)
      same = rows.at(i).layers.at(j).id == _rows.at(i).layers.at(j).id;
  }
  if (same)
    return;

  beginResetModel();
  _rows = rows;
  endResetModel();
}

void LayerTreeModel::setGroupRow(const GroupRow &group)
{
  if (group.id == NULL_UID)
    return;
  if (_groupRows.contains(group.id) && sameGroupRow(_groupRows.value(group.id), group))
    return;
  _groupRows.insert(group.id, group);
  const QModelIndex index = groupIndex(group.id);
  if (index.isValid())
    _rowChanged(index);
}

LayerTreeModel::GroupRow LayerTreeModel::groupRow(uid groupId) const
{
  return _groupRows.value(groupId);
}

void LayerTreeModel::updateModel()
{
  beginResetModel();
  endResetModel();
}

void LayerTreeModel::clear()
{
  beginResetModel();
  _rows.clear();
  _groupRows.clear();
  endResetModel();
}

QModelIndex LayerTreeModel::getIndexFromRow(int row)
{
  return index(row, MM::IconAndNameColum);
}

int LayerTreeModel::getItemRowFromId(uid id) const
{
  int topRow, groupRow;
  if (!_locate(id, &topRow, &groupRow))
    return -1;
  return groupRow < 0 ? topRow : groupRow;
}

QModelIndex LayerTreeModel::getIndexFromId(uid id) const
{
  return layerIndex(id, MM::HideColumn);
}

QModelIndex LayerTreeModel::layerIndex(uid layerId, int column) const
{
  int topRow, groupRow;
  if (!_locate(layerId, &topRow, &groupRow))
    return QModelIndex();
  if (groupRow < 0)
    return index(topRow, column);
  return index(groupRow, column, index(topRow, 0));
}

QModelIndex LayerTreeModel::groupIndex(uid groupId, int column) const
{
  const int row = _topRowOfGroup(groupId);
  return row < 0 ? QModelIndex() : index(row, column);
}

uid LayerTreeModel::getItemId(const QModelIndex &index) const
{
  return layerIdOf(index);
}

LayerTreeModel::RowKind LayerTreeModel::rowKind(const QModelIndex &index) const
{
  if (_groupAt(index))
    return RowKind::Group;
  if (_layerAt(index))
    return RowKind::Layer;
  return RowKind::Child;
}

uid LayerTreeModel::rowId(const QModelIndex &index) const
{
  return data(index, Qt::UserRole).toInt();
}

uid LayerTreeModel::layerIdOf(const QModelIndex &index) const
{
  if (!index.isValid())
    return NULL_UID;
  if (const LayerItem* layer = _layerAt(index))
    return layer->id;
  if (const LayerItem* layer = _parentItem(index))
    return layer->id;
  return NULL_UID;
}

uid LayerTreeModel::groupIdOf(const QModelIndex &index) const
{
  if (!index.isValid())
    return NULL_UID;
  if (const TopRow* group = _groupAt(index))
    return group->groupId;
  int topRow, groupRow;
  if (!_locate(layerIdOf(index), &topRow, &groupRow))
    return NULL_UID;
  return _rows.at(topRow).groupId;
}

void LayerTreeModel::setChildRows(uid layerId, const QList<ChildRow> &children)
{
  const QModelIndex layer = layerIndex(layerId, 0);
  LayerItem* item = _layerAt(layer);
  if (!item)
    return;

  QList<ChildRow>& current = item->children;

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
  const LayerItem* layer = _layerAt(layerIndex(layerId, 0));
  return layer ? layer->children : QList<ChildRow>();
}

bool LayerTreeModel::hasChildRows() const
{
  for (const TopRow& top : _rows) {
    if (top.groupId != NULL_UID)
      return true;
    for (const LayerItem& layer : top.layers)
      if (!layer.children.isEmpty())
        return true;
  }
  return false;
}

const LayerTreeModel::LayerItem* LayerTreeModel::_layerAt(const QModelIndex &index) const
{
  if (!index.isValid())
    return nullptr;
  if (index.internalId() == TOP_ROW_INTERNAL_ID) {
    if (index.row() < 0 || index.row() >= _rows.size() || _rows.at(index.row()).groupId != NULL_UID)
      return nullptr;
    return &_rows.at(index.row()).layers.first();
  }
  if (isUnderGroup(index.internalId())) {
    const int topRow = _topRowOfGroup(groupOfInternalId(index.internalId()));
    if (topRow < 0 || index.row() < 0 || index.row() >= _rows.at(topRow).layers.size())
      return nullptr;
    return &_rows.at(topRow).layers.at(index.row());
  }
  return nullptr;
}

LayerTreeModel::LayerItem* LayerTreeModel::_layerAt(const QModelIndex &index)
{
  return const_cast<LayerItem*>(std::as_const(*this)._layerAt(index));
}

const LayerTreeModel::TopRow* LayerTreeModel::_groupAt(const QModelIndex &index) const
{
  if (!index.isValid() || index.internalId() != TOP_ROW_INTERNAL_ID
      || index.row() < 0 || index.row() >= _rows.size() || _rows.at(index.row()).groupId == NULL_UID)
    return nullptr;
  return &_rows.at(index.row());
}

const LayerTreeModel::LayerItem* LayerTreeModel::_parentItem(const QModelIndex &index) const
{
  if (!index.isValid() || index.internalId() == TOP_ROW_INTERNAL_ID || isUnderGroup(index.internalId()))
    return nullptr;
  int topRow, groupRow;
  if (!_locate(uid(index.internalId()), &topRow, &groupRow))
    return nullptr;
  const LayerItem& layer = _rows.at(topRow).layers.at(groupRow < 0 ? 0 : groupRow);
  if (index.row() < 0 || index.row() >= layer.children.size())
    return nullptr;
  return &layer;
}

bool LayerTreeModel::_locate(uid layerId, int* topRow, int* groupRow) const
{
  for (int i = 0; i < _rows.size(); i++) {
    const TopRow& top = _rows.at(i);
    for (int j = 0; j < top.layers.size(); j++) {
      if (top.layers.at(j).id == layerId) {
        *topRow = i;
        *groupRow = top.groupId == NULL_UID ? -1 : j;
        return true;
      }
    }
  }
  return false;
}

int LayerTreeModel::_topRowOfGroup(uid groupId) const
{
  for (int i = 0; i < _rows.size(); i++)
    if (_rows.at(i).groupId != NULL_UID && _rows.at(i).groupId == groupId)
      return i;
  return -1;
}

int LayerTreeModel::_flatRow(uid layerId) const
{
  int row = 0;
  for (const TopRow& top : _rows)
    for (const LayerItem& layer : top.layers) {
      if (layer.id == layerId)
        return row;
      row++;
    }
  return -1;
}

void LayerTreeModel::_rowChanged(const QModelIndex &index)
{
  emit dataChanged(index.siblingAtColumn(0), index.siblingAtColumn(COLUMN_COUNT - 1));
}

}
