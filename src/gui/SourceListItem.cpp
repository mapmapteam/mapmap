/*
 * SourceListItem.cpp
 *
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

#include "SourceListItem.h"

namespace mmp {

namespace {

/// The only column of the list of sources.
const int SOURCE_COLUMN = 0;

} // namespace

QTreeWidgetItem* makeSourceListItem(uid sourceId, const QIcon& icon, const QString& name)
{
  QTreeWidgetItem* item = new QTreeWidgetItem;
  item->setIcon(SOURCE_COLUMN, icon);
  item->setText(SOURCE_COLUMN, name);
  setSourceListItemId(*item, sourceId); // TODO: could possibly be replaced by a Source pointer
  item->setToolTip(SOURCE_COLUMN, QString("ID: %1").arg(sourceId));
  // A source is dropped between two others, never onto one.
  item->setFlags(item->flags() & ~Qt::ItemIsDropEnabled);
  return item;
}

QTreeWidgetItem* makeEffectListItem(uid effectId, const QIcon& icon, const QString& name,
                                    bool enabled, const QString& switchSetting)
{
  QTreeWidgetItem* item = new QTreeWidgetItem;
  item->setIcon(SOURCE_COLUMN, icon);
  item->setText(SOURCE_COLUMN, name);
  item->setData(SOURCE_COLUMN, Qt::UserRole, effectId);
  item->setData(SOURCE_COLUMN, SourceEffectRole, true);
  item->setData(SOURCE_COLUMN, SourceEffectSwitchRole, switchSetting);
  item->setData(SOURCE_COLUMN, SourceEffectEnabledRole, enabled);
  item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsDragEnabled);
  return item;
}

bool isEffectListItem(const QTreeWidgetItem& item)
{
  return item.data(SOURCE_COLUMN, SourceEffectRole).toBool();
}

uid effectListItemId(const QTreeWidgetItem& item)
{
  return item.data(SOURCE_COLUMN, Qt::UserRole).toInt();
}

uid sourceListItemId(const QTreeWidgetItem& item)
{
  return item.data(SOURCE_COLUMN, Qt::UserRole).toInt();
}

void setSourceListItemId(QTreeWidgetItem& item, uid sourceId)
{
  item.setData(SOURCE_COLUMN, Qt::UserRole, sourceId);
}

}
