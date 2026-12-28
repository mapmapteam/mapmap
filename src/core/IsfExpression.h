/*
 * IsfExpression.h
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

#ifndef ISF_EXPRESSION_H_
#define ISF_EXPRESSION_H_

#include <QCoreApplication>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

namespace mmp {

/**
 * A small calculation of an ISF header, such as the size of a pass: "floor($WIDTH/4.0)".
 *
 * It has numbers, variables written with a dollar sign ($WIDTH, $HEIGHT, or the name of an
 * input), the four operations, parentheses, and the functions floor, ceil, round and abs of
 * one value, min and max of two. That is every calculation of the files of Vidvox
 * (github.com/Vidvox/ISF-Files). It is read once, then computed whenever its variables change.
 */
class IsfExpression
{
  Q_DECLARE_TR_FUNCTIONS(IsfExpression)

public:
  /// An empty expression: none was given.
  IsfExpression() {}

  /// Returns an expression that is always value.
  static IsfExpression constant(double value);

  /**
   * Reads an expression. Returns an empty expression, and the reason in error, when the text
   * cannot be read or names a variable that is not in variables (names without the dollar sign).
   */
  static IsfExpression parse(const QString& text, const QStringList& variables, QString* error);

  /// True when no expression was given.
  bool isEmpty() const { return _program.isEmpty(); }

  /// Returns the text read, or the number of a constant.
  QString text() const { return _text; }

  /// Returns the variables the expression reads, without the dollar sign.
  QStringList variables() const { return _variables; }

  /// Computes the expression; a variable missing from values counts as 0. An empty
  /// expression gives 0.
  double evaluate(const QHash<QString, double>& values) const;

private:
  /// One step of the calculation, in the order a stack computes it (postfix).
  struct Step
  {
    enum Kind { Number, Variable, Add, Subtract, Multiply, Divide, Negate, Floor, Ceil, Round, Abs, Min, Max };
    Kind kind = Number;
    double number = 0;
    QString variable;
  };

  class Parser;

  QString _text;
  QStringList _variables;
  QList<Step> _program;
};

} // namespace mmp

#endif /* ISF_EXPRESSION_H_ */
