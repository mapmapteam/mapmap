/*
 * IsfExpression.cpp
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

#include "IsfExpression.h"

#include <QVector>

#include <algorithm>
#include <cmath>
#include <iterator>

namespace mmp {

namespace {

/// The functions of an expression, with the number of values each one takes.
struct FunctionName
{
  const char* name;
  int nArguments;
};
const FunctionName FUNCTIONS[] = {
  { "floor", 1 }, { "ceil", 1 }, { "round", 1 }, { "abs", 1 }, { "min", 2 }, { "max", 2 },
};

/// Deepest nesting of parentheses read: deeper, a file written by hand is refused rather
/// than exhausting the stack.
const int MAX_DEPTH = 64;

} // namespace

/// Reads the text by recursive descent, writing the steps in postfix order.
class IsfExpression::Parser
{
public:
  Parser(const QString& text, const QStringList& variables, IsfExpression* expression)
    : _text(text), _allowed(variables), _expression(expression) {}

  /// Reads the whole text; returns an empty text on success, else the reason.
  QString read()
  {
    _readSum();
    _skipSpaces();
    if (_error.isEmpty() && _position < _text.size())
      _fail(IsfExpression::tr("unexpected %1").arg(_text.mid(_position, 1)));
    return _error;
  }

private:
  void _fail(const QString& reason)
  {
    if (_error.isEmpty())
      _error = reason;
  }

  void _skipSpaces()
  {
    while (_position < _text.size() && _text.at(_position).isSpace())
      _position++;
  }

  /// True, and moves past it, when the next character is c.
  bool _accept(QChar c)
  {
    _skipSpaces();
    if (_position < _text.size() && _text.at(_position) == c)
    {
      _position++;
      return true;
    }
    return false;
  }

  void _emit(Step::Kind kind)
  {
    Step step;
    step.kind = kind;
    _expression->_program.append(step);
  }

  /// sum := product (('+' | '-') product)*
  void _readSum()
  {
    _readProduct();
    while (_error.isEmpty())
    {
      if (_accept(QLatin1Char('+')))
      {
        _readProduct();
        _emit(Step::Add);
      }
      else if (_accept(QLatin1Char('-')))
      {
        _readProduct();
        _emit(Step::Subtract);
      }
      else
        return;
    }
  }

  /// product := unary (('*' | '/') unary)*
  void _readProduct()
  {
    _readUnary();
    while (_error.isEmpty())
    {
      if (_accept(QLatin1Char('*')))
      {
        _readUnary();
        _emit(Step::Multiply);
      }
      else if (_accept(QLatin1Char('/')))
      {
        _readUnary();
        _emit(Step::Divide);
      }
      else
        return;
    }
  }

  /// unary := ('-' | '+') unary | primary
  void _readUnary()
  {
    if (++_depth > MAX_DEPTH)
    {
      _fail(IsfExpression::tr("too deeply nested"));
      return;
    }
    if (_accept(QLatin1Char('-')))
    {
      _readUnary();
      _emit(Step::Negate);
    }
    else if (_accept(QLatin1Char('+')))
      _readUnary();
    else
      _readPrimary();
    _depth--;
  }

  /// Reads a name of letters, digits and underscores, starting with a letter or an underscore.
  QString _readName()
  {
    const qsizetype start = _position;
    while (_position < _text.size() &&
           (_text.at(_position).isLetterOrNumber() || _text.at(_position) == QLatin1Char('_')))
      _position++;
    const QString name = _text.mid(start, _position - start);
    if (name.isEmpty() || name.at(0).isDigit())
      return QString();
    return name;
  }

  /// primary := number | '$' name | function '(' sum (',' sum)* ')' | '(' sum ')'
  void _readPrimary()
  {
    _skipSpaces();
    if (_position >= _text.size())
    {
      _fail(IsfExpression::tr("the calculation ends too soon"));
      return;
    }

    const QChar c = _text.at(_position);
    if (c.isDigit() || c == QLatin1Char('.'))
    {
      const qsizetype start = _position;
      while (_position < _text.size() && (_text.at(_position).isDigit() || _text.at(_position) == QLatin1Char('.')))
        _position++;
      // An exponent, as in 1e3.
      if (_position < _text.size() && (_text.at(_position) == QLatin1Char('e') || _text.at(_position) == QLatin1Char('E')))
      {
        _position++;
        if (_position < _text.size() && (_text.at(_position) == QLatin1Char('+') || _text.at(_position) == QLatin1Char('-')))
          _position++;
        while (_position < _text.size() && _text.at(_position).isDigit())
          _position++;
      }
      bool ok = false;
      Step step;
      step.kind = Step::Number;
      step.number = _text.mid(start, _position - start).toDouble(&ok);
      if (!ok)
        _fail(IsfExpression::tr("%1 is not a number").arg(_text.mid(start, _position - start)));
      _expression->_program.append(step);
      return;
    }

    if (c == QLatin1Char('$'))
    {
      _position++;
      const QString name = _readName();
      if (name.isEmpty())
        _fail(IsfExpression::tr("a $ is not followed by a name"));
      else if (!_allowed.contains(name))
        _fail(IsfExpression::tr("$%1 names nothing that MapMap knows").arg(name));
      else
      {
        Step step;
        step.kind = Step::Variable;
        step.variable = name;
        _expression->_program.append(step);
        if (!_expression->_variables.contains(name))
          _expression->_variables.append(name);
      }
      return;
    }

    if (_accept(QLatin1Char('(')))
    {
      _readSum();
      if (_error.isEmpty() && !_accept(QLatin1Char(')')))
        _fail(IsfExpression::tr("a parenthesis is not closed"));
      return;
    }

    const QString name = _readName();
    int function = -1;
    for (int i = 0; i < int(std::size(FUNCTIONS)); i++)
      if (name == QLatin1String(FUNCTIONS[i].name))
        function = i;
    if (function < 0)
    {
      _fail(name.isEmpty() ? IsfExpression::tr("unexpected %1").arg(c) : IsfExpression::tr("the function %1 is not known").arg(name));
      return;
    }
    if (!_accept(QLatin1Char('(')))
    {
      _fail(IsfExpression::tr("%1 is not followed by a parenthesis").arg(name));
      return;
    }
    for (int i = 0; i < FUNCTIONS[function].nArguments && _error.isEmpty(); i++)
    {
      if (i > 0 && !_accept(QLatin1Char(',')))
      {
        _fail(IsfExpression::tr("%1 takes %2 values").arg(name).arg(FUNCTIONS[function].nArguments));
        return;
      }
      _readSum();
    }
    if (_error.isEmpty() && !_accept(QLatin1Char(')')))
    {
      _fail(IsfExpression::tr("%1 takes %2 values").arg(name).arg(FUNCTIONS[function].nArguments));
      return;
    }
    static const Step::Kind KINDS[] = { Step::Floor, Step::Ceil, Step::Round, Step::Abs, Step::Min, Step::Max };
    _emit(KINDS[function]);
  }

  const QString _text;
  const QStringList _allowed;
  IsfExpression* _expression;
  qsizetype _position = 0;
  int _depth = 0;
  QString _error;
};

IsfExpression IsfExpression::constant(double value)
{
  IsfExpression expression;
  expression._text = QString::number(value);
  Step step;
  step.kind = Step::Number;
  step.number = value;
  expression._program.append(step);
  return expression;
}

IsfExpression IsfExpression::parse(const QString& text, const QStringList& variables, QString* error)
{
  IsfExpression expression;
  expression._text = text;
  const QString reason = Parser(text, variables, &expression).read();
  if (error)
    *error = reason;
  if (!reason.isEmpty())
    return IsfExpression();
  return expression;
}

double IsfExpression::evaluate(const QHash<QString, double>& values) const
{
  // Every step was checked when read: the stack always holds what a step takes.
  QVector<double> stack;
  stack.reserve(_program.size());
  for (const Step& step : _program)
  {
    switch (step.kind) {
    case Step::Number:
      stack.append(step.number);
      continue;
    case Step::Variable:
      stack.append(values.value(step.variable, 0.0));
      continue;
    case Step::Negate:   stack.last() = -stack.last(); continue;
    case Step::Floor:    stack.last() = std::floor(stack.last()); continue;
    case Step::Ceil:     stack.last() = std::ceil(stack.last()); continue;
    case Step::Round:    stack.last() = std::round(stack.last()); continue;
    case Step::Abs:      stack.last() = std::abs(stack.last()); continue;
    default:
      break;
    }
    const double right = stack.takeLast();
    double& left = stack.last();
    switch (step.kind) {
    case Step::Add:      left += right; break;
    case Step::Subtract: left -= right; break;
    case Step::Multiply: left *= right; break;
    case Step::Divide:   left /= right; break;
    case Step::Min:      left = std::min(left, right); break;
    case Step::Max:      left = std::max(left, right); break;
    default: break;
    }
  }
  return stack.isEmpty() ? 0.0 : stack.last();
}

} // namespace mmp
