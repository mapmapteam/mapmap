/*
 * GrayCodeDecoder.cpp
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

#include "GrayCodeDecoder.h"

#include <QtGlobal>

namespace mmp {

namespace {

// The middle of a pixel, or of a group of pixels, from its first edge.
const qreal HALF = 0.5;

}

GrayCodeDecoder::GrayCodeDecoder(const GrayCodePattern& pattern)
  : _pattern(pattern)
{
}

QVector<uchar> GrayCodeDecoder::_grayLevels(const QImage& image)
{
  const QImage gray = image.convertToFormat(QImage::Format_Grayscale8);
  QVector<uchar> levels(gray.width() * gray.height());
  for (int y = 0; y < gray.height(); y++)
  {
    const uchar* line = gray.constScanLine(y);
    std::copy(line, line + gray.width(), levels.begin() + y * gray.width());
  }
  return levels;
}

bool GrayCodeDecoder::addImage(int stepIndex, const QImage& image)
{
  if (stepIndex != _nextStep || isComplete() || image.isNull())
    return false;
  if (stepIndex == 0)
    _cameraSize = image.size();
  else if (image.size() != _cameraSize)
    return false;

  const PatternStep step = _pattern.step(stepIndex);
  const int pointCount = _cameraSize.width() * _cameraSize.height();
  switch (step.kind)
  {
  case PatternStep::White:
    _whiteImage = image.convertToFormat(QImage::Format_RGB32);
    _white = _grayLevels(image);
    break;

  case PatternStep::Black:
  {
    const QVector<uchar> black = _grayLevels(image);
    _lit = QVector<bool>(pointCount, false);
    for (int i = 0; i < pointCount; i++)
      _lit[i] = int(_white.at(i)) - int(black.at(i)) >= _minimumLightContrast;
    _columnCodes = QVector<quint32>(pointCount, 0);
    _rowCodes = QVector<quint32>(pointCount, 0);
    _undecided = QVector<bool>(pointCount, false);
    break;
  }

  case PatternStep::Stripes:
    if (!step.inverted)
    {
      _stripes = _grayLevels(image);
      break;
    }
    {
      const QVector<uchar> inverse = _grayLevels(image);
      QVector<quint32>& codes = (step.direction == StripeDirection::Columns) ? _columnCodes : _rowCodes;
      const int shift = step.bit - _pattern.skippedFineBits();
      for (int i = 0; i < pointCount; i++)
      {
        if (!_lit.at(i))
          continue;
        const int difference = int(_stripes.at(i)) - int(inverse.at(i));
        if (qAbs(difference) < _minimumBitContrast)
          _undecided[i] = true;
        else if (difference > 0)
          codes[i] |= (1u << shift);
      }
      _stripes.clear();
    }
    break;
  }

  _nextStep++;
  return true;
}

qreal GrayCodeDecoder::litShare() const
{
  if (_lit.isEmpty())
    return 0;
  int lit = 0;
  for (bool isLit : _lit)
    if (isLit)
      lit++;
  return qreal(lit) / _lit.size();
}

Correspondence GrayCodeDecoder::result() const
{
  if (!isComplete())
    return Correspondence();

  const QSize outputSize = _pattern.outputSize();
  Correspondence result(_cameraSize, outputSize);
  // With skipped bits, a code names a group of 2^skipped pixels: take its middle.
  const qreal groupSize = qreal(1 << _pattern.skippedFineBits());
  for (int y = 0; y < _cameraSize.height(); y++)
  {
    for (int x = 0; x < _cameraSize.width(); x++)
    {
      const int i = y * _cameraSize.width() + x;
      if (!_lit.at(i) || _undecided.at(i))
        continue;
      const qreal u = (GrayCodePattern::fromGray(_columnCodes.at(i)) + HALF) * groupSize;
      const qreal v = (GrayCodePattern::fromGray(_rowCodes.at(i)) + HALF) * groupSize;
      // Codes past the edge of the output are never projected: noise.
      if (u >= outputSize.width() + groupSize / 2 || v >= outputSize.height() + groupSize / 2)
        continue;
      result.set(x, y, QPointF(qMin(u, qreal(outputSize.width()) - HALF),
                               qMin(v, qreal(outputSize.height()) - HALF)));
    }
  }
  return result;
}

}
