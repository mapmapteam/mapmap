/*
 * GrayCodePattern.cpp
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

#include "GrayCodePattern.h"

#include <QtGlobal>
#include <cstring>

namespace mmp {

namespace {

// The first two images: white, then black.
const int REFERENCE_IMAGES = 2;

// Each bit gives two images: the stripes and their inverse.
const int IMAGES_PER_BIT = 2;

const uchar WHITE_LEVEL = 255;
const uchar BLACK_LEVEL = 0;

}

QString PatternStep::name() const
{
  switch (kind)
  {
  case White: return QStringLiteral("white");
  case Black: return QStringLiteral("black");
  case Stripes: break;
  }
  return QStringLiteral("%1-%2%3")
      .arg(direction == StripeDirection::Columns ? QStringLiteral("columns") : QStringLiteral("rows"))
      .arg(bit, 2, 10, QLatin1Char('0'))
      .arg(inverted ? QStringLiteral("-inverse") : QString());
}

GrayCodePattern::GrayCodePattern(const QSize& outputSize, int skippedFineBits)
  : _outputSize(outputSize.expandedTo(QSize(1, 1))),
    _columnBits(bitsFor(_outputSize.width())),
    _rowBits(bitsFor(_outputSize.height()))
{
  // At least one series of stripes in each direction.
  _skippedFineBits = qBound(0, skippedFineBits, qMin(_columnBits, _rowBits) - 1);
}

int GrayCodePattern::stepCount() const
{
  return REFERENCE_IMAGES + IMAGES_PER_BIT * (_usedColumnBits() + _usedRowBits());
}

PatternStep GrayCodePattern::step(int index) const
{
  PatternStep result;
  if (index <= 0)
    return result;
  if (index == 1)
  {
    result.kind = PatternStep::Black;
    return result;
  }

  int stripeIndex = qMin(index, stepCount() - 1) - REFERENCE_IMAGES;
  result.kind = PatternStep::Stripes;
  result.inverted = (stripeIndex % IMAGES_PER_BIT) != 0;
  int bitIndex = stripeIndex / IMAGES_PER_BIT;
  if (bitIndex < _usedColumnBits())
  {
    result.direction = StripeDirection::Columns;
    result.bit = _columnBits - 1 - bitIndex;
  }
  else
  {
    bitIndex -= _usedColumnBits();
    result.direction = StripeDirection::Rows;
    result.bit = _rowBits - 1 - bitIndex;
  }
  return result;
}

QImage GrayCodePattern::image(int index) const
{
  QImage result(_outputSize, QImage::Format_Grayscale8);
  const PatternStep what = step(index);
  if (what.kind != PatternStep::Stripes)
  {
    result.fill(what.kind == PatternStep::White ? Qt::white : Qt::black);
    return result;
  }

  const uchar on = what.inverted ? BLACK_LEVEL : WHITE_LEVEL;
  const uchar off = what.inverted ? WHITE_LEVEL : BLACK_LEVEL;
  if (what.direction == StripeDirection::Columns)
  {
    // Every line is the same: compute the first one, then copy it.
    uchar* first = result.scanLine(0);
    for (int x = 0; x < _outputSize.width(); x++)
      first[x] = isWhite(x, what.bit) ? on : off;
    for (int y = 1; y < _outputSize.height(); y++)
      std::memcpy(result.scanLine(y), first, size_t(_outputSize.width()));
  }
  else
  {
    for (int y = 0; y < _outputSize.height(); y++)
      std::memset(result.scanLine(y), isWhite(y, what.bit) ? on : off, size_t(_outputSize.width()));
  }
  return result;
}

int GrayCodePattern::bitsFor(int length)
{
  int bits = 1;
  while ((1 << bits) < length)
    bits++;
  return bits;
}

quint32 GrayCodePattern::toGray(quint32 value)
{
  return value ^ (value >> 1);
}

quint32 GrayCodePattern::fromGray(quint32 gray)
{
  quint32 value = gray;
  for (quint32 shift = gray >> 1; shift != 0; shift >>= 1)
    value ^= shift;
  return value;
}

}
