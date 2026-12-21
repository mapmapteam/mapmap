/*
 * TextCells.h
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

#ifndef TEXT_CELLS_H_
#define TEXT_CELLS_H_

#include <QColor>
#include <QImage>
#include <QList>
#include <QPainterPath>
#include <QRectF>
#include <QString>

namespace mmp {

/// A part of a text that moves as one: a letter, a word, a line, or the whole text.
struct TextUnit
{
  /// The outlines of its letters, at their place in the image of the text, in pixels.
  QPainterPath path;
  /// Its characters.
  QString text;
};

/**
 * The picture of a text cut into cells, so that the graphics card can move its letters, words
 * or lines without the text being drawn again.
 *
 * Each unit is drawn once in a cell of its own, in one image, the sheet. To show the text, the
 * graphics card places each cell where its unit stands at that moment: at rest, the cells put
 * side by side give back the text as it is drawn in one piece.
 *
 * The outline of a unit and its letters have a cell each: every outline is placed first, then
 * every letter, so that the outline of a letter never covers the letter beside it. A cell
 * larger than the sheet is cut into tiles, and a sheet that cannot hold every cell at their
 * size holds them smaller: the text is then less sharp, but whole.
 */
class TextCells
{
public:
  /// How the letters are drawn.
  struct Look
  {
    /// True when the letters are filled.
    bool fill = true;
    QColor color;
    /// Thickness of the outline drawn, in pixels; 0 for none.
    double outline = 0.0;
    QColor outlineColor;
    /// True when the edges are smoothed.
    bool smooth = true;
  };

  /// A rectangle of the sheet, and where it goes in the image of the text.
  struct Tile
  {
    /// Index of the unit it is a part of.
    int unit = 0;
    /// Where it stands in the image of the text when its unit is at rest, in pixels, y down.
    QRectF place;
    /// Where it is kept in the sheet, in pixels of the sheet, y down.
    QRectF sheet;
  };

  /// Width, in pixels of the sheet, of the border kept around each tile: it holds what
  /// surrounds the tile, so that a tile placed between two pixels shows no seam.
  static const int GUTTER = 1;

  /// Returns the outline of a path, the given thickness across: every point at most half of
  /// it away from the edges of the path.
  static QPainterPath outlineOf(const QPainterPath& path, double thickness);

  /// Cuts the units into cells and draws the sheet, no side of which exceeds maxSide pixels.
  void build(const QList<TextUnit>& units, const Look& look, int maxSide);

  /// Returns the sheet: colours not premultiplied by their opacity, the top row first. The
  /// transparent pixels around the letters have the colour of their edge.
  const QImage& sheet() const { return _sheet; }

  /// Returns the tiles, in the order to place them: those of the outlines, then those of the
  /// letters, each in the order of the units.
  const QList<Tile>& tiles() const { return _tiles; }

  /// Returns how many units were given.
  int unitCount() const { return _centres.size(); }

  /// Returns the centre of a unit in the image of the text: the one it turns and grows around.
  QPointF centreOf(int unit) const { return _centres.value(unit); }

  /// Returns the rectangle that holds every tile at rest: all that the text draws.
  QRectF bounds() const { return _bounds; }

  /// Returns the pixels of the sheet for one pixel of the image: 1, or less when the cells
  /// had to be made smaller to fit.
  double scale() const { return _scale; }

private:
  /// A cell before it is given a place in the sheet: a layer of a unit, and its rectangle.
  struct Cell
  {
    int unit = 0;
    bool isOutline = false;
    QPainterPath path;
    QRect rect;
  };

  /// Cuts the cells into tiles at a scale and gives each a place in a sheet of the returned
  /// size; the size is empty when they do not fit.
  QSize _pack(const QList<Cell>& cells, double scale, int maxSide, QList<Tile>* tiles, QList<int>* cellOfTile) const;

  QImage _sheet;
  QList<Tile> _tiles;
  QList<QPointF> _centres;
  QRectF _bounds;
  double _scale = 1.0;
};

} // namespace mmp

#endif /* TEXT_CELLS_H_ */
