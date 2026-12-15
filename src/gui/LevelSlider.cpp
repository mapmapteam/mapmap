/*
 * LevelSlider.cpp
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

#include "LevelSlider.h"

#include <QGraphicsOpacityEffect>
#include <QMouseEvent>
#include <QPainter>
#include <QSignalBlocker>
#include <QStyle>
#include <QStyleOptionSlider>
#include <QWheelEvent>

#include "MM.h"

namespace mmp {

/// The slider counts in percent: one step per percent of the course.
static const int LEVEL_STEPS = 100;

/// The default level, at the top of the course: full opacity, full volume.
static const double DEFAULT_LEVEL = 1.0;

/// Its length in the toolbar, in pixels: short, as the slider of a player.
static const int LEVEL_SLIDER_WIDTH = 100;

/// Opacity of the slider while the sound is silenced, as a setting that does not count for now
/// in the inspector: pale, but its position stays readable.
static const qreal PALE_OPACITY = 0.35;

/// The outline of the slider while learning, as on the other controls one can link: its width
/// and the radius of its corners, in pixels, and the opacity of the filling once chosen.
static const qreal LEARN_OUTLINE_WIDTH = 2.0;
static const qreal LEARN_OUTLINE_RADIUS = 3.0;
static const int LEARN_CHOSEN_ALPHA = 70;

LevelSlider::LevelSlider(QWidget* parent)
  : QSlider(Qt::Horizontal, parent),
    _learning(false),
    _chosen(false),
    _gesture(new SliderGesture(this))
{
  setRange(0, LEVEL_STEPS);
  setValue(LEVEL_STEPS);
  setFocusPolicy(Qt::NoFocus);
  setFixedWidth(LEVEL_SLIDER_WIDTH);
  connect(this, &QSlider::valueChanged, this, [this](int) { emit levelMoved(level()); });
  connect(_gesture, &SliderGesture::moved, this, [this](double position) {
    setValue(qRound(position * LEVEL_STEPS));
  });
}

double LevelSlider::level() const
{
  return double(value()) / LEVEL_STEPS;
}

void LevelSlider::showLevel(double level)
{
  QSignalBlocker blocker(this);
  setValue(qRound(level * LEVEL_STEPS));
}

void LevelSlider::showLearning(bool learning, bool chosen)
{
  if (learning == _learning && chosen == _chosen)
    return;
  _learning = learning;
  _chosen = chosen;
  update();
}

void LevelSlider::showPale(bool pale)
{
  QGraphicsOpacityEffect* effect = qobject_cast<QGraphicsOpacityEffect*>(graphicsEffect());
  if (!effect)
  {
    if (!pale)
      return;
    effect = new QGraphicsOpacityEffect(this);
    effect->setOpacity(PALE_OPACITY);
    setGraphicsEffect(effect);
  }
  effect->setEnabled(pale);
}

int LevelSlider::valueAt(const QPoint& point) const
{
  QStyleOptionSlider option;
  initStyleOption(&option);
  const QRect groove = style()->subControlRect(QStyle::CC_Slider, &option, QStyle::SC_SliderGroove, this);
  const QRect handle = style()->subControlRect(QStyle::CC_Slider, &option, QStyle::SC_SliderHandle, this);
  // The centre of the handle goes under the pointer: its course is the groove less the handle.
  const int start = groove.x() + handle.width() / 2;
  const int span = groove.width() - handle.width();
  return QStyle::sliderValueFromPosition(minimum(), maximum(), point.x() - start, span, option.upsideDown);
}

double LevelSlider::courseAt(const QPoint& point) const
{
  QStyleOptionSlider option;
  initStyleOption(&option);
  const QRect groove = style()->subControlRect(QStyle::CC_Slider, &option, QStyle::SC_SliderGroove, this);
  const QRect handle = style()->subControlRect(QStyle::CC_Slider, &option, QStyle::SC_SliderHandle, this);
  // As in valueAt(), but without stopping at the ends.
  const int start = groove.x() + handle.width() / 2;
  const int span = groove.width() - handle.width();
  if (span <= 0)
    return 0.0;
  return double(point.x() - start) / span;
}

void LevelSlider::mousePressEvent(QMouseEvent* event)
{
  if (event->button() != Qt::LeftButton)
  {
    QSlider::mousePressEvent(event);
    return;
  }
  if (_learning)
  {
    emit chosen();
    event->accept();
    return;
  }
  // A click outside the handle takes it where it is, then the drag goes on from there.
  QStyleOptionSlider option;
  initStyleOption(&option);
  const QRect handle = style()->subControlRect(QStyle::CC_Slider, &option, QStyle::SC_SliderHandle, this);
  const QPoint point = event->position().toPoint();
  _gesture->press(courseAt(point), level(), handle.contains(point), DEFAULT_LEVEL, event->modifiers());
  event->accept();
}

void LevelSlider::mouseMoveEvent(QMouseEvent* event)
{
  if (_learning || !(event->buttons() & Qt::LeftButton))
  {
    QSlider::mouseMoveEvent(event);
    return;
  }
  _gesture->move(courseAt(event->position().toPoint()), event->modifiers());
  event->accept();
}

void LevelSlider::mouseReleaseEvent(QMouseEvent* event)
{
  if (event->button() == Qt::LeftButton)
    _gesture->release();
  event->accept();
}

void LevelSlider::mouseDoubleClickEvent(QMouseEvent* event)
{
  if (event->button() != Qt::LeftButton || _learning)
  {
    QSlider::mouseDoubleClickEvent(event);
    return;
  }
  // Back to the default value: the slider has no label to double-click, as in the inspector.
  _gesture->release();
  setValue(qRound(DEFAULT_LEVEL * LEVEL_STEPS));
  event->accept();
}

void LevelSlider::wheelEvent(QWheelEvent* event)
{
  // Passed on to the toolbar, which does nothing with it.
  event->ignore();
}

void LevelSlider::paintEvent(QPaintEvent* event)
{
  QSlider::paintEvent(event);
  if (!_learning)
    return;
  QPainter painter(this);
  painter.setRenderHint(QPainter::Antialiasing);
  if (_chosen)
  {
    QColor fill = MM::LEARN_COLOR;
    fill.setAlpha(LEARN_CHOSEN_ALPHA);
    painter.setBrush(fill);
  }
  painter.setPen(QPen(MM::LEARN_COLOR, LEARN_OUTLINE_WIDTH));
  const qreal inset = LEARN_OUTLINE_WIDTH / 2;
  painter.drawRoundedRect(QRectF(rect()).adjusted(inset, inset, -inset, -inset),
                          LEARN_OUTLINE_RADIUS, LEARN_OUTLINE_RADIUS);
}

}
