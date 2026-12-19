/*
 * FontControl.h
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

#ifndef FONT_CONTROL_H_
#define FONT_CONTROL_H_

#include "SettingControl.h"

#include <QFontDatabase>
#include <QStyledItemDelegate>

class QCompleter;
class QStringListModel;

namespace mmp {

/**
 * Draws the lines of a list of fonts: each name in its font.
 *
 * A font that cannot write its name, such as a font of another script, or a font of symbols,
 * which draws icons in place of the letters, has its name in the font of the interface,
 * followed by a few of its own letters. A name that is not a font of this computer is drawn
 * as any other text. A font is only read when its line
 * is drawn: a computer may have thousands of them.
 */
class FontNameDelegate : public QStyledItemDelegate {
  Q_OBJECT

public:
  /// Creates the delegate.
  explicit FontNameDelegate(QObject* parent = nullptr);

  void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
  QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;

  /// Returns true when the font of that family has every letter of its name, and draws them
  /// as letters (see drawsLatinLetters()).
  static bool writesItsName(const QString& family);

  /// Returns true when a font made for these scripts draws the Latin letters as letters, not
  /// as icons. It must be made for the Latin script: a font of symbols such as Webdings is
  /// not. A font made for symbols too must also have some typographic punctuation, such as a
  /// curly apostrophe, which says so in hasPunctuation: a font that puts its icons in the
  /// place of the letters, such as the dingbats of URW, has only those places.
  static bool drawsLatinLetters(const QList<QFontDatabase::WritingSystem>& systems, bool hasPunctuation);

  /// Returns a few letters that the font of that family has, of the first script it is made
  /// for; empty when it has none of them.
  static QString sampleOf(const QString& family);

protected:
  void initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const override;
};

/**
 * The menu of a Choice whose options are names of fonts (see SettingInfo::fontFamilies()).
 *
 * It is the menu of any Choice, with what the menus of fonts of other software have:
 *  - each name is written in its font;
 *  - the fonts chosen lately come first, above a line; they are kept in the preferences of
 *    the user, and stay at their place in the rest of the menu;
 *  - a part of a name typed in the field lists the fonts whose name holds it, all of them
 *    once the field is emptied: the arrows go through them, Enter takes the one reached, or the first one, and Escape gives back the
 *    font the field had. A name that is not a font is never kept;
 *  - the arrows of the closed field go to the next font of the whole list, as in any menu.
 *
 * For a setting that previews while browsing, the fonts reached in that list are written at
 * once, as those of the open menu are.
 */
class FontControl : public ChoiceControl {
  Q_OBJECT

public:
  /// Most fonts kept among those chosen lately.
  static constexpr int MAX_RECENT_FONTS = 5;

  /// Creates the control.
  FontControl(SettingGroup* root, const QString& path, QWidget* parent = nullptr);

  void refresh() override;

  /// Returns the completer of the names typed in the field.
  QCompleter* completer() const { return _completer; }

  /// Returns the fonts chosen lately, the last one first.
  static QStringList recentFonts();

  /// Puts a font first among those chosen lately.
  static void addRecentFont(const QString& family);

protected:
  QList<SettingOption> menuOptions() const override;
  void menuAboutToOpen() override;
  bool eventFilter(QObject* watched, QEvent* event) override;

private:
  /// Remembers the value before a name is typed or a completion is reached.
  void _startTyping();

  /// Puts back the value and the name the field had before the typing.
  void _cancelTyping();

  /// Returns true while the arrows have reached a font in the list of completions.
  bool _completionReached() const;

  /// Writes the font a few places further in the whole list, without counting it among
  /// those chosen lately.
  void _stepFont(int step);

  /// Lists every font under the field while it is empty: they all hold what is typed.
  void _showAllFonts();

  /// Puts the first completion in the field when what is typed is not the name of a font.
  void _takeFirstCompletion();

  QCompleter* _completer;
  /// The names that the completer looks through: each font once.
  QStringListModel* _names;
  /// Set from the first letter typed until a font is chosen or the typing is cancelled.
  bool _typing;
  /// The value when the typing started.
  QVariant _valueBeforeTyping;
};

}

#endif
