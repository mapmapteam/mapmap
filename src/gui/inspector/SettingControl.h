/*
 * SettingControl.h
 *
 * (c) 2026 Sofian Audry
 * (c) 2026 Alexandre Quessy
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

#ifndef SETTING_CONTROL_H_
#define SETTING_CONTROL_H_

#include <functional>

#include <QComboBox>
#include <QPointF>
#include <QStringList>
#include <QWidget>

#include "ChoiceChips.h"
#include "Setting.h"

class QAbstractButton;
class QLineEdit;
class QPlainTextEdit;
class QToolButton;

namespace mmp {

/// Name of the buttons of the panel that bear a text, which `mapmap.qss` gives the look of the
/// buttons of MapMap at rest too: the style of the system, light on macOS, would leave their
/// white text unreadable.
inline constexpr char SETTING_BUTTON_NAME[] = "settingButton";

/**
 * A widget that shows and edits one setting of a tree: the "setting editor" of the kit.
 *
 * A control remembers the topmost group of the tree and the path of its setting, and looks the
 * setting up each time, since a node may disappear when the structure changes. It writes to
 * the tree only on a gesture of the user, and shows the value of the tree on refresh().
 */
class SettingControl : public QWidget {
  Q_OBJECT

public:
  /// Reads the value used for rendering, shown as a mark when it differs from the base value.
  typedef std::function<QVariant(const Setting*)> LiveValueReader;

  /// Creates a control for the setting at path, relative to root.
  SettingControl(SettingGroup* root, const QString& path, QWidget* parent = nullptr);

  /// Returns the path of the setting, relative to the topmost group.
  QString path() const { return _path; }

  /// Returns the topmost group of the tree of the setting.
  SettingGroup* root() const { return _root; }

  /// Returns the setting, or nullptr when the tree no longer has it.
  Setting* setting() const;

  /// Shows the current value of the setting.
  virtual void refresh() = 0;

  /// Returns true when the control can move its value by steps: the label of its row then
  /// adjusts it when dragged.
  virtual bool acceptsSteps() const { return false; }

  /// Moves the value by a number of steps of the interface; may be fractional.
  virtual void stepBy(double steps) { Q_UNUSED(steps); }

  /// Sets the function reading the value used for rendering; Setting::effectiveValue() by default.
  void setLiveValueReader(LiveValueReader reader) { _liveValueReader = reader; }

  /// Returns the value used for rendering.
  QVariant liveValue() const;

  /// Makes the control fitting the type of the setting. A compact control, for a row shared with
  /// other settings, gives an integer a counter instead of a slider.
  static SettingControl* create(SettingGroup* root, Setting* setting, bool compact,
                                QWidget* parent = nullptr);

signals:
  /// The user changed the value and the tree accepted it.
  void edited();

protected:
  /// Writes a value to the setting; emits edited() when accepted. Shows what the tree kept.
  bool write(const QVariant& value);

  /// Writes a value as shown to the user; see Setting::setDisplayValue().
  bool writeDisplay(const QVariant& value);

private:
  SettingGroup* _root;
  QString _path;
  LiveValueReader _liveValueReader;
};

/// A horizontal bar showing a position between 0 and 1, which the user drags.
class SliderBar : public QWidget {
  Q_OBJECT

public:
  /// Creates a bar.
  explicit SliderBar(QWidget* parent = nullptr);

  /// Sets the position of the handle, between 0 and 1.
  void setPosition(double position);

  /// Sets where the filling starts: 0, or the position of zero when the minimum is negative.
  void setOrigin(double origin);

  /// Sets the position of the live value, or a negative number to show none.
  void setLivePosition(double position);

  /// Returns the position of the handle.
  double position() const { return _position; }

  /// Returns the position of the live value, or a negative number when none is shown.
  double livePosition() const { return _livePosition; }

  QSize sizeHint() const override;

signals:
  /// The user moved the handle to a position.
  void moved(double position);

protected:
  void paintEvent(QPaintEvent* event) override;
  void mousePressEvent(QMouseEvent* event) override;
  void mouseMoveEvent(QMouseEvent* event) override;

private:
  /// Returns the position under a horizontal coordinate.
  double _positionAt(int x) const;

  double _position;
  double _origin;
  double _livePosition;
};

/// A number or an integer: a slider when the setting has bounds, and a field with its unit.
class NumberControl : public SettingControl {
  Q_OBJECT

public:
  /// Creates the control.
  NumberControl(SettingGroup* root, const QString& path, QWidget* parent = nullptr);

  void refresh() override;
  bool acceptsSteps() const override { return true; }
  void stepBy(double steps) override;

  /// Returns the field, for tests.
  QLineEdit* field() const { return _field; }

  /// Returns the slider, or nullptr when the setting has no bounds.
  SliderBar* slider() const { return _slider; }

protected:
  bool eventFilter(QObject* watched, QEvent* event) override;

private:
  /// Writes the number typed in the field.
  void _commitField();

  SliderBar* _slider;
  QLineEdit* _field;
};

/// An integer in a shared row, such as the columns and rows of a mesh: a counter.
class CounterControl : public SettingControl {
  Q_OBJECT

public:
  /// Creates the control.
  CounterControl(SettingGroup* root, const QString& path, QWidget* parent = nullptr);

  void refresh() override;
  bool acceptsSteps() const override { return true; }
  void stepBy(double steps) override;

  /// Returns the field, for tests.
  QLineEdit* field() const { return _field; }

protected:
  bool eventFilter(QObject* watched, QEvent* event) override;

private:
  /// Writes the number typed in the field.
  void _commitField();

  QLineEdit* _field;
};

/// A button, for a Boolean that is one (see SettingInfo::momentary()): a click does its action.
class ButtonControl : public SettingControl {
  Q_OBJECT

public:
  /// Creates the control, which shows the label of the setting.
  ButtonControl(SettingGroup* root, const QString& path, QWidget* parent = nullptr);

  /// A button has no value to show.
  void refresh() override {}

  /// Returns the button, for tests.
  QToolButton* button() const { return _button; }

private:
  QToolButton* _button;
};

/// The link between the settings on each side of it in a row, for a Boolean shown as one
/// (see SettingInfo::linkToggle()): a chain, closed while the value is true.
class LinkControl : public SettingControl {
  Q_OBJECT

public:
  /// Creates the control.
  LinkControl(SettingGroup* root, const QString& path, QWidget* parent = nullptr);

  void refresh() override;

  /// Returns the button, for tests.
  QToolButton* button() const { return _button; }

private:
  QToolButton* _button;
};

/// A switch for a boolean.
class SwitchControl : public SettingControl {
  Q_OBJECT

public:
  /// Creates the control.
  SwitchControl(SettingGroup* root, const QString& path, QWidget* parent = nullptr);

  void refresh() override;
  QSize sizeHint() const override;

  /// Returns true when the switch shows "on".
  bool isOn() const { return _on; }

protected:
  void paintEvent(QPaintEvent* event) override;
  void mousePressEvent(QMouseEvent* event) override;
  void mouseReleaseEvent(QMouseEvent* event) override;
  void keyPressEvent(QKeyEvent* event) override;

private:
  /// Writes the opposite value.
  void _toggle();

  bool _on;
};

/// A menu that asks for its entries each time it opens. The mouse wheel does not change
/// its value: it scrolls the panel under it, so that a value never changes on its way.
class RefreshingComboBox : public QComboBox {
  Q_OBJECT

public:
  /// Creates the menu.
  explicit RefreshingComboBox(QWidget* parent = nullptr);

  /// Sets the function called before the menu opens.
  void setAboutToShow(std::function<void()> function) { _aboutToShow = function; }

  /// Sets the function called once the menu has closed, chosen or not.
  void setAfterHide(std::function<void()> function) { _afterHide = function; }

  void showPopup() override;
  void hidePopup() override;

protected:
  void wheelEvent(QWheelEvent* event) override;

private:
  std::function<void()> _aboutToShow;
  std::function<void()> _afterHide;
};

/// A choice or a reference: chips that go onto a few lines when they fit, a menu otherwise.
/// Options that may change while MapMap runs (a reference, or options given by a function)
/// always make a menu. An entry that disappeared is still shown in the menu. The menu draws a
/// line between two options of different groups (see SettingOption::group).
///
/// For a setting that previews while browsing (SettingInfo::previewWhileBrowsing()), each
/// line of the open menu that the arrows or the mouse reach is written at once, and closing
/// the menu without a choice puts back the value it had when it opened; on the chips, whose
/// arrows already write, Escape puts back the value they had when they took the focus.
class ChoiceControl : public SettingControl {
  Q_OBJECT

public:
  /// Most lines of chips; past them, the menu takes their place.
  static constexpr int MAX_CHIP_LINES = 3;

  /// Creates the control.
  ChoiceControl(SettingGroup* root, const QString& path, QWidget* parent = nullptr);
  ~ChoiceControl() override;

  void refresh() override;

  /// Returns true when the control shows chips rather than the menu.
  bool showsChips() const { return _showsChips; }

  /// Returns the chips, or nullptr when the setting can only be a menu.
  ChoiceChips* chips() const { return _chips; }

  /// Returns the menu; hidden while the chips are shown.
  QComboBox* menu() const { return _menu; }

  /// Returns the ids of the entries of the menu, in the order shown; empty for a line
  /// between two groups.
  QStringList optionIds() const { return _optionIds; }

protected:
  void resizeEvent(QResizeEvent* event) override;
  bool eventFilter(QObject* watched, QEvent* event) override;

  /// Returns the options of the menu, in the order shown: those of the setting.
  virtual QList<SettingOption> menuOptions() const;

  /// Called before the menu opens and is filled; does nothing.
  virtual void menuAboutToOpen() {}

  /// Writes a value shown while browsing, without filling the menu again.
  void preview(const QVariant& value);

private:
  /// Fills the menu with the current options, and the value when it is not one of them.
  void _fillMenu();


  /// Shows the chips or the menu, for that width.
  void _chooseForm(int width);

  ChoiceChips* _chips;
  RefreshingComboBox* _menu;
  QStringList _optionIds;
  /// The ids of the chips, in the order shown.
  QStringList _chipIds;
  bool _showsChips;
  /// Set while a choice of form waits for the layouts to be done.
  bool _formPending;
  /// Set while the menu is filled, so that its changes are not written.
  bool _filling;
  /// Set while the menu of a setting that previews is open.
  bool _browsing;
  /// Set between the menu closing and the value being put back, unless a line is chosen.
  bool _restorePending;
  /// Whether the setting previews while browsing, read once: the filter of the chips sees
  /// every event, some after the settings are gone.
  bool _previews;
  /// The value when the menu opened.
  QVariant _valueBeforeMenu;
  /// The value when the chips took the focus.
  QVariant _valueBeforeChips;
};

/// A text; written when the field loses the focus or the user presses Enter.
class TextControl : public SettingControl {
  Q_OBJECT

public:
  /// Creates the control.
  TextControl(SettingGroup* root, const QString& path, QWidget* parent = nullptr);

  void refresh() override;

  /// Returns the field, for tests.
  QLineEdit* field() const { return _field; }

private:
  QLineEdit* _field;
  QToolButton* _browse;
};

/// A square in which the user drags a point.
/// A field of several lines, for a Text that is one (see SettingInfo::multiline()): Enter
/// starts a line, Ctrl+Enter or leaving the field writes the text, Escape gives back the text
/// written, so that a text is shown only once it is finished.
class MultilineTextControl : public SettingControl {
  Q_OBJECT

public:
  /// Creates the control.
  MultilineTextControl(SettingGroup* root, const QString& path, QWidget* parent = nullptr);

  void refresh() override;

  /// Returns the field, for tests.
  QPlainTextEdit* field() const { return _field; }

  /// Returns true while the field holds a text that is not written yet.
  bool isPending() const;

protected:
  bool eventFilter(QObject* watched, QEvent* event) override;

private:
  /// Writes the text of the field, if it changed.
  void _commit();

  QPlainTextEdit* _field;
};

class PointPad : public QWidget {
  Q_OBJECT

public:
  /// Creates the pad.
  explicit PointPad(QWidget* parent = nullptr);

  /// Sets the position of the point, each coordinate between 0 and 1, y going down.
  void setPosition(const QPointF& position);

  QSize sizeHint() const override;

signals:
  /// The user moved the point.
  void moved(const QPointF& position);

protected:
  void paintEvent(QPaintEvent* event) override;
  void mousePressEvent(QMouseEvent* event) override;
  void mouseMoveEvent(QMouseEvent* event) override;

private:
  /// Returns the position under a point of the widget.
  QPointF _positionAt(const QPoint& point) const;

  QPointF _position;
};

/// A point: a pad when the setting has bounds, and two fields X and Y.
class PointControl : public SettingControl {
  Q_OBJECT

public:
  /// Creates the control.
  PointControl(SettingGroup* root, const QString& path, QWidget* parent = nullptr);

  void refresh() override;

  /// Returns the field of a coordinate: 0 for X, 1 for Y.
  QLineEdit* field(int coordinate) const { return coordinate == 0 ? _x : _y; }

  /// Returns the pad, or nullptr when the setting has no bounds.
  PointPad* pad() const { return _pad; }

protected:
  bool eventFilter(QObject* watched, QEvent* event) override;

private:
  /// Writes the number typed in the field of a coordinate.
  void _commitField(int coordinate);

  /// Writes one coordinate, given as shown to the user.
  void _writeCoordinate(int coordinate, double displayValue);

  PointPad* _pad;
  QLineEdit* _x;
  QLineEdit* _y;
};

/// A bar with two handles that do not cross.
class RangeBar : public QWidget {
  Q_OBJECT

public:
  /// Creates the bar.
  explicit RangeBar(QWidget* parent = nullptr);

  /// Sets the positions of the two handles, between 0 and 1.
  void setPositions(double low, double high);

  QSize sizeHint() const override;

signals:
  /// The user moved a handle.
  void moved(double low, double high);

protected:
  void paintEvent(QPaintEvent* event) override;
  void mousePressEvent(QMouseEvent* event) override;
  void mouseMoveEvent(QMouseEvent* event) override;

private:
  /// Returns the position under a horizontal coordinate.
  double _positionAt(int x) const;

  /// Moves the handle being dragged to a position, keeping it on its side of the other.
  void _drag(double position);

  double _low;
  double _high;
  /// The handle being dragged: 0 for the low one, 1 for the high one.
  int _dragged;
};

/// An interval: a bar with two handles when the setting has bounds, and two fields.
class RangeControl : public SettingControl {
  Q_OBJECT

public:
  /// Creates the control.
  RangeControl(SettingGroup* root, const QString& path, QWidget* parent = nullptr);

  void refresh() override;

  /// Returns the field of a bound: 0 for the low one, 1 for the high one.
  QLineEdit* field(int bound) const { return bound == 0 ? _low : _high; }

  /// Returns the bar, or nullptr when the setting has no bounds.
  RangeBar* bar() const { return _bar; }

private:
  /// Writes the number typed in the field of a bound.
  void _commitField(int bound);

  RangeBar* _bar;
  QLineEdit* _low;
  QLineEdit* _high;
};

class ColorPicker;

/// A colour: a swatch and its code. The swatch unfolds a picker under the control.
class ColorControl : public SettingControl {
  Q_OBJECT

public:
  /// Creates the control.
  ColorControl(SettingGroup* root, const QString& path, QWidget* parent = nullptr);

  void refresh() override;

  /// Returns the swatch, for tests.
  QToolButton* swatch() const { return _swatch; }

  /// Returns the field of the code, for tests.
  QLineEdit* field() const { return _field; }

  /// Returns the picker, or nullptr when it was never unfolded.
  ColorPicker* picker() const { return _picker; }

  /// Unfolds or folds the picker.
  void setPickerShown(bool shown);

  /// Makes the control a swatch alone, for a row shared with other settings: the code is
  /// hidden and the picker opens in a popup under the swatch.
  void setCompact(bool compact);

  /// Returns true when the control is a swatch alone.
  bool isCompact() const { return _compact; }

  /// Writes a short text on the swatch, such as the number of a cue, in black or white,
  /// whichever stands out on the colour.
  void setSwatchText(const QString& text);

  /// Returns the text written on the swatch.
  QString swatchText() const;

protected:
  bool eventFilter(QObject* watched, QEvent* event) override;

private:
  /// Returns true when the colour may be made transparent here (see SettingInfo::editableAlpha()).
  bool _alphaEditable();

  QToolButton* _swatch;
  QLineEdit* _field;
  ColorPicker* _picker;
  bool _compact;
};

} // namespace mmp

#endif /* SETTING_CONTROL_H_ */
