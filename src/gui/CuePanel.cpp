/*
 * CuePanel.cpp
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

#include "CuePanel.h"

#include <QColorDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLayout>
#include <QMenu>
#include <QPainter>
#include <QScrollBar>
#include <QSettings>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include "CueBar.h"
#include "Inspector.h"
#include "MM.h"
#include "MediaCues.h"
#include "ProjectLabels.h"
#include "Setting.h"
#include "SettingControl.h"
#include "Source.h"

namespace mmp {

namespace {

/// Size of a pad, as wished and at least, in pixels.
const QSize PAD_SIZE(96, 52);
const QSize PAD_MINIMUM_SIZE(40, 36);

/// Height a pad does not grow past, in pixels: big enough to hit during a show.
const int PAD_MAXIMUM_HEIGHT = 110;

/// Margins of the text in a pad, in pixels.
const int PAD_MARGIN = 5;

/// Radius of the corners of a pad, in pixels.
const int PAD_RADIUS = 4;

/// Width of the outline of a pad: an empty one, and the one of the cue reached, in pixels.
const int PAD_OUTLINE_WIDTH = 1;
const int PAD_CURRENT_OUTLINE_WIDTH = 3;

/// Inside of an empty pad: the darker gray of the fields of MapMap.
const QColor EMPTY_PAD_COLOR(0x1f, 0x21, 0x29);

/// Outline of the cue reached: the white of MapMap.
const QColor CURRENT_OUTLINE_COLOR(0xf6, 0xf5, 0xf5);

/// Lightness above which the text on a colour is black rather than white, as on the colour of
/// a row.
const double TEXT_LIGHTNESS = 0.6;

/// Background of the row of the cue reached.
const QColor CURRENT_ROW_COLOR(0x4c, 0x4f, 0x5b);

/// Space between the pads and around the parts, in pixels.
const int SPACING = 6;

/// A cue is reached a little before its moment, so that a jump, which may land a frame early,
/// marks it at once, in seconds.
const double REACHED_TOLERANCE = 0.05;

/// The parts of a row that go first when the rows do not fit, in that order.
const char* const FIRST_HIDDEN = "time";
const char* const THEN_HIDDEN[] = { "set", "clear" };

/// The button of a row that always stays, beside the number and the name.
const char* const ALWAYS_SHOWN_BUTTON = "go";

/// Letters the name of a row keeps room for, at the least.
const int NAME_MINIMUM_LETTERS = 4;

/**
 * Gives @a control, and the widget in it, a minimum width taken from its text rather than from
 * the style: Qt gives a text field room for its widest letter, which is very wide in some fonts
 * of Windows, and the styles of Windows give a button with text a width of their own.
 */
void setTextMinimumWidth(SettingControl* control, int textWidth)
{
  if (!control)
    return;
  const int inside = textWidth + 2 * control->fontMetrics().averageCharWidth();
  QWidget* widget = control->findChild<QWidget*>(QString(), Qt::FindDirectChildrenOnly);
  if (widget && widget->minimumWidth() != inside)
    widget->setMinimumWidth(inside);
  const QMargins margins = control->layout() ? control->layout()->contentsMargins() : QMargins();
  const int outside = inside + margins.left() + margins.right();
  if (control->minimumWidth() != outside)
    control->setMinimumWidth(outside);
}

/// Preferences of the panel.
const char* const LIST_SHOWN_KEY = "cuePanel/listShown";
const char* const GRID_SHOWN_KEY = "cuePanel/gridShown";

/// Returns the path of the setting of a cue, from the root of the settings of the video.
QString cuePath(int number, const QString& what)
{
  return QStringLiteral("%1/%2/%3").arg(QLatin1String(ProjectLabels::CUES)).arg(number).arg(what);
}

} // namespace

CuePad::CuePad(int number, QWidget* parent)
  : QAbstractButton(parent),
    _number(number),
    _placed(false),
    _color(MediaCues::defaultColor(number)),
    _current(false)
{
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  setMaximumHeight(PAD_MAXIMUM_HEIGHT);
  setCursor(Qt::PointingHandCursor);
  setContextMenuPolicy(Qt::CustomContextMenu);
  showCue(false, _color, QString());
}

void CuePad::showCue(bool placed, const QColor& color, const QString& name)
{
  _placed = placed;
  _color = color.isValid() ? color : MediaCues::defaultColor(_number);
  _name = name;
  setText(name.isEmpty() ? QString::number(_number) : tr("%1 %2").arg(_number).arg(name));
  const QString title = name.isEmpty() ? tr("Cue %1").arg(_number) : tr("Cue %1 — %2").arg(_number).arg(name);
  setToolTip(placed ? tr("%1: click to jump there and play").arg(title)
                    : tr("%1: empty; click to set it where the video plays").arg(title));
  setAccessibleName(title);
  update();
}

void CuePad::setCurrent(bool current)
{
  if (current == _current)
    return;
  _current = current;
  update();
}

QSize CuePad::sizeHint() const
{
  return PAD_SIZE;
}

QSize CuePad::minimumSizeHint() const
{
  return PAD_MINIMUM_SIZE;
}

void CuePad::paintEvent(QPaintEvent*)
{
  QPainter painter(this);
  painter.setRenderHint(QPainter::Antialiasing);

  QColor fill = _placed ? _color : EMPTY_PAD_COLOR;
  if (isDown())
    fill = fill.darker(130);
  else if (underMouse())
    fill = fill.lighter(115);
  const int outline = _current ? PAD_CURRENT_OUTLINE_WIDTH : PAD_OUTLINE_WIDTH;
  QPen pen(_current ? CURRENT_OUTLINE_COLOR : _color, outline);
  painter.setPen(pen);
  painter.setBrush(fill);
  const qreal inset = outline / 2.0;
  painter.drawRoundedRect(QRectF(rect()).adjusted(inset, inset, -inset, -inset), PAD_RADIUS, PAD_RADIUS);

  // The number, then the name under it, both kept to the width of the pad.
  const QColor text = !_placed ? MM::WHITE
                               : (fill.lightnessF() > TEXT_LIGHTNESS ? QColor(Qt::black) : QColor(Qt::white));
  painter.setPen(text);
  const QRect inside = rect().adjusted(PAD_MARGIN + outline, PAD_MARGIN, -PAD_MARGIN - outline, -PAD_MARGIN);
  QFont bold = font();
  bold.setBold(true);
  painter.setFont(bold);
  const QFontMetrics boldMetrics(bold);
  painter.drawText(inside, Qt::AlignLeft | Qt::AlignTop, QString::number(_number));
  if (!_name.isEmpty()) {
    painter.setFont(font());
    const QFontMetrics metrics(font());
    const QRect nameRect = inside.adjusted(0, boldMetrics.height(), 0, 0);
    painter.drawText(nameRect, Qt::AlignLeft | Qt::AlignTop,
                     metrics.elidedText(_name, Qt::ElideRight, nameRect.width()));
  }
}

CuePanel::CuePanel(QWidget* parent)
  : QWidget(parent),
    _notice(new QLabel(this)),
    _listButton(new QToolButton(this)),
    _gridButton(new QToolButton(this)),
    _bar(new CueBar(nullptr, this)),
    _body(new QWidget(this)),
    _list(new InspectorPage(nullptr, QStringLiteral("cuePanel"), _body)),
    _grid(new QWidget(_body)),
    _timer(new QTimer(this)),
    _current(0),
    _fittedBuild(-1),
    _fittedWidth(-1)
{
  setObjectName(QStringLiteral("cuePanel"));

  _notice->setWordWrap(true);

  _listButton->setText(tr("List"));
  _listButton->setToolTip(tr("Show the cues as rows"));
  _listButton->setCheckable(true);
  _gridButton->setText(tr("Grid"));
  _gridButton->setToolTip(tr("Show the cues as pads, as on a controller"));
  _gridButton->setCheckable(true);
  // At least one of the two stays shown.
  connect(_listButton, &QToolButton::clicked, this, [this](bool shown) {
    setViewsShown(shown, _gridButton->isChecked() || !shown);
  });
  connect(_gridButton, &QToolButton::clicked, this, [this](bool shown) {
    setViewsShown(_listButton->isChecked() || !shown, shown);
  });

  QHBoxLayout* header = new QHBoxLayout;
  header->setContentsMargins(0, 0, 0, 0);
  header->addWidget(_notice, 1);
  header->addWidget(_listButton);
  header->addWidget(_gridButton);

  // The rows of the cues alone, as the settings show them.
  _list->setFocusGroup(QLatin1String(ProjectLabels::CUES));
  _list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  _list->setMinimumWidth(0);

  QGridLayout* pads = new QGridLayout(_grid);
  pads->setContentsMargins(0, 0, 0, 0);
  pads->setSpacing(SPACING);
  pads->setAlignment(Qt::AlignTop);
  const int columns = (MediaCues::CUE_COUNT + GRID_ROWS - 1) / GRID_ROWS;
  for (int number = 1; number <= MediaCues::CUE_COUNT; ++number) {
    CuePad* pad = new CuePad(number, _grid);
    connect(pad, &CuePad::clicked, this, [this, number]() { _write(number, QStringLiteral("go"), true); });
    connect(pad, &CuePad::customContextMenuRequested, this, [this, pad](const QPoint& position) {
      _openPadMenu(pad, position);
    });
    pads->addWidget(pad, (number - 1) / columns, (number - 1) % columns);
    _pads << pad;
  }

  QHBoxLayout* body = new QHBoxLayout(_body);
  body->setContentsMargins(0, 0, 0, 0);
  body->setSpacing(SPACING);
  body->addWidget(_list, 1);
  body->addWidget(_grid, 1);

  QVBoxLayout* layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(SPACING);
  layout->addLayout(header);
  layout->addWidget(_bar);
  layout->addWidget(_body, 1);

  _timer->setInterval(REFRESH_INTERVAL_MS);
  connect(_timer, &QTimer::timeout, this, &CuePanel::refresh);

  const QSettings preferences;
  setViewsShown(preferences.value(LIST_SHOWN_KEY, true).toBool(),
                preferences.value(GRID_SHOWN_KEY, true).toBool());
  setSource(nullptr);
}

void CuePanel::setSource(Source* source)
{
  Video* video = qobject_cast<Video*>(source);
  if (video && (video->isCamera() || !video->cueStore()))
    video = nullptr;

  if (video != _video || !video) {
    for (const QMetaObject::Connection& connection : _connections)
      disconnect(connection);
    _connections.clear();
    _video = video;
    _list->setRoot(video ? video->settings() : nullptr);
    _bar->setVideo(video);
    _current = 0;
    if (video) {
      _connections << connect(video, &Source::settingChanged, this,
                              [this](uid, const QString& path, const QVariant&) {
                                _list->refresh(path);
                                if (path.startsWith(QLatin1String(ProjectLabels::CUES)) || path == QLatin1String("uri"))
                                  _showPads();
                              });
      _connections << connect(video, &Source::settingsStructureChanged, _list, &InspectorPage::rebuild);
      _connections << connect(video->cueStore(), &MediaCues::changed, this, &CuePanel::_showPads);
      _connections << connect(video, &QObject::destroyed, this, [this]() { setSource(nullptr); });
    }
  }

  if (!source)
    _notice->setText(tr("Choose a video in the Library or in the Layers to see its cues."));
  else if (!video)
    _notice->setText(tr("Only video files have cues: %1 has none.").arg(source->getName()));
  else
    _notice->setText(tr("Cues of %1").arg(video->getName().isEmpty() ? QFileInfo(video->getUri()).fileName()
                                                                      : video->getName()));
  const bool shown = video != nullptr;
  _bar->setVisible(shown);
  _body->setVisible(shown);
  _listButton->setEnabled(shown);
  _gridButton->setEnabled(shown);
  _showPads();
  refresh();
}

Video* CuePanel::video() const
{
  return _video;
}

void CuePanel::setViewsShown(bool list, bool grid)
{
  if (!list && !grid)
    list = true;
  _listButton->setChecked(list);
  _gridButton->setChecked(grid);
  _list->setVisible(list);
  _grid->setVisible(grid);
  QSettings preferences;
  preferences.setValue(LIST_SHOWN_KEY, list);
  preferences.setValue(GRID_SHOWN_KEY, grid);
  _fittedWidth = -1;
  refresh();
}

bool CuePanel::isListShown() const
{
  return _listButton->isChecked();
}

bool CuePanel::isGridShown() const
{
  return _gridButton->isChecked();
}

int CuePanel::reachedCue(const MediaCues& cues, const QString& uri, double position)
{
  int reached = 0;
  double latest = 0.0;
  for (int number = 1; number <= MediaCues::CUE_COUNT; ++number) {
    if (!cues.hasCue(uri, number))
      continue;
    const double time = cues.cue(uri, number).time;
    if (time > position + REACHED_TOLERANCE)
      continue;
    if (reached == 0 || time > latest) {
      reached = number;
      latest = time;
    }
  }
  return reached;
}

void CuePanel::refresh()
{
  const int reached = (_video && _video->cueStore())
      ? reachedCue(*_video->cueStore(), _video->getUri(), _video->position())
      : 0;
  // The rows are made again after a change of the tree: mark them again too.
  if (reached != _current || _fittedBuild != _list->buildCount())
    _showCurrent(reached);
  _fitRows();
}

QString CuePanel::notice() const
{
  return _notice->text();
}

QMenu* CuePanel::createPadMenu(CuePad* pad)
{
  const int number = pad->number();
  QMenu* menu = new QMenu(this);
  menu->addAction(tr("Rename…"), this, [this, number, pad]() {
    bool accepted = false;
    const QString name = QInputDialog::getText(this, tr("Rename Cue %1").arg(number), tr("Name:"),
                                               QLineEdit::Normal, pad->name(), &accepted);
    if (accepted)
      _write(number, QLatin1String(ProjectLabels::NAME), name);
  });
  menu->addAction(tr("Colour…"), this, [this, number]() {
    const QColor current = _video ? _video->cueStore()->cue(_video->getUri(), number).color : QColor();
    const QColor color = QColorDialog::getColor(current.isValid() ? current : MediaCues::defaultColor(number),
                                                this, tr("Colour of Cue %1").arg(number));
    if (color.isValid())
      _write(number, QLatin1String(ProjectLabels::COLOR), color);
  });
  menu->addSeparator();
  menu->addAction(tr("Set Here"), this, [this, number]() { _write(number, QStringLiteral("set"), true); });
  QAction* clear = menu->addAction(tr("Clear"), this, [this, number]() {
    _write(number, QStringLiteral("clear"), true);
  });
  clear->setEnabled(pad->isPlaced());
  return menu;
}

void CuePanel::resizeEvent(QResizeEvent* event)
{
  QWidget::resizeEvent(event);
  _fittedWidth = -1;
  _fitRows();
}

void CuePanel::showEvent(QShowEvent* event)
{
  _timer->start();
  QWidget::showEvent(event);
  refresh();
}

void CuePanel::hideEvent(QHideEvent* event)
{
  _timer->stop();
  QWidget::hideEvent(event);
}

bool CuePanel::_write(int number, const QString& what, const QVariant& value)
{
  if (!_video)
    return false;
  Setting* setting = _video->settings()->find(cuePath(number, what));
  return setting && setting->setValue(value);
}

void CuePanel::_showPads()
{
  for (CuePad* pad : _pads) {
    if (!_video || !_video->cueStore()) {
      pad->showCue(false, QColor(), QString());
      continue;
    }
    const Cue cue = _video->cueStore()->cue(_video->getUri(), pad->number());
    pad->showCue(_video->cueStore()->hasCue(_video->getUri(), pad->number()), cue.color, cue.name);
  }
  refresh();
}

void CuePanel::_showCurrent(int number)
{
  _current = number;
  for (CuePad* pad : _pads)
    pad->setCurrent(pad->number() == number);
  for (int cue = 1; cue <= MediaCues::CUE_COUNT; ++cue) {
    InspectorRow* row = _list->row(cuePath(cue, QLatin1String(ProjectLabels::NAME)));
    if (!row)
      continue;
    row->setAutoFillBackground(cue == number);
    if (cue == number) {
      QPalette colors = row->palette();
      colors.setColor(QPalette::Window, CURRENT_ROW_COLOR);
      row->setPalette(colors);
    }
  }
}

void CuePanel::_fitRows()
{
  if (!_video || !_list->isVisible())
    return;
  const int width = _list->viewport()->width();
  if (width == _fittedWidth && _fittedBuild == _list->buildCount())
    return;
  _fittedWidth = width;
  _fittedBuild = _list->buildCount();

  // Each row has the same parts: try the first one with all of them, then with fewer.
  InspectorRow* first = _list->row(cuePath(1, QLatin1String(ProjectLabels::NAME)));
  if (!first)
    return;
  auto show = [this](int level) {
    for (int number = 1; number <= MediaCues::CUE_COUNT; ++number) {
      if (SettingControl* time = _list->control(cuePath(number, QLatin1String(FIRST_HIDDEN))))
        time->setVisible(level < 1);
      for (const char* what : THEN_HIDDEN)
        if (SettingControl* control = _list->control(cuePath(number, QLatin1String(what))))
          control->setVisible(level < 2);
    }
  };
  // The parts that always stay need no more room than their text, whatever the style.
  for (int number = 1; number <= MediaCues::CUE_COUNT; ++number) {
    SettingControl* name = _list->control(cuePath(number, QLatin1String(ProjectLabels::NAME)));
    if (name)
      setTextMinimumWidth(name, name->fontMetrics().averageCharWidth() * NAME_MINIMUM_LETTERS);
    SettingControl* go = _list->control(cuePath(number, QLatin1String(ALWAYS_SHOWN_BUTTON)));
    if (QToolButton* button = go ? go->findChild<QToolButton*>() : nullptr)
      setTextMinimumWidth(go, button->fontMetrics().horizontalAdvance(button->text()));
  }
  // The parts hidden or shown change the size a row needs only once its layouts are told: until
  // then a row keeps the size it had with more parts, and does not shrink.
  auto resize = [](InspectorRow* row) {
    for (QLayout* layout : row->findChildren<QLayout*>())
      layout->invalidate();
    row->layout()->invalidate();
    row->updateGeometry();
  };
  int level = 0;
  for (; level < 2; ++level) {
    show(level);
    resize(first);
    if (first->minimumSizeHint().width() <= width)
      break;
  }
  // The last level is not measured above: every row learns its size here.
  show(level);
  for (int number = 1; number <= MediaCues::CUE_COUNT; ++number) {
    if (InspectorRow* row = _list->row(cuePath(number, QLatin1String(ProjectLabels::NAME))))
      resize(row);
  }
}

void CuePanel::_openPadMenu(CuePad* pad, const QPoint& position)
{
  QMenu* menu = createPadMenu(pad);
  menu->setAttribute(Qt::WA_DeleteOnClose);
  menu->popup(pad->mapToGlobal(position));
}

} // namespace mmp
