/*
 * SettingFormat.cpp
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

#include "SettingFormat.h"

#include <algorithm>
#include <cmath>

#include <QCoreApplication>
#include <QRegularExpression>
#include <QStringList>

namespace mmp {

namespace {

/// A step of this size or more shows no decimal.
const double WHOLE_STEP = 1.0;

/// The step of an open number without a usual whole unit.
const double TENTH_STEP = 0.1;

/// Most decimals shown, for the finest steps.
const int MOST_DECIMALS = 4;

/// How far from a whole number a step times a power of ten may be and still count as whole.
const double WHOLE_TOLERANCE = 1e-6;

/// Ten, the base of the decimals.
const double DECIMAL_BASE = 10.0;

/// Number of steps between the bounds when a bounded number gives no step.
const double STEPS_BETWEEN_BOUNDS = 100.0;

/// Seconds in a minute.
const int SECONDS_PER_MINUTE = 60;

/// Width of the minutes and of the seconds in "mm:ss".
const int TIME_FIELD_WIDTH = 2;

/// No-break space, written between a number and most units.
const QChar NO_BREAK_SPACE(0x00A0);

/// Returns the locale without its thousands separators: "1024", not "1,024".
QLocale withoutGroupSeparator(const QLocale& locale)
{
  QLocale plain(locale);
  plain.setNumberOptions(locale.numberOptions() | QLocale::OmitGroupSeparator);
  return plain;
}

/// Returns true for a Number or an Integer.
bool isNumber(const SettingInfo& info)
{
  return info.type() == SettingInfo::Number || info.type() == SettingInfo::Integer;
}

/// Returns the symbol of a unit, without any space.
QString unitSymbol(SettingInfo::Unit unit)
{
  switch (unit) {
  case SettingInfo::Percent: return QStringLiteral("%");
  case SettingInfo::Degrees: return QString(QChar(0x00B0));
  case SettingInfo::Hertz:   return QStringLiteral("Hz");
  case SettingInfo::Seconds: return QStringLiteral("s");
  case SettingInfo::Pixels:  return QStringLiteral("px");
  case SettingInfo::RevolutionsPerMinute: return QStringLiteral("rpm");
  case SettingInfo::PerMinute: return QStringLiteral("/min");
  // A word rather than a symbol: it is translated.
  case SettingInfo::Cells:   return QCoreApplication::translate("SettingFormat", "cells");
  case SettingInfo::NoUnit:  break;
  }
  return QString();
}

} // namespace

double SettingFormat::displayStep(const SettingInfo& info)
{
  const double scale = info.displayScale();
  if (info.step() > 0)
    return info.step() * scale;

  if (info.type() == SettingInfo::Integer)
    return WHOLE_STEP;

  bool hasMinimum = false;
  bool hasMaximum = false;
  const double minimum = info.minimum().toDouble(&hasMinimum);
  const double maximum = info.maximum().toDouble(&hasMaximum);
  if (hasMinimum && hasMaximum && info.minimum().isValid() && info.maximum().isValid()
      && maximum > minimum) {
    // Round the step down to a power of ten, so that it gives a whole number of decimals.
    const double raw = (maximum - minimum) * scale / STEPS_BETWEEN_BOUNDS;
    return std::pow(10.0, std::floor(std::log10(raw)));
  }

  // An open number: whole units for units that are usually whole, tenths otherwise.
  switch (info.unit()) {
  case SettingInfo::Percent:
  case SettingInfo::Degrees:
  case SettingInfo::Pixels:
  case SettingInfo::Cells:
  case SettingInfo::Seconds:
    return WHOLE_STEP;
  default:
    return TENTH_STEP;
  }
}

int SettingFormat::decimals(const SettingInfo& info)
{
  if (info.type() == SettingInfo::Integer)
    return 0;
  // As many decimals as the step needs to be written exactly: 0.1 one, 0.25 two, 0.001
  // three; a step that no number of decimals writes exactly gets the most.
  double step = displayStep(info);
  if (step >= WHOLE_STEP)
    return 0;
  for (int places = 0; places < MOST_DECIMALS; places++) {
    if (std::abs(step - std::round(step)) <= WHOLE_TOLERANCE * std::max(step, WHOLE_STEP))
      return places;
    step *= DECIMAL_BASE;
  }
  return MOST_DECIMALS;
}

QString SettingFormat::unitSuffix(SettingInfo::Unit unit, const QLocale& locale)
{
  // Positions and sizes are in pixels all over MapMap: no need to say it.
  if (unit == SettingInfo::Pixels)
    return QString();
  const QString symbol = unitSymbol(unit);
  if (symbol.isEmpty())
    return symbol;
  // Degrees stick to the number in every language; a percent sign too, except in French.
  if (unit == SettingInfo::Degrees)
    return symbol;
  if (unit == SettingInfo::Percent && locale.language() != QLocale::French)
    return symbol;
  return NO_BREAK_SPACE + symbol;
}

QString SettingFormat::formatNumber(double displayValue, const SettingInfo& info,
                                    const QLocale& anyLocale)
{
  const QLocale locale = withoutGroupSeparator(anyLocale);
  const int places = decimals(info);
  if (info.unit() == SettingInfo::Seconds)
    return formatTime(displayValue, places, locale);

  QString text = locale.toString(displayValue, 'f', places);
  // Never show "-0".
  if (text.startsWith(locale.negativeSign())) {
    const QString zero = locale.toString(0.0, 'f', places);
    if (text.mid(locale.negativeSign().size()) == zero)
      text = zero;
  }
  return text + unitSuffix(info.unit(), locale);
}

QString SettingFormat::formatTime(double seconds, int decimals, const QLocale& anyLocale)
{
  const QLocale locale = withoutGroupSeparator(anyLocale);
  const bool negative = seconds < 0;
  const double magnitude = std::fabs(seconds);
  const int minutes = int(magnitude) / SECONDS_PER_MINUTE;
  const double rest = magnitude - minutes * SECONDS_PER_MINUTE;

  const QString minuteText = QStringLiteral("%1").arg(minutes, TIME_FIELD_WIDTH, 10, QChar('0'));
  QString secondText = locale.toString(rest, 'f', decimals);
  const int wholeWidth = decimals > 0 ? TIME_FIELD_WIDTH + 1 + decimals : TIME_FIELD_WIDTH;
  while (secondText.size() < wholeWidth)
    secondText.prepend(QChar('0'));
  return (negative ? locale.negativeSign() : QString()) + minuteText + QChar(':') + secondText;
}

bool SettingFormat::parseNumber(const QString& text, const SettingInfo& info, double* displayValue,
                                const QLocale& locale)
{
  QString clean = text.trimmed();
  if (clean.isEmpty())
    return false;

  // Take off the unit and the spaces, whichever way they were typed.
  const QString symbol = unitSymbol(info.unit());
  if (!symbol.isEmpty() && clean.endsWith(symbol, Qt::CaseInsensitive))
    clean.chop(symbol.size());
  clean.remove(QRegularExpression(QStringLiteral("\\s")));
  clean.remove(NO_BREAK_SPACE);
  // A comma or a point always separates the decimals, even in a language that groups
  // thousands with one of them: nobody types a thousands separator in a small field.
  const QString group = locale.groupSeparator();
  if (group != QStringLiteral(",") && group != QStringLiteral("."))
    clean.remove(group);
  // Accept the decimal separator of the locale, a comma and a point.
  clean.replace(locale.decimalPoint(), QStringLiteral("."));
  clean.replace(QChar(','), QChar('.'));
  clean.replace(locale.negativeSign(), QStringLiteral("-"));

  bool ok = false;
  double value = 0.0;
  if (clean.contains(QChar(':'))) {
    // Minutes and seconds.
    const QStringList parts = clean.split(QChar(':'));
    if (parts.size() != 2)
      return false;
    bool minutesOk = false;
    bool secondsOk = false;
    const double minutes = parts.at(0).toDouble(&minutesOk);
    const double seconds = parts.at(1).toDouble(&secondsOk);
    if (!minutesOk || !secondsOk || seconds < 0)
      return false;
    const double sign = parts.at(0).startsWith(QChar('-')) ? -1.0 : 1.0;
    value = minutes * SECONDS_PER_MINUTE + sign * seconds;
    ok = true;
  } else {
    value = clean.toDouble(&ok);
  }
  if (!ok || !std::isfinite(value))
    return false;

  if (!isNumber(info) && info.type() != SettingInfo::Point && info.type() != SettingInfo::Range)
    return false;
  *displayValue = value;
  return true;
}

namespace {

/// Returns texts joined as a list ending with "or": "A", "A or B", "A, B or C".
QString orList(const QStringList& texts)
{
  if (texts.size() <= 1)
    return texts.value(0);
  QString head = texts.first();
  for (int i = 1; i < texts.size() - 1; i++)
    head = SettingFormat::tr("%1, %2", "A list of choices").arg(head, texts.at(i));
  return SettingFormat::tr("%1 or %2", "The last of a list of choices").arg(head, texts.last());
}

/// Returns what a condition asks of the setting read, as the end of "Used when <label> is …".
QString conditionText(const SettingCondition& condition, const SettingInfo& read, const QLocale& locale)
{
  if (read.type() == SettingInfo::Boolean)
    return condition.values.value(0).toBool() ? SettingFormat::tr("on") : SettingFormat::tr("off");

  if (!condition.values.isEmpty()) {
    const QList<SettingOption> options = read.options();
    QStringList labels;
    for (const QVariant& value : condition.values) {
      QString label = value.toString();
      for (const SettingOption& option : options) {
        if (option.id == label)
          label = option.label;
      }
      labels << label;
    }
    return orList(labels);
  }

  // Bounds, written as the inspector shows the value.
  auto shown = [&read, &locale](const QVariant& bound) {
    return SettingFormat::formatNumber(bound.toDouble() * read.displayScale(), read, locale);
  };
  QStringList bounds;
  if (condition.minimum.isValid())
    bounds << SettingFormat::tr("at least %1").arg(shown(condition.minimum));
  if (condition.above.isValid())
    bounds << SettingFormat::tr("above %1").arg(shown(condition.above));
  if (condition.maximum.isValid())
    bounds << SettingFormat::tr("at most %1").arg(shown(condition.maximum));
  if (condition.below.isValid())
    bounds << SettingFormat::tr("below %1").arg(shown(condition.below));
  QString text = bounds.value(0);
  for (int i = 1; i < bounds.size(); i++)
    text = SettingFormat::tr("%1 and %2", "Two bounds of a value").arg(text, bounds.at(i));
  return text;
}

} // namespace

QStringList SettingFormat::inactiveReasons(const Setting* setting, const QLocale& locale)
{
  QStringList reasons;
  const SettingGroup* group = setting ? setting->parent() : nullptr;
  if (!group)
    return reasons;
  for (const SettingCondition& condition : setting->info().activeConditions()) {
    const Setting* read = group->find(condition.settingId);
    if (!read || read == setting || condition.accepts(read->value()))
      continue;
    reasons << tr("Used when %1 is %2.", "Why a setting is greyed: the name of another setting and its value")
               .arg(read->info().label(), conditionText(condition, read->info(), locale));
  }
  return reasons;
}

} // namespace mmp
