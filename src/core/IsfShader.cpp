/*
 * IsfShader.cpp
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

#include "IsfShader.h"

#include <QColor>
#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QPointF>
#include <QRegularExpression>

#include <iterator>
#include <limits>

namespace mmp {

const QString IsfShader::SHIPPED_PREFIX = QStringLiteral("mapmap.");
const char* const IsfShader::TRANSLATION_CONTEXT = "Shaders";
const char* const IsfShader::EFFECT_IMAGE_INPUT = "inputImage";
const char* const IsfShader::RESERVED_PREFIX = "mm_";

namespace {

/// Words of the name of a file written in capitals in the name of its shader, in lowercase:
/// "rgb-shift.fs" gives "RGB Shift".
const QStringList ACRONYMS = { "cmyk", "hsl", "hsv", "rgb", "rgba", "yuv" };

/// Factor between a value from 0 to 1 and the percentage shown.
const double PERCENT_SCALE = 100.0;

/// Number of components of a colour (red, green, blue, alpha) and of a point.
const int COLOR_COMPONENTS = 4;
const int POINT_COMPONENTS = 2;

/// Keys of the header that MapMap reads or knowingly ignores.
const char* const HEADER_KEYS[] = {
  "ISFVSN", "VSN", "DESCRIPTION", "CREDIT", "CATEGORIES", "INPUTS", "PASSES",
  "IMPORTED", "PERSISTENT_BUFFERS", "GENERATORS", "GROUPS", "IMAGE_SHAPE"
};

/// Key of the header saying whether the image of a generator may be rectangular.
const char* const IMAGE_SHAPE_KEY = "IMAGE_SHAPE";

/// Values of IMAGE_SHAPE_KEY.
const char* const SQUARE_IMAGE = "square";
const char* const RECTANGULAR_IMAGE = "rectangle";

/// Keys of an entry of GROUPS.
const char* const GROUP_KEYS[] = { "LABEL", "COLLAPSED", "ACTIVE_IF" };

/// Keys of an input that MapMap reads or knowingly ignores.
const char* const INPUT_KEYS[] = {
  "NAME", "TYPE", "LABEL", "DEFAULT", "MIN", "MAX", "IDENTITY", "VALUES", "LABELS",
  "DESCRIPTION", "UNIT", "STEP", "SLIDER_MIN", "SLIDER_MAX", "ACTIVE_IF"
};

/// Keys of the image input of an effect.
const char* const IMAGE_INPUT_KEYS[] = { "NAME", "TYPE", "LABEL", "GL_TEXTURE_WRAP", "EXTENT" };

/// Key of the image input saying what an effect reads beyond the edges of its image.
const char* const TEXTURE_WRAP_KEY = "GL_TEXTURE_WRAP";

/// Values of TEXTURE_WRAP_KEY, in the order of IsfShader::TextureWrap.
const char* const TEXTURE_WRAP_VALUES[] = { "CLAMP_TO_BORDER", "CLAMP_TO_EDGE", "REPEAT", "MIRRORED_REPEAT" };

/// Key of the image input saying what an effect on a layer is given.
const char* const EXTENT_KEY = "EXTENT";

/// Values of EXTENT_KEY, in the order of IsfShader::Extent.
const char* const EXTENT_VALUES[] = { "part", "source" };

/// Key of an input or of an entry of GROUPS saying when it counts.
const char* const ACTIVE_IF_KEY = "ACTIVE_IF";

/// Keys of the bounds of a condition on a number: the first two include their value, the
/// last two exclude it.
const char* const BOUND_KEYS[] = { "MIN", "MAX", "ABOVE", "BELOW" };

/// Names that an input or a generator cannot take: the values MapMap gives every shader,
/// the settings that every generator has, the group of the effects of a source, the
/// settings that every effect has, and the key of the type in project files, with its
/// former name.
const char* const RESERVED_NAMES[] = {
  "TIME", "TIMEDELTA", "RENDERSIZE", "FRAMEINDEX", "DATE", "PASSINDEX", "isf_FragNormCoord",
  "id", "name", "locked", "opacity", "resolution", "resolution_preset", "width", "height", "x", "y",
  "effect", "enabled", "mix", "type", "className"
};

/// The units of the key UNIT.
struct UnitName
{
  const char* name;
  SettingInfo::Unit unit;
};
const UnitName UNIT_NAMES[] = {
  { "percent", SettingInfo::Percent },
  { "degrees", SettingInfo::Degrees },
  { "hertz",   SettingInfo::Hertz },
  { "seconds", SettingInfo::Seconds },
  { "pixels",  SettingInfo::Pixels },
  { "rpm",     SettingInfo::RevolutionsPerMinute },
  { "per_minute", SettingInfo::PerMinute },
};

/// Returns true when name is one of the names of a list.
template<size_t N>
bool isOneOf(const QString& name, const char* const (&names)[N])
{
  for (const char* known : names)
    if (name == QLatin1String(known))
      return true;
  return false;
}

/// Returns the index of name in a list, or -1.
template<size_t N>
int indexIn(const QString& name, const char* const (&names)[N])
{
  for (size_t i = 0; i < N; i++)
    if (name == QLatin1String(names[i]))
      return int(i);
  return -1;
}

/// Returns true when name can be the name of a GLSL uniform.
bool isIdentifier(const QString& name)
{
  static const QRegularExpression identifier(QStringLiteral("^[A-Za-z_][A-Za-z0-9_]*$"));
  return identifier.match(name).hasMatch() && !name.startsWith(QLatin1String("gl_"));
}

/// Returns a label as an option id: lowercase, words joined by underscores.
QString optionId(const QString& label)
{
  static const QRegularExpression separators(QStringLiteral("[^a-z0-9]+"));
  QString id = label.toLower();
  id.replace(separators, QStringLiteral("_"));
  while (id.startsWith(QLatin1Char('_')))
    id.remove(0, 1);
  while (id.endsWith(QLatin1Char('_')))
    id.chop(1);
  return id;
}

/// Returns the colour of an ISF array of components from 0 to 1, opaque when no alpha.
QColor colorOf(const QJsonValue& value)
{
  const QJsonArray components = value.toArray();
  if (components.size() < COLOR_COMPONENTS - 1)
    return QColor(Qt::black);
  const double alpha = components.size() >= COLOR_COMPONENTS ? components.at(3).toDouble(1.0) : 1.0;
  return QColor::fromRgbF(float(qBound(0.0, components.at(0).toDouble(), 1.0)),
                          float(qBound(0.0, components.at(1).toDouble(), 1.0)),
                          float(qBound(0.0, components.at(2).toDouble(), 1.0)),
                          float(qBound(0.0, alpha, 1.0)));
}

/// Returns the point of an ISF array [x, y].
QPointF pointOf(const QJsonValue& value)
{
  const QJsonArray components = value.toArray();
  if (components.size() < POINT_COMPONENTS)
    return QPointF();
  return QPointF(components.at(0).toDouble(), components.at(1).toDouble());
}

/// Returns a number of a JSON value, or an invalid QVariant when it is not a number.
QVariant numberOf(const QJsonValue& value)
{
  return value.isDouble() ? QVariant(value.toDouble()) : QVariant();
}

/// The ways to give the speed of an animator.
struct RateNames
{
  const char* key;
  IsfShader::RateUnit unit;
};

/// The shapes of an animator, as MadMapper names them; it also has Noise, which MapMap
/// does not draw.
struct ShapeName
{
  const char* name;
  Phase::Wave wave;
};
const ShapeName SHAPE_NAMES[] = {
  { "In",     Phase::Ramp },
  { "Out",    Phase::ReverseRamp },
  { "Linear", Phase::Triangle },
  { "Smooth", Phase::Sine },
  { "Cut",    Phase::Square },
};

} // namespace

QString IsfShader::translated(const QString& text)
{
  if (text.isEmpty())
    return text;
  return QCoreApplication::translate(TRANSLATION_CONTEXT, text.toUtf8().constData());
}

QString IsfShader::nameFromFileName(const QString& fileName)
{
  static const QRegularExpression separators(QStringLiteral("[-_ ]+"));
  QStringList words = QFileInfo(fileName).completeBaseName().split(separators, Qt::SkipEmptyParts);
  for (QString& word : words)
    if (ACRONYMS.contains(word))
      word = word.toUpper();
    else if (word == word.toLower())
      word[0] = word.at(0).toUpper();
  return words.join(QLatin1Char(' '));
}

IsfShader IsfShader::fromFile(const QString& path, const QString& id)
{
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly))
  {
    IsfShader shader;
    shader._id = id;
    shader._fileName = QFileInfo(path).fileName();
    shader._refuse(tr("The file %1 cannot be read.").arg(path));
    return shader;
  }
  return fromText(file.readAll(), id, QFileInfo(path).fileName());
}

IsfShader IsfShader::fromText(const QByteArray& bytes, const QString& id, const QString& fileName)
{
  IsfShader shader;
  shader._id = id;
  shader._fileName = fileName;
  shader._name = translated(nameFromFileName(fileName));
  shader._hash = QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());

  // The header is the JSON in the first comment, which only white space may precede.
  const QString text = QString::fromUtf8(bytes);
  const qsizetype start = text.indexOf(QLatin1String("/*"));
  if (start < 0 || !text.left(start).trimmed().isEmpty())
  {
    shader._refuse(tr("%1 does not start with an ISF header.").arg(fileName));
    return shader;
  }
  const qsizetype end = text.indexOf(QLatin1String("*/"), start + 2);
  if (end < 0)
  {
    shader._refuse(tr("The ISF header of %1 is not closed.").arg(fileName));
    return shader;
  }
  QJsonParseError parseError;
  const QJsonDocument header = QJsonDocument::fromJson(text.mid(start + 2, end - start - 2).toUtf8(), &parseError);
  if (!header.isObject())
  {
    shader._refuse(tr("The ISF header of %1 is not a JSON object: %2.").arg(fileName, parseError.errorString()));
    return shader;
  }

  shader._readHeader(header.object());
  shader._readCode(text.mid(end + 2));
  if (shader._isEffect)
    shader._checkEffect(header.object());
  return shader;
}

void IsfShader::_readHeader(const QJsonObject& header)
{
  for (auto it = header.constBegin(); it != header.constEnd(); ++it)
    if (!isOneOf(it.key(), HEADER_KEYS))
      _warn(tr("%1: the key %2 is ignored.").arg(_fileName, it.key()));

  _description = translated(header.value(QLatin1String("DESCRIPTION")).toString());
  const QJsonArray categories = header.value(QLatin1String("CATEGORIES")).toArray();
  for (const QJsonValue& category : categories)
    if (!category.toString().trimmed().isEmpty())
      _categories << category.toString().trimmed();

  // A square image by default, which suits a shader written for any software.
  const QJsonValue imageShape = header.value(QLatin1String(IMAGE_SHAPE_KEY));
  if (imageShape.toString() == QLatin1String(RECTANGULAR_IMAGE))
    _rectangularImage = true;
  else if (!imageShape.isUndefined() && imageShape.toString() != QLatin1String(SQUARE_IMAGE))
    _warn(tr("%1: the image shape %2 is unknown: the image stays square.")
          .arg(_fileName, imageShape.toVariant().toString()));

  // Only generators of one pass, without images.
  const QJsonArray passes = header.value(QLatin1String("PASSES")).toArray();
  if (passes.size() > 1)
    _refuse(tr("%1 has %2 passes: MapMap reads shaders of one pass only.").arg(_fileName).arg(passes.size()));
  else if (passes.size() == 1 && !passes.at(0).toObject().isEmpty())
    _refuse(tr("%1 draws its pass into an image: MapMap does not read such passes yet.").arg(_fileName));
  if (!header.value(QLatin1String("PERSISTENT_BUFFERS")).toVariant().toList().isEmpty() ||
      !header.value(QLatin1String("PERSISTENT_BUFFERS")).toObject().isEmpty())
    _refuse(tr("%1 keeps images from one frame to the next: MapMap does not read such shaders yet.").arg(_fileName));
  if (!header.value(QLatin1String("IMPORTED")).toObject().isEmpty() ||
      !header.value(QLatin1String("IMPORTED")).toArray().isEmpty())
    _refuse(tr("%1 imports images: MapMap does not read such shaders yet.").arg(_fileName));

  const QJsonArray inputs = header.value(QLatin1String("INPUTS")).toArray();
  for (int i = 0; i < inputs.size() && isValid(); i++)
    _readInput(inputs.at(i).toObject(), i);

  // After the inputs, which generators may name.
  const QJsonArray generators = header.value(QLatin1String("GENERATORS")).toArray();
  for (int i = 0; i < generators.size() && isValid(); i++)
    _readGenerator(generators.at(i).toObject(), i);

  // After the inputs, whose labels name the groups.
  _readGroups(header.value(QLatin1String("GROUPS")));

  // After the inputs and the groups, which conditions name.
  if (isValid())
    _readActiveConditions();
}

void IsfShader::_readGroups(const QJsonValue& groups)
{
  if (groups.isUndefined())
    return;
  if (!groups.isArray())
  {
    _warn(tr("%1: GROUPS is not a list: it is ignored.").arg(_fileName));
    return;
  }
  const QJsonArray entries = groups.toArray();
  for (int i = 0; i < entries.size(); i++)
  {
    const QJsonObject entry = entries.at(i).toObject();
    for (auto it = entry.constBegin(); it != entry.constEnd(); ++it)
      if (!isOneOf(it.key(), GROUP_KEYS))
        _warn(tr("%1: the key %2 of group %3 is ignored.").arg(_fileName, it.key()).arg(i));

    const QString id = optionId(entry.value(QLatin1String("LABEL")).toString().trimmed());
    Group* group = nullptr;
    for (Group& candidate : _groups)
      if (!id.isEmpty() && candidate.id == id)
        group = &candidate;
    if (!group)
    {
      _warn(tr("%1: group %2 of GROUPS names no group of the inputs: it is ignored.").arg(_fileName).arg(i));
      continue;
    }
    group->collapsed = entry.value(QLatin1String("COLLAPSED")).toBool(false);
    if (entry.contains(QLatin1String(ACTIVE_IF_KEY)))
      _activeIfOfGroups.insert(group->id, entry.value(QLatin1String(ACTIVE_IF_KEY)));
  }
}

void IsfShader::_readActiveConditions()
{
  // The conditions of each group, read once.
  QHash<QString, QList<SettingCondition>> groupConditions;
  for (const Group& group : std::as_const(_groups))
  {
    if (!_activeIfOfGroups.contains(group.id))
      continue;
    // A group cannot depend on a setting it holds.
    QStringList members;
    for (const Input& input : std::as_const(_inputs))
      if (input.setting.displayGroup() == group.id)
        members << input.name;
    QList<SettingCondition> conditions;
    if (_readActiveIf(_activeIfOfGroups.value(group.id), group.label, members, &conditions))
      groupConditions.insert(group.id, conditions);
  }

  for (Input& input : _inputs)
  {
    QList<SettingCondition> conditions = groupConditions.value(input.setting.displayGroup());
    if (_activeIfOfInputs.contains(input.name))
    {
      QList<SettingCondition> own;
      if (_readActiveIf(_activeIfOfInputs.value(input.name), input.name, { input.name }, &own))
        conditions << own;
    }
    if (!conditions.isEmpty())
      input.setting.activeIf(conditions);
  }
  _activeIfOfInputs.clear();
  _activeIfOfGroups.clear();
}

bool IsfShader::_readActiveIf(const QJsonValue& value, const QString& owner, const QStringList& excluded,
                              QList<SettingCondition>* conditions)
{
  if (!value.isObject())
  {
    _warn(tr("%1: the ACTIVE_IF of %2 is not an object: it is ignored.").arg(_fileName, owner));
    return false;
  }
  const QJsonObject object = value.toObject();
  for (auto it = object.constBegin(); it != object.constEnd(); ++it)
  {
    const Input* read = nullptr;
    for (const Input& input : std::as_const(_inputs))
      if (input.name == it.key())
        read = &input;
    if (!read)
    {
      _warn(tr("%1: the ACTIVE_IF of %2 names no input %3: it is ignored.").arg(_fileName, owner, it.key()));
      return false;
    }
    if (excluded.contains(it.key()))
    {
      _warn(tr("%1: the ACTIVE_IF of %2 depends on %3, which it holds or is: it is ignored.")
            .arg(_fileName, owner, it.key()));
      return false;
    }
    SettingCondition condition;
    if (!_readCondition(it.value(), owner, *read, &condition))
      return false;
    conditions->append(condition);
  }
  return true;
}

bool IsfShader::_readCondition(const QJsonValue& value, const QString& owner, const Input& read,
                               SettingCondition* condition)
{
  condition->settingId = read.name;
  const SettingInfo& info = read.setting;
  if (read.type == Color || read.type == Point2D || read.type == Event)
  {
    _warn(tr("%1: the ACTIVE_IF of %2 depends on %3, a colour, a point or an event: it is ignored.")
          .arg(_fileName, owner, read.name));
    return false;
  }

  if (info.type() == SettingInfo::Boolean)
  {
    if (!value.isBool())
    {
      _warn(tr("%1: the ACTIVE_IF of %2 gives %3 a value other than true or false: it is ignored.")
            .arg(_fileName, owner, read.name));
      return false;
    }
    condition->values = { value.toBool() };
    return true;
  }

  if (info.type() == SettingInfo::Choice)
  {
    // One id, or a list of ids.
    const QJsonArray ids = value.isArray() ? value.toArray() : QJsonArray { value };
    for (const QJsonValue& id : ids)
    {
      bool known = false;
      for (const SettingOption& option : info.options())
        known |= id.isString() && option.id == id.toString();
      if (!known)
      {
        _warn(tr("%1: the ACTIVE_IF of %2 gives %3 a value that is none of its options: it is ignored.")
              .arg(_fileName, owner, read.name));
        return false;
      }
      condition->values.append(id.toString());
    }
    return true;
  }

  // A number: bounds.
  if (!value.isObject())
  {
    _warn(tr("%1: the ACTIVE_IF of %2 gives %3 no bounds (MIN, MAX, ABOVE or BELOW): it is ignored.")
          .arg(_fileName, owner, read.name));
    return false;
  }
  const QJsonObject bounds = value.toObject();
  for (auto it = bounds.constBegin(); it != bounds.constEnd(); ++it)
  {
    if (!isOneOf(it.key(), BOUND_KEYS) || !it.value().isDouble())
    {
      _warn(tr("%1: the ACTIVE_IF of %2 gives %3 a bound %4 that is not MIN, MAX, ABOVE or BELOW "
               "followed by a number: it is ignored.").arg(_fileName, owner, read.name, it.key()));
      return false;
    }
  }
  condition->minimum = numberOf(bounds.value(QLatin1String("MIN")));
  condition->maximum = numberOf(bounds.value(QLatin1String("MAX")));
  condition->above = numberOf(bounds.value(QLatin1String("ABOVE")));
  condition->below = numberOf(bounds.value(QLatin1String("BELOW")));

  // The values that meet the condition, within the bounds of the input: none, and the setting
  // would always be grey.
  double low = -std::numeric_limits<double>::infinity();
  double high = std::numeric_limits<double>::infinity();
  bool lowExcluded = false;
  bool highExcluded = false;
  auto raiseLow = [&low, &lowExcluded](const QVariant& bound, bool excluded) {
    if (!bound.isValid())
      return;
    const double number = bound.toDouble();
    if (number > low || (number == low && excluded)) {
      low = number;
      lowExcluded = excluded;
    }
  };
  auto lowerHigh = [&high, &highExcluded](const QVariant& bound, bool excluded) {
    if (!bound.isValid())
      return;
    const double number = bound.toDouble();
    if (number < high || (number == high && excluded)) {
      high = number;
      highExcluded = excluded;
    }
  };
  raiseLow(condition->minimum, false);
  raiseLow(condition->above, true);
  raiseLow(info.minimum(), false);
  lowerHigh(condition->maximum, false);
  lowerHigh(condition->below, true);
  lowerHigh(info.maximum(), false);
  if (low > high || (low == high && (lowExcluded || highExcluded)))
  {
    _warn(tr("%1: the ACTIVE_IF of %2 asks of %3 a value it can never have: it is ignored.")
          .arg(_fileName, owner, read.name));
    return false;
  }
  return true;
}

void IsfShader::_readImageKeys(const QJsonObject& object, const QString& name)
{
  for (auto it = object.constBegin(); it != object.constEnd(); ++it)
    if (!isOneOf(it.key(), IMAGE_INPUT_KEYS))
      _warn(tr("%1: the key %2 of the input %3 is ignored.").arg(_fileName, it.key(), name));

  // Returns the index of the value of a key among its values; -1, with a warning, for an
  // unknown one; -2 without the key.
  auto valueOf = [&](const char* key, int index) {
    const QJsonValue value = object.value(QLatin1String(key));
    if (value.isUndefined())
      return -2;
    if (index < 0)
      _warn(tr("%1: the value %2 of %3 is not known: it is ignored.")
            .arg(_fileName, value.toVariant().toString(), QLatin1String(key)));
    return index;
  };
  const int wrap = valueOf(TEXTURE_WRAP_KEY, indexIn(object.value(QLatin1String(TEXTURE_WRAP_KEY)).toString(),
                                                      TEXTURE_WRAP_VALUES));
  if (wrap >= 0)
    _textureWrap = TextureWrap(wrap);
  const int extent = valueOf(EXTENT_KEY, indexIn(object.value(QLatin1String(EXTENT_KEY)).toString(), EXTENT_VALUES));
  if (extent >= 0)
    _extent = Extent(extent);
}

QString IsfShader::_groupOf(QString* label)
{
  // "Group/Label", as MadMapper; deeper levels stay in the group's label.
  const qsizetype slash = label->lastIndexOf(QLatin1Char('/'));
  if (slash < 0)
    return QString();
  const QString groupLabel = label->left(slash).trimmed();
  *label = label->mid(slash + 1).trimmed();
  if (groupLabel.isEmpty())
    return QString();

  const QString id = optionId(groupLabel);
  for (const Group& group : std::as_const(_groups))
    if (group.id == id)
      return id;
  _groups.append({ id, translated(groupLabel) });
  return id;
}

void IsfShader::_readInput(const QJsonObject& object, int index)
{
  const QString name = object.value(QLatin1String("NAME")).toString();
  const QString type = object.value(QLatin1String("TYPE")).toString();
  if (!isIdentifier(name))
  {
    _refuse(tr("%1: input %2 has no valid NAME.").arg(_fileName).arg(index));
    return;
  }
  if (type == QLatin1String("image"))
  {
    // The image of an effect, given by MapMap; no other image.
    if (name != QLatin1String(EFFECT_IMAGE_INPUT))
      _refuse(tr("%1: the image input %2 is refused: MapMap gives an effect one image, named %3.")
              .arg(_fileName, name, QLatin1String(EFFECT_IMAGE_INPUT)));
    else if (_isEffect)
      _refuse(tr("%1: two inputs are named %2.").arg(_fileName, name));
    else
      _readImageKeys(object, name);
    _isEffect = true;
    return;
  }
  if (isOneOf(name, RESERVED_NAMES))
  {
    _refuse(tr("%1: the name %2 is reserved.").arg(_fileName, name));
    return;
  }
  for (const Input& input : std::as_const(_inputs))
    if (input.name == name)
    {
      _refuse(tr("%1: two inputs are named %2.").arg(_fileName, name));
      return;
    }
  for (auto it = object.constBegin(); it != object.constEnd(); ++it)
    if (!isOneOf(it.key(), INPUT_KEYS))
      _warn(tr("%1: the key %2 of the input %3 is ignored.").arg(_fileName, it.key(), name));

  QString label = object.value(QLatin1String("LABEL")).toString();
  if (label.isEmpty())
    label = name;
  const QString group = _groupOf(&label);
  label = translated(label);

  const QJsonValue defaultValue = object.value(QLatin1String("DEFAULT"));
  const QVariant minimum = numberOf(object.value(QLatin1String("MIN")));
  const QVariant maximum = numberOf(object.value(QLatin1String("MAX")));

  Input input;
  input.name = name;
  if (type == QLatin1String("float"))
  {
    input.type = Float;
    input.setting = SettingInfo::number(name, label).bounds(minimum, maximum)
                    .defaultValue(defaultValue.toDouble(minimum.isValid() ? minimum.toDouble() : 0.0));
  }
  else if (type == QLatin1String("long"))
  {
    input.type = Long;
    const QJsonArray values = object.value(QLatin1String("VALUES")).toArray();
    const QJsonArray labels = object.value(QLatin1String("LABELS")).toArray();
    if (values.isEmpty() && labels.isEmpty())
    {
      input.setting = SettingInfo::integer(name, label).bounds(minimum, maximum)
                      .defaultValue(defaultValue.toInt(minimum.isValid() ? minimum.toInt() : 0));
    }
    else
    {
      // Options named after their labels, so that projects and OSC read words, not numbers.
      QList<SettingOption> options;
      const int count = int(qMax(values.size(), labels.size()));
      QString defaultId;
      for (int i = 0; i < count; i++)
      {
        const int value = i < values.size() ? values.at(i).toInt() : i;
        const QString optionLabel = i < labels.size() ? labels.at(i).toString() : QString::number(value);
        QString id = optionId(optionLabel);
        for (const SettingOption& option : std::as_const(options))
          if (option.id == id)
            id.clear();
        if (id.isEmpty())
          id = QString::number(value);
        options.append({ id, translated(optionLabel) });
        input.values.append(value);
        if (defaultValue.toInt() == value && defaultId.isEmpty())
          defaultId = id;
      }
      input.setting = SettingInfo::choice(name, label, options)
                      .defaultValue(defaultId.isEmpty() ? options.value(0).id : defaultId);
    }
  }
  else if (type == QLatin1String("bool"))
  {
    input.type = Bool;
    input.setting = SettingInfo::boolean(name, label).defaultValue(defaultValue.toBool());
  }
  else if (type == QLatin1String("color"))
  {
    input.type = Color;
    input.setting = SettingInfo::color(name, label)
                    .defaultValue(defaultValue.isArray() ? colorOf(defaultValue) : QColor(Qt::black));
  }
  else if (type == QLatin1String("point2D"))
  {
    input.type = Point2D;
    const QPointF low = pointOf(object.value(QLatin1String("MIN")));
    const QPointF high = pointOf(object.value(QLatin1String("MAX")));
    input.setting = SettingInfo::point(name, label).defaultValue(pointOf(defaultValue));
    // The bounds of a point apply to both coordinates.
    if (object.value(QLatin1String("MIN")).isArray() && object.value(QLatin1String("MAX")).isArray())
      input.setting.bounds(qMin(low.x(), low.y()), qMax(high.x(), high.y()));
  }
  else if (type == QLatin1String("event"))
  {
    // True for one frame after it is set; nothing to save.
    input.type = Event;
    input.setting = SettingInfo::boolean(name, label).defaultValue(false).notStored();
  }
  else
  {
    _refuse(tr("%1: inputs of type %2 are not read by MapMap.").arg(_fileName, type.isEmpty() ? tr("(none)") : type));
    return;
  }

  if (!group.isEmpty())
    input.setting.displayGroup(group);
  _readSettingKeys(object, input.setting);
  if (object.contains(QLatin1String(ACTIVE_IF_KEY)))
    _activeIfOfInputs.insert(name, object.value(QLatin1String(ACTIVE_IF_KEY)));
  _inputs.append(input);
}

void IsfShader::_readSettingKeys(const QJsonObject& object, SettingInfo& setting)
{
  const QString description = object.value(QLatin1String("DESCRIPTION")).toString();
  if (!description.isEmpty())
    setting.description(translated(description));

  const QString unit = object.value(QLatin1String("UNIT")).toString();
  if (!unit.isEmpty())
  {
    bool known = false;
    for (const UnitName& unitName : UNIT_NAMES)
    {
      if (unit != QLatin1String(unitName.name))
        continue;
      known = true;
      setting.unit(unitName.unit);
      // A percentage is a value from 0 to 1, shown from 0 to 100.
      if (unitName.unit == SettingInfo::Percent)
        setting.displayScale(PERCENT_SCALE);
    }
    if (!known)
      _warn(tr("%1: the unit %2 of the input %3 is ignored.").arg(_fileName, unit, setting.id()));
  }

  if (object.value(QLatin1String("STEP")).isDouble())
    setting.step(object.value(QLatin1String("STEP")).toDouble());

  const QJsonValue sliderMin = object.value(QLatin1String("SLIDER_MIN"));
  const QJsonValue sliderMax = object.value(QLatin1String("SLIDER_MAX"));
  if (sliderMin.isDouble() || sliderMax.isDouble())
  {
    const double low = sliderMin.isDouble() ? sliderMin.toDouble() : setting.minimum().toDouble();
    const double high = sliderMax.isDouble() ? sliderMax.toDouble() : setting.maximum().toDouble();
    setting.sliderRange(low, high);
  }
}

void IsfShader::_readGenerator(const QJsonObject& object, int index)
{
  const QString name = object.value(QLatin1String("NAME")).toString();
  const QString type = object.value(QLatin1String("TYPE")).toString();
  if (!isIdentifier(name) || isOneOf(name, RESERVED_NAMES))
  {
    _refuse(tr("%1: generator %2 has no valid NAME.").arg(_fileName).arg(index));
    return;
  }
  for (const Input& input : std::as_const(_inputs))
    if (input.name == name)
    {
      _refuse(tr("%1: the generator %2 has the name of an input.").arg(_fileName, name));
      return;
    }

  GeneratorType generatorType = TimeBase;
  if (type == QLatin1String("animator"))
    generatorType = Animator;
  else if (type != QLatin1String("time_base"))
  {
    _warn(tr("%1: generators of type %2 are not read: %3 stays at 0.").arg(_fileName, type, name));
    _ignoredGenerators << name;
    return;
  }

  // MadMapper's documentation names the parameters PARAMS, and FILTERS in one example.
  QJsonObject params = object.value(QLatin1String("PARAMS")).toObject();
  if (params.isEmpty())
    params = object.value(QLatin1String("FILTERS")).toObject();

  // A parameter is a value, or the name of an input.
  auto parameter = [this, &name](const QJsonValue& value, const QVariant& fallback) -> QVariant {
    if (value.isUndefined())
      return fallback;
    if (value.isString())
    {
      for (const Input& input : std::as_const(_inputs))
        if (input.name == value.toString())
          return value.toString();
      _refuse(tr("%1: the generator %2 names an input that does not exist: %3.").arg(_fileName, name, value.toString()));
      return fallback;
    }
    return value.toVariant();
  };

  Generator generator;
  generator.name = name;
  generator.type = generatorType;
  generator.reverse = parameter(params.value(QLatin1String("reverse")), false);
  QStringList read = { QStringLiteral("speed"), QStringLiteral("reverse") };

  // The speed of an animator may also be given as Plaquette does: one of them only.
  const RateNames rates[] = {
    { "speed", CyclesPerSecond }, { "period", SecondsPerCycle }, { "bpm", CyclesPerMinute },
  };
  const int nRates = generatorType == Animator ? int(std::size(rates)) : 1;
  bool hasRate = false;
  for (int i = 0; i < nRates; i++)
  {
    const QString key = QLatin1String(rates[i].key);
    read << key;
    if (!params.contains(key))
      continue;
    if (hasRate)
    {
      _warn(tr("%1: the generator %2 gives its speed twice: %3 is ignored.").arg(_fileName, name, key));
      continue;
    }
    hasRate = true;
    generator.rate = parameter(params.value(key), 1.0);
    generator.rateUnit = rates[i].unit;
  }

  if (generatorType == Animator)
  {
    read << QStringLiteral("shape");
    const QString shape = params.value(QLatin1String("shape")).toString(QStringLiteral("In"));
    bool known = false;
    for (const ShapeName& shapeName : SHAPE_NAMES)
      if (shape == QLatin1String(shapeName.name))
      {
        generator.shape = shapeName.wave;
        known = true;
      }
    if (!known)
    {
      _warn(tr("%1: the animator %2 has a shape MapMap does not draw, %3: it stays at 0.").arg(_fileName, name, shape));
      _ignoredGenerators << name;
      return;
    }
  }

  for (auto it = params.constBegin(); it != params.constEnd(); ++it)
    if (!read.contains(it.key()))
      _warn(tr("%1: the parameter %2 of the generator %3 is ignored.").arg(_fileName, it.key(), name));
  _generators.append(generator);
}

void IsfShader::_readCode(const QString& code)
{
  // MapMap gives the version of the language (GLSL 1.20).
  static const QRegularExpression versionLine(QStringLiteral("^\\s*#version[^\\n]*$"),
                                              QRegularExpression::MultilineOption);
  _code = code;
  if (_code.contains(versionLine))
  {
    _warn(tr("%1: its #version line is ignored: MapMap compiles shaders in GLSL 1.20.").arg(_fileName));
    _code.remove(versionLine);
  }

  static const QRegularExpression timeName(QStringLiteral("\\b(TIME|TIMEDELTA|FRAMEINDEX|DATE)\\b"));
  _readsTime = timeName.match(_code).hasMatch();

  static const QRegularExpression fragCoord(QStringLiteral("\\bgl_FragCoord\\b"));
  _readsFragCoord = fragCoord.match(_code).hasMatch();

  // Every mention of the image is a read of the pixel drawn: then no other pixel is read.
  static const QRegularExpression imageName(QStringLiteral("\\b%1\\b").arg(QLatin1String(EFFECT_IMAGE_INPUT)));
  static const QRegularExpression thisPixel(
      QStringLiteral("\\bIMG_THIS_(NORM_)?PIXEL\\s*\\(\\s*%1\\s*\\)").arg(QLatin1String(EFFECT_IMAGE_INPUT)));
  _readsOnlyItsPixel = !_readsFragCoord && _code.count(imageName) == _code.count(thisPixel);
}

void IsfShader::_checkEffect(const QJsonObject& header)
{
  // Effects do not animate yet: the clock and the generators belong to the generators.
  if (_readsTime)
    _refuse(tr("%1 is an effect that reads the time: MapMap does not animate effects yet.").arg(_fileName));
  if (!header.value(QLatin1String("GENERATORS")).toArray().isEmpty())
    _refuse(tr("%1 is an effect with GENERATORS: MapMap does not animate effects yet.").arg(_fileName));
  for (const Input& input : std::as_const(_inputs))
  {
    if (input.type == Event)
      _refuse(tr("%1 is an effect with the event input %2: MapMap does not animate effects yet.")
              .arg(_fileName, input.name));
    if (input.name.startsWith(QLatin1String(RESERVED_PREFIX)))
      _refuse(tr("%1: the name %2 is reserved: names starting with %3 are MapMap's.")
              .arg(_fileName, input.name, QLatin1String(RESERVED_PREFIX)));
  }
}

} // namespace mmp
