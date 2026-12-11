/*
 * CanvasOverlay.h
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

#ifndef CANVASOVERLAY_H_
#define CANVASOVERLAY_H_

#include <QObject>
#include <QPoint>
#include <QPointer>
#include <QWidget>
#include <QWindow>

class QAbstractScrollArea;

namespace mmp {

/**
 * Keeps a window over the viewport of a view, to show its image (see CanvasWindow).
 *
 * The window lets the mouse through: the view under it gets every event, as if it drew
 * itself. The viewport is never painted: all that shows is the window.
 *
 * The window is not inside the view but beside it, above: Qt would otherwise give a native
 * window to every widget around a window that is inside a scroll area.
 */
class CanvasOverlay : public QObject
{
  Q_OBJECT

public:
  /// Puts @a window over the viewport of @a view, and takes ownership of it. The view owns the overlay.
  CanvasOverlay(QWindow* window, QAbstractScrollArea* view);
  ~CanvasOverlay() override;

  /// Returns the widget that holds the window, or null as long as the view has no parent.
  QWidget* container() const { return _container; }

#ifdef Q_OS_MACOS
  /**
   * Gives the window of @a viewport a move of the mouse over it, without a button pressed, at
   * @a pointer on the desktop. The mouse enters the viewport if it was not over it yet.
   */
  static void sendHover(QWidget* viewport, const QPoint& pointer);
#endif

protected:
  bool eventFilter(QObject* watched, QEvent* event) override;

private:
  // Puts the container in the parent of the view.
  void _attach();
  // Gives the container the geometry of the viewport.
  void _place();

  QAbstractScrollArea* _view;
  QPointer<QWindow> _window;
  QPointer<QWidget> _container;

#ifdef Q_OS_MACOS
  // Gives the window of the view the moves of the mouse that Qt loses there.
  void _forwardHover();
  // The same when the mouse leaves.
  void _forwardLeave();
  // The monitor of the moves (see MacMouseMonitor.h).
  void* _monitor = nullptr;
#endif
};

}

#endif /* CANVASOVERLAY_H_ */
