/*
 * ChoiceChips.h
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

#ifndef CHOICE_CHIPS_H_
#define CHOICE_CHIPS_H_

#include <QList>
#include <QRect>
#include <QStringList>
#include <QWidget>

namespace mmp {

/**
 * The options of a choice shown as small rounded chips, side by side, that go onto as many
 * lines as the width asks for; the current option is filled. One stop for the Tab key: the
 * arrows move to the option next to the current one.
 *
 * The chips only say what the user chose (chosen()); the owner writes the value and sets the
 * current option back with setCurrentIndex().
 */
class ChoiceChips : public QWidget {
  Q_OBJECT

public:
  /// Least height of a chip, in pixels; a larger font makes it taller.
  static constexpr int CHIP_HEIGHT = 20;

  /// Space between two chips, and between two lines of chips, in pixels.
  static constexpr int CHIP_GAP = 4;

  /// Creates chips without options.
  explicit ChoiceChips(QWidget* parent = nullptr);

  /// Sets the labels of the options, in the order shown.
  void setLabels(const QStringList& labels);

  /// Returns the labels of the options.
  QStringList labels() const { return _labels; }

  /// Sets the sentences shown as the tooltips of the options, in the same order as the
  /// labels; an empty or missing one shows no sentence.
  void setDescriptions(const QStringList& descriptions);

  /// Returns the tooltip of a chip: its description, after its label when the label is cut
  /// short; empty when there is nothing to add to what the chip shows.
  QString toolTipOf(int index) const;

  /// Sets the option shown as current, or -1 for none. Emits nothing.
  void setCurrentIndex(int index);

  /// Returns the current option, or -1 for none.
  int currentIndex() const { return _current; }

  /// Returns the number of lines the chips take at that width; 0 without options.
  int lineCount(int width) const;

  /// Returns the place of a chip at the current width; an empty rectangle for a bad index.
  QRect chipRect(int index) const;

  /// Returns true when the label of a chip is too long for it at the current width.
  bool isCutShort(int index) const;

  bool hasHeightForWidth() const override { return true; }
  int heightForWidth(int width) const override;

  /// All the chips on one line.
  QSize sizeHint() const override;

  /// Narrow: the chips never make the panel wider.
  QSize minimumSizeHint() const override;

signals:
  /// The user chose another option, by a click or a key.
  void chosen(int index);

protected:
  void paintEvent(QPaintEvent* event) override;
  void mousePressEvent(QMouseEvent* event) override;
  void mouseReleaseEvent(QMouseEvent* event) override;
  void keyPressEvent(QKeyEvent* event) override;
  void wheelEvent(QWheelEvent* event) override;
  void changeEvent(QEvent* event) override;
  bool event(QEvent* event) override;

private:
  /// Returns the height of a chip: the least height, or more for a large font.
  int _chipHeight() const;

  /// Places the chips at that width.
  QList<QRect> _layout(int width) const;

  /// Returns the chip under a point, or -1.
  int _chipAt(const QPoint& point) const;

  /// Emits chosen() unless the index is the current one or not an option.
  void _choose(int index);

  QStringList _labels;
  QStringList _descriptions;
  int _current;
  /// The chip under the mouse when its button went down, or -1.
  int _pressed;
};

}

#endif /* CHOICE_CHIPS_H_ */
