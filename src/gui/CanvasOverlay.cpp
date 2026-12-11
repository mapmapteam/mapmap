/*
 * CanvasOverlay.cpp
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

#include "CanvasOverlay.h"

#include <QAbstractScrollArea>
#include <QEvent>

#ifdef Q_OS_MACOS
#include "MacMouseMonitor.h"
#include <QApplication>
#include <QCursor>
#include <QMouseEvent>
#endif

namespace mmp {

CanvasOverlay::CanvasOverlay(QWindow* window, QAbstractScrollArea* view)
  : QObject(view),
    _view(view),
    _window(window)
{
  // Hidden by the window: painting it would send the whole window to the screen again.
  _view->viewport()->setUpdatesEnabled(false);
  _view->installEventFilter(this);
  _view->viewport()->installEventFilter(this);
#ifdef Q_OS_MACOS
  _window->installEventFilter(this);
  _monitor = addMacMouseMonitor([this]() {
    // Once Qt is done with this move.
    QMetaObject::invokeMethod(this, &CanvasOverlay::_forwardHover, Qt::QueuedConnection);
  });
#endif
  _attach();
}

CanvasOverlay::~CanvasOverlay()
{
#ifdef Q_OS_MACOS
  removeMacMouseMonitor(_monitor);
#endif
  // The container owns the window, once there is one.
  if (_container)
    delete _container;
  else
    delete _window;
}

void CanvasOverlay::_attach()
{
  QWidget* parent = _view->parentWidget();
  if (!_window || !parent)
    return;
  if (!_container)
  {
    _container = QWidget::createWindowContainer(_window, parent);
    // The mouse and the keyboard are for the view.
    _window->setFlag(Qt::WindowTransparentForInput);
    _window->setFlag(Qt::WindowDoesNotAcceptFocus);
    _container->setAttribute(Qt::WA_TransparentForMouseEvents);
    _container->setAcceptDrops(false);
    _container->setFocusPolicy(Qt::NoFocus);
  }
  else if (_container->parentWidget() != parent)
    _container->setParent(parent);
  _place();
  if (_view->isVisible())
    _container->show();
}

void CanvasOverlay::_place()
{
  if (!_container || !_view->parentWidget())
    return;
  const QWidget* viewport = _view->viewport();
  _container->setGeometry(QRect(viewport->mapTo(_view->parentWidget(), QPoint()), viewport->size()));
  _container->raise();
}

bool CanvasOverlay::eventFilter(QObject* watched, QEvent* event)
{
#ifdef Q_OS_MACOS
  if (watched == _window)
  {
    if (event->type() == QEvent::Leave)
      _forwardLeave();
    return false;
  }
#endif
  const bool isView = (watched == _view);
  switch (event->type())
  {
  case QEvent::Move:
  case QEvent::Resize:
  case QEvent::Show:
    _place();
    break;
  case QEvent::ParentChange:
    if (isView)
      _attach();
    break;
  case QEvent::ShowToParent:
    if (isView && _container)
      _container->show();
    break;
  case QEvent::HideToParent:
    if (isView && _container)
      _container->hide();
    break;
  default:
    break;
  }
  return false;
}

#ifdef Q_OS_MACOS
// On macOS, Qt gives a window inside another no move of the mouse when it lets it through, as
// asked, but does not give them to the window around it either, as it does elsewhere (Qt 6.8 to
// 6.12). Only the moves without a button pressed are lost.

void CanvasOverlay::_forwardHover()
{
  QWindow* topLevel = _view->window()->windowHandle();
  const QPoint pointer = QCursor::pos();
  const QWidget* viewport = _view->viewport();
  if (!topLevel || !viewport->isVisible() || !viewport->rect().contains(viewport->mapFromGlobal(pointer)))
    return;
  // Not to a window in the background, or under another one, a menu or a dialog.
  const QWidget* modal = QApplication::activeModalWidget();
  if (QGuiApplication::applicationState() != Qt::ApplicationActive || QApplication::activePopupWidget()
      || (modal && modal != _view->window()) || QGuiApplication::topLevelAt(pointer) != topLevel
      || QGuiApplication::mouseButtons() != Qt::NoButton)
    return;
  sendHover(_view->viewport(), pointer);
}

void CanvasOverlay::sendHover(QWidget* viewport, const QPoint& pointer)
{
  QWindow* topLevel = viewport->window()->windowHandle();
  if (!topLevel)
    return;
  const QPointF position = topLevel->mapFromGlobal(QPointF(pointer));
  QMouseEvent move(QEvent::MouseMove, position, position, pointer, Qt::NoButton, Qt::NoButton,
                   QGuiApplication::queryKeyboardModifiers());
  QCoreApplication::sendEvent(topLevel, &move);
  // Once the mouse has left the window, a move alone no longer makes it enter the view. After the
  // move, which makes it leave the widget of the window it was over, if any.
  if (!viewport->underMouse())
  {
    QEnterEvent enter(position, position, pointer);
    QCoreApplication::sendEvent(topLevel, &enter);
  }
}

void CanvasOverlay::_forwardLeave()
{
  // The mouse may only go to the widgets around.
  QWindow* topLevel = _view->window()->windowHandle();
  if (!topLevel || topLevel->geometry().contains(QCursor::pos()))
    return;
  QEvent leave(QEvent::Leave);
  QCoreApplication::sendEvent(topLevel, &leave);
}
#endif

}
