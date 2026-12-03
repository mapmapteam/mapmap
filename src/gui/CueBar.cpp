/*
 * CueBar.cpp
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

#include "CueBar.h"

#include <QPainter>
#include <QTimer>

#include "Inspector.h"
#include "MediaCues.h"
#include "ProjectLabels.h"
#include "Source.h"

namespace mmp {

namespace {

/// Height of the bar, in pixels.
const int BAR_HEIGHT = 12;

/// Width of the mark of a cue, in pixels.
const int MARK_WIDTH = 3;

/// Width of the line of the moment that plays, in pixels.
const int PLAYHEAD_WIDTH = 1;

/// Radius of the corners of the bar, in pixels.
const int CORNER_RADIUS = 2;

/// Colour of the bar and of its border: those of the buttons of MapMap, so that the length of
/// the video stands out from the panel.
const QColor BAR_COLOR(0x32, 0x35, 0x41);
const QColor BAR_BORDER_COLOR(0x4c, 0x4f, 0x5b);

/// Colour of the line of the moment that plays: the white of MapMap.
const QColor PLAYHEAD_COLOR(0xf6, 0xf5, 0xf5);

} // namespace

CueBar::CueBar(Video* video, QWidget* parent)
  : QWidget(parent),
    _video(video),
    _timer(new QTimer(this))
{
  setFixedHeight(BAR_HEIGHT);
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  setToolTip(tr("Where the cues are, and where the video plays"));
  _timer->setInterval(REFRESH_INTERVAL_MS);
  connect(_timer, &QTimer::timeout, this, QOverload<>::of(&QWidget::update));
  if (video)
    connect(video->cueStore(), &MediaCues::changed, this, QOverload<>::of(&QWidget::update));
}

int CueBar::xOf(double seconds) const
{
  if (!_video || _video->duration() <= 0.0)
    return -1;
  const double position = qBound(0.0, seconds / _video->duration(), 1.0);
  return qRound(position * (width() - MARK_WIDTH)) + MARK_WIDTH / 2;
}

QSize CueBar::sizeHint() const
{
  return QSize(QWidget::sizeHint().width(), BAR_HEIGHT);
}

void CueBar::paintEvent(QPaintEvent*)
{
  QPainter painter(this);
  painter.setRenderHint(QPainter::Antialiasing);
  painter.setPen(BAR_BORDER_COLOR);
  painter.setBrush(BAR_COLOR);
  painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), CORNER_RADIUS, CORNER_RADIUS);
  painter.setPen(Qt::NoPen);
  if (!_video || xOf(0.0) < 0)
    return;

  MediaCues* cues = _video->cueStore();
  const QString uri = _video->getUri();
  for (int number = 1; number <= MediaCues::CUE_COUNT; ++number) {
    if (!cues->hasCue(uri, number))
      continue;
    const Cue cue = cues->cue(uri, number);
    const int x = xOf(cue.time);
    painter.fillRect(QRect(x - MARK_WIDTH / 2, 0, MARK_WIDTH, height()),
                     cue.color.isValid() ? cue.color : MediaCues::defaultColor(number));
  }
  painter.fillRect(QRect(xOf(_video->position()), 0, PLAYHEAD_WIDTH, height()), PLAYHEAD_COLOR);
}

void CueBar::showEvent(QShowEvent* event)
{
  _timer->start();
  QWidget::showEvent(event);
}

void CueBar::hideEvent(QHideEvent* event)
{
  _timer->stop();
  QWidget::hideEvent(event);
}

void showCueBar(InspectorPage* page, Source* source)
{
  Video* video = qobject_cast<Video*>(source);
  if (video && video->isCamera())
    video = nullptr;
  QPointer<Video> shown(video);
  page->setGroupHeader(QLatin1String(ProjectLabels::CUES),
                       video ? std::function<QWidget*()>([shown]() { return new CueBar(shown); })
                             : std::function<QWidget*()>());
}

} // namespace mmp
