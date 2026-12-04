/*
 * AutoMappingDialog.cpp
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

#include "AutoMappingDialog.h"

#include "AutoMapFrameSource.h"
#include "AutoMapScan.h"
#include "Correspondence.h"
#include "MainWindow.h"
#include "SyntheticScene.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QElapsedTimer>
#include <QFormLayout>
#include <QGuiApplication>
#include <QLabel>
#include <QMediaDevices>
#include <QProgressBar>
#include <QPushButton>
#include <QScreen>
#include <QVBoxLayout>
#include <QtMath>

namespace mmp {

namespace {

bool simulation = false;
QString imagesFolderPath;

// The size of the image of the camera in the window.
const QSize PREVIEW_SIZE(480, 270);
// The time between two images of the preview, in milliseconds: enough to aim the camera.
const int PREVIEW_INTERVAL_MS = 100;

// The size of the images of the simulated camera: a 720p webcam.
const QSize SIMULATED_CAMERA_SIZE(1280, 720);

// What a webcam sends, to estimate how long a scan takes.
const int CAMERA_FRAMES_PER_SECOND = 30;
// Besides those thrown away, two images are needed to tell that the image is steady.
const int FRAMES_TO_SETTLE = 2;

// Where nothing was read, in the scene seen from the projector: red, half seen through.
const QColor UNREAD_COLOR(220, 0, 0, 140);

const int PERCENT = 100;

}

AutoMappingDialog::AutoMappingDialog(MainWindow* mainWindow)
  : QDialog(mainWindow),
    _mainWindow(mainWindow)
{
  setWindowTitle(tr("Auto-Mapping"));

  _cameraBox = new QComboBox(this);
  if (simulation)
    _cameraBox->addItem(tr("Simulated scene (--auto-mapping-simulation)"));
  else
  {
    const QList<QCameraDevice> cameras = QMediaDevices::videoInputs();
    for (const QCameraDevice& camera : cameras)
    {
      _cameraBox->addItem(camera.description(), QVariant::fromValue(camera));
      if (camera == QMediaDevices::defaultVideoInput())
        _cameraBox->setCurrentIndex(_cameraBox->count() - 1);
    }
  }

  _screenBox = new QComboBox(this);
  const QList<QScreen*> screens = QGuiApplication::screens();
  for (QScreen* screen : screens)
  {
    _screenBox->addItem(tr("%1 - %2 × %3").arg(screen->name())
                            .arg(screen->size().width()).arg(screen->size().height()));
    if (screen == _mainWindow->outputScreen())
      _screenBox->setCurrentIndex(_screenBox->count() - 1);
  }
  if (!_mainWindow->outputScreen() && !screens.isEmpty())
    _screenBox->setCurrentIndex(screens.size() - 1);

  _preview = new QLabel(this);
  _preview->setFixedSize(PREVIEW_SIZE);
  _preview->setAlignment(Qt::AlignCenter);
  _preview->setStyleSheet(QStringLiteral("background-color: black; color: gray;"));

  _reminder = new QLabel(tr("Place the camera next to the projector, so that it sees everything the projector lights. "
                            "Nobody in the picture, and darken the room.\n"
                            "After the scan, do not touch the zoom, the focus or the framing of the projector: "
                            "the image would no longer match."), this);
  _reminder->setWordWrap(true);

  _skipFineStripes = new QCheckBox(tr("Skip the finest stripes (faster, for a blurry camera, but less precise)"), this);
  _estimate = new QLabel(this);

  _progress = new QProgressBar(this);
  _progress->setTextVisible(false);
  _status = new QLabel(this);
  _status->setWordWrap(true);

  QDialogButtonBox* buttons = new QDialogButtonBox(this);
  _startButton = buttons->addButton(tr("Start"), QDialogButtonBox::AcceptRole);
  _closeButton = buttons->addButton(QDialogButtonBox::Close);
  _startButton->setDefault(true);

  QFormLayout* form = new QFormLayout;
  form->addRow(tr("Camera:"), _cameraBox);
  form->addRow(tr("Projector screen:"), _screenBox);

  QVBoxLayout* layout = new QVBoxLayout(this);
  layout->addLayout(form);
  layout->addWidget(_preview, 0, Qt::AlignHCenter);
  layout->addWidget(_reminder);
  layout->addWidget(_skipFineStripes);
  layout->addWidget(_estimate);
  layout->addWidget(_progress);
  layout->addWidget(_status);
  layout->addWidget(buttons);

  connect(_cameraBox, &QComboBox::currentIndexChanged, this, &AutoMappingDialog::_openCamera);
  connect(_skipFineStripes, &QCheckBox::toggled, this, &AutoMappingDialog::_updateEstimate);
  connect(_startButton, &QPushButton::clicked, this, &AutoMappingDialog::_start);
  connect(_closeButton, &QPushButton::clicked, this, &AutoMappingDialog::reject);

  _updateEstimate();
  _setRunning(false);
  _openCamera();
}

AutoMappingDialog::~AutoMappingDialog()
{
  _cancel();
  _closeCamera();
}

void AutoMappingDialog::setSimulation(bool on)
{
  simulation = on;
}

bool AutoMappingDialog::isSimulation()
{
  return simulation;
}

void AutoMappingDialog::setImagesFolder(const QString& folder)
{
  imagesFolderPath = folder;
}

QString AutoMappingDialog::imagesFolder()
{
  return imagesFolderPath;
}

QSize AutoMappingDialog::_outputSize() const
{
  return _mainWindow->getOutputFrame().size().toSize();
}

void AutoMappingDialog::_openCamera()
{
  _closeCamera();
  _preview->clear();

  if (simulation)
    _source = new SimulatedFrameSource(SyntheticScene::blocksOnTable(SIMULATED_CAMERA_SIZE, _outputSize()),
                                       SimulatedFrameSource::DEFAULT_FRAME_INTERVAL_MS,
                                       SimulatedFrameSource::DEFAULT_LATENCY_FRAMES, this);
  else if (_cameraBox->currentIndex() >= 0)
    _source = new CameraFrameSource(_cameraBox->currentData().value<QCameraDevice>(), this);
  else
  {
    _preview->setText(tr("No camera is connected."));
    _startButton->setEnabled(false);
    return;
  }

  connect(_source, &AutoMapFrameSource::frameReady, this, &AutoMappingDialog::_onPreviewFrame);
  QString error;
  if (!_source->start(&error))
  {
    _preview->setText(error);
    _startButton->setEnabled(false);
    return;
  }
  _startButton->setEnabled(true);
}

void AutoMappingDialog::_closeCamera()
{
  if (!_source)
    return;
  _source->stop();
  delete _source;
}

void AutoMappingDialog::_onPreviewFrame(const QImage& frame)
{
  static QElapsedTimer sincePreview;
  if (sincePreview.isValid() && sincePreview.elapsed() < PREVIEW_INTERVAL_MS)
    return;
  sincePreview.start();
  _preview->setPixmap(QPixmap::fromImage(frame.scaled(PREVIEW_SIZE, Qt::KeepAspectRatio, Qt::FastTransformation)));
}

void AutoMappingDialog::_updateEstimate()
{
  const GrayCodePattern pattern(_outputSize(), _skipFineStripes->isChecked() ? SKIPPED_FINE_BITS : 0);
  const int frames = pattern.stepCount() * (AutoMapScan::DEFAULT_DISCARDED_FRAMES + FRAMES_TO_SETTLE);
  const int seconds = AutoMapScan::DEFAULT_COUNTDOWN_SECONDS + qCeil(qreal(frames) / CAMERA_FRAMES_PER_SECOND);
  _estimate->setText(tr("%1 images, about %2 seconds.").arg(pattern.stepCount()).arg(seconds));
}

void AutoMappingDialog::_start()
{
  if (_scan || !_source)
    return;

  // The simulated scene follows the size of the output, which may have changed.
  if (simulation)
    _openCamera();

  const QList<QScreen*> screens = QGuiApplication::screens();
  const int screenIndex = _screenBox->currentIndex();
  QScreen* screen = (screenIndex >= 0 && screenIndex < screens.size()) ? screens.at(screenIndex) : nullptr;
  if (!_mainWindow->beginAutoMappingOutput(screen))
  {
    _status->setText(tr("The scan needs the output over the whole screen of the projector."));
    return;
  }

  AutoMapScan::Options options;
  options.outputSize = _outputSize();
  options.skippedFineBits = _skipFineStripes->isChecked() ? SKIPPED_FINE_BITS : 0;
  options.imagesFolder = imagesFolderPath;

  MainWindow* mainWindow = _mainWindow;
  _scan = new AutoMapScan(_source, [mainWindow](const QImage& image) { mainWindow->showAutoMappingPattern(image); },
                          options, this);
  connect(_scan, &AutoMapScan::progressChanged, this, &AutoMappingDialog::_onProgress);
  connect(_scan, &AutoMapScan::finished, this, &AutoMappingDialog::_onFinished);
  connect(_scan, &AutoMapScan::failed, this, &AutoMappingDialog::_onFailed);

  _status->setText(tr("Scanning: do not move."));
  _setRunning(true);
  _scan->start();
}

void AutoMappingDialog::_cancel()
{
  if (!_scan)
    return;
  _scan->cancel();
  _scan->deleteLater();
  _scan = nullptr;
  _mainWindow->endAutoMappingOutput();
  _setRunning(false);
  _progress->reset();
  _status->setText(tr("Scan cancelled."));
  // The scan stopped the camera: start it again for the preview.
  if (_source)
  {
    QString error;
    _source->start(&error);
  }
}

void AutoMappingDialog::reject()
{
  if (_scan)
  {
    _cancel();
    return;
  }
  QDialog::reject();
}

void AutoMappingDialog::_onProgress(int done, int total)
{
  _progress->setMaximum(total);
  _progress->setValue(done);
}

void AutoMappingDialog::_onFinished()
{
  const QImage view = _scan->projectorView();
  _scan->deleteLater();
  _scan = nullptr;
  _mainWindow->endAutoMappingOutput();
  _setRunning(false);

  _mainWindow->setAutoMappingImage(Correspondence::withCoverage(view, UNREAD_COLOR));
  const int readPercent = qRound(Correspondence::readShare(view) * PERCENT);
  _status->setText(tr("Done: the camera saw %1 % of the output. The scene seen from the projector is under the shapes "
                      "of the output editor; in red, what the camera did not see. Tools > Show Auto-Mapping Image "
                      "hides it, Tools > Clear Auto-Mapping Image forgets it.").arg(readPercent));
}

void AutoMappingDialog::_onFailed(const QString& message)
{
  _scan->deleteLater();
  _scan = nullptr;
  _mainWindow->endAutoMappingOutput();
  _setRunning(false);
  _progress->reset();
  _status->setText(message);
  if (_source)
  {
    QString error;
    _source->start(&error);
  }
}

void AutoMappingDialog::_setRunning(bool running)
{
  _cameraBox->setEnabled(!running && !simulation);
  _screenBox->setEnabled(!running);
  _skipFineStripes->setEnabled(!running);
  _startButton->setEnabled(!running && _source);
  _closeButton->setText(running ? tr("Cancel") : tr("Close"));
}

}
