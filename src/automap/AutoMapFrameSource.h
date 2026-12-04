/*
 * AutoMapFrameSource.h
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

#ifndef AUTO_MAP_FRAME_SOURCE_H_
#define AUTO_MAP_FRAME_SOURCE_H_

#include "SyntheticScene.h"

#include <QCameraDevice>
#include <QImage>
#include <QObject>
#include <QQueue>
#include <QTimer>

class QCamera;
class QMediaCaptureSession;
class QVideoFrame;
class QVideoSink;

namespace mmp {

/**
 * What films the scene during a scan: a real camera, or a simulated one.
 *
 * It sends each image as it comes, in colour. Nothing is written to the disk.
 */
class AutoMapFrameSource : public QObject
{
  Q_OBJECT

public:
  explicit AutoMapFrameSource(QObject* parent = nullptr) : QObject(parent) {}

  /// Starts sending images. Returns false, with a message in @a error, when it cannot.
  virtual bool start(QString* error) = 0;

  /// Stops sending images.
  virtual void stop() = 0;

  /**
   * Tells what the projector shows now. A real camera does not need it: it
   * films the scene. A simulated camera computes what it would see.
   */
  virtual void setProjectedImage(const QImage& image) { Q_UNUSED(image); }

signals:
  /// A new image of the camera.
  void frameReady(const QImage& frame);
};

/// A real camera, opened with Qt Multimedia.
class CameraFrameSource : public AutoMapFrameSource
{
  Q_OBJECT

public:
  explicit CameraFrameSource(const QCameraDevice& device, QObject* parent = nullptr);
  ~CameraFrameSource() override;

  bool start(QString* error) override;
  void stop() override;

private:
  void _onFrame(const QVideoFrame& frame);

  QCameraDevice _device;
  QCamera* _camera = nullptr;
  QMediaCaptureSession* _session = nullptr;
  QVideoSink* _sink = nullptr;
};

/**
 * A simulated camera that films a SyntheticScene, to try the scan without a
 * camera or a projector.
 *
 * Like many webcams, it sends its images late: what the projector shows
 * appears only after a few images.
 */
class SimulatedFrameSource : public AutoMapFrameSource
{
  Q_OBJECT

public:
  /// How many images late a simulated camera is, by default.
  static const int DEFAULT_LATENCY_FRAMES = 3;

  /// The time between two images of a simulated camera, by default: 30 images per second.
  static const int DEFAULT_FRAME_INTERVAL_MS = 33;

  /**
   * @param scene          what the camera films.
   * @param frameInterval  the time between two images, in milliseconds.
   * @param latencyFrames  how many images late it is.
   */
  SimulatedFrameSource(const SyntheticScene& scene,
                       int frameInterval = DEFAULT_FRAME_INTERVAL_MS,
                       int latencyFrames = DEFAULT_LATENCY_FRAMES,
                       QObject* parent = nullptr);

  bool start(QString* error) override;
  void stop() override;
  void setProjectedImage(const QImage& image) override;

private:
  void _sendFrame();

  SyntheticScene _scene;
  int _latencyFrames;
  QTimer _timer;
  QImage _projected;
  // The images computed but not sent yet: the latency of the camera.
  QQueue<QImage> _pending;
  int _frameNumber = 0;
};

}

#endif /* AUTO_MAP_FRAME_SOURCE_H_ */
