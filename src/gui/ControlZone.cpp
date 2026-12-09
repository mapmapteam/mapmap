/*
 * ControlZone.cpp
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

#include "ControlZone.h"

#include <QAction>
#include <QGridLayout>
#include <QPainter>
#include <QPainterPath>
#include <QToolButton>

#include "LevelSlider.h"
#include "MM.h"

namespace mmp {

/// The buttons of the zone, and their icons, in pixels: two rows fit in the height of the toolbar.
static const int BUTTON_SIZE = 24;
static const int ICON_SIZE = 18;

/// Space between the two rows, and between a button and its slider, in pixels.
static const int ROW_SPACING = 4;
static const int COLUMN_SPACING = 6;

/// The brace: the space between the sliders and it, its width, the width of its line, the
/// radius of its corners, the size of the arrow at the end of the sound's arm, in pixels, and
/// the opacity of its line when the sliders are not linked: grey, as the icon of the link.
static const int BRACE_GAP = 4;
static const int BRACE_WIDTH = 14;
static const qreal BRACE_LINE_WIDTH = 1.5;
static const qreal BRACE_RADIUS = 6.0;
static const qreal BRACE_ARROW = 4.0;
static const qreal UNLINKED_BRACE_OPACITY = 0.5;
/// Space between the brace and the button of the link, in pixels, which the line from the middle
/// of the brace crosses: the dark background of the checked button does not touch the brace.
static const int LINK_GAP = 4;

/// Opacity of the icon of what is cut off or off: grey on the dark toolbar.
static const qreal GREY_ICON_OPACITY = 0.5;

/// The outline of a button while learning: its width and the radius of its corners, in pixels.
static const int LEARN_OUTLINE_WIDTH = 2;
static const int LEARN_OUTLINE_RADIUS = 3;

/// The checked button of the link: a darker background than the toolbar, with a thin outline,
/// and the radius of its corners, in pixels.
static const char* CHECKED_BACKGROUND = "#0d0e12";
static const char* CHECKED_OUTLINE = "#4a4f5e";
static const int CHECKED_RADIUS = 3;

/// The size the grey icons are drawn at: twice the size shown, for screens of high density.
static const int GREY_ICON_PIXELS = 2 * ICON_SIZE;

namespace {

QToolButton* makeButton(QWidget* parent)
{
  QToolButton* button = new QToolButton(parent);
  button->setFixedSize(BUTTON_SIZE, BUTTON_SIZE);
  button->setIconSize(QSize(ICON_SIZE, ICON_SIZE));
  button->setFocusPolicy(Qt::NoFocus);
  button->setAutoRaise(true);
  ControlZone::showButtonLearning(button, false, false);
  return button;
}

}

ControlZone::ControlZone(QWidget* parent)
  : QWidget(parent),
    _imageButton(makeButton(this)),
    _soundButton(makeButton(this)),
    _linkButton(makeButton(this)),
    _imageSlider(new LevelSlider(this)),
    _soundSlider(new LevelSlider(this)),
    _linked(false)
{
  setObjectName(QStringLiteral("controlZone"));
  _imageButton->setObjectName(QStringLiteral("hideOutputButton"));
  _soundButton->setObjectName(QStringLiteral("muteButton"));
  _linkButton->setObjectName(QStringLiteral("linkLevelsButton"));

  QGridLayout* layout = new QGridLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setHorizontalSpacing(COLUMN_SPACING);
  layout->setVerticalSpacing(ROW_SPACING);
  layout->addWidget(_imageButton, 0, 0);
  layout->addWidget(_imageSlider, 0, 1);
  layout->addWidget(_soundButton, 1, 0);
  layout->addWidget(_soundSlider, 1, 1);
  // The brace is drawn by paintEvent() in the empty column between the sliders and the link.
  layout->setColumnMinimumWidth(2, BRACE_GAP + BRACE_WIDTH + LINK_GAP);
  layout->addWidget(_linkButton, 0, 3, 2, 1, Qt::AlignVCenter);
  setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
}

void ControlZone::setActions(QAction* hideOutput, QAction* muteSound, QAction* linkLevels)
{
  _imageButton->setDefaultAction(hideOutput);
  _soundButton->setDefaultAction(muteSound);
  _linkButton->setDefaultAction(linkLevels);
}

void ControlZone::showButtonLearning(QToolButton* button, bool learning, bool chosen, bool darkWhenChecked)
{
  // No background when checked, the icon says it, white or grey; unless the button asks for a
  // dark background when checked. Under the mouse, such a button shows its outline.
  QString style = QStringLiteral("QToolButton { border: none; background: transparent; padding: 0px; }");
  if (darkWhenChecked)
    style += QStringLiteral(" QToolButton:hover { border: 1px solid %2; border-radius: %3px; }"
                            " QToolButton:checked { background: %1; border: 1px solid %2; border-radius: %3px; }")
        .arg(QLatin1String(CHECKED_BACKGROUND), QLatin1String(CHECKED_OUTLINE))
        .arg(CHECKED_RADIUS);
  if (learning)
    style = QStringLiteral("QToolButton { border: %1px solid %2; border-radius: %3px; padding: 0px; "
                           "background: %4; }")
        .arg(LEARN_OUTLINE_WIDTH)
        .arg(MM::LEARN_COLOR.name())
        .arg(LEARN_OUTLINE_RADIUS)
        .arg(chosen ? MM::LEARN_COLOR.name() : QStringLiteral("transparent"));
  button->setStyleSheet(style);
}

QIcon ControlZone::greyIcon(const QIcon& icon)
{
  QPixmap grey(GREY_ICON_PIXELS, GREY_ICON_PIXELS);
  grey.fill(Qt::transparent);
  QPainter painter(&grey);
  painter.setOpacity(GREY_ICON_OPACITY);
  icon.paint(&painter, grey.rect());
  painter.end();
  return QIcon(grey);
}

void ControlZone::showLinked(bool linked)
{
  if (linked == _linked)
    return;
  _linked = linked;
  update();
}

void ControlZone::paintEvent(QPaintEvent* event)
{
  QWidget::paintEvent(event);
  // A brace from the height of the first slider to that of the second, open to the left, a
  // little apart from them; the arm of the sound ends with an arrow: the image leads the sound.
  const QRect top = _imageSlider->geometry();
  const QRect bottom = _soundSlider->geometry();
  const qreal left = top.right() + COLUMN_SPACING + BRACE_GAP;
  const qreal right = left + BRACE_WIDTH;
  const qreal y1 = top.center().y();
  const qreal y2 = bottom.center().y();
  QPainterPath brace;
  brace.moveTo(left, y1);
  brace.lineTo(right - BRACE_RADIUS, y1);
  brace.quadTo(right, y1, right, y1 + BRACE_RADIUS);
  brace.lineTo(right, y2 - BRACE_RADIUS);
  brace.quadTo(right, y2, right - BRACE_RADIUS, y2);
  brace.lineTo(left, y2);
  brace.moveTo(left + BRACE_ARROW, y2 - BRACE_ARROW);
  brace.lineTo(left, y2);
  brace.lineTo(left + BRACE_ARROW, y2 + BRACE_ARROW);
  // Its middle reaches the button of the link.
  brace.moveTo(right, (y1 + y2) / 2.0);
  brace.lineTo(_linkButton->geometry().left(), (y1 + y2) / 2.0);

  QPainter painter(this);
  painter.setRenderHint(QPainter::Antialiasing);
  painter.setOpacity(_linked ? 1.0 : UNLINKED_BRACE_OPACITY);
  painter.setPen(QPen(MM::WHITE, BRACE_LINE_WIDTH, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
  painter.drawPath(brace);
}

}
