/*
 * Element.h
 *
 * (c) 2016-2026 Sofian Audry
 * (c) 2026 Alexandre Quessy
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

#ifndef ELEMENT_H_
#define ELEMENT_H_

#include <QtGlobal>
#include <QObject>
#include <QIcon>
#include <QList>
#include <QSharedPointer>

#include "Serializable.h"
#include "UidAllocator.h"

#include <QEvent>

namespace mmp {

class Effect;

/**
 * An object of the project that the user names and adjusts: a source or a layer.
 *
 * Each element declares its settings in its constructor, in the tree returned by settings(),
 * and relays the notifications of that tree as the Qt signals settingChanged() and
 * settingsStructureChanged().
 *
 * An element keeps a list of effects (see Effect). The settings of each one are shown under
 * "effect/<id of the effect>", in a group the panel leaves out of the pages of the element.
 * The effects apply one after the other, in the order of the list (see activeEffects()).
 */
class Element : public Serializable, public SettingListener
{
  Q_OBJECT

public:
  typedef QSharedPointer<Element> ptr;

  Element(uid id, UidAllocator* allocator);
  virtual ~Element();

  uid getId() const { return _id; }

  virtual void setName(const QString& name);
  virtual QString getName() const { return _name; }

  virtual float getOpacity() const { return _opacity; }
  virtual void setOpacity(float opacity);

  virtual bool isLocked() const    { return _isLocked; }
  virtual void setLocked(bool locked);
  virtual void toggleLocked()  { setLocked(!isLocked()); }

  virtual void build() {}

  virtual QIcon getIcon() const { return QIcon(); }

  /// Reads the settings and the effects; an effect that cannot be read is skipped with a warning.
  void read(const QJsonObject& obj) override;

  /// Writes the settings, then the effects, only when there is one.
  void write(QJsonObject& obj) override;

  /// Returns the effects, in order.
  const QList<QSharedPointer<Effect>>& effects() const { return _effects; }

  /// Returns the effect with this id, or a null pointer.
  QSharedPointer<Effect> effectById(uid effectId) const;

  /**
   * Returns the effects that act, in the order they apply: those that are enabled, mixed
   * above zero and that this element can draw (see canDrawEffect()). The first one reads the
   * image of the element, each next one the image the previous one gave.
   */
  QList<Effect*> activeEffects() const;

  /// Returns true when this element can draw the effect; no element can by default.
  virtual bool canDrawEffect(const Effect& effect) const { Q_UNUSED(effect); return false; }

  /**
   * Puts an effect at index in the list, kept within the list, and shows its settings under
   * "effect/<id>". Refused, with a warning, when the effect is null or already in the list.
   */
  void insertEffect(int index, const QSharedPointer<Effect>& effect);

  /// Takes an effect out of the list and its settings out of the tree; returns it, or a null
  /// pointer when the element has no effect of this id. index receives where it was.
  QSharedPointer<Effect> takeEffect(uid effectId, int* index = nullptr);

  /**
   * Moves the effect with this id to index in the list, kept within the list. Its id, its
   * settings and the links to them stay the same. Returns false, and changes nothing, when the
   * element has no effect of this id or the effect is already there.
   */
  bool moveEffect(uid effectId, int index);

  /// Returns the rank just after the effect with this id, where a new effect goes; the end of
  /// the list when the element has no effect of this id.
  int effectRankAfter(uid effectId) const;

  /// Adds a copy of each effect of other, with new ids, after the effects of this element.
  void copyEffectsFrom(const Element& other);

  /// Relays a change of value of the tree as settingChanged().
  void settingValueChanged(const QString& path, const QVariant& value) override;

  /// Relays a change of the shape of the tree as settingsStructureChanged().
  void settingStructureChanged() override;

signals:
  /// Emitted when the value of the setting at path, relative to settings(), changed.
  void settingChanged(uid id, QString path, QVariant value);

  /// Emitted when a setting was added or removed, a list resized or a setting made (un)available.
  void settingsStructureChanged(uid id);

  /// Emitted when an effect was added to, taken from or moved within the list.
  void effectsChanged(uid id);

protected:
  /// Notifies the current value of the setting, or of the list, with this id: for setters
  /// that changed the value outside the tree.
  void _emitPropertyChanged(const QString& propertyName);

  /// The id is given to the constructor and written by Element::write().
  QStringList _reservedKeys() const override
  {
    return Serializable::_reservedKeys() << ProjectLabels::ID << ProjectLabels::EFFECTS;
  }

  /// Takes the settings of every effect out of the tree; for destructors that need the tree
  /// before it goes away.
  void _unmountEffects();

private:
  /// Reads the array "effects" of a project file.
  void _readEffects(const QJsonObject& obj);

  QList<QSharedPointer<Effect>> _effects;
  uid _id;
  QString _name;
  bool _isLocked;
  float _opacity;
  UidAllocator* _allocator;
};

}

#endif /* MOBJECT_H_ */
