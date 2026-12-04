/*
 * OutputGLWindow.h
 *
 * (c) 2013-2026 Sofian Audry
 * (c) 2014-2026 Alexandre Quessy
 * (c) 2014-2016 Dame Diongue
 * (c) 2018 Lucas Adair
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

#ifndef OUTPUTGLWINDOW_H_
#define OUTPUTGLWINDOW_H_

#include <QPointer>
#include <QWidget>
#include <QtGlobal>
#include "OutputGLCanvas.h"
#include "OutputScreen.h"

class QScreen;

namespace mmp {

/**
 * The window that shows the output (see OutputGLCanvas), in one of three
 * modes: hidden, an ordinary window, or a window without a frame that covers
 * exactly one screen. Covering a screen is not the full screen of the system:
 * on macOS, no animation and no separate desktop.
 *
 * The cursor is hidden while the window covers a screen.
 */
class OutputGLWindow : public QWidget
{
  Q_OBJECT

public:
  OutputGLWindow(QWidget* parent, const MapperGLCanvas* canvas_);

  /**
   * Shows the output in `mode`.
   *
   * @param mode   how to show it.
   * @param screen the screen to cover in OutputMode::Screen; without one, the window is hidden.
   */
  void setMode(OutputMode mode, QScreen* screen = nullptr);

  /// Returns how the output is shown.
  OutputMode mode() const { return _mode; }

  /// Returns the place of the ordinary window, in the coordinates of the desktop.
  QRect windowGeometry() const { return _windowGeometry; }

  /**
   * Sets the place of the ordinary window. It moves at once when the output
   * is in a window, else the next time it is.
   */
  void setWindowGeometry(const QRect& geometry);

public slots:
  void setCanvasDisplayCrosshair(bool crosshair);
  void setDisplayTestSignal(bool displayTestSignal);
  void setSyphonOutputEnabled(bool on);

signals:
  /// The ordinary window was closed by its button.
  void closed();

public:
  OutputGLCanvas* getCanvas() const { return canvas; }

  /// Size of the ordinary window the first time it is shown.
  static const int DEFAULT_WIDTH = 800;
  static const int DEFAULT_HEIGHT = 450;

protected:
  void closeEvent(QCloseEvent* event) override;
  void moveEvent(QMoveEvent* event) override;
  void resizeEvent(QResizeEvent* event) override;
  void changeEvent(QEvent* event) override;

private:
  OutputGLCanvas* canvas;

  void _resetCursor();
  /// Keeps the place of the ordinary window, while it is shown.
  void _rememberWindowGeometry();
  /// Returns a place for the ordinary window on a connected screen.
  QRect _visibleWindowGeometry() const;
  /// Puts the window above the menu bar and the Dock, on macOS.
  void _setAboveMenuBar(bool above);

  OutputMode _mode = OutputMode::Hidden;
  QPointer<QScreen> _screen;
  QRect _windowGeometry;
  /// True while the mode changes: the window moves without the user.
  bool _isChangingMode = false;
};

}

#endif /* OutputGLWINDOW_H_ */
