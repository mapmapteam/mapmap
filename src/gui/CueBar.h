/*
 * CueBar.h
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

#ifndef CUE_BAR_H_
#define CUE_BAR_H_

#include <QPointer>
#include <QWidget>

class QTimer;

namespace mmp {

class InspectorPage;
class Source;
class Video;

/**
 * A thin bar as long as a video: a mark of its colour for each cue placed, and a line where
 * the video plays. It is only looked at; one jumps with the buttons of the cues.
 */
class CueBar : public QWidget {
  Q_OBJECT

public:
  /// How often the line of the moment that plays moves, in milliseconds.
  static const int REFRESH_INTERVAL_MS = 200;

  /// Creates the bar of a video.
  explicit CueBar(Video* video, QWidget* parent = nullptr);

  /// Returns the horizontal position of a moment of the video in the bar, or -1 when the
  /// length of the video is not known.
  int xOf(double seconds) const;

  QSize sizeHint() const override;

protected:
  void paintEvent(QPaintEvent* event) override;
  void showEvent(QShowEvent* event) override;
  void hideEvent(QHideEvent* event) override;

private:
  QPointer<Video> _video;
  QTimer* _timer;
};

/// Shows the bar of the cues of a video file at the top of its group "cues" in a page of its
/// settings; puts none for another source.
void showCueBar(InspectorPage* page, Source* source);

} // namespace mmp

#endif /* CUE_BAR_H_ */
