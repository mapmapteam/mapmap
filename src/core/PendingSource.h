/*
 * PendingSource.h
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

#ifndef PENDINGSOURCE_H_
#define PENDINGSOURCE_H_

#include <QImage>
#include <QJsonObject>

#include "Source.h"

namespace mmp {

/**
 * A source of a type that this version of MapMap cannot open, such as a Syphon source
 * opened on GNU/Linux, or a shader that is not installed.
 *
 * It is not an error of the project: the source keeps everything that was read, its
 * layers keep it, and it shows an image that says it is missing. It is written back as
 * it was read, with its type, so that MapMap opens it again where its type is known.
 * Only the settings that every source has (name, opacity, locked) can be changed.
 */
class PendingSource : public Texture
{
  Q_OBJECT

public:
  /// Size of the "missing" image when the source does not give its own, in pixels.
  static const int DEFAULT_WIDTH = 640;
  static const int DEFAULT_HEIGHT = 480;

  /// Makes a pending source from a source as a project file gives it.
  explicit PendingSource(const QJsonObject& saved, uid id = NULL_UID);

  /// Returns the type the source has in the project file.
  QString typeName() const override { return _typeName; }

  /// Reads the settings that every source has; the rest is kept as read.
  void read(const QJsonObject& obj) override;

  /// Writes the source as it was read, with the settings that were changed since.
  void write(QJsonObject& obj) override;

  int getWidth() const override { return _image.width(); }
  int getHeight() const override { return _image.height(); }
  const uchar* getBits() override;
  bool bitsHaveChanged() const override { return bitsChanged; }
  QIcon getIcon() const override;

private:
  /// Draws the image that says the source is missing.
  void _drawMissingImage(int width, int height);

  QString _typeName;
  QJsonObject _saved;
  QImage _image;
};

} // namespace mmp

#endif /* PENDINGSOURCE_H_ */
