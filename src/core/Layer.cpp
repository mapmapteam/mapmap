/*
 * Mapping.cpp
 *
 * (c) 2013-2026 Sofian Audry
 * (c) 2013-2026 Alexandre Quessy
 * (c) 2016 Dame Diongue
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

#include "Layer.h"

#include <cmath>

#include "Effect.h"
#include "EffectRenderer.h"
#include "Ellipse.h"
#include "Mesh.h"
#include "Path.h"
#include "ShapeGeometry.h"

#include <QLineF>

namespace mmp {

/// Id of the group showing the settings of the output shape.
static const QString OUTPUT_SHAPE_SETTINGS = "output";
/// Id of the group showing the settings of the input shape.
static const QString INPUT_SHAPE_SETTINGS = "input";
/// Ids of the grid settings of a mesh.
static const QStringList MESH_GRID_SETTINGS = { ProjectLabels::N_COLUMNS, ProjectLabels::N_ROWS };
/// A vertex of the input outline of a free shape this close to its place, in pixels, is in place.
static const qreal PATH_FOLLOW_TOLERANCE = 1e-6;

UidAllocator Layer::allocator;
Layer::SourceResolver Layer::_sourceResolver;
Layer::SourceLister Layer::_sourceLister;

Layer::Layer(uid id)
: Layer(Source::ptr(), MShape::ptr(), MShape::ptr(), id) {}

Layer::Layer(Source::ptr source, uid id)
: Layer(source, MShape::ptr(), MShape::ptr(), id) {}

Layer::Layer(Source::ptr source, MShape::ptr shape, uid id)
: Layer(source, shape, MShape::ptr(), id) {}

Layer::Layer(Source::ptr source, MShape::ptr shape, MShape::ptr inputShape, uid id)
  : Element(id, &allocator),
    _source(source), _shape(shape), _inputShape(inputShape),
    _isSolo(false), _isVisible(true), _blendMode(BlendMode::Normal), _keepingMeshGridsEqual(false),
    _keepingPathsEqual(false), _effectDue(true), _effectSourceVersion(0), _effectSource(nullptr),
    _effectWholeSource(false)
{
  // Default.
  _depth = getId();

  _assignShapeRole(_shape, true);
  _assignShapeRole(_inputShape, false);

  SettingGroup* root = settings();

  // First of the layer's own settings, so that the panel shows it under the opacity. Written by
  // Layer::write() only when it is not Normal, so that a project that does not use it keeps
  // its bytes. A mode that a later version added is refused: the layer stays as it was.
  root->addSetting(SettingInfo::choice(ProjectLabels::BLEND, tr("Blend Mode"), blendModeOptions())
                   .defaultValue(blendModeId(BlendMode::Normal))
                   .previewWhileBrowsing()
                   .description(tr("How this layer mixes with what is drawn under it, in the output.")))
      ->bind([this]() { return QVariant(blendModeId(getBlendMode())); },
             [this](const QVariant& value) {
               bool known = false;
               const BlendMode mode = blendModeFromId(value.toString(), &known);
               if (!known)
               {
                 qWarning() << "Layer" << getName() << "has no blend mode" << value.toString()
                            << ": it stays" << blendModeId(getBlendMode());
                 return false;
               }
               setBlendMode(mode);
               return true;
             });

  root->addSetting(SettingInfo::boolean(ProjectLabels::SOLO, tr("Solo"))
                   .hidden()
                   .description(tr("Whether this layer is in solo: while a layer is in solo, only the layers in solo are shown.")))
      ->bind([this]() { return QVariant(isSolo()); },
             [this](const QVariant& value) { setSolo(value.toBool()); return true; });

  root->addSetting(SettingInfo::boolean(ProjectLabels::VISIBLE, tr("Visible"))
                   .defaultValue(true)
                   .hidden()
                   .description(tr("Whether this layer is shown.")))
      ->bind([this]() { return QVariant(isVisible()); },
             [this](const QVariant& value) { setVisible(value.toBool()); return true; });

  // A new layer goes on top of those created before it. Written once the layer is in a
  // project, the depth moves it in the stack; read from a file, it is only kept.
  root->addSetting(SettingInfo::integer(ProjectLabels::DEPTH, tr("Depth"))
                   .defaultValue(int(getId()))
                   .hidden()
                   .description(tr("The position of this layer in the stack of layers, from 0 at the top. "
                                   "A layer of a group stays in its group.")))
      ->bind([this]() { return QVariant(getDepth()); },
             [this](const QVariant& value) {
               if (_depthMover)
                 return _depthMover(value.toInt());
               setDepth(value.toInt());
               return true;
             });

  root->addSetting(SettingInfo::boolean("has_input_shape", tr("Has input shape"))
                   .readOnly().notStored().hidden()
                   .description(tr("Whether this layer picks the region of its source it shows with an input shape.")))
      ->bind([this]() { return QVariant(hasInputShape()); },
             [](const QVariant&) { return false; });

  root->addSetting(SettingInfo::reference(ProjectLabels::SOURCE_ID, tr("Source"))
                   .formerId(ProjectLabels::FORMER_SOURCE_ID)
                   .valueType(QMetaType::Int)
                   .defaultValue(NULL_UID)
                   .notStored()
                   .optionsProvider([this]() { return _sourceOptions(); })
                   .description(tr("The source shown in this layer.")))
      ->bind([this]() { return QVariant(int(_source.isNull() ? NULL_UID : _source->getId())); },
             [this](const QVariant& value) { return _setSourceById(value.toInt()); });

  // Written by Layer::write() only when the layer is in a group, so that a project without
  // groups keeps its bytes; read by ProjectReader, once the groups exist.
  root->addSetting(SettingInfo::reference(ProjectLabels::GROUP_ID, tr("Group"))
                   .valueType(QMetaType::Int)
                   .defaultValue(NULL_UID)
                   .notStored()
                   .hidden()
                   .description(tr("The group of this layer, or 0 when it is in none. Putting a layer "
                                   "in a group moves it next to the other layers of the group.")))
      ->bind([this]() { return QVariant(int(getGroupId())); },
             [this](const QVariant& value) { return _groupAssigner && _groupAssigner(value.toInt()); });

  _mountShapes();

  // The image of the effects is drawn again when an effect or their order changes.
  connect(this, &Element::settingChanged, this, [this](uid, const QString& path) {
    if (path.startsWith(QLatin1String(ProjectLabels::EFFECT) + QLatin1Char('/')))
      _effectDue = true;
  });
  connect(this, &Element::effectsChanged, this, [this](uid) { _effectDue = true; });
}

void Layer::_assignShapeRole(const MShape::ptr& shape, bool isOutput)
{
  // Output ellipses can be distorted in perspective; input ellipses remain axis-aligned.
  Ellipse* ellipse = qobject_cast<Ellipse*>(shape.data());
  if (ellipse)
    ellipse->setPerspective(isOutput);
}

Layer::~Layer() {
  // A layer being destroyed notifies nobody; its shapes may outlive it.
  settings()->setListener(nullptr);
  QObject::disconnect(_groupConnection);
  QObject::disconnect(_groupEffectsConnection);
  _unmountShapes();
  // No context may be current: the textures are freed later (see Texture::orphanTexture()).
  if (_effectImage)
    for (GLuint id : _effectImage->textureIds())
      Texture::orphanTexture(id);

  allocator.free(getId());
}

bool Layer::canDrawEffect(const Effect& effect) const
{
  return effect.canDrawOnLayer();
}

QList<Effect*> Layer::drawnEffects() const
{
  QList<Effect*> effects = activeEffects();
  if (!_group.isNull())
    effects += _group->activeEffects();
  return effects;
}

namespace {

/// The step by which the image of the effects of a layer grows or shrinks, in pixels.
const int EFFECT_IMAGE_SIZE_STEP = 16;

/// Returns a length in pixels rounded up to the next step, at least one step.
int effectImageSide(qreal length)
{
  const int steps = qMax(1, int(std::ceil(length / EFFECT_IMAGE_SIZE_STEP)));
  return steps * EFFECT_IMAGE_SIZE_STEP;
}

} // namespace

bool Layer::updateEffectImage(Texture& source, const QList<Effect*>& effects, const QRectF& part,
                              const QSizeF& partSize, bool wholeSource)
{
  if (!_effectImage)
    _effectImage.reset(new EffectStackImage);
  const bool due = _effectDue || part != _effectPart || &source != _effectSource ||
                   source.shownVersion() != _effectSourceVersion || wholeSource != _effectWholeSource ||
                   _effectImage->renderCount() == 0;
  if (!due)
    return true;

  _effectDue = false;
  _effectPart = part;
  _effectSource = &source;
  _effectSourceVersion = source.shownVersion();
  _effectWholeSource = wholeSource;
  const QSizeF covered = wholeSource ? source.getRect().size() : partSize;
  const QSize size(effectImageSide(covered.width()), effectImageSide(covered.height()));
  if (_effectImage->render(EffectInput::shown(source, part), effects, size, partSize, wholeSource))
    return true;
  // Drawn again next time, in case the effects can be drawn then.
  _effectDue = true;
  return false;
}

void Layer::bindEffectImage()
{
  if (_effectImage)
    _effectImage->bind();
}

int Layer::effectRenderCount() const
{
  return _effectImage ? _effectImage->renderCount() : 0;
}

QSize Layer::effectImageSize() const
{
  return _effectImage ? _effectImage->size() : QSize();
}

int Layer::effectTextureCount() const
{
  return _effectImage ? int(_effectImage->textureIds().size()) : 0;
}

void Layer::setShape(MShape::ptr s)
{
  // Unmounted while the old shape still exists.
  _unmountShapes();
  _shape = s;
  _assignShapeRole(s, true);
  _mountShapes();
}

void Layer::setInputShape(MShape::ptr s)
{
  _unmountShapes();
  _inputShape = s;
  _assignShapeRole(s, false);
  _mountShapes();
}

void Layer::_unmountShapes()
{
  SettingGroup* root = settings();
  if (root->findNode(OUTPUT_SHAPE_SETTINGS))
    root->unmount(OUTPUT_SHAPE_SETTINGS);
  if (root->findNode(INPUT_SHAPE_SETTINGS))
    root->unmount(INPUT_SHAPE_SETTINGS);
}

void Layer::_mountShapes()
{
  // Both are mounted again, so that "output" always comes before "input".
  SettingGroup* root = settings();
  if (!_shape.isNull())
    root->mount(OUTPUT_SHAPE_SETTINGS, _shape->settings());
  if (!_inputShape.isNull())
    root->mount(INPUT_SHAPE_SETTINGS, _inputShape->settings());

  // The handles of a free shape are not settings: the outline in the source follows them apart.
  QObject::disconnect(_pathHandlesConnection);
  if (Path* output = qobject_cast<Path*>(_shape.data()))
    _pathHandlesConnection = connect(output, &Path::handlesChanged, this, [this] {
      if (!_keepingPathsEqual)
        _followOutputPath();
    });
  _fitPathTransform();
}

void Layer::settingValueChanged(const QString& path, const QVariant& value)
{
  Element::settingValueChanged(path, value);
  _keepMeshGridsEqual(path);
  _keepPathsEqual(path);
}

void Layer::_keepPathsEqual(const QString& path)
{
  if (_keepingPathsEqual)
    return;
  const Path* output = qobject_cast<const Path*>(_shape.data());
  if (!output || !qobject_cast<Path*>(_inputShape.data()))
    return;

  static const QString VERTICES = QStringLiteral("vertices");
  const int separator = path.indexOf('/');
  if (separator < 0)
    return;
  const QString group = path.left(separator);
  const QString setting = path.mid(separator + 1);
  const bool wholeList = (setting == VERTICES);
  if (!wholeList && !setting.startsWith(VERTICES + '/'))
    return;

  if (group == OUTPUT_SHAPE_SETTINGS)
  {
    if (output->isTransforming())
      _fitPathTransform(false);
    else
      _followOutputPath();
  }
  else if (group == INPUT_SHAPE_SETTINGS)
  {
    if (wholeList && _inputShape->nVertices() == _shape->nVertices())
      _fitPathTransform();
    else
      _followOutputPath();
  }
}

void Layer::_fitPathTransform(bool updateInput)
{
  if (!qobject_cast<Path*>(_shape.data()) || !qobject_cast<Path*>(_inputShape.data()))
    return;
  if (_inputShape->nVertices() != _shape->nVertices())
    return;
  _pathOutputToInput = ShapeGeometry::fitAffine(_shape->getVertices(), _inputShape->getVertices());
  if (updateInput)
    _followOutputPath();
}

void Layer::_followOutputPath()
{
  Path* output = qobject_cast<Path*>(_shape.data());
  Path* inputPath = qobject_cast<Path*>(_inputShape.data());
  if (!output || !inputPath)
    return;

  // The vertices by the transform, and the handles, which are offsets, by its linear part.
  const QTransform& transform = _pathOutputToInput;
  const QTransform linear(transform.m11(), transform.m12(), transform.m21(), transform.m22(), 0, 0);
  const int n = output->nVertices();
  QVector<QPointF> input, handlesIn, handlesOut;
  input.reserve(n);
  for (int i = 0; i < n; i++)
  {
    input << transform.map(output->getVertex(i));
    handlesIn << linear.map(output->handleIn(i));
    handlesOut << linear.map(output->handleOut(i));
  }

  // An outline already in place, give or take rounding, is left as it is: a project that is
  // opened and saved again keeps its bytes.
  if (n == inputPath->nVertices())
  {
    bool inPlace = true;
    for (int i = 0; i < n && inPlace; i++)
      inPlace = QLineF(input.at(i), inputPath->getVertex(i)).length() <= PATH_FOLLOW_TOLERANCE
                && QLineF(handlesIn.at(i), inputPath->handleIn(i)).length() <= PATH_FOLLOW_TOLERANCE
                && QLineF(handlesOut.at(i), inputPath->handleOut(i)).length() <= PATH_FOLLOW_TOLERANCE;
    if (inPlace)
      return;
  }

  // The input outline notifies its own change; it is not taken for a move of its own.
  _keepingPathsEqual = true;
  inputPath->setPath(input, handlesIn, handlesOut);
  _keepingPathsEqual = false;
}

void Layer::_keepMeshGridsEqual(const QString& path)
{
  if (_keepingMeshGridsEqual)
    return;

  const int separator = path.indexOf('/');
  if (separator < 0 || !MESH_GRID_SETTINGS.contains(path.mid(separator + 1)))
    return;

  Mesh* output = qobject_cast<Mesh*>(_shape.data());
  Mesh* input  = qobject_cast<Mesh*>(_inputShape.data());
  if (!output || !input)
    return;

  const QString group = path.left(separator);
  Mesh* changed = nullptr;
  Mesh* other = nullptr;
  if (group == OUTPUT_SHAPE_SETTINGS) {
    changed = output;
    other = input;
  }
  else if (group == INPUT_SHAPE_SETTINGS) {
    changed = input;
    other = output;
  }
  else
    return;

  // The other mesh notifies its own changes; they are not applied back to the first one.
  _keepingMeshGridsEqual = true;
  other->resize(changed->nColumns(), changed->nRows());
  _keepingMeshGridsEqual = false;
}

void Layer::setSolo(bool solo)
{
  if (solo != _isSolo)
  {
    _isSolo = solo;
    _emitPropertyChanged("solo");
  }
}

void Layer::setBlendMode(BlendMode mode)
{
  if (mode != _blendMode)
  {
    _blendMode = mode;
    _emitPropertyChanged(ProjectLabels::BLEND);
  }
}

void Layer::setVisible(bool visible)
{
  if (visible != _isVisible)
  {
    _isVisible = visible;
    _emitPropertyChanged("visible");
  }
}

void Layer::setDepth(int depth)
{
  if (depth != _depth)
  {
    _depth = depth;
    _emitPropertyChanged("depth");
  }
}

void Layer::setLocked(bool locked)
{
  // The shapes stay locked while the group is.
  const bool shapesLocked = locked || isLockedByGroup();
  if (!_shape.isNull())
    _shape->setLocked(shapesLocked);
  if (!_inputShape.isNull())
    _inputShape->setLocked(shapesLocked);
  Element::setLocked(locked);
}

void Layer::_applyLockToShapes()
{
  const bool shapesLocked = isLocked() || isLockedByGroup();
  if (!_shape.isNull())
    _shape->setLocked(shapesLocked);
  if (!_inputShape.isNull())
    _inputShape->setLocked(shapesLocked);
}

void Layer::_setGroup(const Group::ptr& group)
{
  if (group == _group)
    return;
  QObject::disconnect(_groupConnection);
  QObject::disconnect(_groupEffectsConnection);
  _group = group;
  if (!_group.isNull())
  {
    _groupConnection = connect(_group.data(), &Element::settingChanged, this,
                               [this](uid, const QString& path) {
                                 if (path == QLatin1String(ProjectLabels::LOCKED))
                                   _applyLockToShapes();
                                 // The effects of the group are drawn after those of the layer.
                                 else if (path.startsWith(QLatin1String(ProjectLabels::EFFECT) + QLatin1Char('/')))
                                   _effectDue = true;
                               });
    _groupEffectsConnection = connect(_group.data(), &Element::effectsChanged, this,
                                      [this](uid) { _effectDue = true; });
  }
  // The effects of the old group and of the new one are not the same.
  _effectDue = true;
  _applyLockToShapes();
  _emitPropertyChanged(ProjectLabels::GROUP_ID);
}

void Layer::setSource(Source::ptr source)
{
	if (!source.isNull() && sourceIsCompatible(source))
	{
		_source = source;
	  _emitPropertyChanged(ProjectLabels::SOURCE_ID);
	}
}

void Layer::setSourceById(uid sourceId)
{
  _setSourceById(sourceId);
}

bool Layer::_setSourceById(uid sourceId)
{
  if (!_sourceResolver)
  {
    qWarning() << "Cannot set source by id: no source resolver installed.";
    return false;
  }

  Source::ptr source = _sourceResolver(sourceId);
  if (source.isNull() || !sourceIsCompatible(source))
    return false;

  setSource(source);
  return true;
}

void Layer::setSourceResolver(SourceResolver resolver)
{
  _sourceResolver = resolver;
}

void Layer::setSourceLister(SourceLister lister)
{
  _sourceLister = lister;
}

QList<SettingOption> Layer::_sourceOptions() const
{
  QList<SettingOption> options;
  if (!_sourceLister)
    return options;

  const QVector<Source::ptr> sources = _sourceLister();
  for (const Source::ptr& source : sources)
  {
    if (!source.isNull() && sourceIsCompatible(source))
      options.append({ QString::number(source->getId()), source->getName() });
  }
  return options;
}

void Layer::read(const QJsonObject& obj)
{
  // The source is not read here: its id is resolved by the caller (see
  // ProjectReader), which knows which set of sources this layer belongs to.
  Element::read(obj);

  // Read output shape.
  _readShape(obj, true);

  // Read input shape.
  if (hasInputShape())
  {
    _readShape(obj, false);
  }
}

QStringList Layer::_reservedKeys() const
{
  // The former keys of the source are reserved too, so that they are not written back.
  const Setting* sourceSetting = settings()->find(ProjectLabels::SOURCE_ID);
  return Element::_reservedKeys() << sourceSetting->id() << sourceSetting->info().formerIds()
                                  << ProjectLabels::DESTINATION << ProjectLabels::SOURCE
                                  << ProjectLabels::GROUP_ID;
}

void Layer::write(QJsonObject& obj)
{
  Element::write(obj);

  // Only when it is not Normal, so that a project that does not use it keeps its bytes.
  if (_blendMode == BlendMode::Normal)
    obj.remove(ProjectLabels::BLEND);

  obj[ProjectLabels::SOURCE_ID] = getSourceId();

  // Only in a group, so that a project without groups keeps its bytes.
  if (!_group.isNull())
    obj[ProjectLabels::GROUP_ID] = int(_group->getId());

  // Write output shape.
  _writeShape(obj, true);

  // Write input shape.
  if (hasInputShape())
  {
    _writeShape(obj, false);
  }
}

void Layer::_readShape(const QJsonObject& obj, bool isOutput)
{
  QString tag = isOutput ? ProjectLabels::DESTINATION : ProjectLabels::SOURCE;

  // Absent, as the input shape of a colour layer of an earlier version: the caller decides.
  if (!obj.contains(tag))
    return;

  QJsonObject shapeObj = obj[tag].toObject();

  const QString type = ProjectTypes::typeOf(shapeObj);

  const QMetaObject* metaObject = MetaObjectRegistry::instance().getMetaObject(type);
  if (metaObject && metaObject->inherits(&MShape::staticMetaObject))
  {
    MShape::ptr shape(qobject_cast<MShape*>(metaObject->newInstance()));
    if (shape.isNull())
    {
      // Not a shape class (e.g. a source class name in the shape field).
      // Leave the shape unset; ProjectReader then skips this layer.
      qDebug() << QObject::tr("Problem at creation of shape.") << Qt::endl;
      return;
    }

    shape->read(shapeObj);

    if (isOutput)
      setShape(shape);
    else
      setInputShape(shape);
  }
  else
  {
    qDebug() << QObject::tr("Unable to create shape of type '%1'.").arg(type) << Qt::endl;
  }
}

void Layer::_writeShape(QJsonObject& obj, bool isOutput)
{
  QString tag = isOutput ? ProjectLabels::DESTINATION : ProjectLabels::SOURCE;
  MShape::ptr shape = isOutput ? getShape() : getInputShape();
  QJsonObject shapeObj;
  shape->write(shapeObj);
  obj[tag] = shapeObj;
}

bool TextureLayer::sourceIsCompatible(Source::ptr source) const
{
	return source->inherits("mmp::Texture");
}

}
