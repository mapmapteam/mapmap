/*
 * RecoveryDialog.h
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

#ifndef RECOVERY_DIALOG_H_
#define RECOVERY_DIALOG_H_

#include <QDialog>

#include "RecoveryStore.h"

QT_BEGIN_NAMESPACE
class QListWidget;
QT_END_NAMESPACE

namespace mmp {

/**
 * Lists the backup copies of a project, the latest first, then the saved project, and asks
 * which one to open. After MapMap stopped before saving, the latest copy is chosen in advance;
 * "Later" opens the saved project and keeps everything. From the File menu, "Cancel" takes the
 * place of "Later". Each button says what it does.
 */
class RecoveryDialog : public QDialog
{
  Q_OBJECT

public:
  /// Why the copies are shown.
  enum Mode
  {
    AfterStop,  ///< MapMap stopped before the changes of the project were saved.
    FromMenu    ///< Asked for from the File menu.
  };

  /// What the person chose.
  enum Choice
  {
    OpenChoice,    ///< Open the copy chosen, or the saved project.
    LaterChoice,   ///< Ask again later (or cancel, from the menu).
    DeleteChoice   ///< Delete the copies of the project.
  };

  /**
   * Shows the @a copies of @a projectFile (an empty string for an untitled project). The
   * saved project is listed after them when its file exists.
   */
  RecoveryDialog(Mode mode, const QString& projectFile, const QList<RecoveryCopyInfo>& copies,
                 QWidget* parent = nullptr);

  /// Returns what the person chose.
  Choice choice() const { return _choice; }

  /// Returns the copy chosen, or an empty string for the saved project.
  QString chosenCopy() const;

  /// Returns how a copy made at @a time is named in the list.
  static QString describeTime(const QDateTime& time);

private:
  void choose(Choice choice);

  QListWidget* _list;
  Choice _choice;
};

} // namespace mmp

#endif /* RECOVERY_DIALOG_H_ */
