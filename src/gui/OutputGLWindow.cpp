/*
 * OutputGLWindow.cpp
 *
 * (c) 2014 Sofian Audry -- info(@)sofianaudry(.)com
 * (c) 2014 Alexandre Quessy -- alexandre(@)quessy(.)net
 * (c) 2014 Dame Diongue -- baydamd(@)gmail(.)com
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

#include "OutputGLWindow.h"

#include "MainWindow.h"

#ifdef Q_OS_MACOS
#include "MacWindowLevel.h"
#endif

#include <QCloseEvent>
#include <QGuiApplication>
#include <QScreen>
#include <QOpenGLWidget>

namespace mmp {

OutputGLWindow:: OutputGLWindow(QWidget* parent, const MapperGLCanvas* canvas_) : QWidget(parent, Qt::Window)
{
  setWindowTitle(tr("MapMap - Output"));
  resize(DEFAULT_WIDTH, DEFAULT_HEIGHT);

  canvas = new OutputGLCanvas(canvas_->getMainWindow(), this, qobject_cast<QOpenGLWidget*>(canvas_->viewport()), canvas_->scene());
  canvas->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  canvas->setMinimumSize(MainWindow::OUTPUT_WINDOW_MINIMUM_WIDTH, MainWindow::OUTPUT_WINDOW_MINIMUM_HEIGHT);

  // Use the whole screen, even next to the notch of a laptop: Qt would otherwise
  // move the output below it.
  setAttribute(Qt::WA_ContentsMarginsRespectsSafeArea, false);
  canvas->setAttribute(Qt::WA_ContentsMarginsRespectsSafeArea, false);

  QLayout* layout = new QVBoxLayout;
  layout->setContentsMargins(0,0,0,0); // remove margin
  layout->addWidget(canvas);
  setLayout(layout);

  setCanvasDisplayCrosshair(false); // default
}

void OutputGLWindow::setMode(OutputMode mode, QScreen* screen)
{
  if (mode != OutputMode::Screen)
    screen = nullptr;
  else if (!screen)
    mode = OutputMode::Hidden;

  // Already there: only follow a change of resolution of the screen.
  if (mode == _mode && screen == _screen)
  {
    if (mode == OutputMode::Screen && geometry() != screen->geometry())
      setGeometry(screen->geometry());
    return;
  }

  _isChangingMode = true;
  _setAboveMenuBar(false);
  hide();
  _mode = mode;
  _screen = screen;

  switch (mode)
  {
  case OutputMode::Hidden:
    break;

  case OutputMode::Window:
    // A full screen state left by Linux would come back with the window.
    setWindowState(Qt::WindowNoState);
    setWindowFlags(Qt::Window);
    setGeometry(_visibleWindowGeometry());
    show();
    raise();
    break;

  case OutputMode::Screen:
    setWindowFlags(Qt::Window | Qt::FramelessWindowHint);
    setGeometry(screen->geometry());
#ifdef Q_OS_MACOS
    // The full screen of macOS opens a desktop of its own, with an animation.
    show();
    _setAboveMenuBar(true);
#else
    // Linux and Windows cover their task bars this way only, without animation.
    showFullScreen();
#endif
    raise();
    break;
  }

  _isChangingMode = false;
  _resetCursor();
}

void OutputGLWindow::setWindowGeometry(const QRect& geometry)
{
  if (!geometry.isValid())
    return;
  _windowGeometry = geometry;
  if (_mode == OutputMode::Window)
  {
    _isChangingMode = true;
    setGeometry(_visibleWindowGeometry());
    _isChangingMode = false;
  }
}

QRect OutputGLWindow::_visibleWindowGeometry() const
{
  // Its screen may have been unplugged since.
  if (_windowGeometry.isValid())
  {
    for (const QScreen* screen : QGuiApplication::screens())
    {
      if (screen->availableGeometry().intersects(_windowGeometry))
        return _windowGeometry;
    }
  }

  // The first time, or out of every screen: in the middle of the screen of MapMap.
  const QScreen* screen = parentWidget() ? parentWidget()->screen() : QGuiApplication::primaryScreen();
  QRect geometry(QPoint(), _windowGeometry.isValid() ? _windowGeometry.size() : QSize(DEFAULT_WIDTH, DEFAULT_HEIGHT));
  if (screen)
    geometry.moveCenter(screen->availableGeometry().center());
  return geometry;
}

void OutputGLWindow::_rememberWindowGeometry()
{
  if (_mode == OutputMode::Window && !_isChangingMode && isVisible())
    _windowGeometry = geometry();
}

void OutputGLWindow::closeEvent(QCloseEvent* event)
{
  // Only the button of the window: when MapMap quits, the mode is kept for next time.
  if (event->spontaneous() && _mode != OutputMode::Hidden)
  {
    event->ignore();
    emit closed();
    return;
  }
  QWidget::closeEvent(event);
}

void OutputGLWindow::moveEvent(QMoveEvent* event)
{
  QWidget::moveEvent(event);
  _rememberWindowGeometry();
}

void OutputGLWindow::resizeEvent(QResizeEvent* event)
{
  QWidget::resizeEvent(event);
  _rememberWindowGeometry();
}

void OutputGLWindow::changeEvent(QEvent* event)
{
  QWidget::changeEvent(event);
  // Qt may set the level of the window again when MapMap comes to the front.
  if (event->type() == QEvent::ActivationChange && _mode == OutputMode::Screen)
    _setAboveMenuBar(true);
}

void OutputGLWindow::_setAboveMenuBar(bool above)
{
#ifdef Q_OS_MACOS
  if (isVisible())
    setMacWindowAboveMenuBar(this, above);
#else
  Q_UNUSED(above);
#endif
}

void OutputGLWindow::_resetCursor()
{
  setCursor(_mode == OutputMode::Screen ? Qt::BlankCursor : Qt::ArrowCursor);
}

void OutputGLWindow::setCanvasDisplayCrosshair(bool crosshair)
{
  canvas->setDisplayCrosshair(crosshair);
  _resetCursor();
}

void OutputGLWindow::setSyphonOutputEnabled(bool on)
{
  canvas->setSyphonOutputEnabled(on);
}

void OutputGLWindow::setDisplayTestSignal(bool displayTestSignal)
{
  canvas->setDisplayTestSignal(displayTestSignal);
  canvas->update();
}

}
