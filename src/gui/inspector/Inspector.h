/*
 * Inspector.h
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

#ifndef INSPECTOR_H_
#define INSPECTOR_H_

#include <functional>

#include <QHash>
#include <QList>
#include <QScrollArea>
#include <QSet>
#include <QWidget>

#include "SettingControl.h"

class QLabel;
class QMenu;
class QTabBar;
class QTabWidget;
class QTimer;
class QToolButton;
class QVBoxLayout;

namespace mmp {

/// The label of a row: dragging it moves the value of the row by steps, ten times slower with
/// Ctrl, and on milestones with Shift (see SettingControl::dragStepsBy()).
class InspectorRowLabel : public QWidget {
  Q_OBJECT

public:
  /// Pixels the mouse moves for one step.
  static const int PIXELS_PER_STEP = 1;

  /// Creates the label.
  InspectorRowLabel(const QString& text, QWidget* parent = nullptr);

  /// Sets the control the label adjusts, or nullptr for none.
  void setControl(SettingControl* control);

  /// Returns the text of the label.
  QString text() const { return _text; }

  /// Shows the label pale while its settings do not count; it can still be dragged.
  void setInactive(bool inactive);

  /// Returns true while the label is shown pale.
  bool isInactive() const { return _inactive; }

  QSize sizeHint() const override;

protected:
  void paintEvent(QPaintEvent* event) override;
  void mousePressEvent(QMouseEvent* event) override;
  void mouseMoveEvent(QMouseEvent* event) override;
  void mouseReleaseEvent(QMouseEvent* event) override;
  void mouseDoubleClickEvent(QMouseEvent* event) override;

private:
  QString _text;
  SettingControl* _control;
  int _lastX;
  bool _dragging;
  bool _inactive;
};

/// One row of the inspector: a label, the control of one setting or of several settings
/// sharing the row, and room for the button of a link.
class InspectorRow : public QWidget {
  Q_OBJECT

public:
  /// Width of the column of the labels, in pixels.
  static const int LABEL_WIDTH = 104;

  /// Creates a row for controls already made.
  InspectorRow(const QString& label, const QList<SettingControl*>& controls, QWidget* parent = nullptr);

  /// Returns the controls of the row.
  QList<SettingControl*> controls() const { return _controls; }

  /// Returns the label, for tests.
  InspectorRowLabel* label() const { return _label; }

  /// Hides the label, whose room goes to the controls, and names the row with a short mark
  /// on its colour swatch, such as the number of a cue; an empty text field shows the label
  /// of its setting.
  void showBadge(const QString& badge);

  /// Greys the row out when no setting of it can be changed, and shows pale, but still
  /// editable, the controls of the settings that do not count for now (see Setting::isActive()).
  void updateEnabled();

  /// Returns true when no setting of the row counts for now: the whole row is pale.
  bool isInactive() const { return _inactive; }

  /// Returns the button showing that a setting of the row is linked, for tests.
  QToolButton* linkButton() const { return _linkButton; }

  /// Returns the menu to learn and remove the keys of the settings of the row; nullptr when
  /// no setting of the row can be linked. The caller owns it.
  QMenu* createLinkMenu(QWidget* parent);

  /// Returns the menu of a right click on the row: "Reset to Default", then the links of
  /// createLinkMenu(). The caller owns it.
  QMenu* createContextMenu(QWidget* parent);

  /// Returns true when a setting of the row can be changed and is not at its default value.
  bool canResetToDefault() const;

  /// Sets the settings of the row that can be changed back to their default values, as a double
  /// click on the row does; emits edited() when a value changed.
  void resetToDefault();

signals:
  /// The user changed a value of the row.
  void edited();

protected:
  void mouseDoubleClickEvent(QMouseEvent* event) override;
  void contextMenuEvent(QContextMenuEvent* event) override;

private:
  /// Shows the triggers linked to the settings of the row: the button and the tooltip.
  void _showLinks();

  /// Shows in the tooltip of the row, and of its label after its name, what the settings do,
  /// why they do not count or cannot be changed for now, and the triggers linked to them.
  void _showToolTip();

  InspectorRowLabel* _label;
  QList<SettingControl*> _controls;
  QToolButton* _linkButton;
  QString _description;
  /// Why the settings of the row cannot be changed for now, as shown in its tooltip.
  QString _lockReason;
  /// When the settings of the row that do not count would count, as shown in its tooltip.
  QStringList _inactiveReasons;
  /// The triggers linked to the settings of the row, as shown in its tooltip.
  QStringList _linkLines;
  bool _inactive;
};

/// A group of rows with a title that folds and unfolds it.
class InspectorGroup : public QWidget {
  Q_OBJECT

public:
  /// Creates a group; key names it in the preferences, where its folded state is kept.
  InspectorGroup(const QString& key, const QString& title, bool foldedByDefault, QWidget* parent = nullptr);

  /// Adds a row or a group under the title.
  void addWidget(QWidget* widget);

  /// Returns true when the group is folded.
  bool isFolded() const;

  /// Folds or unfolds the group, and remembers it in the preferences.
  void setFolded(bool folded);

  /// Returns the key of the group in the preferences.
  QString key() const { return _key; }

  /// Shows the title pale while no row of the group counts.
  void setInactive(bool inactive);

  /// Returns true while the title is shown pale.
  bool isInactive() const { return _inactive; }

  /// Returns the key under which the folded state of a group is kept in the preferences.
  static QString preferenceKey(const QString& key);

private:
  QString _key;
  QToolButton* _header;
  QWidget* _body;
  QVBoxLayout* _bodyLayout;
  bool _inactive;
};

/**
 * The rows of one tree of settings, in a scrolling area.
 *
 * A change of structure makes the rows again, once the current event is over, keeping the
 * folded groups; a change of value only shows the new value in its control. Values that
 * come from elsewhere (OSC, MIDI, the canvas) are shown at most ten times per second.
 */
class InspectorPage : public QScrollArea {
  Q_OBJECT

public:
  /// Delay between two showings of values that come from elsewhere, in milliseconds.
  static const int REFRESH_INTERVAL_MS = 100;

  /// Creates the page of the tree whose topmost group is root; key names its groups in the
  /// preferences.
  InspectorPage(SettingGroup* root, const QString& key, QWidget* parent = nullptr);

  /// Titles the group of the tree at path, instead of its id.
  void setGroupLabel(const QString& path, const QString& label);

  /// Puts a widget at the top of the group of the tree at path, made again with the rows:
  /// for what the settings do not show, such as where the cues of a video are. A null
  /// function puts none.
  void setGroupHeader(const QString& path, std::function<QWidget*()> make);

  /// Shows another tree, such as the source a layer now uses; makes the rows again.
  void setRoot(SettingGroup* root);

  /**
   * Shows only the group at path under the root, even if it is hidden from the pages of its
   * tree, such as the settings of an effect under "effect/<id>"; an empty path shows the whole
   * tree. The paths of the controls stay relative to the root, as in OSC, links and projects.
   * Makes the rows again.
   */
  void setFocusGroup(const QString& path);

  /// Returns the group shown alone, or an empty string when the whole tree is shown.
  QString focusGroup() const { return _focusGroup; }

  /// Returns the topmost group of the tree shown.
  SettingGroup* root() const { return _root; }

  /// Adds a row made by hand under the rows of the tree, kept when they are made again.
  /// For what the tree does not describe yet, such as the servers of a Syphon source.
  void addExtraRow(const QString& label, QWidget* widget);

  /// Shows a sentence above the rows, or hides it when text is empty.
  void setNotice(const QString& text);

  /// Returns the sentence shown above the rows.
  QString notice() const;

  /// Returns every control of the page, in the order of the rows.
  QList<SettingControl*> controls() const;

  /// Returns the control of the setting at path, or nullptr.
  SettingControl* control(const QString& path) const;

  /// Returns the row holding the control of the setting at path, or nullptr.
  InspectorRow* row(const QString& path) const;

  /// Returns the groups of the page.
  QList<InspectorGroup*> groups() const { return _groups; }

  /// Sets the function reading the live value of every control, now and after rebuilds.
  void setLiveValueReader(SettingControl::LiveValueReader reader);

  /// Returns how many times the rows were made, for tests.
  int buildCount() const { return _buildCount; }

public slots:
  /// Makes the rows again from the tree, once the current event is over.
  void rebuild();

  /// Shows the current value of the setting, or of the list, at path.
  void refresh(const QString& path);

signals:
  /// The user changed a value in the page.
  void edited();

private:
  /// Makes the rows now.
  void _build();

  /// Makes the rows of the children of group into layout.
  void _buildGroup(SettingGroup* group, QVBoxLayout* layout);

  /// Makes a row for settings sharing it.
  InspectorRow* _buildRow(const QString& label, const QList<Setting*>& settings);

  /// Shows the values waiting to be shown.
  void _showPending();

  /// Greys, ungreys and pales the rows and the groups after a change of value.
  void _updateRows();

  /// Shows the live values of the modulable settings.
  void _showLiveValues();

  SettingGroup* _root;
  QString _focusGroup;
  QString _key;
  QLabel* _notice;
  QWidget* _content;
  QWidget* _extras;
  QVBoxLayout* _rowsLayout;
  QWidget* _rows;
  QList<InspectorGroup*> _groups;
  QList<InspectorRow*> _rowList;
  QHash<QString, SettingControl*> _controls;
  QHash<QString, QString> _groupLabels;
  QHash<QString, std::function<QWidget*()>> _groupHeaders;
  SettingControl::LiveValueReader _liveValueReader;
  QTimer* _refreshTimer;
  QTimer* _liveTimer;
  QSet<QString> _pending;
  bool _rebuildPending;
  int _buildCount;
};

/**
 * The inspector: a header naming the element, a tab per object (the surface of a layer, its
 * media, its effects) and the rows of each object.
 */
class Inspector : public QWidget {
  Q_OBJECT

public:
  /// Creates an empty inspector.
  explicit Inspector(QWidget* parent = nullptr);

  /// Sets the function telling why a setting cannot be changed for now, such as a vertex of a
  /// locked layer, or an empty text when it can. The rows grey such a setting, and their
  /// tooltip gives the reason. By default every setting can be changed.
  static void setLockReason(std::function<QString(const Setting*)> reason);

  /// Returns why a setting cannot be changed for now, or an empty text (see setLockReason()).
  static QString lockReason(const Setting* setting);

  /// Greys and ungreys the rows of every inspector again, when what lockReason() says changed.
  static void refreshEditable();

  /// Gives a widget and its children the colours of MapMap's style sheet: the controls fill
  /// with its white rather than with the highlight colour of the system. A child added later
  /// needs another call.
  static void useMapMapColors(QWidget* widget);

  /// Shows the name of the element and its kind, such as "Video".
  void setHeader(const QString& name, const QString& kind);

  /// Returns the name shown in the header.
  QString headerName() const;

  /// Adds a tab showing a tree of settings; key names its groups in the preferences.
  InspectorPage* addPage(const QString& title, SettingGroup* root, const QString& key);

  /// Removes and deletes every tab.
  void clearPages();

  /// Returns the number of tabs.
  int pageCount() const;

  /// Returns the page of a tab.
  InspectorPage* page(int index) const;

  /// Shows the tab of a page of this inspector.
  void setCurrentPage(InspectorPage* page);

  /// Returns the page of the tab shown.
  InspectorPage* currentPage() const;

  /// Returns the tab bar, for tests.
  QTabBar* tabBar() const;

signals:
  /// The user changed a value in one of the tabs.
  void edited();

private:
  QLabel* _name;
  QLabel* _kind;
  /// The tabs and their pages: the same widget as the other tabs of MapMap, so that they look
  /// the same.
  QTabWidget* _tabs;
};

} // namespace mmp

#endif /* INSPECTOR_H_ */
