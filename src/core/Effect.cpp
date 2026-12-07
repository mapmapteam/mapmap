/*
 * Effect.cpp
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

#include "Effect.h"

#include "ProjectLabels.h"

#include "EffectTypes.h"

#include <QDebug>
#include <QJsonArray>
#include <QJsonDocument>
#include <QPointF>

namespace mmp {

namespace {

/// Key of the hash of the shader file in project files.
const char* const SHADER_HASH_KEY = "shader_hash";

/// Number of coordinates of a point written in a project file.
const int POINT_COORDINATES = 2;

/// Mix of the image as it is and of the effect alone.
const double NO_MIX = 0.0;
const double FULL_MIX = 1.0;

/// Factor between the mix and the percentage shown.
const double PERCENT_SCALE = 100.0;

} // namespace

UidAllocator Effect::allocator;

Effect::Effect(uid id)
  : _enabled(true),
    _mix(FULL_MIX)
{
  if (id == NULL_UID)
    id = allocator.allocate();
  else
  {
    Q_ASSERT(!allocator.exists(id));
    allocator.reserve(id);
  }
  _id = id;

  settings()->addSetting(SettingInfo::boolean(ProjectLabels::EFFECT_ENABLED, tr("Enabled"))
                         .defaultValue(true)
                         .description(tr("Whether this effect changes the image; off, the image passes unchanged.")))
      ->bind([this]() { return QVariant(isEnabled()); },
             [this](const QVariant& value) { setEnabled(value.toBool()); return true; });

  settings()->addSetting(SettingInfo::number(ProjectLabels::EFFECT_MIX, tr("Mix"))
                         .bounds(NO_MIX, FULL_MIX)
                         .defaultValue(FULL_MIX)
                         .unit(SettingInfo::Percent)
                         .displayScale(PERCENT_SCALE)
                         .description(tr("How much of the effect shows: at 0 % the image is unchanged, at 100 % only the effect shows.")))
      ->bind([this]() { return QVariant(mix()); },
             [this](const QVariant& value) { setMix(value.toDouble()); return true; });
}

Effect::~Effect()
{
  allocator.free(_id);
}

void Effect::setEnabled(bool enabled)
{
  if (enabled == _enabled)
    return;
  _enabled = enabled;
  if (Setting* setting = settings()->find(ProjectLabels::EFFECT_ENABLED))
    setting->notifyChanged();
}

void Effect::setMix(double mix)
{
  mix = qBound(NO_MIX, mix, FULL_MIX);
  if (mix == _mix)
    return;
  _mix = mix;
  if (Setting* setting = settings()->find(ProjectLabels::EFFECT_MIX))
    setting->notifyChanged();
}

QStringList Effect::_reservedKeys() const
{
  return Serializable::_reservedKeys() << ProjectLabels::ID;
}

void Effect::write(QJsonObject& obj)
{
  Serializable::write(obj);
  obj[ProjectLabels::ID] = int(getId());
}

Effect* Effect::fromJson(const QJsonObject& obj)
{
  const QString type = ProjectTypes::typeOf(obj);
  if (type.isEmpty())
  {
    qWarning() << "Skipping an effect without a type";
    return nullptr;
  }

  // A hand-written file may give no id, or one that another effect has.
  int id = obj.value(ProjectLabels::ID).toInt(NULL_UID);
  if (id <= NULL_UID || allocator.exists(uid(id)))
  {
    qWarning() << "The effect" << obj.value(ProjectLabels::ID) << "of type" << type
               << "has no id of its own: it is given a new one";
    id = NULL_UID;
  }

  Effect* effect = EffectTypeRegistry::instance().create(type, uid(id));
  if (!effect)
  {
    // Not drawn, but not lost: a version where the type is known draws it again.
    qWarning().noquote() << QStringLiteral("Keeping the effect of type %1, which this version cannot draw.").arg(type);
    effect = new PendingEffect(obj, uid(id));
  }
  effect->read(obj);
  return effect;
}

QString Effect::effectsToText(const QList<Effect::ptr>& effects)
{
  QJsonArray array;
  for (const Effect::ptr& effect : effects)
  {
    QJsonObject obj;
    effect->write(obj);
    obj.remove(ProjectLabels::ID);
    array.append(obj);
  }
  QJsonObject root;
  root[ProjectLabels::EFFECTS] = array;
  return QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Indented));
}

QList<Effect::ptr> Effect::effectsFromText(const QString& text, QString* reason)
{
  QList<Effect::ptr> effects;
  QJsonParseError error;
  const QJsonDocument document = QJsonDocument::fromJson(text.toUtf8(), &error);
  if (!document.isObject() || !document.object().value(ProjectLabels::EFFECTS).isArray())
  {
    *reason = QObject::tr("The clipboard holds no effects.");
    return effects;
  }
  const QJsonArray array = document.object().value(ProjectLabels::EFFECTS).toArray();
  for (qsizetype i = 0; i < array.size(); i++)
  {
    if (!array.at(i).isObject())
    {
      qWarning().noquote() << QStringLiteral("Pasting: skipping effects[%1], which is not an object").arg(i);
      continue;
    }
    // A pasted effect is a new one: it never takes the id of another.
    QJsonObject obj = array.at(i).toObject();
    obj.remove(ProjectLabels::ID);
    const QString type = ProjectTypes::typeOf(obj);
    if (!EffectTypeRegistry::instance().find(type))
    {
      qWarning().noquote() << QStringLiteral("Pasting: skipping effects[%1], of type \"%2\", which this version does not know").arg(i).arg(type);
      continue;
    }
    effects.append(Effect::ptr(Effect::fromJson(obj)));
  }
  if (effects.isEmpty())
    *reason = QObject::tr("The clipboard holds no effects that MapMap knows.");
  return effects;
}

IsfEffect::IsfEffect(const ShaderPtr& shader, uid id)
  : Effect(id),
    _shader(shader)
{
  SettingGroup* root = settings();
  int order = 0;
  for (const IsfShader::Group& group : _shader->groups())
    root->describeDisplayGroup(group.id, group.label, order++, group.collapsed);
  for (const IsfShader::Input& input : _shader->inputs())
  {
    // Points have no text form: this class reads and writes them (see read()).
    SettingInfo info = input.setting;
    if (input.type == IsfShader::Point2D)
      info.notStored();
    root->addSetting(info);
  }
}

Effect* IsfEffect::clone() const
{
  IsfEffect* copy = new IsfEffect(_shader);
  QJsonObject saved;
  const_cast<IsfEffect*>(this)->write(saved);
  saved.remove(ProjectLabels::ID);
  copy->read(saved);
  return copy;
}

QStringList IsfEffect::_reservedKeys() const
{
  QStringList keys = Effect::_reservedKeys() << QLatin1String(SHADER_HASH_KEY);
  for (const IsfShader::Input& input : _shader->inputs())
    if (input.type == IsfShader::Point2D)
      keys << input.name;
  return keys;
}

void IsfEffect::read(const QJsonObject& obj)
{
  Effect::read(obj);

  // Points have no text form: they are written as [x, y].
  for (const IsfShader::Input& input : _shader->inputs())
  {
    if (input.type != IsfShader::Point2D)
      continue;
    const QJsonArray point = obj.value(input.name).toArray();
    if (point.size() == POINT_COORDINATES && point.at(0).isDouble() && point.at(1).isDouble())
      settings()->find(input.name)->setValue(QPointF(point.at(0).toDouble(), point.at(1).toDouble()));
    else if (obj.contains(input.name))
      qWarning() << effectName() << "setting" << input.name << "cannot be read from"
                 << obj.value(input.name) << ": skipped";
  }

  const QString savedHash = obj.value(QLatin1String(SHADER_HASH_KEY)).toString();
  if (!savedHash.isEmpty() && savedHash != _shader->hash())
    qWarning().noquote() << QStringLiteral("The shader %1 of the effect %2 changed since the project was saved.")
                            .arg(_shader->id()).arg(getId());
}

void IsfEffect::write(QJsonObject& obj)
{
  Effect::write(obj);
  for (const IsfShader::Input& input : _shader->inputs())
  {
    if (input.type != IsfShader::Point2D)
      continue;
    const QPointF point = settings()->find(input.name)->value().toPointF();
    obj[input.name] = QJsonArray({ point.x(), point.y() });
  }
  obj[QLatin1String(SHADER_HASH_KEY)] = _shader->hash();
}

PendingEffect::PendingEffect(const QJsonObject& saved, uid id)
  : Effect(id),
    _typeName(ProjectTypes::typeOf(saved)),
    _saved(saved)
{
}

Effect* PendingEffect::clone() const
{
  PendingEffect* copy = new PendingEffect(_saved);
  copy->read(_saved);
  copy->setEnabled(isEnabled());
  copy->setMix(mix());
  return copy;
}

void PendingEffect::read(const QJsonObject& obj)
{
  _saved = obj;
  Effect::read(obj);
}

void PendingEffect::write(QJsonObject& obj)
{
  obj = _saved;
  obj.remove(ProjectLabels::CLASS_NAME);
  obj[ProjectLabels::TYPE] = _typeName;
  obj[ProjectLabels::ID] = int(getId());
  // Written when the file had it or it was changed.
  if (_saved.contains(QLatin1String(ProjectLabels::EFFECT_ENABLED)) || !isEnabled())
    obj[QLatin1String(ProjectLabels::EFFECT_ENABLED)] = isEnabled();
  if (_saved.contains(QLatin1String(ProjectLabels::EFFECT_MIX)) || mix() != FULL_MIX)
    obj[QLatin1String(ProjectLabels::EFFECT_MIX)] = mix();
}

} // namespace mmp
