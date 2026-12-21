/*
 * ColorPicker.cpp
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

#include "ColorPicker.h"

#include "CanvasWindow.h"
#include "SettingControl.h"

#include <functional>

#include <QApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLineEdit>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QSettings>
#include <QToolButton>
#include <QVBoxLayout>

namespace mmp {

namespace {

/// Key of the recent colours in the preferences of the user.
const QString RECENT_COLORS_KEY = QStringLiteral("inspector/recentColors");

/// Height of the square of saturation and brightness, in pixels.
const int SQUARE_HEIGHT = 120;

/// Height of the bar of hue, in pixels.
const int HUE_BAR_HEIGHT = 14;

/// Diameter of the ring showing the colour in the square, in pixels.
const int RING_SIZE = 10;

/// Side of a recent colour, in pixels.
const int RECENT_SIZE = 18;

/// Spacing inside the picker, in pixels.
const int PICKER_SPACING = 6;

/// Width of the field of the code, in pixels.
const int CODE_WIDTH = 86;

/// Number of stops of the gradient of the hue bar.
const int HUE_STOPS = 6;

/// Width of the marker of the hue bar, in pixels.
const int HUE_MARKER_WIDTH = 3;

/// Side of a square of the checkerboard drawn behind a transparent colour, in pixels.
const int CHECKER_SQUARE = 5;

/// Greys of the checkerboard drawn behind a transparent colour.
const QColor CHECKER_LIGHT(200, 200, 200);
const QColor CHECKER_DARK(130, 130, 130);

/// Number of hexadecimal digits of a code with an opacity, #AARRGGBB.
const int ALPHA_CODE_DIGITS = 8;

/// The largest opacity of a colour.
const int OPAQUE_ALPHA = 255;

} // namespace

/// The square in which the user chooses the saturation (across) and the brightness (up).
class SaturationValueSquare : public QWidget {
public:
  explicit SaturationValueSquare(QWidget* parent)
    : QWidget(parent), hue(0.0), saturation(0.0), value(0.0)
  {
    setMinimumHeight(SQUARE_HEIGHT);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setCursor(Qt::CrossCursor);
  }

  double hue;
  double saturation;
  double value;
  /// Called with the saturation and brightness under the mouse.
  std::function<void(double, double)> moved;
  /// Called when the mouse is released.
  std::function<void()> released;

protected:
  void paintEvent(QPaintEvent*) override
  {
    QPainter painter(this);
    const QRect area = rect();
    // Hue from white to the pure colour, then darkened from the top down.
    QLinearGradient across(area.topLeft(), area.topRight());
    across.setColorAt(0, Qt::white);
    across.setColorAt(1, QColor::fromHsvF(float(hue), 1.0f, 1.0f));
    painter.fillRect(area, across);
    QLinearGradient down(area.topLeft(), area.bottomLeft());
    down.setColorAt(0, QColor(0, 0, 0, 0));
    down.setColorAt(1, Qt::black);
    painter.fillRect(area, down);

    painter.setRenderHint(QPainter::Antialiasing);
    const QPointF center(saturation * (width() - 1), (1.0 - value) * (height() - 1));
    painter.setPen(QPen(value > 0.5 ? Qt::black : Qt::white, 2));
    painter.setBrush(Qt::NoBrush);
    painter.drawEllipse(center, RING_SIZE / 2.0, RING_SIZE / 2.0);
  }

  void mousePressEvent(QMouseEvent* event) override { _move(event->position().toPoint()); }
  void mouseMoveEvent(QMouseEvent* event) override
  {
    if (event->buttons() & Qt::LeftButton)
      _move(event->position().toPoint());
  }
  void mouseReleaseEvent(QMouseEvent*) override
  {
    if (released)
      released();
  }

private:
  void _move(const QPoint& point)
  {
    const double s = qBound(0.0, double(point.x()) / qMax(1, width() - 1), 1.0);
    const double v = 1.0 - qBound(0.0, double(point.y()) / qMax(1, height() - 1), 1.0);
    if (moved)
      moved(s, v);
  }
};

/// The bar in which the user chooses the hue.
class HueBar : public QWidget {
public:
  explicit HueBar(QWidget* parent) : QWidget(parent), hue(0.0)
  {
    setMinimumHeight(HUE_BAR_HEIGHT);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setCursor(Qt::PointingHandCursor);
  }

  double hue;
  /// Called with the hue under the mouse.
  std::function<void(double)> moved;
  /// Called when the mouse is released.
  std::function<void()> released;

protected:
  void paintEvent(QPaintEvent*) override
  {
    QPainter painter(this);
    QLinearGradient gradient(rect().topLeft(), rect().topRight());
    for (int stop = 0; stop <= HUE_STOPS; stop++)
      gradient.setColorAt(double(stop) / HUE_STOPS,
                          QColor::fromHsvF(float(stop % HUE_STOPS) / HUE_STOPS, 1.0f, 1.0f));
    painter.fillRect(rect(), gradient);
    const double x = hue * (width() - 1);
    painter.setPen(QPen(Qt::white, 1));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(QRectF(x - HUE_MARKER_WIDTH / 2.0, 0, HUE_MARKER_WIDTH, height() - 1));
  }

  void mousePressEvent(QMouseEvent* event) override { _move(event->position().toPoint()); }
  void mouseMoveEvent(QMouseEvent* event) override
  {
    if (event->buttons() & Qt::LeftButton)
      _move(event->position().toPoint());
  }
  void mouseReleaseEvent(QMouseEvent*) override
  {
    if (released)
      released();
  }

private:
  void _move(const QPoint& point)
  {
    if (moved)
      moved(qBound(0.0, double(point.x()) / qMax(1, width() - 1), 1.0));
  }
};

/// The bar in which the user chooses the opacity, over a checkerboard that shows it.
class OpacityBar : public QWidget {
public:
  explicit OpacityBar(QWidget* parent) : QWidget(parent), alpha(1.0)
  {
    setMinimumHeight(HUE_BAR_HEIGHT);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setCursor(Qt::PointingHandCursor);
  }

  /// The colour, opaque, at the right end of the bar.
  QColor color;
  /// The opacity, between 0 and 1.
  double alpha;
  /// Called with the opacity under the mouse.
  std::function<void(double)> moved;
  /// Called when the mouse is released.
  std::function<void()> released;

protected:
  void paintEvent(QPaintEvent*) override
  {
    QPainter painter(this);
    for (int y = 0; y < height(); y += CHECKER_SQUARE)
      for (int x = 0; x < width(); x += CHECKER_SQUARE)
        painter.fillRect(x, y, CHECKER_SQUARE, CHECKER_SQUARE,
                         ((x + y) / CHECKER_SQUARE) % 2 ? CHECKER_DARK : CHECKER_LIGHT);
    QColor transparent = color;
    transparent.setAlpha(0);
    QLinearGradient gradient(rect().topLeft(), rect().topRight());
    gradient.setColorAt(0, transparent);
    gradient.setColorAt(1, color);
    painter.fillRect(rect(), gradient);
    const double x = alpha * (width() - 1);
    painter.setPen(QPen(Qt::white, 1));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(QRectF(x - HUE_MARKER_WIDTH / 2.0, 0, HUE_MARKER_WIDTH, height() - 1));
  }

  void mousePressEvent(QMouseEvent* event) override { _move(event->position().toPoint()); }
  void mouseMoveEvent(QMouseEvent* event) override
  {
    if (event->buttons() & Qt::LeftButton)
      _move(event->position().toPoint());
  }
  void mouseReleaseEvent(QMouseEvent*) override
  {
    if (released)
      released();
  }

private:
  void _move(const QPoint& point)
  {
    if (moved)
      moved(qBound(0.0, double(point.x()) / qMax(1, width() - 1), 1.0));
  }
};

ColorPicker::ColorPicker(QWidget* parent)
  : QWidget(parent),
    _square(new SaturationValueSquare(this)),
    _hueBar(new HueBar(this)),
    _opacityBar(new OpacityBar(this)),
    _code(new QLineEdit(this)),
    _pipette(new QToolButton(this)),
    _recentLayout(new QHBoxLayout),
    _hue(0.0),
    _saturation(0.0),
    _value(0.0),
    _alpha(OPAQUE_ALPHA),
    _alphaShown(false),
    _picking(false)
{
  QVBoxLayout* layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(PICKER_SPACING);
  layout->addWidget(_square);
  layout->addWidget(_hueBar);
  layout->addWidget(_opacityBar);
  _opacityBar->setVisible(false);
  _opacityBar->setToolTip(tr("Opacity of the colour: transparent on the left, opaque on the right"));

  QHBoxLayout* line = new QHBoxLayout;
  line->setSpacing(PICKER_SPACING);
  _code->setFixedWidth(CODE_WIDTH);
  _code->setToolTip(tr("Code of the colour, such as #FF8800"));
  _pipette->setObjectName(SETTING_BUTTON_NAME);
  _pipette->setText(tr("Pick"));
  _pipette->setCheckable(true);
  _pipette->setToolTip(tr("Take a colour in a window of MapMap, such as the output"));
  line->addWidget(_code);
  line->addWidget(_pipette);
  line->addStretch(1);
  layout->addLayout(line);

  _recentLayout->setSpacing(PICKER_SPACING / 2);
  layout->addLayout(_recentLayout);

  _square->moved = [this](double s, double v) {
    _saturation = s;
    _value = v;
    _showColor();
    _emitColor();
  };
  _square->released = [this]() { emit gestureFinished(); };
  _hueBar->moved = [this](double h) {
    _hue = h;
    _showColor();
    _emitColor();
  };
  _hueBar->released = [this]() { emit gestureFinished(); };
  _opacityBar->moved = [this](double a) {
    _alpha = qRound(a * OPAQUE_ALPHA);
    _showColor();
    _emitColor();
  };
  _opacityBar->released = [this]() { emit gestureFinished(); };

  connect(_code, &QLineEdit::editingFinished, this, [this]() {
    if (!_code->isModified())
      return;
    _code->setModified(false);
    const QColor typed = colorOfCode(_code->text(), color(), _alphaShown);
    if (!typed.isValid()) {
      _showColor();
      return;
    }
    setColor(typed);
    _emitColor();
    emit gestureFinished();
  });
  connect(_pipette, &QToolButton::toggled, this, &ColorPicker::_setPicking);
  // The control puts the colour in the recent colours at the end of a gesture: show them
  // again once it has.
  connect(this, &ColorPicker::gestureFinished, this, &ColorPicker::_showRecentColors, Qt::QueuedConnection);

  _showColor();
  _showRecentColors();
}

void ColorPicker::setColor(const QColor& color)
{
  if (!color.isValid())
    return;
  const QColor hsv = color.toHsv();
  // A grey has no hue: keep the one shown, so that the hue does not jump.
  if (hsv.hsvHueF() >= 0 && hsv.hsvSaturationF() > 0 && hsv.valueF() > 0)
    _hue = hsv.hsvHueF();
  _saturation = hsv.hsvSaturationF();
  _value = hsv.valueF();
  _alpha = color.alpha();
  _showColor();
}

void ColorPicker::setCodeShown(bool shown)
{
  _code->setVisible(shown);
}

void ColorPicker::setAlphaShown(bool shown)
{
  _alphaShown = shown;
  _opacityBar->setVisible(shown);
  _code->setToolTip(shown ? tr("Code of the colour, such as #FF8800, or #80FF8800 for half transparent")
                          : tr("Code of the colour, such as #FF8800"));
  _showColor();
}

QString ColorPicker::codeOf(const QColor& color)
{
  return (color.alpha() < OPAQUE_ALPHA ? color.name(QColor::HexArgb) : color.name()).toUpper();
}

QColor ColorPicker::colorOfCode(const QString& code, const QColor& current, bool withAlpha)
{
  const QString trimmed = code.trimmed();
  QColor typed(trimmed);
  if (!typed.isValid())
    return QColor();
  // #RRGGBB, or a name, keeps the opacity; #AARRGGBB gives one, where it may be changed.
  const bool givesAlpha = trimmed.startsWith(QLatin1Char('#')) && trimmed.size() == ALPHA_CODE_DIGITS + 1;
  if (!(withAlpha && givesAlpha))
    typed.setAlpha(current.alpha());
  return typed;
}

QColor ColorPicker::color() const
{
  QColor made = QColor::fromHsvF(float(_hue), float(_saturation), float(_value));
  made.setAlpha(_alpha);
  return made;
}

void ColorPicker::_emitColor()
{
  emit colorChanged(color());
}

void ColorPicker::_showColor()
{
  _square->hue = _hue;
  _square->saturation = _saturation;
  _square->value = _value;
  _square->update();
  _hueBar->hue = _hue;
  _hueBar->update();
  QColor opaque = color();
  opaque.setAlpha(OPAQUE_ALPHA);
  _opacityBar->color = opaque;
  _opacityBar->alpha = double(_alpha) / OPAQUE_ALPHA;
  _opacityBar->update();
  if (!_code->hasFocus() || !_code->isModified())
    _code->setText(_alphaShown ? codeOf(color()) : color().name().toUpper());
}

QList<QColor> ColorPicker::recentColors()
{
  QList<QColor> colors;
  const QStringList names = QSettings().value(RECENT_COLORS_KEY).toStringList();
  for (const QString& name : names) {
    const QColor color(name);
    if (color.isValid())
      colors << color;
  }
  return colors;
}

void ColorPicker::addRecentColor(const QColor& color)
{
  if (!color.isValid())
    return;
  QStringList names = QSettings().value(RECENT_COLORS_KEY).toStringList();
  const QString name = color.name(QColor::HexArgb);
  names.removeAll(name);
  names.prepend(name);
  while (names.size() > MAX_RECENT_COLORS)
    names.removeLast();
  QSettings().setValue(RECENT_COLORS_KEY, names);
}

void ColorPicker::_showRecentColors()
{
  while (QLayoutItem* item = _recentLayout->takeAt(0)) {
    delete item->widget();
    delete item;
  }
  const QList<QColor> colors = recentColors();
  for (const QColor& recent : colors) {
    QToolButton* button = new QToolButton(this);
    button->setFixedSize(RECENT_SIZE, RECENT_SIZE);
    button->setToolTip(codeOf(recent));
    button->setStyleSheet(QStringLiteral("QToolButton { background-color: %1; border: 1px solid palette(mid); }")
                          .arg(recent.name()));
    connect(button, &QToolButton::clicked, this, [this, recent]() {
      // A colour whose opacity cannot be changed here keeps it.
      QColor chosen = recent;
      if (!_alphaShown)
        chosen.setAlpha(_alpha);
      setColor(chosen);
      _emitColor();
      emit gestureFinished();
    });
    _recentLayout->addWidget(button);
  }
  _recentLayout->addStretch(1);
}

QColor ColorPicker::colorAtGlobalPoint(const QPoint& point)
{
  const QColor onCanvas = CanvasWindow::colorAt(point);
  if (onCanvas.isValid())
    return onCanvas;
  QWidget* widget = QApplication::widgetAt(point);
  if (!widget)
    return QColor();
  QWidget* window = widget->window();
  const QPoint local = window->mapFromGlobal(point);
  const QImage image = window->grab(QRect(local, QSize(1, 1))).toImage();
  if (image.isNull())
    return QColor();
  return image.pixelColor(0, 0);
}

void ColorPicker::_setPicking(bool picking)
{
  if (picking == _picking)
    return;
  _picking = picking;
  if (picking) {
    qApp->installEventFilter(this);
    QApplication::setOverrideCursor(Qt::CrossCursor);
  }
  else {
    qApp->removeEventFilter(this);
    QApplication::restoreOverrideCursor();
  }
  if (_pipette->isChecked() != picking)
    _pipette->setChecked(picking);
}

bool ColorPicker::eventFilter(QObject* watched, QEvent* event)
{
  if (_picking) {
    if (event->type() == QEvent::KeyPress && static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape) {
      _setPicking(false);
      return true;
    }
    if (event->type() == QEvent::MouseButtonPress) {
      QMouseEvent* press = static_cast<QMouseEvent*>(event);
      // A click on the pipette itself stops picking, through its own toggle.
      if (watched == _pipette)
        return false;
      const QColor picked = colorAtGlobalPoint(press->globalPosition().toPoint());
      _setPicking(false);
      if (picked.isValid()) {
        // The pipette takes the colour of a pixel, not its opacity.
        QColor kept = picked;
        kept.setAlpha(_alpha);
        setColor(kept);
        _emitColor();
        emit gestureFinished();
      }
      return true;
    }
  }
  return QWidget::eventFilter(watched, event);
}

} // namespace mmp
