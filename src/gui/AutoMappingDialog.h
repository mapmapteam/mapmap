/*
 * AutoMappingDialog.h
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

#ifndef AUTO_MAPPING_DIALOG_H_
#define AUTO_MAPPING_DIALOG_H_

#include <QDialog>
#include <QImage>
#include <QPointer>

class QCheckBox;
class QComboBox;
class QLabel;
class QProgressBar;
class QPushButton;

namespace mmp {

class AutoMapFrameSource;
class AutoMapScan;
class MainWindow;

/**
 * The window of the automatic mapping (Tools > Auto-Mapping…).
 *
 * One chooses the camera and the screen of the projector, sees what the
 * camera films, and starts the scan. During the scan, the output covers the
 * screen of the projector and shows a countdown, then the stripes; afterwards
 * it is shown as before. The scene seen from the projector then appears under
 * the shapes of the output editor.
 */
class AutoMappingDialog : public QDialog
{
  Q_OBJECT

public:
  explicit AutoMappingDialog(MainWindow* mainWindow);
  ~AutoMappingDialog() override;

  /// Uses a computed scene instead of a camera (--auto-mapping-simulation).
  static void setSimulation(bool simulation);

  /// Returns true when a computed scene is used instead of a camera.
  static bool isSimulation();

  /// Writes the images of the camera kept during a scan to @a folder (--auto-mapping-save-images); empty: nowhere.
  static void setImagesFolder(const QString& folder);

  /// Returns the folder where the images of the camera are written, or an empty text.
  static QString imagesFolder();

  /// How many of the finest series of stripes are skipped when asked to.
  static const int SKIPPED_FINE_BITS = 2;

public slots:
  /// Stops a scan that runs, then closes.
  void reject() override;

private:
  void _openCamera();
  void _closeCamera();
  void _onPreviewFrame(const QImage& frame);
  void _start();
  void _cancel();
  void _onProgress(int done, int total);
  void _onFinished();
  void _onFailed(const QString& message);
  void _setRunning(bool running);
  void _updateEstimate();
  QSize _outputSize() const;

  MainWindow* _mainWindow;
  QComboBox* _cameraBox;
  QComboBox* _screenBox;
  QLabel* _preview;
  QLabel* _reminder;
  QCheckBox* _skipFineStripes;
  QLabel* _estimate;
  QProgressBar* _progress;
  QLabel* _status;
  QPushButton* _startButton;
  QPushButton* _closeButton;

  QPointer<AutoMapFrameSource> _source;
  QPointer<AutoMapScan> _scan;
};

}

#endif /* AUTO_MAPPING_DIALOG_H_ */
