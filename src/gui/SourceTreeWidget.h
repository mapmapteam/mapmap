/*
 * SourceTreeWidget.h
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

#ifndef SOURCETREEWIDGET_H
#define SOURCETREEWIDGET_H

#include <QTreeWidget>

#include "EffectDrag.h"

namespace mmp {

/**
 * The list of sources (the tab "Library"): a source row under which its effects are listed
 * (see makeSourceListItem() and makeEffectListItem()).
 *
 * A source is dragged between two others, in this list only. An effect is dragged among the
 * effects of its source, onto another source, or to a layer of the list of layers; an effect
 * dragged from the list of layers is dropped here too. The list moves no effect row itself:
 * it asks with effectDropRequested(), and its rows follow the sources.
 */
class SourceTreeWidget : public QTreeWidget
{
  Q_OBJECT

public:
  /// Creates an empty list.
  explicit SourceTreeWidget(QWidget* parent = nullptr);

  /// Sets what tells whether a dragged effect may go to a source; without one, it may.
  void setEffectDropFilter(const EffectDropFilter& filter) { _effectDropFilter = filter; }

  /**
   * Sets which rows take a drop: during the drag of an effect, a source takes it onto its row
   * or between its effects, and nothing goes between the sources; else, sources go between
   * the sources only. Called when a drag enters the list.
   */
  void setEffectDragged(bool dragged);

  QStringList mimeTypes() const override;
  Qt::DropActions supportedDropActions() const override;
  QMimeData* mimeData(const QList<QTreeWidgetItem*>& items) const override;
  bool dropMimeData(QTreeWidgetItem* parent, int index, const QMimeData* data,
                    Qt::DropAction action) override;

signals:
  /**
   * Asks to put a dragged effect at rank in the effects of a source; rank counts the rows as
   * they are before the effect leaves its own. With copy, a copy goes there and the effect
   * stays where it is.
   */
  void effectDropRequested(const mmp::EffectDrag& drag, uid sourceId, int rank, bool copy);

protected:
  void startDrag(Qt::DropActions supportedActions) override;
  void dragEnterEvent(QDragEnterEvent* event) override;
  void dragMoveEvent(QDragMoveEvent* event) override;
  void dropEvent(QDropEvent* event) override;

private:
  /// Returns, in sourceId, the source of a row that takes a dragged effect; false for any other row.
  bool _effectDropPlace(const QTreeWidgetItem* parent, uid* sourceId) const;

  EffectDropFilter _effectDropFilter;
};

}

#endif // SOURCETREEWIDGET_H
