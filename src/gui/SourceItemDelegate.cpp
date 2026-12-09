/*
 * SourceItemDelegate.cpp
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

#include "SourceItemDelegate.h"

#include <QApplication>
#include <QHelpEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QStyleOptionToolButton>
#include <QToolTip>

#include "LayerItemDelegate.h"
#include "LearnMode.h"
#include "SourceListItem.h"

namespace mmp {

namespace {

/// Distances from the right of the row to the left of each button, in pixels, as the
/// duplicate and delete buttons of the list of layers.
const int SWITCH_BUTTON_FROM_RIGHT = 58;
const int REMOVE_BUTTON_FROM_RIGHT = 28;

/// Opacity of the crossed-out eye of an effect turned off, between 0 and 1, as in the list of layers.
const qreal OFF_EYE_OPACITY = 0.6;

/// Returns whether a row of the list of sources is that of an effect.
bool isEffectRow(const QModelIndex& index)
{
  return index.isValid() && index.data(SourceEffectRole).toBool();
}

/// Returns the switch setting of the effect of a row, on its source, as a target of links.
LinkTarget switchTarget(const QModelIndex& index)
{
  return LinkTarget::of(LinkTarget::SourceElement, index.parent().data(Qt::UserRole).toInt(),
                        index.data(SourceEffectSwitchRole).toString());
}

/// Returns the button of the row of an effect under a position, if any, in button.
bool buttonAt(const QRect& row, const QPoint& position, SourceEffectButton* button)
{
  for (SourceEffectButton candidate : { SourceEffectButton::Switch, SourceEffectButton::Remove }) {
    if (sourceEffectButtonRect(candidate, row).contains(position)) {
      *button = candidate;
      return true;
    }
  }
  return false;
}

} // namespace

QRect sourceEffectButtonRect(SourceEffectButton button, const QRect& row)
{
  const int size = MM::MAPPING_LIST_ICON_SIZE;
  const int fromRight = button == SourceEffectButton::Switch ? SWITCH_BUTTON_FROM_RIGHT : REMOVE_BUTTON_FROM_RIGHT;
  return QRect(row.right() + 1 - fromRight, row.center().y() - size / 2, size, size);
}

SourceItemDelegate::SourceItemDelegate(QObject* parent)
  : QStyledItemDelegate(parent)
{
}

void SourceItemDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option,
                               const QModelIndex& index) const
{
  QStyledItemDelegate::paint(painter, option, index);
  if (!isEffectRow(index))
    return;

  // Off, the eye is crossed out and grey rather than gone, as for a layer, so that it can be found again.
  const bool enabled = index.data(SourceEffectEnabledRole).toBool();
  const struct { SourceEffectButton button; const char* icon; bool on; } buttons[] = {
    { SourceEffectButton::Switch, enabled ? ":/visible-mapping" : ":/hidden-mapping", enabled },
    { SourceEffectButton::Remove, ":/delete-mapping", true } };
  for (const auto& entry : buttons) {
    painter->save();
    if (!entry.on)
      painter->setOpacity(OFF_EYE_OPACITY);
    QStyleOptionToolButton button;
    button.state |= QStyle::State_Enabled;
    button.rect = sourceEffectButtonRect(entry.button, option.rect);
    button.icon = QIcon(entry.icon);
    button.iconSize = QSize(MM::MAPPING_LIST_ICON_SIZE, MM::MAPPING_LIST_ICON_SIZE);
    QApplication::style()->drawControl(QStyle::CE_ToolButtonLabel, &button, painter);
    painter->restore();
  }
  paintLearnOutline(painter, sourceEffectButtonRect(SourceEffectButton::Switch, option.rect), switchTarget(index));
}

bool SourceItemDelegate::helpEvent(QHelpEvent* event, QAbstractItemView* view,
                                   const QStyleOptionViewItem& option, const QModelIndex& index)
{
  SourceEffectButton button;
  if (event->type() != QEvent::ToolTip || !isEffectRow(index) || !buttonAt(option.rect, event->pos(), &button))
    return QStyledItemDelegate::helpEvent(event, view, option, index);

  QStringList lines;
  if (button == SourceEffectButton::Switch) {
    lines << tr("Turn the effect on or off");
    if (LearnMode* learn = LearnMode::current())
      lines << learn->triggerLines(switchTarget(index));
  }
  else {
    lines << tr("Remove the effect");
  }
  QToolTip::showText(event->globalPos(), lines.join(QChar('\n')), view);
  return true;
}

bool SourceItemDelegate::editorEvent(QEvent* event, QAbstractItemModel* model,
                                     const QStyleOptionViewItem& option, const QModelIndex& index)
{
  if (event->type() == QEvent::MouseButtonPress && isEffectRow(index)) {
    QMouseEvent* mouseEvent = static_cast<QMouseEvent*>(event);
    SourceEffectButton button;
    if ((mouseEvent->buttons() & Qt::LeftButton) && buttonAt(option.rect, mouseEvent->pos(), &button)) {
      const uid sourceId = index.parent().data(Qt::UserRole).toInt();
      const uid effectId = index.data(Qt::UserRole).toInt();
      LearnMode* learn = LearnMode::current();
      if (button == SourceEffectButton::Switch && learn && learn->isActive())
        // While learning, a click chooses the setting of the eye instead of switching it.
        learn->choose(switchTarget(index));
      else if (button == SourceEffectButton::Switch)
        emit effectSwitchToggled(sourceId, effectId, !index.data(SourceEffectEnabledRole).toBool());
      else if (!(learn && learn->isActive()))
        emit effectRemoved(sourceId, effectId);
      return true;
    }
  }
  return QStyledItemDelegate::editorEvent(event, model, option, index);
}

}
