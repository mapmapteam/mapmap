/*
 * BottomPanel.cpp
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

#include "BottomPanel.h"

#include <QHBoxLayout>
#include <QStackedWidget>
#include <QTabBar>
#include <QToolButton>
#include <QVBoxLayout>

namespace mmp {

namespace {

/// Margins around the tabs and the pages, in pixels.
const int PANEL_MARGIN = 4;

/// Space between the tabs and the page, in pixels.
const int PANEL_SPACING = 2;

/// Text of the button that hides the editor: an arrow up, the section grows to the top.
const QString HIDE_EDITOR_TEXT = QStringLiteral("⤒"); // ⤒

/// Text of the button that shows the editor again: an arrow down.
const QString SHOW_EDITOR_TEXT = QStringLiteral("⤓"); // ⤓

/// Text of the button that hides the section: a cross.
const QString HIDE_SECTION_TEXT = QStringLiteral("✕"); // ✕

} // namespace

BottomPanel::BottomPanel(QWidget* parent)
  : QWidget(parent),
    _tabs(new QTabBar(this)),
    _pages(new QStackedWidget(this)),
    _editorButton(new QToolButton(this)),
    _hideButton(new QToolButton(this))
{
  setObjectName(QStringLiteral("bottomPanel"));

  _tabs->setExpanding(false);
  _tabs->setDrawBase(false);
  connect(_tabs, &QTabBar::currentChanged, _pages, &QStackedWidget::setCurrentIndex);

  _editorButton->setAutoRaise(true);
  _editorButton->setCheckable(true);
  connect(_editorButton, &QToolButton::toggled, this, [this](bool hidden) {
    setEditorShown(!hidden);
    emit editorHiddenRequested(hidden);
  });
  setEditorShown(true);

  _hideButton->setAutoRaise(true);
  _hideButton->setText(HIDE_SECTION_TEXT);
  _hideButton->setToolTip(tr("Hide this section"));
  _hideButton->setAccessibleName(tr("Hide this section"));
  connect(_hideButton, &QToolButton::clicked, this, &BottomPanel::hideRequested);

  QHBoxLayout* header = new QHBoxLayout;
  header->setContentsMargins(0, 0, 0, 0);
  header->addWidget(_tabs);
  header->addStretch(1);
  header->addWidget(_editorButton);
  header->addWidget(_hideButton);

  QVBoxLayout* layout = new QVBoxLayout(this);
  layout->setContentsMargins(PANEL_MARGIN, PANEL_MARGIN, PANEL_MARGIN, PANEL_MARGIN);
  layout->setSpacing(PANEL_SPACING);
  layout->addLayout(header);
  layout->addWidget(_pages, 1);
}

int BottomPanel::addPage(const QString& title, QWidget* page)
{
  _pages->addWidget(page);
  return _tabs->addTab(title);
}

int BottomPanel::count() const
{
  return _tabs->count();
}

QWidget* BottomPanel::currentPage() const
{
  return _pages->currentWidget();
}

void BottomPanel::setEditorShown(bool shown)
{
  const QString text = shown ? tr("Hide the editor above") : tr("Show the editor above");
  _editorButton->blockSignals(true);
  _editorButton->setChecked(!shown);
  _editorButton->blockSignals(false);
  _editorButton->setText(shown ? HIDE_EDITOR_TEXT : SHOW_EDITOR_TEXT);
  _editorButton->setToolTip(text);
  _editorButton->setAccessibleName(text);
}

} // namespace mmp
