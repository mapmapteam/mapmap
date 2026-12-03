/*
 * CuePanel.h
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

#ifndef CUE_PANEL_H_
#define CUE_PANEL_H_

#include <QAbstractButton>
#include <QList>
#include <QPointer>
#include <QWidget>

class QLabel;
class QMenu;
class QTimer;
class QToolButton;

namespace mmp {

class CueBar;
class InspectorPage;
class MediaCues;
class Source;
class Video;

/**
 * A pad of the grid of the cues: the colour of the cue, its number and its name. A click
 * jumps to the cue, as Go does; a right click opens a menu to rename it, colour it, place it
 * where the video plays or clear it.
 */
class CuePad : public QAbstractButton {
  Q_OBJECT

public:
  /// Creates the pad of the cue of a number, from 1.
  CuePad(int number, QWidget* parent = nullptr);

  /// Returns the number of the cue.
  int number() const { return _number; }

  /// Shows a cue: placed or not, its colour and its name.
  void showCue(bool placed, const QColor& color, const QString& name);

  /// Returns true when the cue shown is placed.
  bool isPlaced() const { return _placed; }

  /// Returns the name shown.
  QString name() const { return _name; }

  /// Marks the pad as the cue the video last reached.
  void setCurrent(bool current);

  /// Returns true when the pad is marked as the cue reached.
  bool isCurrent() const { return _current; }

  QSize sizeHint() const override;
  QSize minimumSizeHint() const override;

protected:
  void paintEvent(QPaintEvent* event) override;

private:
  int _number;
  bool _placed;
  QColor _color;
  QString _name;
  bool _current;
};

/**
 * The cues of the video chosen in the Library or in the Layers, in the bottom section: a bar
 * of their marks, then a list of rows (the same controls as the settings) and a grid of pads,
 * one, the other or both. The cue the video last reached stands out in both.
 */
class CuePanel : public QWidget {
  Q_OBJECT

public:
  /// How often the cue reached is looked for, in milliseconds.
  static const int REFRESH_INTERVAL_MS = 200;

  /// Number of rows of pads in the grid, as on many controllers.
  static const int GRID_ROWS = 2;

  explicit CuePanel(QWidget* parent = nullptr);

  /// Shows the cues of a source: those of a video file, or a sentence for any other source,
  /// or for none.
  void setSource(Source* source);

  /// Returns the video whose cues are shown, or nullptr.
  Video* video() const;

  /// Shows the list, the grid, or both; at least one stays shown, and the choice is kept in
  /// the preferences.
  void setViewsShown(bool list, bool grid);

  /// Returns true when the list is shown.
  bool isListShown() const;

  /// Returns true when the grid is shown.
  bool isGridShown() const;

  /// Returns the number of the cue the video last reached, or 0: the placed cue whose moment
  /// is the latest at or before position (in seconds), the lowest number among equals.
  static int reachedCue(const MediaCues& cues, const QString& uri, double position);

  /// Returns the number of the cue marked as reached, or 0.
  int currentCue() const { return _current; }

  /// Looks again for the cue reached, and fits the rows to the width; done by a timer while
  /// the panel is shown.
  void refresh();

  /// Returns the sentence shown above the cues.
  QString notice() const;

  /// Returns the page of the rows, for tests.
  InspectorPage* list() const { return _list; }

  /// Returns the pads, for tests.
  QList<CuePad*> pads() const { return _pads; }

  /// Returns the bar of the marks, for tests.
  CueBar* bar() const { return _bar; }

  /// Returns the menu of a pad, as a right click opens it, for tests.
  QMenu* createPadMenu(CuePad* pad);

protected:
  void resizeEvent(QResizeEvent* event) override;
  void showEvent(QShowEvent* event) override;
  void hideEvent(QHideEvent* event) override;

private:
  /// Writes the setting of a cue, at "cues/<number>/<what>", as the controls of the rows do.
  bool _write(int number, const QString& what, const QVariant& value);

  /// Shows the cues in the pads.
  void _showPads();

  /// Marks the cue reached in the rows and in the pads.
  void _showCurrent(int number);

  /// Hides the time, then Set and Clear, of each row while the rows do not fit.
  void _fitRows();

  /// Opens the menu of a pad.
  void _openPadMenu(CuePad* pad, const QPoint& position);

  QPointer<Video> _video;
  QLabel* _notice;
  QToolButton* _listButton;
  QToolButton* _gridButton;
  CueBar* _bar;
  QWidget* _body;
  InspectorPage* _list;
  QWidget* _grid;
  QList<CuePad*> _pads;
  QTimer* _timer;
  int _current;
  int _fittedBuild;
  int _fittedWidth;
  QList<QMetaObject::Connection> _connections;
};

} // namespace mmp

#endif /* CUE_PANEL_H_ */
