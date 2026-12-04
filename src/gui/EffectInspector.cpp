/*
 * EffectInspector.cpp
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

#include "EffectInspector.h"

#include "Effect.h"
#include "ProjectLabels.h"

namespace mmp {

namespace {

/// Key of the page of an effect, which names its groups in the preferences.
const char* const EFFECT_PAGE_KEY = "effect";

} // namespace

EffectInspector::EffectInspector(QWidget* parent)
  : Inspector(parent),
    _kind(LinkTarget::SourceElement),
    _ownerId(NULL_UID),
    _effectId(NULL_UID)
{
}

void EffectInspector::showEffect(Element* owner, LinkTarget::ElementKind kind, uid effectId, const QString& notice)
{
  clearEffect();
  const Effect::ptr effect = owner ? owner->effectById(effectId) : Effect::ptr();
  if (effect.isNull())
    return;

  _owner = owner;
  _kind = kind;
  _ownerId = owner->getId();
  _effectId = effectId;
  setHeader(effect->effectName(), tr("Effect"));
  InspectorPage* page = addPage(tr("Effect"), owner->settings(), EFFECT_PAGE_KEY);
  page->setFocusGroup(QString("%1/%2").arg(ProjectLabels::EFFECT).arg(effectId));
  page->setNotice(notice);

  _connections << connect(owner, &Element::settingChanged, page,
                          [page](uid, const QString& path, const QVariant&) { page->refresh(path); });
  _connections << connect(owner, &Element::settingsStructureChanged, page, &InspectorPage::rebuild);
  // Taken from its owner (removed, undone, replaced) or with its owner: the page goes.
  _connections << connect(owner, &Element::effectsChanged, this, [this]() {
    if (_owner.isNull() || _owner->effectById(_effectId).isNull())
      clearEffect();
  });
  _connections << connect(owner, &QObject::destroyed, this, &EffectInspector::clearEffect);
}

void EffectInspector::clearEffect()
{
  for (const QMetaObject::Connection& connection : std::as_const(_connections))
    disconnect(connection);
  _connections.clear();
  _owner.clear();
  _ownerId = NULL_UID;
  _effectId = NULL_UID;
  clearPages();
  setHeader(QString(), QString());
}

}
