/*
 * SyntheticScene.cpp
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

#include "SyntheticScene.h"

#include <QtMath>

namespace mmp {

namespace {

// Each point of the camera is the mean of SAMPLES_PER_SIDE × SAMPLES_PER_SIDE samples.
const int SAMPLES_PER_SIDE = 2;

// What a camera sees in a dark room, in levels from 0 to 255 for a white face.
const qreal DEFAULT_AMBIENT_LIGHT = 25;
const qreal DEFAULT_PROJECTOR_LIGHT = 200;
const qreal DEFAULT_NOISE = 2;
const quint32 DEFAULT_SEED = 1;

// What surrounds the faces: a dark wall, out of the projection.
const qreal SURROUNDING_REFLECTANCE = 0.3;

const qreal MAXIMUM_LEVEL = 255;

// A sum of this many uniform draws, centred, is close to a normal draw.
const int UNIFORM_DRAWS_PER_NORMAL = 4;
// The standard deviation of that sum, for draws between -0.5 and 0.5.
const qreal SUM_STANDARD_DEVIATION = 0.57735; // sqrt(4 / 12)

/// A small generator of pseudo-random numbers, the same on every system.
class Random
{
public:
  explicit Random(quint64 seed) : _state(seed ? seed : 1) {}

  /// Returns a number between -0.5 and 0.5.
  qreal uniform()
  {
    // xorshift64*
    _state ^= _state >> 12;
    _state ^= _state << 25;
    _state ^= _state >> 27;
    const quint64 value = _state * 2685821657736338717ULL;
    return qreal(value >> 11) / qreal(1ULL << 53) - 0.5;
  }

  /// Returns a number drawn from a normal law of standard deviation 1, roughly.
  qreal normal()
  {
    qreal sum = 0;
    for (int i = 0; i < UNIFORM_DRAWS_PER_NORMAL; i++)
      sum += uniform();
    return sum / SUM_STANDARD_DEVIATION;
  }

private:
  quint64 _state;
};

// Points given as fractions of a size.
QPolygonF quad(const QSizeF& size, const QPointF& a, const QPointF& b, const QPointF& c, const QPointF& d)
{
  const auto scaled = [&size](const QPointF& p) { return QPointF(p.x() * size.width(), p.y() * size.height()); };
  return QPolygonF() << scaled(a) << scaled(b) << scaled(c) << scaled(d);
}

}

SyntheticScene::SyntheticScene(const QSize& cameraSize, const QSize& outputSize)
  : _cameraSize(cameraSize),
    _outputSize(outputSize),
    _ambientLight(DEFAULT_AMBIENT_LIGHT),
    _projectorLight(DEFAULT_PROJECTOR_LIGHT),
    _noise(DEFAULT_NOISE),
    _seed(DEFAULT_SEED)
{
}

void SyntheticScene::addFace(const Face& face)
{
  QTransform cameraToOutput;
  if (!QTransform::quadToQuad(face.cameraQuad, face.outputQuad, cameraToOutput))
    return;
  _faces.append(face);
  _cameraToOutput.append(cameraToOutput);
  _samples.clear();
}

SyntheticScene SyntheticScene::blocksOnTable(const QSize& cameraSize, const QSize& outputSize)
{
  SyntheticScene scene(cameraSize, outputSize);
  const QSizeF camera(cameraSize);
  const QSizeF output(outputSize);

  // The table receives the whole output; the camera, beside the projector, sees it as a trapezoid.
  Face table;
  table.outputQuad = quad(output, {0, 0}, {1, 0}, {1, 1}, {0, 1});
  table.cameraQuad = quad(camera, {0.18, 0.12}, {0.82, 0.12}, {0.95, 0.90}, {0.05, 0.90});
  table.color = QColor(210, 180, 140);
  table.reflectance = 0.9;
  scene.addFace(table);

  QTransform outputToTable;
  QTransform::quadToQuad(table.outputQuad, table.cameraQuad, outputToTable);

  // A face raised above the table: the camera sees it higher than the part of the table it hides.
  const auto raised = [&](const QPolygonF& outputQuad, qreal height, const QColor& color, qreal reflectance) {
    Face face;
    face.outputQuad = outputQuad;
    face.cameraQuad = outputToTable.map(outputQuad).translated(0, -height * camera.height());
    face.color = color;
    face.reflectance = reflectance;
    return face;
  };

  // Block A: its top, then its front, between the bottom edge of its top and the table.
  const QPolygonF topA = quad(output, {0.15, 0.25}, {0.35, 0.25}, {0.35, 0.45}, {0.15, 0.45});
  const Face faceTopA = raised(topA, 0.06, QColor(200, 120, 80), 0.8);
  Face frontA;
  frontA.outputQuad = quad(output, {0.15, 0.45}, {0.35, 0.45}, {0.35, 0.50}, {0.15, 0.50});
  frontA.cameraQuad = QPolygonF() << faceTopA.cameraQuad.at(3) << faceTopA.cameraQuad.at(2)
                                  << outputToTable.map(frontA.outputQuad.at(2))
                                  << outputToTable.map(frontA.outputQuad.at(3));
  frontA.color = QColor(180, 100, 70);
  frontA.reflectance = 0.7;
  scene.addFace(frontA);
  scene.addFace(faceTopA);

  // Block B, turned a little, and block C, lower.
  scene.addFace(raised(quad(output, {0.55, 0.20}, {0.80, 0.22}, {0.78, 0.40}, {0.53, 0.38}),
                       0.08, QColor(120, 170, 90), 0.8));
  scene.addFace(raised(quad(output, {0.40, 0.60}, {0.62, 0.60}, {0.62, 0.80}, {0.40, 0.80}),
                       0.04, QColor(230, 210, 120), 0.85));

  // A black object: the camera cannot read the stripes on it.
  scene.addFace(raised(quad(output, {0.75, 0.62}, {0.88, 0.62}, {0.88, 0.82}, {0.75, 0.82}),
                       0.03, QColor(20, 20, 20), 0.03));
  return scene;
}

int SyntheticScene::faceAt(const QPointF& cameraPoint) const
{
  for (int i = _faces.size() - 1; i >= 0; i--)
    if (_faces.at(i).cameraQuad.containsPoint(cameraPoint, Qt::OddEvenFill))
      return i;
  return -1;
}

bool SyntheticScene::outputPointAt(const QPointF& cameraPoint, QPointF* outputPoint) const
{
  const int face = faceAt(cameraPoint);
  if (face < 0)
    return false;
  const QPointF point = _cameraToOutput.at(face).map(cameraPoint);
  if (point.x() < 0 || point.y() < 0 || point.x() >= _outputSize.width() || point.y() >= _outputSize.height())
    return false;
  // The light of that point of the output stops on a face in front.
  for (int i = face + 1; i < _faces.size(); i++)
    if (_faces.at(i).outputQuad.containsPoint(point, Qt::OddEvenFill))
      return false;
  if (outputPoint)
    *outputPoint = point;
  return true;
}

void SyntheticScene::_prepareSamples() const
{
  if (!_samples.isEmpty())
    return;
  const int samplesPerPoint = SAMPLES_PER_SIDE * SAMPLES_PER_SIDE;
  _samples.resize(_cameraSize.width() * _cameraSize.height() * samplesPerPoint);
  int s = 0;
  for (int y = 0; y < _cameraSize.height(); y++)
  {
    for (int x = 0; x < _cameraSize.width(); x++)
    {
      for (int sy = 0; sy < SAMPLES_PER_SIDE; sy++)
      {
        for (int sx = 0; sx < SAMPLES_PER_SIDE; sx++, s++)
        {
          const QPointF point(x + (sx + 0.5) / SAMPLES_PER_SIDE, y + (sy + 0.5) / SAMPLES_PER_SIDE);
          Sample& sample = _samples[s];
          sample.face = faceAt(point);
          QPointF outputPoint;
          if (sample.face >= 0 && outputPointAt(point, &outputPoint))
            sample.outputIndex = qFloor(outputPoint.y()) * _outputSize.width() + qFloor(outputPoint.x());
        }
      }
    }
  }
}

QImage SyntheticScene::film(const QImage& projected, int frameNumber) const
{
  _prepareSamples();
  const QImage light = projected.convertToFormat(QImage::Format_Grayscale8)
                           .scaled(_outputSize, Qt::IgnoreAspectRatio, Qt::FastTransformation);
  QImage result(_cameraSize, QImage::Format_RGB32);
  Random random((quint64(_seed) << 32) ^ quint64(frameNumber + 1));
  const int samplesPerPoint = SAMPLES_PER_SIDE * SAMPLES_PER_SIDE;
  const int outputWidth = _outputSize.width();

  int s = 0;
  for (int y = 0; y < _cameraSize.height(); y++)
  {
    QRgb* line = reinterpret_cast<QRgb*>(result.scanLine(y));
    for (int x = 0; x < _cameraSize.width(); x++)
    {
      qreal red = 0, green = 0, blue = 0;
      for (int k = 0; k < samplesPerPoint; k++, s++)
      {
        const Sample& sample = _samples.at(s);
        qreal level;
        QColor color;
        if (sample.face < 0)
        {
          level = _ambientLight * SURROUNDING_REFLECTANCE;
          color = Qt::white;
        }
        else
        {
          const Face& face = _faces.at(sample.face);
          qreal projector = 0;
          if (sample.outputIndex >= 0)
          {
            const int u = sample.outputIndex % outputWidth;
            const int v = sample.outputIndex / outputWidth;
            projector = light.constScanLine(v)[u] / MAXIMUM_LEVEL;
          }
          level = (_ambientLight + _projectorLight * projector) * face.reflectance;
          color = face.color;
        }
        red += level * color.redF();
        green += level * color.greenF();
        blue += level * color.blueF();
      }
      const auto channel = [&](qreal sum) {
        return qBound(0, qRound(sum / samplesPerPoint + _noise * random.normal()), int(MAXIMUM_LEVEL));
      };
      line[x] = qRgb(channel(red), channel(green), channel(blue));
    }
  }
  return result;
}

}
