/*
 * Correspondence.cpp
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

#include "Correspondence.h"

#include <QtMath>

namespace mmp {

namespace {

// The x of a point of the camera that is not read.
const qreal NOT_READ = -1;

// A hole is filled when at least this many of its eight neighbours are read:
// one or two would make the edges of what was read grow outwards.
const int MINIMUM_NEIGHBOURS_TO_FILL = 3;

// The alpha of a pixel that was read, and of one that was not.
const int OPAQUE = 255;
const int TRANSPARENT = 0;

}

Correspondence::Correspondence(const QSize& cameraSize, const QSize& outputSize)
  : _cameraSize(cameraSize),
    _outputSize(outputSize),
    _points(cameraSize.width() * cameraSize.height(), QPointF(NOT_READ, NOT_READ))
{
}

void Correspondence::set(int x, int y, const QPointF& outputPoint)
{
  if (x < 0 || y < 0 || x >= _cameraSize.width() || y >= _cameraSize.height())
    return;
  _points[_index(x, y)] = outputPoint;
}

bool Correspondence::isRead(int x, int y) const
{
  if (x < 0 || y < 0 || x >= _cameraSize.width() || y >= _cameraSize.height())
    return false;
  return _points.at(_index(x, y)).x() >= 0;
}

QPointF Correspondence::outputPoint(int x, int y) const
{
  return isRead(x, y) ? _points.at(_index(x, y)) : QPointF(NOT_READ, NOT_READ);
}

int Correspondence::readCount() const
{
  int count = 0;
  for (const QPointF& point : _points)
    if (point.x() >= 0)
      count++;
  return count;
}

QImage Correspondence::projectorView(const QImage& cameraImage, int holeFillPasses) const
{
  QImage result(_outputSize, QImage::Format_ARGB32);
  result.fill(Qt::transparent);
  if (isEmpty() || cameraImage.size() != _cameraSize || _outputSize.isEmpty())
    return result;

  const QImage camera = cameraImage.convertToFormat(QImage::Format_RGB32);
  const int width = _outputSize.width();
  const int height = _outputSize.height();
  const int pixelCount = width * height;

  // Add up the colours that land on each pixel of the output.
  QVector<int> red(pixelCount, 0), green(pixelCount, 0), blue(pixelCount, 0), count(pixelCount, 0);
  for (int y = 0; y < _cameraSize.height(); y++)
  {
    const QRgb* line = reinterpret_cast<const QRgb*>(camera.constScanLine(y));
    for (int x = 0; x < _cameraSize.width(); x++)
    {
      const QPointF& point = _points.at(_index(x, y));
      if (point.x() < 0)
        continue;
      const int u = qFloor(point.x());
      const int v = qFloor(point.y());
      if (u < 0 || v < 0 || u >= width || v >= height)
        continue;
      const int i = v * width + u;
      red[i] += qRed(line[x]);
      green[i] += qGreen(line[x]);
      blue[i] += qBlue(line[x]);
      count[i]++;
    }
  }

  // Each pixel takes the mean of what landed on it.
  QVector<QRgb> colors(pixelCount, 0);
  QVector<bool> read(pixelCount, false);
  for (int i = 0; i < pixelCount; i++)
  {
    if (count.at(i) == 0)
      continue;
    colors[i] = qRgb(red.at(i) / count.at(i), green.at(i) / count.at(i), blue.at(i) / count.at(i));
    read[i] = true;
  }

  // Fill the small holes from their neighbours, from what was read before each pass only.
  for (int pass = 0; pass < holeFillPasses; pass++)
  {
    QVector<bool> nextRead = read;
    QVector<QRgb> nextColors = colors;
    bool changed = false;
    for (int v = 0; v < height; v++)
    {
      for (int u = 0; u < width; u++)
      {
        const int i = v * width + u;
        if (read.at(i))
          continue;
        int r = 0, g = 0, b = 0, n = 0;
        for (int dv = -1; dv <= 1; dv++)
        {
          for (int du = -1; du <= 1; du++)
          {
            const int nu = u + du;
            const int nv = v + dv;
            if ((du == 0 && dv == 0) || nu < 0 || nv < 0 || nu >= width || nv >= height)
              continue;
            const int j = nv * width + nu;
            if (!read.at(j))
              continue;
            r += qRed(colors.at(j));
            g += qGreen(colors.at(j));
            b += qBlue(colors.at(j));
            n++;
          }
        }
        if (n < MINIMUM_NEIGHBOURS_TO_FILL)
          continue;
        nextColors[i] = qRgb(r / n, g / n, b / n);
        nextRead[i] = true;
        changed = true;
      }
    }
    read = nextRead;
    colors = nextColors;
    if (!changed)
      break;
  }

  for (int v = 0; v < height; v++)
  {
    QRgb* line = reinterpret_cast<QRgb*>(result.scanLine(v));
    for (int u = 0; u < width; u++)
    {
      const int i = v * width + u;
      if (read.at(i))
        line[u] = (colors.at(i) & RGB_MASK) | (uint(OPAQUE) << 24);
    }
  }
  return result;
}

qreal Correspondence::readShare(const QImage& projectorView)
{
  if (projectorView.isNull())
    return 0;
  const QImage image = projectorView.convertToFormat(QImage::Format_ARGB32);
  qint64 read = 0;
  for (int y = 0; y < image.height(); y++)
  {
    const QRgb* line = reinterpret_cast<const QRgb*>(image.constScanLine(y));
    for (int x = 0; x < image.width(); x++)
      if (qAlpha(line[x]) != TRANSPARENT)
        read++;
  }
  return qreal(read) / (qreal(image.width()) * image.height());
}

QImage Correspondence::withCoverage(const QImage& projectorView, const QColor& unreadColor)
{
  QImage result = projectorView.convertToFormat(QImage::Format_ARGB32);
  // Unpremultiplied ARGB: the colour and its alpha are written as they are.
  const QRgb unread = unreadColor.rgba();
  for (int y = 0; y < result.height(); y++)
  {
    QRgb* line = reinterpret_cast<QRgb*>(result.scanLine(y));
    for (int x = 0; x < result.width(); x++)
      if (qAlpha(line[x]) == TRANSPARENT)
        line[x] = unread;
  }
  return result;
}

}
