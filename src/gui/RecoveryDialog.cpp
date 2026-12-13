/*
 * RecoveryDialog.cpp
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

#include "RecoveryDialog.h"

#include <QDialogButtonBox>
#include <QFileInfo>
#include <QLabel>
#include <QListWidget>
#include <QLocale>
#include <QPushButton>
#include <QRegularExpression>
#include <QVBoxLayout>

namespace mmp {

namespace {

/// Role of the list items that holds the path of the copy; empty for the saved project.
const int COPY_ROLE = Qt::UserRole;
/// Rows of the list shown without scrolling.
const int VISIBLE_ROWS = 8;
/// Width of the dialog, in average characters.
const int WIDTH_CHARACTERS = 70;

/// Returns "12 layers, 5 sources" for the project file @a fileName, or nothing when it cannot be read.
QString describeContents(const QString& fileName)
{
  int layers = 0;
  int sources = 0;
  if (!RecoveryStore::countElements(fileName, &layers, &sources))
    return QString();
  return RecoveryDialog::tr("%n layer(s)", "", layers) + ", " + RecoveryDialog::tr("%n source(s)", "", sources);
}

} // namespace

RecoveryDialog::RecoveryDialog(Mode mode, const QString& projectFile, const QList<RecoveryCopyInfo>& copies,
                               QWidget* parent) :
  QDialog(parent),
  _list(new QListWidget(this)),
  // Closing the window is the safe choice: nothing is lost.
  _choice(LaterChoice)
{
  const QString name = projectFile.isEmpty() ? tr("Untitled") : QFileInfo(projectFile).completeBaseName();
  setWindowTitle(mode == AfterStop ? tr("Recover the project?") : tr("Recover a Backup Copy"));

  QLabel* message = new QLabel(this);
  message->setWordWrap(true);
  message->setText(mode == AfterStop
                   ? tr("MapMap stopped before the latest changes of “%1” were saved. "
                        "Choose the copy to open.").arg(name)
                   : tr("Choose the backup copy of “%1” to open. The project file "
                        "only changes when you save.").arg(name));

  // The copies, the latest first: it is chosen in advance, unless MapMap stopped while opening it.
  int chosenRow = -1;
  for (int i = 0; i < copies.size(); i++)
  {
    const RecoveryCopyInfo& copy = copies.at(i);
    QString text = describeTime(copy.time);
    const QString contents = describeContents(copy.filePath);
    if (!contents.isEmpty())
      text += "    " + contents;
    if (i == 0)
      text += "    " + tr("(latest)");
    if (copy.failedRecovery)
      text += "    " + tr("(MapMap stopped while opening it)");
    QListWidgetItem* item = new QListWidgetItem(text, _list);
    item->setData(COPY_ROLE, copy.filePath);
    if (chosenRow < 0 && !copy.failedRecovery)
      chosenRow = i;
  }
  if (!projectFile.isEmpty() && QFileInfo::exists(projectFile))
  {
    QString text = tr("Saved project, %1").arg(describeTime(QFileInfo(projectFile).lastModified()));
    const QString contents = describeContents(projectFile);
    if (!contents.isEmpty())
      text += "    " + contents;
    QListWidgetItem* item = new QListWidgetItem(text, _list);
    item->setData(COPY_ROLE, QString());
  }
  _list->setCurrentRow(chosenRow < 0 ? 0 : chosenRow);
  _list->setMinimumHeight(_list->sizeHintForRow(0) * VISIBLE_ROWS + 2 * _list->frameWidth());
  _list->setMinimumWidth(fontMetrics().averageCharWidth() * WIDTH_CHARACTERS);

  // "Delete Copies" stands apart, on the left, far from the default button.
  QPushButton* deleteButton = new QPushButton(tr("Delete Copies"), this);
  deleteButton->setAutoDefault(false);
  QDialogButtonBox* buttons = new QDialogButtonBox(this);
  QPushButton* laterButton = buttons->addButton(mode == AfterStop ? tr("Later") : tr("Cancel"),
                                                QDialogButtonBox::RejectRole);
  QPushButton* openButton = buttons->addButton(tr("Open"), QDialogButtonBox::AcceptRole);
  openButton->setDefault(true);
  deleteButton->setToolTip(tr("Delete every backup copy of this project. The project file is kept."));
  laterButton->setToolTip(mode == AfterStop
                          ? tr("Open the saved project and keep the copies: MapMap asks again next time, "
                               "until the project is saved.")
                          : QString());
  connect(openButton, &QPushButton::clicked, this, [this] { choose(OpenChoice); });
  connect(laterButton, &QPushButton::clicked, this, [this] { choose(LaterChoice); });
  connect(deleteButton, &QPushButton::clicked, this, [this] { choose(DeleteChoice); });
  connect(_list, &QListWidget::itemDoubleClicked, this, [this] { choose(OpenChoice); });

  QVBoxLayout* layout = new QVBoxLayout(this);
  layout->addWidget(message);
  layout->addWidget(_list, 1);
  QHBoxLayout* buttonRow = new QHBoxLayout;
  buttonRow->addWidget(deleteButton);
  buttonRow->addStretch(1);
  buttonRow->addWidget(buttons);
  layout->addLayout(buttonRow);
  _list->setFocus();
}

QString RecoveryDialog::chosenCopy() const
{
  const QListWidgetItem* item = _list->currentItem();
  return item ? item->data(COPY_ROLE).toString() : QString();
}

QString RecoveryDialog::describeTime(const QDateTime& time)
{
  const QDateTime local = time.toLocalTime();
  // With the seconds, which tell apart copies made within the same minute: the long format
  // of the locale, without its time zone ("tttt", sometimes in brackets).
  QString format = QLocale().timeFormat(QLocale::LongFormat);
  format.remove(QRegularExpression(QStringLiteral("\\s*[\\(\\[]?t+[\\)\\]]?")));
  const QString clock = QLocale().toString(local.time(), format.trimmed());
  const QDate today = QDate::currentDate();
  if (local.date() == today)
    return tr("today, %1").arg(clock);
  if (local.date() == today.addDays(-1))
    return tr("yesterday, %1").arg(clock);
  return tr("%1, %2").arg(QLocale().toString(local.date(), QLocale::ShortFormat), clock);
}

void RecoveryDialog::choose(Choice choice)
{
  _choice = choice;
  if (choice == LaterChoice)
    reject();
  else
    accept();
}

} // namespace mmp
