/*
 * PlaneSegmenter.cpp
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

#include "PlaneSegmenter.h"

#include <QtMath>

#include <cmath>
#include <utility>

namespace mmp {

namespace {

const int UNKNOWNS = 8;
const double SINGULAR_PIVOT = 1e-12;
const double INFINITE_WEIGHT = 1e-12;

// The largest side of a cell: beyond, the faces would lose too much of their edges.
const int MAXIMUM_CELL_SIZE = 4;

// How many cells are drawn to score a transform: enough to compare two of them, cheap to count.
const int SCORED_CELLS = 4000;

// The four points of a draw are taken in a square around the first one, of this share of the output.
const qreal DRAW_RADIUS_SHARE = 0.03;
const int MINIMUM_DRAW_RADIUS = 3;
// How many times a nearby cell is looked for, before the draw is given up.
const int NEARBY_TRIES = 40;
// Three points of a draw closer to a line than this, as a share of the square of the radius, are refused.
const qreal MINIMUM_TRIANGLE_SHARE = 0.02;

// How many times a transform is fitted again on the face it found, before it is kept.
const int REFITS = 5;
// Fewer points than this left once the edges are left out: the whole face is used instead.
const int MINIMUM_FIT_CELLS = 16;

enum CellState : char { EMPTY = 0, FREE = 1, TAKEN = 2 };

/// A small generator of pseudo-random numbers, the same on every system (xorshift64*).
class Random
{
public:
  explicit Random(quint64 seed) : _state(seed ? seed : 1) {}

  /// Returns a number from 0 to @a bound - 1.
  int bounded(int bound)
  {
    _state ^= _state >> 12;
    _state ^= _state << 25;
    _state ^= _state >> 27;
    return int((_state * 2685821657736338717ULL >> 33) % quint64(bound));
  }

private:
  quint64 _state;
};

/// Solves a x = b for a matrix of UNKNOWNS × UNKNOWNS, by elimination with partial pivoting.
bool solve(double a[UNKNOWNS][UNKNOWNS], double b[UNKNOWNS], double x[UNKNOWNS])
{
  double scale = 0;
  for (int i = 0; i < UNKNOWNS; i++)
    for (int j = 0; j < UNKNOWNS; j++)
      scale = qMax(scale, std::fabs(a[i][j]));
  if (scale == 0)
    return false;

  for (int column = 0; column < UNKNOWNS; column++)
  {
    int pivot = column;
    for (int row = column + 1; row < UNKNOWNS; row++)
      if (std::fabs(a[row][column]) > std::fabs(a[pivot][column]))
        pivot = row;
    if (std::fabs(a[pivot][column]) < SINGULAR_PIVOT * scale)
      return false;
    if (pivot != column)
    {
      for (int j = 0; j < UNKNOWNS; j++)
        std::swap(a[pivot][j], a[column][j]);
      std::swap(b[pivot], b[column]);
    }
    for (int row = column + 1; row < UNKNOWNS; row++)
    {
      const double factor = a[row][column] / a[column][column];
      for (int j = column; j < UNKNOWNS; j++)
        a[row][j] -= factor * a[column][j];
      b[row] -= factor * b[column];
    }
  }
  for (int row = UNKNOWNS - 1; row >= 0; row--)
  {
    double sum = b[row];
    for (int j = row + 1; j < UNKNOWNS; j++)
      sum -= a[row][j] * x[j];
    x[row] = sum / a[row][row];
  }
  return true;
}

/// The shift and the scale that bring points around 0, at a mean distance of about 1.
struct Normalization {
  double x = 0, y = 0, scale = 1;

  explicit Normalization(const QVector<QPointF>& points)
  {
    for (const QPointF& p : points)
    {
      x += p.x();
      y += p.y();
    }
    x /= points.size();
    y /= points.size();
    double distance = 0;
    for (const QPointF& p : points)
      distance += std::hypot(p.x() - x, p.y() - y);
    distance /= points.size();
    scale = distance > 0 ? M_SQRT2 / distance : 1;
  }
};

/// Labels the 4-connected blocks of the cells where @a mask is set; returns the size of each label (label 0 is unused).
QVector<int> label(const QVector<char>& mask, int width, int height, QVector<int>* labels)
{
  labels->fill(0, mask.size());
  QVector<int> sizes(1, 0);
  QVector<int> queue;
  for (int start = 0; start < mask.size(); start++)
  {
    if (!mask.at(start) || labels->at(start))
      continue;
    const int current = sizes.size();
    int size = 0;
    queue.clear();
    queue.append(start);
    (*labels)[start] = current;
    for (int k = 0; k < queue.size(); k++)
    {
      const int index = queue.at(k);
      size++;
      const int x = index % width;
      const int y = index / width;
      const int neighbours[4] = { x > 0 ? index - 1 : -1, x < width - 1 ? index + 1 : -1,
                                  y > 0 ? index - width : -1, y < height - 1 ? index + width : -1 };
      for (int n : neighbours)
      {
        if (n >= 0 && mask.at(n) && !labels->at(n))
        {
          (*labels)[n] = current;
          queue.append(n);
        }
      }
    }
    sizes.append(size);
  }
  return sizes;
}

/// Removes from @a mask the cells that touch its outside, @a times times.
void erode(QVector<char>* mask, int width, int height, int times)
{
  for (int t = 0; t < times; t++)
  {
    const QVector<char> before = *mask;
    for (int y = 0; y < height; y++)
    {
      for (int x = 0; x < width; x++)
      {
        const int index = y * width + x;
        if (!before.at(index))
          continue;
        if (x == 0 || y == 0 || x == width - 1 || y == height - 1 || !before.at(index - 1) ||
            !before.at(index + 1) || !before.at(index - width) || !before.at(index + width))
          (*mask)[index] = 0;
      }
    }
  }
}

/// What the segmenter knows of each cell of the grid.
struct Grid {
  int cellSize = 1;
  int width = 0;
  int height = 0;
  QVector<QPointF> camera; // The mean point of the camera of each cell.
  QVector<QPointF> output; // The mean point of the output of each cell.
  QVector<char> state;

  bool follows(int index, const Homography& homography, qreal tolerance) const
  {
    QPointF mapped;
    if (!homography.map(camera.at(index), &mapped))
      return false;
    const QPointF error = mapped - output.at(index);
    return error.x() * error.x() + error.y() * error.y() < tolerance * tolerance;
  }

  /// Returns the free cells that follow @a homography.
  QVector<char> followers(const Homography& homography, qreal tolerance) const
  {
    QVector<char> mask(state.size(), 0);
    for (int i = 0; i < state.size(); i++)
      mask[i] = (state.at(i) == FREE && follows(i, homography, tolerance)) ? 1 : 0;
    return mask;
  }

  /// Fits a transform on the cells of @a mask; false when they do not define one.
  bool fit(const QVector<char>& mask, Homography* result) const
  {
    QVector<QPointF> from;
    QVector<QPointF> to;
    for (int i = 0; i < mask.size(); i++)
    {
      if (mask.at(i))
      {
        from.append(camera.at(i));
        to.append(output.at(i));
      }
    }
    return Homography::fit(from, to, result);
  }
};

/// Returns the block of @a mask that shares the most cells with @a previous, or an empty mask.
QVector<char> blockOver(const QVector<char>& mask, const QVector<char>& previous, int width, int height, int* count)
{
  QVector<int> labels;
  const QVector<int> sizes = label(mask, width, height, &labels);
  QVector<int> overlap(sizes.size(), 0);
  for (int i = 0; i < labels.size(); i++)
    if (labels.at(i) && previous.at(i))
      overlap[labels.at(i)]++;
  int best = 0;
  for (int l = 1; l < sizes.size(); l++)
    if (overlap.at(l) > overlap.at(best) || (overlap.at(l) == overlap.at(best) && best && sizes.at(l) > sizes.at(best)))
      best = l;
  QVector<char> block(mask.size(), 0);
  *count = 0;
  if (best == 0)
    return block;
  for (int i = 0; i < labels.size(); i++)
  {
    if (labels.at(i) == best)
    {
      block[i] = 1;
      (*count)++;
    }
  }
  return block;
}

/// Returns the largest block of @a mask.
QVector<char> largestBlock(const QVector<char>& mask, int width, int height, int* count)
{
  QVector<int> labels;
  const QVector<int> sizes = label(mask, width, height, &labels);
  int best = 0;
  for (int l = 1; l < sizes.size(); l++)
    if (best == 0 || sizes.at(l) > sizes.at(best))
      best = l;
  QVector<char> block(mask.size(), 0);
  *count = best ? sizes.at(best) : 0;
  for (int i = 0; best && i < labels.size(); i++)
    block[i] = labels.at(i) == best ? 1 : 0;
  return block;
}

qreal triangleArea(const QPointF& a, const QPointF& b, const QPointF& c)
{
  return std::fabs((b.x() - a.x()) * (c.y() - a.y()) - (c.x() - a.x()) * (b.y() - a.y())) / 2;
}

}

Homography::Homography()
  : m{ 1, 0, 0, 0, 1, 0, 0, 0, 1 }
{
}

bool Homography::map(const QPointF& point, QPointF* mapped) const
{
  const double w = m[6] * point.x() + m[7] * point.y() + m[8];
  if (std::fabs(w) < INFINITE_WEIGHT)
    return false;
  *mapped = QPointF((m[0] * point.x() + m[1] * point.y() + m[2]) / w,
                    (m[3] * point.x() + m[4] * point.y() + m[5]) / w);
  return true;
}

bool Homography::fit(const QVector<QPointF>& from, const QVector<QPointF>& to, Homography* result)
{
  if (from.size() < 4 || from.size() != to.size())
    return false;

  // Worked on points brought around 0, for precision.
  const Normalization nFrom(from);
  const Normalization nTo(to);

  double a[UNKNOWNS][UNKNOWNS] = {};
  double b[UNKNOWNS] = {};
  for (int i = 0; i < from.size(); i++)
  {
    const double x = (from.at(i).x() - nFrom.x) * nFrom.scale;
    const double y = (from.at(i).y() - nFrom.y) * nFrom.scale;
    const double u = (to.at(i).x() - nTo.x) * nTo.scale;
    const double v = (to.at(i).y() - nTo.y) * nTo.scale;
    // u (h6 x + h7 y + 1) = h0 x + h1 y + h2, and the same for v.
    const double rowU[UNKNOWNS] = { x, y, 1, 0, 0, 0, -x * u, -y * u };
    const double rowV[UNKNOWNS] = { 0, 0, 0, x, y, 1, -x * v, -y * v };
    for (int r = 0; r < UNKNOWNS; r++)
    {
      for (int c = 0; c < UNKNOWNS; c++)
        a[r][c] += rowU[r] * rowU[c] + rowV[r] * rowV[c];
      b[r] += rowU[r] * u + rowV[r] * v;
    }
  }
  double h[UNKNOWNS];
  if (!solve(a, b, h))
    return false;

  // Back to pixels: H = inverse(T_to) × Hn × T_from.
  const double n[9] = { h[0], h[1], h[2], h[3], h[4], h[5], h[6], h[7], 1 };
  const double tFrom[9] = { nFrom.scale, 0, -nFrom.scale * nFrom.x, 0, nFrom.scale, -nFrom.scale * nFrom.y, 0, 0, 1 };
  const double toInverse[9] = { 1 / nTo.scale, 0, nTo.x, 0, 1 / nTo.scale, nTo.y, 0, 0, 1 };
  double product[9] = {};
  for (int r = 0; r < 3; r++)
    for (int c = 0; c < 3; c++)
      for (int k = 0; k < 3; k++)
        product[r * 3 + c] += n[r * 3 + k] * tFrom[k * 3 + c];
  Homography homography;
  for (int r = 0; r < 3; r++)
  {
    for (int c = 0; c < 3; c++)
    {
      double sum = 0;
      for (int k = 0; k < 3; k++)
        sum += toInverse[r * 3 + k] * product[k * 3 + c];
      homography.m[r * 3 + c] = sum;
    }
  }
  if (std::fabs(homography.m[8]) < INFINITE_WEIGHT)
    return false;
  const double last = homography.m[8];
  for (double& term : homography.m)
    term /= last;
  *result = homography;
  return true;
}

int PlaneSegmenter::cellSizeFor(const Correspondence& correspondence)
{
  const int read = correspondence.readCount();
  if (read <= 0)
    return 1;
  const qreal outputArea = qreal(correspondence.outputSize().width()) * correspondence.outputSize().height();
  return qBound(1, qCeil(std::sqrt(outputArea / read)), MAXIMUM_CELL_SIZE);
}

QVector<PlaneRegion> PlaneSegmenter::segment(const Correspondence& correspondence, const Options& options)
{
  QVector<PlaneRegion> regions;
  if (correspondence.isEmpty())
    return regions;

  // Every point read goes to the cell of the output it lands in; each cell keeps their mean.
  Grid grid;
  grid.cellSize = cellSizeFor(correspondence);
  const QSize outputSize = correspondence.outputSize();
  grid.width = (outputSize.width() + grid.cellSize - 1) / grid.cellSize;
  grid.height = (outputSize.height() + grid.cellSize - 1) / grid.cellSize;
  const int cellCount = grid.width * grid.height;
  grid.camera.fill(QPointF(), cellCount);
  grid.output.fill(QPointF(), cellCount);
  grid.state.fill(EMPTY, cellCount);
  QVector<int> pointsPerCell(cellCount, 0);
  const QSize cameraSize = correspondence.cameraSize();
  for (int y = 0; y < cameraSize.height(); y++)
  {
    for (int x = 0; x < cameraSize.width(); x++)
    {
      if (!correspondence.isRead(x, y))
        continue;
      const QPointF point = correspondence.outputPoint(x, y);
      const int cx = qBound(0, qFloor(point.x() / grid.cellSize), grid.width - 1);
      const int cy = qBound(0, qFloor(point.y() / grid.cellSize), grid.height - 1);
      const int index = cy * grid.width + cx;
      grid.camera[index] += QPointF(x, y);
      grid.output[index] += point;
      pointsPerCell[index]++;
    }
  }
  int freeCount = 0;
  for (int i = 0; i < cellCount; i++)
  {
    if (pointsPerCell.at(i) > 0)
    {
      grid.camera[i] /= pointsPerCell.at(i);
      grid.output[i] /= pointsPerCell.at(i);
      grid.state[i] = FREE;
      freeCount++;
    }
  }

  const qreal cellArea = qreal(grid.cellSize) * grid.cellSize;
  const int minimumCells = qMax(4, qCeil(options.minimumAreaShare * outputSize.width() * outputSize.height() / cellArea));
  const int radius = qMax(MINIMUM_DRAW_RADIUS, qRound(DRAW_RADIUS_SHARE * qMax(grid.width, grid.height)));
  const qreal minimumTriangle = MINIMUM_TRIANGLE_SHARE * radius * radius * cellArea;
  const int fitErosion = qCeil(options.fitMargin / grid.cellSize);
  Random random(options.seed);

  while (freeCount >= minimumCells && regions.size() < options.maximumFaces)
  {
    QVector<int> freeCells;
    freeCells.reserve(freeCount);
    for (int i = 0; i < cellCount; i++)
      if (grid.state.at(i) == FREE)
        freeCells.append(i);

    QVector<int> scored;
    const int scoredCount = qMin(SCORED_CELLS, freeCells.size());
    for (int i = 0; i < scoredCount; i++)
      scored.append(freeCells.at(random.bounded(freeCells.size())));

    // Draws of four nearby cells; the transform followed by the most scored cells wins.
    Homography best;
    int bestScore = -1;
    for (int draw = 0; draw < options.draws; draw++)
    {
      const int first = freeCells.at(random.bounded(freeCells.size()));
      int picked[4] = { first, -1, -1, -1 };
      int count = 1;
      const int fx = first % grid.width;
      const int fy = first / grid.width;
      for (int t = 0; t < NEARBY_TRIES && count < 4; t++)
      {
        const int x = fx + random.bounded(2 * radius + 1) - radius;
        const int y = fy + random.bounded(2 * radius + 1) - radius;
        if (x < 0 || y < 0 || x >= grid.width || y >= grid.height)
          continue;
        const int index = y * grid.width + x;
        if (grid.state.at(index) != FREE)
          continue;
        bool known = false;
        for (int k = 0; k < count; k++)
          known = known || picked[k] == index;
        if (!known)
          picked[count++] = index;
      }
      if (count < 4)
        continue;

      QVector<QPointF> from;
      QVector<QPointF> to;
      for (int index : picked)
      {
        from.append(grid.camera.at(index));
        to.append(grid.output.at(index));
      }
      bool flat = false;
      for (int skip = 0; skip < 4 && !flat; skip++)
      {
        QVector<QPointF> three;
        for (int k = 0; k < 4; k++)
          if (k != skip)
            three.append(to.at(k));
        flat = triangleArea(three.at(0), three.at(1), three.at(2)) < minimumTriangle;
      }
      Homography homography;
      if (flat || !Homography::fit(from, to, &homography))
        continue;

      int score = 0;
      for (int index : scored)
        if (grid.follows(index, homography, options.tolerance))
          score++;
      if (score > bestScore)
      {
        bestScore = score;
        best = homography;
      }
    }
    if (bestScore <= 0)
      break;

    // The largest block that follows it, then fitted again on its inner part, until the block stops changing.
    int blockCells = 0;
    QVector<char> block = largestBlock(grid.followers(best, options.tolerance), grid.width, grid.height, &blockCells);
    for (int refit = 0; refit < REFITS && blockCells > 0; refit++)
    {
      QVector<char> inner = block;
      erode(&inner, grid.width, grid.height, fitErosion);
      int innerCells = 0;
      for (char c : inner)
        innerCells += c;
      Homography fitted;
      if (!grid.fit(innerCells >= MINIMUM_FIT_CELLS ? inner : block, &fitted))
        break;
      int newCells = 0;
      const QVector<char> newBlock = blockOver(grid.followers(fitted, options.tolerance), block,
                                               grid.width, grid.height, &newCells);
      const bool same = newBlock == block;
      if (newCells == 0)
        break;
      block = newBlock;
      blockCells = newCells;
      if (same)
        break;
    }
    if (blockCells < minimumCells)
      break;

    PlaneRegion region;
    region.cellSize = grid.cellSize;
    region.gridSize = QSize(grid.width, grid.height);
    region.cells.fill(false, cellCount);
    for (int i = 0; i < cellCount; i++)
    {
      if (block.at(i))
      {
        region.cells[i] = true;
        grid.state[i] = TAKEN;
      }
    }
    region.cellCount = blockCells;
    freeCount -= blockCells;
    regions.append(region);
  }
  return regions;
}

}
