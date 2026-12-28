/*
 * TextCells.cpp
 *
 * (c) 2026 Sofian Audry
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

#include "TextCells.h"

#include <QPainter>
#include <QPainterPathStroker>
#include <QPolygonF>

#include <algorithm>
#include <cmath>

namespace mmp {

namespace {

/// Pixels kept around the letters of a cell, for their smoothed edge.
const int CELL_MARGIN = 1;

/// The sheet is made a little wider than the square that would hold every tile exactly:
/// tiles of different heights leave room unused.
const double SHEET_SLACK = 1.1;

/// Share of the largest sheet that the tiles may fill at the first try, and factor by which
/// they are made smaller at each try that does not fit.
const double SHEET_FILL = 0.9;
const double SHRINK_FACTOR = 0.9;

/// Smallest scale tried: below it, the letters are no longer letters.
const double MIN_SCALE = 1e-3;

/// Bytes of a pixel of the sheet (red, green, blue, opacity), and the place of the opacity.
const int BYTES_PER_PIXEL = 4;
const int ALPHA_BYTE = 3;

/// Returns the size of a cell in the sheet at a scale, in whole pixels.
QSize sheetSizeOf(const QRect& rect, double scale)
{
  return QSize(qMax(1, int(std::ceil(rect.width() * scale))),
               qMax(1, int(std::ceil(rect.height() * scale))));
}

} // namespace

QPainterPath TextCells::outlineOf(const QPainterPath& path, double thickness)
{
  // Each straight piece of the edges is stroked alone, with round ends, and the pieces are
  // filled together. Stroking the whole edge at once would leave a hole in the middle of the
  // holes of a, o or p as soon as the outline is wider than they are: there, the inner side of
  // the stroke turns over.
  QPainterPath pieces;
  const QList<QPolygonF> polygons = path.toSubpathPolygons();
  for (const QPolygonF& polygon : polygons)
    for (int i = 1; i < polygon.size(); i++)
    {
      pieces.moveTo(polygon.at(i - 1));
      pieces.lineTo(polygon.at(i));
    }
  QPainterPathStroker stroker;
  stroker.setWidth(thickness);
  stroker.setCapStyle(Qt::RoundCap);
  stroker.setJoinStyle(Qt::RoundJoin);
  // Each piece turns the same way: filled by winding, they add up.
  QPainterPath outline = stroker.createStroke(pieces);
  outline.setFillRule(Qt::WindingFill);
  return outline;
}

void TextCells::build(const QList<TextUnit>& units, const Look& look, int maxSide)
{
  _sheet = QImage();
  _tiles.clear();
  _centres.clear();
  _bounds = QRectF();
  _scale = 1.0;

  for (const TextUnit& unit : units)
    _centres << unit.path.boundingRect().center();

  // The cells: those of the outlines first, then those of the letters.
  QList<Cell> cells;
  auto addCell = [&cells](int unit, bool isOutline, const QPainterPath& path) {
    if (path.isEmpty())
      return;
    Cell cell;
    cell.unit = unit;
    cell.isOutline = isOutline;
    cell.path = path;
    cell.rect = path.boundingRect().toAlignedRect().adjusted(-CELL_MARGIN, -CELL_MARGIN, CELL_MARGIN, CELL_MARGIN);
    cells << cell;
  };
  if (look.outline > 0)
    for (int i = 0; i < units.size(); i++)
      if (!units.at(i).path.isEmpty())
        addCell(i, true, outlineOf(units.at(i).path, look.outline));
  if (look.fill)
    for (int i = 0; i < units.size(); i++)
      addCell(i, false, units.at(i).path);
  if (cells.isEmpty() || maxSide <= 2 * GUTTER)
    return;

  // The scale: 1 when every cell fits the largest sheet, less otherwise.
  double area = 0;
  for (const Cell& cell : std::as_const(cells))
    area += double(cell.rect.width() + 2 * GUTTER) * (cell.rect.height() + 2 * GUTTER);
  const double room = SHEET_FILL * maxSide * maxSide;
  double scale = area > room ? std::sqrt(room / area) : 1.0;
  QList<int> cellOfTile;
  QSize size = _pack(cells, scale, maxSide, &_tiles, &cellOfTile);
  while (size.isEmpty() && scale > MIN_SCALE)
  {
    scale *= SHRINK_FACTOR;
    size = _pack(cells, scale, maxSide, &_tiles, &cellOfTile);
  }
  if (size.isEmpty())
  {
    _tiles.clear();
    return;
  }
  _scale = scale;

  // Each tile is drawn with what surrounds it in its cell, GUTTER pixels around.
  QImage image(size, QImage::Format_ARGB32_Premultiplied);
  image.fill(Qt::transparent);
  {
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing, look.smooth);
    for (int i = 0; i < _tiles.size(); i++)
    {
      const Tile& tile = _tiles.at(i);
      const Cell& cell = cells.at(cellOfTile.at(i));
      const QSize cellSize = sheetSizeOf(cell.rect, scale);
      painter.save();
      painter.setClipRect(tile.sheet.adjusted(-GUTTER, -GUTTER, GUTTER, GUTTER));
      painter.translate(tile.sheet.topLeft());
      painter.scale(double(cellSize.width()) / cell.rect.width(), double(cellSize.height()) / cell.rect.height());
      painter.translate(-tile.place.topLeft());
      painter.fillPath(cell.path, cell.isOutline ? look.outlineColor : look.color);
      painter.restore();
      _bounds |= tile.place;
    }
  }

  // MapMap blends colours that are not premultiplied (see ShapeRenderer). Around the letters,
  // the transparent pixels take the colour of the letters, so that a tile placed between two
  // pixels, turned or enlarged shows no dark seam around them.
  _sheet = image.convertToFormat(QImage::Format_RGBA8888);
  for (int i = 0; i < _tiles.size(); i++)
  {
    const QColor edge = cells.at(cellOfTile.at(i)).isOutline ? look.outlineColor : look.color;
    const QRect outer = _tiles.at(i).sheet.toRect().adjusted(-GUTTER, -GUTTER, GUTTER, GUTTER) & _sheet.rect();
    for (int y = outer.top(); y <= outer.bottom(); y++)
    {
      uchar* pixel = _sheet.scanLine(y) + outer.left() * BYTES_PER_PIXEL;
      for (int x = outer.left(); x <= outer.right(); x++, pixel += BYTES_PER_PIXEL)
      {
        if (pixel[ALPHA_BYTE] != 0)
          continue;
        pixel[0] = uchar(edge.red());
        pixel[1] = uchar(edge.green());
        pixel[2] = uchar(edge.blue());
      }
    }
  }
}

QSize TextCells::_pack(const QList<Cell>& cells, double scale, int maxSide,
                       QList<Tile>* tiles, QList<int>* cellOfTile) const
{
  tiles->clear();
  cellOfTile->clear();

  // A cell wider or higher than the sheet is cut into tiles of the same size.
  const int room = maxSide - 2 * GUTTER;
  double area = 0;
  int widest = 0;
  for (int c = 0; c < cells.size(); c++)
  {
    const QRect& rect = cells.at(c).rect;
    const QSize size = sheetSizeOf(rect, scale);
    const double scaleX = double(size.width()) / rect.width();
    const double scaleY = double(size.height()) / rect.height();
    const int columns = (size.width() + room - 1) / room;
    const int rows = (size.height() + room - 1) / room;
    for (int row = 0; row < rows; row++)
      for (int column = 0; column < columns; column++)
      {
        const int left = size.width() * column / columns;
        const int right = size.width() * (column + 1) / columns;
        const int top = size.height() * row / rows;
        const int bottom = size.height() * (row + 1) / rows;
        Tile tile;
        tile.unit = cells.at(c).unit;
        tile.place = QRectF(rect.x() + left / scaleX, rect.y() + top / scaleY,
                            (right - left) / scaleX, (bottom - top) / scaleY);
        // Its place in the sheet is given below: only its size is known here.
        tile.sheet = QRectF(0, 0, right - left, bottom - top);
        tiles->append(tile);
        cellOfTile->append(c);
        area += double(right - left + 2 * GUTTER) * (bottom - top + 2 * GUTTER);
        widest = qMax(widest, right - left + 2 * GUTTER);
      }
  }

  // Shelves: the tiles go from left to right, the highest first; a shelf is as high as its
  // first tile.
  const int width = qBound(widest, int(std::ceil(std::sqrt(area) * SHEET_SLACK)), maxSide);
  QList<int> order;
  for (int i = 0; i < tiles->size(); i++)
    order << i;
  std::stable_sort(order.begin(), order.end(), [tiles](int a, int b) {
    return tiles->at(a).sheet.height() > tiles->at(b).sheet.height();
  });
  int x = 0;
  int y = 0;
  int shelf = 0;
  for (int index : std::as_const(order))
  {
    Tile& tile = (*tiles)[index];
    const int outerWidth = int(tile.sheet.width()) + 2 * GUTTER;
    const int outerHeight = int(tile.sheet.height()) + 2 * GUTTER;
    if (x + outerWidth > width)
    {
      x = 0;
      y += shelf;
      shelf = 0;
    }
    tile.sheet.moveTo(x + GUTTER, y + GUTTER);
    x += outerWidth;
    shelf = qMax(shelf, outerHeight);
  }
  const int height = y + shelf;
  if (height > maxSide)
    return QSize();
  return QSize(width, height);
}

} // namespace mmp
