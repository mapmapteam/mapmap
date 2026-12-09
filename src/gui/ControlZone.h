/*
 * ControlZone.h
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

#ifndef CONTROLZONE_H
#define CONTROLZONE_H

#include <QIcon>
#include <QWidget>

class QAction;
class QToolButton;

namespace mmp {

class LevelSlider;

/**
 * The control zone of the toolbar, just before the playback: what acts on the whole project
 * during a show, and nothing more.
 *
 * Two rows: the image above, the sound below. Each row has a button on the left, which cuts
 * off the image or the sound (an eye, a loudspeaker), and a slider, which sets its level. On
 * the right, a brace joins the two sliders and ends with the button that links them; the
 * brace is bright while they are linked. Everything is white, and grey when it is cut off or
 * off: the only colour is the blue of learning.
 *
 * The zone shows the state it is given and reports what the person does; it knows nothing of
 * the project.
 */
class ControlZone : public QWidget
{
  Q_OBJECT

public:
  explicit ControlZone(QWidget* parent = nullptr);

  /// Puts the actions of the three buttons: they give the buttons their state and their shortcut.
  void setActions(QAction* hideOutput, QAction* muteSound, QAction* linkLevels);

  /// The slider of the general opacity of the output, in the first row.
  LevelSlider* imageSlider() const { return _imageSlider; }

  /// The slider of the general volume, in the second row.
  LevelSlider* soundSlider() const { return _soundSlider; }

  /// The button of the blackout, of the mute and of the link.
  QToolButton* imageButton() const { return _imageButton; }
  QToolButton* soundButton() const { return _soundButton; }
  QToolButton* linkButton() const { return _linkButton; }

  /**
   * Outlines a button in blue while learning, like every control one can link, and fills it
   * when it is the one chosen. Without learning, it has neither outline nor background, checked
   * or not, unless @a darkWhenChecked: then it takes a dark background with a thin outline when
   * checked, and the outline alone under the mouse.
   */
  static void showButtonLearning(QToolButton* button, bool learning, bool chosen, bool darkWhenChecked = false);

  /// Returns @a icon drawn grey: what is cut off or off steps back.
  static QIcon greyIcon(const QIcon& icon);

  /// Shows the brace bright while the two sliders are linked, and faint otherwise.
  void showLinked(bool linked);

protected:
  void paintEvent(QPaintEvent* event) override;

private:
  QToolButton* _imageButton;
  QToolButton* _soundButton;
  QToolButton* _linkButton;
  LevelSlider* _imageSlider;
  LevelSlider* _soundSlider;
  bool _linked;
};

}

#endif // CONTROLZONE_H
