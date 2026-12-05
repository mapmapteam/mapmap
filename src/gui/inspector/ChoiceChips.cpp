/*
 * ChoiceChips.cpp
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

#include "ChoiceChips.h"

#include <QFontMetrics>
#include <QHelpEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QToolTip>
#include <QWheelEvent>

namespace mmp {

namespace {

/// Space between the text of a chip and its edge, on each side, in pixels.
const int CHIP_PADDING = 9;

/// Space above and below the text of a chip, together, in pixels.
const int CHIP_VERTICAL_PADDING = 4;

/// Space between a chip and the ring drawn around it when the chips have the focus, in pixels.
const double FOCUS_RING_GAP = 2.0;

/// Half a pixel: lines drawn on the middle of pixels look sharp.
const double HALF_PIXEL = 0.5;

}

ChoiceChips::ChoiceChips(QWidget* parent)
  : QWidget(parent),
    _current(-1),
    _pressed(-1)
{
  setFocusPolicy(Qt::StrongFocus);
  setCursor(Qt::PointingHandCursor);
  QSizePolicy policy(QSizePolicy::Preferred, QSizePolicy::Preferred);
  policy.setHeightForWidth(true);
  setSizePolicy(policy);
}

void ChoiceChips::setLabels(const QStringList& labels)
{
  _labels = labels;
  if (_current >= _labels.size())
    _current = -1;
  updateGeometry();
  update();
}

void ChoiceChips::setCurrentIndex(int index)
{
  const int current = (index >= 0 && index < _labels.size()) ? index : -1;
  if (current == _current)
    return;
  _current = current;
  update();
}

int ChoiceChips::_chipHeight() const
{
  return qMax(CHIP_HEIGHT, fontMetrics().height() + CHIP_VERTICAL_PADDING);
}

QList<QRect> ChoiceChips::_layout(int width) const
{
  const int chipHeight = _chipHeight();
  const QFontMetrics metrics = fontMetrics();
  QList<QRect> places;
  int x = 0;
  int y = 0;
  for (const QString& label : _labels) {
    int chipWidth = metrics.horizontalAdvance(label) + 2 * CHIP_PADDING;
    if (width > 0)
      chipWidth = qMin(chipWidth, width);
    // A chip that would go past the edge starts a new line, unless it is the first of its line.
    if (x > 0 && width > 0 && x + chipWidth > width) {
      x = 0;
      y += chipHeight + CHIP_GAP;
    }
    places << QRect(x, y, chipWidth, chipHeight);
    x += chipWidth + CHIP_GAP;
  }
  return places;
}

int ChoiceChips::lineCount(int width) const
{
  const QList<QRect> places = _layout(width);
  if (places.isEmpty())
    return 0;
  return places.last().top() / (_chipHeight() + CHIP_GAP) + 1;
}

QRect ChoiceChips::chipRect(int index) const
{
  const QList<QRect> places = _layout(width());
  return (index >= 0 && index < places.size()) ? places.at(index) : QRect();
}

bool ChoiceChips::isCutShort(int index) const
{
  const QRect place = chipRect(index);
  if (place.isEmpty())
    return false;
  const int textWidth = place.width() - 2 * CHIP_PADDING;
  return fontMetrics().horizontalAdvance(_labels.at(index)) > textWidth;
}

void ChoiceChips::setDescriptions(const QStringList& descriptions)
{
  _descriptions = descriptions;
}

QString ChoiceChips::toolTipOf(int index) const
{
  if (index < 0 || index >= _labels.size())
    return QString();
  const QString description = index < _descriptions.size() ? _descriptions.at(index) : QString();
  if (!isCutShort(index))
    return description;
  return description.isEmpty() ? _labels.at(index)
                               : tr("%1: %2").arg(_labels.at(index), description);
}

int ChoiceChips::heightForWidth(int width) const
{
  const int lines = qMax(1, lineCount(width));
  return lines * (_chipHeight() + CHIP_GAP) - CHIP_GAP;
}

QSize ChoiceChips::sizeHint() const
{
  const QList<QRect> places = _layout(0);
  const int width = places.isEmpty() ? _chipHeight() : places.last().right() + 1;
  return QSize(width, _chipHeight());
}

QSize ChoiceChips::minimumSizeHint() const
{
  return QSize(_chipHeight(), _chipHeight());
}

int ChoiceChips::_chipAt(const QPoint& point) const
{
  const QList<QRect> places = _layout(width());
  for (int index = 0; index < places.size(); index++) {
    if (places.at(index).contains(point))
      return index;
  }
  return -1;
}

void ChoiceChips::_choose(int index)
{
  if (index >= 0 && index < _labels.size() && index != _current)
    emit chosen(index);
}

void ChoiceChips::paintEvent(QPaintEvent*)
{
  QPainter painter(this);
  painter.setRenderHint(QPainter::Antialiasing);
  const QPalette& colors = palette();
  const QList<QRect> places = _layout(width());
  const double radius = _chipHeight() / 2.0;
  for (int index = 0; index < places.size(); index++) {
    const QRectF frame = QRectF(places.at(index)).adjusted(HALF_PIXEL, HALF_PIXEL, -HALF_PIXEL, -HALF_PIXEL);
    const bool current = index == _current;
    QColor fill = colors.color(QPalette::Base);
    QColor text = isEnabled() ? colors.color(QPalette::Text) : colors.color(QPalette::Dark);
    if (current) {
      fill = isEnabled() ? colors.color(QPalette::Highlight) : colors.color(QPalette::Dark);
      text = colors.color(QPalette::HighlightedText);
    }
    painter.setPen(current ? fill : colors.color(QPalette::Mid));
    painter.setBrush(fill);
    painter.drawRoundedRect(frame, radius, radius);
    painter.setPen(text);
    const QRect textRect = places.at(index).adjusted(CHIP_PADDING, 0, -CHIP_PADDING, 0);
    // Cut short only when too long: eliding a text exactly as wide as its room may cut it.
    const QString label = isCutShort(index)
        ? fontMetrics().elidedText(_labels.at(index), Qt::ElideRight, textRect.width())
        : _labels.at(index);
    painter.drawText(textRect, Qt::AlignCenter, label);
  }

  // The focus: a ring around the current chip, or the first one when none is current.
  const int focused = _current >= 0 ? _current : 0;
  if (hasFocus() && focused < places.size()) {
    const QRectF ring = QRectF(places.at(focused)).adjusted(-FOCUS_RING_GAP + HALF_PIXEL, -FOCUS_RING_GAP + HALF_PIXEL,
                                                            FOCUS_RING_GAP - HALF_PIXEL, FOCUS_RING_GAP - HALF_PIXEL);
    painter.setPen(colors.color(QPalette::Highlight));
    painter.setBrush(Qt::NoBrush);
    const double ringRadius = ring.height() / 2.0;
    painter.drawRoundedRect(ring, ringRadius, ringRadius);
  }
}

void ChoiceChips::mousePressEvent(QMouseEvent* event)
{
  if (event->button() != Qt::LeftButton) {
    QWidget::mousePressEvent(event);
    return;
  }
  // Accepted, so that the release comes back to the chips.
  _pressed = _chipAt(event->position().toPoint());
  event->accept();
}

void ChoiceChips::mouseReleaseEvent(QMouseEvent* event)
{
  if (event->button() != Qt::LeftButton) {
    QWidget::mouseReleaseEvent(event);
    return;
  }
  const int released = _chipAt(event->position().toPoint());
  if (released >= 0 && released == _pressed)
    _choose(released);
  _pressed = -1;
}

void ChoiceChips::keyPressEvent(QKeyEvent* event)
{
  const int last = _labels.size() - 1;
  switch (event->key()) {
  case Qt::Key_Left:
  case Qt::Key_Up:
    _choose(_current < 0 ? 0 : qMax(0, _current - 1));
    break;
  case Qt::Key_Right:
  case Qt::Key_Down:
    _choose(qMin(last, _current + 1));
    break;
  case Qt::Key_Home:
    _choose(0);
    break;
  case Qt::Key_End:
    _choose(last);
    break;
  default:
    QWidget::keyPressEvent(event);
  }
}

void ChoiceChips::wheelEvent(QWheelEvent* event)
{
  // Ignored, the event goes on to the panel, which scrolls.
  event->ignore();
}

void ChoiceChips::changeEvent(QEvent* event)
{
  // Other letters, other widths: the chips are measured again.
  if (event->type() == QEvent::FontChange)
    updateGeometry();
  QWidget::changeEvent(event);
}

bool ChoiceChips::event(QEvent* event)
{
  // Each chip has its own tooltip.
  if (event->type() == QEvent::ToolTip) {
    QHelpEvent* help = static_cast<QHelpEvent*>(event);
    const int index = _chipAt(help->pos());
    const QString text = toolTipOf(index);
    if (text.isEmpty()) {
      QToolTip::hideText();
      event->ignore();
    }
    else
      QToolTip::showText(help->globalPos(), text, this, chipRect(index));
    return true;
  }
  return QWidget::event(event);
}

}
