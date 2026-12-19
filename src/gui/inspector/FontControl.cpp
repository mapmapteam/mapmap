/*
 * FontControl.cpp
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

#include "FontControl.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QCompleter>
#include <QFontDatabase>
#include <QHash>
#include <QKeyEvent>
#include <QLineEdit>
#include <QPainter>
#include <QRawFont>
#include <QSettings>
#include <QStringListModel>
#include <QStyle>

namespace mmp {

namespace {

/// Key of the fonts chosen lately in the preferences of the user.
const QString RECENT_FONTS_KEY = QStringLiteral("inspector/recentFonts");

/// Group of the fonts chosen lately: the menu draws a line under them.
const QString RECENT_FONTS_GROUP = QStringLiteral("recent");

/// What a menu gives as the description of a line between two groups.
const QString SEPARATOR_DESCRIPTION = QStringLiteral("separator");

/// Width of the open menu and of the list of completions, in pixels: wide enough for a
/// long name in a wide font, whatever the width of the panel.
const int FONT_MENU_WIDTH = 280;

/// Height of a line, as a multiple of the height of the font of the interface: the same for
/// every font, with room for those that are taller.
const double ROW_HEIGHT_FACTOR = 1.5;

/// Height of a line between two groups, in pixels.
const int SEPARATOR_HEIGHT = 7;

/// Opacity of the line between two groups, drawn in the colour of the text.
const double SEPARATOR_OPACITY = 0.3;

/// Space between a name and the letters of its font shown after it, in pixels.
const int SAMPLE_GAP = 10;

/// Narrowest space worth drawing the letters of a font in, in pixels.
const int MIN_SAMPLE_WIDTH = 20;

/// Most completions shown at once under the field.
const int MAX_COMPLETIONS_SHOWN = 10;

/// Most lines of the open menu shown at once: more than in the other menus, a computer has
/// many fonts.
const int MAX_FONTS_SHOWN = 20;

/// Fonts that Page Up and Page Down go over at once in the closed field.
const int PAGE_STEP = 10;

/// Name of the lists of fonts, for the style sheet.
const QString FONT_LIST_NAME = QStringLiteral("fontList");

/// Punctuation that a font of letters has past the first 256 characters: a curly apostrophe,
/// a dash, the euro sign. A font that draws icons in place of the letters has none of them.
const QList<char32_t> TYPOGRAPHIC_PUNCTUATION = { 0x2019, 0x2013, 0x20AC };

/// Returns true for a line between two groups of a menu.
bool isSeparator(const QModelIndex& index)
{
  return index.data(Qt::AccessibleDescriptionRole).toString() == SEPARATOR_DESCRIPTION;
}

/// Returns the font of a family, at the size of another font.
QFont fontOf(const QString& family, const QFont& sized)
{
  QFont font(sized);
  font.setFamily(family);
  return font;
}

}

// ---------------------------------------------------------------------------------------------
// FontNameDelegate

FontNameDelegate::FontNameDelegate(QObject* parent)
  : QStyledItemDelegate(parent)
{
}

bool FontNameDelegate::writesItsName(const QString& family)
{
  // Reading a font takes a few milliseconds: asked once for each.
  static QHash<QString, bool> known;
  const auto found = known.constFind(family);
  if (found != known.constEnd())
    return found.value();

  const QRawFont font = QRawFont::fromFont(QFont(family));
  bool writes = font.isValid();
  for (const QChar& letter : family)
    if (writes && !letter.isSpace() && !font.supportsCharacter(letter))
      writes = false;
  if (writes) {
    bool hasPunctuation = false;
    for (const char32_t mark : TYPOGRAPHIC_PUNCTUATION)
      hasPunctuation = hasPunctuation || font.supportsCharacter(mark);
    writes = drawsLatinLetters(QFontDatabase::writingSystems(family), hasPunctuation);
  }
  known.insert(family, writes);
  return writes;
}

bool FontNameDelegate::drawsLatinLetters(const QList<QFontDatabase::WritingSystem>& systems,
                                         bool hasPunctuation)
{
  if (!systems.contains(QFontDatabase::Latin))
    return false;
  return hasPunctuation || !systems.contains(QFontDatabase::Symbol);
}

QString FontNameDelegate::sampleOf(const QString& family)
{
  static QHash<QString, QString> known;
  const auto found = known.constFind(family);
  if (found != known.constEnd())
    return found.value();

  QString sample;
  const QRawFont font = QRawFont::fromFont(QFont(family));
  const QList<QFontDatabase::WritingSystem> systems = QFontDatabase::writingSystems(family);
  for (const QFontDatabase::WritingSystem system : systems) {
    if (!font.isValid() || system == QFontDatabase::Any)
      continue;
    const QList<uint> letters = QFontDatabase::writingSystemSample(system).toUcs4();
    QList<uint> written;
    for (const uint letter : letters)
      if (font.supportsCharacter(letter))
        written << letter;
    sample = QString::fromUcs4(reinterpret_cast<const char32_t*>(written.constData()), written.size());
    if (!sample.isEmpty())
      break;
  }
  known.insert(family, sample);
  return sample;
}

void FontNameDelegate::initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const
{
  QStyledItemDelegate::initStyleOption(option, index);
  // The line reached is already shown by its colours; the frame of the focus would tint it.
  option->state &= ~QStyle::State_HasFocus;
  const QString family = index.data(Qt::DisplayRole).toString();
  if (QFontDatabase::hasFamily(family) && writesItsName(family)) {
    option->font = fontOf(family, option->font);
    option->fontMetrics = QFontMetrics(option->font);
  }
}

void FontNameDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option,
                             const QModelIndex& index) const
{
  if (isSeparator(index)) {
    QColor line = option.palette.color(QPalette::Text);
    line.setAlphaF(SEPARATOR_OPACITY);
    const int y = option.rect.center().y();
    painter->save();
    painter->setPen(line);
    painter->drawLine(option.rect.left(), y, option.rect.right(), y);
    painter->restore();
    return;
  }

  // The name: in its font when the font has its letters (see initStyleOption()).
  QStyledItemDelegate::paint(painter, option, index);

  // A font that cannot write its name shows a few of its letters after it.
  const QString family = index.data(Qt::DisplayRole).toString();
  if (!QFontDatabase::hasFamily(family) || writesItsName(family))
    return;
  const QString sample = sampleOf(family);
  if (sample.isEmpty())
    return;

  QStyleOptionViewItem named(option);
  initStyleOption(&named, index);
  const QWidget* widget = option.widget;
  const QStyle* style = widget ? widget->style() : QApplication::style();
  const int margin = style->pixelMetric(QStyle::PM_FocusFrameHMargin, &named, widget) + 1;
  QRect space = style->subElementRect(QStyle::SE_ItemViewItemText, &named, widget);
  space.setLeft(space.left() + margin + named.fontMetrics.horizontalAdvance(named.text) + SAMPLE_GAP);
  if (space.width() < MIN_SAMPLE_WIDTH)
    return;

  // Drawn by the style, as the name is: the colours of a style sheet are not in the palette.
  QStyleOptionViewItem sampled(named);
  sampled.rect = QRect(space.left(), option.rect.top(), space.width(), option.rect.height());
  sampled.text = sample;
  sampled.font = fontOf(family, named.font);
  sampled.fontMetrics = QFontMetrics(sampled.font);
  sampled.textElideMode = Qt::ElideRight;
  sampled.features = QStyleOptionViewItem::HasDisplay;
  style->drawControl(QStyle::CE_ItemViewItem, &sampled, painter, widget);
}

QSize FontNameDelegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const
{
  // Never from the font of the line: a list asks for the size of every line, and that would
  // read every font of the computer.
  if (isSeparator(index))
    return QSize(FONT_MENU_WIDTH, SEPARATOR_HEIGHT);
  return QSize(FONT_MENU_WIDTH, qRound(option.fontMetrics.height() * ROW_HEIGHT_FACTOR));
}

// ---------------------------------------------------------------------------------------------
// FontControl

FontControl::FontControl(SettingGroup* root, const QString& path, QWidget* parent)
  : ChoiceControl(root, path, parent),
    _completer(nullptr),
    _names(new QStringListModel(this)),
    _typing(false)
{
  QComboBox* box = menu();
  // A name may be typed, but only the names of the menu are kept.
  box->setEditable(true);
  box->setInsertPolicy(QComboBox::NoInsert);
  box->setItemDelegate(new FontNameDelegate(box));
  box->setMaxVisibleItems(MAX_FONTS_SHOWN);
  box->view()->setObjectName(FONT_LIST_NAME);
  box->view()->setMinimumWidth(FONT_MENU_WIDTH);
  box->view()->setTextElideMode(Qt::ElideRight);

  // The fonts whose name holds what is typed, in a list under the field.
  _completer = new QCompleter(_names, this);
  _completer->setCompletionMode(QCompleter::PopupCompletion);
  _completer->setFilterMode(Qt::MatchContains);
  _completer->setCaseSensitivity(Qt::CaseInsensitive);
  _completer->setMaxVisibleItems(MAX_COMPLETIONS_SHOWN);
  box->setCompleter(_completer);
  QAbstractItemView* completions = _completer->popup();
  completions->setObjectName(FONT_LIST_NAME);
  completions->setItemDelegate(new FontNameDelegate(completions));
  completions->setMinimumWidth(FONT_MENU_WIDTH);
  // After the completer's own filter, so that Escape is seen here first.
  completions->installEventFilter(this);
  box->lineEdit()->installEventFilter(this);

  connect(box->lineEdit(), &QLineEdit::textEdited, this, [this](const QString& typed) {
    _startTyping();
    // The field hides its list when it is emptied; asked once it has done so.
    if (typed.isEmpty())
      QMetaObject::invokeMethod(this, [this]() { _showAllFonts(); }, Qt::QueuedConnection);
  });
  connect(_completer, QOverload<const QString&>::of(&QCompleter::highlighted), this,
          [this](const QString& family) {
    Setting* current = setting();
    if (!current || !current->info().previewsWhileBrowsing())
      return;
    _startTyping();
    preview(family);
  });
  connect(box->lineEdit(), &QLineEdit::returnPressed, this, [this]() {
    _takeFirstCompletion();
  });
  // The menu, asked first, has chosen the font when what is typed is its name. A completion
  // reached with the arrows is chosen by the completer, a moment later.
  connect(box->lineEdit(), &QLineEdit::editingFinished, this, [this]() {
    if (_typing && !_completionReached())
      _cancelTyping();
  });
  // After the menu has written the font chosen.
  connect(box, QOverload<int>::of(&QComboBox::activated), this, [this](int index) {
    const QString family = optionIds().value(index);
    if (!family.isEmpty())
      addRecentFont(family);
    _typing = false;
    refresh();
  });

  refresh();
}

void FontControl::refresh()
{
  // Filling the menu again would erase what is being typed.
  if (_typing)
    return;
  ChoiceControl::refresh();

  QStringList names;
  for (const SettingOption& option : ChoiceControl::menuOptions())
    names << option.label;
  if (names != _names->stringList())
    _names->setStringList(names);
}

QStringList FontControl::recentFonts()
{
  return QSettings().value(RECENT_FONTS_KEY).toStringList();
}

void FontControl::addRecentFont(const QString& family)
{
  if (family.isEmpty())
    return;
  QStringList families = recentFonts();
  families.removeAll(family);
  families.prepend(family);
  while (families.size() > MAX_RECENT_FONTS)
    families.removeLast();
  QSettings().setValue(RECENT_FONTS_KEY, families);
}

QList<SettingOption> FontControl::menuOptions() const
{
  const QList<SettingOption> options = ChoiceControl::menuOptions();
  // The fonts chosen lately that the setting still offers, then every font at its place.
  QList<SettingOption> ordered;
  const QStringList recent = recentFonts();
  for (const QString& family : recent)
    for (const SettingOption& option : options)
      if (option.id == family) {
        SettingOption copy = option;
        copy.group = RECENT_FONTS_GROUP;
        ordered << copy;
        break;
      }
  ordered += options;
  return ordered;
}

void FontControl::menuAboutToOpen()
{
  // The menu starts from the font the field had, not from one reached while typing.
  if (_typing)
    _cancelTyping();
}

bool FontControl::eventFilter(QObject* watched, QEvent* event)
{
  const bool key = event->type() == QEvent::KeyPress || event->type() == QEvent::ShortcutOverride;
  const bool field = watched == menu()->lineEdit() || (_completer && watched == _completer->popup());
  if (_typing && key && field && static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape) {
    // Kept from the shortcuts of the window: Escape first gives back the font.
    event->accept();
    if (event->type() == QEvent::KeyPress)
      _cancelTyping();
    return true;
  }

  // The arrows of the closed field go to the next font of the whole list. Left to the menu,
  // they would stop among the fonts chosen lately, which come first.
  if (event->type() == QEvent::KeyPress && watched == menu()->lineEdit()) {
    const QKeyEvent* pressed = static_cast<QKeyEvent*>(event);
    int step = 0;
    switch (pressed->key()) {
    case Qt::Key_Up: step = -1; break;
    case Qt::Key_Down: step = 1; break;
    case Qt::Key_PageUp: step = -PAGE_STEP; break;
    case Qt::Key_PageDown: step = PAGE_STEP; break;
    default: break;
    }
    if (step != 0 && pressed->modifiers() == Qt::NoModifier) {
      _stepFont(step);
      return true;
    }
  }
  return ChoiceControl::eventFilter(watched, event);
}

void FontControl::_startTyping()
{
  Setting* current = setting();
  if (_typing || !current)
    return;
  _typing = true;
  _valueBeforeTyping = current->value();
}

void FontControl::_cancelTyping()
{
  _typing = false;
  _completer->popup()->hide();
  preview(_valueBeforeTyping);
  refresh();
}

bool FontControl::_completionReached() const
{
  const QAbstractItemView* completions = _completer->popup();
  return completions->isVisible() && completions->currentIndex().isValid();
}

void FontControl::_stepFont(int step)
{
  Setting* current = setting();
  if (!current)
    return;
  if (_typing)
    _cancelTyping();
  const QList<SettingOption> options = ChoiceControl::menuOptions();
  if (options.isEmpty())
    return;
  const QString value = current->value().toString();
  int index = -1;
  for (int i = 0; i < options.size() && index < 0; i++)
    if (options.at(i).id == value)
      index = i;
  // A font that the list lacks: the first one, whatever the direction.
  const int next = index < 0 ? 0 : qBound(0, index + step, int(options.size()) - 1);
  if (next != index)
    write(options.at(next).id);
}

void FontControl::_showAllFonts()
{
  if (!_typing || !menu()->lineEdit()->text().isEmpty())
    return;
  _completer->setCompletionPrefix(QString());
  _completer->complete();
}

void FontControl::_takeFirstCompletion()
{
  QLineEdit* field = menu()->lineEdit();
  const QString typed = field->text();
  // Nothing to complete: the name of a font, or a completion reached with the arrows.
  if (!_typing || typed.isEmpty() || menu()->findText(typed, Qt::MatchFixedString) >= 0)
    return;
  if (_completionReached())
    return;
  _completer->setCompletionPrefix(typed);
  if (!_completer->setCurrentRow(0))
    return;
  field->setText(_completer->currentCompletion());
}

}
