/*
 * AutoMapScan.cpp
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

#include "AutoMapScan.h"

#include <QDir>
#include <QFont>
#include <QPainter>
#include <QtDebug>

namespace mmp {

namespace {

// The width of the thumbnails compared to tell a steady image.
const int THUMBNAIL_WIDTH = 80;

// The size of the number of the countdown, and of the text under it, as shares of the height of the output.
const qreal COUNTDOWN_NUMBER_HEIGHT = 0.45;
const qreal COUNTDOWN_TEXT_HEIGHT = 0.07;
// Where the text is, below the number, as a share of the height of the output.
const qreal COUNTDOWN_TEXT_TOP = 0.72;

const int MILLISECONDS_PER_SECOND = 1000;

}

AutoMapScan::AutoMapScan(AutoMapFrameSource* source, Display display, const Options& options, QObject* parent)
  : QObject(parent),
    _source(source),
    _display(std::move(display)),
    _options(options),
    _pattern(options.outputSize, options.skippedFineBits),
    _decoder(_pattern)
{
  _countdownTimer.setInterval(_options.countdownStepMs);
  connect(&_countdownTimer, &QTimer::timeout, this, &AutoMapScan::_countdownTick);
  _patternTimer.setSingleShot(true);
  connect(&_patternTimer, &QTimer::timeout, this, &AutoMapScan::_onPatternTimeout);
}

AutoMapScan::~AutoMapScan()
{
  if (isRunning())
    _stop();
}

int AutoMapScan::holeFillPasses(int skippedFineBits)
{
  // A camera with fewer points than the output leaves holes of a pixel or
  // two; with skipped bits, the points land on a grid of 2^skipped pixels.
  return (1 << qMax(0, skippedFineBits)) + 1;
}

QImage AutoMapScan::countdownImage(const QSize& size, int number)
{
  QImage image(size, QImage::Format_RGB32);
  image.fill(Qt::black);
  QPainter painter(&image);
  painter.setRenderHint(QPainter::Antialiasing);
  painter.setRenderHint(QPainter::TextAntialiasing);
  painter.setPen(Qt::white);

  QFont font = painter.font();
  font.setBold(true);
  font.setPixelSize(qMax(1, qRound(size.height() * COUNTDOWN_NUMBER_HEIGHT)));
  painter.setFont(font);
  painter.drawText(QRect(0, 0, size.width(), qRound(size.height() * COUNTDOWN_TEXT_TOP)),
                   Qt::AlignCenter, QString::number(number));

  font.setBold(false);
  font.setPixelSize(qMax(1, qRound(size.height() * COUNTDOWN_TEXT_HEIGHT)));
  painter.setFont(font);
  painter.drawText(QRect(0, qRound(size.height() * COUNTDOWN_TEXT_TOP), size.width(),
                         size.height() - qRound(size.height() * COUNTDOWN_TEXT_TOP)),
                   Qt::AlignHCenter | Qt::AlignTop, tr("Step out of the picture and do not move"));
  return image;
}

void AutoMapScan::start()
{
  if (isRunning())
    return;

  _decoder = GrayCodeDecoder(_pattern);
  _correspondence = Correspondence();
  _projectorView = QImage();

  if (!_options.imagesFolder.isEmpty() && !QDir().mkpath(_options.imagesFolder))
    qWarning() << "Auto-mapping: cannot create the folder" << _options.imagesFolder;

  QString error;
  connect(_source, &AutoMapFrameSource::frameReady, this, &AutoMapScan::_onFrame, Qt::UniqueConnection);
  if (!_source->start(&error))
  {
    disconnect(_source, &AutoMapFrameSource::frameReady, this, &AutoMapScan::_onFrame);
    emit failed(error);
    return;
  }

  _state = State::Countdown;
  _countdownLeft = _options.countdownSeconds;
  emit progressChanged(0, _totalSteps());
  if (_countdownLeft > 0)
  {
    const QImage image = countdownImage(_options.outputSize, _countdownLeft);
    _display(image);
    _source->setProjectedImage(image);
    _countdownTimer.start();
  }
  else
  {
    _state = State::Patterns;
    _showPattern(0);
  }
}

void AutoMapScan::cancel()
{
  if (isRunning())
    _stop();
}

void AutoMapScan::_countdownTick()
{
  _countdownLeft--;
  emit progressChanged(_options.countdownSeconds - _countdownLeft, _totalSteps());
  if (_countdownLeft > 0)
  {
    const QImage image = countdownImage(_options.outputSize, _countdownLeft);
    _display(image);
    _source->setProjectedImage(image);
    return;
  }
  _countdownTimer.stop();
  _state = State::Patterns;
  _showPattern(0);
}

void AutoMapScan::_showPattern(int index)
{
  _patternIndex = index;
  _framesSinceShown = 0;
  _previousThumbnail = QImage();
  const QImage image = _pattern.image(index);
  _display(image);
  _source->setProjectedImage(image);
  _patternTimer.start(_options.patternTimeoutMs);
}

void AutoMapScan::_onFrame(const QImage& frame)
{
  if (_state != State::Patterns || frame.isNull())
    return;

  // The first images may have been filmed before the projection changed.
  _framesSinceShown++;
  if (_framesSinceShown <= _options.discardedFrames)
    return;

  const QImage thumbnail = _thumbnail(frame);
  if (!_previousThumbnail.isNull() && _meanDifference(thumbnail, _previousThumbnail) <= _options.steadyDifference)
  {
    _acceptFrame(frame);
    return;
  }
  _previousThumbnail = thumbnail;
}

void AutoMapScan::_acceptFrame(const QImage& frame)
{
  _patternTimer.stop();
  if (!_options.imagesFolder.isEmpty())
  {
    const QString name = QStringLiteral("%1-%2.png").arg(_patternIndex, 2, 10, QLatin1Char('0'))
                                                     .arg(_pattern.step(_patternIndex).name());
    if (!frame.save(QDir(_options.imagesFolder).filePath(name)))
      qWarning() << "Auto-mapping: cannot write" << name << "in" << _options.imagesFolder;
  }

  if (!_decoder.addImage(_patternIndex, frame))
  {
    _fail(tr("The camera changed the size of its images during the scan."));
    return;
  }

  // Once white and black are read: does the camera see the projection at all?
  if (_pattern.step(_patternIndex).kind == PatternStep::Black && _decoder.litShare() < MINIMUM_LIT_SHARE)
  {
    _fail(tr("The camera does not see the projection. Point it at what the projector lights, and darken the room."));
    return;
  }

  emit progressChanged(_options.countdownSeconds + _patternIndex + 1, _totalSteps());
  if (_patternIndex + 1 < _pattern.stepCount())
    _showPattern(_patternIndex + 1);
  else
    _finish();
}

void AutoMapScan::_onPatternTimeout()
{
  if (_state != State::Patterns)
    return;
  if (_framesSinceShown == 0)
    _fail(tr("The camera sends no images."));
  else
    _fail(tr("The image of the camera did not settle within %1 seconds: something moves in the picture.")
              .arg(_options.patternTimeoutMs / MILLISECONDS_PER_SECOND));
}

void AutoMapScan::_finish()
{
  _stop();
  _correspondence = _decoder.result();
  _projectorView = _correspondence.projectorView(_decoder.whiteImage(), holeFillPasses(_pattern.skippedFineBits()));
  if (!_options.imagesFolder.isEmpty())
    _projectorView.save(QDir(_options.imagesFolder).filePath(QStringLiteral("projector-view.png")));
  emit finished();
}

void AutoMapScan::_fail(const QString& message)
{
  _stop();
  emit failed(message);
}

void AutoMapScan::_stop()
{
  _state = State::Idle;
  _countdownTimer.stop();
  _patternTimer.stop();
  disconnect(_source, &AutoMapFrameSource::frameReady, this, &AutoMapScan::_onFrame);
  _source->setProjectedImage(QImage());
  _display(QImage());
}

QImage AutoMapScan::_thumbnail(const QImage& frame)
{
  return frame.scaledToWidth(THUMBNAIL_WIDTH, Qt::SmoothTransformation).convertToFormat(QImage::Format_Grayscale8);
}

qreal AutoMapScan::_meanDifference(const QImage& a, const QImage& b)
{
  if (a.size() != b.size() || a.isNull())
    return std::numeric_limits<qreal>::max();
  qint64 sum = 0;
  for (int y = 0; y < a.height(); y++)
  {
    const uchar* lineA = a.constScanLine(y);
    const uchar* lineB = b.constScanLine(y);
    for (int x = 0; x < a.width(); x++)
      sum += qAbs(int(lineA[x]) - int(lineB[x]));
  }
  return qreal(sum) / (qreal(a.width()) * a.height());
}

}
