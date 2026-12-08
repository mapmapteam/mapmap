/*
 * Mapping.h
 *
 * (c) 2013-2026 Sofian Audry
 * (c) 2013-2026 Alexandre Quessy
 * (c) 2014 Vasilis Liaskovitis
 * (c) 2016-2019 Dame Diongue
 * (c) 2017 carlesgutierrez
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

#ifndef LAYER_H_
#define LAYER_H_

#include <QtGlobal>
#include <QRectF>
#include <functional>
#include <memory>

#include "BlendMode.h"
#include "Shape.h"
#include "Source.h"

#include "Element.h"
#include "Group.h"

#include "UidAllocator.h"

#include "MetaObjectRegistry.h"

#include "ProjectLabels.h"

namespace mmp {

class EffectStackImage;

// TODO: replace by ProjectAttribute
//#include "ProjectWriter.h"

/**
 * Mapping is the central concept of this software.
 *
 * A Mapping represents a relationship between an input Source and
 * and output Shape where the source (possibly modified by some other
 * attributes or an input Shape in the case of TextureMapping) is
 * projected on the output shape.
 *
 * Mapping instances are stacked as layers by the MappingManager. One
 * can thus change their opacity level, toggle their visibility, set
 * them in "solo" mode and lock them.
 */
class Layer : public Element
{
  Q_OBJECT

protected:
  /// The input Source instance.
  Source::ptr _source;

  /// The output Shape instance.
  MShape::ptr _shape;

  /// The (optional) input Shape instance.
  MShape::ptr _inputShape;

private:
  static UidAllocator allocator;

  bool _isSolo;
  bool _isVisible;
  BlendMode _blendMode;
  int _depth; // depth of the layer

  /// Set while one mesh takes the grid of the other, so that its notification is not sent back.
  bool _keepingMeshGridsEqual;

  /// When both shapes are free shapes: the affine transform from the output outline to the
  /// input outline. The input outline is always this image of the output outline.
  QTransform _pathOutputToInput;

  /// Set while the input outline is moved to follow the output one, so that its
  /// notification is not taken for a move of the input outline.
  bool _keepingPathsEqual;

  /// The group of the layer, or a null pointer. Set by the MappingManager.
  Group::ptr _group;

  /// Follows the lock of the group, to lock the shapes with it, and the settings of its
  /// effects, to draw the image of the effects again.
  QMetaObject::Connection _groupConnection;
  /// Follows the list of the effects of the group, to draw the image of the effects again.
  QMetaObject::Connection _groupEffectsConnection;

  // Makes the outline in the source follow the handles of a free shape.
  QMetaObject::Connection _pathHandlesConnection;

  /// Asks the MappingManager of the layer to put it in a group (the setting "group_id").
  std::function<bool(uid)> _groupAssigner;

  /// Asks the MappingManager of the layer to move it to a row of the stack (the setting
  /// "depth", written by OSC or MCP). Unset while the layer is read from a project file.
  std::function<bool(int)> _depthMover;

  /// The image of all the effects of the layer but the last one, made the first time it is
  /// drawn (see updateEffectImage()).
  std::unique_ptr<EffectStackImage> _effectImage;
  /// True when an effect or their order changed since the image was drawn.
  bool _effectDue;
  /// The part of the source the image was drawn from, and the version of its image then.
  QRectF _effectPart;
  quint64 _effectSourceVersion;
  /// The source the image was drawn from; only compared, never followed.
  const Texture* _effectSource;
  /// True when the image covers the whole source, not only the part.
  bool _effectWholeSource;

  friend class MappingManager;

protected:
  Layer(int id=NULL_UID);
  Layer(Source::ptr source, uid id=NULL_UID);
  Layer(Source::ptr source, MShape::ptr shape, uid id=NULL_UID);
  Layer(Source::ptr source, MShape::ptr shape, MShape::ptr inputShape, uid id=NULL_UID);

public:
  typedef QSharedPointer<Layer> ptr;

  virtual ~Layer();

  static const UidAllocator& getUidAllocator() { return allocator; }

  /**
   * Sets up this Mapping: its Source and its Shape.
   * Calls the build() method of its Source and Shape.
   */
  void build() override {
    _source->build();
    _shape->build();
    if (hasInputShape())
      _inputShape->build();
  }

  /// The type of the mapping (expressed as a string).
  virtual MShape::ShapeType getType() const = 0;

  // Return copy of this mapping.
  virtual Layer* clone() const = 0;

	/// Returns true iff source is compatible with mapping.
	virtual bool sourceIsCompatible(Source::ptr source) const = 0;

  /// Returns the source.
  Source::ptr getSource() const { return _source; }

	/// Returns source id.
	uid getSourceId() const { return _source->getId(); }

  /// Returns the (output) shape.
  MShape::ptr getShape() const { return _shape; }

  /// Returns true iff the mapping possesses an input (source) shape.
  virtual bool hasInputShape() const { return !_inputShape.isNull(); }

  /// Returns the input (source) shape (if this mapping has one) or a null pointer if not.
  virtual MShape::ptr getInputShape() const { return _inputShape; }

  /// A layer draws the effects that do not need the position on the screen (see
  /// Effect::canDrawOnLayer()).
  bool canDrawEffect(const Effect& effect) const override;

  /**
   * Returns the effects the layer is drawn with, in the order they apply: its own active
   * effects, then those of its group (see Element::activeEffects()).
   */
  QList<Effect*> drawnEffects() const;

  /**
   * Draws, when it is due, the image of all the effects of the layer but the last one, which
   * is drawn with the shape and reads this image. The image is the part of the image that
   * source shows (Texture::bindShown()) with those effects, at the size of the part rounded up
   * by steps, so that tiny moves of the input shape do not make its texture again. When
   * wholeSource is true, it is the whole image of the source, at its size rounded up by the
   * same steps, the part at its place (see EffectStackImage::render()).
   *
   * It is due when the image the source shows may have changed (Texture::shownVersion()), when
   * an effect or their order changed, or when the part changed: drawn by the first output view
   * that paints a frame, read by the others. MUST be called with a current GL context, after
   * Texture::updateShown(). Leaves texture unit 0 unbound.
   *
   * @param effects the effects drawn into the image, in order
   * @param part the part of the image of the source, in texture coordinates (see
   *        EffectRenderer::layerPart())
   * @param partSize the size of the part, in pixels of the source: RENDERSIZE for the effects
   * @param wholeSource true when an effect of the layer reads around the part (see
   *        Effect::readsAroundThePart())
   * @return false when none of the effects can be drawn
   */
  bool updateEffectImage(Texture& source, const QList<Effect*>& effects, const QRectF& part, const QSizeF& partSize,
                         bool wholeSource = false);

  /// Binds the image of updateEffectImage() to texture unit 0; its first row is the bottom.
  void bindEffectImage();

  /// Returns how many times the image of the effects was drawn.
  int effectRenderCount() const;

  /// Returns the size of the image of the effects, empty before it is drawn.
  QSize effectImageSize() const;

  /// Returns how many textures the image of the effects made.
  int effectTextureCount() const;

  virtual void setSolo(bool solo);
  virtual void setVisible(bool visible);

  /// Sets how the layer mixes with what is drawn under it, in the output views.
  void setBlendMode(BlendMode mode);

  /// Returns how the layer mixes with what is drawn under it.
  BlendMode getBlendMode() const { return _blendMode; }
  virtual void setDepth(int depth);

  void setLocked(bool locked) override;

  virtual bool isSolo() const      { return _isSolo; }
  virtual bool isVisible() const   { return _isVisible; }
  virtual int getDepth() const { return _depth; }

  virtual void toggleSolo()    { setSolo(!isSolo()); }
  virtual void toggleVisible() { setVisible(!isVisible()); }

  /// Returns the opacity it is drawn at: its own, times that of its source and of its group.
  virtual float getComputedOpacity() const
  {
    return getOpacity() * _source->getOpacity() * (_group.isNull() ? 1.0f : _group->getOpacity());
  }

  /// Returns the group of the layer, or a null pointer when it is in none.
  Group::ptr getGroup() const { return _group; }

  /// Returns the id of the group of the layer, or NULL_UID.
  uid getGroupId() const { return _group.isNull() ? NULL_UID : _group->getId(); }

  /// Returns true when its group is locked: the layer is then locked too, whatever its own lock.
  bool isLockedByGroup() const { return !_group.isNull() && _group->isLocked(); }

  virtual void setSource(Source::ptr source);
	virtual void setSourceById(uid sourceId);

  /// Replaces the output shape and shows its settings under "output".
  virtual void setShape(MShape::ptr s);

  /// Replaces the input shape and shows its settings under "input".
  virtual void setInputShape(MShape::ptr s);

  /// Reads the layer from JSON. Does not set the source: see ProjectReader.
  void read(const QJsonObject& obj) override;
  void write(QJsonObject& obj) override;

  /// Notifies the change, then, when the output and input shapes are both meshes and the grid
  /// of one changed, gives the other the same grid: a texture is drawn quad by quad.
  void settingValueChanged(const QString& path, const QVariant& value) override;

  /// Function used to find a source from its uid (eg. a MappingManager lookup).
  typedef std::function<Source::ptr(uid)> SourceResolver;

  /// Sets the function used by setSourceById() (eg. when the "source_id"
  /// property is changed through OSC or MCP).
  static void setSourceResolver(SourceResolver resolver);

  /// Function listing the sources of the project (eg. those of a MappingManager).
  typedef std::function<QVector<Source::ptr>()> SourceLister;

  /// Sets the function giving the options of the "source_id" setting: the
  /// compatible sources among those it lists.
  static void setSourceLister(SourceLister lister);

protected:
  /// Sets the group of the layer, follows its lock, and notifies "group_id". Only the
  /// MappingManager calls it: it keeps the layers of a group together in the stack.
  void _setGroup(const Group::ptr& group);

  /// Locks the shapes when the layer or its group is locked.
  void _applyLockToShapes();

  /// Configures shape according to its role (output shapes may be distorted in perspective).
  static void _assignShapeRole(const MShape::ptr& shape, bool isOutput);

  /// The source id is resolved by the caller (see ProjectReader); the shapes are read and
  /// written by Layer::read() and Layer::write().
  QStringList _reservedKeys() const override;

  static SourceResolver _sourceResolver;
  static SourceLister _sourceLister;

  /// Sets the source with this id; returns false when it is unknown or incompatible.
  bool _setSourceById(uid sourceId);

  /// Returns the compatible sources listed by the source lister, as options of "source_id".
  QList<SettingOption> _sourceOptions() const;

  /// Takes the settings of the shapes out of the tree, before the shapes change or go away.
  void _unmountShapes();

  /// Shows the settings of the output shape under "output", then those of the input shape under "input".
  void _mountShapes();

  /// Gives the other mesh the grid of the mesh whose grid setting changed at path, when
  /// both shapes are meshes.
  void _keepMeshGridsEqual(const QString& path);

  /**
   * Keeps the two outlines of a free shape the same drawing, when the shape settings at path
   * changed. The output outline is free, and the input one follows it by the transform that
   * linked them before: the image does not slide in the shape when a vertex of the output
   * is moved, added or removed. Moving the whole output refits the transform and leaves
   * the input outline in place. The input outline only moves as a whole: a vertex of it
   * moved alone goes back in place, and a whole change refits the transform.
   */
  void _keepPathsEqual(const QString& path);

  /// Fits the transform between two free shapes with matching vertex counts. If updateInput
  /// is true, also puts the input outline exactly on the image of the output outline.
  void _fitPathTransform(bool updateInput = true);

  /// Puts the input outline of a free shape on the image of the output outline.
  void _followOutputPath();

  void _readShape(const QJsonObject& obj, bool isOutput);
  void _writeShape(QJsonObject& obj, bool isOutput);
};

/**
 * Object whose source is an image texture. In the case of a texture mapping we require
 * an additional input shape to specify the area on the image where we pick the pixels.
 */
class TextureLayer : public Layer
{
  Q_OBJECT
public:
  Q_INVOKABLE TextureLayer(int id=NULL_UID)
    : Layer(id) {}

  /// Returns its type in project files.
  QString typeName() const override { return ProjectTypes::TEXTURE_LAYER; }

  TextureLayer(Source::ptr source,
                 MShape::ptr shape,
                 MShape::ptr inputShape, uid id=NULL_UID)
    : Layer(source, shape, inputShape, id)
  {
    // Only supports shape of the same type (for now).
    Q_ASSERT(shape->getType() == inputShape->getType());
  }

  // Return copy of this mapping.
  /// Returns a copy of this layer, its effects copied with new ids, in the same blend mode.
  virtual Layer* clone() const {
    MShape::ptr shape(_shape->clone());
    MShape::ptr inputShape(_inputShape->clone());
    TextureLayer* copy = new TextureLayer(_source, shape, inputShape);
    copy->copyEffectsFrom(*this);
    copy->setBlendMode(getBlendMode());
    return copy;
  }

  /// Returns true iff the mapping possesses an input (source) shape.
  virtual bool hasInputShape() const { return true; }

	/// Returns true iff source is compatible with mapping.
	virtual bool sourceIsCompatible(Source::ptr source) const;

  virtual MShape::ShapeType getType() const {
    return getShape()->getType();
  }
};

}

#endif /* LAYER_H_ */
