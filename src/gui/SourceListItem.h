/*
 * SourceListItem.h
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

#ifndef SOURCELISTITEM_H
#define SOURCELISTITEM_H

#include <QIcon>
#include <QString>
#include <QTreeWidgetItem>

namespace mmp {

typedef int uid;

/**
 * Makes the row of a source in the list of sources (the tab "Library"), a tree whose rows
 * have no child yet. The row shows an icon and a name, keeps the id of the source, and can be
 * dragged between two other rows but never dropped onto one.
 */
QTreeWidgetItem* makeSourceListItem(uid sourceId, const QIcon& icon, const QString& name);

/// The role of a row of the list of sources that tells it is an effect, as a bool.
const int SourceEffectRole = Qt::UserRole + 1;

/// The role of the row of an effect that gives the path of its switch setting in the settings
/// of its source, such as "effect/3/enabled".
const int SourceEffectSwitchRole = Qt::UserRole + 2;

/// The role of the row of an effect that tells whether it is on, as a bool.
const int SourceEffectEnabledRole = Qt::UserRole + 3;

/**
 * Makes the row of an effect, to put under the row of its source: an icon, a name, and an eye
 * and a cross painted by SourceItemDelegate. It is dragged (see SourceTreeWidget), but is not
 * a place to drop: an effect goes above or below it.
 */
QTreeWidgetItem* makeEffectListItem(uid effectId, const QIcon& icon, const QString& name,
                                    bool enabled, const QString& switchSetting);

/// Returns whether a row of the list of sources is that of an effect.
bool isEffectListItem(const QTreeWidgetItem& item);

/// Returns the id of the effect of a row made by makeEffectListItem().
uid effectListItemId(const QTreeWidgetItem& item);

/// Returns the id of the source of a row of the list of sources.
uid sourceListItemId(const QTreeWidgetItem& item);

/// Changes the id of the source of a row of the list of sources.
void setSourceListItemId(QTreeWidgetItem& item, uid sourceId);

}

#endif // SOURCELISTITEM_H
