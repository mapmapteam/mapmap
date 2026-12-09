/*
 * VolumeSlider.h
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

#ifndef VOLUMESLIDER_H
#define VOLUMESLIDER_H

#include <QSlider>

namespace mmp {

/**
 * The slider of the general volume, in the toolbar: a position from 0 to 1, shown in percent.
 *
 * It never takes the keyboard focus and ignores the wheel, so that the arrow keys keep moving
 * the vertices and scrolling over the toolbar changes nothing by accident. A click in the groove
 * goes where it is, instead of one step towards it, and a double click goes back to the top, the
 * default value. While choosing what to link, a click chooses it instead of moving it.
 */
class VolumeSlider : public QSlider
{
  Q_OBJECT

public:
  explicit VolumeSlider(QWidget* parent = nullptr);

  /// Returns the position, from 0 to 1.
  double volume() const;

  /// Shows a position from 0 to 1, without notifying volumeMoved().
  void showVolume(double volume);

  /**
   * While learning, the slider is outlined like every control one can link, and filled when it
   * is the one chosen; a click then emits chosen() and moves nothing.
   */
  void showLearning(bool learning, bool chosen);

  /// Shows the slider pale while the sound is silenced: it sets the level the sound comes back at.
  void showPale(bool pale);

  /// Returns the position of the slider for a point of its groove, along its course.
  int valueAt(const QPoint& point) const;

signals:
  /// The person moved the slider, by dragging, clicking or double-clicking it.
  void volumeMoved(double volume);

  /// Clicked while choosing what to link.
  void chosen();

protected:
  void mousePressEvent(QMouseEvent* event) override;
  void mouseDoubleClickEvent(QMouseEvent* event) override;
  void wheelEvent(QWheelEvent* event) override;
  void paintEvent(QPaintEvent* event) override;

private:
  bool _learning;
  bool _chosen;
};

}

#endif // VOLUMESLIDER_H
