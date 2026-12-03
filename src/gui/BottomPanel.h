/*
 * BottomPanel.h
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

#ifndef BOTTOM_PANEL_H_
#define BOTTOM_PANEL_H_

#include <QWidget>

class QStackedWidget;
class QTabBar;
class QToolButton;

namespace mmp {

/**
 * The section under the input and output views: a row of tabs, a page per tab, and, at the
 * right of the tabs, a button that hides or shows the editor above and one that hides the
 * section. The main window decides what these buttons do.
 */
class BottomPanel : public QWidget {
  Q_OBJECT

public:
  explicit BottomPanel(QWidget* parent = nullptr);

  /// Adds a page under a tab; returns the index of the tab.
  int addPage(const QString& title, QWidget* page);

  /// Returns the number of tabs.
  int count() const;

  /// Returns the page shown.
  QWidget* currentPage() const;

  /// Says whether the editor above is shown, which the first button shows.
  void setEditorShown(bool shown);

  /// Returns the button that hides or shows the editor, for tests.
  QToolButton* editorButton() const { return _editorButton; }

  /// Returns the button that hides the section, for tests.
  QToolButton* hideButton() const { return _hideButton; }

signals:
  /// The user asked to hide the editor above (true) or to show it again (false).
  void editorHiddenRequested(bool hidden);

  /// The user asked to hide the section.
  void hideRequested();

private:
  QTabBar* _tabs;
  QStackedWidget* _pages;
  QToolButton* _editorButton;
  QToolButton* _hideButton;
};

} // namespace mmp

#endif /* BOTTOM_PANEL_H_ */
