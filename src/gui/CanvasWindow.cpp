/*
 * CanvasWindow.cpp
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

#include "CanvasWindow.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QOpenGLFunctions>
#include <QOpenGLPaintDevice>
#include <QSurfaceFormat>

namespace mmp {

namespace {

/// Bits of the stencil and depth buffers, which QPainter needs.
const int STENCIL_BITS = 8;
const int DEPTH_BITS = 24;

/// Clears the current framebuffer, to black.
void clear()
{
  QOpenGLFunctions* gl = QOpenGLContext::currentContext()->functions();
  gl->glClearColor(0, 0, 0, 1);
  gl->glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
}

/// Returns true under Wayland.
bool isWayland()
{
  return QGuiApplication::platformName().startsWith(QLatin1String("wayland"));
}

} // namespace

bool CanvasWindow::_used = true;

CanvasWindow::CanvasWindow(const PaintFunction& paint)
  // In the group of all the contexts, to share the textures and the shaders.
  : QOpenGLWindow(QOpenGLContext::globalShareContext(), QOpenGLWindow::NoPartialUpdate),
    _paint(paint)
{
  QSurfaceFormat format = requestedFormat();
  format.setSamples(SAMPLES);
  format.setStencilBufferSize(STENCIL_BITS);
  format.setDepthBufferSize(DEPTH_BITS);
  format.setSwapInterval(0);
  setFormat(format);
}

CanvasWindow::~CanvasWindow()
{
  // The framebuffer belongs to the context of the window.
  if (_smoothed && isValid())
  {
    makeCurrent();
    _smoothed.reset();
    _resolved.reset();
    doneCurrent();
  }
}

void CanvasWindow::setWaitsForScreen(bool waits)
{
  // Qt would wait for the compositor of Wayland at every image, blocking MapMap for nothing.
  QSurfaceFormat format = requestedFormat();
  format.setSwapInterval(waits && !isWayland() ? 1 : 0);
  setFormat(format);
}

void CanvasWindow::smoothEdgesUpTo(int pixels)
{
  _maxSmoothedPixels = pixels;
  // Ignored once the window is shown, which keeps the format of the first call.
  QSurfaceFormat format = requestedFormat();
  format.setSamples(0);
  setFormat(format);
  redraw();
}

void CanvasWindow::redraw()
{
  update();
  // Asked once per turn of the event loop; the image is only drawn if update() was called.
  if (isWayland() && isVisible() && !_redrawPosted)
  {
    _redrawPosted = true;
    QCoreApplication::postEvent(this, new QEvent(QEvent::UpdateRequest));
  }
}

bool CanvasWindow::event(QEvent* event)
{
  if (event->type() == QEvent::UpdateRequest)
    _redrawPosted = false;
  return QOpenGLWindow::event(event);
}

bool CanvasWindow::_smoothsInFramebuffer() const
{
  const QSize pixels = size() * devicePixelRatio();
  return _maxSmoothedPixels > 0 && qint64(pixels.width()) * pixels.height() <= _maxSmoothedPixels;
}

void CanvasWindow::paintGL()
{
  if (!_smoothsInFramebuffer())
  {
    _smoothed.reset();
    _resolved.reset();
    clear();
    _paint(this);
    return;
  }

  // Drawn with samples apart, then copied to the window, which has none.
  const QSize pixels = size() * devicePixelRatio();
  if (!_smoothed || _smoothed->size() != pixels)
  {
    QOpenGLFramebufferObjectFormat format;
    format.setSamples(SAMPLES);
    format.setAttachment(QOpenGLFramebufferObject::CombinedDepthStencil);
    _smoothed = std::make_unique<QOpenGLFramebufferObject>(pixels, format);
    _resolved = std::make_unique<QOpenGLFramebufferObject>(pixels);
  }
  _smoothed->bind();
  context()->functions()->glViewport(0, 0, pixels.width(), pixels.height());
  clear();
  QOpenGLPaintDevice device(pixels);
  device.setDevicePixelRatio(devicePixelRatio());
  _paint(&device);
  const QRect rect(QPoint(), pixels);
  QOpenGLFramebufferObject::blitFramebuffer(_resolved.get(), rect, _smoothed.get(), rect);
  QOpenGLFramebufferObject::blitFramebuffer(nullptr, rect, _resolved.get(), rect);
  QOpenGLFramebufferObject::bindDefault();
}

QImage CanvasWindow::grab()
{
  if (!isValid())
    return QImage();
  makeCurrent();
  const QSize pixels = size() * devicePixelRatio();
  QOpenGLFramebufferObject framebuffer(pixels, QOpenGLFramebufferObject::CombinedDepthStencil);
  framebuffer.bind();
  context()->functions()->glViewport(0, 0, pixels.width(), pixels.height());
  clear();
  QOpenGLPaintDevice device(pixels);
  device.setDevicePixelRatio(devicePixelRatio());
  _paint(&device);
  QImage image = framebuffer.toImage();
  framebuffer.release();
  doneCurrent();
  image.setDevicePixelRatio(devicePixelRatio());
  return image;
}

QColor CanvasWindow::colorAt(const QPoint& globalPosition)
{
  // Not under another window, or a menu.
  const QWindow* topLevel = QGuiApplication::topLevelAt(globalPosition);
  if (!topLevel)
    return QColor();
  const QList<CanvasWindow*> canvases = topLevel->findChildren<CanvasWindow*>();
  for (CanvasWindow* canvas : canvases)
  {
    const QPoint position = canvas->mapFromGlobal(globalPosition);
    if (!canvas->isExposed() || !QRect(QPoint(), canvas->size()).contains(position))
      continue;
    const QImage image = canvas->grab();
    const QPoint pixel = (QPointF(position) * image.devicePixelRatio()).toPoint();
    return image.rect().contains(pixel) ? image.pixelColor(pixel) : QColor();
  }
  return QColor();
}

void CanvasWindow::setUsed(bool used)
{
  _used = used;
}

bool CanvasWindow::isUsed()
{
  // Elsewhere, as on a Raspberry Pi without a desktop ("eglfs"), a program has a single window.
  const QString platform = QGuiApplication::platformName();
  return _used && (platform == QLatin1String("cocoa") || platform == QLatin1String("windows")
                   || platform == QLatin1String("xcb") || platform.startsWith(QLatin1String("wayland")));
}

}
