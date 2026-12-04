/*
 * SourceItemDelegate.h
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

#ifndef SOURCEITEMDELEGATE_H
#define SOURCEITEMDELEGATE_H

#include <QStyledItemDelegate>

#include "MM.h"

namespace mmp {

typedef int uid;

/// The buttons painted on the row of an effect in the list of sources.
enum class SourceEffectButton { Switch, Remove };

/// Returns the rectangle of a button in the row of an effect, for painting it, for knowing
/// where it is clicked and for outlining it.
QRect sourceEffectButtonRect(SourceEffectButton button, const QRect& row);

/**
 * Paints the rows of the list of sources, and on the row of an effect, at its right, the eye
 * that turns it on or off and the cross that removes it, as on the rows of the list of layers.
 * While learning, the eye is outlined, and a click on it chooses the switch setting of the
 * effect, on its source.
 */
class SourceItemDelegate : public QStyledItemDelegate
{
  Q_OBJECT

public:
  SourceItemDelegate(QObject* parent = nullptr);

  void paint(QPainter* painter, const QStyleOptionViewItem& option,
             const QModelIndex& index) const override;

  /// Shows the name of the button under the mouse, and the key linked to it.
  bool helpEvent(QHelpEvent* event, QAbstractItemView* view,
                 const QStyleOptionViewItem& option, const QModelIndex& index) override;

signals:
  /// Tells that the eye of an effect was clicked: on is the value asked for.
  void effectSwitchToggled(uid sourceId, uid effectId, bool on);

  /// Tells that the cross of an effect was clicked.
  void effectRemoved(uid sourceId, uid effectId);

protected:
  bool editorEvent(QEvent* event, QAbstractItemModel* model,
                   const QStyleOptionViewItem& option, const QModelIndex& index) override;
};

}

#endif // SOURCEITEMDELEGATE_H
