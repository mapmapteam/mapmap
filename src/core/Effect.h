/*
 * Effect.h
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

#ifndef EFFECT_H_
#define EFFECT_H_

#include <QJsonObject>
#include <QSharedPointer>

#include "IsfShader.h"
#include "Serializable.h"
#include "UidAllocator.h"

namespace mmp {

/**
 * An effect put on a source or on a layer: it changes the image of the source, so all the
 * shapes that use it, or only the pixels of the shape of the layer.
 *
 * An effect has a type (see EffectTypeRegistry), an id unique among the effects of the
 * project, the settings "enabled" and "mix", and its own settings. Its element shows its settings
 * under "effect/<id>" (see Element::insertEffect()): OSC, MCP and links reach them there.
 * It is written in project files in the array "effects" of its element.
 */
class Effect : public Serializable
{
  Q_OBJECT

public:
  typedef QSharedPointer<Effect> ptr;

  /// Frees the id.
  ~Effect() override;

  /// Returns the ids of the effects of the project.
  static const UidAllocator& getUidAllocator() { return allocator; }

  /// Returns the id of the effect.
  uid getId() const { return _id; }

  /// Returns true when the effect acts; false leaves the image as it is.
  bool isEnabled() const { return _enabled; }

  /// Turns the effect on or off; notifies the setting "enabled".
  void setEnabled(bool enabled);

  /// Returns how much of the effect shows, from 0 (the image as it is) to 1 (the effect
  /// alone, the default).
  double mix() const { return _mix; }

  /// Sets how much of the effect shows, kept from 0 to 1; notifies the setting "mix".
  void setMix(double mix);

  /// Returns the translated name of the kind of effect, such as "Color Adjustment".
  virtual QString effectName() const = 0;

  /// Returns the shader that draws the effect, or nullptr when it cannot be drawn, as an
  /// effect of a type this version of MapMap does not know.
  virtual const IsfShader* shader() const { return nullptr; }

  /// Returns true when the effect can be drawn on a source.
  bool canDrawOnSource() const { return shader() != nullptr; }

  /// Returns true when the effect can be drawn on a layer: it does not read the position
  /// of the pixel on the screen, which says nothing of the image there.
  bool canDrawOnLayer() const { return shader() != nullptr && !shader()->readsFragCoord(); }

  /// Returns true when the effect can be drawn on a group of layers: it reads its image only
  /// at the pixel it draws, so that it gives the same image on each layer of the group (see
  /// IsfShader::readsOnlyItsPixel()).
  bool canDrawOnGroup() const { return canDrawOnLayer() && shader()->readsOnlyItsPixel(); }

  /// Returns true when the effect, on a layer, reads the source around the part the layer
  /// shows (EXTENT "source", see IsfShader::extent()).
  bool readsAroundThePart() const { return shader() != nullptr && shader()->extent() == IsfShader::SourceExtent; }

  /// Returns a copy of the effect with a new id and the same settings.
  virtual Effect* clone() const = 0;

  /**
   * Makes an effect from an entry of the array "effects" of a project file: of its class
   * when its type is registered, otherwise kept as it was read (see PendingEffect). Returns
   * nullptr, with a warning, when the entry has no type. An id that is missing or already
   * taken is replaced by a new one, with a warning.
   */
  static Effect* fromJson(const QJsonObject& obj);

  /**
   * Returns effects as the text put in the clipboard: a JSON object whose array "effects" is
   * written as in a project file, without the ids, which pasted effects do not keep.
   */
  static QString effectsToText(const QList<QSharedPointer<Effect>>& effects);

  /**
   * Reads effects from a text written by effectsToText(), or by hand: each one with a new id.
   * An entry that cannot be read, or whose type this version does not know, is skipped with
   * a warning. Returns no effect, with the reason, when the text holds none.
   */
  static QList<QSharedPointer<Effect>> effectsFromText(const QString& text, QString* reason);

  /// Writes the settings, then the id.
  void write(QJsonObject& obj) override;

protected:
  /// Declares the settings "enabled" and "mix"; a new id is given when id is NULL_UID.
  explicit Effect(uid id);

  /// The id is given to the constructor and written by write().
  QStringList _reservedKeys() const override;

private:
  static UidAllocator allocator;

  uid _id;
  bool _enabled;
  double _mix;
};

/**
 * An effect drawn by a shader read from an ISF file that has an "inputImage" (see
 * IsfShader::isEffect()). Its type is the identifier of the shader; each input of the shader
 * is a setting. It is written with a hash of the file, so that a project opened with another
 * version of the file says so.
 */
class IsfEffect : public Effect
{
  Q_OBJECT

public:
  /// The shader shared by the effects of a kind.
  typedef QSharedPointer<const IsfShader> ShaderPtr;

  /// Makes an effect of a shader that IsfShader::isValid() and IsfShader::isEffect().
  explicit IsfEffect(const ShaderPtr& shader, uid id = NULL_UID);

  /// Returns the identifier of the shader.
  QString typeName() const override { return _shader->id(); }

  QString effectName() const override { return _shader->name(); }

  const IsfShader* shader() const override { return _shader.data(); }

  Effect* clone() const override;

  /// Reads the settings, the points included; warns when the project was saved with another
  /// version of the shader file.
  void read(const QJsonObject& obj) override;

  /// Writes the settings, the points included, the id and the hash of the shader file.
  void write(QJsonObject& obj) override;

protected:
  QStringList _reservedKeys() const override;

private:
  ShaderPtr _shader;
};

/**
 * An effect of a type that this version of MapMap does not know, such as a shader that is
 * not installed. It is not drawn: the image passes unchanged. It is written back as it was
 * read, with its type; only "enabled" and "mix" can be changed.
 */
class PendingEffect : public Effect
{
  Q_OBJECT

public:
  /// Makes a pending effect from an effect as a project file gives it.
  explicit PendingEffect(const QJsonObject& saved, uid id = NULL_UID);

  /// Returns the type the effect has in the project file.
  QString typeName() const override { return _typeName; }

  /// Returns the type, since its name is not known.
  QString effectName() const override { return _typeName; }

  Effect* clone() const override;

  /// Reads "enabled" and "mix"; the rest is kept as read.
  void read(const QJsonObject& obj) override;

  /// Writes the effect as it was read, with its id, "enabled" and "mix".
  void write(QJsonObject& obj) override;

private:
  QString _typeName;
  QJsonObject _saved;
};

} // namespace mmp

#endif /* EFFECT_H_ */
