/*
 * LinksWindow.cpp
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

#include "LinksWindow.h"

#include <QComboBox>
#include <QHeaderView>
#include <QLabel>
#include <QTableWidget>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include "MappingManager.h"

namespace mmp {

namespace {

/// Size of the window when first shown, in pixels.
const int WINDOW_WIDTH = 640;
const int WINDOW_HEIGHT = 320;

/// Margins of the content of the window, in pixels.
const int WINDOW_MARGIN = 8;

/// Colour of the row of a link whose trigger just arrived.
const QColor LIT_ROW_COLOR(0x3d, 0xae, 0xe9);

/// The actions offered for a link, in the order of the menu, if its trigger can have them.
const LinkAction ACTIONS[] = { LinkAction::Follow, LinkAction::Toggle, LinkAction::SwitchOn, LinkAction::SwitchOff,
                               LinkAction::StepUp, LinkAction::StepDown, LinkAction::Relative };

} // namespace

LinksWindow::LinksWindow(MappingManager* manager, QWidget* parent)
  : QWidget(parent, Qt::Window),
    _manager(manager),
    _unusable(new QLabel(this)),
    _empty(new QLabel(this)),
    _table(new QTableWidget(this))
{
  setWindowTitle(tr("Links"));
  resize(WINDOW_WIDTH, WINDOW_HEIGHT);

  QVBoxLayout* layout = new QVBoxLayout(this);
  layout->setContentsMargins(WINDOW_MARGIN, WINDOW_MARGIN, WINDOW_MARGIN, WINDOW_MARGIN);

  _empty->setText(tr("No link yet. Choose Edit > Keyboard Learn, click a control, then press a key; "
                     "or Edit > MIDI Learn, click a control, then move a control of a MIDI device."));
  _empty->setWordWrap(true);
  layout->addWidget(_empty);

  _unusable->setWordWrap(true);
  layout->addWidget(_unusable);

  _table->setColumnCount(ColumnCount);
  _table->setHorizontalHeaderLabels({ tr("Trigger"), tr("Device"), tr("Element"), tr("Setting"), tr("Action"), QString() });
  _table->verticalHeader()->hide();
  _table->setEditTriggers(QAbstractItemView::NoEditTriggers);
  _table->setSelectionBehavior(QAbstractItemView::SelectRows);
  _table->horizontalHeader()->setSectionResizeMode(ElementColumn, QHeaderView::Stretch);
  _table->horizontalHeader()->setSectionResizeMode(SettingColumn, QHeaderView::Stretch);
  layout->addWidget(_table, 1);

  // Later: the list is made again, which deletes the menu or the button that changed it.
  connect(&_manager->links(), &LinkTable::changed, this, &LinksWindow::refresh, Qt::QueuedConnection);
  refresh();
}

void LinksWindow::showEvent(QShowEvent* event)
{
  refresh();
  QWidget::showEvent(event);
}

void LinksWindow::refresh()
{
  const QList<Link>& links = _manager->links().links();
  const int unusable = int(_manager->unusableLinks().size());
  _unusable->setText(tr("%n link(s) of the project file cannot be used by this version of MapMap: "
                        "an element or a setting is missing, or the link comes from a later version. "
                        "They do nothing, and they are kept in the file.", "", unusable));
  _unusable->setVisible(unusable > 0);
  _empty->setVisible(links.isEmpty());
  _table->setVisible(!links.isEmpty());
  _table->setRowCount(links.size());

  for (int row = 0; row < links.size(); ++row) {
    const Link& link = links.at(row);
    const Element::ptr element = _manager->linkTargetElement(link.target);
    const Setting* setting = _manager->linkTargetSetting(link.target);

    // A link to a deleted element does nothing until the deletion is undone.
    const QString elementName = element ? element->getName() : tr("(deleted)");
    const QString settingName = linkSettingLabel(link.target, setting);

    const QStringList texts = { link.trigger.text(), link.trigger.kindText(), elementName, settingName };
    for (int column = 0; column < texts.size(); ++column) {
      QTableWidgetItem* item = new QTableWidgetItem(texts.at(column));
      item->setFlags(element ? Qt::ItemIsEnabled | Qt::ItemIsSelectable : Qt::ItemIsSelectable);
      _table->setItem(row, column, item);
    }

    // A link toggles its setting, or always turns it on, or off; a MIDI control may also give
    // its position.
    QComboBox* action = new QComboBox(_table);
    for (LinkAction choice : ACTIONS) {
      // Without its element, the setting is unknown: every action of the trigger is offered.
      if (canTriggerAction(link.trigger, choice)
          && (!setting || canTargetAction(setting, link.target.component, choice)))
        action->addItem(linkActionText(choice, setting, link.target.component), int(choice));
    }
    action->setCurrentIndex(action->findData(int(link.action)));
    action->setEnabled(bool(element));
    connect(action, &QComboBox::activated, this, [this, link, action]() {
      const int index = _manager->links().indexOf(link.trigger);
      _manager->links().setAction(index, LinkAction(action->currentData().toInt()));
    });
    _table->setCellWidget(row, ActionColumn, action);

    QToolButton* remove = new QToolButton(_table);
    remove->setText(tr("Remove"));
    remove->setToolTip(tr("Remove this link"));
    connect(remove, &QToolButton::clicked, this, [this, link]() {
      // The index of the link may have changed since the list was shown.
      const int index = _manager->links().indexOf(link.trigger);
      _manager->links().removeAt(index);
    });
    _table->setCellWidget(row, RemoveColumn, remove);
  }
  for (int row = 0; row < links.size(); ++row)
    _paintRow(row, isLit(row));
  _table->resizeColumnToContents(TriggerColumn);
  _table->resizeColumnToContents(KindColumn);
  _table->resizeColumnToContents(ActionColumn);
  _table->resizeColumnToContents(RemoveColumn);
}

bool LinksWindow::isLit(int index) const
{
  const QList<Link>& links = _manager->links().links();
  return index >= 0 && index < links.size() && _lit.contains(links.at(index).trigger);
}

void LinksWindow::flash(int index)
{
  const QList<Link>& links = _manager->links().links();
  if (index < 0 || index >= links.size())
    return;
  const LinkTrigger trigger = links.at(index).trigger;
  // A knob turned sends many messages: the row stays lit for the first one.
  if (_lit.contains(trigger))
    return;
  _lit << trigger;
  _paintRow(index, true);
  QTimer::singleShot(FLASH_MS, this, [this, trigger]() {
    _lit.removeOne(trigger);
    const int row = _manager->links().indexOf(trigger);
    if (row >= 0)
      _paintRow(row, isLit(row));
  });
}

void LinksWindow::_paintRow(int index, bool lit)
{
  for (int column = 0; column < _table->columnCount(); ++column) {
    if (QTableWidgetItem* item = _table->item(index, column))
      item->setBackground(lit ? QBrush(LIT_ROW_COLOR) : QBrush());
  }
}

} // namespace mmp
