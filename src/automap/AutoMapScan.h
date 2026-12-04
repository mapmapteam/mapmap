/*
 * AutoMapScan.h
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

#ifndef AUTO_MAP_SCAN_H_
#define AUTO_MAP_SCAN_H_

#include "AutoMapFrameSource.h"
#include "Correspondence.h"
#include "GrayCodeDecoder.h"
#include "GrayCodePattern.h"

#include <QElapsedTimer>
#include <QObject>
#include <QTimer>
#include <functional>

namespace mmp {

/**
 * The scan of the scene with structured light, from the countdown to the
 * image of the scene seen from the projector.
 *
 * It runs with the event loop, without ever blocking the interface:
 *
 * 1. A countdown is projected, one number per second, so that everyone steps
 *    out of the field of the camera.
 * 2. Each image of the GrayCodePattern is projected in turn. The first
 *    images that the camera sends afterwards are thrown away: a webcam often
 *    sends images that it filmed before. Then the scan waits for two images
 *    in a row that hardly differ, and keeps the second.
 * 3. Once every image was read, it computes the Correspondence and the
 *    image of the scene seen from the projector.
 *
 * It fails when the camera sends no steady image in time, or when it does not
 * see the projection at all.
 */
class AutoMapScan : public QObject
{
  Q_OBJECT

public:
  /// Shows an image over the whole output; a null image stops showing it.
  using Display = std::function<void(const QImage&)>;

  /// How the scan is made.
  struct Options {
    /// The size of the output, in pixels.
    QSize outputSize;
    /// How many of the finest series of stripes to skip (see GrayCodePattern).
    int skippedFineBits = 0;
    /// How many numbers the countdown shows, one per second.
    int countdownSeconds = DEFAULT_COUNTDOWN_SECONDS;
    /// How long each number of the countdown stays, in milliseconds.
    int countdownStepMs = COUNTDOWN_STEP_MS;
    /// How many images of the camera are thrown away after each change of the projection.
    int discardedFrames = DEFAULT_DISCARDED_FRAMES;
    /// How long to wait for a steady image of each projection, in milliseconds.
    int patternTimeoutMs = DEFAULT_PATTERN_TIMEOUT_MS;
    /// The largest mean difference between two images in a row that are steady, in levels from 0 to 255.
    qreal steadyDifference = DEFAULT_STEADY_DIFFERENCE;
    /// When not empty, the images kept are written there: only when asked for.
    QString imagesFolder;
  };

  static const int DEFAULT_COUNTDOWN_SECONDS = 3;
  static const int COUNTDOWN_STEP_MS = 1000;
  static const int DEFAULT_DISCARDED_FRAMES = 4;
  static const int DEFAULT_PATTERN_TIMEOUT_MS = 3000;
  static constexpr qreal DEFAULT_STEADY_DIFFERENCE = 3.0;

  /// Below this share of points of the camera lit by the projector, the camera does not see the projection.
  static constexpr qreal MINIMUM_LIT_SHARE = 0.01;

  /**
   * @param source  what films the scene; the scan starts and stops it.
   * @param display what shows an image over the whole output.
   */
  AutoMapScan(AutoMapFrameSource* source, Display display, const Options& options, QObject* parent = nullptr);
  ~AutoMapScan() override;

  /// Returns the number of images projected after the countdown.
  int patternCount() const { return _pattern.stepCount(); }

  /// Returns true while the scan runs.
  bool isRunning() const { return _state != State::Idle; }

  /// Starts the scan. Does nothing while it runs.
  void start();

  /// Stops the scan, without result.
  void cancel();

  /// Returns what was read, once finished() was sent.
  const Correspondence& correspondence() const { return _correspondence; }

  /**
   * Returns the scene seen from the projector, once finished() was sent: an
   * image of the size of the output, transparent where nothing was read.
   */
  QImage projectorView() const { return _projectorView; }

  /// Returns how many times holes are filled in the image of the scene, for a number of skipped bits.
  static int holeFillPasses(int skippedFineBits);

  /// Returns the image of a number of the countdown, of the size @a size.
  static QImage countdownImage(const QSize& size, int number);

signals:
  /// The scan moved on: @a done images projected out of @a total, countdown included.
  void progressChanged(int done, int total);

  /// The scan ended, with a result.
  void finished();

  /// The scan stopped, for the reason given, already translated.
  void failed(const QString& message);

private:
  enum class State { Idle, Countdown, Patterns };

  void _countdownTick();
  void _showPattern(int index);
  void _onFrame(const QImage& frame);
  void _acceptFrame(const QImage& frame);
  void _onPatternTimeout();
  void _finish();
  void _fail(const QString& message);
  void _stop();
  int _totalSteps() const { return _options.countdownSeconds + _pattern.stepCount(); }

  // A small image in shades of gray, to compare two images of the camera quickly.
  static QImage _thumbnail(const QImage& frame);
  static qreal _meanDifference(const QImage& a, const QImage& b);

  AutoMapFrameSource* _source;
  Display _display;
  Options _options;
  GrayCodePattern _pattern;
  GrayCodeDecoder _decoder;

  State _state = State::Idle;
  int _countdownLeft = 0;
  int _patternIndex = 0;
  int _framesSinceShown = 0;
  QImage _previousThumbnail;
  QTimer _countdownTimer;
  QTimer _patternTimer;

  Correspondence _correspondence;
  QImage _projectorView;
};

}

#endif /* AUTO_MAP_SCAN_H_ */
