/*
 * LevelSlider.h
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

#ifndef LEVELSLIDER_H
#define LEVELSLIDER_H

#include <QSlider>

#include "SliderGesture.h"

namespace mmp {

/**
 * A slider of the control zone of the toolbar, for the general opacity or the general volume: a
 * position from 0 to 1.
 *
 * It never takes the keyboard focus and ignores the wheel, so that the arrow keys keep moving
 * the vertices and scrolling over the toolbar changes nothing by accident. A click in the groove
 * goes where it is, instead of one step towards it, and a double click goes back to the top, the
 * default value; Ctrl and Shift work as on the sliders of the inspector (see SliderGesture).
 * While choosing what to link, a click chooses it instead of moving it.
 */
class LevelSlider : public QSlider
{
  Q_OBJECT

public:
  explicit LevelSlider(QWidget* parent = nullptr);

  /// Returns the position, from 0 to 1.
  double level() const;

  /// Shows a position from 0 to 1, without notifying levelMoved().
  void showLevel(double level);

  /**
   * While learning, the slider is outlined like every control one can link, and filled when it
   * is the one chosen; a click then emits chosen() and moves nothing.
   */
  void showLearning(bool learning, bool chosen);

  /// Shows the slider pale while what it sets is cut off: it sets the level that comes back.
  void showPale(bool pale);

  /// Returns the position of the slider for a point of its groove, along its course.
  int valueAt(const QPoint& point) const;

  /// Returns the position, from 0 to 1, under a point of the groove; beyond, past its ends.
  double courseAt(const QPoint& point) const;

signals:
  /// The person moved the slider, by dragging, clicking or double-clicking it.
  void levelMoved(double level);

  /// Clicked while choosing what to link.
  void chosen();

protected:
  void mousePressEvent(QMouseEvent* event) override;
  void mouseMoveEvent(QMouseEvent* event) override;
  void mouseReleaseEvent(QMouseEvent* event) override;
  void mouseDoubleClickEvent(QMouseEvent* event) override;
  void wheelEvent(QWheelEvent* event) override;
  void paintEvent(QPaintEvent* event) override;

private:
  bool _learning;
  bool _chosen;
  SliderGesture* _gesture;
};

}

#endif // LEVELSLIDER_H
