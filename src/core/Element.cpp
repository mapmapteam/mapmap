/*
 * Element.cpp
 *
 * (c) 2013-2026 Sofian Audry
 * (c) 2014-2026 Alexandre Quessy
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

#include "Element.h"

#include "Effect.h"

#include <QDebug>

namespace mmp {

/// Lowest opacity of an element: fully transparent.
static const float MIN_OPACITY = 0.0f;
/// Highest opacity of an element: fully opaque.
static const float MAX_OPACITY = 1.0f;
/// Factor between the opacity and the percentage shown to the user.
static const double OPACITY_DISPLAY_SCALE = 100.0;

Element::Element(uid id, UidAllocator* allocator) : _name(""), _isLocked(false), _opacity(MAX_OPACITY), _allocator(allocator)
{
  if (id == NULL_UID)
    id = allocator->allocate();
  else
  {
    Q_ASSERT(!allocator->exists(id));
    allocator->reserve(id);
  }
  // Assign id.
  _id = id;

  SettingGroup* root = settings();
  root->setListener(this);

  root->addSetting(SettingInfo::integer("id", tr("ID"))
                   .readOnly().notStored()
                   .description(tr("The number that identifies this element in the project.")))
      ->bind([this]() { return QVariant(int(getId())); },
             [](const QVariant&) { return false; });

  root->addSetting(SettingInfo::text("name", tr("Name"))
                   .hidden()
                   .description(tr("The name shown in the lists and used to find this element by OSC.")))
      ->bind([this]() { return QVariant(getName()); },
             [this](const QVariant& value) { setName(value.toString()); return true; });

  root->addSetting(SettingInfo::boolean("locked", tr("Locked"))
                   .hidden()
                   .description(tr("Whether this element is protected from changes made with the mouse, the keyboard and controllers.")))
      ->bind([this]() { return QVariant(isLocked()); },
             [this](const QVariant& value) { setLocked(value.toBool()); return true; });

  root->addSetting(SettingInfo::number("opacity", tr("Opacity"))
                   .valueType(QMetaType::Float)
                   .bounds(MIN_OPACITY, MAX_OPACITY)
                   .defaultValue(MAX_OPACITY)
                   .unit(SettingInfo::Percent)
                   .displayScale(OPACITY_DISPLAY_SCALE)
                   .modulable()
                   .description(tr("How opaque this element is, from fully transparent to fully opaque.")))
      ->bind([this]() { return QVariant(getOpacity()); },
             [this](const QVariant& value) { setOpacity(value.toFloat()); return true; });
}

Element::~Element() {
  // The effects may outlive the element, kept by the undo history.
  settings()->setListener(nullptr);
  _unmountEffects();
  _allocator->free(_id);
}

void Element::setName(const QString& name)
{
  if (name != _name)
  {
    _name = name;
    _emitPropertyChanged("name");
  }
}

void Element::setLocked(bool locked)
{
  if (locked != _isLocked)
  {
    _isLocked = locked;
    _emitPropertyChanged("locked");
  }
}

void Element::setOpacity(float opacity)
{
  // The bounds are those of the setting.
  bool ok = false;
  const QVariant clean = settings()->find("opacity")->sanitized(opacity, &ok);
  if (!ok)
    return;
  opacity = clean.toFloat();
  if (opacity != _opacity)
  {
    _opacity = opacity;
    _emitPropertyChanged("opacity");
  }
}

void Element::read(const QJsonObject& obj)
{
  Serializable::read(obj);

  // Check id.
  Q_ASSERT(_id == obj["id"].toInt());

  _readEffects(obj);
}

void Element::write(QJsonObject& obj)
{
  Serializable::write(obj);
  // Set id.
  obj["id"] = getId();

  // Nothing without an effect, so that a project without effects keeps its bytes.
  if (_effects.isEmpty())
    return;
  QJsonArray effects;
  for (const Effect::ptr& effect : std::as_const(_effects))
  {
    QJsonObject effectObj;
    effect->write(effectObj);
    effects.append(effectObj);
  }
  obj[ProjectLabels::EFFECTS] = effects;
}

void Element::_readEffects(const QJsonObject& obj)
{
  while (!_effects.isEmpty())
    takeEffect(_effects.first()->getId());
  if (!obj.contains(ProjectLabels::EFFECTS))
    return;

  const QJsonValue value = obj.value(ProjectLabels::EFFECTS);
  if (!value.isArray())
  {
    qWarning() << "Element" << getId() << ": its effects are not an array: skipped";
    return;
  }
  const QJsonArray effects = value.toArray();
  for (qsizetype i = 0; i < effects.size(); i++)
  {
    if (!effects.at(i).isObject())
    {
      qWarning().noquote() << QStringLiteral("Element %1: skipping effects[%2], which is not an object").arg(getId()).arg(i);
      continue;
    }
    Effect::ptr effect(Effect::fromJson(effects.at(i).toObject()));
    if (effect.isNull())
      continue;
    if (!_effects.isEmpty())
      qWarning().noquote() << QStringLiteral("Element %1: the effect %2 is kept but does nothing: "
                                             "this version draws one effect per source or layer.")
                              .arg(getId()).arg(effect->getId());
    insertEffect(int(_effects.size()), effect);
  }
}

Effect::ptr Element::effectById(uid effectId) const
{
  for (const Effect::ptr& effect : _effects)
    if (effect->getId() == effectId)
      return effect;
  return Effect::ptr();
}

Effect* Element::activeEffect() const
{
  // At no mix, the image is the same without drawing the effect.
  if (_effects.isEmpty() || !_effects.first()->isEnabled() || _effects.first()->mix() <= 0.0)
    return nullptr;
  return _effects.first().data();
}

void Element::insertEffect(int index, const Effect::ptr& effect)
{
  if (effect.isNull() || _effects.contains(effect))
  {
    qWarning() << "Element" << getId() << ": an effect that is null or already there is not added";
    return;
  }
  SettingGroup* root = settings();
  SettingGroup* group = static_cast<SettingGroup*>(root->findNode(ProjectLabels::EFFECT));
  if (!group)
  {
    // Made with the first effect, so that an element without effects has the same tree as before.
    group = root->addGroup(ProjectLabels::EFFECT);
    group->setHiddenFromPanel(true);
  }
  _effects.insert(qBound(0, index, int(_effects.size())), effect);
  group->mount(QString::number(effect->getId()), effect->settings());
  emit effectsChanged(getId());
}

Effect::ptr Element::takeEffect(uid effectId, int* index)
{
  for (int i = 0; i < _effects.size(); i++)
  {
    if (_effects.at(i)->getId() != effectId)
      continue;
    Effect::ptr effect = _effects.takeAt(i);
    SettingGroup* root = settings();
    if (SettingGroup* group = static_cast<SettingGroup*>(root->findNode(ProjectLabels::EFFECT)))
    {
      group->unmount(QString::number(effectId));
      if (_effects.isEmpty())
        root->remove(ProjectLabels::EFFECT);
    }
    if (index)
      *index = i;
    emit effectsChanged(getId());
    return effect;
  }
  return Effect::ptr();
}

bool Element::moveEffect(uid effectId, int index)
{
  for (int from = 0; from < _effects.size(); from++)
  {
    if (_effects.at(from)->getId() != effectId)
      continue;
    const int to = qBound(0, index, int(_effects.size()) - 1);
    if (to == from)
      return false;
    _effects.move(from, to);
    emit effectsChanged(getId());
    return true;
  }
  return false;
}

void Element::copyEffectsFrom(const Element& other)
{
  for (const Effect::ptr& effect : other.effects())
    insertEffect(int(_effects.size()), Effect::ptr(effect->clone()));
}

void Element::_unmountEffects()
{
  SettingGroup* root = settings();
  SettingGroup* group = static_cast<SettingGroup*>(root->findNode(ProjectLabels::EFFECT));
  if (!group)
    return;
  for (const Effect::ptr& effect : std::as_const(_effects))
    if (group->findNode(QString::number(effect->getId())))
      group->unmount(QString::number(effect->getId()));
}

void Element::settingValueChanged(const QString& path, const QVariant& value)
{
  emit settingChanged(getId(), path, value);
}

void Element::settingStructureChanged()
{
  emit settingsStructureChanged(getId());
}

void Element::_emitPropertyChanged(const QString& propertyName)
{
  SettingNode* node = settings()->findNode(propertyName);
  if (!node)
  {
    qWarning() << "Element" << getId() << "has no setting" << propertyName << "to notify";
    return;
  }

  if (node->kind() == SettingNode::SettingKind)
    static_cast<Setting*>(node)->notifyChanged();
  else if (node->kind() == SettingNode::ListKind)
    static_cast<SettingList*>(node)->notifyChanged();
}

}
