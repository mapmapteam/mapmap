/*
 * MppingItemDelegate.h
 *
 * (c) 2016-2019 Dame Diongue
 * (c) 2016-2026 Alexandre Quessy
 * (c) 2016-2026 Sofian Audry
 * (c) 2020 Desone Burns II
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

#include "LayerItemDelegate.h"
#include <QPainterPath>

#include "LayerTreeModel.h"
#include "LearnMode.h"

namespace mmp {

namespace {

/// Distance from the left of its cell to the eye, in pixels.
const int HIDE_BUTTON_LEFT = 4;

/// Distance from the top of a row to its buttons, in pixels.
const int BUTTON_TOP = 12;

/// Distances from the right of its cell to the left of each button, in pixels.
const int SOLO_BUTTON_FROM_RIGHT = 118;
const int LOCK_BUTTON_FROM_RIGHT = 88;
const int DUPLICATE_BUTTON_FROM_RIGHT = 58;
const int DELETE_BUTTON_FROM_RIGHT = 28;

/// Opacity of the eye of a hidden layer or of an effect turned off, between 0 and 1: faint,
/// so that one still sees where to click to show it again.
const qreal OFF_EYE_OPACITY = 0.25;

/// Colour of the outline of a button one can link, while learning.
const QColor LEARN_OUTLINE_COLOR = MM::LEARN_COLOR;

/// Opacity of the filling of the button chosen while learning, between 0 and 255.
const int LEARN_CHOSEN_ALPHA = 70;

/// Width of the outline, in pixels.
const int LEARN_OUTLINE_WIDTH = 2;

/// Room around a button for its outline, and radius of its corners, in pixels.
const int LEARN_OUTLINE_MARGIN = 3;

/// Size of the text of the key written under a button while learning, in points.
const int LEARN_BADGE_POINT_SIZE = 8;

/// Height of the text of the key under a button, in pixels.
const int LEARN_BADGE_HEIGHT = 12;

/// The buttons one can link, in the order they are painted.
const LayerRowButton LINKABLE_BUTTONS[] = { LayerRowButton::Hide, LayerRowButton::Solo, LayerRowButton::Lock };

/// The buttons, in the order they are looked for under the mouse.
const LayerRowButton ALL_BUTTONS[] = { LayerRowButton::Hide, LayerRowButton::Solo, LayerRowButton::Lock,
                                       LayerRowButton::Duplicate, LayerRowButton::Delete };

/// Returns whether the row of an index is a layer, rather than a row under one: only a layer
/// has an eye and buttons.
bool isLayerRow(const QModelIndex& index)
{
  return index.isValid()
      && index.data(LayerTreeModel::RowKindRole).toInt() == int(LayerTreeModel::RowKind::Layer);
}

/// Returns whether the row of an index is a group: it has an eye, a solo and a lock, as a
/// layer, on a lighter background.
bool isGroupRow(const QModelIndex& index)
{
  return index.isValid()
      && index.data(LayerTreeModel::RowKindRole).toInt() == int(LayerTreeModel::RowKind::Group);
}

/// Background of the row of a group, so that it stands out from those of its layers.
const QColor GROUP_ROW_COLOR = MM::MID_GRAY;

/// Returns whether the row of an index is a row under a layer with a switch, such as an
/// effect: it has an eye, a cross, and the other buttons greyed.
bool isSwitchRow(const QModelIndex& index)
{
  return index.isValid()
      && index.data(LayerTreeModel::RowKindRole).toInt() == int(LayerTreeModel::RowKind::Child)
      && !index.data(LayerTreeModel::SwitchSettingRole).toString().isEmpty();
}

/// Returns the setting a button of a row switches: that of its layer, or for the eye of a row
/// under a layer, the setting the row gives; an invalid target when it switches none.
LinkTarget buttonTarget(LayerRowButton button, const QModelIndex& index)
{
  QString setting;
  if (isGroupRow(index)) {
    setting = layerRowButtonSetting(button);
    if (setting.isEmpty())
      return LinkTarget();
    return LinkTarget::of(LinkTarget::GroupElement, index.data(LayerTreeModel::GroupIdRole).toInt(), setting);
  }
  if (isLayerRow(index))
    setting = layerRowButtonSetting(button);
  else if (isSwitchRow(index) && button == LayerRowButton::Hide)
    setting = index.data(LayerTreeModel::SwitchSettingRole).toString();
  if (setting.isEmpty())
    return LinkTarget();
  return LinkTarget::of(LinkTarget::LayerElement, index.data(LayerTreeModel::LayerIdRole).toInt(), setting);
}

/// Draws the solo button as an "S", as on a mixing desk, pale when it does nothing.
void drawSoloButton(QPainter* painter, const QRect& rect, bool enabled)
{
  painter->save();
  QFont font = painter->font();
  font.setBold(true);
  font.setPixelSize(MM::MAPPING_LIST_ICON_SIZE);
  painter->setFont(font);
  QColor color = MM::WHITE;
  if (!enabled)
    color.setAlphaF(0.35);
  painter->setPen(color);
  painter->drawText(rect, Qt::AlignCenter, QStringLiteral("S"));
  painter->restore();
}

/// True in performance mode (see LayerItemDelegate::setPerformanceMode()).
bool performanceMode = false;

/// Returns true for a button of a layer or of a group that performance mode greys.
bool lockedInPerformance(LayerRowButton button, const QModelIndex& index)
{
  return performanceMode && (isLayerRow(index) || isGroupRow(index))
      && (button == LayerRowButton::Duplicate || button == LayerRowButton::Delete);
}

/// Returns whether a button of a row acts: all of them on a layer, the eye, the solo and the
/// lock on a group, the eye and the cross on a row with a switch; in performance mode, neither
/// the duplicate nor the delete button of a layer or a group.
bool buttonActs(LayerRowButton button, const QModelIndex& index)
{
  if (lockedInPerformance(button, index))
    return false;
  if (isLayerRow(index))
    return true;
  if (isGroupRow(index))
    return button != LayerRowButton::Duplicate;
  return isSwitchRow(index) && (button == LayerRowButton::Hide || button == LayerRowButton::Delete);
}

} // namespace

void LayerItemDelegate::setPerformanceMode(bool performance)
{
  performanceMode = performance;
}

int layerRowButtonColumn(LayerRowButton button)
{
  return button == LayerRowButton::Hide ? MM::HideColumn : MM::GroupButtonColum;
}

QRect layerRowButtonRect(LayerRowButton button, const QRect& cell)
{
  const int right = cell.x() + cell.width();
  int left = 0;
  switch (button) {
  case LayerRowButton::Hide:      left = cell.x() + HIDE_BUTTON_LEFT; break;
  case LayerRowButton::Solo:      left = right - SOLO_BUTTON_FROM_RIGHT; break;
  case LayerRowButton::Lock:      left = right - LOCK_BUTTON_FROM_RIGHT; break;
  case LayerRowButton::Duplicate: left = right - DUPLICATE_BUTTON_FROM_RIGHT; break;
  case LayerRowButton::Delete:    left = right - DELETE_BUTTON_FROM_RIGHT; break;
  }
  return QRect(left, cell.y() + BUTTON_TOP, MM::MAPPING_LIST_ICON_SIZE, MM::MAPPING_LIST_ICON_SIZE);
}

bool layerRowButtonAt(int column, const QRect& cell, const QPoint& position, LayerRowButton* button)
{
  for (LayerRowButton candidate : ALL_BUTTONS) {
    if (layerRowButtonColumn(candidate) == column && layerRowButtonRect(candidate, cell).contains(position)) {
      *button = candidate;
      return true;
    }
  }
  return false;
}

QString layerRowButtonSetting(LayerRowButton button)
{
  switch (button) {
  case LayerRowButton::Hide: return QStringLiteral("visible");
  case LayerRowButton::Solo: return QStringLiteral("solo");
  case LayerRowButton::Lock: return QStringLiteral("locked");
  default:                   return QString();
  }
}

void paintLearnOutline(QPainter* painter, const QRect& button, const LinkTarget& target)
{
  LearnMode* learn = LearnMode::current();
  if (!learn || !learn->isActive() || !target.isValid())
    return;
  const QRect frame = button.adjusted(
        -LEARN_OUTLINE_MARGIN, -LEARN_OUTLINE_MARGIN, LEARN_OUTLINE_MARGIN, LEARN_OUTLINE_MARGIN);

  painter->save();
  if (learn->isChosen(target)) {
    QColor fill = LEARN_OUTLINE_COLOR;
    fill.setAlpha(LEARN_CHOSEN_ALPHA);
    painter->setBrush(fill);
  }
  else {
    painter->setBrush(Qt::NoBrush);
  }
  painter->setPen(QPen(LEARN_OUTLINE_COLOR, LEARN_OUTLINE_WIDTH));
  painter->drawRoundedRect(frame, LEARN_OUTLINE_MARGIN, LEARN_OUTLINE_MARGIN);

  const QString trigger = learn->triggerText(target);
  if (!trigger.isEmpty()) {
    QFont font = painter->font();
    font.setPointSize(LEARN_BADGE_POINT_SIZE);
    font.setBold(true);
    painter->setFont(font);
    painter->setPen(LEARN_OUTLINE_COLOR);
    const QRect text(frame.left() - LEARN_OUTLINE_MARGIN, frame.bottom(),
                     frame.width() + 2 * LEARN_OUTLINE_MARGIN, LEARN_BADGE_HEIGHT);
    painter->drawText(text, Qt::AlignHCenter | Qt::AlignTop, trigger);
  }
  painter->restore();
}

LayerItemDelegate::LayerItemDelegate(QObject *parent) :
  QStyledItemDelegate(parent)
{

}

void LayerItemDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
  painter->setRenderHint(QPainter::Antialiasing);

  if (index.isValid())
  {
    QRect rect = option.rect;
    int x = rect.x();
    int y = rect.y();

    if (option.state & QStyle::State_Selected)
    {
      painter->fillRect(rect, MM::DARK_GRAY);
    }
    else if (isGroupRow(index))
    {
      painter->fillRect(rect, GROUP_ROW_COLOR);
    }

    if (index.column() == MM::HideColumn && (isLayerRow(index) || isGroupRow(index) || isSwitchRow(index)))
    {
      bool isVisible = index.model()->data(index, Qt::CheckStateRole).toBool();
      // Off, the eye is faint rather than gone, so that it can be found again.
      painter->save();
      if (!isVisible)
        painter->setOpacity(OFF_EYE_OPACITY);
      {
        QStyleOptionToolButton mappingMuteButton;
        mappingMuteButton.state |= QStyle::State_Enabled;
        mappingMuteButton.rect = layerRowButtonRect(LayerRowButton::Hide, rect);
        mappingMuteButton.icon = QIcon(":/visible-mapping");
        mappingMuteButton.iconSize = QSize(MM::MAPPING_LIST_ICON_SIZE,
                MM::MAPPING_LIST_ICON_SIZE);

        QApplication::style()->drawControl(
              QStyle::CE_ToolButtonLabel, &mappingMuteButton, painter);
      }
      painter->restore();
    }

    if (index.column() == MM::IconAndNameColum)
    {
      // Draw Icon
      QIcon mappingIcon = qvariant_cast<QIcon>(index.model()->data(index,
                  Qt::DecorationRole));
      QPixmap iconPixmap = mappingIcon.pixmap(24, 24);
      QRect iconRect(x + 5, y, 24, rect.height());
      QApplication::style()->drawItemPixmap(painter, iconRect,
              Qt::AlignLeft | Qt::AlignVCenter, iconPixmap);

      // Draw Text: what the row shows, such as the number of layers of a folded group. The
      // name of a group is bold.
      QString mappingName = index.model()->data(index, Qt::DisplayRole).toString();
      QRect textRect(x + 40, y, rect.width() - 40, rect.height());
      QPalette textColor = QPalette(MM::WHITE);

      painter->save();
      if (isGroupRow(index))
      {
        QFont font = painter->font();
        font.setBold(true);
        painter->setFont(font);
      }
      QApplication::style()->drawItemText(painter, textRect,
              Qt::AlignLeft | Qt::AlignVCenter,
              textColor, true, mappingName, QPalette::Window);
      painter->restore();
    }

    if (index.column() == MM::GroupButtonColum && isSwitchRow(index))
    {
      // Solo, lock and duplicate come with several effects: shown greyed, so that the
      // columns of the buttons stay those of the layers.
      drawSoloButton(painter, layerRowButtonRect(LayerRowButton::Solo, rect),
                     buttonActs(LayerRowButton::Solo, index));
      const struct { LayerRowButton button; const char* icon; } buttons[] = {
        { LayerRowButton::Lock, ":/lock-mapping" },
        { LayerRowButton::Duplicate, ":/duplicate-mapping" }, { LayerRowButton::Delete, ":/delete-mapping" } };
      for (const auto& entry : buttons)
      {
        QStyleOptionToolButton button;
        if (buttonActs(entry.button, index))
          button.state |= QStyle::State_Enabled;
        button.rect = layerRowButtonRect(entry.button, rect);
        button.icon = QIcon(entry.icon);
        button.iconSize = QSize(MM::MAPPING_LIST_ICON_SIZE, MM::MAPPING_LIST_ICON_SIZE);
        QApplication::style()->drawControl(QStyle::CE_ToolButtonLabel, &button, painter);
      }
    }

    if (index.column() == MM::GroupButtonColum && (isLayerRow(index) || isGroupRow(index)))
    {
      bool isSolo = index.model()->data(index, LayerTreeModel::SoloRole).toBool();
      bool isLocked = index.model()->data(index, LayerTreeModel::LockedRole).toBool();
      // Create all mappings buttons:
      // solo button: an "S", drawn below
      const QRect mappingSoloRect = layerRowButtonRect(LayerRowButton::Solo, rect);

      // lock button
      QStyleOptionToolButton mappingLockButton;
      mappingLockButton.state |= QStyle::State_Enabled;
      mappingLockButton.rect = layerRowButtonRect(LayerRowButton::Lock, rect);
      mappingLockButton.icon = QIcon(":/lock-mapping");
      mappingLockButton.iconSize = QSize(MM::MAPPING_LIST_ICON_SIZE,
              MM::MAPPING_LIST_ICON_SIZE);
      mappingLockButton.text = tr("Lock layer");

      // duplicate button: greyed on a group, which is not duplicated yet
      QStyleOptionToolButton mappingDuplicateButton;
      if (buttonActs(LayerRowButton::Duplicate, index))
        mappingDuplicateButton.state |= QStyle::State_Enabled;
      mappingDuplicateButton.rect = layerRowButtonRect(LayerRowButton::Duplicate, rect);
      mappingDuplicateButton.icon = QIcon(":/duplicate-mapping");
      mappingDuplicateButton.iconSize = QSize(MM::MAPPING_LIST_ICON_SIZE,
              MM::MAPPING_LIST_ICON_SIZE);
      mappingDuplicateButton.text = tr("Duplicate layer");

      // delete button
      QStyleOptionToolButton mappingDeleteButton;
      if (buttonActs(LayerRowButton::Delete, index))
        mappingDeleteButton.state |= QStyle::State_Enabled;
      mappingDeleteButton.rect = layerRowButtonRect(LayerRowButton::Delete, rect);
      mappingDeleteButton.icon = QIcon(":/delete-mapping");
      mappingDeleteButton.iconSize = QSize(MM::MAPPING_LIST_ICON_SIZE,
              MM::MAPPING_LIST_ICON_SIZE);
      mappingDeleteButton.text = tr("Delete layer");

      if (isSolo)
      {
        QPainterPath mappingSoloPanel;
        mappingSoloPanel.addRoundedRect(mappingSoloRect.adjusted(
              -2, -2, 2, 2), 4, 4);
        painter->setPen(QPen()); // No pen
        painter->fillPath(mappingSoloPanel, MM::DARK_BLUE);
        painter->drawPath(mappingSoloPanel);
      }
      drawSoloButton(painter, mappingSoloRect, true);

      if (isLocked)
      {
        QPainterPath mappingLockPanel;
        mappingLockPanel.addRoundedRect(QRectF(mappingLockButton.rect.adjusted(
              -2, -2, 2, 2)), 4, 4);
        painter->setPen(QPen()); // No pen
        painter->fillPath(mappingLockPanel, MM::DARK_BLUE);
        painter->drawPath(mappingLockPanel);
      }
      QApplication::style()->drawControl(
            QStyle::CE_ToolButtonLabel, &mappingLockButton, painter);

      QApplication::style()->drawControl(
            QStyle::CE_ToolButtonLabel, &mappingDuplicateButton, painter);
      QApplication::style()->drawControl(
            QStyle::CE_ToolButtonLabel, &mappingDeleteButton, painter);
    }
  }
  else
  {
    QStyledItemDelegate::paint(painter, option, index);
  }

  // While learning, outline the buttons one can link.
  for (LayerRowButton button : LINKABLE_BUTTONS)
  {
    if (layerRowButtonColumn(button) == index.column())
      paintLearnOutline(painter, layerRowButtonRect(button, option.rect), buttonTarget(button, index));
  }
}

QWidget *LayerItemDelegate::createEditor(QWidget *parent,
        const QStyleOptionViewItem &option, const QModelIndex &index) const
{
  if (index.column() == MM::IconAndNameColum)
  {
    QLineEdit *editor = new QLineEdit(parent);
    editor->setFixedHeight(option.rect.height());
    editor->setContentsMargins(option.rect.x() + 4, 0, 0, 0);
    return editor;
  }
  else
  {
    return nullptr;
  }
}

void LayerItemDelegate::setEditorData(QWidget *editor, const QModelIndex &index) const
{
  QString value = index.model()->data(index, Qt::EditRole).toString();

  QLineEdit *nameEdit = static_cast<QLineEdit*>(editor); // TODO: use reinterpret_cast instead static_cast
  nameEdit->setText(value);
}

void LayerItemDelegate::setModelData(QWidget *editor, QAbstractItemModel *model, const QModelIndex &index) const
{
  QLineEdit *nameEdit = static_cast<QLineEdit*>(editor); // TODO: use reinterpret_cast instead static_cast
  model->setData(index, nameEdit->text(), Qt::EditRole);
}

void LayerItemDelegate::updateEditorGeometry(QWidget *editor,
        const QStyleOptionViewItem &option, const QModelIndex &index) const
{
  Q_UNUSED(index)
  editor->setGeometry(option.rect);
}

bool LayerItemDelegate::helpEvent(QHelpEvent *event, QAbstractItemView *view,
        const QStyleOptionViewItem &option, const QModelIndex &index)
{
  LayerRowButton button;
  if (event->type() != QEvent::ToolTip || !(isLayerRow(index) || isGroupRow(index) || isSwitchRow(index))
      || !layerRowButtonAt(index.column(), option.rect, event->pos(), &button))
    return QStyledItemDelegate::helpEvent(event, view, option, index);

  QStringList lines;
  if (isSwitchRow(index))
  {
    switch (button)
    {
    case LayerRowButton::Hide:   lines << tr("Turn the effect on or off"); break;
    case LayerRowButton::Delete: lines << tr("Remove the effect"); break;
    default:                     lines << tr("Available once a layer can have several effects"); break;
    }
  }
  else if (isGroupRow(index))
  {
    switch (button)
    {
    case LayerRowButton::Hide: lines << tr("Show or hide the layers of the group"); break;
    case LayerRowButton::Solo: lines << tr("Solo group: show only its layers"); break;
    case LayerRowButton::Lock: lines << tr("Lock the layers of the group"); break;
    case LayerRowButton::Delete: lines << tr("Delete the group and its layers"); break;
    default:                   lines << tr("Not available for a group yet"); break;
    }
  }
  else switch (button)
  {
  case LayerRowButton::Hide:      lines << tr("Show or hide the layer"); break;
  case LayerRowButton::Solo:      lines << tr("Solo layer"); break;
  case LayerRowButton::Lock:      lines << tr("Lock layer"); break;
  case LayerRowButton::Duplicate: lines << tr("Duplicate layer"); break;
  case LayerRowButton::Delete:    lines << tr("Delete layer"); break;
  }
  if (lockedInPerformance(button, index))
    lines << tr("Locked in performance mode");
  const LinkTarget target = buttonTarget(button, index);
  if (LearnMode* learn = LearnMode::current(); learn && target.isValid())
    lines << learn->triggerLines(target);
  QToolTip::showText(event->globalPos(), lines.join(QChar('\n')), view);
  return true;
}

bool LayerItemDelegate::editorEvent(QEvent *event, QAbstractItemModel *model,
        const QStyleOptionViewItem &option, const QModelIndex &index)
{
  // A second quick click comes as a double click, without a press: on a button it acts as a
  // click too, so that two quick clicks switch it twice, and does not rename the layer.
  const bool doubleClick = event->type() == QEvent::MouseButtonDblClick;
  if (event->type() == QEvent::MouseButtonPress || doubleClick)
  {
    QMouseEvent *mouseEvent = static_cast<QMouseEvent*>(event);
    LayerRowButton button;
    LearnMode* learn = LearnMode::current();
    if (mouseEvent->buttons() & Qt::LeftButton && (isLayerRow(index) || isGroupRow(index) || isSwitchRow(index))
        && layerRowButtonAt(index.column(), option.rect, mouseEvent->pos(), &button)
        && learn && learn->isActive())
    {
      // While learning, a click chooses the setting of the button instead of switching it.
      const LinkTarget target = buttonTarget(button, index);
      if (target.isValid())
        learn->choose(target);
      return true;
    }
    else if (mouseEvent->buttons() & Qt::LeftButton && isSwitchRow(index)
        && layerRowButtonAt(index.column(), option.rect, mouseEvent->pos(), &button))
    {
      // The other buttons of a row with a switch are greyed and do nothing.
      if (button == LayerRowButton::Hide)
        model->setData(index, !(index.data(Qt::CheckStateRole).toBool()), Qt::CheckStateRole);
      else if (button == LayerRowButton::Delete)
        emit childRemoved(index.data(LayerTreeModel::LayerIdRole).toInt(), index.data(Qt::UserRole).toInt());
      return true;
    }
    else if (mouseEvent->buttons() & Qt::LeftButton && isGroupRow(index)
        && layerRowButtonAt(index.column(), option.rect, mouseEvent->pos(), &button))
    {
      // The buttons of a group act at the first click, folded or not; duplicate is greyed
      // and does nothing.
      if (button == LayerRowButton::Hide)
        model->setData(index, !(index.data(Qt::CheckStateRole).toBool()), Qt::CheckStateRole);
      else if (button == LayerRowButton::Solo)
        model->setData(index, !(index.data(LayerTreeModel::SoloRole).toBool()), LayerTreeModel::SoloRole);
      else if (button == LayerRowButton::Lock)
        model->setData(index, !(index.data(LayerTreeModel::LockedRole).toBool()), LayerTreeModel::LockedRole);
      else if (button == LayerRowButton::Delete && buttonActs(button, index))
        emit groupRemoved(index.data(LayerTreeModel::GroupIdRole).toInt());
      return true;
    }
    else if (mouseEvent->buttons() & Qt::LeftButton && isLayerRow(index)
        && layerRowButtonAt(index.column(), option.rect, mouseEvent->pos(), &button))
    {
      switch (button)
      {
      case LayerRowButton::Hide:
        model->setData(index, !(index.data(Qt::CheckStateRole).toBool()), Qt::CheckStateRole);
        break;
      case LayerRowButton::Solo:
        model->setData(index, !(index.data(LayerTreeModel::SoloRole).toBool()), LayerTreeModel::SoloRole);
        break;
      case LayerRowButton::Lock:
        model->setData(index, !(index.data(LayerTreeModel::LockedRole).toBool()), LayerTreeModel::LockedRole);
        break;
      case LayerRowButton::Duplicate:
        if (buttonActs(button, index))
          emit itemDuplicated(index.data(Qt::UserRole).toInt());
        break;
      case LayerRowButton::Delete:
        if (buttonActs(button, index))
          emit itemRemoved(index.data(Qt::UserRole).toInt());
        break;
      }
      // A press goes on to select the layer; a double click stops here.
      if (doubleClick)
        return true;
    }
    else if (!doubleClick && mouseEvent->buttons() & Qt::RightButton && index.isValid())
    {
      emit itemContextMenuRequested(mouseEvent->pos());
    }
  }
  return QAbstractItemDelegate::editorEvent(event, model, option, index);
}

}
