/*
 * SourceTreeWidget.cpp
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

#include "SourceTreeWidget.h"

#include <QDrag>
#include <QDragEnterEvent>

#include "SourceListItem.h"

namespace mmp {

SourceTreeWidget::SourceTreeWidget(QWidget* parent) :
  QTreeWidget(parent)
{
  setDragEnabled(true);
  setAcceptDrops(true);
  setDropIndicatorShown(true);
  // Not an internal move: effects come from the list of layers too.
  setDragDropMode(QAbstractItemView::DragDrop);
  // A drag moves; the copy key (Ctrl, or Option on macOS) copies an effect.
  setDefaultDropAction(Qt::MoveAction);
}

void SourceTreeWidget::setEffectDragged(bool dragged)
{
  QTreeWidgetItem* root = invisibleRootItem();
  root->setFlags(dragged ? root->flags() & ~Qt::ItemIsDropEnabled : root->flags() | Qt::ItemIsDropEnabled);
  for (int i = 0; i < topLevelItemCount(); i++) {
    QTreeWidgetItem* source = topLevelItem(i);
    source->setFlags(dragged ? source->flags() | Qt::ItemIsDropEnabled : source->flags() & ~Qt::ItemIsDropEnabled);
  }
}

QStringList SourceTreeWidget::mimeTypes() const
{
  return QTreeWidget::mimeTypes() << EffectDrag::MIME_TYPE;
}

Qt::DropActions SourceTreeWidget::supportedDropActions() const
{
  return Qt::MoveAction | Qt::CopyAction;
}

QMimeData* SourceTreeWidget::mimeData(const QList<QTreeWidgetItem*>& items) const
{
  if (items.size() == 1 && isEffectListItem(*items.first()) && items.first()->parent()) {
    EffectDrag drag;
    drag.element = LinkTarget::SourceElement;
    drag.elementId = sourceListItemId(*items.first()->parent());
    drag.effectId = effectListItemId(*items.first());
    return drag.toMimeData();
  }
  return QTreeWidget::mimeData(items);
}

bool SourceTreeWidget::dropMimeData(QTreeWidgetItem* parent, int index, const QMimeData* data,
                                    Qt::DropAction action)
{
  // Only effects are dropped through here: the list moves its sources itself.
  EffectDrag drag;
  uid sourceId;
  if (!EffectDrag::fromMimeData(data, &drag) || !_effectDropPlace(parent, &sourceId))
    return false;
  if (_effectDropFilter && !_effectDropFilter(drag, LinkTarget::SourceElement, sourceId))
    return false;
  emit effectDropRequested(drag, sourceId, index, action == Qt::CopyAction);
  return true;
}

void SourceTreeWidget::startDrag(Qt::DropActions supportedActions)
{
  Q_UNUSED(supportedActions);
  const QList<QTreeWidgetItem*> items = selectedItems();
  if (items.size() != 1)
    return;
  // No row is taken away by the drag, as the list would do after a move: the rows follow the
  // sources and their effects. A source moved within the list is moved by dropEvent(); one
  // dropped elsewhere, such as on an editor, stays in the list.
  QDrag* drag = new QDrag(this);
  drag->setMimeData(mimeData(items));
  const QRect rect = visualItemRect(items.first());
  drag->setPixmap(viewport()->grab(rect));
  drag->setHotSpot(viewport()->mapFromGlobal(QCursor::pos()) - rect.topLeft());
  drag->exec(Qt::MoveAction | Qt::CopyAction, Qt::MoveAction);
}

void SourceTreeWidget::dragEnterEvent(QDragEnterEvent* event)
{
  EffectDrag drag;
  const bool effect = EffectDrag::fromMimeData(event->mimeData(), &drag);
  setEffectDragged(effect);
  // Sources come from this list only.
  if (!effect && event->source() != this) {
    event->ignore();
    return;
  }
  QTreeWidget::dragEnterEvent(event);
}

void SourceTreeWidget::dragMoveEvent(QDragMoveEvent* event)
{
  EffectDrag drag;
  const bool effect = EffectDrag::fromMimeData(event->mimeData(), &drag);
  // A source is moved, never copied, and comes from this list only.
  if (!effect && (event->source() != this || event->dropAction() != Qt::MoveAction)) {
    event->ignore();
    return;
  }
  QTreeWidget::dragMoveEvent(event);
  if (!effect || !event->isAccepted())
    return;

  // Where the effect would go: onto a source, or between the effects of one.
  const QTreeWidgetItem* item = itemAt(event->position().toPoint());
  const QTreeWidgetItem* parent = nullptr;
  if (item)
    parent = dropIndicatorPosition() == QAbstractItemView::OnItem ? item : item->parent();
  uid sourceId;
  if (!_effectDropPlace(parent, &sourceId)
      || (_effectDropFilter && !_effectDropFilter(drag, LinkTarget::SourceElement, sourceId)))
    event->ignore();
}

void SourceTreeWidget::dropEvent(QDropEvent* event)
{
  EffectDrag drag;
  if (EffectDrag::fromMimeData(event->mimeData(), &drag)) {
    // Through dropMimeData(), past the move of the selected rows that the tree does itself.
    QAbstractItemView::dropEvent(event);
    setEffectDragged(false);
    return;
  }
  if (event->source() != this) {
    event->ignore();
    return;
  }
  QTreeWidget::dropEvent(event);
}

bool SourceTreeWidget::_effectDropPlace(const QTreeWidgetItem* parent, uid* sourceId) const
{
  if (!parent || parent->parent() || isEffectListItem(*parent))
    return false;
  *sourceId = sourceListItemId(*parent);
  return true;
}

}
