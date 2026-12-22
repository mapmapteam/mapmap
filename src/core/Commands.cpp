/*
 * Commands.cpp
 *
 * (c) 2014-2026 Sofian Audry
 * (c) 2014-2026 Alexandre Quessy
 * (c) 2014-2019 Dame Diongue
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

#include "MainWindow.h"
#include "MapperGLCanvas.h"

#include "Commands.h"

#include <climits>
#include "Util.h"

namespace mmp {

AddSourceCommand::AddSourceCommand(MainWindow *mainWindow, uid sourceId, const QIcon &icon, const QString &name, QUndoCommand *parent) :
  QUndoCommand(parent),
  _mainWindow(mainWindow),
  _sourceId(sourceId),
  _icon(icon),
  _name(name)
{
  setText(QObject::tr("Add source"));
}

void AddSourceCommand::undo()
{
  _source = _mainWindow->getMappingManager().getSourceById(_sourceId);
  _mainWindow->removeSourceItem(_sourceId);
}

void AddSourceCommand::redo()
{
  if (!_source.isNull())
  {
    uid lastId = _mainWindow->getMappingManager().addSource(_source);
    _mainWindow->addSourceItem(lastId, _icon, _name);
  }
  else {
    _mainWindow->addSourceItem(_sourceId, _icon, _name);
  }
}

AddLayerCommand::AddLayerCommand(MainWindow *mainWindow, uid layerId, bool shown, QUndoCommand *parent):
  QUndoCommand(parent),
  _mainWindow(mainWindow),
  _layerId(layerId),
  _shown(shown)
{
  setText(QObject::tr("Add layer"));
}

void AddLayerCommand::undo()
{
  _layer = _mainWindow->getMappingManager().getLayerById(_layerId);
  _mainWindow->deleteLayer(_layerId);
}

void AddLayerCommand::redo()
{
  if (_shown)
  {
    _shown = false;
    return;
  }
  if (!_layer.isNull())
  {
    uid storedId = _mainWindow->getMappingManager().putLayerBack(_layer);
    _mainWindow->addLayerItem(storedId);
  }
  else
  {
    _mainWindow->addLayerItem(_layerId);
  }
}

DuplicateLayerCommand::DuplicateLayerCommand(MainWindow *mainWindow, uid cloneId, QUndoCommand *parent):
  AddLayerCommand(mainWindow, cloneId, false, parent)
{
  setText(QObject::tr("Duplicate layer"));
}

/// Restores a whole shape from a snapshot, optionally transforming it in the same edit.
static void transformShapeFrom(MShape& shape, const MShape& original, const QTransform& transform = QTransform())
{
  if (Path* path = qobject_cast<Path*>(&shape))
  {
    path->transformFrom(static_cast<const Path&>(original), transform);
    return;
  }
  shape.copyFrom(original);
  if (!transform.isIdentity())
    shape.applyTransform(transform);
}

TransformShapeCommand::TransformShapeCommand(MapperGLCanvas* canvas, TransformShapeOption option, QUndoCommand* parent,
                                             GeometryChange change)
  : QUndoCommand(parent),
    _canvas(canvas), _option(option), _change(change) {
  // Copy shape.
  _shape = canvas->getCurrentShape();
  _option = option;

  // Clone shape before applying transform.
  auto strong = _shape.toStrongRef();
  if (strong)
    _originalShape.reset(strong->clone());
}

void TransformShapeCommand::undo() {
  // Copy back shape.
  auto strong = _shape.toStrongRef();
  if (!strong) return;
  if (_change == WholeShape)
    transformShapeFrom(*strong, *_originalShape);
  else
    strong->copyFrom(*_originalShape);

  // Update everything.
  _canvas->redraw();
}

void TransformShapeCommand::redo() {
  // Call transformation.
  _doTransform(_shape);

  // Update everything.
  _canvas->redraw();
}

bool TransformShapeCommand::mergeWith(const QUndoCommand* other) {
  // Make sure other is of the same type (id).
  if (other->id() != id())
    return false;

  // The drag is cancelled: put the shape back, and leave the undo history.
  if (dynamic_cast<const CancelDragCommand*>(other))
  {
    if (_option != FREE)
      return false;
    undo();
    setObsolete(true);
    return true;
  }

  const TransformShapeCommand* cmd = static_cast<const TransformShapeCommand*>(other);

  // Don't merge a new transform with a dropped tranform move (ie. each drag'n'drop is considered
  // as a single separate command).
  if (_option == RELEASE && cmd->_option == FREE)
    return false;

  // Don't merge transforms
  if (cmd->_canvas != _canvas ||
      cmd->_shape != _shape)
    return false;

  return true;
}

CancelDragCommand::CancelDragCommand(int dragId)
  : _dragId(dragId)
{}

void CancelDragCommand::redo()
{
  setObsolete(true);
}

MoveVertexCommand::MoveVertexCommand(MapperGLCanvas* canvas, TransformShapeOption option, int activeVertex, const QPointF &point,
                                     const MShape::ptr& initialShape, QUndoCommand *parent)
  : TransformShapeCommand(canvas, option, parent, Vertex),
    _movedVertex(activeVertex),
    _vertexPosition(point),
    _initialShape(initialShape)
{
  setText(QObject::tr("Move vertex"));
}

int MoveVertexCommand::id() const
{
  // Commands with the id -1 are never merged.
  if (_option == SINGLE)
    return -1;
  return _option == STEP ? CMD_KEY_MOVE_VERTEX : CMD_MOUSE_MOVE_VERTEX;
}

void MoveVertexCommand::_doTransform(MShape::ptr shape)
{
  if (!shape)
    return;

  // Redo: give back the shape made the first time, which several merged moves
  // may have made one after the other.
  if (_resultShape)
  {
    shape->copyFrom(*_resultShape);
    return;
  }

  if (_initialShape)
    shape->copyFrom(*_initialShape);
  shape->setVertex(_movedVertex, _vertexPosition);
  _resultShape.reset(shape->clone());
}

bool MoveVertexCommand::mergeWith(const QUndoCommand* other)
{
  if (!TransformShapeCommand::mergeWith(other))
    return false;
  if (isObsolete())
    return true;

  const MoveVertexCommand* cmd = static_cast<const MoveVertexCommand*>(other);

  // Needs to be the same vertex.
  if (cmd->_movedVertex != _movedVertex)
    return false;

  _vertexPosition = cmd->_vertexPosition;
  _resultShape = cmd->_resultShape;
  _option = cmd->_option;
  return true;
}


ScaleRotateShapeCommand::ScaleRotateShapeCommand(MapperGLCanvas* canvas, TransformShapeOption option, HandleMode mode,
                                                 const MShape::ptr& initialShape, const QTransform& transform,
                                                 QUndoCommand *parent)
  : TransformShapeCommand(canvas, option, parent),
    _transform(transform),
    _initialShape(initialShape)
{
  switch (mode)
  {
  case HandleMode::Rotate: setText(QObject::tr("Rotate shape")); break;
  case HandleMode::Scale:  setText(QObject::tr("Scale shape")); break;
  case HandleMode::Free:   setText(QObject::tr("Rotate and scale shape")); break;
  }
}

int ScaleRotateShapeCommand::id() const { return (_option == STEP ? CMD_KEY_SCALE_ROTATE_SHAPE : CMD_MOUSE_SCALE_ROTATE_SHAPE); }

void ScaleRotateShapeCommand::_doTransform(MShape::ptr shape)
{
  if (shape)
    transformShapeFrom(*shape, *_initialShape, _transform);
}

bool ScaleRotateShapeCommand::mergeWith(const QUndoCommand* other)
{
  if (!TransformShapeCommand::mergeWith(other))
    return false;
  if (isObsolete())
    return true;

  // The mode may change during a drag: the whole drag is one command.
  const ScaleRotateShapeCommand* cmd = static_cast<const ScaleRotateShapeCommand*>(other);

	_option = cmd->_option;
	_transform = cmd->_transform;

	return true;
}


TranslateShapeCommand::TranslateShapeCommand(MapperGLCanvas *canvas, TransformShapeOption option, const QPointF &translation, QUndoCommand *parent)
  : TransformShapeCommand(canvas, option, parent),
    _translation(translation)
{
  setText(QObject::tr("Move shape"));
}

int TranslateShapeCommand::id() const { return (_option == STEP ? CMD_KEY_TRANSLATE_SHAPE : CMD_MOUSE_TRANSLATE_SHAPE); }

bool TranslateShapeCommand::mergeWith(const QUndoCommand* other)
{
  if (!TransformShapeCommand::mergeWith(other))
    return false;
  if (isObsolete())
    return true;

  const TranslateShapeCommand* cmd = static_cast<const TranslateShapeCommand*>(other);

  // Update translation.
  _translation += cmd->_translation;
  _option = cmd->_option;
  return true;
}

void TranslateShapeCommand::_doTransform(MShape::ptr shape)
{
  // Apply translation.
  shape->translate(_translation);
}

RemoveSourceCommand::RemoveSourceCommand(MainWindow *mainWindow, uid sourceId, QUndoCommand *parent):
  QUndoCommand(parent),
  _mainWindow(mainWindow),
  _sourceId(sourceId),
  _sourceLayers()
{
  setText(QObject::tr("Remove media"));
}

void RemoveSourceCommand::undo()
{
  if (!_source.isNull())
  {
    MappingManager& manager = _mainWindow->getMappingManager();

    // Re-open any device/player released when the source was removed.
    _source->reacquireResources();

    uid lastId = manager.addSource(_source);
    _mainWindow->addSourceItem(lastId, _source->getIcon(), _source->getName());

    // Add all mappings associated with source.
    QMap<uid, Layer::ptr> sourceLayers = manager.getSourceLayers(_source);
    for (QMap<uid, Layer::ptr>::const_iterator it = _sourceLayers.constBegin();
         it != _sourceLayers.constEnd(); ++it) {
      uid mid = manager.putLayerBack( it.value() );
      Q_ASSERT( mid == it.key() );
      _mainWindow->addLayerItem(mid);
    }
  }
}

void RemoveSourceCommand::redo()
{
   MappingManager& manager = _mainWindow->getMappingManager();
   bool deleteWithoutPrompt = (!_source.isNull()); // to avoid the pop-up window when redoing after undoing
  _source = manager.getSourceById(_sourceId);
  _sourceLayers = manager.getSourceLayers(_source);
  _mainWindow->deleteSource(_sourceId, deleteWithoutPrompt);
}



DeleteLayerCommand::DeleteLayerCommand(MainWindow *mainWindow, uid layerId, QUndoCommand *parent) :
  QUndoCommand(parent),
  _mainWindow(mainWindow),
  _layerId(layerId)
{
  setText(QObject::tr("Delete layer"));
}

DeleteGroupCommand::DeleteGroupCommand(MainWindow* mainWindow, uid groupId) :
  _mainWindow(mainWindow),
  _groupId(groupId)
{
  setText(QObject::tr("Delete group"));
  // Its layers are deleted as one by one, as children of this command.
  for (const Layer::ptr& layer : mainWindow->getMappingManager().getGroupLayers(groupId))
    new DeleteLayerCommand(mainWindow, layer->getId(), this);
}

void DeleteGroupCommand::undo()
{
  // The layers come back on top of the stack; the places kept put them back in the group.
  QUndoCommand::undo();
  _mainWindow->getMappingManager().restoreStack(_before);
}

void DeleteGroupCommand::redo()
{
  MappingManager& manager = _mainWindow->getMappingManager();
  _before = manager.stack();
  QUndoCommand::redo();
  manager.removeGroup(_groupId);
}

void DeleteLayerCommand::undo()
{
  if (!_layer.isNull())
  {
    uid storedId = _mainWindow->getMappingManager().putLayerBack(_layer);
    _mainWindow->addLayerItem(storedId);
  }
}

void DeleteLayerCommand::redo()
{
  // Store mapping pointer before delete it
  _layer = _mainWindow->getMappingManager().getLayerById(_layerId);
  _mainWindow->deleteLayer(_layerId);
}

FlipShapeCommand::FlipShapeCommand(MapperGLCanvas *canvas, MShape::FlipDirection direction, QUndoCommand *parent)
  : TransformShapeCommand (canvas, STEP, parent)
{
  // In the output view the shape itself is flipped. In the input view the
  // picked region is flipped, which flips the image inside the layer while
  // the output shape stays put.
  const bool image = !canvas->isOutput();

  if (direction == MShape::Horizontal)
    setText(image ? QObject::tr("Flip Image Horizontally") : QObject::tr("Flip Horizontally"));
  else
    setText(image ? QObject::tr("Flip Image Vertically") : QObject::tr("Flip Vertically"));

  if (_originalShape)
    _transform = image ? _originalShape->imageFlipTransform(direction)
                       : _originalShape->flipTransform(direction);
}

// Each flip is its own undo step: merging two flips would replay only one.
int FlipShapeCommand::id() const { return -1; }

void FlipShapeCommand::_doTransform(MShape::ptr shape)
{
  if (!shape || !_originalShape)
    return;
  transformShapeFrom(*shape, *_originalShape, _transform);
}

RotateShapeCommand::RotateShapeCommand(MapperGLCanvas *canvas, MShape::Rotation rotation, QUndoCommand *parent)
  : TransformShapeCommand (canvas, STEP, parent)
{
  // See FlipShapeCommand: the input view turns the image, not the shape.
  const bool image = !canvas->isOutput();

  if (rotation == MShape::Rotate90CW)
    setText(image ? QObject::tr("Rotate Image 90° CW") : QObject::tr("Rotate 90° CW"));
  else if (rotation == MShape::Rotate90CCW)
    setText(image ? QObject::tr("Rotate Image 90° CCW") : QObject::tr("Rotate 90° CCW"));
  else
    setText(image ? QObject::tr("Rotate Image 180°") : QObject::tr("Rotate 180°"));

  if (_originalShape)
    _transform = image ? _originalShape->imageRotateTransform(rotation)
                       : _originalShape->rotateTransform(rotation);
}

// Each rotation is its own undo step: merging two rotations would replay only one.
int RotateShapeCommand::id() const { return -1; }

void RotateShapeCommand::_doTransform(MShape::ptr shape)
{
  if (!shape || !_originalShape)
    return;
  transformShapeFrom(*shape, *_originalShape, _transform);
}

SetOutputResolutionCommand::SetOutputResolutionCommand(MainWindow *mainWindow, const QSize& resolution,
                                                       bool scaleShapes, QUndoCommand *parent)
  : QUndoCommand(parent),
    _mainWindow(mainWindow),
    _before(mainWindow->getMappingManager().getOutputResolution()),
    _after(resolution)
{
  setText(QObject::tr("Change output resolution"));

  if (!scaleShapes)
    return;

  MappingManager& manager = mainWindow->getMappingManager();
  const QRectF from(QPointF(0, 0), _before), to(QPointF(0, 0), _after);
  for (int i = 0; i < manager.nLayers(); i++)
  {
    Layer::ptr layer = manager.getLayer(i);
    if (layer.isNull() || layer->getShape().isNull())
      continue;
    const QVector<QPointF> vertices = layer->getShape()->getVertices();
    _shapeChanges.append({ layer, vertices, Util::mapRectToRect(vertices, from, to) });
  }
}

void SetOutputResolutionCommand::undo()
{
  _apply(_before, false);
}

void SetOutputResolutionCommand::redo()
{
  _apply(_after, true);
}

void SetOutputResolutionCommand::_apply(const QSize& resolution, bool after)
{
  for (const ShapeChange& change : _shapeChanges)
  {
    MShape::ptr shape = change.layer->getShape();
    shape->setVertices(after ? change.after : change.before);
    // The panel of the layer follows the vertices through the settings of the shape.
    shape->build();
  }
  _mainWindow->setOutputResolution(resolution);
  _mainWindow->windowModified();
}

EffectPlacementCommand::EffectPlacementCommand(MainWindow *mainWindow, LinkTarget::ElementKind element,
                                               uid elementId, const Effect::ptr& effect, int index,
                                               QUndoCommand *parent) :
  QUndoCommand(parent),
  _mainWindow(mainWindow),
  _element(element),
  _elementId(elementId),
  _effect(effect),
  _index(index)
{
}

void EffectPlacementCommand::_put()
{
  MappingManager& manager = _mainWindow->getMappingManager();
  Element::ptr element = manager.linkTargetElement(LinkTarget::of(_element, _elementId, QString()));
  if (element.isNull())
    return;
  element->insertEffect(_index, _effect);
  for (const Link& link : std::as_const(_links))
    manager.links().add(link);
  _links.clear();
  _mainWindow->updateCanvases();
}

void EffectPlacementCommand::_take()
{
  MappingManager& manager = _mainWindow->getMappingManager();
  Element::ptr element = manager.linkTargetElement(LinkTarget::of(_element, _elementId, QString()));
  if (element.isNull())
    return;
  if (element->takeEffect(_effect->getId(), &_index).isNull())
    return;
  _links = manager.takeEffectLinks(_element, _elementId, _effect->getId());
  _mainWindow->updateCanvases();
}

SetOutputVerticesCommand::SetOutputVerticesCommand(MainWindow *mainWindow, uid layerId,
                                                   const QVector<QPointF>& vertices, QUndoCommand *parent) :
  QUndoCommand(parent),
  _mainWindow(mainWindow),
  _layerId(layerId),
  _after(vertices)
{
  setText(QObject::tr("Move layer"));
  Layer::ptr layer = _mainWindow->getMappingManager().getLayerById(_layerId);
  if (layer && layer->getShape())
    _before = layer->getShape()->getVertices();
}

void SetOutputVerticesCommand::_apply(const QVector<QPointF>& vertices)
{
  Layer::ptr layer = _mainWindow->getMappingManager().getLayerById(_layerId);
  if (!layer || !layer->getShape() || layer->getShape()->nVertices() != vertices.size())
    return;
  MShape::ptr shape = layer->getShape();
  for (int i = 0; i < vertices.size(); i++)
    shape->setVertex(i, vertices.at(i));
  _mainWindow->updateCanvases();
}

AddEffectCommand::AddEffectCommand(MainWindow *mainWindow, LinkTarget::ElementKind element, uid elementId,
                                   const Effect::ptr& effect, int index, QUndoCommand *parent) :
  EffectPlacementCommand(mainWindow, element, elementId, effect, index, parent)
{
  setText(QObject::tr("Add effect %1").arg(effect->effectName()));
}

RemoveEffectCommand::RemoveEffectCommand(MainWindow *mainWindow, LinkTarget::ElementKind element, uid elementId,
                                         const Effect::ptr& effect, int index, QUndoCommand *parent) :
  EffectPlacementCommand(mainWindow, element, elementId, effect, index, parent)
{
  setText(QObject::tr("Remove effect %1").arg(effect->effectName()));
}

MoveEffectCommand::MoveEffectCommand(MainWindow *mainWindow, LinkTarget::ElementKind element, uid elementId,
                                     const Effect::ptr& effect, int to, QUndoCommand *parent) :
  QUndoCommand(parent),
  _mainWindow(mainWindow),
  _element(element),
  _elementId(elementId),
  _effectId(effect->getId()),
  _from(0),
  _to(to)
{
  setText(QObject::tr("Move effect %1").arg(effect->effectName()));
  Element::ptr owner = _mainWindow->getMappingManager().linkTargetElement(LinkTarget::of(_element, _elementId, QString()));
  if (owner.isNull())
    return;
  _from = int(owner->effects().indexOf(effect));
  _to = qBound(0, to, int(owner->effects().size()) - 1);
}

MoveEffectToCommand::MoveEffectToCommand(MainWindow *mainWindow, LinkTarget::ElementKind from, uid fromId,
                                         const Effect::ptr& effect, LinkTarget::ElementKind to, uid toId,
                                         int index, QUndoCommand *parent) :
  QUndoCommand(parent),
  _mainWindow(mainWindow),
  _from(from),
  _fromId(fromId),
  _effectId(effect->getId()),
  _to(to),
  _toId(toId),
  _index(index),
  _fromIndex(0)
{
  setText(QObject::tr("Move effect %1").arg(effect->effectName()));
}

void MoveEffectToCommand::redo()
{
  if (_mainWindow->getMappingManager().moveEffectTo(_from, _fromId, _effectId, _to, _toId, _index, &_fromIndex))
    _mainWindow->updateCanvases();
}

void MoveEffectToCommand::undo()
{
  if (_mainWindow->getMappingManager().moveEffectTo(_to, _toId, _effectId, _from, _fromId, _fromIndex))
    _mainWindow->updateCanvases();
}

void MoveEffectCommand::_move(int index)
{
  Element::ptr owner = _mainWindow->getMappingManager().linkTargetElement(LinkTarget::of(_element, _elementId, QString()));
  if (owner.isNull())
    return;
  if (owner->moveEffect(_effectId, index))
    _mainWindow->updateCanvases();
}

EditFreeShapeCommand::EditFreeShapeCommand(MainWindow* mainWindow, uid layerId, const PathData& output,
                                           const QString& text, int mergeId, bool lastOfGesture,
                                           QUndoCommand* parent)
  : QUndoCommand(text, parent),
    _mainWindow(mainWindow),
    _layerId(layerId),
    _mergeId(mergeId),
    _lastOfGesture(lastOfGesture),
    _outputAfter(output)
{
  Layer::ptr layer = _mainWindow->getMappingManager().getLayerById(_layerId);
  Path* outputPath = layer.isNull() ? nullptr : qobject_cast<Path*>(layer->getShape().data());
  Path* inputPath = layer.isNull() ? nullptr : qobject_cast<Path*>(layer->getInputShape().data());
  if (outputPath && inputPath)
  {
    _outputBefore = outputPath->pathData();
    _inputBefore = inputPath->pathData();
  }
}

void EditFreeShapeCommand::undo()
{
  _apply(_outputBefore, _inputBefore);
}

void EditFreeShapeCommand::redo()
{
  _apply(_outputAfter, _inputAfter);
  if (_inputAfter.vertices.isEmpty())
  {
    Layer::ptr layer = _mainWindow->getMappingManager().getLayerById(_layerId);
    Path* inputPath = layer.isNull() ? nullptr : qobject_cast<Path*>(layer->getInputShape().data());
    if (inputPath)
      _inputAfter = inputPath->pathData();
  }
}

bool EditFreeShapeCommand::mergeWith(const QUndoCommand* other)
{
  if (dynamic_cast<const CancelDragCommand*>(other))
  {
    if (_lastOfGesture)
      return false;
    undo();
    setObsolete(true);
    return true;
  }
  const EditFreeShapeCommand* next = static_cast<const EditFreeShapeCommand*>(other);
  if (_mergeId < 0 || _lastOfGesture || next->_layerId != _layerId)
    return false;
  // This command keeps the outlines from before the gesture, and takes those after the next one.
  _outputAfter = next->_outputAfter;
  _inputAfter = next->_inputAfter;
  _lastOfGesture = next->_lastOfGesture;
  return true;
}

void EditFreeShapeCommand::_apply(const PathData& output, const PathData& input)
{
  Layer::ptr layer = _mainWindow->getMappingManager().getLayerById(_layerId);
  Path* outputPath = layer.isNull() ? nullptr : qobject_cast<Path*>(layer->getShape().data());
  Path* inputPath = layer.isNull() ? nullptr : qobject_cast<Path*>(layer->getInputShape().data());
  if (!outputPath || !inputPath || output.vertices.isEmpty())
    return;
  // The outline in the source follows the output; then it is set as it was, if it is known.
  outputPath->setPathData(output);
  outputPath->build();
  if (!input.vertices.isEmpty())
  {
    inputPath->setPathData(input);
    inputPath->build();
  }
  _mainWindow->updateCanvases();
}

}
