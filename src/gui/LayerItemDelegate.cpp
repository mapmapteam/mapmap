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

#include "BlendMode.h"
#include "LayerTreeModel.h"
#include "LearnMode.h"

namespace mmp {

namespace {

/// Distance from the left of its cell to the eye, in pixels.
const int HIDE_BUTTON_LEFT = 4;

/// Distances from the right of its cell to the left of each button, in pixels.
const int SOLO_BUTTON_FROM_RIGHT = 118;

/// Width and height of the list of the blend mode, in pixels, and the space between it and
/// the solo button.
const int BLEND_LIST_WIDTH = 88;
const int BLEND_LIST_HEIGHT = 20;
const int BLEND_LIST_GAP = 6;
const int BLEND_LIST_FROM_RIGHT = SOLO_BUTTON_FROM_RIGHT + BLEND_LIST_GAP + BLEND_LIST_WIDTH;

/// Space between the text of the list and its sides, and radius of its corners, in pixels.
const int BLEND_LIST_PADDING = 6;
const int BLEND_LIST_RADIUS = 4;

/// Opacity of the outline of the list, out of 255: the rows alternate between the grays of the
/// theme, so it is a light line, as around the chips of the inspector.
const int BLEND_LIST_OUTLINE_ALPHA = 110;

/// The arrow at the right of the list, which says it opens a menu.
const QChar BLEND_LIST_ARROW(0x25BE);
const int LOCK_BUTTON_FROM_RIGHT = 88;
const int DUPLICATE_BUTTON_FROM_RIGHT = 58;
const int DELETE_BUTTON_FROM_RIGHT = 28;

/// Opacity of the crossed-out eye of a hidden layer or of an effect turned off, between 0 and 1:
/// grey, so that what is hidden steps back, yet clear enough to tell from an open eye.
const qreal OFF_EYE_OPACITY = 0.6;

/// Colour of the outline of a button one can link, while learning. A reference, not a copy:
/// a copy could be made before MM::LEARN_COLOR is, since the order in which the files of a
/// program set their constants is not fixed, and it would then be black (as on Windows).
const QColor& LEARN_OUTLINE_COLOR = MM::LEARN_COLOR;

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
const LayerRowButton LINKABLE_BUTTONS[] = { LayerRowButton::Hide, LayerRowButton::Blend, LayerRowButton::Solo,
                                            LayerRowButton::Lock };

/// The buttons, in the order they are looked for under the mouse.
const LayerRowButton ALL_BUTTONS[] = { LayerRowButton::Hide, LayerRowButton::Blend, LayerRowButton::Solo,
                                       LayerRowButton::Lock, LayerRowButton::Duplicate, LayerRowButton::Delete };

/// Returns the translated name of a blend mode, from its id; the id when it names none.
QString blendModeLabel(const QString& id)
{
  for (const SettingOption& option : blendModeOptions())
  {
    if (option.id == id)
      return option.label;
  }
  return id;
}

/// Returns the sentence of a blend mode, from its id.
QString blendModeDescription(const QString& id)
{
  for (const SettingOption& option : blendModeOptions())
  {
    if (option.id == id)
      return option.description;
  }
  return QString();
}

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

/// Background of the row of a group, so that it stands out from those of its layers. A
/// reference, for the reason given at LEARN_OUTLINE_COLOR.
const QColor& GROUP_ROW_COLOR = MM::MID_GRAY;

/// Left of the icon of a row of a layer or a group, from the left of its cell, and its side, in
/// pixels.
const int ROW_ICON_LEFT = 5;
const int ROW_ICON_SIZE = 24;

/// Side of the icon of a row of an effect, and of the row that holds the effects of a group, in
/// pixels: smaller, as the row is lower. It has the same middle as the icon of a layer.
const int EFFECT_ROW_ICON_SIZE = 16;

/// Left of the name of a row, from the left of its cell, in pixels.
const int ROW_TEXT_LEFT = 40;

/// Left of the icon of the row of an effect under a layer, from the left of its cell, in pixels:
/// just after the dot of the line of its stack.
const int EFFECT_ICON_LEFT = 12;

/// Left of the name of the row of an effect under a layer, after its icon, from the left of its
/// cell, in pixels.
const int EFFECT_ROW_TEXT_LEFT = 34;

/// Left of the name of the row of an effect under the row Effects of a group, from the left of
/// its cell, in pixels: it has no icon, as the row Effects shows it once, and the name comes just
/// after the dot of the line of its stack.
const int GROUP_EFFECT_ROW_TEXT_LEFT = 14;

/// Room between a name that runs on into the cell of the buttons and the solo button, in pixels.
const int NAME_SOLO_GAP = 8;

/// Left of the line that links the effects of a stack, from the left of its cell, in pixels.
const int EFFECT_LINE_LEFT = 3;

/// Opacity of the line that links the effects of a stack, and of the dot on each, from 0 to 255.
const int EFFECT_LINE_ALPHA = 77;
const int EFFECT_DOT_ALPHA = 153;

/// Diameter of the dot on the line, at the middle of the row of each effect, in pixels.
const int EFFECT_DOT_SIZE = 5;

/// Returns whether the row of an index is that of an effect, under a layer or a group, or the
/// row that holds the effects of a group: lower, with a smaller icon.
bool isEffectRow(const QModelIndex& index)
{
  const int kind = index.data(LayerTreeModel::RowKindRole).toInt();
  return index.isValid()
      && (kind == int(LayerTreeModel::RowKind::Child) || kind == int(LayerTreeModel::RowKind::GroupEffects));
}

/// Returns whether a row is that of an effect under the row Effects of a group, which shows
/// the icon of the effects once for all.
bool isUnderGroupEffectsRow(const QModelIndex& index)
{
  return index.data(LayerTreeModel::RowKindRole).toInt() == int(LayerTreeModel::RowKind::Child)
      && index.parent().data(LayerTreeModel::RowKindRole).toInt() == int(LayerTreeModel::RowKind::GroupEffects);
}

/// Returns the left of the name of a row, from the left of the cell of its name, in pixels.
int nameLeft(const QModelIndex& index)
{
  if (index.data(LayerTreeModel::RowKindRole).toInt() != int(LayerTreeModel::RowKind::Child))
    return ROW_TEXT_LEFT;
  return isUnderGroupEffectsRow(index) ? GROUP_EFFECT_ROW_TEXT_LEFT : EFFECT_ROW_TEXT_LEFT;
}

/// Returns whether the name of a row runs on into the cell of the buttons, up to the solo
/// button: a row without blend list, that of a group, of an effect or of the effects of a group.
bool nameRunsOn(const QModelIndex& index)
{
  return isGroupRow(index) || isEffectRow(index);
}

/// Returns where the name of a row goes, given the cell of its name: up to the solo button for
/// a row whose name runs on, when the view is known (see nameRunsOn()).
QRect nameRect(const QStyleOptionViewItem& option, const QModelIndex& index, const QRect& nameCell)
{
  const int left = nameLeft(index);
  QRect text(nameCell.x() + left, nameCell.y(), nameCell.width() - left, nameCell.height());
  const QAbstractItemView* view = qobject_cast<const QAbstractItemView*>(option.widget);
  if (view && nameRunsOn(index)) {
    const QRect buttons = view->visualRect(index.siblingAtColumn(MM::GroupButtonColum));
    text.setRight(layerRowButtonRect(LayerRowButton::Solo, buttons).left() - NAME_SOLO_GAP);
  }
  return text;
}

/// Draws the name of a row whose name runs on, cut with an ellipsis when it is too long; that
/// of a group in bold.
void drawRunningName(QPainter* painter, const QRect& text, const QModelIndex& index)
{
  painter->save();
  if (isGroupRow(index)) {
    QFont font = painter->font();
    font.setBold(true);
    painter->setFont(font);
  }
  painter->setPen(MM::WHITE);
  const QString name = index.data(Qt::DisplayRole).toString();
  painter->drawText(text, Qt::AlignLeft | Qt::AlignVCenter,
                    painter->fontMetrics().elidedText(name, Qt::ElideRight, text.width()));
  painter->restore();
}

/// Draws, in the cell of the name of the row of an effect, the line that links the effects of its
/// stack, from the first to the last, with a dot on this one: the effects act from the top.
void drawEffectLine(QPainter* painter, const QRect& cell, const QModelIndex& index)
{
  const int effects = index.model()->rowCount(index.parent());
  const int middle = cell.center().y();
  QColor line = MM::WHITE;
  line.setAlpha(EFFECT_LINE_ALPHA);
  QColor dot = MM::WHITE;
  dot.setAlpha(EFFECT_DOT_ALPHA);
  const int x = cell.x() + EFFECT_LINE_LEFT;
  painter->save();
  if (effects > 1) {
    const int top = index.row() == 0 ? middle : cell.top();
    const int bottom = index.row() == effects - 1 ? middle : cell.bottom() + 1;
    painter->fillRect(QRect(x, top, 1, bottom - top), line);
  }
  painter->setPen(Qt::NoPen);
  painter->setBrush(dot);
  painter->drawEllipse(QPointF(x + 0.5, middle + 0.5), EFFECT_DOT_SIZE / 2.0, EFFECT_DOT_SIZE / 2.0);
  painter->restore();
}

/// Returns whether the row of an index is a row under a layer with a switch, such as an
/// effect: it has an eye, a cross, and the other buttons greyed.
bool isSwitchRow(const QModelIndex& index)
{
  return index.isValid()
      && index.data(LayerTreeModel::RowKindRole).toInt() == int(LayerTreeModel::RowKind::Child)
      && !index.data(LayerTreeModel::SwitchSettingRole).toString().isEmpty();
}

/// Returns the kind of the element a row under a layer or a group is under.
LinkTarget::ElementKind childOwnerKind(const QModelIndex& index)
{
  return index.data(LayerTreeModel::OwnerKindRole).value<LinkTarget::ElementKind>();
}

/// Returns the id of the element a row under a layer or a group is under.
uid childOwnerId(const QModelIndex& index)
{
  return childOwnerKind(index) == LinkTarget::GroupElement ? index.data(LayerTreeModel::GroupIdRole).toInt()
                                                           : index.data(LayerTreeModel::LayerIdRole).toInt();
}

/// Returns the setting a button of a row switches: that of its layer, or for the eye of a row
/// under a layer or a group, the setting the row gives; an invalid target when it switches none.
LinkTarget buttonTarget(LayerRowButton button, const QModelIndex& index)
{
  QString setting;
  // Only a layer has a blend mode.
  if (button == LayerRowButton::Blend && !isLayerRow(index))
    return LinkTarget();
  if (isGroupRow(index)) {
    setting = layerRowButtonSetting(button);
    if (setting.isEmpty())
      return LinkTarget();
    return LinkTarget::of(LinkTarget::GroupElement, index.data(LayerTreeModel::GroupIdRole).toInt(), setting);
  }
  if (isSwitchRow(index)) {
    if (button != LayerRowButton::Hide)
      return LinkTarget();
    return LinkTarget::of(childOwnerKind(index), childOwnerId(index),
                          index.data(LayerTreeModel::SwitchSettingRole).toString());
  }
  if (isLayerRow(index))
    setting = layerRowButtonSetting(button);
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
  if (button == LayerRowButton::Blend)
    return false;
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
  // In the middle of the height of the row, which is lower for an effect.
  if (button == LayerRowButton::Blend)
    return QRect(right - BLEND_LIST_FROM_RIGHT, cell.y() + (cell.height() - BLEND_LIST_HEIGHT) / 2,
                 BLEND_LIST_WIDTH, BLEND_LIST_HEIGHT);
  int left = 0;
  switch (button) {
  case LayerRowButton::Blend:
  case LayerRowButton::Hide:      left = cell.x() + HIDE_BUTTON_LEFT; break;
  case LayerRowButton::Solo:      left = right - SOLO_BUTTON_FROM_RIGHT; break;
  case LayerRowButton::Lock:      left = right - LOCK_BUTTON_FROM_RIGHT; break;
  case LayerRowButton::Duplicate: left = right - DUPLICATE_BUTTON_FROM_RIGHT; break;
  case LayerRowButton::Delete:    left = right - DELETE_BUTTON_FROM_RIGHT; break;
  }
  return QRect(left, cell.y() + (cell.height() - MM::MAPPING_LIST_ICON_SIZE) / 2,
               MM::MAPPING_LIST_ICON_SIZE, MM::MAPPING_LIST_ICON_SIZE);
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
  case LayerRowButton::Blend: return QString::fromLatin1(ProjectLabels::BLEND);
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

QMenu* makeBlendModeMenu(const QString& current, QWidget* parent)
{
  QMenu* menu = new QMenu(parent);
  menu->setToolTipsVisible(true);
  for (const SettingOption& option : blendModeOptions())
  {
    QAction* action = menu->addAction(option.label);
    action->setData(option.id);
    action->setToolTip(option.description);
    action->setCheckable(true);
    action->setChecked(option.id == current);
  }
  return menu;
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
      // Off, the eye is crossed out and grey rather than gone, so that it can be found again.
      painter->save();
      if (!isVisible)
        painter->setOpacity(OFF_EYE_OPACITY);
      {
        QStyleOptionToolButton mappingMuteButton;
        mappingMuteButton.state |= QStyle::State_Enabled;
        mappingMuteButton.rect = layerRowButtonRect(LayerRowButton::Hide, rect);
        mappingMuteButton.icon = QIcon(isVisible ? ":/visible-mapping" : ":/hidden-mapping");
        mappingMuteButton.iconSize = QSize(MM::MAPPING_LIST_ICON_SIZE,
                MM::MAPPING_LIST_ICON_SIZE);

        QApplication::style()->drawControl(
              QStyle::CE_ToolButtonLabel, &mappingMuteButton, painter);
      }
      painter->restore();
    }

    if (index.column() == MM::IconAndNameColum)
    {
      // The effects of a stack, linked by a line; under a layer, with their icon after the dot,
      // and under the row Effects of a group, which shows it once, without. The row Effects has
      // the icon of the effects, smaller, as the row is lower, with the same middle as that of
      // a layer.
      if (index.data(LayerTreeModel::RowKindRole).toInt() == int(LayerTreeModel::RowKind::Child))
      {
        drawEffectLine(painter, rect, index);
        if (!isUnderGroupEffectsRow(index))
        {
          const QIcon effectIcon = qvariant_cast<QIcon>(index.data(Qt::DecorationRole));
          const QRect iconRect(x + EFFECT_ICON_LEFT, y, EFFECT_ROW_ICON_SIZE, rect.height());
          QApplication::style()->drawItemPixmap(painter, iconRect, Qt::AlignLeft | Qt::AlignVCenter,
                  effectIcon.pixmap(EFFECT_ROW_ICON_SIZE, EFFECT_ROW_ICON_SIZE));
        }
      }
      else
      {
        QIcon mappingIcon = qvariant_cast<QIcon>(index.model()->data(index,
                    Qt::DecorationRole));
        const int iconSize = isEffectRow(index) ? EFFECT_ROW_ICON_SIZE : ROW_ICON_SIZE;
        QPixmap iconPixmap = mappingIcon.pixmap(iconSize, iconSize);
        QRect iconRect(x + ROW_ICON_LEFT + (ROW_ICON_SIZE - iconSize) / 2, y, iconSize, rect.height());
        QApplication::style()->drawItemPixmap(painter, iconRect,
                Qt::AlignLeft | Qt::AlignVCenter, iconPixmap);
      }

      // A name that runs on into the cell of the buttons: its part in this cell; the cell of
      // the buttons draws the rest.
      if (nameRunsOn(index))
      {
        painter->save();
        painter->setClipRect(rect, Qt::IntersectClip);
        drawRunningName(painter, nameRect(option, index, rect), index);
        painter->restore();
      }
    }

    if (index.column() == MM::IconAndNameColum && !nameRunsOn(index))
    {
      // Draw Text: what the row shows, the name of the layer.
      QString mappingName = index.model()->data(index, Qt::DisplayRole).toString();
      QRect textRect(x + ROW_TEXT_LEFT, y, rect.width() - ROW_TEXT_LEFT, rect.height());
      QPalette textColor = QPalette(MM::WHITE);
      QApplication::style()->drawItemText(painter, textRect,
              Qt::AlignLeft | Qt::AlignVCenter,
              textColor, true, mappingName, QPalette::Window);
    }

    // The part of a name that runs on into the cell of the buttons (see nameRunsOn()).
    const QAbstractItemView* view = qobject_cast<const QAbstractItemView*>(option.widget);
    if (index.column() == MM::GroupButtonColum && nameRunsOn(index) && view)
    {
      const QModelIndex name = index.siblingAtColumn(MM::IconAndNameColum);
      painter->save();
      painter->setClipRect(rect, Qt::IntersectClip);
      drawRunningName(painter, nameRect(option, name, view->visualRect(name)), name);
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

    if (index.column() == MM::GroupButtonColum && isLayerRow(index))
    {
      // The list of the blend mode: its name, and an arrow that says it opens a menu.
      const QRect list = layerRowButtonRect(LayerRowButton::Blend, rect);
      painter->save();
      QColor outline = MM::WHITE;
      outline.setAlpha(BLEND_LIST_OUTLINE_ALPHA);
      painter->setPen(QPen(outline, 1));
      painter->setBrush(MM::DARK_GRAY);
      painter->drawRoundedRect(QRectF(list).adjusted(0.5, 0.5, -0.5, -0.5), BLEND_LIST_RADIUS, BLEND_LIST_RADIUS);
      painter->setPen(MM::WHITE);
      const QRect inside = list.adjusted(BLEND_LIST_PADDING, 0, -BLEND_LIST_PADDING, 0);
      const int arrowWidth = painter->fontMetrics().horizontalAdvance(BLEND_LIST_ARROW);
      const QString label = blendModeLabel(index.data(LayerTreeModel::BlendRole).toString());
      painter->drawText(inside.adjusted(0, 0, -arrowWidth - BLEND_LIST_PADDING / 2, 0), Qt::AlignLeft | Qt::AlignVCenter,
                        painter->fontMetrics().elidedText(label, Qt::ElideRight,
                                                          inside.width() - arrowWidth - BLEND_LIST_PADDING / 2));
      painter->drawText(inside, Qt::AlignRight | Qt::AlignVCenter, QString(BLEND_LIST_ARROW));
      painter->restore();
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
    case LayerRowButton::Blend:  return QStyledItemDelegate::helpEvent(event, view, option, index);
    default:                     lines << tr("Available once a layer can have several effects"); break;
    }
    // An effect of a group: the row says when it acts (see LayerTreeModel).
    if (childOwnerKind(index) == LinkTarget::GroupElement)
      lines << index.data(Qt::ToolTipRole).toString();
  }
  else if (isGroupRow(index))
  {
    switch (button)
    {
    case LayerRowButton::Hide: lines << tr("Show or hide the layers of the group"); break;
    case LayerRowButton::Solo: lines << tr("Solo group: show only its layers"); break;
    case LayerRowButton::Lock: lines << tr("Lock the layers of the group"); break;
    case LayerRowButton::Delete: lines << tr("Delete the group and its layers"); break;
    case LayerRowButton::Blend:  return QStyledItemDelegate::helpEvent(event, view, option, index);
    default:                   lines << tr("Not available for a group yet"); break;
    }
  }
  else switch (button)
  {
  case LayerRowButton::Hide:      lines << tr("Show or hide the layer"); break;
  case LayerRowButton::Blend: {
    const QString id = index.data(LayerTreeModel::BlendRole).toString();
    lines << tr("Blend mode: %1").arg(blendModeLabel(id)) << blendModeDescription(id);
    break;
  }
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

void LayerItemDelegate::_openBlendMenu(LayerTreeModel* model, const QModelIndex& index, const QRect& list,
                                       const QWidget* view) const
{
  if (!model || !view)
    return;
  // The model may be read again while the menu is open: the layer is found by its id.
  const uid layerId = index.data(Qt::UserRole).toInt();
  const QString before = index.data(LayerTreeModel::BlendRole).toString();
  auto write = [model, layerId](const QString& id) {
    model->setData(model->getIndexFromId(layerId), id, LayerTreeModel::BlendRole);
  };

  // Each mode the mouse or the arrows reach shows at once; closed without a choice, the menu
  // puts back the mode it opened with.
  QMenu* menu = makeBlendModeMenu(before, const_cast<QWidget*>(view));
  connect(menu, &QMenu::hovered, menu, [write](QAction* action) { write(action->data().toString()); });
  QAction* chosen = menu->exec(view->mapToGlobal(list.bottomLeft()));
  write(chosen ? chosen->data().toString() : before);
  menu->deleteLater();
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
        emit childRemoved(childOwnerKind(index), childOwnerId(index), index.data(Qt::UserRole).toInt());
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
      case LayerRowButton::Blend:
        _openBlendMenu(qobject_cast<LayerTreeModel*>(model), index,
                       layerRowButtonRect(LayerRowButton::Blend, option.rect), option.widget);
        return true;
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
