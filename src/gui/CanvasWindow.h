/*
 * CanvasWindow.h
 *
 * (c) 2026 MapMap contributors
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

#ifndef CANVASWINDOW_H_
#define CANVASWINDOW_H_

#include <QColor>
#include <QImage>
#include <QOpenGLWindow>
#include <functional>

class QPaintDevice;

namespace mmp {

/**
 * The surface a canvas draws on: a native window of its own, inside the window of MapMap.
 *
 * A QOpenGLWidget draws into a texture, which Qt composes with the image of the whole window
 * around it, at every frame. Here, the canvas goes straight to the screen, and the widgets
 * around it are only painted when they change: much faster on a Raspberry Pi.
 *
 * It only shows an image: see CanvasOverlay, which puts it over the widget that gets the
 * mouse and the keyboard.
 */
class CanvasWindow : public QOpenGLWindow
{
  Q_OBJECT

public:
  /// Draws the canvas on a device, over black, in logical pixels.
  typedef std::function<void(QPaintDevice*)> PaintFunction;

  /// Creates the window, drawn by @a paint.
  explicit CanvasWindow(const PaintFunction& paint);

  /// Samples per pixel of a canvas, which smooth the edges of the shapes.
  static const int SAMPLES = 4;

  /**
   * Waits for the screen before showing each image, so that it is never torn. Off by
   * default: the wait blocks MapMap, once per window. To call before the window is shown.
   * Not under Wayland, whose compositor never shows a torn image.
   */
  void setWaitsForScreen(bool waits);

  /**
   * Draws the window again soon, as update() does, but also under Wayland, where Qt draws a
   * window only when the compositor asks for an image, and stops when it thinks the window is
   * hidden: an output covering the whole screen was no longer drawn.
   */
  void redraw();

  /// Draws the canvas again, apart from the screen, and returns the image.
  QImage grab();

  /**
   * Returns the color of the canvas shown at a point of the desktop, or an invalid color if
   * there is none there. The image of these windows is not part of QWidget::grab().
   */
  static QColor colorAt(const QPoint& globalPosition);

  /// Draws the canvases in these windows, the default, or in widgets (see isUsed()).
  static void setUsed(bool used);

  /// Returns true if the canvases are drawn in these windows: not where a window cannot be
  /// inside another, as without a desktop.
  static bool isUsed();

protected:
  void paintGL() override;
  bool event(QEvent* event) override;

private:
  PaintFunction _paint;
  /// True when an image was asked for by redraw() and is not drawn yet.
  bool _redrawPosted = false;
  static bool _used;
};

}

#endif /* CANVASWINDOW_H_ */
