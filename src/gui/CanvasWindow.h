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
#include <limits>
#include <memory>

class QOpenGLFramebufferObject;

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

  /// Destroys the window.
  ~CanvasWindow() override;

  /// Samples per pixel of a canvas, which smooth the edges of the shapes.
  static const int SAMPLES = 4;

  /// Width and height of the largest window smoothed by default: a projector of 1920 × 1200.
  static const int MAX_SMOOTHED_WIDTH = 1920;
  static const int MAX_SMOOTHED_HEIGHT = 1200;

  /// Most pixels of a window smoothed by default (see smoothEdgesUpTo()).
  static const int MAX_SMOOTHED_PIXELS = MAX_SMOOTHED_WIDTH * MAX_SMOOTHED_HEIGHT;

  /// For smoothEdgesUpTo(): smooths a window of any size.
  static const int ANY_SIZE = std::numeric_limits<int>::max();

  /**
   * Waits for the screen before showing each image, so that it is never torn. Off by
   * default: the wait blocks MapMap, once per window. To call before the window is shown.
   * Not under Wayland, whose compositor never shows a torn image.
   */
  void setWaitsForScreen(bool waits);

  /**
   * Smooths the edges of the shapes only while the window has at most @a pixels pixels (none
   * with 0, all with ANY_SIZE), in an image of its own, as the samples of a window cannot change
   * once it is shown. Smoothing the image of a whole 4K screen is too slow for a Raspberry Pi,
   * and its pixels are small enough to do without. The first call comes before the window is
   * shown; a later one changes the limit, and draws the window again.
   */
  void smoothEdgesUpTo(int pixels);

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
  /// Returns true if this window smooths the edges itself, at its current size.
  bool _smoothsInFramebuffer() const;

  PaintFunction _paint;
  /// Most pixels smoothed in an image apart, none with 0 (see smoothEdgesUpTo()).
  int _maxSmoothedPixels = 0;
  /// Where the window draws with samples (see smoothEdgesUpTo()).
  std::unique_ptr<QOpenGLFramebufferObject> _smoothed;
  /// The image of _smoothed, one sample per pixel, then copied to the window: OpenGL ES only
  /// reduces the samples to an image of the same format, which the window may not have.
  std::unique_ptr<QOpenGLFramebufferObject> _resolved;
  /// True when an image was asked for by redraw() and is not drawn yet.
  bool _redrawPosted = false;
  static bool _used;
};

}

#endif /* CANVASWINDOW_H_ */
