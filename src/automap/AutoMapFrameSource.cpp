/*
 * AutoMapFrameSource.cpp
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

#include "AutoMapFrameSource.h"

#include <QCamera>
#include <QMediaCaptureSession>
#include <QVideoFrame>
#include <QVideoSink>
#include <QtDebug>

namespace mmp {

CameraFrameSource::CameraFrameSource(const QCameraDevice& device, QObject* parent)
  : AutoMapFrameSource(parent),
    _device(device)
{
}

CameraFrameSource::~CameraFrameSource()
{
  stop();
}

bool CameraFrameSource::start(QString* error)
{
  if (_camera)
    return true;
  if (_device.isNull())
  {
    if (error)
      *error = tr("No camera is connected.");
    return false;
  }

  _camera = new QCamera(_device, this);
  _session = new QMediaCaptureSession(this);
  _sink = new QVideoSink(this);
  _session->setCamera(_camera);
  _session->setVideoSink(_sink);
  connect(_sink, &QVideoSink::videoFrameChanged, this, &CameraFrameSource::_onFrame);
  connect(_camera, &QCamera::errorOccurred, this, [](QCamera::Error, const QString& message) {
    qWarning() << "Auto-mapping camera:" << message;
  });
  _camera->start();
  return true;
}

void CameraFrameSource::stop()
{
  if (_camera)
    _camera->stop();
  delete _session;
  delete _sink;
  delete _camera;
  _session = nullptr;
  _sink = nullptr;
  _camera = nullptr;
}

void CameraFrameSource::_onFrame(const QVideoFrame& frame)
{
  if (!frame.isValid())
    return;
  const QImage image = frame.toImage();
  if (!image.isNull())
    emit frameReady(image.convertToFormat(QImage::Format_RGB32));
}

SimulatedFrameSource::SimulatedFrameSource(const SyntheticScene& scene, int frameInterval,
                                           int latencyFrames, QObject* parent)
  : AutoMapFrameSource(parent),
    _scene(scene),
    _latencyFrames(qMax(0, latencyFrames))
{
  _timer.setInterval(frameInterval);
  connect(&_timer, &QTimer::timeout, this, &SimulatedFrameSource::_sendFrame);
  _projected = QImage(scene.outputSize(), QImage::Format_Grayscale8);
  _projected.fill(Qt::black);
}

bool SimulatedFrameSource::start(QString* error)
{
  Q_UNUSED(error);
  _pending.clear();
  _timer.start();
  return true;
}

void SimulatedFrameSource::stop()
{
  _timer.stop();
  _pending.clear();
}

void SimulatedFrameSource::setProjectedImage(const QImage& image)
{
  if (image.isNull())
  {
    _projected = QImage(_scene.outputSize(), QImage::Format_Grayscale8);
    _projected.fill(Qt::black);
  }
  else
    _projected = image;
}

void SimulatedFrameSource::_sendFrame()
{
  _pending.enqueue(_scene.film(_projected, _frameNumber++));
  if (_pending.size() > _latencyFrames)
    emit frameReady(_pending.dequeue());
}

}
