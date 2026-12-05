/*
 * AutoMappingDialog.cpp
 *
 * (c) 2026 Alexandre Quessy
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
#include "ContourSimplifier.h"
#include "Correspondence.h"
#include "FaceMatcher.h"
#include "MainWindow.h"
#include "SyntheticScene.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QElapsedTimer>
#include <QFormLayout>
#include <QGuiApplication>
#include <QLabel>
#include <QMediaDevices>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QScopeGuard>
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
  _createButton = buttons->addButton(tr("Create Shapes"), QDialogButtonBox::ActionRole);
  _createToolTip = tr("Make a layer of each face found, with a colour of its own");
  _updateCreateButton();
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
  connect(_createButton, &QPushButton::clicked, this, &AutoMappingDialog::_createShapes);
  connect(&_mainWindow->getMappingManager(), &MappingManager::performanceModeChanged,
          this, &AutoMappingDialog::_updateCreateButton);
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
  const Correspondence correspondence = _scan->correspondence();
  _scan->deleteLater();
  _scan = nullptr;
  _mainWindow->endAutoMappingOutput();
  _setRunning(false);

  _mainWindow->setAutoMappingImage(Correspondence::withCoverage(view, UNREAD_COLOR));

  // A second or so, once the output is back.
  {
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const auto restore = qScopeGuard([] { QApplication::restoreOverrideCursor(); });
    _faces = FaceFinder::find(correspondence);
  }
  _showFaces(true);

  const int quads = FaceFinder::quadCount(_faces);
  const int readPercent = qRound(Correspondence::readShare(view) * PERCENT);
  _status->setText(tr("Done: %1, %2. The camera saw %3 % of the output: the scene seen from the projector is under "
                      "the shapes of the output editor; in red, what the camera did not see. "
                      "Tools > Show Auto-Mapping Image hides it with the outlines.")
                       .arg(tr("%n face(s) found", nullptr, quads))
                       .arg(tr("%n outline(s) to place by hand", nullptr, int(_faces.size()) - quads))
                       .arg(readPercent));

  const bool update = !_mainWindow->autoMappingLayers().isEmpty();
  _createButton->setText(update ? tr("Update Shapes") : tr("Create Shapes"));
  _createToolTip = update ? tr("Move the layers of the previous scan onto their faces, "
                               "and make a layer of each new face")
                          : tr("Make a layer of each face found, with a colour of its own");
  _shapesToCreate = quads > 0 || update;
  _updateCreateButton();
  if (_createButton->isEnabled())
    _createButton->setDefault(true);
}

AutoMappingDialog::Plan AutoMappingDialog::_plan() const
{
  Plan plan;
  QVector<QPolygonF> found;
  QVector<int> faceOfFound;
  for (int i = 0; i < _faces.size(); i++)
  {
    if (!_faces.at(i).fitsQuad)
      continue;
    found.append(ContourSimplifier::inset(_faces.at(i).quad, FACE_INSET));
    faceOfFound.append(i);
  }

  const QVector<uid> previousLayers = _mainWindow->autoMappingLayers();
  QVector<QPolygonF> previous;
  for (uid id : previousLayers)
    previous.append(_mainWindow->outputCorners(id));
  const FaceMatcher::Match match = FaceMatcher::match(previous, found);

  // A face found again keeps the number of its layer, if it is named after one; the new ones come after.
  plan.numbers.fill(0, _faces.size());
  int next = _mainWindow->highestFaceNumber() + 1;
  for (int f = 0; f < found.size(); f++)
  {
    const int p = match.previousOfFound.at(f);
    if (p >= 0)
    {
      const uid id = previousLayers.at(p);
      plan.change.moved.append(qMakePair(id, found.at(f)));
      Layer::ptr layer = _mainWindow->getMappingManager().getLayerById(id);
      plan.numbers[faceOfFound.at(f)] = layer ? MainWindow::faceNumber(layer->getName()) : 0;
    }
    else
    {
      plan.change.added.append(qMakePair(next, found.at(f)));
      plan.numbers[faceOfFound.at(f)] = next;
      next++;
    }
  }
  for (int p : match.lost)
    plan.change.removed.append(previousLayers.at(p));
  return plan;
}

void AutoMappingDialog::_showFaces(bool withQuads)
{
  const Plan plan = _plan();
  QVector<MapperGLCanvas::Outline> outlines;
  for (int i = 0; i < _faces.size(); i++)
  {
    const FaceFinder::Face& face = _faces.at(i);
    MapperGLCanvas::Outline outline;
    if (face.fitsQuad)
    {
      if (!withQuads)
        continue;
      outline.polygon = face.quad;
      if (plan.numbers.at(i) > 0)
        outline.label = QString::number(plan.numbers.at(i));
    }
    else
    {
      outline.polygon = face.outline;
      outline.dashed = true;
    }
    outlines.append(outline);
  }
  _mainWindow->setAutoMappingOutlines(outlines);
}

void AutoMappingDialog::_createShapes()
{
  Plan plan = _plan();
  const int moved = plan.change.moved.size();
  const int added = plan.change.added.size();
  const int lost = plan.change.removed.size();

  // Faces of an earlier scan: say what will happen to them, with the numbers, before.
  if (moved > 0 || lost > 0)
  {
    QStringList lines;
    if (moved > 0)
      lines << tr("%n layer(s) of the previous scan will follow their face: they keep their source and their effects, "
                  "only their corners move.", nullptr, moved);
    if (added > 0)
      lines << tr("%n new face(s) will be added.", nullptr, added);
    QPushButton* removeButton = nullptr;
    QPushButton* keepButton = nullptr;
    QMessageBox box(QMessageBox::Question, tr("Update Shapes"), QString(), QMessageBox::NoButton, this);
    if (lost > 0)
    {
      QStringList names;
      for (uid id : plan.change.removed)
      {
        Layer::ptr layer = _mainWindow->getMappingManager().getLayerById(id);
        if (layer)
          names << layer->getName();
      }
      lines << tr("%n layer(s) of the previous scan were not found again: %1.", nullptr, lost)
                   .arg(names.join(QStringLiteral(", ")));
      removeButton = box.addButton(tr("Update and Remove Them"), QMessageBox::AcceptRole);
      keepButton = box.addButton(tr("Update and Keep Them"), QMessageBox::AcceptRole);
    }
    else
      removeButton = box.addButton(tr("Update"), QMessageBox::AcceptRole);
    box.addButton(QMessageBox::Cancel);
    box.setDefaultButton(removeButton);
    box.setText(lines.join(QStringLiteral("\n\n")));
    box.exec();
    if (box.clickedButton() != removeButton && box.clickedButton() != keepButton)
      return;
    if (box.clickedButton() == keepButton)
      plan.change.removed.clear();
  }

  _mainWindow->applyAutoMapping(plan.change);

  // The quadrilaterals are layers now: only the outlines to place by hand are left.
  _showFaces(false);
  _shapesToCreate = false;
  _updateCreateButton();
  _closeButton->setDefault(true);

  QStringList done;
  if (moved > 0)
    done << tr("%n layer(s) moved", nullptr, moved);
  if (added > 0)
    done << tr("%n shape(s) created", nullptr, added);
  if (!plan.change.removed.isEmpty())
    done << tr("%n layer(s) removed", nullptr, int(plan.change.removed.size()));
  const int guides = int(_faces.size()) - FaceFinder::quadCount(_faces);
  if (guides > 0)
    done << tr("%n outline(s) to place by hand", nullptr, guides);
  _status->setText(tr("%1. Edit > Undo takes it all back at once.").arg(done.join(QStringLiteral(", "))));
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

void AutoMappingDialog::_updateCreateButton()
{
  const bool performance = _mainWindow->getMappingManager().isPerformanceMode();
  _createButton->setEnabled(_shapesToCreate && !performance);
  _createButton->setToolTip(performance ? tr("%1\nLocked in performance mode").arg(_createToolTip) : _createToolTip);
}

void AutoMappingDialog::_setRunning(bool running)
{
  _cameraBox->setEnabled(!running && !simulation);
  _screenBox->setEnabled(!running);
  _skipFineStripes->setEnabled(!running);
  _startButton->setEnabled(!running && _source);
  // A new scan finds new faces.
  if (running)
  {
    _shapesToCreate = false;
    _updateCreateButton();
  }
  _closeButton->setText(running ? tr("Cancel") : tr("Close"));
}

}
